// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// x11_xlib_keys.c: the reference for the keys mode of x11_wire_test. Xlib's XLookupString translates every keycode in
// every state of the same list, and prints the same lines. x11_wire_test.py runs it with XKB_DISABLE=1. Then Xlib
// takes its keysyms from _XTranslateKey of KeyBind.c, the core protocol's. Its text still goes through
// XkbTranslateKeySym, and LC_ALL=C makes that text Latin-1
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <stdio.h>
#include <string.h>

static const unsigned int s_states[] = {0x00u, 0x01u, 0x02u, 0x04u, 0x08u, 0x10u, 0x80u, 0x03u, 0x05u, 0x11u, 0x12u,
                                        0x13u, 0x81u, 0x90u};

int main(void)
{
    Display *const display = XOpenDisplay(NULL);
    if (display == NULL)
    {
        printf("open refused\n");
        return 2;
    }
    for (unsigned int keycode = 8u; keycode <= 255u; keycode += 1u)
    {
        for (unsigned int at = 0u; at < sizeof(s_states) / sizeof(s_states[0]); at += 1u)
        {
            XKeyEvent event;
            memset(&event, 0, sizeof(event));
            event.type = KeyPress;
            event.display = display;
            event.keycode = keycode;
            event.state = s_states[at];
            char text[8];
            KeySym keysym = NoSymbol;
            const int length = XLookupString(&event, text, sizeof(text), &keysym, NULL);
            printf("%u %#x %#lx %d", keycode, s_states[at], keysym, (length > 0) ? length : 0);
            for (int each = 0; each < length; each += 1)
            {
                printf(" %02x", (unsigned char)text[each]);
            }
            printf("\n");
        }
    }
    XCloseDisplay(display);
    return 0;
}
