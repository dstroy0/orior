// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// json_minimal_test.c: the check of the JavaScript form and the Minimal form of JSON. Each text gives one JSON, and a
// text that is wrong gives a refusal at its line
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/json_minimal.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_BYTES 4096ULL

// A text, the JSON it gives, and what the case shows. With no JSON the text refuses with `answer` at `line`
typedef struct
{
    const char *text;
    const char *json;
    const char *what;
    unsigned int answer;
    unsigned int line;
} MinimalCase;

static const MinimalCase s_cases[] = {
    {"{\"a\":1,\"b\":[true,null,\"c\"]}", "{\"a\":1,\"b\":[true,null,\"c\"]}", "a JSON stays as it is", 0u, 0u},
    {"{a:1,b:two words,c:-0.5e3}", "{\"a\":1,\"b\":\"two words\",\"c\":-0.5e3}", "a name and a word take quotes", 0u,
     0u},
    {"{a:1\nb:2\n}", "{\"a\":1\n,\"b\":2\n}", "a line end is as good as a comma", 0u, 0u},
    {"{a:1,\r\n}", "{\"a\":1\n}", "a comma at the end of an object goes", 0u, 0u},
    {"[1,2,]", "[1,2]", "a comma at the end of a list goes", 0u, 0u},
    {"{a:4.2.1,b:007,c:ff00,d:-}", "{\"a\":\"4.2.1\",\"b\":\"007\",\"c\":\"ff00\",\"d\":\"-\"}",
     "a word that is not a number of JSON is a string", 0u, 0u},
    {"{// one\na:./images/ // two\nb:/* x\n y */3}", "{\n\"a\":\"./images/\"\n,\"b\":\n3}",
     "a comment goes and its line ends stay", 0u, 0u},
    {"{a:{b:[]},c:{}}", "{\"a\":{\"b\":[]},\"c\":{}}", "a bracket in a bracket has its own members", 0u, 0u},
    {"{a:say \"hi\"}", "{\"a\":\"say \\\"hi\\\"\"}", "a quote inside a word takes its back slash", 0u, 0u},
    {"{\"a\\\"b\": \"c, d\"}", "{\"a\\\"b\":\"c, d\"}", "a string keeps its quotes and its commas", 0u, 0u},
    {"{a:1}\n]", EMBED_NULL, "a bracket that closes nothing refuses", REDDO2D_MARKUP, 2u},
    {"{a:[1}", EMBED_NULL, "a bracket that closes another one refuses", REDDO2D_MARKUP, 1u},
    {"{a:1\nb:\"c\n}", EMBED_NULL, "a string with no end refuses", REDDO2D_MARKUP, 2u},
    {"{a:1 /* b", EMBED_NULL, "a comment with no end refuses", REDDO2D_MARKUP, 1u},
    {"{a:1", EMBED_NULL, "an object with no end refuses", REDDO2D_MARKUP, 1u},
    {"{{}}", EMBED_NULL, "a value where a name goes refuses", REDDO2D_MARKUP, 1u},
};

// the `length` bytes at `text` put on `out`, begun here. The answer is that of the call, with its line into `line`
static unsigned int minimal_put(const char *text, embed_word length, PlatformText *out, unsigned int *line)
{
    platform_text_begun(out, CHECK_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    return EMBED_CALL(reddo2d_json_minimal.put, Reddo2dJsonMinimalCfg, .text = text, .length = length, .text_out = out,
                      .line_out = line);
}

static void cases_checked(void)
{
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_cases) / EMBED_SIZEOF(s_cases[0])); at += 1u)
    {
        const MinimalCase *const one = &s_cases[at];
        PlatformText out;
        unsigned int line = 99u;
        const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = one->text, .cap = 256u);
        const unsigned int answer = minimal_put(one->text, length, &out, &line);
        if (one->json != EMBED_NULL)
        {
            const embed_word size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = one->json, .cap = 256u);
            cli_check((answer == REDDO2D_READ) && (line == 0u) && (platform_text_size(&out) == size) &&
                          (EMBED_CALL(memor.cmp, MemoriaCfg, .src = platform_text_bytes(&out), .other = one->json,
                                      .bytes = size) == 0),
                      one->what);
        }
        else
        {
            cli_check((answer == one->answer) && (line == one->line), one->what);
        }
        platform_text_ended(&out);
    }
}

static void bounds_checked(void)
{
    PlatformText out;
    unsigned int line = 0u;
    char deep[65];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = deep, .val = '[', .bytes = EMBED_SIZEOF(deep));
    cli_check(minimal_put(deep, EMBED_SIZEOF(deep), &out, &line) == REDDO2D_RANGE, "a text of 65 levels refuses");
    platform_text_ended(&out);
    cli_check((minimal_put("{a:b\0c}", 7u, &out, &line) == REDDO2D_MARKUP) && (line == 1u), "a 0 byte refuses");
    platform_text_ended(&out);
}

int program_main(int argument_count, char **argument_values)
{
    (void)argument_count;
    (void)argument_values;
    (void)pool_made(POOL_BYTES);
    cases_checked();
    bounds_checked();
    return cli_on_check();
}
