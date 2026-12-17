// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gamepad_devices.c: the pads of a system and the order of the controls of a device of the HID (gamepad.h). The body
// of each system calls these on its own thread, and no other thread reads them. The mappings of the system are lines
// of the gamecontrollerdb, read and sorted once at the begin, as gamepad.c reads a file. The controls of a device sort
// once through a scratch at their bound, and a find is a binary search
#include "cellularum_laboro/cellularum_laboro.h"
#include "gamepad.h"
#include "memoria_operor/memoria_operor.h"

// The mappings of the system: pads of Sony and of Nintendo, which their own reports give and no driver maps. Each
// line is of the gamecontrollerdb of SDL
static const char s_built_in[] =
    "030000004c050000c405000000000000,PS4,a:b1,b:b2,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,"
    "leftshoulder:b4,leftstick:b10,lefttrigger:a3,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:a4,"
    "rightx:a2,righty:a5,start:b9,x:b0,y:b3,platform:Windows,\n"
    "030000004c050000cc09000000000000,PS4,a:b1,b:b2,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,"
    "leftshoulder:b4,leftstick:b10,lefttrigger:a3,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:a4,"
    "rightx:a2,righty:a5,start:b9,x:b0,y:b3,platform:Windows,\n"
    "030000004c050000e60c000000000000,PS5,a:b1,b:b2,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,"
    "leftshoulder:b4,leftstick:b10,lefttrigger:a3,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:a4,"
    "rightx:a2,righty:a5,start:b9,x:b0,y:b3,platform:Windows,\n"
    "030000004c0500006802000000000000,PS3,a:b2,b:b1,back:b9,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,"
    "leftshoulder:b6,leftstick:b10,lefttrigger:a3~,leftx:a0,lefty:a1,rightshoulder:b7,rightstick:b11,righttrigger:a4~,"
    "rightx:a2,righty:a5,start:b8,x:b3,y:b0,platform:Windows,\n"
    "030000007e0500000920000000000000,Switch Pro,a:b0,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,"
    "guide:b12,leftshoulder:b4,leftstick:b10,lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,"
    "righttrigger:b7,rightx:a2,righty:a3,start:b9,x:b2,y:b3,platform:Windows,\n"
    "030000004c050000c405000000000000,PS4,a:b1,b:b2,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,"
    "leftshoulder:b4,leftstick:b10,lefttrigger:a3,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:a4,"
    "rightx:a2,righty:a5,start:b9,x:b0,y:b3,platform:Mac OS X,\n"
    "030000004c050000cc09000000000000,PS4,a:b1,b:b2,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,"
    "leftshoulder:b4,leftstick:b10,lefttrigger:a3,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:a4,"
    "rightx:a2,righty:a5,start:b9,x:b0,y:b3,platform:Mac OS X,\n"
    "030000004c050000e60c000000000000,PS5,a:b1,b:b2,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,"
    "leftshoulder:b4,leftstick:b10,lefttrigger:a3,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:a4,"
    "rightx:a2,righty:a5,start:b9,x:b0,y:b3,platform:Mac OS X,\n"
    "030000004c0500006802000000000000,PS3,a:b14,b:b13,back:b0,dpdown:b6,dpleft:b7,dpright:b5,dpup:b4,guide:b16,"
    "leftshoulder:b10,leftstick:b1,lefttrigger:b8,leftx:a0,lefty:a1,rightshoulder:b11,rightstick:b2,righttrigger:b9,"
    "rightx:a2,righty:a3,start:b3,x:b15,y:b12,platform:Mac OS X,\n"
    "030000007e0500000920000000000000,Switch Pro,a:b0,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,"
    "guide:b12,leftshoulder:b4,leftstick:b10,lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,"
    "righttrigger:b7,rightx:a2,righty:a3,start:b9,x:b2,y:b3,platform:Mac OS X,\n";

// The mapping of a device that no mapping names, as SDL maps an XInput pad. The body of Windows gives the state of an
// XInput pad in this order. A device of the HID with no mapping takes it too
static const char s_fallback[] =
    "00000000000000000000000000000000,fallback,a:b0,b:b1,back:b6,dpdown:h0.4,dpleft:h0.8,"
    "dpright:h0.2,dpup:h0.1,guide:b10,leftshoulder:b4,leftstick:b8,lefttrigger:a2,leftx:a0,"
    "lefty:a1,rightshoulder:b5,rightstick:b9,righttrigger:a5,rightx:a3,righty:a4,start:b7,"
    "x:b2,y:b3,";

// the bits of a hat at each of its eight places, from up round to the right
static const unsigned char s_hat_bits[8] = {
    GUI_GAMEPAD_HAT_UP,    GUI_GAMEPAD_HAT_UP | GUI_GAMEPAD_HAT_RIGHT,
    GUI_GAMEPAD_HAT_RIGHT, GUI_GAMEPAD_HAT_DOWN | GUI_GAMEPAD_HAT_RIGHT,
    GUI_GAMEPAD_HAT_DOWN,  GUI_GAMEPAD_HAT_DOWN | GUI_GAMEPAD_HAT_LEFT,
    GUI_GAMEPAD_HAT_LEFT,  GUI_GAMEPAD_HAT_UP | GUI_GAMEPAD_HAT_LEFT,
};

unsigned int gui_gamepads_begun(const GuiGamepadsCfg *args)
{
    GuiGamepads *const pads = args->pads;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = pads, .val = 0, .bytes = sizeof(*pads));
    pads->mappings = args->mappings;
    pads->mappings_count = args->mappings_count;
    pads->each = args->each;
    pads->context = args->context;
    (void)EMBED_CALL(gui_gamepad.mapping_read, GuiGamepadCfg, .text = s_fallback,
                     .length = (unsigned int)(sizeof(s_fallback) - 1u), .mapping_out = &pads->fallback);
    unsigned int line = 0u;
    const unsigned int answer = EMBED_CALL(
        gui_gamepad.read, GuiGamepadCfg, .text = s_built_in, .length = (unsigned int)(sizeof(s_built_in) - 1u),
        .platform = args->platform, .mappings = pads->built_in, .room = GUI_GAMEPAD_BUILT_IN,
        .count_out = &pads->built_in_count, .line_out = &line, .owner = args->owner);
    // the system's own lines always read, and only a pool with no cell refuses them
    return (answer == GUI_GAMEPAD_READ) ? GUI_GAMEPAD_READ : GUI_GAMEPAD_NO_CELL;
}

unsigned int gui_gamepads_found(const GuiGamepadsCfg *args)
{
    const GuiGamepads *const pads = args->pads;
    for (unsigned int pad = 0u; pad < GUI_GAMEPADS; pad += 1u)
    {
        if ((pads->slots[pad].joined == 1u) && (pads->slots[pad].handle == args->handle))
        {
            return pad;
        }
    }
    return GUI_GAMEPADS;
}

unsigned int gui_gamepads_joined(const GuiGamepadsCfg *args)
{
    GuiGamepads *const pads = args->pads;
    unsigned int pad = 0u;
    while ((pad < GUI_GAMEPADS) && (pads->slots[pad].joined == 1u))
    {
        pad += 1u;
    }
    if (pad == GUI_GAMEPADS)
    {
        return GUI_GAMEPADS;
    }
    GuiGamepadSlot *const slot = &pads->slots[pad];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = slot, .val = 0, .bytes = sizeof(*slot));
    const GuiGamepadMapping *const program =
        EMBED_CALL(gui_gamepad.found, GuiGamepadCfg, .mappings_read = pads->mappings, .count = pads->mappings_count,
                   .vendor = args->vendor, .product = args->product, .version = args->version);
    const GuiGamepadMapping *const system =
        EMBED_CALL(gui_gamepad.found, GuiGamepadCfg, .mappings_read = pads->built_in, .count = pads->built_in_count,
                   .vendor = args->vendor, .product = args->product, .version = args->version);
    const GuiGamepadMapping *const own = (args->mapping != NULL) ? args->mapping : &pads->fallback;
    slot->mapping = (program != NULL) ? *program : ((system != NULL) ? *system : *own);
    slot->joined = 1u;
    slot->handle = args->handle;
    slot->vendor = args->vendor;
    slot->product = args->product;
    slot->version = args->version;
    const size_t name = (args->name == NULL) ? 0u
                                             : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name,
                                                          .cap = GUI_GAMEPAD_NAME_BYTES - 1u);
    if (name != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = slot->name, .src = args->name, .bytes = name);
    }
    pads->each(pads->context, &(GuiInput){.type = GUI_INPUT_PAD_JOINED, .pad = pad, .name = slot->name});
    return pad;
}

void gui_gamepads_left(const GuiGamepadsCfg *args)
{
    GuiGamepads *const pads = args->pads;
    const unsigned int pad = EMBED_CALL(gui_gamepads_found, GuiGamepadsCfg, .pads = pads, .handle = args->handle);
    if (pad == GUI_GAMEPADS)
    {
        return;
    }
    pads->slots[pad].joined = 0u;
    pads->each(pads->context, &(GuiInput){.type = GUI_INPUT_PAD_LEFT, .pad = pad});
}

void gui_gamepads_raw_given(const GuiGamepadsCfg *args)
{
    GuiGamepads *const pads = args->pads;
    if ((args->pad >= GUI_GAMEPADS) || (pads->slots[args->pad].joined == 0u))
    {
        return;
    }
    GuiGamepadSlot *const slot = &pads->slots[args->pad];
    GuiGamepadState state;
    EMBED_CALL(gui_gamepad.mapped, GuiGamepadCfg, .mapping = &slot->mapping, .raw = &slot->raw, .state_out = &state);
    EMBED_CALL(gui_gamepad.changed, GuiGamepadCfg, .before = &slot->state, .state = &state, .pad = args->pad,
               .each = pads->each, .context = pads->context);
    slot->state = state;
}

// The kind of the control at `page` and `usage`: a button, an axis or a hat, or none
static unsigned int gamepad_element_kind(unsigned int page, unsigned int usage)
{
    if (page == GUI_GAMEPAD_PAGE_BUTTON)
    {
        return GUI_GAMEPAD_BUTTON;
    }
    if ((page == GUI_GAMEPAD_PAGE_DESKTOP) && (usage >= GUI_GAMEPAD_USAGE_X) && (usage <= GUI_GAMEPAD_USAGE_WHEEL))
    {
        return GUI_GAMEPAD_AXIS;
    }
    if ((page == GUI_GAMEPAD_PAGE_SIMULATION) &&
        ((usage == GUI_GAMEPAD_USAGE_ACCELERATOR) || (usage == GUI_GAMEPAD_USAGE_BRAKE)))
    {
        return GUI_GAMEPAD_AXIS;
    }
    return ((page == GUI_GAMEPAD_PAGE_DESKTOP) && (usage == GUI_GAMEPAD_USAGE_HAT)) ? GUI_GAMEPAD_HAT
                                                                                    : GUI_GAMEPAD_NONE;
}

// the order of the kinds: the buttons, the axes, the hats, then the controls of no kind
static unsigned int gamepad_kind_rank(unsigned int kind)
{
    return (kind == GUI_GAMEPAD_NONE) ? 3u : (kind - 1u);
}

// the order of two controls: by the rank of their kind, then by page, then by usage
static int gamepad_element_order(const void *left, const void *right)
{
    const GuiGamepadElement *const one = (const GuiGamepadElement *)left;
    const GuiGamepadElement *const other = (const GuiGamepadElement *)right;
    const unsigned int ones[3] = {gamepad_kind_rank(gamepad_element_kind(one->page, one->usage)), one->page,
                                  one->usage};
    const unsigned int others[3] = {gamepad_kind_rank(gamepad_element_kind(other->page, other->usage)), other->page,
                                    other->usage};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if (ones[at] != others[at])
        {
            return (ones[at] < others[at]) ? -1 : 1;
        }
    }
    return 0;
}

unsigned int gui_gamepad_elements_laid(const GuiGamepadsCfg *args)
{
    GuiGamepadElement *const elements = args->elements;
    const unsigned int count = (args->count < GUI_GAMEPAD_ELEMENTS) ? args->count : GUI_GAMEPAD_ELEMENTS;
    // the scratch of the sort at the bound of the controls of a device
    GuiGamepadElement spare[GUI_GAMEPAD_ELEMENTS];
    if (count >= 2u)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = elements, .bytes = sizeof(GuiGamepadElement), .scratch = spare,
                         .count = count, .order = gamepad_element_order);
    }
    const unsigned int limits[4] = {0u, GUI_GAMEPAD_RAW_BUTTONS, GUI_GAMEPAD_RAW_AXES, GUI_GAMEPAD_RAW_HATS};
    unsigned int places[4] = {0u, 0u, 0u, 0u};
    unsigned int laid = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int kind = gamepad_element_kind(elements[at].page, elements[at].usage);
        const unsigned int room = (kind != GUI_GAMEPAD_NONE) && (places[kind] < limits[kind]);
        elements[at].kind = (room == 1u) ? kind : GUI_GAMEPAD_NONE;
        elements[at].index = (room == 1u) ? places[kind] : 0u;
        places[kind] += room;
        laid += room;
    }
    return laid;
}

const GuiGamepadElement *gui_gamepad_element_found(const GuiGamepadsCfg *args)
{
    const GuiGamepadElement key = {.page = args->page, .usage = args->usage};
    unsigned int low = 0u;
    unsigned int high = args->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = gamepad_element_order(&args->elements_read[middle], &key);
        if (order == 0)
        {
            return &args->elements_read[middle];
        }
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    return NULL;
}

void gui_gamepad_element_put(const GuiGamepadsCfg *args)
{
    const GuiGamepadElement *const element = args->element;
    GuiGamepadRaw *const raw = args->raw;
    long long value = args->value;
    if ((element->least < 0) && (element->bits > 0u) && (element->bits < 32u))
    {
        // the value holds `bits` bits, and its top bit is its sign
        const long long whole = 1LL << element->bits;
        value &= whole - 1LL;
        value -= ((value & (whole >> 1)) != 0LL) ? whole : 0LL;
    }
    if (element->kind == GUI_GAMEPAD_BUTTON)
    {
        const embed_u64 bit = 1ULL << element->index;
        raw->buttons = (value != 0LL) ? (raw->buttons | bit) : (raw->buttons & ~bit);
    }
    else if (element->kind == GUI_GAMEPAD_AXIS)
    {
        const long long range = (long long)element->most - (long long)element->least;
        const long long scaled = (range <= 0LL) ? 0LL : ((((value - element->least) * 65535LL) / range) - 32768LL);
        // the scale lies between -32768 and 32767 once clamped, inside an int
        raw->axes[element->index] = (int)((scaled < -32768LL) ? -32768LL : ((scaled > 32767LL) ? 32767LL : scaled));
    }
    else if (element->kind == GUI_GAMEPAD_HAT)
    {
        // a hat of four places steps by two of the eight
        const long long places = (long long)element->most - (long long)element->least + 1LL;
        const long long place = (value - element->least) * ((places == 4LL) ? 2LL : 1LL);
        raw->hats[element->index] = ((place >= 0LL) && (place < 8LL)) ? s_hat_bits[place] : 0u;
    }
}
