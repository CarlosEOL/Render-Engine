# Render-Engine Beta

A 3D engine for exploring planetary surfaces, star systems, black holes, and interactive quantum simulations.

[Download for Windows](https://github.com/CarlosEOL/Render-Engine/releases/latest) · [Play as an astronaut](#playable-astronaut) · [Fly a ship](#explorer-ships) · [Host or join a game](#multiplayer) · [Controls](#controls) · [Beta update history](#beta-update-history)

Download the **Windows x64 ZIP** under Assets and extract the whole folder. Run `Render-Engine-DX12.exe` for DirectX 12 or `Render-Engine.exe` for OpenGL. Both launchers use the same assets. Use the same build on the server and all clients.

### In 1.36.49 Beta

Search for **Sirocco** in the spawn menu to fly a solo reentry research plane. Walk up the ramp past the heat shield samples, take the controls and watch the entry director as you meet the atmosphere. It adjusts the target angle as the nose and belly coatings wear.

Bring a crew aboard a [capital yacht](docs/MODELS.md). Start in the lobby, step into the glass lift and hold **F** to select a floor. The crew quarters and boardroom on floor **3** are reserved for the owner and their fleet or party.

| Sirocco | Thermal research cabin |
| :---: | :---: |
| ![Sirocco’s swept silver wings and copper nose band](assets/fleet/catalogue/sirocco-exterior.jpg) | ![Heat shield samples and inspection bench beside the aisle to the helm](assets/fleet/catalogue/sirocco-interior.jpg) |

### Astronaut movement and appearance

Try a sprint, release **Shift**, then turn or stop. Your astronaut slows over several steps and shifts weight into the turn. In first person, you can sidestep or backpedal while keeping your view forward. Open **Player > Appearance > Motion** to compare walking and running styles.

Open **Player > Appearance** to [customize your astronaut](#appearance-and-outfits). Shape the face and body, try a new hairstyle and [preview your character in motion](#characters-in-motion). Save up to 24 looks and wear them in multiplayer.

| Hair & makeup · Chestnut curls | Face · Black and pearl bob |
| :---: | :---: |
| [![Male astronaut with textured curls and amber eyes in the Hair & makeup preview](docs/models/appearance-style.png)](docs/models/appearance-style.png) | [![Female astronaut with a two-tone bob and emerald eyes beside the face and lash sliders](docs/models/appearance-pearl.png)](docs/models/appearance-pearl.png) |

Press **H** in Astronaut mode to check your [crew health](#crew-health). At the helm, [each hand follows its own flight stick](docs/models/player-ship-pilot-grips.png) as you steer.

Take friends on an [FTL flight](#assisted-interstellar-flight). Everyone starts seated. Once the tunnel appears, the pilot can hold **Y** to leave the controls and passengers can press **E** to stand and watch the journey through the windows.

Build a [modular station](#modular-space-stations) in orbit. Start with a 12-port hub, attach a solar array or lab, then head inside. You can buy a ship at the shipyard and follow the gold lights to its berth.

| Station in orbit | Public concourse |
| :---: | :---: |
| [![The ring station and its solar arrays above a planet](docs/models/station-orbit.png)](docs/models/station-orbit.png) | [![Galley, shipyard and navigation counters in front of the numbered ports](docs/models/station-concourse.png)](docs/models/station-concourse.png) |

Choose **Player > Astronaut Mode** in space to start a spacewalk. Press **M** to see your orbit. Visit the [changing pod](#visiting-the-concourse) to try on new gear and hairstyles.

**Multiplayer requires matching versions.** Update the host and every client before joining.

### Explore the fleet and worlds

Tour the [new Solenne yacht interiors](#inside-the-solenne-yachts). Meridian and Vespera each have a redesigned bridge, a private bedroom and a walk-in spa. In Astronaut mode, hold **Tab** and search **Solenne** to find them. Press **V** at the helm to switch between the cockpit and chase camera.

Search **NYC** or **SF** with **F3** to fly over either city. The renderer skips more offscreen buildings, and multiplayer sessions reuse shared crew updates. Under **Settings > Performance**, choose a graphics preset, adjust render resolution, show live frame statistics or toggle **Skin subsurface scattering** for light passing through thin skin on ears and fingers.

Try a lap at one of nine race circuits on Earth. Search for **Silverstone** or **Monza** with **F3**. In Astronaut mode, hold **Tab** to browse vehicles. Left-click to spawn immediately or right-click to position a holographic preview.

The [model gallery](docs/MODELS.md) shows the new vehicles and crew animations. On a direct multiplayer server you can [share custom props](docs/SERVER_SETUP.md#share-custom-props) with other players. The chat overlay is translucent so you can keep an eye on the scene while typing.

Move the mouse to look around while seated or resting in bed. **V** switches between first and third person. Pilots and drivers can hold **Alt** to look around without steering. On foot, **X** lets you go limp or stand back up. Try it in a coasting ship with artificial gravity off to drift above the deck.

In multiplayer, the host tracks damage to suits, vehicles and ships. If a crewmate goes down, [carry them to safety](#rescue-a-crewmate) before taking off.

## Render gallery

| Orbital map during EVA | Paired flight at the helm |
| :---: | :---: |
| [![An astronaut's orbital plot over the planet, with altitude and speed readouts](docs/models/suit-orbit.png)](docs/models/suit-orbit.png) | [![The cockpit orbit display above the controls for flying a docked pair](docs/models/helm-paired-flight.png)](docs/models/helm-paired-flight.png) |

| Gargantua | Sagittarius A* |
| :---: | :---: |
| [![Light from the accretion disk bends above and below Gargantua's shadow](assets/screenshots/gargantua-cinematic-hdr.png)](assets/screenshots/gargantua-cinematic-hdr.png) | [![Blue light from hot gas surrounds the shadow of Sagittarius A*](assets/screenshots/sgr-a-hot-flow-auto.png)](assets/screenshots/sgr-a-hot-flow-auto.png) |
| **Circuit Gilles Villeneuve, Montréal** | **Cabin lighting with DX12 ray tracing** |
| [![Two single-seaters approach the chequered line between the grandstand and pit garages in Montréal](docs/models/MontrealGrid.png)](docs/models/MontrealGrid.png) | [![Ceiling lights illuminate the Explorer crew seats, Wayfarer vehicle bay and the contrasting teal and burgundy lounges of Aurelia and Nocturne](docs/models/CabinDXR.png)](docs/models/CabinDXR.png) |
| **Ocean coastlines** | **San Francisco by day and night** |
| [![Surf along a beach and the cliffs of San Francisco, Seven Sisters and the Faroe Islands](docs/models/Coastlines.png)](docs/models/Coastlines.png) | [![The Financial District, the Golden Gate Bridge and the city seen from above](docs/models/SanFrancisco.png)](docs/models/SanFrancisco.png) |
| **On foot, underwater and in orbit** | **DX12 lighting comparison** |
| [![An astronaut walking on Mars, approaching the Explorer, diving on Earth and boarding Endurance](docs/models/Astronaut.png)](docs/models/Astronaut.png) | [![Ambient occlusion on the astronaut and Explorer with screen-space shading on the left and hardware ray tracing on the right](docs/models/AmbientOcclusion.png)](docs/models/AmbientOcclusion.png) |
| **Sea Cliff, San Francisco** | **Explorer under changing light** |
| [![An astronaut swims above rippled light on the seabed at Sea Cliff, with an aerial view of the Golden Gate Bridge](docs/models/SeaCliff.png)](docs/models/SeaCliff.png) | [![The Explorer lit from the front and back, with close-ups of the engines firing and the open cabin hatch](docs/models/MaterialLight.png)](docs/models/MaterialLight.png) |

Open any capture at full size. In the DX12 comparison, look at the shadows under the astronaut's boots and the Explorer's hull. [Compare reflections on wet ground](docs/models/Materials.png) or [explore the San Francisco waterfront](docs/models/SFWaterfront.png).

The [surface material comparison](docs/models/WorldMaterials.png) shows how light reflects off a coated visor, dry Martian soil and rain puddles. The puddle view uses DX12 hardware ray tracing.

The four DX12 cabins use onboard lights and ray-traced indirect lighting with direct sunlight disabled. [See the lighting setup](docs/MODELS.md#onboard-lighting) or [compare the Ranger and Endurance cockpits in eclipse](docs/models/MissionLights.png).

## 3D model gallery

[Compare seven spacecraft](docs/models/Fleet.png) in profile, from above and at a three-quarter angle. Open the [astronaut model sheet](docs/models/Eva.png) for a closer look at the visor, life-support pack and seated pose.

| Aurelia passenger ship | Borealis mining ship |
| :---: | :---: |
| [![Three views of Aurelia's ivory hull and a view down the teal-carpeted aisle of its passenger cabin](docs/models/Aurelia.png)](docs/models/Aurelia.png) | [![Borealis from the side, above and in perspective, with a close-up of the harvester intake](docs/models/Borealis.png)](docs/models/Borealis.png) |
| **Meridian and Pioneer rovers** | **Kestrel and Flux bikes** |
| [![Side, overhead and angled views of the enclosed Meridian expedition rover and open Pioneer survey rover](docs/models/Rovers.png)](docs/models/Rovers.png) | [![The orange Kestrel trail bike on two wheels and the teal Flux lift bike with twin lift fans](docs/models/Bikes.png)](docs/models/Bikes.png) |

### Inside the Solenne yachts

Meridian and Vespera measure 197 m from the stern hinge to the twin bows and 86 m across. They share a seven-deck layout with Zenith, Zenith Onyx, Solstice and Halcyon. Only Meridian uses the split exhausts in swept silver housings.

**Passenger lift.** Step into the glass passenger lift, hold **F** and click a row. **L** opens onto reception, **1** serves engineering and guest rooms, **2** opens onto the pool promenade, and **3** serves the crew quarters and boardroom. Only the owner and members of the owner’s fleet or party can stop at **3**. A keycard alone does not grant access. Guests can use the other floors.

**Other routes.** The loading lift and command lift use separate controls. The twin staircases link reception and engineering. The command lift continues to gunnery and the flight deck.

**Promenade.** Follow the centre aisle past the guest rooms and dining tables to the wine collection. The VIP suite faces the pool. Follow the handrails over the steps into the water.

**Bow disco.** Stand behind the DJ booth to start a track or add it to the queue. Press **1** for Solar Tide, **2** for Red Shift, **3** for Night Ferry or **4** for Blue Orbit. The queue holds eight tracks including the one playing. Press **5** to skip or **6** to stop and clear the queue. Press **E** at the bar opposite the booth to sample a drink.

When you start in flight on Meridian or Vespera, you command the yacht from the panoramic bridge on deck one. The bridge spans 23.2 m, with tall windows that curve past both side consoles. The chart projector sits ahead of the pilot displays, below the horizon. Hold **Y** to leave the helm and walk around either console to reach the forward windows. Press **E** behind the captain’s chair to sit down, then hold **F** and click **Flight control**. You can also take control while standing at either side console. The lighted arch behind you leads to the casino. The compact lower helm remains available for docking.

Each yacht has a separate bedroom off the upper passage. Hold **F** at the bed and choose **Sleep** to take one of three places. Press **E** or **Space** to wake.

Wayfarer, Breakwater and Longwave have an 18 m wide observation lounge with a rounded glass bow. All carriers have a double bed in each of the two residence cabins. Face the mattress and press **E** to take a free place. On Endurance, stand beside a bunk and press **E** for the lower berth or **Shift+E** for the upper one.

On any carrier, press **I** at the helm or hold **F** beside a hinge and choose **Lower stern ramp**. Stay clear for **5.5 seconds** while it unfolds. The ramp is **38 m wide** and extends **12 m** behind the hinge. Drive a rover aboard or taxi a ship along the centre line. To fly into the hangar, align with the deck, slow to **4 m/s or less relative to the carrier** and descend gently. Press **Space** to lift off.

Your first ship starts a [fleet party](docs/SERVER_SETUP.md#fleet-parties) for the session unless you're already in one. Press **Shift+Enter** to talk to your fleet. Members hear when someone joins, leaves or boards a fleet ship as an outsider. Boarding alerts include the ship's name. **F12** toggles your own boarding announcements and leaves party chat on.

These Blender studio renders show the earlier bridge layout. The current yachts have a wider bridge and a central chart projector. Select a view to open it at full resolution.

| Meridian | Vespera |
| --- | --- |
| [![Meridian's flight and propulsion panels beneath the forward windows](docs/models/meridian-bridge.png)](docs/models/meridian-bridge.png) | [![Vespera's flight panel with navigation, artificial horizon, switches and red stick grips](docs/models/vespera-bridge.png)](docs/models/vespera-bridge.png) |
| **Bridge** · Flight and propulsion | **Flight panel** · Navigation and attitude |
| [![Meridian suite with layered teal pillows, gold lilies and wave artwork](docs/models/meridian-suite.png)](docs/models/meridian-suite.png) | [![Vespera suite with crimson velvet, ribboned cushions, scarlet flowers and a copper sunburst](docs/models/vespera-suite.png)](docs/models/vespera-suite.png) |
| **Meridian suite** · Teal, ivory and gold | **Vespera suite** · Crimson velvet and copper |

**The boardroom** has an aisle behind all four chairs and space to walk around either end of the table. Press **E** to sit and **A** or **D** to swivel. Look toward a clear spot and press **E** to stand in that direction. If the table or another player blocks the way, the chair turns toward the nearest clear exit. If every exit is blocked, you stay seated.

**The spa** combines a whirlpool and a standing shower. Follow the curved handrails over the timber steps into the basin. Hold **F** over the valve or the square rainfall head to switch the shower on or off. Everyone aboard sees the same setting.

| Meridian spa | Vespera cinema |
| --- | --- |
| [![Walk-in spa with timber treads, curved brass handrails and a square rainfall fixture](docs/models/meridian-spa.png)](docs/models/meridian-spa.png) | [![The wall-mounted screen seen from Vespera's submerged bench](docs/models/vespera-cinema.png)](docs/models/vespera-cinema.png) |

**Cold cabinets**

On Meridian and Vespera, step behind the bar on the upper deck. Press **E** or hold **F** to open or close the drinks or dessert fridge. Once the panels slide up, hold **F** to take a serving. Press **I** and click a backpack pocket to stow it, or choose **Eat** or **Drink**.

**Watch together on board**

1. Step into the spa and press **E** near the bench to take one of three seats. Look at the screen, hold **F** and select **Spa TV**.
2. Paste a public HTTPS link and choose **Play / Share URL**. Each passenger can select **Join crew TV** and review the link before opening it. Only share public links. The crew receives the full address, including query parameters.
3. Choose **Watch on wall** to return to the cabin. Reopen the controls to pause, resume or skip ten seconds. After seeking in the site's player, choose **Sync from here** to bring everyone to your position. **Leave TV** disconnects your player. **Stop for all** ends the screening.

Each viewer streams directly from the site using [Microsoft Edge WebView2](https://developer.microsoft.com/microsoft-edge/webview2/). The server shares the playback clock and controls. Synchronization works with [embeddable YouTube videos](https://developers.google.com/youtube/iframe_api_reference) and accessible HTML5 media. Some sites require a click to start, restrict embedding, or prevent screen capture. Ads, buffering and site restrictions can put viewers out of sync. Shared viewing is available during ordinary yacht flight. The separate FTL travel rules still apply.

<details>
<summary>Engine captures of the boardroom, bar and lower-deck hangar</summary>

| Vespera boardroom | Vespera bar |
| --- | --- |
| [![Vespera boardroom with high-backed chairs and three ring lights over the table](docs/models/vespera-boardroom.png)](docs/models/vespera-boardroom.png) | [![Vespera's dark wood bar with backlit shelves and copper trim](docs/models/vespera-bar.png)](docs/models/vespera-bar.png) |

[![Meridian hangar with a marked centerline leading to the closed cargo doors](docs/models/meridian-hangar.png)](docs/models/meridian-hangar.png)

</details>

### Aurelia and Nocturne

![Aurelia's ivory and teal lounge alongside Nocturne's wood and plum interior](docs/models/Solenne.png)

Search **Solenne** in the **Tab** catalogue to tour the four passenger ships. On [Aurelia and Nocturne](docs/models/SolenneDetails.png), the panoramic canopy curves over the bow and back toward the skylight. Hold **F** near the tables or galley to choose champagne, snacks, soda or a treat from the chocolate fountain. Up to three players can share the bed. Hold **F** near the pillows and choose **Sleep** to take the nearest free spot. **E** or **Space** wakes you without changing the world clock.

On the forward window tray, **Nocturne** serves tea and pralines and **Aurelia** serves tea and macarons. Aim at a cup or sweet and press **E**, or hold **F** to choose. On utility ships, look for the water flask and ration packs beside the rear hatch.

[Flight deck controls](docs/models/FlightDeck.png) · [Wayfarer living quarters](docs/models/WayfarerLiving.png) · [Atlas hauler and Scout robot](docs/models/Utility.png) · [Full model gallery](docs/MODELS.md)

### Drive the Veloce at Montréal

![The red Veloce F1-01 with a suited driver, seen from the side, overhead and at a three-quarter angle](docs/models/Veloce.png)

1. Open **F3**, search for `F1` and select **Circuit Gilles Villeneuve**. Go to the grid, land with **L** and choose **Player > Astronaut Mode** to step onto the track.
2. Hold **Tab**, search for `F1` under **Vehicles** and spawn the **Veloce F1-01** on the straight.
3. Walk up to the car and press **E** to get in. Drive with **WASD**, brake with **Space** and press **E** to get out.

[Compare all three cars and the nine circuits](docs/MODELS.md#formula-cars-and-real-circuits).

## Documentation

| Topic | Guides |
| --- | --- |
| Multiplayer | [Create a server](docs/SERVER_SETUP.md) · [Host or join from the menu](#host-or-join-from-the-menu) · [Chat and teleport commands](#meet-players-and-chat) · [Steam invites](#steam-friends) |
| Space exploration | [Assemble a space station](#modular-space-stations) · [Existing star systems](docs/STAR_SYSTEMS.md) · [Travel through wormholes](docs/PAIRED_WORMHOLES.md) · [How stars are generated](docs/SEEDED_STAR_STREAMING.md) |
| Planets | [Surfaces and wildlife](#planet-surfaces-and-wildlife) · [Weather and auroras](docs/PLANET_WEATHER_AND_ACCRETION.md) · [Vegetation](docs/PLANET_VEGETATION.md) |
| Graphics | [OpenGL and DX12 builds](#native-dx12-and-opengl-builds) · [DLSS](docs/DLSS_2026-11-12.md) · [Adaptive volume quality](docs/ADAPTIVE_VOLUME_QUALITY.md) |
| Miscellaneous | [Quantum simulations](docs/SIMULATION_CHANGES.md) · [Endurance model](docs/ENDURANCE_MODEL.md) · [Galaxy texture credits](assets/README.md) · [All documentation](docs/) |

## Independent hobby project

Render-Engine is made for fun, learning, and experimentation. The Gargantua scenario is an unofficial fan interpretation inspired by Christopher Nolan’s *Interstellar* (2014). The project has no affiliation with the film or its rights holders and claims no endorsement or sponsorship.

Please keep the complete fan build noncommercial. The MIT license permits commercial use of the software it covers under its terms. Film material and other third-party content are subject to their respective rights and licenses. [Project notice and legal references](NOTICE.txt) · [MIT license](LICENSE) · [Third-party notices](third_party/README.md)

> Do not copy this project and claim it as your own, I mean damn it just make your own, don't you think it's more impressive that way?

## Native DX12 and OpenGL builds

To build from source, install Git, CMake, Visual Studio 2022 with the x64 C++ tools, and a Windows SDK that includes `dxc.exe`. Create `External_Lib` alongside the repository. Both renderers use the same dependencies.

| Path relative to the repository root | What to put there |
| --- | --- |
| `../External_Lib/include/` | Header folders `glm/`, `GLFW/`, `glad/`, `KHR/` and `assimp/`, plus `stb_image.h` and `tiny_obj_loader.h`. The supplied loader uses GLAD 0.1.36 with the OpenGL 4.6 compatibility profile. |
| `../External_Lib/lib/` | The x64 GLFW static library `glfw3.lib`. |
| `../External_Lib/build/assimp-5.4.3/` | Matching x64 Assimp files `lib/Release/assimp-vc143-mt.lib` and `bin/Release/assimp-vc143-mt.dll`. Keep the source license at `../External_Lib/src/assimp-5.4.3/LICENSE` for packaging. |

From the repository root, run `powershell -NoProfile -File tools/GetWebView2.ps1` once to install the pinned WebView2 SDK into those include and library folders. The Windows release includes the loader.

To enable simulated astronaut hair and mammal fur, run `powershell -NoProfile -File tools/BuildNvCloth.ps1` once before building. The script fetches [NVIDIA NvCloth 1.1.6](https://github.com/NVIDIAGameWorks/NvCloth/tree/6e86b1838ae185c527744d475d34777ff69c1b8a) and builds it with the Windows SDK shader compiler. Both x64 Release launchers link the solver statically. They use DirectCompute on a compatible NVIDIA GPU and the NvCloth CPU solver otherwise. Builds without the library keep the hair and fur in their resting shapes. Run `tests\RunCrewHairChecks.cmd --require-gpu` to verify both backends on an NVIDIA machine.

Run `Build-Release.cmd` to fetch the pinned DX12 dependencies, build the shader tools and compile both Windows x64 renderers. Open `build/staged/bin/` and choose a launcher. Both share one set of assets and the same Planetorium and Quantum simulations.

Staged builds are test copies. Both `Build-Release.cmd` and `Build-Release.cmd staged` leave the signed release in `build/current/bin/` untouched. The latter also prints both executable hashes. Each renderer keeps its own cache under `build/staged/obj/`.

| Renderer | Launcher |
| --- | --- |
| OpenGL | `Render-Engine.exe` |
| DirectX 12 | `Render-Engine-DX12.exe` |

Keep the DLLs and `assets` folder beside the launchers. To rebuild only DirectX 12, run `Build-DX12.cmd Release`.

For animation and model checks, run `Build-Sandbox.cmd` and open either [Render Sandbox](docs/RENDER_SANDBOX.md) launcher in `build/sandbox/bin/`. Press **F1** for controls. The preview uses the game's renderers and assets and runs offline with its own build outputs.

Keep generated builds and signing credentials local. [`.gitignore`](.gitignore) covers `build/`, Visual Studio caches, `.private/`, `server-data/`, private keys and local `.env` files. Share only templates such as `.env.example` with secrets removed.

### Signed releases

Run `Build-Release.cmd signed` to build, sign and verify both launchers before publishing them to `build/current/bin/`. The publisher checks both launchers with `--version` and restores the previous release if verification or startup fails. Distribute `Render-Engine.release.sig` beside both launchers.

An ordinary build works without a signing key. The signing key stays in `%LOCALAPPDATA%\Render-Engine\Signing\release-key.dpapi`, protected by the maintainer's Windows account. A pull preserves it. Keep a secure backup of the Windows profile and key. Losing access requires a new trusted public key.

To check a downloaded pair, run this from a trusted checkout with [the public key](tools/ReleasePublicKey.xml). Replace the final path with the directory containing both executables and the signature.

```powershell
powershell.exe -NoProfile -File tools\ReleaseSignature.ps1 -Action Verify -BinDir "C:\Games\Render-Engine"
```

The detached signature covers both executable files. Rebuilding either one requires signing the pair again. DLLs and assets are outside its scope. Multiplayer servers validate payouts independently of this check.

Beta versions start at `1.0.0`. Each commit on the beta line adds one to the patch number. Each successful push that updates `main` adds one to the minor number. The next build uses both counters in the window title, Windows file details, and `--version`. GitHub records branch pushes as version tags so other checkouts can pick them up with `git fetch --tags`.

On supported hardware, DX12 offers optional hardware ray tracing for reflections, water refraction, indirect lighting, ambient occlusion, and subsurface scattering on terrain. Screen-space reflections are used with hardware ray tracing off. DX12 also supports NVIDIA DLSS Super Resolution. [DX12 migration notes](docs/DX12_MIGRATION.md) · [DLSS integration notes](docs/DLSS_2026-11-12.md)

![Application laboratory menu](assets/screenshots/ui-laboratory-menu.png)

Open **Planetorium** to [choose the Solar System or Gargantua](assets/screenshots/ui-destinations-compact.png).

![Full native DX12 Gargantua scene](assets/screenshots/dx12-full-gargantua.png)

The renderer includes solar prominences, ocean reflections of stars and clouds, and a turbulent accretion flow for TON 618. Auto Exposure adapts to bright objects in view, while HDR preserves faint sky detail. M31, M33 and the Magellanic Clouds use catalogue positions and angular scales. [Optics, water and quasars](docs/OPTICS_WATER_AND_QUASARS.md)

![Miller ocean reflecting Gargantua](assets/screenshots/miller-water-reflections.png)

![TON 618 volumetric disk and narrow outflow](assets/screenshots/ton-618-volume.png)

Galaxy spirals now use genuinely translucent gaps between arms and softer outer halos. **Hoag's Object** is available through **F3** with its observed Hubble blue ring and yellow nucleus; search **Hoag**, **Haog**, or **PGC 54559**, then choose **Go to**. [Asset changes, catalogue data and credits](docs/GALAXY_TRANSPARENCY_AND_HOAG.md).

![Hoag's Object — native DX12 engine capture, NASA/Hubble image](assets/screenshots/hoags-object.png)

Star generation now streams repeatable, density-weighted spatial cells throughout all existing galaxies. The old dense Solar-neighbourhood sphere is removed; the camera loads local stars according to magnitude and fades them before cell boundaries. Stars and galaxies have separate magnitude controls. **M32 / NGC 221**, Andromeda's compact companion, is available through F3; the distant procedural galaxies are searchable as **Field galaxy 1–256**. [Generation, controls, validation and limits](docs/SEEDED_STAR_STREAMING.md).

Optical flares now belong to the nearest system's visible emitters, including separate centres for multiple stars. Navigation guides no longer cover a subpixel Sun or cause its flare to jump to a distant catalogue star. [Flare ownership, overlay separation and validation](docs/SYSTEM_FLARE_OWNERSHIP.md).

Approaching Andromeda now uses bounded, cached star lookups instead of repeatedly traversing distant catalogue populations. Star counts and rendering quality are retained. [Performance measurements and correctness checks](docs/ANDROMEDA_PERFORMANCE.md).

Andromeda and the other external galaxies now blend from their distant images into cached spatial light volumes as you approach. Diffuse galactic light remains visible inside the disk, with independent caches for nearby companions and lighter previews during fast travel. [Transition and validation details](docs/GALAXY_INTERIOR_TRANSITION.md).

Planet weather includes cloud fronts, rain, snow, thunderstorms, wind-driven waves, and environmental audio. Eligible magnetic planets have auroras at both poles. On Miller's Planet, low-angle atmospheric haze softens Gargantua's disk and its ocean reflection in both renderers. [Weather, auroras, exposure and model assumptions](docs/PLANET_WEATHER_AND_ACCRETION.md)

Endurance now has twelve beveled equipment modules, radiator panels, open connecting braces, engine pods and a docking spine, modelled from the supplied Sketchfab preview. [Exterior model notes](docs/ENDURANCE_MODEL.md).

Distant Gargantua now uses consistent HDR disk/glow grading and native disk metering. Auto Exposure keeps the disk bright and recovers after turning away. [Distant rendering and exposure recovery](docs/DISTANT_GARGANTUA_EXPOSURE.md).

## Planet surfaces and wildlife

Explore Earth's mapped mountains and ocean trenches, sandy and rocky shores, wind-driven surf, and landmarks lit at night. Generated worlds have layered mountains, ridges, and foothills. Grass, seagrass and kelp bend under passing hulls, wildlife, players and loose objects. They stay bent for just over half a second after contact and recover over the next 1.45 seconds. [Earth map credits](assets/earth/CREDITS.md)

Look for family groups of land mammals on dry ground outside cities. Young animals grow as the simulation clock advances. [Compare five species at three growth stages](docs/models/MammalGrowth.png) or [browse all 20 species](docs/MODELS.md#ground-wildlife).

Up close, individual tufts follow the animal’s coat, wind and movement. A smaller set of simulated guides drives the visible fur. Distant animals use the underlying coat material. Hybrid companions move their heads, paws, wings or fins as they travel, and the mammal hybrids share the fur simulation.

Gulls, swallows, and geese flock over eligible worlds. In oceans with multicellular life, fish form schools, sharks hunt them, and dolphins sometimes leap above the water. In Earth's warm shallows, look for sea turtles, blue tangs, clownfish, and pennant bannerfish among the seagrass and kelp. The Bahamas are a good place to dive. Land with **L** and press **Space** to advance time. **F** dives and **R** rises at the same speed as horizontal movement.

Underwater, moving sunlight casts rippled patterns across the seabed. Look toward the surface to see light shafts and drifting particles, or use **K** to light the way on deeper dives.

The Moon uses NASA's LROC surface mosaic and LOLA elevation data. Its fixed orbit and synchronous rotation approximate how the near side faces Earth. [Lunar data and credits](assets/moon/CREDITS.md)

### Companions

Each player can have one companion. In Astronaut mode, hold **Tab**, search for `baby` and select **Human baby boy** or **Human baby girl**. Click or press **Enter** to adopt the NPC. **Ctrl+V** cycles your own player model and leaves the companion unchanged.

To start incubation, use an adult astronaut, aim at wildlife with empty hands and press **N**. The scanner reaches adult land mammals within 3 metres, marine animals within 12 metres and birds within 180 metres. Suited astronauts tap their wrist display. In civilian clothes, they frame the sample with both hands. The pod closes to confirm the scan.

After **60 real seconds**, the pod opens on your HUD and a [young hybrid](docs/models/HybridCompanions.png) appears in your carrier. It grows up over **30 in-game minutes**. Press **N** on foot to check status or **Shift+N** on dry ground to cancel incubation or release your companion.

Hold **F** while carrying your companion or facing them nearby. Scroll to a command and left-click to confirm. Release **F** or right-click to cancel. **Pick up**, **Set down**, **Follow** and **Stay** work on the surface and aboard ships. When carrying a companion aboard, look down and hold **F**, or hold **Shift+F** to prioritize companion controls.

On the surface, **Find food** looks for fallen mammals and **Hunt** targets live adult wild mammals. A carried companion rides in a mount on any surface vehicle you drive, including another player's, and returns to your suit when you exit.

### Player interactions

On dry ground or the same ship deck, face a standing player within **2.5 metres** and hold **F**. Scroll and left-click **Hold hands**, **Kiss** or **Procreate**. The other player has **12 seconds** to hold **F** and choose **Accept** or **Decline**. While holding hands, the requester leads and the other player walks alongside. Either player can hold **F** to **Let go** or **Stop**. **Kiss** and **Procreate** require two adult avatars. Completing **Procreate** gives the requester a human baby if their companion slot is free.

## Playable astronaut

Press **Ctrl+Alt+V** or choose **Player > Astronaut Mode** to enter or leave your suit. You can start an EVA in deep space without selecting a planet or star. **V** switches cameras. **Player > Leave astronaut or flight controls** also returns you to free camera. If the menu is hidden, press **Esc** and move the pointer to the top edge.

On Earth, look for snow above the tree line, terraced sandstone, glacial lakes and sloping cave mouths.

In solo play you can dig on dry ground on any landable planet or moon. Search **Tab** for **Mining laser gun**, equip it, aim at rock or soil and hold **left mouse**. Each shot cuts a rounded opening within 12 m. Aim slightly downward to dig a ramp, then aim ahead to tunnel under a roof. Trees and grass disappear where their roots lose support.

Excavations stay on their own world until you close the game. Each site supports up to 64 nearby cuts, with 4,096 total across all worlds. You can't dig aboard ships or in station hubs. Water, city areas and race circuits are protected. Multiplayer uses the natural terrain and caves without solo edits.

While you're in the suit, free-camera shortcuts such as **G**, **L** and **Shift+R** won't move you away from your character. Ship controls still work at the helm.

### Appearance and outfits

Open **Player > Appearance** or press **I** in Astronaut mode and select **Appearance** beside **Inventory**. Choose the male or female adult model under **Body**. Drag the preview to rotate it. Switch between **Face close-up** and **Full body** to check facial details without a helmet and see how clothes fit.

| Tab | What you can change |
| --- | --- |
| **Body** | Set adult height from **4′11″ to 6′11″** in one-inch steps. Start with Neutral, Ectomorph, Mesomorph, Endomorph, Defined, Athletic, Broad or Fuller. Adjust muscle density, body fat, chest and breast size, shoulder and hip width, thigh and calf shape, and waist profile. Switching presets leaves height, skin tone, face and outfits intact. |
| **Face** | Choose from 12 starting shapes, including Heart, Round, Diamond, Broad, Long oval and Sculpted. Adjust cheekbones, nose bridge, eye roundness and jaw projection independently. You can also edit the brows, nose, lips, eye height, spacing and lashes. |
| **Hair & makeup** | Set skin tone, [hairstyle](#visiting-the-concourse), hair and eye colour, and makeup. Choose stubble, a moustache, a goatee or a short or full beard. Combine freckles, beauty marks, blemishes or vitiligo with brow, cheek or chin scars. |
| **Motion** | Choose Balanced, Relaxed, Confident, Energetic, Reserved or Feminine. Preview your walk, run, jump, crouch or sneak. Use **Pause** to inspect a pose from different angles. |

| Body · Athletic preset | Motion · Confident run |
| :---: | :---: |
| [![Full-body preview with the Athletic preset and nine body sliders](docs/models/appearance-body.png)](docs/models/appearance-body.png) | [![The same character mid-stride with Confident and Run selected](docs/models/appearance-motion.png)](docs/models/appearance-motion.png) |

**Species** is available under **Body** and **Hair & makeup**. Choose Human, Vampire, Fairy, Elf, Genie, Succubus, Orc, Merfolk or Sylvan. Try **Full body** in clothes to see wings, horns or antlers. Projections tuck away under pressure gear. You can choose skin tone, undertone, facial features and hairstyle independently.

#### Clothes and space suits

Try **Flight jacket** with **Cargo pants** and the **Black / ivory** palette. Add pilot goggles or a cat ear band under headwear. For a brighter look, pair **Cascade curls** with **Peach rose**, or try **Ginger** with a high pony braid.

On foot, wind moves loose hair and skirt hems. Rain darkens fabric and rinses away dirt. Footsteps on wet grass, gravel and sand splash mud onto the lower legs. Snow builds up on helmets, shoulders and exposed hair, then melts into damp fabric. Water affects only the submerged part of the outfit. Turn down gore to hide blood while keeping weather effects.

Movement and landings produce soft tissue motion under civilian clothes. Body fat and muscle settings affect the amount of movement. The fitted pressure suit keeps its rigid shell.

Nearby mammals, birds, marine animals and companion creatures have motion that follows their gait and acceleration. Fur roots follow the surface, while rigid equipment stays attached.

Bruises appear on exposed skin after an injury and fade with healing. Appearance presets save permanent details such as scars. The health system tracks bruises separately.

Each look keeps two outfits that share one **Palette**. Picking a garment or accessory switches the preview to **Clothes**. Picking a suit or armor switches it to **Space suit**. Use **Active outfit** to choose which set to wear before pressing **Apply**.

To eat or drink in a space suit, raise your visor with **Alt+V** in a pressurized area. Lowering it interrupts a serving. You can still pick up and stow provisions with the visor closed. If you close it while a paid station order is on the way, return to the counter with the visor raised to collect it.

To sleep, switch **Active outfit** to **Clothes** and press **Apply**. Raising the visor alone still leaves the suit on. When exactly two players sleep on the same shared bed, they turn toward each other and settle into a cuddle. The remaining sleeper relaxes back when the other gets up.

- **Clothes & Accessories** pairs shirts, jackets and uniforms with pants or skirts. A flared or wrap dress replaces the shirt. Finish the look with headwear and an accessory such as aviators, a pendant or a comms headset.
- **Rose**, **Noir**, **Bikini**, **Leotard** and **G-string** apply matching sets to either adult civilian model. Mix a brassiere or bikini top with briefs, bikini bottoms or a G-string. The leotard includes a matching lower half. Choose stockings and heels separately under **Hosiery** and **Footwear**. Automatic footwear gives swim outfits bare feet when stockings are off. In the Render Engine sandbox, press **X** to cycle through the sets.
- **Armor** offers Classic, Polar survey, Solar rescue and Deep orbit suits. Wear one on its own or add Recon, Vanguard or Bastion armor. Wearing a space suit reduces cold exposure. The armor styles are cosmetic and leave purchased gear and inventory unchanged.

| Clothes & Accessories · Sailor blouse and pleated skirt | Armor · Solar rescue suit with Vanguard armor |
| :---: | :---: |
| [![Off-duty outfit with a sailor blouse, pleated skirt and gold chain](docs/models/appearance-wardrobe.png)](docs/models/appearance-wardrobe.png) | [![Orange Solar rescue suit with Vanguard armor and a gold visor](docs/models/appearance-armor.png)](docs/models/appearance-armor.png) |

#### Characters in motion

In **Motion**, choose **Walk** or **Run** and drag the preview to a side view. Switch between everyday clothes and a space suit to compare the arm swing and stride. The [helmet stays seated on the collar](docs/models/visor-collar-clearance.png) while you look around freely.

Try **Feminine** on either adult model. The catwalk brings each step toward the centreline as the hips sway and the shoulders turn. The run keeps the upright posture with a quicker arm swing and less sway.

**Walk · Olive uniform and boots**

[![Five poses show the heel landing, weight shifting forward and the trailing boot lifting during a walk](docs/models/civilian-walk.png)](docs/models/civilian-walk.png)

**Run · Red shirt and sneakers**

[![Five poses show a runner in a red shirt swinging her arms and lifting her knees through a stride](docs/models/civilian-run.png)](docs/models/civilian-run.png)

#### Save, wear and share a look

- **Save** writes the preview and both outfits to the selected slot, replacing any look there. **Load** lets you try a saved look before wearing it.
- **Apply** or **Enter** equips the preview and makes it visible to other players. **Revert** returns the preview to your equipped look. **Esc** or **I** closes the editor without applying pending edits.
- To share a design, paste `%APPDATA%\Smoonthy\Appearances` into File Explorer and send the matching file, such as `Look-3.xml`. To import one, copy it into that folder under an unused name from `Look-1.xml` through `Look-24.xml`, then select that slot and choose **Load**.

The game restores your last applied look from `Active.xml` at startup. Saved designs exclude health and temporary changes from meals.

### Crew health

Press **H** in Astronaut mode. Switch between front and back views and select a region to check for blunt trauma, punctures, internal bleeding, fractures or missing limbs. The panel also tracks blood volume, bone density, fatigue, alcohol effects and mobility. A medical bed in the Hub treats injuries.

Hold **Tab** and search by name for a consumable. Pick it up, then use the primary action or hold **F** for actions. Adult crew can use coagulant for bleeding, trauma gel for tissue damage, a stimulant for shock or fatigue, and an antidote to clear drug and alcohol effects. Morphine temporarily reduces pain. Repeated use can lead to a blackout or a fatal overdose. Beer, wine, champagne and whiskey have different strengths. The suit shows impairment, pain, toxicity and oxygen loss. All effects and recovery times are fictional game mechanics.

An impact can stun you or knock you unconscious. During a blackout the camera stays with your character and **H** remains available. After death, **X** cannot revive you. Use **.** and **,** to change the world speed and watch the remains age. Temperature, moisture and pressure affect the rate. Only the host can change shared time. Use **Ctrl+Alt+V** when you want to leave the body and return to free camera. The body stays in the current session. Toggling astronaut mode back on starts a new life.

Adult characters gain energy from food and drinks. Large meals temporarily change waist size, and a sustained surplus gradually changes body fat. Running, swimming and completing squats use energy and build conditioning. Cold exposure depends on shelter, clothing, wind, wetness, exertion and body fat. These are game mechanics. Your health records stay local.

### Exploring on foot

Choose **Planetorium → Solar System**, press **F3** and travel to a planet. Land with **L** before entering your suit to explore the surface. In space, entering your suit starts a spacewalk at the camera position. The suit starts with a tangential velocity for a circular orbit around the local body, or around the host star in deep space.

For the separate [Endurance mission](docs/ENDURANCE_MODEL.md) in Gargantua, choose **Navigation > Endurance exterior**, enter **Player > Astronaut Mode** and walk to the marked hatch. Press **F** to board. Stand at the forward console, hold **F** and click **Flight control**. See the [model gallery and collision notes](docs/MODELS.md) for side, top and studio views.

Press **M** for the suit’s orbital map. **Alt+M** switches between the nearest world and the system. The plot predicts an unpowered coast. Thrust, drag and changes in gravity can alter the path.

Open **Settings > Keybinds**, select an action and press the new key or shortcut. If a swap is available, **Enter** confirms it. **Esc** cancels. Bindings are saved for your next session.

| Action | Controls |
| --- | --- |
| Walk, run or jump | Move with **WASD**, hold **Shift** to run and press **Space** or **J** to jump. |
| Crouch or sneak | On foot, hold **Ctrl** to crouch or the **grave accent** key to sneak. Change these controls under **Settings > Keybinds**. |
| Flight pack | Wear a space suit and press **C** on foot. In free fall and zero gravity, thrust with **WASD**, **Space** and **Ctrl**. Turn with the mouse and roll with **Q/R** inside or **Q/E** outside. The pack brakes fast descents automatically. Removing the suit disables the pack and preserves your momentum. |
| EVA gas | The lower-right gauge estimates gas flow in kg/s and total kilograms used this EVA from translational thrust and braking. Coasting uses no gas. The reading does not limit flight time. |
| Magnetic boots | In low gravity, approach the hull slowly. Hold **Backspace** to match its speed, then press **C** to switch off the pack. The boots turn toward the hull and lock within reach. Use **WASD** to walk and **Shift** to run. Press **Space** or **J** to push off, or **C** to fly again. |
| Match hull motion | With the pack on, hold **Backspace** within 150 m of a ship’s centre. The pack brakes relative to the nearest hull, including its rotation. Hold **Shift** for more thrust. |
| Switch views | Press **V** to switch between the helmet view and a cinematic camera that pulls back as you run. The view also switches while swimming. |
| Look around | Right-click to toggle mouse look. Scroll to change the third-person camera distance. The camera pulls in around obstacles, switches to helmet view in tight spaces and returns to your chosen distance when clear. |
| Helmet visor | Press **Alt+V** or choose **Player > Raise helmet visor** to lift or lower the glass. Other players see the change. It leaves your helmet lights and camera view alone. |
| Flashlight | Press **K** to toggle the free-camera flashlight or your helmet lights. Use the View menu to adjust brightness, reach and beam behaviour. Other players can see the beam and the lit helmet lenses. |
| Ragdoll | On dry ground or on foot aboard a ship, including Endurance, press **X** to go limp. Hitting a surface at **20 km/h or faster** also triggers a ragdoll. Only the relative speed into the surface counts. Press **X** to recover. You fall when the deck supports your weight and drift during weightlessness. During a carry, **X** sets the player down. |
| Damage | Hits can reduce the health of suits, wildlife, surface vehicles and ship hulls. When your suit reaches zero HP, press **X** to get back up. Destroyed ships explode and scatter fading debris. Removing a ship with **Z** stays quiet. |
| Decompression | An unsealed visor or civilian clothing exposes you to pressure loss outside in vacuum. **Alt+V** operates the visor. Check the pressure warning and get a seal or return to shelter before losing consciousness. An impact can also injure a suited pilot. |
| Swim and dive | Walk into deeper water to start swimming. Use **WASD** to swim, **Ctrl** to dive, **Space** or **R** to rise and **Shift** to swim faster. Look around freely while swimming. At the surface, your head and shoulders rise above the water. |
| Find interactions | Hold **F** for a helmet view with a cursor, even in EVA. Aim at a nearby player, prop, vehicle or door. Scroll and left-click an action. Release **F** to restore your camera. |
| Interact with gear | Aim at your equipment within reach and hold **F** to open its interaction menu. Scroll to **Pick up** and left-click, or release **F** to cancel. Tap **F** to pick up or stow gear. On a planet, **E** picks up or drops it. |
| Equipped gear | Hold **right mouse** for the close-up view on supported props. Release to return to your previous camera and zoom. Running lowers the prop. **Esc** releases the mouse. |
| Customize gear | Search **Tab** for `#attachment` and choose an item to add it to your pouch. With compatible gear in hand, press **N**. Click a row or scroll and press **Enter** to install or remove a part. Click **On/Off** or press **Space** on a selected effect to change its power without removing it. **N** or **Esc** closes the panel. |
| Suit inventory | Press **I** to open the suit panel. The **Inventory** tab shows your live credit and token balances at the bottom right. Click a mount or backpack pocket to swap with your hand. Drag between slots to move an item, or drag outside to drop it. Right-click to cancel a drag or close the panel. |
| [Appearance and outfits](#appearance-and-outfits) | Press **I** and select **Appearance**, **Clothes & Accessories** or **Armor**. Press **Enter** to wear the preview. |
| Cycle player models | On foot, press **Ctrl+V** to cycle through Man, Woman, Baby boy, Baby girl and Aurora. This shortcut leaves your saved looks unchanged. |
| Gear shortcuts | Use **1–6** to store, retrieve or swap mounted gear. **Q** tries a compatible mount first and then a free backpack pocket. |
| Leave astronaut mode | Choose **Player > Leave astronaut or flight controls**. |

Under **Tab > Equipment**, search `#blaster` for Prism, Nova and Echo. Each has a distinct sound, as do Pulse, Arc, Heritage, Nightfall, Ridge and Vector. Search `#magazine` for the three matching energy magazines. They are collectible accessories. Search `#burst` for the Shock, Cling and Flashbang props. Flashbang produces a brief screen effect and leaves health unchanged.

Large equipment rides on the chest and backpack (**1–2**). Mineral samples and energy magazines fit on the hips (**3–4**). Keycards, the sheathed utility knife and burst props fit on the thighs (**5–6**). Gear stays on your suit for the current session. To [request ship access](docs/SERVER_SETUP.md#board-and-fly-a-shared-ship), hold or wear a keycard and press **Shift+E** at the reader. The large [airlock touchscreen](docs/MODELS.md#airlocks-and-card-readers) controls the doors and crew ramp independently. [Handheld prop animations](docs/models/VisorMotion.gif) are cosmetic.

You can pick up your gear on land, in water, on station concourses, aboard ships where you have clearance and during free-flight EVA. To try it on land, hold **Tab**, type `#pickup` and press **Enter**.

The backpack has eight private pockets for the current session. Each holds one pickup, including its installed attachments. Retrieve a packed keycard before using a reader. Portable imports can only be carried by hand.

Search **Tab > Equipment** for `#food` or `#drink` to spawn a serving. Hold **F** near it and choose **Eat**, **Drink** or **Stow**. With a serving in hand you can also press **I** and click **Eat** or **Drink**. The station kiosks still offer their timed movement bonuses.

Under **Tab > Equipment**, search for **Ship catalogue** or **book**. Spawn it on a clear surface and hold **F** to select **Read catalogue**. If it’s in your hand, left-click or choose **Read** in the inventory. The book has 33 spreads covering 32 ships, including both Zenith finishes. Each spread pairs exterior and interior photos with operating notes. Press **1** for the exterior, **2** to cycle through the interior photos and **B** for a blueprint with a cutaway, plan and side view. Click the right or left page, scroll or press the arrow keys to turn a page. Press **Esc** or right-click to close the book and return to your previous view. Press **Q** to put it in your backpack.

While reading, press **Tab** to open the fleet index. Search by name or role, filter by manufacturer or size, and sort by name or value. Credits show what an undamaged hull sells for. Click a card or press **Enter** to open its spread.

Hold **F** with gear in hand to **Stow** it, **Drop** it or open your **Suit inventory**. At a hatch or console, choose **Held equipment** from the interaction menu. **Place** sets it down ahead of you on level terrain. On a deck or in EVA, aim the preview and click to confirm placement. Tap **F** to drop a portable import.

Try jumping on Earth and the Moon to compare airtime. Local gravity also affects traction and stride. Each boot plants independently on slopes and rocks. The astronaut swings both arms in step and bends at the knees on landing. As the water deepens, wading gives way to alternating arm strokes and kicks.

![An astronaut running on Mars](assets/screenshots/astronaut-run.png)

### Import a prop

Drop an OBJ, FBX or ZIP onto the game window. Each imported prop can have up to **100,000 triangles**. Click **Handling**, **Animation** and **Size** to cycle the options. Press **Enter** to confirm or **Esc** to cancel. **Model viewer** opens the standalone preview without publishing.

On a direct server, confirming shares the processed prop with everyone in the session. Offline imports stay in the current game. On dry ground, hold **Tab**, search for `#custom` and press **Enter** to spawn. See [sharing custom props](docs/SERVER_SETUP.md#share-custom-props) for file limits and handling options.

## Explorer ships

Hold **Tab** to browse the [spawn menu](docs/MODELS.md#fleet-catalog) and release it to close. Click the search box or start typing to keep the menu open after release. Press **Tab** or **Esc** to close it. Left-click a thumbnail to spawn immediately. Click its star to add or remove a favourite.

For a solo trip from a hangar, try the **Wren** snub tender. The **Petrel** scout can take four passengers on an FTL flight. The **Manta** miner carries up to 24,000 kg of ore. The **Sundiver** carries 8,000 kg and four passengers between star systems. Search for **prospecting** to find it. For a larger crew, the **Breakwater** has a drive-on vehicle deck and the **Zenith** has a command bridge above its promenade. Search **Onyx** for the Zenith in satin black with graphite contours and cyan running lights.

For interstellar travel, open **Tab > Spacecraft** and search for **Kestrel** to fly a single-seat interceptor or **Solstice** to pilot a 240 m passenger liner. Solstice has 24 seats along the deck-two promenade. Search **escort** for **Vigil**, a six-person ship with a separate gunner station and four jump seats. Try **Peregrine** for rescue flights, **Albatross** for surveys or **Halcyon** for a capital ship with twin arched foils. [Compare sizes and cabin photos](docs/MODELS.md#fleet-catalog).

Search **botanical** for **Nacre**. The glazed roof lights two plant bays between the four passenger seats. At the helm, **FIELD** shows local gravity in Earth g. Watch **DENSITY** fall as you climb until the panel reads **VACUUM**.

Search **Cirrus** for a single-seat weather research ship. Walk past the wind tunnel and the probe rack to reach the helm. With weather on, fly below 16 km to read headwind or tailwind and the side the crosswind comes from. The arrow shows the direction of drift.

Search **Ibex** for a two-seat terrain survey lander. Descend below **2 km** and keep the hull within **15°** of level. The four dots on the lidar display mark the landing feet, with the nose at the top. **GAP** is the smallest clearance under a foot. **ROUGH** warns of at least 35 cm of height variation. Check for rocks and obstacles yourself, even when the terrain reads **LEVEL**.

Search **Sirocco** for a single-seat reentry research plane. Above **900 m/s** in atmosphere, the entry director shows dynamic pressure (**Q**), heating and remaining coating on the face taking the most airflow. Follow the yaw and pitch cues to centre the dot. With a fresh shield, aim for a **45°** angle of attack. As the nose or belly wears, the target moves to favour the better-protected surface. Slow down when **BRAKE** appears, even if the dot is centred.

On the powered flight deck, the left screen shows main and lift output. The centre screen shows the horizon, speed and altitude relative to the planet’s mean radius. The right screen shows heading and climb rate. Look around the cockpit as you turn to see the instruments stay aligned with the ship.

Search **Kite** for a two-seat rescue snub. In multiplayer flight, its **EVA** display points to the nearest astronaut floating outside within 2 km. The distances are measured from the rear hatch. Match velocity before opening the hatch, then have the passenger board and press **E** at the jump seat.

Search **Lyra** for a single-seat Solenne tourer. Open the stern hatch from beside the ship. The door folds down and extends into a ramp. Follow the aisle to the helm for manual docking or interstellar travel.

In chase view (**V**), watch the wingtips as you bank through cloud. Condensation follows your path and dissipates behind you. During high-speed atmospheric entry, surfaces facing the airflow glow and leave a hot wake. Both effects work while coasting with the engines off. The visuals use local air density, speed relative to the air and an estimate of cloud moisture. As you slow down, the glow fades. Prolonged heating burns the outer coating. The scorch marks stay with that ship when you land or hand the controls to another pilot. Coating loss does not reduce structural health.

Search **ocean** for **Kingfisher**. At 20 km above the surface or lower, the helm charts water depth directly below the ship and every 250 m along the nose bearing out to 2 km. The left dot is your position. Amber dots mark depths under 10 m, including dry ground. Point straight up or down for a single reading. This chart samples the mapped seabed and ignores passing waves.

**Kingfisher** and **Nacre** can dive. Close the ramp and hatch, undock and descend gently onto water. Hold **Ctrl** to dive and **Space** to rise. Release the controls to hover. You can pitch down to look through the curved windows while cruising level. **DEPTH** measures how far the hull centre is below the surface. **BED GAP** shows the distance left under the landing gear. Press **L** to settle on the seabed, then **Space** to lift off. Surface before opening the hatch.

Search **radio** for the **Longwave** observatory. Board through the aft ramp and ride the lift to the observation lounge. The two dishes face upward. At the powered helm, roll and pitch the ship to centre the dot on the circular display. Its top tick points toward the bow. The display turns green within three degrees of alignment.

**LIGHT S** gives the geometric light travel time to the system centre in seconds. **PORT LEAD** or **STBD LEAD** shows which dish receives the wavefront first and the difference in nanoseconds. **OCCULTED** means the body you are orbiting blocks the signal.

Search **racer** for **Shrike**. In solo flight, seal the cabin, power up and undock. Climb above 248 km on Earth or 38 km over an airless body. Point into open space and press **I** at the helm to place five gates. The course coasts with your initial orbit. Cross the first green ring to start the clock. The dashed cyan ring previews the next turn. Press **I** to cancel or, after a miss or finish, to set a fresh course.

For the first run, press **C** to select inertial flight and use the mouse wheel to reduce power. Accelerate briefly with **W**. Use **A/D** and **Space/Ctrl** to line up with each opening. Start countering sideways drift before you reach the centre of a ring.

Each player can spawn up to **10 ships on the ground** and **3 in space**. These limits apply when deploying ships. Ships already flying can still land. In orbit, right-click a ship to preview its position, then left-click to place it or right-click to cancel. Ships you deploy during EVA inherit your velocity.

Under **Props**, search for **casino** to place a **Slot Machine**, **Blackjack Table**, or **Poker Table**. Each one works on dry ground or a clear ship deck. Meridian, Vespera, Zenith, Solstice and Halcyon also have games in their sky lounges. Walk up and hold **F** to play. At a card table, have everyone join before clicking **Deal**.

Practice is free. Solo five-card draw includes a house opponent. In multiplayer, players can also use 10 in-game credits per hand or spin. Up to four people can play cards together. In poker, click up to three cards to replace them. Leaving the table during a hand forfeits your stake.

Search **#dock** under **Spacecraft** to find all 32 ship designs and the Zenith Onyx finish. Any pair can [dock](docs/MODELS.md#docking). Match velocity and hold **F** at the helm. Choose **Manual dock** (**Alt+D**) to fly the approach yourself. Carriers, Ranger, Endurance, Borealis, Manta, Sundiver, Nacre, Kingfisher and the luxury yachts also offer **Auto dock** (**Alt+Shift+D**). For ships with different owners, respond to the popup with **Alt+Y** or **Alt+N**, or hold **F** at the receiving ship’s interior door panel.

Once docked, hold **Y** to leave the helm. Walk through the rear passage into the next cabin. For a vertical connection, walk aft onto the centre of the floor hatch or out to the end of the adjoining ramp. The lift picks you up automatically. Use **Undock** or **Alt+D** at either helm once the passage is clear.

To fly together, hold **F** at either helm and choose **Docked pair** on the centre display. A different owner must approve this separately with **Alt+Y** or decline with **Alt+N**. The pilot’s engines move both ships, so a heavier partner means slower acceleration. Choose **Own ship** to release shared flight and coast together while each helm manages its own systems.

Thrust away from the pair’s shared centre of mass produces torque, so a sideways burn can turn both ships. Press **C** at either helm to switch that ship between assisted and inertial flight. In assisted flight, each powered ship can spend its own fuel to counter unwanted rotation. With both ships in inertial flight, the pair keeps spinning when you release the controls.

While standing on dry ground, right-click a thumbnail to preview a hologram. Look where you want to place it, then left-click to confirm. Right-click or press **Esc** to cancel.

You can place **props** on clear deck space inside a ship where you have [clearance](docs/SERVER_SETUP.md#board-and-fly-a-shared-ship). Hold **Tab** and left-click for a nearby spot or right-click to aim at the deck. You can place multiple props without using ship slots. Cabin gravity affects loose props. Objects placed in Endurance's ring fasten to the rotating floor and stay attached when the centrifuge stops. **Shift+M** packs one of your props when you're aboard that ship.

Type **FTL** to find ships equipped for interstellar travel. **P** deploys an Explorer. Its cabin has four passenger seats, an arched ceiling and flush wall handles. The pilot looks out through a wraparound windscreen. **Z** undoes your most recent remaining spawn across vehicles, loose props and deck items. Press it again to work backwards. Occupied ships and items already packed into inventory are protected.

1. On level ground, press **P** to spawn the ship ahead of you. Your astronaut keeps the current first-person or third-person view. If the ground is too steep, face a flatter patch and try again. During EVA, a new ship appears ahead of you with your current velocity. Fly to the hatch to board. Spawning another ship from the helm leaves you at your current controls.
2. Approach the rear hatch and press **E** to open the doors and extend the ramp. For separate controls, face the keypad, hold **F** and click **Open doors** or **Enable ramp**. Wait for the ramp to extend before walking up the centre with **WASD**.
3. Walk or float up to the pilot chair at the front of the lower flight deck. Press **E** or hold **F** and choose **Sit at helm**. Your astronaut takes the handles, turns the chair into the aisle, sits and swivels back to the controls. Once seated, hold **F** and click **Flight control** on the centre display. You can press **E** to stand up before taking control.
4. Hold **F** and click **Flight ready** on the left display, or press **Alt+R** or **U**. Wait for the doors to seal and the ramp to retract, then hold **Space** to lift off. Release it to hover in assisted flight.
5. Right-click to toggle mouse steering. **V** switches between cockpit and chase views. Hold **F** to use the cockpit displays from either view. Use the left display to change flight mode. On the centre display, click **Retract gear** or **Extend gear** to operate the landing gear. **Shift+G** does the same while piloting. Gear retracts at liftoff. Landing assist extends it below 30 m unless you override it.

6. While holding **F** at the helm, use the **Planet** and **System** tabs to see orbit status, speed and the predicted trajectory. The system view uses a logarithmic distance scale. When a ship is bound to a planet, the map labels the planet’s path around its star. Drag the plot to rotate it. Look around with the right mouse button or **Alt** while choosing controls.
7. To land manually, press **N** for approach mode. The ship slows to a maximum of 30 m/s, disables boost and softens the descent near the ground. Hold **Ctrl** to descend. For automatic landing, press **L**.
8. Once grounded, press **U** to power down. Hold **Y** for just over half a second or hold **F** and click **Exit seat** to stand up. At the rear hatch, hold **F** and choose **Open doors**, then repeat with **Enable ramp**. Walk clear of the ramp and press **P** to continue on foot. The ship stays parked.

Press **E** on a marked elevator pad to change decks. Use **WASD** to move on the platform. Walk off or press **Space** while moving to hop off beside an open landing. On Meridian, Vespera, Zenith, Solstice and Halcyon, ride the crew lift, then walk aft to the gold pad for the [captain’s chair and side consoles on the upper bridge](#inside-the-solenne-yachts). On Endurance, the amber pad leads through the hub to the [rotating crew quarters](docs/MODELS.md#endurance-crew-quarters). Return at the amber bay.

Magnetic boots work at **0.5 g or less** and in orbital free fall. They can grip a ship parked on Mars or the Moon. Earth's surface gravity keeps them off. Crossing the edge of an atmosphere alone has no effect.

**Boarding from EVA.** Keep the pack on and face the closed hatch. Press **E** to open it, or hold **F** to operate the doors and crew ramp separately. Away from a closed door, **Q** and **E** roll your suit. On carriers, hold **F** at the stern and select **Lower stern ramp** or **Raise stern ramp**. Stand beside a hinge or beyond the ramp’s reach.

**Ship collisions.** Match velocities before approaching another ship. Both hulls take damage when the speed into the contact exceeds 4 m/s. The lighter hull takes a larger share.

**Artificial gravity starts off on every spacecraft.** A parked ship rests in local gravity. In orbit, the ship and crew fall together. The cabin simulation accounts for the nearest planet or moon’s gravity gradient, thrust, drag and rotation. Press **C** to fly or switch the pack off near the deck to engage your boots. At the helm, hold **F** and choose **Enable gravity**.

Endurance’s centrifuge takes eight seconds to spin up from rest to 1 g at the rim or coast back to a stop. Its gravity switch and **Alt+C** in the ring or aboard a docked Ranger control the same drive. The docking collar stays stationary.

As a crew member, move the mouse to look around during cabin interactions, including while sitting down, lying in bed, or waiting at the helm. **V** switches views. If the cursor is visible, right-click to resume mouse look. While piloting or riding in a surface vehicle, hold either **Alt** key to look around without steering. Release **Alt** to recenter.

To release control in flight, hold **Y** or press **Shift+V**. The ship continues flying. Use **V** to switch views while walking. To fly again from the lower deck, sit in the pilot chair, hold **F** and click **Flight control**.

| Boarding ramp | Cockpit controls |
| --- | --- |
| ![Rear hatch open and boarding ramp deployed](assets/screenshots/player-ship-ramp.png) | ![Interactive cockpit displays](assets/screenshots/player-ship-console-controls.png) |

### Modular space stations

Hold **Tab** and select **Stations** in free orbit, during a spacewalk or aboard an undocked ship in space. The **Space station hub** is 720 m across with a walkable public concourse and 12 ports for ships or other station parts. The **Habitat module**, **Solar array** and **Research lab** are exterior extensions with a port at either end.

1. Aim into open space and left-click the hub to deploy it. Right-click a thumbnail instead to preview a hologram. Left-click to confirm, or right-click or press **Esc** to cancel.
2. Aim at a free port when placing another part to attach it. Aim into open space to place it separately.
3. In free orbit or on a spacewalk, look at a hub or module you own and press **Alt+D**. This releases an attached part or connects a loose part to the closest free port within **1,200 m**.
4. Approach a free berth from outside the station. Within **180 m** and **12 m/s** relative speed, press **Alt+D** at the helm. The ship aligns with the moving berth and slows for the final approach. Press **Alt+D** again to cancel during approach or release the clamps once docked.

Each player can deploy up to **13 station parts**. They share the **20 vehicle slots** with ships and surface vehicles and have a separate limit from the three ships in space.

#### Visiting the concourse

Approach the tower or a docking arm in EVA. Hold **Backspace** to match velocity and press **Alt+E** to enter at 12 m/s or less relative to the station. From a docked ship, hold **Y** to leave the helm and walk through the rear crew airlock. Step into the lift and let the doors cycle, then walk out onto the concourse. Return through your numbered port. The lift also works through connected station modules. Press **F**, **E** or **Y** at the airlock or on the docking pad to walk to the lift and ride it automatically. Use **WASD** to take over at any point.

The Hub starts with gravity enabled. Press **Space** to jump or hold **Tab** to place props on clear deck space. Between the shops and the ports you'll find four bedrooms, four medical wards and four crew lounges. Use **E** or hold **F** at a bed, medical cot, seat or water dispenser. Stay on a cot for three seconds to clean your suit, or rest in a bed for three seconds to get a 90-second stride boost. Move or press **E** to stand up.

| Shipyard catalogue | Suit preview with the visor open |
| :---: | :---: |
| [![The shipyard lists the Explorer, Ranger and Aurelia yacht with their prices](docs/models/station-dealer.png)](docs/models/station-dealer.png) | [![An astronaut in an orange pressure suit with the visor open in the changing pod](docs/models/station-hair-female-helmet.png)](docs/models/station-hair-female-helmet.png) |

Walk up to a counter and press **F**. Use **W/S** or the arrow keys to browse, **Enter** to confirm and **Esc** to leave.

| Counter | Service |
| --- | --- |
| Shipyard | Buy an Explorer, Ranger or Aurelia yacht. The station checks funds, fleet space and berth clearance before charging you. Follow the port number, direction and distance to your ship. |
| Galley and drinks | A hot meal increases stride speed for five minutes. An electrolyte drink adds a three-minute speed boost. |
| Boutique, livery, helmets and armour | Press **V** to preview the highlighted item on your suit before buying. Try gold trim, coloured panels and brighter helmet lights. Scout gear improves mobility. Heavy armour cushions EVA impacts and slows your stride. |
| Changing pod and lockers | Highlight **Male** or **Female** and press **V** twice for a full-body preview. Use **A/D** to turn the model, **W/S** to compare the two fits and **Enter** to apply. You can also raise or lower the visor without swapping your helmet. Refit owned pieces for free during the session. |
| Service | Calibrate your EVA pack for ten minutes of stronger velocity matching. |
| Market and navigation | Check your account, sell an eligible held item if the server permits it, or set directions to any numbered port. |

At the Hub changing pod, highlight **Male** or **Female** and press **H** to preview hairstyles without a helmet. Use **W/S** to browse, **A/D** to turn, **Enter** to equip the model and cut, and **Esc** to return. Each model remembers its last applied hairstyle separately.

| Textured curls | Twin braids |
| :---: | :---: |
| [![Male astronaut previewing textured curls in the changing pod](docs/models/station-hair-male-2.png)](docs/models/station-hair-male-2.png) | [![Female astronaut previewing twin braids in the changing pod](docs/models/station-hair-female-3.png)](docs/models/station-hair-female-3.png) |

| Model | Hairstyles |
| --- | --- |
| Male | Short crop, side part, textured curls, swept back, coil fade, cornrows, curtain waves, textured crest, side sweep, nape braid, feather crop |
| Female | Classic bun, loose bob, high ponytail, twin braids, coil halo, braided crown, long waves, twin puffs, cascade curls, high pony braid, wave pixie |

In a portable changing pod, press **E** to preview, **Left/Right** to switch models, **Up/Down** to change hair and **E** to equip. Helmets tuck longer hair inside. Multiplayer peers share the selected cut and simulate the strands locally.

Follow the gold lights to your numbered berth. Walk into the doors or press **F**, **E** or **Y** on the pad to board a docked ship you have permission to enter. **E** at a berth without a connected ship leads outside. **Alt+E** on a pad always requests EVA. Multiplayer visitors can use the concourse without receiving control of the station. Everyone in a session needs the updated network build.

#### Station command

Walk through an open gate onto the circular flower lift in the middle of the concourse. It stops at **01 Concourse**, **02 Garden promenade** and **03 Command** before returning via the garden. Stay aboard for Command or walk off while the gates are open. On 03, the smaller elevator on the east side takes you to the **Crown** observation deck and back.

On 03, use **F** or **E** at either **Traffic** or **Defense**. Both desks show ships in the same orbital frame, including visitors and docked ships. Incoming ships appear first. The radar faces Port 01 and shows ships beyond pulse range along the rim. **W/S** or **Up/Down** selects a ship. **Esc** leaves the desk.

The hub owner can select a free-flying ship within 10 km, press **Enter** to flag it as hostile and press **Y** within five seconds to confirm. This replaces the previous target. The nearest gun tracks the ship and fires automatically from 400 m to 2.5 km when the firing line is clear. Fire continues after you leave the desk. Press **Backspace** at either desk to cancel the order.

Multiplayer protects your own ships, fleet allies and docked ships. In solo play you can practice on your own unoccupied ships. **A destroyed ship is removed from your fleet.**

### Flight controls

While piloting, press **V** for cockpit view. Every powered ship projects flight instruments in front of the pilot. Hold **F** to use the three cockpit displays.

| Display | Controls |
| --- | --- |
| Left · Systems | Power on the ground, flight mode in the air, gravity, grip style and ship naming for the owner |
| Centre · Flight | Take control, stand up, toggle landing gear, land automatically or use [FTL](#assisted-interstellar-flight) on equipped ships. While docked, choose **Own ship** or **Docked pair**. |
| Right · Access | Doors, ramp, ship markers and [docking](docs/MODELS.md#docking) |

Hold **F** and use the left display to switch between analogue and holographic grips. Keep **F** held and drag the amber grip to move or the cyan grip to steer. Release the mouse to centre the grip.

To name your ship, hold **F** at the helm and click **Rename ship**. Type up to 32 UTF-8 bytes, then press **Enter** to save or **Esc** to cancel. Press **Delete** followed by **Enter** to restore the model name. Each ship keeps its name when you park it or let someone else pilot it. Only the owner can rename it.

While piloting, scroll **up** for more manual thrust or **down** for less. Each notch changes the setting by five percentage points, from 0% to 100%. The lower-right gauge shows the setting in cockpit and chase views. Boost uses the same percentage of boosted power. At 0%, you can still brake and use automatic flight. **Alt+wheel** adjusts chase distance or the assisted cockpit speed limit.

Press **C** to switch between assisted and inertial flight. Assist reserves thrust for gravity support and braking. In inertial flight you can turn independently while coasting under gravity and drag. Astronaut mode locks free-camera speed. On foot, the wheel still adjusts third-person camera distance.

| Keys | Assisted flight | Inertial flight |
| --- | --- | --- |
| **W / S** | Fly forward / backward | Thrust forward / backward |
| **A / D** | Strafe left / right | Strafe left / right |
| **Space / Ctrl** | Lift / descend, aligned to local gravity on approach | Thrust up / down relative to the ship |
| **Shift** | Hold with thrust to boost | Hold with thrust to boost |
| **Q / E** | Roll left / right | Roll left / right |
| **Backspace** | Brake | Brake while held |

### Targeting and practice in Vesper, Kestrel and Vigil

On **Vigil**, leave the pilot at the helm and take the seat with the amber monitor between the two starboard jump seats. Stand close and press **E**. With ship power on, aim the roof camera with the mouse and fire with **J** or captured left click. The gun cuts out if either wing blocks the shot. Raise your aim to clear it. **V** switches between the sight and cabin. **E** returns you to the aisle.

The flight display identifies the hull, range, closing speed and remaining hull strength. Positive closing speed means the gap is shrinking. A green **ON TARGET** indication means the firing solution intersects the selected ship.

The [Vesper fighter](docs/MODELS.md#vesper-fighter), **Kestrel** interceptor and **Vigil** escort track the ship closest to your reticle. Press **T** to pin that ship as you turn. Press **T** again to resume scanning. When both ships are flying, aim at the lead circle to account for the target’s motion. Hold **J** to fire paired pulses, or hold the **left mouse button** with the cursor captured.

In solo play, hold **Tab** at the powered helm and choose **Practice ship**. On the ground this places a stationary Explorer ahead. In flight a practice Vesper makes attack passes and breaks away. Its return fire is harmless. Select **Practice ship** again to restart.

### Assisted interstellar flight

The following ships have a fictional faster-than-light drive.

- **Explorer**, **Petrel**, **Peregrine**, **Albatross**, **Cirrus**, **Ibex**, **Sirocco**, **Nacre**, **Kingfisher** and **Sundiver**
- **Lyra**, **Kestrel**, **Vigil**, **Ranger** and **Endurance**
- **Wayfarer**, **Breakwater**, **Longwave**, **Aurelia** and **Nocturne**
- **Meridian**, **Vespera**, **Zenith** (both finishes), **Solstice** and **Halcyon**

The ship accelerates, cruises and brakes along a continuous route while the destination loads in the background. Travel time depends on distance, drive thrust and loaded mass.

1. Power up your own ship, seal the doors and lift off. On worlds with an atmosphere, climb to **240 km** or higher. Use **C** to return to assisted flight if you are drifting. Clear the cargo deck and have each guest take a passenger seat before ignition.
2. While piloting, hold **F** and click **FTL** on the centre display. Keep **F** held while you use the arrows to browse planets, moons and the Saturn wormhole. Click a destination to preview fuel remaining. Release **F** to cancel or click **Burn** to launch.
3. A burn costs **200 kg** within a system or **800 kg** between systems. The ship spends the fuel once at ignition. **V** switches between cockpit and chase view.
4. Once the tunnel appears, the pilot can hold **Y** to leave the controls and passengers can press **E** to stand. Walk with **WASD** and look out of the windows. The ship stays sealed and can arrive while you're still on foot.
5. To resume piloting, sit at the helm with **E** and use **F → Flight control**, or use the flight console on a yacht. The pilot can press **Esc** to drop out without a refund. **WASD** also drops out while you're at the controls.

You can also select a destination in **F3**. Choose **Go to** or press **G** to align for free, then press **G** again to engage FTL. **Ctrl+G** engages immediately.

For the wormhole route, select **Saturn** or **Saturn Kerr Wormhole** in **F3**, even from Earth. FTL brings you to rest 20 km from the entrance. Follow the **Saturn wormhole** marker and fly forward with **W**. It shows the distance to the entrance and moves to the edge of the screen when you look away. **Ctrl+M** toggles markers in cockpit and chase views.

When you select a star, the ship approaches the first solid world available. Selecting the Sun takes you to Earth and selecting Gargantua takes you to Miller's Planet. The drive disengages above the destination with zero relative velocity. Use **O** for orbit or **L** for landing. In multiplayer, the host verifies the ship and destination before accepting the transfer.

From either mode, **L** starts a landing, **O** climbs to a safe orbit or circularizes at your current altitude, and **X** starts a powered escape. Repeat the key or apply manual thrust to cancel. Switching back to assist with **C** at altitude preserves a safe orbit and starts insertion if the orbit would intersect the atmosphere or terrain. **Shift** boosts thrust while you steer. Flight continues at normal speed while the world clock is paused.

The flight overlay shows speed, altitude, local escape speed and remaining fuel. The cockpit displays have interactive controls with static gauge artwork. Hovering, braking and changing course all use propellant. The drive has fictional thrust and exhaust speed. The two-body flight model includes atmospheric drag and the parent body's gravity. It ignores planetary spin forces and the gravity of other bodies. **Unbound** means you are moving outward at or above local escape speed.

For interstellar travel, select a destination with **F3** and choose **Go to**. This dismisses your ship.

## Multiplayer

Use the same build on each computer. A **player host** can play with up to seven guests (eight people total) and uses **< / >** to choose 1×, 60× or 1,000×. The world clock runs continuously while any guest is connected. A **dedicated server** runs in real time without a graphics window. It reserves the host slot, leaving room for seven players.

By default, the host verifies mined ore for [market sales](docs/SERVER_SETUP.md#market-and-moderators). Only hosts and moderators can grant credits or tokens. You can also sell spawned items and empty ships in solo play and on servers started with `--host --sandbox-market` or `--server --sandbox-market`. Reserve that option for trusted private sessions because players can repeatedly spawn and sell free assets.

### Host or join from the menu

1. Open **Planetorium** on each computer. Choose **Multiplayer → Host LAN / direct IP** on the host. Reopen the panel with **Multiplayer → Server Management → Server addresses**.
2. For LAN or shared VPN play, copy the matching local address. For another network, wait for the [router check](docs/SERVER_SETUP.md#share-an-internet-address), select **Find IP**, then **Copy**. Share the full `IPv4:port` privately.
3. Guests choose **Multiplayer → Join by IP**, paste the address and press **Enter**. **Join IP address from clipboard** also accepts `IPv4:port`. The title changes from **Connecting...** to **Online** when connected.
4. Press **Ctrl+J** to meet the next explorer. Guests can leave with **Multiplayer → Disconnect**. The host can end the session with **Multiplayer → Server Management → Stop server**.

### Start a server from PowerShell

Run the command for your role from the repository root. These examples use the signed OpenGL release. For DX12, substitute `.\build\current\bin\Render-Engine-DX12.exe`. For an unsigned local build, use `build\staged\bin` on every machine. Player hosts and joining clients start in the Solar System.

**Host and play** on one computer.

```powershell
.\build\current\bin\Render-Engine.exe --host
```

**Run a dedicated server** in its own terminal. Wait for the listening message and keep the terminal open. Press **Ctrl+C** to stop it.

```powershell
.\build\current\bin\Render-Engine.exe --server
```

**Join either host** from another computer. Replace the example with the host's IPv4 address. To play on the dedicated server's computer, open a second terminal and use `127.0.0.1`.

```powershell
.\build\current\bin\Render-Engine.exe --join 192.168.1.10:27840
```

Use direct IP only on trusted networks. It provides no account authentication or encryption.

- **Stuck on Connecting...** — Check the address, available player slots and the host firewall. Allow **UDP 27840** for game updates and **TCP 27840** for chat. If movement works but chat does not, check TCP.
- **Port already in use** - Append `--port 27841` to the host or server command and share the updated address. A bare IPv4 address defaults to 27840 unless the guest specifies `--port`.
- **Test locally** — Run `.\build\current\bin\Render-Engine.exe --multiplayer-check` to check both hosting modes with two local clients.

### Meet players and chat

Nearby players see your astronaut's movements, ship, hatch and ramp. Free cameras are invisible. To make yourself visible on the ground, choose **Player > Astronaut Mode** from the surface camera. The host synchronizes nearby bird flocks, fish schools and shark hunts, including the drifting fish after a catch. Dolphins and turtles follow the shared clock. World edits stay local.

In LAN and direct IP games, press **Enter** to open chat, then **Enter** to send or **Esc** to cancel. Each message can contain up to 256 bytes of UTF-8.

| Chat command | What it does |
| --- | --- |
| `/name Red Dune` | Choose a unique display name for this session. Names can include spaces and Unicode and have a 24-character limit. |
| `/players` | List connected players by number and see who leads a fleet. |
| `/fleet` | List your fleet leader, members and each player's live ship count. Your first ship starts your own fleet unless you already belong to one. |
| `/fleet join Nova` or `/fleet join 2` | Join a leader by name or player number. Your ships come with you. Ownership, keycards and pilot rights stay unchanged. |
| `/fleet leave` | Leave with your ships. Owners return to individual fleets. Players without ships become unaffiliated. |
| `/p Hold position` or `/party Hold position` | Send only to members of your current fleet. **Shift+Enter** opens the same channel directly. |
| `/weather rain` | The in-game host can set local weather within 20 km. Use `clear`, `rain`, `snow`, `thunderstorm` or `blizzard`. Use `/weather auto` to restore the forecast. |
| `/weather Randomized` or `/weather Live` | Choose simulated weather or current Open-Meteo conditions near Earth. In solo play, press **/** to start a command. |
| `/weather aurora Randomized` | Also accepts `Off`, `Half`, `Full` and `Live`. Both Live modes require **Allow internet for weather and auroras this session** under **Settings → Performance → Weather** or **Aurora**. [Data sources and controls](docs/PLANET_WEATHER_AND_ACCRETION.md#weather-and-aurora-controls) |
| `/balance` | Check your credits and tokens for this session. |
| `/market` | Show sale commands and ore prices. Open [Multiplayer > Market](docs/SERVER_SETUP.md#market-and-moderators) to see your ships and available sales. |
| `/addcurrency credits Red Dune 500` | Give Red Dune 500 credits. Only the host and moderators can grant credits or tokens. The host assigns roles under **Multiplayer > Server Management > Add Moderators**. |
| `/tp Red Dune` | Meet another explorer when both players are off their ships, even across systems. Names ignore case. You can also use `/tp 2` or `/tp Player 2`. |
| `/help` | Show the command list. |
| `//tp 2` | Send the literal message `/tp 2`. Start any message with `//` to send a leading slash. |

In free camera, **Ctrl+J** starts a flight to the other player's system. Press **Ctrl+J** again on arrival to meet them, or use `/tp` for an immediate transfer. On foot, you can use `/tp` to meet another player on the same planet. Both players must be off their ships. Anyone can board through open doors. [Request access](docs/SERVER_SETUP.md#board-and-fly-a-shared-ship) to use seats, amenities and ship controls. While two ships are docked, their owners have access to each other's ship.

![Two explorers using multiplayer chat on Mars](assets/screenshots/astronaut-multiplayer-chat.png)

### Rescue a crewmate

On the surface or aboard the same spawned ship, face a fallen player within 2.5 metres. Hold **F** and choose **Carry on back** or **Carry over shoulder**. You can walk up an open ramp together. Either player can press **X** to end the carry. The fallen player then presses **X** to stand.

![Four views of an astronaut carrying a crewmate across their shoulders, supporting a wrist and a shin](docs/models/ShoulderCarry.png)

On Endurance you can go limp, but another player cannot carry you. At the helm of a spawned ship, **X** starts a powered escape. [More about boarding and rescue](docs/SERVER_SETUP.md#landing-and-astronaut-rescue).

### Steam friends

Steam invites require a Steamworks build and a configured Steam App ID. Set the MSBuild property `SteamworksRoot` to the SDK's `sdk` directory. Launch through Steam with the overlay enabled, choose **Multiplayer → Host Steam friends** or use `--steam-host`, then choose **Invite Steam friends**. Use **Ctrl+J** to meet. Steam-only sessions do not support text chat or slash commands. Standard builds work without Steam.

## Startup laboratories

The app opens at a main menu. Choose **Planetorium** for either **Solar System - 1:1 scale** or the **Gargantua system**. Choose **Quantum Simulation** for 38 selectable examples: infinite-well states and superpositions, harmonic-oscillator states, coherent and squeezed states, free packets, 3D hydrogen orbitals, spin states, Bell states, and numerical tunneling/scattering experiments.

**F10** returns to the main menu. A world with connected players keeps running. **F2** toggles orbital trajectories, **F3** opens the object finder; **Shift+F3** searches nearby systems within a chosen radius; **F1** opens the parent/satellite overview and **Shift+F2** toggles object information, **F4** browses all star systems, and **Shift+F4** browses only the current system's planets and other bodies. **Home** shows the overview. A single browser click selects without moving or aiming the camera. Select a body in the right-hand list and press **G**, double-click it, or click **Go to selection**. In free flight, **Shift+F / T** follows its position; **Shift+R** follows position and rotation. **Shift+L** faces the selected planet, or the nearest planet when no planet is selected. Following changes show a small fading notification. Both astronomical scenes use physical AU distances, double-precision camera coordinates and camera-relative rendering. Gargantua uses 100 million solar masses; Miller has Earth's radius. Its wider 23.7 AU orbit is an illustrative Schwarzschild layout, not the film's near-horizon Kerr orbit.

The Solar System preset includes the Sun, eight planets, selected moons and dwarf planets, Halley's Comet, and representative asteroid and Kuiper belt populations. Orbits use fixed J2000 Keplerian elements. Solar System time can advance by seconds, minutes, hours, days, 30-day months, or Julian years per real second. Quantum examples use separate time controls. **Ctrl+R** restarts the selected state, and **Home** frames it.

See [the detailed changes and reasons](docs/SIMULATION_CHANGES.md) for every changed component, equations, sources, accuracy boundaries, and validation instructions.

The interface uses a shared dark theme with clear selection/focus states, collapsible browsers and a compact Play/Pause plus Local/World clock area. [UI changes and reasons](docs/UI_POLISH_2026-11-12.md).

Click a visible star while mouse capture is released to select it, including background stars seen from the Solar System. Press **G** to visit its seeded system. The catalogue now contains **2,000,000 deterministic stellar locations**, with planets generated on demand and inactive systems dormant. Additional stars are searchable as **Procedural star N** through F3; Shift+F3 finds nearby systems. [Zoom, magnitude, performance and every change](docs/ZOOM_AND_MILLION_SYSTEMS_2026-11-12.md).

## New navigation and sky features

The **Saturn Kerr Wormhole** is a fictional rotating throat orbiting Saturn. Find it with **F3** and fly through to the Gargantua system. [Original optical model](docs/SATURN_WORMHOLE_2026-11-12.md) · [Wormhole traversal](docs/PAIRED_WORMHOLES.md)

![Theoretical Saturn Kerr-like wormhole, native engine capture](assets/screenshots/saturn-kerr-wormhole.png)

**F3** finds named stars, planets, moons, spacecraft, representative asteroids, galaxies, black holes and nebulae. A single click selects; **Go to** travels. **Shift+F3** searches for nearby systems in the background. Enter a radius in light-years and select **Search** to replace a pending request. **F1** browses the modeled parent/satellite hierarchy; **Back** ascends. Existing F4 side browsers remain available.

Visit **Sagittarius A***, **TON 618**, the three generated galactic cores, **Orion / M42**, **Helix**, **Crab**, or **Veil** using the finder. TON 618's disk/outflow is an original reference-inspired illustration; its uncertain mass and cosmological distance assumptions are documented. Earth clouds blend from a distant shell to a local volume. Stellar corona PNGs supplement the existing prominences, including eclipses.

[Every navigation and Milky Way change, with reasons](docs/MILKY_WAY_AND_NAVIGATION_2026-11-12.md) · [Optics, clouds, corona, magnitude and menu changes](docs/OPTICS_CLOUDS_CORONA_2026-11-12.md) · [Core/nebula sources and limits](docs/CORES_AND_NEBULAE_2026-11-12.md). [Validation results](docs/VALIDATION_2026-11-12_UNIVERSE_UI.md).

![Jupiter and its modeled satellites](assets/screenshots/ui-jupiter-satellites.png)

![Original stellar-corona eclipse](assets/screenshots/solar-eclipse-corona.png)

![TON 618 illustrative local quasar view, auto exposure](assets/screenshots/ton-618-auto.png)


## Controls

Move the free cursor to the top edge of the viewport to reveal the menu in windowed or fullscreen mode. Press **Esc** to release mouse look. Click a tab, then use the mouse or arrow keys and **Enter**. Scroll longer menus with the wheel. Move away to hide the bar.

**F11** toggles fullscreen. Press it again to restore the previous window size and position.

**F5 / View > Object editor** opens a compact, modeless editor for the selected object. Select Gargantua to adjust signed spin with a live slider, a numeric value, ±0.01 buttons or Reset. Numeric edits apply with Enter/Apply; slider arrows change spin by 0.0001. The supported range is -0.98…+0.98. Horizon and disk-inner-orbit distances update alongside it. Other object types are read-only. Editing does not move the camera or restart the simulation.

- **Mouse wheel** changes flight speed gradually by 15% per notch; fractional wheel input is preserved. Scroll down to slow down. Physical flight speeds display in m/s, km/s, c, AU/s and ly/s. **Ctrl+wheel** adjusts the stellar magnitude limit by 0.20; larger values admit fainter stars.
- Tap **Space** or use **Play / Pause** to start and pause playback. Entering Astronaut mode or connecting with another player starts the world clock and disables pause. **Space** jumps on solid ground. In zero gravity, enable your flight pack with **C** and hold **Space** to rise or **Ctrl** to descend. You can pause again when you are both out of Astronaut mode and playing alone. The application starts paused. The disk, ocean waves, planet rotation, and orbits share the playback clock.
- **< / >** (comma / period) changes the world speed. Astronaut mode and player-hosted multiplayer allow 1×, 60× and 1,000×. Only the host changes shared speed. Solo camera mode also offers hours, days, 30-day months or Julian years per real second. Use day/month rates to watch the physically scaled Mann transfer. The title distinguishes camera-local elapsed time from distant/world coordinate time.
- **Black hole / Model** switches the legacy scenes and resets the view.
- **Miller flyby** moves close to the ocean planet and follows its orbital translation. You can fly around it while following.
- **Navigation > Endurance exterior** moves close to the ring-shaped spacecraft and follows it. **B** starts its prograde booster manually. **Ctrl+R** restores the initial transfer, onboard clock, docked Rangers and fuel at the current playback time.
- **F8** cycles Endurance interior, Ranger 1 interior, Ranger 2 interior and free flight. These views also have entries under **Navigation**. Mouse-look stays upright within the cabin. **Shift+L** can face a planet from the seat. Object-follow, rotation-follow, free-flight translation and roll are disabled while seated. **Home** leaves the cockpit for the overview. Interiors are original simplified geometry with open windows and instrument panels, not film-accurate scanned models.
- **Home view** or **Home** returns to a scene overview and exits planet-follow mode.
- **Right mouse button** toggles mouse-look capture. Hold **Shift + right mouse button** and move the mouse forward or backward to zoom up to **20x**; **middle mouse button** resets zoom. Zoom increases the effective magnitude limit (base 7.00 becomes 13.51 at 20x), revealing fainter stars; reset restores the manual base. A compact readout near the top shows zoom, field of view and magnitude for one second. **Esc** releases the cursor for the on-screen controls. Changing window focus also releases it.
- **WASD** moves forward, backward, and sideways. **Q / E** rolls the free-flight camera left or right. Hold **Space / Ctrl** to ascend or descend. **R / F** also works in free camera. **Left Shift** gives a temporary 5× speed boost. Grounded cameras retain their gravity-aligned upright orientation; use **L** to lift off before rolling.
- **[ / ]** or **Slower / Faster** halves or doubles flight speed. The title shows the selected speed. Camera speed operates independently of playback time.
- **F1** opens the hierarchy overview. Click to select, **Open satellites** or double-click to browse moons, and **Back** to ascend to the parent system. **Shift+F1** retains the wireframe toggle. **F9** opens the separate controls panel.
- **N / New terrain** changes legacy procedural detail. Miller remains ocean-only; Mann uses folded ice and Edmunds uses rocky desert relief. Regular generated systems retain their catalogue seeds.
- **L / Land / lift off** places the free camera above the selected/nearest solid planet's terrain or sea surface, or releases it back into flight. The physical observer envelope uses Hubble's 13.2 m length and 4.2 m diameter, with conservative 6.6 m center clearance. Movement and mouse-look remain available. The surface rotates and orbits under the observer. Miller flyby approaches near the day/night boundary; a wide lens helps show the giant black-hole shadow from the surface.
- Choose **Player > Astronaut Mode** to [enter your suit](#playable-astronaut). **V** switches cameras. **Shift+V** releases the helm. **P** spawns your [explorer ship](#explorer-ships) or ends boarding once you walk clear of the ramp. While piloting, **L** starts a landing.
- **Left-click** with the cursor released to select an object. Click empty space to clear the selection pointer and stop following the object. The camera stays in place.
- **G / Go to selection** flies to the selected object, including planets in your current system. The camera accelerates, cruises and slows for arrival while distant systems load in the background. Travel works while the simulation is paused. **Esc** or manual movement stops the flight in place. Choose a new destination and press **G** to change course. For a surface destination, the camera curves around the planet before descending. Free camera control resumes on arrival.
- **H / Gravity** toggles the observer's plunge, including while world playback is paused. Mouse-look remains available during horizon crossing. **Home** resets the view. [Observer model](docs/KERR_OBSERVER_2026-11-12.md) · [Black-hole interiors](docs/BLACK_HOLE_INTERIORS_AND_NATURE.md)
- **F6 / Photon view** toggles illustrative photon packets. Gold packets originate in the accretion disk, cyan packets originate at the spacecraft, and a green point marks a detector fixed at the camera position when enabled. Fly sideways to inspect the streams. Toggle off and on to reposition the detector. Packet motion pauses with playback.

The title distinguishes **World** playback time from **Local** observer time. The local clock applies approximate gravitational and velocity time-dilation factors. **Light age** reports how far into the spacecraft's simulated past the received image looks.

The legacy model-viewer cube rotates with playback. Dropped OBJ and FBX models keep their original transforms and open the model viewer.

`WindowManager::GetSimulationTime()` returns elapsed playback time in seconds as a `double`. A simulation scene can use this value to animate its state or pass it to a shader. A numerical solver can use it as the target time for fixed-size integration steps.

## Black-hole scene

The scene contains a Gargantua-inspired black hole, an accretion disk, five companion stars, Miller's ocean world, Mann's frozen world, Edmunds' desert world, Endurance with two Rangers, and the shared galaxy catalogue. Planet/star paths use separate Keplerian elements. Endurance and detached Rangers instead integrate force/geodesic equations. Earth and Saturn are available in the Solar System preset.

The fictional worlds use physical AU distances and Earth-scaled radii, with explicitly assumed properties: Miller is 1 Earth radius at 23.7 AU; Mann is 0.9 Earth radii on a 50–650 AU eccentric orbit; Edmunds is 1.05 Earth radii with a 1,200 AU semimajor axis. These are model choices, not a recovered canonical film ephemeris. Miller is tidally oriented toward Gargantua and retains water over its entire surface. Its small ripples do not simulate the film's giant tidal waves.

The GPU traces photon paths for gravitational lensing and applies frequency shifts to light from the disk. Adjust Gargantua's spin in the object editor and its electric charge under **Settings > Performance**. The renderer uses the Kerr–Newman model when charge is applied. [Cartesian Kerr-Schild geodesics](https://arxiv.org/abs/1706.07062) · [Interstellar's renderer](https://authors.library.caltech.edu/records/njdcq-95891)

### Model assumptions

- Endurance starts roughly 100 km above Mann on an injected inbound transfer targeting eight horizon radii. Double-precision RK4 steps integrate exterior timelike Schwarzschild motion and a prograde proper-acceleration controller. It starts the burn inside 1.4 times the target periapsis and consumes 20 onboard engine-hours at an assumed 30 m/s². The 180-day regression reaches a roughly 15.84 AU periapsis and an unbound outbound trajectory. The initial injection is prescribed; launch, Mann's gravity, rocket mass loss, Kerr energy extraction and full engine engineering are unmodeled.
- Fuel and the onboard clock advance in proper time. When fuel is exhausted, both Rangers release from the rotating docking positions with opposite small separation impulses, then integrate separate ballistic trajectories. Separation is a fuel event, not a timed animation. The default experiment does not force either Ranger to fall into the horizon.
- The ring diameter is approximately 50 m. Attitude guidance keeps its axis radial and spins it in onboard proper time; full torque dynamics are unmodeled. Historical states and received-light delay drive the visible craft and Rangers. Nearby propagation uses the local Schwarzschild metric; radial propagation uses the exterior logarithmic delay; general paths retain an approximate direct-path delay and screen-space lensing. This is not a complete finite-body null-geodesic/Kerr solver. An eight-horizon flyby does not freeze visibly: near-stationary, increasingly dim/red images occur much closer to the horizon.
- Kerr spin currently affects GPU light propagation. Endurance/Ranger dynamics retain Schwarzschild approximations; the H free-fall camera now uses a central Kerr geodesic. This mixed model is not a complete Kerr vehicle simulation. The Gargantua name describes the visual inspiration.
- Orbital motion uses independent Newtonian test-particle ellipses around a fixed central mass. Gargantua has 100 million solar masses, a 1.974 AU Schwarzschild horizon, and an Earth-radius Miller analogue at 12 horizon radii. Other planet/star properties remain synthetic. AU and physical seconds replace the original demonstration units.
- World time records playback coordinate time; Local records estimated camera proper time. The film's extreme years-per-hour ratio and near-horizon Kerr vehicle orbit are not implemented by the new Kerr light pass.
- The camera samples the local static observer frame at its position. Flight speed controls navigation. Velocity-dependent observer aberration and Doppler effects apply to disk rays. The light integrator also remaps the complete source scene, including galaxy images, using a static sky cube for directions outside the camera image. Finite-body warping is a depth-aware screen-space approximation.
- Photon integration has a finite step budget. The orbiting bodies and background stars use rasterization, and compositing their depth against the lensed disk is approximate.
- Ocean waves, foam, and reflections use procedural visual approximations. Film-scale tidal waves and ocean fluid dynamics remain future work.
- Emission uses a three-wavelength Planck-spectrum display approximation. Catalogue star temperatures and luminosities match their generated metadata. Exposure is adjustable; HDR and pure exposure are available. Lens-dependent source glare is an illustrative optical model, not measured flare calibration.

### CPU and GPU work

The GPU handles photon integration, disk appearance, redshift, Doppler effects, stellar colors/plasma, terrain detail, atmospheric scattering, ring particles, exposure and rasterization. The CPU updates the active system's cached orbital positions, nearby craft/Ranger states and clocks, camera navigation and draw submission. Distant catalogue stars have no per-frame orbital solver or plasma simulation. Lower magnitude limits reduce star rasterization; cached galaxy/nebula radiative transfer updates after translation, rather than on camera rotation.

Galaxies and nebulae now use **adaptive moving/stationary quality**. Significant camera translation renders a filtered 1024×512 / 48-step preview. After 0.25 seconds without significant motion, a 2048×1024 / 192-step rebuild fades in, then returns to cache reuse. The trigger estimates visible parallax using actual movement, FOV and proximity; setting a high flight speed while remaining still does not lower quality. Stars, planets and UI keep their existing quality. [Every change, its reason, SpaceEngine reference and validation](docs/ADAPTIVE_VOLUME_QUALITY.md).

| Travelling preview | Settled refinement |
| --- | --- |
| ![Moving galactic preview](assets/screenshots/milky-way-moving-preview.png) | ![Settled galactic detail](assets/screenshots/milky-way-stationary-refined.png) |

## Deterministic galaxies and proximity detail

World seed **618** defines **2,000,000 generated stellar locations in four bounded galaxies**: a Milky Way sample and three distant spiral/barred/elliptical groups. The original 16,000 entries retain their identities. The Sun and Gargantua companions remain additional objects. Galaxy positions, orientation, size and system keys are repeatable. Every generated star lies inside its owning galaxy's boundary. Positions are cached once; GPU magnitude filtering and spatial batches control visibility. Detailed planets load on demand. This remains a finite sample, not a complete real survey or infinite streaming universe.

A spatial k-d tree handles nearest-star and nearby-radius queries without allocating a hash cell for every star. Approaching within 3 AU activates that star's seeded system without changing world camera coordinates. Revisiting regenerates the same planets. Resolved bodies render only inside the system's detail range (at least 20 AU, extended for outer planets). Distant stars remain static GPU points with temperature/luminosity metadata and high/low coordinates. Spatial batches and a GPU magnitude estimate reject faint points; picking uses the same limit. The display PSF is artistic, not calibrated passband photometry. Inactive systems have no per-frame orbital integration. The regression records zero planet-orbit evaluations outside the active system's detail range.

## Planet surfaces and atmospheres

Solar System planets use spacecraft imagery where available, including Mercury, Mars, and Saturn. Each giant planet has its own cloud appearance and layered clouds during descent. Generated systems vary in terrain, atmospheric density, and surface liquids. [Mercury imagery](assets/mercury/CREDITS.md) · [Mars imagery and elevation](assets/mars/CREDITS.md) · [Saturn imagery and rings](assets/saturn/CREDITS.md)

On Mars, center a nearby rock and zoom to **2×** or more to inspect its major oxides by weight. Rock locations are procedural. The simulated compositions use [Spirit rover samples from Gusev Crater](https://agupubs.onlinelibrary.wiley.com/doi/full/10.1029/2007JE002970).

Atmospheric scattering varies with wavelength and light path. It colors low-angle sunlight and affects the sky, surface lighting, and ocean reflections.

Saturn has physically scaled D/C/B/A rings, a faint F ring, the Cassini Division and narrower gaps. Bands have varying optical depth, filtered fine structure, ice/dust colors, planet shadow and ring shadow on Saturn. Its axial tilt is 26.73°. Within 650 m of the ring plane, a bounded GPU patch displays small ice fragments; no individual distant particle or ring N-body system runs on the CPU. Ring dimensions and predominantly icy composition follow [NASA's ring fact sheet](https://nssdc.gsfc.nasa.gov/planetary/factsheet/satringfact.html) and [Cassini observations](https://science.nasa.gov/mission/cassini/science/rings/). The nearby patch is a co-moving visual approximation.

## Camera clocks and compact interface

Solar/generated-system camera clocks include the star's potential and the smoothly summed potentials of the planets, plus carried orbital/rotation motion when landed or following. Outside the H plunge, Gargantua uses its Schwarzschild clock factor with additional weak planetary potentials. No discrete nearest-planet clock switch occurs. Free-flight navigation is treated as position changes between local reference frames; superluminal navigation speed is not a physical spacecraft velocity. These approximate many-body clock contributions do not constitute a multi-body spacetime solution.

The top bar groups commands under **Scene**, **Time**, **Navigation**, **Player**, **View**, **Multiplayer** and **Settings**. Lens, exposure, stellar and weather controls are under **View**. The browser occupies at most 30% of the window. **Shift+F2** toggles information, **F4** or **Ctrl+F4** toggles the star-system browser, and **Shift+F4** toggles the current-system browser. **F3**, **Shift+F3** and **F1** open the dedicated navigation windows. The minimum window size is 900×640.

Run either launcher in `build/staged/bin/` for local changes or `build/current/bin/` for the signed release with `--render-check <output-directory>` for scene and UI checks. Run `tests/RunSimulationChecks.cmd` for CPU checks. Git ignores generated outputs. See the [validation record](docs/ZOOM_AND_MILLION_SYSTEMS_2026-11-12.md) and [DX12 migration notes](docs/DX12_MIGRATION.md).

Active play starts at **120 FPS**. **Settings > Performance** also offers **30 FPS**, **60 FPS** and **Unlimited**. Unlimited disables the frame cap and VSync during active rendering. Selecting a fixed rate restores VSync. The launcher, unfocused windows and cached idle views stay capped at 30 FPS.

**Graphics preset** sets the automatic resolution, black-hole ray budget and shadow detail. Changing presets returns the resolution slider to **Auto**.

| Preset | Cities and spacecraft | Black holes in motion | Ray steps | Shadows |
| --- | ---: | ---: | ---: | --- |
| Low | 50% | 50% | 96 | Low |
| Medium (default) | 60% | 50% | 160 | Medium |
| High | 80% | 75% | 160 | High |
| Ultra | 100% | 100% | 256 | High |

**Render resolution** runs from **0** (Auto) to **100%** (native). Auto keeps other scenes at native resolution and preserves at least 432 vertical pixels in cities and spacecraft when available. Values from 1 to 100 set each dimension of the 3D scene directly. Menus and the HUD stay at display resolution. The preset and slider are saved across sessions. DX12 ray tracing and DLSS take priority over manual scaling.

**Performance graph** shows the last ten seconds of FPS and frame time in milliseconds. When you join a server it also shows your round-trip network latency as **Ping**.

**Settings > Performance > Post-processing** saves five independent effects. Switch off **Enable post-processing** to bypass the group while keeping your individual choices. Menus and flight instruments are drawn after these effects.

| Effect | What to look for |
| --- | --- |
| Bloom in lighting volumes | Bright lights gain a soft halo within the ship or the local area around the player. The ship's volume follows the hull in chase view. This switch also controls scene bloom. |
| Depth of field | The lens focuses near the centre of the view. Nearby foreground detail softens when you look into the distance. |
| Chromatic aberration | A slight color separation appears towards the frame edges. |
| Screen-space ambient occlusion | Contact shading adds depth around seats and wall fittings. When DX12 ray tracing already shades those contacts, the renderer skips the screen-space pass. |
| Full-screen color correction | A gentle contrast curve and saturation adjustment apply to the whole local scene. |

Calibrated instrument views keep their lens model. **F7** remains the separate switch between HDR tone mapping and pure exposure.

Run either executable with `--location-performance-check --flight` for uncapped skyline, cockpit, chase and black-hole timings. Add `--sweep` to compare all four presets or `--loopback` to host a local camera client during the run. The log shows the median and range of nine 20-frame batches. Actual frame rates depend on hardware, display resolution, weather and streaming.

**Settings > Performance > Shadow** saves your choice across sessions. **Low** uses boot contact shadows and fewer cloud samples. **Medium** (default) adds a simplified astronaut silhouette. **High** follows the astronaut’s pose and uses more cloud samples.

On DX12, **Hardware ray tracing** forces **High** shadows, 100% black-hole resolution and a 256-step ray budget. It also keeps sky detail at full quality. Turning it off restores your previous shadow and shader settings. DLSS and the frame cap remain separate controls.

Run either executable with `--location-performance-check` for uncapped timings in New York City, San Francisco, TON 618, Gargantua and Miller's Planet. Each result is the median frame time across nine warmed batches of 20 frames. Compare runs at the same resolution, scene scale and city tile count. Add `--isolate` to measure the cost of cloud, disk and ocean effects separately.

Near the surface, a steady view can reuse sunlight through the clouds and the light gathered along unobstructed sky rays. The renderer refreshes portions of the cloud layer at full scene resolution and checks foreground depth every frame. Fast camera turns and time jumps switch back to tracing the current view. Use `--weather-check` to compare a fresh sunset on Miller’s Planet with the same view after the cloud layer has refreshed.

Black-hole resolution can be set to 50%, 75% or 100%. Paused stationary views reuse the last rendered scene. Inactive systems stay dormant. The engine caches catalogue stars and orbits, updates belt markers on demand, and culls subpixel bodies and atmospheres. OpenGL uses spatial resolution scaling. DX12 also offers experimental DLSS Super Resolution.

**Vision / Lens** contains Off, Subtle and Standard flare settings. A tiny GPU extraction pass detects compact lights and resolved stellar disks in the final lensed scene. Human vision has diffuse irregular glare; the lens profiles have distinct diffraction, halo size/color, and analytic aperture reflections. The telephoto has long clean rays without reflection ghosts. These shapes are illustrative, not measured lens-flare calibration. Reflections are simple optical shapes, not mirrored copies of galaxies or scene images. Three galaxy appearances use the original spiral and a new barred-spiral/elliptical atlas; see [asset provenance and generation prompts](assets/README.md).

**Reference glare on/off** in **Vision / Lens** adds the supplied reference's bright optical core, fine radial scatter, horizontal streak, broad rainbow side arcs, and soft reflection chain. It defaults on for camera-lens profiles; human vision retains its diffuse glare and Free camera retains no optical flare. This layer follows visible light sources and the lens center, with profile-dependent reflections. It does not replace the stellar plasma loops and eruptions.

**View > Vision / Lens** offers **Hubble WFC3 / UVIS**, **James Webb / NIRCam**, **Free camera**, and other viewing profiles. Telescope profiles use fixed exposure. Adjust EV to change the simulated exposure time.

Lens glare is composited after scene exposure and tone mapping. Changing flare strength, the reference-glare switch or lens profile cannot feed back into automatic exposure or darken the underlying scene. Glare still adds local light, and actual changes in visible scene brightness can still change automatic exposure. Trimmed stellar-surface samples keep exposure steady while the same star moves around the frame.

**View > Exposure / HDR > Black hole visibility assist** defaults on. In HDR it lifts dim disk detail near the black hole while keeping zero radiance black. In Pure Auto mode it meters the resolved luminous disk with a robust brightness percentile, allowing a small beamed core to clip instead of forcing the rest of the disk into darkness. This is a display/metering option; it does not change physical emission or feed lens glare into exposure. Switch it off for the previous tone curve and highlight protection.

## Stellar activity

Stars now have GPU-rendered prominence arcades, flowing plasma strands, bright active regions, dark spots, moving granulation, and limb darkening. This works on the Sun, generated system hosts, and resolved stars in Gargantua's scene. **Stellar activity** in the top menu has On, Off, and **Trigger eruption on visible stars**. Trigger also enables activity in the active scene. To inspect the Sun, use **Shift+F4**, select the Sun, and press **G**.

In solo camera mode, **Space** pauses or resumes the stellar effects with the rest of the simulation. **>** increases the time rate; 60x or 3600x makes the minute/hour-scale evolution easier to see. The inspection eruption starts immediately and fades over several simulated minutes. Reduce exposure for surface detail. Distant stars skip prominence geometry, and unchanged paused scenes retain the existing render cache.

The **Stellar activity** menu also selects **Warm stellar color** (default, artistic) or **Natural stellar color** (the original three-band spectrum). Warm mode gives Sun-like resolved surfaces a golden appearance while preserving the color range of cooler and hotter stars. It changes display shading, not stellar temperature or orbital physics. HDR now preserves highlight hue as exposure increases; pure exposure still clips channels normally. Choose a profile under **Vision / Lens** for optical flares; **Free camera** intentionally has none.

These are deterministic procedural plasma visuals with an enhanced emission-line-inspired palette. They do not solve magnetohydrodynamics, predict stellar activity, or apply radiation/CME forces to nearby objects. Temperature changes their appearance using a visual heuristic. See the [implementation changes and reasons](docs/SIMULATION_CHANGES.md).

## Current engine captures

See the latest DX12 captures of the [station in orbit](#in-13142-beta), the [flight displays](#render-gallery) and the [changing pod](#visiting-the-concourse). The views below show planetary surfaces and flight decks in OpenGL and DX12.

| Earth — low Sun through the atmosphere | Miller — ocean and Gargantua |
| --- | --- |
| ![Earth surface at low Sun](assets/screenshots/earth-surface.png) | ![Miller ocean surface](assets/screenshots/miller-surface.png) |

| Mann — frozen surface | Edmunds — rocky desert surface |
| --- | --- |
| ![Mann ice surface](assets/screenshots/mann-surface.png) | ![Edmunds rock surface](assets/screenshots/edmunds-surface.png) |

Saturn's ring system in the physical Solar preset:

![Saturn with its banded ice rings](assets/screenshots/saturn-rings.png)

Endurance and Ranger flight decks with a simulated orbital backdrop

| Endurance | Ranger |
| --- | --- |
| [![Endurance cockpit with overhead switches and a three-panel windshield](assets/screenshots/endurance-interior.png)](assets/screenshots/endurance-interior.png) | [![Ranger cockpit with a split windshield and orange-trimmed controls](assets/screenshots/ranger-interior.png)](assets/screenshots/ranger-interior.png) |

See [all refinement changes and reasons](docs/REFINEMENT_2026-11-11.md), [the earlier change log](docs/SIMULATION_CHANGES.md) and [DX12 migration status](docs/DX12_MIGRATION.md).

The [November 12 atmosphere and Moon fixes](docs/ATMOSPHERE_AND_MOON_2026-11-12.md) protect Miller's atmospheric rim from foreground lens distortion in orbital views and give the Moon neutral regolith colours while retaining its terrain relief.

## Beta update history

### 1.36.49 · Sirocco and the expanded fleet

- Fly Sirocco and use its live pressure, heat and coating readings to guide atmospheric entry.
- Explore seven decks on the capital yachts. Follow the vehicle ramp to reception, ride the passenger lift and visit the pool, crew quarters and flight deck.
- Browse 33 spreads in the Ship catalogue, with new ray-traced exterior and cabin photos, technical drawings and operating tips.
- Curved hulls now carry continuous metal finishes and smoother reflections across panel boundaries.

### 1.33.44 · Astronaut movement and pilot injuries

- Sprinting eases into a walk or a stop. The feet take shorter steps in turns, the knees stay slightly bent and the head stays steadier through the shoulder swing.
- In first person, sprinting sideways or backward is slower than running forward. Diagonal movement keeps the same speed limits when carrying a crewmate or moving in a low stance aboard Endurance.
- Choose **Feminine** in the motion settings for either adult model. Civilian outfits allow a different arm swing and posture from a pressure suit.
- Helmets turn within the collar. If a ship breaks apart, a seated pilot can take injuries in several body regions. Press **H** to inspect them.

### 1.32.43 · Crew, boarding and interstellar flight

- Customize faces, hair, body proportions, clothing and suits. Save up to 24 looks as XML files and share your equipped appearance in multiplayer.
- Inspect injuries on the body diagram, track fatigue and nutrition, and visit a medical bed at the Hub.
- Walk around a sealed ship during FTL flight. Magnetic boots favor interior floors when boarding, and the helm now animates wrists and individual fingers on the controls.
- Undo the most recent eligible spawn with **Z**.
- Watch wind move animal fur and see updated joint motion on land and in the water.

### 1.31.42 · Modular stations and crew customization

- Deploy a 720 m station hub, dock ships and attach habitat, solar and research modules. The hub has a walkable concourse with shops, a shipyard and directions to your berth.
- Preview two adult crew models, 22 hairstyles and wearable gear. Other players see your chosen hairstyle, with movement simulated on each computer.
- When two ships fly together, off-centre thrust can turn the pair. The other ship can use its own fuel to counter that rotation.
- If Windows assigns a port that works for TCP chat but blocks UDP gameplay, the server retries automatic port selection through UDP.

### 1.29.40 · Orbital EVA and paired flight

- Enter Astronaut mode in orbit. Press **M** for the orbital map and **Alt+M** to switch between the local planet and the star system.
- Walk between docked ships and choose **Docked pair** at the helm to fly together. The combined mass affects acceleration.
- Remap controls under **Settings > Keybinds**.

### 1.29.39 · Spacewalks and rotating habitats

- Match hull velocity, walk on a moving ship and coast through its airlock. Suit poses follow thrust, roll and foot contact.
- Dock with moving vessels and wait for host clearance before separating in multiplayer.
- Explore Endurance’s hub and crew quarters. The gravity switch starts and stops the centrifuge for everyone aboard.

### 1.29.38 · The pilot chair and crew lounge

- Sit at the lower helm with **E**, then hold **F** and choose **Flight control** on the centre display. The pilot’s gloves follow both analogue sticks. Power and gravity are on the left display, with doors and ramp controls on the right.
- Look around during seat transfers, in passenger chairs, at the spa and in bed. Press **V** to switch views. The crew can take turns at the helm in multiplayer.
- Play blackjack, five-card draw or slots in the yacht lounge. Hold **Tab** to find **Blackjack Table**, **Poker Table** or **Slot Machine**. Walk up and hold **F** to play. Practice uses points. Multiplayer also offers rounds for 10 in-game credits.
- The host now searches for nearby tables once per update across players on foot. Idle clients skip table updates when they have no move to send, and the lounge controls reuse their last image until the display changes.

### 1.29.37 · Ship names, crew locations and orbits

- Hold **F** at the forward console to take flight control. Owners can choose **Rename ship**, type a name and press **Enter**. **Esc** cancels the edit. **Delete**, then **Enter**, restores the model name.
- The name stays with the ship across pilot changes. Flight markers, access requests and the CMD player list use it. The server shows each player’s ping and nearest planet or star system, followed by the ship they’re aboard.
- Crew lifts, boarding clearance and cabin lighting changed. Endurance gained a rotating passage between the shaft and the ring.
- Generated planets now check their orbital spacing against the preceding planet. Some orbits will be farther out when you return to a system.

### 1.28.36 · Mining and release verification

The host validates ore and payouts before crediting players. A detached signature now covers the Windows launcher pair. These changes shipped with 1.29.37.

### 1.27.35 · A refit for Meridian and Vespera

- Each yacht gained two flight consoles, a private bedroom and a larger spa with continuous handrails, a rainfall shower and three seats facing a 4.4 m screen.
- Press **E** at the bench, face the screen and hold **F** to open **Spa TV**. Share a public HTTPS link or choose **Join crew TV** to review one. **Watch on wall** returns you to the cabin. Each viewer opens the media locally in WebView2. Sites can restrict embedding, playback or capture.
- FTL now requires a sealed ship with an empty passenger cabin and cargo deck, clear of the atmosphere. Above an atmospheric world, climb to at least **240 km**. Hold **F** and select **FTL** to open the flight panel.
- The engine reuses more work when drawing cities and yachts, sampling orbits, choosing routes and sending crew updates. DX12 now preserves the full shader data for suit shadows and orbit guides.

### 1.26.34 · Graphics presets, yachts and swimming

- The performance menu gained Low, Medium, High and Ultra presets, a render slider from **0** (Auto) to **100%** (native) and a graph for FPS, frame time and multiplayer ping. The HUD stays at display resolution. Play starts on Medium with a 120 FPS cap. **Unlimited** removes the cap and turns off VSync.
- Meridian and Vespera brought three decks, a hangar and a sky lounge to the Solenne fleet. Press **V** at the helm to change views. Swimmers can look freely while treading water with their head and shoulders above the waves.
- Vehicle updates and flock calculations are shared. Medium reduces distant detail and uses 60% resolution per dimension in cities and spacecraft.
- An uncapped DX12 run reported a device reset after New York while testing all four presets. The cause was unresolved. The OpenGL run completed.

### 1.25.33 · Race circuits and shared props

Search **Monza** or **Silverstone** with **F3** to visit two of nine circuits. This update added vehicles, suspension and crew animations. Hold **Tab** to browse, type to keep the menu open, left-click to spawn or right-click for a holographic preview. Direct servers can share imported props. Chat gained a translucent background.

Star searches and streaming reuse recent results. A spatial index speeds up landmark queries, and city walls and roads share vertices.

### 1.24.32 · The Saturn–Gargantua crossing

- Choose **Saturn Kerr Wormhole** with **F3** and use **Ctrl+G** in an eligible ship. The approach ends 20 km from the entrance. Follow the marker with **W** to cross. **Ctrl+M** toggles markers.
- Both skies bend during transit. Observers at the entrance can watch the ship recede into the destination. The reverse view shows the other sky without duplicating the ship or crew.
- Endurance and Ranger received new flight decks and smoother boarding. Cabin lights travel with the ship, with ray-traced bounce lighting on DX12. Twenty land mammal species gained family groups, growth stages and new movement.

### 1.20.28 · One Windows download, richer sound and suit inventory

- OpenGL and DX12 now share an installation. Astronauts can carry pickups on the suit and manage them in the inventory.
- Surf breaks in uneven sets and washes back in stereo. Wind shapes the sound of rain. Surface sounds fade and become muffled as you dive.
- Sharing vertices reduced storage by 31% on the standard Earth terrain patch and 25% on the detailed cliff patch. Cloud detail uses precomputed noise. DX12 reuses texture bindings and resolves uniform locations when shaders link.

### 1.18.25 · Cockpit controls and city geometry

Aurelia and Nocturne gained selectable grip styles below the centre display. Closed hatches draw with the hull, and offscreen ships can still appear in ray-traced views. New York and San Francisco reuse building corners and roof geometry. DX12 groups small uploads and frees city buffers without stopping the entire queue.

In CPU tests, detailed tiles took 26.1% less time to build in New York and 37.3% less in San Francisco. Coarse tiles were 5.7% faster and 0.8% slower respectively. These figures measure mesh construction. The published binaries included local changes beyond the source tag.

### 1.18.24 · Assisted interstellar flight

Select a distant world or star with **F3**. In an eligible ship, press **G** to align and **G** again to engage, or **Ctrl+G** to start immediately. **Esc** cancels the flight. You keep control on arrival.

This update expanded passenger and freight handling, ship interiors and surface vehicles. Cities reuse nearby tiles and skip hidden building faces. Weather layers share a local map, and offscreen precipitation keeps moving. An uncapped DX12 benchmark lost the graphics device after New York. The following build added diagnostics.

### 1.17.22–1.17.23 · Movement, server controls and navigation

Boots follow uneven terrain, sprint reversals use shorter steps and the suit skips unnecessary contact checks. Extreme poses can still clip fabric. Hosts gained live controls and address copying. Guests can paste an IPv4 address and port into **Join by IP**.

The top menu stays accessible in fullscreen while the simulation runs. **Shift+F3** searches nearby systems in the background. Travel can begin while a destination loads. Cloud lighting is shared across nearby rays, and TON 618 skips empty stretches of its jet and disk. Both launchers gained the black hole icon.

### 1.16.21 · San Francisco and the shared clock

Visit the waterfront, Golden Gate Bridge, Bay Bridge, Twin Peaks or downtown. The suit checks nearby obstacles on rooftops and bridge decks. Waves break around beaches and cliffs. Distant buildings reuse GPU data, and DX12 can reuse compiled scene shaders. Hosts can run the shared clock at 1×, 60× or 1,000× with guests connected.

### 1.14.19 · Endurance and faster astronaut entry

The loading screen shows each startup stage over Gargantua. Preparing the suit during startup shortens the switch into astronaut mode. First-person views skip hidden suit parts while keeping their reflections and shadows. Endurance gained hatch and helm interactions. Terrain, foliage, helmet lighting and contact shadows also changed.

### 1.12.17 · Astronauts, ships and multiplayer

Players gained walking, running, swimming, first-person and cinematic views, plus ships with a rear hatch and interactive cockpit. Hosted and dedicated sessions introduced player names, text chat and `/tp`. The Solar System selector gained a Sun preview, and clicking empty space clears a selection.

### 1.5.10 · Galaxies and nebulae

The sky gained galaxies and nebulae.

### 1.0 · Solar System surfaces

Players could visit each Solar System planet and see NASA imagery mapped onto its surface.

[Explore the original OpenGL wireframe cube](https://github.com/CarlosEOL/Render-Engine/tree/opengl) that started the project.

## Change log and reasons

The entries below record earlier implementation stages. Current behavior is described above; later replacements and their reasons are recorded in [the current detailed log](docs/SIMULATION_CHANGES.md).

- **src/BlackHole.cpp** owns scene shaders, geometry, bodies, GPU light tracing, and rendering so simulation-specific graphics stay together. It generates shared sphere geometry, spacecraft ring geometry, and a deterministic background star field to avoid external asset dependencies. A full-screen shader traces light into the disk and horizon so the disk produces bent images. The ocean shader adds rotating swells, foam, and highlights so the planet can be inspected up close. The spacecraft controller, finite fuel, adaptive stepping, bounded trajectory buffer, and engine exhaust expose the result of force integration. Reset and manual boost allow the initial experiment to be repeated or altered. Metallic shading, spokes, and modules make the ring craft recognizable at close range.
- **src/BlackHole.h** declares scene initialization, updates, rendering, cleanup, and position queries. The camera uses the queries to follow the planet or spacecraft. It stores spacecraft state, fuel, and trajectory samples between frames.
- **src/OrbitalMechanics.cpp** contains the shared equations for mean motion, Kepler's equation, orbit orientation, analytic position and velocity, particle gravity and thrust integration, gravitational frequency ratios, and the GLSL relativity functions. Keeping these equations together lets the scene call them without embedding the physics throughout its rendering code. Analytic stellar orbits avoid accumulated integration drift during accelerated playback. The spacecraft integrates forces so booster commands change its subsequent trajectory. Input checks reject invalid ellipses, observer positions, and particle inputs.
- **src/OrbitalMechanics.h** declares the orbital parameters and equation interfaces. Scene distances use scaled units and orbital angles use radians.
- **src/WindowManager.h** adds scene ownership, scene selection, planet and spacecraft following, mouse capture, flight speed, time-rate selection, title refresh timing, and graphics cleanup declarations. These values persist between GLFW callbacks and frames.
- **src/WindowManager.cpp** initializes and renders the black-hole scene, adds native clickable Windows controls and keyboard equivalents, and routes successful model drops back to the model viewer. Mouse capture becomes explicit so the controls can be clicked. Vertical movement and adjustable speed support close inspection and travel. Camera motion remains usable while paused. Home and scene switching reset the view, and the flyby follows orbital translation. The title displays the local clock, playback multiplier, and flight speed. Playback starts paused so Space visibly starts animation. Observer movement stays outside the horizon for the static-observer redshift equations. Graphics cleanup releases scene buffers and shaders while the OpenGL context is available. Windows headers load before engine headers to avoid SDK symbol conflicts. V-sync reduces redundant GPU frames.
- **src/main.cpp** calls graphics cleanup before GLFW termination so GPU resources are released with a live context.
- **Render-Engine.vcxproj** includes the new source and header files so Visual Studio builds the scene and equations.
- **README.md** documents the controls, physics assumptions, CPU/GPU responsibilities, and reasons for the changes.

The spacecraft controls in **src/WindowManager.cpp** add close following, manual boost, reset, and a live flight-status title so the physical flyby can be inspected and repeated. The spacecraft view initially places the black hole behind the craft, matching the reference's viewing arrangement.

The shared sphere mesh in **src/BlackHole.cpp** uses higher tessellation to resolve the ocean displacement during close inspection. Its spacecraft attitude basis keeps the ring visible during the close flyby, and translucent blue-white exhaust makes the engine state visible.

- **src/PlanetTerrain.cpp and src/PlanetTerrain.h** add seeded 3D value noise, five-octave fBm, and a ridge contribution for Musgrave-style terrain. Shared vertex and fragment functions keep the displaced surface and its shading consistent. Elevation controls beaches, vegetation, rock, snow, and ocean-depth colors. CPU counterparts evaluate the same surface for camera collision. Sampling normalized 3D coordinates avoids a texture seam at longitude wrapping. These are procedural terrain approximations, with finite mesh resolution and a small camera clearance above the surface. [Musgrave fractal noise](https://docs.blender.org/manual/en/3.0/render/shader_nodes/textures/musgrave.html)
- **src/Atmosphere.cpp and src/Atmosphere.h** add GPU integration through an exponential atmosphere. Wavelength-dependent extinction and a Rayleigh-like phase function produce a blue limb, atmospheric haze, and attenuation of stars from the surface. Planet shadowing changes illumination between day and night. A copied scene texture allows atmospheric transmittance to affect the rendered space background. This uses a single-scattering approximation, illustrative density, a point light at the disk center, and spherical ground clipping. Clouds, weather, multiple scattering, and precise foreground-depth compositing remain future work. [Atmospheric scattering geometry](https://developer.nvidia.com/gpugems/gpugems2/part-ii-shading-lighting-and-shadows/chapter-16-accurate-atmospheric-scattering)
- **src/BlackHole.cpp and src/BlackHole.h** add two planets, per-planet terrain seeds, and an atmosphere on all three planets. A deterministic catalogue contains 1,024 nearby survey representatives, 576 wider Milky Way representatives and 5,400 stars across three additional galaxy groups. These finite, scaled star distributions have selectable positions and render as spheres nearby. Their galactic motion and mutual gravity remain unmodeled. Target queries supply current positions and names for selection and travel. Landing queries identify the nearest planet and its rotating surface.
- **src/BlackHole.cpp and src/BlackHole.h** also retain spacecraft position, velocity, and booster history. The displayed craft is sampled at an emission time whose estimated arrival matches the observation time. Historical engine state drives the visible exhaust. Navigation targets its current state. The trajectory line is a simulation guide showing its physical path. History samples become farther apart as the mission ages to limit storage growth.
- **src/OrbitalMechanics.cpp and src/OrbitalMechanics.h** add observer clock-rate estimates and direct-path light-travel delay with a first-order Shapiro term. The camera's velocity adds Doppler shifts and aberration to disk rays. Spacecraft light delay uses recorded Newtonian motion and a direct-path approximation. Strong-field multiple-image arrival times, complete relativistic body dynamics, and Kerr spin remain unimplemented. The model produces modest clock differences at these orbital radii. The film's years-to-hours ratio requires additional relativistic modeling. [Black-hole clock rates](https://www.nasa.gov/sites/default/files/atoms/files/black_hole_math.pdf)
- **src/WindowManager.cpp and src/WindowManager.h** add terrain regeneration, landing constraints, free-cam gravity, mouse picking, G travel, separate local/world clocks, and a light-age readout. Surface mouse-look uses the local up direction. Near clipping changes during landing to show nearby ground. Far clipping expands during space flight to include the generated star groups. Reset and flyby controls clear gravity and landing constraints. Pointing at a destination changes selection while the simulation continues.
- **src/BlackHole.cpp and src/BlackHole.h** add a bounded GPU point buffer for 128 photon markers and a detector marker. Packets use straight illustrative paths and playback time scaled by estimated travel duration. This debug view samples the disk and craft. The disk image itself continues to use the separate Schwarzschild ray integrator.
- **Render-Engine.vcxproj** registers the terrain and atmosphere source/header files so the normal Visual Studio build includes both features.


## Milky Way appearance

The Milky Way now uses NASA/JPL's detailed PIA10748 artist concept within its exterior LOD and illustrative 3D stellar/dust field. The face-on view shows blue-white arms, a warm central bar and pink star-forming regions; inside the disk, local stellar emissivity and dust extinction preserve the Galactic band. Catalogue stars remain separate selectable objects.

Actual engine captures (HDR):

![Milky Way exterior rendered by the engine](assets/screenshots/milky-way-face-on.png)

![Milky Way dust band from the Solar neighbourhood](assets/screenshots/milky-way-solar-dust-lanes.png)

![Dark nebulae and glowing gas in the Milky Way over Earth's South Pacific](assets/screenshots/earth-milky-way-dark-nebulae.png)

Appearance artwork: **Courtesy NASA/JPL-Caltech**, [PIA10748](https://www.jpl.nasa.gov/images/pia10748-our-milky-way-gets-a-makeover-artist-concept/). This is an artist's reconstruction. [Every change, reason, memory tradeoff and validation result](docs/MILKY_WAY_QUALITY_2026-11-12.md).

Travel through the disk now blends continuously into the exterior, including radial departures and the Galactic warp. The broad exterior is a continuous volume, with one forward-only texture-detail projection; this replaces the parallel image layers that could produce mirrored copies. Top, oblique and edge-on views share the same disk thickness and bulge. Translation refreshes crossfade over 0.32 seconds; camera rotation reuses the sky cache. Paused scenes finish the fade before returning to idle.

The intergalactic background now contains **256 seeded distant galaxy appearances**, in addition to the three existing external catalogue hosts. GPU magnitude filtering uses the camera's effective limit; fixed world positions preserve parallax during flight. Finite projected thickness keeps nearby galaxy images visible edge-on. These added background appearances do not add fully populated star catalogues or new finder entries.

| Milky Way — oblique volume | Milky Way — edge-on volume |
| --- | --- |
| ![Oblique galactic volume](assets/screenshots/milky-way-oblique-volume.png) | ![Edge-on galactic volume](assets/screenshots/milky-way-side-volume.png) |

[Distant galaxy field — isolated HDR render](assets/screenshots/galaxies-distant-field.png) · [Every geometry/visibility change, its reason and validation](docs/GALAXY_GEOMETRY_AND_VISIBILITY_2026-11-12.md).

## Brighter Gargantua and Sagittarius A* hot flow

Gargantua's authored disk now extends to **8 Schwarzschild reference radii (~15.8 AU)**, with a **6.4 emission multiplier** and a **12,000 K inner temperature**. Its new starting view is close to the disk plane for a broad Interstellar-inspired band and lensed halo. GPU Kerr propagation, redshift and Doppler beaming remain active; HDR preserves highlights and auto exposure meters the brighter scene.

Sagittarius A* has a separate thick, optically thin blue flow and broad diffuse outflow, inspired by the requested [SpaceEngine article](https://spaceengine.org/news/blog220830/). Its gas temperature, spin, viewing angle and optical appearance are model assumptions. This original GPU volume is an illustrative approximation rather than a GRMHD simulation or a reconstruction of an EHT radio image.

[Every change and its reason, equations, accuracy limits and final validation](docs/MILKY_WAY_TRANSITION_AND_ACCRETION_2026-11-12.md).


## Kerr shadow correction

The renderer now distinguishes captured, escaped, emitting and unfinished rays. This removes false nested background images inside the shadow and avoids numerical stalling near the horizon. A focused `--lensing-check DIR` compares GPU classifications against an independent radial-potential reference; the full render suite includes it.

![Corrected Gargantua shadow](assets/screenshots/gargantua-capture-fixed.png)

[Every correction, its reason, equations, validation and remaining approximations](docs/KERR_CAPTURE_FIX_2026-11-12.md).

## Connected wormholes and explorable interiors

The Saturn and Gargantua wormholes connect in both directions. Fly a ship through either entrance to see both skies bend around you as the ship crosses a fourth spatial dimension. You can look around during the crossing. The ship emerges with its speed relative to the moving mouth preserved. [Connection details](docs/PAIRED_WORMHOLES.md).

All black-hole horizons can be entered. Gargantua reveals an original tesseract continuously as you descend, preserving the camera and allowing free flight or **L** landing on its decks; **Home** returns outside. Living worlds receive three tree forms and instanced sprite grass, and oceans have wind-driven crests, fine ripples and whitecaps. [Controls, appearance and validation](docs/BLACK_HOLE_INTERIORS_AND_NATURE.md).
