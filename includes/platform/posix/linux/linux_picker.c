// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_picker.c: the picker of the system on Linux, the FileChooser of the desktop portal. The call asks it for a file
// to open, a folder, or a file to save, over the session D-Bus in its wire protocol. The answer of the portal
// comes as the Response signal of the request that it names
#if defined(__linux__)
// sockets, poll and getuid are POSIX, outside strict C11
#endif
#include "../../../base/pool/pool.h"
#include "../../../base/system_calls/query_calls.h"
#include "../../../base/system_calls/system_calls.h"
#include "../../../text/text.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#if defined(__linux__)
#include "../posix_kernel.h"

// A message that the call writes: its bytes, how many, and whether every one fit
typedef struct
{
    unsigned char *bytes;
    unsigned long long at;
    unsigned long long capacity;
    int fits;
} DbusWritten;
// A message read: its type, the serial it answers, its object path, its member and its body
typedef struct
{
    unsigned int type;
    unsigned int reply_serial;
    char path[256];
    char member[64];
    const unsigned char *body;
    unsigned long long body_size;
} DbusMessage;
typedef struct
{
    int socket;
    const void *bytes_bytess;
    unsigned long long size;
    void *bytes_bytess_other;
    DbusWritten *message;
    unsigned long long alignment;
    unsigned int value;
    unsigned long long at;
    const char *text;
    const char *signature;
    unsigned char code;
    char type_value;
    const char *value_text;
    unsigned char *bytes;
    unsigned long long capacity;
    unsigned int serial;
    const char *destination;
    const char *object;
    const char *interface;
    const char *member;
    unsigned long long *body_length_at;
    unsigned long long body_length_at_value;
    unsigned long long head;
    const unsigned char *bytes_read;
    char code_character;
    const char **type;
    unsigned long long *at_pointer;
    unsigned int depth;
    DbusMessage *message_dbus_message_pointer;
    const DbusMessage *message_dbus_message_pointer_other;
    char *text_out;
    embed_word capacity_bytes;
    const char *uri;
    char *path;
} PosixPickerCtx;

// the types of a D-Bus message, the fields of its header this file writes and reads, and its version
#define DBUS_CALL 1u
#define DBUS_RETURN 2u
#define DBUS_ERROR 3u
#define DBUS_SIGNAL 4u
#define DBUS_PATH 1u
#define DBUS_INTERFACE 2u
#define DBUS_MEMBER 3u
#define DBUS_REPLY_SERIAL 5u
#define DBUS_DESTINATION 6u
#define DBUS_SIGNATURE 8u

// the max bytes of a message written or read
#define DBUS_MESSAGE_MAX (64u << 10u)

// how deep a value's types nest that this file passes over
#define DBUS_DEPTH 32u

// `size` bytes written whole to the bus: 1, or 0 where the connection no longer exists
EMBED_INLINE int dbus_send(const PosixPickerCtx *args)
{
    unsigned long long size = args->size;
    const unsigned char *at = (const unsigned char *)args->bytes_bytess;
    while (size > 0ULL)
    {
        const kernel_ssize wrote = kernel_write(args->socket, at, (embed_word)size);
        if ((wrote < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        if (wrote <= 0)
        {
            return 0;
        }
        // a count written is positive here
        at += wrote;
        size -= (unsigned long long)wrote;
    }
    return 1;
}

// `size` bytes read whole from the bus. The call waits as long as it takes. The return is 1, or 0 where the connection
// no longer exists
EMBED_INLINE int dbus_receive(const PosixPickerCtx *args)
{
    unsigned long long size = args->size;
    unsigned char *at = (unsigned char *)args->bytes_bytess_other;
    while (size > 0ULL)
    {
        const kernel_ssize got = kernel_read(args->socket, at, (embed_word)size);
        if ((got < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        if (got <= 0)
        {
            return 0;
        }
        // a count read is positive here
        at += got;
        size -= (unsigned long long)got;
    }
    return 1;
}

// the message padded with zeros to a multiple of `alignment` bytes from its start
EMBED_INLINE void dbus_align(const PosixPickerCtx *args)
{
    while (args->message->fits && ((args->message->at % args->alignment) != 0ULL))
    {
        args->message->fits = args->message->at < args->message->capacity;
        args->message->bytes[args->message->fits ? args->message->at : 0ULL] = 0u;
        args->message->at += args->message->fits ? 1ULL : 0ULL;
    }
}

// `size` bytes put at the message's end
EMBED_INLINE void dbus_append(const PosixPickerCtx *args)
{
    const void *bytes = args->bytes_bytess;
    args->message->fits = args->message->fits && (args->message->at + args->size <= args->message->capacity);
    if (args->message->fits)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->message->bytes + args->message->at, .src = bytes, .bytes = args->size});
        args->message->at += args->size;
    }
}

// a 32-bit number put, aligned, least byte first, as the message's order is
EMBED_INLINE void dbus_u32(const PosixPickerCtx *args)
{
    const unsigned char bytes[4] = {(unsigned char)(args->value & 0xffu), (unsigned char)((args->value >> 8u) & 0xffu),
                                    (unsigned char)((args->value >> 16u) & 0xffu), (unsigned char)(args->value >> 24u)};
    EMBED_CALL(dbus_align, PosixPickerCtx, .message = args->message, .alignment = 4ULL);
    EMBED_CALL(dbus_append, PosixPickerCtx, .message = args->message, .bytes_bytess = bytes,
               .size = EMBED_SIZEOF(bytes));
}

// a 32-bit number written back at `at`, as the length of an array goes back after the call writes its items
EMBED_INLINE void dbus_u32_at(const PosixPickerCtx *args)
{
    if (args->message->fits)
    {
        args->message->bytes[args->at] = (unsigned char)(args->value & 0xffu);
        args->message->bytes[args->at + 1ULL] = (unsigned char)((args->value >> 8u) & 0xffu);
        args->message->bytes[args->at + 2ULL] = (unsigned char)((args->value >> 16u) & 0xffu);
        args->message->bytes[args->at + 3ULL] = (unsigned char)(args->value >> 24u);
    }
}

// a string or an object path put: its length, its bytes, and a 0
EMBED_INLINE void dbus_string(const PosixPickerCtx *args)
{
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = DBUS_MESSAGE_MAX});
    // a string a message holds is below its capacity, which 32 bits count
    EMBED_CALL(dbus_u32, PosixPickerCtx, .message = args->message, .value = (unsigned int)length);
    EMBED_CALL(dbus_append, PosixPickerCtx, .message = args->message, .bytes_bytess = args->text, .size = length + 1u);
}

// a signature put: its length in one byte, its characters, and a 0
EMBED_INLINE void dbus_signature(const PosixPickerCtx *args)
{
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->signature, .cap = 255u});
    // a signature's length is below 256
    const unsigned char counted = (unsigned char)length;
    EMBED_CALL(dbus_append, PosixPickerCtx, .message = args->message, .bytes_bytess = &counted, .size = 1ULL);
    EMBED_CALL(dbus_append, PosixPickerCtx, .message = args->message, .bytes_bytess = args->signature,
               .size = length + 1u);
}

// a field of the header put: its code, and its value as a variant of `type`, a string's or a signature's
EMBED_INLINE void dbus_field(const PosixPickerCtx *args)
{
    unsigned char code = args->code;
    const char signature[2] = {args->type_value, '\0'};
    EMBED_CALL(dbus_align, PosixPickerCtx, .message = args->message, .alignment = 8ULL);
    EMBED_CALL(dbus_append, PosixPickerCtx, .message = args->message, .bytes_bytess = &code, .size = 1ULL);
    EMBED_CALL(dbus_signature, PosixPickerCtx, .message = args->message, .signature = signature);
    if (args->type_value == 'g')
    {
        EMBED_CALL(dbus_signature, PosixPickerCtx, .message = args->message, .signature = args->value_text);
    }
    else
    {
        EMBED_CALL(dbus_string, PosixPickerCtx, .message = args->message, .text = args->value_text);
    }
}

// the head of a call written in `message`, over `capacity` bytes of `bytes`. It holds its serial, and the object,
// interface and member that it calls at `destination`. It holds the signature of its body, empty for none. The place
// where the length of the body goes, after the call knows it, goes into `body_length_at`
EMBED_INLINE void dbus_call_begin(const PosixPickerCtx *args)
{
    DbusWritten *message = args->message;
    unsigned long long *body_length_at = args->body_length_at;
    *message = (DbusWritten){args->bytes, 0ULL, args->capacity, 1};
    static const unsigned char s_head[4] = {'l', DBUS_CALL, 0u, 1u};
    EMBED_CALL(dbus_append, PosixPickerCtx, .message = message, .bytes_bytess = s_head, .size = EMBED_SIZEOF(s_head));
    *body_length_at = message->at;
    EMBED_CALL(dbus_u32, PosixPickerCtx, .message = message, .value = 0u);
    EMBED_CALL(dbus_u32, PosixPickerCtx, .message = message, .value = args->serial);
    const unsigned long long fields_at = message->at;
    EMBED_CALL(dbus_u32, PosixPickerCtx, .message = message, .value = 0u);
    const unsigned long long fields_start = message->at + 4ULL;
    EMBED_CALL(dbus_field, PosixPickerCtx, .message = message, .code = DBUS_PATH, .type_value = 'o',
               .value_text = args->object);
    EMBED_CALL(dbus_field, PosixPickerCtx, .message = message, .code = DBUS_INTERFACE, .type_value = 's',
               .value_text = args->interface);
    EMBED_CALL(dbus_field, PosixPickerCtx, .message = message, .code = DBUS_MEMBER, .type_value = 's',
               .value_text = args->member);
    EMBED_CALL(dbus_field, PosixPickerCtx, .message = message, .code = DBUS_DESTINATION, .type_value = 's',
               .value_text = args->destination);
    if (args->signature[0] != '\0')
    {
        EMBED_CALL(dbus_field, PosixPickerCtx, .message = message, .code = DBUS_SIGNATURE, .type_value = 'g',
                   .value_text = args->signature);
    }
    // the count of the array of fields starts where its items begin, aligned to 8 after the count
    EMBED_CALL(dbus_u32_at, PosixPickerCtx, .message = message, .at = fields_at,
               .value = (unsigned int)(message->at - ((fields_start + 7ULL) & ~7ULL)));
    EMBED_CALL(dbus_align, PosixPickerCtx, .message = message, .alignment = 8ULL);
}

// the body of the call ended: its length written into its head, which is `head` bytes
EMBED_INLINE void dbus_call_end(const PosixPickerCtx *args)
{
    // a body a message holds is below its capacity, which 32 bits count
    EMBED_CALL(dbus_u32_at, PosixPickerCtx, .message = args->message, .at = args->body_length_at_value,
               .value = (unsigned int)(args->message->at - args->head));
}

// a 32-bit number of a message read at `at`, least byte first
EMBED_INLINE unsigned int dbus_u32_get(const PosixPickerCtx *args)
{
    return (unsigned int)args->bytes_read[args->at] | ((unsigned int)args->bytes_read[args->at + 1ULL] << 8u) |
           ((unsigned int)args->bytes_read[args->at + 2ULL] << 16u) |
           ((unsigned int)args->bytes_read[args->at + 3ULL] << 24u);
}

// the bytes a value of the type `code` aligns to
EMBED_INLINE unsigned long long dbus_alignment_get(const PosixPickerCtx *args)
{
    if ((args->code_character == 'y') || (args->code_character == 'g') || (args->code_character == 'v'))
    {
        return 1ULL;
    }
    if ((args->code_character == 'n') || (args->code_character == 'q'))
    {
        return 2ULL;
    }
    if ((args->code_character == 'x') || (args->code_character == 't') || (args->code_character == 'd') ||
        (args->code_character == '(') || (args->code_character == '{'))
    {
        return 8ULL;
    }
    return 4ULL;
}

// the one complete type at `*type` in a signature passed over, its end into `*type`: 1, or 0 where it does not close
static int dbus_type_pass(const PosixPickerCtx *args)
{
    const char **type = args->type;
    const char opened = **type;
    *type += 1;
    if (opened == 'a')
    {
        return EMBED_CALL(dbus_type_pass, PosixPickerCtx, .type = type);
    }
    if ((opened != '(') && (opened != '{'))
    {
        return opened != '\0';
    }
    const char closing = (opened == '(') ? ')' : '}';
    while ((**type != closing) && (**type != '\0'))
    {
        if (!EMBED_CALL(dbus_type_pass, PosixPickerCtx, .type = type))
        {
            return 0;
        }
    }
    *type += (**type == closing) ? 1 : 0;
    return 1;
}

// the call skips a value of the one complete type at `*type`, in `size` bytes of `bytes` from `*at`, `depth` deep. The
// end of the type goes into `*type`, and the end of the value into `*at`. The return is 1, or 0 where the value does
// not fit or nests too deep
static int dbus_value_pass(const PosixPickerCtx *args)
{
    unsigned long long *at = args->at_pointer;
    const char **type = args->type;
    const char code = **type;
    *at = (*at + EMBED_CALL(dbus_alignment_get, PosixPickerCtx, .code_character = code) - 1ULL) &
          ~(EMBED_CALL(dbus_alignment_get, PosixPickerCtx, .code_character = code) - 1ULL);
    if ((args->depth > DBUS_DEPTH) || (*at > args->size))
    {
        return 0;
    }
    if ((code == 's') || (code == 'o') || (code == 'g'))
    {
        unsigned long long length;
        if (code == 'g')
        {
            if (*at < args->size)
            {
                length = args->bytes_read[*at];
            }
            else
            {
                length = 0ULL;
            }
        }
        else if (*at + 4ULL <= args->size)
        {
            length = EMBED_CALL(dbus_u32_get, PosixPickerCtx, .bytes_read = args->bytes_read, .at = *at);
        }
        else
        {
            length = 0ULL;
        }
        *at += ((code == 'g') ? 1ULL : 4ULL) + length + 1ULL;
        *type += 1;
        return *at <= args->size;
    }
    if (code == 'a')
    {
        const unsigned long long length =
            (*at + 4ULL <= args->size)
                ? EMBED_CALL(dbus_u32_get, PosixPickerCtx, .bytes_read = args->bytes_read, .at = *at)
                : 0ULL;
        *at += 4ULL;
        *type += 1;
        const char item = **type;
        *at = (*at + EMBED_CALL(dbus_alignment_get, PosixPickerCtx, .code_character = item) - 1ULL) &
              ~(EMBED_CALL(dbus_alignment_get, PosixPickerCtx, .code_character = item) - 1ULL);
        *at += length;
        return EMBED_CALL(dbus_type_pass, PosixPickerCtx, .type = type) && (*at <= args->size);
    }
    if (code == 'v')
    {
        if (*at >= args->size)
        {
            return 0;
        }
        const char *inner = (const char *)args->bytes_read + *at + 1ULL;
        *at += 1ULL + args->bytes_read[*at] + 1ULL;
        *type += 1;
        return (*at <= args->size) &&
               EMBED_CALL(dbus_value_pass, PosixPickerCtx, .bytes_read = args->bytes_read, .size = args->size,
                          .at_pointer = at, .type = &inner, .depth = args->depth + 1u);
    }
    if ((code == '(') || (code == '{'))
    {
        const char closing = (code == '(') ? ')' : '}';
        *type += 1;
        while ((**type != closing) && (**type != '\0'))
        {
            if (!EMBED_CALL(dbus_value_pass, PosixPickerCtx, .bytes_read = args->bytes_read, .size = args->size,
                            .at_pointer = at, .type = type, .depth = args->depth + 1u))
            {
                return 0;
            }
        }
        *type += (**type == closing) ? 1 : 0;
        return 1;
    }
    // a basic value takes as many bytes as it aligns to
    const int basic = (code == 'y') || (code == 'b') || (code == 'h') || (code == 'i') || (code == 'u') ||
                      (code == 'n') || (code == 'q') || (code == 'x') || (code == 't') || (code == 'd');
    *at += basic ? EMBED_CALL(dbus_alignment_get, PosixPickerCtx, .code_character = code) : 0ULL;
    *type += 1;
    return basic && (*at <= args->size);
}

// the next message that the bus sends, read into `capacity` bytes of `bytes`. The fields of its head that this file
// reads go into `message`. The return is 1, or 0 where the connection no longer exists or the message does not fit
static int dbus_message_read(const PosixPickerCtx *args)
{
    DbusMessage *message = args->message_dbus_message_pointer;
    if (!EMBED_CALL(dbus_receive, PosixPickerCtx, .socket = args->socket, .bytes_bytess_other = args->bytes,
                    .size = 16ULL) ||
        (args->bytes[0] != 'l'))
    {
        return 0;
    }
    const unsigned long long body = EMBED_CALL(dbus_u32_get, PosixPickerCtx, .bytes_read = args->bytes, .at = 4ULL);
    const unsigned long long fields = EMBED_CALL(dbus_u32_get, PosixPickerCtx, .bytes_read = args->bytes, .at = 12ULL);
    const unsigned long long head = (16ULL + fields + 7ULL) & ~7ULL;
    if ((head + body > args->capacity) ||
        !EMBED_CALL(dbus_receive, PosixPickerCtx, .socket = args->socket, .bytes_bytess_other = args->bytes + 16,
                    .size = head + body - 16ULL))
    {
        return 0;
    }
    *message = (DbusMessage){args->bytes[1], 0u, "", "", args->bytes + head, body};
    for (unsigned long long at = 16ULL; at + 4ULL < 16ULL + fields;)
    {
        at = (at + 7ULL) & ~7ULL;
        const unsigned char code = args->bytes[at];
        const char *type = (const char *)args->bytes + at + 2ULL;
        const unsigned long long value = at + 2ULL + args->bytes[at + 1ULL] + 1ULL;
        const unsigned long long string_at = (value + 3ULL) & ~3ULL;
        if ((code == DBUS_REPLY_SERIAL) && (type[0] == 'u'))
        {
            message->reply_serial =
                EMBED_CALL(dbus_u32_get, PosixPickerCtx, .bytes_read = args->bytes, .at = string_at);
        }
        if (((code == DBUS_PATH) || (code == DBUS_MEMBER)) && ((type[0] == 'o') || (type[0] == 's')))
        {
            char *const into = (code == DBUS_PATH) ? message->path : message->member;
            const embed_word into_capacity =
                (code == DBUS_PATH) ? EMBED_SIZEOF(message->path) : EMBED_SIZEOF(message->member);
            VerbaLinea copied = {into, into_capacity, 0ULL};
            mmgr_line_put_n(&copied, (const char *)args->bytes + string_at + 4ULL,
                            EMBED_CALL(dbus_u32_get, PosixPickerCtx, .bytes_read = args->bytes, .at = string_at));
            (void)mmgr_line_finish(&copied);
        }
        unsigned long long passed = value;
        if (!EMBED_CALL(dbus_value_pass, PosixPickerCtx, .bytes_read = args->bytes, .size = 16ULL + fields,
                        .at_pointer = &passed, .type = &type, .depth = 0u))
        {
            return 0;
        }
        at = passed;
    }
    return 1;
}

// the call waits for the reply to the call `serial`, and skips every other message. The return is 1 with the reply in
// `message`, or 0 where an error came in its place or the connection no longer exists
EMBED_INLINE int dbus_reply(const PosixPickerCtx *args)
{
    for (;;)
    {
        if (!dbus_message_read(args))
        {
            return 0;
        }
        if (((args->message_dbus_message_pointer->type == DBUS_RETURN) ||
             (args->message_dbus_message_pointer->type == DBUS_ERROR)) &&
            (args->message_dbus_message_pointer->reply_serial == args->serial))
        {
            return args->message_dbus_message_pointer->type == DBUS_RETURN;
        }
    }
}

// a string of a body read at `*at`, its bytes into `text`, sized for `capacity`, the place after it into `*at`: 1, or 0
// where it does not fit the body
EMBED_INLINE int dbus_body_string(const PosixPickerCtx *args)
{
    unsigned long long *at = args->at_pointer;
    *at = (*at + 3ULL) & ~3ULL;
    if (*at + 4ULL > args->message_dbus_message_pointer_other->body_size)
    {
        return 0;
    }
    const unsigned long long length = EMBED_CALL(
        dbus_u32_get, PosixPickerCtx, .bytes_read = args->message_dbus_message_pointer_other->body, .at = *at);
    if (*at + 4ULL + length + 1ULL > args->message_dbus_message_pointer_other->body_size)
    {
        return 0;
    }
    VerbaLinea copied = {args->text_out, args->capacity_bytes, 0ULL};
    mmgr_line_put_n(&copied, (const char *)args->message_dbus_message_pointer_other->body + *at + 4ULL, length);
    *at += 4ULL + length + 1ULL;
    return mmgr_line_finish(&copied) != 0ULL;
}

// the session bus reached: the address that DBUS_SESSION_BUS_ADDRESS names, a socket path or an abstract name. Else it
// is the bus in the runtime folder of the reader. The call tells the bus the own id of the reader and starts the
// connection. The return is the socket, or -1
static int dbus_connect(void)
{
    char address[512];
    char path[256];
    int abstract = 0;
    VerbaLinea named = {path, EMBED_SIZEOF(path), 0ULL};
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "DBUS_SESSION_BUS_ADDRESS",
                   .value_out = address, .capacity = EMBED_SIZEOF(address)))
    {
        const char *const at_path = cellul.find(
            &(CatenaFinitaCfg){.src = address, .cap = EMBED_SIZEOF(address), .other = "path=", .other_cap = 8u});
        const char *const at_abstract = cellul.find(
            &(CatenaFinitaCfg){.src = address, .cap = EMBED_SIZEOF(address), .other = "abstract=", .other_cap = 16u});
        const char *from;
        if (at_path != EMBED_NULL)
        {
            from = at_path + 5;
        }
        else if (at_abstract != EMBED_NULL)
        {
            from = at_abstract + 9;
        }
        else
        {
            from = EMBED_NULL;
        }
        abstract = (at_path == EMBED_NULL) && (at_abstract != EMBED_NULL);
        if (from != EMBED_NULL)
        {
            mmgr_line_put_n(&named, from,
                            (embed_word)EMBED_CALL(
                                text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = from, .at = 0ULL,
                                .size = cellul.len(&(CatenaFinitaCfg){.src = from, .cap = POOL_BYTES}), .set = ",;"));
        }
    }
    if (named.at == 0ULL)
    {
        char folder[256];
        mmgr_line_put(&named,
                      EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx,
                                 .name = "XDG_RUNTIME_DIR", .value_out = folder, .capacity = EMBED_SIZEOF(folder))
                          ? folder
                          : "");
        mmgr_line_put(&named, "/bus");
    }
    const unsigned long long length = mmgr_line_finish(&named);
    KernelAddressLocal socket_address;
    memor.set(&(MemoriaCfg){.dst = &socket_address, .val = 0, .bytes = EMBED_SIZEOF(socket_address)});
    socket_address.sun_family = KERNEL_AF_UNIX;
    const unsigned long long offset = abstract ? 1ULL : 0ULL;
    if ((length == 0ULL) || (length + offset >= EMBED_SIZEOF(socket_address.sun_path)))
    {
        return -1;
    }
    memor.cpy(&(MemoriaCfg){.dst = socket_address.sun_path + offset, .src = path, .bytes = length});
    const int bus = kernel_socket(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM, 0);
    // an address's length is far below what a kernel_socklen counts
    const kernel_socklen size = (kernel_socklen)(EMBED_OFFSETOF(KernelAddressLocal, sun_path) + offset + length);
    if ((bus < 0) || (kernel_connect(bus, (const struct sockaddr *)&socket_address, size) != 0))
    {
        if (bus >= 0)
        {
            kernel_close(bus);
        }
        return -1;
    }
    (void)kernel_fcntl(bus, KERNEL_F_SETFD, KERNEL_FD_CLOEXEC);
    // the reader's id, its decimal digits each written as two hexadecimal ones, as EXTERNAL authentication names it
    char id[24];
    VerbaLinea id_line = {id, EMBED_SIZEOF(id), 0ULL};
    mmgr_line_decimal(&id_line, kernel_getuid(), 1u);
    (void)mmgr_line_finish(&id_line);
    char line[128];
    VerbaLinea auth = {line, EMBED_SIZEOF(line), 0ULL};
    mmgr_line_ch(&auth, '\0');
    mmgr_line_put(&auth, "AUTH EXTERNAL ");
    for (const char *digit = id; *digit != '\0'; digit += 1)
    {
        // a digit's byte is below 256
        mmgr_line_hex(&auth, (unsigned char)*digit, 2u);
    }
    mmgr_line_put(&auth, "\r\n");
    char answer[256];
    unsigned long long got = 0ULL;
    int authorized = mmgr_line_ok(&auth) &&
                     EMBED_CALL(dbus_send, PosixPickerCtx, .socket = bus, .bytes_bytess = line, .size = auth.at);
    while (authorized && (got + 1ULL < EMBED_SIZEOF(answer)) && ((got < 2ULL) || (answer[got - 1ULL] != '\n')))
    {
        authorized =
            EMBED_CALL(dbus_receive, PosixPickerCtx, .socket = bus, .bytes_bytess_other = answer + got, .size = 1ULL);
        got += 1ULL;
    }
    authorized = authorized && (got >= 2ULL) && (answer[0] == 'O') && (answer[1] == 'K') &&
                 EMBED_CALL(dbus_send, PosixPickerCtx, .socket = bus, .bytes_bytess = "BEGIN\r\n", .size = 7ULL);
    if (!authorized)
    {
        kernel_close(bus);
        return -1;
    }
    return bus;
}

// the file URI `uri` made a path in `path`, which has room for `capacity`, with its host taken off and its escapes
// read. The return is 1, or 0 where it is no file URI or does not fit
EMBED_INLINE int dbus_uri_path(const PosixPickerCtx *args)
{
    if (!cellul.starts(&(CatenaFinitaCfg){.src = args->uri, .other = "file://", .cap = PATH_MAX_LEN}))
    {
        return 0;
    }
    const char *at = cellul.chr(&(CatenaFinitaCfg){.src = args->uri + 7, .cap = PATH_MAX_LEN, .byte = '/'});
    VerbaLinea decoded = {args->path, args->capacity_bytes, 0ULL};
    if (at != EMBED_NULL)
    {
        EMBED_CALL(text_size_set.append_unescaped, TextSizeSetCfg, .out = &decoded, .text = at,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = at, .cap = POOL_BYTES}));
    }
    return mmgr_line_finish(&decoded) != 0ULL;
}

// the first file that the results of the Response signal name, `{"uris": [...]}`, made a path in `path`. The return
// is 1, or 0 where the reader canceled or the results name no file
EMBED_INLINE int dbus_response_read(const PosixPickerCtx *args)
{
    if ((args->message_dbus_message_pointer_other->body_size < 8ULL) ||
        (EMBED_CALL(dbus_u32_get, PosixPickerCtx, .bytes_read = args->message_dbus_message_pointer_other->body,
                    .at = 0ULL) != 0u))
    {
        return 0;
    }
    const unsigned long long length = EMBED_CALL(
        dbus_u32_get, PosixPickerCtx, .bytes_read = args->message_dbus_message_pointer_other->body, .at = 4ULL);
    const unsigned long long end = 8ULL + length;
    for (unsigned long long at = 8ULL; (at < end) && (end <= args->message_dbus_message_pointer_other->body_size);)
    {
        at = (at + 7ULL) & ~7ULL;
        char key[64];
        if (!EMBED_CALL(dbus_body_string, PosixPickerCtx,
                        .message_dbus_message_pointer_other = args->message_dbus_message_pointer_other,
                        .at_pointer = &at, .text_out = key, .capacity_bytes = EMBED_SIZEOF(key)) ||
            (at >= args->message_dbus_message_pointer_other->body_size))
        {
            return 0;
        }
        const char *type = (const char *)args->message_dbus_message_pointer_other->body + at + 1ULL;
        const int uris = cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "uris", .cap = EMBED_SIZEOF(key)}) &&
                         (type[0] == 'a') && (type[1] == 's');
        at += 1ULL + args->message_dbus_message_pointer_other->body[at] + 1ULL;
        if (uris)
        {
            unsigned long long first = ((at + 3ULL) & ~3ULL) + 4ULL;
            char uri[PATH_MAX_LEN * 3u];
            return (EMBED_CALL(dbus_u32_get, PosixPickerCtx,
                               .bytes_read = args->message_dbus_message_pointer_other->body,
                               .at = (at + 3ULL) & ~3ULL) > 0u) &&
                   EMBED_CALL(dbus_body_string, PosixPickerCtx,
                              .message_dbus_message_pointer_other = args->message_dbus_message_pointer_other,
                              .at_pointer = &first, .text_out = uri, .capacity_bytes = EMBED_SIZEOF(uri)) &&
                   EMBED_CALL(dbus_uri_path, PosixPickerCtx, .uri = uri, .path = args->path,
                              .capacity_bytes = args->capacity_bytes);
        }
        if (!EMBED_CALL(dbus_value_pass, PosixPickerCtx, .bytes_read = args->message_dbus_message_pointer_other->body,
                        .size = args->message_dbus_message_pointer_other->body_size, .at_pointer = &at, .type = &type,
                        .depth = 0u))
        {
            return 0;
        }
    }
    return 0;
}

int platform_file_pick(const PathCapacityCtx *args)
{
    static unsigned char s_message[DBUS_MESSAGE_MAX];
    args->path_out[0] = '\0';
    const int bus = dbus_connect();
    DbusWritten message;
    DbusMessage read;
    unsigned long long body_at = 0ULL;
    int chosen = bus >= 0;
    // the connection named to the bus
    EMBED_CALL(dbus_call_begin, PosixPickerCtx, .message = &message, .bytes = s_message,
               .capacity = EMBED_SIZEOF(s_message), .serial = 1u, .destination = "org.freedesktop.DBus",
               .object = "/org/freedesktop/DBus", .interface = "org.freedesktop.DBus", .member = "Hello",
               .signature = "", .body_length_at = &body_at);
    EMBED_CALL(dbus_call_end, PosixPickerCtx, .message = &message, .body_length_at_value = body_at, .head = message.at);
    chosen = chosen && message.fits &&
             EMBED_CALL(dbus_send, PosixPickerCtx, .socket = bus, .bytes_bytess = s_message, .size = message.at) &&
             EMBED_CALL(dbus_reply, PosixPickerCtx, .socket = bus, .bytes = s_message,
                        .capacity = EMBED_SIZEOF(s_message), .serial = 1u, .message_dbus_message_pointer = &read);
    // the portal's answers heard, every request's Response signal
    EMBED_CALL(dbus_call_begin, PosixPickerCtx, .message = &message, .bytes = s_message,
               .capacity = EMBED_SIZEOF(s_message), .serial = 2u, .destination = "org.freedesktop.DBus",
               .object = "/org/freedesktop/DBus", .interface = "org.freedesktop.DBus", .member = "AddMatch",
               .signature = "s", .body_length_at = &body_at);
    unsigned long long head = message.at;
    EMBED_CALL(dbus_string, PosixPickerCtx, .message = &message,
               .text = "type='signal',interface='org.freedesktop.portal.Request',member='Response'");
    EMBED_CALL(dbus_call_end, PosixPickerCtx, .message = &message, .body_length_at_value = body_at, .head = head);
    chosen = chosen && message.fits &&
             EMBED_CALL(dbus_send, PosixPickerCtx, .socket = bus, .bytes_bytess = s_message, .size = message.at) &&
             EMBED_CALL(dbus_reply, PosixPickerCtx, .socket = bus, .bytes = s_message,
                        .capacity = EMBED_SIZEOF(s_message), .serial = 2u, .message_dbus_message_pointer = &read);
    // the chooser asked for: a file to open, a folder, or a file to save
    EMBED_CALL(dbus_call_begin, PosixPickerCtx, .message = &message, .bytes = s_message,
               .capacity = EMBED_SIZEOF(s_message), .serial = 3u, .destination = "org.freedesktop.portal.Desktop",
               .object = "/org/freedesktop/portal/desktop", .interface = "org.freedesktop.portal.FileChooser",
               .member = (args->type == PICK_SAVE) ? "SaveFile" : "OpenFile", .signature = "ssa{sv}",
               .body_length_at = &body_at);
    head = message.at;
    EMBED_CALL(dbus_string, PosixPickerCtx, .message = &message, .text = "");
    const char *const file_title = (args->type == PICK_SAVE) ? "Save" : "Open";
    EMBED_CALL(dbus_string, PosixPickerCtx, .message = &message,
               .text = (args->type == PICK_FOLDER) ? "Choose a folder" : file_title);
    const unsigned long long options_at = message.at;
    EMBED_CALL(dbus_u32, PosixPickerCtx, .message = &message, .value = 0u);
    EMBED_CALL(dbus_align, PosixPickerCtx, .message = &message, .alignment = 8ULL);
    const unsigned long long options_start = message.at;
    EMBED_CALL(dbus_string, PosixPickerCtx, .message = &message, .text = "modal");
    EMBED_CALL(dbus_signature, PosixPickerCtx, .message = &message, .signature = "b");
    EMBED_CALL(dbus_u32, PosixPickerCtx, .message = &message, .value = 1u);
    if (args->type == PICK_FOLDER)
    {
        EMBED_CALL(dbus_align, PosixPickerCtx, .message = &message, .alignment = 8ULL);
        EMBED_CALL(dbus_string, PosixPickerCtx, .message = &message, .text = "directory");
        EMBED_CALL(dbus_signature, PosixPickerCtx, .message = &message, .signature = "b");
        EMBED_CALL(dbus_u32, PosixPickerCtx, .message = &message, .value = 1u);
    }
    // the count of the array of options starts where its entries begin
    EMBED_CALL(dbus_u32_at, PosixPickerCtx, .message = &message, .at = options_at,
               .value = (unsigned int)(message.at - options_start));
    EMBED_CALL(dbus_call_end, PosixPickerCtx, .message = &message, .body_length_at_value = body_at, .head = head);
    char handle[256];
    unsigned long long handle_at = 0ULL;
    chosen = chosen && message.fits &&
             EMBED_CALL(dbus_send, PosixPickerCtx, .socket = bus, .bytes_bytess = s_message, .size = message.at) &&
             EMBED_CALL(dbus_reply, PosixPickerCtx, .socket = bus, .bytes = s_message,
                        .capacity = EMBED_SIZEOF(s_message), .serial = 3u, .message_dbus_message_pointer = &read) &&
             EMBED_CALL(dbus_body_string, PosixPickerCtx, .message_dbus_message_pointer_other = &read,
                        .at_pointer = &handle_at, .text_out = handle, .capacity_bytes = EMBED_SIZEOF(handle));
    // the reader's answer waited for: the Response signal of the request the portal named
    while (chosen)
    {
        chosen = EMBED_CALL(dbus_message_read, PosixPickerCtx, .socket = bus, .bytes = s_message,
                            .capacity = EMBED_SIZEOF(s_message), .message_dbus_message_pointer = &read);
        const int answered =
            chosen && (read.type == DBUS_SIGNAL) &&
            cellul.eq(&(CatenaFinitaCfg){.src = read.member, .other = "Response", .cap = 64u}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = read.path, .other = handle, .cap = EMBED_SIZEOF(handle)});
        if (answered)
        {
            chosen = EMBED_CALL(dbus_response_read, PosixPickerCtx, .message_dbus_message_pointer_other = &read,
                                .path = args->path_out, .capacity_bytes = args->capacity_bytes);
            break;
        }
    }
    if (bus >= 0)
    {
        kernel_close(bus);
    }
    return chosen;
}
#endif
