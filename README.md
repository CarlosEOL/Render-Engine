# Render-Engine Beta

A 3D engine for exploring planetary surfaces, star systems, black holes, and interactive quantum simulations.

[Download for Windows](https://github.com/CarlosEOL/Render-Engine/releases/latest) · [Play as an astronaut](#playable-astronaut) · [Fly a ship](#explorer-ships) · [Host or join a game](#multiplayer) · [Controls](#controls)

Download the **Windows x64 ZIP** under Assets and extract the whole folder. Run `Render-Engine-DX12.exe` for DirectX 12 or `Render-Engine.exe` for OpenGL. Both launchers use the same assets. Use the same build on the server and all clients.

### In 1.25.33 Beta

Try a lap at one of nine race circuits on Earth. Search for **Silverstone** or **Monza** with **F3**. In Astronaut mode, hold **Tab** to browse vehicles. Left-click to spawn immediately or right-click to position a holographic preview.

The [model gallery](docs/MODELS.md) shows the new vehicles and crew animations. On a direct multiplayer server you can [share custom props](docs/SERVER_SETUP.md#share-custom-props) with other players. The chat overlay is translucent so you can keep an eye on the scene while typing.

## Render gallery

| Gargantua | Sagittarius A* |
| :---: | :---: |
| [![Light from the accretion disk bends above and below Gargantua's shadow](assets/screenshots/gargantua-cinematic-hdr.png)](assets/screenshots/gargantua-cinematic-hdr.png) | [![Blue light from hot gas surrounds the shadow of Sagittarius A*](assets/screenshots/sgr-a-hot-flow-auto.png)](assets/screenshots/sgr-a-hot-flow-auto.png) |
| **Ocean coastlines** | **San Francisco by day and night** |
| [![Surf along a beach and the cliffs of San Francisco, Seven Sisters and the Faroe Islands](docs/models/Coastlines.png)](docs/models/Coastlines.png) | [![The Financial District, the Golden Gate Bridge and the city seen from above](docs/models/SanFrancisco.png)](docs/models/SanFrancisco.png) |
| **On foot, underwater and in orbit** | **DX12 lighting comparison** |
| [![An astronaut walking on Mars, approaching the Explorer, diving on Earth and boarding Endurance](docs/models/Astronaut.png)](docs/models/Astronaut.png) | [![Ambient occlusion on the astronaut and Explorer with screen-space shading on the left and hardware ray tracing on the right](docs/models/AmbientOcclusion.png)](docs/models/AmbientOcclusion.png) |
| **Sea Cliff, San Francisco** | **Explorer under changing light** |
| [![An astronaut swims above rippled light on the seabed at Sea Cliff, with an aerial view of the Golden Gate Bridge](docs/models/SeaCliff.png)](docs/models/SeaCliff.png) | [![The Explorer lit from the front and back, with close-ups of the engines firing and the open cabin hatch](docs/models/MaterialLight.png)](docs/models/MaterialLight.png) |

Open any capture at full size. In the DX12 comparison, look at the shadows under the astronaut's boots and the Explorer's hull. [Compare reflections on wet ground](docs/models/Materials.png) or [explore the San Francisco waterfront](docs/models/SFWaterfront.png).

The [surface material comparison](docs/models/WorldMaterials.png) shows how light reflects off a coated visor, dry Martian soil and rain puddles. The puddle view uses DX12 hardware ray tracing.

## 3D model gallery

[Compare all seven spacecraft](docs/models/Fleet.png) in profile, from above and at a three-quarter angle. Open the [astronaut model sheet](docs/models/Eva.png) for a closer look at the visor, life-support pack and seated pose.

| Aurelia passenger ship | Borealis mining ship |
| :---: | :---: |
| [![Three views of Aurelia's ivory hull and a view down the teal-carpeted aisle of its passenger cabin](docs/models/Aurelia.png)](docs/models/Aurelia.png) | [![Borealis from the side, above and in perspective, with a close-up of the harvester intake](docs/models/Borealis.png)](docs/models/Borealis.png) |
| **Meridian and Pioneer rovers** | **Kestrel and Flux bikes** |
| [![Side, overhead and angled views of the enclosed Meridian expedition rover and open Pioneer survey rover](docs/models/Rovers.png)](docs/models/Rovers.png) | [![The orange Kestrel trail bike on two wheels and the teal Flux lift bike with twin lift fans](docs/models/Bikes.png)](docs/models/Bikes.png) |

![Aurelia's ivory and teal lounge alongside Nocturne's wood and plum interior](docs/models/Solenne.png)

Search **Solenne** in the **Tab** catalogue to tour the two passenger ships. Follow the centre aisle past [Aurelia's tea bar or Nocturne's espresso bar](docs/models/SolenneDetails.png) to the cockpit. The cabins are walkable and the furnishings are decorative.

[Flight deck controls](docs/models/FlightDeck.png) · [Wayfarer living quarters](docs/models/WayfarerLiving.png) · [Atlas hauler and Scout robot](docs/models/Utility.png) · [Full model gallery](docs/MODELS.md)

## Documentation

| Topic | Guides |
| --- | --- |
| Multiplayer | [Create a server](docs/SERVER_SETUP.md) · [Host or join from the menu](#host-or-join-from-the-menu) · [Chat and teleport commands](#meet-players-and-chat) · [Steam invites](#steam-friends) |
| Space exploration | [Existing star systems](docs/STAR_SYSTEMS.md) · [Travel through wormholes](docs/PAIRED_WORMHOLES.md) · [How stars are generated](docs/SEEDED_STAR_STREAMING.md) |
| Planets | [Surfaces and wildlife](#planet-surfaces-and-wildlife) · [Weather and auroras](docs/PLANET_WEATHER_AND_ACCRETION.md) · [Vegetation](docs/PLANET_VEGETATION.md) |
| Graphics | [OpenGL and DX12 builds](#native-dx12-and-opengl-builds) · [DLSS](docs/DLSS_2026-11-12.md) · [Adaptive volume quality](docs/ADAPTIVE_VOLUME_QUALITY.md) |
| Miscellaneous | [Quantum simulations](docs/SIMULATION_CHANGES.md) · [Endurance model](docs/ENDURANCE_MODEL.md) · [Galaxy texture credits](assets/README.md) · [All documentation](docs/) |

## Independent hobby project

Render-Engine is made for fun, learning, and experimentation. The Gargantua scenario is an unofficial fan interpretation inspired by Christopher Nolan’s *Interstellar* (2014). The project has no affiliation with the film or its rights holders and claims no endorsement or sponsorship.

Please keep the complete fan build noncommercial. The MIT license permits commercial use of the software it covers under its terms. Film material and other third-party content are subject to their respective rights and licenses. [Project notice and legal references](NOTICE.txt) · [MIT license](LICENSE) · [Third-party notices](third_party/README.md)

> Do not copy this project and claim it as your own, I mean damn it just make your own, don't you think it's more impressive that way?

## Native DX12 and OpenGL builds

Run `Build-Release.cmd` from the repository root to build both Windows x64 renderers. Open `build/current/bin/` and choose a launcher. Both share one set of assets and the same Planetorium and Quantum simulations.

| Renderer | Launcher |
| --- | --- |
| OpenGL | `Render-Engine.exe` |
| DirectX 12 | `Render-Engine-DX12.exe` |

Keep the DLLs and `assets` folder beside the launchers. To rebuild only DirectX 12, run `Build-DX12.cmd Release`.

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

Explore Earth's mapped mountains and ocean trenches, sandy and rocky shores, wind-driven surf, and landmarks lit at night. Generated worlds have layered mountains, ridges, and foothills. Living worlds feature wind-driven vegetation. [Earth map credits](assets/earth/CREDITS.md)

Gulls, swallows, and geese flock over eligible worlds. In oceans with multicellular life, fish form schools, sharks hunt them, and dolphins sometimes leap above the water. In Earth's warm shallows, look for sea turtles, blue tangs, clownfish, and pennant bannerfish among the seagrass and kelp. The Bahamas are a good place to dive. Land with **L** and press **Space** to advance time. **F** dives and **R** rises at the same speed as horizontal movement.

Underwater, moving sunlight casts rippled patterns across the seabed. Look toward the surface to see light shafts and drifting particles, or use **K** to light the way on deeper dives.

The Moon uses NASA's LROC surface mosaic and LOLA elevation data. Its fixed orbit and synchronous rotation approximate how the near side faces Earth. [Lunar data and credits](assets/moon/CREDITS.md)

### Companions

Each player can have one companion. In Astronaut mode, hold **Tab**, search for `baby` and select **Human baby boy** or **Human baby girl**. Click or press **Enter** to adopt the NPC. **Ctrl+V** changes your own astronaut's appearance.

For a wildlife companion, aim at an animal with empty hands and press **N**. The scanner reaches adult land mammals within 3 metres, marine animals within 12 metres and birds within 180 metres. A [young hybrid](docs/models/HybridCompanions.png) hatches in your carrier after **60 real seconds** and grows up over **30 in-game minutes**. Press **N** on foot to check status or **Shift+N** on dry ground to cancel incubation or release your companion.

Hold **F** while carrying your companion or facing them nearby. Scroll to a command and left-click to confirm. Release **F** or right-click to cancel. **Pick up**, **Set down**, **Follow** and **Stay** work on the surface and aboard ships. When carrying a companion aboard, look down and hold **F**, or hold **Shift+F** to prioritize companion controls.

On the surface, **Find food** looks for fallen mammals and **Hunt** targets live adult wild mammals. A carried companion rides in a mount on any surface vehicle you drive, including another player's, and returns to your suit when you exit.

### Player interactions

On dry ground or the same ship deck, face a standing player within **2.5 metres** and hold **F**. Scroll and left-click **Hold hands**, **Kiss** or **Procreate**. The other player has **12 seconds** to hold **F** and choose **Accept** or **Decline**. The requester leads while holding hands. Either player can hold **F** to **Let go** or **Stop**. **Kiss** and **Procreate** require two adult avatars. Completing **Procreate** gives the requester a human baby if their companion slot is free.

## Playable astronaut

See the [model gallery and collision notes](docs/MODELS.md) for side, top and studio views. In Gargantua, choose **Navigation > Endurance exterior**, press **V** and walk to the marked hatch. **F** boards the station and takes the helm at the console. [Full Endurance controls](docs/ENDURANCE_MODEL.md).

Choose **Planetorium → Solar System**. Press **F3**, find **Mars** and choose **Go to**. Press **V** to land and follow your astronaut in third person. This also works on other solid or ocean worlds, including the Moon. If you already landed with **L**, press **V** to start walking.

| Action | Controls |
| --- | --- |
| Walk, run or jump | Move with **WASD**, hold **Shift** to run and press **Space** or **J** to jump. |
| Switch views | Press **V** to switch between the helmet view and a cinematic camera that pulls back as you run. The view also switches while swimming. |
| Look around | Right-click to toggle mouse look. Scroll to change the third-person camera distance. The camera pulls in around obstacles, switches to helmet view in tight spaces and returns to your chosen distance when clear. |
| Flashlight | Press **K** to toggle the free-camera flashlight or your helmet lights. Use the View menu to adjust brightness, reach and beam behaviour. Other players can see the beam and the lit helmet lenses. |
| Swim and dive | Walk into deeper water to start swimming. Use **WASD** to swim, **Ctrl** to dive, **Space** or **R** to rise and **Shift** to swim faster. |
| Find interactions | Hold **F** as you approach a player, prop or vehicle. Aim to prioritize a target. Click an action, or release after holding to cancel. |
| Interact with gear | On dry ground, hold **Tab**, type `#pickup` and press **Enter**. Look at the item up close. Tap **F** to grab it or hold **F** and click an action. A second tap stows it. **E** picks up or drops gear. |
| Aim with equipped gear | Hold **right mouse** for the sight view on Pulse, Arc, Heritage, Nightfall, Ridge or Vector. Release to return to your previous camera and zoom. Running lowers the prop. **Esc** releases the mouse. |
| Customize gear | Search **Tab** for `#attachment` and choose an item to add it to your pouch. With compatible gear in hand, press **N**. Click a row or scroll and press **Enter** to install or remove a part. Click **On/Off** or press **Space** on a selected effect to change its power without removing it. **N** or **Esc** closes the panel. |
| Suit inventory | Press **I** to open the suit panel. Click a mount or drag an item between your hand and the highlighted mounts. Drag outside to drop. Right-click to cancel a drag or close the panel. |
| Gear shortcuts | Use **1–6** to store, retrieve or swap gear. **Q** stows the held item in the first free mount that fits. |
| Leave astronaut mode | Press **Shift+V** for the surface camera or **L** to lift off into free flight. |

Large equipment rides on the chest and backpack (**1–2**), mineral samples on the hips (**3–4**), and keycards or a sheathed utility knife on the thighs (**5–6**). Gear stays on your suit for the current session. In multiplayer, press **E** with a keycard held or worn at a ship reader to [request access](docs/SERVER_SETUP.md#board-and-fly-a-shared-ship). The large [airlock touchscreen](docs/MODELS.md#airlocks-and-card-readers) controls the ramp. [Handheld prop animations](docs/models/VisorMotion.gif) are cosmetic.

While holding gear, hold **F** and choose **Place on ground** to set it down on a clear, level patch ahead of you. **Drop** releases it from your hand. Let go of **F** without clicking to dismiss the menu after a long press.

Try jumping on Earth and the Moon to compare airtime. Local gravity also affects traction and stride. Each boot plants independently on slopes and rocks. The astronaut swings both arms in step and bends at the knees on landing. As the water deepens, wading gives way to alternating arm strokes and kicks.

![An astronaut running on Mars](assets/screenshots/astronaut-run.png)

### Import a prop

Drop an OBJ, FBX or ZIP onto the game window. Click **Handling**, **Animation** and **Size** to cycle the options. Press **Enter** to confirm or **Esc** to cancel. **Model viewer** opens the standalone preview without publishing.

On a direct server, confirming shares the processed prop with everyone in the session. Offline imports stay in the current game. On dry ground, hold **Tab**, search for `#custom` and press **Enter** to spawn. See [sharing custom props](docs/SERVER_SETUP.md#share-custom-props) for file limits and handling options.

## Explorer ships

Hold **Tab** to browse the [spawn menu](docs/MODELS.md#fleet-catalog) and release it to close. Click the search box or start typing to keep the menu open after release. Press **Tab** or **Esc** to close it. Left-click a thumbnail to spawn immediately. Click its star to add or remove a favourite.

While standing on dry ground, right-click a thumbnail to preview a hologram. Look where you want to place it, then left-click to confirm. Right-click or press **Esc** to cancel.

Type **FTL** to find ships equipped for interstellar travel. **P** deploys an Explorer. Its cabin seats four passengers. **Z** removes your oldest deployed vehicle.

1. On level ground, press **P** to spawn the ship ahead of you. Your astronaut keeps the current first-person or third-person view. If the ground is too steep, face a flatter patch and try again. In deep water or in space near a solid planet or moon, **P** puts you directly at the controls.
2. Face the rear hatch and tap **F**, or hold **F** and click either illuminated keypad. Wait for the ramp to extend, then walk up the centre with **WASD**. Stand clear of the ramp before closing it.
3. Approach the forward console and tap **F** to sit down. Press **Alt+R** or **U**, or hold **F** and click **Flight ready** on the left display. Wait for the hatch to seal, then hold **Space** to lift off. Release it to hover in assisted flight.
4. Right-click to toggle mouse steering. **V** switches between cockpit and chase views. Hold **F** to use the cockpit displays from either view. In flight, the left display changes flight mode and the right one controls automatic landing. Release **F** without clicking to cancel.
5. To land manually, press **N** for approach mode. The ship slows to a maximum of 30 m/s, disables boost and softens the descent near the ground. Hold **Ctrl** to descend. For automatic landing, press **L**.
6. Once grounded, press **U** to power down. Hold **Y** for just over half a second to stand up, then open the rear hatch with **F**. Walk down the ramp and press **P** to dismiss the ship.

You can leave the seat in flight with **hold Y** or **Shift+V**. The ship continues flying. Use **V** to switch views while walking and tap **F** at the helm to sit down again. On foot, **E** also operates the hatch and pilot seat by proximity.

| Boarding ramp | Cockpit controls |
| --- | --- |
| ![Rear hatch open and boarding ramp deployed](assets/screenshots/player-ship-ramp.png) | ![Interactive cockpit displays](assets/screenshots/player-ship-console-controls.png) |

### Flight controls

From the pilot seat, switch to cockpit view with **V**. Hold **F** and click below the centre display to switch between analogue and holographic grips. Keep **F** held and drag the amber grip to move or the cyan grip to steer. Release the mouse to centre the grip.

Press **C** while piloting to switch between assisted and inertial flight. Assisted flight brakes toward a hover when you release thrust. Use the mouse wheel in the assisted cockpit to adjust the speed limit. In inertial flight you can turn independently while coasting under gravity and drag.

| Keys | Assisted flight | Inertial flight |
| --- | --- | --- |
| **W / S** | Fly forward / backward | Thrust forward / backward |
| **A / D** | Strafe left / right | Strafe left / right |
| **Space / Ctrl** | Lift / descend, aligned to local gravity on approach | Thrust up / down relative to the ship |
| **Shift** | Hold with thrust to boost | Hold with thrust to boost |
| **Q / E** | Roll left / right | Roll left / right |
| **Backspace** | Brake | Brake while held |

### Assisted interstellar flight

The **Explorer**, **Wayfarer**, **Aurelia** and **Nocturne** have a fictional faster-than-light drive. You stay in the pilot seat while the destination loads in the background.

1. Power up your own ship, seal the doors and lift off. Use **C** to return to assisted flight if you are drifting. FTL requires an empty passenger cabin and cargo deck.
2. Hold **F** in the pilot seat. Use the arrows on **FTL Navigation** to browse planets, moons and the Saturn wormhole. Click a destination to preview fuel remaining. Release **F** to cancel or click **Burn** to launch.
3. A burn costs **200 kg** within a system or **800 kg** between systems. The ship spends the fuel once at ignition. Press **Esc** or **WASD** to drop out without a refund. **V** switches between cockpit and chase view.

You can also select a destination in **F3**. Choose **Go to** or press **G** to align for free, then press **G** again to engage FTL. **Ctrl+G** engages immediately.

For the wormhole route, select **Saturn** or **Saturn Kerr Wormhole** in **F3**, even from Earth. FTL brings you to rest 20 km from the entrance. Follow the **Saturn wormhole** marker and fly forward with **W**. It shows the distance to the entrance and moves to the edge of the screen when you look away. **Ctrl+M** toggles markers in cockpit and chase views.

When you select a star, the ship approaches the first solid world available. Selecting the Sun takes you to Earth and selecting Gargantua takes you to Miller's Planet. The drive disengages above the destination with zero relative velocity. Use **O** for orbit or **L** for landing. In multiplayer, the host verifies the ship and destination before accepting the transfer.

From either mode, **L** starts a landing, **O** targets a circular orbit and **X** starts a powered escape. Repeat the key or apply manual thrust to cancel. Hold **Shift** during an automated manoeuvre to run flight physics at 20×. Flight continues while the world clock is paused.

The flight overlay shows speed, altitude, local escape speed and remaining fuel. The cockpit displays have interactive controls with static gauge artwork. Hovering, braking and changing course all use propellant. The drive has fictional thrust and exhaust speed. The two-body flight model includes atmospheric drag and the parent body's gravity. It ignores planetary spin forces and the gravity of other bodies. **Unbound** means you are moving outward at or above local escape speed.

For interstellar travel, select a destination with **F3** and choose **Go to**. This dismisses your ship.

## Multiplayer

Use the same build on each computer. A **player host** can play with up to seven guests (eight people total) and uses **< / >** to choose 1×, 60× or 1,000×. The world clock runs continuously while any guest is connected. A **dedicated server** runs in real time without a graphics window. It reserves the host slot, leaving room for seven players.

### Host or join from the menu

1. Open **Planetorium** on each computer. Choose **Multiplayer → Host LAN / direct IP** on the host. Reopen the panel with **Multiplayer → Server controls → Server addresses**.
2. For LAN or shared VPN play, copy the matching local address. For another network, wait for the [router check](docs/SERVER_SETUP.md#share-an-internet-address), select **Find IP**, then **Copy**. Share the full `IPv4:port` privately.
3. Guests choose **Multiplayer → Join by IP**, paste the address and press **Enter**. **Join IP address from clipboard** also accepts `IPv4:port`. The title changes from **Connecting...** to **Online** when connected.
4. Press **Ctrl+J** to meet the next explorer. Guests can leave with **Multiplayer → Disconnect**. The host can end the session with **Multiplayer → Server controls → Stop server**.

### Start a server from PowerShell

Run the command for your role from the repository root. These examples use OpenGL. For DX12, substitute `.\build\current\bin\Render-Engine-DX12.exe`. Player hosts and joining clients start in the Solar System.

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

Nearby players see your astronaut's movements, ship, hatch and ramp. Free cameras are invisible. To make yourself visible on the ground, press **V** from the surface camera. The host synchronizes nearby bird flocks, fish schools and shark hunts, including the drifting fish after a catch. Dolphins and turtles follow the shared clock. World edits stay local.

In LAN and direct IP games, press **Enter** to open chat, then **Enter** to send or **Esc** to cancel. Each message can contain up to 256 bytes of UTF-8.

| Chat command | What it does |
| --- | --- |
| `/name Red Dune` | Choose a unique display name for this session. Names can include spaces and Unicode and have a 24-character limit. |
| `/players` | See your number and the names and numbers of explorers you can meet. |
| `/tp Red Dune` | Teleport beside that explorer, even across systems. Names ignore case. You can also use `/tp 2` or `/tp Player 2`. |
| `/help` | Show the command list. |
| `//tp 2` | Send the literal message `/tp 2`. Start any message with `//` to send a leading slash. |

If the next player is in another system, **Ctrl+J** starts a flight there. Press **Ctrl+J** again on arrival to meet them. Use `/tp` for an immediate transfer. If the player is piloting or riding in a ship, you arrive in the cabin and move with the ship. The pilot keeps control. You can also board any player's landed ship at the rear ramp with **E** or **F**.

![Two explorers using multiplayer chat on Mars](assets/screenshots/astronaut-multiplayer-chat.png)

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
- Tap **Space** or use **Play / Pause** to start and pause playback. Entering Astronaut mode or connecting with another player starts the world clock and disables pause. **Space** jumps on solid ground. In zero gravity, hold **Space** to rise or **Ctrl** to descend. **Shift + V** returns to the surface camera. You can pause again when you are both out of Astronaut mode and playing alone. The application starts paused. The disk, ocean waves, planet rotation, and orbits share the playback clock.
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
- **V** enters [astronaut mode](#playable-astronaut) or switches between first-person and cinematic third-person views. **Shift+V** returns to the surface camera or leaves the pilot controls. **P** spawns or dismisses your [explorer ship](#explorer-ships). While piloting, **L** starts a landing.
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

The GPU traces photon paths for gravitational lensing and applies frequency shifts to light from the disk. Adjust Gargantua's spin in the object editor and its electric charge under **Performance**. The renderer uses the Kerr–Newman model when charge is applied. [Cartesian Kerr-Schild geodesics](https://arxiv.org/abs/1706.07062) · [Interstellar's renderer](https://authors.library.caltech.edu/records/njdcq-95891)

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

The top bar groups commands under **Scene**, **Time**, **Navigation**, **View**, **Multiplayer** and **Performance**. Lens, exposure, stellar and weather controls are under **View**. The browser occupies at most 30% of the window. **Shift+F2** toggles information, **F4** or **Ctrl+F4** toggles the star-system browser, and **Shift+F4** toggles the current-system browser. **F3**, **Shift+F3** and **F1** open the dedicated navigation windows. The minimum window size is 900×640.

Run either launcher in `build/current/bin/` with `--render-check <output-directory>` for scene and UI checks. Run `tests/RunSimulationChecks.cmd` for CPU checks. Git ignores generated outputs. See the [validation record](docs/ZOOM_AND_MILLION_SYSTEMS_2026-11-12.md) and [DX12 migration notes](docs/DX12_MIGRATION.md).

The **Performance** menu offers **30 FPS**, **60 FPS** (default), **120 FPS** and **Unlimited**. Unlimited disables the frame cap and VSync during active rendering. Selecting a fixed rate restores VSync. The launcher, unfocused windows and cached idle views stay capped at 30 FPS.

Run either executable with `--location-performance-check` for uncapped timings in New York City, San Francisco, TON 618, Gargantua and Miller's Planet. Each result is the median frame time across nine warmed batches of 20 frames. Compare runs at the same resolution, scene scale and city tile count. Add `--isolate` to measure the cost of cloud, disk and ocean effects separately.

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

Selected captures from the engine's OpenGL and DX12 renderers.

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
