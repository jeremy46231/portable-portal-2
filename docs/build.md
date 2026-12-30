# Portal 2 for Mac, Linux and Windows

This is a native port of the leaked Portal 2 source. It builds for ARM64 Macs, for Linux on x86-64, ARM64 and 32-bit ARM, for 32-bit Windows, the original target, and for 64-bit Windows. The Mac and Linux builds use no retail program or library, but the game needs your own copy of Portal 2 for its maps, sounds and other files.

`git diff 60b02ec` shows every change to the leaked code. Commit `60b02ec` is the unmodified import.

## Make a copy to play

One command builds a version and puts a package of it in `dist/`. There are two kinds:

| | Self-contained | Needs game files |
|---|---|---|
| Holds Valve's game files | Yes, all of them | No |
| Runs on a computer without Portal 2 | Yes | No, Portal 2 has to be installed there |
| Command | `tools/package.py VERSION --self-contained ASSETS` | `tools/package.py VERSION --needs-game-files` |
| Name | `Portal 2-VERSION-self-contained` | `Portal 2-VERSION-needs-game-files` |
| Size | About 12 GB | Under 1 GB |

**The self-contained package is the one to use. It holds Valve's files, so it is not for sharing.** `ASSETS` is the archive that `tools/assets.py` makes, or the folder it unpacks to. See [Retail files](#retail-files). The build stops if any game file is missing or changed. The finished game reads no other copy of Portal 2, and ignores Steam, CrossOver and `PORTAL2_STEAM_DIR`.

```bash
python3 tools/package.py mac           --self-contained portal2-assets-BUILD.tar.zst
python3 tools/package.py linux-x86_64  --self-contained portal2-assets-BUILD.tar.zst
python3 tools/package.py linux-arm64   --self-contained portal2-assets-BUILD.tar.zst
python3 tools/package.py linux-armhf   --self-contained portal2-assets-BUILD.tar.zst
python3 tools/package.py windows-x64   --self-contained portal2-assets-BUILD.tar.zst
python3 tools/package.py windows-x86   --self-contained portal2-assets-BUILD.tar.zst
```

For the other kind, put `--needs-game-files` in place of `--self-contained` and the archive. That package looks for Portal 2 in Steam's usual folders, on a Mac also in the default CrossOver bottle, or in `PORTAL2_STEAM_DIR`.

The first build of a version takes 10 to 20 minutes, and needs the tools for [Mac](#building-on-a-mac), [Linux](#building-on-linux) or [Windows](#building-for-windows). The Windows versions build on Linux.

| Version | Start | Settings and saves |
|---|---|---|
| Mac | Open the app | `~/Library/Application Support/Portal 2` |
| Linux | `run.sh` in the folder | `~/.local/share/Portal 2` |
| Windows, self-contained | `portal2.exe` in the folder | In the folder itself, under `portal2` and `update`, as in retail |
| Windows, needs game files | `Play Portal 2.cmd` in the folder | The same |

A Linux package runs on systems as new as Ubuntu 24.04 or Debian 13. It uses their graphics drivers. Put a Windows package somewhere you can write, not in `Program Files`. For the Mac and Linux, `--zip` also makes one file to move the package with. A package fails to build if its programs hold the path of your checkout or home folder, so it does not show who built it.

## What replaces the missing parts

The leak lacks some libraries that Valve licensed or kept apart. The port fills each gap as follows.

| Part | Replacement |
|---|---|
| Physics | [Valve's IVP/Havok library, rewritten to match retail's machine code](#physics), in `ivp/` and `vphysics/`. It started from commit `bdd015e96addae88181c9ed957aed3969448e680` of [a community reconstruction](https://github.com/coldsofthardware/portal2-reconstruction). |
| Cutscenes and other Bink videos | FFmpeg 7.1.6, in `avi/bik_ffmpeg.cpp`. `tools/libraries.py` compiles the few parts the game needs. |
| MP3 sound | [dr_mp3](https://github.com/mackron/dr_libs) 0.7.5 before its release (commit `7f032b984ae5dd3ab8a58721375aca9200f91965`), kept unedited in `thirdparty/dr_mp3` and used by `vaudio_drmp3/` |
| Character responses | Source from the Alien Swarm SDK. See [its origin and edits](../common/responserules/runtime/PROVENANCE.txt). |
| Localization | `build_macos/stubs/localize_impl.cpp`, English only |
| Puzzle Maker | Valve's compiled `puzzlemaker_lib.lib`, which has no source. 32-bit Windows links it. For the other versions `compat/puzzlemaker/translate.py` turns its machine code into C during the build, with [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) v0.19.0 (commit `e71693bb389e604cefd2f39dc35cc18b1a8ff5c2`, MIT license), and the adapters beside it connect that to the 64-bit game. `thirdparty/xboxrecomp` holds the files that the translation uses, unedited. The rest of the project was left out. GitHub's archive of that commit had the SHA-256 `a53250f3678a0152b4f0daea4cd529fb2a9aeafaccb68f47c76892b63fa6b329`. The C is Valve's code, so it stays in `build_puzzlemaker/`, which Git ignores. |
| Steam | Off in every build. Each links [our stand-in](../build_macos/stubs/steam_api_stub.cpp) as `steam_api`, which reports that Steam is not running. |

Graphics use OpenGL through Valve's own ToGL layer. SDL handles the window and input. JPEG pictures use the library in `utils/jpeglib`, as Valve's own project files do.

Valve's math uses Intel SSE functions. On ARM they come from [sse2neon](https://github.com/DLTcollab/sse2neon) v1.9.1 (commit `92f6de174717aef09033ad21568d5bb9e5470404`, MIT license), kept unedited in `thirdparty/sse2neon`. [compat/arm/xmmintrin.h](../compat/arm/xmmintrin.h) holds its settings and the 32-bit ARM divide and square root.

This page describes the Mac and Linux builds. [Windows](#building-for-windows) fills the same gaps the same way, but draws with Direct 3D 9 as Valve did.

## What does not work

[known-gaps.txt](../known-gaps.txt) lists everything that is left out, with the reason. `python3 tools/gaps.py --list` prints it. The main ones are:

- Steam features such as matchmaking, achievements and the workshop. LAN play works through the `connect` command. The Puzzle Maker cannot publish.
- Leaderboards and saved best scores in Challenge Mode, which need Steam. Co-op Challenge Mode, which needs Steam's online lobbies. Online co-op, which shows Valve's message that Steam is required. Split-screen co-op works: press X on a second controller in the co-op menu, or type `ss_map mp_coop_lobby_3` in the console.
- Languages other than English.

## What has been verified

This is the state in December 2026. "Retail levels" means that scripted scenes in some levels end as expected and that every level loads. It does not mean that the levels were finished.

| Version | Never run, only built or read | Passed in automatic tests | Ran on a real machine |
|---|---|---|---|
| Mac | Rumble, and a controller plugged in after the start | Retail levels, menus and fullscreen | Yes, on an Apple Silicon Mac: the tests, and chapter one played by a person |
| Linux x86-64 | Drawing with a graphics card | Home-made maps, retail levels and four whole chambers, drawn without a graphics card | No, only cloud machines and a container |
| Linux ARM64 | Drawing with a graphics card | Home-made maps and retail levels, in a container on a Mac, drawn without a graphics card | No |
| Linux 32-bit ARM | Retail levels | Home-made maps, in the QEMU emulator, on an older commit | No |
| Windows 64-bit | Fullscreen, the retail main menu, `srcds.exe`, `vbsp` and `vvis` | Home-made maps and retail levels, in Wine, drawn without a graphics card | No |
| Windows 32-bit | Fullscreen | Home-made maps and retail levels, in Wine, drawn without a graphics card | No |

**Nobody has tried a real Windows PC, a real ARM computer other than a Mac, or an NVIDIA card. Nobody has played the whole campaign on any version.** The person who played chapter one on the Mac, on an earlier build, saw a flickering light and jagged shadows in the opening room, overlapping text in the Audio menu and a stretched loading logo, and no other faults. All four are fixed in this version, but nobody has replayed it on the Mac yet. The tests run silently, so they do not judge how sound plays through speakers. Three fixes for rare timing faults between threads on ARM, the Mac included, come only from reading the code. Nobody has seen those faults happen.

## Retail files

Only [self-contained packages](#make-a-copy-to-play) and the map tools need retail files to build. The tests that play retail levels read a stripped copy of the game from `~/portal2`, or from `$PORTAL2_DIR`. Make that copy once from a machine where Steam has Portal 2 installed, then unpack it wherever you build or test:

```bash
python3 tools/assets.py pack                                      # writes portal2-assets-BUILD.tar.zst, about 7 GB
python3 tools/assets.py unpack portal2-assets-BUILD.tar.zst       # 12 GB, checked after unpacking
```

[tools/assets.md](../tools/assets.md) defines what counts as an asset and lists every file type in the archive. The script stops at any other type.

`pack` finds Steam on Mac, Linux and Windows, and in CrossOver bottles. The archive keeps the game's own folders and files unchanged. It leaves out every program and library, and anything Steam did not install, such as saves and settings. **It contains Valve's files, so do not share or commit it.**

With `$PORTAL2_FILES_URL` set, `unpack` without a file name downloads the archive from there. `verify` checks the unpacked files again. The script needs Python 3.12 and the `zstd` command.

Cloud builds use a private S3 address in `PORTAL2_FILES_URL`. For addresses under `PORTAL2_SITE_S3_ENDPOINT/PORTAL2_SITE_BUCKET/`, the downloader signs requests with `PORTAL2_SITE_READ_KEY_ID` and `PORTAL2_SITE_READ_SECRET`. This needs curl 7.75 or newer. Keys and addresses go through curl's standard input, not its command line. Other links still work without keys. Both archives live under `test-assets/`, separate from the website's `files/` and `releases/`. Keep the bucket private and exclude `test-assets/` from release clean-up and lifecycle expiration.

## Building on a Mac

You need Xcode or its command line tools, and [the shaders](#shaders), which the build downloads when `PORTAL2_FILES_URL` is set. One command does the rest:

```bash
python3 build_macos.py all app
```

The first build downloads the source of FFmpeg, FreeType, Fontconfig and SDL, checks it, and compiles the versions that [tools/libraries.py](../tools/libraries.py) names. Later builds compile a library again only when its version or options change. The build uses nothing from Homebrew, and its app runs on macOS 12 or later. Only `tools/assets.py` needs a Homebrew package, `zstd`.

This writes `dist/Portal 2-mac-needs-game-files.app`. Add `--self-contained ASSETS` for [the other kind](#make-a-copy-to-play). Later builds can name only the parts that changed, such as `python3 build_macos.py server client app`. Add `--opt -f` for an optimized build of everything.

## Building on Linux

One Debian 13 x86-64 machine builds every target except the Mac. `tools/linux/install-deps.sh` installs the packages as they were on the date it names, from [Debian's snapshot archive](https://snapshot.debian.org), and the first build of each target compiles FFmpeg and SDL as [on a Mac](#building-on-a-mac). SDL looks for X11, Wayland, PulseAudio, PipeWire, ALSA and the controller service while it runs, so the game starts without the ones a system lacks. It changes system packages, so run it as root in a container or a disposable machine. Then pick an architecture:

| Target | Command | Output |
|---|---|---|
| x86-64 | `python3 build_macos.py --platform linux --arch x86_64 all app` | `build_linux_x86_64/` |
| ARM64 | `python3 build_macos.py --platform linux --arch arm64 all app` | `build_linux/` |
| 32-bit ARM (ARMv7 with NEON) | `python3 build_macos.py --platform linux --arch armhf all app` | `build_linux_armhf/` |

`app` makes [the package without game files](#make-a-copy-to-play), and `app --self-contained ASSETS` the one with them. From a Mac, `tools/linux/build.sh --arch arm64 all app` runs the same build in Docker.

An Apple Silicon Mac covers the same targets with an ARM64 Debian 13 container. ARM64 runs natively, x86-64 needs Rosetta turned on in the virtual machine, 32-bit ARM runs under QEMU, and Windows builds with [Hangover](https://github.com/AndreRH/hangover), a Wine for ARM64.

`tools/build-targets.sh quick` builds x86-64 and 32-bit ARM, which is enough while working. `tools/build-targets.sh all` builds the three Linux targets and both Windows targets with their map tools, for the last check before a merge.

## Retail and polished

A build matches retail unless it is made with `--polished`, which defines `PORTAL2_POLISHED` in every source file. Everything that improves on retail goes behind that define. `build_macos.py` takes the option for Mac and Linux, `tools/windows/build.py` for Windows, and `browser/build.py` for the browser. Only the browser is tested with polished features so far, listed in [its guide](../browser/README.md#retail-and-polished).

In a polished build, everything that Valve sized in pixels, such as the console, dialogs and debug panels, keeps its size on a high-density screen. Panels, fonts and the cursor use units of `GetPixelsPerUnit()` pixels, and `vguimatsurface/matsystemsurface.cpp` converts them. The 3D view and textures of the screen stay in pixels, so code that places one by the other calls `VGui_UnitsToPixels` or `VGui_PixelsToUnits`. The density comes from `ILauncherMgr::GetPixelsPerPoint`, which is above 1 on a Mac and in a browser. Linux and Windows do not report one yet, so nothing changes there.

Object files do not notice the change, so add `-f` when you switch.

## Building for the browser

The game also runs in a web page, as WebAssembly that draws with WebGL 2. It needs Chrome 137, a browser built on it, Firefox 153 or Safari 27. Chrome is the tested one. On a Mac or Linux:

```bash
browser/setup.sh                      # Emscripten, pinned, into build_browser
python3 browser/build.py --polished   # leave out --polished for a build that matches retail
python3 browser/content.py retail     # the game files, from your own copy of Portal 2
python3 browser/serve.py build_browser/retail --port 8080
```

Then open `http://127.0.0.1:8080/`. **The page gives Valve's files to anyone who can open it, so never put it on a public address.** [Its guide](../browser/README.md) covers what differs from the other versions, the tests and co-op for two pages. [website/README.md](../website/README.md) describes a private website that needs a key.

## Building for Windows

Both targets build on the same Debian machine from Valve's own project files, which Valve's `vpc.exe` reads under Wine. Add `--app` to also make [the package without game files](#make-a-copy-to-play), and `--app --self-contained ASSETS` for the one with them.

Every build matches retail unless you add `--polished`. That defines `PORTAL2_POLISHED` in all of the game's source files, and everything that improves on retail goes behind that define. `build_macos.py` takes the same option for Mac and Linux. There, add `-f` when you switch, because its object files do not notice the change. The Windows builds do.

### 32-bit

```bash
tools/windows/setup-toolchain.sh   # once
python3 tools/windows/build.py     # writes build_windows/game/
```

The first script downloads Visual C++ 2010 and the Windows headers from Microsoft's Windows SDK 7.1 and updates the compiler to service pack 1, which built retail. It runs under Wine. The script also keeps a copy of the compiler from before the update, which built retail's protobuf, and fetches SDL and the source of zlib and libpng. The build compiles protobuf, zlib and libpng from source. Protobuf's and zlib's code in `client.dll` and `server.dll` is the same as with Valve's libraries. libpng's differs, because an older compiler built Valve's. The map tools use the same zlib to send files between machines. No library from a Windows install of the game is needed. Our replacements for the [missing parts](#what-replaces-the-missing-parts) compile with the same compiler. The game starts without a Steam client, because `steam_api.dll` is our stand-in and `matchmaking.dll` is built with Valve's `NO_STEAM` option. The client and server keep Valve's own settings.

These parts differ from a full build of Valve's source:

- `dxsupport.cfg` holds Valve's fixes for particular graphics cards. Without it the game skips them. The packages take care of it. To play in `build_windows/game` itself, copy it from `bin` in the [retail files](#retail-files) to `build_windows/game/bin`.
- `client.dll` links Valve's prebuilt Puzzle Maker, which has no source. It and Microsoft's Direct3D libraries are listed in [prebuilt files](#prebuilt-files).
- Windows event tracing calls do nothing, because Microsoft's `mc.exe` cannot read the event list under Wine.
- There are no debug symbols, because the linker rejects the symbol library that comes with the SDK.

### 64-bit

```bash
tools/windows/setup-toolchain-x64.sh          # once
python3 tools/windows/build.py --arch x64     # writes build_windows_x64/game/
```

This uses Clang and its linker with Microsoft's current C++ library and Windows SDK. They run on Linux without Wine and catch the same pointer mistakes as in the other builds. The first script downloads Microsoft's files with [xwin](https://github.com/Jake-Shadle/xwin), which accepts Microsoft's license, along with Direct 3D's helper library, SDL and zlib. No library from a Windows install of the game is needed.

No build has NVIDIA 3D Vision, because Valve had already commented out the calls to it in the leak. No build has TrackIR head tracking or compresses textures to DXT or ATI formats, because those libraries exist only prebuilt. A texture that Valve's code would compress stays uncompressed, such as `vbsp`'s default reflection.

## Compiler cache

A compiler cache keeps compiled files and reuses them when the same source, headers and options come up again, such as after switching branches or deleting a build. Every target uses [ccache](https://ccache.dev) when it is installed and builds as usual without it:

```bash
sudo apt-get install ccache        # the Linux targets and 64-bit Windows, on Debian
brew install ccache                # the Mac
tools/windows/setup-ccache.sh      # 32-bit Windows, after setup-toolchain.sh
```

**The checkout has to be at the same path each time.** The cache compares the paths of sources and headers too, so a second worktree does not reuse the files of the first. ccache's `base_dir` option would share them, but the results then differ from a normal build.

The first build with an empty cache is slower than one without, by a tenth on Linux and a quarter on 32-bit Windows. The files go in `~/.cache/ccache` on Linux and `~/Library/Caches/ccache` on a Mac, or in `$CCACHE_DIR`. For 32-bit Windows, ccache runs under Wine like the compiler and uses the `wine` folder there. `ccache -s` shows how often the cache helped, except for 32-bit Windows. `CCACHE_DISABLE=1` turns it off for one build.

## Shaders

Shaders are the small programs that the graphics card runs. The build compiles them from Valve's sources in `materialsystem/stdshaders` when those change, and every target uses the same files. To build only the shaders:

```bash
python3 tools/shaders/build.py                                    # writes build_shaders/platform/
python3 tools/shaders/build.py --compare "/path/to/Portal 2"      # compares them with a Steam install
```

**A new checkout downloads the finished shaders** if `PORTAL2_FILES_URL` is set. They sit beside the [retail files](#retail-files) there, but in a file of their own, because this script made them from source. The script checks the download against the checksum it holds, and keeps a shader only if it matches its source here.

Without that, or after a change to a source, the script compiles what is missing. All of them are about 590,000 variants, which take well over an hour on 6 processor cores. Valve's shader compilers are Windows programs, so this runs under Wine on the Linux machine. One of them, `d3dx9_33.dll`, is missing from the leak and comes from Microsoft's DirectX download. **A Mac cannot compile the shaders,** so without the download, copy `build_shaders/platform` from the Linux machine.

To publish a new finished set after changing a source, pack it, upload it to the same folder under a new name, and put that name and the checksum at the top of `tools/shaders/build.py`:

```bash
tar -czf portal2-shaders-NAME.tar.gz -C build_shaders platform
sha256sum portal2-shaders-NAME.tar.gz
```

## Physics

`ivp/` and `vphysics/` hold the physics source. The leak lacks both. They started as [a community reconstruction](#what-replaces-the-missing-parts) and are being rewritten until Visual C++ 2010 SP1 compiles them to the same bytes as retail Portal 2's `vphysics.dll`. [Most of the code matches already](#matching-retail). `tools/tests/physics/run.py` plays fixed scenes in any build, including the retail library under Wine, and compares two results. [Record the retail side](../tools/tests/README.md#physics-against-retail) first.

VPhysics-Jolt is an optional fallback with fixes in `patches/vphysics-jolt.patch`. Both write `bin/vphysics.dylib`, so building one replaces the other:

```bash
git clone --recursive https://github.com/misyltoad/VPhysics-Jolt.git thirdparty/vphysics-jolt
git -C thirdparty/vphysics-jolt checkout 4c9016b
git -C thirdparty/vphysics-jolt submodule update --init --recursive

python3 build_macos.py vphysics_jolt app   # Jolt
python3 build_macos.py all app             # IVP again
```

### Matching retail

A function whose bytes match retail is proven correct once what it refers to is retail's too. `match.py` does not count a function when a call or a table of virtual functions shows that retail has a different one there, and `report` lists those. A function that does not match yet may still behave the same, or may hide a difference. The other platforms build the same source, so keep changes made for them small and leave the 32-bit Windows code as it was.

`compile.py` runs where the [Windows build](#building-for-windows) runs. `match.py` needs a copy of retail's `bin/vphysics.dll`, and its `near` and `diff` commands and the gate need `pip install capstone`. All of it fits in one CPU and 2 GB of memory.

```bash
python3 tools/matching/compile.py                              # or name the files you changed
python3 tools/matching/match.py vphysics.dll report
python3 tools/matching/match.py vphysics.dll near              # the closest functions first
python3 tools/matching/match.py vphysics.dll diff SetVelocity  # both versions side by side
```

`movement.py` compares the code that moves the player in the same way. It follows every call from the movement files into the rest of `server.dll`, `client.dll` or `engine.dll`, so copy those three from retail. Build all of 32-bit Windows first.

```bash
python3 tools/matching/movement.py server.dll report
```

Where the leak has Valve's source, that source decides, even when a newer retail build differs. So these functions differ from retail build 25240193 on purpose:

- In `server.dll`, `PlayerRunCommand`. The newer one cleans the view angles and held entities of each command.
- In `engine.dll`, the functions that use a map's collision arrays, including those that trace the player's path. The newer ones stop with "Cannot load corrupted map." when an index is outside the array.
- In `client.dll`, most of `gamemovement.cpp` and the other files that use the player. The newer `C_BasePlayer` keeps a Steam ID, which moves later members by 8 bytes, and its `GetSteamID` is not virtual. The newer client also zooms in `PreThink`.

With those four differences taken away, the functions that move the player and trace his path match. The ones left over load maps, decide what is visible, print messages, choose models, register classes or are never called. `TraceRay` is listed too, though it differs only in addresses. In `client.dll` most of what is left is in `in_main.cpp`, because retail keeps 8 more bytes of input state for each player. The report also cannot place its many identical key handlers.

Retail build 25240193 differs from the leak in these places too, and ours follows the leak:

- Its controller look-spin code differs, and it has a `+resetcamera` command.
- It has the settings `sc_coop` and `sc_mouse_coop`, for a Steam Controller in split-screen co-op.
- Its map loaders check textures, physics and displacements for bad data in a few more places.

`gate.py` decides whether a branch with new matches may be merged. Run it from a checkout you trust that does not contain the branch:

```bash
python3 tools/matching/gate.py vphysics.dll --base physics-match BRANCH...
```

It accepts a branch only if all of this holds:

- It changes existing sources in `ivp/` and `vphysics/` and nothing else, in any commit.
- It adds no assembly, pragmas, preprocessor lines, compiler or platform names, tests on `sizeof`, or uses of `long`, which has another size on 64-bit Mac and Linux. Every changed line is compiled for all targets.
- It gains at least one function and loses none. Every function whose code changed is now exact, and so are the functions and data it refers to, as far as other matches show.
- Every new function is used by code that was there before.
- Something shows that a function which gained a match is the one at that address. Bytes alone are not enough. `pairs.txt` lists the few that a person had to identify by hand, and it never overrides what matching code shows.
- Undoing any single change would break an exact function. Both halves of a move count as one change.
- It changes no function named in `different.txt`, the ones that differ from retail on purpose. `--differs SYMBOL` lets a branch you have read do so.
- Clang reports no new error or unsafe warning for 64-bit Linux, ARM64 or 32-bit ARM.

Lines marked `review` are what the gate could not settle. A person has to check those. Accepted branches are stacked on `refs/gate/accepted`, so several can be reviewed as one diff.

An exact match proves only the 32-bit Windows build. When you review the diff, look for what the gate does not catch:

- Undefined behavior that Clang can compile differently, such as wrong evaluation order, unaligned reads, or a value used before it is set.
- `int` or `float` standing in for a pointer or a double without a cast, or a struct read through a fixed offset. Both work only where pointers have 4 bytes.
- A call to a function with the same bytes as the right one, where no other match shows which one retail calls.
- A changed function that retail does not contain. The gate only notes it.
- An edit whose removal does not compile, alone or with one other edit. The gate then takes the edit as needed.

After that, play the scenes in [Physics against retail](../tools/tests/README.md#physics-against-retail). They must print the same as retail.

`reorder.py` finds functions that become exact when they move elsewhere in their file. `try.py` compiles one attempt, shows what still differs and logs it.

## Map tools

VBSP, VVIS and VRAD build from source and are not part of `all`:

```bash
python3 build_macos.py map_tools
bash setup-map-tools.sh   # copies the data the tools need from the retail files into build_macos/tools
```

Give `vbsp` the map name with `.vmf` when any folder in the map's full path has a dot in its name, such as `.work`. Without it, `vbsp` cannot open the map. This is Valve's own behavior.

## Running

[Make a copy to play](#make-a-copy-to-play) has the packages. To run a development build on a Mac without one:

```bash
./start-test.sh                       # pick a level from a list
./start-test.sh sp_a2_bridge_intro    # start a map
./start-fullres.sh sp_a1_intro5       # 2560x1600 fullscreen with no frame limit
```

The first start of a new build with `start-test.sh` links the [retail files](#retail-files) from `~/portal2`, or from `$PORTAL2_DIR`.

On a Mac the game must run with `-glmdisablemtgl`, because Apple's multithreaded OpenGL corrupts memory at random. The app and both scripts already pass it.

## Prebuilt files

A build may link, run or ship only the prebuilt files that [prebuilt-allowed.txt](../prebuilt-allowed.txt) lists, each with its reason. Anything else fails the build.

- The build scripts check what each linker reports it opened, so a library named by a `#pragma` or by another library counts too.
- The Windows build copies no other binary into its work tree.
- A binary that no target builds may not be in the folder that the game loads from.
- The Windows build stops if what the setup script unpacked from its downloads has changed. [toolchain-x86.sha256](../tools/windows/toolchain-x86.sha256) and [toolchain-x64.sha256](../tools/windows/toolchain-x64.sha256) hold the digests. The shader build checks `d3dx9_33.dll` the same way.

## Checking what was built

`build_macos.py` records each target's sources, hashes and libraries in `build_macos/build-manifest.json`, and the app carries a copy in `Contents/Resources/`. Start with `package.binaries` to find the target behind a file. `UNVERIFIED` means the file matches no recorded build. `package.stale` means a target changed after packaging, so run `app` again.

## Tests

`tools/test-targets.sh quick` plays the Linux build on small home-made maps and checks physics, puzzle parts, saves, sound, video settings and input. It needs no Portal 2 files. [tools/tests/README.md](../tools/tests/README.md) explains it, along with the older harness that plays the retail game on a Mac. These checks do not start the game:

| Command | What it checks |
|---|---|
| `python3 tools/gaps.py` | Everything that is left out, stood in for or skipped is in `known-gaps.txt` |
| `python3 tools/tests/test_package.py` | Packages: a missing game file stops the build, and each kind uses only its own source of game files |
| `bash tools/tests/localize/run.sh` | Text formatting and Unicode |
| `bash tools/tests/responserules/run.sh "/path/to/Portal 2/portal2"` | Response rules against the retail scripts |
| `python3 tools/tests/media/run_media_tests.py --retail-dir "/path/to/Portal 2"` | Video frames, video sound and MP3 decoding |
| `python3 tools/tests/physics/run.py --compare retail.txt ours.txt` | How far each object drifts between two physics traces |

These need a running test game started with `-netconport` and `-netconpassword`. Never point them at a game someone is playing.

| Command | What it checks |
|---|---|
| `python3 tools/tests/netconsole.py --port PORT --password PASSWORD` | Network console login and split commands |
| `python3 tools/tests/save_roundtrip.py --port PORT --password PASSWORD` | Saving and loading. Needs `developer 1` and cheats. |
| `python3 tools/tests/coop_console.py --host-port PORT --client-port PORT --password PASSWORD` | Two players and both robots. Leave out `--client-port` for split-screen. |

Two co-op games on one Mac need different server, client and console ports, and `+net_usesocketsforloopback 1` on both. Run the second `portal2_osx` from its own game folder with its own `HOME` and `-game ./portal2`. A full path there breaks shader and font loading.
