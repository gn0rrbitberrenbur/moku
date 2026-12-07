#include "config.hpp"
#include "game/board.hpp"

#include <array>
#include <cstddef>
#include <gtest/gtest.h>
#include <utility>

class BoardTest : public ::testing::Test
{
protected:
    GameConfig saved_config;

    void SetUp() override
    {
        saved_config = g_config;
        g_config.board_size = 7;
        g_config.rule = 0;
    }

    void TearDown() override
    {
        g_config = saved_config;
    }
};

TEST_F(BoardTest, MakeUndoAndTestPosition)
{
    Board board;
    const int black_move = board.pos(0, 0);
    const int white_move = board.pos(1, 0);

    board.make_move(black_move, true);
    board.make_move(white_move, false);

    EXPECT_TRUE(board.black[black_move]);
    EXPECT_FALSE(board.white[black_move]);
    EXPECT_FALSE(board.black[white_move]);
    EXPECT_TRUE(board.white[white_move]);
    EXPECT_TRUE(board.test_pos(black_move));
    EXPECT_TRUE(board.test_pos(white_move));

    board.undo_move(black_move);
    board.undo_move(white_move);
    EXPECT_FALSE(board.test_pos(black_move));
    EXPECT_FALSE(board.test_pos(white_move));
}

TEST_F(BoardTest, WinDetectionCoversEveryDirectionColorAndBoardEdge)
{
    Board geometry;
    const int size = geometry.size();
    const std::array<std::pair<int, int>, 4> directions = {
        {{0, 1}, {1, 0}, {1, 1}, {-1, 1}}};
    const std::array<std::pair<int, int>, 4> starts = {
        {{0, 1}, {1, 0}, {0, 0}, {size - 1, 0}}};

    for (bool is_black : {true, false})
    {
        for (std::size_t direction = 0; direction < directions.size(); ++direction)
        {
            Board board;
            const auto [row_step, col_step] = directions[direction];
            const auto [start_row, start_col] = starts[direction];
            for (int offset = 0; offset < 4; ++offset)
            {
                const int row = start_row + row_step * offset;
                const int col = start_col + col_step * offset;
                board.make_move(board.pos(row, col), is_black);
            }

            const int winning_move =
                board.pos(start_row + row_step * 4, start_col + col_step * 4);
            ASSERT_FALSE(board.check_win());
            EXPECT_TRUE(board.wins_at(winning_move, is_black))
                << "color=" << (is_black ? "black" : "white")
                << ", direction=" << direction;
            EXPECT_FALSE(board.wins_at(winning_move, !is_black));

            board.make_move(winning_move, is_black);
            EXPECT_TRUE(board.check_win());
            EXPECT_TRUE(board.wins_at(winning_move, is_black));
        }
    }
}

TEST_F(BoardTest, UncommittedWinningMoveIsNotYetOnBoard)
{
    Board board;
    for (int col = 0; col < 4; ++col)
        board.make_move(board.pos(0, col), true);

    EXPECT_FALSE(board.check_win());
    EXPECT_TRUE(board.wins_at(board.pos(0, 4), true));
}

TEST_F(BoardTest, ExactFiveRuleRejectsOverlinesAsWins)
{
    g_config.rule = GOMOCUP_RULE_EXACT_FIVE;
    Board board;
    for (int col = 1; col <= 5; ++col)
        board.make_move(board.pos(3, col), true);

    EXPECT_TRUE(board.check_win());
    board.make_move(board.pos(3, 6), true);
    EXPECT_FALSE(board.check_win());
    EXPECT_FALSE(board.wins_at(board.pos(3, 6), true));

    g_config.rule = 0;
    EXPECT_TRUE(board.check_win());
}

TEST_F(BoardTest, RenjuRejectsBlackOverlineAndAllowsExactFive)
{
    g_config.rule = GOMOCUP_RULE_RENJU;
    Board board;
    for (int col = 1; col <= 5; ++col)
        board.make_move(board.pos(3, col), true);
    EXPECT_FALSE(board.is_legal_move(board.pos(3, 6), true));

    Board exact_five;
    for (int col = 1; col <= 4; ++col)
        exact_five.make_move(exact_five.pos(3, col), true);
    const int winning_move = exact_five.pos(3, 5);
    EXPECT_TRUE(exact_five.is_legal_move(winning_move, true));
    exact_five.make_move(winning_move, true);
    EXPECT_TRUE(exact_five.wins_at(winning_move, true));

    Board white_overline;
    for (int col = 1; col <= 5; ++col)
        white_overline.make_move(white_overline.pos(3, col), false);
    white_overline.make_move(white_overline.pos(3, 6), false);
    EXPECT_TRUE(white_overline.check_win());
}

TEST_F(BoardTest, RenjuRejectsBlackDoubleFourAndDoubleThree)
{
    g_config.rule = GOMOCUP_RULE_RENJU;
    Board double_four;
    for (int col : {2, 4, 5})
        double_four.make_move(double_four.pos(3, col), true);
    for (int row : {2, 4, 5})
        double_four.make_move(double_four.pos(row, 3), true);
    EXPECT_FALSE(double_four.is_legal_move(double_four.pos(3, 3), true));

    Board double_three;
    double_three.make_move(double_three.pos(3, 2), true);
    double_three.make_move(double_three.pos(3, 4), true);
    double_three.make_move(double_three.pos(2, 3), true);
    double_three.make_move(double_three.pos(4, 3), true);
    EXPECT_FALSE(double_three.is_legal_move(double_three.pos(3, 3), true));
    EXPECT_TRUE(double_three.is_legal_move(double_three.pos(3, 3), false));
}

TEST_F(BoardTest, UnplayableProtocolMarkersAreNotLegalMoves)
{
    Board board;
    const int marked = board.pos(3, 3);
    board.mark_unplayable(marked);

    EXPECT_FALSE(board.is_legal_move(marked, true));
    EXPECT_FALSE(board.is_legal_move(marked, false));
    EXPECT_FALSE(board.test_pos(marked));
}
