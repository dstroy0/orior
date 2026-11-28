// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_nrrd.c: an NRRD header read as the NRRD format gives it. The suite checks the per-axis `kinds:` field. It also
// checks the `space:` values that the format names, among them 3D-right-handed and 3D-left-handed and their time forms.
// The reader's sources come in whole, because the library that the suites link does not hold the engine
#include "includes/formats/nrrd/nrrd_header.c"
#include "includes/formats/nrrd/nrrd_read.c"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static NrrdFields s_fields;

// the header `text` read whole into s_fields: what nrrd_fields returns
static unsigned int header_read(const char *text)
{
    memor.set(&(MemoriaCfg){.dst = &s_fields, .val = 0, .bytes = sizeof(s_fields)});
    return nrrd_fields(text, CLI_UNITY_LENGTH(text), 1u, &s_fields);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_the_kinds_field_reads_each_axis(void)
{
    TEST_ASSERT_EQUAL_UINT(1u, header_read("NRRD0004\ntype: float\ndimension: 3\nsizes: 2 3 4\n"
                                           "kinds: space space time\nencoding: raw\n\n"));
    TEST_ASSERT_EQUAL_UINT(3u, s_fields.types_count);
    TEST_ASSERT_EQUAL_INT(NRRD_TYPE_SPACE, s_fields.types[0]);
    TEST_ASSERT_EQUAL_INT(NRRD_TYPE_SPACE, s_fields.types[1]);
    TEST_ASSERT_EQUAL_INT(NRRD_TYPE_TIME, s_fields.types[2]);
}

void test_a_field_the_format_does_not_name_refuses_the_header(void)
{
    TEST_ASSERT_EQUAL_UINT(0u, header_read("NRRD0004\ntype: float\ndimension: 1\nsizes: 2\ntypes: space\n\n"));
}

void test_the_handed_spaces_are_known_and_their_time_forms_are_timed(void)
{
    static const char *const s_spaces[4] = {"3D-right-handed", "3D-left-handed", "3D-right-handed-time",
                                            "3D-left-handed-time"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        memor.set(&(MemoriaCfg){.dst = &s_fields, .val = 0, .bytes = sizeof(s_fields)});
        const NrrdSpan value = {s_spaces[at], CLI_UNITY_LENGTH(s_spaces[at])};
        TEST_ASSERT_EQUAL_UINT_MESSAGE(1u, nrrd_space(value, &s_fields), s_spaces[at]);
        TEST_ASSERT_EQUAL_UINT(1u, s_fields.spaced);
        TEST_ASSERT_EQUAL_UINT((at >= 2u) ? 1u : 0u, s_fields.space_timed);
    }
}
