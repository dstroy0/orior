// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// system_calls.h: the platform calls of the command line (platform/windows.c, platform/posix.c), the records that they
// take, and the tables that reach those calls. Also the wake (wake.c) and the threads of the command line (threads.c),
// which the threads of the platform use. The platform, the command line, the query and the window take them from here
#ifndef SYSTEM_CALLS_H
#define SYSTEM_CALLS_H
#include "../../file_defs/ksg/ksg_writing.h"
#include "../../platform/platform_internal.h"
#include "../bounds/bounds.h"
#include "../callback_cfg/callback_cfg.h"
#include "../ticket_order/ticket_order.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "query_calls.h"

typedef struct WordsCtx WordsCtx;
typedef struct WordsErrMsgCtx WordsErrMsgCtx;
typedef struct WordsErrMsgSpawnedCtx WordsErrMsgSpawnedCtx;
typedef struct ErrMsgCtx ErrMsgCtx;
typedef struct CommandLinePathCtx CommandLinePathCtx;
typedef struct PathFromCtx PathFromCtx;
typedef struct PathErrMsgCtx PathErrMsgCtx;
typedef struct WordsErrMsgSettingsCtx WordsErrMsgSettingsCtx;
typedef struct CapacityCountCtx CapacityCountCtx;
typedef struct PathBytesCtx PathBytesCtx;
typedef struct JupyterRootCtx JupyterRootCtx;
typedef struct ServiceCtx ServiceCtx;
typedef struct ErrMsgServiceCtx ErrMsgServiceCtx;
typedef struct PathCountSizeCtx PathCountSizeCtx;
typedef struct SizeCtx SizeCtx;
typedef struct BytesCtx BytesCtx;
typedef struct CountCtx CountCtx;
typedef struct EachCtx EachCtx;
typedef struct PathCapacityCtx PathCapacityCtx;
typedef struct PathCountCtx PathCountCtx;
typedef struct PathPutCtx PathPutCtx;
typedef struct PathSizeCtx PathSizeCtx;
typedef struct PathErrMsgNameCtx PathErrMsgNameCtx;
typedef struct CapacityPidCtx CapacityPidCtx;
typedef struct ErrMsgFromCtx ErrMsgFromCtx;
typedef struct OutCtx OutCtx;
typedef struct ErrMsgNameCtx ErrMsgNameCtx;
typedef struct OutCapacityCtx OutCapacityCtx;
typedef struct PathRootCtx PathRootCtx;
typedef struct PathJoinCtx PathJoinCtx;
typedef struct ErrMsgPortCtx ErrMsgPortCtx;
typedef struct SizeBytesCtx SizeBytesCtx;
typedef struct CapacityCtx CapacityCtx;
typedef struct BytesSizeCtx BytesSizeCtx;
typedef struct CapacityPipeHandleCtx CapacityPipeHandleCtx;
typedef struct SpawnLinesCtx SpawnLinesCtx;
typedef struct ColsCtx ColsCtx;
typedef struct PipeHandleCtx PipeHandleCtx;
typedef struct PathErrMsgFullCtx PathErrMsgFullCtx;
typedef struct WakeCtx WakeCtx;
typedef struct RootContextCtx RootContextCtx;
typedef struct SizeTextCtx SizeTextCtx;
typedef struct ClipboardUnitsCtx ClipboardUnitsCtx;
typedef struct IdsCtx IdsCtx;
typedef struct PathFileCtx PathFileCtx;
typedef struct FileCtx FileCtx;
typedef struct OwnerCtx OwnerCtx;
typedef struct FileStageCtx FileStageCtx;
typedef struct LineCtx LineCtx;
typedef struct PathErrMsgTypeCtx PathErrMsgTypeCtx;
typedef struct PathTextErrMsgCtx PathTextErrMsgCtx;
typedef struct CapacityLogonCtx CapacityLogonCtx;
typedef struct ClockCivilCtx ClockCivilCtx;
typedef struct CapacityFoldersCtx CapacityFoldersCtx;
typedef struct PathOutTypeCtx PathOutTypeCtx;
typedef struct PidCtx PidCtx;
typedef struct ContextCtx ContextCtx;
typedef struct CapacityProcessesCtx CapacityProcessesCtx;
typedef struct ListenerCtx ListenerCtx;
typedef struct SockCtx SockCtx;
typedef struct SpawnedCtx SpawnedCtx;
typedef struct WordsIdCtx WordsIdCtx;
typedef struct ErrorCtx ErrorCtx;
typedef struct LineLetterCtx LineLetterCtx;
typedef struct WordsWordsCtx WordsWordsCtx;
typedef struct Ctx Ctx;
typedef struct EventCtx EventCtx;
typedef struct FolderCtx FolderCtx;
typedef struct GroupCtx GroupCtx;
typedef struct IdCtx IdCtx;
typedef struct FileTemporaryFileCtx FileTemporaryFileCtx;
typedef struct ThreadCtx ThreadCtx;
typedef struct FolderWatchCtx FolderWatchCtx;
typedef struct TreeCtx TreeCtx;

// the max processes the system lists. The longest name of one is NAME_MAX_LEN (bounds.h)
#define PROCESSES_MAX 65536u

// the mounts: records in a movable cell that the process holds. Readers get them as the token of the cell and the count
// of the records
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned int count;
} Mounts;

// A process the system lists: its id and its parent's
typedef struct
{
    unsigned int id;
    unsigned int parent;
} Process;

// the platform calls of the command line. This one puts this process at the head of its container, the job on Windows
int container_init(void);
// A process started outside the container, with its id and with the settings of the start. It outlives this process
int system_calls_started_outside(const WordsIdCtx *args);
// every process in the container but this one, by id
unsigned int platform_container_members(const IdsCtx *args);
// every process that the system lists, with its parent
unsigned int platform_processes_list(const CapacityProcessesCtx *args);
// every process in the container but this one, ended
void container_members_end(void);
// the id of this process
unsigned int process_own(void);
// the path of the program that this process runs
int platform_program_own(const PathCapacityCtx *args);
// the folder this process is in, into `path`
int platform_folder_current(const PathCapacityCtx *args);
// 1 where this process's errors go to a terminal, and where its output does (platform/windows.c, platform/posix.c)
int errors_terminal(void);
int output_terminal(void);
// this process's own input and output as pipe handles command_line_spawn_read and command_line_spawn_write take, 0
// where the system gives none (platform/windows.c, platform/posix.c)
unsigned long long standard_input(void);
unsigned long long standard_output(void);
// this machine's name, as the system names it, put on `out`: 1, or 0 where the system gives none (platform/windows.c,
// platform/posix.c)
int platform_machine_name(VerbaLinea *out);
// the words that this program got after its name, at max `capacity` of them, into `words`, each UTF-8. On Windows they
// are as the system stores them, wide. Elsewhere they are the `count` words of `supplied`, or as the system saves them
// where `supplied` is EMBED_NULL. The return is their count
unsigned int command_line_arguments(const CapacityCountCtx *args);
// the file at `path` made one its owner runs, on POSIX
int platform_file_runnable(const PathFileCtx *args);
// whether the file's owner may run it, its rights unchanged; 0 on a system whose files carry no such right
int platform_file_runs(const PathFileCtx *args);
// 1 where the file at `path` is there and is a file the system calls a link to elsewhere, never followed
int platform_is_link(const PathFileCtx *args);
// the milliseconds a clock that only goes forward reads
unsigned long long clock_milliseconds(void);
// the seconds since 1970 that the machine started at, as this reading makes it, a few either way from one reading to
// the next. The return is 0 where the system does not say (platform/windows_system.c, platform/posix_system.c)
unsigned long long booted_seconds(void);
// the log in of the reader as the system names it, every log in a new name, into `logon`, sized for `capacity`. It is
// empty where the system names none (platform/windows_system.c, platform/posix_system.c)
void command_line_logon_by_name(const CapacityLogonCtx *args);
// What this system is, as programs and tools name it (platform/windows_system.c, platform/posix_system.c).
// `program_end` ends a program's file name, "" where nothing ends it, and `program_ends` are every ending a name on the
// PATH answers to, `program_end_count` of them. `list_separator` stands between the folders of a
// list such as PATH, and `list_quoted` is 1 where the system takes quotes out of the list's entries. `path_separator`
// is the byte the system writes between a path's parts, and `path_separators`
// every byte it reads there. `case_folded` is 1 where two paths that differ in case alone name one file.
//
// `host_variable` names the variable that names the machine, and `home_variable` the one that names the reader's home.
// `system_name` is the system's own short name, and `rust_processor` the name Rust gives the processor. `go_system`
// and `go_processor` are the names Go gives this system and processor, and `dotnet_runtime` the name .NET gives both.
// `env_bin` is the folder of a Python environment's programs. `opener` opens a file or an address in the reader's own
// program, with `opener_word` before the address where it is not EMBED_NULL. `on_linux` is 1 on Linux alone.
//
// `font_folders` are the folders the system saves its fonts in, `font_folder_count` of them. `fonts_nested` is 1 where
// a font can be in a folder of its own under them, to a depth of four. `path_in_profiles` is 1 where the reader's PATH
// is in their shell profiles, and 0 where it is in the registry. `zsh_default` is 1 where zsh is the reader's shell
// unless they choose another.
//
// `config_folders` are the folders that can hold the reader's settings, `config_folder_count` of them, the first that
// the system sets first. `file_opener` opens a file or a folder in the reader's own program. `python_name` names
// Python 3's program. `signals` is 1 where a signal
// can end a process. `lldb_watch_by_script` is 1 where lldb-dap ends at a watchpoint's stop, and lldb's script sets
// the watchpoint instead
typedef struct
{
    // the variable that names the folder's base, EMBED_NULL for a folder that `path` names whole; and the path after
    // the base
    const char *variable;
    const char *path;
} SystemFolder;
typedef struct
{
    const char *program_end;
    const char *const *program_ends;
    unsigned int program_end_count;
    char list_separator;
    int list_quoted;
    char path_separator;
    const char *path_separators;
    int case_folded;
    const char *host_variable;
    const char *home_variable;
    const char *system_name;
    const char *rust_processor;
    const char *env_bin;
    const char *opener;
    const char *opener_word;
    const SystemFolder *font_folders;
    unsigned int font_folder_count;
    int fonts_nested;
    int path_in_profiles;
    int zsh_default;
    const SystemFolder *config_folders;
    unsigned int config_folder_count;
    const char *file_opener;
    const char *python_name;
    int signals;
    int lldb_watch_by_script;
    const char *go_system;
    const char *go_processor;
    const char *dotnet_runtime;
    int on_linux;
} SystemFacts;
const SystemFacts *system_facts(void);
// A calendar reading in the machine's own zone: the year, the month and the day of the month counted from 1, the hour
// and the minute
typedef struct
{
    unsigned int year;
    unsigned int month;
    unsigned int day;
    unsigned int hour;
    unsigned int minute;
} Civil;
// the calendar reading of `seconds` since 1970 in the own zone of the machine, into `civil_out`. It is the first moment
// of 1970 where the system does not read it (platform/windows_system.c, platform/posix_system.c)
void clock_civil(const ClockCivilCtx *args);
// the size of the file at `path`, into `size`. The return is 1, or 0 where it is not there (system_calls.c, through
// the platform)
int system_calls_file_size(const PathSizeCtx *args);
// the size of the file at `path` and the milliseconds since 1970 it last changed at: 1, or 0 where it is not there
int platform_file_stamp(const PathSizeCtx *args);
// `count` bytes of the file at `path` from its byte `from`, read into `bytes`, with their count into `got`. They are
// fewer where the file ends first. The return is 1, or 0 where the call could not open or read the file
int files_read_at(const PathFromCtx *args);
// the bytes past those of a file stored in its cell, zero. They are a word that a walk loads over the last bytes of a
// text, and the terminator
#define FILE_SLACK 64ULL
// The bytes of a file in one temporary cell of their size and the slack, counted to `owner` (machine/file_cell.c). This
// one reads the file at `path` whole, with its size into `*size`. The return is EMBED_NULL where the call could not
// read the file, or the cells cannot meet it. A file of no bytes gives bytes of none
unsigned char *machine_file_alloc(const CommandLinePathCtx *args);
// the same, where the bytes of the file read as UTF-8 whole
unsigned char *machine_file_alloc_utf8(const CommandLinePathCtx *args);
// `count` bytes of the file from `from`, with their count into `*size`, fewer where the file ends first
unsigned char *machine_file_piece_alloc(const CommandLinePathCtx *args);
// the bytes of every file under `root`, with the folders of version control and of the build of cargo passed over. It
// is the request that sizes the pool of a tree (machine/file_cell.c)
unsigned long long command_line_tree_bytes(const PathRootCtx *args);
// The bytes of the top of `path`, where a whole path starts. On Windows the top is a drive, `C:` and the separator
// after it, or one separator. Elsewhere it is one `/`. 0 where `path` is no whole path (platform/windows_files.c,
// platform/posix_files.c)
unsigned long long path_top(const CommandLinePathCtx *args);
// Whether `path` is whole on its own, as Rust's Path::is_absolute has it on this system. On Windows that is a drive and
// a separator after it, or two separators that start a share. Elsewhere it is one `/` (platform/windows_files.c,
// platform/posix_files.c)
int path_absolute(const CommandLinePathCtx *args);
// `path` joined onto the folder `root` as Rust's Path::join joins them on this system, written on `out`. On Windows a
// path with a drive or a share stands alone, and a path from a separator takes the drive of `root`. Elsewhere a path
// from `/` stands alone (platform/windows_files.c, platform/posix_files.c)
void path_onto(const PathJoinCtx *args);
// the number of the system for why the last call failed, read before any other call (platform/windows_files.c,
// platform/posix_files.c)
unsigned int system_error(void);
// the reason for that failure, written after `err_msg`, as `": Access is denied. (OS error 5)"`
void command_line_system_reason(const ErrorCtx *args);
// `secret` stored for `account` of `service`, such as "database" or "plugin sonarqube", in the keychain of the system,
// on this machine alone. It goes under the service name "orior " and `service` (platform/windows_keychain.c,
// platform/posix_keychain.c)
int command_line_keychain_store(const ErrMsgServiceCtx *args);
// the secret stored for `account` of `service`, into `out`, sized for `capacity`. The return is 1, or 0 where the
// keychain holds none
int command_line_keychain_read(const ServiceCtx *args);
// the secret, taken out of the keychain
int command_line_keychain_forget(const ErrMsgServiceCtx *args);
// the milliseconds since 1970 that the wall clock reads (windows_files.c, posix_files.c)
unsigned long long wall_milliseconds(void);
// one character written in UTF-8 (words.c)
void platform_utf8_append(const LineLetterCtx *args);
// the staged file `from`, copied over `to` with the rights that the system requires of the reader. On Windows, the own
// program of orior runs again as `write-raised`, raised. On Linux, cp runs through pkexec, and on macOS, cp runs
// with the authorization of the system. The return is 1, or 0 with the reason
int command_line_raised_platform(const ErrMsgFromCtx *args);
// the max words of a program that runs raised, the program among them
#define RAISED_WORDS 16u
// what runs raised: its words, the program first and EMBED_NULL after the last. Then where its exit code goes, and the
// reason where it never ran
typedef struct
{
    const char *const *words;
    long long *code;
    VerbaLinea *err_msg;
} RaisedRunCtx;
// The words run with the rights that the system prompts the reader for, and waited for. On Linux pkexec runs them, on
// macOS the authorization of the system, and on Windows the system's prompt. The return is 1 with the exit code in
// `code`. It is 0 with the reason where they never ran: the reader declined, or the prompt failed (linux_container.c,
// macos_container.c, windows_container.c)
int raised_run(const RaisedRunCtx *args);
// 1 where this process holds the system's rights already: root on Linux and macOS, a raised token on Windows
int raised_held(void);

// A wake that threads wait on: a generation word that system_calls_wake_all moves on. A wait sleeps on the address of
// the word until it moves, or the time of the wait ends. A wait can return early, thus a waiter tests what it waits for
// in a loop
typedef struct
{
    embed_atomic_word generation;
} Wake;

#define WAKE_INIT {EMBED_ATOMIC_INIT(0u)}

// The box of a plugin's process and the paths that it holds. It reads the tree. It reads and runs the folder of its
// program, and the folder of the real file where the program is a link. It writes the tree's build/ and its own cache
// folder. `cache` is that folder, which is also the process's folder for its temporary files. A box also holds the
// folders of `more` that the start gives, BOX_MORE of each list at most
#define BOX_MORE 4u
typedef struct
{
    PlatformBox box;
    char tree[PATH_MAX_LEN];
    char program[PATH_MAX_LEN];
    char real[PATH_MAX_LEN];
    char built[PATH_MAX_LEN];
    char cache[PATH_MAX_LEN];
    const char *reads[3u + BOX_MORE];
    const char *writes[2u + BOX_MORE];
    const char *runs[2u + BOX_MORE];
} SystemCallsBox;

// The box of the process `name`, which runs `program` in the tree at `root`, made into `box_out`. It also holds the
// folders of `more`, or none where `more` is EMBED_NULL [BORROWS]. The call makes the cache folder plugin_cache/<name>
// in orior's own folder. 1, or 0 with why given, as where a list of `more` passes BOX_MORE (programs.c)
int box_made(const char *root, const char *program, const char *name, const PlatformBox *more, SystemCallsBox *box_out,
             VerbaLinea *err_msg);
// `size` bytes written whole to that pipe. The return is 1, or 0 where the process stopped its read
int command_line_spawn_write(const PipeHandleCtx *args);
// a process started as command_line_spawn starts one, in a pseudo-terminal of its own `cols` wide and `rows` tall: the
// shell of a terminal (programs.c). The call reads its output and errors from `out`, and writes the keys typed to `in`.
// On Windows, the pseudo-console goes in `group`. The return is 1, or 0 with the reason
int command_line_spawn_terminal(const WordsErrMsgSpawnedCtx *args);
// the pseudo-terminal given a new size, which the shell and the programs in it learn of. The return is 1, or 0 where it
// could not be
int system_calls_spawn_terminal_resize(const ColsCtx *args);
// the shell hung up on, as a closed terminal ends it
void system_calls_spawn_terminal_hung_up(const ColsCtx *args);
// the pseudo-terminal let go. After it, a reader of `out` meets its end, before command_line_spawn_close lets the rest
// go
void command_line_spawn_terminal_close(const SpawnedCtx *args);
// a process started as command_line_spawn starts one, which shares the console of this process: its input, output and
// errors are those of this process. The call waits on it, and puts its exit code into `code`, -1 where a signal ended
// it. The return is 1, or 0 with the reason that it did not start
int command_line_spawn_share(const WordsErrMsgSettingsCtx *args);
// the input pipe of a started process closed, which the process reads as the end of its input
void command_line_spawn_input_close(const SpawnedCtx *args);

// What a program run gave:
//
// - `out` and `err`: what it wrote to its output and to its errors. Each is a cell with the size of what came, ended by
//   a 0, and given back with the run
// - `whole`: 0 where the call could not take a cell, and the store does not hold all that came
// - `code`: its exit code, -1 where a signal ended it
// - `stopped`: 1 where it ran past its time, and the call ended it
typedef struct
{
    char *out;
    unsigned long long out_size;
    char *err;
    unsigned long long err_size;
    int whole;
    long long code;
    int stopped;
} RunResult;

// the result of one program run, taken from those kept, with a wait while each is in use (ran.c)
RunResult *run_result_alloc(void);
// the result of a program run, given back
void runner_run_result_free(const WordsCtx *args);
// a program run as command_line_spawn starts one, detached, with its errors read on a thread of their own while the
// call reads its output. The call waits on it, and puts what it gave into `run_result`. The return is 1, or 0 with the
// reason that it did not start
int on_run(const WordsCtx *args);
// a program run as on_run runs one, `length` bytes of `input` written to its standard input on a thread of their
// own
int runner_run_result_feed(const WordsCtx *args);
// a program run as runner_run_result_feed runs one, at the level `priority`, and ended with every process under it
// where it runs past `milliseconds`
int runner_run_result_within(const WordsCtx *args);

// `size` bytes of `data` added to the Windows program at `path` as the RCDATA resource `name`: 1, or 0 with why given,
// off Windows always (platform/windows_files.c, platform/posix_files.c)
int platform_resource_add(const PathErrMsgCtx *args);

// A piece of a file written: `size` bytes of `bytes`, or of zeros where `bytes` is EMBED_NULL
typedef struct
{
    const void *bytes;
    unsigned long long size;
} FilePiece;

// the file at `path`, written as `count` pieces in turn. The write replaces any file there whole, or not at all. The
// return is 1, or 0 where the write failed (file_writing.c)
int system_calls_file_pieces_write(const PathCountCtx *args);
// the file at `path`, written in the same way with what `put` puts into the line of the file writer, passed `context`.
// The return is 1, or 0 where `put` returned 0 or the write failed
int command_line_file_put_write(const PathPutCtx *args);

// A file that the call writes whole, and seals where it is of a type that ksg seals (ksg_writing.h). The call writes it
// beside its place under an own name of this process, makes it durable, and puts it in its place. A write that fails
// leaves the file that it would replace as it was
typedef KsgWriting FileWriting;

// the file `path` begun beside its place, with its seal where it has one. The return is 1, or 0 where the call could
// not make it (file_writing.c)
int system_calls_file_begin(const PathFileCtx *args);
// `size` bytes at `bytes`, written after what the file begun holds, in the shape of the write-through of a line. The
// return is 1, or 0 where they did not go
int file_write_chunk(void *context, const char *bytes, embed_word size);
// the file begun, on the disk, and put in place of `path` where `whole` is 1, or taken away where it is 0. The return
// is 1, or 0 where the call did not put it in place
int command_line_file_end(const FileCtx *args);

// An own file of this process that the system deletes as the process lets it go or ends. Thus a crash leaves nothing
// behind. It is the handle of the system to it
typedef struct
{
    unsigned long long handle;
} TemporaryFile;

// a temporary file, made empty, in the folder that the system passes files in. The return is 1, or 0 where the call
// could not make it (platform/windows_files.c, platform/posix_files.c)
int command_line_temporary_file_init(const FileTemporaryFileCtx *args);
// `size` bytes of `bytes`, written at its byte `at`. The return is 1, or 0 where the call could not write all of them
int command_line_temporary_file_write(const BytesCtx *args);
// `size` bytes from its byte `at`, read into `bytes`. The return is 1, or 0 where the call could not read all of them
int command_line_temporary_file_read(const SizeCtx *args);
// the file let go, which deletes it
void command_line_temporary_file_let_go(const FileTemporaryFileCtx *args);

// what the picker of the system picks: a file to open, a folder, or a file to save
#define PICK_FILE 0u
#define PICK_FOLDER 1u
#define PICK_SAVE 2u

// the picker of the system, shown for the reader to pick `type`, and waited on. The call puts the path chosen into
// `path`, sized for `capacity`. The return is 1, or 0 where the reader chose none (platform/windows_picker.c,
// platform/posix_picker.c)
int platform_file_pick(const PathCapacityCtx *args);

// the text of the clipboard of the system, written into `text` as UTF-8, nothing where it holds none
// (platform/windows_clipboard.c, platform/posix_clipboard.c). The return is 1, or 0 where the read failed
int command_line_clipboard_text_read(const Ctx *args);
// `size` bytes of UTF-8 `text`, put on the clipboard. The return is 1, or 0 where it did not take them
int command_line_clipboard_text_write(const SizeTextCtx *args);
// the files `paths`, `count` of them, put on the clipboard as the file manager puts them. A paste moves them where
// `cut`, and copies them otherwise. The return is 1, or 0 where it did not take them
int command_line_clipboard_files_append(const CountCtx *args);
// each file that the clipboard holds, passed to `each`. `cut` is 1 for a cut, 0 for a copy, and -1 where the clipboard
// does not say. The return is their count
unsigned int command_line_clipboard_files_read(const EachCtx *args);
// the clipboard emptied
void clipboard_clear(void);
// The clipboard text of the system as UTF-16 units, in the own memory of the system (platform/windows_clipboard.c,
// platform/posix_clipboard.c):
//
// - units_take takes memory for `count` units and `breaks` line ends.
// - units_append reads `bytes` of the units of a movable cell at `offset` into that memory, after what it holds.
// - units_break adds the own line end of the system.
// - units_put puts what the memory holds on the clipboard.
// - units_open gives the units that the clipboard holds, and their count into `count_out`, or EMBED_NULL where it holds
// none.
//   They stay readable until units_close.
//
// Each of the first four gives 1, or 0 where the system or the cell refuses. Only Windows has these calls. The window
// does not use the clipboard of the system as units on X11 or macOS, and there each call refuses
int clipboard_units_take(const ClipboardUnitsCtx *args);
int clipboard_units_append(const CarcerMovableCfg *args);
// The `size` bytes of UTF-8 at `text` go after the units of the take, as UTF-16. A byte that starts no character is one
// unit. The return is 1, or 0 where no take is out or the units do not fit (windows_clipboard.c, posix_clipboard.c)
int clipboard_units_append_text(const SizeTextCtx *args);
int clipboard_units_break(const ClipboardUnitsCtx *args);
int clipboard_units_put(const ClipboardUnitsCtx *args);
const unsigned short *clipboard_units_open(const ClipboardUnitsCtx *args);
void clipboard_units_close(const ClipboardUnitsCtx *args);
// a piece of the output or errors of a started process, read. The return is 0 at its end
unsigned long long command_line_spawn_read(const CapacityPipeHandleCtx *args);
// the bytes that wait for a read from `pipe_handle`, which a read of no more than that many takes with no wait. The
// return is 0 where none wait or the pipe ended
unsigned long long command_line_spawn_waiting(const CapacityPipeHandleCtx *args);
// what `pipe_handle` writes, read until it ends, line by line into `line`, sized for `capacity` (spawn_lines.c). The
// call passes each line to `each` with `context` and its bytes, with its end left off. It passes a line longer than the
// capacity in pieces of the length of the capacity. It passes what is after the last end as it ends
void spawn_lines_read(const SpawnLinesCtx *args);
// the started process, waited on. The return is its exit code, or -1 where a signal ended it
long long command_line_spawn_wait(const SpawnedCtx *args);
// whether a started process ended, with no wait. The return is 1 with its exit code into `code`, -1 where a signal
// ended it, or 0 where it goes on
int command_line_spawn_poll(const SpawnedCtx *args);
// the PATH of the system as the registry stores it now, into `out`, sized for `capacity` (platform/windows_registry.c,
// platform/posix_registry.c). The return is 1, or 0 where there is none, or off Windows. The calls below give the same
int command_line_registry_machine_path(const OutCtx *args);
// an own variable of the reader, read as the registry stores it now, into `out`, sized for `capacity`. The PATH of the
// reader is one of them
int command_line_registry_user_value(const OutCapacityCtx *args);
// an own variable of the reader, set as text whose %NAME% parts expand
int command_line_registry_set_user_value(const ErrMsgNameCtx *args);
// every open program, told that the environment changed
void registry_announce(void);
// the %NAME% parts of a text, expanded
void command_line_registry_expand(const OutCtx *args);
// the job of a started process, ended
void command_line_spawn_group_end(const GroupCtx *args);
// the job and pipes of a started process, let go
void command_line_spawn_close(const SpawnedCtx *args);
// the process group that `leader` leads, ended, with a request first. On Windows, it is the process `id` and every
// process under it
void system_calls_spawn_tree_end(const IdCtx *args);
// a started process, ended at once, by SIGKILL on POSIX
void system_calls_spawn_kill(const ColsCtx *args);
// a started process, interrupted by SIGINT. The return is 1, or 0 where it could not be, as on Windows, where no signal
// interrupts a process
int system_calls_spawn_interrupt(const ColsCtx *args);
// a started process that heads a job or a group of its own ended at once, with every process in that job or group
void system_calls_spawn_group_kill(const ColsCtx *args);
// the folders of the PATH that this process runs with, each into `folders`, sized for `capacity`. The return is their
// count (programs.c)
unsigned int command_line_path_folders(const CapacityFoldersCtx *args);
// the PATH that those folders make, `count` of them, into `path`, sized for `size`
void command_line_path_join(const PathCountSizeCtx *args);

// What a thread runs: the function and its context, kept by its starter for as long as the thread lives. Then the
// priority that it runs at, one of PLATFORM_PRIORITY_WORK and the rest, work where the starter sets none. `started` is
// the record that the platform starts the thread on (platform_internal.h). `ticket` is the ticket of a bounded job on
// the jobs' ring of threads.c, which its wait reads. The wakes are in wake.c
typedef struct
{
    void (*run)(void *context);
    void *context;
    unsigned int priority;
    PlatformThread started;
    embed_u32 ticket;
} Thread;

// each thread that waits on the wake, woken. An untimed wait has no form that reads the generation itself. That read
// comes after the test of the waiter, and a sleep that no timer ends would lose a wake between the two
void system_calls_wake_all(const WakeCtx *args);
// the generation of the wake, read before a waiter tests its condition
unsigned int system_calls_wake_read(const WakeCtx *args);
// a sleep until the generation moves off `seen`. It loses no wake that lands after that read
void system_calls_wake_wait_seen(const WakeCtx *args);
// the same wait, given up after `milliseconds`. The return is 1 where something woke it, 0 where the time ran out
int system_calls_wake_wait_for(const WakeCtx *args);
// a sleep until the generation moves off `seen`, given up after `milliseconds`. The return is 1 where it moved, 0 where
// the time ran out
int system_calls_wake_wait_seen_for(const WakeCtx *args);

// what happened to a path that the system reports:
//
// - CHANGE_ADDED: made or moved there
// - CHANGE_REMOVED: taken out or moved away
// - CHANGE_MODIFIED: written
// - CHANGE_LOST: the record of changes of the system ran over, and any file can have a change
#define CHANGE_ADDED 0u
#define CHANGE_REMOVED 1u
#define CHANGE_MODIFIED 2u
#define CHANGE_LOST 3u

// a change that the system reports: its path from the top of the tree with forward slashes, and what happened to it.
// The path is empty where the record lost changes
typedef void (*ChangeFn)(const EachPathTypeCfg *args);

// Whether the watch goes into the folder `path`, from the top of the tree `root`. The program that starts the watch
// gives this. A start asks first for the top, whose path is empty, and a 0 there refuses the watch
typedef int (*WatchFolderFn)(const PathRootCtx *args);

// the folder `root` and all under it, watched by the system (platform/windows_watch.c, platform/posix_watch.c). The
// call passes each change to `emit` on an own thread of the watch, as it happens. Linux watches each folder by itself,
// and it asks `folder_watched` for each one. The return is 1, or 0 where the system cannot watch it
int command_line_watch_system_start(const RootContextCtx *args);
// the watch stopped, with its thread waited for
void watch_system_stop(void);
// the folder `folder` and all under it, kept open as an own file of the program from its start to its end
// (platform/folder_watch.c). The call calls `changed` on the own thread of the watch after a change rests. The return
// is 1, or 0 where every watch is in use or the system refuses
int folder_watch_start(const FolderWatchCtx *args);
// every such watch stopped, with each thread waited for
void folder_watch_stop(void);
// a thread started on `thread`, let go to end on its own. The return is 1, or 0 where it could not start
int system_calls_thread_start(const ThreadCtx *args);
// A bounded job started on a thread of its own, under a ticket of the jobs' ring of threads.c, which goes into
// `thread`. The thread releases the ticket's place as its last act on the job. The caller keeps `thread` and the job's
// state until thread_job_waited returns. The return is 1, or 0 where the thread could not start. Then the start
// releases the ticket, and the caller runs the job itself
int thread_job_start(const ThreadCtx *args);
// The wait for the job of `thread` to end. It reads the place of the job's ticket in the ring's own memory. Thus the
// caller can give back the job's state once it returns
void thread_job_waited(const ThreadCtx *args);
// the thread that calls, put at `priority`, one of PLATFORM_PRIORITY_WORK and the rest (threads.c, through the
// platform). The id of a thread, the yield and the count of processors come from the platform (platform_internal.h,
// platform.h)
void command_line_priority_own(const WordsErrMsgCtx *args);

// A connection over TCP: the system's handle of it, 0 for none
typedef struct
{
    unsigned long long handle;
} Socket;

// what a read that takes what came returns beside a count
#define SOCKET_CLOSED 0LL

#define SOCKET_WAITED (-2LL)

#define SOCKET_FAILED (-1LL)

// a connection made to `host`:`port`, with its delay of small writes off. One thread can read a connection while
// another writes it
int platform_socket_connect(const ErrMsgCtx *args);
// `size` bytes written whole
int platform_socket_write(const BytesSizeCtx *args);
// `size` bytes read whole. The return is 0 where the peer closed or the wait ran out
int platform_socket_read(const SizeBytesCtx *args);
// what came, at max `capacity` bytes, read into `bytes`: its count, SOCKET_CLOSED where the peer closed,
// SOCKET_WAITED where the wait ran out, SOCKET_FAILED where the read failed
long long platform_socket_some(const CapacityCtx *args);
// the wait of a read set, 0 for none
void command_line_socket_wait(const SockCtx *args);
// the wait of a write set, 0 for none
void command_line_socket_write_wait(const SockCtx *args);
// the connection ended both ways, with its handle kept, so that a thread that reads it wakes to its end
void command_line_socket_end(const SockCtx *args);
// the connection let go
void platform_socket_close(const ErrMsgCtx *args);
// a port on the loopback that no one uses now, into `port`. The return is 1, or 0 with the reason (platform/windows.c,
// platform/posix.c)
int command_line_port_free(const ErrMsgPortCtx *args);
// a connection made to the first address that `host`:`port` names that takes it, with its delay of small writes off
// (platform/windows_connect.c, platform/posix_connect.c). The call gives up each address where the connection does not
// come within `milliseconds`. The return is 1, or 0 with the reason
int platform_socket_connected_within(const ErrMsgCtx *args);
// the same, with the microseconds that the search for the addresses took into `resolved`
int platform_socket_connected_time(const ErrMsgCtx *args);
// the microseconds that a clock which only goes forward reads
unsigned long long clock_microseconds(void);
// a socket that listens on a port of the loopback that no one used, with the port into `port`. The return is 1, or 0
// with the reason
int command_line_socket_listening(const ErrMsgPortCtx *args);
// the next connection that it takes, waited for, into `peer`. The return is 1, or 0 where it took none
int command_line_socket_accept(const ListenerCtx *args);

// `size` bytes of the own randomness of the system, into `bytes`. The return is 1, or 0 where it gave none
// (platform/windows_system.c, platform/posix_system.c)
int platform_random_bytes(const SizeBytesCtx *args);
// a folder made with every folder above it, readable by the reader alone. The return is 1, or 0 where it could not be
// (platform/windows_system.c, platform/posix_system.c)
int command_line_private_folder_init(const WordsErrMsgCtx *args);
// a file written whole, made again, readable by the reader alone, with the same return
int command_line_private_file_write(const PathBytesCtx *args);
// each process of the machine, passed to `each`: its number, the name of its program, and the line that it started
// with. The line is empty where the system does not report it (platform/windows_processes.c,
// platform/posix_processes.c)
void command_line_processes_each(const ContextCtx *args);
// whether the process `pid` still runs, as the system reports. On Windows, its exit code is still active. On Linux,
// /proc lists it. Elsewhere, with no /proc to query, the call takes it as one that runs
int command_line_process_running(const PidCtx *args);

// What a process holds in memory, in bytes:
//
// - `working`: its working set, the memory that only it uses and that is in RAM
// - `commit`: the private memory that it reserved, in RAM or paged out
// - `started`: when it started, in the own ticks of the system, 0 where the system does not say
// - `processor_us`: the processor time that the process used since its start, in microseconds, user and kernel
//   together
//
// On Linux, the working set is its private pages in RAM, and the commit its anonymous pages in RAM and swapped out. On
// macOS, both are its physical footprint, as the system counts it against its limit.
typedef struct
{
    unsigned long long working;
    unsigned long long commit;
    unsigned long long started;
    unsigned long long processor_us;
} ProcessMemory;

// what the process `pid` holds, into `memory`. The return is 1, or 0 where the system does not say
// (platform/windows_processes.c, platform/posix_processes.c)
int command_line_process_memory(const PidCtx *args);
// the name of the program that it runs, the name of its file with no folder or `.exe`, into `name`, sized for
// `capacity`. The return is 1, or 0 where the system does not say
int command_line_process_by_name(const CapacityPidCtx *args);
// the folder that the system uses to pass files, into `folder`, sized for PATH_MAX_LEN, with no separator after it
// (platform/windows_system.c, platform/posix_system.c)
void platform_temp_folder(const FolderCtx *args);
// an event that a started process inherits, made with no signal. The return is its handle, 0 where the call made none,
// and off Windows
unsigned long long event_inheritable(void);
// the event, signaled. The return is 1, or 0 where it could not be, and off Windows
int platform_event_set(const EventCtx *args);
// the event let go
void platform_event_close(const EventCtx *args);

// the tree (root.c). This one gives 1 where `folder` holds the tree of the engine
int command_line_is_tree_root(const WordsErrMsgCtx *args);
// the tree at `path`, made a full path into `full`
int command_line_tree_at(const PathErrMsgFullCtx *args);
// the tree that ORIOR_ROOT names, else the one found by a walk up from the working folder or the program
int tree_on_find(const TreeCtx *args);
// a folder mounted beside the tree, under a name that it gets
int command_line_mount(const PathErrMsgNameCtx *args);
// a mount taken away
void command_line_unmount(const ErrMsgNameCtx *args);
// every mount taken away
void unmounted_all(void);
// the mounts
Mounts command_line_mounts(void);
// a path inside the tree or a mount, refused where it climbs out
int machine_inside(const JupyterRootCtx *args);
// a path made full: inside the tree or a mount, else a whole path as it is. Another path with no tree open is empty
void machine_full(const JupyterRootCtx *args);
// a path written relative to the tree, or to the mount that holds it
void command_line_relative(const PathRootCtx *args);
// the folder above `path`, into `out`, sized for PATH_MAX_LEN. The return is 1, or 0 where `path` is a root or a
// bare name, and has none
int command_line_path_parent(const PathOutTypeCtx *args);

// the own folder of orior (home.c)
int machine_home_folder(const FolderCtx *args);
// the folder of its plugins
int machine_home_plugins(const FolderCtx *args);
// the menus of the reader
int command_line_home_menus(const PathErrMsgTypeCtx *args);
// the languages of the reader
int machine_home_languages(const FolderCtx *args);
// the menus, made where they are not there
int command_line_home_ensure_menus(const PathErrMsgTypeCtx *args);
// the settings file at `path_out`, made as an empty object with its folder, where it is not there. The return is 1, or
// 0 with the reason (home.c)
int command_line_settings_ensure(const PathErrMsgTypeCtx *args);
// the file at `path`, written with `text` with its folder where no file is there yet. 1, or 0 with why (home.c)
int command_line_home_file_ensure(const PathTextErrMsgCtx *args);
// a file or a folder, opened as the system opens it
int command_line_home_reveal(const PathErrMsgNameCtx *args);

struct WordsCtx
{
    const char *const *words;
    VerbaLinea *err_msg;
    const char *folder;
    const PlatformSetting *settings;
    unsigned int count;
    RunResult *run_result;
    const char *input;
    unsigned long long length;
    unsigned long long milliseconds_u64;
    // the level that runner_run_result_within starts the program at. PLATFORM_PRIORITY_WORK is 0, the level of a call
    // that names none
    unsigned int priority;
};

struct WordsErrMsgCtx
{
    const char *const *words;
    VerbaLinea *err_msg;
    PlatformProgram *spawned;
    const char *folder;
    const PlatformSetting *settings;
    unsigned int count;
    int detached;
    unsigned int priority;
    // a handle the child inherits beside its pipe ends, 0 for none. Only Windows reads it
    unsigned long long inherited_handle;
    // Where `confined`, the kernel refuses each child process that the child starts. Where the call also gives `box`,
    // the kernel holds it and each child of it to the box (platform.h)
    int confined;
    const PlatformBox *box;
};

struct WordsErrMsgSpawnedCtx
{
    const char *const *words;
    VerbaLinea *err_msg;
    PlatformProgram *spawned;
    const char *folder;
    const PlatformSetting *settings;
    unsigned int count;
    unsigned int cols;
    unsigned int rows;
};

struct ErrMsgCtx
{
    VerbaLinea *err_msg;
    Socket *sock_out;
    const char *host;
    unsigned int port;
    unsigned int milliseconds;
    unsigned long long *resolved;
};

struct CommandLinePathCtx
{
    const char *path;
    unsigned long long *size_pointer;
    unsigned long long from;
    unsigned long long count_u64;
    const CellOwner *owner;
};

struct PathFromCtx
{
    const char *path;
    unsigned long long from;
    unsigned char *bytes_bytes;
    unsigned long long count_u64;
    unsigned long long *got;
};

struct PathErrMsgCtx
{
    const char *path;
    VerbaLinea *err_msg;
    unsigned long long size;
    const char *name;
    const void *data;
};

struct WordsErrMsgSettingsCtx
{
    const char *const *words;
    VerbaLinea *err_msg;
    const PlatformSetting *settings;
    unsigned int count;
    long long *code;
};

struct CapacityCountCtx
{
    unsigned int capacity_u32;
    int count_i32;
    char **supplied;
    const char **words_read;
};

struct PathBytesCtx
{
    const char *path;
    const void *bytes;
    unsigned long long size;
    int fresh;
};

struct JupyterRootCtx
{
    const char *root;
    VerbaLinea *err_msg;
    const char *relative;
    char *joined;
};

struct ServiceCtx
{
    const char *service;
    const char *account;
    char *out;
    unsigned long long capacity;
};

struct ErrMsgServiceCtx
{
    VerbaLinea *err_msg;
    const char *service;
    const char *account;
    const char *secret;
};

struct PathCountSizeCtx
{
    char *path_out;
    unsigned int count;
    unsigned long long size;
    const char (*folders_callback)[PATH_MAX_LEN];
};

struct SizeCtx
{
    unsigned long long size;
    const TemporaryFile *file_temporary_file_pointer_other;
    unsigned long long at;
    void *bytes_out;
};

struct BytesCtx
{
    const void *bytes;
    unsigned long long size;
    const TemporaryFile *file_temporary_file_pointer_other;
    unsigned long long at;
};

struct CountCtx
{
    unsigned int count;
    const char *const *paths;
    int cut;
};

struct EachCtx
{
    void (*each)(const EachPathCfg *args);
    void *context;
    int *cut_pointer;
};

struct PathCapacityCtx
{
    char *path_out;
    embed_word capacity_bytes;
    unsigned int type;
};

struct PathCountCtx
{
    const char *path;
    unsigned int count;
    const FilePiece *pieces;
};

struct PathPutCtx
{
    const char *path;
    int (*put)(VerbaLinea *line, void *context);
    void *context;
};

struct PathSizeCtx
{
    const char *path;
    unsigned long long *size_pointer;
    unsigned long long *changed;
};

struct PathErrMsgNameCtx
{
    const char *path;
    VerbaLinea *err_msg;
    char *name_out;
};

struct CapacityPidCtx
{
    embed_word capacity_bytes;
    unsigned int pid;
    char *name_out;
};

struct ErrMsgFromCtx
{
    VerbaLinea *err_msg;
    const char *from_text;
    const char *to;
};

struct OutCtx
{
    char *out;
    unsigned long long capacity;
    const char *text;
};

struct ErrMsgNameCtx
{
    VerbaLinea *err_msg;
    const char *name;
    const char *value;
};

struct OutCapacityCtx
{
    char *out;
    unsigned long long capacity;
    const char *name;
};

struct PathJoinCtx
{
    const char *root;
    const char *path;
    VerbaLinea *out;
};

struct PathRootCtx
{
    const char *path;
    const char *root;
    char *relative_out;
};

struct ErrMsgPortCtx
{
    VerbaLinea *err_msg;
    unsigned int *port_pointer;
    Socket *listener;
};

struct SizeBytesCtx
{
    unsigned long long size;
    void *bytes_out;
    const Socket *sock;
};

struct CapacityCtx
{
    unsigned long long capacity;
    void *bytes_out;
    const Socket *sock;
};

struct BytesSizeCtx
{
    const void *bytes;
    unsigned long long size;
    const Socket *sock;
};

struct CapacityPipeHandleCtx
{
    unsigned long long capacity;
    unsigned long long pipe_handle;
    char *piece;
};

struct SpawnLinesCtx
{
    unsigned long long pipe_handle;
    char *line;
    unsigned long long capacity;
    void (*each)(void *context, const char *line, unsigned long long used);
    void *context;
};

struct ColsCtx
{
    unsigned int cols;
    unsigned int rows;
    const PlatformProgram *spawned_read;
};

struct PipeHandleCtx
{
    unsigned long long pipe_handle;
    const void *bytes;
    unsigned long long size;
};

struct PathErrMsgFullCtx
{
    const char *path;
    VerbaLinea *err_msg;
    char *full;
};

struct WakeCtx
{
    unsigned int seen;
    unsigned long long milliseconds_u64;
    Wake *wake;
};

struct RootContextCtx
{
    const char *root;
    void *context;
    ChangeFn emit;
    WatchFolderFn folder_watched;
};

struct SizeTextCtx
{
    unsigned long long size;
    const char *text;
};

struct ClipboardUnitsCtx
{
    unsigned long long count;
    unsigned long long breaks;
    unsigned long long *count_out;
};

struct IdsCtx
{
    unsigned int *ids;
    unsigned int capacity_u32;
};

struct PathFileCtx
{
    const char *path;
    FileWriting *file;
};

struct FileCtx
{
    FileWriting *file;
    int whole;
};

struct PathErrMsgTypeCtx
{
    char *path_out;
    VerbaLinea *err_msg;
};

struct PathTextErrMsgCtx
{
    const char *path;
    const char *text;
    VerbaLinea *err_msg;
};

struct CapacityLogonCtx
{
    embed_word capacity_bytes;
    char *logon;
};

struct ClockCivilCtx
{
    long long seconds;
    Civil *civil_out;
};

struct CapacityFoldersCtx
{
    unsigned int capacity_u32;
    char (*folders)[PATH_MAX_LEN];
};

struct PathOutTypeCtx
{
    const char *path;
    char *out;
};

struct PidCtx
{
    unsigned int pid;
    ProcessMemory *memory;
};

struct ContextCtx
{
    void *context;
    void (*each_callback)(const EachPidNameCommandCfg *args);
};

struct CapacityProcessesCtx
{
    unsigned int capacity_u32;
    Process *processes;
};

struct ListenerCtx
{
    const Socket *listener_read;
    Socket *peer;
};

struct SockCtx
{
    const Socket *sock;
    unsigned int milliseconds;
};

struct SpawnedCtx
{
    PlatformProgram *spawned;
    long long *code;
};

struct WordsIdCtx
{
    const char *const *words;
    unsigned int *id;
    // the changes of the environment of the process, `count` of them, after the environment of this process. EMBED_NULL
    // for none
    const PlatformSetting *settings;
    unsigned int count;
};

struct ErrorCtx
{
    unsigned int error;
    VerbaLinea *err_msg;
};

struct LineLetterCtx
{
    VerbaLinea *line;
    unsigned int character;
};

struct Ctx
{
    VerbaLinea *text_verba_linea_pointer;
};

struct EventCtx
{
    unsigned long long event;
};

struct FolderCtx
{
    char *folder_out;
};

struct GroupCtx
{
    unsigned long long group;
};

struct IdCtx
{
    unsigned long long id_u64;
};

struct FileTemporaryFileCtx
{
    TemporaryFile *file_temporary_file_pointer;
};

struct FolderWatchCtx
{
    const char *folder;
    void (*changed)(void);
};

struct ThreadCtx
{
    Thread *thread;
};

struct TreeCtx
{
    char *tree;
};

typedef struct
{
    int (*started_outside)(const WordsIdCtx *args);
} WordsIdNs;
EMBED_TABLE_LAYOUT(WordsIdNs, started_outside);
EMBED_TABLE_STORAGE WordsIdNs words_id_internal EMBED_UNUSED = {
    .started_outside = system_calls_started_outside,
};

typedef struct
{
    unsigned int (*container_members)(const IdsCtx *args);
} IdsNs;
EMBED_TABLE_LAYOUT(IdsNs, container_members);
EMBED_TABLE_STORAGE IdsNs ids_internal EMBED_UNUSED = {
    .container_members = platform_container_members,
};

typedef struct
{
    unsigned int (*processes_list)(const CapacityProcessesCtx *args);
} CapacityProcessesNs;
EMBED_TABLE_LAYOUT(CapacityProcessesNs, processes_list);
EMBED_TABLE_STORAGE CapacityProcessesNs capacity_processes_internal EMBED_UNUSED = {
    .processes_list = platform_processes_list,
};

typedef struct
{
    int (*file_runnable)(const PathFileCtx *args);
    int (*file_runs)(const PathFileCtx *args);
    int (*is_link)(const PathFileCtx *args);
    int (*file_begin)(const PathFileCtx *args);
} PathFileNs;
EMBED_TABLE_LAYOUT(PathFileNs, file_runnable, file_runs, is_link, file_begin);
EMBED_TABLE_STORAGE PathFileNs path_file_internal EMBED_UNUSED = {
    .file_runnable = platform_file_runnable,
    .file_runs = platform_file_runs,
    .is_link = platform_is_link,
    .file_begin = system_calls_file_begin,
};

typedef struct
{
    int (*file_size)(const PathSizeCtx *args);
    int (*file_stamp)(const PathSizeCtx *args);
} PathSizeNs;
EMBED_TABLE_LAYOUT(PathSizeNs, file_size, file_stamp);
EMBED_TABLE_STORAGE PathSizeNs path_size_internal EMBED_UNUSED = {
    .file_size = system_calls_file_size,
    .file_stamp = platform_file_stamp,
};

typedef struct
{
    unsigned char *(*file_alloc)(const CommandLinePathCtx *args);
    unsigned char *(*file_alloc_utf8)(const CommandLinePathCtx *args);
    unsigned char *(*file_piece_alloc)(const CommandLinePathCtx *args);
    unsigned long long (*top)(const CommandLinePathCtx *args);
    int (*absolute)(const CommandLinePathCtx *args);
} PathNs;
EMBED_TABLE_LAYOUT(PathNs, file_alloc, file_alloc_utf8, file_piece_alloc, top, absolute);
EMBED_TABLE_STORAGE PathNs path_internal EMBED_UNUSED = {
    .file_alloc = machine_file_alloc,
    .file_alloc_utf8 = machine_file_alloc_utf8,
    .file_piece_alloc = machine_file_piece_alloc,
    .top = path_top,
    .absolute = path_absolute,
};

typedef struct
{
    void (*utf8_append)(const LineLetterCtx *args);
} LineLetterNs;
EMBED_TABLE_LAYOUT(LineLetterNs, utf8_append);
EMBED_TABLE_STORAGE LineLetterNs line_character_internal EMBED_UNUSED = {
    .utf8_append = platform_utf8_append,
};

typedef struct
{
    void (*wake_all)(const WakeCtx *args);
    unsigned int (*wake_read)(const WakeCtx *args);
    void (*wake_wait_seen)(const WakeCtx *args);
    int (*wake_wait_for)(const WakeCtx *args);
    int (*wake_wait_seen_for)(const WakeCtx *args);
} WakeNs;
EMBED_TABLE_LAYOUT(WakeNs, wake_all, wake_read, wake_wait_seen, wake_wait_for, wake_wait_seen_for);
EMBED_TABLE_STORAGE WakeNs wake_internal EMBED_UNUSED = {
    .wake_all = system_calls_wake_all,
    .wake_read = system_calls_wake_read,
    .wake_wait_seen = system_calls_wake_wait_seen,
    .wake_wait_for = system_calls_wake_wait_for,
    .wake_wait_seen_for = system_calls_wake_wait_seen_for,
};

typedef struct
{
    int (*spawn_terminal_resize)(const ColsCtx *args);
    void (*spawn_terminal_hung_up)(const ColsCtx *args);
    void (*spawn_kill)(const ColsCtx *args);
    int (*spawn_interrupt)(const ColsCtx *args);
    void (*spawn_group_kill)(const ColsCtx *args);
} ColsNs;
EMBED_TABLE_LAYOUT(ColsNs, spawn_terminal_resize, spawn_terminal_hung_up, spawn_kill, spawn_interrupt,
                   spawn_group_kill);
EMBED_TABLE_STORAGE ColsNs cols_internal EMBED_UNUSED = {
    .spawn_terminal_resize = system_calls_spawn_terminal_resize,
    .spawn_terminal_hung_up = system_calls_spawn_terminal_hung_up,
    .spawn_kill = system_calls_spawn_kill,
    .spawn_interrupt = system_calls_spawn_interrupt,
    .spawn_group_kill = system_calls_spawn_group_kill,
};

typedef struct
{
    void (*run_result_free)(const WordsCtx *args);
    int (*run)(const WordsCtx *args);
    int (*run_result_feed)(const WordsCtx *args);
    int (*run_result_within)(const WordsCtx *args);
} WordsNs;
EMBED_TABLE_LAYOUT(WordsNs, run_result_free, run, run_result_feed, run_result_within);
EMBED_TABLE_STORAGE WordsNs words_internal EMBED_UNUSED = {
    .run_result_free = runner_run_result_free,
    .run = on_run,
    .run_result_feed = runner_run_result_feed,
    .run_result_within = runner_run_result_within,
};

typedef struct
{
    int (*resource_add)(const PathErrMsgCtx *args);
} PathErrMsgNs;
EMBED_TABLE_LAYOUT(PathErrMsgNs, resource_add);
EMBED_TABLE_STORAGE PathErrMsgNs path_err_msg_internal EMBED_UNUSED = {
    .resource_add = platform_resource_add,
};

typedef struct
{
    int (*file_pieces_write)(const PathCountCtx *args);
} PathCountNs;
EMBED_TABLE_LAYOUT(PathCountNs, file_pieces_write);
EMBED_TABLE_STORAGE PathCountNs path_count_internal EMBED_UNUSED = {
    .file_pieces_write = system_calls_file_pieces_write,
};

typedef struct
{
    void (*spawn_tree_end)(const IdCtx *args);
} IdNs;
EMBED_TABLE_LAYOUT(IdNs, spawn_tree_end);
EMBED_TABLE_STORAGE IdNs id_internal EMBED_UNUSED = {
    .spawn_tree_end = system_calls_spawn_tree_end,
};

typedef struct
{
    int (*thread_start)(const ThreadCtx *args);
    int (*job_start)(const ThreadCtx *args);
    void (*job_waited)(const ThreadCtx *args);
} ThreadNs;
EMBED_TABLE_LAYOUT(ThreadNs, thread_start, job_start, job_waited);
EMBED_TABLE_STORAGE ThreadNs thread_internal EMBED_UNUSED = {
    .thread_start = system_calls_thread_start,
    .job_start = thread_job_start,
    .job_waited = thread_job_waited,
};

typedef struct
{
    int (*socket_connect)(const ErrMsgCtx *args);
    void (*socket_close)(const ErrMsgCtx *args);
    int (*socket_connected_within)(const ErrMsgCtx *args);
    int (*socket_connected_time)(const ErrMsgCtx *args);
} ErrMsgNs;
EMBED_TABLE_LAYOUT(ErrMsgNs, socket_connect, socket_close, socket_connected_within, socket_connected_time);
EMBED_TABLE_STORAGE ErrMsgNs err_msg_internal EMBED_UNUSED = {
    .socket_connect = platform_socket_connect,
    .socket_close = platform_socket_close,
    .socket_connected_within = platform_socket_connected_within,
    .socket_connected_time = platform_socket_connected_time,
};

typedef struct
{
    int (*socket_write)(const BytesSizeCtx *args);
} BytesSizeNs;
EMBED_TABLE_LAYOUT(BytesSizeNs, socket_write);
EMBED_TABLE_STORAGE BytesSizeNs bytes_size_internal EMBED_UNUSED = {
    .socket_write = platform_socket_write,
};

typedef struct
{
    int (*socket_read)(const SizeBytesCtx *args);
    int (*random_bytes)(const SizeBytesCtx *args);
} SizeBytesNs;
EMBED_TABLE_LAYOUT(SizeBytesNs, socket_read, random_bytes);
EMBED_TABLE_STORAGE SizeBytesNs size_bytes_internal EMBED_UNUSED = {
    .socket_read = platform_socket_read,
    .random_bytes = platform_random_bytes,
};

typedef struct
{
    long long (*socket_some)(const CapacityCtx *args);
} CapacityNs;
EMBED_TABLE_LAYOUT(CapacityNs, socket_some);
EMBED_TABLE_STORAGE CapacityNs capacity_internal EMBED_UNUSED = {
    .socket_some = platform_socket_some,
};

typedef struct
{
    int (*start)(const FolderWatchCtx *args);
} FolderWatchNs;
EMBED_TABLE_LAYOUT(FolderWatchNs, start);
EMBED_TABLE_STORAGE FolderWatchNs folder_watch_internal EMBED_UNUSED = {
    .start = folder_watch_start,
};

typedef struct
{
    void (*temp_folder)(const FolderCtx *args);
    int (*home_folder)(const FolderCtx *args);
    int (*home_plugins)(const FolderCtx *args);
    int (*home_languages)(const FolderCtx *args);
} FolderNs;
EMBED_TABLE_LAYOUT(FolderNs, temp_folder, home_folder, home_plugins, home_languages);
EMBED_TABLE_STORAGE FolderNs folder_internal EMBED_UNUSED = {
    .temp_folder = platform_temp_folder,
    .home_folder = machine_home_folder,
    .home_plugins = machine_home_plugins,
    .home_languages = machine_home_languages,
};

typedef struct
{
    int (*event_set)(const EventCtx *args);
    void (*event_close)(const EventCtx *args);
} EventNs;
EMBED_TABLE_LAYOUT(EventNs, event_set, event_close);
EMBED_TABLE_STORAGE EventNs event_internal EMBED_UNUSED = {
    .event_set = platform_event_set,
    .event_close = platform_event_close,
};

typedef struct
{
    int (*inside)(const JupyterRootCtx *args);
    void (*full)(const JupyterRootCtx *args);
} RootNs;
EMBED_TABLE_LAYOUT(RootNs, inside, full);
EMBED_TABLE_STORAGE RootNs root_internal EMBED_UNUSED = {
    .inside = machine_inside,
    .full = machine_full,
};

typedef struct
{
    int (*program_own)(const PathCapacityCtx *args);
    int (*folder_current)(const PathCapacityCtx *args);
    int (*file_pick)(const PathCapacityCtx *args);
} PathCapacityNs;
EMBED_TABLE_LAYOUT(PathCapacityNs, program_own, folder_current, file_pick);
EMBED_TABLE_STORAGE PathCapacityNs path_capacity_internal EMBED_UNUSED = {
    .program_own = platform_program_own,
    .folder_current = platform_folder_current,
    .file_pick = platform_file_pick,
};

typedef struct
{
    int (*file_read_at)(const PathFromCtx *args);
} PathFromNs;
EMBED_TABLE_LAYOUT(PathFromNs, file_read_at);
EMBED_TABLE_STORAGE PathFromNs path_from_internal EMBED_UNUSED = {
    .file_read_at = files_read_at,
};

// the max words of one command that a program runs with
#define WORDS_MAX 512u

// the max bytes that the words of one command take
#define WORDS_TEXT (1u << 16u)

// The words of one command that a program runs with, EMBED_NULL after the last, and the bytes that they take. `full` is
// 1 where a word did not fit
typedef struct
{
    const char *word_text[WORDS_MAX + 1u];
    unsigned int count;
    char text[WORDS_TEXT];
    unsigned int used;
    int full;
} Words;

struct OwnerCtx
{
    const CellOwner *owner;
    const unsigned char *bytes_bytes_other;
};

struct FileStageCtx
{
    FileWriting *file;
    char *stage;
};

struct LineCtx
{
    VerbaLinea *line;
    FileWriting *file;
};

struct WordsWordsCtx
{
    Words *words_words_pointer;
    const char *word_text;
};

#endif
