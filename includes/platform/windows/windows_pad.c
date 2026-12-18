// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_pad.c: the pads of Windows (windows_pad.h). A pad of the HID is a device of raw input of page 1, usage 4 or
// 5. Its parsed data, which hid.dll reads, gives its controls once, at its join. Each report then gives the buttons
// down and the value of each axis and hat. A pad whose name holds `IG_` is an XInput pad, and XInput reads it. Its
// report of the HID holds both triggers in one axis. The thread of the window owns every record here, and no other
// thread reads them
#if defined(_WIN32)
#include "windows_pad.h"
#include "../../window/gamepad.h"
#include "../platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include <hidsdi.h>
#include <xinput.h>

// The most bytes of the parsed data of a device, and the most capabilities of a kind. Then the most bytes of one raw
// input, and of the path of a device. A device past the first bound does not join
#define WINDOWS_PAD_PARSED_BYTES 16384u
#define WINDOWS_PAD_CAPS 32u
#define WINDOWS_PAD_INPUT_BYTES 4096u
#define WINDOWS_PAD_NAME_BYTES 512u
// The users of XInput, and the handle of each, down from the top of a word, which no device of raw input has. Then
// the read of XInput that XInput1_4.dll gives
#define WINDOWS_XINPUT_USERS 4u
#define WINDOWS_XINPUT_HANDLE(user_) (UINTPTR_MAX - (uintptr_t)(user_))
typedef DWORD(WINAPI *WindowsXInputRead)(DWORD user, XINPUT_STATE *state);

// A device of the HID in its pad: its controls in their order, and its parsed data
typedef struct
{
    unsigned int count;
    GuiGamepadElement elements[GUI_GAMEPAD_ELEMENTS];
    _Alignas(16) unsigned char parsed[WINDOWS_PAD_PARSED_BYTES];
} WindowsPadDevice;

// The pads: 1 where the window reads them, the window, the pads of the system, and a device for each pad. Then the
// read of XInput, NULL where the system has no XInput1_4.dll. Last, 1 for each user of XInput with a pad, and the
// number of the last state that XInput gave
typedef struct
{
    int on;
    HWND window;
    GuiGamepads pads;
    WindowsPadDevice devices[GUI_GAMEPADS];
    WindowsPadDevice staged;
    WindowsXInputRead xinput_read;
    unsigned int connected[WINDOWS_XINPUT_USERS];
    DWORD packets[WINDOWS_XINPUT_USERS];
} WindowsPads;
static WindowsPads s_pads;

// the controls of the HID that the parsed data of `device` gives, laid in the order of SDL
static void windows_pad_laid(WindowsPadDevice *device)
{
    const PHIDP_PREPARSED_DATA parsed = (PHIDP_PREPARSED_DATA)device->parsed;
    HIDP_CAPS caps;
    device->count = 0u;
    if (HidP_GetCaps(parsed, &caps) != HIDP_STATUS_SUCCESS)
    {
        return;
    }
    HIDP_BUTTON_CAPS buttons[WINDOWS_PAD_CAPS];
    USHORT buttons_count =
        (caps.NumberInputButtonCaps < WINDOWS_PAD_CAPS) ? caps.NumberInputButtonCaps : (USHORT)WINDOWS_PAD_CAPS;
    buttons_count =
        (HidP_GetButtonCaps(HidP_Input, buttons, &buttons_count, parsed) == HIDP_STATUS_SUCCESS) ? buttons_count : 0u;
    for (USHORT cap = 0u; cap < buttons_count; cap += 1u)
    {
        const USAGE first = buttons[cap].IsRange ? buttons[cap].Range.UsageMin : buttons[cap].NotRange.Usage;
        const USAGE last = buttons[cap].IsRange ? buttons[cap].Range.UsageMax : first;
        for (unsigned int usage = first; (usage <= last) && (device->count < GUI_GAMEPAD_ELEMENTS); usage += 1u)
        {
            device->elements[device->count] =
                (GuiGamepadElement){.page = buttons[cap].UsagePage, .usage = usage, .most = 1, .bits = 1u};
            device->count += 1u;
        }
    }
    HIDP_VALUE_CAPS values[WINDOWS_PAD_CAPS];
    USHORT values_count =
        (caps.NumberInputValueCaps < WINDOWS_PAD_CAPS) ? caps.NumberInputValueCaps : (USHORT)WINDOWS_PAD_CAPS;
    values_count =
        (HidP_GetValueCaps(HidP_Input, values, &values_count, parsed) == HIDP_STATUS_SUCCESS) ? values_count : 0u;
    for (USHORT cap = 0u; (cap < values_count) && (device->count < GUI_GAMEPAD_ELEMENTS); cap += 1u)
    {
        const HIDP_VALUE_CAPS *const value = &values[cap];
        // A descriptor may give the most of an unsigned value as a signed byte, below its least. The most is then all
        // the bits of the value
        const int unsigned_most = (value->BitSize > 0u) && (value->BitSize < 32u) ? (int)((1UL << value->BitSize) - 1UL)
                                                                                  : (int)value->LogicalMax;
        const int most = ((value->LogicalMin >= 0) && (value->LogicalMax < value->LogicalMin)) ? unsigned_most
                                                                                               : (int)value->LogicalMax;
        device->elements[device->count] = (GuiGamepadElement){
            .page = value->UsagePage,
            .usage = value->IsRange ? value->Range.UsageMin : value->NotRange.Usage,
            .least = (int)value->LogicalMin,
            .most = most,
            .bits = value->BitSize,
        };
        device->count += 1u;
    }
    (void)EMBED_CALL(gui_gamepads.laid, GuiGamepadsCfg, .elements = device->elements, .count = device->count);
}

// The name of the product of the device at the path `path` into `name`, as UTF-8. It is empty where the device does
// not give it
static void windows_pad_named(const char *path, char *name)
{
    name[0] = '\0';
    const HANDLE file = CreateFileA(path, 0u, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0u, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        return;
    }
    wchar_t product[GUI_GAMEPAD_NAME_BYTES] = {0};
    if (HidD_GetProductString(file, product, (ULONG)sizeof(product) - (ULONG)sizeof(wchar_t)))
    {
        const int wrote = WideCharToMultiByte(CP_UTF8, 0u, product, -1, name, (int)GUI_GAMEPAD_NAME_BYTES, NULL, NULL);
        name[(wrote > 0) ? (wrote - 1) : 0] = '\0';
    }
    CloseHandle(file);
}

// The device `device` joined where it is a pad of the HID that XInput does not read
static void windows_pad_joined(HANDLE device)
{
    GuiGamepads *const pads = &s_pads.pads;
    if (EMBED_CALL(gui_gamepads.found, GuiGamepadsCfg, .pads = pads, .handle = (uintptr_t)device) != GUI_GAMEPADS)
    {
        return;
    }
    RID_DEVICE_INFO info;
    UINT bytes = sizeof(info);
    info.cbSize = sizeof(info);
    if ((GetRawInputDeviceInfoA(device, RIDI_DEVICEINFO, &info, &bytes) == (UINT)-1) || (info.dwType != RIM_TYPEHID) ||
        (info.hid.usUsagePage != GUI_GAMEPAD_PAGE_DESKTOP) || ((info.hid.usUsage != 4u) && (info.hid.usUsage != 5u)))
    {
        return;
    }
    char path[WINDOWS_PAD_NAME_BYTES] = {0};
    UINT path_bytes = WINDOWS_PAD_NAME_BYTES - 1u;
    UINT parsed_bytes = 0u;
    if ((GetRawInputDeviceInfoA(device, RIDI_DEVICENAME, path, &path_bytes) == (UINT)-1) ||
        EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = path, .cap = WINDOWS_PAD_NAME_BYTES, .other = "IG_",
                   .other_len = 3u) ||
        (GetRawInputDeviceInfoA(device, RIDI_PREPARSEDDATA, NULL, &parsed_bytes) == (UINT)-1) || (parsed_bytes == 0u) ||
        (parsed_bytes > WINDOWS_PAD_PARSED_BYTES))
    {
        return;
    }
    WindowsPadDevice *const staged = &s_pads.staged;
    if (GetRawInputDeviceInfoA(device, RIDI_PREPARSEDDATA, staged->parsed, &parsed_bytes) == (UINT)-1)
    {
        return;
    }
    windows_pad_laid(staged);
    char name[GUI_GAMEPAD_NAME_BYTES];
    windows_pad_named(path, name);
    // the vendor, the product and the version of the HID are 16 bits each
    const unsigned int pad = EMBED_CALL(gui_gamepads.joined, GuiGamepadsCfg, .pads = pads, .handle = (uintptr_t)device,
                                        .vendor = (unsigned int)info.hid.dwVendorId & 0xffffu,
                                        .product = (unsigned int)info.hid.dwProductId & 0xffffu,
                                        .version = (unsigned int)info.hid.dwVersionNumber & 0xffffu, .name = name);
    if (pad < GUI_GAMEPADS)
    {
        s_pads.devices[pad] = *staged;
    }
}

// The state of XInput of `user` put in the raw state of its pad, in the order of the fallback mapping
static void windows_xinput_put(const XINPUT_STATE *state, unsigned int pad)
{
    GuiGamepadRaw *const raw = &s_pads.pads.slots[pad].raw;
    const WORD buttons = state->Gamepad.wButtons;
    const WORD bits[10] = {XINPUT_GAMEPAD_A,
                           XINPUT_GAMEPAD_B,
                           XINPUT_GAMEPAD_X,
                           XINPUT_GAMEPAD_Y,
                           XINPUT_GAMEPAD_LEFT_SHOULDER,
                           XINPUT_GAMEPAD_RIGHT_SHOULDER,
                           XINPUT_GAMEPAD_BACK,
                           XINPUT_GAMEPAD_START,
                           XINPUT_GAMEPAD_LEFT_THUMB,
                           XINPUT_GAMEPAD_RIGHT_THUMB};
    raw->buttons = 0u;
    for (unsigned int at = 0u; at < 10u; at += 1u)
    {
        raw->buttons |= ((buttons & bits[at]) != 0u) ? (1ULL << at) : 0u;
    }
    raw->hats[0] = (((buttons & XINPUT_GAMEPAD_DPAD_UP) != 0u) ? GUI_GAMEPAD_HAT_UP : 0u) |
                   (((buttons & XINPUT_GAMEPAD_DPAD_DOWN) != 0u) ? GUI_GAMEPAD_HAT_DOWN : 0u) |
                   (((buttons & XINPUT_GAMEPAD_DPAD_LEFT) != 0u) ? GUI_GAMEPAD_HAT_LEFT : 0u) |
                   (((buttons & XINPUT_GAMEPAD_DPAD_RIGHT) != 0u) ? GUI_GAMEPAD_HAT_RIGHT : 0u);
    // XInput gives a stick up where positive, and the standard pad down where positive
    raw->axes[0] = state->Gamepad.sThumbLX;
    raw->axes[1] = -1 - state->Gamepad.sThumbLY;
    raw->axes[2] = (((int)state->Gamepad.bLeftTrigger * 65535) / 255) - 32768;
    raw->axes[3] = state->Gamepad.sThumbRX;
    raw->axes[4] = -1 - state->Gamepad.sThumbRY;
    raw->axes[5] = (((int)state->Gamepad.bRightTrigger * 65535) / 255) - 32768;
    EMBED_CALL(gui_gamepads.raw_given, GuiGamepadsCfg, .pads = &s_pads.pads, .pad = pad);
}

// Each user of XInput with no pad read once, and a pad joined for each that has one. A read of a user with no pad is
// slow. Only a change of the devices asks for it
static void windows_xinput_scanned(void)
{
    for (unsigned int user = 0u; user < WINDOWS_XINPUT_USERS; user += 1u)
    {
        XINPUT_STATE state;
        if ((s_pads.xinput_read == NULL) || (s_pads.connected[user] == 1u) ||
            (s_pads.xinput_read(user, &state) != ERROR_SUCCESS))
        {
            continue;
        }
        const unsigned int pad =
            EMBED_CALL(gui_gamepads.joined, GuiGamepadsCfg, .pads = &s_pads.pads, .handle = WINDOWS_XINPUT_HANDLE(user),
                       .name = "XInput", .mapping = &s_pads.pads.fallback);
        if (pad < GUI_GAMEPADS)
        {
            s_pads.connected[user] = 1u;
            s_pads.packets[user] = state.dwPacketNumber;
            windows_xinput_put(&state, pad);
        }
    }
}

void windows_pads_polled(const WindowsPadsCfg *args)
{
    (void)args;
    for (unsigned int user = 0u; (user < WINDOWS_XINPUT_USERS) && (s_pads.on == 1); user += 1u)
    {
        XINPUT_STATE state;
        const uintptr_t handle = WINDOWS_XINPUT_HANDLE(user);
        if (s_pads.connected[user] == 0u)
        {
            continue;
        }
        if (s_pads.xinput_read(user, &state) != ERROR_SUCCESS)
        {
            s_pads.connected[user] = 0u;
            EMBED_CALL(gui_gamepads.left, GuiGamepadsCfg, .pads = &s_pads.pads, .handle = handle);
            continue;
        }
        const unsigned int pad = EMBED_CALL(gui_gamepads.found, GuiGamepadsCfg, .pads = &s_pads.pads, .handle = handle);
        if ((pad < GUI_GAMEPADS) && (state.dwPacketNumber != s_pads.packets[user]))
        {
            s_pads.packets[user] = state.dwPacketNumber;
            windows_xinput_put(&state, pad);
        }
    }
}

// Each report of `hid` read through the controls of the pad `pad`: the buttons down, then each axis and each hat
static void windows_pad_reports(const RAWHID *hid, unsigned int available, unsigned int pad)
{
    const WindowsPadDevice *const device = &s_pads.devices[pad];
    const PHIDP_PREPARSED_DATA parsed = (PHIDP_PREPARSED_DATA)device->parsed;
    GuiGamepadRaw *const raw = &s_pads.pads.slots[pad].raw;
    const unsigned long long whole = (unsigned long long)hid->dwSizeHid * hid->dwCount;
    if ((hid->dwSizeHid == 0u) || (whole > available))
    {
        return;
    }
    for (DWORD report = 0u; report < hid->dwCount; report += 1u)
    {
        const PCHAR bytes = (PCHAR)hid->bRawData + ((size_t)report * hid->dwSizeHid);
        USAGE_AND_PAGE down[GUI_GAMEPAD_RAW_BUTTONS];
        ULONG down_count = GUI_GAMEPAD_RAW_BUTTONS;
        raw->buttons = 0u;
        down_count =
            (HidP_GetUsagesEx(HidP_Input, 0u, down, &down_count, parsed, bytes, hid->dwSizeHid) == HIDP_STATUS_SUCCESS)
                ? down_count
                : 0u;
        for (ULONG at = 0u; at < down_count; at += 1u)
        {
            const GuiGamepadElement *const element =
                EMBED_CALL(gui_gamepads.element_found, GuiGamepadsCfg, .elements_read = device->elements,
                           .count = device->count, .page = down[at].UsagePage, .usage = down[at].Usage);
            if (element != NULL)
            {
                EMBED_CALL(gui_gamepads.element_put, GuiGamepadsCfg, .element = element, .raw = raw, .value = 1);
            }
        }
        for (unsigned int at = 0u; at < device->count; at += 1u)
        {
            const GuiGamepadElement *const element = &device->elements[at];
            ULONG value = 0u;
            // the page and the usage of the HID are 16 bits each
            if (((element->kind == GUI_GAMEPAD_AXIS) || (element->kind == GUI_GAMEPAD_HAT)) &&
                (HidP_GetUsageValue(HidP_Input, (USAGE)element->page, 0u, (USAGE)element->usage, &value, parsed, bytes,
                                    hid->dwSizeHid) == HIDP_STATUS_SUCCESS))
            {
                // the value holds `bits` bits, and element_put takes the sign of a value below 0 from its top bit
                EMBED_CALL(gui_gamepads.element_put, GuiGamepadsCfg, .element = element, .raw = raw,
                           .value = (int)value);
            }
        }
    }
    EMBED_CALL(gui_gamepads.raw_given, GuiGamepadsCfg, .pads = &s_pads.pads, .pad = pad);
}

int windows_pads_read(const WindowsPadsCfg *args)
{
    RAWINPUTHEADER header;
    UINT bytes = sizeof(header);
    if ((GetRawInputData(args->raw, RID_HEADER, &header, &bytes, sizeof(RAWINPUTHEADER)) == (UINT)-1) ||
        (header.dwType != RIM_TYPEHID))
    {
        return 0;
    }
    union {
        RAWINPUT input;
        unsigned char bytes[WINDOWS_PAD_INPUT_BYTES];
    } read;
    bytes = 0u;
    if ((s_pads.on == 0) || (GetRawInputData(args->raw, RID_INPUT, NULL, &bytes, sizeof(RAWINPUTHEADER)) != 0u) ||
        (bytes > WINDOWS_PAD_INPUT_BYTES) ||
        (GetRawInputData(args->raw, RID_INPUT, &read.input, &bytes, sizeof(RAWINPUTHEADER)) == (UINT)-1))
    {
        return 1;
    }
    unsigned int pad =
        EMBED_CALL(gui_gamepads.found, GuiGamepadsCfg, .pads = &s_pads.pads, .handle = (uintptr_t)header.hDevice);
    if (pad == GUI_GAMEPADS)
    {
        windows_pad_joined(header.hDevice);
        pad = EMBED_CALL(gui_gamepads.found, GuiGamepadsCfg, .pads = &s_pads.pads, .handle = (uintptr_t)header.hDevice);
    }
    const unsigned int head = (unsigned int)((const unsigned char *)read.input.data.hid.bRawData - read.bytes);
    if ((pad < GUI_GAMEPADS) && (bytes >= head))
    {
        windows_pad_reports(&read.input.data.hid, bytes - head, pad);
    }
    return 1;
}

void windows_pads_changed(const WindowsPadsCfg *args)
{
    if (s_pads.on == 0)
    {
        return;
    }
    if (args->change == GIDC_ARRIVAL)
    {
        windows_pad_joined(args->device);
        windows_xinput_scanned();
        return;
    }
    EMBED_CALL(gui_gamepads.left, GuiGamepadsCfg, .pads = &s_pads.pads, .handle = (uintptr_t)args->device);
}

// Each device of raw input that is there now, joined where it is a pad. The count comes first, then a cell at that
// count, then the list
static void windows_pads_listed(const CellOwner *owner)
{
    UINT count = 0u;
    if ((GetRawInputDeviceList(NULL, &count, sizeof(RAWINPUTDEVICELIST)) == (UINT)-1) || (count == 0u))
    {
        return;
    }
    RAWINPUTDEVICELIST *const list = (RAWINPUTDEVICELIST *)g_platform_guard->temporary_buf_alloc(
        (unsigned long long)count * sizeof(RAWINPUTDEVICELIST), owner);
    if (list == NULL)
    {
        return;
    }
    const UINT listed = GetRawInputDeviceList(list, &count, sizeof(RAWINPUTDEVICELIST));
    for (UINT at = 0u; (listed != (UINT)-1) && (at < listed); at += 1u)
    {
        if (list[at].dwType == RIM_TYPEHID)
        {
            windows_pad_joined(list[at].hDevice);
        }
    }
    g_platform_guard->buf_release(list, owner);
}

int windows_pads_on(const WindowsPadsCfg *args)
{
    if (s_pads.on == 1)
    {
        return s_pads.window == args->window;
    }
    const GuiSystemPadsCfg *const given = args->pads;
    if (EMBED_CALL(gui_gamepads.begun, GuiGamepadsCfg, .pads = &s_pads.pads, .platform = "Windows",
                   .mappings = given->mappings, .mappings_count = given->mappings_count, .each = args->each,
                   .context = args->context, .owner = given->owner) != GUI_GAMEPAD_READ)
    {
        return 0;
    }
    RAWINPUTDEVICE devices[2] = {{GUI_GAMEPAD_PAGE_DESKTOP, 4u, RIDEV_DEVNOTIFY, args->window},
                                 {GUI_GAMEPAD_PAGE_DESKTOP, 5u, RIDEV_DEVNOTIFY, args->window}};
    if (!RegisterRawInputDevices(devices, 2u, sizeof(devices[0])))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_pads.connected, .val = 0, .bytes = sizeof(s_pads.connected));
    // The library stays loaded for the life of the program, as each window that reads pads reads it again
    const HMODULE xinput = LoadLibraryW(L"XInput1_4.dll");
    s_pads.xinput_read = (xinput != NULL) ? (WindowsXInputRead)(void *)GetProcAddress(xinput, "XInputGetState") : NULL;
    s_pads.on = 1;
    s_pads.window = args->window;
    (void)SetTimer(args->window, WINDOWS_PADS_TIMER, WINDOWS_PADS_TIMER_MS, NULL);
    windows_pads_listed(given->owner);
    windows_xinput_scanned();
    return 1;
}

void windows_pads_off(const WindowsPadsCfg *args)
{
    if ((s_pads.on == 0) || (s_pads.window != args->window))
    {
        return;
    }
    RAWINPUTDEVICE devices[2] = {{GUI_GAMEPAD_PAGE_DESKTOP, 4u, RIDEV_REMOVE, NULL},
                                 {GUI_GAMEPAD_PAGE_DESKTOP, 5u, RIDEV_REMOVE, NULL}};
    (void)RegisterRawInputDevices(devices, 2u, sizeof(devices[0]));
    (void)KillTimer(args->window, WINDOWS_PADS_TIMER);
    for (unsigned int pad = 0u; pad < GUI_GAMEPADS; pad += 1u)
    {
        if (s_pads.pads.slots[pad].joined == 1u)
        {
            EMBED_CALL(gui_gamepads.left, GuiGamepadsCfg, .pads = &s_pads.pads,
                       .handle = s_pads.pads.slots[pad].handle);
        }
    }
    s_pads.on = 0;
    s_pads.window = NULL;
}
#endif
