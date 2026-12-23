// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// viewpanels.h: the panels of the views of r2d, in the layout that the Unity editor starts with. The Hierarchy stands
// at the left and the Scene in the middle. The foot stands under both. The Inspector stands at the right, as tall as
// the view.
//
// The foot holds the Project and the Console, and the Animation panel for a skeleton in animate mode, each with its
// tab. The middle holds the Scene, and the Game beside it for a game. One panel of the foot and one of the middle is on
// show. Each other panel has a tab with its name at its head. A drag of the space between two panels sizes the panel
// that the space belongs to. The sizes stay until the program ends, and the program can read and set them
// (viewpanels.c)
#ifndef R2D_VIEWPANELS_H
#define R2D_VIEWPANELS_H
#include "../../../includes/window/work.h"

// The panels, and the bit of each in a set of panels
#define R2D_PANEL_HIERARCHY 0u
#define R2D_PANEL_INSPECTOR 1u
#define R2D_PANEL_FOOT 2u
#define R2D_PANEL_SCENE 3u
#define R2D_PANELS 4u
#define R2D_PANEL_BIT(panel_) (1u << (panel_))
// The panels that a drag sizes come first: the width of the Hierarchy and of the Inspector, and the height of the
// foot
#define R2D_PANEL_SIZED 3u

// The panels that the foot can hold, in the order of their tabs, and the bit of each in a set of panels. The foot shows
// where the set has one of them
#define R2D_FOOT_PROJECT 0u
#define R2D_FOOT_CONSOLE 1u
#define R2D_FOOT_ANIMATION 2u
#define R2D_FOOTS 3u
#define R2D_FOOT_BIT(foot_) (1u << (R2D_PANELS + (foot_)))

// The panels that the middle can hold, in the order of their tabs, and the bit of each in a set of panels. Each set has
// the Scene
#define R2D_MIDDLE_SCENE 0u
#define R2D_MIDDLE_GAME 1u
#define R2D_MIDDLES 2u
#define R2D_MIDDLE_BIT(middle_) (1u << (R2D_PANELS + R2D_FOOTS + (middle_)))

// The sizes in unscaled pixels: the height of the row of a tab, the padding of its name, and the space between two
// panels. Then how far past that space a drag reaches, and the least side of a panel and of the Scene. Then the sizes
// that the panels start with
#define R2D_PANEL_TAB 24
#define R2D_PANEL_PAD 10
#define R2D_PANEL_SPACE 4
#define R2D_PANEL_REACH 2
#define R2D_PANEL_LEAST 120
#define R2D_PANEL_SCENE_LEAST 160
#define R2D_PANEL_HIERARCHY_WIDTH 240
#define R2D_PANEL_INSPECTOR_WIDTH 304
#define R2D_PANEL_FOOT_HEIGHT 224
#define R2D_PANEL_TEXT_SIZE 12u

// What a hit of a view answers on a space, with the panel that it sizes added. It is past each other number of a view
#define R2D_PANEL_SPACES 0x7F000000u

// The panels laid out: the row at the head of each, its tab, and the room under that row. Then the space that sizes
// each panel. All of them are empty for a panel that does not show. Then come the tabs of the foot, and the panel that
// is on show there, R2D_FOOTS for none. Last come the tabs of the middle, and the panel that is on show there
typedef struct
{
    Rect head[R2D_PANELS];
    Rect tab[R2D_PANELS];
    Rect body[R2D_PANELS];
    Rect space[R2D_PANEL_SIZED];
    Rect foot[R2D_FOOTS];
    unsigned int foot_on;
    Rect middle[R2D_MIDDLES];
    unsigned int middle_on;
} R2dViewPanels;

typedef struct R2dViewPanelsCfg R2dViewPanelsCfg;

// the panels of the set `shows` laid out in the rectangle of the work into `laid_out`. The Scene always shows
void r2d_view_panels_laid(const R2dViewPanelsCfg *args);
// the ground, the row, the tab and the name of each panel of `laid` drawn
void r2d_view_panels_draw(const R2dViewPanelsCfg *args);
// whether the place of the work is on the space that sizes a panel, with that panel into `at_out`
int r2d_view_panels_hit(const R2dViewPanelsCfg *args);
// a drag of the size of the panel `at` begun, from the place of the work
void r2d_view_panels_held(const R2dViewPanelsCfg *args);
// The panel of the drag sized to the place of the work, inside its bounds. 1, or 0 where no drag runs
int r2d_view_panels_moved(const R2dViewPanelsCfg *args);
// the drag ended. 1 where a drag ran, or 0
int r2d_view_panels_released(const R2dViewPanelsCfg *args);
// The shape of the pointer at the place `x`, `y`, for the panels of the last draw. It is POINTER_RESIZE_EW or
// POINTER_RESIZE_NS on a space and through a drag. It is POINTER_ARROW elsewhere
unsigned int r2d_view_panels_pointed(const R2dViewPanelsCfg *args);
// The size of the panel `at` in unscaled pixels, and that size set. A set takes no size under the least side
int r2d_view_panels_size(const R2dViewPanelsCfg *args);
void r2d_view_panels_size_set(const R2dViewPanelsCfg *args);
// The panel `at` of the foot put on show. While a set of panels does not have it, the foot shows the first that it has
void r2d_view_panels_footed(const R2dViewPanelsCfg *args);
// The panel `at` of the middle put on show. While a set of panels does not have it, the Scene is on show
void r2d_view_panels_middled(const R2dViewPanelsCfg *args);
// the panel of the middle that was last put on show, R2D_MIDDLE_SCENE at the start
unsigned int r2d_view_panels_middle(const R2dViewPanelsCfg *args);

struct R2dViewPanelsCfg
{
    const WorkCfg *work;
    unsigned int shows;
    R2dViewPanels *laid_out;
    const R2dViewPanels *laid;
    unsigned int at;
    unsigned int *at_out;
    int size;
    int x;
    int y;
};

typedef struct
{
    void (*laid)(const R2dViewPanelsCfg *args);
    void (*draw)(const R2dViewPanelsCfg *args);
    int (*hit)(const R2dViewPanelsCfg *args);
    void (*held)(const R2dViewPanelsCfg *args);
    int (*moved)(const R2dViewPanelsCfg *args);
    int (*released)(const R2dViewPanelsCfg *args);
    unsigned int (*pointed)(const R2dViewPanelsCfg *args);
    int (*size)(const R2dViewPanelsCfg *args);
    void (*size_set)(const R2dViewPanelsCfg *args);
    void (*footed)(const R2dViewPanelsCfg *args);
    void (*middled)(const R2dViewPanelsCfg *args);
    unsigned int (*middle)(const R2dViewPanelsCfg *args);
} R2dViewPanelsNs;
EMBED_TABLE_LAYOUT(R2dViewPanelsNs, laid, draw, hit, held, moved, released, pointed, size, size_set, footed, middled,
                   middle);
EMBED_TABLE_STORAGE R2dViewPanelsNs r2d_view_panels EMBED_UNUSED = {
    .laid = r2d_view_panels_laid,
    .draw = r2d_view_panels_draw,
    .hit = r2d_view_panels_hit,
    .held = r2d_view_panels_held,
    .moved = r2d_view_panels_moved,
    .released = r2d_view_panels_released,
    .pointed = r2d_view_panels_pointed,
    .size = r2d_view_panels_size,
    .size_set = r2d_view_panels_size_set,
    .footed = r2d_view_panels_footed,
    .middled = r2d_view_panels_middled,
    .middle = r2d_view_panels_middle,
};
#endif
