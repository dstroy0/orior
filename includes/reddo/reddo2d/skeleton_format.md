# The skeleton

A skeleton is a text file in UTF-8 with the extension `.skeleton`. It holds the art of one character or one scene. Its parts are its
bones, its `slot` records, its skins and their attachments, its constraints, its events and its animations. The words are the
words of the Spine JSON format, and a dot chain takes the place of each `parent` and `bone` field.

The read (`skeleton.c`) checks each statement and refuses the whole file at the first fault. A refusal gives a reason and the
number of the line. No part of a refused file stays.

```text
skeleton hero
fps 12
size 64 64
images hero.svg
bone hero x 32 y 60
bone hero.arm.left x 4 y -30 length 18 inherit noScale
slot hero.arm.left.sleeve attachment sleeve
skin default
attachment hero.arm.left.sleeve.sleeve region path arm-left
attachment hero.arm.left.sleeve.hat region
circle 0 0 6 color c03030ff
end
attachment hero.arm.left.sleeve.hitbox boundingbox
vertices 8 4 24 4 24 32 8 32
end
end
ik hero.leg.left.ik bones hero.leg.left hero.leg.left.lower target hero.foot.left.target bendPositive true
event step
animation walk
time 0
hero.arm.left.rotate(deg -20)
time 0.333 curve stepped
hero.arm.left.rotate(deg 20)
hero.arm.left.sleeve.attachment(hat)
event step
end
```

## Lines and words

The read splits a line into words at spaces and tabs. A word in double quotes holds its spaces, and the quotes do not
belong to the word. In the brackets of a chain, a comma splits words too, and a word in double quotes holds its commas. A line with no words, and a line whose first word begins with `;`, hold no statement.

A number is decimal, with `-` before it where it is below 0, and with `.` before its fraction. A truth is `true` or
`false`. A color is 8 hex digits, `rrggbbaa`, and a dark color is 6 hex digits, `rrggbb`, as Spine writes them.

## Places and turns

A place is in pixels, with x to the right and y down, as the pixels of the bake go. A turn is in degrees, and a turn
above 0 goes clockwise on the screen.

## The chain is the hierarchy

Each bone, `slot` and constraint has a dot chain for a name. The parent of a bone is the bone of the longest front of its
chain. The bone of a `slot` is the bone of the longest front of the `slot`'s chain. The `slot` of an attachment is the `slot`
of the longest front of the attachment's chain. The rest of the chain is the name of the attachment.

A bone comes after its parent. A bone takes from its parent through the matrix of the parent alone, as its `inherit`
gives it. A value that a bone leaves out takes the default of Spine.

Bones, `slot` records, constraints, skins, events and animations share one table of names. Thus two of them must not share a
name.

## The bounds

| Bound | Value |
|---|---|
| bytes of a file | 64 MiB |
| bytes of a line | 65535 |
| words of a statement | 512 |
| bytes of a name or a chain | 255 |
| words in the brackets of a chain | 8 |
| bones | 256 |
| `slot` records | 256 |
| skins | 64 |
| attachments | 1024 |
| constraints | 64 |
| animations | 1024 |
| keys of all the timelines | 65536 |
| shapes of all the attachments | 16384 |
| images of a sequence | 1024 |
| vertices of a path | 768 |

## The head

The first statement is `skeleton` and the name of the skeleton. These statements can follow it at the top.

| Statement | Meaning |
|---|---|
| `x <x>` and `y <y>` | the place of the box round the setup pose |
| `size <width> <height>` | the size of the box round the setup pose, and the size of each frame of the bake |
| `fps <frames>` | the frames of each second of the bake, from 1 to 240 |
| `images <path>` | the SVG file or the folder of PNG files that holds the art |
| `audio <path>` | the folder of the audio of the events |
| `referenceScale <scale>` | the pixels of one unit of the physics |

## Bones

`bone <chain>` and the keys of the bone.

| Key | Value | Default |
|---|---|---|
| `x`, `y` | the place, from the parent | 0 |
| `rotation` | the turn in degrees | 0 |
| `scaleX`, `scaleY` | the scale | 1 |
| `shearX`, `shearY` | the shear in degrees | 0 |
| `length` | the length | 0 |
| `inherit` | `normal`, `onlyTranslation`, `noRotationOrReflection`, `noScale` or `noScaleOrReflection` | `normal` |
| `transform` | the older key of `inherit` | |
| `skin` | a truth: whether the bone is only in the skins that name it | `false` |
| `color` | the color of the bone in the editor | `989898ff` |
| `icon` | the icon of the bone in the editor | none |
| `visible` | a truth | `true` |
| `name` | a truth: whether the viewport always shows the name of the bone | `false` |
| `select` | a truth: whether a press in the viewport selects the bone | `true` |

## `slot` records

`slot <chain>` and the keys of the `slot`. The `slot` records draw in the order of the file.

| Key | Value | Value where it is absent |
|---|---|---|
| `attachment` | the name of the attachment of the setup pose | none |
| `color` | the tint | `ffffffff` |
| `dark` | the dark color of a tint of two colors | none |
| `blend` | `normal`, `additive`, `multiply` or `screen` | `normal` |
| `visible` | a truth | `true` |

## Skins and attachments

A skin block begins with `skin`, its name and its keys, and ends with `end`. The key `bones` names the bones of the
skin, and the keys `ik`, `transform`, `path` and `physics` name the constraints of the skin. Each takes the words after
it up to the next key. `export false` keeps the skin and its attachments out of an export of data.

A pose has one skin, as in the runtimes of Spine. A bone with `skin true` is active only where that skin names it. The
skin makes the parents of each bone that it names active too, and each bone with `skin false` is active. A constraint
is active where the bone of its target is active. A constraint with `skin true` must also be in the skin. A constraint
that is not active moves nothing, and a `slot` of a bone that is not active shows no attachment.

A skin block holds its attachments. An attachment is `attachment <slot chain>.<name> <type>` and the keys of the type.
The statements of its body follow it on their own lines. An attachment with a body ends with `end`.

Each type takes the key `export` with a truth, `true` where it is absent, as the property `Export` of Spine. With
`export false`, no export has the attachment, and an export of data has none of its keys. The linked meshes of a mesh go
with it.

A skin placeholder is a name of an attachment of a `slot` that each skin can fill, as in Spine. A skin that gives the
`slot` an attachment of that name fills the placeholder. The statement `placeholder <slot chain>.<name>` stands outside
each skin, and it keeps a placeholder that no skin fills yet. It takes no keys, and nothing draws it. A second
`placeholder` statement of one name is a refusal, and so is a chain that names no `slot`. The JSON of Spine has no
such placeholder.

| Type | Keys | Body |
|---|---|---|
| `region` | `path`, `x`, `y`, `rotation`, `scaleX`, `scaleY`, `width`, `height`, `color`, `count`, `start`, `digits`, `setup` | shapes |
| `boundingbox` | `color` | `bind`, `vertices` |
| `point` | `x`, `y`, `rotation`, `color` | none |
| `clipping` | `end`, `color` | `bind`, `vertices` |
| `mesh` | `path`, `rotation`, `scaleX`, `scaleY`, `width`, `height`, `color`, `hull`, `wireframe`, `count`, `start`, `digits`, `setup` | `uvs`, `triangles`, `edges`, `bind`, `vertices` |
| `linkedmesh` | `path`, `parent`, `skin`, `timelines`, `width`, `height`, `color`, `count`, `start`, `digits`, `setup` | none |
| `path` | `closed`, `constantSpeed`, `color` | `lengths`, `bind`, `vertices` |

A `boundingbox`, a `clipping` or a `path` with no `vertices` and no `end` is empty, as New of Spine makes one. An empty
clip clips nothing.

The `rotation`, `scaleX` and `scaleY` of a mesh move nothing, as its `vertices` hold its places. The editor changes them
with its tools, as Spine does. With `wireframe true`, the editor draws the edges of the mesh while it is not the
selection.

`path` names the image of a region or a mesh: a group of the SVG file, or a PNG file. A region or a mesh with no `path`
has its own name for the image. A region with shapes draws its shapes and no image. `end` names the `slot` where a clip
stops. A clip with no `end` stops after the last `slot`.

A region, a mesh or a linked mesh with `count` has a sequence, as in Spine. `count` is the count of its images. The name
of each image is `path` and a number, and the images have one size. `start` is the number of the first image, 1 where it
is absent. `digits` is the least count of the digits of a number, with zeros on its left, 0 where it is absent. `setup`
is the place of the image that the setup pose shows, from 0.

A region with shapes has no sequence.

```
attachment root.body.walk region path walk_ count 8 start 1 digits 2
```

An attachment with no `color` is white, as Spine gives it. A `boundingbox`, a clip and a path take the colors of
Spine for their type: `60f000ff`, `ce3a3aff` and `ff7f00ff`.

The point attachments of a frame give the root motion of the bake, from the first four of them in the draw order. A
foot on the ground goes back as the body goes forward. Thus the planted foot of a frame is the point that goes
furthest back across, to the left, toward the next frame. The root of the next frame is the root of the frame, less
the move across of that foot to the next frame.

The first frame has its root at 0, and the last frame goes on to the first.
The region of each frame holds its root and the root of the next frame in its `root`, in 16.16. An animation with no point
attachment has no `root`.

A game plays a skeleton live where each region draws strokes alone: a `line`, `quad` or `cubic` with a `stroke`, a
`dot`, or a `circle` with no `stroke`. Each `slot` then blends `normal`, with no `dark`. The other attachments are a
`boundingbox` or a `point`. The bake keeps the joints of each frame and paints no pixels. Each frame of the game
draws each stroke as a line with round ends. The joints of the line are between two frames and between two steps of the game.

An `ik` of 1 or 2 bones of a skeleton that plays live is also a reach of its ragdoll. The first bone and the end of
the last bone must have points. The second bone of 2 must have a point of its own at its origin. A skeleton keeps
8 reaches at most. The reach keeps the `softness` and `bendPositive` of the `ik`. Its target bone is the name that a
game gives to `skeleton_bone_state_set`.

`vertices` and its numbers give x and y of each point. More lines of `vertices` add more points. Each list of a body is
one run of lines, and another list must not come between two of its lines.

A mesh draws its image on its triangles, as Spine draws one. The image of a group of the SVG file is the box of its
covered pixels, painted once. The image of a PNG file is the whole file. The UVs map the image onto the triangles.

| Statement | Meaning |
|---|---|
| `uvs` | u and v of each vertex, from 0 to 1 across and down the image |
| `triangles` | three places of vertices for each triangle, from 0 |
| `edges` | two places of vertices for each edge, from 0. A mesh can leave them out, as only its edit reads them |
| `bind` | a bone that the mesh is bound to, then its matrix a, b, c and d and its place x and y in the world at the bind |
| `vertices` | x and y of each vertex, or the bones of each vertex with their weights |

A mesh has 3 vertices at least, and two UVs for each vertex. A vertex with weights is the count of its bones, from 1 to
7, then the chain, x, y and the weight of each bone. Its place is the sum of each place through the matrix of its bone,
by its weight. The lines of `vertices` of one attachment all have weights, or none has them. A `boundingbox` and a clip
take weights in the same way, as in Spine. `hull` is the count of the vertices of the edge of the mesh, from 0 to the
count of its vertices.

The lines of `bind` come before the `vertices`, one for each bone, 64 at most. Their order is that of the bones list in
the Weights view of Spine. A bone of the list can have a weight of 0 on each vertex. Only the edit reads these lines.
With no `bind`, the list has the bones of the weights, bound in the setup pose.

A linked mesh draws its own image on the vertices and the triangles of its parent mesh. `parent` is the name of the
parent mesh, in the same `slot`. `skin` is the skin of the parent mesh, `default` where it is absent. With
`timelines true`, the default, the linked mesh takes the deform keys of its parent.

A path is a chain of cubic curves that a path constraint moves its bones along, as Spine gives one. It draws nothing.
Its `vertices` are three for each knot: the handle before the knot, the knot, and the handle after it. They take
weights as the vertices of a mesh take them. A path has two knots at least.

`closed true` joins the last knot to the first. With `constantSpeed true`, the default, the constraint measures the
curves in the world. Else `lengths` gives the length from the start of the path to the end of each curve, one for each
knot. An export to Spine gives each path its `lengths`. It measures a path with none in the setup pose.

A shape draws with its color, `color <rrggbbaa>`, and fills. With `stroke <width>`, a shape draws its edge with a
round pen of that width.

| Shape | Meaning |
|---|---|
| `line x0 y0 x1 y1` | a straight line |
| `quad x0 y0 cx cy x1 y1` | a quadratic curve |
| `cubic x0 y0 cx0 cy0 cx1 cy1 x1 y1` | a cubic curve |
| `dot x y` | a dot as wide as the pen |
| `rect x y width height` | a rectangle |
| `circle x y radius` | a circle |
| `ellipse x y across down` | an ellipse |
| `path "<data>"` | the path data of SVG |

## Constraints

A constraint is `ik`, `transform`, `path` or `physics`, its chain, and its keys. Each kind takes `order`, the place of
the constraint in the order of the pose, and `skin`, a truth. `bones` takes the words after it up to the next key.

| Kind | Keys |
|---|---|
| `ik` | `bones` (1 or 2), `target`, `mix`, `softness`, `bendPositive`, `compress`, `stretch`, `uniform` |
| `transform` | `bones`, `target`, `rotation`, `x`, `y`, `scaleX`, `scaleY`, `shearY`, `mixRotate`, `mixX`, `mixY`, `mixScaleX`, `mixScaleY`, `mixShearY`, `local`, `relative` |
| `path` | `bones`, `target` (a `slot`), `positionMode`, `spacingMode`, `rotateMode`, `rotation`, `position`, `spacing`, `mixRotate`, `mixX`, `mixY` |
| `physics` | `bone`, `x`, `y`, `rotate`, `scaleX`, `shearX`, `limit`, `fps`, `inertia`, `strength`, `damping`, `mass`, `wind`, `gravity`, `mix`, and the same seven with `Global` after them |

`positionMode` is `fixed` or `percent`. `spacingMode` is `length`, `fixed`, `percent` or `proportional`. `rotateMode` is
`tangent`, `chain` or `chainScale`. A value that a constraint leaves out takes the value that Spine gives it.

A physics constraint gives its bone springs, as Spine gives them. `x` and `y` follow the moves of the bone, `rotate`
and `shearX` follow the turn of its tip, and `scaleX` follows the stretch of its tip. Each is a weight from 0 to 1,
and a weight of 0 has no spring. The springs step `fps` times each second. The state of the springs lasts from one
frame to the next, and it comes to rest at the start of each play.

## Events

`event <name>` at the top, and the keys `int`, `float`, `string`, `audio`, `volume` and `balance`, declares an event.
The `volume` is 1 where it is absent, each other number 0, and each text empty.

An event with an `audio` path plays a sound file. The path starts in the folder that the `audio` of the skeleton names,
and it can leave out the end of the name. The read tries `.wav`, `.mp3`, `.ogg` and then the path as it is. It takes a
WAV file of PCM in 8 or 16 bits, an MP3 file, or an OGG file of Vorbis, each in 1 or 2 channels.

The `balance` goes from -1, the left channel alone, to 1, the right channel alone. An export of AVI or MOV has the sound
of the event keys, where its setting `audio` is on. A sound file that is not there then refuses at the line of its event.

## Animations

An animation block begins with `animation` and its name, and ends with `end`. A `time` statement gives the time in
seconds of the keys after it. A time comes after the time before it.

`animation <name> start <seconds>` gives the time where a play of the animation starts, 0 where it is absent. The
physics comes to rest there. The bake and the preview start there, then go to the end and from 0 back to the start.
A play in a game can give a start of its own. A start past the last key is a refusal.

`animation <name> layered true` says that the animation goes on top of other animations, as the checkbox `Layered` of Spine says it. Its
default is false. It changes no pose. Clean Up then keeps the first key of each timeline, as that key can hide the value of
an animation under it.

`animation <name> export false` keeps the animation out of an export of data, and out of an export of all animations as
images. The property `Export` of a skin, of an attachment and of an animation turns this key in the editor.

`time <seconds> curve <curve>` gives the curve from each key at that time to the next key of its timeline. The curve
is `linear`, `stepped`, or `bezier cx1 cy1 cx2 cy2`. The four numbers of a bezier go from 0 to 1 across the time and
the value of the step. A time with no curve is linear.

A key can give a curve of its own after its brackets, as the JSON of Spine 4 gives it. The curve of its own comes
before the curve of its `time`:

```
root.translate(px 0 0) curve bezier 0.1 0 0.2 4 0.1 0 0.3 8
root.rotate(deg 0) curve stepped
```

A bezier of its own has four numbers for each curve of the key: cx1, cy1, cx2 and cy2. Each cx is a time in seconds
inside the step. Each cy is a value in the unit of its curve. A key has a curve for each value that changes from key
to key:

| Timeline | Curves |
|---|---|
| `rotate`, `translatex`, `translatey`, `scalex`, `scaley`, `shearx`, `sheary`, `alpha` | 1 |
| `translate`, `scale`, `shear` | 2, x then y |
| `rgba` | 4, red, green, blue and alpha, each from 0 to 1 |
| `rgb` | 3 |
| `rgba2` | 7, the four of the color then the three of the dark color |
| `rgb2` | 6 |
| `mix` | 2 for an ik (the mix and the softness), 6 for a transform, 3 for a path, 1 for a physics constraint |
| `position`, `spacing`, and the values of a physics constraint | 1 |
| `deform` | 1, from 0 at the key to 1 at the next key |

The states of the handles of a key come last, as Spine names them, each at most once and in this order:

| State | Meaning |
|---|---|
| `automatic` | The handles take their angle from the values of the keys before and after the key. A drag of a handle ends it. |
| `separate` | A drag of one handle of the key leaves the other handle of the key where it is. Without it, the other handle turns to stay in line. |

```
root.rotate(deg 0) curve bezier 0.25 0 0.75 90 automatic
root.translate(px 0 0) separate
```

The handles of a key are its handle out, in its own curve, and its handle in, in the curve of the key before it. The
states change the edits of the Graph, and the pose and the bake do not read them.

`attachment`, `draworder`, `inherit`, `sequence`, `reset` and an event have no curve. A curve or a state on one of them is a
refusal for the count of words. So are a bezier with the wrong count of numbers and the states in another order.

A move of a key in the Dopesheet takes the handles with it, and so does a new value of the key. Each handle keeps its
place in the step and its height from its key, as Spine keeps them.

A key is a chain: the name of a bone, a `slot` or a constraint, a dot, the timeline, and the values in brackets. The
values of a bone go from its setup pose, as Spine gives them. A turn, a place and a shear add to the setup pose, and a
scale multiplies it. A timeline holds the setup pose before its first key.

| Of | Timeline | Values |
|---|---|---|
| a bone | `rotate` | `deg` or `rad` and the turn |
| a bone | `translate`, `scale`, `shear` | x and y; `px` before the place, and `deg` before the shear |
| a bone | `translatex`, `translatey`, `scalex`, `scaley`, `shearx`, `sheary` | one value |
| a bone | `inherit` | a word of `inherit` |
| a `slot` | `attachment` | the name of an attachment, or none |
| a `slot` | `rgba`, `rgb`, `alpha` | a color, a color of 6 digits, or a number from 0 to 1 |
| a `slot` | `rgba2`, `rgb2` | a color and a dark color |
| a `slot` | `draworder` | the places that the `slot` moves in the draw order |
| a `slot` | `deform` | the name of an attachment with vertices, `skin` with its skin, and `offset` with the place of the first value that moves |
| a `slot` | `sequence` | the name of an attachment, `skin` with its skin, a mode, the place of an image, and the seconds of each image |
| an `ik` | `mix` | mix, softness, bendPositive, compress and stretch |
| a `transform` | `mix` | mixRotate, mixX, mixY, mixScaleX, mixScaleY and mixShearY |
| a `path` | `position`, `spacing` | one value |
| a `path` | `mix` | mixRotate, mixX and mixY |
| a `physics` | `inertia`, `strength`, `damping`, `mass`, `wind`, `gravity`, `mix` | one value |
| a `physics` | `reset` | none |

A key of `deform` moves the mesh, the path, the `boundingbox` or the clip of one skin, as in Spine. `skin` is `default` where it is absent, and it
comes before `offset`. A linked mesh with `timelines true` moves with the keys of its parent, and one with
`timelines false` moves with keys of its own.

The lines of `vertices` after a key of `deform` give its values, as Spine gives them. Each value adds to x or y of a
vertex of the mesh, from the place of `offset`, 0 where it is absent. For a mesh with weights, each value adds to x or y
of a weight. The values that a key does not give add 0.

A key of `sequence` plays the images of the sequence of its attachment, as in Spine. It starts at the image of the key,
0 where the key gives none. A linked mesh with `timelines true` plays with the keys of its parent. Before the first key,
the attachment shows the image of its `setup`.

```
root.body.sequence(walk loop 0 0.1)
root.body.sequence(walk skin red hold 3)
```

| Mode | The images |
|---|---|
| `hold` | the image of the key |
| `once` | to the last image, where they stay |
| `loop` | to the last image, then again from the first |
| `pingpong` | to the last image, then back to the first, and again |
| `onceReverse`, `loopReverse`, `pingpongReverse` | the same, from the last image to the first |

`event <name>` in an animation is a key of the event at that time. It takes the keys `int`, `float`, `string`, `volume`
and `balance`, and each key that it leaves out takes the value of the event.

## Tags

`tag <name> from <frame> to <frame> direction <direction>` names frames of a sheet drawn frame by frame, as Aseprite
names them. The direction is `forward`, `reverse` or `pingpong`.

## The animation state

The animation state plays a skeleton as AnimationState of Spine plays one (`state.h`). It has 15 tracks, and several
animations apply at one time. Track 0 goes over the setup pose, and each other track goes over the tracks under it.

A set of an animation on a track mixes it in from the animation that plays, over the mix duration, as setAnimation of
Spine does. A mix duration of 0 changes the animation at once. An empty animation mixes the track out, as
setEmptyAnimation of Spine does. A turn mixes the short way round.

The alpha of a track gives its share over the tracks under it. With alpha 0, the track has no effect on the pose. A
value that the track does not key stays as the tracks under it give it. An additive entry adds the change of its keys
from the setup pose, as MixBlend add of Spine does. With Hold Previous, the animation before an entry applies whole
while the entry mixes in. The alpha of track 0 is always 1.

The speed of a track multiplies the time of each step, as timeScale of Spine does. An attachment, a draw order, a
deform key and an inherit go in steps. Each takes the value of the track or the entry over it, where that has any
weight.

## The tree

The Outline of the editor shows a skeleton as Spine's tree shows it (`tree.h`). Each root bone comes first. Under a
bone come its slots, then its child bones, and under a `slot` come its attachments, skin by skin. Then come the groups
Skins, Constraints, Events and Animations. A bone and a `slot` show the last link of their chain.

A press on a row puts the cursor on its statement, and the row of the statement that holds the cursor is lit. A text
that does not read keeps the tree of its last read.

## The preview

The preview plays the animation whose block holds the cursor. With the cursor outside every animation, the setup pose
stands still, as the setup mode of Spine shows it. The bake of the editor gives the setup pose as its first frame, under
the name of the skeleton. The preview only plays: the edits are in the skeleton editor.

## The skeleton editor

Open As `skeleton` opens the tab of a `.skeleton` as its skeleton editor, over the text in its place. Open As `text`
gives the text back. The tab stays a view of the text, and each edit of the editor writes that text.

The viewport fills the editor left of the tree. The frame of the setup pose stands in its middle, at the largest whole
zoom that fits, 8 at most. The wheel over the viewport zooms it round the pointer, and a drag with the right button
pans it. With the setting Zoom to mouse off, the wheel zooms round the middle. The slider at the foot of the viewport, on its left, zooms round the middle. The key F puts the selection in
the middle, and with no selection it shows the whole frame.

The button above the slider shows the rulers. They count in the units of the world, and a red line with its number
shows the place of the pointer on each. The text keeps no trace of the zoom, the pan and the rulers.

The editor draws each bone over the frame, as a shape from its origin to its tip. The bake
gives the place of each bone in each frame (`bake.h`). The bone whose statement holds the cursor is lit. A press on a
bone puts the cursor on its statement.

The editor draws each path, `boundingbox` and clip of the frame over it, in the color of the attachment, as Spine draws
them (`bake.h`). A path draws its curves, and a `boundingbox` and a clip draw the edges of their polygon.

The main toolbar of Spine stands at the foot. It holds the Pose tool, the tools Rotate, Translate, Scale and Shear,
then the axes Local, Parent and World. A press on a word picks it, and the word of each pick is lit. The keys of Spine
pick the tools: B Pose, C Rotate, V Translate, X Scale and Z Shear.

Under the word of each tool stand its number fields, while a bone is the selection. They show the values of the bone in
the picked axes. Local measures the place from the parent along the axes of the bone, and Parent along those of the
parent. World measures it from the origin of the world, and there Rotate shows the angle in the world.

Scale shows the scale of the bone, and in World that scale with the scale of its parents. While a field of Scale is
open, it shows the scale of the bone alone, and a new number is that scale. Shear shows the values of the bone in each
of the axes.

A press opens a field, and Enter or Tab puts its text. `+` before a number adds it to the value, `+-` takes it away, `*`
multiplies and `/` divides. The arrow keys, the wheel over a field, and a drag up or down from it change the value by
steps. Shift makes the steps smaller.

With no field open, the arrow keys change the value of the picked tool. Left and Right take its first number, and Up and
Down its second.

In setup mode Rotate goes from 0 to 360, and in animate mode a value past 360 is a whole turn more.

A press on a bone outside the selection selects that bone alone, and a press on a selected bone keeps the selection.
A Ctrl press puts the bone into the selection or out of it, and moves no bone. Each selected bone is lit. A move of
the cursor to another statement ends the selection.

The Pose tool of Spine turns and moves bones with no change of tool. A press at the origin of a bone moves that bone
alone. A press on the rest of a bone turns it to point at the pointer. With selected bones above it, the drag turns
each of them and the bone, until the tip of the bone reaches the pointer (`edit.h`). A bone outside the selection
keeps its turn.

With the Pose tool, a press in empty space ends the selection, and a drag there draws a box. At the release, the
selection takes each bone whose origin lies in the box. The box takes each path, `boundingbox` and clip that it meets
too. With Ctrl, the box adds to the selection.

A press on a vertex of a path, a `boundingbox` or a clip selects its attachment and the vertex. A press on the row of
the attachment in the tree selects the attachment too. A vertex of the selected attachment takes a press before a
bone, and a vertex of another attachment takes a press that finds no bone. The vertices of the selected attachment
show as marks, and a path shows the line from each knot to its two handles. With Ctrl, a press puts a vertex into the
selection or out of it. Space and Escape end the selection.

In setup mode, a drag moves the selected vertices, and the block of the attachment takes its new lines of `vertices`
(`edit.h`). A drag of a knot moves its handles with it. A drag of a handle turns the handle on the other side of the
knot by the same angle. With Alt, the handle moves alone, and with Shift, it keeps its angle. A weighted vertex moves
the place of the vertex on each of its bones. The writes of one drag undo as one step.

Create makes bones in setup mode, with the key N. A press makes a bone under the selected bone, with its origin there,
and the drag from there points the bone and gives its `length`. The new bone becomes the selection, and with Shift the
parent stays it. With Alt, the press and its drag put the selected bone there again, and its child bones and its
attachments stay in their place. In a skeleton with no bone, the press makes the bone `root`.

The workflow of Create in Spine takes attachments to a new bone. Select the parent bone, add the attachments with Ctrl,
then press or drag with Create. The slots of the attachments go to the new bone, which takes the name of the `slot` of
the first attachment. The attachments stay in their place, and one undo takes all of it back.

With Rotate, Translate or Scale in setup mode, a mark shows on the tip of a selected bone while the pointer is on it.
A drag from there changes the `length` of each selected bone, and with Alt each child bone goes with the tip. A press
of the right button in the viewport picks the tool before.

A bone shows its properties in the Inspector, as in Spine. A change goes to each selected bone. Inherit has the checks
Rotation, Scale and Reflection, and their words are those of `inherit`. Reflection can be off only while Rotation is on
and Scale is off. A bone of an IK constraint keeps its Inherit, and animate mode keeps Length.

In animate mode, a press on a check of Inherit is a change that no key holds, as a drag of a bone is. The row of Inherit
has a key button there, which writes an `inherit` key for each selected bone. `K` and Auto Key key it too
(`dopesheet_inherit.c`). The bone inherits by that key up to the next one.

Separate stands above Inherit in animate mode, with the checks Translate, Scale and Shear. With a check on, X and Y take
keys apart, such as `translatex` and `translatey`, in the active animation (`dopesheet_separate.c`). A press on the check
splits each key that the selected bones have, and each half keeps its curve.

A second press joins them: a key of both then stands at each time of a key of X or of Y. `K` and Auto Key write a key for
each axis that changed, and the key button of the tool writes one for each axis.

Length takes a number, and a `+`, `*` or `/` before it works on the length of each bone. With Name on, the viewport
always shows the name of the bone. With Select off, a press or a box in the viewport passes over the bone, and the tree
still selects it.

Icon opens the icons of Spine, and Color opens a picker with the saturation, the value, the hue and six hex digits. The
tree shows the icon of each bone in its color. The viewport draws the bone in its color, with its icon at its origin. A
bone with no length and no icon draws as a crosshair.

A press on the row of a `slot` in the tree shows the properties of the `slot` in the Inspector, as in Spine. Color opens
the picker with a bar for the alpha, and its field takes eight hex digits. The left half of its button shows the color
with its alpha, and the right half shows the color alone.

Tint Black gives the `slot` a `dark` color with a button of its own. It changes the color keys of the `slot` in each
animation too, `rgba` to `rgba2` and `rgb` to `rgb2`, and back (`dopesheet_tint.c`). Blending opens the four blends. Tint
Black and Blending belong to the setup pose, and animate mode locks them.

With several slots selected, the Inspector shows the first of them, and each change goes to all of them. A change of the
alpha leaves the color of each `slot`, and a change of the color leaves its alpha.

In animate mode a new color is a change that no key holds. The key button next to the color keys it, and so do `K` and
Auto Key (`dopesheet_color.c`). With Alpha of Separate on, the color and the alpha take keys apart, `rgb` and `alpha`. Two
color buttons then show, each with its key button: the left for the alpha and the right for the color.

The names of the icons are `circle`, `square`, `triangle`, `diamond`, `romanII`, `ik`, `gear`, `arrowLeftRight`,
`arrows`, `arrowUpDown`, `handLeft`, `handRight`, `eye`, `muzzleFlash`, `particles`, `mouth`, `warning`, `arrowsB`,
`diamondB`, `spiral`, `star` and `asterisk`. The text keeps another name, and the bone then shows the shape of a bone.

Pixels after Images and Bones is Pixels of Spine, for pixel art. While it is on, each tool, number field and paste puts
a region at whole and half pixels alone. The bones and the other attachments keep each place.

The panel at the foot of the viewport has the viewport options of Spine. Its rows are Bones, Images and Others, and its
buttons are selection, visibility and name tags. With selection off, a press or a box in the viewport passes over the
kind, and the tree still selects it.

With visibility off, the viewport shows none of the kind. A hidden bone still
takes a press, and it shows while the pointer is on it. A press on a name tag selects its item. The text keeps no
trace of the options.

Ctrl+C copies the transforms of the selected bones and attachments, or the places of the selected vertices. The copy has
the values of each one and its place in the world. Ctrl+V asks for World or Local, and Escape closes the question. Local
gives the values, and World puts each one at its copied place in the world.

A drag of an attachment onto another one in the tree copies its transform and asks the same question for the other
one (`skeletonview_parent.c`).

A bone takes the rotation, the translation, the scale and the shear, and an attachment takes no shear. Where the copy
has each selected thing by its name, each takes its own values back. Else they go by the order of the hierarchy, and a
copy of one goes onto each. Vertices go onto the same count of vertices, in the order of the two selections.

In animate mode Ctrl+C takes the transforms while the pointer is on the viewport, and else the selected keys.

Images and Bones under the axes are Compensation of Spine. With Images on, a change of a bone leaves its attachments in
their place, and with Bones on it leaves its child bones there. Each takes the opposite transform in its statement or
its block, and one undo takes back all of them. A word of the two is orange while a drag applies it.

In animate mode Bones gives each child bone a change, and Images gives each attachment with vertices a deform. A region
goes with its bone there, as Spine keys none. Between two keys the vertices can still move.

A region has no shear, and thus a scale of one axis can move the image of a turned region. Compensation does nothing
for a bone with a scale of 0.

With no selection, a drag in empty space draws a box. It selects each bone whose origin is in the box, and each
attachment whose outline meets it. A drag with Ctrl draws a box from each place, a bone or an attachment too, and what
it takes joins the selection.

The middle button draws a box over a selection too. With the setting Middle mouse pans on, it pans the viewport, the
Dopesheet or the Graph instead. With a bone or an attachment selected, a drag from empty
space works on it. Page Up and Page Down go back and forward through the last selections. Ctrl and a digit keep the
selection as a group, and the digit alone selects the group again.

Translate, Scale and Shear have a red X handle and a green Y handle at the origin of the selection. The handles of
Translate lie along the picked axes, and those of Scale and Shear along the axes of the bone or the attachment. A drag
from the end of a handle changes that axis alone. While a field of Rotate is open in World, the word World is orange.
While a field of Scale is open in World, the word Local is orange.

Rotate, Translate, Scale and Shear work on each selected bone and attachment together. In the axes Local or Parent each
one takes the same amount along its own axes. In World each goes the same way in the world. Each turns round its own
origin. In the number fields, a plain number goes onto each one, and `+`, `*` and `/` work on the number of each.

Ctrl with a press on a row of the tree puts it into the selection or out of it, for a row of each kind. Shift with a press
selects each row from the first selected one to it. Delete, Rename and Duplicate take the whole selection. Clean Up and
`Layered` of an animation take each selected animation, and each is one step of undo. `Export` takes each selected skin,
attachment and animation.

The tree lights each selected bone and attachment. A press with Ctrl on its row or on its image puts it into the
selection or out of it. So does a press on a vertex of its outline. Setup mode alone changes the attachments, and Shear
changes none.

In the axes World, Translate leaves out each thing that a selected bone carries. A region takes the change in its
statement, and another attachment takes it in its vertices.

With Rotate, Translate or Scale, a press on the image of a region or a mesh selects it, the one in front first. A drag
from there works on it at once. A region changes its `x` and `y`, its `rotation`, or its `scaleX` and `scaleY`, and
goes round its middle. Its number fields stand in the toolbar, with none for Shear. Lines round its image show the
selection. Animate mode changes no region, as Spine keys none.

A region of shapes has no image, and a press finds it only where it gives its `width` and `height`. A press on its row
in the tree selects each region.

Rotate, Translate and Scale take the selected attachment too. A drag from empty space changes the selected vertices, or
each vertex where the selection has none. With Shift, Rotate turns by steps of 15 degrees. A press in empty space with
no drag deselects the vertices.

The number fields of the toolbar show the numbers of the selected attachment too. Translate shows the centroid of
the vertices of the hull of a mesh, or of all the vertices of another attachment. With selected vertices it shows
their centroid. A whole mesh shows its rotation and its scale. Else Rotate shows 0 and Scale shows 1, and a new number turns
or stretches the vertices by it.

Rotate and Scale go round an origin, and a crosshair shows it, as in Spine. The origin is the centroid of the vertices
that the tool takes. A circle shows round the crosshair while the pointer is on it, and a drag then moves the origin. The
drag snaps to the vertices of the selection. Another selection or a move of the vertices puts the origin back at the
centroid. A selected vertex under the crosshair takes the press, until a drag moves the origin.

While a path is the selection, Edit Path, Closed and Constant Speed of Spine stand at the foot of the tree. Closed and
Constant Speed are lit while they are on, and a press turns the key in the statement of the path. A path whose speed
is not constant takes its `lengths` again, measured as Spine measures them.

Edit Path goes on in setup mode, and New, Create and Delete then float at the top of the viewport. With Create, a press on
a curve puts a new knot there, and the knot follows the pointer until the release. The curve keeps its shape. With
Delete, a press on a vertex deletes its knot and both handles, and a double press does the same with Create. A path
keeps two knots at least. A right press in the viewport changes the tool.

New deletes each vertex of the path. Each press then puts a knot after the last knot, with its handles on it. A drag
from the press pulls the handle after the knot to the pointer. The handle before the knot goes to the place across the
knot. The path stays open, and a press on its first knot closes it and picks Create again.

The deform keys of a path, a `boundingbox` or a clip follow its vertices through these edits, as in Spine. A vertex keeps
its offsets in each key where Create or Delete changes its place in the list, and a new vertex has none. New makes each
vertex new, and the deform keys of the attachment go. One undo takes back the vertices with the keys.

A path has two knots at least, and thus the first knot of New stays in the editor until the second. The knots of New have no weights, and
their places are in the axes of the bone of the `slot`.

`Edit Bounding Box` and `Edit Clipping` of Spine edit the vertices of a `boundingbox` and of a clip with the same tools. Create
puts a new vertex on an edge, and Delete deletes one vertex. A polygon keeps three vertices at least. With New, each press
puts one vertex, and a drag moves a vertex. A double press deletes a vertex, and a press on the first of three or more ends
New. A press on New while it is on ends it too.

While a bone or a `slot` is the pick of the tree in setup mode, `New Bounding Box`, `New Clipping`, `New Path` and
`New Point` of Spine stand in the Inspector. The `slot` shows the new attachment, and a bone takes a new `slot` for it.
The change is one step of undo. New is then the tool for each of them but a point.

With Shift, a drag of Rotate on a bone gives its rotation in steps of 15 degrees.

While a region of an image or a mesh is the pick of the tree in setup mode, Mesh of Spine stands in the Inspector. It is
lit for a mesh. A press turns the region into a mesh with a vertex in each corner, or the mesh back into its region. A
region with no `width` and no `height` takes the size of its image from the last bake. The change is one step of undo.

A region of shapes has no image, and thus no Mesh. A mesh that a linked mesh uses stays a mesh.

The `width` and the `height` of a mesh are the size of its image. Mesh and each edit of Edit Mesh write them. Where the
last bake finds an image larger than that, the viewport asks the question of Spine, in setup mode.

Yes scales the texture coordinates from the middle of the image, and the image contents keep their size. No leaves the
mesh as it is, and the image contents grow with the image. Each answer writes the new size, as one step of undo. Enter
is Yes, and Escape is No.

A mesh has Wireframe, Edit Mesh, Freeze and Reset after Mesh. Wireframe draws the edges and the vertices of the mesh also
while it is not the selection. Freeze sets the rotation to 0 and the scale to 1, and the vertices stay. Reset puts each
vertex where its UVs lie on the image. The weights and the deform keys of the mesh go.

A picked mesh is the selection of the viewport, with its edges and its vertices over the frame. In setup mode, Rotate,
Translate and Scale work on the whole mesh from a press in empty space. Rotate and Scale also change the rotation and
the scale of its statement. A drag of a vertex moves the selected vertices with each tool.

Ctrl and a press on a vertex put it into the selection or out of it. Ctrl and a drag in empty space select the vertices
in a box. The tools then work on the selected vertices alone, and the rotation and the scale of the mesh stay. Space,
Escape or a press in empty space deselect the vertices.

New Linked Mesh stands after Reset. The linked mesh goes after the mesh, in the skin of the mesh, and has its image. The
`slot` then shows the linked mesh. A linked mesh has New Linked Mesh and Inherit timelines, which turns `timelines`. The
vertices of a mesh with a linked mesh, and those of a linked mesh, have a ring. A change of one vertex changes the parent
and each linked mesh of it.

Edit Mesh turns the edit mode of Spine on, and Edit Mesh again, Space or Escape turn it off. Modify, Create, Delete, New,
Reset, Generate and Trace then float at the top of the viewport. The options Triangles, Dim, Isolate and Deformed stand
under them. The hull is cyan, and the manual edges are orange. With Triangles on, the automatic edges are gray and dashed.

Modify moves the selected vertices, and they stay inside the image. Create puts a new vertex at a press. A drag from a
vertex makes a manual edge to the vertex at the release, or to a new vertex there. Shift takes no vertex, and keeps the
edge level or upright. Delete deletes a vertex or a manual edge. An inner vertex that the smaller hull leaves outside
goes into the hull.

A double press on a vertex deletes it, and Ctrl puts a vertex into the selection or out of it. A press in empty space
begins a box, and the Delete key deletes the selected vertices. A right press in the viewport changes the tool.

New makes a new hull from the vertices that the user presses. A press on the first of three or more closes the hull, and
so does New again. The mesh of the file stays until then. Reset leaves a vertex in each corner, and Generate adds
vertices. New, Reset, Generate and Trace take away the weights and the deform keys.

Trace makes a hull around the pixels of the image, and it cuts off no pixel. Its settings float under the options. Detail
gives the count of the vertices, and Concavity gives the priority of a concave area. Refinement gives the count of the
tries for the least area.

A pixel with an alpha under Alpha threshold does not count. Padding adds space around the image
in pixels. Each change of a setting makes the hull again, and Refresh makes another hull with the same settings.

With Modify, a press on an edge of the hull or on a manual edge selects its two vertices. Shift also selects each next
edge in a line with it, as the edge loop selection of Spine does. Ctrl adds them to the selection.

With Deformed off, the viewport shows the whole image, and a move of a vertex changes its UVs alone. With Deformed on, it
shows the mesh as it looks outside of the edit mode, and a move changes the place of the vertex too. A side of the image
near the vertex of a drag is then a gray line. Dim makes the image faint, and Isolate hides each other attachment.

In Edit Path, a press in empty space begins a box. At the release, the vertices of the path in the box become the
selection, and with Ctrl they join it. Edit Path again, Space or Escape turn Edit Path off and keep the selection.

In animate mode, a drag of the vertices of the selected mesh, path, `boundingbox` or clip deforms it, as in Spine. The
tools work on it as in setup mode. The viewport shows its new vertices, and no key holds them yet. K keys the deform at
the frame on show, with the changes of the bones.

With Auto Key, each move of the drag keys it, and one undo takes back the drag. A change of the frame on show or of the
mode loses a deform that no key holds. A key of `deform` gives the offsets from the setup pose, from the first offset
that is not 0 to the last.

The vertices of the selection that stand off their setup pose at the frame on show are pink. Ctrl and a double press on
one of them select each deformed vertex. On another vertex they select each vertex at its setup pose. A key keeps no
rotation and no scale of a tool, and the vertices go from key to key in a straight line.

In animate mode, the row of each such attachment in the tree has a key button at its right, as Spine keys a deform. The
button is green where the attachment has no deform key at the frame on show, and red where it has one. It is orange
where a change has no key. A press on the button keys the change, or else the vertices as the frame shows them. The
`slot` must show the attachment at that frame. A linked mesh with Inherit timelines keys its parent.

Each attachment in the tree has a paperclip icon, as in Spine. The icon of the attachment that its `slot` shows is bright.
A press on the icon of another attachment shows that one, and a press on the bright icon hides the attachment. A `slot`
shows one attachment or none. In setup mode the press writes `attachment` of the `slot` statement, as one step of undo.

In animate mode the press is a change that no key holds, and the viewport shows it. Auto Key keys it at once, and K keys
it with the other changes. The row of each `slot` has a key button there. A press on it keys the attachment that the
`slot` shows at the frame on show, and a key with empty brackets shows none. The colors of the button are those of a deform.

Each bone and each `slot` in the tree has a visibility dot, as in Spine. A press on the dot hides the bone, or the
attachments of the `slot`, in the viewport. A press of the right button on the dot of a bone takes each bone and each
`slot` under it too. Ctrl+H shows them all again. The dots change the viewport alone: the text keeps no trace of them, and
no key holds them. The Preview and the bake show each attachment.

The tree stands at the right, as Spine's tree does (`tree.h`). Each root bone comes first, in the order of the file.
Under a bone come its slots, then its child bones. The groups Skins, Constraints, Draw Order, Events and Animations
follow, each with its records under it.

Draw Order has a row for each `slot`, as in Spine. A `slot` higher in the list draws on top of those below. A drag moves
a `slot` up or down in the list. The keys `+` and `-` move the `slot` of the selection by one place, and with Shift by 5.
In setup mode the `slot` statements take the new order, and each key of the draw order keeps its order
(`dopesheet_order.c`).

In animate mode a move is a change that no key holds. The key button of Draw Order keys the order on show, and so do `K`
and Auto Key. The key has a `draworder` statement for each `slot` that moves, and one with 0 for the order of the setup
pose. The list shows the order at the frame on show, and the Dopesheet has one row for it.

New Animation in the Inspector puts an animation at the end of the text while Animations is the selection. The new
animation becomes the selection and the active animation. A double press on Animations, Events or Skins makes a new one
too, as in Spine.

New Event in the Inspector puts an event after the last one while Events is the selection, and the new event becomes the
selection. An event shows Integer, Float, String and Audio Path in the Inspector. An event with an audio path shows
Volume and Balance too. In setup mode a field writes the statement of the event, and a value at its default has no key
there (`skeleton_editor.c`).

In animate mode the fields show the values of the key at the frame on show, or else those of the statement. A new value
is a change that no key holds, and Audio Path takes none. The key button of the event, `K` and Auto Key key each value of
the event.

A playback shows the name of each event that it meets for 0.6 seconds, at the top of the viewport. The visibility dot
of the event hides the name. The name hides too where the filters of the Dopesheet and of the Graph both leave out the
events.

A constraint shows its properties in the Inspector, in the words of Spine (`skeleton_editor.c`). A press on
the name of a bone or of the target selects it. A mix and each other share shows from 0 to 100, and the statement holds
it from 0 to 1. An ik of two bones has Positive and Softness, and an ik of one bone has Compress.

Match of a transform constraint sets the offsets, so that they hold the first bone at its place on show. Link sliders
moves each mix with one of them. A path constraint has the words of its modes under its spacing, its position and its
rotate mix. Global of a physics constraint takes the value from the skeleton.

In setup mode a change writes the statement of the constraint, and a value at its default has no key there. In animate
mode a value with a timeline takes a change that no key holds. Its key button, `K` and Auto Key key each value of the
timeline. The wheel moves the rows where the Inspector has no room for them.

Reset brings the selected physics constraints to rest in the viewport and in the Preview. Reset All does so for each
physics constraint. The key button of each of the two puts a `reset` key.

Simulate and Deterministic say how the viewport shows the physics, and the text does not hold them.

- With Simulate, the physics goes on in time, in setup mode too. It follows a play, a drag and a new frame.
- With Deterministic, animate mode shows the physics of a play from the frame 0 to the frame on show. Thus a frame
  has one pose. A long animation takes more time for each frame.
- With no Simulate, animate mode does the same, and setup mode shows no physics.

The ghosts show no physics. The label Limit shines while the limit holds a move.

New IK Constraint, New Transform Constraint, New Path Constraint and New Physics Constraint stand in the Inspector for
the selected bones in setup mode (`skeleton_editor.c`). The next press on a bone, in the tree or in the viewport,
is the target. A path constraint takes a `slot` or a path, and a physics constraint has no target. An ik takes one bone,
or a bone and its child. Each selected bone gets a physics constraint of its own.

A press in empty space makes a new bone there as the target. For an ik, a press on a constrained bone makes the target
at the tip of that bone. The new bone and the constraint undo as one step. A target is not
under a constrained bone of an ik or of a transform constraint.

The tree shows the constraints in the order in which they apply, and a new one applies last. In setup mode a drag moves
a constraint up or down in the list, and the row Constraints has Reset. Reset puts a constraint after those that move
its target or a bone over its bones. Both write the keys `order`.

Ctrl with a press on a constraint in the tree puts it into the selection or out of it. Ctrl+C copies the settings of
the constraint that shows its properties, and Ctrl+V gives them to each selected one of the same kind. Each one keeps
its bones, its target and its order. In animate mode the pasted values are changes, which Auto Key or K keys.

A bone that a constraint moves is hollow in the viewport, and each other bone with a length has a fill in its color. In
the tree, a bone has a link for each constraint that moves it, and a target has a crosshair. A press on one of these
annotations selects its constraint.

Each constraint has the icon of its kind in the tree, and that of a path constraint has the color of its first bone. A
warning stands beside the icon of a bone, an attachment or a constraint whose pose can be wrong:

| Row | Warning |
|---|---|
| a bone | a skin has a bone over it, and does not have the bone |
| an attachment | it has weights for a bone with a warning |
| an attachment of a skin | it has weights for a bone of other skins alone |
| a constraint | a skin has its target bone, and does not have the constraint |
| a constraint | skins have each of its bones, and none of them has the constraint |
| a path constraint with Chain Scale | its bones have different parents, and the first is not the parent of the others |
| a physics constraint | each of X, Y, Rotation, Scale X and Shear X is 0 |
| a physics constraint | Rotation, Scale X or Shear X is over 0, and the bone has no length |
| a physics constraint | a spring left the range of its numbers in the viewport, up to the next Reset |

A selected path has a handle for each path constraint whose target it is. The handle is at the position of the
constraint, in the color of its first bone. A drag of the handle changes the position. Past the ends of an open path the position
goes on along the dashed lines. With Ctrl a press passes the handle, and takes a knot under it. In animate mode the new
position is a change, which Auto Key or K keys.

The pencil next to a name chooses another bone or target with the next press. The pencil of the bones of a transform or of
a path constraint takes each press. The order of the presses is the order along the path. A second press on a
bone takes it out. The button next to Child takes the second bone of an ik out. Space and Escape end the mode.

Under a slot come its attachments in the skin `default`, then its skin placeholders, as Spine shows them. The
placeholders of the `placeholder` statements come first. Then comes each other name that another skin gives an
attachment of the slot, once for all the skins. The attachment of the active skin stands under its placeholder. A
placeholder shows the skin icon before its name. A region or a mesh under a placeholder shows its `path`, the name of
the attachment in Spine.

With the view setting Show all skin attachments on, the attachment of each skin stands under the placeholder. Its row
shows the name of its skin first, then a slash. The active skin has a row there with no attachment too, and Set Parent
takes a press on it. The setting starts off. While it is off, the Dopesheet and the Graph
show no `deform` key of an attachment that only other skins have.

The bones and the constraints that the active skin names stand under its row, in the order of its keys. Each opened
skin shows them too. A skin that is not active and not open shows no rows under it, as a closed node of Spine.

A bone or a constraint with `skin true` shows the skin icon of Spine at the right of its row. A press on the icon opens
each skin that names the record, and picks the record under each of them, as Spine does. The cursor goes to the
statement of the record. The skins stay open until the next press on a skin icon. Where no skin names the record, the
press does nothing.

Remove takes a bone or a constraint out of the skin of its row. After a press on a skin icon, Remove takes it out of
each opened skin. Remove shows with no active skin too.

The slots, the skins, the constraints, the events and the animations can stand in folders, as in Spine. A folder is a part of the
name before a slash: the event `attacks/reload` is `reload` in the folder `attacks`. A folder can stand in a folder. No
statement makes a folder, and thus a folder with no record in it does not stay.

New Folder of the Inspector puts the selected records into a new folder beside them, and asks for its name. A name with
a slash makes a folder in a folder. The other edits of a folder work on each record in it:

| Edit | What it does |
|---|---|
| Rename | gives the folder a new path, and each key that names one of its records follows |
| Duplicate | copies the records into a new folder, where they keep their names |
| Delete | deletes the records |
| New Skin, New Event, New Animation | puts the new record into the folder |
| Reset | puts the constraints of the folder in the order that fits them, in setup mode |

A press of the middle button on a folder selects the records in it. A double press selects those of its folders too.

A drag puts a skin, an event, an animation or a folder onto a folder, or onto a record in it. A drop on the group takes
it out of its folders. A constraint goes into the gap that shows a line. At the end of a folder the gap is in the folder,
and with the pointer further left it is outside.

A bone, a constraint or a folder of constraints drops on a skin, and a skin drops on each of them. The skin then takes
the record, as Add to Skin does. The skin `default` takes none.

The constraints keep the order in which they apply. A constraint between two others of a folder parts the folder, which
then shows twice. A drag of a folder of constraints takes each of them to the gap, in their order.

The folders of the slots stand under Draw Order: `slot root.hair/long/strand` is the `slot` `strand` in `hair` and
`long`. The folder of a `slot` does not depend on its bone.

Under its bone a `slot` shows its own name. The view setting
Show slot folders under bones puts the folders there too. A folder then shows under each bone that has a `slot` in it.
The view setting Show slot paths shows the folder there as a part of the name, in a dimmer color. Both start off.

The Animations view and the Skins view show the folders as the tree does. A right press expands or collapses a folder in
both places. The pin of a folder pins each skin in it, and takes the pins off where each one has a pin.

A drag of a folder, and + and - with a folder selected, move
each `slot` in it in the draw order. In animate mode a drag changes the order alone, and a key can part a folder too.

A name of the tree can start with the name of the skeleton and a slash. With Hide skeleton names on, an ellipsis shows
in their place. With Delete confirmation off, Delete asks nothing, and Shift with Delete still asks. With Double click
shortcuts off, a double press is two presses in the whole editor.

With the view setting Hide skin names on, a name of the tree can start with the name of the active skin and a slash. An
ellipsis then stands in their place, as in Spine: `girl/head` shows as `...head` while the skin `girl` is active. The
setting starts off.

A skin bone or a skin constraint is active only where the active skin names it, as in Spine. The view settings of the
tree for them in the Preferences are Hide skin bones and constraints and Hide viewport skin bones. The first starts off,
and the second starts on, as Spine keeps it. With Hide skin bones and constraints on, the tree shows no row for a bone or a
constraint that is not active. The bones under such a bone show no rows too. The rows under a skin stay.

With Hide viewport skin bones on, the viewport, the Dopesheet and the Graph show no bone that is not active. A press or
a box in the viewport does not pick such a bone. With it off, each bone is active, and its attachments show. The skin
still chooses the skin constraints.

Each animation in the tree has a visibility dot at the right of its row, as in Spine. A press on the dot makes the
animation the active one, and the selection stays. A press on the dot of the active animation leaves none active. The
viewport then shows the setup pose.

Each skin in the tree has a visibility dot at the right of its row, as in Spine, and the skin `default` has none. A
press on the dot makes the skin the active skin. A press on the dot of the active skin leaves no skin active. The
viewport shows the frame on show in the active skin, with its skin bones and its skin constraints.

A press on the group Skins picks it, and New Skin of Spine stands under the tree (`edit_skin.c`). New Skin puts the
block of a new skin into the text as one step of undo, and the cursor goes to its statement. The new skin takes the
name `skin`, or `skin` and the first number from 2 that no other thing has. Its block goes after the last skin. A
skeleton with no skin takes it before its first constraint, event or animation, else at the end.

A selected node of the tree has three buttons at its name in the Inspector: Duplicate, Rename and Delete, as in Spine.
`Ctrl+D`, `F2` and `Delete` do the same, and a double press on a row of the tree opens Rename. Each works on every
selected node, of any type (`edit_tree.h`). OK or Enter makes the change as one step of undo. Cancel or Escape closes
the pane.

The select buttons stand at the left of the three, one for each type of node that the selection belongs to or uses. A
press selects those nodes:

- the `slot` of an attachment, and the bone of a `slot`
- the constraints of a bone or a `slot`, with a button for each kind, and the skins that name a bone or a constraint
- the bones and the target of a constraint
- the source of a linked mesh, and the linked meshes of a mesh.

- **Duplicate** (`edit_tree_duplicate.c`): a copy takes the name of its source and the first number from 2 that no other
  thing has. A bone takes what is under it with it, and the keys of it. The copies become the selection. A node with no
  option takes its copy at once, with no pane. A root bone takes no Duplicate.
- **Rename** (`edit_tree_rename.c`): each statement and each key that names the node takes the new name. The pane asks
  for each selected node in turn. It stays open where the name is that of another thing.
- **Delete** (`edit_tree_delete.c`): what names the node goes too. The pane shows the count of the constraints, the
  linked meshes and the attachment keys that go. The weights of a bone go to the other bones of each vertex. The first
  root bone and the skin `default` take no Delete. A selected key of the Dopesheet takes the key `Delete` first.

The pane shows only the options that the nodes have a use for (`edit_tree_offers.c`). An option that is on stays on for
the next pane.

| Option | Shows for | What it does |
|---|---|---|
| Delete placeholders | Delete of a skin that alone fills a skin placeholder | the placeholder goes too. Else it stays as a statement `placeholder` |
| Rename slot | Rename of a bone with a `slot` of the same name | the `slot` takes the new name too |
| Rename attachment | Rename of a `slot` with an attachment of the same name | the attachment takes the new name too |
| Keep image path | Rename of an image of the skin `default` | the `path` keeps the image. Else the new name gives the image |
| Duplicate keys | Duplicate of a constraint or an attachment with keys | the copy takes copies of the keys |
| Duplicate constraints | Duplicate of all the bones of a constraint | the constraint takes a copy that uses the new bones |
| Duplicate bones and targets | Duplicate of a constraint | the bones and the target take copies too |

A skin has its own pane of Duplicate, with the options that the skin has a use for. OK or Enter makes the new skin as one step of undo, and Cancel or Escape closes the pane
(`edit_duplicate.c`). The new skin has the attachments, the bones and the constraints of the source, and its block goes
where New Skin puts one. It takes the name of the source and the first number from 2 that no other thing has. A number at
the end of the name of the source gives way to the new one.

| Option | Shows for | What it does |
|---|---|---|
| Linked meshes | a skin with a mesh | the new skin has a `linkedmesh` of each mesh in place of a copy |
| Inherit deform | a skin with a mesh, while Linked meshes is on | the linked meshes move with the `deform` keys of their parents, and take no copies of the keys |
| Duplicate keys | a skin with `deform` keys | each `deform` key of the skin has a copy for the new skin in each animation |
| Rename attachments | a skin with an image | the `path` of each image has the name of the new skin and a slash before it, for art in a folder of the skin |

Set Parent of Spine puts the selected bones under another bone in setup mode. It stands under the tree for a bone, and
`P` turns it on too. The next press on a bone, in the tree or in the viewport, gives the new parent. A drag of a bone
onto another in the tree does the same (`edit_bone_parent.c`).

Each bone keeps its place in the world, and its keys stay as they are. The chain is the hierarchy, and thus the bone
takes a new chain. Its child bones, its slots, its constraints and each statement that names one of them follow. A bone
that stands before its new parent in the text goes after it. One undo takes all of it back.

Set Parent of a `slot` takes the next press on a bone too, and so does a drag of the `slot` onto a bone. Each selected
`slot` goes to the bone, and its attachments keep their places in the world. A `slot` takes a number after its name
where the bone has that name already (`edit_slots.c`).

New Bone puts a bone at the tip of the bone on show, as Spine does.

Split of Spine makes a number of shorter bones from each selected bone with a length (`edit_bone_split.c`). The bone
itself is the first of them. It keeps its name, its child bones and its slots, and the last new bone ends at the old
tip. A new bone takes the next number after the name, and the color and the icon of the bone.

| Option | Effect |
| --- | --- |
| Nested | each new bone is a child of the bone before it. With no Nested, each has the parent of the bone. The new bones of a root always nest |
| Fibonacci | the lengths follow the numbers of Fibonacci, the longest first. With no Fibonacci, they are equal |

One undo takes all of it back.

A press on an attachment picks it. Set Parent of Spine then stands under the tree, and `P` turns it on too
(`edit_parent.c`). It takes the next press on a `slot` or on a bone, and a drag of the attachment onto one does the
same. The attachment goes to the `slot`, and a bone gets a new `slot` for it. It keeps its place in the world, and a
`slot` that shows nothing shows it.

With a skin active, a press on a skin placeholder moves the attachment into the active skin for that placeholder. A
press on the attachment under the placeholder does the same, and the attachment that the skin had there goes with its
`deform` keys. A region pressed onto the old region takes its `x`, `y`, `rotation`, `scaleX` and `scaleY`, as in Spine.

The moved attachment takes the name of the placeholder, and an image keeps its own name in `path`. Its `deform` keys, its
linked meshes and the `attachment` of its `slot` follow it, and one undo takes all of it back. A mesh with linked meshes
does not go for another. Space or Escape ends Set Parent.

A mesh and its linked meshes share one `slot`, as in Spine. Thus a move of one of them to another `slot` moves each of
them, with its `deform` keys. The others keep their names and their skins, and each name must be free in the new `slot`.

New Skin Placeholder stands beside Set Parent. It moves the attachment into the active skin for a new placeholder of its
`slot`, as one step of undo.

A press on a `slot` picks it, and New Skin Placeholder of Spine stands under the tree. It puts a `placeholder`
statement after the statement of the `slot`, and the cursor goes to it. The new placeholder takes the name
`placeholder`, or `placeholder` and the first number from 2 that no attachment of the `slot` has.

With a skin active, a press on a bone or a constraint in the tree picks it. A press on a bone in the viewport picks it
too. Add to Skin of Spine then stands under the tree. Add to Skin puts the chain at the end of a list of the active
skin: `bones`, or `ik`, `transform`, `path` or `physics` for a constraint. The bone or the constraint takes `skin true`.
Both writes undo as one step.

Add to Skin then stays lit. Each press on a bone or a constraint in the tree, and on a bone in the viewport, adds it too.
A second press of Add to Skin, Space or Escape ends it.

A press on a bone or a constraint under the active skin lights its row, and Remove stands under the tree. Remove takes
its chain out of the list of the skin, and a list with no other chain goes with it. Where no other skin names the bone
or the constraint, its key `skin` goes too.

The row whose statement holds the cursor is lit. A press on a row puts the cursor on its statement, and thus a press on a bone's row selects the bone in
the viewport. The wheel scrolls the rows.

A row with rows under it has an arrow, and a line goes down from the arrow through those rows. A press on the arrow
closes or opens the row (`skeleton_editor.c`). A right press anywhere on the row closes or opens it with each row under
it, as in Spine. The buttons Expand and Collapse at the top of the tree take the selected rows and each row under them.
With no selection, and at a double press, they take the whole tree, and Expand then leaves the skins as they are.

While Auto scroll is on, a selection in the viewport opens and scrolls the tree to its row. A right press on that button
scrolls to the selection at once. A right press on an annotation selects its node with no scroll. Alt with Left
collapses, and Alt with Right expands. Alt with Up and with Down select the row before and the row after
(`skeletonview_tree_bar.c`).

The button of the filters at the top of the tree opens a menu with the types of nodes. A press on a type shows that type
alone, and with Ctrl or Shift it shows or hides the type. Reset shows each type. The button has a red ground while a filter takes
a type out, and a right press on it turns the filters on or off. The buttons Bones, Slots and Attachments show or hide
those nodes.

A node that the filters take out leaves its rows in the tree. With the bones out, Draw Order goes, and the slots stand in
the draw order, where a drag moves them. With an attachment out, a press on it in the viewport selects its `slot`
(`skeletonview_tree_filter.c`).

The search box over the tree finds nodes by their names, without case. Enter or a press on the box opens it. `*` in the
text is any characters, `?` is any one character, and `\` before one of them takes the character itself. A text with
`/` at both ends is a regular expression.

The tree dims each node that does not match the text. Enter, F3 or the next button selects the next match, and Shift with
the key or the previous button selects the one before. Escape clears the search. With Text search filters on in the menu
of the filters, the tree shows the matches alone (`skeletonview_search.c`).

The button at the right of the search box opens the pane of Find and replace. It looks at the names of the nodes, or at
the paths of the images. Its options are Match case, First occurence, Regular expression, Unused and `Missing images`. Its
scopes are Entire project, Tree selection and Current skin. A press on a type takes that type alone, and with Ctrl or
Shift it turns the type.

A find looks at the name of a record after its folders. With `Show folders` on it looks at the folders too, and a
replace can change them.

The matches stand at the right of the pane, each with its new name. A press on a match turns its check. A green arrow
says that the new name can go, and a red one says that it cannot. Select or Mod and Enter selects the matches in the
tree. Replace or Enter puts the new names as one step of undo, and Escape closes the pane. With Regular expression, `$1`
in the new text is the first group of the match (`skeletonview_replace.c`).

A rest of the pointer on a `slot`, a region or a mesh shows its image beside the tree, and the viewport shows its
attachment. While the image shows, each other row shows its image at once. F1 shows the image with no rest. With the
setting Tooltips off, F1 alone shows it (`skeletonview_picture.c`).

A drag of a row begins a quarter of a second after its press. While the pointer is over or under the tree, the tree
scrolls that way. The wheel scrolls the tree in a drag too, and a right press closes or opens a row
(`skeletonview_tree_drag.c`).

A press on the arrow with Alt gives each row under it the same state, as in the
Hierarchy of Unity. A press on a bone in the viewport opens the rows over it, and the tree scrolls to its row. A row
stays closed over an edit of the text while its name and the rows over it stay.

The tree reads the text again at each new bake. A text that does not read keeps the tree of the last text that did.

The mode switch of Spine stands at the top left of the viewport: Setup and Animate. Animate mode shows the active
animation at the frame on show, from the frames of the bake. A press on the row of an animation in the tree makes it
the active animation, and goes to animate mode. Animate with no active animation makes the first animation active.
Setup goes back to the setup pose.

In animate mode the Dopesheet stands at the foot, under the main toolbar. Its controls of the playback are those of
Spine. They go to the first frame and to the frame before. They play backward and forward, and go to the next frame
and to the last frame. The loop comes last. Then come the frame on show, from 0, and the name of the animation.

A play shows each frame for the time of its region (`duration`). At an end it goes round where the loop is on. Where
the loop is off, it goes on past the end of the animation, and a play backward stops at the first frame. A press on a
control that plays ends the play. A new bake finds the active animation again by
its name.

Under the controls, the ruler of the frames stands over the keys of the animation (`dopesheet.h`). The first row is
the overview, with each key. Each key stands at its frame: its time at the `fps`, rounded.

A row follows for each bone with keys, as in Spine. The keys of a `slot` and of its attachments go under the bone of the
`slot`. The keys of a constraint go under its first bone. The rows of the events come after the bones, and Draw Order
comes last.

The mark at the left of a bone expands it, and a row of each of its timelines follows it. The words of a row are those
of Spine, as in `Rotate` and `Attach: mouth`, with the item after the colon. A deform row and a sequence row have the
`slot` and the attachment there. A collapsed bone shows each key under it. An expanded bone shows only the keys that
several of its rows have at one frame.

The icon of the bone stands before the name of a bone. The icon of the type of the keys stands before each other row, in
the color of the keys. The rows of the Graph have the same icons.

Each type of key has a color of its own, as in Spine. Rotate is green, Translate blue, Scale red and Shear yellow. Keys
of several types at one frame of the overview or of a bone are white. A selected key has a ring round it, and the line
to its next key takes the color of the ring. A curve of the Graph has the color of its keys. The curves of a color key
take the red, the green and the blue that they key.

A line joins two keys of a timeline whose values change. The line is straight for linear, dotted for stepped, and bent
for bezier. Two keys with one value have no line, and neither do keys with no transition, such as Attach. An expanded
row stays expanded at each new bake.

A press on the ruler shows its frame. A press on a key selects it, shows its frame, and puts the cursor on its statement.
A press on a key of the overview or of a record selects each key under it, as in Spine.
The wheel scrolls the rows.

A press on the name of a row selects its item in the tree, as in Spine. The name of the animation selects the animation.
The name of a bone selects the bone, and the name of a timeline selects its item. With Ctrl, the press puts the item
into the selection or out of it. The name of a bone transform picks its tool too. A right press on the name of a bone
expands or collapses it.

With the lock on, a press on a key selects its item, and the rows stay.

A press with Ctrl adds a key to the selection, or takes it out of the selection. Ctrl+A selects each key of the row of
the last press on a key. Where the selection holds each of them, Ctrl+A selects each key on show. A drag in empty room
draws a box, and the box selects each key whose frame and row it holds. With Ctrl the box adds its keys to the
selection. With Ctrl down before the press, a drag that starts on a key draws a box too.

A click in empty room of the Dopesheet shows its frame, and so does a press on a key. The settings Jump to frame and Jump
to key turn each of them off.

A quick release leaves no box. A pause before the release keeps the box round the keys that it holds. With the setting
Box select pause off, a quick release keeps the box too.

Ctrl keeps the
boxes before it, and a box without Ctrl takes their place. A drag of an edge of a kept box scales the selected keys in
time from its other edge. The keys move by whole frames, or with the pointer with Shift. A press on a key outside the
selection, Ctrl+A, a delete and a move of the keys end the kept boxes.

Space, Escape and a double press in the viewport end the selection of a bone, and the Dopesheet then shows each row.

A drag of a selected key moves each selected key by whole frames, no earlier than 0. With Shift the keys move with the
pointer, and their times take four places after the point. Ctrl and Shift at the start of the drag copy the keys, and
the copies move. A double press on a key deletes it, and Delete deletes the selected keys.

The draw order has one row, Draw Order, after the records. It shows with no selection, with a `slot` as the selection
or with Draw Order as the selection. A key of it moves, copies and leaves as one, with each of its statements.
Each event with a key has one row there too. It shows with no selection, or with that event as the selection.

Each edit of the keys writes the body of the animation again (`dopesheet.h`). The keys go in the order of their times,
and a `time` leads each time with keys. Two keys at the same time share one `time`, with the curve of the first of
them in the file. A `time` with no key after it goes. The lines under a key move with it. One undo takes back a whole
drag.

The tab Graph stands beside the tab Dopesheet, and one of them is on show. The Graph shows a curve for each value of
each timeline under the selected bones. With no selected bone, it shows the curves of each bone. The plot puts the
frame across and the value up.

The name of each row stands at the left after its dot. A property has one row for its curves, and a property with no
curve, such as Attach, has a row too. The events and the draw order with keys come last.

A press on a dot shows the curves of its row alone, and a second press hides them. With Ctrl, or with the right button,
the press turns the dot of its row, and each other dot stays. A press on a name selects its item, and a right press on a
key of the plot selects the item of the key.

Frame fits the plot to the selected keys, and Auto fits it to each curve on show at each read. The wheel zooms the plot
round the pointer. A right drag pans it, and Alt with a right drag zooms each axis apart. A right drag of
the names pans the rows up and down.

A press on a key of the plot selects it and shows its frame. With Ctrl the press adds the key to the selection, or
takes it out. A double press deletes the key. The Graph and the Dopesheet share one selection. A drag in empty room of the plot draws a box, and the box
selects each key of a curve on show that it holds. With Ctrl the box adds its keys to the selection.

The setting Drag to edit starts on. A drag in empty room then moves the selected keys on show, and a click ends their
selection. With the setting Jump to frame on, a click shows its frame too, and it starts off. With Jump to key
off, a press on a key leaves the frame on show as it is.

Ctrl+A selects each key of the curve of the last press on a key or a handle. A second Ctrl+A selects each key on show.

A drag of a selected key in the plot moves each selected key by whole frames, and with Shift by the move of the pointer.
Each curve on show of a selected key adds the rise of the pointer to its value (`dopesheet.h`). The value of a color or
of an alpha stays from 0 to 1. One undo takes back a whole drag. With Ctrl and Shift down at the press, the drag copies the
selected keys.

A key on a bezier shows its two handles: the handle out of the key and the handle into the next key. A press on a
handle selects its key, and a drag moves the handle with the pointer, inside the step. The key takes a bezier of its
own, and its other curves keep the shape that their `time` gave them. The `time` keeps its curve.

A box stands round the selected keys of the curves on show where they stand at more than one frame. A drag of its left
or right edge scales the selected keys in time from the other edge, as one step of undo. The edge moves by whole
frames, and Shift frees it. An edge past the other edge puts the keys in the other order.

The axes buttons Left/right and Up/down of the Graph restrict a drag of keys to time or to value. One of them stays
on. With Snapping on, a drag that rises less than a press reaches keeps the values of its keys. The key of the press
takes the value of a key near it that the drag does not move. A key of its own curve comes first.

Shift and Alt together turn that key snapping off for the drag. A line across the plot stands at the value of a snap.

A move or a scale of keys can change the step of a key. The handle modes Value and Shape of the Graph then keep the
handles of its bezier. Value is the mode at the open. With Value, each handle keeps its part of the step, and thus it scales
across with the step. With Shape, each handle keeps its seconds from its key, inside the new step, and the key takes a
bezier of its own.

Store of the Graph keeps the body of the active animation and each of its curves. The Graph draws each kept curve
dim behind the same curve on show, and a second Store lets the store go. Swap puts the kept body in place of the body
in the text, as one step of undo. The store then keeps the body that Swap replaced.

The Graph shows the rows of each selected bone, or of each bone with no selection. A selected `slot`, attachment or
constraint shows its bone. The rows go in the order of the selection, and a drag of the name of a bone moves its rows up
or down. The Dopesheet has the same order and the same drag. The dots of selected bones come on by themselves.
With no selection the dots of a few bones come on, and with many bones only those of the first one.

Lock keeps the bones on show while the selection changes. Refresh shows those of the selection again, and the lock
stays. Select selects each bone on show, and the cursor goes to the statement of the first one.

The filter button of the Graph opens a menu of the filters of Spine. The first four are Rotate, Translate, Scale and
Shear, each with its X and its Y. The others are Current tool, RGBA, RGB, Alpha, Attach, Deform, Event, Draw order, IK,
Transform, Path and Physics.

A press on a filter shows its curves alone, and Ctrl or Shift adds the filter or takes it away. Current tool shows the
bone transform of the tool of the main toolbar. Reset puts back each filter. Filter in the menu, or a right press on
the button, turns the filters on or off. The button shows red while a filter leaves curves out.

The bar of the Dopesheet holds the same lock, Refresh, Select, Key shown and filter button, and each acts on the
Dopesheet. The rows follow the selection as those of the Graph do, and a selected event shows its own row. Draw Order
shows with a selected `slot` or attachment, with Draw Order as the selection, and with no selection.

The cursor on the statement of a bone, a `slot` or a constraint selects it, as a press on a bone selects it in Spine.
The cursor on the statement of an animation selects none. A cursor on a key or another line keeps the rows. The filters
of the Dopesheet stay apart from those of the Graph. The Dopesheet shows the keys of a timeline where its mask holds a
filter of one of its curves. The overview shows the keys of the rows on show.

Repeat of Spine is the loop of the playback. With the loop off, the Graph shows the setup pose at the left of the first
key. The value of the last key stands at the right of the last key. With the loop on, the animation starts again after its
last frame, and its curves stand dim before and after it. Where the first and the last keys have one value and are
bezier keys, each shows the handle of the other. The arrow under frame 0 adds room before frame 0, and Auto goes off.

The Favor slider of the Graph moves the selected keys, and each drag is one step of undo. Its middle keeps the values
of the keys, and a place past an end goes further. With no keys selected, a drag first keys each curve on show at the
frame on show, as Key shown does. Then it moves those keys. Its modes are those of Spine:

| Mode | The left end | The right end |
|---|---|---|
| Favor | Toward the key before the keys of a curve. A key further from that key moves more slowly. | Toward the key after them, in the same way. |
| Blend | The key before them. | The key after them. |
| Shift | Each key moves by the same amount, and the first key goes to the key before them. | The same, and the last key goes to the key after them. |
| Linear | Away from the line between the keys around them. | Onto that line. |
| Average (curve) | Away from the average of the keys around them. | Onto that average. |
| Average (frame) | Away from the average of the selected keys of its frame. | Onto that average. |
| Average (all) | Away from the average of the keys around the keys of each curve. | Onto that average. |
| Default | Away from the default of Spine, 0 and 1 for a scale. | Onto the default. |
| Setup | Away from the setup pose. | Onto the setup pose. |
| Store | Away from the curve in the store. | Onto the curve in the store. |

In Favor, Blend and Shift, a key with no key before it stays at the left end. A key with no key after it stays at the
right end. A press over other keys, or over keys that an edit moved, puts the slider at its middle. The heart does
the same.

The two handles of a key stay in one line, as Spine links them. A drag of one handle turns the other handle of the same
key with it, and the other handle keeps its place in its step. A key that is `separate` leaves its other handle where
it is. Alt at the press on a handle makes its key `separate` first, and Alt down again in the drag turns that.
Shift holds the handle on its line through its key, and changes its length alone. Ctrl with Shift changes the
length of the other handle of the same key by the same share.

The curve buttons Linear, Stepped and Bezier stand in a strip at the foot of the Graph. A press on one gives each
selected key that curve of its own, as one step of undo. Bezier gives the handles of a line, a third and two thirds
into the step, and Bezier on a bezier resets them so. A key with no curve of its own takes none for the curve of its
`time`. The button of the curve that each selected key has stands lit.

The preset buttons of Spine follow the curve buttons. Each gives each selected key a bezier of its own, as one step of
undo. The handle into a key is in the curve of the key before it, and a preset moves it where that curve is a bezier.

| Preset | What it does |
|---|---|
| Automatic | The key takes the state `automatic`, or each selected key loses it where each has it. Each write points the two handles along the slope from the key before to the key after. A key at an end takes the slope to its one neighbor. |
| Separate | The key takes the state `separate`, or each selected key loses it where each has it. |
| Flat | The two handles of the key go level with the key. |
| Bounce | The handle out points at the next key, and the handle into the key points at the key before it. The key takes `separate`. |
| Ease out | The handle out of the key goes level with the key. |
| Ease in | The handle into the next key goes level with that key. |

Each preset but Separate, and each drag of a handle, ends `automatic`. Automatic and Separate stand lit where each
selected key has the state.

In animate mode a key button follows each tool of the main toolbar, and Auto Key follows the axes. A key button is
green where the lit bone has no key of its tool at the frame on show. It shows red where the bone has a key there,
and yellow where the bone has a change of the tool that no key holds.

A drag of a bone in animate mode poses the frame on show, and moves the bone by the tool. No key holds the move: the
bone and its art move, and the text stays. The first move reads the text and the art once, and each move then draws
the frame with the changes (`sheet.h`). A change of the frame on show loses it, and so does a change of the
mode.

A press on a key button keys its tool on the lit bone, with its values at the frame on show. K keys each change. The row
of a bone in the tree has an orange key button while a change of its transform waits. A press on it keys that bone alone.
With Auto Key on, each move of a drag keys its change, and one undo takes back the whole drag.

Key shown, in the bar of the Graph, or Ctrl+Shift+L, keys what the Graph or the Dopesheet shows. Each bone with a key
on show takes a key of the tool of that key, with its values at the frame on show. Thus the keys hold the pose of that
frame. A key of a slot or of a constraint keys nothing. One undo takes back all of the keys.

Alt in a drag of keys is Shift of Spine: the keys after the moved keys move with them. Only a timeline with a
moved key changes, and its keys after its first moved key move. They keep their values and stay out of the
selection. Alt let go in the drag puts them back. In the Graph, Alt with Shift or Ctrl does not carry them.

Ctrl and Alt in a drag of keys are Offset of Spine. The loop is the loop range where it has both ends. Else it goes
from 0 to the last key of the animation. A timeline loops where it has a key at each end of the loop, with the same
values. Its selected keys inside the loop move inside it, and a key that passes an end comes back in at the other
end. Its key at the end stays, and its keys outside the loop stay.

Where its key at the start moves away, a new key goes at the start. The new key and the key at the end take the value
of the loop at its end, and thus the loop stays whole. A selected key of another timeline moves as in a drag. Offset in a
second drag starts from the keys as they are, and a key at the start that it made stays.

Shift, Offset and Adjust stand in the strip at the foot of the Dopesheet. A press turns each on or off, and each is
lit while it is on. While Shift is on, each drag of keys in the Dopesheet carries the keys after them, as Alt does. While Offset is
on, each drag moves the keys inside the loop, as Ctrl and Alt do. Offset goes before Shift.

While Adjust is on, a drag of a bone in animate mode with Rotate, Translate or Scale changes keys. It changes the
selected keys of the timeline of its tool on that bone. Each of those keys takes the change of the drag, as a key button gives the values
of a key. Keys of 0, 50 and 85 with a turn of 15 become 15, 65 and 100. One undo takes back the drag. Where no
selected key is on that timeline, the drag is a change that no key holds, as with Adjust off.

The view settings of the Dopesheet are Toolbar, Rows and Sync. Toolbar and Rows start on, and Sync starts off. With
Toolbar off, the Dopesheet shows no bar and no strip at its foot, and its rows take that room. With Rows off, it shows
no names, and its keys take the whole width.

With Sync on, the foot shows the Graph in its top half and the Dopesheet in the half under it. The Dopesheet shows the
rows of the curves on show in the Graph alone, and it shows no lock and no filter button. A zoom or a pan of either
view moves the frames of each, and thus a frame stands at one place across the two. Rows then hides the names of each
half. A press or a turn of the wheel in a half puts its view on show for the keys. Sync off gives back the tabs.

The gear at the foot of the strip of r2d opens and closes Preferences, and the gear is lit while the window is open. The
window is that of tabvla. Settings holds the view settings of the Dopesheet, and then those of the tree. A press on a view
setting turns it on or off, and orior's folder keeps it for the next start of r2d.

Six settings are numbers, each on a slider. Row height is the height of a row of the Dopesheet and the Graph, 16 to 32
pixels. Tree indentation is the way that a depth of the tree steps in, 4 to 24 pixels. Bone scale is the size of the
bones in the viewport, 25 to 400 percent. The zooms of the wheel and the slider go down as it goes up, and thus a large
skeleton fits. Background: Size is the size of the checkers of the viewport, 10 to 120.

Smoothing goes from 0 to 11, and it is the Smoothing of an export. At 0, a larger image shows its nearest pixels. With
Anisotropic filtering, a smaller image takes the mean of the pixels that each pixel covers. With Keep edges, a pixel
that is not whole has no smoothing.

Automatic backup is the minutes, 0 to 30, after which a text with changes goes into the folder of the backups. At 0, no
such copy goes there. A copy of the file also goes there just before each save. The name of a copy ends with its date and
its time. `Backups` in the menu File opens that folder, `r2d/backups` in orior's folder.

A region or a mesh whose image is not there shows a red picture at the size of the image. With `Missing images` off, that
picture is black. A bake to files, a game and an export refuse such a skeleton.

With Backface culling, the viewport does not draw a region or a triangle of a mesh that shows its back. A scale below 0
turns an image to its back.

With Pan momentum, a fast pan of the viewport or of the Outline goes on for a moment after its release.

With Smooth scrolling, the rows of the tree, of the Dopesheet and of the Graph slide to their places after a turn of
the wheel. With it off, they stand there at once.

With Highlight attachments, the edge of each selected image and of the image under the pointer shows over the frame.
With Highlight smoothing off, that edge shows its pixels where the viewport is larger than the frame.

Three settings are the colors of the viewport, each as six or eight hex digits: Background, Background: Checkers and
Background: Gradient. The last two digits of eight are the alpha, and an alpha of 0 hides that part. The gradient is
clear at the top of the viewport and has its whole alpha at the foot. A setting with no color takes one from the theme.
Two lines show the origin of the world.

Preview in the strip of r2d opens and closes the floating Preview. It plays the text on the tracks of the animation
state, while the viewport stays the view of the edits. The list of animations is at the bottom left of the pane, and
the track controls at its bottom right.

A press on a track button makes it the active track. Where the last track on show
has an animation, another row of tracks shows, up to 15 tracks. A press on an animation sets it on the active track,
as setAnimation does. A second press empties the track over its Mix, as setEmptyAnimation does.

A right press on a track button empties that track, and a right press on an animation puts the cursor on its
statement. Speed and Alpha change the track at once. Mix, Repeat, Hold Previous and Additive apply to the next
animation set on the track. Track 0 shows no Alpha, Hold Previous or Additive. An edit of the text plays at once, and
each track keeps its animations by their names.

Weights in the strip of r2d opens and closes the floating Weights pane. Its list has the bones that the selected
attachment is bound to: a mesh, a path, a `boundingbox` or a clip. A linked mesh shows the weights of its parent. The
name of a bone is bright where the bone has a weight. With vertices in the selection, each bone shows its weight on
them, and `*` where they differ.

A press on a name selects the bone in the list, and Ctrl or Shift adds one. A press on the selected bone takes it out of
the selection. A press on the color of a bone locks it, and its weights then stay. The text keeps no lock. A drag of a
name moves the selected bones in the order of the list. A right press on a name selects that bone in the tree and the
viewport.

With several attachments in the selection, the list has the bones that all of them have, in the order of the last one.
The actions and the brushes work on each attachment, as one step of undo. Selected vertices belong to the
last attachment, and an action or a brush with them changes it alone. A bone that the list does not have is gray in the
viewport.

An action that shows nothing by itself gives a toast, as in Spine. A toast stands at the foot of the viewport for two
seconds, with the action and the count of the things that it took. Copy and Paste give one, and so does Weld. Delete
gives one where attachment keys go with an attachment, and where an edge of Edit Mesh cannot go.

The button beside `Bones:` selects the vertices that have a weight on a selected bone. Copy takes the names of the
selected bones, or of each bone where none is in the selection. Paste binds those bones to the selected attachment. With
the Weights tool on and vertices in the selection, the two take the weights of the vertices.

Bind takes a press on each bone, in the viewport or the tree, and the bones stand lit. A second press on Bind, Space or
Escape binds them all as one step. With bones as the selection, Bind takes a press on the attachment. The first bones of
an attachment get their weights from Auto.

- Remove takes the selected bones out. With no bone left, the attachment follows the bone of its `slot`.
- Auto gives new weights by the distance to each bone. Smooth brings the weights of close vertices nearer to each other.
  With vertices in the selection, the two change those alone.
- Prune shows the sliders Bones and Threshold, and the count of the weights that go. The list shows the weights that
  they give, and OK puts them in the text.
- Weld with All or `Overlapping` takes a press on another attachment, and that one gives its weights.
- Swap exchanges the weights of two selected bones. Update binds the bones again at their present pose.

New, Reset, Generate and Trace of Edit Mesh give a mesh other vertices. The mesh keeps its bones, and Auto gives the new
vertices their weights.

Weights in the toolbar, or G, is the Weights tool, and it opens the pane. The bones of the list have their colors in the
viewport. Pies draws a disc at each vertex with a slice for the weight of each bone, larger for a selected vertex.
Overlay fills the mesh with the colors of the bones by their weights. With Selected on, the discs are at the selected
vertices and at those with a weight on a selected bone. The overlay then shows each other bone in black.

With another tool on, a press on one of the three checks takes the Weights tool. The slider Influence limit is the most bones that a vertex can have with no problem. The disc of a vertex with more
bones has a red ring. Prune takes the smallest weights out.

A press with the tool selects a vertex or a bone of the list, and Ctrl adds it. A press on an edge with Shift selects the
edge loop. A press in empty space, Space or Escape takes the vertices out of the selection, and Ctrl+A selects each
vertex. A drag changes the weights of the selected
bones, and the writes of one drag undo as one step:

- Direct adds to the weights of the selected vertices as the pointer goes up, and takes from them as it goes down. With
  no selected vertex, the drag draws a box. While Shift is down, the drag changes the weights more slowly. The slider
  Weight sets the weight, and while a drag changes the weights it shows the greatest one.
- Add, Remove and Replace are brushes. They work on the selected vertices, or on each vertex where none is in the
  selection. Strength is the most weight that the brush gives, and Size is its radius. Feather is the share of the size
  where the strength goes down to 0. Alt gives Remove for Add, and Add for Remove, and the pane shows that mode.

Ctrl+C copies the weights of the selected vertices, and Ctrl+V pastes them on as many selected vertices. With no
selected vertex, Ctrl+C copies the selected bones of the list, and Ctrl+V binds them to the attachment. The tool keeps
its selection while another tool is on. Where no attachment with weights is the selection, the tool selects its own again.

Mesh Tools in the menu Window opens and closes the floating Mesh Tools pane. With Soft selection on, a change of the
selected vertices takes the vertices near them along. It works for a mesh, a path, a `boundingbox` and a clip, with
Rotate, Translate and Scale, and with each mode of the Weights tool. A near vertex stands between cyan and dark blue by
its share of the change.

- Size is the radius round each selected vertex. A drag of the slider shows it as a ring in the viewport.
- Feather is the part of the size, from the edge in, where the share goes down to 0. At 0 each vertex inside the size
  takes the whole change.
- With Hull vertices off, the vertices of the hull of a mesh stay. The inner vertices then move and the shape does not.

Ctrl and Alt with a press take a vertex out of the soft selection, and the next such press gives it back. A box with
Ctrl and Alt takes each vertex in it out. The next selection starts with none of them out.

Animations and Skins in the menu Window open and close two floating panes with the names of the skeleton. The buttons
of the title are New, Duplicate and Delete. A press on a name makes that animation or that skin the active one, and a
double press opens Rename. A right press selects the name in the tree, and the active one stays.

The pin beside a skin keeps the skin on show with the active skin. The pinned skins stand in a list at the foot of the
Skins pane. Where two of them have an attachment for the same `slot` and name, the active skin wins, and then the top
one of the list. A drag of a name changes the order.

Playback in the menu Window opens and closes the floating Playback pane.

- Timeline FPS is the `fps` of the text. Each key stays on its frame, and so each time in the text changes with it.
- Speed is the speed of the play in percent, from 1 to 200. The text does not have it.
- With Stepped on, each key holds up to the next one.
- With Interpolated on, a play shows the poses between the frames. With it off, a play shows the frames alone.

Slot Color in the menu Window opens and closes the floating Slot Color pane. It has the color of the selected slots, and
a selected attachment stands for its `slot`. A change of the color leaves the alpha of each `slot` as it is, and a change
of the alpha leaves its color. A radio button puts its number on the bar at the right. The area then shows the two other
numbers, and for the brightness it is a wheel.

A slider of a floating pane has its number in a box. A press on the number opens it with the number selected. Enter or
Tab puts the typed number into the slider, and Escape closes the box. `+`, `*` or `/` before a number changes the number
that the slider has. Up and Down step it by 1, and by a tenth with Shift.

`Ghosting` in the menu Window opens and closes the floating `Ghosting` pane. A ghost is the pose of the active animation at
another frame. Ghosts show in animate mode, and the text does not have them. A change that no key holds has no ghost.

- Frames shows a ghost at each Frame step, up to Before frames before the frame on show and After frames after it.
  Current shows the ghost of the frame on show, in the color of Before.
- Keys shows a ghost at each frame that has a key in the Dopesheet.
- Motion Vectors draws a line from each vertex of an image to its place at another frame. A line shorter than Threshold
  does not show.
- The left color is for the frames before, and the right color is for the frames after.
- Images shows a ghost in the tint of its color, and Solid in the color alone.
- Silhouette draws the edge of the whole ghost, and Xray draws the edge of each image.
- With Anchor on, the steps of Frames count from the frame 0.
- With On top on, the ghosts draw over the skeleton.
- With Loop on, and Repeat on, the ghosts go past the ends of the animation.
- X offset and Y offset move a ghost by that many pixels for each frame of its distance.
- The number of each slider can have a fraction. A smaller Frame step draws more ghosts, and takes more time.
- The button with a bone shows the ghosts of the slots of the selected bones alone. Lock keeps those bones, and Refresh
  takes the bones that are the selection now.

Metrics in the menu Window opens and closes the floating Metrics pane. Its numbers tell how the skeleton can perform in a
game. With an attachment as the selection, the first of two numbers is for the selected attachments.

- Bone transforms counts the matrices of the bones that one pose works out. A bone that a constraint moves counts again.
- Total counts the attachments of each skin, and Visible those on show.
- Vertex transforms counts a vertex once for each of its bones.
- Area is the sum of the triangles on show, in square pixels.
- `Clipping polygons` counts the convex polygons of the clips on show, and Clipped triangles the triangles that they cut.
- Timelines, Keys, Bezier curves and Deform vertices are those of the active animation, and show in animate mode.

Outline in the menu Window opens and closes the floating Outline pane. It shows the pose of the viewport with no bones
and no selection. The wheel zooms it round the pointer, and a drag with the right button pans it. Its slider zooms it
too. One of its buttons puts the zoom at 100%, and the other fits the skeleton. With its check off, it shows no ghosts.

A click in the Outline pane puts that place at the middle of the viewport. An orange rectangle then shows for a moment
what the viewport shows.

The panel of the zoom in the viewport has the same two buttons. Their keys are `Ctrl+F` and `Ctrl+Shift+F`.

While `J` is down, a drag with the left button pans the viewport, and while `U` is down it zooms. A drag with the right
button and `Ctrl` zooms too. Up zooms in, and down zooms out. The same drags pan and zoom the Outline pane.

Timeline in the menu Window opens and closes the floating Timeline pane. It has the controls of the playback, and the
ruler of the Dopesheet. The wheel over the ruler zooms, and so does the slider. A drag with the right button pans. The
button beside the slider shows every key.

The Dopesheet, the Graph and the Timeline pane each have a ruler. A press on it puts the frame on show there, and a drag
scrubs. With Repeat on, a scrub past the last frame goes on from the first one. With Repeat off, or where the scrub
begins past the last frame, it goes past the end of the animation. A key put there makes the animation longer. While
Shift is down, the place on show can stand between two frames, and a key goes there too.

An orange diamond on a ruler marks a
frame with a key, and an orange line marks the last key. While a play shows a pose between two frames, the line of the
frame on show stands between them.

A press on a floating pane puts it over the other panes, and a drag of its title moves it.

Ctrl+C copies the selected keys, each with its statement and its curve. Ctrl+X copies them, then deletes them.
Ctrl+V pastes the keys at the frame on show, and each keeps its time from the first of them. A key of the same
timeline at that time goes, and the pasted keys become the selection. A pasted key keeps its curve. Where the first
key at its time has another curve, the pasted key takes a curve of its own.

The wheel over the ruler of the Dopesheet zooms its frames round the pointer. The view shows 2 frames at least. At most
it shows 100 frames, or two times each frame of a longer animation. The wheel over the rows scrolls them. A right drag pans the frames left and
right and the rows up and down, as Spine pans them. Alt with a right drag to the right zooms in, and to the left it
zooms out.

Current in the bar is lit while it is on. While it is on, the frames
follow the frame on show in a playback. Where that frame leaves the view, it goes to its left edge.

The frame field in the bar of the Dopesheet shows the frame on show. A press opens it with its number selected. A
digit goes over the selection, or after the digits, and Backspace erases. Enter or Tab shows the typed frame, and
Escape closes the field. A number with a fraction, such as 15.01, shows the place between two frames.

Loop Start and End in the bar set the ends of the loop range to the frame on show. Each is lit while it holds its end,
and a second press clears it. The box after each shows its end, and takes a typed end as the frame field does. An
empty box clears its end. While the range has both ends and Repeat is on, a playback goes round inside the range. The range
is not part of the text, and a change of the active animation clears it.

Copy, Cut, Delete and Paste in the strip at the foot of the Dopesheet do as Ctrl+C, Ctrl+X, Delete and Ctrl+V do. A paste puts a
key of the transform of a bone onto the bone of the selection, as Spine does. It puts a key of the attachment or the
color of a `slot` onto the `slot` of the selection. A deform key goes onto the attachment of the selection, and so does
a sequence key. Each other key stays on its own record, and so does a key where the selection is of another kind.

Keys of one bone go onto each selected bone. Keys of several bones go onto the selected bones in the order of the
skeleton, those of the first bone onto the first one. Where each selected bone gave keys itself, each key goes back onto
its own bone. The keys of slots and of attachments go the same way.

A key that its new place cannot take stays out, and the toast counts the keys that went in. An attachment takes a deform
key where it has a vertex for each offset, and a sequence key where it has a `sequence`. A bone with X and Y of a
transform apart takes no key that has them as one, and the other way round.

An edit of the text from outside the editor, such as an undo, keeps the selection on its keys. A key keeps its
selection where its record, its timeline and its frame stay. Where the edit keeps the count of keys, a selected key
that moved keeps the line of its statement.

A key goes into the body of the active animation at the time of the frame on show (`dopesheet.h`). A turn, a place and
a shear key their difference from the setup pose, and a scale keys its share of the setup scale. Translate, scale and
shear key x and y together. A key of the same timeline of the bone at that frame gives its place, its time and its
curve to the new key. Else the new key joins the keys of its time, or comes under a new `time`.

A drag of a bone in the setup pose moves it by the tool (`edit.h`). Rotate and Shear follow the turn of the pointer
round the origin of the bone. Translate follows the move of the pointer, and Scale follows the stretch of the pointer
along the axes of the bone. The statement of the bone takes the new values. A key that it gives keeps its place, and a key that it
leaves out goes at its end. The writes of one drag undo as one step.

View, Float with the word `work` moves the skeleton editor into a window of its own, and the main window shows the text.
With the word `preview` it moves the preview into a window of its own, and the text keeps the width of the main window.
The floated window names the tab on display in its title row. Each press, drag, key and typed text in it goes to the
editor or to the preview. A key that the editor passes goes to the text. The same command, or the close mark, puts
it back in the main window.

## The export

`Export` in the menu File, or Ctrl+E, opens the Export dialog of a skeleton. Ctrl+Shift+E runs the last export again.
The formats stand at the left under Data, Image and Video. The settings of the format stand at the right, and each
format keeps its own.

| Format | Output |
|---|---|
| `JSON`, `Binary` | the data of Spine, in the output folder |
| `GIF`, `APNG` | an animated image |
| `PNG`, `JPEG` | an image for each frame |
| `PSD` | one file with a layer for each frame, or a file for each frame |
| `AVI`, `MOV` | a video, with the sounds of its event keys |

A press on a check turns it, and a press on a choice takes its next word. A number has a field, which also takes `+`,
`-`, `*` or `/` before a number. The slider beside the field goes over the usual range, and the field takes a number
past its end. Defaults puts the settings of the format back and keeps the output.

Save writes the settings as a file `<name>.export.json` with the members of Spine, and Load reads such a file. A file of
Spine loads here, and a file from here loads in Spine.

**Data.** The output folder starts as the folder `export` beside the skeleton. The file has the name of the skeleton
and the extension. These are the settings:

- Format is the JSON itself, JavaScript, or Minimal with no quotes where none are necessary.
- Version is the version of Spine that reads the file, from 4.2 down to 3.5. Warnings shows each thing of the skeleton
  that this version does not hold, with its line.
- Nonessential data has the values that only the editor of Spine reads. Animation clean up takes out the keys that
  change nothing, and the text of the skeleton stays as it is.
- Export all also takes the animations, the skins and the attachments with `export false`.
- Pack makes a texture atlas beside the data. Pack source is the images that the attachments show, or each image of the
  folder of `images`. Pack target is one atlas with the name of the file, or an atlas for each skeleton.

Spine has no inline shapes. With Pack, a region of inline shapes goes out as an image with one pixel for each unit.
With no Pack, such a region is a refusal.

**Images and video.** Export type is the frames of animations, or the current pose. Animations and Skins are the current
one, all of them, or a single one from the list under its field. With all skins, None adds the skeleton with no skin.
Output type makes one file, a file for each animation
or a file for each frame. An output of more files is the start of each path, and the names of the skin, the animation
and the frame follow it.

- Animation repeat plays each animation more than one time. Pause after holds its last frame for some seconds.
- Render draws the bones, the images and the other attachments. Others are the attachments `path`, `clipping`,
  `boundingbox` and `point`.
- Smoothing takes the images from the nearest pixel at 0 to bicubic at 11. Multisample AA smooths the edges.
- Crop exports a box of the world. Maximum bounds gives each file the box of all of them.
- Size is a scale in percent, or a box that the image fits. Enlarge lets a small image grow to the box, and Pad fills
  the image to the whole box.
- Range takes the frames from its start to its end, and -1 is no end. Warm Up plays the animation some times before the
  first frame, and thus the physics comes to its motion.
- Background is transparent or a color. A GIF has a pixel that is clear or full, and Matte is the color under its
  translucent pixels.
- FPS is the frames of a second. Include last frame adds the frame at the end of the animation. Forever repeats the
  animated image with no end.
- Pack puts the frames of a PNG export into a texture atlas.

Preview opens a panel with a frame of the export, its size, and about the bytes of all the files. The slider and the
arrows pick the frame. With Crop, the box has orange corners, and a drag moves the box or its corner.

### The texture packer

Texture Packer in the menu File packs a folder of images into the pages of an atlas. Its Settings are those of the
`pack.json` of Spine. A `pack.json` in a folder of images changes the settings for that folder. Images from a mesh of
the skeleton keep their hull with Polygons, and Grid puts them into cells of one size. An image whose name ends in
`.9.png` keeps its splits and its pads.

Texture Unpacker writes each image of an atlas into a folder. Unpremultiply alpha takes the alpha out of the colors.

### The words of the command line

| Word | Work |
|---|---|
| `r2d export <skeleton> <folder> json` | the JSON. `binary`, `json+pack` and `binary+pack` are the other kinds |
| `r2d export <skeleton> <folder> <settings>` | the export of a settings file |
| `r2d export <settings>` | the same, with `input` and `output` from the settings |
| `r2d pack <images> <folder> <name>` | an atlas of a folder of images. A settings file can stand for the name |
| `r2d unpack <atlas> <folder>` | the images of an atlas |

A folder of skeletons in place of the skeleton exports each of them. `--clean` turns on Animation clean up. `--project
<skeleton>` gives the pack the hulls of the meshes of that skeleton.

## The answers

| Answer | Reason |
|---|---|
| `REDDO2D_READ` | the file reads whole |
| `REDDO2D_NO_CELL` | the pool has no cell |
| `REDDO2D_TOO_LARGE` | the file passes 64 MiB |
| `REDDO2D_NOT_TEXT` | the file holds a 0 byte |
| `REDDO2D_NO_HEAD` | a statement comes before `skeleton`, a key before `time`, or a shape before its attachment |
| `REDDO2D_UNKNOWN` | a statement, a key, a word or a timeline has no meaning here |
| `REDDO2D_WORD_COUNT` | a statement or a key has too many or too few words |
| `REDDO2D_NUMBER` | a word is not a number, a truth or a color |
| `REDDO2D_RANGE` | a number is past its range, or a time comes before the time before it |
| `REDDO2D_TEXT_LONG` | a line, a name or a chain passes its bound |
| `REDDO2D_TWICE` | a name, or an attachment of a `slot` in a skin, comes twice |
| `REDDO2D_NAME_UNKNOWN` | a chain or a name names nothing, or a bone comes before its parent |
| `REDDO2D_BLOCK` | a block stays open, or `end` comes at the top |
| `REDDO2D_BUDGET` | a result passes its budget |
| `REDDO2D_TABLE_FULL` | the records of a table pass its bound |
| `REDDO2D_MARKUP` | markup does not close, or an end tag names another element |
| `REDDO2D_UNWRITTEN` | a file does not write |
| `REDDO2D_UNREAD` | a file does not read |
