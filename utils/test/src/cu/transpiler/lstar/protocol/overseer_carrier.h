// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// overseer_carrier.h: the encodings that the `frame` carrier of the checks answers at the probe place of a question.
// The check that puts a kernel of these encodings and the carrier that answers it read them here.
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

#endif
