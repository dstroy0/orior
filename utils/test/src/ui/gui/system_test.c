// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// system_test.c: the check of the system body on Windows and on X11. On Windows the check opens a window and posts
// messages to its queue. The window gives them on as its events. A key with the modifiers before it gets the name that
// the editor of the page gives it. A character comes as text, and a key with the control key down types no text. Alt+F4
// closes the window as the system closes it, and comes as no key.
//
// The press and the release of the pointer come at their pixel, and the wheel turns. The wakes that wait are one wake.
//
// On X11 the check opens a window and sends key events to it from a connection of its own. A key that stays down comes
// as its press and as presses with their repeat, and its release comes by its bare name. With no display, and on
// macOS, the check has no window to open, and checks nothing
#include "../../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../../includes/window/system.h"
#include "../cli/cli_check.h"

#if defined(_WIN32) || defined(__linux__)
// what the window gave on: the keys, the texts and the pointer's events, each the last and how many
typedef struct
{
    unsigned int keys;
    char key[64];
    unsigned int texts;
    char text[32];
    unsigned int pointers;
    unsigned int lefts;
    unsigned int blurs;
    unsigned int focuses;
    unsigned int pointer;
    unsigned int button;
    int x;
    int y;
    unsigned int mods;
    int wheel_rows;
    unsigned int sized;
    unsigned int motions;
    unsigned int closings;
    unsigned int wakes;
    System *woken_again;
    unsigned int presses;
    unsigned int repeats;
    unsigned int releases;
    char pressed[32];
    char released[32];
} Transferred;

static void transferred_sized(const EachWidthHeightScaleCfg *args)
{
    ((Transferred *)args->context)->sized += 1u;
}

static void transferred_input(const EachInputCfg *args)
{
    Transferred *const transferred = (Transferred *)args->context;
    if (args->input->type == INPUT_WHEEL)
    {
        transferred->wheel_rows += args->input->rows;
    }
    else if (args->input->type == INPUT_KEY)
    {
        transferred->keys += 1u;
        VerbaLinea line = {transferred->key, EMBED_SIZEOF(transferred->key), 0ULL};
        mmgr_line_put(&line, args->input->name);
        (void)mmgr_line_finish(&line);
    }
    else if (args->input->type == INPUT_KEY_PRESSED)
    {
        transferred->presses += 1u;
        transferred->repeats += args->input->repeat;
        VerbaLinea line = {transferred->pressed, EMBED_SIZEOF(transferred->pressed), 0ULL};
        mmgr_line_put(&line, args->input->name);
        (void)mmgr_line_finish(&line);
    }
    else if (args->input->type == INPUT_KEY_RELEASED)
    {
        transferred->releases += 1u;
        VerbaLinea line = {transferred->released, EMBED_SIZEOF(transferred->released), 0ULL};
        mmgr_line_put(&line, args->input->name);
        (void)mmgr_line_finish(&line);
    }
    else if (args->input->type == INPUT_TEXT)
    {
        transferred->texts += 1u;
        VerbaLinea line = {transferred->text, EMBED_SIZEOF(transferred->text), 0ULL};
        mmgr_line_put_n(&line, args->input->text, args->input->size);
        (void)mmgr_line_finish(&line);
    }
    else if (args->input->type == INPUT_LEFT)
    {
        transferred->lefts += 1u;
    }
    else if (args->input->type == INPUT_BLUR)
    {
        transferred->blurs += 1u;
    }
    else if (args->input->type == INPUT_FOCUS)
    {
        // the focus comes as the desktop gives it, and no pointer brings it
        transferred->focuses += 1u;
    }
    else if (args->input->type != INPUT_MOVED)
    {
        transferred->pointers += 1u;
        transferred->pointer = args->input->type;
        transferred->button = args->input->button;
        transferred->x = args->input->x;
        transferred->y = args->input->y;
        transferred->mods = args->input->mods;
    }
}

// a wake counted. The first wake of a check of the wakes asks for one more while it runs
static void transferred_woken(void *context)
{
    Transferred *const transferred = (Transferred *)context;
    System *const again = transferred->woken_again;
    transferred->wakes += 1u;
    transferred->woken_again = EMBED_NULL;
    if (again != EMBED_NULL)
    {
        EMBED_CALL(system_table.wake, SystemCfg, .system = again);
    }
}

static unsigned int transferred_hit(const EachInputCfg *args)
{
    (void)args;
    return 0u;
}

static void transferred_displayed(const CallbackCfgEachDisplayedCfg *args)
{
    (void)args;
}

static void transferred_motion(void *context)
{
    ((Transferred *)context)->motions += 1u;
}

static void transferred_closing(void *context)
{
    ((Transferred *)context)->closings += 1u;
}

static int same(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = 64ULL});
}

static const SystemEvents s_events = {transferred_sized, transferred_input,     transferred_woken, transferred_closing,
                                      transferred_hit,   transferred_displayed, transferred_motion};
#endif

#if defined(_WIN32)
#define UNICODE
#include <windows.h>

// a key posted down and up with the modifiers `modifiers` posted down before and up after, as the harness posts them
static void posted(HWND window, const WPARAM *modifiers, unsigned int count, WPARAM key)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        PostMessageW(window, WM_KEYDOWN, modifiers[at], 0);
    }
    PostMessageW(window, WM_KEYDOWN, key, 0);
    PostMessageW(window, WM_KEYUP, key, 0);
    for (unsigned int at = count; at > 0u; at -= 1u)
    {
        PostMessageW(window, WM_KEYUP, modifiers[at - 1u], 0);
    }
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    char error_text[1024];
    VerbaLinea why = {error_text, EMBED_SIZEOF(error_text), 0ULL};
    static Transferred transferred;
    const WindowPosition place = {20, 20, 320, 200, 0};
    System *const system =
        EMBED_CALL(system_position_title.open, SystemPositionTitleCfg, .place = &place, .title = "orior check",
                   .events = &s_events, .context = &transferred, .err_msg = &why);
    cli_check(system != EMBED_NULL, "a window opens on the system");
    if (system == EMBED_NULL)
    {
        mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    HWND window = (HWND)EMBED_CALL(window_system_position.native, SystemPositionCfg, .system_read = system);
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    cli_check(transferred.sized > 0u, "the window is sized as it opens");
    transferred.wakes = 0u;
    for (unsigned int at = 0u; at < 50u; at += 1u)
    {
        EMBED_CALL(system_table.wake, SystemCfg, .system = system);
    }
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    cli_check(transferred.wakes == 1u, "the wakes that come before the window runs are one wake");
    transferred.woken_again = system;
    EMBED_CALL(system_table.wake, SystemCfg, .system = system);
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    cli_check(transferred.wakes == 3u, "a wake that comes while a wake runs is a wake of its own");
    SetWindowPos(window, EMBED_NULL, 0, 0, 100, 100, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    RECT min;
    GetWindowRect(window, &min);
    cli_check(((min.right - min.left) >= (LONG)POSITION_MIN_WIDTH) &&
                  ((min.bottom - min.top) >= (LONG)POSITION_MIN_HEIGHT),
              "a window sized below its least size is at the least");
    BOOL animates = TRUE;
    (void)SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0u, &animates, 0u);
    cli_check(EMBED_CALL(window_system_position.motion_reduce, SystemPositionCfg, .system_read = system) ==
                  (animates ? 0 : 1),
              "the system's wish for less motion is read");
    SendMessageW(window, WM_SETTINGCHANGE, SPI_SETCLIENTAREAANIMATION, 0);
    cli_check(transferred.motions == 1u, "the wish changed is passed on");
    SendMessageW(window, WM_SETTINGCHANGE, SPI_SETWORKAREA, 0);
    cli_check(transferred.motions == 1u, "another setting changed is not");

    unsigned int max_width = 0u;
    unsigned int max_height = 0u;
    EMBED_CALL(system_width.display_max, SystemWidthCfg, .width = &max_width, .height = &max_height);
    cli_check((max_width != 0u) && (max_height != 0u), "the largest monitor has a size");
    WindowArea areas[16];
    const unsigned int area_count = EMBED_CALL(system_areas.areas, SystemAreasCfg, .areas = areas, .max = 16u);
    for (unsigned int at = 0u; at < area_count; at += 1u)
    {
        cli_check(((unsigned long long)areas[at].width * areas[at].height) <=
                      ((unsigned long long)max_width * max_height),
                  "and holds as many pixels as any monitor's area");
    }

    const WPARAM control[1] = {VK_CONTROL};
    posted(window, control, 1u, 'Z');
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    cli_check((transferred.keys == 1u) && same(transferred.key, "Mod+Z"),
              "a key posted with control down before it is Mod+Z");
    cli_check_text(transferred.text,
                   cellul.len(&(CatenaFinitaCfg){.src = transferred.text, .cap = EMBED_SIZEOF(transferred.text)}), "",
                   "a key pressed with control types no text");

    PostMessageW(window, WM_CHAR, 'x', 0);
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    cli_check((transferred.texts == 1u) && same(transferred.text, "x"), "a character posted is typed as text");

    const WPARAM shift[1] = {VK_SHIFT};
    posted(window, shift, 1u, VK_END);
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    cli_check((transferred.keys == 2u) && same(transferred.key, "Shift+End"),
              "a key posted with shift down before it is Shift+End");

    posted(window, EMBED_NULL, 0u, VK_LEFT);
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    cli_check((transferred.keys == 3u) && same(transferred.key, "Left"), "a key posted alone goes by its own name");
    cli_check(transferred.texts == 1u, "the keys named type no text");

    posted(window, EMBED_NULL, 0u, 'Q');
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    cli_check((transferred.keys == 4u) && same(transferred.key, "Q"), "a character's key goes by its capital");

    posted(window, EMBED_NULL, 0u, VK_APPS);
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    cli_check((transferred.keys == 5u) && same(transferred.key, "ContextMenu"),
              "the menu key goes by the name a browser gives it");

    // Alt+F4 belongs to the system, as a browser leaves it to the system. It asks the window to close, and it comes as
    // no key
    PostMessageW(window, WM_SYSKEYDOWN, VK_F4, (LPARAM)KF_ALTDOWN << 16);
    PostMessageW(window, WM_SYSKEYUP, VK_F4, (LPARAM)KF_ALTDOWN << 16);
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    cli_check(transferred.closings == 1u, "Alt+F4 asks the window to close");
    cli_check(transferred.keys == 5u, "and is passed on as no key");

    // A key that stays down comes as its press, then as a press again with its repeat, as bit 30 tells. Its release
    // comes by its bare name
    const unsigned int presses_before = transferred.presses;
    const unsigned int releases_before = transferred.releases;
    PostMessageW(window, WM_KEYDOWN, VK_LEFT, 0);
    PostMessageW(window, WM_KEYDOWN, VK_LEFT, (LPARAM)1 << 30);
    PostMessageW(window, WM_KEYUP, VK_LEFT, ((LPARAM)1 << 30) | ((LPARAM)1 << 31));
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    cli_check((transferred.presses == (presses_before + 2u)) && (transferred.repeats == 1u) &&
                  same(transferred.pressed, "Left"),
              "a key that stays down comes as its press, then as one press with its repeat");
    cli_check((transferred.releases == (releases_before + 1u)) && same(transferred.released, "Left"),
              "its release comes by its bare name");
    PostMessageW(window, WM_KEYDOWN, VK_CONTROL, 0);
    PostMessageW(window, WM_KEYDOWN, 'A', 0);
    PostMessageW(window, WM_KEYUP, 'A', 0);
    PostMessageW(window, WM_KEYUP, VK_CONTROL, 0);
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    cli_check(same(transferred.released, "Control") && (transferred.presses == (presses_before + 4u)),
              "a modifier key comes as a key by its bare name, and a key with control down comes as its bare name");

    PostMessageW(window, WM_LBUTTONDOWN, 0, (60 << 16) | 50);
    PostMessageW(window, WM_LBUTTONUP, 0, (60 << 16) | 50);
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    cli_check((transferred.pointers == 2u) && (transferred.pointer == INPUT_UP) && (transferred.x == 50) &&
                  (transferred.y == 60),
              "the pointer's press and release come at their pixel");

    // The press of the right button comes as its press. Its release comes as its release, then as the gesture of the
    // system for a menu at its pixel. A browser on this system opens a menu at the release of the button
    PostMessageW(window, WM_RBUTTONDOWN, 0, (70 << 16) | 40);
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    cli_check((transferred.pointers == 3u) && (transferred.pointer == INPUT_DOWN) &&
                  (transferred.button == BUTTON_RIGHT) && (transferred.x == 40) && (transferred.y == 70),
              "a right press comes as the right button's press at its pixel");
    PostMessageW(window, WM_RBUTTONUP, 0, (72 << 16) | 44);
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    cli_check((transferred.pointers == 5u) && (transferred.pointer == INPUT_MENU) && (transferred.x == 44) &&
                  (transferred.y == 72),
              "its release comes as the release, then asks for a menu at its pixel");

    // The right button on the bar that moves the window comes as it does on the client, at the pixel of the client. It
    // opens no window menu of the system. The bar of the page answers it with no menu
    POINT on_bar = {30, 20};
    ClientToScreen(window, &on_bar);
    PostMessageW(window, WM_NCRBUTTONDOWN, HTCAPTION, MAKELPARAM(on_bar.x, on_bar.y));
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    cli_check((transferred.pointers == 6u) && (transferred.pointer == INPUT_DOWN) &&
                  (transferred.button == BUTTON_RIGHT) && (transferred.x == 30) && (transferred.y == 20),
              "a right press on the bar comes as the right button's press at its client pixel");
    PostMessageW(window, WM_NCRBUTTONUP, HTCAPTION, MAKELPARAM(on_bar.x, on_bar.y));
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    cli_check((transferred.pointers == 8u) && (transferred.pointer == INPUT_MENU) && (transferred.x == 30) &&
                  (transferred.y == 20),
              "its release comes as the release, then asks for a menu at its client pixel");

    // the keys gone to another window come as a blur, as a browser gives a blur to a page
    const unsigned int blurs_before = transferred.blurs;
    SendMessageW(window, WM_KILLFOCUS, 0, 0);
    cli_check(transferred.blurs == (blurs_before + 1u), "the keys gone to another window come as the window blurred");

    // the window tells that the pointer left the client only where the pointer is off the whole window
    POINT cursor;
    RECT frame;
    const int cursor_read = GetCursorPos(&cursor) && GetWindowRect(window, &frame);
    const int off_window = cursor_read && !PtInRect(&frame, cursor);
    PostMessageW(window, WM_MOUSELEAVE, 0, 0);
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
    cli_check((transferred.lefts != 0u) == (off_window != 0), "a leave off the window is told as the pointer gone");

    // a second window its owner's: it has its own events, and closing it leaves the owner running
    static Transferred owner_transferred;
    const WindowPosition owner_position = {60, 60, 200, 120, 0};
    System *const owner =
        EMBED_CALL(system_position_title.owner_open, SystemPositionTitleCfg, .owner = system, .place = &owner_position,
                   .title = "orior owned", .events = &s_events, .context = &owner_transferred, .err_msg = &why);
    cli_check(owner != EMBED_NULL, "a window owned by it opens");
    if (owner != EMBED_NULL)
    {
        HWND const owner_window =
            (HWND)EMBED_CALL(window_system_position.native, SystemPositionCfg, .system_read = owner);
        cli_check(GetWindow(owner_window, GW_OWNER) == window, "the system knows its owner");
        const unsigned int owner_pointers = transferred.pointers;
        PostMessageW(owner_window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(7, 9));
        PostMessageW(owner_window, WM_LBUTTONUP, 0, MAKELPARAM(7, 9));
        EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
        cli_check((owner_transferred.pointers == 2u) && (owner_transferred.x == 7) && (owner_transferred.y == 9),
                  "an event of its goes to its own context");
        cli_check(transferred.pointers == owner_pointers, "and not to the owner's");
        const Color pixels[4] = {FORMATS_RGB(1u, 2u, 3u), FORMATS_RGB(1u, 2u, 3u), FORMATS_RGB(1u, 2u, 3u),
                                 FORMATS_RGB(1u, 2u, 3u)};
        const Raster small_raster = {2u, 2u, (Color *)pixels, EMBED_NULL, 0ULL, 0ULL};
        EMBED_CALL(system_raster.present, SystemRasterCfg, .system = owner, .raster = &small_raster);
        cli_check(EMBED_CALL(window_system_position.scale, SystemPositionCfg, .system_read = owner) >= 100,
                  "it reads its own monitor's scale");
        WindowPosition positioned;
        EMBED_CALL(window_system_position.place, SystemPositionCfg, .system_read = owner, .position_out = &positioned);
        cli_check((positioned.x == 60) && (positioned.y == 60) && (positioned.width == 200u) &&
                      (positioned.height == 120u),
                  "it is where it was opened");
        EMBED_CALL(system_raster.present_part, SystemRasterCfg, .system = owner, .raster = &small_raster,
                   .part = (Rect){0, 0, 2, 1});
        EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
        cli_check(IsWindow(owner_window), "a part of its raster displayed again leaves it open");
        EMBED_CALL(system_table.act, SystemCfg, .system = owner, .act = ACT_MAXIMIZE);
        cli_check(IsZoomed(owner_window), "the maximize act maximizes it");
        EMBED_CALL(system_table.act, SystemCfg, .system = owner, .act = ACT_MAXIMIZE);
        cli_check(!IsZoomed(owner_window), "the maximize act on a maximized window restores it");
        EMBED_CALL(system_table.act, SystemCfg, .system = owner, .act = ACT_MINIMIZE);
        cli_check(IsIconic(owner_window), "the minimize act minimizes it");
        const unsigned int owner_closings = owner_transferred.closings;
        EMBED_CALL(system_table.act, SystemCfg, .system = owner, .act = 2u);
        EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
        cli_check(owner_transferred.closings == owner_closings + 1u, "any other act asks it to close");
        EMBED_CALL(system_table.close, SystemCfg, .system = owner);
        EMBED_CALL(system_table.free, SystemCfg, .system = owner);
        EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
        PostMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(11, 13));
        PostMessageW(window, WM_LBUTTONUP, 0, MAKELPARAM(11, 13));
        EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
        cli_check((transferred.pointers == owner_pointers + 2u) && (transferred.x == 11),
                  "closing it leaves the owner running");
    }

    EMBED_CALL(system_table.close, SystemCfg, .system = system);
    EMBED_CALL(system_table.free, SystemCfg, .system = system);
    return cli_on_check();
}
#elif defined(__linux__)
#include "../../../../../includes/platform/posix/linux/x11_wire.h"

// the keysyms of the keys that the check sends
#define CHECK_KEYSYM_LEFT 0xff51u
#define CHECK_KEYSYM_CONTROL 0xffe3u
#define CHECK_KEYSYM_A 0x61u
// the bit of the control key in the state of a key event
#define CHECK_CONTROL_MASK 0x0004u

// The keycode that gives `keysym` with no modifier down, 0 where no key of the keyboard gives it. A keycode of the
// core protocol is 8 to 255
static unsigned int keycode_of(X11Wire *wire, embed_u32 keysym)
{
    for (unsigned int keycode = 8u; keycode < 256u; keycode += 1u)
    {
        embed_u32 found = 0u;
        char text[8];
        (void)x11_key_lookup(wire, keycode, 0u, &found, text, EMBED_SIZEOF(text));
        if (found == keysym)
        {
            return keycode;
        }
    }
    return 0u;
}

// a word of 32 bits put at `at` in the client's byte order, the low byte first, as the setup of the client names it
static void word_put(unsigned char *at, embed_u32 word)
{
    for (unsigned int shift = 0u; shift < 32u; shift += 8u)
    {
        // the byte is the word's bits from `shift`
        at[shift / 8u] = (unsigned char)((word >> shift) & 0xffu);
    }
}

// A key event of `code` for `keycode` at `time` with the modifiers `state`, sent to `window`. The server gives it to
// the client that made the window
static void key_sent(X11Wire *wire, X11Id window, unsigned int code, unsigned int keycode, embed_u32 time,
                     unsigned int state)
{
    unsigned char event[32];
    memor.set(&(MemoriaCfg){.dst = event, .val = 0, .bytes = EMBED_SIZEOF(event)});
    // the code and the keycode of an event are a byte each
    event[0] = (unsigned char)code;
    event[1] = (unsigned char)keycode;
    word_put(event + 4u, time);
    word_put(event + 8u, x11_wire_screen(wire)->root);
    word_put(event + 12u, window);
    // the state is a CARD16, the low byte first
    event[28] = (unsigned char)(state & 0xffu);
    event[29] = (unsigned char)((state >> 8u) & 0xffu);
    event[30] = 1u;
    x11_send_event(wire, window, 0u, event);
}

// the window pumped until it gave on `presses` presses and `releases` releases, two seconds at most
static void pumped_until(System *system, const Transferred *transferred, unsigned int presses, unsigned int releases)
{
    Wake pause = WAKE_INIT;
    const unsigned long long last_ms = clock_milliseconds() + 2000ULL;
    while (((transferred->presses < presses) || (transferred->releases < releases)) && (clock_milliseconds() < last_ms))
    {
        EMBED_CALL(system_table.pumped, SystemCfg, .system = system);
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &pause, .milliseconds_u64 = 5ULL);
    }
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    X11Wire *const wire = x11_wire_open();
    if (wire == EMBED_NULL)
    {
        return cli_on_check();
    }
    char error_text[1024];
    VerbaLinea why = {error_text, EMBED_SIZEOF(error_text), 0ULL};
    static Transferred transferred;
    const WindowPosition place = {20, 20, 320, 200, 0};
    System *const system =
        EMBED_CALL(system_position_title.open, SystemPositionTitleCfg, .place = &place, .title = "orior check",
                   .events = &s_events, .context = &transferred, .err_msg = &why);
    cli_check(system != EMBED_NULL, "a window opens on the display");
    if (system == EMBED_NULL)
    {
        mmgr_line_finish(&why);
        cli_check(0, error_text);
        x11_wire_close(wire);
        return cli_on_check();
    }
    // the id of a window of X11 is 29 bits, which the handle carries whole
    const X11Id window =
        (X11Id)(unsigned long)EMBED_CALL(window_system_position.native, SystemPositionCfg, .system_read = system);
    const unsigned int left = keycode_of(wire, CHECK_KEYSYM_LEFT);
    const unsigned int control = keycode_of(wire, CHECK_KEYSYM_CONTROL);
    const unsigned int letter = keycode_of(wire, CHECK_KEYSYM_A);
    cli_check((left != 0u) && (control != 0u) && (letter != 0u), "the keyboard has Left, Control and A");
    EMBED_CALL(system_table.pumped, SystemCfg, .system = system);

    // A key that stays down: the server sends a release and a press at one time for each repeat. The window gives the
    // first press, then a press with its repeat for the pair, then the last release
    key_sent(wire, window, X11_KEY_PRESS, left, 10u, 0u);
    key_sent(wire, window, X11_KEY_RELEASE, left, 20u, 0u);
    key_sent(wire, window, X11_KEY_PRESS, left, 20u, 0u);
    key_sent(wire, window, X11_KEY_RELEASE, left, 30u, 0u);
    (void)x11_wire_sync(wire);
    pumped_until(system, &transferred, 2u, 1u);
    cli_check((transferred.presses == 2u) && (transferred.repeats == 1u) && same(transferred.pressed, "Left"),
              "a key that stays down comes as its press, then as one press with its repeat");
    cli_check((transferred.releases == 1u) && same(transferred.released, "Left"),
              "its release comes by its bare name, and the release of a repeat comes as none");

    key_sent(wire, window, X11_KEY_PRESS, control, 40u, 0u);
    key_sent(wire, window, X11_KEY_PRESS, letter, 50u, CHECK_CONTROL_MASK);
    key_sent(wire, window, X11_KEY_RELEASE, letter, 60u, CHECK_CONTROL_MASK);
    key_sent(wire, window, X11_KEY_RELEASE, control, 70u, CHECK_CONTROL_MASK);
    (void)x11_wire_sync(wire);
    pumped_until(system, &transferred, 4u, 3u);
    cli_check(same(transferred.released, "Control") && (transferred.presses == 4u) && (transferred.repeats == 1u),
              "a modifier key comes as a key by its bare name, and a key with control down comes as its bare name");
    cli_check((transferred.keys >= 1u) && same(transferred.key, "Mod+A"),
              "the key with control down comes as its chord as well");

    EMBED_CALL(system_table.close, SystemCfg, .system = system);
    EMBED_CALL(system_table.free, SystemCfg, .system = system);
    x11_wire_close(wire);
    return cli_on_check();
}
#else
int program_main(int count, char **arguments)
{
    (void)count;
    (void)arguments;
    return cli_on_check();
}
#endif
