# SyncModulesCpp_Server

C++ port of `JS/SyncModules_Server`: the same WebSocket protocol ( `Protocol/SPEC.md` §5 ), so JS and port clients can use
either server. It uses SyncModulesCpp ( a git submodule ) for the server copy of each instance, and IXWebSocket for the transport.

## Build

Requires CMake 3.16+ and a C++17 compiler ( tested: g++ from WinLibs mingw64 ).

```powershell
git submodule update --init
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build -j 8
```

The first configure fetches IXWebSocket v11.4.5 and nlohmann/json. IXWebSocket is patched at fetch time
( `cmake/PatchIXWebSocket.cmake` ): it now closes the TCP connection on any CLOSE answer, as `ws` does.
`-DSYNCMODULES_SERVER_TLS=ON` builds wss support.

## Run

```powershell
build/Server.exe [port=3000] [https=true] [httpsPort=443] [key=path] [cert=path]
```

The arguments are the same as `node ./index.js`. Values are read as JSON ( numbers, booleans ), or as plain strings otherwise ( paths ).
On Ctrl+C / SIGTERM, every connection is closed with 1001.

## Layout

One class per JS file, with the same names:

| File | JS | Role |
|---|---|---|
| `src/ServerNetwork` | `ServerNetwork.js`, `HTTPSServer.js` | connections, `{ UUID }` identification, close codes, broadcast |
| `src/ServerManager` | `ServerManager.js` | `{ scope, senderUUID, payload }` routing, default instance |
| `src/InstancesRegistry` | `InstancesRegistry.js` | `INSTANCE_*` commands, one instance per user |
| `src/Instance` | `Instance.js` | server copy ( `ModulesRegistry` ), late join state, clear |
| `src/main.cpp` | `index.js` | arguments, signals |

Threads: IXWebSocket runs each connection on its own thread. `ServerNetwork` handles every event under one mutex,
so the callbacks run one at a time, as on the JS event loop.

## Test

From `JS/SyncModules_Tester`, with the server on a free port ( never 3000 ):

```powershell
node index.js --server url=ws://localhost:3007
node index.js --client --live url=ws://localhost:3007 -- ../../Cpp/SyncModulesCpp_Client/build/Harness.exe
```
