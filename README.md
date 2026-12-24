# C++ Chess

Run all commands from the `NewCppChess` root. The web commands use PowerShell. For C++, see [WSL](#wsl) or [Windows](#windows).

## Play locally

Use Node.js 22.12 or newer with npm. Install the frontend dependencies once per checkout, then start Vite.

```powershell
npm.cmd --prefix frontend ci
npm.cmd --prefix frontend run dev
```

Open [the local board](http://localhost:5173/?local). Both sides play on the same board. Click a piece, then its destination. To load a position, paste a FEN string and press Enter. If Vite chooses another port, append `?local` to the URL it prints.

The included WebAssembly build runs in the browser. Local play works with the frontend alone.

## Play in two tabs

Keep Vite running. In a second terminal, install the server dependencies once and start the server.

```powershell
npm.cmd --prefix websocket-server ci
npm.cmd --prefix websocket-server start
```

Open [the game lobby](http://localhost:5173/) in two tabs. Enter the same game ID in each and press Enter. The first player gets White and the second gets Black. Later players spectate. The server listens at `ws://localhost:8080` and keeps games in memory. Press Ctrl+C in each terminal to stop the servers.

## Run the C++ board and bitboard

The implementations in `backend/src/engine/` define classes. The small programs in `backend/tools/` supply `main()` and include the implementation they need. Compile each program by itself with a C++17 compiler.

### WSL

Open a WSL shell in the project root. On Ubuntu, install `g++` with `sudo apt install g++` if needed. These commands keep Linux binaries separate from the Windows executables.

```bash
mkdir -p backend/build/linux
g++ -std=c++17 backend/tools/board_main.cpp -o backend/build/linux/board
g++ -std=c++17 backend/tools/bitboard_main.cpp -o backend/build/linux/bitboard
g++ -std=c++17 backend/tools/engine_main.cpp -o backend/build/linux/engine

./backend/build/linux/board
./backend/build/linux/bitboard
./backend/build/linux/engine
```

The board prints the starting position and its FEN. The bitboard prints the piece, occupancy, attack and move masks for both colors. The engine demo plays one move for each side.

To run the tests in WSL, use the same output directory.

```bash
g++ -std=c++17 -O2 backend/tests/board_test.cpp -o backend/build/linux/board_test
g++ -std=c++17 -O2 backend/tests/engine_test.cpp -o backend/build/linux/engine_test
./backend/build/linux/board_test
./backend/build/linux/engine_test
```

### Windows

Use MinGW g++ from PowerShell.

```powershell
New-Item -ItemType Directory -Force backend/build | Out-Null
g++ -std=c++17 -static backend/tools/board_main.cpp -o backend/build/board.exe
g++ -std=c++17 -static backend/tools/bitboard_main.cpp -o backend/build/bitboard.exe
```

After building, run either program directly. Recompile after editing the C++ source.

```powershell
.\backend\build\board.exe
.\backend\build\bitboard.exe
```

- `board.exe` prints the starting board and its FEN. Use a UTF-8 terminal for the chess symbols.
- `bitboard.exe` prints the starting masks by default. Pass a quoted FEN to inspect another position.

#### Engine demo and tests

The engine demo chooses one move for each side. The board tests include bitboard placement and movement checks. The engine test counts legal move sequences from a reference position.

```powershell
g++ -std=c++17 -static backend/tools/engine_main.cpp -o backend/build/engine.exe
.\backend\build\engine.exe
g++ -std=c++17 -static -O2 backend/tests/board_test.cpp -o backend/build/board_test.exe
.\backend\build\board_test.exe
g++ -std=c++17 -static -O2 backend/tests/engine_test.cpp -o backend/build/engine_test.exe
.\backend\build\engine_test.exe
```

### Inspect bitboard moves

Each hexadecimal mask uses bit 0 for a1 and bit 63 for h8. Try this position in WSL to see both white pawns attack the same en passant target, d6.

```bash
./backend/build/linux/bitboard "7k/8/8/2PpP3/8/8/8/K7 w - d6 0 8"
```

`occupancy(White)` and `occupancy(Black)` give each side's pieces. Use `occupancy()` for all pieces and `emptySquares()` for the remaining squares. Attack masks include defended friendly pieces. Move masks combine destinations, so two pieces reaching the same square set one bit. Pass a source mask to isolate a piece, for example `bits.pawnMoves(White, 1ULL << 36)` for e5.

### Sliding pieces

The demo reports whether the CPU uses hardware PEXT or ray scans. On x86-64 with BMI2, the first lookup builds a shared attack table for that piece type. PEXT extracts the relevant blocker bits to index it. Queens combine rook and bishop attacks. Other targets use direct ray scans. The C++17 commands above handle runtime detection without a global `-mbmi2` flag. Add `-DCHESS_DISABLE_PEXT` to force ray scans for testing.

```cpp
// Raw attacks from d4, even if there is no rook on that square.
auto ray = sliding::rookAttacks(27, bits.occupancy());
// Destinations for the white rook on d4, or zero if there is none.
auto moves = bits.rookMoves(White, 1ULL << 27);
```

Rays include the first blocker. Move masks exclude friendly pieces and both kings. King moves account for attacks from every piece type after the king vacates its square. Other moves remain pseudo-legal until pins and check evasion are implemented. Castling is still pending, and each promotion square appears once.

## Build the web app

```powershell
npm.cmd --prefix frontend run lint
npm.cmd --prefix frontend run build
npm.cmd --prefix frontend run preview
```

Vite copies `web.browser.js` and `web.wasm` from `backend/wasm/dist/` to `frontend/public/wasm/` at startup and build time. The production site goes in `frontend/dist/`. Multiplayer still needs the WebSocket server.

### Rebuild the browser engine

Only rebuilding WebAssembly requires the npm dependencies in `backend/wasm/`. After changing the C++ board or its bindings, start Docker with Linux containers and run the cpp.js build. Restart Vite or build the frontend again to pick up the new files.

```powershell
npm.cmd --prefix backend/wasm ci
npm.cmd --prefix backend/wasm run build
```

## Project layout

| Path | Contents |
| --- | --- |
| `frontend/src/` | React board, game lobby and WebSocket client |
| `frontend/public/assets/` | Chess piece SVGs |
| `backend/src/engine/` | Board, bitboard and move search |
| `backend/wasm/` | cpp.js build configuration, npm manifests and C++ bindings in `src/` |
| `backend/wasm/dist/` | Prebuilt browser and Node.js runtimes, WebAssembly and the native library in `prebuilt/` |
| `backend/tools/`, `backend/tests/`, `backend/third_party/` | C++ runners, tests and doctest |
| `websocket-server/` | Node.js game server and its npm dependencies |
