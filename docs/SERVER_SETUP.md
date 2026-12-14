# Create a multiplayer server

[Back to documentation](../README.md#documentation)

OpenGL and DirectX 12 players can join the same session. Use matching releases of the game and dedicated server. The updated carry and fleet messages require matching network protocols. Update the host and all clients together. Direct IP sessions have no account authentication or encryption. Use a trusted network.

| Choose this mode | Who can play | Who controls time |
| --- | --- | --- |
| [Host and play](../README.md#host-or-join-from-the-menu) | The host and up to seven guests | The host uses **< / >** to select 1×, 60× or 1,000× while guests are connected. |
| Dedicated server | Up to seven players, including anyone who joins from the server computer | The server runs in real time without a graphics window. |

## Read player ping in CMD

During a session, the CMD window lists each player's round-trip time to the host in milliseconds. Your own row comes first. A player hosting locally sees **0 ms** for their own connection. A dedicated server lists only connected players. **-- ms** means the game is waiting for a fresh measurement. The rows refresh in place and clear when players leave.

## World clock

The first guest joining starts a paused clock and caps faster speeds at 1,000×. The world keeps running even when the host opens the main menu. Guests follow the host's speed. A dedicated server runs at 1×.

Astronaut mode applies the same limit when playing alone. **Space** jumps on solid ground. In zero gravity hold **Space** to rise or **Ctrl** to descend. After the last guest disconnects, you can pause and use higher speeds again once you leave Astronaut mode.

## Graphics on each computer

Each player controls their own **View** and **Performance** settings, including the host. Changing the frame cap, black hole resolution, ray budget, HDR, weather effects, or DX12 ray tracing and DLSS only affects your window. The dots in **Performance** show your selected frame cap, resolution and ray budget.

The host controls the world clock. You can see another player's flashlight beam without changing your own flashlight settings.

## Share an internet address

1. Choose **Multiplayer → Host LAN / direct IP**. The menu tries port `27840` first and picks a free port if it is busy. The panel checks existing router rules through UPnP. Reopen it with **Multiplayer → Server controls → Server addresses**.
2. The game uses a rule automatically when both UDP and TCP on one internet port lead to this PC's current server port. If the router forwards `41000` to `27840`, internet guests use `41000` and LAN guests use `27840`.
3. If a different local port is listed, select **Use port** only if the rule is intended for this game. You can change local ports before players connect. If the port is busy, the original server keeps running.
4. Choose **Find IP** to request your public IPv4 address from [ipify](https://www.ipify.org/). Choose **Copy** next to the internet address and send the full `IPv4:port` privately. Finding the address does not verify connectivity.

The game leaves your router and firewall settings unchanged. Some routers hide manual rules or have UPnP disabled. If the panel finds no match, check your router for rules forwarding **UDP** for gameplay and **TCP** for chat to the host's LAN address. Allow both protocols through the host firewall. The invite assumes the same port on both sides unless the game detects a translated port. If your manual rule uses a different external port, share that port with your friend.

For a shared LAN or VPN, copy the matching **Local network** address instead. No public IP lookup is needed.

While hosting, **Server controls** replaces **Host LAN / direct IP**. It lets you reopen the addresses panel, copy the first LAN address, copy the internet address after lookup, show players or stop the server. Stopping the server disconnects guests and restores the hosting option.

The console updates your position in place after startup. The rows below it show the server status, player count, first local address and, after **Find IP**, the internet address. Use the address panel to choose another network adapter. You can keep the top menu open while the simulation and multiplayer session run.

## Start a dedicated server

Open PowerShell in the repository root and run **one** command for your [build](../README.md#native-dx12-and-opengl-builds).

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

## Landing and astronaut rescue

Use **G** to travel to a landable planet, moon or surface site. On arrival the camera follows the object's motion and rotation. Move toward the surface as usual, or press **Shift+R** to release the camera.

On dry ground, press **X** in Astronaut mode to go limp. Press **X** again to get up. A standing astronaut can approach within 2.5 metres, face the fallen player and hold **F**. Click **Carry on back** or **Carry over shoulder**. Release **F** without clicking to cancel.

The carrier can hold **F** again to switch positions or choose **Set down**. Either player can press **X** to end the carry. The passenger stays down until they press **X** to stand. The host prevents competing pickups and releases the passenger if the carrier disconnects.

To carry someone onto a landed ship, approach the rear ramp and press **E** to open it. Walk up the extended ramp together. Inside the cabin, use **X** or hold **F** and click **Set down** before taking a seat. The passenger lands on the deck and travels with the ship.

Each player can have one [companion](../README.md#companions). Hold **Tab**, search for `baby` and select a human baby boy or girl to adopt an NPC. **N** scans wildlife or checks companion status. **Shift+N** cancels incubation or releases your companion.

Carry your companion or face them nearby, then hold **F**, scroll and left-click a command. Release **F** or right-click to cancel. **Pick up**, **Set down**, **Follow** and **Stay** also work aboard a shared ship. While carrying aboard, look down and hold **F** or hold **Shift+F** to prioritize companion controls. **Find food** (fallen mammals) and **Hunt** (live adult wild mammals) work only on the surface.

Other players can see your companion on your suit or the vehicle you drive. Vehicle ownership and seat permissions stay the same.

**Player interactions** work on dry ground or the same ship deck. Face a standing player within **2.5 metres**, hold **F**, scroll and left-click **Hold hands**, **Kiss** or **Procreate**. The recipient has **12 seconds** to hold **F** and choose **Accept** or **Decline**. The requester leads when holding hands. Either player can hold **F** to **Let go** or **Stop**. Both avatars must be adults for **Kiss** or **Procreate**. Completing **Procreate** gives the requester a human baby if their companion slot is free.

## Share ships, vehicles and cargo

Hold **Tab** to browse the [spawn menu](MODELS.md#fleet-catalog) and release it to close. Click the search box or start typing to pin the menu. Press **Tab** or **Esc** to close it. Search by name or combine tags such as `#vehicle #rover` or `#prop #storage`. Left-click a thumbnail to deploy immediately, or use the **arrow keys** and **Enter**. While standing on dry ground, right-click a thumbnail to aim a hologram. Left-click to place it. Right-click or press **Esc** to cancel.

Each player has 20 slots shared between spacecraft and surface vehicles. A crate or barrel uses a separate cargo slot. Press **Z** to remove your oldest remaining vehicle. Reusing an empty slot puts the new vehicle at the end of the queue. If you remove a ship during flight, everyone aboard enters free fall with their motion at release. A player's objects leave the session when that player disconnects.

### Board and fly a shared ship

All seven spawnable spacecraft are private in multiplayer. Use matching builds on the host and clients. The card-reader update uses network protocol RPL8.

- **Guest** — Hold or wear a Crew, Science or Command card, stand next to the [small reader](models/HatchControl.png) and press **E**. The owner has 30 seconds to respond.
- **Owner** — Press **Page Up** to approve or **Page Down** to decline. Press **Shift+E** at your reader to clear guest access for that ship. Guests already inside can still leave.
- **Approved crew** — Use doors, seats, the helm and onboard controls. To join someone in flight, enter `/tp 1` in chat with their player number or use their name. You arrive on the cabin floor. Approval applies only to that ship and expires when the ship is replaced or the guest disconnects.

1. Press **P** near a solid planet or moon to spawn the ship. To reboard your ship or board another player's landed ship, enter Astronaut mode with **V** on the surface. Approach the rear hatch, press **E** or tap **F** to board and walk up the fully extended ramp. To operate the ramp from outside, stand beside the large screen, hold **F** and click **OPEN** or **CLOSE** with the power off and ramp clear.
2. Walk to the forward console and press **E** or aim at **Pilot seat** and tap **F**. The host grants one pilot at a time. Hold **Y** to stand up and let another player take over, even in flight.
3. Press **U** on the ground to toggle power. Keep everyone clear of the ramp so it can close before liftoff. Press **Space** to lift off, **WASD** to move, **Ctrl** to descend and **Backspace** to brake. Hold **Left Alt** to look around without steering. Release it to recenter. **V** switches between cockpit and chase views. You cannot switch off power in flight.
4. Hold **F** and click a cockpit control to toggle cabin gravity or open the ramp in flight. Approved crew at the forward console can switch gravity for everyone aboard. With gravity off, use **Space** to rise and **Ctrl** to descend.

Passengers can use **E** or **F** at the rear hatch during flight. Step off the end or side of the deployed ramp to enter free fall. Your suit inherits the ship's motion and your walking or floating velocity. Gravity and atmospheric drag shape your trajectory. At orbital speed you may stay in orbit. Press **Shift+V** to return to the free camera.

### Spacecraft markers

In chase view (**V**), a diamond marks each other spacecraft in view. Its label shows the model name and distance from your ship. Use **Ctrl+M**, **View → Spacecraft markers**, or hold **F** at the helm and click **Hide markers** or **Show markers**. Markers start enabled. Each player controls their own display.

### Switch cabin gravity

On an Explorer, stand at the front console or sit in the cockpit. Hold **F** and click **Disable gravity** above the left display. The whole crew shares this setting. **WASD** controls movement, **Space** lifts you and **Ctrl** lowers you. Release the keys to drift. Hold **F** again and click **Enable gravity** to settle back onto the deck.

### Load a Wayfarer

Search for `Wayfarer` or `#cargo` in **Tab**. With the carrier landed, the owner can press **I** at the helm to lower or raise the loading ramp. Drive a rover fully past the hinge, stop, and press **E** to get out. Raise the ramp before takeoff.

The cabin gravity switch also releases the cargo deck's automatic restraints. A parked rover or smaller spacecraft keeps its momentum as the carrier accelerates or turns. Switching gravity off while both are at rest leaves them at rest. Restore gravity to bring loose cargo down and secure it once it settles.

The separate Endurance mission uses the same **F** menu at the helm, on foot or seated. Tap **F** or **E** to take or leave the seat. The Endurance setting is local to that mission.

### Cross the wormhole

Press **P** outside either mouth, more than 1,000 km and up to 100,000 km from its centre. The ship starts at rest relative to the moving mouth. Fly manually and use **C** to switch between drift and assist. Ships and drifting suits can cross between Saturn and Gargantua. The simulation approximates local tides and treats the throat as an instantaneous crossing that preserves speed relative to the mouths.

### Share custom props

1. Join a direct TCP/IP game or host one. Use the same game build on each machine. Either renderer works.
2. Drop an OBJ, FBX or ZIP onto the game window. Include the OBJ's MTL and any image files in the same folder structure. Keep paths relative. A ZIP imports one model, preferring a matching filename, then a shallow path and FBX.
3. Review the preview. Choose **Fixed scenery**, **Pushable cargo**, **One hand** or **Two hands**. Pick **Still**, **Spin**, **Hover** or **Rock**. The animation plays while the prop is set down. Size sets the longest dimension, up to 0.75 m for one hand, 1.5 m for two hands or 10 m for scenery and cargo.
4. Click **Publish to server** or press **Enter**. After the host validates the mesh, the open **Tab** catalog updates on each computer. Search for `#custom` or the filename. Late joiners receive the current catalog too.
5. Spawn on clear, dry ground. The new object uses your cargo slot. Use **E** to pick up or drop your portable copy, or hold **F** to place it. Portable imports stay in your hands or in the world. Each player can spawn their own copy.

The importer reads the first UV set and available vertex and material colours. Diffuse textures are sampled into vertex colours, so fine details can soften. Only processed geometry, colours, UVs and settings are shared. Embedded animation tracks are ignored.

Use standard stored or deflated ZIP files without encryption. Keep the input within 64 MiB, with at most 256 ZIP entries, 128 MiB unpacked and 60,000 final triangles per model. A session holds up to 32 models or 32 MiB encoded. The server clears its catalog when it shuts down. Steam relay sessions do not transfer props.

### Drive and move cargo

On dry, level ground in Astronaut mode, choose a vehicle or cargo item with **Tab**. **M** deploys the next vehicle model. **Shift+M** packs your unoccupied surface vehicles and cargo.

Hold **F** as you approach a player, item or vehicle to keep searching for a reachable interaction. Aim to prioritize a target. Face a vehicle, crate or barrel within 2.75 m. Press **E** or tap **F** to drive or push it. Hold **F** to see the object's name and click the action, or release without clicking to cancel. Hosts and guests can use their own spawns and each other's vehicles and cargo. Only one player can drive each vehicle at a time. Use **WASD** to drive, **Space** to brake and **E** to get out.

For a personal pickup, approach within 2.25 m and press **E** to pick it up or drop it. Hold **F** for more actions, use **Q** to stow it or press **I** to manage your suit inventory.

Search **Tab** for `#attachment` to add cosmetic parts to your pouch. Press **N** with compatible gear equipped to see which parts fit. Click the part row or scroll and press **Enter** to install or remove a part. For installed effects, click **On/Off** or select the row and press **Space**. The red spot and flashlight start off and are independent. Both are visible to other players while the item is held. Stowing or dropping the item keeps its settings and stops the projected effects until it is picked up again. Replaced parts go back into the pouch. Each copy keeps its own appearance when held, stowed or dropped. Use matching game builds to see one another's gear.

Each wheel samples the ground under it. Drive torque spins the wheels, and a tire can only push against the surface while its suspension carries weight. Expect less grip on low-gravity worlds. The Kestrel drives its rear wheel, the rovers drive all wheels, and the Atlas turns by varying torque between its tracks. The Flux still hovers.

The vehicle owner simulates the suspension even when another player drives. Drivers, passengers and observers receive wheel rotation, steering and suspension travel.

Hard landings and collisions cause damage. Travel and powered operation add wear. Ships and vehicles lose power at **25% health** and still block movement. At **0%**, the object disappears. If a ship is lost in flight, its occupants enter free fall.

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
