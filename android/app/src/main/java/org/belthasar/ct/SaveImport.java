package org.belthasar.ct;

import android.system.ErrnoException;
import android.system.Os;
import android.system.OsConstants;

import java.io.File;
import java.io.FileDescriptor;
import java.io.FileOutputStream;
import java.io.IOException;

/**
 * The setup screen's import of a battery save: on the disk, then over the old one in one step, with the saves held as
 * the game holds them, so that no replace of Ember's runs through it (docs/ember-saves.md).
 */
final class SaveImport {
    static void place(File fresh, File to, SaveLock lock) throws IOException {
        try (FileOutputStream out = new FileOutputStream(fresh, true)) {
            Os.fsync(out.getFD());
        } catch (ErrnoException e) {
            throw new IOException("cannot write " + fresh + ": " + e.getMessage());
        }
        lock.hold();
        try {
            Os.rename(fresh.getPath(), to.getPath());
            final FileDescriptor folder = Os.open(to.getParent(), OsConstants.O_RDONLY, 0);
            try {
                Os.fsync(folder);
            } finally {
                Os.close(folder);
            }
        } catch (ErrnoException e) {
            if (fresh.exists())
                throw new IOException("cannot write " + to + ": " + e.getMessage());
            // The save is in place. A storage that forces no folder to disk is no failure of the import.
        } finally {
            lock.release();
        }
    }
}
