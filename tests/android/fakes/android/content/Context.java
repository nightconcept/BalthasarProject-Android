package android.content;

import android.content.pm.PackageManager;

import java.io.File;

public class Context {
    public final PackageManager packages = new PackageManager();
    public File files, inside;

    public PackageManager getPackageManager() {
        return packages;
    }

    public File getExternalFilesDir(String kind) {
        return files;
    }

    public File getNoBackupFilesDir() {
        return inside;
    }
}
