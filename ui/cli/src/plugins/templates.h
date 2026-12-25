// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// templates.h: templates, the reader's own starts for a project, each a folder under `templates/` in orior's own
// folder. A project begun from one is a copy of it in a new folder. The call writes the project's name for `{{name}}`
// in every file's name and in every file's text. A tree saved as a template is a copy of the files that the tree's
// patterns show, past git's own folder (templates.c)
#ifndef TEMPLATES_H
#define TEMPLATES_H
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliTemplatesTemplateNameCfg CliTemplatesTemplateNameCfg;
typedef struct CliTemplatesNameCfg CliTemplatesNameCfg;
typedef struct CliTemplatesCfg CliTemplatesCfg;
typedef struct CliTemplatesOutCfg CliTemplatesOutCfg;

// the folder that contains the reader's templates, into `folder`, sized for PATH_MAX_LEN. 1, or 0 where impero has
// no folder of its own
int cli_templates_folder(const CliTemplatesCfg *args);
// a project named `name` written in `parent` from the template `name_of_template`, with its folder into `made`. 1, or 0
// with why
int cli_templates_create(const CliTemplatesTemplateNameCfg *args);
// the tree at `root` saved as the template `name`, with the template's folder into `made`. 1, or 0 with why
int cli_templates_save(const CliTemplatesNameCfg *args);

struct CliTemplatesTemplateNameCfg
{
    const char *template_name;
    const char *parent;
    const char *name;
    char *made;
    VerbaLinea *err_msg;
};

struct CliTemplatesNameCfg
{
    const char *name;
    char *made;
    VerbaLinea *err_msg;
    const char *root;
};

struct CliTemplatesCfg
{
    char *folder;
};

struct CliTemplatesOutCfg
{
    VerbaLinea *out;
};

typedef struct
{
    int (*folder)(const CliTemplatesCfg *args);
} CliTemplatesNs;
EMBED_TABLE_LAYOUT(CliTemplatesNs, folder);
EMBED_TABLE_STORAGE CliTemplatesNs cli_templates_table EMBED_UNUSED = {
    .folder = cli_templates_folder,
};

typedef struct
{
    int (*create)(const CliTemplatesTemplateNameCfg *args);
} CliTemplatesTemplateNameNs;
EMBED_TABLE_LAYOUT(CliTemplatesTemplateNameNs, create);
EMBED_TABLE_STORAGE CliTemplatesTemplateNameNs cli_templates_template_name EMBED_UNUSED = {
    .create = cli_templates_create,
};

typedef struct
{
    int (*save)(const CliTemplatesNameCfg *args);
} CliTemplatesNameNs;
EMBED_TABLE_LAYOUT(CliTemplatesNameNs, save);
EMBED_TABLE_STORAGE CliTemplatesNameNs cli_templates_name EMBED_UNUSED = {
    .save = cli_templates_save,
};

#endif
