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

![Side, top and studio renders of seven spacecraft by manufacturer](models/Fleet.png)

Ship metal uses a repeating brushed finish from `src/HullFinish.h`. The renderer generates three UV pairs from local mesh positions before animation. Each tile spans 512 mm at 2 mm per texel. The deck and sides share a fore-aft grain direction. The bow and stern blend into a crosswise projection as their surfaces turn. Model actual joints and service covers in the mesh. The finish supplies only small changes in slope, roughness and colour.

Hold **Tab** to open the spawn menu and release it to close. Click the search box or start typing to keep the menu open after release. Press **Tab** or **Esc** to close the pinned menu. Scroll with the wheel and left-click a thumbnail to spawn immediately. The menu stays open for more surface vehicles or items and closes when you spawn a ship. Click the star on a tile to add or remove a favorite.

To choose the exact spot, stand on dry ground and right-click a thumbnail. You can also place props on a ship's deck if you own the ship or have security clearance. Look around to aim the hologram. Left-click to place it. Right-click or press **Esc** to cancel.

Type a model, maker, role or tag to search. **Shift+Left / Right** cycles manufacturers, **Page Up / Page Down** cycles classes, and **Delete** clears the filters. Use the **arrow keys** to browse the grid and **Enter** to spawn and close.

The **Ship catalogue** has 33 entries for 32 flyable ships, with separate spreads for Zenith and Zenith Onyx. Find it under **Tab → Equipment**, spawn the book and hold **F** to choose **Read catalogue**. Use the arrow keys or scroll to turn pages in first person. Each spread pairs a cabin photo with an exterior view, the ship’s role and operating tips. Press **Tab** while reading to open the fleet index. Search by role, filter by size or maker and choose a card to visit that spread. Values are full-health resale credits.

| Manufacturer | Class | Models |
| --- | --- | --- |
| Halcyon Dynamics | Tender, scout, transport and combat | Wren, Petrel, Kestrel, Vigil, [Explorer](models/Explorer.png), [Vesper](models/Vesper.png) |
| Keelworks | Vehicle and command carriers | [Wayfarer](models/Wayfarer.png), Breakwater, Zenith (standard or Onyx), Halcyon |
| Helios | Survey, atmospheric research and radio astronomy | Albatross, Cirrus, Longwave, Sirocco |
| Northstar | Rescue and research | Kite, Peregrine, Nacre, Kingfisher |
| Solenne | Tourer, yachts and liner | Lyra, [Aurelia](models/Aurelia.png), [Nocturne](models/Nocturne.png), Meridian, Vespera, Solstice |
| Strata Works | Mining and terrain survey | [Prospector](models/Prospector.png), [Borealis](models/Borealis.png), Manta, Sundiver, Ibex |
| Vector | Racing | Shrike |
| Mission fleet | Shuttle and ring ship | Ranger, Endurance |

Select a ship name to see its exterior, or a cabin link for the view aboard.

| Class | Ship | Length × width | Cabin and equipment |
| --- | --- | --- | --- |
| Snub | [Wren](../assets/fleet/catalogue/wren-exterior.jpg) | 13 × 9 m | [One pilot seat](../assets/fleet/catalogue/wren-interior.jpg) and a rear ramp for short trips from a carrier |
| Snub | [Kite](../assets/fleet/catalogue/kite-exterior.jpg) | 14 × 14 m | [Rescue cabin](../assets/fleet/catalogue/kite-interior.jpg) with a jump seat opposite a recovery locker, twin lift ducts and a stern hatch locator |
| Small | [Ibex](../assets/fleet/catalogue/ibex-exterior.jpg) | 19 × 18 m | [Survey cabin](../assets/fleet/catalogue/ibex-interior.jpg) with an observer seat opposite the [mineral archive](../assets/fleet/catalogue/ibex-interior-2.jpg), four lift jets, a landing lidar and an FTL drive |
| Small | [Sirocco](../assets/fleet/catalogue/sirocco-exterior.jpg) | 22 × 23 m | Solo reentry plane with a ceramic belly, live entry guidance and a [walk-through lab](../assets/fleet/catalogue/sirocco-interior.jpg) with [shield samples](../assets/fleet/catalogue/sirocco-interior-2.jpg) and an [inspection bench](../assets/fleet/catalogue/sirocco-interior-3.jpg) |
| Small | [Cirrus](../assets/fleet/catalogue/cirrus-exterior.jpg) | 20 × 26 m | A solo [weather lab](../assets/fleet/catalogue/cirrus-interior.jpg) with a nose boom, wing probes and interstellar drive |
| Small | [Petrel](../assets/fleet/catalogue/petrel-exterior.jpg) | 21 × 18 m | [Four passenger seats](../assets/fleet/catalogue/petrel-interior.jpg) and an FTL drive for scouting distant systems |
| Small | [Lyra](../assets/fleet/catalogue/lyra-exterior.jpg) | 22 × 17 m | [Solo touring cabin](../assets/fleet/catalogue/lyra-interior.jpg), folding stern door with two sliding ramp sections, manual docking and an FTL drive |
| Small | [Kestrel](../assets/fleet/catalogue/kestrel-exterior.jpg) | 23 × 17 m | [Single-seat cockpit](../assets/fleet/catalogue/kestrel-interior.jpg), paired pulse weapons, manual docking and an FTL drive |
| Small | [Shrike](../assets/fleet/catalogue/shrike-exterior.jpg) | 21 × 14.4 m | [Racing cabin](../assets/fleet/catalogue/shrike-interior.jpg) with one seat, a course diagram and manual docking. Press **I** in solo orbit for a timed five-gate slalom. |
| Small | [Peregrine](../assets/fleet/catalogue/peregrine-exterior.jpg) | 25 × 20.4 m | [Four jump seats](../assets/fleet/catalogue/peregrine-interior.jpg), a rear ramp and medical lockers. Bring supplies in your backpack. |
| Medium | [Albatross](../assets/fleet/catalogue/albatross-exterior.jpg) | 30 × 52 m | [Observation roof](../assets/fleet/catalogue/albatross-interior.jpg), solar arrays and twin telescopes. Use an external port. |
| Medium | [Sundiver](../assets/fleet/catalogue/sundiver-exterior.jpg) | 28 × 24 m | [Assay cabin](../assets/fleet/catalogue/sundiver-interior.jpg) with four jump seats, two curved collector arms and an FTL drive |
| Medium | [Vigil](../assets/fleet/catalogue/vigil-exterior.jpg) | 27 × 29 m | [Patrol cabin](../assets/fleet/catalogue/vigil-interior.jpg) with four jump seats, independent dorsal gun, paired pilot guns, manual docking and an FTL drive |
| Medium | [Nacre](../assets/fleet/catalogue/nacre-exterior.jpg) | 32 × 36 m | [Botanical research cabin](../assets/fleet/catalogue/nacre-interior.jpg) with four jump seats, curved observation windows, environmental instruments, seabed landing, assisted docking and an FTL drive |
| Medium | [Kingfisher](../assets/fleet/catalogue/kingfisher-exterior.jpg) | 28 × 34 m | [Ocean survey cabin](../assets/fleet/catalogue/kingfisher-interior.jpg) with four jump seats, curved observation windows, twin keel sensors, a 2 km depth chart, seabed landing, assisted docking and an FTL drive |
| Medium | [Manta](../assets/fleet/catalogue/manta-exterior.jpg) | 38 × 28 m | [Pilot cabin](../assets/fleet/catalogue/manta-interior.jpg), twin collectors and six ore canisters |
| Large | [Longwave](../assets/fleet/catalogue/longwave-exterior.jpg) | 101 × 94 m | [Observation lounge](../assets/fleet/catalogue/longwave-interior.jpg), twin 30 m radio dishes, a drive-on hangar, assisted docking and an FTL drive |
| Large | [Breakwater](../assets/fleet/catalogue/breakwater-exterior.jpg) | 90 × 74 m | [Drive-on hangar](../assets/fleet/catalogue/breakwater-interior.jpg), two crew cabins and an FTL drive |
| Capital | [Zenith](../assets/fleet/catalogue/zenith-exterior.jpg) | 214 × 112 m | Three decks with a stern hangar, FTL drive, glazed promenade and [panoramic bridge](../assets/fleet/catalogue/zenith-interior.jpg) |
| Capital | [Solstice](../assets/fleet/catalogue/solstice-exterior.jpg) | 240 × 124 m | Interstellar cruise liner with 24 seats on the [promenade](../assets/fleet/catalogue/solstice-interior.jpg), a stern hangar and an upper bridge |
| Capital | [Halcyon](../assets/fleet/catalogue/halcyon-exterior.jpg) | 254 × 144 m | [Three-deck flagship](../assets/fleet/catalogue/halcyon-interior.jpg) with arched foils, a stern hangar and an FTL drive |

Search **Onyx** under **Spacecraft** to choose the [satin black Zenith](../assets/fleet/catalogue/zenith-onyx-exterior.jpg). Cyan running lights trace the graphite contours. Both finishes have the same [vehicle hangar](../assets/fleet/catalogue/zenith-onyx-interior.jpg), deck layout, price and flight controls.

### Docking

Hold **Tab** and search **#dock** for all 32 ship designs and the Zenith Onyx finish. Any two can dock, including two of the same model. The practice target cannot dock.

1. Take flight control. Both ships must be airborne near the same body. Fly at least 55 m above the surface with your doors closed and all ramps retracted.
2. Leave a clear approach. Aim for 19–180 m between ships and a relative speed of 12 m/s or less. Hold **F** and choose **Manual dock** on the right display, or press **Alt+D**. Follow the port alignment guide and close to within 35 cm at less than 0.5 m/s with the ports aligned. For assisted approach, carriers, Ranger, Endurance, Borealis, Manta, Sundiver, Nacre, Kingfisher and luxury yachts can use **Auto dock** or **Alt+Shift+D**.
3. Ships with the same owner skip the request. The receiving owner has 30 seconds to respond. Click **Accept** or **Decline** in the popup, press **Alt+Y** or **Alt+N**, or hold **F** at the receiving ship’s interior door panel and select **Accept docking** or **Decline docking**. The receiving owner can also use **Alt+D** at the helm or type `/dock accept` or `/dock decline` in chat. A keycard alone cannot approve docking.
4. Wait for **Docked**. To board the other ship, hold **Y** to leave the controls and use the passage below. To stay at the helm, choose a flight mode on the centre display.
5. Select **Cancel docking** during approach or **Undock** at either helm once the passage is clear. **Alt+D** performs the same action.

| Ship pair | How to cross |
| --- | --- |
| Either ship is Explorer, Vesper or Ranger | Walk aft onto the centre of the floor hatch or to the end of the other ship’s rear ramp. The lift boards one rider automatically. You can also press **F** or **E** at the pad. Look around during the ride and walk forward into the next cabin. |
| Two carriers (Wayfarer, Breakwater, Longwave, Meridian, Vespera, Zenith, Solstice or Halcyon) | Walk through the full-width cargo opening. |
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

The [Ranger and Endurance connection](models/Ranger-Endurance.png) joins the [Ranger floor port](models/Ranger-Port.png) to the [Endurance aft airlock](models/Endurance-Airlock.png). From the Endurance flight deck, tap **E** or **F** on the floor hatch to follow the passage to the aft lift. The amber bay farther aft serves the rotating ring. When moored to a station, the floor hatch calls the concourse lift. On small ships the [closed deck panels](models/Explorer-Closed.png) slide apart for the [docking lift](models/Vesper-Open.png). Connecting the floor port leaves the rear EVA doors and ramp alone.

![Closed airlock with separate controls and a reader](models/Airlock.png)

With the ship parked and powered down, hold **F** beside the large panel on the door frame. Scroll and left-click **Open doors** or **Close doors** to move the pressure doors. **Enable ramp** and **Disable ramp** extend or retract the crew ramp independently. Keep the threshold and ramp clear. The panel shows when the door is moving or locked. The smaller reader shows **PASS** or **LOCK** for your own access.

[Open airlock](models/AirlockOpen.png) | [Outside](models/HatchControl.png) | [Inside](models/HatchInside.png) | [Locked](models/HatchLocked.png) | [In motion](models/HatchMoving.png)

Anyone can enter through open doors and leave from inside. Use a Crew, Science or Command card to [request access](SERVER_SETUP.md#board-and-fly-a-shared-ship) to seats, amenities, controls and prop placement. Docking also gives the two owners access to each other's ship until undocking. All carriers have a separate cargo reader and a status panel for the pilot-controlled cargo ramp. The original mission craft keep public access.

[Reader details](models/ShipScanners.png) | [Fleet installations](models/HullReaders.png) | [Public craft](models/PublicReaders.png)

Keep future controls on the stationary frame, clear of the door leaves and the boarding path. Reserve the small reader for access and use the larger screen for door actions.

### Flight sticks

The three physical screens take their readings from the ship, including when a passenger watches the helm. The left panel shows actual main and lift output as percentages. The centre horizon rolls and pitches against a fixed aircraft symbol. Speed is relative to the rotating body and altitude uses its mean radius. On the right, the compass turns under a fixed index beside signed vertical speed. Heading is unavailable at the poles and in vertical flight. Without a planetary reference the displays mark unavailable readings with dashes. Press **U** to switch power.

All 32 ships have articulated cockpit controls and project flight instruments when powered. While piloting, press **V** for cockpit view. Hold **F** and click the control below the centre display to switch between analogue grips and holographic projections. While holding **F**, drag the left grip to translate or the right grip to steer. Release the mouse to centre the grip. The amber stick follows forward, reverse and lateral input. The cyan stick follows steering and bank. In taxi mode the amber stick shows roll and slide, and the cyan stick shows ground steering. The choice of display is local to the pilot.

![Analogue controls, holographic controls, hangar and lift](models/FlightDeck.png)

### Explorer passengers and Wayfarer cargo

![Four Explorer seats and Wayfarer cargo ramp and deck](models/CabinAndCargo.png)

Walk down Explorer's aisle, face either of the two seats on each side, then press **E** to sit. Press **V** to change view and **E** to stand. The host reserves each seat for one passenger. The pilot can keep flying.

![Wayfarer in profile, plan and three-quarter view with rear gate open](models/Wayfarer.png)

Land the carrier on level ground. Press **I** at the helm or hold **F** beside a hinge and choose **Lower stern ramp**. Leave 12 m clear behind the hinge and wait 5.5 seconds for the 38 m wide ramp to settle. Drive a rover aboard or taxi a grounded ship using **W / S** to roll, **A / D** to turn and **Q / E** to slide. Check the wings and tail for clearance before proceeding. Move fully onto the 40 × 48 m deck. Keep the hinge clear and close both ramps before takeoff. Land, lower the loading ramp and reverse to unload.

On [Wayfarer](../assets/fleet/catalogue/wayfarer-exterior.jpg), follow the overhead lights to one of four numbered bays in the [hold](../assets/fleet/catalogue/wayfarer-interior-4.jpg). Upstairs, look opposite the galley for the [loading plan](../assets/fleet/catalogue/wayfarer-interior-2.jpg) before entering the [observation lounge](../assets/fleet/catalogue/wayfarer-interior.jpg).

### Wayfarer observation deck

On Wayfarer or Breakwater, hold **Y** to release flight control. Walk aft to the lit chevrons in the lower cabin and press **E** to ride the lift. The upper deck measures 18 m across and 26 m from the aft wall to the observation windows. Walk along either side of the galley to reach the lounge, where a curved glass bow wraps around four forward-facing seats. The two private sleeping cabins are aft. Walk to the front of a seat and press **E** to sit or stand. Use **E** on the lift pad to return to the flight deck.

![Earlier Wayfarer lounge, bedroom, galley and seat view with an illustrative orbital backdrop](models/WayfarerLiving.png)

### Solenne solo tourer

**Underwater survey** is available on Kingfisher and Nacre. Close both the hatch and ramp and release any docking link. Descend into the water with **Ctrl**. The helm switches to a depth chart and shows the clearance beneath the landing gear. In water, **WASD** moves parallel to the surface even if you pitch the cockpit down. Release the controls to brake and hover. **L** settles the landing gear on the mapped seabed. Press **Space** to ascend. The pressure lock releases once the hull clears the water.

**Cirrus** reads the local weather column up to 16 km above the reference radius. Headwind, tailwind and crosswind use the hull’s horizontal bearing. A vertical climb leaves only wind speed. The drift arrow points downwind. The wind tunnel and the three stowed dropsondes are display models.

**Ship catalogue** photographs use the shared flight meshes. Press **1** to inspect the exterior, **2** to cycle through cabin photographs or **B** to open the technical drawing. Each drawing includes a cutaway, plan, profile and the overall dimensions with gear retracted. On the carriers the drives project aft of the hangar gate, so the overall length exceeds the gate-to-bow length listed in the table. Run `tools\ExportBlueprints.cmd` after a geometry change to regenerate drawings. To update one ship, append its catalogue ID.

Both launchers display the same photographs. To refresh them, build the staged pair and use a DXR-capable GPU. Run these commands from the project root in CMD.

```bat
if not exist build\staged\checks\catalogue-dxr mkdir build\staged\checks\catalogue-dxr
build\staged\bin\Render-Engine-DX12.exe --catalogue-check build\staged\checks\catalogue-dxr > build\staged\checks\catalogue-dxr\verify.log 2>&1
if not errorlevel 1 powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools\ExportFleetPhotos.ps1
```

The capture uses Ultra settings at native 3960 × 2160 with DLSS off. Each photograph must contain solid geometry and complete a hardware ray pass. The exporter checks the run and scene validation log before replacing any photos. Set framing in `tools/FleetPhotos.csv` in 1980 × 1080 coordinates. A zero crop selects the centred 16:9 frame. The exporter keeps every pixel in the doubled crop. Rebuild staged to deploy the photos and check framing in the reader.

**Loading ramps** extend a recessed end section as the stern gate lowers. The first half of the motion releases the seal and lifts the sliding tread flush. The second half lowers the 12 m ramp to the ground. Collision uses the same gate angle and sliding offset as the visible mesh.

**Skin lighting** uses an estimated thickness attached to each exposed skin vertex. The backlight response is strongest through cartilage and fingers. Toggle **Settings > Performance > Skin subsurface scattering** to compare the character editor and game lighting. OpenGL and DX12 share the same material code.

**Kite** carries a pilot and one passenger on local rescue trips. In multiplayer, the airborne helm shows the nearest free EVA suit within 2 km. The marks on the dial show the direction from the hatch. Read the vertical offset separately. Bring the ship to the astronaut, match velocity and grant boarding access as usual. Once aboard, the passenger can look at the jump seat and press **E**. The rescue locker is decorative. Kite has manual docking, no weapons and no FTL drive. It sells for 9,800 credits at full health.

**Lyra** has one pilot seat, a full-health resale value of 42,000 credits and no weapons. Stand clear of the stern, open the hatch and wait for both sliding sections to reach the ground. Walk up the treaded face of the door to reach the helm. Close it from inside before departure. The daybed and travel case are furnishings.

### Solenne living quarters

[Meridian and Vespera](../README.md#inside-the-solenne-yachts) measure 197 m from the aft cargo hinge to the twin bows, with an 86 m beam. Meridian is widest amidships. Vespera has swept shoulders that broaden toward the stern. The forward hulls leave a channel below the promenade so the lower docking pilot can see ahead.

Meridian alone has four silver engine housings with split outlets. The two slots in each housing share a thrust axis and brighten together as the pilot adds power.

Step into the glass passenger lift, hold **F** and click a row. **L** opens onto reception, **1** serves engineering and guest rooms, **2** opens onto the pool promenade, and **3** serves the crew quarters and boardroom. Only the owner and members of the owner’s fleet or party can stop at **3**. A keycard alone does not grant access. Guests can use the other floors.

The working deck numbers below run from the bridge down to loading. The passenger lift numbers count up from the lobby. Separate command and cargo lifts connect to the bridge and the loading ramp.

| Deck | Where to go |
| --- | --- |
| 1 | Panoramic helm, low navigation projector, casino, bar and spa |
| 2 | [Gunner stations](../assets/fleet/catalogue/meridian-interior-9.jpg) and live analytics around the raised chart. Use **V** for the optic and **J** to fire. |
| 3 | [Captain’s quarters](../assets/fleet/catalogue/vespera-interior-4.jpg), [office](../assets/fleet/catalogue/meridian-interior-12.jpg), crew accommodation, planted garden and [twelve-seat boardroom](../assets/fleet/catalogue/meridian-interior-10.jpg) |
| 4 | Pool and sun loungers, dining and wine, VIP suite, disco and bar |
| 5 | [FTL engineering](../assets/fleet/catalogue/meridian-interior-11.jpg), workshop, cargo lockers and guest berths. Check drive power, fuel and hatch status at the console. |
| 6 | [Reception](../assets/fleet/catalogue/meridian-interior-2.jpg), meeting lounges and garage overlook. Both side staircases lead up to deck 5. |
| 7 | Downward-opening stern ramp, loading floor, vehicle parking, tram and docking helm |

Four [guest rooms](../assets/fleet/catalogue/meridian-interior-3.jpg) flank the aisle before the [dining area](../assets/fleet/catalogue/vespera-interior-3.jpg). Beyond the tables, follow the handrails into the [pool](../assets/fleet/catalogue/vespera-interior-2.jpg) opposite the [VIP suite](../assets/fleet/catalogue/meridian-interior-4.jpg). The [dance floor](../assets/fleet/catalogue/vespera-interior-5.jpg) sits between the [DJ booth](../assets/fleet/catalogue/vespera-interior-6.jpg) and the [bar](../assets/fleet/catalogue/meridian-interior-7.jpg) under the curved bow windows.

On deck one, Meridian, Vespera, Solstice, Halcyon and both Zenith finishes share a [23.2 m wide bridge](../assets/fleet/catalogue/meridian-interior-8.jpg). Walk through the lit arch from the casino and around either side console to reach the windows. The low chart projector sits directly ahead of the captain.

Both upper suites have three sleeping positions, a bath and a rainfall shower. Meridian features a gold wave relief and teal upholstery. Vespera pairs a copper sunburst with crimson velvet.

Switch to **Clothes** before using a bed or a bunk. Two players sharing a mattress turn toward one another, bend their knees and wrap an arm around each other. A third sleeper returns everyone to individual resting poses. Single bunks stay independent. To eat or drink in a pressure suit, raise the visor with **Alt+V**.

![Walkable Solenne interiors](models/Solenne.png)

Aurelia and Nocturne have a panoramic canopy that sweeps back from the bow into the skylight. Aurelia pairs ivory and teal upholstery with brass inlays, a backlit island panorama and a marble tea bar. Nocturne pairs plum upholstery and dark wood with copper trim, an eclipse relief and an espresso bar. [Compare the lounges and wall art](models/SolenneArt.png).

Both salons have a central skylight, pendant lighting, a [screened berth and fitted galley](models/SolenneDetails.png). Each bed has three sleeping spots. Hold **F** at the side of the bed and select **Sleep** for the nearest available spot. The menu shows how many places are free. Press **E** or **Space** to wake. Try the champagne and snacks at the lounge tables, then visit the galley for soda and the chocolate fountain.

### Strata Works mining

Power up with **U** if needed. At 30 km altitude or above, press **I** to survey a nearby cluster. Aim at a rock within 160 m and hold **J** or the captured left mouse button. The display tracks iron, nickel and water ice. Prospector extracts 50 kg/s into a 2,000 kg hold. Sundiver extracts 85 kg/s into an 8,000 kg hold and can jump to another system with the ore aboard. Borealis extracts 100 kg/s into a 12,000 kg hold. Manta extracts 150 kg/s into a 24,000 kg hold.

Each player surveys a local asteroid cluster. Resurveying the same nearby cluster preserves depletion. The mineral manifest travels with the ship in multiplayer. The game has no ore unloading or trading yet.

## Vesper fighter

Vesper keeps the central docking lift clear between two recessed capacitor banks. Kestrel routes its aisle around an offset service bench. Vigil uses the volume between its outboard drives for crew.

**Vigil gunner** — From the stern ramp, walk forward along the right side of the aisle to the amber monitor. Press **E** to sit down. With the ship powered, aim with the mouse, pin with **T** and hold **J** or captured left click to fire. The optic covers both sides and the stern. Raise the sight when a wing masks your shot. Press **V** to look around the cabin or **E** to stand up.

![Vesper fighter in profile, overhead, studio and dual laser views](models/Vesper.png)

Near a solid planet or moon, hold **Tab**, type **Vesper**, then press **Enter**. The Explorer remains the default **P** ship. The Vesper shares its walkable cabin, boarding ramp and pilot controls. Take flight control and press **U** if the ship is powered down.

Search **escort** for **Vigil**. The pilot has the tapered nose and two forward guns. The pressure deck widens to 4.9 m between the drives. Four folding seats and a gunner station line the wing roots, leaving a passage down the middle. The two wing engines under the arches supplement the inboard pair. The four drives together deliver 7.2 MN of thrust for a 67.1 t dry ship. Check both tips before closing on a docking port.

To fly the single-seat **Kestrel**, choose **Tab → Spacecraft** and search for **interceptor**. Follow the offset aisle between the service bench and the coolant cabinet to reach the helm. It carries the same paired pulse weapons as Vesper and can also [travel between systems](../README.md#assisted-interstellar-flight).

In cockpit or chase view, the sight scans for the ship nearest the reticle within 6 km. Press **T** to pin the selected ship and **T** again to resume scanning. Pinning keeps the target selected as you turn. Steer the nose and hold **J** to fire paired pulses. With the cursor captured, you can also hold the **left mouse button**. An amber reticle shows a firing solution. A green cross confirms a hit.

When both ships are airborne, aim at the lead circle. Pulses travel at 4,000 m/s relative to the firing ship and reach 2.5 km. A ship crossing your nose at 40 m/s moves about 10 m during a 1 km shot. The circle predicts that motion from the current relative velocity. It moves as the other pilot turns or accelerates.

In solo play, hold **Tab** at the powered helm and choose **Practice ship**. On the ground you get a stationary Explorer. In flight a practice Vesper starts at your velocity, makes an attack pass, banks away and returns. Its pulses cause no damage. Choose **Practice ship** again to restart.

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

An arched ceiling gives the Explorer more headroom along the central aisle. The wall handles sit flush with the lining, leaving room for a suited passenger to pass. At the helm, the windscreen wraps around the bow. Cool overhead strips, warm coves and illuminated floor guides light the path from the airlock to the controls.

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

The meshes change detail with viewing distance or projected size. These counts describe the base meshes from the studio views above. Current cockpit and hull geometry can differ. A shared set of flight controls adds 6,604 triangles within 12 m of the helm. The moving lift platform draws separately. Frame time also depends on lighting, screen coverage and the rest of the scene.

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
