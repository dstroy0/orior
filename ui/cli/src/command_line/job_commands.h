// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// job_commands.h: the commands of the jobs and of the lines of the run on display. The Run pane draws both from the
// store of the runs (job_commands.c)
#ifndef CLI_JOB_COMMANDS_H
#define CLI_JOB_COMMANDS_H
#include "view_commands.h"

// The command of `args` run where it is one of this module, as cli_view_commands_command runs it. 1, or 0 where the
// name is no command of this module
int cli_job_commands_command(const CliViewCommandsCfg *args);

#endif
