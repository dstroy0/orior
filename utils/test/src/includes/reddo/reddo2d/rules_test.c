// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rules_test.c: the check of the read of a reddo ruleset. The ruleset of Spine 4.2 in the tree reads whole. Its rows
// give the signs, the defaults and the members of Spine. A find in a record gives no row of a timeline, and a timeline
// gives the count of its rows.
//
// The program has a ruleset for each version of Spine that the import takes. Each reads whole, and each of its
// timelines is one of reddo2d.
//
// Each refusal of the read has a text of its own, and comes at its line
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/rules.h"
#include "../../../../../../includes/reddo/reddo2d/skeleton.h"
#include "../../../ui/cli/cli_check.h"

// the ruleset of Spine 4.2, from the folder that the checks run in
#define CHECK_SPINE "../../includes/reddo/reddo2d/rulesets/spine4_2.rrs"

// the bytes of a ruleset of the check, and of the cell of its tables
#define CHECK_TEXT_BYTES 32768u
#define CHECK_CELL_BYTES 262144u

static char s_text[CHECK_TEXT_BYTES];
static double s_cell[CHECK_CELL_BYTES / EMBED_SIZEOF(double)];
static Reddo2dRules s_rules;

// The `length` bytes at `text` counted, laid in the cell of the check and read. The answer is that of the read, with
// the line of a refusal into `line`
static unsigned int read_of(const char *text, unsigned int length, unsigned int *line)
{
    *line = 0u;
    const unsigned int answer =
        EMBED_CALL(reddo2d_rules.counted, Reddo2dRulesCfg, .text = text, .length = length, .rules = &s_rules);
    if ((answer != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_rules.bytes, Reddo2dRulesCfg, .rules_read = &s_rules) > EMBED_SIZEOF(s_cell)))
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

// the rule of the key `key` in the record `record`, EMBED_NULL for none
static const Reddo2dRule *rule_of(unsigned int record, const char *key)
{
    const unsigned int at = (record == REDDO2D_NONE) ? REDDO2D_NONE
                                                     : EMBED_CALL(reddo2d_rules.found, Reddo2dRulesCfg,
                                                                  .rules_read = &s_rules, .record = record, .key = key);
    return (at == REDDO2D_NONE) ? EMBED_NULL : &s_rules.rules[at];
}

static void spine_checked(void)
{
    unsigned long long size = 0ULL;
    unsigned int line = 0u;
    const int read = platform_file_read(CHECK_SPINE, s_text, EMBED_SIZEOF(s_text), &size);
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
    const Reddo2dRule *const y = rule_of(record_of("bone", EMBED_NULL, EMBED_NULL), "y");
    const Reddo2dRule *const color = rule_of(record_of("bone", EMBED_NULL, EMBED_NULL), "color");
    cli_check((y != EMBED_NULL) && (y->statement == REDDO2D_RULE_ROW) && (y->kind == REDDO2D_RULE_NUMBER) &&
                  (y->negate == REDDO2D_RULE_NEGATED) && (y->defaulted == 1u) && (y->fallback == 0.0) &&
                  (color != EMBED_NULL) && (color->kind == REDDO2D_RULE_COLOR) && (color->fallback == 2610666495.0),
              "a row gives its sign, its kind and its default");
    const Reddo2dRule *const bend = rule_of(record_of("ik", EMBED_NULL, EMBED_NULL), "bendPositive");
    const Reddo2dRule *const mode = rule_of(record_of("path", EMBED_NULL, EMBED_NULL), "positionMode");
    cli_check((bend != EMBED_NULL) && (bend->kind == REDDO2D_RULE_TRUTH) && (bend->negate == REDDO2D_RULE_NEGATED) &&
                  (bend->fallback == 1.0) && (mode != EMBED_NULL) && same(mode->fallback_word, "percent"),
              "a truth can turn round, and a word has a default word");
    const Reddo2dRule *const turned = rule_of(record_of("transform", EMBED_NULL, EMBED_NULL), "mixY");
    const Reddo2dRule *const moved = rule_of(record_of("path", EMBED_NULL, EMBED_NULL), "mixY");
    cli_check((turned != EMBED_NULL) && same(turned->from, "mixX") && (turned->defaulted == 0u) &&
                  (moved != EMBED_NULL) && (moved->from[0] == '\0') && (moved->fallback == 1.0),
              "the mix of y of a transform takes the mix of x, and that of a path is 1");
    const unsigned int mesh = record_of("attachment", EMBED_NULL, "mesh");
    const Reddo2dRule *const edges = rule_of(mesh, "edges");
    const Reddo2dRule *const vertices = rule_of(mesh, "vertices");
    const Reddo2dRule *const bind = rule_of(mesh, "bind");
    const Reddo2dRule *const shape = rule_of(record_of("attachment", EMBED_NULL, "region"), "shape");
    cli_check((edges != EMBED_NULL) && (edges->statement == REDDO2D_RULE_LIST) && (edges->scale == 2.0) &&
                  (vertices != EMBED_NULL) && (vertices->negate == REDDO2D_RULE_NEGATED_ODD) &&
                  (vertices->scale == 1.0) && (bind != EMBED_NULL) && (bind->statement == REDDO2D_RULE_NOP) &&
                  (shape != EMBED_NULL) && (shape->statement == REDDO2D_RULE_ERR),
              "a list gives its signs and its scale, and a key can be a nop or an err");
}

// The ruleset that comes with the program has the bytes of its file, which s_text holds. It reads into a cell of its
// own. A name that the program does not have is a refusal with no cell
static void bundled_checked(void)
{
    unsigned long long size = 0ULL;
    const int read = platform_file_read(CHECK_SPINE, s_text, EMBED_SIZEOF(s_text), &size);
    const Reddo2dRulesetBundled *found = EMBED_NULL;
    for (unsigned int at = 0u; at < bundled_rulesets_count(); at += 1u)
    {
        found = same(bundled_rulesets()[at].name, "spine4_2") ? &bundled_rulesets()[at] : found;
    }
    cli_check(
        read && (found != EMBED_NULL) && (found->size == size) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = found->text, .other = s_text, .bytes = (embed_word)size) == 0),
        "the program has the bytes of the ruleset of Spine 4.2");
    Reddo2dRules rules;
    void *cell = EMBED_NULL;
    unsigned int line = 1u;
    const unsigned int answer = EMBED_CALL(reddo2d_rules.bundled, Reddo2dRulesCfg, .name = "spine4_2", .rules = &rules,
                                           .owner = g_view_owner, .cell_out = &cell, .line_out = &line);
    cli_check(
        (answer == REDDO2D_READ) && (cell != EMBED_NULL) && (line == 0u) && same(rules.version, "4.2") &&
            (EMBED_CALL(reddo2d_rules.record, Reddo2dRulesCfg, .rules_read = &rules, .name = "bone") != REDDO2D_NONE),
        "a ruleset of the program reads into a cell of its own");
    if (cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(cell, g_view_owner);
    }
    const unsigned int unknown = EMBED_CALL(reddo2d_rules.bundled, Reddo2dRulesCfg, .name = "spine9_9", .rules = &rules,
                                            .owner = g_view_owner, .cell_out = &cell, .line_out = &line);
    cli_check((unknown == REDDO2D_NAME_UNKNOWN) && (cell == EMBED_NULL), "a name that no ruleset has is a refusal");
}

// whether the word `verb` is a timeline of reddo2d
static int timeline_known(const char *verb)
{
    int known = 0;
    for (unsigned int timeline = 0u; timeline < REDDO2D_TIMELINES; timeline += 1u)
    {
        known = known || same(verb, EMBED_CALL(reddo2d_skeleton.timeline, Reddo2dSkeletonCfg, .timeline = timeline));
    }
    return known;
}

// the ruleset of the version `version` of the name `name` reads whole, and has the records that the import takes
static void version_checked(const char *name, const char *version, unsigned int form)
{
    Reddo2dRules rules;
    void *cell = EMBED_NULL;
    unsigned int line = 0u;
    const unsigned int answer = EMBED_CALL(reddo2d_rules.bundled, Reddo2dRulesCfg, .name = name, .rules = &rules,
                                           .owner = g_view_owner, .cell_out = &cell, .line_out = &line);
    static const char *const s_records[] = {"head",  "bone", "slot",       "ik",        "transform", "path",
                                            "event", "skin", "attachment", "animation", "key",       "timelines"};
    int whole = (answer == REDDO2D_READ) && same(rules.version, version);
    for (unsigned int at = 0u; whole && (at < (EMBED_SIZEOF(s_records) / EMBED_SIZEOF(s_records[0]))); at += 1u)
    {
        whole = EMBED_CALL(reddo2d_rules.record, Reddo2dRulesCfg, .rules_read = &rules, .name = s_records[at]) !=
                REDDO2D_NONE;
    }
    unsigned int curves = 0u;
    for (unsigned int at = 0u; whole && (at < rules.rules_count); at += 1u)
    {
        const Reddo2dRule *const rule = &rules.rules[at];
        whole = (rule->statement != REDDO2D_RULE_TIMELINE) || timeline_known(rule->key);
        curves += ((rule->statement == REDDO2D_RULE_CURVE) && (rule->kind == form)) ? 1u : 0u;
    }
    cli_check(whole && (curves == 1u), name);
    if (cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(cell, g_view_owner);
    }
}

static void versions_checked(void)
{
    version_checked("spine3_5", "3.5", REDDO2D_RULE_SHARE);
    version_checked("spine3_6", "3.6", REDDO2D_RULE_SHARE);
    version_checked("spine3_7", "3.7", REDDO2D_RULE_SHARE);
    version_checked("spine3_8", "3.8", REDDO2D_RULE_SHARE);
    version_checked("spine4_0", "4.0", REDDO2D_RULE_ABSOLUTE);
    version_checked("spine4_1", "4.1", REDDO2D_RULE_ABSOLUTE);
    version_checked("spine4_2", "4.2", REDDO2D_RULE_ABSOLUTE);
    version_checked("spine4_3", "4.3", REDDO2D_RULE_ABSOLUTE);
}

// The statements with a member and no key, the second names, and a default that the import puts into its text
static void statements_checked(void)
{
    static const char s_statements[] = "rrs 1\nruleset a\nversion 1\nrecord a at b or c type d\n"
                                       "row e f number default 2 given true or g\nskip h\nskip i\nrefuse j\n"
                                       "curve k share\n";
    unsigned int line = 0u;
    const unsigned int answer = read_of(s_statements, (unsigned int)(EMBED_SIZEOF(s_statements) - 1u), &line);
    const int counted = (answer == REDDO2D_READ) && (s_rules.records_count == 1u) && (s_rules.rules_count == 5u);
    cli_check(counted, "a skip, a refuse and a curve read");
    if (!counted)
    {
        return;
    }
    const Reddo2dRule *const rules = s_rules.rules;
    cli_check(same(s_rules.records[0].at, "b") && same(s_rules.records[0].other, "c") && same(rules[0].member, "e") &&
                  same(rules[0].other, "g") && (rules[0].given == 1u) && (rules[0].fallback == 2.0),
              "a record and a row have a second name, and a row can be given");
    cli_check((rules[2].statement == REDDO2D_RULE_SKIP) && same(rules[2].member, "i") && (rules[2].key[0] == '\0') &&
                  (rules[3].statement == REDDO2D_RULE_REFUSE) && same(rules[3].member, "j") &&
                  (rules[4].statement == REDDO2D_RULE_CURVE) && (rules[4].kind == REDDO2D_RULE_SHARE) &&
                  (rule_of(0u, "curve") == &rules[4]) && same(rules[4].member, "k"),
              "a skip and a refuse have a member and no key, and a curve has its form");
}

static void timelines_checked(void)
{
    const unsigned int bones = record_of("timelines", "bones", EMBED_NULL);
    unsigned int rows = 0u;
    const unsigned int shear = (bones == REDDO2D_NONE)
                                   ? REDDO2D_NONE
                                   : EMBED_CALL(reddo2d_rules.timeline, Reddo2dRulesCfg, .rules_read = &s_rules,
                                                .record = bones, .key = "shear", .count_out = &rows);
    cli_check((shear != REDDO2D_NONE) && (rows == 2u) && (s_rules.rules[shear].curves == 2u) &&
                  same(s_rules.rules[shear + 1u].member, "x") && same(s_rules.rules[shear + 2u].member, "y") &&
                  (rule_of(bones, "0") == EMBED_NULL),
              "a timeline gives its curves and its rows, and a find in its record gives none of them");
    const unsigned int physics = record_of("timelines", "physics", EMBED_NULL);
    rows = 9u;
    const unsigned int reset = (physics == REDDO2D_NONE)
                                   ? REDDO2D_NONE
                                   : EMBED_CALL(reddo2d_rules.timeline, Reddo2dRulesCfg, .rules_read = &s_rules,
                                                .record = physics, .key = "reset", .count_out = &rows);
    cli_check((reset != REDDO2D_NONE) && (rows == 0u) &&
                  (record_of("timelines", "nothing", EMBED_NULL) == REDDO2D_NONE) &&
                  (record_of("nothing", EMBED_NULL, EMBED_NULL) == REDDO2D_NONE),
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
        {"rrs 1\nruleset a\nversion 1\nrecord a\nskip a\nrefuse a\n", REDDO2D_TWICE, 6u,
         "a second statement of a member with no key"},
        {"rrs 1\nruleset a\nversion 1\nrecord a\ncurve a round\n", REDDO2D_UNKNOWN, 5u,
         "a form of a curve that is none"},
        {"rrs 1\nruleset a\nversion 1\nrecord a\nfield a real\n", REDDO2D_UNKNOWN, 5u,
         "a form of a field that is none"},
        {"rrs 1\nruleset a\nversion 1\nrecord a\nflag a 1 set\n", REDDO2D_UNKNOWN, 5u, "a test of a flag that is none"},
        {"rrs 1\nruleset a\nversion 1\nrecord a\nflag a 256 true\n", REDDO2D_RANGE, 5u, "bits past one byte"},
        {"rrs 1\nruleset a\nversion 1\nrecord a\nrow b b number from a\n", REDDO2D_NAME_UNKNOWN, 5u,
         "a value from no row"},
        {"rrs 1\nruleset a\nversion 1\nrecord a_name_that_runs_past_the_bytes_of_a_word\n", REDDO2D_TEXT_LONG, 4u,
         "a word past its bound"}};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_refusals) / EMBED_SIZEOF(s_refusals[0])); at += 1u)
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
    statements_checked();
    bundled_checked();
    versions_checked();
    return cli_on_check();
}
