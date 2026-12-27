// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// settings_written.c: the settings in force, written as the window reads them, each map in the order of its keys. Also
// a setting's text in force, read from them
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/program/machine/settings_internal.h"
#include "../../../../includes/text/text.h"

typedef struct
{
    const Layers *layers;
    unsigned int text;
    VerbaLinea *out;
    const void *items;
    unsigned int (*keys)(const ItemsAtCfg *args);
    unsigned int count;
    unsigned int *order;
    const LayerText *texts;
    const unsigned int *texts_u32s;
} SettingsWrittenCtx;

const char *settings_layer(const SettingsKeyCfg *args)
{
    const LayerText *const texts = args->over ? args->layers_read->over : args->layers_read->under;
    const unsigned int count = args->over ? args->layers_read->overs : args->layers_read->unders;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = args->layers_read->text + texts[at].key, .other = args->key, .cap = POOL_BYTES}))
        {
            return args->layers_read->text + texts[at].text;
        }
    }
    return EMBED_NULL;
}
