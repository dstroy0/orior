// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// messages.h: the program's messages. Each notice, error, label and hint that a person reads has an ID. Its text is in
// a catalog of ui/cli/messages, one file for each locale. The file en.json holds every ID. A file such as de.json
// holds the IDs that it translates, and an ID that it does not hold reads in English.
//
// The build puts each catalog in the program. A file <tag>.json in the folder messages beside the program can also
// hold texts. They take the place of those of the same locale, and a file of a new tag adds a locale.
//
// A text names its values in braces, as {file} or {count}. Thus a translation can put them in its own order. The
// program reads the catalog of its locale once, and keeps it for as long as it runs (messages.c)
#ifndef CLI_MESSAGES_H
#define CLI_MESSAGES_H

#include "../mmgr/src/verba_scribo/verba_linea.h"
#include "embed_dispatch_layout.h"

typedef struct CliMessageCfg CliMessageCfg;

// the bytes of a locale's tag at max, such as en or pt-BR, with its end
#define CLI_MESSAGES_TAG 16u

// the size in `sizes` of a value that the message takes to its end
#define CLI_MESSAGE_WHOLE (~0ULL)

// A catalog that comes with the program: its locale's tag, and its text, `size` bytes. The table holds the catalogs in
// the order of their tags (plugins_bundled.c, which the build writes)
typedef struct
{
    const char *tag;
    const unsigned char *text;
    unsigned long long size;
} CliMessagesBundled;
extern const CliMessagesBundled g_cli_messages[];
extern const unsigned int g_cli_messages_count;

// The text of the message `id` in the locale of the program. The catalog lasts as long as the program runs, and so does
// the text. Where no catalog holds the ID, the answer is the ID itself. Thus a text that no catalog has shows its ID
const char *cli_message(const char *id);
// The text of the message `id` put on `out`. Each name in braces that `names` holds, `count` of them, takes the value
// of the same place in `values`. Where `sizes` is not NULL, a value takes the bytes of its size in `sizes`, and a size
// of CLI_MESSAGE_WHOLE takes the value to its end. Each name that `number_names` holds, `number_count` of them, takes
// the number of the same place in `numbers` in decimal. A brace that names nothing in either stays as it is
void cli_message_put(const CliMessageCfg *args);
// The locale `tag` made the program's, such as de or pt-BR. NULL or "system" takes the locale of the system. A tag that
// no catalog has takes its language alone, as pt for pt-BR, and English where no catalog has that either. The answer
// is 1, or 0 with why put on `err_msg` where the catalog does not read
int cli_messages_locale(const CliMessageCfg *args);
// the tag of the catalog that the program reads its messages from, en until a call gives a locale
const char *cli_messages_tag(void);

struct CliMessageCfg
{
    const char *id;
    VerbaLinea *out;
    const char *const *names;
    const char *const *values;
    const unsigned long long *sizes;
    unsigned int count;
    const char *const *number_names;
    const unsigned long long *numbers;
    unsigned int number_count;
    const char *tag;
    VerbaLinea *err_msg;
};

#endif
