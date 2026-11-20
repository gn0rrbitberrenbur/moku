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
