// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// maven_set.c: a setting set. The call writes a compiler setting to the property that sets it, where the POM's
// properties contain it or the plugin's configuration does not. It writes it to the configuration where only the
// configuration contains it. A POM with no properties gets them after its coordinates, a step deeper than its root.
//
// The call writes the compiler plugin's version over its own. It writes Maven's own settings to the user's
// `settings.xml`, and makes one where there is none. An element added under another goes on a line of its own, at the
// depth of the other's first child.
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/text/edits.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"
#include "maven.h"
#include "maven_internal.h"

// the bytes that the call takes for the written user's settings, beyond what they contained
#define CLI_MAVEN_SET_MORE 4096ULL

typedef struct
{
    const char *text;
    unsigned long long at;
    VerbaLinea *out;
    const CliXml *xml;
    unsigned int holder;
    const char *name;
    const char *value;
    const CliBuildLines *lines;
    const char *pom;
    const TextEdit *edit;
    unsigned int setting;
    VerbaLinea *err_msg;
} MavenSetCtx;
