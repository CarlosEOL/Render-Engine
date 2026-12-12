# Model gallery

The three columns show side, overhead and three-quarter studio renders of the procedural meshes. Each object is framed independently. The cockpit views cut away the enclosing walls. The field images below are in-engine captures.

![Astronaut, Explorer and Endurance](models/Flight.png)
![Endurance and Ranger flight decks](models/Cockpits.png)
![Gull, swallow and goose](models/Birds.png)
![Turtle and reef fish](models/Marine.png)
![Shark and dolphin](models/Ocean.png)

## Rendering

| Mesh | Near triangles | Far triangles |
| --- | ---: | ---: |
| Astronaut | 115,832 | 5,008 |
| Explorer | 11,542 | 2,218 |
| Endurance | 12,868 | 784 |
| Shark | 10,277 | 1,258 |
| Dolphin | 9,764 | 1,208 |
| Turtle | 10,414 | 1,030 |

The meshes change detail with viewing distance or projected size. Those triangle counts describe geometry per mesh. Frame time also depends on lighting, screen coverage and the rest of the scene.

## Ambient occlusion

Ambient occlusion darkens creases and contact areas that receive less indirect light. It follows the local **Hardware Ray Tracing** setting automatically.

![Astronaut and Explorer with screen-space occlusion and hardware rays](models/AmbientOcclusion.png)

Both columns show DX12 captures. Enabling hardware rays also changes reflections and direct shadows. The automated checks isolate ambient occlusion by placing a blocker outside the direct light path.

| Active renderer | How nearby objects receive occlusion |
| --- | --- |
| OpenGL or DX12 without hardware rays | Twelve depth samples estimate occlusion using the visible surfaces. An offscreen object cannot block these samples. |
| DX12 with a completed hardware ray pass | Four short rays per object pixel, rising to six within 12 metres, query nearby geometry. Objects outside the camera view can block these rays. |

Both paths reduce the effect between 32 and 72 metres for solid models. They preserve bright highlights and skip open water. When a view cannot run the hardware pass, the renderer uses the depth path. Only one of these passes runs per scene. The model viewer requires filled polygons to display the effect.

Alpha-cut foliage remains rasterized so the empty space between leaves stays transparent. With hardware rays, visible foliage can receive occlusion from nearby solid geometry within 32 metres. Individual cutouts do not cast ray-traced shadows.

Grass bends from fixed roots. Gusts curl the tips and move the canopy. Rain darkens bark and sharpens highlights, snow settles according to surface slope, and backlighting shines through leaves and blades. Coverage follows local weather at the camera, with no persistent snow depth on individual plants. Foliage uses the terrain's atmospheric sunlight calculation and shares its lightning event. Hardware ray tracing handles the flash when enabled.

Grass and nearby soil share a moisture-based palette. Blades darken near their roots, and canopy interiors receive less ambient light than exposed leaves. The same shading applies as trees switch to lower detail.

![Trees and grass in four conditions](models/Foliage.png)

## Terrain and rain

The terrain shader calculates procedural normals from the same layers that color rock, dust and soil. Fine detail fades with distance. Dry rock and Martian terrain receive shadows and ambient occlusion without mirror reflections. Wet grass has a broad, faint highlight.

Rain darkens the soil and fills shallow patches on level, exposed ground. Dense grass suppresses puddles. Coverage follows local rainfall and fades between 50 and 90 metres from the camera. These patches are a visual effect on solid ground and drain as rain subsides.

Puddles share the water reflection setting. Screen-space reflections fade where the reflected view leaves the frame. With hardware ray tracing enabled, DX12 traces reflections against scene geometry and samples the sky on a miss. Puddles skip ocean refraction.

![Martian terrain before and after the fix, and rain puddles with screen-space and hardware reflections](models/Materials.png)

Use `--precipitation-check <directory>` to capture the same rainy site with reflections disabled and enabled. DX12 also captures a hardware ray pass on supported GPUs.

## Interaction

- [Endurance](ENDURANCE_MODEL.md) has a rotating EVA deck, a boarding hatch and a walkable flight cabin.
- In the model viewer, **I** starts or resets the rigid-body preview. **J** applies an impulse. The preview fits the longest model dimension to one metre and uses a box collider and a static floor.
- The astronaut and Explorer use swept collision shapes. Terrain, nearby loaded tree trunks, New York buildings and landmark walls act as fixed obstacles. A horizontal sweep covers the ship near the surface. It does not provide rooftop landing.
- Remote poses act as moving obstacles. Wildlife uses separate flock or swimming behaviour. Individual leaves, blades and vehicle fittings have no independent rigid bodies.

Run `tests\RunSimulationChecks.cmd` for mesh, seam, flight and contact checks. The application flags `--planet-check <directory>` and `--weather-check <directory>` exercise boarding, lighting, vegetation and wildlife. Use `--shoreline-check <directory>` for the depth occlusion probe and `--raytracing-check <directory>` on DX12 for a blocker hidden from the raster image.
