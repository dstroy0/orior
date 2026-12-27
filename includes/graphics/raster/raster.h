// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// raster.h: pixels, and all that the code draws into them. A raster is BGRA words over pixels that its caller passes
// it. The calls fill a rectangle, blend it by its color's alpha and clip it to the raster. They fill a rectangle with
// round corners, draw a line, and blend a mask of coverage bytes in a color inside a clip. They draw a soft dot and the
// stamp of one.
//
// The calls put a raster at a whole factor into a larger one, and a rectangle of a raster at any size into another.
// Nothing else touches a pixel (includes_raster.c, raster_scaled.c, raster_stretched.c)
#ifndef RASTER_H
#define RASTER_H
// a scale that leaves a size as it is: every scale is a percent
#define SCALE_ONE 100

#include "embed_dispatch_layout.h"
#include "embed_types.h"

typedef struct RasterWidthXCfg RasterWidthXCfg;
typedef struct RasterRadiusWorkCfg RasterRadiusWorkCfg;
typedef struct RasterWidthCfg RasterWidthCfg;
typedef struct RasterColorX0Cfg RasterColorX0Cfg;
typedef struct RasterXYColorCfg RasterXYColorCfg;
typedef struct RasterRectRadiusBackgroundCfg RasterRectRadiusBackgroundCfg;
typedef struct RasterXYColorCountCfg RasterXYColorCountCfg;
typedef struct RasterColorCfg RasterColorCfg;
typedef struct RasterRectRadiusCfg RasterRectRadiusCfg;
typedef struct RasterRadiusBackgroundCfg RasterRadiusBackgroundCfg;
typedef struct RasterXCfg RasterXCfg;
typedef struct RasterXYCfg RasterXYCfg;
typedef struct RasterRectColorCfg RasterRectColorCfg;
typedef struct RasterRadiusCfg RasterRadiusCfg;
typedef struct RasterReachCfg RasterReachCfg;
typedef struct RasterRectCfg RasterRectCfg;
typedef struct RasterCfg RasterCfg;
typedef struct RasterOneCfg RasterOneCfg;
typedef struct RasterScaledCfg RasterScaledCfg;
typedef struct RasterStretchedCfg RasterStretchedCfg;

// A color: alpha, red, green and blue, each a byte, as 0xAARRGGBB, the word a BGRA pixel holds in memory on a
// little-endian machine
typedef unsigned int Color;
#define RGBA(red_, green_, blue_, alpha_)                                                                              \
    (((Color)(alpha_) << 24u) | ((Color)(red_) << 16u) | ((Color)(green_) << 8u) | (Color)(blue_))
#define FORMATS_RGB(red_, green_, blue_) RGBA((red_), (green_), (blue_), 0xffu)
#define ALPHA_OF(color_) (((color_) >> 24u) & 0xffu)
#define RED_OF(color_) (((color_) >> 16u) & 0xffu)
#define GREEN_OF(color_) (((color_) >> 8u) & 0xffu)
#define BLUE_OF(color_) ((color_) & 0xffu)

// A rectangle in pixels: its top left and its size, empty where either side is 0 or less
typedef struct
{
    int x;
    int y;
    int width;
    int height;
} Rect;

// A raster. It holds its size and its pixels, row after row with no gap, in a cell of the cellblock. Where its pixels
// belong to a framebuffer, it holds their pages, the bytes of those pages and how far into them the pixels start. The
// pages are EMBED_NULL for any other raster. Last, it holds the part that a frame writes. An empty clip lets the frame
// write the whole raster, and a clip that is not empty stops each write outside it
typedef struct
{
    unsigned int width;
    unsigned int height;
    Color *pixels;
    void *pages;
    unsigned long long pages_bytes;
    unsigned long long positioned;
    Rect clip;
} Raster;

// the pixels that hold a row of a frame: its width, rounded up to RASTER_PITCH. That puts each row on a 256-byte
// step, which a copy into the surfaces of the system reads whole
#define RASTER_PITCH 64u
unsigned int raster_pitch(const RasterWidthCfg *args);

// A mask of coverage. It holds its size, and its top left from the pen on the baseline. It holds the share of each
// pixel of what it covers, 0 to 255, row after row
typedef struct
{
    unsigned int width;
    unsigned int height;
    int left;
    int top;
    unsigned char *cover;
} RasterMask;

// whether a rectangle is empty; whether it holds the pixel at x, y; and the overlap of two, empty where they are apart
int raster_rect_empty(const RasterRectCfg *args);
int raster_rect_holds(const RasterRectCfg *args);
Rect platform_rect_intersect(const RasterOneCfg *args);
// a raster of `width` by `height` made clear over `pixels`, which hold width by height words: 1, or 0 where there is
// no size or no pixels
int raster_init(const RasterWidthXCfg *args);
// `rect` filled with `color`, blended by its alpha over what is there, no further than the raster. The second call
// does the same with its corners rounded by `radius` pixels. The pixels of each corner get their share inside the arc.
// The third call draws a line from x0, y0 to x1, y1 in `color`, one pixel wide
void raster_fill(const RasterRectColorCfg *args);
void raster_round(const RasterRectColorCfg *args);
// The ground that a cut lays bare. It is the source raster, pixel for pixel, or `color` where the raster is EMBED_NULL.
// `over` goes over it by its alpha.
//
// Where the caller gives a grain, `grain_color` goes over that. Its alpha is the alpha that the tile of `grain` bytes,
// `tile` a side, gives the pixel, at the alpha of the grain color. The tile starts from the top left of the raster and
// repeats
typedef struct
{
    const Raster *raster;
    Color over;
    const unsigned char *grain;
    unsigned int tile;
    Color color;
    Color grain_color;
} Under;

// `color` blended over `background_fill` by the color's alpha, the pixel left opaque
Color color_over(const RasterCfg *args);
// the corners of `rect` cut round by `radius`. Each corner pixel blends with the ground by its share outside the arc.
// The pixels inside the rectangle stay inside the arcs
void raster_corners_cut(const RasterRectRadiusBackgroundCfg *args);
// a pane of `inner` tint on the table that `background_fill` positions. It writes each pixel of `rect`, or of the
// squares of its corners alone where `corners_only` is on.
//
// Each pixel is the pixel of the ground with the ink. Outside the arcs of `radius` of the pane, the ink has the alpha
// of the tint of the table. Inside them it has the alpha of `inner`, by the share of the pixel inside. The grain of the
// ground goes over that.
//
// The two tints share one ink. The edge of a pane is where the ink gets thicker, and never a second layer
void raster_pane(const RasterRectRadiusBackgroundCfg *args);
// The lines round the work. Each edge has its color and its width in pixels. The lines bend round the corners of the
// work from one into the next
typedef struct
{
    Color top;
    Color right;
    Color bottom;
    Color left;
    int top_width;
    int right_width;
    int bottom_width;
    int left_width;
} RasterOutline;

// the outline of the work. `work` gets its corners cut round by `radius` to the `table`. `inside`, the work less its
// lines, gets its corners cut round by a pixel less to the `clear` ground. The lines go between the two, along each
// edge and round each corner.
//
// The parts make `count` holes in the work. The corners of each hole inside the work get a fillet of the radius, with
// the table inside the arc of each fillet. The corners of the work on the hole turn out to the table.
//
// The line of the edge that the hole reaches runs along the sides of the hole inside the work, round its fillets and
// turns. A corner of the work that a hole takes whole belongs to the hole
void raster_outline(const RasterRadiusWorkCfg *args);
// the squares of the corners of `notch` inside `work`, into `squares`, with room for four. Each is the fillet of the
// notch there, `radius` a side, half of the shorter side of the notch at max. The result is their count
unsigned int raster_notch_fillets(const RasterRadiusCfg *args);
// `notch`, a hole in `work` that reaches one or more of its edges, cut out of the pixels of `work`. The ground fills
// the notch. The outline of the work gets a round of `radius` at each turn that it makes round the notch.
//
// A corner of the notch inside the work gets a fillet, and the pixels outside the arc stay. A corner of the notch on
// the edge of the work gets a cut, with the ground outside the arc. A notch that reaches no edge of the work is a
// rounded hole
void raster_notch(const RasterRadiusBackgroundCfg *args);
// a grain inside `rect`, with its corners rounded by `radius`. Each pixel blends with white by the alpha that the tile
// of `alpha` bytes, `tile` a side, gives it. The tile starts from the top left of the raster and repeats
void raster_grain(const RasterRectRadiusCfg *args);
// a line from x0, y0 to x1, y1, each pixel on it blended in `color` by the color's alpha, cut to `clip` where `clip` is
// not empty
void raster_line(const RasterColorX0Cfg *args);
// `mask` positioned with its top left at x, y, each pixel blended in `color` by its coverage and the color's alpha, no
// further than `clip` and the raster
void raster_mask(const RasterXYColorCfg *args);
// the lanes of a picture, with its top left at x, y, no further than `clip` and the raster. The picture is `width` by
// `height` pixels, row after row.
//
// Each pixel has the red and blue lanes of the ink by its share, with half of 255 in, in `red_blue`. Its green lane is
// the same, in `green`. The rest of 255, the part of the ground that stays, is in `rest`.
//
// Each pixel of the raster takes the lanes of the ground by the rest, plus the lanes of the ink. Each drawing goes
// through this blend, straight along
void raster_lanes_layout(const RasterWidthXCfg *args);
// a row of `width` coverage bytes, stretched across the row `y` of the raster from `left` to `right`. Each is a count
// of pixels with sixteen bits of fraction, no further than the raster. Each pixel blends in `color` by two things. They
// are the mean of the part of the row on it, and the share of it that the row covers
unsigned int raster_row_cover(const RasterWidthCfg *args);
// a span of `count` pixels of coverage in `color` at x, y. A y off the raster positions nothing. This is the blit that
// makes a stage of a movement
void raster_span_layout(const RasterXYColorCountCfg *args);
// the share of 255 of a pixel inside an arc of `reach` pixels. The pixel is `across` and `down` whole pixels from the
// center of the arc. The share comes from a table made once for the reach. Each rounded corner, fillet and turn of a
// frame reads it
unsigned int raster_arc_cover(const RasterReachCfg *args);
// the raster made into the picture of `mask` in `color`. Each pixel is the color, with the cover of the mask as its
// alpha, straight over nothing. The raster has the size of the mask. This is for an icon that the system takes with
// its own alpha
void raster_stencil(const RasterXYColorCfg *args);
// `mask` in `color` positioned at x, y over a picture that saves its own alpha, straight, no further than the picture.
// And such a picture positioned on `raster` at x, y, no further than the raster, each pixel blended by its alpha and
// `opacity` of 255
void raster_stenciled_over(const RasterXYCfg *args);
void raster_picture_layout(const RasterXCfg *args);
// the 4 by 4 ordered threshold at x, y, 0 to 15, in the order of the shader of the page. The parity of the pixel across
// and down weighs most, and the parity of its pair weighs the rest
unsigned int raster_order(const RasterRectCfg *args);
// a soft dot about x, y of `radius`, each in pixels. Each pixel takes `color` by the alpha of the color and the share
// of the pixel inside the dot.
//
// The share is a ramp one pixel wide, from all of it at the edge of the dot to none a pixel out. A 4 by 4 ordered
// threshold below one level of 255 dithers the share. A share between two levels then goes down as both. The dot cuts
// to `clip` where `clip` is not empty
void raster_dot(const RasterColorCfg *args);

// One pixel of the stamp of a dot: its place across and down from the pixel that holds the dot's center. Then the
// distance of its center from the dot's center, in 16.16 fixed point, truncated as raster_dot truncates it
typedef struct
{
    signed char across;
    signed char down;
    unsigned int distance;
} RasterStampPixel;

typedef struct RasterStampCfg RasterStampCfg;

// The stamp of a dot of at max `radius`, its center `x`, `y` past the top left of its pixel, each from 0 to 1. Its
// pixels go into `pixels_out`, and the result is their count. Each pixel is one that a dot of `radius` there covers.
// A count past `capacity` tells that the stamp does not fit, and the pixels past it do not go out
unsigned int raster_stamp_made(const RasterStampCfg *args);
// The stamp `pixels`, `count` of them, drawn at the pixel `column`, `row` for a dot of `radius` in `color`. The radius
// is at max that of the stamp. Each pixel takes the color as raster_dot gives it for the dot at the stamp's
// center, and a pixel off the raster takes nothing
void raster_stamp(const RasterStampCfg *args);
struct RasterStampCfg
{
    Raster *raster;
    Color color;
    int column;
    int row;
    float x_f32;
    float y_f32;
    float radius_f32;
    const RasterStampPixel *pixels;
    RasterStampPixel *pixels_out;
    unsigned int count;
    unsigned int capacity;
};

typedef struct
{
    unsigned int (*made)(const RasterStampCfg *args);
    void (*draw)(const RasterStampCfg *args);
} RasterStampNs;
EMBED_TABLE_LAYOUT(RasterStampNs, made, draw);
EMBED_TABLE_STORAGE RasterStampNs raster_stamp_table EMBED_UNUSED = {
    .made = raster_stamp_made,
    .draw = raster_stamp,
};
struct RasterWidthXCfg
{
    unsigned int width;
    int x;
    int y;
    Raster *raster;
    unsigned int height;
    Rect clip;
    Color *pixels;
    const unsigned int *red_blue;
    const unsigned int *green;
    const unsigned int *rest;
};

struct RasterRadiusWorkCfg
{
    Raster *raster;
    unsigned int radius;
    Rect work;
    Rect inside;
    const RasterOutline *lines;
    const Rect *holes;
    unsigned int count;
    Under table;
    Under clear;
};

struct RasterWidthCfg
{
    unsigned int width;
    const unsigned char *cover;
    int left;
    int right;
    unsigned int raster_width;
    unsigned char *out;
    int *x_pointer;
};

struct RasterColorX0Cfg
{
    Raster *raster;
    Color color;
    int x0;
    int y0;
    int x1;
    int y1;
    Rect clip;
};

struct RasterXYColorCfg
{
    int x;
    int y;
    Raster *raster;
    Color color;
    const RasterMask *mask_bits;
    Rect clip;
};

struct RasterRectRadiusBackgroundCfg
{
    Rect rect;
    Raster *raster;
    unsigned int radius;
    Under background_fill;
    Color inner;
    int corners_only;
};

struct RasterXYColorCountCfg
{
    int x;
    int y;
    Raster *raster;
    Color color;
    unsigned int count;
    const unsigned char *cover;
};

struct RasterColorCfg
{
    Raster *raster;
    Color color;
    float x_f32;
    float y_f32;
    float radius_f32;
    Rect clip;
};

struct RasterRectRadiusCfg
{
    Rect rect;
    Raster *raster;
    unsigned int radius;
    const unsigned char *alpha;
    unsigned int tile;
    Color color;
};

struct RasterRadiusBackgroundCfg
{
    Raster *raster;
    unsigned int radius;
    Under background_fill;
    Rect work;
    Rect notch;
};

struct RasterXCfg
{
    int x;
    int y;
    Raster *raster;
    const Raster *picture_read;
    unsigned int opacity;
};

struct RasterXYCfg
{
    int x;
    int y;
    Color color;
    const RasterMask *mask_bits;
    Raster *picture;
};

// The corners that a rounded fill rounds, a bit each. With no bit on, it rounds all four. A rounded fill with a
// `stroke` draws a line that many pixels wide, in place of the whole fill. The line runs along each edge that meets a
// rounded corner, and round those corners
#define RASTER_CORNER_TOP_LEFT 1u
#define RASTER_CORNER_TOP_RIGHT 2u
#define RASTER_CORNER_BOTTOM_LEFT 4u
#define RASTER_CORNER_BOTTOM_RIGHT 8u

struct RasterRectColorCfg
{
    Rect rect;
    Raster *raster;
    Color color;
    unsigned int radius;
    unsigned int corners;
    int stroke;
};

struct RasterRadiusCfg
{
    unsigned int radius;
    Rect work;
    Rect notch;
    Rect *squares;
};

struct RasterReachCfg
{
    unsigned int reach;
    unsigned int across;
    unsigned int down;
};

struct RasterRectCfg
{
    Rect rect;
    int x;
    int y;
};

struct RasterCfg
{
    Color color;
    Color background_color;
};

struct RasterOneCfg
{
    Rect one;
    Rect other;
};

// The raster `source` put into `target` at the largest whole factor that fits. Each pixel is a square of the factor's
// side, with no blend. The scaled picture is at the middle of the target, and the bands round it
// are `clear`. The result is the factor. It is 0 where the source is larger than the target or either has no pixels,
// and then the target does not change.
//
// Where `part` is not EMBED_NULL, the call puts the rectangle `part` of the source alone, cut to the source, at the
// same factor and place. The bands and the rest of the target do not change. The target rectangle that it wrote goes
// into `written_out` where that is not EMBED_NULL, empty where it wrote nothing (raster_scaled.c)
unsigned int raster_scaled(const RasterScaledCfg *args);

struct RasterScaledCfg
{
    Raster *target;
    const Raster *source;
    Color clear;
    const Rect *part;
    Rect *written_out;
};

// The rectangle of `source` from `from_x`, `from_y` across `from_width` and down `from_height`, each in 16.16 pixels,
// put into the rectangle `place` of `target`. A pixel of the target reads the place of its middle in the source. Where
// `linear` is 1, it blends the four pixels round that place, and a place past an edge takes the pixel of the edge. Else
// it takes the pixel that holds the place.
//
// Where `part` is not EMBED_NULL, only the pixels of the target inside `part` change. The clip of the target stops each
// write outside it. The call takes no cell. The answer is 1, or 0 where a raster has no pixels, a size is below 1, or
// `place` is not inside the target (raster_stretched.c)
unsigned int raster_stretched(const RasterStretchedCfg *args);

struct RasterStretchedCfg
{
    Raster *target;
    const Raster *source;
    embed_i32 from_x;
    embed_i32 from_y;
    embed_i32 from_width;
    embed_i32 from_height;
    Rect place;
    unsigned int linear;
    const Rect *part;
};

typedef struct
{
    unsigned int (*pitch)(const RasterWidthCfg *args);
    unsigned int (*row_cover)(const RasterWidthCfg *args);
} RasterWidthNs;
EMBED_TABLE_LAYOUT(RasterWidthNs, pitch, row_cover);
EMBED_TABLE_STORAGE RasterWidthNs frame_buffer_raster_width EMBED_UNUSED = {
    .pitch = raster_pitch,
    .row_cover = raster_row_cover,
};

typedef struct
{
    int (*rect_empty)(const RasterRectCfg *args);
    int (*rect_holds)(const RasterRectCfg *args);
    unsigned int (*order)(const RasterRectCfg *args);
} RasterRectNs;
EMBED_TABLE_LAYOUT(RasterRectNs, rect_empty, rect_holds, order);
EMBED_TABLE_STORAGE RasterRectNs glass_raster_rect EMBED_UNUSED = {
    .rect_empty = raster_rect_empty,
    .rect_holds = raster_rect_holds,
    .order = raster_order,
};

typedef struct
{
    Rect (*rect_intersect)(const RasterOneCfg *args);
} RasterOneNs;
EMBED_TABLE_LAYOUT(RasterOneNs, rect_intersect);
EMBED_TABLE_STORAGE RasterOneNs raster_one EMBED_UNUSED = {
    .rect_intersect = platform_rect_intersect,
};

typedef struct
{
    int (*init)(const RasterWidthXCfg *args);
    void (*lanes_layout)(const RasterWidthXCfg *args);
} RasterWidthXNs;
EMBED_TABLE_LAYOUT(RasterWidthXNs, init, lanes_layout);
EMBED_TABLE_STORAGE RasterWidthXNs raster_width_x EMBED_UNUSED = {
    .init = raster_init,
    .lanes_layout = raster_lanes_layout,
};

typedef struct
{
    void (*fill)(const RasterRectColorCfg *args);
    void (*round)(const RasterRectColorCfg *args);
} RasterRectColorNs;
EMBED_TABLE_LAYOUT(RasterRectColorNs, fill, round);
EMBED_TABLE_STORAGE RasterRectColorNs raster_rect_color EMBED_UNUSED = {
    .fill = raster_fill,
    .round = raster_round,
};

typedef struct
{
    Color (*over)(const RasterCfg *args);
} ColorNs;
EMBED_TABLE_LAYOUT(ColorNs, over);
EMBED_TABLE_STORAGE ColorNs raster_color EMBED_UNUSED = {
    .over = color_over,
};

typedef struct
{
    void (*corners_cut)(const RasterRectRadiusBackgroundCfg *args);
    void (*pane)(const RasterRectRadiusBackgroundCfg *args);
} RasterRectRadiusBackgroundNs;
EMBED_TABLE_LAYOUT(RasterRectRadiusBackgroundNs, corners_cut, pane);
EMBED_TABLE_STORAGE RasterRectRadiusBackgroundNs raster_rect_radius_background EMBED_UNUSED = {
    .corners_cut = raster_corners_cut,
    .pane = raster_pane,
};

typedef struct
{
    void (*outline)(const RasterRadiusWorkCfg *args);
} RasterRadiusWorkNs;
EMBED_TABLE_LAYOUT(RasterRadiusWorkNs, outline);
EMBED_TABLE_STORAGE RasterRadiusWorkNs raster_radius_work EMBED_UNUSED = {
    .outline = raster_outline,
};

typedef struct
{
    unsigned int (*notch_fillets)(const RasterRadiusCfg *args);
} RasterRadiusNs;
EMBED_TABLE_LAYOUT(RasterRadiusNs, notch_fillets);
EMBED_TABLE_STORAGE RasterRadiusNs raster_radius EMBED_UNUSED = {
    .notch_fillets = raster_notch_fillets,
};

typedef struct
{
    void (*notch)(const RasterRadiusBackgroundCfg *args);
} RasterRadiusBackgroundNs;
EMBED_TABLE_LAYOUT(RasterRadiusBackgroundNs, notch);
EMBED_TABLE_STORAGE RasterRadiusBackgroundNs raster_radius_background EMBED_UNUSED = {
    .notch = raster_notch,
};

typedef struct
{
    void (*grain)(const RasterRectRadiusCfg *args);
} RasterRectRadiusNs;
EMBED_TABLE_LAYOUT(RasterRectRadiusNs, grain);
EMBED_TABLE_STORAGE RasterRectRadiusNs raster_rect_radius EMBED_UNUSED = {
    .grain = raster_grain,
};

typedef struct
{
    void (*line)(const RasterColorX0Cfg *args);
} RasterColorX0Ns;
EMBED_TABLE_LAYOUT(RasterColorX0Ns, line);
EMBED_TABLE_STORAGE RasterColorX0Ns raster_color_x_0 EMBED_UNUSED = {
    .line = raster_line,
};

typedef struct
{
    void (*mask_bits)(const RasterXYColorCfg *args);
    void (*stencil)(const RasterXYColorCfg *args);
} RasterXYColorNs;
EMBED_TABLE_LAYOUT(RasterXYColorNs, mask_bits, stencil);
EMBED_TABLE_STORAGE RasterXYColorNs raster_xy_color EMBED_UNUSED = {
    .mask_bits = raster_mask,
    .stencil = raster_stencil,
};

typedef struct
{
    void (*span_layout)(const RasterXYColorCountCfg *args);
} RasterXYColorCountNs;
EMBED_TABLE_LAYOUT(RasterXYColorCountNs, span_layout);
EMBED_TABLE_STORAGE RasterXYColorCountNs raster_xy_color_count EMBED_UNUSED = {
    .span_layout = raster_span_layout,
};

typedef struct
{
    unsigned int (*arc_cover)(const RasterReachCfg *args);
} RasterReachNs;
EMBED_TABLE_LAYOUT(RasterReachNs, arc_cover);
EMBED_TABLE_STORAGE RasterReachNs raster_reach EMBED_UNUSED = {
    .arc_cover = raster_arc_cover,
};

typedef struct
{
    void (*stenciled_over)(const RasterXYCfg *args);
} RasterXYNs;
EMBED_TABLE_LAYOUT(RasterXYNs, stenciled_over);
EMBED_TABLE_STORAGE RasterXYNs raster_xy EMBED_UNUSED = {
    .stenciled_over = raster_stenciled_over,
};

typedef struct
{
    void (*picture_layout)(const RasterXCfg *args);
} RasterXNs;
EMBED_TABLE_LAYOUT(RasterXNs, picture_layout);
EMBED_TABLE_STORAGE RasterXNs raster_x EMBED_UNUSED = {
    .picture_layout = raster_picture_layout,
};

typedef struct
{
    void (*dot)(const RasterColorCfg *args);
} RasterColorNs;
EMBED_TABLE_LAYOUT(RasterColorNs, dot);
EMBED_TABLE_STORAGE RasterColorNs raster_raster_color EMBED_UNUSED = {
    .dot = raster_dot,
};

typedef struct
{
    unsigned int (*scaled)(const RasterScaledCfg *args);
    unsigned int (*stretched)(const RasterStretchedCfg *args);
} RasterScaledNs;
EMBED_TABLE_LAYOUT(RasterScaledNs, scaled, stretched);
EMBED_TABLE_STORAGE RasterScaledNs raster_scale EMBED_UNUSED = {
    .scaled = raster_scaled,
    .stretched = raster_stretched,
};

#endif
