# Model gallery

The three columns show side, overhead and three-quarter studio renders of the procedural meshes. Each object is framed independently. The cockpit views cut away the enclosing walls. The field images below are in-engine captures.

![Astronaut, Explorer and Endurance](models/Flight.png)
![Endurance and Ranger flight decks](models/Cockpits.png)
![Gull, swallow and goose](models/Birds.png)
![Turtle and reef fish](models/Marine.png)
![Shark and dolphin](models/Ocean.png)

## Ground wildlife

Browse the twenty species in [plate 1](models/Mammals1.png), [plate 2](models/Mammals2.png), [plate 3](models/Mammals3.png) and [plate 4](models/Mammals4.png). See the [growth stages](models/MammalGrowth.png), [gaits](models/MammalGaits.gif) and [horse walk](models/HorseWalk.gif).

Look for family groups on dry terrain outside cities. Young animals grow with the simulation clock. In freecam, use **.** to speed up time and **,** to slow it down. Wildlife state is local to the client.

In astronaut mode, use **left click** for a light hit, **Shift + left click** for a heavy hit and **E** to carry or release a fallen animal. **Performance → Wildlife gore** offers Off, Reduced (default) and Full. Full enables stylized blood, limb separation on severe impacts, and suit stains and wetness. A soaked suit dries over three real minutes. Blood fades over up to four minutes and washes off faster in rain or water.

## Astronaut

![Astronaut from the side, overhead and in studio lighting with a life-support pack, helmet and seated pose](models/Eva.png)

The [shoulder carry](models/ShoulderCarry.png) shows how the rescuer supports the passenger's glove and shin while the far arm hangs clear of the backpack.

The suit uses 12 rigid joints. Its pressure folds taper into ribbed elbow and knee seals. The helmet, harness, backpack, glove fingers and boot tread have their own geometry. A tiled normal map supplies the finer fabric weave. The near mesh uses 67.8% fewer triangles than the previous suit, and the distant mesh uses 64.0% fewer.

## Formula cars and real circuits

Use **F3** to search for **F1**. Choose an Earth circuit, go to its grid and use **L** to land. Choose **Player > Astronaut Mode**. Hold **Tab**, search **F1** in Vehicles and spawn a car on the straight. Walk up to it and press **E**. Drive with **WASD**, brake with **Space** and press **E** to exit.

![Formula car in side, top and studio views](models/Veloce.png)

The [Veloce F1-01](models/Veloce.png), [Kestrel F1-R](models/KestrelF1.png) and [Aster F1-X](models/Aster.png) are original single-seaters. Each has front steering, independent tyre contacts, rear drive and aerodynamic loading. There is no passenger or companion rack.

![Circuit Gilles Villeneuve grid in Render Engine](models/MontrealGrid.png)

| Search in F3 | Location | Reference lap |
| --- | --- | ---: |
| Circuit Gilles Villeneuve | Montréal, Canada | 4.361 km |
| Silverstone | England, United Kingdom | 5.891 km |
| Monza | Italy | 5.793 km |
| Circuit of the Americas | Austin, United States | 5.514 km |
| Red Bull Ring | Spielberg, Austria | 4.318 km |
| Interlagos | São Paulo, Brazil | 4.309 km |
| Hungaroring | Mogyoród, Hungary | 4.381 km |
| Bahrain International Circuit | Sakhir, Bahrain | 5.412 km |
| Imola | Italy | 4.909 km |

The [geographic centerlines](https://github.com/bacinger/f1-circuits) are by Tomislav Bacinger under the [MIT license](../LICENSES/f1-circuits.md). Latitude and longitude set each start line. Local grade, road width, runoff, spectator stands and garages are approximations. Each course has a level driving surface with a transition to the surrounding Earth terrain.

Regenerate the offline track data with `python tools/BakeCircuits.py f1-circuits.geojson src/RaceCircuitData.inl`. Run `Render-Engine.exe --circuit-check build/circuits` to verify search, lap distance, terrain height, wheel contact and barriers.

## Crew and equipment

Choose **Changing pod** under **Tab → Props**. Walk inside and press **E**. Browse with **Left** and **Right**, then press **E** or **Enter** to confirm. **Esc** or stepping outside cancels the preview. **Ctrl+V** cycles models directly when out of a vehicle.

[Changing pod](models/ChangingPod.png) · [Crew sizes](models/CrewScale.png) · [Walking animations](models/CrewWalk.gif) · [Aurora in the engine](models/Aurora.png) · [Blender portrait](models/AuroraStudio.png) · [Editable Blender model](models/Aurora.blend)

The [bike mounting sequence](models/BikeMount.gif) shows the stand folding and the rider planting a boot before lifting it onto the peg. The [driver gallery](models/DriverSeats.png) and [passenger gallery](models/PassengerSeats.png) show the seating positions. Use **Shift+E** as a baby astronaut to ride beside a driver in Meridian, Pioneer or Atlas. The six exploration vehicles have a separate rear carrier for [companions](models/HybridCompanions.png).

Under **Tab → Gear**, search for the [Heritage and Nightfall pistols](models/HeritageNightfall.png) or [Ridge and Vector rifles](models/RidgeVector.png). These are cosmetic game props. Search **#attachment** for accessory art. Press **N** with a supported item in hand to open the customization panel.

Heritage and Nightfall use the same pose in the visor and in third person. Hold **right mouse** to bring the view into focus. The hands lower during a sprint. Left-click plays a short cosmetic animation that other players can see.

[Third-person animation](models/ThirdPersonIK.gif) | [Relaxed and focused poses](models/NightfallStance.png)

All held weapon animations combine authored motion with physics and two-bone inverse kinematics. Damped joints respond to the mass of the item. Gravity affects how much the torso compensates for that weight. The hands follow contact points on the moving model, with an independent arm for one-handed gestures. Turning leaves planted feet under the gait solver. The visor has no added camera lag or artificial sway.

[Visor animation](models/VisorMotion.gif) | [Both suits](models/PistolScale.png) | [Slow motion](models/NightfallMotion.gif) | [Nightfall detail](models/NightfallDetail.png) | [Studio render](models/PistolStudio.png) | [Blender scene](models/PistolStudio.blend)

Search **melee** under **Tab / Gear**. Press **E** to pick up or drop an item and **Q** to stow it. Left-click plays the held item's animation. The stun rod and stun gun are visual props and do not apply a status effect. The boxing gloves and wraps appear on both hands. Baby astronauts use a foam toy in place of the adult novelty prop.

![Melee equipment and stun gun, shown at individual scales](models/Melee.png)

With the butterfly knife in hand, press **N** to choose Carbon, Lagoon, Orchid, Acid or Solar. Scroll and press **Enter** or click a finish. **N** closes the panel. Skins travel with the item and do not consume inventory.

[Five knife finishes](models/KnifeSkins.png) | [Handling animation](models/Handling.gif) | [Crew motion study](models/CrewMotion.gif)

[Moving light comparison](models/MaterialLight.gif) | [Still frame](models/Handling.png)

The shared GL and DX12 shader uses GGX highlights, roughness and metalness. Metal, painted bodywork, wood, leather, rubber and fabric have separate finishes. The environment reflection approximates the sky and ground. Add new handheld kinds at the end of the equipment list before `Kind::Count` to inherit the default handling motion in `MeleeMotion.h`.

## Fleet catalog

![Side, top and studio renders of the seven spacecraft by manufacturer](models/Fleet.png)

Hold **Tab** to open the spawn menu and release it to close. Click the search box or start typing to keep the menu open after release. Press **Tab** or **Esc** to close the pinned menu. Scroll with the wheel and left-click a thumbnail to spawn immediately. The menu stays open for more surface vehicles or items and closes when you spawn a ship. Click the star on a tile to add or remove a favorite.

To choose the exact spot, stand on dry ground and right-click a thumbnail. You can also place props on a ship's deck if you own the ship or have security clearance. Look around to aim the hologram. Left-click to place it. Right-click or press **Esc** to cancel.

Type a model, maker, role or tag to search. **Shift+Left / Right** cycles manufacturers, **Page Up / Page Down** cycles classes, and **Delete** clears the filters. Use the **arrow keys** to browse the grid and **Enter** to spawn and close.

| Manufacturer | Class | Models |
| --- | --- | --- |
| Halcyon Dynamics | Exploration and fighter | [Explorer](models/Explorer.png), [Vesper](models/Vesper.png) |
| Keelworks | Cargo | [Wayfarer](models/Wayfarer.png) |
| Solenne | Luxury | [Aurelia](models/Aurelia.png), [Nocturne](models/Nocturne.png), Meridian, Vespera |
| Strata Works | Mining | [Prospector](models/Prospector.png), [Borealis](models/Borealis.png) |
| Mission fleet | Shuttle and ring ship | Ranger, Endurance |

### Docking

Hold **Tab** and search **#dock** for all 11 flyable spacecraft. Any two can dock, including two of the same model. The practice target cannot dock.

1. Take flight control. Both ships must be airborne near the same body. Fly at least 55 m above the surface with your doors closed and all ramps retracted.
2. Leave a clear approach. Aim for 19–180 m between ships and a relative speed of 12 m/s or less. Hold **F** and choose **Manual dock** on the right display, or press **Alt+D**. Follow the port alignment guide and close to within 35 cm at less than 0.5 m/s with the ports aligned. For assisted approach, carriers, Ranger, Endurance, Borealis and luxury yachts can use **Auto dock** or **Alt+Shift+D**.
3. Ships with the same owner skip the request. The receiving owner has 30 seconds to respond. Click **Accept** or **Decline** in the popup, press **Alt+Y** or **Alt+N**, or hold **F** at the receiving ship’s interior door panel and select **Accept docking** or **Decline docking**. The receiving owner can also use **Alt+D** at the helm or type `/dock accept` or `/dock decline` in chat. A keycard alone cannot approve docking.
4. Wait for **Docked**. To board the other ship, hold **Y** to leave the controls and use the passage below. To stay at the helm, choose a flight mode on the centre display.
5. Select **Cancel docking** during approach or **Undock** at either helm once the passage is clear. **Alt+D** performs the same action.

| Ship pair | How to cross |
| --- | --- |
| Either ship is Explorer, Vesper or Ranger | Walk aft onto the centre of the floor hatch or to the end of the other ship’s rear ramp. The lift boards one rider automatically. You can also press **F** or **E** at the pad. Look around during the ride and walk forward into the next cabin. |
| Two carriers (Wayfarer, Meridian or Vespera) | Walk through the full-width cargo opening. |
| All other pairs | Walk through the enclosed passage at the rear. |

**Flying while docked**

Hold **F** at either helm. **Own ship** and **Docked pair** replace FTL and auto landing on the centre display. A filled circle marks the selected mode.

- **Own ship** keeps each helm in charge of its own systems. The ships coast together while the ports are locked. Undock to fly separately.
- **Docked pair** lets one pilot steer and accelerate both ships. If the ships have different owners, the other owner gets a separate flight request. Press **Alt+Y** to accept or **Alt+N** to decline. The controlling ship supplies thrust against the combined mass of both hulls, fuel and mineral cargo. The helm shows the total in tonnes and the available acceleration in m/s². Both ships turn around their shared centre of mass. Hull masses and engine ratings are gameplay estimates.

While waiting for the other owner, select **Cancel request** to withdraw. Once approved, the opposite helm shows **Pair in use**. Either pilot can choose **Own ship** to return to coasting without breaking the connection. Leaving the controlling helm also ends shared flight.

Ranger and Endurance fly independently and each has four passenger seats. Spawning Endurance in flight also spawns a docked Ranger if a fleet slot is free and the shuttle fits clear of other ships at least 40 m above the terrain. Endurance has a walkable central cabin and a [centrifuge you can reach from a docked Ranger](SERVER_SETUP.md#board-and-fly-a-shared-ship). Allow 64 m of clear space for the ring when placing it on the ground.

![Docking request with both ships and the clearance terms](models/DockPopup.png)

Both interior door panels on the receiving ship show an [amber DOCK REQUEST indicator](models/DockRequest.png) to the owner. Hold **F** at either panel and click a response. A quick tap still operates the hatch.

### Endurance crew quarters

Press **E** at the amber bay to ride through the swivel and [illuminated spoke](models/Endurance-Spoke.png). All twelve modules share one continuous aisle. Four [observation lounges](models/Endurance-Observation.png) alternate with galleys, hydroponic shelves and [bunks with medical cabinets](models/Endurance-Crew.png). At a galley, cleared crew can press **E** for juice or **Shift+E** for fruit.

![Endurance galley and hydroponic shelves](models/Endurance-Galley.png)

On the Endurance sled, crew elevator, vehicle bay tram and [sky lift](models/Meridian-Lift.png), use **WASD** to move and **Space** or **J** to jump. Steer toward an open landing to hop off. The separate docking cradle keeps the suit restrained while it passes between ships.

### Airlocks and card readers

The [Ranger and Endurance connection](models/Ranger-Endurance.png) joins the [Ranger floor port](models/Ranger-Port.png) to the [Endurance aft airlock](models/Endurance-Airlock.png). On small ships the [closed deck panels](models/Explorer-Closed.png) slide apart for the [docking lift](models/Vesper-Open.png). Connecting the floor port leaves the rear EVA doors and ramp alone.

![Closed airlock with separate controls and a reader](models/Airlock.png)

With the ship parked and powered down, hold **F** beside the large panel on the door frame. Scroll and left-click **Open doors** or **Close doors** to move the pressure doors. **Enable ramp** and **Disable ramp** extend or retract the crew ramp independently. Keep the threshold and ramp clear. The panel shows when the door is moving or locked. The smaller reader shows **PASS** or **LOCK** for your own access.

[Open airlock](models/AirlockOpen.png) | [Outside](models/HatchControl.png) | [Inside](models/HatchInside.png) | [Locked](models/HatchLocked.png) | [In motion](models/HatchMoving.png)

Anyone can enter through open doors and leave from inside. Use a Crew, Science or Command card to [request access](SERVER_SETUP.md#board-and-fly-a-shared-ship) to seats, amenities, controls and prop placement. Docking also gives the two owners access to each other's ship until undocking. Wayfarer, Meridian and Vespera have a separate cargo reader and a status panel for the pilot-controlled cargo ramp. The original mission craft keep public access.

[Reader details](models/ShipScanners.png) | [Fleet installations](models/HullReaders.png) | [Public craft](models/PublicReaders.png)

Keep future controls on the stationary frame, clear of the door leaves and the boarding path. Reserve the small reader for access and use the larger screen for door actions.

### Flight sticks

All spawnable spacecraft have articulated cockpit controls. While piloting, press **V** for cockpit view. Hold **F** and click the control below the centre display to switch between analogue grips and holographic projections. While holding **F**, drag the left grip to translate or the right grip to steer. Release the mouse to centre the grip. The amber stick follows forward, reverse and lateral input. The cyan stick follows steering and bank. In taxi mode the amber stick shows roll and slide, and the cyan stick shows ground steering. The choice of display is local to the pilot.

![Analogue controls, holographic controls, hangar and lift](models/FlightDeck.png)

### Explorer passengers and Wayfarer cargo

![Four Explorer seats and Wayfarer cargo ramp and deck](models/CabinAndCargo.png)

Walk down Explorer's aisle, face either of the two seats on each side, then press **E** to sit. Press **V** to change view and **E** to stand. The host reserves each seat for one passenger. The pilot can keep flying.

![Wayfarer in profile, plan and three-quarter view with rear gate open](models/Wayfarer.png)

Land Wayfarer on level ground. While piloting, press **I** to lower or raise the loading ramp. Drive a vehicle up the ramp or taxi a grounded ship near the carrier using **W / S** to roll, **A / D** to turn and **Q / E** to slide. Move fully onto the 40 × 48 m deck. Keep the hinge clear and close both ramps before takeoff. Land, lower the loading ramp and reverse to unload.

### Wayfarer observation deck

Hold **Y** to release flight control. Walk aft to the lit chevrons in the lower cabin and press **E** to ride the lift. The upper deck has four forward-facing seats, a panoramic lounge, a galley and two private sleeping cabins. Walk to the front of a seat and press **E** to sit or stand. Use **E** on the lift pad to return to the flight deck.

![Wayfarer panoramic lounge, bedroom, galley and seat view with an illustrative orbital backdrop](models/WayfarerLiving.png)

### Solenne living quarters

[Tour the Meridian and Vespera yachts](../README.md#inside-the-solenne-yachts) to see the two bridge consoles, private bedrooms and combined bath and rainfall shower. The upper suites share the same three sleeping positions. Meridian features a gold wave relief and teal upholstery. Vespera pairs a copper sunburst with crimson velvet.

![Walkable Solenne interiors](models/Solenne.png)

Aurelia pairs ivory and teal upholstery with brass inlays, a backlit island panorama and a marble tea bar. Nocturne pairs plum upholstery and dark wood with copper trim, an eclipse relief and an espresso bar. [Compare the lounges and wall art](models/SolenneArt.png).

Both salons have a central skylight, pendant lighting, a [screened berth and fitted galley](models/SolenneDetails.png). Each bed has three sleeping spots. Hold **F** at the side of the bed and select **Sleep** for the nearest available spot. The menu shows how many places are free. Press **E** or **Space** to wake. Try the champagne and snacks at the lounge tables, then visit the galley for soda and the chocolate fountain.

### Strata Works mining

Power up with **U** if needed. At 30 km altitude or above, press **I** to survey a nearby cluster. Aim at a rock within 160 m and hold **J** or the captured left mouse button. The display tracks iron, nickel and water ice. Prospector extracts 50 kg/s into a 2,000 kg hold. Borealis extracts 100 kg/s into a 12,000 kg hold.

Each player surveys a local asteroid cluster. Resurveying the same nearby cluster preserves depletion. The mineral manifest travels with the ship in multiplayer. The game has no ore unloading or trading yet.

## Vesper fighter

![Vesper fighter in profile, overhead, studio and dual laser views](models/Vesper.png)

Near a solid planet or moon, hold **Tab**, type **Vesper**, then press **Enter**. The Explorer remains the default **P** ship. The Vesper shares its walkable cabin, boarding ramp and pilot controls. Take flight control and press **U** if the ship is powered down.

Hold **J** or the **left mouse button** with the cursor captured to fire paired pulses. The sight follows the ship's forward direction in cockpit and chase views. Cyan means clear, yellow means a ship is lined up and orange confirms a hit. In solo flight, choose **Practice ship** from the Tab catalog to place a stationary Explorer ahead. Select it again to reset the exercise.

Each paired pulse counts as one hit and removes 12.5 percentage points of hull health. A pristine ship loses power after six hits and is destroyed after eight. Multiplayer uses host-confirmed damage. Update the host and all clients together.

## Surface vehicles

On dry, level ground, hold **Tab** and select a vehicle. Click to deploy or right-click to preview. Press **Shift+M** to pack up. Approach the deployed vehicle and press **E** to drive. Use **WASD** to steer and move, **Space** to brake and **E** to leave the vehicle.

![Meridian expedition rover and Pioneer survey rover](models/Rovers.png)
![Kestrel trail bike and Flux speeder](models/Bikes.png)
![Atlas cargo crawler and Scout sampling robot](models/Utility.png)

Each vehicle has two meshes. The close view shows individual tyre treads, fittings and instruments. At a distance the renderer switches to a lighter mesh based on projected size. The astronaut and chase camera use the same collision geometry across both levels of detail. Freecam can pass through the models.

## Explorer

![Explorer side, top, forward quarter and passenger seating](models/Explorer.png)

![Explorer cabin from the ramp, airlock from the helm and instrument panel](models/Cabin.png)

![Empty helm, seated pilot, passenger view and first-person controls](models/PilotSeat.png)

At the front of the aisle, press **E** beside the pilot chair or hold **F** and select **Sit at helm**. Once seated, hold **F** and click **Flight control** on the centre display. Press **E** to stand up before taking control. Once piloting, hold **Y** or hold **F** and click **Exit seat** to resume walking.

The cabin has 2.65 m from deck to ceiling. The side seats leave a central aisle leading to the flight consoles. Cool overhead strips, warm coves and illuminated floor guides light the path from the airlock to the helm.

The Explorer has two main engines, four lift jets, two braking jets and eight manoeuvring jets. The flight controller drives each group from the applied thrust vector. The exhaust expands in thin air and forms a tighter column in dense air. The bright exhaust is a visual effect. The flight simulation computes acceleration separately.

![Explorer hatch closed, half open and fully open, plus the four lift jets](models/ExplorerSystems.png)

Two leaves on each side of the hatch slide into separate tracks behind the fixed keypad housings. Run `--explorer-check <directory>` for the studio views, hatch travel, animated exhaust, braking and cutoff. The simulation checks cover the full door sweep and probe the centre and rim of each nozzle at both detail levels.

## Onboard lighting

![Explorer, Wayfarer, Aurelia and Nocturne with hardware ray tracing and no direct sunlight](models/CabinDXR.png)

These DX12 views were rendered on an RTX 4080 Laptop GPU in a standalone scene with a studio sky. They include both the local fixture lighting and ray-traced transport.

The [Ranger and Endurance study](models/MissionLights.png) shows approach lights and both cockpits. The [fleet study](models/CabinLights.png) shows Explorer's passenger seats, Wayfarer's two decks and both Solenne suites. The interior views use the actual OpenGL meshes and shaders with direct sunlight disabled and a studio sky.

The lamps move with the ship. Their light falls off with distance and responds to the receiving material. With DX12 hardware ray tracing enabled, the scene shares twelve area lights between ships and other local sources. A diffuse ray can hit a surface outside the camera view. The renderer checks the path from that hit to the strongest candidate ship light and adds the reflected light if the path is clear. The renderer samples long fixtures at representative points and approximates the material at secondary hits.

## Rendering

| Mesh | Near triangles | Far triangles |
| --- | ---: | ---: |
| Astronaut | 37,240 | 1,804 |
| Explorer | 35,642 | 2,942 |
| Vesper | 25,312 | 3,224 |
| Wayfarer | 94,728 | 11,726 |
| Aurelia | 58,076 | 4,016 |
| Nocturne | 61,196 | 4,128 |
| Prospector | 34,086 | 4,654 |
| Borealis | 44,822 | 6,978 |
| Endurance | 12,868 | 784 |
| Shark | 10,277 | 1,258 |
| Dolphin | 9,764 | 1,208 |
| Turtle | 10,414 | 1,030 |

The meshes change detail with viewing distance or projected size. The counts describe each base mesh. A shared set of flight controls adds 6,604 triangles within 12 m of the helm. The moving lift platform draws separately. Frame time also depends on lighting, screen coverage and the rest of the scene.

## Physically based materials

![Explorer photographed from the same position under two light directions, plus the engines and cabin](models/MaterialLight.png)

OpenGL and DX12 use the same [surface shader](../src/SurfaceMaterial.h). It combines a GGX distribution, height-correlated Smith visibility and Schlick Fresnel. A rough surface spreads the highlight over more viewing angles. Bare metal tints the highlight and has no diffuse component. Paint, fabric and exposed alloy have separate finishes, even when they share a mesh.

The shader expects linear base color, perceptual roughness, metalness and dielectric reflectance at normal incidence. The engine's light intensities already include the Lambert normalization. Emissive displays, lamps and engine cores add radiance independently. The Moon retains its particulate scattering model. Clouds, stars and the accretion disk use their own scattering or emission models.

![Visor, dry ground, grassland, hardware ray-traced rain puddles, city streets and submerged plants](models/WorldMaterials.png)

- Dry regolith and boulders have broad highlights. The reflection pass skips dry terrain. Rain changes the soil finish, with a separate water film on level patches. Grass suppresses puddle formation.
- Plant shading includes light transmitted through leaves, snow coverage, wetness and ambient occlusion. Aquatic surfaces use lower index contrast under water.
- DX12 uses the shaded raster pixel when a secondary ray hits a visible surface. For offscreen hits, it estimates the finish from a representative color, roughness and metalness per draw. Rough materials attenuate sharp reflections.
- The model viewer reads color and scalar factors from OBJ material libraries and FBX materials. For legacy shininess it estimates the corresponding roughness. Use a leading zero for fractional values in MTL files, such as `Pr 0.35`. External texture maps are not imported.

Run `tests\RunSurfaceMaterialChecks.cmd` for numerical checks on a floating-point target before tone mapping. The `--explorer-check` captures include a fixed viewpoint under two light directions. The `--precipitation-check` captures compare wet ground with reflections disabled and enabled. On supported DX12 hardware they also exercise ray-traced puddles.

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

![Walking into the ocean, swimming and diving at Sea Cliff](models/SeaCliff.png)

At Sea Cliff, the same elevation data drives the rendered seabed and the astronaut's footing. The shallow shelf uses a modelled slope that blends into regional bathymetry. Near the camera the terrain grid stays anchored to the planet as the camera moves.

Run `--city-check <directory>` to exercise both New York and San Francisco, including landmark navigation, local relief, bridge water masks, distant rendering, astronaut movement on the Golden Gate Bridge and the transition from walking to swimming and diving at Sea Cliff.

## Interaction

- [Endurance](ENDURANCE_MODEL.md) has a rotating EVA deck, a boarding hatch and a walkable flight cabin.
- In the model viewer, **I** starts or resets the rigid-body preview. **J** applies an impulse. The preview fits the longest model dimension to one metre and uses a box collider and a static floor.
- Astronauts use a swept capsule for walking, jumping and swimming, including outside a parked Explorer. Streets, roofs, bridge decks and landmark geometry stay solid when the camera looks away. Entering astronaut mode from above a roof or bridge places the boots on it. The surface free camera ignores these obstacles.
- Tree trunks, major branches, Martian boulders, seabed rocks and plant stems block the suit. Grass, leaves and thin twigs yield. Nearby birds, marine animals, other players and ships use simplified collision shapes. Contacts use the latest poses, so fast-moving animals can briefly overlap the suit.
- The Explorer uses a horizontal sweep near the surface. Landing on a rooftop in the ship is unsupported.

[Astronaut contact, swimming and boarding captures](models/Astronaut.png)

Run `tests\RunSimulationChecks.cmd` for mesh, seam, flight and contact checks. The application flags `--planet-check <directory>` and `--weather-check <directory>` exercise boarding, lighting, vegetation and wildlife. Use `--shoreline-check <directory>` for the depth occlusion probe and `--raytracing-check <directory>` on DX12 for a blocker hidden from the raster image.
