#include "game/tools/algebraic_to_index.hpp"

#include <gtest/gtest.h>
#include <string>

TEST(AlgebraicConversion, ValidInputsAcrossSupportedBoardSizes)
{
    for (int size = 5; size <= 20; ++size)
    {
        const char last_column = static_cast<char>('A' + size - 1);
        const std::string last_cell = std::string(1, last_column) + std::to_string(size);

        EXPECT_EQ(algebraic_to_index("A1", size), 0);
        EXPECT_EQ(algebraic_to_index("A2", size), size);
        EXPECT_EQ(algebraic_to_index("B1", size), 1);
        EXPECT_EQ(algebraic_to_index("b1", size), 1);
        EXPECT_EQ(algebraic_to_index(last_cell, size), size * size - 1);
    }
}

TEST(AlgebraicConversion, InvalidInputsAcrossSupportedBoardSizes)
{
    EXPECT_EQ(algebraic_to_index("", 15), -1);
    EXPECT_EQ(algebraic_to_index("Z1", 15), -1);
    EXPECT_EQ(algebraic_to_index("A0", 15), -1);

    for (int size = 5; size <= 20; ++size)
    {
        EXPECT_EQ(algebraic_to_index("A" + std::to_string(size + 1), size), -1);
        EXPECT_EQ(algebraic_to_index(std::string(1, static_cast<char>('A' + size)) + "1", size),
                  -1);
    }
}