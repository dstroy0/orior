// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scene_light.c: the lamps and the shadow casters of a draw. Each global light of the game is one lamp. Each instance
// in the world whose object names a light of another kind carries one lamp, at its place between the steps. The scales
// and the turn of the instance move the place of its lamp, the points of the lamp and the box of a sprite. Its
// direction takes the turn and the mirror alone, and its radius and its falloff keep their pixels. A key of the light
// that names a variable takes that variable of the instance.
//
// The lamps sort once by their light order, the least first. Then the casters come, inside the box that the lamps with
// shadows reach. All places go to the pixels of the window.
//
// A collider caster gives the four edges of the box of its mask. A sprite renderer caster gives the edges of the
// outline of its mask (scene_outline.c). A shape editor caster gives the edges of its points. The trim edge of a
// caster moves its edges in first.
//
// The casting option of each caster sets which edges cast and which shadow their own renderer. The casters of one
// composite group cast the outline of their union. A tile with the flag `shadow` gives each side of its cell that no
// other such tile covers. The grid of the map gives those sides (map_grid.h)
#include "../../base/arith/arith.h"
#include "map_grid.h"
#include "memoria_operor/memoria_operor.h"
#include "scene_internal.h"

_Static_assert((REDDO2D_LIGHT_GLOBAL == COMPOSITOR_LAMP_GLOBAL) && (REDDO2D_LIGHT_SPOT == COMPOSITOR_LAMP_SPOT) &&
                   (REDDO2D_LIGHT_FREEFORM == COMPOSITOR_LAMP_FREEFORM) &&
                   (REDDO2D_LIGHT_SPRITE == COMPOSITOR_LAMP_SPRITE) && (REDDO2D_LIGHT_MESH == COMPOSITOR_LAMP_MESH),
               "a kind of a light is the kind of its lamp");
_Static_assert((REDDO2D_OVERLAP_ADDITIVE == COMPOSITOR_OVERLAP_ADDITIVE) &&
                   (REDDO2D_OVERLAP_ALPHA_BLEND == COMPOSITOR_OVERLAP_ALPHA_BLEND),
               "an overlap of a light is the overlap of its lamp");
_Static_assert((REDDO2D_NORMALS_DISABLED == COMPOSITOR_NORMALS_OFF) &&
                   (REDDO2D_NORMALS_FAST == COMPOSITOR_NORMALS_FAST) &&
                   (REDDO2D_NORMALS_ACCURATE == COMPOSITOR_NORMALS_ACCURATE),
               "a normal mode of a light is the normal mode of its lamp");
_Static_assert((REDDO2D_STYLES == COMPOSITOR_STYLES) && (REDDO2D_CHANNEL_ALPHA == COMPOSITOR_MASK_ALPHA),
               "the blend styles of a game are the blend styles of a surface");

// the whole of a value in 16.16, and the radians of a degree
#define LIGHT_ONE 65536.0f
#define LIGHT_RADIANS ((float)ARITH_PI / 180.0f)

// Twice the least area in square pixels of the window that a trimmed shape keeps to cast. Then the nudge in pixels
// that the test of a part of a cut edge takes out of its own shape. Last is the least gap between two cuts of an edge
#define LIGHT_LEAST_AREA 0.01f
#define LIGHT_NUDGE (1.0f / 64.0f)
#define LIGHT_CUT_GAP 1.0e-6f

// the least and the most value in 16.16
#define LIGHT_LEAST ((embed_i32)(-2147483647 - 1))
#define LIGHT_MOST ((embed_i32)2147483647)

// the rounds of a gather at most: a room at the old counts, then at the counts of the casters, then at their cuts
#define LIGHT_ROUNDS 3u

// the light render scale of a game with no line of it, as a new 2D renderer of Unity has it
#define LIGHT_SCALE_DEFAULT 0.5f

// The gather of a draw. It holds the view and its scale. Then it holds the count of the lamps, of their points and of
// the edges. A gather counts each of them, and it puts only those inside the room of the scene. Last is the box that
// the lamps with shadows reach. It is the left, top, right and bottom in the pixels of the window, with 1 where a lamp
// reaches one
typedef struct
{
    const SceneView *view;
    float scale;
    unsigned int lamps;
    unsigned int points;
    unsigned int edges;
    float reach[4];
    int reached;
} LightGather;

// The place of an instance for its light and its caster. First its place in the window. Then the way of a pixel across
// in 0 and 2 of `matrix`, and of a pixel down in 1 and 3, as scene_matrix gives them. `turn` has the same ways at a
// length of 1.
//
// `size` has the size of each scale. `up` is the way up of the instance with its turn and no mirror. `plain` is 1 where
// the instance has a scale of 1 or -1 and no turn
typedef struct
{
    float x;
    float y;
    float matrix[4];
    float turn[4];
    float size[2];
    float up[2];
    int plain;
} LightPlace;

// the place of a light or a box that no instance moves
static const LightPlace s_still = {
    0.0f, 0.0f, {1.0f, 0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f, 1.0f}, {1.0f, 1.0f}, {0.0f, -1.0f}, 1};

// a value in 16.16 as a float
static float light_float(embed_i32 value)
{
    return (float)value / LIGHT_ONE;
}

// the code of a value of a table, which a value holds in 16.16
static embed_u32 light_code(embed_i32 value)
{
    // a code of a table is a small whole number, 0 or more
    return (embed_u32)(value >> REDDO2D_FIXED_SHIFT);
}

// the place `place` of the room in 16.16 as a place of the window in pixels, from the place `view` of the view
static float light_window(const LightGather *gather, embed_i32 place, embed_i32 view)
{
    // an edge of a box can lie at the end of 32 bits, and thus the difference takes 64
    return ((float)((embed_i64)place - (embed_i64)view) / LIGHT_ONE) * gather->scale;
}

// The place of the row `row` between the steps, in the window of `gather`. The ways of its matrix go times `scale`
static LightPlace light_placed(const LightGather *gather, unsigned int row, float scale)
{
    const SceneView *const view = gather->view;
    const Reddo2dWorld *const world = view->world;
    const float across = (world->image_xscale[row] < 0) ? -1.0f : 1.0f;
    const float down = (world->image_yscale[row] < 0) ? -1.0f : 1.0f;
    const float cosine = light_float(world->turn_cosine[row]);
    const float sine = light_float(world->turn_sine[row]);
    const float rise_cosine = light_float(world->rise_cosine[row]);
    const float rise_sine = light_float(world->rise_sine[row]);
    LightPlace place = {
        .x = light_window(gather, scene_between(world->xprevious[row], world->x[row], view->alpha), view->view_x),
        .y = light_window(gather, scene_between(world->yprevious[row], world->y[row], view->alpha), view->view_y),
        .turn = {across * cosine, down * rise_sine, -across * sine, down * rise_cosine},
        .size = {across * light_float(world->image_xscale[row]), down * light_float(world->image_yscale[row])},
        .up = {-rise_sine, -rise_cosine},
        .plain = scene_plain(world, row)};
    scene_matrix(world, row, place.matrix);
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        place.matrix[at] *= scale;
    }
    return place;
}

// the box from `left`, `top` to `right`, `bottom` added to the box that the lamps with shadows reach
static void light_reached(LightGather *gather, float left, float top, float right, float bottom)
{
    const float box[4] = {left, top, right, bottom};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        const int least = at < 2u;
        const int past = least ? (box[at] < gather->reach[at]) : (box[at] > gather->reach[at]);
        gather->reach[at] = (!gather->reached || past) ? box[at] : gather->reach[at];
    }
    gather->reached = 1;
}

// The points of the freeform or mesh `light` after the points of the gather, through the matrix of `place`. They go
// into the scene where `put` is 1. The box of the points and the band of `falloff` pixels goes into `box`
static void light_points_put(LightGather *gather, const Reddo2dLight *light, const LightPlace *place, float falloff,
                             int put, float box[4])
{
    const Reddo2dGame *const game = gather->view->world->game;
    for (unsigned int at = 0u; at < light->points; at += 1u)
    {
        const Reddo2dLightPoint *const from = &game->light_points[light->point_first + at];
        const float x = light_float(from->x);
        const float y = light_float(from->y);
        const CompositorPoint point = {place->x + (((place->matrix[0] * x) + (place->matrix[1] * y)) * gather->scale),
                                       place->y + (((place->matrix[2] * x) + (place->matrix[3] * y)) * gather->scale)};
        if (put)
        {
            gather->view->scene->lamp_points[gather->points + at] = point;
        }
        box[0] = ((at == 0u) || (point.x < box[0])) ? point.x : box[0];
        box[1] = ((at == 0u) || (point.y < box[1])) ? point.y : box[1];
        box[2] = ((at == 0u) || (point.x > box[2])) ? point.x : box[2];
        box[3] = ((at == 0u) || (point.y > box[3])) ? point.y : box[3];
    }
    box[0] -= falloff;
    box[1] -= falloff;
    box[2] += falloff;
    box[3] += falloff;
}

// The box of the points of the freeform or mesh `light` and of its band of `falloff` pixels, into `box`. It is in the
// pixels of the window, from the place of the light. It has the size of each scale, and no turn and no mirror
static void light_points_sized(const LightGather *gather, const Reddo2dLight *light, const LightPlace *place,
                               float falloff, float box[4])
{
    const Reddo2dGame *const game = gather->view->world->game;
    for (unsigned int at = 0u; at < light->points; at += 1u)
    {
        const Reddo2dLightPoint *const from = &game->light_points[light->point_first + at];
        const float x = place->size[0] * light_float(from->x) * gather->scale;
        const float y = place->size[1] * light_float(from->y) * gather->scale;
        box[0] = ((at == 0u) || (x < box[0])) ? x : box[0];
        box[1] = ((at == 0u) || (y < box[1])) ? y : box[1];
        box[2] = ((at == 0u) || (x > box[2])) ? x : box[2];
        box[3] = ((at == 0u) || (y > box[3])) ? y : box[3];
    }
    box[0] -= falloff;
    box[1] -= falloff;
    box[2] += falloff;
    box[3] += falloff;
}

// The box of `lamp` that turns about its middle, from the box `sized` that light_points_sized gives. The middle of the
// box takes the turn and the mirror of `place`, and its sides keep their lengths
static void light_box_turned(CompositorLamp *lamp, const LightPlace *place, const float sized[4])
{
    const float middle_x = 0.5f * (sized[0] + sized[2]);
    const float middle_y = 0.5f * (sized[1] + sized[3]);
    lamp->cookie = 1u;
    lamp->wide = sized[2] - sized[0];
    lamp->high = sized[3] - sized[1];
    lamp->left = place->x + (place->turn[0] * middle_x) + (place->turn[1] * middle_y) - (0.5f * lamp->wide);
    lamp->top = place->y + (place->turn[2] * middle_x) + (place->turn[3] * middle_y) - (0.5f * lamp->high);
}

// The image and the rectangle of a drawn frame of the sprite `sprite` of the scene on `lamp`. The frame is the whole
// part of the image index `image` in 16.16. It keeps to the frames of the sprite, as the draw of a sprite keeps it
static const Reddo2dSceneFrame *light_frame_put(const Reddo2dScene *scene, unsigned int sprite, embed_i32 image,
                                                CompositorLamp *lamp)
{
    // a sprite has far fewer than 32768 frames
    const embed_i32 last = (embed_i32)scene->sprites[sprite].frames - 1;
    const embed_i32 whole = image >> REDDO2D_FIXED_SHIFT;
    const embed_i32 shown = (whole < 0) ? 0 : ((whole > last) ? last : whole);
    // the frame is from 0 to the last, and it is not below 0
    const Reddo2dSceneFrame *const frame = &scene->drawn_frames[scene->first[sprite] + (unsigned int)shown];
    lamp->image = frame->image;
    lamp->source_x = frame->source_x;
    lamp->source_y = frame->source_y;
    lamp->width = frame->width;
    lamp->height = frame->height;
    return frame;
}

// The cookie of the sprite light `index` on `lamp`: the frame of its sprite that the image index `image` shows. It
// covers the box of the frame from the place of the lamp. With a turn or a scale, the box turns about its middle, and
// the lamp faces up as the turn gives it. The box along the axes that holds it goes into `box`
static void light_cookie_put(const LightGather *gather, unsigned int index, embed_i32 image, CompositorLamp *lamp,
                             const LightPlace *place, float box[4])
{
    const Reddo2dScene *const scene = gather->view->scene;
    const Reddo2dSceneFrame *const frame = light_frame_put(scene, scene->light_sprite[index], image, lamp);
    // the sides of the frame in pixels of the window, inside its page at the scale of the window
    const unsigned int step = scene->image_step[frame->image];
    const embed_i32 width = (embed_i32)(frame->width * step);
    const embed_i32 height = (embed_i32)(frame->height * step);
    if (!place->plain)
    {
        const float sized[4] = {place->size[0] * (float)frame->left, place->size[1] * (float)frame->top,
                                place->size[0] * ((float)frame->left + (float)width),
                                place->size[1] * ((float)frame->top + (float)height)};
        light_box_turned(lamp, place, sized);
        lamp->facing_x = place->up[0];
        lamp->facing_y = place->up[1];
        const float lean_x = arith_abs_f32(lamp->facing_x);
        const float lean_y = arith_abs_f32(lamp->facing_y);
        const float half_wide = 0.5f * ((lamp->wide * lean_y) + (lamp->high * lean_x));
        const float half_high = 0.5f * ((lamp->wide * lean_x) + (lamp->high * lean_y));
        const float middle_x = lamp->left + (0.5f * lamp->wide);
        const float middle_y = lamp->top + (0.5f * lamp->high);
        box[0] = middle_x - half_wide;
        box[1] = middle_y - half_high;
        box[2] = middle_x + half_wide;
        box[3] = middle_y + half_high;
        return;
    }
    const embed_i32 left = (place->turn[0] < 0.0f) ? -(frame->left + width) : frame->left;
    const embed_i32 top = (place->turn[3] < 0.0f) ? -(frame->top + height) : frame->top;
    lamp->left = place->x + (float)left;
    lamp->top = place->y + (float)top;
    lamp->wide = (float)width;
    lamp->high = (float)height;
    box[0] = lamp->left;
    box[1] = lamp->top;
    box[2] = lamp->left + lamp->wide;
    box[3] = lamp->top + lamp->high;
}

// The least and the most of each value of a light in 16.16, as the read of a light holds them. A value that names a
// variable keeps to them in the draw. The inner radius and the inner angle also keep to their outer values
static const embed_i32 s_value_range[REDDO2D_LIGHT_VALUES][2] = {
    {0, REDDO2D_FIXED(1)},     {0, LIGHT_MOST},           {0, REDDO2D_FIXED(REDDO2D_STYLES - 1u)},
    {LIGHT_LEAST, LIGHT_MOST}, {LIGHT_LEAST, LIGHT_MOST}, {0, LIGHT_MOST},
    {0, LIGHT_MOST},           {0, REDDO2D_FIXED(360)},   {0, REDDO2D_FIXED(360)},
    {LIGHT_LEAST, LIGHT_MOST}, {0, LIGHT_MOST},           {0, REDDO2D_FIXED(1)},
    {LIGHT_LEAST, LIGHT_MOST}, {0, REDDO2D_FIXED(1)},     {0, REDDO2D_FIXED(1)},
    {0, REDDO2D_FIXED(1)},     {0, REDDO2D_FIXED(1)},     {0, REDDO2D_FIXED(1)},
    {LIGHT_LEAST, LIGHT_MOST}, {0, LIGHT_MOST},           {0, LIGHT_MOST},
    {LIGHT_LEAST, LIGHT_MOST}, {LIGHT_LEAST, LIGHT_MOST}, {0, REDDO2D_FIXED(1)},
    {0, REDDO2D_FIXED(1)},     {0, REDDO2D_FIXED(1)},     {LIGHT_LEAST, LIGHT_MOST},
    {LIGHT_LEAST, LIGHT_MOST}, {LIGHT_LEAST, LIGHT_MOST},
};

// the value `value` kept from `least` to `most`
static embed_i32 light_kept(embed_i32 value, embed_i32 least, embed_i32 most)
{
    return (value < least) ? least : ((value > most) ? most : value);
}

// The values of the light of the object of the row `row` into `value`. Each key that names a variable takes that
// variable of the row, kept to the range of the key. A blend style and an order take the whole part. The answer is
// `value`, or the values of the light where no key names a variable
static const embed_i32 *light_bound(const Reddo2dWorld *world, unsigned int row, const Reddo2dObject *object,
                                    embed_i32 value[REDDO2D_LIGHT_VALUES])
{
    const Reddo2dLight *const light = &world->game->lights[object->lamp];
    if (light->binds == 0u)
    {
        return light->value;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = value, .src = light->value, .bytes = EMBED_SIZEOF(light->value));
    for (unsigned int bind = 0u; bind < light->binds; bind += 1u)
    {
        const unsigned int key = light->bound_key[bind];
        const embed_i32 read = EMBED_CALL(reddo2d_world.value, Reddo2dWorldCfg, .world_read = world, .row = row,
                                          .variable = object->light_variable[bind]);
        const int whole = (key == REDDO2D_LIGHT_BLEND_STYLE) || (key == REDDO2D_LIGHT_ORDER);
        // the mask takes the fraction off, toward the least, as a floor does
        const embed_i32 taken = whole ? (embed_i32)((embed_u32)read & ~(embed_u32)0xffffu) : read;
        value[key] = light_kept(taken, s_value_range[key][0], s_value_range[key][1]);
    }
    value[REDDO2D_LIGHT_INNER_RADIUS] =
        light_kept(value[REDDO2D_LIGHT_INNER_RADIUS], 0, value[REDDO2D_LIGHT_OUTER_RADIUS]);
    value[REDDO2D_LIGHT_INNER_ANGLE] =
        light_kept(value[REDDO2D_LIGHT_INNER_ANGLE], 0, value[REDDO2D_LIGHT_OUTER_ANGLE]);
    return value;
}

// The lamp of the light `index` of the game with the values `value` and the image index `image`, at the place `place`
// of the window. The lamp and its points go into the scene where they fit in its room. The gather counts them in every
// case. A sprite or a mesh of no area lights nothing, and it gives no lamp
static void light_put(LightGather *gather, unsigned int index, const embed_i32 *value, embed_i32 image,
                      const LightPlace *place)
{
    Reddo2dScene *const scene = gather->view->scene;
    const Reddo2dLight *const light = &gather->view->world->game->lights[index];
    const int faced = (light->kind == REDDO2D_LIGHT_SPRITE) || (light->kind == REDDO2D_LIGHT_MESH);
    if (faced && ((place->size[0] == 0.0f) || (place->size[1] == 0.0f)))
    {
        return;
    }
    const int freeform = light->kind == REDDO2D_LIGHT_FREEFORM;
    const int pointed = freeform || (light->kind == REDDO2D_LIGHT_MESH);
    const unsigned int points = pointed ? light->points : 0u;
    const int put = (gather->lamps < scene->lamps_room) && ((gather->points + points) <= scene->points_room);
    const float scale = gather->scale;
    const float turn = light_float(value[REDDO2D_LIGHT_DIRECTION]) * LIGHT_RADIANS;
    // an alpha from 0 to 1 is a byte once scaled and rounded
    const embed_u32 alpha = (embed_u32)((light_float(value[REDDO2D_LIGHT_ALPHA]) * 255.0f) + 0.5f);
    const int shadows = value[REDDO2D_LIGHT_SHADOWS] != 0;
    // the bits of a color go as they are
    const embed_u32 color = (embed_u32)value[REDDO2D_LIGHT_COLOR] & 0x00ffffffu;
    // The alpha of a shadow scales its strength, and the side softness scales the softness at its sides. An aimed
    // light sends its shadows at its angle, turned with the instance as its direction is
    const float strength =
        light_float(value[REDDO2D_LIGHT_SHADOW_STRENGTH]) * light_float(value[REDDO2D_LIGHT_SHADOW_ALPHA]);
    const float softness = light_float(value[REDDO2D_LIGHT_SHADOW_SOFTNESS]);
    const int aimed = value[REDDO2D_LIGHT_SHADOW_AIMED] != 0;
    const float aim = light_float(value[REDDO2D_LIGHT_SHADOW_ANGLE]) * LIGHT_RADIANS;
    // a global light of Unity lights every rendering layer, and the 0 of a lamp is each layer
    const embed_u32 rendering = (light->kind == REDDO2D_LIGHT_GLOBAL) ? 0u : light->rendering;
    const float *const way = place->turn;
    CompositorLamp made = {
        .kind = light->kind,
        .layers = light->layers,
        .style = light_code(value[REDDO2D_LIGHT_BLEND_STYLE]),
        .overlap = light_code(value[REDDO2D_LIGHT_OVERLAP]),
        .color = (alpha << 24u) | color,
        .intensity = light_float(value[REDDO2D_LIGHT_INTENSITY]),
        .x = place->x,
        .y = place->y,
        .facing_x = (way[0] * arith_cos_f32(turn)) - (way[1] * arith_sin_f32(turn)),
        .facing_y = (way[2] * arith_cos_f32(turn)) - (way[3] * arith_sin_f32(turn)),
        .inner_radius = light_float(value[REDDO2D_LIGHT_INNER_RADIUS]) * scale,
        .outer_radius = light_float(value[REDDO2D_LIGHT_OUTER_RADIUS]) * scale,
        .inner_angle = light_float(value[REDDO2D_LIGHT_INNER_ANGLE]),
        .outer_angle = light_float(value[REDDO2D_LIGHT_OUTER_ANGLE]),
        .falloff = light_float(value[REDDO2D_LIGHT_FALLOFF]) * scale,
        .falloff_strength = light_float(value[REDDO2D_LIGHT_FALLOFF_STRENGTH]),
        .first_point = gather->points,
        .point_count = points,
        .shadow_strength = shadows ? strength : 0.0f,
        .shadow_softness = softness * light_float(value[REDDO2D_LIGHT_SHADOW_SIDE_SOFTNESS]),
        .shadow_falloff = light_float(value[REDDO2D_LIGHT_SHADOW_FALLOFF]),
        .volume = light_float(value[REDDO2D_LIGHT_VOLUME]),
        .volume_shadow = shadows ? light_float(value[REDDO2D_LIGHT_VOLUME_SHADOW]) : 0.0f,
        .normals = light_code(value[REDDO2D_LIGHT_NORMALS]),
        .normal_distance = light_float(value[REDDO2D_LIGHT_NORMAL_DISTANCE]) * scale,
        .shadow_color = (embed_u32)value[REDDO2D_LIGHT_SHADOW_COLOR] & 0x00ffffffu,
        .volume_color = (embed_u32)value[REDDO2D_LIGHT_VOLUME_COLOR] & 0x00ffffffu,
        .shadow_length = light_float(value[REDDO2D_LIGHT_SHADOW_LENGTH]) * scale,
        .shadow_way_x = aimed ? ((way[0] * arith_cos_f32(aim)) - (way[1] * arith_sin_f32(aim))) : 0.0f,
        .shadow_way_y = aimed ? ((way[2] * arith_cos_f32(aim)) - (way[3] * arith_sin_f32(aim))) : 0.0f,
        .shadow_back = softness * light_float(value[REDDO2D_LIGHT_SHADOW_BACK_SOFTNESS]),
        .rendering = rendering};
    CompositorLamp *const lamp = &made;
    float box[4] = {place->x - lamp->outer_radius, place->y - lamp->outer_radius, place->x + lamp->outer_radius,
                    place->y + lamp->outer_radius};
    // a mesh light has no band
    if (pointed)
    {
        light_points_put(gather, light, place, freeform ? lamp->falloff : 0.0f, put, box);
    }
    if (light->kind == REDDO2D_LIGHT_SPRITE)
    {
        light_cookie_put(gather, index, image, lamp, place, box);
    }
    // The cookie of a spot, a freeform or a mesh light covers the box that the light lights. The read keeps a cookie
    // off the other kinds. A light that lights no box has no cookie. The cookie of points with a turn or a scale
    // covers their box before the turn, and it turns with them
    const int sized = pointed && !place->plain;
    float cover[4] = {box[0], box[1], box[2], box[3]};
    if (sized)
    {
        light_points_sized(gather, light, place, freeform ? lamp->falloff : 0.0f, cover);
    }
    if ((scene->light_cookie[index] != REDDO2D_NONE) && (cover[2] > cover[0]) && (cover[3] > cover[1]))
    {
        (void)light_frame_put(scene, scene->light_cookie[index], image, lamp);
        lamp->cookie = 1u;
        lamp->left = cover[0];
        lamp->top = cover[1];
        lamp->wide = cover[2] - cover[0];
        lamp->high = cover[3] - cover[1];
        if (sized)
        {
            light_box_turned(lamp, place, cover);
        }
    }
    if ((light->kind != REDDO2D_LIGHT_GLOBAL) && ((lamp->shadow_strength > 0.0f) || (lamp->volume_shadow > 0.0f)))
    {
        light_reached(gather, box[0], box[1], box[2], box[3]);
    }
    if (put)
    {
        // the bits of an order, its sign turned, so that the order of the words is the order of the light orders
        const embed_u32 order = (embed_u32)value[REDDO2D_LIGHT_ORDER] ^ 0x80000000u;
        scene->lamps_gathered[gather->lamps] = made;
        scene->lamp_light[gather->lamps] = index;
        scene->lamp_order[gather->lamps] = ((embed_u64)order << 32u) | gather->lamps;
    }
    gather->lamps += 1u;
    gather->points += points;
}

// whether the row `row` of the world is in it and active
static int light_active(const Reddo2dWorld *world, unsigned int row)
{
    return REDDO2D_ACTIVE(world->flags[row]);
}

// The lamp of each active instance in the world whose object names a light other than a global light. The lamp is at
// the place of the instance between the steps, plus the place of the light through the matrix of the instance
static void light_instances(LightGather *gather)
{
    const SceneView *const view = gather->view;
    const Reddo2dWorld *const world = view->world;
    const Reddo2dGame *const game = world->game;
    for (unsigned int row = 0u; row < world->count; row += 1u)
    {
        const Reddo2dObject *const object = &game->objects[world->object[row]];
        if (!light_active(world, row) || (object->lamp == REDDO2D_NONE) ||
            (game->lights[object->lamp].kind == REDDO2D_LIGHT_GLOBAL) ||
            scene_instance_hidden(view->hidden, world, row, REDDO2D_HIDES_LIGHT))
        {
            continue;
        }
        LightPlace place = light_placed(gather, row, 1.0f);
        const float x = light_float(object->value[REDDO2D_OBJECT_LIGHT_X]);
        const float y = light_float(object->value[REDDO2D_OBJECT_LIGHT_Y]);
        place.x += ((place.matrix[0] * x) + (place.matrix[1] * y)) * gather->scale;
        place.y += ((place.matrix[2] * x) + (place.matrix[3] * y)) * gather->scale;
        embed_i32 value[REDDO2D_LIGHT_VALUES];
        light_put(gather, object->lamp, light_bound(world, row, object, value), world->image_index[row], &place);
    }
}

// the order of two keys of the lamps
static int light_key_order(const void *left, const void *right)
{
    const embed_u64 one = *(const embed_u64 *)left;
    const embed_u64 other = *(const embed_u64 *)right;
    return (one > other) - (one < other);
}

// the lamps of the gather in their light order, the least first, and in the order of their gather inside one order
static void light_ordered(const LightGather *gather)
{
    Reddo2dScene *const scene = gather->view->scene;
    if (gather->lamps > 1u)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = scene->lamp_order, .bytes = EMBED_SIZEOF(embed_u64),
                         .scratch = scene->lamp_order_spare, .count = gather->lamps, .order = light_key_order);
    }
    for (unsigned int at = 0u; at < gather->lamps; at += 1u)
    {
        // the low word of a key is the place of its lamp in the gather
        scene->lamps[at] = scene->lamps_gathered[(unsigned int)(scene->lamp_order[at] & 0xffffffffu)];
    }
}

// The flags of the edges of one caster. `cast` is 1 where its edges cast a shadow, and `self` is 1 where they shadow
// its own renderer. `fills` is 1 where the caster draws no renderer, and then its shape fills the planes. Then come
// the bits of the layers that it shadows. Then comes its trim edge in the pixels of the window. Last is its composite
// group, 0 for no group
typedef struct
{
    embed_u32 cast;
    embed_u32 self;
    embed_u32 fills;
    embed_u32 layers;
    float trim;
    embed_u32 group;
} LightCaster;

// The edge from x0, y0 to x1, y1 of the window put at the end of the edges, with the flags of `caster`. Its shape is
// the `count` edges from the edge `first`, and a count of 0 names none. The edge goes into the scene where it fits in
// the room of the edges. The gather counts it in every case
static void light_edge(LightGather *gather, const float ends[4], const LightCaster *caster, embed_u32 first,
                       embed_u32 count)
{
    Reddo2dScene *const scene = gather->view->scene;
    if (gather->edges < scene->edges_room)
    {
        scene->edges[gather->edges] =
            (CompositorEdge){ends[0],      ends[1],      ends[2],       ends[3], caster->layers,
                             caster->cast, caster->self, caster->fills, first,   count};
        scene->edge_group[gather->edges] = caster->group;
    }
    gather->edges += 1u;
}

// whether the box from `left`, `top` to `right`, `bottom` of the window meets the box that the lamps with shadows reach
static int light_meets(const LightGather *gather, float left, float top, float right, float bottom)
{
    return (right >= gather->reach[0]) && (left <= gather->reach[2]) && (bottom >= gather->reach[1]) &&
           (top <= gather->reach[3]);
}

// The points of the shape of a caster. They are the outline of a frame in whole pixels, or the points of the shape
// editor in 16.16, each from the place of its instance. Else they are the corners of a box in the pixels of the
// window. `count` is the count of the points
typedef struct
{
    const embed_i32 (*outline)[2];
    const Reddo2dCasterPoint *points;
    const float (*corners)[2];
    unsigned int count;
} LightShape;

// The point `at` of `shape` as a place of the window, through the matrix of `place`. That matrix has the scale of the
// window in it. The corners of a box take the place s_still
static void light_point(const LightShape *shape, unsigned int at, const LightPlace *place, float point[2])
{
    float local[2];
    if (shape->corners != EMBED_NULL)
    {
        local[0] = shape->corners[at][0];
        local[1] = shape->corners[at][1];
    }
    else if (shape->outline != EMBED_NULL)
    {
        // a point of an outline lies inside its frame, far inside the 24 bits of a float
        local[0] = (float)shape->outline[at][0];
        local[1] = (float)shape->outline[at][1];
    }
    else
    {
        local[0] = light_float(shape->points[at].x);
        local[1] = light_float(shape->points[at].y);
    }
    point[0] = place->x + (place->matrix[0] * local[0]) + (place->matrix[1] * local[1]);
    point[1] = place->y + (place->matrix[2] * local[0]) + (place->matrix[3] * local[1]);
}

// The way from `from` to `to` turned a quarter toward the inside of a shape, at a length of 1, into `normal`. `sign` is
// 1 where the outside of the shape is at the right of each edge, else -1. A way of length 0 gives 0, 0
static void light_inward(const float from[2], const float to[2], float sign, float normal[2])
{
    const float way_x = to[0] - from[0];
    const float way_y = to[1] - from[1];
    const float length = arith_root_f32((way_x * way_x) + (way_y * way_y));
    normal[0] = (length > 0.0f) ? ((sign * way_y) / length) : 0.0f;
    normal[1] = (length > 0.0f) ? ((-sign * way_x) / length) : 0.0f;
}

// The point `at` of `shape` in the window, moved `trim` pixels into the shape, as Unity's Trim Edge moves the edges of
// a shape in. Each of the two edges at the point moves in by `trim`, and the point goes where the two moved edges
// meet. At a sharp corner that place lies far out, and there the move is twice the trim at most. `sign` is as
// light_inward takes it
static void light_trimmed(const LightShape *shape, unsigned int at, const LightPlace *place, float trim, float sign,
                          float point[2])
{
    const unsigned int count = shape->count;
    float before[2];
    float after[2];
    light_point(shape, (at + count - 1u) % count, place, before);
    light_point(shape, at, place, point);
    light_point(shape, (at + 1u) % count, place, after);
    if (trim <= 0.0f)
    {
        return;
    }
    float first[2];
    float second[2];
    light_inward(before, point, sign, first);
    light_inward(point, after, sign, second);
    const float meet = 1.0f + (first[0] * second[0]) + (first[1] * second[1]);
    // a meet below a half is a turn of more than 120 degrees, where the move would pass twice the trim
    const float held = (meet < 0.5f) ? 0.5f : meet;
    point[0] += (trim * (first[0] + second[0])) / held;
    point[1] += (trim * (first[1] + second[1])) / held;
}

// The edges of `shape` of the caster `caster`, where it meets the reach of the lamps. `place` is as light_point takes
// it, and each point goes in by the trim of the caster first. A shape that keeps no area after the trim, or that the
// trim turns inside out, gives no edge. Where the matrix of `place` mirrors the shape, each edge goes the other way.
// Thus the outside stays at the right of each edge, as Unity winds a shape
static void light_polygon(LightGather *gather, const LightShape *shape, const LightPlace *place,
                          const LightCaster *caster)
{
    const unsigned int count = shape->count;
    if (count < 3u)
    {
        return;
    }
    float area = 0.0f;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        float point[2];
        float next[2];
        light_point(shape, at, place, point);
        light_point(shape, (at + 1u) % count, place, next);
        area += (point[0] * next[1]) - (next[0] * point[1]);
    }
    const float sign = (area < 0.0f) ? 1.0f : -1.0f;
    float trimmed = 0.0f;
    float box[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        float point[2];
        float next[2];
        light_trimmed(shape, at, place, caster->trim, sign, point);
        light_trimmed(shape, (at + 1u) % count, place, caster->trim, sign, next);
        trimmed += (point[0] * next[1]) - (next[0] * point[1]);
        box[0] = ((at == 0u) || (point[0] < box[0])) ? point[0] : box[0];
        box[1] = ((at == 0u) || (point[1] < box[1])) ? point[1] : box[1];
        box[2] = ((at == 0u) || (point[0] > box[2])) ? point[0] : box[2];
        box[3] = ((at == 0u) || (point[1] > box[3])) ? point[1] : box[3];
    }
    // the trimmed area keeps the sign of the area where the shape keeps its way round
    const int kept = (sign * trimmed) < -LIGHT_LEAST_AREA;
    if (!kept || !light_meets(gather, box[0], box[1], box[2], box[3]))
    {
        return;
    }
    const float *const way = place->matrix;
    const int back = ((way[0] * way[3]) - (way[1] * way[2])) < 0.0f;
    const embed_u32 first = gather->edges;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int next = (at + 1u) % count;
        float from[2];
        float to[2];
        light_trimmed(shape, back ? next : at, place, caster->trim, sign, from);
        light_trimmed(shape, back ? at : next, place, caster->trim, sign, to);
        const float ends[4] = {from[0], from[1], to[0], to[1]};
        light_edge(gather, ends, caster, first, count);
    }
}

// The edges of the box from `left`, `top` to `right`, `bottom` of the window, where it meets the reach of the lamps.
// Each edge has the outside of the box at the right of its way. They go down the left side, across the bottom, up the
// right side and back on the top
static void light_rectangle(LightGather *gather, const float box[4], const LightCaster *caster)
{
    const float corners[4][2] = {{box[0], box[1]}, {box[0], box[3]}, {box[2], box[3]}, {box[2], box[1]}};
    const LightShape shape = {EMBED_NULL, EMBED_NULL, corners, 4u};
    light_polygon(gather, &shape, &s_still, caster);
}

// the four edges of the box of the mask of the caster at the row `row` of the world
static void light_box(LightGather *gather, unsigned int row, const LightCaster *caster)
{
    const SceneView *const view = gather->view;
    const Reddo2dWorld *const world = view->world;
    PhysicsBox box = {0, 0, 0, 0, 0u};
    EMBED_CALL(reddo2d_world.boxed, Reddo2dWorldCfg, .world_read = world, .row = row,
               .x = scene_between(world->xprevious[row], world->x[row], view->alpha),
               .y = scene_between(world->yprevious[row], world->y[row], view->alpha), .box_out = &box);
    if ((box.right <= box.left) || (box.bottom <= box.top))
    {
        return;
    }
    const float window[4] = {light_window(gather, box.left, view->view_x), light_window(gather, box.top, view->view_y),
                             light_window(gather, box.right, view->view_x),
                             light_window(gather, box.bottom, view->view_y)};
    light_rectangle(gather, window, caster);
}

// The four edges of the box of the points of the bones of the live instance `instance`. Unity takes the bounds of the
// bones of a Sprite Skin the same way. A rig with no points gives no box, and an instance with a scale of 0 gives none
static void light_skin(LightGather *gather, const SceneLive *instance, const LightCaster *caster)
{
    const unsigned int points = instance->live->rig->points;
    float box[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    for (unsigned int point = 0u; point < points; point += 1u)
    {
        embed_i32 place[2];
        scene_live_point(gather->view, instance, point, place);
        const float x = light_window(gather, place[0], 0);
        const float y = light_window(gather, place[1], 0);
        box[0] = ((point == 0u) || (x < box[0])) ? x : box[0];
        box[1] = ((point == 0u) || (y < box[1])) ? y : box[1];
        box[2] = ((point == 0u) || (x > box[2])) ? x : box[2];
        box[3] = ((point == 0u) || (y > box[3])) ? y : box[3];
    }
    if ((points != 0u) && (instance->size != 0))
    {
        light_rectangle(gather, box, caster);
    }
}

// The body boxes of a live instance with a ragdoll. It holds the gather and the flags of the caster. Then it holds the
// slot of the body that the walk is in, and `open` is 1 while that slot has a box. Then come the origin of the bone of
// the body and the way of the bone at a length of 1. Both are in the pixels of the window. Last come the least and the
// most place of its capsules along the bone and across it
typedef struct
{
    LightGather *gather;
    const LightCaster *caster;
    unsigned int slot;
    int open;
    float origin[2];
    float axis[2];
    float low[2];
    float high[2];
} LightBodies;

// The box of the body that `bodies` holds, where it holds one. The box goes along the bone and across it. It has the
// same way round as the box of a mask, turned with the bone
static void light_body_put(LightBodies *bodies)
{
    if (!bodies->open)
    {
        return;
    }
    const float *const low = bodies->low;
    const float *const high = bodies->high;
    const float local[4][2] = {{low[0], low[1]}, {low[0], high[1]}, {high[0], high[1]}, {high[0], low[1]}};
    float corners[4][2];
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        corners[at][0] = bodies->origin[0] + (bodies->axis[0] * local[at][0]) - (bodies->axis[1] * local[at][1]);
        corners[at][1] = bodies->origin[1] + (bodies->axis[1] * local[at][0]) + (bodies->axis[0] * local[at][1]);
    }
    const LightShape shape = {EMBED_NULL, EMBED_NULL, (const float (*)[2])corners, 4u};
    light_polygon(bodies->gather, &shape, &s_still, bodies->caster);
    bodies->open = 0;
}

// A capsule of a live instance taken into the box of its body. A capsule of another slot puts the box before it. A
// capsule of a slot with no body has no box. A bone of no length goes across
static void light_body_capsule(void *context, const SceneCapsule *capsule)
{
    LightBodies *const bodies = context;
    const LightGather *const gather = bodies->gather;
    if (bodies->open && (bodies->slot != capsule->slot))
    {
        light_body_put(bodies);
    }
    if (!capsule->held)
    {
        return;
    }
    if (!bodies->open)
    {
        const float origin[2] = {light_window(gather, capsule->body[0], 0), light_window(gather, capsule->body[1], 0)};
        const float way[2] = {light_window(gather, capsule->body[2], 0) - origin[0],
                              light_window(gather, capsule->body[3], 0) - origin[1]};
        const float length = arith_root_f32((way[0] * way[0]) + (way[1] * way[1]));
        bodies->slot = capsule->slot;
        bodies->open = 1;
        bodies->origin[0] = origin[0];
        bodies->origin[1] = origin[1];
        bodies->axis[0] = (length > 0.0f) ? (way[0] / length) : 1.0f;
        bodies->axis[1] = (length > 0.0f) ? (way[1] / length) : 0.0f;
        bodies->low[0] = 0.0f;
        bodies->low[1] = 0.0f;
        bodies->high[0] = 0.0f;
        bodies->high[1] = 0.0f;
    }
    const float radius = light_window(gather, capsule->radius, 0);
    const embed_i32 ends[2][2] = {{capsule->x0, capsule->y0}, {capsule->x1, capsule->y1}};
    for (unsigned int end = 0u; end < 2u; end += 1u)
    {
        const float x = light_window(gather, ends[end][0], 0) - bodies->origin[0];
        const float y = light_window(gather, ends[end][1], 0) - bodies->origin[1];
        const float along = (x * bodies->axis[0]) + (y * bodies->axis[1]);
        const float across = (y * bodies->axis[0]) - (x * bodies->axis[1]);
        bodies->low[0] = (along - radius < bodies->low[0]) ? (along - radius) : bodies->low[0];
        bodies->low[1] = (across - radius < bodies->low[1]) ? (across - radius) : bodies->low[1];
        bodies->high[0] = (along + radius > bodies->high[0]) ? (along + radius) : bodies->high[0];
        bodies->high[1] = (across + radius > bodies->high[1]) ? (across + radius) : bodies->high[1];
    }
}

// The box of each body of the ragdoll of the live instance `instance`, as Unity gives each collider of a ragdoll its
// own shape. A box goes along the bone of its body, and it holds each capsule of the slot of the body
static void light_bodies(LightGather *gather, const SceneLive *instance, const LightCaster *caster)
{
    LightBodies bodies = {gather, caster, 0u, 0, {0.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}};
    scene_live_walked(gather->view, instance, light_body_capsule, &bodies);
    light_body_put(&bodies);
}

// The edges of `shape` of the caster at the row `row` of the world, from the place of its instance. The points take the
// scale and the turn of the instance
static void light_shape(LightGather *gather, unsigned int row, const LightShape *shape, const LightCaster *caster)
{
    const LightPlace place = light_placed(gather, row, gather->scale);
    light_polygon(gather, shape, &place, caster);
}

// The way of each corner of the shape of a capsule from the center of its end, along the capsule and across it. The
// first four go about the far end and the last four about the near end. The angle falls from corner to corner, the way
// round of a box
static const float s_limb_corners[8][2] = {
    {0.38268343f, 0.92387953f},  {0.92387953f, 0.38268343f},   {0.92387953f, -0.38268343f},
    {0.38268343f, -0.92387953f}, {-0.38268343f, -0.92387953f}, {-0.92387953f, -0.38268343f},
    {-0.92387953f, 0.38268343f}, {-0.38268343f, 0.92387953f},
};

// the length of the way to a corner over the radius, 1 over the cosine of 22.5 degrees. Thus the sides touch the
// capsule
#define LIGHT_LIMB_REACH 1.0823922f

// The gather and the caster of the live limbs of a sprite renderer
typedef struct
{
    LightGather *gather;
    const LightCaster *caster;
} LightLimbs;

// The edges of the shape of eight sides about the capsule `capsule` of the live limbs. The sides touch the capsule, and
// so the shape holds it. A capsule of no length goes across
static void light_limb(void *context, const SceneCapsule *capsule)
{
    const LightLimbs *const limbs = context;
    LightGather *const gather = limbs->gather;
    const float ends[2][2] = {{light_window(gather, capsule->x0, 0), light_window(gather, capsule->y0, 0)},
                              {light_window(gather, capsule->x1, 0), light_window(gather, capsule->y1, 0)}};
    const float way[2] = {ends[1][0] - ends[0][0], ends[1][1] - ends[0][1]};
    const float length = arith_root_f32((way[0] * way[0]) + (way[1] * way[1]));
    const float along[2] = {(length > 0.0f) ? (way[0] / length) : 1.0f, (length > 0.0f) ? (way[1] / length) : 0.0f};
    const float radius = light_window(gather, capsule->radius, 0) * LIGHT_LIMB_REACH;
    float corners[8][2];
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        const float *const end = ends[(at < 4u) ? 1u : 0u];
        const float *const corner = s_limb_corners[at];
        corners[at][0] = end[0] + (radius * ((corner[0] * along[0]) - (corner[1] * along[1])));
        corners[at][1] = end[1] + (radius * ((corner[0] * along[1]) + (corner[1] * along[0])));
    }
    const LightShape shape = {EMBED_NULL, EMBED_NULL, (const float (*)[2])corners, 8u};
    light_polygon(gather, &shape, &s_still, limbs->caster);
}

// The edges of the sprite renderer caster at the row `row` of the world, of the object `named`. The sprite is the mask
// of the instance where the object has a mask, else the sprite of the instance. Its frame is the frame on show, and
// the edges are its outline at the alpha cutoff of the object. A sprite of live limbs gives the shape of each capsule
static void light_renderer(LightGather *gather, unsigned int row, unsigned int named, const LightCaster *caster)
{
    const SceneView *const view = gather->view;
    const Reddo2dScene *const scene = view->scene;
    const Reddo2dWorld *const world = view->world;
    const unsigned int sprite = (scene->caster_sprite[named] != REDDO2D_NONE) ? world->mask[row] : world->sprite[row];
    const unsigned int frames = (sprite < scene->sprites_count) ? scene->sprites[sprite].frames : 0u;
    if (frames == 0u)
    {
        return;
    }
    if (scene->live[sprite] != EMBED_NULL)
    {
        const SceneLive instance =
            scene_live_made(view, row, sprite,
                            scene_seen(scene_between(world->xprevious[row], world->x[row], view->alpha), view->view_x),
                            scene_seen(scene_between(world->yprevious[row], world->y[row], view->alpha), view->view_y));
        LightLimbs limbs = {gather, caster};
        scene_live_walked(view, &instance, light_limb, &limbs);
        return;
    }
    const embed_i32 index = world->image_index[row] >> REDDO2D_FIXED_SHIFT;
    // a sprite has far fewer frames than an embed_i32 holds, and an index 0 or more holds in an unsigned int
    const unsigned int shown =
        (index < 0) ? 0u : (((unsigned int)index < frames) ? (unsigned int)index : (frames - 1u));
    if (scene->outlines != EMBED_NULL)
    {
        const Reddo2dSceneOutline *const outline =
            &scene->outlines[(scene->caster_cutoff[named] * scene->frames_count) + scene->first[sprite] + shown];
        const LightShape shape = {(const embed_i32(*)[2]) & scene->outline_points[outline->first], EMBED_NULL,
                                  EMBED_NULL, outline->count};
        light_shape(gather, row, &shape, caster);
    }
}

// The edges of the caster at the row `row` of the world, by the source of its shape, as Unity's Shadow Caster 2D
// takes it. A shape editor gives the edges of its points, and the box of its mask where it has none. A sprite renderer
// gives the outline of the frame on show, or the shapes of its live limbs.
//
// A collider gives the box of each body of its ragdoll where its sprite has live limbs and a ragdoll. A sprite skin
// gives the box of the bones of its live limbs. Each gives the box of its mask where it has neither
static void light_caster(LightGather *gather, unsigned int row, const Reddo2dObject *object, const LightCaster *caster)
{
    const SceneView *const view = gather->view;
    const Reddo2dScene *const scene = view->scene;
    const Reddo2dWorld *const world = view->world;
    const unsigned int named = world->object[row];
    const embed_u32 source = light_code(object->value[REDDO2D_OBJECT_SHADOW_CASTER]);
    const unsigned int sprite = world->sprite[row];
    const int live = (sprite < scene->sprites_count) && (scene->live[sprite] != EMBED_NULL);
    const SceneLive instance =
        live ? scene_live_made(
                   view, row, sprite,
                   scene_seen(scene_between(world->xprevious[row], world->x[row], view->alpha), view->view_x),
                   scene_seen(scene_between(world->yprevious[row], world->y[row], view->alpha), view->view_y))
             : (SceneLive){0};
    const int bodies = (source == REDDO2D_CASTER_COLLIDER_2D) && live && (instance.ragdoll != EMBED_NULL);
    const int skinned = (source == REDDO2D_CASTER_SPRITE_SKIN) && live;
    if (bodies)
    {
        light_bodies(gather, &instance, caster);
    }
    if (skinned)
    {
        light_skin(gather, &instance, caster);
    }
    const int boxed =
        ((source == REDDO2D_CASTER_COLLIDER_2D) && !bodies) || ((source == REDDO2D_CASTER_SPRITE_SKIN) && !skinned);
    const int shaped = (source == REDDO2D_CASTER_SHAPE_EDITOR) && (object->caster_points != 0u);
    if (shaped)
    {
        const LightShape shape = {EMBED_NULL, &gather->view->world->game->caster_points[object->caster_first],
                                  EMBED_NULL, object->caster_points};
        light_shape(gather, row, &shape, caster);
    }
    if (source == REDDO2D_CASTER_SPRITE_RENDERER)
    {
        light_renderer(gather, row, named, caster);
    }
    if (boxed || ((source == REDDO2D_CASTER_SHAPE_EDITOR) && !shaped))
    {
        light_box(gather, row, caster);
    }
}

// The edges of each caster in the world, by its source and its casting option. The edges cast where the option casts,
// and shadow their own renderer where the option has self shadows. A caster that draws no sprite has no renderer, and
// so its shape fills the planes of the shadow in its place. A caster whose edges neither cast nor fill gives none.
// Each caster takes its trim edge in the pixels of the window and its composite group
static void light_casters(LightGather *gather)
{
    const Reddo2dWorld *const world = gather->view->world;
    for (unsigned int row = 0u; row < world->count; row += 1u)
    {
        const Reddo2dObject *const object = &world->game->objects[world->object[row]];
        const embed_u32 casting = light_code(object->value[REDDO2D_OBJECT_CASTING_OPTION]);
        const LightCaster caster = {
            ((casting == REDDO2D_CASTING_CAST) || (casting == REDDO2D_CASTING_CAST_AND_SELF)) ? 1u : 0u,
            ((casting == REDDO2D_CASTING_SELF) || (casting == REDDO2D_CASTING_CAST_AND_SELF)) ? 1u : 0u,
            (((world->flags[row] & REDDO2D_VISIBLE) == 0u) || (world->sprite[row] == REDDO2D_NONE)) ? 1u : 0u,
            object->caster_layers,
            light_float(object->value[REDDO2D_OBJECT_TRIM_EDGE]) * gather->scale,
            light_code(object->value[REDDO2D_OBJECT_COMPOSITE])};
        if (light_active(world, row) && ((caster.cast != 0u) || (caster.fills != 0u)) &&
            !scene_instance_hidden(gather->view->hidden, world, row, REDDO2D_HIDES_SPRITE))
        {
            light_caster(gather, row, object, &caster);
        }
    }
}

// whether the place `x`, `y` of the window lies inside the shape of the `count` edges from the edge `first`, by the
// rule of an odd count of crossings
static int light_inside(const CompositorEdge *edges, embed_u32 first, embed_u32 count, float x, float y)
{
    int inside = 0;
    for (embed_u32 at = first; at < (first + count); at += 1u)
    {
        const CompositorEdge *const side = &edges[at];
        if (((side->y0 > y) != (side->y1 > y)) &&
            (x < ((((side->x1 - side->x0) * (y - side->y0)) / (side->y1 - side->y0)) + side->x0)))
        {
            inside = !inside;
        }
    }
    return inside;
}

// Whether the place `x`, `y` of the window lies inside a shape of the group `group` among the first `end` edges. The
// shape from the edge `own` does not count. Each shape starts at the edge that its first edge names
static int light_grouped(const Reddo2dScene *scene, embed_u32 end, embed_u32 group, embed_u32 own, float x, float y)
{
    int inside = 0;
    embed_u32 at = 0u;
    while ((at < end) && !inside)
    {
        const embed_u32 count = scene->edges[at].count;
        inside = (scene->edge_group[at] == group) && (at != own) && (count != 0u) &&
                 light_inside(scene->edges, at, count, x, y);
        at += (count != 0u) ? count : 1u;
    }
    return inside;
}

// The least place past `after` along the edge `at` where it crosses an edge of another shape of its group. A place is
// 0 at the first end of the edge and 1 at its second. The test reads the first `end` edges. The answer is 1 where the
// edge crosses none
static float light_next_cut(const Reddo2dScene *scene, embed_u32 end, embed_u32 at, float after)
{
    const CompositorEdge *const edge = &scene->edges[at];
    const float way_x = edge->x1 - edge->x0;
    const float way_y = edge->y1 - edge->y0;
    float least = 1.0f;
    for (embed_u32 other = 0u; other < end; other += 1u)
    {
        const CompositorEdge *const side = &scene->edges[other];
        const int own = (other >= edge->first) && (other < (edge->first + edge->count));
        const float side_x = side->x1 - side->x0;
        const float side_y = side->y1 - side->y0;
        const float across = (way_x * side_y) - (way_y * side_x);
        if (own || (scene->edge_group[other] != scene->edge_group[at]) || (across == 0.0f))
        {
            continue;
        }
        const float gap_x = side->x0 - edge->x0;
        const float gap_y = side->y0 - edge->y0;
        const float place = ((gap_x * side_y) - (gap_y * side_x)) / across;
        const float on_side = ((gap_x * way_y) - (gap_y * way_x)) / across;
        const int crosses = (place > (after + LIGHT_CUT_GAP)) && (on_side >= 0.0f) && (on_side <= 1.0f);
        least = (crosses && (place < least)) ? place : least;
    }
    return least;
}

// The part of `edge` from the place `from` to the place `to` along it, put at the end of the edges. It takes the flags
// of `caster`, and it names no shape
static void light_part(LightGather *gather, const CompositorEdge *edge, const LightCaster *caster, float from, float to)
{
    const float way_x = edge->x1 - edge->x0;
    const float way_y = edge->y1 - edge->y0;
    const float ends[4] = {edge->x0 + (way_x * from), edge->y0 + (way_y * from), edge->x0 + (way_x * to),
                           edge->y0 + (way_y * to)};
    light_edge(gather, ends, caster, 0u, 0u);
}

// The edge `at` of a shape of a composite group, cut where it crosses the edges of the other shapes of its group. A
// part between two cuts is inside where a place a nudge out of its own shape from its middle is inside one of them.
// An edge with no part inside stays whole. Else it casts no shadow, and each run of parts outside casts in its place
static void light_cut(LightGather *gather, embed_u32 end, embed_u32 at)
{
    Reddo2dScene *const scene = gather->view->scene;
    const CompositorEdge edge = scene->edges[at];
    float area = 0.0f;
    for (embed_u32 side = edge.first; side < (edge.first + edge.count); side += 1u)
    {
        area += (scene->edges[side].x0 * scene->edges[side].y1) - (scene->edges[side].x1 * scene->edges[side].y0);
    }
    const float from_end[2] = {edge.x0, edge.y0};
    const float to_end[2] = {edge.x1, edge.y1};
    float inward[2];
    light_inward(from_end, to_end, (area < 0.0f) ? 1.0f : -1.0f, inward);
    const LightCaster caster = {1u, edge.self, 0u, edge.layers, 0.0f, 0u};
    float from = 0.0f;
    float run = -1.0f;
    int cut = 0;
    while (from < 1.0f)
    {
        const float to = light_next_cut(scene, end, at, from);
        const float middle = (from + to) * 0.5f;
        const float x = edge.x0 + ((edge.x1 - edge.x0) * middle) - (inward[0] * LIGHT_NUDGE);
        const float y = edge.y0 + ((edge.y1 - edge.y0) * middle) - (inward[1] * LIGHT_NUDGE);
        const int inside = light_grouped(scene, end, scene->edge_group[at], edge.first, x, y);
        if (inside && (run >= 0.0f))
        {
            light_part(gather, &edge, &caster, run, from);
        }
        run = inside ? -1.0f : ((run >= 0.0f) ? run : from);
        cut |= inside;
        from = to;
    }
    if (cut && (run >= 0.0f))
    {
        light_part(gather, &edge, &caster, run, 1.0f);
    }
    scene->edges[at].cast = cut ? 0u : edge.cast;
}

// The edges of each caster of a composite group, cut where they lie inside another shape of the group. Thus the group
// casts the outline of its union, as the casters under a Composite Shadow Caster 2D of Unity do. The cuts read the
// edges of the casters alone, and so they come before the tiles put their edges
static void light_composites(LightGather *gather)
{
    const Reddo2dScene *const scene = gather->view->scene;
    const embed_u32 end = gather->edges;
    for (embed_u32 at = 0u; at < end; at += 1u)
    {
        if ((scene->edge_group[at] != 0u) && (scene->edges[at].cast != 0u) && (scene->edges[at].count != 0u))
        {
            light_cut(gather, end, at);
        }
    }
}

// How many of `count` places lie at `last` or before it. The places start at 0, each `pitch` after the one before it,
// with `pitch` above 0
static unsigned int light_places(float last, float pitch, unsigned int count)
{
    const float place = last / pitch;
    // a place before the last one is below the count, which an unsigned int holds
    return (place < 0.0f) ? 0u : ((place >= (float)count) ? count : ((unsigned int)place + 1u));
}

// The bits of the tiles at the place `place` of `map`, without those of the layers that `hidden` hides. The map has the
// bits of all of its layers together, for a `hidden` that is EMBED_NULL
static embed_u32 light_bits(const Reddo2dMap *map, const unsigned char *hidden, unsigned int place)
{
    if (hidden == EMBED_NULL)
    {
        return map->bits[place];
    }
    embed_u32 bits = 0u;
    for (unsigned int at = 0u; at < map->layers_count; at += 1u)
    {
        const Reddo2dMapLayer *const layer = &map->layers[at];
        if ((layer->kind == REDDO2D_MAP_TILE_LAYER) && (hidden[at] == 0u))
        {
            const embed_u32 gid = map->gids[layer->first + place] & REDDO2D_MAP_GID;
            bits |= map->gid_bits[(gid < map->gid_end) ? gid : 0u];
        }
    }
    return bits;
}

// Whether the cell `column`, `row` of `map` has the bits `bit`, 0 for a cell past the map. The layers that `hidden`
// hides give no bit
static int light_shadow(const Reddo2dMap *map, const unsigned char *hidden, embed_i32 column, embed_i32 row,
                        embed_u32 bit)
{
    // the columns and the rows of a map hold to 65535, which an int holds
    const int inside =
        (column >= 0) && (row >= 0) && (column < (embed_i32)map->width) && (row < (embed_i32)map->height);
    return inside && ((light_bits(map, hidden, ((unsigned int)row * map->width) + (unsigned int)column) & bit) != 0u);
}

// the flags of the edges of a tile with the flag `shadow`: they cast onto each layer, and no self shadow or fill
static const LightCaster s_tile_caster = {1u, 0u, 0u, REDDO2D_LAYERS_ALL, 0.0f, 0u};

// Each side of the cell `column`, `row` of `map` with the cell past it not a shadow tile, which has the bits `bit`. The
// room starts at the place `origin` of the window. A side has the outside of the cell at the right of its way, as the
// sides of a box caster have. A layer that `hidden` hides has no shadow tile
static void light_sides(LightGather *gather, const Reddo2dMap *map, const unsigned char *hidden,
                        const Reddo2dGridForm *form, unsigned int column, unsigned int row, const float origin[2],
                        embed_u32 bit)
{
    for (unsigned int at = 0u; at < REDDO2D_GRID_SIDES; at += 1u)
    {
        Reddo2dGridSide side;
        const int sided = EMBED_CALL(reddo2d_grid.sided, Reddo2dGridCfg, .map_read = map, .form_read = form,
                                     .column = column, .row = row, .side = at, .side_out = &side);
        if (sided && !light_shadow(map, hidden, side.column, side.row, bit))
        {
            const float ends[4] = {
                origin[0] + (light_float(side.x0) * gather->scale), origin[1] + (light_float(side.y0) * gather->scale),
                origin[0] + (light_float(side.x1) * gather->scale), origin[1] + (light_float(side.y1) * gather->scale)};
            light_edge(gather, ends, &s_tile_caster, 0u, 0u);
        }
    }
}

// The sides of each tile of the room with the flag `shadow` that no other such tile covers. The walk takes the lines of
// the grid, and in them the cells whose boxes lie inside the reach of the lamps
static void light_tiles(LightGather *gather)
{
    const SceneView *const view = gather->view;
    const Reddo2dWorld *const world = view->world;
    const unsigned int room = world->room;
    const Reddo2dMap *const map =
        ((room != REDDO2D_NONE) && (world->maps != EMBED_NULL)) ? world->maps[room] : EMBED_NULL;
    const embed_u32 bit = (map != EMBED_NULL) ? view->scene->shadow_bit[room] : 0u;
    const unsigned char *const hidden = scene_layers_hidden(view->hidden, room);
    if ((bit == 0u) || (map->width == 0u) || (map->height == 0u))
    {
        return;
    }
    Reddo2dGridForm form;
    EMBED_CALL(reddo2d_grid.formed, Reddo2dGridCfg, .map_read = map, .form_out = &form);
    const float origin[2] = {light_window(gather, 0, view->view_x), light_window(gather, 0, view->view_y)};
    const float wide = light_float(form.cell_width) * gather->scale;
    const float high = light_float(form.cell_height) * gather->scale;
    const float cell_pitch = light_float(form.cell_pitch) * gather->scale;
    const float line_pitch = light_float(form.line_pitch) * gather->scale;
    // the lines whose boxes end above the reach, and those whose boxes start in it or above it
    const unsigned int first = light_places((gather->reach[1] - origin[1]) - high, line_pitch, form.lines);
    const unsigned int last = light_places(gather->reach[3] - origin[1], line_pitch, form.lines);
    for (unsigned int line = first; line < last; line += 1u)
    {
        Reddo2dGridLine row;
        EMBED_CALL(reddo2d_grid.line, Reddo2dGridCfg, .map_read = map, .form_read = &form, .line = line,
                   .line_out = &row);
        const float left = origin[0] + (light_float(row.x) * gather->scale);
        const unsigned int from = light_places((gather->reach[0] - left) - wide, cell_pitch, row.count);
        const unsigned int to = light_places(gather->reach[2] - left, cell_pitch, row.count);
        for (unsigned int cell = from; cell < to; cell += 1u)
        {
            // a map has 2^20 cells at most, and the grid gives a place inside them
            const unsigned int place = (unsigned int)((int)row.first + ((int)cell * row.step));
            if ((light_bits(map, hidden, place) & bit) != 0u)
            {
                light_sides(gather, map, hidden, &form, place % map->width, place / map->width, origin, bit);
            }
        }
    }
}

// The lamps and the edges of the draw of `view`, gathered into the room of its scene and counted. The lamps go into
// their light order where they all fit. The cuts of the composite groups read every edge of the casters. Thus they
// come only where the room holds all of those edges
static LightGather light_gathered(const SceneView *view)
{
    const Reddo2dGame *const game = view->world->game;
    const Reddo2dScene *const scene = view->scene;
    LightGather gather = {view, (float)view->scale, 0u, 0u, 0u, {0.0f, 0.0f, 0.0f, 0.0f}, 0};
    const unsigned char *const lights = (view->hidden != EMBED_NULL) ? view->hidden->lights : EMBED_NULL;
    for (unsigned int light = 0u; light < game->count.lights; light += 1u)
    {
        const int hidden = (lights != EMBED_NULL) && (lights[light] != 0u);
        if ((game->lights[light].kind == REDDO2D_LIGHT_GLOBAL) && !hidden)
        {
            light_put(&gather, light, game->lights[light].value, 0, &s_still);
        }
    }
    light_instances(&gather);
    if ((gather.lamps <= scene->lamps_room) && (gather.points <= scene->points_room))
    {
        light_ordered(&gather);
    }
    if (gather.reached)
    {
        light_casters(&gather);
        if (gather.edges <= scene->edges_room)
        {
            light_composites(&gather);
        }
        light_tiles(&gather);
    }
    return gather;
}

// whether the room of the scene of `view` holds each count of `gather`, and the compositor holds that room
static int light_fits(const SceneView *view, const LightGather *gather)
{
    const Reddo2dScene *const scene = view->scene;
    return (gather->lamps <= scene->lamps_room) && (gather->points <= scene->points_room) &&
           (gather->edges <= scene->edges_room) && (view->compositor->room == scene->light_room);
}

// the greatest of three counts
static unsigned int light_greatest(unsigned int one, unsigned int two, unsigned int three)
{
    const unsigned int greater = (one > two) ? one : two;
    return (greater > three) ? greater : three;
}

// The bytes of the tables of the lamps of a scene at `lamps`, `points` and `edges`. The keys of the sort come first,
// and the alignment of their words thus holds
static embed_u64 light_tables_bytes(unsigned int lamps, unsigned int points, unsigned int edges)
{
    return ((embed_u64)lamps *
            ((2u * EMBED_SIZEOF(embed_u64)) + (2u * EMBED_SIZEOF(CompositorLamp)) + EMBED_SIZEOF(embed_u32))) +
           ((embed_u64)points * EMBED_SIZEOF(CompositorPoint)) +
           ((embed_u64)edges * (EMBED_SIZEOF(CompositorEdge) + EMBED_SIZEOF(embed_u32)));
}

// The tables of the lamps of `scene` laid out in `cell` at `lamps`, `points` and `edges`, in the order that
// light_tables_bytes counts
static void light_tables_laid(Reddo2dScene *scene, unsigned char *cell, unsigned int lamps, unsigned int points,
                              unsigned int edges)
{
    unsigned char *place = cell;
    scene->lamp_order = (embed_u64 *)(void *)place;
    place += (embed_u64)lamps * EMBED_SIZEOF(embed_u64);
    scene->lamp_order_spare = (embed_u64 *)(void *)place;
    place += (embed_u64)lamps * EMBED_SIZEOF(embed_u64);
    scene->lamps_gathered = (CompositorLamp *)(void *)place;
    place += (embed_u64)lamps * EMBED_SIZEOF(CompositorLamp);
    scene->lamps = (CompositorLamp *)(void *)place;
    place += (embed_u64)lamps * EMBED_SIZEOF(CompositorLamp);
    scene->lamp_points = (CompositorPoint *)(void *)place;
    place += (embed_u64)points * EMBED_SIZEOF(CompositorPoint);
    scene->edges = (CompositorEdge *)(void *)place;
    place += (embed_u64)edges * EMBED_SIZEOF(CompositorEdge);
    scene->edge_group = (embed_u32 *)(void *)place;
    place += (embed_u64)edges * EMBED_SIZEOF(embed_u32);
    scene->lamp_light = (embed_u32 *)(void *)place;
    scene->lamps_room = lamps;
    scene->points_room = points;
    scene->edges_room = edges;
}

// The cell of the lamps of the scene of `view` taken anew from the owner of the view. Each room in it is the greatest
// of its count in `gather`, its room in the scene and its room in the compositor. The cell holds the tables of the
// scene, then the room of the compositor. The compositor moves its lamps, points and edges into that room. Then the
// cell before it goes back. The answer is 1, or 0 with no change where the compositor lights no lamps, the pool has
// no cell, or the compositor refuses the room
static int light_grown(const SceneView *view, const LightGather *gather)
{
    Reddo2dScene *const scene = view->scene;
    Compositor *const compositor = view->compositor;
    const unsigned int lamps = light_greatest(gather->lamps, scene->lamps_room, compositor->lamps_room);
    const unsigned int points = light_greatest(gather->points, scene->points_room, compositor->points_room);
    const unsigned int edges = light_greatest(gather->edges, scene->edges_room, compositor->edges_room);
    const embed_u64 tables = light_tables_bytes(lamps, points, edges);
    const embed_u64 room_bytes = EMBED_CALL(compositor_lamp.room_bytes, CompositorRoomCfg, .compositor = compositor,
                                            .lamps = lamps, .points = points, .edges = edges);
    unsigned char *const cell =
        (compositor->limits.lit != 0u)
            ? (unsigned char *)g_platform_guard->persistent_buf_alloc((embed_word)(tables + room_bytes), view->owner)
            : EMBED_NULL;
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    if (!EMBED_CALL(compositor_lamp.roomed, CompositorRoomCfg, .compositor = compositor, .block = &cell[tables],
                    .bytes = room_bytes, .lamps = lamps, .points = points, .edges = edges))
    {
        g_platform_guard->buf_release(cell, view->owner);
        return 0;
    }
    if (scene->light_cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(scene->light_cell, view->owner);
    }
    light_tables_laid(scene, cell, lamps, points, edges);
    scene->light_cell = cell;
    scene->light_room = &cell[tables];
    scene->light_room_bytes = room_bytes;
    return 1;
}

unsigned int scene_lamps_set(const SceneView *view, embed_u32 *layers_out)
{
    const Reddo2dGame *const game = view->world->game;
    *layers_out = 0u;
    const int dark = game->count.lights == 0u;
    // a game with no light has work here only where the draw before it left lamps on the surface
    if (dark && (view->compositor->surface[view->surface].lamps == 0u))
    {
        return 0u;
    }
    // The first round fills the room that the scene holds. Each round after a growth fills a room at the counts of the
    // round before it. The second holds every lamp and every edge of a caster, and its cuts add parts. The third
    // holds those parts too
    // an unlit view and a game with no light gather nothing, and thus each count is 0
    const int unlit = dark || ((view->hidden != EMBED_NULL) && (view->hidden->unlit != 0u));
    LightGather gather = unlit ? (LightGather){.view = view} : light_gathered(view);
    int fits = unlit || light_fits(view, &gather);
    int grown = fits || light_grown(view, &gather);
    for (unsigned int round = 1u; !fits && grown && (round < LIGHT_ROUNDS); round += 1u)
    {
        gather = light_gathered(view);
        fits = light_fits(view, &gather);
        grown = fits || light_grown(view, &gather);
    }
    CompositorStyle styles[REDDO2D_STYLES];
    for (unsigned int style = 0u; style < REDDO2D_STYLES; style += 1u)
    {
        styles[style] =
            (CompositorStyle){light_float(game->style[style].multiplicative), light_float(game->style[style].additive),
                              game->style[style].channel, game->style[style].inverted};
    }
    // a draw with no room for its counts lights nothing, and each of its lamps and edges counts as refused
    const Reddo2dScene *const scene = view->scene;
    const unsigned int lamps = fits ? gather.lamps : 0u;
    const unsigned int points = fits ? gather.points : 0u;
    const unsigned int edges = fits ? gather.edges : 0u;
    const int lit =
        EMBED_CALL(compositor_lamp.set, CompositorLampsCfg, .compositor = view->compositor, .surface = view->surface,
                   .lamps = scene->lamps, .count = lamps, .points = scene->lamp_points, .point_count = points,
                   .styles = styles, .hdr_scale = light_float(game->hdr_scale),
                   .light_scale = (game->light_scale == 0) ? LIGHT_SCALE_DEFAULT : light_float(game->light_scale));
    const int cast = EMBED_CALL(compositor_lamp.casters, CompositorCastersCfg, .compositor = view->compositor,
                                .surface = view->surface, .edges = scene->edges, .count = edges);
    *layers_out = view->compositor->surface[view->surface].lamp_layers;
    const unsigned int held = fits ? 0u : (gather.lamps + gather.edges);
    return held + (lit ? 0u : lamps) + (cast ? 0u : edges);
}
