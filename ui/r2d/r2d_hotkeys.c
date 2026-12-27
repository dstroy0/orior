// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_hotkeys.c: the hotkeys of the skeleton view as commands of the catalog. Each has its keys there, and a person
// changes them in Preferences, as in the hotkeys file of Spine. The view knows each command by its first keys. A press
// of the keys of a command gives the view those first keys, whatever the keys are now. The menus and the door run a
// command in the same way.
//
// A field of the view that is open takes each key and each text as it is
#include "r2d_parts.h"
#include "skeleton/skeleton_editor_bone.h"
#include "skeleton/skeleton_physics.h"

// A hotkey: its command, and the key or the text that the view knows it by. `check` is the check of the physics that a
// command with no key turns. `shared` is 1 where a game has the command too
typedef struct
{
    const char *command;
    const char *key;
    const char *text;
    unsigned int check;
    int shared;
} Hotkey;

static const Hotkey s_hotkeys[] = {
    {.command = "rotate-tool", .key = "C", .text = "c"},
    {.command = "translate-tool", .key = "V", .text = "v"},
    {.command = "scale-tool", .key = "X", .text = "x"},
    {.command = "shear-tool", .key = "Z", .text = "z"},
    {.command = "pose-tool", .key = "B", .text = "b"},
    {.command = "create-tool", .key = "N", .text = "n"},
    {.command = "weights-tool", .key = "G", .text = "g"},
    {.command = "set-parent", .key = "P", .text = "p"},
    {.command = "key-edited", .key = "K", .text = "k"},
    {.command = "key-shown", .key = "Mod+Shift+L"},
    {.command = "previous-selection", .key = "PageUp"},
    {.command = "next-selection", .key = "PageDown"},
    {.command = "row-before", .key = "Alt+Up"},
    {.command = "row-after", .key = "Alt+Down"},
    {.command = "collapse", .key = "Alt+Left"},
    {.command = "expand", .key = "Alt+Right"},
    {.command = "next-match", .key = "F3"},
    {.command = "previous-match", .key = "Shift+F3"},
    {.command = "show-all-bones-slots", .key = "Mod+H"},
    {.command = "zoom-whole", .key = "Mod+F"},
    {.command = "zoom-fit", .key = "Mod+Shift+F"},
    {.command = "simulate", .check = R2D_SKELETON_PHYSICS_SIMULATE},
    {.command = "deterministic", .check = R2D_SKELETON_PHYSICS_DETERMINISTIC},
    {.command = "cut", .key = "Mod+X", .shared = 1},
    {.command = "copy", .key = "Mod+C", .shared = 1},
    {.command = "paste", .key = "Mod+V", .shared = 1},
    {.command = "select-all", .key = "Mod+A", .shared = 1},
    {.command = "rename", .key = "F2", .shared = 1},
    {.command = "duplicate", .key = "Mod+D", .shared = 1},
    {.command = "delete", .key = "Delete", .shared = 1},
    {.command = "frame-selected", .key = "F", .shared = 1},
};
#define HOTKEYS ((unsigned int)(sizeof(s_hotkeys) / sizeof(s_hotkeys[0])))

// the start of the name of a key that Shift is down for
#define HOTKEY_SHIFT "Shift+"

// the place of the hotkey whose command is `name`, HOTKEYS where none is
static unsigned int hotkey_commanded(const char *name)
{
    unsigned int at = 0u;
    while ((at < HOTKEYS) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = s_hotkeys[at].command, .cap = LABEL_MAX_LEN))
    {
        at += 1u;
    }
    return at;
}

// the place of the hotkey that the view knows by the key `name`, HOTKEYS where none is
static unsigned int hotkey_known(const char *name)
{
    unsigned int at = 0u;
    while ((at < HOTKEYS) &&
           ((s_hotkeys[at].key == NULL) ||
            !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = s_hotkeys[at].key, .cap = LABEL_MAX_LEN)))
    {
        at += 1u;
    }
    return at;
}

// 1 where a field of the skeleton view is open
static int hotkey_typing(void)
{
    R2dSkeletonEditorShown shown;
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    return shown.field_open;
}

// the hotkey `hotkey` given to the view of `r2d`. 1 where the view took it
static int hotkey_given(R2d *r2d, const Hotkey *hotkey)
{
    r2d->owed = 1;
    if (hotkey->key == NULL)
    {
        EMBED_CALL(r2d_skeleton_constraint.switched, R2dSkeletonEditorCfg, .at = hotkey->check);
        return 1;
    }
    if (hotkey->text == NULL)
    {
        return EMBED_CALL(window_work.key, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .name = hotkey->key) !=
               (int)WORK_PASSED;
    }
    return !hotkey_typing() && (EMBED_CALL(window_work.text, WorkCfg, .work = &r2d->work, .frame = &r2d->frame,
                                           .text = hotkey->text, .length = 1ULL) != (int)WORK_PASSED);
}

int r2d_hotkey_barred(const R2d *r2d, const char *command)
{
    const unsigned int at = hotkey_commanded(command);
    if (at == HOTKEYS)
    {
        return REACH_NONE;
    }
    if (r2d->work.open == r2d_skeletonview_work_table())
    {
        return 0;
    }
    return s_hotkeys[at].shared ? REACH_NONE : 1;
}

int r2d_hotkey_run(const R2dCfg *args)
{
    const unsigned int at = hotkey_commanded(args->text);
    if ((at == HOTKEYS) || (args->r2d->work.open != r2d_skeletonview_work_table()))
    {
        return REACH_NONE;
    }
    return hotkey_given(args->r2d, &s_hotkeys[at]);
}

int r2d_hotkey_keyed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    if ((r2d->work.open != r2d_skeletonview_work_table()) || hotkey_typing())
    {
        return 0;
    }
    CommandLineItem item;
    const int keyed = menus_keyed(&(MenusCfg){.name = args->text, .item = &item});
    const unsigned int at = keyed ? hotkey_commanded(item.command) : HOTKEYS;
    // The text of the same press comes after the key. The view does not take it where the press is a hotkey, and Shift
    // with the letter of a hotkey is not that hotkey. A key with another modifier types nothing, and a longer name is
    // no character
    const int shifted =
        EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = args->text, .cap = LABEL_MAX_LEN, .other = HOTKEY_SHIFT);
    const char *const bare = args->text + (shifted ? (sizeof(HOTKEY_SHIFT) - 1u) : 0u);
    const int letter = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = bare, .cap = LABEL_MAX_LEN) == 1u;
    r2d->text_taken = letter && ((at != HOTKEYS) || (hotkey_known(bare) != HOTKEYS));
    if ((at == HOTKEYS) && (hotkey_known(args->text) == HOTKEYS))
    {
        return 0;
    }
    if (at != HOTKEYS)
    {
        (void)hotkey_given(r2d, &s_hotkeys[at]);
        return 1;
    }
    // the key is that of another command now, or of none
    if (keyed)
    {
        (void)EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = item.command, .asking = 1);
    }
    return 1;
}
