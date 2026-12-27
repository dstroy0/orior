// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// validate_internal.h: what the validation's sources share. That is the tool read from its plugin, the work state that
// one validation reads into, the code, the prover's messages and the findings
#ifndef VALIDATE_INTERNAL_H
#define VALIDATE_INTERNAL_H
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "embed_dispatch_layout.h"
#include "validate.h"

typedef struct CliValidateProgramCtx CliValidateProgramCtx;
typedef struct CliValidateTextCtx CliValidateTextCtx;
typedef struct CliValidateTextSizeCtx CliValidateTextSizeCtx;
typedef struct CliValidateErrMsgCtx CliValidateErrMsgCtx;
typedef struct CliValidateLengthCtx CliValidateLengthCtx;
typedef struct CliValidateJsonCtx CliValidateJsonCtx;
typedef struct CliValidateTextLengthCtx CliValidateTextLengthCtx;
typedef struct CliValidateSizeCtx CliValidateSizeCtx;
typedef struct CliValidateProjectCtx CliValidateProjectCtx;
typedef struct CliValidateAnswersCtx CliValidateAnswersCtx;
typedef struct CliValidateMessagesCtx CliValidateMessagesCtx;
typedef struct CliValidateCtx CliValidateCtx;
typedef struct CliValidateAtCtx CliValidateAtCtx;
typedef struct CliValidateIdCtx CliValidateIdCtx;

// the max nodes and bytes of a tool's plugin.json, and the max barriers and flags that a tool has. Also the max bytes
// of a file validated and of its copy, words of its code, theorems, and the bytes their names take. Also the max
// messages of a check and the bytes they take, and findings and the bytes they take. Also the max nodes and bytes of
// one line of the prover's read
#define CLI_VALIDATE_NODES 65536u
#define CLI_VALIDATE_JSON_TEXT (1u << 20u)
#define CLI_VALIDATE_BARRIERS 64u
#define CLI_VALIDATE_FLAGS 256u
#define CLI_VALIDATE_CODE (1u << 23u)
#define CLI_VALIDATE_COPY (1u << 24u)
#define CLI_VALIDATE_WORDS (1u << 18u)
#define CLI_VALIDATE_THEOREMS 4096u
#define CLI_VALIDATE_NAMES (1u << 20u)
#define CLI_VALIDATE_MESSAGES 8192u
#define CLI_VALIDATE_MESSAGE_TEXT (1u << 22u)
#define CLI_VALIDATE_FINDINGS 8192u
#define CLI_VALIDATE_FINDING_TEXT (1u << 22u)
#define CLI_VALIDATE_LINE_NODES 4096u
#define CLI_VALIDATE_LINE_TEXT (1u << 20u)

// the max bytes that the code writes the file's own changed settings and the checks run in
#define CLI_VALIDATE_OWN (1u << 16u)
#define CLI_VALIDATE_CHECKS_TEXT (1u << 16u)

// a place of the work state's texts that contains none
#define CLI_VALIDATE_NONE (~0ULL)

// A limit of the machine: its name and what it is. Also the arrays of the types and the words of the messages that it
// stops a check with. Also the words, `not` in its plugin.json, that those messages do not contain, and the word that
// sets it. Also where it starts, how many times it grows a step, and how far it goes
typedef struct
{
    const char *name;
    const char *about;
    unsigned int types;
    unsigned int phrases;
    unsigned int unless;
    const char *lift;
    unsigned long long start;
    unsigned long long grow;
    unsigned long long ceiling;
} CliBarrier;

// A flag: the array of its words, the severity a use of one is, and what it means
typedef struct
{
    unsigned int words;
    unsigned int severity;
    const char *phrases;
} CliFlag;

// A tool as its plugin.json declares it: its id, name, languages and toolchain. Also its program, words, the names that
// mark a project, the words inside one, and its patience in seconds. Also its barriers and flags, and whether it
// audits, with the arrays and the line of its audit, `explains` an object
typedef struct
{
    const char *id;
    const char *name;
    unsigned int languages;
    const char *toolchain;
    const char *program;
    unsigned int args;
    unsigned int project;
    unsigned int in_project;
    unsigned long long patience;
    CliBarrier barriers[CLI_VALIDATE_BARRIERS];
    unsigned int barrier_count;
    CliFlag flags[CLI_VALIDATE_FLAGS];
    unsigned int flag_count;
    int audited;
    unsigned int declarations;
    const char *print;
    unsigned int trusted;
    unsigned int gaps;
    unsigned int explains;
    unsigned int repeats;
} Tool;

// A word of the code: where it starts and its bytes, its line and column, from 0, and its characters
typedef struct
{
    unsigned long long start;
    unsigned int size;
    unsigned int line;
    unsigned int col;
    unsigned int characters;
} CliCodeWord;

// A message of the prover's, as `lean --json` writes one a line: its severity, and lines from 0 and columns. Also where
// its text and its type are in the messages' texts
typedef struct
{
    unsigned int severity;
    unsigned int line;
    unsigned int col;
    unsigned int end_line;
    unsigned int end_col;
    unsigned long long text;
    unsigned long long text_size;
    unsigned long long type;
    unsigned long long type_size;
} CliProverMessage;

// An axiom answer the last check gave: where the theorem's name and its list of axioms are in the messages' texts
typedef struct
{
    unsigned long long name;
    unsigned long long name_size;
    unsigned long long list;
    unsigned long long list_size;
} CliAxioms;

// The messages of one check and the texts they take
typedef struct
{
    CliProverMessage message[CLI_VALIDATE_MESSAGES];
    unsigned int count;
    char text[CLI_VALIDATE_MESSAGE_TEXT];
    unsigned long long used;
} CliProverMessages;

// One thing that the check found: its place, severity and type, and the barrier that stopped the check there, -1 for
// none. Also where its message, and what its lift came to, are in the findings' texts, CLI_VALIDATE_NONE for none
typedef struct
{
    unsigned int line;
    unsigned int col;
    unsigned int end_line;
    unsigned int end_col;
    unsigned int severity;
    const char *type;
    int barrier;
    unsigned long long message;
    unsigned long long lifted;
} CliFinding;

// the max tool plugins that a look over the plugins records
#define CLI_VALIDATE_TOOLS (USER_PLUGINS + 256u)

// What a look over the tool plugins finds: each tool by its id, with the last plugin of that id. The record holds the
// plugin's place among the plugins, and whether the tool checks the language. On a second read it holds the place
// that the call looks for, and whether the read succeeds
typedef struct
{
    const char *language;
    char ids[CLI_VALIDATE_TOOLS][NAME_MAX_LEN];
    unsigned int positions[CLI_VALIDATE_TOOLS];
    int checks[CLI_VALIDATE_TOOLS];
    unsigned int count;
    unsigned int seen;
    int loading;
    unsigned int needle;
    int loaded;
} CliToolLook;

// The work state that one validation reads into: the tool's plugin.json and the tool, the code and its words, and the
// theorems' names. Also the copy checked, the first check's messages and the last's, one line of the prover's read, and
// the findings. Also the toolchains, the PATH's folders, the toolchain found, the PATH that a check runs with, and a
// check's output.
//
// Then each limit grown by its barrier's name, and the first barrier of that name, which stands for it. Also whether it
// stops the check at its ceiling, and whether it went through once lifted. Also the file's own changed settings and the
// checks run, reported. Also whether a check ran, whether the last ran out of time, and the lines of the file
typedef struct
{
    Json json;
    Tool tool;
    char code[CLI_VALIDATE_CODE];
    unsigned long long code_size;
    CliCodeWord words[CLI_VALIDATE_WORDS];
    unsigned int word_count;
    char names[CLI_VALIDATE_NAMES];
    unsigned long long name_used;
    unsigned long long theorems[CLI_VALIDATE_THEOREMS];
    unsigned int theorem_count;
    char copy[CLI_VALIDATE_COPY];
    CliProverMessages first;
    CliProverMessages last;
    JsonTreeJsonNode line_nodes[CLI_VALIDATE_LINE_NODES];
    CfgJsonToken line_tokens[CLI_VALIDATE_LINE_NODES];
    char line_text[CLI_VALIDATE_LINE_TEXT];
    CliFinding findings[CLI_VALIDATE_FINDINGS];
    unsigned int finding_count;
    char finding_text[CLI_VALIDATE_FINDING_TEXT];
    unsigned long long finding_used;
    Json manifest;
    Found found;
    char path[PATH_TEXT];
    char *output;
    unsigned long long output_size;
    unsigned long long grown[CLI_VALIDATE_BARRIERS];
    int has_grown[CLI_VALIDATE_BARRIERS];
    int stuck[CLI_VALIDATE_BARRIERS];
    unsigned long long stuck_at[CLI_VALIDATE_BARRIERS];
    int lifted[CLI_VALIDATE_BARRIERS];
    char own[CLI_VALIDATE_OWN];
    unsigned long long own_size;
    char checks[CLI_VALIDATE_CHECKS_TEXT];
    unsigned long long checks_size;
    int run_result;
    int late;
    unsigned long long lines;
    CliToolLook look;
    Words checks_words;
    int checks_hit[CLI_VALIDATE_MESSAGES];
    char checks_names[CLI_VALIDATE_BARRIERS][NAME_MAX_LEN];
} CliValidateWorkState;

// the work state of one validation taken, a cell of the temporary tier that the caller gives back. The result is the
// work, or EMBED_NULL where the cells cannot meet it (validate.c)
CliValidateWorkState *cli_validate_work_taken(void);

// whether the JSON array `array` contains the string of `length` bytes `text`; and whether `length` bytes of `text`
// contain `part` (validate_tool.c)
int cli_validate_in_array(const CliValidateJsonCtx *args);
int cli_validate_contains(const CliValidateTextLengthCtx *args);
// the tool plugin `id` read into the work state's tool: 1, or 0 where no tool plugin is of that id
int cli_validate_tool_read(const CliValidateIdCtx *args);

// the `size` bytes of text with their comments and strings blanked, into the work state's code: 1, or 0 where it is
// larger than the work state fits. The code keeps every character in its place as one. Thus each word found in it is a
// word of the code (validate_code.c)
int cli_validate_code_get(const CliValidateTextCtx *args);
// each word of the code, with its line and column, into the work state's words (validate_code.c)
void cli_validate_words_get(CliValidateWorkState *work);
// the full name of each theorem that the code declares, with the namespaces open where it declares it, into the work
// state's theorems (validate_code.c)
void cli_validate_theorems_in(CliValidateWorkState *work);
// each use of a flagged word as a finding. The use is a word, or the last part of a dotted name, with `@` before it
// or not (validate_code.c)
void cli_validate_flags_in(CliValidateWorkState *work);

// the messages in a check's output, into `messages`. The code records a line that is no message as an error with no
// place, as a crash writes one (validate_messages.c)
void cli_validate_messages_get(const CliValidateSizeCtx *args);
// the barrier that a message shows stopped the check, by its type or its words, -1 for none (validate_messages.c)
int cli_validate_barrier_get(const CliValidateMessagesCtx *args);
// the axioms that a theorem rests on, from the message that answers the line that asks for them. The call gives 1 with
// the name's start and size and the list's, or 0 where the message answers none. The field `none` is 1 where it rests
// on no axioms (validate_messages.c)
int cli_validate_axioms_get(const CliValidateTextCtx *args);

// the copy of `size` bytes of text that the code checks, into the work state's copy. The call gives the copy's size, or
// more than the work state fits where it does not fit. The code sets each `set_option <name> <value>` of the options
// `names` to its value of `values` where that is larger. The `count` options are in the order of their names. It writes
// each change into `changed`, "; " between them. Then it puts the lines that request each theorem's axioms after it
// (validate_messages.c)
unsigned long long cli_validate_copy_get(const CliValidateTextSizeCtx *args);

// the limits grown, by their barriers' names in order, into `keys`, sized for CLI_VALIDATE_BARRIERS: their count
// (validate.c)
unsigned int cli_validate_grown_keys(const CliValidateCtx *args);

// the words that run the program on `file` into `words`, with the limits' settings just before the file, where the
// prover reads its own options. The first of them is at `from`, and there are `settings` of them. The folder they run
// from goes into `dir`, sized for PATH_MAX_LEN: 1, or 0 with why given (validate_run.c)
int cli_validate_command_for(const CliValidateProgramCtx *args);
// one check run, in the tool's patience at max: 1, or 0 with why given (validate_run.c). Its output, with the error
// stream after it where it prints anything, goes into the work state's output. The seconds it took go into `seconds`,
// and whether it ran out of time into the work state
int cli_validate_check(const CliValidateErrMsgCtx *args);

// the last check's messages: the count of axiom answers (validate_axioms.c). The code records each axiom answer in
// `axioms`, which the caller sizes to the messages. It passes over each barrier's error, and the rest is the
// mathematics, each a finding
unsigned int cli_validate_mathematics(const CliValidateAnswersCtx *args);
// each axiom that a theorem rests on, past those trusted, reported (validate_axioms.c). It is a finding where the proof
// does not depend on a gap that the prover put there. The theorem's name goes into `untrusted`
void cli_validate_axioms_report(const CliValidateAnswersCtx *args);

// the first barrier of the name barrier `at` has, which is for that name's limit (validate.c)
unsigned int cli_validate_key_get(const CliValidateAtCtx *args);

// a finding put with its message, `lifted` EMBED_NULL for none (validate_report.c)
void cli_validate_finding_append(const CliValidateLengthCtx *args);
// what the checks run found, from the first check's messages and the last's, the flags and the axioms. The code writes
// it as the report of the file `path` and its `project`, EMBED_NULL for none (validate_report.c)
void cli_validate_report(const CliValidateProjectCtx *args);

struct CliValidateProgramCtx
{
    const char *program;
    const char *file;
    const char *project;
    Words *words;
    unsigned int *from;
    unsigned int *settings;
    char *dir;
    VerbaLinea *err_msg;
    CliValidateWorkState *work;
};

struct CliValidateTextCtx
{
    const char *text;
    unsigned long long size;
    unsigned long long *name;
    unsigned long long *name_size;
    unsigned long long *list;
    unsigned long long *list_size;
    CliValidateWorkState *work;
};

struct CliValidateTextSizeCtx
{
    const char *text;
    unsigned long long size;
    const char *const *names;
    const unsigned long long *values;
    unsigned int count;
    VerbaLinea *changed;
    CliValidateWorkState *work;
};

struct CliValidateErrMsgCtx
{
    VerbaLinea *err_msg;
    const Words *words_read;
    const char *dir_read;
    double *seconds;
    CliValidateWorkState *work;
};

struct CliValidateLengthCtx
{
    unsigned long long length;
    const CliFinding *finding;
    const char *message_text;
    const char *lifted;
    CliValidateWorkState *work;
};

struct CliValidateJsonCtx
{
    const Json *json;
    unsigned int array;
    const char *text;
    unsigned long long length;
    CliValidateWorkState *work;
};

struct CliValidateTextLengthCtx
{
    const char *text;
    unsigned long long length;
    const char *part;
    CliValidateWorkState *work;
};

struct CliValidateSizeCtx
{
    unsigned long long size;
    const char *output;
    CliProverMessages *messages;
    CliValidateWorkState *work;
};

struct CliValidateProjectCtx
{
    const char *project;
    const char *path;
    VerbaLinea *report;
    CliValidateWorkState *work;
};

struct CliValidateAnswersCtx
{
    unsigned int answers;
    VerbaLinea *untrusted;
    CliAxioms *axioms;
    CliValidateWorkState *work;
};

struct CliValidateMessagesCtx
{
    const CliProverMessages *messages_read;
    const CliProverMessage *message;
    CliValidateWorkState *work;
};

struct CliValidateCtx
{
    unsigned int *keys;
    CliValidateWorkState *work;
};

struct CliValidateAtCtx
{
    unsigned int at;
    CliValidateWorkState *work;
};

struct CliValidateIdCtx
{
    const char *id;
    CliValidateWorkState *work;
};

typedef struct
{
    int (*in_array)(const CliValidateJsonCtx *args);
} CliValidateJsonNs;
EMBED_TABLE_LAYOUT(CliValidateJsonNs, in_array);
EMBED_TABLE_STORAGE CliValidateJsonNs cli_validate_json_internal EMBED_UNUSED = {
    .in_array = cli_validate_in_array,
};

typedef struct
{
    int (*contains)(const CliValidateTextLengthCtx *args);
} CliValidateTextLengthNs;
EMBED_TABLE_LAYOUT(CliValidateTextLengthNs, contains);
EMBED_TABLE_STORAGE CliValidateTextLengthNs cli_validate_text_length_internal EMBED_UNUSED = {
    .contains = cli_validate_contains,
};

typedef struct
{
    int (*tool_read)(const CliValidateIdCtx *args);
} CliValidateIdNs;
EMBED_TABLE_LAYOUT(CliValidateIdNs, tool_read);
EMBED_TABLE_STORAGE CliValidateIdNs cli_validate_id_internal EMBED_UNUSED = {
    .tool_read = cli_validate_tool_read,
};

typedef struct
{
    int (*code_get)(const CliValidateTextCtx *args);
    int (*axioms_get)(const CliValidateTextCtx *args);
} CliValidateTextNs;
EMBED_TABLE_LAYOUT(CliValidateTextNs, code_get, axioms_get);
EMBED_TABLE_STORAGE CliValidateTextNs cli_validate_text_internal EMBED_UNUSED = {
    .code_get = cli_validate_code_get,
    .axioms_get = cli_validate_axioms_get,
};

typedef struct
{
    void (*messages_get)(const CliValidateSizeCtx *args);
} CliValidateSizeNs;
EMBED_TABLE_LAYOUT(CliValidateSizeNs, messages_get);
EMBED_TABLE_STORAGE CliValidateSizeNs cli_validate_size_internal EMBED_UNUSED = {
    .messages_get = cli_validate_messages_get,
};

typedef struct
{
    int (*barrier_get)(const CliValidateMessagesCtx *args);
} CliValidateMessagesNs;
EMBED_TABLE_LAYOUT(CliValidateMessagesNs, barrier_get);
EMBED_TABLE_STORAGE CliValidateMessagesNs cli_validate_messages_internal EMBED_UNUSED = {
    .barrier_get = cli_validate_barrier_get,
};

typedef struct
{
    unsigned long long (*copy_get)(const CliValidateTextSizeCtx *args);
} CliValidateTextSizeNs;
EMBED_TABLE_LAYOUT(CliValidateTextSizeNs, copy_get);
EMBED_TABLE_STORAGE CliValidateTextSizeNs cli_validate_text_size_internal EMBED_UNUSED = {
    .copy_get = cli_validate_copy_get,
};

typedef struct
{
    unsigned int (*grown_keys)(const CliValidateCtx *args);
} CliValidateNsTable;
EMBED_TABLE_LAYOUT(CliValidateNsTable, grown_keys);
EMBED_TABLE_STORAGE CliValidateNsTable cli_validate_internal EMBED_UNUSED = {
    .grown_keys = cli_validate_grown_keys,
};

typedef struct
{
    int (*command_for)(const CliValidateProgramCtx *args);
} CliValidateProgramNs;
EMBED_TABLE_LAYOUT(CliValidateProgramNs, command_for);
EMBED_TABLE_STORAGE CliValidateProgramNs cli_validate_program_internal EMBED_UNUSED = {
    .command_for = cli_validate_command_for,
};

typedef struct
{
    int (*check)(const CliValidateErrMsgCtx *args);
} CliValidateErrMsgNs;
EMBED_TABLE_LAYOUT(CliValidateErrMsgNs, check);
EMBED_TABLE_STORAGE CliValidateErrMsgNs cli_validate_err_msg_internal EMBED_UNUSED = {
    .check = cli_validate_check,
};

typedef struct
{
    void (*axioms_report)(const CliValidateAnswersCtx *args);
} CliValidateAnswersNs;
EMBED_TABLE_LAYOUT(CliValidateAnswersNs, axioms_report);
EMBED_TABLE_STORAGE CliValidateAnswersNs cli_validate_answers_internal EMBED_UNUSED = {
    .axioms_report = cli_validate_axioms_report,
};

typedef struct
{
    unsigned int (*key_get)(const CliValidateAtCtx *args);
} CliValidateAtNs;
EMBED_TABLE_LAYOUT(CliValidateAtNs, key_get);
EMBED_TABLE_STORAGE CliValidateAtNs cli_validate_at_internal EMBED_UNUSED = {
    .key_get = cli_validate_key_get,
};

typedef struct
{
    void (*finding_append)(const CliValidateLengthCtx *args);
} CliValidateLengthNs;
EMBED_TABLE_LAYOUT(CliValidateLengthNs, finding_append);
EMBED_TABLE_STORAGE CliValidateLengthNs cli_validate_length_internal EMBED_UNUSED = {
    .finding_append = cli_validate_finding_append,
};

typedef struct
{
    void (*report)(const CliValidateProjectCtx *args);
} CliValidateProjectNs;
EMBED_TABLE_LAYOUT(CliValidateProjectNs, report);
EMBED_TABLE_STORAGE CliValidateProjectNs cli_validate_project_internal EMBED_UNUSED = {
    .report = cli_validate_report,
};

#endif
