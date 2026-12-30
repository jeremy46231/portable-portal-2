# Browser version

The engine and game as WebAssembly, drawn with WebGL 2. It opens at the main menu and plays the levels, with portals, movies, sound, saved games, controllers, keys and mouse. Controllers do not rumble.

## Running it

```
browser/setup.sh                               # Emscripten, pinned, into build_browser. add --chrome for the tests
python3 browser/build.py                       # compile everything and link. add --polished for that version
python3 browser/content.py retail              # the game files from ~/portal2 or $PORTAL2_DIR
python3 browser/content.py home                # only for tests: the home-made map. needs a build with map_tools, see --build-dir
python3 browser/serve.py build_browser/retail --port 8080
```

Then open `http://127.0.0.1:8080/`. It needs Chrome 137, Firefox 153 or Safari 27, because it pauses WebAssembly between frames (JSPI). The page says so in a browser that lacks it. Firefox has no `WEBGL_clip_cull_distance`, so there the pixel shaders clip portals. Chrome is tested. Safari's engine has had a look at both maps, and Firefox 162 has run the home-made map, which looks as it does in Chrome. It has no portals to draw. It opens the main menu. `?map=sp_a2_laser_stairs` starts at that level, and `?args=` replaces all launch options.

The game loads as soon as the page opens. Browsers want one click or key before a page plays sound and takes the mouse. Menus and the Puzzle Maker show a cursor, and the page never draws over the game.

While the game plays without the mouse, the pointer stays visible and moving it does not turn the view. The next click or key takes the mouse, and that click fires nothing. The page also tries by itself when a menu closes or a level has loaded. The browser refuses that only after its user freed the mouse with Esc, until a click or a key other than Esc. Esc opens the pause menu: the browser keeps that key press, so the page opens the menu when it loses the mouse.

A retail build starts every visit with Valve's startup movie, also one with `?map=`. Esc, Space or Enter skips it. A polished build does not play it.

Ctrl or Cmd with C, X, V, A and Z work in the console and in text boxes, with the system's clipboard. The Paste entry of the game's own right-click menu gives only what was last copied in the game or pasted with keys, because a browser would ask for permission.

In full screen, Esc goes to the game. Holding it leaves full screen.

The page has no interface of its own. Until the game's first picture it shows Valve's startup picture, with the dots of the game's loading screen for how much of the program has arrived. `listing.py` takes them from the game's packs, and the page loads them before anything else. After quitting the page stays black, and the next click or key starts the game again. Only when the game cannot run does it say why.

Whatever the game writes stays in the browser's storage for the page's address: settings, key bindings, unlocked chapters, saved games, puzzles, screenshots, demos and built maps. Only the console log and caches start anew. Settings are written about a second after they change, because a page can close without a word to the game. Clearing the site's data deletes everything.

The backquote key opens the game's own console when Developer Console is on in the keyboard and mouse options, as in retail. In the home-made map, G gives the portal gun and V turns noclip on. Cheats are on there and off in the retail game, as in retail.

## Retail and polished

`browser/build.py` makes a retail build, and `browser/build.py --polished` a [polished](../docs/build.md#retail-and-polished) one. Delete `build_browser/obj` after switching, because object files do not notice.

Both start at the page's size in screen pixels. The picture is never less than 256 pixels high, because the game stops when it saves with a smaller one.

| | Retail | Polished |
| --- | --- | --- |
| The window changes size | The game keeps the resolution from its video settings. The picture stays in the middle of a black page at its real size, or smaller if it does not fit | The game draws at the window's size while it changes. Until then, the last picture keeps its own size and place, and the rest of the page is black |
| Video settings | Valve's | A render scale takes the place of the shape and the resolution, and the display mode is the page's own full screen. Splitscreen Direction, Anti-Aliasing, Wait For Vertical Sync and Multicore Rendering are hidden, because they do nothing useful here yet |
| Console | Off at first, as in Valve's options | On at first |
| Sizes in pixels, such as the console's text | Screen pixels, which are small on a Retina display | Points, the page's own unit, at any render scale. `pixelsPerPoint()` in `index.html` tells the game how many pixels a point has |
| Startup movie | Plays | Skipped, as with `-novid` |
| A controller plugged in during a level | Its right stick does nothing until the `joyadvancedupdate` command, because Valve's code sets up the sticks once | Both sticks work at once |
| Main menu | Valve's | Without Robot Enrichment. Its shop and items for the robots in co-op come from Steam, which is off in every build |
| Puzzle Maker | Valve's. Three of the four entries in its first menu need Steam, a loading sign there never ends, and Help does nothing | The first menu has only Create Test Chambers and Import Test Chamber. The list of puzzles has Export. See [Puzzle files](#puzzle-files). Help opens Valve's pages in a new tab |
| Online co-op | Valve's message that it needs Steam | A room on the website, when the page comes from one that has rooms. See [Two players](#two-players) |
| Files | `index.html`, `platform/gl.cpp` | also `follow()` in `index.html`, `Page_Resize` in `platform/main.cpp`, `platform/video.cpp`, `platform/net.cpp`, `platform/net.js`, `platform/puzzles.cpp`, `platform/puzzles.js`, `client/vvideo.cpp`, `client/coop.cpp`, `client/puzzles.cpp`, and the largest window size in `materialsystem/cmaterialsystem.cpp` |

Resizing is quick because of code that every polished build with OpenGL shares: `ResizeBackBuffer` recreates only the render targets that follow the window, and `OnScreenSizeChanged` in `vguimatsurface/matsystemsurface.cpp` keeps every font whose size stays the same. The menu's tiles do not flip at a new size, because of `m_nResizedFrame` in `transitionpanel.cpp`. Advanced Video describes the selected row, where retail always describes Anti-Aliasing. A new size also frees the old font textures (`CFontTextureCache::Clear`), which retail never does, and logs no messages about a missing file or a second registration. Outside Windows, retail sets up controllers again every five seconds, and polished only when SDL reports a new one.

## Puzzle files

In a polished build, puzzles move between the browser and desktop Portal 2 as the Puzzle Maker's own `.p2c` files.

- **Export** in the list of puzzles downloads the selected puzzle, byte for byte. Desktop Portal 2 lists it once it is in `portal2/puzzles/<Steam ID>` in the game's folder.
- **Import Test Chamber** in the Puzzle Maker's first menu opens such a file and shows it in the list. The picture is missing until the puzzle is saved here, because it is a file of its own.

An import never replaces a puzzle. The editor names each file after the creation time inside it, so when that name is taken, the import moves the time on by a second until it finds a free one. Such a copy also loses its link to the Workshop. A file that is damaged or not a puzzle changes nothing, and the game says so.

## Two players

In a polished build on the [website](../website/README.md), Play Cooperative Game in the menu opens a room and copies a link for a friend. As plain static files, the game has no relay and shows Valve's message that this needs Steam.

Two tabs of one browser can also play co-op together without a relay. Open `?room=NAME&map=mp_coop_doors` in one and `?room=NAME` in the other. The first tab hosts: its game runs the server, as in Valve's design. The level starts when the guest's game is ready, because the game gives up on a partner who starts to connect more than 10 seconds late. Once the partner connects, a polished build waits up to 15 minutes for the level to load, instead of Valve's 100 seconds, because a first visit downloads the level meanwhile. A page without a relay or a room keeps the network off (`-noip`), and so does a retail build.

A browser has no UDP sockets, and the engine exits when it cannot open one. `platform/net.cpp` answers the socket calls, and `platform/net.js` carries the packets through a `BroadcastChannel`, which reaches only pages of the same browser. On the website, they go through its relay instead. At 60 frames a second, the host sends 20 packets a second and the guest 30, about 2.5 KB/s each, and at most 1200 bytes in one.

A hidden tab gets no animation frames, so in a room the game goes on without them. Valve's engine then waits 50 ms in each frame, as it does in any window without focus, and the host runs at up to 20 frames a second.

When the guest's page loads again, the host starts the current level again with both players, if the page is back within the game's own limit of 65 seconds (`sv_timeout`). When it closes, the host waits until the connection times out, and then the game ends for both, as in retail.

Both players need the same build, and on the website the friend must have opened the site before. Still missing: online play for challenge mode and community maps, a direct connection between the players, and voice chat. A new room starts in the calibration course when the host has finished no co-op level, and in the hub otherwise. Unlike a Steam lobby, it does not know how far the guest is. It is tested only on one computer, with 50 ms added to each message.

## Game files

The page treats the server as a disk. When the game reads a part of a file, the page fetches the pieces that hold it. Pieces used last stay in memory, up to 256 MB, and the browser stores every piece for the next visit.

`listing.py CONTENT` compresses every file into `CONTENT/pieces`, and that folder is all that a server gives out as `content`. Each 512 KB of a file is a gzip member of its own, so the page can fetch any piece with a range request and unpack it, and a host must not compress or unpack anything itself. `CONTENT/pieces/files.txt` lists every file with a version made from its compressed content, its size, the size of each piece and its path. The page always asks for the newest list, fetches a file again when its version changed, and deletes stored pieces of old versions. `content.py` and `serve.py` run `listing.py` when they start, and it prepares only files that changed. The first time takes a few minutes for the retail game, and the pieces take 6 GB. Run it again after changing a file for another host.

`CONTENT/ahead/MAP.txt` lists the pieces that a level reads, in order. The page downloads them before the game asks, and a level without a list still works. `ahead/menu.txt` is the list for the main menu, and `ahead/newchamber.txt` for the Puzzle Maker's editor, whose library and files load only when someone opens it. `listing.py` also joins all listed pieces in `pieces/ahead.pieces`, once each, so that the page gets a level in about 50 requests instead of 1,000. `content/ahead/order.txt` is its table of contents. `tools/tests/browser/ahead.mjs CONTENT MAP...` records the lists. Run it again after `content.py`, which starts with an empty folder.

The same tool adds the shaders that each level draws with to `CONTENT/portal2/glshaders.cfg`. That is Valve's own list of shader pairs to prepare at startup, and the one that shipped, `glbaseshaders.cfg`, has few of the pairs that this version uses.

Any static host works if it answers range requests. Put `index.html`, `isolate.js`, `build_browser/web` as `web` and `CONTENT/pieces` as `content` in one folder. A host can also answer a request for a piece with a redirect. The page then asks the new address for the rest of that file, until the address stops working. The address must be `https`, or this computer. If the host does not send the two headers that shared memory needs, `isolate.js` adds them with a service worker, and the first visit loads the page twice.

`portal2/puzzles` is the browser's private storage for the page's address. `SAVE` is a link into it. Any other file that the game writes goes to `puzzles/written`, and a link takes its place. `KeepWrittenFiles` in `platform/mount.cpp` makes those links again at the next start.

`serve.py` answers only this computer. Never put a server or a copy of `build_browser/retail` on a public address.

## What stands in for what

Everything for the web is in `browser/`, apart from short `__wasm__` branches in Valve's files. `git grep __wasm__` lists them.

| File | Stands in for |
| --- | --- |
| `localize.py`, `platform/modules.cpp` | Loadable libraries. Each module becomes one object with its own names hidden, and all of them link into one program |
| `platform/gl.cpp` | The table of OpenGL functions that `togl` looks up, and showing a frame |
| `platform/glsl.cpp` | Rewrites the GLSL from `togl`'s shader translator for WebGL 2 |
| `platform/draw.cpp` | Programs, buffers, fixed state and draws |
| `platform/textures.cpp`, `platform/framebuffers.cpp` | Texture formats, sRGB switches and render targets |
| `platform/queries.cpp` | Occlusion queries, with a pixel count for automatic exposure |
| `platform/stats.cpp` | Prints a `STATS` line every 5 seconds: speed, programs, textures and memory. A `SLOW` line for each frame over 50 ms says what it waited for |
| `platform/paths.cpp` | File names of any case, writes to files that came from the server, and `/proc/meminfo` |
| `platform/mount.cpp`, `platform/files.js` | The disk. See [Game files](#game-files) |
| `platform/sound.cpp`, `platform/speaker.js` | SDL's sound device. A thread asks the engine for sound and adds that of the movies, and an audio worklet plays it. When a frame takes longer than the engine mixes ahead, the sound stops until the next one |
| `platform/clipboard.cpp`, `platform/clipboard.js` | SDL's clipboard, for the game's text boxes. The link to a co-op room uses the same function |
| `platform/puzzles.cpp`, `platform/puzzles.js` | The file picker and the download for [puzzle files](#puzzle-files) |
| `platform/net.cpp`, `platform/net.js` | UDP sockets. See [Two players](#two-players) |
| `platform/main.cpp` | Startup, and console commands from the page |
| `platform/fontconfig.cpp` | Font lookup. Every system font is `font.ttf` |
| `platform/missing.cpp` | `futimes`, and `exit`, which loads the page again, or aborts to show the stack after an error |

## What WebGL lacks

- **Alpha test and clip planes** are part of the shader text, so a program is made again for each alpha test function.
- **sRGB switches.** The shader converts a texture that is read the other way. A render target that blends in both encodings keeps two textures and copies between them.
- **Raw copies between encodings, base vertex, buffer mapping and blue-first colors** are done by hand.
- **Pixel counts.** The one draw that needs a count is repeated in a small picture and averaged there. One yes-or-no query for each bit brings the number back. Reading pixels instead stopped the game for up to 200 ms, because Chrome 159 waits for its graphics process.
- **Shaders** take the browser about 50 ms each the first time. The listed ones are ready before the level starts. For any other, a part of the world appears a moment late, and only draws without a depth test wait.
- **Texture borders** read as the edge of the texture.
- Chrome on a Mac waits for the graphics card when an index buffer changes after a draw used it. Changing indices stay in memory, and each draw uploads its own. This took the frame rate from 20 to over 100.

## Tests

`tools/tests/browser` drives the pinned Chrome without a window, with a profile of its own and no sound.

```
node tools/tests/browser/all.mjs --old OLD  # the ten tests that also run on Linux without a graphics card, with a summary
node tools/tests/browser/walk.mjs        # the home-made map with real key and mouse events, a menu and a reload
node tools/tests/browser/saves.mjs       # saves, closes the browser, and loads in a new one
node tools/tests/browser/kept.mjs        # the same for settings, keys, a demo and screenshots
node tools/tests/browser/update.mjs OLD  # changes settings in the older checkout OLD, and expects them in this build
node tools/tests/browser/quit.mjs        # quits, and starts again with a key
node tools/tests/browser/clipboard.mjs   # copies, cuts and pastes in the console with ctrl and cmd
node tools/tests/browser/puzzles.mjs CONTENT  # imports and exports puzzle files in a polished build
node tools/tests/browser/early.mjs       # clicks while a slow page is still loading
node tools/tests/browser/video.mjs       # render scale and full screen in the polished video settings
node tools/tests/browser/controller.mjs  # walks, looks and jumps in sp_a2_laser_stairs with a simulated controller
node tools/tests/browser/coop.mjs        # two tabs play mp_coop_doors and draw each other's robot and portals
node tools/tests/browser/sound.mjs       # records the page's sound and measures three tones
node tools/tests/browser/movie.mjs       # plays a movie full-screen, and measures its sound against its picture
node tools/tests/browser/resize.mjs      # resizes the page and changes the resolution, in a retail or a polished build
node tools/tests/browser/downloads.mjs   # what a first visit, a level change and a second visit download
node tools/tests/browser/smooth.mjs      # a minute of sp_a2_laser_stairs, and every frame over 50 ms with its cause
node tools/tests/browser/measure.mjs     # sp_a2_laser_stairs: loading, memory, speed, and a walk through a portal
```

## Still to do

- Find out why the material `___fillrate_0` asks for the shader `FillRate`, which is missing. Nothing visible is wrong so far.
- Two savings are planned: freeing the pieces of files in memory after a level has loaded, and not drawing in a hidden tab, except in co-op.

## Shortcuts that a finished version would undo

- `coroutine.cpp` and `pathmatch.cpp` are left out, and `syscall()` aborts.
- Compiler warnings about 64-bit to 32-bit conversions are off.
- A script with a syntax error crashes the program.
- Drawing runs on the game's own thread (`mat_queue_mode 0`).
