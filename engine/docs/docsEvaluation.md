# Evaluation Module Reference
`Evaluator` provides static position scores, nearby candidate moves, and tactical
move-ordering priorities. It is a handcrafted evaluator.

## 1. Score Convention and Public Interface
| Method | Result |
| --- | --- |
| `evaluate_board(board)` | `float` score; positive favors black, negative favors white |
| `evaluate_board_stm(board, black_to_move)` | Same score from the side-to-move perspective |
| `get_valid_moves(board, is_black)` | Vector of nearby empty legal candidate indices |
| `move_priority(board, move, is_black)` | Ordering priority for a hypothetical move |
| `position_score(pos)` | Center-proximity score |
| `score_window(board, pos, dx, dy, is_black)` | Gap-aware five-cell window score |
| `analyze_line_fast(...)` | `LineInfo` with consecutive count and open ends |
| `is_line_dead(..., count, is_black)` | Whether both boundaries of a run are blocked |
| `score_pattern(count, open_ends)` | Legacy consecutive-pattern score |
| `analyze_line(...)` | Compatibility wrapper around `analyze_line_fast()` |

Direction arguments use `dx` for columns and `dy` for rows. Evaluation scans
horizontal, vertical, and both diagonal orientations. `LineInfo` stores
`count` and `open_ends`. The public `LineEval` type is retained for compatibility.

## 2. Position Evaluation
The evaluator adds signed center-proximity scores and examines every in-board
five-cell window along each line. Windows containing both colors contribute no
pattern for either color. The resulting score is black's feature total minus
white's, plus the signed position contribution
`max(0, board_size - ManhattanDistanceToCenter)`.

| Feature | Score per color |
| --- | ---: |
| Unblocked window with one / two stones | 1 / 10 |
| Distinct three-stone pattern | 120 |
| Distinct three that can make `.XXXX.` in one move | 500 instead of 120 |
| Distinct immediate winning square | 6000 |
| Two or more distinct immediate winning squares | Additional 10000 |
| At least one completed five-cell line | 50000 |

Overlapping windows with the same three stones on the same line count once.
The open-three definition includes broken threes. Each winning square is counted
once per color across all windows and directions: an open four has two winning
squares; a blocked or broken four can have one. A blocked pattern with no
unblocked five-cell window does not produce a winning-square contribution.
The extra multiple-winning-square bonus is awarded once per color. One- and
two-stone windows are intentionally counted individually.

These are heuristic units, not probabilities or centipawns. The weights do not
prove that a threat is forced and are not calibrated by this module. The public
`score_window()` and legacy `score_pattern()` keep their separate lookup tables
and are not the main evaluation formula. `evaluate_board()` clamps its final
score to `[-50000, +50000]`; terminal win scores belong to search and are kept
outside this range.

## 3. Candidate Generation and Ordering
On an empty board, `get_valid_moves()` returns the center index when it is
legal; otherwise it returns all legal squares. On a nonempty board, it collects
empty squares within offsets `-2` through `2` in both coordinates around every
stone. A bitset removes duplicates; the result is returned in ascending index
order. It excludes protocol-marked unavailable squares and, when Renju is
selected, forbidden moves for Black.

This is a restricted candidate generator, not a full Gomoku legality API.
Distant empty squares are omitted. `Board::is_legal_move()` performs the
occupancy and Renju checks for each generated candidate.

`move_priority()` inspects consecutive neighbors on both sides of a candidate:

| Tactical condition | Own-pattern bonus | Opponent-pattern blocking bonus |
| --- | --- | --- |
| At least four neighboring stones | 100000 | 50000 |
| Three neighbors and at least one open boundary | 10000 | 5000 |
| Two neighbors and two open boundaries | 1000 | 500 |

Center proximity is also included. This priority is used for ordering; it is
not the minimax value of the move.

## 4. Usage Example
```cpp
#include "eval/evaluation.hpp"

Board board;
Evaluator evaluator;
const float black_score = evaluator.evaluate_board(board);
const float white_to_move_score = evaluator.evaluate_board_stm(board, false);
const std::vector<int> candidates = evaluator.get_valid_moves(board, true);
```

An empty default board scores zero and produces the center candidate 112.
The side-to-move helper only flips the score sign; it does not run a different
evaluation or imply that an NNUE model is loaded.

## 5. Constraints
The module assumes valid indices, dimensions, disjoint color bitsets, and sensible
pattern arguments. Public scoring helpers do not comprehensively validate input.
Center scores are cached in module-level arrays keyed by the configured size.
Do not change dimensions concurrently with evaluation.

No incremental evaluation state is maintained on `Board`. The search evaluates
positions through this interface and detects move wins separately.

## 6. Implementation Locations
- [evaluation.hpp](../moku/eval/evaluation.hpp): public APIs and line-result types.
- [evaluation.cpp](../moku/eval/evaluation.cpp): scoring tables, scans, and candidates.
- [Search reference](docsSearch.md): consumers of scores and move priorities.
- [Core tests](../moku/tests/engine_unit_tests/tests_evaluator.cpp): `EvaluatorTest` suite.