// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qry_member.h: a module of the run, and its ring in the run's shared memory, which its writer drains (qry_writer.c).
// Also the run's records, read where the writer puts them in the order of its schedule
#ifndef QRY_MEMBER_H
#define QRY_MEMBER_H

#include "../qry.h"

#include "embed_types.h"

// the bytes of a member's ring, a power of two: a record takes at max half of it. And the members a run allocates a
// ring for at max, its region positioned with fewer where its request is smaller
#define QRY_WRITER_RING_BYTES (64ULL << 20u)
#define QRY_WRITER_MEMBERS QRY_WRITER_MEMBERS_MAX

// the longest path of the top of the tree, and of a run's .qry
#define QRY_WRITER_TOP_MAX_LEN 1024u

// the shared memory of the run, and the ring of a member in it. qry_writer_internal.h arranges both, where the writer
// and the member are. A module of the run sees the fields of neither
typedef struct QryShared QryShared;
typedef struct QryRing QryRing;

// The longest name that qry_member_latest_named finds. A name of a round of the run channel is far shorter
#define QRY_NAMED_MAX_LEN 47u

// a name that qry_member_latest_named finds, zeros after its end, and the place of the caller that its record goes to
typedef struct
{
    char name[QRY_NAMED_MAX_LEN + 1u];
    unsigned int at;
} QryNamed;

// The longest name that qry_member_named_counted gathers. The name of a conference of the overseer is no longer
#define QRY_GATHERED_MAX_LEN 159u

// A name whose records qry_member_named_filled gathers, zeros after its end, and the place of the caller that it goes
// to. Then the offset of its bytes in the room of the caller, the bytes of its records, and the bytes filled
typedef struct
{
    char name[QRY_GATHERED_MAX_LEN + 1u];
    unsigned int at;
    unsigned long long offset;
    unsigned long long size;
    unsigned long long filled;
} QryGathered;

#ifdef __cplusplus
extern "C"
{
#endif

// the size of a file where the call cannot read it whole
#define QRY_MEMBER_UNREAD 0xffffffffffffffffULL

// the environment variable that names the .qry a run's writer has open, which every member of the run joins
#define QRY_ENVIRONMENT "QRY"

// the name of a panic's record on the line, and of each account a party gives of a question at its conference
#define QRY_PANIC_CALL "panic"
#define QRY_CONFERENCE_CALL "conference"

// The record that a carrier that follows its list (--follow) passes after it carried a round, and the record that ends
// it. A record of the list after the round is the next round. The carrier waits for it, and ends at the end record
#define QRY_ROUND_CARRIED "round_carried"
#define QRY_ROUND_END "round_end"

// A carrier on standby (--standby <serial> <place>) opens the driver at its start, then waits in the run from <place>
// on. The record QRY_STANDBY_CALLED with the text <serial> calls it. It then carries the latest list and follows the
// list as a carrier with --follow does. The record QRY_STANDBY_END ends every carrier on standby, and a carrier on
// standby does not read QRY_ROUND_END. A carrier on standby that carried no round exits with QRY_STANDBY_UNCARRIED
#define QRY_STANDBY_CALLED "standby_called"
#define QRY_STANDBY_END "standby_end"
#define QRY_STANDBY_UNCARRIED 3
// A carrier that is not on standby passes QRY_CARRIER_OPENED once, when its device and its job are its own. The teacher
// starts no carrier on standby before that record. Thus a carrier on standby does not hold the room that the carrier
// which follows the list waits for
#define QRY_CARRIER_OPENED "carrier_opened"

    // the shared memory of the run that QRY in the environment names, mapped once a process. The result is NULL where
    // QRY names none, or where its writer made none
    QryShared *qry_member_run(void);

    // the path of the run's .qry: NULL where there is no run
    const char *qry_member_path(void);

    // the top of the tree that the writer of the run got, with each file of the run named under it. The result is NULL
    // where there is no run
    const char *qry_member_top(void);

    // The path of the file whose name from the top of the tree is `name`, into `path`, which has room for `room`. In a
    // run, the path is the run's top, then `/`, then `name`. With no run, the path is `name`, from the folder the
    // process runs in. The result is 1, or 0 where the path does not fit
    int qry_member_top_path(const char *name, char *path, size_t room);

    // this process made a member of the run of the .qry at `path`, in place of its old run. The result is its shared
    // memory, or NULL where no writer made it
    QryShared *qry_member_joined(const char *path);

    // this process a member of no run: its ring waited on until the writer took it all and given back, the run's
    // memory let go
    void qry_member_parted(void);

    // 1 while the writer of the run of the .qry at `path` writes, not yet requested to stop, whether this process
    // is a member of it
    int qry_member_writer_runs(const char *path);

    // the ring of this thread in the run, one module of the run for each thread. The thread takes it and gives it
    // memory the first time it appends to the run. The result is NULL where there is no run or no ring is free
    QryRing *qry_member_ring(void);

    // The record of `name` that holds the `blob_length` bytes at `blob`, at `priority`. The call writes it once into
    // the ring of this thread at its tail, with its time on the one clock and its CRC. Where the ring has no room for
    // it, the call first waits for room.
    //
    // For a panic or a critical record, the call waits until the record is on the disk. The result is its time, which
    // keys it among the records of the run. It is 0 where there is no ring, or where the record is larger than half a
    // ring. It is also 0 where the name is not a name of a record
    unsigned long long qry_member_append(const char *name, const void *blob, unsigned long long blob_length,
                                         unsigned int priority);

    // a wait until the writer takes each record in the ring of this thread. The result is the places that the schedule
    // then holds, a place past each record that this thread appended
    unsigned long long qry_member_settled(void);

    // a wait until the writer takes each record in each ring at the time of the call. The result is the places that the
    // schedule then holds
    unsigned long long qry_member_rings_settled(void);

    // The record at place `*at` of the schedule of the writer, where it is in the run, and `*at` moved past it. A
    // reader starts at 0 and tracks `*at`, and each read goes on from where the last read stopped. The result is 1, or
    // 0 where the schedule holds nothing past `*at`.
    //
    // The name of the record follows its head, and its blob follows its name. A read from 0, and each latest find,
    // first waits until the writer takes what this thread passed (qry_member_settled)
    int qry_member_read(unsigned long long *at, const QryRecord **record);

    // The record at place `*at` of the schedule of the run that `run` maps, and `*at` moved past it. This process views
    // that run and is no member of it (qry_member_shared). The result is 1, or 0 where the schedule holds nothing past
    // `*at`
    int qry_member_viewed_read(QryShared *run, unsigned long long *at, const QryRecord **record);

    // 1 while the writer of the run `run` maps writes, not yet requested to stop
    int qry_member_viewed_writing(const QryShared *run);

    // the place plus 1 of the panic on the line of the run `run` maps, 0 while its line is quiet
    unsigned long long qry_member_viewed_panicked(const QryShared *run);

    // each record of `name` in the run, with the blobs joined into `gathered` in the order of the schedule of the
    // writer. `gathered` has room for `room`. The result is their bytes, or QRY_MEMBER_UNREAD where they do not fit
    unsigned long long qry_member_gathered(const char *name, unsigned char *gathered, unsigned long long room);

    // the latest record of `name`, the schedule read from its end back, and its place in `*place` where `place` is
    // not NULL: 1, or 0 where the run contains none
    int qry_member_latest(const char *name, const QryRecord **record, unsigned long long *place);

    // The latest record of each of the `count` names of `named`, at the place `from` of the schedule or past it. Each
    // goes into `records` at the `at` of its name, and its place into `places` there, where `places` is not NULL. A
    // name that the run does not hold so gets NULL. The call sorts `named` once, with `scratch` as the room of the
    // sort, which holds `count` names. It then reads the schedule once, from its end back to `from`, with a binary
    // search for each record. The result is the count of names that it found
    unsigned int qry_member_latest_named(QryNamed *named, QryNamed *scratch, unsigned int count,
                                         unsigned long long from, const QryRecord **records,
                                         unsigned long long *places);

    // The bytes of the records of each of the `count` names of `named`. The call first waits until the writer takes
    // what this thread passed, and puts the places of the schedule then into `*to`. It sorts `named` once, with
    // `scratch` as the room of the sort, which holds `count` names. It then reads the schedule once up to `*to`, with a
    // binary search for each record. Each name gets the bytes of its records in `size`, and 0 in `filled`. The result
    // is the sum of the sizes
    unsigned long long qry_member_named_counted(QryGathered *named, QryGathered *scratch, unsigned int count,
                                                unsigned long long *to);

    // The blobs of the records of each of the `count` names of `named`, which qry_member_named_counted sorted, before
    // the place `to` of the schedule. The blobs of a name go into `gathered` from its `offset` on, in the order of the
    // schedule, `size` bytes at max. `filled` counts them. The call reads the schedule once, with a binary search for
    // each record
    void qry_member_named_filled(QryGathered *named, unsigned int count, unsigned long long to,
                                 unsigned char *gathered);

    // the blob of the latest record of `name` where it is, its bytes, and its place where `place` is not NULL: 1,
    // or 0 where the run contains none
    int qry_member_blob(const char *name, const unsigned char **blob, unsigned long long *size,
                        unsigned long long *place);

    // The file at `path` as the run stores it: the latest record of its name, its path from the top of the tree. Where
    // the run stores no record of the file, the call reads it from the disk and takes it into the run. The call then
    // finds that record. The result is 1, or 0 where the path is outside the top, or where neither the run nor the disk
    // holds the file
    int qry_member_file(const char *path, const QryRecord **record);

    // The name of the file at `path` in the run, into `name`, which has room for `room`. The name is the path from the
    // top of the tree, with `/` at each separator. On Windows, `\` is a separator as `/` is. The result is 1, or 0
    // where there is no run, where the path is outside the top, or where the name does not fit
    int qry_member_file_name(const char *path, char *name, size_t room);

    // The blob of the file at `path` as the run stores it, and its bytes. That is the latest whole write of the file,
    // or the disk's file where the run holds none, then the additions after it (qry_member_added). A let-go
    // (qry_member_let_go) ends each record of the file before it. Where the run holds
    // the plain record alone, the blob is where the run holds it. Else the call joins the bytes into a cell that lives
    // as long as the process. Where the run holds nothing of the file, the call first takes the disk's file into the
    // run.
    //
    // With no run, the call reads the disk's file into a cell that lives as long as the process. The file then stays
    // free to write. The result is 1, or 0 where the file is neither the run's nor the disk's
    int qry_member_file_blob(const char *path, const unsigned char **blob, unsigned long long *size);

    // The file at `path` as the run stores it, whole in a file that pages open (file_paging.h). Its path goes into
    // `whole`, which has room for `room`. Where the latest whole write of the file is a record that names a stream,
    // and no addition follows it, the file is that stream. Else the call writes the file as qry_member_file_blob gives
    // it into a new stream of the .qry. No record of the run names that stream.
    //
    // With no run, the file is the disk's, at `path`. The result is 1, or 0 where neither the run nor the disk holds
    // the file, or where a path does not fit
    int qry_member_file_stream(const char *path, char *whole, size_t room);

    // qry_member_file_blob, and the sequence of the record that holds the blob in `*time`. The sequence is 0 where
    // the call joined the blob into a cell, or where there is no run. A blob of a sequence stays where the run holds
    // it, and a reader finds it again by its sequence
    int qry_member_file_blob_at(const char *path, const unsigned char **blob, unsigned long long *size,
                                unsigned long long *time);

    // The `size` bytes at `bytes`, appended as the file at `path`. The name of its record is its path from the top of
    // the tree. The writer writes it in the place of the file as the run ends. A file larger than a record of half a
    // ring holds goes into a stream of the .qry, and its record names the stream (QRY_HANDED). The result is the time
    // of the record, or 0 where the path is outside the top or the record did not go in
    unsigned long long qry_member_filed(const char *path, const void *bytes, unsigned long long size);

    // The `size` bytes at `bytes`, handed to the run as the blob of `name`. This process writes them into a stream of
    // the .qry. It then appends a record `@<name>` whose blob names the stream (QRY_HANDED). Thus no ring and no place
    // of the records of the run holds the bytes. As the run ends, the writer places the bytes as a file only where
    // `name` is a path under the top of the tree. The result is the time of the record, or 0 where the bytes or the
    // record did not go in
    unsigned long long qry_member_handed(const char *name, const void *bytes, unsigned long long size);

    // A new stream of the .qry of the run, which this process writes. Its name goes into `stream`, which has room for
    // `room`. Its path goes into `path`, which has room for `path_room`. No bytes go into it. The result is 1, or 0
    // where there is no run or a room is too small
    int qry_member_stream_named(char *stream, size_t room, char *path, size_t path_room);

    // A record `@<name>` whose blob is `stream`, the name of a stream of the .qry that holds the file `name`
    // (QRY_HANDED). The caller writes the stream first. The result is the time of the record, or 0 where it did not
    // go in
    unsigned long long qry_member_stream_handed(const char *name, const char *stream);

    // The `size` bytes at `bytes`, at max a record of half a ring, added at the end of the file at `path`. In a run,
    // the call appends them at `priority` as a record of an addition to the file (QRY_ADDED). As the run ends, the
    // file in its place is its latest whole write, or the disk's file. Each addition after that write follows, in the
    // order of the run. With no run, the bytes go at the end of the disk's file. The result is the time of the write,
    // or 0 where the bytes did not go in
    unsigned long long qry_member_added(const char *path, const void *bytes, unsigned long long size,
                                        unsigned int priority);

    // The end of what the run holds of the file at `path`: a record `-<name>` with an empty blob (QRY_LET_GO). After
    // it, the file is the disk's file again, and an addition goes after the disk's file. As the run ends, the writer
    // places no file of that name where no addition follows the let-go. With no run, the file is the disk's already.
    // The result is the time of the record, or 0 where the path is outside the top or the record did not go in
    unsigned long long qry_member_let_go(const char *path);

    // Whether the run holds a record of the file at `path`: a whole write, a stream, an addition or a let-go. The
    // result is 1, or 0 where the run holds none, where there is no run, or where the path is outside the top
    int qry_member_file_held(const char *path);

    // The `size` bytes at `bytes`, written as the file at `path`. In a run, the call appends them as qry_member_filed
    // does. With no run, the call writes the file whole on the disk where it lies. The result is the time of the write,
    // or 0 where the bytes did not go in
    unsigned long long qry_member_written(const char *path, const void *bytes, unsigned long long size);

    // The `size` bytes at `bytes`, written by this process to the path `<qry>:<name>`. On Windows, that path is a named
    // stream of the .qry of the run. On POSIX, it is a file beside the .qry with that name. No record of the run holds
    // the bytes. This is for a program that reads its input only from the path of a file, as the disassembler of the
    // vendor does.
    //
    // The path of the stream goes into `path`, which has room for `room`. The result is the time of the write once the
    // stream holds the bytes. It is 0 where the call cannot get the stream: no run, a name with `/`, `\` or `:`, or a
    // write that failed
    unsigned long long qry_member_streamed(const char *name, const void *bytes, unsigned long long size, char *path,
                                           size_t room);

    // The `size` bytes at `bytes`, written as the file at `path` for a program that reads its input only from the
    // path of a file. In a run, the bytes go into the stream named for the last part of `path` (qry_member_streamed).
    // With no run, the file goes whole onto the disk at `path`. The path that the program reads goes into `read`,
    // which has room for `room`. The result is the time of the write, or 0 where the bytes did not go in
    unsigned long long qry_member_tool_written(const char *path, const void *bytes, unsigned long long size, char *read,
                                               size_t room);

    // The path at which a program reads the file at `path`, into `read`, which has room for `room`. Where the run holds
    // a stream named for the last part of `path` (qry_member_tool_written), the path is the stream's. Otherwise it is
    // `path`. The result is 1, or 0 where the path does not fit
    int qry_member_tool_path(const char *path, char *read, size_t room);

    // the place plus 1 of the panic on the line, 0 while the line is quiet
    unsigned long long qry_member_panicked(void);

    // the line shut on the decision of the panic at `panic`, place plus 1, as qry_member_panicked gives it
    void qry_member_line_closed(unsigned long long panic);

    // the writer requested to write the rest of the run and stop
    void qry_member_stopped(void);

    // the one clock every process of the run reads, in nanoseconds
    unsigned long long qry_member_clock(void);

    // the shared memory of the run at `path`, which its writer made: NULL where it made none
    QryShared *qry_member_shared(const char *path);

    // the shared memory qry_member_shared mapped let go
    void qry_member_unshared(QryShared *run);

    // this process's number, as the system gives it
    unsigned long long qry_member_process(void);

    // the path of the .qry the environment's QRY names into `path`, which has room for `room`: 1, or 0 where it names
    // none or the path does not fit
    int qry_member_named(char *path, size_t room);

    // the path of this process's program file into `path`, which has room for `room`: 1, or 0 where it does not fit or
    // the system gives none
    int qry_member_program(char *path, size_t room);

    // the file at `path` mapped whole, for a read where it lies, with its size in `*size`. The result is its bytes, or
    // NULL where the call cannot map it. A file of no bytes maps to bytes of none
    const unsigned char *qry_member_file_mapped(const char *path, unsigned long long *size);

    // the `size` bytes at `bytes` qry_member_file_mapped mapped let go
    void qry_member_file_unmapped(const unsigned char *bytes, unsigned long long size);

    // the file at `path` read whole into `bytes`, which has room for `room`. The call reads to its end, whatever length
    // the system gives it. The result is the bytes it holds. It is QRY_MEMBER_UNREAD where the call cannot read it
    // whole, or where it is larger than `room`
    unsigned long long qry_member_file_read(const char *path, unsigned char *bytes, unsigned long long room);

#ifdef __cplusplus
}
#endif

#endif
