// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "ptx_target.h"

// the lane as PTX: ptx.krs, which nvJitLink assembles, its header queried from NVRTC
CodeGenerator *ptx_target(void)
{
    return code_generator("ptx.krs");
}
