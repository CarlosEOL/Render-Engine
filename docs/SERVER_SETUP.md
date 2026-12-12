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

## Join and verify the connection

1. **On the server computer**, use `127.0.0.1` to play locally. For guests on other computers, run `ipconfig` in a second terminal and share the IPv4 address of the active Ethernet or Wi-Fi adapter.
2. **On each player's computer**, copy just the address. Open **Planetorium**, choose **Solar System**, then select **Multiplayer → Join IP address from clipboard**.
3. Wait for the window title to change from **Connecting...** to **Online**. Press **Enter**, type `/players` and press **Enter** again. Use [chat and teleport commands](../README.md#meet-players-and-chat) to meet another player.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| The server cannot start | Another session may be using the port. Append `--port 27841` to the server command and every [PowerShell join command](../README.md#start-a-server-from-powershell). The menu always uses 27840. |
| Local play works, but guests stay on **Connecting...** | Check that guests used the host's LAN address, that a player slot is free and that the host firewall allows UDP on the selected port for the trusted network. |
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
