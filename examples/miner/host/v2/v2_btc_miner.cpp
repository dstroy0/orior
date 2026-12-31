// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// v2_btc_miner.cpp: the stratum client, v2, with a choice of scan arm and `version-rolling` (BIP310, BIP320)
// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../miner_internal.h"
// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// The anchored arm where the anchor is sound, and the raw arm otherwise. Both find the same winners, and the choice
// affects orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// only the speed
// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
static int scan_chosen(CudaMinerContext *context, const CudaScanParameters *parameters, embed_u32 nonce_base,
                       // orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
                       // SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
                       embed_u32 nonce_count, embed_u32 *found_nonces, embed_u32 *found_count)
// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
{
    // orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
    // SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
    return cuda_miner_choose(parameters)(context, parameters, nonce_base, nonce_count, found_nonces, found_count);
    // orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
    // SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
}
// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational

// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
int program_main(int argument_count, char **arguments)
// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
{
    // orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
    // SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
    static const MinerProgram PROGRAM = {.scan = scan_chosen, .version_rolling = true};
    // orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
    // SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
    return miner_client_run(&PROGRAM, argument_count, arguments);
    // orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
    // SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
}
