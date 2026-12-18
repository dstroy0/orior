// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_interface.c: the frames that go through the interface. Each is its bytes' count in four bytes, least first, then
// its bytes. Also the regions that a frame passes over: what its transfer describes of one, and one taken from what a
// transfer describes
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/comms/interface_internal.h"

int cli_ipc_frame_read(const CliIpcErrMsgEndCtx *args)
{
    unsigned long long *size = args->size_pointer;
    unsigned char head[4];
    if (!EMBED_CALL(cli_ipc_end_bytes_internal.read, CliIpcEndBytesCtx, .end = args->end, .bytes = head,
                    .size = sizeof(head)))
    {
        mmgr_line_put(args->err_msg, cli_message("interface.interface-s-end-closed"));
        return CLI_IPC_FRAME_BROKEN;
    }
    const unsigned long long length = (unsigned long long)head[0] | ((unsigned long long)head[1] << 8u) |
                                      ((unsigned long long)head[2] << 16u) | ((unsigned long long)head[3] << 24u);
    *size = length;
    if (length > CLI_IPC_MAX)
    {
        cli_message_put(&(CliMessageCfg){.id = "interface.frame-bytes-more-than",
                                         .out = args->err_msg,
                                         .number_names = (const char *const[]){"length"},
                                         .numbers = (const unsigned long long[]){(unsigned long long)(length)},
                                         .number_count = 1u});
        return CLI_IPC_FRAME_BROKEN;
    }
    if (length <= args->capacity)
    {
        return EMBED_CALL(cli_ipc_end_bytes_internal.read, CliIpcEndBytesCtx, .end = args->end, .bytes = args->frame,
                          .size = length)
                   ? CLI_IPC_FRAME_READ
                   : CLI_IPC_FRAME_BROKEN;
    }
    // the call reads past a frame larger than the capacity that it reads into, a piece at a time
    for (unsigned long long passed = 0ULL; passed < length;)
    {
        const unsigned long long piece = ((length - passed) < args->capacity) ? (length - passed) : args->capacity;
        if (!EMBED_CALL(cli_ipc_end_bytes_internal.read, CliIpcEndBytesCtx, .end = args->end, .bytes = args->frame,
                        .size = piece))
        {
            return CLI_IPC_FRAME_BROKEN;
        }
        passed += piece;
    }
    cli_message_put(&(CliMessageCfg){.id = "interface.frame-bytes-past-capacity",
                                     .out = args->err_msg,
                                     .number_names = (const char *const[]){"length"},
                                     .numbers = (const unsigned long long[]){(unsigned long long)(length)},
                                     .number_count = 1u});
    return CLI_IPC_FRAME_PASSED;
}

int cli_ipc_frame_write(const CliIpcEndCtx *args)
{
    const unsigned char head[4] = {(unsigned char)(args->size & 0xffu), (unsigned char)((args->size >> 8u) & 0xffu),
                                   (unsigned char)((args->size >> 16u) & 0xffu),
                                   (unsigned char)((args->size >> 24u) & 0xffu)};
    // the region goes with the frame's first byte, its length's
    return EMBED_CALL(cli_ipc_end_size_internal.write, CliIpcEndSizeCtx, .end = args->end, .bytes_read = head,
                      .size = sizeof(head), .region = args->region) &&
           EMBED_CALL(cli_ipc_end_size_internal.write, CliIpcEndSizeCtx, .end = args->end, .bytes_read = args->bytes,
                      .size = args->size, .region = NULL);
}

unsigned long long cli_ipc_field_end(const CliIpcFrameCfg *args)
{
    if (args->at >= args->size)
    {
        return 0ULL;
    }
    const unsigned long long length =
        cellul.len(&(CatenaFinitaCfg){.src = args->frame + args->at, .cap = args->size - args->at});
    return ((args->at + length) < args->size) ? (args->at + length + 1ULL) : 0ULL;
}

int cli_ipc_transfer(const CliIpcErrMsgSizeCtx *args)
{
    if (args->size != sizeof(CliIpcTransfer))
    {
        mmgr_line_put(args->err_msg, cli_message("interface.transfer-names-length"));
        return 0;
    }
    CliIpcTransfer transfer;
    memor.cpy(&(MemoriaCfg){.dst = &transfer, .src = args->transfer, .bytes = sizeof(transfer)});
    *args->length_pointer = transfer.length;
    *args->handle_pointer = transfer.handle;
    return 1;
}
