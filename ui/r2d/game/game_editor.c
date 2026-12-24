// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_editor.c: the editor of a .game (game_editor.h). One editor is open at a time, on the thread of the window. Its
// runner takes its cells from the owner of the editor, and a close gives each one back.
//
// The shape copies the game of the preview (ui/cli/src/preview/preview_game.c): the refusal, the scale and the draw.
// The read of the text copies the bake of r2d (ui/r2d/r2d.c): the serial of the text tells a change
#include "game_editor.h"
#include "../../../includes/arith/arith.h"
#include "../../../includes/command_line/command_line_base.h"
#include "../../../includes/command_line/command_line_base_calls.h"
#include "../../../includes/command_line/commands.h"
#include "../../../includes/compositor/compositor.h"
#include "../../../includes/compositor/compositor_internal.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/messages/messages.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/system_calls/query_internal.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "../console.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// 1 where `name` is one of the commands, whether it has a use now or not. Else 0
static int game_align_named(const GameAlignCfg *args);
// 1 where the command `name` has a use for the instance `index` of the game of `runner`. A runner of NULL has none
static int game_align_offered(const GameAlignCfg *args);
// The command `name` run for the instance `index`, in the text of the view `key`. 1 where the text, the world or the
// camera changed
static int game_align_commanded(const GameAlignCfg *args);

// 1 where `name` is one of the commands, whether it has a use now or not. Else 0
static int game_copy_named(const GameCopyCfg *args);
// 1 where the command `name` has a use for `game` and its active instance `index`, REDDO2D_NONE for none. A paste
// needs a copy, and a paste as a child needs a selection too. 0 where `game` is NULL.
//
// Each command but the pastes takes each top of the selection (r2d_game_picks_tops)
static int game_copy_offered(const GameCopyCfg *args);
// The command Copy run for those tops. It writes no text. 1, or 0 where `name` is another command, or where
// the lines pass the room of the clipboard
static int game_copy_kept(const GameCopyCfg *args);
// The command `name` written into the text of the view `key`. The kind of the active row after it goes into `kind_out`,
// and its index into `index_out`. The selection is then each top of a paste or of a duplicate. 1 where the view took
// the text
static int game_copy_written(const GameCopyCfg *args);

// The tops for the instance `index` of `game` (r2d_game_picks_tops) and each instance below them in the text of the
// view `key` read into `block_out`. 1, or 0 where the lines pass the room of a block or the text has other lines there.
// The block is then empty
static int game_copy_block_read(const GameCopyBlockCfg *args);
// A name for each line of `block` into `names_out`, REDDO2D_CHAIN_BYTES each, empty where the line has none. A name
// that no instance of `game` has stays. Another gets the number past the greatest one of its name, after a `_`.
//
// `taken` is a name that the same write gives to an instance of `game`, or NULL. It counts as a name of the game. 1, or
// 0 where a name passes its bound or the pool has no cell
static int game_copy_block_named(const GameCopyBlockCfg *args);

// 1 where `name` is one of the commands, whether it has a use now or not. Else 0
static int game_create_named(const GameCreateCfg *args);
// 1 where the command `name` has a use for `game` and its selected instance `selected`. A command of the menu
// Component adds to the object of that instance. 0 where `game` is NULL
static int game_create_offered(const GameCreateCfg *args);
// The command `name` written into the text of the view `key`. A new instance goes to `place_x`, `place_y`, in whole
// pixels of the room. Below the default parent `adopter` it has the same place in the room. An `adopter` of
// REDDO2D_NONE is no default parent.
//
// The kind of the row of the Hierarchy that the command makes goes into `kind_out`, and its index into `index_out`. The
// kind is R2D_GAME_EDITOR_NONE where the selection stays. 1 where the view took the text
static int game_create_written(const GameCreateCfg *args);

// 1 where the tops for the instance `index` of `game` have one parent, or none of them has one. Else 0
static int game_create_parent_offered(const GameCreateParentCfg *args);
// The new parent written into the text of the view `key`, with the name `object` for its object. The place of its
// instance among the instances goes into `index_out`. 1 where the view took the text, as one step of the undo
static int game_create_parent_written(const GameCreateParentCfg *args);

// The world of `runner` drawn into its view. The box of the tiles that it made then goes into the frame, with the texts
// of the game over it. A view of another size takes a new cell for the frame where its cell has no room for it. Each
// `shrink` by `shrink` pixels of the view then give one pixel of the frame. The view of an editor draws without what
// `hidden` hides, NULL for nothing. 1, or 0 where the pool has no cell
static int game_frame_drawn(const GameFrameCfg *args);
// the cell of the frame given back, with no frame left
static void game_frame_cleared(const GameFrameCfg *args);

// The selected instances of `game` read, where the instance `index` is the active one. The call compares the lines of
// their objects and of their lights in the `length` bytes at `text`. An `index` of REDDO2D_NONE leaves no group
static void game_inspector_group_read(const GameInspectorGroupCfg *args);
// 1 where the selection has more than one instance, else 0
static int game_inspector_group_several(const GameInspectorGroupCfg *args);
// 1 where the instance `index` is one of them, else 0
static int game_inspector_group_has(const GameInspectorGroupCfg *args);
// 1 where each selected instance has a line of the kind `kind`, else 0
static int game_inspector_group_shares(const GameInspectorGroupCfg *args);
// 1 where the value of the key `word` of the kind `kind` differs between the selected instances, else 0. The values of
// an instance count as the game reads them. The values of an object and of a light count as their lines write them.
// `index` is the active instance
static int game_inspector_group_mixed(const GameInspectorGroupCfg *args);
// The `field_length` bytes at `field` written over the key `word` in each line of the kind `kind` that the selection
// has, in the text of the view `key`. With `states`, the field is the state `active_self` that `active` gives, and it
// is empty for an instance whose object has that state.
//
// All of the lines are one step of the undo. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN where the text stays. It is
// REDDO2D_WORD_COUNT for an empty field of a value with no key, and REDDO2D_NO_CELL with no room for the lines
static unsigned int game_inspector_group_entered(const GameInspectorGroupCfg *args);

// The place after the last word of a line, whose words are the `count` keys at `keys` of the `length` bytes at `text`.
// It is the place `at` of the line where the line gives none
static unsigned int game_inspector_last(const GameInspectorWriteCfg *args);
// The places of the key `word` of `keys` into `row_out`, for the line at `at` of `text` whose last word ends at `end`.
// The key and its marks go into `shown` of that row, and no value does
static void game_inspector_placed(const GameInspectorWriteCfg *args);
// The text that an edit of the row `row` puts into its line, onto `put`. The line begins at `line`. The bytes of the
// line that the text replaces go from `from_out` to `to_out`, from the start of the line.
//
// A value that the line gives takes the field, and an empty field takes out its key and the gap before it. A value that
// the line does not give goes after the last word of the line. The row of a head statement that no line gives writes a
// new line there. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN where the line keeps its text. It is
// REDDO2D_WORD_COUNT for an empty field of a value with no key
static unsigned int game_inspector_span(const GameInspectorWriteCfg *args);
// The field written over the row `row` in the text of the view `key` as one replace. The answers are those of
// game_inspector_span, and REDDO2D_UNKNOWN too where the view does not take the text
static unsigned int game_inspector_entered(const GameInspectorWriteCfg *args);

// The rows of the layers of the map of the room `room` of `play_read`: the order of each layer and its
// REDDO2D_MAP_KEYS keys. Where `layer` is not REDDO2D_NONE, the rows are those of that layer alone.
// Each layer is a section of the inspector from its first row (game_editor.h). The text of the map comes from its
// view where one is open, else from the disk. A play with no map, or a text that does not read, leaves no rows. `first`
// is the row of the inspector of the first of them
static void game_layer_rows_read(const GameLayerRowsCfg *args);
// the rows gone
static void game_layer_rows_cleared(const GameLayerRowsCfg *args);
// the count of the rows
static unsigned int game_layer_rows_count(const GameLayerRowsCfg *args);
// The row `index` into `row_out`. 1, or 0 past the rows
static int game_layer_rows_row(const GameLayerRowsCfg *args);
// The `field_length` bytes of `field` written as the value of the row `index`, into the view of the map. The write
// opens the view where none is open. An empty field takes out a key that the file gives, and the layer takes its
// default. 1 where the view took the write, else 0
static int game_layer_rows_entered(const GameLayerRowsCfg *args);

// the batches opened, or closed where they are open. No row stays, and no lamp stays selected
static void game_batch_turned(const GameBatchCfg *args);
// 1 where the batches are open, else 0
static int game_batch_open(const GameBatchCfg *args);
// no row and no selected lamp. The batches stay open or closed
static void game_batch_cleared(const GameBatchCfg *args);
// The rows of the last draw of `runner`, where the batches are open. The selected lamp stays while its row is a row of
// a lamp
static void game_batch_read(const GameBatchCfg *args);
// The row `index` into `row_out`. 1, or 0 past the rows
static int game_batch_row(const GameBatchCfg *args);
// The row `index` selected where it is a row of a lamp, and else no row. A press on the selected row selects none. 1
// where the selection changed
static int game_batch_pressed(const GameBatchCfg *args);
// The rows, the selected row, its tiles and the count of its edges into `shown_out`, in place of those of the
// inspector. The tiles and the edges go onto the frame through `lens`. While the batches are not open, only the marks
// of a closed view go in
static void game_batch_shown(const GameBatchCfg *args);

// no body kept
static void game_body_cleared(const GameBodyCfg *args);
// The bodies of `world` kept, after each ragdoll takes the pose of its instance. A body past the table is not kept.
//
// Where `live` is 1, the world plays, and each ragdoll keeps its pose. The frame shows the share `share` of the way
// from the last step to the next, and each body goes there
static void game_body_read(const GameBodyCfg *args);
// The body `index` into `body_out`, on the frame through the lens `lens`. 1, or 0 where no such body is kept
static int game_body_body(const GameBodyCfg *args);
// the count of the bodies into `shown_out`
static void game_body_shown(const GameBodyCfg *args);

// the camera with no place, as at the open of a game. The next look begins it
static void game_camera_cleared(const GameCameraCfg *args);
// The camera looks at the room of `runner` for a Scene of `width` by `height` pixels. The view that the runner shows
// goes into `seen_out`, and the lens of its frame into `lens_out`. The first look puts the view of the game in the
// middle, at the largest whole scale that leaves `margin` pixels free on each side. A camera with a lock follows its
// instances
static void game_camera_looked(const GameCameraCfg *args);
// The zoom of the last look refused by the game. The camera takes the next zoom toward 1, and that zoom is its limit
// until the open of another game. 1, or 0 where the zoom was 1 already
static int game_camera_refused(const GameCameraCfg *args);
// The camera put at the place and the zoom of `place`, in the order of game_camera_place, inside the bounds of a
// camera. It then follows no instance
static void game_camera_placed(const GameCameraCfg *args);
// 1 where `name` is one of the two commands, else 0
static int game_camera_named(const GameCameraCfg *args);
// The command `name` run on the row `kind`, `index` of the Hierarchy. The first command puts the box round each
// selected instance in the middle, at the largest zoom that shows it in half of the Scene. For another row, the box is
// that of the row.
//
// The second command does this too, and the camera then follows the middle of those instances until that command comes
// again. An instance that does not live has no part in the box. 1, or 0 where `name` is no command of the camera
static int game_camera_commanded(const GameCameraCfg *args);

// The handle `index` of the game of `runner` into `handle_out`, on the frame through the lens `lens`. An instance that
// the world has no more has a hidden handle. 1, or 0 where the game has no such instance
static int game_handle_of(const GameHandleCfg *args);
// The handle nearest to `x`, `y` on the frame inside R2D_GAME_EDITOR_GRIP, or R2D_GAME_EDITOR_NONE. The last of two
// handles at one distance is the answer, as it draws over the first
static unsigned int game_handle_nearest(const GameHandleCfg *args);

// the game of `runner` read as the editor begins it, NULL where no game runs
static void game_live_begun(const GameLiveCfg *args);
// the rows of the instances read again at their next use, as a step or a draw needs it
static void game_live_owed(const GameLiveCfg *args);
// 1 where the game plays, and each write goes to its world. Else 0
static int game_live_plays(const GameLiveCfg *args);
// The row of the world that has the instance of the placement `index`, REDDO2D_NONE where the world has it no more
static unsigned int game_live_row(const GameLiveCfg *args);
// The placement `index` into `placement_out`. While the game plays, its place, its scales, its turn and its other
// values are those of its instance. They are inside its parent, as those of the line are. 1, or 0 where the game has
// no such placement or the world has its instance no more
static int game_live_placement(const GameLiveCfg *args);
// The Transform in the room of the instance of the placement `index` into `frame_out`, while the game plays. Its place
// is that of the last frame, between two steps. 1, or 0 where the world has the instance no more
static int game_live_frame(const GameLiveCfg *args);
// 1 where the world has the instance of the placement `index`, and it and each instance above it are active, else 0
static int game_live_active(const GameLiveCfg *args);
// the lens of the view of the game at the last frame, between two steps, into `lens_out`
static void game_live_lens(const GameLiveCfg *args);

// 1 where the row `row` of the placement `index` has a value of the world, else 0. The game must play, and the row of
// the object has no such value
static int game_live_rows_lives(const GameLiveRowsCfg *args);
// The value of that row put over the value of its line in `row_out`. A row of an instance that the world has no more is
// empty, and it takes no edit
static void game_live_rows_shown(const GameLiveRowsCfg *args);
// The `field_length` bytes at `field` put into the world as the value of that row. The answer is REDDO2D_READ, or the
// reason why the value does not go in
static unsigned int game_live_rows_entered(const GameLiveRowsCfg *args);

// 1 where `name` is a command of a parent or of the siblings, whether it has a use now or not. Else 0
static int game_nest_named(const GameNestCfg *args);
// 1 where the command `name` has a use for the instance `index` of `game`. Those of a parent and of the siblings need a
// top with a parent (game_editor.h). Make Parent needs another selected instance that can go below that one. Clear
// Default Parent is for the default parent, and Set as Default Parent for each other one
static int game_nest_offered(const GameNestCfg *args);
// The command `name` written for the instance `index`, as game_nest_written writes a place
static int game_nest_commanded(const GameNestCfg *args);
// The command `name` of the default parent run for the instance `index`. It changes the tree of the editor and writes
// no text. 1, or 0 where `name` is no such command or has no use
static int game_nest_adopted(const GameNestCfg *args);
// 1 where the tops for the instance `index` can go below `parent`, before its child `before`, and one of them gets a
// new place. With an `own` past GAME_NEST_OWN_NONE, each of them goes before or after its own siblings, and `parent`
// and `before` have no use
static int game_nest_placeable(const GameNestCfg *args);
// The tops for the instance `index` of `game` put at that place in the text of the view `key`, in the order of their
// lines. A parent of REDDO2D_NONE is the room. A `before` of REDDO2D_NONE puts them after each other child.
//
// Each of them stays where it is in the room. A new parent with no area gives no way back, and then the values of the
// line stay. A parent with no name gets one. The new place of the instance `index` among the instances goes into
// `index_out`. 1 where the view took the text, as one step of the undo
static int game_nest_written(const GameNestCfg *args);

// The drag `drag` of a row of the Hierarchy (game_editor.h) as an instance, a parent and a child before it, into
// `nest`. For a selected row, the instance of `nest` stays the active one. 1, or 0 where the row is not that of an
// instance or `nest` has no game
static int game_nest_rowed(GameNestCfg *nest, const R2dGameNestCfg *drag);

// The tops of the write marked: those of the selection where the instance `index` is part of it, and else that instance
// alone. With `nested`, an instance with no parent is no top. With `heads`, the instance `index` is the new parent: it
// is no top, and neither is a child that it has. The answer is the count of the tops
static unsigned int game_nest_marked(const GameNestCfg *args);
// The first child of `parent` from the place `at` on that no top takes with it, REDDO2D_NONE for none. The tops are
// those of the last call of game_nest_marked
static unsigned int game_nest_child(const GameNestCfg *args, unsigned int at);
// The order of the write for the marked tops. It is NULL where a top would go below itself, or where no line moves. The
// order stays until the next call
static const GameNestOrder *game_nest_ordered(const GameNestCfg *args);

// The Transforms and the states of the instances of `game` worked out, after each read of the game. A game of NULL
// leaves none
static void game_nested_read(const GameNestedCfg *args);
// The Transform `frame` of the room as the values of the line of the instance `index`, into `local_out`. 1, or 0 where
// the parent of the instance has no area and gives no way back
static int game_nested_local(const GameNestedCfg *args);
// The Transform `frame` of the room inside the instance `index` into `local_out`. An index of REDDO2D_NONE is the room.
// 1, or 0 where that instance has no area
static int game_nested_inside(const GameNestedCfg *args);

// the switch `at` turned round, inside the editor alone
static void game_options_switched(const R2dSceneOptionsCfg *args);

// the matrix of the Transform `frame` of the room into `place_out`, from its scales, its turn and its skew
static void game_place_of(const GamePlaceCfg *args);
// the own place `own_x`, `own_y` in 16.16 as the way from the origin of the instance `place` into `way_out`, in 16.16
static void game_place_out(const GamePlaceCfg *args);
// The way `x`, `y` in pixels of the window as the way of the own place of the instance `place` into `pixels_out`. An
// instance with a scale of 0 has no way back, and the way is then 0, 0
static void game_place_back(const GamePlaceCfg *args);

// The 2D profiler opened where `on` is 1, and else closed. The open starts a play where the game does not play. The
// close ends the play that the open started, and no other
static void game_play_profiled(const GamePlayCfg *args);
// 1 where the game plays and can owe a step: no pause is on, or the world owes a step. Else 0
static int game_play_moving(const GamePlayCfg *args);
// The count of the steps that the world of `runner` owes now. The time of a pause owes no step
static unsigned int game_play_due(const GamePlayCfg *args);
// 1 where a play started or ended since the last call, and the world must begin again. Else 0
static int game_play_again(const GamePlayCfg *args);
// the state of the sounds of a play now, as audio.h names the states: a pause comes before Mute Audio
static unsigned int game_play_sound(const GamePlayCfg *args);

// 1 where the game has the instance `index`, and the world has it still while the game plays. Else 0
static int game_pose_lives(const GamePoseCfg *args);
// The pose of the instance `index` of the game of `runner` into `pose_out`. Its gizmo is at the middle of its sprite
// where `center` is 1, and at its place where that is 0. 1, or 0 where game_pose_lives gives 0
static int game_pose_read(const GamePoseCfg *args);

// the cosines and the sines of `pose` worked out from its turn and its skew
static void game_pose_turning(GamePose *pose);
// the corner `corner` of the box of `pose` in pixels of the room into `out`, round from the top left
static void game_pose_corner(const GamePose *pose, unsigned int corner, double out[2]);

// the way `x`, `y` turned by the cosine and the sine of `pose` into `out`
static void game_pose_turned(const GamePose *pose, double x, double y, double out[2]);
// the way `x`, `y` turned back into `out`
static void game_pose_back(const GamePose *pose, double x, double y, double out[2]);
// The way `x`, `y` along the own axes of `pose` as a way of the room into `out`. The way down has the skew of the
// instance
static void game_pose_skewed(const GamePose *pose, double x, double y, double out[2]);
// the own place `x`, `y` of the sprite of `pose` as the way from its place in the room into `out`
static void game_pose_out(const GamePose *pose, double x, double y, double out[2]);
// The way `x`, `y` of the room into `out`, as a way along each own axis of `pose`. An instance whose two axes go along
// one line has no such way, and `out` is then 0, 0
static void game_pose_in(const GamePose *pose, double x, double y, double out[2]);

// the profiler opened, or closed where it is open. No frame stays, and no row stays selected
static void game_profile_turned(const GameProfileCfg *args);
// 1 where the profiler is open, else 0
static int game_profile_open(const GameProfileCfg *args);
// no frame and no selected row. The profiler stays open or closed
static void game_profile_cleared(const GameProfileCfg *args);
// The profile of the next frame of `runner` begun at 0, before its first step. With the profiler closed and no Stats,
// none begins
static void game_profile_begun(const GameProfileCfg *args);
// the frames kept for the Stats of the Game where `on` is 1, with the profiler open or not
static void game_profile_counting(const GameProfileCfg *args);
// the profile of the frame that `runner` drew kept as the last frame, where a step began one
static void game_profile_kept(const GameProfileCfg *args);
// The row `index` into `row_out`: a time of the last frame and the greatest of the frames kept, or a count and its
// greatest. 1, or 0 past the rows
static int game_profile_row(const GameProfileCfg *args);
// The row `index` selected, or no row where it is the selected row. 1 where the selection changed
static int game_profile_pressed(const GameProfileCfg *args);
// The rows, the selected row, the count of the frames and the greatest value of the chart into `shown_out`, in place of
// those of the inspector. The chart is that of the selected row, else of the time of the frame. While the profiler is
// not open, only the marks of a closed view go in
static void game_profile_shown(const GameProfileCfg *args);

// A rectangle begun at `x`, `y` of the frame, over the selection of that moment. With the way R2D_GAME_PICK_TURNED of
// `how`, an instance that it touches goes in or out. With each other way it goes in
static void game_region_begun(const R2dGameRegionCfg *args);
// The instance `index` joined to the selection by `how` at the release of the press at `x`, `y`. A drag from there
// takes that back
static void game_region_waits(const R2dGameRegionCfg *args);
// The pointer at `x`, `y`, over the game of `runner` through the lens `lens`. 1 where a rectangle changed the
// selection, else 0
static int game_region_moved(const R2dGameRegionCfg *args);
// The press let go. 1 where the instance that waits joined the selection, else 0
static int game_region_released(const R2dGameRegionCfg *args);
// no rectangle, and no instance that waits
static void game_region_cleared(const R2dGameRegionCfg *args);
// the marks of the game of `runner` read, and the count of its instances
static unsigned int game_region_marks(const R2dGameRegionCfg *args);
// the corners of r2d_game_region_outlined for the game of `runner` through the lens `lens`
static int game_region_outline(const R2dGameRegionCfg *args);

// The instance `index` of `game` renamed to `name` in the text of the view `key`, as one step of the undo. The answer
// is REDDO2D_READ, and an instance that has that name now keeps the text as it is. With `every`, each selected instance
// (game_editor.h) gets the name. No two names are alike, and thus each other one gets a `_` and a number after it, in
// the order of the lines.
//
// The answer is REDDO2D_TWICE where an instance that keeps its name has the new one. It is REDDO2D_TEXT_LONG where the
// number goes past the bound of a name, and REDDO2D_WORD_COUNT for an empty name. It is REDDO2D_NO_CELL where the pool
// has no cell, and REDDO2D_UNKNOWN where the view does not take the text
static unsigned int game_rename_written(const GameRenameCfg *args);

// `each` run with `context` over the text of the view `key`, which lays `replace`. Then the replace sent to that view
// with the drag `drag` of view.h. 1 where the view took a change
static int game_replace_sent(const GameReplaceCfg *args);

// The selected point taken back, and the drag let go
static void game_shape_cleared(const GameShapeCfg *args);
// The selected point kept where the selection `selected` of `game` still has it. Else no point stays selected
static void game_shape_read(const GameShapeCfg *args);
// The point `index` of the shapes of the selection `selected` of `game` into `point_out`, on the frame through the lens
// `lens`. 1, or 0 where the shapes have no such point
static int game_shape_point(const GameShapeCfg *args);
// 1 where a point of the shapes of the selection is inside the grip of the place `x`, `y` of the frame, else 0
static int game_shape_near(const GameShapeCfg *args);
// A press at `x`, `y` on the frame. A point inside R2D_GAME_EDITOR_GRIP takes the selection and the drag. Else an edge
// inside half the grip gives the view `key` a new point after the first point of the edge. 1 where the press took a
// point or an edge, and 0 where the press goes on to the handles
static int game_shape_pressed(const GameShapeCfg *args);
// A move to `x`, `y` on the frame while a press holds a point. The view `key` takes its new place. 1 where the text
// changed, and 0 where no press holds a point or the place did not change
static int game_shape_moved(const GameShapeCfg *args);
// the drag let go, and the selected point kept
static void game_shape_released(const GameShapeCfg *args);
// The key `name`. Delete takes the line of the selected point out of the view `key`, where its shape keeps 3 points at
// least. The answer is one of R2D_GAME_EDITOR_PASSED, R2D_GAME_EDITOR_TAKEN and R2D_GAME_EDITOR_WRITTEN
static int game_shape_keyed(const GameShapeCfg *args);
// the place of the line of the selected point in the text into `at_out`, and its line into `line_out`. 1, or 0 for none
static int game_shape_line(const GameShapeCfg *args);
// the count of the points of the shapes and the selected point into `shown_out`
static void game_shape_shown(const GameShapeCfg *args);
// The place `place_x`, `place_y` in whole pixels of the game, moved by `x`, `y` pixels of the frame through the lens
// `lens`. The new place goes over the third and the fourth word of the line `line` at `at` of the view `key`, with
// the drag `drag` of view.h. 1 where the view took a change
static int game_shape_placed(const GameShapeCfg *args);
// A new line after the line `line` at `at` of the view `key`, with the first two words of that line. Its place is
// `place_x`, `place_y` moved by `x`, `y` pixels of the frame through the lens `lens`. 1 where the view took it
static int game_shape_added(const GameShapeCfg *args);
// the line `line` at `at` taken out of the view `key`, with one end of a line. 1 where the view took it
static int game_shape_cut(const GameShapeCfg *args);

// the grid back at its start, as at the open of a game. The next call of game_snap_begun sizes it
static void game_snap_cleared(const GameSnapCfg *args);
// the grid sized by the game of `runner`, once after each open
static void game_snap_begun(const GameSnapCfg *args);
// The place of the command `name` in the table of the commands, R2D_SNAP_COMMANDS for none
static unsigned int game_snap_command(const GameSnapCfg *args);
// The way `way` of the gizmo from `from`, in pixels of the room, put on the grid or on the increments. `axis` is the
// direction of the axis across, and `parts` has a bit for each axis that the drag moves. `aligned` is 1 where the axes
// go along the room, and `stepped` is 1 for the increments of Control. 1 where a snap is on
static int game_snap_moved(const GameSnapCfg *args);
// The turn `amount` in degrees on the increments of Rotate, and the factor `amount` on those of Scale. Each comes back
// as it is where its switch is off and `stepped` is 0
static double game_snap_turn(const GameSnapCfg *args);
static double game_snap_scale(const GameSnapCfg *args);
// The place `from` of the room moved to the nearest crossing of the grid into `way`, on each axis of `parts`
static void game_snap_pushed(const GameSnapCfg *args);
// The grid moved to the place `from` where `parts` is not 0, and turned to `amount` degrees where `parts` is 0. That
// becomes the last custom place
static void game_snap_carried(const GameSnapCfg *args);
// the grid back at the place 0, 0 of the room with no turn. Then the grid at its last custom place
static void game_snap_world(const GameSnapCfg *args);
static void game_snap_custom(const GameSnapCfg *args);

// the three calls inside the editor alone, for a tree that shows its rows
static unsigned long long game_state_room(const R2dSceneStateCfg *args);
static void game_state_written(const R2dSceneStateCfg *args);
static void game_state_read(const R2dSceneStateCfg *args);

// The top of the tree found from the view `key` of the game and the whole path `path` of the game. The serials kept
// before go. Where the key does not end the path, no file reads from a view
static void game_texts_begun(const GameTextsCfg *args);
// The text of the view of the file at the whole path `path` given to `each` with `context`, as Reddo2dOpenTexts gives
// it. The answer is 1, or 0 where no view of the file is open
static int game_texts_each(const char *path, void (*each)(const EachTextLengthCfg *args), void *context);
// The serial of the view of each text file that `play_read` read kept. Where `path` is not NULL, the play refused the
// file at `path`. Then the call keeps that path and the serial of its view alone
static void game_texts_kept(const GameTextsCfg *args);
// 1 where the view of a file of the kept read is open with another serial, or closed since. Else 0. The call reads the
// files of `play_read`, or the file of the kept refusal
static int game_texts_changed(const GameTextsCfg *args);
// The key of the view of the file at the whole path `path` into `key_out`, sized for GAME_TEXTS_KEY_BYTES. 1, or 0
// where the tree holds no such path
static int game_texts_key(const GameTextsCfg *args);
// The view of the file at the whole path `path` opened where none is open, and its key into `key_out`, sized for
// GAME_TEXTS_KEY_BYTES. The view on display before the open stays on display. 1, or 0 where the tree holds no such
// path or the window refuses the file
static int game_texts_opened(const GameTextsCfg *args);

// The gizmo of the instance `index` of the game of `runner` into `gizmo_out`, through the lens `lens`, with axes of
// `size` pixels. 1, or 0 where the game has no such instance
static int game_tool_gizmo(const GameToolCfg *args);
// The corners of the box of the instance `index` into `gizmo_out`, with each tool of the Scene. `boxed` is 0 where the
// instance has no box. 1, or 0 where the game has no such instance
static int game_tool_box(const GameToolCfg *args);
// The part of that gizmo at `x`, `y` of the frame, R2D_SCENE_GRIP_NONE for none
static unsigned int game_tool_grip(const GameToolCfg *args);
// The drag of the part `grip` of that gizmo begun by a press at `x`, `y`
static void game_tool_taken(const GameToolCfg *args);
// The drag moved to `x`, `y`, from the values of the instance at the press. The corners of the box keep the shape of
// the sprite where `even` is 1. The drag goes by increments where `stepped` is 1. The first write of a drag begins a
// step of the undo in the view `key`, and each later write goes into that step. 1 where the text changed
static int game_tool_moved(const GameToolCfg *args);
// Where the instance `index` is into `place_out`. The middle is that of the group where the selection has one. 1, or 0
// where the game has no such instance
static int game_tool_placed(const GameToolCfg *args);
// The command `command` of Grid and Snap (game_editor.h) run on the instance `index`, on the axes of `parts` for a
// push. A push and an align go to each top of a group.
//
// 1 where the grid or the text in the view `key` changed (game_editor.c)
static int game_tool_snapped(const GameToolCfg *args);
// the drag ended
static void game_tool_released(const GameToolCfg *args);
// The values `value` of the room written over the line of the instance `index` in the view `key`, with the drag `drag`
// of view.h. The line of an instance with a parent takes the values inside its parent. A parent with no area gives no
// way back, and then nothing goes in.
//
// `written` has a bit for each value that goes in. A key that the line does not have goes in at the end of the line,
// where its value is not that of the object. While the game plays, the values go to the instance in the world, and the
// text does not change. 1 where the text or the world changed (game_editor.c)
static int game_tool_written(const GameToolCfg *args);

// The line of the instance `index` of `game` in the `length` bytes at `text` put onto `out` with the changes `edit`,
// with no line end. With a `game` of NULL, the line begins at `at`. 1, or 0 where the text has another line there
static int game_nest_line_put(const GameNestLineCfg *args);
// The values of the Transform `now` put into the changes `edit_out`, each one that is not that of `before`
static void game_nest_line_moved(const GameNestLineCfg *args);
// The place past the last byte of the line that begins at `at`, before its line end
static unsigned int game_nest_line_end(const GameNestLineCfg *args);
// A name for an instance of the object `base` that has none, into `name_out` of REDDO2D_CHAIN_BYTES. It is the last
// link of the object, with a number after it where another instance has that name. 1, or 0 where the name goes past its
// bound
static int game_nest_line_named(const GameNestLineCfg *args);

// The lines of the instance `index` of `game` and of each of its children written with the changes that `edited` gives,
// in the text of the view `key`. With `marks`, the lines are those of each instance whose byte there is not 0. `drag`
// is the drag of view.h that the write is part of.
//
// The answer is REDDO2D_READ, or REDDO2D_NO_CELL with no room for the lines. It is
// REDDO2D_UNKNOWN where the text stays, as for lines that do not change
static unsigned int game_family_written(const GameFamilyCfg *args);

// The pose of the gizmo of the group into `pose_out`, where the instance `index` of `tool` is the active one. Its
// scales are 1, and it has no skew. Its turn is that of the active instance, or 0 for the box of Rect with Global. 1,
// or 0 where the selection has no group: the instance then has the gizmo of its own
static int game_tool_group_pose(const GameToolGroupCfg *args);
// The group moved by one way, and the middle of its gizmo goes to the place `value` of the room. With `turned`, each
// top gets the turn 0 too. 1 where the text or the world changed. 0 where the selection has no group
static int game_tool_group_sent(const GameToolGroupCfg *args);
// Each top pushed to the grid on the axes of `parts` of `tool`, or with `push` of 0 turned as the grid. 1 where the
// text or the world changed
static int game_tool_group_gridded(const GameToolGroupCfg *args);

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
static void game_inspector_read(const GameInspectorCfg *args);
// the rows and the edit gone, as a close or a refusal of the game leaves them
static void game_inspector_cleared(const GameInspectorCfg *args);
// The edit of the name of the active instance begun. It goes to that instance alone, where a press on the row of the
// name names each selected one. 1, or 0 where the selection is no instance
static int game_inspector_renamed(const GameInspectorCfg *args);
// The state `active_self` of the active instance turned round, in the text of the view `key`, or in the world while the
// game plays. Each selected instance gets the new state. The key goes out of a line where the state is then that of the
// object. 1 where a state changed
static int game_inspector_toggled(const GameInspectorCfg *args);
// The count of the rows, the edit and its field into `shown_out`. The Current Pixel Ratio takes the scale that
// `shown_out` has
static void game_inspector_shown(const GameInspectorCfg *args);
// The key `name` to the edit of the view `key`, as r2d_game_editor_keyed gives it. Where no edit is open, the answer
// gives R2D_GAME_EDITOR_PASSED
static int game_inspector_keyed(const GameInspectorCfg *args);
// the UTF-16 units of the `bytes` bytes of UTF-8 at `text`, as the view counts its columns
static unsigned long long game_inspector_units(const char *text, unsigned long long bytes);

// The row `row` of all rows, those of a closed arrow among them, or NULL past the last one. It stays until the next
// read of the tree
static R2dGameTreeRow *game_tree_at(unsigned int row);
// the place among all rows of the row `at` of those on show, or REDDO2D_NONE past them
static unsigned int game_tree_shown(unsigned int at);
// the place among all rows of the active row
static unsigned int game_tree_active(void);
// the row `row` of all rows made the active one. Each `chosen` stays as it is
static void game_tree_activated(unsigned int row);
// the arrow of each row over the active one opened
static void game_tree_revealed(void);

// The camera of the Scene follows each instance whose byte in `marks` is not 0 (game_editor.c), in place of the last
// ones. `marks` has a byte for each instance of the game. Each read of a text keeps the marks
static void game_tree_followed(const unsigned char *marks);
// 1 where the camera follows the instance `index`, or 0
static int game_tree_follows(unsigned int index);

// The editor. It holds the key of its view, the whole path of its file, and the serial of the text that it last read.
// Then it holds the runner, and whether the runner holds a game. Then it holds the room of the last view in the pixels
// of the window, and whether the next view draws the frame. Then it holds the refusal and its bytes.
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

static GameEditor s_editor = {.made_kind = R2D_GAME_EDITOR_NONE};

// the lens of the frame: that of the camera while the runner shows the Scene, and else that of the view of the world
static GameLens editor_lens(void)
{
    GameLens view;
    game_live_lens(&(GameLiveCfg){.lens_out = &view});
    return (s_editor.runner.seen.width != 0u) ? s_editor.lens : view;
}

// the shapes of the selection as the game and the frame of the editor give them, for the view `key`
static GameShapeCfg editor_shape(const char *key)
{
    return (GameShapeCfg){.game = (s_editor.running != 0u) ? &s_editor.runner.play.game : NULL,
                          .lens = editor_lens(),
                          .selected = s_editor.selected,
                          .key = key};
}

// The tools of the Scene on the selection, for the view `key`, with axes of `size` pixels
static GameToolCfg editor_tool(const char *key, int size)
{
    return (GameToolCfg){.runner = &s_editor.runner,
                         .lens = editor_lens(),
                         .index = (s_editor.running != 0u) ? s_editor.selected : R2D_GAME_EDITOR_NONE,
                         .size = size,
                         .key = key};
}

// the row of the selection in the Hierarchy
static R2dGameTreeRow editor_picked(void)
{
    R2dGameTreeRow row;
    EMBED_CALL(r2d_game_tree.picked, R2dGameTreeCfg, .row_out = &row);
    return row;
}

// The instance of the selection taken from the Hierarchy. It is that of an instance or of its carried light, and
// R2D_GAME_EDITOR_NONE for each other kind
static void editor_followed(void)
{
    const R2dGameTreeRow row = editor_picked();
    const int instance = (row.kind == R2D_GAME_TREE_INSTANCE) || (row.kind == R2D_GAME_TREE_CARRIED);
    s_editor.selected = instance ? row.index : R2D_GAME_EDITOR_NONE;
}

// the row of the kind `kind` and the index `index` selected in the Hierarchy
static void editor_chosen(unsigned int kind, unsigned int index)
{
    EMBED_CALL(r2d_game_tree.chosen, R2dGameTreeCfg, .kind = kind, .index = index);
    editor_followed();
}

// The rows of the inspector read for the selection and its selected point, from the `length` bytes at `text`
static void editor_inspected(const char *text, unsigned long long length)
{
    unsigned int point_at = 0u;
    unsigned int point_line = 0u;
    GameShapeCfg shape = editor_shape(s_editor.key);
    shape.at_out = &point_at;
    shape.line_out = &point_line;
    (void)game_shape_line(&shape);
    const R2dGameTreeRow row = editor_picked();
    game_inspector_read(&(GameInspectorCfg){.game = &s_editor.runner.play.game,
                                            .kind = row.kind,
                                            .index = row.index,
                                            .text = text,
                                            .length = length,
                                            .point_at = point_at,
                                            .point_line = point_line,
                                            .play_read = &s_editor.runner.play,
                                            .room = s_editor.runner.world.room});
}

// the selected point, the drag and the rows of the inspector gone, as each of them is part of the last selection
static void editor_selection_ended(void)
{
    game_tool_released(&(GameToolCfg){.runner = NULL});
    game_region_cleared(&(R2dGameRegionCfg){.runner = NULL});
    game_shape_cleared(&(GameShapeCfg){.game = NULL});
    game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
}

// the room selected
static void editor_unselected(void)
{
    editor_chosen(R2D_GAME_TREE_ROOM, 0u);
    editor_selection_ended();
}

// the room of the view across and down, 1 at least, as a room of none still makes a view of the scale 1
static unsigned int editor_room(unsigned int pixels)
{
    return (pixels != 0u) ? pixels : 1u;
}

// The refusal `answer` of the file `path` at the line `line`, 0 for none, written as a compiler gives a fault. The
// rows of the Hierarchy go off show with the game
static void editor_refused(const char *path, unsigned int line, unsigned int answer)
{
    EMBED_CALL(r2d_game_tree.hidden, R2dGameTreeCfg, .at = 0u);
    VerbaLinea text = mmgr_line_over(s_editor.refusal, R2D_GAME_EDITOR_REFUSAL_BYTES);
    mmgr_line_put(&text, path);
    if (line != 0u)
    {
        mmgr_line_ch(&text, ':');
        mmgr_line_decimal(&text, line, 1u);
    }
    mmgr_line_put(&text, ": ");
    mmgr_line_put(&text, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = answer, .game = 1u));
    const size_t length = mmgr_line_finish(&text);
    // a refusal is at most R2D_GAME_EDITOR_REFUSAL_BYTES, which an unsigned int holds
    s_editor.refusal_length = (unsigned int)length;
    EMBED_CALL(r2d_console.put, R2dConsoleCfg, .text = s_editor.refusal, .length = length);
}

// the marks of a game that no longer runs taken back, with the cell of its frame
static void editor_stopped(void)
{
    s_editor.running = 0u;
    game_live_begun(&(GameLiveCfg){.runner = NULL});
    game_nested_read(&(GameNestedCfg){.game = NULL});
    game_frame_cleared(&(GameFrameCfg){.runner = NULL});
    game_batch_cleared(&(GameBatchCfg){.runner = NULL});
    game_body_cleared(&(GameBodyCfg){.world = NULL});
}

// the game ended and its cells given back, with no refusal left
static void editor_ended(void)
{
    if (s_editor.running != 0u)
    {
        EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_editor.runner);
    }
    editor_stopped();
    s_editor.refusal_length = 0u;
}

// The rows of the Hierarchy read from the game, for the room of the world. Where the game no longer has the
// selected statement, the room becomes the selection
static void editor_tree_read(void)
{
    const unsigned int kind = editor_picked().kind;
    s_editor.room = s_editor.runner.world.room;
    EMBED_CALL(r2d_game_tree.read, R2dGameTreeCfg, .play_read = &s_editor.runner.play, .room = s_editor.room);
    if (editor_picked().kind != kind)
    {
        editor_unselected();
    }
    editor_followed();
}

// The row that a command of the menus made, selected after the read of its text. Where the write selects more than that
// row, each of them stays selected, and that row is the active one
static void editor_made(void)
{
    if (s_editor.made_kind == R2D_GAME_EDITOR_NONE)
    {
        return;
    }
    const int instance = s_editor.made_kind == R2D_GAME_TREE_INSTANCE;
    if (instance && r2d_game_picks.activated(&(R2dGamePicksCfg){.index = s_editor.made_index}))
    {
        editor_followed();
    }
    else
    {
        editor_chosen(s_editor.made_kind, s_editor.made_index);
    }
    s_editor.made_kind = R2D_GAME_EDITOR_NONE;
}

// the side `side` of the last view inside its margin, 1 at least
static unsigned int editor_inside(unsigned int side)
{
    const unsigned int margins = 2u * s_editor.margin;
    return (side > margins) ? (side - margins) : 1u;
}

// The game of the text `args` begun into the runner with the view `seen` of the Scene, or with the view of the game
// where `seen` is NULL. The answer is that of the runner, with the file and the line of a refusal in `refused` and
// `line`
static unsigned int editor_begun(const EachTextLengthCfg *args, const Reddo2dRunnerSeen *seen, const char **refused,
                                 unsigned int *line)
{
    *refused = s_editor.path;
    *line = 0u;
    game_texts_begun(&(GameTextsCfg){.key = s_editor.key, .path = s_editor.path});
    // a text of a game is 64 MiB at most, which an unsigned int holds
    return (args->length > REDDO2D_FILE_BYTES)
               ? REDDO2D_TOO_LARGE
               : EMBED_CALL(reddo2d_runner.begun, Reddo2dRunnerCfg, .runner = &s_editor.runner, .path = s_editor.path,
                            .text = args->text, .length = (unsigned int)args->length, .owner = g_game_editor_owner,
                            .width = editor_inside(s_editor.width), .height = editor_inside(s_editor.height),
                            .width_max = ~0u, .height_max = ~0u, .open_texts = game_texts_each, .path_out = refused,
                            .line_out = line, .seen = seen, .scale = s_editor.lens.scale);
}

// The whole text of the view made into the game, inside the call that reads the text. The game that ran before ends
// first. The runner holds the world as it begins, and the sounds go on where the game plays. The runner can refuse
// a game at the zoom of the Scene. That game begins with its own view, and the next view of the editor finds the zoom
// that the game takes
static void editor_text_read(const EachTextLengthCfg *args)
{
    (void)args->context;
    editor_ended();
    EMBED_CALL(r2d_game_tree.lifted, R2dGameTreeCfg, .at = 0u);
    const char *refused = s_editor.path;
    unsigned int line = 0u;
    const int scene = s_editor.seen.width != 0u;
    unsigned int answer = editor_begun(args, scene ? &s_editor.seen : NULL, &refused, &line);
    if (scene && (answer != REDDO2D_READ))
    {
        const unsigned int first = answer;
        answer = editor_begun(args, NULL, &refused, &line);
        s_editor.seen = (Reddo2dRunnerSeen){0};
        // the game takes its own view, and thus the zoom of the Scene is the reason of the refusal
        if ((answer == REDDO2D_READ) && !game_camera_refused(&(GameCameraCfg){.runner = NULL}))
        {
            EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_editor.runner);
            answer = first;
        }
    }
    game_texts_kept(
        &(GameTextsCfg){.play_read = &s_editor.runner.play, .path = (answer == REDDO2D_READ) ? NULL : refused});
    if (answer == REDDO2D_READ)
    {
        s_editor.running = 1u;
        s_editor.owed = 1u;
        game_live_begun(&(GameLiveCfg){.runner = &s_editor.runner});
        game_nested_read(&(GameNestedCfg){.game = &s_editor.runner.play.game});
        EMBED_CALL(reddo2d_runner.held, Reddo2dRunnerCfg, .runner = &s_editor.runner);
        if (EMBED_CALL(r2d_game_play.playing, R2dGameEditorCfg, .key = NULL))
        {
            EMBED_CALL(reddo2d_runner.sounded, Reddo2dRunnerCfg, .runner = &s_editor.runner,
                       .sound = game_play_sound(&(GamePlayCfg){.runner = NULL}));
        }
        game_body_read(&(GameBodyCfg){.world = &s_editor.runner.world});
        editor_tree_read();
        editor_made();
        const GameShapeCfg shape = editor_shape(s_editor.key);
        game_shape_read(&shape);
        editor_inspected(args->text, args->length);
    }
    else
    {
        game_shape_cleared(&(GameShapeCfg){.game = NULL});
        game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
        editor_refused(refused, line, answer);
        s_editor.made_kind = R2D_GAME_EDITOR_NONE;
    }
    EMBED_CALL(r2d_game_tree.placed, R2dGameTreeCfg, .at = 0u);
}

// the rows of the inspector read for the selection, inside the call that reads the text
static void editor_rows_read(const EachTextLengthCfg *args)
{
    (void)args->context;
    editor_inspected(args->text, args->length);
}

// the rows of the inspector read again for the selection
static void editor_rows_again(void)
{
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_editor.key, .each = editor_rows_read,
                     .context = NULL);
}

// the camera of the Scene with no place, and no view of the Scene
static void editor_camera_cleared(void)
{
    game_camera_cleared(&(GameCameraCfg){.runner = NULL});
    s_editor.seen = (Reddo2dRunnerSeen){0};
}

int r2d_game_editor_opened(const R2dGameEditorCfg *args)
{
    if (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->key, .cap = NAME_MAX_LEN) == NAME_MAX_LEN)
    {
        return 0;
    }
    editor_ended();
    editor_camera_cleared();
    game_snap_cleared(&(GameSnapCfg){.runner = NULL});
    game_profile_cleared(&(GameProfileCfg){.runner = NULL});
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_editor.key, .src = args->key, .cap = NAME_MAX_LEN);
    s_editor.read = 0u;
    editor_unselected();
    EMBED_CALL(r2d_game_tree.cleared, R2dGameTreeCfg, .at = 0u);
    return 1;
}

void r2d_game_editor_closed(const R2dGameEditorCfg *args)
{
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_editor.key, .other = args->key, .cap = NAME_MAX_LEN))
    {
        return;
    }
    editor_ended();
    editor_camera_cleared();
    s_editor.key[0] = '\0';
    s_editor.read = 0u;
    editor_unselected();
    EMBED_CALL(r2d_game_tree.cleared, R2dGameTreeCfg, .at = 0u);
}

// The Hierarchy read again where the world went into another room. A layer of the last room is no selection of the new
// one
static void editor_room_followed(void)
{
    if (s_editor.runner.world.room == s_editor.room)
    {
        return;
    }
    if (editor_picked().kind == R2D_GAME_TREE_LAYER)
    {
        editor_unselected();
    }
    editor_tree_read();
    editor_rows_again();
}

// The steps that the world owes while the game plays. A world that ends begins again at the next step of the editor. 1
// where the world moved
static int editor_moved(void)
{
    const unsigned int due = (s_editor.running != 0u) ? game_play_due(&(GamePlayCfg){.runner = &s_editor.runner}) : 0u;
    if (due == 0u)
    {
        return 0;
    }
    game_profile_begun(&(GameProfileCfg){.runner = &s_editor.runner});
    unsigned int ended = 0u;
    for (unsigned int step = 0u; (step < due) && (ended == 0u); step += 1u)
    {
        ended = EMBED_CALL(reddo2d_runner.stepped, Reddo2dRunnerCfg, .runner = &s_editor.runner);
    }
    s_editor.owed = 1u;
    s_editor.read = (ended != 0u) ? 0u : s_editor.read;
    game_live_owed(&(GameLiveCfg){.runner = NULL});
    editor_room_followed();
    return 1;
}

int r2d_game_editor_step(const R2dGameEditorCfg *args)
{
    DocumentMarks marks;
    const int open = (s_editor.key[0] != '\0') && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_editor.key,
                                                             .other = args->key, .cap = NAME_MAX_LEN);
    if (!open || !document_marks(s_editor.key, &marks))
    {
        return 0;
    }
    const int again = game_play_again(&(GamePlayCfg){.runner = NULL});
    if (!again && (s_editor.read != 0u) && (marks.serial == s_editor.serial) &&
        !game_texts_changed(&(GameTextsCfg){.play_read = &s_editor.runner.play}))
    {
        EMBED_CALL(audio.stated, AudioCfg, .mixer = &s_editor.runner.mixer,
                   .state = game_play_sound(&(GamePlayCfg){.runner = NULL}));
        return editor_moved();
    }
    s_editor.serial = marks.serial;
    s_editor.read = 1u;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_editor.path, .src = args->path, .cap = PATH_MAX_LEN);
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_editor.key, .each = editor_text_read,
                     .context = NULL);
    return 1;
}

// The view of the Scene of the call `args` into the editor, by the camera. The answer is its whole scale
static unsigned int editor_looked(const R2dGameEditorCfg *args)
{
    game_camera_looked(&(GameCameraCfg){.runner = &s_editor.runner,
                                        .width = editor_room(args->width),
                                        .height = editor_room(args->height),
                                        .margin = args->margin,
                                        .seen_out = &s_editor.seen,
                                        .lens_out = &s_editor.lens});
    s_editor.seen.clear = args->ground;
    return s_editor.lens.scale;
}

// The view `args` of an editor with no game yet. The next game begins with cells of the size of the Scene, at the scale
// that the camera then takes. Thus the first look of the camera takes no other cells. After a refusal, the next game
// begins with the last look of the camera
static void editor_awaited(const R2dGameEditorCfg *args)
{
    if ((args->camera != 0) && (s_editor.seen.width != 0u))
    {
        return;
    }
    s_editor.lens = (GameLens){0};
    s_editor.seen = (args->camera != 0) ? (Reddo2dRunnerSeen){.width = editor_room(args->width),
                                                              .height = editor_room(args->height),
                                                              .clear = args->ground}
                                        : (Reddo2dRunnerSeen){0};
}

// 1 where the runner shows the view of the editor already: that of the Scene where `scene` is 1, or that of the game
static int editor_still(int scene)
{
    const Reddo2dRunnerSeen *const now = &s_editor.runner.seen;
    const Reddo2dRunnerSeen *const next = &s_editor.seen;
    return scene ? ((now->x == next->x) && (now->y == next->y) && (now->width == next->width) &&
                    (now->height == next->height) && (now->clear == next->clear))
                 : (now->width == 0u);
}

// The view made again where its scale or its camera moved. The scale is that of the last view, or the largest whole
// scale that fits the room. A game that refuses the scale of a view begins again at the largest that fits. A game that
// refuses the view of the Scene begins again with it, as each cell of the game is then free.
//
// A larger block of the runner needs the place over the last block. Thus the cells of the frame and of the Hierarchy
// leave that place first. A refusal ends the game and keeps its reason
static void editor_rescaled(const R2dGameEditorCfg *args)
{
    const int scene = args->camera != 0;
    const unsigned int fit = EMBED_CALL(reddo2d_runner.scale, Reddo2dRunnerCfg, .runner_read = &s_editor.runner,
                                        .width = editor_room(s_editor.width), .height = editor_room(s_editor.height));
    const int asked = !scene && (s_editor.scale != 0u) && (s_editor.scale != s_editor.scale_refused);
    s_editor.seen = (Reddo2dRunnerSeen){0};
    const unsigned int whole = scene ? editor_looked(args) : (asked ? s_editor.scale : fit);
    if ((whole == s_editor.runner.scale) && editor_still(scene))
    {
        return;
    }
    s_editor.owed = 1u;
    const Reddo2dRunnerCfg view = {.runner = &s_editor.runner,
                                   .seen = scene ? &s_editor.seen : NULL,
                                   .scale = whole,
                                   .width_max = ~0u,
                                   .height_max = ~0u};
    if (reddo2d_runner.moved(&view))
    {
        return;
    }
    game_frame_cleared(&(GameFrameCfg){.runner = NULL});
    EMBED_CALL(r2d_game_tree.lifted, R2dGameTreeCfg, .at = 0u);
    const unsigned int answer = reddo2d_runner.rescaled(&view);
    EMBED_CALL(r2d_game_tree.placed, R2dGameTreeCfg, .at = 0u);
    if (answer != REDDO2D_READ)
    {
        // the refused runner gave back its cells, and its play keeps the path and the line of the refusal
        editor_stopped();
        game_shape_cleared(&(GameShapeCfg){.game = NULL});
        game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
        game_texts_kept(&(GameTextsCfg){.play_read = &s_editor.runner.play, .path = s_editor.runner.play.game_path});
        editor_refused(s_editor.runner.play.game_path, s_editor.runner.play.line, answer);
        s_editor.scale_refused = asked ? whole : s_editor.scale_refused;
        s_editor.read = (scene || asked) ? 0u : s_editor.read;
    }
}

// The world drawn into the frame, which the light batches and the 2D profiler then read. A frame with no cell ends the
// game with that refusal
static void editor_drawn(void)
{
    s_editor.owed = 0u;
    // the handles and the bodies of a play lie where this frame shows their instances
    game_live_owed(&(GameLiveCfg){.runner = NULL});
    if (game_live_plays(&(GameLiveCfg){.runner = NULL}))
    {
        game_body_read(&(GameBodyCfg){
            .world = &s_editor.runner.world,
            .live = 1,
            .share = EMBED_CALL(reddo2d_runner.share, Reddo2dRunnerCfg, .runner_read = &s_editor.runner)});
    }
    const int lit = EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_LIT);
    Reddo2dSceneHidden hidden = {.room = s_editor.room, .unlit = lit ? 0u : 1u};
    const int hides = EMBED_CALL(r2d_game_tree.hides, R2dGameTreeCfg, .hidden_out = &hidden) || !lit;
    if (!game_frame_drawn(&(GameFrameCfg){
            .runner = &s_editor.runner, .shrink = editor_lens().shrink, .hidden = hides ? &hidden : NULL}))
    {
        editor_ended();
        editor_refused(s_editor.path, 0u, REDDO2D_NO_CELL);
        return;
    }
    game_batch_read(&(GameBatchCfg){.runner = &s_editor.runner});
    game_profile_kept(&(GameProfileCfg){.runner = &s_editor.runner});
}

// The place of the room from `x`, `y` on, `width` by `height`, on the frame. Each number is in 16.16 of the room
static CompositorRect editor_framed(const GameLens *lens, long long x, long long y, long long width, long long height)
{
    const int left = game_lens_across(lens, x);
    const int top = game_lens_down(lens, y);
    return (CompositorRect){left, top, game_lens_across(lens, x + width) - left,
                            game_lens_down(lens, y + height) - top};
}

void r2d_game_editor_view(const R2dGameEditorCfg *args)
{
    s_editor.width = args->width;
    s_editor.height = args->height;
    s_editor.scale = args->scale;
    s_editor.margin = args->margin;
    if (s_editor.running != 0u)
    {
        editor_rescaled(args);
    }
    else
    {
        editor_awaited(args);
    }
    if ((s_editor.running != 0u) && (s_editor.owed != 0u))
    {
        editor_drawn();
    }
    R2dGameEditorShown *const shown = args->shown_out;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = shown->key, .src = s_editor.key, .cap = NAME_MAX_LEN);
    shown->framed = s_editor.running;
    const GameLens lens = editor_lens();
    const Reddo2dWorld *const world = &s_editor.runner.world;
    const int runs = s_editor.running != 0u;
    shown->width = runs ? (s_editor.runner.shown->width / lens.shrink) : 0u;
    shown->height = runs ? (s_editor.runner.shown->height / lens.shrink) : 0u;
    shown->shrink = runs ? lens.shrink : 1u;
    const Reddo2dGame *const game = &s_editor.runner.play.game;
    // a view of a game has REDDO2D_VIEW_MOST pixels on a side at most, and thus it holds in 16.16
    shown->view = runs ? editor_framed(&lens, world->view_x, world->view_y, REDDO2D_FIXED(game->view_width),
                                       REDDO2D_FIXED(game->view_height))
                       : (CompositorRect){0, 0, 0, 0};
    const long long margin_x = 2LL * REDDO2D_FIXED((int)s_editor.runner.fit.margin_x);
    const long long margin_y = 2LL * REDDO2D_FIXED((int)s_editor.runner.fit.margin_y);
    shown->visible = runs ? editor_framed(&lens, world->view_x - (margin_x / 2LL), world->view_y - (margin_y / 2LL),
                                          world->view_width + margin_x, world->view_height + margin_y)
                          : (CompositorRect){0, 0, 0, 0};
    shown->room =
        runs ? editor_framed(&lens, 0LL, 0LL, world->room_width, world->room_height) : (CompositorRect){0, 0, 0, 0};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown->refusal, .src = s_editor.refusal, .bytes = s_editor.refusal_length);
    shown->refusal_length = s_editor.refusal_length;
    shown->scale = (s_editor.running != 0u) ? s_editor.runner.scale : 0u;
    shown->handles = (s_editor.running != 0u) ? s_editor.runner.play.game.count.placements : 0u;
    shown->selected = (s_editor.running != 0u) ? s_editor.selected : R2D_GAME_EDITOR_NONE;
    game_inspector_shown(&(GameInspectorCfg){.shown_out = shown});
    GameShapeCfg shape = editor_shape(s_editor.key);
    shape.shown_out = shown;
    game_shape_shown(&shape);
    game_body_shown(&(GameBodyCfg){.shown_out = shown});
    game_batch_shown(&(GameBatchCfg){.shown_out = shown, .lens = &lens});
    game_profile_shown(&(GameProfileCfg){.shown_out = shown});
    shown->playing = (unsigned int)EMBED_CALL(r2d_game_play.playing, R2dGameEditorCfg, .key = NULL);
}

// 1 where no handle shows, as the light batches or the 2D profiler are open. Else 0
static int editor_listed(void)
{
    return game_batch_open(&(GameBatchCfg){.runner = NULL}) || game_profile_open(&(GameProfileCfg){.runner = NULL});
}

// The open edit of a row ended with nothing written, as the key Escape ends it, and the drag let go
static void editor_let_go(void)
{
    (void)game_inspector_keyed(
        &(GameInspectorCfg){.game = &s_editor.runner.play.game, .key = s_editor.key, .name = "Escape"});
    EMBED_CALL(r2d_game_editor.released, R2dGameEditorCfg, .key = NULL);
}

void r2d_game_editor_batched(const R2dGameEditorCfg *args)
{
    editor_let_go();
    if (game_profile_open(&(GameProfileCfg){.runner = NULL}))
    {
        r2d_game_editor_profiled(args);
    }
    game_batch_turned(&(GameBatchCfg){.runner = NULL});
    // the next view draws the frame again, and the batches read that draw
    s_editor.owed = 1u;
}

void r2d_game_editor_profiled(const R2dGameEditorCfg *args)
{
    editor_let_go();
    if (game_batch_open(&(GameBatchCfg){.runner = NULL}))
    {
        game_batch_turned(&(GameBatchCfg){.runner = NULL});
    }
    game_profile_turned(&(GameProfileCfg){.runner = NULL});
    game_play_profiled(&(GamePlayCfg){.on = r2d_game_editor_profiling(args)});
}

int r2d_game_editor_profiling(const R2dGameEditorCfg *args)
{
    (void)args;
    return game_profile_open(&(GameProfileCfg){.runner = NULL});
}

int r2d_game_editor_moving(const R2dGameEditorCfg *args)
{
    (void)args;
    return (s_editor.running != 0u) && game_play_moving(&(GamePlayCfg){.runner = NULL});
}

unsigned int r2d_game_editor_sound(const R2dGameEditorCfg *args)
{
    (void)args;
    const AudioMixer *const mixer = &s_editor.runner.mixer;
    const int sounds = (s_editor.running != 0u) && (mixer->sounds_count != 0u);
    return sounds ? EMBED_ATOMIC_LOAD(&mixer->state) : R2D_GAME_EDITOR_SILENT;
}

void r2d_game_editor_given(const R2dGameEditorCfg *args)
{
    if (s_editor.running != 0u)
    {
        EMBED_CALL(reddo2d_runner.input, Reddo2dRunnerCfg, .runner = &s_editor.runner, .input = args->input);
    }
}

int r2d_game_editor_handle(const R2dGameEditorCfg *args)
{
    return (s_editor.running != 0u) && game_handle_of(&(GameHandleCfg){
                                           .runner = &s_editor.runner,
                                           .lens = editor_lens(),
                                           .index = args->index,
                                           .handle_out = args->handle_out,
                                       });
}

int r2d_game_editor_point(const R2dGameEditorCfg *args)
{
    GameShapeCfg shape = editor_shape(s_editor.key);
    shape.index = args->index;
    shape.point_out = args->point_out;
    return game_shape_point(&shape);
}

int r2d_game_editor_body(const R2dGameEditorCfg *args)
{
    return game_body_body(&(GameBodyCfg){
        .world = &s_editor.runner.world, .lens = editor_lens(), .index = args->index, .body_out = args->body_out});
}

// The press of `args` on the handle of the instance `nearest`. A press with no key on a selected instance makes it the
// active one, and the release selects it alone
static void editor_handle_pressed(const R2dGameEditorCfg *args, GameToolCfg *tool, unsigned int nearest)
{
    const int alone = args->how == R2D_GAME_PICK_ALONE;
    const int kept = alone && r2d_game_picks.has(&(R2dGamePicksCfg){.index = nearest});
    (void)r2d_game_picks.pressed(&(R2dGamePicksCfg){.index = nearest, .how = kept ? R2D_GAME_PICK_ADDED : args->how});
    editor_followed();
    if (kept)
    {
        game_region_waits(&(R2dGameRegionCfg){.index = nearest, .how = args->how, .x = args->x, .y = args->y});
    }
    const unsigned int picked = EMBED_CALL(r2d_scene_tool.picked, R2dSceneToolCfg, .tool = 0u);
    if (alone && (picked != R2D_SCENE_TOOL_ROTATE) && (picked != R2D_SCENE_TOOL_SCALE))
    {
        tool->index = nearest;
        tool->grip = R2D_SCENE_GRIP_PLANE;
        game_tool_taken(tool);
    }
}

int r2d_game_editor_pressed(const R2dGameEditorCfg *args)
{
    if (editor_listed())
    {
        return 0;
    }
    GameShapeCfg shape = editor_shape(s_editor.key);
    shape.x = args->x;
    shape.y = args->y;
    game_tool_released(&(GameToolCfg){.runner = NULL});
    game_region_cleared(&(R2dGameRegionCfg){.runner = NULL});
    // the Scene changes no row whose hand is off, and a gizmo that does not show takes no press
    const int handed =
        (editor_picked().off == 0u) && EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_GIZMOS);
    // the points of a shape are of the text, and a play shows none of them
    const int shaped = handed && !game_live_plays(&(GameLiveCfg){.runner = NULL}) &&
                       EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_SHAPES);
    GameToolCfg tool = editor_tool(s_editor.key, args->size);
    tool.x = args->x;
    tool.y = args->y;
    const unsigned int nearest =
        (s_editor.running != 0u) ? game_handle_nearest(&(GameHandleCfg){
                                       .runner = &s_editor.runner, .lens = editor_lens(), .x = args->x, .y = args->y})
                                 : R2D_GAME_EDITOR_NONE;
    tool.grip = (handed && !(shaped && game_shape_near(&shape))) ? game_tool_grip(&tool) : R2D_SCENE_GRIP_NONE;
    // the handle of another instance comes before the inside of the box of Rect
    const int other = (tool.grip == R2D_SCENE_GRIP_MIDDLE) && (nearest != R2D_GAME_EDITOR_NONE);
    if ((tool.grip != R2D_SCENE_GRIP_NONE) && !(other && (nearest != s_editor.selected)))
    {
        game_tool_taken(&tool);
        // the press is one on the handle of the active instance too, where the gizmo stands over it
        if ((nearest != R2D_GAME_EDITOR_NONE) && (nearest == s_editor.selected))
        {
            game_region_waits(&(R2dGameRegionCfg){.index = nearest, .how = args->how, .x = args->x, .y = args->y});
        }
        return 0;
    }
    if (shaped && game_shape_pressed(&shape))
    {
        game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
        editor_rows_again();
        return 1;
    }
    const unsigned int before = s_editor.selected;
    if (nearest != R2D_GAME_EDITOR_NONE)
    {
        editor_handle_pressed(args, &tool, nearest);
    }
    else if (args->how == R2D_GAME_PICK_ALONE)
    {
        editor_chosen(R2D_GAME_TREE_ROOM, 0u);
    }
    if ((nearest == R2D_GAME_EDITOR_NONE) && (s_editor.running != 0u))
    {
        game_region_begun(&(R2dGameRegionCfg){.how = args->how, .x = args->x, .y = args->y});
    }
    // a press that leaves the shapes takes the selected point back, and so the rows read again
    game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
    editor_rows_again();
    return (s_editor.selected != before) || ((args->how != R2D_GAME_PICK_ALONE) && (nearest != R2D_GAME_EDITOR_NONE));
}

// the editor on the new selection of the tree
static void editor_selection_begun(void)
{
    editor_selection_ended();
    editor_followed();
    editor_rows_again();
}

int r2d_game_editor_chosen(const R2dGameEditorCfg *args)
{
    if (!r2d_game_picks.joined(&(R2dGamePicksCfg){.at = args->index, .how = args->how}))
    {
        return 0;
    }
    editor_selection_begun();
    return 1;
}

// a command of the menus GameObject and Component for the game and its selection. A new instance goes to the middle of
// the Scene. While the Scene has no camera, it goes to the middle of the view of the world
static GameCreateCfg editor_create(const char *name)
{
    const Reddo2dGame *const game = (s_editor.running != 0u) ? &s_editor.runner.play.game : NULL;
    const Reddo2dWorld *const world = &s_editor.runner.world;
    GameCreateCfg create = {.game = game,
                            .key = s_editor.key,
                            .name = name,
                            .selected = s_editor.selected,
                            .adopter = EMBED_CALL(r2d_game_tree.adopter, R2dGameTreeCfg, .at = 0u),
                            .place_x = ((long long)world->view_x + (world->view_width / 2)) >> REDDO2D_FIXED_SHIFT,
                            .place_y = ((long long)world->view_y + (world->view_height / 2)) >> REDDO2D_FIXED_SHIFT};
    (void)game_camera_middle(&(GameCameraCfg){.x_out = &create.place_x, .y_out = &create.place_y});
    return create;
}

// 1 where the command `command` of Grid and Snap runs on the selected instance
static int editor_snap_picks(unsigned int command)
{
    return (command == R2D_SNAP_PUSH) || (command == R2D_SNAP_ALIGN) ||
           ((command >= R2D_SNAP_TO_HANDLE) && (command <= R2D_SNAP_TURN_TO_OBJECT));
}

// The answer `taken` of a write by a tool or a row. The world of a play that took it owes a frame
static int editor_taken(int taken)
{
    s_editor.owed = (taken && game_live_plays(&(GameLiveCfg){.runner = NULL})) ? 1u : s_editor.owed;
    return taken;
}

// 1 where the Scene shows the gizmo of an instance, which those commands need
static int editor_snaps(void)
{
    return (s_editor.running != 0u) && !editor_listed() && (s_editor.selected != R2D_GAME_EDITOR_NONE) &&
           (editor_picked().off == 0u);
}

int r2d_scene_snap_run(const R2dSceneSnapCfg *args)
{
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    GameToolCfg tool = editor_tool(s_editor.key, 0);
    tool.command = args->at;
    tool.parts = args->parts;
    switch (args->at)
    {
    case R2D_SNAP_SETTINGS:
        EMBED_CALL(r2d_scene_snap.switched, R2dSceneSnapCfg, .at = R2D_SNAP_OPEN);
        return 1;
    case R2D_SNAP_TOGGLE:
        EMBED_CALL(r2d_scene_snap.switched, R2dSceneSnapCfg, .at = R2D_SNAP_GRIDDED);
        return 1;
    case R2D_SNAP_GROW:
    case R2D_SNAP_SHRINK:
        for (unsigned int axis = 0u; axis < 2u; axis += 1u)
        {
            const double times = (args->at == R2D_SNAP_GROW) ? 2.0 : 0.5;
            EMBED_CALL(r2d_scene_snap.valued, R2dSceneSnapCfg, .at = R2D_SNAP_GRID_X + axis,
                       .value = snap.value[R2D_SNAP_GRID_X + axis] * times);
        }
        return 1;
    case R2D_SNAP_WORLD:
        game_snap_world(&(GameSnapCfg){.runner = NULL});
        return 1;
    case R2D_SNAP_CUSTOM:
        game_snap_custom(&(GameSnapCfg){.runner = NULL});
        return snap.custom;
    default:
        return editor_snap_picks(args->at) && editor_snaps() && editor_taken(game_tool_snapped(&tool));
    }
}

int r2d_scene_snap_grid(const R2dSceneSnapCfg *args)
{
    if (s_editor.running == 0u)
    {
        return 0;
    }
    game_snap_begun(&(GameSnapCfg){.runner = &s_editor.runner});
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    const GameLens lens = editor_lens();
    if (!snap.on[R2D_SNAP_SHOWN] || (lens.scale == 0u) || (lens.shrink == 0u))
    {
        return 0;
    }
    const double pixels = (double)lens.scale / (double)lens.shrink;
    const double turn = snap.value[R2D_SNAP_TURN] * ARITH_PI / 180.0;
    double size[2] = {snap.value[R2D_SNAP_GRID_X] * pixels, snap.value[R2D_SNAP_GRID_Y] * pixels};
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        // a size is an eighth of a pixel at least, and a share is a small whole number, thus the doubles are few
        while (size[axis] < R2D_SNAP_LEAST)
        {
            size[axis] *= 2.0;
        }
    }
    // a place of the lens is far below 2^50, and a double holds it whole
    *args->grid_out = (R2dSceneGrid){.x = (snap.value[R2D_SNAP_PLACE_X] - ((double)lens.x / 65536.0)) * pixels,
                                     .y = (snap.value[R2D_SNAP_PLACE_Y] - ((double)lens.y / 65536.0)) * pixels,
                                     .across = {size[0] * arith_cos(turn), -size[0] * arith_sin(turn)},
                                     .down = {size[1] * arith_sin(turn), size[1] * arith_cos(turn)}};
    return 1;
}

// The parent and the siblings of the selected instance, for the command `name`. While the game plays, they have no game
// and thus no use. The rows are then those of the text and not those of the world
static GameNestCfg editor_nest(const char *name)
{
    const int still = (s_editor.running != 0u) && !game_live_plays(&(GameLiveCfg){.runner = NULL});
    return (GameNestCfg){.game = still ? &s_editor.runner.play.game : NULL,
                         .key = s_editor.key,
                         .name = name,
                         .index = s_editor.selected,
                         .index_out = &s_editor.made_index};
}

// the command that opens the field of the name
#define EDITOR_RENAME "rename"

// 1 where `name` is Rename
static int editor_renames(const char *name)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = EDITOR_RENAME, .cap = REDDO2D_CHAIN_BYTES) != 0;
}

// The copies of the selected instance, for the command `name`. While the game plays, they have no game
static GameCopyCfg editor_copy(const char *name)
{
    return (GameCopyCfg){.game = editor_nest(name).game,
                         .key = s_editor.key,
                         .name = name,
                         .index = s_editor.selected,
                         .kind_out = &s_editor.made_kind,
                         .index_out = &s_editor.made_index};
}

// the command of an isolation of the selection, or of the end of one
#define EDITOR_ISOLATE "isolate"

// 1 where `name` is that command
static int editor_isolates(const char *name)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = EDITOR_ISOLATE, .cap = REDDO2D_CHAIN_BYTES) !=
           0;
}

// the commands that place the selected instance, for the command `name`
static GameAlignCfg editor_align(const char *name)
{
    return (GameAlignCfg){.runner = (s_editor.running != 0u) ? &s_editor.runner : NULL,
                          .key = s_editor.key,
                          .name = name,
                          .index = s_editor.selected};
}

int r2d_game_editor_commanded(const R2dGameEditorCfg *args)
{
    const R2dGameTreeRow row = editor_picked();
    const unsigned int snap = game_snap_command(&(GameSnapCfg){.name = args->name});
    if (snap != R2D_SNAP_COMMANDS)
    {
        (void)EMBED_CALL(r2d_scene_snap.run, R2dSceneSnapCfg, .at = snap, .parts = 3u);
        return 1;
    }
    const R2dGamePicksCfg picks = {.name = args->name};
    if (r2d_game_picks.named(&picks))
    {
        if (r2d_game_picks.commanded(&picks))
        {
            editor_selection_begun();
        }
        return 1;
    }
    const GameNestCfg nest = editor_nest(args->name);
    const GameCopyCfg copy = editor_copy(args->name);
    if (game_nest_adopted(&nest) || game_copy_kept(&copy))
    {
        return 1;
    }
    const GameAlignCfg align = editor_align(args->name);
    if (game_align_named(&align))
    {
        (void)editor_taken(game_align_commanded(&align));
        return 1;
    }
    if (editor_isolates(args->name))
    {
        r2d_game_editor_isolated(args);
        return 1;
    }
    if (editor_renames(args->name))
    {
        return (nest.game != NULL) && game_inspector_renamed(&(GameInspectorCfg){.game = nest.game});
    }
    return game_camera_commanded(&(GameCameraCfg){.runner = (s_editor.running != 0u) ? &s_editor.runner : NULL,
                                                  .name = args->name,
                                                  .kind = row.kind,
                                                  .index = row.index});
}

int r2d_game_nest_takes(const R2dGameNestCfg *args)
{
    GameNestCfg nest = editor_nest(NULL);
    return game_nest_rowed(&nest, args) && game_nest_placeable(&nest);
}

int r2d_game_nest_dropped(const R2dGameNestCfg *args)
{
    GameNestCfg nest = editor_nest(NULL);
    const int written = game_nest_rowed(&nest, args) && game_nest_written(&nest);
    s_editor.made_kind = written ? R2D_GAME_TREE_INSTANCE : s_editor.made_kind;
    return written;
}

int r2d_game_editor_barred(const R2dGameEditorCfg *args)
{
    const R2dGamePicksCfg picks = {.name = args->name};
    if (r2d_game_picks.named(&picks))
    {
        return !r2d_game_picks.offered(&picks);
    }
    const GameNestCfg nest = editor_nest(args->name);
    if (game_nest_named(&nest))
    {
        return !game_nest_offered(&nest);
    }
    const GameCopyCfg copy = editor_copy(args->name);
    if (game_copy_named(&copy))
    {
        return !game_copy_offered(&copy);
    }
    const GameAlignCfg align = editor_align(args->name);
    if (game_align_named(&align))
    {
        return !game_align_offered(&align);
    }
    if (editor_isolates(args->name))
    {
        R2dGameTreeEyes eyes = {0};
        EMBED_CALL(r2d_game_tree.eyes, R2dGameTreeCfg, .eyes_out = &eyes);
        return (eyes.isolating == 0u) && (editor_picked().kind == R2D_GAME_TREE_ROOM);
    }
    if (editor_renames(args->name))
    {
        return (nest.game == NULL) || (nest.index >= nest.game->count.placements);
    }
    const GameCreateCfg create = editor_create(args->name);
    const int camera = game_camera_named(&(GameCameraCfg){.name = args->name});
    const unsigned int snap = game_snap_command(&(GameSnapCfg){.name = args->name});
    if (snap != R2D_SNAP_COMMANDS)
    {
        return (s_editor.running == 0u) || (editor_snap_picks(snap) && !editor_snaps());
    }
    return camera ? (s_editor.running == 0u) : (game_create_named(&create) && !game_create_offered(&create));
}

int r2d_game_editor_created(const R2dGameEditorCfg *args)
{
    const GameNestCfg nest = editor_nest(args->name);
    if (game_nest_named(&nest))
    {
        const int nested = game_nest_commanded(&nest);
        s_editor.made_kind = nested ? R2D_GAME_TREE_INSTANCE : s_editor.made_kind;
        return nested ? R2D_GAME_EDITOR_WRITTEN : R2D_GAME_EDITOR_TAKEN;
    }
    const GameCopyCfg copy = editor_copy(args->name);
    if (game_copy_named(&copy))
    {
        return game_copy_written(&copy) ? R2D_GAME_EDITOR_WRITTEN : R2D_GAME_EDITOR_TAKEN;
    }
    GameCreateCfg create = editor_create(args->name);
    if (!game_create_named(&create))
    {
        return R2D_GAME_EDITOR_PASSED;
    }
    create.kind_out = &s_editor.made_kind;
    create.index_out = &s_editor.made_index;
    if (!game_create_written(&create))
    {
        s_editor.made_kind = R2D_GAME_EDITOR_NONE;
        return R2D_GAME_EDITOR_TAKEN;
    }
    return R2D_GAME_EDITOR_WRITTEN;
}

// the editor on the active instance of a selection that changed in the Scene, where `changed` is 1
static void editor_joined(int changed)
{
    if (changed)
    {
        editor_followed();
        game_inspector_cleared(&(GameInspectorCfg){.game = NULL});
        editor_rows_again();
    }
}

int r2d_game_editor_moved(const R2dGameEditorCfg *args)
{
    GameShapeCfg shape = editor_shape(s_editor.key);
    shape.x = args->x;
    shape.y = args->y;
    if (!game_live_plays(&(GameLiveCfg){.runner = NULL}) && game_shape_moved(&shape))
    {
        return 1;
    }
    // a press that begins a rectangle takes no part of a gizmo, and thus no drag of a tool follows here
    editor_joined((s_editor.running != 0u) &&
                  game_region_moved(&(R2dGameRegionCfg){
                      .runner = &s_editor.runner, .lens = editor_lens(), .x = args->x, .y = args->y}));
    GameToolCfg tool = editor_tool(s_editor.key, args->size);
    tool.x = args->x;
    tool.y = args->y;
    tool.even = args->even;
    tool.stepped = args->stepped;
    return (s_editor.running != 0u) && (s_editor.selected != R2D_GAME_EDITOR_NONE) &&
           editor_taken(game_tool_moved(&tool));
}

int r2d_scene_tool_gizmo(const R2dSceneToolCfg *args)
{
    GameToolCfg tool = editor_tool(s_editor.key, args->size);
    tool.gizmo_out = args->gizmo_out;
    return !editor_listed() && (tool.index != R2D_GAME_EDITOR_NONE) && (editor_picked().off == 0u) &&
           game_tool_gizmo(&tool);
}

void r2d_game_editor_released(const R2dGameEditorCfg *args)
{
    (void)args;
    game_tool_released(&(GameToolCfg){.runner = NULL});
    game_shape_released(&(GameShapeCfg){.game = NULL});
    editor_joined(game_region_released(&(R2dGameRegionCfg){.runner = NULL}));
}

unsigned int r2d_game_region_marked(const R2dGameRegionCfg *args)
{
    (void)args;
    const int shows = (s_editor.running != 0u) && !editor_listed();
    return shows ? game_region_marks(&(R2dGameRegionCfg){.runner = &s_editor.runner}) : 0u;
}

int r2d_game_region_outlined(const R2dGameRegionCfg *args)
{
    R2dGameRegionCfg region = *args;
    region.runner = &s_editor.runner;
    region.lens = editor_lens();
    return game_region_outline(&region);
}

void r2d_game_editor_eyed(const R2dGameEditorCfg *args)
{
    EMBED_CALL(r2d_game_tree.eyed, R2dGameTreeCfg, .at = args->index, .every = args->every);
    s_editor.owed = 1u;
}

void r2d_game_editor_isolated(const R2dGameEditorCfg *args)
{
    (void)args;
    (void)EMBED_CALL(r2d_game_tree.isolated, R2dGameTreeCfg, .at = 0u);
    s_editor.owed = 1u;
}

void r2d_game_editor_eyes_opened(const R2dGameEditorCfg *args)
{
    (void)args;
    EMBED_CALL(r2d_game_tree.opened, R2dGameTreeCfg, .at = 0u);
    s_editor.owed = 1u;
}

unsigned long long r2d_scene_state_room(const R2dSceneStateCfg *args)
{
    return game_state_room(args);
}

int r2d_scene_state_written(const R2dSceneStateCfg *args)
{
    if ((s_editor.running == 0u) || (EMBED_CALL(r2d_game_tree.states, R2dGameTreeCfg, .at = 0u) == 0u))
    {
        return 0;
    }
    game_state_written(args);
    return 1;
}

int r2d_scene_state_read(const R2dSceneStateCfg *args)
{
    if ((s_editor.running == 0u) || (EMBED_CALL(r2d_game_tree.states, R2dGameTreeCfg, .at = 0u) == 0u))
    {
        return 0;
    }
    game_state_read(args);
    s_editor.owed = 1u;
    return 1;
}

void r2d_scene_options_switched(const R2dSceneOptionsCfg *args)
{
    game_options_switched(args);
    s_editor.owed = 1u;
}

// 1 where `name` is the key `key`
static int editor_key_is(const char *name, const char *key)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = key, .cap = 16u) != 0;
}

int r2d_game_editor_keyed(const R2dGameEditorCfg *args)
{
    const int inspected = game_inspector_keyed(
        &(GameInspectorCfg){.game = &s_editor.runner.play.game, .key = args->key, .name = args->name});
    (void)editor_taken(inspected == R2D_GAME_EDITOR_WRITTEN);
    if ((inspected != R2D_GAME_EDITOR_PASSED) || editor_listed())
    {
        return inspected;
    }
    if (editor_key_is(args->name, "L"))
    {
        EMBED_CALL(r2d_game_tree.handed, R2dGameTreeCfg, .at = REDDO2D_NONE, .every = 1);
        return R2D_GAME_EDITOR_TAKEN;
    }
    if (editor_key_is(args->name, "H"))
    {
        EMBED_CALL(r2d_scene_visibility.eyed, R2dGameEditorCfg, .index = R2D_GAME_EDITOR_NONE, .every = 1);
        return R2D_GAME_EDITOR_TAKEN;
    }
    if (editor_key_is(args->name, "Shift+H"))
    {
        r2d_game_editor_isolated(args);
        return R2D_GAME_EDITOR_TAKEN;
    }
    GameShapeCfg shape = editor_shape(args->key);
    shape.name = args->name;
    return game_live_plays(&(GameLiveCfg){.runner = NULL}) ? R2D_GAME_EDITOR_PASSED : game_shape_keyed(&shape);
}

// The commands that place the selected instance (game_editor.h). A place goes in through the write of a
// drag, as a push on the grid does (game_editor.c). A parent and its children go in through the write of a name
// (game_editor.h). The module takes no memory

// the commands, in the order of the menu
#define GAME_ALIGN_CENTER 0u
#define GAME_ALIGN_MOVE 1u
#define GAME_ALIGN_WITH 2u
#define GAME_ALIGN_VIEW 3u
#define GAME_ALIGN_TOGGLE 4u
#define GAME_ALIGN_COMMANDS 5u

static const char *const s_align_commands[GAME_ALIGN_COMMANDS] = {
    "center-on-children", "move-to-view", "align-with-view", "align-view-to-selected", "toggle-active-state"};

// a parent that goes to the middle of its children, with its new Transform in the room
typedef struct
{
    const Reddo2dGame *game;
    unsigned int index;
    Reddo2dTransform frame;
} GameAlignCenter;

// the place of the command `name` among the commands, GAME_ALIGN_COMMANDS where it is none of them
static unsigned int align_command(const char *name)
{
    unsigned int at = 0u;
    while ((at < GAME_ALIGN_COMMANDS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_align_commands[at],
                                                     .other = name, .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    return at;
}

// The Transform in the room of the parent `index` at the mean place of its children, into `center`. 1, or 0 where it
// has no child
static int align_centered(const GameAlignCfg *args, GameAlignCenter *center)
{
    const Reddo2dGame *const game = &args->runner->play.game;
    embed_i64 across = 0;
    embed_i64 down = 0;
    embed_i64 count = 0;
    for (unsigned int at = args->index; at < game->count.placements; at += 1u)
    {
        Reddo2dTransform child = {0};
        if ((game->placements[at].parent == args->index) &&
            game_nested_frame(&(GameNestedCfg){.index = at, .frame_out = &child}))
        {
            across += child.x;
            down += child.y;
            count += 1;
        }
    }
    *center = (GameAlignCenter){.game = game, .index = args->index};
    if ((count == 0) || !game_nested_frame(&(GameNestedCfg){.index = args->index, .frame_out = &center->frame}))
    {
        return 0;
    }
    // a mean lies between the places of the children, which have 32 bits
    center->frame.x = (embed_i32)(across / count);
    center->frame.y = (embed_i32)(down / count);
    return 1;
}

// The new place of the instance `at` inside its parent. The instance is the parent that moves or one of its children.
// 1, or 0 where a parent with no area gives no way back
static int align_center_edited(const void *context, unsigned int at, GameNestEdit *edit_out)
{
    // Explicit cast reads the context as the parent that goes to the middle
    const GameAlignCenter *const center = (const GameAlignCenter *)context;
    Reddo2dTransform child = {0};
    Reddo2dTransform local = {0};
    const int reads =
        (at == center->index)
            ? game_nested_local(&(GameNestedCfg){.index = at, .frame = &center->frame, .local_out = &local})
            : (game_nested_frame(&(GameNestedCfg){.index = at, .frame_out = &child}) &&
               reddo2d_transform.in(&(Reddo2dTransformCfg){.parent = &center->frame, .world = &child, .out = &local}));
    const Reddo2dTransform before = {.x = center->game->placements[at].x, .y = center->game->placements[at].y};
    const Reddo2dTransform now = {.x = local.x, .y = local.y};
    EMBED_CALL(game_nest_line_moved, GameNestLineCfg, .now = &now, .before = &before, .edit_out = edit_out);
    return reads;
}

// The instance put at the middle of the Scene, with the turn 0 where `turned` is 1. A group goes there by one way, with
// its gizmo at that middle
static int align_moved(const GameAlignCfg *args, int turned)
{
    long long x = 0LL;
    long long y = 0LL;
    // a place of the camera is inside the places of a room, and a double holds it whole
    const int placed = EMBED_CALL(game_camera_middle, GameCameraCfg, .x_out = &x, .y_out = &y);
    const double value[GAME_TOOL_VALUES] = {[GAME_TOOL_X] = (double)x, [GAME_TOOL_Y] = (double)y};
    const unsigned int written = (1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y) | (turned ? (1u << GAME_TOOL_ANGLE) : 0u);
    const GameToolCfg tool = {.runner = args->runner,
                              .index = args->index,
                              .key = args->key,
                              .value = value,
                              .written = written,
                              .drag = VIEW_DRAG_NONE};
    GamePose pose;
    const GameToolGroupCfg group = {.tool = &tool, .pose_out = &pose, .value = value, .turned = turned};
    return placed && (game_tool_group_pose(&group) ? game_tool_group_sent(&group) : game_tool_written(&tool));
}

// the middle of the Scene put at the instance
static int align_viewed(const GameAlignCfg *args)
{
    Reddo2dTransform frame = {0};
    long long x = 0LL;
    long long y = 0LL;
    int zoom = 0;
    if (!EMBED_CALL(game_camera_place, GameCameraCfg, .x_out = &x, .y_out = &y, .zoom_out = &zoom) ||
        !game_nested_frame(&(GameNestedCfg){.index = args->index, .frame_out = &frame}))
    {
        return 0;
    }
    const double place[3] = {(double)frame.x, (double)frame.y, (double)zoom};
    EMBED_CALL(game_camera_placed, GameCameraCfg, .place = place);
    return 1;
}

static int game_align_named(const GameAlignCfg *args)
{
    return align_command(args->name) < GAME_ALIGN_COMMANDS;
}

static int game_align_offered(const GameAlignCfg *args)
{
    if ((args->runner == NULL) || (args->index >= args->runner->play.game.count.placements))
    {
        return 0;
    }
    GameAlignCenter center;
    return (align_command(args->name) != GAME_ALIGN_CENTER) ||
           (!game_live_plays(&(GameLiveCfg){.runner = NULL}) && align_centered(args, &center));
}

static int game_align_commanded(const GameAlignCfg *args)
{
    if (!game_align_offered(args))
    {
        return 0;
    }
    GameAlignCenter center;
    switch (align_command(args->name))
    {
    case GAME_ALIGN_CENTER:
        return align_centered(args, &center) &&
               (EMBED_CALL(game_family_written, GameFamilyCfg, .game = center.game, .key = args->key,
                           .index = args->index, .edited = align_center_edited, .context = &center) == REDDO2D_READ);
    case GAME_ALIGN_MOVE:
        return align_moved(args, 0);
    case GAME_ALIGN_WITH:
        return align_moved(args, 1);
    case GAME_ALIGN_VIEW:
        return align_viewed(args);
    case GAME_ALIGN_TOGGLE:
        return game_inspector_toggled(&(GameInspectorCfg){.game = &args->runner->play.game, .key = args->key});
    default:
        return 0;
    }
}

// The light batches of the frame in the game editor (game_editor.h). The read takes the lamps and the
// caster edges that the last draw gave to the surface of the compositor. Two layers side by side are in one batch where
// each lamp and each edge acts on both or on neither.
//
// The table holds each row that the room can have, at a bound that the build knows. The counts of a row come once, at
// the read. The edges of the selected lamp come from the compositor at each show

// the most rows: for each layer of the room, a row of its batch and one for each light and each instance of the game
#define GAME_BATCH_ROWS (REDDO2D_ROOM_LAYERS * (1u + REDDO2D_LIGHTS + REDDO2D_INSTANCES))

// the runner opens one surface, the first
#define GAME_BATCH_SURFACE 0u

// one pixel in 16.16, as the edges of the compositor are floats
#define BATCH_ONE 65536.0f

// A row: its kind, a R2D_GAME_EDITOR_ROW_* kind, and its batch. For a lamp, its place among the lamps of the surface,
// and its light in the game. Then the counts of its tiles and of its edges
typedef struct
{
    unsigned int kind;
    unsigned int batch;
    unsigned int lamp;
    unsigned int light;
    unsigned int tiles;
    unsigned int edges;
} GameBatchRow;

// The batches of the last read. First whether they are open, and the bits of the layers of each batch with their count.
// Then the rows and their count. Then the selected row, R2D_GAME_EDITOR_NONE for none, and the count of its edges at
// the last show. Then the lens of that show. Last the runner of the read, NULL for none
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

static GameBatches s_batches = {.selected = R2D_GAME_EDITOR_NONE, .lens = {.scale = 1u, .shrink = 1u}};

// the first layer of the batch `batch`, whose bits are not 0
static unsigned int batch_first_layer(unsigned int batch)
{
    unsigned int layer = 0u;
    while (((s_batches.layers[batch] >> layer) & 1u) == 0u)
    {
        layer += 1u;
    }
    return layer;
}

// what the lamp `lamp` reaches on the batch `batch` into `reached`. 1, or 0 where it does not light the batch
static int batch_lamp_reached(unsigned int batch, unsigned int lamp, CompositorReached *reached)
{
    return EMBED_CALL(compositor_lamp.reached, CompositorReachedCfg, .compositor = &s_batches.runner->compositor,
                      .surface = GAME_BATCH_SURFACE, .lamp = lamp, .layer = batch_first_layer(batch),
                      .reached_out = reached);
}

// The bits of the layers of each batch. The bit `layer` of `apart` is 1 where a lamp or an edge acts on one of `layer`
// and the next layer and not on the other
static void batch_layers_read(const CompositorSurface *surface)
{
    embed_u32 apart = 0u;
    for (embed_u32 at = 0u; at < surface->lamps; at += 1u)
    {
        apart |= surface->lamp[at].layers ^ (surface->lamp[at].layers >> 1u);
    }
    for (embed_u32 at = 0u; at < surface->edges; at += 1u)
    {
        apart |= surface->edge[at].layers ^ (surface->edge[at].layers >> 1u);
    }
    s_batches.batches = 1u;
    s_batches.layers[0] = 1u << REDDO2D_LAYER_FAR;
    for (unsigned int layer = REDDO2D_LAYER_NEAR; layer < REDDO2D_ROOM_LAYERS; layer += 1u)
    {
        if (((apart >> (layer - 1u)) & 1u) != 0u)
        {
            s_batches.layers[s_batches.batches] = 0u;
            s_batches.batches += 1u;
        }
        s_batches.layers[s_batches.batches - 1u] |= 1u << layer;
    }
}

// 1 where the batch before or after `batch` is there and `lamp` does not light it
static int batch_lamp_parts(unsigned int batch, const CompositorLamp *lamp)
{
    const int before = (batch > 0u) && ((lamp->layers & s_batches.layers[batch - 1u]) == 0u);
    const int after = ((batch + 1u) < s_batches.batches) && ((lamp->layers & s_batches.layers[batch + 1u]) == 0u);
    return before || after;
}

// the row `row` kept, where the table has room
static void batch_row_kept(const GameBatchRow *row)
{
    if (s_batches.count < GAME_BATCH_ROWS)
    {
        s_batches.row[s_batches.count] = *row;
        s_batches.count += 1u;
    }
}

static void game_batch_turned(const GameBatchCfg *args)
{
    s_batches.open = (s_batches.open == 0u) ? 1u : 0u;
    game_batch_cleared(args);
}

static int game_batch_open(const GameBatchCfg *args)
{
    (void)args;
    return s_batches.open != 0u;
}

static void game_batch_cleared(const GameBatchCfg *args)
{
    (void)args;
    s_batches.count = 0u;
    s_batches.batches = 0u;
    s_batches.selected = R2D_GAME_EDITOR_NONE;
    s_batches.edges = 0u;
    s_batches.runner = NULL;
}

static void game_batch_read(const GameBatchCfg *args)
{
    if (s_batches.open == 0u)
    {
        return;
    }
    const Reddo2dScene *const scene = &args->runner->play.scene;
    const CompositorSurface *const surface = &args->runner->compositor.surface[GAME_BATCH_SURFACE];
    s_batches.runner = args->runner;
    s_batches.count = 0u;
    batch_layers_read(surface);
    for (unsigned int batch = 0u; batch < s_batches.batches; batch += 1u)
    {
        batch_row_kept(&(GameBatchRow){.kind = R2D_GAME_EDITOR_ROW_BATCH, .batch = batch});
        for (embed_u32 lamp = 0u; lamp < surface->lamps; lamp += 1u)
        {
            CompositorReached reached;
            if (!batch_lamp_reached(batch, lamp, &reached))
            {
                continue;
            }
            // the low word of the key of a lamp is its place in the gather
            const embed_u32 gathered = (embed_u32)(scene->lamp_order[lamp] & 0xffffffffu);
            batch_row_kept(
                &(GameBatchRow){.kind = batch_lamp_parts(batch, &surface->lamp[lamp]) ? R2D_GAME_EDITOR_ROW_PARTS
                                                                                      : R2D_GAME_EDITOR_ROW_LAMP,
                                .batch = batch,
                                .lamp = lamp,
                                .light = scene->lamp_light[gathered],
                                // the sides of a rectangle of tiles are 0 or more
                                .tiles = (unsigned int)reached.tiles.width * (unsigned int)reached.tiles.height,
                                .edges = reached.edges});
        }
    }
    const int kept =
        (s_batches.selected < s_batches.count) && (s_batches.row[s_batches.selected].kind != R2D_GAME_EDITOR_ROW_BATCH);
    s_batches.selected = kept ? s_batches.selected : R2D_GAME_EDITOR_NONE;
}

// the value of the row of the batch `batch`: its number, then the word of each of its layers
static unsigned int batch_value(unsigned int batch, char *value)
{
    VerbaLinea line = mmgr_line_over(value, R2D_GAME_EDITOR_VALUE_BYTES);
    mmgr_line_decimal(&line, batch, 1u);
    for (unsigned int layer = 0u; layer < REDDO2D_ROOM_LAYERS; layer += 1u)
    {
        if (((s_batches.layers[batch] >> layer) & 1u) != 0u)
        {
            mmgr_line_ch(&line, ' ');
            mmgr_line_put(&line, reddo2d_room_layers[layer]);
        }
    }
    // a value is shorter than R2D_GAME_EDITOR_VALUE_BYTES, which an unsigned int holds
    return (unsigned int)mmgr_line_finish(&line);
}

// the value of the row `row` of a lamp: the kind of its light, then the counts of its tiles and of its edges
static unsigned int batch_lamp_value(const GameBatchRow *row, char *value)
{
    const Reddo2dLight *const light = &s_batches.runner->play.game.lights[row->light];
    VerbaLinea line = mmgr_line_over(value, R2D_GAME_EDITOR_VALUE_BYTES);
    command_line_message_put(&(MessageCfg){.id = "r2d.batch-lamp",
                                           .out = &line,
                                           .names = (const char *const[]){"kind"},
                                           .values = &reddo2d_light_kinds[light->kind],
                                           .count = 1u,
                                           .number_names = (const char *const[]){"tiles", "edges"},
                                           .numbers = (const unsigned long long[]){row->tiles, row->edges},
                                           .number_count = 2u});
    // a value is shorter than R2D_GAME_EDITOR_VALUE_BYTES, which an unsigned int holds
    return (unsigned int)mmgr_line_finish(&line);
}

static int game_batch_row(const GameBatchCfg *args)
{
    if (args->index >= s_batches.count)
    {
        return 0;
    }
    const GameBatchRow *const row = &s_batches.row[args->index];
    const int headed = row->kind == R2D_GAME_EDITOR_ROW_BATCH;
    R2dGameEditorRow *const out = args->row_out;
    *out = (R2dGameEditorRow){.key = headed ? command_line_message("r2d.batch")
                                            : s_batches.runner->play.game.lights[row->light].name,
                              .kind = row->kind};
    out->length = headed ? batch_value(row->batch, out->value) : batch_lamp_value(row, out->value);
    return 1;
}

static int game_batch_pressed(const GameBatchCfg *args)
{
    const unsigned int before = s_batches.selected;
    const int lamp = (args->index < s_batches.count) && (s_batches.row[args->index].kind != R2D_GAME_EDITOR_ROW_BATCH);
    s_batches.selected = (lamp && (args->index != before)) ? args->index : R2D_GAME_EDITOR_NONE;
    return s_batches.selected != before;
}

// The place `place` of the drawn view on the frame, across, or down where `axis` is 1. The place is in 16.16 of a
// pixel. A pixel of the room has as many pixels of the drawn view as the scale of the draw
static int batch_framed(long long place, unsigned int axis)
{
    // rounded up, as the lens rounds down
    const long long way = -game_lens_floored(-place, (long long)s_batches.runner->fit.drawn);
    return game_lens_pixels(&s_batches.lens, way, axis);
}

// the rectangle of the tiles `tiles` of the drawn view on the frame
static CompositorRect batch_tiles_framed(const CompositorRect *tiles)
{
    // a count of tiles times a side is a place of a raster, far inside an int
    const long long side = REDDO2D_FIXED((int)COMPOSITOR_TILE);
    const int left = batch_framed(tiles->x * side, 0u);
    const int top = batch_framed(tiles->y * side, 1u);
    return (CompositorRect){left, top, batch_framed((tiles->x + tiles->width) * side, 0u) - left,
                            batch_framed((tiles->y + tiles->height) * side, 1u) - top};
}

static void game_batch_shown(const GameBatchCfg *args)
{
    R2dGameEditorShown *const shown = args->shown_out;
    shown->batching = s_batches.open;
    shown->batch_row = s_batches.selected;
    shown->batch_edges = 0u;
    shown->batch_tiles = (CompositorRect){0, 0, 0, 0};
    shown->batch_frame = (CompositorRect){0, 0, 0, 0};
    s_batches.edges = 0u;
    s_batches.lens = *args->lens;
    if (s_batches.open == 0u)
    {
        return;
    }
    shown->rows = s_batches.count;
    shown->editing = R2D_GAME_EDITOR_NONE;
    shown->field_length = 0u;
    shown->field_refusal = NULL;
    CompositorReached reached;
    if ((s_batches.selected != R2D_GAME_EDITOR_NONE) &&
        batch_lamp_reached(s_batches.row[s_batches.selected].batch, s_batches.row[s_batches.selected].lamp, &reached))
    {
        shown->batch_tiles = reached.tiles;
        shown->batch_frame = batch_tiles_framed(&reached.tiles);
        shown->batch_edges = reached.edges;
        s_batches.edges = reached.edges;
    }
}

int r2d_game_editor_batching(const R2dGameEditorCfg *args)
{
    (void)args;
    return s_batches.open != 0u;
}

int r2d_game_editor_edge(const R2dGameEditorCfg *args)
{
    if ((s_batches.selected == R2D_GAME_EDITOR_NONE) || (args->index >= s_batches.edges))
    {
        return 0;
    }
    const Compositor *const compositor = &s_batches.runner->compositor;
    const CompositorEdge *const edge =
        &compositor->surface[GAME_BATCH_SURFACE].edge[compositor->lane[0].edge_reaching[args->index]];
    // an edge of a room lies far inside an int, and thus its place in 16.16 fits 64 bits
    *args->body_out = (R2dGameEditorBody){.x0 = batch_framed((long long)(edge->x0 * BATCH_ONE), 0u),
                                          .y0 = batch_framed((long long)(edge->y0 * BATCH_ONE), 1u),
                                          .x1 = batch_framed((long long)(edge->x1 * BATCH_ONE), 0u),
                                          .y1 = batch_framed((long long)(edge->y1 * BATCH_ONE), 1u),
                                          .kind = R2D_GAME_EDITOR_EDGE};
    return 1;
}

// The bodies of the physics of the room in the game editor (game_editor.h). The read asks the world to put
// each ragdoll at the pose of its instance, then keeps a box for each instance with a mask. A ragdoll then gives a bone
// for each point with a parent, and two limits for each joint with a range. The table holds each body that the room can
// have, at a bound that the build knows

// the most bodies: a box for each instance, then a bone and two limits for each point of each ragdoll
#define GAME_BODY_MOST (REDDO2D_INSTANCES + (REDDO2D_RAGDOLLS * PHYSICS_POINTS * 3u))

// A body in 16.16 of the room: its two ends or its corners, and its kind, a R2D_GAME_EDITOR_* kind. Then the placement
// of its instance
typedef struct
{
    embed_i32 x0;
    embed_i32 y0;
    embed_i32 x1;
    embed_i32 y1;
    unsigned int kind;
    unsigned int placement;
} GameBody;

// the bodies of the last read and their count
typedef struct
{
    GameBody body[GAME_BODY_MOST];
    unsigned int count;
} GameBodies;

static GameBodies s_bodies = {.count = 0u};

// the body `body` kept, where the table has room
static void body_kept(const GameBody *body)
{
    if (s_bodies.count < GAME_BODY_MOST)
    {
        s_bodies.body[s_bodies.count] = *body;
        s_bodies.count += 1u;
    }
}

// the place at the share `share` of the way from `before` to `after`
static embed_i32 body_between(embed_i32 before, embed_i32 after, embed_i32 share)
{
    // the share is below 65536, and thus the place lies between two numbers of 32 bits
    return before + (embed_i32)((((embed_i64)after - before) * share) / REDDO2D_FIXED(1));
}

// The bones and the limits of the ragdoll of the row `row` of `world`, at the share `share` of its step. A ragdoll that
// has no pose gives none
static void body_ragdoll_kept(Reddo2dWorld *world, unsigned int row, embed_i32 share)
{
    const unsigned int at = world->ragdoll[row];
    if ((at == REDDO2D_NONE) || (world->ragdoll_live[at] == NULL))
    {
        return;
    }
    PhysicsRagdoll *const ragdoll = &world->ragdolls[at];
    const unsigned int placement = world->placement[row];
    embed_i32 spans[PHYSICS_POINTS * 4u];
    const int mirrored = (world->image_xscale[row] < 0) != (world->image_yscale[row] < 0);
    EMBED_CALL(physics_ragdoll.spanned, PhysicsCfg, .ragdoll = ragdoll, .mirrored = mirrored, .spans_out = spans);
    const unsigned int count = (ragdoll->count < PHYSICS_POINTS) ? ragdoll->count : PHYSICS_POINTS;
    for (unsigned int point = 0u; point < count; point += 1u)
    {
        const unsigned int parent = ragdoll->parent[point];
        if (parent >= point)
        {
            continue;
        }
        const embed_i32 joint_x = body_between(ragdoll->x_previous[parent], ragdoll->x[parent], share);
        const embed_i32 joint_y = body_between(ragdoll->y_previous[parent], ragdoll->y[parent], share);
        const embed_i32 end_x = body_between(ragdoll->x_previous[point], ragdoll->x[point], share);
        const embed_i32 end_y = body_between(ragdoll->y_previous[point], ragdoll->y[point], share);
        body_kept(&(GameBody){joint_x, joint_y, end_x, end_y, R2D_GAME_EDITOR_BONE, placement});
        if (((ragdoll->limited >> point) & 1u) != 0u)
        {
            // the limits go with their joint, whose way in one step fits 32 bits
            const embed_i32 *const span = &spans[4u * point];
            const embed_i32 x = joint_x - ragdoll->x[parent];
            const embed_i32 y = joint_y - ragdoll->y[parent];
            body_kept(&(GameBody){joint_x, joint_y, span[0] + x, span[1] + y, R2D_GAME_EDITOR_LIMIT, placement});
            body_kept(&(GameBody){joint_x, joint_y, span[2] + x, span[3] + y, R2D_GAME_EDITOR_LIMIT, placement});
        }
    }
}

static void game_body_cleared(const GameBodyCfg *args)
{
    (void)args;
    s_bodies.count = 0u;
}

static void game_body_read(const GameBodyCfg *args)
{
    Reddo2dWorld *const world = args->world;
    s_bodies.count = 0u;
    const embed_i32 share = args->live ? args->share : REDDO2D_FIXED(1);
    if (!args->live)
    {
        EMBED_CALL(reddo2d_world.posed, Reddo2dWorldCfg, .world = world);
    }
    for (unsigned int row = 0u; row < world->count; row += 1u)
    {
        if (!REDDO2D_ACTIVE(world->flags[row]))
        {
            continue;
        }
        PhysicsBox box;
        EMBED_CALL(reddo2d_world.boxed, Reddo2dWorldCfg, .world_read = world, .row = row,
                   .x = body_between(world->xprevious[row], world->x[row], share),
                   .y = body_between(world->yprevious[row], world->y[row], share), .box_out = &box);
        if ((box.right > box.left) && (box.bottom > box.top))
        {
            body_kept(
                &(GameBody){box.left, box.top, box.right, box.bottom, R2D_GAME_EDITOR_BOX, world->placement[row]});
        }
        body_ragdoll_kept(world, row, share);
    }
}

static int game_body_body(const GameBodyCfg *args)
{
    if (args->index >= s_bodies.count)
    {
        return 0;
    }
    const GameBody *const body = &s_bodies.body[args->index];
    *args->body_out = (R2dGameEditorBody){
        .x0 = game_lens_across(&args->lens, body->x0),
        .y0 = game_lens_down(&args->lens, body->y0),
        .x1 = game_lens_across(&args->lens, body->x1),
        .y1 = game_lens_down(&args->lens, body->y1),
        .kind = body->kind,
        .hidden = EMBED_CALL(r2d_game_tree.unseen, R2dGameTreeCfg, .index = body->placement) ? 1u : 0u};
    return 1;
}

static void game_body_shown(const GameBodyCfg *args)
{
    args->shown_out->bodies = s_bodies.count;
}

// The camera of the Scene (game_editor.h), with the calls of the editor that move it (game_editor.h).
// Its state is one static record, as that of the play is (game_editor.c).
//
// The camera keeps the place of the room at the middle of the Scene. Thus a new size of the panel shows more of the
// room on each side alike. The top left of the frame is a whole pixel of the raster, and no line of the room blurs

// the largest whole zoom, and the largest zoom that a frame of the selection takes
#define CAMERA_NEAREST 64
#define CAMERA_FRAMED 16

// the most pixels of the raster that a zoom below 1 averages for the Scene
#define CAMERA_PIXELS (1ULL << 25u)

// the least and the greatest place of a room, in 16.16
#define CAMERA_LEAST (-32768LL * REDDO2D_FIXED(1))
#define CAMERA_MOST (32767LL * REDDO2D_FIXED(1))

// half of the side that a row with no box takes in a frame of the selection, in 16.16
#define CAMERA_POINT ((long long)REDDO2D_FIXED(16))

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

// the shares of a zoom below 1, the largest share first
static const int s_shares[] = {8, 6, 4, 3, 2};
#define CAMERA_SHARES ((unsigned int)(sizeof(s_shares) / sizeof(s_shares[0])))

static GameCamera s_camera = {.nearest = CAMERA_NEAREST, .farthest = 8};

// a mark for each instance that a command of the camera takes
static unsigned char s_camera_marks[REDDO2D_INSTANCES];

// the zoom above the whole zoom `zoom`: one more, or a quarter more where that is more
static int camera_above(int zoom)
{
    const int quarter = zoom / 4;
    return zoom + ((quarter > 1) ? quarter : 1);
}

// The next zoom from `zoom` toward the room, inside the limit of the game
static int camera_nearer(int zoom)
{
    if (zoom >= 1)
    {
        const int above = camera_above(zoom);
        return (above > s_camera.nearest) ? s_camera.nearest : above;
    }
    for (unsigned int at = 0u; at < CAMERA_SHARES; at += 1u)
    {
        if (s_shares[at] < -zoom)
        {
            return -s_shares[at];
        }
    }
    return 1;
}

// The next zoom from `zoom` away from the room, inside the limit of the game
static int camera_farther(int zoom)
{
    if (zoom > 1)
    {
        int below = 1;
        while (camera_above(below) < zoom)
        {
            below = camera_above(below);
        }
        return below;
    }
    const int share = (zoom < 0) ? -zoom : 1;
    for (unsigned int at = CAMERA_SHARES; at > 0u; at -= 1u)
    {
        if ((s_shares[at - 1u] > share) && (s_shares[at - 1u] <= s_camera.farthest))
        {
            return -s_shares[at - 1u];
        }
    }
    return zoom;
}

// the scale of the raster and the share of the frame at the zoom `zoom`
static GameLens camera_lens(int zoom)
{
    // a zoom is a small number, and a share has no sign
    return (GameLens){.scale = (zoom > 1) ? (unsigned int)zoom : 1u, .shrink = (zoom < -1) ? (unsigned int)-zoom : 1u};
}

// The place of the room at the left or the top of a raster of `pixels` pixels at `scale`, whose middle is `middle`. The
// middle first moves inside the places of a room, and the start is a whole pixel of the raster
static long long camera_start(long long *middle, unsigned int pixels, unsigned int scale)
{
    const long long half = ((long long)pixels * REDDO2D_FIXED(1)) / (2LL * scale);
    const long long least = CAMERA_LEAST + half;
    const long long most = CAMERA_MOST - half;
    const long long inside = (*middle < least) ? least : ((*middle > most) ? most : *middle);
    *middle = (least > most) ? 0LL : inside;
    const long long center = game_lens_floored((*middle * scale) + (REDDO2D_FIXED(1) / 2), REDDO2D_FIXED(1));
    const long long left = (center - (long long)(pixels / 2u)) * REDDO2D_FIXED(1);
    const long long start = game_lens_floored(left, (long long)scale);
    return (start < CAMERA_LEAST) ? CAMERA_LEAST : start;
}

// The camera begun on the view of the game: its middle, at the largest whole scale that fits the Scene inside the
// margin
static void camera_begun(const GameCameraCfg *args)
{
    const Reddo2dWorld *const world = &args->runner->world;
    const unsigned int margins = 2u * args->margin;
    const unsigned int fit = EMBED_CALL(reddo2d_runner.scale, Reddo2dRunnerCfg, .runner_read = args->runner,
                                        .width = (args->width > margins) ? (args->width - margins) : 1u,
                                        .height = (args->height > margins) ? (args->height - margins) : 1u);
    s_camera.zoom = (fit > (unsigned int)s_camera.nearest) ? s_camera.nearest : (int)fit;
    s_camera.x = (long long)world->view_x + (world->view_width / 2);
    s_camera.y = (long long)world->view_y + (world->view_height / 2);
}

// The box of the instance `index` in 16.16 of the room, as left, top, right and bottom. It is the mask of the instance,
// or a square about its place where it has none. 1, or 0 where the instance does not live
static int camera_box(const Reddo2dWorld *world, unsigned int index, long long box[4])
{
    const unsigned int row = game_live_row(&(GameLiveCfg){.index = index});
    if (row == REDDO2D_NONE)
    {
        return 0;
    }
    PhysicsBox mask;
    EMBED_CALL(reddo2d_world.boxed, Reddo2dWorldCfg, .world_read = world, .row = row, .x = world->x[row],
               .y = world->y[row], .box_out = &mask);
    const int masked = (mask.right > mask.left) && (mask.bottom > mask.top);
    box[0] = masked ? (long long)mask.left : ((long long)world->x[row] - CAMERA_POINT);
    box[1] = masked ? (long long)mask.top : ((long long)world->y[row] - CAMERA_POINT);
    box[2] = masked ? (long long)mask.right : ((long long)world->x[row] + CAMERA_POINT);
    box[3] = masked ? (long long)mask.bottom : ((long long)world->y[row] + CAMERA_POINT);
    return 1;
}

// The box round each instance that the camera follows, as camera_box gives one. 1, or 0 with none that lives
static int camera_followed(const Reddo2dRunner *runner, long long box[4])
{
    int lives = 0;
    for (unsigned int at = 0u; at < runner->play.game.count.placements; at += 1u)
    {
        long long own[4];
        if (game_tree_follows(at) && camera_box(&runner->world, at, own))
        {
            box[0] = (lives && (box[0] < own[0])) ? box[0] : own[0];
            box[1] = (lives && (box[1] < own[1])) ? box[1] : own[1];
            box[2] = (lives && (box[2] > own[2])) ? box[2] : own[2];
            box[3] = (lives && (box[3] > own[3])) ? box[3] : own[3];
            lives = 1;
        }
    }
    return lives;
}

// The instances of the active row with the instance `index` marked as those that the camera follows. They are the
// selected ones, or the one instance that carries the light of the row
static void camera_marked(const GameCameraCfg *args)
{
    const unsigned int count = args->runner->play.game.count.placements;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // while the row of a light is the active one, no instance is in the selection
        const int takes = (at == args->index) || r2d_game_picks.has(&(R2dGamePicksCfg){.index = at});
        s_camera_marks[at] = takes ? 1u : 0u;
    }
    game_tree_followed(s_camera_marks);
}

// the camera put with its middle at the middle of `box`
static void camera_centered(const long long box[4])
{
    s_camera.x = (box[0] + box[2]) / 2LL;
    s_camera.y = (box[1] + box[3]) / 2LL;
}

// 1 where `box` covers half of the Scene of the last look at most, on each axis, at the zoom `zoom`
static int camera_fits(const long long box[4], int zoom)
{
    const GameLens lens = camera_lens(zoom);
    return ((2LL * game_lens_pixels(&lens, box[2] - box[0], 0u)) <= (long long)s_camera.width) &&
           ((2LL * game_lens_pixels(&lens, box[3] - box[1], 1u)) <= (long long)s_camera.height);
}

// the camera put on `box`, at the largest zoom that shows it in half of the Scene
static void camera_framed(const long long box[4])
{
    camera_centered(box);
    int zoom = -s_shares[0];
    int nearer = camera_nearer(zoom);
    while ((nearer != zoom) && (nearer <= CAMERA_FRAMED) && camera_fits(box, nearer))
    {
        zoom = nearer;
        nearer = camera_nearer(zoom);
    }
    s_camera.zoom = (zoom < -s_camera.farthest) ? -s_camera.farthest : zoom;
}

static void game_camera_cleared(const GameCameraCfg *args)
{
    (void)args;
    s_camera = (GameCamera){.nearest = CAMERA_NEAREST, .farthest = s_shares[0]};
}

static void game_camera_looked(const GameCameraCfg *args)
{
    if (s_camera.zoom == 0)
    {
        camera_begun(args);
    }
    long long box[4];
    if ((s_camera.locked != 0u) && camera_followed(args->runner, box))
    {
        camera_centered(box);
    }
    GameLens lens = camera_lens(s_camera.zoom);
    const unsigned long long pixels = (unsigned long long)args->width * args->height;
    while ((lens.shrink > 1u) && ((pixels * lens.shrink * lens.shrink) > CAMERA_PIXELS))
    {
        lens.shrink -= 1u;
    }
    if (s_camera.zoom < 0)
    {
        // a share is a small number, and thus it fits an int
        s_camera.zoom = (lens.shrink > 1u) ? -(int)lens.shrink : 1;
    }
    const unsigned int across = args->width * lens.shrink;
    const unsigned int down = args->height * lens.shrink;
    lens.x = camera_start(&s_camera.x, across, lens.scale);
    lens.y = camera_start(&s_camera.y, down, lens.scale);
    s_camera.lens = lens;
    s_camera.width = args->width;
    s_camera.height = args->height;
    *args->lens_out = lens;
    // the start of a frame lies inside the places of a room, which 16.16 holds
    *args->seen_out =
        (Reddo2dRunnerSeen){.x = (embed_i32)lens.x, .y = (embed_i32)lens.y, .width = across, .height = down};
}

static int game_camera_refused(const GameCameraCfg *args)
{
    (void)args;
    const int zoom = s_camera.zoom;
    if (zoom > 1)
    {
        s_camera.zoom = camera_farther(zoom);
        s_camera.nearest = s_camera.zoom;
        return 1;
    }
    if (zoom < 0)
    {
        s_camera.zoom = camera_nearer(zoom);
        s_camera.farthest = (s_camera.zoom < 0) ? -s_camera.zoom : 1;
        return 1;
    }
    return 0;
}

int game_camera_place(const GameCameraCfg *args)
{
    *args->x_out = s_camera.x;
    *args->y_out = s_camera.y;
    *args->zoom_out = s_camera.zoom;
    return s_camera.zoom != 0;
}

static void game_camera_placed(const GameCameraCfg *args)
{
    // the clamps keep each number inside its type
    const int zoom = (int)arith_clamp(args->place[2], -(double)s_shares[0], (double)CAMERA_NEAREST);
    if ((zoom == 0) || (zoom == -1))
    {
        return;
    }
    s_camera.x = (long long)arith_clamp(args->place[0], (double)CAMERA_LEAST, (double)CAMERA_MOST);
    s_camera.y = (long long)arith_clamp(args->place[1], (double)CAMERA_LEAST, (double)CAMERA_MOST);
    s_camera.zoom = zoom;
    s_camera.locked = 0u;
}

int game_camera_middle(const GameCameraCfg *args)
{
    if (s_camera.zoom == 0)
    {
        return 0;
    }
    *args->x_out = s_camera.x >> REDDO2D_FIXED_SHIFT;
    *args->y_out = s_camera.y >> REDDO2D_FIXED_SHIFT;
    return 1;
}

static int game_camera_named(const GameCameraCfg *args)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = GAME_CAMERA_LOCK, .cap = LABEL_MAX_LEN) ||
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = GAME_CAMERA_FRAME, .cap = LABEL_MAX_LEN);
}

static int game_camera_commanded(const GameCameraCfg *args)
{
    if (!game_camera_named(args))
    {
        return 0;
    }
    const int locks =
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = GAME_CAMERA_LOCK, .cap = LABEL_MAX_LEN);
    const int unlocks = locks && (s_camera.locked != 0u);
    s_camera.locked = 0u;
    if (unlocks || (args->runner == NULL) || (s_camera.zoom == 0))
    {
        return 1;
    }
    const Reddo2dWorld *const world = &args->runner->world;
    if ((args->kind != R2D_GAME_TREE_INSTANCE) && (args->kind != R2D_GAME_TREE_CARRIED))
    {
        camera_framed((const long long[4]){0LL, 0LL, world->room_width, world->room_height});
        return 1;
    }
    long long box[4];
    camera_marked(args);
    if (camera_followed(args->runner, box))
    {
        camera_framed(box);
        s_camera.locked = locks ? 1u : 0u;
    }
    return 1;
}

void r2d_game_editor_panned(const R2dGameEditorCfg *args)
{
    if (s_camera.zoom == 0)
    {
        return;
    }
    s_camera.locked = 0u;
    s_camera.x -= game_lens_way(&s_camera.lens, args->x);
    s_camera.y -= game_lens_way(&s_camera.lens, args->y);
}

void r2d_game_editor_zoomed(const R2dGameEditorCfg *args)
{
    if (s_camera.zoom == 0)
    {
        return;
    }
    const GameLens before = camera_lens(s_camera.zoom);
    const int steps = (args->steps < 0) ? -args->steps : args->steps;
    for (int step = 0; step < steps; step += 1)
    {
        s_camera.zoom = (args->steps > 0) ? camera_nearer(s_camera.zoom) : camera_farther(s_camera.zoom);
    }
    const GameLens after = camera_lens(s_camera.zoom);
    // the sides of the Scene are far inside an int
    const long long across = (long long)args->x - (long long)(s_camera.width / 2u);
    const long long down = (long long)args->y - (long long)(s_camera.height / 2u);
    if (s_camera.locked == 0u)
    {
        s_camera.x += game_lens_way(&before, across) - game_lens_way(&after, across);
        s_camera.y += game_lens_way(&before, down) - game_lens_way(&after, down);
    }
}

// Cut, Copy, Paste, Duplicate and Delete of an instance (game_editor.h). The clipboard is a static block, as
// that of the keys is (ui/r2d/skeleton/skeleton_editor.c). A duplicate takes a block on the temporary tier,
// and the clipboard stays.
//
// A paste goes in as one replace after the last instance, as a new instance does (game_editor.c). A parent with no name
// gets one with a second replace of the same drag, and thus one undo takes back both.
//
// Paste keeps each top where it is in the room, and so does Paste as Child (Keep World Transform). Paste as Child (Keep
// Local Transform) keeps the values of its line. A duplicate keeps its parent too

// the commands, in the order of the menu
#define GAME_COPY_CUT 0u
#define GAME_COPY_COPY 1u
#define GAME_COPY_PASTE 2u
#define GAME_COPY_CHILD_WORLD 3u
#define GAME_COPY_CHILD_LOCAL 4u
#define GAME_COPY_DUPLICATE 5u
#define GAME_COPY_DELETE 6u
#define GAME_COPY_COMMANDS 7u

static const char *const s_copy_commands[GAME_COPY_COMMANDS] = {
    "cut", "copy", "paste", "paste-as-child-world", "paste-as-child-local", "duplicate", "delete"};

// what a top of a block keeps: its place in the room, the values of its line, or its line with its parent
#define COPY_WORLD 0u
#define COPY_LOCAL 1u
#define COPY_LINE 2u

// The write of a command: its call, its block, and the new name of each line. `keeps` is a COPY_* value. `parent` is
// the new parent of the tops, and `over` is the name of that parent. `named` is 1 where its line gets that name.
//
// `first` is the first instance that goes out with Delete. Then comes the cell of the text with its room
typedef struct
{
    const GameCopyCfg *args;
    const GameCopyBlock *block;
    char (*names)[REDDO2D_CHAIN_BYTES];
    unsigned int keeps;
    unsigned int parent;
    char over[REDDO2D_CHAIN_BYTES];
    unsigned int named;
    unsigned int first;
    char *put;
    size_t room;
    GameReplace replace;
} GameCopyEntry;

// the clipboard, which lasts from one copy to the next
static GameCopyBlock s_clipboard;

// the place of each instance among the instances of the new text
static unsigned int s_copy_places[REDDO2D_INSTANCES];

// 1 for each instance that goes out with Delete, or for each one of the new text that a paste selects
static unsigned char s_copy_marks[REDDO2D_INSTANCES];

// the place of the command `name` among the commands, GAME_COPY_COMMANDS where it is none of them
static unsigned int copy_command(const char *name)
{
    unsigned int at = 0u;
    while ((at < GAME_COPY_COMMANDS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_copy_commands[at],
                                                    .other = name, .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    return at;
}

static int game_copy_named(const GameCopyCfg *args)
{
    return copy_command(args->name) < GAME_COPY_COMMANDS;
}

static int game_copy_offered(const GameCopyCfg *args)
{
    const unsigned int command = copy_command(args->name);
    if ((args->game == NULL) || (command == GAME_COPY_COMMANDS))
    {
        return 0;
    }
    const int pastes = (command >= GAME_COPY_PASTE) && (command <= GAME_COPY_CHILD_LOCAL);
    const int picked = args->index < args->game->count.placements;
    return (picked || (command == GAME_COPY_PASTE)) && (!pastes || (s_clipboard.count != 0u));
}

static int game_copy_kept(const GameCopyCfg *args)
{
    return (copy_command(args->name) == GAME_COPY_COPY) && game_copy_offered(args) &&
           EMBED_CALL(game_copy_block_read, GameCopyBlockCfg, .game = args->game, .key = args->key,
                      .index = args->index, .block_out = &s_clipboard);
}

// 1 where `game` has the object `name`
static int copy_object_found(const Reddo2dGame *game, const char *name)
{
    unsigned int at = 0u;
    while ((at < game->count.objects) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = game->objects[at].name,
                                                     .other = name, .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    return at < game->count.objects;
}

// 1 where `game` has the object of each line of `block`. A block can come from another game
static int copy_objects_found(const Reddo2dGame *game, const GameCopyBlock *block)
{
    int found = 1;
    for (unsigned int line = 0u; found && (line < block->count); line += 1u)
    {
        Reddo2dGameKey keys[REDDO2D_GAME_KEYS];
        unsigned int count = 0u;
        const int reads =
            EMBED_CALL(reddo2d_game.keys, Reddo2dGameCfg, .text = block->text, .length = block->length,
                       .at = block->lines[line].at, .keys_out = keys, .keys_count_out = &count) == REDDO2D_READ;
        if (!reads || (count == 0u) || (keys[0].at == REDDO2D_NONE))
        {
            return 0;
        }
        char object[REDDO2D_CHAIN_BYTES];
        VerbaLinea name = mmgr_line_over(object, sizeof(object));
        mmgr_line_put_n(&name, block->text + keys[0].at, keys[0].length);
        found = (mmgr_line_finish(&name) != 0ULL) && copy_object_found(game, object);
    }
    return found;
}

// the bytes of the line of the new parent put onto the room, inside the call that reads the text
static void copy_measured(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the command
    GameCopyEntry *const entry = (GameCopyEntry *)args->context;
    const unsigned int at = entry->args->game->placements[entry->parent].at;
    if ((args->length <= REDDO2D_FILE_BYTES) && (at < args->length))
    {
        // the length is REDDO2D_FILE_BYTES at most, as tested
        const unsigned int end = EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text,
                                            .length = (unsigned int)args->length, .at = at);
        entry->room += end - at;
    }
}

// The changes of the line `line` of the block into `edit`. A child gets the new name of its parent. A top gets the new
// parent, and the values that keep it at its place in the room
static void copy_line_edited(const GameCopyEntry *entry, unsigned int line, GameNestEdit *edit)
{
    const GameCopyLine *const from = &entry->block->lines[line];
    const int top = from->up == REDDO2D_NONE;
    edit->name = (entry->names[line][0] != '\0') ? entry->names[line] : NULL;
    edit->parented = (top && (entry->keeps == COPY_LINE)) ? 0u : 1u;
    edit->parent = top ? ((entry->parent != REDDO2D_NONE) ? entry->over : NULL) : entry->names[from->up];
    Reddo2dTransform inside = {0};
    if (top && (entry->keeps == COPY_WORLD) &&
        game_nested_inside(&(GameNestedCfg){.index = entry->parent, .frame = &from->frame, .local_out = &inside}))
    {
        EMBED_CALL(game_nest_line_moved, GameNestLineCfg, .now = &inside, .before = &from->local, .edit_out = edit);
    }
}

// The lines of the block with their changes built into the cell, each after a line end, inside the call that reads the
// text. They go in after the last instance, or after the statement `game` of a file with none
static void copy_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the command
    GameCopyEntry *const entry = (GameCopyEntry *)args->context;
    const Reddo2dGame *const game = entry->args->game;
    const GameCopyBlock *const block = entry->block;
    const Reddo2dHeadPlace *const head = &game->head[REDDO2D_HEAD_GAME];
    const Reddo2dPlacement *const last =
        (game->count.placements != 0u) ? &game->placements[game->count.placements - 1u] : NULL;
    const unsigned int at = (last != NULL) ? last->at : head->at;
    if ((args->length > REDDO2D_FILE_BYTES) || (at >= args->length))
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    int reads = 1;
    for (unsigned int line = 0u; reads && (line < block->count); line += 1u)
    {
        GameNestEdit edit = {0};
        copy_line_edited(entry, line, &edit);
        mmgr_line_ch(&out, '\n');
        reads = EMBED_CALL(game_nest_line_put, GameNestLineCfg, .text = block->text, .length = block->length,
                           .at = block->lines[line].at, .edit = &edit, .out = &out);
    }
    const unsigned long long bytes = mmgr_line_finish(&out);
    // the length is REDDO2D_FILE_BYTES at most, as tested
    const unsigned int end = EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text,
                                        .length = (unsigned int)args->length, .at = at);
    const unsigned long long line = (unsigned long long)((last != NULL) ? last->line : head->line) - 1ULL;
    const unsigned long long column = game_inspector_units(args->text + at, end - at);
    entry->replace = (GameReplace){.put = entry->put,
                                   .length = bytes,
                                   .from_line = line,
                                   .from_column = column,
                                   .to_line = line,
                                   .to_column = column,
                                   .ready = reads && (bytes != 0ULL)};
}

// the line of the new parent with its name built into the cell, inside the call that reads the text
static void copy_parent_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the command
    GameCopyEntry *const entry = (GameCopyEntry *)args->context;
    const Reddo2dPlacement *const parent = &entry->args->game->placements[entry->parent];
    if ((args->length > REDDO2D_FILE_BYTES) || (parent->at >= args->length))
    {
        return;
    }
    // the length is REDDO2D_FILE_BYTES at most, as tested
    const unsigned int length = (unsigned int)args->length;
    const unsigned int end =
        EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = length, .at = parent->at);
    const GameNestEdit edit = {.name = entry->over};
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    const int reads = EMBED_CALL(game_nest_line_put, GameNestLineCfg, .text = args->text, .length = length,
                                 .at = parent->at, .edit = &edit, .out = &out);
    const unsigned long long bytes = mmgr_line_finish(&out);
    const unsigned long long line = (unsigned long long)parent->line - 1ULL;
    entry->replace = (GameReplace){.put = entry->put,
                                   .length = bytes,
                                   .from_line = line,
                                   .to_line = line,
                                   .to_column = game_inspector_units(args->text + parent->at, end - parent->at),
                                   .ready = reads && (bytes != 0ULL)};
}

// The name of the new parent into the write. 0 where a new name for it passes its bound
static int copy_parent_named(GameCopyEntry *entry)
{
    const Reddo2dGame *const game = entry->args->game;
    if (entry->parent == REDDO2D_NONE)
    {
        return 1;
    }
    const Reddo2dPlacement *const parent = &game->placements[entry->parent];
    entry->named = (parent->name[0] == '\0') ? 1u : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry->over, .src = parent->name, .bytes = sizeof(entry->over));
    return (entry->named == 0u) || EMBED_CALL(game_nest_line_named, GameNestLineCfg, .game = game,
                                              .base = game->objects[parent->object].name, .name_out = entry->over);
}

// The block of `entry` sent to the view, then the name of its parent. 1 where the view took the lines
static int copy_sent(GameCopyEntry *entry)
{
    int sent = game_replace_sent(&(GameReplaceCfg){.key = entry->args->key,
                                                   .each = copy_built,
                                                   .context = entry,
                                                   .replace = &entry->replace,
                                                   .drag = VIEW_DRAG_BEGUN});
    if (sent && (entry->named != 0u))
    {
        entry->replace.ready = 0;
        sent = game_replace_sent(&(GameReplaceCfg){.key = entry->args->key,
                                                   .each = copy_parent_built,
                                                   .context = entry,
                                                   .replace = &entry->replace,
                                                   .drag = VIEW_DRAG_MOVED});
    }
    return sent;
}

// The states of the rows stay with their instances, and the tops of `block` are the selection. The new instances stand
// after the `count` ones of the game
static void copy_states_put(const GameCopyBlock *block, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_copy_places[at] = at;
        s_copy_marks[at] = 0u;
    }
    for (unsigned int line = 0u; line < block->count; line += 1u)
    {
        s_copy_marks[count + line] = (block->lines[line].up == REDDO2D_NONE) ? 1u : 0u;
    }
    EMBED_CALL(r2d_game_tree.moved, R2dGameTreeCfg, .places = s_copy_places, .picks = s_copy_marks,
               .count = count + block->count);
}

// The tops of `block` put below `parent`, after its last child. `keeps` is a COPY_* value
static int copy_put(const GameCopyCfg *args, const GameCopyBlock *block, unsigned int parent, unsigned int keeps)
{
    const unsigned int count = args->game->count.placements;
    if ((block->count == 0u) || (block->count > (REDDO2D_INSTANCES - count)) || !copy_objects_found(args->game, block))
    {
        return 0;
    }
    GameCopyEntry entry = {.args = args, .block = block, .keeps = keeps, .parent = parent};
    // the names, then the text. Each line gets a line end and its changes
    const size_t names = (size_t)block->count * REDDO2D_CHAIN_BYTES;
    entry.room = block->length + ((size_t)block->count * ((size_t)GAME_NEST_LINE_ADDED + 1u)) + 1u;
    if (parent != REDDO2D_NONE)
    {
        // the line of a parent that gets a name goes into the same cell
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = copy_measured,
                         .context = &entry);
    }
    char *const cell = g_platform_guard->temporary_buf_alloc(names + entry.room, g_game_editor_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // Explicit cast reads the head of the cell as the names of the lines, which have no alignment
    entry.names = (char (*)[REDDO2D_CHAIN_BYTES])cell;
    entry.put = cell + names;
    const int sent = copy_parent_named(&entry) &&
                     EMBED_CALL(game_copy_block_named, GameCopyBlockCfg, .game = args->game, .block = block,
                                .names_out = entry.names, .taken = (entry.named != 0u) ? entry.over : NULL) &&
                     copy_sent(&entry);
    g_platform_guard->buf_release(cell, g_game_editor_owner);
    if (!sent)
    {
        return 0;
    }
    copy_states_put(block, count);
    *args->kind_out = R2D_GAME_TREE_INSTANCE;
    *args->index_out = count;
    return 1;
}

// a duplicate of each top, below its own parent. The clipboard stays
static int copy_duplicated(const GameCopyCfg *args)
{
    GameCopyBlock *const block = g_platform_guard->temporary_buf_alloc(sizeof(*block), g_game_editor_owner);
    if (block == NULL)
    {
        return 0;
    }
    const int put = EMBED_CALL(game_copy_block_read, GameCopyBlockCfg, .game = args->game, .key = args->key,
                               .index = args->index, .block_out = block) &&
                    copy_put(args, block, REDDO2D_NONE, COPY_LINE);
    g_platform_guard->buf_release(block, g_game_editor_owner);
    return put;
}

// The span from the first line that goes out to the last one, inside the call that reads the text. The
// lines of the instances that go are not in it, and s_copy_places has REDDO2D_NONE for each of them. With no cell, the
// call measures the span alone
static void copy_deleted_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the command
    GameCopyEntry *const entry = (GameCopyEntry *)args->context;
    const Reddo2dGame *const game = entry->args->game;
    const Reddo2dPlacement *const first = &game->placements[entry->first];
    const Reddo2dPlacement *last = first;
    if (args->length > REDDO2D_FILE_BYTES)
    {
        return;
    }
    // the length is REDDO2D_FILE_BYTES at most, as tested
    const unsigned int length = (unsigned int)args->length;
    unsigned int bytes = 0u;
    unsigned int from = first->at;
    for (unsigned int at = entry->first; at < game->count.placements; at += 1u)
    {
        const Reddo2dPlacement *const placement = &game->placements[at];
        if ((s_copy_places[at] != REDDO2D_NONE) || (placement->at >= length))
        {
            continue;
        }
        const unsigned int between = placement->at - from;
        if (entry->put != NULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry->put + bytes, .src = args->text + from, .bytes = between);
        }
        bytes += between;
        const unsigned int end =
            EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = length, .at = placement->at);
        // the line goes with its line end, which the last line of a file can lack
        from = (end < length) ? (end + 1u) : length;
        last = placement;
    }
    entry->room = bytes;
    const int ends = (from > 0u) && (args->text[from - 1u] == '\n');
    entry->replace =
        (GameReplace){.put = (entry->put != NULL) ? entry->put : "",
                      .length = bytes,
                      .from_line = (unsigned long long)first->line - 1ULL,
                      .to_line = (unsigned long long)last->line - (ends ? 0ULL : 1ULL),
                      .to_column = ends ? 0ULL : game_inspector_units(args->text + last->at, from - last->at),
                      .ready = 1};
}

// each top and the instances below it out of the text. The room is the selection after it
static int copy_deleted(const GameCopyCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const unsigned int count = game->count.placements;
    GameCopyEntry entry = {.args = args, .first = REDDO2D_NONE};
    r2d_game_picks.tops(&(R2dGamePicksCfg){.index = args->index, .count = count, .tops_out = s_copy_marks});
    unsigned int left = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int up = game->placements[at].parent;
        const int goes = (s_copy_marks[at] != 0u) || ((up != REDDO2D_NONE) && (s_copy_places[up] == REDDO2D_NONE));
        entry.first = (goes && (entry.first == REDDO2D_NONE)) ? at : entry.first;
        s_copy_places[at] = goes ? REDDO2D_NONE : left;
        left += goes ? 0u : 1u;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = copy_deleted_built,
                     .context = &entry);
    // lines that stand together leave no text between them, and the replace then needs no cell
    entry.put = (entry.room != 0u) ? g_platform_guard->temporary_buf_alloc(entry.room, g_game_editor_owner) : NULL;
    if ((entry.room != 0u) && (entry.put == NULL))
    {
        return 0;
    }
    const int sent = game_replace_sent(&(GameReplaceCfg){.key = args->key,
                                                         .each = copy_deleted_built,
                                                         .context = &entry,
                                                         .replace = &entry.replace,
                                                         .drag = VIEW_DRAG_BEGUN});
    if (entry.put != NULL)
    {
        g_platform_guard->buf_release(entry.put, g_game_editor_owner);
    }
    if (sent)
    {
        EMBED_CALL(r2d_game_tree.moved, R2dGameTreeCfg, .places = s_copy_places, .count = left);
        *args->kind_out = R2D_GAME_TREE_ROOM;
        *args->index_out = 0u;
    }
    return sent;
}

static int game_copy_written(const GameCopyCfg *args)
{
    if (!game_copy_offered(args))
    {
        return 0;
    }
    const unsigned int count = args->game->count.placements;
    const unsigned int beside = (args->index < count) ? args->game->placements[args->index].parent : REDDO2D_NONE;
    switch (copy_command(args->name))
    {
    case GAME_COPY_CUT:
        return EMBED_CALL(game_copy_block_read, GameCopyBlockCfg, .game = args->game, .key = args->key,
                          .index = args->index, .block_out = &s_clipboard) &&
               copy_deleted(args);
    case GAME_COPY_PASTE:
        return copy_put(args, &s_clipboard, beside, COPY_WORLD);
    case GAME_COPY_CHILD_WORLD:
        return copy_put(args, &s_clipboard, args->index, COPY_WORLD);
    case GAME_COPY_CHILD_LOCAL:
        return copy_put(args, &s_clipboard, args->index, COPY_LOCAL);
    case GAME_COPY_DUPLICATE:
        return copy_duplicated(args);
    case GAME_COPY_DELETE:
        return copy_deleted(args);
    default:
        return 0;
    }
}

// The block of a copy (game_editor.h). A parent stands before its children in the text, and thus
// one pass over the instances finds each one below a top.
//
// The names of the game and those of the block go into one temporary cell at their count, sorted once. A name is a stem
// and a number after a `_`. The records of one stem stand together, and the last of them has the greatest number

// the digits of the number of a name at most. A name with more has no number
#define BLOCK_DIGITS 9u

// A name in the sort: its bytes, the bytes of its stem, and its number, 0 for none. `line` is its line in the block, or
// REDDO2D_NONE for a name of the game
typedef struct
{
    const char *name;
    unsigned int stem;
    unsigned int number;
    unsigned int line;
} BlockName;

// the line of each instance of the game in the block, or REDDO2D_NONE
static unsigned int s_line[REDDO2D_INSTANCES];

// 1 for each instance that is a top of the block
static unsigned char s_block_tops[REDDO2D_INSTANCES];

// the Transform of the instance `index` in the room and the values of its line put into `line`. 0 where the editor has
// no Transform for it
static int block_top_read(const Reddo2dGame *game, unsigned int index, GameCopyLine *line)
{
    const Reddo2dPlacement *const placement = &game->placements[index];
    line->local = (Reddo2dTransform){.x = placement->x,
                                     .y = placement->y,
                                     .xscale = placement->value[REDDO2D_PLACEMENT_IMAGE_XSCALE],
                                     .yscale = placement->value[REDDO2D_PLACEMENT_IMAGE_YSCALE],
                                     .angle = placement->value[REDDO2D_PLACEMENT_IMAGE_ANGLE]};
    return game_nested_frame(&(GameNestedCfg){.index = index, .frame_out = &line->frame});
}

// the lines of the block copied from the text, inside the call that reads the text
static void block_copied(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the call of the block
    const GameCopyBlockCfg *const cfg = (const GameCopyBlockCfg *)args->context;
    const Reddo2dGame *const game = cfg->game;
    GameCopyBlock *const block = cfg->block_out;
    if (args->length > REDDO2D_FILE_BYTES)
    {
        return;
    }
    unsigned int count = 0u;
    unsigned int length = 0u;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        const Reddo2dPlacement *const placement = &game->placements[at];
        const int top = s_block_tops[at] != 0u;
        const unsigned int up =
            (!top && (placement->parent != REDDO2D_NONE)) ? s_line[placement->parent] : REDDO2D_NONE;
        const int below = top || (up != REDDO2D_NONE);
        s_line[at] = below ? count : REDDO2D_NONE;
        if (!below)
        {
            continue;
        }
        if (placement->at >= args->length)
        {
            return;
        }
        // the length is REDDO2D_FILE_BYTES at most, as tested
        const unsigned int end = EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text,
                                            .length = (unsigned int)args->length, .at = placement->at);
        const unsigned int bytes = end - placement->at;
        if (bytes >= (GAME_COPY_BYTES - length))
        {
            return;
        }
        GameCopyLine *const line = &block->lines[count];
        if (top && !block_top_read(game, at, line))
        {
            return;
        }
        line->at = length;
        line->up = up;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line->name, .src = placement->name, .bytes = sizeof(line->name));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = block->text + length, .src = args->text + placement->at,
                   .bytes = bytes);
        block->text[length + bytes] = '\n';
        length += bytes + 1u;
        count += 1u;
    }
    block->count = count;
    block->length = length;
}

static int game_copy_block_read(const GameCopyBlockCfg *args)
{
    GameCopyBlock *const block = args->block_out;
    block->count = 0u;
    if ((args->game == NULL) || (args->index >= args->game->count.placements))
    {
        return 0;
    }
    r2d_game_picks.tops(
        &(R2dGamePicksCfg){.index = args->index, .count = args->game->count.placements, .tops_out = s_block_tops});
    // Explicit cast gives the call of the block to the read of the text, which gives it back as it is
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = block_copied,
                     .context = (void *)args);
    return block->count != 0u;
}

// The record of the name `name`. A number has no 0 before its first digit, and a stem before its `_`
static BlockName block_name(const char *name, unsigned int line)
{
    // a name is REDDO2D_CHAIN_BYTES at most
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES);
    BlockName out = {.name = name, .stem = length, .number = 0u, .line = line};
    const char *const mark = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = length, .byte = '_');
    if ((mark == NULL) || (mark == name))
    {
        return out;
    }
    // the mark is inside the name
    const unsigned int stem = (unsigned int)(mark - name);
    const unsigned int first = stem + 1u;
    if ((first == length) || ((length - first) > BLOCK_DIGITS) || (name[first] == '0'))
    {
        return out;
    }
    unsigned long long end = 0ULL;
    const unsigned long long number =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = name, .at = first, .size = length, .end = &end);
    if (end == length)
    {
        out.stem = stem;
        // a number of BLOCK_DIGITS digits is inside an unsigned int
        out.number = (unsigned int)number;
    }
    return out;
}

// the order of two stems
static int block_stem_order(const BlockName *left, const BlockName *right)
{
    const unsigned int bytes = (left->stem < right->stem) ? left->stem : right->stem;
    const int order = EMBED_CALL(memor.cmp, MemoriaCfg, .src = left->name, .other = right->name, .bytes = bytes);
    return (order != 0) ? order : ((left->stem > right->stem) ? 1 : ((left->stem < right->stem) ? -1 : 0));
}

// the order of the names: by stem, then by number, and a name of the game before the same name of the block
static int block_name_order(const void *left, const void *right)
{
    // Explicit casts read the elements of the sort as the records that they are
    const BlockName *const one = (const BlockName *)left;
    const BlockName *const other = (const BlockName *)right;
    const int stem = block_stem_order(one, other);
    if (stem != 0)
    {
        return stem;
    }
    if (one->number != other->number)
    {
        return (one->number > other->number) ? 1 : -1;
    }
    const int mine = one->line != REDDO2D_NONE;
    const int theirs = other->line != REDDO2D_NONE;
    return mine - theirs;
}

// The new names of the lines among the `count` sorted records of one stem. 1, or 0 where a name passes its bound
static int block_stem_named(const GameCopyBlockCfg *args, const BlockName *names, unsigned int count)
{
    unsigned int greatest = names[count - 1u].number;
    int fits = 1;
    for (unsigned int at = 0u; fits && (at < count); at += 1u)
    {
        const BlockName *const name = &names[at];
        if (name->line == REDDO2D_NONE)
        {
            continue;
        }
        const int meets =
            (at != 0u) && (names[at - 1u].line == REDDO2D_NONE) && (names[at - 1u].number == name->number);
        VerbaLinea out = mmgr_line_over(args->names_out[name->line], REDDO2D_CHAIN_BYTES);
        if (meets)
        {
            greatest += 1u;
            mmgr_line_put_n(&out, name->name, name->stem);
            mmgr_line_ch(&out, '_');
            mmgr_line_decimal(&out, greatest, 1u);
        }
        else
        {
            mmgr_line_put(&out, name->name);
        }
        fits = mmgr_line_finish(&out) != 0ULL;
    }
    return fits;
}

static int game_copy_block_named(const GameCopyBlockCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const GameCopyBlock *const block = args->block;
    // one more for the name that the write takes
    const size_t room = (size_t)game->count.placements + block->count + 1u;
    BlockName *const names = g_platform_guard->temporary_buf_alloc(room * sizeof(*names), g_game_editor_owner);
    if (names == NULL)
    {
        return 0;
    }
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        if (game->placements[at].name[0] != '\0')
        {
            names[count] = block_name(game->placements[at].name, REDDO2D_NONE);
            count += 1u;
        }
    }
    if (args->taken != NULL)
    {
        names[count] = block_name(args->taken, REDDO2D_NONE);
        count += 1u;
    }
    for (unsigned int line = 0u; line < block->count; line += 1u)
    {
        args->names_out[line][0] = '\0';
        if (block->lines[line].name[0] != '\0')
        {
            names[count] = block_name(block->lines[line].name, line);
            count += 1u;
        }
    }
    int fits = (count == 0u) ||
               (statement_sorted(names, count, sizeof(*names), block_name_order, g_game_editor_owner) != REDDO2D_NONE);
    for (unsigned int first = 0u; fits && (first < count);)
    {
        unsigned int end = first + 1u;
        while ((end < count) && (block_stem_order(&names[first], &names[end]) == 0))
        {
            end += 1u;
        }
        fits = block_stem_named(args, names + first, end - first);
        first = end;
    }
    g_platform_guard->buf_release(names, g_game_editor_owner);
    return fits;
}

// The commands of the menus GameObject and Component (game_editor.h). Each command reads its places
// inside the call that reads the text. It then goes to the view as a replace, as the points of a shape do
// (game_editor.c). A command with two replaces joins them as one drag, and thus one undo takes back both.
//
// The second replace of a command lies before the first in the text. Thus its places stay right after the first.
//
// Create Empty Child puts its instance at the place of the selection, as its child, and a parent with no name gets one.
// Each other new instance goes below the default parent of the Hierarchy, where it has one, and keeps its place in the
// room.
//
// Create Empty Parent has a file of its own (game_editor.c).
//
// A light of the menu GameObject is an instance of a new object that carries a new light. Its lines go after the last
// instance of the file. A global light has no instance, and its line goes before the first light. A blend style has one
// global light on a layer, and thus a new one takes the first blend style that has none.
//
// A component goes on the object of the selected instance. A new light is a spot, as a new Light 2D of Unity is. A new
// caster takes the shape of its sprite. An object with no sprite takes the square of a new freeform light

// the commands, in the order of the menus
#define GAME_CREATE_EMPTY 0u
#define GAME_CREATE_CHILD 1u
#define GAME_CREATE_FREEFORM 2u
#define GAME_CREATE_SPRITE 3u
#define GAME_CREATE_SPOT 4u
#define GAME_CREATE_GLOBAL 5u
#define GAME_CREATE_LIGHT 6u
#define GAME_CREATE_CASTER 7u
#define GAME_CREATE_COMPOSITE 8u
#define GAME_CREATE_PARENT 9u
#define GAME_CREATE_COMMANDS 10u

// the bytes of a replace: six names, and the words and the numbers beside them
#define GAME_CREATE_BYTES (8u * REDDO2D_CHAIN_BYTES)

// the most replaces of a command
#define GAME_CREATE_WRITES 2u

// a command: its name, the name of its new object or light, and the kind of its light. Each is NULL for none
typedef struct
{
    const char *command;
    const char *name;
    const char *kind;
} GameCreateRow;

// one replace: the text that goes in and its bytes, then the span that it replaces
typedef struct
{
    char text[GAME_CREATE_BYTES];
    unsigned long long length;
    Position from;
    Position to;
} GameCreateWrite;

// The write of a command: its call and its place among the commands. `near` is the instance whose line the command
// changes: the selection, or the default parent where that takes the new instance. REDDO2D_NONE is no such instance.
// Then come the replaces and their count
typedef struct
{
    const GameCreateCfg *args;
    unsigned int command;
    unsigned int near;
    GameCreateWrite writes[GAME_CREATE_WRITES];
    unsigned int count;
} GameCreateEntry;

static const GameCreateRow s_create_commands[GAME_CREATE_COMMANDS] = {
    {"create-empty", "game_object", NULL},
    {"create-empty-child", "game_object", NULL},
    {"freeform-light-2d", "freeform_light_2d", "freeform"},
    {"sprite-light-2d", "sprite_light_2d", "sprite"},
    {"spot-light-2d", "spot_light_2d", "spot"},
    {"global-light-2d", "global_light_2d", "global"},
    {"light-2d", NULL, "spot"},
    {"shadow-caster-2d", NULL, NULL},
    {"composite-shadow-caster-2d", NULL, NULL},
    {"create-empty-parent", "game_object", NULL},
};

// the end of the name of a light that an object carries, after the name of the object
static const char s_light_end[] = "_light";

// the corners of the square of a caster with no sprite, in pixels, as those of a new freeform light
static const int s_square[4][2] = {{-50, -50}, {50, -50}, {50, 50}, {-50, 50}};

// the place of the command `name` among the commands, GAME_CREATE_COMMANDS where it is none of them
static unsigned int create_command(const char *name)
{
    unsigned int at = 0u;
    while ((at < GAME_CREATE_COMMANDS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_create_commands[at].command,
                                                      .other = name, .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    return at;
}

// the object of the selected instance, or NULL where the selection is no instance
static const Reddo2dObject *create_object(const GameCreateCfg *args)
{
    const Reddo2dGame *const game = args->game;
    return (args->selected < game->count.placements) ? &game->objects[game->placements[args->selected].object] : NULL;
}

// the sprite of a new sprite light: that of the selected object, else the first of the objects. NULL for none
static const char *create_sprite(const GameCreateCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const Reddo2dObject *const object = create_object(args);
    if ((object != NULL) && (object->sprite[0] != '\0'))
    {
        return object->sprite;
    }
    unsigned int at = 0u;
    while ((at < game->count.objects) && (game->objects[at].sprite[0] == '\0'))
    {
        at += 1u;
    }
    return (at < game->count.objects) ? game->objects[at].sprite : NULL;
}

// the first blend style that no global light of `game` has, or REDDO2D_STYLES where each has one
static unsigned int create_style(const Reddo2dGame *game)
{
    unsigned int taken = 0u;
    for (unsigned int at = 0u; at < game->count.lights; at += 1u)
    {
        const Reddo2dLight *const light = &game->lights[at];
        // a blend style is a whole number from 0 to 3 in 16.16
        const unsigned int style =
            (unsigned int)(light->value[REDDO2D_LIGHT_BLEND_STYLE] >> REDDO2D_FIXED_SHIFT) % REDDO2D_STYLES;
        taken |= (light->kind == REDDO2D_LIGHT_GLOBAL) ? (1u << style) : 0u;
    }
    unsigned int style = 0u;
    while ((style < REDDO2D_STYLES) && ((taken & (1u << style)) != 0u))
    {
        style += 1u;
    }
    return style;
}

// the greatest composite group of the objects of `game`, 0 for none
static int create_composite(const Reddo2dGame *game)
{
    int greatest = 0;
    for (unsigned int at = 0u; at < game->count.objects; at += 1u)
    {
        const int group = (int)(game->objects[at].value[REDDO2D_OBJECT_COMPOSITE] >> REDDO2D_FIXED_SHIFT);
        greatest = (group > greatest) ? group : greatest;
    }
    return greatest;
}

// whether `name` fits and names nothing in `game`
static int create_free(const Reddo2dGame *game, const char *name)
{
    return EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = game, .name = name) == REDDO2D_NONE;
}

// `base` and `end` as a name into `name`. A number stands between them where `turn` is not 0. 1, or 0 for a name past
// its bound
static int create_name(const char *base, unsigned int turn, const char *end, char *name)
{
    VerbaLinea line = mmgr_line_over(name, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&line, base);
    if (turn != 0u)
    {
        mmgr_line_ch(&line, '_');
        mmgr_line_decimal(&line, turn, 1u);
    }
    mmgr_line_put(&line, end);
    return mmgr_line_finish(&line) != 0u;
}

// The first name of `base` that `game` does not have, into `name`. With `light`, the name of the light of that object
// goes there, and `game` must not have it either. 1, or 0 where the name goes past its bound
static int create_names(const Reddo2dGame *game, const char *base, char *name, char *light)
{
    // each turn that fails meets a name of the game, and thus a turn past two times their count gives a free name
    const unsigned int turns = (2u * game->count.names) + 1u;
    for (unsigned int turn = 0u; turn < turns; turn += 1u)
    {
        if (!create_name(base, turn, "", name) || ((light != NULL) && !create_name(name, 0u, s_light_end, light)))
        {
            return 0;
        }
        if (create_free(game, name) && ((light == NULL) || create_free(game, light)))
        {
            return 1;
        }
    }
    return 0;
}

// the place of the end of the line `line`, from 1, that begins at `at` of the `length` bytes at `text`
static Position create_line_end(const char *text, unsigned long long length, unsigned int at, unsigned int line)
{
    const char *const start = text + at;
    const char *const end = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = start, .cap = length - at, .byte = '\n');
    // the end of a line is inside the text, after its start
    const unsigned long long bytes = (end != NULL) ? (unsigned long long)(end - start) : (length - at);
    return (Position){(unsigned long long)line - 1ULL, game_inspector_units(start, bytes)};
}

// the line `line` over the text of the replace `write`, which goes in at `place` and replaces nothing
static VerbaLinea create_begun(GameCreateWrite *write, Position place)
{
    write->from = place;
    write->to = place;
    return mmgr_line_over(write->text, GAME_CREATE_BYTES);
}

// the text `line` of the next replace of `entry` ended. A text past its bound adds no replace, and the command ends
static void create_ended(GameCreateEntry *entry, VerbaLinea *line)
{
    GameCreateWrite *const write = &entry->writes[entry->count];
    write->length = mmgr_line_finish(line);
    entry->count = (write->length != 0ULL) ? (entry->count + 1u) : 0u;
}

// The line of the instance `near` with the changes `edit` onto `out`, with no line end. 1, or 0 where the text has
// another line there
static int create_line(const GameCreateEntry *entry, const EachTextLengthCfg *args, const GameNestEdit *edit,
                       VerbaLinea *out)
{
    // the read of the game took the text, whose length an unsigned int holds
    return EMBED_CALL(game_nest_line_put, GameNestLineCfg, .game = entry->args->game, .text = args->text,
                      .length = (unsigned int)args->length, .index = entry->near, .edit = edit, .out = out);
}

// the text of the next replace of `entry`, which goes in for the whole line of the instance `near`
static VerbaLinea create_line_begun(GameCreateEntry *entry, const EachTextLengthCfg *args)
{
    const Reddo2dPlacement *const placement = &entry->args->game->placements[entry->near];
    GameCreateWrite *const write = &entry->writes[entry->count];
    const VerbaLinea line = create_begun(write, (Position){(unsigned long long)placement->line - 1ULL, 0ULL});
    write->to = create_line_end(args->text, args->length, placement->at, placement->line);
    return line;
}

// The name of the instance `near` as a parent into `name`. An instance with no name gets the one of its object, and
// `named` is then 1. 1, or 0 where the name goes past its bound
static int create_parent_name(const GameCreateEntry *entry, char *name, unsigned int *named)
{
    const Reddo2dGame *const game = entry->args->game;
    const Reddo2dPlacement *const placement = &game->placements[entry->near];
    *named = (placement->name[0] == '\0') ? 1u : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = placement->name, .bytes = REDDO2D_CHAIN_BYTES);
    return (*named == 0u) || EMBED_CALL(game_nest_line_named, GameNestLineCfg, .game = game,
                                        .base = game->objects[placement->object].name, .name_out = name);
}

// The place of a new instance as the two numbers of its line onto `line`. A child of the selection stands at the place
// 0, 0 of it. A default parent with no area gives no way back from the room, and its child stands at 0, 0 too
static void create_place_put(const GameCreateEntry *entry, VerbaLinea *line)
{
    const GameCreateCfg *const args = entry->args;
    if (entry->near == REDDO2D_NONE)
    {
        mmgr_line_decimal_signed(line, args->place_x);
        mmgr_line_ch(line, ' ');
        mmgr_line_decimal_signed(line, args->place_y);
        return;
    }
    Reddo2dTransform inside = {0};
    if (entry->command != GAME_CREATE_CHILD)
    {
        // the camera keeps its middle from -32768 to 32767 (game_editor.c), and 16.16 takes that
        Reddo2dTransform frame = {.x = (embed_i32)(args->place_x * 65536LL),
                                  .y = (embed_i32)(args->place_y * 65536LL),
                                  .xscale = REDDO2D_FIXED(1),
                                  .yscale = REDDO2D_FIXED(1)};
        EMBED_CALL(reddo2d_transform.turned, Reddo2dTransformCfg, .transform = &frame);
        Reddo2dTransform local = {0};
        const int goes =
            game_nested_inside(&(GameNestedCfg){.index = entry->near, .frame = &frame, .local_out = &local});
        inside = goes ? local : inside;
    }
    statement_value_put(line, (double)inside.x / 65536.0);
    mmgr_line_ch(line, ' ');
    statement_value_put(line, (double)inside.y / 65536.0);
}

// a new instance of a new object, with its light where the command has the kind of one, after the last instance
static void create_instance(GameCreateEntry *entry, const EachTextLengthCfg *args)
{
    const Reddo2dGame *const game = entry->args->game;
    const GameCreateRow *const row = &s_create_commands[entry->command];
    const Reddo2dHeadPlace *const head = &game->head[REDDO2D_HEAD_GAME];
    const Reddo2dPlacement *const last =
        (game->count.placements != 0u) ? &game->placements[game->count.placements - 1u] : NULL;
    char name[REDDO2D_CHAIN_BYTES];
    char light[REDDO2D_CHAIN_BYTES];
    const int child = entry->near != REDDO2D_NONE;
    char parent[REDDO2D_CHAIN_BYTES];
    unsigned int named = 0u;
    if (!create_names(game, row->name, name, (row->kind != NULL) ? light : NULL) ||
        (child && !create_parent_name(entry, parent, &named)))
    {
        return;
    }
    VerbaLinea line =
        create_begun(&entry->writes[0], create_line_end(args->text, args->length, (last != NULL) ? last->at : head->at,
                                                        (last != NULL) ? last->line : head->line));
    if (row->kind != NULL)
    {
        mmgr_line_put(&line, "\nlight ");
        mmgr_line_put(&line, light);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, row->kind);
    }
    if (entry->command == GAME_CREATE_SPRITE)
    {
        mmgr_line_put(&line, " sprite ");
        mmgr_line_put(&line, create_sprite(entry->args));
    }
    mmgr_line_put(&line, "\nobject ");
    mmgr_line_put(&line, name);
    if (row->kind != NULL)
    {
        mmgr_line_put(&line, " light ");
        mmgr_line_put(&line, light);
    }
    mmgr_line_put(&line, "\ninstance ");
    mmgr_line_put(&line, name);
    mmgr_line_ch(&line, ' ');
    create_place_put(entry, &line);
    if (child)
    {
        mmgr_line_put(&line, " parent ");
        statement_name_put(&line, parent);
    }
    create_ended(entry, &line);
    if (named != 0u)
    {
        const GameNestEdit edit = {.name = parent};
        VerbaLinea over = create_line_begun(entry, args);
        if (!create_line(entry, args, &edit, &over))
        {
            // the command ends with no text, as one with a text past its bound does
            entry->count = 0u;
            return;
        }
        create_ended(entry, &over);
    }
    *entry->args->kind_out = R2D_GAME_TREE_INSTANCE;
    *entry->args->index_out = game->count.placements;
}

// a new global light before the first light, or after the statement `game` of a file with no light
static void create_global(GameCreateEntry *entry, const EachTextLengthCfg *args)
{
    const Reddo2dGame *const game = entry->args->game;
    const Reddo2dHeadPlace *const head = &game->head[REDDO2D_HEAD_GAME];
    const int first = game->count.lights == 0u;
    const unsigned int style = create_style(game);
    char name[REDDO2D_CHAIN_BYTES];
    if (!create_names(game, s_create_commands[entry->command].name, name, NULL))
    {
        return;
    }
    const Position place = first ? create_line_end(args->text, args->length, head->at, head->line)
                                 : (Position){(unsigned long long)game->lights[0].line - 1ULL, 0ULL};
    VerbaLinea line = create_begun(&entry->writes[0], place);
    mmgr_line_put(&line, first ? "\nlight " : "light ");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, " global");
    if (style != 0u)
    {
        mmgr_line_put(&line, " blend_style ");
        mmgr_line_decimal(&line, style, 1u);
    }
    mmgr_line_put(&line, first ? "" : "\n");
    create_ended(entry, &line);
    *entry->args->kind_out = R2D_GAME_TREE_LIGHT;
    *entry->args->index_out = 0u;
}

// The key `key` of the line of `object` set to `value` in the next replace of `entry`. A value that the line gives
// goes away for it. A key that the line does not give goes after the last word of the line
static void create_key(GameCreateEntry *entry, const EachTextLengthCfg *args, const Reddo2dObject *object,
                       const char *key, const char *value)
{
    Reddo2dGameKey keys[REDDO2D_GAME_KEYS];
    unsigned int count = 0u;
    // the read of the game took the text, whose length an unsigned int holds. It took the line of the object too, and
    // thus the keys of the line read
    (void)EMBED_CALL(reddo2d_game.keys, Reddo2dGameCfg, .text = args->text, .length = (unsigned int)args->length,
                     .at = object->at, .keys_out = keys, .keys_count_out = &count);
    const Reddo2dGameKey *given = NULL;
    unsigned int end = object->at;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int valued = keys[at].at != REDDO2D_NONE;
        const int named = valued && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = keys[at].key, .other = key,
                                               .cap = REDDO2D_CHAIN_BYTES);
        given = named ? &keys[at] : given;
        end = (valued && ((keys[at].at + keys[at].length) > end)) ? (keys[at].at + keys[at].length) : end;
    }
    const unsigned int from = (given != NULL) ? given->at : end;
    const char *const start = args->text + object->at;
    const Position place = {(unsigned long long)object->line - 1ULL, game_inspector_units(start, from - object->at)};
    GameCreateWrite *const write = &entry->writes[entry->count];
    VerbaLinea line = create_begun(write, place);
    if (given != NULL)
    {
        write->to.col += game_inspector_units(args->text + given->at, given->length);
    }
    else
    {
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, key);
        mmgr_line_ch(&line, ' ');
    }
    mmgr_line_put(&line, value);
    create_ended(entry, &line);
}

// a new spot on `object`, on a line of its own before that of the object
static void create_light(GameCreateEntry *entry, const EachTextLengthCfg *args, const Reddo2dObject *object)
{
    char base[REDDO2D_CHAIN_BYTES];
    char light[REDDO2D_CHAIN_BYTES];
    if (!create_name(object->name, 0u, s_light_end, base) || !create_names(entry->args->game, base, light, NULL))
    {
        return;
    }
    create_key(entry, args, object, "light", light);
    VerbaLinea line =
        create_begun(&entry->writes[entry->count], (Position){(unsigned long long)object->line - 1ULL, 0ULL});
    mmgr_line_put(&line, "light ");
    mmgr_line_put(&line, light);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, s_create_commands[entry->command].kind);
    mmgr_line_ch(&line, '\n');
    create_ended(entry, &line);
}

// `object` made a caster. One with no sprite and no points takes the corners of a square after its line
static void create_caster(GameCreateEntry *entry, const EachTextLengthCfg *args, const Reddo2dObject *object)
{
    const int sprited = (object->sprite[0] != '\0') || (object->mask[0] != '\0');
    if (!sprited && (object->caster_points == 0u))
    {
        VerbaLinea line = create_begun(&entry->writes[entry->count],
                                       create_line_end(args->text, args->length, object->at, object->line));
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            mmgr_line_put(&line, "\ncaster_point ");
            mmgr_line_put(&line, object->name);
            mmgr_line_ch(&line, ' ');
            mmgr_line_decimal_signed(&line, s_square[at][0]);
            mmgr_line_ch(&line, ' ');
            mmgr_line_decimal_signed(&line, s_square[at][1]);
        }
        create_ended(entry, &line);
    }
    create_key(entry, args, object, "shadow_caster", sprited ? "sprite_renderer" : "shape_editor");
}

// the replaces of the command laid against the text, inside the call that reads it
static void create_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the command
    GameCreateEntry *const entry = (GameCreateEntry *)args->context;
    const Reddo2dObject *const object = create_object(entry->args);
    if (entry->command == GAME_CREATE_GLOBAL)
    {
        create_global(entry, args);
    }
    else if (entry->command < GAME_CREATE_GLOBAL)
    {
        create_instance(entry, args);
    }
    else if (entry->command == GAME_CREATE_LIGHT)
    {
        create_light(entry, args, object);
    }
    else if (entry->command == GAME_CREATE_CASTER)
    {
        create_caster(entry, args, object);
    }
    else
    {
        char group[16];
        VerbaLinea line = mmgr_line_over(group, sizeof(group));
        mmgr_line_decimal_signed(&line, (long long)create_composite(entry->args->game) + 1LL);
        (void)mmgr_line_finish(&line);
        create_key(entry, args, object, "composite", group);
    }
}

static int game_create_named(const GameCreateCfg *args)
{
    return create_command(args->name) < GAME_CREATE_COMMANDS;
}

static int game_create_offered(const GameCreateCfg *args)
{
    const unsigned int command = create_command(args->name);
    if ((args->game == NULL) || (command == GAME_CREATE_COMMANDS))
    {
        return 0;
    }
    if (command == GAME_CREATE_SPRITE)
    {
        return create_sprite(args) != NULL;
    }
    if (command == GAME_CREATE_GLOBAL)
    {
        return create_style(args->game) < REDDO2D_STYLES;
    }
    if (command == GAME_CREATE_PARENT)
    {
        return game_create_parent_offered(&(GameCreateParentCfg){.game = args->game, .index = args->selected});
    }
    const Reddo2dObject *const object = create_object(args);
    if (command == GAME_CREATE_CHILD)
    {
        return object != NULL;
    }
    if ((command < GAME_CREATE_GLOBAL) || (object == NULL))
    {
        return command < GAME_CREATE_GLOBAL;
    }
    const int casts = (object->value[REDDO2D_OBJECT_SHADOW_CASTER] >> REDDO2D_FIXED_SHIFT) != 0;
    if (command == GAME_CREATE_COMPOSITE)
    {
        return casts && (object->value[REDDO2D_OBJECT_COMPOSITE] == 0) &&
               (create_composite(args->game) < REDDO2D_COMPOSITE_MOST);
    }
    return (command == GAME_CREATE_LIGHT) ? (object->light[0] == '\0') : !casts;
}

// the place of each instance among the instances of the new text
static unsigned int s_create_places[REDDO2D_INSTANCES];

// The states of the rows stay with their instances. The new instance stands after the last one
static void create_moved(const GameCreateCfg *args)
{
    const unsigned int count = args->game->count.placements;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_create_places[at] = at;
    }
    EMBED_CALL(r2d_game_tree.moved, R2dGameTreeCfg, .places = s_create_places, .count = count + 1u);
}

// a new parent of the selection, with a new object for it
static int create_parent(const GameCreateCfg *args, unsigned int command)
{
    char object[REDDO2D_CHAIN_BYTES];
    const int written = create_names(args->game, s_create_commands[command].name, object, NULL) &&
                        game_create_parent_written(&(GameCreateParentCfg){.game = args->game,
                                                                          .key = args->key,
                                                                          .object = object,
                                                                          .index = args->selected,
                                                                          .index_out = args->index_out});
    *args->kind_out = written ? R2D_GAME_TREE_INSTANCE : *args->kind_out;
    return written;
}

// the instance whose line the command `command` changes, or REDDO2D_NONE
static unsigned int create_near(const GameCreateCfg *args, unsigned int command)
{
    // a command past the global light changes an object, and a global light has no instance
    return (command == GAME_CREATE_CHILD) ? args->selected
                                          : ((command < GAME_CREATE_GLOBAL) ? args->adopter : REDDO2D_NONE);
}

static int game_create_written(const GameCreateCfg *args)
{
    if (!game_create_offered(args))
    {
        return 0;
    }
    *args->kind_out = R2D_GAME_EDITOR_NONE;
    *args->index_out = 0u;
    const unsigned int command = create_command(args->name);
    if (command == GAME_CREATE_PARENT)
    {
        return create_parent(args, command);
    }
    GameCreateEntry entry = {.args = args, .command = command, .near = create_near(args, command)};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = create_read, .context = &entry);
    int taken = entry.count != 0u;
    for (unsigned int at = 0u; (at < entry.count) && taken; at += 1u)
    {
        const GameCreateWrite *const write = &entry.writes[at];
        const ViewInput replaced = {.type = VIEW_REPLACE,
                                    .text = write->text,
                                    .length = write->length,
                                    .from = write->from,
                                    .to = write->to,
                                    .drag = (at == 0u) ? VIEW_DRAG_BEGUN : VIEW_DRAG_MOVED};
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
        taken = EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &replaced,
                           .err_msg = &err_msg) != 0;
    }
    if (taken && (entry.near != REDDO2D_NONE))
    {
        create_moved(args);
    }
    return taken;
}

// Create Empty Parent (game_editor.h). The line of the new parent goes before that of the
// first top, and each top keeps its place in the text. Thus a parent stands before its children.
//
// The new parent has no turn and the scale 1, and the change of a place is then a difference. The span from the first
// top to the last one goes to the view as one replace, as that of a family does (game_editor.c)

// The write: its call, the first top and the last one, and their count. Then the place of the new parent and its name.
// Last, the cell of the text, its size, and the replace
typedef struct
{
    const GameCreateParentCfg *args;
    unsigned int first;
    unsigned int last;
    unsigned int tops;
    long long x;
    long long y;
    char name[REDDO2D_CHAIN_BYTES];
    char *put;
    size_t room;
    GameReplace replace;
} GameCreateParentEntry;

// 1 for each instance that goes below the new parent
static unsigned char s_parent_tops[REDDO2D_INSTANCES];

// the place of each instance among the instances of the new text
static unsigned int s_parent_places[REDDO2D_INSTANCES];

// The tops marked, with the first of them, the last one and the mean of their places. 1, or 0 where there is none or
// where two of them have different parents
static int parent_ranged(GameCreateParentEntry *entry)
{
    const Reddo2dGame *const game = entry->args->game;
    if ((game == NULL) || (entry->args->index >= game->count.placements))
    {
        return 0;
    }
    const unsigned int count = game->count.placements;
    r2d_game_picks.tops(&(R2dGamePicksCfg){.index = entry->args->index, .count = count, .tops_out = s_parent_tops});
    entry->first = REDDO2D_NONE;
    long long x = 0LL;
    long long y = 0LL;
    int level = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (s_parent_tops[at] == 0u)
        {
            continue;
        }
        const Reddo2dPlacement *const placement = &game->placements[at];
        entry->first = (entry->first == REDDO2D_NONE) ? at : entry->first;
        entry->last = at;
        entry->tops += 1u;
        level = level && (placement->parent == game->placements[entry->first].parent);
        // REDDO2D_INSTANCES places of 32 bits are far inside a long long
        x += placement->x;
        y += placement->y;
    }
    if (entry->tops == 0u)
    {
        return 0;
    }
    entry->x = x / (long long)entry->tops;
    entry->y = y / (long long)entry->tops;
    return level;
}

static int game_create_parent_offered(const GameCreateParentCfg *args)
{
    GameCreateParentEntry entry = {.args = args};
    return parent_ranged(&entry);
}

// the end of the line of the instance `at`
static unsigned int parent_end(const GameCreateParentEntry *entry, const EachTextLengthCfg *args, unsigned int at)
{
    // the length is REDDO2D_FILE_BYTES at most, as parent_fits tested
    return EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = (unsigned int)args->length,
                      .at = entry->args->game->placements[at].at);
}

// 1 where the text has the place of each line
static int parent_fits(const GameCreateParentEntry *entry, const EachTextLengthCfg *args)
{
    return (args->length <= REDDO2D_FILE_BYTES) && (entry->args->game->placements[entry->last].at < args->length);
}

// The room of the lines, inside the call that reads the text
static void parent_measured(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the parent
    GameCreateParentEntry *const entry = (GameCreateParentEntry *)args->context;
    if (parent_fits(entry, args))
    {
        const unsigned int from = entry->args->game->placements[entry->first].at;
        // the two lines of the parent have the object twice, and a line of a top gets one more name
        entry->room = (size_t)(parent_end(entry, args, entry->last) - from) +
                      (((size_t)entry->tops + 2u) * (size_t)GAME_NEST_LINE_ADDED) + 1u;
    }
}

// the line of the new object and that of its instance onto `out`
static void parent_line_put(const GameCreateParentEntry *entry, VerbaLinea *out)
{
    const Reddo2dGame *const game = entry->args->game;
    const unsigned int up = game->placements[entry->first].parent;
    mmgr_line_put(out, "object ");
    mmgr_line_put(out, entry->args->object);
    mmgr_line_put(out, "\ninstance ");
    mmgr_line_put(out, entry->args->object);
    mmgr_line_ch(out, ' ');
    statement_value_put(out, (double)entry->x / 65536.0);
    mmgr_line_ch(out, ' ');
    statement_value_put(out, (double)entry->y / 65536.0);
    if (up != REDDO2D_NONE)
    {
        mmgr_line_put(out, " parent ");
        statement_name_put(out, game->placements[up].name);
    }
    mmgr_line_put(out, " name ");
    mmgr_line_put(out, entry->name);
    mmgr_line_ch(out, '\n');
}

// The lines built into the cell, inside the call that reads the text
static void parent_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the parent
    GameCreateParentEntry *const entry = (GameCreateParentEntry *)args->context;
    const Reddo2dGame *const game = entry->args->game;
    const Reddo2dPlacement *const first = &game->placements[entry->first];
    const Reddo2dPlacement *const last = &game->placements[entry->last];
    if (!parent_fits(entry, args))
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    parent_line_put(entry, &out);
    unsigned int from = first->at;
    int reads = 1;
    for (unsigned int at = entry->first; reads && (at <= entry->last); at += 1u)
    {
        if (s_parent_tops[at] == 0u)
        {
            continue;
        }
        const Reddo2dPlacement *const placement = &game->placements[at];
        GameNestEdit edit = {
            .parented = 1u, .parent = entry->name, .written = (1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y)};
        edit.value[GAME_TOOL_X] = (double)(placement->x - entry->x) / 65536.0;
        edit.value[GAME_TOOL_Y] = (double)(placement->y - entry->y) / 65536.0;
        mmgr_line_put_n(&out, args->text + from, placement->at - from);
        // the length is REDDO2D_FILE_BYTES at most, as parent_fits tested
        reads = EMBED_CALL(game_nest_line_put, GameNestLineCfg, .game = game, .text = args->text,
                           .length = (unsigned int)args->length, .index = at, .edit = &edit, .out = &out);
        from = parent_end(entry, args, at);
    }
    const unsigned long long bytes = mmgr_line_finish(&out);
    entry->replace = (GameReplace){.put = entry->put,
                                   .length = bytes,
                                   .from_line = (unsigned long long)first->line - 1ULL,
                                   .to_line = (unsigned long long)last->line - 1ULL,
                                   .to_column = game_inspector_units(args->text + last->at, from - last->at),
                                   .ready = reads && (bytes != 0ULL)};
}

static int game_create_parent_written(const GameCreateParentCfg *args)
{
    GameCreateParentEntry entry = {.args = args};
    if (!parent_ranged(&entry) || !EMBED_CALL(game_nest_line_named, GameNestLineCfg, .game = args->game,
                                              .base = args->object, .name_out = entry.name))
    {
        return 0;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = parent_measured,
                     .context = &entry);
    entry.put = (entry.room != 0u) ? g_platform_guard->temporary_buf_alloc(entry.room, g_game_editor_owner) : NULL;
    if (entry.put == NULL)
    {
        return 0;
    }
    const int sent = game_replace_sent(&(GameReplaceCfg){
        .key = args->key, .each = parent_built, .context = &entry, .replace = &entry.replace, .drag = VIEW_DRAG_BEGUN});
    g_platform_guard->buf_release(entry.put, g_game_editor_owner);
    if (!sent)
    {
        return 0;
    }
    const unsigned int count = args->game->count.placements;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_parent_places[at] = at + ((at >= entry.first) ? 1u : 0u);
    }
    EMBED_CALL(r2d_game_tree.moved, R2dGameTreeCfg, .places = s_parent_places, .count = count + 1u);
    *args->index_out = entry.first;
    return 1;
}

// The lines of an instance and of its children, or of the marked instances (game_editor.h). The span
// from the first of the lines to the last one has each line that changes. That span goes to the view as one replace.
//
// A drag can write again before the editor reads the text. The place of the first line is still right then, and so is
// the number of each line. Thus the module finds each later line by its number, from the first one on.
//
// The text between those lines stays. The first read of the text gives the size of the cell. The second read fills it,
// as the write of a parent does (game_editor.c)

// The write of the lines. First the call, the first and the last instance whose line changes, and the count of those
// lines. Then the cell of the text that goes in, its size, and the replace
typedef struct
{
    const GameFamilyCfg *args;
    unsigned int first;
    unsigned int last;
    unsigned int lines;
    char *put;
    size_t room;
    GameReplace replace;
} GameFamilyEntry;

// 1 for each instance whose line changes
static int family_has(const GameFamilyCfg *args, unsigned int at)
{
    return (args->marks != NULL) ? (args->marks[at] != 0u)
                                 : ((at == args->index) || (args->game->placements[at].parent == args->index));
}

// the end of the line that begins at `from`
static unsigned int family_end(const EachTextLengthCfg *args, unsigned int from)
{
    // the length is REDDO2D_FILE_BYTES at most, as family_fits tested
    return EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = (unsigned int)args->length,
                      .at = from);
}

// the start of the line `lines` lines after the one that begins at `from`, or the end of the text
static unsigned int family_start(const EachTextLengthCfg *args, unsigned int from, unsigned int lines)
{
    unsigned int at = from;
    for (unsigned int line = 0u; (line < lines) && (at < args->length); line += 1u)
    {
        const unsigned int end = family_end(args, at);
        at = (end < args->length) ? (end + 1u) : end;
    }
    return at;
}

// 1 where the text has the place of the first line
static int family_fits(const GameFamilyEntry *entry, const EachTextLengthCfg *args)
{
    return (args->length <= REDDO2D_FILE_BYTES) && (entry->args->game->placements[entry->first].at < args->length);
}

// The room of the lines, inside the call that reads the text
static void family_measured(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the lines
    GameFamilyEntry *const entry = (GameFamilyEntry *)args->context;
    if (family_fits(entry, args))
    {
        const Reddo2dPlacement *const placements = entry->args->game->placements;
        const unsigned int from = placements[entry->first].at;
        const unsigned int lines = placements[entry->last].line - placements[entry->first].line;
        entry->room = (size_t)(family_end(args, family_start(args, from, lines)) - from) +
                      ((size_t)entry->lines * (size_t)GAME_NEST_LINE_ADDED) + 1u;
    }
}

// The lines built into the cell, inside the call that reads the text
static void family_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the lines
    GameFamilyEntry *const entry = (GameFamilyEntry *)args->context;
    const GameFamilyCfg *const cfg = entry->args;
    const Reddo2dPlacement *const first = &cfg->game->placements[entry->first];
    const Reddo2dPlacement *const last = &cfg->game->placements[entry->last];
    if (!family_fits(entry, args))
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    unsigned int from = first->at;
    // the start and the number of the line that the walk is at
    unsigned int start = first->at;
    unsigned int number = first->line;
    int reads = 1;
    for (unsigned int at = entry->first; reads && (at <= entry->last); at += 1u)
    {
        if (family_has(cfg, at))
        {
            GameNestEdit edit = {0};
            start = family_start(args, start, cfg->game->placements[at].line - number);
            number = cfg->game->placements[at].line;
            mmgr_line_put_n(&out, args->text + from, start - from);
            // the length is REDDO2D_FILE_BYTES at most, as family_fits tested
            reads = cfg->edited(cfg->context, at, &edit) &&
                    EMBED_CALL(game_nest_line_put, GameNestLineCfg, .text = args->text,
                               .length = (unsigned int)args->length, .at = start, .edit = &edit, .out = &out);
            from = family_end(args, start);
        }
    }
    const unsigned long long bytes = mmgr_line_finish(&out);
    // the same text is no change, and it makes no step of the undo
    const int same = (bytes == (unsigned long long)(from - first->at)) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->text + first->at, .other = entry->put,
                                 .bytes = (embed_word)bytes) == 0);
    entry->replace = (GameReplace){.put = entry->put,
                                   .length = bytes,
                                   .from_line = (unsigned long long)first->line - 1ULL,
                                   .to_line = (unsigned long long)last->line - 1ULL,
                                   .to_column = game_inspector_units(args->text + start, from - start),
                                   .ready = reads && (bytes != 0ULL) && !same};
}

static unsigned int game_family_written(const GameFamilyCfg *args)
{
    GameFamilyEntry entry = {.args = args};
    for (unsigned int at = 0u; at < args->game->count.placements; at += 1u)
    {
        const int has = family_has(args, at);
        entry.first = (has && (entry.lines == 0u)) ? at : entry.first;
        entry.last = has ? at : entry.last;
        entry.lines += has ? 1u : 0u;
    }
    if (entry.lines == 0u)
    {
        return REDDO2D_UNKNOWN;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = family_measured,
                     .context = &entry);
    entry.put = (entry.room != 0u) ? g_platform_guard->temporary_buf_alloc(entry.room, g_game_editor_owner) : NULL;
    if (entry.put == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const int sent = game_replace_sent(&(GameReplaceCfg){
        .key = args->key, .each = family_built, .context = &entry, .replace = &entry.replace, .drag = args->drag});
    g_platform_guard->buf_release(entry.put, g_game_editor_owner);
    return sent ? REDDO2D_READ : REDDO2D_UNKNOWN;
}

// The frame of the room in the game editor (game_editor.h). The draw copies the show of the game
// compositor (game_compositor/game_frame.c) at the scale of the view. The cell of the frame is on the persistent tier.
// The frame lives as long as the game of the editor, as the view of the runner does.
//
// A Scene with a zoom below 1 has a second raster, which holds the mean of each square of the frame. Both rasters take
// their cells at the room that the runner has. Thus a panel that grows by a few pixels takes no new cell. A game with
// an upscale shows its picture in place of its view, and the frame then takes the pixels of that picture

// the four channels of a pixel, each in 16 bits of a word
#define FRAME_CHANNELS 0x00ff00ffu

// A raster of the frame, and the pixels that its cell has the room for
typedef struct
{
    Raster raster;
    unsigned long long room;
} GameFrameCell;

// The frame with the texts of the game over it. Then its mean, with no pixels while one pixel of the frame is one pixel
// of the window
static GameFrameCell s_frame;
static GameFrameCell s_mean;

// the cell of `cell` given back, with no raster left
static void frame_released(GameFrameCell *cell)
{
    if (cell->raster.pixels != NULL)
    {
        g_platform_guard->buf_release(cell->raster.pixels, g_game_editor_owner);
    }
    *cell = (GameFrameCell){.room = 0ULL};
}

static void game_frame_cleared(const GameFrameCfg *args)
{
    (void)args;
    // the last cell taken goes first
    frame_released(&s_mean);
    frame_released(&s_frame);
}

// The raster of `cell` at `width` by `height`, in a cell with the room for `room` pixels at least. 1, or 0 where the
// pool has no cell
static int frame_sized(GameFrameCell *cell, unsigned int width, unsigned int height, unsigned long long room)
{
    if ((unsigned long long)width * height > cell->room)
    {
        frame_released(cell);
        // The raster lasts from frame to frame, past this call: the persistent tier
        cell->raster.pixels =
            (Color *)g_platform_guard->persistent_buf_alloc(room * sizeof(Color), g_game_editor_owner);
        if (cell->raster.pixels == NULL)
        {
            return 0;
        }
        cell->room = room;
    }
    cell->raster.width = width;
    cell->raster.height = height;
    return 1;
}

// Each pixel of the mean that the box `box` of the frame covers. It is the mean of the `shrink` by `shrink` pixels of
// its square, each channel rounded to the nearest
static void frame_averaged(CompositorRect box, unsigned int shrink)
{
    const embed_u32 area = shrink * shrink;
    // the box lies inside the frame, and its sides are above 0
    const unsigned int left = (unsigned int)box.x / shrink;
    const unsigned int top = (unsigned int)box.y / shrink;
    const unsigned int right = ((unsigned int)(box.x + box.width) + shrink - 1u) / shrink;
    const unsigned int bottom = ((unsigned int)(box.y + box.height) + shrink - 1u) / shrink;
    const unsigned int wide = s_frame.raster.width;
    for (unsigned int row = top; row < bottom; row += 1u)
    {
        Color *const out = s_mean.raster.pixels + ((unsigned long long)row * s_mean.raster.width);
        for (unsigned int column = left; column < right; column += 1u)
        {
            const Color *from = s_frame.raster.pixels + ((unsigned long long)row * shrink * wide) +
                                ((unsigned long long)column * shrink);
            // a square has 64 pixels at most, and thus each sum of a channel stays inside its 16 bits
            embed_u32 even = 0u;
            embed_u32 odd = 0u;
            for (unsigned int line = 0u; line < shrink; line += 1u)
            {
                for (unsigned int at = 0u; at < shrink; at += 1u)
                {
                    even += from[at] & FRAME_CHANNELS;
                    odd += (from[at] >> 8u) & FRAME_CHANNELS;
                }
                from += wide;
            }
            const embed_u32 blue = ((even & 0xffffu) + (area / 2u)) / area;
            const embed_u32 red = ((even >> 16u) + (area / 2u)) / area;
            const embed_u32 green = ((odd & 0xffffu) + (area / 2u)) / area;
            const embed_u32 alpha = ((odd >> 16u) + (area / 2u)) / area;
            out[column] = (alpha << 24u) | (red << 16u) | (green << 8u) | blue;
        }
    }
}

static int game_frame_drawn(const GameFrameCfg *args)
{
    Reddo2dRunner *const runner = args->runner;
    const Raster *const view = runner->shown;
    const unsigned int shrink = args->shrink;
    const CompositorLimitsCfg *const limits = &runner->compositor.limits;
    const unsigned long long cells = (unsigned long long)limits->width_max * limits->height_max;
    const unsigned long long pixels = (unsigned long long)view->width * view->height;
    const unsigned long long room = (cells > pixels) ? cells : pixels;
    const int resized = (s_frame.raster.pixels == NULL) || (s_frame.raster.width != view->width) ||
                        (s_frame.raster.height != view->height) ||
                        ((shrink > 1u) && (s_mean.raster.width != view->width / shrink));
    if (shrink == 1u)
    {
        frame_released(&s_mean);
    }
    if (!frame_sized(&s_frame, view->width, view->height, room) ||
        ((shrink > 1u) && !frame_sized(&s_mean, view->width / shrink, view->height / shrink,
                                       room / ((unsigned long long)shrink * shrink) + 1ULL)))
    {
        return 0;
    }
    // the sides of a view are far inside an int
    const CompositorRect clip = {0, 0, (embed_i32)view->width, (embed_i32)view->height};
    CompositorRect texts = {0, 0, 0, 0};
    CompositorRect made = {0, 0, 0, 0};
    EMBED_CALL(reddo2d_runner.drawn, Reddo2dRunnerCfg, .runner = runner, .left = 0, .top = 0, .clip = clip, .whole = 0u,
               .box_out = &texts, .made_out = &made, .hidden = args->hidden);
    made = resized ? clip : made;
    if ((made.width <= 0) || (made.height <= 0))
    {
        return 1;
    }
    // the box of the tiles lies inside the view, and its sides are above 0, as tested
    const unsigned int left = (unsigned int)made.x;
    const unsigned int top = (unsigned int)made.y;
    for (unsigned int row = 0u; row < (unsigned int)made.height; row += 1u)
    {
        const unsigned long long at = ((unsigned long long)(top + row) * view->width) + left;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_frame.raster.pixels + at, .src = view->pixels + at,
                   .bytes = (unsigned long long)(unsigned int)made.width * sizeof(Color));
    }
    (void)EMBED_CALL(reddo2d_scene.shown, Reddo2dSceneCfg, .scene = &runner->play.scene,
                     .compositor = &runner->compositor, .raster = &s_frame.raster, .clip = made);
    if (shrink > 1u)
    {
        frame_averaged(made, shrink);
    }
    return 1;
}

int r2d_game_editor_row(const WindowImageRowCfg *args)
{
    const Raster *const frame = (s_mean.raster.pixels != NULL) ? &s_mean.raster : &s_frame.raster;
    const int inside = (frame->pixels != NULL) && (args->y < frame->height) && (args->x <= frame->width) &&
                       (args->width <= frame->width - args->x);
    if (!inside)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->out,
               .src = frame->pixels + ((unsigned long long)args->y * frame->width) + args->x,
               .bytes = (unsigned long long)args->width * sizeof(Color));
    return 1;
}

// The handles of the instances on the frame (game_editor.h). A place of the room goes onto the frame
// through the lens of the editor

static int game_handle_of(const GameHandleCfg *args)
{
    const Reddo2dGame *const game = &args->runner->play.game;
    if (args->index >= game->count.placements)
    {
        return 0;
    }
    const Reddo2dPlacement *const placement = &game->placements[args->index];
    // an instance that the world has no more, or that is not active, keeps a handle that does not show
    Reddo2dTransform frame = {0};
    const GameNestedCfg nested = {.index = args->index, .frame_out = &frame};
    const int lives = game_nested_frame(&nested) && game_nested_active(&nested);
    const Reddo2dObject *const object = &game->objects[placement->object];
    const int x = game_lens_across(&args->lens, frame.x);
    const int y = game_lens_down(&args->lens, frame.y);
    const int lit = object->light[0] != '\0';
    // the light of an instance takes its scale and its turn, as the scene puts it
    GamePlace way;
    long long light[2];
    game_place_of(&(GamePlaceCfg){.frame = &frame, .place_out = &way});
    game_place_out(&(GamePlaceCfg){.place = &way,
                                   .own_x = object->value[REDDO2D_OBJECT_LIGHT_X],
                                   .own_y = object->value[REDDO2D_OBJECT_LIGHT_Y],
                                   .way_out = light});
    *args->handle_out = (R2dGameEditorHandle){
        .x = x,
        .y = y,
        .line = placement->line,
        .light_x = game_lens_across(&args->lens, frame.x + light[0]),
        .light_y = game_lens_down(&args->lens, frame.y + light[1]),
        .lit = lit ? 1u : 0u,
        .hidden = (!lives || EMBED_CALL(r2d_game_tree.unseen, R2dGameTreeCfg, .index = args->index)) ? 1u : 0u,
    };
    return 1;
}

static unsigned int game_handle_nearest(const GameHandleCfg *args)
{
    unsigned int nearest = R2D_GAME_EDITOR_NONE;
    long long least = (long long)R2D_GAME_EDITOR_GRIP * R2D_GAME_EDITOR_GRIP;
    R2dGameEditorHandle handle;
    GameHandleCfg each = *args;
    each.handle_out = &handle;
    for (each.index = 0u; game_handle_of(&each) != 0; each.index += 1u)
    {
        const long long across = (long long)handle.x - args->x;
        const long long down = (long long)handle.y - args->y;
        const long long distance = (across * across) + (down * down);
        if ((distance <= least) && (handle.hidden == 0u) &&
            !EMBED_CALL(r2d_game_tree.barred, R2dGameTreeCfg, .index = each.index))
        {
            least = distance;
            nearest = each.index;
        }
    }
    return nearest;
}

// The inspector of the game editor (game_editor.h, game_editor.h). The keys of each line come from
// the read of the keys of reddo2d (game_keys.c). The rows are a static table at a bound that the build proves.
//
// The write of an edit is in game_editor.c. The rows of a selection of more than one instance come from
// game_editor.c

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

// the bytes that follow the first byte of a character in UTF-8, 0x80 to 0xBF
static const char s_follows[] = "\x80\x81\x82\x83\x84\x85\x86\x87\x88\x89\x8A\x8B\x8C\x8D\x8E\x8F"
                                "\x90\x91\x92\x93\x94\x95\x96\x97\x98\x99\x9A\x9B\x9C\x9D\x9E\x9F"
                                "\xA0\xA1\xA2\xA3\xA4\xA5\xA6\xA7\xA8\xA9\xAA\xAB\xAC\xAD\xAE\xAF"
                                "\xB0\xB1\xB2\xB3\xB4\xB5\xB6\xB7\xB8\xB9\xBA\xBB\xBC\xBD\xBE\xBF";

// the text of a value that differs between the selected instances
static const char s_mixed[] = "\xE2\x80\x94";

// the bytes that part the words of a line, and those that end it
static const char s_inspector_gaps[] = " \t\r\n";

_Static_assert(REDDO2D_STYLES == 4u, "the words of the head rows name four blend styles");
_Static_assert(R2D_GAME_EDITOR_ROWS >= ((REDDO2D_HEAD_GAME * REDDO2D_GAME_KEYS) + 1u),
               "the rows hold each head statement and the Current Pixel Ratio");
_Static_assert(R2D_GAME_EDITOR_ROWS >= (4u * REDDO2D_GAME_KEYS), "the rows hold the four lines of a selection");

// the words before the value of each head statement that the inspector shows, at its REDDO2D_HEAD_* code
static const char *const s_head_words[REDDO2D_HEAD_GAME] = {
    "blend_style 0",      "blend_style 1", "blend_style 2", "blend_style 3", "hdr_emulation_scale",
    "light_render_scale", "crop_frame",    "grid_snapping", "filter_mode"};

static GameInspector s_inspector = {.editing = R2D_GAME_EDITOR_NONE, .instance = REDDO2D_NONE};
static Reddo2dGameKey s_inspector_keys[REDDO2D_GAME_KEYS];

// The UTF-16 units of the `bytes` bytes of UTF-8 at `text`. Each first byte of a character is one unit. A character of
// four bytes takes two units, and the three bytes that follow its first byte mark it
static unsigned long long game_inspector_units(const char *text, unsigned long long bytes)
{
    unsigned long long units = 0ULL;
    unsigned long long at = 0ULL;
    while (at < bytes)
    {
        const unsigned long long firsts =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at, .cap = bytes - at, .other = s_follows,
                       .other_cap = sizeof(s_follows) - 1u);
        units += firsts;
        at += firsts;
        const unsigned long long follows = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + at, .cap = bytes - at,
                                                      .other = s_follows, .other_cap = sizeof(s_follows) - 1u);
        units += (follows == 3ULL) ? 1ULL : 0ULL;
        at += follows;
    }
    return units;
}

// the edit ended, and the field emptied
static void inspector_edit_ended(void)
{
    s_inspector.editing = R2D_GAME_EDITOR_NONE;
    s_inspector.field_length = 0u;
    s_inspector.field[0] = '\0';
    s_inspector.refused = REDDO2D_READ;
    s_inspector.alone = 0u;
    s_inspector.blank = 0u;
}

// The bytes of the head of the section of the line that begins at `at` of the `length` bytes at `text`. They are the
// first word of the line, and its second word too where `named` is not 0. The gaps between the words stay
static unsigned int inspector_head_bytes(const char *text, unsigned long long length, unsigned int at, int named)
{
    const char *const line = text + at;
    const unsigned long long room = length - at;
    unsigned long long bytes = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line, .cap = room,
                                          .other = s_inspector_gaps, .other_cap = sizeof(s_inspector_gaps) - 1u);
    if (named)
    {
        bytes += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = line + bytes, .cap = room - bytes,
                            .other = s_inspector_gaps, .other_cap = 2u);
        bytes += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line + bytes, .cap = room - bytes,
                            .other = s_inspector_gaps, .other_cap = sizeof(s_inspector_gaps) - 1u);
    }
    // a line is inside the text of a game, whose length is an unsigned int
    return (unsigned int)bytes;
}

// The rows of the statement on the line `line` that begins at `at` of the `length` bytes at `text`, as a section of the
// kind `kind`. A line whose keys do not read adds no rows, as the read of the game refuses it first
static void inspector_line_read(const char *text, unsigned long long length, unsigned int at, unsigned int line,
                                unsigned int kind)
{
    unsigned int count = 0u;
    // the read of the game took the text, which is at most REDDO2D_FILE_BYTES
    const unsigned int answer =
        EMBED_CALL(reddo2d_game.keys, Reddo2dGameCfg, .text = text, .length = (unsigned int)length, .at = at,
                   .keys_out = s_inspector_keys, .keys_count_out = &count);
    if (answer != REDDO2D_READ)
    {
        return;
    }
    const unsigned int first = s_inspector.count;
    GameInspectorWriteCfg place = {.text = text, .length = length, .at = at, .keys = s_inspector_keys, .count = count};
    place.end = game_inspector_last(&place);
    for (unsigned int key = 0u; key < count; key += 1u)
    {
        const Reddo2dGameKey *const read = &s_inspector_keys[key];
        const unsigned int given = read->at != REDDO2D_NONE;
        GameInspectorRow *const row = &s_inspector.rows[first + key];
        const unsigned int fits = read->length < R2D_GAME_EDITOR_VALUE_BYTES;
        place.word = key;
        place.row_out = row;
        game_inspector_placed(&place);
        row->kind = kind;
        row->shown.line = line;
        row->shown.refused = (given && !fits) ? 1u : 0u;
        const char *const value = (given && fits) ? text + read->at
                                                  : ((given) ? EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg,
                                                                          .answer = REDDO2D_TEXT_LONG, .game = 1u)
                                                             : "");
        // a reason of reddo2d is far below the bound of a value
        const unsigned int bytes = (given && fits) ? read->length
                                                   : (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = value,
                                                                              .cap = R2D_GAME_EDITOR_VALUE_BYTES - 1u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row->shown.value, .src = value, .bytes = bytes);
        row->shown.value[bytes] = '\0';
        row->shown.length = bytes;
    }
    // the second word of a head statement past the blend styles is its value, and that of each other statement is its
    // name
    const int named = (kind < (R2D_GAME_SECTION_HEAD + REDDO2D_HEAD_HDR)) || (kind >= R2D_GAME_SECTION_LAYER);
    EMBED_CALL(r2d_game_sections.added, R2dGameSectionsCfg, .kind = kind, .row = first, .text = text + at,
               .length = inspector_head_bytes(text, length, at, named));
    s_inspector.count = first + count;
}

// The rows of the head of the game, from the `length` bytes at `text`. A head statement that a line gives shows the
// rows of its line. A head statement that no line gives shows one row with no head over it, whose write adds its line
// after the statement `game`. Last comes the Current Pixel Ratio of the camera, which takes no edit
static void inspector_head_read(const Reddo2dGame *game, const char *text, unsigned long long length)
{
    const Reddo2dHeadPlace *const named = &game->head[REDDO2D_HEAD_GAME];
    if (named->line == 0u)
    {
        return;
    }
    // the place of the statement `game` is inside the text, and the bytes to the end of its line are what it holds
    const unsigned int named_end =
        named->at + (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + named->at,
                                             .cap = length - named->at, .other = s_inspector_gaps + 2, .other_cap = 2u);
    for (unsigned int head = 0u; head < REDDO2D_HEAD_GAME; head += 1u)
    {
        const Reddo2dHeadPlace *const place = &game->head[head];
        if (place->line != 0u)
        {
            inspector_line_read(text, length, place->at, place->line, R2D_GAME_SECTION_HEAD + head);
            continue;
        }
        GameInspectorRow *const row = &s_inspector.rows[s_inspector.count];
        *row = (GameInspectorRow){.shown = {.key = s_head_words[head], .line = named->line, .keyed = 1u},
                                  .line_at = named->at,
                                  .at = named_end,
                                  .from = REDDO2D_NONE,
                                  .end = named_end,
                                  .added = 1u,
                                  .kind = R2D_GAME_SECTION_NONE};
        EMBED_CALL(r2d_game_sections.added, R2dGameSectionsCfg, .kind = R2D_GAME_SECTION_NONE,
                   .row = s_inspector.count);
        s_inspector.count += 1u;
    }
    s_inspector.rows[s_inspector.count] = (GameInspectorRow){
        .shown = {.key = "Current Pixel Ratio", .line = named->line, .kind = R2D_GAME_EDITOR_ROW_VALUE},
        .line_at = named->at,
        .at = named_end,
        .from = REDDO2D_NONE,
        .end = named_end,
        .kind = R2D_GAME_SECTION_NONE};
    EMBED_CALL(r2d_game_sections.added, R2dGameSectionsCfg, .kind = R2D_GAME_SECTION_NONE, .row = s_inspector.count);
    s_inspector.count += 1u;
}

// the count of the rows: those of the game, then those of the layers
static unsigned int inspector_rows(void)
{
    return s_inspector.count + game_layer_rows_count(&(GameLayerRowsCfg){.index = 0u});
}

// 1 where an edit of the row `index` goes to each selected instance. The row is one of an instance, of its object or of
// its light, and the selection has more than one instance
static int inspector_grouped(unsigned int index)
{
    return (index < s_inspector.count) && (s_inspector.rows[index].kind <= R2D_GAME_SECTION_LIGHT) &&
           (s_inspector.instance != REDDO2D_NONE) &&
           game_inspector_group_several(&(GameInspectorGroupCfg){.game = s_inspector.game});
}

// 1 where the value of the row `index` differs between the selected instances
static int inspector_mixed(unsigned int index)
{
    return inspector_grouped(index) &&
           game_inspector_group_mixed(&(GameInspectorGroupCfg){.game = s_inspector.game,
                                                               .index = s_inspector.instance,
                                                               .kind = s_inspector.rows[index].kind,
                                                               .word = s_inspector.rows[index].word});
}

// The row `index` into `row`. The row of the Current Pixel Ratio takes the whole scale of the last frame. The value of
// a row that differs between the selected instances is a dash. 1, or 0 past the rows
static int inspector_row(unsigned int index, R2dGameEditorRow *row)
{
    if (index < s_inspector.count)
    {
        *row = s_inspector.rows[index].shown;
        if (row->kind == R2D_GAME_EDITOR_ROW_VALUE)
        {
            VerbaLinea value = mmgr_line_over(row->value, R2D_GAME_EDITOR_VALUE_BYTES);
            mmgr_line_decimal(&value, s_inspector.scale, 1u);
            // the digits of a scale are far below the bound of a value
            row->length = (unsigned int)mmgr_line_finish(&value);
        }
        const GameLiveRowsCfg live = {.index = s_inspector.instance, .row = index, .row_out = row};
        if (game_live_rows_lives(&live))
        {
            game_live_rows_shown(&live);
        }
        if (inspector_mixed(index))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row->value, .src = s_mixed, .bytes = sizeof(s_mixed));
            row->length = sizeof(s_mixed) - 1u;
            row->refused = 0u;
            row->mixed = 1u;
        }
        return 1;
    }
    return game_layer_rows_row(&(GameLayerRowsCfg){.index = index - s_inspector.count, .row_out = row});
}

// The rows of the instance `index` of the game: its line, then its object, its light and its selected point. The light
// has no rows where another selected instance has no light
static void inspector_instance_read(const GameInspectorCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const Reddo2dPlacement *const placement = &game->placements[args->index];
    const Reddo2dObject *const object = &game->objects[placement->object];
    inspector_line_read(args->text, args->length, placement->at, placement->line, R2D_GAME_SECTION_INSTANCE);
    s_inspector.instance = args->index;
    inspector_line_read(args->text, args->length, object->at, object->line, R2D_GAME_SECTION_OBJECT);
    if ((object->lamp != REDDO2D_NONE) &&
        game_inspector_group_shares(&(GameInspectorGroupCfg){.game = game, .kind = R2D_GAME_SECTION_LIGHT}))
    {
        const Reddo2dLight *const light = &game->lights[object->lamp];
        inspector_line_read(args->text, args->length, light->at, light->line, R2D_GAME_SECTION_LIGHT);
    }
    if (args->point_line != 0u)
    {
        inspector_line_read(args->text, args->length, args->point_at, args->point_line, R2D_GAME_SECTION_POINT);
    }
}

static void game_inspector_read(const GameInspectorCfg *args)
{
    s_inspector.count = 0u;
    s_inspector.instance = REDDO2D_NONE;
    EMBED_CALL(r2d_game_sections.cleared, R2dGameSectionsCfg, .at = 0u);
    game_layer_rows_cleared(&(GameLayerRowsCfg){.index = 0u});
    s_inspector.game = args->game;
    const int fits = args->length <= REDDO2D_FILE_BYTES;
    game_inspector_group_read(
        &(GameInspectorGroupCfg){.game = args->game,
                                 .index = (fits && (args->kind == R2D_GAME_TREE_INSTANCE)) ? args->index : REDDO2D_NONE,
                                 .text = args->text,
                                 .length = args->length});
    if (fits && (args->kind == R2D_GAME_TREE_ROOM))
    {
        inspector_head_read(args->game, args->text, args->length);
    }
    if (fits && ((args->kind == R2D_GAME_TREE_ROOM) || (args->kind == R2D_GAME_TREE_LAYER)))
    {
        game_layer_rows_read(
            &(GameLayerRowsCfg){.play_read = args->play_read,
                                .room = args->room,
                                .first = s_inspector.count,
                                .layer = (args->kind == R2D_GAME_TREE_LAYER) ? args->index : REDDO2D_NONE});
    }
    if (fits && (args->kind == R2D_GAME_TREE_INSTANCE))
    {
        inspector_instance_read(args);
    }
    if (fits && ((args->kind == R2D_GAME_TREE_LIGHT) || (args->kind == R2D_GAME_TREE_CARRIED)))
    {
        const Reddo2dGame *const game = args->game;
        // the index of a carried light is that of its instance, whose object has a light
        const unsigned int lamp = (args->kind == R2D_GAME_TREE_LIGHT)
                                      ? args->index
                                      : game->objects[game->placements[args->index].object].lamp;
        inspector_line_read(args->text, args->length, game->lights[lamp].at, game->lights[lamp].line,
                            R2D_GAME_SECTION_LIGHT);
    }
    EMBED_CALL(r2d_game_sections.ended, R2dGameSectionsCfg, .row = inspector_rows());
    if ((s_inspector.editing != R2D_GAME_EDITOR_NONE) && (s_inspector.editing >= inspector_rows()))
    {
        inspector_edit_ended();
    }
}

void r2d_game_editor_folded(const R2dGameEditorCfg *args)
{
    EMBED_CALL(r2d_game_sections.turned, R2dGameSectionsCfg, .index = args->index, .every = args->every);
    if ((s_inspector.editing != R2D_GAME_EDITOR_NONE) &&
        !EMBED_CALL(r2d_game_sections.shows, R2dGameSectionsCfg, .row = s_inspector.editing))
    {
        inspector_edit_ended();
    }
}

static void game_inspector_cleared(const GameInspectorCfg *args)
{
    (void)args;
    s_inspector.count = 0u;
    s_inspector.instance = REDDO2D_NONE;
    s_inspector.game = NULL;
    game_inspector_group_read(&(GameInspectorGroupCfg){.index = REDDO2D_NONE});
    EMBED_CALL(r2d_game_sections.cleared, R2dGameSectionsCfg, .at = 0u);
    game_layer_rows_cleared(&(GameLayerRowsCfg){.index = 0u});
    inspector_edit_ended();
}

// The row of the key `key` in the line of the selected instance, R2D_GAME_EDITOR_NONE for none. The line of the
// instance has the first rows
static unsigned int inspector_own_row(const char *key)
{
    unsigned int row = 0u;
    while ((s_inspector.instance != REDDO2D_NONE) && (row < s_inspector.count) &&
           (s_inspector.rows[row].line_at == s_inspector.rows[0].line_at))
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_inspector.rows[row].shown.key, .other = key,
                       .cap = R2D_GAME_EDITOR_VALUE_BYTES))
        {
            return row;
        }
        row += 1u;
    }
    return R2D_GAME_EDITOR_NONE;
}

static int game_inspector_renamed(const GameInspectorCfg *args)
{
    (void)args;
    const unsigned int row = inspector_own_row("name");
    if ((row == R2D_GAME_EDITOR_NONE) || !EMBED_CALL(r2d_game_editor_row_pressed, R2dGameEditorCfg, .index = row))
    {
        return 0;
    }
    // the field has the name of the active instance, where the row of more than one name has a dash
    const R2dGameEditorRow *const own = &s_inspector.rows[row].shown;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_inspector.field, .src = own->value, .bytes = own->length + 1u);
    s_inspector.field_length = own->length;
    s_inspector.alone = 1u;
    s_inspector.blank = 0u;
    return 1;
}

static void game_inspector_shown(const GameInspectorCfg *args)
{
    R2dGameEditorShown *const shown = args->shown_out;
    s_inspector.scale = shown->scale;
    shown->rows = inspector_rows();
    shown->editing = s_inspector.editing;
    shown->renaming =
        ((s_inspector.editing != R2D_GAME_EDITOR_NONE) && (s_inspector.editing == inspector_own_row("name"))) ? 1u : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown->field, .src = s_inspector.field,
               .bytes = s_inspector.field_length + 1u);
    shown->field_length = s_inspector.field_length;
    shown->field_refusal =
        (s_inspector.refused == REDDO2D_READ)
            ? NULL
            : EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = s_inspector.refused, .game = 1u);
}

int r2d_game_editor_inspected(const R2dGameEditorCfg *args)
{
    const GameProfileCfg profile = {.index = args->index, .row_out = args->row_out};
    if (game_profile_open(&profile))
    {
        return game_profile_row(&profile);
    }
    const GameBatchCfg batch = {.index = args->index, .row_out = args->row_out};
    return game_batch_open(&batch) ? game_batch_row(&batch) : inspector_row(args->index, args->row_out);
}

int r2d_game_editor_row_pressed(const R2dGameEditorCfg *args)
{
    const GameProfileCfg profile = {.index = args->index};
    if (game_profile_open(&profile))
    {
        return game_profile_pressed(&profile);
    }
    const GameBatchCfg batch = {.index = args->index};
    if (game_batch_open(&batch))
    {
        return game_batch_pressed(&batch);
    }
    R2dGameEditorRow row;
    if (!inspector_row(args->index, &row) || (row.refused != 0u) || (row.kind == R2D_GAME_EDITOR_ROW_VALUE))
    {
        return 0;
    }
    // the field of a mixed value begins empty, and it writes nothing until the reader changes it
    row.length = (row.mixed != 0u) ? 0u : row.length;
    row.value[row.length] = '\0';
    s_inspector.editing = args->index;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_inspector.field, .src = row.value, .bytes = row.length + 1u);
    s_inspector.field_length = row.length;
    s_inspector.refused = REDDO2D_READ;
    s_inspector.alone = 0u;
    s_inspector.blank = row.mixed;
    return 1;
}

int r2d_game_editor_typed(const R2dGameEditorCfg *args)
{
    if (s_inspector.editing == R2D_GAME_EDITOR_NONE)
    {
        return 0;
    }
    const unsigned long long room = R2D_GAME_EDITOR_VALUE_BYTES - 1u - s_inspector.field_length;
    // a text takes a blank, the first of the gaps, and its write puts it in quotes
    R2dGameEditorRow row = {.spaced = 0u};
    const unsigned int blank = (inspector_row(s_inspector.editing, &row) && (row.spaced != 0u)) ? 1u : 0u;
    const int parted = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = args->text, .cap = args->length,
                                  .other = s_inspector_gaps + blank,
                                  .other_cap = sizeof(s_inspector_gaps) - 1u - blank) != args->length;
    s_inspector.refused = (args->length > room) ? REDDO2D_TEXT_LONG : (parted ? REDDO2D_WORD_COUNT : REDDO2D_READ);
    if (s_inspector.refused != REDDO2D_READ)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_inspector.field + s_inspector.field_length, .src = args->text,
               .bytes = args->length);
    // the room of the field is below R2D_GAME_EDITOR_VALUE_BYTES
    s_inspector.field_length += (unsigned int)args->length;
    s_inspector.field[s_inspector.field_length] = '\0';
    s_inspector.blank = 0u;
    return 1;
}

// The last character of the field taken out. Each step back over a byte that follows the first byte of a character is
// a step of the decode of UTF-8
static void inspector_erased(void)
{
    unsigned int length = s_inspector.field_length;
    // Explicit cast reads each byte of the field as the unsigned byte that chr seeks
    while ((length > 0u) && (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = s_follows, .cap = sizeof(s_follows) - 1u,
                                        .byte = (uint8_t)s_inspector.field[length - 1u]) != NULL))
    {
        length -= 1u;
    }
    length -= (length > 0u) ? 1u : 0u;
    s_inspector.field_length = length;
    s_inspector.field[length] = '\0';
    s_inspector.refused = REDDO2D_READ;
    s_inspector.blank = 0u;
}

// 1 where an edit goes to the instance `at` too: it is the instance of the rows, or with `grouped` a selected one
static int inspector_takes(unsigned int at, int grouped)
{
    return (at == s_inspector.instance) || (grouped && game_inspector_group_has(&(GameInspectorGroupCfg){.index = at}));
}

// 1 where an instance that the edit goes to has a child in `game`
static int inspector_parent(const Reddo2dGame *game, int grouped)
{
    unsigned int at = 0u;
    while ((at < game->count.placements) &&
           ((game->placements[at].parent == REDDO2D_NONE) || !inspector_takes(game->placements[at].parent, grouped)))
    {
        at += 1u;
    }
    return at < game->count.placements;
}

// The field put into the world for each instance that the edit goes to. The answer is REDDO2D_READ, or the reason of
// the first instance that does not take it
static unsigned int inspector_played(const Reddo2dGame *game, int grouped)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < game->count.placements); at += 1u)
    {
        const GameLiveCfg lives = {.index = at};
        // an instance that the world has no more takes no value, and the others do
        if (inspector_takes(at, grouped) && ((at == s_inspector.instance) || (game_live_row(&lives) != REDDO2D_NONE)))
        {
            answer = game_live_rows_entered(&(GameLiveRowsCfg){.index = at,
                                                               .row = s_inspector.editing,
                                                               .field = s_inspector.field,
                                                               .field_length = s_inspector.field_length});
        }
    }
    return answer;
}

// The field written to the place of its row. A row of an instance that plays goes to the world, and a row of a layer
// goes to its map. The name of an instance goes to each line that has it. Each other row goes to the view `args->key`.
// With `states`, the field is a state of the instances. The answer is REDDO2D_READ, REDDO2D_UNKNOWN where nothing
// changed, or the reason why the field does not go in
static unsigned int inspector_put(const GameInspectorCfg *args, int states)
{
    const unsigned int editing = s_inspector.editing;
    const int grouped = (s_inspector.alone == 0u) && inspector_grouped(editing);
    if (game_live_rows_lives(&(GameLiveRowsCfg){.index = s_inspector.instance, .row = editing}))
    {
        return inspector_played(args->game, grouped);
    }
    // an instance with no child can lose its name, as it can lose each other key
    if ((editing == inspector_own_row("name")) &&
        ((s_inspector.field_length != 0u) || inspector_parent(args->game, grouped)))
    {
        return EMBED_CALL(game_rename_written, GameRenameCfg, .game = args->game, .key = args->key,
                          .name = s_inspector.field, .index = s_inspector.instance, .every = grouped);
    }
    if (grouped)
    {
        const GameInspectorRow *const row = &s_inspector.rows[editing];
        return game_inspector_group_entered(
            &(GameInspectorGroupCfg){.game = args->game,
                                     .kind = row->kind,
                                     .word = row->word,
                                     .key = args->key,
                                     .field = s_inspector.field,
                                     .field_length = s_inspector.field_length,
                                     .states = states,
                                     .active = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_inspector.field,
                                                          .other = "true", .cap = R2D_GAME_EDITOR_VALUE_BYTES)});
    }
    if (editing < s_inspector.count)
    {
        return game_inspector_entered(&(GameInspectorWriteCfg){.row = &s_inspector.rows[editing],
                                                               .key = args->key,
                                                               .field = s_inspector.field,
                                                               .field_length = s_inspector.field_length});
    }
    return game_layer_rows_entered(&(GameLayerRowsCfg){.index = editing - s_inspector.count,
                                                       .field = s_inspector.field,
                                                       .field_length = s_inspector.field_length})
               ? REDDO2D_READ
               : REDDO2D_UNKNOWN;
}

// The field written as inspector_put writes it, with the reason of a refusal for its row. 1 where something changed
static int inspector_written(const GameInspectorCfg *args, int states)
{
    const unsigned int answer = inspector_put(args, states);
    s_inspector.refused = (answer == REDDO2D_UNKNOWN) ? REDDO2D_READ : answer;
    return answer == REDDO2D_READ;
}

static int game_inspector_keyed(const GameInspectorCfg *args)
{
    if (s_inspector.editing == R2D_GAME_EDITOR_NONE)
    {
        return R2D_GAME_EDITOR_PASSED;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Backspace", .cap = 16u))
    {
        inspector_erased();
        return R2D_GAME_EDITOR_TAKEN;
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Escape", .cap = 16u))
    {
        inspector_edit_ended();
        return R2D_GAME_EDITOR_TAKEN;
    }
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Enter", .cap = 16u))
    {
        return R2D_GAME_EDITOR_TAKEN;
    }
    // the field of a mixed value with no change leaves each value as it is
    const int written = (s_inspector.blank == 0u) && inspector_written(args, 0);
    if (s_inspector.refused != REDDO2D_READ)
    {
        return R2D_GAME_EDITOR_TAKEN;
    }
    inspector_edit_ended();
    return written ? R2D_GAME_EDITOR_WRITTEN : R2D_GAME_EDITOR_TAKEN;
}

static int game_inspector_toggled(const GameInspectorCfg *args)
{
    const unsigned int at = inspector_own_row("active_self");
    R2dGameEditorRow row;
    if ((at == R2D_GAME_EDITOR_NONE) || !inspector_row(at, &row) || (row.refused != 0u))
    {
        return 0;
    }
    const GameLiveRowsCfg live = {.index = s_inspector.instance, .row = at, .row_out = &row};
    const Reddo2dPlacement *const placement = &args->game->placements[s_inspector.instance];
    const int lives = game_live_rows_lives(&live);
    if (lives)
    {
        // a mixed row has a dash in place of the state of the active instance
        game_live_rows_shown(&live);
    }
    const int active = lives ? (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row.value, .other = "true",
                                           .cap = R2D_GAME_EDITOR_VALUE_BYTES) != 0)
                             : (placement->value[REDDO2D_PLACEMENT_ACTIVE] != 0);
    const int plain = args->game->objects[placement->object].value[REDDO2D_OBJECT_ACTIVE] != 0;
    // One instance in the text with the state of its object needs no key. The write of more than one tests that for
    // each
    const int needless = !lives && !inspector_grouped(at) && (plain != active);
    VerbaLinea put = mmgr_line_over(s_inspector.field, sizeof(s_inspector.field));
    mmgr_line_put(&put, needless ? "" : (active ? "false" : "true"));
    // the two states are far below the bound of a value
    s_inspector.field_length = (unsigned int)mmgr_line_finish(&put);
    s_inspector.editing = at;
    s_inspector.refused = REDDO2D_READ;
    s_inspector.alone = 0u;
    const int written = inspector_written(args, 1);
    inspector_edit_ended();
    return written;
}

// The lines that the selected instances share in the inspector (game_editor.h). Two
// instances of one object have one line of it, and thus the module lists each line once, in the order of the text.
//
// The write copies that of a family (game_editor.c). The span from the first line to the last one goes to the view as
// one replace, and the text between the lines stays. The first read of the text gives the size of the cell, and the
// second read fills it

// the kinds of a line that instances can share
#define GROUP_KINDS 3u

// the words of an `instance` line before its keys: the object, x and y
#define GROUP_PLACES 3u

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

static GameInspectorGroup s_inspector_group;
static Reddo2dGameKey s_group_keys[REDDO2D_GAME_KEYS];
static Reddo2dGameKey s_others[REDDO2D_GAME_KEYS];

// The write of the lines. First the call, then the cell of the text that goes in and its size. Then the answer, and the
// replace
typedef struct
{
    const GameInspectorGroupCfg *args;
    char *put;
    size_t room;
    unsigned int answer;
    GameReplace replace;
} GameInspectorGroupEntry;

// a line of the statement `owner` at the place `at`, whose number is `number`, put after the lines
static void group_line_added(unsigned int owner, unsigned int at, unsigned int number)
{
    s_inspector_group.at[s_inspector_group.lines] = at;
    s_inspector_group.number[s_inspector_group.lines] = number;
    s_inspector_group.owner[s_inspector_group.lines] = owner;
    s_inspector_group.lines += 1u;
}

// the light of the object of the instance `at`, REDDO2D_NONE for none
static unsigned int group_lamp(const Reddo2dGame *game, unsigned int at)
{
    return game->objects[game->placements[at].object].lamp;
}

// 1 where a selected instance has the object or the light `owner` of the kind `kind`
static int group_owned(const Reddo2dGame *game, unsigned int kind, unsigned int owner)
{
    unsigned int at = 0u;
    while ((at < s_inspector_group.instances) &&
           ((s_inspector_group.marks[at] == 0u) ||
            (((kind == R2D_GAME_SECTION_OBJECT) ? game->placements[at].object : group_lamp(game, at)) != owner)))
    {
        at += 1u;
    }
    return at < s_inspector_group.instances;
}

// the lines of the kind `kind` that the selection has, each one once in the list
static void group_listed(const Reddo2dGame *game, unsigned int kind)
{
    s_inspector_group.lines = 0u;
    for (unsigned int at = 0u; (kind == R2D_GAME_SECTION_INSTANCE) && (at < s_inspector_group.instances); at += 1u)
    {
        if (s_inspector_group.marks[at] != 0u)
        {
            group_line_added(at, game->placements[at].at, game->placements[at].line);
        }
    }
    for (unsigned int at = 0u; (kind == R2D_GAME_SECTION_OBJECT) && (at < game->count.objects); at += 1u)
    {
        if (group_owned(game, kind, at))
        {
            group_line_added(at, game->objects[at].at, game->objects[at].line);
        }
    }
    for (unsigned int at = 0u; (kind == R2D_GAME_SECTION_LIGHT) && (at < game->count.lights); at += 1u)
    {
        if (group_owned(game, kind, at))
        {
            group_line_added(at, game->lights[at].at, game->lights[at].line);
        }
    }
}

// The keys of the line at `at` of the `length` bytes at `text` into `keys`. The answer is the count of them, 0 where
// the line does not read
static unsigned int group_keyed(const char *text, unsigned long long length, unsigned int at, Reddo2dGameKey *keys)
{
    unsigned int count = 0u;
    // the read of the game took the text, which is at most REDDO2D_FILE_BYTES
    const int reads = (at < length) && (length <= REDDO2D_FILE_BYTES) &&
                      (EMBED_CALL(reddo2d_game.keys, Reddo2dGameCfg, .text = text, .length = (unsigned int)length,
                                  .at = at, .keys_out = keys, .keys_count_out = &count) == REDDO2D_READ);
    return reads ? count : 0u;
}

// 1 where two keys of the text `text` have one value: both lines give the same bytes, or neither of them gives one
static int group_alike(const char *text, const Reddo2dGameKey *one, const Reddo2dGameKey *other)
{
    const int given = one->at != REDDO2D_NONE;
    return (given == (other->at != REDDO2D_NONE)) &&
           (!given || ((one->length == other->length) &&
                       (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text + one->at, .other = text + other->at,
                                   .bytes = (embed_word)one->length) == 0)));
}

// the keys of the kind `kind` whose value differs between the lines that the selection has
static void group_compared(const GameInspectorGroupCfg *args, unsigned int kind)
{
    group_listed(args->game, kind);
    const unsigned int count = (s_inspector_group.lines != 0u)
                                   ? group_keyed(args->text, args->length, s_inspector_group.at[0], s_group_keys)
                                   : 0u;
    for (unsigned int line = 1u; line < s_inspector_group.lines; line += 1u)
    {
        const unsigned int others = group_keyed(args->text, args->length, s_inspector_group.at[line], s_others);
        for (unsigned int word = 0u; word < count; word += 1u)
        {
            const int alike = (word < others) && group_alike(args->text, &s_group_keys[word], &s_others[word]);
            s_inspector_group.mixed[kind][word] = alike ? s_inspector_group.mixed[kind][word] : 1u;
        }
    }
}

static int game_inspector_group_several(const GameInspectorGroupCfg *args)
{
    (void)args;
    return s_inspector_group.count > 1u;
}

static int game_inspector_group_has(const GameInspectorGroupCfg *args)
{
    return (args->index < s_inspector_group.instances) && (s_inspector_group.marks[args->index] != 0u);
}

static int game_inspector_group_shares(const GameInspectorGroupCfg *args)
{
    return (args->kind != R2D_GAME_SECTION_LIGHT) || !group_owned(args->game, args->kind, REDDO2D_NONE);
}

static void game_inspector_group_read(const GameInspectorGroupCfg *args)
{
    s_inspector_group.count = 0u;
    s_inspector_group.instances = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_inspector_group.mixed, .val = 0,
               .bytes = sizeof(s_inspector_group.mixed));
    if (args->index == REDDO2D_NONE)
    {
        return;
    }
    s_inspector_group.instances = args->game->count.placements;
    r2d_game_picks.marked(
        &(R2dGamePicksCfg){.count = s_inspector_group.instances, .tops_out = s_inspector_group.marks});
    for (unsigned int at = 0u; at < s_inspector_group.instances; at += 1u)
    {
        s_inspector_group.marks[at] = (s_inspector_group.marks[at] == GROUP_CHOSEN) ? 1u : 0u;
        s_inspector_group.count += s_inspector_group.marks[at];
    }
    if (game_inspector_group_several(args))
    {
        group_compared(args, R2D_GAME_SECTION_OBJECT);
        group_compared(args, R2D_GAME_SECTION_LIGHT);
    }
}

// the instance `index` as the inspector shows it into `out`: that of the world in a play, and else that of the text
static int group_placement(const Reddo2dGame *game, unsigned int index, Reddo2dPlacement *out)
{
    const GameLiveCfg live = {.index = index, .placement_out = out};
    if (game_live_plays(&live))
    {
        return game_live_placement(&live);
    }
    *out = game->placements[index];
    return 1;
}

// 1 where the value `word` of the instances `one` and `other` differs
static int group_differs(const Reddo2dPlacement *one, const Reddo2dPlacement *other, unsigned int word)
{
    if (word < GROUP_PLACES)
    {
        const int apart[GROUP_PLACES] = {one->object != other->object, one->x != other->x, one->y != other->y};
        return apart[word];
    }
    const unsigned int key = word - GROUP_PLACES;
    if (key < REDDO2D_PLACEMENT_VALUES)
    {
        return one->value[key] != other->value[key];
    }
    // two instances have one name only where neither has a name
    return (key == REDDO2D_PLACEMENT_NAME) ? ((one->name[0] != '\0') || (other->name[0] != '\0'))
                                           : (one->parent != other->parent);
}

static int game_inspector_group_mixed(const GameInspectorGroupCfg *args)
{
    if (!game_inspector_group_several(args) || (args->kind >= GROUP_KINDS))
    {
        return 0;
    }
    if (args->kind != R2D_GAME_SECTION_INSTANCE)
    {
        return s_inspector_group.mixed[args->kind][args->word] != 0u;
    }
    Reddo2dPlacement own;
    int mixed = 0;
    const int lives = group_placement(args->game, args->index, &own);
    for (unsigned int at = 0u; lives && !mixed && (at < s_inspector_group.instances); at += 1u)
    {
        Reddo2dPlacement other;
        mixed = (s_inspector_group.marks[at] != 0u) && (at != args->index) && group_placement(args->game, at, &other) &&
                group_differs(&own, &other, args->word);
    }
    return mixed;
}

// the end of the line that begins at `at`
static unsigned int group_end(const EachTextLengthCfg *args, unsigned int at)
{
    // the length is REDDO2D_FILE_BYTES at most, as inspector_group_fits tested
    return EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = (unsigned int)args->length,
                      .at = at);
}

// 1 where the text has the place of each line
static int inspector_group_fits(const EachTextLengthCfg *args)
{
    return (args->length <= REDDO2D_FILE_BYTES) && (s_inspector_group.at[s_inspector_group.lines - 1u] < args->length);
}

// the room of the lines, inside the call that reads the text
static void group_measured(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the lines
    GameInspectorGroupEntry *const entry = (GameInspectorGroupEntry *)args->context;
    if (inspector_group_fits(args))
    {
        entry->room =
            (size_t)(group_end(args, s_inspector_group.at[s_inspector_group.lines - 1u]) - s_inspector_group.at[0]) +
            ((size_t)s_inspector_group.lines * (size_t)GAME_INSPECTOR_ENTRY_BYTES) + 1u;
    }
}

// The line `line` of the list onto `out` with its new value. The answer is that of game_inspector_span, and
// REDDO2D_UNKNOWN for a line that the text has no more
static unsigned int group_line_put(const EachTextLengthCfg *args, const GameInspectorGroupCfg *cfg, unsigned int line,
                                   VerbaLinea *out)
{
    const unsigned int at = s_inspector_group.at[line];
    const unsigned int count = group_keyed(args->text, args->length, at, s_group_keys);
    const unsigned int end = group_end(args, at);
    if (cfg->word >= count)
    {
        mmgr_line_put_n(out, args->text + at, end - at);
        return REDDO2D_UNKNOWN;
    }
    GameInspectorRow row;
    GameInspectorWriteCfg write = {.text = args->text,
                                   .length = args->length,
                                   .at = at,
                                   .keys = s_group_keys,
                                   .count = count,
                                   .word = cfg->word,
                                   .row_out = &row};
    write.end = game_inspector_last(&write);
    game_inspector_placed(&write);
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    char value[GAME_INSPECTOR_ENTRY_BYTES];
    VerbaLinea put = mmgr_line_over(value, sizeof(value));
    // an instance with the state of its object needs no key
    const int plain = cfg->states && ((cfg->game->objects[cfg->game->placements[s_inspector_group.owner[line]].object]
                                           .value[REDDO2D_OBJECT_ACTIVE] != 0) == (cfg->active != 0));
    write.row = &row;
    write.line = args->text + at;
    write.field = cfg->field;
    write.field_length = plain ? 0u : cfg->field_length;
    write.put = &put;
    write.from_out = &from;
    write.to_out = &to;
    const unsigned int answer = game_inspector_span(&write);
    mmgr_line_put_n(out, args->text + at, from);
    mmgr_line_put_n(out, value, mmgr_line_finish(&put));
    mmgr_line_put_n(out, args->text + at + to, (end - at) - to);
    return answer;
}

// The lines built into the cell, inside the call that reads the text
static void group_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the lines
    GameInspectorGroupEntry *const entry = (GameInspectorGroupEntry *)args->context;
    if (!inspector_group_fits(args))
    {
        return;
    }
    const unsigned int last = s_inspector_group.lines - 1u;
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    unsigned int from = s_inspector_group.at[0];
    for (unsigned int line = 0u; line < s_inspector_group.lines; line += 1u)
    {
        mmgr_line_put_n(&out, args->text + from, s_inspector_group.at[line] - from);
        const unsigned int answer = group_line_put(args, entry->args, line, &out);
        entry->answer = (answer == REDDO2D_UNKNOWN) ? entry->answer : answer;
        from = group_end(args, s_inspector_group.at[line]);
    }
    const unsigned long long bytes = mmgr_line_finish(&out);
    // the same text is no change, and it makes no step of the undo
    const int same = (bytes == (unsigned long long)(from - s_inspector_group.at[0])) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->text + s_inspector_group.at[0],
                                 .other = entry->put, .bytes = (embed_word)bytes) == 0);
    entry->replace = (GameReplace){
        .put = entry->put,
        .length = bytes,
        .from_line = (unsigned long long)s_inspector_group.number[0] - 1ULL,
        .to_line = (unsigned long long)s_inspector_group.number[last] - 1ULL,
        .to_column = game_inspector_units(args->text + s_inspector_group.at[last], from - s_inspector_group.at[last]),
        .ready = (entry->answer == REDDO2D_READ) && (bytes != 0ULL) && !same};
}

static unsigned int game_inspector_group_entered(const GameInspectorGroupCfg *args)
{
    GameInspectorGroupEntry entry = {.args = args, .answer = REDDO2D_UNKNOWN};
    group_listed(args->game, args->kind);
    if (s_inspector_group.lines != 0u)
    {
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = group_measured,
                         .context = &entry);
    }
    entry.put = (entry.room != 0u) ? g_platform_guard->temporary_buf_alloc(entry.room, g_game_editor_owner) : NULL;
    if (entry.put == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const int sent = game_replace_sent(&(GameReplaceCfg){
        .key = args->key, .each = group_built, .context = &entry, .replace = &entry.replace, .drag = VIEW_DRAG_NONE});
    g_platform_guard->buf_release(entry.put, g_game_editor_owner);
    return (entry.answer != REDDO2D_READ) ? entry.answer : (sent ? REDDO2D_READ : REDDO2D_UNKNOWN);
}

// The write of an edit of the inspector (game_editor.h). It finds the place in the
// line in UTF-16 units. Then it sends one replace, and the view takes it as one step of the undo (game_editor.h). The
// module takes no memory

// the bytes that part the words of a line, and those that end it
static const char s_write_gaps[] = " \t\r\n";

// The write of an edit, laid against its line inside the call that reads the text. First the call, then the text that
// goes in. Last the answer of the span, and the replace
typedef struct
{
    const GameInspectorWriteCfg *args;
    char put[GAME_INSPECTOR_ENTRY_BYTES];
    unsigned int answer;
    GameReplace replace;
} GameInspectorEntry;

static unsigned int game_inspector_last(const GameInspectorWriteCfg *args)
{
    unsigned int end = args->at;
    for (unsigned int key = 0u; key < args->count; key += 1u)
    {
        const int given = args->keys[key].at != REDDO2D_NONE;
        const StatementWord word = {args->text + (given ? args->keys[key].at : 0u), args->keys[key].length};
        // each end of a word is inside the text, whose length is an unsigned int
        const unsigned int past =
            given ? (unsigned int)(statement_word_end(args->text + args->length, word) - args->text) : 0u;
        end = (past > end) ? past : end;
    }
    return end;
}

static void game_inspector_placed(const GameInspectorWriteCfg *args)
{
    const Reddo2dGameKey *const key = &args->keys[args->word];
    const int given = key->at != REDDO2D_NONE;
    const StatementWord word = {args->text + (given ? key->at : 0u), key->length};
    // each end of a word is inside the text, whose length is an unsigned int
    *args->row_out = (GameInspectorRow){
        .shown = {.key = key->key, .given = given ? 1u : 0u, .keyed = key->keyed, .spaced = key->spaced},
        .line_at = args->at,
        .at = given ? (unsigned int)(statement_word_from(args->text, word) - args->text) : REDDO2D_NONE,
        .past = given ? (unsigned int)(statement_word_end(args->text + args->length, word) - args->text) : 0u,
        .from = key->from,
        .end = args->end,
        .word = args->word};
}

static unsigned int game_inspector_span(const GameInspectorWriteCfg *args)
{
    const GameInspectorRow *const row = args->row;
    const int empty = args->field_length == 0u;
    if (empty && ((row->shown.given == 0u) || (row->from == REDDO2D_NONE)))
    {
        return (row->shown.given == 0u) ? REDDO2D_UNKNOWN : REDDO2D_WORD_COUNT;
    }
    if (empty)
    {
        // Explicit cast reads the byte before the key as the unsigned byte that chr seeks
        const int gap = (row->from > row->line_at) &&
                        (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = s_write_gaps, .cap = 2u,
                                    .byte = (uint8_t)args->line[row->from - row->line_at - 1u]) != NULL);
        *args->from_out = (unsigned long long)(row->from - row->line_at) - (gap ? 1ULL : 0ULL);
        *args->to_out = (unsigned long long)(row->past - row->line_at);
        return REDDO2D_READ;
    }
    const int given = row->shown.given != 0u;
    *args->from_out = (unsigned long long)((given ? row->at : row->end) - row->line_at);
    *args->to_out = (unsigned long long)((given ? row->past : row->end) - row->line_at);
    if (!given)
    {
        mmgr_line_ch(args->put, (row->added != 0u) ? '\n' : ' ');
    }
    if (!given && (row->shown.keyed != 0u))
    {
        mmgr_line_put(args->put, row->shown.key);
        mmgr_line_ch(args->put, ' ');
    }
    // a word with a gap goes in quotes
    const int parted = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = args->field, .cap = args->field_length,
                                  .other = s_write_gaps, .other_cap = sizeof(s_write_gaps) - 1u) != args->field_length;
    mmgr_line_put(args->put, parted ? "\"" : "");
    mmgr_line_put_n(args->put, args->field, args->field_length);
    mmgr_line_put(args->put, parted ? "\"" : "");
    return REDDO2D_READ;
}

// The write of the edit laid against the line of its row, inside the call that reads the text
static void inspector_entry_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the edit
    GameInspectorEntry *const entry = (GameInspectorEntry *)args->context;
    const GameInspectorRow *const row = entry->args->row;
    if (row->end > args->length)
    {
        return;
    }
    const char *const line = args->text + row->line_at;
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    VerbaLinea put = mmgr_line_over(entry->put, sizeof(entry->put));
    GameInspectorWriteCfg span = *entry->args;
    span.line = line;
    span.put = &put;
    span.from_out = &from;
    span.to_out = &to;
    entry->answer = game_inspector_span(&span);
    if (entry->answer != REDDO2D_READ)
    {
        return;
    }
    const unsigned long long number = (unsigned long long)row->shown.line - 1ULL;
    const unsigned long long column = game_inspector_units(line, from);
    entry->replace = (GameReplace){.put = entry->put,
                                   .length = mmgr_line_finish(&put),
                                   .from_line = number,
                                   .from_column = column,
                                   .to_line = number,
                                   .to_column = column + game_inspector_units(line + from, to - from),
                                   .ready = 1};
}

static unsigned int game_inspector_entered(const GameInspectorWriteCfg *args)
{
    GameInspectorEntry entry = {.args = args, .answer = REDDO2D_UNKNOWN};
    const int sent = game_replace_sent(&(GameReplaceCfg){.key = args->key,
                                                         .each = inspector_entry_read,
                                                         .context = &entry,
                                                         .replace = &entry.replace,
                                                         .drag = VIEW_DRAG_NONE});
    return (entry.answer != REDDO2D_READ) ? entry.answer : (sent ? REDDO2D_READ : REDDO2D_UNKNOWN);
}

// The rows of the layers of the map of the room (game_editor.h). The places of the keys and of
// the layers come from the keys of the map (map_keys.c), in bytes of its text. The rows are a static table at
// GAME_LAYER_ROWS_EACH for each of REDDO2D_MAP_LAYERS layers: the order of the layer, then its keys.
//
// The write copies the write of the inspector (game_editor.c). It finds the line and the UTF-16 unit of each end of
// its span. Then it sends one replace, and the view takes it as one step of the undo. A move of a layer takes its text
// to the place of another layer with the same parent. The text of the span goes into one cell on the temporary tier,
// and the write gives the cell back

// the rows of a layer: its order, then its keys
#define GAME_LAYER_ROWS_EACH (REDDO2D_MAP_KEYS + 1u)

// the rows of the layers of the map
#define GAME_LAYER_ROWS_ROWS (REDDO2D_MAP_LAYERS * GAME_LAYER_ROWS_EACH)

// a key and its value as a write puts them, with quotes or an equals sign, and the 0 at the end
#define GAME_LAYER_ROWS_PUT_BYTES (R2D_GAME_EDITOR_VALUE_BYTES + 64u)

// the most digits of an order, which is below REDDO2D_MAP_LAYERS
#define GAME_LAYER_ROWS_ORDER_DIGITS 2u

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

// The write of a key, laid against the text of the view of the map inside the call that reads it. First the key and
// the value that the row shows. Then the field, the text that goes in and its bytes. Then the line and the unit of
// each end of the span that the text replaces. Last, whether a write is ready
typedef struct
{
    const Reddo2dMapKey *key;
    const R2dGameEditorRow *shown;
    const char *field;
    unsigned int field_length;
    char put[GAME_LAYER_ROWS_PUT_BYTES];
    unsigned long long length;
    Position from;
    Position to;
    int ready;
} GameLayerRowsEntry;

// The move of a layer, laid against the text of the view of the map inside the call that reads it. First the layer
// that moves, its sibling beside it toward the target, and the target. Then whether it moves to a later place. Then
// the cell of the text of the span and its bytes, and the line and the unit of each end of the span
typedef struct
{
    const Reddo2dMapLayerPlace *moved;
    const Reddo2dMapLayerPlace *beside;
    const Reddo2dMapLayerPlace *target;
    int later;
    char *put;
    unsigned int length;
    Position from;
    Position to;
} GameLayerRowsMove;

static GameLayerRows s_layer_rows;

// the bytes that begin the text of a layer: an element of TMX or an object of TMJ
static const char s_layer_heads[] = "<{";

// the digits of an order
static const char s_digits[] = "0123456789";

// The line of the byte `byte` of `text`, from 0, and its UTF-16 unit in that line. The walk jumps from each line end
// to the next with chr
static Position layers_place(const char *text, unsigned int byte)
{
    unsigned int start = 0u;
    unsigned long long line = 0ULL;
    const char *end = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = byte, .byte = '\n');
    while (end != NULL)
    {
        line += 1ULL;
        // a place inside the text of a map, whose length is an unsigned int
        start = (unsigned int)(end - text) + 1u;
        end = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + start, .cap = byte - start, .byte = '\n');
    }
    return (Position){line, game_inspector_units(text + start, byte - start)};
}

// The row `row` of the key `key` of a layer, read from the text of the map at `text`. A value past its bound refuses
// the row, and its value holds the reason
static void layers_row_read(R2dGameEditorRow *row, const Reddo2dMapKey *key, const char *text)
{
    const int fits = key->length < R2D_GAME_EDITOR_VALUE_BYTES;
    const char *const reason =
        EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = REDDO2D_TEXT_LONG, .game = 1u);
    const char *const value = fits ? text + key->at : reason;
    // a reason of reddo2d is far below the bound of a value
    const unsigned int bytes = fits ? (key->given ? key->length : 0u)
                                    : (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = reason,
                                                               .cap = R2D_GAME_EDITOR_VALUE_BYTES - 1u);
    // the place of a key is inside the text of the map, whose line count is far inside an unsigned int
    const unsigned int line = (unsigned int)layers_place(text, key->given ? key->at : key->from).line + 1u;
    *row =
        (R2dGameEditorRow){.key = key->key, .line = line, .given = key->given, .keyed = 1u, .refused = fits ? 0u : 1u};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row->value, .src = value, .bytes = bytes);
    row->value[bytes] = '\0';
    row->length = bytes;
}

// The row `row` of the order of the layer at `place`, read from the text of the map at `text`. Its value
// is the place of the layer among its siblings
static void layers_order_read(R2dGameEditorRow *row, const Reddo2dMapLayerPlace *place, const char *text)
{
    // the place of a layer is inside the text of the map, whose line count is far inside an unsigned int
    const unsigned int line = (unsigned int)layers_place(text, place->from).line + 1u;
    *row = (R2dGameEditorRow){.key = "order", .line = line, .given = 1u, .keyed = 1u};
    VerbaLinea value = mmgr_line_over(row->value, sizeof(row->value));
    mmgr_line_decimal(&value, place->place, 1u);
    // the digits of a place below REDDO2D_MAP_LAYERS
    row->length = (unsigned int)mmgr_line_finish(&value);
}

static void game_layer_rows_read(const GameLayerRowsCfg *args)
{
    s_layer_rows.count = 0u;
    const Reddo2dPlay *const play = args->play_read;
    if ((play == NULL) || (args->room >= play->game.count.maps) ||
        (EMBED_CALL(reddo2d_play.beside, Reddo2dPlayCfg, .path = play->game_path,
                    .name = play->game.maps[args->room].path, .path_out = s_layer_rows.path) != REDDO2D_READ))
    {
        return;
    }
    char *text = NULL;
    unsigned int length = 0u;
    if (EMBED_CALL(reddo2d_play.text_read, Reddo2dPlayCfg, .play_read = play, .path = s_layer_rows.path,
                   .owner = g_game_editor_owner, .text_out = &text, .length_out = &length) != REDDO2D_READ)
    {
        return;
    }
    unsigned int layers = 0u;
    const unsigned int answer =
        EMBED_CALL(reddo2d_map.keys, Reddo2dMapCfg, .text = text, .length = length, .keys_out = s_layer_rows.keys,
                   .places_out = s_layer_rows.places, .layers_out = &layers, .owner = g_game_editor_owner);
    const Reddo2dMap *const map = &play->maps[args->room];
    const unsigned int shown = ((answer == REDDO2D_READ) && (layers == map->layers_count)) ? layers : 0u;
    for (unsigned int layer = 0u; layer < shown; layer += 1u)
    {
        R2dGameEditorRow *const rows = &s_layer_rows.rows[layer * GAME_LAYER_ROWS_EACH];
        layers_order_read(&rows[0], &s_layer_rows.places[layer], text);
        for (unsigned int key = 0u; key < REDDO2D_MAP_KEYS; key += 1u)
        {
            layers_row_read(&rows[1u + key], &s_layer_rows.keys[(layer * REDDO2D_MAP_KEYS) + key], text);
        }
        s_layer_rows.after[layer] = REDDO2D_NONE;
        const unsigned int before = s_layer_rows.places[layer].before;
        if (before != REDDO2D_NONE)
        {
            s_layer_rows.after[before] = layer;
        }
    }
    const int alone = args->layer < shown;
    s_layer_rows.first = alone ? (args->layer * GAME_LAYER_ROWS_EACH) : 0u;
    s_layer_rows.count = (alone ? 1u : ((args->layer == REDDO2D_NONE) ? shown : 0u)) * GAME_LAYER_ROWS_EACH;
    for (unsigned int at = 0u; at < s_layer_rows.count; at += GAME_LAYER_ROWS_EACH)
    {
        const unsigned int layer = (s_layer_rows.first + at) / GAME_LAYER_ROWS_EACH;
        const char *const name = map->layers[layer].name;
        // the name of a layer is far inside an unsigned int
        const unsigned int bytes =
            (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = sizeof(map->layers[layer].name));
        EMBED_CALL(r2d_game_sections.added, R2dGameSectionsCfg, .kind = R2D_GAME_SECTION_LAYER + layer,
                   .row = args->first + at, .text = name, .length = bytes);
    }
    g_platform_guard->buf_release(text, g_game_editor_owner);
}

static void game_layer_rows_cleared(const GameLayerRowsCfg *args)
{
    (void)args;
    s_layer_rows.count = 0u;
}

static unsigned int game_layer_rows_count(const GameLayerRowsCfg *args)
{
    (void)args;
    return s_layer_rows.count;
}

static int game_layer_rows_row(const GameLayerRowsCfg *args)
{
    if (args->index >= s_layer_rows.count)
    {
        return 0;
    }
    *args->row_out = s_layer_rows.rows[s_layer_rows.first + args->index];
    return 1;
}

// The span of the write and the text that goes there, in bytes of the text of the map. A value that the file gives
// takes the field, and an empty field takes out the key. A value that the file does not give goes in as an attribute
// of TMX or a member of TMJ. A color of TMJ goes in between the quotes of a string
static void layers_span(GameLayerRowsEntry *entry, unsigned int *from, unsigned int *to)
{
    const Reddo2dMapKey *const key = entry->key;
    const int empty = entry->field_length == 0u;
    VerbaLinea put = mmgr_line_over(entry->put, sizeof(entry->put));
    *from = (key->given && !empty) ? key->at : key->from;
    *to = key->given ? (empty ? key->to : (key->at + key->length)) : key->from;
    if (!key->given)
    {
        mmgr_line_put(&put, key->json ? "\"" : " ");
        mmgr_line_put(&put, key->key);
        mmgr_line_put(&put, key->json ? "\":" : "=\"");
    }
    if (!empty)
    {
        mmgr_line_put(&put, key->quoted ? "\"" : "");
        mmgr_line_put(&put, entry->field);
        mmgr_line_put(&put, key->quoted ? "\"" : "");
    }
    if (!key->given)
    {
        mmgr_line_put(&put, key->json ? "," : "\"");
    }
    entry->length = mmgr_line_finish(&put);
}

// The write of a key laid against the text of the view of the map. The text must still hold the value of the row at
// its place, else no write follows
static void layers_entry_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the row
    GameLayerRowsEntry *const entry = (GameLayerRowsEntry *)args->context;
    const Reddo2dMapKey *const key = entry->key;
    const unsigned int end = key->given ? key->to : key->from;
    if ((end > args->length) || (key->given && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->text + key->at,
                                                           .other = entry->shown->value, .bytes = key->length) != 0)))
    {
        return;
    }
    unsigned int from = 0u;
    unsigned int to = 0u;
    layers_span(entry, &from, &to);
    entry->from = layers_place(args->text, from);
    entry->to = layers_place(args->text, to);
    entry->ready = 1;
}

// whether the bytes from `from` to the byte before `to` of the `length` bytes at `text` hold the text of a layer
static int layers_held(const char *text, unsigned long long length, unsigned int from, unsigned int to)
{
    // Explicit cast reads the first byte of the layer as the unsigned byte that chr seeks
    return (to <= length) && (from < to) &&
           (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = s_layer_heads, .cap = sizeof(s_layer_heads) - 1u,
                       .byte = (uint8_t)text[from]) != NULL);
}

// The bytes from `from` to the byte before `to` of `text` put at `at` of the cell `put`. The answer is the place after
static unsigned int layers_copied(char *put, unsigned int at, const char *text, unsigned int from, unsigned int to)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = put + at, .src = text + from, .bytes = to - from);
    return at + (to - from);
}

// The move of a layer laid against the text of the view of the map. A move to a later place puts the run of siblings
// after the layer first, then the text between, then the layer. A move to an earlier place puts the layer first, then
// the text between, then the run of siblings before it. The span keeps its bytes
static void layers_move_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the move of the layer
    GameLayerRowsMove *const move = (GameLayerRowsMove *)args->context;
    const Reddo2dMapLayerPlace *const moved = move->moved;
    const Reddo2dMapLayerPlace *const beside = move->beside;
    const Reddo2dMapLayerPlace *const target = move->target;
    const unsigned int from = move->later ? moved->from : target->from;
    const unsigned int to = move->later ? target->to : moved->to;
    if (!layers_held(args->text, args->length, moved->from, moved->to) ||
        !layers_held(args->text, args->length, target->from, target->to))
    {
        return;
    }
    move->put = g_platform_guard->temporary_buf_alloc(to - from, g_game_editor_owner);
    if (move->put == NULL)
    {
        return;
    }
    unsigned int at = 0u;
    if (move->later)
    {
        at = layers_copied(move->put, at, args->text, beside->from, target->to);
        at = layers_copied(move->put, at, args->text, moved->to, beside->from);
        at = layers_copied(move->put, at, args->text, moved->from, moved->to);
    }
    else
    {
        at = layers_copied(move->put, at, args->text, moved->from, moved->to);
        at = layers_copied(move->put, at, args->text, beside->to, moved->from);
        at = layers_copied(move->put, at, args->text, target->from, beside->to);
    }
    move->length = at;
    move->from = layers_place(args->text, from);
    move->to = layers_place(args->text, to);
}

// The `field_length` bytes at `field` read as an order into `order`. 1, or 0 for an empty field, a byte that is no
// digit, or more digits than an order has
static int layers_order_of(const char *field, unsigned int field_length, unsigned int *order)
{
    const size_t digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = field, .cap = field_length, .other = s_digits,
                                     .other_cap = sizeof(s_digits) - 1u);
    if ((field_length == 0u) || (field_length > GAME_LAYER_ROWS_ORDER_DIGITS) || (digits != field_length))
    {
        return 0;
    }
    *order = 0u;
    for (unsigned int at = 0u; at < field_length; at += 1u)
    {
        // a digit of the field, which the span holds to 0 to 9
        *order = (*order * 10u) + (unsigned int)(field[at] - '0');
    }
    return 1;
}

// The replace of the view `key` with the `length` bytes at `text` from `from` to `to`. 1 where the view takes it
static int layers_replaced(const char *key, const char *text, unsigned long long length, Position from, Position to)
{
    const ViewInput replaced = {
        .type = VIEW_REPLACE, .text = text, .length = length, .from = from, .to = to, .drag = VIEW_DRAG_NONE};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &replaced, .err_msg = &err_msg) != 0;
}

// The layer `layer` moved to the place that the field gives among its siblings, in the view `key`. A place past the
// last sibling, or the place where the layer is, writes nothing
static int layers_moved(const char *key, unsigned int layer, const char *field, unsigned int field_length)
{
    unsigned int order = 0u;
    const unsigned int place = s_layer_rows.places[layer].place;
    if (!layers_order_of(field, field_length, &order) || (order == place))
    {
        return 0;
    }
    const int later = order > place;
    const unsigned int steps = later ? (order - place) : (place - order);
    unsigned int target = layer;
    for (unsigned int step = 0u; (step < steps) && (target != REDDO2D_NONE); step += 1u)
    {
        target = later ? s_layer_rows.after[target] : s_layer_rows.places[target].before;
    }
    if (target == REDDO2D_NONE)
    {
        return 0;
    }
    const unsigned int beside = later ? s_layer_rows.after[layer] : s_layer_rows.places[layer].before;
    GameLayerRowsMove move = {.moved = &s_layer_rows.places[layer],
                              .beside = &s_layer_rows.places[beside],
                              .target = &s_layer_rows.places[target],
                              .later = later};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = layers_move_read, .context = &move);
    if (move.put == NULL)
    {
        return 0;
    }
    const int written = layers_replaced(key, move.put, move.length, move.from, move.to);
    g_platform_guard->buf_release(move.put, g_game_editor_owner);
    return written;
}

static int game_layer_rows_entered(const GameLayerRowsCfg *args)
{
    if (args->index >= s_layer_rows.count)
    {
        return 0;
    }
    const unsigned int row = s_layer_rows.first + args->index;
    const unsigned int layer = row / GAME_LAYER_ROWS_EACH;
    const unsigned int slot = row % GAME_LAYER_ROWS_EACH;
    const Reddo2dMapKey *const found =
        (slot == 0u) ? NULL : &s_layer_rows.keys[(layer * REDDO2D_MAP_KEYS) + (slot - 1u)];
    if ((found != NULL) && (found->given == 0u) && (args->field_length == 0u))
    {
        return 0;
    }
    char key[GAME_TEXTS_KEY_BYTES];
    if (!game_texts_opened(&(GameTextsCfg){.path = s_layer_rows.path, .key_out = key}))
    {
        return 0;
    }
    if (found == NULL)
    {
        return layers_moved(key, layer, args->field, args->field_length);
    }
    GameLayerRowsEntry entry = {
        .key = found, .shown = &s_layer_rows.rows[row], .field = args->field, .field_length = args->field_length};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = layers_entry_read, .context = &entry);
    return entry.ready ? layers_replaced(key, entry.put, entry.length, entry.from, entry.to) : 0;
}

// The instances of a game that plays (game_editor.h). The world moves its rows as an instance leaves it. A
// table gives the row of each placement, and one pass over the world fills it at the first use after a step. The table
// is static at the bound of the instances, as the table of the bodies is (game_editor.c)

// The runner of the editor, NULL for none, and whether the table has its rows. Then the share of the way from the last
// step to the next that the frame shows, and the row of each placement
typedef struct
{
    Reddo2dRunner *runner;
    unsigned int read;
    embed_i32 share;
    unsigned int row[REDDO2D_INSTANCES];
} GameLive;

static GameLive s_live;

static void game_live_begun(const GameLiveCfg *args)
{
    s_live.runner = args->runner;
    s_live.read = 0u;
}

static void game_live_owed(const GameLiveCfg *args)
{
    (void)args;
    s_live.read = 0u;
}

static int game_live_plays(const GameLiveCfg *args)
{
    (void)args;
    return (s_live.runner != NULL) && EMBED_CALL(r2d_game_play.playing, R2dGameEditorCfg, .key = NULL);
}

// the row of each placement of the world, and the share of the frame
static void live_read(void)
{
    const Reddo2dWorld *const world = &s_live.runner->world;
    // each byte of REDDO2D_NONE is 0xff
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_live.row, .val = 0xff, .bytes = sizeof(s_live.row));
    for (unsigned int row = 0u; row < world->count; row += 1u)
    {
        const unsigned int placement = world->placement[row];
        if ((placement != REDDO2D_NONE) && ((world->flags[row] & REDDO2D_ALIVE) != 0u))
        {
            s_live.row[placement] = row;
        }
    }
    s_live.share = EMBED_CALL(reddo2d_runner.share, Reddo2dRunnerCfg, .runner_read = s_live.runner);
    s_live.read = 1u;
}

static unsigned int game_live_row(const GameLiveCfg *args)
{
    if ((s_live.runner == NULL) || (args->index >= s_live.runner->play.game.count.placements))
    {
        return REDDO2D_NONE;
    }
    if (s_live.read == 0u)
    {
        live_read();
    }
    return s_live.row[args->index];
}

// the place of the frame between the place `before` a step and the place `after` it
static embed_i32 live_between(embed_i32 before, embed_i32 after)
{
    // the share is below 65536, and thus the place lies between two numbers of 32 bits
    return before + (embed_i32)((((embed_i64)after - before) * s_live.share) / REDDO2D_FIXED(1));
}

static void game_live_lens(const GameLiveCfg *args)
{
    if (s_live.runner == NULL)
    {
        *args->lens_out = (GameLens){.scale = 1u, .shrink = 1u};
        return;
    }
    if (s_live.read == 0u)
    {
        live_read();
    }
    const Reddo2dWorld *const world = &s_live.runner->world;
    const Reddo2dGame *const game = &s_live.runner->play.game;
    GameLens lens = {.x = live_between(world->view_xprevious, world->view_x),
                     .y = live_between(world->view_yprevious, world->view_y),
                     .scale = s_live.runner->scale,
                     .shrink = 1u};
    if (game->view_sized != 0u)
    {
        lens.view[0] = game->view_width;
        lens.view[1] = game->view_height;
        lens.size[0] = live_between(world->view_wprevious, world->view_width);
        lens.size[1] = live_between(world->view_hprevious, world->view_height);
    }
    *args->lens_out = lens;
}

// the value of the variable `variable` of the row `row` of the world
static embed_i32 live_value(unsigned int row, unsigned int variable)
{
    return EMBED_CALL(reddo2d_world.value, Reddo2dWorldCfg, .world_read = &s_live.runner->world, .row = row,
                      .variable = variable);
}

static int game_live_frame(const GameLiveCfg *args)
{
    const unsigned int row = game_live_row(args);
    if (row == REDDO2D_NONE)
    {
        return 0;
    }
    const Reddo2dWorld *const world = &s_live.runner->world;
    *args->frame_out = (Reddo2dTransform){
        .x = live_between(world->xprevious[row], world->x[row]),
        .y = live_between(world->yprevious[row], world->y[row]),
        .xscale = world->image_xscale[row],
        .yscale = world->image_yscale[row],
        .angle = world->image_angle[row],
        .shear = world->image_shear[row],
        .turn = {world->turn_cosine[row], world->turn_sine[row], world->rise_cosine[row], world->rise_sine[row]}};
    return 1;
}

static int game_live_active(const GameLiveCfg *args)
{
    const unsigned int row = game_live_row(args);
    return (row != REDDO2D_NONE) && REDDO2D_ACTIVE(s_live.runner->world.flags[row]);
}

static int game_live_placement(const GameLiveCfg *args)
{
    if ((s_live.runner == NULL) || (args->index >= s_live.runner->play.game.count.placements))
    {
        return 0;
    }
    Reddo2dPlacement *const placement = args->placement_out;
    *placement = s_live.runner->play.game.placements[args->index];
    if (!game_live_plays(args))
    {
        return 1;
    }
    const unsigned int row = game_live_row(args);
    if (row == REDDO2D_NONE)
    {
        return 0;
    }
    const Reddo2dWorld *const world = &s_live.runner->world;
    placement->x = live_value(row, REDDO2D_VARIABLE_LOCAL_X);
    placement->y = live_value(row, REDDO2D_VARIABLE_LOCAL_Y);
    embed_i32 *const value = placement->value;
    value[REDDO2D_PLACEMENT_DEPTH] = world->depth[row];
    value[REDDO2D_PLACEMENT_VISIBLE] = ((world->flags[row] & REDDO2D_VISIBLE) != 0u) ? REDDO2D_FIXED(1) : 0;
    value[REDDO2D_PLACEMENT_IMAGE_SPEED] = world->image_speed[row];
    value[REDDO2D_PLACEMENT_IMAGE_XSCALE] = live_value(row, REDDO2D_VARIABLE_LOCAL_XSCALE);
    value[REDDO2D_PLACEMENT_IMAGE_YSCALE] = live_value(row, REDDO2D_VARIABLE_LOCAL_YSCALE);
    value[REDDO2D_PLACEMENT_IMAGE_ANGLE] = live_value(row, REDDO2D_VARIABLE_LOCAL_ANGLE);
    value[REDDO2D_PLACEMENT_IMAGE_ALPHA] = world->image_alpha[row];
    value[REDDO2D_PLACEMENT_ACTIVE] = ((world->flags[row] & REDDO2D_INACTIVE_SELF) == 0u) ? REDDO2D_FIXED(1) : 0;
    return 1;
}

int game_live_written(const GameLiveCfg *args)
{
    embed_i32 fixed = 0;
    const unsigned int row = game_live_plays(args) ? game_live_row(args) : REDDO2D_NONE;
    if ((row == REDDO2D_NONE) || (statement_fixed(args->value, &fixed) != REDDO2D_READ))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_world.put, Reddo2dWorldCfg, .world = &s_live.runner->world, .row = row,
               .variable = args->variable, .value = fixed);
    return 1;
}

// The rows of an instance in the Inspector while the game plays (game_editor.h). The rows come in
// the order of the words of the `instance` line (game_keys.c): the object, the place, then each key. A table gives the
// variable of each row, and the words of a value go through the grammar of the statements of a game

// the rows before the keys: the object, x and y
#define LIVE_PLACES 3u
#define LIVE_ROWS (LIVE_PLACES + REDDO2D_PLACEMENT_VALUES)

// The variable of each row past that of the object. A place, a scale and a turn are those inside the parent, as on the
// line. An instance with no parent has its values of the room in them
static const unsigned int s_row_variables[LIVE_ROWS] = {
    [1] = REDDO2D_VARIABLE_LOCAL_X,
    [2] = REDDO2D_VARIABLE_LOCAL_Y,
    [LIVE_PLACES + REDDO2D_PLACEMENT_DEPTH] = REDDO2D_VARIABLE_DEPTH,
    [LIVE_PLACES + REDDO2D_PLACEMENT_VISIBLE] = REDDO2D_VARIABLE_VISIBLE,
    [LIVE_PLACES + REDDO2D_PLACEMENT_IMAGE_SPEED] = REDDO2D_VARIABLE_IMAGE_SPEED,
    [LIVE_PLACES + REDDO2D_PLACEMENT_IMAGE_XSCALE] = REDDO2D_VARIABLE_LOCAL_XSCALE,
    [LIVE_PLACES + REDDO2D_PLACEMENT_IMAGE_YSCALE] = REDDO2D_VARIABLE_LOCAL_YSCALE,
    [LIVE_PLACES + REDDO2D_PLACEMENT_IMAGE_ANGLE] = REDDO2D_VARIABLE_LOCAL_ANGLE,
    [LIVE_PLACES + REDDO2D_PLACEMENT_IMAGE_ALPHA] = REDDO2D_VARIABLE_IMAGE_ALPHA,
    [LIVE_PLACES + REDDO2D_PLACEMENT_ACTIVE] = REDDO2D_VARIABLE_ACTIVE};

// whether the row `row` takes a truth
static int live_truth(unsigned int row)
{
    return (row == (LIVE_PLACES + REDDO2D_PLACEMENT_VISIBLE)) || (row == (LIVE_PLACES + REDDO2D_PLACEMENT_ACTIVE));
}

static int game_live_rows_lives(const GameLiveRowsCfg *args)
{
    return (args->index != REDDO2D_NONE) && (args->row != 0u) && (args->row < LIVE_ROWS) &&
           game_live_plays(&(GameLiveCfg){.index = args->index});
}

static void game_live_rows_shown(const GameLiveRowsCfg *args)
{
    Reddo2dPlacement live;
    R2dGameEditorRow *const row = args->row_out;
    if (!game_live_placement(&(GameLiveCfg){.index = args->index, .placement_out = &live}))
    {
        row->value[0] = '\0';
        row->length = 0u;
        row->given = 0u;
        row->refused = 1u;
        return;
    }
    VerbaLinea put = mmgr_line_over(row->value, sizeof(row->value));
    if (live_truth(args->row))
    {
        mmgr_line_put(&put, (live.value[args->row - LIVE_PLACES] != 0) ? "true" : "false");
    }
    else
    {
        const embed_i32 fixed =
            (args->row >= LIVE_PLACES) ? live.value[args->row - LIVE_PLACES] : ((args->row == 1u) ? live.x : live.y);
        statement_value_put(&put, (double)fixed / 65536.0);
    }
    // a number and a truth are far below the bound of a value
    row->length = (unsigned int)mmgr_line_finish(&put);
    row->given = 1u;
    row->refused = 0u;
}

static unsigned int game_live_rows_entered(const GameLiveRowsCfg *args)
{
    if (args->field_length == 0u)
    {
        return REDDO2D_WORD_COUNT;
    }
    const StatementWord word = {.text = args->field, .length = args->field_length};
    double value = 0.0;
    const unsigned int answer = live_truth(args->row) ? statement_truth(word, &value) : statement_number(word, &value);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    const int written =
        game_live_written(&(GameLiveCfg){.index = args->index, .variable = s_row_variables[args->row], .value = value});
    return written ? REDDO2D_READ : REDDO2D_RANGE;
}

// The parent of an instance by hand (game_editor.h). The lines of each top and of the instances below it go
// to their new place, as game_editor.c gives it. The span from the first to the last line that changes goes to the
// view as one replace. The points of a shape go in the same way (game_editor.c).
//
// One temporary cell takes the text of the span at its size. The first read of the text gives that size, and the
// second read fills the cell

// the commands, in the order of the menu
#define GAME_NEST_CLEAR 0u
#define GAME_NEST_FIRST 1u
#define GAME_NEST_LAST 2u
// the commands of the default parent, which write no text
#define GAME_NEST_ADOPTS 3u
#define GAME_NEST_ADOPTS_NONE 4u
// the active instance made the parent of each other selected one
#define GAME_NEST_HEADS 5u
#define GAME_NEST_COMMANDS 6u

static const char *const s_nest_commands[GAME_NEST_COMMANDS] = {"clear-parent",         "set-as-first-sibling",
                                                                "set-as-last-sibling",  "set-as-default-parent",
                                                                "clear-default-parent", "make-parent"};

// The write of a place, with its order. `name` is the name of the new parent, and `named` is 1 where its line gets that
// name. Then come the span of the text, and its cell with the bytes of it
typedef struct
{
    const GameNestCfg *args;
    const GameNestOrder *order;
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int named;
    unsigned int from;
    unsigned int to;
    char *put;
    size_t room;
    GameReplace replace;
} GameNestEntry;

// the order of the write `args`, or NULL where the write has no use
static const GameNestOrder *nest_order(const GameNestCfg *args)
{
    const int has = (args->game != NULL) && (args->index < args->game->count.placements);
    return (has && (game_nest_marked(args) != 0u)) ? game_nest_ordered(args) : NULL;
}

static int game_nest_placeable(const GameNestCfg *args)
{
    return nest_order(args) != NULL;
}

// The changes of the line of the instance `at` into `edit`. A top with a new parent takes the name of that parent. It
// also takes the values that keep the instance where it is in the room. A value goes in only where it changes
static void nest_edited(const GameNestEntry *entry, unsigned int at, GameNestEdit *edit)
{
    const GameNestCfg *const args = entry->args;
    const Reddo2dPlacement *const placement = &args->game->placements[at];
    const int stays = (args->own != GAME_NEST_OWN_NONE) || (placement->parent == args->parent);
    if ((entry->order->top[at] == 0u) || stays)
    {
        return;
    }
    edit->parented = 1u;
    edit->parent = (args->parent != REDDO2D_NONE) ? entry->name : NULL;
    Reddo2dTransform frame = {0};
    Reddo2dTransform inside = {0};
    if (!game_nested_frame(&(GameNestedCfg){.index = at, .frame_out = &frame}) ||
        !game_nested_inside(&(GameNestedCfg){.index = args->parent, .frame = &frame, .local_out = &inside}))
    {
        return;
    }
    const Reddo2dTransform before = {.x = placement->x,
                                     .y = placement->y,
                                     .xscale = placement->value[REDDO2D_PLACEMENT_IMAGE_XSCALE],
                                     .yscale = placement->value[REDDO2D_PLACEMENT_IMAGE_YSCALE],
                                     .angle = placement->value[REDDO2D_PLACEMENT_IMAGE_ANGLE]};
    EMBED_CALL(game_nest_line_moved, GameNestLineCfg, .now = &inside, .before = &before, .edit_out = edit);
}

// The span of the text at `text` that changes, and the room of the text that goes in for it. Inside the call that reads
// the text
static void nest_measured(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the place
    GameNestEntry *const entry = (GameNestEntry *)args->context;
    const Reddo2dGame *const game = entry->args->game;
    const GameNestOrder *const order = entry->order;
    const Reddo2dPlacement *const last = &game->placements[game->count.placements - 1u];
    // two more for the first line end and the end of the text
    size_t added = GAME_NEST_LINE_ADDED + 2u;
    if ((args->length > REDDO2D_FILE_BYTES) || (last->at >= args->length))
    {
        return;
    }
    entry->from = REDDO2D_NONE;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        const int target = (order->before[at] != REDDO2D_NONE) || (order->after[at] != REDDO2D_NONE);
        const int named = (entry->named != 0u) && (at == entry->args->parent);
        added += (order->top[at] != 0u) ? (size_t)GAME_NEST_LINE_ADDED : 0u;
        if ((order->moves[at] != 0u) || target || named)
        {
            const unsigned int begin = game->placements[at].at;
            // the length is REDDO2D_FILE_BYTES at most, as tested
            const unsigned int end = EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text,
                                                .length = (unsigned int)args->length, .at = begin);
            entry->from = (entry->from == REDDO2D_NONE) ? begin : entry->from;
            entry->to = end;
        }
    }
    // a block of the last line starts at the line end before it
    entry->from -= 1u;
    // the lines keep their bytes, and those of the tops and of the new parent get more
    entry->room = (size_t)(entry->to - entry->from) + added;
}

// The lines of the list `first` onto `out`, each after a line end where `led` is 1, and else before one. Each top has
// its changes. 1, or 0 where the text has another line at the place of one
static int nest_block_put(const GameNestEntry *entry, const EachTextLengthCfg *args, unsigned int first, int led,
                          VerbaLinea *out)
{
    int reads = 1;
    for (unsigned int at = first; reads && (at != REDDO2D_NONE); at = entry->order->next[at])
    {
        GameNestEdit edit = {0};
        nest_edited(entry, at, &edit);
        mmgr_line_put(out, led ? "\n" : "");
        reads = EMBED_CALL(game_nest_line_put, GameNestLineCfg, .game = entry->args->game, .text = args->text,
                           // the length is REDDO2D_FILE_BYTES at most, as nest_measured tested
                           .length = (unsigned int)args->length, .index = at, .edit = &edit, .out = out);
        mmgr_line_put(out, led ? "" : "\n");
    }
    return reads;
}

// the place `at` of the text as a line and a column of the view, from the line of the instance `near`
static Position nest_position(const Reddo2dGame *game, const char *text, unsigned int near, unsigned int at)
{
    const Reddo2dPlacement *const placement = &game->placements[near];
    return (Position){(unsigned long long)placement->line - 1ULL,
                      game_inspector_units(text + placement->at, at - placement->at)};
}

// The text of the span built into the cell of the write, inside the call that reads the text
static void nest_built(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the place
    GameNestEntry *const entry = (GameNestEntry *)args->context;
    const Reddo2dGame *const game = entry->args->game;
    const GameNestOrder *const order = entry->order;
    // the length is REDDO2D_FILE_BYTES at most, as nest_measured tested
    const unsigned int length = (unsigned int)args->length;
    VerbaLinea out = mmgr_line_over(entry->put, entry->room);
    unsigned int at = entry->from;
    int reads = 1;
    unsigned int first = REDDO2D_NONE;
    unsigned int last = 0u;
    for (unsigned int place = 0u; reads && (place < game->count.placements); place += 1u)
    {
        const unsigned int begin = game->placements[place].at;
        if ((begin < entry->from) || (begin > entry->to))
        {
            continue;
        }
        first = (first == REDDO2D_NONE) ? place : first;
        last = place;
        const unsigned int end =
            EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = length, .at = begin);
        if (order->moves[place] != 0u)
        {
            // the line goes out with the line end before it
            mmgr_line_put_n(&out, args->text + at, (begin - 1u) - at);
            at = end;
        }
        if (order->before[place] != REDDO2D_NONE)
        {
            mmgr_line_put_n(&out, args->text + at, begin - at);
            reads = nest_block_put(entry, args, order->before[place], 0, &out);
            at = begin;
        }
        if (reads && (entry->named != 0u) && (place == entry->args->parent))
        {
            mmgr_line_put_n(&out, args->text + at, begin - at);
            const GameNestEdit named = {.name = entry->name};
            reads = EMBED_CALL(game_nest_line_put, GameNestLineCfg, .game = game, .text = args->text, .length = length,
                               .index = place, .edit = &named, .out = &out);
            at = end;
        }
        if (reads && (order->after[place] != REDDO2D_NONE))
        {
            mmgr_line_put_n(&out, args->text + at, end - at);
            reads = nest_block_put(entry, args, order->after[place], 1, &out);
            at = end;
        }
    }
    mmgr_line_put_n(&out, args->text + at, entry->to - at);
    const unsigned long long bytes = mmgr_line_finish(&out);
    if (!reads || (bytes == 0ULL))
    {
        return;
    }
    // the span begins at the line end before its first line, and the text that goes in begins with that line end
    const Position from = nest_position(game, args->text, first, entry->from + 1u);
    const Position to = nest_position(game, args->text, last, entry->to);
    entry->replace = (GameReplace){.put = entry->put + 1,
                                   .length = bytes - 1ULL,
                                   .from_line = from.line,
                                   .from_column = from.col,
                                   .to_line = to.line,
                                   .to_column = to.col,
                                   .ready = 1};
}

static int game_nest_written(const GameNestCfg *args)
{
    GameNestEntry entry = {.args = args, .order = nest_order(args)};
    if (entry.order == NULL)
    {
        return 0;
    }
    const Reddo2dGame *const game = args->game;
    if ((args->own == GAME_NEST_OWN_NONE) && (args->parent != REDDO2D_NONE))
    {
        const Reddo2dPlacement *const parent = &game->placements[args->parent];
        entry.named = (parent->name[0] == '\0') ? 1u : 0u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry.name, .src = parent->name, .bytes = sizeof(entry.name));
        if ((entry.named != 0u) && !EMBED_CALL(game_nest_line_named, GameNestLineCfg, .game = game,
                                               .base = game->objects[parent->object].name, .name_out = entry.name))
        {
            return 0;
        }
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = nest_measured,
                     .context = &entry);
    entry.put = (entry.room != 0u) ? g_platform_guard->temporary_buf_alloc(entry.room, g_game_editor_owner) : NULL;
    if (entry.put == NULL)
    {
        return 0;
    }
    const int taken = game_replace_sent(&(GameReplaceCfg){
        .key = args->key, .each = nest_built, .context = &entry, .replace = &entry.replace, .drag = VIEW_DRAG_BEGUN});
    g_platform_guard->buf_release(entry.put, g_game_editor_owner);
    if (taken)
    {
        EMBED_CALL(r2d_game_tree.moved, R2dGameTreeCfg, .places = entry.order->places, .count = game->count.placements);
        *args->index_out = entry.order->places[args->index];
    }
    return taken;
}

// the place of the command `name` among the commands, GAME_NEST_COMMANDS where it is none of them
static unsigned int nest_command(const char *name)
{
    unsigned int at = 0u;
    while ((at < GAME_NEST_COMMANDS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_nest_commands[at],
                                                    .other = name, .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    return at;
}

// The places that the command of `args` gives. Make Parent takes each other selected instance, and each other command
// takes the tops with a parent
static GameNestCfg nest_commanded(const GameNestCfg *args)
{
    GameNestCfg place = *args;
    const unsigned int command = nest_command(args->name);
    place.heads = (command == GAME_NEST_HEADS) ? 1u : 0u;
    place.nested = 1u - place.heads;
    place.parent = (place.heads != 0u) ? args->index : REDDO2D_NONE;
    place.before = REDDO2D_NONE;
    place.own = (command == GAME_NEST_FIRST) ? GAME_NEST_OWN_FIRST
                                             : ((command == GAME_NEST_LAST) ? GAME_NEST_OWN_LAST : GAME_NEST_OWN_NONE);
    return place;
}

static int game_nest_named(const GameNestCfg *args)
{
    return nest_command(args->name) < GAME_NEST_COMMANDS;
}

static int game_nest_offered(const GameNestCfg *args)
{
    if ((args->game == NULL) || (args->index >= args->game->count.placements))
    {
        return 0;
    }
    const unsigned int command = nest_command(args->name);
    if ((command == GAME_NEST_ADOPTS) || (command == GAME_NEST_ADOPTS_NONE))
    {
        const int adopts = EMBED_CALL(r2d_game_tree.adopter, R2dGameTreeCfg, .index = args->index) == args->index;
        return adopts == (command == GAME_NEST_ADOPTS_NONE);
    }
    const GameNestCfg place = nest_commanded(args);
    return (place.heads != 0u) ? game_nest_placeable(&place) : (game_nest_marked(&place) != 0u);
}

static int game_nest_adopted(const GameNestCfg *args)
{
    const unsigned int command = nest_command(args->name);
    const int adopts = (command == GAME_NEST_ADOPTS) || (command == GAME_NEST_ADOPTS_NONE);
    if (!adopts || !game_nest_offered(args))
    {
        return 0;
    }
    EMBED_CALL(r2d_game_tree.adopted, R2dGameTreeCfg,
               .index = (command == GAME_NEST_ADOPTS) ? args->index : REDDO2D_NONE);
    return 1;
}

static int game_nest_commanded(const GameNestCfg *args)
{
    if (!game_nest_offered(args))
    {
        return 0;
    }
    const GameNestCfg place = nest_commanded(args);
    return game_nest_written(&place);
}

// the first child of `parent` from the place `at` on that stays, REDDO2D_NONE for none
static unsigned int nest_child(const GameNestCfg *nest, unsigned int parent, unsigned int at)
{
    GameNestCfg below = *nest;
    below.parent = parent;
    return game_nest_child(&below, at);
}

// The place of a drag that ends on the row `row` of an instance, on its side `side`. The foot of a row whose children
// show is the place before its first child
static void nest_row_placed(GameNestCfg *nest, const R2dGameTreeRow *row, unsigned int side)
{
    const unsigned int first = nest_child(nest, row->index, 0u);
    const int opens = (first != REDDO2D_NONE) && (row->closed == 0u) && (side == R2D_GAME_NEST_PAST);
    const unsigned int up = nest->game->placements[row->index].parent;
    const int inside = opens || (side == R2D_GAME_NEST_ONTO);
    const unsigned int beside = nest_child(nest, up, row->index + ((side == R2D_GAME_NEST_PAST) ? 1u : 0u));
    nest->parent = inside ? row->index : up;
    nest->before = opens ? first : (inside ? REDDO2D_NONE : beside);
}

static int game_nest_rowed(GameNestCfg *nest, const R2dGameNestCfg *drag)
{
    R2dGameTreeRow row = {.kind = R2D_GAME_TREE_ROOM};
    if ((nest->game == NULL) || !EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = drag->from, .row_out = &row) ||
        (row.kind != R2D_GAME_TREE_INSTANCE))
    {
        return 0;
    }
    nest->index = r2d_game_picks.has(&(R2dGamePicksCfg){.index = row.index}) ? nest->index : row.index;
    nest->parent = REDDO2D_NONE;
    nest->before = REDDO2D_NONE;
    (void)game_nest_marked(nest);
    if (!EMBED_CALL(r2d_game_tree.row, R2dGameTreeCfg, .at = drag->to, .row_out = &row))
    {
        return 1;
    }
    switch (row.kind)
    {
    case R2D_GAME_TREE_INSTANCE:
        nest_row_placed(nest, &row, drag->side);
        break;
    case R2D_GAME_TREE_CARRIED:
        // the light of an instance stands before its children
        nest->parent = row.index;
        nest->before = (drag->side == R2D_GAME_NEST_ONTO) ? REDDO2D_NONE : nest_child(nest, row.index, 0u);
        break;
    case R2D_GAME_TREE_ROOM:
        break;
    default:
        // a layer or a light with no object stands before the instances
        nest->before = nest_child(nest, REDDO2D_NONE, 0u);
        break;
    }
    return 1;
}

// The line of an instance with its changes (game_editor.h). The grammar of the game gives the
// place of each word of the line. The put copies the line up to each word that changes, as a drag of a tool does
// (game_editor.c). The keys that the line does not have go after its last word

// the rows of the words by their place: the object, x and y. The keys come after them
#define NEST_PLACES 3u
#define NEST_PARENT (NEST_PLACES + REDDO2D_PLACEMENT_PARENT)
#define NEST_NAME (NEST_PLACES + REDDO2D_PLACEMENT_NAME)

// the changes of a line: its values, then its parent and its name
#define NEST_CHANGE_PARENT GAME_TOOL_VALUES
#define NEST_CHANGE_NAME (GAME_TOOL_VALUES + 1u)
#define NEST_CHANGES (GAME_TOOL_VALUES + 2u)

// the least change of a value that the write of a number shows
#define NEST_LEAST 0.0005

// the row of each value of GAME_TOOL_* among the words of the line, then those of the parent and the name
static const unsigned int s_rows[NEST_CHANGES] = {1u,
                                                  2u,
                                                  NEST_PLACES + REDDO2D_PLACEMENT_IMAGE_XSCALE,
                                                  NEST_PLACES + REDDO2D_PLACEMENT_IMAGE_YSCALE,
                                                  NEST_PLACES + REDDO2D_PLACEMENT_IMAGE_ANGLE,
                                                  NEST_PARENT,
                                                  NEST_NAME};

// a change of a word that the line has: its place among the changes, and the span of the text that it replaces
typedef struct
{
    unsigned int change;
    unsigned int from;
    unsigned int to;
} NestSpan;

// 1 where `edit` has the change `change`
static int nest_changes(const GameNestEdit *edit, unsigned int change)
{
    const int named = (change == NEST_CHANGE_NAME) ? (edit->name != NULL) : (edit->parented != 0u);
    return (change < GAME_TOOL_VALUES) ? (int)((edit->written >> change) & 1u) : named;
}

// The span of the word of the key `key` for the change `change`. A parent that goes out of the line takes its key with
// it, from the blank before the key
static NestSpan nest_span(const GameNestLineCfg *args, const Reddo2dGameKey *key, unsigned int change)
{
    const StatementWord word = {args->text + key->at, key->length};
    // each place is inside the text, whose length is an unsigned int
    NestSpan span = {.change = change,
                     .from = (unsigned int)(statement_word_from(args->text, word) - args->text),
                     .to = (unsigned int)(statement_word_end(args->text + args->length, word) - args->text)};
    // the key stands after other words of the line, and a blank is before it
    const int out = (change == NEST_CHANGE_PARENT) && (args->edit->parent == NULL);
    span.from = out ? (key->from - 1u) : span.from;
    return span;
}

// the value, the parent or the name of the change `change` onto the line
static void nest_value_put(const GameNestLineCfg *args, unsigned int change)
{
    if (change < GAME_TOOL_VALUES)
    {
        statement_value_put(args->out, args->edit->value[change]);
    }
    else if (change == NEST_CHANGE_NAME)
    {
        statement_name_put(args->out, args->edit->name);
    }
    else if (args->edit->parent != NULL)
    {
        statement_name_put(args->out, args->edit->parent);
    }
}

// The spans of the changes whose words the line has into `spans`, in the order of the text. The answer is their count
static unsigned int nest_spans(const GameNestLineCfg *args, const Reddo2dGameKey *keys, NestSpan *spans)
{
    unsigned int count = 0u;
    unsigned int past = 0u;
    for (unsigned int turn = 0u; turn < NEST_CHANGES; turn += 1u)
    {
        unsigned int next = NEST_CHANGES;
        for (unsigned int change = 0u; change < NEST_CHANGES; change += 1u)
        {
            const Reddo2dGameKey *const key = &keys[s_rows[change]];
            const int goes = nest_changes(args->edit, change) && (key->at != REDDO2D_NONE) && (key->at > past);
            next = (goes && ((next == NEST_CHANGES) || (key->at < keys[s_rows[next]].at))) ? change : next;
        }
        if (next != NEST_CHANGES)
        {
            spans[count] = nest_span(args, &keys[s_rows[next]], next);
            count += 1u;
            past = keys[s_rows[next]].at;
        }
    }
    return count;
}

// the place past the last word of the line whose words are the `count` keys at `keys`
static unsigned int nest_last(const GameNestLineCfg *args, const Reddo2dGameKey *keys, unsigned int count)
{
    unsigned int last = 0u;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        const int given = keys[row].at != REDDO2D_NONE;
        const StatementWord word = {args->text + (given ? keys[row].at : 0u), keys[row].length};
        // the end of a word is inside the text, whose length is an unsigned int
        const unsigned int past =
            given ? (unsigned int)(statement_word_end(args->text + args->length, word) - args->text) : 0u;
        last = (past > last) ? past : last;
    }
    return last;
}

// the key `key` with the blanks round it onto `out`
static void nest_key_put(VerbaLinea *out, const char *key)
{
    mmgr_line_ch(out, ' ');
    mmgr_line_put(out, key);
    mmgr_line_ch(out, ' ');
}

static unsigned int game_nest_line_end(const GameNestLineCfg *args)
{
    const char *const start = args->text + args->at;
    const char *const end =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = start, .cap = args->length - args->at, .byte = '\n');
    // the end is inside the text, whose length is an unsigned int
    return (end != NULL) ? (unsigned int)(end - args->text) : args->length;
}

static int game_nest_line_put(const GameNestLineCfg *args)
{
    const unsigned int begin = (args->game != NULL) ? args->game->placements[args->index].at : args->at;
    Reddo2dGameKey keys[REDDO2D_GAME_KEYS];
    unsigned int count = 0u;
    const int reads = (begin < args->length) &&
                      (EMBED_CALL(reddo2d_game.keys, Reddo2dGameCfg, .text = args->text, .length = args->length,
                                  .at = begin, .keys_out = keys, .keys_count_out = &count) == REDDO2D_READ);
    // a line of another statement stands there after an edit that the editor did not read yet
    if (!reads || (count != (NEST_PLACES + REDDO2D_PLACEMENT_KEYS)) || (keys[s_rows[GAME_TOOL_Y]].at == REDDO2D_NONE))
    {
        return 0;
    }
    NestSpan spans[NEST_CHANGES];
    const unsigned int spans_count = nest_spans(args, keys, spans);
    unsigned int at = begin;
    for (unsigned int span = 0u; span < spans_count; span += 1u)
    {
        mmgr_line_put_n(args->out, args->text + at, spans[span].from - at);
        nest_value_put(args, spans[span].change);
        at = spans[span].to;
    }
    const unsigned int last = nest_last(args, keys, count);
    mmgr_line_put_n(args->out, args->text + at, last - at);
    if ((args->edit->name != NULL) && (keys[NEST_NAME].at == REDDO2D_NONE))
    {
        nest_key_put(args->out, keys[NEST_NAME].key);
        statement_name_put(args->out, args->edit->name);
    }
    if ((args->edit->parented != 0u) && (args->edit->parent != NULL) && (keys[NEST_PARENT].at == REDDO2D_NONE))
    {
        nest_key_put(args->out, keys[NEST_PARENT].key);
        statement_name_put(args->out, args->edit->parent);
    }
    // the place across and the place down are words of each line
    for (unsigned int value = GAME_TOOL_XSCALE; value < GAME_TOOL_VALUES; value += 1u)
    {
        if (nest_changes(args->edit, value) && (keys[s_rows[value]].at == REDDO2D_NONE))
        {
            nest_key_put(args->out, keys[s_rows[value]].key);
            nest_value_put(args, value);
        }
    }
    const unsigned int end =
        EMBED_CALL(game_nest_line_end, GameNestLineCfg, .text = args->text, .length = args->length, .at = begin);
    mmgr_line_put_n(args->out, args->text + last, end - last);
    return 1;
}

static void game_nest_line_moved(const GameNestLineCfg *args)
{
    const Reddo2dTransform *const now = args->now;
    const Reddo2dTransform *const before = args->before;
    const embed_i32 values[GAME_TOOL_VALUES] = {now->x, now->y, now->xscale, now->yscale, now->angle};
    const embed_i32 old[GAME_TOOL_VALUES] = {before->x, before->y, before->xscale, before->yscale, before->angle};
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        args->edit_out->value[value] = (double)values[value] / 65536.0;
        const double change = args->edit_out->value[value] - ((double)old[value] / 65536.0);
        args->edit_out->written |= (arith_abs(change) >= NEST_LEAST) ? (1u << value) : 0u;
    }
}

static int game_nest_line_named(const GameNestLineCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->base, .cap = REDDO2D_CHAIN_BYTES);
    const char *const dot = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = args->base, .cap = length, .byte = '.');
    const char *const link = (dot != NULL) ? (dot + 1) : args->base;
    const size_t letters = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = link, .cap = REDDO2D_CHAIN_BYTES);
    // The greatest number after the link and a `_` among the names of the instances, and whether one has the link
    // alone. A number past the count of the instances cannot be in the way of a number up to that count
    unsigned long long greatest = 0ULL;
    int free = 1;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        const char *const name = game->placements[at].name;
        const int begins =
            EMBED_CALL(memor.cmp, MemoriaCfg, .src = name, .other = link, .bytes = (embed_word)letters) == 0;
        free = free && !(begins && (name[letters] == '\0'));
        if (begins && (name[letters] == '_'))
        {
            unsigned long long end = 0ULL;
            const unsigned long long size =
                EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES);
            const unsigned long long number = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = name,
                                                         .at = letters + 1u, .size = size, .end = &end);
            const int counts = (end == size) && (number <= game->count.placements);
            greatest = (counts && (number > greatest)) ? number : greatest;
        }
    }
    VerbaLinea line = mmgr_line_over(args->name_out, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&line, link);
    if (!free)
    {
        mmgr_line_ch(&line, '_');
        mmgr_line_decimal(&line, greatest + 1ULL, 1u);
    }
    return mmgr_line_finish(&line) != 0u;
}

// The lines that a write of a place moves (game_editor.h). Each top goes to a group, and a group
// is the children of one parent. A drag has one group, and the places among the siblings have one for each parent.
//
// A group whose children keep their order moves no line. A parent stands before its children in the text, and thus each
// walk goes over the instances one time

// The group of the instances with no parent. Each other group has the place of its parent
#define ORDER_ROOM REDDO2D_INSTANCES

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

static GameNestOrder s_order;
static OrderGroup s_groups[REDDO2D_INSTANCES + 1u];

// the group that each line which moves goes to
static unsigned int s_goes[REDDO2D_INSTANCES];

// the group of the parent `parent`
static unsigned int order_group(unsigned int parent)
{
    return (parent != REDDO2D_NONE) ? parent : ORDER_ROOM;
}

static unsigned int game_nest_marked(const GameNestCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const unsigned int count = game->count.placements;
    r2d_game_picks.tops(
        &(R2dGamePicksCfg){.index = args->index, .heads = args->heads != 0u, .count = count, .tops_out = s_order.top});
    unsigned int tops = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int up = game->placements[at].parent;
        const int has = (args->heads != 0u) && (up == args->index);
        const int takes = (s_order.top[at] != 0u) && !has && ((args->nested == 0u) || (up != REDDO2D_NONE));
        s_order.top[at] = takes ? 1u : 0u;
        s_order.below[at] = (takes || ((up != REDDO2D_NONE) && (s_order.below[up] != 0u))) ? 1u : 0u;
        tops += takes ? 1u : 0u;
    }
    return tops;
}

static unsigned int game_nest_child(const GameNestCfg *args, unsigned int at)
{
    const Reddo2dGame *const game = args->game;
    unsigned int child = at;
    while ((child < game->count.placements) &&
           ((game->placements[child].parent != args->parent) || (s_order.below[child] != 0u)))
    {
        child += 1u;
    }
    return (child < game->count.placements) ? child : REDDO2D_NONE;
}

// the place of each group, from the children that no top takes with it
static void order_grouped(const GameNestCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const unsigned int count = game->count.placements;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_groups[at] = (OrderGroup){.before = REDDO2D_NONE, .last = at};
    }
    s_groups[ORDER_ROOM] = (OrderGroup){.before = REDDO2D_NONE, .last = REDDO2D_NONE};
    if (args->own == GAME_NEST_OWN_NONE)
    {
        s_groups[order_group(args->parent)].before = args->before;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (s_order.below[at] != 0u)
        {
            continue;
        }
        OrderGroup *const group = &s_groups[order_group(game->placements[at].parent)];
        const int first = (args->own == GAME_NEST_OWN_FIRST) && (group->before == REDDO2D_NONE);
        group->before = first ? at : group->before;
        group->last = at;
        // the lines of the room end after the last instance, a child or not
        s_groups[ORDER_ROOM].last = at;
    }
}

// Whether a line of each group moves. A top with a new parent changes its group. A top that stands at another side of
// one of its siblings changes it too
static void order_changed(const GameNestCfg *args)
{
    const Reddo2dGame *const game = args->game;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        const unsigned int up = game->placements[at].parent;
        if (s_order.top[at] != 0u)
        {
            const int stays = (args->own != GAME_NEST_OWN_NONE) || (up == args->parent);
            s_goes[at] = order_group(stays ? up : args->parent);
            OrderGroup *const group = &s_groups[s_goes[at]];
            group->changes = (!stays || (group->passed != 0u)) ? 1u : group->changes;
            group->seen = stays ? 1u : group->seen;
        }
        else if (s_order.below[at] == 0u)
        {
            OrderGroup *const group = &s_groups[order_group(up)];
            group->passed = (at == group->before) ? 1u : group->passed;
            group->changes = ((group->passed == 0u) && (group->seen != 0u)) ? 1u : group->changes;
        }
    }
}

// The lines that move, each put into the list of its place. The last line goes first, and thus a list has the order of
// the text. The answer is the count of those lines
static unsigned int order_listed(const Reddo2dGame *game)
{
    const unsigned int count = game->count.placements;
    unsigned int lines = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int up = game->placements[at].parent;
        const int with = (s_order.top[at] == 0u) && (s_order.below[at] != 0u);
        s_goes[at] = with ? s_goes[up] : s_goes[at];
        s_order.moves[at] = ((s_order.below[at] != 0u) && (s_groups[s_goes[at]].changes != 0u)) ? 1u : 0u;
        s_order.before[at] = REDDO2D_NONE;
        s_order.after[at] = REDDO2D_NONE;
        lines += s_order.moves[at];
    }
    for (unsigned int left = count; left > 0u; left -= 1u)
    {
        const unsigned int at = left - 1u;
        if (s_order.moves[at] != 0u)
        {
            const OrderGroup *const group = &s_groups[s_goes[at]];
            unsigned int *const list =
                (group->before != REDDO2D_NONE) ? &s_order.before[group->before] : &s_order.after[group->last];
            s_order.next[at] = *list;
            *list = at;
        }
    }
    return lines;
}

// the lines of the list `first` given their places from `place` on. The answer is the place after them
static unsigned int order_list_placed(unsigned int first, unsigned int place)
{
    unsigned int next = place;
    for (unsigned int at = first; at != REDDO2D_NONE; at = s_order.next[at])
    {
        s_order.places[at] = next;
        next += 1u;
    }
    return next;
}

static const GameNestOrder *game_nest_ordered(const GameNestCfg *args)
{
    const unsigned int count = args->game->count.placements;
    const int placed = args->own == GAME_NEST_OWN_NONE;
    const int inside = placed && (args->parent != REDDO2D_NONE) && (s_order.below[args->parent] != 0u);
    if (inside || (placed && (args->before != REDDO2D_NONE) && (s_order.below[args->before] != 0u)))
    {
        return NULL;
    }
    order_grouped(args);
    order_changed(args);
    if (order_listed(args->game) == 0u)
    {
        return NULL;
    }
    unsigned int place = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        place = order_list_placed(s_order.before[at], place);
        if (s_order.moves[at] == 0u)
        {
            s_order.places[at] = place;
            place += 1u;
        }
        place = order_list_placed(s_order.after[at], place);
    }
    return &s_order;
}

// The instances with a parent in the game editor (game_editor.h). A parent stands before its children in
// the text. Thus one pass over the instances in their order gives the Transform of each of them. The tables are static
// at the bound of the instances, as the table of the rows is (game_editor.c)

// the game of the last read, NULL for none, with the Transform of each instance in the room and 1 for an active one
typedef struct
{
    const Reddo2dGame *game;
    Reddo2dTransform frame[REDDO2D_INSTANCES];
    unsigned char active[REDDO2D_INSTANCES];
} GameNested;

static GameNested s_nested;

static void game_nested_read(const GameNestedCfg *args)
{
    s_nested.game = args->game;
    const unsigned int count = (args->game != NULL) ? args->game->count.placements : 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dPlacement *const placement = &args->game->placements[at];
        const embed_i32 *const value = placement->value;
        Reddo2dTransform local = {.x = placement->x,
                                  .y = placement->y,
                                  .xscale = value[REDDO2D_PLACEMENT_IMAGE_XSCALE],
                                  .yscale = value[REDDO2D_PLACEMENT_IMAGE_YSCALE],
                                  .angle = value[REDDO2D_PLACEMENT_IMAGE_ANGLE]};
        const unsigned int up = placement->parent;
        const int own = value[REDDO2D_PLACEMENT_ACTIVE] != 0;
        if (up == REDDO2D_NONE)
        {
            EMBED_CALL(reddo2d_transform.turned, Reddo2dTransformCfg, .transform = &local);
            s_nested.frame[at] = local;
            s_nested.active[at] = own ? 1u : 0u;
            continue;
        }
        EMBED_CALL(reddo2d_transform.out, Reddo2dTransformCfg, .parent = &s_nested.frame[up], .local = &local,
                   .out = &s_nested.frame[at]);
        s_nested.active[at] = own ? s_nested.active[up] : 0u;
    }
}

// 1 where the game of the last read has the instance `index`
static int nested_found(unsigned int index)
{
    return (s_nested.game != NULL) && (index < s_nested.game->count.placements);
}

int game_nested_frame(const GameNestedCfg *args)
{
    if (!nested_found(args->index))
    {
        return 0;
    }
    const GameLiveCfg live = {.index = args->index, .frame_out = args->frame_out};
    if (game_live_plays(&live))
    {
        return game_live_frame(&live);
    }
    *args->frame_out = s_nested.frame[args->index];
    return 1;
}

static int game_nested_inside(const GameNestedCfg *args)
{
    if (!nested_found(args->index))
    {
        *args->local_out = *args->frame;
        return 1;
    }
    return EMBED_CALL(reddo2d_transform.in, Reddo2dTransformCfg, .parent = &s_nested.frame[args->index],
                      .world = args->frame, .out = args->local_out);
}

static int game_nested_local(const GameNestedCfg *args)
{
    GameNestedCfg up = *args;
    up.index = nested_found(args->index) ? s_nested.game->placements[args->index].parent : REDDO2D_NONE;
    return game_nested_inside(&up);
}

int game_nested_active(const GameNestedCfg *args)
{
    const GameLiveCfg live = {.index = args->index};
    if (game_live_plays(&live))
    {
        return game_live_active(&live);
    }
    return nested_found(args->index) && (s_nested.active[args->index] != 0u);
}

// The View Options of the Scene (game_editor.h). The state is one static record, as that of the grid
// is (game_editor.c)

// the switches. At the start each one is on, but for that of the panel
typedef struct
{
    int on[R2D_OPTIONS];
} GameOptions;

static GameOptions s_options = {.on = {1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1}};

int r2d_scene_options_on(const R2dSceneOptionsCfg *args)
{
    return (args->at < R2D_OPTIONS) && s_options.on[args->at];
}

static void game_options_switched(const R2dSceneOptionsCfg *args)
{
    if (args->at < R2D_OPTIONS)
    {
        s_options.on[args->at] = !s_options.on[args->at];
    }
}

// The selection of more than one instance (game_editor.h). A selected instance has the state `chosen` in
// its row of the tree. A read of the game keeps it as it keeps an eye or a hand (game_editor.c). Thus the module takes
// no memory

// the commands of the selection, in the order of the menu
#define PICKS_ALL 0u
#define PICKS_NONE 1u
#define PICKS_CHILDREN 2u
#define PICKS_INVERTED 3u
#define PICKS_COMMANDS 4u

static const char *const s_picks_commands[PICKS_COMMANDS] = {"select-all", "deselect-all", "select-children",
                                                             "invert-selection"};

// 1 where the row `row` of all rows is an instance
static int picks_instance(unsigned int row)
{
    const R2dGameTreeRow *const read = game_tree_at(row);
    return (read != NULL) && (read->kind == R2D_GAME_TREE_INSTANCE);
}

// the first selected row made the active one, and the room at the top where the selection has none
static void picks_first_activated(void)
{
    unsigned int first = 0u;
    while ((game_tree_at(first) != NULL) && (game_tree_at(first)->chosen == 0u))
    {
        first += 1u;
    }
    game_tree_activated((game_tree_at(first) != NULL) ? first : 0u);
}

// the row `row` of all rows put into the selection, or taken out of it
static void picks_turned(unsigned int row)
{
    R2dGameTreeRow *const turned = game_tree_at(row);
    turned->chosen = (turned->chosen == 0u) ? 1u : 0u;
    if (turned->chosen != 0u)
    {
        game_tree_activated(row);
    }
    else if (game_tree_active() == row)
    {
        picks_first_activated();
    }
}

// the instances on show from the active row to the row `row` of all rows as the new selection
static void picks_through(unsigned int row)
{
    const unsigned int active = game_tree_active();
    const unsigned int first = (active < row) ? active : row;
    const unsigned int last = (active < row) ? row : active;
    for (unsigned int at = 0u; game_tree_at(at) != NULL; at += 1u)
    {
        game_tree_at(at)->chosen = 0u;
    }
    for (unsigned int shown = 0u; game_tree_shown(shown) != REDDO2D_NONE; shown += 1u)
    {
        const unsigned int at = game_tree_shown(shown);
        game_tree_at(at)->chosen = ((at >= first) && (at <= last) && picks_instance(at)) ? 1u : 0u;
    }
    // the active row can stand under a closed arrow
    game_tree_at(active)->chosen = 1u;
}

// The row `row` of all rows joined to the selection by `how`. 1, or 0 for a row of REDDO2D_NONE
static int picks_joined(unsigned int row, unsigned int how)
{
    if (row == REDDO2D_NONE)
    {
        return 0;
    }
    if ((how == R2D_GAME_PICK_KEPT) && (game_tree_at(row)->chosen != 0u))
    {
        return 1;
    }
    const int alone = (how == R2D_GAME_PICK_ALONE) || (how == R2D_GAME_PICK_KEPT);
    if (alone || !picks_instance(row) || !picks_instance(game_tree_active()))
    {
        const R2dGameTreeRow *const read = game_tree_at(row);
        EMBED_CALL(r2d_game_tree.chosen, R2dGameTreeCfg, .kind = read->kind, .index = read->index);
    }
    else if (how == R2D_GAME_PICK_TURNED)
    {
        picks_turned(row);
    }
    else if (how == R2D_GAME_PICK_ADDED)
    {
        game_tree_at(row)->chosen = 1u;
        game_tree_activated(row);
    }
    else
    {
        picks_through(row);
    }
    return 1;
}

int r2d_game_picks_joined(const R2dGamePicksCfg *args)
{
    return picks_joined(game_tree_shown(args->at), args->how);
}

// 1 where the row `read` is in the selection, as `chosen` gives it, with no selected row over it. `top` is the depth of
// the last such row, and a depth past each row for none. The rows below it come next, each of them deeper. Thus a walk
// over the rows needs no memory
static int picks_top(const R2dGameTreeRow *read, int chosen, unsigned int *top)
{
    *top = (read->depth <= *top) ? REDDO2D_NONE : *top;
    const int is = chosen && (*top == REDDO2D_NONE);
    *top = is ? read->depth : *top;
    return is;
}

// the row of the instance `index` among all rows, or REDDO2D_NONE
static unsigned int picks_row(unsigned int index)
{
    unsigned int at = 0u;
    while ((game_tree_at(at) != NULL) && (!picks_instance(at) || (game_tree_at(at)->index != index)))
    {
        at += 1u;
    }
    return (game_tree_at(at) != NULL) ? at : REDDO2D_NONE;
}

int r2d_game_picks_pressed(const R2dGamePicksCfg *args)
{
    const int joined = picks_joined(picks_row(args->index), args->how);
    game_tree_revealed();
    return joined;
}

void r2d_game_picks_marked(const R2dGamePicksCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->tops_out, .val = 0, .bytes = args->count);
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; game_tree_at(at) != NULL; at += 1u)
    {
        const R2dGameTreeRow *const read = game_tree_at(at);
        const int below = !picks_top(read, read->chosen != 0u, &top) && (top != REDDO2D_NONE);
        if (picks_instance(at) && (read->index < args->count))
        {
            args->tops_out[read->index] = (read->chosen != 0u) ? 1u : (below ? 2u : 0u);
        }
    }
}

int r2d_game_picks_given(const R2dGamePicksCfg *args)
{
    unsigned int changed = 0u;
    for (unsigned int at = 0u; game_tree_at(at) != NULL; at += 1u)
    {
        R2dGameTreeRow *const row = game_tree_at(at);
        const int is = picks_instance(at) && (row->index < args->count) && (args->marks[row->index] != 0u);
        changed |= ((row->chosen != 0u) != is) ? 1u : 0u;
        row->chosen = is ? 1u : 0u;
    }
    if ((changed != 0u) && (game_tree_at(game_tree_active())->chosen == 0u))
    {
        picks_first_activated();
    }
    return changed != 0u;
}

unsigned int r2d_game_picks_count(const R2dGamePicksCfg *args)
{
    unsigned int top = REDDO2D_NONE;
    unsigned int count = 0u;
    for (unsigned int at = 0u; game_tree_at(at) != NULL; at += 1u)
    {
        const R2dGameTreeRow *const read = game_tree_at(at);
        const int is = picks_top(read, read->chosen != 0u, &top);
        count += (args->tops ? is : (read->chosen != 0u)) ? 1u : 0u;
    }
    return count;
}

int r2d_game_picks_has(const R2dGamePicksCfg *args)
{
    const R2dGameTreeRow *const read = game_tree_at(picks_row(args->index));
    return (read != NULL) && (read->chosen != 0u);
}

void r2d_game_picks_tops(const R2dGamePicksCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->tops_out, .val = 0, .bytes = args->count);
    if (!r2d_game_picks_has(args))
    {
        if ((args->index < args->count) && !args->heads)
        {
            args->tops_out[args->index] = 1u;
        }
        return;
    }
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; game_tree_at(at) != NULL; at += 1u)
    {
        const R2dGameTreeRow *const read = game_tree_at(at);
        const int chosen = (read->chosen != 0u) && !(args->heads && (read->index == args->index));
        if (picks_top(read, chosen, &top) && (read->index < args->count))
        {
            args->tops_out[read->index] = 1u;
        }
    }
}

int r2d_game_picks_activated(const R2dGamePicksCfg *args)
{
    if (!r2d_game_picks_has(args))
    {
        return 0;
    }
    game_tree_activated(picks_row(args->index));
    game_tree_revealed();
    return 1;
}

// the place of the command `name` among the commands, PICKS_COMMANDS where it is none of them
static unsigned int picks_command(const char *name)
{
    unsigned int at = 0u;
    while ((at < PICKS_COMMANDS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_picks_commands[at], .other = name,
                                                .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    return at;
}

int r2d_game_picks_named(const R2dGamePicksCfg *args)
{
    return picks_command(args->name) < PICKS_COMMANDS;
}

int r2d_game_picks_offered(const R2dGamePicksCfg *args)
{
    const unsigned int command = picks_command(args->name);
    if (command == PICKS_NONE)
    {
        return (game_tree_at(0u) != NULL) && (game_tree_active() != 0u);
    }
    if (command == PICKS_CHILDREN)
    {
        return r2d_game_picks_count(&(R2dGamePicksCfg){.tops = 1}) != 0u;
    }
    unsigned int first = 0u;
    while ((game_tree_at(first) != NULL) && !picks_instance(first))
    {
        first += 1u;
    }
    return (command < PICKS_COMMANDS) && (game_tree_at(first) != NULL);
}

int r2d_game_picks_commanded(const R2dGamePicksCfg *args)
{
    if (!r2d_game_picks_offered(args))
    {
        return 0;
    }
    const unsigned int command = picks_command(args->name);
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; game_tree_at(at) != NULL; at += 1u)
    {
        R2dGameTreeRow *const row = game_tree_at(at);
        const int before = row->chosen != 0u;
        const int below = !picks_top(row, before, &top) && (top != REDDO2D_NONE);
        const int left = (command == PICKS_CHILDREN) ? (before || below) : ((command == PICKS_INVERTED) && !before);
        row->chosen = (picks_instance(at) && ((command == PICKS_ALL) || left)) ? 1u : 0u;
    }
    const R2dGameTreeRow *const active = game_tree_at(game_tree_active());
    if ((active == NULL) || (active->chosen == 0u))
    {
        picks_first_activated();
    }
    return 1;
}

// The scale and the turn of an instance in the game editor (game_editor.h). The matrix is the matrix of
// the scene (scene_internal.h). It works in doubles, and each answer rounds to its nearest whole number

// the radians of a degree
#define PLACE_RADIANS (ARITH_PI / 180.0)

// The most of a place in 16.16 and of a way in pixels. A frame shows far less, and the sum of some of them fits
#define PLACE_MOST 1.0e15
#define PLACE_PIXELS_MOST 1.0e9

// a value of the game in 16.16 as a double
static double place_value(embed_i32 value)
{
    return (double)value / 65536.0;
}

static void game_place_of(const GamePlaceCfg *args)
{
    const Reddo2dTransform *const frame = args->frame;
    const double across = place_value(frame->xscale);
    const double down = place_value(frame->yscale);
    const double turn = place_value(frame->angle) * PLACE_RADIANS;
    // the way down has the skew too
    const double rise = turn + (place_value(frame->shear) * PLACE_RADIANS);
    *args->place_out = (GamePlace){
        {across * arith_cos(turn), down * arith_sin(rise), -across * arith_sin(turn), down * arith_cos(rise)}};
}

static void game_place_out(const GamePlaceCfg *args)
{
    const double *const way = args->place->way;
    const double x = (way[0] * args->own_x) + (way[1] * args->own_y);
    const double y = (way[2] * args->own_x) + (way[3] * args->own_y);
    args->way_out[0] = arith_round_whole(arith_clamp(x, -PLACE_MOST, PLACE_MOST));
    args->way_out[1] = arith_round_whole(arith_clamp(y, -PLACE_MOST, PLACE_MOST));
}

static void game_place_back(const GamePlaceCfg *args)
{
    const double *const way = args->place->way;
    const double area = (way[0] * way[3]) - (way[1] * way[2]);
    args->pixels_out[0] = 0;
    args->pixels_out[1] = 0;
    if (!((area > 0.0) || (area < 0.0)))
    {
        return;
    }
    const double x = ((way[3] * args->x) - (way[1] * args->y)) / area;
    const double y = ((way[0] * args->y) - (way[2] * args->x)) / area;
    // the clamp keeps each way inside an int
    args->pixels_out[0] = (int)arith_round_whole(arith_clamp(x, -PLACE_PIXELS_MOST, PLACE_PIXELS_MOST));
    args->pixels_out[1] = (int)arith_round_whole(arith_clamp(y, -PLACE_PIXELS_MOST, PLACE_PIXELS_MOST));
}

// The play of the game editor (game_editor.h), with the calls of the editor that turn it (game_editor.h).
// Its state is one static record, as that of the 2D profiler is (game_editor.c)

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

static GamePlay s_play;

// the play started or ended. The world begins again with each of them, and a pause that is on stays on
static void play_turned(unsigned int playing)
{
    s_play.playing = playing;
    s_play.owed = 0u;
    s_play.dropped = 1u;
    s_play.again = 1u;
}

void r2d_game_editor_played(const R2dGameEditorCfg *args)
{
    (void)args;
    s_play.profiled = 0u;
    play_turned((s_play.playing == 0u) ? 1u : 0u);
}

void r2d_game_editor_paused(const R2dGameEditorCfg *args)
{
    (void)args;
    s_play.paused = (s_play.paused == 0u) ? 1u : 0u;
    s_play.owed = 0u;
    s_play.dropped = 1u;
}

void r2d_game_editor_stepped(const R2dGameEditorCfg *args)
{
    (void)args;
    if (s_play.playing != 0u)
    {
        s_play.paused = 1u;
        s_play.owed = 1u;
    }
}

void r2d_game_editor_muted(const R2dGameEditorCfg *args)
{
    s_play.muted = args->on ? 1u : 0u;
}

int r2d_game_editor_muting(const R2dGameEditorCfg *args)
{
    (void)args;
    return s_play.muted != 0u;
}

int r2d_game_editor_playing(const R2dGameEditorCfg *args)
{
    (void)args;
    return s_play.playing != 0u;
}

int r2d_game_editor_pausing(const R2dGameEditorCfg *args)
{
    (void)args;
    return s_play.paused != 0u;
}

static void game_play_profiled(const GamePlayCfg *args)
{
    if (args->on && (s_play.playing == 0u))
    {
        s_play.profiled = 1u;
        play_turned(1u);
    }
    else if (!args->on && (s_play.profiled != 0u))
    {
        s_play.profiled = 0u;
        play_turned(0u);
    }
}

static int game_play_moving(const GamePlayCfg *args)
{
    (void)args;
    return (s_play.playing != 0u) && ((s_play.paused == 0u) || (s_play.owed != 0u));
}

static unsigned int game_play_due(const GamePlayCfg *args)
{
    if (!game_play_moving(args))
    {
        return 0u;
    }
    if (s_play.paused != 0u)
    {
        s_play.owed = 0u;
        return 1u;
    }
    const unsigned int due = EMBED_CALL(reddo2d_runner.due, Reddo2dRunnerCfg, .runner = args->runner);
    const unsigned int steps = (s_play.dropped != 0u) ? 0u : due;
    s_play.dropped = 0u;
    return steps;
}

static unsigned int game_play_sound(const GamePlayCfg *args)
{
    (void)args;
    return (s_play.paused != 0u) ? AUDIO_PAUSED : ((s_play.muted != 0u) ? AUDIO_MUTED : AUDIO_SOUNDING);
}

static int game_play_again(const GamePlayCfg *args)
{
    (void)args;
    const int again = s_play.again != 0u;
    s_play.again = 0u;
    return again;
}

// The pose of an instance in the room, and the ways along its axes (game_editor.h). The module takes no
// memory

// the least area of two axes of the length 1 that go along two ways
#define POSE_AREA_LEAST 1.0e-9

// a value of the game in 16.16 as a double
static double pose_value(long long value)
{
    return (double)value / 65536.0;
}

static void game_pose_turning(GamePose *pose)
{
    pose->cosine = arith_cos(pose->angle / GAME_POSE_DEGREES);
    pose->sine = arith_sin(pose->angle / GAME_POSE_DEGREES);
    pose->rise_cosine = arith_cos((pose->angle + pose->shear) / GAME_POSE_DEGREES);
    pose->rise_sine = arith_sin((pose->angle + pose->shear) / GAME_POSE_DEGREES);
}

static void game_pose_turned(const GamePose *pose, double x, double y, double out[2])
{
    out[0] = (x * pose->cosine) + (y * pose->sine);
    out[1] = (y * pose->cosine) - (x * pose->sine);
}

static void game_pose_back(const GamePose *pose, double x, double y, double out[2])
{
    out[0] = (x * pose->cosine) - (y * pose->sine);
    out[1] = (y * pose->cosine) + (x * pose->sine);
}

static void game_pose_skewed(const GamePose *pose, double x, double y, double out[2])
{
    out[0] = (x * pose->cosine) + (y * pose->rise_sine);
    out[1] = (y * pose->rise_cosine) - (x * pose->sine);
}

static void game_pose_out(const GamePose *pose, double x, double y, double out[2])
{
    game_pose_skewed(pose, x * pose->scale[0], y * pose->scale[1], out);
}

static void game_pose_in(const GamePose *pose, double x, double y, double out[2])
{
    const double area = (pose->cosine * pose->rise_cosine) + (pose->sine * pose->rise_sine);
    const int flat = arith_abs(area) < POSE_AREA_LEAST;
    out[0] = flat ? 0.0 : (((x * pose->rise_cosine) - (y * pose->rise_sine)) / area);
    out[1] = flat ? 0.0 : (((y * pose->cosine) + (x * pose->sine)) / area);
}

static void game_pose_corner(const GamePose *pose, unsigned int corner, double out[2])
{
    const int right = (corner == 1u) || (corner == 2u);
    const int low = corner >= 2u;
    double way[2];
    game_pose_out(pose, pose->box[right ? 2 : 0], pose->box[low ? 3 : 1], way);
    out[0] = pose->place[0] + way[0];
    out[1] = pose->place[1] + way[1];
}

static int game_pose_lives(const GamePoseCfg *args)
{
    Reddo2dTransform frame;
    return game_nested_frame(&(GameNestedCfg){.index = args->index, .frame_out = &frame});
}

static int game_pose_read(const GamePoseCfg *args)
{
    const Reddo2dWorld *const world = &args->runner->world;
    Reddo2dTransform frame = {0};
    if (!game_nested_frame(&(GameNestedCfg){.index = args->index, .frame_out = &frame}))
    {
        return 0;
    }
    const Reddo2dPlacement *const placement = &args->runner->play.game.placements[args->index];
    // the instance of a game that plays shows the sprite that the world gives it
    const unsigned int row = game_live_plays(&(GameLiveCfg){.index = args->index})
                                 ? game_live_row(&(GameLiveCfg){.index = args->index})
                                 : REDDO2D_NONE;
    const unsigned int sprite = (row != REDDO2D_NONE) ? world->sprite[row] : world->object_sprite[placement->object];
    GamePose *const pose = args->pose_out;
    *pose = (GamePose){.place = {pose_value(frame.x), pose_value(frame.y)},
                       .scale = {pose_value(frame.xscale), pose_value(frame.yscale)},
                       .angle = pose_value(frame.angle),
                       .shear = pose_value(frame.shear)};
    game_pose_turning(pose);
    pose->middle[0] = pose->place[0];
    pose->middle[1] = pose->place[1];
    if (sprite == REDDO2D_NONE)
    {
        return 1;
    }
    const Reddo2dSprite *const drawn = &world->sprites[sprite];
    pose->boxed = (drawn->right > drawn->left) && (drawn->bottom > drawn->top);
    pose->box[0] = pose_value(drawn->left);
    pose->box[1] = pose_value(drawn->top);
    pose->box[2] = pose_value(drawn->right);
    pose->box[3] = pose_value(drawn->bottom);
    if (pose->boxed && args->center)
    {
        double way[2];
        game_pose_out(pose, (pose->box[0] + pose->box[2]) * 0.5, (pose->box[1] + pose->box[3]) * 0.5, way);
        pose->middle[0] += way[0];
        pose->middle[1] += way[1];
    }
    return 1;
}

// The 2D profiler of the game editor (game_editor.h). The frames are a ring in a static table, at a
// bound that the build knows. A new frame takes the place of the oldest where the ring is full.
//
// The rows copy the rows of the light batches (game_editor.c). The times are in nanoseconds, and a row writes them in
// milliseconds with two digits of a fraction

// the rows: each time of a profile, then each count
#define GAME_PROFILE_ROWS (REDDO2D_PROFILE_TIMES + REDDO2D_PROFILE_COUNTS)

// the nanoseconds of the last digit of a time, a hundredth of a millisecond, and the count of them in a millisecond
#define GAME_PROFILE_DIGIT_NS 10000ULL
#define GAME_PROFILE_DIGITS 100ULL

// the bytes of a time or a count as text: 20 digits at most, the point, two more digits and the 0 at the end
#define GAME_PROFILE_NUMBER_BYTES 24u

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

static GameProfiler s_profiler = {.selected = R2D_GAME_EDITOR_NONE};

// the message of the name of each row
static const char *const s_profile_names[] = {
    "r2d.profile-frame",
    "r2d.profile-physics",
    "r2d.profile-gather",
    "r2d.profile-planes",
    "r2d.profile-field",
    "r2d.profile-color",
    "r2d.profile-volume",
    "r2d.profile-lamps",
    "r2d.profile-edges",
    "r2d.profile-commands",
    "r2d.profile-sprites",
    "r2d.profile-atlases",
    "r2d.profile-sprites-rendered",
    "r2d.profile-atlases-rendered",
    "r2d.profile-tilemaps-rendered",
    "r2d.profile-normal-textures",
    "r2d.profile-light-textures",
    "r2d.profile-shadow-textures",
};
_Static_assert((sizeof(s_profile_names) / sizeof(s_profile_names[0])) == GAME_PROFILE_ROWS, "each row has its name");

static void game_profile_turned(const GameProfileCfg *args)
{
    s_profiler.open = (s_profiler.open == 0u) ? 1u : 0u;
    game_profile_cleared(args);
}

static int game_profile_open(const GameProfileCfg *args)
{
    (void)args;
    return s_profiler.open != 0u;
}

static void game_profile_cleared(const GameProfileCfg *args)
{
    (void)args;
    s_profiler.next = 0u;
    s_profiler.count = 0u;
    s_profiler.selected = R2D_GAME_EDITOR_NONE;
}

static void game_profile_begun(const GameProfileCfg *args)
{
    if ((s_profiler.open != 0u) || (s_profiler.counting != 0u))
    {
        s_profiler.filled = (Reddo2dProfile){.ns = {0ULL}, .count = {0u}};
        args->runner->profile = &s_profiler.filled;
    }
}

static void game_profile_counting(const GameProfileCfg *args)
{
    s_profiler.counting = args->on ? 1u : 0u;
}

static void game_profile_kept(const GameProfileCfg *args)
{
    if (args->runner->profile == NULL)
    {
        return;
    }
    args->runner->profile = NULL;
    s_profiler.frame[s_profiler.next] = s_profiler.filled;
    s_profiler.next = (s_profiler.next + 1u) % R2D_GAME_EDITOR_SAMPLES;
    s_profiler.count += (s_profiler.count < R2D_GAME_EDITOR_SAMPLES) ? 1u : 0u;
}

// the value of the row `row` in the frame `at` of the ring, where 0 is the oldest frame and `at` is below the count
static unsigned long long profile_value(unsigned int row, unsigned int at)
{
    const unsigned int place =
        (s_profiler.next + R2D_GAME_EDITOR_SAMPLES - s_profiler.count + at) % R2D_GAME_EDITOR_SAMPLES;
    const Reddo2dProfile *const frame = &s_profiler.frame[place];
    return (row < REDDO2D_PROFILE_TIMES) ? frame->ns[row] : frame->count[row - REDDO2D_PROFILE_TIMES];
}

// the greatest value of the row `row` in the frames of the ring, 0 where it has none
static unsigned long long profile_most(unsigned int row)
{
    unsigned long long most = 0ULL;
    for (unsigned int at = 0u; at < s_profiler.count; at += 1u)
    {
        const unsigned long long value = profile_value(row, at);
        most = (value > most) ? value : most;
    }
    return most;
}

// the row of the chart: the selected row, else the time of the frame
static unsigned int profile_charted(void)
{
    return (s_profiler.selected != R2D_GAME_EDITOR_NONE) ? s_profiler.selected : REDDO2D_PROFILE_FRAME;
}

// `value` of the row `row` as text into the GAME_PROFILE_NUMBER_BYTES of `text`: a time in milliseconds, or a count
static void profile_number(unsigned int row, unsigned long long value, char *text)
{
    VerbaLinea line = mmgr_line_over(text, GAME_PROFILE_NUMBER_BYTES);
    if (row < REDDO2D_PROFILE_TIMES)
    {
        const unsigned long long digits = value / GAME_PROFILE_DIGIT_NS;
        mmgr_line_decimal(&line, digits / GAME_PROFILE_DIGITS, 1u);
        mmgr_line_ch(&line, '.');
        mmgr_line_decimal(&line, digits % GAME_PROFILE_DIGITS, 2u);
    }
    else
    {
        mmgr_line_decimal(&line, value, 1u);
    }
    (void)mmgr_line_finish(&line);
}

static int game_profile_row(const GameProfileCfg *args)
{
    if (args->index >= GAME_PROFILE_ROWS)
    {
        return 0;
    }
    char last[GAME_PROFILE_NUMBER_BYTES];
    char most[GAME_PROFILE_NUMBER_BYTES];
    profile_number(args->index, (s_profiler.count != 0u) ? profile_value(args->index, s_profiler.count - 1u) : 0ULL,
                   last);
    profile_number(args->index, profile_most(args->index), most);
    R2dGameEditorRow *const out = args->row_out;
    *out = (R2dGameEditorRow){.key = command_line_message(s_profile_names[args->index]),
                              .kind = R2D_GAME_EDITOR_ROW_PROFILE};
    VerbaLinea line = mmgr_line_over(out->value, R2D_GAME_EDITOR_VALUE_BYTES);
    command_line_message_put(
        &(MessageCfg){.id = (args->index < REDDO2D_PROFILE_TIMES) ? "r2d.profile-time" : "r2d.profile-count",
                      .out = &line,
                      .names = (const char *const[]){"last", "most"},
                      .values = (const char *const[]){last, most},
                      .count = 2u});
    // a value is shorter than R2D_GAME_EDITOR_VALUE_BYTES, which an unsigned int holds
    out->length = (unsigned int)mmgr_line_finish(&line);
    return 1;
}

static int game_profile_pressed(const GameProfileCfg *args)
{
    const unsigned int before = s_profiler.selected;
    const int other = (args->index < GAME_PROFILE_ROWS) && (args->index != before);
    s_profiler.selected = other ? args->index : R2D_GAME_EDITOR_NONE;
    return s_profiler.selected != before;
}

static void game_profile_shown(const GameProfileCfg *args)
{
    R2dGameEditorShown *const shown = args->shown_out;
    shown->profiling = s_profiler.open;
    shown->profile_row = s_profiler.selected;
    shown->samples = s_profiler.count;
    shown->sample_most = profile_most(profile_charted());
    if (s_profiler.open == 0u)
    {
        return;
    }
    shown->rows = GAME_PROFILE_ROWS;
    shown->editing = R2D_GAME_EDITOR_NONE;
    shown->field_length = 0u;
    shown->field_refusal = NULL;
}

void r2d_game_editor_counting(const R2dGameEditorCfg *args)
{
    game_profile_counting(&(GameProfileCfg){.on = args->on});
}

int r2d_game_editor_counted(const R2dGameEditorCfg *args)
{
    return (s_profiler.counting != 0u) &&
           game_profile_row(&(GameProfileCfg){.index = args->index, .row_out = args->row_out});
}

int r2d_game_editor_sample(const R2dGameEditorCfg *args)
{
    if (args->index >= s_profiler.count)
    {
        return 0;
    }
    *args->sample_out = profile_value(profile_charted(), args->index);
    return 1;
}

// The rectangle of the Scene and the outlines of the selection (game_editor.h). The state is one static
// record, as that of the tools is (game_editor.c). Its two tables have the bound of the instances of a game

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

static GameRegion s_region;

static void game_region_cleared(const R2dGameRegionCfg *args)
{
    (void)args;
    s_region.on = 0;
    s_region.waits = 0;
}

static void game_region_begun(const R2dGameRegionCfg *args)
{
    s_region.on = 1;
    s_region.waits = 0;
    s_region.how = args->how;
    s_region.from[0] = args->x;
    s_region.from[1] = args->y;
    s_region.to[0] = args->x;
    s_region.to[1] = args->y;
    r2d_game_picks.marked(&(R2dGamePicksCfg){.count = REDDO2D_INSTANCES, .tops_out = s_region.before});
}

static void game_region_waits(const R2dGameRegionCfg *args)
{
    s_region.on = 0;
    s_region.waits = 1;
    s_region.index = args->index;
    s_region.how = args->how;
    s_region.from[0] = args->x;
    s_region.from[1] = args->y;
}

int r2d_game_region_boxed(const R2dGameRegionCfg *args)
{
    if (!s_region.on || ((s_region.from[0] == s_region.to[0]) && (s_region.from[1] == s_region.to[1])))
    {
        return 0;
    }
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const int back = s_region.to[axis] < s_region.from[axis];
        args->box_out[axis] = back ? s_region.to[axis] : s_region.from[axis];
        args->box_out[axis + 2u] = back ? s_region.from[axis] : s_region.to[axis];
    }
    return 1;
}

// 1 where a line across the way `x`, `y` parts the four points of `one` from the four points of `other`
static int region_parted(int one[4][2], int other[4][2], long long x, long long y)
{
    long long least[2] = {0LL, 0LL};
    long long most[2] = {0LL, 0LL};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        const long long reach[2] = {(one[at][0] * x) + (one[at][1] * y), (other[at][0] * x) + (other[at][1] * y)};
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            least[side] = ((at == 0u) || (reach[side] < least[side])) ? reach[side] : least[side];
            most[side] = ((at == 0u) || (reach[side] > most[side])) ? reach[side] : most[side];
        }
    }
    return (most[0] < least[1]) || (most[1] < least[0]);
}

// 1 where the box of four corners `corner` touches the rectangle `box`. Two shapes with no dent are apart only where a
// line along a side of one of them parts them
static int region_touches(int corner[4][2], const int box[4])
{
    int square[4][2] = {{box[0], box[1]}, {box[2], box[1]}, {box[2], box[3]}, {box[0], box[3]}};
    int parted = region_parted(corner, square, 1LL, 0LL) || region_parted(corner, square, 0LL, 1LL);
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        const long long across = (long long)corner[side + 1u][0] - corner[side][0];
        const long long down = (long long)corner[side + 1u][1] - corner[side][1];
        parted = parted || region_parted(corner, square, -down, across);
    }
    return !parted;
}

// 1 where the instance `index` shows in the Scene. The place of its handle goes into `handle`, and its box into `gizmo`
static int region_shows(const R2dGameRegionCfg *args, unsigned int index, R2dGameEditorHandle *handle,
                        R2dSceneGizmo *gizmo)
{
    const GameToolCfg tool = {.runner = args->runner, .lens = args->lens, .index = index, .gizmo_out = gizmo};
    return game_handle_of(
               &(GameHandleCfg){.runner = args->runner, .lens = args->lens, .index = index, .handle_out = handle}) &&
           (handle->hidden == 0u) && game_tool_box(&tool);
}

// 1 where the instance `index` touches the rectangle `box`
static int region_has(const R2dGameRegionCfg *args, unsigned int index, const int box[4])
{
    R2dGameEditorHandle handle;
    R2dSceneGizmo gizmo;
    if (!region_shows(args, index, &handle, &gizmo) || EMBED_CALL(r2d_game_tree.barred, R2dGameTreeCfg, .index = index))
    {
        return 0;
    }
    return gizmo.boxed ? region_touches(gizmo.corner, box)
                       : ((handle.x >= box[0]) && (handle.x <= box[2]) && (handle.y >= box[1]) && (handle.y <= box[3]));
}

static int game_region_moved(const R2dGameRegionCfg *args)
{
    const int across = args->x - s_region.from[0];
    const int down = args->y - s_region.from[1];
    s_region.waits = s_region.waits && (across <= REGION_STILL) && (across >= -REGION_STILL) &&
                     (down <= REGION_STILL) && (down >= -REGION_STILL);
    if (!s_region.on)
    {
        return 0;
    }
    s_region.to[0] = args->x;
    s_region.to[1] = args->y;
    int box[4];
    const int boxed = r2d_game_region_boxed(&(R2dGameRegionCfg){.box_out = box});
    const unsigned int count = args->runner->play.game.count.placements;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int before = s_region.before[at] == R2D_GAME_REGION_CHOSEN;
        const int has = boxed && region_has(args, at, box);
        const int is = ((s_region.how == R2D_GAME_PICK_TURNED) && has) ? !before : (before || has);
        s_region.marks[at] = is ? R2D_GAME_REGION_CHOSEN : R2D_GAME_REGION_NONE;
    }
    return r2d_game_picks.given(&(R2dGamePicksCfg){.count = count, .marks = s_region.marks});
}

static int game_region_released(const R2dGameRegionCfg *args)
{
    const int waits = s_region.waits;
    game_region_cleared(args);
    return waits && r2d_game_picks.pressed(&(R2dGamePicksCfg){.index = s_region.index, .how = s_region.how});
}

static unsigned int game_region_marks(const R2dGameRegionCfg *args)
{
    const unsigned int count = args->runner->play.game.count.placements;
    r2d_game_picks.marked(&(R2dGamePicksCfg){.count = count, .tops_out = s_region.marks});
    return count;
}

unsigned int r2d_game_region_mark(const R2dGameRegionCfg *args)
{
    return s_region.marks[args->index];
}

static int game_region_outline(const R2dGameRegionCfg *args)
{
    R2dGameEditorHandle handle;
    R2dSceneGizmo gizmo;
    if ((s_region.marks[args->index] == R2D_GAME_REGION_NONE) || !region_shows(args, args->index, &handle, &gizmo) ||
        !gizmo.boxed)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        args->corner_out[at][0] = gizmo.corner[at][0];
        args->corner_out[at][1] = gizmo.corner[at][1];
    }
    return 1;
}

// A new name of an instance, or of each selected one (game_editor.h). A name goes into the line of its
// instance and into the `parent` of each of its children, as one write (game_editor.h)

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

static GameRename s_rename;

// The new name of the instance `at` into `out` of REDDO2D_CHAIN_BYTES. 1, or 0 where it goes past that bound
static int rename_named(const GameRenameCfg *args, unsigned int at, char *out)
{
    VerbaLinea line = mmgr_line_over(out, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&line, args->name);
    if (s_rename.number[at] != 0u)
    {
        mmgr_line_ch(&line, '_');
        mmgr_line_decimal(&line, s_rename.number[at], 1u);
    }
    return mmgr_line_finish(&line) != 0ULL;
}

// the new name in the line of its instance, and in the `parent` of a child
static int rename_edited(const void *context, unsigned int at, GameNestEdit *edit_out)
{
    // Explicit cast reads the context as the call of the names
    const GameRenameCfg *const args = (const GameRenameCfg *)context;
    const unsigned int up = args->game->placements[at].parent;
    const int parented = (up != REDDO2D_NONE) && (s_rename.takes[up] != 0u);
    const int named = s_rename.takes[at] != 0u;
    *edit_out = (GameNestEdit){.name = named ? s_rename.own : NULL,
                               .parented = parented ? 1u : 0u,
                               .parent = parented ? s_rename.parent : NULL};
    return (!named || rename_named(args, at, s_rename.own)) && (!parented || rename_named(args, up, s_rename.parent));
}

// The number after the new name and a `_` in the name `own`, 0 where it has none. `letters` is the length of the new
// name. A number past `most` does not count
static unsigned long long rename_number(const char *own, const char *name, size_t letters, unsigned int most)
{
    if ((EMBED_CALL(memor.cmp, MemoriaCfg, .src = own, .other = name, .bytes = (embed_word)letters) != 0) ||
        (own[letters] != '_'))
    {
        return 0ULL;
    }
    unsigned long long end = 0ULL;
    const unsigned long long size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = own, .cap = REDDO2D_CHAIN_BYTES);
    const unsigned long long number =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = own, .at = letters + 1u, .size = size, .end = &end);
    return ((end == size) && (number <= most)) ? number : 0ULL;
}

// The instances that get a name, and the number after each of their names. The numbers begin past those that the other
// names have. The answer is REDDO2D_READ, or REDDO2D_TWICE where another instance has the name
static unsigned int rename_numbered(const GameRenameCfg *args)
{
    const Reddo2dGame *const game = args->game;
    const unsigned int count = game->count.placements;
    const size_t letters = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = REDDO2D_CHAIN_BYTES);
    unsigned long long greatest = 0ULL;
    int twice = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int takes = (at == args->index) || (args->every && r2d_game_picks.has(&(R2dGamePicksCfg){.index = at}));
        s_rename.places[at] = at;
        s_rename.takes[at] = takes ? 1u : 0u;
        const char *const own = game->placements[at].name;
        twice = twice || (!takes && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own, .other = args->name,
                                               .cap = REDDO2D_CHAIN_BYTES));
        const unsigned long long number = takes ? 0ULL : rename_number(own, args->name, letters, count);
        greatest = (number > greatest) ? number : greatest;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int numbered = (s_rename.takes[at] != 0u) && (at != args->index);
        greatest += numbered ? 1ULL : 0ULL;
        // a number is two times the count of the instances at most
        s_rename.number[at] = numbered ? (unsigned int)greatest : 0u;
        const unsigned int up = game->placements[at].parent;
        s_rename.lines[at] =
            ((s_rename.takes[at] != 0u) || ((up != REDDO2D_NONE) && (s_rename.takes[up] != 0u))) ? 1u : 0u;
    }
    return twice ? REDDO2D_TWICE : REDDO2D_READ;
}

static unsigned int game_rename_written(const GameRenameCfg *args)
{
    const unsigned int count = args->game->count.placements;
    if (args->name[0] == '\0')
    {
        return REDDO2D_WORD_COUNT;
    }
    if (!args->every && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->game->placements[args->index].name,
                                   .other = args->name, .cap = REDDO2D_CHAIN_BYTES))
    {
        return REDDO2D_READ;
    }
    if (rename_numbered(args) != REDDO2D_READ)
    {
        return REDDO2D_TWICE;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((s_rename.takes[at] != 0u) && !rename_named(args, at, s_rename.own))
        {
            return REDDO2D_TEXT_LONG;
        }
    }
    const unsigned int answer = EMBED_CALL(game_family_written, GameFamilyCfg, .game = args->game, .key = args->key,
                                           .marks = s_rename.lines, .edited = rename_edited, .context = args);
    if (answer == REDDO2D_READ)
    {
        EMBED_CALL(r2d_game_tree.moved, R2dGameTreeCfg, .places = s_rename.places, .count = count);
    }
    return answer;
}

// One replace of a span of the text of a game (game_editor.h)

static int game_replace_sent(const GameReplaceCfg *args)
{
    const GameReplace *const replace = args->replace;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = args->each,
                     .context = args->context);
    if (!replace->ready)
    {
        return 0;
    }
    const ViewInput replaced = {.type = VIEW_REPLACE,
                                .text = replace->put,
                                .length = replace->length,
                                .from = {replace->from_line, replace->from_column},
                                .to = {replace->to_line, replace->to_column},
                                .drag = args->drag};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &replaced,
                      .err_msg = &err_msg) != 0;
}

// The sections of the inspector of the game editor (game_editor.h). The sections are a static table
// at a bound that the build proves, as the rows of the inspector are (game_editor.c). Each kind has one section at
// most, thus the count of the kinds bounds the table. A row that stands alone is a head statement with no line

// a section: its kind, the place of its first row, and the text of its head with its bytes
typedef struct
{
    unsigned int kind;
    unsigned int first;
    char text[R2D_GAME_SECTION_BYTES];
    unsigned int length;
} GameSection;

// The sections and their count, then the count of the rows of the inspector. Last, 1 for each kind whose section
// hides its rows
typedef struct
{
    GameSection sections[R2D_GAME_SECTION_KINDS];
    unsigned int count;
    unsigned int rows;
    unsigned char closed[R2D_GAME_SECTION_KINDS];
} GameSections;

static GameSections s_sections;

// 1 where the section has a head, else 0
static unsigned int sections_headed(const GameSection *section)
{
    return (section->kind != R2D_GAME_SECTION_NONE) ? 1u : 0u;
}

// 1 where the section has a head and hides its rows, else 0
static unsigned int sections_closed(const GameSection *section)
{
    return (sections_headed(section) != 0u) ? s_sections.closed[section->kind] : 0u;
}

// the count of the rows of the section at the place `index`, on show or not
static unsigned int sections_rows(unsigned int index)
{
    const unsigned int next =
        ((index + 1u) < s_sections.count) ? s_sections.sections[index + 1u].first : s_sections.rows;
    return next - s_sections.sections[index].first;
}

// the count of the lines on show of the section at the place `index`
static unsigned int sections_shown(unsigned int index)
{
    const GameSection *const section = &s_sections.sections[index];
    return sections_headed(section) + ((sections_closed(section) != 0u) ? 0u : sections_rows(index));
}

void r2d_game_sections_cleared(const R2dGameSectionsCfg *args)
{
    (void)args;
    s_sections.count = 0u;
    s_sections.rows = 0u;
}

void r2d_game_sections_added(const R2dGameSectionsCfg *args)
{
    if (s_sections.count >= R2D_GAME_SECTION_KINDS)
    {
        return;
    }
    GameSection *const section = &s_sections.sections[s_sections.count];
    section->kind = args->kind;
    section->first = args->row;
    section->length = (args->length < R2D_GAME_SECTION_BYTES) ? args->length : (R2D_GAME_SECTION_BYTES - 1u);
    if (section->length != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = section->text, .src = args->text, .bytes = section->length);
    }
    section->text[section->length] = '\0';
    s_sections.count += 1u;
}

void r2d_game_sections_ended(const R2dGameSectionsCfg *args)
{
    s_sections.rows = args->row;
}

unsigned int r2d_game_sections_lines(const R2dGameSectionsCfg *args)
{
    (void)args;
    unsigned int lines = 0u;
    for (unsigned int index = 0u; index < s_sections.count; index += 1u)
    {
        lines += sections_shown(index);
    }
    return lines;
}

int r2d_game_sections_line(const R2dGameSectionsCfg *args)
{
    unsigned int left = args->at;
    unsigned int index = 0u;
    while ((index < s_sections.count) && (left >= sections_shown(index)))
    {
        left -= sections_shown(index);
        index += 1u;
    }
    if (index >= s_sections.count)
    {
        return 0;
    }
    const GameSection *const section = &s_sections.sections[index];
    const unsigned int headed = sections_headed(section);
    const int head = (headed != 0u) && (left == 0u);
    *args->line_out = (R2dGameSectionLine){.head = head ? 1u : 0u,
                                           .index = head ? index : (section->first + left - headed),
                                           .text = section->text,
                                           .length = section->length,
                                           .closed = sections_closed(section),
                                           .stepped = head ? 0u : headed};
    return 1;
}

void r2d_game_sections_turned(const R2dGameSectionsCfg *args)
{
    if ((args->index >= s_sections.count) || (sections_headed(&s_sections.sections[args->index]) == 0u))
    {
        return;
    }
    const unsigned char closed = (sections_closed(&s_sections.sections[args->index]) == 0u) ? 1u : 0u;
    s_sections.closed[s_sections.sections[args->index].kind] = closed;
    for (unsigned int index = 0u; args->every && (index < s_sections.count); index += 1u)
    {
        if (sections_headed(&s_sections.sections[index]) != 0u)
        {
            s_sections.closed[s_sections.sections[index].kind] = closed;
        }
    }
}

int r2d_game_sections_shows(const R2dGameSectionsCfg *args)
{
    unsigned int index = 0u;
    while (((index + 1u) < s_sections.count) && (s_sections.sections[index + 1u].first <= args->row))
    {
        index += 1u;
    }
    return (args->row < s_sections.rows) && (index < s_sections.count) &&
           (sections_closed(&s_sections.sections[index]) == 0u);
}

// The shapes of the game editor (game_editor.h). The points of a shape come from the read of the game,
// each with the place of its line. The place of a point copies the place of the scene (scene_light.c). The drag copies
// the drag of an instance, and the changes of the text go through game_editor.c

// The shapes of the selection. First the first point and the count of the points of its light, and whether the light
// is a mesh. Then the first point and the count of the points of its caster. Then the place of its light and of its
// instance in 16.16 of the room. Last, the scale and the turn of the instance
typedef struct
{
    unsigned int lamp_first;
    unsigned int lamp_count;
    unsigned int mesh;
    unsigned int caster_first;
    unsigned int caster_count;
    long long light_x;
    long long light_y;
    long long place_x;
    long long place_y;
    GamePlace way;
} GameShapes;

// A point of the shapes. First its own place and its place in the room, each in 16.16. Then its line and the place of
// its line in the text. Then the point at the other end of its edge, and whether the point is of a mesh. Then the
// count of the points of its shape. Last, its origin in the room: the place of its light or of its instance
typedef struct
{
    embed_i32 own_x;
    embed_i32 own_y;
    long long room_x;
    long long room_y;
    unsigned int line;
    unsigned int at;
    unsigned int next;
    unsigned int mesh;
    unsigned int count;
    long long origin_x;
    long long origin_y;
} GameShapePoint;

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

static GameShape s_shape = {.selected = R2D_GAME_EDITOR_NONE};

// The shapes of the selection into `shapes`. The answer is the count of their points, 0 where the selection has none
static unsigned int shapes_of(const GameShapeCfg *args, GameShapes *shapes)
{
    *shapes = (GameShapes){.way = {{1.0, 0.0, 0.0, 1.0}}};
    const Reddo2dGame *const game = args->game;
    if ((game == NULL) || (args->selected >= game->count.placements))
    {
        return 0u;
    }
    const Reddo2dObject *const object = &game->objects[game->placements[args->selected].object];
    // an instance that is not active draws no light and casts no shadow, and thus it shows no shape
    Reddo2dTransform frame = {0};
    const GameNestedCfg nested = {.index = args->selected, .frame_out = &frame};
    if (!game_nested_frame(&nested) || !game_nested_active(&nested))
    {
        return 0u;
    }
    long long lit[2];
    game_place_of(&(GamePlaceCfg){.frame = &frame, .place_out = &shapes->way});
    game_place_out(&(GamePlaceCfg){.place = &shapes->way,
                                   .own_x = object->value[REDDO2D_OBJECT_LIGHT_X],
                                   .own_y = object->value[REDDO2D_OBJECT_LIGHT_Y],
                                   .way_out = lit});
    shapes->place_x = frame.x;
    shapes->place_y = frame.y;
    shapes->light_x = frame.x + lit[0];
    shapes->light_y = frame.y + lit[1];
    if (object->lamp != REDDO2D_NONE)
    {
        const Reddo2dLight *const light = &game->lights[object->lamp];
        const int pointed = (light->kind == REDDO2D_LIGHT_FREEFORM) || (light->kind == REDDO2D_LIGHT_MESH);
        // the square of a freeform light with no points has no line of its own, and its place in the text is 0
        const int lined = pointed && (light->points != 0u) && (game->light_points[light->point_first].at != 0u);
        shapes->lamp_first = light->point_first;
        shapes->lamp_count = lined ? light->points : 0u;
        shapes->mesh = (light->kind == REDDO2D_LIGHT_MESH) ? 1u : 0u;
    }
    if (object->value[REDDO2D_OBJECT_SHADOW_CASTER] == REDDO2D_FIXED(REDDO2D_CASTER_SHAPE_EDITOR))
    {
        shapes->caster_first = object->caster_first;
        shapes->caster_count = object->caster_points;
    }
    return shapes->lamp_count + shapes->caster_count;
}

// The point `index` of `shapes` of `game` into `point`. 1, or 0 where there is no such point. The edge of a mesh point
// goes round its triangle. The edge of each other point goes to the next point of its shape, the last to the first
static int shape_point(const Reddo2dGame *game, const GameShapes *shapes, unsigned int index, GameShapePoint *point)
{
    long long way[2];
    if (index < shapes->lamp_count)
    {
        const Reddo2dLightPoint *const from = &game->light_points[shapes->lamp_first + index];
        game_place_out(&(GamePlaceCfg){.place = &shapes->way, .own_x = from->x, .own_y = from->y, .way_out = way});
        const unsigned int corner = index % 3u;
        const unsigned int next = (shapes->mesh != 0u) ? ((index - corner) + ((corner + 1u) % 3u))
                                                       : (((index + 1u) < shapes->lamp_count) ? (index + 1u) : 0u);
        *point = (GameShapePoint){.own_x = from->x,
                                  .own_y = from->y,
                                  .room_x = shapes->light_x + way[0],
                                  .room_y = shapes->light_y + way[1],
                                  .line = from->line,
                                  .at = from->at,
                                  .next = next,
                                  .mesh = shapes->mesh,
                                  .count = shapes->lamp_count,
                                  .origin_x = shapes->light_x,
                                  .origin_y = shapes->light_y};
        return 1;
    }
    const unsigned int at = index - shapes->lamp_count;
    if (at >= shapes->caster_count)
    {
        return 0;
    }
    const Reddo2dCasterPoint *const from = &game->caster_points[shapes->caster_first + at];
    game_place_out(&(GamePlaceCfg){.place = &shapes->way, .own_x = from->x, .own_y = from->y, .way_out = way});
    *point = (GameShapePoint){.own_x = from->x,
                              .own_y = from->y,
                              .room_x = shapes->place_x + way[0],
                              .room_y = shapes->place_y + way[1],
                              .line = from->line,
                              .at = from->at,
                              .next = ((at + 1u) < shapes->caster_count) ? (index + 1u) : shapes->lamp_count,
                              .count = shapes->caster_count,
                              .origin_x = shapes->place_x,
                              .origin_y = shapes->place_y};
    return 1;
}

// the point `index` of the shapes of the selection on the frame into `framed`. 1, or 0 where there is no such point
static int shape_framed(const GameShapeCfg *args, const GameShapes *shapes, unsigned int index,
                        R2dGameEditorPoint *framed)
{
    GameShapePoint point;
    if (!shape_point(args->game, shapes, index, &point))
    {
        return 0;
    }
    *framed = (R2dGameEditorPoint){.x = game_lens_across(&args->lens, point.room_x),
                                   .y = game_lens_down(&args->lens, point.room_y),
                                   .line = point.line,
                                   .next = point.next,
                                   .mesh = point.mesh};
    return 1;
}

// the selected point of the shapes of the selection into `point`. 1, or 0 where the selection has no selected point
static int shape_selected(const GameShapeCfg *args, GameShapes *shapes, GameShapePoint *point)
{
    return (s_shape.selected != R2D_GAME_EDITOR_NONE) && (shapes_of(args, shapes) != 0u) &&
           shape_point(args->game, shapes, s_shape.selected, point);
}

static void game_shape_cleared(const GameShapeCfg *args)
{
    (void)args;
    s_shape = (GameShape){.selected = R2D_GAME_EDITOR_NONE};
}

static void game_shape_read(const GameShapeCfg *args)
{
    GameShapes shapes;
    if ((s_shape.selected != R2D_GAME_EDITOR_NONE) && (s_shape.selected >= shapes_of(args, &shapes)))
    {
        game_shape_cleared(args);
    }
}

static int game_shape_point(const GameShapeCfg *args)
{
    GameShapes shapes;
    return (shapes_of(args, &shapes) != 0u) && shape_framed(args, &shapes, args->index, args->point_out);
}

// the square of the distance from `x`, `y` to the edge from `from` to `to`, in the pixels of the window
static long long shape_edge_distance(int x, int y, const R2dGameEditorPoint *from, const R2dGameEditorPoint *to)
{
    const long long across = (long long)to->x - from->x;
    const long long down = (long long)to->y - from->y;
    const long long length = (across * across) + (down * down);
    const long long along = (((long long)x - from->x) * across) + (((long long)y - from->y) * down);
    const long long kept = (along < 0LL) ? 0LL : ((along > length) ? length : along);
    const long long near_x = from->x + ((length != 0LL) ? ((across * kept) / length) : 0LL);
    const long long near_y = from->y + ((length != 0LL) ? ((down * kept) / length) : 0LL);
    return ((x - near_x) * (x - near_x)) + ((y - near_y) * (y - near_y));
}

// the nearest of the `count` points of `shapes` to the press inside the grip, R2D_GAME_EDITOR_NONE for none
static unsigned int shape_nearest(const GameShapeCfg *args, const GameShapes *shapes, unsigned int count)
{
    unsigned int nearest = R2D_GAME_EDITOR_NONE;
    long long least = (long long)R2D_GAME_EDITOR_GRIP * R2D_GAME_EDITOR_GRIP;
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        R2dGameEditorPoint point;
        (void)shape_framed(args, shapes, index, &point);
        const long long across = (long long)point.x - args->x;
        const long long down = (long long)point.y - args->y;
        const long long distance = (across * across) + (down * down);
        nearest = (distance <= least) ? index : nearest;
        least = (distance <= least) ? distance : least;
    }
    return nearest;
}

// The first point of the `count` points of `shapes` outside a mesh whose edge lies inside half the grip of the press.
// R2D_GAME_EDITOR_NONE for none
static unsigned int shape_edge(const GameShapeCfg *args, const GameShapes *shapes, unsigned int count)
{
    const long long reach = (long long)(R2D_GAME_EDITOR_GRIP / 2) * (R2D_GAME_EDITOR_GRIP / 2);
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        R2dGameEditorPoint from;
        R2dGameEditorPoint to;
        (void)shape_framed(args, shapes, index, &from);
        const int edged = (from.mesh == 0u) && shape_framed(args, shapes, from.next, &to);
        if (edged && (shape_edge_distance(args->x, args->y, &from, &to) <= reach))
        {
            return index;
        }
    }
    return R2D_GAME_EDITOR_NONE;
}

// The point of the press `args` added after the point `edge` of `shapes`. Its own place is the press from the origin
// of that point, back through the scale and the turn of the instance. 1 where the view took it
static int shape_added(const GameShapeCfg *args, const GameShapes *shapes, unsigned int edge)
{
    GameShapePoint point;
    if (!shape_point(args->game, shapes, edge, &point))
    {
        return 0;
    }
    GameShapeCfg added = *args;
    added.at = point.at;
    added.line = point.line;
    added.place_x = 0LL;
    added.place_y = 0LL;
    int back[2];
    game_place_back(&(GamePlaceCfg){.place = &shapes->way,
                                    .x = args->x - game_lens_across(&args->lens, point.origin_x),
                                    .y = args->y - game_lens_down(&args->lens, point.origin_y),
                                    .pixels_out = back});
    added.x = back[0];
    added.y = back[1];
    return game_shape_added(&added);
}

static int game_shape_near(const GameShapeCfg *args)
{
    GameShapes shapes;
    const unsigned int count = shapes_of(args, &shapes);
    return shape_nearest(args, &shapes, count) != R2D_GAME_EDITOR_NONE;
}

static int game_shape_pressed(const GameShapeCfg *args)
{
    GameShapes shapes;
    const unsigned int count = shapes_of(args, &shapes);
    const unsigned int nearest = shape_nearest(args, &shapes, count);
    GameShapePoint point;
    if ((nearest != R2D_GAME_EDITOR_NONE) && shape_point(args->game, &shapes, nearest, &point))
    {
        s_shape = (GameShape){nearest, 1u, 0u, args->x, args->y, point.own_x, point.own_y};
        return 1;
    }
    game_shape_cleared(args);
    const unsigned int edge = shape_edge(args, &shapes, count);
    if (edge == R2D_GAME_EDITOR_NONE)
    {
        return 0;
    }
    s_shape.selected = shape_added(args, &shapes, edge) ? (edge + 1u) : R2D_GAME_EDITOR_NONE;
    return 1;
}

static int game_shape_moved(const GameShapeCfg *args)
{
    GameShapes shapes;
    GameShapePoint point;
    if ((s_shape.held == 0u) || !shape_selected(args, &shapes, &point))
    {
        return 0;
    }
    // the way of the pointer goes back through the scale and the turn of the instance
    int back[2];
    game_place_back(&(GamePlaceCfg){
        .place = &shapes.way, .x = args->x - s_shape.pressed_x, .y = args->y - s_shape.pressed_y, .pixels_out = back});
    GameShapeCfg placed = *args;
    placed.at = point.at;
    placed.line = point.line;
    placed.place_x = (long long)s_shape.start_x >> REDDO2D_FIXED_SHIFT;
    placed.place_y = (long long)s_shape.start_y >> REDDO2D_FIXED_SHIFT;
    placed.x = back[0];
    placed.y = back[1];
    placed.drag = (s_shape.written != 0u) ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN;
    const int taken = game_shape_placed(&placed);
    s_shape.written = (taken || (s_shape.written != 0u)) ? 1u : 0u;
    return taken;
}

static void game_shape_released(const GameShapeCfg *args)
{
    (void)args;
    s_shape.held = 0u;
    s_shape.written = 0u;
}

static int game_shape_keyed(const GameShapeCfg *args)
{
    const int cut = (args->name != NULL) &&
                    EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = "Delete", .cap = 16u);
    if (!cut || (s_shape.selected == R2D_GAME_EDITOR_NONE))
    {
        return R2D_GAME_EDITOR_PASSED;
    }
    GameShapes shapes;
    GameShapePoint point;
    if (!shape_selected(args, &shapes, &point) || (point.mesh != 0u) || (point.count <= 3u))
    {
        return R2D_GAME_EDITOR_TAKEN;
    }
    GameShapeCfg taken_out = *args;
    taken_out.at = point.at;
    taken_out.line = point.line;
    const int taken = game_shape_cut(&taken_out);
    game_shape_cleared(args);
    return taken ? R2D_GAME_EDITOR_WRITTEN : R2D_GAME_EDITOR_TAKEN;
}

static int game_shape_line(const GameShapeCfg *args)
{
    GameShapes shapes;
    GameShapePoint point;
    if (!shape_selected(args, &shapes, &point))
    {
        return 0;
    }
    *args->at_out = point.at;
    *args->line_out = point.line;
    return 1;
}

static void game_shape_shown(const GameShapeCfg *args)
{
    GameShapes shapes;
    args->shown_out->points = shapes_of(args, &shapes);
    args->shown_out->point = s_shape.selected;
}

// The changes of the text that the shapes give (game_editor.h). Each change reads its line inside
// the call that reads the text, then goes to the view as one replace. The replace copies the write of the inspector
// (game_editor.c)

// the bytes of a new line of a point: its statement and its owner, its place, and the gaps
#define GAME_SHAPE_LINE_BYTES ((2u * REDDO2D_CHAIN_BYTES) + R2D_GAME_EDITOR_LINE_BYTES)

// A change of the text, laid against a line inside the call that reads the text. First the place of the line, and the
// place of a point in whole pixels of the game. Then the text that goes in, and the span that it replaces
typedef struct
{
    unsigned int at;
    long long x;
    long long y;
    char put[GAME_SHAPE_LINE_BYTES];
    GameReplace replace;
} GameShapeEntry;

// the bytes that part the words of a line
static const char s_shape_gaps[] = " \t\r";

// the bytes of the run of gaps at the start of the `bytes` bytes at `text`
static size_t shape_gap(const char *text, size_t bytes)
{
    return EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = bytes, .other = s_shape_gaps,
                      .other_cap = sizeof(s_shape_gaps) - 1u);
}

// the bytes of the word at the start of the `bytes` bytes at `text`
static size_t shape_word(const char *text, size_t bytes)
{
    return EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = bytes, .other = s_shape_gaps,
                      .other_cap = sizeof(s_shape_gaps) - 1u);
}

// the bytes of the line at the start of the `bytes` bytes at `text`, without its end
static size_t shape_line_bytes(const char *text, size_t bytes)
{
    const char *const end = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = bytes, .byte = '\n');
    // the end of a line is inside the text, after its start
    return (end != NULL) ? (size_t)(end - text) : bytes;
}

// The change of `args` laid against its line: the place of the line in the text, and its new place in whole pixels
static GameShapeEntry shape_entry(const GameShapeCfg *args)
{
    return (GameShapeEntry){.at = args->at,
                            .x = args->place_x + game_lens_whole(&args->lens, args->x),
                            .y = args->place_y + game_lens_whole(&args->lens, args->y),
                            .replace = {.from_line = (unsigned long long)args->line - 1ULL,
                                        .to_line = (unsigned long long)args->line - 1ULL}};
}

// the change `entry` read against the text of the view `key` by `each`, then sent as one replace with the drag `drag`
static int shape_sent(const char *key, GameShapeEntry *entry, void (*each)(const EachTextLengthCfg *args),
                      unsigned int drag)
{
    entry->replace.put = entry->put;
    return game_replace_sent(
        &(GameReplaceCfg){.key = key, .each = each, .context = entry, .replace = &entry->replace, .drag = drag});
}

// The new place of a point laid against its line, inside the call that reads the text. The line holds
// its statement and its owner, then x and y. The span from x to y takes the new place
static void shape_place_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the change of the drag
    GameShapeEntry *const entry = (GameShapeEntry *)args->context;
    if (entry->at >= args->length)
    {
        return;
    }
    const char *const line = args->text + entry->at;
    const size_t bytes = shape_line_bytes(line, (size_t)(args->length - entry->at));
    size_t at = shape_word(line, bytes);
    at += shape_gap(line + at, bytes - at);
    at += shape_word(line + at, bytes - at);
    at += shape_gap(line + at, bytes - at);
    const size_t from = at;
    at += shape_word(line + at, bytes - at);
    at += shape_gap(line + at, bytes - at);
    at += shape_word(line + at, bytes - at);
    VerbaLinea put = mmgr_line_over(entry->put, GAME_SHAPE_LINE_BYTES);
    mmgr_line_decimal_signed(&put, entry->x);
    mmgr_line_ch(&put, ' ');
    mmgr_line_decimal_signed(&put, entry->y);
    entry->replace.length = mmgr_line_finish(&put);
    entry->replace.from_column = game_inspector_units(line, from);
    entry->replace.to_column = game_inspector_units(line, at);
    entry->replace.ready = ((at - from) != entry->replace.length) ||
                           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = line + from, .other = entry->put,
                                       .bytes = (embed_word)entry->replace.length) != 0);
}

// The new line of a point after the line of the change, inside the call that reads the text. It takes the statement and
// the owner of that line, then the place of the change. It goes at the end of that line
static void shape_add_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the change of the press
    GameShapeEntry *const entry = (GameShapeEntry *)args->context;
    if (entry->at >= args->length)
    {
        return;
    }
    const char *const line = args->text + entry->at;
    const size_t bytes = shape_line_bytes(line, (size_t)(args->length - entry->at));
    size_t names = shape_word(line, bytes);
    names += shape_gap(line + names, bytes - names);
    names += shape_word(line + names, bytes - names);
    VerbaLinea put = mmgr_line_over(entry->put, GAME_SHAPE_LINE_BYTES);
    mmgr_line_ch(&put, '\n');
    mmgr_line_put_n(&put, line, names);
    mmgr_line_ch(&put, ' ');
    mmgr_line_decimal_signed(&put, entry->x);
    mmgr_line_ch(&put, ' ');
    mmgr_line_decimal_signed(&put, entry->y);
    entry->replace.length = mmgr_line_finish(&put);
    entry->replace.from_column = game_inspector_units(line, bytes);
    entry->replace.to_column = entry->replace.from_column;
    entry->replace.ready = 1;
}

// The line of a point taken out, inside the call that reads the text. A line with an end takes its end with it. The
// last line of a text with no end takes the end of the line before it
static void shape_cut_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the change of the key
    GameShapeEntry *const entry = (GameShapeEntry *)args->context;
    if ((entry->at >= args->length) || (entry->at == 0u))
    {
        return;
    }
    const char *const line = args->text + entry->at;
    const size_t rest = (size_t)(args->length - entry->at);
    const size_t bytes = shape_line_bytes(line, rest);
    entry->replace.length = 0ULL;
    entry->replace.from_column = 0ULL;
    entry->replace.to_column = 0ULL;
    entry->replace.ready = 1;
    if (bytes < rest)
    {
        entry->replace.to_line = entry->replace.from_line + 1ULL;
        return;
    }
    const char *const before =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = args->text, .cap = entry->at - 1u, .byte = '\n');
    // the end of the line before lies inside the text, before the line
    const size_t start = (before != NULL) ? ((size_t)(before - args->text) + 1u) : 0u;
    entry->replace.from_line -= 1ULL;
    entry->replace.from_column = game_inspector_units(args->text + start, (entry->at - 1u) - start);
    entry->replace.to_column = game_inspector_units(line, bytes);
}

static int game_shape_placed(const GameShapeCfg *args)
{
    GameShapeEntry entry = shape_entry(args);
    return (args->line != 0u) && shape_sent(args->key, &entry, shape_place_read, args->drag);
}

static int game_shape_added(const GameShapeCfg *args)
{
    GameShapeEntry entry = shape_entry(args);
    return (args->line != 0u) && shape_sent(args->key, &entry, shape_add_read, VIEW_DRAG_NONE);
}

static int game_shape_cut(const GameShapeCfg *args)
{
    GameShapeEntry entry = shape_entry(args);
    return (args->line != 0u) && shape_sent(args->key, &entry, shape_cut_read, VIEW_DRAG_NONE);
}

// The model of the grid and the snaps (game_editor.h). The state is one static record, as that of the tools
// (game_editor.c). A turn goes counterclockwise and y goes down, as there

// the degrees of a radian
#define SNAP_DEGREES (180.0 / ARITH_PI)

// the bytes of the name of a command, with the 0 at the end
#define SNAP_NAME_BYTES 48u

// the bounds of a value of the grid
typedef struct
{
    double least;
    double most;
} SnapBound;

// The bounds of the values, in their order. A size of 0 is no grid, and thus the least size is an eighth of a pixel
static const SnapBound s_bounds[R2D_SNAP_VALUES] = {
    {0.125, 32767.0}, {0.125, 32767.0}, {0.125, 32767.0},    {0.125, 32767.0},    {0.01, 360.0},
    {0.0001, 1000.0}, {0.0, 1.0},       {-32767.0, 32767.0}, {-32767.0, 32767.0}, {-360.0, 360.0}};

// the commands, in the order of game_editor.h
static const char *const s_snap_commands[R2D_SNAP_COMMANDS] = {"grid-and-snap-settings",
                                                               "toggle-snapping",
                                                               "push-to-grid",
                                                               "align-to-grid",
                                                               "increase-grid-size",
                                                               "decrease-grid-size",
                                                               "move-grid-to-handle-position",
                                                               "move-grid-to-active-object-position",
                                                               "align-grid-to-handle-rotation",
                                                               "align-grid-to-active-object-rotation",
                                                               "reset-grid-to-world",
                                                               "apply-last-custom-grid"};

// the state: the switches and the values, the last custom place and turn, and whether the grid has the size of the game
typedef struct
{
    R2dSceneSnap snap;
    double custom[3];
    int begun;
} GameSnap;

static GameSnap s_snap = {.snap = {.on = {1, 0, 0, 0, 0, 0},
                                   .value = {R2D_SNAP_GRID, R2D_SNAP_GRID, R2D_SNAP_GRID / 2.0, R2D_SNAP_GRID / 2.0,
                                             15.0, 0.25, 0.25, 0.0, 0.0, 0.0}}};

void r2d_scene_snap_read(const R2dSceneSnapCfg *args)
{
    *args->snap_out = s_snap.snap;
}

void r2d_scene_snap_switched(const R2dSceneSnapCfg *args)
{
    if (args->at < R2D_SNAP_SWITCHES)
    {
        s_snap.snap.on[args->at] = !s_snap.snap.on[args->at];
    }
}

// the place and the turn of the grid kept as the last custom ones, where they are not those of the room
static void snap_kept(void)
{
    const double *const value = s_snap.snap.value;
    const int custom = (arith_abs(value[R2D_SNAP_PLACE_X]) > 0.0) || (arith_abs(value[R2D_SNAP_PLACE_Y]) > 0.0) ||
                       (arith_abs(value[R2D_SNAP_TURN]) > 0.0);
    if (custom)
    {
        s_snap.custom[0] = value[R2D_SNAP_PLACE_X];
        s_snap.custom[1] = value[R2D_SNAP_PLACE_Y];
        s_snap.custom[2] = value[R2D_SNAP_TURN];
        s_snap.snap.custom = 1;
    }
}

void r2d_scene_snap_valued(const R2dSceneSnapCfg *args)
{
    if (args->at >= R2D_SNAP_VALUES)
    {
        return;
    }
    const double value = arith_clamp(args->value, s_bounds[args->at].least, s_bounds[args->at].most);
    s_snap.snap.value[args->at] = value;
    // each size on x has its size on y after it
    if ((args->both != 0) && ((args->at == R2D_SNAP_GRID_X) || (args->at == R2D_SNAP_STEP_X)))
    {
        s_snap.snap.value[args->at + 1u] = value;
    }
    snap_kept();
}

static void game_snap_cleared(const GameSnapCfg *args)
{
    (void)args;
    s_snap.begun = 0;
    game_snap_world(args);
    s_snap.snap.custom = 0;
}

static void game_snap_begun(const GameSnapCfg *args)
{
    if (s_snap.begun)
    {
        return;
    }
    s_snap.begun = 1;
    const Reddo2dPlay *const play = &args->runner->play;
    const int mapped = (play->game.count.maps != 0u) && (play->maps[0].tile_width != 0u);
    s_snap.snap.value[R2D_SNAP_GRID_X] = mapped ? (double)play->maps[0].tile_width : R2D_SNAP_GRID;
    s_snap.snap.value[R2D_SNAP_GRID_Y] = mapped ? (double)play->maps[0].tile_height : R2D_SNAP_GRID;
    s_snap.snap.value[R2D_SNAP_STEP_X] = s_snap.snap.value[R2D_SNAP_GRID_X] / 2.0;
    s_snap.snap.value[R2D_SNAP_STEP_Y] = s_snap.snap.value[R2D_SNAP_GRID_Y] / 2.0;
}

static unsigned int game_snap_command(const GameSnapCfg *args)
{
    unsigned int at = 0u;
    while ((at < R2D_SNAP_COMMANDS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name,
                                                   .other = s_snap_commands[at], .cap = SNAP_NAME_BYTES))
    {
        at += 1u;
    }
    return at;
}

// `value` on the nearest multiple of `size`, which is above 0
static double snap_nearest(double value, double size)
{
    return arith_round(value / size) * size;
}

// the two axes of the grid as ways of one pixel into `axes`, the axis across first
static void snap_axes(double axes[2][2])
{
    const double turn = s_snap.snap.value[R2D_SNAP_TURN] / SNAP_DEGREES;
    axes[0][0] = arith_cos(turn);
    axes[0][1] = -arith_sin(turn);
    axes[1][0] = -axes[0][1];
    axes[1][1] = axes[0][0];
}

// the place `x`, `y` of the room along the axis `axis` of the grid, from the place of the grid
static double snap_along(const double axis[2], double x, double y)
{
    return ((x - s_snap.snap.value[R2D_SNAP_PLACE_X]) * axis[0]) +
           ((y - s_snap.snap.value[R2D_SNAP_PLACE_Y]) * axis[1]);
}

static void game_snap_pushed(const GameSnapCfg *args)
{
    double axes[2][2];
    snap_axes(axes);
    args->way[0] = 0.0;
    args->way[1] = 0.0;
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const double along = snap_along(axes[axis], args->from[0], args->from[1]);
        const double moved = (((args->parts >> axis) & 1u) != 0u)
                                 ? (snap_nearest(along, s_snap.snap.value[R2D_SNAP_GRID_X + axis]) - along)
                                 : 0.0;
        args->way[0] += moved * axes[axis][0];
        args->way[1] += moved * axes[axis][1];
    }
}

// The way of a drag along one axis, `direction`, put on the lines of the grid that the axis crosses the most straight.
// The gizmo thus stays on its axis
static void snap_gridded(const GameSnapCfg *args, const double direction[2])
{
    double axes[2][2];
    snap_axes(axes);
    const double across = (direction[0] * axes[0][0]) + (direction[1] * axes[0][1]);
    const double down = (direction[0] * axes[1][0]) + (direction[1] * axes[1][1]);
    const unsigned int axis = (arith_abs(across) >= arith_abs(down)) ? 0u : 1u;
    const double along = snap_along(axes[axis], args->from[0] + args->way[0], args->from[1] + args->way[1]);
    const double rest = snap_nearest(along, s_snap.snap.value[R2D_SNAP_GRID_X + axis]) - along;
    // the greater of the two shares of a way of one pixel is 0.7 or more, and thus never 0
    const double length = rest / ((axis == 0u) ? across : down);
    args->way[0] += length * direction[0];
    args->way[1] += length * direction[1];
}

static int game_snap_moved(const GameSnapCfg *args)
{
    const int gridded = s_snap.snap.on[R2D_SNAP_GRIDDED] && args->aligned && !args->stepped;
    const int stepped = args->stepped || s_snap.snap.on[R2D_SNAP_STEPPED] || s_snap.snap.on[R2D_SNAP_GRIDDED];
    const double axes[2][2] = {{args->axis[0], args->axis[1]}, {-args->axis[1], args->axis[0]}};
    if (gridded && (args->parts == 3u))
    {
        const double place[2] = {args->from[0] + args->way[0], args->from[1] + args->way[1]};
        double rest[2];
        GameSnapCfg pushed = *args;
        pushed.from = place;
        pushed.way = rest;
        game_snap_pushed(&pushed);
        args->way[0] += rest[0];
        args->way[1] += rest[1];
        return 1;
    }
    if (gridded)
    {
        snap_gridded(args, axes[((args->parts & 1u) != 0u) ? 0u : 1u]);
        return 1;
    }
    if (!stepped)
    {
        return 0;
    }
    double way[2] = {0.0, 0.0};
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const double along = (args->way[0] * axes[axis][0]) + (args->way[1] * axes[axis][1]);
        const double length =
            (((args->parts >> axis) & 1u) != 0u) ? snap_nearest(along, s_snap.snap.value[R2D_SNAP_STEP_X + axis]) : 0.0;
        way[0] += length * axes[axis][0];
        way[1] += length * axes[axis][1];
    }
    args->way[0] = way[0];
    args->way[1] = way[1];
    return 1;
}

static double game_snap_turn(const GameSnapCfg *args)
{
    const int on = args->stepped || s_snap.snap.on[R2D_SNAP_TURNED];
    return on ? snap_nearest(args->amount, s_snap.snap.value[R2D_SNAP_ANGLE]) : args->amount;
}

static double game_snap_scale(const GameSnapCfg *args)
{
    const int on = args->stepped || s_snap.snap.on[R2D_SNAP_SCALED];
    return on ? snap_nearest(args->amount, s_snap.snap.value[R2D_SNAP_SCALE]) : args->amount;
}

static void game_snap_carried(const GameSnapCfg *args)
{
    if (args->parts != 0u)
    {
        s_snap.snap.value[R2D_SNAP_PLACE_X] = args->from[0];
        s_snap.snap.value[R2D_SNAP_PLACE_Y] = args->from[1];
    }
    else
    {
        s_snap.snap.value[R2D_SNAP_TURN] = args->amount;
    }
    snap_kept();
}

static void game_snap_world(const GameSnapCfg *args)
{
    (void)args;
    s_snap.snap.value[R2D_SNAP_PLACE_X] = 0.0;
    s_snap.snap.value[R2D_SNAP_PLACE_Y] = 0.0;
    s_snap.snap.value[R2D_SNAP_TURN] = 0.0;
}

static void game_snap_custom(const GameSnapCfg *args)
{
    (void)args;
    if (s_snap.snap.custom)
    {
        s_snap.snap.value[R2D_SNAP_PLACE_X] = s_snap.custom[0];
        s_snap.snap.value[R2D_SNAP_PLACE_Y] = s_snap.custom[1];
        s_snap.snap.value[R2D_SNAP_TURN] = s_snap.custom[2];
    }
}

// The state of the Scene as a text (game_editor.h). The lines go through the grammar of the statements of
// a game (includes/reddo/reddo2d/statement.h). The read counts the lines of the rows first. It then takes one temporary
// cell at that count, as the tree takes the states of its rows (game_editor.c)

// the first words of the lines
#define STATE_TOOL "tool"
#define STATE_CAMERA "camera"
#define STATE_SNAP "snap"
#define STATE_OPTIONS "options"
#define STATE_EYES "eyes"
#define STATE_ROW "row"

// the bytes of a line of a row: its word, its states and its identity, each with a blank or a line end after it
#define STATE_ROW_BYTES 32ULL

// the bytes of the other lines together, whose numbers are 35 at most
#define STATE_HEAD_BYTES 2048ULL

// the hex digits of an identity of 64 bits at most
#define STATE_DIGITS 16u

static unsigned long long game_state_room(const R2dSceneStateCfg *args)
{
    (void)args;
    return STATE_HEAD_BYTES +
           ((unsigned long long)EMBED_CALL(r2d_game_tree.states, R2dGameTreeCfg, .at = 0u) * STATE_ROW_BYTES);
}

// a blank and the number `value` onto `out`
static void state_put(VerbaLinea *out, double value)
{
    mmgr_line_put(out, " ");
    statement_value_put(out, value);
}

// the line of Grid and Snap onto `out`: its switches but that of the panel, and its values
static void state_snap_put(VerbaLinea *out)
{
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    mmgr_line_put(out, STATE_SNAP);
    for (unsigned int at = 0u; at < R2D_SNAP_OPEN; at += 1u)
    {
        state_put(out, (double)snap.on[at]);
    }
    for (unsigned int at = 0u; at < R2D_SNAP_VALUES; at += 1u)
    {
        state_put(out, snap.value[at]);
    }
    mmgr_line_put(out, "\n");
}

static void game_state_written(const R2dSceneStateCfg *args)
{
    VerbaLinea *const out = args->out;
    mmgr_line_put(out, STATE_TOOL);
    state_put(out, (double)EMBED_CALL(r2d_scene_tool.picked, R2dSceneToolCfg, .tool = 0u));
    state_put(out, (double)EMBED_CALL(r2d_scene_tool.centered, R2dSceneToolCfg, .tool = 0u));
    state_put(out, (double)EMBED_CALL(r2d_scene_tool.global, R2dSceneToolCfg, .tool = 0u));
    mmgr_line_put(out, "\n");
    long long x = 0LL;
    long long y = 0LL;
    int zoom = 0;
    if (game_camera_place(&(GameCameraCfg){.x_out = &x, .y_out = &y, .zoom_out = &zoom}))
    {
        // a place of a room in 16.16 has 32 bits, which a double holds
        mmgr_line_put(out, STATE_CAMERA);
        state_put(out, (double)x);
        state_put(out, (double)y);
        state_put(out, (double)zoom);
        mmgr_line_put(out, "\n");
    }
    state_snap_put(out);
    mmgr_line_put(out, STATE_OPTIONS);
    for (unsigned int at = 0u; at < R2D_OPTIONS; at += 1u)
    {
        state_put(out, (double)EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = at));
    }
    mmgr_line_put(out, "\n");
    R2dGameTreeEyes eyes;
    EMBED_CALL(r2d_game_tree.eyes, R2dGameTreeCfg, .eyes_out = &eyes);
    mmgr_line_put(out, STATE_EYES);
    state_put(out, (double)eyes.opened);
    mmgr_line_put(out, "\n");
    R2dGameTreeState state;
    for (unsigned int row = 0u; EMBED_CALL(r2d_game_tree.state, R2dGameTreeCfg, .at = row, .state_out = &state) != 0;
         row += 1u)
    {
        if (state.bits != 0u)
        {
            mmgr_line_put(out, STATE_ROW " ");
            mmgr_line_decimal(out, state.bits, 1u);
            mmgr_line_put(out, " ");
            mmgr_line_hex(out, state.id, 1u);
            mmgr_line_put(out, "\n");
        }
    }
}

// The `count` numbers after the first word of `words` into `value`. 1, or 0 where the line has another count or a word
// that is no number
static int state_numbers(const StatementWord *words, unsigned int words_count, double *value, unsigned int count)
{
    int reads = words_count == (count + 1u);
    for (unsigned int at = 0u; reads && (at < count); at += 1u)
    {
        reads = statement_number(words[at + 1u], &value[at]) == REDDO2D_READ;
    }
    return reads;
}

// the switches and the values of Grid and Snap put back
static void state_snap_read(const double *value)
{
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    for (unsigned int at = 0u; at < R2D_SNAP_OPEN; at += 1u)
    {
        if ((value[at] > 0.0) != (snap.on[at] != 0))
        {
            EMBED_CALL(r2d_scene_snap.switched, R2dSceneSnapCfg, .at = at);
        }
    }
    for (unsigned int at = 0u; at < R2D_SNAP_VALUES; at += 1u)
    {
        EMBED_CALL(r2d_scene_snap.valued, R2dSceneSnapCfg, .at = at, .value = value[R2D_SNAP_OPEN + at]);
    }
}

// the tool, and Center and Global, put back
static void state_tool_read(const double *value)
{
    if ((value[0] >= 0.0) && (value[0] < (double)R2D_SCENE_TOOLS))
    {
        // the number is one of the six tools, as tested
        EMBED_CALL(r2d_scene_tool.used, R2dSceneToolCfg, .tool = (unsigned int)value[0]);
    }
    if ((value[1] > 0.0) != (EMBED_CALL(r2d_scene_tool.centered, R2dSceneToolCfg, .tool = 0u) != 0))
    {
        EMBED_CALL(r2d_scene_tool.centering, R2dSceneToolCfg, .tool = 0u);
    }
    if ((value[2] > 0.0) != (EMBED_CALL(r2d_scene_tool.global, R2dSceneToolCfg, .tool = 0u) != 0))
    {
        EMBED_CALL(r2d_scene_tool.globalizing, R2dSceneToolCfg, .tool = 0u);
    }
}

// A line of the state that is no row, put back. A line of another word or of other numbers changes nothing
static void state_line_read(StatementLine line)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    double value[R2D_SNAP_OPEN + R2D_SNAP_VALUES] = {0.0};
    if ((statement_words_split(line.text, line.length, words, &count) != REDDO2D_READ) || (count == 0u))
    {
        return;
    }
    if (statement_word_is(words[0], STATE_TOOL) && state_numbers(words, count, value, 3u))
    {
        state_tool_read(value);
    }
    else if (statement_word_is(words[0], STATE_CAMERA) && state_numbers(words, count, value, 3u))
    {
        game_camera_placed(&(GameCameraCfg){.place = value});
    }
    else if (statement_word_is(words[0], STATE_SNAP) &&
             state_numbers(words, count, value, R2D_SNAP_OPEN + R2D_SNAP_VALUES))
    {
        state_snap_read(value);
    }
    else if (statement_word_is(words[0], STATE_OPTIONS) && (count <= (R2D_OPTIONS + 1u)) &&
             state_numbers(words, count, value, count - 1u))
    {
        // a line with fewer numbers leaves each switch past them as it is
        for (unsigned int at = 0u; at < (count - 1u); at += 1u)
        {
            if ((value[at] > 0.0) != (EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = at) != 0))
            {
                game_options_switched(&(R2dSceneOptionsCfg){.at = at});
            }
        }
    }
    else if (statement_word_is(words[0], STATE_EYES) && state_numbers(words, count, value, 1u))
    {
        R2dGameTreeEyes eyes;
        EMBED_CALL(r2d_game_tree.eyes, R2dGameTreeCfg, .eyes_out = &eyes);
        if ((value[0] > 0.0) != (eyes.opened != 0u))
        {
            EMBED_CALL(r2d_game_tree.opened, R2dGameTreeCfg, .at = 0u);
        }
    }
}

// The line of a row into `state`. 1, or 0 where its states or its identity do not read
static int state_row_read(StatementLine line, R2dGameTreeState *state)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    double bits = 0.0;
    if ((statement_words_split(line.text, line.length, words, &count) != REDDO2D_READ) || (count != 3u) ||
        (statement_number(words[1], &bits) != REDDO2D_READ) || (bits < 0.0) ||
        (bits > (double)R2D_GAME_TREE_STATE_BITS) || (words[2].length > STATE_DIGITS))
    {
        return 0;
    }
    unsigned long long end = 0ULL;
    // the number of the states is a few bits, as tested
    *state = (R2dGameTreeState){.id = EMBED_CALL(text_at_size.hex, TextAtSizeCfg, .text = words[2].text, .at = 0ULL,
                                                 .size = words[2].length, .end = &end),
                                .bits = (unsigned int)bits};
    return end == words[2].length;
}

static void game_state_read(const R2dSceneStateCfg *args)
{
    unsigned int rows = 0u;
    for (unsigned int at = 0u; at < args->length;)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        at = line.next;
        if (statement_begins(line, STATE_ROW))
        {
            rows += 1u;
        }
        else
        {
            state_line_read(line);
        }
    }
    R2dGameTreeState *const states =
        (rows != 0u)
            ? g_platform_guard->temporary_buf_alloc((size_t)rows * sizeof(R2dGameTreeState), g_game_editor_owner)
            : NULL;
    if (states == NULL)
    {
        return;
    }
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < args->length;)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        at = line.next;
        count += (statement_begins(line, STATE_ROW) && state_row_read(line, &states[count])) ? 1u : 0u;
    }
    EMBED_CALL(r2d_game_tree.stated, R2dGameTreeCfg, .states = states, .count = count);
    g_platform_guard->buf_release(states, g_game_editor_owner);
}

// The texts of the files of a game in the game editor (game_editor.h). The key of a view starts with the
// head of a key. Then comes the path of its file from the top of the tree, as view_files.c makes it. The top of the
// tree comes from the whole path of the game and the key of its view.
//
// The serials have the shape of the tables of the play. There is one for each atlas, one for each map, and one for
// each tileset of each map. A view that is not open gives the serial 0

// The serial of the view of each text file of a play. These are each atlas, each map, each tileset of each map, and
// the file of a refusal
typedef struct
{
    unsigned long long atlases[REDDO2D_MAPS];
    unsigned long long maps[REDDO2D_MAPS];
    unsigned long long tilesets[REDDO2D_MAPS][REDDO2D_MAP_TILESETS];
    unsigned long long refused;
} GameTextsSerials;

// The texts of the editor: the top of the tree and whether the editor found it. Then the serials of the last read, and
// the path of its refusal, empty where the play runs
typedef struct
{
    char root[PATH_MAX_LEN];
    unsigned int rooted;
    GameTextsSerials kept;
    char refused[PATH_MAX_LEN];
} GameTexts;

static GameTexts s_texts = {.rooted = 0u};

// the bytes that part the folders of a path
static const char s_separators[] = "/\\";

static void game_texts_begun(const GameTextsCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_texts.kept, .val = 0, .bytes = sizeof(s_texts.kept));
    s_texts.refused[0] = '\0';
    s_texts.rooted = 0u;
    char full[PATH_MAX_LEN];
    const size_t head = sizeof(VIEW_KEY_HEAD) - 1u;
    const size_t key_bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->key, .cap = GAME_TEXTS_KEY_BYTES);
    if ((key_bytes <= head) || !EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx,
                                           .path = args->path, .full = full, .capacity = sizeof(full)))
    {
        return;
    }
    const char *const relative = args->key + head;
    const size_t relative_bytes = key_bytes - head;
    const size_t full_bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = full, .cap = sizeof(full));
    if (full_bytes <= relative_bytes + 1u)
    {
        return;
    }
    // the top ends at the separator before the path of the game from the top
    const size_t top = full_bytes - relative_bytes - 1u;
    // Explicit cast reads the byte before the path of the game as the unsigned byte that chr seeks
    const int parted =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = s_separators, .cap = 2u, .byte = (uint8_t)full[top]) != NULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_texts.root, .src = full, .bytes = top);
    s_texts.root[top] = '\0';
    char found[PATH_MAX_LEN];
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .path = full, .root = s_texts.root, .relative_out = found);
    s_texts.rooted =
        (parted && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = found, .other = relative, .cap = sizeof(found))) ? 1u
                                                                                                                  : 0u;
}

static int game_texts_key(const GameTextsCfg *args)
{
    char full[PATH_MAX_LEN];
    if ((s_texts.rooted == 0u) || !EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx,
                                              .path = args->path, .full = full, .capacity = sizeof(full)))
    {
        return 0;
    }
    char relative[PATH_MAX_LEN];
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .path = full, .root = s_texts.root, .relative_out = relative);
    VerbaLinea key = mmgr_line_over(args->key_out, GAME_TEXTS_KEY_BYTES);
    mmgr_line_put(&key, VIEW_KEY_HEAD);
    mmgr_line_put(&key, relative);
    return mmgr_line_finish(&key) != 0u;
}

static int game_texts_opened(const GameTextsCfg *args)
{
    DocumentMarks marks;
    if (!EMBED_CALL(game_texts_key, GameTextsCfg, .path = args->path, .key_out = args->key_out))
    {
        return 0;
    }
    if (document_marks(args->key_out, &marks))
    {
        return 1;
    }
    const size_t head = sizeof(VIEW_KEY_HEAD) - 1u;
    const int shown = editor_view_displayed();
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    const int opened = view_file_open(s_texts.root, args->key_out + head, GAME_TEXTS_VIEW_ROWS, GAME_TEXTS_VIEW_COLUMNS,
                                      NULL, &err_msg);
    if (shown >= 0)
    {
        // the place of a view on display is not negative, as checked
        view_show(&(ViewAtCfg){.at = (unsigned int)shown});
    }
    return opened >= 0;
}

static int game_texts_each(const char *path, void (*each)(const EachTextLengthCfg *args), void *context)
{
    char key[GAME_TEXTS_KEY_BYTES];
    return EMBED_CALL(game_texts_key, GameTextsCfg, .path = path, .key_out = key) &&
           EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = each, .context = context);
}

// the serial of the view of the file at the whole path `path`, 0 where no view of it is open
static unsigned long long texts_serial(const char *path)
{
    char key[GAME_TEXTS_KEY_BYTES];
    DocumentMarks marks;
    return (EMBED_CALL(game_texts_key, GameTextsCfg, .path = path, .key_out = key) && document_marks(key, &marks))
               ? marks.serial
               : 0ULL;
}

// the serial of the view of the file `name` beside the file at the whole path `path`, 0 where no view of it is open
static unsigned long long texts_beside(const char *path, const char *name)
{
    char beside[REDDO2D_MAP_PATH_BYTES];
    return (EMBED_CALL(reddo2d_play.beside, Reddo2dPlayCfg, .path = path, .name = name, .path_out = beside) ==
            REDDO2D_READ)
               ? texts_serial(beside)
               : 0ULL;
}

// The serials of the views of the files of `play` into `serials`, in the order that the play reads them. A kept
// refusal gives the serial of the file of the refusal alone
static void texts_serials(const Reddo2dPlay *play, GameTextsSerials *serials)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = serials, .val = 0, .bytes = sizeof(*serials));
    if (s_texts.refused[0] != '\0')
    {
        serials->refused = texts_serial(s_texts.refused);
        return;
    }
    const Reddo2dGame *const game = &play->game;
    for (unsigned int file = 0u; file < game->count.atlases; file += 1u)
    {
        serials->atlases[file] = texts_beside(play->game_path, game->atlases[file].path);
    }
    for (unsigned int file = 0u; file < game->count.maps; file += 1u)
    {
        char map[REDDO2D_MAP_PATH_BYTES];
        if (EMBED_CALL(reddo2d_play.beside, Reddo2dPlayCfg, .path = play->game_path, .name = game->maps[file].path,
                       .path_out = map) != REDDO2D_READ)
        {
            continue;
        }
        serials->maps[file] = texts_serial(map);
        const Reddo2dMap *const read = &play->maps[file];
        for (unsigned int at = 0u; at < read->tilesets_count; at += 1u)
        {
            serials->tilesets[file][at] =
                (read->tilesets[at].source[0] != '\0') ? texts_beside(map, read->tilesets[at].source) : 0ULL;
        }
    }
}

static void game_texts_kept(const GameTextsCfg *args)
{
    s_texts.refused[0] = '\0';
    if (args->path != NULL)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_texts.refused, .src = args->path, .cap = PATH_MAX_LEN);
    }
    texts_serials(args->play_read, &s_texts.kept);
}

static int game_texts_changed(const GameTextsCfg *args)
{
    GameTextsSerials now;
    texts_serials(args->play_read, &now);
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = &now, .other = &s_texts.kept, .bytes = sizeof(now)) != 0;
}

// The tools of the Scene, their gizmos and their drags (game_editor.h). A drag works out the new values from
// those at the press, in doubles and in pixels of the room. The state is two static records: the tools with their drag,
// and the places of the group of that drag. They have the shape of the state of the camera (game_editor.c)

// The place of each top at the press of a drag kept. 1, or 0 where the selection has no group
static int game_tool_group_taken(const GameToolGroupCfg *args);
// The group moved from the pose `start` of the press to the values `value` of that pose. The tops go round the pose
// where `round` is 1. The lines go into the view `key` of `tool` as one write with its `drag`, or into the world while
// the game plays. 1 where the text or the world changed
static int game_tool_group_moved(const GameToolGroupCfg *args);

// the part of the size of a gizmo that a drag of the middle of Scale adds to the scale at each pixel
#define TOOL_SCALE_PIXEL 0.8

// the reach outside a corner of the box where a drag turns the instance, in reaches of a press
#define TOOL_CORNER 3

// The tools: the tool of the Scene, and whether Center and Global are on. Then the drag: its part, whether it wrote,
// and whether it moves a group. Then the place of the press, and the pose at the press. Then the place of the gizmo and
// the size of its axes. Last, the last angle of the pointer round it, and the turn since the press
typedef struct
{
    unsigned int tool;
    int center;
    int global;
    unsigned int grip;
    unsigned int written;
    int group;
    int pressed[2];
    GamePose start;
    int at[2];
    int size;
    double pointer;
    double turned;
} GameTool;

static GameTool s_tool = {.tool = R2D_SCENE_TOOL_MOVE};

// the keys of the tools, in their order
static const char *const s_tool_keys[R2D_SCENE_TOOLS] = {"Q", "W", "E", "R", "T", "Y"};

unsigned int r2d_scene_tool_picked(const R2dSceneToolCfg *args)
{
    (void)args;
    return s_tool.tool;
}

void r2d_scene_tool_used(const R2dSceneToolCfg *args)
{
    s_tool.tool = (args->tool < R2D_SCENE_TOOLS) ? args->tool : s_tool.tool;
}

int r2d_scene_tool_keyed(const R2dSceneToolCfg *args)
{
    for (unsigned int tool = 0u; tool < R2D_SCENE_TOOLS; tool += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = s_tool_keys[tool], .cap = 16u))
        {
            s_tool.tool = tool;
            return 1;
        }
    }
    return 0;
}

int r2d_scene_tool_centered(const R2dSceneToolCfg *args)
{
    (void)args;
    return s_tool.center;
}

void r2d_scene_tool_centering(const R2dSceneToolCfg *args)
{
    (void)args;
    s_tool.center = !s_tool.center;
}

int r2d_scene_tool_global(const R2dSceneToolCfg *args)
{
    (void)args;
    return s_tool.global;
}

void r2d_scene_tool_globalizing(const R2dSceneToolCfg *args)
{
    (void)args;
    s_tool.global = !s_tool.global;
}

// The pose of the gizmo of `args` into `pose_out`: that of the group, or that of the instance where the selection has
// no group. 1, or 0 where the game has no such instance
static int tool_pose(const GameToolCfg *args, GamePose *pose_out)
{
    return game_tool_group_pose(&(GameToolGroupCfg){.tool = args, .pose_out = pose_out}) ||
           game_pose_read(&(GamePoseCfg){
               .runner = args->runner, .index = args->index, .center = s_tool.center, .pose_out = pose_out});
}

static int game_tool_placed(const GameToolCfg *args)
{
    GamePose own;
    GamePose pose;
    if (!tool_pose(args, &pose) ||
        !game_pose_read(&(GamePoseCfg){.runner = args->runner, .index = args->index, .pose_out = &own}))
    {
        return 0;
    }
    *args->place_out = (GameToolPlace){
        .place = {own.place[0], own.place[1]}, .middle = {pose.middle[0], pose.middle[1]}, .angle = own.angle};
    return 1;
}

// the place `x`, `y` of the room on the frame into `out`
static void tool_framed(const GameToolCfg *args, double x, double y, int out[2])
{
    // a place of the room is far inside a long long in 16.16, as the pose of the instance holds it
    out[0] = game_lens_across(&args->lens, arith_round_whole(x * 65536.0));
    out[1] = game_lens_down(&args->lens, arith_round_whole(y * 65536.0));
}

// The end of an axis of `length` pixels along the turn of `pose` into `out`. The axis goes across, or up where `up`
// is 1. With `global` it goes along the room
static void tool_axis(const R2dSceneGizmo *gizmo, const GamePose *pose, int length, int up, int global, int out[2])
{
    double way[2] = {up ? 0.0 : 1.0, up ? -1.0 : 0.0};
    if (!global)
    {
        game_pose_turned(pose, way[0], way[1], way);
    }
    // an axis is a few hundred pixels long, far inside an int
    out[0] = gizmo->x + (int)arith_round_whole(way[0] * (double)length);
    out[1] = gizmo->y + (int)arith_round_whole(way[1] * (double)length);
}

// the corners of the box of `pose` on the frame into `gizmo`, where it has a box
static void tool_cornered(const GameToolCfg *args, const GamePose *pose, R2dSceneGizmo *gizmo)
{
    for (unsigned int corner = 0u; (gizmo->boxed != 0) && (corner < 4u); corner += 1u)
    {
        double place[2];
        game_pose_corner(pose, corner, place);
        tool_framed(args, place[0], place[1], gizmo->corner[corner]);
    }
}

static int game_tool_box(const GameToolCfg *args)
{
    *args->gizmo_out = (R2dSceneGizmo){.tool = s_tool.tool};
    GamePose pose;
    if (!game_pose_read(&(GamePoseCfg){.runner = args->runner, .index = args->index, .pose_out = &pose}))
    {
        return 0;
    }
    args->gizmo_out->boxed = pose.boxed;
    tool_cornered(args, &pose, args->gizmo_out);
    return 1;
}

static int game_tool_gizmo(const GameToolCfg *args)
{
    R2dSceneGizmo *const gizmo = args->gizmo_out;
    *gizmo = (R2dSceneGizmo){.tool = s_tool.tool, .grip = s_tool.grip};
    GamePose pose;
    if (!tool_pose(args, &pose))
    {
        return 0;
    }
    int middle[2];
    tool_framed(args, pose.middle[0], pose.middle[1], middle);
    gizmo->x = middle[0];
    gizmo->y = middle[1];
    const int whole = s_tool.tool == R2D_SCENE_TOOL_TRANSFORM;
    const int moves = whole || (s_tool.tool == R2D_SCENE_TOOL_MOVE);
    const int turns = whole || (s_tool.tool == R2D_SCENE_TOOL_ROTATE);
    const int scales = (whole && !s_tool.global) || (s_tool.tool == R2D_SCENE_TOOL_SCALE);
    // the parts of Transform stand past each other: its ring, then its axes, then the squares of its scale
    const int scaled = whole ? (args->size + (args->size / 4)) : args->size;
    tool_axis(gizmo, &pose, moves ? args->size : 0, 0, s_tool.global, gizmo->across);
    tool_axis(gizmo, &pose, moves ? args->size : 0, 1, s_tool.global, gizmo->up);
    tool_axis(gizmo, &pose, scales ? scaled : 0, 0, 0, gizmo->wider);
    tool_axis(gizmo, &pose, scales ? scaled : 0, 1, 0, gizmo->taller);
    gizmo->ring = turns ? (whole ? (args->size / 2) : args->size) : 0;
    gizmo->boxed = pose.boxed && (s_tool.tool == R2D_SCENE_TOOL_RECT);
    tool_cornered(args, &pose, gizmo);
    return 1;
}

// the distance from `x`, `y` to the line from `from` to `to`
static double tool_distance(int x, int y, const int from[2], const int to[2])
{
    const double across = (double)to[0] - from[0];
    const double down = (double)to[1] - from[1];
    const double length = (across * across) + (down * down);
    const double along = (((double)x - from[0]) * across) + (((double)y - from[1]) * down);
    const double kept = (length > 0.0) ? arith_clamp(along / length, 0.0, 1.0) : 0.0;
    return arith_hypot((double)x - (from[0] + (across * kept)), (double)y - (from[1] + (down * kept)));
}

// The part of the box of `gizmo` at `x`, `y`. A corner comes before an edge, and an edge before the inside. A place
// just outside a corner turns the instance
static unsigned int tool_box_grip(const R2dSceneGizmo *gizmo, int x, int y)
{
    static const unsigned int s_corners[4] = {0u, 2u, 8u, 6u};
    static const unsigned int s_edges[4] = {1u, 5u, 7u, 3u};
    int near = 0;
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        const double away = tool_distance(x, y, gizmo->corner[corner], gizmo->corner[corner]);
        if (away <= R2D_GAME_EDITOR_GRIP)
        {
            return R2D_SCENE_GRIP_BOX + s_corners[corner];
        }
        near = near || (away <= (R2D_GAME_EDITOR_GRIP * TOOL_CORNER));
    }
    int left = 0;
    int right = 0;
    for (unsigned int edge = 0u; edge < 4u; edge += 1u)
    {
        const int *const from = gizmo->corner[edge];
        const int *const to = gizmo->corner[(edge + 1u) % 4u];
        if (tool_distance(x, y, from, to) <= (R2D_GAME_EDITOR_GRIP / 2))
        {
            return R2D_SCENE_GRIP_BOX + s_edges[edge];
        }
        // the places of the frame stay inside R2D_GAME_EDITOR_FAR, and a product of two fits a long long
        const long long side = (((long long)to[0] - from[0]) * ((long long)y - from[1])) -
                               (((long long)to[1] - from[1]) * ((long long)x - from[0]));
        left = left || (side < 0LL);
        right = right || (side > 0LL);
    }
    return !(left && right) ? R2D_SCENE_GRIP_MIDDLE : (near ? R2D_SCENE_GRIP_TURN : R2D_SCENE_GRIP_NONE);
}

static unsigned int game_tool_grip(const GameToolCfg *args)
{
    R2dSceneGizmo gizmo;
    GameToolCfg read = *args;
    read.gizmo_out = &gizmo;
    if ((s_tool.tool == R2D_SCENE_TOOL_VIEW) || !game_tool_gizmo(&read))
    {
        return R2D_SCENE_GRIP_NONE;
    }
    if (gizmo.boxed != 0)
    {
        return tool_box_grip(&gizmo, args->x, args->y);
    }
    const int middle[2] = {gizmo.x, gizmo.y};
    const double away = tool_distance(args->x, args->y, middle, middle);
    if ((away <= R2D_GAME_EDITOR_GRIP) && (s_tool.tool != R2D_SCENE_TOOL_ROTATE))
    {
        return (s_tool.tool == R2D_SCENE_TOOL_SCALE) ? R2D_SCENE_GRIP_SCALE : R2D_SCENE_GRIP_PLANE;
    }
    const int half = R2D_GAME_EDITOR_GRIP / 2;
    const int alone = s_tool.tool == R2D_SCENE_TOOL_SCALE;
    // an axis of no length is the middle, and only its end takes a press for the scale of Transform
    const struct
    {
        const int *from;
        const int *to;
        int reach;
        unsigned int grip;
    } parts[] = {{gizmo.wider, gizmo.wider, R2D_GAME_EDITOR_GRIP, R2D_SCENE_GRIP_WIDER},
                 {gizmo.taller, gizmo.taller, R2D_GAME_EDITOR_GRIP, R2D_SCENE_GRIP_TALLER},
                 {gizmo.across, gizmo.across, R2D_GAME_EDITOR_GRIP, R2D_SCENE_GRIP_ACROSS},
                 {gizmo.up, gizmo.up, R2D_GAME_EDITOR_GRIP, R2D_SCENE_GRIP_UP},
                 {alone ? middle : gizmo.across, alone ? gizmo.wider : middle, half,
                  alone ? R2D_SCENE_GRIP_WIDER : R2D_SCENE_GRIP_ACROSS},
                 {alone ? middle : gizmo.up, alone ? gizmo.taller : middle, half,
                  alone ? R2D_SCENE_GRIP_TALLER : R2D_SCENE_GRIP_UP}};
    for (unsigned int part = 0u; part < (unsigned int)(sizeof(parts) / sizeof(parts[0])); part += 1u)
    {
        const int drawn = (parts[part].to[0] != middle[0]) || (parts[part].to[1] != middle[1]) ||
                          (parts[part].from[0] != middle[0]) || (parts[part].from[1] != middle[1]);
        if (drawn && (tool_distance(args->x, args->y, parts[part].from, parts[part].to) <= parts[part].reach))
        {
            return parts[part].grip;
        }
    }
    const int ringed = (gizmo.ring != 0) && (arith_abs(away - (double)gizmo.ring) <= half);
    return ringed ? R2D_SCENE_GRIP_TURN : R2D_SCENE_GRIP_NONE;
}

// the angle of the place `x`, `y` of the frame round the place of the gizmo, in degrees, counterclockwise
static double tool_pointer(int x, int y)
{
    return arith_atan2((double)s_tool.at[1] - y, (double)x - s_tool.at[0]) * GAME_POSE_DEGREES;
}

static void game_tool_taken(const GameToolCfg *args)
{
    R2dSceneGizmo gizmo;
    GameToolCfg read = *args;
    read.gizmo_out = &gizmo;
    GamePose start;
    if ((args->grip == R2D_SCENE_GRIP_NONE) || !game_tool_gizmo(&read) || !tool_pose(args, &start))
    {
        return;
    }
    s_tool.grip = args->grip;
    s_tool.written = 0u;
    s_tool.pressed[0] = args->x;
    s_tool.pressed[1] = args->y;
    s_tool.start = start;
    s_tool.group = game_tool_group_taken(&(GameToolGroupCfg){.tool = args});
    s_tool.at[0] = gizmo.x;
    s_tool.at[1] = gizmo.y;
    s_tool.size = (args->size > 0) ? args->size : 1;
    s_tool.pointer = tool_pointer(args->x, args->y);
    s_tool.turned = 0.0;
}

// `angle` in degrees inside a half turn on each side
static double tool_angle(double angle)
{
    return angle - (2.0 * GAME_POSE_HALF * arith_ceil((angle - GAME_POSE_HALF) / (2.0 * GAME_POSE_HALF)));
}

// the pixels `pixels` of the frame as a way of the room, with its part of a pixel
static double tool_way(const GameToolCfg *args, double pixels)
{
    // a drag is a few thousand pixels, far inside a long long
    return (double)game_lens_way(&args->lens, arith_round_whole(pixels)) / 65536.0;
}

// The instance moved by the drag to `value`: along one axis by whole pixels, or freely by whole pixels across and down.
// A snap takes the way with its parts of a pixel, and puts it on the grid or on the increments
static unsigned int tool_moved(const GameToolCfg *args, double value[GAME_TOOL_VALUES])
{
    const GamePose *const start = &s_tool.start;
    const int x = args->x - s_tool.pressed[0];
    const int y = args->y - s_tool.pressed[1];
    const int axis = (s_tool.grip == R2D_SCENE_GRIP_ACROSS) || (s_tool.grip == R2D_SCENE_GRIP_UP);
    // a drag is a few thousand pixels of the room, and a double holds each of them whole
    double way[2] = {(double)game_lens_whole(&args->lens, x), (double)game_lens_whole(&args->lens, y)};
    double snapped[2] = {tool_way(args, x), tool_way(args, y)};
    if (axis)
    {
        const int up = s_tool.grip == R2D_SCENE_GRIP_UP;
        double along[2] = {up ? 0.0 : 1.0, up ? -1.0 : 0.0};
        if (!s_tool.global)
        {
            game_pose_turned(start, along[0], along[1], along);
        }
        // the pixels of the frame along the axis are far inside a long long
        const double pixels = ((double)x * along[0]) + ((double)y * along[1]);
        const double whole = (double)game_lens_whole(&args->lens, arith_round_whole(pixels));
        way[0] = along[0] * whole;
        way[1] = along[1] * whole;
        snapped[0] = along[0] * tool_way(args, pixels);
        snapped[1] = along[1] * tool_way(args, pixels);
    }
    const double across[2] = {s_tool.global ? 1.0 : start->cosine, s_tool.global ? 0.0 : -start->sine};
    const int turned = arith_abs(start->angle) > 0.0;
    if (game_snap_moved(&(GameSnapCfg){.from = start->middle,
                                       .axis = across,
                                       .way = snapped,
                                       .parts = axis ? ((s_tool.grip == R2D_SCENE_GRIP_UP) ? 2u : 1u) : 3u,
                                       .aligned = s_tool.global || !turned,
                                       .stepped = args->stepped}))
    {
        way[0] = snapped[0];
        way[1] = snapped[1];
    }
    value[GAME_TOOL_X] = start->place[0] + way[0];
    value[GAME_TOOL_Y] = start->place[1] + way[1];
    return (1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y);
}

// The instance turned round the middle of the gizmo to `value`, by the way of the pointer round it
static unsigned int tool_spun(const GameToolCfg *args, double value[GAME_TOOL_VALUES])
{
    const GamePose *const start = &s_tool.start;
    const double pointer = tool_pointer(args->x, args->y);
    s_tool.turned += tool_angle(pointer - s_tool.pointer);
    s_tool.pointer = pointer;
    const double turned_by = game_snap_turn(&(GameSnapCfg){.amount = s_tool.turned, .stepped = args->stepped});
    const double angle = arith_round(tool_angle(start->angle + turned_by) * 100.0) / 100.0;
    value[GAME_TOOL_ANGLE] = angle;
    const double turn = (angle - start->angle) / GAME_POSE_DEGREES;
    const GamePose turned = {.cosine = arith_cos(turn), .sine = arith_sin(turn)};
    double way[2];
    game_pose_turned(&turned, start->place[0] - start->middle[0], start->place[1] - start->middle[1], way);
    value[GAME_TOOL_X] = start->middle[0] + way[0];
    value[GAME_TOOL_Y] = start->middle[1] + way[1];
    const unsigned int places = s_tool.center ? ((1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y)) : 0u;
    return places | (1u << GAME_TOOL_ANGLE);
}

// The scales of the instance times `wide` and `tall` from the middle of the gizmo to `value`
static unsigned int tool_scaled(double wide, double tall, double value[GAME_TOOL_VALUES])
{
    const GamePose *const start = &s_tool.start;
    double way[2];
    game_pose_in(start, start->place[0] - start->middle[0], start->place[1] - start->middle[1], way);
    game_pose_skewed(start, way[0] * wide, way[1] * tall, way);
    value[GAME_TOOL_X] = start->middle[0] + way[0];
    value[GAME_TOOL_Y] = start->middle[1] + way[1];
    value[GAME_TOOL_XSCALE] = start->scale[0] * wide;
    value[GAME_TOOL_YSCALE] = start->scale[1] * tall;
    const unsigned int places = s_tool.center ? ((1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y)) : 0u;
    return places | ((s_tool.grip != R2D_SCENE_GRIP_TALLER) ? (1u << GAME_TOOL_XSCALE) : 0u) |
           ((s_tool.grip != R2D_SCENE_GRIP_WIDER) ? (1u << GAME_TOOL_YSCALE) : 0u);
}

// the factor `factor` of a drag of Scale on its increments, where they are on
static double tool_factor(const GameToolCfg *args, double factor)
{
    return game_snap_scale(&(GameSnapCfg){.amount = factor, .stepped = args->stepped});
}

// The scales by the drag of a part of Scale. A drag of an axis by its length doubles the scale
static unsigned int tool_stretched(const GameToolCfg *args, double value[GAME_TOOL_VALUES])
{
    const double x = (double)args->x - s_tool.pressed[0];
    const double y = (double)args->y - s_tool.pressed[1];
    const double size = (double)s_tool.size;
    if (s_tool.grip == R2D_SCENE_GRIP_SCALE)
    {
        const double both = tool_factor(args, 1.0 + (((x - y) * TOOL_SCALE_PIXEL) / size));
        return tool_scaled(both, both, value);
    }
    double own[2];
    game_pose_back(&s_tool.start, x, y, own);
    return (s_tool.grip == R2D_SCENE_GRIP_WIDER) ? tool_scaled(tool_factor(args, 1.0 + (own[0] / size)), 1.0, value)
                                                 : tool_scaled(1.0, tool_factor(args, 1.0 - (own[1] / size)), value);
}

// The scale and the place by the drag of an edge or a corner of the box. The edge or the corner across from it stays
// still. An axis with a scale of 0, or that the part does not move, keeps its scale
static unsigned int tool_boxed(const GameToolCfg *args, double value[GAME_TOOL_VALUES])
{
    const GamePose *const start = &s_tool.start;
    const unsigned int part = s_tool.grip - R2D_SCENE_GRIP_BOX;
    const unsigned int side[2] = {part % 3u, part / 3u};
    double way[2];
    game_pose_in(start, (double)args->x - s_tool.pressed[0], (double)args->y - s_tool.pressed[1], way);
    double steps[2] = {tool_way(args, way[0]), tool_way(args, way[1])};
    // the box snaps to no line of the grid, and thus its axes count as those of a turned instance
    const int snapped = game_snap_moved(&(GameSnapCfg){
        .from = start->place, .axis = (const double[]){1.0, 0.0}, .way = steps, .parts = 3u, .stepped = args->stepped});
    double times[2] = {1.0, 1.0};
    double fixed[2] = {0.0, 0.0};
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const double moved = start->box[axis + ((side[axis] == 2u) ? 2u : 0u)];
        fixed[axis] = start->box[axis + ((side[axis] == 2u) ? 0u : 2u)];
        const double long_side = start->scale[axis] * (moved - fixed[axis]);
        const int moves = (side[axis] != 1u) && ((long_side > 0.0) || (long_side < 0.0));
        // the pixels of the frame along the axis are far inside a long long
        const double whole = (double)game_lens_whole(&args->lens, arith_round_whole(way[axis]));
        const double pixels = snapped ? steps[axis] : whole;
        times[axis] = moves ? (1.0 + (pixels / long_side)) : 1.0;
    }
    if ((args->even != 0) && (side[0] != 1u) && (side[1] != 1u))
    {
        const double both = (arith_abs(times[0] - 1.0) > arith_abs(times[1] - 1.0)) ? times[0] : times[1];
        times[0] = both;
        times[1] = both;
    }
    double shift[2];
    game_pose_out(start, fixed[0] * (1.0 - times[0]), fixed[1] * (1.0 - times[1]), shift);
    value[GAME_TOOL_X] = start->place[0] + shift[0];
    value[GAME_TOOL_Y] = start->place[1] + shift[1];
    value[GAME_TOOL_XSCALE] = start->scale[0] * times[0];
    value[GAME_TOOL_YSCALE] = start->scale[1] * times[1];
    return (1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y) | ((side[0] != 1u) ? (1u << GAME_TOOL_XSCALE) : 0u) |
           ((side[1] != 1u) ? (1u << GAME_TOOL_YSCALE) : 0u);
}

// 1 where each value fits 16.16, which the read of the line holds a number to
static int tool_fits(const double value[GAME_TOOL_VALUES])
{
    int fits = 1;
    for (unsigned int at = 0u; at < GAME_TOOL_VALUES; at += 1u)
    {
        fits = fits && (arith_abs(value[at]) < GAME_TOOL_MOST);
    }
    return fits;
}

static int game_tool_moved(const GameToolCfg *args)
{
    if ((s_tool.grip == R2D_SCENE_GRIP_NONE) || !game_pose_lives(&(GamePoseCfg){.index = args->index}))
    {
        return 0;
    }
    const GamePose *const start = &s_tool.start;
    double value[GAME_TOOL_VALUES] = {start->place[0], start->place[1], start->scale[0], start->scale[1], start->angle};
    unsigned int written = 0u;
    switch (s_tool.grip)
    {
    case R2D_SCENE_GRIP_TURN:
        written = tool_spun(args, value);
        break;
    case R2D_SCENE_GRIP_WIDER:
    case R2D_SCENE_GRIP_TALLER:
    case R2D_SCENE_GRIP_SCALE:
        written = tool_stretched(args, value);
        break;
    case R2D_SCENE_GRIP_ACROSS:
    case R2D_SCENE_GRIP_UP:
    case R2D_SCENE_GRIP_PLANE:
    case R2D_SCENE_GRIP_MIDDLE:
        written = tool_moved(args, value);
        break;
    default:
        written = tool_boxed(args, value);
        break;
    }
    if (!tool_fits(value))
    {
        return 0;
    }
    GameToolCfg line = *args;
    line.value = value;
    line.written = written;
    line.drag = (s_tool.written != 0u) ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN;
    // the box of Rect scales a group round its own edges with Pivot too
    const int round = s_tool.center || (s_tool.grip >= R2D_SCENE_GRIP_BOX);
    const int taken =
        s_tool.group
            ? game_tool_group_moved(&(GameToolGroupCfg){.tool = &line, .start = start, .value = value, .round = round})
            : game_tool_written(&line);
    s_tool.written = (taken || (s_tool.written != 0u)) ? 1u : 0u;
    return taken;
}

static void game_tool_released(const GameToolCfg *args)
{
    (void)args;
    s_tool.grip = R2D_SCENE_GRIP_NONE;
}

// The gizmo and the drags of a group of instances (game_editor.h). The gizmo of a group is that
// of one pose, and game_editor.c works out a drag of that pose. This module takes the drag to each top.
//
// The state is one static record with a row for each instance, as that of the rectangle of the Scene is
// (game_editor.c). The lines go in through the write of a family (game_editor.h)

// a place past each place of a room, where the box of a group begins
#define GROUP_FAR 1.0e9

// the least change of a value that the write of a number shows
#define GROUP_LEAST 0.0005

// The changes of a group. They are a drag of its pose, a push to the grid and the turn of the grid. The last one is a
// move by one way with the turn 0
#define GROUP_DRAG 0u
#define GROUP_PUSH 1u
#define GROUP_ALIGN 2u
#define GROUP_LEVEL 3u

// The group. First a mark for each instance that is a top, at the draw of a gizmo and at the press of a drag. Then the
// Transform of each top in the room at the press, and the bits of the values that the drag wrote.
//
// Then the change: its kind, the pose at the press, and the pose that the drag gives. Then the turn between the two,
// the two factors of the scale, and whether the tops go round the pose. Last, the axes of a push and the turn of the
// grid
typedef struct
{
    unsigned char marks[REDDO2D_INSTANCES];
    unsigned char takes[REDDO2D_INSTANCES];
    unsigned char wrote[REDDO2D_INSTANCES];
    Reddo2dTransform frame[REDDO2D_INSTANCES];
    unsigned int kind;
    GamePose from;
    GamePose to;
    double turn;
    double times[2];
    int round;
    unsigned int parts;
    double grid;
} GameToolGroup;

static GameToolGroup s_tool_group;

// The tops that a write for the instance of `args` takes, into `marks`. The answer is the count of them, or 0 where the
// one top is that instance itself
static unsigned int group_marked(const GameToolCfg *args, unsigned char *marks)
{
    const unsigned int count = args->runner->play.game.count.placements;
    r2d_game_picks.tops(&(R2dGamePicksCfg){.index = args->index, .count = count, .tops_out = marks});
    unsigned int tops = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int goes = (marks[at] != 0u) && game_pose_lives(&(GamePoseCfg){.index = at}) &&
                         !EMBED_CALL(r2d_game_tree.barred, R2dGameTreeCfg, .index = at);
        marks[at] = goes ? 1u : 0u;
        tops += goes ? 1u : 0u;
    }
    return ((tops == 1u) && (marks[args->index] != 0u)) ? 0u : tops;
}

// The box `box` made wide enough for the place `x`, `y`. It has its left, its top, its right and its bottom
static void group_bounded(double box[4], double x, double y)
{
    box[0] = arith_min(box[0], x);
    box[1] = arith_min(box[1], y);
    box[2] = arith_max(box[2], x);
    box[3] = arith_max(box[3], y);
}

static int game_tool_group_pose(const GameToolGroupCfg *args)
{
    const GameToolCfg *const tool = args->tool;
    GamePose *const pose = args->pose_out;
    if (!game_pose_read(&(GamePoseCfg){.runner = tool->runner, .index = tool->index, .pose_out = pose}) ||
        (group_marked(tool, s_tool_group.marks) == 0u))
    {
        return 0;
    }
    const int along = EMBED_CALL(r2d_scene_tool.global, R2dSceneToolCfg, .tool = 0u) &&
                      (EMBED_CALL(r2d_scene_tool.picked, R2dSceneToolCfg, .tool = 0u) == R2D_SCENE_TOOL_RECT);
    pose->scale[0] = 1.0;
    pose->scale[1] = 1.0;
    pose->shear = 0.0;
    pose->angle = along ? 0.0 : pose->angle;
    game_pose_turning(pose);
    // the box of the group from the place of the pose, along the room and along the axes of the pose
    double room[4] = {GROUP_FAR, GROUP_FAR, -GROUP_FAR, -GROUP_FAR};
    double own[4] = {GROUP_FAR, GROUP_FAR, -GROUP_FAR, -GROUP_FAR};
    for (unsigned int at = 0u; at < tool->runner->play.game.count.placements; at += 1u)
    {
        GamePose top;
        const int goes = (s_tool_group.marks[at] != 0u) &&
                         game_pose_read(&(GamePoseCfg){.runner = tool->runner, .index = at, .pose_out = &top});
        // an instance with no box counts with its place
        const unsigned int corners = goes ? (top.boxed ? 4u : 1u) : 0u;
        for (unsigned int corner = 0u; corner < corners; corner += 1u)
        {
            double place[2] = {top.place[0], top.place[1]};
            if (top.boxed)
            {
                game_pose_corner(&top, corner, place);
            }
            double way[2] = {place[0] - pose->place[0], place[1] - pose->place[1]};
            group_bounded(room, way[0], way[1]);
            game_pose_in(pose, way[0], way[1], way);
            group_bounded(own, way[0], way[1]);
        }
    }
    double middle[2] = {0.0, 0.0};
    if (EMBED_CALL(r2d_scene_tool.centered, R2dSceneToolCfg, .tool = 0u))
    {
        middle[0] = (room[0] + room[2]) * 0.5;
        middle[1] = (room[1] + room[3]) * 0.5;
    }
    double shift[2];
    game_pose_in(pose, middle[0], middle[1], shift);
    for (unsigned int side = 0u; side < 4u; side += 1u)
    {
        pose->box[side] = own[side] - shift[side % 2u];
    }
    pose->boxed = (own[2] > own[0]) && (own[3] > own[1]);
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        pose->place[axis] += middle[axis];
        pose->middle[axis] = pose->place[axis];
    }
    return 1;
}

static int game_tool_group_taken(const GameToolGroupCfg *args)
{
    if (group_marked(args->tool, s_tool_group.takes) == 0u)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < args->tool->runner->play.game.count.placements; at += 1u)
    {
        s_tool_group.wrote[at] = 0u;
        if (s_tool_group.takes[at] != 0u)
        {
            (void)game_nested_frame(&(GameNestedCfg){.index = at, .frame_out = &s_tool_group.frame[at]});
        }
    }
    return 1;
}

// `angle` in degrees inside a half turn on each side
static double group_angle(double angle)
{
    return angle - (2.0 * GAME_POSE_HALF * arith_ceil((angle - GAME_POSE_HALF) / (2.0 * GAME_POSE_HALF)));
}

// The part of the factors `along` and `over` that an axis takes. The axis is `angle` degrees from the way of `along`,
// and `over` goes at a right angle to that way
static double group_factor(double along, double over, double angle)
{
    const double cosine = arith_cos(angle / GAME_POSE_DEGREES);
    const double part = cosine * cosine;
    return (along * part) + (over * (1.0 - part));
}

// the values that the drag gives the top at `value`, from those at the press
static void group_dragged(double value[GAME_TOOL_VALUES])
{
    const GamePose *const from = &s_tool_group.from;
    const GamePose *const to = &s_tool_group.to;
    const double angle = value[GAME_TOOL_ANGLE] - from->angle;
    double times[2] = {s_tool_group.times[0], s_tool_group.times[1]};
    double way[2] = {value[GAME_TOOL_X] - from->place[0], value[GAME_TOOL_Y] - from->place[1]};
    if (s_tool_group.round)
    {
        game_pose_back(from, way[0], way[1], way);
        game_pose_turned(to, way[0] * times[0], way[1] * times[1], way);
        times[0] = group_factor(s_tool_group.times[0], s_tool_group.times[1], angle);
        times[1] = group_factor(s_tool_group.times[1], s_tool_group.times[0], angle);
    }
    value[GAME_TOOL_X] = to->place[0] + way[0];
    value[GAME_TOOL_Y] = to->place[1] + way[1];
    value[GAME_TOOL_XSCALE] *= times[0];
    value[GAME_TOOL_YSCALE] *= times[1];
    value[GAME_TOOL_ANGLE] = group_angle(value[GAME_TOOL_ANGLE] + s_tool_group.turn);
}

// The values of the room that the top `at` gets, into `value`. The answer has the bit of each value that goes in: one
// that changes from the press on, or one that the drag wrote
static unsigned int group_valued(unsigned int at, double value[GAME_TOOL_VALUES])
{
    const Reddo2dTransform *const frame = &s_tool_group.frame[at];
    const embed_i32 before[GAME_TOOL_VALUES] = {frame->x, frame->y, frame->xscale, frame->yscale, frame->angle};
    for (unsigned int each = 0u; each < GAME_TOOL_VALUES; each += 1u)
    {
        value[each] = (double)before[each] / 65536.0;
    }
    if ((s_tool_group.kind == GROUP_DRAG) || (s_tool_group.kind == GROUP_LEVEL))
    {
        group_dragged(value);
        value[GAME_TOOL_ANGLE] = (s_tool_group.kind == GROUP_LEVEL) ? 0.0 : value[GAME_TOOL_ANGLE];
    }
    else if (s_tool_group.kind == GROUP_PUSH)
    {
        double way[2] = {0.0, 0.0};
        game_snap_pushed(&(GameSnapCfg){.from = value, .way = way, .parts = s_tool_group.parts});
        value[GAME_TOOL_X] += way[0];
        value[GAME_TOOL_Y] += way[1];
    }
    else
    {
        value[GAME_TOOL_ANGLE] = s_tool_group.grid;
    }
    unsigned int written = s_tool_group.wrote[at];
    for (unsigned int each = 0u; each < GAME_TOOL_VALUES; each += 1u)
    {
        written |= (arith_abs(value[each] - ((double)before[each] / 65536.0)) >= GROUP_LEAST) ? (1u << each) : 0u;
    }
    return written;
}

// The new values of the line of the top `at`: those inside its parent that change from the press on, and those that the
// drag wrote. 1, or 0 where a parent with no area gives no way back
static int group_edited(const void *context, unsigned int at, GameNestEdit *edit_out)
{
    (void)context;
    double value[GAME_TOOL_VALUES];
    const unsigned int written = group_valued(at, value);
    const Reddo2dTransform *const frame = &s_tool_group.frame[at];
    Reddo2dTransform room = *frame;
    embed_i32 *const rooms[GAME_TOOL_VALUES] = {&room.x, &room.y, &room.xscale, &room.yscale, &room.angle};
    int taken = 1;
    for (unsigned int each = 0u; each < GAME_TOOL_VALUES; each += 1u)
    {
        taken =
            taken && ((((written >> each) & 1u) == 0u) || (statement_fixed(value[each], rooms[each]) == REDDO2D_READ));
    }
    EMBED_CALL(reddo2d_transform.turned, Reddo2dTransformCfg, .transform = &room);
    Reddo2dTransform before = {0};
    Reddo2dTransform now = {0};
    taken = taken && game_nested_local(&(GameNestedCfg){.index = at, .frame = frame, .local_out = &before}) &&
            game_nested_local(&(GameNestedCfg){.index = at, .frame = &room, .local_out = &now});
    EMBED_CALL(game_nest_line_moved, GameNestLineCfg, .now = &now, .before = &before, .edit_out = edit_out);
    // the bits of five values are inside a byte
    s_tool_group.wrote[at] = (unsigned char)(s_tool_group.wrote[at] | edit_out->written);
    edit_out->written = s_tool_group.wrote[at];
    return taken;
}

// the values of each top put into the world of the game that plays. 1 where the world took one
static int group_played(const GameToolCfg *tool)
{
    int taken = 0;
    for (unsigned int at = 0u; at < tool->runner->play.game.count.placements; at += 1u)
    {
        if ((s_tool_group.takes[at] != 0u) && game_pose_lives(&(GamePoseCfg){.index = at}))
        {
            double value[GAME_TOOL_VALUES];
            GameToolCfg line = *tool;
            line.index = at;
            line.value = value;
            line.written = group_valued(at, value);
            // the bits of five values are inside a byte
            s_tool_group.wrote[at] = (unsigned char)line.written;
            const int put = game_tool_written(&line);
            taken = taken || put;
        }
    }
    return taken;
}

// 1 where each value that a top gets fits 16.16, which the read of a line holds a number to
static int tool_group_fits(const GameToolCfg *tool)
{
    int fits = 1;
    for (unsigned int at = 0u; fits && (at < tool->runner->play.game.count.placements); at += 1u)
    {
        double value[GAME_TOOL_VALUES] = {0.0, 0.0, 0.0, 0.0, 0.0};
        if (s_tool_group.takes[at] != 0u)
        {
            (void)group_valued(at, value);
        }
        for (unsigned int each = 0u; each < GAME_TOOL_VALUES; each += 1u)
        {
            fits = fits && (arith_abs(value[each]) < GAME_TOOL_MOST);
        }
    }
    return fits;
}

// the change of the group put into the text or into the world. 1 where that changed
static int group_put(const GameToolCfg *tool)
{
    if (!tool_group_fits(tool))
    {
        return 0;
    }
    if (game_live_plays(&(GameLiveCfg){.index = tool->index}))
    {
        return group_played(tool);
    }
    return EMBED_CALL(game_family_written, GameFamilyCfg, .game = &tool->runner->play.game, .key = tool->key,
                      .marks = s_tool_group.takes, .edited = group_edited, .drag = tool->drag) == REDDO2D_READ;
}

static int game_tool_group_moved(const GameToolGroupCfg *args)
{
    s_tool_group.kind = GROUP_DRAG;
    s_tool_group.from = *args->start;
    s_tool_group.to = *args->start;
    s_tool_group.to.place[0] = args->value[GAME_TOOL_X];
    s_tool_group.to.place[1] = args->value[GAME_TOOL_Y];
    s_tool_group.to.angle = args->value[GAME_TOOL_ANGLE];
    game_pose_turning(&s_tool_group.to);
    s_tool_group.turn = s_tool_group.to.angle - s_tool_group.from.angle;
    s_tool_group.times[0] = args->value[GAME_TOOL_XSCALE];
    s_tool_group.times[1] = args->value[GAME_TOOL_YSCALE];
    s_tool_group.round = args->round;
    return group_put(args->tool);
}

static int game_tool_group_sent(const GameToolGroupCfg *args)
{
    GamePose pose;
    GameToolGroupCfg read = *args;
    read.pose_out = &pose;
    if (!game_tool_group_pose(&read) || !game_tool_group_taken(args))
    {
        return 0;
    }
    s_tool_group.kind = args->turned ? GROUP_LEVEL : GROUP_DRAG;
    s_tool_group.from = pose;
    s_tool_group.to = pose;
    s_tool_group.to.place[0] = args->value[GAME_TOOL_X];
    s_tool_group.to.place[1] = args->value[GAME_TOOL_Y];
    s_tool_group.turn = 0.0;
    s_tool_group.times[0] = 1.0;
    s_tool_group.times[1] = 1.0;
    s_tool_group.round = 0;
    return group_put(args->tool);
}

static int game_tool_group_gridded(const GameToolGroupCfg *args)
{
    if (!game_tool_group_taken(args))
    {
        return 0;
    }
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    s_tool_group.kind = args->push ? GROUP_PUSH : GROUP_ALIGN;
    s_tool_group.parts = args->tool->parts;
    s_tool_group.grid = snap.value[R2D_SNAP_TURN];
    GameToolCfg tool = *args->tool;
    tool.drag = VIEW_DRAG_NONE;
    return group_put(&tool);
}

// The commands of Grid and Snap on the selection (game_editor.h). A push and an align write the
// line of the instance as one step of the undo, through the write of a drag (game_editor.c). The others change the
// grid alone (game_editor.h)

// The instance of `args` pushed on the grid on the axes of `parts`, or turned as the grid. With a group, each top of it
// goes. 1 where the text changed
static int tool_gridded(const GameToolCfg *args, const GameToolPlace *place, int push)
{
    GamePose pose;
    if (game_tool_group_pose(&(GameToolGroupCfg){.tool = args, .pose_out = &pose}))
    {
        return game_tool_group_gridded(&(GameToolGroupCfg){.tool = args, .push = push});
    }
    double way[2] = {0.0, 0.0};
    if (push)
    {
        game_snap_pushed(&(GameSnapCfg){.from = place->place, .way = way, .parts = args->parts});
    }
    R2dSceneSnap snap;
    EMBED_CALL(r2d_scene_snap.read, R2dSceneSnapCfg, .snap_out = &snap);
    const double value[GAME_TOOL_VALUES] = {
        [GAME_TOOL_X] = place->place[0] + way[0],
        [GAME_TOOL_Y] = place->place[1] + way[1],
        [GAME_TOOL_ANGLE] = snap.value[R2D_SNAP_TURN],
    };
    GameToolCfg line = *args;
    line.value = value;
    line.written = push ? ((1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y)) : (1u << GAME_TOOL_ANGLE);
    line.drag = VIEW_DRAG_NONE;
    return game_tool_written(&line);
}

static int game_tool_snapped(const GameToolCfg *args)
{
    GameToolPlace place;
    GameToolCfg read = *args;
    read.place_out = &place;
    if (!game_tool_placed(&read))
    {
        return 0;
    }
    const int global = EMBED_CALL(r2d_scene_tool.global, R2dSceneToolCfg, .tool = 0u);
    switch (args->command)
    {
    case R2D_SNAP_PUSH:
        return tool_gridded(args, &place, 1);
    case R2D_SNAP_ALIGN:
        return tool_gridded(args, &place, 0);
    case R2D_SNAP_TO_HANDLE:
        game_snap_carried(&(GameSnapCfg){.from = place.middle, .parts = 3u});
        return 1;
    case R2D_SNAP_TO_OBJECT:
        game_snap_carried(&(GameSnapCfg){.from = place.place, .parts = 3u});
        return 1;
    case R2D_SNAP_TURN_TO_HANDLE:
        game_snap_carried(&(GameSnapCfg){.amount = global ? 0.0 : place.angle});
        return 1;
    case R2D_SNAP_TURN_TO_OBJECT:
        game_snap_carried(&(GameSnapCfg){.amount = place.angle});
        return 1;
    default:
        return 0;
    }
}

// The write of an `instance` line by a tool of the Scene (game_editor.h). The read of the keys of
// reddo2d (game_keys.c) gives the words of the line. The write goes from the first word that changes to the last word
// of the line, and it copies each other word. The replace is that of the shapes (game_editor.c)

// the bytes of the tail of an `instance` line at most, from its place across to its end. A longer line takes no drag
#define TOOL_LINE_BYTES 1024u
// the bytes that the new values and the new keys add at most
#define TOOL_ADDED_BYTES 256u

// the least change of a value that the write of a number shows
#define TOOL_LEAST 0.0005

// The write of a line. First the instance, its object, and its new values with the bits of those that go in. Then the
// text that goes in, and the span that it replaces
typedef struct
{
    const Reddo2dPlacement *placement;
    const Reddo2dObject *object;
    const double *value;
    unsigned int written;
    char put[TOOL_LINE_BYTES + TOOL_ADDED_BYTES];
    GameReplace replace;
} GameToolEntry;

// a value of a drag: its row among the keys of an `instance` line, and the value of the object that it stands for
typedef struct
{
    unsigned int row;
    unsigned int object;
} GameToolValue;

// the rows of the words by their place: the object, x and y
#define TOOL_PLACES 3u

static const GameToolValue s_values[GAME_TOOL_VALUES] = {
    {1u, REDDO2D_OBJECT_VALUES},
    {2u, REDDO2D_OBJECT_VALUES},
    {TOOL_PLACES + REDDO2D_PLACEMENT_IMAGE_XSCALE, REDDO2D_OBJECT_IMAGE_XSCALE},
    {TOOL_PLACES + REDDO2D_PLACEMENT_IMAGE_YSCALE, REDDO2D_OBJECT_IMAGE_YSCALE},
    {TOOL_PLACES + REDDO2D_PLACEMENT_IMAGE_ANGLE, REDDO2D_OBJECT_IMAGE_ANGLE}};

// the value of `entry` whose word is the first at `at` or after it, GAME_TOOL_VALUES for none
static unsigned int tool_next(const GameToolEntry *entry, const Reddo2dGameKey *keys, unsigned int at)
{
    unsigned int next = GAME_TOOL_VALUES;
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        const Reddo2dGameKey *const key = &keys[s_values[value].row];
        const int goes = (((entry->written >> value) & 1u) != 0u) && (key->at != REDDO2D_NONE) && (key->at >= at);
        next = (goes && ((next == GAME_TOOL_VALUES) || (key->at < keys[s_values[next].row].at))) ? value : next;
    }
    return next;
}

// 1 where the line has no key for the value `value` and needs one, as the object has another value
static int tool_needed(const GameToolEntry *entry, const Reddo2dGameKey *keys, unsigned int value)
{
    if ((((entry->written >> value) & 1u) == 0u) || (keys[s_values[value].row].at != REDDO2D_NONE))
    {
        return 0;
    }
    const double from = (double)entry->object->value[s_values[value].object] / 65536.0;
    return arith_abs(entry->value[value] - from) >= TOOL_LEAST;
}

// The new values laid against the line of the instance, inside the call that reads the text
static void tool_line_read(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the write of the drag
    GameToolEntry *const entry = (GameToolEntry *)args->context;
    static Reddo2dGameKey s_keys[REDDO2D_GAME_KEYS];
    unsigned int count = 0u;
    // a text of a game is below REDDO2D_FILE_BYTES, as the read of the editor holds it, and fits an unsigned int
    const int reads =
        (args->length <= REDDO2D_FILE_BYTES) && (entry->placement->at < args->length) &&
        (EMBED_CALL(reddo2d_game.keys, Reddo2dGameCfg, .text = args->text, .length = (unsigned int)args->length,
                    .at = entry->placement->at, .keys_out = s_keys, .keys_count_out = &count) == REDDO2D_READ);
    // a line of another statement stands there after an edit that the editor did not read yet
    if (!reads || (count != (TOOL_PLACES + REDDO2D_PLACEMENT_KEYS)) ||
        (s_keys[s_values[GAME_TOOL_Y].row].at == REDDO2D_NONE))
    {
        return;
    }
    unsigned int end = 0u;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        const int given = s_keys[row].at != REDDO2D_NONE;
        const StatementWord word = {args->text + (given ? s_keys[row].at : 0u), s_keys[row].length};
        // the end of a word is inside the text, whose length is an unsigned int
        const unsigned int past =
            given ? (unsigned int)(statement_word_end(args->text + args->length, word) - args->text) : 0u;
        end = (past > end) ? past : end;
    }
    const unsigned int first = s_keys[s_values[GAME_TOOL_X].row].at;
    if ((end - first) > TOOL_LINE_BYTES)
    {
        return;
    }
    VerbaLinea put = mmgr_line_over(entry->put, sizeof(entry->put));
    unsigned int at = first;
    for (unsigned int value = tool_next(entry, s_keys, at); value != GAME_TOOL_VALUES;
         value = tool_next(entry, s_keys, at))
    {
        const Reddo2dGameKey *const key = &s_keys[s_values[value].row];
        mmgr_line_put_n(&put, args->text + at, key->at - at);
        statement_value_put(&put, entry->value[value]);
        at = key->at + key->length;
    }
    mmgr_line_put_n(&put, args->text + at, end - at);
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        if (tool_needed(entry, s_keys, value))
        {
            mmgr_line_ch(&put, ' ');
            mmgr_line_put(&put, s_keys[s_values[value].row].key);
            mmgr_line_ch(&put, ' ');
            statement_value_put(&put, entry->value[value]);
        }
    }
    const unsigned long long length = mmgr_line_finish(&put);
    const char *const line = args->text + entry->placement->at;
    const unsigned long long number = (unsigned long long)entry->placement->line - 1ULL;
    const int same = (length == (unsigned long long)(end - first)) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->text + first, .other = entry->put,
                                 .bytes = (embed_word)length) == 0);
    entry->replace = (GameReplace){.put = entry->put,
                                   .length = length,
                                   .from_line = number,
                                   .from_column = game_inspector_units(line, first - entry->placement->at),
                                   .to_line = number,
                                   .to_column = game_inspector_units(line, end - entry->placement->at),
                                   .ready = !same};
}

// The variable of each value of a drag, by its GAME_TOOL_* number
static const unsigned int s_variables[GAME_TOOL_VALUES] = {REDDO2D_VARIABLE_X, REDDO2D_VARIABLE_Y,
                                                           REDDO2D_VARIABLE_IMAGE_XSCALE, REDDO2D_VARIABLE_IMAGE_YSCALE,
                                                           REDDO2D_VARIABLE_IMAGE_ANGLE};

// the new values of `args` written into the instance in the world. 1 where the world took one
static int tool_live_written(const GameToolCfg *args)
{
    int taken = 0;
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        const GameLiveCfg live = {.index = args->index, .variable = s_variables[value], .value = args->value[value]};
        const int put = (((args->written >> value) & 1u) != 0u) && game_live_written(&live);
        taken = taken || put;
    }
    return taken;
}

// The values `args->value` of the room as the values of the line into `local`: those inside the parent of the instance.
// A value that does not go in is that of the instance now. 1, or 0 where the parent gives no way back
static int tool_local(const GameToolCfg *args, double local[GAME_TOOL_VALUES])
{
    Reddo2dTransform frame = {0};
    int taken = game_nested_frame(&(GameNestedCfg){.index = args->index, .frame_out = &frame});
    embed_i32 *const rooms[GAME_TOOL_VALUES] = {&frame.x, &frame.y, &frame.xscale, &frame.yscale, &frame.angle};
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        taken = taken && ((((args->written >> value) & 1u) == 0u) ||
                          (statement_fixed(args->value[value], rooms[value]) == REDDO2D_READ));
    }
    EMBED_CALL(reddo2d_transform.turned, Reddo2dTransformCfg, .transform = &frame);
    Reddo2dTransform inside = {0};
    taken = taken && game_nested_local(&(GameNestedCfg){.index = args->index, .frame = &frame, .local_out = &inside});
    const embed_i32 lines[GAME_TOOL_VALUES] = {inside.x, inside.y, inside.xscale, inside.yscale, inside.angle};
    for (unsigned int value = 0u; value < GAME_TOOL_VALUES; value += 1u)
    {
        local[value] = (double)lines[value] / 65536.0;
    }
    return taken;
}

static int game_tool_written(const GameToolCfg *args)
{
    if (game_live_plays(&(GameLiveCfg){.index = args->index}))
    {
        return tool_live_written(args);
    }
    const Reddo2dGame *const game = &args->runner->play.game;
    const Reddo2dPlacement *const placement = &game->placements[args->index];
    // an instance with no parent keeps each value as the drag gives it
    double local[GAME_TOOL_VALUES];
    const int nested = placement->parent != REDDO2D_NONE;
    if (nested && !tool_local(args, local))
    {
        return 0;
    }
    GameToolEntry entry = {.placement = placement,
                           .object = &game->objects[placement->object],
                           .value = nested ? local : args->value,
                           .written = args->written};
    return game_replace_sent(&(GameReplaceCfg){
        .key = args->key, .each = tool_line_read, .context = &entry, .replace = &entry.replace, .drag = args->drag});
}

// The Hierarchy of the game editor (game_editor.h). The rows are one cell at their count, which the tables
// of the game give before the fill. The cell is on the persistent tier, as the frame of the editor is.
// It stays from one read of the game to the next.
//
// The arrows copy those of the tree of a skeleton (ui/r2d/skeleton/skeleton_editor.c). The identity of a row is a
// digest of its kind, its name and the identity of the row over it. That of an instance leaves out the row over it, and
// thus its states stay with a new parent. The name of an instance is the name of no other one. An instance with no name
// has its turn among such instances of its object in its identity, as they show one name.
//
// A read puts the identities of the closed rows into one temporary cell at their count and sorts it once. A binary
// search then finds each new row in it. The rows in each other state go into a cell of the same shape. After a write of
// the editor that moves instances, the places of that write give the states in place of the identities.
//
// An instance with a parent has its row under that of its parent. The instances have the order of the text, and the
// rows have that of the tree. One temporary cell gives the first child and the next sibling of each instance for the
// fill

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
#define GAME_TREE_STATES 7u

// the selection: its row, its kind and its identity, then its place among the rows of its kind and their count
typedef struct
{
    unsigned int row;
    unsigned int kind;
    unsigned long long id;
    unsigned int place;
    unsigned int count;
} GameTreePick;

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
    size_t room;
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

// the sorted identities of the rows in one state, in one temporary cell, with their count
typedef struct
{
    unsigned long long *ids;
    unsigned int count;
} GameTreeFolds;

static GameTree s_tree;

// The states of the instances by their places in the new text, and the count of those places. They last from a write of
// the editor to its read. The first GAME_TREE_STATES bits are the states of the instance, and the others are those of
// the light that it carries
static unsigned short s_moved[REDDO2D_INSTANCES];
static unsigned int s_moved_count;

// The identity of each instance with a name, by its place in the text, and 0 for one with none. The first table is of
// this read, and the second one is of the last read
static unsigned long long s_named[REDDO2D_INSTANCES];
static unsigned long long s_named_before[REDDO2D_INSTANCES];

// The digest of the name of each instance's object, by the place of the instance in the last text
static unsigned long long s_objects[REDDO2D_INSTANCES];

// 0 or less where the identity `left` comes at or before `right`
static int tree_order(const void *left, const void *right)
{
    // Explicit casts read the elements of the sort as the identities that they are
    const unsigned long long one = *(const unsigned long long *)left;
    const unsigned long long other = *(const unsigned long long *)right;
    return (one > other) ? 1 : ((one < other) ? -1 : 0);
}

// 1 where `row` is in the state `state`, else 0
static unsigned int tree_stated(const R2dGameTreeRow *row, unsigned int state)
{
    const unsigned int states[GAME_TREE_STATES] = {row->closed, row->off,    row->hidden,  row->before,
                                                   row->adopts, row->chosen, row->followed};
    return states[state];
}

// The identities of the rows in the state `state`, sorted. With no such row or no cell, the count is 0
static GameTreeFolds tree_folds_taken(unsigned int state)
{
    GameTreeFolds folds = {NULL, 0u};
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        count += tree_stated(&s_tree.rows[at], state);
    }
    // the second half of the cell is the room of the sort
    folds.ids = (count != 0u) ? g_platform_guard->temporary_buf_alloc(2u * (size_t)count * sizeof(*folds.ids),
                                                                      g_game_editor_owner)
                              : NULL;
    if (folds.ids == NULL)
    {
        return folds;
    }
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        if (tree_stated(&s_tree.rows[at], state) != 0u)
        {
            folds.ids[folds.count] = s_tree.rows[at].id;
            folds.count += 1u;
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = folds.ids, .bytes = sizeof(*folds.ids),
                     .scratch = folds.ids + count, .count = (size_t)count, .order = tree_order);
    return folds;
}

// 1 where the sorted identities `folds` hold `id`, else 0
static unsigned int tree_fold_held(const GameTreeFolds *folds, unsigned long long id)
{
    unsigned int low = 0u;
    unsigned int high = folds->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = folds->ids[middle] < id;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return ((low < folds->count) && (folds->ids[low] == id)) ? 1u : 0u;
}

// the states of the row `at` as bits, and 0 where the tree has no such row
static unsigned int tree_bits(unsigned int at)
{
    unsigned int bits = 0u;
    for (unsigned int state = 0u; (at < s_tree.count) && (state < GAME_TREE_STATES); state += 1u)
    {
        bits |= tree_stated(&s_tree.rows[at], state) << state;
    }
    return bits;
}

// The states of each instance kept for the read of a text with `count` instances. The instance `at` goes to the place
// `places[at]`, and to its own place where `places` is NULL
static void tree_states_moved(const unsigned int *places, unsigned int count)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_moved, .val = 0, .bytes = sizeof(s_moved));
    s_moved_count = count;
    for (unsigned int at = 0u; at < s_tree.instances; at += 1u)
    {
        const unsigned int to = (places != NULL) ? places[at] : at;
        if (to == REDDO2D_NONE)
        {
            continue;
        }
        const unsigned int row = s_tree.placed[at];
        const unsigned int light = row + 1u;
        const int carries = (light < s_tree.count) && (s_tree.rows[light].kind == R2D_GAME_TREE_CARRIED);
        // two times GAME_TREE_STATES bits are inside a short
        s_moved[to] = (unsigned short)(tree_bits(row) | ((carries ? tree_bits(light) : 0u) << GAME_TREE_STATES));
    }
}

void r2d_game_tree_moved(const R2dGameTreeCfg *args)
{
    tree_states_moved(args->places, args->count);
    for (unsigned int place = 0u; (args->picks != NULL) && (place < args->count); place += 1u)
    {
        const unsigned int bits = (unsigned int)s_moved[place] & ~(1u << GAME_TREE_CHOSEN);
        // the bits are those of a short
        s_moved[place] = (unsigned short)(bits | ((unsigned int)args->picks[place] << GAME_TREE_CHOSEN));
    }
}

// the states of the instances that a write of the editor moved put on their rows, in place of those by the identities
static void tree_moved_put(void)
{
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        R2dGameTreeRow *const row = &s_tree.rows[at];
        const int carried = row->kind == R2D_GAME_TREE_CARRIED;
        if (carried || (row->kind == R2D_GAME_TREE_INSTANCE))
        {
            const unsigned int bits = (unsigned int)s_moved[row->index] >> (carried ? GAME_TREE_STATES : 0u);
            row->closed = row->parent & (bits >> GAME_TREE_CLOSED);
            row->off = (bits >> GAME_TREE_OFF) & 1u;
            row->hidden = (bits >> GAME_TREE_HIDDEN) & 1u;
            row->before = (bits >> GAME_TREE_BEFORE) & 1u;
            row->adopts = (bits >> GAME_TREE_ADOPTS) & 1u;
            row->chosen = (bits >> GAME_TREE_CHOSEN) & 1u;
            row->followed = (bits >> GAME_TREE_FOLLOWED) & 1u;
        }
    }
}

// The rows on show listed again. A row under a closed row is not on show
static void tree_seen_listed(void)
{
    // the depth of the closed row that hides the rows after it, and a depth past each row for none
    unsigned int hiding = REDDO2D_NONE;
    s_tree.seen_count = 0u;
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        const R2dGameTreeRow *const row = &s_tree.rows[at];
        hiding = (row->depth <= hiding) ? REDDO2D_NONE : hiding;
        if (hiding == REDDO2D_NONE)
        {
            s_tree.seen[s_tree.seen_count] = at;
            s_tree.seen_count += 1u;
            hiding = (row->closed != 0u) ? row->depth : REDDO2D_NONE;
        }
    }
}

// 1 where no name of the last text has another place in this one. The places of the instances then keep their states,
// as a change of a name does not move its line. 0 too where the pool has no cell for the sort
static int tree_names_stay(void)
{
    const size_t count = s_tree.instances;
    unsigned long long *const ids =
        (count != 0u) ? g_platform_guard->temporary_buf_alloc(2u * count * sizeof(*ids), g_game_editor_owner) : NULL;
    if (ids == NULL)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = ids, .src = s_named_before, .bytes = count * sizeof(*ids));
    // the second half of the cell is the room of the sort
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = ids, .bytes = sizeof(*ids), .scratch = ids + count, .count = count,
                     .order = tree_order);
    const GameTreeFolds names = {ids, s_tree.instances};
    int stay = 1;
    for (unsigned int at = 0u; stay && (at < s_tree.instances); at += 1u)
    {
        stay = (s_named[at] == 0ULL) || (s_named[at] == s_named_before[at]) || !tree_fold_held(&names, s_named[at]);
    }
    g_platform_guard->buf_release(ids, g_game_editor_owner);
    return stay;
}

// 1 where each instance of `game` has the object of the instance at its place in the last text. A move of a line gives
// its place to another instance, and an instance with no name has only its object to show that. The call keeps the
// objects of `game` for the next read
static int tree_objects_stay(const Reddo2dGame *game)
{
    int stay = 1;
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        const char *const name = game->objects[game->placements[at].object].name;
        const unsigned long long object =
            EMBED_CALL(compositor_kept_digest, CompositorDigestCfg, .bytes = name,
                       .count = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES));
        stay = stay && (s_objects[at] == object);
        s_objects[at] = object;
    }
    return stay;
}

// The identity of each row, whether rows stand under it, and its states from the sorted rows `folds` of each state.
// Until here the identity of an instance with no name is its turn among those of its object, from 1. It is 0 for each
// other row.
//
// The answer is 1 where the states come from the places of the instances. With `written`, those are the places that a
// write of the editor gave. Else they are the places of the last text, and they count where its names stay and
// `s_moved_count` has the count of the instances
static int tree_folds_put(const GameTreeFolds *folds, int written)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_named_before, .src = s_named, .bytes = sizeof(s_named));
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        R2dGameTreeRow *const row = &s_tree.rows[at];
        const int named = (row->kind == R2D_GAME_TREE_INSTANCE) && (row->id == 0ULL);
        // the row over a row comes before it, and thus it has its identity
        const int alone = (row->over == REDDO2D_NONE) || (row->kind == R2D_GAME_TREE_INSTANCE);
        const unsigned long long over = alone ? 0ULL : s_tree.rows[row->over].id;
        row->id = EMBED_CALL(
            compositor_kept_digest, CompositorDigestCfg, .seed = over + row->kind + (row->id << 8u), .bytes = row->name,
            .count = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = row->name, .cap = REDDO2D_CHAIN_BYTES));
        if (row->kind == R2D_GAME_TREE_INSTANCE)
        {
            s_named[row->index] = named ? row->id : 0ULL;
        }
        row->parent = (((at + 1u) < s_tree.count) && (s_tree.rows[at + 1u].depth > row->depth)) ? 1u : 0u;
        row->closed = row->parent & tree_fold_held(&folds[GAME_TREE_CLOSED], row->id);
        row->off = tree_fold_held(&folds[GAME_TREE_OFF], row->id);
        row->hidden = tree_fold_held(&folds[GAME_TREE_HIDDEN], row->id);
        row->before = tree_fold_held(&folds[GAME_TREE_BEFORE], row->id);
        row->adopts = tree_fold_held(&folds[GAME_TREE_ADOPTS], row->id);
        row->chosen = tree_fold_held(&folds[GAME_TREE_CHOSEN], row->id);
        row->followed = tree_fold_held(&folds[GAME_TREE_FOLLOWED], row->id);
    }
    const int moved = (s_moved_count != 0u) && (s_moved_count == s_tree.instances) && (written || tree_names_stay());
    if (moved)
    {
        tree_moved_put();
    }
    s_moved_count = 0u;
    tree_seen_listed();
    return moved;
}

// the row `row` as a selection, or the room where the tree has no rows
static GameTreePick tree_pick_of(unsigned int row)
{
    GameTreePick pick = {.row = row, .kind = R2D_GAME_TREE_ROOM};
    if (row < s_tree.count)
    {
        pick.kind = s_tree.rows[row].kind;
        pick.id = s_tree.rows[row].id;
    }
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        const unsigned int alike = (s_tree.rows[at].kind == pick.kind) ? 1u : 0u;
        pick.count += alike;
        pick.place += (at < row) ? alike : 0u;
    }
    return pick;
}

// The row of the selection `before` among the rows of this read. It keeps its place among the rows of its kind where
// their count stays. Else it is the first row with its identity, and the room where no row has it
static unsigned int tree_pick_found(const GameTreePick *before)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        count += (s_tree.rows[at].kind == before->kind) ? 1u : 0u;
    }
    const int kept = count == before->count;
    unsigned int left = kept ? before->place : 0u;
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        const R2dGameTreeRow *const row = &s_tree.rows[at];
        const int alike = kept ? (row->kind == before->kind) : (row->id == before->id);
        if (alike && (left == 0u))
        {
            return at;
        }
        left -= alike ? 1u : 0u;
    }
    return 0u;
}

// The row of the instance `index`, or with `kind` of R2D_GAME_TREE_CARRIED that of its light. It is the row of the
// instance where it has no light
static unsigned int tree_row_of(unsigned int kind, unsigned int index)
{
    const unsigned int row = s_tree.placed[index];
    const int carries = (kind == R2D_GAME_TREE_CARRIED) && ((row + 1u) < s_tree.count) &&
                        (s_tree.rows[row + 1u].kind == R2D_GAME_TREE_CARRIED);
    return carries ? (row + 1u) : row;
}

// The selected instances after the active row has its new place. Where `several` is 1, each one that the read kept
// stays. Else the active row is the selection alone, as its place and not its name keeps it
static void tree_chosen_kept(int several)
{
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        s_tree.rows[at].chosen = several ? s_tree.rows[at].chosen : 0u;
    }
    if ((s_tree.count != 0u) && (s_tree.pick.kind == R2D_GAME_TREE_INSTANCE))
    {
        s_tree.rows[s_tree.pick.row].chosen = 1u;
    }
}

// `row` put after the last row, with the name `name`
static void tree_added(R2dGameTreeRow row, const char *name)
{
    R2dGameTreeRow *const put = &s_tree.rows[s_tree.count];
    *put = row;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = put->name, .src = name, .cap = REDDO2D_CHAIN_BYTES);
    s_tree.count += 1u;
}

// 1 where an object of `game` carries the light at `light`, else 0
static int tree_carried(const Reddo2dGame *game, unsigned int light)
{
    unsigned int object = 0u;
    while ((object < game->count.objects) && (game->objects[object].lamp != light))
    {
        object += 1u;
    }
    return object < game->count.objects;
}

// The children of each instance of `game` put into `links`, in the order of their lines. The first numbers have the
// first child of each instance, at the place of the instance. As many numbers after them have its next sibling. The
// answer is the first instance with no parent, and its siblings are the others with none
static unsigned int tree_linked(const Reddo2dGame *game, unsigned int *links)
{
    const unsigned int count = game->count.placements;
    unsigned int *const next = links + count;
    // each byte of REDDO2D_NONE is 0xff
    EMBED_CALL(memor.set, MemoriaCfg, .dst = links, .val = 0xff, .bytes = 2u * (size_t)count * sizeof(*links));
    unsigned int first = REDDO2D_NONE;
    // the last instance goes first, and thus each one stands before its later siblings
    for (unsigned int left = count; left > 0u; left -= 1u)
    {
        const unsigned int at = left - 1u;
        const unsigned int up = game->placements[at].parent;
        unsigned int *const head = (up == REDDO2D_NONE) ? &first : &links[up];
        next[at] = *head;
        *head = at;
    }
    return first;
}

// The row of the instance `at` of `game` put after the last row, then that of the light which its object carries. An
// instance with no name shows the name of its object, and `turns` counts such instances of each object
static void tree_instance_added(const Reddo2dGame *game, unsigned int at, unsigned int *turns)
{
    const Reddo2dPlacement *const placement = &game->placements[at];
    const Reddo2dObject *const object = &game->objects[placement->object];
    const int named = placement->name[0] != '\0';
    turns[placement->object] += named ? 0u : 1u;
    const unsigned int turn = named ? 0u : turns[placement->object];
    const unsigned int over = (placement->parent == REDDO2D_NONE) ? 0u : s_tree.placed[placement->parent];
    const unsigned int row = s_tree.count;
    s_tree.placed[at] = row;
    const unsigned int depth = s_tree.rows[over].depth + 1u;
    tree_added((R2dGameTreeRow){.kind = R2D_GAME_TREE_INSTANCE,
                                .index = at,
                                .line = placement->line,
                                .over = over,
                                .depth = depth,
                                .id = turn},
               named ? placement->name : object->name);
    if (object->lamp != REDDO2D_NONE)
    {
        const Reddo2dLight *const light = &game->lights[object->lamp];
        tree_added(
            (R2dGameTreeRow){
                .kind = R2D_GAME_TREE_CARRIED, .index = at, .line = light->line, .over = row, .depth = depth + 1u},
            light->name);
    }
}

// The rows of the instances of `game`, each one before its children and those before its next sibling. The numbers at
// `links` have room for two of each instance, then for one of each object, all 0. The walk goes from a last sibling up
// to its parent, and it needs no other memory
static void tree_instances_filled(const Reddo2dGame *game, unsigned int *links)
{
    const unsigned int count = game->count.placements;
    unsigned int *const turns = links + (2u * (size_t)count);
    const unsigned int *const next = links + count;
    unsigned int at = tree_linked(game, links);
    s_tree.instances = count;
    while (at != REDDO2D_NONE)
    {
        tree_instance_added(game, at, turns);
        unsigned int after = links[at];
        for (unsigned int up = at; (after == REDDO2D_NONE) && (up != REDDO2D_NONE); up = game->placements[up].parent)
        {
            after = next[up];
        }
        at = after;
    }
}

// The rows of `play` for its room `room`. The room takes the name of its map. Where the game has no map, it takes the
// name in the statement `game`. `links` is as tree_instances_filled takes it
static void tree_filled(const Reddo2dPlay *play, unsigned int room, unsigned int *links)
{
    const Reddo2dGame *const game = &play->game;
    const int mapped = room < game->count.maps;
    tree_added((R2dGameTreeRow){.kind = R2D_GAME_TREE_ROOM,
                                .over = REDDO2D_NONE,
                                .line = mapped ? game->maps[room].line : game->head[REDDO2D_HEAD_GAME].line},
               mapped ? game->maps[room].name : game->name);
    for (unsigned int at = 0u; mapped && (at < play->maps[room].layers_count); at += 1u)
    {
        tree_added((R2dGameTreeRow){.kind = R2D_GAME_TREE_LAYER, .index = at, .depth = 1u},
                   play->maps[room].layers[at].name);
    }
    for (unsigned int at = 0u; at < game->count.lights; at += 1u)
    {
        if (!tree_carried(game, at))
        {
            tree_added(
                (R2dGameTreeRow){.kind = R2D_GAME_TREE_LIGHT, .index = at, .line = game->lights[at].line, .depth = 1u},
                game->lights[at].name);
        }
    }
    tree_instances_filled(game, links);
}

// the bytes of a cell with room for `room` rows, their places and their bytes for the draw
static size_t tree_bytes(size_t room)
{
    return room * (sizeof(*s_tree.rows) + sizeof(*s_tree.seen) + sizeof(*s_tree.placed) + sizeof(*s_tree.hides));
}

// `cell` made the cell of the tree, with room for `room` rows. The places of the rows on show come after the last row
static void tree_cell_put(void *cell, size_t room)
{
    s_tree.rows = cell;
    s_tree.room = room;
    // Explicit cast reads the end of the cell, after the last row, as the places of the rows on show
    s_tree.seen = (unsigned int *)(void *)(s_tree.rows + room);
    s_tree.placed = s_tree.seen + room;
    // and the end of the places of the instances as the bytes for the draw
    s_tree.hides = (unsigned char *)(void *)(s_tree.placed + room);
}

// The cell of the tree copied into `cell` and given back. The tree then reads `cell`
static void tree_cell_moved(void *cell)
{
    R2dGameTreeRow *const before = s_tree.rows;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cell, .src = before, .bytes = tree_bytes(s_tree.room));
    g_platform_guard->buf_release(before, g_game_editor_owner);
    tree_cell_put(cell, s_tree.room);
}

void r2d_game_tree_lifted(const R2dGameTreeCfg *args)
{
    (void)args;
    void *const cell = ((s_tree.rows != NULL) && (s_tree.lifted == 0u))
                           ? g_platform_guard->temporary_buf_alloc(tree_bytes(s_tree.room), g_game_editor_owner)
                           : NULL;
    if (cell != NULL)
    {
        tree_cell_moved(cell);
        s_tree.lifted = 1u;
    }
}

void r2d_game_tree_placed(const R2dGameTreeCfg *args)
{
    if (s_tree.lifted == 0u)
    {
        return;
    }
    // The rows last until the next read of the tree, past this call: the persistent tier
    void *const cell = g_platform_guard->persistent_buf_alloc(tree_bytes(s_tree.room), g_game_editor_owner);
    if (cell == NULL)
    {
        r2d_game_tree_cleared(args);
        return;
    }
    tree_cell_moved(cell);
    s_tree.lifted = 0u;
}

void r2d_game_tree_read(const R2dGameTreeCfg *args)
{
    const Reddo2dPlay *const play = args->play_read;
    const int written = s_moved_count != 0u;
    if (!written)
    {
        tree_states_moved(NULL, s_tree.instances);
    }
    const unsigned int active = (s_tree.count != 0u) ? s_tree.rows[s_tree.pick.row].index : 0u;
    GameTreeFolds folds[GAME_TREE_STATES];
    for (unsigned int state = 0u; state < GAME_TREE_STATES; state += 1u)
    {
        folds[state] = tree_folds_taken(state);
    }
    const GameTree before = s_tree;
    r2d_game_tree_cleared(args);
    s_tree.isolating = before.isolating;
    s_tree.opened = before.opened;
    // the tables of a game come from a text of REDDO2D_FILE_BYTES at most, and their counts are far inside a size
    s_tree.layers = (args->room < play->game.count.maps) ? play->maps[args->room].layers_count : 0u;
    s_tree.lights = play->game.count.lights;
    const size_t count =
        1u + (size_t)s_tree.layers + s_tree.lights + ((size_t)play->game.count.placements * GAME_TREE_INSTANCE_ROWS);
    // The rows last until the next read of the tree, past this call: the persistent tier
    void *const cell = g_platform_guard->persistent_buf_alloc(tree_bytes(count), g_game_editor_owner);
    // a game with no instance and no object still takes one number, as a cell of no byte is no cell
    const size_t numbers =
        ((2u * (size_t)play->game.count.placements) + play->game.count.objects + 1u) * sizeof(unsigned int);
    unsigned int *const links =
        (cell != NULL) ? g_platform_guard->temporary_buf_alloc(numbers, g_game_editor_owner) : NULL;
    if (links != NULL)
    {
        tree_cell_put(cell, count);
        s_tree.shows = 1u;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = links, .val = 0, .bytes = numbers);
        tree_filled(play, args->room, links);
        g_platform_guard->buf_release(links, g_game_editor_owner);
        // The places of a write give each selected instance, whatever its name is now. The editor makes the active one
        // of them active after this read
        const int objects_stay = tree_objects_stay(&play->game);
        s_moved_count = (written || objects_stay) ? s_moved_count : 0u;
        const int moved = tree_folds_put(folds, written);
        // an edit of a parent gives its row another place, and the place of its line stays
        const int lined = moved && !written &&
                          ((before.pick.kind == R2D_GAME_TREE_INSTANCE) || (before.pick.kind == R2D_GAME_TREE_CARRIED));
        s_tree.pick = tree_pick_of(lined ? tree_row_of(before.pick.kind, active) : tree_pick_found(&before.pick));
        if (!moved)
        {
            tree_chosen_kept(folds[GAME_TREE_CHOSEN].count > 1u);
        }
    }
    else if (cell != NULL)
    {
        g_platform_guard->buf_release(cell, g_game_editor_owner);
    }
    // the last cell goes back first
    for (unsigned int left = GAME_TREE_STATES; left > 0u; left -= 1u)
    {
        if (folds[left - 1u].ids != NULL)
        {
            g_platform_guard->buf_release(folds[left - 1u].ids, g_game_editor_owner);
        }
    }
}

void r2d_game_tree_hidden(const R2dGameTreeCfg *args)
{
    (void)args;
    s_tree.shows = 0u;
}

void r2d_game_tree_cleared(const R2dGameTreeCfg *args)
{
    (void)args;
    if (s_tree.rows != NULL)
    {
        g_platform_guard->buf_release(s_tree.rows, g_game_editor_owner);
    }
    s_tree = (GameTree){.rows = NULL};
}

unsigned int r2d_game_tree_seen(const R2dGameTreeCfg *args)
{
    (void)args;
    return (s_tree.shows != 0u) ? s_tree.seen_count : 0u;
}

// 1 where a row under the row `row` has the other state `state`, else 0
static unsigned int tree_mixed(unsigned int row, unsigned int state)
{
    const unsigned int depth = s_tree.rows[row].depth;
    const unsigned int own = tree_stated(&s_tree.rows[row], state);
    unsigned int at = row + 1u;
    while ((at < s_tree.count) && (s_tree.rows[at].depth > depth) && (tree_stated(&s_tree.rows[at], state) == own))
    {
        at += 1u;
    }
    return ((at < s_tree.count) && (s_tree.rows[at].depth > depth)) ? 1u : 0u;
}

int r2d_game_tree_row(const R2dGameTreeCfg *args)
{
    if (args->at >= r2d_game_tree_seen(args))
    {
        return 0;
    }
    const unsigned int row = s_tree.seen[args->at];
    *args->row_out = s_tree.rows[row];
    args->row_out->lit = (row == s_tree.pick.row) ? 1u : 0u;
    args->row_out->mixed = tree_mixed(row, GAME_TREE_OFF);
    args->row_out->hidden_mixed = tree_mixed(row, GAME_TREE_HIDDEN);
    const unsigned int kind = s_tree.rows[row].kind;
    const int placed = (kind == R2D_GAME_TREE_INSTANCE) || (kind == R2D_GAME_TREE_CARRIED);
    args->row_out->dim = (placed && !game_nested_active(&(GameNestedCfg){.index = s_tree.rows[row].index})) ? 1u : 0u;
    return 1;
}

void r2d_game_tree_turned(const R2dGameTreeCfg *args)
{
    if (args->at >= r2d_game_tree_seen(args))
    {
        return;
    }
    const unsigned int turned = s_tree.seen[args->at];
    const unsigned int depth = s_tree.rows[turned].depth;
    const unsigned int closed = s_tree.rows[turned].parent & ((s_tree.rows[turned].closed == 0u) ? 1u : 0u);
    s_tree.rows[turned].closed = closed;
    for (unsigned int at = turned + 1u; args->every && (at < s_tree.count) && (s_tree.rows[at].depth > depth); at += 1u)
    {
        s_tree.rows[at].closed = s_tree.rows[at].parent & closed;
    }
    tree_seen_listed();
}

// The row that `args` names: the selection for a place of REDDO2D_NONE, or the row at that place of those on show. The
// count of the rows where it names none
static unsigned int tree_named(const R2dGameTreeCfg *args)
{
    const unsigned int seen = r2d_game_tree_seen(args);
    if ((seen == 0u) || ((args->at >= seen) && (args->at != REDDO2D_NONE)))
    {
        return s_tree.count;
    }
    return (args->at == REDDO2D_NONE) ? s_tree.pick.row : s_tree.seen[args->at];
}

// 1 where the row `at` is one of those that a change goes to, or is below one of them where `every` is 1. `named` is 1
// for one of those rows. `top` is the depth of the last one of them, or REDDO2D_NONE, and the walk begins with that
static int tree_reached(unsigned int at, int named, int every, unsigned int *top)
{
    const unsigned int depth = s_tree.rows[at].depth;
    *top = (depth <= *top) ? REDDO2D_NONE : *top;
    const int below = every && (*top != REDDO2D_NONE);
    *top = (named && (*top == REDDO2D_NONE)) ? depth : *top;
    return named || below;
}

// The row that `args` names turns its state `state`, and with `every` each row below it takes the new state. Where
// `args` names the selection, each selected row takes that state too
static void tree_state_turned(const R2dGameTreeCfg *args, unsigned int state)
{
    const unsigned int first = tree_named(args);
    if (first >= s_tree.count)
    {
        return;
    }
    const unsigned int on = (tree_stated(&s_tree.rows[first], state) == 0u) ? 1u : 0u;
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        R2dGameTreeRow *const row = &s_tree.rows[at];
        const int named = (at == first) || ((args->at == REDDO2D_NONE) && (row->chosen != 0u));
        if (tree_reached(at, named, args->every, &top))
        {
            row->off = (state == GAME_TREE_OFF) ? on : row->off;
            row->hidden = (state == GAME_TREE_HIDDEN) ? on : row->hidden;
        }
    }
}

void r2d_game_tree_handed(const R2dGameTreeCfg *args)
{
    tree_state_turned(args, GAME_TREE_OFF);
}

void r2d_game_tree_eyed(const R2dGameTreeCfg *args)
{
    tree_state_turned(args, GAME_TREE_HIDDEN);
}

int r2d_game_tree_isolated(const R2dGameTreeCfg *args)
{
    (void)args;
    const int begins = s_tree.isolating == 0u;
    if ((s_tree.count == 0u) || (begins && (s_tree.pick.row == 0u)))
    {
        return 0;
    }
    unsigned int top = REDDO2D_NONE;
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        R2dGameTreeRow *const row = &s_tree.rows[at];
        const int named = (at == s_tree.pick.row) || (row->chosen != 0u);
        const unsigned int outside = tree_reached(at, named, 1, &top) ? 0u : 1u;
        const unsigned int before = begins ? row->hidden : 0u;
        row->hidden = begins ? outside : row->before;
        row->before = before;
    }
    s_tree.isolating = begins ? 1u : 0u;
    return 1;
}

void r2d_game_tree_opened(const R2dGameTreeCfg *args)
{
    (void)args;
    s_tree.opened = (s_tree.opened == 0u) ? 1u : 0u;
}

void r2d_game_tree_eyes(const R2dGameTreeCfg *args)
{
    R2dGameTreeEyes eyes = {.isolating = s_tree.isolating, .opened = s_tree.opened};
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        eyes.hidden += s_tree.rows[at].hidden;
    }
    *args->eyes_out = eyes;
}

unsigned int r2d_game_tree_states(const R2dGameTreeCfg *args)
{
    (void)args;
    return s_tree.count;
}

int r2d_game_tree_state(const R2dGameTreeCfg *args)
{
    if (args->at >= s_tree.count)
    {
        return 0;
    }
    const R2dGameTreeRow *const row = &s_tree.rows[args->at];
    const unsigned int hidden = (s_tree.isolating != 0u) ? row->before : row->hidden;
    *args->state_out = (R2dGameTreeState){.id = row->id,
                                          .bits = ((row->closed != 0u) ? R2D_GAME_TREE_STATE_CLOSED : 0u) |
                                                  ((row->off != 0u) ? R2D_GAME_TREE_STATE_OFF : 0u) |
                                                  ((hidden != 0u) ? R2D_GAME_TREE_STATE_HIDDEN : 0u) |
                                                  ((row->adopts != 0u) ? R2D_GAME_TREE_STATE_ADOPTS : 0u)};
    return 1;
}

// the order of the states by their identities
static int tree_state_order(const void *left, const void *right)
{
    // Explicit casts read the elements of the sort as the states that they are
    const unsigned long long one = ((const R2dGameTreeState *)left)->id;
    const unsigned long long other = ((const R2dGameTreeState *)right)->id;
    return (one > other) ? 1 : ((one < other) ? -1 : 0);
}

// the bits of the identity `id` among the `count` sorted `states`, 0 where none has it
static unsigned int tree_state_bits(const R2dGameTreeState *states, unsigned int count, unsigned long long id)
{
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = states[middle].id < id;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return ((low < count) && (states[low].id == id)) ? states[low].bits : 0u;
}

void r2d_game_tree_stated(const R2dGameTreeCfg *args)
{
    if (statement_sorted(args->states, args->count, sizeof(R2dGameTreeState), tree_state_order, g_game_editor_owner) ==
        REDDO2D_NONE)
    {
        return;
    }
    s_tree.isolating = 0u;
    // a text can name more than one default parent, and only the first of them counts
    unsigned int adopts = 1u;
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        R2dGameTreeRow *const row = &s_tree.rows[at];
        const unsigned int bits = tree_state_bits(args->states, args->count, row->id);
        row->closed = ((row->parent != 0u) && ((bits & R2D_GAME_TREE_STATE_CLOSED) != 0u)) ? 1u : 0u;
        row->off = ((bits & R2D_GAME_TREE_STATE_OFF) != 0u) ? 1u : 0u;
        row->hidden = ((bits & R2D_GAME_TREE_STATE_HIDDEN) != 0u) ? 1u : 0u;
        row->adopts =
            ((row->kind == R2D_GAME_TREE_INSTANCE) && ((bits & R2D_GAME_TREE_STATE_ADOPTS) != 0u)) ? adopts : 0u;
        adopts -= row->adopts;
        row->before = 0u;
    }
    tree_seen_listed();
}

int r2d_game_tree_hides(const R2dGameTreeCfg *args)
{
    if ((s_tree.count == 0u) || (s_tree.opened != 0u))
    {
        return 0;
    }
    // the layers, then the lights, then the placements, each with a row of the cell at least
    unsigned char *const lights = s_tree.hides + s_tree.layers;
    unsigned char *const placements = lights + s_tree.lights;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_tree.hides, .val = 0, .bytes = s_tree.room);
    unsigned int count[R2D_GAME_TREE_CARRIED + 1u] = {0u};
    for (unsigned int at = 0u; at < s_tree.count; at += 1u)
    {
        const R2dGameTreeRow *const row = &s_tree.rows[at];
        if ((row->hidden == 0u) || (row->kind == R2D_GAME_TREE_ROOM))
        {
            continue;
        }
        const int carried = row->kind == R2D_GAME_TREE_CARRIED;
        unsigned char *const table = (row->kind == R2D_GAME_TREE_LAYER)
                                         ? s_tree.hides
                                         : ((row->kind == R2D_GAME_TREE_LIGHT) ? lights : placements);
        // a bit of REDDO2D_HIDES_* is a byte
        table[row->index] |= (unsigned char)(carried ? REDDO2D_HIDES_LIGHT : REDDO2D_HIDES_SPRITE);
        count[row->kind] += 1u;
    }
    const unsigned int instances = count[R2D_GAME_TREE_INSTANCE] + count[R2D_GAME_TREE_CARRIED];
    args->hidden_out->layers = (count[R2D_GAME_TREE_LAYER] != 0u) ? s_tree.hides : NULL;
    args->hidden_out->lights = (count[R2D_GAME_TREE_LIGHT] != 0u) ? lights : NULL;
    args->hidden_out->placements = (instances != 0u) ? placements : NULL;
    return (count[R2D_GAME_TREE_LAYER] + count[R2D_GAME_TREE_LIGHT] + instances) != 0u;
}

// the row of the instance `index`, or NULL for none
static const R2dGameTreeRow *tree_instance(unsigned int index)
{
    return (index < s_tree.instances) ? &s_tree.rows[s_tree.placed[index]] : NULL;
}

int r2d_game_tree_barred(const R2dGameTreeCfg *args)
{
    const R2dGameTreeRow *const row = tree_instance(args->index);
    return (row != NULL) && (row->off != 0u);
}

int r2d_game_tree_unseen(const R2dGameTreeCfg *args)
{
    const R2dGameTreeRow *const row = (s_tree.opened == 0u) ? tree_instance(args->index) : NULL;
    return (row != NULL) && (row->hidden != 0u);
}

void r2d_game_tree_adopted(const R2dGameTreeCfg *args)
{
    for (unsigned int at = 0u; at < s_tree.instances; at += 1u)
    {
        s_tree.rows[s_tree.placed[at]].adopts = (at == args->index) ? 1u : 0u;
    }
}

unsigned int r2d_game_tree_adopter(const R2dGameTreeCfg *args)
{
    (void)args;
    unsigned int at = 0u;
    while ((at < s_tree.instances) && (s_tree.rows[s_tree.placed[at]].adopts == 0u))
    {
        at += 1u;
    }
    return (at < s_tree.instances) ? at : REDDO2D_NONE;
}

void r2d_game_tree_chosen(const R2dGameTreeCfg *args)
{
    unsigned int row = 0u;
    while ((row < s_tree.count) && ((s_tree.rows[row].kind != args->kind) || (s_tree.rows[row].index != args->index)))
    {
        row += 1u;
    }
    // the room is the first row
    s_tree.pick = tree_pick_of((row < s_tree.count) ? row : 0u);
    tree_chosen_kept(0);
    game_tree_revealed();
}

static void game_tree_revealed(void)
{
    unsigned int over = (s_tree.count != 0u) ? s_tree.rows[s_tree.pick.row].over : REDDO2D_NONE;
    while (over != REDDO2D_NONE)
    {
        s_tree.rows[over].closed = 0u;
        over = s_tree.rows[over].over;
    }
    tree_seen_listed();
}

void r2d_game_tree_picked(const R2dGameTreeCfg *args)
{
    *args->row_out = (s_tree.count != 0u) ? s_tree.rows[s_tree.pick.row] : (R2dGameTreeRow){.kind = R2D_GAME_TREE_ROOM};
}

static R2dGameTreeRow *game_tree_at(unsigned int row)
{
    return (row < s_tree.count) ? &s_tree.rows[row] : NULL;
}

static unsigned int game_tree_shown(unsigned int at)
{
    return (at < r2d_game_tree_seen(&(R2dGameTreeCfg){.at = at})) ? s_tree.seen[at] : REDDO2D_NONE;
}

static unsigned int game_tree_active(void)
{
    return s_tree.pick.row;
}

static void game_tree_activated(unsigned int row)
{
    s_tree.pick = tree_pick_of(row);
}

static void game_tree_followed(const unsigned char *marks)
{
    for (unsigned int at = 0u; at < s_tree.instances; at += 1u)
    {
        s_tree.rows[s_tree.placed[at]].followed = (marks[at] != 0u) ? 1u : 0u;
    }
}

static int game_tree_follows(unsigned int index)
{
    const R2dGameTreeRow *const row = tree_instance(index);
    return (row != NULL) && (row->followed != 0u);
}
