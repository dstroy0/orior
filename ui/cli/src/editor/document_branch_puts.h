// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// document_branch_puts.h: the calls of document_branch.c that keep no state. Each call reads its values from its
// arguments alone. The state machine is in document_branch.c.
#ifndef EDITOR_DOCUMENT_BRANCH_PUTS_H
#define EDITOR_DOCUMENT_BRANCH_PUTS_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../code/symbols_internal.h"
#include "document_branch_colors.h"
#include "document_branch_lines.h"
#include "document_branch_scopes.h"
#include "document_branch_states.h"
#include "document_internal.h"
#include "highlight.h"
#include "pages.h"

// the lines from `first` to `last` of the text under `key`, put after `text`, with the state that the walk enters the
// first in written into `state`. The return is 1, or 0 where no text is under `key`
int document_branch_lines_put_locked(const DocumentKeyCfg *args, VerbaLinea *text);

#endif
