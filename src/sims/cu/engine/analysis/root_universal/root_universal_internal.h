// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// What the root_universal_*.cu pieces share: its includes, types and the functions one piece calls in another
#ifndef ROOT_UNIVERSAL_INTERNAL_H
#define ROOT_UNIVERSAL_INTERNAL_H

// The root universal: the tower with reversible lookup edges between its floors, run on camera-law volumes. There are
// three measurements:
//
// - the root stays exact. Random edge programs rebuild every lane through the full crystal path of lift, code, wipe,
//   decode and lower.
// - edges fold in order. Two edges on one floor give the same crystal as the single table that composes them, and a
//   floor between them blocks the fold.
// - the price: what an edge that does not fit costs the magnitude coder, by table width and floor.

#include "sim_camera.h"

#include "../../../../../../includes/codecs/kcr/compression.h"
#include "../../../../../cu/engine/analysis/tower/tower.h"

#define ROOT_KEY 0x524F4F54ULL

#define ROOT_FOUNDER_PURPOSE 0x464F554EULL

#define ROOT_PROGRAM_PURPOSE 0x50524F47ULL

#define ROOT_FOLD_PURPOSE 0x464F4C44ULL

#define ROOT_COST_PURPOSE 0x434F5354ULL

#define ROOT_FOUNDERS 6u

#define ROOT_EXTENTS 2u

#define ROOT_EXACT_VOLUMES 24u

#define ROOT_FOLD_VOLUMES 8u

#define ROOT_COST_VOLUMES 8u

#define ROOT_EDGES_MAX 8u

#define ROOT_EDGES_DRAWN_MAX 6u

#define ROOT_BITS_DRAWN_MAX 12u

#define ROOT_COST_WIDTHS 4u

#define ROOT_PLACES 4u

#define ROOT_FOLD_BITS 8u

#define ROOT_FOLD_FLOOR 1u

#define ROOT_TABLE_CAPACITY (1u << TOWER_EDGE_INDEX_BITS_MAX)

typedef struct
{
    SimScene scene;
    SimBody body[ROOT_FOUNDERS];
    unsigned long long extent[4];
    unsigned long long lanes;
    unsigned int floors;
    unsigned short *host;
    unsigned short *device;
    unsigned short *rebuilt;
} RootVolume;

typedef struct
{
    unsigned int *table[ROOT_EDGES_MAX];
    TowerEdge edge[ROOT_EDGES_MAX];
    unsigned int count;
} RootProgram;

unsigned long long root_region(const unsigned long long extent[4], unsigned int floor);

void root_permutation(unsigned int *table, unsigned int bits, unsigned long long key);

void root_program_draw(RootProgram *program, unsigned int floors, unsigned long long key, int range_widest);

void root_program_place(RootProgram *program, unsigned int bits, unsigned int first, unsigned int last,
                        unsigned long long key);

// the scene, the lanes and the floors of a volume of `extent`, which take no cell
void root_volume_shaped(RootVolume *volume, const unsigned long long extent[4]);

// the host lanes and the device lanes of a volume that root_volume_shaped shaped
int root_volume_open(SimResults *results, RootVolume *volume);

void root_volume_close(RootVolume *volume);

int root_volume_render(SimResults *results, RootVolume *volume, const SimCamera *camera);

int root_lift_crystal(SimResults *results, const RootVolume *volume, const TowerEdge *edges, unsigned int edge_count,
                      int *crystal);

int root_crystal_trip(SimResults *results, RootVolume *volume, const TowerEdge *edges, unsigned int edge_count,
                      int *crystal, unsigned long long *bits, int *exact);

#endif
