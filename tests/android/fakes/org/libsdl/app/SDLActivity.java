package org.libsdl.app;

import android.content.Context;
import android.os.Bundle;

/** SDL's activity, as much as GameActivity uses. Its onCreate is where the engine starts. */
public class SDLActivity extends Context {
    public static Runnable engine = () -> { };

    protected String[] getLibraries() {
        return null;
    }

    protected void onCreate(Bundle saved) {
        engine.run();
    }

    protected void onDestroy() {
    }
}
