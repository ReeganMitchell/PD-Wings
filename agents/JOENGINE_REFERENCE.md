# Jo Engine Reference for This Project

This document records project-specific facts verified against the Jo Engine
2026.3 checkout. Confirm API details against the local engine headers and
samples when implementing; do not assume every API from another Jo Engine
version is identical.

## Project starting point

- The project is `Projects/PD_wings` inside the Jo Engine checkout.
- The engine source and compiler folders are referenced by the project
  `makefile` as `../../jo_engine` and `../../Compiler`.
- `main.c` initializes Jo Engine and starts the game. The `src/` directory
  contains `game.c` for loop/setup coordination, `input.c` for input,
  `player.c` for player behavior, and `level.c` for level loading/drawing.
  Shared runtime state is declared in `src/game_state.h`.
- The project `makefile` has `JO_COMPILE_WITH_TGA_MODULE = 1`,
  `JO_COMPILE_WITH_AUDIO_MODULE = 1`, `JO_COMPILE_WITH_FS_MODULE = 1`,
  `JO_COMPILE_WITH_PROFILER_MODULE = 1`,
  `JO_COMPILE_WITH_SPRITE_HASHTABLE = 1`, sets
  `JO_GLOBAL_MEMORY_SIZE_FOR_MALLOC = 360448` (352 KiB) to fit the program
  and engine work area below the Saturn stack, and
  `JO_COMPILE_WITH_3D_MODULE = 1`.
- Press Y to toggle the performance overlay. It shows Jo Engine profiler
  timings plus FPS, late frames, dynamic memory usage, and fragmentation.
  `src/profiler.c` owns the overlay, and `game.c` times the game update and
  draw phases with user profiler slots.
- The project uses one build configuration and explicitly sets
  `JO_SCREEN_HEIGHT = 240`, a supported height on both PAL and NTSC systems.
  Jo Engine's `jo_core_get_refresh_rate()` detects the console's refresh rate
  at runtime (50 Hz PAL or 60 Hz NTSC), independently of the boot area code.
- The project boot header retains the engine default area code `JTUE`, which
  supports Europe as well as Japan, Taiwan, and the USA. The shared build
  supports overriding this with `JO_GAME_AREA_CODE`.
- Rendering runs once per VBlank, while gameplay simulation advances at a
  fixed 60 updates per second in both PAL and NTSC. PAL frames run an average
  of 1.2 simulation updates each; NTSC frames run one. Input edges are retained
  until the next simulation update, and player animation advances with the
  simulation rather than the render callback. To bound catch-up after a stall,
  at most four simulation updates run per rendered frame; additional backlog is
  discarded.
- `.vscode/c_cpp_properties.json` has one IntelliSense configuration matching
  the shared 240-line build profile.
- Streaming CD music files are regular files in each level's CD folder. The
  convention is `LVL/<ZONE>/<LEVEL_PREFIX>.WAV`, for example
  `LVL/TEST/TEST.WAV`; files are IMA-ADPCM and streamed with
  `jo_audio_play_music()`.
- `JO_CD_SECTOR_SIZE = 2352` builds a combined `game.bin` disc image for the
  disc layout, with streaming music stored as a regular CD file rather than a
  separate CD audio track.
- The project `makefile` explicitly lists the application modules in `SRCS`
  and adds `src/` to the include path; add each new C implementation file
  there.
- VS Code C/C++ IntelliSense paths and Jo Engine feature defines are configured
  in `.vscode/c_cpp_properties.json`; keep it aligned with the project makefile.

## Current level assets and controls

- The game defaults to `LEVEL_TEST`, loading `TESTG.MAP` and `TESTC.MAP` from
  `cd/LVL/TEST/`; Z1A1 assets are under `cd/LVL/ZONE1/`. Each playable level
  reads start, checkpoint, and enemy placements from its `.OBJMAP`. Placement
  Y coordinates mark the bottom of the entity's collision bounds (the feet),
  not the sprite's top edge. The player remains anchored near screen
  coordinates (100, 250), and map offsets are initialized from the selected
  level's world-space start point. The graphics map is drawn, while the
  collision map is only queried.
  The sky uses the VDP2 back-screen color. Map tiles draw at depth 300 and the
  player at depth 250; 3D scenery should use a depth greater than 300 to stay
  behind the map. MODMAP positions anchor the model's origin in screen-space;
  the model origin is placed at `LEVEL_MAP_DEPTH + 1` in view space, accounting
  for `LEVEL_MODEL_CAMERA_DISTANCE`. The renderer applies a 0.5 scale on the
  model-local Z axis after translating its origin, reducing off-center
  perspective convergence without changing its anchor or X/Y size. For Blender
  OBJ assets, put the front-bottom edge on the X axis (`Y = 0`, `Z = 0`) and
  place the origin at the intended MODMAP anchor, commonly the center of that
  edge.
- `jo_fs_cd()` and the file-loading `sub_dir` arguments accept one directory
  component, not a slash-separated path. Navigate one directory at a time
  (`LVL`, then the selected zone), pass the leaf directory (`TEX` or `MAP`) to
  the loader, then return with `JO_PARENT_DIR`. Character sheets are loaded by
  navigating into each directory under `CHAR` and passing `JO_CURRENT_DIR`.
- REI is the first playable character and SAM is the second. Shared movement
  and animation orchestration are in `src/player.c`; their character and
  animation-sheet definitions are in `src/player_rei.c` and
  `src/player_sam.c`. Both use separate 48 x 48 jump and wall-cling sheets.
  REI additionally has roll and two shooting sheets; SAM has slide, a
  sword-stab sheet cropped to centered 48 x 48 frames, and an air-spin sheet.
  The selected character's decoded 16-bit animation frames occupy a fixed
  333 KiB main-RAM cache sized for REI's 74 frames; one 48 x 48 VDP1 sprite is
  replaced only when the animation frame changes. X reloads the cache for the next character and
  pauses CD audio during file access. The frame data can be shared by multiple
  instances of the same character type in main RAM. VDP1 textures, however,
  must remain resident while the frame's draw commands use them: instances
  showing the same frame can share one texture slot, while instances showing
  different frames at the same time need a resident slot for each distinct
  frame. The current player implementation has only one replaceable sprite
  slot and is intended for a single on-screen player; supporting multiple
  independently animated enemies requires managing multiple simultaneously
  resident frame slots. Budget those slots against VDP1 memory and the shared
  frame cache against main RAM. Physics tuning and accumulated subpixel
  movement use Jo's Q16.16 `jo_fixed` representation.
- Player ground collision uses `jo_map_per_pixel_vertical_collision()` at the
  visible feet and Jo's Sonic-style gravity/jump helpers. Ground and slope
  response comes from collision-mask pixels rather than map attributes.
  Grounded movement probes the center-foot position at a short
  movement-direction lookahead and scans up to eight pixels upward to step
  onto rising slopes across tile seams; it similarly projects down up to eight
  pixels to keep grounded movement attached to descending slopes.
  Horizontal movement checks the leading body edge against collision-mask
  pixels one map pixel at a time. Wall probes omit the bottom 16 pixels of the
  body so slope contact is handled by ground projection rather than a wall hit.
- Horizontal camera movement retains fractional speed between frames and
  applies whole-pixel scroll steps, avoiding forced one-pixel movement at
  subpixel speeds.
- D-pad moves, C jumps, B starts the character's attack animation, X switches
  between REI and SAM, and Y toggles performance diagnostics. START alone
  resets the level; START+L and START+R request the previous and next registered
  levels. The HUD reports whether the first pad is available, whether Up is
  pressed, and the raw active-low button mask Jo Engine currently reads.
- The game streams the current level's `<LEVEL_PREFIX>.WAV` on repeat after
  loading CD files. Missing files stop the previous stream. Jo Engine continues
  the stream while level assets are loaded from the drive.

## Core loop and callbacks

- Include Jo Engine through `#include <jo/jo.h>`.
- Call `jo_core_init()` first in `jo_main()`.
- Register normal game-loop callbacks with `jo_core_add_callback()` before
  `jo_core_run()`. The engine header describes these as callbacks in the main
  CPU game loop.
- `jo_core_run()` is the last call in `jo_main()`.
- `jo_core_add_callback()` returns an event ID and
  `jo_core_remove_callback()` can remove it. A persistent dispatcher callback
  is a suitable starting pattern for a state-driven game; ordinary state
  changes need not imply callback registration changes.
- Draw and update callback ordering/timing should be verified in a prototype
  rather than inferred from API names.

Primary source: `jo_engine/jo/core.h`.

## JoMapEditor and sprite maps

- JoMapEditor creates Jo Engine `.MAP` files. Its README describes the map as
  sprite placements with Z-index; it supports tile alignment and multi-select.
- The map file references image filenames and their coordinates; the map API
  also supports an optional user attribute for a tile. The engine sample
  demonstrates loading a texture image pack before loading the map.
- Load a `.MAP` with
  `jo_map_load_from_file(layer, depth, sub_dir, filename)`. It returns `bool`;
  the header recommends `jo_get_last_error()` for load failures.
- Draw a 2D map with `jo_map_draw(layer, screen_x, screen_y)`.
- `jo_map_per_pixel_vertical_collision()` checks vertical distance to map
  surfaces. `jo_map_hitbox_detection_custom_boundaries()` checks a rectangular
  hitbox and returns the colliding tile attribute or `JO_MAP_NO_COLLISION`.
- The collision helper coordinates are screen-relative. Keep conversion
  between player/world coordinates and map/camera offsets consistent.
- These are sprite-map collision tools, not a general-purpose physics engine.
  Collision behavior depends on the map art/attributes and should be tested
  with the actual level assets.

Primary sources: `jo_engine/jo/map.h`, `Samples/demo - map/main.c`,
`Samples/demo - sonic/main.c`, and `JoMapEditor/README.txt`.

## 3D support

- The project enables `JO_COMPILE_WITH_3D_MODULE` and the matching
  `JO_COMPILE_WITH_3D_SUPPORT` IntelliSense define.
- The 3D module exposes camera and 3D drawing APIs. The `demo - 3D map` sample
  shows initializing a camera, setting its viewpoint, and drawing under a
  matrix push/pop.
- `jo_3d_load_model()` reads a `.JOM` model from the current CD directory.
  Models may embed textures; this test model contains its texture data.
- Test actual layer composition when combining 3D geometry with the 2D map,
  sprites, and foreground effects. A particular draw order or transparency
  outcome should not be assumed without a prototype.

Primary sources: `jo_engine/jo/3d.h`,
`Samples/demo - 3D map/main.c`, and `Samples/demo - 3D/main.c`.

## Audio and CD music

- The project enables `JO_COMPILE_WITH_AUDIO_MODULE` to use Jo Engine audio
  APIs.
- CD-track playback APIs are declared under
  `JO_COMPILE_WITH_FS_SUPPORT`. Explicitly enable
  `JO_COMPILE_WITH_FS_MODULE = 1` for a project that loads map/assets from the
  CD and uses CD music. The common makefile also documents automatic FS
  enabling for some file-reading configurations, but an explicit setting makes
  this project requirement clear.
- `jo_audio_play_cd_track(from_track, to_track, repeat)` selects tracks;
  track 1 is the game data and music tracks start at 2.
- The common makefile documents audio tracks as files in
  `JO_CD_AUDIO_DIR` (the game folder by default), ordered alphabetically
  without regard to case. The build generates `game.cue`; use that file to
  verify the intended track numbers.
- For a CD audio WAV, the documented standard is PCM, 44100 Hz, 16-bit,
  stereo. The engine header notes that MP3 support depends on emulator and
  disc-image arrangement; prefer correctly formatted WAV for the Saturn
  project.
- CD audio and file loading use the same drive. The audio API notes that
  loading files while CD audio is paused is supported; design level loading
  around that constraint.
- `jo_audio_is_cd_playing()`, `jo_audio_pause_cd()`,
  `jo_audio_resume_cd()`, and `jo_audio_stop_cd()` are available for managing
  playback.

Primary sources: `jo_engine/jo/audio.h`,
`Compiler/COMMON/jo_engine_makefile`,
`Compiler/COMMON/JoEngineCueMaker.c`, and `Samples/demo - audio/main.c`.

## Relevant local examples

- `Samples/demo - map/main.c` — sprite map loading, drawing, and collision
  helper usage.
- `Samples/demo - sonic/main.c` and `sonic.c` — a compact side-scroller sample
  using map collision, movement, and camera scrolling.
- `Samples/demo - 3D map/main.c` — camera setup and 3D map drawing.
- `Samples/demo - audio/main.c` — CD track playback and pause/resume.
- `Samples/demo - 2D storyboard/main.c` — a callback-based game loop and
  sprite animation setup.
