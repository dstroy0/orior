// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: GAM-2-002
/**
 * @file board_width.cu
 * @brief The width of a board, read back off its flattening by the period detector.
 *
 * @note Run bash examples/game_theory/build_game_theory.sh board_width [games].
 * @note A board flattened row by row repeats at its width. The detector reads the final positions of games of Reversi
 *       concatenated, row by row and column by column. The null is the same pieces on the same squares in a drawn
 *       arrangement. It keeps the count of each color and the occupied squares, and it moves which color sits where.
 * @note A two-heap subtraction grid carries two axes of structure. One is the width it is laid out at, and one is the
 *       Grundy period of its game along each row. The detector returns one of them, and the run counts which. The same
 * grids shuffled return the width at the chance rate.
 * @note The games of Reversi run on the record machine, a game a lane, and the twister on the device draws each move.
 *       The Grundy sequences run on the record machine too, and each cell of a grid is the exclusive or of two values.
 */
#include "../../../includes/platform/platform.h"
#include "../../../includes/platform/platform_device.h"
#include "../period_detector.h"
#include "../reversi_record.h"
#include "../subtraction_record.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

/** @brief The widths that the two-heap grids are laid out at. */
#define WIDTH_COUNT 5u
static const unsigned int WIDTHS[WIDTH_COUNT] = {12u, 16u, 20u, 24u, 32u};

/** @brief The positions of the sequence that names the own period of a game. */
#define WIDTH_SEQUENCE 512u

/**
 * @brief The pool of the program. The detector takes two host cells of 51200000 bytes, and a sweep takes a temporary
 *        cell of 321143680 bytes.
 */
extern "C" unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 30u;
}

/**
 * @brief The pool of the device. The device writes the lane of the Reversi count of 46980 steps, and one cell of its
 *        arena is 94633396 bytes.
 */
static const unsigned long long s_device_pool_bytes = 1ULL << 30u;

extern "C" unsigned long long device_pool_bytes(void)
{
    return s_device_pool_bytes;
}

/** @brief The games of the null of the grids, the first of the sweep. */
#define WIDTH_SHUFFLED_GAMES 20u

/** @brief The labels of the readings of a grid, in the order of their first sight. */
#define WIDTH_LABELS 4u
static const char *const WIDTH_LABEL_TEXT[WIDTH_LABELS] = {"the width",
                                                           "the width off by one, which is diagonal content",
                                                           "the game's own Grundy period", "a combination of the two"};

/** @brief The buffers of the detector on one set of series. */
typedef struct
{
    GameProgram lag;                   /**< The lag program. */
    unsigned int steps[DETECTOR_SUMS]; /**< Its steps. */
    unsigned int *values;              /**< The values on the device [OWNS]. */
    unsigned int *index;               /**< The index of a sweep on the device [OWNS]. */
    unsigned int *out;                 /**< The records of a sweep [OWNS]. */
    unsigned int *host_index;          /**< The index on the host [OWNS]. */
    unsigned int *sums;                /**< The sums of a sweep [OWNS]. */
} WidthDetector;

/**
 * @brief Reads series of value records on the device with the detector.
 *
 * @param[in,out] results   The results [BORROWS].
 * @param[in]     detector  The buffers [BORROWS].
 * @param[in]     series    The series, each `positions` values, then one zero record [BORROWS].
 * @param[in]     count     The series.
 * @param[in]     positions The values of a series.
 * @param[in]     longest   The window.
 * @param[out]    readings  The reading of each [BORROWS].
 * @return                  1 where every step ran.
 */
static int width_read(SimResults *results, WidthDetector *detector, unsigned long long count,
                      unsigned long long positions, unsigned int longest, DetectorReading *readings)
{
    DetectorLagSums *const sums =
        (DetectorLagSums *)platform_cell_cleared((embed_word)(count * (longest + 1ULL)), EMBED_SIZEOF(DetectorLagSums),
                                                 platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = sums != EMBED_NULL;
    const DetectorSweep sweep = {&detector->lag, detector->steps,      detector->values, count,         positions,
                                 longest,        detector->host_index, detector->index,  detector->out, detector->sums};
    ok = ok && detector_sweep(results, &sweep, sums);
    unsigned long long undecided = 0ULL;
    for (unsigned long long one = 0ULL; ok && (one < count); one += 1ULL)
    {
        ok = detector_detect(&sums[one * (longest + 1ULL)], positions, longest, &readings[one]);
        undecided += (ok && !readings[one].decided) ? 1ULL : 0ULL;
    }
    sim_check(results, ok && (undecided == 0ULL), "every reading is decided at the precision that it asked for");
    platform_cell_released(sums, platform_place_g_program_owner);
    return ok;
}

/** @brief Sends value records to the detector: one limb a value, then a zero record. */
static int width_send(SimResults *results, WidthDetector *detector, const unsigned int *values,
                      unsigned long long count)
{
    return sim_status_check(results, !platform_device_crossed_into(detector->values, values, count * 4ULL),
                            "values sent") &&
           sim_status_check(results, !platform_device_filled(detector->values + count, (unsigned char)(0), 4ULL),
                            "zero record set");
}

/** @brief The next combination of size k of 1 to n, least first, in place. 0 past the last. */
static int width_next(unsigned int *chosen, unsigned int size, unsigned int largest)
{
    for (unsigned int place = size; place > 0u; place -= 1u)
    {
        if (chosen[place - 1u] < (largest - (size - place)))
        {
            chosen[place - 1u] += 1u;
            for (unsigned int after = place; after < size; after += 1u)
            {
                chosen[after] = chosen[after - 1u] + 1u;
            }
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Runs both halves.
 *
 * @param[in] argc The count of arguments.
 * @param[in] argv The games of Reversi of each player, optional [BORROWS].
 * @return         0 where every check holds, else 1.
 */
int program_main(int argc, char **argv)
{
    char line_buffer[SIM_LINE_CAPACITY];
    SimResults results;
    sim_open(&results, line_buffer);
    VerbaLinea *const line = &results.line;
    // the games are a small whole number
    const unsigned int games =
        (argc > 1) ? (unsigned int)(unsigned long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = argv[1],
                                                             .end = EMBED_NULL, .base = 10)
                   : 120u;
    sim_check(&results, (games >= 1u) && (games <= 4096u), "the games are from 1 to 4096");
    if (results.failures != 0ULL)
    {
        return sim_close(&results, "board width");
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const unsigned long long board_values = (unsigned long long)games * REVERSI_SQUARES;
    // the cells of the run, and the pool of the device that the lane of the count takes its arena from
    const unsigned long long declared = (twister_bytes(2ULL * games) * 2ULL) + (2ULL * games * 64ULL) +
                                        subtraction_bytes(64ULL, WIDTH_SEQUENCE, DETECTOR_SWEEP_LANES) +
                                        (DETECTOR_SWEEP_LANES * 6ULL * 4ULL) + ((board_values + 1ULL) * 4ULL) +
                                        (128ULL * 1024ULL * 4ULL) + s_device_pool_bytes;
    int ok = sim_job_submit(&results, "board_width", argc, argv, declared);
    WidthDetector detector;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &detector, .bytes = EMBED_SIZEOF(detector), .val = 0);
    const unsigned long long value_room =
        ((board_values > (128ULL * 1024ULL)) ? board_values : (128ULL * 1024ULL)) + 1ULL;
    ok = ok && detector_make_lag(2u, &detector.lag, detector.steps, &error) &&
         sim_status_check(&results,
                          !platform_device_room_taken(value_room * 4ULL, platform_place_g_program_owner, 1,
                                                      (void **)&detector.values),
                          "values") &&
         sim_status_check(&results,
                          !platform_device_room_taken(DETECTOR_SWEEP_LANES * 2ULL * 4ULL,
                                                      platform_place_g_program_owner, 1, (void **)&detector.index),
                          "index") &&
         sim_status_check(&results,
                          !platform_device_room_taken(DETECTOR_SWEEP_LANES * detector.lag.layout.out_limbs * 4ULL,
                                                      platform_place_g_program_owner, 1, (void **)&detector.out),
                          "out");
    detector.host_index = (unsigned int *)platform_cell_taken((embed_word)(DETECTOR_SWEEP_LANES * 2ULL * 4ULL),
                                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    detector.sums = (unsigned int *)platform_cell_taken((embed_word)(DETECTOR_SWEEP_LANES * 2ULL * 4ULL),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const values = (unsigned int *)platform_cell_taken(
        (embed_word)(value_room * 4ULL), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ok = ok && (detector.host_index != EMBED_NULL) && (detector.sums != EMBED_NULL) && (values != EMBED_NULL);
    // Reversi: each player plays `games` games at the seeds 0 to games - 1, the same player for both colors
    const unsigned int total = 2u * games;
    unsigned int *const players = (unsigned int *)platform_cell_taken(
        total * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const seeds = (unsigned int *)platform_cell_taken(
        total * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const finals = (unsigned char *)platform_cell_taken(
        (embed_word)total * REVERSI_SQUARES, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ok = ok && (players != EMBED_NULL) && (seeds != EMBED_NULL) && (finals != EMBED_NULL);
    for (unsigned int game = 0u; ok && (game < total); game += 1u)
    {
        players[game] = (game < games) ? REVERSI_RANDOM : REVERSI_CORNER;
        seeds[game] = game % games;
    }
    ok = ok && reversi_play(&results, players, seeds, total, finals);
    sim_check(&results, ok, "every game of Reversi plays to its end on the device");
    // the null of each board: its colors over its occupied squares, in the order of random.Random(seed).shuffle at the
    // seed of the game
    unsigned int *const lengths = (unsigned int *)platform_cell_taken(
        total * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const orders =
        (unsigned int *)platform_cell_taken((embed_word)total * REVERSI_SQUARES * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ok = ok && (lengths != EMBED_NULL) && (orders != EMBED_NULL);
    for (unsigned int game = 0u; ok && (game < total); game += 1u)
    {
        lengths[game] = 0u;
        for (unsigned int square = 0u; square < REVERSI_SQUARES; square += 1u)
        {
            lengths[game] += (finals[((unsigned long long)game * REVERSI_SQUARES) + square] != 0u) ? 1u : 0u;
        }
    }
    TwisterSet scatter;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &scatter, .bytes = EMBED_SIZEOF(scatter), .val = 0);
    ok = ok && twister_open(&results, &scatter, seeds, total) &&
         twister_shuffle_each(&results, &scatter, lengths, REVERSI_SQUARES, orders);
    twister_close(&scatter);
    char text[200];
    {
        VerbaLinea buffer_line = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&buffer_line, "Reversi, ");
        mmgr_line_decimal(&buffer_line, games, 1u);
        mmgr_line_put(&buffer_line, " final positions concatenated, true width ");
        mmgr_line_decimal(&buffer_line, REVERSI_SIDE, 1u);
        mmgr_line_put(&buffer_line, "\n");
        (void)mmgr_line_finish(&buffer_line);
    }
    mmgr_line_put(line, text);
    static const char *const PLAYER_NAMES[2] = {"random", "corner"};
    static const char *const READING_NAMES[3] = {"row major", "column major", "scattered null"};
    for (unsigned int player = 0u; ok && (player < 2u); player += 1u)
    {
        for (unsigned int reading = 0u; ok && (reading < 3u); reading += 1u)
        {
            unsigned long long at = 0ULL;
            for (unsigned int seed = 0u; seed < games; seed += 1u)
            {
                const unsigned int game = (player * games) + seed;
                const unsigned char *const board = finals + ((unsigned long long)game * REVERSI_SQUARES);
                unsigned int cells[REVERSI_SQUARES];
                unsigned int rank[REVERSI_SQUARES];
                unsigned int occupied = 0u;
                for (unsigned int square = 0u; square < REVERSI_SQUARES; square += 1u)
                {
                    rank[square] = occupied;
                    if (board[square] != 0u)
                    {
                        cells[occupied] = square;
                        occupied += 1u;
                    }
                }
                for (unsigned int square = 0u; square < REVERSI_SQUARES; square += 1u)
                {
                    unsigned int value = board[square];
                    if (reading == 1u)
                    {
                        value = board[((square % REVERSI_SIDE) * REVERSI_SIDE) + (square / REVERSI_SIDE)];
                    }
                    else if ((reading == 2u) && (board[square] != 0u))
                    {
                        const unsigned int *const order = orders + ((unsigned long long)game * REVERSI_SQUARES);
                        value = board[cells[order[rank[square]]]];
                    }
                    values[at] = value;
                    at += 1ULL;
                }
            }
            DetectorReading found;
            ok = width_send(&results, &detector, values, at) && width_read(&results, &detector, 1ULL, at, 24u, &found);
            char period_text[16];
            char margin_text[32];
            {
                VerbaLinea buffer_line = mmgr_line_over(period_text, EMBED_SIZEOF(period_text));
                mmgr_line_decimal(&buffer_line, found.period, 1u);
                (void)mmgr_line_finish(&buffer_line);
            }
            {
                VerbaLinea buffer_line = mmgr_line_over(margin_text, EMBED_SIZEOF(margin_text));
                mmgr_line_put(&buffer_line, "none");
                (void)mmgr_line_finish(&buffer_line);
            }
            if (found.period == 0u)
            {
                VerbaLinea buffer_line = mmgr_line_over(period_text, EMBED_SIZEOF(period_text));
                mmgr_line_put(&buffer_line, "None");
                (void)mmgr_line_finish(&buffer_line);
            }
            else
            {
                long long scaled = 0;
                const int clear = game_round(&found.margin, 64u, 4u, &scaled);
                sim_check(&results, clear, "every printed margin rounds alike at both ends of its interval");
                // the margin lies between -2 and 2: its digits fit the text
                // the size of the margin in ten-thousandths, which is not negative, re-signs exactly
                const unsigned long long size = (unsigned long long)((scaled < 0) ? -scaled : scaled);
                VerbaLinea margin_line = mmgr_line_over(margin_text, EMBED_SIZEOF(margin_text));
                mmgr_line_put(&margin_line, (scaled < 0) ? "-" : "");
                mmgr_line_decimal(&margin_line, size / 10000ULL, 1u);
                mmgr_line_ch(&margin_line, '.');
                mmgr_line_decimal(&margin_line, size % 10000ULL, 4u);
                (void)mmgr_line_finish(&margin_line);
            }
            {
                VerbaLinea buffer_line = mmgr_line_over(text, EMBED_SIZEOF(text));
                mmgr_line_put(&buffer_line, "  ");
                mmgr_line_put_columns(&buffer_line, PLAYER_NAMES[player], 7u);
                mmgr_line_put(&buffer_line, " ");
                mmgr_line_put_columns(&buffer_line, READING_NAMES[reading], 16u);
                mmgr_line_put(&buffer_line, " period ");
                mmgr_line_put_columns(&buffer_line, period_text, 5u);
                mmgr_line_put(&buffer_line, " margin ");
                mmgr_line_put(&buffer_line, margin_text);
                mmgr_line_put(&buffer_line, "\n");
                (void)mmgr_line_finish(&buffer_line);
            }
            mmgr_line_put(line, text);
        }
    }
    // the two-heap grids: every move set of 1 to 3 moves from 1 to 7, in the order of itertools.combinations
    mmgr_line_put(line, "\ntwo-heap subtraction grids, arranged at a known width\n");
    unsigned int masks[64];
    unsigned int swept = 0u;
    for (unsigned int size = 1u; size <= 3u; size += 1u)
    {
        unsigned int chosen[3];
        for (unsigned int place = 0u; place < size; place += 1u)
        {
            chosen[place] = place + 1u;
        }
        do
        {
            masks[swept] = 0u;
            for (unsigned int place = 0u; place < size; place += 1u)
            {
                masks[swept] |= 1u << (chosen[place] - 1u);
            }
            swept += 1u;
        } while (width_next(chosen, size, 7u));
    }
    SubtractionGames heaps;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &heaps, .bytes = EMBED_SIZEOF(heaps), .val = 0);
    unsigned int own[64];
    ok = ok && subtraction_open(&results, &heaps, masks, swept, 7u, 3u, WIDTH_SEQUENCE, DETECTOR_SWEEP_LANES) &&
         subtraction_periods(&results, &heaps, own);
    // the null of the grids: the order that random.Random(width).shuffle gives a grid of each width
    unsigned int width_seeds[WIDTH_COUNT];
    unsigned int width_lengths[WIDTH_COUNT];
    for (unsigned int width = 0u; width < WIDTH_COUNT; width += 1u)
    {
        width_seeds[width] = WIDTHS[width];
        width_lengths[width] = WIDTHS[width] * WIDTHS[width];
    }
    const unsigned int widest_cells = WIDTHS[WIDTH_COUNT - 1u] * WIDTHS[WIDTH_COUNT - 1u];
    unsigned int *const grid_orders =
        (unsigned int *)platform_cell_taken((embed_word)WIDTH_COUNT * widest_cells * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    TwisterSet grids;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &grids, .bytes = EMBED_SIZEOF(grids), .val = 0);
    ok = ok && (grid_orders != EMBED_NULL) && twister_open(&results, &grids, width_seeds, WIDTH_COUNT) &&
         twister_shuffle_each(&results, &grids, width_lengths, widest_cells, grid_orders);
    twister_close(&grids);
    long long tally[WIDTH_LABELS] = {0, 0, 0, 0};
    unsigned int first_seen[WIDTH_LABELS] = {0u, 0u, 0u, 0u};
    unsigned int seen_count = 0u;
    unsigned int hits = 0u;
    unsigned int *const pairs =
        (unsigned int *)platform_cell_taken((embed_word)(swept + WIDTH_SHUFFLED_GAMES) * widest_cells * 2u * 4u,
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    DetectorReading *const readings =
        (DetectorReading *)platform_cell_cleared(swept + WIDTH_SHUFFLED_GAMES, EMBED_SIZEOF(DetectorReading),
                                                 platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ok = ok && (pairs != EMBED_NULL) && (readings != EMBED_NULL);
    for (unsigned int width = 0u; ok && (width < WIDTH_COUNT); width += 1u)
    {
        const unsigned int side = WIDTHS[width];
        const unsigned int cells = side * side;
        // each grid, then the first 20 grids shuffled: a cell is the exclusive or of the values at its row and column
        unsigned long long at = 0ULL;
        for (unsigned int one = 0u; one < (swept + WIDTH_SHUFFLED_GAMES); one += 1u)
        {
            const unsigned int game = (one < swept) ? one : (one - swept);
            for (unsigned int cell = 0u; cell < cells; cell += 1u)
            {
                const unsigned int from =
                    (one < swept) ? cell : grid_orders[((unsigned long long)width * widest_cells) + cell];
                const unsigned int left = from / side;
                const unsigned int right = from % side;
                pairs[2ULL * at] = (left * swept) + game;
                pairs[(2ULL * at) + 1ULL] = (right * swept) + game;
                at += 1ULL;
            }
        }
        ok = subtraction_write(&results, &heaps, pairs, at, 1, detector.values) &&
             sim_status_check(&results, !platform_device_filled(detector.values + at, (unsigned char)(0), 4ULL),
                              "zero record set") &&
             width_read(&results, &detector, swept + WIDTH_SHUFFLED_GAMES, cells, 2u * side, readings);
        for (unsigned int game = 0u; ok && (game < swept); game += 1u)
        {
            const unsigned int period = readings[game].period;
            unsigned int label = 3u;
            if (period == side)
            {
                label = 0u;
            }
            else if ((period == (side - 1u)) || (period == (side + 1u)))
            {
                label = 1u;
            }
            else if ((own[game] != 0u) && (period != 0u) &&
                     (((period % own[game]) == 0u) || ((own[game] % period) == 0u)))
            {
                label = 2u;
            }
            if (tally[label] == 0)
            {
                first_seen[label] = seen_count;
                seen_count += 1u;
            }
            tally[label] += 1;
        }
        for (unsigned int game = 0u; ok && (game < WIDTH_SHUFFLED_GAMES); game += 1u)
        {
            hits += (readings[swept + game].period == side) ? 1u : 0u;
        }
    }
    if (ok)
    {
        // most common first, and of equal counts the first seen first, as Counter.most_common orders them
        unsigned char shown[WIDTH_LABELS] = {0u, 0u, 0u, 0u};
        const long long counted = (long long)swept * WIDTH_COUNT;
        for (unsigned int rank = 0u; rank < seen_count; rank += 1u)
        {
            unsigned int best = WIDTH_LABELS;
            for (unsigned int label = 0u; label < WIDTH_LABELS; label += 1u)
            {
                if ((shown[label] != 0u) || (tally[label] == 0))
                {
                    continue;
                }
                if ((best == WIDTH_LABELS) || (tally[label] > tally[best]) ||
                    ((tally[label] == tally[best]) && (first_seen[label] < first_seen[best])))
                {
                    best = label;
                }
            }
            shown[best] = 1u;
            {
                VerbaLinea buffer_line = mmgr_line_over(text, EMBED_SIZEOF(text));
                mmgr_line_put(&buffer_line, "  ");
                mmgr_line_put_columns(&buffer_line, WIDTH_LABEL_TEXT[best], 46u);
                mmgr_line_put(&buffer_line, " ");
                {
                    char linea_piece[24u];
                    VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                    const embed_i64 linea_value = (embed_i64)(tally[best]);
                    mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                    (void)mmgr_line_finish(&linea_piece_line);
                    mmgr_line_put_right(&buffer_line, linea_piece, 3u);
                }
                mmgr_line_put(&buffer_line, " of ");
                mmgr_line_decimal_signed(&buffer_line, counted);
                mmgr_line_put(&buffer_line, "\n");
                (void)mmgr_line_finish(&buffer_line);
            }
            mmgr_line_put(line, text);
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(text, EMBED_SIZEOF(text));
            mmgr_line_put(&buffer_line, "  the same grids shuffled return the width on ");
            mmgr_line_decimal(&buffer_line, hits, 1u);
            mmgr_line_put(&buffer_line, " of ");
            mmgr_line_decimal(&buffer_line, WIDTH_SHUFFLED_GAMES * WIDTH_COUNT, 1u);
            mmgr_line_put(&buffer_line, ", the chance rate\n");
            (void)mmgr_line_finish(&buffer_line);
        }
        mmgr_line_put(line, text);
    }
    sim_check(&results, ok, "both halves were computed and read");
    sim_flush(&results);
    subtraction_close(&heaps);
    game_release(&detector.lag);
    platform_device_given(detector.values, platform_place_g_program_owner);
    platform_device_given(detector.index, platform_place_g_program_owner);
    platform_device_given(detector.out, platform_place_g_program_owner);
    platform_cell_released(detector.host_index, platform_place_g_program_owner);
    platform_cell_released(detector.sums, platform_place_g_program_owner);
    platform_cell_released(values, platform_place_g_program_owner);
    platform_cell_released(players, platform_place_g_program_owner);
    platform_cell_released(seeds, platform_place_g_program_owner);
    platform_cell_released(finals, platform_place_g_program_owner);
    platform_cell_released(lengths, platform_place_g_program_owner);
    platform_cell_released(orders, platform_place_g_program_owner);
    platform_cell_released(grid_orders, platform_place_g_program_owner);
    platform_cell_released(pairs, platform_place_g_program_owner);
    platform_cell_released(readings, platform_place_g_program_owner);
    return sim_close(&results, "board width");
}
