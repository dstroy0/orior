// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_part.h: the logic of the state machine of game_editor.c, in modules. Each call reads the records through
// `part->state`, and writes them through `part->owns` alone. The records stay in that file, and the calls hold no
// state
#ifndef R2D_GAME_PART_H
#define R2D_GAME_PART_H
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/job_ring/job_ring.h"
#include "../../../includes/base/system_calls/query_internal.h"
#include "../../../includes/graphics/compositor/compositor.h"
#include "../../../includes/graphics/compositor/compositor_internal.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/program/command_line/commands.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "../console.h"
#include "../r2d_text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "game_align.h"
#include "game_batch.h"
#include "game_body.h"
#include "game_camera.h"
#include "game_copy.h"
#include "game_copy_block.h"
#include "game_create.h"
#include "game_create_parent.h"
#include "game_editor.h"
#include "game_family.h"
#include "game_frame.h"
#include "game_frames.h"
#include "game_handle.h"
#include "game_hierarchy.h"
#include "game_inspector.h"
#include "game_inspector_group.h"
#include "game_inspector_write.h"
#include "game_layer_rows.h"
#include "game_live.h"
#include "game_live_rows.h"
#include "game_nest.h"
#include "game_nest_line.h"
#include "game_nest_order.h"
#include "game_nested.h"
#include "game_picks.h"
#include "game_place.h"
#include "game_play.h"
#include "game_pose.h"
#include "game_profile.h"
#include "game_region.h"
#include "game_rename.h"
#include "game_replace.h"
#include "game_scene.h"
#include "game_sections.h"
#include "game_shape.h"
#include "game_shape_write.h"
#include "game_snap.h"
#include "game_state.h"
#include "game_texts.h"
#include "game_tool.h"
#include "game_tool_group.h"
#include "game_tool_write.h"
#include "game_tree.h"
#include "game_zoom.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// The editor. It holds the key of its view, the whole path of its file, and the serial of the text that it last read.
// Then it holds the runner, and whether the runner holds a game. Then it holds the room of the last view in the pixels
// of the window, and whether the next view draws the frame. Then it holds the refusal and its bytes.
//
// `cell_refused` is 1 where the pool had no cell for the game. `retried` is 1 where the last step read the game again
// for that reason alone.
//
// The Hierarchy holds the selection (game_editor.h), and `selected` is the instance of that selection. Then it holds
// the room of the world whose rows the Hierarchy holds. Then it holds the kind and the index of the row that the next
// read of the text selects. The kind is R2D_GAME_EDITOR_NONE for none. After them it holds the scale that
// the last view asked for, 0 for the largest that fits. Then it holds the scale that the game refused, 0 for none.
//
// Then come the view and the lens of the Scene, with a width of 0 where the last view was not the Scene. Last, it holds
// the margin that the last view asked for round the view of the game
typedef struct
{
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    unsigned long long serial;
    unsigned int read;
    unsigned int cell_refused;
    unsigned int retried;
    Reddo2dRunner runner;
    unsigned int running;
    unsigned int width;
    unsigned int height;
    unsigned int owed;
    char refusal[R2D_GAME_EDITOR_REFUSAL_BYTES];
    unsigned int refusal_length;
    unsigned int selected;
    unsigned int room;
    unsigned int made_kind;
    unsigned int made_index;
    unsigned int scale;
    unsigned int scale_refused;
    Reddo2dRunnerSeen seen;
    GameLens lens;
    unsigned int margin;
} GameEditor;

// the command that opens the field of the name
#define EDITOR_RENAME "rename"
// the command of an isolation of the selection, or of the end of one
#define EDITOR_ISOLATE "isolate"
// the commands, in the order of the menu
#define GAME_ALIGN_CENTER 0u
#define GAME_ALIGN_MOVE 1u
#define GAME_ALIGN_WITH 2u
#define GAME_ALIGN_VIEW 3u
#define GAME_ALIGN_TOGGLE 4u
// the most rows: for each layer of the room, a row of its batch and one for each light and each instance of the game
#define GAME_BATCH_ROWS (REDDO2D_ROOM_LAYERS * (1u + REDDO2D_LIGHTS + REDDO2D_INSTANCES))
// the runner opens one surface, the first
#define GAME_BATCH_SURFACE 0u
// one pixel in 16.16, as the edges of the compositor are floats
#define BATCH_ONE 65536.0f
// The batches of the last read. First whether they are open, and the bits of the layers of each batch with their count.
// Then the rows and their count. Then the selected row, R2D_GAME_EDITOR_NONE for none, and the count of its edges at
// the last show. Then the lens of that show. Last the runner of the read, EMBED_NULL for none
typedef struct
{
    unsigned int open;
    embed_u32 layers[REDDO2D_ROOM_LAYERS];
    unsigned int batches;
    GameBatchRow row[GAME_BATCH_ROWS];
    unsigned int count;
    unsigned int selected;
    unsigned int edges;
    GameLens lens;
    Reddo2dRunner *runner;
} GameBatches;

// the bodies of the last read and their count
typedef struct
{
    GameBody body[GAME_BODY_MOST];
    unsigned int count;
} GameBodies;

// The camera. First its zoom: 1 and above is a whole scale, below -1 is the share -zoom, and 0 is a camera with no
// place. Then the place of the room at its middle, in 16.16. Then the largest zoom and the largest share that the game
// takes. Then 1 while it follows the instances that the Hierarchy marks (game_editor.h). Last, the lens and the
// size of the last look
typedef struct
{
    int zoom;
    long long x;
    long long y;
    int nearest;
    int farthest;
    unsigned int locked;
    GameLens lens;
    unsigned int width;
    unsigned int height;
} GameCamera;

// the commands, in the order of the menu
#define GAME_COPY_CUT 0u
#define GAME_COPY_COPY 1u
#define GAME_COPY_PASTE 2u
#define GAME_COPY_CHILD_WORLD 3u
#define GAME_COPY_CHILD_LOCAL 4u
#define GAME_COPY_DUPLICATE 5u
#define GAME_COPY_DELETE 6u
#define COPY_LOCAL 1u
// the commands, in the order of the menus
#define GAME_CREATE_EMPTY 0u
#define GAME_CREATE_FREEFORM 2u
#define GAME_CREATE_SPOT 4u
#define GAME_CREATE_COMPOSITE 8u
#define GAME_CREATE_PARENT 9u
// The inspector: its rows and their count, then the row of the edit, R2D_GAME_EDITOR_NONE for none. Last, the field of
// the edit and its bytes, and the answer of reddo2d that the field last refused with, REDDO2D_READ for none. Then the
// instance whose line has the first rows, REDDO2D_NONE for none, and the whole scale of the last frame. `alone` is 1
// for an edit that goes to the active instance alone. `blank` is 1 while the field of a mixed value has no change yet.
// Last, the game of the last read
typedef struct
{
    GameInspectorRow rows[R2D_GAME_EDITOR_ROWS];
    unsigned int count;
    unsigned int editing;
    char field[R2D_GAME_EDITOR_VALUE_BYTES];
    unsigned int field_length;
    unsigned int refused;
    unsigned int instance;
    unsigned int scale;
    unsigned int alone;
    unsigned int blank;
    const Reddo2dGame *game;
} GameInspector;

_Static_assert(REDDO2D_STYLES == 4u, "the words of the head rows name four blend styles");

_Static_assert(R2D_GAME_EDITOR_ROWS >= ((REDDO2D_HEAD_GAME * REDDO2D_GAME_KEYS) + 1u),
               "the rows hold each head statement and the Current Pixel Ratio");

_Static_assert(R2D_GAME_EDITOR_ROWS >= (4u * REDDO2D_GAME_KEYS), "the rows hold the four lines of a selection");

// the kinds of a line that instances can share
#define GROUP_KINDS 3u
// the mark of a selected instance, as r2d_game_picks.marked gives it
#define GROUP_CHOSEN 1u
_Static_assert(REDDO2D_INSTANCES >= REDDO2D_OBJECTS, "the list of the lines holds each object");

_Static_assert(REDDO2D_INSTANCES >= REDDO2D_LIGHTS, "the list of the lines holds each light");

// The group. First a mark for each selected instance, the count of the instances, and that of the selected ones. Then a
// byte for each key of an object and of a light whose value differs.
//
// Last the lines of one kind in the order of the text. A line has its place, its number, and the object, the light or
// the instance that it is of
typedef struct
{
    unsigned char marks[REDDO2D_INSTANCES];
    unsigned int instances;
    unsigned int count;
    unsigned char mixed[GROUP_KINDS][REDDO2D_GAME_KEYS];
    unsigned int at[REDDO2D_INSTANCES];
    unsigned int number[REDDO2D_INSTANCES];
    unsigned int owner[REDDO2D_INSTANCES];
    unsigned int lines;
} GameInspectorGroup;

// The write of the lines. First the call, then the cell of the text that goes in and its size. Then the answer, and the
// replace
typedef struct
{
    const GameInspectorGroupCfg *args;
    char *put;
    embed_word room;
    unsigned int answer;
    GameReplace replace;
} GameInspectorGroupEntry;

// the rows of a layer: its order, then its keys
#define GAME_LAYER_ROWS_EACH (REDDO2D_MAP_KEYS + 1u)
// the rows of the layers of the map
#define GAME_LAYER_ROWS_ROWS (REDDO2D_MAP_LAYERS * GAME_LAYER_ROWS_EACH)
_Static_assert(REDDO2D_MAP_LAYERS <= 100u, "an order of a layer fits GAME_LAYER_ROWS_ORDER_DIGITS digits");

// The rows of the layers, the first row on show and the count of those on show. Then the place of each key and of each
// layer in the text of the map, and the layer after each layer among its siblings. Last, the whole path of the map
typedef struct
{
    R2dGameEditorRow rows[GAME_LAYER_ROWS_ROWS];
    unsigned int first;
    unsigned int count;
    Reddo2dMapKey keys[REDDO2D_MAP_LAYERS * REDDO2D_MAP_KEYS];
    Reddo2dMapLayerPlace places[REDDO2D_MAP_LAYERS];
    unsigned int after[REDDO2D_MAP_LAYERS];
    char path[REDDO2D_MAP_PATH_BYTES];
} GameLayerRows;

// The runner of the editor, EMBED_NULL for none. Then the share of the way from the last step to the next that the
// frame shows, and the row of each placement
typedef struct
{
    Reddo2dRunner *runner;
    embed_i32 share;
    unsigned int row[REDDO2D_INSTANCES];
} GameLive;

#define LIVE_ROWS (LIVE_PLACES + REDDO2D_PLACEMENT_VALUES)
// the commands, in the order of the menu
#define GAME_NEST_CLEAR 0u
// the commands of the default parent, which write no text
#define GAME_NEST_ADOPTS 3u
#define GAME_NEST_ADOPTS_NONE 4u
// A group. `before` is the child that the tops go before, and REDDO2D_NONE puts them after `last`, the last line of the
// other children or that of the parent. `seen` is 1 after a top of the group in the walk, and `passed` after `before`.
// `changes` is 1 where a line of the group moves
typedef struct
{
    unsigned int before;
    unsigned int last;
    unsigned char seen;
    unsigned char passed;
    unsigned char changes;
} OrderGroup;

// the game of the last read, EMBED_NULL for none, with the Transform of each instance in the room and 1 for an active
// one
typedef struct
{
    const Reddo2dGame *game;
    Reddo2dTransform frame[REDDO2D_INSTANCES];
    unsigned char active[REDDO2D_INSTANCES];
} GameNested;

// the switches. At the start each one is on, but for that of the panel
typedef struct
{
    int on[R2D_OPTIONS];
} GameOptions;

// the commands of the selection, in the order of the menu
#define PICKS_ALL 0u
#define PICKS_NONE 1u
#define PICKS_CHILDREN 2u
#define PICKS_INVERTED 3u
// The play: whether the game plays, and whether the open of the 2D profiler started that play. Then whether the pause
// is on, and whether the world owes one step. Then whether the next read of the clock drops its time, as after a pause.
// Then whether the world must begin again. Last, whether Mute Audio is on
typedef struct
{
    unsigned int playing;
    unsigned int profiled;
    unsigned int paused;
    unsigned int owed;
    unsigned int dropped;
    unsigned int again;
    unsigned int muted;
} GamePlay;

// the rows: each time of a profile, then each count
#define GAME_PROFILE_ROWS (REDDO2D_PROFILE_TIMES + REDDO2D_PROFILE_COUNTS)
// The profiler. First whether it is open, and whether the Stats of the Game are on. Then the ring of the frames, the
// place of the next frame and the count of the frames in the ring. Then the frame that the steps and the draw fill.
// Last the selected row, R2D_GAME_EDITOR_NONE for none
typedef struct
{
    unsigned int open;
    unsigned int counting;
    Reddo2dProfile frame[R2D_GAME_EDITOR_SAMPLES];
    unsigned int next;
    unsigned int count;
    Reddo2dProfile filled;
    unsigned int selected;
} GameProfiler;

// the pixels that the pointer goes before a press is a drag, as in the Scene (gameview_camera.c)
#define REGION_STILL 4
// The press. First whether a rectangle is on, and whether an instance waits for the release. Then that instance and the
// way that it joins, the place of the press and the place of the pointer. Then a byte for each instance that the
// selection had at the press. Last the marks of the last draw or of the last move
typedef struct
{
    int on;
    int waits;
    unsigned int index;
    unsigned int how;
    int from[2];
    int to[2];
    unsigned char before[REDDO2D_INSTANCES];
    unsigned char marks[REDDO2D_INSTANCES];
} GameRegion;

// The write of the names. The place of each instance among the instances of the new text is its own. Then come a mark
// for each instance that gets a name, the number after that name, and a mark for each line that changes. A number of 0
// is the name alone. Last, the text of the two names of one line
typedef struct
{
    unsigned int places[REDDO2D_INSTANCES];
    unsigned char takes[REDDO2D_INSTANCES];
    unsigned int number[REDDO2D_INSTANCES];
    unsigned char lines[REDDO2D_INSTANCES];
    char own[REDDO2D_CHAIN_BYTES];
    char parent[REDDO2D_CHAIN_BYTES];
} GameRename;

// The sections and their count, then the count of the rows of the inspector. Last, 1 for each kind whose section
// hides its rows
typedef struct
{
    GameSection sections[R2D_GAME_SECTION_KINDS];
    unsigned int count;
    unsigned int rows;
    unsigned char closed[R2D_GAME_SECTION_KINDS];
} GameSections;

// The selected point, R2D_GAME_EDITOR_NONE for none. Then whether a press holds it, and whether its drag wrote the
// text. Last, the place of the press on the frame, and the own place of the point at the press in 16.16
typedef struct
{
    unsigned int selected;
    unsigned int held;
    unsigned int written;
    int pressed_x;
    int pressed_y;
    embed_i32 start_x;
    embed_i32 start_y;
} GameShape;

// the bounds of a value of the grid
typedef struct
{
    double least;
    double most;
} SnapBound;

// the state: the switches and the values, the last custom place and turn, and whether the grid has the size of the game
typedef struct
{
    R2dSceneSnap snap;
    double custom[3];
    int begun;
} GameSnap;

// the first words of the lines
#define STATE_TOOL "tool"
#define STATE_CAMERA "camera"
#define STATE_OPTIONS "options"
#define STATE_EYES "eyes"
#define STATE_ROW "row"
// The texts of the editor: the top of the tree and whether the editor found it. Then the serials of the last read, and
// the path of its refusal, empty where the play runs
typedef struct
{
    char root[PATH_MAX_LEN];
    unsigned int rooted;
    GameTextsSerials kept;
    char refused[PATH_MAX_LEN];
} GameTexts;

// a place past each place of a room, where the box of a group begins
#define GROUP_FAR 1.0e9
// the rows of an instance: its own, and that of the light that its object carries
#define GAME_TREE_INSTANCE_ROWS 2u
// The states of a row that a read keeps by the identity of the row. They are a closed arrow, a hand that is off, and an
// eye that is off. Then come an eye that was off before an isolation, the default parent, a selected instance, and an
// instance that the camera follows
#define GAME_TREE_CLOSED 0u
#define GAME_TREE_OFF 1u
#define GAME_TREE_HIDDEN 2u
#define GAME_TREE_BEFORE 3u
#define GAME_TREE_ADOPTS 4u
#define GAME_TREE_CHOSEN 5u
#define GAME_TREE_FOLLOWED 6u
// The tree: its rows and their count, and the places of the rows on show with theirs. Both are in the cell of `rows`,
// which has room for `room` of each. The place of the row of each instance is in that cell too. Then comes a byte for
// each layer, each light and each placement, for the draw of the Scene.
//
// Then comes the count of the instances. Then whether the rows show, which a refusal of the game takes away, and
// whether the cell is on the temporary tier.
//
// Then come the selection, and the counts of the layers and the lights. Last, whether an isolation runs, and whether
// the switch of the eyes shows each row
typedef struct
{
    R2dGameTreeRow *rows;
    unsigned int *seen;
    unsigned int *placed;
    unsigned char *hides;
    embed_word room;
    unsigned int count;
    unsigned int seen_count;
    unsigned int instances;
    unsigned int shows;
    unsigned int lifted;
    GameTreePick pick;
    unsigned int layers;
    unsigned int lights;
    unsigned int isolating;
    unsigned int opened;
} GameTree;

// the records, each through a pointer that cannot write
typedef struct
{
    const GameEditor *editor;
    const GameBatches *batches;
    const GameBodies *bodies;
    const GameCamera *camera;
    const unsigned char *camera_marks;
    const GameCopyBlock *clipboard;
    const unsigned int *copy_places;
    const unsigned char *copy_marks;
    const unsigned int *create_places;
    const unsigned char *parent_tops;
    const unsigned int *parent_places;
    const GameFrameCell *frame;
    const GameFrameCell *mean;
    const GameInspector *inspector;
    const Reddo2dGameKey *inspector_keys;
    const GameInspectorGroup *inspector_group;
    const Reddo2dGameKey *group_keys;
    const Reddo2dGameKey *others;
    const GameLayerRows *layer_rows;
    const GameLive *live;
    const GameNestOrder *order;
    const OrderGroup *groups;
    const unsigned int *goes;
    const GameNested *nested;
    const GameOptions *options;
    const GamePlay *play;
    const GameProfiler *profiler;
    const GameRegion *region;
    const GameRename *rename;
    const GameSections *sections;
    const GameShape *shape;
    const GameSnap *snap;
    const GameTexts *texts;
    const GameTool *tool;
    const GameToolGroup *tool_group;
    const GameTree *tree;
    const unsigned short *moved;
    const unsigned int *moved_count;
    const unsigned long long *named;
    const unsigned long long *named_before;
    const unsigned long long *objects;
    const unsigned int *line;
    const unsigned char *block_tops;
} GamePartState;

// the records, each through a pointer that can write
typedef struct
{
    GameEditor *editor;
    GameBatches *batches;
    GameBodies *bodies;
    GameCamera *camera;
    unsigned char *camera_marks;
    GameCopyBlock *clipboard;
    unsigned int *copy_places;
    unsigned char *copy_marks;
    unsigned int *create_places;
    unsigned char *parent_tops;
    unsigned int *parent_places;
    GameFrameCell *frame;
    GameFrameCell *mean;
    GameInspector *inspector;
    Reddo2dGameKey *inspector_keys;
    GameInspectorGroup *inspector_group;
    Reddo2dGameKey *group_keys;
    Reddo2dGameKey *others;
    GameLayerRows *layer_rows;
    GameLive *live;
    GameNestOrder *order;
    OrderGroup *groups;
    unsigned int *goes;
    GameNested *nested;
    GameOptions *options;
    GamePlay *play;
    GameProfiler *profiler;
    GameRegion *region;
    GameRename *rename;
    GameSections *sections;
    GameShape *shape;
    GameSnap *snap;
    GameTexts *texts;
    GameTool *tool;
    GameToolGroup *tool_group;
    GameTree *tree;
    unsigned short *moved;
    unsigned int *moved_count;
    unsigned long long *named;
    unsigned long long *named_before;
    unsigned long long *objects;
    unsigned int *line;
    unsigned char *block_tops;
} GamePartOwns;

// The state changes as jobs of the ring of the state machine. A module runs one with job_ring_run, and it runs whole
// before that call returns
typedef struct
{
    JobRing *ring;
    void (*followed)(void *context);
    void (*ended)(void *context);
    void (*stopped)(void *context);
    void (*camera_cleared)(void *context);
    void (*tree_read)(void *context);
    void (*owed)(void *context);
} GamePartJobs;

// the records of the state machine, for a call that uses them
typedef struct
{
    const GamePartState *state;
    const GamePartOwns *owns;
    const GamePartJobs *jobs;
} GamePart;

// the context of a callback: the records, and the context of the caller
typedef struct
{
    const GamePart *part;
    void *context;
} GamePartUse;

// the lens of the frame: that of the camera while the runner shows the Scene, and else that of the view of the world
GameLens game_editor_lens(const GamePart *part);
// the shapes of the selection as the game and the frame of the editor give them, for the view `key`
GameShapeCfg game_editor_shape(const GamePart *part, const char *key);
// The tools of the Scene on the selection, for the view `key`, with axes of `size` pixels
GameToolCfg game_editor_tool(const GamePart *part, const char *key, int size);
// the row of the selection in the Hierarchy
R2dGameTreeRow game_editor_picked(const GamePart *part);
// the selected point, the drag and the rows of the inspector gone, as each of them is part of the last selection
void game_editor_selection_ended(const GamePart *part);
// the room of the view across and down, 1 at least, as a room of none still makes a view of the scale 1
unsigned int game_editor_room(unsigned int pixels);
// the side `side` of the last view inside its margin, 1 at least
unsigned int game_editor_inside(const GamePart *part, unsigned int side);
// 1 where the runner shows the view of the editor already: that of the Scene where `scene` is 1, or that of the game
int game_editor_still(const GamePart *part, int scene);
// The place of the room from `x`, `y` on, `width` by `height`, on the frame. Each number is in 16.16 of the room
CompositorRect game_editor_framed(const GameLens *lens, long long x, long long y, long long width, long long height);
// 1 where no handle shows, as the light batches or the 2D profiler are open. Else 0
int game_editor_listed(const GamePart *part);
// 1 where the command `command` of Grid and Snap runs on the selected instance
int game_editor_snap_picks(unsigned int command);
// 1 where the Scene shows the gizmo of an instance, which those commands need
int game_editor_snaps(const GamePart *part);
// The parent and the siblings of the selected instance, for the command `name`. While the game plays, they have no game
// and thus no use. The rows are then those of the text and not those of the world
GameNestCfg game_editor_nest(const GamePart *part, const char *name);
// 1 where `name` is Rename
int game_editor_renames(const char *name);
// The copies of the selected instance, for the command `name`. While the game plays, they have no game
GameCopyCfg game_editor_copy(const GamePart *part, const char *name);
// 1 where `name` is that command
int game_editor_isolates(const char *name);
// the commands that place the selected instance, for the command `name`
GameAlignCfg game_editor_align(const GamePart *part, const char *name);
// 1 where `name` is the key `key`
int game_editor_key_is(const char *name, const char *key);
// 1 where the command `name` has a use for the instance `index` of the game of `runner`. A runner of EMBED_NULL has
// none
int game_align_offered(const GamePart *part, const GameAlignCfg *args);
// the batches opened, or closed where they are open. No row stays, and no lamp stays selected
void game_batch_turned(const GamePart *part, const GameBatchCfg *args);
// 1 where the batches are open, else 0
int game_batch_open(const GamePart *part, const GameBatchCfg *args);
// no row and no selected lamp. The batches stay open or closed
void game_batch_cleared(const GamePart *part, const GameBatchCfg *args);
// The rows of the last draw of `runner`, where the batches are open. The selected lamp stays while its row is a row of
// a lamp
void game_batch_read(const GamePart *part, const GameBatchCfg *args);
// The row `index` into `row_out`. 1, or 0 past the rows
int game_batch_row(const GamePart *part, const GameBatchCfg *args);
// The row `index` selected where it is a row of a lamp, and else no row. A press on the selected row selects none. 1
// where the selection changed
int game_batch_pressed(const GamePart *part, const GameBatchCfg *args);
// The rows, the selected row, its tiles and the count of its edges into `shown_out`, in place of those of the
// inspector. The tiles and the edges go onto the frame through `lens`. While the batches are not open, only the marks
// of a closed view go in
void game_batch_shown(const GamePart *part, const GameBatchCfg *args);
// no body kept
void game_body_cleared(const GamePart *part, const GameBodyCfg *args);
// The bodies of `world` kept, after each ragdoll takes the pose of its instance. A body past the table is not kept.
//
// Where `live` is 1, the world plays, and each ragdoll keeps its pose. The frame shows the share `share` of the way
// from the last step to the next, and each body goes there
void game_body_read(const GamePart *part, const GameBodyCfg *args);
// The body `index` into `body_out`, on the frame through the lens `lens`. 1, or 0 where no such body is kept
int game_body_body(const GamePart *part, const GameBodyCfg *args);
// the count of the bodies into `shown_out`
void game_body_shown(const GamePart *part, const GameBodyCfg *args);
// the camera with no place, as at the open of a game. The next look begins it
void game_camera_cleared(const GamePart *part, const GameCameraCfg *args);
// The camera looks at the room of `runner` for a Scene of `width` by `height` pixels. The view that the runner shows
// goes into `seen_out`, and the lens of its frame into `lens_out`. The first look puts the view of the game in the
// middle, at the largest whole scale that leaves `margin` pixels free on each side. A camera with a lock follows its
// instances
void game_camera_looked(const GamePart *part, const GameCameraCfg *args);
// The zoom of the last look refused by the game. The camera takes the next zoom toward 1, and that zoom is its limit
// until the open of another game. 1, or 0 where the zoom was 1 already
int game_camera_refused(const GamePart *part, const GameCameraCfg *args);
// The camera put at the place and the zoom of `place`, in the order of game_camera_place, inside the bounds of a
// camera. It then follows no instance
void game_camera_placed(const GamePart *part, const GameCameraCfg *args);
// 1 where `name` is one of the two commands, else 0
int game_camera_named(const GameCameraCfg *args);
// The command `name` run on the row `kind`, `index` of the Hierarchy. The first command puts the box round each
// selected instance in the middle, at the largest zoom that shows it in half of the Scene. For another row, the box is
// that of the row.
//
// The second command does this too, and the camera then follows the middle of those instances until that command comes
// again. An instance that does not live has no part in the box. 1, or 0 where `name` is no command of the camera
int game_camera_commanded(const GamePart *part, const GameCameraCfg *args);
// 1 where the command `name` has a use for `game` and its active instance `index`, REDDO2D_NONE for none. A paste
// needs a copy, and a paste as a child needs a selection too. 0 where `game` is EMBED_NULL.
//
// Each command but the pastes takes each top of the selection (r2d_game_picks_tops)
int game_copy_offered(const GamePart *part, const GameCopyCfg *args);
// The tops of `block` put below `parent`, after its last child. `keeps` is a COPY_* value
int game_copy_put(const GamePart *part, const GameCopyCfg *args, const GameCopyBlock *block, unsigned int parent,
                  unsigned int keeps);
// each top and the instances below it out of the text. The room is the selection after it
int game_copy_deleted(const GamePart *part, const GameCopyCfg *args);
// 1 where the command `name` has a use for `game` and its selected instance `selected`. A command of the menu
// Component adds to the object of that instance. 0 where `game` is EMBED_NULL
int game_create_offered(const GamePart *part, const GameCreateCfg *args);
// The command `name` written into the text of the view `key`. A new instance goes to `place_x`, `place_y`, in whole
// pixels of the room. Below the default parent `adopter` it has the same place in the room. An `adopter` of
// REDDO2D_NONE is no default parent.
//
// The kind of the row of the Hierarchy that the command makes goes into `kind_out`, and its index into `index_out`. The
// kind is R2D_GAME_EDITOR_NONE where the selection stays. 1 where the view took the text
int game_create_written(const GamePart *part, const GameCreateCfg *args);
// The tops of the selection marked, then the range of them that game_parent_ranged gives
int game_part_parent_ranged(const GamePart *part, GameCreateParentEntry *entry);
// the cell of the frame given back, with no frame left
void game_frame_cleared(const GamePart *part, const GameFrameCfg *args);
// The world of `runner` drawn into its view. The box of the tiles that it made then goes into the frame, with the texts
// of the game over it. A view of another size takes a new cell for the frame where its cell has no room for it. Each
// `shrink` by `shrink` pixels of the view then give one pixel of the frame. The view of an editor draws without what
// `hidden` hides, EMBED_NULL for nothing. 1, or 0 where the pool has no cell
int game_frame_drawn(const GamePart *part, const GameFrameCfg *args);
// the edit ended, and the field emptied
void game_inspector_edit_ended(const GamePart *part);
// 1 where an edit of the row `index` goes to each selected instance. The row is one of an instance, of its object or of
// its light, and the selection has more than one instance
int game_inspector_grouped(const GamePart *part, unsigned int index);
// The row `index` into `row`. The row of the Current Pixel Ratio takes the whole scale of the last frame. The value of
// a row that differs between the selected instances is a dash. 1, or 0 past the rows
int game_inspector_row(const GamePart *part, unsigned int index, R2dGameEditorRow *row);
// The rows of the selection of `game`, the row of the kind `kind` and the index `index` of the Hierarchy
// (game_editor.h). They come from the `length` bytes at `text`:
// - an instance has the rows of its line, of its object and of the light that the object carries.
// - a light has the rows of its line, whether an object carries it or not.
// - a layer of the map of the room `room` of `play_read` has its own rows (game_editor.h).
// - the room has the rows of the head, then the rows of each layer. Each blend style and scale that a line gives shows
//   its rows, and each other shows one row. The last row of the head is the Current Pixel Ratio.
// - more than one selected instance have the rows of the active one, `index`. The rows of the light show where each
//   object has one. An edit goes to each selected instance (game_editor.h).
// The rows of the line `point_line` at `point_at` come after those of an instance, where that line is not 0. An edit
// ends where its row no longer stands
void game_inspector_read(const GamePart *part, const GameInspectorCfg *args);
// the rows and the edit gone, as a close or a refusal of the game leaves them
void game_inspector_cleared(const GamePart *part, const GameInspectorCfg *args);
// The row of the key `key` in the line of the selected instance, R2D_GAME_EDITOR_NONE for none. The line of the
// instance has the first rows
unsigned int game_inspector_own_row(const GamePart *part, const char *key);
// The count of the rows, the edit and its field into `shown_out`. The Current Pixel Ratio takes the scale that
// `shown_out` has
void game_inspector_shown(const GamePart *part, const GameInspectorCfg *args);
// The last character of the field taken out. Each step back over a byte that follows the first byte of a character is
// a step of the decode of UTF-8
void game_inspector_erased(const GamePart *part);
// 1 where an edit goes to the instance `at` too: it is the instance of the rows, or with `grouped` a selected one
int game_inspector_takes(const GamePart *part, unsigned int at, int grouped);
// 1 where an instance that the edit goes to has a child in `game`
int game_inspector_parent(const GamePart *part, const Reddo2dGame *game, int grouped);
// The `field_length` bytes at `field` written over the key `word` in each line of the kind `kind` that the selection
// has, in the text of the view `key`. With `states`, the field is the state `active_self` that `active` gives, and it
// is empty for an instance whose object has that state.
//
// All of the lines are one step of the undo. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN where the text stays. It is
// REDDO2D_WORD_COUNT for an empty field of a value with no key, and REDDO2D_NO_CELL with no room for the lines
unsigned int game_inspector_group_entered(const GamePart *part, const GameInspectorGroupCfg *args);
// The rows of the layers of the map of the room `room` of `play_read`: the order of each layer and its
// REDDO2D_MAP_KEYS keys. Where `layer` is not REDDO2D_NONE, the rows are those of that layer alone.
// Each layer is a section of the inspector from its first row (game_editor.h). The text of the map comes from its
// view where one is open, else from the disk. A play with no map, or a text that does not read, leaves no rows. `first`
// is the row of the inspector of the first of them
void game_layer_rows_read(const GamePart *part, const GameLayerRowsCfg *args);
// the rows gone
void game_layer_rows_cleared(const GamePart *part, const GameLayerRowsCfg *args);
// the count of the rows
unsigned int game_layer_rows_count(const GamePart *part, const GameLayerRowsCfg *args);
// The row `index` into `row_out`. 1, or 0 past the rows
int game_layer_rows_row(const GamePart *part, const GameLayerRowsCfg *args);
// The `field_length` bytes of `field` written as the value of the row `index`, into the view of the map. The write
// opens the view where none is open. An empty field takes out a key that the file gives, and the layer takes its
// default. 1 where the view took the write, else 0
int game_layer_rows_entered(const GamePart *part, const GameLayerRowsCfg *args);
// the game of `runner` read as the editor begins it, EMBED_NULL where no game runs
void game_live_begun(const GamePart *part, const GameLiveCfg *args);
// the rows of the instances read again at their next use, as a step or a draw needs it
void game_live_owed(const GamePart *part, const GameLiveCfg *args);
// 1 where the game plays, and each write goes to its world. Else 0
int game_live_plays(const GamePart *part, const GameLiveCfg *args);
// The row of the world that has the instance of the placement `index`, REDDO2D_NONE where the world has it no more
unsigned int game_live_row(const GamePart *part, const GameLiveCfg *args);
// the lens of the view of the game at the last frame, between two steps, into `lens_out`
void game_live_lens(const GamePart *part, const GameLiveCfg *args);
// 1 where the row `row` of the placement `index` has a value of the world, else 0. The game must play, and the row of
// the object has no such value
int game_live_rows_lives(const GamePart *part, const GameLiveRowsCfg *args);
// The value of that row put over the value of its line in `row_out`. A row of an instance that the world has no more is
// empty, and it takes no edit
void game_live_rows_shown(const GamePart *part, const GameLiveRowsCfg *args);
// 1 where the tops for the instance `index` can go below `parent`, before its child `before`, and one of them gets a
// new place. With an `own` past GAME_NEST_OWN_NONE, each of them goes before or after its own siblings, and `parent`
// and `before` have no use
int game_nest_placeable(const GamePart *part, const GameNestCfg *args);
// The tops for the instance `index` of `game` put at that place in the text of the view `key`, in the order of their
// lines. A parent of REDDO2D_NONE is the room. A `before` of REDDO2D_NONE puts them after each other child.
//
// Each of them stays where it is in the room. A new parent with no area gives no way back, and then the values of the
// line stay. A parent with no name gets one. The new place of the instance `index` among the instances goes into
// `index_out`. 1 where the view took the text, as one step of the undo
int game_nest_written(const GamePart *part, const GameNestCfg *args);
// 1 where the command `name` has a use for the instance `index` of `game`. Those of a parent and of the siblings need a
// top with a parent (game_editor.h). Make Parent needs another selected instance that can go below that one. Clear
// Default Parent is for the default parent, and Set as Default Parent for each other one
int game_nest_offered(const GamePart *part, const GameNestCfg *args);
// The command `name` of the default parent run for the instance `index`. It changes the tree of the editor and writes
// no text. 1, or 0 where `name` is no such command or has no use
int game_nest_adopted(const GamePart *part, const GameNestCfg *args);
// The command `name` written for the instance `index`, as game_nest_written writes a place
int game_nest_commanded(const GamePart *part, const GameNestCfg *args);
// The drag `drag` of a row of the Hierarchy (game_editor.h) as an instance, a parent and a child before it, into
// `nest`. For a selected row, the instance of `nest` stays the active one. 1, or 0 where the row is not that of an
// instance or `nest` has no game
int game_nest_rowed(const GamePart *part, GameNestCfg *nest, const R2dGameNestCfg *drag);
// The Transforms and the states of the instances of `game` worked out, after each read of the game. A game of
// EMBED_NULL leaves none
void game_nested_read(const GamePart *part, const GameNestedCfg *args);
// the frames of the instances, from the world while the game plays
GameFrames game_frames_view(const GamePart *part);
// The Transform `frame` of the room as the values of the line of the instance `index`, into `local_out`. 1, or 0 where
// the parent of the instance has no area and gives no way back
int game_nested_local(const GamePart *part, const GameNestedCfg *args);
// the switch `at` turned round, inside the editor alone
void game_options_switched(const GamePart *part, const R2dSceneOptionsCfg *args);
// 1 where the row `row` of all rows is an instance
int game_picks_instance(const GamePart *part, unsigned int row);
// the first selected row made the active one, and the room at the top where the selection has none
void game_picks_first_activated(const GamePart *part);
// the row `row` of all rows put into the selection, or taken out of it
void game_picks_turned(const GamePart *part, unsigned int row);
// the row of the instance `index` among all rows, or REDDO2D_NONE
unsigned int game_part_picks_row(const GamePart *part, unsigned int index);
// the play started or ended. The world begins again with each of them, and a pause that is on stays on
void game_play_turned(const GamePart *part, unsigned int playing);
// The 2D profiler opened where `on` is 1, and else closed. The open starts a play where the game does not play. The
// close ends the play that the open started, and no other
void game_play_profiled(const GamePart *part, const GamePlayCfg *args);
// 1 where the game plays and can owe a step: no pause is on, or the world owes a step. Else 0
int game_play_moving(const GamePart *part, const GamePlayCfg *args);
// The count of the steps that the world of `runner` owes now. The time of a pause owes no step
unsigned int game_play_due(const GamePart *part, const GamePlayCfg *args);
// the state of the sounds of a play now, as audio.h names the states: a pause comes before Mute Audio
unsigned int game_play_sound(const GamePart *part, const GamePlayCfg *args);
// 1 where a play started or ended since the last call, and the world must begin again. Else 0
int game_play_again(const GamePart *part, const GamePlayCfg *args);
// the profiler opened, or closed where it is open. No frame stays, and no row stays selected
void game_profile_turned(const GamePart *part, const GameProfileCfg *args);
// 1 where the profiler is open, else 0
int game_profile_open(const GamePart *part, const GameProfileCfg *args);
// no frame and no selected row. The profiler stays open or closed
void game_profile_cleared(const GamePart *part, const GameProfileCfg *args);
// The profile of the next frame of `runner` begun at 0, before its first step. With the profiler closed and no Stats,
// none begins
void game_profile_begun(const GamePart *part, const GameProfileCfg *args);
// the frames kept for the Stats of the Game where `on` is 1, with the profiler open or not
void game_profile_counting(const GamePart *part, const GameProfileCfg *args);
// the profile of the frame that `runner` drew kept as the last frame, where a step began one
void game_profile_kept(const GamePart *part, const GameProfileCfg *args);
// the ring of the frames of the profiler
GameProfileRing game_profile_ring(const GamePart *part);
// the row of the chart: the selected row, else the time of the frame
unsigned int game_profile_charted(const GamePart *part);
// The row `index` into `row_out`: a time of the last frame and the greatest of the frames kept, or a count and its
// greatest. 1, or 0 past the rows
int game_profile_row(const GamePart *part, const GameProfileCfg *args);
// The row `index` selected, or no row where it is the selected row. 1 where the selection changed
int game_profile_pressed(const GamePart *part, const GameProfileCfg *args);
// The rows, the selected row, the count of the frames and the greatest value of the chart into `shown_out`, in place of
// those of the inspector. The chart is that of the selected row, else of the time of the frame. While the profiler is
// not open, only the marks of a closed view go in
void game_profile_shown(const GamePart *part, const GameProfileCfg *args);
// no rectangle, and no instance that waits
void game_region_cleared(const GamePart *part, const R2dGameRegionCfg *args);
// A rectangle begun at `x`, `y` of the frame, over the selection of that moment. With the way R2D_GAME_PICK_TURNED of
// `how`, an instance that it touches goes in or out. With each other way it goes in
void game_region_begun(const GamePart *part, const R2dGameRegionCfg *args);
// The instance `index` joined to the selection by `how` at the release of the press at `x`, `y`. A drag from there
// takes that back
void game_region_waits(const GamePart *part, const R2dGameRegionCfg *args);
// The press let go. 1 where the instance that waits joined the selection, else 0
int game_region_released(const GamePart *part, const R2dGameRegionCfg *args);
// the marks of the game of `runner` read, and the count of its instances
unsigned int game_region_marks(const GamePart *part, const R2dGameRegionCfg *args);
// The instance `index` of `game` renamed to `name` in the text of the view `key`, as one step of the undo. The answer
// is REDDO2D_READ, and an instance that has that name now keeps the text as it is. With `every`, each selected instance
// (game_editor.h) gets the name. No two names are alike, and thus each other one gets a `_` and a number after it, in
// the order of the lines.
//
// The answer is REDDO2D_TWICE where an instance that keeps its name has the new one. It is REDDO2D_TEXT_LONG where the
// number goes past the bound of a name, and REDDO2D_WORD_COUNT for an empty name. It is REDDO2D_NO_CELL where the pool
// has no cell, and REDDO2D_UNKNOWN where the view does not take the text
unsigned int game_rename_written(const GamePart *part, const GameRenameCfg *args);
// the sections of the inspector
GameSectionsView game_sections_view(const GamePart *part);
// The selected point taken back, and the drag let go
void game_shape_cleared(const GamePart *part, const GameShapeCfg *args);
// the drag let go, and the selected point kept
void game_shape_released(const GamePart *part, const GameShapeCfg *args);
// the place and the turn of the grid kept as the last custom ones, where they are not those of the room
void game_snap_kept(const GamePart *part);
// the grid back at its start, as at the open of a game. The next call of game_snap_begun sizes it
void game_snap_cleared(const GamePart *part, const GameSnapCfg *args);
// the grid sized by the game of `runner`, once after each open
void game_snap_begun(const GamePart *part, const GameSnapCfg *args);
// The grid moved to the place `from` where `parts` is not 0, and turned to `amount` degrees where `parts` is 0. That
// becomes the last custom place
void game_snap_carried(const GamePart *part, const GameSnapCfg *args);
// the grid back at the place 0, 0 of the room with no turn. Then the grid at its last custom place
void game_snap_world(const GamePart *part, const GameSnapCfg *args);
void game_snap_custom(const GamePart *part, const GameSnapCfg *args);
void game_state_read(const GamePart *part, const R2dSceneStateCfg *args);
// The top of the tree found from the view `key` of the game and the whole path `path` of the game. The serials kept
// before go. Where the key does not end the path, no file reads from a view
void game_texts_begun(const GamePart *part, const GameTextsCfg *args);
// the top of the tree of the texts, or EMBED_NULL where the editor did not find it
const char *game_texts_root(const GamePart *part);
// The serial of the view of each text file that `play_read` read kept. Where `path` is not EMBED_NULL, the play refused
// the file at `path`. Then the call keeps that path and the serial of its view alone
void game_texts_kept(const GamePart *part, const GameTextsCfg *args);
// 1 where the view of a file of the kept read is open with another serial, or closed since. Else 0. The call reads the
// files of `play_read`, or the file of the kept refusal
int game_texts_changed(const GamePart *part, const GameTextsCfg *args);
// the angle of the place `x`, `y` of the frame round the place of the gizmo, in degrees, counterclockwise
double game_tool_pointer(const GamePart *part, int x, int y);
// The instance turned round the middle of the gizmo to `value`, by the way of the pointer round it
unsigned int game_tool_spun(const GamePart *part, const GameToolCfg *args, double value[GAME_TOOL_VALUES]);
// the drag ended
void game_tool_released(const GamePart *part, const GameToolCfg *args);
// The new values of the line of the top `at`: those inside its parent that change from the press on, and those that the
// drag wrote. 1, or 0 where a parent with no area gives no way back
int game_group_edited(const void *given, unsigned int at, GameNestEdit *edit_out);
// The states of each instance kept for the read of a text with `count` instances. The instance `at` goes to the place
// `places[at]`, and to its own place where `places` is EMBED_NULL
void game_tree_states_moved(const GamePart *part, const unsigned int *places, unsigned int count);
// The rows on show listed again. A row under a closed row is not on show
void game_tree_seen_listed(const GamePart *part);
// 1 where each instance of `game` has the object of the instance at its place in the last text. A move of a line gives
// its place to another instance, and an instance with no name has only its object to show that. The call keeps the
// objects of `game` for the next read
int game_tree_objects_stay(const GamePart *part, const Reddo2dGame *game);
// The identity of each row, whether rows stand under it, and its states from the sorted rows `folds` of each state.
// Until here the identity of an instance with no name is its turn among those of its object, from 1. It is 0 for each
// other row.
//
// The answer is 1 where the states come from the places of the instances. With `written`, those are the places that a
// write of the editor gave. Else they are the places of the last text, and they count where its names stay and
// `s_moved_count` has the count of the instances
int game_tree_folds_put(const GamePart *part, const GameTreeFolds *folds, int written);
// The selected instances after the active row has its new place. Where `several` is 1, each one that the read kept
// stays. Else the active row is the selection alone, as its place and not its name keeps it
void game_tree_chosen_kept(const GamePart *part, int several);
// The rows of `play` for its room `room`. The room takes the name of its map. Where the game has no map, it takes the
// name in the statement `game`. `links` is as tree_instances_filled takes it
void game_tree_filled(const GamePart *part, const Reddo2dPlay *play, unsigned int room, unsigned int *links);
// the bytes of a cell with room for `room` rows, their places and their bytes for the draw
embed_word game_tree_bytes(const GamePart *part, embed_word room);
// `cell` made the cell of the tree, with room for `room` rows. The places of the rows on show come after the last row
void game_tree_cell_put(const GamePart *part, void *cell, embed_word room);
// The cell of the tree copied into `cell` and given back. The tree then reads `cell`
void game_tree_cell_moved(const GamePart *part, void *cell);
// the row of the instance `index`, or EMBED_NULL for none
const R2dGameTreeRow *game_tree_instance(const GamePart *part, unsigned int index);
// the arrow of each row over the active one opened
void game_tree_revealed(const GamePart *part);
// the rows of the tree and their count
GameTreeRows game_tree_rows(const GamePart *part);
// The row `row` of all rows, those of a closed arrow among them, or EMBED_NULL past the last one. It stays until the
// next read of the tree
const R2dGameTreeRow *game_tree_at(const GamePart *part, unsigned int row);
// The row `row` of all rows put into the selection where `chosen` is 1, or taken out of it where `chosen` is 0
void game_tree_chosen_put(const GamePart *part, unsigned int row, unsigned int chosen);
// the place among all rows of the active row
unsigned int game_tree_active(const GamePart *part);
// the row `row` of all rows made the active one. Each `chosen` stays as it is
void game_tree_activated(const GamePart *part, unsigned int row);
// The camera of the Scene follows each instance whose byte in `marks` is not 0, in place of the last
// ones. `marks` has a byte for each instance of the game. Each read of a text keeps the marks
void game_tree_followed(const GamePart *part, const unsigned char *marks);
// 1 where the camera follows the instance `index`, or 0
int game_tree_follows(const GamePart *part, unsigned int index);

// the row of the kind `kind` and the index `index` selected in the Hierarchy
void game_editor_chosen(const GamePart *part, unsigned int kind, unsigned int index);
// The rows of the inspector read for the selection and its selected point, from the `length` bytes at `text`
void game_editor_inspected(const GamePart *part, const char *text, unsigned long long length);
// the room selected
void game_editor_unselected(const GamePart *part);
// The Hierarchy read again where the world went into another room. A layer of the last room is no selection of the new
// one
void game_editor_room_followed(const GamePart *part);
// The open edit of a row ended with nothing written, as the key Escape ends it, and the drag let go
void game_editor_let_go(const GamePart *part);
void game_part_editor_profiled(const GamePart *part, const R2dGameEditorCfg *args);
int game_part_editor_profiling(const GamePart *part, const R2dGameEditorCfg *args);
int game_part_editor_pressed(const GamePart *part, const R2dGameEditorCfg *args);
// the editor on the new selection of the tree
void game_editor_selection_begun(const GamePart *part);
// a command of the menus GameObject and Component for the game and its selection. A new instance goes to the middle of
// the Scene. While the Scene has no camera, it goes to the middle of the view of the world
GameCreateCfg game_editor_create(const GamePart *part, const char *name);
// The answer `taken` of a write by a tool or a row. The world of a play that took it owes a frame
int game_editor_taken(const GamePart *part, int taken);
int game_part_scene_snap_run(const GamePart *part, const R2dSceneSnapCfg *args);
int game_part_scene_snap_grid(const GamePart *part, const R2dSceneSnapCfg *args);
int game_part_editor_commanded(const GamePart *part, const R2dGameEditorCfg *args);
int game_part_editor_barred(const GamePart *part, const R2dGameEditorCfg *args);
int game_part_editor_moved(const GamePart *part, const R2dGameEditorCfg *args);
void game_part_editor_released(const GamePart *part, const R2dGameEditorCfg *args);
void game_part_editor_eyed(const GamePart *part, const R2dGameEditorCfg *args);
void game_part_editor_isolated(const GamePart *part, const R2dGameEditorCfg *args);
int game_part_editor_keyed(const GamePart *part, const R2dGameEditorCfg *args);
// The command `name` run for the instance `index`, in the text of the view `key`. 1 where the text, the world or the
// camera changed
int game_align_commanded(const GamePart *part, const GameAlignCfg *args);
int game_part_editor_edge(const GamePart *part, const R2dGameEditorCfg *args);
int game_part_camera_place(const GamePart *part, const GameCameraCfg *args);
int game_part_camera_middle(const GamePart *part, const GameCameraCfg *args);
void game_part_editor_zoomed(const GamePart *part, const R2dGameEditorCfg *args);
// The command Copy run for those tops. It writes no text. 1, or 0 where `name` is another command, or where
// the lines pass the room of the clipboard
int game_copy_kept(const GamePart *part, const GameCopyCfg *args);
// The command `name` written into the text of the view `key`. The kind of the active row after it goes into `kind_out`,
// and its index into `index_out`. The selection is then each top of a paste or of a duplicate. 1 where the view took
// the text
int game_copy_written(const GamePart *part, const GameCopyCfg *args);
int game_part_editor_row(const GamePart *part, const WindowImageRowCfg *args);
// The handle `index` of the game of `runner` into `handle_out`, on the frame through the lens `lens`. An instance that
// the world has no more has a hidden handle. 1, or 0 where the game has no such instance
int game_handle_of(const GamePart *part, const GameHandleCfg *args);
// The handle nearest to `x`, `y` on the frame inside R2D_GAME_EDITOR_GRIP, or R2D_GAME_EDITOR_NONE. The last of two
// handles at one distance is the answer, as it draws over the first
unsigned int game_handle_nearest(const GamePart *part, const GameHandleCfg *args);
// The edit of the name of the active instance begun. It goes to that instance alone, where a press on the row of the
// name names each selected one. 1, or 0 where the selection is no instance
int game_inspector_renamed(const GamePart *part, const GameInspectorCfg *args);
int game_part_editor_row_pressed(const GamePart *part, const R2dGameEditorCfg *args);
int game_part_editor_typed(const GamePart *part, const R2dGameEditorCfg *args);
// The key `name` to the edit of the view `key`, as r2d_game_editor_keyed gives it. Where no edit is open, the answer
// gives R2D_GAME_EDITOR_PASSED
int game_inspector_keyed(const GamePart *part, const GameInspectorCfg *args);
// The state `active_self` of the active instance turned round, in the text of the view `key`, or in the world while the
// game plays. Each selected instance gets the new state. The key goes out of a line where the state is then that of the
// object. 1 where a state changed
int game_inspector_toggled(const GamePart *part, const GameInspectorCfg *args);
int game_part_live_written(const GamePart *part, const GameLiveCfg *args);
// The `field_length` bytes at `field` put into the world as the value of that row. The answer is REDDO2D_READ, or the
// reason why the value does not go in
unsigned int game_live_rows_entered(const GamePart *part, const GameLiveRowsCfg *args);
int game_part_nested_frame(const GamePart *part, const GameNestedCfg *args);
int game_part_nested_active(const GamePart *part, const GameNestedCfg *args);
int game_part_scene_options_on(const GamePart *part, const R2dSceneOptionsCfg *args);
int game_part_picks_joined(const GamePart *part, const R2dGamePicksCfg *args);
int game_part_picks_pressed(const GamePart *part, const R2dGamePicksCfg *args);
void game_part_picks_marked(const GamePart *part, const R2dGamePicksCfg *args);
int game_part_picks_given(const GamePart *part, const R2dGamePicksCfg *args);
unsigned int game_part_picks_count(const GamePart *part, const R2dGamePicksCfg *args);
int game_part_picks_has(const GamePart *part, const R2dGamePicksCfg *args);
void game_part_picks_tops(const GamePart *part, const R2dGamePicksCfg *args);
int game_part_picks_activated(const GamePart *part, const R2dGamePicksCfg *args);
int game_part_picks_offered(const GamePart *part, const R2dGamePicksCfg *args);
int game_part_picks_commanded(const GamePart *part, const R2dGamePicksCfg *args);
int game_part_editor_playing(const GamePart *part, const R2dGameEditorCfg *args);
// 1 where the game has the instance `index`, and the world has it still while the game plays. Else 0
int game_pose_lives(const GamePart *part, const GamePoseCfg *args);
int game_part_region_boxed(const GamePart *part, const R2dGameRegionCfg *args);
// The pointer at `x`, `y`, over the game of `runner` through the lens `lens`. 1 where a rectangle changed the
// selection, else 0
int game_region_moved(const GamePart *part, const R2dGameRegionCfg *args);
// the corners of r2d_game_region_outlined for the game of `runner` through the lens `lens`
int game_region_outline(const GamePart *part, const R2dGameRegionCfg *args);
void game_part_sections_cleared(const GamePart *part, const R2dGameSectionsCfg *args);
void game_part_sections_added(const GamePart *part, const R2dGameSectionsCfg *args);
void game_part_sections_ended(const GamePart *part, const R2dGameSectionsCfg *args);
void game_part_sections_turned(const GamePart *part, const R2dGameSectionsCfg *args);
int game_part_sections_shows(const GamePart *part, const R2dGameSectionsCfg *args);
// The selected point kept where the selection `selected` of `game` still has it. Else no point stays selected
void game_shape_read(const GamePart *part, const GameShapeCfg *args);
// The point `index` of the shapes of the selection `selected` of `game` into `point_out`, on the frame through the lens
// `lens`. 1, or 0 where the shapes have no such point
int game_shape_point(const GamePart *part, const GameShapeCfg *args);
// 1 where a point of the shapes of the selection is inside the grip of the place `x`, `y` of the frame, else 0
int game_shape_near(const GamePart *part, const GameShapeCfg *args);
// A press at `x`, `y` on the frame. A point inside R2D_GAME_EDITOR_GRIP takes the selection and the drag. Else an edge
// inside half the grip gives the view `key` a new point after the first point of the edge. 1 where the press took a
// point or an edge, and 0 where the press goes on to the handles
int game_shape_pressed(const GamePart *part, const GameShapeCfg *args);
// A move to `x`, `y` on the frame while a press holds a point. The view `key` takes its new place. 1 where the text
// changed, and 0 where no press holds a point or the place did not change
int game_shape_moved(const GamePart *part, const GameShapeCfg *args);
// The key `name`. Delete takes the line of the selected point out of the view `key`, where its shape keeps 3 points at
// least. The answer is one of R2D_GAME_EDITOR_PASSED, R2D_GAME_EDITOR_TAKEN and R2D_GAME_EDITOR_WRITTEN
int game_shape_keyed(const GamePart *part, const GameShapeCfg *args);
// the place of the line of the selected point in the text into `at_out`, and its line into `line_out`. 1, or 0 for none
int game_shape_line(const GamePart *part, const GameShapeCfg *args);
// the count of the points of the shapes and the selected point into `shown_out`
void game_shape_shown(const GamePart *part, const GameShapeCfg *args);
void game_part_scene_snap_read(const GamePart *part, const R2dSceneSnapCfg *args);
void game_part_scene_snap_switched(const GamePart *part, const R2dSceneSnapCfg *args);
void game_part_scene_snap_valued(const GamePart *part, const R2dSceneSnapCfg *args);
void game_state_written(const GamePart *part, const R2dSceneStateCfg *args);
unsigned int game_part_scene_tool_picked(const GamePart *part, const R2dSceneToolCfg *args);
int game_part_scene_tool_centered(const GamePart *part, const R2dSceneToolCfg *args);
int game_part_scene_tool_global(const GamePart *part, const R2dSceneToolCfg *args);
// The corners of the box of the instance `index` into `gizmo_out`, with each tool of the Scene. `boxed` is 0 where the
// instance has no box. 1, or 0 where the game has no such instance
int game_tool_box(const GamePart *part, const GameToolCfg *args);
// The gizmo of the instance `index` of the game of `runner` into `gizmo_out`, through the lens `lens`, with axes of
// `size` pixels. 1, or 0 where the game has no such instance
int game_tool_gizmo(const GamePart *part, const GameToolCfg *args);
// The part of that gizmo at `x`, `y` of the frame, R2D_SCENE_GRIP_NONE for none
unsigned int game_tool_grip(const GamePart *part, const GameToolCfg *args);
// The drag of the part `grip` of that gizmo begun by a press at `x`, `y`
void game_tool_taken(const GamePart *part, const GameToolCfg *args);
// The drag moved to `x`, `y`, from the values of the instance at the press. The corners of the box keep the shape of
// the sprite where `even` is 1. The drag goes by increments where `stepped` is 1. The first write of a drag begins a
// step of the undo in the view `key`, and each later write goes into that step. 1 where the text changed
int game_tool_moved(const GamePart *part, const GameToolCfg *args);
// The tops that a write for the instance of `args` takes, into `marks`. The answer is the count of them, or 0 where the
// one top is that instance itself
unsigned int game_group_marked(const GamePart *part, const GameToolCfg *args, unsigned char *marks);
// the change of the group put into the text or into the world. 1 where that changed
int game_group_put(const GamePart *part, const GameToolCfg *tool);
// The values `value` of the room written over the line of the instance `index` in the view `key`, with the drag `drag`
// of view.h. The line of an instance with a parent takes the values inside its parent. A parent with no area gives no
// way back, and then nothing goes in.
//
// `written` has a bit for each value that goes in. A key that the line does not have goes in at the end of the line,
// where its value is not that of the object. While the game plays, the values go to the instance in the world, and the
// text does not change. 1 where the text or the world changed
int game_tool_written(const GamePart *part, const GameToolCfg *args);
void game_part_tree_moved(const GamePart *part, const R2dGameTreeCfg *args);
void game_part_tree_lifted(const GamePart *part, const R2dGameTreeCfg *args);
void game_part_tree_placed(const GamePart *part, const R2dGameTreeCfg *args);
void game_part_tree_read(const GamePart *part, const R2dGameTreeCfg *args);
void game_part_tree_hidden(const GamePart *part, const R2dGameTreeCfg *args);
void game_part_tree_cleared(const GamePart *part, const R2dGameTreeCfg *args);
unsigned int game_part_tree_seen(const GamePart *part, const R2dGameTreeCfg *args);
int game_part_tree_row(const GamePart *part, const R2dGameTreeCfg *args);
void game_part_tree_turned(const GamePart *part, const R2dGameTreeCfg *args);
void game_part_tree_handed(const GamePart *part, const R2dGameTreeCfg *args);
void game_part_tree_eyed(const GamePart *part, const R2dGameTreeCfg *args);
int game_part_tree_isolated(const GamePart *part, const R2dGameTreeCfg *args);
void game_part_tree_opened(const GamePart *part, const R2dGameTreeCfg *args);
void game_part_tree_eyes(const GamePart *part, const R2dGameTreeCfg *args);
unsigned int game_part_tree_states(const GamePart *part, const R2dGameTreeCfg *args);
int game_part_tree_state(const GamePart *part, const R2dGameTreeCfg *args);
void game_part_tree_stated(const GamePart *part, const R2dGameTreeCfg *args);
int game_part_tree_hides(const GamePart *part, const R2dGameTreeCfg *args);
int game_part_tree_barred(const GamePart *part, const R2dGameTreeCfg *args);
int game_part_tree_unseen(const GamePart *part, const R2dGameTreeCfg *args);
void game_part_tree_adopted(const GamePart *part, const R2dGameTreeCfg *args);
unsigned int game_part_tree_adopter(const GamePart *part, const R2dGameTreeCfg *args);
void game_part_tree_chosen(const GamePart *part, const R2dGameTreeCfg *args);
void game_part_tree_picked(const GamePart *part, const R2dGameTreeCfg *args);
// the place among all rows of the row `at` of those on show, or REDDO2D_NONE past them
unsigned int game_tree_shown(const GamePart *part, unsigned int at);

#endif
