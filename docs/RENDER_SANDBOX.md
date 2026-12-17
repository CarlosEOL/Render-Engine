# Render Sandbox

Inspect an animation or a model without starting a game session. The preview shares the engine's character rigs, meshes, shaders, camera effects and renderer backends. It stages the actors locally, including both participants in a hand hold. This lets you check their poses independently of multiplayer latency.

## Build and open

Use the [game's Windows build prerequisites](../README.md). From the repository root, run `Build-Sandbox.cmd` for both backends or pass `OpenGL` or `DX12` to build one. The sandbox keeps its assets, launchers and intermediate files in `build/sandbox/` and leaves `build/current/` alone.

| Launcher in `build/sandbox/bin/` | Renderer |
| --- | --- |
| `Render-Sandbox.exe` | OpenGL |
| `Render-Sandbox-DX12.exe` | DirectX 12 with optional hardware ray tracing and DLSS on supported hardware |
| `Render-Sandbox-DX12.exe --warp` | Microsoft software rasterizer and CPU hair simulation. Hardware rays and DLSS are unavailable. |

The default studio has a moving floor grid and approximate contact shadows. Switch to black to inspect silhouettes. Earth orbit and Gargantua use the game’s astronomical rendering passes and load on first use. This can take much longer on the software renderer. Scenes use staged lighting and placement. Use the game for checks involving network timing, live physics or planetary weather.

For repeatable checks without a dedicated GPU, use `--warp` with a small capture size. The software renderer uses Earth’s colour map, orbital cloud layer and atmospheric scattering. It skips surface detail such as waves, vegetation and low-altitude weather. Use `--background earth --no-clouds` to check a silhouette against the globe. OpenGL and hardware DX12 use the full planet shaders.

## Inspect a shot

Press **5** for a five-second crouch sequence. The actor lowers, holds still, takes a few low steps, stops and stands back up. Use **M** and **C** to compare bodies and outfits at the same point in the motion.

| Keys | Action |
| --- | --- |
| **1–8** | Idle, walk, run, sneak, crouch, jump, scan, hold hands |
| **Tab** / **Shift+Tab** | Next or previous category |
| **↑** / **↓** | Previous or next subject |
| **Space**, **←** / **→** | Pause or resume, step backward or forward by 1/60 second |
| **[** / **]** | Slow down or speed up playback |
| Left drag, right drag, wheel | Orbit, pan, zoom |
| **J**, **K**, **U**, **R** | Frame hands, face or knees, or reset the camera |
| **M**, **C**, **H**, **V**, **P** | Change body, outfit, hair, visor, movement personality |
| **B**, **Y**, **L**, **F** | Background, Earth clouds, studio light direction, flashlight |
| **N**, **T**, **−** / **+** | Lens, exposure mode, exposure compensation |
| **O**, **W** | Screen-space occlusion, wireframe |
| **G**, **D** | Hardware rays, DLSS mode on compatible DX12 systems |
| **F1**, **F2**, **F12**, **Esc** | Help, show or hide controls, save a clean PNG, quit |

Drag the timeline to freeze a pose. Drop an exported appearance XML onto the window to try your character. The preview never overwrites the original. On **Hold hands**, cycle **C** for two suits, two civilian outfits or one of each. **F12** saves beside the sandbox executable under `captures/`.

## Repeat a camera angle

Run these examples from the repository root in PowerShell. Use `--list` to get current names and `--help` for the available options.

```powershell
$preview = '.\build\sandbox\bin\Render-Sandbox-DX12.exe'
& $preview --list
& $preview --warp --clip 'Hold hands' --outfit mixed --focus hands --time 1.4 --yaw 20 --capture build/sandbox/checks/grip.png
& $preview --warp --clip Run --outfit civilian --yaw 70 --time 1.4 --frames 6 --fps 12 --capture build/sandbox/checks/run.png
& $preview --warp --model Explorer --time 2 --yaw 145 --capture build/sandbox/checks/ramp.png
```

`--capture` renders in a hidden window and exits. Output paths are relative to the calling directory. Add `--ui` to include the controls. A sequence uses numbered PNGs starting at `-0000.png` and samples the timeline at the requested rate, independent of rendering speed. For a saved character, supply `--appearance path/to/look.xml` before outfit or hair overrides.
