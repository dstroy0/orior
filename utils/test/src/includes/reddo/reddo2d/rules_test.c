// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rules_test.c: the check of the read of a reddo ruleset. The ruleset of Spine 4.2 in the tree reads whole. Its rows
// give the signs, the defaults and the members of Spine. A find in a record gives no row of a timeline, and a timeline
// gives the count of its rows.
//
// Each refusal of the read has a text of its own, and comes at its line
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/rules.h"
#include "../../../ui/cli/cli_check.h"

// the ruleset of Spine 4.2, from the folder that the checks run in
#define CHECK_SPINE "../../includes/reddo/reddo2d/rulesets/spine4_2.rrs"

// the bytes of a ruleset of the check, and of the cell of its tables
#define CHECK_TEXT_BYTES 32768u
#define CHECK_CELL_BYTES 131072u

static char s_text[CHECK_TEXT_BYTES];
static double s_cell[CHECK_CELL_BYTES / sizeof(double)];
static Reddo2dRules s_rules;

// The `length` bytes at `text` counted, laid in the cell of the check and read. The answer is that of the read, with
// the line of a refusal into `line`
static unsigned int read_of(const char *text, unsigned int length, unsigned int *line)
{
    *line = 0u;
    const unsigned int answer =
        EMBED_CALL(reddo2d_rules.counted, Reddo2dRulesCfg, .text = text, .length = length, .rules = &s_rules);
    if ((answer != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_rules.bytes, Reddo2dRulesCfg, .rules_read = &s_rules) > sizeof(s_cell)))
    {
        return (answer != REDDO2D_READ) ? answer : REDDO2D_TOO_LARGE;
    }
    EMBED_CALL(reddo2d_rules.laid, Reddo2dRulesCfg, .rules = &s_rules, .cell = s_cell);
    return EMBED_CALL(reddo2d_rules.read, Reddo2dRulesCfg, .text = text, .length = length, .rules = &s_rules,
                      .line_out = line);
}

// whether the terminated texts are the same
static int same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_RULE_BYTES);
}

// the place of the record `name` at `at` of the type `type`
static unsigned int record_of(const char *name, const char *at, const char *type)
{
    return EMBED_CALL(reddo2d_rules.record, Reddo2dRulesCfg, .rules_read = &s_rules, .name = name, .at = at,
                      .type = type);
}

// the rule of the key `key` in the record `record`, NULL for none
static const Reddo2dRule *rule_of(unsigned int record, const char *key)
{
    const unsigned int at =
        (record == REDDO2D_NONE)
            ? REDDO2D_NONE
            : EMBED_CALL(reddo2d_rules.found, Reddo2dRulesCfg, .rules_read = &s_rules, .record = record, .key = key);
    return (at == REDDO2D_NONE) ? NULL : &s_rules.rules[at];
}

static void spine_checked(void)
{
    unsigned long long size = 0ULL;
    unsigned int line = 0u;
    const int read = platform_file_read(CHECK_SPINE, s_text, sizeof(s_text), &size);
    // the read takes CHECK_TEXT_BYTES bytes at most, which an unsigned int holds
    const unsigned int answer = read ? read_of(s_text, (unsigned int)size, &line) : REDDO2D_UNREAD;
    cli_check((answer == REDDO2D_READ) && (line == 0u) && same(s_rules.name, "spine4_2") &&
                  same(s_rules.version, "4.2") && (s_rules.records_count == s_rules.records_room) &&
                  (s_rules.rules_count == s_rules.rules_room) && (s_rules.rules_count > 200u),
              "the ruleset of Spine 4.2 reads whole");
    if (answer != REDDO2D_READ)
    {
        return;
    }
    const Reddo2dRule *const y = rule_of(record_of("bone", NULL, NULL), "y");
    const Reddo2dRule *const color = rule_of(record_of("bone", NULL, NULL), "color");
    cli_check((y != NULL) && (y->statement == REDDO2D_RULE_ROW) && (y->kind == REDDO2D_RULE_NUMBER) &&
                  (y->negate == REDDO2D_RULE_NEGATED) && (y->defaulted == 1u) && (y->fallback == 0.0) &&
                  (color != NULL) && (color->kind == REDDO2D_RULE_COLOR) && (color->fallback == 2610666495.0),
              "a row gives its sign, its kind and its default");
    const Reddo2dRule *const bend = rule_of(record_of("ik", NULL, NULL), "bendPositive");
    const Reddo2dRule *const mode = rule_of(record_of("path", NULL, NULL), "positionMode");
    cli_check((bend != NULL) && (bend->kind == REDDO2D_RULE_TRUTH) && (bend->negate == REDDO2D_RULE_NEGATED) &&
                  (bend->fallback == 1.0) && (mode != NULL) && same(mode->fallback_word, "percent"),
              "a truth can turn round, and a word has a default word");
    const Reddo2dRule *const turned = rule_of(record_of("transform", NULL, NULL), "mixY");
    const Reddo2dRule *const moved = rule_of(record_of("path", NULL, NULL), "mixY");
    cli_check((turned != NULL) && same(turned->from, "mixX") && (turned->defaulted == 0u) && (moved != NULL) &&
                  (moved->from[0] == '\0') && (moved->fallback == 1.0),
              "the mix of y of a transform takes the mix of x, and that of a path is 1");
    const unsigned int mesh = record_of("attachment", NULL, "mesh");
    const Reddo2dRule *const edges = rule_of(mesh, "edges");
    const Reddo2dRule *const vertices = rule_of(mesh, "vertices");
    const Reddo2dRule *const bind = rule_of(mesh, "bind");
    const Reddo2dRule *const shape = rule_of(record_of("attachment", NULL, "region"), "shape");
    cli_check((edges != NULL) && (edges->statement == REDDO2D_RULE_LIST) && (edges->scale == 2.0) &&
                  (vertices != NULL) && (vertices->negate == REDDO2D_RULE_NEGATED_ODD) && (vertices->scale == 1.0) &&
                  (bind != NULL) && (bind->statement == REDDO2D_RULE_NOP) && (shape != NULL) &&
                  (shape->statement == REDDO2D_RULE_ERR),
              "a list gives its signs and its scale, and a key can be a nop or an err");
}

// The ruleset that comes with the program has the bytes of its file, which s_text holds. It reads into a cell of its
// own. A name that the program does not have is a refusal with no cell
static void bundled_checked(void)
{
    unsigned long long size = 0ULL;
    const int read = platform_file_read(CHECK_SPINE, s_text, sizeof(s_text), &size);
    const Reddo2dRulesetBundled *found = NULL;
    for (unsigned int at = 0u; at < bundled_rulesets_count(); at += 1u)
    {
        found = same(bundled_rulesets()[at].name, "spine4_2") ? &bundled_rulesets()[at] : found;
    }
    cli_check(read && (found != NULL) && (found->size == size) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = found->text, .other = s_text, .bytes = (size_t)size) == 0),
              "the program has the bytes of the ruleset of Spine 4.2");
    Reddo2dRules rules;
    void *cell = NULL;
    unsigned int line = 1u;
    const unsigned int answer = EMBED_CALL(reddo2d_rules.bundled, Reddo2dRulesCfg, .name = "spine4_2", .rules = &rules,
                                           .owner = g_view_owner, .cell_out = &cell, .line_out = &line);
    cli_check((answer == REDDO2D_READ) && (cell != NULL) && (line == 0u) && same(rules.version, "4.2") &&
                  (EMBED_CALL(reddo2d_rules.record, Reddo2dRulesCfg, .rules_read = &rules, .name = "bone") !=
                   REDDO2D_NONE),
              "a ruleset of the program reads into a cell of its own");
    if (cell != NULL)
    {
        g_platform_guard->buf_release(cell, g_view_owner);
    }
    const unsigned int unknown = EMBED_CALL(reddo2d_rules.bundled, Reddo2dRulesCfg, .name = "spine9_9", .rules = &rules,
                                            .owner = g_view_owner, .cell_out = &cell, .line_out = &line);
    cli_check((unknown == REDDO2D_NAME_UNKNOWN) && (cell == NULL), "a name that no ruleset has is a refusal");
}

static void timelines_checked(void)
{
    const unsigned int bones = record_of("timelines", "bones", NULL);
    unsigned int rows = 0u;
    const unsigned int shear = (bones == REDDO2D_NONE)
                                   ? REDDO2D_NONE
                                   : EMBED_CALL(reddo2d_rules.timeline, Reddo2dRulesCfg, .rules_read = &s_rules,
                                                .record = bones, .key = "shear", .count_out = &rows);
    cli_check((shear != REDDO2D_NONE) && (rows == 2u) && (s_rules.rules[shear].curves == 2u) &&
                  same(s_rules.rules[shear + 1u].member, "x") && same(s_rules.rules[shear + 2u].member, "y") &&
                  (rule_of(bones, "0") == NULL),
              "a timeline gives its curves and its rows, and a find in its record gives none of them");
    const unsigned int physics = record_of("timelines", "physics", NULL);
    rows = 9u;
    const unsigned int reset = (physics == REDDO2D_NONE)
                                   ? REDDO2D_NONE
                                   : EMBED_CALL(reddo2d_rules.timeline, Reddo2dRulesCfg, .rules_read = &s_rules,
                                                .record = physics, .key = "reset", .count_out = &rows);
    cli_check((reset != REDDO2D_NONE) && (rows == 0u) && (record_of("timelines", "nothing", NULL) == REDDO2D_NONE) &&
                  (record_of("nothing", NULL, NULL) == REDDO2D_NONE),
              "a timeline can have no rows, and a record that is not there is none");
}

// A text with a refusal: the text after the head of a ruleset, the answer, and the line
typedef struct
{
    const char *text;
    unsigned int answer;
    unsigned int line;
    const char *what;
} CheckRefusal;

static void refusals_checked(void)
{
    static const CheckRefusal s_refusals[] = {
        {"krs 1\n", REDDO2D_NO_HEAD, 1u, "a first line that is not the head"},
        {"rrs 1\nversion 1\nrecord a\n", REDDO2D_NO_HEAD, 3u, "a record before the name"},
        {"rrs 1\nruleset a\nversion 1\nrow a a number\n", REDDO2D_NO_HEAD, 4u, "a rule before a record"},
        {"rrs 1\nruleset a\nruleset b\n", REDDO2D_TWICE, 3u, "a second name"},
        {"rrs 1\nruleset a\nversion 1\nrecord a\nline a\n", REDDO2D_UNKNOWN, 5u, "a statement that is none"},
        {"rrs 1\nruleset a\nversion 1\nrecord a\nrow a a real\n", REDDO2D_UNKNOWN, 5u, "a kind that is none"},
        {"rrs 1\nruleset a\nversion 1\nrecord a\nrow a a number scale 2\n", REDDO2D_UNKNOWN, 5u,
         "a key of a list on a row"},
        {"rrs 1\nruleset a\nversion 1\nrecord a\nrow a a number negate odd\n", REDDO2D_UNKNOWN, 5u,
         "the odd places of a row"},
        {"rrs 1\nruleset a\nversion 1\nrecord a\nrow a a\n", REDDO2D_WORD_COUNT, 5u, "a row with no kind"},
        {"rrs 1\nruleset a\nversion 1\nrecord a\nrow a a number default x\n", REDDO2D_NUMBER, 5u,
         "a default that is no number"},
        {"rrs 1\nruleset a\nversion 1\nrecord a\nrow a a color default ffffff\n", REDDO2D_NUMBER, 5u,
         "a color of 6 digits"},
        {"rrs 1\nruleset a\nversion 1\nrecord a\nrow a a number\n# b\nrow b a number\n", REDDO2D_TWICE, 7u,
         "a second rule of a key"},
        {"rrs 1\nruleset a\nversion 1\nrecord a\nrow b b number from a\n", REDDO2D_NAME_UNKNOWN, 5u,
         "a value from no row"},
        {"rrs 1\nruleset a\nversion 1\nrecord a_name_that_runs_past_the_bytes_of_a_word\n", REDDO2D_TEXT_LONG, 4u,
         "a word past its bound"}};
    for (unsigned int at = 0u; at < (sizeof(s_refusals) / sizeof(s_refusals[0])); at += 1u)
    {
        const CheckRefusal *const refusal = &s_refusals[at];
        unsigned int line = 0u;
        // a text of the check is a few hundred bytes at most
        const unsigned int length =
            (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = refusal->text, .cap = 4096u);
        const unsigned int answer = read_of(refusal->text, length, &line);
        cli_check((answer == refusal->answer) && (line == refusal->line), refusal->what);
    }
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    spine_checked();
    timelines_checked();
    refusals_checked();
    bundled_checked();
    return cli_on_check();
}
