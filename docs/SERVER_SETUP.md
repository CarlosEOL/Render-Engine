# Create a multiplayer server

[Back to documentation](../README.md#documentation)

OpenGL and DirectX 12 players can join the same session. Use the **same build** on the host, dedicated server and all clients. Update everyone together. Direct IP sessions have no account authentication or encryption. Use a trusted network.

RPLL shares directional scorch marks on each ship. Earlier builds use a different packet layout. The host separates pilot fire from the dorsal gunner’s shots. The host checks the seat claim, ship access, power, firing interval and wing clearance for each gunner shot. Update existing servers and clients together before testing new ships or supplies. Health records stay local. Players who witness a death retain a visual copy of the body for the session.

| Choose this mode | Who can play | Who controls time |
| --- | --- | --- |
| [Host and play](../README.md#host-or-join-from-the-menu) | The host and up to seven guests | The host uses **< / >** to select 1×, 60× or 1,000× while guests are connected. |
| Dedicated server | Up to seven players, including anyone who joins from the server computer | The server runs in real time without a graphics window. |

## Read player ping and location in CMD

During a session, CMD shows each player's round-trip time, number, name and location on one line.

```text
Ping  0 ms  [1] Horizon (host)  |  Earth / Solar System
Ping  24 ms  [2] Nova  |  Miller's planet / Gargantua  |  Meridian
```

Your row comes first. Dedicated servers list only connected players. **-- ms** means the game is waiting for a fresh ping measurement. Free cameras show a nearby planet or moon when in range and the system name in open space. Pilots and passengers see the ship name after the location until they step off. Rows refresh in place and clear when players leave.

Owners can hold **F** at the helm and select **Rename ship**. The name appears for everyone aboard in CMD and on other players’ ship markers. A blank name restores the model name. Selling or dismissing a ship clears its name.

## World clock

The first guest joining starts a paused clock and caps faster speeds at 1,000×. The world keeps running even when the host opens the main menu. Guests follow the host's speed. A dedicated server runs at 1×.

Astronaut mode applies the same limit when playing alone. **Space** jumps on solid ground. Wear a space suit and press **C** on foot to toggle the flight pack. In free fall and zero gravity, use **WASD** for thrust and hold **Space** to rise or **Ctrl** to descend. Under gravity, the armed pack brakes a fast fall automatically. After the last guest disconnects, you can pause and use higher speeds again once you leave Astronaut mode.

## Graphics on each computer

Each player controls their own **View** and **Performance** settings, including the host. Changing the frame cap, black hole resolution, ray budget, HDR, weather effects, or DX12 ray tracing and DLSS only affects your window. The dots in **Performance** show your selected frame cap, resolution and ray budget.

The host controls the world clock. You can see another player's flashlight beam without changing your own flashlight settings.

## Share an internet address

1. Choose **Multiplayer → Host LAN / direct IP**. The menu tries port `27840` first and picks a free port if it is busy. The panel checks existing router rules through UPnP. Reopen it with **Multiplayer → Server Management → Server addresses**.
2. The game uses a rule automatically when both UDP and TCP on one internet port lead to this PC's current server port. If the router forwards `41000` to `27840`, internet guests use `41000` and LAN guests use `27840`.
3. If a different local port is listed, select **Use port** only if the rule is intended for this game. You can change local ports before players connect. If the port is busy, the original server keeps running.
4. Choose **Find IP** to request your public IPv4 address from [ipify](https://www.ipify.org/). Choose **Copy** next to the internet address and send the full `IPv4:port` privately. Finding the address does not verify connectivity.

The game leaves your router and firewall settings unchanged. Some routers hide manual rules or have UPnP disabled. If the panel finds no match, check your router for rules forwarding **UDP** for gameplay and **TCP** for chat to the host's LAN address. Allow both protocols through the host firewall. The invite assumes the same port on both sides unless the game detects a translated port. If your manual rule uses a different external port, share that port with your friend.

For a shared LAN or VPN, copy the matching **Local network** address instead. No public IP lookup is needed.

While hosting, **Server Management** replaces **Host LAN / direct IP**. It lets you reopen the addresses panel, copy the first LAN address, copy the internet address after lookup, show players, [manage moderators](#market-and-moderators) or stop the server. Stopping the server disconnects guests and restores the hosting option.

The console updates your position in place after startup. The rows below it show the server status, player count, first local address and, after **Find IP**, the internet address. Use the address panel to choose another network adapter. You can keep the top menu open while the simulation and multiplayer session run.

## Start a dedicated server

Open PowerShell in the repository root and run **one** command for your [build](../README.md#native-dx12-and-opengl-builds). The commands below use the signed release. For local testing, use `build\staged\bin` and run the same build on every client.

**OpenGL**

```powershell
.\build\current\bin\Render-Engine.exe --server
```

**DirectX 12**

```powershell
.\build\current\bin\Render-Engine-DX12.exe --server
```

Wait for `Planetorium dedicated server listening on UDP and TCP 27840`. Keep that terminal open. Press **Ctrl+C** there to end the session.

The server prints local addresses. Add `--public-address` to check the router for existing forwards to the listening port and request the public IPv4 address from ipify. To listen on a different port, use `--server --port 27841 --public-address`.

## Join and verify the connection

1. Use the address the host shared. To play on the dedicated server computer, use `127.0.0.1` with the local port.
2. Open **Planetorium**, choose **Solar System**, then select **Multiplayer → Join by IP**. Paste the address and press **Enter**. You can also choose **Join IP address from clipboard** or launch with `--join 192.168.1.10:27841`. An explicit port in the address overrides the default or `--port`.
3. Wait for the window title to change from **Connecting...** to **Online**. Press **Enter**, type `/players` and press **Enter** again. Use [chat and teleport commands](../README.md#meet-players-and-chat) to meet another player.

## Fleet parties

Your first active ship starts a fleet if you haven't joined one. You can belong to one fleet per session. You can join without a ship, and any ships you own or deploy later follow you. Each owner keeps control of their ships, access cards and pilot permissions.

1. Press **Enter** and type `/players` to find a fleet leader. Use `/fleet join Nova` or `/fleet join 2` to join by name or player number.
2. Type `/fleet` to see the leader, members and each member's active ship count. Membership automatically connects you to party chat. Press **Shift+Enter** to talk to the fleet, or use `/p` or `/party` followed by your message in session chat.
3. Use `/fleet leave` to leave with your ships, or join another fleet directly. If you own ships, leaving starts your own fleet again. If the leader leaves, disconnects or loses their last ship, another ship owner in the fleet takes over. The fleet disbands when no owner remains.

The fleet gets a notice when a member joins, leaves or disconnects. When someone outside the fleet boards, everyone in the fleet sees the boarder's name, the ship owner and the custom ship name or model. When a fleet member boards a teammate's ship, only the owner gets the notice. Press **F12** to toggle your own boarding announcements. This leaves party messages and membership notices enabled.

During EVA, fly through a fully open hatch to board. You can keep floating in zero gravity. The suit carries its velocity relative to the new ship, so hold **Backspace** with the flight pack enabled to match speed before entering. A fast entry can cause an impact inside the cabin. Changing between floating, walking and ragdoll on the same ship does not repeat the boarding notice.

## Local weather

As the in-game host, enter a planet’s atmosphere and use `/weather rain`, `/weather snow`, `/weather thunderstorm`, `/weather blizzard` or `/weather clear`. The area extends 20 km around your location when you send the command. It stays fixed on that planet when you move. Players joining later receive the same setting.

A new command replaces the previous area. Use `/weather auto` or `/weather reset` from anywhere to restore the forecast. This command is reserved for the in-game host. Moderators and dedicated server clients can’t set weather.

## Market and moderators

On foot, press **I** to see your credits and tokens in **Inventory**. Both balances update while the panel is open, including grants from the host or a moderator. Open **Multiplayer > Market** to see sale prices and ship numbers. Sales pay credits.

**Protected market (default).** The host verifies mined ore before crediting a sale. A cargo total reported by a client alone cannot establish ownership. Choose one of your ships and sell all its ore or select a single resource. Iron pays 4 credits per kg, nickel pays 9 and ice pays 2.

**Solo and sandbox sales.** To enable sales of spawned items and empty ships in multiplayer, start the game with `--host --sandbox-market` or the dedicated server with `--server --sandbox-market`. Use this option only for trusted private play. Players can repeatedly spawn free items and ships and sell them for credits. Solo play allows these sales without a flag.

- **Held items** - Hold a mineral sample or weapon and select its price in the menu.
- **Empty ships** - Undock, land and sell any ore first. Unload cargo, vehicles and companions. Have everyone disembark, including the pilot. Select the hull to see its value based on model and condition. **Confirm ship sale** removes it from your fleet.

In multiplayer, press **Enter** to open chat. Use the ship numbers in **Market** for sales and the player numbers in `/players` for grants.

| Command | Result |
|---|---|
| `/balance` | Show both balances. |
| `/market` or `/sell` | Show sale commands and ore prices. |
| `/sell held` | Sandbox only in multiplayer. Sell the mineral sample or weapon in your hand. Use `/sell raw` or `/sell weapon` to restrict the sale to that item type. |
| `/sell ore 2` | Sell all ore from your ship #2. |
| `/sell iron 2 10` | Sell 10 kg of iron from ship #2. Substitute `nickel` or `ice` as needed. Omit the quantity to sell all of that resource. |
| `/sell ship 2` | Sandbox only in multiplayer. Sell empty ship #2 immediately, without the menu confirmation. |

Only the host can manage roles. Open **Multiplayer > Server Management > Add Moderators** and choose **Add** beside a connected player. Reopen the list and choose **Remove** beside a moderator to revoke access.

Only the host (admin) and moderators can use `/addcurrency <credits|tokens> <player name or number> <amount>`. Enter a positive whole amount. For example, `/addcurrency credits Red Dune 500` gives Red Dune 500 credits and `/addcurrency tokens 2 10` gives player #2 ten tokens.

Balances and moderator roles last for the current connection. Changing your display name keeps them. Disconnecting or stopping the server clears them. There are no persistent accounts. Solo play uses a separate wallet until you close the application. Dedicated servers have no in-game host to assign moderators, and joining does not grant admin rights.

## Landing and astronaut rescue

Use **G** to travel to a landable planet, moon or surface site. On arrival the camera follows the object's motion and rotation. Move toward the surface as usual, or press **Shift+R** to release the camera.

On dry ground or on foot aboard a ship, including Endurance, press **X** to go limp. Press **X** again to get up. The suit falls to the deck when parked or hovering and drifts in free fall unless artificial gravity is on. At the helm of a spawned ship, **X** still starts a powered escape.

You can carry another player on the surface or aboard the same spawned ship. Player rescue is unavailable aboard Endurance. Approach within 2.5 metres, face the fallen player and hold **F**. Click **Carry on back** or **Carry over shoulder**. Release **F** without clicking to cancel.

The carrier can hold **F** again to switch positions or choose **Set down**. Either player can press **X** to end the carry. The passenger stays down until they press **X** to stand. The host prevents competing pickups and releases the passenger if the carrier disconnects.

To carry someone onto a landed ship, ask the pilot to power down and open the doors and crew ramp. Wait for both to finish moving before walking up. Inside the cabin, use **X** or hold **F** and click **Set down**. The passenger stays aboard and moves with the ship.

Each player can have one [companion](../README.md#companions). Hold **Tab**, search for `baby` and select a human baby boy or girl to adopt an NPC. Adult astronauts can press **N** with empty hands to scan wildlife. The pod closes when incubation starts and opens after 60 real seconds. **N** also checks companion status. **Shift+N** cancels incubation or releases your companion.

Carry your companion or face them nearby, then hold **F**, scroll and left-click a command. Release **F** or right-click to cancel. **Pick up**, **Set down**, **Follow** and **Stay** also work aboard a shared ship. While carrying aboard, look down and hold **F** or hold **Shift+F** to prioritize companion controls. **Find food** (fallen mammals) and **Hunt** (live adult wild mammals) work only on the surface.

Other players can see your companion on your suit or the vehicle you drive. Vehicle ownership and seat permissions stay the same.

**Player interactions** work on dry ground or the same ship deck. Face a standing player within **2.5 metres**, hold **F**, scroll and left-click **Hold hands**, **Kiss** or **Procreate**. The recipient has **12 seconds** to hold **F** and choose **Accept** or **Decline**. The requester leads when holding hands. Either player can hold **F** to **Let go** or **Stop**. Both avatars must be adults for **Kiss** or **Procreate**. Completing **Procreate** gives the requester a human baby if their companion slot is free.

## Share ships, vehicles and cargo

Hold **Tab** to browse the [spawn menu](MODELS.md#fleet-catalog) and release it to close. Click the search box or start typing to pin the menu. Press **Tab** or **Esc** to close it. Search by name or combine tags such as `#vehicle #rover` or `#prop #storage`. Left-click a thumbnail to deploy immediately, or use the **arrow keys** and **Enter**. While standing on dry ground, right-click a thumbnail to aim a hologram. Left-click to place it. Right-click or press **Esc** to cancel.

The host enforces separate spawn limits of **10 grounded ships** and **3 ships in space** per player. The shared fleet also has 20 slots for ships, vehicles and active surface stations. Loose props use separate storage and sync to joining players. Local placements have no fixed count. Multiplayer limits each owner’s serialized prop data to 16 MiB. The host sends changes in small batches, so players joining a large scene may see props appear gradually. Press **Z** to undo your latest spawn, including loose props and cabin items. Using a table or picking up a prop preserves the original spawn order. If another player is aboard your ship, they must leave before you can undo it. Undoing your own ship in flight puts you in free fall with your velocity at release. A player's objects leave the session when that player disconnects.

Search **casino** under **Tab → Props**. Hold **F** near a game to see its controls. Each machine shares one spin at a time. Each card table supports four players. Choose free practice or a 10-credit stake, then wait for friends to join before dealing. Paid five-card draw needs at least two players. The host deals the cards, keeps poker hands private until showdown and settles the hand after 45 seconds. Walking away forfeits the hand.

Drivers, pilots and passengers can look around without steering in any surface vehicle or spacecraft. Hold either **Alt** key and move the mouse. Release **Alt** to recenter.

Use matching builds for multiplayer damage. The host resolves hits on players, surface vehicles and ships. A suit at zero health falls down and recovers when its player gets up with **X**. Wildlife still uses the planet simulation. Each player's environmental audio setting controls the new sound effects.

### Vesper, Kestrel and Vigil targeting

Vigil carries a pilot, a gunner and four passengers. Give your gunner seat access. They can press **E** at the amber monitor between the starboard seats to use the roof camera while the pilot flies and fires the forward pair. **V** switches to the cabin without releasing the claim. **E** releases it. The host tracks a separate firing interval for each weapon station.

Every powered ship projects flight instruments for the pilot. In Vesper, Kestrel and Vigil, the sight automatically selects the ship closest to the reticle. Press **T** to pin it, or **T** again to scan for another ship. Aim at the lead circle and hold **J** to fire. With the cursor captured, you can also hold the **left mouse button**.

When both ships are airborne, the host accounts for relative velocity and pulse travel time before deciding which hull the shot intersects first. A green cross confirms a hit. Pinning a ship only changes your sight. Another ship can cross the firing line. The [practice opponent](MODELS.md#vesper-fighter) is available in solo play only.

### Board and fly a shared ship

Use matching builds on the host and clients. Anyone can walk through open ship doors. Visitors can press **E** at the inside hatch to open the way out and hold **F** to extend the ramp. Seats, amenities, ship controls and prop placement require clearance.

To compare ships before boarding, spawn the **Ship catalogue** under **Tab → Equipment** and choose **Read catalogue** with **F** held. The [fleet guide](MODELS.md#fleet-catalog) includes cabin photos of Wren, Ibex, Sirocco, Petrel, Kestrel, Vigil, Nacre, Kingfisher, Shrike, Longwave, Manta, Breakwater, Solstice and both Zenith finishes. Choose **Zenith Onyx** in the Spawn Menu for satin black armour and cyan running lights. Boarding and crew permissions work the same on either finish. Fleet boarding alerts and player locations use the ship’s custom name if the owner has given it one. Otherwise they show the model name, including **Zenith Onyx** for the black finish.

**Shrike** supports multiplayer flight and manual docking. Its timed orbital slalom is available in solo play only.

- **Visitor** — Hold or wear a Crew, Science or Command card and press **Shift+E** at the [small reader](models/HatchControl.png). From outside a closed hatch, **E** also scans the card. At an open hatch, **E** lets you board. The owner has 30 seconds to respond.
- **Owner** — Press **Page Up** to approve or **Page Down** to decline. Press **Shift+E** at your reader to clear guest access for that ship. Approval expires when the ship is replaced or the guest disconnects.
- **Docking** - Hold **F** at the helm and choose **Manual dock** (**Alt+D**) or, on a higher-tier ship, **Auto dock** (**Alt+Shift+D**). The host checks the initiating ship’s equipment. Ships with the same owner skip the request. The receiving owner has 30 seconds to respond. Click **Accept** or **Decline** in the popup, press **Alt+Y** or **Alt+N**, or hold **F** at the receiving ship’s interior door panel and select **Accept docking** or **Decline docking**. The owner can also press **Alt+D** at the receiving helm or type `/dock accept` or `/dock decline` in chat. The two owners have clearance on each other's ship from lock to release. Other visitors still need individual approval to use ship features.

- **Shared flight** - Hold **F** at either helm and choose **Docked pair** on the centre display. When the ships have different owners, the other owner approves flight separately with **Alt+Y** or declines with **Alt+N**. The requester can select **Cancel request** while waiting. One pilot at a time can steer both ships. Select **Own ship** at either helm or leave the controlling helm to coast together.

See the [docking guide](MODELS.md#docking) for approach distances, port controls and passage locations. Both players must be off their ships to use `/tp` or **Ctrl+J**. **Ctrl+J** requires free camera. On foot, use `/tp` to meet someone on the same planet.

On Wayfarer, Breakwater, Longwave, Meridian, Vespera, Zenith, Solstice and Halcyon, press **I** at the helm while parked to operate the stern ramp. From inside, outside or in EVA, stand beside a hinge or beyond the ramp’s reach. Hold **F** and select **Lower stern ramp** or **Raise stern ramp**. The ramp spans 38 m and reaches 12 m aft. Keep everyone clear for the full 5.5 seconds of travel. Park vehicles fully inside the marked bays before sealing the hangar. At the forward end of the parking bay, step onto the cyan pad and press **E** to ride to the flight deck. From there, use **E** for the elevator to the lounge and crew quarters, or **Shift+E** for the return trip to parking. The corridor also works on foot with the hatch open.

Wayfarer, Breakwater and Longwave have a curved observation lounge above the hangar, with four passenger seats and an aisle on either side of the galley.

Meridian, Vespera, both Zenith finishes, Solstice and Halcyon each have three decks. On deck two, the glazed promenade extends forward from the lounge. On Solstice, press **E** beside one of the 24 promenade seats to take it, or press **E** again to stand. The 23.2 m wide bridge sits on deck three. From the lounge, walk aft to the gold pad and press **E** to ride the elevator to the upper salon. The ride takes about four seconds. Press **E** at the upper landing to descend.

For the disco, walk forward from reception on deck two to the bow. Anyone with ship access can stand behind the DJ booth to control the music. Each ship has a shared queue of up to eight selections including the current track. Press **1–4** to play or enqueue a track, **5** to skip or **6** to stop and clear the queue. The host keeps playback in real time even if everyone leaves the room.

Press **E** beside a boardroom chair to sit or stand. Use **A** and **D** to swivel. Press **E** at the counter to sample refreshments. Behind the bar, **E** opens or closes the nearest fridge for everyone on board. Hold **F** to choose a chilled serving to carry. On the upper bridge, stand at a side console or press **E** behind the captain’s chair to sit. Then hold **F** and click **Flight control**. Hold **Y** to release control.

When a Ranger docks with Endurance, walk aft onto the centre of the Ranger’s floor port to ride the docking lift. You can also press **F** at the pad. On Endurance, press **E** on the amber pad. The elevator ascends the central shaft, turns in the hub and rides along the spoke to the ring. Allow about 20 seconds. Press **E** at the marked bay to return. The elevator works with the ring spinning or stopped. The centrifuge starts stopped. Authorized crew can press **Alt+C** in the ring or aboard the docked Ranger to start or stop it. The ring takes about eight seconds to reach full gravity. When stopped, use **C** for the flight pack.

1. Press **P** near a solid planet or moon to spawn the ship. On the surface, choose **Player > Astronaut Mode**. With power off, the owner or approved crew can press **E** beside the rear hatch to open the doors and extend the crew ramp together. For independent controls, face the large panel, hold **F**, scroll to **Open doors** or **Enable ramp** and left-click. Wait for both to finish before boarding.
2. At the pilot chair on the lower flight deck, press **E** or hold **F** and choose **Sit at helm**. The host reserves the chair for one player at a time. Once seated, hold **F** and click **Flight control** on the centre display. Press **E** to cancel the seat request or stand up before taking control.
3. Press **U** on the ground to toggle power. Keep the threshold and ramp clear. Powering up closes the doors and retracts the crew ramp. Raise any cargo ramp with **I** before liftoff. Press **Space** to lift off, **WASD** to move, **Ctrl** to descend and **Backspace** to brake. **V** switches between cockpit and chase views. You cannot switch off power in flight.
4. While piloting, press **Shift+G** to extend or retract the landing gear. Hold **F** at the helm to toggle cabin gravity, open or close the doors, or enable or disable the crew ramp in flight. The gravity setting applies to everyone aboard. In free fall or orbit, enable your pack with **C** while on foot, then use **Space** to rise and **Ctrl** to descend.

To hand over control, hold **Y** or hold **F** and click **Exit seat**. Another approved player can then sit down and take control, even in flight.

At the rear hatch in flight, press **E** to toggle just the doors. Hold **F** to choose **Open doors**, **Close doors**, **Enable ramp** or **Disable ramp**. Keep the doorway clear when closing and step off the ramp before retracting it. Step off the end or side of the deployed ramp to enter free fall. Your suit inherits the ship's motion and your walking or floating velocity. Gravity and atmospheric drag shape your trajectory. At orbital speed you may stay in orbit. Choose **Player > Leave astronaut or flight controls** to return to the free camera.

### Spacecraft markers

In chase view (**V**), a diamond marks each other spacecraft in view. Its label shows the model name and distance from your ship. Use **Ctrl+M**, **View → Spacecraft markers**, or hold **F** at the helm and click **Hide markers** or **Show markers**. Markers start enabled. Each player controls their own display.

### Switch cabin gravity

Every spacecraft starts with artificial gravity off. Parked ships use the planet’s local gravity. Hover thrust keeps the crew on the deck. In free fall or orbit, occupants float unless their boots are attached. Hold **F** at the helm and click **Enable gravity** or **Disable gravity** on the left panel. The whole crew shares this setting.

Press **C** to fly in zero gravity. Use **WASD** for thrust, **Space** to rise and **Ctrl** to descend. Roll with **Q/R** inside the cabin or **Q/E** outside. Release the keys to coast. Float up to the pilot chair and press **E** with the pack still on. After sitting down, hold **F** and choose **Flight control**.

In the separate [Endurance mission](ENDURANCE_MODEL.md), hold **F** at the forward console to switch gravity or select **Flight control** while standing. The gravity setting is local to that mission.

### Load a carrier

Search for `Wayfarer`, `Breakwater`, `Longwave` or `#cargo` in **Tab**. With the carrier landed, the owner can press **I** at the helm to lower or raise the loading ramp. Drive a rover fully past the hinge, stop, and press **E** to get out. Raise the ramp before takeoff.

On foot inside a ship, hold **Tab** and select a prop. Left-click to place it nearby or right-click to aim a preview at the deck. The host checks [ship clearance](#board-and-fly-a-shared-ship) for each new placement. Placing more objects leaves earlier props in the cabin. Loose props follow cabin gravity. Endurance's ring secures placed objects to the curved deck, including during spin-up and shutdown. Keep elevator pads and the transfer bay clear. **Shift+M** packs one prop aboard that ship.

Enable artificial gravity before takeoff to secure cargo on the deck. A parked rover or smaller spacecraft keeps its momentum as the carrier accelerates or turns. Switching gravity off while both are at rest leaves them at rest. Restore gravity to bring loose cargo down and secure it once it settles.

### Cross the wormhole

Press **P** outside either mouth, more than 1,000 km and up to 100,000 km from its centre. The ship starts at rest relative to the moving mouth. Fly manually and use **C** to switch between drift and assist. Ships and drifting suits can cross between Saturn and Gargantua. The simulation approximates local tides and treats the throat as an instantaneous crossing that preserves speed relative to the mouths.

### Share custom props

1. Join a direct TCP/IP game or host one. Use the same game build on each machine. Either renderer works.
2. Drop an OBJ, FBX or ZIP onto the game window. Include the OBJ's MTL and any image files in the same folder structure. Keep paths relative. A ZIP imports one model, preferring a matching filename, then a shallow path and FBX.
3. Review the preview. Choose **Fixed scenery**, **Pushable cargo**, **One hand** or **Two hands**. Pick **Still**, **Spin**, **Hover** or **Rock**. The animation plays while the prop is set down. Size sets the longest dimension, up to 0.75 m for one hand, 1.5 m for two hands or 10 m for scenery and cargo.
4. Click **Publish to server** or press **Enter**. After the host validates the mesh, the open **Tab** catalog updates on each computer. Search for `#custom` or the filename. Late joiners receive the current catalog too.
5. Spawn on clear, dry ground or inside a ship where you have clearance. Each placement is independent. Use **E** to pick up or drop your portable copy, or hold **F** to place it. Portable imports stay in your hands or in the world. Each player can spawn their own copy.

The importer reads the first UV set and available vertex and material colours. Diffuse textures are sampled into vertex colours, so fine details can soften. Only processed geometry, colours, UVs and settings are shared. Embedded animation tracks are ignored.

Use standard stored or deflated ZIP files without encryption. Keep the input within 64 MiB, with at most 256 ZIP entries and 128 MiB unpacked. Each imported prop can have **100,000 triangles** across all meshes and instances. The importer rejects larger models and limits texture refinement to the remaining triangle budget.

A session holds up to 32 models or 32 MiB encoded. The server clears its catalog when it shuts down. Steam relay sessions do not transfer props. For models above 60,000 triangles, update both the host and clients. Older clients receive the catalog up to the first model over their limit.

### Drive and move cargo

On dry, level ground in Astronaut mode, choose a vehicle or cargo item with **Tab**. **M** opens the orbital map. Use **Alt+M** to change its reference frame. **Shift+M** packs your unoccupied surface vehicles and cargo.

Hold **F** as you approach a player, item or vehicle to keep searching for a reachable interaction. Aim to prioritize a target. Face a vehicle, crate or barrel within 2.75 m. Press **E** or tap **F** to drive or push it. Hold **F** to see the object's name and click the action, or release without clicking to cancel. Hosts and guests can use their own spawns and each other's vehicles and cargo. Only one player can drive each vehicle at a time. Use **WASD** to drive, **Space** to brake and **E** to get out.

Only you can pick up your personal equipment. Aim at it within 2.25 m and hold **F** to open its interaction menu. Scroll to **Pick up** and left-click, or release **F** to cancel. This works on land, in water, on station concourses, aboard ships where you have clearance and during free-flight EVA.

Tap **F** to pick up or stow gear. On a planet, **E** picks up or drops gear and **Q** stows it. **I** opens your suit inventory. Portable imports have no suit mount, so tapping **F** while carrying one drops it.

Search **Tab** for `#attachment` to add cosmetic parts to your pouch. Press **N** with compatible gear equipped to see which parts fit. Click the part row or scroll and press **Enter** to install or remove a part. For installed effects, click **On/Off** or select the row and press **Space**. The red spot and flashlight start off and are independent. Both are visible to other players while the item is held. Stowing or dropping the item keeps its settings and stops the projected effects until it is picked up again. Replaced parts go back into the pouch. Each copy keeps its own appearance when held, stowed or dropped. Use matching game builds to see one another's gear.

Each wheel samples the ground under it. Drive torque spins the wheels, and a tire can only push against the surface while its suspension carries weight. Expect less grip on low-gravity worlds. The Kestrel drives its rear wheel, the rovers drive all wheels, and the Atlas turns by varying torque between its tracks. The Flux still hovers.

The vehicle owner simulates the suspension even when another player drives. Drivers, passengers and observers receive wheel rotation, steering and suspension travel.

Hard landings and collisions cause damage. Travel and powered operation add wear. Ships and vehicles lose power at **25% health** and still block movement. At **0%**, the object disappears. When a ship explodes, unsuited pilots and passengers inside die from decompression and return to free camera. Suited occupants enter free fall if the ship was in flight.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| The server cannot start | Another session may be using the port. Append `--port 27841` to the host or server command and share the updated address. |
| Local play works, but remote guests stay on **Connecting...** | Check the public address, external port, UDP forwarding, firewall and available player slots. Double NAT or carrier-grade NAT can prevent incoming connections. A shared VPN is an alternative. |
| Movement works, but chat fails | Chat uses TCP on the same port. Check the host's TCP firewall rule. |

For private invitations through Steam, see [Steam friends](../README.md#steam-friends).

## Check server performance

Run `tests\RunServerPerformanceChecks.cmd` from the repository root on Windows with Visual Studio 2022. It tests idle activity, local TCP chat and a dedicated server with seven clients tracking 168 wildlife sites. The separate simulation check runs 3,000 fixed steps and prints a digest so you can compare wildlife updates across builds with the same compiler.

These are the medians of three paired local runs on the same four CPU cores.

| Measurement | Before | After |
| --- | ---: | ---: |
| Idle server ticks in 4 seconds | 256 | 2 |
| Median chat round trip | 16.28 ms | 0.33 ms |
| 95th percentile chat round trip | 31.78 ms | 1.73 ms |
| Active server work per second | 27.14 ms | 23.77 ms |

The server now sleeps until a network event or simulation deadline. Idle wakeups dropped by a factor of 128 and active work fell by about 12%. Both builds produced the same digest for 25,200 wildlife updates. Internet latency and rendering performance are outside this test.
