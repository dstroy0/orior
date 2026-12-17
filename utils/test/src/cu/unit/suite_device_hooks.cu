// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// suite_device_hooks.cu: the hooks of embedded_types and MMgr in the device pass, and a device table of no owners. The
// device link of each suite takes them. The device pass has no weak default, and the device link names each hook of
// MMgr's device modules. The host pass defines no hook. The weak defaults of locus_carcerum.c give the host copy of
// the owner table
#include "includes/mmgr/test/support/device_hooks.cu"

__device__ CellOwner mmgr_owner_table_device[1] = {{"", 1u, EMBED_ATOMIC_INIT(0u), EMBED_ATOMIC_INIT(0u)}};
__device__ const size_t mmgr_owner_table_count_device = 0u;
