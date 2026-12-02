# Llamasoft on the Atari for Android

The same program as `llamatron.exe` (the ST / Falcon emulation, the launcher, the remasters, the settings panel),
built as `libmain.so` under SDL3's Java activity. For Android handhelds with built-in controls (Retroid, Odin,
Ayn...), phones (touch controls) and dual-screen handhelds such as the **Ayn Thor**.

## What it does on Android

- **Handhelds**: the built-in controls are an ordinary pad to SDL, so every game's pad mapping, the remaps and the
  settings panel work as on the PC.
- **Phones**: with no pad connected, touching the screen brings up an on-screen pad (`src/touch.cpp`) that the
  program sees as an Xbox-style controller: a floating left stick (left half), a floating right stick (right
  half, for the twin-stick games), A / B / X / Y bottom right, LB / LT and RB / RT at the top corners, BACK (the
  settings panel) and START at the top middle. It goes away when a real pad connects.
- **Dual screens (Ayn Thor)**: the game plays on the main screen and the **settings panel stays open on the second
  screen** (owner's choice, 2026-12-02), laid out for fingers and worked by touch while the game runs: rows a
  finger high, tap a heading to open / fold it, toggles are switches, choices have < > halves, sliders run across
  the screen (tap or drag), drag the list to scroll, DEFAULT puts the picked row back. The pad: **BACK pauses the
  game and moves the pad to the lower screen** (a frame round it, "CONTROLLER" at the top, the top screen says
  so); BACK or B gives the pad back to the game. PAUSE / RESUME do the same by touch, QUIT GAME leaves it. Save / load state rows work while
  playing. In the launcher the second screen shows every setting. (`src/companion.cpp`, `src/android_display.cpp`,
  `CompanionDisplay.java`: an Android `Presentation` on the second display; the panel is drawn on our renderer,
  read back and copied there, at most ~30 times a second.)
- Android's back button opens the panel in a game, and is Esc on the launcher (it no longer closes the app).
- **Defender 2000** runs inside the app (owner 2026-12-02; on Windows it is `d2k.exe`, its own program): d2k's main as
  a function on the app's window and renderer (`src/d2k/inprocess.h`), with its own menu. On a second screen that menu
  is docked there and worked by touch (tap to change, drag to scroll, PAUSE / QUIT GAME buttons); Back pauses and
  gives it the pad. Touch controls and pads work as in the ST games. The cartridge and the high-res art pack
  (`d2k_art`, beside the cartridge) come from the release zip like the disks. The core's 68000 shares C names with
  ours, so its files are compiled with `src/d2k/vj_rename.h`; d2k's crt / menu / settings namespaces are renamed by
  macros (CMakeLists.txt). **The Android app is GPL-3** (the Virtual Jaguar core; licence in `files/game/licenses`).

## Game files

The repository has no game files. The app looks for disk images where the PC version looks in `game\`:
`Android/data/io.github.mightyflub.llamasoftatari/files/game/` on the device's storage (copy them over USB). Saves,
settings and the log go to `.../files/userdata/` beside it.

A build can carry them instead: `./gradlew assembleRelease -PgameDir=<the release's game folder>` packs that
folder into the APK; it is copied to the folder above on the first start (and again after an update).
CI does this: it takes the game folder from the latest Llamasoft on the Atari release zip (repository variable
`GAME_RELEASE_REPO` picks another repository), so the APK from Actions has every game in it.

## Building

CI (`.github/workflows/android.yml`) builds a release APK on every push and keeps it as an artifact
("LlamasoftOnTheAtari-android"). It is signed with the repository's own key, from four Actions secrets:
`ANDROID_KEYSTORE_BASE64` (the keystore file, base64), `ANDROID_KEYSTORE_PASSWORD`, `ANDROID_KEY_ALIAS` and
`ANDROID_KEY_PASSWORD`; the build checks them first and names any that's missing or wrong (never its value). The
versionCode is the CI run number, so each APK installs over the one before. A local build without the secrets is
signed with the debug key.

Locally: Android Studio (or the SDK command-line tools) with SDK platform 35, NDK 27.2.12479018 and CMake 3.31.6,
then from `android/`: `./gradlew assembleDebug` (`gradlew.bat` on Windows). The APK is in
`app/build/outputs/apk/debug/`. Install with `adb install -r <apk>`; `adb logcat -s llamasoft` shows the log.

## CRT look

The CRT+, CRT++ and Defender 2000 shaders run on SDL's GPU renderer through Vulkan: `Tools/build_spirv.py`
(glslang, `apt install glslang-tools`) compiles the same HLSL to SPIR-V (`<name>.spv.h`, committed). Re-run it
after changing a shader. Without Vulkan the app falls back to the plain renderer, without the CRT.

## Not done yet

- ADD TO STEAM and the fullscreen rows are hidden on Android.
- Touch layout per game (e.g. Gridrunner's pointer under the finger) and an in-app way to pick disk images.
- Tested so far: builds and the panel / touch code on Linux (`--companion=WxH` pretends a second screen); not yet
  on a device.
