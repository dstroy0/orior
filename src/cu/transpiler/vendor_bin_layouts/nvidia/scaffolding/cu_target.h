// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef CU_TARGET_H
#define CU_TARGET_H

// The lane as CUDA C++, a language of the register lane (code_generator.h). Its ruleset is cu.krs, nvcc compiles it,
// and its header is the prelude, whose launch its opening and its resident read. Each form is in the language itself.
// The reader reads a .cu file against cu.krs form by form, and writes each form at once in another ruleset of the same
// schema

#include "../../../../engine/rmc/code_generator.h"

// the CUDA source's code generator a process retains, the one code_generator() keeps for cu.krs, its ruleset read
// at its first call to ruleset(). EMBED_NULL where the pool holds no cell
CodeGenerator *cu_target(void);

#endif
