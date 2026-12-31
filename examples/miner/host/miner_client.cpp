// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// miner_client.cpp: the connection to the pool, and the loop of the network thread
//
// The byte orders of the client come from a live job from solo.ckpool.org, and not from memory. An independent double
// hash checks every share against the share target before the client sends it. Thus a defect here costs shares, and the
// pool gets no garbage.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include "miner_internal.h"
#include <winsock2.h>
#include <ws2tcpip.h>

/** @brief The bytes of the pool's text that the client holds before a line ends, of one receive, and of one message. */
#define MINER_INBOUND_BYTES 65536u
#define MINER_RECEIVE_BYTES 16384u
#define MINER_PAYLOAD_BYTES 1024u

/** @brief The milliseconds that a receive waits before the loop sends the shares and reports. */
#define MINER_RECEIVE_WAIT_MS 200u

/** @brief The workers and the index each reads. */
struct ClientWorkers
{
    PlatformWorker worker[MINER_WORKERS_MAX];
    int index[MINER_WORKERS_MAX];
    unsigned int started;
};

/** @brief The pool's text that waits for its line to end. */
struct ClientInbound
{
    char text[MINER_INBOUND_BYTES];
    embed_word used;
};

/** @brief What one receive leaves the loop to do. */
enum ClientStep
{
    CLIENT_STEP_GOES_ON = 1,
    CLIENT_STEP_ENDED, // the pool closed the connection, or the receive failed
    CLIENT_STEP_CHECKS_HELD,
    CLIENT_STEP_CHECKS_FAILED
};

// ---------------------------------------------------------------------------------------------
// The connection
// ---------------------------------------------------------------------------------------------

/**
 * @brief Sends a whole payload. It loops over partial writes.
 *
 * @param[in] connection Socket to write to.
 * @param[in] payload    Bytes to send, terminated [BORROWS].
 * @return               True where all of it went out.
 */
static bool send_payload(SOCKET connection, const char *payload)
{
    const embed_word size = miner_text_length(payload);
    embed_word sent_total = 0u;

    while (sent_total < size)
    {
        // Explicit cast: a payload has at most MINER_PAYLOAD_BYTES bytes
        const int sent = send(connection, payload + sent_total, (int)(size - sent_total), 0);
        if (sent == SOCKET_ERROR)
        {
            return false;
        }
        // Explicit cast: the count sent is at or above 0 here
        sent_total += (embed_word)sent;
    }
    return true;
}

/** @brief A socket to the pool, connected, with its receive wait set. INVALID_SOCKET where there is none, with a line.
 */
static SOCKET pool_connected(const MinerSettings *settings)
{
    addrinfo hints;
    addrinfo *resolved = EMBED_NULL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &hints, .bytes = EMBED_SIZEOF(hints), .val = 0);
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    if (getaddrinfo(settings->pool_hostname, settings->pool_port, &hints, &resolved) != 0)
    {
        miner_said_pair("cannot resolve ", settings->pool_hostname);
        return INVALID_SOCKET;
    }

    SOCKET connection = socket(resolved->ai_family, resolved->ai_socktype, resolved->ai_protocol);
    if (connection != INVALID_SOCKET)
    {
        const BOOL nodelay = TRUE;
        const DWORD wait = MINER_RECEIVE_WAIT_MS;
        // Explicit casts: the socket call takes each value as its bytes, and the length of an address as an int
        setsockopt(connection, IPPROTO_TCP, TCP_NODELAY, (const char *)&nodelay, (int)EMBED_SIZEOF(nodelay));
        setsockopt(connection, SOL_SOCKET, SO_RCVTIMEO, (const char *)&wait, (int)EMBED_SIZEOF(wait));

        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "connecting to ");
        mmgr_line_put(output_line, settings->pool_hostname);
        mmgr_line_put(output_line, ":");
        mmgr_line_put(output_line, settings->pool_port);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        if (connect(connection, resolved->ai_addr, (int)resolved->ai_addrlen) == SOCKET_ERROR)
        {
            miner_said("connect failed");
            closesocket(connection);
            connection = INVALID_SOCKET;
        }
    }
    freeaddrinfo(resolved);
    return connection;
}

/**
 * @brief The first messages to the pool: configure, subscribe, and outside a dry run authorize and the difficulty.
 *
 * @note BIP310: the client negotiates `version-rolling` before it subscribes. The pool answers on id 0 with the mask
 *       that it grants. A pool without support errors or ignores id 0, and the client then does not roll the version.
 * @note Vardiff aims at roughly one share every ten to thirty seconds. The pool can ignore the suggested difficulty,
 *       and its own set_difficulty always wins.
 */
static void session_begun(SOCKET connection, const MinerSettings *settings)
{
    char payload[MINER_PAYLOAD_BYTES];
    if (settings->program.version_rolling)
    {
        VerbaLinea line = mmgr_line_over(payload, EMBED_SIZEOF(payload));
        mmgr_line_put(&line, R"({"id":0,"method":"mining.configure",)");
        mmgr_line_put(&line, R"("params":[["version-rolling"],{"version-rolling.mask":")");
        mmgr_line_hex(&line, MINER_VERSION_ROLLING_MASK, 8u);
        mmgr_line_put(&line, "\"}]}\r\n");
        (void)mmgr_line_finish(&line);
        (void)send_payload(connection, payload);
    }
    (void)send_payload(connection, "{\"id\":1,\"method\":\"mining.subscribe\",\"params\":[\"btc/0.1\"]}\r\n");
    if (settings->dry_run)
    {
        return;
    }

    VerbaLinea line = mmgr_line_over(payload, EMBED_SIZEOF(payload));
    mmgr_line_put(&line, R"({"id":2,"method":"mining.authorize","params":[")");
    mmgr_line_put(&line, miner_identity());
    mmgr_line_put(&line, "\",\"x\"]}\r\n");
    (void)mmgr_line_finish(&line);
    (void)send_payload(connection, payload);

    if (settings->suggested_difficulty > 0.0)
    {
        line = mmgr_line_over(payload, EMBED_SIZEOF(payload));
        mmgr_line_put(&line, R"({"id":3,"method":"mining.suggest_difficulty","params":[)");
        mmgr_line_fixed(&line, settings->suggested_difficulty, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(&line, "]}\r\n");
        (void)mmgr_line_finish(&line);
        (void)send_payload(connection, payload);

        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "suggested difficulty: ");
        mmgr_line_fixed(output_line, settings->suggested_difficulty, 4u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// ---------------------------------------------------------------------------------------------
// The loop of the network thread
// ---------------------------------------------------------------------------------------------

/**
 * @brief The workers started. A dry run starts none.
 *
 * @note One thread stays for the person at the machine. A miner that takes every core makes the desktop unusable.
 *       --threads overrides it on a dedicated box.
 */
static void workers_started(const MinerSettings *settings, ClientWorkers *workers)
{
    if (settings->dry_run)
    {
        miner_said("DRY RUN: subscribing and parsing only. Not authorizing, mining or submitting.");
        return;
    }
    const unsigned int available = platform_processors();
    const unsigned int spare = (available > 1u) ? (available - 1u) : 1u;
    const unsigned int wanted = (settings->requested_threads > 0u) ? settings->requested_threads : spare;
    const unsigned int count = (wanted < MINER_WORKERS_MAX) ? wanted : MINER_WORKERS_MAX;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // Explicit cast: an index is below MINER_WORKERS_MAX
        workers->index[at] = (int)at;
        workers->started +=
            (platform_worker_started(&workers->worker[at], miner_worker, &workers->index[at]) != 0) ? 1u : 0u;
    }
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "workers: ");
    mmgr_line_decimal(output_line, count, 1u);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

/** @brief Each whole line of the pool's text done, and the bytes after the last one moved to the front. */
static ClientStep lines_done(ClientInbound *inbound, MinerRun *run)
{
    const char *line_end =
        (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = inbound->text, .bytes = inbound->used, .val = '\n');
    while (line_end != EMBED_NULL)
    {
        // Explicit cast: the end is at or after the start of the text
        embed_word size = (embed_word)(line_end - inbound->text);
        const embed_word consumed = size + 1u;
        while ((size > 0u) && ((inbound->text[size - 1u] == '\r') || (inbound->text[size - 1u] == ' ')))
        {
            size -= 1u;
        }
        const MinerMessageAnswer answer = miner_message_done(inbound->text, size, run);
        if (answer != MINER_MESSAGE_READ)
        {
            return (answer == MINER_MESSAGE_CHECKS_HELD) ? CLIENT_STEP_CHECKS_HELD : CLIENT_STEP_CHECKS_FAILED;
        }
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = inbound->text, .src = inbound->text + consumed,
                   .bytes = inbound->used - consumed);
        inbound->used -= consumed;
        line_end =
            (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = inbound->text, .bytes = inbound->used, .val = '\n');
    }
    return CLIENT_STEP_GOES_ON;
}

/** @brief One receive from the pool, and the lines that it completes. A receive that waits its time out goes on. */
static ClientStep pool_received(SOCKET connection, ClientInbound *inbound, MinerRun *run)
{
    char buffer[MINER_RECEIVE_BYTES];
    // Explicit cast: the size of the buffer fits in an int
    const int received = recv(connection, buffer, (int)EMBED_SIZEOF(buffer), 0);
    if (received == 0)
    {
        miner_said("\npool closed the connection");
        return CLIENT_STEP_ENDED;
    }
    if (received < 0)
    {
        const int failure = WSAGetLastError();
        if ((failure == WSAETIMEDOUT) || (failure == WSAEWOULDBLOCK))
        {
            return CLIENT_STEP_GOES_ON;
        }
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\nreceive failed (");
        mmgr_line_decimal_signed(output_line, failure);
        mmgr_line_put(output_line, ")\n");
        platform_line_out_ended();
        return CLIENT_STEP_ENDED;
    }

    // Explicit cast: the count is above 0 here
    const embed_word count = (embed_word)received;
    if ((inbound->used + count) > EMBED_SIZEOF(inbound->text))
    {
        // the client refuses a line longer than the text that it holds, and the text starts over
        miner_refused("a line from the pool passes the bytes the client holds; dropped");
        inbound->used = 0u;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = inbound->text + inbound->used, .src = buffer, .bytes = count);
    inbound->used += count;
    return lines_done(inbound, run);
}

/** @brief Every share that the workers pushed, sent in the order of its ticket. */
static void shares_sent(SOCKET connection, MinerRun *run)
{
    char payload[MINER_PAYLOAD_BYTES];
    FoundShare share;
    while (miner_share_taken(run->share_ticket, &share))
    {
        run->share_ticket += 1u;
        miner_share_written(&share, run, payload, EMBED_SIZEOF(payload));
        (void)send_payload(connection, payload);
    }
}

/** @brief The session with the pool, from its first message to its end. The exit code of the program. */
static int session_run(SOCKET connection, const MinerSettings *settings)
{
    static ClientWorkers s_workers;
    static ClientInbound s_inbound;
    MinerRun run;

    session_begun(connection, settings);
    workers_started(settings, &s_workers);
    miner_run_begun(&run);

    ClientStep step = CLIENT_STEP_GOES_ON;
    while (step == CLIENT_STEP_GOES_ON)
    {
        step = pool_received(connection, &s_inbound, &run);
        if (step == CLIENT_STEP_GOES_ON)
        {
            shares_sent(connection, &run);
            miner_run_reported(&run);
        }
    }

    miner_counter_set(&g_miner.counters.running, 0u);
    g_miner.counters.abandon = 1;
    for (unsigned int at = 0u; at < s_workers.started; at += 1u)
    {
        platform_worker_joined(&s_workers.worker[at]);
    }
    return (step == CLIENT_STEP_CHECKS_FAILED) ? 1 : 0;
}

/** @brief True where --check is on the command line of a program that rolls the version. */
static bool check_asked(const MinerProgram *program, int argument_count, char **arguments)
{
    bool asked = false;
    for (int index = 1; index < argument_count; index += 1)
    {
        asked = asked || miner_text_same(arguments[index], "--check");
    }
    return asked && program->version_rolling;
}

int miner_client_run(const MinerProgram *program, int argument_count, char **arguments)
{
    const MinerSettings *const settings = &g_miner.settings;
    // the positive control for `version-rolling`, before anything touches the network or the device
    if (check_asked(program, argument_count, arguments))
    {
        miner_said("BTC version-rolling checks");
        return (miner_version_checked() == 0) ? 0 : 1;
    }
    if (!miner_settings_read(program, argument_count, arguments))
    {
        return 1;
    }

    const bool has_avx2 = sha256_has_avx2() != 0;
    miner_said_pair("BTC\nAVX2: ", has_avx2 ? "yes" : "no");
    if (!has_avx2)
    {
        miner_said("This build needs AVX2. Refusing to run a scalar miner.");
        return 1;
    }
    if (!miner_identity_accepted(settings))
    {
        return 1;
    }
    if (settings->background_priority)
    {
        // A miner is background work. At normal priority on a desktop, it starves the window manager, even with a free
        // core. This level throttles no I/O, which the open socket needs
        platform_process_priority(PLATFORM_PRIORITY_GUEST);
        miner_said("priority: below normal, so the desktop stays responsive");
    }

    miner_work_begun();
    miner_counter_set(&g_miner.counters.running, 1u);

    WSADATA winsock;
    if (WSAStartup(MAKEWORD(2, 2), &winsock) != 0)
    {
        miner_said("WSAStartup failed");
        return 1;
    }
    const SOCKET connection = pool_connected(settings);
    int code = 1;
    if (connection != INVALID_SOCKET)
    {
        code = session_run(connection, settings);
        closesocket(connection);
    }
    WSACleanup();
    return code;
}
