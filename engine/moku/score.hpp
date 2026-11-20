#pragma once

namespace moku::score
{
inline constexpr float MATE_SCORE = 1'000'000.0f;
inline constexpr float MATE_THRESHOLD = 90'000.0f;
inline constexpr float MAX_HEURISTIC_SCORE = 50'000.0f;

inline float terminal(bool black_wins, int ply)
{
    return black_wins ? MATE_SCORE - static_cast<float>(ply)
                      : -MATE_SCORE + static_cast<float>(ply);
}
} // namespace moku::score
