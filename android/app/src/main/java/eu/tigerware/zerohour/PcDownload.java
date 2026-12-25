package eu.tigerware.zerohour;

import android.net.Uri;

import java.io.BufferedReader;
import java.io.EOFException;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

/**
 * Fetches the game from ZeroHour CrossPlay on the PC, whose "Copy to phone" window shows a QR code that leads here
 * (PhoneTransfer.cpp has the other side). Files that are already complete are kept, so a second try goes on.
 */
class PcDownload {
    interface Listener {
        void onProgress(long doneBytes, long totalBytes);
    }

    /** The phone has too little space; the numbers are bytes. */
    static class NoSpaceException extends IOException {
        final long needed;
        final long free;

        NoSpaceException(long needed, long free) {
            this.needed = needed;
            this.free = free;
        }
    }

    /** The PC does not know this code (any more). */
    static class RefusedException extends IOException {
    }

    private static class RemoteFile {
        int index;
        String path;
        long size;
    }

    private static final int WORKERS = 3;
    private static final int ATTEMPTS = 6;
    private static final int TIMEOUT_MS = 20 * 1000;
    private static final long RESERVED_SPACE = 200L << 20;

    private final String base;
    private final File folder;
    private final Listener listener;
    private final List<RemoteFile> queue = new ArrayList<>();
    private IOException problem;
    private long done;
    private long total;
    private long shown = -1;
    private volatile boolean stopped;

    PcDownload(String base, File folder, Listener listener) {
        this.base = base;
        this.folder = folder;
        this.listener = listener;
    }

    /** The PC's address, or null if the link does not lead to a device in the own network. */
    static String parse(Uri link) {
        if (link == null || !"zerohour".equals(link.getScheme()) || link.getHost() == null || link.getPath() == null)
            return null;
        String[] parts = link.getHost().split("\\.", -1);
        if (parts.length != 4 || link.getPort() <= 0 || !link.getPath().matches("/[0-9a-f]{8}"))
            return null;
        int[] numbers = new int[4];
        for (int i = 0; i < 4; ++i) {
            if (!parts[i].matches("[0-9]{1,3}") || (numbers[i] = Integer.parseInt(parts[i])) > 255)
                return null;
        }
        boolean local = numbers[0] == 192 && numbers[1] == 168 || numbers[0] == 10
                || numbers[0] == 172 && numbers[1] >= 16 && numbers[1] < 32;
        return local ? "http://" + link.getHost() + ":" + link.getPort() + link.getPath() : null;
    }

    void stop() {
        stopped = true;
    }

    /** Returns when every file is there. */
    void run() throws IOException {
        List<RemoteFile> files = readList();
        removeOthers(files);
        for (RemoteFile file : files) {
            total += file.size;
            File target = new File(folder, file.path);
            if (target.isFile() && target.length() == file.size)
                done += file.size;
            else
                queue.add(file);
        }
        long free = folder.getUsableSpace() - RESERVED_SPACE;
        if (total - done > free)
            throw new NoSpaceException(total - done, Math.max(0, free));
        // Tells the PC where its progress starts.
        open("/files?have=" + done, 0).disconnect();
        progress(0);

        List<Thread> workers = new ArrayList<>();
        for (int i = 0; i < WORKERS; ++i) {
            Thread worker = new Thread(this::work, "pc-download");
            workers.add(worker);
            worker.start();
        }
        try {
            for (Thread worker : workers)
                worker.join();
        } catch (InterruptedException e) {
            stop();
        }
        synchronized (this) {
            if (problem != null)
                throw problem;
        }
        if (stopped)
            throw new IOException("stopped");
    }

    /** Files of an earlier copy that was not finished, perhaps from another PC or with a mod. */
    private void removeOthers(List<RemoteFile> files) {
        Set<File> wanted = new HashSet<>();
        for (RemoteFile file : files)
            wanted.add(new File(folder, file.path));
        removeOthers(folder, wanted);
    }

    private static void removeOthers(File folder, Set<File> wanted) {
        File[] children = folder.listFiles();
        if (children == null)
            return;
        for (File child : children) {
            if (child.isDirectory())
                removeOthers(child, wanted);
            else if (!wanted.contains(child))
                child.delete();
        }
    }

    /** Only information for the window on the PC. */
    void reportDone() {
        try {
            HttpURLConnection connection = (HttpURLConnection) new URL(base + "/done").openConnection();
            connection.setConnectTimeout(TIMEOUT_MS);
            connection.setReadTimeout(TIMEOUT_MS);
            connection.setRequestMethod("POST");
            connection.setFixedLengthStreamingMode(0);
            connection.setDoOutput(true);
            connection.getResponseCode();
            connection.disconnect();
        } catch (IOException ignored) {
        }
    }

    private HttpURLConnection open(String action, long start) throws IOException {
        HttpURLConnection connection = (HttpURLConnection) new URL(base + action).openConnection();
        connection.setConnectTimeout(TIMEOUT_MS);
        connection.setReadTimeout(TIMEOUT_MS);
        connection.setRequestProperty("Accept-Encoding", "identity");
        if (start > 0)
            connection.setRequestProperty("Range", "bytes=" + start + "-");
        int expected = start > 0 ? 206 : 200;
        int status = connection.getResponseCode();
        if (status != expected) {
            connection.disconnect();
            if (status == 403 || status == 404)
                throw new RefusedException();
            throw new IOException("HTTP " + status);
        }
        return connection;
    }

    private List<RemoteFile> readList() throws IOException {
        List<RemoteFile> files = new ArrayList<>();
        HttpURLConnection connection = open("/files", 0);
        try (BufferedReader in = new BufferedReader(new InputStreamReader(connection.getInputStream(), StandardCharsets.UTF_8))) {
            for (String line; (line = in.readLine()) != null; ) {
                int tab = line.indexOf('\t');
                RemoteFile file = new RemoteFile();
                file.index = files.size();
                try {
                    file.size = Long.parseLong(line.substring(0, Math.max(0, tab)));
                } catch (NumberFormatException e) {
                    throw new IOException(line);
                }
                file.path = line.substring(tab + 1);
                if (file.size < 0 || !TransferServer.isGamePath(file.path))
                    throw new IOException(file.path);
                files.add(file);
            }
        } finally {
            connection.disconnect();
        }
        if (files.isEmpty())
            throw new EOFException();
        return files;
    }

    private void work() {
        try {
            for (RemoteFile file; (file = next()) != null; )
                fetch(file);
        } catch (IOException e) {
            synchronized (this) {
                if (problem == null)
                    problem = e;
            }
            stop();
        }
    }

    private synchronized RemoteFile next() {
        return stopped || queue.isEmpty() ? null : queue.remove(0);
    }

    private void fetch(RemoteFile file) throws IOException {
        File target = new File(folder, file.path);
        target.getParentFile().mkdirs();
        // The real name only appears when the file is complete.
        File partial = new File(folder, file.path + ".part");
        partial.delete();
        int failures = 0;
        do {
            long start = partial.length();
            try {
                receive(file, partial, start);
            } catch (RefusedException e) {
                throw e;
            } catch (IOException e) {
                if (stopped)
                    return;
                failures = partial.length() > start ? 1 : failures + 1;
                if (failures >= ATTEMPTS)
                    throw e;
                try {
                    Thread.sleep(1000L * failures);
                } catch (InterruptedException ignored) {
                }
            }
        } while (!stopped && !(partial.exists() && partial.length() == file.size));
        if (!stopped && !partial.renameTo(target))
            throw new IOException(target.getPath());
    }

    private void receive(RemoteFile file, File partial, long start) throws IOException {
        HttpURLConnection connection = open("/get?n=" + file.index, start);
        try (InputStream in = connection.getInputStream(); OutputStream out = new FileOutputStream(partial, true)) {
            byte[] buffer = new byte[1 << 18];
            for (long left = file.size - start; left > 0; ) {
                int count = in.read(buffer, 0, (int) Math.min(left, buffer.length));
                if (count < 0 || stopped)
                    throw new EOFException(file.path);
                out.write(buffer, 0, count);
                left -= count;
                progress(count);
            }
        } finally {
            connection.disconnect();
        }
    }

    private synchronized void progress(int count) {
        done += count;
        if (done >> 23 != shown) {
            shown = done >> 23;
            listener.onProgress(done, total);
        }
    }
}
