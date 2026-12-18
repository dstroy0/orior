// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef RUN_CFG_H
#define RUN_CFG_H

#include "../../../../includes/platform/platform.h"
#include "track.h"

// the outputs a .cfg names: edges, coherence, export, object, vis, pool, nodes and submission
#define RUN_OUTPUTS 8u

typedef struct
{
    char *source;
    char *set;
    char *axes;
    unsigned int channel;
    char **samples;
    unsigned int count;
    unsigned int first;
    char *species;
    unsigned long long voxel_pm[3];
    unsigned long long membrane_pm;
    char *outputs[RUN_OUTPUTS];
    char *view;
    bool floor_entropy;
} RunInputs;

// the most bytes of the cfg that write_cfg writes. A cfg past it is a refusal
#define CFG_TEXT_BYTES (16ULL << 20u)

char *cfg_copy(const char *piece);

bool name_output(TreeRules *rules, RunInputs *inputs, unsigned int output, const char *path);

bool probe_output(const RunInputs *inputs, unsigned int output);

bool open_output(TreeRules *rules, const RunInputs *inputs, unsigned int output);

bool apply_cfg(const char *path, TreeRules *rules, RunInputs *inputs);

bool first_samples(RunInputs *inputs, bool from_source);

// The effective cfg written at the end of `out`. The caller begins that text on the movable tier and ends it. true,
// or false where the text passes CFG_TEXT_BYTES
bool write_cfg(const TreeRules *rules, const RunInputs *inputs, PlatformText *out);

#endif
