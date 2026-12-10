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
| `step ltr`, `step rtl` or `step ttb` | the step of the cursor, `ltr` where absent |

A design unit is one em-th of the height of a cell. The y axis goes down from the top of the cell. A cell of width 1
is half an em across, and a cell of width 2 is one em across.

## The facts of characters

Each fact statement gives a value to one or more ranges. Two ranges of one fact must not overlap.

| Statement | Meaning |
|---|---|
| `width 1 <ranges>` or `width 2 <ranges>` | the cells of the grid that a character takes, 1 where absent |
| `class <class> <ranges>` | the class of the Unicode Bidirectional Algorithm, `L` where absent |
| `cluster mark <ranges>` | a mark that joins the cell before it |
| `cluster joiner <ranges>` | a joiner that joins the cell after it to the cell before it |
| `cluster hangul` | Hangul jamo compose into syllables |
| `join right <ranges>` | a letter that joins on its right side alone |
| `join dual <ranges>` | a letter that joins on both sides |
| `join transparent <ranges>` | a mark that the join passes over |

The classes are the 23 names of the Unicode Bidirectional Algorithm: `AL`, `AN`, `B`, `BN`, `CS`, `EN`, `ES`, `ET`,
`FSI`, `L`, `LRE`, `LRI`, `LRO`, `NSM`, `ON`, `PDF`, `PDI`, `R`, `RLE`, `RLI`, `RLO`, `S` and `WS`.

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
| `use <glyph> <dx> <dy>` | the strokes of a glyph before this one, moved |
| `use <glyph> <dx> <dy> <scale>` | the same, at a scale in percent from 1 to 1000 |
| `order <pieces>` | the order of the strokes as the base teaches it |

A stroke can end with two options. `w <width>` gives the pen one width, and `w <from> <to>` gives a width at the
start and a width at the end. `tip stop`, `tip hook` or `tip sweep` gives the end of the stroke. A stop ends round, a
hook turns back to the right side, and a sweep goes down to a point.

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
| `step ltr`, `step rtl` or `step ttb` | the step of the cursor in this locale |
| `order <glyph> <pieces>` | the order of a glyph of the base in this locale |
| `form <glyph>` ... `end` | the strokes of a glyph of the base in this locale |

A layer replaces only what the base has. A form or an order that names no glyph of the base refuses the file. A form
holds strokes, components and an order, as a glyph block does.

```
layer ja-JP source "the ministry's guide"
step ttb
order ten 2 1
form i
line 250 400 250 800
end
end
```

## The bake

A bake (`font_bake.c`) takes the program, a height in pixels, a locale tag, the pen in percent of its width and a
budget of bytes. An empty tag, or a tag that no layer has, bakes the base. The sheet holds one record and one cell
for each glyph with a character.

The record holds the character, its width, its class, its join class, its place in a cluster and its order array. The
cell holds a byte of coverage for each pixel, two columns wide. The kern pairs go after the records in pixels. A sheet
past its budget refuses the bake before it takes a cell.

## The answers

| Answer | Reason |
|---|---|
| `FONT_READ` | the file reads whole, or the bake is done |
| `FONT_NO_CELL` | the pool has no cell for the tables |
| `FONT_TOO_LARGE` | the file passes 64 MiB |
| `FONT_NOT_TEXT` | the file holds a 0 byte |
| `FONT_NO_HEAD` | a statement comes before `font` |
| `FONT_UNKNOWN` | a statement, a class, a tip or a step has no meaning here |
| `FONT_WORDS` | a statement has too many or too few words |
| `FONT_NUMBER` | a word is not a number or a character |
| `FONT_RANGE` | a number is past its range |
| `FONT_TEXT_LONG` | a line, a name, a tag or a source passes its bound |
| `FONT_TWICE` | a name, a character, a tag, a kern pair or a range comes twice |
| `FONT_NAME_UNKNOWN` | a component, a rule or a form names no glyph |
| `FONT_LATER` | a component comes after the glyph that uses it |
| `FONT_DEEP` | the components pass their depth |
| `FONT_STROKES_MANY` | a glyph passes 64 strokes |
| `FONT_ORDER` | an order array is not a permutation of the strokes |
| `FONT_LAYER_ONLY` | a layer names a glyph that the base does not have |
| `FONT_BLOCK` | a block stays open, or `end` comes at the top |
| `FONT_BUDGET` | the sheet passes its budget |
| `FONT_PIXELS` | the height passes its bounds |
