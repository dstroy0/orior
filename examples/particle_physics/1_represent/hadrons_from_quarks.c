// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PP-1-004
//
// The hadrons of the light quarks, and the whole charge that each of them has.
//
//   Usage:  examples/particle_physics/build_particle_physics.sh hadrons_from_quarks
//
// A baryon is three quarks, and a meson is a quark and an antiquark. Those are the combinations with no color. The
// charge of each is an exact sum in thirds. This says nothing of why quarks bind or what a hadron weighs.
//
// Every one of these charges is a multiple of three thirds, and that of a single quark is not. A free particle has a
// whole charge. The proton has +1, the neutron 0 and the omega -1. A proton thus balances an electron, and a hydrogen
// atom is neutral.
//
// Source: the Particle Data Group, for the quarks in each hadron with a name.
#include "platform/platform.h"

#include "../standard_particles.h"

#define HADRON_QUARKS 3u
#define HADRON_BARYONS 10u
#define HADRON_MESONS 9u
#define HADRON_CONTENT 16u

// the light quarks in the order of the combinations, and their places in the order of the letters
static const char *const s_light[HADRON_QUARKS] = {"u", "d", "s"};
static const unsigned int s_by_letter[HADRON_QUARKS] = {1u, 2u, 0u};

// the baryons in the order of the combinations: uuu, uud, uus, udd, uds, uss, ddd, dds, dss, sss
static const char *const s_baryons[HADRON_BARYONS] = {"Delta++", "proton", "Sigma+", "neutron", "Lambda",
                                                      "Xi0",     "Delta-", "Sigma-", "Xi-",     "Omega-"};

// The mesons by quark and then by antiquark. The neutral ones of one quark and its own antiquark mix, and they have no
// name here
static const char *const s_mesons[HADRON_MESONS] = {"", "pi+", "K+", "pi-", "", "K0", "K-", "K0bar", ""};

// each combination is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

static void hadron_row_put(VerbaLinea *line, const char *content, int charge, const char *name)
{
    char cell[HADRON_CONTENT];
    VerbaLinea words = mmgr_line_over(cell, HADRON_CONTENT);
    particle_charge_put(&words, charge);
    (void)mmgr_line_finish(&words);
    mmgr_line_put(line, "    ");
    mmgr_line_put_columns(line, content, 9u);
    mmgr_line_put_columns(line, cell, 13u);
    mmgr_line_put(line, name);
    mmgr_line_ch(line, '\n');
}

// the letters of three quarks in their own order, with a space between two
static void hadron_content(const unsigned int picked[HADRON_QUARKS], char content[HADRON_CONTENT])
{
    VerbaLinea words = mmgr_line_over(content, HADRON_CONTENT);
    int first = 1;
    for (unsigned int letter = 0u; letter < HADRON_QUARKS; letter += 1u)
    {
        for (unsigned int at = 0u; at < HADRON_QUARKS; at += 1u)
        {
            if (picked[at] == s_by_letter[letter])
            {
                mmgr_line_put(&words, first ? "" : " ");
                mmgr_line_put(&words, s_light[picked[at]]);
                first = 0;
            }
        }
    }
    (void)mmgr_line_finish(&words);
}

// each of the baryons, and the count of those with a whole charge
static unsigned int hadron_baryons_put(VerbaLinea *line, const Particle *const quarks[HADRON_QUARKS])
{
    unsigned int whole = 0u;
    unsigned int made = 0u;
    mmgr_line_put(line, "\n  BARYONS. Three quarks, color-neutral, charge the sum in thirds.\n\n"
                        "    content  charge       known as\n");
    for (unsigned int first = 0u; first < HADRON_QUARKS; first += 1u)
    {
        for (unsigned int second = first; second < HADRON_QUARKS; second += 1u)
        {
            for (unsigned int third = second; third < HADRON_QUARKS; third += 1u)
            {
                const unsigned int picked[HADRON_QUARKS] = {first, second, third};
                const int charge =
                    quarks[first]->charge_thirds + quarks[second]->charge_thirds + quarks[third]->charge_thirds;
                char content[HADRON_CONTENT];
                hadron_content(picked, content);
                hadron_row_put(line, content, charge, s_baryons[made]);
                whole += ((charge % 3) == 0) ? 1u : 0u;
                made += 1u;
            }
        }
    }
    return whole;
}

// each of the mesons, and the count of those with a whole charge
static unsigned int hadron_mesons_put(VerbaLinea *line, const Particle *const quarks[HADRON_QUARKS])
{
    unsigned int whole = 0u;
    mmgr_line_put(line, "\n  MESONS. A quark and an antiquark, charge the difference in thirds.\n\n"
                        "    content  charge       known as\n");
    for (unsigned int at = 0u; at < HADRON_MESONS; at += 1u)
    {
        const Particle *const quark = quarks[at / HADRON_QUARKS];
        const Particle *const against = quarks[at % HADRON_QUARKS];
        // an antiquark has the opposite charge of its quark
        const int charge = quark->charge_thirds - against->charge_thirds;
        char content[HADRON_CONTENT];
        VerbaLinea words = mmgr_line_over(content, HADRON_CONTENT);
        mmgr_line_put(&words, quark->symbol);
        mmgr_line_ch(&words, ' ');
        mmgr_line_put(&words, against->symbol);
        mmgr_line_put(&words, "bar");
        (void)mmgr_line_finish(&words);
        hadron_row_put(line, content, charge, s_mesons[at]);
        whole += ((charge % 3) == 0) ? 1u : 0u;
    }
    return whole;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    const Particle *quarks[HADRON_QUARKS];
    for (unsigned int at = 0u; at < HADRON_QUARKS; at += 1u)
    {
        quarks[at] = particle_of(s_light[at]);
        if (quarks[at] == EMBED_NULL)
        {
            mmgr_line_put(line, "\n  the ledger did not carry the light quarks.\n\n");
            return 2;
        }
    }
    const unsigned int whole = hadron_baryons_put(line, quarks) + hadron_mesons_put(line, quarks);
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, whole, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, HADRON_BARYONS + HADRON_MESONS, 1u);
    mmgr_line_put(line, " combinations carry an integer charge, a multiple of three thirds.\n"
                        "  A single quark carries a fraction and is never free; a color-neutral combination\n"
                        "  carries an integer and is. Confinement in charge alone, by exact arithmetic.\n"
                        "  The proton is uud at +1 and the electron is -1. A hydrogen atom is neutral, which\n"
                        "  is where the first stage of this subject started.\n\n");
    return (whole == (HADRON_BARYONS + HADRON_MESONS)) ? 0 : 1;
}
