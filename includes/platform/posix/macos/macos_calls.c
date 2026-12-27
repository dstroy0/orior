// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// macos_calls.c: the calls of posix_kernel.h on macOS. macOS keeps no stable interface of system calls, and Apple
// supports only the wrappers of libSystem. Each call here is the wrapper of the same name, with the arguments and the
// answer that posix_kernel.h gives it. A failed call leaves errno, which kernel_error_last reads. The constants of
// posix_kernel.h are those of macOS, and thus a flag passes through as it is. Where a type of the kernel mirrors one of
// the system, a static assertion holds the two to the same layout
#if defined(__APPLE__)
// openpty, login_tty, dladdr and pthread_threadid_np are the system's, outside strict C11
#define _DARWIN_C_SOURCE
#include "../posix_kernel.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <mach-o/dyld.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <util.h>

EMBED_STATIC_ASSERT(EMBED_SIZEOF(KernelTime) == EMBED_SIZEOF(struct timespec), "KernelTime must lay out as timespec");
EMBED_STATIC_ASSERT(EMBED_SIZEOF(KernelWait) == EMBED_SIZEOF(struct pollfd), "KernelWait must lay out as pollfd");
EMBED_STATIC_ASSERT(EMBED_SIZEOF(KernelWindow) == EMBED_SIZEOF(struct winsize), "KernelWindow must lay out as winsize");
EMBED_STATIC_ASSERT(EMBED_SIZEOF(KernelChild) >= EMBED_SIZEOF(siginfo_t), "KernelChild must hold a siginfo_t");
EMBED_STATIC_ASSERT(EMBED_SIZEOF(KernelAddressLocal) == EMBED_SIZEOF(struct sockaddr_un),
                    "KernelAddressLocal is sockaddr_un");
EMBED_STATIC_ASSERT(EMBED_SIZEOF(KernelAddressIp) == EMBED_SIZEOF(struct sockaddr_in),
                    "KernelAddressIp is sockaddr_in");

// ---- errors ----

int kernel_error_last(void)
{
    return errno;
}

void kernel_error_set(int number)
{
    errno = number;
}

// ---- descriptors and their files ----

int kernel_open(const char *path, int flags, kernel_mode mode)
{
    // Explicit cast carries the permissions as the mode of the wrapper
    return open(path, flags, (mode_t)mode);
}

int kernel_openat(int folder, const char *path, int flags, kernel_mode mode)
{
    // Explicit cast carries the permissions as the mode of the wrapper
    return openat(folder, path, flags, (mode_t)mode);
}

int kernel_close(int descriptor)
{
    return close(descriptor);
}

kernel_ssize kernel_read(int descriptor, void *bytes, embed_word count)
{
    return read(descriptor, bytes, count);
}

kernel_ssize kernel_write(int descriptor, const void *bytes, embed_word count)
{
    return write(descriptor, bytes, count);
}

kernel_ssize kernel_pread(int descriptor, void *bytes, embed_word count, kernel_offset at)
{
    return pread(descriptor, bytes, count, at);
}

kernel_ssize kernel_pwrite(int descriptor, const void *bytes, embed_word count, kernel_offset at)
{
    return pwrite(descriptor, bytes, count, at);
}

kernel_offset kernel_lseek(int descriptor, kernel_offset offset, int whence)
{
    return lseek(descriptor, offset, whence);
}

int kernel_fcntl(int descriptor, int command, long argument)
{
    // Explicit cast narrows the word of a command, a flag set or a descriptor, which an int holds
    return fcntl(descriptor, command, (int)argument);
}

int kernel_ioctl(int descriptor, unsigned long request, void *argument)
{
    return ioctl(descriptor, request, argument);
}

int kernel_dup(int descriptor)
{
    return dup(descriptor);
}

int kernel_dup2(int descriptor, int target)
{
    return dup2(descriptor, target);
}

int kernel_pipe2(int ends[2], int flags)
{
    // macOS has no pipe2: the call makes the pipe, then gives each end the flags. No program gets the ends before the
    // flags hold, as no other thread of the platform starts a program between the two calls
    if (pipe(ends) != 0)
    {
        return -1;
    }
    for (unsigned int end = 0u; end < 2u; end += 1u)
    {
        const int closes = ((flags & KERNEL_O_CLOEXEC) == 0) || (fcntl(ends[end], F_SETFD, FD_CLOEXEC) == 0);
        const int waits = ((flags & KERNEL_O_NONBLOCK) == 0) ||
                          (fcntl(ends[end], F_SETFL, fcntl(ends[end], F_GETFL) | O_NONBLOCK) == 0);
        if (!closes || !waits)
        {
            const int error = errno;
            (void)close(ends[0]);
            (void)close(ends[1]);
            errno = error;
            return -1;
        }
    }
    return 0;
}

int kernel_ftruncate(int descriptor, kernel_offset length)
{
    return ftruncate(descriptor, length);
}

int kernel_flock(int descriptor, int operation)
{
    return flock(descriptor, operation);
}

// macOS has no fadvise. The advice is a hint, and a kernel that takes none answers as one that took it
int kernel_fadvise(int descriptor, kernel_offset at, kernel_offset length, int advice)
{
    (void)descriptor;
    (void)at;
    (void)length;
    (void)advice;
    return 0;
}

// the facts of a file copied from what stat gives into the fields that the platform reads
static void macos_facts_copied(const struct stat *found, KernelFacts *facts)
{
    facts->st_mode = found->st_mode;
    facts->st_uid = found->st_uid;
    facts->st_size = found->st_size;
    facts->st_dev = (embed_u64)found->st_dev;
    facts->st_ino = found->st_ino;
    facts->st_atim.tv_sec = found->st_atimespec.tv_sec;
    facts->st_atim.tv_nsec = found->st_atimespec.tv_nsec;
    facts->st_mtim.tv_sec = found->st_mtimespec.tv_sec;
    facts->st_mtim.tv_nsec = found->st_mtimespec.tv_nsec;
}

int kernel_fstat(int descriptor, KernelFacts *facts)
{
    struct stat found;
    if (fstat(descriptor, &found) != 0)
    {
        return -1;
    }
    macos_facts_copied(&found, facts);
    return 0;
}

int kernel_stat(const char *path, KernelFacts *facts)
{
    struct stat found;
    if (stat(path, &found) != 0)
    {
        return -1;
    }
    macos_facts_copied(&found, facts);
    return 0;
}

int kernel_lstat(const char *path, KernelFacts *facts)
{
    struct stat found;
    if (lstat(path, &found) != 0)
    {
        return -1;
    }
    macos_facts_copied(&found, facts);
    return 0;
}

int kernel_isatty(int descriptor)
{
    return isatty(descriptor);
}

// ---- paths ----

int kernel_mkdir(const char *path, kernel_mode mode)
{
    // Explicit cast carries the permissions as the mode of the wrapper
    return mkdir(path, (mode_t)mode);
}

int kernel_unlink(const char *path)
{
    return unlink(path);
}

int kernel_fsync(int descriptor)
{
    return fsync(descriptor);
}

int kernel_shm_open(const char *name, int flags, kernel_mode mode)
{
    // Explicit cast carries the permissions as the mode of the wrapper
    return shm_open(name, flags, (mode_t)mode);
}

int kernel_shm_unlink(const char *name)
{
    return shm_unlink(name);
}

int kernel_rmdir(const char *path)
{
    return rmdir(path);
}

int kernel_rename(const char *from, const char *to)
{
    return rename(from, to);
}

int kernel_link(const char *from, const char *to)
{
    return link(from, to);
}

int kernel_symlink(const char *target, const char *path)
{
    return symlink(target, path);
}

kernel_ssize kernel_readlink(const char *path, char *bytes, embed_word capacity)
{
    return readlink(path, bytes, capacity);
}

int kernel_chmod(const char *path, kernel_mode mode)
{
    // Explicit cast carries the permissions as the mode of the wrapper
    return chmod(path, (mode_t)mode);
}

int kernel_utimensat(int folder, const char *path, const KernelTime times[2], int flags)
{
    // Explicit cast reads the two times as the timespecs that they lay out as, which the assertion above holds
    return utimensat(folder, path, (const struct timespec *)(const void *)times, flags);
}

char *kernel_getcwd(char *bytes, embed_word capacity)
{
    return getcwd(bytes, capacity);
}

int kernel_chdir(const char *path)
{
    return chdir(path);
}

// ---- folders ----

// The first bytes of the record's buffer hold the folder's stream of libSystem. The call reads the entries through
// readdir, and the buffer holds no entries here
static DIR *macos_folder_stream(const KernelFolder *folder)
{
    DIR *stream = EMBED_NULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &stream, .src = folder->bytes, .bytes = EMBED_SIZEOF(stream));
    return stream;
}

int kernel_folder_opened(const char *path, KernelFolder *folder)
{
    folder->descriptor = -1;
    folder->at = 0u;
    folder->held = 0u;
    const int descriptor = open(path, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (descriptor < 0)
    {
        return -1;
    }
    DIR *const stream = fdopendir(descriptor);
    if (stream == EMBED_NULL)
    {
        const int error = errno;
        (void)close(descriptor);
        errno = error;
        return -1;
    }
    folder->descriptor = descriptor;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = folder->bytes, .src = &stream, .bytes = EMBED_SIZEOF(stream));
    return 0;
}

const KernelEntry *kernel_folder_next(KernelFolder *folder)
{
    const struct dirent *const found = readdir(macos_folder_stream(folder));
    if (found == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    folder->entry.d_type = found->d_type;
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = found->d_name, .cap = EMBED_SIZEOF(folder->entry.d_name) - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = folder->entry.d_name, .src = found->d_name, .bytes = length);
    folder->entry.d_name[length] = '\0';
    return &folder->entry;
}

void kernel_folder_closed(KernelFolder *folder)
{
    // the stream holds the descriptor, and its close closes both
    if (folder->descriptor >= 0)
    {
        (void)closedir(macos_folder_stream(folder));
    }
    folder->descriptor = -1;
}

// ---- memory ----

void *kernel_mmap(void *address, embed_word bytes, int protection, int flags, int descriptor, kernel_offset offset)
{
    return mmap(address, bytes, protection, flags, descriptor, offset);
}

int kernel_munmap(void *address, embed_word bytes)
{
    return munmap(address, bytes);
}

int kernel_mprotect(void *address, embed_word bytes, int protection)
{
    return mprotect(address, bytes, protection);
}

int kernel_madvise(void *address, embed_word bytes, int advice)
{
    return madvise(address, bytes, advice);
}

// ---- time ----

int kernel_clock_gettime(int clock, KernelTime *now)
{
    // Explicit casts carry the clock as the clock of the wrapper, and read the time as the timespec it lays out as
    return clock_gettime((clockid_t)clock, (struct timespec *)(void *)now);
}

int kernel_nanosleep(const KernelTime *span)
{
    // Explicit cast reads the span as the timespec that it lays out as
    return nanosleep((const struct timespec *)(const void *)span, EMBED_NULL);
}

// ---- processes ----

kernel_pid kernel_getpid(void)
{
    return getpid();
}

unsigned int kernel_getuid(void)
{
    return getuid();
}

int kernel_kill(kernel_pid process, int signal)
{
    return kill(process, signal);
}

void kernel_exit(int code)
{
    // the end that _exit gives: no handler of atexit runs, and no stream flushes
    _exit(code);
}

kernel_pid kernel_fork(void)
{
    return fork();
}

int kernel_execve(const char *path, char *const words[], char *const environment[])
{
    return execve(path, words, environment);
}

kernel_pid kernel_waitpid(kernel_pid process, int *status, int options)
{
    return waitpid(process, status, options);
}

int kernel_waitid(int which, kernel_id id, KernelChild *child, int options)
{
    // Explicit casts carry the kind and the number of the child, and read the record as the siginfo_t it holds
    return waitid((idtype_t)which, (id_t)id, (siginfo_t *)(void *)child, options);
}

int kernel_setpgid(kernel_pid process, kernel_pid group)
{
    return setpgid(process, group);
}

kernel_pid kernel_setsid(void)
{
    return setsid();
}

int kernel_getpriority(int which, unsigned int who)
{
    // getpriority answers -1 as a priority too: the call clears the error first, and the caller reads it
    errno = 0;
    return getpriority(which, who);
}

int kernel_setpriority(int which, unsigned int who, int priority)
{
    return setpriority(which, who, priority);
}

unsigned int kernel_processors(void)
{
    const long count = sysconf(_SC_NPROCESSORS_ONLN);
    // Explicit cast narrows a count of processors, which an unsigned int holds
    return (count > 0L) ? (unsigned int)count : 1u;
}

int kernel_gethostname(char *name, embed_word capacity)
{
    return gethostname(name, capacity);
}

// ---- signals ----

KernelHandler kernel_signal(int number, KernelHandler handler)
{
    struct sigaction asked;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &asked, .bytes = EMBED_SIZEOF(asked), .val = 0);
    asked.sa_handler = handler;
    asked.sa_flags = SA_RESTART;
    (void)sigemptyset(&asked.sa_mask);
    struct sigaction before;
    if (sigaction(number, &asked, &before) != 0)
    {
        return KERNEL_SIG_DFL;
    }
    return before.sa_handler;
}

// ---- sockets ----

int kernel_socket(int family, int kind, int protocol)
{
    return socket(family, kind, protocol);
}

int kernel_bind(int socket, const void *address, kernel_socklen length)
{
    // Explicit cast reads the address as the head of an address of a socket
    return bind(socket, (const struct sockaddr *)address, length);
}

int kernel_listen(int socket, int backlog)
{
    return listen(socket, backlog);
}

int kernel_socketpair(int family, int kind, int protocol, int ends[2])
{
    return socketpair(family, kind, protocol, ends);
}

int kernel_accept(int socket, void *address, kernel_socklen *length)
{
    // Explicit cast reads the address as the head of an address of a socket
    return accept(socket, (struct sockaddr *)address, length);
}

int kernel_connect(int socket, const void *address, kernel_socklen length)
{
    // Explicit cast reads the address as the head of an address of a socket
    return connect(socket, (const struct sockaddr *)address, length);
}

kernel_ssize kernel_send(int socket, const void *bytes, embed_word count, int flags)
{
    return send(socket, bytes, count, flags);
}

kernel_ssize kernel_recv(int socket, void *bytes, embed_word count, int flags)
{
    return recv(socket, bytes, count, flags);
}

int kernel_shutdown(int socket, int how)
{
    return shutdown(socket, how);
}

int kernel_setsockopt(int socket, int level, int name, const void *value, kernel_socklen length)
{
    return setsockopt(socket, level, name, value, length);
}

int kernel_getsockopt(int socket, int level, int name, void *value, kernel_socklen *length)
{
    return getsockopt(socket, level, name, value, length);
}

int kernel_getsockname(int socket, void *address, kernel_socklen *length)
{
    // Explicit cast reads the address as the head of an address of a socket
    return getsockname(socket, (struct sockaddr *)address, length);
}

// the descriptors that one message carries at most
#define MACOS_DESCRIPTORS_CARRIED 16u

kernel_ssize kernel_send_descriptors(int socket, const void *bytes, embed_word count, const int *descriptors,
                                     unsigned int descriptor_count, int flags)
{
    if (descriptor_count > MACOS_DESCRIPTORS_CARRIED)
    {
        errno = EINVAL;
        return -1;
    }
    // the control at the alignment of a header of the control
    union {
        struct cmsghdr head;
        unsigned char bytes[CMSG_SPACE(EMBED_SIZEOF(int) * MACOS_DESCRIPTORS_CARRIED)];
    } control;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &control, .bytes = EMBED_SIZEOF(control), .val = 0);
    // Explicit cast takes the piece as the bytes of the call, which the kernel only reads
    struct iovec piece = {(void *)bytes, count};
    struct msghdr message;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &message, .bytes = EMBED_SIZEOF(message), .val = 0);
    message.msg_iov = &piece;
    message.msg_iovlen = 1;
    if (descriptor_count > 0u)
    {
        message.msg_control = control.bytes;
        // Explicit cast narrows the room of the control, which a socklen_t holds
        message.msg_controllen = (socklen_t)CMSG_SPACE(EMBED_SIZEOF(int) * descriptor_count);
        struct cmsghdr *const head = CMSG_FIRSTHDR(&message);
        head->cmsg_level = SOL_SOCKET;
        head->cmsg_type = SCM_RIGHTS;
        // Explicit cast narrows the length of the part, which a socklen_t holds
        head->cmsg_len = (socklen_t)CMSG_LEN(EMBED_SIZEOF(int) * descriptor_count);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = CMSG_DATA(head), .src = descriptors,
                   .bytes = EMBED_SIZEOF(int) * descriptor_count);
    }
    kernel_ssize sent = -1;
    do
    {
        sent = sendmsg(socket, &message, flags);
    } while ((sent < 0) && (errno == EINTR));
    return sent;
}

kernel_ssize kernel_receive_descriptors(int socket, void *bytes, embed_word count, int *descriptors,
                                        unsigned int capacity, unsigned int *received)
{
    union {
        struct cmsghdr head;
        unsigned char bytes[CMSG_SPACE(EMBED_SIZEOF(int) * MACOS_DESCRIPTORS_CARRIED)];
    } control;
    struct iovec piece = {bytes, count};
    struct msghdr message;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &message, .bytes = EMBED_SIZEOF(message), .val = 0);
    message.msg_iov = &piece;
    message.msg_iovlen = 1;
    message.msg_control = control.bytes;
    message.msg_controllen = EMBED_SIZEOF(control.bytes);
    kernel_ssize read_bytes = -1;
    do
    {
        read_bytes = recvmsg(socket, &message, 0);
    } while ((read_bytes < 0) && (errno == EINTR));
    *received = 0u;
    if (read_bytes < 0)
    {
        return -1;
    }
    // Each part that holds rights gives its descriptors to the capacity, each marked to close as a program starts. The
    // call closes the rest. macOS has no MSG_CMSG_CLOEXEC, and the mark comes after the receive
    for (struct cmsghdr *head = CMSG_FIRSTHDR(&message); head != EMBED_NULL; head = CMSG_NXTHDR(&message, head))
    {
        if ((head->cmsg_level != SOL_SOCKET) || (head->cmsg_type != SCM_RIGHTS))
        {
            continue;
        }
        const embed_word carried = (head->cmsg_len - CMSG_LEN(0)) / EMBED_SIZEOF(int);
        // Explicit cast reads the data of the part as the descriptors that it carries
        const int *const fds = (const int *)(const void *)CMSG_DATA(head);
        for (embed_word one = 0u; one < carried; one += 1u)
        {
            if (*received < capacity)
            {
                (void)fcntl(fds[one], F_SETFD, FD_CLOEXEC);
                descriptors[*received] = fds[one];
                *received += 1u;
            }
            else
            {
                (void)close(fds[one]);
            }
        }
    }
    return read_bytes;
}

// ---- waits ----

int kernel_poll(KernelWait *waits, unsigned int count, int milliseconds)
{
    // Explicit cast reads the waits as the pollfds that they lay out as, which the assertion above holds
    return poll((struct pollfd *)(void *)waits, count, milliseconds);
}

// ---- terminals ----

int kernel_openpty(int *control, int *terminal, const KernelWindow *size)
{
    // Explicit cast reads the size as the winsize that it lays out as, which the assertion above holds
    if (openpty(control, terminal, EMBED_NULL, EMBED_NULL, (struct winsize *)(embed_address)size) != 0)
    {
        return -1;
    }
    // as on Linux, neither end passes to a program that the process starts
    (void)fcntl(*control, F_SETFD, FD_CLOEXEC);
    (void)fcntl(*terminal, F_SETFD, FD_CLOEXEC);
    return 0;
}

int kernel_login_tty(int terminal)
{
    return login_tty(terminal);
}

int kernel_window_set(int descriptor, const KernelWindow *size)
{
    // Explicit cast takes the size as the word of the request, which the kernel only reads
    return ioctl(descriptor, TIOCSWINSZ, (void *)(embed_address)size);
}

int kernel_bytes_ready(int descriptor, int *count)
{
    return ioctl(descriptor, FIONREAD, count);
}

// ---- threads ----

// The address wait and wake of macOS: compare and wait on 32 bits, and a wake of one or of every sleeper. The limit
// is in microseconds, where 0 is no end
extern int __ulock_wait(embed_u32 operation, void *address, embed_u64 value, embed_u32 timeout_us);
extern int __ulock_wake(embed_u32 operation, void *address, embed_u64 wake_value);
#define MACOS_ULOCK_COMPARE_AND_WAIT 1u
#define MACOS_ULOCK_WAKE_ALL 0x00000100u

int kernel_word_wait(volatile embed_u32 *word, embed_u32 expected, long long nanoseconds)
{
    // A wait of no time on Linux answers at once, and a limit of 0 on macOS has no end. Such a wait takes the least
    // limit, one microsecond. A wait with no limit takes 0
    // Explicit cast narrows a limit in microseconds, which the caller keeps below 2^32
    const embed_u32 microseconds =
        (nanoseconds < 0LL) ? 0u : ((nanoseconds < 1000LL) ? 1u : (embed_u32)(nanoseconds / 1000LL));
    // Explicit cast takes the address of the word, which the wait only reads
    const int answer = __ulock_wait(MACOS_ULOCK_COMPARE_AND_WAIT, (void *)(embed_address)word, expected, microseconds);
    return (answer < 0) ? -1 : 0;
}

void kernel_word_wake(volatile embed_u32 *word, unsigned int count)
{
    const embed_u32 operation = MACOS_ULOCK_COMPARE_AND_WAIT | ((count > 1u) ? MACOS_ULOCK_WAKE_ALL : 0u);
    // Explicit cast takes the address of the word, which the wake only reads
    (void)__ulock_wake(operation, (void *)(embed_address)word, 0u);
}

// a thread of libSystem, its work and its context
struct KernelThread
{
    pthread_t handle;
    void (*run)(void *context);
    void *context;
    int detached;
};

// the start of each thread: its work, then its record given back where it runs detached, as no join comes for it
static void *macos_thread_began(void *argument)
{
    // Explicit cast reads the argument as the record of the thread
    KernelThread *const thread = (KernelThread *)argument;
    thread->run(thread->context);
    if (thread->detached != 0)
    {
        (void)munmap(thread, EMBED_SIZEOF(KernelThread));
    }
    return EMBED_NULL;
}

int kernel_thread_started(KernelThread **thread, void (*run)(void *context), void *context, embed_word stack_bytes,
                          int detached)
{
    // the record lives in pages of its own, as on Linux, and goes back at the join or as a detached thread ends
    KernelThread *const record = (KernelThread *)mmap(EMBED_NULL, EMBED_SIZEOF(KernelThread), PROT_READ | PROT_WRITE,
                                                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (record == MAP_FAILED)
    {
        return -1;
    }
    record->run = run;
    record->context = context;
    record->detached = detached;
    pthread_attr_t attributes;
    int answer = pthread_attr_init(&attributes);
    const embed_word page = (embed_word)getpagesize();
    // Explicit cast takes the page size, which getpagesize answers positive
    const embed_word stack = (stack_bytes + page - 1u) & ~(page - 1u);
    answer = (answer == 0) ? pthread_attr_setstacksize(&attributes, stack) : answer;
    answer =
        ((answer == 0) && (detached != 0)) ? pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED) : answer;
    // A detached thread can end and give its record back before the create returns. Its handle goes to a word of the
    // call's own. A joined thread keeps its record until the join, and the handle goes there after the create
    pthread_t handle;
    answer = (answer == 0) ? pthread_create(&handle, &attributes, macos_thread_began, record) : answer;
    (void)pthread_attr_destroy(&attributes);
    if (answer != 0)
    {
        (void)munmap(record, EMBED_SIZEOF(KernelThread));
        errno = answer;
        return -1;
    }
    if (detached == 0)
    {
        record->handle = handle;
    }
    *thread = record;
    return 0;
}

void kernel_thread_joined(KernelThread *thread)
{
    (void)pthread_join(thread->handle, EMBED_NULL);
    (void)munmap(thread, EMBED_SIZEOF(KernelThread));
}

long kernel_thread_id(void)
{
    embed_u64 number = 0u;
    (void)pthread_threadid_np(EMBED_NULL, &number);
    // Explicit cast takes the number of the thread, which the system keeps below 2^63
    return (long)number;
}

void kernel_yield(void)
{
    (void)sched_yield();
}

// ---- the module ----

embed_word kernel_program_path(char *path, embed_word capacity)
{
    // a capacity is far below what an embed_u32 counts
    embed_u32 size = (embed_u32)capacity;
    if (_NSGetExecutablePath(path, &size) != 0)
    {
        return 0u;
    }
    return cellul.len(&(CatenaFinitaCfg){.src = path, .cap = capacity});
}

embed_word kernel_module_path(const void *address, char *path, embed_word capacity, embed_u64 *base)
{
    Dl_info found;
    if ((dladdr(address, &found) == 0) || (found.dli_fname == EMBED_NULL))
    {
        return 0u;
    }
    if (base != EMBED_NULL)
    {
        // Explicit cast reads the address of the image's first byte as a number
        *base = (embed_u64)(embed_address)found.dli_fbase;
    }
    if (path == EMBED_NULL)
    {
        return 1u;
    }
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = found.dli_fname, .cap = capacity);
    if (length >= capacity)
    {
        return 0u;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = found.dli_fname, .bytes = length + 1u);
    return length;
}

embed_word kernel_page_bytes(void)
{
    // Explicit cast takes the page size, which getpagesize answers positive
    return (embed_word)getpagesize();
}

unsigned long kernel_hardware_caps(void)
{
    // macOS gives no bits of the features of the processor, and no SVE runs there
    return 0UL;
}

#endif
