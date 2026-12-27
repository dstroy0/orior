// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// maven_model_text.c: what a Maven model contains, in one cell taken at its max size. That is its properties' lists,
// its managed dependencies' lists and its texts. Also the cell given back
#include "maven_internal.h"

void cli_maven_model_alloc(const CliMavenTextSizeModelCtx *args)
{
    const unsigned long long lists_bytes =
        ((4ULL * CLI_MAVEN_PROPERTIES) + (2ULL * CLI_MAVEN_MANAGED)) * EMBED_SIZEOF(unsigned int);
    unsigned int *const lists =
        g_platform_guard->temporary_buf_alloc(lists_bytes + CLI_MAVEN_MODEL_TEXT, g_maven_model_owner);
    if (lists == EMBED_NULL)
    {
        return;
    }
    args->model->name_at = lists;
    args->model->name_size = lists + CLI_MAVEN_PROPERTIES;
    args->model->value_at = lists + (2u * CLI_MAVEN_PROPERTIES);
    args->model->value_size = lists + (3u * CLI_MAVEN_PROPERTIES);
    args->model->property_capacity = CLI_MAVEN_PROPERTIES;
    args->model->managed_at = lists + (4u * CLI_MAVEN_PROPERTIES);
    args->model->managed_size = args->model->managed_at + CLI_MAVEN_MANAGED;
    args->model->managed_capacity = CLI_MAVEN_MANAGED;
    args->model->text = (char *)(void *)(args->model->managed_size + CLI_MAVEN_MANAGED);
    args->model->text_capacity = CLI_MAVEN_MODEL_TEXT;
}

unsigned int cli_maven_model_text_store(const CliMavenSizeModelCtx *args)
{
    const char *bytes = args->bytes;
    if (args->size > args->model->text_capacity - args->model->used)
    {
        return CLI_MAVEN_MODEL_TEXT;
    }
    const unsigned int at = args->model->used;
    memor.cpy(&(MemoriaCfg){.dst = args->model->text + at, .src = bytes, .bytes = (embed_word)args->size});
    args->model->used += (unsigned int)args->size;
    return at;
}
