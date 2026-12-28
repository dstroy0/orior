// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// standard_particles.c: the table of the particles
#include "standard_particles.h"
#include "cellularum_laboro/cellularum_laboro.h"

const Particle standard_particles[PARTICLE_COUNT] = {
    {"u", PARTICLE_QUARK, 2, 1, 1u, 3, 1, 0},     {"d", PARTICLE_QUARK, -1, 1, 1u, 3, 1, 0},
    {"c", PARTICLE_QUARK, 2, 1, 2u, 3, 1, 0},     {"s", PARTICLE_QUARK, -1, 1, 2u, 3, 1, 0},
    {"t", PARTICLE_QUARK, 2, 1, 3u, 3, 1, 0},     {"b", PARTICLE_QUARK, -1, 1, 3u, 3, 1, 0},
    {"e", PARTICLE_LEPTON, -3, 1, 1u, 1, 0, 1},   {"nu_e", PARTICLE_LEPTON, 0, 1, 1u, 1, 0, 1},
    {"mu", PARTICLE_LEPTON, -3, 1, 2u, 1, 0, 1},  {"nu_mu", PARTICLE_LEPTON, 0, 1, 2u, 1, 0, 1},
    {"tau", PARTICLE_LEPTON, -3, 1, 3u, 1, 0, 1}, {"nu_tau", PARTICLE_LEPTON, 0, 1, 3u, 1, 0, 1},
    {"gamma", PARTICLE_GAUGE, 0, 2, 0u, 1, 0, 0}, {"g", PARTICLE_GAUGE, 0, 2, 0u, 8, 0, 0},
    {"W+", PARTICLE_GAUGE, 3, 2, 0u, 1, 0, 0},    {"W-", PARTICLE_GAUGE, -3, 2, 0u, 1, 0, 0},
    {"Z", PARTICLE_GAUGE, 0, 2, 0u, 1, 0, 0},     {"H", PARTICLE_SCALAR, 0, 0, 0u, 1, 0, 0},
};

const Particle *particle_of(const char *symbol)
{
    for (unsigned int at = 0u; at < PARTICLE_COUNT; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = symbol, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = standard_particles[at].symbol, .other_cap = PLATFORM_TEXT_TO_TERMINATOR))
        {
            return &standard_particles[at];
        }
    }
    return EMBED_NULL;
}

int particle_same(const Particle *one, const Particle *other)
{
    return (one->kind == other->kind) && (one->charge_thirds == other->charge_thirds) &&
           (one->doubled_spin == other->doubled_spin) && (one->colors == other->colors) &&
           (one->baryon_thirds == other->baryon_thirds) && (one->lepton_number == other->lepton_number);
}

void particle_charge_put(VerbaLinea *line, int charge_thirds)
{
    const int whole = (charge_thirds % 3) == 0;
    if (charge_thirds >= 0)
    {
        mmgr_line_ch(line, '+');
    }
    mmgr_line_decimal_signed(line, whole ? (charge_thirds / 3) : charge_thirds);
    if (!whole)
    {
        mmgr_line_put(line, "/3");
    }
}
