// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// reddo_icon.h: the icon of reddo, a prism that splits a beam into three. The windows of the game compositor and of r2d
// show it, and reddo.ico holds it for both programs on Windows. path_icon.h draws it
#ifndef REDDO_ICON_H
#define REDDO_ICON_H
#include "../../includes/window/path_icon.h"

// the ground of the icon, and the prism on it
#define REDDO_ICON_GROUND FORMATS_RGB(41u, 48u, 120u)
#define REDDO_ICON_MARK FORMATS_RGB(221u, 228u, 255u)

// The prism on a square of 1024 units: its outer edge with the four beams, then its three hollows. The rule evenodd
// leaves the hollows clear
static const char s_reddo_path[] =
    "M511.9 255L633.7 460.6L857.7 376.6L857.6 434.9L647.4 483.9L656.8 499.6L857.7 483.4L857.6 540.9L672.8 526.3"
    "L686.9 549.8L857.6 589.5L857.7 647.2L709.5 589L816.1 768.8L207.9 768.8L335.5 553L166.4 622.3L166.4 586"
    "L363.7 505.2z"
    "M512 318.6L403.7 501L598.9 465.3z"
    "M610.1 483.6L418 519L653.9 557.7z"
    "M384.3 534L264.4 736.6L759.5 736.6L667 580.4z";
// the icon shows a square round the prism
static const PathIcon s_reddo_icon EMBED_UNUSED = {
    .path = s_reddo_path,
    .length = sizeof(s_reddo_path) - 1u,
    .left = 128.0f,
    .span = 768.0f,
    .ground = REDDO_ICON_GROUND,
    .mark = REDDO_ICON_MARK,
};

#endif
