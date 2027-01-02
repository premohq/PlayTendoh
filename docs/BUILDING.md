# Building Playtendeux

`make release` builds everything from source on Linux and writes the app to `build/app/PPSA99360`
and `dist/PS5-ECAM-vVERSION.zip`. Ubuntu 24.04 is what it is built on; WSL works.

## Requirements

- `clang-18`, `lld-18` and the LLVM 18 tools, with `clang` and `clang++` by those names too (Ubuntu's
  `clang` package): Porpoise's build calls `/usr/bin/clang`
- `cmake`, `ninja`, `git`, `make` and `python3`
- For RADV, the Vulkan driver: `meson`, Python's `mako` and `packaging`, `rsync`,
  `glslangValidator`, and LLVM, Clang, libclc, SPIRV-Tools and the SPIR-V translator for Mesa's
  OpenCL kernels

On Ubuntu 24.04:

```bash
pip install meson mako packaging
sudo apt install clang rsync flex glslang-tools llvm-18-dev libclang-18-dev libclc-18-dev libllvmspirvlib-18-dev llvm-spirv-18 spirv-tools
```

## Targets

```bash
make radv      # RADV, the Vulkan driver, with the driver patches RADV_PATCHES names (0006-0010 by default)
make azahar    # Azahar's core and its PS5 frontend (build/azahar)
make melonds   # melonDS's core and its PS5 frontend (build/melonds)
make release   # the app (build/app/PPSA99360), dist/PS5-ECAM-vVERSION.zip with its SHA256SUMS,
               # and dist/ps5cemu-vVERSION.elf, the eboot's ELF with its symbols
make check     # the same build with a stand-in for RADV: checks everything else, not an app
```

**Choosing the emulators.** `CORES` names the emulators a build takes, comma or space separated; it
works with `make release`, `make package`, `make build` and `make check`:

```bash
make release                             # CORES=all: every emulator a release has
make release CORES=none                  # the launcher alone, with the Wii U (Cemu is the app's own program)
make release CORES=eden,azahar,mgba      # those only
make release CORES=all,optional          # and Mupen64Plus, FCEUmm and ES-DE, which a release leaves out
```

The names are `azahar`, `melonds`, `eden`, `eglantine`, `porpoise` and the libretro cores `mesen`,
`mesens`, `mgba`, `paralleln64`, `beetlevb`, `pokemini` and `gw`; `libretro` is all seven. `optional` is
`mupen64plus`, `fceumm` and `esde` (ES-DE in the app's folder, as `PS5CEMU_WITH_ESDE=1`), which can be named
on their own too. An emulator left out is not linked or packaged even when an earlier build left it in
`build/`, and its sides say it is not in this copy.

**Eden and Porpoise in the app.** `make release IN_APP=1` also builds the two as core files
(`eden_core.so`, `porpoise_core.so`), which the app plays in its own process where they are, instead of
starting their programs. It is off, and no release has them, until each has been measured on consoles
against its program with the same games and settings and is no slower ([ROADMAP.md](ROADMAP.md), every
emulator in the app). To compare on a console, play the same build with the core file and with it taken out
of `eden/` or `retro/porpoise/`: without it the program plays.

**A pre-release or a release.** A build from a release's tag (`v6.0.0`) or from `Playtendeux`, the main branch, is a release; any other,
from `nightly`, is a pre-release (`make release CHANNEL=release` or `CHANNEL=nightly` says which). A pre-release
has a letter, A to Z, the pre-releases of a version counted: the Makefile's `PRERELEASE`, beside `VERSION`; move
it on for each one given to testers. It shows "Pre-release 6.0.0 C" in the screen's bottom-left corner at all
times, the launcher and every game (`port/app/prerelease.h`), sends reports from its first start until the
player says no in one (`docs/REPORTS.md`), and its ZIP and ELFs are named `-pre-C`. A release has none of that.

**A debug build.** `make release DEBUG=1` builds the same app with what helps develop and test it on a
console (`PLAYTENDEUX_DEBUG` in `port/CMakeLists.txt`), and names its ZIP and ELFs `-debug`. Now that is
[PS5_DevLoop](https://github.com/griches/PS5_DevLoop)'s `grab`: the frame shown, on request, as a PNG.
`port/devloop/grab.h` sits where a program shows its frames (`vkQueuePresentKHR`), so a grab is what the
screen shows, with in-game menus and loading screens over the game: every few frames the program tries to
remove `devloop-shot` in its own folder, and when that works the next frame goes into `devloop-shots` there,
which DevLoop sends on and deletes. The launcher (`port/ui/gfx.cpp`), the screens the DS and every
libretro core share (`port/melonds/screens.cpp`), Cemu (`port/cemu/DevLoopPS5.h`, `patches/cemu`), Azahar
(`patches/azahar`), and Eden and EglantinePS5 (`patches/eden`, `patches/eglantine`: at OpenGL's swap and at
Vulkan's present) have it. A program that shows its frames otherwise than through Vulkan calls
`devloop::Asked` before each frame and `devloop::SaveRgba` with it read back. DevLoop's `titles.json` names the app:

```json
"playtendeux": {
  "title_id": "PPSA99360",
  "request": "/data/homebrew/PPSA99360/devloop-shot",
  "folder": "/data/homebrew/PPSA99360/devloop-shots"
}
```

Porpoise X answers it at its one present, where it draws its in-game menu over the game in the same pass:
`tools/retro/prepare.py` puts it there, with this checkout's `grab.h`, and gives Porpoise's build `PLAYTENDEUX_DEBUG`
in a debug build. A staged Porpoise is kept only for the same mode (debug or not).
Mupen64Plus and FCEUmm (`CORES=optional`) answer it from the picture their frontends draw, as it is presented
(`tools/retro/prepare.py`); each of these is kept staged only for the same mode too.

**The version** is set in one place, `VERSION` in the `Makefile`. The launcher and the boot log
show it (`port/CMakeLists.txt` reads it), and `tools/package.sh` writes it into the app's
`param.json`: `3.0.0` is `contentVersion` `03.000.000` and `masterVersion` `03.00` (`2.0.0d` was
`02.000.004`: the patch number in hundreds, then the letter).

**Crash reports.** A crash leaves `[crash]` lines in the boot log: the crashed instruction, the
registers and the code addresses on the crashed thread's stack, as numbers. With the release's ELF
(`make release` keeps it in `dist/`), `tools/symbolize-crash.py` turns them into function names:

```bash
python3 tools/symbolize-crash.py dist/ps5cemu-v3.0.0.elf boot.log
```

`make help` lists every target. `make deps` fetches every input at the revision pinned in
`tools/deps.json`, then builds the libraries the emulators need for the PS5 into `build/sysroot`:

- Cemu, and Mihawk's PS5 build of Azahar (with its dynarmic and the submodules it builds with)
- melonDS, at its 1.1 release's commit
- the PS5 Native App Boilerplate (payload SDK, runtime, packaging tool)
- pacbrew's prebuilt PS5 libraries
- Boost, pugixml, libzip, glslang and RapidJSON
- Mihawk's PS5_Mesa, PS5_Vulkan and payload SDK fork
- compiler-rt's emulated TLS and CPU-model builtins
- ProsperoEdenX, the Switch side's program (`make eden` builds it; with `IN_APP=1` its core file too)
- EglantinePS5 at its `tools/deps.json` pin, built as the Switch 2 side's child runtime (`make eglantine`, in
  `.deps/eglantine` with its own inputs beside it)

**RADV.** `make radv` builds the driver with PS5_Vulkan's own recipe, from the pinned Mesa fork and
the payload SDK fork, whose platform layer the PS5 winsys is built on. It then builds the same
revision again with the port's driver patches (`patches/mesa`) that `RADV_PATCHES` names, configured
as the recipe configures its release, and that build is the one the app links:

- `RADV_PATCHES=0006,0007,0008,0009,0010` and `0015` to `0021`, the default. 0006: VideoOut's refresh rate asked for again once
  the new launcher is gone. Without it, a game with **120 Hz output** stays at the launcher's
  59.94 Hz, because the driver opens VideoOut once per process and the new launcher opens it first.
  0007: a destroyed buffer's memory is kept until the GPU has run the work already submitted with
  it. Without it, that work can reach unmapped memory, and a GPU fault stops the whole console
  (3.0.0's driver had this fix; the newer driver does not). 0008: submissions handed to a thread of
  their own when the app asks (`asyncSubmit` in `ps5cemu.json`), so the AGC call no longer blocks
  Cemu's GPU thread. 0009: how long the waits for the GPU sleep between looks, chosen by the app
  (`gpuWaitSleepUs`), and fence status without a clock read. Neither changes anything unless the
  app asks. 0010: the display gets up to 2.5 seconds to settle at 119.88 Hz before the driver goes
  back to 59.94 Hz; right after the change its vblanks come irregularly, and a TV that does refresh
  at 120 Hz was measured too slow (#103). 0015 to 0021: fences that
  cannot be signalled ahead of the GPU, no wait as a render pass begins or draws on where the last one did,
  freed memory given back before more is asked for, new buffers zeroed past the cache, zeroes where a shader
  reads an address no buffer has, and pipelines with a geometry shader kept in the shader cache.
  `driverDrawOn`, `driverStreamZero` and `driverStrayReads` in `ps5cemu.json` turn three of them off. They
  change the driver's build id, so every game compiles its shaders once more.
- With `IN_APP=1` the default adds 0011-0014, ProsperoEden's own fixes to the same driver, which the
  Switch's games need once they play in the app: a dropped geometry shader draw no longer reads address
  0 (a hang), long runs of transfers are split as draws are, a refused shader builds no pipeline instead
  of crashing, and the shader cache is on whatever ids the HEN left the app. None has been measured on
  a console: no release has them until the cores they are for do.
- `RADV_PATCHES=0004,0006`: those patches, by number; `RADV_PATCHES=all`: the earlier experiments,
  0001-0007, for [DRIVER-PERFORMANCE.md](DRIVER-PERFORMANCE.md)'s first A/B runs (0008 and 0009
  replace parts of 0001-0003 and do not apply over them); `RADV_PATCHES=` (empty): the recipe's
  archive as it is.

The patched tree is made in a temporary index of the fork's repository, so its checkout stays at
the pin, and a change of patches recompiles only the files they touch. `make build` links again
whenever the driver archive changed, which ninja alone would not notice. A RADV build made elsewhere
can be used instead: point `RADV_ARCHIVE` and `RADV_SDK` at it and at the SDK fork it was built
with. The link follows PS5_Vulkan's recipe for titles (`tools/link.sh`).

**Azahar.** `make azahar` (`tools/build-azahar.sh`) builds Azahar's core libraries with the same
PS5 toolchain as Cemu (`tools/ps5.cmake`), without its own frontends, and builds the app's PS5
frontend for it (`port/azahar`'s window, input, sound and in-game menu hook) in Azahar's tree. It
shares Cemu's copies of fmt, glslang, zstd and OpenSSL, so the app has one of each, and writes the
list of archives the app links to `build/azahar/azahar_ps5_libraries.txt`. Without that build, the
app still builds, and 3DS games say why they cannot start.

**melonDS.** `make melonds` (`tools/build-melonds.sh`) builds melonDS's core (its JIT, its software
renderer, teakra, FreeBIOS) with the same toolchain, with `patches/melonds` on a `ps5` branch of
`.deps/melonDS` (`tools/melonds-patches.sh`): the build takes an outside frontend, and the JIT's code
goes in executable direct memory (`ps5platform/exec.h`) with no fast memory. Its PS5 frontend
(`port/melonds`: the DS's platform, the DualSense, AudioOut) is built in melonDS's tree, and
`build/melonds/melonds_ps5_libraries.txt` lists the archives the app links. teakra and xxHash are
renamed (`Teakra`, `XXH_NAMESPACE`) so they cannot meet Azahar's. The screens' shaders
(`port/melonds/shaders/`) are compiled into `port/melonds/shaders.h` by `tools/render-shaders.sh`,
as the UI kit's are. Without that build, the app still builds, and DS games say why they cannot
start.

**Link check.** `make check` links with a driver stand-in instead of RADV. That proves everything
else compiles, links and packages, but its output (`build/app-check`) is not an app.

## How it fits together

| Path | What it is |
|---|---|
| `port/ps5/` | The console layer: the DualSense, VideoOut through Vulkan, logging, notifications, the sandbox escape, JIT memory and thread placement |
| `port/cemu/` | Cemu's platform classes for the PS5: the memory mapper, fibers, AudioOut, the DualSense controller, and a Microsoft-ABI bridge for the recompiler, since the PS5 target has no `ms_abi` |
| `port/app/` | Cemu's start-up without wxWidgets, the game list, game icons and box art, graphic packs, controller settings, installs, and what the app shows over a game: both in-game menus, the GamePad's screen and the touchpad's cursor |
| `port/azahar/` | Azahar's side: the 3DS library (read by the launcher itself), its controls, and its PS5 frontend (built in Azahar's tree): the window on VideoOut, the DualSense as the 3DS, AudioOut, CIA installs |
| `port/melonds/` | The DS side: its library (read by the launcher itself), and melonDS's PS5 frontend (built in melonDS's tree): the DS's platform, its two screens on VideoOut, the DualSense as the DS, AudioOut |
| `port/frontend/` | The launcher (`shell/`): the Wii U, Switch, DS and 3DS sides of one shell and one layout (themes are skins over it), opening on the side last used, drawn with the UI kit; the settings (`settings.h`), games' own settings included |
| `port/ui/` | The UI kit the new launcher draws with: Vulkan on the RADV the app links, presenting to VideoOut; signed-distance shapes and text (Lexend baked by `tools/render-sdf-font.sh`), pictures, springs, the DualSense as actions, and the design's tokens |
| `port/main_ps5.cpp` | The entry point: the sandbox escape, logs, Cemu's core, the launcher, the game |
| `patches/cemu/`, `patches/azahar/`, `patches/melonds/` | The port's changes to Cemu's, Azahar's and melonDS's own files |
| `tools/` | The dependencies, the builds, the PS5 link (`link.sh`), the packaging (`package.sh`), the artwork and the launcher's preview |
| `sce_sys/` | The title's `param.json` and its home screen background, `pic0.dds` |

### Changing Cemu, Azahar or melonDS

The port's changes to each emulator are the patches in `patches/cemu/`, `patches/azahar/` and
`patches/melonds/`, which the build puts on a branch named `ps5` in `.deps/Cemu`, `.deps/PS5_Azahar`
and `.deps/melonDS` (`tools/cemu-patches.sh apply`, `tools/azahar-patches.sh apply`,
`tools/melonds-patches.sh apply`). To change one, edit its checkout
on that branch, commit there, then run its script with `export` to write the patches again.

Each build holds the branch against the patches, one by one, by patch ID (the change, not its message).
Patches added since the branch was made, as a pull brings them, are applied on it. Commits of its own,
not exported yet, are built as they are, and the build says so. When the two differ otherwise, the
build stops rather than leave patches out, and its message says what to do: if the patches are the
newer, make the branch again at the pinned commit (`git -C .deps/Cemu checkout -q -B ps5 PIN`, with the
message's checkout and commit), and the next build applies every patch on it; if the branch is the
newer, `export` writes it. `make release` takes the patches only as they are: commits not exported, or
changes not committed, in a checkout stop it.

## Artwork

Everything the app and this repository show is drawn by a script, so it can be changed in one place
and drawn again:

| Script | What it draws |
|---|---|
| `tools/render-sdf-font.sh` | Lexend's signed-distance atlas for the launcher (`port/ui/fonts/lexend.sdf`, committed) |
| `tools/render-menu-fonts.py` | Lexend's Regular, Medium and SemiBold for the in-game menus, which ImGui draws (`port/ui/fonts/Lexend-*.ttf`, committed). Needs fontTools |
| `tools/render-gametdb.py` | GameTDB's game information, as the game pages and in-game menus read it (`port/app/gametdb`, committed) |
| `tools/render-names.py` | The classics' and the discs' names in the menus' languages (`port/app/gametdb/names.tsv.gz`, committed), from Wikidata (CC0) and the `wiitdb-*.txt` title lists in Dolphin's `Data/Sys`. `--from FOLDER` keeps Wikidata's answers there, to run again without asking |
| `tools/render-background.py` | The Wii U Homebrew Launcher's background as a still picture, which the icons, the home screen background and the banner draw on. The launcher draws it moving (`port/frontend/shell/shell.cpp`) |
| `tools/render-icons.py` | The launcher's icons: the GamePad on the bubbles, the 3DS on the waves, the DS on melon green with its pixels, and the Wii U and 3DS side by side. Run by `package.sh` |
| `tools/render-shaders.sh` | The UI kit's and the DS screens' SPIR-V (`port/ui/shaders.h`, `port/melonds/shaders.h`, committed), with a glslangValidator |
| `tools/render-presentation.py` | Playtendeux's art: the logo (the launcher's mark: every console's controller in a ring, as `port/frontend/shell/consoles.cpp` draws it) with its name, as the PS5 home screen's background (`sce_sys/pic0.dds`, installed as `pic0.dds` and `pic1.dds`, a 3840x2160 BC7 DDS it encodes itself), its tile (`sce_sys/icon0.png`) with `--banner` the README's `docs/banner.png`, with `--wordmark` and `--mark-svg` the site's `site/wordmark.png` and `site/mark.svg`. Needs Pillow, numpy and the fonts: the name's is Typodermic's Zrnic, whose licence allows fixed artwork but not sharing the font, so it is not in this repository and `--title-font` names your own copy; "tendeux" is in a second face, Sayunu's Nu Hanafudaya (images made with it may be published, the font may not be shared), which `--tail-font` names, your own copy too. Its output is committed, so the build does not |
| `tools/render-banner.py` | 4.0's banner (three bands, `docs/banner.svg` when it is run), kept for the trailers; the README's is `render-presentation.py --banner`'s |

All but `render-presentation.py` and `render-menu-fonts.py` need only Python's standard library.

## The launcher on a PC

`tools/preview-shell.sh` builds the launcher's own code for the PC and saves its screens as PNGs in
`build/shell-preview`, so a change to the layout can be seen without a console: its own code and the
UI kit run as on the console, drawing with the PC's Vulkan (Mesa's lavapipe will do: `libvulkan-dev`
and `mesa-vulkan-drivers`, with `libfreetype-dev`), with sample games, graphic packs and controllers
in place of the emulators (`tools/launcher-preview/console.cpp`). A script presses the DualSense's
buttons and says when to save a screen. It needs `make deps` first, and zlib's headers
(`zlib1g-dev`). Its scripts are
`tools/launcher-preview/shell-screens.txt` (every screen), `shell-first.txt` (a first start, with
`PREVIEW_FIRST=1`) and `shell-remote.txt` (the remote touch screen's page on each side, with
`PREVIEW_REMOTE=1`).

`tools/settings-check.sh` builds the same code with a check of every console's Settings in place of the
screens: each row that holds a value is changed as Left or Right changes it, and must show the change,
keep it past a restart and leave every other console's settings as they were (but those every console
shares); each game's own settings likewise. Run it after a change to Settings' pages or rows, or to how
settings are kept. With bubblewrap (`bwrap`) it runs in a sandbox with a `/data` of its own, so
Porpoise's rows, which write `/data/porpoise`, are checked too.

## The remote touch screen on a PC

The remote touch screen's server (`port/stream`) builds on a Linux PC too, with a stand-in for its
JPEGs, so its protocol can be tested without a console: ports, routes, the WebSockets, the video's
back-pressure, touches and their edges, validation, expiry, takeover and restart
(`tools/tests/test-stream.py`), and the page's touches and pictures in node
(`tools/tests/test-stream-browser.js`). It needs OpenSSL's headers (`libssl-dev`) and pacbrew's fmt
from `make deps`:

```sh
mkdir -p build/tests/fmt && cp -r .deps/pacbrew-*/opt/ps5-payload-sdk/target/user/homebrew/include/fmt build/tests/fmt/
c++ -std=c++20 -pthread -DFMT_HEADER_ONLY -Ibuild/tests/fmt -Iport/stream tools/tests/stream-host.cpp \
    port/stream/stream.cpp port/stream/websocket.cpp -lcrypto -o build/tests/stream-host
python3 tools/tests/test-stream.py build/tests/stream-host
python3 tools/tests/test-upload.py build/tests/stream-host
node tools/tests/test-stream-browser.js
```

`test-upload.py` sends files to the files page (`/files`, `port/stream/files.h`): whole, refused
names and folders, nothing replaced, and a file cut short leaving nothing behind.

## Tests on a PC

`.github/workflows/tests.yml` runs these at every push and pull request, on Ubuntu 24.04, with only
what they need fetched (`python3 tools/deps.py fetch pacbrew pugixml dr_mp3 rapidjson`; `deps.py fetch`
with names fetches only those items): `tools/lang.py check`, `tools/tests/test-keyboard.sh`,
`test-netfs.sh`, `test-archives.sh` (with `libarchive-dev`, `libzip-dev`, `libzstd-dev` and `p7zip-full`),
`test-paths.sh` (the four systems' folders, new and from before, with nothing else needed),
`test-reorganize.sh` (an install from before given a folder for each system and put back: a file in the
way, a move that fails, a power cut),
`test-eden-paths.sh` (the launcher and the patched Eden program pick the same folder, on the console
and with the app on a drive; after fetching `prosperoedenx` and `tools/eden-patches.sh apply`), `test-eden-addons.sh` (where the patched Eden program
finds a game's update and DLC: its own folder in any games folder, else the files beside it, by their
names), `python3 -B tools/tests/test-separate-systems.py`
(the copying tool, and the ways it refuses), `test-saves-paths.sh` (backup and restore in both layouts,
with `pkg-config` and `libfmt-dev`),
`test-music.sh` (with `ffmpeg`), `test-update.sh` (an update's ZIP unpacked four files at a time, with
`libzip-dev` and `libfmt-dev`; `CXX=g++ SANITIZE=thread` runs it under ThreadSanitizer),
`test-catalog.sh` (the library's `library.json`: every side's games, games in archives, play time),
`test-names.sh` (the games' names in the menus' language),
`test-screens.sh` (where the DS's screens go: every layout, swap, quarter turn and gap),
`test-saves.sh` (Back up to USB and Restore from USB, into a writable `/mnt/usb0`, with `libfmt-dev`),
and the remote touch screen's tests above. The same commands run them on your own PC.
