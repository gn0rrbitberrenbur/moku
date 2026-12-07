#include "search/minimax.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <iostream>
#include <limits>
#include <mutex>
#include <thread>

#include "../score.hpp"

/**
 * This file implements the Minimax class defined in ../include/agent/minimax.hpp, which uses the
 * minimax algorithm with alpha-beta pruning to determine the best move for a given board state.
 */

/**
 * This function checks if the time limit for the search has been reached.
 * @param None
 * @return bool Returns true if the time limit has been reached, false otherwise.
 */
bool MinimaxAgent::is_time_up()
{
    if (time_limit <= 0)
        return false;

    auto now = std::chrono::steady_clock::now();
    auto elapsed =
        std::chrono::duration_cast<std::chrono::milliseconds>(now - search_start).count();
    return elapsed >= time_limit;
}

// Atomically reserve a recursive node so SMP workers share the exact same limit.
bool MinimaxAgent::count_node()
{
    if (node_limit <= 0)
    {
        nodes_searched.fetch_add(1, std::memory_order_relaxed);
        return true;
    }

    long long current = nodes_searched.load(std::memory_order_relaxed);
    while (current < node_limit)
    {
        if (search_aborted.load(std::memory_order_relaxed))
            return false;
        if (nodes_searched.compare_exchange_weak(current, current + 1, std::memory_order_relaxed))
        {
            return true;
        }
    }

    search_aborted.store(true, std::memory_order_relaxed);
    return false;
}

/**
 * This function initiates the iterative deepening search to find the best move
 * for the current board state within a specified time limit.
 * It uses a loop to incrementally increase the search depth and calls the minimax function
 * to evaluate moves at each depth. The search can be aborted if the time limit is reached.
 * @param board A reference to the current Board object representing the game state.
 * @param is_black A boolean indicating whether the current player is black (true) or white (false).
 * @param time_limit_ms The time limit for the search in milliseconds.
 * @return int Returns the index of the best move found within the time limit,
 * or -1 if no valid moves are available.
 */
int MinimaxAgent::get_best_move_timed(Board& board, bool is_black, int time_limit_ms)
{
    reset_search_metrics(time_limit_ms);

    int best_move = -1;
    float best_score = 0;

    // get moves
    std::vector<int> moves = evaluator.get_valid_moves(board, is_black);
    root_candidates_count = moves.size();

    if (moves.empty())
    {
        finish_search_metrics(-1);
        return -1;
    }

    workers_active.store(1, std::memory_order_relaxed);

    // set best_move to first move as fallback
    best_move = moves[0];
    progress_best_move.store(best_move, std::memory_order_relaxed);
    last_root_candidates.clear();

    // initial hash
    uint64_t hash = tt.compute_hash(board, is_black);

    if (g_config.debug_output == true)
    {
        std::cerr << "[info] Starting iterative deepening (limit: " << time_limit_ms
                  << "ms, moves: " << moves.size() << ")" << std::endl;
    }

    // starting iterative deepening loop
    for (int depth = 1; depth <= max_depth; depth++)
    {
        search_aborted = false;
        progress_depth.store(depth, std::memory_order_relaxed);

        {
            std::vector<std::pair<int, int>> scored;
            scored.reserve(moves.size());
            for (int m : moves)
                scored.emplace_back(evaluator.move_priority(board, m, is_black), m);
            std::sort(scored.begin(), scored.end(),
                      [](const std::pair<int, int>& a, const std::pair<int, int>& b)
                      { return a.first > b.first; });
            for (size_t k = 0; k < moves.size(); k++)
                moves[k] = scored[k].second;
        }

        int current_best_move = moves[0];
        float current_best_score = is_black ? -std::numeric_limits<float>::infinity()
                                            : std::numeric_limits<float>::infinity();

        std::vector<RootCandidate> depth_candidates;
        depth_candidates.reserve(moves.size());

        for (size_t i = 0; i < moves.size(); i++)
        {
            int move = moves[i];

            if (is_time_up())
            {
                search_aborted = true;
                break;
            }

            uint64_t new_hash = tt.update_hash(hash, move, is_black);

            long long nodes_before = nodes_searched.load(std::memory_order_relaxed);
            board.make_move(move, is_black);
            float score;
            if (board.wins_at(move, is_black))
            {
                score = moku::score::terminal(is_black, 1);
            }
            else
            {
                // Root candidate scores feed policy targets and must be exact, not bounds.
                const float alpha = -std::numeric_limits<float>::infinity();
                const float beta = std::numeric_limits<float>::infinity();
                score = minimax(board, depth - 1, alpha, beta, !is_black, new_hash, 1, true);
            }
            board.undo_move(move);

            if (search_aborted)
            {
                break;
            }

            const long long move_nodes =
                nodes_searched.load(std::memory_order_relaxed) - nodes_before;
            depth_candidates.push_back(RootCandidate{move, score, move_nodes});

            if (is_black)
            {
                if (score > current_best_score)
                {
                    current_best_score = score;
                    current_best_move = move;
                }
            }
            else
            {
                if (score < current_best_score)
                {
                    current_best_score = score;
                    current_best_move = move;
                }
            }

            progress_best_move.store(current_best_move, std::memory_order_relaxed);
            progress_score.store(current_best_score, std::memory_order_relaxed);
            progress_score_valid.store(true, std::memory_order_relaxed);
        }

        // only if search was not aborted, update best move and print info
        if (!search_aborted)
        {
            best_move = current_best_move;
            best_score = current_best_score;
            last_root_candidates = std::move(depth_candidates);
            depth_completed.store(depth, std::memory_order_relaxed);

            // if winning move found, stop immediately
            if (std::abs(best_score) >= moku::score::MATE_THRESHOLD)
            {
                if (g_config.debug_output == true)
                {
                    std::cerr << "[info] Winning move found at depth " << depth << std::endl;
                }
                break;
            }
        }
        else
        {
            if (g_config.debug_output == true)
            {
                std::cerr << "[info] Depth " << depth << " aborted (time)" << std::endl;
            }
            break;
        }

        // check if the time is almost up before starting the next depth
        auto total_elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::steady_clock::now() - search_start)
                                 .count();

        if (total_elapsed * 10 > time_limit_ms)
        {
            if (g_config.debug_output == true)
            {
                std::cerr << "[info] Time limit reached after depth " << depth << std::endl;
            }
            break;
        }
    }

    last_root_score = best_score;
    finish_search_metrics(best_move);
    return best_move;
}

/**
 * This function implements the minimax algorithm with alpha-beta pruning.
 * It recursively evaluates the game tree to determine the best move for the current player.
 * @param board ; int ; A reference to the current Board object representing the game state.
 * @param depth ; int ; The current depth of the search.
 * @param alpha ; float ; The alpha value for alpha-beta pruning.
 * @param beta ; float ; The beta value for alpha-beta pruning.
 * @param is_maximizing ; bool ; A boolean indicating whether the current player is the maximizing
 * player.
 * @param hash The Zobrist hash of the current board state.
 */
float MinimaxAgent::minimax(Board& board, int depth, float alpha, float beta, bool is_maximizing,
                            uint64_t hash, int ply, bool exact_score)
{
    if (search_aborted.load(std::memory_order_relaxed))
        return 0;

    if (nodes_searched.load(std::memory_order_relaxed) % 1000 == 0)
    {
        // report progress to std::cerr
        if (g_config.debug_output == true)
        {
            report_progress();
        }
        if (is_time_up())
        {
            search_aborted.store(true, std::memory_order_relaxed);
            return 0;
        }
    }
    if (!count_node())
    {
        return 0;
    }

    float original_alpha = alpha;

    // lookup in transposition table
    TTEntry entry;
    tt_probes.fetch_add(1, std::memory_order_relaxed);
    bool tt_hit = tt.probe(hash, entry, ply);

    if (tt_hit)
    {
        tt_hits.fetch_add(1, std::memory_order_relaxed);

        if (entry.depth >= depth && (!exact_score || entry.depth == depth))
        {
            if (entry.flag == TTEntry::EXACT)
            {
                return entry.score;
            }
            if (!exact_score)
            {
                if (entry.flag == TTEntry::LOWERBOUND)
                {
                    alpha = std::max(alpha, entry.score);
                }
                if (entry.flag == TTEntry::UPPERBOUND)
                {
                    beta = std::min(beta, entry.score);
                }
            }

            if (!exact_score && alpha >= beta)
            {
                alpha_beta_cutoffs.fetch_add(1, std::memory_order_relaxed);
                return entry.score;
            }
        }
    }

    if (depth == 0)
    {
        float eval = evaluator.evaluate_board(board);
        tt.store(hash, eval, 0, TTEntry::EXACT, -1, ply);
        return eval;
    }

    std::vector<int> moves = evaluator.get_valid_moves(board, is_maximizing);

    if (moves.empty())
    {
        return 0.0f;
    }

    int tt_move = entry.best_move;

    {
        std::vector<std::pair<int, int>> scored;
        scored.reserve(moves.size());
        for (int m : moves)
        {
            if (m == tt_move)
                continue;
            scored.emplace_back(evaluator.move_priority(board, m, is_maximizing), m);
        }
        std::sort(scored.begin(), scored.end(),
                  [](const auto& a, const auto& b) { return a.first > b.first; });
        moves.clear();
        if (tt_move >= 0)
            moves.push_back(tt_move);
        for (auto& p : scored)
            moves.push_back(p.second);
    }

    int best_move = moves[0];

    if (is_maximizing)
    {
        float max_eval = -std::numeric_limits<float>::infinity();

        for (int move : moves)
        {
            if (search_aborted)
                break;

            uint64_t new_hash = tt.update_hash(hash, move, true);

            board.make_move(move, true);
            float eval;
            if (board.wins_at(move, true))
            {
                eval = moku::score::terminal(true, ply + 1);
            }
            else
            {
                eval = minimax(board, depth - 1, alpha, beta, false, new_hash, ply + 1,
                               exact_score);
            }
            board.undo_move(move);

            if (eval > max_eval)
            {
                max_eval = eval;
                best_move = move;
            }
            alpha = std::max(alpha, eval);

            if (beta <= alpha)
            {
                alpha_beta_cutoffs.fetch_add(1, std::memory_order_relaxed);
                break;
            }
        }
        if (!search_aborted)
        {
            int flag = (max_eval <= original_alpha) ? TTEntry::UPPERBOUND
                       : (max_eval >= beta)         ? TTEntry::LOWERBOUND
                                                    : TTEntry::EXACT;
            tt.store(hash, max_eval, depth, flag, best_move, ply);
        }
        return max_eval;
    }
    else
    {
        float min_eval = std::numeric_limits<float>::infinity();

        for (int move : moves)
        {
            if (search_aborted)
                break;

            uint64_t new_hash = tt.update_hash(hash, move, false);

            board.make_move(move, false);
            float eval;
            if (board.wins_at(move, false))
            {
                eval = moku::score::terminal(false, ply + 1);
            }
            else
            {
                eval = minimax(board, depth - 1, alpha, beta, true, new_hash, ply + 1,
                               exact_score);
            }
            board.undo_move(move);

            if (eval < min_eval)
            {
                min_eval = eval;
                best_move = move;
            }
            beta = std::min(beta, eval);

            if (beta <= alpha)
            {
                alpha_beta_cutoffs.fetch_add(1, std::memory_order_relaxed);
                break;
            }
        }
        if (!search_aborted)
        {
            int flag = (min_eval <= original_alpha) ? TTEntry::UPPERBOUND
                       : (min_eval >= beta)         ? TTEntry::LOWERBOUND
                                                    : TTEntry::EXACT;
            tt.store(hash, min_eval, depth, flag, best_move, ply);
        }
        return min_eval;
    }
}

/**
 * Determines the best move for the current player using the minimax algorithm.
 * @param board The current state of the board.
 * @param is_black A boolean indicating whether the current player is black.
 * @return int ; The position of the best move, or -1 if no valid moves.
 */
int MinimaxAgent::get_best_move(Board& board, bool is_black)
{
    reset_search_metrics(0);

    std::vector<int> moves = evaluator.get_valid_moves(board, is_black);
    root_candidates_count = moves.size();

    if (moves.empty())
    {
        finish_search_metrics(-1);
        return -1;
    }
    workers_active.store(1, std::memory_order_relaxed);
    progress_depth.store(max_depth, std::memory_order_relaxed);

    // calculate initial hash
    uint64_t hash = tt.compute_hash(board, is_black);

    std::sort(moves.begin(), moves.end(), [&](int a, int b)
              { return evaluator.position_score(a) > evaluator.position_score(b); });

    int best_move = moves[0];
    float best_score =
        is_black ? -std::numeric_limits<float>::infinity() : std::numeric_limits<float>::infinity();

    float alpha = -std::numeric_limits<float>::infinity();
    float beta = std::numeric_limits<float>::infinity();

    for (int move : moves)
    {
        uint64_t new_hash = tt.update_hash(hash, move, is_black);

        board.make_move(move, is_black);
        float score = board.wins_at(move, is_black)
                          ? moku::score::terminal(is_black, 1)
                          : minimax(board, max_depth - 1, alpha, beta, !is_black, new_hash, 1);
        board.undo_move(move);

        if (search_aborted.load(std::memory_order_relaxed))
            break;

        if (is_black && score > best_score)
        {
            best_score = score;
            best_move = move;
            alpha = std::max(alpha, score);
        }
        else if (!is_black && score < best_score)
        {
            best_score = score;
            best_move = move;
            beta = std::min(beta, score);
        }
        progress_best_move.store(best_move, std::memory_order_relaxed);
        progress_score.store(best_score, std::memory_order_relaxed);
        progress_score_valid.store(true, std::memory_order_relaxed);
    }

    if (!search_aborted.load(std::memory_order_relaxed))
        depth_completed.store(max_depth, std::memory_order_relaxed);
    else if (!std::isfinite(best_score))
        best_score = 0.0f;
    last_root_score = best_score;
    finish_search_metrics(best_move);
    return best_move;
}

/**
 * Lazy SMP: run several iterative-deepening searches in parallel that share the
 * transposition table. The main thread (id 0) determines the returned move; the
 * helper threads only warm/fill the shared TT so that the main thread searches
 * deeper. Helper threads stagger their start depth to widen the search.
 * @param board The current board state.
 * @param is_black Whether the side to move is black.
 * @param time_limit_ms Time budget in milliseconds.
 * @return The best move found by the main thread.
 */
int MinimaxAgent::get_best_move_timed_smp(Board& board, bool is_black, int time_limit_ms)
{
    unsigned int threads = g_config.cores;
    if (threads <= 1)
    {
        return get_best_move_timed(board, is_black, time_limit_ms);
    }

    // shared state
    reset_search_metrics(time_limit_ms);

    std::vector<int> root_moves = evaluator.get_valid_moves(board, is_black);
    root_candidates_count = root_moves.size();
    if (root_moves.empty())
    {
        finish_search_metrics(-1);
        return -1;
    }
    if (root_moves.size() == 1)
    {
        finish_search_metrics(root_moves[0]);
        return root_moves[0];
    }

    std::atomic<int> shared_best_move{root_moves[0]};
    progress_best_move.store(root_moves[0], std::memory_order_relaxed);
    std::mutex result_mutex;

    auto worker = [&](unsigned int thread_id)
    {
        workers_active.fetch_add(1, std::memory_order_relaxed);
        // each worker gets its own board copy so make/undo don't collide
        Board local = board;
        std::vector<int> moves = root_moves;
        uint64_t root_hash = tt.compute_hash(local, is_black);

        int local_best = moves[0];

        // helper threads skew starting depth to diversify the search
        int start_depth = 1 + (thread_id % 2);

        for (int depth = start_depth; depth <= max_depth; depth++)
        {
            if (thread_id == 0)
            {
                progress_depth.store(depth, std::memory_order_relaxed);
            }

            if (is_time_up())
            {
                search_aborted = true;
                break;
            }
            if (search_aborted)
                break;

            // order moves by priority (shared TT already influences deeper plies)
            {
                std::vector<std::pair<int, int>> scored;
                scored.reserve(moves.size());
                for (int m : moves)
                    scored.emplace_back(evaluator.move_priority(local, m, is_black), m);
                std::sort(scored.begin(), scored.end(),
                          [](const auto& a, const auto& b) { return a.first > b.first; });
                for (size_t k = 0; k < moves.size(); k++)
                    moves[k] = scored[k].second;
            }

            int current_best_move = moves[0];
            float current_best_score = is_black ? -std::numeric_limits<float>::infinity()
                                                : std::numeric_limits<float>::infinity();

            float alpha = -std::numeric_limits<float>::infinity();
            float beta = std::numeric_limits<float>::infinity();
            bool aborted_this_depth = false;

            for (int move : moves)
            {
                if (is_time_up())
                {
                    search_aborted = true;
                    aborted_this_depth = true;
                    break;
                }
                if (search_aborted)
                {
                    aborted_this_depth = true;
                    break;
                }

                uint64_t new_hash = tt.update_hash(root_hash, move, is_black);
                local.make_move(move, is_black);
                float score;
                if (local.wins_at(move, is_black))
                {
                    score = moku::score::terminal(is_black, 1);
                }
                else
                {
                    score = minimax(local, depth - 1, alpha, beta, !is_black, new_hash, 1);
                }
                local.undo_move(move);

                if (search_aborted)
                {
                    aborted_this_depth = true;
                    break;
                }

                if (is_black)
                {
                    if (score > current_best_score)
                    {
                        current_best_score = score;
                        current_best_move = move;
                    }
                    alpha = std::max(alpha, score);
                }
                else
                {
                    if (score < current_best_score)
                    {
                        current_best_score = score;
                        current_best_move = move;
                    }
                    beta = std::min(beta, score);
                }

                if (thread_id == 0)
                {
                    progress_best_move.store(current_best_move, std::memory_order_relaxed);
                    progress_score.store(current_best_score, std::memory_order_relaxed);
                    progress_score_valid.store(true, std::memory_order_relaxed);
                }
            }

            if (aborted_this_depth)
                break;

            local_best = current_best_move;

            {
                std::lock_guard<std::mutex> lock(result_mutex);
                if (depth > depth_completed.load(std::memory_order_relaxed))
                {
                    depth_completed.store(depth, std::memory_order_relaxed);
                    shared_best_move = local_best;
                }
            }

            if (std::abs(current_best_score) >= moku::score::MATE_THRESHOLD)
            {
                search_aborted = true;
                break;
            }
        }
        workers_active.fetch_sub(1, std::memory_order_relaxed);
    };

    std::vector<std::thread> pool;
    pool.reserve(threads - 1);
    for (unsigned int t = 1; t < threads; t++)
        pool.emplace_back(worker, t);

    worker(0); // run one search on the calling thread

    search_aborted = true; // signal helpers to stop
    for (auto& th : pool)
        th.join();

    finish_search_metrics(shared_best_move.load());
    return shared_best_move.load();
}

void MinimaxAgent::reset_search_metrics(int time_limit_ms)
{
    search_start = std::chrono::steady_clock::now();
    last_progress_report = search_start;
    time_limit = time_limit_ms;
    node_limit = g_config.max_nodes;
    search_aborted = false;
    nodes_searched.store(0, std::memory_order_relaxed);
    tt_hits.store(0, std::memory_order_relaxed);
    tt_probes.store(0, std::memory_order_relaxed);
    alpha_beta_cutoffs.store(0, std::memory_order_relaxed);
    depth_completed.store(0, std::memory_order_relaxed);
    workers_active.store(0, std::memory_order_relaxed);
    root_candidates_count = 0;
    progress_best_move.store(-1, std::memory_order_relaxed);
    progress_depth.store(0, std::memory_order_relaxed);
    progress_score.store(0.0f, std::memory_order_relaxed);
    progress_score_valid.store(false, std::memory_order_relaxed);
}

void MinimaxAgent::finish_search_metrics(int best_move)
{
    time_limit = 0;
    workers_active.store(0, std::memory_order_relaxed);
    progress_best_move.store(best_move, std::memory_order_relaxed);
    report_progress(true);
}

/**
 * Reports the current search progress, including elapsed time, nodes searched, TT hits, current
 * depth, best move, and score. A final snapshot bypasses the progress interval.
 * This function is called periodically during the search to provide real-time feedback on the
 * search status.
 * The metrics are reported in JSON format to std::cerr.
 * @note This function is thread-safe and uses a mutex to protect access to shared progress metrics.
 */
void MinimaxAgent::report_progress(bool finished)
{
    if (!g_config.debug_output)
    {
        return;
    }

    std::lock_guard<std::mutex> lock(progress_mutex);
    const auto now = std::chrono::steady_clock::now();
    if (!finished &&
        now - last_progress_report < std::chrono::milliseconds(g_config.metrics_logging_interval))
    {
        return;
    }
    last_progress_report = now;

    const auto elapsed_ms = std::max<long long>(
        1, std::chrono::duration_cast<std::chrono::milliseconds>(now - search_start).count());
    const auto nodes = nodes_searched.load(std::memory_order_relaxed);
    const int move = progress_best_move.load(std::memory_order_relaxed);

    std::cerr << "[METRICS] {\"event\":\"" << (finished ? "search_finished" : "search_progress")
              << "\""
              << ",\"elapsed_ms\":" << elapsed_ms << ",\"nodes_total\":" << nodes
              << ",\"tt_capacity_entries\":" << tt.size()
              << ",\"tt_allocated_bytes\":" << tt.allocated_bytes()
              << ",\"tt_occupancy_permille\":" << tt.occupancy_permille()
              << ",\"tt_probes_total\":" << tt_probes.load(std::memory_order_relaxed)
              << ",\"tt_hits_total\":" << tt_hits.load(std::memory_order_relaxed)
              << ",\"depth_completed\":" << depth_completed.load(std::memory_order_relaxed)
              << ",\"workers_active\":" << workers_active.load(std::memory_order_relaxed)
              << ",\"alpha_beta_cutoffs_total\":"
              << alpha_beta_cutoffs.load(std::memory_order_relaxed)
              << ",\"root_candidates_count\":" << root_candidates_count
              << ",\"nps\":" << nodes * 1000 / elapsed_ms
              << ",\"depth_current\":" << progress_depth.load(std::memory_order_relaxed)
              << ",\"best_move\":";

    if (move >= 0)
    {
        std::cerr << "{\"x\":" << move % g_config.board_size
                  << ",\"y\":" << move / g_config.board_size << "}";
    }
    else
    {
        std::cerr << "null";
    }

    std::cerr << ",\"score\":";
    if (progress_score_valid.load(std::memory_order_relaxed))
    {
        std::cerr << progress_score.load(std::memory_order_relaxed);
    }
    else
    {
        std::cerr << "null";
    }

    std::cerr << "}\n" << std::flush;
}