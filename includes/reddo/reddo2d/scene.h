// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scene.h: what a game draws, and the draw of a world through the compositor. The make of a scene reads the atlases
// and the maps of a game once. It gives the sprites that the world takes and the frame of each. It also gives the
// images that the compositor holds, each once, with the path of its file. Then each draw records the room and the
// instances of the world into the layers of a surface.
//
// A sprite is `<atlas>.<region>`, and its frames are the regions of that name in the order of their index. A frame
// has its origin at the pivot of its region. A region with no pivot has its origin at the top left of its frame before
// the trim. The mask of a sprite is the box of its first frame, else the pixels of that frame.
//
// The layers of a map below its first object layer go under the instances. The image layers before its first tile
// layer go on the far layer, and the rest go on the near layer. Each layer after the first object layer goes in front
// of the instances. A map with no object layer has each of its layers under the instances.
//
// The lights of a game come to the compositor as lamps at each draw. A shadow caster gives the edges of its shape, and
// a tile with the flag `shadow` gives the edges of its cell (scene.c, scene_draw.c, scene_light.c)
#ifndef REDDO2D_SCENE_H
#define REDDO2D_SCENE_H
#include "../../graphics/compositor/compositor.h"
#include "../../graphics/font/font_program.h"
#include "atlas.h"
#include "bake.h"
#include "live.h"
#include "world.h"

typedef struct Reddo2dSceneCfg Reddo2dSceneCfg;

// The sides of the reach of a map: how far a tile draws past the box of its cell on that side. Each is 16.16 in 64
// bits, as the greatest offset of a tileset and the side of its tile pass 32767 pixels together
#define REDDO2D_REACH_LEFT 0u
#define REDDO2D_REACH_RIGHT 1u
#define REDDO2D_REACH_UP 2u
#define REDDO2D_REACH_DOWN 3u
#define REDDO2D_REACH_SIDES 4u

// The sprites of a scene at most, and the images that the compositor holds for it. Each image of a file has a normal
// map and a mask after it. Thus the images of files are a third of those at most
#define REDDO2D_SPRITES 4096u
#define REDDO2D_SCENE_IMAGES COMPOSITOR_IMAGES
#define REDDO2D_SCENE_BASES (REDDO2D_SCENE_IMAGES / 3u)

_Static_assert(REDDO2D_LAYER_FRONT < COMPOSITOR_LAYERS, "the layers of a light are the layers of the compositor");
_Static_assert(((REDDO2D_SPRITES % 32u) == 0u) && ((REDDO2D_MAPS % 32u) == 0u),
               "the words of the bits of the sprites and of the atlases hold each of them");

// The glyphs of the words that the texts of a game draw, all together at most, and of the texts of one frame. Then the
// texts of one frame at most. Then the figures of a value: the ten digits, the sign and the point. Then the face of the
// glyphs of a game in the atlas, and the color of a text
#define REDDO2D_TEXT_GLYPHS 16384u
#define REDDO2D_TEXT_RUNS 4096u
// the health bars that one frame draws at most
#define REDDO2D_BARS 64u
#define REDDO2D_TEXT_FIGURES 12u
#define REDDO2D_TEXT_FACE 0u
#define REDDO2D_TEXT_COLOR 0xffffffffu

// what an editor hides of an instance: its sprite with its shadow, and the light that its object carries
#define REDDO2D_HIDES_SPRITE 1u
#define REDDO2D_HIDES_LIGHT 2u

// What an editor hides in its own view. It has a byte for each layer of the map `room`, 1 for a hidden one. Then it
// has a byte for each light of the game, 1 for a hidden global light. Last is a byte for each placement of the game,
// with the bits REDDO2D_HIDES_*. A table that is EMBED_NULL hides nothing. An instance that the play made has no
// placement, and it always shows.
//
// Where `unlit` is 1, no light and no shadow goes on the view, and each thing has its own colors
typedef struct
{
    const unsigned char *layers;
    const unsigned char *lights;
    const unsigned char *placements;
    unsigned int room;
    unsigned int unlit;
} Reddo2dSceneHidden;

// The view of an editor, its top left and its size in 16.16 of the room. A draw shows it in place of the view of the
// world. Each thing stands where the view of the world has it. Thus a layer with a parallax goes with the view of
// the world, and the two views show the same place of it. Last is what the editor hides, EMBED_NULL for nothing
typedef struct
{
    embed_i32 x;
    embed_i32 y;
    embed_i32 width;
    embed_i32 height;
    const Reddo2dSceneHidden *hidden;
} Reddo2dSceneView;

// What an image of a scene is: a page of an atlas, the image of a tileset, or the image of an image layer. Then the
// normal map and the mask of one of those images, `<name>_n.png` and `<name>_m.png` beside its file
#define REDDO2D_SCENE_PAGE 0u
#define REDDO2D_SCENE_TILESET 1u
#define REDDO2D_SCENE_LAYER 2u
#define REDDO2D_SCENE_NORMALS 3u
#define REDDO2D_SCENE_MASK 4u

// A frame of a sprite as the draw takes it: the image of its page, and its rectangle on the page. Then the top left of
// its pixels from the origin of the sprite, in pixels
typedef struct
{
    unsigned int image;
    unsigned int source_x;
    unsigned int source_y;
    unsigned int width;
    unsigned int height;
    embed_i32 left;
    embed_i32 top;
} Reddo2dSceneFrame;

// An image of a scene. It holds what it is, then the atlas or the map of the game of its first use. Then it holds the
// page, the tileset or the layer of that use. A normal map or a mask holds the handle of its image there instead.
// Last, it holds the path of its file from the folder of the game
typedef struct
{
    unsigned int kind;
    unsigned int file;
    unsigned int part;
    char path[REDDO2D_MAP_PATH_BYTES];
} Reddo2dSceneImage;

// A health bar that a frame draws, at the pixels of the window: its back, then its fill and the color of the fill
typedef struct
{
    CompositorRect back;
    CompositorRect fill;
    embed_u32 color;
} Reddo2dSceneBar;

// The outline of one frame at one alpha cutoff: the first of its points among the outline points of the scene, and
// their count. A count of 0 is a frame with no outline
typedef struct
{
    unsigned int first;
    unsigned int count;
} Reddo2dSceneOutline;

// A scene. It holds the sprites in the order of their names, which the world takes, and the first frame of each. It
// holds the frames. It holds the root of each frame and of the next, from the `root` of its region. The sprites of
// the world point to them.
//
// It holds the live limbs of each sprite, EMBED_NULL for a sprite of pixels. Then it holds the place of each frame
// among the frames of its live limbs.
//
// Then it holds the images with the handle of each page, tileset and image layer. It holds the filter of each image for
// a sprite, a code of COMPOSITOR_FILTER_*. It holds the layer of the compositor for each layer of each map. It holds
// the reach of each map: how far its largest tile draws past the box of its cell on each side. It holds the place of
// the `tilemap` of each layer of each map among the tilemaps of the game, REDDO2D_NONE for none.
//
// It holds the count of the images of files. The normal map of the image `n` of those is the image `n + bases`, and its
// mask is the image `n + 2 * bases`. A play can draw a page from a handle past those images. Thus the scene names the
// normal map and the mask of each drawn image in a table for each kind (REDDO2D_COMPANION_*), REDDO2D_NONE for none.
//
// It holds the sprite of each sprite light and the cookie of each light, REDDO2D_NONE for none. Then it holds the bit
// of the flag `shadow` in each map, 0 where no tile has it.
//
// For each object whose shadow caster is `sprite_renderer`, it holds the sprite of its mask, else REDDO2D_NONE. It also
// holds the place of its alpha cutoff among the cutoffs. The cutoffs are the least alpha of a pixel of an outline, one
// for each alpha cutoff of those objects, with their count.
//
// The outlines follow, one for each frame at each cutoff. The outline of the frame `f` at the cutoff `c` is the
// outline `c * frames_count + f`. A frame of a sprite of live limbs has no outline. The points of the outlines come
// next, in pixels from the origin of the sprite, with their count. The outlines and their points lie in one cell, which
// the play gives back at its end.
//
// Then come a bit for each sprite and a bit for each atlas, 1 where the last draw showed it. The count of the layers of
// tiles that the last draw showed comes next. A thing with no pixel in the view does not show.
//
// The draw takes the drawn frames, at the whole scale `drawn_scale` of the window. They are the frames in the pixels of
// the images that the compositor holds, at that scale. The make puts the frames there at the scale 1.
//
// `image_step` is the side in pixels of the window of the square that one pixel of a drawn image covers. It is 1 where
// the drawn image is at the scale of the window. A page with the linear filter keeps its own size, and its step is that
// scale. The left and the top of a drawn frame are in pixels of the window at each step.
//
// Then it holds the order of the draw of the instances, with the room that its sort takes.
//
// The lamps of the last draw follow, as it gathers them and in their light order, with the keys of their sort. The low
// word of the key at a place of the light order is the place of its lamp in the gather. `lamp_light` holds the light
// of the game that gave each lamp, at its place in the gather. Then come the points of the freeform lamps and the
// edges of the shadow casters. The composite group of the caster of each edge comes next, 0 for no group. The room of
// each of these comes after them.
//
// These tables lie in one cell with the room of the lamps of the compositor, which `light_room` names. A draw that
// needs more takes a larger cell at its counts and gives back the cell before it. The play gives back the last cell at
// its end.
//
// Last are the texts. A word that a rule draws is a run of glyphs in the atlas of the compositor. Each glyph has its
// pen from the top left of the text, in the pixels of the window. Each rule holds the first glyph of its run and their
// count. The figures hold the entry and the advance of each figure of a value.
//
// Then come the first rule of the draw of the GUI of the game and the rule after its last. The scale of the window that
// the glyphs baked at comes next.
//
// The texts of the last frame follow. They are the glyphs at their places in the window, and the first glyph and the
// count of each text. Then come the box that they cover and the digest of their glyphs
typedef struct
{
    Reddo2dSprite sprites[REDDO2D_SPRITES];
    unsigned int sprites_count;
    unsigned int first[REDDO2D_SPRITES];
    Reddo2dSceneFrame frames[REDDO2D_REGIONS];
    unsigned int frames_count;
    embed_i32 roots[REDDO2D_REGIONS][2];
    const Reddo2dLive *live[REDDO2D_SPRITES];
    unsigned int live_frame[REDDO2D_REGIONS];
    Reddo2dSceneImage images[REDDO2D_SCENE_IMAGES];
    unsigned int images_count;
    unsigned char image_filter[REDDO2D_SCENE_IMAGES];
    unsigned int page_image[REDDO2D_MAPS][REDDO2D_PAGES];
    unsigned int tileset_image[REDDO2D_MAPS][REDDO2D_MAP_TILESETS];
    unsigned int layer_image[REDDO2D_MAPS][REDDO2D_MAP_LAYERS];
    unsigned char layer_place[REDDO2D_MAPS][REDDO2D_MAP_LAYERS];
    embed_i64 reach[REDDO2D_MAPS][REDDO2D_REACH_SIDES];
    unsigned int layer_tilemap[REDDO2D_MAPS][REDDO2D_MAP_LAYERS];
    unsigned int bases;
    unsigned int companion[REDDO2D_COMPANIONS][REDDO2D_SCENE_IMAGES];
    unsigned int light_sprite[REDDO2D_LIGHTS];
    unsigned int light_cookie[REDDO2D_LIGHTS];
    embed_u32 shadow_bit[REDDO2D_MAPS];
    unsigned int caster_sprite[REDDO2D_OBJECTS];
    unsigned int caster_cutoff[REDDO2D_OBJECTS];
    embed_u32 cutoffs[REDDO2D_OBJECTS];
    unsigned int cutoffs_count;
    Reddo2dSceneOutline *outlines;
    embed_i32 (*outline_points)[2];
    unsigned int outline_points_count;
    void *outline_cell;
    embed_u32 sprites_shown[REDDO2D_SPRITES / 32u];
    embed_u32 atlases_shown[REDDO2D_MAPS / 32u];
    unsigned int tilemaps_shown;
    Reddo2dSceneFrame drawn_frames[REDDO2D_REGIONS];
    unsigned int drawn_scale;
    unsigned int image_step[REDDO2D_SCENE_IMAGES];
    embed_u64 order[REDDO2D_INSTANCES];
    embed_u64 order_spare[REDDO2D_INSTANCES];
    CompositorLamp *lamps_gathered;
    CompositorLamp *lamps;
    embed_u64 *lamp_order;
    embed_u64 *lamp_order_spare;
    embed_u32 *lamp_light;
    CompositorPoint *lamp_points;
    CompositorEdge *edges;
    embed_u32 *edge_group;
    unsigned int lamps_room;
    unsigned int points_room;
    unsigned int edges_room;
    void *light_cell;
    void *light_room;
    embed_u64 light_room_bytes;
    CompositorGlyph text_glyphs[REDDO2D_TEXT_GLYPHS];
    unsigned int text_glyphs_count;
    unsigned int text_first[REDDO2D_EVENTS];
    unsigned int text_count[REDDO2D_EVENTS];
    embed_u32 figure_entry[REDDO2D_TEXT_FIGURES];
    embed_i32 figure_advance[REDDO2D_TEXT_FIGURES];
    embed_i32 text_baseline;
    unsigned int reddo_first;
    unsigned int reddo_end;
    unsigned int text_scale;
    CompositorGlyph laid_glyphs[REDDO2D_TEXT_GLYPHS];
    unsigned int laid_glyphs_count;
    unsigned int laid_first[REDDO2D_TEXT_RUNS];
    unsigned int laid_count[REDDO2D_TEXT_RUNS];
    unsigned int laid_runs;
    Reddo2dSceneBar laid_bars[REDDO2D_BARS];
    unsigned int laid_bars_count;
    CompositorRect laid_box;
    embed_u32 laid_digest;
} Reddo2dScene;

// The scene of `game_read` made into `scene`, from `atlases`, the atlas of each `atlas` line, and `maps`, the finished
// map of each `map` line. `lives` holds the live limbs of each atlas, and EMBED_NULL gives no sprite live limbs. The
// sort of the sprites and of the images takes cells from `owner`, which it gives back. The answer is REDDO2D_READ, or
// one of these refusals at the line of the `atlas` or `map` statement in `line_out`:
// - REDDO2D_TEXT_LONG for the name of a sprite past REDDO2D_CHAIN_BYTES, or a path past REDDO2D_MAP_PATH_BYTES.
// - REDDO2D_TABLE_FULL for more sprites, frames or images than the scene holds, or an atlas past REDDO2D_PAGES pages.
// - REDDO2D_RANGE for a turned region, or for a hexagonal map with a turned tile.
// - REDDO2D_UNKNOWN for a tileset of single images, with no image of its own.
// - REDDO2D_NO_CELL where the pool has no cell for a sort.
// - REDDO2D_NAME_UNKNOWN, at the line of the `light` statement, for a sprite light whose sprite the atlases do not
// hold.
//   Also at the line of the `object` statement, for a sprite renderer shadow caster with no mask and no sprite that
//   they hold. Also at the line of the `tilemap` statement, for a layer that is not a layer of tiles of its map.
// - REDDO2D_TWICE, at the line of the `tilemap` statement, for a second one of a layer.
unsigned int reddo2d_scene_made(const Reddo2dSceneCfg *args);
// The outlines of `scene` at each of its cutoffs, from the alpha of `images`. These are the pixels of each image of the
// scene at the scale 1. Each frame of a sprite of pixels has an outline at each cutoff. Thus a change of the sprite at
// run time finds an outline. A frame with no pixel at or above a cutoff has no outline at it.
//
// The outlines and their points take one cell from `owner`, at their count. The call gives back the cell of the
// outlines before it, and `ended` gives back this one. The trace of a frame takes one more cell from `owner`, which the
// call gives back. The answer is REDDO2D_READ, or REDDO2D_NO_CELL where the pool has no cell (scene_outline.c)
unsigned int reddo2d_scene_outlined(const Reddo2dSceneCfg *args);
// The cell of the outlines of `scene` and the cell of its lamps given back to `owner`, and the scene with neither. A
// compositor that holds the room of the lamps of the scene lights no lamp after it, until its init (scene_outline.c)
void reddo2d_scene_ended(const Reddo2dSceneCfg *args);
// The glyphs of the texts of `game_read` baked from the font `program`, each once. They bake at `size` times `scale`,
// the whole scale of the window, 1 where it is 0, and FONT_PROGRAM_PIXELS_MAX at most. They go into the atlas of
// `compositor`, and the run of each word goes into `scene`. The figures bake where a text draws a variable. The frame
// of a glyph takes one cell from `owner`, which the call gives back. The answer is REDDO2D_READ, or one of these
// refusals at the line of its rule in `line_out`:
// - REDDO2D_NAME_UNKNOWN for a character that the font does not hold.
// - REDDO2D_TABLE_FULL for more glyphs than the atlas or REDDO2D_TEXT_GLYPHS holds.
// - REDDO2D_NO_CELL where the pool has no cell for the frame.
unsigned int reddo2d_scene_texts(const Reddo2dSceneCfg *args);
// The room and the instances of `world_read` recorded into the layers of `surface` of `compositor`, from the far
// layer to the front layer. Each place is the share `alpha` of the way from its place before the step to its place
// after, in 16.16 from 0 to 1. An instance draws its frame through its image scale and its turn, both as they are after
// the step. Live limbs take them too, and live limbs with a ragdoll take the sign of the image scale alone.
//
// A game with lights gives the compositor its lamps, its blend styles and the edges of its shadow casters before the
// record (scene_light.c). They take their cell from `owner` at their counts. A region on a layer that a lamp lights
// then reads its normal map and its mask, where its image has them. The draw shows the view `seen`, or the view of the
// world where it is EMBED_NULL. The view of the world shows `margin_x` and `margin_y` more whole pixels of the room
// past each side. Each thing stands where the view of the world has it.
//
// The answer is the count of the commands that the compositor refused, 0 for a whole draw. It also counts each lamp and
// edge that the compositor refused. Where the pool has no cell for them, it counts each lamp and edge of the draw, and
// the draw lights none
unsigned int reddo2d_scene_drawn(const Reddo2dSceneCfg *args);
// The texts of the draw of the GUI of `world_read` laid into `scene` at the places of the window. The view shows at the
// whole scale `scale` with its top left at `left`, `top`, and `clip` is the view in the window. The rules of the game
// come first. Then the rules of each visible instance come, in the order of the last draw of the instances.
//
// Where the glyphs differ from the last frame, `box_out` takes the box of the texts of both frames inside `clip`. Else
// it takes an empty box. The answer is the count of the texts past REDDO2D_TEXT_RUNS or REDDO2D_TEXT_GLYPHS
unsigned int reddo2d_scene_laid(const Reddo2dSceneCfg *args);
// The texts that the last lay put into `scene` drawn over `raster` in REDDO2D_TEXT_COLOR, inside `clip`. The answer is
// the count of the texts whose glyphs the atlas of `compositor` does not hold
unsigned int reddo2d_scene_shown(const Reddo2dSceneCfg *args);
// The frame of the atlas region `region` on the image `image` into `frame_out`. Its origin is the pivot of the region,
// else the top left of the frame before the trim
void reddo2d_scene_framed(const Reddo2dSceneCfg *args);

struct Reddo2dSceneCfg
{
    Reddo2dScene *scene;
    const Reddo2dGame *game_read;
    const Reddo2dAtlas *const *atlases;
    const Reddo2dMap *const *maps;
    const Reddo2dLive *lives;
    const CellOwner *owner;
    unsigned int *line_out;
    const Reddo2dWorld *world_read;
    Compositor *compositor;
    embed_u32 surface;
    embed_i32 alpha;
    const FontProgram *program;
    unsigned int size;
    unsigned int scale;
    embed_i32 left;
    embed_i32 top;
    Raster *raster;
    CompositorRect clip;
    CompositorRect *box_out;
    const Reddo2dAtlasRegion *region;
    unsigned int image;
    Reddo2dSceneFrame *frame_out;
    const Raster *images;
    const Reddo2dSceneView *seen;
    unsigned int margin_x;
    unsigned int margin_y;
};

typedef struct
{
    unsigned int (*made)(const Reddo2dSceneCfg *args);
    unsigned int (*texts)(const Reddo2dSceneCfg *args);
    unsigned int (*drawn)(const Reddo2dSceneCfg *args);
    unsigned int (*laid)(const Reddo2dSceneCfg *args);
    unsigned int (*shown)(const Reddo2dSceneCfg *args);
    void (*framed)(const Reddo2dSceneCfg *args);
    unsigned int (*outlined)(const Reddo2dSceneCfg *args);
    void (*ended)(const Reddo2dSceneCfg *args);
} Reddo2dSceneNs;
EMBED_TABLE_LAYOUT(Reddo2dSceneNs, made, texts, drawn, laid, shown, framed, outlined, ended);
EMBED_TABLE_STORAGE Reddo2dSceneNs reddo2d_scene EMBED_UNUSED = {
    .made = reddo2d_scene_made,
    .texts = reddo2d_scene_texts,
    .drawn = reddo2d_scene_drawn,
    .laid = reddo2d_scene_laid,
    .shown = reddo2d_scene_shown,
    .framed = reddo2d_scene_framed,
    .outlined = reddo2d_scene_outlined,
    .ended = reddo2d_scene_ended,
};

#endif
