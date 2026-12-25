// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_places.h: the owners that the cells of every program count to, as one list. The list holds no other thing.
// From this list, owners.h makes the owner table of MMgr, and platform.h makes the places of its owners. A
// module that takes cells has one line here, its identity and the name that a reader prints, unique in the list. Each
// program has one pool, and so one table holds the owners of the engine, of the command line and of the window alike
#ifndef PLATFORM_PLACES_H
#define PLATFORM_PLACES_H

// clang-format off
#define PLATFORM_OWNERS(owner_)                                          \
    owner_(g_exact_owner, "exact_types")                                        \
    owner_(g_exact_record_owner, "exact_record")                                \
    owner_(g_engine_owner, "engine")                                            \
    owner_(g_program_owner, "program")                                          \
    owner_(g_checks_owner, "checks")                                            \
    owner_(g_checks_grown_owner, "checks_grown")                                \
    owner_(g_build_owner, "builds")                                             \
    owner_(g_bundle_owner, "bundle")                                            \
    owner_(g_cargo_owner, "cargo_tests")                                        \
    owner_(g_catalog_owner, "catalog")                                          \
    owner_(g_code_owner, "code")                                                \
    owner_(g_command_line_owner, "command_line")                                \
    owner_(g_comms_owner, "comms")                                              \
    owner_(g_compile_owner, "compile_db")                                       \
    owner_(g_containers_pane_owner, "containers_pane")                          \
    owner_(g_db_owner, "databases")                                             \
    owner_(g_db_pane_owner, "db_pane")                                          \
    owner_(g_debug_owner, "debug")                                              \
    owner_(g_debug_pane_owner, "debug_pane")                                    \
    owner_(g_debug_processes_owner, "debug_processes")                          \
    owner_(g_defs_owner, "defs")                                                \
    owner_(g_deploy_owner, "deploy")                                            \
    owner_(g_devcontainer_owner, "devcontainer")                                \
    owner_(g_diff_view_owner, "diff_view")                                      \
    owner_(g_ipc_owner, "interface")                                            \
    owner_(g_editor_owner, "editor")                                            \
    owner_(g_envs_owner, "envs")                                                \
    owner_(g_executables_owner, "executables")                                  \
    owner_(g_files_views_owner, "files_views")                                  \
    owner_(g_forge_comments_owner, "forge_comments")                            \
    owner_(g_git_owner, "git")                                                  \
    owner_(g_git_log_owner, "git_log")                                          \
    owner_(g_gradle_owner, "gradle")                                            \
    owner_(g_grammars_owner, "grammars")                                        \
    owner_(g_ipp_owner, "ipp")                                                  \
    owner_(g_job_runs_owner, "job_runs")                                        \
    owner_(g_leaves_owner, "leaves")                                            \
    owner_(g_line_catalog_owner, "line_catalog")                                \
    owner_(g_lsp_files_owner, "lsp_files")                                      \
    owner_(g_machine_owner, "machine")                                          \
    owner_(g_maven_model_owner, "maven_model")                                  \
    owner_(g_messages_owner, "messages")                                        \
    owner_(g_notebook_owner, "notebooks")                                       \
    owner_(g_notebook_open_owner, "notebook_open")                              \
    owner_(g_overseer_owner, "overseer")                                        \
    owner_(g_scripts_owner, "scripts")                                          \
    owner_(g_preview_owner, "preview")                                          \
    owner_(g_skeleton_owner, "r2d_skeleton")                                    \
    owner_(g_game_editor_owner, "r2d_game_editor")                              \
    owner_(g_quick_owner, "quick")                                              \
    owner_(g_remote_owner, "remote")                                            \
    owner_(g_vim_owner, "vim")                                                  \
    owner_(g_widgets_owner, "widgets")                                          \
    owner_(g_platform_owner, "platform")                                        \
    owner_(g_plugins_owner, "plugins")                                          \
    owner_(g_print_owner, "print")                                              \
    owner_(g_profile_owner, "profile")                                          \
    owner_(g_profile_pane_owner, "profile_pane")                                \
    owner_(g_programs_owner, "programs")                                        \
    owner_(g_purpose_owner, "purpose")                                          \
    owner_(g_python_owner, "python_paths")                                      \
    owner_(g_qry_listing_owner, "qry_listed")                                   \
    owner_(g_queue_owner, "queue")                                              \
    owner_(g_requests_owner, "requests")                                        \
    owner_(g_review_owner, "review")                                            \
    owner_(g_runs_owner, "runs")                                                \
    owner_(g_schema_owner, "schemas")                                           \
    owner_(g_scons_work_states_owner, "scons_work_states")                      \
    owner_(g_sea_owner, "sea")                                                  \
    owner_(g_sea_work_state_owner, "sea_work_state")                            \
    owner_(g_search_owner, "files_search")                                      \
    owner_(g_search_pane_owner, "search_pane")                                  \
    owner_(g_servers_owner, "servers")                                          \
    owner_(g_servers_check_owner, "servers_check")                              \
    owner_(g_servers_check_work_state_owner, "the tree's check")                \
    owner_(g_servers_edits_owner, "servers_edits")                              \
    owner_(g_servers_launch_owner, "servers_launch")                            \
    owner_(g_settings_owner, "machine_settings")                                \
    owner_(g_shape_owner, "shape")                                              \
    owner_(g_state_owner, "state")                                              \
    owner_(g_templates_owner, "templates")                                      \
    owner_(g_terminal_owner, "terminal")                                        \
    owner_(g_test_report_owner, "test_report")                                  \
    owner_(g_tests_owner, "tests")                                              \
    owner_(g_tests_pane_owner, "tests_pane")                                    \
    owner_(g_text_owner, "text")                                                \
    owner_(g_tls_owner, "tls")                                                  \
    owner_(g_toolchains_owner, "toolchains")                                    \
    owner_(g_toolchains_found_owner, "toolchains_found")                        \
    owner_(g_toolchains_words_owner, "command_line_toolchains_words")           \
    owner_(g_trust_owner, "trust")                                              \
    owner_(g_versions_owner, "version_catalogs")                                \
    owner_(g_view_owner, "view")                                                \
    owner_(g_views_owner, "views")                                              \
    owner_(g_watch_owner, "watch")                                              \
    owner_(g_watch_folders_owner, "watch_folders")                              \
    owner_(g_xml_owner, "xml")                                                  \
    owner_(g_game_owner, "game")                                                \
    owner_(g_r2d_owner, "r2d")                                                  \
    owner_(g_base_owner, "base")                                                \
    owner_(g_owner, "gui")                                                      \
    owner_(g_framebuffer_owner, "frame_buffer_framebuffer")                     \
    owner_(g_icons_owner, "window_icons")                                       \
    owner_(g_lattice_owner, "lattice")                                          \
    owner_(g_pads_owner, "pads")                                                \
    owner_(g_raster_owner, "raster")                                            \
    owner_(g_query_owner, "query")
// clang-format on

#endif
