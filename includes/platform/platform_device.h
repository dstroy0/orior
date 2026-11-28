// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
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

// The bytes of the pool of the device where the program declares none. A program that needs more defines
// g_device_pool_bytes, as it defines g_program_pool_bytes for the pool of the host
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
    // g_device_pool_bytes of the library. The bytes declared here come before g_device_pool_bytes. 1, or 0 where the
    // pool already holds its memory and the call changes nothing
    PLATFORM_DEVICE_EXPORT int platform_device_pool_declared(unsigned long long bytes);

    // The host calls of the device. theory/crossing models each of them. A cell comes from the take and the give of
    // MMgr on the device. The bytes of a program cross through the staging region, a cell of the host pool that the
    // device sees, in rounds. A grid copies each round with memor.cpy, or fills it with memor.set. The host waits for
    // each crossing on the done word, which the last block of the grid stores. A call that waits returns 0 where the
    // wait passes g_device_wait_ns, an hour where the program declares none.

    // A cell of `bytes` from the pool of the device, every byte 0, counted to the owner at `place`. An ephemeral cell
    // is on the temporary tier, and any other cell is on the persistent tier. The address goes in `*cell`. 1, or 0
    // where the pool cannot meet the bytes [RETURNS OWNERSHIP]
    PLATFORM_DEVICE_EXPORT int platform_device_room_taken(unsigned long long bytes, unsigned int place, int ephemeral,
                                                          void **cell);

    // A cell given back to the pool of the device by the owner at `place`. The give runs after every launch before it.
    // Nothing goes back where the cell is NULL [TAKES OWNERSHIP]
    PLATFORM_DEVICE_EXPORT void platform_device_given(void *cell, unsigned int place);

    // `count` bytes of `bytes` on the host copied to the device at `into`: 1, or 0 where a wait passes its bound
    PLATFORM_DEVICE_EXPORT int platform_device_crossed_into(void *into, const void *bytes, unsigned long long count);

    // `count` bytes of the device at `from` copied into `bytes` on the host: 1, or 0 where a wait passes its bound
    PLATFORM_DEVICE_EXPORT int platform_device_crossed_out(void *bytes, const void *from, unsigned long long count);

    // every one of `count` bytes of the device at `into` set to `value`: 1, or 0 where the wait passes its bound
    PLATFORM_DEVICE_EXPORT int platform_device_filled(void *into, unsigned char value, unsigned long long count);

    // `count` bytes of the device at `from` copied to the device at `into`, the two spans apart. 1, or 0 where the
    // wait passes its bound
    PLATFORM_DEVICE_EXPORT int platform_device_copied(void *into, const void *from, unsigned long long count);

    // The wait for every launch before the call: 1, or 0 where the wait passes its bound. A kernel that fails never
    // lets the wait end, and the bound then ends it
    PLATFORM_DEVICE_EXPORT int platform_device_waited(void);

// the shared bytes that a block of any kernel holds, with no attribute of the kernel set
#define PLATFORM_DEVICE_SHARED_BLOCK_BYTES 49152u

    // The facts of the device, as the device measures them. A probe grid sets the bit of each processor that it
    // reaches. The architecture is that of the device pass. The pool and its free bytes are those of
    // MMgr on the device
    typedef struct
    {
        unsigned int processors;
        unsigned int major;
        unsigned int minor;
        unsigned int threads_each_processor;
        unsigned int warp;
        unsigned int shared_block_bytes;
        unsigned long long stack_bytes;
        unsigned long long pool_bytes;
        unsigned long long available_bytes;
    } PlatformDeviceFacts;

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

    // the library given back to the driver. Nothing goes back where it is NULL
    PLATFORM_DEVICE_EXPORT void platform_device_library_unloaded(void *library);

    // The kernel of a library launched on `blocks` blocks of `threads` threads, with `shared_bytes` shared bytes a
    // block past its own and the addresses of its arguments in `args`. The launch goes on the stream of every launch,
    // and the call does not wait for it
    PLATFORM_DEVICE_EXPORT int platform_device_library_launched(void *kernel, unsigned int blocks, unsigned int threads,
                                                                unsigned int shared_bytes, void **args);

    // the shared bytes a block that the kernel may take, and the most of each processor's store for shared memory
    PLATFORM_DEVICE_EXPORT int platform_device_kernel_shared_set(void *kernel, unsigned int shared_bytes);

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

    // The devices that the program reaches written into `*count`: 1 where the pool of the device comes from the system,
    // else 0. The platform runs on one device. The call gives 1
    PLATFORM_DEVICE_EXPORT int platform_device_counted(int *count);

    // The facts of the device written into `facts`. The probe runs once, and the free bytes read again on each call.
    // 1, or 0 where the pool or the wait refuses
    PLATFORM_DEVICE_EXPORT int platform_device_facts_read(PlatformDeviceFacts *facts);

#ifdef __cplusplus
}
#endif

#if defined(__CUDACC__)

#ifdef __cplusplus
extern "C"
{
#endif

    // The bytes of the pool of the device that the program declares, or 0 for PLATFORM_DEVICE_POOL_BYTES. The platform
    // gives a default of 0, and a definition in the program replaces it
    extern const unsigned long long g_device_pool_bytes;

    // The nanoseconds that a wait for the device lasts at max that the program declares, or 0 for an hour. The
    // platform gives a default of 0, and a definition in the program replaces it
    extern const unsigned long long g_device_wait_ns;

    // The memory of the pool of the device, which the platform takes from the system one time for the life of the
    // program. The pool of the host comes the same way. The host calls it before the first kernel that opens the pool,
    // and each later call does nothing. 1, or 0 where the system refuses the bytes
    int platform_device_storage_taken(void);

    // The pool placed on the memory of the device, one time for the life of the program. The first thread of the job
    // kernel calls it before any other thread takes a cell. 1, or 0 where the cellblock refuses the pool
    __device__ int platform_device_open(void);

    // A cell of `bytes` from the pool of the device, counted to the owner at `place`. An ephemeral cell is on the
    // temporary tier and goes back before the job that took it ends. Any other cell is on the persistent tier. NULL
    // where the pool cannot meet the bytes [RETURNS OWNERSHIP]
    __device__ void *platform_device_cell_taken(unsigned long long bytes, unsigned int place, int ephemeral);

    // a cell of `bytes` from the pool of the device, every byte 0, as platform_device_cell_taken takes it
    __device__ void *platform_device_cell_cleared(unsigned long long bytes, unsigned int place, int ephemeral);

    // a cell given back to the pool of the device by the owner that took it. Nothing goes back where the cell is NULL
    // [TAKES OWNERSHIP]
    __device__ void platform_device_cell_released(void *cell, unsigned int place);

    // A movable cell of `bytes` from the pool of the device, counted to the owner at `place`. A move of the pool can
    // move it, and the job reads and writes it through the calls below by its handle alone. NULL where the pool cannot
    // meet the bytes [RETURNS OWNERSHIP]
    __device__ const void *platform_device_movable_taken(unsigned long long bytes, unsigned int place);

    // `count` bytes of `from` written into the movable cell at `offset`: 1, or 0 where the span passes the cell
    __device__ int platform_device_movable_written(const void *cell, unsigned long long offset, const void *from,
                                                   unsigned long long count);

    // `count` bytes of the movable cell at `offset` read into `into`: 1, or 0 where the span passes the cell
    __device__ int platform_device_movable_read(const void *cell, unsigned long long offset, void *into,
                                                unsigned long long count);

    // a movable cell given back by the owner that took it. Nothing goes back where the cell is NULL [TAKES OWNERSHIP]
    __device__ void platform_device_movable_released(const void *cell, unsigned int place);

    // the bytes that the persistent tier of the pool of the device can still give a cell
    __device__ unsigned long long platform_device_available(void);

    // The barrier of the grid of a job kernel (theory/crossing, Crossing/Barrier.lean). Every thread of the grid calls
    // it, and none returns before each block of the grid arrived. The grid holds one block a processor at max, as
    // platform_device_grid_begun answers, so that every block is resident at once
    __device__ void platform_device_grid_synced(void);

    // The grid of a job: its blocks, the barrier at 0, ready for one launch of `*blocks` blocks. The grid takes
    // `wanted` blocks, at max one a processor, and `*blocks` takes the count. 1, or 0 where the pool or the wait
    // refuses
    int platform_device_grid_begun(unsigned int wanted, unsigned int *blocks);

    // The stack of each device thread back to PLATFORM_DEVICE_STACK_BYTES, where a launch of a wider frame raised it.
    // The stack is part of the memory that the platform takes from the system, and the call gives the rest back. 1, or
    // 0 where the system refuses
    int platform_device_stack_given(void);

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

// The run of a job: the grid begun, `launch` called with its blocks to launch the job kernel, and the wait for it. 1,
// or 0 where the grid or the wait refuses
template <typename Launch> static inline int platform_device_job_ran(Launch launch)
{
    unsigned int blocks = 0u;
    if (!platform_device_grid_begun(0xFFFFFFFFu, &blocks))
    {
        return 0;
    }
    launch(blocks);
    return platform_device_waited();
}

#endif

#endif

#endif
