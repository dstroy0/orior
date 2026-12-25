# The game

A game is a text file in UTF-8 with the extension `.game`. It holds the logic of one game. Its parts are its view, its atlases
and its maps, its objects and their variables, the instances at its start, and its events. The words are the words of
GameMaker, and its maps are the maps of Tiled. A dot chain names each object, as a chain names each bone of a skeleton.

The read (`game.c`) checks each statement and refuses the whole file at the first fault. A refusal gives a reason and
the number of the line. No part of a refused file stays.

```text
game demo
view 480 270
speed 60
atlas hero hero.atlas
map level1 level1.tmx
font hud.pen 16
object actor depth 0 gravity 0.5
object hero.player sprite_index hero.idle
variable hero.player health 3
object enemy sprite_index hero.enemy
instance hero.player 40 200
create.hero.player self.alarm.0.set(s 2)
key.Left.down hero.player.x.add(px -2)
key.Left.pressed hero.player.sprite_index.set(hero.walk)
key.Left.pressed hero.player.image_xscale.set(-1)
pad.dpleft.down hero.player.x.add(px -2)
collision.hero.player.enemy self.health.add(-1)
step.hero.player self.health.below(1) self.destroy
animation_end.hero.player self.sprite_index.set(hero.idle)
create view.follow(hero.player)
draw_gui.hero.player draw_text(self.health px 8 8)
```

## Lines and words

A line splits into words as a line of a skeleton does (`skeleton_format.md`). A line with no words, and a line whose
first word begins with `;`, hold no statement. A number is decimal, with `-` before it where it is below 0, and with `.`
before its fraction. A truth is `true` or `false`.

## Places, speeds and turns

A place is in pixels, with x to the right and y down. A speed is in pixels for each step. A turn is in degrees, and a
turn above 0 goes counterclockwise on the screen, as GameMaker turns: 0 is right, 90 is up and 270 is down.

The world holds each number in 16.16, the fixed point of reddo2d. Thus a number of the file is from -32768 to 32767,
and the world keeps its fraction to 1/65536.

## The bounds

| Bound | Value |
|---|---|
| bytes of a file | 64 MiB |
| bytes of a line | 65535 |
| words of a statement | 512 |
| bytes of a name or a chain | 255 |
| words in the brackets of a chain | 8 |
| objects | 256 |
| variables of an object, with those of its parents | 8 |
| events | 2048 |
| conditions of an event | 4 |
| instances | 4096 |
| atlases and maps | 64 |
| sounds | 64 |
| sounds that one step plays | 16 |
| lights | 64 |
| points of a freeform light | 16 |
| keys of a light that name a variable | 4 |
| blend styles | 4 |

## The head

The first statement is `game` and a name. These statements can follow it at the top.

| Statement | Meaning | Value where it is absent |
|---|---|---|
| `view <width> <height>` | the size of the view in pixels, from 1 to 4096 | 320 180 |
| `speed <steps>` | the steps of each second, from 1 to 240 | 60 |
| `crop_frame <mode>` | how the view fills the window (The camera) | `windowbox` |
| `grid_snapping <mode>` | how the sprites align to the pixels of the view (The camera) | `none` |
| `filter_mode <mode>` | how `stretch_fill` and a zoom filter the view (The camera) | `retro_aa` |
| `atlas <name> <path>` | an atlas of reddo2d, or a skeleton that the game bakes at its start | none |
| `map <name> <path>` | a map of Tiled, a `.tmx` or a `.tmj` file | none |
| `font <path> <size>` | the `.pen` font of the texts of the game, at its size in pixels, from 4 to 256 | none |
| `sound <name> <path>` | a sound, a `.wav` file of PCM, an `.mp3` file or an `.ogg` file | none |
| `tilemap <map> <layer>` | the draw of a layer of tiles of a map, and its keys (Tilemaps) | the default of each key |
| `light <name> <kind>` | a light and its keys (Lights) | none |
| `light_point <light> <x> <y>` | a point of the shape of a freeform or a mesh light (Lights) | none |
| `caster_point <object> <x> <y>` | a point of the shape of a `shape_editor` shadow caster (Lights) | none |
| `blend_style <index> <mode>` | the blend of the light of a style (Lights) | the four styles of Unity |
| `hdr_emulation_scale <n>` | the most light that a style keeps, from 1 to 32767 (Lights) | the light is not kept |
| `light_render_scale <s>` | the scale of the light textures, from 0.0625 to 1 (Lights) | 0.5 |

A path goes from the folder of the game. The first map is the room where the game starts. A game with no map has a
room the size of its view.

## The camera

Three statements of the head are properties of the Pixel Perfect Camera of Unity. The `view` of the game is its
Reference Resolution. Each statement takes one word and comes once at most.

| `crop_frame` | How the view fills a window that is wider or taller than the view |
|---|---|
| `none` | no crop: the view is open across and down |
| `pillarbox` | bars at the left and the right, and the view is open down |
| `letterbox` | bars at the top and the bottom, and the view is open across |
| `windowbox` | bars at each side |
| `stretch_fill` | the view stretches to the largest part of the window that has its shape |

| `grid_snapping` | How the sprites align |
|---|---|
| `none` | a sprite stands at its place |
| `pixel_snapping` | a sprite draws at the nearest whole pixel of the view, and its place in the world stays |
| `upscale_render_texture` | the view draws at the scale 1, and its picture then takes the scale of the window |

| `filter_mode` | How `stretch_fill` and a zoom filter the view |
|---|---|
| `retro_aa` | bilinear: the edges of the pixels are softer, and the picture shimmers less |
| `point` | the nearest pixel: the pixels stay sharp |

An open side shows more of the room, up to the edge of the window. The crop does not change the size of the view of the
world. Thus `view.follow`, `outside_view` and each step are the same with each crop. The texts keep their places in
the view, and a text past its edge shows on an open side.

The upscale puts each thing at a whole pixel of the view, and each pixel of the view is a square in the window. The texts
draw at the pixels of the window.

`stretch_fill` first draws the view at its largest whole scale, with its texts. That picture then stretches through the
filter of `filter_mode`. A window smaller than the view shows it at the scale 1, made smaller.

A zoom is a view of another size than the Reference Resolution, from `view.size.set` or `view.size.add`. The
view then fills the same part of the window. Thus a smaller view shows larger pixels, and a larger view shows more of
the room. The tiles, the instances, the lights and the shadows all follow the zoom. An open side shows the room at the
size of the zoom. The texts and the bars of `draw_gui` keep their places and their size in the window.

The view of a zoom draws at the same scale as before, or at the scale 1 with the upscale, and its picture then
stretches. The filter of `filter_mode` applies with each crop while the view has another size than the Reference
Resolution. `point` keeps the pixels of a zoom sharp, and so does the upscale with each filter. A frame between two steps shows a size between those of the two
steps. Where the memory has no room for a large view, the window shows the part of it that fits, and the game goes on.

The snap of `pixel_snapping` also moves the view and each layer of the map to a whole pixel. The lights stay at their
places in the room. The Game view of the editor has no window of its own, and it shows each crop as `windowbox`.

## Maps

A map is orthogonal, isometric, staggered or hexagonal, as the `orientation` of Tiled names it, and it is finite. Its
tiles have a width and a height, each from 1 to 4096 pixels. A staggered and a hexagonal map take `staggeraxis` and
`staggerindex`, and a hexagonal map takes `hexsidelength`.

The data of a layer is CSV, or base64 with no compression, zlib, gzip or zstd. A tileset is in the map, or in a `.tsx`
or `.tsj` file of its own. The `tileoffset` of a tileset moves each of its tiles in the draw, `x` to the right and `y`
down. A gid that no tileset takes draws nothing. A room is the size of its map, at most 32767 pixels across and down.

An animated tile of a tileset plays its frames in the draw, each for its `duration` in milliseconds. The time is that of
the steps of the game, and each such tile of the map shows the same frame at a step. The animation starts again after
its last frame, and it stays on a frame with a `duration` of 0. The flags of the tile stay those of the tile in the map.

A property of a tile that is a bool and true is a flag of the tile. The flag `solid` makes the tile solid, and a
solid instance stops at it. The event `tile.<object>.<flag>` runs for an instance over a tile with the flag. The flag
`shadow` makes the tile a shadow caster. Each side of the tile that no other tile with the flag covers blocks the
light.

A cell of a map that is not orthogonal is a diamond or a hexagon. Its tile event and its shadow go by that shape. A tile
with the flag `solid` in a layer of such a map stops the game at its start. A tile of a hexagonal map that turns also
stops the game at its start.

Each layer of a map, and each group of layers, has these keys. Tiled gives them the same names in a `.tmx` and in a
`.tmj` file:

| Key | Value | Default |
|---|---|---|
| `offsetx`, `offsety` | the move of the layer across and down, in pixels | 0 |
| `parallaxx`, `parallaxy` | the share of the moves of the view that the layer takes, 1 for a layer of the room | 1 |
| `opacity` | the opacity of the layer, from 0 to 1 | 1 |
| `tintcolor` | a color `#rrggbb` or `#aarrggbb` that multiplies each color of the layer, with its alpha in the opacity | `#ffffff` |
| `visible` | 1 or `true`, else 0 or `false`: a layer with 0 does not draw | 1 |

A layer in a group adds the offsets of the group to its own. It multiplies its parallax, its opacity and its tint by
those of the group. It draws only where the group is visible too.

The object layers of a map put an instance of the object that the type of each object names. Tiled also calls the
type the class. An object of no type puts no instance, and a type that names no object stops the game at its start.
The instance comes at the top left of the object, and a tile object has its place at its bottom left.

An isometric map gives the place of an object along the axes of its cells. The instance comes where Tiled shows that
place. The place of a tile object is then the middle of its bottom.

A move to another room ends each instance of the room with no destroy event. GameMaker ends the instances of a room
that does not persist in the same way. Then the objects of the next room come with their create events.

A sprite is `<atlas>.<region>`: the regions of that name in the atlas, a frame for each, in the order of their
index. The bake of a skeleton names each region `<skeleton>.<animation>`. Thus a sprite of a skeleton is
`<atlas>.<skeleton>.<animation>`. It is the same sprite where the game takes the `.atlas` that the bake writes.

The origin of a frame is the pivot of its region. A region with no pivot has its origin at the top left of its
frame before the trim. The `duration` of the first region gives the time of each frame, and a sprite with none
moves a frame each step. A region that turns does not draw, and the game stops at its start.

## Tilemaps

A `tilemap` gives a layer of tiles the properties of the Tilemap and the Tilemap Renderer of Unity. It stands on one
line:

```text
tilemap level1 "back wall" sort_order bottom_left tile_anchor_y 1 material unlit
```

`<map>` is the name of a `map`. `<layer>` is the name of a layer of tiles in that map, in double quotes where it holds a
blank. Where layers of tiles share a name, the statement goes to the first of them. A layer has one `tilemap` at most. A
layer that the map does not hold, and a second `tilemap` of a layer, stop the game at the line of the statement.

| Key | Value | Default |
|---|---|---|
| `animation_frame_rate` | a multiple of the rate of the animations of the map file, 0 or more | 1 |
| `tile_anchor_x` | the place of a tile in its cell from the left, 0.5 for the middle | 0.5 |
| `tile_anchor_y` | the place of a tile in its cell from the bottom, 0.5 for the middle | 0.5 |
| `sort_order` | the corner whose tiles draw first: `bottom_left`, `bottom_right`, `top_left` or `top_right` | the `renderorder` of the map |
| `material` | the material of the tiles: `lit` takes the light of the lights, and `unlit` shows its own colors (Lights) | `lit` |
| `rendering_layers` | the rendering layers of the tiles, from 0 to 31, with a comma between two (Lights) | 0 |
| `detect_chunk_culling_bounds` | `auto` finds the bounds of the tiles, and `manual` takes them from the two next keys | `auto` |
| `chunk_culling_bounds_x` | the pixels past a cell to the left and the right that the draw still shows its tile for | 0 |
| `chunk_culling_bounds_y` | the pixels past a cell up and down that the draw still shows its tile for | 0 |

The anchor moves each tile by its way from the middle of the cell. In an orthogonal map, an anchor of 1 moves a tile by
half a cell, to the right for `tile_anchor_x` and up for `tile_anchor_y`. The two anchors of an isometric or a staggered
map go along the two axes of the cell. More `tile_anchor_x` goes to the right and up, and more `tile_anchor_y` to the
left and up. The same move on both goes straight up. The anchors of a hexagonal map go by the step from a column to the
next and from a row to the next.

A layer with no `sort_order` draws in the `renderorder` of its map file. `right-down` is `top_left`, `right-up` is
`bottom_left`, `left-down` is `top_right`, and `left-up` is `bottom_right`. A map with no `renderorder`, and a map that
is not orthogonal, draw as `top_left`.

A tile whose cell is out of the view draws where the bounds reach the view. The `auto` bounds come from the size, the
offset and the anchor of the tiles. A tile past the `manual` bounds does not draw, though its image can reach the view.

## Sounds

A sound is a WAV file of PCM in 8 or 16 bits, an MP3 file, or an OGG file of Vorbis. It has one or two channels, and
from 8000 to 192000 frames a second. The first bytes of the file say its format, whatever its name ends with. The game
reads each sound once as it starts. It takes the frames to 48000 a second in two channels, and one channel goes to
both. A sound plays for 10 minutes at most.

`audio_play_sound` plays the sound once, in a voice of its own, and 32 voices play at once. Where all of them play,
the sound takes the voice that is furthest into its sound. The sounds of a step play after the step, in their order.
A step plays 16 sounds at most, and a sound after them does not play.

The world keeps the sounds of each step, and the digest of the step holds them. The sound device does not change the
world. Thus a replay gives the same digests on a machine with no sound device.

## The draw

The draw has four layers, and the `layers` of a light and the `caster_layers` of an object name them. They draw in this
order:

| Layer | What it holds |
|---|---|
| `far` | the image layers of the map before its first tile layer |
| `near` | the other layers of the map before its first object layer |
| `instances` | the instances |
| `front` | the layers of the map after its first object layer |

Inside `far`, `near` and `front`, the layers draw in the order of the map. A map with no object layer has no layer in
`front`.

A layer of tiles draws the tiles in the view alone. Its parallax moves it by that share of the moves of the
view, and its opacity and its offset apply. A tile can flip across and down, and it can turn across its diagonal. A
tile that turns is as high as it was wide, and its bottom stays on the bottom of its cell. A tileset needs an image
of its own. The image is a PNG file or an SVG file.

The sprites and the tiles draw at the pixels of the window, or at the scale 1 with the upscale of `grid_snapping`. The
view shows at the largest whole scale that fits the window. Each skeleton bakes again at that scale, and each SVG paints at that scale. A PNG takes each pixel as a square
of that side. A PNG page with the `Linear` filter keeps its pixels, and the window blends them at that scale. The game does this work once at its start, and again where the scale changes.

The boxes of the sprites
stay in the pixels of the view. Thus a replay gives the same steps at each size of the window.

The instances draw in the order of their depth, the greatest depth first. `image_xscale` and `image_yscale` scale the
sprite about its origin, and a negative one also mirrors it. `image_angle` then turns it about its origin. A scale of 0
draws nothing.

Live limbs take the scale and the turn at each end of each capsule. A capsule has one radius, and it takes the greater
of the two scales. Live limbs with a ragdoll take the mirror alone.

`image_alpha` is the opacity of the sprite. `image_blend` multiplies each color of the sprite, as GameMaker tints a
sprite, and white keeps the colors.

A sprite with a scale or a turn takes its pixels through the `filter` of its page in the `.atlas`. The second word of
`filter` is the filter that enlarges. `Nearest` gives each pixel one texel, and it is the default. `Linear` blends four
texels. The first word of a `MipMap` pair counts, as reddo2d has one size of each image.

In a window of a larger scale, each sprite on a `Linear` PNG page blends its texels too. An image that a map also draws
keeps its squares there.

Each frame of the window draws the instances and the view between their places before the step and after it. Thus the
motion is smooth at any speed of the monitor. A scale and a turn show as they are after the step.

## The run

The game compositor runs a game in a window of its own:

```text
reddo2d <game> [--record <replay> | --replay <replay>] [--speed <steps>]
```

The window opens at the largest whole scale of the view that fits three quarters of the largest monitor. The game
steps `speed` times each second, and at most 8 steps come between two frames. The game ends where the window
closes, or where an action ends it.

The preview of the editor also runs a game, beside its text or alone over it. The game runs from the text in the
editor, and its other files read from beside its file. Each change of the text begins the game again. The view shows
at the largest whole scale that fits the preview, and the sounds play. A click on the preview gives the keys and the
pads to the game, and a click outside it gives them back to the editor. The edge of the preview shows in the signal
color while the game has the keys.

`--record` puts the inputs and the digest of each step into the replay file as the game ends. `--replay` takes the
inputs from the replay file in place of the keys and the pads. It ends after the last step of the file, or at the
first step whose digest differs, and it says which.

`--speed` gives the steps of each second, from 1 to 240, in place of the `speed` of the game. A step does the same
work at each speed, and the digests stay the same. A slow speed shows fast action one step at a time, and a replay at
a slow speed shows each step of a record.

A replay file is a text of lines. Its head names the game. Each input comes before its step, and the digest of the
world comes after the step:

```text
replay demo
0 key Left pressed
0 pad 0 axis 0 -12000
0 digest 000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f
1 key Left released
```

A key is `pressed` or `released`. A pad input is `button`, `axis`, `joined` or `left`, with its pad, its control and
its value. A `blur` is the loss of the focus of the window, and each key that is down lets go. A digest is 64 hex
digits. A step with no digest goes on with no check.

## Objects

`object <chain>` and the keys of the object. The parent of an object is the object of the longest front of its chain,
as GameMaker gives an object its parent. An object comes after its parent. A key that an object leaves out takes the
value of its parent, and of the default where it has no parent.

| Key | Value | Default |
|---|---|---|
| `sprite_index` | a sprite | none |
| `mask_index` | a sprite, whose first frame gives the box of a collision | the sprite |
| `depth` | the order of the draw: a greater depth draws first | 0 |
| `visible` | a truth | `true` |
| `active_self` | a truth: an instance comes active | `true` |
| `solid` | a truth: the solid tiles of the room stop the instance | `false` |
| `image_speed` | the frames of the sprite that each step moves, times the speed of the sprite | 1 |
| `image_xscale`, `image_yscale` | the scale of the sprite across and down, as GameMaker gives it: 1 is no scale, and a scale below 0 also mirrors the sprite | 1 |
| `image_angle` | the turn of the sprite in degrees, as GameMaker turns: 90 is up | 0 |
| `image_alpha` | the opacity, from 0 to 1 | 1 |
| `image_blend` | the tint of the sprite, 6 hex digits of red, green and blue | `ffffff` |
| `hspeed`, `vspeed` | the speed across and down | 0 |
| `gravity` | the speed that each step adds | 0 |
| `gravity_direction` | the turn of the gravity | 270 |
| `friction` | the speed that each step takes off | 0 |
| `pushbox` | the width of the box that pushes, in pixels, centered on the place of the instance | 0, no push |
| `root_motion` | a truth: the root motion of the sprite moves the instance across | `false` |
| `ragdoll` | a truth: the live limbs of the sprite draw from a ragdoll | `false` |
| `strength` | the part of the gap to the pose that a drive of the ragdoll closes in one step, from 0 to 1 | 0.25 |
| `damping` | the damping of the drives of the ragdoll, a part of the critical damping, from 0 to 1 | 1 |
| `falloff` | the part of the strength that each joint of the ragdoll keeps from the joint above it, from 0 to 1 | 0.5 |
| `density` | the mass of each square pixel of the body, from 0 to 16 | 0.5 |
| `static_friction` | the part of the depth of a contact inside which a point of the ragdoll does not slide, from 0 to 1 | 0.8 |
| `dynamic_friction` | the part of the depth of a contact that a sliding point loses from its speed, from 0 to 1 | 0.5 |
| `restitution` | the part of the speed of a point into a contact that comes back, from 0 to 1 | 0.1 |
| `slack` | the radians that a joint of the ragdoll bends past the range of the frames of its skeleton, from 0 to pi | 0.26 |
| `light` | a light that follows the instance (Lights) | none |
| `light_x`, `light_y` | the place of the light from the place of the instance, in pixels | 0 |
| `shadow_caster` | the source of the shape that blocks the light: `none`, `shape_editor`, `sprite_renderer`, `collider_2d` or `sprite_skin` (Lights) | `none` |
| `casting_option` | the shadows of the caster: `self_shadow`, `cast_shadow`, `cast_and_self_shadow` or `none` | `cast_shadow` |
| `caster_layers` | the layers that the caster shadows, `far`, `near`, `instances` and `front`, with a comma and no space between two | all four |
| `alpha_cutoff` | the alpha of the sprite of the caster, from 0 to 1, at and above which the sprite is the renderer of the caster | 0.1 |
| `trim_edge` | the pixels that the shape of the caster goes in before it casts, 0 or more | 0 |
| `composite` | the composite group of the caster, a whole number from 0 to 32767, 0 for no group | 0 |
| `rendering_layers` | the rendering layers of the sprite, each a whole number from 0 to 31, with a comma and no space between two (Lights) | 0 |
| `material` | the material of the sprite: `lit` takes the light of the lights, and `unlit` shows its own colors (Lights) | `lit` |

The mask of an instance takes the two scales and then the turn. The box of a collision goes along the axes, and it holds
each corner of the turned mask. A scale of 0 gives a mask with no area. It touches no other instance, it is over no
tile, and no solid tile stops it.

A pushbox goes across by its width, and down from the top to the bottom of the mask. Last in each step, after the
motion, the solid tiles and the ragdolls, two instances whose pushboxes overlap move apart across. Each moves by half
of the overlap, less 2/65536 of a pixel that stays. Thus two instances at rest against each other stay still. The
instance at the left goes left. Where the solid tiles stop the half of one instance, the other takes that part too.

Thus an instance that walks into another pushes it at half its speed, as the pushboxes of a fight game push. The
pushbox is apart from the mask, and only the masks give collisions.

Root motion is the move of the root that the frames of a sprite give, as Spine gives it. The `root` of each region
holds the place across of the root at its frame and at the next frame. In each step, after the motion, the frame of
an instance with `root_motion` moves. Then the instance moves across by the change of the root, and the part of a
frame gives a part of that change. A pass of the end of the loop adds the root of the whole loop.

The move takes the `image_xscale` of the instance and then goes along its `image_angle`. A scale below 0 turns the move
round, and an `image_speed` below 0 moves the instance back. The pushes and the solid tiles come after, and they stop
the move as they stop the motion.

A ragdoll is a set of points, as `skeleton_format.md` gives them. A point is at the origin of each bone of the live
limbs, and one more is at the far end of each last bone. A link holds each point at its length from its parent.

In each step, after the blends, the pose of the sprite gives the place of each point in the room. A blend after a change
of the sprite moves the places from the pose where it starts, as it moves the drawn limbs. The step then has 4 substeps,
as extended position based dynamics with small steps solves a body. In each substep each point moves by its speed and
its gravity, and the gravity across is the wind. A drive pulls the root toward its place in the pose, which moves
through the step. Thus the ragdoll follows the instance with no lag.

Each other point has a drive at its joint. The drive turns the bone of the pose by the turn of the reference bone above
it in the ragdoll. It then pulls the point toward the end of that bone. A joint on the root takes the upright line of
the body as its reference bone. Thus a hit bends the joints that it lands on, and the rest of the body keeps its shape.

Then each joint stays inside its limits, the links hold, and the solid tiles and the floor of the room stop the points.
Last, the links hold again after the stops. Thus a foot that holds to the floor does not pull its leg apart. A root with
a strong drive is heavy, and the links move it little.

A drive is a spring with a damper, as the physics constraint of Spine has. The `strength` is the part of the gap to the
pose that the spring closes in one step. A `strength` of 1 holds the pose rigidly. The `damping` is a part of the
critical damping. At a `damping` of 1 a limb comes to its pose and stops with no swing past it. A lower `damping` lets
it swing past the pose and back.

The joints on the root have the whole strength. So do the points on the line of the body from the root up to the head.
Each other joint keeps the `falloff` of the strength of the joint above it. Thus the body holds its pose and its head
up, and the hands and the feet hang loose.

The drives hold the body up against the gravity. A point takes the part of the gravity that the strength of its joint
does not hold. The mass of a point does not change the swing of its drive. Thus a heavy body and a light body follow the
pose at the same speed. The gravity and a hit move them by their masses.

The limits of a joint are the least and the most angle of its bone from its reference bone over the frames of the
skeleton. Each limit lets the bone go the `slack` past it. A bone that bends past a limit turns back onto it about its
joint. Thus a knee does not bend the wrong way, and a head does not swing round its neck. A joint whose range is a whole
turn has no limit. A sprite with a scale of -1 on one axis has its limits mirrored.

An instance that turns, as the sign of its `image_xscale` or its `image_yscale` changes, mirrors its ragdoll at that
step. The points, their places in the pose and the planted feet mirror about the place of the instance before the step.
Each point keeps its speed, and the spin turns the other way. Thus the body turns at once, as its sprite turns, and the
limbs do not swing across it. A limp ragdoll does not turn.

A point that a tile or the floor stops is in a contact. The depth of the contact is the part of its move that the stop
takes off. A point that moves along the contact less than the `static_friction` of the depth stays still. Else the
`dynamic_friction` of the depth comes off its speed along the contact. A point that hits a contact faster than twice its
gravity in a substep comes back at the `restitution` of its speed. Thus a foot plants, slides a little, and a body that
falls bounces little.

At a strength of 0 the ragdoll falls limp, as a fighter falls when a hit lands on it. At that step each point takes
the speed of the instance. The body then flies with the whole gravity, and no drive pulls the root. A joint below the
joints on the root keeps an eighth of the strength, and the body keeps a loose shape inside its limits. While it is
limp, the instance moves across under the root. At the step its strength comes back, the instance moves across to the
root, and the pose rises from there.

The live limbs draw from the points of the ragdoll, each bone turned from the pose to its bone in the ragdoll. A game
has 16 ragdolls at most, and an instance past them draws its pose.

Each instance is a body, as a fixture of GameMaker is. Its mass comes from its `density`. Each bone of a ragdoll is a
rod with the mass of its length at that density. Each end of the bone takes half of the mass. An instance with no
ragdoll has the mass of the area of its mask.

A spring and a link share the pull between their two points by their masses. Thus a light hand moves more than the heavy
body that it hangs from.

The body also has a moment of inertia about the center of its mass. Each rod adds its own inertia, and the parallel
axis adds its mass times the square of the way to the center. In each step the inertia comes from the pose. The spin
then changes as the inertia changes, and the angular momentum stays. Thus a tuck turns faster.

An impulse adds the impulse over the mass to the speed. It acts at the place of `other`, or at the center where the
event has no `other`. Its turn about the center, over the inertia, adds to the spin. The speed across turns to the
side that `other` faces, else to the side that `self` faces. The impulse then turns by the `image_angle` of that
instance.

Points of a ragdoll inside 12 pixels of the place take the speed once more, and the body bends there. Thus the same
impulse moves a heavy body less, and a hit high on the body turns it.

The spin turns the body, and the pose of a ragdoll turns about its center. A body on the floor has no spin, and a
body that stands springs back upright by its `strength`. At the step that a ragdoll falls limp, each point takes the
speed and the spin of the body. At the step that it rises, the body is upright with no spin.

Each `ik` of the skeleton is a reach of its limb, as `skeleton_format.md` gives it. In each step, before the springs,
the reach turns the pose of the limb toward a place. The end goes to the place, and the joint keeps the length of each
bone. A place that `skeleton_bone_state_set` gives holds for one step. A relative place goes from the place of `self`,
and it takes the scales of `self` and then its turn. The reach takes the whole mix, and the mix of the `ik` holds for
the bake alone.

A foot stays where it lands. The end of a reach is on the floor where a solid tile stopped the bottom of the
instance, and the strength is above 0. The pose must also put the end at most 2 pixels above the bottom of the mask, or
below it. The foot then stays at that place while its pose stays inside 2 pixels of it across. Past that, the foot
slides with its pose and stays 2 pixels from it.

A planted foot lies on the bottom of the mask. Thus its drive does not
press it into the floor, and its friction comes from its weight alone.

An object name must not begin with a word of the game: `self`, `other`, `instance`, `view`, `room`, `game`, `layer`
or `draw_text`.

## Variables

`variable <object> <name> <value>` gives each instance of the object, and of each object that has it as a parent, the
variable `<name>` at the value. An object that names a variable of its parent gives it a new value. A variable must not
have the name of a variable that the world keeps.

## Instances

`instance <object> <x> <y>` and its keys put an instance of the object at the place when the game starts, in the room
where the game starts. The objects of the first room come after them. The keys are these:

| Key | Value |
|---|---|
| `depth` | the depth of the instance |
| `visible` | a truth: the instance draws |
| `image_speed` | the speed of its image |
| `image_xscale`, `image_yscale` | its scales |
| `image_angle` | its turn in degrees |
| `image_alpha` | its opacity, from 0 to 1 |
| `active_self` | a truth: the instance comes active |
| `name` | its name, as a GameObject of Unity has one, in quotes where it has a blank |
| `parent` | the name of its parent, an instance of a line before it |

Each key of a value takes the place of the value of the object for that instance alone. An instance with no key has the value of
its object. The create event of the instance runs after its values.

No two instances of the start have one name. An instance with a parent is a child, and its line gives its place, its
scales and its turn inside those of its parent. A name of no instance, or of one on the same line or a later one, stops
the game at the line of the child.

A child moves, turns and scales with its parent, as the Transform of Unity does. Its own rules and its own motion read
and write its values in the room, and it keeps its new values inside its parent. A child with a turn in a parent with
two sizes of scale has a skew, and it draws with it. The end of a parent ends each of its children, with their destroy
events. An instance that comes in the play has no parent until a rule gives it one (Actions and conditions).

The children take the change of their parents two times in a step: after the solid tiles stop the instances, and before
the view moves. Thus a rule reads the place that a child had at the last of the two. The solid tiles do not stop a child
that its parent takes along. Two instances with one parent at the top do not push each other.

An instance is active where its own `active_self` is true, and that of each instance above it, as `activeInHierarchy`
of Unity is. An instance that is not active stays in the world with its values and goes with its parent. It runs no
event, it does not move, it has no mask and it does not push. Its alarms wait, and its frame stays. It does not draw,
and it has no light and no shadow caster.

The create event of an instance that comes not active waits until the first time that it is active. An instance that
never was active ends with no destroy event. These are the rules of `Awake` and `OnDestroy` of Unity.

## Lights

The lights of a game are the 2D lights of Unity. A light is `light <name> <kind>` and its keys. The kind is one of
these:

| Kind | Light |
|---|---|
| `global` | the same light at each pixel of its layers |
| `spot` | a light at a place, out to its outer radius, inside its outer angle |
| `freeform` | a light inside the shape of its points, with a band of falloff outside the shape |
| `sprite` | the light that the colors of a sprite give, over the sprite at its place |
| `mesh` | the light of the triangles of its points, whole, with no falloff, as the mesh of a Light2DProvider of Unity is |

An object names a light with its `light` key. Each instance of the object carries a copy of the light, at the place of
the instance plus `light_x` and `light_y`. A spot, freeform, mesh or sprite light lights only through those
instances. A global light lights once, whether an object names it or not. The light of an instance and its shadow
caster are in the world while the instance is, whether it is visible or not. Each frame of the window puts them
between the places before the step and after it, as it puts the instance.

Unity uses one global light for each blend style on each layer. So two global lights with one blend style and a layer
in common stop the read at the line of the second.

The light of an instance takes the scale and the turn of the instance. The `image_xscale` and the `image_yscale` scale
its place from the instance, the points of a freeform or a mesh light, and the box of a sprite light. The `image_angle`
then turns them, and it turns the direction and the shadow angle. The radius, the falloff and the shadow length keep
their pixels.

A negative scale mirrors the place, the direction and the points. The sprite of a sprite light goes to the other side
of the place, and its colors do not mirror. A sprite light or a mesh light with a scale of 0 lights nothing.

A shadow caster takes its shape from its source, as Unity's Shadow Caster 2D does. A `collider_2d` caster is the box
of the mask of the instance, as the collisions take it. A `shape_editor` caster is the shape of the `caster_point`
statements of its object, in their order, in pixels from the place of the instance. The points take the scale and the
turn of the instance. A child object takes the points of its parent where it has none of its own.

A shape of 1 or 2 points stops the game at the line of the object. A `shape_editor` caster with no points is the
mask of the instance. A `caster_point` of an object of another source stops the game at the line of the point.

A `collider_2d` caster whose sprite has live limbs and a ragdoll casts a box for each body of its ragdoll. Unity
gives each collider of a ragdoll its own shape the same way. The box goes along the bone of the body, and it holds
each capsule of the slot of the body. A `sprite_skin` caster is the box of the points of the bones of the live limbs.
Unity takes the bounds of the bones of a Sprite Skin the same way. A point that the ragdoll holds is at its place in the ragdoll,
and each other point is at its place in the pose.

A `sprite_skin` caster whose sprite has no live limbs is the mask of the instance. A `collider_2d` caster with no live
limbs or no ragdoll is the mask of the instance too.

The `casting_option` sets the shadows of a caster. A caster with `cast_shadow` or `cast_and_self_shadow` casts a
shadow from its edges. A caster with `self_shadow` or `cast_and_self_shadow` takes its own shadow on its sprite. Any
other caster keeps the shadow off its sprite.

The pixels of the sprite at and above the `alpha_cutoff` are the renderer of the caster on the `caster_layers`. A
caster that draws no sprite has no renderer, and its shape takes the place of the renderer. A tile with the flag
`shadow` casts on each layer, and its cutoff is 0.1.

The `trim_edge` moves each edge of the shape of a caster in by its pixels before it casts, as Unity's Trim Edge does.
A shape that the trim closes or turns inside out casts nothing. The casters of one `composite` group above 0 cast the
outline of their union, as the casters under a Composite Shadow Caster 2D of Unity do. An edge of one of them that
goes into another of the group casts only its part outside. The tiles with the flag `shadow` of a map are one group in
the same way.

A `sprite_renderer` caster is the outline of the frame on show of the mask of the instance. Where the object has no
mask, it is the outline of the frame on show of the sprite of the instance. Unity's Shadow Caster 2D takes the shape of
the sprite in the same way. The outline goes round the pixels whose alpha is at or above the `alpha_cutoff` of the
object. It starts at the first such pixel in the order of the rows. It keeps each pixel that touches the shape at a
side or at a corner.

Each corner that the outline keeps is the corner farthest from the lines between the corners before it. It stops where
no corner is more than half of the diagonal of a pixel from those lines. Thus a stair of single pixels goes, and an arm
one pixel wide keeps its corners. The outline takes the scale and the turn of the instance.

Each frame of each sprite of pixels has its outline at each alpha cutoff of the `sprite_renderer` casters. Thus a change
of the sprite or the mask in the play casts the shape of the new frame. The outlines take one cell at their count when
the game starts. A `sprite_renderer` caster of a sprite with live limbs casts a shape of eight sides about each
capsule of the limbs. The sides of each shape touch its capsule.

The lights, their points and the sides of the casters of a frame have no bound of count. They take one cell at their
count. A frame of more than that cell holds takes a larger cell, and the cell before it goes back.

A `sprite_renderer` caster whose object has no mask and no sprite stops the game at the line of the object.

Each image of the game can have a normal map and a mask beside it. A page, a tileset or an image layer `<name>.png`
or `<name>.svg` has its normal map in `<name>_n.png` and its mask in `<name>_m.png`. Each is a PNG at the size of the
image, and its colors are values. Thus the alpha does not multiply them.

An image with no such file has none. A sprite on a layer that a light lights reads the normal map and the mask of its
page. A normal map or a mask of another size stops the game at its start.

A page that the game bakes from a skeleton takes them from the art of the skeleton. The image `<path>` of the art has
its normal map in the image `<path>_n` and its mask in the image `<path>_m`. Each is a PNG file or a group of the SVG
file, as the image is. An image of that art with no such image shows the flat normal and white. A skeleton of strokes
alone has none.

A bake that writes an atlas writes the two beside each page, under the names above.

| Key | Value | Default |
|---|---|---|
| `color` | 6 hex digits of red, green and blue | `ffffff` |
| `alpha` | the opacity of the light, from 0 to 1 | 1 |
| `intensity` | the multiplier of the color, 0 or more | 1 |
| `layers` | the layers that the light lights, `far`, `near`, `instances` and `front`, with a comma and no space between two | all four |
| `rendering_layers` | the rendering layers that the light lights, each a whole number from 0 to 31, with a comma and no space between two | 0 |
| `blend_style` | the blend style of the light, from 0 to 3 | 0 |
| `order` | the order of the light in its blend style, a whole number: a lower order draws first | 0 |
| `overlap` | `additive` adds the light to the light under it, and `alpha_blend` lays it over by its alpha | `additive` |
| `inner_radius`, `outer_radius` | the radius of the full light and the radius where the light ends, in pixels | 0 100 |
| `inner_angle`, `outer_angle` | the angle of the full light and the angle where the light ends, in degrees, from 0 to 360 | 360 360 |
| `direction` | the turn of the middle of the angle | 90 |
| `falloff` | the width of the band outside the shape of a freeform light, in pixels | 50 |
| `falloff_strength` | the curve of the falloff, from 0 to 1: a greater strength ends the light sooner | 0.5 |
| `sprite` | the sprite of a sprite light | none |
| `cookie` | the sprite whose frame multiplies the color and the alpha of a spot, freeform or mesh light, over the box of the light, turned with its direction | none |
| `shadows` | a truth: the shadow casters block the light | `true` |
| `shadow_strength` | the part of the light that a shadow blocks, from 0 to 1 | 0.75 |
| `shadow_softness` | the blur of the edge of a shadow, from 0 to 1 | 0.3 |
| `shadow_falloff` | the curve of the soft edge, from 0 to 1 | 0.5 |
| `shadow_color` | 6 hex digits: the light in a shadow takes this color times its own, by the part that the shadow blocks | `000000` |
| `shadow_length` | the length of a shadow past the edge that casts it, in pixels: 0 gives a shadow to the end of the light | 0 |
| `shadow_angle` | the turn of every shadow in degrees, as from a sun: a light that names none sends each shadow away from it | none |
| `shadow_side_softness` | the part of the softness at the sides of a shadow, from 0 to 1 | 1 |
| `shadow_back_softness` | the part of the softness at the end of a shadow, from 0 to 1: the shadow fades over that part of its length | 0 |
| `shadow_alpha` | the part of the strength that a shadow keeps, from 0 to 1 | 1 |
| `volume` | the part of the light that shows in empty space, from 0 to 1 | 0 |
| `volume_color` | 6 hex digits: the color of the light in empty space | the `color` of the light |
| `volume_shadow` | the part of that light that a shadow blocks, from 0 to 1 | 0 |
| `normals` | the normal maps that the light reads: `disabled`, `fast` or `accurate` | `disabled` |
| `normal_distance` | the height of the light over the plane of the sprites, in pixels | 300 |

The defaults are the values of a new light of Unity, at 100 pixels to a unit of Unity. An inner radius must not be
past the outer radius, and an inner angle must not be past the outer angle. A sprite light must name a sprite. Another
kind must not name one.

A key of a number can name a variable in place of a number. Then each instance that carries the light gives that key
the value of its own variable in each draw. Thus a rule changes the light, as an animation clip of Unity animates the
values of a Light 2D. The variable is one that the object of the instance has, or one that the world keeps.

The value of the variable keeps to the range of its key, and a blend style or an order takes its whole part. An inner
radius or an inner angle keeps to its outer value. A light has 4 such keys at most. A global light names no variable,
since no instance carries it. An object whose light names a variable that the object does not have stops the game at
the line of the object.

Only a spot, a freeform or a mesh light names a cookie. The box of a spot is its outer radius on each side. The box of a
freeform light holds its points and its falloff band. The box of a mesh light holds its points. Up in the cookie is the
direction of the light. The box turns with the instance.

A sprite light or a cookie shows the frame that the whole part of the image index of its instance names. The frame
keeps to the frames of the sprite, as the draw of the sprite keeps it. So the light plays with the animation of the
instance.

An `accurate` light takes the direction to the light at each pixel of a normal map. A `fast` light takes it at the
four corners of its box, as Unity takes it at the vertices of the mesh of the light. Then it blends the four across the
box with no new unit length. The box of a sprite light is its sprite.

The `rendering_layers` of a light and of a sprite are the rendering layers of Unity. Layer 0 is the Default layer. A
light lights a sprite only where the two share a rendering layer. A tile is on the Default layer, or on the
`rendering_layers` of its `tilemap`. A `global` light and the light of a light in empty space light every rendering
layer. A layer from 32 on, or a layer that comes twice, stops the game at its line.

A sprite with the `unlit` material takes no light and reads no normal map, as the Sprite-Unlit material of Unity draws
it.

`light_point <light> <x> <y>` puts a point at the end of the shape of a freeform light, from the place of the light.
A shape has 3 points at least, and it takes each point that the file gives it. A freeform light with no points is
a square 100 pixels on a side about its place.

The points of a mesh light are its triangles, three points for each in the order of the file. A mesh light has one
triangle at least. A count of points that is not a whole number of triangles stops the game at the line of the light.
The light is whole inside each triangle and ends at its edges. A mesh light has no `falloff` band. A point on a
light of another kind is a refusal.

`blend_style <index> <mode> [mask <channel> [inverted]]` gives the blend of a style. The light of the style multiplies
the colors of the layers, adds to them, or takes from them, as the mode is `multiply`, `additive` or `subtractive`. A
mask reads one channel of the mask page of each sprite, `r`, `g`, `b` or `a`, and it scales the light by that
channel. The alpha of a mask does not change its other channels. `inverted` scales the light by 1 less the channel.
Each style comes once at most.

A game that gives no style has the four styles of a new 2D renderer of Unity:

| Style | Mode | Mask |
|---|---|---|
| 0 | `multiply` | none |
| 1 | `additive` | none |
| 2 | `multiply` | `r` |
| 3 | `additive` | `r` |

`hdr_emulation_scale <n>` is the HDR Emulation Scale of the 2D renderer of Unity, where its light textures hold 8 bits.
The light of each style at a pixel is then kept from 0 to n, and it steps in 255 levels of n. Thus the scale 1 keeps
the light of each style at 1, and the light of two lights over a pixel adds to 1 at most. A game without the statement
keeps the whole light of each style, as a light texture of HDR holds it. The statement comes once at most.

`light_render_scale <s>` is the Light Render Scale of the 2D renderer of Unity. A side of its light texture is the side
of the view times s, as a whole number, 1 at least. Each texel takes the light at its center. Each pixel then blends
the four texels about it, as a bilinear sample reads them. Thus a lower scale gives softer light for less work.

A game without the statement takes 0.5, as a new 2D renderer of Unity does. The scale 1 makes the light at each pixel.
The statement comes once at most.

## Events

An event is a line: the chain of the event, then its conditions, then its action. The action runs where each condition
holds. The lines of one event run in the order of the file, as the actions of a GameMaker event do.

| Event | When it runs |
|---|---|
| `create` | once, when the game starts |
| `create.<object>` | when an instance of the object comes |
| `destroy.<object>` | when an instance of the object goes |
| `step` | once in each step |
| `step.<object>` | in each step, for each instance of the object |
| `alarm.<n>.<object>` | when the alarm `<n>` of an instance, from 0 to 7, comes to 0 |
| `collision.<object>.<other>` | in each step, for each instance of the object whose mask touches the mask of an instance of the other |
| `key.<key>.pressed`, `.released`, `.down` | in the step where the key goes down, in the step where it comes up, and in each step while it is down |
| `pad.<button>.pressed`, `.released`, `.down` | the same for a button of any pad |
| `pad.<n>.<button>.pressed`, `.released`, `.down` | the same for a button of the pad `<n>` alone, from 0 to 7 |
| `animation_end.<object>` | when the sprite of an instance passes its last frame |
| `outside_room.<object>` | in each step where the mask of an instance is all outside the room |
| `outside_view.<object>` | in each step where the mask of an instance is all outside the view |
| `tile.<object>.<flag>` | in each step where the mask of an instance is over a tile of the room with the flag |
| `draw_gui` | once in each frame of the window, over the view |
| `draw_gui.<object>` | in each frame, for each visible instance of the object |

An event of an object runs for each instance of the object and of each object that has it as a parent. An object with
lines of its own for an event runs those lines alone, as GameMaker gives an object the events of its parent. A
collision looks for the nearest of the object and its parents with lines for the other object or its parents. It runs
the lines for the nearest of the other object and its parents.

A key is the name of a key as the window gives it: `Left`, `A`, `Space` or `Shift`. A pad has
its number in the order that the pads join, from 0. A button has its name in the mapping of SDL: `a`,
`b`, `x`, `y`, `back`, `guide`, `start`, `leftstick`, `rightstick`, `leftshoulder`, `rightshoulder`, `lefttrigger`,
`righttrigger`, `dpup`, `dpdown`, `dpleft` or `dpright`.

## Who an action moves

`self` is the instance of the event. `other` is the instance that the masks of a collision touch. In an event of an
object, the name of the object is `self`, and in a collision the name of the other object is `other`.

In `create`, `step`, `key` and `pad`, a line whose action names an object runs for each instance of the object, as
`self`. Another object in an action moves each instance of that object. A condition names `self`, `other`, or the
count of the instances of an object.

## Actions and conditions

An action or a condition is a chain: who it moves, a dot, the verb, and the values in brackets.

| Verb | Meaning |
|---|---|
| `<variable>.set(<value>)` | the variable takes the value |
| `<variable>.add(<value>)` | the value adds to the variable |
| `<variable>.multiply(<value>)` | the variable takes its product with the value, which has no unit |
| `alarm.<n>.set(<steps>)` | the alarm counts down from the steps; `s` or `ms` before a time |
| `destroy` | the instance goes |
| `parent.set(<who>)` | the instance gets a parent, and it stays at its place in the room |
| `parent.set(<who> local)` | the instance gets a parent, and it keeps its values inside its parent |
| `<variable>.below(<value>)`, `.above`, `.equal` | a condition: the variable is below, above or equal to the value |
| `number.below(<value>)`, `.above`, `.equal` | a condition of an object: the count of its active instances |

The variables that the world keeps are `x`, `y`, `hspeed`, `vspeed`, `speed`, `direction`, `gravity`,
`gravity_direction`, `friction`, `image_index`, `image_speed`, `image_xscale`, `image_yscale`, `image_alpha`, `depth`,
`visible`, `sprite_index`, `mask_index`, `strength`, `damping`, `phy_mass`, `phy_rotation`, `phy_angular_velocity`,
`image_angle`, `local_x`, `local_y`, `local_xscale`, `local_yscale`, `local_angle` and `active_self`. `sprite_index` and `mask_index`
take a sprite, and they take `set` alone. A `strength` or a `damping`
stays from 0 to 1. A place or a speed can have `px` before it, and a turn can have `deg` or `rad` before it.

A scale and an `image_angle` keep the value that a rule writes. An `add` that takes an `image_angle` past 32767 or below
-32768 takes whole turns off, and thus the turn stays the same.

The variables from `local_x` to `local_angle` are the place, the scales and the turn of a child inside its parent. An
instance with no parent has its values of the room in them.

The `<who>` of `parent.set` is `none`, `self`, `other` in a collision, or an object, whose first instance is the parent.
`none` takes the instance out of its parent. A parent that is the instance itself, or that is below it, changes nothing.
Where the object has no instance, the action does nothing.

An action that names an object acts on its active instances alone. An action that writes `active_self` acts on each
instance of the object, active or not, as `instance_activate_object` of GameMaker does. The variable reads the value
of the instance itself, and not that of the instances above it.

`phy_mass` is the mass of the body, and a write does not change it. `phy_rotation` is the angle of the body in
degrees, and `phy_angular_velocity` is its spin in degrees for each second.

A value can be a variable, in place of a number:

| Value | Meaning |
|---|---|
| `self.<variable>` | the variable of the instance of the event |
| `other.<variable>` | the variable of the other instance of a collision |
| `<object>.<variable>` | the variable of the first instance of the object, in the order of the instances |

A value from a variable has no unit before it, and it is the variable as the world keeps it. `number`, `sprite_index`
and `mask_index` are no value. The value comes once as the line runs, before the action moves any instance. Where the
object has no instance, the action does nothing and the condition fails.

These actions name no instance.

| Action | Meaning |
|---|---|
| `instance.create(<object> px <x> <y>)` | an instance of the object comes at the place |
| `instance.create(<object> relative px <x> <y>)` | an instance comes at the place from `self`, by its scales and then its turn |
| `instance.create(<object> child px <x> <y>)` | an instance comes as a child of `self`, at the place inside `self` |
| `instance.create(<object> bone <bone>)` | an instance comes at the end of the limb of the `ik` of `self` whose target is the bone |
| `instance.create(<object> contact)` | in a collision, an instance comes at the middle of the overlap of the masks |
| `view.follow(<object>)` | the view follows the first instance of the object |
| `view.set(px <x> <y>)` | the view moves its top left corner to the place |
| `view.size.set(px <width> <height>)` | the view takes the size, each side from 1 to 4096 |
| `view.size.add(px <width> <height>)` | each side of the view changes by its number, from -4096 to 4096, and stays from 1 to 4096 |
| `layer.<layer>.hspeed.set(<speed>)`, `.add` | the layer of the room moves across by the speed in each step |
| `layer.<layer>.vspeed.set(<speed>)`, `.add` | the layer of the room moves down by the speed in each step |
| `physics_apply_impulse(px <x> <y>)` | `self` takes the impulse across and down, at the place of `other` |
| `physics_apply_impulse(<value> <value>)` | the same, with each value a number or a variable |
| `skeleton_bone_state_set(<bone> [relative] px <x> <y>)` | the limb of the `ik` whose target is the bone reaches the place for one step |
| `room.goto(<map>)` | the game goes to the room of the map |
| `audio_play_sound(<sound>)` | the sound plays once from its start |
| `game.end` | the game ends |
| `draw_text(<value> px <x> <y>)` | the value draws with its top left at the place in the view |
| `draw_healthbar(<amount> px <x1> <y1> <x2> <y2>)` | a bar of the amount, from 0 to 100, draws between the corners |

A relative place needs an event with an instance. The place takes the `image_xscale` and the `image_yscale` of `self`,
and then it turns by the `image_angle` of `self`. Where the `image_xscale` is -1, the place across goes the other way.
The new instance takes both scales and the turn of `self` before its create event runs.

A child also needs an event with an instance. The scales and the turn of its object are its local values. An instance
that goes gets no child, as the child would go with it.

A place at a bone also needs an event with an instance. The end of the limb is the fist of an arm or the foot of a leg.
It is where the ragdoll was at the end of the step before. An instance with no ragdoll, or with no `ik` of that target,
puts the new instance at its own place.

A place at the contact needs a collision. Masks that do not overlap put it at the middle of the gap between them. Each
of these two places gives the new instance both scales and the turn of `self`, as a relative place does.

An impulse needs an event with an instance, and it does nothing to an instance with no ragdoll. In a collision, the
speed across goes the way that `other` faces, and the points within 12 pixels of `other` take all of it. The other
points take a quarter. Thus a hit turns the body over from the part that it touches first. Outside a collision,
each point takes all of it.

The first size of the view is that of the statement `view`. A change of the size keeps the top left corner of the view
at its place. A view that follows an instance keeps the instance in its middle. The size stays as the game goes to
another room.

A layer is a layer of the map of the room, by its name in the map. Each layer of a room is at its place and still as
the room begins. An action whose layer the room does not hold moves nothing, as a line can name a layer of another
room.

## Texts

`draw_gui` takes no action but `draw_text` and `draw_healthbar`, and they draw in no other event. The draw of the GUI
reads the world and changes nothing in it. Its conditions hold or fail as the conditions of a step do. The texts and
bars of `draw_gui` draw first. Then those of each instance draw, in the order of the draw of the instances.

The value of a text is one word. A variable draws as GameMaker writes a number: a whole number has no point, and any
other number has two figures after its point. Any other word draws as it is. A text draws in white, in the font of the
`font` line, over the view.

A health bar draws as GameMaker draws one. Its amount is a number or a variable, and it is kept from 0 to 100. The back
of the bar is black, and it covers the corners and each pixel between them. The fill starts at the first corner and
goes toward the second by the amount. Its color goes from red at 0 to green at 100. The bars draw under the texts.

The size and the place of a text are in the pixels of the view. The view shows at the largest whole scale that fits
the window. A text draws at the pixels of the window, at its size times that scale. Thus a text stays sharp where
the view shows each of its pixels as a square.

Each glyph of a text bakes once into the atlas of the compositor, as the
game starts. It bakes again where the window changes its size and the scale changes with it. A text past the edge of
the picture does not draw.

## The answers

| Answer | Reason |
|---|---|
| `REDDO2D_READ` | the file reads whole |
| `REDDO2D_NO_CELL` | the pool has no cell |
| `REDDO2D_TOO_LARGE` | the file passes 64 MiB |
| `REDDO2D_NOT_TEXT` | the file holds a 0 byte |
| `REDDO2D_NO_HEAD` | a statement comes before `game` |
| `REDDO2D_UNKNOWN` | a statement, a key, an event, a verb or a word has no meaning here |
| `REDDO2D_WORD_COUNT` | a statement, a key or a chain has too many or too few words |
| `REDDO2D_NUMBER` | a word is not a number or a truth |
| `REDDO2D_RANGE` | a number is past its range |
| `REDDO2D_TEXT_LONG` | a line, a name or a chain passes its bound |
| `REDDO2D_TWICE` | a name comes twice |
| `REDDO2D_NAME_UNKNOWN` | a chain or a name names nothing, or an object comes before its parent |
| `REDDO2D_TABLE_FULL` | the records of a table pass its bound |
| `REDDO2D_UNREAD` | a file does not read |
| `REDDO2D_SOUND_FORMAT` | a sound is not a WAV file of PCM in 8 or 16 bits, an MP3 file or an OGG file of Vorbis, in 1 or 2 channels, from 8000 to 192000 frames a second |
