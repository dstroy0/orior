// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pieces.c: the order of the file as pieces of ids, as the pages of the command line keep a file. It
// holds the place of a record by its id, the read of its words, and the piece that holds a place. It also holds the
// pieces built again, the walk, and the put, the add, the drop and the set of a record
#include "../../../platform/platform.h"
#include "../../../text/parsers/who.h"
#include "krep_records_internal.h"
#include "memoria_operor/memoria_operor.h"

// the pieces that one read of the movable cell takes
#define KREP_PIECES_READ 64u

// the piece at `index`, read from the movable cell of the pieces
static KrepPiece krep_piece_at(const KrepFile *file, unsigned int index)
{
    KrepPiece piece = {0u, 0u};
    (void)platform_movable_read(file->piece, (unsigned long long)index * EMBED_SIZEOF(piece), &piece,
                                EMBED_SIZEOF(piece));
    return piece;
}

// the piece at `index` written into the movable cell of the pieces
static void krep_piece_put(const KrepFile *file, unsigned int index, KrepPiece piece)
{
    (void)platform_movable_written(file->piece, (unsigned long long)index * EMBED_SIZEOF(piece), &piece,
                                   EMBED_SIZEOF(piece));
}

// The index of the piece that holds the record at `at` of the order, and the place of the first record of that piece
// in `*start`. Where no piece holds it, the index is the count of pieces, and `*start` is the count of records. The
// call reads the pieces KREP_PIECES_READ at a time
static unsigned int krep_piece_found(const KrepFile *file, unsigned int at, unsigned int *start)
{
    KrepPiece batch[KREP_PIECES_READ];
    unsigned int begun = 0u;
    for (unsigned int first = 0u; first < file->pieces; first += KREP_PIECES_READ)
    {
        const unsigned int count =
            ((file->pieces - first) < KREP_PIECES_READ) ? (file->pieces - first) : KREP_PIECES_READ;
        (void)platform_movable_read(file->piece, (unsigned long long)first * EMBED_SIZEOF(KrepPiece), batch,
                                    (unsigned long long)count * EMBED_SIZEOF(KrepPiece));
        for (unsigned int each = 0u; each < count; each += 1u)
        {
            const unsigned int length = batch[each].to - batch[each].from;
            if (at < (begun + length))
            {
                *start = begun;
                return first + each;
            }
            begun += length;
        }
    }
    *start = begun;
    return file->pieces;
}

// the place of the record of the id `id`: from the cell of the bytes read, or from the text of the written places
static KrepPlace krep_place_of(const KrepFile *file, unsigned int id)
{
    if (id < file->base_records)
    {
        return file->base_place[id];
    }
    KrepPlace place = {0ULL, 0u, 0u};
    (void)platform_text_read(&file->written_place, (unsigned long long)(id - file->base_records) * EMBED_SIZEOF(place),
                             &place, EMBED_SIZEOF(place));
    return place;
}

// The first words of the record at `place`, as many as `room` holds, into `words`. They come from the written text, or
// from the numbers of the bytes read. 1, or 0 where a read fails
static int krep_place_words_read(const KrepFile *file, KrepPlace place, unsigned long long *words, unsigned int room)
{
    const unsigned int count = (place.count < room) ? place.count : room;
    if (count == 0u)
    {
        return 1;
    }
    if ((place.at & KREP_PLACE_WRITTEN) != 0ULL)
    {
        return platform_text_read(&file->written, place.at & ~KREP_PLACE_WRITTEN, words,
                                  (unsigned long long)count * EMBED_SIZEOF(unsigned long long));
    }
    unsigned long long at = place.at;
    int read = 1;
    for (unsigned int word = 0u; read && (word < count); word += 1u)
    {
        read = krep_number_read(file->base, file->base_size, &at, &words[word]);
    }
    return read;
}

int krep_record_of(const KrepFile *file, unsigned int id, KrepRecord *record, unsigned long long *words,
                   unsigned int room)
{
    if (id >= (file->base_records + file->written_records))
    {
        return 0;
    }
    const KrepPlace place = krep_place_of(file, id);
    record->id = id;
    record->code = place.code;
    record->count = place.count;
    record->word = words;
    return krep_place_words_read(file, place, words, room);
}

unsigned int krep_record_id(const KrepFile *file, unsigned int at)
{
    unsigned int start = 0u;
    const unsigned int index = (at < file->records) ? krep_piece_found(file, at, &start) : file->pieces;
    return (index < file->pieces) ? (krep_piece_at(file, index).from + (at - start)) : KREP_RECORD_NONE;
}

unsigned int krep_record_at(const KrepFile *file, unsigned int id)
{
    unsigned int begun = 0u;
    for (unsigned int index = 0u; index < file->pieces; index += 1u)
    {
        const KrepPiece piece = krep_piece_at(file, index);
        if ((id >= piece.from) && (id < piece.to))
        {
            return begun + (id - piece.from);
        }
        begun += piece.to - piece.from;
    }
    return KREP_RECORD_NONE;
}

int krep_record_read(const KrepFile *file, unsigned int at, KrepRecord *record, unsigned long long *words,
                     unsigned int room)
{
    const unsigned int id = krep_record_id(file, at);
    return (id != KREP_RECORD_NONE) && krep_record_of(file, id, record, words, room);
}

void krep_walk_begun(const KrepFile *file, unsigned int at, KrepWalk *walk)
{
    unsigned int start = 0u;
    walk->piece = krep_piece_found(file, at, &start);
    walk->id = 0u;
    walk->left = 0u;
    if (walk->piece < file->pieces)
    {
        const KrepPiece piece = krep_piece_at(file, walk->piece);
        walk->id = piece.from + (at - start);
        walk->left = piece.to - walk->id;
    }
}

int krep_walk_read(const KrepFile *file, KrepWalk *walk, KrepRecord *record, unsigned long long *words,
                   unsigned int room)
{
    while (walk->left == 0u)
    {
        if ((walk->piece + 1u) >= file->pieces)
        {
            walk->piece = file->pieces;
            return 0;
        }
        walk->piece += 1u;
        const KrepPiece piece = krep_piece_at(file, walk->piece);
        walk->id = piece.from;
        walk->left = piece.to - piece.from;
    }
    const unsigned int id = walk->id;
    walk->id += 1u;
    walk->left -= 1u;
    return krep_record_of(file, id, record, words, room);
}

// The pieces built again, with the records from `from` to before `to` of the order left out and the piece `put` in
// their place. This is the shape of on_replace. The pieces go into a cell of the temporary tier
// sized to the pieces and the two more that a cut adds. Then they go into a movable cell sized to them, and the old
// cell goes back. The call keeps no empty piece. 1, or 0 where the pool cannot meet a cell, the pieces as they were
static int krep_pieces_replaced(KrepFile *file, unsigned int from, unsigned int to, KrepPiece put)
{
    const unsigned int max = file->pieces + 2u;
    KrepPiece *const built = (KrepPiece *)platform_cell_taken((unsigned long long)max * EMBED_SIZEOF(KrepPiece),
                                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (built == EMBED_NULL)
    {
        return 0;
    }
    unsigned int count = 0u;
    unsigned int at = 0u;
    int positioned = 0;
    for (unsigned int index = 0u; index < file->pieces; index += 1u)
    {
        const KrepPiece piece = krep_piece_at(file, index);
        const unsigned int end = at + (piece.to - piece.from);
        // the parts of the piece, in their order: before `from`, the piece put, and from `to` on
        KrepPiece part[3] = {{0u, 0u}, {0u, 0u}, {0u, 0u}};
        if ((end <= from) || (at >= to))
        {
            part[0] = ((at >= to) && !positioned) ? put : (KrepPiece){0u, 0u};
            positioned = positioned || (at >= to);
            part[1] = piece;
        }
        else
        {
            part[0] = (from > at) ? (KrepPiece){piece.from, piece.from + (from - at)} : (KrepPiece){0u, 0u};
            part[1] = positioned ? (KrepPiece){0u, 0u} : put;
            positioned = 1;
            part[2] = (to < end) ? (KrepPiece){piece.from + (to - at), piece.to} : (KrepPiece){0u, 0u};
        }
        for (unsigned int each = 0u; each < 3u; each += 1u)
        {
            if (part[each].to > part[each].from)
            {
                built[count] = part[each];
                count += 1u;
            }
        }
        at = end;
    }
    if (!positioned && (put.to > put.from))
    {
        built[count] = put;
        count += 1u;
    }
    const void *const kept = (count == 0u) ? EMBED_NULL
                                           : platform_movable_taken((unsigned long long)count * EMBED_SIZEOF(KrepPiece),
                                                                    platform_place_g_program_owner);
    if ((count != 0u) && (kept == EMBED_NULL))
    {
        platform_cell_released(built, platform_place_g_program_owner);
        return 0;
    }
    if (count != 0u)
    {
        (void)platform_movable_written(kept, 0ULL, built, (unsigned long long)count * EMBED_SIZEOF(KrepPiece));
    }
    platform_movable_released(file->piece, platform_place_g_program_owner);
    file->piece = kept;
    file->pieces = count;
    platform_cell_released(built, platform_place_g_program_owner);
    return 1;
}

// The words of a record, `count` of them from `words`, put after the written text, and their place, with `code`. The
// result is the place, with KREP_PLACE_WRITTEN set, or a place of no flag where the pool cannot meet the bytes
static KrepPlace krep_words_written(KrepFile *file, unsigned int code, const unsigned long long *words,
                                    unsigned int count)
{
    const KrepPlace refused = {0ULL, code, count};
    if (!krep_written_begun(file))
    {
        return refused;
    }
    const unsigned long long at = platform_text_size(&file->written);
    const embed_word bytes = (embed_word)count * EMBED_SIZEOF(unsigned long long);
    const int written = (count == 0u) || (mmgr_line_put_n(&file->written.line, (const char *)words, bytes) == bytes);
    file->word_most = (count > file->word_most) ? count : file->word_most;
    return written ? (KrepPlace){at | KREP_PLACE_WRITTEN, code, count} : refused;
}

int krep_record_put(KrepFile *file, unsigned int at, unsigned int code, const unsigned long long *words,
                    unsigned int count)
{
    if ((at > file->records) || ((file->base_records + file->written_records) == KREP_RECORD_NONE))
    {
        return 0;
    }
    const KrepPlace place = krep_words_written(file, code, words, count);
    const embed_word placed = EMBED_SIZEOF(place);
    if (((place.at & KREP_PLACE_WRITTEN) == 0ULL) ||
        (mmgr_line_put_n(&file->written_place.line, (const char *)&place, placed) != placed))
    {
        return 0;
    }
    const unsigned int id = file->base_records + file->written_records;
    file->written_records += 1u;
    // the piece that ends at the id before this one, just before the place of the put, grows by it
    unsigned int start = 0u;
    const unsigned int index = krep_piece_found(file, at, &start);
    const unsigned int before = (index < file->pieces) ? index : file->pieces;
    const int at_piece_start = (index == file->pieces) || (start == at);
    KrepPiece last = (before != 0u) ? krep_piece_at(file, before - 1u) : (KrepPiece){0u, 0u};
    if (at_piece_start && (before != 0u) && (last.to == id))
    {
        last.to = id + 1u;
        krep_piece_put(file, before - 1u, last);
    }
    else if (!krep_pieces_replaced(file, at, at, (KrepPiece){id, id + 1u}))
    {
        return 0;
    }
    file->records += 1u;
    file->edited = 1;
    if (file->key != 0ULL)
    {
        unsigned long long who[2];
        krep_who_words_at(file, at, who);
        krep_record_row(file, at, code, words, count, who);
    }
    return 1;
}

int krep_record_add(KrepFile *file, unsigned int code, const unsigned long long *words, unsigned int count)
{
    return krep_record_put(file, file->records, code, words, count);
}

void krep_record_drop(KrepFile *file, unsigned int at)
{
    if (at >= file->records)
    {
        return;
    }
    if (file->key != 0ULL)
    {
        unsigned long long who[2];
        krep_who_words_at(file, at, who);
        const unsigned long long numbers[1] = {at};
        krep_row_passed(file, file->key, who, KREP_ROW_DROP, numbers, 1u, EMBED_NULL, 0ULL, QRY_ORDINARY);
    }
    // a record at an end of its piece moves that end, and any other record cuts its piece in two
    unsigned int start = 0u;
    const unsigned int index = krep_piece_found(file, at, &start);
    KrepPiece piece = krep_piece_at(file, index);
    const unsigned int length = piece.to - piece.from;
    const int first = (at == start);
    const int last = (at == (start + length - 1u));
    if ((length > 1u) && (first || last))
    {
        piece.from += first ? 1u : 0u;
        piece.to -= first ? 0u : 1u;
        krep_piece_put(file, index, piece);
    }
    else if (!krep_pieces_replaced(file, at, at + 1u, (KrepPiece){0u, 0u}))
    {
        return;
    }
    file->records -= 1u;
    file->edited = 1;
}

int krep_record_set(KrepFile *file, unsigned int at, const unsigned long long *words, unsigned int count)
{
    const unsigned int id = krep_record_id(file, at);
    if (id == KREP_RECORD_NONE)
    {
        return 0;
    }
    const KrepPlace place = krep_words_written(file, krep_place_of(file, id).code, words, count);
    if ((place.at & KREP_PLACE_WRITTEN) == 0ULL)
    {
        return 0;
    }
    if (id < file->base_records)
    {
        file->base_place[id] = place;
    }
    else if (!platform_text_rewritten(&file->written_place,
                                      (unsigned long long)(id - file->base_records) * EMBED_SIZEOF(place), &place,
                                      EMBED_SIZEOF(place)))
    {
        return 0;
    }
    file->edited = 1;
    if (file->key != 0ULL)
    {
        unsigned long long who[2];
        krep_who_words_at(file, at, who);
        const unsigned long long numbers[2] = {at, count};
        krep_row_passed(file, file->key, who, KREP_ROW_SET, numbers, 2u, words,
                        (unsigned long long)count * EMBED_SIZEOF(unsigned long long), QRY_ORDINARY);
    }
    return 1;
}

int krep_who_at(const KrepFile *file, unsigned int at, Who *who)
{
    const unsigned int before = (at < file->records) ? at : file->records;
    if (before == 0u)
    {
        return 0;
    }
    // the walk goes back from the record before `at`, a piece at a time, and reads the codes of the places alone
    unsigned int start = 0u;
    unsigned int index = krep_piece_found(file, before - 1u, &start);
    KrepPiece piece = krep_piece_at(file, index);
    unsigned int id = piece.from + ((before - 1u) - start);
    for (;;)
    {
        const KrepPlace place = krep_place_of(file, id);
        if (place.code == KREP_RECORD_WHO)
        {
            // a who record of no words states no who is in force from it on
            unsigned long long words[2] = {0ULL, 0ULL};
            if ((place.count != 2u) || !krep_place_words_read(file, place, words, 2u))
            {
                return 0;
            }
            *who = who_of_words(words);
            return 1;
        }
        if (id != piece.from)
        {
            id -= 1u;
            continue;
        }
        if (index == 0u)
        {
            return 0;
        }
        index -= 1u;
        piece = krep_piece_at(file, index);
        id = piece.to - 1u;
    }
}
