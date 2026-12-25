package eu.tigerware.zerohour;

import android.content.Context;
import android.content.pm.PackageManager;

import java.io.IOException;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** Asks GitHub for the latest release. Android itself installs the app, so this only leads to the download. */
final class UpdateCheck {
    private static final String RELEASES = "https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay/releases/latest";
    static final String DOWNLOAD = RELEASES + "/download/android-arm64-GeneralsXZH.apk";
    private static final Pattern VERSION = Pattern.compile("(\\d{1,4})\\.(\\d{1,4})\\.(\\d{1,4})");
    private static final int TIMEOUT_MS = 2500;

    private UpdateCheck() {
    }

    /** The newer version, or null if there is none or nobody answers. */
    static String findNewer(Context context) {
        try {
            String installed = context.getPackageManager().getPackageInfo(context.getPackageName(), 0).versionName;
            // The page redirects to .../releases/tag/1.6.18
            HttpURLConnection connection = (HttpURLConnection) new URL(RELEASES).openConnection();
            connection.setInstanceFollowRedirects(false);
            connection.setRequestMethod("HEAD");
            connection.setConnectTimeout(TIMEOUT_MS);
            connection.setReadTimeout(TIMEOUT_MS);
            String target = connection.getHeaderField("Location");
            connection.disconnect();
            int tag = target == null ? -1 : target.lastIndexOf("/tag/");
            return tag < 0 ? null : newer(target.substring(tag + 5), installed);
        } catch (IOException | PackageManager.NameNotFoundException e) {
            return null;
        }
    }

    private static String newer(String tag, String installed) {
        Matcher latest = VERSION.matcher(tag);
        Matcher current = VERSION.matcher(installed == null ? "" : installed);
        if (!latest.lookingAt() || !current.lookingAt())
            return null;
        for (int i = 1; i <= 3; ++i) {
            int difference = Integer.compare(Integer.parseInt(latest.group(i)), Integer.parseInt(current.group(i)));
            if (difference != 0)
                return difference > 0 ? latest.group() : null;
        }
        return null;
    }
}
