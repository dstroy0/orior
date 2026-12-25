// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// wordmark.h: the name, as wordmark.js, incised.js, loading.js and session.js draw and move it. The word orior sits
// over the eye with TABVLA cut under it. It lies large over the lattice on the pane of the first start in a session of
// the system. That pane shows while the read of the tree goes on, and nothing draws the view under it.
//
// As the pane leaves, orior and the eye pour up a funnel to the head of the bar. TABVLA slides up to the middle of the
// name, stays whole and fades. From then on the eye is alone in the bar. It sits free at the top left of the window
// while the claim holds. With the bar and the side_menu both away, it shrinks out toward its own top left. A press on
// either opens the repository of orior (wordmark.c)
#ifndef GUI_WORDMARK_H
#define GUI_WORDMARK_H
#include "../../../includes/window/frame.h"
#include "../../../includes/window/glyphs.h"
#include "../../../includes/window/icons.h"
#include "../../../includes/window/palette.h"
#include "embed_dispatch_layout.h"

typedef struct WordmarkFrameCfg WordmarkFrameCfg;
typedef struct WordmarkReadCfg WordmarkReadCfg;
typedef struct WordmarkGlyphsCfg WordmarkGlyphsCfg;
typedef struct WordmarkStillCfg WordmarkStillCfg;

// the durations in milliseconds: the pane's minimum visible time; the flight; TABVLA's slide up, the delay before it
// fades out and the fade out. The delay before it fades in as the name appears and that fade in; and the frame time
// while any of it moves
#define WORDMARK_MIN_VISIBLE_MS 6000ULL
#define WORDMARK_FLIGHT_MS 900ULL
#define WORDMARK_SLIDE_MS 540ULL
#define WORDMARK_FADE_OUT_DELAY_MS 500ULL
#define WORDMARK_FADE_OUT_MS 360ULL
#define WORDMARK_FADE_IN_DELAY_MS 300ULL
#define WORDMARK_FADE_IN_MS 500ULL
#define WORDMARK_FRAME_MS 16ULL
// the repository a press on the name opens, and the entry orior's folder saves the session last started in under

// Where the large name is in a frame: the pixels of its em; the box round orior and the eye; TABVLA's box. And how
// far TABVLA rises, in pixels, to be at the eye's middle, negative for up
typedef struct
{
    unsigned int em;
    Rect name;
    Rect under;
    int rise;
} WordmarkPosition;

// A span of a stage of the flight: the row and the column it starts at, its pixels, and where its coverage starts
typedef struct
{
    int y;
    int x;
    unsigned int count;
    unsigned int cover;
} WordmarkSpan;

// The wordmark:
//   - whether the eye is in the bar.
//   - whether the pane exists, with the view under it not drawn. When the pane showed, and whether TABVLA came whole
//     on it.
//   - whether the code read the tree.
//   - when the name went, 0 where it did not. Whether it still pours up the funnel, and the tip of the funnel on the
//     foot of the bar.
//   - where orior and the eye were, the box of TABVLA, where its picture sits and how far it rises.
//   - the em that the code made the pictures at, and the width of the word at it.
//   - the width of the window and the inside that the code took the places for.
//   - orior and the eye as one mask. Its one cell holds the row that the funnel positions and the sums of that row. It
//     also holds the ink of each mask row, its first column and the column past its last.
//   - the stages of the funnel in a cell of their own while it pours: the first span of each stage, the spans and their
//     coverage.
//   - the way up of TABVLA at each stage of its slide.
//   - the picture of TABVLA, its cuts with their shade and their lip, with its own alpha.
//   - the session last started in, as the folder of orior saves it.
//   - whether the user asks for less motion.
typedef struct
{
    int still;
    int home;
    int exists;
    unsigned long long visible_start_ms;
    int fade_in_finished;
    int tree_read;
    unsigned long long exit_start_ms;
    int pours;
    int tip_y;
    int tip_left;
    int tip_right;
    Rect from;
    Rect under_box;
    int under_x;
    int under_y;
    int rise;
    unsigned int created_em;
    float word_width;
    unsigned int positioned_width;
    Rect positioned_inside;
    RasterMask name;
    unsigned char *row;
    unsigned int *row_sum;
    unsigned short (*text_color)[2];
    unsigned int *flight_first;
    WordmarkSpan *flight_span;
    unsigned char *flight_cover;
    short under_down[WORDMARK_SLIDE_MS / WORDMARK_FRAME_MS + 1ULL];
    Raster under;
} Wordmark;

// the places of the colors of the wordmark among those that the program adds to the palette
#define WORDMARK_COLOR_NAME 0u
#define WORDMARK_COLOR_EYE 1u
#define WORDMARK_COLOR_CUT 2u
#define WORDMARK_COLORS 3u
// those colors added to the palette, before the program makes its first palette
void wordmark_colors(const WordmarkStillCfg *args);
// The wordmark made with no eye in the bar and nothing located. Then its pictures let go. Then its state, to read. A
// program has one wordmark, and wordmark.c keeps it
void wordmark_init(const WordmarkStillCfg *args);
void wordmark_end(const WordmarkStillCfg *args);
const Wordmark *wordmark_state(const WordmarkStillCfg *args);
// a request for less motion, or its end. With the request, TABVLA is whole with the name, and the pane leaves with no
// flight. A flight under way then ends with the eye home, and the code keeps nothing of the name
void wordmark_still(const WordmarkStillCfg *args);
// the pane displayed, with the name on it from `now`. The eye goes home at once, at each start after the first. Then
// the tree read: the pane leaves once its least time is past
void wordmark_are(const WordmarkFrameCfg *args);
void wordmark_land(const WordmarkStillCfg *args);
void wordmark_tree_read(const WordmarkStillCfg *args);
// the name's place in `frame`, on the frame's inside, as style.css sets it
void wordmark_position(const WordmarkGlyphsCfg *args);
// the way down of TABVLA from its box, in pixels, and its opacity, 0 to 255, as its transition and its animation run.
// Then whether the window owes a frame for what moved by `now`. The pane leaves and the funnel ends as the clock passes
// them. The tip of the funnel comes from that frame. Then the next deadline of the wordmark, 0 for none
void wordmark_under_at(const WordmarkReadCfg *args);
int wordmark_tick(const WordmarkFrameCfg *args);
unsigned long long wordmark_next_deadline_ms(const WordmarkReadCfg *args);
// the large name, drawn as it is or as it goes: orior and the eye on the pane or up the funnel, and TABVLA. Then the
// square of the eye in the bar, its size from the numbers of the claim, empty where it shrank out. Then the eye, drawn
// on it once it is home
void wordmark_draw(const WordmarkFrameCfg *args);
Rect wordmark_logo_square(const WordmarkFrameCfg *args);
void wordmark_logo_draw(const WordmarkFrameCfg *args);
// whether a press at x, y lands on the name. That is the eye once it is home. While the large name shows, it is the
// large name where the code last drew it
int wordmark_holds(const WordmarkFrameCfg *args);
struct WordmarkFrameCfg
{
    unsigned long long now_ms;
    const WindowFrame *frame;
    const Palette *palette;
    Raster *raster;
    int x;
    int y;
};

struct WordmarkReadCfg
{
    unsigned long long now_ms;
    int *down;
    unsigned int *opacity;
};

struct WordmarkGlyphsCfg
{
    const WindowFrame *frame;
    WordmarkPosition *place;
};

struct WordmarkStillCfg
{
    int still;
};

typedef struct
{
    void (*colors)(const WordmarkStillCfg *args);
    void (*init)(const WordmarkStillCfg *args);
    void (*end)(const WordmarkStillCfg *args);
    const Wordmark *(*state)(const WordmarkStillCfg *args);
    void (*still)(const WordmarkStillCfg *args);
    void (*land)(const WordmarkStillCfg *args);
    void (*tree_read)(const WordmarkStillCfg *args);
} WordmarkStillNs;
EMBED_TABLE_LAYOUT(WordmarkStillNs, colors, init, end, state, still, land, tree_read);
EMBED_TABLE_STORAGE WordmarkStillNs wordmark_still_table EMBED_UNUSED = {
    .colors = wordmark_colors,
    .init = wordmark_init,
    .end = wordmark_end,
    .state = wordmark_state,
    .still = wordmark_still,
    .land = wordmark_land,
    .tree_read = wordmark_tree_read,
};

typedef struct
{
    void (*are)(const WordmarkFrameCfg *args);
    int (*tick)(const WordmarkFrameCfg *args);
    void (*draw)(const WordmarkFrameCfg *args);
    Rect (*logo_square)(const WordmarkFrameCfg *args);
    void (*logo_draw)(const WordmarkFrameCfg *args);
    int (*holds)(const WordmarkFrameCfg *args);
} WordmarkFrameNs;
EMBED_TABLE_LAYOUT(WordmarkFrameNs, are, tick, draw, logo_square, logo_draw, holds);
EMBED_TABLE_STORAGE WordmarkFrameNs wordmark_frame EMBED_UNUSED = {
    .are = wordmark_are,
    .tick = wordmark_tick,
    .draw = wordmark_draw,
    .logo_square = wordmark_logo_square,
    .logo_draw = wordmark_logo_draw,
    .holds = wordmark_holds,
};

typedef struct
{
    void (*place)(const WordmarkGlyphsCfg *args);
} WordmarkGlyphsNs;
EMBED_TABLE_LAYOUT(WordmarkGlyphsNs, place);
EMBED_TABLE_STORAGE WordmarkGlyphsNs wordmark_glyphs EMBED_UNUSED = {
    .place = wordmark_position,
};

typedef struct
{
    void (*under_at)(const WordmarkReadCfg *args);
    unsigned long long (*next_deadline_ms)(const WordmarkReadCfg *args);
} WordmarkReadNs;
EMBED_TABLE_LAYOUT(WordmarkReadNs, under_at, next_deadline_ms);
EMBED_TABLE_STORAGE WordmarkReadNs wordmark_reads EMBED_UNUSED = {
    .under_at = wordmark_under_at,
    .next_deadline_ms = wordmark_next_deadline_ms,
};

#endif
