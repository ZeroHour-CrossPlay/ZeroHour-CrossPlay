package eu.tigerware.zerohour;

import android.content.Context;
import android.net.wifi.WifiManager;
import android.os.Bundle;
import android.os.Process;

import org.libsdl.app.SDLActivity;

/** Runs the game (libmain.so) in the activity that comes with SDL. */
public class GameActivity extends SDLActivity {
    private WifiManager.MulticastLock multicastLock;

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
        }
    }

    @Override
    protected void onDestroy() {
        if (multicastLock != null && multicastLock.isHeld())
            multicastLock.release();
        boolean finishing = isFinishing();
        super.onDestroy();
        if (finishing)
            Process.killProcess(Process.myPid());
    }
}
