// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// The words of CUDA and the calls of the platform and of tessera, each with its stand-in of host_kernel.h. Every
// include of this file has its include of host_kernel_ended.h, and the file thus has no guard. A suite reads the
// headers of the platform and of tessera before it. A header with device code of the source comes after it.
#pragma push_macro("PLATFORM_DEVICE_KERNEL")
#pragma push_macro("PLATFORM_DEVICE_JOB_KERNEL")
#pragma push_macro("PLATFORM_DEVICE_LAUNCH")
#undef PLATFORM_DEVICE_KERNEL
#undef PLATFORM_DEVICE_JOB_KERNEL
#undef PLATFORM_DEVICE_LAUNCH
#define PLATFORM_DEVICE_KERNEL(name_, ...) extern "C" void name_(__VA_ARGS__)
#define PLATFORM_DEVICE_JOB_KERNEL(threads_, name_, ...) extern "C" void name_(__VA_ARGS__)
#define PLATFORM_DEVICE_LAUNCH(kernel_, blocks_, threads_, shared_bytes_, ...)                                         \
    host_kernel_launched(kernel_, (blocks_), (threads_)__VA_OPT__(, ) __VA_ARGS__)
#define __CUDACC__
#define __device__
#define blockIdx s_host_kernel.block
#define blockDim s_host_kernel.threads
#define threadIdx s_host_kernel.thread
#define atomicMin(cell_, value_) host_kernel_least((cell_), (value_))
#define atomicMax(cell_, value_) host_kernel_most((cell_), (value_))
#define atomicAdd(cell_, value_) host_kernel_added((cell_), (value_))
#define PlatformDeviceGrid HostKernelGrid
#define platform_device_this_grid() HostKernelGrid()
#define platform_device_waited() host_kernel_waited()
#define platform_device_job_ran(threads_, ...) host_kernel_job_ran(__VA_ARGS__)
#define tessera_job_cells_in(cells_, from_, bytes_, cell_) host_kernel_room((from_), (bytes_), (cell_))
#define tessera_job_cells_room(cells_, bytes_, cell_) host_kernel_room(EMBED_NULL, (bytes_), (cell_))
#define tessera_job_cells_given(cells_) (s_host_kernel.given += 1u)
#define tessera_job_crossed_into(cell_, from_, bytes_) host_kernel_crossed((cell_), (from_), (bytes_))
#define tessera_job_crossed_out(into_, cell_, bytes_) host_kernel_crossed((into_), (cell_), (bytes_))
#define tessera_job_cleared(cell_, bytes_) host_kernel_cleared((cell_), (bytes_))
