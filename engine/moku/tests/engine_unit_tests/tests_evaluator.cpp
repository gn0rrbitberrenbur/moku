#include "config.hpp"
#include "eval/evaluation.hpp"
#include "score.hpp"

#include <algorithm>
#include <cmath>
#include <gtest/gtest.h>
#include <set>
#include <vector>

class EvaluatorTest : public ::testing::Test
{
protected:
    GameConfig saved_config;

    void SetUp() override
    {
        saved_config = g_config;
        g_config.board_size = 15;
    }

    void TearDown() override
    {
        g_config = saved_config;
    }
};

// Test cases for the Evaluator class
TEST_F(EvaluatorTest, ScorePatternFiveInRow)
{
    Evaluator eval;
    EXPECT_GE(eval.score_pattern(5, 2), 100000); // win
    EXPECT_GE(eval.score_pattern(5, 1), 100000);
    EXPECT_GE(eval.score_pattern(5, 0), 100000);
}

TEST_F(EvaluatorTest, ScorePatternFourInRow)
{
    Evaluator eval;
    EXPECT_EQ(eval.score_pattern(4, 2), 50000); // Open-4
    EXPECT_EQ(eval.score_pattern(4, 1), 5000);  // Half-open 4
    EXPECT_EQ(eval.score_pattern(4, 0), 500);   // Blocked 4
}

TEST_F(EvaluatorTest, ScorePatternThreeInRow)
{
    Evaluator eval;
    EXPECT_EQ(eval.score_pattern(3, 2), 2000); // Open-3
    EXPECT_EQ(eval.score_pattern(3, 1), 200);  // Half-open 3
    EXPECT_EQ(eval.score_pattern(3, 0), 20);   // Blocked 3
}

TEST_F(EvaluatorTest, ScorePatternTwoInRow)
{
    Evaluator eval;
    EXPECT_EQ(eval.score_pattern(2, 2), 50);
    EXPECT_EQ(eval.score_pattern(2, 1), 10);
    EXPECT_EQ(eval.score_pattern(2, 0), 2);
}

TEST_F(EvaluatorTest, ScorePatternSingle)
{
    Evaluator eval;
    EXPECT_EQ(eval.score_pattern(1, 2), 3);
    EXPECT_EQ(eval.score_pattern(1, 1), 0);
    EXPECT_EQ(eval.score_pattern(1, 0), 0);
}

TEST_F(EvaluatorTest, PositionScoreCenter)
{
    Evaluator eval;
    int center_pos = 7 * 15 + 7; // Middle of board (H8)
    int corner_pos = 0;          // Corner (A1)

    EXPECT_GT(eval.position_score(center_pos), eval.position_score(corner_pos));
}

TEST_F(EvaluatorTest, PositionScoreSymmetry)
{
    Evaluator eval;
    // Symmetric positions should have the same score
    int pos1 = 3 * 15 + 3;   // D4
    int pos2 = 11 * 15 + 11; // L12

    EXPECT_EQ(eval.position_score(pos1), eval.position_score(pos2));
}

TEST_F(EvaluatorTest, AnalyzeLineHorizontal)
{
    Board board;
    Evaluator eval;

    board.make_move(4 * 15 + 1, true); // B5
    board.make_move(4 * 15 + 2, true); // C5
    board.make_move(4 * 15 + 3, true); // D5

    auto info = eval.analyze_line(board, 4 * 15 + 1, 1, 0, true);
    EXPECT_EQ(info.count, 3);
    EXPECT_EQ(info.open_ends, 2);
}

TEST_F(EvaluatorTest, AnalyzeLineVertical)
{
    Board board;
    Evaluator eval;

    board.make_move(2 * 15 + 4, true); // E3
    board.make_move(3 * 15 + 4, true); // E4
    board.make_move(4 * 15 + 4, true); // E5

    auto info = eval.analyze_line(board, 2 * 15 + 4, 0, 1, true);
    EXPECT_EQ(info.count, 3);
    EXPECT_EQ(info.open_ends, 2);
}

TEST_F(EvaluatorTest, AnalyzeLineAtEdge)
{
    Board board;
    Evaluator eval;

    board.make_move(0, true); // A1
    board.make_move(1, true); // B1
    board.make_move(2, true); // C1

    auto info = eval.analyze_line(board, 0, 1, 0, true);
    EXPECT_EQ(info.count, 3);
    EXPECT_EQ(info.open_ends, 1);
}

TEST_F(EvaluatorTest, EvaluateBoardEmpty)
{
    Board board;
    Evaluator eval;

    float score = eval.evaluate_board(board);
    EXPECT_EQ(score, 0.0f); // Empty board should have neutral score
}

TEST_F(EvaluatorTest, EvaluateBoardBlackAdvantage)
{
    Board board;
    Evaluator eval;

    board.make_move(0, true);
    board.make_move(1, true);
    board.make_move(2, true);
    board.make_move(100, false);

    float score = eval.evaluate_board(board);
    EXPECT_GT(score, 0.0f); // Black in advantage = positive score
}

TEST_F(EvaluatorTest, EvaluateBoardWhiteAdvantage)
{
    Board board;
    Evaluator eval;

    board.make_move(0, false);
    board.make_move(1, false);
    board.make_move(2, false);
    board.make_move(100, true);

    float score = eval.evaluate_board(board);
    EXPECT_LT(score, 0.0f); // White in advantage = negative score
}

TEST_F(EvaluatorTest, EvaluateBoardWinBlack)
{
    Board board;
    Evaluator eval;

    // Black wins
    board.make_move(0, true);
    board.make_move(1, true);
    board.make_move(2, true);
    board.make_move(3, true);
    board.make_move(4, true);

    float score = eval.evaluate_board(board);
    EXPECT_EQ(score, moku::score::MAX_HEURISTIC_SCORE);
}

TEST_F(EvaluatorTest, EvaluateBoardWinWhite)
{
    Board board;
    Evaluator eval;

    // White wins
    board.make_move(0, false);
    board.make_move(1, false);
    board.make_move(2, false);
    board.make_move(3, false);
    board.make_move(4, false);

    float score = eval.evaluate_board(board);
    EXPECT_EQ(score, -moku::score::MAX_HEURISTIC_SCORE);
}

TEST_F(EvaluatorTest, StaticEvaluationIsBounded)
{
    Board board;
    for (int pos = 0; pos < board.squares(); ++pos)
        board.make_move(pos, true);

    Evaluator eval;
    EXPECT_EQ(eval.evaluate_board(board), moku::score::MAX_HEURISTIC_SCORE);
}

TEST_F(EvaluatorTest, EvaluationDistinguishesOpenAndBlockedFours)
{
    Evaluator eval;
    Board open;
    for (int col = 5; col <= 8; ++col)
        open.make_move(open.pos(7, col), true);

    Board half_open = open;
    half_open.make_move(half_open.pos(7, 4), false);
    Board blocked = half_open;
    blocked.make_move(blocked.pos(7, 9), false);

    EXPECT_GT(eval.evaluate_board(open), 20000.0f);
    EXPECT_GT(eval.evaluate_board(half_open), 5000.0f);
    EXPECT_GT(eval.evaluate_board(open), eval.evaluate_board(half_open) + 10000.0f);
    EXPECT_GT(eval.evaluate_board(half_open), eval.evaluate_board(blocked) + 5000.0f);
}

TEST_F(EvaluatorTest, EvaluationFindsBrokenFourAndEdgeWinningField)
{
    Evaluator eval;
    Board broken;
    for (int col : {4, 5, 7, 8})
        broken.make_move(broken.pos(7, col), true);
    EXPECT_GT(eval.evaluate_board(broken), 6000.0f);
    EXPECT_LT(eval.evaluate_board(broken), 12000.0f);

    Board edge;
    for (int col = 0; col < 4; ++col)
        edge.make_move(edge.pos(7, col), true);
    EXPECT_GT(eval.evaluate_board(edge), 6000.0f);
    EXPECT_LT(eval.evaluate_board(edge), 12000.0f);

    edge.make_move(edge.pos(7, 4), false);
    EXPECT_LT(eval.evaluate_board(edge), 1000.0f);
}

TEST_F(EvaluatorTest, EvaluationFindsEveryFiveCellWinningGap)
{
    g_config.board_size = 5;
    Evaluator eval;
    const std::array<std::array<int, 4>, 4> lines = {
        {{{0, 0, 0, 1}}, {{0, 0, 1, 0}}, {{0, 0, 1, 1}}, {{4, 0, -1, 1}}}};
    for (const auto& line : lines)
    {
        for (int gap = 0; gap < 5; ++gap)
        {
            for (bool is_black : {true, false})
            {
                Board board;
                for (int i = 0; i < 5; ++i)
                {
                    if (i != gap)
                        board.make_move(board.pos(line[0] + i * line[2], line[1] + i * line[3]),
                                        is_black);
                }
                const int winning_move =
                    board.pos(line[0] + gap * line[2], line[1] + gap * line[3]);
                board.make_move(winning_move, is_black);
                EXPECT_TRUE(board.wins_at(winning_move, is_black));
                board.undo_move(winning_move);
                const float relative_score =
                    eval.evaluate_board(board) * (is_black ? 1.0f : -1.0f);
                EXPECT_GT(relative_score, 6000.0f) << "gap=" << gap;
                EXPECT_LT(relative_score, 12000.0f) << "gap=" << gap;
            }
        }
    }
}

TEST_F(EvaluatorTest, EvaluationDeduplicatesWinningFieldsAcrossDirections)
{
    Evaluator eval;
    Board crossing;
    for (int offset : {-2, -1, 1, 2})
    {
        crossing.make_move(crossing.pos(7, 7 + offset), true);
        crossing.make_move(crossing.pos(7 + offset, 7), true);
    }

    // Both broken fours win on the same square, so they are one immediate threat.
    EXPECT_GT(eval.evaluate_board(crossing), 6000.0f);
    EXPECT_LT(eval.evaluate_board(crossing), 15000.0f);

    Board two_threats = crossing;
    two_threats.make_move(two_threats.pos(3, 3), true);
    two_threats.make_move(two_threats.pos(3, 4), true);
    two_threats.make_move(two_threats.pos(3, 5), true);
    two_threats.make_move(two_threats.pos(3, 6), true);
    EXPECT_GT(eval.evaluate_board(two_threats), eval.evaluate_board(crossing) + 15000.0f);
}

TEST_F(EvaluatorTest, EvaluationRecognizesOpenSolidAndBrokenThrees)
{
    Evaluator eval;
    for (const std::vector<int>& cols : {std::vector<int>{5, 6, 7},
                                         std::vector<int>{5, 6, 8}})
    {
        Board open;
        for (int col : cols)
            open.make_move(open.pos(7, col), true);
        open.make_move(open.pos(7, 10), false);
        Board blocked = open;
        blocked.undo_move(blocked.pos(7, 10));
        blocked.make_move(blocked.pos(7, 4), false);

        EXPECT_GT(eval.evaluate_board(open), eval.evaluate_board(blocked) + 300.0f);
        EXPECT_LT(eval.evaluate_board(open), 6000.0f);
    }
}

TEST_F(EvaluatorTest, PatternEvaluationPreservesRotationAndColorSymmetry)
{
    Evaluator eval;
    for (int size : {5, 9, 15, 19})
    {
        g_config.board_size = size;
        Board board;
        board.make_move(board.pos(0, 0), true);
        board.make_move(board.pos(0, 1), true);
        board.make_move(board.pos(0, 3), true);
        board.make_move(board.pos(0, 4), true);
        board.make_move(board.pos(size - 1, 0), false);
        board.make_move(board.pos(size - 2, 1), false);
        board.make_move(board.pos(size - 3, 2), false);

        Board rotated;
        Board swapped;
        for (int row = 0; row < size; ++row)
        {
            for (int col = 0; col < size; ++col)
            {
                const int pos = board.pos(row, col);
                const int rotated_pos = rotated.pos(col, size - 1 - row);
                if (board.black[pos])
                    rotated.make_move(rotated_pos, true);
                if (board.white[pos])
                    rotated.make_move(rotated_pos, false);
            }
        }
        swapped.black = board.white;
        swapped.white = board.black;
        EXPECT_FLOAT_EQ(eval.evaluate_board(board), eval.evaluate_board(rotated)) << size;
        EXPECT_FLOAT_EQ(eval.evaluate_board(board), -eval.evaluate_board(swapped)) << size;
    }
}

TEST_F(EvaluatorTest, EvaluateBoardStmUsesSideToMoveSign)
{
    Board black_advantage;
    black_advantage.make_move(black_advantage.pos(7, 4), true);
    black_advantage.make_move(black_advantage.pos(7, 5), true);
    black_advantage.make_move(black_advantage.pos(7, 6), true);
    black_advantage.make_move(black_advantage.pos(0, 0), false);

    Evaluator eval;
    EXPECT_GT(eval.evaluate_board_stm(black_advantage, true), 0.0f);
    EXPECT_LT(eval.evaluate_board_stm(black_advantage, false), 0.0f);
    EXPECT_FLOAT_EQ(eval.evaluate_board_stm(black_advantage, true),
                    -eval.evaluate_board_stm(black_advantage, false));

    Board white_advantage;
    white_advantage.make_move(white_advantage.pos(7, 4), false);
    white_advantage.make_move(white_advantage.pos(7, 5), false);
    white_advantage.make_move(white_advantage.pos(7, 6), false);
    white_advantage.make_move(white_advantage.pos(0, 0), true);
    EXPECT_GT(eval.evaluate_board_stm(white_advantage, false), 0.0f);
    EXPECT_LT(eval.evaluate_board_stm(white_advantage, true), 0.0f);
}

TEST_F(EvaluatorTest, EvaluateBoardStmIsSymmetricUnderColorSwap)
{
    Board board;
    board.make_move(board.pos(6, 4), true);
    board.make_move(board.pos(6, 5), true);
    board.make_move(board.pos(7, 7), false);
    board.make_move(board.pos(8, 8), false);

    Board color_swapped;
    color_swapped.black = board.white;
    color_swapped.white = board.black;

    Evaluator eval;
    EXPECT_FLOAT_EQ(eval.evaluate_board_stm(color_swapped, true),
                    eval.evaluate_board_stm(board, false));
    EXPECT_FLOAT_EQ(eval.evaluate_board_stm(color_swapped, false),
                    eval.evaluate_board_stm(board, true));
}

TEST_F(EvaluatorTest, GetValidMovesEmpty)
{
    Board board;
    Evaluator eval;

    auto moves = eval.get_valid_moves(board);

    EXPECT_EQ(moves.size(), 1);
    EXPECT_EQ(moves[0], 7 * 15 + 7);
}

TEST_F(EvaluatorTest, GetValidMovesNearStones)
{
    Board board;
    Evaluator eval;

    board.make_move(7 * 15 + 7, true);

    auto moves = eval.get_valid_moves(board);

    EXPECT_GT(moves.size(), 1);

    bool center_in_moves = false;
    for (int m : moves)
    {
        if (m == 7 * 15 + 7)
            center_in_moves = true;
    }
    EXPECT_FALSE(center_in_moves);
}

TEST_F(EvaluatorTest, GetValidMovesNoFarPositions)
{
    Board board;
    Evaluator eval;

    board.make_move(0, true);

    auto moves = eval.get_valid_moves(board);

    int far_pos = 14 * 15 + 14;
    bool far_in_moves = false;
    for (int m : moves)
    {
        if (m == far_pos)
            far_in_moves = true;
    }
    EXPECT_FALSE(far_in_moves);
}

TEST_F(EvaluatorTest, GetValidMovesForMultipleStonesAreUniqueLegalAndNear)
{
    Board board;
    const std::vector<int> stones = {
        board.pos(0, 0), board.pos(7, 7), board.pos(8, 8)};
    board.make_move(stones[0], true);
    board.make_move(stones[1], false);
    board.make_move(stones[2], true);

    Evaluator eval;
    const std::vector<int> moves = eval.get_valid_moves(board);
    const std::set<int> unique_moves(moves.begin(), moves.end());

    EXPECT_EQ(unique_moves.size(), moves.size());
    EXPECT_TRUE(std::is_sorted(moves.begin(), moves.end()));
    ASSERT_FALSE(moves.empty());

    std::set<int> expected;
    for (int row = 0; row < board.size(); ++row)
    {
        for (int col = 0; col < board.size(); ++col)
        {
            const int position = board.pos(row, col);
            if (board.test_pos(position))
                continue;

            for (int stone : stones)
            {
                if (std::abs(row - board.row(stone)) <= 2 &&
                    std::abs(col - board.col(stone)) <= 2)
                {
                    expected.insert(position);
                    break;
                }
            }
        }
    }
    EXPECT_EQ(unique_moves, expected);

    for (int move : moves)
    {
        EXPECT_GE(move, 0);
        EXPECT_LT(move, board.squares());
        EXPECT_FALSE(board.test_pos(move));
    }
}

TEST_F(EvaluatorTest, AnalyzeLineDiagonalDownRight)
{
    Board board;
    Evaluator eval;
    int SIZE = g_config.board_size;

    board.make_move(2 * SIZE + 2, true); // C3
    board.make_move(3 * SIZE + 3, true); // D4
    board.make_move(4 * SIZE + 4, true); // E5

    auto info = eval.analyze_line(board, 2 * SIZE + 2, 1, 1, true);
    EXPECT_EQ(info.count, 3);
    EXPECT_EQ(info.open_ends, 2);
}

TEST_F(EvaluatorTest, AnalyzeLineDiagonalUpRight)
{
    Board board;
    Evaluator eval;
    int SIZE = g_config.board_size;

    board.make_move(4 * SIZE + 2, true); // C5
    board.make_move(3 * SIZE + 3, true); // D4
    board.make_move(2 * SIZE + 4, true); // E3

    auto info = eval.analyze_line(board, 4 * SIZE + 2, 1, -1, true);
    EXPECT_EQ(info.count, 3);
    EXPECT_EQ(info.open_ends, 2);
}

TEST_F(EvaluatorTest, ScoreWindowDiagonal)
{
    Evaluator eval;
    Board board;
    int SIZE = g_config.board_size;
    int base = 2 * SIZE + 2; // C3

    // diagonal three: C3 D4 E5
    board.make_move(base, true);
    board.make_move(base + SIZE + 1, true);
    board.make_move(base + 2 * (SIZE + 1), true);

    EXPECT_EQ(eval.score_window(board, base, 1, 1, true), 120);
}

TEST_F(EvaluatorTest, ScoreWindowTwoPieces)
{
    Evaluator eval;
    Board board;
    int base = (g_config.board_size / 2) * g_config.board_size + 5;

    board.make_move(base, true);
    board.make_move(base + 1, true);

    EXPECT_GT(eval.score_window(board, base, 1, 0, true), 0);
}

TEST_F(EvaluatorTest, ScoreWindowSinglePiece)
{
    Evaluator eval;
    Board board;
    int base = (g_config.board_size / 2) * g_config.board_size + 5;

    board.make_move(base, true);

    EXPECT_GT(eval.score_window(board, base, 1, 0, true), 0);
}

// Test cases for the move_priority function
TEST_F(EvaluatorTest, MovePriorityWinningMoveHighest)
{
    Evaluator eval;
    Board board;
    int SIZE = g_config.board_size;
    int row = SIZE / 2;
    int base = row * SIZE + 3;

    // black has four in a row: base..base+3, winning move at base+4
    board.make_move(base, true);
    board.make_move(base + 1, true);
    board.make_move(base + 2, true);
    board.make_move(base + 3, true);

    int win_move = base + 4;
    int far_move = 0; // A1 corner

    EXPECT_GT(eval.move_priority(board, win_move, true), eval.move_priority(board, far_move, true));
}

TEST_F(EvaluatorTest, MovePriorityBlockingOpponentThreat)
{
    Evaluator eval;
    Board board;
    int SIZE = g_config.board_size;
    int row = SIZE / 2;
    int base = row * SIZE + 3;

    // white (opponent) has three in a row -> black should prioritize blocking
    board.make_move(base, false);
    board.make_move(base + 1, false);
    board.make_move(base + 2, false);

    int block_move = base + 3;
    int far_move = 0;

    EXPECT_GT(eval.move_priority(board, block_move, true),
              eval.move_priority(board, far_move, true));
}

TEST_F(EvaluatorTest, MovePriorityCenterOverEdge)
{
    Evaluator eval;
    Board board;
    int SIZE = g_config.board_size;
    int center = (SIZE / 2) * SIZE + (SIZE / 2);
    int edge = 0;

    EXPECT_GT(eval.move_priority(board, center, true), eval.move_priority(board, edge, true));
}

// Test cases for the is_line_dead function
TEST_F(EvaluatorTest, IsLineDeadBothEndsBlocked)
{
    Evaluator eval;
    Board board;
    // O X X X O  -> black run of 3 blocked on both ends
    int row = (g_config.board_size / 2);
    int base = row * g_config.board_size + 5;

    board.make_move(base - 1, false); // O (white) before
    board.make_move(base, true);      // X
    board.make_move(base + 1, true);  // X
    board.make_move(base + 2, true);  // X
    board.make_move(base + 3, false); // O (white) after

    // run starts at base, length 3, horizontal (dx=1, dy=0)
    EXPECT_TRUE(eval.is_line_dead(board, base, 1, 0, 3, true));
}

TEST_F(EvaluatorTest, IsLineDeadOneEndOpen)
{
    Evaluator eval;
    Board board;
    // O X X X _  -> blocked only on the front end
    int row = (g_config.board_size / 2);
    int base = row * g_config.board_size + 5;

    board.make_move(base - 1, false); // O before
    board.make_move(base, true);      // X
    board.make_move(base + 1, true);  // X
    board.make_move(base + 2, true);  // X
    // base + 3 stays empty

    EXPECT_FALSE(eval.is_line_dead(board, base, 1, 0, 3, true));
}

TEST_F(EvaluatorTest, IsLineDeadBothEndsOpen)
{
    Evaluator eval;
    Board board;
    // _ X X X _  -> open on both ends
    int row = (g_config.board_size / 2);
    int base = row * g_config.board_size + 5;

    board.make_move(base, true);     // X
    board.make_move(base + 1, true); // X
    board.make_move(base + 2, true); // X

    EXPECT_FALSE(eval.is_line_dead(board, base, 1, 0, 3, true));
}

TEST_F(EvaluatorTest, IsLineDeadBlockedByEdge)
{
    Evaluator eval;
    Board board;
    // run starts at column 0, so the front end is the board edge (blocked),
    // and we block the back end with white -> dead
    int row = (g_config.board_size / 2);
    int base = row * g_config.board_size + 0; // column 0

    board.make_move(base, true);      // X at edge
    board.make_move(base + 1, true);  // X
    board.make_move(base + 2, true);  // X
    board.make_move(base + 3, false); // O after

    // front is edge (blocked), back blocked by white -> dead
    EXPECT_TRUE(eval.is_line_dead(board, base, 1, 0, 3, true));
}

TEST_F(EvaluatorTest, IsLineDeadVerticalBlocked)
{
    Evaluator eval;
    Board board;
    int SIZE = g_config.board_size;
    int col = SIZE / 2;
    int startRow = 4;
    int base = startRow * SIZE + col;

    // vertical: O X X X O
    board.make_move(base - SIZE, false);     // O above
    board.make_move(base, true);             // X
    board.make_move(base + SIZE, true);      // X
    board.make_move(base + 2 * SIZE, true);  // X
    board.make_move(base + 3 * SIZE, false); // O below

    EXPECT_TRUE(eval.is_line_dead(board, base, 0, 1, 3, true));
}

// Test cases for the score_window function
TEST_F(EvaluatorTest, ScoreWindowEmptyWindow)
{
    Evaluator eval;
    Board board;
    int row = g_config.board_size / 2;
    int base = row * g_config.board_size + 5;

    // empty window -> 0
    EXPECT_EQ(eval.score_window(board, base, 1, 0, true), 0);
}

TEST_F(EvaluatorTest, ScoreWindowBlockedByOpponent)
{
    Evaluator eval;
    Board board;
    int row = g_config.board_size / 2;
    int base = row * g_config.board_size + 5;

    // X X O _ _  -> contains opponent stone -> dead window -> 0
    board.make_move(base, true);
    board.make_move(base + 1, true);
    board.make_move(base + 2, false); // opponent

    EXPECT_EQ(eval.score_window(board, base, 1, 0, true), 0);
}

TEST_F(EvaluatorTest, ScoreWindowBrokenFour)
{
    Evaluator eval;
    Board board;
    int row = g_config.board_size / 2;
    int base = row * g_config.board_size + 5;

    // X X _ X X  -> broken four, own_count == 4
    board.make_move(base, true);
    board.make_move(base + 1, true);
    // base + 2 gap
    board.make_move(base + 3, true);
    board.make_move(base + 4, true);

    // expect the "4 stones" score (1200 per current WINDOW_SCORE table)
    EXPECT_EQ(eval.score_window(board, base, 1, 0, true), 1200);
}

TEST_F(EvaluatorTest, ScoreWindowSolidFive)
{
    Evaluator eval;
    Board board;
    int row = g_config.board_size / 2;
    int base = row * g_config.board_size + 5;

    // X X X X X -> five in a row, own_count == 5
    for (int i = 0; i < 5; i++)
    {
        board.make_move(base + i, true);
    }

    EXPECT_EQ(eval.score_window(board, base, 1, 0, true), 100000);
}

TEST_F(EvaluatorTest, ScoreWindowRunsOffBoard)
{
    Evaluator eval;
    Board board;
    int SIZE = g_config.board_size;
    int row = SIZE / 2;
    // start near the right edge so a horizontal window of 5 cannot fit
    int base = row * SIZE + (SIZE - 2);

    board.make_move(base, true);

    // window cannot fit on the board -> 0
    EXPECT_EQ(eval.score_window(board, base, 1, 0, true), 0);
}

TEST_F(EvaluatorTest, ScoreWindowWhitePieces)
{
    Evaluator eval;
    Board board;
    int row = g_config.board_size / 2;
    int base = row * g_config.board_size + 5;

    // three white stones, no black -> 3-stone score for white
    board.make_move(base, false);
    board.make_move(base + 1, false);
    board.make_move(base + 2, false);

    EXPECT_EQ(eval.score_window(board, base, 1, 0, false), 120);
}