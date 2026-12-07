#pragma once
#include "config.hpp"

#include <bitset>
#include <iostream>

// max board size, compile time constant for bitset size
constexpr int MAX_SIZE = 20;
constexpr int MAX_SQUARES = MAX_SIZE * MAX_SIZE; // 400

class Board
{
public:
    // Stone positions and protocol-marked unavailable squares.
    std::bitset<MAX_SQUARES> black;
    std::bitset<MAX_SQUARES> white;
    std::bitset<MAX_SQUARES> unplayable;

    // dynamic bitset size based on config
    int size() const
    {
        return g_config.board_size;
    }
    int squares() const
    {
        return g_config.squares();
    }

    // helper functions to convert between 2D and 1D positions
    int pos(int row, int col) const
    {
        return row * size() + col;
    }
    int row(int p) const
    {
        return p / size();
    }
    int col(int p) const
    {
        return p % size();
    }

    bool in_bounds(int row, int col) const
    {
        return row >= 0 && row < size() && col >= 0 && col < size();
    }

    void output_board() const;
    void make_move(int pos, bool is_black);
    void undo_move(int pos);
    bool test_pos(int pos) const;
    bool check_win() const;
    bool has_won(bool is_black) const;
    bool wins_at(int pos, bool is_black) const;
    bool is_legal_move(int pos, bool is_black) const;
    void mark_unplayable(int pos);

};