// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// miner_settings.cpp: the command line, and the identity that the client mines for
#include "miner_internal.h"

/** @brief Where to mine. Overridable on the command line. */
#define MINER_POOL_HOSTNAME "solo.ckpool.org"
#define MINER_POOL_PORT "3333"

/**
 * @brief The share difficulty that the client asks for.
 *
 * @note Vardiff can climb to 10000 after a flood of false submissions. At this hash rate, that is one share every six
 *       hours. This difficulty produces shares while a person watches the client.
 */
#define MINER_DIFFICULTY 16.0

/**
 * @brief An example address that belongs to nobody here.
 *
 * @note This is the example address from the BIP-173 test vectors, reprinted in a great many tutorials. Anything it
 *       earns goes to whoever holds that key. The client keeps it only to refuse it by name as a payout address.
 */
#define MINER_EXAMPLE_ADDRESS "bc1qxy2kgdygjrsqtzq2n0yrf2493p83kkfjhx0wlh"

/** @brief One option with no value read into the settings. True where `argument` is such an option. */
static bool switch_taken(const char *argument, MinerSettings *settings)
{
    if (miner_text_same(argument, "--normal-priority"))
    {
        settings->background_priority = false;
        return true;
    }
    if (miner_text_same(argument, "--no-gpu"))
    {
        settings->use_device = false;
        return true;
    }
    if (miner_text_same(argument, "--dry-run"))
    {
        settings->dry_run = true;
        return true;
    }
    return false;
}

/**
 * @brief One option with its value read into the settings.
 *
 * @param[in]     argument The option [BORROWS].
 * @param[in]     value    Its value. The settings keep the address of a host and a port [BORROWS].
 * @param[in,out] settings The settings [BORROWS].
 * @param[out]    fits     False where the value passes the bound of its text, and unchanged else [BORROWS].
 * @return                 True where `argument` is such an option.
 */
static bool value_taken(const char *argument, const char *value, MinerSettings *settings, bool *fits)
{
    if (miner_text_same(argument, "--address"))
    {
        *fits = miner_text_set(settings->payout_address, EMBED_SIZEOF(settings->payout_address), value);
    }
    else if (miner_text_same(argument, "--user"))
    {
        *fits = miner_text_set(settings->stratum_user, EMBED_SIZEOF(settings->stratum_user), value);
    }
    else if (miner_text_same(argument, "--pool"))
    {
        settings->pool_hostname = value;
    }
    else if (miner_text_same(argument, "--port"))
    {
        settings->pool_port = value;
    }
    else if (miner_text_same(argument, "--difficulty"))
    {
        settings->suggested_difficulty = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = value, .end = EMBED_NULL);
    }
    else if (miner_text_same(argument, "--threads"))
    {
        // Explicit cast: the bound of the workers cuts a count past a word
        settings->requested_threads = (unsigned int)(unsigned long)EMBED_CALL(
            cellul.to_ulong_in, TransfiguroCfg, .src = value, .end = EMBED_NULL, .base = 10);
    }
    else
    {
        return false;
    }
    return true;
}

bool miner_settings_read(const MinerProgram *program, int argument_count, char **arguments)
{
    MinerSettings *const settings = &g_miner.settings;
    settings->program = *program;
    settings->pool_hostname = MINER_POOL_HOSTNAME;
    settings->pool_port = MINER_POOL_PORT;
    settings->suggested_difficulty = MINER_DIFFICULTY;
    settings->background_priority = true;
    settings->use_device = true;

    for (int index = 1; index < argument_count; index += 1)
    {
        bool fits = true;
        if (switch_taken(arguments[index], settings) || ((index + 1) >= argument_count))
        {
            continue;
        }
        const bool taken = value_taken(arguments[index], arguments[index + 1], settings, &fits);
        if (!fits)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "\n[REFUSED] ");
            mmgr_line_put(output_line, arguments[index]);
            mmgr_line_put(output_line, " passes the bound of its text\n");
            platform_line_out_ended();
            return false;
        }
        index += taken ? 1 : 0;
    }
    return true;
}

bool miner_identity_accepted(const MinerSettings *settings)
{
    const bool has_address = settings->payout_address[0] != '\0';
    const bool has_user = settings->stratum_user[0] != '\0';
    if (!has_address && !has_user && !settings->dry_run)
    {
        miner_said("\nNo identity given. Pass --address <your bitcoin address> for a pool that\n"
                   "pays an address, such as ckpool or Ocean, or --user <account.worker> for one\n"
                   "that pays an account, such as Braiins.\n"
                   "Refusing to mine without one. Pass --dry-run to exercise the job path\n"
                   "without authorizing, mining or submitting.");
        return false;
    }
    if (miner_text_same(settings->payout_address, MINER_EXAMPLE_ADDRESS))
    {
        miner_said("\nThat is the BIP-173 example address, not a wallet you control.\n"
                   "Refusing to mine to it.");
        return false;
    }
    if (!has_user)
    {
        miner_said_pair("paying: ", settings->payout_address);
        return true;
    }
    miner_said_pair("worker: ", settings->stratum_user);
    miner_said("payout: set in the pool account, not by this client");
    if (has_address)
    {
        // An operator who passes both probably believes that the address has an effect here
        miner_said("note:   --address is ignored on an account pool; the account decides");
    }
    return true;
}
