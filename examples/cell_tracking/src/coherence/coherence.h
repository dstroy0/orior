// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef COHERENCE_H
#define COHERENCE_H

#include "../../../../includes/platform/platform.h"
#include "track.h"

void links_of_node(const NodeIndex *index, unsigned int node, const unsigned int **first, unsigned int *count);

int export_capacity(const EngineBuffers *buffers, const CoherenceInputs *inputs, const char *directory);

int export_object(const EngineBuffers *buffers, const CoherenceInputs *inputs, const unsigned int *runs,
                  const unsigned int *first_run, const unsigned int *leaf_runs, const TreeRules *rules);

int read_coherence(EngineBuffers *buffers, const CoherenceInputs *inputs, PlatformFile *out);

#endif
