// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PP-5-002
//
// A decay passes only where its conserved integers balance. That is a necessary condition, and an equality reads it.
//
//   Usage:  examples/particle_physics/build_particle_physics.sh decays_pass_the_conservation_laws
//
// The products of a decay must have the electric charge, the baryon number and the lepton number of the parent. Each of
// the three is an exact integer. A decay that balances can be fast or slow, or not occur at all, and nothing here says
// which. A decay that does not balance cannot occur.
//
// The numbers of the fundamental particles come from standard_particles.h. An antiparticle has the opposite of each.
// The numbers of the few hadrons are those of their quarks, from the Particle Data Group. The fifth channel is one that
// no experiment saw: a proton to a positron and a photon. It balances the charge and breaks the other two numbers. The
// proton is stable for that reason.
#include "cellularum_laboro/cellularum_laboro.h"
#include "platform/platform.h"

#include "../standard_particles.h"

#define DECAY_LAWS 3u
#define DECAY_CHANNELS 5u
#define DECAY_PRODUCTS 3u
#define DECAY_HADRONS 5u
#define DECAY_ANTIPARTICLES 4u

// the charge in thirds, the baryon number in thirds and the lepton number
typedef struct
{
    const char *name;
    int numbers[DECAY_LAWS];
} DecayHadron;

typedef struct
{
    const char *name;
    const char *particle;
} DecayAntiparticle;

typedef struct
{
    const char *label;
    const char *parent;
    const char *products[DECAY_PRODUCTS];
} DecayChannel;

static const DecayHadron s_hadrons[DECAY_HADRONS] = {
    {"p", {3, 3, 0}}, {"n", {0, 3, 0}}, {"pi+", {3, 0, 0}}, {"pi0", {0, 0, 0}}, {"pi-", {-3, 0, 0}},
};

static const DecayAntiparticle s_antiparticles[DECAY_ANTIPARTICLES] = {
    {"e_bar", "e"}, {"mu_bar", "mu"}, {"nu_e_bar", "nu_e"}, {"nu_mu_bar", "nu_mu"}};

static const DecayChannel s_channels[DECAY_CHANNELS] = {
    {"beta decay", "n", {"p", "e", "nu_e_bar"}},
    {"muon decay", "mu", {"e", "nu_mu", "nu_e_bar"}},
    {"charged pion", "pi+", {"mu_bar", "nu_mu", EMBED_NULL}},
    {"neutral pion", "pi0", {"gamma", "gamma", EMBED_NULL}},
    {"proton decay, never seen", "p", {"e_bar", "gamma", EMBED_NULL}},
};

// each channel is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

static int decay_named(const char *name, const char *wanted)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = wanted,
                      .other_cap = PLATFORM_TEXT_TO_TERMINATOR)
               ? 1
               : 0;
}

// The numbers of a particle by its name, added to `sum`. 1, or 0 where no table has the name
static int decay_added(const char *name, int sum[DECAY_LAWS])
{
    for (unsigned int at = 0u; at < DECAY_HADRONS; at += 1u)
    {
        if (decay_named(name, s_hadrons[at].name))
        {
            for (unsigned int law = 0u; law < DECAY_LAWS; law += 1u)
            {
                sum[law] += s_hadrons[at].numbers[law];
            }
            return 1;
        }
    }
    const char *symbol = name;
    int sign = 1;
    for (unsigned int at = 0u; at < DECAY_ANTIPARTICLES; at += 1u)
    {
        if (decay_named(name, s_antiparticles[at].name))
        {
            symbol = s_antiparticles[at].particle;
            sign = -1;
        }
    }
    const Particle *const particle = particle_of(symbol);
    if (particle == EMBED_NULL)
    {
        return 0;
    }
    sum[0] += sign * particle->charge_thirds;
    sum[1] += sign * particle->baryon_thirds;
    sum[2] += sign * particle->lepton_number;
    return 1;
}

// The row of a channel. 1 where it passes, 0 where it does not, and -1 where a name is in no table
static int decay_channel_put(VerbaLinea *line, const DecayChannel *channel)
{
    int before[DECAY_LAWS] = {0};
    int after[DECAY_LAWS] = {0};
    int found = decay_added(channel->parent, before);
    int passes = 1;
    for (unsigned int at = 0u; (at < DECAY_PRODUCTS) && (channel->products[at] != EMBED_NULL); at += 1u)
    {
        found = found && decay_added(channel->products[at], after);
    }
    if (!found)
    {
        return -1;
    }
    mmgr_line_put(line, "    ");
    mmgr_line_put_columns(line, channel->label, 27u);
    for (unsigned int law = 0u; law < DECAY_LAWS; law += 1u)
    {
        const int balanced = before[law] == after[law];
        mmgr_line_put_columns(line, balanced ? "yes" : "NO", 9u);
        passes = passes && balanced;
    }
    mmgr_line_put(line, passes ? "yes\n" : "no\n");
    return passes;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    unsigned int passed = 0u;
    mmgr_line_put(line, "\n  THE GATE. A decay passes only where every conserved integer balances.\n\n"
                        "    decay                      charge   baryon   lepton   passes\n");
    for (unsigned int at = 0u; at < DECAY_CHANNELS; at += 1u)
    {
        const int answer = decay_channel_put(line, &s_channels[at]);
        if (answer < 0)
        {
            mmgr_line_put(line, "  no conserved numbers for a particle of ");
            mmgr_line_put(line, s_channels[at].label);
            mmgr_line_ch(line, '\n');
            return 1;
        }
        passed += (answer != 0) ? 1u : 0u;
    }
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, passed, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, DECAY_CHANNELS, 1u);
    mmgr_line_put(line, " channels pass every conservation law.\n"
                        "  The proton to a positron and a photon balances the charge and breaks the baryon\n"
                        "  number and the lepton number. The gate closes on it. The proton is stable because\n"
                        "  that gate is closed, read here in integers with no tolerance.\n\n");
    return 0;
}
