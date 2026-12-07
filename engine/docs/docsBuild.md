# Build and Release Reference
Configure CMake from the repository root. The root project builds the core library,
protocol executables, C++ tests, and NNUE dataset generator according to its feature
options. WebAssembly uses a separate Emscripten build tree. The Python match runner
is a standalone package and is not a CMake binding target.

## 1. Requirements and Defaults
- The project declares CMake 3.15 as its minimum.
- The example CTest command uses `--test-dir` and requires CMake/CTest 3.20 or newer.
- A compiler supporting C++17 is required.
- Native builds require the platform thread library.
- Test builds fetch GoogleTest v1.14.0 from GitHub.
- WebAssembly builds require an installed and activated Emscripten SDK.
- The Python benchmark runner requires Python 3.11 or newer and the packages in
	`benchmarking/requirements.txt`.

When `CMAKE_BUILD_TYPE` is unset for a single-configuration generator, the root
project sets it to `Release`. `MOKU_BUILD_WASM` defaults to `OFF`; native builds do
not need Emscripten.

## 2. Configure, Build, and Test
From the repository root, configure and build the native project:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure --no-tests=error
```

To build the WebAssembly target separately, first activate the Emscripten SDK
environment, then run the matching platform script:

```powershell
.\scripts\build\build_wasm.ps1
```

```bash
bash scripts/build/build_wasm.sh
```

These scripts configure `build/wasm` with `MOKU_BUILD_WASM=ON`, disable unrelated
targets, and build `extended_moku_wasm`. The CMake cache is isolated from the native
build in `build/`. The generated JavaScript and WebAssembly module are located under
`build/wasm/engine/moku/`.

The full `scripts/build/build.ps1` and `scripts/build/build.sh` scripts build the native project
and then invoke the matching WASM script. They therefore require Emscripten to be
active as well. Use direct CMake commands for a native-only build.

## 3. Emscripten Environment

Install and activate the SDK:

```sh
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk
./emsdk install latest
./emsdk activate latest
```

On Linux or macOS, source `emsdk_env.sh` in each build shell:

```sh
source /path/to/emsdk/emsdk_env.sh
cd /path/to/moku
bash scripts/build/build_wasm.sh
```

On Windows, run `emsdk_env.bat` in Command Prompt and launch PowerShell from that
same prompt so it inherits the configured environment:

```bat
cd /d C:\tools\emsdk
emsdk.bat install latest
emsdk.bat activate latest
emsdk_env.bat
powershell.exe -NoProfile -ExecutionPolicy Bypass -File C:\path\to\moku\scripts\build\build_wasm.ps1
```

The `emcmake` command must be available in the active environment.

## 4. Targets
The active targets are `moku_core` (alias `moku::core`), `gomocup_moku`,
`extended_moku`, `engine_unit_tests`, `gomocup_protocol_tests`, and
`extended_protocol_tests`. When `MOKU_BUILD_NNUE=ON`, CMake also provides
`nnue_gen` and, with tests enabled, `nnue_tests`. `extended_moku_wasm` is enabled
only when `MOKU_BUILD_WASM=ON` and CMake is configured through Emscripten.

## 5. Runtime Use and Formatting
Run a native executable and send protocol commands through stdin. Use `INFO` for
supported runtime settings; see [configuration](docsConfig.md) and
[protocol documentation](docsGomocupProtocol.md).

The repository's clang-format configuration uses LLVM style with four-space
indentation, Allman braces, a 100-character column limit, and left-aligned
pointers and references.

## 6. CI and Release Workflow
The `Build and Release` workflow runs for pushed tags and manual dispatch. Native
artifacts build on `ubuntu-latest` and `windows-latest`; WebAssembly builds on
`ubuntu-latest` with Emscripten.

The workflow:

1. Checks out the repository and prepares platform build tools.
2. Configures and builds `gomocup_moku` and `extended_moku` on both native platforms.
3. Builds `extended_moku_wasm` and packages its JavaScript and WebAssembly outputs.
4. Uploads Linux, Windows, and WebAssembly artifacts.
5. Downloads the artifacts and invokes the GitHub Release action.

Native artifact filenames use the Git ref name with a leading `v` removed. The
WebAssembly archive uses the same value. This workflow naming is independent of
the CMake/runtime project version in `VERSION`.

## 7. Implementation Locations
- [Root CMakeLists.txt](../../CMakeLists.txt): project options, dependencies, and build routing.
- [Engine CMakeLists.txt](../moku/CMakeLists.txt): engine and WASM targets.
- [build.yml](../../.github/workflows/build.yml): build matrix and release jobs.
- [Build scripts](../../scripts): native and WebAssembly convenience scripts.
- [.clang-format](../../.clang-format): formatting rules.
- [Test reference](docsTests.md): focused validation commands.
- [Project README](../../README.md): quick-start instructions.