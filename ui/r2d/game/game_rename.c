// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_rename.c: the calls of game_rename.h, with the steps that only they take
#include "game_rename.h"
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/system_calls/query_internal.h"
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/develop/editor/view.h"
#include "../../../includes/graphics/compositor/compositor.h"
#include "../../../includes/graphics/compositor/compositor_internal.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/program/command_line/commands.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "../console.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

// The number after the new name and a `_` in the name `own`, 0 where it has none. `letters` is the length of the new
// name. A number past `most` does not count
unsigned long long game_rename_number(const char *own, const char *name, size_t letters, unsigned int most)
{
    if ((EMBED_CALL(memor.cmp, MemoriaCfg, .src = own, .other = name, .bytes = (embed_word)letters) != 0) ||
        (own[letters] != '_'))
    {
        return 0ULL;
    }
    unsigned long long end = 0ULL;
    const unsigned long long size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = own, .cap = REDDO2D_CHAIN_BYTES);
    const unsigned long long number =
        EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = own, .at = letters + 1u, .size = size, .end = &end);
    return ((end == size) && (number <= most)) ? number : 0ULL;
}
