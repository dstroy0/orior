// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor.h: the layers that make the pixels of a window, and the one way that they move. A compositor holds
// surfaces, one for each window that the system shows. A surface holds six layers in a fixed order over a grid of tiles
// 64 pixels on a side. The backdrop is at the bottom and the cursor at the top. A part of the window records what it
// draws into its layer as commands.
//
// A command is a fixed record of integers and indices, with its places in 16.16 fixed point: the pixel is the value
// shifted right 16. A layer that records the same commands again changes nothing. A command that differs marks the
// tiles it covers as dirty, before and after. A rectangle on the clip ring of the surface marks its tiles too. A
// compose then makes only the dirty tiles, bottom layer to top, into the raster of the caller.
//
// A retained layer keeps the pixels of its tiles and draws a tile again only where it is dirty. A direct layer draws
// its commands straight into the raster for each tile that a compose makes. Text is a run of glyphs out of the atlas of
// the compositor. The atlas is pages of coverage bytes, and the caller bakes each glyph into them at one of four places
// across a pixel. A table finds each glyph: a range that the caller reserves at init, and a hash past it.
//
// Init places each table in the block of the caller, and a frame takes no memory. Nothing in a compositor calls back to
// its caller (compositor.c, atlas.c)
#ifndef COMPOSITOR_H
#define COMPOSITOR_H
#include "../raster/raster.h"
#include "embed_atomic.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "skyline.h"

typedef struct CompositorLimitsCfg CompositorLimitsCfg;
typedef struct CompositorInitCfg CompositorInitCfg;
typedef struct CompositorImageCfg CompositorImageCfg;
typedef struct CompositorSurfaceCfg CompositorSurfaceCfg;
typedef struct CompositorLayerCfg CompositorLayerCfg;
typedef struct CompositorFillCfg CompositorFillCfg;
typedef struct CompositorPutCfg CompositorPutCfg;
typedef struct CompositorRegionCfg CompositorRegionCfg;
typedef struct CompositorBlendCfg CompositorBlendCfg;
typedef struct CompositorCoverCfg CompositorCoverCfg;
typedef struct CompositorLightsCfg CompositorLightsCfg;
typedef struct CompositorLightRowCfg CompositorLightRowCfg;
typedef struct CompositorNormalsCfg CompositorNormalsCfg;
typedef struct CompositorLampsCfg CompositorLampsCfg;
typedef struct CompositorCastersCfg CompositorCastersCfg;
typedef struct CompositorRoomCfg CompositorRoomCfg;
typedef struct CompositorReachedCfg CompositorReachedCfg;
typedef struct CompositorBlurCfg CompositorBlurCfg;
typedef struct CompositorShadowCfg CompositorShadowCfg;
typedef struct CompositorReplayCfg CompositorReplayCfg;
typedef struct CompositorDamageCfg CompositorDamageCfg;
typedef struct CompositorComposeCfg CompositorComposeCfg;
typedef struct CompositorOverCfg CompositorOverCfg;
typedef struct CompositorGlyphsCfg CompositorGlyphsCfg;
typedef struct CompositorGlyphRangeCfg CompositorGlyphRangeCfg;
typedef struct CompositorGlyphBakeCfg CompositorGlyphBakeCfg;
typedef struct CompositorGlyphFindCfg CompositorGlyphFindCfg;
typedef struct CompositorTrianglesCfg CompositorTrianglesCfg;
typedef struct CompositorNormalCfg CompositorNormalCfg;
typedef struct CompositorCapsuleCfg CompositorCapsuleCfg;
typedef struct CompositorCapsuleRowCfg CompositorCapsuleRowCfg;
typedef struct CompositorSpriteCfg CompositorSpriteCfg;

// The layers of a surface, bottom to top: the backdrop, the glass over it, the content, the glyphs, and the effects and
// overlays. The top layer is the cursor, with the drawings at the rate of the pointer
#define COMPOSITOR_BACKDROP 0u
#define COMPOSITOR_GLASS 1u
#define COMPOSITOR_CONTENT 2u
#define COMPOSITOR_GLYPHS 3u
#define COMPOSITOR_OVERLAY 4u
#define COMPOSITOR_CURSOR 5u
#define COMPOSITOR_LAYERS 6u

// The pixels on a side of a tile and the shift that divides by them. The surfaces and the images a compositor holds
// at most; and the one fixed point: 16.16, the pixel the place shifted right 16
#define COMPOSITOR_TILE 64u
#define COMPOSITOR_TILE_SHIFT 6u
#define COMPOSITOR_SURFACES 4u
#ifndef COMPOSITOR_IMAGES
#define COMPOSITOR_IMAGES 96u
#endif
#define COMPOSITOR_FIXED_SHIFT 16
#define COMPOSITOR_FIXED(pixels_) ((embed_i32)(pixels_) * (embed_i32)65536)
#define COMPOSITOR_PIXEL(fixed_) ((fixed_) >> COMPOSITOR_FIXED_SHIFT)
#define COMPOSITOR_NONE 0xffffu
_Static_assert((1u << COMPOSITOR_TILE_SHIFT) == COMPOSITOR_TILE, "the tile shift divides by the tile's side");

// What a command draws. A fill is a rectangle in a color, with each edge pixel covered by the share that the
// rectangle covers. An image goes with its top left at the place of the command. A region is a rectangle of an image,
// tinted, turned over where its flip says, and blended by its mode. A capsule is a line with round ends in a color, as
// the round pen draws one. A sprite is a rectangle of an image through a matrix, tinted and blended as a region
#define COMPOSITOR_FILL 1u
#define COMPOSITOR_IMAGE 2u
#define COMPOSITOR_GLYPH_RUN 3u
#define COMPOSITOR_REGION 4u
#define COMPOSITOR_CAPSULE 5u
#define COMPOSITOR_SPRITE 6u

// The blend modes of a region, as the runtimes of Spine blend an image. Each works on pixels multiplied by their alpha.
// With s the source, d the target, and sa the alpha of the source, each of 255:
//   - normal: s + d(1 - sa), on each channel.
//   - additive: s + d, on each channel, at 255 at most.
//   - multiply: s·d + d(1 - sa) on the colors, and sa + da(1 - sa) on the alpha.
//   - screen: s + d(1 - s), on each channel.
#define COMPOSITOR_NORMAL 0u
#define COMPOSITOR_ADDITIVE 1u
#define COMPOSITOR_MULTIPLY 2u
#define COMPOSITOR_SCREEN 3u
#define COMPOSITOR_MODES 4u

// The bits of the flip of a region. The turn across the diagonal comes first, and it makes the rows of the source the
// columns of the region. Then the region turns over across, and then down
#define COMPOSITOR_FLIP_ACROSS 1u
#define COMPOSITOR_FLIP_DOWN 2u
#define COMPOSITOR_FLIP_DIAGONAL 4u
#define COMPOSITOR_FLIPS 7u

// the filters of a sprite: the nearest texel, or the four texels about the place by their shares
#define COMPOSITOR_FILTER_NEAREST 0u
#define COMPOSITOR_FILTER_LINEAR 1u

// The tint of a region that changes nothing: the light color opaque white, and no dark color. The two colors of a tint
// are those of the two-color tint of Spine. With t a pixel of the image, the light color l and the dark color k:
//   - the colors are (t.a - t)·k + t·l, of 255. The dark color tints the dark parts, and the light color the light.
//   - the alpha is t.a·l.a, of 255.
// The light color is BGRA multiplied by its alpha, and its alpha is the opacity of the region. The dark color is BGR
// with no alpha, and the tint multiplies it by the alpha of the light color
#define COMPOSITOR_LIGHT_NONE 0xffffffffu
#define COMPOSITOR_DARK_NONE 0x00000000u

// The ways that the triangles of a mesh read a texel of their image:
//   - color: the color multiplied by the alpha, over the target.
//   - whole: the color with an alpha of 255, whatever alpha the image has, over the target.
//   - kept: the four channels as the image has them, in the place of the pixel of the target.
//   - weighed: the four channels by the alpha of another image at the same UV, over the target.
#define COMPOSITOR_TEXELS_COLOR 0u
#define COMPOSITOR_TEXELS_WHOLE 1u
#define COMPOSITOR_TEXELS_KEPT 2u
#define COMPOSITOR_TEXELS_WEIGHED 3u

// The most lights over a surface. The widest box of a blur, in pixels: three boxes of it blur by a sigma near 127
#define COMPOSITOR_LIGHTS 4u
#define COMPOSITOR_BOX_WIDEST 255u

// A light over a surface. Its place across and down is in the pixels of the surface, and its height is in pixels above
// the plane. Its color is BGR, and its strength scales the color, 1.0 for a full light
typedef struct
{
    float x;
    float y;
    float z;
    float strength;
    embed_u32 color;
} CompositorLight;

// The kinds of a lamp, as Unity names its 2D lights. A global lamp lights each pixel of its layers the same. A spot has
// a reach and a cone. A freeform lamp fills a polygon and fades over a band round it. A sprite lamp takes its shape and
// its colors from a rectangle of an image. A mesh lamp lights its triangles whole, with no falloff, as the mesh of a
// Light2DProvider of Unity does
#define COMPOSITOR_LAMP_GLOBAL 0u
#define COMPOSITOR_LAMP_SPOT 1u
#define COMPOSITOR_LAMP_FREEFORM 2u
#define COMPOSITOR_LAMP_SPRITE 3u
#define COMPOSITOR_LAMP_MESH 4u
#define COMPOSITOR_LAMP_KINDS 5u

// How a lamp joins the lamps of its blend style before it: their sum, or a blend by its own attenuation
#define COMPOSITOR_OVERLAP_ADDITIVE 0u
#define COMPOSITOR_OVERLAP_ALPHA_BLEND 1u

// How a lamp reads the normal maps: not at all, or with the light at its normal distance over the plane. Accurate takes
// the way to the light at each pixel. Fast blends the ways at the corners of the whole box of the lamp. Unity takes
// them at the vertices of the mesh of the light
#define COMPOSITOR_NORMALS_OFF 0u
#define COMPOSITOR_NORMALS_FAST 1u
#define COMPOSITOR_NORMALS_ACCURATE 2u

// The blend styles of a surface, and the channel of the mask image that a style reads: none, red, green, blue, alpha
#define COMPOSITOR_STYLES 4u

// the most sets of rendering layers whose light a lit tile keeps at once
#define COMPOSITOR_LIGHT_SETS 8u
#define COMPOSITOR_MASK_NONE 0u
#define COMPOSITOR_MASK_RED 1u
#define COMPOSITOR_MASK_GREEN 2u
#define COMPOSITOR_MASK_BLUE 3u
#define COMPOSITOR_MASK_ALPHA 4u

// The part of a command in the shadows of the lamps, as the passes of Unity's Shadow2D shader give it. A command that
// takes shadows is no caster's renderer. An unshadowed command is the renderer of a caster without self shadows, and a
// self command the renderer of a caster with self shadows. Each layer that a lamp lights holds three planes under each
// lamp with shadows:
//   - the self plane, the greatest cover of the self commands at each pixel.
//   - the stencil, 1 where an unshadowed command has an alpha of its cutoff or more, and more than 0.
//   - the unshadow plane, the sum of the cover of the unshadowed commands, 1 at most.
// The planes cover every command of the layer, of each role. Off the stencil, the shadow is the greatest of the self
// plane and the shadows that each caster projects. On the stencil, it is the greatest of the self plane and the
// shadows of the casters without self shadows, times 1 less the unshadow plane
#define COMPOSITOR_SHADOW_TAKES 0u
#define COMPOSITOR_SHADOW_UNSHADOWED 1u
#define COMPOSITOR_SHADOW_SELF 2u

// A lamp over a surface, a 2D light of Unity. All places and sides are in the pixels of the surface, with y down.
//
// It holds its kind, the bits of the layers that it lights, its blend style and how it joins the lamps before it. Its
// color is 0xAARRGGBB with no premultiply. Its light is the color times `intensity` times the alpha of the color.
//
// A spot has its place and the way it faces as a unit vector. It has its inner and outer radius, and its inner and
// outer angle in degrees. An inner angle of 360 lights all round. `falloff_strength` is from 0 to 1, and a greater
// strength falls off faster.
//
// A freeform lamp has its points `first_point` on, `point_count` of them, in the point table of the surface. Its band
// is `falloff` pixels wide. A mesh lamp has its points in the same way, three for each triangle, and no band. A sprite
// lamp reads the rectangle of `image` from `source_x`, `source_y`, `width` by `height` texels. That rectangle covers
// the box from `left`, `top`, `wide` by `high` pixels. A lamp does not use the flips of a region.
//
// A spot, a freeform lamp or a mesh lamp with `cookie` 1 reads that rectangle too, as the Light2D material of Unity
// samples a texture by UV0. Its box then turns about its middle with the way that the lamp faces, and the lamp faces up
// in the box as it lies. A place outside the box takes the nearest texel. The cookie multiplies the color and the share
// of the lamp. A sprite lamp with `cookie` 1 turns its box in the same way, and it lights nothing past that box.
//
// `shadow_strength` is the share of the light that the casters block, 0 for no shadow. `shadow_softness` widens the
// edge of a shadow, from 0 to 1, and `shadow_falloff` shapes that edge. `volume` is the strength of the light in empty
// space, and `volume_shadow` is the share of it that the casters block. Then come the normal mode and the height of the
// light over the plane for the normal maps.
//
// `shadow_color` is 0x00RRGGBB. In a shadow, each channel of the light mixes toward its product with the shadow color,
// by the share that the shadow blocks. Black gives the plain shadow. `volume_color` is 0x00RRGGBB, the
// color of the light in empty space. The intensity and the alpha of the color scale it.
//
// The last fields are the Shadow2D material of Unity. A shadow ends `shadow_length` pixels past the edge that casts
// it, and 0 gives a shadow to the end of the light. `shadow_back` is the share of that length where the shadow falls
// to 0 at its end, from 0 to 1. A shadow way that is not zero sends every shadow that way, as from a sun. A zero way
// sends each shadow away from the lamp.
//
// `rendering` holds the bits of the rendering layers of the lamp, 0 for each layer. The lamp lights a region or a
// capsule only where the two share a bit, or where either is 0. The light of the lamp in empty space has no such test
typedef struct
{
    embed_u32 kind;
    embed_u32 layers;
    embed_u32 style;
    embed_u32 overlap;
    embed_u32 color;
    float intensity;
    float x;
    float y;
    float facing_x;
    float facing_y;
    float inner_radius;
    float outer_radius;
    float inner_angle;
    float outer_angle;
    float falloff;
    float falloff_strength;
    embed_u32 first_point;
    embed_u32 point_count;
    embed_u32 image;
    embed_u32 source_x;
    embed_u32 source_y;
    embed_u32 width;
    embed_u32 height;
    float left;
    float top;
    float wide;
    float high;
    float shadow_strength;
    float shadow_softness;
    float shadow_falloff;
    float volume;
    float volume_shadow;
    embed_u32 normals;
    float normal_distance;
    embed_u32 cookie;
    embed_u32 shadow_color;
    embed_u32 volume_color;
    float shadow_length;
    float shadow_way_x;
    float shadow_way_y;
    float shadow_back;
    embed_u32 rendering;
} CompositorLamp;
_Static_assert(EMBED_SIZEOF(CompositorLamp) == 168u, "a lamp is 168 bytes of 4-byte fields, with no padding");

// A point of a freeform lamp, in the pixels of the surface
typedef struct
{
    float x;
    float y;
} CompositorPoint;

// A blend style of a surface: the share of its light that multiplies the color and the share that adds to it. Then
// the channel of the mask that scales the light, and whether the mask counts from 1 down
typedef struct
{
    float multiplicative;
    float additive;
    embed_u32 channel;
    embed_u32 inverted;
} CompositorStyle;

// An edge of a shadow caster, from x0, y0 to x1, y1 in the pixels of the surface. The outside of the caster is at the
// right of the way from the first end to the second, as the screen shows it. It acts on the layers of `layers`. Where
// `cast` is 1, the edge projects a shadow away from each lamp, from either of its faces. Where `self` is 1, its caster
// has self shadows, and its shadow does not fall on the stencil.
//
// The shape of the edge is the closed outline of the `count` edges from the edge `first` of the edges given. A count
// of 0 names no shape. Where `fills` is 1, the shape is the renderer of a caster with no command. Its inside then goes
// into the planes of each layer of `layers`, as a self command or an unshadowed command of full cover goes
typedef struct
{
    float x0;
    float y0;
    float x1;
    float y1;
    embed_u32 layers;
    embed_u32 cast;
    embed_u32 self;
    embed_u32 fills;
    embed_u32 first;
    embed_u32 count;
} CompositorEdge;

// The terms of an edge that reaches a tile, made once for the tile, for a lamp at a point. They are the unit ways from
// the lamp to the two ends of the edge. `light_side` is the side of the edge's line where the lamp stands. `orient` is
// 1 where the way to the second end turns toward +y from the way to the first, else -1
typedef struct
{
    float first_x;
    float first_y;
    float second_x;
    float second_y;
    float light_side;
    float orient;
} CompositorWedge;

// A pixel of a normal map, as the tools of sprite art write it. Red is the way across, green is the way up the image,
// and blue is the way out of the plane. Each byte is 128 plus 127 times its share of the unit length. The flat normal
// points out of the plane
#define COMPOSITOR_FLAT 0xff8080ffu

// The places across a pixel where the atlas holds a glyph, a quarter of a pixel apart. The place is (x >> 14) & 3 of
// its 16.16 x. Then come the contrast bands that lift the text of a run. Then come the most glyph ranges that a
// compositor reserves, and the entry that is no glyph
#define COMPOSITOR_PHASES 4u
#define COMPOSITOR_PHASE(fixed_) ((embed_u32)((fixed_) >> 14) & 3u)
#define COMPOSITOR_BANDS 4u
#define COMPOSITOR_RANGES 8u
#define COMPOSITOR_NO_GLYPH 0xffffffffu

// A command as a layer records it. Each field has a fixed width, and no field is a pointer. A list of commands is plain
// data that a caller can write out and record again.
//
// It holds the type, and the color, BGRA multiplied by its alpha. It holds the place and the size in 16.16, for a run
// the box that its glyphs cover. For an image or a region it holds the handle of the image. For a run it holds the
// first of its glyphs in the list of the layer, and how many glyphs it has. It holds the digest of the glyphs of a run,
// which differs for a run with other glyphs. Then it holds the first and last tile that it covers across and down.
//
// A region holds more. Its color is the light color of its tint, and `dark` is the dark color. It holds the top left
// of its rectangle in the image, its blend mode, and its flip. Its size is that of the drawn region. Thus a region with
// the diagonal flip has the height of its rectangle as its width. Then it holds the handle of its normal map plus 1, or
// 0 for none.
//
// The lights of the surface light a region with a normal map. A layer that a lamp lights reads the map for its lamps
// instead. Last a region holds the handle of its mask plus 1, or 0 for none. The normal map and the mask have the
// layout of the image. Each other command holds 0 in those fields.
//
// A capsule holds the box that it covers in its place and its size, and its radius in `count`, in 16.16. Its line
// goes from the top of the box to the bottom, each end the radius and half a pixel in from the edges. The bit
// COMPOSITOR_FLIP_ACROSS of its flip puts the top end at the right. It does not use the other bits.
//
// A sprite holds the fields of a region but the flip, and the box that it covers in its place and its size. Its matrix
// does the work of each flip, the diagonal too. Its filter is in `count`. `inverse` is the inverse of its matrix, the
// way back from a pixel to its texel. `from_x` and `from_y` are the place in its rectangle of the top left of the first
// pixel of the box. `reach_x` and `reach_y` are the texels that it covers across and down, and `source_width` and
// `source_height` the sides of its rectangle.
//
// A region, a sprite and a capsule hold more on a layer that a lamp lights. `rendering` holds the bits of their
// rendering layers, 0 for each layer. `unlit` is 1 where the lamps do not light them. `shadow` is their part in the
// shadows, a code of COMPOSITOR_SHADOW_*. `cutoff` is the least alpha of the stencil of an unshadowed command, from 0
// to 255. `caster_layers` holds the bits of the layers whose planes the command goes into, 0 for its own layer alone
typedef struct
{
    embed_u32 type;
    embed_u32 color;
    embed_i32 x;
    embed_i32 y;
    embed_i32 width;
    embed_i32 height;
    embed_u32 image;
    embed_u32 count;
    embed_u32 digest;
    embed_u16 tile_left;
    embed_u16 tile_top;
    embed_u16 tile_right;
    embed_u16 tile_bottom;
    embed_u32 dark;
    embed_u16 source_x;
    embed_u16 source_y;
    embed_u8 mode;
    embed_u8 flip;
    embed_u16 normals;
    embed_u32 mask;
    embed_u32 rendering;
    embed_u8 shadow;
    embed_u8 unlit;
    embed_u8 cutoff;
    embed_u8 caster_layers;
    float inverse[4];
    float from_x;
    float from_y;
    float reach_x;
    float reach_y;
    embed_u16 source_width;
    embed_u16 source_height;
} CompositorCommand;
_Static_assert(EMBED_SIZEOF(CompositorCommand) == 104u, "a command is 104 bytes on every target, with no padding");

// A glyph of a run: its pen on the baseline in 16.16, and its entry in the atlas, baked at the place its x falls on
typedef struct
{
    embed_i32 x;
    embed_i32 y;
    embed_u32 entry;
} CompositorGlyph;
_Static_assert(EMBED_SIZEOF(CompositorGlyph) == 12u, "a run's glyph is 12 bytes on every target");

// A glyph in the atlas. It holds its key, the face, size, place and glyph packed, and its page and its box on the page.
// It holds the top left of its box from the pen, left of it and above the baseline. It holds its advance in 16.16, and
// whether the atlas holds it yet
typedef struct
{
    embed_u64 key;
    embed_u16 page;
    embed_u16 x;
    embed_u16 y;
    embed_u16 width;
    embed_u16 height;
    embed_i16 left;
    embed_i16 top;
    embed_i32 advance;
    embed_u32 baked;
} CompositorGlyphEntry;

// A range of glyphs that the compositor reserves at init. It holds its face and size, its first glyph and how many.
// It holds the first of its entries, four a glyph, one for each place across a pixel
typedef struct
{
    embed_u32 face;
    embed_u32 size;
    embed_u32 first;
    embed_u32 count;
    embed_u32 base;
} CompositorGlyphRange;

// An atlas page. It holds its skyline (skyline.h), and when a run last drew from it. It holds whether a reserved range
// keeps the compositor from a release of it
typedef struct
{
    Skyline skyline;
    embed_atomic_u32 stamp;
    int pinned;
} CompositorPage;

// A rectangle in pixels on the clip ring
typedef struct
{
    embed_i32 x;
    embed_i32 y;
    embed_i32 width;
    embed_i32 height;
} CompositorRect;

// What a lamp reaches on one layer. `box` is the box that it lights in the pixels of the surface, cut to the surface.
// `tiles` counts in tiles. It holds each tile whose light the lamp changes, with the reach of a texel of the light.
// `edges` is the count of the caster edges that can shadow the box, 0 for a lamp with no shadows
typedef struct
{
    CompositorRect box;
    CompositorRect tiles;
    embed_u32 edges;
} CompositorReached;

// The steps of the light of a lit layer that a profile times. The planes are the shadow planes and the normals of a
// tile. The field is the light of the lamps over a tile. The color puts that light on the pixels of the commands. The
// volume adds the light of the lamps in empty space
#define COMPOSITOR_PROFILE_PLANES 0u
#define COMPOSITOR_PROFILE_FIELD 1u
#define COMPOSITOR_PROFILE_COLOR 2u
#define COMPOSITOR_PROFILE_VOLUME 3u
#define COMPOSITOR_PROFILE_STEPS 4u

// What a lamp gives at a pixel before the normals and the planes of a layer. It is the share of its light and the color
// of its cookie. Then come the greatest shadow of the edges, and the greatest shadow of the edges with no self shadows
typedef struct
{
    float share;
    float red;
    float green;
    float blue;
    float cast;
    float cast_other;
} CompositorReach;

// The place of the light of a lamp over a tile of a layer. It is the digest of what the light comes from, and the light
// tile that holds it, plus 1, or 0 for none
typedef struct
{
    embed_u64 digest;
    embed_u32 tile;
} CompositorLightPlace;

// A light tile, one word that the workers of a compose take by a compare and swap. The low half is the place that it
// serves, plus 1, or 0 for none. The high half is the stamp of the last compose that read it
typedef struct
{
    embed_atomic_u64 use;
} CompositorLightTile;

// A profile of the composes of a compositor: the clock that the caller gives, in nanoseconds, and the time of each
// step. Then come the count of the lamps that lit a tile, and the count of those whose light the tile kept. Each
// compose adds its times and counts, and the caller sets them to 0
typedef struct
{
    unsigned long long (*clock_ns)(void);
    unsigned long long ns[COMPOSITOR_PROFILE_STEPS];
    embed_u32 lamps_lit;
    embed_u32 lamps_kept;
} CompositorProfile;

// the most workers that make the tiles of a surface at once
#define COMPOSITOR_LANES 16u

// The work of a lit tile, which one worker of a compose holds alone. It holds the pixels of one command and the
// normals, four floats a pixel. It holds the light of each blend style over the tile, three floats a pixel. It holds
// the self plane, the stencil and the unshadow plane, three floats a pixel. It holds the texels of the light.
//
// Then comes what each lamp gives over a tile, which the layers of the tile share, with the digest of each. Then come
// the lamps and the edges that reach the tile, with the terms of each edge, in the room of the lamps. Last come the
// times of the worker, and the profile that takes them, EMBED_NULL for none
typedef struct
{
    embed_u32 *lamp_pixels;
    float *lamp_normals;
    float *lamp_field;
    float *lamp_planes;
    float *lamp_texels;
    CompositorReach *lamp_reach;
    embed_u64 *reach_digest;
    embed_u32 *lamp_reaching;
    embed_u32 *edge_reaching;
    embed_u32 *edge_block;
    CompositorWedge *edge_wedge;
    CompositorProfile timed;
    CompositorProfile *profile;
} CompositorLane;

// The sizes of a compositor. They are the widest and tallest surface, and the most commands that a layer records. Then
// come the rectangles that the clip ring of a surface holds before it folds. Then come the retained tiles of all the
// surfaces together. Then come the side of an atlas page in pixels, a power of 2 no more than 4096, and how many pages.
// Then come the glyphs that the atlas holds, and the glyphs that the runs of a layer hold together.
//
// Then comes `lit`, the count of sets of rendering layers whose light a lit tile keeps at once, from 1 to
// COMPOSITOR_LIGHT_SETS. It is 0 where no lamp lights the layers, and then the compositor takes no work of a lit tile.
// More sets than `lit` on one layer give the same pixels, as the tile makes the light of a set again. The lamps, the
// freeform points and the caster edges go in a room that the caller gives (compositor_lamp.roomed).
//
// Then comes `light_tiles`, the light tiles that keep the light of the lamps from one compose to the next, about 51 KB
// each. It is 0 for a compositor that keeps no light. Fewer light tiles than the lamps need give the same pixels.
//
// Then comes `workers`, the threads that make the tiles of a lit surface at once, the caller among them. It is
// COMPOSITOR_LANES at most, and 0 is the same as 1. Each worker takes work of its own, about 1.6 MB. Any count gives
// the same pixels.
//
// Last comes `surfaces`, the surfaces that the compositor has room for, from the first one. 0 is COMPOSITOR_SURFACES of
// them. The commands take most of a block, and each surface has room for its own. A surface past the count does not
// open
struct CompositorLimitsCfg
{
    embed_u32 width_max;
    embed_u32 height_max;
    embed_u32 commands_max;
    embed_u32 ring_max;
    embed_u32 tiles_max;
    embed_u32 atlas_side;
    embed_u32 atlas_pages;
    embed_u32 glyphs_max;
    embed_u32 items_max;
    embed_u32 lit;
    embed_u32 light_tiles;
    embed_u32 workers;
    embed_u32 surfaces;
};

// A layer of a surface. It holds the commands that it recorded last and the commands that it records now, with how many
// of each. It holds whether it records now.
//
// It holds its pool indices: the retained tile of each cell in the pool, COMPOSITOR_NONE for none. It holds its
// dirty tiles, a bit for each, which a retained layer draws again. It holds the glyphs of its runs, shown and recorded
typedef struct
{
    CompositorCommand *shown;
    CompositorCommand *recorded;
    embed_u32 shown_count;
    embed_u32 recorded_count;
    int recording;
    embed_u16 *slots;
    embed_u64 *dirty;
    CompositorGlyph *glyphs_shown;
    CompositorGlyph *glyphs_recorded;
    embed_u32 glyphs_shown_count;
    embed_u32 glyphs_recorded_count;
} CompositorLayer;

// A surface. It holds whether it is open, its size in pixels and in tiles, and the color under the backdrop. It holds
// which layers keep their pixels, a bit for each, and the tiles that its clip ring marked, a bit for each. It holds its
// clip ring and how many rectangles that holds, the words of a set of tile bits, and its layers. Then it holds the
// lights over it, how many, and the color of the light that falls on each pixel from no place.
//
// Last it holds its lamps with the box that each reaches, its freeform points and its caster edges, with how many of
// each. It holds its blend styles, and the bits of the layers that a lamp lights. Then it holds the HDR emulation scale
// of its light, or 0 where the light is not kept. Last is the render scale of its light, 1 where the light is whole
typedef struct
{
    int open;
    embed_u32 width;
    embed_u32 height;
    embed_u32 columns;
    embed_u32 rows;
    embed_u32 clear;
    embed_u32 retained;
    embed_u64 *dirty;
    CompositorRect *ring;
    embed_u32 ring_count;
    embed_u32 words;
    CompositorLayer layer[COMPOSITOR_LAYERS];
    CompositorLight light[COMPOSITOR_LIGHTS];
    embed_u32 lights;
    embed_u32 ambient;
    CompositorLamp *lamp;
    CompositorRect *lamp_box;
    embed_u32 lamps;
    CompositorPoint *point;
    embed_u32 points;
    CompositorEdge *edge;
    embed_u32 edges;
    CompositorStyle style[COMPOSITOR_STYLES];
    embed_u32 lamp_layers;
    float hdr_scale;
    float light_scale;
} CompositorSurface;

// An image a command puts: its pixels, BGRA multiplied by their alpha, row after row of its width
typedef struct
{
    const embed_u32 *pixels;
    embed_u32 width;
    embed_u32 height;
} CompositorImage;

// A compositor. It holds its limits, the pool of retained tiles and its stack of free tiles, its surfaces and its
// images.
//
// It holds its atlas. That is the coverage bytes of the pages, the pages, and the glyph entries. It is the hash of the
// entries past the ranges, with its mask. It is also the ranges and how many. It is the contrast tables that lift a
// run, a byte of coverage to a byte for each band. Then is the stamp that each compose moves on.
//
// Then come the lanes and how many of them, and the list of the tiles that a compose makes. All surfaces share them.
//
// Then comes the light that the lamps keep (compositor_kept.c). It is a place for each lamp of a tile, a record of each
// light tile, and the pixels of the light tiles. It is the count of the tiles of the largest surface, and the light
// tile that the next lamp asks. It is also the stamp that each new image moves on.
//
// Then comes the room of the lamps. The room holds the lamps with their boxes, the points and the edges of each
// surface, at the counts that it names. The caller owns the block of the room. Last is the profile that each compose
// adds its times to, EMBED_NULL for none. A step that several workers do at once adds the mean of their times
typedef struct
{
    CompositorLimitsCfg limits;
    embed_u32 *pool;
    embed_u16 *free_tiles;
    embed_u32 free_count;
    CompositorSurface surface[COMPOSITOR_SURFACES];
    CompositorImage image[COMPOSITOR_IMAGES];
    unsigned char *coverage;
    CompositorPage *page;
    CompositorGlyphEntry *entry;
    embed_u32 *hash;
    embed_u32 hash_mask;
    CompositorGlyphRange range[COMPOSITOR_RANGES];
    embed_u32 ranges;
    embed_u32 reserved;
    unsigned char contrast[COMPOSITOR_BANDS][256];
    embed_u32 stamp;
    CompositorLane lane[COMPOSITOR_LANES];
    embed_u32 lanes;
    embed_u32 *made_cell;
    CompositorLightPlace *light_place;
    CompositorLightTile *light_tile;
    float *light_pool;
    embed_u32 light_cells;
    embed_atomic_u32 light_next;
    embed_u32 image_stamp;
    void *room;
    embed_u32 lamps_room;
    embed_u32 points_room;
    embed_u32 edges_room;
    CompositorProfile *profile;
} Compositor;

// the bytes of the block a compositor needs for `limits`, 0 where a limit is 0 or the tiles pass COMPOSITOR_NONE
embed_u64 compositor_bytes(const CompositorLimitsCfg *args);
// the compositor placed in `block` of `bytes` for `limits`, every surface shut: 1, or 0 where the block is short
int compositor_init(const CompositorInitCfg *args);
// the image `image` named for the pixels given, or forgotten where they are EMBED_NULL: 1, or 0 for a handle past the
// table
int compositor_image(const CompositorImageCfg *args);
// the surface `surface` opened `width` by `height` over `clear`. The layers in `retained` keep their pixels, and each
// tile is dirty. The result is 1, or 0 where the size passes the limits or the retained tiles are too few. When the
// surface shuts, its tiles go back to the pool
int compositor_surface_open(const CompositorSurfaceCfg *args);
void compositor_surface_shut(const CompositorSurfaceCfg *args);
// the layer `layer` of `surface` starts to record, with an empty list. The second call ends the record. It compares
// the recorded list with the list that it records over, command by command. Each command that differs marks the
// tiles of both as dirty. The result is how many tiles it marked
void compositor_record_begin(const CompositorLayerCfg *args);
embed_u32 compositor_record_end(const CompositorLayerCfg *args);
// a rectangle `width` by `height` at x, y, all in 16.16, recorded filled in `color`: 1, or 0 where the layer does not
// record or its list is full. An empty rectangle records nothing and is 1
int compositor_fill(const CompositorFillCfg *args);
// the image `image` recorded with its top left at x, y in 16.16, without its fraction. The result is 1, or 0 as for a
// fill, or where the handle names no image
int compositor_put(const CompositorPutCfg *args);
// The rectangle of the image `image` from `source_x`, `source_y`, `width` by `height` pixels, recorded with its top
// left at x, y in 16.16, without its fraction. It goes through the tint of `light` and `dark`, turns over as `flip`
// says, and blends by `mode`. With COMPOSITOR_FLIP_DIAGONAL it draws `height` pixels across and `width` pixels down.
//
// Where `lit` is 1, the image `normals` is its normal map, and the lights of the surface light it through that map.
// Where `masked` is 1, the image `mask` is its mask for the blend styles of the lamps. The normal map and the mask turn
// with the region at each flip.
//
// `shadow`, `cutoff` and `caster_layers` are its part in the shadows, as the command holds them. `rendering` holds the
// bits of its rendering layers, 0 for each layer. Where `unlit` is 1, the lamps do not light it, as the Unlit material
// of Unity draws a sprite.
//
// The result is 1, or 0 as for a fill. It is 0 where the handle names no image. It is 0 where the rectangle passes the
// image or a side of 65535. It is 0 for a mode or a flip past its table. It is 0 where a region is lit and `normals`
// names no image of the size of `image`, and the same for a mask. It is 0 for a shadow role past its table, a cutoff
// past 255, or a layer past the layers
int compositor_region(const CompositorRegionCfg *args);
// The rectangle of the image `image` from `source_x`, `source_y`, `width` by `height` texels, recorded through a
// matrix. `x`, `y` is the place on the surface of the top left of the rectangle, in pixels. `matrix` gives the way of
// one texel in pixels: across the image in 0 and 2, and down the image in 1 and 3. The sprite covers `reach_x` by
// `reach_y` texels, and the rectangle repeats inside them. A pixel takes its texel through `filter`, a code of
// COMPOSITOR_FILTER_*.
//
// The tint, the mode, the normal map, the mask, the shadows, `rendering` and `unlit` are as for a region. The lamps of
// the surface light a sprite, and its normals turn with it. The lights of the surface do not light it.
//
// The result is 1, or 0 as for a region. It is 0 for a filter past its table, a rectangle with a side of 0, or a reach
// past 16777216 texels. A sprite of no area, or with no pixel from the first one to 32766, records nothing and is 1
// (compositor_sprite.c)
int compositor_sprite(const CompositorSpriteCfg *args);
// The line from x0, y0 to x1, y1 with round ends `radius` from it, all in 16.16, recorded in `color`. A pixel takes the
// share of the color that the distance from its middle to the edge gives, from 0 to 1. A line of no length is a disc.
// `shadow`, `cutoff`, `caster_layers`, `rendering` and `unlit` are as for a region.
//
// The result is 1, or 0 as for a fill. It is 0 where the radius is below 0, or where a place or a side of the box
// passes 32767 pixels. It is 0 for a shadow part that a region refuses
int compositor_capsule(const CompositorCapsuleCfg *args);
// `count` pixels of the capsule from `from_x`, `from_y` to `to_x`, `to_y` with the radius `radius` into `pixels`. The
// middle of the first pixel is at x, y, and the next pixels go across. Each pixel is `color` times its share. The call
// does four at a time in a vector where the target has one. The scalar form does one at a time and gives the same
// pixels
void compositor_capsule_row(const CompositorCapsuleRowCfg *args);
void compositor_capsule_row_scalar(const CompositorCapsuleRowCfg *args);
// The lights over `surface` set to the `count` of `lights`, with the light `ambient` from no place. Each tile of each
// lit region is dirty. The result is 1, or 0 where the count passes COMPOSITOR_LIGHTS or the surface is not open
int compositor_lights(const CompositorLightsCfg *args);
// `count` pixels lit in place: each color times the ambient light and the light that falls on its normal. Then each
// light adds a glint where the normal mirrors it to the eye. A color stays at its alpha at most. The first pixel is at
// x, y of the surface, the next pixels across. The call does four at a time in a vector where the target has one. The
// scalar form does one at a time and gives the same pixels
void compositor_light_row(const CompositorLightRowCfg *args);
void compositor_light_row_scalar(const CompositorLightRowCfg *args);
// The lamps over `surface` set to the `count` of `lamps`, in the order that they light, the least light order first.
// The freeform lamps read their places from the `point_count` of `points`. `styles` holds COMPOSITOR_STYLES blend
// styles. Where it is EMBED_NULL, the styles are those of a new 2D renderer of Unity. They are multiply, additive,
// multiply with the red mask, and additive with the red mask. The call marks the tiles that each changed lamp reaches,
// before and after.
//
// Where `hdr_scale` is not 0, it is the HDR emulation scale of Unity. The light of each style is then kept from 0 to
// `hdr_scale` and stepped to 255 levels of it, as a light texture of 8 bits holds it.
//
// Where `light_scale` is not 0, it is the light render scale of Unity, from 1/16 to 1. A side of the light texture has
// the whole part of the side times the scale, 1 at least. The lamps then light the center of each texel. Each pixel
// blends the four texels about it. A command that changes then marks the tiles within a texel of it too.
//
// The result is 1, or 0 with no change where the surface is not open or a count passes its limit. It is 0 where a lamp
// has a kind, a style, an overlap or a normal mode past its table. It is 0 for an HDR emulation scale past 1 to 32767
// that is not 0, and for a light render scale past 1/16 to 1 that is not 0. It is 0 where its points pass the points
// given, or where a sprite lamp names no image or a rectangle past it
int compositor_lamps(const CompositorLampsCfg *args);
// The caster edges over `surface` set to the `count` of `edges`. For each edge that changed, the call marks the tiles
// that its old shadow and its new shadow reach. The result is 1, or 0 with no change where the surface is not open or
// the count passes its limit
int compositor_casters(const CompositorCastersCfg *args);
// What the lamp `lamp` of `surface` reaches on the layer `layer`, into `reached_out`. The compositor holds the places
// of its edges among the edges of the surface in `edge_reaching`, until the next compose or the next call. The result
// is 1, or 0 where the surface is not open, or the lamp is not there or does not light the layer
int compositor_lamp_reached(const CompositorReachedCfg *args);
// the bytes of a room of `lamps` lamps, `points` points and `edges` edges for each surface
embed_u64 compositor_lamp_room_bytes(const CompositorRoomCfg *args);
// The room of the lamps of `compositor` placed in `block` of `bytes`, at `lamps`, `points` and `edges`. The block is
// apart from the room before it. The lamps, boxes, points and edges of each surface go over into it, and the call then
// keeps nothing of the room before it. An EMBED_NULL block with counts of 0 leaves the compositor with no room. The
// result is 1, or 0 with no change. The call refuses a compositor that is not lit, a short block, or a count below what
// a surface holds
int compositor_lamp_roomed(const CompositorRoomCfg *args);
// The attenuation of a lamp at `share`, 0 to 1, with the falloff strength `strength`, 0 to 1. It is the falloff curve
// of Unity: `share` to the power ln(1 - b) / ln(b), with b = (127 * strength + 64) / 256
float compositor_lamp_falloff(float share, float strength);
// The normal map of a field of heights, the alpha of `heights`. The slope of a pixel is half the step of the heights
// on its two sides, times `depth`. A height past the field is 0
void compositor_normals(const CompositorNormalsCfg *args);
// The bytes of the work that a blur of `width` by `height` takes
embed_u64 compositor_blur_bytes(const CompositorBlurCfg *args);
// The pixels blurred in place by three boxes, near to a Gaussian of `sigma`. Where `apart` is 1, `sigma` blurs across
// and `sigma_down` blurs down. The pixels past the edges are clear. The result is 1, or 0 where the work is short or a
// box passes COMPOSITOR_BOX_WIDEST. A sigma below 0.5 changes nothing on its way.
//
// The call does each pixel in a vector where the target has one. The scalar form gives the same pixels
int compositor_blur(const CompositorBlurCfg *args);
int compositor_blur_scalar(const CompositorBlurCfg *args);
// The shadow of `source` in `target`: `color` times the alpha of each pixel, then blurred as a blur of `sigma`
int compositor_shadow(const CompositorShadowCfg *args);
// a run of `count` glyphs recorded in `color`, with the pens and entries of its glyphs copied into the list of the
// layer. The result is 1, or 0 where the layer does not record, its lists are full, or an entry is not in the atlas
int compositor_glyphs(const CompositorGlyphsCfg *args);
// `count` commands recorded as the caller gives them, a list that another layer recorded, with the `glyph_count`
// glyphs that its runs draw. The result is 1, or 0 where they do not fit. The call finds the tiles of each command
// again for this surface
int compositor_replay(const CompositorReplayCfg *args);
// The glyphs `first` on, `count` of them, of `face` at `size`, reserved in the table. The table finds a glyph of the
// range by its place in it, with no hash. The result is 1, or 0 where the ranges or the entries are full. The
// compositor never lets go of the pages that hold its glyphs
int compositor_glyph_range(const CompositorGlyphRangeCfg *args);
// The glyph put into the atlas from `coverage`, `width` by `height` bytes row after row, at the place `phase` across a
// pixel. The result is its entry. It is COMPOSITOR_NO_GLYPH where no page has room after the release of the page
// with the oldest use. The call writes over a glyph that it finds again. Where the new box fits in the old one, it
// writes in the old box. Else it takes a new box, and the old box's room stays used until its page goes
embed_u32 compositor_glyph_bake(const CompositorGlyphBakeCfg *args);
// the entry of a glyph baked at the place `phase`, COMPOSITOR_NO_GLYPH where it is not
embed_u32 compositor_glyph_find(const CompositorGlyphFindCfg *args);
// the rectangle `rect` pushed on the surface's clip ring: its tiles are dirty at the next compose
void compositor_damage(const CompositorDamageCfg *args);
// the dirty tiles of `surface` made into `raster`, of the size of the surface. The result is how many tiles the call
// made. Each tile is clean after. Where `made_out` is not EMBED_NULL, it takes the box of the tiles made, empty for
// none
embed_u32 compositor_compose(const CompositorComposeCfg *args);
// The run of `count` glyphs in `color` drawn straight over `raster`, inside `clip` and the raster, as a compose draws a
// run. No surface records it, and no tile goes dirty. The result is 1, or 0 where an entry is not in the atlas
int compositor_glyphs_over(const CompositorGlyphsCfg *args);
// `count` pixels of `source` put over `target`, both multiplied by their alpha. The call does four at a time in a
// vector where the target has one. The scalar form does one at a time and gives the same pixels
void compositor_over(const CompositorOverCfg *args);
void compositor_over_scalar(const CompositorOverCfg *args);
// `count` pixels of `source` through the tint of `light` and `dark`, then blended over `target` by `mode`. Each pixel
// of both has its colors multiplied by its alpha. The call does four at a time in a vector where the target has one.
// The scalar form does one at a time and gives the same pixels
void compositor_blend_row(const CompositorBlendCfg *args);
void compositor_blend_row_scalar(const CompositorBlendCfg *args);
// `count` pixels of `target`, each multiplied by its alpha, kept by the share of `cover` at its place, 0 to 1. Each
// channel rounds as the blend rounds it
void compositor_covered_row(const CompositorCoverCfg *args);
// The `count` / 3 triangles of a mesh drawn over `target` from the image `source` (compositor_mesh.c). `triangles`
// holds three places of vertices for each triangle. A vertex has its x and y in `positions`, in pixels of the target,
// and its u and v in `uvs`, each 0 to 1 across the image. A pixel takes the color of the image at the UV of its center.
//
// Where `linear` is 1, the color is the mix of the four nearest texels, else the nearest texel. A UV past an edge of
// the image takes the texel at that edge. Where `premultiplied` is 0, the call multiplies each texel by its alpha.
// `texels` is a way of COMPOSITOR_TEXELS_COLOR to COMPOSITOR_TEXELS_WEIGHED, and only the first reads `premultiplied`.
//
// The last alone reads `weights` and `turn`. The alpha of `weights` is the share of each texel. Thus the target keeps
// the sum of the texels by their shares. Where `turn` is not EMBED_NULL, each texel is a normal, and it takes the turn
// first. `turn` holds the way to the right across the image and the way down it, x then y, each of length 1.
//
// `smoothing` is a word of RASTER_SMOOTHED (raster_smooth.h), 0 for none. A color then goes by it and not by `linear`.
// `sample` moves the place that a triangle must hold from the center of a pixel, x then y, in 256ths of a pixel. The
// color stays that of the center, as in the multisample of a GPU.
//
// Where `culled` is 1, the call leaves out a triangle that shows the back of the image. Its vertices go the other way
// around on the target than in the image.
//
//
// The target has its colors multiplied by its alpha. The result is 1, or 0 with no pixel drawn. It is 0 where the
// count is no multiple of 3, a place passes `vertices`, the image is empty, or a vertex lies past 65535 pixels
int compositor_triangles(const CompositorTrianglesCfg *args);
// The normal `normal` of an image turned by `turn`, as compositor_triangles turns it. Its red is the way to the right
// from 0x01 to 0xff, and its green is the way up. The blue and the alpha stay
embed_u32 compositor_normal_turned(const CompositorNormalCfg *args);

struct CompositorInitCfg
{
    Compositor *compositor;
    CompositorLimitsCfg limits;
    void *block;
    embed_u64 bytes;
};

struct CompositorImageCfg
{
    Compositor *compositor;
    embed_u32 image;
    const embed_u32 *pixels;
    embed_u32 width;
    embed_u32 height;
};

struct CompositorSurfaceCfg
{
    Compositor *compositor;
    embed_u32 surface;
    embed_u32 width;
    embed_u32 height;
    embed_u32 clear;
    embed_u32 retained;
};

struct CompositorLayerCfg
{
    Compositor *compositor;
    embed_u32 surface;
    embed_u32 layer;
};

struct CompositorFillCfg
{
    Compositor *compositor;
    embed_u32 surface;
    embed_u32 layer;
    embed_i32 x;
    embed_i32 y;
    embed_i32 width;
    embed_i32 height;
    embed_u32 color;
};

struct CompositorPutCfg
{
    Compositor *compositor;
    embed_u32 surface;
    embed_u32 layer;
    embed_i32 x;
    embed_i32 y;
    embed_u32 image;
};

struct CompositorRegionCfg
{
    Compositor *compositor;
    embed_u32 surface;
    embed_u32 layer;
    embed_i32 x;
    embed_i32 y;
    embed_u32 image;
    embed_u32 source_x;
    embed_u32 source_y;
    embed_u32 width;
    embed_u32 height;
    embed_u32 light;
    embed_u32 dark;
    embed_u32 mode;
    embed_u32 flip;
    int lit;
    embed_u32 normals;
    int masked;
    embed_u32 mask;
    embed_u32 shadow;
    embed_u32 cutoff;
    embed_u32 caster_layers;
    embed_u32 rendering;
    int unlit;
};

struct CompositorSpriteCfg
{
    Compositor *compositor;
    embed_u32 surface;
    embed_u32 layer;
    double x;
    double y;
    double matrix[4];
    double reach_x;
    double reach_y;
    embed_u32 image;
    embed_u32 source_x;
    embed_u32 source_y;
    embed_u32 width;
    embed_u32 height;
    embed_u32 filter;
    embed_u32 light;
    embed_u32 dark;
    embed_u32 mode;
    int lit;
    embed_u32 normals;
    int masked;
    embed_u32 mask;
    embed_u32 shadow;
    embed_u32 cutoff;
    embed_u32 caster_layers;
    embed_u32 rendering;
    int unlit;
};

struct CompositorCapsuleCfg
{
    Compositor *compositor;
    embed_u32 surface;
    embed_u32 layer;
    embed_i32 x0;
    embed_i32 y0;
    embed_i32 x1;
    embed_i32 y1;
    embed_i32 radius;
    embed_u32 color;
    embed_u32 shadow;
    embed_u32 cutoff;
    embed_u32 caster_layers;
    embed_u32 rendering;
    int unlit;
};

struct CompositorCapsuleRowCfg
{
    embed_u32 *pixels;
    embed_u32 count;
    float x;
    float y;
    float from_x;
    float from_y;
    float to_x;
    float to_y;
    float radius;
    embed_u32 color;
};

struct CompositorLightsCfg
{
    Compositor *compositor;
    embed_u32 surface;
    const CompositorLight *lights;
    embed_u32 count;
    embed_u32 ambient;
};

struct CompositorLightRowCfg
{
    embed_u32 *pixels;
    const embed_u32 *normals;
    embed_u32 count;
    float x;
    float y;
    embed_u32 flip;
    const CompositorLight *lights;
    embed_u32 light_count;
    embed_u32 ambient;
};

struct CompositorLampsCfg
{
    Compositor *compositor;
    embed_u32 surface;
    const CompositorLamp *lamps;
    embed_u32 count;
    const CompositorPoint *points;
    embed_u32 point_count;
    const CompositorStyle *styles;
    float hdr_scale;
    float light_scale;
};

struct CompositorCastersCfg
{
    Compositor *compositor;
    embed_u32 surface;
    const CompositorEdge *edges;
    embed_u32 count;
};

struct CompositorReachedCfg
{
    Compositor *compositor;
    embed_u32 surface;
    embed_u32 lamp;
    embed_u32 layer;
    CompositorReached *reached_out;
};

struct CompositorRoomCfg
{
    Compositor *compositor;
    void *block;
    embed_u64 bytes;
    embed_u32 lamps;
    embed_u32 points;
    embed_u32 edges;
};

struct CompositorNormalsCfg
{
    embed_u32 *normals;
    const embed_u32 *heights;
    embed_u32 width;
    embed_u32 height;
    embed_u32 stride;
    float depth;
};

struct CompositorBlurCfg
{
    embed_u32 *pixels;
    embed_u32 width;
    embed_u32 height;
    embed_u32 stride;
    embed_u32 *work;
    embed_u64 work_bytes;
    float sigma;
    float sigma_down;
    embed_u32 apart;
};

struct CompositorShadowCfg
{
    embed_u32 *target;
    const embed_u32 *source;
    embed_u32 width;
    embed_u32 height;
    embed_u32 stride;
    embed_u32 *work;
    embed_u64 work_bytes;
    float sigma;
    embed_u32 color;
};

struct CompositorBlendCfg
{
    embed_u32 *target;
    const embed_u32 *source;
    embed_u32 count;
    embed_u32 light;
    embed_u32 dark;
    embed_u32 mode;
};

struct CompositorGlyphsCfg
{
    Compositor *compositor;
    embed_u32 surface;
    embed_u32 layer;
    embed_u32 color;
    const CompositorGlyph *glyphs;
    embed_u32 count;
    Raster *raster;
    CompositorRect clip;
};

struct CompositorGlyphRangeCfg
{
    Compositor *compositor;
    embed_u32 face;
    embed_u32 size;
    embed_u32 first;
    embed_u32 count;
};

struct CompositorGlyphBakeCfg
{
    Compositor *compositor;
    embed_u32 face;
    embed_u32 size;
    embed_u32 glyph;
    embed_u32 phase;
    const unsigned char *coverage;
    embed_u32 width;
    embed_u32 height;
    embed_i32 left;
    embed_i32 top;
    embed_i32 advance;
};

struct CompositorGlyphFindCfg
{
    const Compositor *compositor_read;
    embed_u32 face;
    embed_u32 size;
    embed_u32 glyph;
    embed_u32 phase;
};

struct CompositorReplayCfg
{
    Compositor *compositor;
    embed_u32 surface;
    embed_u32 layer;
    const CompositorCommand *commands;
    embed_u32 count;
    const CompositorGlyph *glyphs;
    embed_u32 glyph_count;
};

struct CompositorDamageCfg
{
    Compositor *compositor;
    embed_u32 surface;
    CompositorRect rect;
};

struct CompositorComposeCfg
{
    Compositor *compositor;
    embed_u32 surface;
    Raster *raster;
    CompositorRect *made_out;
};

struct CompositorOverCfg
{
    embed_u32 *target;
    const embed_u32 *source;
    embed_u32 count;
};

struct CompositorTrianglesCfg
{
    Raster *target;
    const Raster *source;
    const float *positions;
    const float *uvs;
    const embed_u32 *triangles;
    embed_u32 vertices;
    embed_u32 count;
    int linear;
    int premultiplied;
    embed_u32 texels;
    const Raster *weights;
    const float *turn;
    embed_u32 smoothing;
    embed_i32 sample[2];
    int culled;
};

struct CompositorNormalCfg
{
    embed_u32 normal;
    const float *turn;
};

struct CompositorCoverCfg
{
    embed_u32 *target;
    const float *cover;
    embed_u32 count;
};

typedef struct
{
    embed_u64 (*bytes)(const CompositorLimitsCfg *args);
    int (*init)(const CompositorInitCfg *args);
    int (*image)(const CompositorImageCfg *args);
    embed_u32 (*compose)(const CompositorComposeCfg *args);
    void (*damage)(const CompositorDamageCfg *args);
} CompositorNs;
EMBED_TABLE_LAYOUT(CompositorNs, bytes, init, image, compose, damage);
EMBED_TABLE_STORAGE CompositorNs compositor_compositor EMBED_UNUSED = {
    .bytes = compositor_bytes,
    .init = compositor_init,
    .image = compositor_image,
    .compose = compositor_compose,
    .damage = compositor_damage,
};

typedef struct
{
    int (*open)(const CompositorSurfaceCfg *args);
    void (*shut)(const CompositorSurfaceCfg *args);
} CompositorSurfaceNs;
EMBED_TABLE_LAYOUT(CompositorSurfaceNs, open, shut);
EMBED_TABLE_STORAGE CompositorSurfaceNs compositor_surface EMBED_UNUSED = {
    .open = compositor_surface_open,
    .shut = compositor_surface_shut,
};

typedef struct
{
    void (*begin)(const CompositorLayerCfg *args);
    embed_u32 (*end)(const CompositorLayerCfg *args);
    int (*fill)(const CompositorFillCfg *args);
    int (*put)(const CompositorPutCfg *args);
    int (*region)(const CompositorRegionCfg *args);
    int (*replay)(const CompositorReplayCfg *args);
    int (*glyphs)(const CompositorGlyphsCfg *args);
    int (*capsule)(const CompositorCapsuleCfg *args);
    int (*sprite)(const CompositorSpriteCfg *args);
} CompositorRecordNs;
EMBED_TABLE_LAYOUT(CompositorRecordNs, begin, end, fill, put, region, replay, glyphs, capsule, sprite);
EMBED_TABLE_STORAGE CompositorRecordNs compositor_compositor_record EMBED_UNUSED = {
    .begin = compositor_record_begin,
    .end = compositor_record_end,
    .fill = compositor_fill,
    .put = compositor_put,
    .region = compositor_region,
    .replay = compositor_replay,
    .glyphs = compositor_glyphs,
    .capsule = compositor_capsule,
    .sprite = compositor_sprite,
};

typedef struct
{
    void (*row)(const CompositorCapsuleRowCfg *args);
    void (*row_scalar)(const CompositorCapsuleRowCfg *args);
} CompositorCapsuleNs;
EMBED_TABLE_LAYOUT(CompositorCapsuleNs, row, row_scalar);
EMBED_TABLE_STORAGE CompositorCapsuleNs compositor_capsule_table EMBED_UNUSED = {
    .row = compositor_capsule_row,
    .row_scalar = compositor_capsule_row_scalar,
};

typedef struct
{
    int (*range)(const CompositorGlyphRangeCfg *args);
    embed_u32 (*bake)(const CompositorGlyphBakeCfg *args);
    embed_u32 (*find)(const CompositorGlyphFindCfg *args);
    int (*over)(const CompositorGlyphsCfg *args);
} CompositorAtlasNs;
EMBED_TABLE_LAYOUT(CompositorAtlasNs, range, bake, find, over);
EMBED_TABLE_STORAGE CompositorAtlasNs compositor_atlas EMBED_UNUSED = {
    .range = compositor_glyph_range,
    .bake = compositor_glyph_bake,
    .find = compositor_glyph_find,
    .over = compositor_glyphs_over,
};

typedef struct
{
    void (*over)(const CompositorOverCfg *args);
    void (*over_scalar)(const CompositorOverCfg *args);
    void (*row)(const CompositorBlendCfg *args);
    void (*row_scalar)(const CompositorBlendCfg *args);
    void (*covered)(const CompositorCoverCfg *args);
} CompositorBlendNs;
EMBED_TABLE_LAYOUT(CompositorBlendNs, over, over_scalar, row, row_scalar, covered);
EMBED_TABLE_STORAGE CompositorBlendNs compositor_blend EMBED_UNUSED = {
    .over = compositor_over,
    .over_scalar = compositor_over_scalar,
    .row = compositor_blend_row,
    .row_scalar = compositor_blend_row_scalar,
    .covered = compositor_covered_row,
};

typedef struct
{
    int (*set)(const CompositorLightsCfg *args);
    void (*row)(const CompositorLightRowCfg *args);
    void (*row_scalar)(const CompositorLightRowCfg *args);
    void (*normals)(const CompositorNormalsCfg *args);
} CompositorLightNs;
EMBED_TABLE_LAYOUT(CompositorLightNs, set, row, row_scalar, normals);
EMBED_TABLE_STORAGE CompositorLightNs compositor_light EMBED_UNUSED = {
    .set = compositor_lights,
    .row = compositor_light_row,
    .row_scalar = compositor_light_row_scalar,
    .normals = compositor_normals,
};

typedef struct
{
    int (*set)(const CompositorLampsCfg *args);
    int (*casters)(const CompositorCastersCfg *args);
    float (*falloff)(float share, float strength);
    embed_u64 (*room_bytes)(const CompositorRoomCfg *args);
    int (*roomed)(const CompositorRoomCfg *args);
    int (*reached)(const CompositorReachedCfg *args);
} CompositorLampNs;
EMBED_TABLE_LAYOUT(CompositorLampNs, set, casters, falloff, room_bytes, roomed, reached);
EMBED_TABLE_STORAGE CompositorLampNs compositor_lamp EMBED_UNUSED = {
    .set = compositor_lamps,
    .casters = compositor_casters,
    .falloff = compositor_lamp_falloff,
    .room_bytes = compositor_lamp_room_bytes,
    .roomed = compositor_lamp_roomed,
    .reached = compositor_lamp_reached,
};

typedef struct
{
    embed_u64 (*bytes)(const CompositorBlurCfg *args);
    int (*blur)(const CompositorBlurCfg *args);
    int (*blur_scalar)(const CompositorBlurCfg *args);
    int (*shadow)(const CompositorShadowCfg *args);
} CompositorBlurNs;
EMBED_TABLE_LAYOUT(CompositorBlurNs, bytes, blur, blur_scalar, shadow);
EMBED_TABLE_STORAGE CompositorBlurNs compositor_blur_table EMBED_UNUSED = {
    .bytes = compositor_blur_bytes,
    .blur = compositor_blur,
    .blur_scalar = compositor_blur_scalar,
    .shadow = compositor_shadow,
};

typedef struct
{
    int (*triangles)(const CompositorTrianglesCfg *args);
    embed_u32 (*normal_turned)(const CompositorNormalCfg *args);
} CompositorMeshNs;
EMBED_TABLE_LAYOUT(CompositorMeshNs, triangles, normal_turned);
EMBED_TABLE_STORAGE CompositorMeshNs compositor_mesh EMBED_UNUSED = {
    .triangles = compositor_triangles,
    .normal_turned = compositor_normal_turned,
};

#endif
