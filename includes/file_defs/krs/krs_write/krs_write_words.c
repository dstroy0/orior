// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// krs_write_words.c: the words: a form's parameters named, a word's answers and the word written, a text named, and the
// folder of a path
#include "../../../compute/transpiler/transpiler_precept_value/transpiler_precept_value_calls.h"
#include "../../../compute/transpiler/transpiler_precepts/transpiler_precepts_calls.h"
#include "../../../platform/platform.h"
#include "../../../text/parsers/line_read.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "fixed.h"
#include "krs_write_internal.h"
#include "memoria_operor/memoria_operor.h"

// the parameters the ruleset at `path` names `name` with on its line `form`, `construct`, `nop` or `err`, into
// `parameter`. The count, 0 where it names none of them
unsigned int krs_parameters_named(const char *path, const char *name, char parameter[][KRS_NAME])
{
    const unsigned char *file_bytes = EMBED_NULL;
    unsigned long long file_size = 0ULL;
    unsigned long long file_at = 0ULL;
    if (!qry_member_file_blob(path, &file_bytes, &file_size))
    {
        return 0u;
    }
    static const char *const s_naming[] = {"form", "construct", "nop", "err"};
    char line[4096];
    unsigned int count = 0u;
    while ((count == 0u) && (line_read(file_bytes, file_size, &file_at, line, EMBED_SIZEOF(line))))
    {
        char type[KRS_NAME];
        char named[KRS_NAME];
        const char *rest = line;
        if (!line_word(&rest, type, EMBED_SIZEOF(type)) || !line_word(&rest, named, EMBED_SIZEOF(named)))
        {
            continue;
        }
        int naming = 0;
        for (unsigned int each = 0u; each < (EMBED_SIZEOF(s_naming) / EMBED_SIZEOF(s_naming[0])); each += 1u)
        {
            naming = naming || (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = type, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                           .other = s_naming[each], .ci = EMBED_FALSE));
        }
        if (!naming || (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = named, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .other = name, .ci = EMBED_FALSE)))
        {
            continue;
        }
        char word[KRS_NAME];
        while ((count < KRS_PARAMETERS) && line_word(&rest, word, EMBED_SIZEOF(word)) &&
               (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "=",
                            .ci = EMBED_FALSE)))
        {
            EMBED_CALL(
                memor.cpy, MemoriaCfg, .dst = parameter[count], .src = word,
                .bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u);
            count += 1u;
        }
    }
    return count;
}

// 1 where `word` answers `anchor` on every case of it that the ladder satisfies, with its leaf k on the word order[k]
// of the relation. The relation reads signed where `signed_read` says so, and the ladder satisfies at least one case
static int krs_word_answers(const Word *word, unsigned int anchor, int signed_read, const unsigned int *order)
{
    unsigned int cases = 0u;
    for (unsigned int at = 0u; at < LADDER_CASE_COUNT; at += 1u)
    {
        const LadderQuestion *const ladder_case = &s_ladder_cases[at];
        unsigned int answer = 0u;
        if ((ladder_case->anchor != anchor) || (ladder_case->words != (unsigned int)word->reads) ||
            !ladder_answer(anchor, ladder_case->word, ladder_case->words, &answer))
        {
            continue;
        }
        answer = (signed_read != 0) ? ladder_signed_answer(anchor, ladder_case->word) : answer;
        PreceptCase given;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &given, .bytes = EMBED_SIZEOF(given), .val = 0);
        given.operands = word->reads;
        for (unsigned int leaf = 0u; leaf < word->reads; leaf += 1u)
        {
            given.operand[leaf] = ladder_case->word[order[leaf]];
        }
        unsigned int value = 0u;
        if (!precept_value(word->node, word->nodes, &given, &value) || (value != answer))
        {
            return 0;
        }
        cases += 1u;
    }
    return (cases != 0u) ? 1 : 0;
}

// The order in which the leaves of `word` read the words of the relation, for `form` to write it, into `order`. It is
// the first order, in the count of orders of the words, that answers. Under it, the tree of the word answers the
// relation of the form on every case. The return is 1, or 0 where the word reads another count of words than the
// relation has or no order answers
int krs_word_written(const Word *word, const KrsForm *form, unsigned int *order)
{
    const unsigned int words = s_ladder_words[form->anchor];
    if ((s_ladder_measured[form->anchor] != 0) || ((unsigned int)word->reads != words) || (words == 0u) ||
        (words > LADDER_WORDS))
    {
        return 0;
    }
    unsigned int orders = 1u;
    for (unsigned int at = 0u; at < words; at += 1u)
    {
        orders *= words;
    }
    for (unsigned int walk = 0u; walk < orders; walk += 1u)
    {
        // the last leaf the lowest place of the count, so that the relation's own order is the first one found
        unsigned int rest = walk;
        unsigned int seen = 0u;
        for (unsigned int leaf = words; leaf > 0u; leaf -= 1u)
        {
            order[leaf - 1u] = rest % words;
            rest /= words;
            seen |= 1u << order[leaf - 1u];
        }
        if ((seen == ((1u << words) - 1u)) && krs_word_answers(word, form->anchor, form->signed_read, order))
        {
            return 1;
        }
    }
    return 0;
}

// The text of `form` with each place named, into `written`, which has room for `room`. The place of the answer is the
// first parameter, and the word order[k] of the relation is parameter k + 1, each as {<name>}. The return is 1, or 0
// where the text does not fit or has a place that no parameter names. It is 0 where the text leaves a place that the
// word reads unwritten
int krs_text_named(const KrsForm *form, const unsigned int *order, char parameter[][KRS_NAME], unsigned int parameters,
                   char *written, embed_word room)
{
    const unsigned int words = s_ladder_words[form->anchor];
    unsigned int found = 0u;
    embed_word at = 0u;
    for (const char *walk = form->text; *walk != '\0';)
    {
        unsigned int place = 0u;
        int length = 0;
        if (krs_place_read(walk, &place, &length))
        {
            unsigned int named = KRS_PARAMETERS;
            named = (place == words) ? 0u : named;
            for (unsigned int leaf = 0u; leaf < words; leaf += 1u)
            {
                named = (order[leaf] == place) ? (leaf + 1u) : named;
            }
            if ((named >= parameters) ||
                ((at +
                  EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = parameter[named], .cap = PLATFORM_TEXT_TO_TERMINATOR) +
                  3u) >= room))
            {
                return 0;
            }
            VerbaLinea formed_line_1 = mmgr_line_over(written + at, room - at);
            mmgr_line_put(&formed_line_1, "{");
            mmgr_line_put(&formed_line_1, parameter[named]);
            mmgr_line_put(&formed_line_1, "}");
            (void)mmgr_line_finish(&formed_line_1);
            at += (embed_word)(int)formed_line_1.at;
            found |= 1u << place;
            walk += length;
            continue;
        }
        if ((at + 2u) >= room)
        {
            return 0;
        }
        written[at] = *walk;
        at += 1u;
        written[at] = '\0';
        walk += 1;
    }
    return (found == ((1u << (words + 1u)) - 1u)) ? 1 : 0;
}

int krs_given_written(const char *given, const KrsForm *form, const unsigned int *order, char parameter[][KRS_NAME],
                      unsigned int parameters)
{
    char given_placed[KRS_LINE * 2u];
    {
        VerbaLinea buffer_line = mmgr_line_over(given_placed, EMBED_SIZEOF(given_placed));
        mmgr_line_put(&buffer_line, given);
        if (mmgr_line_finish(&buffer_line) == 0u)
        {
            return 0;
        }
    }
    char text[KRS_LINE * 2u];
    if (!krs_fixed_placed(given_placed, EMBED_SIZEOF(given_placed)) ||
        !krs_text_named(form, order, parameter, parameters, text, EMBED_SIZEOF(text)) ||
        !krs_fixed_placed(text, EMBED_SIZEOF(text)))
    {
        return 0;
    }
    const char *const equals =
        EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = given_placed, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                   .other = " = ", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    if (equals == EMBED_NULL)
    {
        return 0;
    }
    char line[(KRS_LINE * 2u) + 4u];
    {
        VerbaLinea buffer_line = mmgr_line_over(line, EMBED_SIZEOF(line));
        mmgr_line_put(&buffer_line, text);
        mmgr_line_put(&buffer_line, "\\n");
        if (mmgr_line_finish(&buffer_line) == 0u)
        {
            return 0;
        }
    }
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = equals + 3, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = line,
                      .ci = EMBED_FALSE)
               ? 1
               : 0;
}

// the folder `path` lies in, into `folder`, which has room for `room`: "." where it names none
void krs_folder_of(const char *path, char *folder, embed_word room)
{
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    const char *const back =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\\');
    const char *const last = ((slash != EMBED_NULL) && ((back == EMBED_NULL) || (slash > back))) ? slash : back;
    if (last == EMBED_NULL)
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(folder, room);
            mmgr_line_put(&buffer_line, ".");
            (void)mmgr_line_finish(&buffer_line);
        }
        return;
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(folder, room);
        mmgr_line_put_max(&buffer_line, path, (embed_word)((int)(last - path)));
        (void)mmgr_line_finish(&buffer_line);
    }
}

int krs_place_read(const char *walk, unsigned int *place, int *length)
{
    unsigned long long read = 0ULL;
    const char *inside = walk + 1;
    if ((*walk != '{') || !line_number(&inside, 0, &read) || (*inside != '}') || (read > 0xffffffffULL))
    {
        return 0;
    }
    // a place an unsigned int represents, and the braces around it, which an int counts
    *place = (unsigned int)read;
    *length = (int)(inside + 1 - walk);
    return 1;
}
