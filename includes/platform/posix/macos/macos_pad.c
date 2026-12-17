// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// macos_pad.c: the pads of macOS (macos_pad.h). An IOHIDManager matches the joysticks, the game pads and the
// controllers of many axes of page 1. Its calls come on the main run loop, which the window's thread runs. A device's
// controls come once, at its join, and gamepad_devices.c lays them out in the order of SDL. Each value that changes
// finds its control by a binary search of its page and its usage. The main thread owns every record here, and no other
// thread reads them
#if defined(__APPLE__)
#include "macos_pad.h"
#include "../../../window/gamepad.h"
#include "memoria_operor/memoria_operor.h"
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hid/IOHIDKeys.h>
#include <IOKit/hid/IOHIDManager.h>

// the usages of page 1 that a manager matches: a joystick, a game pad and a controller of many axes
#define MACOS_PAD_USAGES 3u
static const int s_usages[MACOS_PAD_USAGES] = {0x04, 0x05, 0x08};

// A device in its pad: its controls in their order, each with its element, which the record holds a retain of
typedef struct
{
    unsigned int count;
    GuiGamepadElement elements[GUI_GAMEPAD_ELEMENTS];
} MacosPadDevice;

// The pads: 1 where the window reads them, the manager, the pads of the system, and a device for each pad. Then the
// controls of a device before its join
typedef struct
{
    int on;
    IOHIDManagerRef manager;
    GuiGamepads pads;
    MacosPadDevice devices[GUI_GAMEPADS];
    MacosPadDevice staged;
} MacosPads;
static MacosPads s_pads;

// the number of the property `key` of `device`, 0 where it has none
static unsigned int macos_pad_number(IOHIDDeviceRef device, CFStringRef key)
{
    const CFTypeRef property = IOHIDDeviceGetProperty(device, key);
    int number = 0;
    if ((property != NULL) && (CFGetTypeID(property) == CFNumberGetTypeID()))
    {
        (void)CFNumberGetValue((CFNumberRef)property, kCFNumberIntType, &number);
    }
    // the vendor, the product and the version of the HID are 16 bits each
    return (unsigned int)number & 0xffffu;
}

// each element of `elements` let go
static void macos_pad_released(MacosPadDevice *device)
{
    for (unsigned int at = 0u; at < device->count; at += 1u)
    {
        CFRelease((CFTypeRef)device->elements[at].handle);
    }
    device->count = 0u;
}

// The controls of `device` that are input, each with a retain of its element, laid in the order of SDL
static void macos_pad_laid(IOHIDDeviceRef device, MacosPadDevice *staged)
{
    staged->count = 0u;
    const CFArrayRef elements = IOHIDDeviceCopyMatchingElements(device, NULL, kIOHIDOptionsTypeNone);
    if (elements == NULL)
    {
        return;
    }
    const CFIndex count = CFArrayGetCount(elements);
    for (CFIndex at = 0; (at < count) && (staged->count < GUI_GAMEPAD_ELEMENTS); at += 1)
    {
        const IOHIDElementRef element = (IOHIDElementRef)CFArrayGetValueAtIndex(elements, at);
        const IOHIDElementType type = IOHIDElementGetType(element);
        if ((type != kIOHIDElementTypeInput_Misc) && (type != kIOHIDElementTypeInput_Button) &&
            (type != kIOHIDElementTypeInput_Axis))
        {
            continue;
        }
        CFRetain(element);
        // the logical range and the size of a report of the HID fit in an int and an unsigned int
        staged->elements[staged->count] = (GuiGamepadElement){
            .handle = (void *)element,
            .page = IOHIDElementGetUsagePage(element),
            .usage = IOHIDElementGetUsage(element),
            .least = (int)IOHIDElementGetLogicalMin(element),
            .most = (int)IOHIDElementGetLogicalMax(element),
            .bits = (unsigned int)IOHIDElementGetReportSize(element),
        };
        staged->count += 1u;
    }
    CFRelease(elements);
    (void)EMBED_CALL(gui_gamepads.laid, GuiGamepadsCfg, .elements = staged->elements, .count = staged->count);
}

// A value that changed on a pad: its control found by its page and its usage, put in the raw state, and given
static void macos_pad_value(void *context, IOReturn result, void *sender, IOHIDValueRef value)
{
    (void)context;
    (void)result;
    const unsigned int pad =
        EMBED_CALL(gui_gamepads.found, GuiGamepadsCfg, .pads = &s_pads.pads, .handle = (uintptr_t)sender);
    if ((s_pads.on == 0) || (pad == GUI_GAMEPADS))
    {
        return;
    }
    const IOHIDElementRef element = IOHIDValueGetElement(value);
    const MacosPadDevice *const device = &s_pads.devices[pad];
    const GuiGamepadElement *const found = EMBED_CALL(
        gui_gamepads.element_found, GuiGamepadsCfg, .elements_read = device->elements, .count = device->count,
        .page = IOHIDElementGetUsagePage(element), .usage = IOHIDElementGetUsage(element));
    if ((found == NULL) || (found->kind == GUI_GAMEPAD_NONE))
    {
        return;
    }
    // the value holds `bits` bits, and element_put takes the sign of a value below 0 from its top bit
    EMBED_CALL(gui_gamepads.element_put, GuiGamepadsCfg, .element = found, .raw = &s_pads.pads.slots[pad].raw,
               .value = (int)IOHIDValueGetIntegerValue(value));
    EMBED_CALL(gui_gamepads.raw_given, GuiGamepadsCfg, .pads = &s_pads.pads, .pad = pad);
}

// A device that the manager matched joined: its vendor, its product, its version and its name, then its controls.
// Its state now goes on, and each value that changes after it comes to macos_pad_value
static void macos_pad_matched(void *context, IOReturn result, void *sender, IOHIDDeviceRef device)
{
    (void)context;
    (void)result;
    (void)sender;
    if ((s_pads.on == 0) || (EMBED_CALL(gui_gamepads.found, GuiGamepadsCfg, .pads = &s_pads.pads,
                                        .handle = (uintptr_t)device) != GUI_GAMEPADS))
    {
        return;
    }
    char name[GUI_GAMEPAD_NAME_BYTES] = {0};
    const CFTypeRef product = IOHIDDeviceGetProperty(device, CFSTR(kIOHIDProductKey));
    if ((product != NULL) && (CFGetTypeID(product) == CFStringGetTypeID()))
    {
        (void)CFStringGetCString((CFStringRef)product, name, (CFIndex)sizeof(name), kCFStringEncodingUTF8);
    }
    macos_pad_laid(device, &s_pads.staged);
    const unsigned int pad =
        EMBED_CALL(gui_gamepads.joined, GuiGamepadsCfg, .pads = &s_pads.pads, .handle = (uintptr_t)device,
                   .vendor = macos_pad_number(device, CFSTR(kIOHIDVendorIDKey)),
                   .product = macos_pad_number(device, CFSTR(kIOHIDProductIDKey)),
                   .version = macos_pad_number(device, CFSTR(kIOHIDVersionNumberKey)), .name = name);
    if (pad == GUI_GAMEPADS)
    {
        macos_pad_released(&s_pads.staged);
        return;
    }
    MacosPadDevice *const joined = &s_pads.devices[pad];
    *joined = s_pads.staged;
    s_pads.staged.count = 0u;
    for (unsigned int at = 0u; at < joined->count; at += 1u)
    {
        IOHIDValueRef value = NULL;
        if ((joined->elements[at].kind != GUI_GAMEPAD_NONE) &&
            (IOHIDDeviceGetValue(device, (IOHIDElementRef)joined->elements[at].handle, &value) == kIOReturnSuccess) &&
            (value != NULL))
        {
            EMBED_CALL(gui_gamepads.element_put, GuiGamepadsCfg, .element = &joined->elements[at],
                       .raw = &s_pads.pads.slots[pad].raw, .value = (int)IOHIDValueGetIntegerValue(value));
        }
    }
    EMBED_CALL(gui_gamepads.raw_given, GuiGamepadsCfg, .pads = &s_pads.pads, .pad = pad);
    IOHIDDeviceRegisterInputValueCallback(device, macos_pad_value, NULL);
}

// a device gone: its elements let go, and its pad goes on as a pad gone
static void macos_pad_removed(void *context, IOReturn result, void *sender, IOHIDDeviceRef device)
{
    (void)context;
    (void)result;
    (void)sender;
    const unsigned int pad =
        EMBED_CALL(gui_gamepads.found, GuiGamepadsCfg, .pads = &s_pads.pads, .handle = (uintptr_t)device);
    if (pad == GUI_GAMEPADS)
    {
        return;
    }
    macos_pad_released(&s_pads.devices[pad]);
    EMBED_CALL(gui_gamepads.left, GuiGamepadsCfg, .pads = &s_pads.pads, .handle = (uintptr_t)device);
}

// The matches of the manager: a dictionary of page 1 and a usage for each usage of a pad. NULL where the system has no
// memory for them
static CFArrayRef macos_pads_matching(void)
{
    CFDictionaryRef matches[MACOS_PAD_USAGES] = {NULL, NULL, NULL};
    const int page = (int)GUI_GAMEPAD_PAGE_DESKTOP;
    const CFNumberRef page_number = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &page);
    unsigned int made = 0u;
    for (unsigned int at = 0u; (at < MACOS_PAD_USAGES) && (page_number != NULL); at += 1u)
    {
        const CFNumberRef usage = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &s_usages[at]);
        const void *keys[2] = {CFSTR(kIOHIDDeviceUsagePageKey), CFSTR(kIOHIDDeviceUsageKey)};
        const void *values[2] = {page_number, usage};
        matches[at] = (usage == NULL)
                          ? NULL
                          : CFDictionaryCreate(kCFAllocatorDefault, keys, values, 2, &kCFTypeDictionaryKeyCallBacks,
                                               &kCFTypeDictionaryValueCallBacks);
        made += (matches[at] != NULL) ? 1u : 0u;
        if (usage != NULL)
        {
            CFRelease(usage);
        }
    }
    const CFArrayRef matching = (made == MACOS_PAD_USAGES)
                                    ? CFArrayCreate(kCFAllocatorDefault, (const void **)matches,
                                                    (CFIndex)MACOS_PAD_USAGES, &kCFTypeArrayCallBacks)
                                    : NULL;
    for (unsigned int at = 0u; at < MACOS_PAD_USAGES; at += 1u)
    {
        if (matches[at] != NULL)
        {
            CFRelease(matches[at]);
        }
    }
    if (page_number != NULL)
    {
        CFRelease(page_number);
    }
    return matching;
}

int macos_pads_on(const MacosPadsCfg *args)
{
    if (s_pads.on == 1)
    {
        return s_pads.pads.context == args->context;
    }
    const GuiSystemPadsCfg *const given = args->pads;
    if (EMBED_CALL(gui_gamepads.begun, GuiGamepadsCfg, .pads = &s_pads.pads, .platform = "Mac OS X",
                   .mappings = given->mappings, .mappings_count = given->mappings_count, .each = args->each,
                   .context = args->context, .owner = given->owner) != GUI_GAMEPAD_READ)
    {
        return 0;
    }
    const IOHIDManagerRef manager = IOHIDManagerCreate(kCFAllocatorDefault, kIOHIDOptionsTypeNone);
    const CFArrayRef matching = macos_pads_matching();
    if ((manager == NULL) || (matching == NULL))
    {
        if (manager != NULL)
        {
            CFRelease(manager);
        }
        if (matching != NULL)
        {
            CFRelease(matching);
        }
        return 0;
    }
    IOHIDManagerSetDeviceMatchingMultiple(manager, matching);
    CFRelease(matching);
    IOHIDManagerRegisterDeviceMatchingCallback(manager, macos_pad_matched, NULL);
    IOHIDManagerRegisterDeviceRemovalCallback(manager, macos_pad_removed, NULL);
    IOHIDManagerScheduleWithRunLoop(manager, CFRunLoopGetMain(), kCFRunLoopCommonModes);
    s_pads.on = 1;
    s_pads.manager = manager;
    if (IOHIDManagerOpen(manager, kIOHIDOptionsTypeNone) != kIOReturnSuccess)
    {
        IOHIDManagerUnscheduleFromRunLoop(manager, CFRunLoopGetMain(), kCFRunLoopCommonModes);
        CFRelease(manager);
        s_pads.on = 0;
        s_pads.manager = NULL;
        return 0;
    }
    return 1;
}

void macos_pads_off(const MacosPadsCfg *args)
{
    if ((s_pads.on == 0) || (s_pads.pads.context != args->context))
    {
        return;
    }
    for (unsigned int pad = 0u; pad < GUI_GAMEPADS; pad += 1u)
    {
        if (s_pads.pads.slots[pad].joined == 1u)
        {
            macos_pad_released(&s_pads.devices[pad]);
            EMBED_CALL(gui_gamepads.left, GuiGamepadsCfg, .pads = &s_pads.pads,
                       .handle = s_pads.pads.slots[pad].handle);
        }
    }
    IOHIDManagerUnscheduleFromRunLoop(s_pads.manager, CFRunLoopGetMain(), kCFRunLoopCommonModes);
    (void)IOHIDManagerClose(s_pads.manager, kIOHIDOptionsTypeNone);
    CFRelease(s_pads.manager);
    s_pads.manager = NULL;
    s_pads.on = 0;
}
#endif
