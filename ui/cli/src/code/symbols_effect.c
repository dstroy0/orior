// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_effect.c: the calls of symbols_effect.h, with the steps that only they take
#include "symbols_effect.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/edits.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/sift.h"
#include "../../../../includes/text/text.h"
#include "../builds/compile_db.h"
#include "../editor/files.h"
#include "embed_dispatch_layout.h"
#include "symbols_calls.h"
#include "symbols_find.h"
#include "symbols_hints.h"
#include "symbols_internal.h"
#include "symbols_tree.h"
#include "symbols_usages.h"

// A sift's hits that the code takes: the branch, the needle's length, and whether the needle is the grammar's directive
// mark. Also the line from which the code takes no hits of a name, and the view's lines, whose hits the code always
// takes. Also the mark at the end of a directive's line that carries it on, and its length, 0 for none
typedef struct
{
    CliEffectSifted *sifted;
    unsigned long long length;
    int directive;
    unsigned int before;
    unsigned int view_from;
    unsigned int view_to;
    const char *continued;
    unsigned long long continued_length;
} CliEffectSiftHit;

// The declarations of a sifted read, passed on: where they go and its context. Also the line of the branch that each
// lexed line is, and how many. Also the walk, and the branch whose lines that declare a name that the walk sifts for
// get a mark
typedef struct
{
    Declared each;
    void *context;
    const unsigned int *origin;
    unsigned int origins;
    const CliEffect *effect;
    CliEffectSifted *sifted;
} CliEffectSiftDeclaring;

EMBED_INLINE unsigned int effect_sift_line(const EffectSiftCtx *args);
EMBED_INLINE int effect_sift_named(const EffectSiftCtx *args);
static void effect_sift_hit(const EachAtCfg *args);
static void effect_sift_declaring(const DeclaredCfg *args);
EMBED_INLINE int effect_sift_lex(const EffectSiftCtx *args);
EMBED_INLINE unsigned int effect_sift_statement_end(const EffectSiftCtx *args);
EMBED_INLINE int effect_sift_index(const EffectSiftCtx *args);
EMBED_INLINE void effect_sift_index_free(const EffectSiftCtx *args);

// the line of the branch the byte `at` is on
EMBED_INLINE unsigned int effect_sift_line(const EffectSiftCtx *args)
{
    const CliEffectSifted *const sifted = args->sifted;
    unsigned int low = 0u;
    unsigned int high = sifted->lines;
    while ((high - low) > 1u)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (sifted->start[middle] <= args->at)
        {
            low = middle;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// whether the name `name`, `length` bytes, is one the walk sifts for
EMBED_INLINE int effect_sift_named(const EffectSiftCtx *args)
{
    for (unsigned int at = 0u; at < args->effect->sift_names; at += 1u)
    {
        if ((args->effect->sift_length[at] == args->length) &&
            (memor.cmp(&(MemoriaCfg){
                 .src = args->effect->sift_name[at], .other = args->name, .bytes = (embed_word)args->length}) == 0))
        {
            return 1;
        }
    }
    return 0;
}

// one place where the sift found its needle. The grammar's directive mark marks its line, and each line that it carries
// on to, where a line ends with the grammar's mark for that. The lex of the lines decides by their roles which are
// directives. A name marks its line
static void effect_sift_hit(const EachAtCfg *args)
{
    CliEffectSiftHit *const hit = (CliEffectSiftHit *)args->context;
    CliEffectSifted *const sifted = hit->sifted;
    const unsigned long long at = args->at;
    const unsigned int line = EMBED_CALL(effect_sift_line, EffectSiftCtx, .sifted = sifted, .at = at);
    if (hit->directive)
    {
        for (unsigned int each = line; each < sifted->lines; each += 1u)
        {
            sifted->taken[each] = 1u;
            // the line's end before its newline, a carriage return passed over
            unsigned long long last = sifted->start[each + 1u] - 1ULL;
            last -= ((last > sifted->start[each]) && (sifted->text[last - 1ULL] == '\r')) ? 1ULL : 0ULL;
            const int carries = (hit->continued_length != 0ULL) &&
                                ((last - sifted->start[each]) >= hit->continued_length) &&
                                (memor.cmp(&(MemoriaCfg){.src = sifted->text + last - hit->continued_length,
                                                         .other = hit->continued,
                                                         .bytes = (embed_word)hit->continued_length}) == 0);
            if (!carries)
            {
                break;
            }
        }
        return;
    }
    // the lex of the line decides by its grammar's roles whether the hit is the name
    const int viewed = (line >= hit->view_from) && (line < hit->view_to);
    if ((line < hit->before) || viewed)
    {
        sifted->taken[line] = 1u;
        sifted->named[line] = 1u;
    }
}

// one declaration that a sifted read's lexed lines name, passed on at the branch's line it is on. That line gets a mark
// where it declares a name that the walk sifts for
static void effect_sift_declaring(const DeclaredCfg *args)
{
    const CliEffectSiftDeclaring *const declaring = (const CliEffectSiftDeclaring *)args->context;
    const unsigned int line = (args->line < declaring->origins) ? declaring->origin[args->line] : args->line;
    if ((declaring->sifted != EMBED_NULL) && (declaring->sifted->declares != EMBED_NULL) &&
        (line < declaring->sifted->lines) &&
        EMBED_CALL(effect_sift_named, EffectSiftCtx, .effect = (CliEffect *)declaring->effect, .name = args->name,
                   .length = args->length))
    {
        declaring->sifted->declares[line] = 1u;
    }
    if (declaring->each != EMBED_NULL)
    {
        EMBED_CALL(declaring->each, DeclaredCfg, .context = declaring->context, .name = args->name,
                   .length = args->length, .type = args->type, .line = line);
    }
}

// the lines of the branch that `marked` marks, lexed alone and joined in one copy, into `read`. Each leaf's bytes and
// line are those of the branch it is in, and the code passes each declaration to `each` at its line. With
// `sifted->declares` set, each line that declares a name that the walk sifts for gets a mark. Returns 1, or 0 where the
// cells or the grammar refused them
EMBED_INLINE int effect_sift_lex(const EffectSiftCtx *args)
{
    const CliEffectSifted *const sifted = args->sifted;
    unsigned int count = 0u;
    unsigned long long bytes = 1ULL;
    for (unsigned int line = 0u; line < sifted->lines; line += 1u)
    {
        if (args->marked[line] != 0u)
        {
            count += 1u;
            bytes += sifted->start[line + 1u] - sifted->start[line];
        }
    }
    *args->read =
        (CliLeafRead){sifted->text, EMBED_NULL, 0u, 0u, sifted->lines, EMBED_NULL, 0, EMBED_NULL, EMBED_NULL, 0};
    args->read->size = sifted->size;
    if (count == 0u)
    {
        return 1;
    }
    char *const joined = g_platform_guard->temporary_buf_alloc(bytes, g_code_owner);
    unsigned int *const origin =
        g_platform_guard->temporary_buf_alloc((unsigned long long)count * EMBED_SIZEOF(unsigned int), g_code_owner);
    unsigned long long *const joined_at = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)count * EMBED_SIZEOF(unsigned long long), g_code_owner);
    int leaved = (joined != EMBED_NULL) && (origin != EMBED_NULL) && (joined_at != EMBED_NULL);
    unsigned long long used = 0ULL;
    unsigned int placed = 0u;
    for (unsigned int line = 0u; leaved && (line < sifted->lines); line += 1u)
    {
        if (args->marked[line] == 0u)
        {
            continue;
        }
        // the line's bytes to before its newline, and a newline after them
        const unsigned long long from = sifted->start[line];
        const unsigned long long to = sifted->start[line + 1u] - 1ULL;
        origin[placed] = line;
        joined_at[placed] = used;
        memor.cpy(&(MemoriaCfg){.dst = joined + used, .src = sifted->text + from, .bytes = (embed_word)(to - from)});
        used += to - from;
        joined[used] = '\n';
        used += 1ULL;
        placed += 1u;
    }
    CliEffectSiftDeclaring declaring = {args->each, args->context, origin,
                                        placed,     args->effect,  (CliEffectSifted *)sifted};
    leaved = leaved && EMBED_CALL(cli_symbols_path_internal.leaves_declare, CliSymbolsPathCtx, .path = args->path,
                                  .state = "root", .text = joined, .size = used, .read = args->read,
                                  .each = effect_sift_declaring, .context = &declaring);
    // each leaf moved to the bytes and the line of the branch its lexed line came from
    for (unsigned int at = 0u; leaved && (at < args->read->count); at += 1u)
    {
        CliLeaf *const leaf = &args->read->leaf[at];
        const unsigned int lexed = (leaf->line < placed) ? leaf->line : (placed - 1u);
        const unsigned long long base = sifted->start[origin[lexed]];
        leaf->from = base + (leaf->from - joined_at[lexed]);
        leaf->to = base + (leaf->to - joined_at[lexed]);
        leaf->line = origin[lexed];
    }
    args->read->text = sifted->text;
    args->read->size = sifted->size;
    args->read->lines = sifted->lines;
    args->read->first = EMBED_NULL;
    g_platform_guard->buf_release(joined_at, g_code_owner);
    g_platform_guard->buf_release(origin, g_code_owner);
    g_platform_guard->buf_release(joined, g_code_owner);
    return leaved;
}

// the last line of the statement whose name the line `line` declares: the line it ends on at the depth it starts at. A
// body after its head goes to the bracket that closes it. The code lexes a window of lines at a time, and the window
// doubles while the statement runs past it, CLI_EFFECT_STATEMENT_LINES lines at max
EMBED_INLINE unsigned int effect_sift_statement_end(const EffectSiftCtx *args)
{
    CliEffectSifted *const sifted = args->sifted;
    unsigned char *const window = g_platform_guard->temporary_buf_alloc(sifted->lines, g_code_owner);
    if (window == EMBED_NULL)
    {
        return args->line;
    }
    unsigned int end = args->line;
    for (unsigned int span = 64u; span <= CLI_EFFECT_STATEMENT_LINES; span *= 2u)
    {
        const unsigned int last = ((sifted->lines - args->line) < span) ? sifted->lines : (args->line + span);
        mmgr_buf_zero(window, sifted->lines);
        memor.set(&(MemoriaCfg){.dst = window + args->line, .val = 1, .bytes = (embed_word)(last - args->line)});
        CliLeafRead read;
        unsigned char *const declares = sifted->declares;
        sifted->declares = EMBED_NULL;
        const int lexed =
            EMBED_CALL(effect_sift_lex, EffectSiftCtx, .effect = args->effect, .path = args->path, .sifted = sifted,
                       .marked = window, .read = &read, .each = EMBED_NULL, .context = EMBED_NULL);
        sifted->declares = declares;
        unsigned int depth = 0u;
        int body = 0;
        int ended = 0;
        for (unsigned int leaf = 0u; lexed && !ended && (leaf < read.count); leaf += 1u)
        {
            const CliLeaf *const one = &read.leaf[leaf];
            if ((one->is & (CLI_LEAF_STRING | CLI_LEAF_COMMENT)) != 0u)
            {
                continue;
            }
            if ((depth == 0u) && ((one->is & CLI_LEAF_DIRECTIVE) != 0u) && (one->line != args->line))
            {
                end = (one->line > args->line) ? (one->line - 1u) : args->line;
                ended = 1;
                continue;
            }
            body |=
                (depth == 0u) && ((one->is & (CLI_LEAF_REGION | CLI_LEAF_OPEN)) == (CLI_LEAF_REGION | CLI_LEAF_OPEN));
            const int opens = (one->is & CLI_LEAF_OPEN) != 0u;
            const int closes = (one->is & CLI_LEAF_CLOSE) != 0u;
            depth += opens ? 1u : 0u;
            depth -= (closes && (depth > 0u)) ? 1u : 0u;
            if ((depth == 0u) && ((body && closes) || (!body && ((one->is & CLI_LEAF_STATEMENT) != 0u))))
            {
                end = one->line;
                ended = 1;
            }
        }
        g_platform_guard->buf_release(read.leaf, g_leaves_owner);
        if (ended || (last == sifted->lines))
        {
            end = ended ? end : (last - 1u);
            break;
        }
    }
    g_platform_guard->buf_release(window, g_code_owner);
    return end;
}

// the branch, `size` bytes of `text`, indexed into `sifted`: each line's first byte, one past the end after the last,
// and every line without a mark. Each is in a cell of its own, which effect_sift_index_free gives back. Returns 1, or 0
// where the cells cannot meet them
EMBED_INLINE int effect_sift_index(const EffectSiftCtx *args)
{
    CliEffectSifted *const sifted = args->sifted;
    const char *const text = args->bytes;
    const unsigned long long size = args->size;
    unsigned int lines = 1u;
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        const char *const newline =
            memor.chr(&(MemoriaCfg){.src = text + at, .val = '\n', .bytes = (embed_word)(size - at)});
        if (newline == EMBED_NULL)
        {
            break;
        }
        lines += 1u;
        // the newline is at or past `at`, inside the text
        at = (unsigned long long)(newline - text);
    }
    *sifted = (CliEffectSifted){text, size, EMBED_NULL, lines, EMBED_NULL, EMBED_NULL, EMBED_NULL};
    sifted->start = g_platform_guard->temporary_buf_alloc(
        ((unsigned long long)lines + 1ULL) * EMBED_SIZEOF(unsigned long long), g_code_owner);
    sifted->taken = g_platform_guard->temporary_buf_alloc(lines, g_code_owner);
    sifted->declares = g_platform_guard->temporary_buf_alloc(lines, g_code_owner);
    sifted->named = g_platform_guard->temporary_buf_alloc(lines, g_code_owner);
    if ((sifted->start == EMBED_NULL) || (sifted->taken == EMBED_NULL) || (sifted->declares == EMBED_NULL) ||
        (sifted->named == EMBED_NULL))
    {
        return 0;
    }
    mmgr_buf_zero(sifted->taken, lines);
    mmgr_buf_zero(sifted->declares, lines);
    mmgr_buf_zero(sifted->named, lines);
    unsigned int line = 0u;
    sifted->start[0] = 0ULL;
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        if (text[at] == '\n')
        {
            line += 1u;
            sifted->start[line] = at + 1ULL;
        }
    }
    // the line after the last starts one past the end, as though a newline ended the text
    sifted->start[lines] = size + 1ULL;
    return 1;
}

// the cells of the index `sifted` given back
EMBED_INLINE void effect_sift_index_free(const EffectSiftCtx *args)
{
    g_platform_guard->buf_release(args->sifted->named, g_code_owner);
    g_platform_guard->buf_release(args->sifted->declares, g_code_owner);
    g_platform_guard->buf_release(args->sifted->taken, g_code_owner);
    g_platform_guard->buf_release(args->sifted->start, g_code_owner);
}

// the branch at `path`, `size` bytes of `text`, read as a sifted walk reads it into `read`. The sift finds each mark of
// the grammar that opens a directive, and each place where a name that the walk sifts for is whole. The code lexes only
// those lines, and the view's lines where the walk starts from this branch. There it takes a name's hits only above
// `upto`. The code reads each line that declares a name that the walk sifts for on to the statement's end. Every
// declaration that the lines name goes to `each` at its line: 1, or 0 where the cells or the grammar refused it
int symbols_effect_sift_read(const EffectSiftCtx *args)
{
    CliEffect *const effect = args->effect;
    const char *const text = args->bytes;
    const unsigned long long size = args->size;
    // the read holds no leaves until a lex fills it. Thus a read that the cells refuse gives back nothing
    *args->read = (CliLeafRead){text, EMBED_NULL, 0u, 0u, 0u, EMBED_NULL, 0, EMBED_NULL, EMBED_NULL, 0};
    args->read->size = size;
    CliEffectSifted sifted;
    int leaved = EMBED_CALL(effect_sift_index, EffectSiftCtx, .sifted = &sifted, .bytes = text, .size = size);
    const unsigned int lines = sifted.lines;
    unsigned char *const taken = sifted.taken;
    unsigned char *const declares = sifted.declares;
    // the directives by the marks of the branch's grammar, then the view's lines where the walk starts here, then each
    // name that it sifts for. The sift finds no directive where the grammar names no mark
    LanguageGrammar grammar = {0};
    (void)cli_symbols_grammar_read(&(CliSymbolsGrammarReadCtx){.path = args->path, .grammar_out = &grammar});
    const char *const mark = grammar.directive_mark;
    const char *const continued = grammar.directive_continued;
    const unsigned long long mark_length = cellul.len(&(CatenaFinitaCfg){.src = mark, .cap = LANGUAGE_MARK_MAX});
    CliEffectSiftHit hit = {
        &sifted, mark_length, 1,         0u,
        0u,      0u,          continued, cellul.len(&(CatenaFinitaCfg){.src = continued, .cap = LANGUAGE_MARK_MAX})};
    if (leaved && (mark_length != 0ULL))
    {
        (void)EMBED_CALL(sift_length_table.find_all, SiftLengthCfg, .text = (const unsigned char *)text, .length = size,
                         .needle = (const unsigned char *)mark, .needle_length = mark_length, .fold = 0,
                         .found = effect_sift_hit, .context = &hit);
    }
    const unsigned int view_from = args->starting ? effect->view_from : 0u;
    const unsigned int view_to = args->starting ? ((effect->view_to < lines) ? effect->view_to : lines) : 0u;
    if (leaved && (view_from < view_to))
    {
        memor.set(&(MemoriaCfg){.dst = taken + view_from, .val = 1u, .bytes = view_to - view_from});
    }
    hit =
        (CliEffectSiftHit){&sifted, 0ULL, 0, args->starting ? args->upto : lines, view_from, view_to, EMBED_NULL, 0ULL};
    for (unsigned int name = 0u; leaved && (name < effect->sift_names); name += 1u)
    {
        hit.length = effect->sift_length[name];
        (void)EMBED_CALL(sift_length_table.find_all, SiftLengthCfg, .text = (const unsigned char *)text, .length = size,
                         .needle = (const unsigned char *)effect->sift_name[name],
                         .needle_length = effect->sift_length[name], .fold = 0, .found = effect_sift_hit,
                         .context = &hit);
    }
    // the code lexes the lines that a name is on once, to learn which declare it, and reads each of those to its
    // statement's end
    CliLeafRead found;
    leaved =
        leaved && EMBED_CALL(effect_sift_lex, EffectSiftCtx, .effect = effect, .path = args->path, .sifted = &sifted,
                             .marked = sifted.named, .read = &found, .each = EMBED_NULL, .context = EMBED_NULL);
    if (leaved)
    {
        g_platform_guard->buf_release(found.leaf, g_leaves_owner);
    }
    unsigned int reached = 0u;
    for (unsigned int line = 0u; leaved && (line < lines); line += 1u)
    {
        if ((declares[line] == 0u) || (line < reached))
        {
            continue;
        }
        const unsigned int end = EMBED_CALL(effect_sift_statement_end, EffectSiftCtx, .effect = effect,
                                            .path = args->path, .sifted = &sifted, .line = line);
        memor.set(&(MemoriaCfg){.dst = taken + line, .val = 1u, .bytes = (end >= line) ? ((end - line) + 1u) : 0u});
        reached = end + 1u;
    }
    sifted.declares = EMBED_NULL;
    leaved =
        leaved && EMBED_CALL(effect_sift_lex, EffectSiftCtx, .effect = effect, .path = args->path, .sifted = &sifted,
                             .marked = taken, .read = args->read, .each = args->each, .context = args->context);
    sifted.declares = declares;
    EMBED_CALL(effect_sift_index_free, EffectSiftCtx, .sifted = &sifted);
    return leaved;
}

// the names that the view's lines of the branch that the walk starts from hold, put among those that the walk sifts
// for. That is each leaf that its grammar names a name or a type, but not one that declares, and not a string's or a
// comment's. The code lexes the lines alone and lets them go
void symbols_effect_sift_view_names(const EffectSiftCtx *args)
{
    CliEffect *const effect = args->effect;
    CliEffectSifted sifted;
    if (!EMBED_CALL(effect_sift_index, EffectSiftCtx, .sifted = &sifted, .bytes = effect->start_text,
                    .size = effect->start_size))
    {
        EMBED_CALL(effect_sift_index_free, EffectSiftCtx, .sifted = &sifted);
        effect->refused = 1;
        return;
    }
    const unsigned int to = (effect->view_to < sifted.lines) ? effect->view_to : sifted.lines;
    memor.set(&(MemoriaCfg){.dst = sifted.taken + effect->view_from,
                            .val = 1u,
                            .bytes = (to > effect->view_from) ? (to - effect->view_from) : 0u});
    unsigned char *const declares = sifted.declares;
    sifted.declares = EMBED_NULL;
    CliLeafRead read;
    const int lexed =
        EMBED_CALL(effect_sift_lex, EffectSiftCtx, .effect = effect, .path = args->path, .sifted = &sifted,
                   .marked = sifted.taken, .read = &read, .each = EMBED_NULL, .context = EMBED_NULL);
    sifted.declares = declares;
    const unsigned long long named = CLI_LEAF_NAME | CLI_LEAF_TYPE;
    const unsigned long long passed = CLI_LEAF_DECLARES | CLI_LEAF_STRING | CLI_LEAF_COMMENT;
    for (unsigned int leaf = 0u; lexed && (leaf < read.count); leaf += 1u)
    {
        const CliLeaf *const one = &read.leaf[leaf];
        if (((one->is & named) == 0u) || ((one->is & passed) != 0u))
        {
            continue;
        }
        const char *const text = effect->start_text + one->from;
        const unsigned long long length = one->to - one->from;
        if (EMBED_CALL(effect_sift_named, EffectSiftCtx, .effect = effect, .name = text, .length = length))
        {
            continue;
        }
        if (effect->sift_names >= effect->sift_capacity)
        {
            break;
        }
        effect->sift_name[effect->sift_names] = text;
        effect->sift_length[effect->sift_names] = length;
        effect->sift_names += 1u;
    }
    g_platform_guard->buf_release(read.leaf, g_leaves_owner);
    EMBED_CALL(effect_sift_index_free, EffectSiftCtx, .sifted = &sifted);
}

// the least scale whose lists and texts fit what `effect` put in them
unsigned int symbols_effect_scale_held(const CliEffect *effect)
{
    unsigned int scale = 0u;
    for (; scale < (CLI_EFFECT_SCALES - 1u); scale += 1u)
    {
        const unsigned int down = (CLI_EFFECT_SCALES - 1u) - scale;
        const unsigned int list = CLI_EFFECT_LIST_MAX >> down;
        if ((effect->branches_read <= list) && (effect->macros <= list) && (effect->seens <= list) &&
            (effect->walks <= list) && (effect->value_leaves <= (CLI_EFFECT_VALUES_MAX >> down)) &&
            (effect->text.at < (CLI_EFFECT_TEXT_CAPACITY >> down)))
        {
            break;
        }
    }
    return scale;
}
