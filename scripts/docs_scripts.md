# Build and test scripts

Run the scripts from the repository root. PowerShell helpers use `build/` and Bash
helpers use the same path. Each helper configures its own option set, so use a
separate build directory when you need to preserve another configuration.

## Full builds

- `scripts/build/build.ps1` and `scripts/build/build.sh` configure and build the native engine,
	tests, and NNUE generator, then invoke the WebAssembly build. Activate Emscripten
	before running either script.
- `scripts/build/build_wasm.ps1` and `scripts/build/build_wasm.sh` configure `build/wasm` and
	build only `extended_moku_wasm`; they also require an active Emscripten SDK.

For native-only builds, use the direct CMake commands in
[the engine build reference](../engine/docs/docsBuild.md).

## Component builds

The paired `./build/build_*.ps1` and `./build/build_*.sh` helpers configure or build these targets:

- `./build/build_extended_moku`: `extended_moku`.
- `./build/build_gomocup_moku`: `gomocup_moku`.
- `./build/build_nnue_gen`: `nnue_gen`.
- `./build/build_engine_unit_tests`: `engine_unit_tests`.
- `./build/build_gomocup_protocol_tests`: `gomocup_protocol_tests`.

The `./build/build_core` helper predates the current CMake target graph and requests `_core`;
the active shared-library target is `moku_core` (alias `moku::core`). Prefer direct
CMake for that target.

## Test runners

- `./run/run_all_tests.ps1` and `./run/run_all_tests.sh` run every CTest case discovered in `build/`.
- The selective `./run/run_engine_unit_tests`, `./run/run_gomocup_protocol_tests` scripts filter CTest names using 	executable names or `tests`.
	CMake currently registers GoogleTest cases by suite and case, so these filters do
	not match the discovered names. Use `ctest -N` and the suite filters in
	[docsTests.md](../engine/docs/docsTests.md) instead.

CTest runner scripts operate on an existing `build/` directory; build the relevant
targets first. CTest's `--test-dir` option requires CMake 3.20 or newer.