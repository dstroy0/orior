// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// transpiler_machine_ir_types_calls.h: the part of machine_ir_types.h that the platform and the shared headers under
// includes/ use. The engine includes it too
#ifndef ENGINE_MACHINE_IR_TYPES_CALLS_H
#define ENGINE_MACHINE_IR_TYPES_CALLS_H
#include "../../../platform/platform.h"
#include "../transpiler_schema_forms/transpiler_schema_forms_calls.h"

#ifdef __cplusplus
extern "C"
{
#endif

#if defined(__CUDACC__)
#define CODEGEN_CORE __host__ __device__ static inline
#else
#define CODEGEN_CORE static inline
#endif

#ifdef __cplusplus
}
#endif

#endif
