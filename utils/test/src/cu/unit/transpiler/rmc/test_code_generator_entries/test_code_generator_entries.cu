// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_code_generator_entries.cu: the entry points of the code generator. The three facts of a language come back as its
// constructor set them. A lane goes out by the model of the language or by a model that the caller gives. The program of
// each test has no steps, and the C ruleset of the codegen test writes it.
#include "transpiler/rmc/code_generator_entries_wrap.cu"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "unity.h"

#define ENTRIES_TEST_TEXT_BYTES (1ULL << 20u)

// the folder of the C ruleset, from build/cu_unit/run, where a suite runs
#define ENTRIES_TEST_RULESETS "../../../utils/test/src/cu/transpiler/rmc/rulesets/flagless"

static const char s_header[] = "// the header of the test\n";

// each form costs 1, four to a state, one write a state
static const ScheduleModel s_model = {EMBED_NULL, 0u, 1u, 4u, 1u};

// a language whose facts the test sets
class EntriesLanguage : public CodeGenerator
{
  public:
    explicit EntriesLanguage(const char *file) : CodeGenerator(file)
    {
    }

    void facts(const ScheduleModel *model, unsigned int registers, int unit)
    {
        clocked_model = model;
        register_file = registers;
        unit_written = unit;
    }
};

static EngineRecordLayout s_layout;
static TargetInfo s_target;
static PlatformText s_text;
static PlatformText s_other;
static PlatformArray s_items;
static PlatformArray s_other_items;
static unsigned int s_places;
static unsigned int s_live;

// 1 where the two texts hold the same bytes
static int texts_same(PlatformText *left, PlatformText *right)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = platform_text_bytes(left), .cap = PLATFORM_TEXT_TO_TERMINATOR,
                      .other = platform_text_bytes(right), .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                      .ci = EMBED_FALSE) != 0;
}

void setUp(void)
{
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("CYCLE_RULESETS", ENTRIES_TEST_RULESETS));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_layout, .bytes = EMBED_SIZEOF(s_layout), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_target, .bytes = EMBED_SIZEOF(s_target), .val = 0);
    platform_text_begun(&s_text, ENTRIES_TEST_TEXT_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    platform_text_begun(&s_other, ENTRIES_TEST_TEXT_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    platform_array_begun(&s_items, EMBED_SIZEOF(MachineInstr), platform_place_g_program_owner,
                         PLATFORM_TIER_PERSISTENT);
    platform_array_begun(&s_other_items, EMBED_SIZEOF(MachineInstr), platform_place_g_program_owner,
                         PLATFORM_TIER_PERSISTENT);
    s_places = 0u;
    s_live = 0u;
}

void tearDown(void)
{
    platform_array_ended(&s_other_items);
    platform_array_ended(&s_items);
    platform_text_ended(&s_other);
    platform_text_ended(&s_text);
    (void)platform_environment_set("CYCLE_RULESETS", "");
}

void test_a_language_with_no_facts_of_its_own_has_the_facts_of_the_base(void)
{
    EntriesLanguage language("c.krs");
    TEST_ASSERT_NULL(language.program_schedule_model());
    TEST_ASSERT_EQUAL_UINT(0u, language.register_file_size());
    TEST_ASSERT_EQUAL_INT(1, language.program_unit_written());
}

void test_each_fact_comes_back_as_the_language_set_it(void)
{
    EntriesLanguage language("c.krs");
    language.facts(&s_model, 255u, 0);
    TEST_ASSERT_EQUAL_PTR(&s_model, language.program_schedule_model());
    TEST_ASSERT_EQUAL_UINT(255u, language.register_file_size());
    TEST_ASSERT_EQUAL_INT(0, language.program_unit_written());
}

void test_a_language_with_no_model_gives_no_costs(void)
{
    EntriesLanguage language("c.krs");
    ScheduleCosts costs;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &costs, .bytes = EMBED_SIZEOF(costs), .val = 0x5a);
    TEST_ASSERT_EQUAL_INT(0, language.program_schedule_costs(&costs));
    TEST_ASSERT_EQUAL_HEX32(0x5a5a5a5au, costs.budget);
}

void test_the_costs_of_a_language_are_the_costs_of_its_model(void)
{
    EntriesLanguage language("c.krs");
    TEST_ASSERT_NOT_NULL(language.ruleset(1));
    language.facts(&s_model, 0u, 1);
    ScheduleCosts costs;
    TEST_ASSERT_EQUAL_INT(1, language.program_schedule_costs(&costs));
    const ScheduleCosts model_costs = language.schedule_costs(s_model);
    TEST_ASSERT_EQUAL_MEMORY(&model_costs, &costs, EMBED_SIZEOF(costs));
    TEST_ASSERT_EQUAL_UINT(4u, costs.budget);
    TEST_ASSERT_EQUAL_UINT(1u, costs.writes);
    TEST_ASSERT_EQUAL_UINT(1u, costs.cost[0]);
}

void test_a_language_with_no_ruleset_read_writes_no_lane(void)
{
    EntriesLanguage language("c.krs");
    ScheduleReport report = {0u, 0u, 0u};
    TEST_ASSERT_EQUAL_INT(0, language.program(&s_layout, &s_target, s_header, &s_text, &s_places, &s_live));
    TEST_ASSERT_EQUAL_STRING("", platform_text_bytes(&s_text));
    TEST_ASSERT_EQUAL_INT(
        0, language.scheduled(&s_layout, &s_target, s_header, &s_text, &s_places, &s_live, s_model, &report));
    TEST_ASSERT_EQUAL_INT(0, language.decided(&s_layout, &s_places, &s_items));
    TEST_ASSERT_EQUAL_INT(0, language.decided(&s_layout, s_model, &report, &s_places, &s_items));
}

void test_a_program_goes_out_under_its_header(void)
{
    EntriesLanguage language("c.krs");
    TEST_ASSERT_NOT_NULL(language.ruleset(1));
    TEST_ASSERT_EQUAL_INT(1, language.program(&s_layout, &s_target, s_header, &s_text, &s_places, &s_live));
    TEST_ASSERT_NOT_NULL(EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = platform_text_bytes(&s_text),
                                    .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = s_header,
                                    .other_cap = EMBED_SIZEOF(s_header) - 1u));
    TEST_ASSERT_GREATER_THAN_UINT(0u, s_live);
}

void test_a_clocked_language_writes_the_lane_that_its_model_splits(void)
{
    EntriesLanguage language("c.krs");
    TEST_ASSERT_NOT_NULL(language.ruleset(1));
    ScheduleReport report = {0u, 0u, 0u};
    const int split =
        language.scheduled(&s_layout, &s_target, s_header, &s_other, &s_places, &s_live, s_model, &report);
    language.facts(&s_model, 0u, 1);
    TEST_ASSERT_EQUAL_INT(split, language.program(&s_layout, &s_target, s_header, &s_text, &s_places, &s_live));
    TEST_ASSERT_TRUE(texts_same(&s_text, &s_other));
}

void test_the_forms_of_a_clocked_language_are_the_forms_that_its_model_decides(void)
{
    EntriesLanguage language("c.krs");
    TEST_ASSERT_NOT_NULL(language.ruleset(1));
    TEST_ASSERT_EQUAL_INT(1, language.decided(&s_layout, &s_places, &s_items));
    TEST_ASSERT_GREATER_THAN_UINT64(0u, s_items.count);
    ScheduleReport report = {0u, 0u, 0u};
    const int split = language.decided(&s_layout, s_model, &report, &s_places, &s_other_items);
    language.facts(&s_model, 0u, 1);
    TEST_ASSERT_EQUAL_INT(split, language.decided(&s_layout, &s_places, &s_items));
    TEST_ASSERT_EQUAL_UINT64(s_other_items.count, s_items.count);
}
