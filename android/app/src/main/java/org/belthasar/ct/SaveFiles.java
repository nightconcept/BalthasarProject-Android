package org.belthasar.ct;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.channels.FileChannel;
import java.nio.file.Files;
import java.nio.file.LinkOption;
import java.nio.file.NoSuchFileException;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.nio.file.StandardOpenOption;
import java.nio.file.attribute.BasicFileAttributes;
import java.nio.file.attribute.FileTime;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.ArrayList;
import java.util.List;
import java.util.function.Supplier;

/**
 * The saves as SaveProvider gives them to Ember: which files they are, whether one is whole, and replacing one
 * (docs/ember-saves.md). It uses nothing of Android's, so that tests/android runs it on a computer.
 */
final class SaveFiles {
    /** The battery save, src/field_state.c: 8 KB with three slots in it. */
    static final String SRAM = "ct_sram.srm";
    static final int SRAM_BYTES = 0x2000;
    /** The save states, src/savestate.c: the autosave's and the five of the menu. */
    private static final String[] IDS = {SRAM, "ct_state_auto.sav", "ct_state1.sav", "ct_state2.sav", "ct_state3.sav",
            "ct_state4.sav", "ct_state5.sav"};

    /** The header version of a state, savestate.c VERSION. */
    static final int STATE_VERSION = 1;
    /** sizeof(CtStateInfo), savestate.h: the same on Windows x64, arm64 and x86_64. */
    static final int STATE_INFO = 43112;
    private static final int STATE_MAGIC = 0x53534C42;
    private static final int PART_MAX = 8 << 20;
    /** Header, info, three lengths, the record and two parts of the most the game reads. */
    static final int STATE_MOST = 12 + STATE_INFO + 12 + SRAM_BYTES + 2 * PART_MAX;

    /** src/menu_save.c: three slots of 0x0A00 bytes, their sums at 0x1FF0 and their signatures at 0x1FF8. */
    private static final int SLOTS = 3, SPAN = 0x0A00;

    // Names that begin with a dot, which the game never looks at.
    private static final String NEW = ".sync";

    /** Why a request is not carried out. The saves are then as they were. */
    static final class Refused extends Exception {
        final String error;

        Refused(String error, String detail) {
            super(detail);
            this.error = error;
        }
    }

    static final class Entry {
        final String id, sha256;
        final long size, modified;
        final boolean valid;

        Entry(String id, long size, String sha256, long modified, boolean valid) {
            this.id = id;
            this.size = size;
            this.sha256 = sha256;
            this.modified = modified;
            this.valid = valid;
        }
    }

    /** Called on the way, for a test to end the program there or to fail. */
    interface Steps {
        void before(String step) throws IOException;

        /** Has a file, or the names in a folder, on the disk. */
        default void force(Path path) throws IOException {
            try (FileChannel channel = FileChannel.open(path, Files.isDirectory(path) ? StandardOpenOption.READ : StandardOpenOption.WRITE)) {
                channel.force(true);
            }
        }
    }

    private final Supplier<File> storage;
    private final SaveLock lock;
    private final Steps steps;
    /** One user of the lock and of the temporary files at a time. */
    private final Object work = new Object();
    private long taken;

    /** Storage gives the folder of the game's files, or null while the device's storage is not ready. */
    SaveFiles(Supplier<File> storage, SaveLock lock, Steps steps) {
        this.storage = storage;
        this.lock = lock;
        this.steps = steps;
    }

    static boolean isState(String id) {
        return !SRAM.equals(id);
    }

    /** A replace is one rename, so nothing is ever left half done. Only a storage that is not there is busy. */
    boolean isBusy() {
        try {
            root();
            return false;
        } catch (Refused e) {
            return true;
        }
    }

    boolean isRunning() {
        synchronized (work) {
            try {
                if (!lock.take())
                    return true;
                lock.giveBack();
                return false;
            } catch (IOException e) {
                // Nobody can say. Then nothing is replaced either.
                return true;
            }
        }
    }

    /** Every save there is. One that is there and cannot be read fails the whole list: left out, it would pass for deleted. */
    List<Entry> list() throws Refused {
        final Path root = root();
        tidy(root);
        final List<Entry> entries = new ArrayList<>();
        for (final String id : IDS) {
            final Content save = find(root, id);
            if (save != null)
                entries.add(new Entry(id, save.size, save.sha256, save.modified, save.valid));
        }
        return entries;
    }

    /** The file of a path below v1/files. Null where there is none. */
    File open(String encodedPath) throws Refused {
        final String start = "/v1/files/";
        final String id = encodedPath != null && encodedPath.startsWith(start)
                ? name(decoded(encodedPath.substring(start.length()))) : null;
        if (id == null)
            throw new Refused("name", "no save has this name");
        final Path root = root();
        tidy(root);
        final Content save = find(root, id);
        return save == null ? null : save.file.toFile();
    }

    /**
     * Puts what is sent in the place of the save whose SHA-256 is expect (empty: there is none). Tells what is not as
     * asked though the save is in place, else null.
     */
    String replace(String asked, InputStream data, String sha256, long size, String expect, long modified) throws Refused {
        final String id = name(asked);
        if (id == null)
            throw new Refused("name", "no save has this name");
        if (isBusy())
            throw new Refused("busy", "the storage is not ready");
        final Path root = root();
        if (isRunning())
            throw new Refused("running", "the game is open");
        final byte[] bytes = take(id, data, sha256, size);
        synchronized (work) {
            final Path file = root.resolve(id), fresh = root.resolve("." + id + NEW);
            try {
                write(fresh, bytes, modified);
                if (!lock.take())
                    throw new Refused("running", "the game is open");
                taken = System.nanoTime();
                try {
                    settle(root);
                    steps.before("look at the present file");
                    final Content present = find(root, id);
                    final String now = present == null ? "" : present.sha256;
                    if (!now.equals(sha256) && !now.equals(expect))
                        throw new Refused("changed", "the save is another one now");
                    move(fresh, file, "place the save");
                } finally {
                    lock.giveBack();
                }
            } catch (IOException e) {
                throw failure(id + " can't be replaced", e);
            } finally {
                delete(fresh);
            }
            // So that an answer of ok outlives a power cut. The save is in place either way.
            try {
                steps.before("force the folder");
                steps.force(root);
                return null;
            } catch (IOException e) {
                return "a power cut now may bring the old save back: " + e;
            }
        }
    }

    /** Only one of the fixed names, and the path is made of that constant, never of the text that was sent. */
    private static String name(String id) {
        for (final String known : IDS)
            if (known.equals(id))
                return known;
        return null;
    }

    /**
     * What a killed process left: the provider's temporary files, and a battery that the game had written whole as
     * ct_sram.srm.new and not yet renamed (save_repair.c settle), which the game's next start would take as the save.
     */
    private void tidy(Path root) {
        synchronized (work) {
            try {
                for (final String id : IDS)
                    delete(root.resolve("." + id + NEW));
                if (!lock.take())
                    return;
                try {
                    settle(root);
                } finally {
                    lock.giveBack();
                }
            } catch (IOException e) {
                // The next call tries again; a replace does the same under its lock.
            }
        }
    }

    private void settle(Path root) throws IOException {
        final Path file = root.resolve(SRAM), left = root.resolve(SRAM + ".new");
        final BasicFileAttributes found = attributes(left);
        if (attributes(file) == null && found != null && found.isRegularFile() && found.size() == SRAM_BYTES) {
            steps.before("settle");
            Files.move(left, file, StandardCopyOption.ATOMIC_MOVE);
        }
    }

    private Path root() throws Refused {
        final File folder = storage.get();
        if (folder == null || !folder.isDirectory() || Files.isSymbolicLink(folder.toPath()))
            throw new Refused("io", "the storage is not ready");
        return folder.toPath();
    }

    private static final class Content {
        final Path file;
        final long size, modified;
        final String sha256;
        final boolean valid;

        Content(Path file, long size, long modified, String sha256, boolean valid) {
            this.file = file;
            this.size = size;
            this.modified = modified;
            this.sha256 = sha256;
            this.valid = valid;
        }
    }

    /** Null where there is no such save. */
    private Content find(Path root, String id) throws Refused {
        final Path file = root.resolve(id);
        final int most = isState(id) ? STATE_MOST : SRAM_BYTES;
        try {
            while (true) {
                final BasicFileAttributes attributes = attributes(file);
                if (attributes == null)
                    return null;
                if (!attributes.isRegularFile())
                    throw new IOException(id + " is not a file of its own");
                steps.before("read " + id);
                final MessageDigest digest = sha256();
                final ByteArrayOutputStream kept = new ByteArrayOutputStream((int) Math.min(attributes.size(), most));
                long size = 0;
                try (InputStream in = Files.newInputStream(file)) {
                    final byte[] buffer = new byte[1 << 16];
                    for (int got; (got = in.read(buffer)) != -1; ) {
                        digest.update(buffer, 0, got);
                        size += got;
                        kept.write(buffer, 0, Math.min(got, most - kept.size()));
                    }
                }
                // Another time: the game has put a new file there meanwhile.
                final long modified = attributes.lastModifiedTime().toMillis();
                if (Files.getLastModifiedTime(file, LinkOption.NOFOLLOW_LINKS).toMillis() != modified)
                    continue;
                return new Content(file, size, modified, hex(digest.digest()), size <= most && isWhole(id, kept.toByteArray()));
            }
        } catch (NoSuchFileException e) {
            // The game has deleted it meanwhile (a state, from its menu).
            return null;
        } catch (IOException e) {
            throw failure(id + " can't be read", e);
        }
    }

    static boolean isWhole(String id, byte[] bytes) {
        return isState(id) ? isWholeState(bytes) : isWholeSram(bytes);
    }

    /**
     * 8 KB, every signed slot (0xE41B) with its sum right, and at least one slot that holds a save, or held one that the
     * player erased (the signature then reads slot*2, 0xE4). An erased cart and a zeroed file have none.
     */
    private static boolean isWholeSram(byte[] sram) {
        if (sram.length != SRAM_BYTES)
            return false;
        int saves = 0;
        for (int slot = 0; slot < SLOTS; slot++) {
            final int signature = le16(sram, 0x1FF8 + 2 * slot);
            final boolean sums = checksum(sram, slot * SPAN) == le16(sram, 0x1FF0 + 2 * slot);
            if (signature == 0xE41B && !sums)
                return false;
            if (sums && (signature == 0xE41B || signature == (0xE400 | 2 * slot)))
                saves++;
        }
        return saves > 0;
    }

    /** FF/FBE7, menu_save.c ctSaveChecksum: the slot's words from the top down, the carry going on to the next. */
    private static int checksum(byte[] sram, int base) {
        int a = 0, carry = 0;
        for (int at = SPAN - 2; at >= 0; at -= 2) {
            final int sum = a + le16(sram, base + at) + carry;
            carry = sum > 0xFFFF ? 1 : 0;
            a = sum & 0xFFFF;
        }
        return a;
    }

    /** As savestate.c headRead and field_states.c stateLoad ask, and the file no longer or shorter than its parts. */
    private static boolean isWholeState(byte[] state) {
        final int info = 12, lengths = info + STATE_INFO, parts = lengths + 12;
        if (state.length < parts || le32(state, 0) != STATE_MAGIC || le32(state, 4) != STATE_VERSION
                || le32(state, 8) != STATE_INFO)
            return false;
        // used, level, picW, picH
        if (state[info] == 0 || (state[info + 2] & 255) > 128 || (state[info + 3] & 255) > 112)
            return false;
        long total = parts;
        for (int part = 0; part < 3; part++) {
            final long length = le32(state, lengths + 4 * part) & 0xFFFFFFFFL;
            if (length > PART_MAX)
                return false;
            total += length;
        }
        if (total != state.length || le32(state, lengths) != SRAM_BYTES)
            return false;
        // The record is a battery image with the moment in slot 0: signature and sum, as the game asks before a load.
        final byte[] record = java.util.Arrays.copyOfRange(state, parts, parts + SRAM_BYTES);
        return le16(record, 0x1FF8) == 0xE41B && checksum(record, 0) == le16(record, 0x1FF0);
    }

    private static int le16(byte[] b, int at) {
        return (b[at] & 255) | (b[at + 1] & 255) << 8;
    }

    private static int le32(byte[] b, int at) {
        return le16(b, at) | le16(b, at + 2) << 16;
    }

    /** Reads what is sent once, so that what is checked is what is written. */
    private static byte[] take(String id, InputStream data, String sha256, long size) throws Refused {
        final int most = isState(id) ? STATE_MOST : SRAM_BYTES;
        if (size <= 0 || (isState(id) ? size > most : size != most))
            throw new Refused("size", id + " cannot have " + size + " bytes");
        final ByteArrayOutputStream taken = new ByteArrayOutputStream((int) size);
        try {
            final byte[] buffer = new byte[1 << 16];
            for (int got; (got = data.read(buffer)) != -1; ) {
                if (taken.size() + got > most)
                    throw new Refused("size", "what is sent has more than " + most + " bytes");
                taken.write(buffer, 0, got);
            }
        } catch (IOException e) {
            throw new Refused("io", "what is sent cannot be read: " + e);
        }
        final byte[] bytes = taken.toByteArray();
        if (bytes.length != size || !hex(sha256().digest(bytes)).equals(sha256))
            throw new Refused("hash", "the bytes are not those named");
        if (!isWhole(id, bytes))
            throw new Refused("invalid", "the bytes are no whole save for " + id);
        return bytes;
    }

    /** Forced to the disk with its time, so that a power cut after the rename leaves no empty save. */
    private void write(Path file, byte[] bytes, long modified) throws IOException {
        steps.before("write");
        Files.deleteIfExists(file);
        Files.write(file, bytes, StandardOpenOption.CREATE_NEW, StandardOpenOption.WRITE);
        steps.before("set the time");
        Files.setLastModifiedTime(file, FileTime.fromMillis(modified));
        steps.before("force the file");
        steps.force(file);
    }

    /** Only under the lock, and only while the game's start still waits for it. */
    private void move(Path from, Path to, String step) throws IOException, Refused {
        steps.before(step);
        if (System.nanoTime() - taken > SaveLock.MOST_WORK_MS * 1000000)
            throw new Refused("running", "the storage is slow, and the game may have started meanwhile");
        Files.move(from, to, StandardCopyOption.ATOMIC_MOVE);
    }

    private void delete(Path file) {
        try {
            steps.before("delete");
            Files.deleteIfExists(file);
        } catch (IOException e) {
            // A hidden file stays, which nothing reads.
        }
    }

    private static BasicFileAttributes attributes(Path path) throws IOException {
        try {
            return Files.readAttributes(path, BasicFileAttributes.class, LinkOption.NOFOLLOW_LINKS);
        } catch (NoSuchFileException e) {
            return null;
        }
    }

    private static Refused failure(String what, IOException e) {
        final String text = e.getMessage() + " " + e.getCause();
        final boolean full = text.contains("ENOSPC") || text.contains("No space left") || text.contains("EDQUOT");
        return new Refused(full ? "space" : "io", what + ": " + e);
    }

    private static MessageDigest sha256() {
        try {
            return MessageDigest.getInstance("SHA-256");
        } catch (NoSuchAlgorithmException e) {
            throw new IllegalStateException(e);
        }
    }

    private static String hex(byte[] bytes) {
        final StringBuilder text = new StringBuilder();
        for (final byte value : bytes)
            text.append(Character.forDigit(value >> 4 & 15, 16)).append(Character.forDigit(value & 15, 16));
        return text.toString();
    }

    /** Null where a part holds an encoded slash, or an escape is broken. */
    private static String decoded(String path) {
        final StringBuilder text = new StringBuilder();
        for (int at = 0; at < path.length(); at++) {
            char letter = path.charAt(at);
            if (letter == '%') {
                final int high = at + 2 < path.length() ? Character.digit(path.charAt(at + 1), 16) : -1;
                final int low = at + 2 < path.length() ? Character.digit(path.charAt(at + 2), 16) : -1;
                letter = (char) (high << 4 | low);
                if (high < 0 || low < 0)
                    return null;
                at += 2;
            }
            text.append(letter);
        }
        return text.toString();
    }
}
