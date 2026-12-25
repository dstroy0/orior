// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_pages.c: the window's pages through the platform's reserve, commit, decommit and release (platform_internal.h)
#include "../../../includes/window/pages.h"

#include "../../../includes/platform/platform_internal.h"

static const BlockPages s_pages = {platform_pages_reserved, platform_pages_committed, platform_pages_decommitted,
                                   platform_pages_released};

const BlockPages *window_block_pages(void)
{
    return &s_pages;
}
