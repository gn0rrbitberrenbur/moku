description: "Use when editing the Gomoku board, evaluation, search, transposition table, protocols, engine tests, or engine documentation."
applyTo: "engine/**"
# Engine Instructions

## Ownership And Build Routing

Apply `.github/copilot-instructions.md` as the repository-wide baseline. Paths in
the ownership list below are relative to the repository root.

  `moku_core` library, alias `moku::core`, protocol executables, and engine tests.
  `engine/moku/game/tools/algebraic_to_index.*` owns text coordinate conversion.
  each define an `Engine` for a separate executable. Keep translation-unit sets separate.
  `engine/moku/tests/protocol_tests/` contains stream-based protocol dispatch tests.
  game, tools, evaluation, search, TT, protocol, or configuration reference.

## Configuration And Board Contracts

  metrics interval 10 ms, unlimited nodes (`max_nodes=0`), and hardware thread
  count with a fallback of one.
  Runtime version comes from `MOKU_VERSION`, falling back to `"unknown"`.
  sizes 5 through 20. The NNUE generator separately validates sizes 5 through 19.
  `Board` stores black and white stones and protocol-marked unavailable squares
  in separate fixed-capacity bitsets.
  TT keys are initialized for the full 400-square storage. Both handlers clear
  cached entries when `START` resets the board; programmatic callers must also clear
  the TT when changing dimensions on a live agent because board size is not hashed.
  Board geometry reads the global configuration. Keep dimensions stable while
  positions, agents, and tables are in use; reconstruct geometry-dependent objects
  after a size change.
  `make_move` sets the selected color; `undo_move` clears both colors at that index.
  Gomocup rule bit 1 requires exactly five for both colors. Rule bit 4 selects
  Renju: Black wins with exactly five, White with five or more, and Black may not
  make an overline, double-four, or double-three. Renju takes precedence if both
  bits are set. Rule bits 2 (continuous play) and 8 (Caro) remain unsupported.
  Gomocup `BOARD` field 3 marks an unavailable square and is excluded from search.
  The helper returns `-1` for rejected input; a nonpositive size selects global size.

## Evaluation, Search, And Hashing

  for the supplied side to move. Preserve this distinction in callers and datasets.
  Candidates are sorted empty indices within Chebyshev distance two of existing stones;
  an empty board yields the center. Candidate moves differ from all empty squares.
  `-1`; the caller commits the selected move. Candidate generation filters
  protocol-marked squares and Renju-illegal Black moves. Preserve make/undo state consistency.
  `get_completed_depth()` exposes the completed-depth counter for consumers such as
  dataset quality gating; zero means no root iteration completed.
  Time checks are cooperative. Its root candidates carry move, black-positive score,
  and node count; each root candidate is searched with an independent full window
  that reuses only exact transposition-table entries at the same depth.
  the candidate collection. Multiworker SMP publishes the deepest completed result
  from any worker, while root score/candidate metadata retain their prior values.
  Check each entry point before consuming statistics.
  helper threads. TT probe/store operations use striped mutexes; metrics use atomic
  counters/gauges. Keep global configuration and positional-cache dimensions stable.
  Use `g_config.cores=1` for serial checks.
  minimax nodes (not root candidates) and is shared across SMP workers. Node claims
  must use the shared atomic counter so concurrent searches never exceed the limit.
  An interrupted search returns its best available legal move.
  An explicit TT byte budget rounds down to the largest fitting power-of-two capacity.
  Zero restores the default; positive budgets must fit at least one `TTEntry`.
  `size()` reports capacity. Resize only without concurrent search; changing capacity
  clears entries and occupancy, preserves Zobrist keys, and releases old storage.
  Lock striping uses slot indices so even tables smaller than 256 slots are safe.
  Zobrist generation uses seed 12345 and initializes every supported square at
  construction. Incremental hash updates toggle a stone and side-to-move. Preserve mate-score ply normalization and
  exact/lower/upper bound handling when editing probe/store.
  Occupancy counts filled slots once, including collision replacement, and resets
  on `clear()` with no concurrent search. Allocated bytes measure entry-vector storage.
  the interval-independent `search_finished` event on every search entry point,
  including early returns. Include `tt_capacity_entries`, `tt_allocated_bytes`,
  `tt_occupancy_permille`, `tt_probes_total`, `tt_hits_total`, `depth_completed`,
  `workers_active`, `alpha_beta_cutoffs_total`, and `root_candidates_count`.
  Search counters reset per call and aggregate SMP workers; TT occupancy persists.
  Completed depth only advances after a full root iteration; final active workers
  are zero. Consult `engine/docs/docsSearch.md` for metric semantics.
  copies. Validate tactical decisions and state restoration after search changes.

## Protocol Contracts

Both executables read stdin lines synchronously, uppercase command keywords, and flush
responses on stdout. Search occupies the command loop until it returns. Preserve exact
protocol responses; emit diagnostics and metrics to stderr.

  and `DONE`, `INFO key value`, `ABOUT`, `RESTART`, `TAKEBACK X,Y`, `END`, `RECTSTART`.
  the center on an empty board. `TURN` records the opponent move and replies using
  timed SMP; infer colors from existing stone counts.
  using counts and replies through single-thread timed search. Preserve both-color
  position-loading and reply-state tests when editing this logic.
  `max_memory`, `game_type`, `folder`, `depth`, and, in the extended
  protocol, `max_nodes`. Depth accepts 1 through 20; `max_nodes` accepts nonnegative
  values, with zero disabling the limit. `INFO rule` selects exact-five (bit 1)
  or Renju (bit 4) and clears the TT when its value changes. `timeout_match`,
  `time_left`, `game_type`, and `folder` remain stored metadata; trace consumers
  before assigning other settings new behavior.
  budget. Parse exactly one nonnegative
  `long long`; invalid input or allocation failure retains the table and setting and
  writes an error to stderr, with no stdout response. `START`/`RESTART` retain capacity.
  Standard Gomocup handling remains metadata-only. The budget is per table and excludes
  other engine storage, allocator overhead, and transient resize peak memory.
  otherwise 5000 ms. `INFO` writes diagnostics, when applicable, to stderr.
  Metrics toggling accepts at most one positive integer
  interval and replies exactly `METRICS True` or `METRICS False`.
  protocol's unsupported-board error. Preserve error text and stdout/stderr separation.

## Build And Focused Checks

The root project requires CMake >=3.15 and C++17. The verification commands below use
CMake/CTest >=3.20 for `--test-dir` support. Run them from the repository root:

```sh
cmake -S . -B build-engine -DCMAKE_BUILD_TYPE=Release -DMOKU_BUILD_ENGINE=ON -DMOKU_BUILD_TESTS=ON -DMOKU_BUILD_NNUE=OFF
cmake --build build-engine --config Release --target gomocup_moku extended_moku engine_unit_tests gomocup_protocol_tests extended_protocol_tests
ctest --test-dir build-engine -C Release --output-on-failure --no-tests=error
```

The core library contains board, coordinate conversion, evaluation, search, and TT
sources. Native protocol and test targets link this library through their engine
libraries. Register core additions in its source list. Python and NNUE consume
`moku::core`; changes to these APIs also require their focused checks.

Executables are under `build-engine/engine/moku/`, with `Release/` for
multi-configuration generators. GoogleTest discovers suite/case names. Use `ctest -N`
to choose a narrow filter; run `extended_protocol_tests` for extended dispatch changes.
Concurrency changes require checks beyond serial protocol tests.

The WebAssembly target is `extended_moku_wasm`. It requires an activated Emscripten
SDK and a separate CMake tree:

```sh
emcmake cmake -S . -B build/wasm -DCMAKE_BUILD_TYPE=Release -DMOKU_BUILD_WASM=ON -DMOKU_BUILD_ENGINE=OFF -DMOKU_BUILD_TESTS=OFF -DMOKU_BUILD_NNUE=OFF
cmake --build build/wasm --config Release --target extended_moku_wasm
```

Use `scripts/build_wasm.ps1` or `scripts/build_wasm.sh` for the corresponding
platform. The WASM outputs are under `build/wasm/engine/moku/`. The full build scripts
also run this dedicated build after the native build and therefore require Emscripten.

Follow root `.clang-format` formatting. Update affected module references,
README content, and these instructions with current implementation facts in English.