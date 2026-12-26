// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// seeds_listed.h: the seeds of a listing, arranged for the rounds that ask them. The read asks no question
// (seeds_listed.c)
#ifndef CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_SEEDS_LISTED_H
#define CU_TRANSPILER_LSTAR_PROTOCOL_KHW_LEARN_SEEDS_LISTED_H
#include "khw_learn_internal.h"
#include "lines_written.h"

// the max seeds a discover pass queries, the listing's and their variants together
#define KHW_SEEDS_MAX 4096u

// one seed of the listed frame round: the encoding and the qualifier masks that the listing gave with it. The address
// run that the listing names also comes with it
typedef struct
{
    unsigned long long low;
    unsigned long long high;
    unsigned long long qualifier_low;
    unsigned long long qualifier_high;
    unsigned int address_first;
    unsigned int address_bits;
} KhwListedSeed;

// The seeds of one round. No encoding is in the table twice, and none is in the working set
typedef struct
{
    unsigned long long low[KHW_SEEDS_MAX];
    unsigned long long high[KHW_SEEDS_MAX];
    unsigned int count;
} KhwSeedTable;

// The seeds of a listing:
//
//   - `plain` holds each seed with the registers of the position, and its copies with the zero register.
//   - `wide` holds each seed with the registers of the pair at the places of the tuple (khw_wide_seeded). A run
//     of the form of the kernel can reach only a part of its field. Thus a wide seed needs the register fields of the
//     layout.
//   - `wide_frame` holds each seed with the key of the kept load or store, as khw_wide_frame_seeded arranges it. A seed
//     with the mark T, from the instruction set of the vendor, goes in as it is.
//   - `listed` holds each memory seed whose qualifier masks hold a bit. It goes in as the kept frame load or store with
//     those bits from the listing (khw_frame_qualified_seeded).
//
// `addresses_put` is the count of forms of the working set that gained an address from the listing
typedef struct
{
    KhwSeedTable plain;
    KhwSeedTable wide;
    KhwSeedTable wide_frame;
    KhwListedSeed listed[KHW_SEEDS_MAX];
    unsigned int listed_count;
    unsigned int addresses_put;
} KhwSeeds;

typedef struct KhwSeedsCfg KhwSeedsCfg;

// The seeds of the blob `name` of the run, into `seeds`. Each seed is a line `<low> <high>` in hex, as the reader of a
// listing of a vendor writes it (orior_sass_listing_seeds). The seed of the instruction set of the vendor carries the
// mark T after its two words. The result is 1. It is 0 with the reason printed where the run holds no such blob, or
// where no classified form holds the registers of the probe place.
//
// A seed goes with the own registers of the position, because the instruction of a listing names the registers of the
// compiler. The case words of the position lie in the registers of the kernel. The call writes into the seed the words
// that the own classified form of the kernel holds at its register fields, at the same fields. It sets each other
// register field in turn to the zero register that the part answered.
//
// Each frame load or store of the working set takes the address run that the listing names, where it holds none
int khw_seeds_listed(const KhwSeedsCfg *args, KhwSeeds *seeds);

// What the call reads: the encoding of the probe place, the layout table of the instruction word at `fields`, and the
// working set, the `names` forms at `named`
struct KhwSeedsCfg
{
    const char *name;
    const char *fields;
    unsigned long long probe_low;
    unsigned long long probe_high;
    KhwAnswered *named;
    unsigned int names;
};

#endif
