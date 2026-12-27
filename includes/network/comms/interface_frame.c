// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// interface_frame.c: the frames that go through the interface. Each is its bytes' count in four bytes, least first,
// then its bytes. Also the regions that a frame passes over: what its transfer describes of one, and one taken from
// what a transfer describes
#include "../../network/comms/interface_internal.h"
#include "../../text/messages/messages.h"

int ipc_frame_read(const IpcErrMsgEndCtx *args)
{
    unsigned long long *size = args->size_pointer;
    unsigned char head[4];
    if (!EMBED_CALL(ipc_end_bytes_internal.read, IpcEndBytesCtx, .end = args->end, .bytes = head,
                    .size = EMBED_SIZEOF(head)))
    {
        mmgr_line_put(args->err_msg, command_line_message("interface.interface-s-end-closed"));
        return IPC_FRAME_BROKEN;
    }
    const unsigned long long length = (unsigned long long)head[0] | ((unsigned long long)head[1] << 8u) |
                                      ((unsigned long long)head[2] << 16u) | ((unsigned long long)head[3] << 24u);
    *size = length;
    if (length > IPC_MAX)
    {
        command_line_message_put(&(MessageCfg){.id = "interface.frame-bytes-more-than",
                                               .out = args->err_msg,
                                               .number_names = (const char *const[]){"length"},
                                               .numbers = (const unsigned long long[]){(unsigned long long)(length)},
                                               .number_count = 1u});
        return IPC_FRAME_BROKEN;
    }
    if (length <= args->capacity)
    {
        return EMBED_CALL(ipc_end_bytes_internal.read, IpcEndBytesCtx, .end = args->end, .bytes = args->frame,
                          .size = length)
                   ? IPC_FRAME_READ
                   : IPC_FRAME_BROKEN;
    }
    // the call reads past a frame larger than the capacity that it reads into, a piece at a time
    for (unsigned long long passed = 0ULL; passed < length;)
    {
        const unsigned long long piece = ((length - passed) < args->capacity) ? (length - passed) : args->capacity;
        if (!EMBED_CALL(ipc_end_bytes_internal.read, IpcEndBytesCtx, .end = args->end, .bytes = args->frame,
                        .size = piece))
        {
            return IPC_FRAME_BROKEN;
        }
        passed += piece;
    }
    command_line_message_put(&(MessageCfg){.id = "interface.frame-bytes-past-capacity",
                                           .out = args->err_msg,
                                           .number_names = (const char *const[]){"length"},
                                           .numbers = (const unsigned long long[]){(unsigned long long)(length)},
                                           .number_count = 1u});
    return IPC_FRAME_PASSED;
}

int ipc_frame_write(const IpcEndCtx *args)
{
    const unsigned char head[4] = {(unsigned char)(args->size & 0xffu), (unsigned char)((args->size >> 8u) & 0xffu),
                                   (unsigned char)((args->size >> 16u) & 0xffu),
                                   (unsigned char)((args->size >> 24u) & 0xffu)};
    // the region goes with the frame's first byte, its length's
    return EMBED_CALL(ipc_end_size_internal.write, IpcEndSizeCtx, .end = args->end, .bytes_read = head,
                      .size = EMBED_SIZEOF(head), .region = args->region) &&
           EMBED_CALL(ipc_end_size_internal.write, IpcEndSizeCtx, .end = args->end, .bytes_read = args->bytes,
                      .size = args->size, .region = EMBED_NULL);
}

unsigned long long ipc_field_end(const IpcFrameCfg *args)
{
    if (args->at >= args->size)
    {
        return 0ULL;
    }
    const unsigned long long length =
        cellul.len(&(CatenaFinitaCfg){.src = args->frame + args->at, .cap = args->size - args->at});
    return ((args->at + length) < args->size) ? (args->at + length + 1ULL) : 0ULL;
}

int ipc_transfer(const IpcErrMsgSizeCtx *args)
{
    if (args->size != EMBED_SIZEOF(IpcTransfer))
    {
        mmgr_line_put(args->err_msg, command_line_message("interface.transfer-names-length"));
        return 0;
    }
    IpcTransfer transfer;
    memor.cpy(&(MemoriaCfg){.dst = &transfer, .src = args->transfer, .bytes = EMBED_SIZEOF(transfer)});
    *args->length_pointer = transfer.length;
    *args->handle_pointer = transfer.handle;
    return 1;
}
