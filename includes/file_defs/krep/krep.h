// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef KREP_H
#define KREP_H

#include "../../base/ingest/ingest.h"
#include "../../platform/platform.h"
#include "krep_sections.h"

#include "../kbo/kbo.h"
#include "../kcr/kcr.h"
#include "../kcs/kcs.h"
#include "../kip/kip.h"
#include "../knf/knf.h"
#include "../ksh/ksh.h"
#include "krep_head.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // The write of a k-file: a cell of the temporary tier at the count of the file's bytes, and the line over it. The
    // caller counts the bytes of a k-file before the write, thus the cell does not grow
    typedef struct
    {
        char *cell;               // The cell of the file's bytes, EMBED_NULL before the begin and after the end.
        unsigned long long bytes; // The bytes of the file.
        VerbaLinea line;          // The line that the writes go through.
    } KrepFileWrite;

    // The read of a k-file: its bytes, their count, and the place of the next read. In a run, the bytes are as the run
    // stores them. With no run, they are the disk's file mapped, as kdecode.c reads a file
    typedef struct
    {
        const unsigned char *bytes; // The bytes of the file [BORROWS].
        unsigned long long size;    // The bytes at bytes.
        unsigned long long at;      // The place of the next read.
        int mapped;                 // 1 where the bytes are the disk's file mapped.
    } KrepFileRead;

    // The write of a k-file of `bytes` bytes begun. The result is 1, or 0 where the pool cannot meet its cell
    int krep_file_begun(KrepFileWrite *write, unsigned long long bytes);

    // The k-file written as the file at `path` through the program's store (krep_store_written). That is where `whole`
    // is 1 and the line holds the count of bytes. The cell goes back in each case. The result is 1 where the file went,
    // else 0
    int krep_file_ended(KrepFileWrite *write, const char *path, int whole);

    // The bytes of the k-file at `path` taken, the next read at the first. The result is 1, or 0 where the file is
    // neither the run's nor the disk's
    int krep_file_taken(KrepFileRead *read, const char *path);

    // the bytes of a k-file let go, and the map of the disk's file ended where the read mapped it
    void krep_file_given(KrepFileRead *read);

    // `count` bytes at `bytes` written after those before: 1, or 0 where they did not go
    int krep_bytes_write(VerbaLinea *line, const void *bytes, embed_word count);

    // `count` bytes of the file into `to`, the next read past them: 1, or 0 where the file ends before them
    int krep_bytes_read(KrepFileRead *read, void *to, embed_word count);

    // the head of a k-file of the type `type` written: 1, or 0 where it did not go
    int krep_head_write(VerbaLinea *line, const char *type);

    // the head of a k-file read: 1 where it is a k-file of the type `type` and of this version, else 0
    int krep_head_read(KrepFileRead *read, const char *type);

    // `count` words, each its eight bytes from the lowest, written: 1, or 0 where they did not go
    int krep_words_write(VerbaLinea *line, const unsigned long long *words, embed_word count);

    // `count` words of the file, each its eight bytes from the lowest, into `words`: 1, or 0 where the file ends first
    int krep_words_read(KrepFileRead *read, unsigned long long *words, embed_word count);

    // `count` limbs, each its four bytes from the lowest, written: 1, or 0 where they did not go
    int krep_limbs_write(VerbaLinea *line, const unsigned int *limbs, embed_word count);

    // `count` limbs of the file, each its four bytes from the lowest, into `limbs`: 1, or 0 where the file ends first
    int krep_limbs_read(KrepFileRead *read, unsigned int *limbs, embed_word count);

    typedef struct
    {
        const char *path;
        EngineStream *stream;
        EngineSeal *seal;
        EngineError *error;
    } KrepCrystalRequest;

    // The head's words of `stream`, in kcr.h's order. The first crystal of a shard gives the base of the others
    void krep_crystal_words(const EngineStream *stream, unsigned long long head[KREP_CRYSTAL_HEAD_WORDS]);

    // The bytes of the crystal of `stream`. `base` is EMBED_NULL for a crystal file. For a crystal of a shard it is the
    // shard's base: all 0 for the first crystal, then the first crystal's words (kcr.h)
    unsigned long long krep_crystal_bytes(const EngineStream *stream, const unsigned long long *base);

    int krep_crystal_write(const KrepCrystalRequest *request);

    int krep_crystal_read(const KrepCrystalRequest *request);

    // The crystal of `stream` and `seal` written through `line`. With `base` EMBED_NULL these are the bytes of a
    // crystal file. Otherwise they are a part of a shard against that base, with no k-file head and two roots. 1, or 0
    // with the error set
    int krep_crystal_put(VerbaLinea *line, const EngineStream *stream, const EngineSeal *seal,
                         const unsigned long long *base, EngineError *error);

    // The crystal in the bytes of `read` from its next read, which must end at the end of them. `base` is as
    // krep_crystal_put takes it. 1, or 0 with the error set and the stream and seal released
    int krep_crystal_parse(KrepFileRead *read, EngineStream *stream, EngineSeal *seal, const unsigned long long *base,
                           EngineError *error);

    int krep_crystal_head(const char *path, EngineStream *stream, EngineSignum *root, EngineError *error);

    void krep_crystal_release(EngineStream *stream);

    // The path of the construction set beside the crystal at `crystal` into `out`. That is the crystal's path with
    // ".kcs" for ".kcr", or with ".kcs" after it where it has no ".kcr" (kcs.h). 1, or 0 where `capacity` holds too
    // few bytes
    int krep_construction_path(char *out, embed_word capacity, const char *crystal);

    // The bytes of the construction set in its file, its members coded (kcr_bytes.c). 0 where the set has no leaf or
    // the code fails
    unsigned long long krep_construction_bytes(const EngineSideBytes *side);

    // the bytes that the construction set holds in memory, its members before their code
    unsigned long long krep_construction_held(const EngineSideBytes *side);

    // The parent's construction set of `side` written at `path`: 1, or 0 with the error set. `side` has leaves
    int krep_construction_write(const char *path, const EngineSideBytes *side, EngineError *error);

    // The parent's construction set at `path` read into `side`, which the read clears first. It must hold `leaves`
    // members, as the crystal's head counts them. 1, or 0 with the error set and `side` released
    int krep_construction_read(const char *path, unsigned long long leaves, EngineSideBytes *side, EngineError *error);

    // The construction set of `side` written through `line`, as krep_construction_write puts it in its file
    int krep_construction_put(VerbaLinea *line, const EngineSideBytes *side, EngineError *error);

    // The count of leaves the construction set in the bytes of `read` holds, from its head. The read stays where it
    // was. A shard's set gives its own count this way, since a tiled image has more crystals than leaves
    int krep_construction_counted(const KrepFileRead *read, unsigned long long *leaves, EngineError *error);

    // The construction set in the bytes of `read`, as krep_construction_read reads its file
    int krep_construction_parse(KrepFileRead *read, unsigned long long leaves, EngineSideBytes *side,
                                EngineError *error);

    // One part of a shard: its kind (ksh.h) and its bytes, a whole crystal or construction set
    typedef struct
    {
        unsigned long long kind;
        const unsigned char *bytes; // [BORROWS] the caller's bytes on a write; EMBED_NULL on an index.
        unsigned long long count;
        unsigned long long at; // where the part's bytes start in the file, on an index.
    } KrepShardPart;

    // A shard begun at `path`: its head, its format and its parent's format (KrepParent), with no part yet. 1, or
    // 0 with the error set
    int krep_shard_begun(const char *path, unsigned int parent, EngineError *error);

    // `part` after the parts before it, its start tag first: its kind and its bytes. 1, or 0 with the error set
    int krep_shard_appended(const char *path, const KrepShardPart *part, EngineError *error);

    // Where `whole` is 1, the shard's end tag after its last part, which stops the shard. A shard that the store seals
    // then goes into its place with its seal. Where `whole` is 0, the call takes such a shard and its seal away, and
    // the caller removes any shard at the path. 1, or 0 with the error set where `whole` was 1
    int krep_shard_ended(const char *path, int whole, EngineError *error);

    // The parts of the shard at `path`, found from its head and its tags alone, each read by its place in the file. A
    // reader then holds one part at a time and never the whole shard. `*count` takes the count of parts, and `parts`
    // takes up to `capacity` of them: EMBED_NULL and 0 count them alone. `*parent` takes the parent's format where
    // `parent` is not EMBED_NULL. The end tag must end the file. 1, or 0 with the error set
    int krep_shard_indexed(const char *path, unsigned int *parent, KrepShardPart *parts, unsigned long long capacity,
                           unsigned long long *count, EngineError *error);

    // the bytes of `part`, from krep_shard_indexed, read into `out`, which has room for its count. 1, or 0 with the
    // error set
    int krep_shard_part_read(const char *path, const KrepShardPart *part, unsigned char *out, EngineError *error);

    // The head of the crystal `part` of the shard at `path` into `stream`: its extent, bits and parent. The call reads
    // the bytes of the head alone, against the shard's `base`. The stream holds no cell. 1, or 0 with the error set
    int krep_shard_part_head(const char *path, const KrepShardPart *part,
                             const unsigned long long base[KREP_CRYSTAL_HEAD_WORDS], EngineStream *stream,
                             EngineError *error);

    // The base of the crystals of the shard at `path`, from the first crystal of its `count` parts. All 0 where the
    // shard has no crystal. A reader of one crystal past the first reads this before it. The first crystal itself goes
    // against a base of all 0 (kcr.h). 1, or 0 with the error set
    int krep_shard_base(const char *path, const KrepShardPart *parts, unsigned long long count,
                        unsigned long long base[KREP_CRYSTAL_HEAD_WORDS], EngineError *error);

    void krep_side_release(EngineSideBytes *side);

    void krep_seal_release(EngineSeal *seal);

    int krep_history_write(const char *path, const EngineHistory *history, EngineError *error);

    int krep_history_read(const char *path, EngineHistory *history, unsigned int payload, EngineError *error);

    void krep_history_release(EngineHistory *history);

    int krep_bodies_write(const char *path, const EngineBodyTable *table, EngineError *error);

    int krep_bodies_read(const char *path, EngineBodyTable *table, EngineError *error);

    void krep_bodies_release(EngineBodyTable *table);

    // a target's construction set as read (kcs.h)
    typedef struct
    {
        unsigned long long forms;
        unsigned long long name_words;
        unsigned long long crc;
        unsigned long long *words;
    } KrepFormTable;

    int krep_forms_write(const char *path, const KrepFormTable *table, EngineError *error);

    int krep_forms_read(const char *path, KrepFormTable *table, EngineError *error);

    void krep_forms_release(KrepFormTable *table);

#ifdef __cplusplus
}
#endif

#endif
