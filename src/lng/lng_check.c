// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lng_check.c: the check of the three language tables against the tree and against each other (lng.h). lng_check.sh
// runs it from the top of the tree.
//
//     src/lng/lng_check.sh
//
// The check prints each defect, and the run exits 1 where it finds one. A finding does not fail the run. The run exits
// 2 where it cannot read a table, the schema or gnascor, or where a text passes the bound of its record
#include "../../includes/base/error_frame/error_note.h"
#include "lng_internal.h"

#define LNG_SCHEMA "src/cu/transpiler/rmc/machine_ir_types.h"
#define LNG_GNASCOR "src/cu/transpiler/gnascor.md"
#define LNG_FORMS "src/cu/transpiler/lstar/protocol/table/cu.krs"
#define LNG_LADDER "includes/compute/transpiler/transpiler_ladder/transpiler_ladder_calls.h"

static KfileLines s_file;

// the file at `path` read into s_file, or the run ended where it contains no line
static void lng_check_read(const char *path)
{
    if (!kfile_lines_read(&s_file, path) || (s_file.lines == 0u))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "lng_check: ");
            mmgr_line_put(&engine_note.line, path);
            mmgr_line_put(&engine_note.line, " could not be read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_process_ended(2);
    }
}

// every line of `file`, read from `path`, copied into `lines` (kfile_lines_table), or the run ended where a line does
// not read. The caller frees `lines` before its function returns
static void lng_check_lines(KfileLines *file, const char *path, KfileLineTable *lines)
{
    if (!kfile_lines_table(file, lines))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "lng_check: the lines of ");
            mmgr_line_put(&engine_note.line, path);
            mmgr_line_put(&engine_note.line, " could not be read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        platform_process_ended(2);
    }
}

// the table at `path` read into `table`, the defects of its form put into `defects`
static void lng_check_table(const char *path, LngTable *table, LngNotes *defects)
{
    lng_check_read(path);
    KfileLineTable lines = {0};
    lng_check_lines(&s_file, path, &lines);
    lng_table_read(lines.line, lines.lines, table, defects);
    kfile_line_table_free(&lines);
}

// The words of one file, `file_used`, against `table` for the file at `path`, each defect put into `defects`. Then
// each word goes onto `tree`, the tree's words, a line each. Last, `file_used` gives its cell back
static void lng_check_file_words(const LngTable *table, const char *path, LngUses *file_used, PlatformText *tree,
                                 LngNotes *defects)
{
    lng_used_check(table, path, file_used, defects);
    for (unsigned long long at = 0ULL; at < file_used->count; at += 1ULL)
    {
        mmgr_line_put(&tree->line, file_used->use[at].word.text);
        mmgr_line_ch(&tree->line, '\n');
    }
    lng_uses_ended(file_used);
}

// The anchors of the ladder in s_file, the text of each `anchor_(NAME, "text"`, into `anchors` where it is not
// EMBED_NULL. The answer is their count
static unsigned long long lng_ladder_anchors(LngWord *anchors)
{
    unsigned long long count = 0ULL;
    KfileLinesWalk walk = {0};
    for (unsigned int line = 0u; line < s_file.lines; line += 1u)
    {
        const char *const text_line = kfile_lines_line(&s_file, &walk, line);
        const char *const opened =
            (text_line == EMBED_NULL)
                ? EMBED_NULL
                : EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = text_line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "anchor_(", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
        const char *const quote = (opened != EMBED_NULL) ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = opened,
                                                                      .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '"')
                                                         : EMBED_NULL;
        const char *const closed = (quote != EMBED_NULL) ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = quote + 1,
                                                                      .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '"')
                                                         : EMBED_NULL;
        if (closed != EMBED_NULL)
        {
            if (anchors != EMBED_NULL)
            {
                // the close lies after the open quote of the same line
                lng_word_set(&anchors[count], quote + 1, (embed_word)(closed - quote - 1));
            }
            count += 1ULL;
        }
    }
    kfile_lines_walk_end(&walk);
    return count;
}

// The form names the schema in s_file lists, into `names` where it is not EMBED_NULL, in the order of the schema. The
// answer is their count
static unsigned long long lng_schema_names(LngWord *names)
{
    unsigned long long count = 0ULL;
    KfileLinesWalk walk = {0};
    for (unsigned int line = 0u; line < s_file.lines; line += 1u)
    {
        const char *const text_line = kfile_lines_line(&s_file, &walk, line);
        count += lng_schema_forms((text_line != EMBED_NULL) ? text_line : "",
                                  (names != EMBED_NULL) ? &names[count] : EMBED_NULL);
    }
    kfile_lines_walk_end(&walk);
    return count;
}

// every word of the `count` schema names at `names`, used at the schema's name, counted or put in `used`
static void lng_schema_uses(const LngWord *names, unsigned long long count, LngUses *used)
{
    for (unsigned long long name = 0ULL; name < count; name += 1ULL)
    {
        LngFew words;
        words.count = 0u;
        lng_words_of(names[name].text, &words);
        char where[LNG_WHERE_BYTES];
        VerbaLinea where_line = mmgr_line_over(where, EMBED_SIZEOF(where));
        mmgr_line_put(&where_line, LNG_SCHEMA);
        mmgr_line_put(&where_line, " ");
        mmgr_line_put(&where_line, names[name].text);
        lng_word_kept(&where_line);
        for (unsigned int word = 0u; word < words.count; word += 1u)
        {
            lng_uses_put(
                used, words.word[word].text,
                EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = words.word[word].text, .cap = EMBED_SIZEOF(LngWord)),
                where);
        }
    }
}

// The name of a form of cu.krs, the line `text`, into `name` where it is not EMBED_NULL. A form's line starts with
// `form ` and holds an `=`. The answer is the text past that `=`, or EMBED_NULL where the line is no form
static const char *lng_form_line(const char *text, LngWord *name)
{
    const char *const equals =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '=');
    if ((!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "form ",
                     .ci = EMBED_FALSE)) ||
        (equals == EMBED_NULL))
    {
        return EMBED_NULL;
    }
    const char *const named = text + 5; // NOSONAR
    const embed_word space = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = named, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                        .other = " \t\v\f\r\x1c\x1d\x1e\x1f");
    const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &named[space],
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t\v\f\r\x1c\x1d\x1e\x1f=");
    if ((&named[space] >= equals) || (length == 0u))
    {
        return EMBED_NULL;
    }
    if (name != EMBED_NULL)
    {
        lng_word_set(name, &named[space], length);
    }
    return equals + 1;
}

// the notes of `notes`, each on its own line of the output stream after `mark`
static void lng_notes_said(LngNotes *notes, const char *mark)
{
    unsigned long long size = 0ULL;
    const char *const bytes = lng_notes_bytes(notes, &size);
    // the notes are at most LNG_NOTES_MAX bytes, which an embed_word counts
    embed_word at = 0u;
    while (at < (embed_word)size)
    {
        const char *const end = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = &bytes[at],
                                                         .bytes = (embed_word)size - at, .val = '\n');
        // each note ends at a line feed inside the text, at or above `at`
        const embed_word length = (end != EMBED_NULL) ? (embed_word)(end - &bytes[at]) : ((embed_word)size - at);
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, mark);
        mmgr_line_put_n(output_line, &bytes[at], length);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        at += length + 1u;
    }
}

// The words of `tree`, a line each, into a set in one cell of the temporary tier. The call counts the lines by the
// jumps between their line feeds, then takes the cell once at that count
static void lng_tree_settled(PlatformText *tree, LngWords *words)
{
    const char *const bytes = platform_text_bytes(tree);
    if (bytes == EMBED_NULL)
    {
        lng_refused("the pool gave no cell for the words of the tree");
    }
    // the words are at most LNG_NOTES_MAX bytes, which an embed_word counts
    const embed_word size = (embed_word)platform_text_size(tree);
    unsigned long long count = 0ULL;
    for (embed_word at = 0u; at < size;)
    {
        const char *const end =
            (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = &bytes[at], .bytes = size - at, .val = '\n');
        // each word ends at a line feed inside the text, at or above `at`
        at = (end != EMBED_NULL) ? ((embed_word)(end - bytes) + 1u) : size;
        count += 1ULL;
    }
    words->word = lng_words_taken(count);
    unsigned long long filled = 0ULL;
    for (embed_word at = 0u; at < size;)
    {
        const char *const end =
            (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = &bytes[at], .bytes = size - at, .val = '\n');
        const embed_word length = (end != EMBED_NULL) ? (embed_word)(end - &bytes[at]) : (size - at);
        lng_word_set(&words->word[filled], &bytes[at], length);
        filled += 1ULL;
        at += length + 1u;
    }
    words->count = lng_words_settled(words->word, filled);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    LngNotes defects = {0};
    LngNotes findings = {0};
    LngTable table = {0};
    LngTable hol = {0};
    LngTable asm_table = {0};
    lng_check_table("src/lng/transpiler_lng.tsv", &table, &defects);
    lng_table_check(&table, LNG_TRANSPILER, &defects);
    // each anchor a row names is an anchor of the ladder, the text of an `anchor_(NAME, "text"` of
    // transpiler_ladder_calls.h
    lng_check_read(LNG_LADDER);
    LngWords ladder_anchors = {EMBED_NULL, 0ULL};
    ladder_anchors.word = lng_words_taken(lng_ladder_anchors(EMBED_NULL));
    ladder_anchors.count = lng_words_settled(ladder_anchors.word, lng_ladder_anchors(ladder_anchors.word));
    for (unsigned int row = 0u; row < table.rows; row += 1u)
    {
        const char *const anchor = lng_cell(&table, row, "anchor");
        if ((anchor != EMBED_NULL) && (anchor[0] != '\0') &&
            !lng_words_has(ladder_anchors.word, ladder_anchors.count, anchor))
        {
            VerbaLinea *const note = lng_note_line(&defects);
            mmgr_line_put(note, lng_cell(&table, row, "word"));
            mmgr_line_put(note, " has the anchor ");
            mmgr_line_put(note, anchor);
            mmgr_line_put(note, ", which the ladder has no anchor for");
            lng_note_ended(&defects);
        }
    }
    lng_words_ended(&ladder_anchors);
    lng_table_findings(&table, &findings);
    lng_check_table("src/lng/gnascor_hol_lng.tsv", &hol, &defects);
    lng_table_check(&hol, LNG_HIGH_ORDER, &defects);
    lng_table_findings(&hol, &findings);
    lng_check_table("src/lng/gnascor_asm_lng.tsv", &asm_table, &defects);

    // Every word of the tree, a line each. The text grows across every file and lasts to the end of the run: the
    // movable tier. The check reads the words of each file against the rows with no target and the rows of the
    // target of that file
    PlatformText tree;
    platform_text_begun(&tree, LNG_NOTES_MAX, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    lng_check_read(LNG_SCHEMA);
    const unsigned long long name_count = lng_schema_names(EMBED_NULL);
    LngWord *const used_names = lng_words_taken(name_count);
    (void)lng_schema_names(used_names);
    LngUses file_used = {EMBED_NULL, 0ULL, 0ULL};
    lng_schema_uses(used_names, name_count, &file_used);
    lng_uses_taken(&file_used);
    lng_schema_uses(used_names, name_count, &file_used);
    lng_uses_settled(&file_used);
    lng_check_file_words(&table, "", &file_used, &tree, &defects);
    static const char *const s_suffixes[4] = {".krs", ".ksc", ".kdm", "_lng.tsv"};
    LngPaths found[4];
    lng_files_ending(s_suffixes, 4u, found);
    const LngPaths rulesets = found[0];
    const LngPaths kscs = found[1];
    const LngPaths kdms = found[2];
    for (unsigned long long at = 0ULL; at < rulesets.count; at += 1ULL)
    {
        const char *const path = rulesets.path[at].text;
        kfile_lines_read(&s_file, path);
        KfileLineTable lines = {0};
        lng_check_lines(&s_file, path, &lines);
        lng_ruleset_words(path, lines.line, lines.lines, &file_used);
        kfile_line_table_free(&lines);
        lng_check_file_words(&table, path, &file_used, &tree, &defects);
    }
    for (unsigned long long at = 0ULL; at < kscs.count; at += 1ULL)
    {
        const char *const path = kscs.path[at].text;
        kfile_lines_read(&s_file, path);
        lng_ksc_words(path, &s_file, &file_used);
        lng_check_file_words(&table, path, &file_used, &tree, &defects);
    }
    for (unsigned long long at = 0ULL; at < (kscs.count + kdms.count); at += 1ULL)
    {
        const char *const path = (at < kscs.count) ? kscs.path[at].text : kdms.path[at - kscs.count].text;
        LngLines lines = {EMBED_NULL, EMBED_NULL, 0u};
        kfile_lines_read(&s_file, path);
        lng_ruleset_lines(&s_file, &lines);
        lng_ruleset_words(path, lines.line, lines.count, &file_used);
        lng_check_file_words(&table, path, &file_used, &tree, &defects);
        lng_lines_ended(&lines);
    }

    // gnascor's word map, read whole
    lng_check_read(LNG_GNASCOR);
    static char s_text_bytes[QRY_WRITER_RING_BYTES / 2ULL];
    embed_word joined = 0u;
    KfileLinesWalk walk = {0};
    for (unsigned int line = 0u; line < s_file.lines; line += 1u)
    {
        const char *const text_line = kfile_lines_line(&s_file, &walk, line);
        joined = verba_textus.put(&(VerbaTextusCfg){.out = s_text_bytes,
                                                    .cap = EMBED_SIZEOF(s_text_bytes),
                                                    .at = joined,
                                                    .text = (text_line != EMBED_NULL) ? text_line : ""});
        joined = verba_littera.ch(
            &(VerbaLitteraCfg){.out = s_text_bytes, .cap = EMBED_SIZEOF(s_text_bytes), .at = joined, .ch = '\n'});
    }
    kfile_lines_walk_end(&walk);
    (void)verba_finis.finish(&(VerbaFinisCfg){.out = s_text_bytes, .cap = EMBED_SIZEOF(s_text_bytes), .at = joined});
    LngWords listed[3] = {{EMBED_NULL, 0ULL}, {EMBED_NULL, 0ULL}, {EMBED_NULL, 0ULL}};
    static const char *const s_listed_type[3] = {"doing", "gluing", "thing"};
    lng_gnascor_lists(s_text_bytes, &listed[2], &listed[0], &listed[1]);
    LngWords listed_words = {EMBED_NULL, 0ULL};
    listed_words.word = lng_words_taken(listed[0].count + listed[1].count + listed[2].count);
    for (unsigned int type = 0u; type < 3u; type += 1u)
    {
        for (unsigned long long at = 0ULL; at < listed[type].count; at += 1ULL)
        {
            listed_words.word[listed_words.count] = listed[type].word[at];
            listed_words.count += 1ULL;
        }
    }
    listed_words.count = lng_words_settled(listed_words.word, listed_words.count);
    for (unsigned long long at = 0ULL; at < listed_words.count; at += 1ULL)
    {
        const char *const listed_word = listed_words.word[at].text;
        unsigned int count = 0u;
        const unsigned int *const rows = lng_rows_of(&table, "word", listed_word, &count);
        for (unsigned int type = 0u; type < 3u; type += 1u)
        {
            if (!lng_words_has(listed[type].word, listed[type].count, listed_word))
            {
                continue;
            }
            int answered = 0;
            for (unsigned int one = 0u; (one < count) && !answered; one += 1u)
            {
                // gnascor lists the transpiler's words, and no target's row answers for one
                answered =
                    !lng_row_targeted(&table, rows[one]) &&
                    (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = lng_cell_or_none(&table, rows[one], "type"),
                                .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = s_listed_type[type], .ci = EMBED_FALSE));
            }
            if (!answered)
            {
                VerbaLinea *const note = lng_note_line(&defects);
                mmgr_line_put(note, "gnascor lists ");
                mmgr_line_put(note, listed_word);
                mmgr_line_put(note, " as a ");
                mmgr_line_put(note, s_listed_type[type]);
                mmgr_line_put(note, " word and the table does not");
                lng_note_ended(&defects);
            }
        }
    }

    // Each target table: a file of the walk that ends in _lng.tsv and has a witness column. The process reads each
    // once and keeps it to the end of the run, past every call but this one: the persistent tier
    const LngPaths tables = found[3];
    LngTable *const targets =
        (LngTable *)lng_taken(platform_cell_cleared((embed_word)tables.count + 1u, EMBED_SIZEOF(LngTable),
                                                    platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    const LngTable **const checked =
        (const LngTable **)lng_taken(platform_cell_cleared((embed_word)tables.count + 1u, EMBED_SIZEOF(LngTable *),
                                                           platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    LngWord *const target_names = lng_words_taken(tables.count);
    const char **const target_texts =
        (const char **)lng_taken(platform_cell_cleared((embed_word)tables.count + 1u, EMBED_SIZEOF(const char *),
                                                       platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    unsigned int target_count = 0u;
    for (unsigned long long at = 0ULL; at < tables.count; at += 1ULL)
    {
        const char *const path = tables.path[at].text;
        LngTable *const read = &targets[target_count];
        lng_check_table(path, read, &defects);
        int witnessed = 0;
        for (unsigned int column = 0u; column < read->columns; column += 1u)
        {
            witnessed =
                witnessed || (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = read->cell[column],
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "witness", .ci = EMBED_FALSE));
        }
        if (!witnessed)
        {
            lng_table_free(read);
            continue;
        }
        char name[256];
        lng_target_of(path, name, EMBED_SIZEOF(name));
        const embed_word length =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        name[(length > 4u) ? (length - 4u) : length] = '\0';
        lng_word_set(&target_names[target_count], name,
                     EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR));
        target_texts[target_count] = target_names[target_count].text;
        lng_target_check(&table, read, name, &defects, &findings);
        // each witnessed relation of the table has a theorem of its bridge word in its Lean file
        LngPath proof_path;
        VerbaLinea proof_line = mmgr_line_over(proof_path.text, EMBED_SIZEOF(proof_path.text));
        mmgr_line_put(&proof_line, "theory/lng/Lng/");
        mmgr_line_put(&proof_line, name);
        mmgr_line_put(&proof_line, "_lng.lean");
        lng_word_kept(&proof_line);
        LngWords theorems = {EMBED_NULL, 0ULL};
        static KfileLines s_proof;
        const int proven = kfile_lines_read(&s_proof, proof_path.text);
        if (proven)
        {
            KfileLineTable lines = {0};
            lng_check_lines(&s_proof, proof_path.text, &lines);
            lng_theorem_names(lines.line, lines.lines, &theorems);
            kfile_line_table_free(&lines);
        }
        lng_target_proofs(read, name, proof_path.text, proven ? &theorems : EMBED_NULL, &findings);
        lng_words_ended(&theorems);
        kfile_lines_free(&s_proof);
        // each bridge word a row gives is a use of that transpiler word
        for (unsigned int row = 0u; row < read->rows; row += 1u)
        {
            const char *const bridge = lng_cell(read, row, "transpiler");
            if ((bridge != EMBED_NULL) && (bridge[0] != '\0'))
            {
                mmgr_line_put(&tree.line, bridge);
                mmgr_line_ch(&tree.line, '\n');
            }
        }
        checked[target_count] = read;
        target_count += 1u;
    }
    lng_targets_holes(checked, target_texts, target_count, &defects, &findings);

    // each name the schema lists, between two underscores, for a search that finds only a whole word in it
    LngWord *const names = lng_words_taken(name_count);
    for (unsigned long long at = 0ULL; at < name_count; at += 1ULL)
    {
        VerbaLinea marked_line = mmgr_line_over(names[at].text, EMBED_SIZEOF(names[at].text));
        mmgr_line_put(&marked_line, "_");
        mmgr_line_put(&marked_line, used_names[at].text);
        mmgr_line_put(&marked_line, "_");
        lng_word_kept(&marked_line);
    }
    const unsigned long long names_count = lng_words_settled(names, name_count);
    LngWords used = {EMBED_NULL, 0ULL};
    lng_tree_settled(&tree, &used);
    for (unsigned int row = 0u; row < table.rows; row += 1u)
    {
        const char *const word = lng_cell_or_none(&table, row, "word");
        const char *const type = lng_cell_or_none(&table, row, "type");
        const int naming = (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                       .other = "thing", .ci = EMBED_FALSE)) ||
                           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                       .other = "doing", .ci = EMBED_FALSE)) ||
                           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                       .other = "gluing", .ci = EMBED_FALSE));
        int named = lng_words_has(used.word, used.count, word);
        if (!naming || named)
        {
            continue;
        }
        LngWord marked;
        VerbaLinea marked_line = mmgr_line_over(marked.text, EMBED_SIZEOF(marked.text));
        mmgr_line_put(&marked_line, "_");
        mmgr_line_put(&marked_line, word);
        mmgr_line_put(&marked_line, "_");
        lng_word_kept(&marked_line);
        for (unsigned long long at = 0ULL; (at < names_count) && !named; at += 1ULL)
        {
            named = (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = names[at].text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .other = marked.text, .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                                .ci = EMBED_FALSE) != EMBED_NULL);
        }
        if (!named)
        {
            VerbaLinea *const note = lng_note_line(&findings);
            mmgr_line_put(note, word);
            mmgr_line_put(note, " is a ");
            mmgr_line_put(note, type);
            mmgr_line_put(note, " word nothing in the tree uses");
            lng_note_ended(&findings);
        }
    }

    // the forms of cu.krs, each its name and its text, counted, then taken once and filled
    lng_check_read(LNG_FORMS);
    KfileLineTable form_lines = {0};
    lng_check_lines(&s_file, LNG_FORMS, &form_lines);
    unsigned long long form_count = 0ULL;
    for (unsigned int line = 0u; line < form_lines.lines; line += 1u)
    {
        form_count += (lng_form_line(form_lines.line[line], EMBED_NULL) != EMBED_NULL) ? 1ULL : 0ULL;
    }
    LngWord *const form_names = lng_words_taken(form_count);
    const char **const form_texts = (const char **)lng_taken(platform_cell_taken(
        (form_count + 1ULL) * EMBED_SIZEOF(const char *), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    unsigned long long forms = 0ULL;
    for (unsigned int line = 0u; line < form_lines.lines; line += 1u)
    {
        const char *const text = lng_form_line(form_lines.line[line], &form_names[forms]);
        if (text != EMBED_NULL)
        {
            form_texts[forms] = text;
            forms += 1ULL;
        }
    }
    lng_form_findings(&table, form_names, form_texts, forms, &findings);
    lng_hol_check(&table, &hol, &defects, &findings);
    lng_asm_check(&asm_table, &defects, &findings);
    // each mnemonic's transpiler form, from the anchor of what its transitions do to each side
    const unsigned int formed = lng_asm_forms(&table, &asm_table, &defects, &findings);
    // each .g operator's gsm, through its core op, the transpiler word it crosses to and that word's anchor
    const unsigned int bound = lng_g_bindings(&hol, &table, &findings);

    lng_notes_said(&defects, "defect: ");
    lng_notes_said(&findings, "finding: ");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_decimal(output_line, defects.count, 1u);
        mmgr_line_put(output_line, " defects, ");
        mmgr_line_decimal(output_line, findings.count, 1u);
        mmgr_line_put(output_line, " findings, ");
        mmgr_line_decimal(output_line, table.rows, 1u);
        mmgr_line_put(output_line, " words, ");
        mmgr_line_decimal(output_line, hol.rows, 1u);
        mmgr_line_put(output_line, " high order words, ");
        mmgr_line_decimal(output_line, asm_table.rows, 1u);
        mmgr_line_put(output_line, " transitions, ");
        mmgr_line_decimal(output_line, formed, 1u);
        mmgr_line_put(output_line, " mnemonics with a transpiler form, ");
        mmgr_line_decimal(output_line, bound, 1u);
        mmgr_line_put(output_line, " .g operators with gsm");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    const int failed = (defects.count != 0ULL);
    platform_cell_released((void *)form_texts, platform_place_g_program_owner);
    platform_cell_released(form_names, platform_place_g_program_owner);
    kfile_line_table_free(&form_lines);
    lng_words_ended(&used);
    platform_cell_released(names, platform_place_g_program_owner);
    lng_words_ended(&listed_words);
    for (unsigned int type = 0u; type < 3u; type += 1u)
    {
        lng_words_ended(&listed[type]);
    }
    for (unsigned int suffix = 0u; suffix < 4u; suffix += 1u)
    {
        lng_paths_ended(&found[suffix]);
    }
    platform_cell_released(used_names, platform_place_g_program_owner);
    platform_text_ended(&tree);
    for (unsigned int at = 0u; at < target_count; at += 1u)
    {
        lng_table_free(&targets[at]);
    }
    platform_cell_released((void *)target_texts, platform_place_g_program_owner);
    platform_cell_released(target_names, platform_place_g_program_owner);
    platform_cell_released(targets, platform_place_g_program_owner);
    platform_cell_released((void *)checked, platform_place_g_program_owner);
    lng_table_free(&asm_table);
    lng_table_free(&hol);
    lng_table_free(&table);
    lng_notes_ended(&findings);
    lng_notes_ended(&defects);
    kfile_lines_free(&s_file);
    return failed ? 1 : 0;
}
