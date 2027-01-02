package dev.solivan.ctsavecaller;

import android.app.Activity;
import android.app.Instrumentation;
import android.content.ContentProviderClient;
import android.content.ContentValues;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.DeadObjectException;
import android.os.ParcelFileDescriptor;
import android.os.SystemClock;

import java.io.File;
import java.io.FileInputStream;
import java.io.InputStream;
import java.security.MessageDigest;
import java.util.TreeMap;

/**
 * Calls the saves of a test build in Ember's place, with an unstable client as Ember does. It has no window:
 *
 *   adb shell am instrument -w -r -e do hello dev.solivan.ctsavecaller/.SaveCaller
 *
 * do is hello, list, read (-e id), replace (-e id, data, expect, modified), others, watch (-e seconds) or swap (-e id,
 * data, data2, seconds: replaces for some seconds while the app is killed from outside). data names a file in this
 * app's own folder of the shared storage.
 */
public final class SaveCaller extends Instrumentation {
    private static final String AUTHORITY = "dev.solivan.savetest.saves";
    private static final Uri FILES = Uri.parse("content://" + AUTHORITY + "/v1/files");

    private Bundle asked;
    private final StringBuilder told = new StringBuilder();

    private interface Ask {
        Object ask() throws Exception;
    }

    @Override
    public void onCreate(Bundle arguments) {
        super.onCreate(arguments);
        asked = arguments;
        start();
    }

    @Override
    public void onStart() {
        getTargetContext().getExternalFilesDir(null);
        try {
            work(asked.getString("do"));
        } catch (Exception e) {
            tell(e.getClass().getSimpleName() + ": " + e.getMessage());
        }
        final Bundle result = new Bundle();
        result.putString("answer", told.toString());
        finish(Activity.RESULT_OK, result);
    }

    private void tell(Object line) {
        told.append('\n').append(line);
    }

    /** Waits for an app that was ended this moment. */
    private ContentProviderClient client() throws InterruptedException {
        for (int i = 0; i < 500; i++) {
            final ContentProviderClient client = getTargetContext().getContentResolver().acquireUnstableContentProviderClient(AUTHORITY);
            if (client != null)
                return client;
            Thread.sleep(20);
        }
        throw new IllegalStateException("there is no provider " + AUTHORITY);
    }

    private void work(String what) throws Exception {
        if ("watch".equals(what)) {
            watch();
            return;
        }
        if ("swap".equals(what)) {
            swap();
            return;
        }
        try (ContentProviderClient client = client()) {
            final long began = SystemClock.elapsedRealtime();
            if ("hello".equals(what))
                tell(values(client.call("hello", null, null)));
            else if ("list".equals(what))
                list(client);
            else if ("read".equals(what))
                try (ParcelFileDescriptor file = client.openFile(uri(asked.getString("id")), "r"); InputStream in = new FileInputStream(file.getFileDescriptor())) {
                    tell(sha256(in));
                }
            else if ("replace".equals(what))
                tell(replace(client, asked.getString("id"), file("data"), asked.getString("expect", ""), Long.parseLong(asked.getString("modified"))));
            else
                others(client);
            tell("ms " + (SystemClock.elapsedRealtime() - began));
        }
    }

    private static Uri uri(String id) {
        final Uri.Builder uri = FILES.buildUpon();
        for (final String part : id.split("/"))
            uri.appendPath(part);
        return uri.build();
    }

    private File file(String name) {
        return new File(getTargetContext().getExternalFilesDir(null), asked.getString(name));
    }

    private static TreeMap<String, Object> values(Bundle bundle) {
        final TreeMap<String, Object> values = new TreeMap<>();
        for (final String key : bundle.keySet())
            values.put(key, bundle.get(key));
        return values;
    }

    private void list(ContentProviderClient client) throws Exception {
        try (Cursor rows = client.query(FILES, null, null, null, null)) {
            while (next(rows)) {
                final StringBuilder row = new StringBuilder();
                for (int i = 0; i < rows.getColumnCount(); i++)
                    row.append(rows.getColumnName(i)).append('=').append(rows.getString(i)).append(' ');
                tell(row);
            }
        }
    }

    /** The rows are fetched at the first move: of a provider that died in between, Android tells only that there are none. */
    private static boolean next(Cursor rows) throws DeadObjectException {
        if (rows.moveToNext())
            return true;
        if (rows.getPosition() < rows.getCount())
            throw new DeadObjectException();
        return false;
    }

    private static TreeMap<String, Object> replace(ContentProviderClient client, String id, File data, String expect, long modified) throws Exception {
        final Bundle request = new Bundle();
        try (InputStream in = new FileInputStream(data)) {
            request.putString("sha256", sha256(in));
        }
        request.putLong("size", data.length());
        request.putString("expect", expect);
        request.putLong("modified", modified);
        try (ParcelFileDescriptor file = ParcelFileDescriptor.open(data, ParcelFileDescriptor.MODE_READ_ONLY)) {
            request.putParcelable("data", file);
            return values(client.call("replace", id, request));
        }
    }

    private void others(ContentProviderClient client) {
        door("insert", () -> client.insert(FILES, new ContentValues()));
        door("update", () -> client.update(FILES, new ContentValues(), null, null));
        door("delete", () -> client.delete(FILES, null, null));
        door("write", () -> client.openFile(uri("ct_sram.srm"), "w"));
        door("settings", () -> client.openFile(uri("ct_settings.ini"), "r"));
        door("unknown", () -> client.call("erase", null, null));
    }

    private void door(String name, Ask ask) {
        try {
            tell(name + ": answered " + ask.ask());
        } catch (Exception e) {
            tell(name + ": " + e.getClass().getSimpleName() + ": " + e.getMessage());
        }
    }

    /** What running was told in turn, and how often the provider died under a call. */
    private void watch() throws Exception {
        final long began = SystemClock.elapsedRealtime(), until = began + 1000 * Long.parseLong(asked.getString("seconds"));
        String last = "";
        while (SystemClock.elapsedRealtime() < until) {
            String now;
            try (ContentProviderClient client = client()) {
                now = String.valueOf(client.call("hello", null, null).get("running"));
            } catch (DeadObjectException e) {
                now = "died";
            }
            if (!now.equals(last))
                tell((SystemClock.elapsedRealtime() - began) + " ms running " + now);
            last = now;
            Thread.sleep(50);
        }
    }

    /** After each death of the provider the save has to be one of the two, whole, and alone. */
    private void swap() throws Exception {
        final String id = asked.getString("id");
        final File[] data = {file("data"), file("data2")};
        final String[] sums = new String[2];
        for (int i = 0; i < 2; i++)
            try (InputStream in = new FileInputStream(data[i])) {
                sums[i] = sha256(in);
            }
        final long until = SystemClock.elapsedRealtime() + 1000 * Long.parseLong(asked.getString("seconds"));
        int placed = 0, died = 0, old = 0, next = 0;
        String present = "";
        while (SystemClock.elapsedRealtime() < until) {
            final int wanted = present.equals(sums[0]) ? 1 : 0;
            try (ContentProviderClient client = client()) {
                final TreeMap<String, Object> answer = replace(client, id, data[wanted], present, 1700000000000L);
                if (!Boolean.TRUE.equals(answer.get("ok"))) {
                    tell("refused: " + answer);
                    break;
                }
                placed++;
                present = sums[wanted];
            } catch (DeadObjectException e) {
                died++;
                String found = null;
                while (found == null)
                    try (ContentProviderClient client = client(); Cursor rows = client.query(FILES, null, null, null, null)) {
                        String told = "";
                        while (next(rows))
                            if (rows.getString(0).equals(id))
                                told = rows.getInt(5) == 1 ? rows.getString(3) : "damaged";
                        found = told;
                    } catch (DeadObjectException again) {
                        // Asked again.
                    }
                if (found.equals(present)) {
                    old++;
                } else if (found.equals(sums[wanted])) {
                    next++;
                } else {
                    tell("WRONG: the save is " + found);
                    break;
                }
                present = found;
            }
        }
        tell("placed " + placed + ", died " + died + ", then the old one " + old + " times and the new one " + next + " times");
    }

    private static String sha256(InputStream in) throws Exception {
        final MessageDigest digest = MessageDigest.getInstance("SHA-256");
        final byte[] buffer = new byte[1 << 16];
        for (int got; (got = in.read(buffer)) != -1; )
            digest.update(buffer, 0, got);
        final StringBuilder text = new StringBuilder();
        for (final byte value : digest.digest())
            text.append(String.format("%02x", value));
        return text.toString();
    }
}
