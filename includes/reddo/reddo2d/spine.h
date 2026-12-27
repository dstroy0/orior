// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine.h: the import of a skeleton of Spine, from its JSON or its binary of the versions 3.5 to 4.3. A version
// after 4.3 reads as 4.3. The import writes the text of a skeleton of reddo2d (skeleton_format.md), and the read of
// that text gives the skeleton. The words of the text are the words of Spine.
//
// Spine puts y up, and a turn above 0 goes counterclockwise. The text puts y down, and a turn above 0 goes clockwise.
// Thus the import changes the sign of each y, each turn and each shear, and the bend of each ik. A value of Spine that
// the format does not hold is a refusal at its line. The import keeps no data of the editor of Spine alone, such as
// the edges of a mesh (spine.c)
#ifndef REDDO2D_SPINE_H
#define REDDO2D_SPINE_H
#include "../../platform/platform.h"
#include "embed_dispatch_layout.h"
#include "import_record.h"
#include "locus_carcerum/locus_carcerum.h"
#include "reddo2d.h"

typedef struct Reddo2dSpineCfg Reddo2dSpineCfg;

// The `length` bytes at `text`, the JSON or the binary of a skeleton of Spine, written onto `text_out` as the text of
// the skeleton `name`. The version at the start of a binary tells it from a JSON. The tables of the import take cells
// of the temporary tier from `owner`, and give them back before the call returns. Each member but the six below is
// necessary. The answer is REDDO2D_READ, or one of these refusals:
// - REDDO2D_MARKUP for a file that does not read as JSON, JavaScript or Minimal (json_minimal.h), and REDDO2D_UNREAD
// for a binary that ends too early.
// - REDDO2D_UNKNOWN for a version before 3.5, and for a key or a word that the format does not hold.
// - REDDO2D_NUMBER for a value that is not a number or a truth, and REDDO2D_NAME_UNKNOWN for a name that names nothing.
// - REDDO2D_TEXT_LONG for a name or a chain past REDDO2D_CHAIN_BYTES, and REDDO2D_TOO_LARGE for a table past its bound.
// - REDDO2D_RANGE for a count or an offset outside its list, and REDDO2D_WORD_COUNT for a mesh with no vertices.
// - REDDO2D_TWICE for a name that two records of one table have.
// - REDDO2D_NO_CELL.
//
// The line of a refusal in the JSON goes into `line_out`, 0 where it names no line and for a binary. A refusal cuts
// `text_out` back to its size at the call, and `parts` too. Where `byte_out` is not EMBED_NULL, it gets the byte of a
// binary where the read stopped, 0 where the refusal names none.
//
// Where `images_out` is not EMBED_NULL, the import puts the `images` of the head into it, REDDO2D_CHAIN_BYTES bytes,
// empty where Spine gives none. A refusal keeps the `images` of a head that reads. Where `late_out` is not EMBED_NULL,
// it gets 1 for a version after 4.3 or of a form that does not read, else 0. Where `parts` is not EMBED_NULL, the
// import puts the image of each attachment on it, one on each line, as the part of its file (png_art.h).
//
// Where `notes_out` is not EMBED_NULL, the import puts its notes on it, one on each line as `<line>: <text>`. A note
// names a thing that the import takes with a change, or a member of the file that it does not know. The line is 0 for a
// binary. A refusal keeps the notes before it.
//
// Where `boxed_out` is not EMBED_NULL, it gets 1 where the head has its place and its size, else 0. A head before
// version 3.8 gives a size and no place. The text then has no `x` and no `y`, and reddo2d_spine_boxed closes it. With
// EMBED_NULL, the place that is not there is 0
unsigned int reddo2d_spine_imported(const Reddo2dSpineCfg *args);
// The box of the setup pose of the skeleton at `text_out`, put at the end of that text as `x`, `y` and `size`. The text
// holds that skeleton alone. A read of a skeleton takes the last line of each of the three. The pose has the default
// skin. Where that skin gives no box, the pose has the first skin that gives one, in the order of the text.
//
// A skeleton with no region and no mesh of a size gets `size 1 1`. So does a box with a side below a half of one
// hundredth, as the head keeps two decimals. The cell comes from `owner` on the temporary tier, and goes back before
// the call returns.
//
// The answer is REDDO2D_READ, REDDO2D_NO_CELL, or a refusal of the read of the skeleton with its line in `line_out`. It
// is REDDO2D_RANGE for a box whose numbers that read does not take. A refusal leaves the text as it is (spine_box.c)
unsigned int reddo2d_spine_boxed(const Reddo2dSpineCfg *args);
// The image `name` of Spine put into `file_out`, REDDO2D_CHAIN_BYTES bytes, as the path of its PNG file in the folder
// of the art, with no `.png`. Where nothing but digits follows the last `_` of the name, that `_` becomes `-`, as the
// digits would else give the index of a frame (png_art.h). The import names each image of an attachment by the part of
// that file, and the cut writes each region into that file.
//
// No name takes its file out of that folder. `%5c` stands for a `\`, and `%3a` for a `:`. `%2e` stands for a dot that
// begins or ends a part of the path, and for a dot after a dot. `%2f` stands for a slash next to an empty part. Thus
// the file of `../a` is `%2e%2e/a`. The answer is REDDO2D_READ, or REDDO2D_TEXT_LONG for a name past
// REDDO2D_CHAIN_BYTES
unsigned int reddo2d_spine_image_named(const Reddo2dSpineCfg *args);
// The atlases of Spine beside the JSON at `path` cut into the folder of the art. That folder is the folder that
// `images` names from the folder of the JSON, as the art of the skeleton reads it (art.h). The cut takes its atlases by
// the first of these rules that fits:
// - the file of the name of the JSON with `.atlas` at its end, each region of it.
// - the one atlas of the folder, each region of it.
// - each atlas of the folder in the order of the names, where `parts` is not EMBED_NULL. The pages with no `pma` go
// first.
//   Each atlas then gives only the images of `parts`, which reddo2d_spine_imported put there.
//
// Where no rule fits, the cut does nothing. A folder with no atlas gives a note on `notes_out`, as a line of the
// import, where that is not EMBED_NULL.
//
// Where `images` is empty and `text_out` is EMBED_NULL, the cut does nothing, as the skeleton then names no art. With a
// `text_out`, an empty `images` is the folder `./images/`. The cut puts the line `images ./images/` at the end of that
// text of the skeleton, where the folder has an image of the atlas. An `images` that begins with a drive names no
// folder that the art reads, and thus it is `./images/` too. A note then names it.
//
// Each region goes into the file that reddo2d_spine_image_named gives its name. The file has the whole size of the
// frame of the region, with the pixels at their offsets in the frame. A region that its page turns 90, 180 or 270
// degrees turns back, and the colors of a page with `pma` lose their alpha.
//
// Each frame of an index goes into the file of the image `<name>_<index>`. The first frame of a name goes into the file
// of the name too. A region with no index goes before a frame of the same file. A region with no size has no pixels,
// and gives a note in place of a file. A key of the atlas that the format does not give has a note for its name. So has
// a format, a filter or a repeat with a word that the format does not give.
//
// Where `record` is not EMBED_NULL, each file goes through it (import_record.h). `record` is a record of the folder of
// the JSON. Thus a file of the last import that no person changed gets its new bytes. One that a person changed stays
// with the new one beside it, and a file that no import wrote stays alone. A record holds no file outside its folder.
// Where `images` leaves that folder, the cut thus takes no record, and a note names it.
//
// With no record, a file that is there stays, as the images of the project of Spine are the art itself. Where
// `written_out` is not EMBED_NULL, it gets the count of the images that the cut put. Where `kept_out` is not
// EMBED_NULL, it gets the count of those whose file stays.
//
// Where the cut takes the images of `parts` alone, a page that gives none of them does not read. The cells come from
// `owner` on the temporary tier, and go back before the call returns (spine_cut_find.c).
//
// The answer is REDDO2D_READ or one of these refusals:
// - a refusal of the read of the atlas or of a page, or of reddo2d_png_written.
// - REDDO2D_RANGE for a region outside its page or its frame.
// - REDDO2D_UNKNOWN for a turn other than 0, 90, 180 or 270 degrees.
// - REDDO2D_TEXT_LONG for a path past REDDO2D_ART_PATH, REDDO2D_UNWRITTEN, or REDDO2D_NO_CELL.
// - a refusal of the put of a record.
//
// A refusal of an atlas, a page or a region does not stop the others, and the answer is the first one. A page that does
// not read is one refusal, and its regions have none. Where `errors_out` is not EMBED_NULL, the cut puts each refusal
// on it, one on each line as `<path>:<line>: <reason>`. A refusal with no line has `<path>: <reason>`. Where the cut
// has no cell for itself, it puts none.
//
// The path of the file of the first refusal goes into `path_out`, REDDO2D_ART_PATH bytes. Its line in the atlas goes
// into `line_out`, 0 where it has none
unsigned int reddo2d_spine_cut(const Reddo2dSpineCfg *args);

struct Reddo2dSpineCfg
{
    const char *text;
    unsigned int length;
    const char *name;
    PlatformText *text_out;
    const CellOwner *owner;
    unsigned int *line_out;
    PlatformText *notes_out;
    PlatformText *parts;
    unsigned int *late_out;
    unsigned int *boxed_out;
    char *images_out;
    char *file_out;
    const char *path;
    const char *images;
    char *path_out;
    unsigned int *byte_out;
    PlatformText *errors_out;
    Reddo2dImportRecord *record;
    unsigned int *written_out;
    unsigned int *kept_out;
};

typedef struct
{
    unsigned int (*imported)(const Reddo2dSpineCfg *args);
    unsigned int (*image_named)(const Reddo2dSpineCfg *args);
    unsigned int (*cut)(const Reddo2dSpineCfg *args);
    unsigned int (*boxed)(const Reddo2dSpineCfg *args);
} Reddo2dSpineNs;
EMBED_TABLE_LAYOUT(Reddo2dSpineNs, imported, image_named, cut, boxed);
EMBED_TABLE_STORAGE Reddo2dSpineNs reddo2d_spine EMBED_UNUSED = {
    .imported = reddo2d_spine_imported,
    .image_named = reddo2d_spine_image_named,
    .cut = reddo2d_spine_cut,
    .boxed = reddo2d_spine_boxed,
};

#endif
