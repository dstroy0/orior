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
    owner_(g_exact_owner, "exact_types")                                 \
    owner_(g_exact_record_owner, "exact_record")                         \
    owner_(g_engine_owner, "engine")                                     \
    owner_(g_program_owner, "program")                                   \
    owner_(g_checks_owner, "checks")                                     \
    owner_(g_checks_grown_owner, "checks_grown")                         \
    owner_(g_build_owner, "cli_builds")                              \
    owner_(g_bundle_owner, "cli_bundle")                             \
    owner_(g_cargo_owner, "cli_cargo_tests")                         \
    owner_(g_catalog_owner, "cli_catalog")                           \
    owner_(g_code_owner, "cli_code")                                 \
    owner_(g_command_line_owner, "cli_command_line")                 \
    owner_(g_comms_owner, "cli_comms")                               \
    owner_(g_compile_owner, "cli_compile_db")                        \
    owner_(g_containers_pane_owner, "cli_containers_pane")           \
    owner_(g_db_owner, "cli_databases")                              \
    owner_(g_db_pane_owner, "cli_db_pane")                           \
    owner_(g_debug_owner, "cli_debug")                               \
    owner_(g_debug_pane_owner, "cli_debug_pane")                     \
    owner_(g_debug_processes_owner, "debug_processes")           \
    owner_(g_defs_owner, "cli_defs")                                 \
    owner_(g_deploy_owner, "cli_deploy")                             \
    owner_(g_devcontainer_owner, "cli_devcontainer")                 \
    owner_(g_diff_view_owner, "cli_diff_view")                       \
    owner_(g_ipc_owner, "cli_interface")                             \
    owner_(g_editor_owner, "cli_editor")                             \
    owner_(g_envs_owner, "cli_envs")                                 \
    owner_(g_executables_owner, "cli_executables")                   \
    owner_(g_files_views_owner, "cli_files_views")                   \
    owner_(g_forge_comments_owner, "cli_forge_comments")             \
    owner_(g_git_owner, "cli_git")                                   \
    owner_(g_git_log_owner, "cli_git_log")                           \
    owner_(g_gradle_owner, "cli_gradle")                             \
    owner_(g_grammars_owner, "cli_grammars")                         \
    owner_(g_ipp_owner, "cli_ipp")                                   \
    owner_(g_job_runs_owner, "cli_job_runs")                         \
    owner_(g_leaves_owner, "cli_leaves")                             \
    owner_(g_line_catalog_owner, "cli_line_catalog")                 \
    owner_(g_lsp_files_owner, "cli_lsp_files")                       \
    owner_(g_machine_owner, "cli_machine")                           \
    owner_(g_maven_model_owner, "cli_maven_model")                   \
    owner_(g_messages_owner, "cli_messages")                         \
    owner_(g_notebook_owner, "cli_notebooks")                        \
    owner_(g_notebook_open_owner, "cli_notebook_open")               \
    owner_(g_overseer_owner, "cli_overseer")                         \
    owner_(g_scripts_owner, "cli_scripts")                           \
    owner_(g_preview_owner, "cli_preview")                           \
    owner_(g_skeleton_owner, "r2d_skeleton")                         \
    owner_(g_game_editor_owner, "r2d_game_editor")                   \
    owner_(g_quick_owner, "cli_quick")                               \
    owner_(g_remote_owner, "cli_remote")                             \
    owner_(g_vim_owner, "cli_vim")                                   \
    owner_(g_widgets_owner, "cli_widgets")                           \
    owner_(g_platform_owner, "cli_platform")                         \
    owner_(g_plugins_owner, "cli_plugins")                           \
    owner_(g_print_owner, "cli_print")                               \
    owner_(g_profile_owner, "cli_profile")                           \
    owner_(g_profile_pane_owner, "cli_profile_pane")                 \
    owner_(g_programs_owner, "cli_programs")                         \
    owner_(g_purpose_owner, "cli_purpose")                           \
    owner_(g_python_owner, "cli_python_paths")                       \
    owner_(g_qry_listing_owner, "cli_qry_listed")                    \
    owner_(g_queue_owner, "cli_queue")                               \
    owner_(g_requests_owner, "cli_requests")                         \
    owner_(g_review_owner, "cli_review")                             \
    owner_(g_runs_owner, "cli_runs")                                 \
    owner_(g_schema_owner, "cli_schemas")                            \
    owner_(g_scons_work_states_owner, "cli_scons_work_states")       \
    owner_(g_sea_owner, "cli_sea")                                   \
    owner_(g_sea_work_state_owner, "cli_sea_work_state")             \
    owner_(g_search_owner, "cli_files_search")                       \
    owner_(g_search_pane_owner, "cli_search_pane")                   \
    owner_(g_servers_owner, "cli_servers")                           \
    owner_(g_servers_check_owner, "cli_servers_check")               \
    owner_(g_servers_check_work_state_owner, "the tree's check")     \
    owner_(g_servers_edits_owner, "cli_servers_edits")               \
    owner_(g_servers_launch_owner, "servers_launch")             \
    owner_(g_settings_owner, "machine_settings")                         \
    owner_(g_shape_owner, "cli_shape")                               \
    owner_(g_state_owner, "cli_state")                               \
    owner_(g_templates_owner, "cli_templates")                       \
    owner_(g_terminal_owner, "cli_terminal")                         \
    owner_(g_test_report_owner, "cli_test_report")                   \
    owner_(g_tests_owner, "cli_tests")                               \
    owner_(g_tests_pane_owner, "cli_tests_pane")                     \
    owner_(g_text_owner, "cli_text")                                 \
    owner_(g_tls_owner, "cli_tls")                                   \
    owner_(g_toolchains_owner, "cli_toolchains")                     \
    owner_(g_toolchains_found_owner, "cli_toolchains_found")         \
    owner_(g_toolchains_words_owner, "command_line_toolchains_words")         \
    owner_(g_trust_owner, "cli_trust")                               \
    owner_(g_versions_owner, "cli_version_catalogs")                 \
    owner_(g_view_owner, "cli_view")                                 \
    owner_(g_views_owner, "cli_views")                               \
    owner_(g_watch_owner, "cli_watch")                               \
    owner_(g_watch_folders_owner, "cli_watch_folders")               \
    owner_(g_xml_owner, "cli_xml")                                   \
    owner_(g_game_owner, "game")                                         \
    owner_(g_r2d_owner, "r2d")                                       \
    owner_(g_base_owner, "gui_base")                                 \
    owner_(g_owner, "gui")                                           \
    owner_(g_framebuffer_owner, "frame_buffer_framebuffer")                   \
    owner_(g_icons_owner, "window_icons")                               \
    owner_(g_lattice_owner, "gui_lattice")                           \
    owner_(g_pads_owner, "gui_pads")                                 \
    owner_(g_raster_owner, "gui_raster")                             \
    owner_(g_query_owner, "cli_query")
// clang-format on

#endif
