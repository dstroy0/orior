// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tools.c: a tool built where its binary is absent, or a source or a header of a folder that it reads is newer. The
// call compiles every object at once. It links the file definitions into every program that names them
#include "base/callback_cfg/callback_cfg.h"
#include "base/system_calls/query_calls.h"
#include "base/system_calls/query_internal.h"
#include "base/system_calls/query_loops.h"
#include "base/system_calls/system_calls.h"
#include "text/messages/messages.h"
#include "text/text.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "memoria_operor/memoria_operor.h"

typedef struct QueryToolsRootToolCCtx QueryToolsRootToolCCtx;
typedef struct QueryToolsSourceKnownCtx QueryToolsSourceKnownCtx;
typedef struct QueryToolsObjectNewestCtx QueryToolsObjectNewestCtx;
typedef struct QueryToolsRootToolSourcesCtx QueryToolsRootToolSourcesCtx;
typedef struct QueryToolsRootObjectsCtx QueryToolsRootObjectsCtx;
typedef struct QueryToolsRootCtx QueryToolsRootCtx;
typedef struct QueryToolsRootToolCtx QueryToolsRootToolCtx;
typedef struct QueryToolsCtx QueryToolsCtx;

#define QUERY_SOURCES_MAX 2048u

// the cellblock through the platform's unit, which a device link takes after MMgr's line (query_internal.h)
static const char *const s_query_device_cellblock[] = {"deps/base/includes/platform/platform_carcer.c", EMBED_NULL};

// The words that the link of each program ends with, after the words of the tool. Then the link words of a static
// program with threads, which the tool's own words hold
#if defined(_WIN32)
// the library that the address wait is in. The system gives the threads and has no POSIX threads library
static const char *const s_mmgr_link[] = {"-lsynchronization", EMBED_NULL};
static const char *const s_threads_link[] = {EMBED_NULL};
#elif defined(__linux__)
// a static image with no C library, as the build of the library links it
static const char *const s_mmgr_link[] = {"-nostdlib", "-static", EMBED_NULL};
static const char *const s_threads_link[] = {"-static", "-lpthread", EMBED_NULL};
#else
// the threads and the loader, which the platform calls
static const char *const s_mmgr_link[] = {"-lpthread", "-ldl", EMBED_NULL};
static const char *const s_threads_link[] = {"-static", "-lpthread", EMBED_NULL};
#endif

// Every C program that a loop runs, a row each. That is its sources, its includes, its language and
// flags, how it links, and the folders whose headers make it stale. Also the file definitions that every program of a
// run links. A pattern names one file, or the files of one folder by their extension with a star before it, from the
// top of the tree. A list of them ends at EMBED_NULL

// the sources of the file definitions, which every program of a run links (includes/file_defs)
static const char *const s_query_file_defs[] = {"deps/base/includes/file_defs/qry/writer/*.c",
                                                "deps/base/includes/platform/windows/windows_qry_run.c",
                                                "deps/base/includes/platform/posix/posix_qry_run.c",
                                                "deps/base/includes/text/parsers/line_read.c",
                                                "deps/base/includes/file_defs/qry/qry_read.c",
                                                "deps/base/includes/file_defs/ksg/ksg_seal.c",
                                                "deps/base/includes/file_defs/ksg/ksg_writing.c",
                                                "deps/base/includes/text/parsers/who.c",
                                                "deps/base/includes/file_defs/table_text/table_text.c",
                                                "deps/base/includes/file_defs/krep/krep_records/*.c",
                                                "includes/file_defs/kfile_lines/kfile_lines.c",
                                                "deps/base/includes/text/file_paging/file_paging_edit.c",
                                                "deps/base/includes/text/file_paging/file_paging_index.c",
                                                "deps/base/includes/text/file_paging/file_paging_lines.c",
                                                "includes/file_defs/kqr/kqr_record/*.c",
                                                "includes/file_defs/ksc/ksc.c",
                                                "includes/file_defs/kdm/kdm.c",
                                                "includes/file_defs/krf/krf.c",
                                                EMBED_NULL};

// MMgr, which every program of the tree writes, copies, compares and scans its text through. Its modules' sources,
// each folder's, and of impensa_ancorae_acus's profiles, each a source of its own. Of those profiles, MMgr's build
// takes generic where nothing names another
static const char *const s_query_mmgr[] = {
    "deps/mmgr/src/ascii_persona_bitorum/*.c", "deps/mmgr/src/bitorum_introitus_exitus/*.c",
    "deps/mmgr/src/cellularum_laboro/*.c", "deps/mmgr/src/clz/*.c", "deps/mmgr/src/endian/*.c",
    "deps/mmgr/src/fractio/*.c",
    // the cellblock through the platform's unit, which leaves out the weak table of no owners (platform_carcer.c)
    "deps/mmgr/src/impensa_ancorae_acus/impensa_ancorae_acus.c",
    "deps/mmgr/src/impensa_ancorae_acus/impensa_ancorae_acus_generic.c",
    "deps/base/includes/platform/platform_carcer.c", "deps/mmgr/src/memoria_anularis/*.c",
    "deps/mmgr/src/memoria_externa/*.c", "deps/mmgr/src/memoria_operor/*.c", "deps/mmgr/src/memoria_vector/*.c",
    "deps/mmgr/src/memoriam_praetereo/*.c", "deps/mmgr/src/numeros_scribo/*.c",
    "deps/mmgr/src/octetus_introitus_exitus/*.c", "deps/mmgr/src/proximus_operor/*.c", "deps/mmgr/src/spatium/*.c",
    "deps/mmgr/src/transformo/*.c", "deps/mmgr/src/verba_scribo/*.c", "deps/mmgr/src/verbum_scrutor/*.c",
    // the platform: main and the process stage, the pool, and the calls into the system. It defines the host's
    // address wait, wake and clock, which the turnstiles of LocusCarcerum sleep, wake and stamp through. Every program
    // defines program_main and no main
    "deps/base/includes/platform/platform_process.c", "deps/base/includes/platform/platform_pool.c",
    "deps/base/includes/platform/platform_file.c", "deps/base/includes/platform/windows/platform_windows.c",
    "deps/base/includes/platform/posix/platform_posix.c", "deps/base/includes/platform/posix/linux/platform_linux.c",
    "deps/base/includes/platform/posix/macos/platform_macos.c", "deps/base/includes/platform/platform_shared.c",
    // The calls of the kernel with no C library. On Linux, also the entry of the image and its thread storage
    // (linux_runtime.c), as each program links. On macOS the same calls go through libSystem
    // (macos_calls.c). Each file compiles to nothing on the other system
    "deps/base/includes/platform/posix/posix_kernel_shared.c", "deps/base/includes/platform/posix/posix_resolver.c",
    "deps/base/includes/platform/posix/posix_zone.c", "deps/base/includes/platform/posix/linux/linux_calls.c",
    "deps/base/includes/platform/posix/linux/linux_socket_calls.c",
    "deps/base/includes/platform/posix/linux/linux_process_calls.c",
    "deps/base/includes/platform/posix/linux/linux_terminal_calls.c",
    "deps/base/includes/platform/posix/linux/linux_runtime.c", "deps/base/includes/platform/posix/macos/macos_calls.c",
#if defined(__linux__)
    // the four calls of memory that the compiler emits, from MMgr, since a program of Linux links no C library
    "deps/mmgr/src/config/mmgr_string_shim.c",
#endif
    EMBED_NULL};

// the folders the file definitions' headers are in beyond their sources' own
static const char *const s_query_file_defs_headers[] = {"includes/file_defs", "deps/base/includes/text/parsers",
                                                        "src/cu/transpiler/lstar/protocol", EMBED_NULL};

// the includes of orior and of each dep, from which an include names a header by its path
static const char *const s_tree_includes[] = {"includes",           "deps/base/includes",    "deps/window/includes",
                                              "deps/arto/includes", "deps/tessera/includes", EMBED_NULL};

// the interface every program that starts a probe links
static const char *const s_interface[] = {"src/cu/transpiler/lstar/interface/lstar_interface.c",
                                          "includes/platform/windows/windows_probe.c",
                                          "includes/platform/posix/posix_probe.c",
                                          "deps/base/includes/platform/windows/platform_windows_programs.c",
                                          "deps/base/includes/platform/posix/platform_posix_programs.c",
                                          "deps/base/includes/platform/posix/linux/platform_linux_programs.c",
                                          "deps/base/includes/platform/posix/macos/platform_macos_programs.c",
                                          "src/cu/transpiler/lstar/interface/interface_names.c",
                                          EMBED_NULL};

// the code generator, compiled as C++, and the sources every reader of it skips
static const char *const s_codegen[] = {"src/cu/transpiler/rmc/*.cu", "includes/file_defs/krs/ruleset_flat/*.cu",
                                        EMBED_NULL};

static const char *const s_codegen_skipped[] = {"asm_printer_", "codegen", EMBED_NULL};

static const char *const s_c11[] = {"-std=c11", "-O2", "-Wall", "-Wextra", EMBED_NULL};

static const char *const s_c11_plain[] = {"-std=c11", "-O2", "-Wall", EMBED_NULL};

// A C++ unit calls MMgr through designated initializers, and the members it does not name are 0 by the contract of
// each Cfg. The g++ compiler warns on each such member where C does not, and the C++ flags turn that warning off
static const char *const s_cxx17[] = {"-std=c++17", "-O2", "-Wall", "-Wextra", "-Wno-missing-field-initializers",
                                      EMBED_NULL};

static const char *const s_cxx17_plain[] = {"-std=c++17", "-O2", "-Wall", EMBED_NULL};

// the seal of the tessera daemon, which builds as C++20 on the host
static const char *const s_cxx20[] = {"-std=c++20", "-O2", "-Wall", "-Wno-missing-field-initializers", EMBED_NULL};

static const char *const s_none[] = {EMBED_NULL};

static const char *const s_engine[] = {"src/cu/engine", EMBED_NULL};

static const char *const s_static[] = {"-static", EMBED_NULL};

static const char *const s_bus_clock[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/bus_clock.c",
                                          "includes/platform/windows/windows_mmio_read.c",
                                          "src/cu/transpiler/lstar/protocol/query/query_put.c", EMBED_NULL};

static const char *const s_bus_clock_headers[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding",
                                                  "src/cu/transpiler/lstar/protocol/query", EMBED_NULL};

static const char *const s_qry_writer[] = {"deps/base/includes/file_defs/qry/qry_writer.c",
                                           "deps/base/includes/file_defs/qry/qry_writer_files.c",
                                           "deps/base/includes/file_defs/qry/writer/*.c",
                                           "deps/base/includes/platform/windows/windows_qry_run.c",
                                           "deps/base/includes/platform/posix/posix_qry_run.c",
                                           "deps/base/includes/file_defs/qry/qry_read.c",
                                           "deps/base/includes/file_defs/ksg/ksg_seal.c",
                                           "deps/base/includes/file_defs/ksg/ksg_writing.c",
                                           EMBED_NULL};

static const char *const s_protocol[] = {"src/cu/transpiler/lstar/protocol", EMBED_NULL};

// The client of the tessera daemon that a program of the part links, and its seal that hashes the signum of a job.
// Then the link of the platform that joins the daemon, and the programs of the platform that start the daemon where
// none runs
static const char *const s_tessera_client[] = {"deps/tessera/includes/compute/tessera/tessera_client_socket.c",
                                               "deps/tessera/includes/compute/tessera/tessera_client_jobs.c",
                                               "deps/tessera/includes/compute/tessera/tessera_paths.c",
                                               "deps/tessera/includes/compute/tessera/tessera_frame.c",
                                               "deps/tessera/includes/compute/tessera/tessera_self.c",
                                               "deps/tessera/includes/compute/tessera/windows_tessera_link.c",
                                               "deps/tessera/includes/compute/tessera/posix_tessera_link.c",
                                               "deps/base/includes/platform/windows/platform_windows_programs.c",
                                               "deps/base/includes/platform/posix/platform_posix_programs.c",
                                               "deps/base/includes/platform/posix/linux/platform_linux_programs.c",
                                               "deps/base/includes/platform/posix/macos/platform_macos_programs.c",
                                               EMBED_NULL};

static const char *const s_tessera_seal[] = {"deps/base/includes/codecs/obsignatio/obsignatio_hash.cu",
                                             "deps/tessera/includes/compute/tessera/obsignatio_seal.cu", EMBED_NULL};

// The platform of the device and the job interface of tessera, which nvcc compiles in two passes. Then the defaults of
// the settings of the device, a unit of C on the host alone (exact_types_device_line)
static const char *const s_device_platform[] = {"deps/base/includes/platform/platform_device.cu",
                                                "deps/tessera/includes/compute/tessera/tessera_job.cu", EMBED_NULL};

static const char *const s_device_defaults[] = {"deps/base/includes/platform/platform_device_defaults.c", EMBED_NULL};

static const char *const s_cubin_run[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_run.c",
                                          "src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_run/*.c",
                                          "includes/platform/windows/windows_mmio_read.c",
                                          "includes/platform/windows/windows_driver_events.c",
                                          "includes/platform/posix/posix_driver_events.c",
                                          "src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe/*.c",
                                          "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_read.c",
                                          "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/choices.c",
                                          "src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_write.c",
                                          "src/cu/transpiler/vendor_bin_layouts/container_write.c",
                                          "src/cu/transpiler/vendor_bin_layouts/container_pattern.c",
                                          "src/cu/transpiler/vendor_bin_layouts/container_layout.c",
                                          "src/cu/transpiler/vendor_bin_layouts/nvidia/sass_assemble/*.c",
                                          "src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine/*.c",
                                          EMBED_NULL};

static const char *const s_cubin_listing[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_listing.c",
                                              "src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_listing/*.c",
                                              "src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_write.c",
                                              "src/cu/transpiler/vendor_bin_layouts/container_write.c",
                                              "src/cu/transpiler/vendor_bin_layouts/container_pattern.c",
                                              "src/cu/transpiler/vendor_bin_layouts/container_layout.c",
                                              EMBED_NULL};

static const char *const s_stick_query[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/measuring_stick_query.c",
                                            "src/cu/transpiler/vendor_bin_layouts/nvidia/measuring_stick_query/*.c",
                                            "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_read.c",
                                            "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/choices.c",
                                            "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_print.c",
                                            EMBED_NULL};

static const char *const s_pthread_c[] = {"-std=c11", "-O2", "-Wall", "-Wextra", "-pthread", EMBED_NULL};

static const char *const s_pthread[] = {"-pthread", EMBED_NULL};

static const char *const s_khw_learn[] = {"src/cu/transpiler/lstar/protocol/khw_learn/*.c",
                                          "includes/file_defs/khw/khw_write/*.c",
                                          "includes/file_defs/vendor_writer_run.c",
                                          "src/cu/transpiler/lstar/protocol/teacher/run_channel/*.c",
                                          "src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe/constant.c",
                                          "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_read.c",
                                          "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/choices.c",
                                          "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_print.c",
                                          "src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine/schedule.c",
                                          "src/cu/transpiler/lstar/protocol/overseer/*.c",
                                          "src/cu/transpiler/lstar/protocol/query/answer_read.c",
                                          "src/cu/transpiler/lstar/protocol/gate/survivors.c",
                                          "src/cu/transpiler/lstar/protocol/order/scheduler.c",
                                          "src/cu/transpiler/vendor_bin_layouts/container_layout.c",
                                          EMBED_NULL};

static const char *const s_khw_learn_headers[] = {
    "src/cu/transpiler/lstar/protocol/teacher", "src/cu/transpiler/lstar/protocol/query",
    "src/cu/transpiler/lstar/protocol/gate", "src/cu/transpiler/lstar/protocol/order", EMBED_NULL};

static const char *const s_khw_machine_write[] = {"includes/file_defs/khw/khw_machine_write.c",
                                                  "includes/file_defs/khw/khw_machine_write/*.c",
                                                  "src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_write.c",
                                                  "src/cu/transpiler/vendor_bin_layouts/container_write.c",
                                                  "src/cu/transpiler/vendor_bin_layouts/container_pattern.c",
                                                  "src/cu/transpiler/vendor_bin_layouts/container_layout.c",
                                                  "src/cu/transpiler/vendor_bin_layouts/nvidia/sass_assemble/*.c",
                                                  "src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine/*.c",
                                                  "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_read.c",
                                                  "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/choices.c",
                                                  EMBED_NULL};

static const char *const s_sass_listing_seeds[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/sass_listing_seeds.c",
                                                   "src/cu/transpiler/vendor_bin_layouts/nvidia/sass_listing_seeds/*.c",
                                                   "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_read.c",
                                                   "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/choices.c",
                                                   "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/seed.c",
                                                   "deps/base/includes/text/parsers/line_read.c",
                                                   EMBED_NULL};

static const char *const s_krs_write[] = {"includes/file_defs/krs/krs_write.c", "includes/file_defs/krs/krs_write/*.c",
                                          "includes/file_defs/vendor_writer_run.c", EMBED_NULL};

// the word web and the precepts the words go over
static const char *const s_rmc[] = {"src/cu/transpiler/rmc", EMBED_NULL};

static const char *const s_gsm_write[] = {"includes/file_defs/gsm/gsm_write.c",
                                          "includes/file_defs/vendor_writer_run.c", EMBED_NULL};

static const char *const s_member_c[] = {"deps/base/includes/file_defs/qry/writer/*.c",
                                         "deps/base/includes/platform/windows/windows_qry_run.c",
                                         "deps/base/includes/platform/posix/posix_qry_run.c",
                                         "deps/base/includes/file_defs/qry/qry_read.c",
                                         "deps/base/includes/file_defs/ksg/ksg_seal.c",
                                         "deps/base/includes/file_defs/ksg/ksg_writing.c",
                                         EMBED_NULL};

// The regular expressions that the table's tools read their texts by (table_regexp.h). The tools take their cells from
// table_regexp_cells.c. The CLI has regexp_cells.c for its own pool, and that file is not in this list
static const char *const s_regexp_c[] = {"deps/base/includes/text/regexp/regexp_atoms.c",
                                         "deps/base/includes/text/regexp/regexp_characters.c",
                                         "deps/base/includes/text/regexp/regexp_match.c",
                                         "deps/base/includes/text/regexp/regexp_names.c",
                                         "deps/base/includes/text/regexp/regexp_read.c",
                                         "deps/base/includes/text/regexp/regexp_walk.c",
                                         "src/cu/transpiler/lstar/protocol/table/table_regexp_cells.c",
                                         EMBED_NULL};

static const char *const s_klq_write[] = {"includes/file_defs/klq/klq_write/klq_write.cu", EMBED_NULL};

static const char *const s_klq_includes[] = {"src/cu/engine", "src/cu/transpiler/rmc",
                                             "deps/base/includes/text/parsers", "src/cu/transpiler/lstar/protocol",
                                             EMBED_NULL};

static const char *const s_klq_write_headers[] = {"src/cu/transpiler/lstar/protocol",
                                                  "src/cu/transpiler/lstar/protocol/table", EMBED_NULL};

static const char *const s_klq_identity_c[] = {"src/cu/transpiler/lstar/protocol/teacher/run_channel/*.c",
                                               "src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe/constant.c",
                                               "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_read.c",
                                               "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/choices.c",
                                               "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_print.c",
                                               "src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine/schedule.c",
                                               "src/cu/transpiler/lstar/protocol/overseer/*.c",
                                               "src/cu/transpiler/lstar/protocol/gate/chain_build.c",
                                               "src/cu/transpiler/lstar/protocol/gate/descent_placed.c",
                                               "includes/compute/instrument/orior/orior_core.c",
                                               "includes/compute/instrument/orior/orior_field.c",
                                               "includes/compute/instrument/orior/orior_steer.c",
                                               "includes/compute/instrument/orior/orior_steer_count.c",
                                               "includes/compute/instrument/orior/orior_steer_plan.c",
                                               "includes/compute/instrument/orior/scan.c",
                                               "deps/base/includes/base/exact_types/integers/exact_integer_add.c",
                                               "deps/base/includes/base/exact_types/integers/exact_integer_limbs.c",
                                               "deps/base/includes/base/exact_types/integers/exact_integer_multiply.c",
                                               "deps/base/includes/base/exact_types/integers/exact_integer_divide.c",
                                               "deps/base/includes/base/exact_types/integers/exact_integer_gcd.c",
                                               "deps/base/includes/base/exact_types/integers/exact_integer_decimal.c",
                                               "deps/base/includes/base/exact_types/integers/exact_integer_hash.c",
                                               EMBED_NULL};

static const char *const s_klq_identity_cxx[] = {"src/cu/transpiler/lstar/protocol/table/klq_identity.cu",
                                                 "src/cu/transpiler/lstar/protocol/table/identity/*.cu",
                                                 "includes/file_defs/klq/query_trace.cu", EMBED_NULL};

static const char *const s_klq_identity_includes[] = {"src/cu/engine",
                                                      "src/cu/transpiler/rmc",
                                                      "deps/base/includes/text/parsers",
                                                      "src/cu/transpiler/lstar/protocol",
                                                      "src/cu/transpiler/lstar/protocol/table",
                                                      "includes/compute/instrument/orior",
                                                      "deps/base/includes/base/exact_types/integers",
                                                      EMBED_NULL};

static const char *const s_klq_identity_headers[] = {"src/cu/transpiler/lstar/protocol",
                                                     "src/cu/transpiler/lstar/protocol/teacher", EMBED_NULL};

static const char *const s_klq_decoder_cxx[] = {"src/cu/transpiler/lstar/protocol/table/klq_decoder.cu",
                                                "src/cu/transpiler/lstar/protocol/table/decoder/*.cu",
                                                "includes/file_defs/klq/query_trace.cu", EMBED_NULL};

static const char *const s_klq_decoder_includes[] = {"src/cu/transpiler/lstar/protocol/table",
                                                     "deps/base/includes/text/parsers",
                                                     "src/cu/transpiler/lstar/protocol", EMBED_NULL};

static const char *const s_tables_funnel[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/tables/tables_funnel.c",
                                              "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/funnel.c",
                                              "deps/base/includes/text/parsers/line_read.c", EMBED_NULL};

static const char *const s_tables_read[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/tables/tables_read.c",
                                            "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_read.c",
                                            "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/choices.c",
                                            "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_print.c",
                                            "src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe/constant.c",
                                            "deps/base/includes/text/parsers/line_read.c",
                                            EMBED_NULL};

static const char *const s_tables_read_headers[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/tables",
                                                    "src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe",
                                                    EMBED_NULL};

static const char *const s_kdecode[] = {"src/cu/transpiler/lstar/protocol/kdecode/kdecode.c", EMBED_NULL};

static const char *const s_kdecode_headers[] = {"src/cu/transpiler/lstar/protocol/kdecode/orior_kdecode",
                                                "src/cu/transpiler/lstar/protocol", "includes/file_defs/kqr",
                                                EMBED_NULL};

static const char *const s_stick_read[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/measuring_stick_read.c",
                                           EMBED_NULL};

static const char *const s_stick_engine_c[] = {
    "src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine/*.c",
    "src/cu/transpiler/vendor_bin_layouts/nvidia/sass_assemble/*.c",
    "src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/interface_sass_probe_class.c",
    "deps/base/includes/base/exact_types/integers/exact_integer_add.c",
    "deps/base/includes/base/exact_types/integers/exact_integer_limbs.c",
    "deps/base/includes/base/exact_types/integers/exact_integer_multiply.c",
    "deps/base/includes/base/exact_types/integers/exact_integer_divide.c",
    "deps/base/includes/base/exact_types/integers/exact_integer_gcd.c",
    "deps/base/includes/base/exact_types/integers/exact_integer_decimal.c",
    "deps/base/includes/base/exact_types/integers/exact_integer_hash.c",
    EMBED_NULL};

static const char *const s_stick_engine_keys[] = {"src/cu/engine/analysis/keymath/keymath.cu",
                                                  "src/cu/engine/analysis/key_schedule/key_schedule.cu", EMBED_NULL};

static const char *const s_stick_engine_targets[] = {
    "src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/cu_target.cu",
    "src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/sass_target.cu", EMBED_NULL};

static const char *const s_stick_engine_tool[] = {
    "src/cu/transpiler/vendor_bin_layouts/nvidia/measuring_stick_engine.cpp", EMBED_NULL};

static const char *const s_stick_engine_includes[] = {"src/cu/engine",
                                                      "deps/base/includes/codecs/crc",
                                                      "src/cu/engine/analysis/cycle",
                                                      "src/cu/transpiler/rmc",
                                                      "deps/base/includes/text/parsers",
                                                      "src/cu/engine/analysis/keymath",
                                                      "src/cu/engine/analysis/key_schedule",
                                                      "deps/base/includes/base/exact_types/integers",
                                                      "src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding",
                                                      "utils/test/src/cu/engine/analysis/cycle",
                                                      "src/cu/transpiler/lstar/interface",
                                                      EMBED_NULL};

static const char *const s_stick_engine_headers[] = {"utils/test/src/cu/transpiler/lstar/interface",
                                                     "src/cu/transpiler/lstar/interface", EMBED_NULL};

// every tool, the last one's name EMBED_NULL
static const QueryTool s_query_tools[] = {{"orior_bus_clock",
                                           {s_bus_clock, EMBED_NULL},
                                           {EMBED_NULL},
                                           s_none,
                                           1,
                                           s_none,
                                           s_none,
                                           s_c11,
                                           s_none,
                                           s_none,
                                           s_bus_clock_headers},
                                          {"orior_qry_writer",
                                           {s_qry_writer, EMBED_NULL},
                                           {EMBED_NULL},
                                           s_none,
                                           0,
                                           s_none,
                                           s_none,
                                           s_c11,
                                           s_none,
                                           s_none,
                                           s_protocol},
                                          {"orior_cubin_run",
                                           {s_cubin_run, s_tessera_client, s_device_defaults, EMBED_NULL},
                                           {s_tessera_seal, EMBED_NULL},
                                           s_none,
                                           1,
                                           s_none,
                                           s_none,
                                           s_c11_plain,
                                           s_cxx20,
                                           s_none,
                                           s_none,
                                           s_device_platform},
                                          {"orior_cubin_listing",
                                           {s_cubin_listing, s_interface, EMBED_NULL},
                                           {EMBED_NULL},
                                           s_none,
                                           1,
                                           s_none,
                                           s_engine,
                                           s_c11,
                                           s_none,
                                           s_none,
                                           s_none},
                                          {"orior_measuring_stick_query",
                                           {s_stick_query, s_interface, EMBED_NULL},
                                           {EMBED_NULL},
                                           s_none,
                                           1,
                                           s_none,
                                           s_engine,
                                           s_pthread_c,
                                           s_none,
                                           s_pthread,
                                           s_none},
                                          {"orior_khw_learn",
                                           {s_khw_learn, s_interface, EMBED_NULL},
                                           {EMBED_NULL},
                                           s_none,
                                           1,
                                           s_none,
                                           s_engine,
                                           s_c11,
                                           s_none,
                                           s_none,
                                           s_khw_learn_headers},
                                          {"orior_khw_machine_write",
                                           {s_khw_machine_write, EMBED_NULL},
                                           {EMBED_NULL},
                                           s_none,
                                           1,
                                           s_none,
                                           s_none,
                                           s_c11_plain,
                                           s_none,
                                           s_none,
                                           s_none},
                                          {"orior_sass_listing_seeds",
                                           {s_sass_listing_seeds, s_member_c, EMBED_NULL},
                                           {EMBED_NULL},
                                           s_none,
                                           0,
                                           s_none,
                                           s_none,
                                           s_c11,
                                           s_none,
                                           s_none,
                                           s_none},
                                          {"orior_krs_write",
                                           {s_krs_write, s_interface, EMBED_NULL},
                                           {EMBED_NULL},
                                           s_none,
                                           1,
                                           s_none,
                                           s_engine,
                                           s_c11,
                                           s_none,
                                           s_none,
                                           s_rmc},
                                          {"orior_gsm_write",
                                           {s_gsm_write, s_interface, EMBED_NULL},
                                           {EMBED_NULL},
                                           s_none,
                                           1,
                                           s_none,
                                           s_engine,
                                           s_c11,
                                           s_none,
                                           s_none,
                                           s_none},
                                          {"orior_klq_write",
                                           {s_member_c, EMBED_NULL},
                                           {s_codegen, s_klq_write, EMBED_NULL},
                                           s_none,
                                           0,
                                           s_codegen_skipped,
                                           s_klq_includes,
                                           s_c11,
                                           s_cxx17,
                                           s_static,
                                           s_klq_write_headers},
                                          {"orior_klq_identity",
                                           {s_klq_identity_c, s_interface, s_regexp_c, EMBED_NULL},
                                           {s_codegen, s_klq_identity_cxx, EMBED_NULL},
                                           s_none,
                                           1,
                                           s_codegen_skipped,
                                           s_klq_identity_includes,
                                           s_c11,
                                           s_cxx17,
                                           s_static,
                                           s_klq_identity_headers},
                                          {"orior_klq_decoder",
                                           {s_member_c, s_regexp_c, EMBED_NULL},
                                           {s_klq_decoder_cxx, EMBED_NULL},
                                           s_none,
                                           0,
                                           s_none,
                                           s_klq_decoder_includes,
                                           s_c11,
                                           s_cxx17,
                                           s_static,
                                           s_protocol},
                                          {"orior_tables_funnel",
                                           {s_tables_funnel, s_member_c, EMBED_NULL},
                                           {EMBED_NULL},
                                           s_none,
                                           0,
                                           s_none,
                                           s_none,
                                           s_c11,
                                           s_none,
                                           s_none,
                                           s_none},
                                          {"orior_tables_read",
                                           {s_tables_read, s_member_c, EMBED_NULL},
                                           {EMBED_NULL},
                                           s_none,
                                           0,
                                           s_none,
                                           s_none,
                                           s_c11,
                                           s_none,
                                           s_none,
                                           s_tables_read_headers},
                                          {"orior_kdecode",
                                           {s_kdecode, EMBED_NULL},
                                           {EMBED_NULL},
                                           s_none,
                                           1,
                                           s_none,
                                           s_none,
                                           s_c11,
                                           s_none,
                                           s_none,
                                           s_kdecode_headers},
                                          {"orior_measuring_stick_read",
                                           {s_stick_read, EMBED_NULL},
                                           {EMBED_NULL},
                                           s_none,
                                           1,
                                           s_none,
                                           s_none,
                                           s_c11,
                                           s_none,
                                           s_none,
                                           s_none},
                                          {"orior_measuring_stick_engine",
                                           {s_stick_engine_c, s_regexp_c, EMBED_NULL},
                                           {s_stick_engine_keys, s_codegen, s_stick_engine_targets, EMBED_NULL},
                                           s_stick_engine_tool,
                                           1,
                                           s_codegen_skipped,
                                           s_stick_engine_includes,
                                           s_c11,
                                           s_cxx17_plain,
                                           s_threads_link,
                                           s_stick_engine_headers},
                                          {EMBED_NULL,
                                           {EMBED_NULL},
                                           {EMBED_NULL},
                                           EMBED_NULL,
                                           0,
                                           EMBED_NULL,
                                           EMBED_NULL,
                                           EMBED_NULL,
                                           EMBED_NULL,
                                           EMBED_NULL,
                                           EMBED_NULL}};

static const QueryTool *query_tool_by_name(const QueryToolsCtx *args);
// the files `patterns` name under `root` put after those `found` contains, in the order of the patterns and sorted
// within one: the count after
static unsigned int query_sources(const QueryToolsRootCtx *args);
// every source of `tool` listed afresh, each count written; and every list of sources and the objects given back
static void query_every_source(const QueryToolsRootToolCCtx *args);
void query_every_source_free(void);
static unsigned long long query_newest_header_get(const QueryToolsRootToolSourcesCtx *args);
// The time of the newest file that the dependency file `<object>.d` lists into `newest`. The compiler writes that file
// beside the object as it compiles it. 1, or 0 where the file is not there or a file that it lists is not there
static int query_depends_newest(const QueryToolsObjectNewestCtx *args);
static int query_fresh(const QueryToolsSourceKnownCtx *args);
static int query_stale(const QueryToolsRootToolCtx *args);
static void query_object_get(const QueryToolsRootObjectsCtx *args);

struct QueryToolsRootToolCCtx
{
    const char *root;
    const QueryTool *tool;
    unsigned int *c;
    unsigned int *cxx;
    unsigned int *tools;
};

struct QueryToolsSourceKnownCtx
{
    int source_known;
    unsigned long long source;
    int object_known;
    unsigned long long object;
    int depends_known;
    unsigned long long depends;
};

struct QueryToolsObjectNewestCtx
{
    const char *object;
    unsigned long long *newest;
};

struct QueryToolsRootToolSourcesCtx
{
    const char *root;
    const QueryTool *tool;
    char (*sources)[QUERY_PATH_MAX_LEN];
    unsigned int count;
};

struct QueryToolsRootObjectsCtx
{
    const char *root;
    const char *objects;
    const char *source_text;
    char *object_capacity;
};

struct QueryToolsRootCtx
{
    const char *root;
    const char *const *patterns;
    QueryPaths *found;
};

struct QueryToolsRootToolCtx
{
    const char *root;
    const QueryTool *tool;
    const char *binary;
};

struct QueryToolsCtx
{
    const char *name;
};

typedef struct
{
    const QueryTool *(*tool_by_name)(const QueryToolsCtx *args);
} QueryToolsNs;
EMBED_TABLE_LAYOUT(QueryToolsNs, tool_by_name);
EMBED_TABLE_STORAGE QueryToolsNs query_tools_internal EMBED_UNUSED = {
    .tool_by_name = query_tool_by_name,
};

typedef struct
{
    unsigned int (*sources)(const QueryToolsRootCtx *args);
} QueryToolsRootNs;
EMBED_TABLE_LAYOUT(QueryToolsRootNs, sources);
EMBED_TABLE_STORAGE QueryToolsRootNs query_tools_root_internal EMBED_UNUSED = {
    .sources = query_sources,
};

typedef struct
{
    void (*every_source)(const QueryToolsRootToolCCtx *args);
} QueryToolsRootToolCNs;
EMBED_TABLE_LAYOUT(QueryToolsRootToolCNs, every_source);
EMBED_TABLE_STORAGE QueryToolsRootToolCNs query_tools_root_tool_c_internal EMBED_UNUSED = {
    .every_source = query_every_source,
};

typedef struct
{
    unsigned long long (*newest_header_get)(const QueryToolsRootToolSourcesCtx *args);
} QueryToolsRootToolSourcesNs;
EMBED_TABLE_LAYOUT(QueryToolsRootToolSourcesNs, newest_header_get);
EMBED_TABLE_STORAGE QueryToolsRootToolSourcesNs query_tools_root_tool_sources_internal EMBED_UNUSED = {
    .newest_header_get = query_newest_header_get,
};

typedef struct
{
    int (*fresh)(const QueryToolsSourceKnownCtx *args);
} QueryToolsSourceKnownNs;
EMBED_TABLE_LAYOUT(QueryToolsSourceKnownNs, fresh);
EMBED_TABLE_STORAGE QueryToolsSourceKnownNs query_tools_source_known_internal EMBED_UNUSED = {
    .fresh = query_fresh,
};

typedef struct
{
    int (*depends_newest)(const QueryToolsObjectNewestCtx *args);
} QueryToolsObjectNewestNs;
EMBED_TABLE_LAYOUT(QueryToolsObjectNewestNs, depends_newest);
EMBED_TABLE_STORAGE QueryToolsObjectNewestNs query_tools_object_newest_internal EMBED_UNUSED = {
    .depends_newest = query_depends_newest,
};

typedef struct
{
    int (*stale)(const QueryToolsRootToolCtx *args);
} QueryToolsRootToolNs;
EMBED_TABLE_LAYOUT(QueryToolsRootToolNs, stale);
EMBED_TABLE_STORAGE QueryToolsRootToolNs query_tools_root_tool_internal EMBED_UNUSED = {
    .stale = query_stale,
};

typedef struct
{
    void (*object_get)(const QueryToolsRootObjectsCtx *args);
} QueryToolsRootObjectsNs;
EMBED_TABLE_LAYOUT(QueryToolsRootObjectsNs, object_get);
EMBED_TABLE_STORAGE QueryToolsRootObjectsNs query_tools_root_objects_internal EMBED_UNUSED = {
    .object_get = query_object_get,
};

// a tool's sources, each list sorted within a pattern, and their objects
static QueryPaths s_query_c_sources;

static QueryPaths s_query_cxx_sources;

static QueryPaths s_query_tool_sources;

static QueryPaths s_query_objects;

int query_paths_alloc(const QueryPathsCtx *args)
{
    g_platform_guard->buf_release(args->paths->path, g_query_owner);
    *args->paths = (QueryPaths){EMBED_NULL, 0u, 0u};
    // The process keeps the list until the next read of it: the persistent tier
    args->paths->path =
        g_platform_guard->persistent_buf_alloc((unsigned long long)args->count * QUERY_PATH_MAX_LEN, g_query_owner);
    args->paths->capacity = (args->paths->path != EMBED_NULL) ? args->count : 0u;
    return args->paths->path != EMBED_NULL;
}

// What a folder's walk for one pattern records: the folder, the wanted extension, and the list that it adds to. Also
// where this pattern's files begin in it
typedef struct
{
    const char *folder;
    const char *extension;
    QueryPaths *found;
    unsigned int first;
} QuerySourceWalk;

typedef struct
{
    const char *name;
    const char *extension;
    const char *one;
    const char *other;
    const char *const *skip;
    const char *path;
    const char *folder;
    char *folder_out;
    const char *text;
    unsigned long long size;
} ToolsCtx;
// the base name `name` ends in `.extension`
EMBED_INLINE int query_extension_is(const ToolsCtx *args)
{
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    const embed_word required = cellul.len(&(CatenaFinitaCfg){.src = args->extension, .cap = POOL_BYTES});
    return (length > (required + 1u)) && (args->name[length - required - 1u] == '.') &&
           cellul.eq(&(CatenaFinitaCfg){
               .src = args->name + length - required, .other = args->extension, .cap = required + 1u});
}

// 1 where the path `one` sorts after the path `other`, byte by byte, a path before every longer one it begins
EMBED_INLINE int query_path_after(const ToolsCtx *args)
{
    const char *other = args->other;
    // through `one`'s terminator: a path that begins the other ends first, and its terminator orders it first
    const embed_word bytes = cellul.len(&(CatenaFinitaCfg){.src = args->one, .cap = QUERY_PATH_MAX_LEN}) + 1u;
    return memor.cmp(&(MemoriaCfg){.src = args->one, .other = other, .bytes = bytes}) > 0;
}

static void query_source_walk(const EachNameIsFolderCfg *args)
{
    const char *name = args->name;
    QuerySourceWalk *const walk = (QuerySourceWalk *)args->context;
    QueryPaths *const found = walk->found;
    if (args->is_folder || !EMBED_CALL(query_extension_is, ToolsCtx, .name = name, .extension = walk->extension) ||
        (found->count >= found->capacity))
    {
        return;
    }
    VerbaLinea line = {found->path[found->count], QUERY_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, walk->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    // a path that does not fit is no source of the tree's
    if (mmgr_line_finish(&line) == 0ULL)
    {
        return;
    }
    // stored sorted from where this pattern's files begin
    unsigned int at = found->count;
    while ((at > walk->first) &&
           EMBED_CALL(query_path_after, ToolsCtx, .one = found->path[at - 1u], .other = found->path[found->count]))
    {
        at -= 1u;
    }
    if (at != found->count)
    {
        char saved_path[QUERY_PATH_MAX_LEN];
        memor.cpy(&(MemoriaCfg){.dst = saved_path, .src = found->path[found->count], .bytes = QUERY_PATH_MAX_LEN});
        memor.move_up(&(MemoriaCfg){.dst = found->path[at + 1u],
                                    .src = found->path[at],
                                    .bytes = (embed_word)(found->count - at) * QUERY_PATH_MAX_LEN});
        memor.cpy(&(MemoriaCfg){.dst = found->path[at], .src = saved_path, .bytes = QUERY_PATH_MAX_LEN});
    }
    found->count += 1u;
}

static unsigned int query_sources(const QueryToolsRootCtx *args)
{
    for (unsigned int at = 0u; args->patterns[at] != EMBED_NULL; at += 1u)
    {
        const char *const pattern = args->patterns[at];
        const char *const slash =
            EMBED_CALL(text_byte.last, TextByteCfg, .text = pattern,
                       .length_value = cellul.len(&(CatenaFinitaCfg){.src = pattern, .cap = POOL_BYTES}), .byte = '/');
        if ((slash != EMBED_NULL) && (slash[1] == '*') && (slash[2] == '.'))
        {
            char folder[QUERY_PATH_MAX_LEN];
            VerbaLinea line = {folder, EMBED_SIZEOF(folder), 0ULL};
            mmgr_line_put(&line, args->root);
            mmgr_line_ch(&line, '/');
            mmgr_line_put_n(&line, pattern, (unsigned long long)(slash - pattern));
            if (mmgr_line_finish(&line) != 0ULL)
            {
                QuerySourceWalk walk = {folder, slash + 3, args->found, args->found->count};
                EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = folder,
                           .each = query_source_walk, .context_bytess = &walk);
            }
            continue;
        }
        if (args->found->count >= args->found->capacity)
        {
            break;
        }
        VerbaLinea line = {args->found->path[args->found->count], QUERY_PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&line, args->root);
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, pattern);
        args->found->count +=
            ((mmgr_line_finish(&line) != 0ULL) && EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx,
                                                             .path = args->found->path[args->found->count]))
                ? 1u
                : 0u;
    }
    return args->found->count;
}

// the tool named, or EMBED_NULL
static const QueryTool *query_tool_by_name(const QueryToolsCtx *args)
{
    for (const QueryTool *tool = s_query_tools; tool->name != EMBED_NULL; tool += 1)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = tool->name, .other = args->name, .cap = POOL_BYTES}))
        {
            return tool;
        }
    }
    return EMBED_NULL;
}

void query_binary_name(const QueryNameCapacityCtx *args)
{
    VerbaLinea line = {args->binary, args->capacity, 0ULL};
    mmgr_line_put(&line, args->name);
    mmgr_line_put(&line, system_facts()->program_end);
    mmgr_line_finish(&line);
}

// 1 where `path`'s base name opens with none of `skip`
EMBED_INLINE int query_source_include(const ToolsCtx *args)
{
    const char *const slash = EMBED_CALL(
        text_byte.last, TextByteCfg, .text = args->path,
        .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = QUERY_PATH_MAX_LEN}), .byte = '/');
    const char *const name = (slash != EMBED_NULL) ? (slash + 1) : args->path;
    for (unsigned int at = 0u; args->skip[at] != EMBED_NULL; at += 1u)
    {
        if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = args->skip[at], .cap = QUERY_PATH_MAX_LEN}))
        {
            return 0;
        }
    }
    return 1;
}

// Every source of `tool`: its C sources with the file definitions where it links them, then its C++ ones. The call
// leaves out those that the tool skips, then its tools', and writes each count
static void query_every_source(const QueryToolsRootToolCCtx *args)
{
    unsigned int *c = args->c;
    unsigned int *cxx = args->cxx;
    unsigned int *tools = args->tools;
    g_platform_guard->buf_release(s_query_c_sources.path, g_query_owner);
    s_query_c_sources = (QueryPaths){EMBED_NULL, 0u, 0u};
    g_platform_guard->buf_release(s_query_cxx_sources.path, g_query_owner);
    s_query_cxx_sources = (QueryPaths){EMBED_NULL, 0u, 0u};
    g_platform_guard->buf_release(s_query_tool_sources.path, g_query_owner);
    s_query_tool_sources = (QueryPaths){EMBED_NULL, 0u, 0u};
    g_platform_guard->buf_release(s_query_objects.path, g_query_owner);
    s_query_objects = (QueryPaths){EMBED_NULL, 0u, 0u};
    (void)EMBED_CALL(query_paths_internal.paths_alloc, QueryPathsCtx, .paths = &s_query_c_sources,
                     .count = QUERY_SOURCES_MAX);
    (void)EMBED_CALL(query_paths_internal.paths_alloc, QueryPathsCtx, .paths = &s_query_cxx_sources,
                     .count = QUERY_SOURCES_MAX);
    (void)EMBED_CALL(query_paths_internal.paths_alloc, QueryPathsCtx, .paths = &s_query_tool_sources,
                     .count = QUERY_SOURCES_MAX);
    for (unsigned int group = 0u; (group < QUERY_TOOL_GROUPS) && (args->tool->c[group] != EMBED_NULL); group += 1u)
    {
        (void)EMBED_CALL(query_tools_root_internal.sources, QueryToolsRootCtx, .root = args->root,
                         .patterns = args->tool->c[group], .found = &s_query_c_sources);
    }
    if (args->tool->file_defs)
    {
        (void)EMBED_CALL(query_tools_root_internal.sources, QueryToolsRootCtx, .root = args->root,
                         .patterns = s_query_file_defs, .found = &s_query_c_sources);
    }
    *c = EMBED_CALL(query_tools_root_internal.sources, QueryToolsRootCtx, .root = args->root, .patterns = s_query_mmgr,
                    .found = &s_query_c_sources);
    unsigned int found = 0u;
    for (unsigned int group = 0u; (group < QUERY_TOOL_GROUPS) && (args->tool->cxx[group] != EMBED_NULL); group += 1u)
    {
        found = EMBED_CALL(query_tools_root_internal.sources, QueryToolsRootCtx, .root = args->root,
                           .patterns = args->tool->cxx[group], .found = &s_query_cxx_sources);
    }
    char (*const cxx_paths)[QUERY_PATH_MAX_LEN] = s_query_cxx_sources.path;
    *cxx = 0u;
    for (unsigned int at = 0u; at < found; at += 1u)
    {
        if (EMBED_CALL(query_source_include, ToolsCtx, .skip = args->tool->skip, .path = cxx_paths[at]))
        {
            memor.move_down(&(MemoriaCfg){.dst = cxx_paths[*cxx], .src = cxx_paths[at], .bytes = QUERY_PATH_MAX_LEN});
            *cxx += 1u;
        }
    }
    s_query_cxx_sources.count = *cxx;
    *tools = EMBED_CALL(query_tools_root_internal.sources, QueryToolsRootCtx, .root = args->root,
                        .patterns = args->tool->cxx_tool, .found = &s_query_tool_sources);
}

// What a folder's walk for its newest header records
typedef struct
{
    const char *folder;
    unsigned long long newest;
} QueryHeaderWalk;

static void query_header_walk(const EachNameIsFolderCfg *args)
{
    const char *name = args->name;
    QueryHeaderWalk *const walk = (QueryHeaderWalk *)args->context;
    if (args->is_folder || !EMBED_CALL(query_extension_is, ToolsCtx, .name = name, .extension = "h"))
    {
        return;
    }
    char path[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, walk->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    unsigned long long seconds = 0ULL;
    if ((mmgr_line_finish(&line) != 0ULL) &&
        EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = path, .seconds = &seconds) &&
        (seconds > walk->newest))
    {
        walk->newest = seconds;
    }
}

// the newest .h in `folder`, one level deep, 0 where it contains none
EMBED_INLINE unsigned long long query_newest_header(const ToolsCtx *args)
{
    QueryHeaderWalk walk = {args->folder, 0ULL};
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->folder,
               .each = query_header_walk, .context_bytess = &walk);
    return walk.newest;
}

// the folder `path` is in written into `folder`
EMBED_INLINE void query_folder_get(const ToolsCtx *args)
{
    const char *const slash = EMBED_CALL(
        text_byte.last, TextByteCfg, .text = args->path,
        .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = QUERY_PATH_MAX_LEN}), .byte = '/');
    VerbaLinea line = {args->folder_out, QUERY_PATH_MAX_LEN, 0ULL};
    mmgr_line_put_n(&line, args->path, (slash != EMBED_NULL) ? (unsigned long long)(slash - args->path) : 0ULL);
    mmgr_line_finish(&line);
}

// the newest .h across the folders that a tool's sources read. That is those that its `sources` are in, those that the
// tool names, and the file definitions' where it links them. Also its includes. 0 where none contains one
static unsigned long long query_newest_header_get(const QueryToolsRootToolSourcesCtx *args)
{
    unsigned long long newest = 0ULL;
    char folder[QUERY_PATH_MAX_LEN];
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        EMBED_CALL(query_folder_get, ToolsCtx, .path = args->sources[at], .folder_out = folder);
        const unsigned long long seconds = EMBED_CALL(query_newest_header, ToolsCtx, .folder = folder);
        newest = (seconds > newest) ? seconds : newest;
    }
    const char *const *const named[3] = {
        args->tool->headers, args->tool->file_defs ? s_query_file_defs_headers : EMBED_NULL, args->tool->includes};
    for (unsigned int list = 0u; list < 3u; list += 1u)
    {
        for (unsigned int at = 0u; (named[list] != EMBED_NULL) && (named[list][at] != EMBED_NULL); at += 1u)
        {
            VerbaLinea line = {folder, EMBED_SIZEOF(folder), 0ULL};
            mmgr_line_put(&line, args->root);
            mmgr_line_ch(&line, '/');
            mmgr_line_put(&line, named[list][at]);
            const unsigned long long seconds =
                (mmgr_line_finish(&line) != 0ULL) ? EMBED_CALL(query_newest_header, ToolsCtx, .folder = folder) : 0ULL;
            newest = (seconds > newest) ? seconds : newest;
        }
    }
    return newest;
}

// The bytes that end a word of a dependency file, and those that end a piece of a word. A backslash before a space
// escapes the space. A backslash before the end of a line joins the lines. Any other backslash is a folder's separator
static const char s_depends_space[] = " \t\r\n";
static const char s_depends_piece_end[] = " \t\r\n\\";

// The path of the dependency file of `object` into `path`, sized for QUERY_PATH_MAX_LEN: the object's path and `.d`.
// The compiles write it there (tools.c). 1, or 0 where the path does not fit
EMBED_INLINE int query_depends_path(const ToolsCtx *args)
{
    VerbaLinea line = {args->folder_out, QUERY_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->path);
    mmgr_line_put(&line, ".d");
    return mmgr_line_finish(&line) != 0ULL;
}

// The place past the colon that ends the target of the dependency file `text` of `size` bytes, or `size` where it has
// none. A colon that a byte other than a space follows is a drive's, as in `D:/`
EMBED_INLINE unsigned long long query_depends_target_end(const ToolsCtx *args)
{
    const char *const text = args->text;
    const unsigned long long size = args->size;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const char *const colon =
            (const char *)memor.chr(&(MemoriaCfg){.src = text + at, .val = ':', .bytes = (embed_word)(size - at)});
        if (colon == EMBED_NULL)
        {
            return size;
        }
        // Explicit cast takes the place of the colon in the text, inside its size
        at = (unsigned long long)(colon - text) + 1ULL;
        if ((at == size) ||
            (cellul.span(&(CatenaFinitaCfg){.src = text + at, .cap = 1u, .other = s_depends_space}) == 1u))
        {
            return at;
        }
    }
    return size;
}

static int query_depends_newest(const QueryToolsObjectNewestCtx *args)
{
    *args->newest = 0ULL;
    char path[QUERY_PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    if (!EMBED_CALL(query_depends_path, ToolsCtx, .path = args->object, .folder_out = path) ||
        !platform_file_size(path, &size) || (size == 0ULL))
    {
        return 0;
    }
    // the file whole in one cell of its size, which the call gives back before it returns
    char *const text = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_query_owner);
    unsigned long long held = 0ULL;
    if ((text == EMBED_NULL) || !platform_file_read(path, text, size, &held) || (held != size))
    {
        g_platform_guard->buf_release(text, g_query_owner);
        return 0;
    }
    text[size] = '\0';
    int whole = 1;
    unsigned long long at = EMBED_CALL(query_depends_target_end, ToolsCtx, .text = text, .size = size);
    if (at == size)
    {
        whole = 0;
    }
    while (whole && (at < size))
    {
        at +=
            cellul.span(&(CatenaFinitaCfg){.src = text + at, .cap = (embed_word)(size - at), .other = s_depends_space});
        // one word of the file put whole into `path`: its pieces, with each escaped space and separator between them
        VerbaLinea word = {path, EMBED_SIZEOF(path), 0ULL};
        int ended = 0;
        while (!ended && (at < size))
        {
            const embed_word piece = cellul.span_not(
                &(CatenaFinitaCfg){.src = text + at, .cap = (embed_word)(size - at), .other = s_depends_piece_end});
            mmgr_line_put_n(&word, text + at, piece);
            at += piece;
            ended = (at == size) || (text[at] != '\\');
            if (ended)
            {
                continue;
            }
            const char after = ((at + 1ULL) < size) ? text[at + 1ULL] : '\n';
            if (after == ' ')
            {
                mmgr_line_ch(&word, ' ');
                at += 2ULL;
            }
            else if ((after == '\r') || (after == '\n'))
            {
                at += 1ULL;
                ended = 1;
            }
            else
            {
                mmgr_line_ch(&word, '\\');
                at += 1ULL;
            }
        }
        // A word that is a lone backslash joins two lines and names no file. A file that is not there, or a path
        // that does not fit, leaves the object to compile again
        if (word.at == 0ULL)
        {
            continue;
        }
        unsigned long long seconds = 0ULL;
        whole = (mmgr_line_finish(&word) != 0ULL) &&
                EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = path, .seconds = &seconds);
        *args->newest = (whole && (seconds > *args->newest)) ? seconds : *args->newest;
    }
    g_platform_guard->buf_release(text, g_query_owner);
    return whole;
}

// 1 where an object is fresh. The object and its dependency file are there. Its source and each listed file are not
// newer than it
static int query_fresh(const QueryToolsSourceKnownCtx *args)
{
    return args->object_known && args->source_known && args->depends_known && (args->source <= args->object) &&
           (args->depends <= args->object);
}

// 1 where `binary` is absent or older than a source of `tool`. Also where it is older than a header of a folder that
// its sources are in or that it names
static int query_stale(const QueryToolsRootToolCtx *args)
{
    unsigned long long built = 0ULL;
    if (!EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = args->binary, .seconds = &built))
    {
        return 1;
    }
    unsigned int c = 0u;
    unsigned int cxx = 0u;
    unsigned int tools = 0u;
    EMBED_CALL(query_tools_root_tool_c_internal.every_source, QueryToolsRootToolCCtx, .root = args->root,
               .tool = args->tool, .c = &c, .cxx = &cxx, .tools = &tools);
    char (*const lists[3])[QUERY_PATH_MAX_LEN] = {s_query_c_sources.path, s_query_cxx_sources.path,
                                                  s_query_tool_sources.path};
    const unsigned int counts[3] = {c, cxx, tools};
    unsigned long long newest = 0ULL;
    int stale = 0;
    unsigned int list = 0u;
    while (!stale && (list < 3u))
    {
        unsigned int at = 0u;
        while (!stale && (at < counts[list]))
        {
            unsigned long long seconds = 0ULL;
            stale = EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = lists[list][at],
                               .seconds = &seconds) &&
                    (seconds > built);
            at += 1u;
        }
        const unsigned long long seconds =
            stale ? 0ULL
                  : EMBED_CALL(query_tools_root_tool_sources_internal.newest_header_get, QueryToolsRootToolSourcesCtx,
                               .root = args->root, .tool = args->tool, .sources = lists[list], .count = counts[list]);
        newest = (seconds > newest) ? seconds : newest;
        list += 1u;
    }
    g_platform_guard->buf_release(s_query_c_sources.path, g_query_owner);
    s_query_c_sources = (QueryPaths){EMBED_NULL, 0u, 0u};
    g_platform_guard->buf_release(s_query_cxx_sources.path, g_query_owner);
    s_query_cxx_sources = (QueryPaths){EMBED_NULL, 0u, 0u};
    g_platform_guard->buf_release(s_query_tool_sources.path, g_query_owner);
    s_query_tool_sources = (QueryPaths){EMBED_NULL, 0u, 0u};
    g_platform_guard->buf_release(s_query_objects.path, g_query_owner);
    s_query_objects = (QueryPaths){EMBED_NULL, 0u, 0u};
    return stale || (newest > built);
}

int query_tool_build(const QueryNameCapacityCtx *args)
{
    char out[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    mmgr_line_put(&line, args->root);
    mmgr_line_put(&line, "/build/engine");
    mmgr_line_finish(&line);
    return EMBED_CALL(query_name_capacity_internal.tool_built_into, QueryNameCapacityCtx, .root = args->root,
                      .programs = args->programs, .name = args->name, .out_text = out, .binary = args->binary,
                      .capacity = args->capacity, .err_msg = args->err_msg);
}

// the object that the call compiles `source` to under `objects`, named by its path from the top of the tree with its
// separators made `_`. Thus two sources of one base name in two folders stay apart
static void query_object_get(const QueryToolsRootObjectsCtx *args)
{
    const embed_word root_length = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = QUERY_PATH_MAX_LEN});
    const char *under =
        (cellul.starts(&(CatenaFinitaCfg){.src = args->source_text, .other = args->root, .cap = QUERY_PATH_MAX_LEN}) &&
         (args->source_text[root_length] == '/'))
            ? (args->source_text + root_length + 1u)
            : args->source_text;
    VerbaLinea line = {args->object_capacity, QUERY_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->objects);
    mmgr_line_ch(&line, '/');
    const unsigned long long start = line.at;
    mmgr_line_put(&line, under);
    for (unsigned long long at = start; at < line.at; at += 1ULL)
    {
        line.out[at] = ((line.out[at] == '/') || (line.out[at] == '\\')) ? '_' : line.out[at];
    }
    mmgr_line_put(&line, ".o");
    mmgr_line_finish(&line);
}

// A stale tool built into a folder. Every source gives an object under `<out>/objects/<name>`, and its
// compile writes the dependency file `<object>.d` beside it. An object compiles where it or its dependency file is
// not there, or where its source or a listed file is newer. The compilers run all at once.
//
// The link runs where the binary is not there or an object is newer than it. The device link does the same for the
// cubin. The call reports a compiler that is not there before it compiles.
//
// The stamp of the objects is `compiled.stamp` in their folder. It holds the compilers and every word of the compile
// and the link of the last build that linked. A tool whose stamp differs from the words of now is stale, and every
// object of it compiles again. The times of the files cannot tell that the words changed.

// the max include folders that a tool names, MMgr's among them. Also the max words of one compile: the compiler, its
// flags, MMgr's settings, the includes, the source, the object and the dependency words
#define QUERY_INCLUDES_MAX 32u
#define QUERY_DEPENDS_WORDS 3u
#define QUERY_COMPILE_WORDS (8u + 4u + QUERY_INCLUDES_MAX + 8u + QUERY_DEPENDS_WORDS)
// One compile: the compiler, its words, the program first and EMBED_NULL after the last, and the source they compile.
// Then the path of the dependency file that it writes beside its object
typedef struct
{
    const char *words[QUERY_COMPILE_WORDS];
    const char *source;
    char depends[QUERY_PATH_MAX_LEN];
} QueryCompile;

// the max of what a compiler or the linker printed that the call keeps to explain why a build failed. Also the bytes of
// the cell that holds it
#define QUERY_BUILD_OUTPUT_MAX_LEN 65536u
// the bytes of the words of a stamp, and the name of the stamp in the folder of the objects
#define QUERY_STAMP_BYTES 16384u
#define QUERY_STAMP_NAME "/compiled.stamp"

static char s_includes[QUERY_INCLUDES_MAX][QUERY_PATH_MAX_LEN + 2u];
// the stamp of the build of now, and the stamp that the folder of the objects holds
static char s_stamp_now[QUERY_STAMP_BYTES];
static char s_stamp_held[QUERY_STAMP_BYTES];

// The device build of a tool that names .cu files (QueryTool). Its .cu files and MMgr's line with the cellblock as the
// last walk listed them. Then the objects of the two passes. The host objects of the .cu files come first, and the link
// takes them. The device objects come after them, and the device link takes them
static QueryPaths s_device_sources;
static QueryPaths s_device_line;
static QueryPaths s_device_objects;
// nvcc, the words of its host compiler (query_nvcc_host), and the architecture of the part as two digits, as
// `-arch=sm_<arch>`
static char s_nvcc[QUERY_PATH_MAX_LEN];
static QueryWords s_nvcc_host;
static char s_arch[8];
static char s_arch_word[16];
// the architecture where nvidia-smi gives none, as exact_types_split_arches takes it
#define QUERY_DEVICE_ARCH_DEFAULT "86"

// the words of a host pass of a .cu file, and those of a device pass, after nvcc and its host compiler's words
#if defined(_WIN32)
static const char *const s_device_host_pass[] = {
    "-Xcompiler", "/Zc:preprocessor", "-x", "c++", "-Xcompiler", "/std:c++20 /Zc:__cplusplus /EHsc /O2", EMBED_NULL};
static const char *const s_device_pass[] = {"-Xcompiler", "/Zc:preprocessor", "-x",  "cu",      "-rdc=true",
                                            "-dlto",      "-std=c++20",       "-O2", EMBED_NULL};
#else
static const char *const s_device_host_pass[] = {"-x", "c++", "-std=c++20", "-O2", "-Xcompiler", "-fPIC", EMBED_NULL};
static const char *const s_device_pass[] = {"-x", "cu", "-rdc=true", "-dlto", "-std=c++20", "-O2", EMBED_NULL};
#endif

typedef struct
{
    PlatformProgram *process;
    VerbaLinea *output;
    const char *name;
    const char *what;
    VerbaLinea *err_msg;
    const QueryCompile *compiles;
    unsigned int count;
    QueryCompile *compile;
    const char *compiler;
    const char *const *flags;
    unsigned int includes;
    int as_cxx;
    const char *source;
    const char *object;
    const char *root;
    const QueryPrograms *programs;
    const QueryTool *tool;
    const char *out;
    const char *binary;
    const char *c_compiler;
    char *cxx_compiler;
    int every;
    const char *stamp;
    unsigned long long stamp_bytes;
    const char *const *words;
    VerbaLinea *line;
    const char *const *pass;
    const char *phase;
    const char *objects;
    char *cubin;
    const QueryPaths *paths;
    unsigned int first;
    const char *depends_word;
    unsigned int word_at;
} ToolsBuildCtx;

// The dependency words of `compile` from its word `word_at`, and the EMBED_NULL after them. The words are
// `depends_word`,
// `-MF` and the path `<object>.d`. The C compilers take -MMD, which lists the tree's own headers. The CUDA compiler
// takes -MD, which lists the system's headers too
EMBED_INLINE void query_depends_words(const ToolsBuildCtx *args)
{
    QueryCompile *const compile = args->compile;
    VerbaLinea line = {compile->depends, EMBED_SIZEOF(compile->depends), 0ULL};
    mmgr_line_put(&line, args->object);
    mmgr_line_put(&line, ".d");
    (void)mmgr_line_finish(&line);
    compile->words[args->word_at] = args->depends_word;
    compile->words[args->word_at + 1u] = "-MF";
    compile->words[args->word_at + 2u] = compile->depends;
    compile->words[args->word_at + 3u] = EMBED_NULL;
}

// 1 where an object `object` is fresh against its source `source`, as query_fresh judges it
EMBED_INLINE int query_object_fresh(const ToolsBuildCtx *args)
{
    unsigned long long source_time = 0ULL;
    unsigned long long object_time = 0ULL;
    unsigned long long depends_time = 0ULL;
    const int source_known = EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = args->source,
                                        .seconds = &source_time);
    const int object_known = EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = args->object,
                                        .seconds = &object_time);
    const int depends_known =
        object_known && EMBED_CALL(query_tools_object_newest_internal.depends_newest, QueryToolsObjectNewestCtx,
                                   .object = args->object, .newest = &depends_time);
    return EMBED_CALL(query_tools_source_known_internal.fresh, QueryToolsSourceKnownCtx, .source_known = source_known,
                      .source = source_time, .object_known = object_known, .object = object_time,
                      .depends_known = depends_known, .depends = depends_time);
}

// 1 where the link must run: `binary` is not there, or an object of `paths` from `first` to before `count` is not
// there or is newer than it. Each object that the call compiled is newer than it
EMBED_INLINE int query_link_needed(const ToolsBuildCtx *args)
{
    unsigned long long built = 0ULL;
    int needed =
        !EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = args->binary, .seconds = &built);
    for (unsigned int at = args->first; !needed && (at < args->count); at += 1u)
    {
        unsigned long long seconds = 0ULL;
        needed = !EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = args->paths->path[at],
                             .seconds = &seconds) ||
                 (seconds > built);
    }
    return needed;
}

// each of the EMBED_NULL-ended `words` put on `line`, one a line
EMBED_INLINE void query_stamp_words(const ToolsBuildCtx *args)
{
    for (unsigned int at = 0u; (args->words != EMBED_NULL) && (args->words[at] != EMBED_NULL); at += 1u)
    {
        mmgr_line_put(args->line, args->words[at]);
        mmgr_line_ch(args->line, '\n');
    }
}
// the output of `process` read to its end, QUERY_BUILD_OUTPUT_MAX_LEN bytes of it at max, into `output`, a line. The
// call drops its blank lines at the end, closes it, and waits on the process. It returns its exit code
EMBED_INLINE long long query_build_read(const ToolsBuildCtx *args)
{
    PlatformProgram *process = args->process;
    VerbaLinea *output = args->output;
    char *const cell = g_platform_guard->temporary_buf_alloc(QUERY_BUILD_OUTPUT_MAX_LEN + 1ULL, g_query_owner);
    *output = mmgr_line_over(cell, QUERY_BUILD_OUTPUT_MAX_LEN + 1ULL);
    for (;;)
    {
        char piece[4096];
        const unsigned long long got =
            EMBED_CALL(query_process_piece_internal.process_read, QueryProcessPieceCtx, .process = process,
                       .piece = piece, .capacity_u64 = EMBED_SIZEOF(piece));
        if (got == 0ULL)
        {
            break;
        }
        const unsigned long long capacity =
            (output->at < QUERY_BUILD_OUTPUT_MAX_LEN) ? (QUERY_BUILD_OUTPUT_MAX_LEN - output->at) : 0ULL;
        mmgr_line_put_n(output, piece, (got < capacity) ? got : capacity);
    }
    // what the compiler printed, with its blank lines at the end dropped
    if (mmgr_line_ok(output))
    {
        output->at = EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = output->out,
                                .at = output->at, .set = "\n\r");
    }
    (void)mmgr_line_finish(output);
    return EMBED_CALL(query_process_internal.process_wait, QueryProcessCtx, .process_out = process);
}

// A build that failed. The message of id `what` names `name`, and what the compiler printed, `output`, follows it in
// `err_msg`. The call gives back the cell of `output`
EMBED_INLINE void query_build_fail(const ToolsBuildCtx *args)
{
    command_line_message_put(&(MessageCfg){.id = args->what,
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"name"},
                                           .values = (const char *const[]){args->name},
                                           .count = 1u});
    mmgr_line_ch(args->err_msg, '\n');
    mmgr_line_put_n(args->err_msg, args->output->out, mmgr_line_ok(args->output) ? args->output->at : 0ULL);
    g_platform_guard->buf_release(args->output->out, g_query_owner);
}

// Every compile of `compiles`, `count` of them, started at once and then read in their order: 1, or 0 with the first
// that fails reported. A start that fails starts no more, and the call still reads each compile that started
EMBED_INLINE int query_compiled_at_once(const ToolsBuildCtx *args)
{
    if (args->count == 0u)
    {
        return 1;
    }
    // the programs of the compiles, which last as long as this call
    PlatformProgram *const running = (PlatformProgram *)g_platform_guard->temporary_buf_alloc(
        (embed_word)args->count * (embed_word)EMBED_SIZEOF(PlatformProgram), g_query_owner);
    if (running == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("tools-build.build-failed-no-memory"));
        return 0;
    }
    int whole = 1;
    unsigned int started = 0u;
    while (started < args->count)
    {
        if (!EMBED_CALL(query_started_internal.process_start, QueryStartedCtx, .started = &running[started],
                        .words = args->compiles[started].words, .folder = EMBED_NULL, .output = QUERY_OUTPUT_PIPED))
        {
            command_line_message_put(&(MessageCfg){.id = "tessera-service.could-not-started",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"words"},
                                                   .values = (const char *const[]){args->compiles[started].words[0]},
                                                   .count = 1u});
            whole = 0;
            break;
        }
        started += 1u;
    }
    for (unsigned int at = 0u; at < started; at += 1u)
    {
        VerbaLinea output;
        const long long code = EMBED_CALL(query_build_read, ToolsBuildCtx, .process = &running[at], .output = &output);
        if (whole && (code != 0LL))
        {
            const char *const slash = EMBED_CALL(
                text_byte.last, TextByteCfg, .text = args->compiles[at].source,
                .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->compiles[at].source, .cap = POOL_BYTES}),
                .byte = '/');
            EMBED_CALL(query_build_fail, ToolsBuildCtx,
                       .name = (slash != EMBED_NULL) ? (slash + 1) : args->compiles[at].source,
                       .what = "tools-build.compile-failed", .output = &output, .err_msg = args->err_msg);
            whole = 0;
            continue;
        }
        g_platform_guard->buf_release(output.out, g_query_owner);
    }
    g_platform_guard->buf_release(running, g_query_owner);
    return whole;
}

// the compile of `source` into `object` with `compiler`, `flags`, the includes and, where `as_cxx`, `-x c++`, added
// to the compiles: its place
EMBED_INLINE void query_compile_add(const ToolsBuildCtx *args)
{
    const char *source = args->source;
    unsigned int word_text = 0u;
    args->compile->words[word_text++] = args->compiler;
    for (unsigned int flag = 0u; (args->flags[flag] != EMBED_NULL) && (word_text < 8u); flag += 1u)
    {
        args->compile->words[word_text++] = args->flags[flag];
    }
    for (unsigned int setting = 0u; query_mmgr_settings[setting] != EMBED_NULL; setting += 1u)
    {
        args->compile->words[word_text++] = query_mmgr_settings[setting];
    }
    for (unsigned int include = 0u; include < args->includes; include += 1u)
    {
        args->compile->words[word_text++] = s_includes[include];
    }
    if (args->as_cxx)
    {
        args->compile->words[word_text++] = "-x";
        args->compile->words[word_text++] = "c++";
    }
    args->compile->words[word_text++] = "-c";
    args->compile->words[word_text++] = source;
    args->compile->words[word_text++] = "-o";
    args->compile->words[word_text++] = args->object;
    EMBED_CALL(query_depends_words, ToolsBuildCtx, .compile = args->compile, .object = args->object,
               .depends_word = "-MMD", .word_at = word_text);
    args->compile->source = source;
}

// The compile of `source` into `object` by nvcc, added to the compiles at `compile`. It takes nvcc's host words, the
// words of `pass`, the architecture where the pass is the device pass, MMgr's settings and the includes. Then `phase`,
// `-c` or `-dc`, the source and the object, and the dependency words
EMBED_INLINE void query_device_compile_add(const ToolsBuildCtx *args)
{
    unsigned int word_text = 0u;
    args->compile->words[word_text++] = s_nvcc;
    for (unsigned int at = 0u; at < s_nvcc_host.count; at += 1u)
    {
        args->compile->words[word_text++] = s_nvcc_host.word_text[at];
    }
    for (unsigned int at = 0u; args->pass[at] != EMBED_NULL; at += 1u)
    {
        args->compile->words[word_text++] = args->pass[at];
    }
    if (args->pass == s_device_pass)
    {
        args->compile->words[word_text++] = s_arch_word;
    }
    for (unsigned int setting = 0u; query_mmgr_settings[setting] != EMBED_NULL; setting += 1u)
    {
        args->compile->words[word_text++] = query_mmgr_settings[setting];
    }
    // the includes leave room for the phase, the source, `-o`, the object, the dependency words and the EMBED_NULL
    for (unsigned int include = 0u;
         (include < args->includes) && (word_text < (QUERY_COMPILE_WORDS - 5u - QUERY_DEPENDS_WORDS)); include += 1u)
    {
        args->compile->words[word_text++] = s_includes[include];
    }
    args->compile->words[word_text++] = args->phase;
    args->compile->words[word_text++] = args->source;
    args->compile->words[word_text++] = "-o";
    args->compile->words[word_text++] = args->object;
    EMBED_CALL(query_depends_words, ToolsBuildCtx, .compile = args->compile, .object = args->object,
               .depends_word = "-MD", .word_at = word_text);
    args->compile->source = args->source;
}

// The architecture of the part, as nvidia-smi gives its compute capability, put in s_arch as two digits and in
// s_arch_word as `-arch=sm_<arch>`. It is QUERY_DEVICE_ARCH_DEFAULT where nvidia-smi is not there or gives none, as
// exact_types_split_arches reads it
EMBED_INLINE void query_device_arch(const ToolsBuildCtx *args)
{
    VerbaLinea arch = mmgr_line_over(s_arch, EMBED_SIZEOF(s_arch));
    char smi[QUERY_PATH_MAX_LEN];
    char unused[256];
    VerbaLinea no_reason = {unused, EMBED_SIZEOF(unused), 0ULL};
    PlatformProgram asked;
    const char *const words[4] = {smi, "--query-gpu=compute_cap", "--format=csv,noheader", EMBED_NULL};
    int known =
        EMBED_CALL(args->programs->program, QueryEachRolePathCapacityErrMsgCfg, .context = args->programs->context,
                   .role = QUERY_ROLE_NVIDIA_SMI, .path = smi, .capacity = EMBED_SIZEOF(smi), .err_msg = &no_reason) &&
        EMBED_CALL(query_started_internal.process_start, QueryStartedCtx, .started = &asked, .words = words,
                   .folder = EMBED_NULL, .output = QUERY_OUTPUT_PIPED);
    if (known)
    {
        // the first line of the answer, as `8.6`: the major before the dot and the minor after it
        VerbaLinea output;
        const long long code = EMBED_CALL(query_build_read, ToolsBuildCtx, .process = &asked, .output = &output);
        const char *const dot = ((code == 0LL) && mmgr_line_ok(&output))
                                    ? cellul.chr(&(CatenaFinitaCfg){.src = output.out, .cap = output.at, .byte = '.'})
                                    : EMBED_NULL;
        known = (dot != EMBED_NULL) && (dot != output.out) && (dot[1] != '\0');
        if (known)
        {
            // Explicit cast takes the length of the major, a few digits before the dot
            mmgr_line_put_max(&arch, output.out, (embed_word)(dot - output.out));
            mmgr_line_ch(&arch, dot[1]);
        }
        g_platform_guard->buf_release(output.out, g_query_owner);
    }
    if (!known)
    {
        mmgr_line_put(&arch, QUERY_DEVICE_ARCH_DEFAULT);
    }
    (void)mmgr_line_finish(&arch);
    VerbaLinea arch_word = mmgr_line_over(s_arch_word, EMBED_SIZEOF(s_arch_word));
    mmgr_line_put(&arch_word, "-arch=sm_");
    mmgr_line_put(&arch_word, s_arch);
    (void)mmgr_line_finish(&arch_word);
}

// The cubin of the device link beside `binary`, into `cubin`, sized for QUERY_PATH_MAX_LEN:
// <stem>.sm_<arch>.cubin, the stem the path past the extension of the file name, as exact_types_split_link names it
EMBED_INLINE void query_device_cubin(const ToolsBuildCtx *args)
{
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->binary, .cap = QUERY_PATH_MAX_LEN});
    const char *const slash = cellul.chr_last(&(CatenaFinitaCfg){.src = args->binary, .cap = length, .byte = '/'});
    const char *const back = cellul.chr_last(&(CatenaFinitaCfg){.src = args->binary, .cap = length, .byte = '\\'});
    const char *const folder = (back > slash) ? back : slash;
    const char *const dot = cellul.chr_last(&(CatenaFinitaCfg){.src = args->binary, .cap = length, .byte = '.'});
    // Explicit cast takes the place of the extension, past the folder, as the end of the stem
    const embed_word stem =
        ((dot != EMBED_NULL) && ((folder == EMBED_NULL) || (dot > folder))) ? (embed_word)(dot - args->binary) : length;
    VerbaLinea line = mmgr_line_over(args->cubin, QUERY_PATH_MAX_LEN);
    mmgr_line_put_max(&line, args->binary, stem);
    mmgr_line_put(&line, ".sm_");
    mmgr_line_put(&line, s_arch);
    mmgr_line_put(&line, ".cubin");
    (void)mmgr_line_finish(&line);
}

// The .cu files of `tool` listed under `root` into s_device_sources, and MMgr's line, then the cellblock, into
// s_device_line. The call takes each list afresh. 1, or 0 where the cells refuse a list
EMBED_INLINE int query_device_listed(const ToolsBuildCtx *args)
{
    QueryPaths *const lists[2] = {&s_device_sources, &s_device_line};
    const char *const *const patterns[2][2] = {{args->tool->device, EMBED_NULL},
                                               {query_mmgr_line, s_query_device_cellblock}};
    for (unsigned int list = 0u; list < 2u; list += 1u)
    {
        g_platform_guard->buf_release(lists[list]->path, g_query_owner);
        *lists[list] = (QueryPaths){EMBED_NULL, 0u, 0u};
        if (!EMBED_CALL(query_paths_internal.paths_alloc, QueryPathsCtx, .paths = lists[list],
                        .count = QUERY_SOURCES_MAX))
        {
            return 0;
        }
        // each walk adds to the list, and gives the count of the whole list
        for (unsigned int part = 0u; (part < 2u) && (patterns[list][part] != EMBED_NULL); part += 1u)
        {
            lists[list]->count = EMBED_CALL(query_tools_root_internal.sources, QueryToolsRootCtx, .root = args->root,
                                            .patterns = patterns[list][part], .found = lists[list]);
        }
    }
    return 1;
}

// the device lists and objects given back
EMBED_INLINE void query_device_released(void)
{
    QueryPaths *const lists[3] = {&s_device_sources, &s_device_line, &s_device_objects};
    for (unsigned int list = 0u; list < 3u; list += 1u)
    {
        g_platform_guard->buf_release(lists[list]->path, g_query_owner);
        *lists[list] = (QueryPaths){EMBED_NULL, 0u, 0u};
    }
}

// 1 where the device build of `tool` is stale against `binary`. The cubin beside it is not there, or a .cu file of
// the tool is newer than the cubin. It is 0 where the tool names no .cu file
EMBED_INLINE int query_device_stale(const ToolsBuildCtx *args)
{
    if (args->tool->device == EMBED_NULL)
    {
        return 0;
    }
    char cubin[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_device_arch, ToolsBuildCtx, .programs = args->programs);
    EMBED_CALL(query_device_cubin, ToolsBuildCtx, .binary = args->binary, .cubin = cubin);
    unsigned long long built = 0ULL;
    int stale = !EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = cubin, .seconds = &built);
    stale = stale || !EMBED_CALL(query_device_listed, ToolsBuildCtx, .root = args->root, .tool = args->tool);
    for (unsigned int at = 0u; !stale && (at < s_device_sources.count); at += 1u)
    {
        unsigned long long seconds = 0ULL;
        stale = EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = s_device_sources.path[at],
                           .seconds = &seconds) &&
                (seconds > built);
    }
    query_device_released();
    return stale;
}

// The device build of `tool` after the host compiles of its C sources, as exact_types_device_program builds it. The
// host pass of nvcc compiles each .cu file of the tool into an object, first in s_device_objects, for the link. The
// device pass compiles each .cu file and each source of MMgr's line and the cellblock for the architecture of the part.
// Then the device link of the device objects writes the cubin beside `binary`. 1, or 0 with why
//
// Each object compiles where `every`, or where query_object_fresh finds it stale. The device link runs where `every`,
// or where query_link_needed finds the cubin older than a device object
EMBED_INLINE int query_device_built(const ToolsBuildCtx *args)
{
    const unsigned int sources = s_device_sources.count;
    const unsigned int line = s_device_line.count;
    const unsigned int objects = sources + sources + line;
    if (!EMBED_CALL(args->programs->program, QueryEachRolePathCapacityErrMsgCfg, .context = args->programs->context,
                    .role = QUERY_ROLE_NVCC, .path = s_nvcc, .capacity = EMBED_SIZEOF(s_nvcc),
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = &s_nvcc_host, .val = 0, .bytes = EMBED_SIZEOF(s_nvcc_host)});
    EMBED_CALL(query_nvcc_host, QueryNvccCtx, .words = &s_nvcc_host, .programs = args->programs);
    EMBED_CALL(query_device_arch, ToolsBuildCtx, .programs = args->programs);
    if (!EMBED_CALL(query_paths_internal.paths_alloc, QueryPathsCtx, .paths = &s_device_objects, .count = objects))
    {
        return 0;
    }
    // The compiles on the temporary tier, which the call gives back before it returns. The device link's words come
    // after them: nvcc, its host words, five of the link, the architecture, the cubin, each device object, and
    // EMBED_NULL
    const unsigned long long compile_bytes = (objects + 1ULL) * EMBED_SIZEOF(QueryCompile);
    const unsigned long long link_words = s_nvcc_host.count + sources + line + 10ULL;
    char *const cell =
        g_platform_guard->temporary_buf_alloc(compile_bytes + (link_words * EMBED_SIZEOF(const char *)), g_query_owner);
    if (cell == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("tools-build.build-failed-no-memory"));
        return 0;
    }
    QueryCompile *const compile_list = (QueryCompile *)(void *)cell;
    const char **const link = (const char **)(void *)(cell + compile_bytes);
    unsigned int compiles = 0u;
    // the host pass of the .cu files, then the device pass of the .cu files and of the line
    const QueryPaths *const lists[3] = {&s_device_sources, &s_device_sources, &s_device_line};
    for (unsigned int list = 0u; list < 3u; list += 1u)
    {
        for (unsigned int at = 0u; at < lists[list]->count; at += 1u)
        {
            const char *const source = lists[list]->path[at];
            char *const object = s_device_objects.path[s_device_objects.count];
            EMBED_CALL(query_tools_root_objects_internal.object_get, QueryToolsRootObjectsCtx, .root = args->root,
                       .objects = args->objects, .source_text = source, .object_capacity = object);
            if (list != 0u)
            {
                // the device object of the source: its host object's name, its `.o` taken for the architecture's
                const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = object, .cap = QUERY_PATH_MAX_LEN});
                VerbaLinea device = mmgr_line_over(object + length - 2u, QUERY_PATH_MAX_LEN - (length - 2u));
                mmgr_line_put(&device, ".sm_");
                mmgr_line_put(&device, s_arch);
                mmgr_line_put(&device, ".lto.o");
                (void)mmgr_line_finish(&device);
            }
            s_device_objects.count += 1u;
            if (args->every || !EMBED_CALL(query_object_fresh, ToolsBuildCtx, .source = source, .object = object))
            {
                EMBED_CALL(query_device_compile_add, ToolsBuildCtx, .compile = &compile_list[compiles],
                           .pass = (list == 0u) ? s_device_host_pass : s_device_pass,
                           .phase = (list == 0u) ? "-c" : "-dc", .includes = args->includes, .source = source,
                           .object = object);
                compiles += 1u;
            }
        }
    }
    if (!EMBED_CALL(query_compiled_at_once, ToolsBuildCtx, .compiles = compile_list, .count = compiles,
                    .err_msg = args->err_msg))
    {
        g_platform_guard->buf_release(cell, g_query_owner);
        return 0;
    }
    static char s_cubin[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_device_cubin, ToolsBuildCtx, .binary = args->binary, .cubin = s_cubin);
    // the device link only where the cubin is not there or a device object is newer than it
    if (!args->every && !EMBED_CALL(query_link_needed, ToolsBuildCtx, .binary = s_cubin, .paths = &s_device_objects,
                                    .first = sources, .count = s_device_objects.count))
    {
        g_platform_guard->buf_release(cell, g_query_owner);
        return 1;
    }
    unsigned int word_text = 0u;
    link[word_text++] = s_nvcc;
    for (unsigned int at = 0u; at < s_nvcc_host.count; at += 1u)
    {
        link[word_text++] = s_nvcc_host.word_text[at];
    }
    link[word_text++] = "-dlink";
    link[word_text++] = "-dlto";
    link[word_text++] = "-cubin";
    link[word_text++] = s_arch_word;
    link[word_text++] = "-o";
    link[word_text++] = s_cubin;
    for (unsigned int at = sources; at < s_device_objects.count; at += 1u)
    {
        link[word_text++] = s_device_objects.path[at];
    }
    link[word_text] = EMBED_NULL;
    PlatformProgram linked;
    int built = EMBED_CALL(query_started_internal.process_start, QueryStartedCtx, .started = &linked, .words = link,
                           .folder = EMBED_NULL, .output = QUERY_OUTPUT_PIPED);
    if (!built)
    {
        command_line_message_put(&(MessageCfg){.id = "tools-build.could-not-started",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"link"},
                                               .values = (const char *const[]){link[0]},
                                               .count = 1u});
    }
    VerbaLinea output;
    if (built && (EMBED_CALL(query_build_read, ToolsBuildCtx, .process = &linked, .output = &output) != 0LL))
    {
        EMBED_CALL(query_build_fail, ToolsBuildCtx, .name = s_cubin, .what = "tools-build.link-failed",
                   .output = &output, .err_msg = args->err_msg);
        built = 0;
    }
    else if (built)
    {
        g_platform_guard->buf_release(output.out, g_query_owner);
    }
    g_platform_guard->buf_release(cell, g_query_owner);
    return built;
}

// the stale tool `tool`, compiled and linked into `binary` as query_tool_built_into builds it. Its C compiler is
// `c_compiler`. Where a source needs a C++ compiler, the call finds it into `cxx_compiler`, sized for
// QUERY_PATH_MAX_LEN. 1, or 0 with why
EMBED_INLINE int query_tool_compile(const ToolsBuildCtx *args);

int query_tool_built_into(const QueryNameCapacityCtx *args)
{
    const QueryTool *const tool = EMBED_CALL(query_tools_internal.tool_by_name, QueryToolsCtx, .name = args->name);
    if (tool == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "tools-build.no-tool",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
        return 0;
    }
    char base[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_name_capacity_internal.binary_name, QueryNameCapacityCtx, .name = args->name, .binary = base,
               .capacity = EMBED_SIZEOF(base));
    VerbaLinea binary_line = {args->binary, args->capacity, 0ULL};
    mmgr_line_put(&binary_line, args->out_text);
    mmgr_line_ch(&binary_line, '/');
    mmgr_line_put(&binary_line, base);
    if (mmgr_line_finish(&binary_line) == 0ULL)
    {
        return args->binary[0] != '\0';
    }
    const int timed_stale = EMBED_CALL(query_tools_root_tool_internal.stale, QueryToolsRootToolCtx, .root = args->root,
                                       .tool = tool, .binary = args->binary) ||
                            EMBED_CALL(query_device_stale, ToolsBuildCtx, .root = args->root, .tool = tool,
                                       .programs = args->programs, .binary = args->binary);
    // the compilers of now, each empty where the machine has none: a tool that is current needs no compiler
    static char s_c[QUERY_PATH_MAX_LEN];
    static char s_cxx[QUERY_PATH_MAX_LEN];
    char unused[256];
    VerbaLinea no_reason = {unused, EMBED_SIZEOF(unused), 0ULL};
    s_c[0] = '\0';
    s_cxx[0] = '\0';
    const int has_c =
        EMBED_CALL(args->programs->program, QueryEachRolePathCapacityErrMsgCfg, .context = args->programs->context,
                   .role = QUERY_ROLE_C, .path = s_c, .capacity = EMBED_SIZEOF(s_c), .err_msg = &no_reason);
    if (!EMBED_CALL(args->programs->program, QueryEachRolePathCapacityErrMsgCfg, .context = args->programs->context,
                    .role = QUERY_ROLE_CXX, .path = s_cxx, .capacity = EMBED_SIZEOF(s_cxx), .err_msg = &no_reason))
    {
        s_cxx[0] = '\0';
    }
    // the stamp of now: the compilers, then every word that the compiles and the link of the tool take
    VerbaLinea stamp = {s_stamp_now, EMBED_SIZEOF(s_stamp_now), 0ULL};
    mmgr_line_put(&stamp, has_c ? s_c : "");
    mmgr_line_ch(&stamp, '\n');
    mmgr_line_put(&stamp, s_cxx);
    mmgr_line_ch(&stamp, '\n');
    const char *const *const lists[10] = {tool->c_flags,   tool->cxx_flags, query_mmgr_settings, query_mmgr_includes,
                                          s_tree_includes, tool->includes,  tool->link,          s_mmgr_link,
                                          tool->device,    EMBED_NULL};
    for (unsigned int list = 0u; lists[list] != EMBED_NULL; list += 1u)
    {
        EMBED_CALL(query_stamp_words, ToolsBuildCtx, .words = lists[list], .line = &stamp);
        mmgr_line_ch(&stamp, '\n');
    }
    const unsigned long long stamp_bytes = mmgr_line_finish(&stamp);
    // the stamp that the folder of the objects holds, and whether the words of now differ from it
    char stamp_path[QUERY_PATH_MAX_LEN];
    VerbaLinea stamp_path_line = {stamp_path, EMBED_SIZEOF(stamp_path), 0ULL};
    mmgr_line_put(&stamp_path_line, args->out_text);
    mmgr_line_put(&stamp_path_line, "/objects/");
    mmgr_line_put(&stamp_path_line, args->name);
    mmgr_line_put(&stamp_path_line, QUERY_STAMP_NAME);
    // the build keeps no stamp whose words or path do not fit, and every build then compiles every object
    const int stamp_known = (stamp_bytes != 0ULL) && (mmgr_line_finish(&stamp_path_line) != 0ULL);
    unsigned long long held = 0ULL;
    const int stamped = stamp_known &&
                        platform_file_read(stamp_path, s_stamp_held, EMBED_SIZEOF(s_stamp_held), &held) &&
                        (held == stamp_bytes) &&
                        (memor.cmp(&(MemoriaCfg){.src = s_stamp_held, .other = s_stamp_now, .bytes = held}) == 0);
    if (!timed_stale && stamped)
    {
        return args->binary[0] != '\0';
    }
    if (!has_c)
    {
        // the reason that the machine has no C compiler, said through the caller's own line
        (void)EMBED_CALL(args->programs->program, QueryEachRolePathCapacityErrMsgCfg,
                         .context = args->programs->context, .role = QUERY_ROLE_C, .path = s_c,
                         .capacity = EMBED_SIZEOF(s_c), .err_msg = args->err_msg);
        return 0;
    }
    const int built =
        EMBED_CALL(query_tool_compile, ToolsBuildCtx, .root = args->root, .programs = args->programs,
                   .name = args->name, .tool = tool, .out = args->out_text, .binary = args->binary, .c_compiler = s_c,
                   .cxx_compiler = s_cxx, .every = !stamped, .stamp = stamp_known ? stamp_path : EMBED_NULL,
                   .stamp_bytes = stamp_bytes, .err_msg = args->err_msg);
    g_platform_guard->buf_release(s_query_c_sources.path, g_query_owner);
    s_query_c_sources = (QueryPaths){EMBED_NULL, 0u, 0u};
    g_platform_guard->buf_release(s_query_cxx_sources.path, g_query_owner);
    s_query_cxx_sources = (QueryPaths){EMBED_NULL, 0u, 0u};
    g_platform_guard->buf_release(s_query_tool_sources.path, g_query_owner);
    s_query_tool_sources = (QueryPaths){EMBED_NULL, 0u, 0u};
    g_platform_guard->buf_release(s_query_objects.path, g_query_owner);
    s_query_objects = (QueryPaths){EMBED_NULL, 0u, 0u};
    return built;
}

EMBED_INLINE int query_tool_compile(const ToolsBuildCtx *args)
{
    const char *root = args->root;
    const char *name = args->name;
    const QueryTool *tool = args->tool;
    unsigned int c = 0u;
    unsigned int cxx = 0u;
    unsigned int tools = 0u;
    EMBED_CALL(query_tools_root_tool_c_internal.every_source, QueryToolsRootToolCCtx, .root = root, .tool = tool,
               .c = &c, .cxx = &cxx, .tools = &tools);
    const int with_cxx = (cxx != 0u) || (tools != 0u);
    if (with_cxx && !EMBED_CALL(args->programs->program, QueryEachRolePathCapacityErrMsgCfg,
                                .context = args->programs->context, .role = QUERY_ROLE_CXX, .path = args->cxx_compiler,
                                .capacity = QUERY_PATH_MAX_LEN, .err_msg = args->err_msg))
    {
        return 0;
    }
    char objects[QUERY_PATH_MAX_LEN];
    VerbaLinea objects_line = {objects, EMBED_SIZEOF(objects), 0ULL};
    mmgr_line_put(&objects_line, args->out);
    mmgr_line_put(&objects_line, "/objects/");
    mmgr_line_put(&objects_line, name);
    if ((mmgr_line_finish(&objects_line) == 0ULL) ||
        !EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = objects))
    {
        command_line_message_put(&(MessageCfg){.id = "tools-build.could-not-made",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"objects"},
                                               .values = (const char *const[]){objects},
                                               .count = 1u});
        return 0;
    }
    // MMgr's include folders first, then those of the tree, then the tool's own
    unsigned int includes = 0u;
    const char *const *const folders[3] = {query_mmgr_includes, s_tree_includes, tool->includes};
    for (unsigned int list = 0u; list < 3u; list += 1u)
    {
        unsigned int at = 0u;
        while ((folders[list][at] != EMBED_NULL) && (includes < QUERY_INCLUDES_MAX))
        {
            VerbaLinea line = {s_includes[includes], EMBED_SIZEOF(s_includes[includes]), 0ULL};
            mmgr_line_put(&line, "-I");
            mmgr_line_put(&line, root);
            mmgr_line_ch(&line, '/');
            mmgr_line_put(&line, folders[list][at]);
            includes += (mmgr_line_finish(&line) != 0ULL) ? 1u : 0u;
            at += 1u;
        }
    }
    char (*const lists[3])[QUERY_PATH_MAX_LEN] = {s_query_c_sources.path, s_query_cxx_sources.path,
                                                  s_query_tool_sources.path};
    const unsigned int counts[3] = {c, cxx, tools};
    // the call takes the objects' capacity for every source before it names one, as each compile reserves its object's
    // place
    if (!EMBED_CALL(query_paths_internal.paths_alloc, QueryPathsCtx, .paths = &s_query_objects,
                    .count = c + cxx + tools))
    {
        command_line_message_put(&(MessageCfg){.id = "tools-build.objects-could-not-given",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    // a compile for each source, and the link's words: the compiler, its output, each object, the tool's own words, and
    // the EMBED_NULL after them. They are in one cell of their count
    unsigned int tool_link_words = 0u;
    while (tool->link[tool_link_words] != EMBED_NULL)
    {
        tool_link_words += 1u;
    }
    unsigned int link_words = tool_link_words;
    unsigned int shared_link_words = 0u;
    while (s_mmgr_link[shared_link_words] != EMBED_NULL)
    {
        shared_link_words += 1u;
    }
    link_words += shared_link_words;
    // the .cu files of a device build, whose host objects the link takes too
    if ((tool->device != EMBED_NULL) && !EMBED_CALL(query_device_listed, ToolsBuildCtx, .root = root, .tool = tool))
    {
        query_device_released();
        command_line_message_put(&(MessageCfg){.id = "tools-build.objects-could-not-given",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    link_words += s_device_sources.count;
    const unsigned long long compile_bytes = (c + cxx + tools + 1ULL) * EMBED_SIZEOF(QueryCompile);
    char *const cell = g_platform_guard->temporary_buf_alloc(
        compile_bytes + ((c + cxx + tools + link_words + 4ULL) * EMBED_SIZEOF(const char *)), g_query_owner);
    if (cell == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "tools-build.compiles-could-not-given",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    // the compiles on the cell's boundary, the link's words after them
    QueryCompile *const compile_list = (QueryCompile *)(void *)cell;
    const char **const link = (const char **)(void *)(cell + compile_bytes);
    unsigned int compiles = 0u;
    unsigned int objected = 0u;
    for (unsigned int list = 0u; list < 3u; list += 1u)
    {
        for (unsigned int at = 0u; at < counts[list]; at += 1u)
        {
            const char *const source = lists[list][at];
            char *const object = s_query_objects.path[objected];
            EMBED_CALL(query_tools_root_objects_internal.object_get, QueryToolsRootObjectsCtx, .root = root,
                       .objects = objects, .source_text = source, .object_capacity = object);
            s_query_objects.count += 1u;
            if (args->every || !EMBED_CALL(query_object_fresh, ToolsBuildCtx, .source = source, .object = object))
            {
                EMBED_CALL(query_compile_add, ToolsBuildCtx, .compile = &compile_list[compiles],
                           .compiler = (list == 0u) ? args->c_compiler : args->cxx_compiler,
                           .flags = (list == 0u) ? tool->c_flags : tool->cxx_flags, .includes = includes,
                           .as_cxx = list == 1u, .source = source, .object = object);
                compiles += 1u;
            }
            objected += 1u;
        }
    }
    EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "PATH",
               .value = args->programs->run_path(args->programs->context));
    if (!EMBED_CALL(query_compiled_at_once, ToolsBuildCtx, .compiles = compile_list, .count = compiles,
                    .err_msg = args->err_msg) ||
        ((tool->device != EMBED_NULL) &&
         !EMBED_CALL(query_device_built, ToolsBuildCtx, .root = root, .programs = args->programs, .tool = tool,
                     .binary = args->binary, .objects = objects, .includes = includes, .every = args->every,
                     .err_msg = args->err_msg)))
    {
        query_device_released();
        g_platform_guard->buf_release(cell, g_query_owner);
        return 0;
    }
    // the link only where the binary is not there, or an object of the tool or a host object of its .cu files is newer
    if (!args->every &&
        !EMBED_CALL(query_link_needed, ToolsBuildCtx, .binary = args->binary, .paths = &s_query_objects, .first = 0u,
                    .count = objected) &&
        !EMBED_CALL(query_link_needed, ToolsBuildCtx, .binary = args->binary, .paths = &s_device_objects, .first = 0u,
                    .count = s_device_sources.count))
    {
        query_device_released();
        g_platform_guard->buf_release(cell, g_query_owner);
        return 1;
    }
    unsigned int word_text = 0u;
    link[word_text++] = with_cxx ? args->cxx_compiler : args->c_compiler;
    link[word_text++] = "-o";
    link[word_text++] = args->binary;
    for (unsigned int at = 0u; at < objected; at += 1u)
    {
        link[word_text++] = s_query_objects.path[at];
    }
    // the host objects of the device build's .cu files, first in its objects
    for (unsigned int at = 0u; at < s_device_sources.count; at += 1u)
    {
        link[word_text++] = s_device_objects.path[at];
    }
    // the tool's own words alone. The count of the link holds the device objects too
    for (unsigned int at = 0u; at < tool_link_words; at += 1u)
    {
        link[word_text++] = tool->link[at];
    }
    for (unsigned int at = 0u; at < shared_link_words; at += 1u)
    {
        link[word_text++] = s_mmgr_link[at];
    }
    link[word_text] = EMBED_NULL;
    PlatformProgram linked;
    int built = EMBED_CALL(query_started_internal.process_start, QueryStartedCtx, .started = &linked, .words = link,
                           .folder = EMBED_NULL, .output = QUERY_OUTPUT_PIPED);
    if (!built)
    {
        command_line_message_put(&(MessageCfg){.id = "tools-build.could-not-started",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"link"},
                                               .values = (const char *const[]){link[0]},
                                               .count = 1u});
    }
    VerbaLinea output;
    if (built && (EMBED_CALL(query_build_read, ToolsBuildCtx, .process = &linked, .output = &output) != 0LL))
    {
        EMBED_CALL(query_build_fail, ToolsBuildCtx, .name = name, .what = "tools-build.link-failed", .output = &output,
                   .err_msg = args->err_msg);
        built = 0;
    }
    else if (built)
    {
        g_platform_guard->buf_release(output.out, g_query_owner);
        // the stamp of this build, written once its link took: a build that stops before writes none
        if (args->stamp != EMBED_NULL)
        {
            (void)platform_file_written(args->stamp, s_stamp_now, args->stamp_bytes);
        }
    }
    query_device_released();
    g_platform_guard->buf_release(cell, g_query_owner);
    return built;
}
