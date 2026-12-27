// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef PTX_TARGET_H
#define PTX_TARGET_H

// The lane as PTX, a language of the register lane (code_generator.h). Its ruleset is ptx.krs, nvJitLink assembles it,
// and the code queries its header from NVRTC

#include "../../../../engine/rmc/code_generator.h"

// the PTX code generator a process owns, the one code_generator() keeps for ptx.krs, its ruleset read at its first
// call to ruleset(). EMBED_NULL where the pool holds no cell
CodeGenerator *ptx_target(void);

#endif
