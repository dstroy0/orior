// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform.h: the boundary between a program and its system. Every call into the system goes through platform_windows.c
// or platform_posix.c of this folder, and through nothing else. The model above this boundary includes no header of the
// C library and no header of the system.
//
// A program runs in one order: the process, the resource acquisitions, the callers, and the ephemeral work last.
// platform_open is the process stage. It places the one pool of the program over pages that the system gives. Every
// cell of the program comes from that pool. It also positions the block of fixed parts beside the pool.
//
// A module takes its resources from the pool on the persistent tier or as movable cells. A caller gives its storage to
// the calls below it [BORROWS]. The ephemeral work is on the temporary tier or on the local stack, and it goes back
// first.
//
// This header takes plain arguments alone, and a C++ unit includes it as it is. The guard of the pool and the owners
// are in platform_pool.h, for the C model above the boundary.
#ifndef PLATFORM_H
#define PLATFORM_H
#include "platform_places.h"
#include "verba_scribo/verba_linea.h"

EMBED_BEGIN_DECLS

// the place of each owner in the list of platform_places.h, the name that a C++ unit passes in place of the owner
#define PLATFORM_OWNER_PLACE(name_, text_) platform_place_##name_,
enum
{
    PLATFORM_OWNERS(PLATFORM_OWNER_PLACE) platform_place_count
};

// The mark of a call that ends the process and never returns. The compiler and each analyzer then know that no code
// after the call runs: a check that ends the run guards the code after it. A compiler with no attribute gets no mark
#if EMBED_HAS_ATTRIBUTE(noreturn)
#define PLATFORM_NORETURN __attribute__((noreturn))
#else
#define PLATFORM_NORETURN
#endif

// the fewest bytes that the pool holds. A request for fewer gets this many
#define PLATFORM_POOL_BYTES_LEAST (64ULL << 20u)

// The program above the boundary. The platform owns main (platform_process.c): main runs the process stage, then this,
// then the end of the stage. A program defines program_main and no main. Its answer is the exit code of the process
int program_main(int argc, char **argv);

// The bytes of the pool that the program asks for as it starts, before the pool is there. A program defines this call
// where a setting of its own or a word of its command line sizes its pool. It reads the `count` words of `words`, the
// words that program_main then takes, and takes no cell. The platform's own call gives the bytes of
// library_pool_bytes
unsigned long long program_pool_bytes(int count, char **words);

// The bytes of the pool that a library of the program asks for, where the program defines no call of its own. A
// library that every one of its programs needs at a size defines this call. The platform's own call gives 0, the
// fewest bytes that it places
unsigned long long library_pool_bytes(void);

// the process stage, which main runs. The pool of `bytes`, at least
// PLATFORM_POOL_BYTES_LEAST, goes over pages from the system, with the regions of the temporary tier beside it. The
// movable option and the parts of the block take their places after it. 1, or 0 where
// the system gives no pages. The first call places the pool, and a later call answers 1 and changes nothing
int platform_open(unsigned long long bytes);

// The end of the process stage, which main runs after program_main returns. The passes of the pool drain, the mover
// ends and the pages go back
void platform_close(void);

// A pass through the turnstiles of the pool: the lane that platform_pool_pass_entered gave the thread that holds it.
// The thread puts the record on its own stack
typedef struct
{
    unsigned int place;
} PlatformPoolPass;

// A pass taken by a thread that uses cells of the pool and that no caller waits for. A thread let go runs on after
// program_main returns, and platform_close gives the pages back under it. The answer is 1 where the pool is open. Then
// the pass holds it open until platform_pool_pass_left. platform_close drains each pass before it gives the pages back.
// The answer is 0 where platform_close began, and then the thread takes no cell and ends no pass
int platform_pool_pass_entered(PlatformPoolPass *pass);

// the end of a pass that platform_pool_pass_entered gave, after the thread gave back each cell that it took
void platform_pool_pass_left(const PlatformPoolPass *pass);

// 1 from platform_open to platform_close, while the pool is there. A destructor of a static runs after main returns,
// and it reads no cell where this is 0, since the cells went back with the pages
int platform_pool_placed(void);

// `length` bytes of `text` written to the output stream of the process, or to its error stream where `errors` is 1
void platform_terminal_write(int errors, const char *text, unsigned long long length);

// 1 where the output stream of the process, or its error stream where `errors` is 1, is a terminal, and 0 where it is a
// pipe or a file
int platform_terminal_is(int errors);

// the cap of a text call of MMgr that stops at the terminator alone. The text calls count the cap and never add it to a
// pointer. A cap of all ones bounds nothing
#define PLATFORM_TEXT_TO_TERMINATOR (~(embed_word)0)

// the line of the output stream: a line over the part of the block that platform_open positions. Its flush writes
// what it holds to the output stream, and so the line never fills. platform_line_out answers the same line on each call
VerbaLinea *platform_line_out(void);

// what the line of the output stream holds, written to the output stream, and the line emptied
void platform_line_flushed(void);

// the end of one write to the line of the output stream. Where the output stream is a terminal, what the line holds
// goes out, as a reader watches it. Where the stream is a pipe or a file, the line keeps it until it fills or the
// process ends
void platform_line_out_ended(void);

// Each later write to the line of the output stream goes out at its end, on a pipe or a file as on a terminal. A
// program whose reader follows its output as it runs asks for this, as setvbuf of stdout asks the C library
void platform_line_out_every_write(void);

// `length` bytes of `bytes` written to the line of the output stream as one write, which platform_line_out_ended
// ends. The answer is the count of bytes the line took, `length` where every byte went
unsigned long long platform_line_out_put(const char *bytes, unsigned long long length);

// ---- cells ----

// A cell of `bytes` from the pool, counted to the owner at `place`. An ephemeral cell is on the temporary tier and goes
// back before the work that took it ends. Any other cell is a resource on the persistent tier. EMBED_NULL where the
// pool cannot meet the bytes [RETURNS OWNERSHIP]
void *platform_cell_taken(unsigned long long bytes, unsigned int place, int ephemeral);

// The bytes of a pool that a cell of `bytes` takes. That is its header word and its owner word, then its payload
// rounded up to a word, with one word for a cell of 0. The host pool and the pool of the device both count so
unsigned long long platform_cell_bytes(unsigned long long bytes);

// a cell given back to the pool by the owner that took it. Nothing goes back where the cell is EMBED_NULL or after
// platform_close [TAKES OWNERSHIP]
void platform_cell_released(void *cell, unsigned int place);

// a cell of `count` elements of `size` bytes each, every byte 0, as calloc gives one. EMBED_NULL where the product of
// `count` and `size` passes an unsigned long long, or where the pool cannot meet the cell
void *platform_cell_cleared(unsigned long long count, unsigned long long size, unsigned int place, int ephemeral);

// A cell grown to `bytes`. A new cell of that size comes from the same tier. The first `held` bytes of the old cell go
// into it, and the old cell goes back. EMBED_NULL where the pool cannot meet the bytes, and the old cell is then as it
// was [TAKES OWNERSHIP] [RETURNS OWNERSHIP]
void *platform_cell_grown(void *cell, unsigned long long held, unsigned long long bytes, unsigned int place,
                          int ephemeral);

// ---- a movable cell ----

// A movable cell of `bytes` from the pool, counted to the owner at `place`. It is a resource that the program keeps,
// and a move of the pool can move it, which leaves no hole behind. The caller reads and writes it through the calls
// below, by its handle alone. EMBED_NULL where the pool cannot meet the bytes [RETURNS OWNERSHIP]
const void *platform_movable_taken(unsigned long long bytes, unsigned int place);

// `count` bytes of `from` written into the movable cell at `offset`: 1, or 0 where the span passes the cell
int platform_movable_written(const void *cell, unsigned long long offset, const void *from, unsigned long long count);

// `count` bytes of the movable cell at `offset` read into `into`: 1, or 0 where the span passes the cell
int platform_movable_read(const void *cell, unsigned long long offset, void *into, unsigned long long count);

// 1 where the `count` bytes of the movable cell at `offset` are the `count` bytes at `bytes`
int platform_movable_same(const void *cell, unsigned long long offset, const void *bytes, unsigned long long count);

// a movable cell given back by the owner that took it. Nothing goes back where the cell is EMBED_NULL or after
// platform_close [TAKES OWNERSHIP]
void platform_movable_released(const void *cell, unsigned int place);

// ---- a text that grows ----

// the tiers of a text's cell: the persistent tier, the temporary tier, and a movable cell
#define PLATFORM_TIER_PERSISTENT 0
#define PLATFORM_TIER_TEMPORARY 1
#define PLATFORM_TIER_MOVABLE 2

// the bytes that the line of a movable text holds before each flush
#define PLATFORM_TEXT_STAGE_BYTES 1024u

// A text in one cell of the pool, written through `line` with the entries of verba_linea.h. The cell starts small, and
// the flush of the line doubles it toward `max` bytes as the writes come. Past `max` the line fills, as a line with no
// flush fills. On the persistent or the temporary tier the text is whole in `cell`, terminated.
//
// A text on the movable tier holds its bytes in a movable cell, which a move of the pool can move. Its line writes into
// `stage`, and each flush puts the stage into the cell after the bytes before it. A grown cell is a new movable cell,
// and the old cell goes back. A text that grows to megabytes takes this tier, because its old cells leave no holes.
// `movable` names that cell, and `view` is the last copy that platform_text_bytes gave
typedef struct
{
    char *cell; // The cell of the text, EMBED_NULL on the movable tier [BORROWS].
    const void *movable;
    char *view;
    unsigned long long capacity; // The bytes of the cell.
    unsigned long long max;      // The bytes that the cell grows to at max.
    unsigned int place;          // The place of the owner of the cell.
    int tier;                    // PLATFORM_TIER_PERSISTENT, PLATFORM_TIER_TEMPORARY or PLATFORM_TIER_MOVABLE.
    VerbaLinea line;             // The line that the writes go through.
    char stage[PLATFORM_TEXT_STAGE_BYTES];
} PlatformText;

// the text begun on `tier`, empty, before its first write
void platform_text_begun(PlatformText *text, unsigned long long max, unsigned int place, int tier);

// the bytes that the text holds, the terminator not among them
unsigned long long platform_text_size(const PlatformText *text);

// The bytes of the text, terminated [BORROWS]. For a movable text they are a copy in a cell of the temporary tier.
// The text holds that copy until its next read, reset, cut or end. EMBED_NULL where the pool cannot meet the copy
const char *platform_text_bytes(PlatformText *text);

// `count` bytes of the text from `offset`, copied into `into` [BORROWS]. A movable text gives them from its cell and
// its stage, with no copy of the whole text. 1, or 0 where the span passes the text's size or the pool cannot read the
// cell
int platform_text_read(const PlatformText *text, unsigned long long offset, void *into, unsigned long long count);

// `count` bytes from `from` written over the text's bytes at `offset`, in its cell and its stage, the size the same. 1,
// or 0 where the span passes the text's size or the pool cannot write the cell
int platform_text_rewritten(PlatformText *text, unsigned long long offset, const void *from, unsigned long long count);

// the text emptied, with its cell kept at the size that it grew to
void platform_text_reset(PlatformText *text);

// the text cut to its first `size` bytes, where it holds more, the next write after them
void platform_text_cut(PlatformText *text, unsigned long long size);

// the cell of the text given back, after its last read
void platform_text_ended(PlatformText *text);

// ---- an array that grows ----

// `count` elements of `element` bytes each, in one cell of the pool. The room doubles as the count grows,
// and each element past the old count starts at zero. On the persistent or the temporary tier the elements are whole
// in `cell`, in their order.
//
// An array on the movable tier holds its elements in a movable cell, which a move of the pool can move. `cell` is then
// EMBED_NULL, and the calls read and write its elements by `movable` alone. A grown cell is a new movable cell that
// takes the elements a page at a time, and the old cell goes back. A table that grows across many calls takes this
// tier, because its old cells leave no holes
typedef struct
{
    void *cell;                 // The cell of the elements, EMBED_NULL on the movable tier [BORROWS].
    const void *movable;        // The movable cell of the elements, EMBED_NULL off the movable tier [BORROWS].
    unsigned long long count;   // The elements that the array holds.
    unsigned long long room;    // The elements that the cell holds.
    unsigned long long element; // The bytes of one element.
    unsigned int place;         // The place of the owner of the cell.
    int tier;                   // PLATFORM_TIER_PERSISTENT, PLATFORM_TIER_TEMPORARY or PLATFORM_TIER_MOVABLE.
} PlatformArray;

// the array begun on `tier`, empty, with no cell until its first element
void platform_array_begun(PlatformArray *array, unsigned long long element, unsigned int place, int tier);

// The array grown or cut to `count` elements, each new element zero. 1, or 0 where the pool cannot meet the room, and
// the array is then as it was
int platform_array_counted(PlatformArray *array, unsigned long long count);

// The element at `value`, `element` bytes of it, put after the last. 1, or 0 where the pool cannot meet the room
int platform_array_appended(PlatformArray *array, const void *value);

// the element at `at`, or EMBED_NULL past the count or on the movable tier [BORROWS]
void *platform_array_at(const PlatformArray *array, unsigned long long at);

// The element at `at` copied into `into`, `element` bytes of it, on any tier. 1, or 0 past the count or where the pool
// cannot read the cell
int platform_array_read(const PlatformArray *array, unsigned long long at, void *into);

// The element at `at` made the `element` bytes at `from`, on any tier. 1, or 0 past the count or where the pool cannot
// write the cell
int platform_array_written(PlatformArray *array, unsigned long long at, const void *from);

// the cell of the array given back, after its last read, and the array empty
void platform_array_ended(PlatformArray *array);

// ---- the system ----

// The value of the environment variable `name` into `out` of `capacity` bytes, terminated. The answer is its length,
// or 0 where the process has no such variable, where its value is empty, or where the value does not fit
unsigned long long platform_environment(const char *name, char *out, unsigned long long capacity);

// The environment variable `name` set to `value`, for this process and the programs that it runs from now on. The
// answer is 1, or 0 where the system refused
int platform_environment_set(const char *name, const char *value);

// The language of the person at the machine as a BCP 47 tag, such as en-US, into `out` of `capacity` bytes,
// terminated. Windows gives the locale of the user. A POSIX system gives the first of LC_ALL, LC_MESSAGES and LANG
// that has a value. The call cuts off its encoding and makes its underscore a hyphen. The answer is the tag's length,
// or 0 where the system names none or the tag does not fit
unsigned long long platform_locale(char *out, unsigned long long capacity);

// a handler of a signal, which hears the number of the signal
typedef void (*PlatformSignalHandler)(int number);

// The numbers of the signals that a handler hears or that a program ends by. They are an interrupt from the terminal,
// an abort and a fault of an address. They are also a fault of arithmetic, an instruction that is not one, and a trap.
// Each is the number that the system gives the signal. Windows numbers no trap
#define PLATFORM_SIGNAL_INTERRUPT 2
#define PLATFORM_SIGNAL_ADDRESS 11
#define PLATFORM_SIGNAL_ARITHMETIC 8
#define PLATFORM_SIGNAL_INSTRUCTION 4
// the request to end that a service manager sends. Windows numbers none, and its service hears a stop of its own
#define PLATFORM_SIGNAL_TERMINATE 15
#if defined(_WIN32)
#define PLATFORM_SIGNAL_ABORT 22
#define PLATFORM_SIGNAL_TRAP 0
#else
#define PLATFORM_SIGNAL_ABORT 6
#define PLATFORM_SIGNAL_TRAP 5
#endif

// The signal `number` heard by `handler` from now on, as signal sets it. SIG_IGN ignores the signal, and SIG_DFL
// gives it back to the system. The answer is the handler before, as signal answers it
PlatformSignalHandler platform_signal_handled(int number, PlatformSignalHandler handler);

// the bytes of the buffer that a value of the environment goes into, and of one that a search path goes into
#define PLATFORM_ENVIRONMENT_BYTES 4096u
#define PLATFORM_ENVIRONMENT_PATH_BYTES 32768u

// the bytes of a buffer that one path of a file goes into, its terminator among them
#define PLATFORM_PATH_BYTES 4096u

// the separator that this system writes between the folders of a path, as a text of one byte
const char *platform_separator(void);

// the byte that this system writes between the folders of a list of folders, as the PATH holds them
char platform_list_separator(void);

// the size of the file at `path` into `bytes`: 1, or 0 where the system cannot open the file
int platform_file_size(const char *path, unsigned long long *bytes);

// The time of the last write of the file at `path` into `microseconds`, in microseconds of the calendar since
// 1970: 1, or 0 where the system has no file there
int platform_file_modified(const char *path, unsigned long long *microseconds);

// The bytes of the file at `path` into `out`, at max `capacity` of them, with their count in `bytes`. 1 where the whole
// file fit, 0 where the system cannot read it or it does not fit
int platform_file_read(const char *path, void *out, unsigned long long capacity, unsigned long long *bytes);

// `count` bytes of the file at `path` from its byte `from` read into `out`, their count into `got`. A read past the
// file's end gives fewer. 1, or 0 where the system cannot open the file
int platform_file_read_at(const char *path, unsigned long long from, void *out, unsigned long long count,
                          unsigned long long *got);

// `count` bytes of the file at `path` from its byte `from` read into `out`, their count into `got`. The read goes past
// the system's cache of files. Thus a large read does not push other files out of the cache. A read past the file's
// end gives fewer. 1, or 0 where the system cannot open the file or a read fails
int platform_file_read_uncached(const char *path, unsigned long long from, void *out, unsigned long long count,
                                unsigned long long *got);

// `count` bytes of `data` written to the file at `path`, which the call makes or replaces: 1 where every byte went
int platform_file_written(const char *path, const void *data, unsigned long long count);

// `count` bytes of `data` written into the file at `path`, which is there already, from its byte `at` on. The file
// keeps its other bytes, and grows where the write runs past its end. A writer that puts pieces of a file in an order
// of its own thus holds one piece at a time. 1 where every byte went
int platform_file_written_at(const char *path, unsigned long long at, const void *data, unsigned long long count);

// the file at `path` mapped whole, for a read where it lies, with its size in `*size`. The result is its bytes, or
// EMBED_NULL where the call cannot map it. A file of no bytes maps to bytes of none
const unsigned char *platform_file_mapped(const char *path, unsigned long long *size);

// the `size` bytes at `bytes` that platform_file_mapped mapped, let go
void platform_file_unmapped(const unsigned char *bytes, unsigned long long size);

// `count` bytes of `data` written after the end of the file at `path`, which is there already. The return is 1 where
// every byte went, and 0 where no file is there or a write failed
int platform_file_appended(const char *path, const void *data, unsigned long long count);

// the answers of platform_file_relocated: the file moved, the system refused, and the two paths on two volumes
#define PLATFORM_MOVE_FAILED 0
#define PLATFORM_MOVE_DONE 1
#define PLATFORM_MOVE_ACROSS 2

// The file or the folder at `from` moved to `to`, in place of any file there. The answer is PLATFORM_MOVE_DONE where
// the move succeeds. It is PLATFORM_MOVE_ACROSS where the two paths are on two volumes and the system moves no file
// between them. Where the system refused for any other reason, PLATFORM_MOVE_FAILED is the answer
int platform_file_relocated(const char *from, const char *to);

// ---- a file written through its handle ----

// The host's own sizes, the fastest that its sweeps of timings found, are in platform_host.h beside this file. That
// file exists where a sweep wrote one (includes/develop/runs/sweep.c), and it sets the sizes that it names. The rest
// take the values below
#if defined(__has_include)
#if __has_include("platform_host.h")
#include "platform_host.h"
#endif
#endif

// the max bytes one write call puts in a file, at max a gibibyte, which a DWORD counts
#ifndef PLATFORM_FILE_PIECE_BYTES
#define PLATFORM_FILE_PIECE_BYTES (1ULL << 30u)
#endif

// the file at `path`, made anew: its handle, or -1 where the make failed
long long platform_file_made(const char *path);

// `size` bytes at `bytes` written at the end of the file `file`, PLATFORM_FILE_PIECE_BYTES at max a call: 1, or 0
// where they did not all go
int platform_file_put(long long file, const unsigned char *bytes, unsigned long long size);

// the bytes written to the file sent to the storage device: 1, or 0 where the device did not take them
int platform_file_durable(long long file);

// the file sent to the storage device and closed: 1, or 0 where either failed
int platform_file_closed(long long file);

// The file at `beside` put in the place of the file at `placed`, whole, with its folder on the disk. The result is 1,
// or 0 where the move failed, and the call then takes the file at `beside` away
int platform_file_placed(const char *beside, const char *placed);

// ---- a file as a stream ----

// the bytes a file holds between the program and the system
#define PLATFORM_FILE_BUFFER_BYTES 16384u

// the answer of a write or a read of a file that did not go, as EOF is the C library's
#define PLATFORM_FILE_END (-1)

// A file open as a stream. A file written holds a line of MMgr over its buffer, and the line passes the buffer to the
// system as it fills. A file read holds the bytes it read last in the same buffer. A text file has a mode with no b.
// On Windows it writes a line's end as two bytes and reads the two back as one, as the C library does there. A file
// open for update both reads and writes: a write turns it to a file written, and a read to a file read
typedef struct
{
    VerbaLinea line;           // The line of a file written.
    unsigned long long handle; // The file of the system.
    int writing;               // One for a file written, and 0 for a file read.
    int text;                  // One for a text file on Windows.
    int update;                // One for a file open for update, with a + in its mode.

    int failed;          // One once a write or a read of the system failed.
    int ended;           // One once a read met the end of the file.
    embed_word held;     // The bytes of the buffer that a read holds.
    embed_word taken;    // The bytes of those that the program took.
    VerbaLinea *through; // The line that the file writes through in place of its own, or EMBED_NULL.
    char refused[1];     // The one byte of the line of a file read. It holds the terminator and no write.
    char buffer[PLATFORM_FILE_BUFFER_BYTES];
} PlatformFile;

// The file at `path` open in `mode`. An r reads it, a w writes it made new, and an a writes after its end. A + after
// any of them opens the file for update, which reads it and writes it too, as fopen does. A b after any of them reads
// or writes its bytes as they are, before or after the +. The answer is the file, a cell of the pool, or EMBED_NULL
// where the mode is none of these or the system refused. The caller seeks between a write and a read of a file for
// update, in either order, as the C library requires
PlatformFile *platform_file_open(const char *path, const char *mode);

// The input stream of the process open as a file read. Its bytes come as they are where `binary` is 1, and as text as
// stdin reads it otherwise. The answer is the file, a cell of the pool. It is EMBED_NULL where the process has no input
// stream or the pool cannot meet the cell
PlatformFile *platform_file_input(int binary);

// The output stream of the process open as a file written, its bytes as they are. It writes through the line of the
// output stream, and its writes and those of platform_line_out go out in the order of the program. It is one file
// for the process, which each call answers. Its close flushes it and keeps it, with the stream open
PlatformFile *platform_file_output(void);

// What a file written holds goes to the system, and then the file closes and its cell goes back. The answer is 0, or
// PLATFORM_FILE_END where a write or the close failed. EMBED_NULL is no file and answers PLATFORM_FILE_END
int platform_file_close(PlatformFile *file);

// the line of a file written, which a program writes the file through [BORROWS]
VerbaLinea *platform_file_line(PlatformFile *file);

// `count` items of `size` bytes from `bytes` written to the file: the count of whole items that went, as fwrite answers
embed_word platform_file_write_items(const void *bytes, embed_word size, embed_word count, PlatformFile *file);

// at max `count` items of `size` bytes read into `out`: the count of whole items read, as fread answers
embed_word platform_file_read_items(void *out, embed_word size, embed_word count, PlatformFile *file);

// the next byte of the file read, as unsigned, or PLATFORM_FILE_END at its end or where the read failed, as fgetc
// answers
int platform_file_char_get(PlatformFile *file);

// the bytes that the file took so far, for platform_file_written_since
unsigned long long platform_file_mark(PlatformFile *file);

// The bytes that the file took since `mark`, as fprintf answers for the writes between. The answer is -1 where a write
// of the file failed
int platform_file_written_since(PlatformFile *file, unsigned long long mark);

// a terminated text written to the file: 0, or PLATFORM_FILE_END where it did not go, as fputs answers
int platform_file_text_put(const char *text, PlatformFile *file);

// one byte written to the file: the byte, or PLATFORM_FILE_END where it did not go, as fputc answers
int platform_file_char_put(int character, PlatformFile *file);

// Bytes read into `out` up to a line's end, which it keeps, or `capacity` less one of them, and a terminator after
// them. The answer is `out`, or EMBED_NULL where the read met the end of the file or failed before any byte, as fgets
// answers
char *platform_file_text_read(char *out, int capacity, PlatformFile *file);

// what a file written holds passed to the system: 0, or PLATFORM_FILE_END where it did not go, as fflush answers
int platform_file_flush(PlatformFile *file);

// the three places that a move of a file counts from: the start, the place now and the end. SEEK_SET, SEEK_CUR and
// SEEK_END name the same three
#define PLATFORM_FILE_FROM_START 0
#define PLATFORM_FILE_FROM_HERE 1
#define PLATFORM_FILE_FROM_END 2

// The place of the file moved to `offset`, as fseek moves it. A `whence` of PLATFORM_FILE_FROM_START counts from the
// start, PLATFORM_FILE_FROM_HERE from the place now and PLATFORM_FILE_FROM_END from the end. The answer is 0, or -1
// where the system refused. The end of the file is no longer met after a move
int platform_file_seek(PlatformFile *file, long long offset, int whence);

// ---- the fields of a text or of a file ----

// the bytes of the longest field that a read of a file takes, its terminator among them
#define PLATFORM_FIELD_BYTES 256u

// A text or a file read a field at a time, as a program reads the fields of a line of numbers and words. Each read
// skips the whitespace before its field. A field of a file is a run of bytes up to the next whitespace. A read of a
// number or a word there takes the whole run. A text reads a number up to its last digit, and a word up to the next
// whitespace
typedef struct
{
    const char *at;                 // The next byte of the text, where `file` is EMBED_NULL [BORROWS].
    PlatformFile *file;             // The file, or EMBED_NULL for a text [BORROWS].
    char run[PLATFORM_FIELD_BYTES]; // The last run of bytes of the file.
} PlatformFields;

// the fields of a terminated text, from its start: 1
int platform_fields_text(PlatformFields *fields, const char *text);

// the fields of a file, from its place now: 1
int platform_fields_file(PlatformFields *fields, PlatformFile *file);

// The next word in `word`, terminated: 1, or 0 where no word comes or the word does not fit in `room` bytes. A
// EMBED_NULL `word` skips the word
int platform_field_word(PlatformFields *fields, char *word, embed_word room);

// the next number of base 10 in `*value`, which an EMBED_NULL `value` skips: 1, or 0 where none comes or it passes the
// type
int platform_field_i32(PlatformFields *fields, int *value);
int platform_field_u32(PlatformFields *fields, unsigned int *value);
int platform_field_i64(PlatformFields *fields, long long *value);
int platform_field_u64(PlatformFields *fields, unsigned long long *value);

// The next number of base 16 in `*value`, of at max `digits_most` digits where that is not 0: 1, or 0 where none comes
// or it passes 32 bits
int platform_field_hex(PlatformFields *fields, unsigned int *value, unsigned int digits_most);

// the next number with a point or an exponent in `*value`: 1, or 0 where none comes
int platform_field_double(PlatformFields *fields, double *value);

// The bytes of `text` next. Each whitespace of `text` matches any whitespace that comes, or none, and each other byte
// matches itself. On a file each word of `text` matches the next run. 1, or 0 where a byte does not match
int platform_field_text(PlatformFields *fields, const char *text);

// 1 where the text holds no byte after the fields read
int platform_fields_ended(const PlatformFields *fields);

// the place of the file, as ftell answers it: the bytes before the next write or read, or -1 where the system refused
long long platform_file_tell(const PlatformFile *file);

// 1 once a write or a read of the file failed, as ferror answers
int platform_file_failed(const PlatformFile *file);

// 1 once a read met the end of the file, as feof answers
int platform_file_ended(const PlatformFile *file);

// the file at `path` removed: 1, or 0 where the system refused or no file was there
int platform_file_removed(const char *path);

// the empty folder at `path` removed: 1, or 0 where the system refused or no empty folder was there
int platform_folder_removed(const char *path);

// the folder at `path` made: 1 where it is there after the call, made now or before
int platform_folder_made(const char *path);

// 1 where `path` names a folder
int platform_folder_is(const char *path);

// Each folder along `path` made where it is not there, the last one `path` itself. `mode` holds the permission bits of
// POSIX that each folder made takes, which the umask narrows. A folder made on Windows takes the rights of the folder
// above it. 1 where the last folder is there after the call
int platform_folders_made(const char *path, unsigned int mode);

// A call that hears one entry of a folder: its name, terminated, and 1 where the entry is a folder itself
typedef void (*PlatformFolderEntry)(void *context, const char *name, int folder);

// Each entry of the folder at `path` heard by `each` with `context`, in the order that the system gives them, with
// "." and ".." left out. The answer is 1, or 0 where `path` is no folder that the system opens
int platform_folder_listed(const char *path, PlatformFolderEntry each, void *context);

// the number of the last error of the system in this thread: errno on POSIX, and the last error of Windows
int platform_error_last(void);

// the number that the system gives the process
unsigned long long platform_process_id(void);

// the monotonic clock of the system in nanoseconds, from a start that the system chooses
unsigned long long platform_clock_ns(void);

// the clock of the calendar: the whole seconds since the start of 1970, UTC, as time answers them
unsigned long long platform_epoch_seconds(void);

// the clock of the calendar in microseconds since the start of 1970, UTC
unsigned long long platform_epoch_microseconds(void);

// The date and the time of the local clock of the system. The year is in full. The hour, the minute and the second
// count from 0, and each other field from 1
typedef struct
{
    unsigned int year;
    unsigned int month;
    unsigned int day;
    unsigned int hour;
    unsigned int minute;
    unsigned int second;
} PlatformCalendar;

// The element of `count` elements of `size` bytes at `base` that `order` reads as equal to `key`, by halves of the
// elements. The elements stand in the order of `order`, as bsearch takes them. EMBED_NULL where no element is equal
const void *platform_sorted_found(const void *key, const void *base, embed_word count, embed_word size,
                                  int (*order)(const void *key, const void *element));

// the date and the time of the local clock now, in `*calendar`: 1, or 0 where the system gives none
int platform_calendar_read(PlatformCalendar *calendar);

// the processors that the system runs threads on, 1 at the fewest
unsigned int platform_processors(void);

// The logical processors of each core as one mask each, into `cores`, `capacity` of them at most. Only the first
// sixty-four processors count. The answer is the count of cores that the call read, 0 where the system gives none
unsigned int platform_processor_cores(unsigned long long *cores, unsigned int capacity);

// The thread that calls asleep for `milliseconds`, at the least. A pause of 0 gives the processor up to any thread
// that waits for it, and the thread runs again at once where none waits
void platform_paused(unsigned long long milliseconds);

// the bytes that the system's handle of a worker takes at max
#define PLATFORM_WORKER_HANDLE_BYTES 16u

// A thread of the system that the program starts and then waits for. The caller holds the worker from its start to
// its wait, and the thread reads it in that time
typedef struct
{
    void (*run)(void *context);                                        // The call that the thread runs.
    void *context;                                                     // What the call reads [BORROWS].
    int running;                                                       // One from the start to the wait.
    EMBED_ALIGN(8) unsigned char handle[PLATFORM_WORKER_HANDLE_BYTES]; // The handle of the system.
} PlatformWorker;

// The worker started on run(context). The answer is 1, or 0 where the system refused the thread
int platform_worker_started(PlatformWorker *worker, void (*run)(void *context), void *context);

// The wait for the worker to end, and its handle given back. A worker that does not run is no wait
void platform_worker_joined(PlatformWorker *worker);

// the workers of one run of items at max, with the thread of the call as one of them
#define PLATFORM_EACH_WORKERS 256u

// The work on each of `items` items, on `workers` threads at most, with the thread of the call as one of them. Each
// thread takes the next item from one counter until none remains or the work gives 0 for an item. A thread that the
// system refuses leaves its share to the others. The answer is 1, or 0 where the work gave 0
int platform_each(unsigned long long items, unsigned long long workers,
                  int (*work)(void *context, unsigned long long item), void *context);

// the hooks that platform_close runs most allowed
#define PLATFORM_CLOSE_HOOKS 32u

// A hook that platform_close runs before it gives the pool back, as atexit runs one. The hooks run in the reverse
// order of the calls. The answer is 1, or 0 where PLATFORM_CLOSE_HOOKS are there already or the hook is EMBED_NULL
int platform_at_close(void (*hook)(void));

// The pages of the pool kept past platform_close, until the process ends. A caller that gave a device the map of pages
// of the pool, and that cannot take the map back, makes this call. The device can then still write those pages. Pages
// that go back to the system can go to the heap of the system
void platform_pool_pages_kept(void);

// The process ended with `code` as its exit code, as exit ends it. platform_close runs first, with its hooks. The
// line goes out and the pool goes back
PLATFORM_NORETURN void platform_process_ended(int code);

// the process ended at once, as abort ends it: no call of platform_at_close runs, and no stream flushes
PLATFORM_NORETURN void platform_process_aborted(void);

// The library at `name` loaded, by the search of the system where the name holds no folder. The handle, or EMBED_NULL
// where the system cannot load it
void *platform_library_opened(const char *name);

// the address of the symbol `name` in a loaded library, or EMBED_NULL where the library holds no such symbol
void *platform_library_symbol(void *library, const char *name);

// a loaded library given back to the system
void platform_library_closed(void *library);

// The path of the module that holds the platform into `path`, which holds `room` bytes. That is the program, or the
// library that the build links the platform into. Its length, or 0 where the system gives none or the room is short
embed_word platform_module_path(char *path, embed_word room);

// The path of the program that this process runs into `path`, which holds `room` bytes, as UTF-8. Its length, or 0
// where the system gives none or the room is short
embed_word platform_program_path(char *path, embed_word room);

// The program `arguments[0]` run with the arguments after it, up to the EMBED_NULL that ends them. Its output and its
// errors go to the file at `log`, which the call makes or replaces. The answer is its exit code, or -1 where it did not
// start
long platform_program_run(const char *const *arguments, const char *log);

// The program `arguments[0]` run with the arguments after it, as platform_program_run runs it, in the folder `folder`,
// or in the folder of this process where `folder` is EMBED_NULL. Its output goes to the file at `output`, and its
// errors to the file at `errors`, or to `output` too where `errors` is EMBED_NULL. The call makes or replaces each
// file, or writes after the end of each where `append` is 1. A path of a file counts from the folder of this process.
// The answer is the exit code of the program, or -1 where it did not start
long platform_program_run_in(const char *const *arguments, const char *folder, const char *output, const char *errors,
                             int append);

// ---- a program started ----

// the levels that a thread or a program runs at. WORK is the default level. RUN is the level of a run that the reader
// waits on. GUEST is the level of a guest that runs below the work of the reader. IDLE is the level of work that runs
// only where nothing else asks to run.
//
// GUEST and IDLE are for a program that this one starts. A thread of this program takes WORK or RUN. The threads share
// the pool and the job rings, and the proofs of those need a fair scheduler. A busy system stops a thread of a lower
// level for seconds. Where that thread is in a pass, each thread that waits for the pass stops with it
#define PLATFORM_PRIORITY_WORK 0u
#define PLATFORM_PRIORITY_RUN 1u
#define PLATFORM_PRIORITY_GUEST 2u
#define PLATFORM_PRIORITY_IDLE 3u

// This program put at `level`, one of the levels above. On Linux and macOS, WORK and RUN leave the program at the level
// that it started at. A rise takes a right that the program does not ask for
void platform_process_priority(unsigned int level);

// The box of a confined program, which every child of it inherits. On Linux the program reads the files beneath
// `reads`, reads and writes the files beneath `writes`, and runs the programs beneath `runs`. It also reads and runs
// the programs of the system's own folders, and it reaches no network. On macOS the box holds the writes, the runs and
// the network alike, and leaves the reads open. Each list holds whole paths, and a path that is not there grants
// nothing
typedef struct
{
    const char *const *reads;  // The folders that it reads [BORROWS].
    unsigned int read_count;   // The count of `reads`.
    const char *const *writes; // The folders that it reads and writes [BORROWS].
    unsigned int write_count;  // The count of `writes`.
    const char *const *runs;   // The folders whose programs it runs [BORROWS].
    unsigned int run_count;    // The count of `runs`.
} PlatformBox;

// a setting of the environment of a program started: `name` set to `value`, or taken out where `value` is EMBED_NULL
typedef struct
{
    const char *name;  // The name of the variable [BORROWS].
    const char *value; // Its value, or EMBED_NULL to take it out [BORROWS].
} PlatformSetting;

// A program started. `process` is the handle of its process that the system gives, and `id` its number. `out`,
// `err` and `in` are its output, its errors and its input, each a pipe end of this process, or 0 for none. `group` is
// the group that it heads, or 0: a job on Windows, or the pseudo-console of a terminal. `waited` is 1 once a wait read
// its end. `held` holds a suspended program until platform_program_resumed: its first thread on Windows, and the pipe
// that it waits on elsewhere
typedef struct
{
    unsigned long long process;
    unsigned long long id;
    unsigned long long out;
    unsigned long long err;
    unsigned long long group;
    unsigned long long in;
    unsigned long long waited;
    unsigned long long held;
} PlatformProgram;

// Where the output and the errors of a program started go:
// - APART: each on a pipe of its own, `out` and `err`.
// - JOINED: both on the one pipe `out`.
// - ALONE: the output on `out`, and the errors to nothing.
// - NONE: both to nothing.
// - OWN: both to the output and the errors of this process.
// - FILE: both to the file at `output_path`, which the start makes or replaces.
#define PLATFORM_OUTPUT_APART 0u
#define PLATFORM_OUTPUT_JOINED 1u
#define PLATFORM_OUTPUT_ALONE 2u
#define PLATFORM_OUTPUT_NONE 3u
#define PLATFORM_OUTPUT_OWN 4u
#define PLATFORM_OUTPUT_FILE 5u

// Why a start failed. The stage is PLATFORM_REFUSED_ENDS where the start could not make a pipe, the null device or the
// output file. It is PLATFORM_REFUSED_START where the system refused the program. `code` is the code that the system
// gave: an error of Windows, or an errno
#define PLATFORM_REFUSED_ENDS 1u
#define PLATFORM_REFUSED_START 2u

typedef struct
{
    unsigned int stage;
    unsigned long long code;
} PlatformRefusal;

// what one start of a program asks for
typedef struct
{
    const char *const *words;            // The program first, and EMBED_NULL after the last word [BORROWS].
    const char *folder;                  // The folder that it runs in, or EMBED_NULL for the folder of this process.
    const PlatformSetting *settings;     // The changes of its environment, after the environment of this process.
    unsigned int setting_count;          // The count of the settings.
    unsigned int priority;               // PLATFORM_PRIORITY_WORK and the rest.
    unsigned int output;                 // PLATFORM_OUTPUT_APART and the rest.
    const char *output_path;             // The file of PLATFORM_OUTPUT_FILE [BORROWS].
    int detached;                        // A job of its own on Windows, a process group of its own elsewhere.
    int windowless;                      // No console of its own on Windows, as a detached program has none.
    int outlives;                        // It outlives this process: out of every job, or in a group of its own.
    int ends_with_starter;               // Its job on Windows ends every process in it as this process ends.
    int input_piped;                     // Its input a pipe that `in` feeds, else nothing.
    int input_own;                       // Its input the input of this process, where `input_piped` is 0.
    int suspended;                       // It waits before it runs until platform_program_resumed.
    int found_on_path;                   // Its program found along PATH first on Windows, as a shell finds it.
    int fault_silent;                    // A fault ends it with no dialog of Windows to wait on.
    unsigned long long processor_mask;   // The first 64 processors that it runs on, or 0 for every processor.
    unsigned long long inherited_handle; // One more handle of this process that it takes on Windows, or 0.
    VerbaLinea *err_msg;                 // Why a start failed.
    PlatformRefusal *refusal;            // Why a start failed, as the system gave it, or EMBED_NULL.
    int confined;                        // It starts no child process: the kernel refuses each start.
    const PlatformBox *box; // Where `confined`, the box that it and each child of it run in, or EMBED_NULL.
    int link;               // It carries the link of the remote mode, and it starts in that mode too.
} PlatformStart;

// The program of `start` started, its output and its errors where `output` sends them. Where `detached`, it heads a job
// of its own on Windows with no console, and a process group of its own elsewhere. The job ends every process in it as
// this process ends. Where `outlives`, it leaves the job of this process on Windows and heads no job, and elsewhere it
// heads a process group of its own. A processor mask puts the program on those processors, and on Windows in a job of
// its own that counts its processor time. Where the caller gives `refusal` and `suspended` is 0, a program that the
// system cannot run is a failed start on every system.
//
// On Windows a process with no console window can start a program whose output and input are not its own. That program
// gets a console with no window, as a `windowless` start does.
//
// Where `confined`, the kernel refuses each child process that the program starts, and the program has no right past
// those of this process. On Windows its job holds one process at most and lets nothing break away, and the program has
// no console. On Linux a seccomp filter refuses each fork and each clone of a process, and on macOS the sandbox denies
// each fork. Threads and an exec of the program itself still run. A system with no such call refuses a confined start.
//
// Where a confined start gives a `box`, the program may start children. On Linux Landlock holds it and each child to
// the folders of the box. A kernel with no Landlock gives it a root of its own that holds only those folders, and a
// network with no device. The seccomp filter refuses each socket of IPv4, IPv6 and packets.
//
// On Windows its job holds it and each child in one pool. The job ends them all as it closes, and lets nothing break
// away. On macOS the sandbox holds its writes to the folders that the box writes and to the devices. It holds its runs
// to the folders that the box runs and to the system's own programs. It refuses each bind, connection and accept on an
// address of IPv4 or IPv6. Its reads stay as those of this process.
//
// The return is 1, or 0 with the reason given
int platform_program_started(const PlatformStart *start, PlatformProgram *program);

// The remote mode: this process starts no program from now on, and its link to a far program runs each one. Each call
// that starts a program refuses from then on: platform_program_started, platform_program_shared,
// platform_program_terminal and platform_program_run_in. A start of platform_program_started whose `link` is 1 still
// starts, as that program carries the link to the far program. A process sets the mode once, before its first thread. A
// system that starts no process of any kind, as iOS, builds with PLATFORM_STARTS_PROGRAMS 0, and its process takes the
// remote mode from the start
void platform_programs_closed(void);

// 1 where this process starts programs, and 0 in the remote mode
int platform_programs_open(void);

// the reason that a start in the remote mode gives
#define PLATFORM_PROGRAMS_CLOSED "this process starts no program: it runs in the remote mode"

// ---- the streams of the remote mode ----

// A stream is a handle of the system that reads and writes bytes and never waits. It is a local socket, or the standard
// input or output of this process, or a TCP connection. Linux and macOS give each call. Windows gives the calls of a
// TCP stream. It refuses a local socket and the standard streams, which only the far end of the remote mode needs

// A local socket that listens at `path`, in a folder that only the reader can open, its handle into `listener`. A file
// left at `path` by an ended listener goes first. 1, or 0 where the system refuses
int platform_local_listened(const char *path, unsigned long long *listener);

// The next connection that waits on `listener`, its stream into `stream`: 1, or 0 where none waits
int platform_local_accepted(unsigned long long listener, unsigned long long *stream);

// The listener at `path` joined, the stream into `stream`: 1, or 0 where none listens there
int platform_local_joined(const char *path, unsigned long long *stream);

// the process at the other end of the local socket `fd`, as the system reports it. 1 with its number in `peer`, or 0
// with 0 there where the system does not report it
int platform_socket_peer(int fd, unsigned int *peer);

// The user of the process at the other end of the local socket `fd`, as the kernel reports it: its uid on Linux and
// macOS. 1 with it in `user`, or 0 with 0 there where the system does not report it. Windows has no such socket
int platform_socket_peer_user(int fd, unsigned int *user);

// The one socket that listens, which the system's service manager made and handed to this process: systemd's on
// Linux, launchd's on macOS. 1 with it in `listening`, or 0 with -1 there where no manager handed one. Windows has no
// such socket
int platform_socket_handed(int *listening);

// The standard input, where `output` is 0, or the standard output, as a stream that never waits
unsigned long long platform_standard_stream(int output);

// At most `capacity` bytes of `stream` read into `bytes`: their count, 0 where none waits, or -1 where it ended
long long platform_stream_read(unsigned long long stream, void *bytes, unsigned long long capacity);

// At most `size` bytes of `bytes` written to `stream`: their count, 0 where it takes none now, or -1 where it ended
long long platform_stream_written(unsigned long long stream, const void *bytes, unsigned long long size);

// One stream of a wait: its handle, and whether the wait is for room to write, else for bytes to read. `ready` is 1
// after the wait where the stream is ready, or where it ended
typedef struct
{
    unsigned long long stream;
    int write;
    int ready;
} PlatformWait;

// The wait for the first of `count` streams of `waits` to be ready, `milliseconds` at most: 1, or 0 where none was
int platform_streams_waited(PlatformWait *waits, unsigned int count, unsigned long long milliseconds);

// the stream or the listener let go
void platform_stream_closed(unsigned long long stream);

// A connection begun to the TCP `port` of `host`, its stream into `stream`. The connection goes on with no wait, and
// platform_tcp_joined tells when it is open. 1, or 0 where the name gives no address or the system refuses. Each system
// gives it, and the near end of the remote mode reaches its far host by it
int platform_tcp_begun(const char *host, unsigned int port, unsigned long long *stream);

// Whether the connection of `stream` is open: 1 where it is, 0 where it still goes on, and -1 where it failed
int platform_tcp_joined(unsigned long long stream);

// A pipe made within this process, its read end into `read_end` and its write end into `write_end`. Neither end goes to
// a program that this process starts. The write end writes with no wait where `write_unwaited` is 1, and it waits as a
// program's input does where it is 0. The read end waits as a program's output does. 1, or 0 where the system refuses.
//
// The remote mode hands such a pipe to a caller in place of the ends of a program on this machine. An end has the form
// of an end of a program's record, and so every call on a program's ends takes it
int platform_pipe_pair(unsigned long long *read_end, unsigned long long *write_end, int write_unwaited);

// The end `end` of a pipe, or of a program's record, set to write with no wait. A write that finds the pipe full
// takes what fits, 0 bytes where none fits, and returns at once
void platform_pipe_unwaited(unsigned long long end);

// At most `size` bytes of `bytes` written to the write end `write_end`, of a pipe or of a program. The write waits for
// nothing where the end writes with no wait. The answer is their count, 0 where the pipe is full, or -1 where its
// reader closed it
long long platform_pipe_offered(unsigned long long write_end, const void *bytes, unsigned long long size);

// the end `end` of a pipe that platform_pipe_pair made, closed
void platform_pipe_closed(unsigned long long end);

// a suspended program let run, and `held` let go
void platform_program_resumed(PlatformProgram *program);

// How a program ended. Where `signaled` is 1, a signal ended it, and `code` is the number of the signal. Else `code`
// is its exit code, which on Windows is the status of the fault that ended it where a fault did
typedef struct
{
    int signaled;
    unsigned long long code;
} PlatformEnding;

// the wait of platform_program_ended_within that has no bound
#define PLATFORM_WAIT_FOREVER (~0ULL)

// 1 when `program` ends within `microseconds` at most, and 0 where it runs on after them. Its end stays for
// platform_program_ending to read. Thus a read of its processor time still counts it
int platform_program_ended_within(const PlatformProgram *program, unsigned long long microseconds);

// the end of `program`, waited for and read into `ending`: 1, or 0 where the wait failed
int platform_program_ending(PlatformProgram *program, PlatformEnding *ending);

// every process of the job or the group of `program` ended at once, and the program with them
void platform_program_group_killed(const PlatformProgram *program);

// Every process of the tree of `program` asked to end, and each that remains after `grace` microseconds ended by force.
// Windows has no request that a console program heeds, and there the job, or the process where it heads none, ends at
// once with `code`. The count ended by force
unsigned long long platform_program_tree_stopped(PlatformProgram *program, unsigned long long grace, unsigned int code);

// The processor time that `program` and every process under it used, in microseconds: 1, or 0 where the system cannot
// give it.
// Windows reads the job of the program, and Linux reads /proc
int platform_program_processor_time(const PlatformProgram *program, unsigned long long *microseconds);

// At max `capacity` bytes that wait in the pipe end `handle` read into `piece`, with no wait: their count. `ended` is
// 1 once the pipe is at its end
unsigned long long platform_program_read_ready(unsigned long long handle, void *piece, unsigned long long capacity,
                                               int *ended);

// The program of `start` started in a pseudo-terminal of its own, `cols` wide and `rows` tall, a terminal's shell. Its
// output and its errors come from `out`, and the keys typed go to `in`. 1, or 0 with why given
int platform_program_terminal(const PlatformStart *start, unsigned int cols, unsigned int rows,
                              PlatformProgram *program);

// The pseudo-terminal of `program` given a new size, which the shell and the programs in it hear of: 1, or 0 where it
// could not be. The shell hung up on, as a terminal closed ends it. The pseudo-terminal let go, after which a reader of
// `out` meets its end, before platform_program_closed lets the rest go
int platform_program_terminal_sized(const PlatformProgram *program, unsigned int cols, unsigned int rows);
void platform_program_terminal_hung_up(const PlatformProgram *program);
void platform_program_terminal_closed(PlatformProgram *program);

// The program of `start` run on the console of this process, in its folder, with the input, output and errors of this
// process. The call waits for it and puts its exit code in `code`, -1 where a signal ended it. The return is 1, or 0
// with the reason that it did not start
int platform_program_shared(const PlatformStart *start, long long *code);

// `size` bytes of `bytes` written whole to the pipe end `handle`: 1, or 0 where the program stopped reading
int platform_program_written(unsigned long long handle, const void *bytes, unsigned long long size);

// the input of `program` closed, which the program reads as the end of its input
void platform_program_input_closed(PlatformProgram *program);

// at max `capacity` bytes read from the pipe end `handle` into `piece`: their count, and 0 at the end of the pipe
unsigned long long platform_program_read(unsigned long long handle, void *piece, unsigned long long capacity);

// The bytes that wait in the pipe end `handle`, which a read takes with no wait. On macOS a pseudo-terminal counts no
// bytes that wait, and the call answers a large count where a read returns at once
unsigned long long platform_program_waiting(unsigned long long handle);

// the end of `program` waited for: its exit code, or -1 where a signal ended it
long long platform_program_waited(PlatformProgram *program);

// 1 with the exit code of `program` in `code` where it ended, -1 where a signal ended it, and 0 where it runs on
int platform_program_polled(PlatformProgram *program, long long *code);

// every process of the group `group` ended, on a system with groups that a handle holds
void platform_program_group_ended(unsigned long long group);

// every handle of `program` let go and the record emptied. The call waits for a program that it did not wait for yet,
// once that program ends
void platform_program_closed(PlatformProgram *program);

// `program` ended at once
void platform_program_killed(const PlatformProgram *program);

// `program` asked to stop, as a key that interrupts it asks: 1, or 0 where the system has no such request
int platform_program_interrupted(const PlatformProgram *program);

// the process `id` and every process under it asked to end
void platform_program_tree_ended(unsigned long long id);

EMBED_END_DECLS

#endif
