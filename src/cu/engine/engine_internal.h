// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// What the engine_*.cu pieces share: its includes, types and the functions one piece calls in another. The crystal's
// bridges, which are C, are in includes/compute/entry/entry_crystal.h
#ifndef ENGINE_INTERNAL_H
#define ENGINE_INTERNAL_H

#include "../../../includes/compute/entry/entry_crystal.h"
#include "engine.h"

#include "../../../includes/compute/instrument/entropy_history/entropy_history.h"
#include "analysis/cycle/cycle.h"
#include "analysis/key_schedule/key_schedule.h"
#include "analysis/keymath/keymath.h"
#include "analysis/residual/residual.h"
#include "analysis/tower/tower.h"
#include "analysis/unit_sweep/unit_sweep.h"
#include "codegen_device.h"
#include "nbody/grow/grow.h"
#include "nbody/max_tree/max_tree.h"

extern "C" long engine_key_encode(const EngineStep *steps, unsigned int count, CycleKey **key, EngineError *error);

struct EngineResidualResident
{
    CycleKey *key;
    unsigned int smooth_orders[ENGINE_AXES];
    unsigned int background_orders[ENGINE_AXES];
    unsigned int comb[ENGINE_AXES];
    unsigned int smooth_spaced[ENGINE_AXES][ENGINE_SPACINGS];
    unsigned int background_spaced[ENGINE_AXES][ENGINE_SPACINGS];
    unsigned short *volume;
    unsigned int *residual;
    unsigned int *check;
    embed_word volume_voxels;
    embed_word residual_words;
    embed_word check_words;
};

struct EngineResidualPlanesResident
{
    unsigned int *planes;
    unsigned int *residual;
    embed_word plane_words;
    embed_word residual_words;
};

extern "C" long engine_iapx_load(const char *set, const char *sample, unsigned long long extent[4],
                                 unsigned short **volume, EngineSignum *root, EngineSideBytes *side,
                                 EngineError *error);

#endif
