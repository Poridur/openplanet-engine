# Network and Threads

State of the analysis: Clonk Planet 4.65 engine (RedWolf Design, 2000), port "OpenPlanet Engine".

## Starting a network game

* **Menu:** "Play" tab, select scenario and players, press **Network**.
  * *Host:* starts the selected scenario as host. "Lobby" waits until the host presses **Return**
    (clients can join beforehand); "Start immediately" starts right away, clients join at runtime.
    The dialog shows the host's own addresses, which the other players have to enter.
  * *Join:* enter an address (IP or host name) or pick a game from the **LAN list**
    (double-click joins directly).
* **Command line** (as in the original): host `openplanet "Scen.c4s" "Player.c4p" [/Lobby]`,
  client `openplanet /Join:192.168.0.10 "Player.c4p"`; `clonk:` URLs are evaluated as well.
* `[Network] Active=1` in the configuration enables networking for command-line starts (the menu sets it
  itself). `[Network] LocalName` is the computer name used in the game; **every participant needs a unique
  name**, the host rejects duplicate names ("Join denied: the name ... is already in use"). The menu
  uses the computer name by default.
* Latency over the internet: adjust the control rate with F3/F4 (host).

## Ports and firewall

| Port | Protocol | Purpose |
|---|---|---|
| 11111 | TCP | Control stream (join, files, Control/NetGo/NetReady, SyncCheck). **The only port that has to be open for a game** (on the host). |
| 11112 | TCP | Input stream (`C4InputHandler`), only with `AsynchronousControl=1`; off by default, so unused. |
| 11113 | UDP | Port extension: LAN discovery. The host sends a broadcast every 2 s (`OPENPLANET1\n<id>\n<port>\n<lobby>\n<name>\n<title>\n`). Not part of the original; without it only the LAN list stops working. |

Over the internet the host must forward TCP 11111 in the router; clients need no open ports.
Windows/macOS ask for a firewall exception on first hosting. If the host cannot open the port,
the log contains "Network: TCP port 11111 cannot be opened".

## Transport

* **TCP** (IPv4) for the game, blocking sockets in threads.
* **Port 11111** (`C4PORT_Control`): control stream per client (join, reference, Control/NetGo/NetReady, SyncCheck).
* **Port 11112** (`C4PORT_Input`): second stream per client for input only (only `AsynchronousControl`).
* Host: `C4Network::HostThread` listens on 11111 and hands streams to the main thread via `SendMessage`.
  The port executes `SendMessage` calls from foreign threads in the main thread (queue, sender waits;
  `port/src/PlatformMessages.cpp`), as on Win32.

## Packet format (`C4Packet.h`)

Header, `#pragma pack(1)`, **17 bytes**: `"C4PK\0"` (5 bytes), `Type`, `Size`, `Number` (32 bits each, little endian),
followed by `Size` payload bytes. `Number` is a counter that runs consecutively per direction and stream (order check,
`C4STRM_OutOfOrder`). The port writes/reads the header **explicitly** (`PortPutLE32`/`PortGetLE32` in
`C4Stream.cpp`) instead of sending the object's memory image. The byte layout is identical to the original
(`int` was 32 bits there). Additional safeguards: `Size` is limited to 0..64 MB, file names from `ReceiveFile`
are stripped of directory components, `C4Packet::GetStatic` checks bounds.

Types: `C4PK_*` 0..33 (Hello, MyName, GoodBye, Filename, File, RequestJoin, RequestNetworkGame/Reference,
NetworkGame/Reference, JoinClient, RemoveClient, JoinPlayer, RemovePlayer, AcceptJoin, JoinReady, JoinGo,
SyncCheck, Control, Message, PlayerControl, SurrenderPlayer, SetHostility, SetControlRate, SetSyncRate,
YourAddress, SignUp, SignUpOkay, JoinDenied, PlayerSelection, PlayerCommand, ControlTime).

Connection setup (`C4Stream::Connect`, client): the client sends `MyName` (name), `YourAddress` (host address
as the client sees it), the host answers `MyName`. Then `RequestJoin` -> `AcceptJoin`, scenario file as
`Filename`+`NetworkGame`, `RequestDone`, second stream on 11112, `JoinReady`/`JoinGo`.

## Lockstep (`C4Control`, `C4Network::Execute`)

All input travels as command packets. The host collects the input of all clients (`NetReady`), builds
`Game.Control` and sends it to everyone as `C4PK_Control` (`NetGo`); every machine executes the identical
control sequence (deterministic simulation, `C4Random`). `C4PK_SyncCheck` (frame, random counter,
object count, ...) detects desync. Nested packets: `AddStatic` appends header (17 bytes, native ints) + data;
payloads are mostly raw `int` structures (`C4ControlPlayerControl` etc.).

## Master server / HTTP

`C4MasterServerClient` runs as a thread and POSTs via `StdHTTP` (HTTP/1.0, port 80, **unencrypted**) to
`www.clonk.de/cgi-bin/cpmaster.pl` (`action=upload|keep|delete`, reference file). The server no longer
exists; the port makes **no** connection there as long as `MasterServerSignUp=0` stays set. The default is off (`MasterServerSignUp=0` in `C4Config.cpp`); address/path can be changed in the configuration
(`MasterServerAddress`, `MasterServerDirectory`). `StdHTTP` now has timeouts (10 s connect,
30 s idle), can be interrupted by a stop request and limits `Content-Length` to 64 MB.

## Porting

| Original | Port |
|---|---|
| `skstream` (iostream over Winsock, license: distribute unchanged) | `PortSocket` (`port/include/PlatformSocket.h`, `port/src/PlatformNet.cpp`): BSD sockets, Winsock2 branch prepared, buffered output, `TCP_NODELAY`, `SIGPIPE` off, accept/recv/send in 100 ms slices |
| `CreateThread`/`WaitForSingleObject`/`CloseHandle`/`GetExitCodeThread` | `std::thread` (`port/src/PlatformThread.cpp`) |
| `TerminateThread` (kills thread) | **cooperative**: sets a stop flag, waits 3 s, otherwise detaches. Blocking port functions (`PortSocket`, `PortRecv/PortSend`) abort on stop; thread loops check `PlatformThreadStopRequested()` (`PlatformThread.h`) |

`skstream.cpp` is no longer built (CMake); the files remain unchanged in the tree.

## Determinism (cross-platform)

Lockstep requires all machines to simulate bit-identically. Found and fixed:

* **Evaluation order of function arguments:** clang evaluates left to right, MSVC/gcc right to
  left. Calls with several `Random()` arguments (`CastObjects`, `BlastCastObjects`, `C4PXSSystem::Cast`,
  clouds/meteors/earthquakes/volcanoes in `C4Weather`, bubbles/PXS in `C4Effect`) now compute the values in
  temporary variables, in the order of the MSVC original.
* **libm:** `sin/cos/atan2/pow` round differently per platform. Simulation-relevant calls
  (script `Sin/Cos/Angle`, `Angle()`, map generator, weather, rotation of shapes, `FindClosestFree`,
  rank system) use `port/src/PortMath.cpp` (from fdlibm, Sun license, see `LICENSES/THIRD_PARTY.md`).
  Graphics rotation stays with libm.
* **NaN -> int:** x86 yields `INT_MIN`, arm64 `0`; `ftofix` now always returns `INT_MIN`.
* **char signedness:** arm64 Linux has `unsigned char`; the build uses `-fsigned-char`.
* **Runtime join / saved games:** `C4Game::Decompile` omits values that equal the default;
  on loading, the values randomly determined by `Weather.ScenarioInit` then remained (e.g. climate 0 on the
  host, a different climate on the joining client -> different temperature). `CompileRuntimeData` now sets the values
  to the default beforehand.
* **Thread messages:** `SendMessage` from the host thread is executed in the main thread (see Transport).
* **x87:** 32-bit x86 computes with SSE2 (`-msse2 -mfpmath=sse`), plus `-ffp-contract=off -fno-fast-math`.

Evidence: `tools/tests/sync_compare.py` (all scenarios, fixed random seed, no input, macOS arm64
against Windows x86_64 under Wine) and `tools/tests/net_play.py` (real network games, see below).

## Compatibility with the original 4.65

* Header, type numbers, ports, handshake and `SendInteger` (4 bytes LE): **identical**. The structures
  `C4ControlJoinPlayer` (784 bytes) and `C4ControlJoinClient` (520 bytes) have the Win32 layout
  (`static_assert` in `C4Control.h`).
* **A joint game with the original Planet.exe will nevertheless not work:** the simulation is
  not bit-identical (fdlibm instead of the original's x87 `fsin`, differing roundings, port fixes of
  bugs). Synchronization loss would occur sooner or later. Not tested; not supported.
* Port instances among themselves (macOS, Windows, Linux, same version) are the target and are tested.

## Troubleshooting

* `OPENPLANET_SYNC_LOG=<file>`: one line per frame `F <frame> R <random> O <objects> <hash> L <landscape>
  X <pxs/massmover> W <weather/players>`. Optional `OPENPLANET_SYNC_INTERVAL=n`, `OPENPLANET_SYNC_LAND=n`
  (landscape hash every n frames; sky pixels do not count, their shading is not in sync), `OPENPLANET_SYNC_DUMP=<frame>|all` (individual object fields).
* `OPENPLANET_RANDOM_SEED=n`: fixed random seed (tests only).
* `OPENPLANET_AUDIO_DRIVER` / `OPENPLANET_VIDEO_DRIVER`: same as `SDL_AUDIO_DRIVER`/`SDL_VIDEO_DRIVER`
  (Wine does not pass `SDL_*` variables on to Windows programs).
* "Synchronization loss!" is always logged (original: debug mode only).

## Test

`tools/tests/net_test.cpp` (no SDL, no engine link):

```sh
clang++ -std=c++17 -Iport/include tools/tests/net_test.cpp port/src/PlatformNet.cpp port/src/PlatformThread.cpp -o net_test && ./net_test
```

Covers loopback (server+client in threads, 17-byte header, 300 kB packet, empty packet), peer address,
EOF handling, refused connection and `TerminateThread` on a thread blocked in `accept`.
Binds port 41711/41712 on localhost.

Network games (Python 3, starts host and clients with their own data/configuration copy, sound and video off,
compares the sync logs):

```sh
python3 tools/tests/net_play.py --exe build/openplanet --data <game data> --clients 2 [--lobby] \
    [--wine --client-exe build-win/openplanet.exe]
python3 tools/tests/sync_compare.py --exe-a build/openplanet --exe-b build-win/openplanet.exe --wine-b --data <game data>
```
