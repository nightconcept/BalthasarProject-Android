package org.belthasar.ct;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.Build;
import android.os.Binder;
import android.os.Bundle;
import android.os.Environment;
import android.os.ParcelFileDescriptor;
import android.util.Log;

import java.io.File;
import java.io.FileNotFoundException;
import java.io.IOException;
import java.util.Arrays;

/**
 * Gives Ember, the owner's launcher, the saves to list, read and replace, and nobody else anything: contract 1 of
 * docs/ember-saves.md. It loads nothing of the game, which runs in another process.
 */
public final class SaveProvider extends ContentProvider {
    private static final int CONTRACT = 1;
    private static final String[] COLUMNS = {"id", "kind", "size", "sha256", "modified", "valid", "needs"};

    private SaveFiles saves;

    @Override
    public boolean onCreate() {
        saves = new SaveFiles(this::folder, SaveLock.of(getContext().getNoBackupFilesDir()), step -> { });
        return true;
    }

    /** The folder of the game's files, as src/android.c and SetupActivity have it. Null while it is not ready. */
    private File folder() {
        final File folder = getContext().getExternalFilesDir(null);
        return folder != null && Environment.MEDIA_MOUNTED.equals(Environment.getExternalStorageState(folder)) ? folder : null;
    }

    private void requireEmber() {
        // hasSigningCertificate is Android 9's. Below it nobody can be checked, so nobody gets in.
        if (Build.VERSION.SDK_INT < 28)
            throw new SecurityException("not allowed");
        final PackageManager packages = getContext().getPackageManager();
        final String[] callers = packages.getPackagesForUid(Binder.getCallingUid());
        if (callers == null || !Arrays.asList(callers).contains(BuildConfig.SAVES_CALLER)
                || !packages.hasSigningCertificate(BuildConfig.SAVES_CALLER, certificate(), PackageManager.CERT_INPUT_SHA256))
            throw new SecurityException("not allowed");
    }

    private static byte[] certificate() {
        final String[] parts = BuildConfig.SAVES_CALLER_CERTIFICATE.split(":");
        final byte[] bytes = new byte[parts.length];
        for (int i = 0; i < parts.length; i++)
            bytes[i] = (byte) Integer.parseInt(parts[i], 16);
        return bytes;
    }

    @Override
    public Cursor query(Uri uri, String[] projection, String selection, String[] arguments, String order) {
        requireEmber();
        if (!"/v1/files".equals(uri.getEncodedPath()))
            throw new IllegalArgumentException("name: only the list of the saves is here");
        try {
            final MatrixCursor rows = new MatrixCursor(COLUMNS);
            for (final SaveFiles.Entry save : saves.list())
                rows.addRow(new Object[] {save.id, SaveFiles.isState(save.id) ? "state" : "slot", save.size, save.sha256, save.modified, save.valid ? 1 : 0, null});
            return rows;
        } catch (SaveFiles.Refused e) {
            throw new IllegalStateException(e.error + ": " + e.getMessage());
        }
    }

    @Override
    public ParcelFileDescriptor openFile(Uri uri, String mode) throws FileNotFoundException {
        requireEmber();
        if (!"r".equals(mode))
            throw new FileNotFoundException("io: a save is only read here");
        final File file;
        try {
            file = saves.open(uri.getEncodedPath());
        } catch (SaveFiles.Refused e) {
            throw new FileNotFoundException(e.error + ": " + e.getMessage());
        }
        if (file == null)
            throw new FileNotFoundException("there is no such save");
        return ParcelFileDescriptor.open(file, ParcelFileDescriptor.MODE_READ_ONLY);
    }

    @Override
    public Bundle call(String method, String argument, Bundle extras) {
        requireEmber();
        if ("hello".equals(method))
            return hello();
        if ("replace".equals(method))
            return replace(argument, extras);
        return null;
    }

    private Bundle hello() {
        final Bundle answer = new Bundle();
        answer.putInt("contract", CONTRACT);
        answer.putString("edition", BuildConfig.VERSION_NAME);
        // A state of another build of the game loads by its save record alone (docs/ember-saves.md), so the header's
        // version is the only one to ask for. No save depends on a mod.
        answer.putInt("state_min", SaveFiles.STATE_VERSION);
        answer.putInt("state_max", SaveFiles.STATE_VERSION);
        answer.putString("addons", null);
        answer.putBoolean("running", saves.isRunning());
        answer.putBoolean("busy", saves.isBusy());
        return answer;
    }

    private Bundle replace(String id, Bundle extras) {
        final Bundle answer = new Bundle();
        try (ParcelFileDescriptor data = extras == null ? null : extras.getParcelable("data")) {
            // A bundle gives 0 for a number that is missing or is no long.
            if (data == null || extras.getString("sha256") == null || !extras.containsKey("size")
                    || extras.getString("expect") == null || extras.getLong("modified") <= 0)
                throw new SaveFiles.Refused("io", "data, sha256, size, expect and modified are needed");
            if (extras.containsKey("picture") || extras.containsKey("picture_sha256") || extras.containsKey("picture_size"))
                throw new SaveFiles.Refused("io", "a state has its picture inside, and a battery save has none");
            final String note = saves.replace(id, new ParcelFileDescriptor.AutoCloseInputStream(data),
                    extras.getString("sha256"), extras.getLong("size"), extras.getString("expect"), extras.getLong("modified"));
            answer.putBoolean("ok", true);
            if (note != null)
                answer.putString("detail", note);
        } catch (SaveFiles.Refused e) {
            refuse(answer, e.error, e.getMessage());
        } catch (IOException | RuntimeException e) {
            // A failure to close what was sent turns no answer.
            if (answer.containsKey("ok"))
                Log.w("SaveProvider", e);
            else
                refuse(answer, "io", e.toString());
        }
        return answer;
    }

    private static void refuse(Bundle answer, String error, String detail) {
        answer.putBoolean("ok", false);
        answer.putString("error", error);
        answer.putString("detail", detail);
    }

    @Override
    public String getType(Uri uri) {
        return null;
    }

    @Override
    public Uri insert(Uri uri, ContentValues values) {
        requireEmber();
        throw new UnsupportedOperationException();
    }

    @Override
    public int update(Uri uri, ContentValues values, String selection, String[] arguments) {
        requireEmber();
        throw new UnsupportedOperationException();
    }

    @Override
    public int delete(Uri uri, String selection, String[] arguments) {
        requireEmber();
        throw new UnsupportedOperationException();
    }
}
