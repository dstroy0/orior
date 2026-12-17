// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cubin_safe_check_constant.c: the offset of a constant, assembled against the forms of the machine file. Nothing here
// touches a device.
#include "../../../../../../includes/platform/platform.h"
#include "../sass_assemble.h"
#include "cubin_safe_check.h"

// `text` assembled against the forms of `machine`: where `wanted`, assembled with `words` in the offset field of the
// constant, the 14 bits of the vendor from bit 40; else refused
static void check_constant(const SassMachine *machine, const char *text, int wanted, unsigned long long words,
                           CubinSafeCheckCounts *counts)
{
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    const int assembled = sass_assemble(machine, text, 0ULL, 0ULL, SASS_CONTROL_SAFE, &low, &high);
    const unsigned long long written = (low >> 40u) & 0x3fffULL;
    const int right = wanted ? (assembled && (written == words)) : !assembled;
    counts->checks += 1u;
    counts->failed += right ? 0u : 1u;
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "  ");
    mmgr_line_put(output_line, right ? "passed" : "FAILED");
    mmgr_line_put(output_line, " ");
    mmgr_line_put(output_line, text);
    mmgr_line_put(output_line, ": ");
    mmgr_line_put(output_line, assembled ? "assembled" : "refused");
    mmgr_line_put(output_line, ", offset field 0x");
    mmgr_line_hex(output_line, written, 1u);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// The assembler writes the offset of a constant whole, base plus place, in its field. It does so whatever bits of it
// the run of the form saw change. The run of the parameter form is the bits that the place of the parameter moved, 42
// to 44. The assembler refuses an offset that the field cannot hold, part of a word or past the bank, and does not cut
// it
void cubin_safe_check_constants(const SassMachine *machine, CubinSafeCheckCounts *counts)
{
    check_constant(machine, "MOV R1, c[0x0][0x160+0x10]", 1, 0x5cULL, counts);
    check_constant(machine, "MOV R1, c[0x0][0x160+0x18]", 1, 0x5eULL, counts);
    check_constant(machine, "MOV R1, c[0x0][0x28]", 1, 0xaULL, counts);
    check_constant(machine, "MOV R1, c[0x0][0x200]", 1, 0x80ULL, counts);
    check_constant(machine, "MOV R1, c[0x0][0x162]", 0, 0ULL, counts);
    check_constant(machine, "MOV R1, c[0x0][0x10000]", 0, 0ULL, counts);
}
