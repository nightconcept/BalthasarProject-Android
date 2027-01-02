package org.belthasar.ct;

import android.content.Context;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.Binder;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.ParcelFileDescriptor;

import org.libsdl.app.SDLActivity;

import java.io.BufferedReader;
import java.io.ByteArrayInputStream;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.nio.channels.OverlappingFileLockException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.attribute.FileTime;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Comparator;
import java.util.List;
import java.util.stream.Collectors;
import java.util.stream.Stream;

/**
 * The saves that the Android app gives to Ember, without a device (docs/ember-saves.md): SaveTests SAMPLES SCRATCH.
 * SAMPLES holds the states that the game's own savestate.c wrote (samples.c). A game that holds the lock, and a replace
 * that is ended on its way, are programs of their own, as on a device.
 */
public final class SaveTests {
    private static final int KILLED = 9, EMBER = 10100;
    private static final long TIME = 1_700_000_000_000L;
    private static final String SRAM = "ct_sram.srm", SLOT = "ct_state1.sav", AUTOSAVE = "ct_state_auto.sav";
    /** Of contract 1, and no copy of the build's. */
    private static final String EMBER_NAME = "dev.dgl.launcher", EMBER_CERTIFICATE =
            "CC0C3645E3EC1AA46964F4257DC91DB7708768531834E433389C0FD09D077BC7";

    private static Path samples, scratch;
    private static int failed, passed;

    private interface Test {
        void run() throws Exception;
    }

    private interface Asks {
        Object ask() throws Exception;
    }

    // ---- What the tests share ------------------------------------------------------------------------------------

    private static void wants(boolean holds, String what) {
        if (!holds)
            throw new AssertionError(what);
    }

    private static void same(Object got, Object wanted, String what) {
        wants(wanted.equals(got), what + ": " + got + ", and not " + wanted);
    }

    private static void clear(Path folder) throws IOException {
        if (!Files.exists(folder))
            return;
        try (Stream<Path> all = Files.walk(folder)) {
            for (final Path path : all.sorted(Comparator.reverseOrder()).collect(Collectors.toList()))
                Files.delete(path);
        }
    }

    /** The lock's folder of this test: a lock file stays open as long as the program, so each test has its own. */
    private static Path inside;
    private static int folders;

    /** A new folder of the game's files, and a new one for the lock. */
    private static Path files() throws IOException {
        final Path root = scratch.resolve("files");
        clear(root);
        Files.createDirectories(root);
        inside = scratch.resolve("inside-" + ++folders);
        Files.createDirectories(inside);
        return root;
    }

    private static Path lockFile() {
        return inside.resolve("saves.lock");
    }

    /** Windows, which may run the tests, opens no folder to force it. Android does. */
    private static void force(Path path) throws IOException {
        if (File.separatorChar == '/' || !Files.isDirectory(path))
            ((SaveFiles.Steps) step -> { }).force(path);
    }

    private static SaveFiles saves(Path root, SaveFiles.Steps steps) {
        return new SaveFiles(root::toFile, new SaveLock(lockFile().toFile()), new SaveFiles.Steps() {
            @Override
            public void before(String step) throws IOException {
                steps.before(step);
            }

            @Override
            public void force(Path path) throws IOException {
                SaveTests.force(path);
            }
        });
    }

    /** For a test that watches or breaks the forcing itself. */
    private static SaveFiles watched(Path root, SaveFiles.Steps steps) {
        return new SaveFiles(root::toFile, new SaveLock(lockFile().toFile()), steps);
    }

    /** SaveLock.of keeps one lock for a process. The provider and the game are two on a device. */
    private static void newProcess() throws Exception {
        final java.lang.reflect.Field one = SaveLock.class.getDeclaredField("ofProcess");
        one.setAccessible(true);
        one.set(null, null);
    }

    private static SaveFiles saves(Path root) {
        return saves(root, step -> { });
    }

    private static String sha(byte[] bytes) throws Exception {
        return String.format("%064x", new java.math.BigInteger(1, MessageDigest.getInstance("SHA-256").digest(bytes)));
    }

    private static String put(SaveFiles saves, String id, byte[] bytes, String expect) throws Exception {
        return saves.replace(id, new ByteArrayInputStream(bytes), sha(bytes), bytes.length, expect, TIME);
    }

    private static String error(Asks asks) throws Exception {
        try {
            return "answered " + asks.ask();
        } catch (SaveFiles.Refused e) {
            return e.error;
        }
    }

    private static void le(byte[] b, int at, int value, int bytes) {
        for (int i = 0; i < bytes; i++)
            b[at + i] = (byte) (value >>> 8 * i);
    }

    // ---- Made-up saves --------------------------------------------------------------------------------------------

    /**
     * A battery with made-up slots. The sum of the first slot is what the ROM's FF/FBE7 gives for these bytes
     * (Belthasar --sramcheck), so the check is not only the Java code against itself.
     */
    private static byte[] sram(int... slots) {
        final byte[] b = new byte[0x2000];
        Arrays.fill(b, (byte) 0xFF);
        for (final int slot : slots) {
            for (int i = 0; i < 0x0A00; i++)
                b[slot * 0x0A00 + i] = (byte) (i * 7 + 3 + slot);
            le(b, 0x1FF0 + 2 * slot, sum(b, slot * 0x0A00), 2);
            le(b, 0x1FF8 + 2 * slot, 0xE41B, 2);
        }
        return b;
    }

    private static int sum(byte[] b, int base) {
        int a = 0, c = 0;
        for (int y = 0x09FE; y >= 0; y -= 2) {
            final int v = a + (b[base + y] & 255) + ((b[base + y + 1] & 255) << 8) + c;
            c = v >> 16;
            a = v & 0xFFFF;
        }
        return a;
    }

    private static byte[] sample(String name) throws IOException {
        return Files.readAllBytes(samples.resolve(name));
    }

    private static byte[] changed(byte[] of, int at, int value, int bytes) {
        final byte[] b = of.clone();
        le(b, at, value, bytes);
        return b;
    }

    // ---- The tests ------------------------------------------------------------------------------------------------

    private static void wholeBattery() {
        same(sum(sram(0), 0), 0x827D, "the sum the ROM gives (Belthasar --sramcheck)");
        wants(SaveFiles.isWhole(SRAM, sram(0)), "one save");
        wants(SaveFiles.isWhole(SRAM, sram(2)), "a save in the third slot alone");
        wants(SaveFiles.isWhole(SRAM, sram(0, 1, 2)), "three saves");
        wants(!SaveFiles.isWhole(SRAM, Arrays.copyOf(sram(0), 0x1FFF)), "a byte short");
        wants(!SaveFiles.isWhole(SRAM, Arrays.copyOf(sram(0), 0x2001)), "a byte long");
        wants(!SaveFiles.isWhole(SRAM, sram()), "an erased cart");
        wants(!SaveFiles.isWhole(SRAM, new byte[0x2000]), "zeros");
        final byte[] two = sram(0, 1);
        two[0x0A00 + 5]++;
        wants(!SaveFiles.isWhole(SRAM, two), "one good slot and one signed slot with a wrong sum");
        // C2/E8B7, the player's erase: the signature's low byte is the slot's number twice.
        for (int slot = 0; slot < 3; slot++) {
            final byte[] erased = sram(slot);
            erased[0x1FF8 + 2 * slot] = (byte) (2 * slot);
            wants(SaveFiles.isWhole(SRAM, erased), "slot " + slot + " erased");
        }
        final byte[] broken = sram(0);
        broken[0x1FF8] = 0;
        broken[5]++;
        wants(!SaveFiles.isWhole(SRAM, broken), "an erased slot with a wrong sum is no save");
    }

    private static void wholeState() throws Exception {
        final byte[] state = sample("ct_state1.sav"), world = sample("ct_state2.sav");
        wants(SaveFiles.isWhole(SLOT, state), "a state the game wrote");
        wants(SaveFiles.isWhole(AUTOSAVE, sample("ct_state_auto.sav")), "the autosave");
        wants(SaveFiles.isWhole("ct_state2.sav", world), "a world map state");
        final int info = 12, lengths = 12 + SaveFiles.STATE_INFO, record = lengths + 12;
        wants(!SaveFiles.isWhole(SLOT, changed(state, 0, 0, 1)), "the magic");
        wants(!SaveFiles.isWhole(SLOT, changed(state, 4, 2, 4)), "the version");
        wants(!SaveFiles.isWhole(SLOT, changed(state, 8, SaveFiles.STATE_INFO - 8, 4)), "the info's size");
        wants(!SaveFiles.isWhole(SLOT, changed(state, info, 0, 1)), "not used");
        wants(!SaveFiles.isWhole(SLOT, changed(state, info + 2, 129, 1)), "the picture's width");
        wants(!SaveFiles.isWhole(SLOT, changed(state, info + 3, 113, 1)), "the picture's height");
        wants(!SaveFiles.isWhole(SLOT, Arrays.copyOf(state, state.length - 1)), "cut short");
        wants(!SaveFiles.isWhole(SLOT, Arrays.copyOf(state, state.length + 1)), "a byte too many");
        wants(!SaveFiles.isWhole(SLOT, Arrays.copyOf(state, 100)), "a head alone");
        final int most = 8 << 20;
        final byte[] big = changed(Arrays.copyOf(world, world.length + most + 1), lengths + 4, most + 1, 4);
        wants(!SaveFiles.isWhole(SLOT, big), "a part over what the game reads");
        final byte[] longRecord = changed(Arrays.copyOf(world, world.length + 1), lengths, 0x2001, 4);
        wants(!SaveFiles.isWhole(SLOT, longRecord), "a record of another size");
        wants(!SaveFiles.isWhole(SLOT, changed(world, record + 5, world[record + 5] + 1, 1)), "the record's sum");
        wants(!SaveFiles.isWhole(SLOT, changed(world, record + 0x1FF8, 0, 2)), "the record's signature");
    }

    private static void list() throws Exception {
        final Path root = files();
        same(saves(root).list().size(), 0, "nothing yet");
        Files.write(root.resolve(SRAM), sram(0));
        Files.write(root.resolve(SLOT), sample("ct_state1.sav"));
        Files.write(root.resolve("ct_state5.sav"), new byte[] {1, 2, 3});
        Files.write(root.resolve(AUTOSAVE), sample("ct_state_auto.sav"));
        for (final String other : new String[] {"ct_settings.ini", "ct_mapedits.dat", "ct_assets.dat", "latest.log",
                "ct_sram.before-repair.srm", "ct_sram.srm.new", "ct_state1.sav.new", "ct_state.tmp", "ct_debug.srm",
                "ct_crash.state", "ct_state0.sav", "ct_state6.sav", "picked-0.part"})
            Files.write(root.resolve(other), sram(0));
        final List<String> got = new ArrayList<>();
        for (final SaveFiles.Entry entry : saves(root).list()) {
            final byte[] bytes = Files.readAllBytes(root.resolve(entry.id));
            same(entry.sha256, sha(bytes), entry.id + " sum");
            same(entry.size, (long) bytes.length, entry.id + " size");
            got.add(entry.id + (entry.valid ? "" : " invalid"));
        }
        same(got, Arrays.asList(SRAM, AUTOSAVE, SLOT, "ct_state5.sav invalid"), "the saves");
        // Whole as far as a battery goes, and a byte over.
        Files.write(root.resolve(SRAM), Arrays.copyOf(sram(0), 0x2001));
        wants(!saves(root).list().get(0).valid, "a battery a byte long");
    }

    private static void storage() throws Exception {
        final SaveFiles gone = new SaveFiles(() -> null, new SaveLock(lockFile().toFile()), step -> { });
        files();
        wants(gone.isBusy(), "busy while the storage is not ready");
        same(error(gone::list), "io", "the list");
        same(error(() -> put(gone, SRAM, sram(0), "")), "busy", "a replace");
        final Path root = files();
        Files.createDirectory(root.resolve(SRAM));
        same(error(() -> saves(root).list()), "io", "a save that is no file");
    }

    private static void links() throws Exception {
        final Path root = files();
        final Path real = Files.write(inside.resolve("elsewhere"), sram(0));
        try {
            Files.createSymbolicLink(root.resolve(SRAM), real);
        } catch (IOException | UnsupportedOperationException e) {
            System.out.println("SKIPPED links: this system makes none (" + e + ")");
            return;
        }
        same(error(() -> saves(root).list()), "io", "a linked save");
        Files.delete(root.resolve(SRAM));
        final Path linked = scratch.resolve("linked");
        Files.deleteIfExists(linked);
        Files.createSymbolicLink(linked, root);
        same(error(() -> saves(linked).list()), "io", "a linked folder");
        Files.delete(linked);
    }

    private static void names() throws Exception {
        final Path root = files();
        Files.write(root.resolve(SRAM), sram(0));
        for (final String bad : new String[] {null, "", "..", "../ct_sram.srm", "x/ct_sram.srm", "ct_sram.srm/", "CT_SRAM.SRM",
                "ct_state0.sav", "ct_state6.sav", "ct_settings.ini", "x\\ct_sram.srm", "ct_sram.srm.new"})
            same(error(() -> put(saves(root), bad, sram(0), "")), "name", "replace " + bad);
        for (final String bad : new String[] {"/v1/files/..", "/v1/files/..%2Fct_sram.srm", "/v1/files/%2e%2e%2fct_sram.srm",
                "/v1/files/%5Cct_sram.srm", "/v1/files/x/ct_sram.srm", "/v1/other/ct_sram.srm", "/v1/files/ct_sram.srm%",
                "/v1/files/ct_settings.ini"})
            same(error(() -> saves(root).open(bad)), "name", "open " + bad);
        same(saves(root).open("/v1/files/ct%5Fsram.srm").getName(), SRAM, "a percent-encoded name");
        wants(saves(root).open("/v1/files/" + SLOT) == null, "no such save");
    }

    private static void replace() throws Exception {
        final Path root = files();
        final byte[] first = sram(0), second = sram(0, 1), state = sample("ct_state1.sav");
        wants(put(saves(root), SRAM, first, "") == null, "placed where there was none");
        same(sha(Files.readAllBytes(root.resolve(SRAM))), sha(first), "the bytes");
        same(Files.getLastModifiedTime(root.resolve(SRAM)).toMillis(), TIME, "the time");
        same(error(() -> put(saves(root), SRAM, second, "")), "changed", "expects none");
        same(error(() -> put(saves(root), SRAM, second, sha(second) .replace('a', 'b'))), "changed", "expects another");
        same(sha(Files.readAllBytes(root.resolve(SRAM))), sha(first), "still the first");
        wants(put(saves(root), SRAM, second, sha(first)) == null, "over the first");
        Files.setLastModifiedTime(root.resolve(SRAM), FileTime.fromMillis(5000));
        wants(put(saves(root), SRAM, second, sha(first)) == null, "the same again");
        same(Files.getLastModifiedTime(root.resolve(SRAM)).toMillis(), TIME, "the time again");
        wants(put(saves(root), SLOT, state, "") == null, "a state");
        try (Stream<Path> left = Files.list(root)) {
            same(left.count(), 2L, "no temporary file");
        }
    }

    private static void sent() throws Exception {
        final Path root = files();
        final SaveFiles saves = saves(root);
        final byte[] good = sram(0), state = sample("ct_state1.sav");
        same(error(() -> put(saves, SRAM, Arrays.copyOf(good, 0x1FFF), "")), "size", "a battery a byte short");
        same(error(() -> saves.replace(SRAM, new ByteArrayInputStream(good), sha(good), 0x2001, "", TIME)), "size", "too big a size");
        same(error(() -> saves.replace(SLOT, new ByteArrayInputStream(state), sha(state), SaveFiles.STATE_MOST + 1L, "", TIME)), "size", "a state's size");
        same(error(() -> saves.replace(SRAM, new ByteArrayInputStream(new byte[0x2001]), sha(good), 0x2000, "", TIME)), "size", "more bytes than a battery");
        same(error(() -> saves.replace(SRAM, new ByteArrayInputStream(good), sha(state), 0x2000, "", TIME)), "hash", "another sum");
        same(error(() -> saves.replace(SLOT, new ByteArrayInputStream(state), sha(state), state.length + 1L, "", TIME)), "hash", "another size");
        same(error(() -> put(saves, SRAM, new byte[0x2000], "")), "invalid", "zeros");
        same(error(() -> put(saves, SLOT, changed(state, 0, 0, 1), "")), "invalid", "no state");
        same(error(() -> saves.replace(SRAM, new InputStream() {
            @Override
            public int read() throws IOException {
                throw new IOException("the other end is gone");
            }
        }, sha(good), 0x2000, "", TIME)), "io", "a broken pipe");
        wants(!Files.exists(root.resolve(SRAM)) && !Files.exists(root.resolve(SLOT)), "nothing written");
    }

    private static void failures() throws Exception {
        final Path root = files();
        final byte[] first = sram(0), second = sram(1);
        Files.write(root.resolve(SRAM), first);
        for (final String at : new String[] {"write", "set the time", "force the file", "place the save"}) {
            same(error(() -> put(saves(root, step -> {
                if (step.equals(at))
                    throw new IOException("write failed: ENOSPC (No space left on device)");
            }), SRAM, second, sha(first))), "space", "a full disk at " + at);
            same(error(() -> put(saves(root, step -> {
                if (step.equals(at))
                    throw new IOException("EIO");
            }), SRAM, second, sha(first))), "io", "a broken disk at " + at);
            same(sha(Files.readAllBytes(root.resolve(SRAM))), sha(first), "the old save after " + at);
        }
        final List<String> forced = new ArrayList<>();
        put(watched(root, new SaveFiles.Steps() {
            @Override
            public void before(String step) {
                forced.add(step);
            }

            @Override
            public void force(Path path) {
                forced.add("forced " + path.getFileName());
            }
        }), SRAM, second, sha(first));
        final int file = forced.indexOf("forced ." + SRAM + ".sync"), moved = forced.indexOf("place the save"), folder = forced.indexOf("forced files");
        wants(file >= 0 && file < moved && folder > moved, "the file before the rename and the folder after: " + forced);
        final String note = put(watched(root, new SaveFiles.Steps() {
            @Override
            public void before(String step) {
            }

            @Override
            public void force(Path path) throws IOException {
                if (Files.isDirectory(path))
                    throw new IOException("refused");
            }
        }), SRAM, first, sha(second));
        wants(note != null && note.contains("refused"), "a folder that cannot be forced is told: " + note);
        same(sha(Files.readAllBytes(root.resolve(SRAM))), sha(first), "placed all the same");
        same(error(() -> put(saves(root, step -> {
            if (step.equals("place the save"))
                pause(SaveLock.MOST_WORK_MS + 200);
        }), SRAM, second, sha(first))), "running", "too slow to still rename");
        same(sha(Files.readAllBytes(root.resolve(SRAM))), sha(first), "the old save after a slow one");
    }

    /** The game puts a new file there while the old one is read: the row is of one file, bytes and time. */
    private static void changedWhileRead() throws Exception {
        final Path root = files();
        final Path file = Files.write(root.resolve(SRAM), sram(0));
        Files.setLastModifiedTime(file, FileTime.fromMillis(1_000_000));
        final int[] reads = {0};
        final SaveFiles.Entry entry = saves(root, step -> {
            if (step.equals("read " + SRAM) && reads[0]++ == 0) {
                Files.write(file, sram(1));
                Files.setLastModifiedTime(file, FileTime.fromMillis(2_000_000));
            }
        }).list().get(0);
        same(entry.sha256, sha(sram(1)), "the new bytes");
        same(entry.modified, 2_000_000L, "with their own time");
        same(reads[0], 2, "read again");
    }

    /** A lock file that cannot be opened holds nothing, so the next hold has to lock and not count on the first. */
    private static void failedHold() throws Exception {
        files();
        final Path folder = inside.resolve("not-yet");
        final SaveLock lock = new SaveLock(folder.resolve("saves.lock").toFile());
        try {
            lock.hold();
            throw new AssertionError("held without a folder");
        } catch (IOException e) {
            // as it should be
        }
        Files.createDirectories(folder);
        lock.hold();
        try {
            wants(!new SaveLock(folder.resolve("saves.lock").toFile()).take(), "held after a failure");
        } catch (OverlappingFileLockException e) {
            // held, in this same program
        }
        lock.release();
    }

    /** The game's own ct_sram.srm.new, written whole and not yet renamed: its next start takes it (save_repair.c). */
    private static void leftByTheGame() throws Exception {
        final Path root = files();
        final byte[] kept = sram(0), other = sram(1);
        Files.write(root.resolve(SRAM + ".new"), kept);
        same(saves(root).list().stream().map(e -> e.id + " " + e.sha256).collect(Collectors.toList()),
                Arrays.asList(SRAM + " " + sha(kept)), "listed as the battery");
        Files.move(root.resolve(SRAM), root.resolve(SRAM + ".new"));
        same(error(() -> put(saves(root), SRAM, other, "")), "changed", "a replace sees it");
        Files.delete(root.resolve(SRAM));
        Files.write(root.resolve(SRAM + ".new"), Arrays.copyOf(kept, 100));
        same(saves(root).list().size(), 0, "a half written one is none");
    }

    private static void kills() throws Exception {
        final byte[] old = sram(0), fresh = sram(1);
        int kept = 0, placed = 0;
        for (int at = 0; ; at++) {
            final Path root = files();
            Files.write(root.resolve(SRAM), old);
            Files.write(inside.resolve("new"), fresh);
            final int status = child("kill", Integer.toString(at)).waitFor();
            if (status != 0)
                same(status, KILLED, "the child at step " + at);
            final List<SaveFiles.Entry> entries = saves(root).list();
            same(entries.size(), 1, "one save after a kill at " + at);
            if (entries.get(0).sha256.equals(sha(old)))
                kept++;
            else
                same(entries.get(0).sha256, sha(fresh), "the save after a kill at " + at);
            if (entries.get(0).sha256.equals(sha(fresh)))
                placed++;
            try (Stream<Path> left = Files.list(root)) {
                same(left.count(), 1L, "nothing left after a kill at " + at);
            }
            if (status == 0)
                break;
        }
        wants(kept >= 4 && placed >= 2, "kills before and after the rename: " + kept + " old, " + placed + " new");
    }

    private static void runningGame() throws Exception {
        final Path root = files();
        final byte[] first = sram(0), second = sram(1);
        Files.write(root.resolve(SRAM), first);
        final Process game = child("hold");
        try {
            same(new BufferedReader(new InputStreamReader(game.getInputStream())).readLine(), "held", "the game");
            final SaveFiles saves = saves(root);
            wants(saves.isRunning(), "running");
            same(error(() -> put(saves, SRAM, second, sha(first))), "running", "a replace");
            same(saves.list().size(), 1, "list while the game runs");
        } finally {
            game.destroyForcibly().waitFor();
        }
        wants(!saves(root).isRunning(), "not running after a kill");
        wants(put(saves(root), SRAM, second, sha(first)) == null, "replaced after the game");
        // The game starts while the bytes are written: the lock is asked again before the rename.
        final Process[] late = new Process[1];
        try {
            same(error(() -> put(saves(root, step -> {
                if (step.equals("write")) {
                    late[0] = child("hold");
                    new BufferedReader(new InputStreamReader(late[0].getInputStream())).readLine();
                }
            }), SRAM, first, sha(second))), "running", "started on the way");
        } finally {
            late[0].destroyForcibly().waitFor();
        }
    }

    /** GameActivity holds the saves before SDL's onCreate, where the engine starts. */
    private static void activity() throws Exception {
        final Path own = scratch.resolve("activity");
        Files.createDirectories(own);
        final boolean[] held = new boolean[2];
        SDLActivity.engine = () -> {
            try {
                held[0] = true;
                final SaveLock other = new SaveLock(own.resolve("saves.lock").toFile());
                try {
                    if (other.take())
                        other.giveBack();
                    else
                        held[1] = true;
                } catch (OverlappingFileLockException e) {
                    held[1] = true;
                }
            } catch (IOException e) {
                throw new IllegalStateException(e);
            }
        };
        newProcess();
        final GameActivity game = new GameActivity();
        game.inside = own.toFile();
        game.onCreate(null);
        wants(held[0], "the engine started");
        wants(held[1], "the saves were held before the engine started");
    }

    private static void imported() throws Exception {
        final Path root = files();
        Files.write(root.resolve(SRAM), sram(0));
        final File fresh = Files.write(root.resolve("picked-0.part"), sram(1)).toFile();
        final SaveLock lock = new SaveLock(lockFile().toFile());
        final Process replacing = child("take");
        try {
            same(new BufferedReader(new InputStreamReader(replacing.getInputStream())).readLine(), "held", "a replace");
            new Thread(() -> {
                pause(700);
                replacing.destroyForcibly();
            }).start();
            final long began = System.nanoTime();
            android.system.Os.done.clear();
            SaveImport.place(fresh, root.resolve(SRAM).toFile(), lock);
            wants(System.nanoTime() - began > 500_000_000L, "the import waited for the replace");
        } finally {
            replacing.destroyForcibly().waitFor();
        }
        same(sha(Files.readAllBytes(root.resolve(SRAM))), sha(sram(1)), "imported");
        same(android.system.Os.done, Arrays.asList("force file", "rename", "force folder"), "on the disk before and after the rename");
        wants(new SaveLock(lockFile().toFile()).take(), "and let go again");
    }

    private static SaveProvider provider(Path root) throws Exception {
        newProcess();
        final SaveProvider provider = new SaveProvider();
        final Context context = new Context();
        context.files = root == null ? null : root.toFile();
        context.inside = inside.toFile();
        context.packages.packages.put(EMBER, new String[] {EMBER_NAME});
        context.packages.packages.put(EMBER + 1, new String[] {"some.other.app"});
        final byte[] certificate = new byte[32];
        for (int i = 0; i < 32; i++)
            certificate[i] = (byte) Integer.parseInt(EMBER_CERTIFICATE.substring(2 * i, 2 * i + 2), 16);
        context.packages.certificates.put(EMBER_NAME, certificate);
        context.packages.certificates.put("some.other.app", certificate);
        provider.context = context;
        provider.onCreate();
        Binder.caller = EMBER;
        return provider;
    }

    private static final Uri FILES = new Uri("/v1/files");

    private static Bundle request(byte[] bytes, String expect) throws Exception {
        final Path sent = Files.write(inside.resolve("sent"), bytes);
        final Bundle extras = new Bundle();
        extras.held.put("data", new ParcelFileDescriptor(sent.toFile()));
        extras.held.put("sha256", sha(bytes));
        extras.held.put("size", (long) bytes.length);
        extras.held.put("expect", expect);
        extras.held.put("modified", TIME);
        return extras;
    }

    private static void refused(String who, SaveProvider provider) throws Exception {
        final Asks[] doors = {
            () -> provider.query(FILES, null, null, null, null),
            () -> provider.openFile(new Uri("/v1/files/" + SRAM), "r"),
            () -> provider.call("hello", null, null),
            () -> provider.call("replace", SRAM, request(sram(1), "")),
            () -> provider.insert(FILES, null),
            () -> provider.update(FILES, null, null, null),
            () -> provider.delete(FILES, null, null),
        };
        for (int i = 0; i < doors.length; i++)
            try {
                doors[i].ask();
                throw new AssertionError(who + " got through door " + i);
            } catch (SecurityException e) {
                same(e.getMessage(), "not allowed", "door " + i);
            }
        wants(provider.getType(FILES) == null, "no type");
    }

    private static void onlyEmber() throws Exception {
        final Path root = files();
        Files.write(root.resolve(SRAM), sram(0));
        SaveProvider provider = provider(root);
        wants(provider.call("hello", null, null) != null, "Ember gets in");
        Binder.caller = EMBER + 1;
        refused("another app", provider);
        Binder.caller = EMBER + 2;
        refused("nobody", provider);
        provider = provider(root);
        provider.getContext().getPackageManager().certificates.put(EMBER_NAME, new byte[32]);
        refused("Ember's name with another key", provider);
        provider = provider(root);
        Build.VERSION.SDK_INT = 27;
        try {
            refused("Android 8.1", provider);
        } finally {
            Build.VERSION.SDK_INT = 33;
        }
    }

    private static void providerAnswers() throws Exception {
        final Path root = files();
        final byte[] first = sram(0), second = sram(1);
        Files.write(root.resolve(SRAM), first);
        Files.write(root.resolve(SLOT), sample("ct_state1.sav"));
        SaveProvider provider = provider(root);
        final Bundle hello = provider.call("hello", null, null);
        same(hello.held.keySet(), new java.util.HashSet<>(Arrays.asList("contract", "edition", "state_min", "state_max", "running", "busy", "addons")), "hello");
        same(hello.held.get("contract"), 1, "contract");
        same(hello.held.get("state_min"), 1, "state_min");
        same(hello.held.get("state_max"), 1, "state_max");
        same(hello.held.get("running"), false, "running");
        same(hello.held.get("busy"), false, "busy");
        final Process game = child("hold");
        try {
            same(new BufferedReader(new InputStreamReader(game.getInputStream())).readLine(), "held", "the game");
            same(provider.call("hello", null, null).held.get("running"), true, "running with the game open");
        } finally {
            game.destroyForcibly().waitFor();
        }
        Files.write(root.resolve("ct_state5.sav"), new byte[] {1, 2, 3});
        final MatrixCursor rows = (MatrixCursor) provider.query(FILES, null, null, null, null);
        same(Arrays.asList(rows.columns), Arrays.asList("id", "kind", "size", "sha256", "modified", "valid", "needs"), "columns");
        same(rows.rows.stream().map(r -> r[0] + " " + r[1] + " " + r[5] + " " + r[6]).collect(Collectors.toList()),
                Arrays.asList(SRAM + " slot 1 null", SLOT + " state 1 null", "ct_state5.sav state 0 null"), "rows");
        wants(provider.openFile(new Uri("/v1/files/" + SRAM), "r").file.getName().equals(SRAM), "read");
        for (final String[] bad : new String[][] {{"/v1/files/" + SRAM, "w"}, {"/v1/files/..", "r"}, {"/v1/files/ct_state3.sav", "r"}})
            try {
                provider.openFile(new Uri(bad[0]), bad[1]);
                throw new AssertionError("opened " + bad[0] + " " + bad[1]);
            } catch (java.io.FileNotFoundException e) {
                // as it should be
            }
        try {
            provider.query(new Uri("/v1/other"), null, null, null, null);
            throw new AssertionError("another list");
        } catch (IllegalArgumentException e) {
            // as it should be
        }
        wants(provider.call("erase", SRAM, null) == null, "no other call");
        same(provider.call("replace", SRAM, request(second, "")).held.get("error"), "changed", "an error's name");
        for (final String key : new String[] {"data", "sha256", "size", "expect", "modified"}) {
            final Bundle extras = request(second, sha(first));
            extras.held.remove(key);
            same(provider.call("replace", SRAM, extras).held.get("error"), "io", "without " + key);
        }
        final Bundle picture = request(second, sha(first));
        picture.held.put("picture_size", 1L);
        same(provider.call("replace", SRAM, picture).held.get("error"), "io", "a picture");
        final Bundle closing = request(second, sha(first));
        ((ParcelFileDescriptor) closing.held.get("data")).failsToClose = true;
        same(provider.call("replace", SRAM, closing).held.get("ok"), true, "ok though the close fails");
        same(sha(Files.readAllBytes(root.resolve(SRAM))), sha(second), "placed");
        Environment.state = "unmounted";
        try {
            same(provider.call("hello", null, null).held.get("busy"), true, "busy");
            same(provider.call("replace", SRAM, request(first, sha(second))).held.get("error"), "busy", "replace while busy");
            try {
                provider.query(FILES, null, null, null, null);
                throw new AssertionError("a list without storage");
            } catch (IllegalStateException e) {
                wants(e.getMessage().startsWith("io:"), e.getMessage());
            }
        } finally {
            Environment.state = Environment.MEDIA_MOUNTED;
        }
        // A folder that cannot be forced: the save is in place, and the answer says what is not as asked.
        final java.lang.reflect.Field own = SaveProvider.class.getDeclaredField("saves");
        own.setAccessible(true);
        own.set(provider, watched(root, new SaveFiles.Steps() {
            @Override
            public void before(String step) {
            }

            @Override
            public void force(Path path) throws IOException {
                if (Files.isDirectory(path))
                    throw new IOException("refused");
            }
        }));
        final Bundle told = provider.call("replace", SRAM, request(first, sha(second)));
        same(told.held.get("ok"), true, "placed all the same");
        wants(String.valueOf(told.held.get("detail")).contains("refused"), "the detail: " + told.held.get("detail"));
        provider = provider(null);
        same(provider.call("hello", null, null).held.get("busy"), true, "no folder");
    }

    // ---- Programs of their own --------------------------------------------------------------------------------------

    private static Process child(String... arguments) throws IOException {
        final List<String> command = new ArrayList<>(Arrays.asList(
                System.getProperty("java.home") + "/bin/java", "-Xmx256m", "-cp", System.getProperty("java.class.path"),
                SaveTests.class.getName(), samples.toString(), scratch.toString(), inside.toString()));
        command.addAll(Arrays.asList(arguments));
        return new ProcessBuilder(command).redirectError(ProcessBuilder.Redirect.INHERIT).start();
    }

    private static void asChild(String[] arguments) throws Exception {
        if (arguments[3].equals("kill")) {
            final int at = Integer.parseInt(arguments[4]);
            final int[] count = {0};
            final byte[] fresh = Files.readAllBytes(inside.resolve("new"));
            final SaveFiles saves = saves(scratch.resolve("files"), step -> {
                if (count[0]++ == at)
                    Runtime.getRuntime().halt(KILLED);
            });
            put(saves, SRAM, fresh, sha(Files.readAllBytes(scratch.resolve("files/" + SRAM))));
            return;
        }
        final SaveLock lock = new SaveLock(lockFile().toFile());
        if (arguments[3].equals("hold"))
            lock.hold();
        else
            wants(lock.take(), "the lock");
        System.out.println("held");
        System.in.read();
    }

    private static void pause(long milliseconds) {
        try {
            Thread.sleep(milliseconds);
        } catch (InterruptedException e) {
            throw new IllegalStateException(e);
        }
    }

    private static void test(String name, Test test) {
        try {
            test.run();
            passed++;
        } catch (Throwable e) {
            failed++;
            System.out.println("FAILED  " + name + ": " + e);
        }
    }

    public static void main(String[] arguments) throws Exception {
        samples = Path.of(arguments[0]);
        scratch = Path.of(arguments[1]);
        if (arguments.length > 2) {
            inside = Path.of(arguments[2]);
            asChild(arguments);
            return;
        }
        Files.createDirectories(scratch);
        test("a whole battery", SaveTests::wholeBattery);
        test("a whole state", SaveTests::wholeState);
        test("the list", SaveTests::list);
        test("no storage", SaveTests::storage);
        test("links", SaveTests::links);
        test("names", SaveTests::names);
        test("a replace", SaveTests::replace);
        test("what is sent", SaveTests::sent);
        test("failures", SaveTests::failures);
        test("changed while it is read", SaveTests::changedWhileRead);
        test("a failed hold", SaveTests::failedHold);
        test("the game's .new", SaveTests::leftByTheGame);
        test("kills", SaveTests::kills);
        test("a running game", SaveTests::runningGame);
        test("the activity", SaveTests::activity);
        test("an import", SaveTests::imported);
        test("only Ember", SaveTests::onlyEmber);
        test("the provider", SaveTests::providerAnswers);
        System.out.println(passed + " passed, " + failed + " failed");
        System.exit(failed == 0 ? 0 : 1);
    }
}
