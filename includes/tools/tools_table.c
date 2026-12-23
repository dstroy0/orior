// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tools_table.c: every C program that a loop runs, a row each. That is its sources, its includes, its language and
// flags, how it links, and the folders whose headers make it stale. Also the file definitions that every program of a
// run links. A pattern names one file, or the files of one folder by their extension with a star before it, from the
// top of the tree. A list of them ends at NULL
#include "tools_internal.h"

// the sources of the file definitions, which every program of a run links (includes/file_defs)
const char *const g_query_file_defs[] = {"includes/file_defs/qry/writer/*.c",
                                         "includes/platform/windows/windows_qry_run.c",
                                         "includes/platform/posix/posix_qry_run.c",
                                         "includes/parsers/line_read.c",
                                         "includes/file_defs/qry/qry_read.c",
                                         "includes/file_defs/ksg/ksg_seal.c",
                                         "includes/file_defs/ksg/ksg_writing.c",
                                         "includes/parsers/who.c",
                                         "src/cu/transpiler/lstar/protocol/table_text.c",
                                         "includes/file_defs/krep/krep_records/*.c",
                                         "includes/file_defs/kfile_lines/kfile_lines.c",
                                         "includes/file_paging/*.c",
                                         "includes/file_defs/kqr/kqr_record/*.c",
                                         "includes/file_defs/ksc/ksc.c",
                                         "includes/file_defs/kdm/kdm.c",
                                         "includes/file_defs/krf/krf.c",
                                         NULL};

// MMgr, which every program of the tree writes, copies, compares and scans its text through. Its modules' sources,
// each folder's, and of impensa_ancorae_acus's profiles, each a source of its own. Of those profiles, MMgr's build
// takes generic where nothing names another
const char *const g_query_mmgr[] = {
    "includes/mmgr/src/ascii_persona_bitorum/*.c", "includes/mmgr/src/bitorum_introitus_exitus/*.c",
    "includes/mmgr/src/cellularum_laboro/*.c", "includes/mmgr/src/clz/*.c", "includes/mmgr/src/endian/*.c",
    "includes/mmgr/src/fractio/*.c",
    // the cellblock through the platform's unit, which leaves out the weak table of no owners (platform_carcer.c)
    "includes/mmgr/src/impensa_ancorae_acus/impensa_ancorae_acus.c",
    "includes/mmgr/src/impensa_ancorae_acus/impensa_ancorae_acus_generic.c", "includes/platform/platform_carcer.c",
    "includes/mmgr/src/memoria_anularis/*.c", "includes/mmgr/src/memoria_externa/*.c",
    "includes/mmgr/src/memoria_operor/*.c", "includes/mmgr/src/memoria_vector/*.c",
    "includes/mmgr/src/memoriam_praetereo/*.c", "includes/mmgr/src/numeros_scribo/*.c",
    "includes/mmgr/src/octetus_introitus_exitus/*.c", "includes/mmgr/src/proximus_operor/*.c",
    "includes/mmgr/src/spatium/*.c", "includes/mmgr/src/transformo/*.c", "includes/mmgr/src/verba_scribo/*.c",
    "includes/mmgr/src/verbum_scrutor/*.c",
    // the platform: main and the process stage, the pool, and the calls into the system. It defines the host's
    // address wait, wake and clock, which the turnstiles of LocusCarcerum sleep, wake and stamp through. Every program
    // defines program_main and no main
    "includes/platform/platform_process.c", "includes/platform/platform_pool.c", "includes/platform/platform_file.c",
    "includes/platform/windows/platform_windows.c", "includes/platform/posix/platform_posix.c",
    "includes/platform/posix/linux/platform_linux.c", "includes/platform/posix/macos/platform_macos.c",
    "includes/platform/platform_shared.c",
    // The calls of the kernel with no C library. On Linux, also the entry of the image and its thread storage
    // (linux_runtime.c), as ui/cli/build.sh links every program. On macOS the same calls go through libSystem
    // (macos_calls.c). Each file compiles to nothing on the other system
    "includes/platform/posix/posix_kernel_shared.c", "includes/platform/posix/posix_resolver.c",
    "includes/platform/posix/posix_zone.c", "includes/platform/posix/linux/linux_calls.c",
    "includes/platform/posix/linux/linux_socket_calls.c", "includes/platform/posix/linux/linux_process_calls.c",
    "includes/platform/posix/linux/linux_terminal_calls.c", "includes/platform/posix/linux/linux_runtime.c",
    "includes/platform/posix/macos/macos_calls.c",
#if defined(__linux__)
    // the four calls of memory that the compiler emits, from MMgr, since a program of Linux links no C library
    "includes/mmgr/src/config/mmgr_string_shim.c",
#endif
    NULL};

const char *const g_query_mmgr_line[] = {"includes/mmgr/src/ascii_persona_bitorum/*.c",
                                         "includes/mmgr/src/verba_scribo/*.c",
                                         "includes/mmgr/src/cellularum_laboro/*.c",
                                         "includes/mmgr/src/clz/*.c",
                                         "includes/mmgr/src/fractio/*.c",
                                         "includes/mmgr/src/memoria_operor/*.c",
                                         "includes/mmgr/src/proximus_operor/*.c",
                                         "includes/mmgr/src/transformo/*.c",
                                         "includes/mmgr/src/verbum_scrutor/*.c",
                                         "includes/mmgr/src/impensa_ancorae_acus/impensa_ancorae_acus.c",
                                         "includes/mmgr/src/impensa_ancorae_acus/impensa_ancorae_acus_generic.c",
                                         NULL};

const char *const g_query_device_cellblock[] = {"includes/platform/platform_carcer.c", NULL};

// MMgr's include folders, from the top of the tree, and the settings its build takes, given every compile
const char *const g_query_mmgr_includes[] = {"includes/mmgr/include", "includes/mmgr/src",
                                             "includes/embedded_types/include", "includes/mmgr/test/support", NULL};

const char *const g_query_mmgr_settings[] = {"-DMMGR_ENABLE_DMA=0", "-DMMGR_ENABLE_EXTRAM=0", "-DMMGR_ALIGN_BYTES=32",
                                             "-DMMGR_CARCER_OWNERS=1024u",
#if defined(__linux__) && defined(__aarch64__)
                                             // the atomics inline, as atomic_words_of in ui/cli/build.sh writes them:
                                             // the outline helpers need the C library
                                             "-mno-outline-atomics",
#endif
                                             NULL};

// the folders the file definitions' headers are in beyond their sources' own
const char *const g_query_file_defs_headers[] = {"includes/file_defs", "includes/parsers",
                                                 "src/cu/transpiler/lstar/protocol", NULL};

// the interface every program that starts a probe links
static const char *const s_interface[] = {"src/cu/transpiler/lstar/interface/lstar_interface.c",
                                          "includes/platform/windows/windows_probe.c",
                                          "includes/platform/posix/posix_probe.c",
                                          "includes/platform/windows/platform_windows_programs.c",
                                          "includes/platform/posix/platform_posix_programs.c",
                                          "includes/platform/posix/linux/platform_linux_programs.c",
                                          "includes/platform/posix/macos/platform_macos_programs.c",
                                          "src/cu/transpiler/lstar/interface/interface_names.c",
                                          NULL};

// the code generator, compiled as C++, and the sources every reader of it skips
static const char *const s_codegen[] = {"src/cu/engine/rmc/*.cu", "includes/file_defs/krs/ruleset_flat/*.cu", NULL};

static const char *const s_codegen_skipped[] = {"asm_printer_", "codegen", NULL};

static const char *const s_c11[] = {"-std=c11", "-O2", "-Wall", "-Wextra", NULL};

static const char *const s_c11_plain[] = {"-std=c11", "-O2", "-Wall", NULL};

// A C++ unit calls MMgr through designated initializers, and the members it does not name are 0 by the contract of
// each Cfg. The g++ compiler warns on each such member where C does not, and the C++ flags turn that warning off
static const char *const s_cxx17[] = {"-std=c++17", "-O2", "-Wall", "-Wextra", "-Wno-missing-field-initializers", NULL};

static const char *const s_cxx17_plain[] = {"-std=c++17", "-O2", "-Wall", NULL};

// the seal of the tessera daemon, which builds as C++20 on the host
static const char *const s_cxx20[] = {"-std=c++20", "-O2", "-Wall", "-Wno-missing-field-initializers", NULL};

static const char *const s_none[] = {NULL};

static const char *const s_engine[] = {"src/cu/engine", NULL};

static const char *const s_static[] = {"-static", NULL};

static const char *const s_bus_clock[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/bus_clock.c",
                                          "includes/platform/windows/windows_mmio_read.c",
                                          "src/cu/transpiler/lstar/protocol/query/query_put.c", NULL};

static const char *const s_bus_clock_headers[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding",
                                                  "src/cu/transpiler/lstar/protocol/query", NULL};

static const char *const s_qry_writer[] = {"includes/file_defs/qry/qry_writer.c",
                                           "includes/file_defs/qry/qry_writer_files.c",
                                           "includes/file_defs/qry/writer/*.c",
                                           "includes/platform/windows/windows_qry_run.c",
                                           "includes/platform/posix/posix_qry_run.c",
                                           "includes/file_defs/qry/qry_read.c",
                                           "includes/file_defs/ksg/ksg_seal.c",
                                           "includes/file_defs/ksg/ksg_writing.c",
                                           NULL};

static const char *const s_protocol[] = {"src/cu/transpiler/lstar/protocol", NULL};

// The client of the tessera daemon that a program of the part links, and its seal that hashes the signum of a job.
// Then the link of the platform that joins the daemon, and the programs of the platform that start the daemon where
// none runs
static const char *const s_tessera_client[] = {"includes/tessera/tessera_client_socket.c",
                                               "includes/tessera/tessera_client_jobs.c",
                                               "includes/tessera/tessera_paths.c",
                                               "includes/tessera/tessera_frame.c",
                                               "includes/tessera/tessera_self.c",
                                               "includes/platform/windows/windows_tessera_link.c",
                                               "includes/platform/posix/posix_tessera_link.c",
                                               "includes/platform/windows/platform_windows_programs.c",
                                               "includes/platform/posix/platform_posix_programs.c",
                                               "includes/platform/posix/linux/platform_linux_programs.c",
                                               "includes/platform/posix/macos/platform_macos_programs.c",
                                               NULL};

static const char *const s_tessera_seal[] = {"includes/codecs/obsignatio/obsignatio_hash.cu",
                                             "includes/codecs/obsignatio/obsignatio_seal.cu", NULL};

// The platform of the device and the job interface of tessera, which nvcc compiles in two passes. Then the defaults of
// the settings of the device, a unit of C on the host alone (exact_types_device_line)
static const char *const s_device_platform[] = {"includes/platform/platform_device.cu",
                                                "includes/tessera/tessera_job.cu", NULL};

static const char *const s_device_defaults[] = {"includes/platform/platform_device_defaults.c", NULL};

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
                                          NULL};

static const char *const s_cubin_listing[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_listing.c",
                                              "src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_listing/*.c",
                                              "src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_write.c",
                                              "src/cu/transpiler/vendor_bin_layouts/container_write.c",
                                              "src/cu/transpiler/vendor_bin_layouts/container_pattern.c",
                                              "src/cu/transpiler/vendor_bin_layouts/container_layout.c",
                                              NULL};

static const char *const s_stick_query[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/measuring_stick_query.c",
                                            "src/cu/transpiler/vendor_bin_layouts/nvidia/measuring_stick_query/*.c",
                                            "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_read.c",
                                            "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/choices.c",
                                            "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_print.c",
                                            NULL};

static const char *const s_pthread_c[] = {"-std=c11", "-O2", "-Wall", "-Wextra", "-pthread", NULL};

static const char *const s_pthread[] = {"-pthread", NULL};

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
                                          NULL};

static const char *const s_khw_learn_headers[] = {
    "src/cu/transpiler/lstar/protocol/teacher", "src/cu/transpiler/lstar/protocol/query",
    "src/cu/transpiler/lstar/protocol/gate", "src/cu/transpiler/lstar/protocol/order", NULL};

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
                                                  NULL};

static const char *const s_sass_listing_seeds[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/sass_listing_seeds.c",
                                                   "src/cu/transpiler/vendor_bin_layouts/nvidia/sass_listing_seeds/*.c",
                                                   "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_read.c",
                                                   "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/choices.c",
                                                   "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/seed.c",
                                                   "includes/parsers/line_read.c",
                                                   NULL};

static const char *const s_krs_write[] = {"includes/file_defs/krs/krs_write.c", "includes/file_defs/krs/krs_write/*.c",
                                          "includes/file_defs/vendor_writer_run.c", NULL};

// the word web and the precepts the words go over
static const char *const s_rmc[] = {"src/cu/engine/rmc", NULL};

static const char *const s_gsm_write[] = {"includes/file_defs/gsm/gsm_write.c",
                                          "includes/file_defs/vendor_writer_run.c", NULL};

static const char *const s_member_c[] = {"includes/file_defs/qry/writer/*.c",
                                         "includes/platform/windows/windows_qry_run.c",
                                         "includes/platform/posix/posix_qry_run.c",
                                         "includes/file_defs/qry/qry_read.c",
                                         "includes/file_defs/ksg/ksg_seal.c",
                                         "includes/file_defs/ksg/ksg_writing.c",
                                         NULL};

// The regular expressions that the table's tools read their texts by (table_regexp.h). The tools take their cells from
// table_regexp_cells.c. The CLI has regexp_cells.c for its own pool, and that file is not in this list
static const char *const s_regexp_c[] = {"includes/regexp/regexp_atoms.c",
                                         "includes/regexp/regexp_characters.c",
                                         "includes/regexp/regexp_match.c",
                                         "includes/regexp/regexp_names.c",
                                         "includes/regexp/regexp_read.c",
                                         "includes/regexp/regexp_walk.c",
                                         "src/cu/transpiler/lstar/protocol/table/table_regexp_cells.c",
                                         NULL};

static const char *const s_klq_write[] = {"includes/file_defs/klq/klq_write/klq_write.cu", NULL};

static const char *const s_klq_includes[] = {"src/cu/engine", "src/cu/engine/rmc", "includes/parsers",
                                             "src/cu/transpiler/lstar/protocol", NULL};

static const char *const s_klq_write_headers[] = {"src/cu/transpiler/lstar/protocol",
                                                  "src/cu/transpiler/lstar/protocol/table", NULL};

static const char *const s_klq_identity_c[] = {"src/cu/transpiler/lstar/protocol/teacher/run_channel/*.c",
                                               "src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe/constant.c",
                                               "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_read.c",
                                               "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/choices.c",
                                               "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_print.c",
                                               "src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine/schedule.c",
                                               "src/cu/transpiler/lstar/protocol/overseer/*.c",
                                               "src/cu/transpiler/lstar/protocol/gate/chain_build.c",
                                               "src/cu/transpiler/lstar/protocol/gate/descent_placed.c",
                                               "includes/instrument/orior/orior_core.c",
                                               "includes/instrument/orior/orior_field.c",
                                               "includes/instrument/orior/orior_steer.c",
                                               "includes/instrument/orior/orior_steer_count.c",
                                               "includes/instrument/orior/orior_steer_plan.c",
                                               "includes/instrument/orior/scan.c",
                                               "includes/exact_types/integers/exact_integer_add.c",
                                               "includes/exact_types/integers/exact_integer_limbs.c",
                                               "includes/exact_types/integers/exact_integer_multiply.c",
                                               "includes/exact_types/integers/exact_integer_divide.c",
                                               "includes/exact_types/integers/exact_integer_gcd.c",
                                               "includes/exact_types/integers/exact_integer_decimal.c",
                                               "includes/exact_types/integers/exact_integer_hash.c",
                                               NULL};

static const char *const s_klq_identity_cxx[] = {"src/cu/transpiler/lstar/protocol/table/klq_identity.cu",
                                                 "src/cu/transpiler/lstar/protocol/table/identity/*.cu",
                                                 "includes/file_defs/klq/query_trace.cu", NULL};

static const char *const s_klq_identity_includes[] = {"src/cu/engine",
                                                      "src/cu/engine/rmc",
                                                      "includes/parsers",
                                                      "src/cu/transpiler/lstar/protocol",
                                                      "src/cu/transpiler/lstar/protocol/table",
                                                      "includes/instrument/orior",
                                                      "includes/exact_types/integers",
                                                      NULL};

static const char *const s_klq_identity_headers[] = {"src/cu/transpiler/lstar/protocol",
                                                     "src/cu/transpiler/lstar/protocol/teacher", NULL};

static const char *const s_klq_decoder_cxx[] = {"src/cu/transpiler/lstar/protocol/table/klq_decoder.cu",
                                                "src/cu/transpiler/lstar/protocol/table/decoder/*.cu",
                                                "includes/file_defs/klq/query_trace.cu", NULL};

static const char *const s_klq_decoder_includes[] = {"src/cu/transpiler/lstar/protocol/table", "includes/parsers",
                                                     "src/cu/transpiler/lstar/protocol", NULL};

static const char *const s_tables_funnel[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/tables/tables_funnel.c",
                                              "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/funnel.c",
                                              "includes/parsers/line_read.c", NULL};

static const char *const s_tables_read[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/tables/tables_read.c",
                                            "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_read.c",
                                            "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/choices.c",
                                            "src/cu/transpiler/vendor_bin_layouts/nvidia/tables/nvidia_print.c",
                                            "src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe/constant.c",
                                            "includes/parsers/line_read.c",
                                            NULL};

static const char *const s_tables_read_headers[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/tables",
                                                    "src/cu/transpiler/vendor_bin_layouts/nvidia/cubin_safe", NULL};

static const char *const s_kdecode[] = {"src/cu/transpiler/lstar/protocol/kdecode/kdecode.c",
                                        "src/cu/transpiler/lstar/protocol/kdecode/kdecode/*.c", NULL};

static const char *const s_kdecode_headers[] = {"src/cu/transpiler/lstar/protocol/kdecode/orior_kdecode",
                                                "src/cu/transpiler/lstar/protocol", "includes/file_defs/kqr", NULL};

static const char *const s_stick_read[] = {"src/cu/transpiler/vendor_bin_layouts/nvidia/measuring_stick_read.c",
                                           "src/cu/transpiler/vendor_bin_layouts/nvidia/measuring_stick_read/*.c",
                                           NULL};

static const char *const s_stick_engine_c[] = {
    "src/cu/transpiler/vendor_bin_layouts/nvidia/sass_machine/*.c",
    "src/cu/transpiler/vendor_bin_layouts/nvidia/sass_assemble/*.c",
    "src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/interface_sass_probe_class.c",
    "includes/exact_types/integers/exact_integer_add.c",
    "includes/exact_types/integers/exact_integer_limbs.c",
    "includes/exact_types/integers/exact_integer_multiply.c",
    "includes/exact_types/integers/exact_integer_divide.c",
    "includes/exact_types/integers/exact_integer_gcd.c",
    "includes/exact_types/integers/exact_integer_decimal.c",
    "includes/exact_types/integers/exact_integer_hash.c",
    NULL};

static const char *const s_stick_engine_keys[] = {"src/cu/engine/analysis/keymath/keymath.cu",
                                                  "src/cu/engine/analysis/key_schedule/key_schedule.cu", NULL};

static const char *const s_stick_engine_targets[] = {
    "src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/cu_target.cu",
    "src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding/sass_target.cu", NULL};

static const char *const s_stick_engine_tool[] = {
    "src/cu/transpiler/vendor_bin_layouts/nvidia/measuring_stick_engine.cpp", NULL};

static const char *const s_stick_engine_includes[] = {"src/cu/engine",
                                                      "src/cu/engine/includes/codecs/crc",
                                                      "src/cu/engine/analysis/cycle",
                                                      "src/cu/engine/rmc",
                                                      "includes/parsers",
                                                      "src/cu/engine/analysis/keymath",
                                                      "src/cu/engine/analysis/key_schedule",
                                                      "includes/exact_types/integers",
                                                      "src/cu/transpiler/vendor_bin_layouts/nvidia/scaffolding",
                                                      "utils/test/src/cu/engine/analysis/cycle",
                                                      "src/cu/transpiler/lstar/interface",
                                                      NULL};

static const char *const s_stick_engine_headers[] = {"utils/test/src/cu/transpiler/lstar/interface",
                                                     "src/cu/transpiler/lstar/interface", NULL};

const QueryTool g_query_tools[] = {
    {"orior_bus_clock",
     {s_bus_clock, NULL},
     {NULL},
     s_none,
     1,
     s_none,
     s_none,
     s_c11,
     s_none,
     s_none,
     s_bus_clock_headers},
    {"orior_qry_writer", {s_qry_writer, NULL}, {NULL}, s_none, 0, s_none, s_none, s_c11, s_none, s_none, s_protocol},
    {"orior_cubin_run",
     {s_cubin_run, s_tessera_client, s_device_defaults, NULL},
     {s_tessera_seal, NULL},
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
     {s_cubin_listing, s_interface, NULL},
     {NULL},
     s_none,
     1,
     s_none,
     s_engine,
     s_c11,
     s_none,
     s_none,
     s_none},
    {"orior_measuring_stick_query",
     {s_stick_query, s_interface, NULL},
     {NULL},
     s_none,
     1,
     s_none,
     s_engine,
     s_pthread_c,
     s_none,
     s_pthread,
     s_none},
    {"orior_khw_learn",
     {s_khw_learn, s_interface, NULL},
     {NULL},
     s_none,
     1,
     s_none,
     s_engine,
     s_c11,
     s_none,
     s_none,
     s_khw_learn_headers},
    {"orior_khw_machine_write",
     {s_khw_machine_write, NULL},
     {NULL},
     s_none,
     1,
     s_none,
     s_none,
     s_c11_plain,
     s_none,
     s_none,
     s_none},
    {"orior_sass_listing_seeds",
     {s_sass_listing_seeds, s_member_c, NULL},
     {NULL},
     s_none,
     0,
     s_none,
     s_none,
     s_c11,
     s_none,
     s_none,
     s_none},
    {"orior_krs_write",
     {s_krs_write, s_interface, NULL},
     {NULL},
     s_none,
     1,
     s_none,
     s_engine,
     s_c11,
     s_none,
     s_none,
     s_rmc},
    {"orior_gsm_write",
     {s_gsm_write, s_interface, NULL},
     {NULL},
     s_none,
     1,
     s_none,
     s_engine,
     s_c11,
     s_none,
     s_none,
     s_none},
    {"orior_klq_write",
     {s_member_c, NULL},
     {s_codegen, s_klq_write, NULL},
     s_none,
     0,
     s_codegen_skipped,
     s_klq_includes,
     s_c11,
     s_cxx17,
     s_static,
     s_klq_write_headers},
    {"orior_klq_identity",
     {s_klq_identity_c, s_interface, s_regexp_c, NULL},
     {s_codegen, s_klq_identity_cxx, NULL},
     s_none,
     1,
     s_codegen_skipped,
     s_klq_identity_includes,
     s_c11,
     s_cxx17,
     s_static,
     s_klq_identity_headers},
    {"orior_klq_decoder",
     {s_member_c, s_regexp_c, NULL},
     {s_klq_decoder_cxx, NULL},
     s_none,
     0,
     s_none,
     s_klq_decoder_includes,
     s_c11,
     s_cxx17,
     s_static,
     s_protocol},
    {"orior_tables_funnel",
     {s_tables_funnel, s_member_c, NULL},
     {NULL},
     s_none,
     0,
     s_none,
     s_none,
     s_c11,
     s_none,
     s_none,
     s_none},
    {"orior_tables_read",
     {s_tables_read, s_member_c, NULL},
     {NULL},
     s_none,
     0,
     s_none,
     s_none,
     s_c11,
     s_none,
     s_none,
     s_tables_read_headers},
    {"orior_kdecode", {s_kdecode, NULL}, {NULL}, s_none, 1, s_none, s_none, s_c11, s_none, s_none, s_kdecode_headers},
    {"orior_measuring_stick_read",
     {s_stick_read, NULL},
     {NULL},
     s_none,
     1,
     s_none,
     s_none,
     s_c11,
     s_none,
     s_none,
     s_none},
    {"orior_measuring_stick_engine",
     {s_stick_engine_c, s_regexp_c, NULL},
     {s_stick_engine_keys, s_codegen, s_stick_engine_targets, NULL},
     s_stick_engine_tool,
     1,
     s_codegen_skipped,
     s_stick_engine_includes,
     s_c11,
     s_cxx17_plain,
     g_query_threads_link,
     s_stick_engine_headers},
    {NULL, {NULL}, {NULL}, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL}};
