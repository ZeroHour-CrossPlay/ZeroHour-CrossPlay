package eu.tigerware.zerohour;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.content.res.AssetManager;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.provider.Settings;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/** Copies the player's own game files into the app once, then only starts the game. */
public class SetupActivity extends Activity {
    /** The player already agreed to the update in the game. */
    static final String INSTALL_UPDATE = "installUpdate";

    private static final int CHOOSE_ZERO_HOUR = 1;
    private static final int CHOOSE_GENERALS = 2;
    private static final int ALLOW_UPDATES = 3;

    private static class Entry {
        Uri uri;
        String path;
        long size;
    }

    private TextView text;
    private Button primaryButton;
    private Button secondaryButton;
    private volatile boolean copying;
    private TransferServer server;
    private PcDownload download;
    private AppUpdate update;
    private boolean resumed;
    private boolean startWhenResumed;
    private volatile boolean destroyed;
    /** Goes up with everything new on the screen, so that a late answer to an old question changes nothing. */
    private int screenNumber;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if (!isTaskRoot()) {
            // The game is running below. A second one would end it.
            finish();
            return;
        }
        float density = getResources().getDisplayMetrics().density;
        LinearLayout layout = new LinearLayout(this);
        layout.setOrientation(LinearLayout.VERTICAL);
        layout.setGravity(Gravity.CENTER);
        int padding = (int) (32 * density);
        layout.setPadding(padding, padding, padding, padding);
        text = new TextView(this);
        text.setTextSize(18);
        text.setGravity(Gravity.CENTER);
        layout.addView(text, new LinearLayout.LayoutParams((int) (560 * density), LinearLayout.LayoutParams.WRAP_CONTENT));
        primaryButton = new Button(this);
        layout.addView(primaryButton, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT));
        secondaryButton = new Button(this);
        secondaryButton.setText(R.string.start_anyway);
        secondaryButton.setOnClickListener(view -> startGame());
        layout.addView(secondaryButton, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT));
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.addView(layout);
        setContentView(scroll);

        primaryButton.setVisibility(View.GONE);
        secondaryButton.setVisibility(View.GONE);
        if (openLink(getIntent()))
            return;
        if (findFolderWith("INIZH.big") != null)
            checkForUpdate();
        else
            askFor(CHOOSE_ZERO_HOUR);
    }

    /** Everyone in a match needs the same version. Without an answer the game simply starts, unless the player asked for the update. */
    private void checkForUpdate() {
        text.setText(R.string.checking);
        int asked = screenNumber;
        boolean agreed = getIntent().getBooleanExtra(INSTALL_UPDATE, false) && !isLaunchedFromHistory(getIntent());
        new Thread(() -> {
            String message = null;
            boolean found = false;
            try {
                String version = UpdateCheck.findNewer(this);
                found = version != null;
                if (found)
                    message = getString(R.string.update_available, version);
            } catch (IOException e) {
                if (agreed)
                    message = getString(R.string.update_unreachable);
            }
            String offer = message;
            boolean install = found && agreed;
            runOnUiThread(() -> {
                if (screenNumber != asked || isFinishing())
                    return;
                if (offer == null) {
                    startGame();
                    return;
                }
                offerUpdate(offer);
                if (install)
                    installUpdate();
            });
        }, "update-check").start();
    }

    private void offerUpdate(String message) {
        stopUpdate();
        text.setText(message);
        primaryButton.setText(R.string.update_install);
        primaryButton.setOnClickListener(view -> installUpdate());
        primaryButton.setVisibility(View.VISIBLE);
        secondaryButton.setText(R.string.update_later);
        secondaryButton.setVisibility(View.VISIBLE);
    }

    private void installUpdate() {
        if (!getPackageManager().canRequestPackageInstalls()) {
            Uri app = Uri.fromParts("package", getPackageName(), null);
            try {
                startActivityForResult(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, app), ALLOW_UPDATES);
            } catch (ActivityNotFoundException e) {
                openPage(UpdateCheck.DOWNLOAD);
            }
            return;
        }
        primaryButton.setVisibility(View.GONE);
        text.setText(R.string.update_connecting);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        update = new AppUpdate(this, new AppUpdate.Listener() {
            @Override
            public void onProgress(long doneBytes, long totalBytes) {
                showUpdate(() -> text.setText(getString(R.string.update_downloading, doneBytes >> 20, totalBytes >> 20)));
            }

            @Override
            public void onInstalling() {
                showUpdate(() -> {
                    text.setText(R.string.update_installing);
                    // Android would end the game in the middle of a match.
                    secondaryButton.setVisibility(View.GONE);
                });
            }

            @Override
            public void onConfirmationNeeded(Intent dialog) {
                showUpdate(() -> {
                    text.setText(R.string.update_confirm);
                    primaryButton.setText(R.string.update_install);
                    primaryButton.setOnClickListener(view -> startActivity(dialog));
                    primaryButton.setVisibility(View.VISIBLE);
                    secondaryButton.setVisibility(View.VISIBLE);
                    if (resumed)
                        startActivity(dialog);
                });
            }

            @Override
            public void onCancelled() {
                showUpdate(() -> offerUpdate(getString(R.string.update_cancelled)));
            }

            @Override
            public void onDownloadFailed(String reason) {
                showUpdate(() -> offerUpdate(getString(R.string.update_download_failed, reason)));
            }

            @Override
            public void onInstallFailed(String reason) {
                showUpdate(() -> {
                    offerUpdate(getString(R.string.update_install_failed, reason));
                    primaryButton.setText(R.string.update_browser);
                    primaryButton.setOnClickListener(view -> openPage(UpdateCheck.DOWNLOAD));
                });
            }
        });
        update.start();
    }

    /** The player may have started the game in the meantime. */
    private void showUpdate(Runnable change) {
        runOnUiThread(() -> {
            if (update != null)
                change.run();
        });
    }

    private void stopUpdate() {
        if (update == null)
            return;
        update.stop();
        update = null;
        getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    }

    private void openPage(String address) {
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(address)));
        } catch (ActivityNotFoundException e) {
            text.setText(address);
        }
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        if (!copying)
            openLink(intent);
    }

    /** A screen from the list of recent apps still has its old intent. */
    private static boolean isLaunchedFromHistory(Intent intent) {
        return (intent.getFlags() & Intent.FLAG_ACTIVITY_LAUNCHED_FROM_HISTORY) != 0;
    }

    /** The QR code in the game on the PC leads here. */
    private boolean openLink(Intent intent) {
        if (isLaunchedFromHistory(intent))
            return false;
        String address = PcDownload.parse(intent.getData());
        if (address == null)
            return false;
        stopUpdate();
        if (findFolderWith("INIZH.big") == null) {
            downloadFrom(address);
            return true;
        }
        ++screenNumber;
        stopServer();
        text.setText(R.string.already_here);
        primaryButton.setText(R.string.copy_again);
        primaryButton.setOnClickListener(view -> downloadFrom(address));
        primaryButton.setVisibility(View.VISIBLE);
        secondaryButton.setText(R.string.start_game);
        secondaryButton.setVisibility(View.VISIBLE);
        return true;
    }

    private void downloadFrom(String address) {
        ++screenNumber;
        copying = true;
        stopServer();
        primaryButton.setVisibility(View.GONE);
        secondaryButton.setVisibility(View.GONE);
        text.setText(R.string.connecting);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        File folder = new File(incomingFolder(), "transfer");
        folder.mkdirs();
        PcDownload current = new PcDownload(address, folder, (done, total) ->
                show(getString(R.string.downloading, done >> 20, total >> 20)));
        download = current;
        new Thread(() -> {
            String problem;
            boolean refused = false;
            try {
                current.run();
                problem = finishTransfer(folder);
                if (problem == null)
                    current.reportDone();
            } catch (PcDownload.NoSpaceException e) {
                problem = getString(R.string.no_space, e.needed >> 20, e.free >> 20);
            } catch (PcDownload.RefusedException e) {
                problem = getString(R.string.download_refused);
                refused = true;
            } catch (IOException e) {
                problem = getString(R.string.download_failed, e.getMessage());
            }
            String message = problem;
            boolean canRetry = !refused;
            if (message != null)
                runOnUiThread(() -> showDownloadProblem(address, message, canRetry));
        }, "download").start();
    }

    private void showDownloadProblem(String address, String message, boolean canRetry) {
        copying = false;
        getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        text.setText(message);
        primaryButton.setText(R.string.try_again);
        primaryButton.setOnClickListener(view -> downloadFrom(address));
        primaryButton.setVisibility(canRetry ? View.VISIBLE : View.GONE);
    }

    @Override
    protected void onResume() {
        super.onResume();
        resumed = true;
        if (startWhenResumed)
            openGame();
        else if (server != null && !copying)
            askFor(CHOOSE_ZERO_HOUR); // The phone may be in another network now.
    }

    @Override
    protected void onPause() {
        resumed = false;
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        destroyed = true;
        stopServer();
        stopUpdate();
        if (download != null)
            download.stop();
        super.onDestroy();
    }

    private void stopServer() {
        if (server != null)
            server.stop();
        server = null;
    }

    private String startServer() {
        try {
            if (server == null)
                server = new TransferServer(readPage(), new File(incomingFolder(), "transfer"), new TransferServer.Listener() {
                    @Override
                    public void onProgress(long receivedBytes) {
                        show(getString(R.string.receiving, receivedBytes >> 20));
                    }

                    @Override
                    public String onDone(File folder) {
                        return finishTransfer(folder);
                    }
                });
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            return server.getAddress();
        } catch (IOException e) {
            return null;
        }
    }

    private byte[] readPage() throws IOException {
        try (InputStream in = getResources().openRawResource(R.raw.transfer)) {
            ByteArrayOutputStream page = new ByteArrayOutputStream();
            byte[] buffer = new byte[1 << 14];
            for (int count; (count = in.read(buffer)) > 0; )
                page.write(buffer, 0, count);
            return page.toByteArray();
        }
    }

    /**
     * Where files wait until the game is complete. It must be in the same folder as the game: Android refuses to move
     * whole folders from the cache to there. The game is one level deeper than findFolderWith looks.
     */
    private File incomingFolder() {
        return new File(getExternalFilesDir(null), "incoming");
    }

    private String finishTransfer(File folder) {
        File zeroHour = new File(folder, TransferServer.ZERO_HOUR);
        File generals = new File(folder, TransferServer.GENERALS);
        if (!hasFile(zeroHour, "INIZH.big") || !hasFile(generals, "INI.big"))
            return getString(R.string.transfer_incomplete);
        for (File source : new File[] { generals, zeroHour }) {
            File target = new File(getExternalFilesDir(null), source.getName());
            removeGame(source == zeroHour ? "INIZH.big" : "INI.big");
            delete(target);
            if (!source.renameTo(target))
                return getString(R.string.copy_failed, target.getPath());
        }
        delete(folder);
        runOnUiThread(this::startGame);
        return null;
    }

    /** An earlier copy can have another folder name, and the game would go on using that one. */
    private void removeGame(String archive) {
        File root = getExternalFilesDir(null);
        File old = findFolderWith(archive);
        if (old == null)
            return;
        if (!old.equals(root)) {
            delete(old);
            return;
        }
        for (File file : root.listFiles()) {
            String name = file.getName().toLowerCase(Locale.ROOT);
            if (name.endsWith(".big") || name.equals("data"))
                delete(file);
        }
    }

    private void askFor(int step) {
        ++screenNumber;
        boolean zeroHour = step == CHOOSE_ZERO_HOUR;
        String address = zeroHour ? startServer() : null;
        text.setText(address != null ? getString(R.string.setup_text, address)
                : getString(zeroHour ? R.string.setup_offline_text : R.string.setup_base_text));
        primaryButton.setText(zeroHour ? R.string.choose_zero_hour : R.string.choose_generals);
        primaryButton.setOnClickListener(view -> startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), step));
        primaryButton.setVisibility(View.VISIBLE);
        secondaryButton.setText(R.string.start_anyway);
        secondaryButton.setVisibility(zeroHour ? View.GONE : View.VISIBLE);
    }

    private void startGame() {
        ++screenNumber;
        stopUpdate();
        primaryButton.setVisibility(View.GONE);
        secondaryButton.setVisibility(View.GONE);
        text.setText("");
        new Thread(() -> {
            try {
                // Every start: an update of the app may bring new ones.
                copyAssets(getAssets(), "resources", new File(getFilesDir(), "resources"));
            } catch (IOException e) {
                fail(CHOOSE_ZERO_HOUR, getString(R.string.copy_failed, e.getMessage()));
                return;
            }
            runOnUiThread(() -> {
                // Android refuses to open the game while another app is in front.
                if (resumed)
                    openGame();
                else
                    startWhenResumed = true;
            });
        }).start();
    }

    private void openGame() {
        startActivity(new Intent(this, GameActivity.class));
        finish();
    }

    private static void copyAssets(AssetManager assets, String from, File to) throws IOException {
        String[] children = assets.list(from);
        if (children != null && children.length > 0) {
            to.mkdirs();
            for (String child : children)
                copyAssets(assets, from + "/" + child, new File(to, child));
            return;
        }
        try (InputStream in = assets.open(from); OutputStream out = new FileOutputStream(to)) {
            byte[] buffer = new byte[1 << 16];
            for (int count; (count = in.read(buffer)) > 0; )
                out.write(buffer, 0, count);
        }
    }

    /** The folder itself or one directly inside it, like the game looks for it. */
    private File findFolderWith(String name) {
        File root = getExternalFilesDir(null);
        if (hasFile(root, name))
            return root;
        File[] folders = root == null ? null : root.listFiles(File::isDirectory);
        if (folders != null) {
            for (File folder : folders) {
                if (hasFile(folder, name))
                    return folder;
            }
        }
        return null;
    }

    private static boolean hasFile(File folder, String name) {
        String[] files = folder == null ? null : folder.list();
        if (files != null) {
            for (String file : files) {
                if (file.equalsIgnoreCase(name))
                    return true;
            }
        }
        return false;
    }

    @Override
    protected void onActivityResult(int step, int result, Intent data) {
        super.onActivityResult(step, result, data);
        if (step == ALLOW_UPDATES) {
            if (getPackageManager().canRequestPackageInstalls())
                installUpdate();
            return;
        }
        if (result != RESULT_OK || data == null || data.getData() == null || copying)
            return;
        Uri tree = data.getData();
        copying = true;
        stopServer();
        primaryButton.setVisibility(View.GONE);
        secondaryButton.setVisibility(View.GONE);
        text.setText(R.string.reading);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        new Thread(() -> copyGame(step, tree)).start();
    }

    private void copyGame(int step, Uri tree) {
        boolean zeroHour = step == CHOOSE_ZERO_HOUR;
        try {
            List<Entry> files = new ArrayList<>();
            list(tree, DocumentsContract.getTreeDocumentId(tree), "", files);

            String marker = zeroHour ? "inizh.big" : "ini.big";
            boolean found = false;
            boolean baseGame = false;
            long total = 0;
            for (Entry file : files) {
                String path = file.path.toLowerCase(Locale.ROOT);
                found |= path.equals(marker);
                baseGame |= path.equals("ini.big") || path.endsWith("/ini.big");
                total += file.size;
            }
            if (!found) {
                fail(step, getString(zeroHour ? R.string.not_zero_hour : R.string.not_generals));
                return;
            }

            File root = getExternalFilesDir(null);
            long free = root.getUsableSpace();
            if (free < total + (200L << 20)) {
                fail(step, getString(R.string.no_space, total >> 20, free >> 20));
                return;
            }

            // The final name only appears when everything is there, so a broken copy never counts as the game.
            File target = new File(root, zeroHour ? "Zero Hour" : "Generals");
            delete(new File(incomingFolder(), "copy"));
            File partial = new File(incomingFolder(), "copy/" + System.nanoTime());
            long done = 0;
            byte[] buffer = new byte[1 << 20];
            for (Entry file : files) {
                File out = new File(partial, file.path);
                out.getParentFile().mkdirs();
                long start = done;
                try (InputStream in = getContentResolver().openInputStream(file.uri);
                        OutputStream stream = new FileOutputStream(out)) {
                    if (in == null)
                        throw new IOException(file.path);
                    long shown = -1;
                    for (int count; (count = in.read(buffer)) > 0; ) {
                        if (destroyed)
                            return;
                        stream.write(buffer, 0, count);
                        done += count;
                        if (done >> 24 != shown) {
                            shown = done >> 24;
                            show(getString(R.string.copying, file.path, done >> 20, total >> 20));
                        }
                    }
                }
                if (file.size > 0 && done - start != file.size)
                    throw new IOException(file.path);
            }
            removeGame(zeroHour ? "INIZH.big" : "INI.big");
            delete(target);
            if (!partial.renameTo(target))
                throw new IOException(target.getPath());

            boolean needsBase = zeroHour && !baseGame && findFolderWith("INI.big") == null;
            runOnUiThread(() -> {
                copying = false;
                getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                if (needsBase)
                    askFor(CHOOSE_GENERALS);
                else
                    startGame();
            });
        } catch (Exception e) {
            fail(step, getString(R.string.copy_failed, e.getMessage()));
        }
    }

    private void list(Uri tree, String folder, String prefix, List<Entry> files) {
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, folder);
        String[] columns = {
            DocumentsContract.Document.COLUMN_DOCUMENT_ID,
            DocumentsContract.Document.COLUMN_DISPLAY_NAME,
            DocumentsContract.Document.COLUMN_MIME_TYPE,
            DocumentsContract.Document.COLUMN_SIZE
        };
        List<String[]> folders = new ArrayList<>();
        try (Cursor cursor = getContentResolver().query(children, columns, null, null, null)) {
            while (cursor != null && cursor.moveToNext()) {
                String name = cursor.getString(1);
                // A storage provider can return any name; it must stay inside the target folder.
                if (name == null || name.contains("/") || name.equals("..") || name.equals("."))
                    continue;
                if (DocumentsContract.Document.MIME_TYPE_DIR.equals(cursor.getString(2))) {
                    folders.add(new String[] { cursor.getString(0), prefix + name + "/" });
                    continue;
                }
                String lower = name.toLowerCase(Locale.ROOT);
                if (lower.endsWith(".exe") || lower.endsWith(".dll") || lower.endsWith(".msi") || lower.endsWith(".pdf"))
                    continue;
                Entry entry = new Entry();
                entry.uri = DocumentsContract.buildDocumentUriUsingTree(tree, cursor.getString(0));
                entry.path = prefix + name;
                entry.size = cursor.getLong(3);
                files.add(entry);
            }
        }
        for (String[] child : folders)
            list(tree, child[0], child[1], files);
    }

    private static void delete(File file) {
        File[] children = file.listFiles();
        if (children != null) {
            for (File child : children)
                delete(child);
        }
        file.delete();
    }

    private void show(String message) {
        runOnUiThread(() -> text.setText(message));
    }

    private void fail(int step, String message) {
        runOnUiThread(() -> {
            copying = false;
            getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            askFor(step);
            text.setText(message);
        });
    }
}
