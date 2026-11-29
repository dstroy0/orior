// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_runtime.c: what a program of MSVC takes from the image and from the compiler, with no C runtime linked. It
// holds the directory of thread storage, the bounds of the initializers of C++ and the hooks of C++. It holds the mark
// of floating point and the entry of a library too. The probe of the stack and the calls of memory come from
// windows_runtime.asm for MSVC, and from the block of assembly here for clang
#if defined(_WIN32)

#define NOMINMAX
#include "../platform_internal.h"

#include <windows.h>

#if defined(__clang__)
// The probe of the stack and the four calls of memory for clang, as windows_runtime.asm holds them for MSVC. A block of
// assembly at the top level goes to the object as it is, and an optimization of the whole program keeps it whole
__asm__(".text\n"
        ".globl __chkstk\n"
        "__chkstk:\n"
        "    subq $16, %rsp\n"
        "    movq %r10, (%rsp)\n"
        "    movq %r11, 8(%rsp)\n"
        "    xorq %r11, %r11\n"
        "    leaq 24(%rsp), %r10\n"
        "    subq %rax, %r10\n"
        "    cmovbq %r11, %r10\n"
        "    movq %gs:16, %r11\n"
        "    cmpq %r11, %r10\n"
        "    jae 2f\n"
        "    andw $0xF000, %r10w\n"
        "1:\n"
        "    leaq -4096(%r11), %r11\n"
        "    movb $0, (%r11)\n"
        "    cmpq %r11, %r10\n"
        "    jne 1b\n"
        "2:\n"
        "    movq (%rsp), %r10\n"
        "    movq 8(%rsp), %r11\n"
        "    addq $16, %rsp\n"
        "    retq\n"
        ".globl memset\n"
        "memset:\n"
        "    movq %rdi, %r9\n"
        "    movq %rcx, %r11\n"
        "    movq %rcx, %rdi\n"
        "    movl %edx, %eax\n"
        "    movq %r8, %rcx\n"
        "    rep stosb\n"
        "    movq %r9, %rdi\n"
        "    movq %r11, %rax\n"
        "    retq\n"
        ".globl memcpy\n"
        "memcpy:\n"
        "    movq %rdi, %r9\n"
        "    movq %rsi, %r10\n"
        "    movq %rcx, %rax\n"
        "    movq %rcx, %rdi\n"
        "    movq %rdx, %rsi\n"
        "    movq %r8, %rcx\n"
        "    rep movsb\n"
        "    movq %r9, %rdi\n"
        "    movq %r10, %rsi\n"
        "    retq\n"
        ".globl memmove\n"
        "memmove:\n"
        "    movq %rdi, %r9\n"
        "    movq %rsi, %r10\n"
        "    movq %rcx, %rax\n"
        "    movq %rcx, %rdi\n"
        "    movq %rdx, %rsi\n"
        "    movq %r8, %rcx\n"
        "    cmpq %rsi, %rdi\n"
        "    jbe 3f\n"
        "    leaq (%rsi,%r8), %r11\n"
        "    cmpq %r11, %rdi\n"
        "    jae 3f\n"
        "    leaq -1(%rsi,%r8), %rsi\n"
        "    leaq -1(%rdi,%r8), %rdi\n"
        "    std\n"
        "    rep movsb\n"
        "    cld\n"
        "    jmp 4f\n"
        "3:\n"
        "    rep movsb\n"
        "4:\n"
        "    movq %r9, %rdi\n"
        "    movq %r10, %rsi\n"
        "    retq\n"
        ".globl memcmp\n"
        "memcmp:\n"
        "    movq %rdi, %r9\n"
        "    movq %rsi, %r10\n"
        "    movq %rcx, %rsi\n"
        "    movq %rdx, %rdi\n"
        "    movq %r8, %rcx\n"
        "    xorl %eax, %eax\n"
        "    testq %rcx, %rcx\n"
        "    jz 5f\n"
        "    repe cmpsb\n"
        "    je 5f\n"
        "    movzbl -1(%rsi), %eax\n"
        "    movzbl -1(%rdi), %edx\n"
        "    subl %edx, %eax\n"
        "5:\n"
        "    movq %r9, %rdi\n"
        "    movq %r10, %rsi\n"
        "    retq\n");
#endif

// the mark that the code of a translation unit with floating point links, and that the C runtime defines
int _fltused = 0x9875;

// The directory of thread storage of the image, which the loader reads for each thread. Its template runs from the
// start of the section .tls to its end, and the loader writes the index of the image in _tls_index. The callbacks
// of thread storage run between the two bounds of .CRT$XL, and the image has none
#pragma section(".tls", read, write)
#pragma section(".tls$ZZZ", read, write)
#pragma section(".CRT$XLA", long, read)
#pragma section(".CRT$XLZ", long, read)
#pragma section(".rdata$T", long, read)
unsigned long _tls_index = 0u;
__declspec(allocate(".tls")) char _tls_start = 0;
__declspec(allocate(".tls$ZZZ")) char _tls_end = 0;
__declspec(allocate(".CRT$XLA")) PIMAGE_TLS_CALLBACK __xl_a = NULL;
__declspec(allocate(".CRT$XLZ")) PIMAGE_TLS_CALLBACK __xl_z = NULL;
__declspec(allocate(".rdata$T")) const IMAGE_TLS_DIRECTORY64 _tls_used = {
    (ULONGLONG)&_tls_start, (ULONGLONG)&_tls_end, (ULONGLONG)&_tls_index, (ULONGLONG)(&__xl_a + 1), 0u, 0u};

// The initializers of C++ that run before the entry of the program: each pointer between the two bounds of .CRT$XC.
// The linker sorts them by the names of the parts of the section
typedef void(__cdecl *WindowsInitializer)(void);
#pragma section(".CRT$XCA", long, read)
#pragma section(".CRT$XCZ", long, read)
__declspec(allocate(".CRT$XCA")) const WindowsInitializer windows_initializers_begin = NULL;
__declspec(allocate(".CRT$XCZ")) const WindowsInitializer windows_initializers_end = NULL;

void platform_initializers_run(void)
{
    // each place between the bounds holds an initializer, or NULL where the linker left a gap
    for (const WindowsInitializer *at = &windows_initializers_begin + 1; at < &windows_initializers_end; at += 1)
    {
        if (*at != NULL)
        {
            (*at)();
        }
    }
}

// The hooks of C++ that the compiler names. A call of a function that is pure virtual ends the process at once. A
// destructor of a static object runs as the platform closes. The tree places its objects of C++ in cells of the pool,
// and no code frees one with delete. A delete ends the process with the reason, as the pool owns the cell
int __cdecl _purecall(void)
{
    static const char reason[] = "  FAILED: a function that is pure virtual was called\n";
    platform_terminal_write(1, reason, sizeof(reason) - 1u);
    platform_process_aborted();
    return 0;
}

int __cdecl atexit(void(__cdecl *hook)(void))
{
    return (platform_at_close(hook) != 0) ? 0 : -1;
}

void windows_object_released(void *object, size_t bytes)
{
    (void)object;
    (void)bytes;
    static const char reason[] = "  FAILED: an object of C++ was deleted, and the pool owns its cell\n";
    platform_terminal_write(1, reason, sizeof(reason) - 1u);
    platform_process_aborted();
}

void windows_object_dropped(void *object)
{
    windows_object_released(object, 0u);
}

// the two forms of operator delete, by their names of MSVC, each to its call above where no object defines it
#pragma comment(linker, "/ALTERNATENAME:??3@YAXPEAX_K@Z=windows_object_released")
#pragma comment(linker, "/ALTERNATENAME:??3@YAXPEAX@Z=windows_object_dropped")

// The entry of a library, under the name that the linker takes for a library with no entry named. It runs the
// initializers of the library as the process loads it. The process runs the process stage before its first call into
// the library
BOOL WINAPI _DllMainCRTStartup(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void)instance;
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH)
    {
        platform_initializers_run();
    }
    return TRUE;
}

#endif
