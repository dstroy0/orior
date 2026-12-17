// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// msq_internal.h: what the modules of the cross share. They are its includes, the bounds of a run and a question, and
// the control operations. Also the listing, question, reader, registers, distinct and frame structures, and the run and
// the reader given. Last, the functions one module reads from another.
#ifndef MSQ_INTERNAL_H
#define MSQ_INTERNAL_H

#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../lstar/interface/interface.h"
#include "embed_atomic.h"

#if defined(_WIN32)
#include <windows.h>
#else
#include "../../../../../../includes/platform/posix/posix_kernel.h"
#endif

// a NOP for the architecture: put in place of an instruction the vendor calls illegal so the run reads past it. The
// instruction it is in for is already blocked; its own reading is never used
static const unsigned char s_nop[16] = {0x18u, 0x79u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u,
                                        0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0xc0u, 0x0fu, 0x00u};

// the operations that transfer control or wait, which a question's position must never be (cubin_safe.c, the same list)
static const char *const s_control[] = {"BRA",   "BRX",   "JMP",  "JMX",      "CALL",   "RET",   "EXIT",   "BSSY",
                                        "BSYNC", "BREAK", "BMOV", "WARPSYNC", "YIELD",  "BAR",   "DEPBAR", "NANOSLEEP",
                                        "BPT",   "RTT",   "KILL", "RPCMOV",   "RETIRE", "PMTRIG"};

// the max registers a reading names, past the max a kernel allots and the widest operand past it
#define MSQ_REGISTERS 512u

// the max registers a kernel allots a thread, R254 the highest a field names short of RZ
#define MSQ_ALLOTTED_MAX 255u

// the value of a register field that names RZ, the register that reads zero and keeps no write
#define MSQ_REGISTER_RZ 255ULL

// The place of UR0 in a register set. The uniform registers come after every general register that a reading names,
// R254 and the widest operand past it
#define MSQ_UNIFORM_FIRST 384u

// the value of a uniform register field that names URZ, the uniform register that reads zero and keeps no write
#define MSQ_UNIFORM_RZ 63ULL

// the bytes that the vendor prints for one instruction of a raw run, one line with its offset and its text. A line
// of the vendor is at max 84 bytes. A reading that prints more grows its room (msq_read)
#define MSQ_PRINTED_INSTRUCTION 256ULL

// the bytes that the vendor prints around the instructions of a raw run: its header lines and the message of a stop
#define MSQ_PRINTED_HEAD 4096ULL

static const char s_illegal_why[] = "the vendor reads an illegal instruction our gate's key passed";

// the reading of a position. It is none where the vendor printed no instruction at its offset, and illegal for an
// illegal one. Else it is its operation and its text past the guard
typedef enum
{
    MSQ_NONE = 0,
    MSQ_READ = 1,
    MSQ_ILLEGAL = 2
} MsqType;

typedef struct
{
    MsqType type;
    char operation[48];
    const char *body;
} MsqReading;

// one instruction of a listing: its offset, its text as printed, and that text past its guard. Both are in the own copy
// of the listing of what the vendor printed
typedef struct
{
    unsigned long long offset;
    const char *raw;
    const char *body;
} MsqLine;

// A listing: its instructions, and the one copy of the vendor's text they lie in. A listing that is a view of the
// lines of another, a piece of one reading, owns no room and no text of its own
typedef struct
{
    MsqLine *lines;
    size_t count;
    size_t room;
    char *text;
} MsqListing;

// a run of bytes in the run, or of memory of the program's own
typedef struct
{
    const unsigned char *bytes;
    unsigned long long size;
} MsqBytes;

// a question: the stem of its answers, the name of its code, its position, and the registers that its kernel allots.
// Then the bytes of a thread's case and of its record, 0 where the list gives none. Then the bytes of the shared
// region, the threads and blocks of its launch, and the places that the teacher composed from the probe on. Each is 0
// where the list gives none. Then the code of its container, and its probe instruction as the part would get it, where
// the code holds the probe
typedef struct
{
    char stem[256];
    char code_name[256];
    unsigned long long place;
    unsigned int registers;
    unsigned long long case_bytes;
    unsigned long long record_bytes;
    unsigned long long shared_bytes;
    unsigned int threads;
    unsigned int blocks;
    unsigned int composed_places;
    MsqBytes code;
    int placed;
    unsigned char word[16];
    size_t word_index;
    size_t whole_index;
    size_t tail_index;
    size_t prefix_index;
    size_t piece_index;
    size_t piece_key[2];
} MsqQuestion;

// A reader of raw runs. The tables of the vendor print each run as its disassembler prints it (msq_tables_printed). A
// reader with `vendor` set runs the disassembler itself, and the capture of the known answers is its one use. It has
// the stream that its runs go as, and the run that it now gives. Then the output that came back to it, and the count
// of runs that it read. `ident` keeps apart the blob names of readers that run at once, and `stream` their streams
typedef struct
{
    unsigned int ident;
    unsigned int stream;
    int vendor;
    unsigned long long calls;
    unsigned char *raw;
    size_t raw_size;
    size_t raw_room;
    char *output;
    unsigned long long output_room;
    unsigned long long output_size;
} MsqReader;

// a set of general registers, a bit a register
typedef struct
{
    unsigned long long bits[MSQ_REGISTERS / 64u];
} MsqRegisters;

// A set of distinct runs of bytes. The caller puts every run first, with the place that its index goes to. One sort
// then finds the distinct ones (msq_distinct_sorted). `items` holds them in the order of their first puts
typedef struct
{
    MsqBytes *items;
    size_t count;
    MsqBytes *put;
    size_t **index;
    size_t put_count;
    size_t room;
} MsqDistinct;

// The reading of a frame, the code of a question with its probe put to a NOP where it holds one. It has the place of
// every instruction that the vendor calls illegal. Then the listing that the vendor reads after each of those goes to a
// NOP. `readable` is 0 where the vendor stopped at no instruction that it named, and no encoding can block the frame
typedef struct
{
    unsigned long long *illegal;
    size_t illegal_count;
    MsqListing listing;
    int readable;
} MsqFrame;

// one piece the cross reads: a distinct position encoding, a frame, or a distinct tail, all of them read together as
// one accumulated run (msq_accumulated_read)
typedef enum
{
    MSQ_PIECE_WORD = 0,
    MSQ_PIECE_FRAME = 1,
    MSQ_PIECE_TAIL = 2
} MsqPieceType;

// where a piece is after the accumulated run: read in it, or set aside because the vendor stopped at it. Else the call
// sets it aside unread, where the vendor stopped at no address that it named
typedef enum
{
    MSQ_PIECE_READ = 0,
    MSQ_PIECE_STOPPED = 1,
    MSQ_PIECE_UNREAD = 2
} MsqPieceState;

// a piece: its type, and its index among the distinct ones of its type. Then its bytes, where it was in the last run
// read, and its state
typedef struct
{
    MsqPieceType type;
    size_t index;
    MsqBytes bytes;
    unsigned long long start;
    MsqPieceState state;
} MsqPiece;

// The pieces set aside from the accumulated run. A pool of reader threads reads each alone, at once, and each thread is
// a reader of its own. `aside` lists them by their place in `pieces`, every one put before a thread starts, and a
// thread takes the next by `next`. What each reads goes where the program stores the reading of its type. That of a
// probe encoding goes into `readings`, that of a frame into `frame_read`, and the addressed registers of a tail into
// `addressed`. `output_room` is the room of each reader's output, the room for the largest piece set aside.
//
// Each reader of a pool with `vendor` set runs the disassembler of the vendor
typedef struct
{
    const MsqPiece *pieces;
    const size_t *aside;
    size_t aside_count;
    unsigned long long output_room;
    int vendor;
    embed_atomic_usize next;
    MsqReading *readings;
    MsqFrame *frame_read;
    MsqRegisters *addressed;
    embed_atomic_u32 readers;
    embed_atomic_u64 calls;
    embed_atomic_u32 failed;
    // why the pool failed, the first reason a reader gave, NULL where it has not
    const char *why;
} MsqPool;

// what the cross records, stored as it goes: the gated list and the report. Then the lines that it reports of each
// refusal, and the refusals that the teacher reads. Then the positions that it read clear, each a line
// `<stem> <operation>`, for a conference that the gate can call
typedef struct
{
    unsigned char *gated;
    size_t gated_size;
    size_t gated_room;
    unsigned char *report;
    size_t report_size;
    size_t report_room;
    unsigned char *listed;
    size_t listed_size;
    size_t listed_room;
    unsigned char *read;
    size_t read_size;
    size_t read_room;
} MsqVerdicts;

extern QryShared *s_run;
extern const char *s_nvdisasm;
extern const char *s_architecture;
extern embed_atomic_u64 s_streamed_nanoseconds;
extern embed_atomic_u64 s_vendor_nanoseconds;

unsigned long long msq_now(void);
int msq_added(unsigned char **memory, size_t *size_used, size_t *room, const void *bytes, size_t size);
unsigned long long msq_printed_room(unsigned long long bytes);
int msq_read(MsqReader *reader, const MsqBytes *runs, size_t count);
int msq_tables_printed(MsqReader *reader, const MsqBytes *runs, size_t count);
// the bytes that the vendor's listing reads as spaces, the set that msq_space tests
#define MSQ_SPACES " \t\n\r\v\f"
int msq_space(char c);
int msq_word(char c);
size_t msq_guard_length(const char *text, size_t length);
void msq_listing_free(MsqListing *listing);
int msq_listing_read(const char *text, size_t length, MsqListing *listing);
MsqReading msq_listing_at(const MsqListing *listing, unsigned long long offset);
int msq_stopped_at(const char *text, size_t length, unsigned long long *address);
void msq_register_add(MsqRegisters *set, unsigned long long number);
int msq_addresses_added(const char *raw, MsqRegisters *set);
void msq_addresses(const MsqListing *listing, size_t first, size_t end, MsqRegisters *set);
size_t msq_first_word(const char *text, size_t *start);
int msq_register_reached(const char *body, unsigned int registers, unsigned long long *reached);
void msq_registers_written(const char *body, MsqRegisters *set);
struct TablesSetTag;
void msq_registers_encoded(const struct TablesSetTag *tables, unsigned long long low, unsigned long long high,
                           const char *body, MsqRegisters *set);
void msq_descriptors_encoded(const struct TablesSetTag *tables, const MsqBytes *piece, MsqRegisters *set);
const struct TablesSetTag *msq_tables(void);
int msq_memory(const char *body);
int msq_access_bounded(const struct TablesSetTag *tables, const MsqQuestion *question, const MsqListing *listing,
                       const char *probe, unsigned long long at, const char *body);
MsqQuestion *msq_questions_read(const unsigned char *list, unsigned long long list_size, size_t *question_count);
void msq_questions_judged(const MsqQuestion *questions, size_t question_count, const MsqFrame *piece_frames,
                          const MsqFrame *whole_frames, const MsqReading *readings, const MsqRegisters *addressed,
                          MsqVerdicts *verdicts, size_t *gated_count, size_t *unread);
void msq_composed_after(const MsqQuestion *question, const MsqListing *listing, MsqRegisters *set);
void msq_composed_read(const struct TablesSetTag *tables, const MsqQuestion *question, const MsqListing *listing,
                       const char *probe, char *why, size_t room, unsigned long long *refused_at);
int msq_distinct_made(MsqDistinct *set, size_t max);
void msq_distinct_put(MsqDistinct *set, const MsqBytes *item, size_t *index);
int msq_distinct_sorted(MsqDistinct *set);
void msq_distinct_free(MsqDistinct *set);
int msq_illegal_found(const char *text, size_t length);
void msq_pool_worker(void *argument);
unsigned int msq_processors(void);
int msq_pool_ran(MsqPool *pool);
int msq_accumulated_read(MsqReader *reader, MsqPiece *pieces, size_t count, MsqListing *listing);
int msq_tables_read(void);
int msq_vendor_reads(const MsqBytes *piece);
void msq_pieces_cut(MsqListing *listing, const MsqPiece *pieces, size_t count, MsqReading *readings, MsqFrame *frames,
                    MsqRegisters *addressed);
int msq_frame_read(MsqReader *reader, const MsqBytes *frame, MsqFrame *read);
void msq_frame_free(MsqFrame *read);
int msq_control_read(const char *body);
void msq_clear_reported(MsqVerdicts *verdicts, const MsqQuestion *question, const char *body,
                        const unsigned char *encoding);
unsigned int msq_clearing(unsigned long long reached);
void msq_gate_reported(MsqVerdicts *verdicts, const MsqQuestion *question, const unsigned char *encoding,
                       const char *why, unsigned int clearing);
void msq_stem(const char *name, char *stem, size_t room);
void msq_extension_put(const char *name, const char *extension, char *put, size_t room);

#endif
