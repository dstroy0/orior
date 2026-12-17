// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tls.c: a whole write over whichever TLS the system gives, its pieces written in turn. Also the places of the
// sessions, which each system's TLS takes and gives
#include "../../../../includes/tls/tls.h"
#include "../command_line/cli_internal.h"

// The places as a ticket ring of embedded_types, one place for each session, behind its turnstiles. Then the next
// ticket, and the stamp of each place's grant. The holder of a place alone reads and writes its session and its stamp
EMBED_STATIC_ASSERT((CLI_TLS_MAX & (CLI_TLS_MAX - 1u)) == 0u, "CLI_TLS_MAX must be a power of two");
static EmbedTicketRingSlot s_place_slots[CLI_TLS_MAX];
static EmbedTicketRing s_place_ring = {.mask = CLI_TLS_MAX - 1u, .slots = s_place_slots};
static EmbedTurnstiles s_place_turnstiles;
static embed_atomic_u32 s_place_ticket;
static embed_word s_place_stamps[CLI_TLS_MAX];

unsigned int cli_tls_place_taken(const CliTlsPlaceCfg *args)
{
    embed_word stamp = 0u;
    const unsigned int place = cli_ticket_place_taken(&s_place_ring, &s_place_turnstiles, &s_place_ticket,
                                                      args->records, args->record_bytes, &stamp);
    if (place < CLI_TLS_MAX)
    {
        s_place_stamps[place] = stamp;
    }
    return place;
}

void cli_tls_place_given(const CliTlsPlaceCfg *args)
{
    cli_ticket_place_given(&s_place_ring, &s_place_turnstiles, s_place_stamps[args->place]);
}

int cli_tls_on_write(const CliTlsDataCfg *args)
{
    const unsigned char *const bytes = (const unsigned char *)args->data;
    unsigned long long done = 0ULL;
    while (done < args->size)
    {
        const long long reserved = EMBED_CALL(cli_tls_data.write, CliTlsDataCfg, .tls = args->tls, .data = bytes + done,
                                              .size = args->size - done, .err_msg = args->err_msg);
        if (reserved <= 0LL)
        {
            return 0;
        }
        // a count written is not negative here
        done += (unsigned long long)reserved;
    }
    return 1;
}
