// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cli_containers.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/deploy/cli_containers.c
//
// Its cases come from the first suite test_containers.
//
// test_containers.c: docker's list gives each container its Compose project and service, kubectl's gives each pod its
// containers and ready count, and an unknown action is refused
#include "ui/cli/src/deploy/containers.h"
#include "ui/cli/src/deploy/containers_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_an_unknown_action_is_refused(void)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_containers.act, CliContainersCfg, .name = "loose", .act = "remove", .err_msg = &err_msg));
}
