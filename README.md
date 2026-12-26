# Red Frontier

A real-time strategy game about settling Mars, written in C++20 without a game engine.

**Current state: step 2 of 6.** Mars terrain, camera, rovers, gathering, building, power and
oxygen. There are no ages, research, storms, night, enemies, winning or losing, sound, menus,
saving or minimap yet.

![A small colony](screenshots/colony.png)

## Build and run (macOS)

Needs CMake, Ninja, glslang and SPIRV-Cross (`brew install cmake ninja glslang spirv-cross`)
and Xcode's command line tools. The other libraries are in `third_party/`.

```bash
cmake -S . -B build -G Ninja && cmake --build build
```

```bash
build/red_frontier
```

Useful options: `--seed 7` (another map), `--units 500` (a crowd), `--help` (all options).

## How to play

1. Your 4 people have oxygen for 10 minutes. Send rovers to gather: select some, right-click the
   brown regolith heap or the dark metal rocks. They keep going by themselves.
2. Build a **solar field**, then a **greenhouse** (ice + power + 2 people = oxygen).
3. Put an **ice extractor** on the ice so the greenhouse never runs dry.
4. A **habitat dome** brings new people, one every 45 seconds, while there is oxygen to spare.
   A **refinery** turns regolith into metals; a **storage** is a nearer place to unload and holds more.

Buildings within 50 m of each other join up by pipes. A building with no way back to the lander is
cut off and does nothing. With too little power everything that needs it slows down equally.
With no oxygen, people start dying after 30 seconds. If all are lost, a relief crew of 2 lands.


**Windows:** the code and build files are written for Windows too (Direct3D 12, shaders compiled
with `dxc` from the Windows SDK), but this has never been built or run there.

## Controls

| Input | Action |
|---|---|
| Click, or drag a box | Select rovers (Shift adds) |
| Double-click / Ctrl+A or Cmd+A | Select all on screen / all |
| Right-click | Drive there; on a deposit: gather; on a building site: help build; on the lander or a storage with a load on board: unload |
| Build menu, or B then 1-6 | Choose a building, then click to place it (Shift+click: several) |
| R / right-click or Esc | While placing: turn it / cancel |
| Click a building or deposit | Show how it is doing, or how much is left |
| Delete | Take down the selected building (half the cost back; all of it if work has not begun) |
| I, or click the idle counter | Select idle rovers |
| W A S D, arrows, or screen edge | Move the camera |
| Scroll, or + and - | Zoom |
| Q and E, or drag with the middle button | Turn the camera |
| Ctrl, Cmd or Option + number | Save the selection as a group |
| Number (twice) | Select a group (and go to it) |
| Space / X / Esc | Center on selection / stop / clear selection |
| F / P / H | Full screen / speed display / this list |

macOS may reserve Ctrl+number for switching desktops; Option+number does the same job.

## How it is organised

- `src/sim` - the game rules. Whole numbers only, 20 steps a second, no window or graphics.
  Everything that happens is a command, so the same seed and commands give the same game.
- `src/client` - camera, picking, selection, drawn ground. Testable without a window.
- `src/app` - window, input, drawing (SDL3 GPU), the playtest and the speed test.
- `data/*.ini` - rover, map, building, gathering and oxygen numbers; edit and restart, no rebuild needed.
- `shaders` - one HLSL set for Metal and Direct3D 12.
- `tools` - Blender scripts that made the models and the font image.

## Tests

```bash
ctest --test-dir build -j 4
```

37 tests, about 20 seconds: rules and repeatability, 500 rovers through a gap, 500 rovers across
30 random maps, gathering, placing, building, power, oxygen, camera and selection, a graphics
check, and a playtest that plays by itself with simulated clicks and keys (from landing to a
small colony) and saves pictures in `build/playtest`.

A crowd passes if every rover stops and at least 98% are within 25 m of their own place.
Late arrivals often stop at the edge of the group instead of driving right in: about one in eight
stops more than 10 m from its own place, and the worst seen across 30 maps was 66 m.

`build/red_frontier --bench` measures speed. Run it with nothing else busy.

### Speed

500 driving rovers, 3456x2234, on an M2 Max (38 graphics cores), other apps open:

| View | Average | Slowest 1% of frames |
|---|---|---|
| Close (25 m) | 14.09 ms (71 frames/s) | 16.46 ms |
| Normal (90 m) | 10.01 ms (100 frames/s) | 12.09 ms |
| Crowd (160 m) | 7.71 ms (130 frames/s) | 12.47 ms |
| Whole area (340 m) | 5.12 ms (195 frames/s) | 8.59 ms |

The same crowd driving through a base of 40 buildings (`--bench --base 40`), camera on the base:
at most 7.80 ms on average and 11.57 ms for the slowest 1%. Few rovers fit in the two closer views
of a dense base. Placing a building while 500 rovers drive takes one step of up to 13 ms, and the placing preview adds 0.4 ms a frame (9 ms at worst).

The game lowers the resolution of the 3D picture by itself (to 50% at the least) when it cannot
hold 60 frames/s; text and panels stay sharp. The target machine, an M1, has not been tested.

## Known limits

- Gaps narrower than about 8 m count as closed, because crowds wedge there. Nothing on screen
  shows this yet; rovers sent into one stop at the nearest place they can reach.
- Crowds park loosely (see Tests).
- One deposit gets crowded: 3 rovers bring about 25 a minute each, 20 bring 20 each, 100 only 8 each.
- The start has 6 rovers and people are only a number: nobody walks around yet, and new rovers
  cannot be built.
- Of people's needs only oxygen counts so far. Power cannot be stored: there are no batteries.
- The airlocks on the dome are decoration. Pipes lay themselves, are drawn straight and rovers drive over them.
- In small windows the text in the build menu gets small.

## Not tested

- Automatic resolution on a machine slow enough to need it. The switching itself is tested.
- How the balance feels over a long game; the longest automatic colony game is 15 minutes.
- Windows (the new shaders have not been compiled for Direct3D 12 either), any M1 or Intel Mac, and any other graphics chip.
- That two different kinds of processor compute exactly the same game (multiplayer needs this).
- Input by hand with a real mouse or trackpad; the playtest feeds in simulated input.

## Sources and licences

| What | Source | Licence |
|---|---|---|
| SDL 3.4.22 | https://github.com/libsdl-org/SDL | zlib |
| GLM 1.0.3 | https://github.com/g-truc/glm | MIT |
| cgltf, commit 85cd623 | https://github.com/jkuhlmann/cgltf | MIT |
| stb_image, stb_image_write, commit 2186693 | https://github.com/nothings/stb | MIT or public domain |
| Ground and rock textures: `gravelly_sand`, `sandy_gravel_02`, `red_laterite_soil_stones`, `cliff_side` | https://polyhaven.com/textures | CC0 |
| Interface font image, made from Inter | https://rsms.me/inter, copy shipped with Blender | SIL Open Font License 1.1, text in `assets/ui/OFL-1.1.txt`. Copyright The Inter Project Authors |
| Rover and rock models | Made for this game, `tools/make_models.py` | - |
| Lander, buildings, deposits, pipes and menu pictures | Made for this game, `tools/make_buildings.py` | - |
