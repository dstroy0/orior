// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_internal.h: what the tools of a skin share, and what the vertex tools share. A vertex of a set holds its numbers
// and the bones of its weights. The walk of the set finds the place of each vertex in each table. The tools put each
// vertex of a new set from an old set, and move it in the world through its bones (edit_vertex.c, edit_knot.c,
// edit_vertex_write.c)
#ifndef REDDO2D_EDIT_INTERNAL_H
#define REDDO2D_EDIT_INTERNAL_H
#include "edit.h"
#include "pose_internal.h"
#include "statement.h"

// the byte after the line `line` of the text of `args`, the end of the text for an open last line
EMBED_INLINE unsigned int edit_text_next(const Reddo2dEditCfg *args, const StatementLine *line)
{
    return (line->next < args->length) ? line->next : args->length;
}

// The bytes of the text of `args` from `from` to `to` onto `out`, with a line break where the text ends with none
EMBED_INLINE void edit_text_put(const Reddo2dEditCfg *args, unsigned int from, unsigned int to)
{
    (void)mmgr_line_put_n(args->out, args->text + from, (embed_word)to - from);
    if ((to == args->length) && (to > from) && (args->text[to - 1u] != '\n'))
    {
        mmgr_line_ch(args->out, '\n');
    }
}

// The sign of a turn of the world on the values of the bone of `drag`. It is -1 where the parent reflects and the bone
// takes the reflection of its parent, else 1 (edit.c)
float edit_turn_sign(const Reddo2dEditDrag *drag);
// 1 where the bits of `picks` name the bone `bone`, else 0 (edit_bone.c)
int edit_bone_picked(const unsigned long long *picks, unsigned int bone);
// The statement of a bone, the `length` bytes at `text`, onto `out` with `value_word` for the key `key_word`,
// EMBED_NULL to take the key out. A statement with the older key `transform` keeps it for `inherit`. 1, or 0 where the
// text is no statement of a bone or `out` is full (edit_keyed.c)
int edit_bone_keyed(const Reddo2dEditCfg *args);
// the line after the last bone under the bone `parent`, the bone itself among them (edit_bone.c)
unsigned int edit_bone_line(const Reddo2dSkeleton *skeleton, unsigned int parent);

// the least determinant of a matrix that a division takes
#define EDIT_SMALL 0.0001f
// each bone of `pose` in the world from its own values, with no constraint (edit_compensate.c)
void edit_bones_placed(Reddo2dPose *pose);
// The values of the bone `bone` of `pose` that give it the same matrix in the world under the bone `parent`, into
// `values`. The pose takes the place of each bone with no constraint. The answer has the bits of the values that
// change, 0 where a parent has no inverse (edit_compensate.c)
unsigned int edit_bone_carried(Reddo2dPose *pose, unsigned int bone, unsigned int parent, Reddo2dPoseValues *values);

// The walk of the text of a write: the byte that begins the next line, and the number of that line from 1
typedef struct
{
    unsigned int at;
    unsigned int line;
} EditWalk;
// the text of `args` from the walk to the line `line`, onto `out` where `copies` is 1 (edit_compensate.c)
void edit_walked(const Reddo2dEditCfg *args, EditWalk *walk, unsigned int line, int copies);
// The statement at the walk onto `out`, with the values of `values` that the bits of `changed` name. 1, or 0 for a
// statement of another thing (edit_compensate.c)
int edit_walk_statement(const Reddo2dEditCfg *args, EditWalk *walk, const Reddo2dPoseValues *values,
                        unsigned int changed);

// The line before which the block of a new skin goes, from 1, and 0 for the end of the text (edit_skin.c)
unsigned int edit_skin_line(const Reddo2dSkeleton *skeleton);
// 1 where no thing of `skeleton` has the name `name` or a chain under it. A chain under a new name goes to the new
// thing. The things under the chain `from` of `from_length` bytes do not count, and an empty `from` counts each
// (edit_tree_parent.c)
int edit_chain_vacant(const Reddo2dSkeleton *skeleton, const char *name, const char *from, embed_word from_length);
// The name `stem` with the first number from `first` that no thing of `skeleton` has, into `name`. The number 1 puts
// the stem alone. 1, or 0 where the name is too long (edit_skin.c)
int edit_name_free(const Reddo2dSkeleton *skeleton, const char *stem, unsigned int first, char *name);

// The name `stem` into `name`, with the number `number` after it from 2 on. 1, or 0 where the name is too long
// (edit_skin.c)
int edit_name_numbered(char *name, const char *stem, unsigned int number);
// 1 where no skin and no `placeholder` statement gives the `slot` `slot` an attachment named `name`, else 0
// (edit_skin.c)
int edit_attachment_vacant(const Reddo2dSkeleton *skeleton, unsigned int slot, const char *name);

// A part of a change of one `slot` and one attachment. First comes the line of the text that it goes before, from 1,
// and 0 for the end of the text. Then come the bytes of the text that it takes the place of, and the line at its first
// byte. The next four calls are those of edit_attachment.c
typedef struct
{
    unsigned int line;
    unsigned int at;
    unsigned int end;
    unsigned int number;
} EditPart;
// The first byte of the line of `part` found, and the line that a statement there has. With `takes` at 1, the part
// takes the place of that line
void edit_part_found(const Reddo2dEditCfg *args, EditPart *part, int takes);
// The text of `args` before the part `part` of the two in `parts` onto `out`, from the end of the part before it. The
// parts stand in the order of the text
void edit_part_led(const Reddo2dEditCfg *args, const EditPart *const parts[2], unsigned int part);
// the first line of the two parts and the line after the last into `places_out`, each 0 for the end of the text
void edit_parts_ended(const Reddo2dEditCfg *args, const EditPart *const parts[2]);
// the statement of the `slot` of `args` at `part` onto `out`, with the attachment `name` on show: 1, or 0
int edit_slot_shown_put(const Reddo2dEditCfg *args, const EditPart *part, const char *name);
// the line after the last bone and the last `slot` of the skeleton, where a new `slot` is the last in the draw order
unsigned int edit_slot_line(const Reddo2dSkeleton *skeleton);
// The line that a new attachment of the skin `default` goes before, with whether the file has that skin into `held`.
// That is the line after the statement of the skin. With no such skin, it is the line of the first skin, or the line
// where a new skin goes
unsigned int edit_default_line(const Reddo2dSkeleton *skeleton, int *held);

// The name `stem`, or `stem` with the first number from 2, that no attachment of the `slot` `slot` has, into `name`. 1,
// or 0 where none is free. A stem is a short word (edit_skin.c)
int edit_attachment_free(const Reddo2dSkeleton *skeleton, unsigned int slot, const char *stem, char *name);

// The byte past the deform key at the byte `at` and its lines of `vertices`, with the count of the lines into `lines`
// (edit_duplicate.c)
unsigned int edit_key_end(const Reddo2dEditCfg *args, unsigned int at, unsigned int *lines);

// The byte past the attachment whose statement starts at the byte `at`. A body goes to its `end`, and an attachment
// with no body ends with its statement. The lines of the attachment go into `lines` (edit_skin.c)
unsigned int edit_attachment_end(const Reddo2dEditCfg *args, unsigned int at, unsigned int *lines);
// 1 where `key` is a deform key of the attachment `attachment` (edit_skin.c)
int edit_key_deforms(const Reddo2dKey *key, const Reddo2dAttachment *attachment);
// 1 where `key` is a deform key or a sequence key of the attachment `attachment` (edit_skin.c)
int edit_key_attached(const Reddo2dKey *key, const Reddo2dAttachment *attachment);
// The words of the deform key or the sequence key `key` after its attachment and its skin, a space before each. They
// are the offset of a deform that has one, or the mode, the image and the seconds of a sequence (edit_skin.c)
void edit_key_words_put(VerbaLinea *out, const Reddo2dKey *key);

// The turn, the scale and the shear of `values` changed as those of `before` change into those of `after`. Each of the
// two comes from a matrix, and `values` keeps the split of its turn and its shear (edit.c)
void edit_values_carried(const Reddo2dPoseValues *before, const Reddo2dPoseValues *after, Reddo2dPoseValues *values);
// The values of `values` that the bits `keys` name rounded as a drag rounds them. The answer has the bits of those that
// differ from `from` after the same round (edit.c)
unsigned int edit_values_rounded(Reddo2dPoseValues *values, const Reddo2dPoseValues *from, unsigned int keys);
// `value` rounded by `round`, as a drag gives a value of a bone (edit.c)
float edit_rounded(float value, float round);
// the rounds of the values of a drag: two places after the point, and three for a scale
#define EDIT_DRAG 100.0f
#define EDIT_DRAG_SCALE 1000.0f

// the rounds of a place and of a weight: two places after the point, and four
#define EDIT_PLACE 100.0
#define EDIT_WEIGHT 10000.0
// the round of a matrix of a line of `bind`
#define EDIT_BIND 1000000.0
// A blank and the number `value` onto `out`, rounded by `round`. A rounded 0 below 0 adds 0 and loses its sign
// (edit_vertex_write.c)
void edit_number_put(VerbaLinea *out, float value, double round);

// The lines of `vertices` of `vertices_read` onto `out`, each after a line end and the `indent` bytes at `blank`
// (edit_vertex_write.c)
void edit_vertices_put(const Reddo2dEditCfg *args, const char *blank, unsigned int indent);
// The places of each vertex of `set` in its tables of numbers and of weights, into `numbers` and `weights`
// (edit_knot.c)
void edit_vertices_walked(const Reddo2dEditVertices *set, unsigned int *numbers, unsigned int *weights);

// The change of an attachment and of its deform keys: the vertices before it, the vertices after it, and the place
// before it of each. With no places, the keys go. `block` puts the block of the attachment at the byte `at` onto `out`,
// and it takes `context`
typedef struct
{
    const Reddo2dEditVertices *from;
    const Reddo2dEditVertices *to;
    const unsigned int *sources;
    void (*block)(const Reddo2dEditCfg *args, const void *context, unsigned int at);
    const void *context;
} EditKeysRun;
// The deform key `key` at the byte `at` onto `out`, with the offsets of the vertices after the change `run`. The answer
// is the count of its lines (edit_vertex_keys.c)
unsigned int edit_key_carried(const Reddo2dEditCfg *args, const EditKeysRun *run, unsigned int at,
                              const Reddo2dKey *key);
// The change `run` of the attachment `attachment` onto `out` as one run of the text, as vertices_carried gives it. The
// keys of a linked mesh go with those of its parent. 1, or 0 where `out` is full or the pool has no cell
// (edit_vertex_keys.c)
int edit_keys_run_put(const Reddo2dEditCfg *args, const EditKeysRun *run);

// The count of the numbers of the vertex at the number `number` of `set`. A vertex has x and y, or the count of its
// bones and x, y and the weight for each bone
unsigned int edit_vertex_size(const Reddo2dEditVertices *set, unsigned int number);
// The share at the square `far` of the way from the middle of a round of the radius `size`. The share is 1 in the
// middle and goes down to 0 over the part `feather` of the size at its edge. Outside the round it is 0
// (edit_vertex_tool.c)
float edit_feathered(float size, float feather, float far);
// The head of `from` and its lines of `bind` into `to`, with no vertices
void edit_vertices_emptied(Reddo2dEditVertices *to, const Reddo2dEditVertices *from);
// The vertices of the attachment `attachment` of `skeleton` into `set` as the text has them, with no world places. 1,
// or 0 for an attachment with no vertices and for one past the bounds of an edit (edit_vertex.c)
int edit_vertices_read(const Reddo2dSkeleton *skeleton, unsigned int attachment, Reddo2dEditVertices *set);
// The lines of `bind` of `attachment` into `set` (edit_vertex.c)
void edit_binds_taken(Reddo2dEditVertices *set, const Reddo2dSkeleton *skeleton, const Reddo2dAttachment *attachment);
// The vertex `vertex` of `from`, at the number `number` and the weight `weight`, put after the vertices of `to`. 1, or
// 0 where `to` is at its bounds
int edit_vertex_put(Reddo2dEditVertices *to, const Reddo2dEditVertices *from, unsigned int vertex, unsigned int number,
                    unsigned int weight);
// The vertex `vertex` of `set`, at the number `number` and the weight `weight`, moved to the world place `x`, `y`. The
// move goes back through the bones of `pose` into the place of the vertex on each bone
void edit_vertex_shifted(Reddo2dEditVertices *set, const Reddo2dPose *pose, unsigned int vertex, unsigned int number,
                         unsigned int weight, float x, float y);
// The vertices at the press of `vertex_drag_read` into `vertices_out`, each at its world place in `places`, x and y
void edit_vertices_placed(const Reddo2dEditCfg *args, const float *places);
// each vertex of `set` moved to its place in `places`, through the bones of `pose` (edit_vertex.c)
void edit_vertices_put_at(Reddo2dEditVertices *set, const Reddo2dPose *pose, const float *places);

// Lines of a text from `line` to `last`, from 1, that an edit needs. The bytes from `at` to before `end` of the text of
// the spans are those lines, each with its line end
typedef struct
{
    unsigned int line;
    unsigned int last;
    unsigned int at;
    unsigned int end;
} TreeSpan;

// the spans of an edit in the order of the text, with their count and their text
typedef struct
{
    TreeSpan *span;
    unsigned int count;
    char *text;
} TreeSpans;

// The spans that touch joined into one. The next call reads the lines of each span through `lines` of `args` into a
// temporary cell of the owner, which the caller gives back. 1, or 0 where a line does not read or the pool has no cell
// (edit_tree_spans.c)
void tree_spans_joined(TreeSpans *spans);
int tree_spans_read(const Reddo2dEditCfg *args, TreeSpans *spans);
// Each span that starts before a key of the skeleton cut before that key, where it goes past it. The spans are in the
// order of the text. An animation with a name in `blocks` keeps its span whole, and `blocks` is EMBED_NULL for none
// (edit_tree_spans.c)
void tree_spans_cut(const Reddo2dSkeleton *skeleton, TreeSpans *spans, const char *const *blocks);

#endif
