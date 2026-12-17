// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcs.h: the construction set's type and what it contains
#ifndef KCS_H
#define KCS_H

#define KREP_TYPE_CONSTRUCTION_SET "KCS\0"

// A construction set holds what reconstructs information. Its first word names its kind, and each kind's reader
// refuses the other's
typedef enum
{
    KREP_CONSTRUCTION_FORMS = 1,
    KREP_CONSTRUCTION_PARENT = 2
} KrepConstructionKind;

// the construction set of a target for the compiler: the cost of each form as the target measured it, then the names
// of the forms. Each name has a zero byte at its end, and zeros fill the last word. The field words holds the costs
// and then the name words, and crc is the CRC-64 of all of them
#define KREP_FORMS_MAX 65536ULL

// The construction set of a crystal's parent: what writes the parent's file again around the crystal's samples. It
// lies beside the crystal, at the crystal's path with ".kcs" for ".kcr". Its head words follow the kind: the parent's
// members, the bytes of their side bytes, and the bytes of their names. The members' tables and names follow, then
// the side bytes as each format's reader kept them. The crystal's seal holds the roots of both parts
#define KREP_CONSTRUCTION_SUFFIX ".kcs"

#define KREP_CONSTRUCTION_HEAD_WORDS 4u

typedef enum
{
    KREP_CONSTRUCTION_KIND = 0,
    KREP_CONSTRUCTION_LEAVES = 1,
    KREP_CONSTRUCTION_SIDE_BYTES = 2,
    KREP_CONSTRUCTION_NAMES_BYTES = 3
} KrepConstructionHead;

#endif
