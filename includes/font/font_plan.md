# Font plan

**Objective**: every written language in orior through one file per language. The editor reads UTF-8 and places
glyph cells on a two-dimensional grid. It holds no rule of any language. All typography lives in the font file. Thus
any locality can adopt orior without a change to its code.

## 1. The font file is a program

The font file is the minimum description of a written language: core curves and the invariants of its rules. Its
length is a two-part code:

- **the model**: the rules of the language. Stroke direction, and the build of a character from its components.
  The join forms, cursor steps, the categories of characters and the kern of each pair.
- **the data given the model**: what the rules do not produce. The exceptions, the entries of single characters,
  and the locale layers.

A rule stays only where it makes the whole file shorter. A rule that covers many characters, such as 辶 last or an
enclosure such as 囗 closed last, is cheaper than its entries. A single case is an entry.

Kolmogorov complexity is not computable. Minimum description length is computable within a fixed model class. Here
the model class is the instruction set of the font program: its curve primitives, its composition, its transforms and
its rule forms. The instruction set is the main design decision, and the format document specifies it.

orior's interpreter of the font program is the fixed machine. Its size is the constant of the invariance theorem, and
it stays small. Every language lives in data, and the binary does not grow with the languages.

## 2. Glyphs as pen strokes

A glyph is a set of strokes. Each stroke is a center path from its start to its end, with a pen width along it, and
with its intermediates. A stroke is a core curve primitive with its parameters. For CJK the base primitives are the
eight strokes of 永 (永字八法).

The pen width at the end of a stroke records its end: a stop, a hook or a sweep (tome, hane, harai).

One stroke set gives both the full glyph and its playback. The full glyph is every stroke swept to its end. Playback
is the same sweep over time.

The font holds the order of the strokes in order arrays. Each order array is a permutation of the glyph's strokes. A
stroke is the smallest pen-down piece that any taught order of the glyph uses. A locale whose taught order joins
two pieces into one stroke marks the join in its order array.

## 3. Locale layers

The base holds what every locale agrees on. No locale is the base and the others its departures. Each locale layer
is a peer, and holds only its own differences.

The layers carry the IETF BCP 47 tags, as each region lists itself in Latin, so that a reader finds them:

| tag | region |
|---|---|
| `zh-CN` | mainland China |
| `zh-TW` | Taiwan |
| `zh-HK` | Hong Kong |
| `ja-JP` | Japan |
| `ko-KR` | Korea, for hanja |

A tag can carry the script where it must be exact, as `zh-Hant-HK`.

The differences between the CJK locales are in a few anchor characters. Each difference traces to a published
standard or a teacher, and each layer entry records its source:

- `ja-JP`: 筆順指導の手びき, of the Japanese ministry of education.
- `zh-TW`: 常用國字標準字體筆順手冊, of the Taiwan ministry of education.
- `zh-CN`: 现代汉语通用字笔顺规范.
- `zh-HK`: 香港小學學習字詞表, of the Hong Kong Education Bureau.

A layer entry can replace a character's order, its direction, and its strokes. Han unification gives one code point
more than one form, as 骨 and 直 show, and the form is a different stroke set.

An anchor that is also a component holds its order in the component. Every character that contains the component
follows it with no entry of its own.

A school, a teacher or a reader writes a layer as a file in a folder. Then orior reads it as it reads code pages and the
system's fonts.

## 4. Typography in the font

The editor is a grid of glyph cells. The font gives every fact of the layout:

- **cell width**: one cell or two, as CJK takes two.
- **direction and cursor step**: the way the cursor moves after each cell, to one of its 8 neighbors on the grid.
  Vertical Japanese is a step down a column, with the columns right to left. Arabic and Hebrew step left.
- **clusters**: the runs of code points that fill one cell. A base letter and the marks that combine with it, and
  Hangul jamo into a syllable. Emoji with the zero width joiner between them, and Devanagari conjuncts. The cursor
  steps by cell.
- **kern**: the space between two neighbor glyphs, by the pair.
- **join forms**: the form of an Arabic letter at the start, the middle or the end of a word, from the cells at each
  side.
- **categories**: the font names categories of characters as dot chains, such as `mark.above`. A category gives its
  width, its step, the neighbors it joins and the neighbor a mark draws onto. A run of digits in a font that steps
  left takes a category that steps right. The font holds no algorithm of directions.
- **strokes and order**: the pen paths, their widths and their order arrays, with the locale layers.

The TrueType reader in `font.h` reads `cmap` and `glyf`. TrueType does not hold stroke paths, stroke order or a cell
grid. The font file is orior's own format. A type designer writes a font in it, or a tool converts a font into it.

## 5. Memory: the program, the sheet and the glyph cache

The read counts the statements of each kind, takes one cell for the program sized once, and fills it. This is the
order of MMgr: count, take, fill. The program stays resident while the window uses its face, as the file of a
TrueType face does.

The window already has a glyph cache with a ring of masks (`includes/window/glyphs.c`), and the font adds no second
one. The window draws a glyph from the program when its text first needs it, and the cache keeps the mask. A size or
a zoom draws again into the same cache. The ring has a fixed size, and a CJK font costs no more of it than the
glyphs on the screen.

The rules that run on each key bake into fixed tables, the sheet:

- a fixed record for each glyph: the facts of its category and its order array.
- the kern pairs in pixels, sorted once at a known count, with a binary search to find a pair.

orior knows the cost of the sheet before the bake. Thus orior refuses a sheet that does not fit the budget, and gives
the reason.

## 6. The prism

The font program is the single source. Each bake projects it through a set of parameters onto a sheet:

- **size**: the pixel size of a cell.
- **locale**: the layer, which gives the forms, the orders and the default direction.
- **pen**: weight and width. Bold and light come from the same strokes.
- **display**: the pixel density, and the color scheme.
- **time**: stroke playback is the projection with each stroke swept part way, frame by frame.

A sheet and a frame are disposable. The same file and the same parameters give the same sheet and the same frame.
Thus a test compares a frame with the frame that it must equal.

## 7. Input in the font

orior supports chords. Many input methods are a key or a run of keys to a character:

- **Hangul**: each key is a jamo, and the font's cluster rules compose the syllable.
- **Cangjie and Wubi**: shape codes, the components of a character in their order. The font program has the
  components in order, and gives the codes.
- **Zhuyin and kana**: a small fixed table of keys to signs.
- **phonetic input**, pinyin and kana to kanji: one sound matches many characters. A candidate list opens at the
  cell of the cursor, the most probable first. Space or 1 takes the first, and a number takes that one. The arrows
  and the page keys move in the list, and Enter commits the raw letters. The text in composition shows underlined at the
  cursor. Japanese conversion splits a sentence into phrases, and the arrows move between them.

The build of the font sorts the phonetic dictionary once. A binary search finds a sound in its file, and the
dictionary does not stay resident.

The font program sends what to show and what to commit to the editor as macros through the comms layer:

- the text in composition, underlined and not committed.
- a candidate list at the cell of the cursor.
- the selection moved in the list.
- text committed in the place of the composition.
- cancel.

The macros must go through the comms layer before this step can start.

## 8. Capability security

A font is a program from somebody else. It goes through the same model as the plugins:

- the comms layer (`ui/cli/src/comms/comms.h`): a part registers and gets a key. The key names the channels that the
  part listens on and sends on. The layer refuses and counts a message on a channel that the key does not name. A
  part grants the parts it starts only channels of its own.
- the script plugins (`ui/cli/src/scripts/scripts.h`): `plugin.json` declares rights, the reader answers each right,
  and the answer stays in `plugin_state/<id>.rights.json`. An overseer holds a host to its declared resources.

The font declares:

- the channels it sends on: the text-entry macros of section 7 alone, under one channel prefix. Never `command`.
- what it reads: its own file and its dictionary.
- no writes, no reaches, no secrets, no starts.
- its resources: the program's cell and the sheet of records. orior knows the size of each before it takes it.

orior is the broker. Before it loads the ruleset it checks:

- that the declaration asks only for what a font can have.
- that the sheet fits the budget.
- that the program is total and stays inside its bounds. Every program ends, and every table has a fixed bound. A
  text past its bound is a refusal with a reason.
- that each rule's invariant holds over every glyph that it covers, as `validate` checks a tool plugin.
- that each order array is a permutation of the glyph's strokes, and that each cluster maps to a cell.
- that each cursor step stays on the grid, and that each locale layer replaces only entries that the base has.

A check that fails refuses the font with its reason, and no part of it loads. A loaded font is a registered part
whose key names only its granted channels. The layer refuses and counts any other macro, and the comms view shows it.

## 9. Localization

Every internal command maps to an id, with English as the fallback. The messages are in `ui/cli/messages/en.json` by
id, and `commands.json` labels each command by id. A file of a locale, as `zh-CN`, replaces the texts, and English
fills each id that it leaves out.

The font gives the glyphs and the typography, and the locale's message file gives the words. With both, somebody in
China can put the whole program in the mother tongue of their children with no change to the code.

The window's fonts have no CJK glyphs, and CJK text shows as boxes. A CJK font in this format comes before a CJK
locale can show.

## 10. Stroke order for learning

Stroke playback teaches children to write in their mother tongue. It is a later feature. It reads the strokes and
the order arrays from the file only when a reader asks for playback, and costs nothing while somebody types.

## 11. The format document

The format document specifies the font program. A teacher or a type designer can then write a font, and need not
read orior's code. The document gives:

- the instruction set, the cells, the clusters and the steps.
- the kern pairs, the join forms and the categories.
- the strokes, the order arrays, and the locale layers with their tags.
- the declaration, its rights, and the checks.

## 12. Sources of stroke data

KanjiVG (Japanese, CC BY-SA 3.0) and Make Me a Hanzi (Chinese, Arphic Public License) record stroke paths and orders.
Both are share-alike licenses, in conflict with orior's commercial license. Thus orior records its own stroke
data, or drafts it from the published standards of section 3.

## 13. Order of the work

1. The instruction set of the font program, and the format document.
2. The interpreter: total and bounded. It refuses with a reason.
3. The bake: the sheet of glyph records and the kern table. Then the frames of stroke playback.
4. The editor's grid: the program as the pen face of the glyph cache. Then the grid reads the sheet's records and
   kerns.
5. A Latin font in the format, then a CJK font with the four locale layers.
6. The font as a plugin: its declaration, the broker's checks, and its key on the comms layer.
7. The macros on the comms layer. Then input in the font: chords, Hangul, shape codes, the phonetic tables and the
   candidate list.
8. The locale message files.
9. Stroke playback to teach the strokes.
