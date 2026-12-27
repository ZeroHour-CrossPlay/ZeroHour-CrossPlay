package eu.tigerware.zerohour;

import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.IntentSender;
import android.content.pm.PackageInstaller;
import android.os.Build;

import java.io.EOFException;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;

/**
 * Downloads the new version straight into Android's installer. Android only accepts it with the same signature as the
 * installed app. When it succeeds, Android ends the app.
 */
final class AppUpdate {
    /** Called on any thread, but not after stop(). */
    interface Listener {
        void onProgress(long doneBytes, long totalBytes);

        void onInstalling();

        void onConfirmationNeeded(Intent dialog);

        void onCancelled();

        void onDownloadFailed(String reason);

        void onInstallFailed(String reason);
    }

    private static final int TIMEOUT_MS = 20 * 1000;

    private final Context context;
    private final PackageInstaller installer;
    private final Listener listener;
    private final String resultAction;
    private int sessionId = -1;
    private boolean stopped;

    private final BroadcastReceiver resultReceiver = new BroadcastReceiver() {
        @Override
        public void onReceive(Context receiverContext, Intent result) {
            showResult(result);
        }
    };

    AppUpdate(Context context, Listener listener) {
        this.context = context.getApplicationContext();
        this.listener = listener;
        installer = this.context.getPackageManager().getPackageInstaller();
        resultAction = this.context.getPackageName() + ".UPDATE_RESULT";
    }

    void start() {
        IntentFilter filter = new IntentFilter(resultAction);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU)
            context.registerReceiver(resultReceiver, filter, Context.RECEIVER_NOT_EXPORTED);
        else
            context.registerReceiver(resultReceiver, filter);
        new Thread(this::run, "app-update").start();
    }

    synchronized void stop() {
        if (stopped)
            return;
        stopped = true;
        context.unregisterReceiver(resultReceiver);
        abandonSessions();
    }

    private synchronized boolean isStopped() {
        return stopped;
    }

    private void run() {
        try {
            abandonSessions();
            download();
        } catch (IOException | RuntimeException e) {
            if (!isStopped())
                listener.onDownloadFailed(e.getMessage());
        }
    }

    private void download() throws IOException {
        HttpURLConnection connection = (HttpURLConnection) new URL(UpdateCheck.DOWNLOAD).openConnection();
        connection.setConnectTimeout(TIMEOUT_MS);
        connection.setReadTimeout(TIMEOUT_MS);
        try {
            if (connection.getResponseCode() != HttpURLConnection.HTTP_OK)
                throw new IOException("HTTP " + connection.getResponseCode());
            long total = connection.getContentLengthLong();
            synchronized (this) {
                if (stopped)
                    return;
                sessionId = installer.createSession(sessionParams(total));
            }
            try (PackageInstaller.Session session = installer.openSession(sessionId)) {
                try (InputStream in = connection.getInputStream(); OutputStream out = session.openWrite("app", 0, total)) {
                    copy(in, out, total);
                    session.fsync(out);
                }
                synchronized (this) {
                    if (stopped)
                        return;
                    listener.onInstalling();
                    session.commit(resultTarget());
                }
            }
        } finally {
            connection.disconnect();
        }
    }

    private PackageInstaller.SessionParams sessionParams(long size) {
        PackageInstaller.SessionParams params = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
        params.setAppPackageName(context.getPackageName());
        if (size > 0)
            params.setSize(size);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S)
            params.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_NOT_REQUIRED);
        return params;
    }

    private void copy(InputStream in, OutputStream out, long total) throws IOException {
        byte[] buffer = new byte[1 << 16];
        long done = 0;
        long shown = -1;
        for (int count; (count = in.read(buffer)) > 0; ) {
            if (isStopped())
                throw new IOException("stopped");
            out.write(buffer, 0, count);
            done += count;
            if (done >> 20 != shown) {
                shown = done >> 20;
                listener.onProgress(done, total);
            }
        }
        if (total >= 0 && done != total)
            throw new EOFException("connection lost");
    }

    private IntentSender resultTarget() {
        // Mutable: Android adds the result.
        int flags = PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S ? PendingIntent.FLAG_MUTABLE : 0);
        Intent result = new Intent(resultAction).setPackage(context.getPackageName());
        return PendingIntent.getBroadcast(context, sessionId, result, flags).getIntentSender();
    }

    @SuppressWarnings("deprecation")
    private void showResult(Intent result) {
        if (isStopped() || result.getIntExtra(PackageInstaller.EXTRA_SESSION_ID, -1) != sessionId)
            return;
        int status = result.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
        if (status == PackageInstaller.STATUS_PENDING_USER_ACTION)
            listener.onConfirmationNeeded(result.getParcelableExtra(Intent.EXTRA_INTENT));
        else if (status == PackageInstaller.STATUS_FAILURE_ABORTED)
            listener.onCancelled();
        else if (status != PackageInstaller.STATUS_SUCCESS)
            listener.onInstallFailed(result.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE));
    }

    /** Also those of an earlier attempt: a download that was cut off keeps its space otherwise. */
    private void abandonSessions() {
        for (PackageInstaller.SessionInfo session : installer.getMySessions()) {
            try {
                installer.abandonSession(session.getSessionId());
            } catch (RuntimeException e) {
                // It ended on its own.
            }
        }
    }
}
