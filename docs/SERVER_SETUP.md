# Create a multiplayer server

[Back to documentation](../README.md#documentation)

Use the same build on every computer. Direct IP sessions have no account authentication or encryption. Use a trusted network.

| Choose this mode | Who can play | Who controls time |
| --- | --- | --- |
| [Host and play](../README.md#host-or-join-from-the-menu) | The host and up to seven guests | The host can pause or change the time scale. |
| Dedicated server | Up to seven players, including anyone who joins from the server computer | The server runs in real time without a graphics window. |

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
