# Android

The playable host (`Belthasar`: the field, the overworld, battles, menus, sound) builds as an Android app. On-screen
touch controls are drawn over the picture, and a Bluetooth or USB controller works too.

## The app

This edition's app is **Chrono Trigger Definitive Edition** ("Chrono Trigger DE" under the icon), application id
`dev.solivan.chronotriggerdefinitive`. The Java code keeps upstream's package `org.belthasar.ct`, so that rebases stay
easy. Upstream's app, and our releases up to now, have the id `org.belthasar.ct`: the new app installs beside them and
shares nothing with them.

### Coming from the app `org.belthasar.ct`

The new app starts empty. Android lets no app and no file manager read another app's folder, so the copy is made from a
computer with USB debugging on. **Do not uninstall the old app first: that deletes its saves.**

1. Install the new app, open it once, and close both apps.
2. `python tools/device/move_to_new_app.py SERIAL --show` says what it would copy; without `--show` it copies.
   `adb devices` names SERIAL.

It copies the battery save, the save states, the settings, the game's data and the rest of the folder, checks each file
by SHA-256, makes it writable for the new app, and changes nothing in the old app. A different save that the new app already has stops it. Without a
computer, only a battery save that you can reach as a file (a backup) can be chosen in the new app's first screen.

## What the APK does and does not contain

- **No game data.** The APK is built DATA-FREE (`android/CMakeLists.cmake`: `CT_DATAFREE`, always), like the desktop
  release's `Belthasar`: no table made from the ROM is compiled in, so an APK built from the shapes
  (`tools/gen/shapes.py install`) holds no byte of the game, and that APK is the one a release ships
  ([RELEASE.md](RELEASE.md)). On first launch the app asks for the game's data and copies it into its data folder,
  `Android/data/dev.solivan.chronotriggerdefinitive/files/`. Every later launch goes straight to the title screen.
- **The data is made on a computer, from your own dump.** The desktop Belthasar's ROM screen
  ([ROM.md](ROM.md#the-players-start-the-rom-screen)) leaves in its data folder `ct_assets.dat` -- the game's data with
  the tables inside (`tools/gen/pack_tables.py into`) -- and, when it found a Steam copy, `ct_wide.dat` (the Steam
  margins, [WIDESCREEN.md](WIDESCREEN.md)). Those two and the battery save `ct_sram.srm` are all the app takes; it never
  takes the ROM, which only the setup reads. The app and the desktop setup should be the same release: a container
  whose tables are laid out for another version, or that another version's setup made (the data's revision stamp,
  [ROM.md](ROM.md#the-data-free-belthasar)), is refused with a message.
- **Each file is known by its content and checked before it is kept** (`SetupActivity`): a ROM-free `ct_assets.dat`
  (the header and directory, as `CtAssetsOpen`; the tables inside, or an earlier setup's `ct_tables.dat` beside it), a
  `ct_wide.dat` (`CTWD`, version 3), a save's 8192 bytes. A file that fails is dropped with the reason, the one already
  there stays, and the game only starts on files that pass; `src/android.c` checks them again before the engine reads
  them (a file replaced by hand) and says so instead of closing.

## Requirements (Windows)

| What | Where it comes from |
|---|---|
| Android SDK, platform 36, build-tools | Android Studio's SDK Manager (`%LOCALAPPDATA%\Android\Sdk`) |
| NDK **28.2.13676358** (r28c) | SDK Manager > SDK Tools > *NDK (Side by side)*, or `android-ndk-r28c-windows.zip` unpacked to `Sdk\ndk\28.2.13676358` |
| CMake **3.22.1** | SDK Manager > SDK Tools > *CMake*, or `cmake-3.22.1-windows.zip` unpacked to `Sdk\cmake\3.22.1` |
| A JDK 17+ | Android Studio's bundled one: `C:\Program Files\Android\Android Studio\jbr` |
| SDL2's **source** (2.32.10) | `powershell -ExecutionPolicy Bypass -File tools\get_sdl2_src.ps1` -> `third_party\SDL2-src` |
| Dear ImGui | `tools\get_imgui.ps1` (it is already there if the desktop build has the menu) |
| `src/data/*.h` | a tree `tools/setup.py` set up (docs/ROM.md), or, with no ROM, their shapes: `python tools/gen/shapes.py install` (what a release builds from) |

The Gradle wrapper downloads Gradle 8.14.3 and the Android Gradle Plugin 8.13 on first use, unless they are already
in `%USERPROFILE%\.gradle`.

## Build

```bat
cd android
echo sdk.dir=C:\\Users\\<you>\\AppData\\Local\\Android\\Sdk> local.properties
set JAVA_HOME=C:\Program Files\Android\Android Studio\jbr
gradlew.bat assembleDebug
```

The APK is `android\app\build\outputs\apk\debug\app-debug.apk`. A release's APK comes from
`python tools/release/package.py --android` (`assembleRelease`, signed with the release key: `android/keystore.properties`
or the `ANDROID_KEYSTORE_*` variables, android/app/build.gradle) -- in practice from the release workflow
([RELEASE.md](RELEASE.md#the-release-workflow)). It holds `arm64-v8a` (phones) and `x86_64` (the
emulator); `abiFilters` in `android/app/build.gradle` picks them. The native code is compiled with `-O2` even in the
debug build, so it runs at full speed.

You can also open `android/` in Android Studio and press Run.

Install on a phone with USB debugging on:

```bat
"%LOCALAPPDATA%\Android\Sdk\platform-tools\adb.exe" install -r android\app\build\outputs\apk\debug\app-debug.apk
```

### How it is put together

- `android/app/build.gradle` runs the NDK's CMake on the **root** `CMakeLists.txt`. Its `if(ANDROID)` branch includes
  `android/CMakeLists.cmake`, which builds `libSDL2.so` from `third_party/SDL2-src` and `libmain.so` from the same
  source list as the desktop `Belthasar` (`CT_FIELD_SRC`), plus `src/android.c` and the data-free loader
  (`src/datapack.c`, `src/tables/tables_storage.c`). The desktop targets are untouched.
- SDL's Java glue (`org.libsdl.app`) is compiled straight from `third_party/SDL2-src/android-project`.
  `GameActivity` is SDL's activity. `SetupActivity` is the first-run file picker.
- `src/android.c` (`CtAndroidConfigure`, called first thing in `main`) makes the data folder the working folder. It
  points `CT_SRAM` and `CT_SETTINGS` there, sends stdout/stderr to `latest.log` in it, and starts the game
  with `--assets ct_assets.dat --boot` (the title screen).
- The sound processor's program runs as a coroutine (`src/sound/coro.c`). Bionic has no `ucontext`, so on arm64 and
  x86_64 the switch is the file's own few instructions (the callee-saved registers and the stack pointer); any other
  ABI falls back to a thread taking turns, tens of microseconds a switch. A song's upload is ~10,000 switches: on that
  thread the title's song froze the picture 3.7 s and every fight's start stalled.
- The picture goes through SDL_Renderer on OpenGL ES. The OpenGL 3.3 and Vulkan backends of the desktop are not
  offered on Android.

## Getting the files onto the device

Copy `ct_assets.dat` from the desktop Belthasar's own folder (beside `Belthasar.exe` / `Belthasar`; a developer's
`python tools/setup.py` leaves it in `build/player/` -- not the root's `ct_assets.dat`, which has no tables) to the
phone -- USB, a cloud drive, ... -- with `ct_wide.dat` and `ct_sram.srm` if you want them, then press *Choose the
game's files* and pick them, all at once or one by one.

Or push them by hand:

```bat
adb push ct_assets.dat /sdcard/Android/data/dev.solivan.chronotriggerdefinitive/files/
adb push ct_wide.dat /sdcard/Android/data/dev.solivan.chronotriggerdefinitive/files/
adb push ct_sram.srm /sdcard/Android/data/dev.solivan.chronotriggerdefinitive/files/
```

A file that adb wrote belongs to the shell, and the app cannot write it: the game then says NOT SAVED. After pushing a
battery save, or any file the game writes, run this with the app closed:

```bat
adb shell chmod 666 /sdcard/Android/data/dev.solivan.chronotriggerdefinitive/files/ct_sram.srm
```

To pick other files later, clear the app's storage (Settings > Apps > Chrono Trigger Definitive Edition > Storage). Saves live in the same
folder, so back up `ct_sram.srm` before you clear it.

## Controls

The app is set up for the AYN Odin 3 and the Retroid Pocket 5; any other controller or phone works the same way.

- **Start + Select**, pressed together, or the **Back** button open the Balthasar Menu (`src/menu_ui.cpp`). The same
  buttons, or B, close it. The menu works with the controller and by touch.
- **The Odin's buttons** drive the game as printed: A confirms, B cancels. If A and B act the wrong way round, change
  *Controls > Button layout* to *Nintendo (swapped)*: the Odin's own "controller style" setting changes what its buttons report.
- **The Retroid's buttons**: match *Controls > Button layout* to the Retroid's *Controller style*: *Nintendo* for Retro,
  *Nintendo (swapped)* for Xbox.
- **Game speed**: L2 is slower and R2 is faster, 1x to 4x, for where you are (in a fight or outside one).
- **Save states** are `ct_state1.sav` to `ct_state5.sav`, in the same folder as `ct_sram.srm`.
- **Sync with the PC**: the app lets Ember, the owner's launcher, read and replace the battery save and the states
  ([ember-saves.md](ember-saves.md)).
- **Every button** can be changed under *Controls*: select a row, press A, then the new button.
- **Touch controls** (`src/touchpad.c`): off by default; *Overlays > Touch controls* switches them on, with their
  opacity and size. The d-pad is bottom left (eight directions; a finger may slide). A/B/X/Y are bottom right, placed as
  on the SNES pad. L and R are in the top corners, with Select under L, Start under R and MENU under Select. They appear
  at a touch and hide when a controller button is used.
- **Input display**: *Overlays > Input display* draws a small SNES pad that lights each button the game receives.

The settings are saved in `ct_settings.ini` in the data folder. On Android the picture also starts in widescreen at the
screen's own size, with *Widescreen scene fixes* and *Remove bottom black bar* on. A settings file from before the Balthasar Menu
gets these new defaults once; the rest of it is kept. On the desktop all of these start off, and headless runs never
read the settings file, so the regression suite is unchanged.

## Logs

`latest.log` in the data folder holds what the desktop build prints to the console:

```bat
adb shell cat /sdcard/Android/data/dev.solivan.chronotriggerdefinitive/files/latest.log
```
