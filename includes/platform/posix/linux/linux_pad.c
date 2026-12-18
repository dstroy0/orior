// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_pad.c: the pads of Linux (linux_pad.h). Each device eventN under /dev/input that has BTN_SOUTH is a pad. Its
// bits and its ranges come once, at its join, through the ioctls of evdev, and gamepad_evdev.c lays them out. An
// inotify on the folder gives each device made, given its rights, or gone. The thread of the window owns every record
// here, and no other thread reads them
#if defined(__linux__)
#include "linux_pad.h"
#include "../../../window/gamepad.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The ioctls of evdev that read a device, as input.h of Linux makes them: a read of `size_` bytes, type 'E', number
// `number_`
#define LINUX_PAD_READ(number_, size_)                                                                                 \
    ((2UL << 30u) | ((unsigned long)(size_) << 16u) | ((unsigned long)'E' << 8u) | (unsigned long)(number_))
#define LINUX_PAD_ID LINUX_PAD_READ(0x02u, 8u)
#define LINUX_PAD_NAME(size_) LINUX_PAD_READ(0x06u, (size_))
#define LINUX_PAD_KEY_STATE(size_) LINUX_PAD_READ(0x18u, (size_))
#define LINUX_PAD_BITS(type_, size_) LINUX_PAD_READ(0x20u + (type_), (size_))
#define LINUX_PAD_ABSOLUTE(code_) LINUX_PAD_READ(0x40u + (code_), 24u)
#define LINUX_PAD_EV_KEY 0x01u
#define LINUX_PAD_EV_ABSOLUTE 0x03u
// the folder of the devices, the bytes of a path in it at most, and the events of evdev that one read takes at most
#define LINUX_PAD_FOLDER "/dev/input"
#define LINUX_PAD_PATH_BYTES 64u
#define LINUX_PAD_READ_EVENTS 64u

// A device in its pad: its descriptor, -1 where none, and its order
typedef struct
{
    int descriptor;
    GuiGamepadEvdev evdev;
} LinuxPadDevice;

// The pads: 1 where the window reads them, the inotify on the folder, the pads of the system, and a device for each
// pad. Then the order of a device before its join, and the folder that a scan reads
typedef struct
{
    int on;
    int notify;
    GuiGamepads pads;
    LinuxPadDevice devices[GUI_GAMEPADS];
    GuiGamepadEvdev staged;
    KernelFolder folder;
} LinuxPads;
static LinuxPads s_pads;

// the number N of the device `eventN` named by the terminated `name`, or 0 where the name is of no such device
static unsigned int linux_pad_number(const char *name)
{
    if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = name, .cap = LINUX_PAD_PATH_BYTES, .other = "event",
                    .other_len = 5u))
    {
        return 0u;
    }
    const char *end = name + 5;
    const embed_word number = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = name + 5, .end = &end, .base = 10u);
    // a device's number is far below the top of an unsigned int, and the handle of number N is N + 1
    return ((end != (name + 5)) && (*end == '\0') && (number < 0xffffu)) ? (unsigned int)number + 1u : 0u;
}

// The state of the device `descriptor` now, put in `raw` as events: each key down and the value of each axis and hat
static void linux_pad_state_read(int descriptor, const GuiGamepadEvdev *evdev, GuiGamepadRaw *raw)
{
    unsigned char keys[GUI_GAMEPAD_EVDEV_KEY_BYTES] = {0};
    unsigned char events[(GUI_GAMEPAD_RAW_BUTTONS + GUI_GAMEPAD_EVDEV_ABSOLUTES) * GUI_GAMEPAD_EVDEV_EVENT_BYTES];
    unsigned int count = 0u;
    const unsigned int time_bytes = (unsigned int)(2u * sizeof(void *));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = events, .val = 0, .bytes = sizeof(events));
    *raw = (GuiGamepadRaw){0};
    (void)kernel_ioctl(descriptor, LINUX_PAD_KEY_STATE(sizeof(keys)), keys);
    for (unsigned int code = 0u; (code < GUI_GAMEPAD_EVDEV_KEYS) && (count < GUI_GAMEPAD_RAW_BUTTONS); code += 1u)
    {
        if ((evdev->keys[code] != 0u) && (((keys[code / 8u] >> (code % 8u)) & 1u) == 1u))
        {
            const unsigned short type = LINUX_PAD_EV_KEY;
            const unsigned short key = (unsigned short)code;
            const int value = 1;
            unsigned char *const event = events + ((size_t)count * GUI_GAMEPAD_EVDEV_EVENT_BYTES) + time_bytes;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = event, .src = &type, .bytes = 2u);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = event + 2, .src = &key, .bytes = 2u);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = event + 4, .src = &value, .bytes = 4u);
            count += 1u;
        }
    }
    for (unsigned int code = 0u; code < GUI_GAMEPAD_EVDEV_ABSOLUTES; code += 1u)
    {
        int facts[6] = {0};
        if ((evdev->absolute_kinds[code] != GUI_GAMEPAD_NONE) &&
            (kernel_ioctl(descriptor, LINUX_PAD_ABSOLUTE(code), facts) == 0))
        {
            const unsigned short type = LINUX_PAD_EV_ABSOLUTE;
            const unsigned short axis = (unsigned short)code;
            unsigned char *const event = events + ((size_t)count * GUI_GAMEPAD_EVDEV_EVENT_BYTES) + time_bytes;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = event, .src = &type, .bytes = 2u);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = event + 2, .src = &axis, .bytes = 2u);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = event + 4, .src = &facts[0], .bytes = 4u);
            count += 1u;
        }
    }
    (void)EMBED_CALL(gui_gamepad_evdev.read, GuiGamepadEvdevCfg, .evdev_read = evdev, .bytes = events,
                     .size = count * (unsigned int)GUI_GAMEPAD_EVDEV_EVENT_BYTES, .raw = raw);
}

// The device of the terminated `name` in the folder joined where it is a pad that is not yet joined
static void linux_pad_joined(const char *name)
{
    const unsigned int handle = linux_pad_number(name);
    if ((handle == 0u) ||
        (EMBED_CALL(gui_gamepads.found, GuiGamepadsCfg, .pads = &s_pads.pads, .handle = handle) != GUI_GAMEPADS))
    {
        return;
    }
    char path[LINUX_PAD_PATH_BYTES] = LINUX_PAD_FOLDER "/";
    const size_t folder = sizeof(LINUX_PAD_FOLDER);
    const size_t length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = LINUX_PAD_PATH_BYTES - folder - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path + folder, .src = name, .bytes = length);
    const int descriptor = kernel_open(path, KERNEL_O_RDONLY | KERNEL_O_NONBLOCK | KERNEL_O_CLOEXEC, 0);
    if (descriptor < 0)
    {
        return;
    }
    unsigned char keys[GUI_GAMEPAD_EVDEV_KEY_BYTES] = {0};
    unsigned char absolutes[GUI_GAMEPAD_EVDEV_ABSOLUTE_BYTES] = {0};
    int least[GUI_GAMEPAD_EVDEV_ABSOLUTES] = {0};
    int most[GUI_GAMEPAD_EVDEV_ABSOLUTES] = {0};
    unsigned short id[4] = {0};
    char device_name[GUI_GAMEPAD_NAME_BYTES] = {0};
    const int known =
        (kernel_ioctl(descriptor, LINUX_PAD_BITS(LINUX_PAD_EV_KEY, sizeof(keys)), keys) >= 0) &&
        (kernel_ioctl(descriptor, LINUX_PAD_BITS(LINUX_PAD_EV_ABSOLUTE, sizeof(absolutes)), absolutes) >= 0) &&
        (kernel_ioctl(descriptor, LINUX_PAD_ID, id) >= 0);
    (void)kernel_ioctl(descriptor, LINUX_PAD_NAME(sizeof(device_name) - 1u), device_name);
    for (unsigned int code = 0u; code < GUI_GAMEPAD_EVDEV_ABSOLUTES; code += 1u)
    {
        int facts[6] = {0};
        if ((((absolutes[code / 8u] >> (code % 8u)) & 1u) == 1u) &&
            (kernel_ioctl(descriptor, LINUX_PAD_ABSOLUTE(code), facts) == 0))
        {
            least[code] = facts[1];
            most[code] = facts[2];
        }
    }
    GuiGamepadMapping made;
    if (!known || (EMBED_CALL(gui_gamepad_evdev.laid, GuiGamepadEvdevCfg, .evdev = &s_pads.staged, .key_bits = keys,
                              .absolute_bits = absolutes, .least = least, .most = most, .vendor = id[1],
                              .mapping_out = &made) == 0u))
    {
        (void)kernel_close(descriptor);
        return;
    }
    const unsigned int pad =
        EMBED_CALL(gui_gamepads.joined, GuiGamepadsCfg, .pads = &s_pads.pads, .handle = handle, .vendor = id[1],
                   .product = id[2], .version = id[3], .name = device_name, .mapping = &made);
    if (pad == GUI_GAMEPADS)
    {
        (void)kernel_close(descriptor);
        return;
    }
    s_pads.devices[pad].descriptor = descriptor;
    s_pads.devices[pad].evdev = s_pads.staged;
    linux_pad_state_read(descriptor, &s_pads.devices[pad].evdev, &s_pads.pads.slots[pad].raw);
    EMBED_CALL(gui_gamepads.raw_given, GuiGamepadsCfg, .pads = &s_pads.pads, .pad = pad);
}

// the pad `pad` gone: its descriptor closes, and it goes on as a pad gone
static void linux_pad_left(unsigned int pad)
{
    (void)kernel_close(s_pads.devices[pad].descriptor);
    s_pads.devices[pad].descriptor = -1;
    EMBED_CALL(gui_gamepads.left, GuiGamepadsCfg, .pads = &s_pads.pads, .handle = s_pads.pads.slots[pad].handle);
}

// each device of the folder joined where it is a pad
static void linux_pads_scanned(void)
{
    if (kernel_folder_opened(LINUX_PAD_FOLDER, &s_pads.folder) != 0)
    {
        return;
    }
    for (const KernelEntry *entry = kernel_folder_next(&s_pads.folder); entry != NULL;
         entry = kernel_folder_next(&s_pads.folder))
    {
        linux_pad_joined(entry->d_name);
    }
    kernel_folder_closed(&s_pads.folder);
}

// The events of the pad `pad` read to the end, its raw state given at the end of each report. Events lost ask for a
// read of its whole state
static void linux_pad_events(unsigned int pad)
{
    unsigned char events[LINUX_PAD_READ_EVENTS * GUI_GAMEPAD_EVDEV_EVENT_BYTES];
    const LinuxPadDevice *const device = &s_pads.devices[pad];
    GuiGamepadRaw *const raw = &s_pads.pads.slots[pad].raw;
    kernel_ssize got = kernel_read(device->descriptor, events, sizeof(events));
    unsigned int answer = GUI_GAMEPAD_EVDEV_NOTHING;
    while (got > 0)
    {
        // a read is at most the bytes of the events, inside an unsigned int
        const unsigned int read = EMBED_CALL(gui_gamepad_evdev.read, GuiGamepadEvdevCfg, .evdev_read = &device->evdev,
                                             .bytes = events, .size = (unsigned int)got, .raw = raw);
        answer = (read == GUI_GAMEPAD_EVDEV_DROPPED) ? read : ((answer == GUI_GAMEPAD_EVDEV_NOTHING) ? read : answer);
        got = kernel_read(device->descriptor, events, sizeof(events));
    }
    if (answer == GUI_GAMEPAD_EVDEV_DROPPED)
    {
        linux_pad_state_read(device->descriptor, &device->evdev, raw);
    }
    if (answer != GUI_GAMEPAD_EVDEV_NOTHING)
    {
        EMBED_CALL(gui_gamepads.raw_given, GuiGamepadsCfg, .pads = &s_pads.pads, .pad = pad);
    }
}

// The notices of the inotify read: a device made or given its rights joins, and a device gone leaves. A queue that
// overflowed asks for a scan of the folder
static void linux_pads_noticed(void)
{
    _Alignas(KernelNotice) unsigned char notices[4096];
    kernel_ssize got = kernel_read(s_pads.notify, notices, sizeof(notices));
    while (got > 0)
    {
        size_t at = 0u;
        while ((at + sizeof(KernelNotice)) <= (size_t)got)
        {
            const KernelNotice *const notice = (const KernelNotice *)(void *)(notices + at);
            const unsigned int handle = (notice->len > 0u) ? linux_pad_number(notice->name) : 0u;
            const unsigned int pad =
                EMBED_CALL(gui_gamepads.found, GuiGamepadsCfg, .pads = &s_pads.pads, .handle = handle);
            if ((notice->events & KERNEL_IN_Q_OVERFLOW) != 0u)
            {
                linux_pads_scanned();
            }
            else if (((notice->events & KERNEL_IN_DELETE) != 0u) && (pad < GUI_GAMEPADS))
            {
                linux_pad_left(pad);
            }
            else if ((notice->events & (KERNEL_IN_CREATE | KERNEL_IN_ATTRIB)) != 0u)
            {
                linux_pad_joined(notice->name);
            }
            at += sizeof(KernelNotice) + notice->len;
        }
        got = kernel_read(s_pads.notify, notices, sizeof(notices));
    }
}

int linux_pads_on(const LinuxPadsCfg *args)
{
    if (s_pads.on == 1)
    {
        return 1;
    }
    const GuiSystemPadsCfg *const given = args->pads;
    if (EMBED_CALL(gui_gamepads.begun, GuiGamepadsCfg, .pads = &s_pads.pads, .platform = "Linux",
                   .mappings = given->mappings, .mappings_count = given->mappings_count, .each = args->each,
                   .context = args->context, .owner = given->owner) != GUI_GAMEPAD_READ)
    {
        return 0;
    }
    for (unsigned int pad = 0u; pad < GUI_GAMEPADS; pad += 1u)
    {
        s_pads.devices[pad].descriptor = -1;
    }
    // a system with no inotify still reads the pads there at the start
    s_pads.notify = kernel_inotify_init1(KERNEL_IN_CLOEXEC | KERNEL_IN_NONBLOCK);
    if ((s_pads.notify >= 0) &&
        (kernel_inotify_add_watch(s_pads.notify, LINUX_PAD_FOLDER,
                                  KERNEL_IN_CREATE | KERNEL_IN_ATTRIB | KERNEL_IN_DELETE | KERNEL_IN_ONLYDIR) < 0))
    {
        (void)kernel_close(s_pads.notify);
        s_pads.notify = -1;
    }
    s_pads.on = 1;
    linux_pads_scanned();
    return 1;
}

void linux_pads_off(const LinuxPadsCfg *args)
{
    if ((s_pads.on == 0) || (s_pads.pads.context != args->context))
    {
        return;
    }
    for (unsigned int pad = 0u; pad < GUI_GAMEPADS; pad += 1u)
    {
        if (s_pads.pads.slots[pad].joined == 1u)
        {
            linux_pad_left(pad);
        }
    }
    if (s_pads.notify >= 0)
    {
        (void)kernel_close(s_pads.notify);
    }
    s_pads.notify = -1;
    s_pads.on = 0;
}

unsigned int linux_pads_waits(const LinuxPadsCfg *args)
{
    unsigned int count = 0u;
    if ((s_pads.on == 1) && (s_pads.notify >= 0))
    {
        args->waits[count] = (KernelWait){s_pads.notify, KERNEL_POLLIN, 0};
        count += 1u;
    }
    for (unsigned int pad = 0u; (pad < GUI_GAMEPADS) && (s_pads.on == 1); pad += 1u)
    {
        if (s_pads.pads.slots[pad].joined == 1u)
        {
            args->waits[count] = (KernelWait){s_pads.devices[pad].descriptor, KERNEL_POLLIN, 0};
            count += 1u;
        }
    }
    return count;
}

void linux_pads_ready(const LinuxPadsCfg *args)
{
    for (unsigned int at = 0u; (at < args->count) && (s_pads.on == 1); at += 1u)
    {
        const KernelWait *const wait = &args->waits_read[at];
        if (wait->revents == 0)
        {
            continue;
        }
        if (wait->fd == s_pads.notify)
        {
            linux_pads_noticed();
            continue;
        }
        for (unsigned int pad = 0u; pad < GUI_GAMEPADS; pad += 1u)
        {
            if ((s_pads.pads.slots[pad].joined == 0u) || (s_pads.devices[pad].descriptor != wait->fd))
            {
                continue;
            }
            // a device pulled out gives an error or a hang up, and leaves
            if ((wait->revents & (KERNEL_POLLERR | KERNEL_POLLHUP | KERNEL_POLLNVAL)) != 0)
            {
                linux_pad_left(pad);
            }
            else
            {
                linux_pad_events(pad);
            }
        }
    }
}
#endif
