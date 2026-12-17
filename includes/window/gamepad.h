// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gamepad.h: the pads of a game, on each system. A pad is the standard pad of the W3C Gamepad API, with 17 buttons and
// 4 axes in its order. The body of each system reads a device into its raw state. The raw state holds the buttons,
// the axes and the hats in the order that SDL gives them on that system. A mapping then takes the raw state to the
// standard pad.
//
// A mapping is a line of the gamecontrollerdb of SDL. Its GUID gives the vendor, the product and the version of the
// device, and its fields name the raw control of each standard control. A file of such lines beside a game adds its
// mappings. The read counts the lines first, then fills one cell of the caller, and sorts it once. A find is a binary
// search.
//
// The inputs of a pad go to the window as its other inputs go. They are a button, an axis, a pad joined and a pad
// gone (gamepad.c)
#ifndef GUI_GAMEPAD_H
#define GUI_GAMEPAD_H
#include "embed_dispatch_layout.h"
#include "input_event.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct GuiGamepadCfg GuiGamepadCfg;

// the pads at once, the buttons and the axes of the standard pad, and the value of a control full on
#define GUI_GAMEPADS 8u
#define GUI_GAMEPAD_BUTTONS 17u
#define GUI_GAMEPAD_AXES 4u
#define GUI_GAMEPAD_FULL 32767
// the value at which a button that a trigger or an axis drives is down
#define GUI_GAMEPAD_PRESS (GUI_GAMEPAD_FULL / 8)

// The buttons of the standard pad, in the order of the W3C. First the four of the face, from the bottom round. Then
// the shoulders, the triggers, back and start, and the presses of the sticks. Last the four of the d-pad and home
#define GUI_GAMEPAD_SOUTH 0u
#define GUI_GAMEPAD_EAST 1u
#define GUI_GAMEPAD_WEST 2u
#define GUI_GAMEPAD_NORTH 3u
#define GUI_GAMEPAD_LEFT_SHOULDER 4u
#define GUI_GAMEPAD_RIGHT_SHOULDER 5u
#define GUI_GAMEPAD_LEFT_TRIGGER 6u
#define GUI_GAMEPAD_RIGHT_TRIGGER 7u
#define GUI_GAMEPAD_BACK 8u
#define GUI_GAMEPAD_START 9u
#define GUI_GAMEPAD_LEFT_STICK 10u
#define GUI_GAMEPAD_RIGHT_STICK 11u
#define GUI_GAMEPAD_UP 12u
#define GUI_GAMEPAD_DOWN 13u
#define GUI_GAMEPAD_LEFT 14u
#define GUI_GAMEPAD_RIGHT 15u
#define GUI_GAMEPAD_HOME 16u
// the axes of the standard pad: the left stick across and down, then the right stick across and down
#define GUI_GAMEPAD_LEFT_X 0u
#define GUI_GAMEPAD_LEFT_Y 1u
#define GUI_GAMEPAD_RIGHT_X 2u
#define GUI_GAMEPAD_RIGHT_Y 3u

// the raw controls of a device at most: its buttons, its axes and its hats. Then the bits of a hat, as SDL gives them
#define GUI_GAMEPAD_RAW_BUTTONS 64u
#define GUI_GAMEPAD_RAW_AXES 16u
#define GUI_GAMEPAD_RAW_HATS 4u
#define GUI_GAMEPAD_HAT_UP 1u
#define GUI_GAMEPAD_HAT_RIGHT 2u
#define GUI_GAMEPAD_HAT_DOWN 4u
#define GUI_GAMEPAD_HAT_LEFT 8u

// The raw state of a device: the bit n of `buttons` is 1 where its button n is down. Each axis runs from -32768 to
// 32767, as the body scales it from its own range. Each hat holds the bits of its directions
typedef struct
{
    embed_u64 buttons;
    int axes[GUI_GAMEPAD_RAW_AXES];
    unsigned int hats[GUI_GAMEPAD_RAW_HATS];
} GuiGamepadRaw;

// The state of a standard pad: each button from 0 to GUI_GAMEPAD_FULL, and each axis from -GUI_GAMEPAD_FULL to
// GUI_GAMEPAD_FULL, right and down where positive
typedef struct
{
    int buttons[GUI_GAMEPAD_BUTTONS];
    int axes[GUI_GAMEPAD_AXES];
} GuiGamepadState;

// The kinds of a raw control that a mapping names. Then the parts of an axis that it takes: the whole axis, or the
// half above or below its middle
#define GUI_GAMEPAD_NONE 0u
#define GUI_GAMEPAD_BUTTON 1u
#define GUI_GAMEPAD_AXIS 2u
#define GUI_GAMEPAD_HAT 3u
#define GUI_GAMEPAD_WHOLE 0u
#define GUI_GAMEPAD_ABOVE 1u
#define GUI_GAMEPAD_BELOW 2u

// A raw control of a mapping: its kind and its place. Then the part of an axis, or the bits of a hat. Last, 1 where an
// axis goes the other way
typedef struct
{
    unsigned char kind;
    unsigned char index;
    unsigned char part;
    unsigned char inverted;
} GuiGamepadSource;

// A mapping: the vendor, the product and the version of its device, from its GUID, and its line in its file. Then the
// raw control of each button. An axis has the raw control of its whole in the first place. Where `halves` is 1, the
// first place holds the half below, and the second the half above
typedef struct
{
    unsigned int vendor;
    unsigned int product;
    unsigned int version;
    unsigned int line;
    GuiGamepadSource buttons[GUI_GAMEPAD_BUTTONS];
    GuiGamepadSource axes[GUI_GAMEPAD_AXES][2];
    unsigned char halves[GUI_GAMEPAD_AXES];
} GuiGamepadMapping;

// The answers of a read: the file read whole, a field that the syntax does not hold, and a table with no room. Then a
// line for a system that is not `platform`, which the read of the file passes by. Last, no cell in the pool
#define GUI_GAMEPAD_READ 0u
#define GUI_GAMEPAD_UNKNOWN 1u
#define GUI_GAMEPAD_FULL_TABLE 2u
#define GUI_GAMEPAD_OTHER 3u
#define GUI_GAMEPAD_NO_CELL 4u

// The line of `length` bytes at `text` read as a mapping into `mapping_out`. A line that names a platform other than
// the terminated `platform` is GUI_GAMEPAD_OTHER. A field whose name SDL gives and the standard pad has no place for
// goes by. The answer is GUI_GAMEPAD_READ, GUI_GAMEPAD_UNKNOWN or GUI_GAMEPAD_OTHER
unsigned int gui_gamepad_mapping_read(const GuiGamepadCfg *args);
// The lines of the file of `length` bytes at `text` that can hold a mapping: each line that is not blank and is no
// comment
unsigned int gui_gamepad_mappings_counted(const GuiGamepadCfg *args);
// The mappings of the file into `mappings`, `room` at most, and their count into `count_out`, sorted through a cell
// from `owner`. A line of another platform goes by. A later line of a device takes the place of an earlier one. The
// answer is GUI_GAMEPAD_READ, GUI_GAMEPAD_UNKNOWN at the line in `line_out`, GUI_GAMEPAD_FULL_TABLE or
// GUI_GAMEPAD_NO_CELL
unsigned int gui_gamepad_mappings_read(const GuiGamepadCfg *args);
// The mapping of the device `vendor`, `product` and `version` among the `count` sorted `mappings_read`. A mapping of
// version 0 serves each version that no mapping has, as SDL finds one. NULL where none serves
const GuiGamepadMapping *gui_gamepad_mapping_found(const GuiGamepadCfg *args);
// The button of the standard pad whose name in the mapping of SDL is the `length` bytes at `text`, such as `a` or
// `dpleft`. The answer is the button, or GUI_GAMEPAD_BUTTONS for a name of an axis or of no field
unsigned int gui_gamepad_button_found(const GuiGamepadCfg *args);
// the raw state `raw` taken through `mapping` to the standard pad in `state_out`
void gui_gamepad_mapped(const GuiGamepadCfg *args);
// Each control of the pad `pad` whose value changed from `before` to `state`, given to `each` with `context` as an
// input of a button or of an axis
void gui_gamepad_changed(const GuiGamepadCfg *args);

struct GuiGamepadCfg
{
    const char *text;
    unsigned int length;
    const char *platform;
    GuiGamepadMapping *mapping_out;
    GuiGamepadMapping *mappings;
    const GuiGamepadMapping *mappings_read;
    unsigned int room;
    unsigned int count;
    unsigned int *count_out;
    unsigned int *line_out;
    const CellOwner *owner;
    unsigned int vendor;
    unsigned int product;
    unsigned int version;
    const GuiGamepadMapping *mapping;
    const GuiGamepadRaw *raw;
    GuiGamepadState *state_out;
    const GuiGamepadState *before;
    const GuiGamepadState *state;
    unsigned int pad;
    void (*each)(void *context, const GuiInput *input);
    void *context;
};

typedef struct
{
    unsigned int (*mapping_read)(const GuiGamepadCfg *args);
    unsigned int (*counted)(const GuiGamepadCfg *args);
    unsigned int (*read)(const GuiGamepadCfg *args);
    const GuiGamepadMapping *(*found)(const GuiGamepadCfg *args);
    unsigned int (*button)(const GuiGamepadCfg *args);
    void (*mapped)(const GuiGamepadCfg *args);
    void (*changed)(const GuiGamepadCfg *args);
} GuiGamepadNs;
EMBED_TABLE_LAYOUT(GuiGamepadNs, mapping_read, counted, read, found, button, mapped, changed);
EMBED_TABLE_STORAGE GuiGamepadNs gui_gamepad EMBED_UNUSED = {
    .mapping_read = gui_gamepad_mapping_read,
    .counted = gui_gamepad_mappings_counted,
    .read = gui_gamepad_mappings_read,
    .found = gui_gamepad_mapping_found,
    .button = gui_gamepad_button_found,
    .mapped = gui_gamepad_mapped,
    .changed = gui_gamepad_changed,
};

// The pages and the usages of the HID that a pad reports. The page of the desktop holds the axes from X to the wheel,
// and the hat. The page of a simulation holds the accelerator and the brake. Then the page of the buttons
#define GUI_GAMEPAD_PAGE_DESKTOP 0x01u
#define GUI_GAMEPAD_PAGE_SIMULATION 0x02u
#define GUI_GAMEPAD_PAGE_BUTTON 0x09u
#define GUI_GAMEPAD_USAGE_X 0x30u
#define GUI_GAMEPAD_USAGE_WHEEL 0x38u
#define GUI_GAMEPAD_USAGE_HAT 0x39u
#define GUI_GAMEPAD_USAGE_ACCELERATOR 0xc4u
#define GUI_GAMEPAD_USAGE_BRAKE 0xc5u

// The controls of a device of the HID at most. Then one control: the handle of the system for it, its page and its
// usage, and the least and the most of its value. Last, the bits of its value, and the kind and the place of the raw
// control that the order gives it
#define GUI_GAMEPAD_ELEMENTS 96u
typedef struct
{
    void *handle;
    unsigned int page;
    unsigned int usage;
    int least;
    int most;
    unsigned int bits;
    unsigned int kind;
    unsigned int index;
} GuiGamepadElement;

// The bytes of the name of a device, and a device in its place: 1 where a device is there, and the system's handle
// for it. Then its vendor, its product, its version and its name, the mapping that serves it, and its raw state. Last,
// the state of its standard pad, as its last inputs gave it
#define GUI_GAMEPAD_NAME_BYTES 64u
typedef struct
{
    unsigned int joined;
    uintptr_t handle;
    unsigned int vendor;
    unsigned int product;
    unsigned int version;
    char name[GUI_GAMEPAD_NAME_BYTES];
    GuiGamepadMapping mapping;
    GuiGamepadRaw raw;
    GuiGamepadState state;
} GuiGamepadSlot;

// The mappings that the system holds at most, from its own lines. Then the pads of a system: a place for each pad,
// and the system's mappings sorted. Then the mapping that serves a device that no mapping names. Last, the mappings
// of the program, sorted, and where each input goes, with its context
#define GUI_GAMEPAD_BUILT_IN 16u
typedef struct
{
    GuiGamepadSlot slots[GUI_GAMEPADS];
    GuiGamepadMapping built_in[GUI_GAMEPAD_BUILT_IN];
    unsigned int built_in_count;
    GuiGamepadMapping fallback;
    const GuiGamepadMapping *mappings;
    unsigned int mappings_count;
    void (*each)(void *context, const GuiInput *input);
    void *context;
} GuiGamepads;

typedef struct GuiGamepadsCfg GuiGamepadsCfg;

// The pads of `pads` begun for the system `platform`, as the gamecontrollerdb names it. The call sorts the system's
// own lines through a cell from `owner`, and keeps the `mappings_count` sorted `mappings` of the program. Each input
// goes to `each` with `context`. The answer is GUI_GAMEPAD_READ, or GUI_GAMEPAD_NO_CELL with no pad begun
unsigned int gui_gamepads_begun(const GuiGamepadsCfg *args);
// The device `handle` joined: `vendor`, `product`, `version` and its `name`. The mapping that serves it is the
// program's, then the system's, then `mapping`, then the fallback. The answer is its pad, or GUI_GAMEPADS where no
// pad is free. The pad goes on as an input
unsigned int gui_gamepads_joined(const GuiGamepadsCfg *args);
// the pad of the device `handle`, or GUI_GAMEPADS where none has it
unsigned int gui_gamepads_found(const GuiGamepadsCfg *args);
// The device `handle` gone. Its pad goes on as an input, and its place is free
void gui_gamepads_left(const GuiGamepadsCfg *args);
// The raw state of the pad `pad` taken through its mapping. Each control that changed goes on as an input
void gui_gamepads_raw_given(const GuiGamepadsCfg *args);
// The `count` controls at `elements` put in the order that SDL gives them, and each given its raw control. The order
// is the buttons, the axes and the hats, each by its page and its usage. A control past the raw controls of its kind,
// or of no kind, has no kind. The answer is the controls of a kind
unsigned int gui_gamepad_elements_laid(const GuiGamepadsCfg *args);
// The control of `page` and `usage` among the `count` laid `elements`, by a binary search, or NULL where none has it
const GuiGamepadElement *gui_gamepad_element_found(const GuiGamepadsCfg *args);
// The `value` of the control `element` put in the raw state `raw`. A button is down where the value is not 0. An
// axis takes the scale of its least and its most, and a hat the bits of its direction. A value of `bits` bits whose
// least is below 0 takes its sign from its top bit
void gui_gamepad_element_put(const GuiGamepadsCfg *args);

struct GuiGamepadsCfg
{
    GuiGamepads *pads;
    const char *platform;
    const GuiGamepadMapping *mappings;
    unsigned int mappings_count;
    void (*each)(void *context, const GuiInput *input);
    void *context;
    const CellOwner *owner;
    uintptr_t handle;
    unsigned int vendor;
    unsigned int product;
    unsigned int version;
    const char *name;
    const GuiGamepadMapping *mapping;
    unsigned int pad;
    GuiGamepadElement *elements;
    const GuiGamepadElement *elements_read;
    unsigned int count;
    unsigned int page;
    unsigned int usage;
    const GuiGamepadElement *element;
    GuiGamepadRaw *raw;
    int value;
};

typedef struct
{
    unsigned int (*begun)(const GuiGamepadsCfg *args);
    unsigned int (*joined)(const GuiGamepadsCfg *args);
    unsigned int (*found)(const GuiGamepadsCfg *args);
    void (*left)(const GuiGamepadsCfg *args);
    void (*raw_given)(const GuiGamepadsCfg *args);
    unsigned int (*laid)(const GuiGamepadsCfg *args);
    const GuiGamepadElement *(*element_found)(const GuiGamepadsCfg *args);
    void (*element_put)(const GuiGamepadsCfg *args);
} GuiGamepadsNs;
EMBED_TABLE_LAYOUT(GuiGamepadsNs, begun, joined, found, left, raw_given, laid, element_found, element_put);
EMBED_TABLE_STORAGE GuiGamepadsNs gui_gamepads EMBED_UNUSED = {
    .begun = gui_gamepads_begun,
    .joined = gui_gamepads_joined,
    .found = gui_gamepads_found,
    .left = gui_gamepads_left,
    .raw_given = gui_gamepads_raw_given,
    .laid = gui_gamepad_elements_laid,
    .element_found = gui_gamepad_element_found,
    .element_put = gui_gamepad_element_put,
};

// The codes of evdev on Linux: the keys and the absolute axes that a device can have, and the bytes of their bits.
// Then the bytes of one event: two words of time, then its type, its code and its value
#define GUI_GAMEPAD_EVDEV_KEYS 0x300u
#define GUI_GAMEPAD_EVDEV_ABSOLUTES 0x40u
#define GUI_GAMEPAD_EVDEV_KEY_BYTES (GUI_GAMEPAD_EVDEV_KEYS / 8u)
#define GUI_GAMEPAD_EVDEV_ABSOLUTE_BYTES (GUI_GAMEPAD_EVDEV_ABSOLUTES / 8u)
#define GUI_GAMEPAD_EVDEV_EVENT_BYTES ((2u * sizeof(void *)) + 8u)
// what the events of a read come to: nothing whole, a report ended, and the events lost, which the body reads again
#define GUI_GAMEPAD_EVDEV_NOTHING 0u
#define GUI_GAMEPAD_EVDEV_REPORT 1u
#define GUI_GAMEPAD_EVDEV_DROPPED 2u

// The order of a device of evdev, as SDL gives it. Each key holds its raw button plus 1, or 0 where the device does
// not have it. Then each absolute axis holds its kind and its place, and the least and the most of its value
typedef struct
{
    unsigned char keys[GUI_GAMEPAD_EVDEV_KEYS];
    unsigned char absolute_kinds[GUI_GAMEPAD_EVDEV_ABSOLUTES];
    unsigned char absolute_places[GUI_GAMEPAD_EVDEV_ABSOLUTES];
    int least[GUI_GAMEPAD_EVDEV_ABSOLUTES];
    int most[GUI_GAMEPAD_EVDEV_ABSOLUTES];
} GuiGamepadEvdev;

typedef struct GuiGamepadEvdevCfg GuiGamepadEvdevCfg;

// The order of the device whose bits are `key_bits` and `absolute_bits`, with the `least` and the `most` of each axis,
// into `evdev`. Its buttons go from BTN_JOYSTICK to the last key, then from 0 to BTN_JOYSTICK. Its axes go by code,
// with the hats apart, as SDL orders them. The mapping of its codes goes into `mapping_out`, as SDL maps a device with
// no line. The answer is 1 for a pad, which has BTN_SOUTH, else 0
unsigned int gui_gamepad_evdev_laid(const GuiGamepadEvdevCfg *args);
// The `size` bytes of events at `bytes` put in `raw` through `evdev`. A part of an event at the end goes by. The
// call gives GUI_GAMEPAD_EVDEV_DROPPED where an event tells of a loss of events. It gives GUI_GAMEPAD_EVDEV_REPORT
// where a report ends, else GUI_GAMEPAD_EVDEV_NOTHING
unsigned int gui_gamepad_evdev_read(const GuiGamepadEvdevCfg *args);

struct GuiGamepadEvdevCfg
{
    GuiGamepadEvdev *evdev;
    const GuiGamepadEvdev *evdev_read;
    const unsigned char *key_bits;
    const unsigned char *absolute_bits;
    const int *least;
    const int *most;
    unsigned int vendor;
    GuiGamepadMapping *mapping_out;
    const unsigned char *bytes;
    unsigned int size;
    GuiGamepadRaw *raw;
};

typedef struct
{
    unsigned int (*laid)(const GuiGamepadEvdevCfg *args);
    unsigned int (*read)(const GuiGamepadEvdevCfg *args);
} GuiGamepadEvdevNs;
EMBED_TABLE_LAYOUT(GuiGamepadEvdevNs, laid, read);
EMBED_TABLE_STORAGE GuiGamepadEvdevNs gui_gamepad_evdev EMBED_UNUSED = {
    .laid = gui_gamepad_evdev_laid,
    .read = gui_gamepad_evdev_read,
};

#endif
