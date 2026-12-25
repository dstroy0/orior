// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_sign.c: the programs a build makes on Linux, which nothing signs: no signing step, and nothing that a signature
// needs
#include "../../../develop/executables/executables_calls.h"

#if defined(__linux__)

int executables_signs(void)
{
    return 0;
}

int executables_sign_steps(const ExecutablesErrMsgCfg *args)
{
    (void)args;
    return 0;
}

void executables_signature_print(const ExecutablesCfg *args)
{
    (void)args;
}
#endif
