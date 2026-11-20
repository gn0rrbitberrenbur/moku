# Test Module Reference
moku uses GoogleTest for engine, protocol, and NNUE contracts. CMake registers
individual cases with CTest through `gtest_discover_tests()`.

## 1. Test Targets and Coverage
| Target | Source | Main coverage |
| --- | --- | --- |
| `engine_unit_tests` | `tests/engine_unit_tests/` | Coordinate conversion, board, evaluation, search metrics, and transposition table |
| `gomocup_protocol_tests` | `tests/protocol_tests/gomocup_protocol_test.cpp` | Gomocup command responses, size 20, BOARD records, INFO silence, ABOUT formatting, and input handling |
| `extended_protocol_tests` | `tests/protocol_tests/extended_protocol_test.cpp` | Extended node and TT memory limits, search paths, metrics, and help |
| `nnue_tests` | `nnue/generate_dataset/tests/` | Core API contracts, dataset quality, generation, and shard serialization |

Core suite names include `AlgebraicConversion`, `BoardTest`, `EvaluatorTest`,
`TranspositionTableTest`, and `SearchMetricsTest`. Protocol fixtures are
`GomocupProtocolTest` and `ExtendedProtocolTest`; NNUE fixtures are `MokuContract`
and `DatasetQuality`.

Checks include coordinate conversion for every supported board size, move
mutation, all four winning directions for both colors at board edges,
side-to-move evaluation signs and color-swap symmetry, pattern windows,
deduplicated winning squares, open and broken threats, unique legal nearby
candidates, command settings, hash consistency, collision replacement,
bound-flag preservation, mate-score normalization, TT occupancy under
concurrent stores, deterministic tactical search, legal fallback moves and
board restoration after time/node aborts, per-search counter resets,
completed depths, live worker gauges, and final debug snapshots for
fixed-depth, serial timed, and SMP search.
Memory-budget checks cover rounding, minimum capacity, shrinking and restoring
capacity, cache invalidation, stable Zobrist keys, small-table collision locking,
and extended-protocol `max_memory` behavior.

## 2. Configuration and Build
From the repository root, in PowerShell:

```powershell
cmake -S . -B build-engine -DCMAKE_BUILD_TYPE=Release -DMOKU_BUILD_ENGINE=ON -DMOKU_BUILD_TESTS=ON -DMOKU_BUILD_NNUE=OFF
cmake --build build-engine --config Release --target engine_unit_tests gomocup_protocol_tests extended_protocol_tests
ctest --test-dir build-engine -C Release --output-on-failure --no-tests=error
```

Standalone CMake configuration fetches GoogleTest v1.14.0, so initial
configuration may need network access. Use a consistent build directory;
replace the example path if the existing configured build is elsewhere.
The examples use CTest's `--test-dir` option and require CMake/CTest 3.20 or newer;
the project configure minimum remains CMake 3.15.

## 3. Focused Runs
List discovered cases without running them:

```powershell
ctest --test-dir build-engine -C Release -N
```

Select related suites with one CTest regular expression:

```powershell
ctest --test-dir build-engine -C Release --output-on-failure -R "^(BoardTest|EvaluatorTest)\."
ctest --test-dir build-engine -C Release --output-on-failure -R "^(SearchMetricsTest|TranspositionTableTest)\."
ctest --test-dir build-engine -C Release --output-on-failure -R "^GomocupProtocolTest\."
```

For a multi-configuration Windows build, a direct GoogleTest run can use:

```powershell
& .\build-engine\engine\moku\Release\engine_unit_tests.exe --gtest_filter="TranspositionTableTest.*"
```

Executable locations differ for single-configuration generators. CTest avoids
hard-coding those binary locations.

## 4. Protocol Test Harness
Test subclasses expose protected command dispatch and board state.
The dedicated `ProtocolEngine` redirects stdout to a string stream and, when
needed, stdin to a supplied multiline input. It invokes the handler directly
rather than starting a child process.

The fixture resets selected global settings before each case. Its coordinate
helper checks the `X,Y` response shape, line ending, and coordinate bounds.
Protocol checks include legal search replies after `START 20` in both handlers,
legal replies after `TURN` and `BOARD`, field 3 handling, no stdout response to `INFO`, machine-readable
`ABOUT` output, ignored empty input lines, and CRLF command input.

The standalone binary protocol checks launch the real native executables
through a Python 3 standard-library driver. They are not registered with CTest.
The driver sends CRLF commands
through an open stdin pipe and waits for each reply before continuing. It
drains stderr separately and checks that `END` exits within one second with
stdin still open. Both suites cover `START 20`, `BEGIN`, consecutive `TURN`s,
`BOARD ... DONE` with both sides to move, silence for `INFO`, `ABOUT`,
`RESTART`, `TAKEBACK`, and rejection of unsupported optional commands
(`RECTSTART`, `PLAY`, `SWAP2BOARD`). The extended suite additionally covers
`DISPLAY` and `D`, `HELP`, `METRICS`, and the effects of valid, invalid, and
reset values for `INFO max_nodes` and `INFO max_memory` on actual search metrics.

Run the binary suites from the repository root (requires Python 3 and a native build):

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DMOKU_BUILD_ENGINE=ON
cmake --build build --config Release --target gomocup_moku extended_moku
python .\engine\moku\tests\protocol_tests\binary_protocol_driver.py .\build\engine\moku\gomocup_moku.exe gomocup integration
python .\engine\moku\tests\protocol_tests\binary_protocol_driver.py .\build\engine\moku\extended_moku.exe extended integration
```

With a multi-configuration generator, add `Release\` before each executable name.
Replace the final `integration` argument with `renju` for the strict `BOARD`
field-3 check.
The Renju tests require the engine to avoid a marked forbidden square, a
behavior the current freestyle engine does not implement. The default binary
suites do not certify rule variants, match-wide time or process-wide memory
limits, submission packaging, or playing strength. See
[Gomocup protocol limitations](docsGomocupProtocol.md) and
[match benchmarking](../../benchmarking/README.md).

## 5. Adding and Interpreting Tests
- Add cases to the appropriate existing source and suite.
- Configure global dimensions before constructing agents or tables. The board
  and evaluator fixtures save and restore the configuration; evaluator cases
  use a consistent 15x15 board, while coordinate conversion passes explicit
  sizes from 5 through 20.
- Save and restore shared settings and redirected streams when a test changes them.
- The size-20 cases use short timed searches; the TT suite also checks incremental
  hashing at the final slot after changing dimensions from 15 to 20.
  Use small search budgets for other focused checks.
- Check actual state and response content, not just whether a call returned.

## 6. Implementation Locations
- [Engine tests](../moku/tests/engine_unit_tests/): core and search suites.
- [Gomocup protocol tests](../moku/tests/protocol_tests/gomocup_protocol_test.cpp): protocol fixture and cases.
- [Extended protocol tests](../moku/tests/protocol_tests/extended_protocol_test.cpp): extension contracts.
- [NNUE tests](../../nnue/generate_dataset/tests/): generator and local engine contracts.
- [CMakeLists.txt](../moku/CMakeLists.txt): GoogleTest setup and CTest discovery.
- [Build workflow](../../.github/workflows/build.yml): current CI scope.