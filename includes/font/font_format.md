# The font program

A font program is a text file in UTF-8 with the extension `.pen`. It holds one statement on each line. The read
(`font_program.c`) checks each statement and refuses the whole file at the first fault. A refusal gives a reason and
the number of the line. No part of a refused file stays.

## Lines and words

The read splits a line into words at spaces and tabs. A word in double quotes holds its spaces, and the quotes do
not belong to the word. A line with no words, and a line whose first word begins with `;`, hold no statement.

A number is decimal, with `-` before it where it is below 0. A character is `U+` and its hex digits, from `U+1` to
`U+10FFFF`. A range of characters is two characters with `..` between them, such as `U+4E00..U+9FFF`. The first
character of a range is not past the last.

## The bounds

| Bound | Value |
|---|---|
| bytes of a file | 64 MiB |
| bytes of a line | 1023 |
| words of a statement | 24 |
| bytes of a name | 31 |
| bytes of a locale tag | 15 |
| bytes of a source | 127 |
| strokes of one glyph, with its components | 64 |
| depth of components inside components | 8 |
| edges of the outline of one stroke | 32 |
| em, in design units | 16 to 4096 |
| height of a bake, in pixels | 4 to 256 |

A text past its bound and a number past its range each refuse the file.

## The head

The first statement is `font` and the name of the font. The other statements of the head can come in any order, at
the top, outside each block.

| Statement | Meaning |
|---|---|
| `font <name>` | the name of the font, once |
| `em <units>` | the height of a cell in design units, 1000 where absent |
| `baseline <units>` | the baseline from the top of the cell, 800 where absent, not past the em |
| `pen <units>` | the width of the pen where a stroke gives none, 80 where absent |
| `step <cell> <line>` | the neighbor that the cursor steps to from cell to cell, and from line to line, `e s` where absent |
| `compose hangul` | Hangul jamo compose into syllables |

A design unit is one em-th of the height of a cell. The y axis goes down from the top of the cell. A cell of width 1
is half an em across, and a cell of width 2 is one em across.

## The grid and its directions

The editor is a grid of glyph cells. Each cell has 8 neighbors, and a direction names one of them: `n`, `ne`, `e`,
`se`, `s`, `sw`, `w` and `nw`, from the cell above and on clockwise. A step, a join and the cell of a mark each name a
neighbor.

The step of the head gives two directions. The first is the step from cell to cell, and the second is the step from
line to line. The two must not lie on one axis. `step e s` writes Latin, `step w s` writes Hebrew, and `step s w`
writes vertical Japanese.

The editor lays a line by the steps of its characters. The line goes east or west, the way of its first character's
step. A run of characters whose steps go against the line takes its cells in the line's order. Inside those cells
its characters go the way of their own steps. A step to `n` or `s` has no part east or west, and goes the way of
the character before it. A line that goes west puts its first character at its right.

A table lays its fields on the grid's columns, and its lines go east.

## Categories

A category block begins with `category`, a dot chain and the ranges of its characters, and ends with `end`. A dot
chain is links of lowercase letters, digits and `-`, with a dot between two links, such as `mark.above`. Two
categories must not share a chain, and two ranges must not overlap.

```
category mark U+0300..U+0302
onto w
end
category mark.above U+0303..U+036F
end
```

A category block holds the facts of its characters.

| Statement | Meaning |
|---|---|
| `width 1` or `width 2` | the cells of the grid that a character takes |
| `step <direction>` | the step from this character to the next, in place of the font's |
| `joins <directions>` | the neighbors that the glyph joins |
| `onto <direction>` | a mark that takes no cell, and draws onto the cell of that neighbor |

A category takes each fact that it leaves out from the category of its chain before the last dot, then before the dot
before that. In the block above, `mark.above` takes `onto w` from `mark`. A link of the chain that names no category passes to the
next. A fact that no category of the chain gives has its default. The defaults are width 1, the step of the font, no
joins and a cell of its own. A character in no category takes the same defaults.

A run of digits in a font that steps `w` gives its digits a category with `step e`.

## Pairs, forms and rules

| Statement | Meaning |
|---|---|
| `kern <left> <right> <units>` | the move of the right character toward the left one, once for each pair |
| `forms <letter> <isolated> <final> <initial> <medial>` | the four forms of a letter that joins, `-` for none |
| `rule last <glyph>` | the strokes of a component come last in each glyph that uses it |

Each character of a `forms` statement names a glyph of the base.

## Glyphs

A glyph block begins with `glyph`, its name and its character, and ends with `end`. A glyph with no character is a
component alone. Two glyphs must not share a name or a character.

```
glyph ten U+5341
line 100 450 900 450
line 500 100 500 900 tip hook
end
```

A glyph block holds its strokes, its components and its order.

| Statement | Meaning |
|---|---|
| `line x0 y0 x1 y1` | a straight stroke |
| `quad x0 y0 cx cy x1 y1` | a stroke along a quadratic curve |
| `cubic x0 y0 cx0 cy0 cx1 cy1 x1 y1` | a stroke along a cubic curve |
| `dot x y` | a dot as wide as the pen |
| `edge line x0 y0 x1 y1` | a straight edge of the outline of the stroke before it |
| `edge quad x0 y0 cx cy x1 y1` | an edge of the outline along a quadratic curve |
| `edge cubic x0 y0 cx0 cy0 cx1 cy1 x1 y1` | an edge of the outline along a cubic curve |
| `use <glyph> <dx> <dy>` | the strokes of a glyph before this one, moved |
| `use <glyph> <dx> <dy> <scale>` | the same, at a scale in percent from 1 to 1000 |
| `use <glyph> <dx> <dy> <across> <down>` | the same, at a scale across and a scale down, each in percent from 1 to 1000 |
| `order <pieces>` | the order of the strokes as the base teaches it |

A stroke can end with two options. `w <width>` gives the pen one width, and `w <from> <to>` gives a width at the
start and a width at the end. `tip stop`, `tip hook` or `tip sweep` gives the end of the stroke. A stop ends round, a
hook turns back to the right side, and a sweep goes down to a point.

A stroke can have an outline: the `edge` statements after it, up to the next stroke. The edges close the exact shape
of the stroke, and the nonzero rule gives its inside. A stroke with an outline draws its outline, and the pen does not
change it. Its path still gives its place in the order, its codes and its length.

```
glyph one U+4E00
line 80 480 920 480
edge line 80 460 860 460
edge line 860 460 900 420
edge line 900 420 960 500
edge line 960 500 80 500
edge line 80 500 80 460
end
```

A component is a glyph that comes earlier in the file. Thus the components make no cycle, and each bake ends. The
strokes of a component come before the strokes of the glyph that follow its `use`.

## Order arrays

An order array numbers the strokes of the glyph from 1, components first where they come first. It names each
stroke once. A piece `2+3` joins stroke 2 and stroke 3 into one stroke of the order. `source` and a text in quotes
after the pieces give where the order comes from.

```
order 2 1 source "a teacher"
```

A glyph with no order array takes the order of the file. The strokes of a component that a `rule last` names then
go after the rest.

## Locale layers

A layer block begins with `layer`, a BCP 47 tag, and an optional `source` with its text. It ends with `end`. Two
layers must not share a tag.

| Statement | Meaning |
|---|---|
| `step <cell> <line>` | the steps of the cursor in this locale |
| `order <glyph> <pieces>` | the order of a glyph of the base in this locale |
| `form <glyph>` ... `end` | the strokes of a glyph of the base in this locale |

A layer replaces only what the base has. A form or an order that names no glyph of the base refuses the file. A form
holds strokes, components and an order, as a glyph block does.

```
layer ja-JP source "the ministry's guide"
step s w
order ten 2 1
form i
line 250 400 250 800
end
end
```

## Inputs

An input block begins with `input`, a name, an optional BCP 47 tag, and an optional `source` with its text. It ends
with `end`. An input turns the keys of a keyboard into the characters of the font (`font_input.c`).

| Statement | Meaning |
|---|---|
| `key <keys> <characters>` | the keys, printable ASCII of 7 bytes at most, give 1 to 4 characters |
| `pair <first> <second> <joined>` | two signs that join into a third, as two Hangul vowels do |
| `compose hangul` | the jamo that the keys give compose into Hangul syllables |
| `dictionary <file>` | the file of candidates of the input, in the folder of the font |

Two keys of one input must not be the same, and two pairs of one input must not share their first and second signs.
The name of a dictionary file holds letters, digits, `.`, `_` and `-`, and does not begin with `.`.

An input works in one of three ways:

- With `compose hangul`, each key gives a jamo, and the jamo compose into a syllable as they come.
- With a dictionary, the keys typed make a code, and the characters of the code are the candidates. Space or a digit
  commits a candidate, and the arrows and the page keys move through the list.
- Else each key gives its characters. A key that begins a longer key waits for the next key, and the longest key wins.

A line of a dictionary holds a code, a tab, and its candidates with a space between each. The lines go in the order
of the bytes of their codes, and a line holds 1023 bytes and 128 candidates at most. The input reads the file by a
binary search, and does not keep it in memory.

```
input pinyin zh-CN source "Unihan 18.0.0"
dictionary pinyin.dict
end
input kana ja-JP
key ka U+304B
key kka U+3063 U+304B
end
```

The tool `utils/font/input_tables` writes the inputs of the CJK font and its dictionaries from Unihan. A dictionary
holds only characters that the font draws. The dictionaries come from the data of Unicode, Inc., under the Unicode
License v3 in `LICENSES/Unicode-3.0.txt`.

## The bake

A bake (`font_bake.c`) takes the program, a height in pixels, a locale tag and a budget of bytes. An empty tag, or a
tag that no layer has, bakes the base. The sheet holds one record for each glyph with a character, and the kern pairs
after the records in pixels. The record holds the character, the facts of its category and its order array. A sheet
past its budget refuses the bake before it takes a cell.

The sheet holds no coverage. The window draws a glyph from the program when its text first needs it, and its glyph
cache keeps the mask.

## Frames

A frame (`font_bake_frame`) draws one glyph at a height in pixels, for a locale and with the pen in percent of its
width. The cell is a byte of coverage for each pixel, one column wide for a width of 1 and two for a width of 2. A
column is half the height, rounded up. The frame draws in a room that the caller gives, and `font_bake_frame_bytes`
gives the size of the room.

A frame draws its glyph as its order array teaches it, for a stroke of the order and a share of that stroke in
thousandths. The strokes before that stroke are whole, and the frame draws no stroke after it. The pen draws the
stroke itself along its path, as far as the share of its length goes. A round end shows where the pen is. A whole
stroke with an outline draws its outline.

Pieces that the order joins go as one stroke, one piece after the other. A frame past the last stroke draws the whole
glyph, and the window draws its text with that frame.

## The pen face of the window

The window puts a chain of programs as its pen faces (`gui_glyphs_pen_put` in `includes/window/glyphs.c`). A
character that no face of the system holds then comes from the first program that holds it. A text in the pen face
takes each character from the first program that holds it. Where no program holds a character, the code face draws
it. The mask of a glyph is its cell, with its top at the baseline and its advance the cell's width.

## The font plugin

A font plugin is a folder that holds `plugin.json` of type `font`. Its code is the file that `main` names, and
`font.pen` where `main` names none. orior checks each font before any part of it loads
(`ui/cli/src/plugins/plugins_font.c`):

- its `plugin.json` declares no right but `reads`.
- its program reads whole.
- its sheet at the largest height fits the budget.

A font that fails a check does not load, and a notice gives its reason. The window loads every font that passes, in
the order of the plugins, at most 8 of them. Each one is a part of the comms layer, with a key that sends on the
channels of text entry alone (`ui/cli/src/comms/entry.h`).

The command `input <name>` turns on the input of that name, from the first loaded font that has it, and `input off`
turns it off. With no word, a notice names the inputs of the loaded fonts. While an input is on, the keys typed into
the editor go to it first. The font sends the composition, the candidates and each commit as the macros of text
entry. The window shows them at the cursor, and a commit goes into the view. A font that comes with orior carries its
dictionaries in the program, and a reader's font reads them from its folder.

The loaded fonts give the width of each character on the grid, in the CLI's view and in the window. The first font
whose category holds a character gives the width of that category. A font that draws the character and puts it in no
category gives width 1. Where no font names the character, its width is 1. Thus a category with no glyphs sets the
width of a range of characters, and the font file sets every width.

## The answers

| Answer | Reason |
|---|---|
| `FONT_READ` | the file reads whole, or the bake is done |
| `FONT_NO_CELL` | the pool has no cell for the tables |
| `FONT_TOO_LARGE` | the file passes 64 MiB |
| `FONT_NOT_TEXT` | the file holds a 0 byte |
| `FONT_NO_HEAD` | a statement comes before `font` |
| `FONT_UNKNOWN` | a statement, a chain, a fact, a tip or a direction has no meaning here |
| `FONT_WORDS` | a statement has too many or too few words |
| `FONT_NUMBER` | a word is not a number or a character |
| `FONT_RANGE` | a number is past its range, or a step lies on one axis |
| `FONT_TEXT_LONG` | a line, a name, a tag, a source, a key or a file passes its bound |
| `FONT_TWICE` | a name, a character, a chain, a fact, a tag, a kern pair, a range, a key or a pair comes twice |
| `FONT_NAME_UNKNOWN` | a component, a rule or a form names no glyph |
| `FONT_LATER` | a component comes after the glyph that uses it |
| `FONT_DEEP` | the components pass their depth |
| `FONT_STROKES_MANY` | a glyph passes 64 strokes, or a stroke passes 32 edges |
| `FONT_ORDER` | an order array is not a permutation of the strokes |
| `FONT_LAYER_ONLY` | a layer names a glyph that the base does not have |
| `FONT_BLOCK` | a block stays open, or `end` comes at the top |
| `FONT_BUDGET` | the sheet passes its budget |
| `FONT_PIXELS` | the height passes its bounds |
| `FONT_EDGE_ALONE` | an edge has no stroke before it in its glyph |
