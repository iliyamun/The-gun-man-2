# The Gun Man (C++)

A lightweight C++/raylib port of the original pygame shooter. Blast through 100 increasingly tough levels, swap between rifle and grenades, and clear a boss every fifth stage while collecting upgrades and pickups.

## Build

Prereqs: CMake 3.21+, a C++17 compiler, and internet access on first configure so CMake can fetch `raylib` via `FetchContent` (or provide your own `raylib` install and let CMake find it).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
./build/the_gun_man   # on Windows: build\Release\the_gun_man.exe
```

Assets are loaded from `assets/` next to the executable; if you run from the build dir, keep the project root intact so the game can find them one level up.

## Controls

- Move: `A / D` or arrows (hold `Shift` to run)
- Jump: `Space` (also `W` / `Arrow Up`)
- Aim: mouse; adjust sensitivity with `O`/`P`
- Fire rifle: hold left mouse
- Equip rifle: `1`
- Equip & throw grenade: `2`, then left click
- Reload rifle: `R` (also restarts after death)
- Pause / Resume: `Esc` (`M` from pause to return to menu)
- Toggle fullscreen: `F11`
- Menu: `Enter/Space` to start, `Left/Right` to swap maps

## Gameplay

- 100 levels; enemies scale in health, speed, spawn rate, and on-screen count.
- Every 5th level spawns a boss. Killing it drops a permanent rifle upgrade (bigger magazine & more damage).
- Enemies drop health and ammo; some also drop grenades. Pick up the blue upgrade orb after a boss.
- Grenades arc, bounce, and deal radial damage. Rifle headshots one-tap regular enemies and chunk bosses.
- Press `Enter` after a cleared level to advance. After level 100, you can return to the menu and restart.

## Project layout

```
.
+- assets/           # Backgrounds and sprites from the original project
+- CMakeLists.txt    # Fetches/builds raylib + the game binary
+- src/main.cpp      # Game loop, entities, rendering
+- .gitignore
```

Enjoy the run-and-gun in native C++!
