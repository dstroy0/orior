// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_registry.c: the PATH as the registry stores it now, the system's and the reader's. The calls read and set
// a variable of the reader's own as text whose %NAME% parts expand. They tell every open program that the environment
// changed
#include "../../base/pool/pool.h"
#include "../../base/system_calls/system_calls.h"
#include "../../text/messages/messages.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>

// the max UTF-16 units of a value read or written
#define REGISTRY_UNITS 32768u

typedef struct
{
#if (defined(_WIN32))
    HKEY root;
    const wchar_t *key;
    const char *name;
    char *out;
    unsigned long long capacity;
#endif
} WindowsRegistryCtx;
// a value of `key` under `root` read into `out` in UTF-8: 1, or 0 where it is none or no text
EMBED_INLINE int platform_read(const WindowsRegistryCtx *args)
{
    static wchar_t s_data[REGISTRY_UNITS];
    wchar_t wide_name[NAME_MAX_LEN];
    if (MultiByteToWideChar(CP_UTF8, 0, args->name, -1, wide_name, NAME_MAX_LEN) == 0)
    {
        return 0;
    }
    HKEY opened = EMBED_NULL;
    if (RegOpenKeyExW(args->root, args->key, 0u, KEY_READ, &opened) != ERROR_SUCCESS)
    {
        return 0;
    }
    DWORD type = 0u;
    DWORD size = EMBED_SIZEOF(s_data) - EMBED_SIZEOF(wchar_t);
    const LONG status = RegQueryValueExW(opened, wide_name, EMBED_NULL, &type, (LPBYTE)s_data, &size);
    RegCloseKey(opened);
    if ((status != ERROR_SUCCESS) || ((type != REG_SZ) && (type != REG_EXPAND_SZ)))
    {
        return 0;
    }
    s_data[size / EMBED_SIZEOF(wchar_t)] = L'\0';
    // the capacity is far below what an int counts
    const int written =
        WideCharToMultiByte(CP_UTF8, 0u, s_data, -1, args->out, (int)args->capacity, EMBED_NULL, EMBED_NULL);
    return written > 0;
}

int command_line_registry_machine_path(const OutCtx *args)
{
    return EMBED_CALL(platform_read, WindowsRegistryCtx, .root = HKEY_LOCAL_MACHINE,
                      .key = L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment", .name = "Path",
                      .out = args->out, .capacity = args->capacity);
}

int command_line_registry_user_value(const OutCapacityCtx *args)
{
    return EMBED_CALL(platform_read, WindowsRegistryCtx, .root = HKEY_CURRENT_USER, .key = L"Environment",
                      .name = args->name, .out = args->out, .capacity = args->capacity);
}

int command_line_registry_set_user_value(const ErrMsgNameCtx *args)
{
    static wchar_t s_data[REGISTRY_UNITS];
    wchar_t wide_name[NAME_MAX_LEN];
    const int units = MultiByteToWideChar(CP_UTF8, 0, args->value, -1, s_data, REGISTRY_UNITS);
    if ((units == 0) || (MultiByteToWideChar(CP_UTF8, 0, args->name, -1, wide_name, NAME_MAX_LEN) == 0))
    {
        command_line_message_put(&(MessageCfg){.id = "registry.name-too-long",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = &args->name,
                                               .count = 1u});
        return 0;
    }
    HKEY opened = EMBED_NULL;
    LONG result = RegOpenKeyExW(HKEY_CURRENT_USER, L"Environment", 0u, KEY_READ | KEY_WRITE, &opened);
    if (result != ERROR_SUCCESS)
    {
        // a registry error is a small number above 0
        const unsigned long long code = (unsigned long long)result;
        command_line_message_put(&(MessageCfg){.id = "registry.environment-not-opened",
                                               .out = args->err_msg,
                                               .number_names = (const char *const[]){"code"},
                                               .numbers = &code,
                                               .number_count = 1u});
        return 0;
    }
    // the units written count the closing zero, and each is two bytes
    result = RegSetValueExW(opened, wide_name, 0u, REG_EXPAND_SZ, (const BYTE *)s_data, (DWORD)units * 2u);
    RegCloseKey(opened);
    if (result != ERROR_SUCCESS)
    {
        // a registry error is a small number above 0
        const unsigned long long shown = (unsigned long long)result;
        command_line_message_put(&(MessageCfg){.id = "registry.not-written",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = &args->name,
                                               .count = 1u,
                                               .number_names = (const char *const[]){"code"},
                                               .numbers = &shown,
                                               .number_count = 1u});
        return 0;
    }
    return 1;
}

void registry_announce(void)
{
    DWORD_PTR result = 0u;
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0u, (LPARAM)L"Environment", SMTO_ABORTIFHUNG, 3000u, &result);
}

void command_line_registry_expand(const OutCtx *args)
{
    static wchar_t s_source[REGISTRY_UNITS];
    static wchar_t s_expanded[REGISTRY_UNITS];
    const int read = MultiByteToWideChar(CP_UTF8, 0, args->text, -1, s_source, REGISTRY_UNITS);
    const DWORD written = (read != 0) ? ExpandEnvironmentStringsW(s_source, s_expanded, REGISTRY_UNITS) : 0u;
    // the capacity is far below what an int counts
    const int converted =
        ((written != 0u) && (written <= REGISTRY_UNITS))
            ? WideCharToMultiByte(CP_UTF8, 0u, s_expanded, -1, args->out, (int)args->capacity, EMBED_NULL, EMBED_NULL)
            : 0;
    if (converted == 0)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->out,
                                .src = args->text,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}) + 1u});
    }
}
#endif
