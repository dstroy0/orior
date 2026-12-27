// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_device.h: the memory of a program on the device. One cellblock of MMgr lies over a pool in the memory of the
// device, and each job kernel places it before its first cell. The device calls take and give back cells, as the calls
// of platform.h do on the host. The host calls take and give back a cell for the host. The bytes of a program cross
// the host and the device through the host calls alone.
//
// A cell that the job takes and gives back before it ends goes on the temporary tier. That tier gives an address that
// the threads of a kernel index. A cell that grows, or that the job keeps past a stage, is a movable cell, read and
// written through its handle. The owners are the places of platform_places.h, as on the host.
#ifndef PLATFORM_DEVICE_H
#define PLATFORM_DEVICE_H

#include "embed_compiler_directives.h"
#include "embed_types.h"

// The bytes of the pool of the device where the program declares none. A program that needs more defines
// device_pool_bytes(), as it defines program_pool_bytes for the pool of the host
#ifndef PLATFORM_DEVICE_POOL_BYTES
#define PLATFORM_DEVICE_POOL_BYTES (256ULL << 20u)
#endif

// The bytes of the stack of each device thread that takes a cell. The frame of cellul.find alone takes 1344 on sm_86,
// and the spill of a take goes deeper
#define PLATFORM_DEVICE_STACK_BYTES (64u * 1024u)

// A library that the build marks with PLATFORM_DEVICE_BUILD_DLL gives the process that loads it the call below
#if defined(PLATFORM_DEVICE_BUILD_DLL) && PLATFORM_DEVICE_BUILD_DLL && defined(_WIN32)
#define PLATFORM_DEVICE_EXPORT __declspec(dllexport)
#else
#define PLATFORM_DEVICE_EXPORT
#endif

#ifdef __cplusplus
extern "C"
{
#endif

    // The bytes of the pool of the device that the process declares, before the first job. A process that loads a
    // library calls it, as it calls platform_open for the pool of the host. The process cannot replace the
    // device_pool_bytes of the library. The bytes declared here come before device_pool_bytes. 1, or 0 where the
    // pool already holds its memory and the call changes nothing
    PLATFORM_DEVICE_EXPORT int platform_device_pool_declared(unsigned long long bytes);

    // The host calls of the device. A cell comes from the take and the give of MMgr on the device. The copy engines
    // carry the bytes of a program between the host and the device. The host waits for the mark at the end of each
    // carry.
    //
    // A grid copies the bytes on the device with memor.cpy, or fills them with memor.set. The host waits for each grid
    // on the done word, which the last block of the grid stores. A call that waits returns 0 where the wait passes
    // device_wait_ns(), an hour where the program declares none.

    // A cell of `bytes` from the pool of the device, every byte 0, counted to the owner at `place`. An ephemeral cell
    // is on the temporary tier, and any other cell is on the persistent tier. The address goes in `*cell`. 1, or 0
    // where the pool cannot meet the bytes [RETURNS OWNERSHIP]
    PLATFORM_DEVICE_EXPORT int platform_device_room_taken(unsigned long long bytes, unsigned int place, int ephemeral,
                                                          void **cell);

    // A cell given back to the pool of the device by the owner at `place`. The give runs after every launch before it.
    // Nothing goes back where the cell is EMBED_NULL [TAKES OWNERSHIP]
    PLATFORM_DEVICE_EXPORT void platform_device_given(void *cell, unsigned int place);

    // A movable cell of `bytes` from the pool of the device, every byte 0, counted to the owner at `place`. A move of
    // the pool can move it. A kernel reaches its bytes through platform_device_movable_read and
    // platform_device_movable_written by its handle alone, and the host through the movable crossings below. The
    // handle goes in `*cell`. 1, or 0 where the pool cannot meet the bytes [RETURNS OWNERSHIP]
    PLATFORM_DEVICE_EXPORT int platform_device_movable_room_taken(unsigned long long bytes, unsigned int place,
                                                                  const void **cell);

    // A movable cell given back to the pool of the device by the owner at `place`. The give runs after every launch
    // before it. Nothing goes back where the cell is EMBED_NULL [TAKES OWNERSHIP]
    PLATFORM_DEVICE_EXPORT void platform_device_movable_given(const void *cell, unsigned int place);

    // A movable cell grown to `bytes`. A new movable cell takes the first `held` bytes of the old cell, and the bytes
    // past them are 0. The first `held` bytes go through a temporary cell of `held` bytes on the device, which the call
    // gives back. The old cell then goes back. The return is the handle of the new cell, or EMBED_NULL. EMBED_NULL
    // comes where `bytes` is 0, or where the pool cannot meet a cell, and the old cell then stays [TAKES OWNERSHIP]
    // [RETURNS OWNERSHIP]
    PLATFORM_DEVICE_EXPORT const void *platform_device_movable_grown(const void *cell, unsigned long long held,
                                                                     unsigned long long bytes, unsigned int place);

    // `count` bytes of `bytes` on the host copied into the movable cell at `offset`. The copy engines carry them into
    // a temporary cell of `count` bytes, and the span grid copies that cell into the movable cell. The owner at
    // `place` takes the temporary cell and gives it back before the call returns. 1, or 0 where the pool cannot meet
    // the temporary cell, the span passes the cell, or a wait passes its bound
    PLATFORM_DEVICE_EXPORT int platform_device_movable_crossed_into(const void *cell, unsigned long long offset,
                                                                    const void *bytes, unsigned long long count,
                                                                    unsigned int place);

    // `count` bytes of the movable cell at `offset` copied into `bytes` on the host. The span grid copies them into a
    // temporary cell of `count` bytes, and the copy engines carry that cell out. The owner at `place` takes the
    // temporary cell and gives it back before the call returns. 1, or 0 where the pool cannot meet the temporary
    // cell, the span passes the cell, or a wait passes its bound
    PLATFORM_DEVICE_EXPORT int platform_device_movable_crossed_out(void *bytes, const void *cell,
                                                                   unsigned long long offset, unsigned long long count,
                                                                   unsigned int place);

    // `count` bytes of the movable cell at `offset` copied on the device into `into`. `into` is a cell of the device
    // that a kernel indexes. 1, or 0 where the span passes the cell or the wait passes its bound
    PLATFORM_DEVICE_EXPORT int platform_device_movable_copied_out(void *into, const void *cell,
                                                                  unsigned long long offset, unsigned long long count);

    // `count` bytes of the device at `from` copied on the device into the movable cell at `offset`. 1, or 0 where the
    // span passes the cell or the wait passes its bound
    PLATFORM_DEVICE_EXPORT int platform_device_movable_copied_in(const void *cell, unsigned long long offset,
                                                                 const void *from, unsigned long long count);

    // every one of `count` bytes of the movable cell at `offset` set to `value`: 1, or 0 where the span passes the cell
    // or the wait passes its bound
    PLATFORM_DEVICE_EXPORT int platform_device_movable_filled(const void *cell, unsigned long long offset,
                                                              unsigned char value, unsigned long long count);

    // `count` bytes of `bytes` on the host copied to the device at `into` by the copy engines. The copy starts after
    // every launch before the call, and the host waits for its end. 1, or 0 where the driver refuses the copy or the
    // wait passes its bound
    PLATFORM_DEVICE_EXPORT int platform_device_crossed_into(void *into, const void *bytes, unsigned long long count);

    // `count` bytes of the device at `from` copied into `bytes` on the host by the copy engines. The copy starts after
    // every launch before the call, and the host waits for its end. 1, or 0 where the driver refuses the copy or the
    // wait passes its bound
    PLATFORM_DEVICE_EXPORT int platform_device_crossed_out(void *bytes, const void *from, unsigned long long count);

    // every one of `count` bytes of the device at `into` set to `value`: 1, or 0 where the wait passes its bound
    PLATFORM_DEVICE_EXPORT int platform_device_filled(void *into, unsigned char value, unsigned long long count);

    // `count` bytes of the device at `from` copied to the device at `into`, the two spans apart. 1, or 0 where the
    // wait passes its bound
    PLATFORM_DEVICE_EXPORT int platform_device_copied(void *into, const void *from, unsigned long long count);

    // The wait for every launch before the call: 1, or 0 where the wait passes its bound. A kernel that fails never
    // lets the wait end, and the bound then ends it
    PLATFORM_DEVICE_EXPORT int platform_device_waited(void);

    // A mark on a stream of the device: an event of the driver. The launches go on one stream, and the copy engines
    // carry bytes on a second stream that does not wait for the first. A mark orders the two
    typedef struct
    {
        void *event;
    } PlatformDeviceMark;

    // `bytes` of the host at `host` pinned for the copy engines, and then given back. 1, or 0 where the driver refuses.
    // Where the give-back gives 0, the device can still write the bytes. The caller then keeps the cell that holds
    // them, and the pool keeps its pages past the close (platform_pool_pages_kept)
    PLATFORM_DEVICE_EXPORT int platform_device_host_pinned(void *host, unsigned long long bytes);
    PLATFORM_DEVICE_EXPORT int platform_device_host_unpinned(void *host);

    // A mark made, and given back. The make gives 1, or 0 where the driver refuses
    PLATFORM_DEVICE_EXPORT int platform_device_mark_begun(PlatformDeviceMark *mark);
    PLATFORM_DEVICE_EXPORT void platform_device_mark_ended(PlatformDeviceMark *mark);

    // The mark set after every launch before the call. The driver reaches the mark when those launches end
    PLATFORM_DEVICE_EXPORT int platform_device_marked(PlatformDeviceMark *mark);

    // Each launch after the call waits for the mark. The host does not wait
    PLATFORM_DEVICE_EXPORT int platform_device_mark_ordered(const PlatformDeviceMark *mark);

    // The host waits for the mark: 1, or 0 where the driver gives an error
    PLATFORM_DEVICE_EXPORT int platform_device_mark_waited(const PlatformDeviceMark *mark);

    // `count` bytes carried by the copy engines, into the device at `into` from `bytes` of the host, or out of the
    // device at `from` into `bytes`. The copy starts after `after` where it is not EMBED_NULL, and after each carry
    // before it. The driver reaches `done` when the copy ends. The host does not wait. Bytes of the host that the
    // driver does not pin make the copy wait for the host
    PLATFORM_DEVICE_EXPORT int platform_device_carried_into(void *into, const void *bytes, unsigned long long count,
                                                            const PlatformDeviceMark *after, PlatformDeviceMark *done);
    PLATFORM_DEVICE_EXPORT int platform_device_carried_out(void *bytes, const void *from, unsigned long long count,
                                                           const PlatformDeviceMark *after, PlatformDeviceMark *done);

// the shared bytes that a block of any kernel holds, with no attribute of the kernel set
#define PLATFORM_DEVICE_SHARED_BLOCK_BYTES 49152u

// The limits of one processor of each architecture, by its number as __CUDA_ARCH__ gives it (theory/crossing,
// Crossing/Residency.lean, `table`). They are its threads, its registers, its most shared bytes and its blocks.
// Tables 33 and 34 of the CUDA C++ Programming Guide give them. Each is a fact of the part, fixed at
// compile time. The device pass refuses an architecture outside the table
#define PLATFORM_DEVICE_ARCH_KNOWN(arch_)                                                                              \
    (((arch_) == 750) || ((arch_) == 800) || ((arch_) == 860) || ((arch_) == 870) || ((arch_) == 890) ||               \
     ((arch_) == 900) || ((arch_) == 1000) || ((arch_) == 1030) || ((arch_) == 1100) || ((arch_) == 1200) ||           \
     ((arch_) == 1210))
#define PLATFORM_DEVICE_ARCH_THREADS(arch_)                                                                            \
    ((((arch_) == 750) || ((arch_) == 1100))                                           ? 1024u                         \
     : (((arch_) == 860) || ((arch_) == 870) || ((arch_) == 890) || ((arch_) >= 1200)) ? 1536u                         \
                                                                                       : 2048u)
#define PLATFORM_DEVICE_ARCH_REGISTERS(arch_) 65536u
#define PLATFORM_DEVICE_ARCH_SHARED(arch_)                                                                             \
    (((arch_) == 750)                                              ? 65536u                                            \
     : (((arch_) == 800) || ((arch_) == 870))                      ? 167936u                                           \
     : (((arch_) == 860) || ((arch_) == 890) || ((arch_) >= 1200)) ? 102400u                                           \
                                                                   : 233472u)
#define PLATFORM_DEVICE_ARCH_BLOCKS(arch_)                                                                             \
    ((((arch_) == 750) || ((arch_) == 860) || ((arch_) == 870) || ((arch_) == 1100)) ? 16u                             \
     : (((arch_) == 890) || ((arch_) >= 1200))                                       ? 24u                             \
                                                                                     : 32u)

// the quotient of a limit by what one block takes, or the limit itself where a block takes none of it (`per`)
#define PLATFORM_DEVICE_PER(limit_, take_) (((take_) == 0u) ? (limit_) : ((limit_) / (take_)))

// the least of two counts
#define PLATFORM_DEVICE_LEAST(left_, right_) (((left_) < (right_)) ? (left_) : (right_))

// The blocks of a job kernel that one processor of `arch_` holds (`blocksEach`). A block has `threads_` threads,
// `registers_` registers a thread and `shared_` shared bytes. The count is the least that the limits allow.
// computed_fits of Crossing/Residency.lean proves that the count fits each limit
#define PLATFORM_DEVICE_BLOCKS_EACH(arch_, threads_, registers_, shared_)                                              \
    PLATFORM_DEVICE_LEAST(                                                                                             \
        PLATFORM_DEVICE_LEAST(PLATFORM_DEVICE_PER(PLATFORM_DEVICE_ARCH_THREADS(arch_), (threads_)),                    \
                              PLATFORM_DEVICE_PER(PLATFORM_DEVICE_ARCH_REGISTERS(arch_), (threads_) * (registers_))),  \
        PLATFORM_DEVICE_LEAST(PLATFORM_DEVICE_PER(PLATFORM_DEVICE_ARCH_SHARED(arch_), (shared_)),                      \
                              PLATFORM_DEVICE_ARCH_BLOCKS(arch_)))

// the registers a thread that a job kernel declares where it declares no other count
#define PLATFORM_DEVICE_JOB_REGISTERS 64u

#if defined(__CUDA_ARCH__)
#if !PLATFORM_DEVICE_ARCH_KNOWN(__CUDA_ARCH__)
#error "platform_device.h: the device pass compiles for an architecture that the table of processors does not hold"
#endif
// The bounds of a job kernel of `threads_` threads a block and PLATFORM_DEVICE_JOB_REGISTERS registers a thread. The
// compiler then holds its registers so that one processor of the architecture of the pass holds the blocks of the
// table at once
#define PLATFORM_DEVICE_JOB(threads_)                                                                                  \
    __launch_bounds__((threads_),                                                                                      \
                      PLATFORM_DEVICE_BLOCKS_EACH(__CUDA_ARCH__, (threads_), PLATFORM_DEVICE_JOB_REGISTERS, 0u))
#else
#define PLATFORM_DEVICE_JOB(threads_) __launch_bounds__((threads_))
#endif

    // The facts of the device. The device measures the processors and its architecture once, before the take of the
    // pool. The limits of a processor are those of the table for that architecture. The pool is the pool of MMgr on the
    // device, 0 until the take of the pool
    typedef struct
    {
        unsigned int processors;
        unsigned int arch;
        unsigned int major;
        unsigned int minor;
        unsigned int threads_each_processor;
        unsigned long long pool_bytes;
    } PlatformDeviceFacts;

    // the bytes that the persistent tier of the pool of the device can still give, which a kernel reads now
    PLATFORM_DEVICE_EXPORT int platform_device_free_read(unsigned long long *bytes);

    // The blocks of a job kernel of `threads` threads a block that one processor of the device holds. The count comes
    // from the table at the architecture that the device measured. It is the count of PLATFORM_DEVICE_JOB
    PLATFORM_DEVICE_EXPORT unsigned int platform_device_job_blocks(unsigned int threads);

    // The driver of the device, reached by its name. It does what no kernel of the platform can do. It loads a library
    // of device code that a program builds while it runs, with its kernels. The calls run in the primary context of
    // the device, the context of every other call here. Each answers 1, or 0 where the driver is not there or
    // refuses.

    // The facts of a kernel of a library, as the driver gives them
    typedef struct
    {
        unsigned int registers;
        unsigned int threads_most;
        unsigned long long local_bytes;
        unsigned long long shared_bytes;
    } PlatformDeviceKernelFacts;

    // the library of device code at `image`, a cubin, a fatbin or PTX, loaded, its handle in `*library`
    PLATFORM_DEVICE_EXPORT int platform_device_library_loaded(const void *image, void **library);

    // the kernel `name` of the library, its handle in `*kernel`
    PLATFORM_DEVICE_EXPORT int platform_device_library_kernel(void *library, const char *name, void **kernel);

    // the library given back to the driver. Nothing goes back where it is EMBED_NULL
    PLATFORM_DEVICE_EXPORT void platform_device_library_unloaded(void *library);

    // The kernel of a library launched on `blocks` blocks of `threads` threads, with `shared_bytes` shared bytes a
    // block past its own and the addresses of its arguments in `args`. The launch goes on the stream of every launch,
    // and the call does not wait for it
    PLATFORM_DEVICE_EXPORT int platform_device_library_launched(void *kernel, unsigned int blocks, unsigned int threads,
                                                                unsigned int shared_bytes, void **args);

    // the shared bytes a block that the kernel may take, and the most of each processor's store for shared memory
    PLATFORM_DEVICE_EXPORT int platform_device_kernel_shared_set(void *kernel, unsigned int shared_bytes);

    // The name of the error of the driver into `*name`. That is the last status of a call of a library that the
    // driver refused. Else it is the error that the context holds after a launch that faulted. 1 with the name, or 0
    // where the driver holds no error
    PLATFORM_DEVICE_EXPORT int platform_device_failure_named(const char **name);

    // The status of the error of the driver into `*status` and its name into `*name`, as
    // platform_device_failure_named gives it, with no wait. 1 with the name, or 0 where the driver holds no error
    PLATFORM_DEVICE_EXPORT int platform_device_failure_read(int *status, const char **name);

    // The last status other than 0 that the driver gave a call of a library, or 0
    PLATFORM_DEVICE_EXPORT int platform_device_status_last(void);

    // The name of the status `status` of the driver into `*name`. 1 with the name, or 0 where `status` is 0 or the
    // driver has no name for it
    PLATFORM_DEVICE_EXPORT int platform_device_status_named(int status, const char **name);

// The status of the driver while the part still runs the work of the stream
#define PLATFORM_DEVICE_STATUS_NOT_READY 600

    // A bounded launch (theory/crossing, Crossing/Fence.lean): the epoch of the done word of its second fence, and
    // the last status of the driver for it
    typedef struct PlatformDeviceBounded
    {
        unsigned long long epoch;
        int status;
    } PlatformDeviceBounded;

    // The kernel launched between two fences that stamp the clock of the device, with no wait for its end. 1, or 0
    // with the status of the driver in `bounded` where the driver refused the launch
    PLATFORM_DEVICE_EXPORT int platform_device_bounded_launched(void *kernel, unsigned int blocks, unsigned int threads,
                                                                unsigned int shared_bytes, void **args,
                                                                PlatformDeviceBounded *bounded);

    // The done word of the second fence read with no wait (`launch_ended`). 1 where the launch ended. Else 0, and the
    // status in `bounded` is PLATFORM_DEVICE_STATUS_NOT_READY while the part runs, or the error of the context
    PLATFORM_DEVICE_EXPORT int platform_device_bounded_reached(PlatformDeviceBounded *bounded);

    // The nanoseconds between the two stamps of the last bounded launch that ended, at least its run (`stamps_bound`)
    PLATFORM_DEVICE_EXPORT unsigned long long platform_device_bounded_nanoseconds(void);

    // the facts of the kernel written into `facts`
    PLATFORM_DEVICE_EXPORT int platform_device_kernel_facts_read(void *kernel, PlatformDeviceKernelFacts *facts);

    // the blocks of `threads` threads and `shared_bytes` shared bytes of the kernel that a processor holds at once
    PLATFORM_DEVICE_EXPORT int platform_device_kernel_blocks_each(void *kernel, unsigned int threads,
                                                                  unsigned int shared_bytes, unsigned int *blocks);

    // the attribute of the device at `attribute`, by its number in the interface of the driver, written into `*value`
    PLATFORM_DEVICE_EXPORT int platform_device_attribute_read(int attribute, int *value);

    // the shared bytes that a block of a kernel can take at most, once the kernel asks for them
    PLATFORM_DEVICE_EXPORT int platform_device_shared_most(unsigned int *bytes);

    // The identity of the device: its UUID, its LUID, the mask of the node of its LUID, and the bytes of its memory. A
    // system with no LUID, as Linux, leaves the LUID and its mask at 0
    typedef struct
    {
        unsigned char uuid[16];
        unsigned char luid[8];
        unsigned int node_mask;
        unsigned long long memory_bytes;
    } PlatformDeviceIdentity;

    // the identity of the device written into `identity`
    PLATFORM_DEVICE_EXPORT int platform_device_identity_read(PlatformDeviceIdentity *identity);

    // Where a program's job runs, as its words choose: --host, or --device, which is also the choice of no word. The
    // word goes out of `words`, and `*count` drops by one for it. `*on_host` is 1 for the host. A program that chooses
    // the device on a machine with none gets the line that says to run with --host, and the call gives 0. The call
    // opens the driver and does not take the pool. 1 for a choice it can run
    PLATFORM_DEVICE_EXPORT int platform_device_chosen(int *count, char **words, int *on_host);

    // The choice of platform_device_chosen, for a program that measures the device and has no work on the host. It
    // refuses --host, and says to run with --device. On a machine with no device it says that the program runs on the
    // device alone. 1 where the words choose the device and the machine has one
    PLATFORM_DEVICE_EXPORT int platform_device_required(int *count, char **words);

// The tiles of a prefix sum at max. A prefix sum takes a temporary cell of the sums of its tiles
#define PLATFORM_DEVICE_SCAN_TILES_MOST 1024ULL

// The runs of a pass of the radix sort, one a thread, and the digits of a pass (theory/crossing, Crossing/Sort.lean).
// A sort takes a temporary cell of the counts of each digit in each run, and the prefix sum of those counts
#define PLATFORM_DEVICE_SORT_RUNS 4096u
#define PLATFORM_DEVICE_SORT_DIGITS 256u

    // The bytes of the pool that each call below takes for its temporary cells while it runs. The count holds the
    // header and the owner word of each cell, as platform_cell_bytes counts them. A caller adds them to the cells that
    // it holds across the call. 0 where the call takes no cell. `word_bytes` is 4 for the scan of 32-bit words, and 8
    // for 64-bit words
    PLATFORM_DEVICE_EXPORT unsigned long long platform_device_scanned_bytes(unsigned long long count,
                                                                            unsigned long long word_bytes);
    PLATFORM_DEVICE_EXPORT unsigned long long platform_device_selected_bytes(unsigned long long count);
    PLATFORM_DEVICE_EXPORT unsigned long long platform_device_sorted_bytes(unsigned long long count);
    PLATFORM_DEVICE_EXPORT unsigned long long platform_device_most_bytes(unsigned long long count);

    // The prefix sum of `count` words of the device at `in` into `out`, in the word of the call (theory/crossing,
    // Crossing/Scan.lean). Each word of `out` is the sum of the words of `in` before it, or to it where `inclusive` is
    // not 0. `out` may be `in`. The sums wrap in the word. 1, or 0 where the pool or the wait refuses
    PLATFORM_DEVICE_EXPORT int platform_device_scanned_u32(const unsigned int *in, unsigned int *out,
                                                           unsigned long long count, int inclusive);
    PLATFORM_DEVICE_EXPORT int platform_device_scanned_u64(const unsigned long long *in, unsigned long long *out,
                                                           unsigned long long count, int inclusive);

    // The bytes of `count` bytes of the device at `in` that are not 0, kept in their order at `out`, and their count in
    // `*kept` (theory/crossing, Crossing/Select.lean). 1, or 0 where the pool or the wait refuses, or where `count`
    // passes 2^32 - 1
    PLATFORM_DEVICE_EXPORT int platform_device_bytes_selected(const unsigned char *in, unsigned char *out,
                                                              unsigned long long count, unsigned long long *retained);

    // The radix sort of `count` keys of the device at `keys`, the value of each key at `values` with it
    // (theory/crossing, Crossing/Sort.lean). Keys of one value keep the order of the input. The passes go through the
    // second cells of `count` words at `keys_other` and `values_other`, and the sorted words end at `keys` and
    // `values`. 1, or 0 where the pool or the wait refuses, or where `count` passes 2^32 - 1
    PLATFORM_DEVICE_EXPORT int platform_device_pairs_sorted_u32(unsigned int *keys, unsigned int *keys_other,
                                                                unsigned int *values, unsigned int *values_other,
                                                                unsigned long long count);

    // The radix sort of `count` keys of 64 bits of the device at `keys`, through the second cell at `keys_other`
    // (Crossing/Sort.lean). 1, or 0 where the pool or the wait refuses, or where `count` passes 2^32 - 1
    PLATFORM_DEVICE_EXPORT int platform_device_keys_sorted_u64(unsigned long long *keys, unsigned long long *keys_other,
                                                               unsigned long long count);

    // The maximum of `count` signed words of the device at `in`, into the word of the device at `out`
    // (Crossing/Reduce.lean). 1, or 0 where `count` is 0, or where the pool or the wait refuses
    PLATFORM_DEVICE_EXPORT int platform_device_most_i32(const int *in, int *out, unsigned long long count);

// The status of a call of the compiler or the linker of the device that did its work. The status of the compiler
// where the pool refuses a cell
#define PLATFORM_DEVICE_COMPILER_DONE 0
#define PLATFORM_DEVICE_COMPILER_OUT_OF_MEMORY 1
#define PLATFORM_DEVICE_LINKER_DONE 0

// The kinds of input of the linker of the device: a relocatable cubin, the text of PTX, and LTO-IR
#define PLATFORM_DEVICE_LINKER_CUBIN 1
#define PLATFORM_DEVICE_LINKER_PTX 2
#define PLATFORM_DEVICE_LINKER_LTOIR 3

    // The compiler of the device, NVRTC, opened by name once in a process, and its version. Each call answers
    // PLATFORM_DEVICE_COMPILER_DONE where it did its work. The PTX calls are EMBED_NULL where this NVRTC has none
    typedef struct PlatformDeviceCompiler
    {
        int major;
        int minor;
        int (*create)(void **program, const char *source, const char *name, int headers, const char *const *texts,
                      const char *const *names);
        int (*compile)(void *program, int count, const char *const *options);
        int (*cubin_size)(void *program, embed_word *size);
        int (*cubin)(void *program, char *bytes);
        int (*ltoir_size)(void *program, embed_word *size);
        int (*ltoir)(void *program, char *bytes);
        int (*ptx_size)(void *program, embed_word *size);
        int (*ptx)(void *program, char *bytes);
        int (*log_size)(void *program, embed_word *size);
        int (*log)(void *program, char *bytes);
        int (*destroy)(void **program);
    } PlatformDeviceCompiler;

    // The linker of the device, nvJitLink, opened by name once in a process. Each call goes by the versioned name of
    // the toolkit of the build, and answers PLATFORM_DEVICE_LINKER_DONE where it did its work
    typedef struct PlatformDeviceLinker
    {
        int (*create)(void **handle, unsigned int count, const char **options);
        int (*add)(void *handle, int kind, const void *bytes, embed_word size, const char *name);
        int (*complete)(void *handle);
        int (*cubin_size)(void *handle, embed_word *size);
        int (*cubin)(void *handle, void *bytes);
        int (*log_size)(void *handle, embed_word *size);
        int (*log)(void *handle, char *bytes);
        int (*destroy)(void **handle);
    } PlatformDeviceLinker;

    // The compiler of the device, opened at the first call of a process. EMBED_NULL where the library or a call is not
    // there
    PLATFORM_DEVICE_EXPORT const PlatformDeviceCompiler *platform_device_compiler_opened(void);

    // The linker of the device, opened at the first call of a process. EMBED_NULL where the library or a call is not
    // there
    PLATFORM_DEVICE_EXPORT const PlatformDeviceLinker *platform_device_linker_opened(void);

    // The folder of the images that the compilers built, which each process of the machine reads, into `folder` of
    // `bytes`. That is $CYCLE_CACHE, else the cache folder of the user, then cycle. 1, or 0 where there is none or it
    // does not fit
    PLATFORM_DEVICE_EXPORT int platform_device_cache_folder(char *folder, embed_word bytes);

    // The image that the cache holds for the `length` bytes of `source`, in a cell of the temporary tier with a byte 0
    // after it. The caller gives the cell back. A file of the cache holds its source, and the call uses it only where
    // that source is this source, byte for byte. 1, or 0 and `*image` EMBED_NULL where the cache holds none [RETURNS
    // OWNERSHIP]
    PLATFORM_DEVICE_EXPORT int platform_device_image_found(const char *source, unsigned long long length,
                                                           unsigned char **image, unsigned long long *count);

    // The `count` bytes of `image`, built from the `length` bytes of `source`, kept in the cache for the next process.
    // The call writes the file beside its name and then renames it to its name, thus no reader finds half a file. A
    // name that another process took first stays as it is
    PLATFORM_DEVICE_EXPORT void platform_device_image_kept(const char *source, unsigned long long length,
                                                           const void *image, unsigned long long count);

    // The devices that the program reaches written into `*count`: 1 where the pool of the device comes from the system,
    // else 0. The platform runs on one device. The call gives 1
    PLATFORM_DEVICE_EXPORT int platform_device_counted(int *count);

    // The bytes of the host pool that the staging region of the device takes, its page of alignment among them. A
    // program that bounds its host pool counts them against its budget. The call takes no memory
    PLATFORM_DEVICE_EXPORT unsigned long long platform_device_stage_held(void);

    // The facts of the device written into `facts`, which the probe measured before the take of the pool. The call does
    // not take the pool. A kernel runs only at the first read. 1, or 0 where the device cannot run the probe
    PLATFORM_DEVICE_EXPORT int platform_device_facts_read(PlatformDeviceFacts *facts);

    // The bytes of the pool of the device that the program declares, or 0 for PLATFORM_DEVICE_POOL_BYTES. The platform
    // gives a default of 0, and a call of the program replaces it
    unsigned long long device_pool_bytes(void);

    // The bytes of the stack of each device thread that the program declares, or 0 for PLATFORM_DEVICE_STACK_BYTES.
    // The system keeps that stack for every thread that the part holds at once. A launch of a wider frame raises it
    // for that launch. The platform gives a default of 0, and a call of the program replaces it
    unsigned long long device_stack_bytes(void);

    // The nanoseconds that a wait for the device lasts at max that the program declares, or 0 for an hour. The
    // platform gives a default of 0, and a call of the program replaces it
    unsigned long long device_wait_ns(void);

    // The memory of the pool of the device, which the platform takes from the system one time for the life of the
    // program. The pool of the host comes the same way. The host calls it before the first kernel that opens the pool,
    // and each later call does nothing. 1, or 0 where the system refuses the bytes
    int platform_device_storage_taken(void);

    // The grid of a job kernel of `threads` threads a block. The call gives its blocks, and launches a kernel that
    // sets the barrier to 0 on the stream before the launch of the job. The grid takes `wanted` blocks, at max the
    // processors times the blocks of platform_device_job_blocks, and `*blocks` takes the count. The call does not
    // wait. 1, or 0 where the pool refuses
    int platform_device_grid_begun(unsigned int wanted, unsigned int threads, unsigned int *blocks);

    // The stack of each device thread back to the bytes that the program declares (device_stack_bytes()), where a
    // launch of a wider frame raised it.
    // The stack is part of the memory that the platform takes from the system, and the call gives the rest back. 1, or
    // 0 where the system refuses
    int platform_device_stack_given(void);

    // The dimensions of the grid or of a block of a launch
    typedef struct PlatformDeviceDims
    {
        unsigned int x;
        unsigned int y;
        unsigned int z;
    } PlatformDeviceDims;

    // A kernel of the cubin of the program by its name, and its handle of the driver, EMBED_NULL until its first
    // launch. `opening` is the opening of the device that found the handle. The close of the device destroys every
    // handle
    typedef struct PlatformDeviceKernelHandle
    {
        const char *name;
        void *kernel;
        unsigned long long opening;
    } PlatformDeviceKernelHandle;

    // The kernel of `handle` launched over `blocks` blocks of `threads` threads, with `shared_bytes` shared bytes a
    // block and its parameters at `args`. The platform loads the cubin beside the program at the first launch. It
    // finds the kernel by its name at the first launch of the site. The call does not wait. 1, or 0 where the cubin,
    // the kernel or the launch is not there. A launch that the driver refuses fails the next wait
    PLATFORM_DEVICE_EXPORT int platform_device_kernel_launched(PlatformDeviceKernelHandle *handle,
                                                               PlatformDeviceDims blocks, PlatformDeviceDims threads,
                                                               unsigned int shared_bytes, void **args);

#ifdef __cplusplus
}
#endif

#if defined(__CUDACC__)

#ifdef __cplusplus
extern "C"
{
#endif

    // The pool placed on the memory of the device, one time for the life of the program. The first thread of the job
    // kernel calls it before any other thread takes a cell. 1, or 0 where the cellblock refuses the pool
    __device__ int platform_device_open(void);

    // A cell of `bytes` from the pool of the device, counted to the owner at `place`. An ephemeral cell is on the
    // temporary tier and goes back before the job that took it ends. Any other cell is on the persistent tier.
    // EMBED_NULL where the pool cannot meet the bytes [RETURNS OWNERSHIP]
    __device__ void *platform_device_cell_taken(unsigned long long bytes, unsigned int place, int ephemeral);

    // a cell of `bytes` from the pool of the device, every byte 0, as platform_device_cell_taken takes it
    __device__ void *platform_device_cell_cleared(unsigned long long bytes, unsigned int place, int ephemeral);

    // a cell given back to the pool of the device by the owner that took it. Nothing goes back where the cell is
    // EMBED_NULL [TAKES OWNERSHIP]
    __device__ void platform_device_cell_released(void *cell, unsigned int place);

    // A movable cell of `bytes` from the pool of the device, counted to the owner at `place`. A move of the pool can
    // move it, and the job reads and writes it through the calls below by its handle alone. EMBED_NULL where the pool
    // cannot meet the bytes [RETURNS OWNERSHIP]
    __device__ const void *platform_device_movable_taken(unsigned long long bytes, unsigned int place);

    // `count` bytes of `from` written into the movable cell at `offset`: 1, or 0 where the span passes the cell
    __device__ int platform_device_movable_written(const void *cell, unsigned long long offset, const void *from,
                                                   unsigned long long count);

    // `count` bytes of the movable cell at `offset` read into `into`: 1, or 0 where the span passes the cell
    __device__ int platform_device_movable_read(const void *cell, unsigned long long offset, void *into,
                                                unsigned long long count);

    // a movable cell given back by the owner that took it. Nothing goes back where the cell is EMBED_NULL [TAKES
    // OWNERSHIP]
    __device__ void platform_device_movable_released(const void *cell, unsigned int place);

    // the bytes that the persistent tier of the pool of the device can still give a cell
    __device__ unsigned long long platform_device_available(void);

    // The barrier of the grid of a job kernel (theory/crossing, Crossing/Barrier.lean). Every thread of the grid calls
    // it, and none returns before each block of the grid arrived. The blocks of the barrier are those of the launch.
    // The grid holds the blocks that PLATFORM_DEVICE_JOB declares, so that every block is resident at once
    __device__ void platform_device_grid_synced(void);

#ifdef __cplusplus
}
#endif

#if defined(__CUDACC__) && defined(__cplusplus)

// The grid of a job kernel as its threads see it. It gives the rank of a thread in the grid, the threads of the grid,
// and the barrier
struct PlatformDeviceGrid
{
    __device__ unsigned long long thread_rank() const
    {
        return ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    }
    __device__ unsigned long long size() const
    {
        return (unsigned long long)gridDim.x * blockDim.x;
    }
    __device__ void sync() const
    {
        platform_device_grid_synced();
    }
};

// the grid of the job kernel that calls
static __device__ inline PlatformDeviceGrid platform_device_this_grid(void)
{
    return PlatformDeviceGrid();
}

#endif

#endif

#if defined(__cplusplus)

// A kernel of the program. It is extern "C", so that its name in the cubin is its name in the source. The device
// pass defines it, and the host pass declares it, so that a launch reads the types of its parameters. Its body
// stands between #if defined(__CUDACC__) and #endif after the macro
#if defined(__CUDACC__)
#define PLATFORM_DEVICE_KERNEL(name_, ...) extern "C" __global__ void name_(__VA_ARGS__)
#define PLATFORM_DEVICE_JOB_KERNEL(threads_, name_, ...)                                                               \
    extern "C" __global__ void PLATFORM_DEVICE_JOB(threads_) name_(__VA_ARGS__)
#else
#define PLATFORM_DEVICE_KERNEL(name_, ...) extern "C" void name_(__VA_ARGS__);
#define PLATFORM_DEVICE_JOB_KERNEL(threads_, name_, ...) extern "C" void name_(__VA_ARGS__);
#endif

// The restrict of a parameter of a kernel. Only the device pass reads it. The host side of nvcc keeps a restrict in
// the type of the kernel, and a launch then finds no PlatformDeviceKernelLaunch for that type. Thus the host side of
// nvcc and the host pass declare the kernel with none
#if defined(__CUDA_ARCH__)
#define PLATFORM_DEVICE_RESTRICT __restrict__
#else
#define PLATFORM_DEVICE_RESTRICT
#endif

// the dimensions of a launch from a count of blocks or of threads, or as the caller gives them
template <typename Count> static inline PlatformDeviceDims platform_device_dims(Count count)
{
    // Explicit cast takes a count of blocks or of threads, which the driver takes as an unsigned int
    return PlatformDeviceDims{(unsigned int)count, 1u, 1u};
}
static inline PlatformDeviceDims platform_device_dims(PlatformDeviceDims dims)
{
    return dims;
}

// 1 for a pointer type, and for an integer type the type that EMBED_NULL has, else 0, with the type that a reference
// names
template <typename Type> struct PlatformDeviceIsPointer
{
    static const int value = 0;
};
template <typename Type> struct PlatformDeviceIsPointer<Type *>
{
    static const int value = 1;
};
template <typename Type> struct PlatformDeviceIsInteger
{
    static const int value = 0;
};
template <> struct PlatformDeviceIsInteger<int>
{
    static const int value = 1;
};
template <> struct PlatformDeviceIsInteger<long>
{
    static const int value = 1;
};
template <> struct PlatformDeviceIsInteger<long long>
{
    static const int value = 1;
};
template <typename Type> struct PlatformDevicePlain
{
    typedef Type type;
};
template <typename Type> struct PlatformDevicePlain<Type &>
{
    typedef Type type;
};
template <typename Type> struct PlatformDevicePlain<const Type>
{
    typedef Type type;
};
template <typename Type> struct PlatformDevicePlain<const Type &>
{
    typedef Type type;
};

// A parameter of a kernel from the argument of its launch, as the call of a function converts it. An integer for a
// pointer is EMBED_NULL, the null pointer
template <typename Parameter, typename Argument> static inline Parameter platform_device_parameter(Argument &&argument)
{
    if constexpr ((PlatformDeviceIsPointer<Parameter>::value != 0) &&
                  (PlatformDeviceIsInteger<typename PlatformDevicePlain<Argument>::type>::value != 0))
    {
        (void)argument;
        return nullptr;
    }
    else
    {
        return argument;
    }
}

// the launch of a kernel with its parameters, each at its own address, as the driver reads them
template <typename... Parameters>
static inline int platform_device_parameters_launched(PlatformDeviceKernelHandle *handle, PlatformDeviceDims blocks,
                                                      PlatformDeviceDims threads, unsigned int shared_bytes,
                                                      Parameters... parameters)
{
    void *slots[sizeof...(Parameters) + 1u] = {((void *)&parameters)...};
    return platform_device_kernel_launched(handle, blocks, threads, shared_bytes, slots);
}

// The types of the parameters of a kernel, read from its declaration. Each argument of a launch converts to its
// parameter, as the call of a function converts it
template <typename Kernel> struct PlatformDeviceKernelLaunch;
template <typename... Parameters> struct PlatformDeviceKernelLaunch<void (*)(Parameters...)>
{
    template <typename Blocks, typename Threads, typename... Arguments>
    static int launched(PlatformDeviceKernelHandle *handle, Blocks blocks, Threads threads, unsigned int shared_bytes,
                        Arguments &&...arguments)
    {
        static_assert(sizeof...(Parameters) == sizeof...(Arguments),
                      "platform_device.h: a launch gives each parameter of its kernel one argument");
        return platform_device_parameters_launched<Parameters...>(
            handle, platform_device_dims(blocks), platform_device_dims(threads), shared_bytes,
            platform_device_parameter<Parameters>(static_cast<Arguments &&>(arguments))...);
    }
};

// The launch of `kernel_` over `blocks_` blocks of `threads_` threads, with `shared_bytes_` shared bytes a block and
// the arguments after them. Each site holds the handle of its kernel. 1, or 0 where platform_device_kernel_launched
// refuses. The device pass emits no host code, and its launch is (0)
#if defined(__CUDA_ARCH__)
#define PLATFORM_DEVICE_LAUNCH(kernel_, blocks_, threads_, shared_bytes_, ...) (0)
#else
#define PLATFORM_DEVICE_LAUNCH(kernel_, blocks_, threads_, shared_bytes_, ...)                                         \
    ([&]() -> int {                                                                                                    \
        static PlatformDeviceKernelHandle s_kernel_handle = {#kernel_, EMBED_NULL, 0ULL};                              \
        return PlatformDeviceKernelLaunch<decltype(&kernel_)>::launched(&s_kernel_handle, (blocks_), (threads_),       \
                                                                        (shared_bytes_)__VA_OPT__(, ) __VA_ARGS__);    \
    }())
#endif

// the prefix sum of platform_device_scanned_u32 and platform_device_scanned_u64, by the word of the call
static inline int platform_device_scanned(const unsigned int *in, unsigned int *out, unsigned long long count,
                                          int inclusive)
{
    return platform_device_scanned_u32(in, out, count, inclusive);
}
static inline int platform_device_scanned(const unsigned long long *in, unsigned long long *out,
                                          unsigned long long count, int inclusive)
{
    return platform_device_scanned_u64(in, out, count, inclusive);
}

// The run of a job kernel of `threads` threads a block. The grid begins, and `launch` launches the kernel with its
// blocks. The call then waits for it. 1, or 0 where the grid, the launch or the wait refuses
template <typename Launch> static inline int platform_device_job_ran(unsigned int threads, Launch launch)
{
    unsigned int blocks = 0u;
    if (!platform_device_grid_begun(0xFFFFFFFFu, threads, &blocks))
    {
        return 0;
    }
    launch(blocks);
    return platform_device_waited();
}

#endif

#endif
