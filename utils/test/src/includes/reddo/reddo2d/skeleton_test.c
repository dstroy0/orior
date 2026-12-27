// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_test.c: the check of the read of a skeleton. A skeleton reads whole with its head, its bones, its `slot`
// records, a skin with three attachments, four constraints, an event, a tag and an animation. A bone finds its parent
// through its chain, and each value that it leaves out takes the default of Spine. A `slot` and an attachment find
// their parents too. Each constraint finds its bones and its target, and takes the defaults of Spine that it leaves
// out.
//
// The keys of the animation sort by timeline, and each holds its time, its curve and its values. A turn in radians
// goes as degrees. An event key takes the values of its event that it leaves out. Each refusal names its line
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/skeleton.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 17u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

// the skeleton of the check
static const char s_text[] = "; the hero of the check\n"
                             "skeleton hero\n"
                             "fps 12\n"
                             "size 64 48\n"
                             "images \"hero art.svg\"\n"
                             "bone hero x 32 y 40 length 10 color ff0000ff\n"
                             "bone hero.arm.left x 4 y -30 inherit noScale\n"
                             "bone hero.arm.left.hand rotation 15 length 6\n"
                             "bone hero.leg\n"
                             "bone hero.leg.lower\n"
                             "bone hero.target\n"
                             "slot hero.arm.left.sleeve attachment sleeve blend additive dark 102030\n"
                             "slot hero.body color 80808080\n"
                             "skin default bones hero.target\n"
                             "attachment hero.arm.left.sleeve.sleeve region path arm-left x 2 scaleX 2\n"
                             "attachment hero.arm.left.sleeve.hat region\n"
                             "circle 0 0 6 color c03030ff\n"
                             "path \"M 0 0 L 4 4\" stroke 2\n"
                             "end\n"
                             "attachment hero.body.hitbox boundingbox color 00ff00ff\n"
                             "vertices 8 4 24 4\n"
                             "vertices 24 32 8 32\n"
                             "end\n"
                             "attachment hero.body.mark point x 3 y 5\n"
                             "end\n"
                             "ik hero.leg.ik bones hero.leg hero.leg.lower target hero.target softness 2\n"
                             "transform hero.follow bones hero.arm.left.hand target hero.target mixX 0.5 local true\n"
                             "path hero.rope bones hero.leg target hero.body spacingMode percent\n"
                             "physics hero.sway bone hero.arm.left fps 30 windGlobal true\n"
                             "event step int 3 string \"left foot\"\n"
                             "tag run from 2 to 5 direction pingpong\n"
                             "psd \"art/a b.psd\" scale 0.5 pad 3 hidden true\n"
                             "animation walk\n"
                             "time 0\n"
                             "hero.arm.left.rotate(deg -20)\n"
                             "hero.arm.left.sleeve.attachment(hat)\n"
                             "time 0.25 curve bezier 0.25 0 0.75 1\n"
                             "hero.arm.left.translate(px 3 -4)\n"
                             "hero.leg.ik.mix(0.5)\n"
                             "event step float 1.5\n"
                             "time 0.5 curve stepped\n"
                             "hero.arm.left.rotate(rad 1)\n"
                             "hero.body.rgba(ff000080)\n"
                             "hero.body.draworder(-1)\n"
                             "hero.sway.reset()\n"
                             "end\n";

// the length of a terminated text of the check, a few thousand bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 16384u);
}

// the text read into the skeleton of the check: the answer, with the line of a refusal into `line`
static unsigned int read_of(const char *text, unsigned int *line)
{
    Reddo2dSkeletonCounts counts;
    *line = 0u;
    const unsigned int counted = EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text,
                                            .length = length_of(text), .counts_out = &counts);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    if (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length_of(text),
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = line);
}

// whether the terminated texts are the same
static int same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = 4096u);
}

// the place of the thing that `name` names, and the record of each kind
static unsigned int place_of(const char *name)
{
    return EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = name);
}

static const Reddo2dBone *bone_of(const char *name)
{
    return &s_skeleton.bones[REDDO2D_SKELETON_INDEX(place_of(name))];
}

static const Reddo2dConstraint *constraint_of(const char *name)
{
    return &s_skeleton.constraints[REDDO2D_SKELETON_INDEX(place_of(name))];
}

// whether two numbers are within a millionth of each other
static int near(double one, double other)
{
    return ((one - other) < 1e-6) && ((other - one) < 1e-6);
}

static void head_checked(void)
{
    unsigned int line = 0u;
    cli_check(read_of(s_text, &line) == REDDO2D_READ, "the skeleton reads whole");
    cli_check(same(s_skeleton.name, "hero") && near(s_skeleton.fps, 12.0) && near(s_skeleton.width, 64.0) &&
                  near(s_skeleton.height, 48.0) && same(s_skeleton.images, "hero art.svg"),
              "the head holds the name, the frames of a second, the size, and the quoted name of the images");
    cli_check((s_skeleton.count.bones == 6u) && (s_skeleton.count.slots == 2u) && (s_skeleton.count.skins == 1u) &&
                  (s_skeleton.count.attachments == 4u) && (s_skeleton.count.constraints == 4u) &&
                  (s_skeleton.count.events == 1u) && (s_skeleton.count.animations == 1u) &&
                  (s_skeleton.count.tags == 1u) && (s_skeleton.count.names == 15u),
              "each table holds its records, and the names hold each named record");
}

static void bones_checked(void)
{
    const Reddo2dBone *const hero = bone_of("hero");
    const Reddo2dBone *const arm = bone_of("hero.arm.left");
    const Reddo2dBone *const hand = bone_of("hero.arm.left.hand");
    cli_check((hero->parent == REDDO2D_NONE) && near(hero->value[REDDO2D_BONE_SCALE_X], 1.0) &&
                  near(hero->value[REDDO2D_BONE_COLOR], (double)0xff0000ffu) &&
                  near(hero->value[REDDO2D_BONE_VISIBLE], 1.0) && near(hero->value[REDDO2D_BONE_NAME], 0.0) &&
                  near(hero->value[REDDO2D_BONE_SELECT], 1.0),
              "a root has no parent, and takes the values of Spine that it leaves out");
    cli_check((arm->parent == 0u) && near(arm->value[REDDO2D_BONE_X], 4.0) &&
                  near(arm->value[REDDO2D_BONE_INHERIT], (double)REDDO2D_INHERIT_NO_SCALE),
              "a bone with no bone of its whole front finds its parent past the gap");
    cli_check((hand->parent == 1u) && near(hand->value[REDDO2D_BONE_X], 0.0) &&
                  near(hand->value[REDDO2D_BONE_ROTATION], 15.0) && near(hand->value[REDDO2D_BONE_LENGTH], 6.0) &&
                  near(hand->value[REDDO2D_BONE_INHERIT], (double)REDDO2D_INHERIT_NORMAL) &&
                  near(hand->value[REDDO2D_BONE_COLOR], (double)0x989898ffu),
              "a child takes the default of Spine for each value that it leaves out, and keeps those that it gives");
    cli_check(REDDO2D_SKELETON_KIND(place_of("walk")) == REDDO2D_SKELETON_ANIMATION, "an animation is a name");
}

static void slots_checked(void)
{
    const Reddo2dSlot *const sleeve = &s_skeleton.slots[0];
    const Reddo2dSlot *const body = &s_skeleton.slots[1];
    cli_check((sleeve->bone == 1u) && same(sleeve->attachment, "sleeve") &&
                  near(sleeve->value[REDDO2D_SLOT_BLEND], (double)REDDO2D_BLEND_ADDITIVE) &&
                  near(sleeve->value[REDDO2D_SLOT_DARK], (double)0x102030u) &&
                  near(sleeve->value[REDDO2D_SLOT_COLOR], (double)0xffffffffu) &&
                  ((sleeve->given & (1u << REDDO2D_SLOT_DARK)) != 0u),
              "a `slot` finds its bone, and holds its attachment, its blend, its dark color and a white tint");
    cli_check((body->bone == 0u) && near(body->value[REDDO2D_SLOT_COLOR], (double)0x80808080u) &&
                  ((body->given & (1u << REDDO2D_SLOT_DARK)) == 0u),
              "a `slot` of a root finds the root, and a `slot` with no dark color has none");
}

// the attachment `name` of the `slot` `slot` in the default skin
static const Reddo2dAttachment *attachment_of(unsigned int slot, const char *name)
{
    const unsigned int at = EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton,
                                       .skin = 0u, .slot = slot, .name = name);
    return (at == REDDO2D_NONE) ? EMBED_NULL : &s_skeleton.attachments[at];
}

static void attachments_checked(void)
{
    const Reddo2dAttachment *const sleeve = attachment_of(0u, "sleeve");
    const Reddo2dAttachment *const hat = attachment_of(0u, "hat");
    const Reddo2dAttachment *const box = attachment_of(1u, "hitbox");
    const Reddo2dAttachment *const mark = attachment_of(1u, "mark");
    cli_check((sleeve != EMBED_NULL) && (hat != EMBED_NULL) && (box != EMBED_NULL) && (mark != EMBED_NULL) &&
                  (attachment_of(1u, "sleeve") == EMBED_NULL),
              "each attachment is found by its skin, its `slot` and its name, and no other is");
    cli_check((sleeve != EMBED_NULL) && same(sleeve->path, "arm-left") &&
                  near(sleeve->value[REDDO2D_ATTACHMENT_X], 2.0) &&
                  near(sleeve->value[REDDO2D_ATTACHMENT_SCALE_X], 2.0) &&
                  near(sleeve->value[REDDO2D_ATTACHMENT_SCALE_Y], 1.0) && (sleeve->shapes == 0u),
              "a region names its image, and takes the scale and the color that it leaves out");
    const Reddo2dShape *const circle = (hat != EMBED_NULL) ? &s_skeleton.shapes[hat->first_shape] : EMBED_NULL;
    cli_check((hat != EMBED_NULL) && same(hat->path, "hat") && (hat->shapes == 2u) && (circle != EMBED_NULL) &&
                  (circle->kind == REDDO2D_SHAPE_CIRCLE) && (circle->number[2] == 6.0f) &&
                  (circle->color == 0xc03030ffu) && (circle->stroke == 0.0f) &&
                  (circle[1].kind == REDDO2D_SHAPE_PATH) && (circle[1].stroke == 2.0f) &&
                  (circle[1].data_length == 11u) &&
                  EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_skeleton.strings + circle[1].data,
                             .other = "M 0 0 L 4 4", .cap = 11u),
              "a region of shapes has its own name for an image, and each shape holds its numbers, color and pen");
    cli_check((box != EMBED_NULL) && (box->type == REDDO2D_ATTACHMENT_BOUNDINGBOX) && (box->numbers == 8u) &&
                  (s_skeleton.numbers[box->first_number + 4u] == 24.0f) &&
                  near(box->value[REDDO2D_ATTACHMENT_COLOR], (double)0x00ff00ffu),
              "the lines of `vertices` add their points to one polygon");
    cli_check((mark != EMBED_NULL) && (mark->type == REDDO2D_ATTACHMENT_POINT) &&
                  near(mark->value[REDDO2D_ATTACHMENT_Y], 5.0),
              "a point needs no body and no `end`");
    cli_check((s_skeleton.skins[0].links == 1u) &&
                  (s_skeleton.links[s_skeleton.skins[0].first_link] == place_of("hero.target")),
              "the bones of a skin are found by their names");
}

static void constraints_checked(void)
{
    const Reddo2dConstraint *const ik = constraint_of("hero.leg.ik");
    const Reddo2dConstraint *const follow = constraint_of("hero.follow");
    const Reddo2dConstraint *const rope = constraint_of("hero.rope");
    const Reddo2dConstraint *const sway = constraint_of("hero.sway");
    cli_check((ik->kind == REDDO2D_CONSTRAINT_IK) && (ik->links == 2u) &&
                  (s_skeleton.links[ik->first_link + 1u] == place_of("hero.leg.lower")) &&
                  (ik->target == place_of("hero.target")) && near(ik->value[REDDO2D_IK_MIX], 1.0) &&
                  near(ik->value[REDDO2D_IK_SOFTNESS], 2.0) && near(ik->value[REDDO2D_IK_BEND_POSITIVE], 1.0),
              "an ik finds its two bones and its target, and bends the way of Spine with a mix of 1");
    cli_check(near(follow->value[REDDO2D_TRANSFORM_MIX_X], 0.5) && near(follow->value[REDDO2D_TRANSFORM_MIX_Y], 0.5) &&
                  near(follow->value[REDDO2D_TRANSFORM_MIX_ROTATE], 1.0) &&
                  near(follow->value[REDDO2D_TRANSFORM_LOCAL], 1.0),
              "a transform with no mix of y takes its mix of x");
    cli_check((rope->target == place_of("hero.body")) && near(rope->value[REDDO2D_PATH_SPACING_MODE], 2.0) &&
                  near(rope->value[REDDO2D_PATH_POSITION_MODE], 1.0),
              "a path targets a `slot`, and takes percent for the mode of a place that it leaves out");
    cli_check((sway->links == 1u) && (sway->target == REDDO2D_NONE) && near(sway->value[REDDO2D_PHYSICS_FPS], 30.0) &&
                  near(sway->value[REDDO2D_PHYSICS_STRENGTH], 100.0) &&
                  near(sway->value[REDDO2D_PHYSICS_INERTIA_GLOBAL + 4u], 1.0),
              "a physics has one bone and no target, and takes the values of Spine that it leaves out");
    const Reddo2dEvent *const step = &s_skeleton.events[0];
    cli_check(near(step->value[REDDO2D_EVENT_INT], 3.0) && (step->text[1] == 9u) &&
                  EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_skeleton.strings + step->text[0],
                             .other = "left foot", .cap = 9u),
              "an event holds its values and the place of its quoted string");
    cli_check((s_skeleton.tags[0].from == 2u) && (s_skeleton.tags[0].to == 5u) &&
                  (s_skeleton.tags[0].direction == REDDO2D_TAG_PINGPONG),
              "a tag holds its frames and its direction");
    const Reddo2dPsd *const psd = &s_skeleton.psds[0];
    cli_check((s_skeleton.count.psds == 1u) && (psd->line == s_skeleton.tags[0].line + 1u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = psd->path, .other = "art/a b.psd",
                             .cap = REDDO2D_CHAIN_BYTES) &&
                  near(psd->value[REDDO2D_PSD_FILE_SCALE], 0.5) && near(psd->value[REDDO2D_PSD_FILE_PAD], 3.0) &&
                  near(psd->value[REDDO2D_PSD_FILE_TRIM], 1.0) && near(psd->value[REDDO2D_PSD_FILE_HIDDEN], 1.0) &&
                  near(psd->value[REDDO2D_PSD_FILE_DELETE], 0.0),
              "a PSD file holds its path and the settings of its import");
}

static void animation_checked(void)
{
    const Reddo2dAnimation *const walk = &s_skeleton.animations[0];
    const Reddo2dKey *const keys = &s_skeleton.keys[walk->first_key];
    cli_check((walk->keys == 9u) && near(walk->duration, 0.5), "the animation holds its keys and its time");
    cli_check((walk->line == 33u) && (walk->end_line == 46u), "the animation holds the lines of its head and its end");
    cli_check((keys[0].timeline == REDDO2D_TIMELINE_ROTATE) && near(keys[0].value[0], -20.0) &&
                  (keys[1].timeline == REDDO2D_TIMELINE_ROTATE) && near(keys[1].time, 0.5) &&
                  near(keys[1].value[0], 57.29577951308232) && (keys[1].curve == REDDO2D_CURVE_STEPPED),
              "the keys of a timeline go together by time, and a turn in radians goes as degrees");
    cli_check((keys[2].timeline == REDDO2D_TIMELINE_TRANSLATE) && near(keys[2].value[1], -4.0) &&
                  (keys[2].curve == REDDO2D_CURVE_BEZIER) && (keys[2].bezier[2] == 0.75f),
              "a key holds the values in pixels and the bezier of its time");
    cli_check((keys[3].timeline == REDDO2D_TIMELINE_ATTACHMENT) && same(keys[3].name, "hat") &&
                  (keys[4].timeline == REDDO2D_TIMELINE_RGBA) && near(keys[4].value[0], (double)0xff000080u) &&
                  (keys[5].timeline == REDDO2D_TIMELINE_DRAWORDER) && near(keys[5].value[0], -1.0),
              "a `slot` key holds its attachment, its color, and its move in the draw order");
    cli_check((keys[6].timeline == REDDO2D_TIMELINE_MIX) && near(keys[6].value[0], 0.5) &&
                  near(keys[6].value[1], 2.0) && near(keys[6].value[2], 1.0),
              "a mix key takes the values of its ik that it leaves out");
    cli_check((keys[7].timeline == REDDO2D_TIMELINE_RESET) && (keys[8].timeline == REDDO2D_TIMELINE_EVENT) &&
                  near(keys[8].value[REDDO2D_EVENT_INT], 3.0) && near(keys[8].value[REDDO2D_EVENT_FLOAT], 1.5),
              "an event key takes the values of its event that it leaves out");
}

// the answer of the read of `text`, with its line into `line`
static int refused(const char *text, unsigned int answer, unsigned int line)
{
    unsigned int at = 0u;
    return (read_of(text, &at) == answer) && (at == line) && (s_skeleton.count.bones == 0u);
}

static void refusals_checked(void)
{
    cli_check(refused("bone a\n", REDDO2D_NO_HEAD, 1u), "a statement before the head is a refusal at its line");
    cli_check(refused("skeleton s\nbone a\nshape b\n", REDDO2D_UNKNOWN, 3u), "an unknown statement is a refusal");
    cli_check(refused("skeleton s\nbone a.b\nbone a\n", REDDO2D_NAME_UNKNOWN, 2u),
              "a bone before its parent is a refusal at the line of the child");
    cli_check(refused("skeleton s\nbone a\nslot a\n", REDDO2D_TWICE, 3u), "a name that comes twice is a refusal");
    cli_check(refused("skeleton s\nbone a size 2\n", REDDO2D_UNKNOWN, 2u), "an unknown key is a refusal");
    cli_check(refused("skeleton s\nbone a x two\n", REDDO2D_NUMBER, 2u), "a word that is no number is a refusal");
    cli_check(refused("skeleton s\nbone a x 1 x 2\n", REDDO2D_TWICE, 2u), "a key that comes twice is a refusal");
    cli_check(refused("skeleton s\nslot a\n", REDDO2D_NAME_UNKNOWN, 2u), "a `slot` with no bone is a refusal");
    cli_check(refused("skeleton s\nbone a\nanimation w\na.rotate(10)\nend\n", REDDO2D_NO_HEAD, 4u),
              "a key before a time is a refusal");
    cli_check(refused("skeleton s\npsd a.psd scale 0\n", REDDO2D_RANGE, 2u) &&
                  refused("skeleton s\npsd a.psd scale x\n", REDDO2D_NUMBER, 2u) &&
                  refused("skeleton s\npsd\n", REDDO2D_WORD_COUNT, 2u),
              "a PSD file with no path, or with a setting that no import takes, is a refusal");
    cli_check(refused("skeleton s\nbone a\nanimation w\ntime 1\ntime 1\nend\n", REDDO2D_RANGE, 5u),
              "a time that does not come after the time before it is a refusal");
    cli_check(refused("skeleton s\nbone a\nanimation w\ntime 0\na.alpha(1)\nend\n", REDDO2D_UNKNOWN, 5u),
              "a timeline of a `slot` on a bone is a refusal");
    cli_check(refused("skeleton s\nbone a\nanimation w\ntime 0\na.rotate(px 1)\nend\n", REDDO2D_UNKNOWN, 5u),
              "a unit that its timeline does not take is a refusal");
    cli_check(refused("skeleton s\nbone a\nanimation w\ntime 0\nb.rotate(1)\nend\n", REDDO2D_NAME_UNKNOWN, 5u),
              "a chain that names nothing is a refusal");
    cli_check(refused("skeleton s\nbone a\nanimation w\ntime 0\na.rotate(1)\na.rotate(2)\nend\n", REDDO2D_TWICE, 6u),
              "two keys of one timeline at one time are a refusal");
    cli_check(refused("skeleton s\nbone a\nskin k\n", REDDO2D_BLOCK, 3u), "a block left open is a refusal");
    cli_check(refused("skeleton s\nend\n", REDDO2D_BLOCK, 2u), "an `end` at the top is a refusal");
    cli_check(refused("skeleton s\nbone a\nslot a.s\nskin k\nattachment a.s.p point\nattachment a.s.p point\nend\n",
                      REDDO2D_TWICE, 6u),
              "an attachment of a `slot` that comes twice in a skin is a refusal");
    cli_check(refused("skeleton s\nbone a\nslot a.s\nskin k\nattachment a.s.b clipping\nvertices 1 2 3 4\nend\nend\n",
                      REDDO2D_WORD_COUNT, 5u),
              "a clip of two vertices is a refusal");
    cli_check(refused("skeleton s\nbone a\nslot a.s\nskin k\nattachment a.s.b boundingbox\nvertices 1 2\nend\nend\n",
                      REDDO2D_WORD_COUNT, 5u),
              "a polygon of fewer than three points is a refusal at its attachment");
    cli_check(refused("skeleton s\nik a.ik bones a target a\n", REDDO2D_NAME_UNKNOWN, 2u),
              "a constraint whose bones name nothing is a refusal");
    cli_check(refused("skeleton s\nbone \"a\n", REDDO2D_UNKNOWN, 2u), "a quote that does not close is a refusal");
}

// the text of names that two kinds share, and of names with blanks, commas and brackets
static const char s_shared[] = "skeleton t\n"
                               "bone root\n"
                               "bone \"root.my arm\" length 10\n"
                               "slot \"root.my arm.a (b)\" attachment \"my, hat\"\n"
                               "transform sway bones \"root.my arm\" target root\n"
                               "physics sway bone root rotate 1\n"
                               "physics alone bone root rotate 1\n"
                               "slider walk animation walk\n"
                               "event walk\n"
                               "skin walk bones root transform sway physics alone sway\n"
                               "attachment \"root.my arm.a (b).my, hat\" region width 4 height 4\n"
                               "end\n"
                               "animation walk\n"
                               "time 0\n"
                               "\"root.my arm\".rotate(10)\n"
                               "\"root.my arm.a (b)\".attachment(\"my, hat\")\n"
                               "transform sway.mix(0.5)\n"
                               "physics sway.mix(0.25)\n"
                               "sway.wind(2)\n"
                               "alone.wind(3)\n"
                               "walk.time(1)\n"
                               "event walk\n"
                               "end\n"
                               "animation \"run (fast), left\"\n"
                               "end\n";

// the target of the key of the timeline `timeline` with the first value `value`, REDDO2D_NONE for none
static unsigned int keyed_of(unsigned int timeline, double value)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < s_skeleton.count.keys; at += 1u)
    {
        const Reddo2dKey *const key = &s_skeleton.keys[at];
        found = ((key->timeline == timeline) && near(key->value[0], value)) ? key->target : found;
    }
    return found;
}

// the place of the thing that `name` names in the scope `scope`
static unsigned int scoped(const char *name, unsigned int scope)
{
    return EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = name,
                      .scopes = REDDO2D_SCOPE_BIT(scope));
}

static void names_checked(void)
{
    unsigned int line = 0u;
    cli_check((read_of(s_shared, &line) == REDDO2D_READ) && (s_skeleton.count.keys == 8u),
              "a slider, an event, a skin and an animation can share a name, and so can two kinds of constraint");
    const unsigned int turned = scoped("sway", REDDO2D_SCOPE_CONSTRAINT(REDDO2D_CONSTRAINT_TRANSFORM));
    const unsigned int sprung = scoped("sway", REDDO2D_SCOPE_CONSTRAINT(REDDO2D_CONSTRAINT_PHYSICS));
    const unsigned int slid = scoped("walk", REDDO2D_SCOPE_CONSTRAINT(REDDO2D_CONSTRAINT_SLIDER));
    cli_check((turned != REDDO2D_NONE) && (sprung != REDDO2D_NONE) && (turned != sprung) &&
                  (keyed_of(REDDO2D_TIMELINE_MIX, 0.5) == turned) && (keyed_of(REDDO2D_TIMELINE_MIX, 0.25) == sprung),
              "a key with the kind of its constraint goes to that constraint");
    cli_check(
        (keyed_of(REDDO2D_TIMELINE_WIND, 2.0) == sprung) && (keyed_of(REDDO2D_TIMELINE_TIME, 1.0) == slid) &&
            (s_skeleton.constraints[REDDO2D_SKELETON_INDEX(slid)].target == scoped("walk", REDDO2D_SCOPE_ANIMATION)),
        "a timeline that one kind has needs no kind before the name");
    const Reddo2dSkin *const skin = &s_skeleton.skins[0];
    const unsigned int *const links = &s_skeleton.links[skin->first_link];
    cli_check((skin->links == 4u) && (links[0] == place_of("root")) && (links[1] == turned) &&
                  (links[2] == place_of("alone")) && (links[3] == sprung),
              "each list of a skin names the constraints of its kind");
    cli_check((keyed_of(REDDO2D_TIMELINE_ROTATE, 10.0) == place_of("root.my arm")) &&
                  same(s_skeleton.slots[0].name, "root.my arm.a (b)") &&
                  same(s_skeleton.attachments[0].name, "my, hat") &&
                  same(s_skeleton.animations[1].name, "run (fast), left"),
              "a name in quotes holds its blanks, its commas and its brackets");
    cli_check(refused("skeleton s\nbone a\ntransform b bones a target a\nphysics b bone a\nanimation w\ntime 0\n"
                      "b.mix(1)\nend\n",
                      REDDO2D_TWICE, 7u),
              "a key whose name alone names two constraints is a refusal");
    cli_check(refused("skeleton s\nbone a\nanimation w\nend\nanimation w\nend\n", REDDO2D_TWICE, 5u),
              "two animations of one name are a refusal");
    cli_check(refused("skeleton s\nbone \"a b\"\nanimation w\ntime 0\na b.rotate(1)\nend\n", REDDO2D_UNKNOWN, 5u),
              "a name with a blank and no quotes is a refusal");
}

// the keys of the long animation, and the bytes of the text of each at most
#define CHECK_LONG_KEYS 100000u
#define CHECK_LONG_BYTES 48u

// an animation of 100000 keys reads whole, each key at its own time
static void long_checked(void)
{
    const embed_word room = ((embed_word)CHECK_LONG_KEYS * CHECK_LONG_BYTES) + 64u;
    char *const text = g_platform_guard->temporary_buf_alloc(room, g_view_owner);
    if (text == EMBED_NULL)
    {
        cli_check(0, "the text of the long animation has a cell");
        return;
    }
    VerbaLinea line = mmgr_line_over(text, room);
    mmgr_line_put(&line, "skeleton a\nbone b\nanimation walk\n");
    for (unsigned int at = 0u; at < CHECK_LONG_KEYS; at += 1u)
    {
        mmgr_line_put(&line, "time ");
        mmgr_line_decimal(&line, at, 1u);
        mmgr_line_put(&line, "\nb.rotate(deg ");
        mmgr_line_decimal(&line, at % 360u, 1u);
        mmgr_line_put(&line, ")\n");
    }
    mmgr_line_put(&line, "end\n");
    // the room of the text fits an unsigned int
    const unsigned int length = (unsigned int)mmgr_line_finish(&line);
    Reddo2dSkeletonCounts counts;
    Reddo2dSkeleton skeleton;
    unsigned int refused = 0u;
    unsigned int answer =
        EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = length, .counts_out = &counts);
    cli_check((answer == REDDO2D_READ) && (counts.keys >= CHECK_LONG_KEYS), "the count has each key of the animation");
    // the tables of the check fit a size
    const embed_word bytes = (embed_word)EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts);
    void *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_view_owner);
    int whole = cell != EMBED_NULL;
    if (whole)
    {
        EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = cell, .skeleton = &skeleton);
        answer = EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length,
                            .skeleton = &skeleton, .owner = g_view_owner, .line_out = &refused);
        whole = (answer == REDDO2D_READ) && (skeleton.count.keys == CHECK_LONG_KEYS);
    }
    for (unsigned int at = 0u; whole && (at < CHECK_LONG_KEYS); at += 1u)
    {
        whole = (skeleton.keys[at].time == (double)at) && (skeleton.keys[at].value[0] == (double)(at % 360u));
    }
    cli_check(whole, "an animation of 100000 keys reads, each at its time with its value");
    g_platform_guard->buf_release(cell, g_view_owner);
    g_platform_guard->buf_release(text, g_view_owner);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    head_checked();
    bones_checked();
    slots_checked();
    attachments_checked();
    constraints_checked();
    animation_checked();
    long_checked();
    refusals_checked();
    names_checked();
    return cli_on_check();
}
