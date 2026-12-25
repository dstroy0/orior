// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_path.c: the path constraint of a pose, as PathConstraint of the runtimes of Spine gives it. The path is the path
// attachment of the target `slot`, and its vertices come in the world first (pose_mesh.c). The bones of the constraint
// then go along the path, each at a space from the bone before it, and turn to follow it.
//
// A path of constant speed measures each of its curves in the world, in 10 parts for each curve. A path that is not of
// constant speed takes the `lengths` of the file. The spaces come from the spacing mode, and the turns from the
// rotate mode. The work of one apply lies on the stack, at the bounds of a skeleton.
//
// The position handle of the editor takes its place from the same walk, and thus it is where the first bone goes
#include "pose_internal.h"

// the least length and the least space that the path divides by, as Spine gives it
#define PATH_SMALL 0.00001f
#define PATH_PI ((float)ARITH_PI)

// the codes of the modes, in the order of their words in skeleton_format.md
#define PATH_POSITION_PERCENT 1u
#define PATH_SPACING_LENGTH 0u
#define PATH_SPACING_PERCENT 2u
#define PATH_SPACING_PROPORTIONAL 3u
#define PATH_ROTATE_TANGENT 0u
#define PATH_ROTATE_CHAIN 1u
#define PATH_ROTATE_CHAIN_SCALE 2u

// The work of one apply. It holds the vertices of the path in the world and their count in numbers, and the vertices
// of the walk. Then it holds the space before each bone and the length of each bone. It holds the place and the turn
// of each bone on the path. Last come the length to the end of each curve, and to the end of each part of one curve
typedef struct
{
    float all[2u * REDDO2D_PATH_VERTICES];
    unsigned int numbers;
    float world[(2u * REDDO2D_PATH_VERTICES) + 2u];
    float spaces[REDDO2D_BONES + 1u];
    float lengths[REDDO2D_BONES];
    float out[(3u * (REDDO2D_BONES + 1u)) + 2u];
    float curves[REDDO2D_PATH_VERTICES / 3u];
    float parts[10];
} PathWork;

// The point at `p` before the start of the path, on the line of its first two points `point`
static void path_before(float p, const float *point, float *out)
{
    const float turn = arith_atan2_f32(point[3] - point[1], point[2] - point[0]);
    out[0] = point[0] + (p * arith_cos_f32(turn));
    out[1] = point[1] + (p * arith_sin_f32(turn));
    out[2] = turn;
}

// The point at `p` past the end of the path, on the line of its last two points `point`
static void path_after(float p, const float *point, float *out)
{
    const float turn = arith_atan2_f32(point[3] - point[1], point[2] - point[0]);
    out[0] = point[2] + (p * arith_cos_f32(turn));
    out[1] = point[3] + (p * arith_sin_f32(turn));
    out[2] = turn;
}

// The point at `p`, from 0 to 1, of the curve of the eight numbers `curve`: a knot, two handles and a knot. The turn of
// the tangent goes into `out` where `tangents` is 1
static void path_on_curve(float p, const float *curve, float *out, int tangents)
{
    if ((p < PATH_SMALL) || arith_is_nan((double)p))
    {
        out[0] = curve[0];
        out[1] = curve[1];
        out[2] = arith_atan2_f32(curve[3] - curve[1], curve[2] - curve[0]);
        return;
    }
    const float tt = p * p;
    const float ttt = tt * p;
    const float u = 1.0f - p;
    const float uu = u * u;
    const float uuu = uu * u;
    const float ut = u * p;
    const float ut3 = ut * 3.0f;
    const float uut3 = u * ut3;
    const float utt3 = ut3 * p;
    const float x = (curve[0] * uuu) + (curve[2] * uut3) + (curve[4] * utt3) + (curve[6] * ttt);
    const float y = (curve[1] * uuu) + (curve[3] * uut3) + (curve[5] * utt3) + (curve[7] * ttt);
    out[0] = x;
    out[1] = y;
    if (!tangents)
    {
        return;
    }
    out[2] = (p < 0.001f) ? arith_atan2_f32(curve[3] - curve[1], curve[2] - curve[0])
                          : arith_atan2_f32(y - ((curve[1] * uu) + (curve[3] * ut * 2.0f) + (curve[5] * tt)),
                                            x - ((curve[0] * uu) + (curve[2] * ut * 2.0f) + (curve[4] * tt)));
}

// The eight numbers of a curve copied from the vertices of the path, from the number `from`. A place past the end
// wraps to the start, as the last curve of a closed path takes its end from its first knot
static void path_curve_copied(const PathWork *work, unsigned int from, float *curve)
{
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        curve[at] = work->all[(from + at) % work->numbers];
    }
}

// The place on its curve of the length `p`, from 0 to 1, by the lengths to the end of each curve. The curve goes into
// `curve`, which starts at the curve where the walk is, and stops at the curve `last`
static float path_curve_found(const float *lengths, float p, unsigned int *curve, unsigned int last)
{
    while ((p > lengths[*curve]) && (*curve < last))
    {
        *curve += 1u;
    }
    const float before = (*curve == 0u) ? 0.0f : lengths[*curve - 1u];
    return (p - before) / (lengths[*curve] - before);
}

float pose_path_measured(const float *world, unsigned int count, float *curves)
{
    float length = 0.0f;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const float *const w = &world[6u * at];
        const float tmpx = (w[0] - (w[2] * 2.0f) + w[4]) * 0.1875f;
        const float tmpy = (w[1] - (w[3] * 2.0f) + w[5]) * 0.1875f;
        const float dddfx = (((w[2] - w[4]) * 3.0f) - w[0] + w[6]) * 0.09375f;
        const float dddfy = (((w[3] - w[5]) * 3.0f) - w[1] + w[7]) * 0.09375f;
        float ddfx = (tmpx * 2.0f) + dddfx;
        float ddfy = (tmpy * 2.0f) + dddfy;
        float dfx = ((w[2] - w[0]) * 0.75f) + tmpx + (dddfx * 0.16666667f);
        float dfy = ((w[3] - w[1]) * 0.75f) + tmpy + (dddfy * 0.16666667f);
        length += arith_hypot_f32(dfx, dfy);
        dfx += ddfx;
        dfy += ddfy;
        ddfx += dddfx;
        ddfy += dddfy;
        length += arith_hypot_f32(dfx, dfy);
        dfx += ddfx;
        dfy += ddfy;
        length += arith_hypot_f32(dfx, dfy);
        dfx += ddfx + dddfx;
        dfy += ddfy + dddfy;
        length += arith_hypot_f32(dfx, dfy);
        curves[at] = length;
    }
    return length;
}

void pose_path_lengths(const float *places, unsigned int vertices, int closed, float *lengths)
{
    const unsigned int knots = vertices / 3u;
    const unsigned int numbers = 2u * vertices;
    const unsigned int curves = closed ? knots : (knots - 1u);
    const unsigned int count = closed ? (numbers + 2u) : (numbers - 4u);
    float world[(2u * REDDO2D_PATH_VERTICES) + 2u];
    // the first knot begins the walk, and the handle before it ends a closed one
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        world[at] = places[(at + 2u) % numbers];
    }
    const float whole = pose_path_measured(world, curves, lengths);
    lengths[knots - 1u] = closed ? lengths[knots - 1u] : whole;
}

// The length to the end of each of the 10 parts of the curve `w`, as Spine measures them. The answer is the length of
// the curve
static float path_parts_measured(PathWork *work, const float *w)
{
    const float tmpx = (w[0] - (w[2] * 2.0f) + w[4]) * 0.03f;
    const float tmpy = (w[1] - (w[3] * 2.0f) + w[5]) * 0.03f;
    const float dddfx = (((w[2] - w[4]) * 3.0f) - w[0] + w[6]) * 0.006f;
    const float dddfy = (((w[3] - w[5]) * 3.0f) - w[1] + w[7]) * 0.006f;
    float ddfx = (tmpx * 2.0f) + dddfx;
    float ddfy = (tmpy * 2.0f) + dddfy;
    float dfx = ((w[2] - w[0]) * 0.3f) + tmpx + (dddfx * 0.16666667f);
    float dfy = ((w[3] - w[1]) * 0.3f) + tmpy + (dddfy * 0.16666667f);
    float length = arith_hypot_f32(dfx, dfy);
    work->parts[0] = length;
    for (unsigned int at = 1u; at < 8u; at += 1u)
    {
        dfx += ddfx;
        dfy += ddfy;
        ddfx += dddfx;
        ddfy += dddfy;
        length += arith_hypot_f32(dfx, dfy);
        work->parts[at] = length;
    }
    dfx += ddfx;
    dfy += ddfy;
    length += arith_hypot_f32(dfx, dfy);
    work->parts[8] = length;
    dfx += ddfx + dddfx;
    dfy += ddfy + dddfy;
    length += arith_hypot_f32(dfx, dfy);
    work->parts[9] = length;
    return length;
}

// The multiplier of the spaces for the spacing mode `spacing` and a path of `length`, with `count` spaces
static float path_multiplier(unsigned int spacing, float length, unsigned int count)
{
    if (spacing == PATH_SPACING_PERCENT)
    {
        return length;
    }
    return (spacing == PATH_SPACING_PROPORTIONAL) ? (length / (float)count) : 1.0f;
}

// The place `p` on the path wrapped into a closed path of `length`, or kept for the ends of an open one
static float path_wrapped(float p, float length, int closed)
{
    return closed ? arith_remainder_f32(p, length) : p;
}

// The places of `count` spaces on a path whose curves have the lengths of the file. The call computeWorldPositions of
// Spine gives them in this way for a path that is not of constant speed
static float path_placed_by_lengths(PathWork *work, const float *values, unsigned int count, int tangents, int closed)
{
    const float *const lengths = work->curves;
    const unsigned int curves = (work->numbers / 6u) - (closed ? 1u : 2u);
    const float length = lengths[curves];
    float position = values[REDDO2D_PATH_POSITION];
    position *= ((unsigned int)values[REDDO2D_PATH_POSITION_MODE] == PATH_POSITION_PERCENT) ? length : 1.0f;
    const float multiplier = path_multiplier((unsigned int)values[REDDO2D_PATH_SPACING_MODE], length, count);
    float curve_numbers[8];
    unsigned int curve = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const float space = work->spaces[at] * multiplier;
        position += space;
        float p = path_wrapped(position, length, closed);
        float *const out = &work->out[3u * at];
        curve = closed ? 0u : curve;
        if ((!closed) && (p < 0.0f))
        {
            path_before(p, &work->all[2], out);
            continue;
        }
        if ((!closed) && (p > length))
        {
            path_after(p - length, &work->all[work->numbers - 6u], out);
            continue;
        }
        p = path_curve_found(lengths, p, &curve, curves);
        path_curve_copied(work, (6u * curve) + 2u, curve_numbers);
        path_on_curve(p, curve_numbers, out, tangents || ((at > 0u) && (space < PATH_SMALL)));
    }
    return length;
}

// The places of `count` spaces on a path of constant speed, as computeWorldPositions of Spine gives them. Each curve
// of the walk takes its length in the world, and the place on a curve goes by the lengths of its 10 parts
static float path_placed_by_speed(PathWork *work, const float *values, unsigned int count, int tangents, int closed)
{
    unsigned int numbers = work->numbers;
    unsigned int curves = numbers / 6u;
    if (closed)
    {
        numbers += 2u;
        for (unsigned int at = 0u; at < numbers; at += 1u)
        {
            work->world[at] = work->all[(at + 2u) % work->numbers];
        }
    }
    else
    {
        curves -= 1u;
        numbers -= 4u;
        for (unsigned int at = 0u; at < numbers; at += 1u)
        {
            work->world[at] = work->all[at + 2u];
        }
    }
    const float length = pose_path_measured(work->world, curves, work->curves);
    float position = values[REDDO2D_PATH_POSITION];
    position *= ((unsigned int)values[REDDO2D_PATH_POSITION_MODE] == PATH_POSITION_PERCENT) ? length : 1.0f;
    const float multiplier = path_multiplier((unsigned int)values[REDDO2D_PATH_SPACING_MODE], length, count);
    unsigned int curve = 0u;
    unsigned int part = 0u;
    unsigned int measured = REDDO2D_NONE;
    float curve_length = 0.0f;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const float space = work->spaces[at] * multiplier;
        position += space;
        float p = path_wrapped(position, length, closed);
        float *const out = &work->out[3u * at];
        curve = closed ? 0u : curve;
        part = closed ? 0u : part;
        if ((!closed) && (p < 0.0f))
        {
            path_before(p, &work->world[0], out);
            continue;
        }
        if ((!closed) && (p > length))
        {
            path_after(p - length, &work->world[numbers - 4u], out); // NOSONAR
            continue;
        }
        p = path_curve_found(work->curves, p, &curve, curves - 1u);
        const float *const w = &work->world[6u * curve];
        if (curve != measured)
        {
            curve_length = path_parts_measured(work, w);
            measured = curve;
            part = 0u;
        }
        p = path_curve_found(work->parts, p * curve_length, &part, 9u) + (float)part;
        path_on_curve(p * 0.1f, w, out, tangents || ((at > 0u) && (space < PATH_SMALL)));
    }
    return length;
}

// The places of `count` spaces on the path `path`, by its speed or by the lengths of the file. The answer is the length
// of the path
static float path_placed(PathWork *work, const Reddo2dSkeleton *skeleton, const Reddo2dAttachment *path,
                         const float *values, unsigned int count, int tangents)
{
    const int closed = path->value[REDDO2D_ATTACHMENT_CLOSED] != 0.0;
    if (path->value[REDDO2D_ATTACHMENT_CONSTANT_SPEED] != 0.0)
    {
        return path_placed_by_speed(work, values, count, tangents, closed);
    }
    for (unsigned int length = 0u; length < path->lengths; length += 1u)
    {
        work->curves[length] = skeleton->numbers[path->first_length + length];
    }
    return path_placed_by_lengths(work, values, count, tangents, closed);
}

// The space before each bone, and the length of each bone in the world where the rotate mode scales, as the spacing
// mode gives them. The first space is 0
static void path_spaced(PathWork *work, const Reddo2dPose *pose, const unsigned int *links, unsigned int count,
                        const float *values)
{
    const unsigned int mode = (unsigned int)values[REDDO2D_PATH_SPACING_MODE];
    const float spacing = values[REDDO2D_PATH_SPACING];
    float sum = 0.0f;
    work->spaces[0] = 0.0f;
    for (unsigned int at = 0u; (at + 1u) < count; at += 1u)
    {
        const unsigned int bone = REDDO2D_SKELETON_INDEX(links[at]);
        const Reddo2dPoseBone *const posed = &pose->bones[bone];
        const float setup = (float)pose->skeleton->bones[bone].value[REDDO2D_BONE_LENGTH];
        const float length = arith_hypot_f32(setup * posed->a, setup * posed->c);
        const int short_bone = (mode != PATH_SPACING_PERCENT) && (setup < PATH_SMALL);
        work->lengths[at] = short_bone ? 0.0f : length;
        float space = spacing;
        if ((!short_bone) && (mode == PATH_SPACING_PROPORTIONAL))
        {
            space = length;
            sum += length;
        }
        else if ((!short_bone) && (mode != PATH_SPACING_PERCENT))
        {
            space = (((mode == PATH_SPACING_LENGTH) ? (setup + spacing) : spacing) * length) / setup;
        }
        work->spaces[at + 1u] = space;
    }
    if ((mode == PATH_SPACING_PROPORTIONAL) && (sum > 0.0f))
    {
        const float scale = ((float)count / sum) * spacing;
        for (unsigned int at = 1u; at < count; at += 1u)
        {
            work->spaces[at] *= scale;
        }
    }
}

// The bone `bone` moved onto its place on the path and turned to follow it, as the loop of PathConstraint.update of
// Spine gives it. `from` holds the place of the bone on the path, and the place of the next bone after the move.
// `offset` is the turn of the constraint in radians, and `tip` puts the tip of a chain on the path
static void path_bone_put(Reddo2dPose *pose, const PathWork *work, unsigned int at, unsigned int bone,
                          const float *values, float *from, float offset, int tip)
{
    Reddo2dPoseBone *const posed = &pose->bones[bone];
    const unsigned int mode = (unsigned int)values[REDDO2D_PATH_ROTATE_MODE];
    const float mix_rotate = values[REDDO2D_PATH_MIX_ROTATE];
    posed->world_x += (from[0] - posed->world_x) * values[REDDO2D_PATH_MIX_X];
    posed->world_y += (from[1] - posed->world_y) * values[REDDO2D_PATH_MIX_Y];
    const float *const place = &work->out[3u * (at + 1u)];
    const float dx = place[0] - from[0];
    const float dy = place[1] - from[1];
    if ((mode == PATH_ROTATE_CHAIN_SCALE) && (work->lengths[at] >= PATH_SMALL))
    {
        const float scale = (((arith_hypot_f32(dx, dy) / work->lengths[at]) - 1.0f) * mix_rotate) + 1.0f;
        posed->a *= scale;
        posed->c *= scale;
    }
    from[0] = place[0];
    from[1] = place[1];
    if (mix_rotate > 0.0f)
    {
        const PoseMatrix was = {.a = posed->a, .b = posed->b, .c = posed->c, .d = posed->d};
        float turn = (mode == PATH_ROTATE_TANGENT)          ? place[-1]
                     : (work->spaces[at + 1u] < PATH_SMALL) ? place[2]
                                                            : arith_atan2_f32(dy, dx);
        turn -= arith_atan2_f32(was.c, was.a);
        if (tip)
        {
            const float length = (float)pose->skeleton->bones[bone].value[REDDO2D_BONE_LENGTH];
            const float cos = arith_cos_f32(turn);
            const float sin = arith_sin_f32(turn);
            from[0] += ((length * ((cos * was.a) - (sin * was.c))) - dx) * mix_rotate;
            from[1] += ((length * ((sin * was.a) + (cos * was.c))) - dy) * mix_rotate;
        }
        else
        {
            turn += offset;
        }
        turn = (turn > PATH_PI) ? (turn - (2.0f * PATH_PI)) : ((turn < -PATH_PI) ? (turn + (2.0f * PATH_PI)) : turn);
        turn *= mix_rotate;
        const float cos = arith_cos_f32(turn);
        const float sin = arith_sin_f32(turn);
        posed->a = (cos * was.a) - (sin * was.c);
        posed->b = (cos * was.b) - (sin * was.d);
        posed->c = (sin * was.a) + (cos * was.c);
        posed->d = (sin * was.b) + (cos * was.d);
    }
    pose_bone_applied(pose, bone);
}

// the parts of a path between two looks for the nearest place, and the rounds, each inside a part of the one before
#define PATH_LOOKS 64u
#define PATH_ROUNDS 3u

// The path of the target of the constraint `constraint` of `pose` into `work`. The answer is its place among the
// attachments, or REDDO2D_NONE where the constraint has no path on show
static unsigned int path_target_read(const Reddo2dPose *pose, unsigned int constraint, PathWork *work)
{
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    if ((constraint >= skeleton->count.constraints) ||
        (skeleton->constraints[constraint].kind != REDDO2D_CONSTRAINT_PATH))
    {
        return REDDO2D_NONE;
    }
    const unsigned int slot = REDDO2D_SKELETON_INDEX(skeleton->constraints[constraint].target);
    const unsigned int at = pose->slots[slot].attachment;
    if ((at == REDDO2D_NONE) || (skeleton->attachments[at].type != REDDO2D_ATTACHMENT_PATH))
    {
        return REDDO2D_NONE;
    }
    work->numbers = 2u * EMBED_CALL(reddo2d_pose.vertices, Reddo2dPoseCfg, .pose_read = pose, .slot = slot,
                                    .positions_out = work->all, .room = 2u * REDDO2D_PATH_VERTICES);
    return (work->numbers != 0u) ? at : REDDO2D_NONE;
}

// The places on the path of `count` positions from `from`, each `step` after the one before, in its own length. The
// answer is the length of the path
static float path_looked(PathWork *work, const Reddo2dSkeleton *skeleton, unsigned int at, float from, float step,
                         unsigned int count)
{
    // each mode is a length, and not a share
    float values[REDDO2D_CONSTRAINT_VALUES] = {0.0f};
    values[REDDO2D_PATH_POSITION] = from;
    work->spaces[0] = 0.0f;
    for (unsigned int look = 1u; look < count; look += 1u)
    {
        work->spaces[look] = step;
    }
    return path_placed(work, skeleton, &skeleton->attachments[at], values, count, 0);
}

unsigned int reddo2d_pose_path_handle(const Reddo2dPoseCfg *args)
{
    const Reddo2dPose *const pose = args->pose_read;
    PathWork work;
    const unsigned int at = path_target_read(pose, args->constraint, &work);
    if (at == REDDO2D_NONE)
    {
        return REDDO2D_PATH_NONE;
    }
    const float length = path_looked(&work, pose->skeleton, at, 0.0f, 0.0f, 1u);
    const float *const values = pose->constraint[args->constraint];
    const int percent = (unsigned int)values[REDDO2D_PATH_POSITION_MODE] == PATH_POSITION_PERCENT;
    const float position = values[REDDO2D_PATH_POSITION] * (percent ? length : 1.0f);
    (void)path_looked(&work, pose->skeleton, at, position, 0.0f, 1u);
    args->positions_out[0] = work.out[0];
    args->positions_out[1] = work.out[1];
    if (pose->skeleton->attachments[at].value[REDDO2D_ATTACHMENT_CLOSED] != 0.0)
    {
        return REDDO2D_PATH_CLOSED;
    }
    // one length before the start, the start, the end, and one length past it
    (void)path_looked(&work, pose->skeleton, at, -length, length, 4u);
    for (unsigned int place = 0u; place < 4u; place += 1u)
    {
        args->positions_out[2u + (2u * place)] = work.out[3u * place];
        args->positions_out[3u + (2u * place)] = work.out[(3u * place) + 1u];
    }
    return REDDO2D_PATH_OPEN;
}

int reddo2d_pose_path_nearest(const Reddo2dPoseCfg *args)
{
    const Reddo2dPose *const pose = args->pose_read;
    PathWork work;
    const unsigned int at = path_target_read(pose, args->constraint, &work);
    if (at == REDDO2D_NONE)
    {
        return 0;
    }
    const float length = path_looked(&work, pose->skeleton, at, 0.0f, 0.0f, 1u);
    if (!(length > PATH_SMALL))
    {
        return 0;
    }
    // an open path goes on in a line one length past each end
    const int closed = pose->skeleton->attachments[at].value[REDDO2D_ATTACHMENT_CLOSED] != 0.0;
    float from = closed ? 0.0f : -length;
    unsigned int looks = closed ? PATH_LOOKS : (3u * PATH_LOOKS);
    float step = length / (float)PATH_LOOKS;
    float found = 0.0f;
    for (unsigned int round = 0u; round < PATH_ROUNDS; round += 1u)
    {
        (void)path_looked(&work, pose->skeleton, at, from, step, looks + 1u);
        float nearest = 0.0f;
        for (unsigned int look = 0u; look <= looks; look += 1u)
        {
            const float across = work.out[3u * look] - args->x;
            const float down = work.out[(3u * look) + 1u] - args->y;
            const float far = (across * across) + (down * down);
            const int nearer = (look == 0u) || (far < nearest);
            nearest = nearer ? far : nearest;
            found = nearer ? (from + (step * (float)look)) : found;
        }
        // the next round looks in the part before the nearest place and in the one after it
        from = found - step;
        looks = PATH_LOOKS;
        step = (2.0f * step) / (float)PATH_LOOKS;
    }
    found = path_wrapped(found, length, closed);
    // a place just before the start of a closed path is near its end
    found = (closed && (found < 0.0f)) ? (found + length) : found;
    const int percent =
        (unsigned int)pose->constraint[args->constraint][REDDO2D_PATH_POSITION_MODE] == PATH_POSITION_PERCENT;
    *args->positions_out = percent ? (found / length) : found;
    return 1;
}

void pose_path_applied(Reddo2dPose *pose, unsigned int constraint_at, unsigned char *moved)
{
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    const Reddo2dConstraint *const constraint = &skeleton->constraints[constraint_at];
    const float *const values = pose->constraint[constraint_at];
    const unsigned int slot = REDDO2D_SKELETON_INDEX(constraint->target);
    const unsigned int at = pose->slots[slot].attachment;
    const int mixed = (values[REDDO2D_PATH_MIX_ROTATE] != 0.0f) || (values[REDDO2D_PATH_MIX_X] != 0.0f) ||
                      (values[REDDO2D_PATH_MIX_Y] != 0.0f);
    if ((at == REDDO2D_NONE) || (skeleton->attachments[at].type != REDDO2D_ATTACHMENT_PATH) || !mixed)
    {
        return;
    }
    const Reddo2dAttachment *const path = &skeleton->attachments[at];
    PathWork work;
    work.numbers = 2u * EMBED_CALL(reddo2d_pose.vertices, Reddo2dPoseCfg, .pose_read = pose, .slot = slot,
                                   .positions_out = work.all, .room = 2u * REDDO2D_PATH_VERTICES);
    if (work.numbers == 0u)
    {
        return;
    }
    const unsigned int *const links = &skeleton->links[constraint->first_link];
    const unsigned int bones = constraint->links;
    const unsigned int mode = (unsigned int)values[REDDO2D_PATH_ROTATE_MODE];
    const int tangents = mode == PATH_ROTATE_TANGENT;
    const unsigned int count = tangents ? bones : (bones + 1u);
    path_spaced(&work, pose, links, count, values);
    (void)path_placed(&work, skeleton, path, values, count, tangents);
    // with tangents, the place after the last bone is no place of the path, and it moves nothing
    work.out[3u * count] = 0.0f;
    work.out[(3u * count) + 1u] = 0.0f;
    float from[2] = {work.out[0], work.out[1]};
    const Reddo2dPoseBone *const target = &pose->bones[skeleton->slots[slot].bone];
    const float reflect = (((target->a * target->d) - (target->b * target->c)) > 0.0f) ? POSE_RADIANS : -POSE_RADIANS;
    const float rotation = values[REDDO2D_PATH_ROTATION];
    const int tip = (rotation == 0.0f) && (mode == PATH_ROTATE_CHAIN);
    for (unsigned int each = 0u; each < bones; each += 1u)
    {
        const unsigned int bone = REDDO2D_SKELETON_INDEX(links[each]);
        path_bone_put(pose, &work, each, bone, values, from, rotation * reflect, tip);
        moved[bone] = 1u;
    }
}
