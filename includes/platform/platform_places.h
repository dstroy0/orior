// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_places.h: the owners that the cells of the shared modules count to, as one list. The list holds no other
// thing. From this list, owners.h makes the owner table of MMgr, and platform.h makes the places of its owners. A
// module that takes cells has one line here, its identity and the name that a reader prints, unique in the list.
//
// Each program has one pool, and so one table. A program adds owners of its own at the end of the list, and the places
// of the shared owners stay as they are. PLATFORM_OWNERS_LIBRARY lists those of a library that the program links, and
// PLATFORM_OWNERS_OWN lists those of the program. The build of the program defines each of them in a header that it
// includes ahead of every source
#ifndef PLATFORM_PLACES_H
#define PLATFORM_PLACES_H

#ifndef PLATFORM_OWNERS_LIBRARY
#define PLATFORM_OWNERS_LIBRARY(owner_)
#endif
#ifndef PLATFORM_OWNERS_OWN
#define PLATFORM_OWNERS_OWN(owner_)
#endif

// clang-format off
#define PLATFORM_OWNERS(owner_)                                                     \
    owner_(g_exact_owner, "exact_types")                                            \
    owner_(g_exact_record_owner, "exact_record")                                    \
    owner_(g_engine_owner, "engine")                                                \
    owner_(g_program_owner, "program")                                              \
    owner_(g_checks_owner, "checks")                                                \
    owner_(g_checks_grown_owner, "checks_grown")                                    \
    owner_(g_command_line_owner, "command_line")                                    \
    owner_(g_bundle_owner, "bundle")                                                \
    owner_(g_comms_owner, "comms")                                                  \
    owner_(g_debug_owner, "debug")                                                  \
    owner_(g_debug_processes_owner, "debug_processes")                              \
    owner_(g_editor_owner, "editor")                                                \
    owner_(g_executables_owner, "executables")                                      \
    owner_(g_ipc_owner, "interface")                                                \
    owner_(g_machine_owner, "machine")                                              \
    owner_(g_messages_owner, "messages")                                            \
    owner_(g_notebook_owner, "notebooks")                                           \
    owner_(g_platform_owner, "platform")                                            \
    owner_(g_programs_owner, "programs")                                            \
    owner_(g_runs_owner, "runs")                                                    \
    owner_(g_sea_owner, "sea")                                                      \
    owner_(g_servers_owner, "servers")                                              \
    owner_(g_settings_owner, "machine_settings")                                    \
    owner_(g_state_owner, "state")                                                  \
    owner_(g_text_owner, "text")                                                    \
    owner_(g_tls_owner, "tls")                                                      \
    owner_(g_toolchains_owner, "toolchains")                                        \
    owner_(g_toolchains_found_owner, "toolchains_found")                            \
    owner_(g_view_owner, "view")                                                    \
    owner_(g_watch_folders_owner, "watch_folders")                                  \
    owner_(g_game_owner, "game")                                                    \
    owner_(g_owner, "gui")                                                          \
    owner_(g_framebuffer_owner, "frame_buffer_framebuffer")                         \
    owner_(g_raster_owner, "raster")                                                \
    owner_(g_query_owner, "query")                                                  \
    owner_(g_sea_work_state_owner, "sea_work_state")                                \
    owner_(g_servers_check_work_state_owner, "the tree's check")                    \
    owner_(g_lsp_files_owner, "lsp_files")                                          \
    owner_(g_overseer_owner, "overseer")                                            \
    PLATFORM_OWNERS_LIBRARY(owner_) PLATFORM_OWNERS_OWN(owner_)
// clang-format on

#endif
