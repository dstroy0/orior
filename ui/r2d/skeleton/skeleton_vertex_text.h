// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_vertex_text.h: the block of an attachment in the text of a skeleton, written again with new vertices or a
// new statement. The calls hold no state (skeleton_vertex_text.c)
#ifndef R2D_SKELETON_VERTEX_TEXT_H
#define R2D_SKELETON_VERTEX_TEXT_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/reddo/reddo2d/edit.h"
#include "skeleton_run.h"

typedef struct R2dSkeletonVertexTextCfg R2dSkeletonVertexTextCfg;

// the bytes of the block of an attachment that a write puts at most
#define R2D_SKELETON_BLOCK_BYTES (256u * 1024u)
// what a press changes in the statement of a mesh: its transform goes, or `wireframe` or `timelines` turns
#define R2D_SKELETON_MESH_FREEZES 0u
#define R2D_SKELETON_MESH_WIRES 1u
#define R2D_SKELETON_MESH_INHERITS 2u

// A read of the text of the view: the text, the use of its skeleton, and the place of a press or a move. The keys and
// the grip of the press follow. The line of a row of the tree from 1 follows, then a key or a count of presses, and
// whether a drag begins. The line from 1 of the statement of the selected attachment that the read finds comes next. A
// vertex and an answer of the use come after it. With `finds` at 1, the read finds an image and selects nothing.
//
// Last is the run of an edit that also changes the deform keys. The owner of the run gives each cell of the read
typedef struct
{
    const char *text;
    unsigned int length;
    void (*use)(const Reddo2dSkeleton *skeleton, void *context);
    // a use that takes the parameter `call` first stands here in place of `use`, NULL for none
    void (*called)(const void *call, const Reddo2dSkeleton *skeleton, void *context);
    const void *call;
    float x;
    float y;
    unsigned int keep;
    float grip;
    unsigned int line;
    unsigned int at;
    int begins;
    unsigned int found;
    unsigned int vertex;
    unsigned int answer;
    int finds;
    R2dSkeletonRun run;
} R2dSkeletonVertexRead;

// The write of a block: whether it is whole, and whether it changes the text. Its first and its last line from 0
// follow, with the UTF-16 units of its last line. Its length and its bytes end the record
typedef struct
{
    int made;
    int differs;
    unsigned long long first;
    unsigned long long last;
    unsigned long long units;
    unsigned long long length;
    char put[R2D_SKELETON_BLOCK_BYTES];
} R2dSkeletonVertexWrite;

// The text of `args`, whose context is a R2dSkeletonVertexRead with its owner, read as a skeleton for the use of the
// read. It is for a walk of the texts of the document
void r2d_skeleton_vertex_text_read(const EachTextLengthCfg *args);
// The block of the attachment at the line `line` from 1, with the vertices `vertices_read`, into `write_out`. With a
// `head`, it writes the first line of the block again from the values of `values_read`. 1, or 0 where the write takes
// nothing
int r2d_skeleton_vertex_text_put(const R2dSkeletonVertexTextCfg *args);
// The statement of the mesh at the line of the read into `write_out`, with the change `change` of R2D_SKELETON_MESH_*.
// A linked mesh takes R2D_SKELETON_MESH_INHERITS alone. 1, or 0 where the write takes nothing
int r2d_skeleton_vertex_text_stated(const R2dSkeletonVertexTextCfg *args);
// The change `values_read` of the vertices of an attachment, with its deform keys, onto the run of `read_out`. With no
// `sources_read` in the change, the keys go
void r2d_skeleton_vertex_text_carried(const R2dSkeletonVertexTextCfg *args);

struct R2dSkeletonVertexTextCfg
{
    const R2dSkeletonVertexRead *read;
    R2dSkeletonVertexRead *read_out;
    const Reddo2dSkeleton *skeleton_read;
    const Reddo2dEditVertices *vertices_read;
    unsigned int line;
    int (*head)(const Reddo2dEditCfg *args);
    const Reddo2dEditCfg *values_read;
    unsigned int change;
    R2dSkeletonVertexWrite *write_out;
};

typedef struct
{
    int (*put)(const R2dSkeletonVertexTextCfg *args);
    int (*stated)(const R2dSkeletonVertexTextCfg *args);
    void (*carried)(const R2dSkeletonVertexTextCfg *args);
} R2dSkeletonVertexTextNs;
EMBED_TABLE_LAYOUT(R2dSkeletonVertexTextNs, put, stated, carried);
EMBED_TABLE_STORAGE R2dSkeletonVertexTextNs r2d_skeleton_vertex_text EMBED_UNUSED = {
    .put = r2d_skeleton_vertex_text_put,
    .stated = r2d_skeleton_vertex_text_stated,
    .carried = r2d_skeleton_vertex_text_carried,
};

#endif
