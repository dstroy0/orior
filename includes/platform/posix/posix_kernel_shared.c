// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_kernel_shared.c: the calls of posix_kernel.h that both POSIX systems build the same way from the calls of the
// kernel. They are the resolution of a path, the search along PATH, the environment and the walk of the frames of the
// stack. The local time and the address of a host have files of their own (posix_zone.c, posix_resolver.c)
#if !defined(_WIN32)

#include "../platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "posix_kernel.h"

// the bytes of the longest path that the platform resolves, its terminator among them
#define POSIX_PATH_BYTES 4096u

// the links that a resolution follows at most, as the kernel bounds them
#define POSIX_LINKS_MOST 40u

// ---- the resolution of a path ----

// The part of `path` from `at` up to the next "/", or the end: its first byte, and its length in `*length`
static const char *posix_part_next(const char *path, embed_word *at, embed_word *length)
{
    *at +=
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = path + *at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "/");
    const char *const part = path + *at;
    *length =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = part, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "/");
    *at += *length;
    return part;
}

// `resolved` cut at its last "/": the part after it taken off, and "/" kept for the root
static void posix_part_dropped(char *resolved, embed_word *length)
{
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = resolved, .cap = *length, .byte = '/');
    // the slash comes at or after the start of the resolution, which always opens with one
    *length = ((slash == EMBED_NULL) || (slash == resolved)) ? 1u : (embed_word)(slash - resolved);
    resolved[*length] = '\0';
}

char *kernel_realpath(const char *path, char *resolved, embed_word capacity)
{
    // the path still to walk, with the target of each link put before the rest of it
    char left[POSIX_PATH_BYTES];
    char held[POSIX_PATH_BYTES];
    embed_word length = 0u;
    const embed_word asked = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = EMBED_SIZEOF(left));
    if ((asked == 0u) || (asked >= EMBED_SIZEOF(left)) || (capacity < 2u))
    {
        return EMBED_NULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = left, .src = path, .bytes = asked + 1u);
    if (left[0] == '/')
    {
        held[0] = '/';
        held[1] = '\0';
        length = 1u;
    }
    else
    {
        if (kernel_getcwd(held, EMBED_SIZEOF(held)) == EMBED_NULL)
        {
            return EMBED_NULL;
        }
        length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = held, .cap = EMBED_SIZEOF(held));
    }
    unsigned int links = 0u;
    embed_word at = 0u;
    for (;;)
    {
        embed_word part_length = 0u;
        const char *const part = posix_part_next(left, &at, &part_length);
        if (part_length == 0u)
        {
            break;
        }
        if ((part_length == 1u) && (part[0] == '.'))
        {
            continue;
        }
        if ((part_length == 2u) && (part[0] == '.') && (part[1] == '.'))
        {
            posix_part_dropped(held, &length);
            continue;
        }
        const embed_word before = length;
        const embed_word joined = length + ((length > 1u) ? 1u : 0u) + part_length;
        if (joined >= EMBED_SIZEOF(held))
        {
            return EMBED_NULL;
        }
        if (length > 1u)
        {
            held[length] = '/';
            length += 1u;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = held + length, .src = part, .bytes = part_length);
        length += part_length;
        held[length] = '\0';
        KernelFacts facts;
        if (kernel_lstat(held, &facts) != 0)
        {
            return EMBED_NULL;
        }
        if (!KERNEL_S_ISLNK(facts.st_mode))
        {
            continue;
        }
        // a link: its target goes before the rest of the walk, and an absolute target starts from the root
        links += 1u;
        char target[POSIX_PATH_BYTES];
        const kernel_ssize read = kernel_readlink(held, target, EMBED_SIZEOF(target) - 1u);
        if ((links > POSIX_LINKS_MOST) || (read <= 0))
        {
            return EMBED_NULL;
        }
        // Explicit cast takes the length of the target, which the read bounds by its room
        const embed_word target_length = (embed_word)read;
        const embed_word rest = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = left + at, .cap = EMBED_SIZEOF(left));
        if ((target_length + 1u + rest) >= EMBED_SIZEOF(left))
        {
            return EMBED_NULL;
        }
        char walked[POSIX_PATH_BYTES];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walked, .src = target, .bytes = target_length);
        walked[target_length] = '/';
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walked + target_length + 1u, .src = left + at, .bytes = rest + 1u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = left, .src = walked, .bytes = target_length + rest + 2u);
        at = 0u;
        if (target[0] == '/')
        {
            held[0] = '/';
            held[1] = '\0';
            length = 1u;
        }
        else
        {
            length = before;
            held[length] = '\0';
        }
    }
    if (length >= capacity)
    {
        return EMBED_NULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = resolved, .src = held, .bytes = length + 1u);
    return resolved;
}

// ---- the environment ----

// the entries of the environment that a set writes at most, past those that the process started with
#define POSIX_SETTINGS_MOST 256u

// the bytes of one entry that a set writes, its name, its "=", its value and its terminator among them
#define POSIX_SETTING_BYTES 4096u

// The environment that the process started with, and the entries that each set wrote, in one list that ends with
// EMBED_NULL. A set writes its entry in a place of the table of the settings, and the list points at it
static char **s_environment_started;
static char *s_environment[POSIX_SETTINGS_MOST * 2u + 1u];
static char s_settings[POSIX_SETTINGS_MOST][POSIX_SETTING_BYTES];
static unsigned int s_setting_count;
static unsigned int s_environment_count;
static int s_environment_copied;

// the environment that the process started with, given by the entry of the system
void kernel_environment_started(char **environment)
{
    s_environment_started = environment;
}

// the list of the environment copied from the start of the process, where no set wrote it yet
static void posix_environment_copied(void)
{
    if (s_environment_copied)
    {
        return;
    }
    s_environment_copied = 1;
    for (char **entry = s_environment_started; (entry != EMBED_NULL) && (*entry != EMBED_NULL); entry += 1)
    {
        if (s_environment_count < POSIX_SETTINGS_MOST)
        {
            s_environment[s_environment_count] = *entry;
            s_environment_count += 1u;
        }
    }
    s_environment[s_environment_count] = EMBED_NULL;
}

// the place in the list of the entry of `name`, or the count of the list where it holds none
static unsigned int posix_entry_found(const char *name, embed_word length)
{
    for (unsigned int at = 0u; at < s_environment_count; at += 1u)
    {
        const char *const entry = s_environment[at];
        if (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = entry, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = name,
                       .other_cap = length, .ci = EMBED_FALSE) &&
            (entry[length] == '='))
        {
            return at;
        }
    }
    return s_environment_count;
}

char **kernel_environment(void)
{
    posix_environment_copied();
    return s_environment;
}

const char *kernel_getenv(const char *name)
{
    posix_environment_copied();
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = POSIX_SETTING_BYTES);
    const unsigned int at = posix_entry_found(name, length);
    return (at < s_environment_count) ? (s_environment[at] + length + 1u) : EMBED_NULL;
}

int kernel_setenv(const char *name, const char *value)
{
    posix_environment_copied();
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = POSIX_SETTING_BYTES);
    const embed_word value_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = value, .cap = POSIX_SETTING_BYTES);
    const unsigned int at = posix_entry_found(name, length);
    if ((length == 0u) || ((length + value_length + 2u) > POSIX_SETTING_BYTES) ||
        (s_setting_count >= POSIX_SETTINGS_MOST) ||
        ((at == s_environment_count) && (s_environment_count >= (POSIX_SETTINGS_MOST * 2u))))
    {
        return -1;
    }
    char *const entry = s_settings[s_setting_count];
    s_setting_count += 1u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry, .src = name, .bytes = length);
    entry[length] = '=';
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry + length + 1u, .src = value, .bytes = value_length + 1u);
    s_environment[at] = entry;
    if (at == s_environment_count)
    {
        s_environment_count += 1u;
        s_environment[s_environment_count] = EMBED_NULL;
    }
    return 0;
}

// ---- the search along PATH ----

int kernel_execvp(const char *file, char *const words[])
{
    return kernel_execvpe(file, words, kernel_environment());
}

int kernel_execvpe(const char *file, char *const words[], char *const environment[])
{
    if (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = file, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/') !=
        EMBED_NULL)
    {
        return kernel_execve(file, words, environment);
    }
    const char *const folders = kernel_getenv("PATH");
    const char *at = (folders != EMBED_NULL) ? folders : "/usr/local/bin:/usr/bin:/bin";
    const embed_word file_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = file, .cap = POSIX_PATH_BYTES);
    for (;;)
    {
        const embed_word folder_length =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ":");
        char path[POSIX_PATH_BYTES];
        if ((folder_length + 1u + file_length) < EMBED_SIZEOF(path))
        {
            // an empty folder of PATH names the folder of the process
            const char *const folder = (folder_length > 0u) ? at : ".";
            const embed_word used = (folder_length > 0u) ? folder_length : 1u;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = folder, .bytes = used);
            path[used] = '/';
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path + used + 1u, .src = file, .bytes = file_length + 1u);
            (void)kernel_execve(path, words, environment);
        }
        if (at[folder_length] == '\0')
        {
            return -1;
        }
        at += folder_length + 1u;
    }
}

// ---- the walk of the frames ----

unsigned int kernel_frames_read(void **addresses, unsigned int capacity)
{
    // Each frame holds the pointer of the frame before it, and the address of return after that pointer. The code of
    // the tree keeps its pointers of the frames
    void **frame = (void **)__builtin_frame_address(0);
    unsigned int count = 0u;
    while ((frame != EMBED_NULL) && (count < capacity))
    {
        void **const before = (void **)frame[0];
        void *const returned = frame[1];
        if ((returned == EMBED_NULL) || (before <= frame))
        {
            break;
        }
        addresses[count] = returned;
        count += 1u;
        frame = before;
    }
    return count;
}

#endif
