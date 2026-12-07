// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_remote_host.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/remote/remote_host.c
//
// Its cases come from the first suite test_remote.
//
// test_remote.c: the remote link and its codecs. BLAKE3 gives the digests of the published vectors, in one call and in
// pieces. The zstd encoder packs nothing, a few bytes, lines that repeat and bytes with no pattern. Its decoder and the
// reference zstd each read every frame back whole.
//
// A link joins over a transport in memory, and its bodies come in order. A link whose transport ends goes on over a new
// one, and each body comes once. A payload comes whole, and its second send is its name. A far end with no session of
// the token begins a new one. A link with no transport past its grace loses its session.
//
// The host takes each connection to the session that its hello names, and it echoes each body once over a new
// connection. Each tree and each build of imp starts its own host. The far tree crosses the link whole, and the near
// end lists each folder from it. The remote mode refuses each start of a program
//
// The source compiles here too. Thus a case reaches the hold of a host's tree
#include "includes/codecs/blake3/blake3.h"
#include "includes/codecs/zstd/zstd.h"
#include "ui/cli/src/remote/remote.h"
#include "ui/cli/src/remote/remote_tree.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#include "ui/cli/src/remote/remote_host.c"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_each_tree_has_a_host_of_its_own_at_a_socket_that_the_blake3_of_its_path_names(void)
{
    char none[CLI_PATH_MAX_LEN];
    char one[CLI_PATH_MAX_LEN];
    char again[CLI_PATH_MAX_LEN];
    char other[CLI_PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_host_table.path, CliRemoteCfg, .path_out = none, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_remote_host_table.path, CliRemoteCfg, .path_out = one, .tree = "/srv/one", .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_host_table.path, CliRemoteCfg, .path_out = again, .tree = "/srv/one",
                                .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_host_table.path, CliRemoteCfg, .path_out = other, .tree = "/srv/other",
                                .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING(one, again);
    TEST_ASSERT_FALSE(cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = CLI_PATH_MAX_LEN}));
    TEST_ASSERT_FALSE(cellul.eq(&(CatenaFinitaCfg){.src = one, .other = none, .cap = CLI_PATH_MAX_LEN}));
    // Each name of a socket is 32 hex digits and ".sock", in the folder "remote" of orior's own folder
    const char *const named = cellul.chr_last(&(CatenaFinitaCfg){.src = one, .cap = CLI_PATH_MAX_LEN, .byte = '/'});
    TEST_ASSERT_NOT_NULL(named);
    // the last '/' lies inside the path
    const size_t folder = (size_t)(named - one) + 1u;
    CLI_TEST_ASSERT_CONTAINS("/remote/", one);
    TEST_ASSERT_EQUAL_UINT64(folder + 32u + sizeof(".sock") - 1u,
                             cellul.len(&(CatenaFinitaCfg){.src = one, .cap = CLI_PATH_MAX_LEN}));
    TEST_ASSERT_EQUAL_INT(0, memor.cmp(&(MemoriaCfg){.src = none, .other = one, .bytes = folder}));
    CLI_TEST_ASSERT_CONTAINS(".sock", one + folder + 32u);
}

void test_a_host_holds_a_tree_that_fits_holds_none_for_an_empty_one_and_refuses_one_past_its_room(void)
{
#if defined(_WIN32)
    // platform_local_listened of Windows listens on no socket, and so no host begins there
    TEST_IGNORE_MESSAGE("a host on Windows has no local socket to listen on");
#endif
    char path[CLI_PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_remote_host_table.path, CliRemoteCfg, .path_out = path, .tree = "/srv/held",
                                .err_msg = &err_msg));
    TEST_ASSERT_TRUE(host_held(path, "/srv/held", &err_msg));
    TEST_ASSERT_EQUAL_STRING("/srv/held", cli_remote_host_tree());
    cli_remote_host_ended();
    TEST_ASSERT_TRUE(host_held(path, "", &err_msg));
    TEST_ASSERT_NULL(cli_remote_host_tree());
    cli_remote_host_ended();
    // a tree past the room of a path, which a copy would cut to another folder
    static char s_long[CLI_PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'f', .bytes = sizeof(s_long) - 1u});
    s_long[0] = '/';
    err_msg.at = 0ULL;
    TEST_ASSERT_FALSE(host_held(path, s_long, &err_msg));
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_STRING(cli_message("remote-host.folder-host-too-long"), why);
    TEST_ASSERT_NULL(cli_remote_host_tree());
}
