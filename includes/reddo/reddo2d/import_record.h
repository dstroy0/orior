// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// import_record.h: the record of an import, `<name>.import` in the folder of the import. It keeps the digest of each
// file as the import wrote it, and each importer writes its files through it. The first line is
// `import <kind> <source> <digest>`, and each line after it is `file <path> <digest>`. A digest is the 64 hex digits of
// a BLAKE3. A path is from the folder of the record, and each byte up to the last blank of the line is the path.
//
// A new import puts each file by three rules:
// - A file that is not there goes to its path.
// - A file with the digest of its line goes over itself, as no person changed it. A file that already has the new bytes
//   stays as it is and gets their digest, with a line or with none.
// - Another file stays, as a person changed it. The new bytes go beside it as `<stem>.new<end>`, over the file of that
//   name, and the line keeps its digest. Thus the next import finds the same.
//
// Files that name each other, as an atlas and its pages, are one set. The import asks `changed` for each file of the
// set before the first one goes. Where a person changed one of them, the whole set goes beside the files that stay.
// Then each file takes its name from `renamed`, and each put has the file that stays in `against`.
//
// The line of a file that an import does not put stays in the record. A record that a person damaged reads as no
// record, and the third rule then keeps each file that is there (import_record.c)
#ifndef REDDO2D_IMPORT_RECORD_H
#define REDDO2D_IMPORT_RECORD_H
#include "../../codecs/blake3/blake3.h"
#include "../../platform/platform.h"
#include "art.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "reddo2d.h"

typedef struct Reddo2dImportRecordCfg Reddo2dImportRecordCfg;

// A file of an import: its path from the folder of the record, and the digest of its bytes as the import wrote them.
// `put` is 1 after the new import puts it
typedef struct
{
    char path[REDDO2D_ART_PATH];
    unsigned char digest[BLAKE3_BYTES];
    unsigned int put;
} Reddo2dImportFile;

// The record of one import: the text of the last record, then its files, sorted by path. Each is a cell of the
// temporary tier, and the end gives them back in the reverse order. Then come the text of the new record, and the count
// of the files that a person changed. The text names its own place, and thus a record stays where its begin put it
typedef struct
{
    void *text_cell;
    void *cell;
    Reddo2dImportFile *files;
    unsigned int count;
    PlatformText text;
    unsigned int kept;
    char folder[REDDO2D_ART_PATH];
    char name[REDDO2D_CHAIN_BYTES];
} Reddo2dImportRecord;

// The record `record` begun for the import `name` into the folder `folder`, with the files of the last record. `kind`
// is the name of the importer, a word with no blank. `source` is the path of the source, and `bytes` holds its `size`
// bytes. The new text goes on the movable tier at `text_place`. After any answer, the end gives the record back. The
// answer is REDDO2D_READ, or one of these:
// - REDDO2D_TEXT_LONG for a folder or a name past its bound, and REDDO2D_UNKNOWN for a line end in a word of the head.
// - REDDO2D_UNREAD where the last record is there and does not read, and REDDO2D_NO_CELL.
unsigned int reddo2d_import_record_begun(const Reddo2dImportRecordCfg *args);
// 1 where the file `path` does not take the `size` bytes at `bytes`: a person changed it, or it does not read. Else 0.
// The call writes nothing. With `bytes` of EMBED_NULL, the digest of its line alone decides
unsigned int reddo2d_import_record_changed(const Reddo2dImportRecordCfg *args);
// 1 where the last record has a line of the file `path`, thus where the last import wrote that file. Else 0
unsigned int reddo2d_import_record_lined(const Reddo2dImportRecordCfg *args);
// The name that the file `path` gets beside itself, `<stem>.new<end>`, into `path_out` of REDDO2D_ART_PATH bytes. The
// answer is REDDO2D_READ or REDDO2D_TEXT_LONG
unsigned int reddo2d_import_record_renamed(const Reddo2dImportRecordCfg *args);
// The `size` bytes at `bytes` written to the file `path` by the three rules, with its folders made. An import puts each
// path once. The path of the written file, from the folder of the record, goes into `path_out` of REDDO2D_ART_PATH
// bytes. It is not `path` where a person changed the file, and `kept` of the record then counts it.
//
// With `against`, the bytes go to `path` with no test, over the file of that name, and `kept` counts it. `against` is
// the file of the set that stays, and its line keeps its digest. The answer is REDDO2D_READ, or one of these:
// - REDDO2D_UNKNOWN for a path that leaves the folder of the record or holds a line end, and REDDO2D_TEXT_LONG.
// - REDDO2D_UNREAD where the file that is there does not read, REDDO2D_UNWRITTEN, and REDDO2D_NO_CELL.
unsigned int reddo2d_import_record_put(const Reddo2dImportRecordCfg *args);
// Each file of the last record whose path begins with `path`, and that the new import did not put, deleted with its
// line. A file that a person changed stays, and so does its line. A folder that the delete leaves empty goes too, up to
// the folder `path` itself
void reddo2d_import_record_cleared(const Reddo2dImportRecordCfg *args);
// The new record written to the whole path `path`, and each cell of the record given back. A `path` of EMBED_NULL
// writes nothing, for an import that stopped. The answer is REDDO2D_READ, REDDO2D_UNWRITTEN, or REDDO2D_NO_CELL where
// the pool had no room for the text
unsigned int reddo2d_import_record_ended(const Reddo2dImportRecordCfg *args);

struct Reddo2dImportRecordCfg
{
    Reddo2dImportRecord *record;
    const char *folder;
    const char *name;
    const char *kind;
    const char *source;
    const void *bytes;
    unsigned long long size;
    const char *path;
    const char *against;
    const CellOwner *owner;
    unsigned int text_place;
    char *path_out;
};

typedef struct
{
    unsigned int (*begun)(const Reddo2dImportRecordCfg *args);
    unsigned int (*changed)(const Reddo2dImportRecordCfg *args);
    unsigned int (*lined)(const Reddo2dImportRecordCfg *args);
    unsigned int (*renamed)(const Reddo2dImportRecordCfg *args);
    unsigned int (*put)(const Reddo2dImportRecordCfg *args);
    unsigned int (*ended)(const Reddo2dImportRecordCfg *args);
    void (*cleared)(const Reddo2dImportRecordCfg *args);
} Reddo2dImportRecordNs;
EMBED_TABLE_LAYOUT(Reddo2dImportRecordNs, begun, changed, lined, renamed, put, ended, cleared);
EMBED_TABLE_STORAGE Reddo2dImportRecordNs reddo2d_import_record EMBED_UNUSED = {
    .begun = reddo2d_import_record_begun,
    .changed = reddo2d_import_record_changed,
    .lined = reddo2d_import_record_lined,
    .renamed = reddo2d_import_record_renamed,
    .put = reddo2d_import_record_put,
    .ended = reddo2d_import_record_ended,
    .cleared = reddo2d_import_record_cleared,
};

#endif
