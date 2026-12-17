// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// x11_xlib_case.c: the reference for the case mode of x11_wire_test. Xlib's XConvertCase converts every keysym from 0
// to 0xffff and every Unicode keysym, and the program prints the same lines. It needs no server
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <stdio.h>

int main(void)
{
    for (unsigned long keysym = 0UL; keysym <= 0x0110ffffUL; keysym += 1UL)
    {
        if (keysym == 0x10000UL)
        {
            keysym = 0x01000100UL;
        }
        KeySym lower = NoSymbol;
        KeySym upper = NoSymbol;
        XConvertCase(keysym, &lower, &upper);
        printf("%lx %lx %lx\n", keysym, lower, upper);
    }
    return 0;
}
