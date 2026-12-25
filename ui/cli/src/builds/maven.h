// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// maven.h: the compiler's settings that a POM gives, and Maven's own, from `settings.xml`. The call reads them as
// settings, and writes them again as the reader sets them (maven_settings.c, maven_set.c)
#ifndef MAVEN_H
#define MAVEN_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliMavenKeyCfg CliMavenKeyCfg;
typedef struct CliMavenCfg CliMavenCfg;

struct CliMavenKeyCfg
{
    const char *pom;
    const char *text;
    unsigned long long size;
    VerbaLinea *out;
    const char *key;
    const char *value;
    VerbaLinea *err_msg;
};

struct CliMavenCfg
{
    const char *root;
    const char *pom;
    const char *text;
    unsigned long long size;
    VerbaLinea *out;
};

// Maven's empty settings document, as Maven's schema of settings 1.2.0 heads one
#define CLI_MAVEN_SETTINGS_EMPTY                                                                                       \
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"                                                                     \
    "<settings xmlns=\"http://maven.apache.org/SETTINGS/1.2.0\"\n"                                                     \
    "          xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"\n"                                              \
    "          xsi:schemaLocation=\"http://maven.apache.org/SETTINGS/1.2.0 "                                           \
    "https://maven.apache.org/xsd/settings-1.2.0.xsd\">\n"                                                             \
    "</settings>\n"

#endif
