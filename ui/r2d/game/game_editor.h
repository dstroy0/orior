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
#include "../../../includes/arith/arith.h"
#include "../../../includes/command_line/command_line_base.h"
#include "../../../includes/compositor/compositor.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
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

// the farthest place on the frame that a handle or a point takes, in the pixels of the window
#define R2D_GAME_EDITOR_FAR 1000000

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

// The commands of the menu GameObject that place the selected instance, inside the game editor alone
// (game_editor.h). They are those of the Unity editor:
// - `move-to-view` puts the instance at the middle of the Scene.
// - `align-with-view` does this too, and gives the instance the turn of the Scene, which is 0.
// - `align-view-to-selected` puts the middle of the Scene at the instance. The zoom stays, and the text stays.
// - `center-on-children` puts the instance at the mean place of its children. Each child keeps its place in the room.
// - `toggle-active-state` turns the state `active_self` of the instance round.
//
// While the game plays, they change the world and not the text. A play has no `center-on-children` (game_editor.c)

typedef struct GameAlignCfg GameAlignCfg;

struct GameAlignCfg
{
    const Reddo2dRunner *runner;
    const char *key;
    const char *name;
    unsigned int index;
};

// Cut, Copy, Paste, Duplicate and Delete of an instance, inside the game editor alone (game_editor.h). An
// instance goes with each instance below it, as a GameObject does in the Unity editor.
//
// Copy keeps the lines of those instances. A paste and a duplicate put them after the last instance of the file, and
// thus they are the last children of their parent. Each command that writes text is one step of the undo
// (game_editor.c)

typedef struct GameCopyCfg GameCopyCfg;

struct GameCopyCfg
{
    const Reddo2dGame *game;
    const char *key;
    const char *name;
    unsigned int index;
    unsigned int *kind_out;
    unsigned int *index_out;
};

// The block of a copy, inside the game editor alone (game_editor.h). A block has the lines of an
// instance and of each instance below it. It does not change where the text changes (game_editor.c)

typedef struct GameCopyBlockCfg GameCopyBlockCfg;

// the bytes of the lines of a block, each with its line end
#define GAME_COPY_BYTES (1u << 20u)

// A line of a block: the place of its first byte, and the line of its parent in the block, REDDO2D_NONE for a top.
// `name` is empty for an instance with no name. `frame` is the Transform of a top in the room, and `local` has the
// values of its line
typedef struct
{
    unsigned int at;
    unsigned int up;
    char name[REDDO2D_CHAIN_BYTES];
    Reddo2dTransform frame;
    Reddo2dTransform local;
} GameCopyLine;

// A block: its lines and their count, their text and its bytes. The first line is that of a top, and a parent stands
// before its children
typedef struct
{
    GameCopyLine lines[REDDO2D_INSTANCES];
    unsigned int count;
    char text[GAME_COPY_BYTES];
    unsigned int length;
} GameCopyBlock;

struct GameCopyBlockCfg
{
    const Reddo2dGame *game;
    const char *key;
    unsigned int index;
    GameCopyBlock *block_out;
    const GameCopyBlock *block;
    char (*names_out)[REDDO2D_CHAIN_BYTES];
    const char *taken;
};

// The commands of the menus GameObject and Component, inside the game editor alone (game_editor.h). The
// names and the defaults are those of the Unity editor. Each command writes its statements into the text of the view,
// and one undo takes them back (game_editor.c)

typedef struct GameCreateCfg GameCreateCfg;

struct GameCreateCfg
{
    const Reddo2dGame *game;
    const char *key;
    const char *name;
    unsigned int selected;
    unsigned int adopter;
    long long place_x;
    long long place_y;
    unsigned int *kind_out;
    unsigned int *index_out;
};

// Create Empty Parent of the menu GameObject (game_editor.h). A new object with nothing on it
// gets an instance, and the tops of the selection (r2d_game_picks_tops) go below it. The new instance stands at the
// mean of their places, below the parent that they had. Each of them stays where it is in the room

typedef struct GameCreateParentCfg GameCreateParentCfg;

struct GameCreateParentCfg
{
    const Reddo2dGame *game;
    const char *key;
    const char *object;
    unsigned int index;
    unsigned int *index_out;
};

// The frame of the room in the game editor, inside the editor alone (game_editor.h). The frame is a
// raster apart from the view of the runner. The runner composes only the dirty tiles of its view, and the texts of the
// game are no part of that view. Thus the frame takes the box of those tiles, and the texts go over that box alone
// (game_editor.c)

typedef struct GameFrameCfg GameFrameCfg;

struct GameFrameCfg
{
    Reddo2dRunner *runner;
    unsigned int shrink;
    const Reddo2dSceneHidden *hidden;
};

// The rows of the inspector for a selection of more than one instance, inside the inspector
// alone (game_editor.h). The rows are those of the active instance, as in the Unity editor. A row is `mixed` where
// its value differs between the selected ones. An edit of a row goes to each of them (game_editor.c).
//
// The kinds here are the first three of game_editor.h: the instance, its object and its light

typedef struct GameInspectorGroupCfg GameInspectorGroupCfg;

struct GameInspectorGroupCfg
{
    const Reddo2dGame *game;
    unsigned int index;
    const char *text;
    unsigned long long length;
    unsigned int kind;
    unsigned int word;
    const char *key;
    const char *field;
    unsigned int field_length;
    int states;
    int active;
};

// A row of the inspector with its places in the text, and the write of an edit into its line.
// The inspector alone uses it (game_editor.h, game_editor.c)

typedef struct GameInspectorWriteCfg GameInspectorWriteCfg;

// a key and its value, a gap before each, the quotes of the value and the 0 at the end
#define GAME_INSPECTOR_ENTRY_BYTES (R2D_GAME_EDITOR_VALUE_BYTES + 64u)

// A row of the inspector and the places in the text that its write needs. First the row as the window shows it. Then
// the place of its line, the place of its value and the place past it, each with its quotes. Then the place of its key
// and the place after the last word of its line.
//
// Then 1 for a head statement that no line gives: its write adds its line after the line of the statement `game`. Last
// come the kind of its section (game_editor.h) and its place among the keys of its line
typedef struct
{
    R2dGameEditorRow shown;
    unsigned int line_at;
    unsigned int at;
    unsigned int past;
    unsigned int from;
    unsigned int end;
    unsigned int added;
    unsigned int kind;
    unsigned int word;
} GameInspectorRow;

struct GameInspectorWriteCfg
{
    const char *text;
    unsigned long long length;
    unsigned int at;
    const Reddo2dGameKey *keys;
    unsigned int count;
    unsigned int word;
    unsigned int end;
    GameInspectorRow *row_out;
    const GameInspectorRow *row;
    const char *line;
    const char *field;
    unsigned int field_length;
    VerbaLinea *put;
    unsigned long long *from_out;
    unsigned long long *to_out;
    const char *key;
};

// The rows of the layers of the map of the room in the inspector of the game editor, which
// game_editor.c alone reaches (game_editor.c). Each layer shows its offset, its parallax, its opacity, whether
// it is visible, and its tint, as the file of the map gives them. A write goes into the view of the map as one step of
// the undo

typedef struct GameLayerRowsCfg GameLayerRowsCfg;

struct GameLayerRowsCfg
{
    const Reddo2dPlay *play_read;
    unsigned int room;
    unsigned int layer;
    unsigned int first;
    unsigned int index;
    R2dGameEditorRow *row_out;
    const char *field;
    unsigned int field_length;
};

// The way from a place of the room to a pixel of the frame, inside the game editor alone (game_editor.h).
// Each handle, point and body of the editor goes through one lens. The Game has the lens of the view of the world, and
// the Scene has the lens of its camera (game_editor.h)

// A lens. First the place of the room at the top left of the frame, in 16.16. Then the pixels that a pixel of the room
// covers in the raster of the runner. Then the pixels of that raster that one pixel of the frame covers on each side,
// 1 or more.
//
// Last, where a rule changes the size of the view, come the pixels of the view of the game across and down.
// The size of the view of the world in 16.16 is with them, and the frame shows the second at the size of the first. All
// four are 0 for no such rule, and so they are in the lens of the Scene. A press writes a place in the Scene alone, and
// thus a way from the frame into the room takes no such size
typedef struct
{
    long long x;
    long long y;
    unsigned int scale;
    unsigned int shrink;
    unsigned int view[2];
    embed_i32 size[2];
} GameLens;

// `value` over `size`, rounded down, with `size` above 0
EMBED_INLINE long long game_lens_floored(long long value, long long size)
{
    const long long whole = value / size;
    return ((value < 0LL) && ((whole * size) != value)) ? (whole - 1LL) : whole;
}

// The way `way` in 16.16 of the room across, or down where `axis` is 1, as pixels of the frame, rounded down. It stays
// inside R2D_GAME_EDITOR_FAR
EMBED_INLINE int game_lens_pixels(const GameLens *lens, long long way, unsigned int axis)
{
    const int sized = lens->size[axis] != 0;
    // The place of a point is far below 2^50, and a scale is a small whole number. In a game that runs, a place is
    // below 2^34 and a view below 2^13
    const long long times = (long long)lens->scale * (sized ? (long long)lens->view[axis] : 1LL);
    const long long over = (long long)lens->shrink * (sized ? (long long)lens->size[axis] : REDDO2D_FIXED(1));
    const long long pixel = game_lens_floored(way * times, over);
    const long long raised = (pixel < -R2D_GAME_EDITOR_FAR) ? -R2D_GAME_EDITOR_FAR : pixel;
    // the clamp keeps the pixel far inside an int
    return (int)((raised > R2D_GAME_EDITOR_FAR) ? R2D_GAME_EDITOR_FAR : raised);
}

// the place `place` across, in 16.16 of the room, on the frame
EMBED_INLINE int game_lens_across(const GameLens *lens, long long place)
{
    return game_lens_pixels(lens, place - lens->x, 0u);
}

// the place `place` down, in 16.16 of the room, on the frame
EMBED_INLINE int game_lens_down(const GameLens *lens, long long place)
{
    return game_lens_pixels(lens, place - lens->y, 1u);
}

// `pixels` pixels of the frame as a way in 16.16 of the room
EMBED_INLINE long long game_lens_way(const GameLens *lens, long long pixels)
{
    const long long scale = (lens->scale != 0u) ? (long long)lens->scale : 1LL;
    return game_lens_floored(pixels * (long long)lens->shrink * REDDO2D_FIXED(1), scale);
}

// `pixels` pixels of the frame in whole pixels of the game, rounded down
EMBED_INLINE long long game_lens_whole(const GameLens *lens, long long pixels)
{
    const long long scale = (lens->scale != 0u) ? (long long)lens->scale : 1LL;
    return game_lens_floored(pixels * (long long)lens->shrink, scale);
}

// The light batches of the frame in the game editor, inside the editor alone (game_editor.h). A batch is
// a run of layers of the room with the same lamps and the same casters, as Unity shows its batches. Each batch gives a
// row, then a row for each lamp that lights it. The row of a lamp holds the kind of its light, and the counts of its
// tiles and of its edges (game_editor.c)

typedef struct GameBatchCfg GameBatchCfg;

struct GameBatchCfg
{
    Reddo2dRunner *runner;
    unsigned int index;
    R2dGameEditorRow *row_out;
    R2dGameEditorShown *shown_out;
    const GameLens *lens;
};

// The bodies of the physics of the room in the game editor, inside the editor alone (game_editor.h). Each
// instance with a mask gives its box. Each ragdoll at the pose of its instance gives the bone of each point with a
// parent. A joint with a limit then gives its bone at the low end and at the high end of its range. The read keeps them
// in the space of the room, and the frame takes them through its lens (game_editor.c)

typedef struct GameBodyCfg GameBodyCfg;

struct GameBodyCfg
{
    Reddo2dWorld *world;
    int live;
    embed_i32 share;
    GameLens lens;
    unsigned int index;
    R2dGameEditorBody *body_out;
    R2dGameEditorShown *shown_out;
};

// The camera of the Scene, inside the game editor alone (game_editor.h). It shows the room at a place
// and a zoom of its own, as the Scene view of the Unity editor does. The world keeps its own view, and the camera
// changes no step of the game.
//
// The camera begins with the view of the game in the middle of the Scene, at the largest whole scale that fits. A zoom
// above 1 is a whole scale. A zoom below 1 is a whole share. The frame then draws at the scale 1, and each square
// of its pixels gives one pixel of the Scene (game_editor.c)

typedef struct GameCameraCfg GameCameraCfg;

// the commands of the menu Edit that move the camera
#define GAME_CAMERA_FRAME "frame-selected"
#define GAME_CAMERA_LOCK "lock-view-to-selected"
// the place of the room at the middle of the Scene into `x_out` and `y_out`, in whole pixels. 1, or 0 with no place yet
int game_camera_middle(const GameCameraCfg *args);
// The place of the room at the middle of the Scene into `x_out` and `y_out`, in 16.16, and the zoom into `zoom_out`. 1,
// or 0 with no place yet
int game_camera_place(const GameCameraCfg *args);

struct GameCameraCfg
{
    const Reddo2dRunner *runner;
    unsigned int width;
    unsigned int height;
    unsigned int margin;
    const char *name;
    unsigned int kind;
    unsigned int index;
    Reddo2dRunnerSeen *seen_out;
    GameLens *lens_out;
    long long *x_out;
    long long *y_out;
    int *zoom_out;
    const double *place;
};

// The handles of the instances on the frame, inside the game editor alone (game_editor.c). A handle
// stands at the place of its instance, that of the world while the game plays (game_editor.h). The light of its object
// has a place beside it (game_editor.c)

typedef struct GameHandleCfg GameHandleCfg;

struct GameHandleCfg
{
    const Reddo2dRunner *runner;
    GameLens lens;
    unsigned int index;
    int x;
    int y;
    R2dGameEditorHandle *handle_out;
};

// The instances of a game that plays, inside the game editor alone (game_editor.h). While the game plays,
// a placement of the game has the values of its instance in the world. The handles, the tools, the bodies and the
// Inspector read them here. A write then changes the world alone, and the end of the play takes it back, as in the
// Unity editor (game_editor.c)

typedef struct GameLiveCfg GameLiveCfg;
// The value `value` put into the variable `variable` (reddo2d.h) of the instance of the placement `index`. 1, or 0
// where the game does not play, the instance is no more or the value does not fit
int game_live_written(const GameLiveCfg *args);

struct GameLiveCfg
{
    Reddo2dRunner *runner;
    unsigned int index;
    Reddo2dPlacement *placement_out;
    Reddo2dTransform *frame_out;
    GameLens *lens_out;
    unsigned int variable;
    double value;
};

// The rows of an instance in the Inspector while the game plays, inside the game editor alone
// (game_editor.c). Each row has the value of the instance in the world. An edit goes to the world, and the text of
// the game does not change (game_editor.c)

typedef struct GameLiveRowsCfg GameLiveRowsCfg;

struct GameLiveRowsCfg
{
    unsigned int index;
    unsigned int row;
    R2dGameEditorRow *row_out;
    const char *field;
    unsigned int field_length;
};

// The parent of an instance by hand, inside the game editor alone (game_editor.h). The order of the
// siblings is that of their lines, and a parent stands before its children. Thus a new parent moves the line of the
// instance, with the lines of each instance below it. A new place among the siblings moves them too (game_editor.c)

typedef struct GameNestCfg GameNestCfg;

// where each top goes: to the place of `parent` and `before`, before its own siblings, or after them
#define GAME_NEST_OWN_NONE 0u
#define GAME_NEST_OWN_FIRST 1u
#define GAME_NEST_OWN_LAST 2u

struct GameNestCfg
{
    const Reddo2dGame *game;
    const char *key;
    const char *name;
    unsigned int index;
    unsigned int parent;
    unsigned int before;
    unsigned int own;
    unsigned int nested;
    unsigned int heads;
    unsigned int *index_out;
};

// The lines that a write of a place moves, and where each of them goes (game_editor.c). A top moves
// with each instance below it, and their lines keep their order. Each other line keeps its order too

// The order of a write, by the place of each instance in the text:
// - `top` is 1 for an instance that the write takes, and `below` for each of those and each instance below one.
// - `moves` is 1 for an instance whose line goes to another place.
// - `before` and `after` are the first line that goes before the line of the instance, and after it.
// - `next` is the line that goes after a line that moves, at the same place.
// - `places` is the place of the instance among the instances of the new text.
//
// REDDO2D_NONE is no line
typedef struct
{
    unsigned char top[REDDO2D_INSTANCES];
    unsigned char below[REDDO2D_INSTANCES];
    unsigned char moves[REDDO2D_INSTANCES];
    unsigned int before[REDDO2D_INSTANCES];
    unsigned int after[REDDO2D_INSTANCES];
    unsigned int next[REDDO2D_INSTANCES];
    unsigned int places[REDDO2D_INSTANCES];
} GameNestOrder;

// The instances with a parent in the game editor, inside the editor alone (game_editor.h). The line of
// an instance has its values inside its parent, and the Scene shows the instance in the room. This module gives the
// Transform of each instance in the room, and takes a Transform of the room back inside a parent (game_editor.c)

typedef struct GameNestedCfg GameNestedCfg;
// The Transform in the room of the instance `index` into `frame_out`. While the game plays, it is that of the last
// frame, between two steps. 1, or 0 where the game has no such instance or the world has it no more
int game_nested_frame(const GameNestedCfg *args);
// 1 where the instance `index` and each instance above it are active, else 0
int game_nested_active(const GameNestedCfg *args);

struct GameNestedCfg
{
    const Reddo2dGame *game;
    unsigned int index;
    Reddo2dTransform *frame_out;
    const Reddo2dTransform *frame;
    Reddo2dTransform *local_out;
};

// The View Options of the Scene, as in the Unity editor. They are the light of the Scene, its gizmos,
// and a switch for each kind of gizmo. The kinds go for the gizmos of the Game too. The options change what the editor
// shows, and never the game. The switch of the eyes is part of the Hierarchy (game_editor.h, game_editor.c)

typedef struct R2dSceneOptionsCfg R2dSceneOptionsCfg;

// The switches: the light of the Scene, all of its gizmos, and the panel of the kinds
#define R2D_OPTION_LIT 0u
#define R2D_OPTION_GIZMOS 1u
#define R2D_OPTION_OPEN 2u
// Then the kinds of gizmos: the handles of the instances, the places of their lights, and the boxes of the collisions.
// Then the bones of the ragdolls, the limits of their joints, the points of the shapes, and the outlines of the camera.
// Last the outlines of the selection
#define R2D_OPTION_INSTANCES 3u
#define R2D_OPTION_LIGHTS 4u
#define R2D_OPTION_COLLIDERS 5u
#define R2D_OPTION_BONES 6u
#define R2D_OPTION_LIMITS 7u
#define R2D_OPTION_SHAPES 8u
#define R2D_OPTION_CAMERA 9u
#define R2D_OPTION_OUTLINE 10u
#define R2D_OPTIONS 11u

// 1 where the switch `at` is on, else 0
int r2d_scene_options_on(const R2dSceneOptionsCfg *args);
// the switch `at` turned round. The open editor then draws the Scene again (game_editor.c)
void r2d_scene_options_switched(const R2dSceneOptionsCfg *args);

struct R2dSceneOptionsCfg
{
    unsigned int at;
};

typedef struct
{
    int (*on)(const R2dSceneOptionsCfg *args);
    void (*switched)(const R2dSceneOptionsCfg *args);
} R2dSceneOptionsNs;
EMBED_TABLE_LAYOUT(R2dSceneOptionsNs, on, switched);
EMBED_TABLE_STORAGE R2dSceneOptionsNs r2d_scene_options EMBED_UNUSED = {
    .on = r2d_scene_options_on,
    .switched = r2d_scene_options_switched,
};

// The scale and the turn of an instance in the game editor, inside the editor alone (game_editor.h). The
// light, the shape and the caster of an object have their own places. Those places go to the room through the scale of
// the instance and then through its turn. A drag of the pointer goes the way back (game_editor.c)

typedef struct GamePlaceCfg GamePlaceCfg;

// The matrix of an instance in the room. A place of its own across goes to the room by the numbers 0 and 2,
// and a place down goes by the numbers 1 and 3
typedef struct
{
    double way[4];
} GamePlace;

struct GamePlaceCfg
{
    const Reddo2dTransform *frame;
    GamePlace *place_out;
    const GamePlace *place;
    embed_i32 own_x;
    embed_i32 own_y;
    long long *way_out;
    int x;
    int y;
    int *pixels_out;
};

// The play of the game editor, inside the editor alone (game_editor.h). It has the Play, the Pause and
// the Step of the Unity editor. While the game plays, its world takes the steps that its clock owes, and its sounds
// play. The view gives it the keys (../view/gameview_play.h). A pause stops the clock and the sounds, and a step then
// moves the world by one step. Mute Audio of the Unity editor gives silence through each play (game_editor.c)

typedef struct GamePlayCfg GamePlayCfg;

struct GamePlayCfg
{
    Reddo2dRunner *runner;
    int on;
};

// Where an instance is in the room, in doubles, for the gizmos and the drags of the Scene (game_editor.h). A
// turn goes counterclockwise, and y goes down (game_editor.c)

typedef struct GamePoseCfg GamePoseCfg;

// the degrees of a radian, and those of a half turn
#define GAME_POSE_DEGREES (180.0 / ARITH_PI)
#define GAME_POSE_HALF 180.0

// The instance that a gizmo is at. First its place in pixels of the room, its two scales, and its turn in degrees with
// the cosine and the sine. Then its skew in degrees, with the cosine and the sine of the turn of its way down. That
// skew comes from a parent with two sizes of scale (transform.h).
//
// Then the middle of the gizmo in pixels of the room. Then the box of its sprite from its origin, in its own pixels:
// the left, the top, the right and the bottom. Last, whether the sprite has a box
typedef struct
{
    double place[2];
    double scale[2];
    double angle;
    double cosine;
    double sine;
    double shear;
    double rise_cosine;
    double rise_sine;
    double middle[2];
    double box[4];
    int boxed;
} GamePose;

struct GamePoseCfg
{
    const Reddo2dRunner *runner;
    unsigned int index;
    int center;
    GamePose *pose_out;
};

// The 2D profiler of the game editor, inside the editor alone (game_editor.h). While it is open and the
// game plays (game_editor.h), each frame gives the times of its steps and its
// counts (Reddo2dProfile of runner.h). The profiler keeps the last R2D_GAME_EDITOR_SAMPLES frames (game_editor.c)

typedef struct GameProfileCfg GameProfileCfg;

struct GameProfileCfg
{
    Reddo2dRunner *runner;
    unsigned int index;
    R2dGameEditorRow *row_out;
    R2dGameEditorShown *shown_out;
    int on;
};

// The presses in the Scene that select more than one instance (game_editor.h), as in the Unity editor. A
// drag from a place with no handle makes a rectangle, and it selects each instance that it touches.
//
// An instance with a sprite touches the rectangle with the box of its sprite, under the turn and the scales of the
// instance. An instance with no such box touches it with its place. One that does not show takes no part, and neither
// does one whose hand is off.
//
// The outlines of the selected instances and of those below them are here too, for the draw of the Scene
// (ui/r2d/view/gameview_region.h)

typedef struct R2dGameRegionCfg R2dGameRegionCfg;

// The marks of an instance in a draw: no mark, a selected instance, and one below a selected instance
#define R2D_GAME_REGION_NONE 0u
#define R2D_GAME_REGION_CHOSEN 1u
#define R2D_GAME_REGION_BELOW 2u

// The rectangle of the drag into `box_out`, as left, top, right and bottom on the frame. 1, or 0 where no drag makes
// one
int r2d_game_region_boxed(const R2dGameRegionCfg *args);
// The marks of all instances read for a draw. The count of the instances, or 0 while the Scene shows no handle
// (game_editor.c)
unsigned int r2d_game_region_marked(const R2dGameRegionCfg *args);
// the mark R2D_GAME_REGION_* of the instance `index` in those marks
unsigned int r2d_game_region_mark(const R2dGameRegionCfg *args);
// The corners of the box of the instance `index` into `corner_out`, round from the top left. 1, or 0 where it has no
// mark, no box, or does not show (game_editor.c)
int r2d_game_region_outlined(const R2dGameRegionCfg *args);

struct R2dGameRegionCfg
{
    const Reddo2dRunner *runner;
    GameLens lens;
    unsigned int index;
    unsigned int how;
    int x;
    int y;
    int *box_out;
    int (*corner_out)[2];
};

typedef struct
{
    int (*boxed)(const R2dGameRegionCfg *args);
    unsigned int (*marked)(const R2dGameRegionCfg *args);
    unsigned int (*mark)(const R2dGameRegionCfg *args);
    int (*outlined)(const R2dGameRegionCfg *args);
} R2dGameRegionNs;
EMBED_TABLE_LAYOUT(R2dGameRegionNs, boxed, marked, mark, outlined);
EMBED_TABLE_STORAGE R2dGameRegionNs r2d_game_region EMBED_UNUSED = {
    .boxed = r2d_game_region_boxed,
    .marked = r2d_game_region_marked,
    .mark = r2d_game_region_mark,
    .outlined = r2d_game_region_outlined,
};

// A new name of an instance, inside the game editor alone (game_editor.h). Each child of the instance
// has that name as its `parent`, and thus the line of each child changes with the line of the instance (game_editor.c)

typedef struct GameRenameCfg GameRenameCfg;

struct GameRenameCfg
{
    const Reddo2dGame *game;
    const char *key;
    const char *name;
    unsigned int index;
    int every;
};

// One replace of a span of the text of a game, inside the game editor alone (game_editor.h). The caller
// lays its span against the text inside the call that reads the text. The replace then goes to the view
// (game_editor.c)

typedef struct GameReplaceCfg GameReplaceCfg;

// The span that a text replaces, in lines from 0 and UTF-16 units. First the text that goes in and its bytes. Last,
// whether the caller laid the span
typedef struct
{
    const char *put;
    unsigned long long length;
    unsigned long long from_line;
    unsigned long long from_column;
    unsigned long long to_line;
    unsigned long long to_column;
    int ready;
} GameReplace;

struct GameReplaceCfg
{
    const char *key;
    void (*each)(const EachTextLengthCfg *args);
    void *context;
    const GameReplace *replace;
    unsigned int drag;
};

// The sections of the inspector of the game editor, as the components of the Unity editor. Each
// statement of the selection is a section, and so is each layer of the map. A section has a head over its rows, with
// the first words of its statement or the name of its layer.
//
// A head opens and closes its rows. Its state goes with the kind of the statement and not with the selection. Thus a
// closed section of a light stays closed for each light. The inspector fills the sections (game_editor.c), and the
// view of the game draws their lines (game_editor.c)

typedef struct R2dGameSectionsCfg R2dGameSectionsCfg;

// The kinds of a section. A head statement of the game has the kind R2D_GAME_SECTION_HEAD plus its REDDO2D_HEAD_* code.
// A layer has the kind R2D_GAME_SECTION_LAYER plus its place in the map
#define R2D_GAME_SECTION_INSTANCE 0u
#define R2D_GAME_SECTION_OBJECT 1u
#define R2D_GAME_SECTION_LIGHT 2u
#define R2D_GAME_SECTION_POINT 3u
#define R2D_GAME_SECTION_HEAD 4u
#define R2D_GAME_SECTION_LAYER (R2D_GAME_SECTION_HEAD + REDDO2D_HEAD_GAME)
#define R2D_GAME_SECTION_KINDS (R2D_GAME_SECTION_LAYER + REDDO2D_MAP_LAYERS)
// the kind of a row that stands alone, with no head over it
#define R2D_GAME_SECTION_NONE 0xFFFFFFFFu

// the bytes of the text of a head: a statement, a gap and a name, with the 0 at the end
#define R2D_GAME_SECTION_BYTES (REDDO2D_CHAIN_BYTES + 32u)

// A line of the inspector. `head` is 1 for the head of a section, and 0 for a row. `index` is the place of the section
// or of the row. A head has its text and its bytes, and `closed` is 1 where its rows do not show. `stepped` is 1 for a
// row under a head
typedef struct
{
    unsigned int head;
    unsigned int index;
    const char *text;
    unsigned int length;
    unsigned int closed;
    unsigned int stepped;
} R2dGameSectionLine;

// each section taken out, before the inspector reads its rows again
void r2d_game_sections_cleared(const R2dGameSectionsCfg *args);
// A section of the kind `kind` from the row `row` to the row before that of the next section. Its head has the `length`
// bytes at `text`, cut at R2D_GAME_SECTION_BYTES
void r2d_game_sections_added(const R2dGameSectionsCfg *args);
// the end of the last section: `row` is the count of the rows of the inspector
void r2d_game_sections_ended(const R2dGameSectionsCfg *args);
// the count of the lines on show: each head, and each row whose section is open
unsigned int r2d_game_sections_lines(const R2dGameSectionsCfg *args);
// the line at the place `at` of those on show into `line_out`. 1, or 0 past them
int r2d_game_sections_line(const R2dGameSectionsCfg *args);
// The section at the place `index` closed or opened, the other of its two states. With `every`, each section takes the
// same state
void r2d_game_sections_turned(const R2dGameSectionsCfg *args);
// 1 where the row `row` is on show, else 0
int r2d_game_sections_shows(const R2dGameSectionsCfg *args);

struct R2dGameSectionsCfg
{
    unsigned int kind;
    unsigned int row;
    const char *text;
    unsigned int length;
    unsigned int at;
    unsigned int index;
    int every;
    R2dGameSectionLine *line_out;
};

typedef struct
{
    void (*cleared)(const R2dGameSectionsCfg *args);
    void (*added)(const R2dGameSectionsCfg *args);
    void (*ended)(const R2dGameSectionsCfg *args);
    unsigned int (*lines)(const R2dGameSectionsCfg *args);
    int (*line)(const R2dGameSectionsCfg *args);
    void (*turned)(const R2dGameSectionsCfg *args);
    int (*shows)(const R2dGameSectionsCfg *args);
} R2dGameSectionsNs;
EMBED_TABLE_LAYOUT(R2dGameSectionsNs, cleared, added, ended, lines, line, turned, shows);
EMBED_TABLE_STORAGE R2dGameSectionsNs r2d_game_sections EMBED_UNUSED = {
    .cleared = r2d_game_sections_cleared,
    .added = r2d_game_sections_added,
    .ended = r2d_game_sections_ended,
    .lines = r2d_game_sections_lines,
    .line = r2d_game_sections_line,
    .turned = r2d_game_sections_turned,
    .shows = r2d_game_sections_shows,
};

// The shapes of the game editor, inside the editor alone (game_editor.h). A selection has a shape where
// its object has a freeform or a mesh light with points on lines of their own. A caster with the shape_editor source
// is a shape too. The points of the light come first, then the points of the caster.
//
// A point lies at its own place from the place of its light or its instance, through the scale and the turn of the
// instance. Each change goes to the view as a replace, and the view takes it as a step of the undo (game_editor.c)

typedef struct GameShapeCfg GameShapeCfg;

struct GameShapeCfg
{
    const Reddo2dGame *game;
    GameLens lens;
    unsigned int selected;
    const char *key;
    unsigned int index;
    int x;
    int y;
    const char *name;
    R2dGameEditorPoint *point_out;
    R2dGameEditorShown *shown_out;
    unsigned int *at_out;
    unsigned int *line_out;
    unsigned int at;
    unsigned int line;
    long long place_x;
    long long place_y;
    unsigned int drag;
};

// The grid of the Scene and the snaps of its tools, as Grid and Snap of the Unity editor.
//
// The grid has a size on each axis, a place and a turn. A snap to the grid puts the gizmo of Move on a line of the
// grid. It needs axes along the room: with Local on a turned instance, the drag goes by increments. The increments of
// Move, of Rotate and of Scale each have a switch and a size. Control in a drag turns the increments on.
//
// The grid of a game starts at the size of the tiles of its first map, and at R2D_SNAP_GRID pixels with no map. The
// increment of Move starts at half of the grid (game_editor.c)

typedef struct R2dSceneSnapCfg R2dSceneSnapCfg;
typedef struct GameSnapCfg GameSnapCfg;

// The switches: the grid on show, the snap to the grid, and the increments of Move, of Rotate and of Scale. Last, the
// panel of the settings
#define R2D_SNAP_SHOWN 0u
#define R2D_SNAP_GRIDDED 1u
#define R2D_SNAP_STEPPED 2u
#define R2D_SNAP_TURNED 3u
#define R2D_SNAP_SCALED 4u
#define R2D_SNAP_OPEN 5u
#define R2D_SNAP_SWITCHES 6u

// The values: the size of the grid and the increment of Move. Then the increments of Rotate, in degrees, and of Scale,
// and the opacity of the grid from 0 to 1. Last the place of the grid in pixels of the room, and its turn in degrees
#define R2D_SNAP_GRID_X 0u
#define R2D_SNAP_GRID_Y 1u
#define R2D_SNAP_STEP_X 2u
#define R2D_SNAP_STEP_Y 3u
#define R2D_SNAP_ANGLE 4u
#define R2D_SNAP_SCALE 5u
#define R2D_SNAP_OPACITY 6u
#define R2D_SNAP_PLACE_X 7u
#define R2D_SNAP_PLACE_Y 8u
#define R2D_SNAP_TURN 9u
#define R2D_SNAP_VALUES 10u

// the size of the grid of a game with no map, in pixels of the room
#define R2D_SNAP_GRID 16.0

// The least pixels of the window between two lines of the grid. A grid with less shows each second line, or each
// fourth, and further by doubles
#define R2D_SNAP_LEAST 8.0

// The commands of Grid and Snap in the menu Edit, in the order of this table
#define R2D_SNAP_SETTINGS 0u
#define R2D_SNAP_TOGGLE 1u
#define R2D_SNAP_PUSH 2u
#define R2D_SNAP_ALIGN 3u
#define R2D_SNAP_GROW 4u
#define R2D_SNAP_SHRINK 5u
#define R2D_SNAP_TO_HANDLE 6u
#define R2D_SNAP_TO_OBJECT 7u
#define R2D_SNAP_TURN_TO_HANDLE 8u
#define R2D_SNAP_TURN_TO_OBJECT 9u
#define R2D_SNAP_WORLD 10u
#define R2D_SNAP_CUSTOM 11u
#define R2D_SNAP_COMMANDS 12u

// the switches and the values, and whether a last custom place of the grid is there for the command R2D_SNAP_CUSTOM
typedef struct
{
    int on[R2D_SNAP_SWITCHES];
    double value[R2D_SNAP_VALUES];
    int custom;
} R2dSceneSnap;

// The lines of the grid on the frame, in pixels of the window. A crossing of two lines comes first, then the ways from
// it to the next crossing across and down
typedef struct
{
    double x;
    double y;
    double across[2];
    double down[2];
} R2dSceneGrid;

// the switches and the values into `snap_out`
void r2d_scene_snap_read(const R2dSceneSnapCfg *args);
// the switch `at` turned round
void r2d_scene_snap_switched(const R2dSceneSnapCfg *args);
// The value `at` made `value`, inside its bounds. The size of the grid and the increment of Move take it on both axes
// where `both` is 1
void r2d_scene_snap_valued(const R2dSceneSnapCfg *args);
// The lines of the grid of the open editor into `grid_out`. 1, or 0 where the grid is off or no game shows
// (game_editor.c)
int r2d_scene_snap_grid(const R2dSceneSnapCfg *args);
// The command `at` of the table above run on the selection of the open editor. A push goes along the axes of `parts`,
// 1 for x, 2 for y and 3 for both. 1, or 0 where it changed nothing
// (game_editor.c)
int r2d_scene_snap_run(const R2dSceneSnapCfg *args);

struct R2dSceneSnapCfg
{
    unsigned int at;
    double value;
    int both;
    unsigned int parts;
    R2dSceneSnap *snap_out;
    R2dSceneGrid *grid_out;
};

typedef struct
{
    void (*read)(const R2dSceneSnapCfg *args);
    void (*switched)(const R2dSceneSnapCfg *args);
    void (*valued)(const R2dSceneSnapCfg *args);
    int (*grid)(const R2dSceneSnapCfg *args);
    int (*run)(const R2dSceneSnapCfg *args);
} R2dSceneSnapNs;
EMBED_TABLE_LAYOUT(R2dSceneSnapNs, read, switched, valued, grid, run);
EMBED_TABLE_STORAGE R2dSceneSnapNs r2d_scene_snap EMBED_UNUSED = {
    .read = r2d_scene_snap_read,
    .switched = r2d_scene_snap_switched,
    .valued = r2d_scene_snap_valued,
    .grid = r2d_scene_snap_grid,
    .run = r2d_scene_snap_run,
};

struct GameSnapCfg
{
    const Reddo2dRunner *runner;
    const char *name;
    const double *from;
    const double *axis;
    double *way;
    unsigned int parts;
    int aligned;
    int stepped;
    double amount;
};

// The state of the Scene as a text, which the reader of a game has back at its next open. The Unity
// editor keeps the same state in the folder Library of a project. The text is no part of the game.
//
// It has a line for each of these: the tool, the camera, Grid and Snap, the View Options and the switch of the eyes.
// Then come the rows of the Hierarchy, each with its identity. A row has a line where its arrow, its hand or its eye is
// not as at the start. The default parent has a line too. A row that the game no longer has is no fault (game_editor.c)

typedef struct R2dSceneStateCfg R2dSceneStateCfg;

// the bytes that a text of the state can take, with the 0 at the end (game_editor.c)
unsigned long long r2d_scene_state_room(const R2dSceneStateCfg *args);
// The state of the open editor onto `out`. 1, or 0 where the editor shows no game (game_editor.c)
int r2d_scene_state_written(const R2dSceneStateCfg *args);
// The `length` bytes at `text` put into the open editor. A line that no state has changes nothing. 1, or 0 where the
// editor shows no game yet (game_editor.c)
int r2d_scene_state_read(const R2dSceneStateCfg *args);

struct R2dSceneStateCfg
{
    VerbaLinea *out;
    const char *text;
    unsigned int length;
};

typedef struct
{
    unsigned long long (*room)(const R2dSceneStateCfg *args);
    int (*written)(const R2dSceneStateCfg *args);
    int (*read)(const R2dSceneStateCfg *args);
} R2dSceneStateNs;
EMBED_TABLE_LAYOUT(R2dSceneStateNs, room, written, read);
EMBED_TABLE_STORAGE R2dSceneStateNs r2d_scene_state EMBED_UNUSED = {
    .room = r2d_scene_state_room,
    .written = r2d_scene_state_written,
    .read = r2d_scene_state_read,
};

// The texts of the files of a game that the game editor gives to its play, inside the editor alone
// (game_editor.h). A file with an open view reads from the text of the view, and any other file reads from its disk.
// The editor keeps the serial of the view of each file that the play read. A change of one of them reads the game
// again (game_editor.c)

typedef struct GameTextsCfg GameTextsCfg;

// the bytes of the key of a view: the head of a key and a path from the top of the tree
#define GAME_TEXTS_KEY_BYTES (PATH_MAX_LEN + 16u)

// the rows and the columns of a view that the editor opens, before the window gives it the size of its pane
#define GAME_TEXTS_VIEW_ROWS 48u
#define GAME_TEXTS_VIEW_COLUMNS 160u

struct GameTextsCfg
{
    const char *key;
    const char *path;
    const Reddo2dPlay *play_read;
    char *key_out;
};

// The tools of the Scene, as the overlays Tools and Tool Settings of the Unity editor hold them. View
// moves the camera. Move, Rotate, Scale, Rect and Transform draw a gizmo at the selected instance, and a drag of a part
// of the gizmo writes the `instance` line.
//
// The gizmo is at the place of the instance with Pivot, and at the middle of its sprite with Center. With Local its
// axes take the turn of the instance, and with Global they go along the room. The axes of Scale and the box of Rect
// take the turn of the instance with both. Transform has the parts of Scale with Local alone (game_editor.c).
//
// A selection of more than one instance has one gizmo for all of them (game_editor.h).
//
// The write of the line is in game_editor.c, and the overlays are in ui/r2d/view/gameview_tool.h

typedef struct R2dSceneToolCfg R2dSceneToolCfg;
typedef struct GameToolCfg GameToolCfg;

// the tools, in the order of the overlay Tools
#define R2D_SCENE_TOOL_VIEW 0u
#define R2D_SCENE_TOOL_MOVE 1u
#define R2D_SCENE_TOOL_ROTATE 2u
#define R2D_SCENE_TOOL_SCALE 3u
#define R2D_SCENE_TOOL_RECT 4u
#define R2D_SCENE_TOOL_TRANSFORM 5u
#define R2D_SCENE_TOOLS 6u

// The parts of a gizmo that a press takes. The box of Rect has nine parts from R2D_SCENE_GRIP_BOX, three across in each
// of three rows. The middle of them moves the instance, and each other one moves its edge or its corner
#define R2D_SCENE_GRIP_NONE 0u
#define R2D_SCENE_GRIP_ACROSS 1u
#define R2D_SCENE_GRIP_UP 2u
#define R2D_SCENE_GRIP_PLANE 3u
#define R2D_SCENE_GRIP_TURN 4u
#define R2D_SCENE_GRIP_WIDER 5u
#define R2D_SCENE_GRIP_TALLER 6u
#define R2D_SCENE_GRIP_SCALE 7u
#define R2D_SCENE_GRIP_BOX 8u
#define R2D_SCENE_GRIP_MIDDLE 12u
#define R2D_SCENE_GRIP_BOX_LAST 16u

// A gizmo on the frame, in the pixels of the window. First its tool, the part that a press holds, and its place. Then
// the ends of its two axes, and the ends of the axes of its scale. An end at the place of the gizmo is no axis. Then
// the radius of its ring, 0 for none. Last, whether it has a box, and the corners of the box, round from the top left
typedef struct
{
    unsigned int tool;
    unsigned int grip;
    int x;
    int y;
    int across[2];
    int up[2];
    int wider[2];
    int taller[2];
    int ring;
    int boxed;
    int corner[4][2];
} R2dSceneGizmo;

// the tool of the Scene
unsigned int r2d_scene_tool_picked(const R2dSceneToolCfg *args);
// the tool `tool` of R2D_SCENE_TOOL_* made the tool of the Scene. Another number changes nothing
void r2d_scene_tool_used(const R2dSceneToolCfg *args);
// the tool whose key is `name`, one of Q, W, E, R, T and Y, made the tool of the Scene. 1, or 0 for each other key
int r2d_scene_tool_keyed(const R2dSceneToolCfg *args);
// 1 where the gizmo is at the middle of the sprite, as Center is, else 0. Then that turned round
int r2d_scene_tool_centered(const R2dSceneToolCfg *args);
void r2d_scene_tool_centering(const R2dSceneToolCfg *args);
// 1 where the axes go along the room, as Global is, else 0. Then that turned round
int r2d_scene_tool_global(const R2dSceneToolCfg *args);
void r2d_scene_tool_globalizing(const R2dSceneToolCfg *args);
// The gizmo of the selected instance of the open editor into `gizmo_out`, with axes of `size` pixels. 1, or 0 where the
// editor shows none (game_editor.c)
int r2d_scene_tool_gizmo(const R2dSceneToolCfg *args);

struct R2dSceneToolCfg
{
    unsigned int tool;
    const char *name;
    int size;
    R2dSceneGizmo *gizmo_out;
};

typedef struct
{
    unsigned int (*picked)(const R2dSceneToolCfg *args);
    void (*used)(const R2dSceneToolCfg *args);
    int (*keyed)(const R2dSceneToolCfg *args);
    int (*centered)(const R2dSceneToolCfg *args);
    void (*centering)(const R2dSceneToolCfg *args);
    int (*global)(const R2dSceneToolCfg *args);
    void (*globalizing)(const R2dSceneToolCfg *args);
    int (*gizmo)(const R2dSceneToolCfg *args);
} R2dSceneToolNs;
EMBED_TABLE_LAYOUT(R2dSceneToolNs, picked, used, keyed, centered, centering, global, globalizing, gizmo);
EMBED_TABLE_STORAGE R2dSceneToolNs r2d_scene_tool EMBED_UNUSED = {
    .picked = r2d_scene_tool_picked,
    .used = r2d_scene_tool_used,
    .keyed = r2d_scene_tool_keyed,
    .centered = r2d_scene_tool_centered,
    .centering = r2d_scene_tool_centering,
    .global = r2d_scene_tool_global,
    .globalizing = r2d_scene_tool_globalizing,
    .gizmo = r2d_scene_tool_gizmo,
};

// The new values of an instance: its place, its two scales and its turn in degrees. The number of each is its bit in
// the values that a drag writes
#define GAME_TOOL_X 0u
#define GAME_TOOL_Y 1u
#define GAME_TOOL_XSCALE 2u
#define GAME_TOOL_YSCALE 3u
#define GAME_TOOL_ANGLE 4u
#define GAME_TOOL_VALUES 5u

// the bound of a value on each side, as the read of a line holds it to 16.16
#define GAME_TOOL_MOST 32767.0

// where an instance is: its place and the middle of its gizmo in pixels of the room, and its turn in degrees
typedef struct
{
    double place[2];
    double middle[2];
    double angle;
} GameToolPlace;

struct GameToolCfg
{
    const Reddo2dRunner *runner;
    GameLens lens;
    unsigned int index;
    int size;
    int x;
    int y;
    unsigned int grip;
    int even;
    int stepped;
    unsigned int command;
    unsigned int parts;
    GameToolPlace *place_out;
    const char *key;
    R2dSceneGizmo *gizmo_out;
    const double *value;
    unsigned int written;
    unsigned int drag;
};

// The line of an instance with a new parent, a new name or new values, inside the game editor alone
// (game_editor.h). Each other word of the line stays as it is, with the blanks between the words (game_editor.c)

typedef struct GameNestLineCfg GameNestLineCfg;

// The bytes that a line gets at most past its own: two names in quotes, five values, and their keys
#define GAME_NEST_LINE_ADDED ((2u * REDDO2D_CHAIN_BYTES) + 512u)

// The changes of a line. `parented` is 1 where the line gets the parent `parent`, and a parent of NULL takes that key
// out of the line. `name` is the new name of the line, or NULL where its name stays. `value` has the values of
// GAME_TOOL_*, and `written` has the bit of each one that goes in
typedef struct
{
    unsigned int parented;
    const char *parent;
    const char *name;
    unsigned int written;
    double value[GAME_TOOL_VALUES];
} GameNestEdit;

struct GameNestLineCfg
{
    const Reddo2dGame *game;
    const char *text;
    unsigned int length;
    unsigned int index;
    unsigned int at;
    const char *base;
    const GameNestEdit *edit;
    VerbaLinea *out;
    char *name_out;
    const Reddo2dTransform *now;
    const Reddo2dTransform *before;
    GameNestEdit *edit_out;
};

// One change of the lines of some instances, inside the game editor alone (game_editor.h). They are an
// instance and its children, or those with a mark. The view takes all of the lines as one step of the undo
// (game_editor.c)

typedef struct GameFamilyCfg GameFamilyCfg;

// The changes of the line of the instance `at` into `edit_out`, which comes with none. 1, or 0 where they do not go,
// and then no line changes
typedef int (*GameFamilyEdit)(const void *context, unsigned int at, GameNestEdit *edit_out);

struct GameFamilyCfg
{
    const Reddo2dGame *game;
    const char *key;
    unsigned int index;
    GameFamilyEdit edited;
    const void *context;
    const unsigned char *marks;
    unsigned int drag;
};

// The tools of the Scene on a selection of more than one instance (game_editor.h, game_editor.h), as
// the Unity editor has them. One gizmo stands for the group of the tops. An instance below a top moves with it, and an
// instance whose hand is off takes no part.
//
// With Pivot the gizmo is at the active instance, and a turn or a scale goes round the place of each top. With Center
// it is at the middle of the box round the group, and each top goes round that middle. The box of Rect is round the
// whole group, and an edge of it scales the group with both (game_editor.c)

typedef struct GameToolGroupCfg GameToolGroupCfg;

struct GameToolGroupCfg
{
    const GameToolCfg *tool;
    GamePose *pose_out;
    const GamePose *start;
    const double *value;
    int round;
    int push;
    int turned;
};

// The Hierarchy of the game editor, as the Hierarchy of the Unity editor shows a scene. The game editor
// alone fills it (game_editor.c), and the view of the game draws it.
//
// The room stands at the top. Under it stand the layers of its map, then the lights that no object carries, then the
// instances. Under an instance stands the light that its object carries. A row with rows under it opens and closes.
//
// The tree holds the active row of the selection of the editor. The room is the selection where nothing else is
// (game_editor.c). The selection can have more than one instance, and the active row is one of them (game_editor.h).
//
// It also holds the hand of each row, as the Hierarchy of the Unity editor does. A press in the Scene selects no row
// whose hand is off.
//
// Then it holds the eye of each row. The Scene draws no row whose eye is off, and the game keeps it. An isolation of
// the selection turns each other eye off until it ends. Each eye then has the state from before it
//
// One instance at most is the default parent. A new instance of the editor goes below it

typedef struct R2dGameTreeCfg R2dGameTreeCfg;

// the kinds of a row
#define R2D_GAME_TREE_ROOM 0u
#define R2D_GAME_TREE_LAYER 1u
#define R2D_GAME_TREE_LIGHT 2u
#define R2D_GAME_TREE_INSTANCE 3u
// the light that the object of the instance over it carries
#define R2D_GAME_TREE_CARRIED 4u

// A row: its kind and its name. `index` is the place of what the row names in the table of its kind. For a carried
// light, it is the place of the instance. `line` is the line of the statement in the game, from 1, and 0 for a layer.
//
// `depth` counts the rows over it. `parent` is 1 where rows stand under it, and `closed` is 1 where they do not show.
// `lit` is 1 for the active row, and `chosen` is 1 for each selected instance. `off` is 1 where its hand is off, and
// `mixed` is 1 where a row under it has the other state.
//
// `hidden` is 1 where its eye is off, and `hidden_mixed` is 1 where a row under it has the other state of that.
// `before` is the state of its eye from before an isolation. `id` is the identity that keeps each state over a read.
//
// `dim` is 1 for an instance that is not active, and for the light that it carries. `over` is the place of the row over
// it among all rows, REDDO2D_NONE for the room. `adopts` is 1 for the default parent, and `followed` is 1 for an
// instance that the camera of the Scene follows
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int kind;
    unsigned int index;
    unsigned int line;
    unsigned int over;
    unsigned int dim;
    unsigned int depth;
    unsigned int parent;
    unsigned int closed;
    unsigned int lit;
    unsigned int off;
    unsigned int mixed;
    unsigned int hidden;
    unsigned int hidden_mixed;
    unsigned int before;
    unsigned int adopts;
    unsigned int chosen;
    unsigned int followed;
    unsigned long long id;
} R2dGameTreeRow;

// The rows of the room `room` of `play_read` read, after each read of the game. A row keeps the states of its arrow and
// its hand. Each row keeps them by its name, but an instance can keep them by the place of its line. That place counts
// where the count of the instances stays, each place keeps its object, and no name has another place.
//
// The selection stays on its statement:
// - an instance that keeps its states by its line stays the selection.
// - else, where the count of the rows of its kind stays, it stays at its place among them. An edit can change its name.
// - else it goes to the row with its name, and the room is the selection where no row has that name.
// A selection of more than one instance keeps each of them that stays, where the active row is an instance
void r2d_game_tree_read(const R2dGameTreeCfg *args);
// A write of the editor gives each instance a new place among the instances. The next read keeps the states of the rows
// by those places. The instance `at` goes to the place `places[at]` of the `count` instances of the new text. A place
// of REDDO2D_NONE is an instance that the new text does not have.
//
// The selection goes with its instances. Where `picks` is not NULL, it has a byte for each instance of the new text, 1
// for one in the selection
void r2d_game_tree_moved(const R2dGameTreeCfg *args);
// The cell of the rows put on the temporary tier, before the runner of the editor takes its block again. A persistent
// cell over that block would hold the pool apart, and a larger block would find no room. `placed` puts the cell back in
// the same call of the editor. A pool with no temporary cell leaves the rows where they are
void r2d_game_tree_lifted(const R2dGameTreeCfg *args);
// The lifted cell put back on the persistent tier. A pool with no cell for it leaves the tree with no rows
void r2d_game_tree_placed(const R2dGameTreeCfg *args);
// The rows off show, as a refusal of the game leaves them. The states of each row stay for the next read
void r2d_game_tree_hidden(const R2dGameTreeCfg *args);
// the rows and the selection gone and their cell given back, as a close of the editor leaves them
void r2d_game_tree_cleared(const R2dGameTreeCfg *args);
// the count of the rows on show
unsigned int r2d_game_tree_seen(const R2dGameTreeCfg *args);
// The row at the place `at` of those on show into `row_out`. 1, or 0 past them
int r2d_game_tree_row(const R2dGameTreeCfg *args);
// The row at the place `at` of those on show closed or opened, the other of its two states. With `every`, each row
// under it takes the same state, as Alt does in Unity
void r2d_game_tree_turned(const R2dGameTreeCfg *args);
// The hand of the row at the place `at` of those on show turned off or on, the other of its two states. A place of
// REDDO2D_NONE is the selection. With `every`, each row under it takes the same state
void r2d_game_tree_handed(const R2dGameTreeCfg *args);
// 1 where the hand of the instance `index` is off, or 0. An instance that has no row gives 0
int r2d_game_tree_barred(const R2dGameTreeCfg *args);
// The eye of the row at the place `at` turned off or on, as the hand is with `handed`
void r2d_game_tree_eyed(const R2dGameTreeCfg *args);
// 1 where the Scene does not show the instance `index`, or 0
int r2d_game_tree_unseen(const R2dGameTreeCfg *args);
// The rows that the Scene does not show into `hidden_out`, whose tables stay until the next call of the tree. 1, or 0
// where it shows each row
int r2d_game_tree_hides(const R2dGameTreeCfg *args);
// An isolation of the selection and the rows under it, or the end of one. With the room as the selection, none begins.
// 1 where the states changed, or 0
int r2d_game_tree_isolated(const R2dGameTreeCfg *args);
// The eyes of all rows switched off or on together. While they are off, the Scene shows each row, and each eye keeps
// its state
void r2d_game_tree_opened(const R2dGameTreeCfg *args);
// the state of the eyes into `eyes_out`
void r2d_game_tree_eyes(const R2dGameTreeCfg *args);
// the count of the rows, those of a closed arrow among them
unsigned int r2d_game_tree_states(const R2dGameTreeCfg *args);
// The states of the row `at` of all rows into `state_out`. While an isolation runs, the eye has its state from before
// it. 1, or 0 past the last row
int r2d_game_tree_state(const R2dGameTreeCfg *args);
// The `count` states at `states` put on the rows with their identities. Each other row has none of the states. The call
// sorts the states in place, and it ends an isolation
void r2d_game_tree_stated(const R2dGameTreeCfg *args);
// the instance `index` made the default parent in place of any other. An index of REDDO2D_NONE leaves none
void r2d_game_tree_adopted(const R2dGameTreeCfg *args);
// the instance that is the default parent, or REDDO2D_NONE
unsigned int r2d_game_tree_adopter(const R2dGameTreeCfg *args);
// The row of the kind `kind` and the index `index` selected alone, and each closed row over it opened. The room
// becomes the selection where the tree has no such row
void r2d_game_tree_chosen(const R2dGameTreeCfg *args);
// the row of the selection into `row_out`, on show or not. With no rows, it is a room with no name
void r2d_game_tree_picked(const R2dGameTreeCfg *args);

// The state of the eyes: 1 in `isolating` while an isolation runs, and 1 in `opened` while the switch shows each row.
// `hidden` counts the rows whose eye is off
typedef struct
{
    unsigned int isolating;
    unsigned int opened;
    unsigned int hidden;
} R2dGameTreeEyes;

// The states of a row as bits: a closed arrow, a hand that is off, an eye that is off, and the default parent
#define R2D_GAME_TREE_STATE_CLOSED 1u
#define R2D_GAME_TREE_STATE_OFF 2u
#define R2D_GAME_TREE_STATE_HIDDEN 4u
#define R2D_GAME_TREE_STATE_ADOPTS 8u
#define R2D_GAME_TREE_STATE_BITS 15u

// the identity of a row and its states, the bits R2D_GAME_TREE_STATE_*
typedef struct
{
    unsigned long long id;
    unsigned int bits;
} R2dGameTreeState;

struct R2dGameTreeCfg
{
    const Reddo2dPlay *play_read;
    unsigned int room;
    unsigned int at;
    int every;
    unsigned int kind;
    unsigned int index;
    R2dGameTreeRow *row_out;
    Reddo2dSceneHidden *hidden_out;
    R2dGameTreeEyes *eyes_out;
    R2dGameTreeState *state_out;
    R2dGameTreeState *states;
    const unsigned int *places;
    const unsigned char *picks;
    unsigned int count;
};

typedef struct
{
    void (*read)(const R2dGameTreeCfg *args);
    void (*moved)(const R2dGameTreeCfg *args);
    void (*lifted)(const R2dGameTreeCfg *args);
    void (*placed)(const R2dGameTreeCfg *args);
    void (*hidden)(const R2dGameTreeCfg *args);
    void (*cleared)(const R2dGameTreeCfg *args);
    unsigned int (*seen)(const R2dGameTreeCfg *args);
    int (*row)(const R2dGameTreeCfg *args);
    void (*turned)(const R2dGameTreeCfg *args);
    void (*handed)(const R2dGameTreeCfg *args);
    int (*barred)(const R2dGameTreeCfg *args);
    void (*chosen)(const R2dGameTreeCfg *args);
    void (*picked)(const R2dGameTreeCfg *args);
    void (*eyed)(const R2dGameTreeCfg *args);
    int (*unseen)(const R2dGameTreeCfg *args);
    int (*hides)(const R2dGameTreeCfg *args);
    int (*isolated)(const R2dGameTreeCfg *args);
    void (*opened)(const R2dGameTreeCfg *args);
    void (*eyes)(const R2dGameTreeCfg *args);
    unsigned int (*states)(const R2dGameTreeCfg *args);
    int (*state)(const R2dGameTreeCfg *args);
    void (*stated)(const R2dGameTreeCfg *args);
    void (*adopted)(const R2dGameTreeCfg *args);
    unsigned int (*adopter)(const R2dGameTreeCfg *args);
} R2dGameTreeNs;
EMBED_TABLE_LAYOUT(R2dGameTreeNs, read, moved, lifted, placed, hidden, cleared, seen, row, turned, handed, barred,
                   chosen, picked, eyed, unseen, hides, isolated, opened, eyes, states, state, stated, adopted,
                   adopter);
EMBED_TABLE_STORAGE R2dGameTreeNs r2d_game_tree EMBED_UNUSED = {
    .read = r2d_game_tree_read,
    .moved = r2d_game_tree_moved,
    .lifted = r2d_game_tree_lifted,
    .placed = r2d_game_tree_placed,
    .hidden = r2d_game_tree_hidden,
    .cleared = r2d_game_tree_cleared,
    .seen = r2d_game_tree_seen,
    .row = r2d_game_tree_row,
    .turned = r2d_game_tree_turned,
    .handed = r2d_game_tree_handed,
    .barred = r2d_game_tree_barred,
    .chosen = r2d_game_tree_chosen,
    .picked = r2d_game_tree_picked,
    .eyed = r2d_game_tree_eyed,
    .unseen = r2d_game_tree_unseen,
    .hides = r2d_game_tree_hides,
    .isolated = r2d_game_tree_isolated,
    .opened = r2d_game_tree_opened,
    .eyes = r2d_game_tree_eyes,
    .states = r2d_game_tree_states,
    .state = r2d_game_tree_state,
    .stated = r2d_game_tree_stated,
    .adopted = r2d_game_tree_adopted,
    .adopter = r2d_game_tree_adopter,
};

// The inspector of the game editor, which game_editor.c alone reaches (game_editor.c). The
// inspector holds the rows of the keys of the selection, and the field of the edit of one row

typedef struct GameInspectorCfg GameInspectorCfg;

struct GameInspectorCfg
{
    const Reddo2dGame *game;
    unsigned int kind;
    unsigned int index;
    const char *text;
    unsigned long long length;
    R2dGameEditorShown *shown_out;
    unsigned int point_at;
    unsigned int point_line;
    const char *key;
    const char *name;
    const Reddo2dPlay *play_read;
    unsigned int room;
};

// The selection of more than one instance in the Hierarchy (game_editor.h), as the Unity editor has it. One
// selected instance is the active one, and that is the selected row of the tree. A command that needs one instance
// takes it.
//
// The room, a layer and a light are a selection of one row alone (game_editor.c)

typedef struct R2dGamePicksCfg R2dGamePicksCfg;

// How a press on a row changes the selection:
// - the row is the selection alone.
// - the row goes in, or it goes out where it is part of the selection. A row that goes in is the active one.
// - each instance on show from the active row to that row is the selection. The active row stays active.
// - a row that is part of the selection changes nothing, and each other row is the selection alone. A drag or a menu
//   can follow this press.
// - the row goes in where it is not part of the selection, and it is the active one.
#define R2D_GAME_PICK_ALONE 0u
#define R2D_GAME_PICK_TURNED 1u
#define R2D_GAME_PICK_THROUGH 2u
#define R2D_GAME_PICK_KEPT 3u
#define R2D_GAME_PICK_ADDED 4u

// The row at the place `at` of those on show joined to the selection by `how`, a R2D_GAME_PICK_* way. Where that row or
// the active row is no instance, the row is the selection alone. 1, or 0 where the tree has no such row
int r2d_game_picks_joined(const R2dGamePicksCfg *args);
// The instance `index` joined to the selection by `how`, on show in the Hierarchy or not. Each closed arrow over the
// active one opens. 1, or 0 where the tree has no such instance
int r2d_game_picks_pressed(const R2dGamePicksCfg *args);
// The marks of the `count` instances into `tops_out`: 1 for a selected one, 2 for one below a selected one, else 0
void r2d_game_picks_marked(const R2dGamePicksCfg *args);
// The instances whose byte in `marks` is not 0, of `count` instances, as the new selection. The active one stays active
// while the selection has it. Else the first selected one is active, or the room where there is none. 1 where that
// changed the selection, else 0
int r2d_game_picks_given(const R2dGamePicksCfg *args);
// The count of the selected instances. Where `tops` is 1, an instance below another selected one does not count
unsigned int r2d_game_picks_count(const R2dGamePicksCfg *args);
// 1 where the instance `index` is in the selection, or 0
int r2d_game_picks_has(const R2dGamePicksCfg *args);
// The instances that a write for the instance `index` takes, into `tops_out`: a byte for each of the `count` instances
// of the game, 1 for one that it takes. Where `index` is one of the selection, those are the selected instances with no
// selected one over them. Else it is that instance alone.
//
// Where `heads` is 1, the instance `index` is the head of the others: it takes no part, and the ones below it do
void r2d_game_picks_tops(const R2dGamePicksCfg *args);
// The instance `index` made the active one, and each closed arrow over it opened. The selection stays. 1, or 0 where
// the instance is not part of the selection
int r2d_game_picks_activated(const R2dGamePicksCfg *args);
// 1 where `name` is a command of the selection in the menu Edit, whether it has a use now or not. Else 0
int r2d_game_picks_named(const R2dGamePicksCfg *args);
// 1 where the command `name` has a use now. Deselect All needs a selection past the room, and Select Children needs a
// selected instance. The two others need a game with an instance
int r2d_game_picks_offered(const R2dGamePicksCfg *args);
// The command `name` run. Select All and Invert Selection take each instance, on show or not. Select Children adds each
// instance below a selected one. The active instance stays active while the selection has it. Else the first selected
// one is active, or the room where there is none. 1, or 0 where the command has no use
int r2d_game_picks_commanded(const R2dGamePicksCfg *args);

struct R2dGamePicksCfg
{
    unsigned int at;
    unsigned int how;
    unsigned int index;
    int tops;
    int heads;
    const char *name;
    unsigned int count;
    unsigned char *tops_out;
    const unsigned char *marks;
};

typedef struct
{
    int (*joined)(const R2dGamePicksCfg *args);
    int (*pressed)(const R2dGamePicksCfg *args);
    void (*marked)(const R2dGamePicksCfg *args);
    int (*given)(const R2dGamePicksCfg *args);
    unsigned int (*count)(const R2dGamePicksCfg *args);
    int (*has)(const R2dGamePicksCfg *args);
    void (*tops)(const R2dGamePicksCfg *args);
    int (*activated)(const R2dGamePicksCfg *args);
    int (*named)(const R2dGamePicksCfg *args);
    int (*offered)(const R2dGamePicksCfg *args);
    int (*commanded)(const R2dGamePicksCfg *args);
} R2dGamePicksNs;
EMBED_TABLE_LAYOUT(R2dGamePicksNs, joined, pressed, marked, given, count, has, tops, activated, named, offered,
                   commanded);
EMBED_TABLE_STORAGE R2dGamePicksNs r2d_game_picks EMBED_UNUSED = {
    .joined = r2d_game_picks_joined,
    .pressed = r2d_game_picks_pressed,
    .marked = r2d_game_picks_marked,
    .given = r2d_game_picks_given,
    .count = r2d_game_picks_count,
    .has = r2d_game_picks_has,
    .tops = r2d_game_picks_tops,
    .activated = r2d_game_picks_activated,
    .named = r2d_game_picks_named,
    .offered = r2d_game_picks_offered,
    .commanded = r2d_game_picks_commanded,
};

// The rows of the Hierarchy for the module of its selection (game_editor.c). Each call stands in
// game_editor.c, and no other module reads this header

#endif
