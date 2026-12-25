package eu.tigerware.zerohour;

import java.io.BufferedInputStream;
import java.io.ByteArrayOutputStream;
import java.io.EOFException;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.NetworkInterface;
import java.net.ServerSocket;
import java.net.Socket;
import java.net.URLDecoder;
import java.nio.charset.StandardCharsets;
import java.security.SecureRandom;
import java.util.Collections;
import java.util.Locale;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * Small web server for the setup screen: a browser on the PC opens its page, the player chooses the game folder
 * there and the page sends the files. It only takes files for the two game folders, and only with the code that
 * is part of the address on the screen.
 *
 *   GET  /code             the page
 *   GET  /code/state       the files that are already here, so a broken transfer goes on where it stopped
 *   PUT  /code/file?path=  one file
 *   DELETE /code/file?path=  a file that is not part of the chosen game
 *   POST /code/done        everything is sent
 */
class TransferServer {
    static final String ZERO_HOUR = "Zero Hour";
    static final String GENERALS = "Generals";

    interface Listener {
        void onProgress(long receivedBytes);

        /** Moves the files to their final place. A returned text is shown on the PC, null means everything is fine. */
        String onDone(File folder);
    }

    private static final int FIRST_PORT = 8080;
    private static final int MAX_WRONG_CODES = 20;
    private static final int MAX_CONNECTIONS = 12;
    private static final int TIMEOUT_MS = 60 * 1000;
    private static final long RESERVED_SPACE = 200L << 20;

    private final byte[] page;
    private final File folder;
    private final Listener listener;
    private final ServerSocket socket;
    private final String code = String.format(Locale.ROOT, "%04d", new SecureRandom().nextInt(10000));
    private final AtomicInteger wrongCodes = new AtomicInteger();
    private final AtomicInteger connections = new AtomicInteger();
    private final Object doneLock = new Object();
    private long received;
    private long shown = -1;
    private boolean finished;
    private volatile boolean stopped;

    TransferServer(byte[] page, File folder, Listener listener) throws IOException {
        this.page = page;
        this.folder = folder;
        this.listener = listener;
        folder.mkdirs(); // A missing folder has no free space.
        ServerSocket opened = null;
        for (int port = FIRST_PORT; opened == null; ++port) {
            try {
                opened = new ServerSocket(port);
            } catch (IOException e) {
                if (port >= FIRST_PORT + 20)
                    throw e;
            }
        }
        socket = opened;
        received = size(folder);
        new Thread(this::accept, "transfer").start();
    }

    void stop() {
        stopped = true;
        try {
            socket.close();
        } catch (IOException ignored) {
        }
    }

    /** What the player types into the browser, or null without a local network. */
    String getAddress() {
        String host = findLocalAddress();
        return host == null ? null : host + ":" + socket.getLocalPort() + "/" + code;
    }

    private static String findLocalAddress() {
        String best = null;
        int bestRank = 0;
        try {
            for (NetworkInterface network : Collections.list(NetworkInterface.getNetworkInterfaces())) {
                String name = network.getName();
                // Mobile data and VPNs do not lead to the PC.
                if (!network.isUp() || network.isLoopback() || network.isPointToPoint() || name.startsWith("rmnet"))
                    continue;
                int rank = name.startsWith("wlan") || name.startsWith("eth") ? 2 : 1;
                for (InetAddress address : Collections.list(network.getInetAddresses())) {
                    if (address instanceof Inet4Address && !address.isLinkLocalAddress() && rank > bestRank) {
                        best = address.getHostAddress();
                        bestRank = rank;
                    }
                }
            }
        } catch (IOException ignored) {
        }
        return best;
    }

    private void accept() {
        while (!stopped) {
            try {
                Socket client = socket.accept();
                if (connections.incrementAndGet() > MAX_CONNECTIONS) {
                    connections.decrementAndGet();
                    client.close();
                    continue;
                }
                new Thread(() -> serve(client), "transfer-client").start();
            } catch (IOException e) {
                if (!stopped)
                    pause();
            }
        }
    }

    private static void pause() {
        try {
            Thread.sleep(200);
        } catch (InterruptedException ignored) {
        }
    }

    private void serve(Socket client) {
        try (Socket closing = client) {
            client.setSoTimeout(TIMEOUT_MS);
            client.setTcpNoDelay(true);
            InputStream in = new BufferedInputStream(client.getInputStream(), 1 << 16);
            OutputStream out = client.getOutputStream();
            while (!stopped && answer(in, out)) {
            }
        } catch (IOException ignored) {
            // The page sends the file again.
        } finally {
            connections.decrementAndGet();
        }
    }

    /** Returns false if the connection cannot be used for another request. */
    private boolean answer(InputStream in, OutputStream out) throws IOException {
        String request = readLine(in);
        if (request == null)
            return false;
        long length = 0;
        boolean waits = false;
        for (String line; (line = readLine(in)) != null && !line.isEmpty(); ) {
            String header = line.toLowerCase(Locale.ROOT);
            if (header.startsWith("content-length:"))
                length = parseLength(header.substring(15).trim());
            else if (header.startsWith("transfer-encoding:"))
                length = -1;
            else if (header.startsWith("expect:"))
                waits = true;
        }
        String[] parts = request.split(" ");
        if (parts.length != 3 || length < 0)
            return send(out, 400, "text/plain", "Bad request", false);

        String method = parts[0];
        int queryStart = parts[1].indexOf('?');
        String path = queryStart < 0 ? parts[1] : parts[1].substring(0, queryStart);
        String query = queryStart < 0 ? "" : parts[1].substring(queryStart + 1);

        // The address is easy to type and therefore easy to guess, so guessing ends soon.
        if (wrongCodes.get() >= MAX_WRONG_CODES)
            return send(out, 403, "text/plain", "Too many wrong codes. Close the app on the phone and open it again.", false);
        if (!path.equals("/" + code) && !path.startsWith("/" + code + "/")) {
            if (!path.equals("/favicon.ico"))
                wrongCodes.incrementAndGet();
            return send(out, 404, "text/plain", "Please type the address exactly as the phone shows it.", false);
        }
        String action = path.substring(code.length() + 1);

        boolean sendsFile = method.equals("PUT");
        if ((sendsFile || method.equals("DELETE")) && action.equals("/file") && query.startsWith("path=")) {
            File target = resolve(URLDecoder.decode(query.substring(5), "UTF-8"));
            if (target == null)
                return send(out, 400, "text/plain", "Unexpected file", false);
            if (!sendsFile)
                return send(out, target.delete() ? 200 : 404, "text/plain", "", length == 0);
            if (folder.getUsableSpace() < length + RESERVED_SPACE)
                return send(out, 507, "text/plain", "The phone does not have enough free space.", false);
            if (waits)
                out.write("HTTP/1.1 100 Continue\r\n\r\n".getBytes(StandardCharsets.US_ASCII));
            receive(in, target, length);
            return send(out, 200, "text/plain", "ok", true);
        }
        if (length > 0)
            return send(out, 400, "text/plain", "Bad request", false);
        if (method.equals("GET") && (action.isEmpty() || action.equals("/")))
            return send(out, 200, "text/html; charset=utf-8", page, true);
        if (method.equals("GET") && action.equals("/state")) {
            StringBuilder files = new StringBuilder();
            describe(folder, "", files);
            return send(out, 200, "application/json", "{\"free\":" + Math.max(0, folder.getUsableSpace() - RESERVED_SPACE)
                    + ",\"files\":{" + files + "}}", true);
        }
        if (method.equals("POST") && action.equals("/done")) {
            synchronized (doneLock) {
                String problem = finished ? null : listener.onDone(folder);
                finished |= problem == null;
                return send(out, problem == null ? 200 : 409, "text/plain", problem == null ? "ok" : problem, false);
            }
        }
        return send(out, 404, "text/plain", "Not found", false);
    }

    private static long parseLength(String text) {
        try {
            return Long.parseLong(text);
        } catch (NumberFormatException e) {
            return -1;
        }
    }

    /** False for everything that is not a plain path inside one of the two game folders. */
    static boolean isGamePath(String path) {
        String[] names = path.split("/", -1);
        if (names.length < 2 || !names[0].equals(ZERO_HOUR) && !names[0].equals(GENERALS))
            return false;
        for (String name : names) {
            if (name.isEmpty() || name.equals(".") || name.equals("..") || name.endsWith(".part") || name.matches(".*[\\\\:\\x00-\\x1f].*"))
                return false;
        }
        return true;
    }

    private File resolve(String path) {
        return isGamePath(path) ? new File(folder, path) : null;
    }

    private void receive(InputStream in, File target, long length) throws IOException {
        target.getParentFile().mkdirs();
        // The real name only appears when the file is complete.
        File partial = File.createTempFile("file", ".part", target.getParentFile());
        try {
            try (OutputStream file = new FileOutputStream(partial)) {
                byte[] buffer = new byte[1 << 18];
                for (long left = length; left > 0; ) {
                    int count = in.read(buffer, 0, (int) Math.min(left, buffer.length));
                    if (count < 0)
                        throw new EOFException();
                    file.write(buffer, 0, count);
                    left -= count;
                    progress(count);
                }
            }
            if (stopped || !partial.renameTo(target))
                throw new IOException(target.getPath());
        } finally {
            partial.delete();
        }
    }

    private synchronized void progress(int count) {
        received += count;
        if (received >> 23 != shown) {
            shown = received >> 23;
            listener.onProgress(received);
        }
    }

    private static void describe(File folder, String prefix, StringBuilder out) {
        File[] children = folder.listFiles();
        if (children == null)
            return;
        for (File child : children) {
            if (child.isDirectory()) {
                describe(child, prefix + child.getName() + "/", out);
            } else if (!child.getName().endsWith(".part")) {
                if (out.length() > 0)
                    out.append(',');
                out.append('"').append((prefix + child.getName()).replace("\"", "\\\"")).append("\":").append(child.length());
            }
        }
    }

    private static long size(File file) {
        File[] children = file.listFiles();
        if (children == null)
            return file.length();
        long total = 0;
        for (File child : children)
            total += size(child);
        return total;
    }

    private static String readLine(InputStream in) throws IOException {
        ByteArrayOutputStream line = new ByteArrayOutputStream();
        for (int c; (c = in.read()) != '\n'; ) {
            if (c < 0)
                return null;
            if (line.size() > 8192)
                throw new IOException("Line too long");
            if (c != '\r')
                line.write(c);
        }
        return new String(line.toByteArray(), StandardCharsets.UTF_8);
    }

    private static boolean send(OutputStream out, int status, String type, String text, boolean keep) throws IOException {
        return send(out, status, type, text.getBytes(StandardCharsets.UTF_8), keep);
    }

    private static boolean send(OutputStream out, int status, String type, byte[] body, boolean keep) throws IOException {
        String head = "HTTP/1.1 " + status + (status == 200 ? " OK" : " Error") + "\r\nContent-Type: " + type
                + "\r\nContent-Length: " + body.length + "\r\nCache-Control: no-store\r\nConnection: "
                + (keep ? "keep-alive" : "close") + "\r\n\r\n";
        out.write(head.getBytes(StandardCharsets.US_ASCII));
        out.write(body);
        out.flush();
        return keep;
    }
}
