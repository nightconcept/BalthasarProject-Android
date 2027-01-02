package org.belthasar.ct;

import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.channels.FileChannel;
import java.nio.channels.FileLock;

/**
 * Keeps SaveProvider from replacing a save while the game may read or write one (docs/ember-saves.md). The
 * game and the provider are processes of their own, so this is a lock of the system's on a file: the program
 * shares it, the provider takes it alone, and the system gives it back when a process ends, however it ends.
 *
 * One object for each process: the system takes a lock away when the process closes the file anywhere.
 */
final class SaveLock {
    /** Android takes an app for hung whose main thread waits 5 seconds. */
    static final long MOST_WAIT_MS = 4000;
    /** The provider changes nothing any more once it has had the lock for so long: a game may have stopped waiting. */
    static final long MOST_WORK_MS = 3000;

    private final File file;
    private FileChannel channel;
    private FileLock lock;
    private int holders;

    SaveLock(File file) {
        this.file = file;
    }

    private static SaveLock ofProcess;

    static synchronized SaveLock of(File folder) {
        if (ofProcess == null)
            ofProcess = new SaveLock(new File(folder, "saves.lock"));
        return ofProcess;
    }

    private FileChannel open() throws IOException {
        if (channel == null)
            channel = new RandomAccessFile(file, "rw").getChannel();
        return channel;
    }

    /**
     * The program uses the saves from here on. Waits for a replace that is under way, which is nearly never, and not
     * for ever: when the storage is that slow, the lock follows as soon as it is free.
     */
    synchronized void hold() throws IOException {
        if (holders++ > 0)
            return;
        try {
            lockOrFollow();
        } catch (IOException | RuntimeException e) {
            // Nothing is held: the next hold has to lock, not count on this one.
            holders--;
            throw e;
        }
    }

    private void lockOrFollow() throws IOException {
        final long until = System.nanoTime() + MOST_WAIT_MS * 1000000;
        while ((lock = open().tryLock(0, 1, true)) == null) {
            if (System.nanoTime() > until) {
                final Thread later = new Thread(this::holdLater, "saves-lock");
                later.setDaemon(true);
                later.start();
                return;
            }
            try {
                Thread.sleep(5);
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
                return;
            }
        }
    }

    private void holdLater() {
        while (true) {
            synchronized (this) {
                try {
                    if (holders == 0 || lock != null || (lock = open().tryLock(0, 1, true)) != null)
                        return;
                } catch (IOException e) {
                    return;
                }
            }
            try {
                Thread.sleep(5);
            } catch (InterruptedException e) {
                return;
            }
        }
    }

    synchronized void release() throws IOException {
        if (holders == 0 || --holders > 0)
            return;
        giveBack();
    }

    /** For the provider: false while the program runs. Only the provider's process may ask, one thread at a time. */
    synchronized boolean take() throws IOException {
        lock = open().tryLock(0, 1, false);
        return lock != null;
    }

    synchronized void giveBack() throws IOException {
        final FileLock held = lock;
        lock = null;
        if (held != null)
            held.release();
    }
}
