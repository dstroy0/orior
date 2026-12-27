// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_macos_programs.c: the calls of the programs that macOS alone has (../platform_posix.h). The call that makes
// a pipe then sets each end to close on exec. A child keeps its processors and its policy, and a wait goes in steps. A
// pseudo-terminal comes from util.h, and a tree's stop goes to the program's group. No call reads the processor time of
// a tree.
//
// A confined child with no box enters a sandbox that denies each fork. A child with a box enters a sandbox that the
// box's folders make
#if defined(__APPLE__)
// openpty, login_tty and realpath into a buffer are BSD's, outside strict C11
#define _DARWIN_C_SOURCE
#endif
#include "../platform_posix.h"
#include "cellularum_laboro/cellularum_laboro.h"

#if defined(__APPLE__)
#include <fcntl.h>
#include <sandbox.h>
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>
#include <util.h>

// the sandbox's profile of a confined child: every operation that the process may do now, less each fork
static const char s_platform_unforked[] = "(version 1)(allow default)(deny process-fork)";

// The folders of the system that each box holds, beside the folders of the start's own box. A box runs the programs of
// the first list, and writes the devices of the second
static const char *const s_platform_box_runs[] = {"/usr",     "/bin", "/sbin",         "/System",
                                                  "/Library", "/opt", "/Applications", "/private/var/select"};
static const char *const s_platform_box_writes[] = {"/dev"};

// The bytes of the profile of a box at max. The child makes the profile in this place, which is its own copy after
// the fork
#define PLATFORM_BOX_PROFILE_BYTES (64u << 10u)
static char s_platform_box_profile[PLATFORM_BOX_PROFILE_BYTES];

// The text `text` put in `profile` as a string of the profile's language, with a backslash before each '"' and '\'
static void platform_box_quoted(VerbaLinea *profile, const char *text)
{
    mmgr_line_ch(profile, '"');
    embed_word at = 0u;
    for (;;)
    {
        const embed_word plain = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at, .other = "\"\\",
                                            .cap = PLATFORM_TEXT_TO_TERMINATOR);
        mmgr_line_put_n(profile, text + at, plain);
        at += plain;
        if (text[at] == '\0')
        {
            break;
        }
        mmgr_line_ch(profile, '\\');
        mmgr_line_ch(profile, text[at]);
        at += 1u;
    }
    mmgr_line_ch(profile, '"');
}

// The `count` folders of `paths` put in `profile`, each as a subpath. The sandbox reads the real path of a file, and so
// the real path of a folder follows its own where the two differ. A path that is not whole names no folder, and the
// call passes over it
static void platform_box_subpaths(VerbaLinea *profile, const char *const *paths, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (paths[at][0] != '/')
        {
            continue;
        }
        mmgr_line_put(profile, "(subpath ");
        platform_box_quoted(profile, paths[at]);
        mmgr_line_ch(profile, ')');
        char real[PLATFORM_PATH_BYTES];
        if ((realpath(paths[at], real) != EMBED_NULL) &&
            !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = real, .other = paths[at], .cap = PLATFORM_PATH_BYTES))
        {
            mmgr_line_put(profile, "(subpath ");
            platform_box_quoted(profile, real);
            mmgr_line_ch(profile, ')');
        }
    }
}

// The profile of the box `box` into s_platform_box_profile. It allows each operation of the process, and each fork. It
// denies a write outside the folders that the box writes, and a run of a program outside the folders that it runs. It
// also denies each bind, connection and accept on an address of IPv4 or IPv6. The sandbox does not govern the call that
// makes a socket, and a socket of a local file stays open. 1, or 0 with the number of the error kept to E2BIG where the
// profile has no room
static int platform_box_profiled(const PlatformBox *box)
{
    VerbaLinea profile = mmgr_line_over(s_platform_box_profile, EMBED_SIZEOF(s_platform_box_profile));
    mmgr_line_put(&profile, "(version 1)(allow default)(deny file-write* (require-not (require-any ");
    platform_box_subpaths(&profile, s_platform_box_writes,
                          EMBED_SIZEOF(s_platform_box_writes) / EMBED_SIZEOF(s_platform_box_writes[0]));
    platform_box_subpaths(&profile, box->writes, box->write_count);
    mmgr_line_put(&profile, ")))(deny process-exec (require-not (require-any ");
    platform_box_subpaths(&profile, s_platform_box_runs,
                          EMBED_SIZEOF(s_platform_box_runs) / EMBED_SIZEOF(s_platform_box_runs[0]));
    platform_box_subpaths(&profile, box->runs, box->run_count);
    mmgr_line_put(&profile, ")))(deny network-bind network-inbound (local ip \"*:*\"))"
                            "(deny network-outbound (remote ip \"*:*\"))");
    (void)mmgr_line_finish(&profile);
    if (!mmgr_line_ok(&profile))
    {
        kernel_error_set(KERNEL_E2BIG);
        return 0;
    }
    return 1;
}

int platform_child_confined(const PlatformStart *start)
{
    // a start with a box takes the sandbox of its folders, and a start with none takes the sandbox that denies each
    // fork
    if ((start->box != EMBED_NULL) && !platform_box_profiled(start->box))
    {
        return 0;
    }
    const char *const profile = (start->box != EMBED_NULL) ? s_platform_box_profile : s_platform_unforked;
    char *why = EMBED_NULL;
    // sandbox_init is the system's one call that takes a profile's text, and Apple marks it as deprecated
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    const int entered = sandbox_init(profile, 0u, &why) == 0;
    if (why != EMBED_NULL)
    {
        sandbox_free_error(why);
    }
#pragma clang diagnostic pop
    return entered;
}

int platform_pipe_made(int ends[2])
{
    const int made = pipe(ends) == 0;
    if (made)
    {
        (void)fcntl(ends[0], F_SETFD, FD_CLOEXEC);
        (void)fcntl(ends[1], F_SETFD, FD_CLOEXEC);
    }
    else
    {
        ends[0] = -1;
        ends[1] = -1;
    }
    return made;
}

void platform_child_placed(const PlatformStart *start)
{
    // macOS sets no processors of a process and has no idle policy, and its nice value is the level of the child
    (void)start;
}

int platform_child_watched(kernel_pid child, unsigned long long microseconds)
{
    // macOS gives no descriptor of a process, and the caller waits in steps
    (void)child;
    (void)microseconds;
    return 0;
}

int platform_terminal_pair(int *leader, int *follower, KernelWindow *size)
{
    return kernel_openpty(leader, follower, size) == 0;
}

int platform_terminal_led(int follower)
{
    return kernel_login_tty(follower) == 0;
}

unsigned long long platform_program_tree_stopped(PlatformProgram *program, unsigned long long grace, unsigned int code)
{
    (void)code;
    // the process number kept is the child's
    const pid_t child = (pid_t)program->process;
    // the group that the program heads asked to end, and ended by force where it runs on after the grace
    kill(-child, SIGTERM);
    kill(child, SIGTERM);
    if (platform_program_ended_within(program, grace))
    {
        return 0ULL;
    }
    platform_program_group_killed(program);
    return 1ULL;
}

int platform_program_processor_time(const PlatformProgram *program, unsigned long long *microseconds)
{
    // macOS lists no tree of a program to read, and the call reads no time
    (void)program;
    (void)microseconds;
    return 0;
}
#endif
