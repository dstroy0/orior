// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_mount.c: the tree of a program served as a folder on Linux (../../platform_mount.h), through FUSE.
//
// fusermount3 runs as root. It mounts the folder and hands the descriptor of /dev/fuse back over a pair of sockets
// (libfuse, lib/mount.c). Its option auto_unmount keeps it on its end of the pair, with every signal blocked. As this
// process closes its end, by its own end or a kill, it unmounts the folder.
//
// The kernel sends each request on the descriptor, and each reply is one write (Documentation/filesystems/fuse.rst,
// include/uapi/linux/fuse.h). A read that the program cannot answer yet waits in a list. An eventfd wakes the loop
// to ask again
#include "../../platform_mount.h"

#if defined(__linux__)
#include "../posix_kernel.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "linux_kernel.h"
#include "memoria_operor/memoria_operor.h"
#include <linux/fuse.h>

// The bytes of one read at max, which the mount option max_read sets. A reply holds them after its head
#define MOUNT_READ_MAX 131072u

// The bytes of one request at max. The kernel refuses a read of the descriptor below FUSE_MIN_READ_BUFFER, or below
// the head of a write and the max_write of the reply to INIT
#define MOUNT_REQUEST_MAX 65536u
#define MOUNT_WRITE_MAX 4096u

// the protocol of FUSE spoken: 7.23 laid out fuse_init_out as it is now, and the mount asks for no later feature
#define MOUNT_MINOR_LEAST 23u
#define MOUNT_MINOR 31u

// the seconds that the kernel keeps a name and its attributes. The tree never changes while the mount serves it
#define MOUNT_VALID_SECONDS 86400ULL

// the kinds of a node and the modes of the system: a folder read and searched by all, a file read by all
#define MOUNT_MODE_FOLDER 0040555u
#define MOUNT_MODE_FILE 0100444u
#define MOUNT_DIRENT_FOLDER 4u
#define MOUNT_DIRENT_FILE 8u

// the node of the tree that FUSE names the root
#define MOUNT_ROOT 1ULL

// The bytes of one name at max: NAME_MAX of the system, which a lookup's walk refuses past, and the namelen of the
// mount's statfs
#define MOUNT_NAME_MAX 255ULL

// One node of the tree: a folder or a file. A node's name is a span of a file's path. A folder's children are a
// list of their own, the first by `child` and each next by `next`. 0 ends each list, as node 0 is no node
typedef struct
{
    unsigned long long parent;
    unsigned long long child;
    unsigned long long next;
    const char *name;
    unsigned long long name_bytes;
    unsigned long long file; // the index of its file, or ~0 for a folder
} MountNode;

// one read that waits: the request it answers, its file, its place and its bytes
typedef struct
{
    unsigned long long unique;
    unsigned long long file;
    unsigned long long at;
    unsigned int count;
} MountWaiting;

// What one mount holds while it serves: its nodes, its buffers, the reads that wait and the ids of its owner
typedef struct
{
    PlatformMount *mount;
    MountNode *nodes;
    unsigned long long node_count;
    unsigned long long *opened;
    unsigned char *request;
    unsigned char *reply;
    MountWaiting *waiting;
    unsigned int waiting_count;
    unsigned int user;
    unsigned int group;
    int device;
    VerbaLinea *err_msg;
} MountCtx;

static int mount_descriptor(unsigned long long held)
{
    // Explicit cast reads the descriptor that the mount holds in a word back as the descriptor
    return (int)held;
}

static int mount_failed(MountCtx *ctx, const char *why, const char *what)
{
    if (ctx->err_msg != EMBED_NULL)
    {
        mmgr_line_put(ctx->err_msg, why);
        mmgr_line_put(ctx->err_msg, what);
    }
    return 0;
}

static int mount_same(const char *one, unsigned long long one_bytes, const char *other, unsigned long long other_bytes)
{
    return (one_bytes == other_bytes) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = other, .bytes = (embed_word)one_bytes) == 0);
}

// the child of `folder` named by `name`, or 0
static unsigned long long mount_child(const MountCtx *ctx, unsigned long long folder, const char *name,
                                      unsigned long long name_bytes)
{
    for (unsigned long long node = ctx->nodes[folder].child; node != 0ULL; node = ctx->nodes[node].next)
    {
        if (mount_same(ctx->nodes[node].name, ctx->nodes[node].name_bytes, name, name_bytes))
        {
            return node;
        }
    }
    return 0ULL;
}

// a node put under `folder`, last of its children
static unsigned long long mount_node_put(MountCtx *ctx, unsigned long long folder, const char *name,
                                         unsigned long long name_bytes, unsigned long long file)
{
    const unsigned long long node = ctx->node_count;
    ctx->node_count += 1ULL;
    MountNode *const put = &ctx->nodes[node];
    put->parent = folder;
    put->child = 0ULL;
    put->next = 0ULL;
    put->name = name;
    put->name_bytes = name_bytes;
    put->file = file;
    unsigned long long *last = &ctx->nodes[folder].child;
    while (*last != 0ULL)
    {
        last = &ctx->nodes[*last].next;
    }
    *last = node;
    return node;
}

// The tree of the files' paths: a folder for each folder that a path names, and a node for each file. The nodes are
// at max one for each name of each path, and the root
static int mount_tree_made(MountCtx *ctx)
{
    const PlatformMount *const mount = ctx->mount;
    unsigned long long names = 1ULL;
    for (unsigned long long file = 0ULL; file < mount->file_count; file += 1ULL)
    {
        const char *const path = mount->files[file].path;
        const embed_word length =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        for (embed_word at = 0u; at < length; at += 1u)
        {
            names += (path[at] == '/') ? 1ULL : 0ULL;
        }
        names += 1ULL;
    }
    // the serve of the mount gives the tree back before its call returns: cells of the temporary tier
    ctx->nodes = (MountNode *)platform_cell_cleared((embed_word)names + 1u, EMBED_SIZEOF(MountNode),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ctx->opened = (unsigned long long *)platform_cell_cleared((embed_word)mount->file_count + 1u,
                                                              EMBED_SIZEOF(unsigned long long),
                                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((ctx->nodes == EMBED_NULL) || (ctx->opened == EMBED_NULL))
    {
        return mount_failed(ctx, "the pool could not hold the tree of ", "the mount");
    }
    ctx->node_count = MOUNT_ROOT + 1ULL;
    ctx->nodes[MOUNT_ROOT].file = ~0ULL;
    for (unsigned long long file = 0ULL; file < mount->file_count; file += 1ULL)
    {
        const char *const path = mount->files[file].path;
        const embed_word length =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        unsigned long long folder = MOUNT_ROOT;
        embed_word start = 0u;
        for (embed_word at = 0u; at <= length; at += 1u)
        {
            if ((at < length) && (path[at] != '/'))
            {
                continue;
            }
            const unsigned long long name_bytes = (unsigned long long)(at - start);
            const unsigned long long found = mount_child(ctx, folder, path + start, name_bytes);
            const int last = (at == length);
            // The system walks "." and ".." itself and never asks the mount for them. It also looks up no name past
            // MOUNT_NAME_MAX bytes. A folder would list such a name, and no reader could open it
            const int named = (name_bytes != 0ULL) && (name_bytes <= MOUNT_NAME_MAX) &&
                              !mount_same(path + start, name_bytes, ".", 1ULL) &&
                              !mount_same(path + start, name_bytes, "..", 2ULL);
            if (!named || (last && (found != 0ULL)) || (!last && (found != 0ULL) && (ctx->nodes[found].file != ~0ULL)))
            {
                return mount_failed(ctx,
                                    "two files share a path, or a path names a file that no reader can reach: ", path);
            }
            folder =
                (found != 0ULL) ? found : mount_node_put(ctx, folder, path + start, name_bytes, last ? file : ~0ULL);
            start = at + 1u;
        }
    }
    return 1;
}

// one reply: the head, then `count` bytes of payload that lie after it in ctx->reply. A negative `error` is an errno
// and carries no payload
static void mount_replied(const MountCtx *ctx, unsigned long long unique, int error, embed_word count)
{
    struct fuse_out_header *const head = (struct fuse_out_header *)(void *)ctx->reply;
    const embed_word bytes = EMBED_SIZEOF(*head) + ((error == 0) ? count : 0u);
    // the head and its payload fit the reply, which holds MOUNT_READ_MAX past the head, and a count of 32 bits
    head->len = (embed_u32)bytes;
    head->error = error;
    head->unique = unique;
    // A write that fails is a request the kernel ended meanwhile, as an interrupt or an unmount ends one. The next
    // read of the descriptor tells the loop of an unmount
    (void)kernel_write(ctx->device, ctx->reply, bytes);
}

// the payload of the reply, past its head
static void *mount_payload(const MountCtx *ctx)
{
    return ctx->reply + EMBED_SIZEOF(struct fuse_out_header);
}

static void mount_attr(const MountCtx *ctx, unsigned long long node, struct fuse_attr *attr)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = attr, .bytes = EMBED_SIZEOF(*attr), .val = 0);
    const MountNode *const it = &ctx->nodes[node];
    const int folder = (it->file == ~0ULL);
    attr->ino = node;
    attr->size = folder ? 0ULL : ctx->mount->files[it->file].bytes;
    attr->blocks = (attr->size + 511ULL) / 512ULL;
    attr->mode = folder ? MOUNT_MODE_FOLDER : MOUNT_MODE_FILE;
    attr->nlink = folder ? 2u : 1u;
    attr->uid = ctx->user;
    attr->gid = ctx->group;
    attr->blksize = 4096u;
}

static int mount_node_known(const MountCtx *ctx, unsigned long long node)
{
    return (node >= MOUNT_ROOT) && (node < ctx->node_count);
}

static void mount_lookup(const MountCtx *ctx, const struct fuse_in_header *in, const char *name, embed_word room)
{
    const embed_word name_bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = room);
    const unsigned long long node = (mount_node_known(ctx, in->nodeid) && (ctx->nodes[in->nodeid].file == ~0ULL))
                                        ? mount_child(ctx, in->nodeid, name, (unsigned long long)name_bytes)
                                        : 0ULL;
    if (node == 0ULL)
    {
        mount_replied(ctx, in->unique, -KERNEL_ENOENT, 0u);
        return;
    }
    struct fuse_entry_out *const entry = (struct fuse_entry_out *)mount_payload(ctx);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = entry, .bytes = EMBED_SIZEOF(*entry), .val = 0);
    entry->nodeid = node;
    entry->entry_valid = MOUNT_VALID_SECONDS;
    entry->attr_valid = MOUNT_VALID_SECONDS;
    mount_attr(ctx, node, &entry->attr);
    mount_replied(ctx, in->unique, 0, EMBED_SIZEOF(*entry));
}

static void mount_getattr(const MountCtx *ctx, const struct fuse_in_header *in)
{
    if (!mount_node_known(ctx, in->nodeid))
    {
        mount_replied(ctx, in->unique, -KERNEL_ENOENT, 0u);
        return;
    }
    struct fuse_attr_out *const out = (struct fuse_attr_out *)mount_payload(ctx);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .bytes = EMBED_SIZEOF(*out), .val = 0);
    out->attr_valid = MOUNT_VALID_SECONDS;
    mount_attr(ctx, in->nodeid, &out->attr);
    mount_replied(ctx, in->unique, 0, EMBED_SIZEOF(*out));
}

// An open of a file read only. The first open of each file calls the program's `opened`. The page cache keeps what a
// read gave, as the file never changes
static void mount_open(MountCtx *ctx, const struct fuse_in_header *in, const struct fuse_open_in *open)
{
    const int known = mount_node_known(ctx, in->nodeid);
    const unsigned long long file = known ? ctx->nodes[in->nodeid].file : ~0ULL;
    if (file == ~0ULL)
    {
        mount_replied(ctx, in->unique, known ? -KERNEL_EISDIR : -KERNEL_ENOENT, 0u);
        return;
    }
    if ((open->flags & (unsigned int)KERNEL_O_ACCMODE) != (unsigned int)KERNEL_O_RDONLY)
    {
        mount_replied(ctx, in->unique, -KERNEL_EROFS, 0u);
        return;
    }
    if ((ctx->opened[file] == 0ULL) && (ctx->mount->opened(ctx->mount->context, file) == 0))
    {
        mount_replied(ctx, in->unique, -KERNEL_EIO, 0u);
        return;
    }
    ctx->opened[file] = 1ULL;
    struct fuse_open_out *const out = (struct fuse_open_out *)mount_payload(ctx);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .bytes = EMBED_SIZEOF(*out), .val = 0);
    out->fh = file;
    out->open_flags = FOPEN_KEEP_CACHE;
    mount_replied(ctx, in->unique, 0, EMBED_SIZEOF(*out));
}

// A read of `count` bytes of `file` from `at`, cut at the file's end. 1 where the loop answered it, 0 where it waits
static int mount_read_answered(MountCtx *ctx, unsigned long long unique, unsigned long long file, unsigned long long at,
                               unsigned int count)
{
    const unsigned long long bytes = ctx->mount->files[file].bytes;
    const unsigned long long left = (at < bytes) ? (bytes - at) : 0ULL;
    const unsigned long long given = (left < (unsigned long long)count) ? left : (unsigned long long)count;
    if (given == 0ULL)
    {
        mount_replied(ctx, unique, 0, 0u);
        return 1;
    }
    const long long read = ctx->mount->read(ctx->mount->context, file, at, (unsigned char *)mount_payload(ctx), given);
    if (read == PLATFORM_MOUNT_LATER)
    {
        return 0;
    }
    // a read is at max MOUNT_READ_MAX bytes, which an embed_word holds
    mount_replied(ctx, unique, (read == (long long)given) ? 0 : -KERNEL_EIO, (embed_word)given);
    return 1;
}

static void mount_read(MountCtx *ctx, const struct fuse_in_header *in, const struct fuse_read_in *read)
{
    const unsigned long long file = read->fh;
    if ((file >= ctx->mount->file_count) || (read->size > MOUNT_READ_MAX))
    {
        mount_replied(ctx, in->unique, -KERNEL_EIO, 0u);
        return;
    }
    if (mount_read_answered(ctx, in->unique, file, read->offset, read->size))
    {
        return;
    }
    if (ctx->waiting_count >= PLATFORM_MOUNT_WAITING)
    {
        mount_replied(ctx, in->unique, -KERNEL_EIO, 0u);
        return;
    }
    MountWaiting *const wait = &ctx->waiting[ctx->waiting_count];
    ctx->waiting_count += 1u;
    wait->unique = in->unique;
    wait->file = file;
    wait->at = read->offset;
    wait->count = read->size;
}

// each read that waits asked again, the answered ones taken out of the list
static void mount_waiting_asked(MountCtx *ctx)
{
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < ctx->waiting_count; at += 1u)
    {
        const MountWaiting wait = ctx->waiting[at];
        if (!mount_read_answered(ctx, wait.unique, wait.file, wait.at, wait.count))
        {
            ctx->waiting[kept] = wait;
            kept += 1u;
        }
    }
    ctx->waiting_count = kept;
}
// An interrupt of a read that waits ends it with EINTR (Documentation/filesystems/fuse.rst, the section on interrupts).
// The kernel sends an interrupt only once the loop read its request. The loop reads one request at a time. A request
// that no longer waits thus has its answer. The kernel ignores a reply to such an interrupt, and the loop sends none.
//
// A server that reads on many threads may see an interrupt before its request. It replies EAGAIN, and the kernel
// sends the interrupt again. This loop never sees that case
static void mount_interrupt(MountCtx *ctx, const struct fuse_interrupt_in *interrupt)
{
    for (unsigned int at = 0u; at < ctx->waiting_count; at += 1u)
    {
        if (ctx->waiting[at].unique == interrupt->unique)
        {
            mount_replied(ctx, interrupt->unique, -KERNEL_EINTR, 0u);
            ctx->waiting_count -= 1u;
            ctx->waiting[at] = ctx->waiting[ctx->waiting_count];
            return;
        }
    }
}

// The entries of a folder from the place `read->offset`: ".", "..", then its children in their order. Each entry
// names the place of the next, and the reply holds as many whole entries as fit `read->size`
static void mount_readdir(const MountCtx *ctx, const struct fuse_in_header *in, const struct fuse_read_in *read)
{
    if (!mount_node_known(ctx, in->nodeid) || (ctx->nodes[in->nodeid].file != ~0ULL))
    {
        mount_replied(ctx, in->unique, -KERNEL_ENOTDIR, 0u);
        return;
    }
    const MountNode *const folder = &ctx->nodes[in->nodeid];
    unsigned char *const out = (unsigned char *)mount_payload(ctx);
    const embed_word room = (read->size < MOUNT_READ_MAX) ? (embed_word)read->size : (embed_word)MOUNT_READ_MAX;
    embed_word used = 0u;
    unsigned long long place = 0ULL;
    unsigned long long node = folder->child;
    // The children end at node 0, after the two first entries
    for (; (place < 2ULL) || (node != 0ULL); place += 1ULL)
    {
        const char *name = ".";
        unsigned long long name_bytes = 1ULL;
        unsigned long long ino = in->nodeid;
        unsigned int kind = MOUNT_DIRENT_FOLDER;
        if (place == 1ULL)
        {
            name = "..";
            name_bytes = 2ULL;
            ino = (folder->parent != 0ULL) ? folder->parent : MOUNT_ROOT;
        }
        else if (place >= 2ULL)
        {
            name = ctx->nodes[node].name;
            name_bytes = ctx->nodes[node].name_bytes;
            ino = node;
            kind = (ctx->nodes[node].file == ~0ULL) ? MOUNT_DIRENT_FOLDER : MOUNT_DIRENT_FILE;
            node = ctx->nodes[node].next;
        }
        if (place < read->offset)
        {
            continue;
        }
        // FUSE_NAME_OFFSET of the kernel takes offsetof of the C library, and this is the same offset
        const embed_word entry = FUSE_DIRENT_ALIGN(EMBED_OFFSETOF(struct fuse_dirent, name) + (embed_word)name_bytes);
        if ((used + entry) > room)
        {
            break;
        }
        struct fuse_dirent *const dirent = (struct fuse_dirent *)(void *)(out + used);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = dirent, .bytes = entry, .val = 0);
        dirent->ino = ino;
        dirent->off = place + 1ULL;
        // a name is a span of a path, below PLATFORM_PATH_BYTES, which 32 bits count
        dirent->namelen = (embed_u32)name_bytes;
        dirent->type = kind;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = dirent->name, .src = name, .bytes = (embed_word)name_bytes);
        used += entry;
    }
    mount_replied(ctx, in->unique, 0, used);
}

static void mount_statfs(const MountCtx *ctx, const struct fuse_in_header *in)
{
    struct fuse_statfs_out *const out = (struct fuse_statfs_out *)mount_payload(ctx);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .bytes = EMBED_SIZEOF(*out), .val = 0);
    out->st.bsize = 4096u;
    out->st.frsize = 4096u;
    out->st.namelen = (embed_u32)MOUNT_NAME_MAX;
    out->st.files = ctx->node_count - 1ULL;
    mount_replied(ctx, in->unique, 0, EMBED_SIZEOF(*out));
}

// The reply to INIT: the protocol the mount speaks, with no feature asked for. 1, or 0 where the kernel speaks no
// protocol that lays out fuse_init_out as the mount does
static int mount_init(MountCtx *ctx, const struct fuse_in_header *in, const struct fuse_init_in *init)
{
    if ((init->major != FUSE_KERNEL_VERSION) || (init->minor < MOUNT_MINOR_LEAST))
    {
        mount_replied(ctx, in->unique, -KERNEL_EPROTO, 0u);
        return mount_failed(ctx, "the kernel speaks a protocol of FUSE before 7.23", "");
    }
    struct fuse_init_out *const out = (struct fuse_init_out *)mount_payload(ctx);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .bytes = EMBED_SIZEOF(*out), .val = 0);
    out->major = FUSE_KERNEL_VERSION;
    out->minor = (init->minor < MOUNT_MINOR) ? init->minor : MOUNT_MINOR;
    out->max_readahead = init->max_readahead;
    out->max_write = MOUNT_WRITE_MAX;
    out->time_gran = 1u;
    mount_replied(ctx, in->unique, 0, EMBED_SIZEOF(*out));
    return 1;
}

// the end of the loop of a mount: it goes on, an unmount ended it, or it failed
#define MOUNT_GOES_ON 1
#define MOUNT_UNMOUNTED 0
#define MOUNT_FAILED (-1)

// One request answered: MOUNT_GOES_ON, or MOUNT_UNMOUNTED at DESTROY, or MOUNT_FAILED
static int mount_request(MountCtx *ctx, embed_word bytes)
{
    const struct fuse_in_header *const in = (const struct fuse_in_header *)(const void *)ctx->request;
    if ((bytes < EMBED_SIZEOF(*in)) || (in->len != bytes))
    {
        (void)mount_failed(ctx, "the kernel sent a request whose length is not its own", "");
        return MOUNT_FAILED;
    }
    const unsigned char *const body = ctx->request + EMBED_SIZEOF(*in);
    const embed_word body_bytes = bytes - EMBED_SIZEOF(*in);
    // each request of the kernel holds the whole body of its opcode; a short one is a fault of the kernel's
    switch (in->opcode)
    {
    case FUSE_INIT:
        return ((body_bytes >= EMBED_SIZEOF(struct fuse_init_in)) &&
                mount_init(ctx, in, (const struct fuse_init_in *)(const void *)body))
                   ? MOUNT_GOES_ON
                   : MOUNT_FAILED;
    case FUSE_LOOKUP:
        mount_lookup(ctx, in, (const char *)body, body_bytes);
        return MOUNT_GOES_ON;
    case FUSE_GETATTR:
        mount_getattr(ctx, in);
        return MOUNT_GOES_ON;
    case FUSE_OPEN:
        if (body_bytes >= EMBED_SIZEOF(struct fuse_open_in))
        {
            mount_open(ctx, in, (const struct fuse_open_in *)(const void *)body);
            return MOUNT_GOES_ON;
        }
        break;
    case FUSE_OPENDIR: {
        struct fuse_open_out *const out = (struct fuse_open_out *)mount_payload(ctx);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .bytes = EMBED_SIZEOF(*out), .val = 0);
        mount_replied(ctx, in->unique, 0, EMBED_SIZEOF(*out));
        return MOUNT_GOES_ON;
    }
    case FUSE_READ:
        if (body_bytes >= EMBED_SIZEOF(struct fuse_read_in))
        {
            mount_read(ctx, in, (const struct fuse_read_in *)(const void *)body);
            return MOUNT_GOES_ON;
        }
        break;
    case FUSE_READDIR:
        if (body_bytes >= EMBED_SIZEOF(struct fuse_read_in))
        {
            mount_readdir(ctx, in, (const struct fuse_read_in *)(const void *)body);
            return MOUNT_GOES_ON;
        }
        break;
    case FUSE_STATFS:
        mount_statfs(ctx, in);
        return MOUNT_GOES_ON;
    case FUSE_INTERRUPT:
        if (body_bytes >= EMBED_SIZEOF(struct fuse_interrupt_in))
        {
            mount_interrupt(ctx, (const struct fuse_interrupt_in *)(const void *)body);
        }
        return MOUNT_GOES_ON;
    case FUSE_FORGET:
    case FUSE_BATCH_FORGET:
        // a node lives as long as the mount, and the kernel takes no reply to a forget
        return MOUNT_GOES_ON;
    case FUSE_RELEASE:
    case FUSE_RELEASEDIR:
    case FUSE_FLUSH:
    case FUSE_ACCESS:
        mount_replied(ctx, in->unique, 0, 0u);
        return MOUNT_GOES_ON;
    case FUSE_DESTROY:
        // The kernel sends DESTROY to a mount of a block device alone (fs/fuse/inode.c). A mount of fusermount3 ends
        // when a read of the descriptor gives ENODEV. libfuse gives this reply too
        mount_replied(ctx, in->unique, 0, 0u);
        return MOUNT_UNMOUNTED;
    default:
        // the kernel takes ENOSYS as "not served" and asks no more for that opcode
        mount_replied(ctx, in->unique, -KERNEL_ENOSYS, 0u);
        return MOUNT_GOES_ON;
    }
    mount_replied(ctx, in->unique, -KERNEL_EIO, 0u);
    return MOUNT_GOES_ON;
}

// The decimal of `value` into `out`, which has room for 24
static void mount_decimal(char *out, unsigned int value)
{
    VerbaLinea line = mmgr_line_over(out, 24u);
    mmgr_line_decimal(&line, value, 1u);
    (void)mmgr_line_finish(&line);
}

// fusermount3 started on `folder`, the descriptor of /dev/fuse taken from it. `held` takes the end of the sockets that
// keeps the mount: the folder unmounts as it closes
static int mount_device_taken(MountCtx *ctx, const char *folder, int *held, PlatformProgram *helper)
{
    int ends[2] = {-1, -1};
    if (kernel_socketpair(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM, 0, ends) != 0)
    {
        return mount_failed(ctx, "the system gave no pair of sockets for ", folder);
    }
    // only fusermount3 takes its end, and this end must close with this process alone, or the mount never ends
    (void)kernel_fcntl(ends[1], KERNEL_F_SETFD, KERNEL_FD_CLOEXEC);
    char given[24];
    mount_decimal(given, (unsigned int)ends[0]);
    const PlatformSetting settings[1] = {{"_FUSE_COMMFD", given}};
    const char *const words[] = {
        "fusermount3", "-o",   "ro,nosuid,nodev,auto_unmount,max_read=131072,fsname=orior,subtype=orior",
        "--",          folder, EMBED_NULL};
    PlatformStart start;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &start, .bytes = EMBED_SIZEOF(start), .val = 0);
    start.words = words;
    start.settings = settings;
    start.setting_count = 1u;
    start.output = PLATFORM_OUTPUT_OWN;
    start.err_msg = ctx->err_msg;
    const int started = platform_program_started(&start, helper);
    (void)kernel_close(ends[0]);
    unsigned char byte = 0u;
    int device = -1;
    unsigned int received = 0u;
    const kernel_ssize answer =
        started ? kernel_receive_descriptors(ends[1], &byte, 1u, &device, 1u, &received) : (kernel_ssize)-1;
    if ((answer <= 0) || (received != 1u))
    {
        (void)kernel_close(ends[1]);
        return started ? mount_failed(ctx, "fusermount3 did not mount ", folder) : 0;
    }
    *held = ends[1];
    ctx->device = device;
    return 1;
}

int platform_mount_served(PlatformMount *mount, const char *folder, VerbaLinea *err_msg)
{
    MountCtx ctx;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &ctx, .bytes = EMBED_SIZEOF(ctx), .val = 0);
    ctx.mount = mount;
    ctx.err_msg = err_msg;
    ctx.device = -1;
    ctx.user = kernel_getuid();
    // Explicit cast reads the number of the group, which getgid answers and which no error makes negative
    ctx.group = (unsigned int)linux_call0(LINUX_CALL_GETGID);
    // the request, the reply and the waits end with this serve: cells of the temporary tier
    ctx.request = (unsigned char *)platform_cell_taken(MOUNT_REQUEST_MAX, platform_place_g_program_owner,
                                                       PLATFORM_TIER_TEMPORARY);
    ctx.reply = (unsigned char *)platform_cell_taken(EMBED_SIZEOF(struct fuse_out_header) + MOUNT_READ_MAX,
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ctx.waiting = (MountWaiting *)platform_cell_cleared(PLATFORM_MOUNT_WAITING, EMBED_SIZEOF(MountWaiting),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const int wake = kernel_eventfd(0u, KERNEL_EFD_CLOEXEC);
    int held = -1;
    PlatformProgram helper;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &helper, .bytes = EMBED_SIZEOF(helper), .val = 0);
    int ok = ((ctx.request != EMBED_NULL) && (ctx.reply != EMBED_NULL) && (ctx.waiting != EMBED_NULL) && (wake >= 0))
                 ? mount_tree_made(&ctx)
                 : mount_failed(&ctx, "the pool or the system could not hold ", "the mount");
    // Explicit cast keeps the descriptor in a word of the mount, which is no descriptor on another system
    mount->wake = (unsigned long long)(long long)wake;
    ok = ok && mount_device_taken(&ctx, folder, &held, &helper);
    // Explicit cast keeps the descriptor in a word of the mount
    mount->device = (unsigned long long)(long long)ctx.device;
    mount->served = ok;
    int state = ok ? MOUNT_GOES_ON : MOUNT_FAILED;
    while (state == MOUNT_GOES_ON)
    {
        KernelWait waits[2] = {{ctx.device, KERNEL_POLLIN, 0}, {wake, KERNEL_POLLIN, 0}};
        if (kernel_poll(waits, 2u, -1) < 0)
        {
            state = (kernel_error_last() == KERNEL_EINTR) ? MOUNT_GOES_ON : MOUNT_FAILED;
            continue;
        }
        if ((waits[1].revents & KERNEL_POLLIN) != 0)
        {
            unsigned long long woken = 0ULL;
            (void)kernel_read(wake, &woken, EMBED_SIZEOF(woken));
            mount_waiting_asked(&ctx);
        }
        if ((waits[0].revents & (KERNEL_POLLIN | KERNEL_POLLERR | KERNEL_POLLHUP)) == 0)
        {
            continue;
        }
        const kernel_ssize got = kernel_read(ctx.device, ctx.request, MOUNT_REQUEST_MAX);
        if (got < 0)
        {
            // ENODEV is the unmount. ENOENT is a request that an abort ended as the kernel copied it, and the next
            // read gives the abort. EINTR is a signal. ECONNABORTED is an abort through /sys/fs/fuse/connections, and
            // it fails the mount (fs/fuse/dev.c, fuse_dev_do_read; libfuse treats each the same)
            const int error = kernel_error_last();
            state = (error == KERNEL_ENODEV) ? MOUNT_UNMOUNTED
                    : ((error == KERNEL_ENOENT) || (error == KERNEL_EINTR) || (error == KERNEL_EAGAIN)) ? MOUNT_GOES_ON
                                                                                                        : MOUNT_FAILED;
            continue;
        }
        // a request is at max MOUNT_REQUEST_MAX bytes, which an embed_word holds
        state = mount_request(&ctx, (embed_word)got);
    }
    if (ok && (state == MOUNT_FAILED))
    {
        (void)mount_failed(&ctx, "the mount stopped on an error of the system at ", folder);
    }
    const int served = ok && (state == MOUNT_UNMOUNTED);
    mount->served = 0;
    if (ctx.device >= 0)
    {
        (void)kernel_close(ctx.device);
    }
    if (held >= 0)
    {
        // the close ends the mount: fusermount3 unmounts the folder and ends
        (void)kernel_close(held);
        PlatformEnding ending;
        (void)platform_program_ending(&helper, &ending);
    }
    if (wake >= 0)
    {
        (void)kernel_close(wake);
    }
    platform_cell_released(ctx.waiting, platform_place_g_program_owner);
    platform_cell_released(ctx.reply, platform_place_g_program_owner);
    platform_cell_released(ctx.request, platform_place_g_program_owner);
    platform_cell_released(ctx.opened, platform_place_g_program_owner);
    platform_cell_released(ctx.nodes, platform_place_g_program_owner);
    return served;
}

void platform_mount_woken(const PlatformMount *mount)
{
    const unsigned long long one = 1ULL;
    (void)kernel_write(mount_descriptor(mount->wake), &one, EMBED_SIZEOF(one));
}

#endif
