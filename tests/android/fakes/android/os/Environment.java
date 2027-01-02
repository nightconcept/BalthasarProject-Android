package android.os;

import java.io.File;

public class Environment {
    public static final String MEDIA_MOUNTED = "mounted";
    public static String state = MEDIA_MOUNTED;

    public static String getExternalStorageState(File path) {
        return state;
    }
}
