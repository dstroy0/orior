// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// error_frame.h: the error codes, the ids of the parts that raise them, and the error frame with its checks. The
// bridges, the codecs and the engine report through the same frame, and so it lies below all of them
#ifndef ERROR_FRAME_H
#define ERROR_FRAME_H

#include "../../platform/platform.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

// the return of a call of a bridge, a codec or the engine that failed
#define ENGINE_ERROR (-1L)

#ifdef __cplusplus
extern "C"
{
#endif

    typedef enum
    {
        ENGINE_ERROR_NONE = 0,
        ENGINE_ERROR_REQUEST = 1,
        ENGINE_ERROR_RESOURCE = 2,
        ENGINE_ERROR_LOGIC = 3
    } EngineErrorType;

    typedef enum
    {
        ENGINE_MODULE_ENGINE = 0,
        ENGINE_MODULE_MAX_TREE = 1,
        ENGINE_MODULE_FLATTEN = 2,
        ENGINE_MODULE_DECIMAL_DOUBLE = 3,
        ENGINE_MODULE_UNIT_SWEEP = 4,
        ENGINE_MODULE_CYCLE = 5,
        ENGINE_MODULE_KEYMATH = 6,
        ENGINE_MODULE_KEY_SCHEDULE = 7,
        ENGINE_MODULE_RESIDUAL = 8,
        ENGINE_MODULE_GROW = 9,
        ENGINE_MODULE_KREP = 10,
        ENGINE_MODULE_COMPRESSION = 11,
        ENGINE_MODULE_TOWER = 12,
        ENGINE_MODULE_ENTROPY_HISTORY = 13,
        ENGINE_MODULE_ZIP = 14,
        ENGINE_MODULE_NPY = 15,
        ENGINE_MODULE_DICOM = 16,
        ENGINE_MODULE_OBSIGNATIO = 17,
        ENGINE_MODULE_TESSERA = 18,
        ENGINE_MODULE_PERIOD = 19,
        ENGINE_MODULE_QASM = 20,
        ENGINE_MODULE_NOISE_DETECTOR = 21,
        ENGINE_MODULE_INTERFACE = 23,
        ENGINE_MODULE_PARQUET = 24,
        ENGINE_MODULE_FITS = 25,
        ENGINE_MODULE_TIFF = 26,
        ENGINE_MODULE_ZARR = 27
    } EngineModule;

#if defined(_MSC_VER)
#include <intrin.h>
    extern const char __ImageBase;
#define ENGINE_IMAGE_BASE ((const void *)&__ImageBase)
#define ENGINE_RETURN_ADDRESS() ((const void *)_ReturnAddress())
#define ENGINE_NOINLINE __declspec(noinline)
// a header helper placed out of line: MSVC takes noinline on an inline function, and an unused plain static warns
#define ENGINE_NOINLINE_HELPER __declspec(noinline) static inline
#elif defined(__GNUC__)
// a PE image's linker names its base __ImageBase, as MSVC's does, and an ELF image's names its header __ehdr_start. The
// linker of macOS names the header of a Mach-O image __dso_handle
#if defined(_WIN32)
extern const char __ImageBase;
#define ENGINE_IMAGE_BASE ((const void *)&__ImageBase)
#elif defined(__APPLE__)
extern const char __dso_handle;
#define ENGINE_IMAGE_BASE ((const void *)&__dso_handle)
#else
extern const char __ehdr_start;
#define ENGINE_IMAGE_BASE ((const void *)&__ehdr_start)
#endif
#define ENGINE_RETURN_ADDRESS() ((const void *)__builtin_return_address(0))
#define ENGINE_NOINLINE __attribute__((noinline))
// a header helper placed out of line: gcc errors noinline on an inline function. It is a static marked unused
#define ENGINE_NOINLINE_HELPER __attribute__((noinline, unused)) static
#else
#error "the engine needs its image base, a return address and noinline from the compiler"
#endif

#define ENGINE_ERROR_FRAMES 16u

    // the record keeps the bytes of an address in a word
    EMBED_STATIC_ASSERT(EMBED_SIZEOF(const void *) <= EMBED_SIZEOF(embed_word),
                        "an address must fit the word of the record");

    typedef struct
    {
        EngineErrorType type;
        // the part of the engine that raised the error; C has no module keyword, and C++ reads it as a name here
        EngineModule module; // NOSONAR
        unsigned int site;
        int status;
        const void *execaddr;
        // The address of the object that the check was about, as a number. The object can be a local of a call that
        // returns before a reader gets the error. A number keeps the address and refers to no object
        embed_word evacaddr;
        const void *imagebase;
        unsigned int frame_count;
        const void *frames[ENGINE_ERROR_FRAMES];
    } EngineError;

    static inline void engine_error_raise(EngineError *error, EngineErrorType type, EngineModule module, // NOSONAR
                                          unsigned int site, int status, const void *execaddr, const void *evacaddr)
    {
        if (error->type == ENGINE_ERROR_NONE)
        {
            error->type = type;
            error->module = module;
            error->site = site;
            error->status = status;
            error->execaddr = execaddr;
            // The copy takes the bytes of the address. The record keeps a number, and an analyzer that follows a
            // pointer through a cast sees no reference to the object
            embed_word kept = 0u;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &kept, .src = &evacaddr, .bytes = EMBED_SIZEOF(evacaddr));
            error->evacaddr = kept;
            error->imagebase = ENGINE_IMAGE_BASE;
            error->frame_count = 0u;
        }
    }

    ENGINE_NOINLINE_HELPER int engine_error_check(int condition, EngineErrorType type, EngineModule module, // NOSONAR
                                                  unsigned int site, const void *evacaddr, EngineError *error)
    {
        if (condition == 0)
        {
            engine_error_raise(error, type, module, site, 0, ENGINE_RETURN_ADDRESS(), evacaddr);
        }
        return (condition != 0) ? 1 : 0;
    }

    ENGINE_NOINLINE_HELPER int engine_status_check(int status, EngineModule module, unsigned int site, // NOSONAR
                                                   const void *evacaddr, EngineError *error)
    {
        if (status != 0)
        {
            engine_error_raise(error, ENGINE_ERROR_RESOURCE, module, site, status, ENGINE_RETURN_ADDRESS(), evacaddr);
        }
        return (status == 0) ? 1 : 0;
    }

    ENGINE_NOINLINE_HELPER int engine_io_check(int condition, EngineModule module, unsigned int site, // NOSONAR
                                               const void *evacaddr, EngineError *error)
    {
        if (condition == 0)
        {
            engine_error_raise(error, ENGINE_ERROR_RESOURCE, module, site, platform_error_last(),
                               ENGINE_RETURN_ADDRESS(), evacaddr);
        }
        return (condition != 0) ? 1 : 0;
    }

    ENGINE_NOINLINE_HELPER void engine_error_frame(EngineError *error)
    {
        if ((error->type != ENGINE_ERROR_NONE) && (error->frame_count < ENGINE_ERROR_FRAMES))
        {
            error->frames[error->frame_count] = ENGINE_RETURN_ADDRESS();
            error->frame_count += 1u;
        }
    }

#ifdef __cplusplus
}
#endif

#endif
