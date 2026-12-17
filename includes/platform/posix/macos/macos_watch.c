// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// macos_watch.c: the tree's changes as macOS reports them, through one stream of FSEvents over the whole tree. The
// stream gives each file's own events on a queue of the watch's own, and the queue's thread tells the caller. A path
// that is not there now went away, a path made or moved in came in, and any other path changed. A folder that came in
// tells of no file inside it, and thus it reports a lost record. Where the system refuses, watch.c reads the tree every
// two seconds instead
#include "../../../callback_cfg/callback_cfg.h"
#include "../../../system_calls/system_calls.h"
#include "cellularum_laboro/cellularum_laboro.h"

#if defined(__APPLE__)
#include "../posix_kernel.h"
#include <CoreServices/CoreServices.h>
#include <dispatch/dispatch.h>

// the seconds that the system holds events before it gives them, so that a save's several writes come as one answer
#define CLI_FSEVENTS_LATENCY 0.05

// The watch: the stream, its queue and whom the watch tells. The real path of the tree's top, with each link resolved,
// as the system writes the paths of its events, and that path's length
typedef struct
{
    FSEventStreamRef stream;
    dispatch_queue_t queue;
    CliChangeFn emit;
    void *context;
    char root[CLI_PATH_MAX_LEN];
    unsigned long long root_length;
} CliFsEvents;

static CliFsEvents s_watch;

// the events that tell the record lost: the system dropped events, or a folder needs a read of all under it
#define CLI_FSEVENTS_LOST                                                                                              \
    (kFSEventStreamEventFlagMustScanSubDirs | kFSEventStreamEventFlagUserDropped |                                     \
     kFSEventStreamEventFlagKernelDropped | kFSEventStreamEventFlagRootChanged)
// the events of a path that came in: made, or moved in under its new name
#define CLI_FSEVENTS_CAME (kFSEventStreamEventFlagItemCreated | kFSEventStreamEventFlagItemRenamed)

// One event of the system, its path and its flags, told to the caller by the path from the tree's top. A path outside
// the tree, or the top itself, tells nothing
static void cli_fsevent_emit(const char *path, FSEventStreamEventFlags flags)
{
    if ((flags & CLI_FSEVENTS_LOST) != 0u)
    {
        EMBED_CALL(s_watch.emit, CliEachPathTypeCfg, .context = s_watch.context, .path = "", .type = CLI_CHANGE_LOST);
        return;
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_PATH_MAX_LEN});
    if ((length <= (s_watch.root_length + 1ULL)) ||
        !cellul.starts(&(CatenaFinitaCfg){.src = path, .other = s_watch.root, .cap = CLI_PATH_MAX_LEN}) ||
        (path[s_watch.root_length] != '/'))
    {
        return;
    }
    const char *const relative = path + s_watch.root_length + 1ULL;
    KernelFacts facts;
    const int there = kernel_stat(path, &facts) == 0;
    if (there && ((flags & CLI_FSEVENTS_CAME) != 0u) && ((flags & kFSEventStreamEventFlagItemIsDir) != 0u))
    {
        EMBED_CALL(s_watch.emit, CliEachPathTypeCfg, .context = s_watch.context, .path = "", .type = CLI_CHANGE_LOST);
        return;
    }
    unsigned int type = CLI_CHANGE_MODIFIED;
    if (!there)
    {
        type = CLI_CHANGE_REMOVED;
    }
    else if ((flags & CLI_FSEVENTS_CAME) != 0u)
    {
        type = CLI_CHANGE_ADDED;
    }
    EMBED_CALL(s_watch.emit, CliEachPathTypeCfg, .context = s_watch.context, .path = relative, .type = type);
}

// The system's answer on the watch's queue: `count` events, each path with its flags
static void cli_fsevents_answered(ConstFSEventStreamRef stream, void *context, size_t count, void *paths,
                                  const FSEventStreamEventFlags flags[], const FSEventStreamEventId ids[])
{
    (void)stream;
    (void)context;
    (void)ids;
    // the stream gives the paths as C texts, as the start asks for them
    const char *const *const texts = (const char *const *)paths;
    for (size_t at = 0u; at < count; at += 1u)
    {
        cli_fsevent_emit(texts[at], flags[at]);
    }
}

// a job that does nothing: the stop waits for it, and thus for each answer already on the queue
static void cli_fsevents_drained(void *context)
{
    (void)context;
}

int cli_watch_system_start(const CliRootContextCtx *args)
{
    cli_watch_system_stop();
    if (kernel_realpath(args->root, s_watch.root, sizeof(s_watch.root)) == NULL)
    {
        return 0;
    }
    s_watch.root_length = cellul.len(&(CatenaFinitaCfg){.src = s_watch.root, .cap = CLI_PATH_MAX_LEN});
    const CFStringRef top = CFStringCreateWithCString(kCFAllocatorDefault, s_watch.root, kCFStringEncodingUTF8);
    if (top == NULL)
    {
        return 0;
    }
    const void *const tops[1] = {top};
    const CFArrayRef watched = CFArrayCreate(kCFAllocatorDefault, tops, 1, &kCFTypeArrayCallBacks);
    CFRelease(top);
    if (watched == NULL)
    {
        return 0;
    }
    s_watch.emit = args->emit;
    s_watch.context = args->context;
    FSEventStreamContext context = {0, NULL, NULL, NULL, NULL};
    s_watch.stream = FSEventStreamCreate(kCFAllocatorDefault, cli_fsevents_answered, &context, watched,
                                         kFSEventStreamEventIdSinceNow, CLI_FSEVENTS_LATENCY,
                                         kFSEventStreamCreateFlagFileEvents | kFSEventStreamCreateFlagNoDefer |
                                             kFSEventStreamCreateFlagWatchRoot);
    CFRelease(watched);
    if (s_watch.stream == NULL)
    {
        return 0;
    }
    s_watch.queue = dispatch_queue_create("orior.watch", DISPATCH_QUEUE_SERIAL);
    if (s_watch.queue == NULL)
    {
        FSEventStreamRelease(s_watch.stream);
        s_watch.stream = NULL;
        return 0;
    }
    FSEventStreamSetDispatchQueue(s_watch.stream, s_watch.queue);
    if (!FSEventStreamStart(s_watch.stream))
    {
        FSEventStreamInvalidate(s_watch.stream);
        FSEventStreamRelease(s_watch.stream);
        dispatch_release(s_watch.queue);
        s_watch.stream = NULL;
        s_watch.queue = NULL;
        return 0;
    }
    return 1;
}

void cli_watch_system_stop(void)
{
    if (s_watch.stream == NULL)
    {
        return;
    }
    FSEventStreamStop(s_watch.stream);
    FSEventStreamInvalidate(s_watch.stream);
    // no answer comes after the invalidation, and an answer already on the queue ends before this wait does
    dispatch_sync_f(s_watch.queue, NULL, cli_fsevents_drained);
    FSEventStreamRelease(s_watch.stream);
    dispatch_release(s_watch.queue);
    s_watch.stream = NULL;
    s_watch.queue = NULL;
}
#endif
