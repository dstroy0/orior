// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// The end of what host_kernel_begun.h defines, and the macros of the platform as they were before it.
#undef tessera_job_cleared
#undef tessera_job_crossed_out
#undef tessera_job_crossed_into
#undef tessera_job_cells_given
#undef tessera_job_cells_room
#undef tessera_job_cells_in
#undef platform_device_job_ran
#undef platform_device_waited
#undef platform_device_this_grid
#undef PlatformDeviceGrid
#undef atomicAdd
#undef atomicMax
#undef atomicMin
#undef threadIdx
#undef blockDim
#undef blockIdx
#undef __device__
#undef __CUDACC__
#pragma pop_macro("PLATFORM_DEVICE_LAUNCH")
#pragma pop_macro("PLATFORM_DEVICE_JOB_KERNEL")
#pragma pop_macro("PLATFORM_DEVICE_KERNEL")
