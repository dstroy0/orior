// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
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
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    char *const staged =
        (char *)platform_cell_cleared((unsigned long long)((length / 8u) + 1u), (unsigned long long)(8u),
                                      (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    if (staged == EMBED_NULL)
    {
        line->at = line->capacity;
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = staged, .src = text, .bytes = length);
    mmgr_line_put(line, staged);
    platform_cell_released(staged, (unsigned int)platform_place_g_engine_owner);
    return 1;
}

// The hex calls move a piece of up to eight bytes as one word, the first byte the most significant
#define TESSERA_HEX_PIECE 8u
_Alignas(8) static const char s_tessera_hex_digits[] = "0123456789abcdef";

void tessera_bytes_hex(VerbaLinea *line, const unsigned char *bytes, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += TESSERA_HEX_PIECE)
    {
        const unsigned int piece = ((count - at) < TESSERA_HEX_PIECE) ? (count - at) : TESSERA_HEX_PIECE;
        // a short piece sits at the low end of the word, and the bytes above it stay zero
        unsigned char wide[TESSERA_HEX_PIECE] = {0u};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &wide[TESSERA_HEX_PIECE - piece], .src = &bytes[at], .bytes = piece);
        mmgr_line_hex(line, EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = wide, .width = MMGR_ENDIAN_64),
                      2u * piece);
    }
}

embed_word tessera_hex_span(const char *text, embed_word cap)
{
    return EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = cap, .other = s_tessera_hex_digits);
}

unsigned long long tessera_hex_value(const char *text, unsigned int digits)
{
    // the copy ends the digits, so that the conversion reads no byte after them
    char piece[(2u * TESSERA_HEX_PIECE) + 1u];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = piece, .src = text, .bytes = digits);
    piece[digits] = '\0';
    return EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = piece, .end = EMBED_NULL, .base = 16u);
}

int tessera_hex_bytes(const char *text, unsigned char *bytes, unsigned int count)
{
    if (tessera_hex_span(text, 2u * (embed_word)count) != (2u * (embed_word)count))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < count; at += TESSERA_HEX_PIECE)
    {
        const unsigned int piece = ((count - at) < TESSERA_HEX_PIECE) ? (count - at) : TESSERA_HEX_PIECE;
        unsigned char wide[TESSERA_HEX_PIECE];
        (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = wide,
                         .val = tessera_hex_value(&text[2u * at], 2u * piece), .width = MMGR_ENDIAN_64);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &bytes[at], .src = &wide[TESSERA_HEX_PIECE - piece], .bytes = piece);
    }
    return 1;
}

// the value of the variable `name` in `out` of PLATFORM_ENVIRONMENT_BYTES, or EMBED_NULL where it holds none or an
// empty one
static const char *tessera_environment(const char *name, char out[PLATFORM_ENVIRONMENT_BYTES])
{
    return (platform_environment(name, out, PLATFORM_ENVIRONMENT_BYTES) != 0ULL) ? out : EMBED_NULL;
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
    if (local == EMBED_NULL)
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
    if ((state == EMBED_NULL) && (home == EMBED_NULL))
    {
        return 0;
    }
    tessera_text_staged(&line, (state != EMBED_NULL) ? state : home);
    if (state != EMBED_NULL)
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
