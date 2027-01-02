# Saves for Ember

The battery save and the save states are written the same and read the same on the PC and on Android. The Android app
lets Ember, the owner's launcher, list, read and replace them, so that Ember can keep them the same on every device. The
game never talks to a server and never starts a sync. The contract is Ember's `docs/plans/save-provider.md`, contract 1.
This page says how our side is built, what it decided where the contract leaves room, and what Ember has to know.

| Part | What it does |
| --- | --- |
| `SaveFiles.java` | The rules: names, the list, the whole-file checks, a replace. Nothing of Android's |
| `SaveLock.java` | The lock between the game and a replace |
| `SaveProvider.java` | The Android side: who calls, `hello`, `query`, `openFile`, `replace` |
| `GameActivity.java` | Holds the lock from before the engine starts |
| `SaveImport.java` | The setup screen's import of a battery save |
| `tests/android` | The tests, and a small app that calls in Ember's place |

The Java files are in `android/app/src/main/java/org/belthasar/ct`.

## What Ember puts in its records

| | |
| --- | --- |
| Android application id | `dev.solivan.chronotriggerdefinitive` |
| Authority | `dev.solivan.chronotriggerdefinitive.saves` |
| App's certificate | SHA-256 `0C:43:A7:9C:FA:14:33:46:68:96:3B:A3:E8:F0:64:92:F4:0C:4B:AF:20:11:28:23:B4:DA:FA:45:13:F4:AD:95` |
| Folder on the PC | The folder of `Belthasar.exe` / `Belthasar` (`CT_DATA_DIR` names another). macOS app: `~/Library/Application Support/BelthasarProject` |
| Folder on Android | `Android/data/dev.solivan.chronotriggerdefinitive/files`, only through the provider |

The app is **Chrono Trigger Definitive Edition** ("Chrono Trigger DE" under the icon). The Java package stays
`org.belthasar.ct`. Upstream's app, and our releases before this one, have the application id `org.belthasar.ct`; the
two install side by side and share nothing. Ember syncs this app only: the old one has no provider. How a player's saves
move over: [ANDROID.md](ANDROID.md#coming-from-the-app-orgbelthasarct).

### The saves

All names are in the folder itself. One pattern: `ct_sram\.srm|ct_state([1-5]|_auto)\.sav`.

| Id | Kind | Bytes | What it is | Written by |
| --- | --- | --- | --- | --- |
| `ct_sram.srm` | `slot` | 8,192 exactly | The cartridge's battery: **three save slots in one file** | `fieldSramStore` (src/field_state.c) through `CtSaveRepairSwapIn` (src/save_repair.c) |
| `ct_state1.sav` to `ct_state5.sav` | `state` | at most 16,828,544 | The menu's five save states | `CtStateWrite` (src/savestate.c) |
| `ct_state_auto.sav` | `state` | the same | The autosave state, every 10 minutes by default | the same |

Two devices that both saved in the battery conflict as a whole, whichever slots they used.

A state holds its picture, chapter, era, level, play time, gold and time of saving inside the file. So there are no
`picture` rows, `needs` is null, and a `replace` with a picture answers `io`.

### What stays on each device

| File | Written by |
| --- | --- |
| `ct_settings.ini`: options and controls | `CtSettingsSave` (src/settings.c) |
| `ct_mapedits.dat`: the painted map cells, which come with the release | `tools/map_editor.py` |
| `ct_assets.dat`, `ct_wide.dat`, an older `ct_tables.dat`, the ROM: game data | the setup (src/launcher.c, `SetupActivity`) |
| `ct_sram.before-repair*.srm`: the battery as it was before a repair | `CtSaveRepairKeepOriginal` (src/save_repair.c) |
| `ct_sram.srm.new`, `ct_state*.sav.new`, `ct_state.tmp`: half-written or passing files | save_repair.c, savestate.c, field_states.c |
| `.NAME.sync`: a replace under way | `SaveFiles.java` |
| `picked-*.part`: an import under way | `SetupActivity` |
| `latest.log`, `ct_debug*` (F5), `ct_crash.*` | src/android.c, src/field_frameloop.c, src/field_load.c, src/crash_report.c |
| Art packs the player adds or exports | src/artpack.c |

A `ct_sram.srm.new` of 8,192 bytes with no `ct_sram.srm` is the one exception: the game had written it whole and not yet
renamed it, and takes it at its next start. The provider does the same rename before it lists or replaces.

## When a file is whole

Ember has to check these on the PC, and never send a file that fails.

**`ct_sram.srm`** is whole when all of these hold:

1. It is 8,192 bytes.
2. Slot `n` (0 to 2) is the `0x0A00` bytes from `n * 0x0A00`. Its sum is the little-endian word at `0x1FF0 + 2n`, its
   signature the word at `0x1FF8 + 2n`.
3. No slot with the signature `0xE41B` has a wrong sum.
4. At least one slot has a right sum and the signature `0xE41B`, or `0xE400 + 2n` (a save the player erased).

An erased cart (all `0xFF`) and a file of zeros fail rule 4. The sum is the ROM's (FF/FBE7): take the slot's
little-endian words from offset `0x09FE` down to 0, and add each to a 16-bit total together with the carry of the
addition before. The carry starts at 0.

Rule 3 covers the whole file: one signed slot with a wrong sum makes all of `ct_sram.srm` invalid, although the game
still loads the other slots. The battery then does not sync until that slot is saved over.

**A state** is whole when all of these hold (all numbers little-endian):

1. Bytes 0 to 11 are `BLSS`, then the version 1, then 43,112 (the size of the info block).
2. The info block starts at 12. Its first byte (used) is not 0, its third (picture width) is at most 128 and its fourth
   (height) at most 112.
3. At 43,124 there are three lengths of four bytes: the record, the room and the sound. Each is at most 8,388,608.
4. The file is exactly 43,136 bytes plus the three lengths.
5. The record starts at 43,136 and is 8,192 bytes, a battery image with slot 0 signed `0xE41B` and its sum right.

The room and sound parts have no sum, so damage inside them is not seen.

## What a power cut may take back

A save is flushed to disk before it takes the old one's place, and the new name is then flushed too (the folder, or
`MOVEFILE_WRITE_THROUGH` on Windows). The autosave state skips the second step, because it is written on the game's
thread: a power cut right after it may leave the autosave before it, whole. A file system that has no flush (`EINVAL`,
`ENOSYS`) does not fail a save.

## What Ember has to do on the PC

There is no provider on the PC. Place a save only while Belthasar is closed:

1. Check that the new bytes are whole, and that the file there is still the expected one. A `ct_sram.srm.new` of 8,192
   bytes without a `ct_sram.srm` is the present battery: rename it first.
2. Write the new bytes to a temporary file with a name that begins with a dot, in the same folder, and flush it to disk.
3. Rename it over the save. Flush the folder where the system can.

The game keeps no backup that it falls back to, so there is nothing else to update. Never delete a save first.

- A state the player deleted in the menu is gone from the list. Ember may bring it back: the contract has no delete.
- The battery and the states are independent. None has to move with another.
- A state always loads its save record. The running room and its sound come back only in a build that keeps them the
  same way (`CT_STATE_VERSION` and the size of its struct); another build says so on its log and enters the place as a
  loaded save does. `state_min` and `state_max` are both 1, the file's header version.

## Where the contract leaves room

| Case | What we do |
| --- | --- |
| `addons`, `needs` | Null. No save depends on a mod |
| `busy` | Only while the storage is not ready. A replace and an import are each one rename, so neither is left half done |
| A wrong size of a battery | `size`, not `invalid` |
| Android 8.1 and older | Every caller is refused: the certificate can't be checked there |
| `delete`, `insert`, `update`, another `call` | `UnsupportedOperationException`, and null for a `call` |
| The phone has no external storage | The game falls back to its internal folder; the provider answers `busy` and never lists another folder |

## Who may call

One app: `dev.dgl.launcher`, signed with Ember's certificate. Both are in `android/app/build.gradle`. A test may name
another app, only under another application id; Gradle refuses it under
`dev.solivan.chronotriggerdefinitive` and `org.belthasar.ct`, and refuses both test
properties in a release:

```sh
gradlew assembleDebug -PctTestId=dev.solivan.savetest -PctTestCaller=PACKAGE=AA:BB:...
```

The provider has a process of its own, `:saves`. Asking it loads no engine: no window, no sound.

## When the game counts as open

`GameActivity` takes a system lock on a file in the app's private folder before SDL starts the engine, and keeps it
until the process ends, in front or in the background. The system frees it after a crash or a kill. The setup screen is
not "open". A start waits for a replace under way, 4 seconds at most.

## How it is checked

```sh
python tests/android/run.py FOLDER                 # the tests (JDK and a C compiler)
python tests/android/run.py FOLDER --broken        # breaks the code in many ways; each has to fail a test
python tests/android/run.py FOLDER --gradle        # the released id takes no test caller
python tests/android/run.py FOLDER --real DIR      # saves the game wrote count as whole
tests/android/caller/build.sh caller.apk throwaway.jks
adb shell am instrument -w -r -e do hello dev.solivan.ctsavecaller/.SaveCaller
```

## What was tested

Checked once, 2027-01-01, with the Windows build and the Android app under a test id on an x86_64 emulator (Android 13).
The saves came from the game or the tests; nobody's own.

- **The tests**: all pass on Windows and Linux (the link test runs on Linux only: Windows makes no links without the
  privilege). Each of the 76 ways of breaking the code fails a test on Linux, and those of Windows' own lines on
  Windows. Gradle refuses a test caller under the released id.
- **The provider on the emulator**: `hello`, the list, a read, a replace of the battery and of a state. A stranger
  (`adb shell content query`) is refused. `running` is true with the game in front and in the background, false after it
  is killed; a replace while it is open answers `running`. Only the `:saves` process starts for a call.
- **States**: one saved by the Windows game loads on Android, and one saved on Android loads on Windows (room, sound and
  record). The compiler's layout of `CtScene`, the WRAM, `CtStateInfo` and the sound's restore point is the same for
  arm64 and x86_64 Android.
- **The battery**: an image was put on Android through the provider, loaded from the title's Load screen, saved into
  slot 2 on the world map by the game, and that file then loaded on Windows from the Load screen. The first image was not
  saved by a Windows battery write: it is the record the Windows game wrote into a state, with the place moved to the
  world map and the sum made again.
- **The app of its own**: release builds of `org.belthasar.ct` and of this app, installed side by side on the emulator.
  `tools/device/move_to_new_app.py` copied the battery, a state, the settings, the game's data and a folder; the old
  app's files were the same after it. The new app then listed and loaded the saves, saved in the game, saved and loaded a
  state and rewrote its settings. A real device was not tried. The provider's calls were made under a test id, which
  shares all of its code with this one.
- **Both builds** compile; the release APK is signed with the certificate above and shows the provider.

Not tested: an arm64 device (no state was loaded on one), Ember itself, the setup screen's import by hand on a device, a
full storage on a device, a power cut, macOS and Switch. A typical room state is about 342,000 bytes.
