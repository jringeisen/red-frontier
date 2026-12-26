# Red Frontier

A real-time strategy game about settling Mars, written in C++20 without a game engine.

**Current state: step 1 of 6.** Mars terrain, camera, and selecting and moving rovers. There is
no gathering, building, enemies, sound, menus or minimap yet.

![Rovers driving](screenshots/rovers-close.png)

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

**Windows:** the code and build files are written for Windows too (Direct3D 12, shaders compiled
with `dxc` from the Windows SDK), but this has never been built or run there.

## Controls

| Input | Action |
|---|---|
| Click, or drag a box | Select rovers (Shift adds) |
| Double-click / Ctrl+A or Cmd+A | Select all on screen / all |
| Right-click | Drive there |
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
- `data/*.ini` - rover and map numbers; edit and restart, no rebuild needed.
- `shaders` - one HLSL set for Metal and Direct3D 12.
- `tools` - Blender scripts that made the models and the font image.

## Tests

```bash
ctest --test-dir build -j 4
```

20 tests, about 20 seconds: rules and repeatability, 500 rovers through a gap, 500 rovers across
30 random maps, camera and selection, a graphics check, and a playtest that plays by itself with
simulated clicks and keys and saves pictures in `build/playtest`.

A crowd passes if every rover stops and at least 98% are within 25 m of their own place.
Late arrivals often stop at the edge of the group instead of driving right in: about one in eight
stops more than 10 m from its own place, and the worst seen across 30 maps was 66 m.

`build/red_frontier --bench` measures speed. Run it with nothing else busy.

### Speed

500 driving rovers, 3456x2234, on an M2 Max (38 graphics cores), other apps open:

| View | Average | Slowest 1% of frames |
|---|---|---|
| Close (25 m) | 13.92 ms (72 frames/s) | 16.61 ms |
| Normal (90 m) | 9.94 ms (101 frames/s) | 12.78 ms |
| Crowd (160 m) | 7.77 ms (129 frames/s) | 14.84 ms |
| Whole area (340 m) | 5.09 ms (197 frames/s) | 9.35 ms |

The game lowers the resolution of the 3D picture by itself (to 50% at the least) when it cannot
hold 60 frames/s; text and panels stay sharp. The target machine, an M1, has not been tested.

## Known limits

- Gaps narrower than about 8 m count as closed, because crowds wedge there. Nothing on screen
  shows this yet; rovers sent into one stop at the nearest place they can reach.
- Crowds park loosely (see Tests).

## Not tested

- Automatic resolution on a machine slow enough to need it. The switching itself is tested.
- Windows, any M1 or Intel Mac, and any other graphics chip.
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
