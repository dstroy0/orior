// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// run_channel_internal.h: what the modules of the run channel share. The run gets each question as blobs of its .qry
// (qry_member.h). The carrier carries it in a process of its own, or many questions in one. The blob that the carrier
// passed for each question is the answer to that question, and the run reads it back. The round that a carrier is about
// to carry goes to disk as critical, before the carrier starts. The carrier never carries a round whose record the run
// cannot put on disk.
//
// Here are its includes, and the bounds of a line, a list and an answer. Then the state of the channel, the record, and
// the functions that one module reads from another
#ifndef RUN_CHANNEL_INTERNAL_H
#define RUN_CHANNEL_INTERNAL_H

#include "../run_channel.h"

#include "../../../../../../../includes/file_defs/kqr/kqr_record.h"
#include "../../../../../../../includes/file_defs/ksc/ksc.h"
#include "../../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../interface/interface.h"
#include "../../overseer/overseer.h"
#include "verba_scribo/verba_linea.h"

// the max words that start a carrier, its pop or its cross. There is room for the own words of the carrier, its gated
// list, its lessons, its dry flags, the machine file and the layout. Then the longest of them
#define RUN_CARRIER_WORDS 12u

#define RUN_PATH_MAX_LEN 1024u

// the longest name of a blob the channel passes
#define RUN_NAME_MAX_LEN 32u

#define RUN_ANSWER_MAX_LEN (16u + (RUN_CASES_MAX * 17u))

// the longest line of a round's list: three names, three counts and their spaces
#define RUN_LINE_MAX_LEN ((3u * RUN_NAME_MAX_LEN) + 64u)

// the max of a carrier's output retained in its blob, and the line before it that reports how the carrier ended
#define RUN_CARRIER_OUTPUT (1u << 20u)

#define RUN_CARRIER_ENDING 192u

// the room that the trace of the teacher gathers in before the call passes it to the run
#define RUN_TRACE_ROOM (1u << 20u)

// a question's cases as the carrier reads them: a case a line, its eight words in hex, each at max eight digits
#define RUN_CASES_TEXT (RUN_CASES_MAX * ((RUN_IN_WORDS * 9u) + 1u))

// the list of the round as the airlock reads it, with the answers of each question named after the prefix. Then the
// refusals that its cross passes the teacher, one line for each, `<answers stem> <registers> <why>`
// (measuring_stick_query.c)
#define RUN_AIRLOCK_LIST "airlock.txt"

#define RUN_AIRLOCK_ANSWERS "airlock_"

#define RUN_AIRLOCK_GATED "airlock_gated.txt"

// what the cross read clear, a line `<stem> <operation> <low> <high>` each, for the conferences the gate calls
#define RUN_AIRLOCK_READ "airlock_read.txt"

typedef struct
{
    char word[RUN_CARRIER_WORDS][RUN_PATH_MAX_LEN];
    unsigned int words;
    // the airlock. It has the words that start the carrier with the part taken out, which pops the container of each
    // question (`--list <list>` put after them). It has those that start the reader of the vendor over the containers
    // (the list put after its first word). Then the gated list that the carrier reads, named by its `--gated`, and 1
    // where the carrier gets one at all
    char pop[RUN_CARRIER_WORDS][RUN_PATH_MAX_LEN];
    unsigned int pop_words;
    char cross[RUN_CARRIER_WORDS][RUN_PATH_MAX_LEN];
    unsigned int cross_words;
    char gated_list[RUN_PATH_MAX_LEN];
    int gated_given;
    // the faulted table of the part that the carrier reads, named by its `--faulted`, and 1 where the carrier gets one
    char faulted_table[RUN_PATH_MAX_LEN];
    int faulted_given;
    // the sequence of the list the airlock last read: what its cross passes comes after it
    unsigned long long airlock_began;
    // the nanoseconds that the airlock, its pop and its cross within it, and the carrier took since the channel opened
    // (run_channel_clocks)
    unsigned long long airlock_nanoseconds;
    unsigned long long pop_nanoseconds;
    unsigned long long cross_nanoseconds;
    unsigned long long carried_nanoseconds;
    unsigned long long limit_microseconds;
    int open;
    // 1 where the carrier's only word is `dry`, and the count of questions written so far
    int dry;
    unsigned int dry_written;
    // 1 where the own words of the carrier include --dry. It stops before the driver, with every round through the
    // airlock as a live one, and R stores nothing that it answers
    int stopped;
    // 1 where the carrier whose answers the call now reads ended clean, with exit code 0. A refusal that it wrote is
    // the own word of the part, read where a conference decides on it (run_channel_line_ruled)
    int carrier_clean;
    // 1 where the conference closed a panic on the line as a clean refusal. The part faulted or hung on that question,
    // and the context of the process that carried it can be corrupt (run_channel_carried_many)
    int context_lost;
    // the run that the call passes every blob of the channel to
    QryShared *buffer;
    // the bytes of the list of a round in s_channel_list
    size_t list_size;
} RunChannel;

// the room of the list of a round, a record at max half a ring
#define RUN_LIST_ROOM (QRY_WRITER_RING_BYTES / 2ULL)

// how many registers past the highest that its code names a container declares, as the part answered it. Then the
// mark of no answer, under which the call clears no refusal of a register past the count of a kernel
#define RUN_REGISTERS_UNANSWERED 0xffffffffu

// the max registers a kernel allots a thread, R254 the highest a field names short of RZ
#define RUN_REGISTERS_MAX 255ULL

// the max questions run_channel_put_many queries together, the rest queried after them
#define RUN_QUESTIONS_MAX 65536u

extern RunChannel s_channel;
extern unsigned int s_registers_past;
extern char s_answer_line[RUN_ANSWER_MAX_LEN];
extern char s_carrier_output[RUN_CARRIER_OUTPUT];
// the list of a round: the dry run's every question, passed whole once the channel closes, or a carried round's,
// passed before its carrier starts
extern char s_channel_list[RUN_LIST_ROOM];
// the questions of the round that run_channel_carried_many carries, 1 at each question that faulted the part. The list
// of a round leaves out each of them, and no process carries it again
extern unsigned char s_faulted[RUN_QUESTIONS_MAX];
extern char s_carrier_text[RUN_CARRIER_ENDING + RUN_CARRIER_OUTPUT];
extern char s_cases_text[RUN_CASES_TEXT];
extern KqrRecord s_record;
extern char s_record_path[1024];
extern char s_airlock_output[RUN_CARRIER_OUTPUT];

void run_channel_conference_called(const RunQuestion *question, const char *how, const unsigned char *output,
                                   unsigned long long output_size);
unsigned long long run_channel_on_line(void);
void run_channel_line_ruled(const RunQuestion *question);
void run_channel_halted(RunQuestion *const *questions, unsigned int first, unsigned int count);
void run_channel_panic_written(unsigned int questions, unsigned long long round, const InterfaceAnswer *answer,
                               unsigned int answered, const char *carrying);
int run_channel_listed(const char *line, size_t length);
int run_channel_write(const RunQuestion *question, const char *code_name, const char *cases_name);
void run_channel_read(RunQuestion *question, const QryRecord *answer);
// The span of the lines of each question of `list`, a list of the airlock of `size` bytes, from `first` to `count`.
// A line of a question starts with its stem (RUN_AIRLOCK_ANSWERS, then the stem of its answers) and a space. The span
// of the question at `at` goes from s_spans_from[at] to s_spans_to[at], and holds lines of other questions where the
// list mixes them. A question with no line gets an empty span. The call walks the list once
void run_channel_spans(const unsigned char *list, unsigned long long size, unsigned int first, unsigned int count,
                       int alone);
extern unsigned long long s_spans_from[RUN_QUESTIONS_MAX];
extern unsigned long long s_spans_to[RUN_QUESTIONS_MAX];
// The latest record of each question of the round from `first` to `count` that did not fault. Each record is at the
// place `from` or past it. It goes into s_round_records at the place of the question. Its name is `prefix`, then the
// name of its answers (run_channel_named). The call reads the run once (qry_member_latest_named)
void run_channel_round_read(unsigned int first, unsigned int count, int alone, const char *prefix,
                            unsigned long long from);
extern const QryRecord *s_round_records[RUN_QUESTIONS_MAX];
void run_channel_dry_written(RunQuestion *question);
void run_channel_identity(const RunQuestion *question, KqrIdentity *identity);
int run_channel_recorded(RunQuestion *question);
void run_channel_stored(const RunQuestion *question);
void run_channel_list_line(unsigned int place, char *line);
unsigned long long run_channel_round_passed(void);
int run_channel_airlocked(unsigned int questions, char *refused, size_t room);
void run_channel_named(unsigned int at, int alone, char *code_name, char *cases_name, char *answers_name);
void run_channel_trace_line(const char *message);
void run_channel_refused(RunQuestion *question, const char *message);
void run_channel_started_refused(RunQuestion *question);
void run_channel_ending_refused(RunQuestion *question, const InterfaceAnswer *answer);
void run_channel_counted(char *text, size_t room, unsigned long long count);
size_t run_channel_list_line_written(char *line, size_t room, const char *code_name, const char *cases_name,
                                     const char *answers_name, const RunQuestion *question);
int run_channel_relisted(RunQuestion *const *questions, unsigned int first, unsigned int count, int alone);
void run_channel_check_traced(const RunQuestion *question, const char *message);
unsigned int run_channel_raised(RunQuestion *const *questions, unsigned int first, unsigned int count, int alone);
int run_channel_checked(RunQuestion *const *questions, unsigned int first, unsigned int count, int alone, char *refused,
                        size_t room);
void run_channel_output_passed(const InterfaceAnswer *answer);
void run_channel_traced(RunQuestion *const *questions, unsigned int count, const char *how);
int run_channel_carried(RunQuestion *question);
unsigned int run_channel_carried_many(RunQuestion *const *questions, unsigned int count);
// The carrier that follows the rounds ends: the call passes QRY_ROUND_END and waits for its end. The wait is at max
// the limit of the last round that it carried. Then the call ends it, and passes its output to the run. Where no
// carrier follows, the call does nothing
void run_channel_follower_ended(void);
// every carrier on standby ended: the record QRY_STANDBY_END, then the wait for each to end
void run_channel_standbys_ended(void);
// the host's clock in nanoseconds, read only against itself
unsigned long long run_channel_now(void);

#endif
