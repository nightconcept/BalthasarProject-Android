package org.belthasar.ct;

import android.os.Bundle;
import android.util.Log;

import org.libsdl.app.SDLActivity;

import java.io.IOException;

// SDL's activity, running libmain.so's SDL_main (src/field.c's main). Its data folder is getExternalFilesDir(null),
// where SetupActivity put the player's files (src/android.c reads the same folder).
public class GameActivity extends SDLActivity {
    // Before super.onCreate, which loads and starts the engine: from here to the end of this process Ember replaces no
    // save (docs/ember-saves.md).
    @Override
    protected void onCreate(Bundle saved) {
        holdSaves();
        super.onCreate(saved);
    }

    private static boolean held;

    private void holdSaves() {
        if (held) return;
        try {
            SaveLock.of(getNoBackupFilesDir()).hold();
            held = true;
        } catch (IOException | RuntimeException e) {
            Log.e("belthasar", "the saves cannot be held: " + e);
        }
    }

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "main" };
    }

    // Android keeps the process after the activity is gone, and the next start would run SDL_main in it again over the
    // last game's globals (a crash at once). super waits for the game to end, so its files are written by then.
    @Override
    protected void onDestroy() {
        super.onDestroy();
        android.os.Process.killProcess(android.os.Process.myPid());
    }
}
