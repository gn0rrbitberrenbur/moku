# moku
Moku is a C++17 Gomoku engine.

## Project overview
The engine uses a minimax-style search to find the best moves. It is designed to run as a protocol-based engine: commands are read from standard input and results are written to standard output.

The repository is organized as a CMake project and supports building engine binaries, tests, and NNUE tools from a single root configuration.

## Repository structure
```
moku/
├── CMakeLists.txt - top-level CMake configuration and project-wide options
├── benchmarking/ — Paired engine matches, protocol logging, and Elo/SPRT strength comparison
├── cmake/ - shared CMake modules for compiler warnings and dependencies
├── engine/ - engine source tree and documentation
│   └── moku/
│       ├── game/ - board logic and game rules
│       ├── search/ - minimax and search logic
│       ├── eval/ - evaluator and move ordering
│       ├── tt/ - transposition table and hashing
│       └── tests/ - unit and protocol tests
├── nnue/
│   └── generate_dataset/ - dataset generation utilities for NNUE experiments
├── scripts/ - convenience scripts for building and running tests on Windows and Linux
├── VERSION - canonical project version
├── LICENSE - project license
├── README.md - project overview
└── .github/ - repository automation and project instructions
```

## Build
### Build and test scripts
The project provides separate convenience scripts for each platform. These scripts wrap the underlying CMake configure/build/test commands and are intended to make local development easier.

To get started with the scripts see [the documentation](scripts/docs_scripts.md)

### Build the complete project with CMake
Configure the project from the repository root. By default, CMake enables the
engine, tests, and NNUE dataset generator; WebAssembly is disabled.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure --no-tests=error
```

To build only selected components, set the corresponding `MOKU_BUILD_ENGINE`, `MOKU_BUILD_TESTS`, or `MOKU_BUILD_NNUE`
CMake option to `OFF` during configuration.

The [test reference](engine/docs/docsTests.md#4-protocol-test-harness) also
describes how to run the standalone binary protocol checks with Python 3.

### WebAssembly build
The project can build the `extended_moku` engine for WebAssembly using Emscripten.

Make sure you have Emscriptem installed on your system ([See](https://emscripten.org/docs/getting_started/downloads.html))

The full build scripts also run this build, so activate the Emscripten SDK environment before running `scripts/build/build.ps1` or `scripts/build/build.sh`.

The dedicated `scripts/build/build_wasm.ps1` and `scripts/build/build_wasm.sh` scripts build only the WebAssembly target.

Both use `build/wasm` as a separate CMake build directory, the generated `extended_moku_wasm.js` and `.wasm` files are under `build/wasm/engine/moku/`.