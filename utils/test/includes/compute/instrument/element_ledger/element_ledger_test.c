// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// element_ledger_test.c: the symbols both ways, the exclusion of Pauli in each atom, and the signatures of the columns
// of the periodic table
#include "compute/instrument/element_ledger/element_ledger.h"
#include "platform/platform.h"

static struct
{
    unsigned int checks;
    unsigned int failed;
} s_test;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

static void test_check(int holds, const char *label)
{
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, holds ? "  ok   " : "  FAIL ");
    mmgr_line_put(line, label);
    mmgr_line_ch(line, '\n');
    s_test.checks += 1u;
    s_test.failed += holds ? 0u : 1u;
}

static void test_symbols(void)
{
    unsigned int back = 0u;
    for (unsigned int number = 1u; number <= ELEMENT_COUNT; number += 1u)
    {
        back += (element_number(element_symbol(number)) == number) ? 1u : 0u;
    }
    test_check(back == ELEMENT_COUNT, "each symbol gives its own number back");
    test_check((element_number("C") == 6u) && (element_number("Cs") == 55u) && (element_number("Og") == 118u),
               "a symbol and a longer one with the same start");
    test_check((element_number("") == 0u) && (element_number("Xx") == 0u) && (element_number("c") == 0u) &&
                   (element_number("Hex") == 0u),
               "no element has these symbols");
    test_check((element_symbol(0u) == EMBED_NULL) && (element_symbol(119u) == EMBED_NULL), "no element past the table");
}

static int test_same(const ElementElectron *one, const ElementElectron *other)
{
    return (one->principal == other->principal) && (one->azimuthal == other->azimuthal) &&
           (one->magnetic == other->magnetic) && (one->doubled_spin == other->doubled_spin);
}

static void test_electrons(void)
{
    ElementElectron electrons[ELEMENT_COUNT];
    unsigned int counted = 0u;
    unsigned int shared = 0u;
    unsigned int agree = 0u;
    for (unsigned int number = 1u; number <= ELEMENT_COUNT; number += 1u)
    {
        const unsigned int count = element_electrons(number, electrons);
        const ElementElectron *const last = &electrons[number - 1u];
        const ElementSignature signature = element_signature(number);
        unsigned int population = 0u;
        counted += (count == number) ? 1u : 0u;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            for (unsigned int other = 0u; other < at; other += 1u)
            {
                shared += test_same(&electrons[at], &electrons[other]) ? 1u : 0u;
            }
            population += ((electrons[at].principal == last->principal) && (electrons[at].azimuthal == last->azimuthal))
                              ? 1u
                              : 0u;
        }
        // Explicit cast: an azimuthal number is at or above 0
        agree +=
            ((signature.azimuthal == (unsigned int)last->azimuthal) && (signature.population == population)) ? 1u : 0u;
    }
    test_check(counted == ELEMENT_COUNT, "a neutral atom has Z electrons");
    test_check(shared == 0u, "no two electrons of an atom share a state");
    test_check(agree == ELEMENT_COUNT, "the signature equals the count over the electrons");
    test_check((element_electrons(0u, electrons) == 0u) && (element_electrons(119u, electrons) == 0u),
               "no electrons past the table");
    const ElementSignature lithium = element_signature(3u);
    const ElementSignature sodium = element_signature(11u);
    const ElementSignature argon = element_signature(18u);
    test_check((lithium.azimuthal == sodium.azimuthal) && (lithium.population == sodium.population),
               "lithium and sodium have one signature");
    test_check((element_kind_letter(argon.azimuthal) == 'p') && (argon.population == 6u), "argon ends on a full p");
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    test_symbols();
    test_electrons();
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, "  element ledger: ");
    mmgr_line_decimal(line, s_test.checks, 1u);
    mmgr_line_put(line, " checks, ");
    mmgr_line_decimal(line, s_test.failed, 1u);
    mmgr_line_put(line, " failed\n");
    return (s_test.failed == 0u) ? 0 : 1;
}
