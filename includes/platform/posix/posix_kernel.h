// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_kernel.h: the calls of the kernel that the POSIX files of the platform make, with no C library. Each call has
// the arguments and the answer of the call of POSIX of the same name past its prefix. A call that fails answers -1, or
// EMBED_NULL for a pointer, and leaves the number of its error for kernel_error_last. Linux makes each call through the
// instruction of the system call (linux_calls.c). macOS makes it through the wrapper of the system call in libSystem
// (macos_calls.c). The constants and the structures are those of the kernel of each system
#ifndef POSIX_KERNEL_H
#define POSIX_KERNEL_H

#if !defined(_WIN32)

#include "embed_types.h"

EMBED_BEGIN_DECLS

typedef long kernel_ssize;
typedef embed_i64 kernel_offset;
typedef int kernel_pid;
typedef unsigned int kernel_socklen;
typedef unsigned int kernel_mode;
typedef embed_i64 kernel_time;
typedef unsigned int kernel_id;

// a time in seconds and nanoseconds, as timespec lays it
typedef struct
{
    kernel_time tv_sec;
    long tv_nsec;
} KernelTime;

// the number of the error of the last call of this thread that failed
int kernel_error_last(void);

// the number of the error of this thread set, as a call clears it before a call whose -1 is a value
void kernel_error_set(int number);

// ---- the numbers of the errors ----
#define KERNEL_ENXIO 6
#define KERNEL_E2BIG 7
#define KERNEL_ENOEXEC 8
#define KERNEL_EFAULT 14
#define KERNEL_EBUSY 16
#define KERNEL_ENODEV 19
#define KERNEL_ENFILE 23
#define KERNEL_EMFILE 24
#define KERNEL_ENOTTY 25
#define KERNEL_ETXTBSY 26
#define KERNEL_EFBIG 27
#define KERNEL_ESPIPE 29
#define KERNEL_EROFS 30
#define KERNEL_EMLINK 31
#define KERNEL_EDOM 33
#if defined(__linux__)
#define KERNEL_EPERM 1
#define KERNEL_ENOENT 2
#define KERNEL_ESRCH 3
#define KERNEL_EINTR 4
#define KERNEL_EIO 5
#define KERNEL_EBADF 9
#define KERNEL_ECHILD 10
#define KERNEL_EAGAIN 11
#define KERNEL_ENOMEM 12
#define KERNEL_EACCES 13
#define KERNEL_EEXIST 17
#define KERNEL_EXDEV 18
#define KERNEL_ENOTDIR 20
#define KERNEL_EISDIR 21
#define KERNEL_EINVAL 22
#define KERNEL_ENOSPC 28
#define KERNEL_EPIPE 32
#define KERNEL_ERANGE 34
#define KERNEL_ENAMETOOLONG 36
#define KERNEL_ENOSYS 38
#define KERNEL_ENOTEMPTY 39
#define KERNEL_ELOOP 40
#define KERNEL_EPROTO 71
#define KERNEL_EWOULDBLOCK 11
#define KERNEL_EADDRINUSE 98
#define KERNEL_ECONNRESET 104
#define KERNEL_ENOTCONN 107
#define KERNEL_ETIMEDOUT 110
#define KERNEL_ECONNREFUSED 111
#define KERNEL_EALREADY 114
#define KERNEL_EINPROGRESS 115
#elif defined(__APPLE__)
#define KERNEL_EPERM 1
#define KERNEL_ENOENT 2
#define KERNEL_ESRCH 3
#define KERNEL_EINTR 4
#define KERNEL_EIO 5
#define KERNEL_EBADF 9
#define KERNEL_ECHILD 10
#define KERNEL_ENOMEM 12
#define KERNEL_EACCES 13
#define KERNEL_EEXIST 17
#define KERNEL_EXDEV 18
#define KERNEL_ENOTDIR 20
#define KERNEL_EISDIR 21
#define KERNEL_EINVAL 22
#define KERNEL_ENOSPC 28
#define KERNEL_EPIPE 32
#define KERNEL_ERANGE 34
#define KERNEL_EAGAIN 35
#define KERNEL_EWOULDBLOCK 35
#define KERNEL_EINPROGRESS 36
#define KERNEL_EALREADY 37
#define KERNEL_EADDRINUSE 48
#define KERNEL_ECONNRESET 54
#define KERNEL_ENOTCONN 57
#define KERNEL_ETIMEDOUT 60
#define KERNEL_ECONNREFUSED 61
#define KERNEL_ELOOP 62
#define KERNEL_ENAMETOOLONG 63
#define KERNEL_ENOTEMPTY 66
#define KERNEL_ENOSYS 78
#endif

// ---- descriptors and their files ----
#define KERNEL_STDIN 0
#define KERNEL_STDOUT 1
#define KERNEL_STDERR 2
#define KERNEL_SEEK_SET 0
#define KERNEL_SEEK_CUR 1
#define KERNEL_SEEK_END 2
#define KERNEL_F_DUPFD 0
#define KERNEL_F_GETFD 1
#define KERNEL_F_SETFD 2
#define KERNEL_F_GETFL 3
#define KERNEL_F_SETFL 4
#define KERNEL_FD_CLOEXEC 1
#define KERNEL_LOCK_SH 1
#define KERNEL_LOCK_EX 2
#define KERNEL_LOCK_NB 4
#define KERNEL_LOCK_UN 8
#if defined(__linux__)
#define KERNEL_O_ACCMODE 3
#define KERNEL_O_RDONLY 0
#define KERNEL_O_WRONLY 1
#define KERNEL_O_RDWR 2
#define KERNEL_O_CREAT 0100
#define KERNEL_O_EXCL 0200
#define KERNEL_O_NOCTTY 0400
#define KERNEL_O_TRUNC 01000
#define KERNEL_O_APPEND 02000
#define KERNEL_O_NONBLOCK 04000
#define KERNEL_O_CLOEXEC 02000000
#define KERNEL_O_PATH 010000000
#if defined(__aarch64__)
#define KERNEL_O_DIRECTORY 040000
#define KERNEL_O_DIRECT 0200000
#define KERNEL_O_NOFOLLOW 0100000
#else
#define KERNEL_O_DIRECTORY 0200000
#define KERNEL_O_DIRECT 040000
#define KERNEL_O_NOFOLLOW 0400000
#endif
#define KERNEL_F_DUPFD_CLOEXEC 1030
#define KERNEL_F_ADD_SEALS 1033
#define KERNEL_F_GET_SEALS 1034
#define KERNEL_AT_FDCWD (-100)
#define KERNEL_AT_SYMLINK_NOFOLLOW 0x100
#define KERNEL_AT_REMOVEDIR 0x200
#define KERNEL_AT_EMPTY_PATH 0x1000
// the advice of fadvise that the pages of a range are no longer needed, as include/uapi/linux/fadvise.h numbers it
#define KERNEL_FADV_DONTNEED 4
#elif defined(__APPLE__)
#define KERNEL_O_RDONLY 0
#define KERNEL_O_WRONLY 1
#define KERNEL_O_RDWR 2
#define KERNEL_O_NONBLOCK 0x4
#define KERNEL_O_APPEND 0x8
#define KERNEL_O_CREAT 0x200
#define KERNEL_O_TRUNC 0x400
#define KERNEL_O_EXCL 0x800
#define KERNEL_O_NOCTTY 0x20000
#define KERNEL_O_DIRECTORY 0x100000
#define KERNEL_O_NOFOLLOW 0x100
#define KERNEL_O_CLOEXEC 0x1000000
// macOS has no direct read by a flag of open, and kernel_fadvise takes no advice there
#define KERNEL_O_DIRECT 0
#define KERNEL_FADV_DONTNEED 4
#define KERNEL_F_DUPFD_CLOEXEC 67
#define KERNEL_AT_FDCWD (-2)
#define KERNEL_AT_SYMLINK_NOFOLLOW 0x20
#define KERNEL_AT_REMOVEDIR 0x80
#endif

// the kinds of a file in the mode of its facts
#define KERNEL_S_IFMT 0170000
#define KERNEL_S_IFSOCK 0140000
#define KERNEL_S_IFLNK 0120000
#define KERNEL_S_IFREG 0100000
#define KERNEL_S_IFDIR 0040000
#define KERNEL_S_IFIFO 0010000
// the bits of the permissions of a file: the owner, the group and the rest, each to read, to write and to run
#define KERNEL_S_IRUSR 0400
#define KERNEL_S_IWUSR 0200
#define KERNEL_S_IXUSR 0100
#define KERNEL_S_IRGRP 0040
#define KERNEL_S_IWGRP 0020
#define KERNEL_S_IXGRP 0010
#define KERNEL_S_IROTH 0004
#define KERNEL_S_IWOTH 0002
#define KERNEL_S_IXOTH 0001
#define KERNEL_S_ISDIR(mode_) (((mode_) & KERNEL_S_IFMT) == KERNEL_S_IFDIR)
#define KERNEL_S_ISREG(mode_) (((mode_) & KERNEL_S_IFMT) == KERNEL_S_IFREG)
#define KERNEL_S_ISLNK(mode_) (((mode_) & KERNEL_S_IFMT) == KERNEL_S_IFLNK)
#define KERNEL_S_ISSOCK(mode_) (((mode_) & KERNEL_S_IFMT) == KERNEL_S_IFSOCK)

// The facts of a file that the platform reads, under the names of the fields of stat. They are its kind and its
// permissions, its owner, its bytes, and its device and number. Last are the times of its last access and last write
typedef struct
{
    kernel_mode st_mode;
    kernel_id st_uid;
    embed_i64 st_size;
    embed_u64 st_dev;
    embed_u64 st_ino;
    KernelTime st_atim;
    KernelTime st_mtim;
} KernelFacts;
#if defined(__linux__)
#define KERNEL_UTIME_OMIT ((1L << 30) - 2L)
#define KERNEL_UTIME_NOW ((1L << 30) - 1L)
#elif defined(__APPLE__)
#define KERNEL_UTIME_OMIT (-2L)
#define KERNEL_UTIME_NOW (-1L)
#endif

int kernel_open(const char *path, int flags, kernel_mode mode);
int kernel_openat(int folder, const char *path, int flags, kernel_mode mode);
int kernel_close(int descriptor);
kernel_ssize kernel_read(int descriptor, void *bytes, embed_word count);
kernel_ssize kernel_write(int descriptor, const void *bytes, embed_word count);
kernel_ssize kernel_pread(int descriptor, void *bytes, embed_word count, kernel_offset at);
kernel_ssize kernel_pwrite(int descriptor, const void *bytes, embed_word count, kernel_offset at);
kernel_offset kernel_lseek(int descriptor, kernel_offset offset, int whence);
int kernel_fcntl(int descriptor, int command, long argument);
int kernel_ioctl(int descriptor, unsigned long request, void *argument);
int kernel_dup(int descriptor);
int kernel_dup2(int descriptor, int target);
int kernel_pipe2(int ends[2], int flags);
int kernel_ftruncate(int descriptor, kernel_offset length);
int kernel_flock(int descriptor, int operation);
// advice on the pages of a range of a file: 0, or the error. The advice is a hint, and a kernel may take none
int kernel_fadvise(int descriptor, kernel_offset at, kernel_offset length, int advice);
int kernel_fstat(int descriptor, KernelFacts *facts);
int kernel_stat(const char *path, KernelFacts *facts);
int kernel_lstat(const char *path, KernelFacts *facts);
int kernel_isatty(int descriptor);

// ---- paths ----

// the bytes of the longest path that a call of a path takes, its terminator among them
#define KERNEL_PATH_BYTES 4096u
int kernel_mkdir(const char *path, kernel_mode mode);
int kernel_unlink(const char *path);

// the bytes of the file of `descriptor` written through to its disk: 0, or -1
int kernel_fsync(int descriptor);

// The named shared memory `name`, which starts with '/', opened with `flags` and made with `mode`: its descriptor, or
// -1. The unlink takes the name off, and a process that holds it open keeps its pages
int kernel_shm_open(const char *name, int flags, kernel_mode mode);
int kernel_shm_unlink(const char *name);
int kernel_rmdir(const char *path);
int kernel_rename(const char *from, const char *to);
int kernel_link(const char *from, const char *to);
int kernel_symlink(const char *target, const char *path);
kernel_ssize kernel_readlink(const char *path, char *bytes, embed_word capacity);
int kernel_chmod(const char *path, kernel_mode mode);
int kernel_utimensat(int folder, const char *path, const KernelTime times[2], int flags);
char *kernel_getcwd(char *bytes, embed_word capacity);
int kernel_chdir(const char *path);

// The path of `path` with every link and each "." and ".." resolved, into `resolved` of `capacity` bytes, as realpath
// gives it. `resolved`, or EMBED_NULL where a part is not there or the path does not fit
char *kernel_realpath(const char *path, char *resolved, embed_word capacity);

// ---- folders ----

// One entry of a folder: its name, terminated, and its kind, one of KERNEL_DT_*
#define KERNEL_DT_UNKNOWN 0
#define KERNEL_DT_DIR 4
#define KERNEL_DT_REG 8
#define KERNEL_DT_LNK 10
typedef struct
{
    unsigned char d_type;
    char d_name[256];
} KernelEntry;

// a folder open for its entries: its descriptor, and the bytes of the entries that the last read gave
typedef struct
{
    int descriptor;
    embed_word at;
    embed_word held;
    KernelEntry entry;
    unsigned char bytes[8192];
} KernelFolder;

// the folder at `path` opened into `folder`: 0, or -1
int kernel_folder_opened(const char *path, KernelFolder *folder);

// the next entry of the folder, "." and ".." among them, or EMBED_NULL at the end or where the read failed
const KernelEntry *kernel_folder_next(KernelFolder *folder);

// the folder closed
void kernel_folder_closed(KernelFolder *folder);

// ---- memory ----
#define KERNEL_PROT_NONE 0
#define KERNEL_PROT_READ 1
#define KERNEL_PROT_WRITE 2
#define KERNEL_PROT_EXEC 4
#define KERNEL_MAP_SHARED 0x01
#define KERNEL_MAP_PRIVATE 0x02
#define KERNEL_MAP_FIXED 0x10
#if defined(__linux__)
#define KERNEL_MAP_ANONYMOUS 0x20
#define KERNEL_MADV_DONTNEED 4
#define KERNEL_MFD_CLOEXEC 1U
#define KERNEL_MFD_ALLOW_SEALING 2U
#elif defined(__APPLE__)
#define KERNEL_MAP_ANONYMOUS 0x1000
#define KERNEL_MADV_DONTNEED 4
#endif
#define KERNEL_MAP_FAILED ((void *)-1)

void *kernel_mmap(void *address, embed_word bytes, int protection, int flags, int descriptor, kernel_offset offset);
int kernel_munmap(void *address, embed_word bytes);
int kernel_mprotect(void *address, embed_word bytes, int protection);
int kernel_madvise(void *address, embed_word bytes, int advice);

// ---- time ----
#define KERNEL_CLOCK_REALTIME 0
#if defined(__linux__)
#define KERNEL_CLOCK_MONOTONIC 1
#elif defined(__APPLE__)
#define KERNEL_CLOCK_MONOTONIC 6
#endif

int kernel_clock_gettime(int clock, KernelTime *now);
int kernel_nanosleep(const KernelTime *span);

// The local date and time of `seconds` since 1970, from the zone of the system. That is the zone file of
// /etc/localtime, or the time of the meridian of Greenwich where it has none. The fields go into `calendar` as
// PlatformCalendar holds them. 0, or -1
int kernel_local_time(embed_i64 seconds, unsigned int calendar[6]);

// ---- processes ----
#if defined(__linux__)
#define KERNEL_WNOHANG 1
#define KERNEL_WUNTRACED 2
#define KERNEL_WEXITED 4
#define KERNEL_WNOWAIT 0x01000000
#define KERNEL_P_PID 1
#elif defined(__APPLE__)
#define KERNEL_WNOHANG 1
#define KERNEL_WUNTRACED 2
#define KERNEL_WEXITED 4
#define KERNEL_WNOWAIT 0x20
#define KERNEL_P_PID 1
#endif
#define KERNEL_WIFEXITED(status_) (((status_) & 0x7F) == 0)
#define KERNEL_WEXITSTATUS(status_) (((status_) >> 8) & 0xFF)
#define KERNEL_WIFSIGNALED(status_) ((((status_) & 0x7F) != 0) && (((status_) & 0x7F) != 0x7F))
#define KERNEL_WTERMSIG(status_) ((status_) & 0x7F)

kernel_pid kernel_getpid(void);
unsigned int kernel_getuid(void);
int kernel_kill(kernel_pid process, int signal);
__attribute__((noreturn)) void kernel_exit(int code);
kernel_pid kernel_fork(void);
int kernel_execve(const char *path, char *const words[], char *const environment[]);

// The program `file` run in place of this process with `words`, found along the folders of PATH where `file` names no
// folder, as execvp finds it. It answers only where it failed
int kernel_execvp(const char *file, char *const words[]);

// The same, with `environment` in place of the environment of this process. PATH comes from this process all the same
int kernel_execvpe(const char *file, char *const words[], char *const environment[]);

kernel_pid kernel_waitpid(kernel_pid process, int *status, int options);

// The record of a child that waitid fills: the number of the child that ended, its user, and its code or its signal
typedef struct
{
    int si_signo;
    int si_errno;
    int si_code;
#if defined(__linux__)
    int si_spare;
#endif
    kernel_pid si_pid;
    kernel_id si_uid;
    int si_status;
    unsigned char rest[100];
} KernelChild;

// the end of a child of `which` and `id` waited for with `options`, its record in `child`: 0, or -1
int kernel_waitid(int which, kernel_id id, KernelChild *child, int options);
int kernel_setpgid(kernel_pid process, kernel_pid group);
kernel_pid kernel_setsid(void);
int kernel_getpriority(int which, unsigned int who);
int kernel_setpriority(int which, unsigned int who, int priority);
#define KERNEL_PRIO_PROCESS 0

// the count of the processors that the process may run on, 1 at the fewest
unsigned int kernel_processors(void);

// the name of the machine into `name` of `capacity` bytes, terminated: 0, or -1
int kernel_gethostname(char *name, embed_word capacity);

// ---- the environment ----

// the environment that the process started with, which the entry of each system gives once, before program_main
void kernel_environment_started(char **environment);

// The environment of the process, each "name=value", EMBED_NULL after the last [BORROWS]. The platform keeps it, and a
// set changes it for this process and for the programs that it starts from then on
char **kernel_environment(void);

// the value of `name` in the environment, or EMBED_NULL where it has none [BORROWS]
const char *kernel_getenv(const char *name);

// `name` set to `value` in the environment, in place of any value that it had: 0, or -1
int kernel_setenv(const char *name, const char *value);

// ---- signals ----
#define KERNEL_SIGHUP 1
#define KERNEL_SIGINT 2
#define KERNEL_SIGQUIT 3
#define KERNEL_SIGILL 4
#define KERNEL_SIGTRAP 5
#define KERNEL_SIGABRT 6
#define KERNEL_SIGFPE 8
#define KERNEL_SIGKILL 9
#define KERNEL_SIGSEGV 11
#if defined(__linux__)
#define KERNEL_SIGBUS 7
#elif defined(__APPLE__)
#define KERNEL_SIGBUS 10
#endif
#define KERNEL_SIGALRM 14
#define KERNEL_SIGTERM 15
#if defined(__linux__)
#define KERNEL_SIGCHLD 17
#define KERNEL_SIGCONT 18
#define KERNEL_SIGSTOP 19
#define KERNEL_SIGPIPE 13
#define KERNEL_SIGWINCH 28
#elif defined(__APPLE__)
#define KERNEL_SIGCHLD 20
#define KERNEL_SIGCONT 19
#define KERNEL_SIGSTOP 17
#define KERNEL_SIGPIPE 13
#define KERNEL_SIGWINCH 28
#endif

// the handler of a signal, or one of the two marks: the default of the system, and the signal ignored
typedef void (*KernelHandler)(int number);
#define KERNEL_SIG_DFL ((KernelHandler)0)
#define KERNEL_SIG_IGN ((KernelHandler)1)

// the signal `number` heard by `handler` from now on, with each call that it breaks run again: the handler before it
KernelHandler kernel_signal(int number, KernelHandler handler);

// ---- sockets ----
#define KERNEL_AF_UNSPEC 0
#define KERNEL_AF_UNIX 1
#define KERNEL_AF_INET 2
#define KERNEL_SOCK_STREAM 1
#define KERNEL_SOCK_DGRAM 2
#define KERNEL_IPPROTO_TCP 6
#define KERNEL_IPPROTO_UDP 17
#define KERNEL_TCP_NODELAY 1
#define KERNEL_SHUT_RD 0
#define KERNEL_SHUT_WR 1
#define KERNEL_SHUT_RDWR 2
#define KERNEL_INADDR_LOOPBACK 0x7F000001U
#if defined(__linux__)
#define KERNEL_AF_INET6 10
#define KERNEL_AF_PACKET 17
#define KERNEL_SOL_SOCKET 1
#define KERNEL_SO_REUSEADDR 2
#define KERNEL_SO_ERROR 4
#define KERNEL_SO_SNDBUF 7
#define KERNEL_SO_KEEPALIVE 9
#define KERNEL_SO_PEERCRED 17
#define KERNEL_SO_RCVTIMEO 20
#define KERNEL_SO_SNDTIMEO 21
#define KERNEL_SCM_RIGHTS 1
#define KERNEL_MSG_NOSIGNAL 0x4000
#define KERNEL_MSG_CMSG_CLOEXEC 0x40000000
#define KERNEL_SOCK_CLOEXEC 02000000
#define KERNEL_SOCK_NONBLOCK 04000
#elif defined(__APPLE__)
#define KERNEL_AF_INET6 30
#define KERNEL_SOL_SOCKET 0xFFFF
#define KERNEL_SO_REUSEADDR 0x0004
#define KERNEL_SO_KEEPALIVE 0x0008
#define KERNEL_SO_SNDBUF 0x1001
#define KERNEL_SO_ERROR 0x1007
#define KERNEL_SO_RCVTIMEO 0x1006
#define KERNEL_SO_SNDTIMEO 0x1005
#define KERNEL_SO_NOSIGPIPE 0x1022
#define KERNEL_SCM_RIGHTS 1
#define KERNEL_MSG_NOSIGNAL 0
#endif

// the address of a socket of the internet, in the order of the bytes of the network, as sockaddr_in lays it
typedef struct
{
#if defined(__APPLE__)
    unsigned char sin_len;
    unsigned char sin_family;
#else
    unsigned short sin_family;
#endif
    unsigned short sin_port;
    struct
    {
        embed_u32 s_addr;
    } sin_addr;
    unsigned char sin_zero[8];
} KernelAddressIp;

// the address of a socket of IPv6, its port and its 16 bytes in the order of the network, as sockaddr_in6 lays it
typedef struct
{
#if defined(__APPLE__)
    unsigned char sin6_len;
    unsigned char sin6_family;
#else
    unsigned short sin6_family;
#endif
    unsigned short sin6_port;
    embed_u32 sin6_flowinfo;
    unsigned char sin6_addr[16];
    embed_u32 sin6_scope_id;
} KernelAddressIp6;

// the address of a local socket, its path terminated, as sockaddr_un lays it
typedef struct
{
#if defined(__APPLE__)
    unsigned char sun_len;
    unsigned char sun_family;
    char sun_path[104];
#else
    unsigned short sun_family;
    char sun_path[108];
#endif
} KernelAddressLocal;

// the bytes of any address of a socket
typedef struct
{
    unsigned char bytes[128];
} KernelAddressAny;

// the time of a wait of a socket, in seconds and microseconds, as timeval lays it
typedef struct
{
    kernel_time tv_sec;
    long tv_usec;
} KernelSpan;

// one piece of the bytes of a message, as iovec lays it
typedef struct
{
    void *bytes;
    embed_word count;
} KernelPiece;

// the credentials of the process at the other end of a local socket, as ucred lays them on Linux
typedef struct
{
    kernel_pid pid;
    kernel_id uid;
    kernel_id gid;
} KernelCredentials;

// a number of 16 or 32 bits in the order of the network, which the hosts of the tree hold in the other order
static inline unsigned short kernel_htons(unsigned short value)
{
    return (unsigned short)((value << 8u) | (value >> 8u));
}
static inline embed_u32 kernel_htonl(embed_u32 value)
{
    return __builtin_bswap32(value);
}
#define kernel_ntohs kernel_htons
#define kernel_ntohl kernel_htonl

int kernel_socket(int family, int kind, int protocol);
// two sockets joined to each other into `ends`: 0, or -1. A child process takes one end and passes a descriptor back
// over it (kernel_send_descriptors), as fusermount3 hands back the descriptor of a mount of FUSE
int kernel_socketpair(int family, int kind, int protocol, int ends[2]);
int kernel_bind(int socket, const void *address, kernel_socklen length);
int kernel_listen(int socket, int backlog);

// the longest backlog of a listen that the kernel keeps
#if defined(__linux__)
#define KERNEL_SOMAXCONN 4096
#elif defined(__APPLE__)
#define KERNEL_SOMAXCONN 128
#endif
int kernel_accept(int socket, void *address, kernel_socklen *length);
int kernel_connect(int socket, const void *address, kernel_socklen length);
kernel_ssize kernel_send(int socket, const void *bytes, embed_word count, int flags);
kernel_ssize kernel_recv(int socket, void *bytes, embed_word count, int flags);
int kernel_shutdown(int socket, int how);
int kernel_setsockopt(int socket, int level, int name, const void *value, kernel_socklen length);
int kernel_getsockopt(int socket, int level, int name, void *value, kernel_socklen *length);
int kernel_getsockname(int socket, void *address, kernel_socklen *length);

// `count` bytes of `bytes` sent on `socket` with the descriptors of `descriptors` beside them, as sendmsg sends them
// with the rights of SCM_RIGHTS. The bytes sent, or -1
kernel_ssize kernel_send_descriptors(int socket, const void *bytes, embed_word count, const int *descriptors,
                                     unsigned int descriptor_count, int flags);

// At max `count` bytes of `socket` read into `bytes`. At max `capacity` descriptors that came with them go into
// `descriptors`, each marked to close as a program starts, their count in `*received`. The bytes read, or -1
kernel_ssize kernel_receive_descriptors(int socket, void *bytes, embed_word count, int *descriptors,
                                        unsigned int capacity, unsigned int *received);

// The 4 bytes of the address of the internet of `host`, a name or a dotted address, into `address`. They go in the
// order of the network, from /etc/hosts or the servers of names of /etc/resolv.conf: 0, or -1
int kernel_address_found(const char *host, embed_u32 *address);

// The address of `host` at `port` into `address`, as a connect of a stream of the internet takes it. 0, or -1 where
// the resolver finds no address for the host
int kernel_host_address(const char *host, unsigned int port, KernelAddressIp *address);

// ---- waits ----
#define KERNEL_POLLIN 0x001
#define KERNEL_POLLPRI 0x002
#define KERNEL_POLLOUT 0x004
#define KERNEL_POLLERR 0x008
#define KERNEL_POLLHUP 0x010
#define KERNEL_POLLNVAL 0x020

// one descriptor of a wait, as pollfd lays it
typedef struct
{
    int fd;
    short events;
    short revents;
} KernelWait;

int kernel_poll(KernelWait *waits, unsigned int count, int milliseconds);

#if defined(__linux__)
#define KERNEL_EFD_CLOEXEC 02000000
#define KERNEL_EFD_NONBLOCK 04000
#define KERNEL_IN_NONBLOCK 04000
#define KERNEL_IN_CLOEXEC 02000000
#define KERNEL_IN_MODIFY 0x00000002U
#define KERNEL_IN_ATTRIB 0x00000004U
#define KERNEL_IN_CLOSE_WRITE 0x00000008U
#define KERNEL_IN_MOVED_FROM 0x00000040U
#define KERNEL_IN_MOVED_TO 0x00000080U
#define KERNEL_IN_CREATE 0x00000100U
#define KERNEL_IN_DELETE 0x00000200U
#define KERNEL_IN_Q_OVERFLOW 0x00004000U
#define KERNEL_IN_IGNORED 0x00008000U
#define KERNEL_IN_ONLYDIR 0x01000000U
#define KERNEL_IN_DONT_FOLLOW 0x02000000U
#define KERNEL_IN_ISDIR 0x40000000U

// one event of inotify, its name of `len` bytes after its head, as inotify_event lays it
typedef struct
{
    int wd;
    embed_u32 events;
    embed_u32 cookie;
    embed_u32 len;
    char name[];
} KernelNotice;

int kernel_eventfd(unsigned int initial, int flags);
int kernel_inotify_init1(int flags);
int kernel_inotify_add_watch(int descriptor, const char *path, embed_u32 events);
int kernel_inotify_rm_watch(int descriptor, int watch);
int kernel_memfd_create(const char *name, unsigned int flags);
#endif

// ---- terminals ----

// the size of a terminal, as winsize lays it
typedef struct
{
    unsigned short rows;
    unsigned short columns;
    unsigned short width;
    unsigned short height;
} KernelWindow;

// A pseudo-terminal opened: the descriptor of the end that controls it in `*control`, and the path of its other end in
// `name`. 0, or -1
int kernel_openpty(int *control, int *terminal, const KernelWindow *size);

// the terminal `terminal` made the terminal that controls this process, in a session of its own, and its input, its
// output and its errors: 0, or -1
int kernel_login_tty(int terminal);

// the size of the terminal of `descriptor` set: 0, or -1
int kernel_window_set(int descriptor, const KernelWindow *size);

// the bytes that wait for a read in `descriptor` into `count`: 0, or -1
int kernel_bytes_ready(int descriptor, int *count);

// ---- threads ----

// A word that threads wait on and wake each other through, as a futex of Linux or the wait on an address of macOS
int kernel_word_wait(volatile embed_u32 *word, embed_u32 expected, long long nanoseconds);
void kernel_word_wake(volatile embed_u32 *word, unsigned int count);

// A thread started on `run` with `context`, with a stack of `stack_bytes` and thread storage of its own: its handle in
// `*thread`. A thread started `detached` gives back its stack and its storage as it ends, and no call waits for it.
// 0, or -1
typedef struct KernelThread KernelThread;
int kernel_thread_started(KernelThread **thread, void (*run)(void *context), void *context, embed_word stack_bytes,
                          int detached);

// the end of a thread that started joined waited for, and its stack and its storage given back
void kernel_thread_joined(KernelThread *thread);

// the number that the kernel gives the thread that calls
long kernel_thread_id(void);

#if defined(__linux__)
// the policy of the scheduler of Linux for a thread that runs only where no other asks to
#define KERNEL_SCHED_IDLE 5

// the policy `policy` with no priority set for the thread `thread`, or for the caller where it is 0: 0, or -1
int kernel_sched_policy(long thread, int policy);

// the processors of the bits of `affinity`, the first 64, set as those that the process that calls runs on: 0, or -1
int kernel_affinity_set(embed_u64 affinity);

// the mask of the first 64 processors that the process can run on, in `*affinity`: 0, or -1
int kernel_affinity_read(embed_u64 *affinity);
#endif

void kernel_yield(void);

// ---- the module ----

// The path of the file of the image that holds `address`, into `path` of `capacity` bytes where `path` is not
// EMBED_NULL. The address that the image maps its first byte to goes into `*base` where `base` is not EMBED_NULL. The
// length of the path, or 1 for a call with no path, or 0 where no image holds the address
embed_word kernel_module_path(const void *address, char *path, embed_word capacity, embed_u64 *base);

// The path of the program that this process runs, into `path` of `capacity` bytes, terminated. Its length, or 0 where
// the system gives none or the path does not fit
embed_word kernel_program_path(char *path, embed_word capacity);

// the bytes of a page of the memory of the process
embed_word kernel_page_bytes(void);

// The bits of the features of the processor that the kernel gives the process, 0 where it gives none. On AArch64 the
// bit of SVE is KERNEL_HARDWARE_SVE
unsigned long kernel_hardware_caps(void);
#define KERNEL_HARDWARE_SVE (1UL << 22u)

// ---- the stack ----

// At max `capacity` addresses of return of the frames of the thread that calls, through the pointers of the frames.
// The frame of the caller comes first. The answer is their count
unsigned int kernel_frames_read(void **addresses, unsigned int capacity);

EMBED_END_DECLS

#endif

#endif
