# Engine

The engine builds two separate console executables over the shared `moku_core`
library: `gomocup_moku` for Gomocup communication and `extended_moku` for local
display, help, and search-metrics commands. Both read line-based commands from stdin.

## Build and test

Configure from the repository root with CMake 3.15 or newer and a C++17 compiler:

```sh
cmake -S . -B build-engine -DCMAKE_BUILD_TYPE=Release -DMOKU_BUILD_ENGINE=ON -DMOKU_BUILD_TESTS=ON -DMOKU_BUILD_NNUE=OFF
cmake --build build-engine --config Release --target gomocup_moku extended_moku engine_unit_tests gomocup_protocol_tests extended_protocol_tests
ctest --test-dir build-engine -C Release --output-on-failure --no-tests=error
```

Test configuration fetches GoogleTest v1.14.0 unless a local FetchContent source is
provided. The full CMake and Emscripten build setup is in [docsBuild.md](docs/docsBuild.md).

## Protocol summary

Both executables support the core Gomocup commands:

| Command | Parameters | Description |
| --- | --- | --- |
| `START` | `size` (5-20; optional, default: 15) | Initializes an empty square board. |
| `BEGIN` | none | Requests the first move; on an empty board, the engine plays the center. |
| `TURN` | `X,Y` | Reports the opponent's move and requests an engine move. |
| `BOARD` | Data block of `X,Y,field` lines, terminated by `DONE` | Loads a complete position and requests the next move. `field` is `1` for an own stone and `2` for an opponent's stone. |
| `INFO` | `key value`, e.g. `timeout_turn 10000` or `depth 8` | Sets search settings or stores manager metadata. `depth` (1-20) is a moku extension. |
| `ABOUT` | none | Returns engine information. |
| `RESTART` | none | Resets the board while keeping its size. |
| `TAKEBACK` | `X,Y` | Removes the stone at the specified coordinates. |
| `END` | none | Stops the engine. |

`extended_moku` also supports these commands:

| Command | Parameters | Description |
| --- | --- | --- |
| `DISPLAY` or `D` | none | Displays the current board and stone counts. |
| `HELP` | none | Prints a short command summary. |
| `METRICS` | Optional interval in milliseconds | Toggles diagnostics and search-metric output; replies with `METRICS True` or `METRICS False`. |
| `INFO max_memory` | Nonnegative byte budget | Limits TT entry storage to a power-of-two capacity, at most `2^23` entries; `0` restores the default capacity. Standard Gomocup handling remains metadata-only. |
| `INFO max_nodes` | Nonnegative recursive node limit | Limits recursive minimax node visits across SMP workers; `0` disables the limit. |

Coordinates use the `X,Y` format. Command names are case-insensitive.

The Gomocup executable accepts board sizes 5 through 20. The NNUE generator has
its own supported size range of 5 through 19. For example,
`INFO max_memory 67108864` bounds TT entry-vector storage in the extended engine
for the active search agent; it is not a process-wide memory limit. See
[INFO max_memory](docs/docsExtendedProtocol.md#info-max_memory).
Both protocol handlers initialize Zobrist keys for all 400 squares and clear cached
entries when `START` resets the board. Their protocol tests include a search after
`START 20`.

Metrics output is disabled by default. The `METRICS [interval_ms]` command toggles
diagnostics and search metrics; an optional positive integer sets the progress interval.
The command replies with `METRICS True` or `METRICS False`. Search events use `[METRICS]`
JSON on stderr. See the [extended protocol reference](docs/docsExtendedProtocol.md#6-metrics)
for details.

An empty board starts at its center. The default board size is 15, search depth is 12,
and turn time is 20 seconds. The [documentation overview](docs/docsOverview.md)
links the detailed game, search, protocol, and test references.

## Documentation
