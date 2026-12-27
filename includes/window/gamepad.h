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
#ifndef GAMEPAD_H
#define GAMEPAD_H
#include "embed_dispatch_layout.h"
#include "input_event.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct GamepadCfg GamepadCfg;

// the pads at once, the buttons and the axes of the standard pad, and the value of a control full on
#define GAMEPADS 8u
#define GAMEPAD_BUTTONS 17u
#define GAMEPAD_AXES 4u
#define GAMEPAD_FULL 32767
// the value at which a button that a trigger or an axis drives is down
#define GAMEPAD_PRESS (GAMEPAD_FULL / 8)

// The buttons of the standard pad, in the order of the W3C. First the four of the face, from the bottom round. Then
// the shoulders, the triggers, back and start, and the presses of the sticks. Last the four of the d-pad and home
#define GAMEPAD_SOUTH 0u
#define GAMEPAD_EAST 1u
#define GAMEPAD_WEST 2u
#define GAMEPAD_NORTH 3u
#define GAMEPAD_LEFT_SHOULDER 4u
#define GAMEPAD_RIGHT_SHOULDER 5u
#define GAMEPAD_LEFT_TRIGGER 6u
#define GAMEPAD_RIGHT_TRIGGER 7u
#define GAMEPAD_BACK 8u
#define GAMEPAD_START 9u
#define GAMEPAD_LEFT_STICK 10u
#define GAMEPAD_RIGHT_STICK 11u
#define GAMEPAD_UP 12u
#define GAMEPAD_DOWN 13u
#define GAMEPAD_LEFT 14u
#define GAMEPAD_RIGHT 15u
#define GAMEPAD_HOME 16u
// the axes of the standard pad: the left stick across and down, then the right stick across and down
#define GAMEPAD_LEFT_X 0u
#define GAMEPAD_LEFT_Y 1u
#define GAMEPAD_RIGHT_X 2u
#define GAMEPAD_RIGHT_Y 3u

// the raw controls of a device at most: its buttons, its axes and its hats. Then the bits of a hat, as SDL gives them
#define GAMEPAD_RAW_BUTTONS 64u
#define GAMEPAD_RAW_AXES 16u
#define GAMEPAD_RAW_HATS 4u
#define GAMEPAD_HAT_UP 1u
#define GAMEPAD_HAT_RIGHT 2u
#define GAMEPAD_HAT_DOWN 4u
#define GAMEPAD_HAT_LEFT 8u

// The raw state of a device: the bit n of `buttons` is 1 where its button n is down. Each axis runs from -32768 to
// 32767, as the body scales it from its own range. Each hat holds the bits of its directions
typedef struct
{
    embed_u64 buttons;
    int axes[GAMEPAD_RAW_AXES];
    unsigned int hats[GAMEPAD_RAW_HATS];
} GamepadRaw;

// The state of a standard pad: each button from 0 to GAMEPAD_FULL, and each axis from -GAMEPAD_FULL to
// GAMEPAD_FULL, right and down where positive
typedef struct
{
    int buttons[GAMEPAD_BUTTONS];
    int axes[GAMEPAD_AXES];
} GamepadState;

// The kinds of a raw control that a mapping names. Then the parts of an axis that it takes: the whole axis, or the
// half above or below its middle
#define GAMEPAD_NONE 0u
#define GAMEPAD_BUTTON 1u
#define GAMEPAD_AXIS 2u
#define GAMEPAD_HAT 3u
#define GAMEPAD_WHOLE 0u
#define GAMEPAD_ABOVE 1u
#define GAMEPAD_BELOW 2u

// A raw control of a mapping: its kind and its place. Then the part of an axis, or the bits of a hat. Last, 1 where an
// axis goes the other way
typedef struct
{
    unsigned char kind;
    unsigned char index;
    unsigned char part;
    unsigned char inverted;
} GamepadSource;

// A mapping: the vendor, the product and the version of its device, from its GUID, and its line in its file. Then the
// raw control of each button. An axis has the raw control of its whole in the first place. Where `halves` is 1, the
// first place holds the half below, and the second the half above
typedef struct
{
    unsigned int vendor;
    unsigned int product;
    unsigned int version;
    unsigned int line;
    GamepadSource buttons[GAMEPAD_BUTTONS];
    GamepadSource axes[GAMEPAD_AXES][2];
    unsigned char halves[GAMEPAD_AXES];
} GamepadMapping;

// The answers of a read: the file read whole, a field that the syntax does not hold, and a table with no room. Then a
// line for a system that is not `platform`, which the read of the file passes by. Last, no cell in the pool
#define GAMEPAD_READ 0u
#define GAMEPAD_UNKNOWN 1u
#define GAMEPAD_FULL_TABLE 2u
#define GAMEPAD_OTHER 3u
#define GAMEPAD_NO_CELL 4u

// The line of `length` bytes at `text` read as a mapping into `mapping_out`. A line that names a platform other than
// the terminated `platform` is GAMEPAD_OTHER. A field whose name SDL gives and the standard pad has no place for
// goes by. The answer is GAMEPAD_READ, GAMEPAD_UNKNOWN or GAMEPAD_OTHER
unsigned int gamepad_mapping_read(const GamepadCfg *args);
// The lines of the file of `length` bytes at `text` that can hold a mapping: each line that is not blank and is no
// comment
unsigned int gamepad_mappings_counted(const GamepadCfg *args);
// The mappings of the file into `mappings`, `room` at most, and their count into `count_out`, sorted through a cell
// from `owner`. A line of another platform goes by. A later line of a device takes the place of an earlier one. The
// answer is GAMEPAD_READ, GAMEPAD_UNKNOWN at the line in `line_out`, GAMEPAD_FULL_TABLE or
// GAMEPAD_NO_CELL
unsigned int gamepad_mappings_read(const GamepadCfg *args);
// The mapping of the device `vendor`, `product` and `version` among the `count` sorted `mappings_read`. A mapping of
// version 0 serves each version that no mapping has, as SDL finds one. EMBED_NULL where none serves
const GamepadMapping *gamepad_mapping_found(const GamepadCfg *args);
// The button of the standard pad whose name in the mapping of SDL is the `length` bytes at `text`, such as `a` or
// `dpleft`. The answer is the button, or GAMEPAD_BUTTONS for a name of an axis or of no field
unsigned int gamepad_button_found(const GamepadCfg *args);
// the raw state `raw` taken through `mapping` to the standard pad in `state_out`
void gamepad_mapped(const GamepadCfg *args);
// Each control of the pad `pad` whose value changed from `before` to `state`, given to `each` with `context` as an
// input of a button or of an axis
void gamepad_changed(const GamepadCfg *args);

struct GamepadCfg
{
    const char *text;
    unsigned int length;
    const char *platform;
    GamepadMapping *mapping_out;
    GamepadMapping *mappings;
    const GamepadMapping *mappings_read;
    unsigned int room;
    unsigned int count;
    unsigned int *count_out;
    unsigned int *line_out;
    const CellOwner *owner;
    unsigned int vendor;
    unsigned int product;
    unsigned int version;
    const GamepadMapping *mapping;
    const GamepadRaw *raw;
    GamepadState *state_out;
    const GamepadState *before;
    const GamepadState *state;
    unsigned int pad;
    void (*each)(void *context, const Input *input);
    void *context;
};

typedef struct
{
    unsigned int (*mapping_read)(const GamepadCfg *args);
    unsigned int (*counted)(const GamepadCfg *args);
    unsigned int (*read)(const GamepadCfg *args);
    const GamepadMapping *(*found)(const GamepadCfg *args);
    unsigned int (*button)(const GamepadCfg *args);
    void (*mapped)(const GamepadCfg *args);
    void (*changed)(const GamepadCfg *args);
} GamepadNs;
EMBED_TABLE_LAYOUT(GamepadNs, mapping_read, counted, read, found, button, mapped, changed);
EMBED_TABLE_STORAGE GamepadNs gamepad EMBED_UNUSED = {
    .mapping_read = gamepad_mapping_read,
    .counted = gamepad_mappings_counted,
    .read = gamepad_mappings_read,
    .found = gamepad_mapping_found,
    .button = gamepad_button_found,
    .mapped = gamepad_mapped,
    .changed = gamepad_changed,
};

// The pages and the usages of the HID that a pad reports. The page of the desktop holds the axes from X to the wheel,
// and the hat. The page of a simulation holds the accelerator and the brake. Then the page of the buttons
#define GAMEPAD_PAGE_DESKTOP 0x01u
#define GAMEPAD_PAGE_SIMULATION 0x02u
#define GAMEPAD_PAGE_BUTTON 0x09u
#define GAMEPAD_USAGE_X 0x30u
#define GAMEPAD_USAGE_WHEEL 0x38u
#define GAMEPAD_USAGE_HAT 0x39u
#define GAMEPAD_USAGE_ACCELERATOR 0xc4u
#define GAMEPAD_USAGE_BRAKE 0xc5u

// The controls of a device of the HID at most. Then one control: the handle of the system for it, its page and its
// usage, and the least and the most of its value. Last, the bits of its value, and the kind and the place of the raw
// control that the order gives it
#define GAMEPAD_ELEMENTS 96u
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
} GamepadElement;

// The bytes of the name of a device, and a device in its place: 1 where a device is there, and the system's handle
// for it. Then its vendor, its product, its version and its name, the mapping that serves it, and its raw state. Last,
// the state of its standard pad, as its last inputs gave it
#define GAMEPAD_NAME_BYTES 64u
typedef struct
{
    unsigned int joined;
    embed_address handle;
    unsigned int vendor;
    unsigned int product;
    unsigned int version;
    char name[GAMEPAD_NAME_BYTES];
    GamepadMapping mapping;
    GamepadRaw raw;
    GamepadState state;
} GamepadSlot;

// The mappings that the system holds at most, from its own lines. Then the pads of a system: a place for each pad,
// and the system's mappings sorted. Then the mapping that serves a device that no mapping names. Last, the mappings
// of the program, sorted, and where each input goes, with its context
#define GAMEPAD_BUILT_IN 16u
typedef struct
{
    GamepadSlot slots[GAMEPADS];
    GamepadMapping built_in[GAMEPAD_BUILT_IN];
    unsigned int built_in_count;
    GamepadMapping fallback;
    const GamepadMapping *mappings;
    unsigned int mappings_count;
    void (*each)(void *context, const Input *input);
    void *context;
} Gamepads;

typedef struct GamepadsCfg GamepadsCfg;

// The pads of `pads` begun for the system `platform`, as the gamecontrollerdb names it. The call sorts the system's
// own lines through a cell from `owner`, and keeps the `mappings_count` sorted `mappings` of the program. Each input
// goes to `each` with `context`. The answer is GAMEPAD_READ, or GAMEPAD_NO_CELL with no pad begun
unsigned int gamepads_begun(const GamepadsCfg *args);
// The device `handle` joined: `vendor`, `product`, `version` and its `name`. The mapping that serves it is the
// program's, then the system's, then `mapping`, then the fallback. The answer is its pad, or GAMEPADS where no
// pad is free. The pad goes on as an input
unsigned int gamepads_joined(const GamepadsCfg *args);
// the pad of the device `handle`, or GAMEPADS where none has it
unsigned int gamepads_found(const GamepadsCfg *args);
// The device `handle` gone. Its pad goes on as an input, and its place is free
void gamepads_left(const GamepadsCfg *args);
// The raw state of the pad `pad` taken through its mapping. Each control that changed goes on as an input
void gamepads_raw_given(const GamepadsCfg *args);
// The `count` controls at `elements` put in the order that SDL gives them, and each given its raw control. The order
// is the buttons, the axes and the hats, each by its page and its usage. A control past the raw controls of its kind,
// or of no kind, has no kind. The answer is the controls of a kind
unsigned int gamepad_elements_laid(const GamepadsCfg *args);
// The control of `page` and `usage` among the `count` laid `elements`, by a binary search, or EMBED_NULL where none has
// it
const GamepadElement *gamepad_element_found(const GamepadsCfg *args);
// The `value` of the control `element` put in the raw state `raw`. A button is down where the value is not 0. An
// axis takes the scale of its least and its most, and a hat the bits of its direction. A value of `bits` bits whose
// least is below 0 takes its sign from its top bit
void gamepad_element_put(const GamepadsCfg *args);

struct GamepadsCfg
{
    Gamepads *pads;
    const char *platform;
    const GamepadMapping *mappings;
    unsigned int mappings_count;
    void (*each)(void *context, const Input *input);
    void *context;
    const CellOwner *owner;
    embed_address handle;
    unsigned int vendor;
    unsigned int product;
    unsigned int version;
    const char *name;
    const GamepadMapping *mapping;
    unsigned int pad;
    GamepadElement *elements;
    const GamepadElement *elements_read;
    unsigned int count;
    unsigned int page;
    unsigned int usage;
    const GamepadElement *element;
    GamepadRaw *raw;
    int value;
};

typedef struct
{
    unsigned int (*begun)(const GamepadsCfg *args);
    unsigned int (*joined)(const GamepadsCfg *args);
    unsigned int (*found)(const GamepadsCfg *args);
    void (*left)(const GamepadsCfg *args);
    void (*raw_given)(const GamepadsCfg *args);
    unsigned int (*laid)(const GamepadsCfg *args);
    const GamepadElement *(*element_found)(const GamepadsCfg *args);
    void (*element_put)(const GamepadsCfg *args);
} GamepadsNs;
EMBED_TABLE_LAYOUT(GamepadsNs, begun, joined, found, left, raw_given, laid, element_found, element_put);
EMBED_TABLE_STORAGE GamepadsNs gamepads EMBED_UNUSED = {
    .begun = gamepads_begun,
    .joined = gamepads_joined,
    .found = gamepads_found,
    .left = gamepads_left,
    .raw_given = gamepads_raw_given,
    .laid = gamepad_elements_laid,
    .element_found = gamepad_element_found,
    .element_put = gamepad_element_put,
};

// The codes of evdev on Linux: the keys and the absolute axes that a device can have, and the bytes of their bits.
// Then the bytes of one event: two words of time, then its type, its code and its value
#define GAMEPAD_EVDEV_KEYS 0x300u
#define GAMEPAD_EVDEV_ABSOLUTES 0x40u
#define GAMEPAD_EVDEV_KEY_BYTES (GAMEPAD_EVDEV_KEYS / 8u)
#define GAMEPAD_EVDEV_ABSOLUTE_BYTES (GAMEPAD_EVDEV_ABSOLUTES / 8u)
#define GAMEPAD_EVDEV_EVENT_BYTES ((2u * EMBED_SIZEOF(void *)) + 8u)
// what the events of a read come to: nothing whole, a report ended, and the events lost, which the body reads again
#define GAMEPAD_EVDEV_NOTHING 0u
#define GAMEPAD_EVDEV_REPORT 1u
#define GAMEPAD_EVDEV_DROPPED 2u

// The order of a device of evdev, as SDL gives it. Each key holds its raw button plus 1, or 0 where the device does
// not have it. Then each absolute axis holds its kind and its place, and the least and the most of its value
typedef struct
{
    unsigned char keys[GAMEPAD_EVDEV_KEYS];
    unsigned char absolute_kinds[GAMEPAD_EVDEV_ABSOLUTES];
    unsigned char absolute_places[GAMEPAD_EVDEV_ABSOLUTES];
    int least[GAMEPAD_EVDEV_ABSOLUTES];
    int most[GAMEPAD_EVDEV_ABSOLUTES];
} GamepadEvdev;

typedef struct GamepadEvdevCfg GamepadEvdevCfg;

// The order of the device whose bits are `key_bits` and `absolute_bits`, with the `least` and the `most` of each axis,
// into `evdev`. Its buttons go from BTN_JOYSTICK to the last key, then from 0 to BTN_JOYSTICK. Its axes go by code,
// with the hats apart, as SDL orders them. The mapping of its codes goes into `mapping_out`, as SDL maps a device with
// no line. The answer is 1 for a pad, which has BTN_SOUTH, else 0
unsigned int gamepad_evdev_laid(const GamepadEvdevCfg *args);
// The `size` bytes of events at `bytes` put in `raw` through `evdev`. A part of an event at the end goes by. The
// call gives GAMEPAD_EVDEV_DROPPED where an event tells of a loss of events. It gives GAMEPAD_EVDEV_REPORT
// where a report ends, else GAMEPAD_EVDEV_NOTHING
unsigned int gamepad_evdev_read(const GamepadEvdevCfg *args);

struct GamepadEvdevCfg
{
    GamepadEvdev *evdev;
    const GamepadEvdev *evdev_read;
    const unsigned char *key_bits;
    const unsigned char *absolute_bits;
    const int *least;
    const int *most;
    unsigned int vendor;
    GamepadMapping *mapping_out;
    const unsigned char *bytes;
    unsigned int size;
    GamepadRaw *raw;
};

typedef struct
{
    unsigned int (*laid)(const GamepadEvdevCfg *args);
    unsigned int (*read)(const GamepadEvdevCfg *args);
} GamepadEvdevNs;
EMBED_TABLE_LAYOUT(GamepadEvdevNs, laid, read);
EMBED_TABLE_STORAGE GamepadEvdevNs gamepad_evdev EMBED_UNUSED = {
    .laid = gamepad_evdev_laid,
    .read = gamepad_evdev_read,
};

#endif
