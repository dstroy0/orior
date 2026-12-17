// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sift.h: where a needle of bytes is in a text (sift.c). The call passes every offset that the needle is at to the
// caller in order, and the alignments may overlap. Each start comes from the library's byte find for the needle's first
// byte, and its bounded compare proves it. Thus a zero byte in the text or the needle is a byte like any other. A
// search without case reads in ASCII case: each character of the text and of the needle goes to its lower case.
#ifndef SIFT_H
#define SIFT_H
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "embed_dispatch_layout.h"

typedef struct CliSiftLengthCfg CliSiftLengthCfg;

// every offset at which `needle`, `needle_length` bytes, is in the `length` bytes of `text`. The call passes each to
// `found` with `context` in order, without case where `fold` is on. It returns their count, 0 for an empty needle or
// one longer than the text
unsigned long long cli_sift_find_all(const CliSiftLengthCfg *args);
struct CliSiftLengthCfg
{
    unsigned long long length;
    int fold;
    const unsigned char *needle;
    unsigned long long needle_length;
    const unsigned char *text;
    void (*found)(const CliEachAtCfg *args);
    void *context;
};

typedef struct
{
    unsigned long long (*find_all)(const CliSiftLengthCfg *args);
} CliSiftLengthNs;
EMBED_TABLE_LAYOUT(CliSiftLengthNs, find_all);
EMBED_TABLE_STORAGE CliSiftLengthNs cli_sift_length EMBED_UNUSED = {
    .find_all = cli_sift_find_all,
};

#endif
