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

## Coastal water and cliffs

Press **F3**, search **coastlines** and choose **Go** for the White Cliffs of Dover, Seven Sisters, the Faroe Islands or San Francisco's Sea Cliff. The English and Faroese cliffs use procedural rock profiles and offshore outcrops. Sea Cliff follows the city's elevation and shoreline data when available.

On shallow beaches, successive breakers wash over the sand and leave a darker wet strip. At steep cliffs, whitewater gathers around the base of the rock. Wind changes the spacing and height of the crests.

![Beach surf, Sea Cliff, Seven Sisters and the Faroe Islands in Render Engine](models/Coastlines.png)

Run `--shoreline-check <directory>` to capture all four views and check the terrain heights, moving surf, diving and underwater lighting.

## San Francisco

In the object finder, search **SF** or **San Francisco** and choose **Go**. Separate views are available for Golden Gate Bridge, Bay Bridge, Twin Peaks, Coit Tower, the Ferry Building, Salesforce Tower, Transamerica Pyramid and San Francisco City Hall.

![San Francisco in the engine](models/SanFrancisco.png)

[Transamerica Pyramid, Salesforce Tower, City Hall and Coit Tower](models/SFLandmarks.png)

[Bay Bridge, Ferry Building, Market Street and Twin Peaks](models/SFWaterfront.png)

The exterior model uses real-world metres on the Earth sphere. It combines [DataSF building surveys, streets, elevation contours and shoreline](../assets/sf/CREDITS.md) with regional terrain around the bay. The city streams 256-metre tiles. Nearby buildings use the surveyed outer perimeter, distant buildings use oriented boxes, and landmark towers retain their custom silhouettes. Facades, street widths, bridge approaches and some heights are approximate. The model does not include interiors or the Yerba Buena tunnel.

Run `--city-check <directory>` to exercise both New York and San Francisco, including landmark navigation, local relief, bridge water masks, distant rendering and astronaut movement on the Golden Gate Bridge.

## Interaction

- [Endurance](ENDURANCE_MODEL.md) has a rotating EVA deck, a boarding hatch and a walkable flight cabin.
- In the model viewer, **I** starts or resets the rigid-body preview. **J** applies an impulse. The preview fits the longest model dimension to one metre and uses a box collider and a static floor.
- Astronauts use a swept capsule for walking, jumping and swimming, including outside a parked Explorer. Streets, roofs, bridge decks and landmark geometry stay solid when the camera looks away. Entering astronaut mode from above a roof or bridge places the boots on it. The surface free camera ignores these obstacles.
- Tree trunks, major branches, Martian boulders, seabed rocks and plant stems block the suit. Grass, leaves and thin twigs yield. Nearby birds, marine animals, other players and ships use simplified collision shapes. Contacts use the latest poses, so fast-moving animals can briefly overlap the suit.
- The Explorer uses a horizontal sweep near the surface. Landing on a rooftop in the ship is unsupported.

[Astronaut contact, swimming and boarding captures](models/Astronaut.png)

Run `tests\RunSimulationChecks.cmd` for mesh, seam, flight and contact checks. The application flags `--planet-check <directory>` and `--weather-check <directory>` exercise boarding, lighting, vegetation and wildlife. Use `--shoreline-check <directory>` for the depth occlusion probe and `--raytracing-check <directory>` on DX12 for a blocker hidden from the raster image.
