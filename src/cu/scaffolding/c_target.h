// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef C_TARGET_H
#define C_TARGET_H

// The lane as C source, a language of the register lane (code_generator.h). Its ruleset is c.krs, NVRTC compiles it,
// and its header is the prelude. It arranges the file and its signs in the shared memory of the thread block. A
// program whose PTX needs too large a local frame runs from a small one as C (rule (i), cycle_compile_*.cu)

#include "../transpiler/rmc/code_generator.h"

// the C source's code generator a process retains, the one code_generator() keeps for c.krs, its ruleset read at its
// first call to ruleset(). EMBED_NULL where the pool holds no cell
CodeGenerator *c_target(void);

#endif
