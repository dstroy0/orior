// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "tessera_text.h"

#if defined(_WIN32)
#define TESSERA_SEPARATOR '\\'
#else
#define TESSERA_SEPARATOR '/'
#endif

// The one endpoint of the system's daemon, which its service makes. On Linux and macOS it is a socket in a folder that
// only root writes, and the service manager listens on it. On Windows it is a pipe. Every client knows it before
// anything else, and a build of a test names its own, in a header of its run
#if defined(TESSERA_TEST_ENDPOINT)
#include "tessera_test_endpoint.h"
#endif
#if !defined(TESSERA_ENDPOINT)
#if defined(_WIN32)
#define TESSERA_ENDPOINT "\\\\.\\pipe\\tessera"
#elif defined(__APPLE__)
// The install makes the folder, root's alone. /var/run is not such a folder. The group daemon writes it, and the
// system empties it at each start. The folder /var is a link, and a client's check reads the folder that it names
#define TESSERA_ENDPOINT "/private/var/tessera/tessera.sock"
#else
#define TESSERA_ENDPOINT "/run/tessera/tessera.sock"
#endif
#endif
_Alignas(8) static const char s_tessera_endpoint[] = TESSERA_ENDPOINT;
#if !defined(_WIN32)
_Alignas(8) static const char s_tessera_local_state[] = "/.local/state/tessera";
#endif
_Alignas(8) static const char s_tessera_folder[] = "tessera";
_Alignas(8) static const char s_tessera_lost[] = "lostandfound";

int tessera_text_staged(VerbaLinea *line, const char *text)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    char *const staged =
        (char *)platform_cell_cleared((unsigned long long)((length / 8u) + 1u), (unsigned long long)(8u),
                                      (unsigned int)platform_place_g_engine_owner, 0);
    if (staged == NULL)
    {
        line->at = line->capacity;
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = staged, .src = text, .bytes = length);
    mmgr_line_put(line, staged);
    platform_cell_released(staged, (unsigned int)platform_place_g_engine_owner);
    return 1;
}

void tessera_bytes_hex(VerbaLinea *line, const unsigned char *bytes, unsigned int count)
{
    for (unsigned int byte = 0u; byte < count; byte += 1u)
    {
        mmgr_line_hex(line, bytes[byte], 2u);
    }
}

// the value of the variable `name` in `out` of PLATFORM_ENVIRONMENT_BYTES, or NULL where it holds none or an empty one
static const char *tessera_environment(const char *name, char out[PLATFORM_ENVIRONMENT_BYTES])
{
    return (platform_environment(name, out, PLATFORM_ENVIRONMENT_BYTES) != 0ULL) ? out : NULL;
}

static int tessera_line_done(VerbaLinea *line)
{
    return mmgr_line_finish(line) != 0ULL;
}

int tessera_path_endpoint(char *path, unsigned int capacity)
{
    VerbaLinea line = {path, capacity, 0ULL};
    mmgr_line_put(&line, s_tessera_endpoint);
    return tessera_line_done(&line);
}

int tessera_path_root(char *path, unsigned int capacity)
{
    VerbaLinea line = {path, capacity, 0ULL};
#if defined(_WIN32)
    char local_text[PLATFORM_ENVIRONMENT_BYTES];
    const char *const local = tessera_environment("LOCALAPPDATA", local_text);
    if (local == NULL)
    {
        return 0;
    }
    tessera_text_staged(&line, local);
    mmgr_line_ch(&line, TESSERA_SEPARATOR);
    mmgr_line_put(&line, s_tessera_folder);
#else
    char state_text[PLATFORM_ENVIRONMENT_BYTES];
    char home_text[PLATFORM_ENVIRONMENT_BYTES];
    const char *const state = tessera_environment("XDG_STATE_HOME", state_text);
    const char *const home = tessera_environment("HOME", home_text);
    if ((state == NULL) && (home == NULL))
    {
        return 0;
    }
    tessera_text_staged(&line, (state != NULL) ? state : home);
    if (state != NULL)
    {
        mmgr_line_ch(&line, TESSERA_SEPARATOR);
        mmgr_line_put(&line, s_tessera_folder);
    }
    else
    {
        mmgr_line_put(&line, s_tessera_local_state);
    }
#endif
    return tessera_line_done(&line);
}

int tessera_path_state(const char *root, const unsigned char device[TESSERA_DEVICE_BYTES], char *path,
                       unsigned int capacity)
{
    VerbaLinea line = {path, capacity, 0ULL};
    mmgr_line_put(&line, root);
    mmgr_line_ch(&line, TESSERA_SEPARATOR);
    tessera_bytes_hex(&line, device, TESSERA_DEVICE_BYTES);
    return tessera_line_done(&line);
}

int tessera_path_lost(const char *root, const unsigned char device[TESSERA_DEVICE_BYTES], unsigned long long identity,
                      const EngineSignum *signum, char *path, unsigned int capacity)
{
    if (!tessera_path_state(root, device, path, capacity))
    {
        return 0;
    }
    VerbaLinea line = {path, capacity, 0ULL};
    line.at = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    mmgr_line_ch(&line, TESSERA_SEPARATOR);
    mmgr_line_put(&line, s_tessera_lost);
    mmgr_line_ch(&line, TESSERA_SEPARATOR);
    mmgr_line_hex(&line, identity, 16u);
    mmgr_line_ch(&line, '-');
    tessera_bytes_hex(&line, signum->bytes, ENGINE_SIGNUM_BYTES);
    return tessera_line_done(&line);
}
