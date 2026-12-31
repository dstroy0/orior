// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file miner_internal.h
 * @brief What the sources of the stratum client share: one context, its types and its calls.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note The client is one state machine in nine sources, and g_miner is its whole state. Its four groups follow who
 *       needs them. `settings` holds what the command line gives. `work` holds what the pool gives, `shares` holds
 *       what the workers find, and `counters` holds what the whole client counts.
 * @note The threads hold no lock. The network thread alone writes the work. It writes a new record beside the published
 *       one and publishes it. It then drains the turnstiles of the workers before it writes that record again. A
 *       worker reads the work inside a pass.
 * @note The shares go from the workers to the network thread through a ticket
 *       ring. The counters are atomic words.
 */
#ifndef MINER_INTERNAL_H
#define MINER_INTERNAL_H

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"
#include "cuda_miner.h"
#include "embed_atomic.h"
#include "embed_ticket_ring.h"
#include "embed_turnstile.h"
#include "json_value.h"
#include "sha256_core.h"

/** @brief The bytes of an identity, a job's id and a short hex field, each terminated. */
#define MINER_IDENTITY_BYTES 256u
#define MINER_JOB_ID_BYTES 128u
#define MINER_WORD_HEX_BYTES 16u

/** @brief The bytes of a hash as hex, terminated, and of a coinbase part as hex, terminated. */
#define MINER_HASH_HEX_BYTES 65u
#define MINER_COINBASE_HEX_BYTES 8192u

/** @brief The entries of a merkle branch at max, and the bytes of an extranonce as hex, terminated. */
#define MINER_BRANCH_MAX 64u
#define MINER_EXTRANONCE_HEX_BYTES 64u

/** @brief The workers the client starts at max. */
#define MINER_WORKERS_MAX 256u

/** @brief The slots of the ticket ring of the shares: 2^6, far above the shares of one turn of the network thread. */
#define MINER_SHARE_SHIFT 6u
#define MINER_SHARE_SLOTS (1u << MINER_SHARE_SHIFT)

/**
 * @brief The version bits BIP320 lets a miner roll, requested in mining.configure.
 *
 * @note Bits 13 through 28. The pool answers with the subset that it permits, and this client rolls only what the pool
 *       grants. A grant of zero means no roll, and the job version stays as sent.
 */
#define MINER_VERSION_ROLLING_MASK 0x1fffe000u

/** @brief One mining.notify, kept as the pool sent it, each field a text of a fixed bound. */
struct MiningJob
{
    char job_id[MINER_JOB_ID_BYTES];
    char prevhash_hex[MINER_HASH_HEX_BYTES];
    char coinbase_head_hex[MINER_COINBASE_HEX_BYTES];
    char coinbase_tail_hex[MINER_COINBASE_HEX_BYTES];
    char merkle_branch_hex[MINER_BRANCH_MAX][MINER_HASH_HEX_BYTES];
    unsigned int merkle_branch_count;
    char version_hex[MINER_WORD_HEX_BYTES];
    char nbits_hex[MINER_WORD_HEX_BYTES];
    char ntime_hex[MINER_WORD_HEX_BYTES];
    bool clean_jobs;
    bool valid;
};

/** @brief The work every worker reads: the job, the extranonce the pool assigned, and the share difficulty. */
struct MinerWork
{
    MiningJob job;
    char extranonce1_hex[MINER_EXTRANONCE_HEX_BYTES];
    embed_word extranonce2_size;
    double difficulty;
    // The `version-rolling` mask that the pool granted at mining.configure, zero where it granted none
    embed_u32 version_mask;
};

/** @brief A share that a worker found and verified. It waits for the network thread to send it. */
struct FoundShare
{
    char job_id[MINER_JOB_ID_BYTES];
    char extranonce2_hex[MINER_EXTRANONCE_HEX_BYTES];
    char ntime_hex[MINER_WORD_HEX_BYTES];
    embed_u32 nonce;
    embed_u32 version;
    char block_hash[MINER_HASH_HEX_BYTES];
    bool meets_block_target;
};

/**
 * @brief Counters that outlive one run of the process.
 *
 * @note A figure per run resets on restart. An anchor count that drops from 1020 to 85 then looks like a fault, but it
 *       is only a fresh process. A figure needs its "since when".
 * @note Three views, because they answer different questions. The window rate says whether the device is healthy now.
 *       The run totals say what this run did. The lifetime totals say whether the work accumulates across restarts.
 */
struct LifetimeTotals
{
    embed_u64 hashes;
    embed_u64 anchors;
    embed_u64 submitted;
    embed_u64 accepted;
    embed_u64 rejected;
    double seconds;
    embed_u64 runs;
};

/** @brief What one program of the client gives the shared sources. */
struct MinerProgram
{
    CudaScanArm scan;
    // Where it is true, the client asks the pool for `version-rolling` (BIP310) and takes --check
    bool version_rolling;
};

/** @brief What the command line gives. The network thread writes it before a worker starts, and all threads read it. */
struct MinerSettings
{
    MinerProgram program;
    const char *pool_hostname;
    const char *pool_port;
    // Who gets paid. The command line or a config file sets it, and it has no default
    char payout_address[MINER_IDENTITY_BYTES];
    // The name stratum authorizes and submits under, where it is not the payout address (miner_identity)
    char stratum_user[MINER_IDENTITY_BYTES];
    double suggested_difficulty;
    // Zero means the default, which leaves one core for the person at the keyboard
    unsigned int requested_threads;
    bool background_priority;
    bool use_device;
    // Connect and parse, but never authorize, mine or submit
    bool dry_run;
};

/**
 * @brief The two records of the work. The network thread writes the record that the workers do not read, publishes it,
 * and drains the turnstiles. Thus no worker holds the other when it writes that one again.
 */
struct MinerWorkRecords
{
    MinerWork record[2];
    // The record that the network thread published last. The network thread alone reads and writes it
    unsigned int at;
    embed_atomic_uptr published;
    EmbedTurnstiles turnstiles;
};

/** @brief The ticket ring of the shares: its slots, the share of each slot, its turnstiles and its next ticket. */
struct MinerShares
{
    EmbedTicketRingSlot slot[MINER_SHARE_SLOTS];
    EmbedTicketRing ring;
    FoundShare store[MINER_SHARE_SLOTS];
    EmbedTurnstiles turnstiles;
    embed_atomic_u64 ticket;
};

/** @brief What the whole client counts. A change of the generation tells the workers to read the work again. */
struct MinerCounters
{
    // Rises whenever the work changes. Workers compare against it and drop their current work
    embed_atomic_u64 generation;
    embed_atomic_u64 extranonce2_counter;
    // Which rolled version the current work uses, below miner_version_space of the mask
    embed_atomic_u64 version_index;
    embed_atomic_u64 nonce_cursor;
    embed_atomic_u64 hashes_done;
    embed_atomic_u64 anchor_survivors;
    embed_atomic_u64 running;
    // Sha256ScanRequest reads it through a volatile int
    volatile int abandon;
};

/** @brief The state of the client. */
struct MinerContext
{
    MinerSettings settings;
    MinerWorkRecords work;
    MinerShares shares;
    MinerCounters counters;
};

extern MinerContext g_miner;

// ---------------------------------------------------------------------------------------------
// miner_text.cpp: texts, bytes and hex
// ---------------------------------------------------------------------------------------------

/** @brief One line of text to the output, with its line break. */
void miner_said(const char *text);

/** @brief One line of two texts to the output, with its line break. */
void miner_said_pair(const char *label, const char *text);

/** @brief A line that tells of a field that passes its bound. */
void miner_refused(const char *what);

/** @brief True where two terminated texts are equal. */
bool miner_text_same(const char *one, const char *other);

/** @brief The bytes of a terminated text. */
embed_word miner_text_length(const char *text);

/**
 * @brief A terminated text copied into a field of `capacity` bytes.
 *
 * @return True where it fits with its terminator, and false where it does not, the field then empty.
 */
bool miner_text_set(char *field, embed_word capacity, const char *text);

/**
 * @brief Converts a hex text to bytes.
 *
 * @param[in]  hex      Characters to convert, an even count [BORROWS].
 * @param[out] bytes    Where the bytes go [BORROWS].
 * @param[in]  capacity Bytes at bytes.
 * @return              The bytes that they encode, or 0 where the input has a bad form or passes the capacity.
 */
embed_word miner_bytes_from_hex(const char *hex, embed_u8 *bytes, embed_word capacity);

/**
 * @brief Renders bytes as hex in the order they sit in memory.
 *
 * @param[in]  bytes    Bytes to render [BORROWS].
 * @param[in]  count    How many.
 * @param[out] rendered 2 count + 1 bytes for the hex, terminated [BORROWS].
 */
void miner_hex_from_bytes(const embed_u8 *bytes, embed_word count, char *rendered);

/**
 * @brief Renders a digest the way a block explorer prints it, most significant byte first.
 *
 * @param[in]  digest   Thirty-two bytes as SHA-256 emitted them [BORROWS].
 * @param[out] rendered MINER_HASH_HEX_BYTES bytes for the reversed hex [BORROWS].
 */
void miner_block_hash(const embed_u8 *digest, char *rendered);

/**
 * @brief Renders a value as eight hex characters, most significant first.
 *
 * @param[in]  value    Number to render.
 * @param[out] rendered Nine bytes for the hex, terminated [BORROWS].
 */
void miner_hex_from_word(embed_u32 value, char *rendered);

/** @brief A hex field read as a word, as strtoul reads it. */
embed_u32 miner_word_from_hex(const char *hex);

/**
 * @brief Writes a word into a header field, little-endian, as the header stores its numbers.
 *
 * @param[out] field Four bytes to write [BORROWS].
 * @param[in]  value The number to store.
 */
void miner_field_written(embed_u8 *field, embed_u32 value);

/** @brief A word read from a header field, little-endian, the inverse of miner_field_written. */
embed_u32 miner_field_read(const embed_u8 *field);

// ---------------------------------------------------------------------------------------------
// miner_work.cpp: the counters, the work and the shares
// ---------------------------------------------------------------------------------------------

/** @brief A counter read, with acquire ordering. */
embed_u64 miner_counter_read(const embed_atomic_u64 *word);

/** @brief A counter added to, and its value before the add. */
embed_u64 miner_counter_added(embed_atomic_u64 *word, embed_u64 value);

/** @brief A counter set, with release ordering. */
void miner_counter_set(embed_atomic_u64 *word, embed_u64 value);

/** @brief The work and the ring at rest: no job, an extranonce2 of four bytes and difficulty 1, published. */
void miner_work_begun(void);

/**
 * @brief The published work copied into the worker's own record, inside a pass through the turnstiles.
 *
 * @param[out] work    The worker's record [BORROWS].
 * @param[in]  address The worker's address, an immutable place that selects its lane [BORROWS].
 */
void miner_work_read(MinerWork *work, const void *address);

/** @brief On the network thread: the record that the workers do not read, a copy of the published one, to change. */
MinerWork *miner_work_next(void);

/** @brief On the network thread: the record miner_work_next gave published, and every pass on the other waited out. */
void miner_work_published(void);

/** @brief On the network thread: the work as it published it last. */
const MinerWork *miner_work_current(void);

/**
 * @brief A share put in the ring for the network thread. A slot that the network thread has not given back yet waits.
 *        Thus no ticket stays with no share.
 *
 * @param[in] share   The share [BORROWS].
 * @param[in] address The worker's address, an immutable place that selects its lane [BORROWS].
 */
void miner_share_posted(const FoundShare *share, const void *address);

/**
 * @brief On the network thread: the share of ticket `taken` popped where the worker pushed it, copied out, and its slot
 *        given back.
 *
 * @return True where a share was there, which then is at `share`.
 */
bool miner_share_taken(embed_u64 taken, FoundShare *share);

// ---------------------------------------------------------------------------------------------
// miner_version.cpp: the roll of the header version (BIP310, BIP320)
// ---------------------------------------------------------------------------------------------

/**
 * @brief How many distinct versions the mask can express: 2 to the count of one bits.
 *
 * @param[in] rolling_mask The negotiated `version-rolling` mask.
 * @return                 The count of distinct rolled versions, in sixty-four bits.
 */
embed_u64 miner_version_space(embed_u32 rolling_mask);

/**
 * @brief The header version for a given roll index: the job version with the masked bits replaced.
 *
 * @param[in] base_version The version the pool sent in the job.
 * @param[in] rolling_mask The negotiated `version-rolling` mask, zero to disable.
 * @param[in] index        Which rolled version, below miner_version_space(rolling_mask).
 * @return                 The version to write into the header.
 */
embed_u32 miner_version_from_index(embed_u32 base_version, embed_u32 rolling_mask, embed_u64 index);

/** @brief The checks of the roll, with no network and no device. The count that failed, zero where every one passed. */
int miner_version_checked(void);

// ---------------------------------------------------------------------------------------------
// miner_header.cpp: the header of a job, and the checks of a dry run
// ---------------------------------------------------------------------------------------------

/**
 * @brief Builds the eighty header bytes for one job, one extranonce2, and one rolled version.
 *
 * @param[in]  job             The job to build from [BORROWS].
 * @param[in]  extranonce1_hex Extranonce the pool assigned at subscribe [BORROWS].
 * @param[in]  extranonce2_hex Extranonce this client chose [BORROWS].
 * @param[in]  version         The header version, already rolled where the pool grants it.
 * @param[out] header          Eighty bytes to fill [BORROWS].
 * @return                     True where every field decoded.
 */
bool miner_header_built(const MiningJob &job, const char *extranonce1_hex, const char *extranonce2_hex,
                        embed_u32 version, embed_u8 *header);

/**
 * @brief The parts of a scan request that a header gives: its midstate and the three words that a nonce does not touch.
 *
 * @param[in]  header  Eighty header bytes [BORROWS].
 * @param[out] request The request, cleared first [BORROWS].
 */
void miner_request_begun(const embed_u8 *header, Sha256ScanRequest *request);

/** @brief Prints what a new job resolved to. A byte order defect is then visible immediately. */
void miner_job_reported(const MiningJob &job);

/**
 * @brief Builds a header from a live job and reports whether every field landed where it must.
 *
 * @param[in] job              The job just received [BORROWS].
 * @param[in] extranonce1_hex  Extranonce the pool assigned [BORROWS].
 * @param[in] extranonce2_size How wide the pool wants extranonce2.
 * @return                     True where every check passed.
 */
bool miner_job_checked(const MiningJob &job, const char *extranonce1_hex, embed_word extranonce2_size);

// ---------------------------------------------------------------------------------------------
// miner_worker.cpp: the workers
// ---------------------------------------------------------------------------------------------

/**
 * @brief One mining worker: claims nonce ranges for the current job until the work changes.
 *
 * @param[in] context The worker's index, an int. Only the device's choice reads it [BORROWS].
 * @note Worker zero makes every call that reaches the GPU. On Linux only the first thread of a program can make such a
 *       call. A client for Linux must thus run the loop of worker zero on its first thread.
 */
void miner_worker(void *context);

// ---------------------------------------------------------------------------------------------
// miner_totals.cpp: the counters that outlive one run, and the report
// ---------------------------------------------------------------------------------------------

/** @brief What the network thread counts, and when it reported last. */
struct MinerRun
{
    embed_u64 submitted;
    embed_u64 accepted;
    embed_u64 rejected;
    embed_u64 next_submit_id;
    embed_u64 share_ticket;
    embed_u64 last_hashes;
    unsigned long long started;
    unsigned long long last_report;
    LifetimeTotals lifetime;
};

/** @brief The run at its start: its clock, and the totals of the earlier runs read, shown and saved with one run more.
 */
void miner_run_begun(MinerRun *run);

/** @brief The figures of the run shown and saved, where two seconds passed since the last report. */
void miner_run_reported(MinerRun *run);

// ---------------------------------------------------------------------------------------------
// miner_message.cpp: the messages of the pool, and the shares sent to it
// ---------------------------------------------------------------------------------------------

/** @brief What a message of the pool asks of the loop that read it. */
enum MinerMessageAnswer
{
    MINER_MESSAGE_READ = 1,
    MINER_MESSAGE_CHECKS_HELD, // the dry run is over, and every check of its job passed
    MINER_MESSAGE_CHECKS_FAILED
};

/** @brief What stratum authorizes and submits as: the user where the command line gives one, else the address. */
const char *miner_identity(void);

/** @brief One line of the pool read and done. A line with no message in it changes nothing. */
MinerMessageAnswer miner_message_done(const char *line, embed_word size, MinerRun *run);

/**
 * @brief The mining.submit line of one share, and the lines that tell of it.
 *
 * @param[in]     share    The share [BORROWS].
 * @param[in,out] run      The run, whose submit id and count rise by one [BORROWS].
 * @param[out]    payload  The line, terminated [BORROWS].
 * @param[in]     capacity Bytes at payload.
 */
void miner_share_written(const FoundShare *share, MinerRun *run, char *payload, embed_word capacity);

// ---------------------------------------------------------------------------------------------
// miner_settings.cpp: the command line
// ---------------------------------------------------------------------------------------------

/** @brief The command line read into the settings of g_miner. False where a value passes the bound of its text. */
bool miner_settings_read(const MinerProgram *program, int argument_count, char **arguments);

/**
 * @brief The identity of the settings refused or shown. True where the client can go on.
 *
 * @note Fail closed. A miner with no address, or with the example address, mines for someone else. A refusal costs a
 *       restart, and a guess costs the earnings.
 * @note An account pool identifies by worker name, and keeps the payout destination in an account setting. Thus --user
 *       alone is a complete identity there. An address pool still needs the address.
 */
bool miner_identity_accepted(const MinerSettings *settings);

// ---------------------------------------------------------------------------------------------
// miner_client.cpp: the connection and the loop of the network thread
// ---------------------------------------------------------------------------------------------

/** @brief The client from its command line to its end. The exit code of the program. */
int miner_client_run(const MinerProgram *program, int argument_count, char **arguments);

#endif
