#include "game/board.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{
constexpr std::array<std::pair<int, int>, 4> DIRECTIONS = {
    {{1, 0}, {0, 1}, {1, 1}, {1, -1}}};

int run_length(const Board& board, int pos, bool is_black, int dx, int dy)
{
    const auto& stones = is_black ? board.black : board.white;
    int count = 1;
    for (int sign : {-1, 1})
    {
        int row = board.row(pos) + sign * dy;
        int col = board.col(pos) + sign * dx;
        while (board.in_bounds(row, col) && stones[board.pos(row, col)])
        {
            ++count;
            row += sign * dy;
            col += sign * dx;
        }
    }
    return count;
}

bool requires_exact_five(bool is_black)
{
    if ((g_config.rule & GOMOCUP_RULE_RENJU) != 0)
        return is_black;
    return (g_config.rule & GOMOCUP_RULE_EXACT_FIVE) != 0;
}

struct RenjuState
{
    std::bitset<MAX_SQUARES> black;
    int move;

    bool operator==(const RenjuState& other) const
    {
        return move == other.move && black == other.black;
    }
};

struct RenjuStateHash
{
    std::size_t operator()(const RenjuState& state) const
    {
        std::size_t hash = static_cast<std::size_t>(state.move);
        for (int start = 0; start < MAX_SQUARES; start += 64)
        {
            std::uint64_t word = 0;
            const int end = std::min(start + 64, MAX_SQUARES);
            for (int bit = start; bit < end; ++bit)
            {
                if (state.black[bit])
                    word |= std::uint64_t{1} << (bit - start);
            }
            hash ^= static_cast<std::size_t>(word) + 0x9e3779b9 + (hash << 6) + (hash >> 2);
        }
        return hash;
    }
};

using RenjuCache = std::unordered_map<RenjuState, bool, RenjuStateHash>;

bool is_legal_renju_black_move(const Board& board, int move, RenjuCache& cache);

int count_four_patterns(const Board& board, int move)
{
    std::vector<std::array<int, 4>> patterns;
    for (const auto& [dx, dy] : DIRECTIONS)
    {
        for (int start = -4; start <= 0; ++start)
        {
            bool in_bounds = true;
            int black_count = 0;
            int empty_pos = -1;
            std::array<int, 4> stones{};
            int stone_index = 0;

            for (int offset = 0; offset < 5; ++offset)
            {
                const int row = board.row(move) + (start + offset) * dy;
                const int col = board.col(move) + (start + offset) * dx;
                if (!board.in_bounds(row, col))
                {
                    in_bounds = false;
                    break;
                }

                const int pos = board.pos(row, col);
                if (board.black[pos])
                {
                    if (stone_index < static_cast<int>(stones.size()))
                        stones[stone_index] = pos;
                    ++black_count;
                    ++stone_index;
                }
                else if (!board.white[pos] && !board.unplayable[pos])
                {
                    empty_pos = pos;
                }
                else
                {
                    in_bounds = false;
                    break;
                }
            }

            if (!in_bounds || black_count != 4 || empty_pos < 0 ||
                std::find(stones.begin(), stones.end(), move) == stones.end())
                continue;

            Board completed = board;
            completed.black.set(empty_pos);
            if (run_length(completed, empty_pos, true, dx, dy) != 5)
                continue;

            std::sort(stones.begin(), stones.end());
            if (std::find(patterns.begin(), patterns.end(), stones) == patterns.end())
                patterns.push_back(stones);
        }
    }
    return static_cast<int>(patterns.size());
}

int count_open_three_patterns(const Board& board, int move, RenjuCache& cache)
{
    std::vector<std::array<int, 3>> patterns;
    for (const auto& [dx, dy] : DIRECTIONS)
    {
        for (int start = -3; start <= 0; ++start)
        {
            std::array<int, 3> stones{};
            int stone_index = 0;
            int extension = -1;
            bool valid = true;

            for (int offset = 0; offset < 4; ++offset)
            {
                const int row = board.row(move) + (start + offset) * dy;
                const int col = board.col(move) + (start + offset) * dx;
                if (!board.in_bounds(row, col))
                {
                    valid = false;
                    break;
                }

                const int pos = board.pos(row, col);
                if (board.black[pos])
                {
                    if (stone_index < static_cast<int>(stones.size()))
                        stones[stone_index] = pos;
                    ++stone_index;
                }
                else if (!board.white[pos] && !board.unplayable[pos])
                {
                    extension = pos;
                }
                else
                {
                    valid = false;
                    break;
                }
            }

            if (!valid || stone_index != 3 || extension < 0 ||
                std::find(stones.begin(), stones.end(), move) == stones.end())
                continue;

            const int before_row = board.row(move) + (start - 1) * dy;
            const int before_col = board.col(move) + (start - 1) * dx;
            const int after_row = board.row(move) + (start + 4) * dy;
            const int after_col = board.col(move) + (start + 4) * dx;
            if (!board.in_bounds(before_row, before_col) || !board.in_bounds(after_row, after_col))
                continue;

            const int before = board.pos(before_row, before_col);
            const int after = board.pos(after_row, after_col);
            if (board.black[before] || board.white[before] || board.unplayable[before] ||
                board.black[after] || board.white[after] || board.unplayable[after])
                continue;

            if (!is_legal_renju_black_move(board, extension, cache))
                continue;

            std::sort(stones.begin(), stones.end());
            if (std::find(patterns.begin(), patterns.end(), stones) == patterns.end())
                patterns.push_back(stones);
        }
    }
    return static_cast<int>(patterns.size());
}

bool is_legal_renju_black_move(const Board& board, int move, RenjuCache& cache)
{
    const RenjuState key{board.black, move};
    const auto cached = cache.find(key);
    if (cached != cache.end())
        return cached->second;

    if (move < 0 || move >= board.squares() || board.test_pos(move) || board.unplayable[move])
        return false;

    Board after = board;
    after.black.set(move);

    bool overline = false;
    bool exact_five = false;
    for (const auto& [dx, dy] : DIRECTIONS)
    {
        const int run = run_length(after, move, true, dx, dy);
        overline = overline || run > 5;
        exact_five = exact_five || run == 5;
    }

    bool legal = !overline;
    if (legal && !exact_five)
    {
        legal = count_four_patterns(after, move) < 2;
        if (legal)
            legal = count_open_three_patterns(after, move, cache) < 2;
    }
    cache.emplace(key, legal);
    return legal;
}
} // namespace

/**
 * This file implements the Board class defined in ../include/board.hpp, which represents the game
 * state of Gomoku. The Board class uses two bitsets to track the positions of black and white
 * pieces on a 15x15 board.
 */

/**
 * Outputs the current state of the board to the console. Black pieces are represented by 'X', white
 * pieces by 'O', and empty spaces by '.'.
 * @param None
 * @return void
 */
void Board::output_board() const
{
    int s = size();

    // Header
    std::cout << "   ";
    for (int c = 0; c < s; c++)
    {
        std::cout << (char)('A' + c) << " ";
    }
    std::cout << "\n";

    // Board
    for (int r = 0; r < s; r++)
    {
        std::cout << (r + 1 < 10 ? " " : "") << (r + 1) << " ";
        for (int c = 0; c < s; c++)
        {
            int p = pos(r, c);
            if (black[p])
                std::cout << "X ";
            else if (white[p])
                std::cout << "O ";
            else
                std::cout << ". ";
        }
        std::cout << "\n";
    }
}

/**
 * Makes a move on the board at the specified position for either black or white.
 * @param pos The position on the board, represented as an index (0-224) where the move is to.
 * @param is_black A boolean indicating whether the move is for black (true) or white (false).
 * @return void
 */
void Board::make_move(int pos, bool is_black)
{
    if (is_black)
        black.set(pos);
    else
        white.set(pos);
}

/**
 * Undoes a move on the board at the specified position, clearing both black and white pieces from
 * that position.
 * @param pos The position on the board, represented as an index (0-224) where the move is to be
 * undone.
 * @return void
 */
void Board::undo_move(int pos)
{
    black.reset(pos);
    white.reset(pos);
}

/**
 * Tests whether a given position on the board is occupied by either a black or white piece.
 * @param pos The position on the board, represented as an index (0-224) to be tested.
 * @return boolean ; true if the position is occupied by either a black or white piece, false
 * otherwise
 */
bool Board::test_pos(int pos) const
{
    return black[pos] || white[pos];
}

/**
 * Checks whether either player has won under the configured Gomocup rule.
 * @param None
 * @return boolean ; true if either player has won, false otherwise
 */
bool Board::check_win() const
{
    return has_won(true) || has_won(false);
}

bool Board::has_won(bool is_black) const
{
    const auto& stones = is_black ? black : white;
    bool exact_five = false;
    bool overline = false;
    for (int pos = 0; pos < squares(); ++pos)
    {
        if (!stones[pos])
            continue;
        for (const auto& [dx, dy] : DIRECTIONS)
        {
            const int run = run_length(*this, pos, is_black, dx, dy);
            exact_five = exact_five || run == 5;
            overline = overline || run > 5;
        }
    }
    if ((g_config.rule & GOMOCUP_RULE_RENJU) != 0 && is_black)
        return exact_five && !overline;
    return requires_exact_five(is_black) ? exact_five : exact_five || overline;
}

bool Board::wins_at(int move, bool is_black) const
{
    if (move < 0 || move >= squares())
        return false;
    bool exact_five = false;
    bool overline = false;
    for (const auto& [dx, dy] : DIRECTIONS)
    {
        const int run = run_length(*this, move, is_black, dx, dy);
        exact_five = exact_five || run == 5;
        overline = overline || run > 5;
    }
    if ((g_config.rule & GOMOCUP_RULE_RENJU) != 0 && is_black)
        return exact_five && !overline;
    return requires_exact_five(is_black) ? exact_five : exact_five || overline;
}

bool Board::is_legal_move(int move, bool is_black) const
{
    if (move < 0 || move >= squares() || test_pos(move) || unplayable[move])
        return false;
    if (!is_black || (g_config.rule & GOMOCUP_RULE_RENJU) == 0)
        return true;

    RenjuCache cache;
    return is_legal_renju_black_move(*this, move, cache);
}

void Board::mark_unplayable(int move)
{
    if (move >= 0 && move < squares())
        unplayable.set(move);
}