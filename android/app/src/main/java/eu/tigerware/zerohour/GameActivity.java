package eu.tigerware.zerohour;

import android.content.Context;
import android.content.Intent;
import android.net.wifi.WifiManager;
import android.os.Bundle;
import android.os.PowerManager;
import android.os.Process;

import org.libsdl.app.SDLActivity;

/** Runs the game (libmain.so) in the activity that comes with SDL. */
public class GameActivity extends SDLActivity {
    /** The lobby and the match in the background (SDL3Mobile.cpp), the longest pause by the host, and a little more to say goodbye. */
    private static final long BACKGROUND_TIME_MS = (10 + 3 + 10 + 1) * 60 * 1000;

    private WifiManager.MulticastLock multicastLock;
    private WifiManager.WifiLock wifiLock;
    private PowerManager.WakeLock wakeLock;
    private boolean networkGameRunning;

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL3", "main" };
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        WifiManager wifi = (WifiManager) getApplicationContext().getSystemService(Context.WIFI_SERVICE);
        if (wifi != null) {
            multicastLock = wifi.createMulticastLock("zerohour-lan");
            multicastLock.acquire();
            wifiLock = wifi.createWifiLock(WifiManager.WIFI_MODE_FULL_HIGH_PERF, "zerohour:match");
        }
        wakeLock = getSystemService(PowerManager.class).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "zerohour:match");
        wakeLock.setReferenceCounted(false);
    }

    /** Called by the game when the player enters and leaves an online lobby or a network match. */
    @SuppressWarnings("unused")
    public void setNetworkGameRunning(boolean running) {
        runOnUiThread(() -> {
            networkGameRunning = running;
            Intent service = new Intent(this, MatchService.class);
            if (!running) {
                stopService(service);
                releaseLocks();
            } else if (hasWindowFocus()) {
                // Android refuses this while the app is in the background.
                startForegroundService(service);
            }
        });
    }

    /** Called by the game when the player wants the update. */
    @SuppressWarnings("unused")
    public void installUpdate() {
        runOnUiThread(() -> startActivity(new Intent(this, SetupActivity.class)
                .putExtra(SetupActivity.INSTALL_UPDATE, true)
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK)));
    }

    /** SDL reports the background only after the drawing surface is gone, and drawing without one crashes. */
    private static native void setPaused(boolean paused);

    @Override
    protected void onPause() {
        setPaused(true);
        if (networkGameRunning) {
            wakeLock.acquire(BACKGROUND_TIME_MS);
            if (wifiLock != null && !wifiLock.isHeld())
                wifiLock.acquire();
        }
        super.onPause();
    }

    @Override
    protected void onResume() {
        releaseLocks();
        super.onResume();
        setPaused(false);
    }

    private void releaseLocks() {
        if (wakeLock != null && wakeLock.isHeld())
            wakeLock.release();
        if (wifiLock != null && wifiLock.isHeld())
            wifiLock.release();
    }

    @Override
    protected void onDestroy() {
        if (multicastLock != null && multicastLock.isHeld())
            multicastLock.release();
        releaseLocks();
        stopService(new Intent(this, MatchService.class));
        boolean finishing = isFinishing();
        super.onDestroy();
        if (finishing)
            Process.killProcess(Process.myPid());
    }
}
