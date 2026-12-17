// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// overseer_carrier.h: the values of the carriers of the checks. The `frame` carrier answers its encodings at the probe
// place of a question. The `fault` carrier faults the part at one question. The `keyed` pop gives one answer, and the
// `clear` cross reads one encoding. The checks and the carrier read them here.
#ifndef OVERSEER_CARRIER_H
#define OVERSEER_CARRIER_H

// The lane encoding. At the probe place, each case answers the lane of its thread
#define OVERSEER_CARRIER_LANE_LOW 0x0000000000077919ULL
#define OVERSEER_CARRIER_LANE_HIGH 0x000e240000002100ULL

// The block encoding. At the probe place, each case answers the block of its thread
#define OVERSEER_CARRIER_BLOCK_LOW 0x0000000000077919ULL
#define OVERSEER_CARRIER_BLOCK_HIGH 0x000e280000002500ULL

// The exit encoding. At the probe place, and as each other encoding there, each case answers the fill word
#define OVERSEER_CARRIER_EXIT_LOW 0x000000000000794dULL
#define OVERSEER_CARRIER_EXIT_HIGH 0x000fea0003800000ULL

// The question of the first list of the `fault` carrier that faults the part, counted from 0
#define OVERSEER_CARRIER_FAULT_AT 2u
// The mark of each case that the `fault` carrier answers before the fault, and the mark after it
#define OVERSEER_CARRIER_MARK_BEFORE 1ULL
#define OVERSEER_CARRIER_MARK_AFTER 2ULL
// The mark of each case that the `follow` carrier answers, in each round that it carries
#define OVERSEER_CARRIER_MARK_FOLLOWED 3ULL

// The answer of the `keyed` pop to each question: the block of the gate's key rule (run_channel.h, RUN_GATE_KEY_RULE)
#define OVERSEER_CARRIER_KEYED                                                                                         \
    "skipped 5 an operation key unknown or containing a control transfer or a wait at byte 0\n"

// The answer of the `reached` pop to each question: the block of the gate's rule 6 (run_channel.h,
// RUN_GATE_REGISTER_RULE)
#define OVERSEER_CARRIER_REACHED "skipped 11 a register the kernel did not allot at byte 0\n"

// The encoding that the `clear` cross reads clear at the probe of each question
#define OVERSEER_CARRIER_CLEAR_LOW 0x0000000706067424ULL
#define OVERSEER_CARRIER_CLEAR_HIGH 0x03ffde00078e00ffULL

#endif
