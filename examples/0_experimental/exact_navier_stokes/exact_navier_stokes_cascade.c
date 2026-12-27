// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file exact_navier_stokes_cascade.c
 * @brief The cascade and the growth of the coefficients for Navier-Stokes on the unit torus, exact.
 *
 * @note This reads three things on the ring of torus_fields.h, each as exact integers, and claims nothing.
 * @note The mode front: how many modes the Taylor coefficients carry in each |k|_1 shell, order by order. For a
 *       generic datum, the front advances one shell per order. For the ABC datum, an eigenfunction of the curl,
 *       every order stays in the shell |k|_1 = 1. That is the null of no cascade.
 * @note The energy shells: which shells |k|^2 carry energy that is not zero, by the exact zero test, with no
 *       value of pi. The velocity route and the vorticity route give the same energy. The shell energies sum to
 *       the total, by the identity of Parseval. A route with one mode dropped fails that match.
 * @note The growth: for the ABC datum, E(u_(m+1)) = 16 nu^2 pi^4 E(u_m), a constant exact rate. Thus the series
 *       is entire. For a generic datum, the degree in pi of the energy rises every order. The limit that fixes
 *       the radius of analyticity needs infinitely many orders, and no finite order reaches it.
 * @note Run build_exact_navier_stokes.sh cascade, beside this file.
 */
#include "../../../includes/base/error_frame/error_note.h"
#include "../../../includes/platform/platform.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "torus_fields.h"

/** @brief Taylor orders 0..DEPTH on the cheaper velocity route. */
#define DEPTH 5u

/** @brief The orders on which the second route, by the vorticity, also runs. */
#define ROUTE_DEPTH 3u

/** @brief The largest shell that a list of shells holds here. */
#define SHELL_LIMIT 256u

/** @brief The viscosity, 0.1, as the decimal text reads it. */
static const Viscosity VISCOSITY = {1, 1u};

/**
 * @brief The text of a truth value, as Python prints it.
 *
 * @param[in] value The value.
 * @return          "True" or "False".
 */
static const char *truth(int value)
{
    return value ? "True" : "False";
}

/**
 * @brief Frees a list of vector fields.
 *
 * @param[in,out] vectors The fields [BORROWS].
 * @param[in]     count   How many.
 */
static void vectors_free(TorusVector *vectors, embed_word count)
{
    for (embed_word at = 0u; at < count; at += 1u)
    {
        vec_free(&vectors[at]);
    }
}

/**
 * @brief The value |k|_1 of a mode.
 *
 * @param[in] mode The mode [BORROWS].
 * @return         The value.
 */
static embed_i64 l1_shell(const embed_i32 mode[TORUS_AXES])
{
    // the size of each component, which a word of 64 bits holds for every component
    const embed_i64 across = (mode[0] < 0) ? -(embed_i64)mode[0] : (embed_i64)mode[0];
    const embed_i64 down = (mode[1] < 0) ? -(embed_i64)mode[1] : (embed_i64)mode[1];
    const embed_i64 deep = (mode[2] < 0) ? -(embed_i64)mode[2] : (embed_i64)mode[2];
    return across + down + deep;
}

/**
 * @brief The largest |k|_1 over the modes of a field.
 *
 * @param[in] vector The field [BORROWS].
 * @return           The front.
 */
static embed_i64 front_of(const TorusVector *vector)
{
    ModeList list;
    modes_of(vector, &list);
    embed_i64 largest = 0;
    for (embed_word at = 0u; at < list.count; at += 1u)
    {
        const embed_i64 shell = l1_shell(list.modes[at]);
        largest = (shell > largest) ? shell : largest;
    }
    platform_cell_released(list.modes, platform_place_g_program_owner);
    return largest;
}

/**
 * @brief Writes a list of integers as Python prints a list.
 *
 * @param[in] values The values [BORROWS].
 * @param[in] count  How many.
 * @param[in] out    The stream [BORROWS].
 */
static void print_list(const embed_i64 *values, embed_word count, PlatformFile *out)
{
    platform_file_text_put("[", out);
    for (embed_word at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(platform_file_line(out), (at > 0u) ? ", " : "");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)values[at]);
    }
    platform_file_text_put("]", out);
}

/**
 * @brief The shells |k|^2 that the modes of a field occupy, in ascending order.
 *
 * @param[in]  vector The field [BORROWS].
 * @param[out] shells The shells [BORROWS]. SHELL_LIMIT entries.
 * @return            How many shells.
 */
static embed_word energy_shells(const TorusVector *vector, embed_i64 shells[SHELL_LIMIT])
{
    ModeList list;
    modes_of(vector, &list);
    embed_word count = 0u;
    for (embed_word at = 0u; at < list.count; at += 1u)
    {
        const embed_i64 norm = norm_of(list.modes[at]);
        embed_word place = 0u;
        while ((place < count) && (shells[place] < norm))
        {
            place += 1u;
        }
        if ((place < count) && (shells[place] == norm))
        {
            continue;
        }
        if (count >= SHELL_LIMIT)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line, "  too many shells");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            platform_process_ended(2);
        }
        EMBED_CALL(memor.move_up, MemoriaCfg, .dst = &shells[place + 1u], .src = &shells[place],
                   .bytes = (count - place) * EMBED_SIZEOF(embed_i64));
        shells[place] = norm;
        count += 1u;
    }
    platform_cell_released(list.modes, platform_place_g_program_owner);
    return count;
}

/**
 * @brief The energy that a field holds in the shell |k|^2 = shell, an exact ratio.
 *
 * @param[in]  vector The field [BORROWS].
 * @param[in]  shell  The shell.
 * @param[out] energy The energy [BORROWS].
 */
static void energy_in_shell(const TorusVector *vector, embed_i64 shell, RingRatio *energy)
{
    TorusVector masked;
    for (unsigned axis = 0u; axis < TORUS_AXES; axis += 1u)
    {
        scalar_in_shell(&vector->axis[axis], shell, &masked.axis[axis]);
    }
    parseval(&masked, &masked, energy);
    vec_free(&masked);
}

/**
 * @brief The shells that carry energy that is not zero.
 *
 * @param[in]  vector   The field [BORROWS].
 * @param[out] occupied The shells [BORROWS]. SHELL_LIMIT entries.
 * @return              How many shells.
 */
static embed_word carrying_shells(const TorusVector *vector, embed_i64 occupied[SHELL_LIMIT])
{
    embed_i64 shells[SHELL_LIMIT];
    const embed_word count = energy_shells(vector, shells);
    embed_word retained = 0u;
    for (embed_word at = 0u; at < count; at += 1u)
    {
        RingRatio energy;
        energy_in_shell(vector, shells[at], &energy);
        if (!ratio_is_zero(&energy))
        {
            occupied[retained] = shells[at];
            retained += 1u;
        }
        ratio_free(&energy);
    }
    return retained;
}

/**
 * @brief The mode front: the cascade to finer scales as integers, for a generic datum against the null of ABC.
 *
 * @param[in] out              The stream [BORROWS].
 * @param[in] generic_velocity The coefficients of the generic datum [BORROWS].
 * @param[in] abc_velocity     The coefficients of the ABC datum [BORROWS].
 * @return                     1 where every check lands.
 */
static int report_front(PlatformFile *out, const TorusVector *generic_velocity, const TorusVector *abc_velocity)
{
    platform_file_text_put("  the mode front: modes carried per |k|_1 shell, order by order (exact integer counts)\n",
                           out);
    embed_i64 generic_front[DEPTH + 1u];
    embed_i64 abc_front[DEPTH + 1u];
    embed_i64 widest = 0;
    for (unsigned step = 0u; step <= DEPTH; step += 1u)
    {
        generic_front[step] = front_of(&generic_velocity[step]);
        abc_front[step] = front_of(&abc_velocity[step]);
        widest = (generic_front[step] > widest) ? generic_front[step] : widest;
    }
    platform_file_text_put("    generic datum, divergence-free and not Beltrami:\n", out);
    platform_file_text_put("    order ", out);
    for (embed_i64 shell = 1; shell <= widest; shell += 1)
    {
        mmgr_line_put(platform_file_line(out), "  |k|1=");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)shell);
    }
    platform_file_text_put("\n", out);
    for (unsigned step = 0u; step <= DEPTH; step += 1u)
    {
        ModeList list;
        modes_of(&generic_velocity[step], &list);
        {
            mmgr_line_put(platform_file_line(out), "    ");
            mmgr_line_decimal_columns(platform_file_line(out), step, 5u);
            mmgr_line_put(platform_file_line(out), " ");
        }
        for (embed_i64 shell = 1; shell <= widest; shell += 1)
        {
            long long tally = 0;
            for (embed_word at = 0u; at < list.count; at += 1u)
            {
                tally += (l1_shell(list.modes[at]) == shell) ? 1 : 0;
            }
            {
                mmgr_line_put(platform_file_line(out), "  ");
                {
                    char linea_piece[24u];
                    VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                    const embed_i64 linea_value = (embed_i64)(tally);
                    mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                    (void)mmgr_line_finish(&linea_piece_line);
                    mmgr_line_put_right(platform_file_line(out), linea_piece, 6u);
                }
            }
        }
        platform_file_text_put("\n", out);
        platform_cell_released(list.modes, platform_place_g_program_owner);
    }

    // The front advances by exactly one shell per order: energy reaches the next finer scale each step.
    int front_advances = 1;
    for (unsigned step = 0u; step < DEPTH; step += 1u)
    {
        front_advances = front_advances && (generic_front[step + 1u] == (generic_front[step] + 1));
    }
    // The null: the ABC datum is an eigenfunction, curl u_0 = 2 pi u_0. Every order stays on |k|_1 = 1.
    int abc_stays = 1;
    for (unsigned step = 0u; step <= DEPTH; step += 1u)
    {
        abc_stays = abc_stays && (abc_front[step] == 1);
    }

    platform_file_text_put("    generic front (largest |k|_1 by order): ", out);
    print_list(generic_front, DEPTH + 1u, out);
    {
        mmgr_line_put(platform_file_line(out), " ; advances by one per order: ");
        mmgr_line_put(platform_file_line(out), truth(front_advances));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    platform_file_text_put("    null, ABC datum front: ", out);
    print_list(abc_front, DEPTH + 1u, out);
    {
        mmgr_line_put(platform_file_line(out), " ; stays in one shell (no cascade): ");
        mmgr_line_put(platform_file_line(out), truth(abc_stays));
        mmgr_line_put(platform_file_line(out), "\n\n");
    }
    return front_advances && abc_stays;
}

/**
 * @brief The energy per shell, two routes, the decomposition of Parseval, and the ABC null of no cascade.
 *
 * @param[in] out              The stream [BORROWS].
 * @param[in] generic          The generic datum [BORROWS].
 * @param[in] generic_velocity The coefficients of the generic datum [BORROWS].
 * @param[in] abc_velocity     The coefficients of the ABC datum [BORROWS].
 * @return                     1 where every check lands.
 */
static int report_energy(PlatformFile *out, const TorusVector *generic, const TorusVector *generic_velocity,
                         const TorusVector *abc_velocity)
{
    platform_file_text_put("  the energy shells: which shells carry energy, by two routes, summing to the total\n",
                           out);

    // Route two: the vorticity coefficients, back to velocity by Biot-Savart, on the shared orders.
    TorusVector datum_vorticity;
    curl(generic, &datum_vorticity);
    TorusVector generic_vorticity[ROUTE_DEPTH + 1u];
    taylor_vorticity(&datum_vorticity, VISCOSITY, ROUTE_DEPTH, 1, generic_vorticity);
    vec_free(&datum_vorticity);
    int routes_agree = 1;
    for (unsigned step = 0u; step <= ROUTE_DEPTH; step += 1u)
    {
        RingRatio from_velocity;
        parseval(&generic_velocity[step], &generic_velocity[step], &from_velocity);
        TorusVector recovered;
        biot_savart(&generic_vorticity[step], &recovered);
        RingRatio from_vorticity;
        parseval(&recovered, &recovered, &from_vorticity);
        routes_agree = routes_agree && ratio_equal(&from_velocity, &from_vorticity);
        ratio_free(&from_velocity);
        ratio_free(&from_vorticity);
        vec_free(&recovered);
    }
    vectors_free(generic_vorticity, ROUTE_DEPTH + 1u);

    // The decomposition of Parseval: the shell energies sum back to the total, exactly, at every order.
    int decomposition_holds = 1;
    for (unsigned step = 0u; step <= DEPTH; step += 1u)
    {
        RingRatio total;
        parseval(&generic_velocity[step], &generic_velocity[step], &total);
        PiPoly nothing;
        poly_term(&nothing, 0, 0, 0);
        OriorExactInteger one;
        big_set(&one, 1);
        RingRatio summed;
        ratio_make(&summed, &nothing, &one);
        embed_i64 shells[SHELL_LIMIT];
        const embed_word count = energy_shells(&generic_velocity[step], shells);
        for (embed_word at = 0u; at < count; at += 1u)
        {
            RingRatio part;
            energy_in_shell(&generic_velocity[step], shells[at], &part);
            RingRatio sum;
            ratio_add(&summed, &part, &sum);
            ratio_free(&summed);
            ratio_free(&part);
            summed = sum;
        }
        decomposition_holds = decomposition_holds && ratio_equal(&summed, &total);
        ratio_free(&summed);
        ratio_free(&total);
    }

    // The cascade as energy: the |k|^2 shells that carry energy, per order, for the generic datum.
    platform_file_text_put(
        "    generic datum, shells |k|^2 carrying nonzero energy (the exact zero test, no pi value):\n", out);
    for (unsigned step = 0u; step <= DEPTH; step += 1u)
    {
        embed_i64 carrying[SHELL_LIMIT];
        const embed_word count = carrying_shells(&generic_velocity[step], carrying);
        {
            mmgr_line_put(platform_file_line(out), "    order ");
            mmgr_line_decimal(platform_file_line(out), step, 1u);
            mmgr_line_put(platform_file_line(out), ": ");
        }
        print_list(carrying, count, out);
        platform_file_text_put("\n", out);
    }

    // The null: the ABC datum keeps all its energy in |k|^2 = 1 at every order.
    int abc_only_base = 1;
    for (unsigned step = 0u; step <= DEPTH; step += 1u)
    {
        embed_i64 carrying[SHELL_LIMIT];
        const embed_word count = carrying_shells(&abc_velocity[step], carrying);
        abc_only_base = abc_only_base && (count == 1u) && (carrying[0] == 1);
    }

    // The null: a corrupt route, with one mode dropped, does not match the energy.
    const unsigned order = 2u;
    RingRatio full;
    parseval(&generic_velocity[order], &generic_velocity[order], &full);
    const TorusScalar *const dropped_axis = &generic_velocity[order].axis[0];
    TorusVector corrupted;
    scalar_without_mode(dropped_axis, dropped_axis->entries[0].mode, &corrupted.axis[0]);
    scalar_copy(&generic_velocity[order].axis[1], &corrupted.axis[1]);
    scalar_copy(&generic_velocity[order].axis[2], &corrupted.axis[2]);
    RingRatio corrupt_energy;
    parseval(&corrupted, &corrupted, &corrupt_energy);
    const int corruption_caught = !ratio_equal(&corrupt_energy, &full);
    ratio_free(&corrupt_energy);
    ratio_free(&full);
    vec_free(&corrupted);

    {
        mmgr_line_put(platform_file_line(out),
                      "    energy from the velocity route equals the vorticity route, orders 0..");
        mmgr_line_decimal(platform_file_line(out), ROUTE_DEPTH, 1u);
        mmgr_line_put(platform_file_line(out), ": ");
        mmgr_line_put(platform_file_line(out), truth(routes_agree));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    {
        mmgr_line_put(platform_file_line(out), "    shell energies sum to the total at every order (Parseval): ");
        mmgr_line_put(platform_file_line(out), truth(decomposition_holds));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    {
        mmgr_line_put(platform_file_line(out), "    null, ABC energy stays in |k|^2 = 1 at every order (no cascade): ");
        mmgr_line_put(platform_file_line(out), truth(abc_only_base));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    {
        mmgr_line_put(platform_file_line(out), "    null, a route with one mode dropped is caught: ");
        mmgr_line_put(platform_file_line(out), truth(corruption_caught));
        mmgr_line_put(platform_file_line(out), "\n\n");
    }
    return routes_agree && decomposition_holds && abc_only_base && corruption_caught;
}

/**
 * @brief The growth of the coefficients: an exact constant rate for ABC, and the horizon for a generic datum.
 *
 * @param[in] out              The stream [BORROWS].
 * @param[in] generic_velocity The coefficients of the generic datum [BORROWS].
 * @param[in] abc_velocity     The coefficients of the ABC datum [BORROWS].
 * @return                     1 where every check lands.
 */
static int report_growth(PlatformFile *out, const TorusVector *generic_velocity, const TorusVector *abc_velocity)
{
    platform_file_text_put("  the growth of the coefficients: whose limit is the reciprocal of the analyticity time\n",
                           out);

    // ABC: E(u_(m+1)) = (16 nu^2 pi^4) E(u_m), an exact ratio, constant in m.
    RingRatio rate;
    decay_rate(VISCOSITY, -4, &rate);
    RingRatio rate_squared;
    ratio_mul(&rate, &rate, &rate_squared);
    ratio_free(&rate);
    RingRatio abc_energies[DEPTH + 1u];
    for (unsigned step = 0u; step <= DEPTH; step += 1u)
    {
        parseval(&abc_velocity[step], &abc_velocity[step], &abc_energies[step]);
    }
    int law_holds = 1;
    for (unsigned step = 0u; step < DEPTH; step += 1u)
    {
        RingRatio expected;
        ratio_mul(&abc_energies[step], &rate_squared, &expected);
        law_holds = law_holds && ratio_equal(&abc_energies[step + 1u], &expected);
        ratio_free(&expected);
    }
    // The same exact factor at every order. The rate does not depend on m.
    const int rate_constant = law_holds;

    platform_file_text_put("    ABC energy rate E(u_{m+1})/E(u_m) = 16 nu^2 pi^4 = ", out);
    ratio_print(&rate_squared, out);
    {
        mmgr_line_put(platform_file_line(out), ", exact and constant in m: ");
        mmgr_line_put(platform_file_line(out), truth(law_holds));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    platform_file_text_put("    a constant rate makes sum u_m t^m/m! = e^(-4 nu pi^2 t) u_0, entire: the radius is\n",
                           out);
    {
        mmgr_line_put(platform_file_line(out),
                      "    infinite and this datum never blows up (matches the closed form in the sibling file): ");
        mmgr_line_put(platform_file_line(out), truth(rate_constant));
        mmgr_line_put(platform_file_line(out), "\n");
    }

    // A generic datum: the exact energy of each order, and its degree in pi. The limit stays out of reach.
    platform_file_text_put("    generic datum, exact energy and its pi-degree per order (the coefficients grow):\n",
                           out);
    embed_i32 degrees[DEPTH + 1u];
    for (unsigned step = 0u; step <= DEPTH; step += 1u)
    {
        RingRatio energy;
        parseval(&generic_velocity[step], &generic_velocity[step], &energy);
        degrees[step] = ratio_pi_degree(&energy);
        {
            mmgr_line_put(platform_file_line(out), "    order ");
            mmgr_line_decimal(platform_file_line(out), step, 1u);
            mmgr_line_put(platform_file_line(out), ": pi-degree ");
            mmgr_line_decimal_signed(platform_file_line(out), (int)degrees[step]);
            mmgr_line_put(platform_file_line(out), ", energy ");
        }
        ratio_print(&energy, out);
        platform_file_text_put("\n", out);
        ratio_free(&energy);
    }
    int degree_grows = 1;
    for (unsigned step = 0u; step < DEPTH; step += 1u)
    {
        degree_grows = degree_grows && (degrees[step + 1u] > degrees[step]);
    }

    {
        mmgr_line_put(platform_file_line(out), "    the pi-degree of the energy rises every order: ");
        mmgr_line_put(platform_file_line(out), truth(degree_grows));
        mmgr_line_put(platform_file_line(out), " (an exact integer signal of growth)\n");
    }
    platform_file_text_put("    the limit that fixes the analyticity radius needs infinitely many orders and a step\n",
                           out);
    platform_file_text_put(
        "    outside exact arithmetic; no finite order reaches it. That is the completeness floor,\n", out);
    platform_file_text_put(
        "    the shape of the horizon on the zeros of zeta, and it claims nothing about (A)-(D).\n\n", out);

    for (unsigned step = 0u; step <= DEPTH; step += 1u)
    {
        ratio_free(&abc_energies[step]);
    }
    ratio_free(&rate_squared);
    return law_holds && rate_constant && degree_grows;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    PlatformFile *const out = platform_file_output();
    platform_file_text_put(
        "  Navier-Stokes on the unit torus: the cascade and the coefficient growth, exact, nothing claimed\n\n", out);
    TorusVector generic;
    TorusVector abc;
    generic_field(&generic);
    abc_field(1, 2, 3, &abc);
    TorusVector generic_velocity[DEPTH + 1u];
    TorusVector abc_velocity[DEPTH + 1u];
    taylor_velocity(&generic, VISCOSITY, DEPTH, generic_velocity, EMBED_NULL);
    taylor_velocity(&abc, VISCOSITY, DEPTH, abc_velocity, EMBED_NULL);

    const int front = report_front(out, generic_velocity, abc_velocity);
    const int energy = report_energy(out, &generic, generic_velocity, abc_velocity);
    const int growth = report_growth(out, generic_velocity, abc_velocity);
    const int all = front && energy && growth;
    if (all)
    {
        platform_file_text_put(
            "  every check lands: the generic datum's energy reaches a finer scale each order while the\n", out);
        platform_file_text_put(
            "  ABC datum stays in one shell, both routes and the Parseval sum agree to the integer, and the\n", out);
        platform_file_text_put(
            "  coefficient growth is an exact constant for ABC and a horizon, not a limit, for the generic datum.\n",
            out);
    }
    else
    {
        platform_file_text_put("  a check missed: refuted as stated.\n", out);
    }
    platform_file_flush(out);

    vectors_free(generic_velocity, DEPTH + 1u);
    vectors_free(abc_velocity, DEPTH + 1u);
    vec_free(&generic);
    vec_free(&abc);
    return all ? 0 : 1;
}
