// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// learn.c: the part passes (khw_learn.c, run_channel.h). A part pass is one live run whose every round goes through the
// airlock before the part. In the airlock, the carrier, with the part taken out, pops each question's code, and
// the cross reads them against the vendor's disassembler. The call fixes a round where a count of registers fixes it.
//
// `discover` seeds the kernel's own form into the working set the first time. After that, it widens a round of the
// forms that the part classified. `seed` is a discover pass, seeded as well from a listing of the vendor's compiler.
// `turns` requests the turns of the forms that a discover left. `registers` sets the runs that those find to the two
// registers.
//
// `rounds` widens for a count of rounds. `dry` puts every question to the dry carrier, and checks each at the gate with
// the part taken out. `enumerate` emits one place's questions for the cross to read. This file reads a learn's words
// and gives what the passes share, and learn_steps.c runs them.
#include "cellularum_laboro/cellularum_laboro.h"
#include "learn_internal.h"

#include "../../text/text.h"

int query_learn_step_read(const QueryLearnWordsCtx *args)
{
    static const char *const s_usage =
        "learn takes discover|turns|registers|costs|stale|late|branch|reach [--base <cu>], seed "
        "<listing.sass>, rounds [<n>], dry [<n>], enumerate <place> or clock [<from> "
        "[<words>]]";
    memor.set(&(MemoriaCfg){.dst = args->step, .val = 0, .bytes = EMBED_SIZEOF(*args->step)});
    if (args->count == 0u)
    {
        mmgr_line_put(args->err_msg, s_usage);
        return 0;
    }
    const char *const first = args->words[0];
    if ((cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "discover", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "turns", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "registers", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "costs", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "stale", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "late", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "branch", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "reach", .cap = POOL_BYTES})))
    {
        args->step->type = QUERY_LEARN_PASS;
        args->step->word_text = first;
        if (args->count == 1u)
        {
            return 1;
        }
        if ((args->count == 3u) &&
            (cellul.eq(&(CatenaFinitaCfg){.src = args->words[1], .other = "--base", .cap = POOL_BYTES})))
        {
            args->step->base = args->words[2];
            return 1;
        }
        mmgr_line_put(args->err_msg, s_usage);
        return 0;
    }
    if ((cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "seed", .cap = POOL_BYTES})) && (args->count >= 2u))
    {
        args->step->type = QUERY_LEARN_SEED;
        args->step->word_text = args->words[1];
        return 1;
    }
    if ((cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "rounds", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "dry", .cap = POOL_BYTES})))
    {
        args->step->type = (first[0] == 'r') ? QUERY_LEARN_ROUNDS : QUERY_LEARN_DRY;
        args->step->rounds = 1u;
        if (args->count >= 2u)
        {
            char *end = EMBED_NULL;
            // the count read whole: an unsigned long is 32 bits on Windows, and it would cut a count past them
            const unsigned long long rounds = (unsigned long long)EMBED_CALL(
                cellul.to_ulong_in, TransfiguroCfg, .src = args->words[1], .end = (const char **)(&end), .base = 10);
            if ((end == args->words[1]) || (*end != '\0') || (rounds > 0xffffffffULL))
            {
                mmgr_line_put(args->err_msg, s_usage);
                return 0;
            }
            // a count of rounds read under what an unsigned int represents
            args->step->rounds = (unsigned int)rounds;
        }
        return 1;
    }
    if ((cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "enumerate", .cap = POOL_BYTES})) && (args->count >= 2u))
    {
        args->step->type = QUERY_LEARN_ENUMERATE;
        args->step->word_text = args->words[1];
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = first, .other = "clock", .cap = POOL_BYTES}))
    {
        args->step->type = QUERY_LEARN_CLOCK;
        args->step->word_text = (args->count >= 2u) ? args->words[1] : QUERY_CLOCK_FROM;
        args->step->base = (args->count >= 3u) ? args->words[2] : QUERY_CLOCK_WORDS;
        return 1;
    }
    mmgr_line_put(args->err_msg, s_usage);
    return 0;
}

unsigned int query_learn_lines(const QueryLearnCtx *args)
{
    const char *name = args->name;
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    if (!EMBED_CALL(query_count_name_internal.writer_latest, QueryCountNameCtx, .writer = &args->run->writer,
                    .name = name, .bytes_u8s = &bytes, .size_pointer = &size))
    {
        return 0u;
    }
    unsigned int lines = 0u;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const unsigned char *const newline = (const unsigned char *)memor.chr(
            &(MemoriaCfg){.src = bytes + at, .val = '\n', .bytes = (embed_word)(size - at)});
        const unsigned long long end = (newline != EMBED_NULL) ? (unsigned long long)(newline - bytes) : size;
        int blank = 1;
        for (unsigned long long character = at; character < end; character += 1ULL)
        {
            blank = blank && ((bytes[character] == ' ') || (bytes[character] == '\t') || (bytes[character] == '\r'));
        }
        lines += blank ? 0u : 1u;
        at = end + 1ULL;
    }
    return lines;
}

int query_learn_files_add(const QueryLearnErrMsgCtx *args)
{
    const QueryContext *context = args->context;
    QueryRun *run = args->run_out;
    VerbaLinea *err_msg = args->err_msg;
    char work[QUERY_PATH_MAX_LEN];
    char folder[QUERY_PATH_MAX_LEN];
    char forms_work[QUERY_PATH_MAX_LEN];
    char forms[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context,
               .under = QUERY_LEARN_WORK, .path_out = work);
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = context,
               .under = QUERY_LEARN_FOLDER, .path_out = folder);
    VerbaLinea forms_work_line = {forms_work, EMBED_SIZEOF(forms_work), 0ULL};
    mmgr_line_put(&forms_work_line, work);
    mmgr_line_put(&forms_work_line, "/forms_work.txt");
    mmgr_line_finish(&forms_work_line);
    VerbaLinea forms_line = {forms, EMBED_SIZEOF(forms), 0ULL};
    mmgr_line_put(&forms_line, work);
    mmgr_line_put(&forms_line, "/forms.txt");
    mmgr_line_finish(&forms_line);
    const char *const files[3] = {forms_work, forms, "overseer.txt"};
    char crystal[QUERY_PATH_MAX_LEN];
    const int has_crystal = EMBED_CALL(query_capacity_root_internal.crystal, QueryCapacityRootCtx,
                                       .root = context->root, .program = crystal, .capacity = EMBED_SIZEOF(crystal));
    return EMBED_CALL(query_count_folder_internal.run_output_relay, QueryCountFolderCtx, .run = run, .folder = folder,
                      .files = files, .count = args->lessons ? 3u : 2u, .crystal = has_crystal ? crystal : EMBED_NULL,
                      .err_msg = err_msg);
}

void query_teacher_words(const QueryLearnWordsWordsCtx *args)
{
    QueryWords *words = args->words_words_pointer;
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = words,
               .word_text = "sm_86");
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = words,
               .word_text = args->machine);
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = words,
               .word_text = args->files->layout);
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = words,
               .word_text = args->files->mnemonics);
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = words,
               .word_text = args->files->fields);
    EMBED_CALL(query_loops_words_words.words_add, QueryLoopsWordsWordsCfg, .words_words_pointer = words,
               .word_text = args->writer);
}

void query_verdicts_print(const QueryLearnRunCtx *args)
{
    QueryContext *context = args->context;
    unsigned long long dry_size = 0ULL;
    char *const dry = EMBED_CALL(query_count_name_internal.writer_read_alloc, QueryCountNameCtx,
                                 .writer = &args->run->writer, .name = "dry.txt", .size_pointer = &dry_size);
    if (dry == EMBED_NULL)
    {
        return;
    }
    // each verdict the gate gave and its count, in the order of the verdicts' texts
    static char s_verdicts[256][128];
    static unsigned long long s_counts[256];
    unsigned int verdicts = 0u;
    unsigned long long at = 0ULL;
    while (at < dry_size)
    {
        const char *const line = dry + at;
        const char *const end =
            (const char *)memor.chr(&(MemoriaCfg){.src = line, .val = '\n', .bytes = (embed_word)(dry_size - at)});
        const unsigned long long length = (end != EMBED_NULL) ? (unsigned long long)(end - line) : (dry_size - at);
        at += length + 1ULL;
        const char *found = EMBED_NULL;
        unsigned long long character = 0ULL;
        while ((found == EMBED_NULL) && ((character + 10ULL) <= length))
        {
            found = (memor.cmp(&(MemoriaCfg){.src = line + character, .other = "the gate: ", .bytes = 10u}) == 0)
                        ? (line + character)
                        : EMBED_NULL;
            character += 1ULL;
        }
        if (found == EMBED_NULL)
        {
            continue;
        }
        // the verdict: its lower-case characters, spaces, commas and colons, its end trimmed
        unsigned long long reserved = 0ULL;
        const unsigned long long capacity = length - (unsigned long long)(found - line);
        reserved = EMBED_CALL(text_at_size_classes.end_class, TextAtSizeClassesCfg, .text = found, .at = 0ULL,
                              .size = (capacity < 127ULL) ? capacity : 127ULL, .classes = TEXT_LOWER, .set = " ,:");
        reserved =
            EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = found, .at = reserved, .set = " ");
        char verdict[128];
        memor.cpy(&(MemoriaCfg){.dst = verdict, .src = found, .bytes = (embed_word)reserved});
        verdict[reserved] = '\0';
        unsigned int place = 0u;
        while ((place < verdicts) && (EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = s_verdicts[place],
                                                 .other_pointer = verdict) < 0))
        {
            place += 1u;
        }
        if ((place < verdicts) &&
            (cellul.eq(&(CatenaFinitaCfg){.src = s_verdicts[place], .other = verdict, .cap = POOL_BYTES})))
        {
            s_counts[place] += 1ULL;
            continue;
        }
        if (verdicts >= 256u)
        {
            continue;
        }
        memor.move_up(&(MemoriaCfg){.dst = s_verdicts[place + 1u],
                                    .src = s_verdicts[place],
                                    .bytes = (embed_word)(verdicts - place) * EMBED_SIZEOF(s_verdicts[0])});
        memor.move_up(&(MemoriaCfg){.dst = &s_counts[place + 1u],
                                    .src = &s_counts[place],
                                    .bytes = (embed_word)(verdicts - place) * EMBED_SIZEOF(s_counts[0])});
        memor.cpy(&(MemoriaCfg){.dst = s_verdicts[place], .src = verdict, .bytes = EMBED_SIZEOF(verdict)});
        s_counts[place] = 1ULL;
        verdicts += 1u;
    }
    g_platform_guard->buf_release(dry, g_query_owner);
    for (unsigned int place = 0u; place < verdicts; place += 1u)
    {
        char text[160];
        VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
        mmgr_line_decimal_columns(&line, s_counts[place], 7u);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, s_verdicts[place]);
        // the line always fits: the count's seven columns, a space and a verdict of 127 bytes at most
        if (mmgr_line_finish(&line) != 0ULL) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        {
            EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = context, .text = text);
        }
    }
}

int query_bar0_driver_runs(void)
{
    const char *const words[4] = {"sc.exe", "query", QUERY_LISTENER, EMBED_NULL};
    PlatformProgram child;
    if (!EMBED_CALL(query_started_internal.process_start, QueryStartedCtx, .started = &child, .words = words,
                    .folder = EMBED_NULL, .output = QUERY_OUTPUT_PIPED))
    {
        return 0;
    }
    static char s_output[65536];
    unsigned long long length = 0ULL;
    for (;;)
    {
        const unsigned long long got =
            EMBED_CALL(query_process_piece_internal.process_read, QueryProcessPieceCtx, .process = &child,
                       .piece = s_output + length, .capacity_u64 = EMBED_SIZEOF(s_output) - 1u - length);
        if (got == 0ULL)
        {
            break;
        }
        length += got;
    }
    EMBED_CALL(query_process_internal.process_wait, QueryProcessCtx, .process_out = &child);
    s_output[length] = '\0';
    return cellul.find(&(CatenaFinitaCfg){
               .src = s_output, .cap = POOL_BYTES, .other = "RUNNING", .other_cap = POOL_BYTES}) != EMBED_NULL;
}
