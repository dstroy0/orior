// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_process_calls.c: the calls of posix_kernel.h on Linux for processes, signals and threads, each through the
// instruction of the system call. A thread is a clone of the process that shares its memory. It has a stack and
// thread storage of its own, and its end wakes the futex of its number
#if defined(__linux__)

#include "../posix_kernel.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "linux_kernel.h"
#include "linux_runtime.h"
#include "memoria_operor/memoria_operor.h"

// ---- processes ----

kernel_pid kernel_getpid(void)
{
    // Explicit cast narrows the number of the process, which the kernel bounds below 2^22
    return (kernel_pid)linux_call0(LINUX_CALL_GETPID);
}

unsigned int kernel_getuid(void)
{
    // Explicit cast narrows the number of the user, which is 32 bits
    return (unsigned int)linux_call0(LINUX_CALL_GETUID);
}

int kernel_kill(kernel_pid process, int signal)
{
    // Explicit cast narrows an answer of -1 or 0
    return (int)linux_answered(linux_call2(LINUX_CALL_KILL, (long)process, (long)signal));
}

void kernel_exit(int code)
{
    (void)linux_call1(LINUX_CALL_EXIT_GROUP, (long)code);
    for (;;)
    {
        // the call ends the process or the thread and never returns, and this loop tells the compiler so
    }
}

kernel_pid kernel_fork(void)
{
    // a clone with no shared state and the signal of a child's end, as fork makes one. The child's thread storage is a
    // copy of the parent's in the copy of its memory
    const long answer = linux_call5(LINUX_CALL_CLONE, (long)KERNEL_SIGCHLD, 0L, 0L, 0L, 0L);
    // Explicit cast narrows the number of the child, or -1, or 0 in the child
    return (kernel_pid)linux_answered(answer);
}

int kernel_execve(const char *path, char *const words[], char *const environment[])
{
    // Explicit cast narrows an answer of -1, as the call answers only where it failed
    return (int)linux_answered(linux_call3(LINUX_CALL_EXECVE, (long)path, (long)words, (long)environment));
}

kernel_pid kernel_waitpid(kernel_pid process, int *status, int options)
{
    long answer = -KERNEL_EINTR;
    while (answer == -KERNEL_EINTR)
    {
        answer = linux_call4(LINUX_CALL_WAIT4, (long)process, (long)status, (long)options, 0L);
    }
    // the kernel writes the status where a child ended, and not where none did
    linux_written((answer > 0L) ? answer : -1L, status, EMBED_SIZEOF(*status));
    // Explicit cast narrows the number of the child that ended, or 0, or -1
    return (kernel_pid)linux_answered(answer);
}

int kernel_waitid(int which, kernel_id id, KernelChild *child, int options)
{
    // the use of the resources of the child, the fifth word, is none
    const long answer = linux_call5(LINUX_CALL_WAITID, (long)which, (long)id, (long)child, (long)options, 0L);
    linux_written(answer, child, EMBED_SIZEOF(*child));
    // Explicit cast narrows an answer of -1 or 0
    return (int)linux_answered(answer);
}

int kernel_setpgid(kernel_pid process, kernel_pid group)
{
    // Explicit cast narrows an answer of -1 or 0
    return (int)linux_answered(linux_call2(LINUX_CALL_SETPGID, (long)process, (long)group));
}

kernel_pid kernel_setsid(void)
{
    // Explicit cast narrows the number of the session, or -1
    return (kernel_pid)linux_answered(linux_call0(LINUX_CALL_SETSID));
}

int kernel_getpriority(int which, unsigned int who)
{
    // The kernel gives 20 less the level of priority, from 1 to 40, and never fails for its own process. Explicit
    // cast narrows the answer of 1 to 40
    const long answer = linux_answered(linux_call2(LINUX_CALL_GETPRIORITY, (long)which, (long)who));
    return (answer < 0L) ? -1 : (int)(20L - answer);
}

int kernel_setpriority(int which, unsigned int who, int priority)
{
    // Explicit cast narrows an answer of -1 or 0
    return (int)linux_answered(linux_call3(LINUX_CALL_SETPRIORITY, (long)which, (long)who, (long)priority));
}

// The set bits of `word`, each pair, nibble and byte added in place. A program with no C library has no libgcc, and
// __builtin_popcountll calls libgcc where the processor has no popcnt instruction
static unsigned int linux_bits_set(embed_u64 word)
{
    const embed_u64 pairs = word - ((word >> 1u) & 0x5555555555555555ULL);
    const embed_u64 nibbles = (pairs & 0x3333333333333333ULL) + ((pairs >> 2u) & 0x3333333333333333ULL);
    const embed_u64 bytes = (nibbles + (nibbles >> 4u)) & 0x0F0F0F0F0F0F0F0FULL;
    // Explicit cast narrows a count of 64 at max
    return (unsigned int)((bytes * 0x0101010101010101ULL) >> 56u);
}

unsigned int kernel_processors(void)
{
    // the processors of the mask of the process, a bit for each, which 1024 bits hold on any machine of the tree
    embed_u64 affinity[16];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = affinity, .bytes = EMBED_SIZEOF(affinity), .val = 0);
    const long bytes = linux_call3(LINUX_CALL_SCHED_GETAFFINITY, 0L, (long)EMBED_SIZEOF(affinity), (long)affinity);
    unsigned int count = 0u;
    // each word of the mask that the kernel wrote, its set bits counted
    for (long word = 0L; (word * 8L) < bytes; word += 1L)
    {
        count += linux_bits_set(affinity[word]);
    }
    return (count > 0u) ? count : 1u;
}

// the names of the system as uname gives them: six fields of 65 bytes each, the name of the node the second
typedef struct
{
    char field[6][65];
} LinuxNames;

int kernel_gethostname(char *name, embed_word capacity)
{
    LinuxNames names;
    const long answer = linux_call1(LINUX_CALL_UNAME, (long)&names);
    linux_written(answer, &names, EMBED_SIZEOF(names));
    if (linux_answered(answer) < 0L)
    {
        return -1;
    }
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = names.field[1], .cap = 64u);
    if (length >= capacity)
    {
        return (int)linux_answered(-KERNEL_ENAMETOOLONG);
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = names.field[1], .bytes = length);
    name[length] = '\0';
    return 0;
}

// ---- signals ----

// The action of a signal as the kernel lays it: the handler, the flags and the restorer. The return from the handler
// runs the restorer. Last is the mask of the signals that the action blocks
typedef struct
{
    KernelHandler handler;
    unsigned long flags;
    void (*restorer)(void);
    embed_u64 blocked;
} LinuxAction;

// the flags of an action: each call that the signal breaks runs again, and the action names its restorer
#define LINUX_SA_RESTART 0x10000000UL
#define LINUX_SA_RESTORER 0x04000000UL

// The return from a handler of a signal on x86-64. It is the call of the kernel that puts back the state of the thread
// from before the signal. The kernel finds it as the address of return of the handler. It is assembly at file scope,
// with no frame, as a compiler can give a C function a prologue. AArch64 takes the return from the page of the kernel.
//
// The symbol is global and hidden. LTO can put this assembly in one partition and kernel_signal in another, and the
// link joins two partitions only through a global symbol
#if defined(__x86_64__)
__asm__(".text\n"
        ".globl linux_signal_returned\n"
        ".hidden linux_signal_returned\n"
        ".type linux_signal_returned, @function\n"
        "linux_signal_returned:\n"
        "    movq $15, %rax\n"
        "    syscall\n"
        ".size linux_signal_returned, . - linux_signal_returned\n");
void linux_signal_returned(void);
#endif

KernelHandler kernel_signal(int number, KernelHandler handler)
{
    LinuxAction asked;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &asked, .bytes = EMBED_SIZEOF(asked), .val = 0);
    asked.handler = handler;
#if defined(__x86_64__)
    asked.flags = LINUX_SA_RESTART | LINUX_SA_RESTORER;
    asked.restorer = linux_signal_returned;
#else
    // AArch64 takes the return of the handler from the page of the kernel, which needs no restorer
    asked.flags = LINUX_SA_RESTART;
#endif
    LinuxAction before;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &before, .bytes = EMBED_SIZEOF(before), .val = 0);
    // the mask of the signals is 8 bytes to the kernel
    const long answer = linux_call4(LINUX_CALL_RT_SIGACTION, (long)number, (long)&asked, (long)&before, 8L);
    return (linux_answered(answer) < 0L) ? KERNEL_SIG_DFL : before.handler;
}

// ---- threads ----

// The flags of the clone of a thread. It shares the memory, the files, the folder and the handlers of the process. It
// shares its group of threads and its semaphores too. It takes the storage that the call gives, and it clears and
// wakes its number as it ends
#define LINUX_CLONE_THREAD_FLAGS 0x003D0F00L

// The futex of a word of this process alone: the wait while it holds its value, and the wake
#define LINUX_FUTEX_WAIT_PRIVATE 128L
#define LINUX_FUTEX_WAKE_PRIVATE 129L
// The wait on the number of a thread, which the kernel clears as the thread ends. The kernel's wake of it is a shared
// futex wake, and a private wait on the same word is another futex that it never wakes
#define LINUX_FUTEX_WAIT_SHARED 0L

struct KernelThread
{
    volatile embed_u32 number;   // The number of the thread while it runs, and 0 once it ended.
    void (*run)(void *context);  // What it runs.
    void *context;               // Its context [BORROWS].
    void *area;                  // The pages of its stack, its storage and this record.
    embed_word area_bytes;       // Their bytes.
    volatile embed_u32 detached; // 1 where the thread gives back its pages as it ends.
};

// the pages of a thread given back, from the thread that waited for it
static void linux_thread_pages_released(KernelThread *thread)
{
    (void)linux_call2(LINUX_CALL_MUNMAP, (long)thread->area, (long)thread->area_bytes);
}

// The first call of a new thread, on its own stack: its work, then its end. A detached thread gives back its pages on
// a stack of the kernel's call, as the instruction of the end touches no stack after it
__attribute__((noreturn, used)) static void linux_thread_began(KernelThread *thread)
{
    thread->run(thread->context);
    if (thread->detached != 0u)
    {
        const long area = (long)thread->area;
        const long bytes = (long)thread->area_bytes;
#if defined(__x86_64__)
        __asm__ volatile("movq %0, %%rdi\n"
                         "movq %1, %%rsi\n"
                         "movq $11, %%rax\n"
                         "syscall\n"
                         "xorq %%rdi, %%rdi\n"
                         "movq $60, %%rax\n"
                         "syscall\n"
                         :
                         : "r"(area), "r"(bytes)
                         : "rdi", "rsi", "rax", "rcx", "r11", "memory");
#else
        __asm__ volatile("mov x0, %0\n"
                         "mov x1, %1\n"
                         "mov x8, #215\n"
                         "svc 0\n"
                         "mov x0, #0\n"
                         "mov x8, #93\n"
                         "svc 0\n"
                         :
                         : "r"(area), "r"(bytes)
                         : "x0", "x1", "x8", "memory");
#endif
    }
    (void)linux_call1(LINUX_CALL_EXIT, 0L);
    for (;;)
    {
        // the call ends the process or the thread and never returns, and this loop tells the compiler so
    }
}

// The clone of a thread on `stack`, with the storage of `pointer`, the first call of the new thread on its stack. The
// parent gets the number of the thread, and the child runs linux_thread_began with the record from its stack
#if defined(__x86_64__)
static long linux_thread_cloned(KernelThread *thread, void *stack, void *pointer)
{
    long answer;
    register long word_child __asm__("r10") = (long)&thread->number;
    register long word_storage __asm__("r8") = (long)pointer;
    // The first call goes through a register the clone leaves alone, which the child inherits. An operand, and not
    // the function's name in the text, is a reference the compiler sees, and so link-time optimization keeps it
    register void (*word_began)(KernelThread *) __asm__("r9") = &linux_thread_began;
    __asm__ volatile("syscall\n"
                     "testq %%rax, %%rax\n"
                     "jnz 1f\n"
                     "xorl %%ebp, %%ebp\n"
                     "popq %%rdi\n"
                     "andq $-16, %%rsp\n"
                     "call *%%r9\n"
                     "1:\n"
                     : "=a"(answer)
                     : "a"((long)LINUX_CALL_CLONE), "D"(LINUX_CLONE_THREAD_FLAGS), "S"(stack),
                       "d"((long)&thread->number), "r"(word_child), "r"(word_storage), "r"(word_began)
                     : "rcx", "r11", "memory");
    return answer;
}
#else
static long linux_thread_cloned(KernelThread *thread, void *stack, void *pointer)
{
    register long word_flags __asm__("x0") = LINUX_CLONE_THREAD_FLAGS;
    register long word_stack __asm__("x1") = (long)stack;
    register long word_parent __asm__("x2") = (long)&thread->number;
    register long word_storage __asm__("x3") = (long)pointer;
    register long word_child __asm__("x4") = (long)&thread->number;
    register long word_number __asm__("x8") = (long)LINUX_CALL_CLONE;
    // The first call goes through a register the clone leaves alone, which the child inherits. An operand, and not
    // the function's name in the text, is a reference the compiler sees, and so link-time optimization keeps it
    register void (*word_began)(KernelThread *) __asm__("x5") = &linux_thread_began;
    __asm__ volatile("svc 0\n"
                     "cbnz x0, 1f\n"
                     "mov x29, #0\n"
                     "ldr x0, [sp]\n"
                     "blr x5\n"
                     "1:\n"
                     : "+r"(word_flags)
                     : "r"(word_stack), "r"(word_parent), "r"(word_storage), "r"(word_child), "r"(word_number),
                       "r"(word_began)
                     : "memory");
    return word_flags;
}
#endif

int kernel_thread_started(KernelThread **thread, void (*run)(void *context), void *context, embed_word stack_bytes,
                          int detached)
{
    // the pages of the thread: its stack, then its storage, then its record, each from a page boundary or an alignment
    const embed_word page = kernel_page_bytes();
    const embed_word stack = (stack_bytes + page - 1u) & ~(page - 1u);
    const embed_word storage = linux_storage_bytes();
    const embed_word bytes = stack + storage + EMBED_SIZEOF(KernelThread) + 64u;
    void *const area = kernel_mmap(EMBED_NULL, bytes, KERNEL_PROT_READ | KERNEL_PROT_WRITE,
                                   KERNEL_MAP_PRIVATE | KERNEL_MAP_ANONYMOUS, -1, 0);
    if (area == KERNEL_MAP_FAILED)
    {
        return -1;
    }
    // Explicit casts step through the pages as bytes, and place the record past the storage at its alignment
    unsigned char *const base = (unsigned char *)area;
    KernelThread *const record =
        (KernelThread *)(((embed_address)(base + stack + storage) + 63u) & ~(embed_address)63u);
    record->run = run;
    record->context = context;
    record->area = area;
    record->area_bytes = bytes;
    // Explicit cast takes the mark of the caller as the word that the end of the thread reads
    record->detached = (detached != 0) ? 1u : 0u;
    void *const pointer = linux_storage_laid(base + stack);
    // the top of the stack holds the record, which the new thread takes first
    void **const top = (void **)(base + stack - 16u);
    top[0] = record;
    top[1] = EMBED_NULL;
    const long answer = linux_thread_cloned(record, top, pointer);
    if (linux_answered(answer) < 0L)
    {
        (void)kernel_munmap(area, bytes);
        return -1;
    }
    *thread = record;
    return 0;
}

void kernel_thread_joined(KernelThread *thread)
{
    // the number of the thread stays until it ends, and the kernel clears it and wakes the futex then
    for (;;)
    {
        const embed_u32 number = thread->number;
        if (number == 0u)
        {
            break;
        }
        (void)linux_call4(LINUX_CALL_FUTEX, (long)&thread->number, LINUX_FUTEX_WAIT_SHARED, (long)number, 0L);
    }
    linux_thread_pages_released(thread);
}

long kernel_thread_id(void)
{
    return linux_call0(LINUX_CALL_GETTID);
}

int kernel_sched_policy(long thread, int policy)
{
    // the parameters of the policy: no priority, which the idle policy takes
    const int none = 0;
    // Explicit cast narrows an answer of -1 or 0
    return (int)linux_answered(linux_call3(LINUX_CALL_SCHED_SETSCHEDULER, thread, (long)policy, (long)&none));
}

int kernel_affinity_set(embed_u64 affinity)
{
    // the mask in one word of 64 bits, the size of the set that the kernel reads
    const embed_u64 set = affinity;
    // Explicit cast narrows an answer of -1 or 0
    return (int)linux_answered(linux_call3(LINUX_CALL_SCHED_SETAFFINITY, 0L, (long)EMBED_SIZEOF(set), (long)&set));
}

int kernel_affinity_read(embed_u64 *affinity)
{
    // The kernel writes the set at the length that it keeps, and a set of 1024 bits holds any set of the kernel. The
    // first word holds the first 64 processors
    embed_u64 set[16] = {0u};
    const long answer = linux_call3(LINUX_CALL_SCHED_GETAFFINITY, 0L, (long)EMBED_SIZEOF(set), (long)set);
    *affinity = set[0];
    return (answer < 0L) ? (int)linux_answered(answer) : 0;
}

void kernel_yield(void)
{
    (void)linux_call0(LINUX_CALL_SCHED_YIELD);
}

int kernel_word_wait(volatile embed_u32 *word, embed_u32 expected, long long nanoseconds)
{
    KernelTime span = {nanoseconds / 1000000000LL, (long)(nanoseconds % 1000000000LL)};
    const long answer = linux_call4(LINUX_CALL_FUTEX, (long)word, LINUX_FUTEX_WAIT_PRIVATE, (long)expected,
                                    (nanoseconds < 0LL) ? 0L : (long)&span);
    // Explicit cast narrows an answer of -1 or 0
    return (int)linux_answered(answer);
}

void kernel_word_wake(volatile embed_u32 *word, unsigned int count)
{
    (void)linux_call3(LINUX_CALL_FUTEX, (long)word, LINUX_FUTEX_WAKE_PRIVATE, (long)count);
}

#endif
