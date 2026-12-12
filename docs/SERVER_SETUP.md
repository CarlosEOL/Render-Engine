# Create a multiplayer server

[Back to documentation](../README.md#documentation)

Use the same build on every computer. Direct IP sessions have no account authentication or encryption. Use a trusted network.

| Choose this mode | Who can play | Who controls time |
| --- | --- | --- |
| [Host and play](../README.md#host-or-join-from-the-menu) | The host and up to seven guests | The host uses **< / >** to select 1×, 60× or 1,000× while guests are connected. |
| Dedicated server | Up to seven players, including anyone who joins from the server computer | The server runs in real time without a graphics window. |

## World clock

The first guest joining starts a paused clock and caps faster speeds at 1,000×. The world keeps running even when the host opens the main menu. Guests follow the host's speed. A dedicated server runs at 1×.

Astronaut mode applies the same limit when playing alone. **Space** jumps. After the last guest disconnects, you can pause and use higher speeds again once you leave Astronaut mode.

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
.\build\dx12\Release\bin\Render-Engine-DX12.exe --server
```

Wait for `Planetorium dedicated server listening on UDP and TCP 27840`. Keep that terminal open. Press **Ctrl+C** there to end the session.

The server prints local addresses. Add `--public-address` to check the router for existing forwards to the listening port and request the public IPv4 address from ipify. To listen on a different port, use `--server --port 27841 --public-address`.

## Join and verify the connection

1. Use the address the host shared. To play on the dedicated server computer, use `127.0.0.1` with the local port.
2. Open **Planetorium**, choose **Solar System**, then select **Multiplayer → Join by IP**. Paste the address and press **Enter**. You can also choose **Join IP address from clipboard** or launch with `--join 192.168.1.10:27841`. An explicit port in the address overrides the default or `--port`.
3. Wait for the window title to change from **Connecting...** to **Online**. Press **Enter**, type `/players` and press **Enter** again. Use [chat and teleport commands](../README.md#meet-players-and-chat) to meet another player.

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
