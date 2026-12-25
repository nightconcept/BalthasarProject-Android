package org.belthasar.ct;

import org.libsdl.app.SDLActivity;

// SDL's activity, running libmain.so's SDL_main (src/field.c's main). Its data folder is getExternalFilesDir(null),
// where SetupActivity put the player's files (src/android.c reads the same folder).
public class GameActivity extends SDLActivity {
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
