// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// miner_message.cpp: the messages of the pool, each done as it comes, and the line that submits a share
#include "miner_internal.h"

/** @brief The JSON document of the line that the network thread reads. It stays for the life of the process. */
static JsonDocument s_message;

// Two types of pool exist, and they key on different things. The pools ckpool and Ocean take a Bitcoin address as the
// worker name, and they pay to it directly. Braiins and the other account pools take an account worker name, and they
// keep the payout destination in an account setting. There the address is not the identity, and the client must not
// send it.
//
// The password field stays "x" either way. The stratum password of a pool is not an account password. Never put an
// account password on this wire
const char *miner_identity(void)
{
    const MinerSettings *const settings = &g_miner.settings;
    return (settings->stratum_user[0] == '\0') ? settings->payout_address : settings->stratum_user;
}

/** @brief The text of a JSON node copied into a field. True where the node is a text and it fits. */
static bool field_taken(const JsonDocument *document, unsigned int node, char *field, embed_word capacity)
{
    return miner_text_set(field, capacity, json_text(document, node));
}

/** @brief The merkle branch of a mining.notify read into the job. True where each entry is inside the bounds. */
static bool branch_taken(const JsonDocument *document, unsigned int branch, MiningJob &job)
{
    bool fits = true;
    job.merkle_branch_count = 0u;
    for (unsigned int at = 0u; fits && (at < json_count(document, branch)); at += 1u)
    {
        const unsigned int entry = json_at(document, branch, at);
        if (json_is_string(document, entry))
        {
            fits = (job.merkle_branch_count < MINER_BRANCH_MAX) &&
                   field_taken(document, entry, job.merkle_branch_hex[job.merkle_branch_count], MINER_HASH_HEX_BYTES);
            job.merkle_branch_count += fits ? 1u : 0u;
        }
    }
    return fits;
}

/**
 * @brief Reads a mining.notify into a job.
 *
 * @param[in]  document The message [BORROWS].
 * @param[in]  params   Parameter array as sent.
 * @param[out] job      Where the job lands [BORROWS].
 * @return              True where every field was present, the right type, and inside its bound.
 * @note The order is job_id, prevhash, coinb1, coinb2, merkle_branch, version, nbits, ntime, clean_jobs. A live job
 *       confirms this order, and it is not an assumption.
 */
static bool job_from_notify(const JsonDocument *document, unsigned int params, MiningJob &job)
{
    static const unsigned int TEXTS[7] = {0u, 1u, 2u, 3u, 5u, 6u, 7u};
    if ((json_type(document, params) != JsonType::Array) || (json_count(document, params) < 9u))
    {
        return false;
    }
    unsigned int field[9];
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        field[at] = json_at(document, params, at);
    }
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        if (!json_is_string(document, field[TEXTS[at]]))
        {
            return false;
        }
    }

    const bool fits = field_taken(document, field[0], job.job_id, EMBED_SIZEOF(job.job_id)) &&
                      field_taken(document, field[1], job.prevhash_hex, EMBED_SIZEOF(job.prevhash_hex)) &&
                      field_taken(document, field[2], job.coinbase_head_hex, EMBED_SIZEOF(job.coinbase_head_hex)) &&
                      field_taken(document, field[3], job.coinbase_tail_hex, EMBED_SIZEOF(job.coinbase_tail_hex)) &&
                      branch_taken(document, field[4], job) &&
                      field_taken(document, field[5], job.version_hex, EMBED_SIZEOF(job.version_hex)) &&
                      field_taken(document, field[6], job.nbits_hex, EMBED_SIZEOF(job.nbits_hex)) &&
                      field_taken(document, field[7], job.ntime_hex, EMBED_SIZEOF(job.ntime_hex));
    if (!fits)
    {
        miner_refused("a field of mining.notify passes the bound of its text");
        return false;
    }
    job.clean_jobs = document->node[field[8]].boolean;
    job.valid = true;
    return true;
}

/** @brief A mining.notify: its job published to the workers, and in a dry run its checks. */
static MinerMessageAnswer notify_done(const JsonDocument *document, unsigned int params)
{
    static MiningJob s_job;
    MinerCounters *const counters = &g_miner.counters;
    if (!job_from_notify(document, params, s_job))
    {
        return MINER_MESSAGE_READ;
    }
    miner_work_next()->job = s_job;
    miner_work_published();
    counters->abandon = 1;
    miner_counter_set(&counters->nonce_cursor, 0u);
    (void)miner_counter_added(&counters->generation, 1u);
    counters->abandon = 0;
    miner_job_reported(s_job);
    if (!g_miner.settings.dry_run)
    {
        return MINER_MESSAGE_READ;
    }

    const MinerWork *const current = miner_work_current();
    const bool passed = miner_job_checked(s_job, current->extranonce1_hex, current->extranonce2_size);
    miner_said_pair("\n  DRY RUN RESULT: ", passed ? "every check held" : "CHECKS FAILED");
    return passed ? MINER_MESSAGE_CHECKS_HELD : MINER_MESSAGE_CHECKS_FAILED;
}

/** @brief A mining.set_difficulty: the share difficulty of the work from here on. */
static void difficulty_done(const JsonDocument *document, unsigned int params)
{
    const unsigned int first = json_at(document, params, 0u);
    if (json_type(document, first) != JsonType::Number)
    {
        return;
    }
    const double difficulty = document->node[first].number;
    miner_work_next()->difficulty = difficulty;
    miner_work_published();
    (void)miner_counter_added(&g_miner.counters.generation, 1u);

    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "\n[DIFF] share difficulty ");
    mmgr_line_fixed(output_line, difficulty, 4u, 0u, EMBED_FALSE);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

/** @brief The reply to mining.configure: the `version-rolling` mask that the pool granted, zero where it granted none.
 */
static void configure_done(const JsonDocument *document, unsigned int outcome)
{
    const unsigned int enabled = json_member(document, outcome, "version-rolling");
    const unsigned int granted = json_member(document, outcome, "version-rolling.mask");
    embed_u32 mask = 0u;
    if ((json_type(document, enabled) == JsonType::Boolean) && document->node[enabled].boolean &&
        json_is_string(document, granted))
    {
        mask = miner_word_from_hex(json_text(document, granted)) & MINER_VERSION_ROLLING_MASK;
    }
    miner_work_next()->version_mask = mask;
    miner_work_published();
    if (mask == 0u)
    {
        miner_said("[CONFIGURE] version-rolling not granted; mining the nonce and extranonce2 only");
        return;
    }

    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "[CONFIGURE] version-rolling on, granted_mask ");
    mmgr_line_hex(output_line, mask, 8u);
    mmgr_line_put(output_line, ", ");
    // Explicit cast gives the count its type of the line
    mmgr_line_decimal(output_line, (unsigned long long)miner_version_space(mask), 1u);
    mmgr_line_put(output_line, " versions per extranonce2\n");
    platform_line_out_ended();
}

/**
 * @brief The reply to mining.subscribe. Element one is extranonce1, and element two is the width of extranonce2. The
 *        client must keep both.
 */
static void subscribe_done(const JsonDocument *document, unsigned int outcome)
{
    const unsigned int extranonce1 = json_at(document, outcome, 1u);
    const unsigned int extranonce2 = json_at(document, outcome, 2u);
    if (!json_is_string(document, extranonce1))
    {
        return;
    }
    MinerWork *const next = miner_work_next();
    if (!field_taken(document, extranonce1, next->extranonce1_hex, EMBED_SIZEOF(next->extranonce1_hex)))
    {
        miner_refused("the extranonce1 of the subscribe reply passes the bound of its text");
    }
    if (json_type(document, extranonce2) == JsonType::Number)
    {
        // Explicit cast reads the count of bytes that the pool gives as a number
        next->extranonce2_size = (embed_word)document->node[extranonce2].number;
    }
    miner_work_published();

    const MinerWork *const current = miner_work_current();
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "[SUBSCRIBE] extranonce1 ");
    mmgr_line_put(output_line, current->extranonce1_hex);
    mmgr_line_put(output_line, ", extranonce2 ");
    mmgr_line_decimal(output_line, current->extranonce2_size, 1u);
    mmgr_line_put(output_line, " bytes\n");
    platform_line_out_ended();
}

/** @brief The reply to a mining.submit: the share counted, and the reason shown where the pool refuses it. */
static void submit_done(const JsonDocument *document, unsigned int message, unsigned int outcome, MinerRun *run)
{
    if ((json_type(document, outcome) == JsonType::Boolean) && document->node[outcome].boolean)
    {
        run->accepted += 1u;
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n[SHARE] accepted (");
        // Explicit casts give each count its type of the line
        mmgr_line_decimal(output_line, (unsigned long long)run->accepted, 1u);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, (unsigned long long)run->submitted, 1u);
        mmgr_line_put(output_line, ")\n");
        platform_line_out_ended();
        return;
    }

    run->rejected += 1u;
    const unsigned int failure = json_member(document, message, "error");
    const unsigned int parts = (json_type(document, failure) == JsonType::Array) ? json_count(document, failure) : 0u;
    const char *reason = "unspecified";
    for (unsigned int at = 0u; at < parts; at += 1u)
    {
        const unsigned int part = json_at(document, failure, at);
        reason = json_is_string(document, part) ? json_text(document, part) : reason;
    }
    miner_said_pair("\n[SHARE] REJECTED: ", reason);
}

MinerMessageAnswer miner_message_done(const char *line, embed_word size, MinerRun *run)
{
    const JsonDocument *const document = &s_message;
    const unsigned int message = (size != 0u) ? json_parse(line, size, &s_message) : JSON_ABSENT;
    if (message == JSON_ABSENT)
    {
        return MINER_MESSAGE_READ;
    }

    const unsigned int method = json_member(document, message, "method");
    const unsigned int params = json_member(document, message, "params");
    const char *const name = json_is_string(document, method) ? json_text(document, method) : "";
    if (miner_text_same(name, "mining.notify"))
    {
        return notify_done(document, params);
    }
    if (miner_text_same(name, "mining.set_difficulty"))
    {
        difficulty_done(document, params);
        return MINER_MESSAGE_READ;
    }

    // a reply, by the id of its request: 0 for configure, 1 for subscribe, and 100 and above for each submit
    const unsigned int identifier = json_member(document, message, "id");
    const unsigned int outcome = json_member(document, message, "result");
    if (json_type(document, identifier) != JsonType::Number)
    {
        return MINER_MESSAGE_READ;
    }
    const double number = document->node[identifier].number;
    if ((number == 0.0) && g_miner.settings.program.version_rolling)
    {
        configure_done(document, outcome);
    }
    else if (number == 1.0)
    {
        subscribe_done(document, outcome);
    }
    else if (number >= 100.0)
    {
        submit_done(document, message, outcome, run);
    }
    return MINER_MESSAGE_READ;
}

void miner_share_written(const FoundShare *share, MinerRun *run, char *payload, embed_word capacity)
{
    const embed_u32 version_mask = miner_work_current()->version_mask;
    char nonce_hex[9];
    miner_hex_from_word(share->nonce, nonce_hex);

    VerbaLinea line = mmgr_line_over(payload, capacity);
    mmgr_line_put(&line, "{\"id\":");
    mmgr_line_decimal(&line, run->next_submit_id, 1u);
    mmgr_line_put(&line, R"(,"method":"mining.submit","params":[")");
    mmgr_line_put(&line, miner_identity());
    mmgr_line_put(&line, "\",\"");
    mmgr_line_put(&line, share->job_id);
    mmgr_line_put(&line, "\",\"");
    mmgr_line_put(&line, share->extranonce2_hex);
    mmgr_line_put(&line, "\",\"");
    mmgr_line_put(&line, share->ntime_hex);
    mmgr_line_put(&line, "\",\"");
    mmgr_line_put(&line, nonce_hex);
    if (version_mask != 0u)
    {
        // BIP310: the sixth parameter carries only the bits that the miner rolled, masked to the granted bits. The full
        // version sets bits outside the mask, and the pool then rejects it. The pool builds the header as
        // (job_version & ~mask) | this, and that is the header that the miner hashed
        char rolled_hex[9];
        miner_hex_from_word(share->version & version_mask, rolled_hex);
        mmgr_line_put(&line, "\",\"");
        mmgr_line_put(&line, rolled_hex);
    }
    mmgr_line_put(&line, "\"]}\r\n");
    (void)mmgr_line_finish(&line);
    run->next_submit_id += 1u;
    run->submitted += 1u;

    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "\n[SUBMIT] nonce ");
    mmgr_line_put(output_line, nonce_hex);
    mmgr_line_put(output_line, "  hash ");
    mmgr_line_put(output_line, share->block_hash);
    mmgr_line_put(output_line, share->meets_block_target ? "\n[BLOCK] this hash meets the network target.\n" : "\n");
    platform_line_out_ended();
}
