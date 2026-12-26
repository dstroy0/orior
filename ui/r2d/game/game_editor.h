// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_editor.h: the editor of a .game of reddo2d, over the text of a view. The runner of reddo2d (runner.h) makes
// the game from the text of the view. The other files of the game read from beside its path. The runner holds the
// world as it begins and does not step it. Thus the editor shows the room of the first placement still. The world steps
// only while the game plays (game_editor.h), as in the play mode of the Unity editor.
//
// Each change of the text begins the game again. The Game shows the view of the game at the largest whole scale that
// fits the room that the window gives. The Scene shows the room through a camera of its own (game_editor.h). A text
// that the read refuses gives its refusal in place of the frame. The refusal holds the path, the line and the reason,
// as a compiler gives a fault (game_editor.c)
#ifndef R2D_GAME_EDITOR_H
#define R2D_GAME_EDITOR_H
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/develop/editor/view.h"
#include "../../../includes/graphics/compositor/compositor.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "game_lens.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

typedef struct R2dGameEditorCfg R2dGameEditorCfg;

// the bytes of the value of a key and of the field of an edit, with the 0 at the end
#define R2D_GAME_EDITOR_VALUE_BYTES REDDO2D_CHAIN_BYTES

// The rows of the inspector: the keys of an instance, then those of its object, its light and its selected point. For
// the room, they are the keys of each statement of the head but `game`, and the row of the Current Pixel Ratio
#define R2D_GAME_EDITOR_ROWS ((REDDO2D_HEAD_GAME * REDDO2D_GAME_KEYS) + 1u)

// the answers of a key to the editor: it passes on, the editor takes it, or the text of the view changed
#define R2D_GAME_EDITOR_PASSED 0
#define R2D_GAME_EDITOR_TAKEN 1
#define R2D_GAME_EDITOR_WRITTEN 2

// The kinds of a row of the inspector. The first is a key of a statement. While the light batches are open, a row is a
// batch, or a lamp that lights the batch of the row above it. A lamp that a batch beside its batch lacks parts the two
#define R2D_GAME_EDITOR_ROW_KEY 0u
#define R2D_GAME_EDITOR_ROW_BATCH 1u
#define R2D_GAME_EDITOR_ROW_LAMP 2u
#define R2D_GAME_EDITOR_ROW_PARTS 3u
// a time or a count of the 2D profiler, while it is open
#define R2D_GAME_EDITOR_ROW_PROFILE 4u
// a value that the editor shows and that no line of the game gives. It takes no edit
#define R2D_GAME_EDITOR_ROW_VALUE 5u

// the frames that the 2D profiler keeps
#define R2D_GAME_EDITOR_SAMPLES 120u

// A row of the inspector: a key of a statement and its value. `line` is the line of the statement, from 1. `given` is
// 1 where the line gives the value. `keyed` is 1 for a key that the line writes before its value. `spaced` is 1 for a
// value that is a text, which can have blanks. `mixed` is 1 where the value differs between the selected instances: the
// value is then a dash.
//
// A value past R2D_GAME_EDITOR_VALUE_BYTES is a refusal. Then `refused` is 1 and `value` holds the reason in its place.
//
// `kind` is a R2D_GAME_EDITOR_ROW_* kind. The key of a batch, a lamp or a value is its name, and it has no line
typedef struct
{
    const char *key;
    char value[R2D_GAME_EDITOR_VALUE_BYTES];
    unsigned int length;
    unsigned int line;
    unsigned int given;
    unsigned int keyed;
    unsigned int spaced;
    unsigned int refused;
    unsigned int kind;
    unsigned int mixed;
} R2dGameEditorRow;

// the bytes of a refusal: its path, its line and its reason
#define R2D_GAME_EDITOR_REFUSAL_BYTES (PATH_MAX_LEN + 256u)

// the reach of a press round a handle, in the pixels of the window
#define R2D_GAME_EDITOR_GRIP 8

// no handle
#define R2D_GAME_EDITOR_NONE 0xFFFFFFFFu

// the state of the sounds where the game does not play, or has no sound
#define R2D_GAME_EDITOR_SILENT 0xFFFFFFFFu

// the bytes of the place that a drag writes into an `instance` line: two numbers and the gap between them
#define R2D_GAME_EDITOR_LINE_BYTES 64u

// The editor as the window shows it. First the key of the view, empty where no editor is open. Then whether a frame
// shows, its width and height in the pixels of the window, and its scale. A Scene with a zoom below 1 has the
// scale 1. One pixel of its frame then covers `shrink` pixels of the room on each side.
//
// Then come the view of the game, the area that its window shows and the room, on the frame. The view has the size that
// the game names, its Reference Resolution, at the place of the view of the world. The editor has no window for the
// game, and thus that area is the view of the world. Then the count of the handles and the selected handle,
// R2D_GAME_EDITOR_NONE for none. Then the text of the refusal and its bytes, 0 where none.
//
// Then come the rows of the inspector and the row of the edit, R2D_GAME_EDITOR_NONE for none. Then the text of the
// field of the edit and its bytes, and the reason that the field refused its last text, NULL for none.
//
// Then come the points of the shapes of the selection and the selected point, R2D_GAME_EDITOR_NONE for none. Then
// comes the count of the bodies of the physics of the room.
//
// Then come the light batches: whether they are open, and the row of the selected lamp, R2D_GAME_EDITOR_NONE for none.
// Then come the tiles that the lamp reaches, counted in tiles of COMPOSITOR_TILE pixels of the drawn view. Then come
// the rectangle of those tiles on the frame and the count of its edges.
//
// Last comes the 2D profiler: whether it is open, and its selected row, R2D_GAME_EDITOR_NONE for none. Then come the
// count of the frames that it keeps and the greatest value of its chart. After it comes whether the game plays
typedef struct
{
    char key[NAME_MAX_LEN];
    unsigned int framed;
    unsigned int width;
    unsigned int height;
    unsigned int scale;
    unsigned int shrink;
    CompositorRect view;
    CompositorRect visible;
    CompositorRect room;
    unsigned int handles;
    unsigned int selected;
    char refusal[R2D_GAME_EDITOR_REFUSAL_BYTES];
    unsigned int refusal_length;
    unsigned int rows;
    unsigned int editing;
    unsigned int renaming;
    char field[R2D_GAME_EDITOR_VALUE_BYTES];
    unsigned int field_length;
    const char *field_refusal;
    unsigned int points;
    unsigned int point;
    unsigned int bodies;
    unsigned int batching;
    unsigned int batch_row;
    CompositorRect batch_tiles;
    CompositorRect batch_frame;
    unsigned int batch_edges;
    unsigned int profiling;
    unsigned int profile_row;
    unsigned int samples;
    unsigned long long sample_most;
    unsigned int playing;
} R2dGameEditorShown;

// A point of a shape of the selection: a point of its freeform or mesh light, then a point of its shape caster. It
// holds its place on the frame in the pixels of the window and the line of its statement, from 1. Then the point at
// the other end of its edge, R2D_GAME_EDITOR_NONE for none. Last, whether it is a point of a mesh light, which takes
// no point from a press on its edge and gives none to Delete
typedef struct
{
    int x;
    int y;
    unsigned int line;
    unsigned int next;
    unsigned int mesh;
} R2dGameEditorPoint;

// The kinds of a body of the physics of the room. A box is the mask of an instance, which its collisions take. A bone
// is the link of a point of a ragdoll to its parent, and its joint is at the parent. A limit is the bone of a joint
// turned to one end of the range of its angle
#define R2D_GAME_EDITOR_BOX 0u
#define R2D_GAME_EDITOR_BONE 1u
#define R2D_GAME_EDITOR_LIMIT 2u
// a caster edge of the selected lamp of the light batches, from one end to the other
#define R2D_GAME_EDITOR_EDGE 3u

// A body of the physics of the room, on the frame in the pixels of the window. A box goes from `x0`, `y0` at its top
// left up to `x1`, `y1`, which it does not hold. A bone or a limit goes from `x0`, `y0` at its joint to `x1`, `y1`.
// `hidden` is 1 where the Scene does not show its instance
typedef struct
{
    int x0;
    int y0;
    int x1;
    int y1;
    unsigned int kind;
    unsigned int hidden;
} R2dGameEditorBody;

// A handle: an instance at the start of the game. It holds its place on the frame in the pixels of the window, and
// the line of its statement, from 1. Then the place of its light on the frame, and whether its object has a light.
// Last, whether the Scene does not show it
typedef struct
{
    int x;
    int y;
    unsigned int line;
    int light_x;
    int light_y;
    unsigned int lit;
    unsigned int hidden;
} R2dGameEditorHandle;

// The editor opened over the view `key`, after the editor that was open closes. The game begins at the next step. 1,
// or 0 where `key` is too long
int r2d_game_editor_opened(const R2dGameEditorCfg *args);
// the editor of the view `key` closed, and the cells of its game given back. A key of no open editor does nothing
void r2d_game_editor_closed(const R2dGameEditorCfg *args);
// The step of the editor of the view `key`, at the whole path `path` of its file. Where the text of the view changed,
// the game begins again on that text. It begins again also where the view of another text file of the game opens,
// changes or closes (game_editor.h). While the game plays, the world takes the steps that its clock owes. A
// world that ends begins again at the next step. 1 where the frame or the refusal changed
int r2d_game_editor_step(const R2dGameEditorCfg *args);
// The frame laid for a room `width` by `height` in the pixels of the window, at the largest whole scale that fits it.
// The frame draws where the scale moved or the game began. Then the editor goes into `shown_out`.
//
// Where `camera` is 1, the frame is the Scene: it covers the whole room with the color `ground` where the game draws
// nothing. The camera of the Scene then gives the place and the zoom, and it first leaves `margin` pixels free round
// the view of the game
void r2d_game_editor_view(const R2dGameEditorCfg *args);
// The `width` pixels of the row `y` of the frame from the pixel `x` copied into `out`. 1, or 0 where no frame shows or
// the row passes the frame
int r2d_game_editor_row(const WindowImageRowCfg *args);
// the handle `index` into `handle_out`. 1, or 0 where the frame has no such handle
int r2d_game_editor_handle(const R2dGameEditorCfg *args);
// the point `index` of the shapes of the selection into `point_out`. 1, or 0 where the selection has no such point
int r2d_game_editor_point(const R2dGameEditorCfg *args);
// the body `index` of the physics of the room into `body_out`. 1, or 0 where the room has no such body
int r2d_game_editor_body(const R2dGameEditorCfg *args);
// A press at `x`, `y` on the frame, in the pixels of the window. 1 where the selection or the text changed. While the
// light batches or the 2D profiler are open, no handle shows, and the press does nothing. Else the
// press goes to the first of these that it finds:
// - a point of the shapes of the selection inside R2D_GAME_EDITOR_GRIP, which it selects and holds until the release.
// - a part of the gizmo of the tool of the Scene, whose axes are `size` pixels long. It holds that part
//   (game_editor.h).
// - an edge of those shapes inside half the grip, where it adds a point to the view `key`.
// - the nearest handle inside the grip, which joins the selection by `how`, a R2D_GAME_PICK_* way (game_editor.h). A
//   tool that moves an instance holds it too, for a `how` of R2D_GAME_PICK_ALONE.
// - no handle, where it begins the rectangle of game_editor.h. A `how` of R2D_GAME_PICK_ALONE first selects the room.
//
// A press on one of the selected instances keeps the selection, and its release with no drag joins it by `how`
int r2d_game_editor_pressed(const R2dGameEditorCfg *args);
// The row `index` of those on show in the Hierarchy (game_editor.h) joined to the selection by `how`, a R2D_GAME_PICK_*
// way (game_editor.h). The inspector reads its rows for the active one. An open edit of a row ends. This selects while
// the game plays too. 1, or 0 where the Hierarchy has no such row
int r2d_game_editor_chosen(const R2dGameEditorCfg *args);
// The section `index` of the inspector (game_editor.h) closed or opened, with each section where `every` is not 0. An
// open edit of a row that no longer shows ends with nothing written
void r2d_game_editor_folded(const R2dGameEditorCfg *args);
// The command `name` of the menus GameObject and Component (game_editor.h). A new instance goes to the middle of the
// view, and the next step selects it. Another command answers R2D_GAME_EDITOR_PASSED. A command that
// changed the text answers R2D_GAME_EDITOR_WRITTEN, and one with no change answers R2D_GAME_EDITOR_TAKEN
int r2d_game_editor_created(const R2dGameEditorCfg *args);
// 1 where the command `name` of those menus has no use now, as where no game runs. 0 for each other command
int r2d_game_editor_barred(const R2dGameEditorCfg *args);
// A move of the pointer to `x`, `y` on the frame while a press holds a part of the gizmo or a point. A place moves by
// the whole pixels of the game that the pointer moved. A corner of the box of Rect keeps the shape of the sprite where
// `even` is 1. The drag goes by the increments of Grid and Snap where `stepped` is 1.
//
// The view `key` takes the new
// values as a replace of the statement. The first replace of a drag begins a step of the undo, and each later one joins
// it. 1 where the text changed
int r2d_game_editor_moved(const R2dGameEditorCfg *args);
// The press let go. An instance that waits for the release joins the selection (game_editor.h)
void r2d_game_editor_released(const R2dGameEditorCfg *args);
// The row `index` of the inspector into `row_out`, or that of the light batches or of the 2D profiler while one of them
// is open. 1, or 0 where it has no such row
int r2d_game_editor_inspected(const R2dGameEditorCfg *args);
// An edit of the row `index` begun, its field the value of the row. A refused row takes no edit, and a row with a value
// of the editor takes none. 1 where the edit began. While the light batches or the 2D profiler are open, no edit
// begins. The row of a lamp or of the profiler selects it, and the answer is 1 where the selection changed
int r2d_game_editor_row_pressed(const R2dGameEditorCfg *args);
// The `length` bytes of `text` added to the field of the edit. A text past the field is a refusal. So is a text with a
// blank, where the value is no text. Then the field stays as it was and holds the reason. 1 where the field changed
int r2d_game_editor_typed(const R2dGameEditorCfg *args);
// The key `name` while an edit is open. Backspace takes the last character of the field, and Escape ends the edit.
// Enter writes the field into the view `key` as one step of the undo, and ends the edit:
// - a value that the line gives takes the field in its place, and an empty field takes out a key with its value.
// - a value that the line does not give goes at the end of the line, after its key.
// While no edit is open, Delete takes the line of the selected point out of the view `key`, where its handle shows. A
// shape keeps 3 points at least, and a mesh light keeps each point. The answer is one of R2D_GAME_EDITOR_PASSED,
// R2D_GAME_EDITOR_TAKEN and R2D_GAME_EDITOR_WRITTEN
int r2d_game_editor_keyed(const R2dGameEditorCfg *args);
// The light batches of the frame opened, or closed where they are open. An open edit of a row ends. While they are
// open, the rows of the inspector are the batches and their lamps. A press on the row of a lamp selects it. The 2D
// profiler closes (game_editor.h)
void r2d_game_editor_batched(const R2dGameEditorCfg *args);
// 1 where the light batches are open, else 0
int r2d_game_editor_batching(const R2dGameEditorCfg *args);
// The edge `index` of the selected lamp of the light batches into `body_out`, after r2d_game_editor_view. 1, or 0 where
// the lamp has no such edge
int r2d_game_editor_edge(const R2dGameEditorCfg *args);
// The 2D profiler opened, or closed where it is open. An open edit of a row ends, and the light batches close. An open
// starts a play where the game does not play, and the close ends that play. While it is open, the rows of the inspector
// are the times and the counts of the frames. A press on a row puts it into the chart (game_editor.h)
void r2d_game_editor_profiled(const R2dGameEditorCfg *args);
// 1 where the 2D profiler is open, else 0
int r2d_game_editor_profiling(const R2dGameEditorCfg *args);
// 1 where a game that runs plays with no pause, and thus each refresh of the window can owe a step. Else 0
int r2d_game_editor_moving(const R2dGameEditorCfg *args);
// The play of the game started, or ended where it plays. The world begins again with each (game_editor.c)
void r2d_game_editor_played(const R2dGameEditorCfg *args);
// The pause put on, or taken off where it is on. A pause before a play makes the play begin with the pause
void r2d_game_editor_paused(const R2dGameEditorCfg *args);
// one step of the world of a game that plays, with the pause put on
void r2d_game_editor_stepped(const R2dGameEditorCfg *args);
// The input `input` given to the world of the game that runs, as a key or a pad. A blur lets each key go
void r2d_game_editor_given(const R2dGameEditorCfg *args);
// 1 where the game plays, with a pause or not, else 0
int r2d_game_editor_playing(const R2dGameEditorCfg *args);
// 1 where the pause is on, else 0
int r2d_game_editor_pausing(const R2dGameEditorCfg *args);
// Mute Audio put on where `on` is 1, and else taken off. It stays through each play and through each game
void r2d_game_editor_muted(const R2dGameEditorCfg *args);
// 1 where Mute Audio is on, else 0
int r2d_game_editor_muting(const R2dGameEditorCfg *args);
// The state of the sounds of the play, as audio.h names the states. R2D_GAME_EDITOR_SILENT where no sound can play
unsigned int r2d_game_editor_sound(const R2dGameEditorCfg *args);
// The value of the frame `index` in the chart of the 2D profiler into `sample_out`, where 0 is the oldest frame. A time
// is in nanoseconds. 1, or 0 where the profiler keeps no such frame
int r2d_game_editor_sample(const R2dGameEditorCfg *args);

// The Stats of the Game on where `on` is 1, or off. While they are on, each frame of the play gives its times and its
// counts, as for the 2D profiler (game_editor.c)
void r2d_game_editor_counting(const R2dGameEditorCfg *args);
// the row `index` of the Stats into `row_out`. 1, or 0 past the rows and while the Stats are off
int r2d_game_editor_counted(const R2dGameEditorCfg *args);

// The room moved on the Scene by `x`, `y` pixels of the window. A camera that follows an instance lets it go
void r2d_game_editor_panned(const R2dGameEditorCfg *args);
// The zoom of the Scene moved by `steps` steps, toward the room where `steps` is above 0. The place of the room at
// `x`, `y` of the frame stays there
void r2d_game_editor_zoomed(const R2dGameEditorCfg *args);
// The command `name` run on the selection, where it is one of the camera (game_editor.h), of Grid and Snap or of the
// default parent (game_editor.h). It writes no text. 1, or 0 for each other command
int r2d_game_editor_commanded(const R2dGameEditorCfg *args);

struct R2dGameEditorCfg
{
    const char *key;
    const char *path;
    unsigned int width;
    unsigned int height;
    R2dGameEditorShown *shown_out;
    unsigned int index;
    unsigned int how;
    int every;
    R2dGameEditorHandle *handle_out;
    int x;
    int y;
    R2dGameEditorRow *row_out;
    const char *text;
    unsigned long long length;
    const char *name;
    R2dGameEditorPoint *point_out;
    R2dGameEditorBody *body_out;
    unsigned long long *sample_out;
    const Input *input;
    int on;
    unsigned int scale;
    int camera;
    unsigned int ground;
    unsigned int margin;
    int steps;
    int size;
    int even;
    int stepped;
};

typedef struct
{
    int (*opened)(const R2dGameEditorCfg *args);
    void (*closed)(const R2dGameEditorCfg *args);
    int (*step)(const R2dGameEditorCfg *args);
    void (*view)(const R2dGameEditorCfg *args);
    int (*row)(const WindowImageRowCfg *args);
    int (*handle)(const R2dGameEditorCfg *args);
    int (*pressed)(const R2dGameEditorCfg *args);
    int (*moved)(const R2dGameEditorCfg *args);
    void (*released)(const R2dGameEditorCfg *args);
    int (*inspected)(const R2dGameEditorCfg *args);
    int (*row_pressed)(const R2dGameEditorCfg *args);
    int (*typed)(const R2dGameEditorCfg *args);
    int (*keyed)(const R2dGameEditorCfg *args);
    int (*point)(const R2dGameEditorCfg *args);
    int (*body)(const R2dGameEditorCfg *args);
    void (*batched)(const R2dGameEditorCfg *args);
    int (*batching)(const R2dGameEditorCfg *args);
    int (*edge)(const R2dGameEditorCfg *args);
    void (*profiled)(const R2dGameEditorCfg *args);
    int (*profiling)(const R2dGameEditorCfg *args);
    int (*moving)(const R2dGameEditorCfg *args);
    int (*sample)(const R2dGameEditorCfg *args);
} R2dGameEditorNs;
EMBED_TABLE_LAYOUT(R2dGameEditorNs, opened, closed, step, view, row, handle, pressed, moved, released, inspected,
                   row_pressed, typed, keyed, point, body, batched, batching, edge, profiled, profiling, moving,
                   sample);
EMBED_TABLE_STORAGE R2dGameEditorNs r2d_game_editor EMBED_UNUSED = {
    .opened = r2d_game_editor_opened,
    .closed = r2d_game_editor_closed,
    .step = r2d_game_editor_step,
    .view = r2d_game_editor_view,
    .row = r2d_game_editor_row,
    .handle = r2d_game_editor_handle,
    .pressed = r2d_game_editor_pressed,
    .moved = r2d_game_editor_moved,
    .released = r2d_game_editor_released,
    .inspected = r2d_game_editor_inspected,
    .row_pressed = r2d_game_editor_row_pressed,
    .typed = r2d_game_editor_typed,
    .keyed = r2d_game_editor_keyed,
    .point = r2d_game_editor_point,
    .body = r2d_game_editor_body,
    .batched = r2d_game_editor_batched,
    .batching = r2d_game_editor_batching,
    .edge = r2d_game_editor_edge,
    .profiled = r2d_game_editor_profiled,
    .profiling = r2d_game_editor_profiling,
    .moving = r2d_game_editor_moving,
    .sample = r2d_game_editor_sample,
};

// the selection of the editor by a row of its Hierarchy, and the sections of the inspector
typedef struct
{
    int (*chosen)(const R2dGameEditorCfg *args);
    void (*folded)(const R2dGameEditorCfg *args);
    int (*created)(const R2dGameEditorCfg *args);
    int (*barred)(const R2dGameEditorCfg *args);
} R2dGameSelectionNs;
EMBED_TABLE_LAYOUT(R2dGameSelectionNs, chosen, folded, created, barred);
EMBED_TABLE_STORAGE R2dGameSelectionNs r2d_game_selection EMBED_UNUSED = {
    .chosen = r2d_game_editor_chosen,
    .folded = r2d_game_editor_folded,
    .created = r2d_game_editor_created,
    .barred = r2d_game_editor_barred,
};

// The eye of the row at the place `index` of those on show turned off or on, with each row under it where `every` is 1.
// A place of R2D_GAME_EDITOR_NONE is the selection (game_editor.h)
void r2d_game_editor_eyed(const R2dGameEditorCfg *args);
// an isolation of the selection in the Scene, or the end of one
void r2d_game_editor_isolated(const R2dGameEditorCfg *args);
// the switch of all eyes of the Scene, off or on
void r2d_game_editor_eyes_opened(const R2dGameEditorCfg *args);

// A drag of the row `from` of the Hierarchy to the row `to`. A `to` past the last row is the top of the tree. `side` is
// a place of R2D_GAME_NEST_* on that row. The drag gives the instance of the row a parent and a place among the
// siblings.
//
// A drag of a selected row takes each top of the selection. Each instance stays where it is in the room
// (game_editor.c). While the game plays, no drag has a use.
//
// `takes` gives 1 where the drag has a use. `dropped` writes it into the view of the editor, and it gives 1 where the
// text changed
typedef struct
{
    unsigned int from;
    unsigned int to;
    unsigned int side;
} R2dGameNestCfg;

// where a drag ends on a row: on the row itself, on its top or on its foot
#define R2D_GAME_NEST_ONTO 0u
#define R2D_GAME_NEST_BEFORE 1u
#define R2D_GAME_NEST_PAST 2u

int r2d_game_nest_takes(const R2dGameNestCfg *args);
int r2d_game_nest_dropped(const R2dGameNestCfg *args);

typedef struct
{
    int (*takes)(const R2dGameNestCfg *args);
    int (*dropped)(const R2dGameNestCfg *args);
} R2dGameNestNs;
EMBED_TABLE_LAYOUT(R2dGameNestNs, takes, dropped);
EMBED_TABLE_STORAGE R2dGameNestNs r2d_game_nest EMBED_UNUSED = {
    .takes = r2d_game_nest_takes,
    .dropped = r2d_game_nest_dropped,
};

// what the Scene shows of the rows of the Hierarchy
typedef struct
{
    void (*eyed)(const R2dGameEditorCfg *args);
    void (*isolated)(const R2dGameEditorCfg *args);
    void (*opened)(const R2dGameEditorCfg *args);
} R2dSceneVisibilityNs;
EMBED_TABLE_LAYOUT(R2dSceneVisibilityNs, eyed, isolated, opened);
EMBED_TABLE_STORAGE R2dSceneVisibilityNs r2d_scene_visibility EMBED_UNUSED = {
    .eyed = r2d_game_editor_eyed,
    .isolated = r2d_game_editor_isolated,
    .opened = r2d_game_editor_eyes_opened,
};

// the camera of the Scene (game_editor.c)
typedef struct
{
    void (*panned)(const R2dGameEditorCfg *args);
    void (*zoomed)(const R2dGameEditorCfg *args);
    int (*commanded)(const R2dGameEditorCfg *args);
} R2dGameCameraNs;
EMBED_TABLE_LAYOUT(R2dGameCameraNs, panned, zoomed, commanded);
EMBED_TABLE_STORAGE R2dGameCameraNs r2d_game_camera EMBED_UNUSED = {
    .panned = r2d_game_editor_panned,
    .zoomed = r2d_game_editor_zoomed,
    .commanded = r2d_game_editor_commanded,
};

// the play of the editor (game_editor.c)
typedef struct
{
    void (*played)(const R2dGameEditorCfg *args);
    void (*paused)(const R2dGameEditorCfg *args);
    void (*stepped)(const R2dGameEditorCfg *args);
    int (*playing)(const R2dGameEditorCfg *args);
    int (*pausing)(const R2dGameEditorCfg *args);
    void (*given)(const R2dGameEditorCfg *args);
    void (*muted)(const R2dGameEditorCfg *args);
    int (*muting)(const R2dGameEditorCfg *args);
    unsigned int (*sound)(const R2dGameEditorCfg *args);
    void (*counting)(const R2dGameEditorCfg *args);
    int (*counted)(const R2dGameEditorCfg *args);
} R2dGamePlayNs;
EMBED_TABLE_LAYOUT(R2dGamePlayNs, played, paused, stepped, playing, pausing, given, muted, muting, sound, counting,
                   counted);
EMBED_TABLE_STORAGE R2dGamePlayNs r2d_game_play EMBED_UNUSED = {
    .played = r2d_game_editor_played,
    .paused = r2d_game_editor_paused,
    .stepped = r2d_game_editor_stepped,
    .playing = r2d_game_editor_playing,
    .pausing = r2d_game_editor_pausing,
    .given = r2d_game_editor_given,
    .muted = r2d_game_editor_muted,
    .muting = r2d_game_editor_muting,
    .sound = r2d_game_editor_sound,
    .counting = r2d_game_editor_counting,
    .counted = r2d_game_editor_counted,
};

#endif
