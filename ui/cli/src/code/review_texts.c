// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// review_texts.c: the files' texts put in the review's capacity, each read whole into a line first
#include "../../../../includes/base/pool/pool.h"
#include "review_internal.h"

unsigned int cli_review_text_append(const CliReviewTextLengthCtx *args)
{
    if ((args->length + 1ULL) > (args->review->text_capacity - args->review->used))
    {
        return 0u;
    }
    const unsigned int at = args->review->used;
    memor.cpy(&(MemoriaCfg){.dst = args->review->text + at, .src = args->text, .bytes = args->length});
    args->review->text[at + args->length] = '\0';
    // the texts are below CLI_REVIEW_TEXT bytes, which an unsigned int stores
    args->review->used += (unsigned int)args->length + 1u;
    return at;
}

int cli_review_text_add(const CliReviewLineCtx *args)
{
    unsigned int *at = args->at;
    unsigned long long *size = args->size;
    // a text stored moves the texts' end
    const unsigned int was = args->review->used;
    if (args->written && mmgr_line_ok(&args->line->line))
    {
        *at = EMBED_CALL(cli_review_text_length_internal.text_append, CliReviewTextLengthCtx, .review = args->review,
                         .text = args->line->cell, .length = platform_text_size(args->line));
    }
    const int added = args->review->used != was;
    *size = added ? platform_text_size(args->line) : 0ULL;
    platform_text_ended(args->line);
    return added;
}
