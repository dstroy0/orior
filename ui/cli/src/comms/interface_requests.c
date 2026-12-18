// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// interface_requests.c: what a joined process requests of the interface, a frame at a time. It is to listen on a
// channel, or to send a body on one. The body is in the frame or, where it is long, in the region passed over with it
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/comms/interface_serve.h"

typedef struct
{
    IpcJoined *joined;
    const char *channel;
    const char *rest;
    unsigned long long size;
    unsigned long long *delivered;
    unsigned long long *moved;
    VerbaLinea *err_msg;
} InterfaceRequestsCtx;

// `size` bytes of `rest` read: a byte that says where the body is, and then the body or its transfer. The call sends
// the body, and puts how many received it into `delivered`. It puts the bytes that a region moved into `moved`. 1, or 0
// with why
EMBED_INLINE int request_send(const InterfaceRequestsCtx *args)
{
    VerbaLinea *err_msg = args->err_msg;
    *args->moved = 0ULL;
    if (args->size == 0ULL)
    {
        mmgr_line_put(err_msg, command_line_message("interface-requests.frame-names-where-body"));
        return 0;
    }
    if (args->rest[0] == IPC_BODY_TRANSFER)
    {
        unsigned long long region_length = 0ULL;
        unsigned long long handle = 0ULL;
        Region region;
        if (!EMBED_CALL(ipc_err_msg_size_internal.transfer, IpcErrMsgSizeCtx, .transfer = args->rest + 1,
                        .size = args->size - 1ULL, .length_pointer = &region_length, .handle_pointer = &handle,
                        .err_msg = err_msg) ||
            !EMBED_CALL(ipc_err_msg_internal.transferred_over, IpcErrMsgCtx, .end = &args->joined->end,
                        .length = region_length, .handle = handle, .has_from = args->joined->has_peer,
                        .from = args->joined->peer, .region_out = &region, .err_msg = err_msg))
        {
            return 0;
        }
        const int sent = EMBED_CALL(comms_channel_err_msg.send, CommsChannelErrMsgCfg, .key = args->joined->key,
                                    .channel = args->channel, .body = (const char *)region.view, .size = region.length,
                                    .delivered = args->delivered, .err_msg = err_msg);
        *args->moved = sent ? region.length : 0ULL;
        EMBED_CALL(transfer_region_bytes.region_close, TransferRegionBytesCfg, .region = &region);
        return sent;
    }
    return EMBED_CALL(comms_channel_err_msg.send, CommsChannelErrMsgCfg, .key = args->joined->key,
                      .channel = args->channel, .body = args->rest + 1, .size = args->size - 1ULL,
                      .delivered = args->delivered, .err_msg = err_msg);
}

void comms_ipc_requests_serve(const IpcServeCfg *args)
{
    char *const frame = args->joined->frame;
    for (;;)
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        unsigned long long size = 0ULL;
        const int read =
            EMBED_CALL(ipc_err_msg_end_internal.frame_read, IpcErrMsgEndCtx, .end = &args->joined->end,
                       .frame = frame, .capacity = IPC_FRAME, .size_pointer = &size, .err_msg = &err_msg);
        if (read == IPC_FRAME_BROKEN)
        {
            return;
        }
        if (read == IPC_FRAME_PASSED)
        {
            if (!EMBED_CALL(ipc_serve_error.ipc_reject, IpcServeErrorCfg, .joined = args->joined,
                            .why = err_msg.out, .size = err_msg.at))
            {
                return;
            }
            continue;
        }
        // No caller waits for the reader, and a request works in cells of the pool. Thus each request holds a pass of
        // the pool, and the reader holds none while it reads into its static frame. Where the pool refuses the pass,
        // the process ends, and the serve ends
        PlatformPoolPass pass;
        if (!platform_pool_pass_entered(&pass))
        {
            return;
        }
        const char type = (size != 0ULL) ? frame[0] : '\0';
        const unsigned long long channel_end =
            ipc_field_end(&(IpcFrameCfg){.frame = frame, .size = size, .at = 1ULL});
        char answer[32];
        VerbaLinea out = {answer, sizeof(answer), 0ULL};
        mmgr_line_ch(&out, IPC_TYPE_ANSWER);
        int done = 0;
        if ((type == IPC_TYPE_LISTEN) && (channel_end != 0ULL))
        {
            done = EMBED_CALL(ipc_serve_channel.ipc_listen_request, IpcServeChannelCfg, .joined = args->joined,
                              .channel = frame + 1, .err_msg = &err_msg);
        }
        else if ((type == IPC_TYPE_SEND) && (channel_end != 0ULL))
        {
            unsigned long long delivered = 0ULL;
            unsigned long long moved = 0ULL;
            done = EMBED_CALL(request_send, InterfaceRequestsCtx, .joined = args->joined, .channel = frame + 1,
                              .rest = frame + channel_end, .size = size - channel_end, .delivered = &delivered,
                              .moved = &moved, .err_msg = &err_msg);
            if (done && (moved > 0ULL))
            {
                EMBED_CALL(comms_channel_bytes.transfer, CommsChannelBytesCfg, .channel = frame + 1,
                           .bytes = moved);
            }
            if (done)
            {
                mmgr_line_decimal(&out, delivered, 1u);
            }
        }
        else
        {
            mmgr_line_put(&err_msg, command_line_message("interface-requests.frame-requests-listen-send"));
        }
        const int answered = done ? EMBED_CALL(ipc_serve.ipc_answer, IpcServeCfg, .joined = args->joined,
                                               .bytes = out.out, .size = out.at)
                                  : EMBED_CALL(ipc_serve_error.ipc_reject, IpcServeErrorCfg,
                                               .joined = args->joined, .why = err_msg.out, .size = err_msg.at);
        platform_pool_pass_left(&pass);
        if (!answered)
        {
            return;
        }
    }
}
