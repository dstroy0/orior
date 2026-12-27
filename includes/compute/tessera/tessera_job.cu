// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_job.cu: the crossings of a job (tessera_job.h), each a host call of the platform (platform_device.h). The
// platform takes and gives back each cell through the take and the give of MMgr on the device. Its crossings are the
// only copies between the host and the device in the engine.
#include "tessera_job.h"

#include "../../platform/platform_device.h"

extern "C" int tessera_job_crossed_in(const void *bytes, unsigned long long count, unsigned int place, void **cell)
{
    return platform_device_room_taken(count, place, 1, cell) && platform_device_crossed_into(*cell, bytes, count);
}

extern "C" int tessera_job_cell_taken(unsigned long long count, unsigned int place, void **cell)
{
    return platform_device_room_taken(count, place, 1, cell);
}

extern "C" int tessera_job_persistent_taken(unsigned long long count, unsigned int place, void **cell)
{
    return platform_device_room_taken(count, place, 0, cell);
}

extern "C" int tessera_job_cleared(void *cell, unsigned long long count)
{
    return (count == 0ULL) || ((cell != EMBED_NULL) && platform_device_filled(cell, 0u, count));
}

extern "C" int tessera_job_copied(void *into, const void *from, unsigned long long count)
{
    return (count == 0ULL) ||
           ((into != EMBED_NULL) && (from != EMBED_NULL) && platform_device_copied(into, from, count));
}

extern "C" int tessera_job_crossed_into(void *cell, const void *bytes, unsigned long long count)
{
    return (count == 0ULL) || ((cell != EMBED_NULL) && platform_device_crossed_into(cell, bytes, count));
}

extern "C" int tessera_job_crossed_out(void *bytes, const void *cell, unsigned long long count)
{
    return (count == 0ULL) || ((cell != EMBED_NULL) && platform_device_crossed_out(bytes, cell, count));
}

extern "C" void tessera_job_given(void *cell, unsigned int place)
{
    platform_device_given(cell, place);
}

extern "C" int tessera_job_movable_grown(const void **cell, unsigned long long held, unsigned long long count,
                                         unsigned int place)
{
    // a growth to no bytes keeps the cell as it is
    if (count == 0ULL)
    {
        return 1;
    }
    const void *const grown = platform_device_movable_grown(*cell, (*cell != EMBED_NULL) ? held : 0ULL, count, place);
    *cell = (grown != EMBED_NULL) ? grown : *cell;
    return (grown != EMBED_NULL) ? 1 : 0;
}

extern "C" int tessera_job_movable_copied_out(void *into, const void *cell, unsigned long long count)
{
    return (count == 0ULL) || platform_device_movable_copied_out(into, cell, 0ULL, count);
}

extern "C" int tessera_job_movable_copied_in(const void *cell, const void *from, unsigned long long count)
{
    return (count == 0ULL) || platform_device_movable_copied_in(cell, 0ULL, from, count);
}

extern "C" void tessera_job_movable_given(const void *cell, unsigned int place)
{
    platform_device_movable_given(cell, place);
}

extern "C" void tessera_job_cells_begun(TesseraJobCells *cells, unsigned int place)
{
    cells->count = 0u;
    cells->place = place;
}

extern "C" int tessera_job_cells_listed(TesseraJobCells *cells, void *cell)
{
    if (cell == EMBED_NULL)
    {
        return 1;
    }
    if (cells->count >= TESSERA_JOB_CELLS_MAX)
    {
        return 0;
    }
    cells->cell[cells->count] = cell;
    cells->count += 1u;
    return 1;
}

extern "C" int tessera_job_cells_in(TesseraJobCells *cells, const void *bytes, unsigned long long count, void **cell)
{
    *cell = EMBED_NULL;
    return (cells->count < TESSERA_JOB_CELLS_MAX) && tessera_job_crossed_in(bytes, count, cells->place, cell) &&
           tessera_job_cells_listed(cells, *cell);
}

extern "C" int tessera_job_cells_room(TesseraJobCells *cells, unsigned long long count, void **cell)
{
    *cell = EMBED_NULL;
    return (cells->count < TESSERA_JOB_CELLS_MAX) && tessera_job_cell_taken(count, cells->place, cell) &&
           tessera_job_cells_listed(cells, *cell);
}

extern "C" void tessera_job_cells_given(TesseraJobCells *cells)
{
    while (cells->count > 0u)
    {
        cells->count -= 1u;
        tessera_job_given(cells->cell[cells->count], cells->place);
    }
}
