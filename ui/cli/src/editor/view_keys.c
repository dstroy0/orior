// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// view_keys.c: the sort and the case of lines, and the selection that grows and shrinks. Also the view's commands,
// and the keys and the text that the view takes.
#include "../messages/messages.h"
#include "view_internal.h"

// Each byte's first rank in the collation: a blank, then an ASCII mark in the order that a collation of the root locale
// orders them. Then a digit, then a character whatever its case. A byte past ASCII comes past them all
static const unsigned short s_view_ranks[256] = {
    1000u, 1001u, 1002u, 1003u, 1004u, 1005u, 1006u, 1007u, 1008u, 1u,    1010u, 1011u, 1012u, 1013u, 1014u, 1015u,
    1016u, 1017u, 1018u, 1019u, 1020u, 1021u, 1022u, 1023u, 1024u, 1025u, 1026u, 1027u, 1028u, 1029u, 1030u, 1031u,
    1u,    7u,    11u,   23u,   33u,   24u,   22u,   10u,   12u,   13u,   19u,   27u,   4u,    3u,    9u,    20u,
    148u,  149u,  150u,  151u,  152u,  153u,  154u,  155u,  156u,  157u,  6u,    5u,    28u,   29u,   30u,   8u,
    18u,   397u,  398u,  399u,  400u,  401u,  402u,  403u,  404u,  405u,  406u,  407u,  408u,  409u,  410u,  411u,
    412u,  413u,  414u,  415u,  416u,  417u,  418u,  419u,  420u,  421u,  422u,  14u,   21u,   15u,   26u,   2u,
    25u,   397u,  398u,  399u,  400u,  401u,  402u,  403u,  404u,  405u,  406u,  407u,  408u,  409u,  410u,  411u,
    412u,  413u,  414u,  415u,  416u,  417u,  418u,  419u,  420u,  421u,  422u,  16u,   31u,   17u,   32u,   1127u,
    1128u, 1129u, 1130u, 1131u, 1132u, 1133u, 1134u, 1135u, 1136u, 1137u, 1138u, 1139u, 1140u, 1141u, 1142u, 1143u,
    1144u, 1145u, 1146u, 1147u, 1148u, 1149u, 1150u, 1151u, 1152u, 1153u, 1154u, 1155u, 1156u, 1157u, 1158u, 1159u,
    1160u, 1161u, 1162u, 1163u, 1164u, 1165u, 1166u, 1167u, 1168u, 1169u, 1170u, 1171u, 1172u, 1173u, 1174u, 1175u,
    1176u, 1177u, 1178u, 1179u, 1180u, 1181u, 1182u, 1183u, 1184u, 1185u, 1186u, 1187u, 1188u, 1189u, 1190u, 1191u,
    1192u, 1193u, 1194u, 1195u, 1196u, 1197u, 1198u, 1199u, 1200u, 1201u, 1202u, 1203u, 1204u, 1205u, 1206u, 1207u,
    1208u, 1209u, 1210u, 1211u, 1212u, 1213u, 1214u, 1215u, 1216u, 1217u, 1218u, 1219u, 1220u, 1221u, 1222u, 1223u,
    1224u, 1225u, 1226u, 1227u, 1228u, 1229u, 1230u, 1231u, 1232u, 1233u, 1234u, 1235u, 1236u, 1237u, 1238u, 1239u,
    1240u, 1241u, 1242u, 1243u, 1244u, 1245u, 1246u, 1247u, 1248u, 1249u, 1250u, 1251u, 1252u, 1253u, 1254u, 1255u,
};

// The runs of digits at `from_u64s` in `text`, `size` bytes, and at `to_u64s` in `supplied`, `length` bytes. They
// compare as the numbers they write, without their leading zeros, and each place moves past its run. Returns -1 or 1
// where the first is less or more, 0 where they are equal
EMBED_INLINE int view_numbers_compared(const ViewCtx *args)
{
    const char *const one = args->text;
    const char *const other = args->supplied;
    unsigned long long left = *args->from_u64s;
    unsigned long long right = *args->to_u64s;
    unsigned long long a_end = left;
    unsigned long long b_end = right;
    // each number's digits, then its leading zeros with its last digit kept
    a_end += (a_end < args->size)
                 ? cellul.span(&(CatenaFinitaCfg){.src = &one[a_end], .cap = args->size - a_end, .other = "0123456789"})
                 : 0ULL;
    b_end +=
        (b_end < args->length)
            ? cellul.span(&(CatenaFinitaCfg){.src = &other[b_end], .cap = args->length - b_end, .other = "0123456789"})
            : 0ULL;
    left += ((left + 1ULL) < a_end)
                ? cellul.span(&(CatenaFinitaCfg){.src = &one[left], .cap = (a_end - left) - 1ULL, .other = "0"})
                : 0ULL;
    right += ((right + 1ULL) < b_end)
                 ? cellul.span(&(CatenaFinitaCfg){.src = &other[right], .cap = (b_end - right) - 1ULL, .other = "0"})
                 : 0ULL;
    *args->from_u64s = a_end;
    *args->to_u64s = b_end;
    if (a_end - left != b_end - right)
    {
        return (a_end - left < b_end - right) ? -1 : 1;
    }
    const embed_iword digits =
        memor.cmp(&(MemoriaCfg){.src = one + left, .other = other + right, .bytes = a_end - left});
    if (digits == 0)
    {
        return 0;
    }
    return (digits < 0) ? -1 : 1;
}

// two lines level but for case: a small character, the greater byte, first
EMBED_INLINE int view_case_compared(const ViewCtx *args)
{
    const unsigned long long shorter = (args->size < args->length) ? args->size : args->length;
    const unsigned long long differs = cellul.diff(&(CatenaFinitaCfg){
        .src = args->text, .cap = (size_t)shorter, .other = args->supplied, .other_cap = (size_t)shorter});
    if (differs < shorter)
    {
        return ((unsigned char)args->text[differs] > (unsigned char)args->supplied[differs]) ? -1 : 1;
    }
    return 0;
}

// Two lines as the numeric collator orders them: by rank, and a run of digits by the number it writes. Where those are
// level, a small character comes before its capital. Returns below 0, 0 or above 0
static int view_lines_collated(const CliCompareCfg *args)
{
    const char *other = args->other;
    unsigned long long left = 0ULL;
    unsigned long long right = 0ULL;
    while ((left < args->one_length) && (right < args->other_length))
    {
        const unsigned char a = (unsigned char)args->one[left];
        const unsigned char b = (unsigned char)other[right];
        if (((unsigned int)(a - '0') < 10u) && ((unsigned int)(b - '0') < 10u))
        {
            const int numbers =
                EMBED_CALL(view_numbers_compared, ViewCtx, .text = args->one, .size = args->one_length,
                           .supplied = other, .length = args->other_length, .from_u64s = &left, .to_u64s = &right);
            if (numbers != 0)
            {
                return numbers;
            }
            continue;
        }
        if (s_view_ranks[a] != s_view_ranks[b])
        {
            return (s_view_ranks[a] < s_view_ranks[b]) ? -1 : 1;
        }
        left += 1ULL;
        right += 1ULL;
    }
    if ((left < args->one_length) || (right < args->other_length))
    {
        return (left < args->one_length) ? 1 : -1;
    }
    return EMBED_CALL(view_case_compared, ViewCtx, .text = args->one, .size = args->one_length, .supplied = other,
                      .length = args->other_length);
}

// two lines by their bytes
static int view_lines_bytes(const CliCompareCfg *args)
{
    const char *other = args->other;
    const unsigned long long shorter = (args->one_length < args->other_length) ? args->one_length : args->other_length;
    const embed_iword bytes = memor.cmp(&(MemoriaCfg){.src = args->one, .other = other, .bytes = shorter});
    if (bytes != 0)
    {
        return (bytes < 0) ? -1 : 1;
    }
    if (args->one_length == args->other_length)
    {
        return 0;
    }
    return (args->one_length < args->other_length) ? -1 : 1;
}

// one pass of the merge sort: each two runs of `width` lines in `order` merged into `work`, and level ones keep their
// order
EMBED_INLINE void view_lines_merge_pass(const ViewCtx *args)
{
    const unsigned int *const from = args->order;
    unsigned int *const into = args->work;
    // the width of a pass is below the count of lines, which an unsigned int counts
    const unsigned int width = (unsigned int)args->width;
    for (unsigned int first = 0u; first < args->count_u32; first += 2u * width)
    {
        const unsigned int middle = (first + width < args->count_u32) ? first + width : args->count_u32;
        const unsigned int end = (first + (2u * width) < args->count_u32) ? first + (2u * width) : args->count_u32;
        unsigned int left = first;
        unsigned int right = middle;
        for (unsigned int at = first; at < end; at += 1u)
        {
            int take_left = left < middle;
            if (take_left && (right < end))
            {
                const unsigned int one = from[left];
                const unsigned int other = from[right];
                const int compared = EMBED_CALL(args->compare, CliCompareCfg, .one = args->text + args->start[one],
                                                .one_length = args->start[one + 1u] - args->start[one] - 1ULL,
                                                .other = args->text + args->start[other],
                                                .other_length = args->start[other + 1u] - args->start[other] - 1ULL);
                take_left = (args->descending ? -compared : compared) <= 0;
            }
            into[at] = take_left ? from[left] : from[right];
            left += take_left ? 1u : 0u;
            right += take_left ? 0u : 1u;
        }
    }
}

// The `count` lines of `text`, each at its `start` and ending a byte before the next. Their numbers in `order` go
// through a merge sort by `compare`, or its reverse with `descending`, and level ones keep their order. `work` is a
// table of as many
EMBED_INLINE void view_lines_merge(const ViewCtx *args)
{
    unsigned int *from = args->order;
    unsigned int *into = args->work;
    for (unsigned int width = 1u; width < args->count_u32; width *= 2u)
    {
        EMBED_CALL(view_lines_merge_pass, ViewCtx, .order = from, .work = into, .width = width,
                   .count_u32 = args->count_u32, .compare = args->compare, .text = args->text, .start = args->start,
                   .descending = args->descending);
        unsigned int *const was = from;
        from = into;
        into = was;
    }
    if (from != args->order)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = args->order, .src = from, .bytes = (unsigned long long)args->count_u32 * sizeof(*args->order)});
    }
}

// The selection's lines, or with a cursor alone the whole text's, sorted by the numeric collator. With `unique`, the
// lines that repeat one before them come out, and the first of each stays. A table of the lines' places and numbers
// lasts the call, and the text is the edit's own
static int view_lines_sort(const ViewCtx *args)
{
    unsigned long long first = 0ULL;
    unsigned long long last = (EMBED_CALL(view_lines, ViewCtx, .view_read = args->view) != 0ULL)
                                  ? EMBED_CALL(view_lines, ViewCtx, .view_read = args->view) - 1ULL
                                  : 0ULL;
    if (EMBED_CALL(view_select, ViewCtx, .view_read = args->view))
    {
        EMBED_CALL(view_lines_cover, ViewCtx, .view_read = args->view, .first_pointer = &first, .last_pointer = &last);
    }
    // an unsigned int counts the lines a text holds
    const unsigned int count = (unsigned int)(last - first + 1ULL);
    if (count < 2u)
    {
        return 1;
    }
    CliViewEdit *const made =
        EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = (CliPosition){first, 0ULL},
                   .to = (CliPosition){last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)},
                   .append_bytes = 0ULL, .append_spans = 1ULL, .err_msg = args->err_msg);
    const unsigned long long table = (((unsigned long long)count + 1ULL) * sizeof(unsigned long long)) +
                                     ((unsigned long long)count * ((2ULL * sizeof(unsigned int)) + 1ULL));
    unsigned long long *const start =
        (made != NULL) ? g_platform_guard->temporary_buf_alloc(table, g_cli_views_owner) : NULL;
    if (start == NULL)
    {
        g_platform_guard->buf_release(made, g_cli_views_owner);
        return 0;
    }
    unsigned int *const order = (unsigned int *)(start + count + 1u);
    unsigned int *const work = order + count;
    unsigned char *const repeats = (unsigned char *)(work + count);
    const char *const consumed = made->consumed;
    const unsigned long long size = made->consumed_length;
    // each line starts past a newline, the newlines found a word at a time
    unsigned int line = 0u;
    start[0] = 0ULL;
    for (unsigned long long at = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = consumed,
                                            .at = 0ULL, .size = size, .set = "\n");
         at < size; at = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = consumed,
                                    .at = at + 1ULL, .size = size, .set = "\n"))
    {
        line += 1u;
        start[line] = at + 1ULL;
    }
    start[count] = size + 1ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        order[at] = at;
    }
    char *const put = made->put;
    unsigned long long at = 0ULL;
    if (args->unique)
    {
        EMBED_CALL(view_lines_merge, ViewCtx, .text = consumed, .start = start, .order = order, .work = work,
                   .count_u32 = count, .compare = view_lines_bytes, .descending = 0);
        memor.set(&(MemoriaCfg){.dst = repeats, .val = 0, .bytes = count});
        for (unsigned int sorted = 1u; sorted < count; sorted += 1u)
        {
            const unsigned int one = order[sorted - 1u];
            const unsigned int other = order[sorted];
            if (EMBED_CALL(view_lines_bytes, CliCompareCfg, .one = consumed + start[one],
                           .one_length = start[one + 1u] - start[one] - 1ULL, .other = consumed + start[other],
                           .other_length = start[other + 1u] - start[other] - 1ULL) == 0)
            {
                repeats[other] = 1u;
            }
        }
    }
    else
    {
        EMBED_CALL(view_lines_merge, ViewCtx, .text = consumed, .start = start, .order = order, .work = work,
                   .count_u32 = count, .compare = view_lines_collated, .descending = args->descending);
    }
    for (unsigned int written = 0u; written < count; written += 1u)
    {
        const unsigned int each = args->unique ? written : order[written];
        if (!args->unique || !repeats[each])
        {
            if (at != 0ULL)
            {
                put[at] = '\n';
                at += 1ULL;
            }
            const unsigned long long length = start[each + 1u] - start[each] - 1ULL;
            memor.cpy(&(MemoriaCfg){.dst = put + at, .src = consumed + start[each], .bytes = length});
            at += length;
        }
    }
    made->append_length = at;
    g_platform_guard->buf_release(start, g_cli_views_owner);
    return EMBED_CALL(view_cell_replace, ViewCtx, .view = args->view, .made = made, .err_msg = args->err_msg);
}

// whether a unit is a small character of a run of Latin-1, Greek or Cyrillic whose capitals are 0x20 before its small
// characters
EMBED_INLINE int view_unit_small(const ViewCtx *args)
{
    const unsigned int unit = args->unit;
    // Explicit cast reads the byte as its code point
    return ((unit < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = (embed_u8)unit})) ||
           ((unit >= 0xe0u) && (unit <= 0xfeu) && (unit != 0xf7u)) ||
           ((unit >= 0x3b1u) && (unit <= 0x3c9u) && (unit != 0x3c2u)) || ((unit >= 0x430u) && (unit <= 0x44fu));
}

// whether a unit is a capital of a run of Latin-1, Greek or Cyrillic whose small characters are 0x20 after its capitals
EMBED_INLINE int view_unit_capital(const ViewCtx *args)
{
    const unsigned int unit = args->unit;
    // Explicit cast reads the byte as its code point
    return ((unit < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)unit})) ||
           ((unit >= 0xc0u) && (unit <= 0xdeu) && (unit != 0xd7u)) || ((unit >= 0x391u) && (unit <= 0x3a9u)) ||
           ((unit >= 0x410u) && (unit <= 0x42fu));
}

// A unit of Latin Extended-A, which pairs each capital with the character after it, an even or an odd capital by its
// run. It goes into capitals where `upper`, else into small characters, and any other unit stays as it is
EMBED_INLINE unsigned int view_unit_case_paired(const ViewCtx *args)
{
    const unsigned int unit = args->unit;
    const int even_run = ((unit >= 0x100u) && (unit <= 0x137u)) || ((unit >= 0x14au) && (unit <= 0x177u));
    const int odd_run = ((unit >= 0x139u) && (unit <= 0x148u)) || ((unit >= 0x179u) && (unit <= 0x17eu));
    if (!even_run && !odd_run)
    {
        return unit;
    }
    const int capital = even_run ? ((unit & 1u) == 0u) : ((unit & 1u) == 1u);
    if (args->upper && !capital)
    {
        return unit - 1u;
    }
    if (!args->upper && capital)
    {
        return unit + 1u;
    }
    return unit;
}

// A character in its other case: with `upper` its capital, else its small character. This covers the characters of
// ASCII, Latin-1, Latin Extended-A, Greek and Cyrillic, and any other stays as it is. Each stays as many bytes of UTF-8
// as it was
EMBED_INLINE unsigned int view_unit_case(const ViewCtx *args)
{
    const unsigned int unit = args->unit;
    if (args->upper && EMBED_CALL(view_unit_small, ViewCtx, .unit = unit))
    {
        return unit - 0x20u;
    }
    if (!args->upper && EMBED_CALL(view_unit_capital, ViewCtx, .unit = unit))
    {
        return unit + 0x20u;
    }
    if (args->upper && (unit >= 0x450u) && (unit <= 0x45fu))
    {
        return unit - 0x50u;
    }
    if (!args->upper && (unit >= 0x400u) && (unit <= 0x40fu))
    {
        return unit + 0x50u;
    }
    return EMBED_CALL(view_unit_case_paired, ViewCtx, .unit = unit, .upper = args->upper);
}

// whether a unit is a character, and whether it carries a title's word on, a character, a digit or an apostrophe
EMBED_INLINE int view_unit_character(const ViewCtx *args)
{
    // Explicit cast reads the byte as its code point
    return EMBED_CALL(cli_text_table.alphanumeric, CliTextCfg, .character = args->unit) &&
           !((args->unit < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)args->unit}));
}

EMBED_INLINE int view_unit_word_on(const ViewCtx *args)
{
    return EMBED_CALL(cli_text_table.alphanumeric, CliTextCfg, .character = args->unit) || (args->unit == '\'') ||
           (args->unit == 0x2019u);
}

// the selection, or the word at the cursor, in capitals (`mode` 1), small characters (0) or with each word's first
// character a capital and the rest small (2)
EMBED_INLINE int view_case_change(const ViewCtx *args)
{
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    if (!EMBED_CALL(view_select, ViewCtx, .view_read = args->view))
    {
        unsigned long long start = 0ULL;
        unsigned long long end = 0ULL;
        if (!EMBED_CALL(view_word_span, ViewCtx, .view = args->view, .line = args->view->cursor.line,
                        .col = args->view->cursor.col, .from_u64s = &start, .to_u64s = &end))
        {
            return 1;
        }
        from = (CliPosition){args->view->cursor.line, start};
        to = (CliPosition){args->view->cursor.line, end};
    }
    CliViewEdit *const made = EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = from, .to = to,
                                         .append_bytes = 0ULL, .append_spans = 1ULL, .err_msg = args->err_msg);
    if (made == NULL)
    {
        return 0;
    }
    VerbaLinea cased = {made->put, made->consumed_length + 1ULL, 0ULL};
    int in_word = 0;
    for (unsigned long long at = 0ULL; at < made->consumed_length;)
    {
        unsigned long long bytes = 0ULL;
        const unsigned int unit = EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = made->consumed,
                                             .size = made->consumed_length, .at = at, .length = &bytes);
        at += bytes;
        if (args->mode == 2u)
        {
            const int begins = !in_word && EMBED_CALL(view_unit_character, ViewCtx, .unit = unit);
            in_word = begins || (in_word && EMBED_CALL(view_unit_word_on, ViewCtx, .unit = unit));
            const unsigned int inside_unit =
                in_word ? EMBED_CALL(view_unit_case, ViewCtx, .unit = unit, .upper = 0) : unit;
            EMBED_CALL(cli_line_character_internal.utf8_append, CliLineLetterCtx, .line = &cased,
                       .character =
                           begins ? EMBED_CALL(view_unit_case, ViewCtx, .unit = unit, .upper = 1) : inside_unit);
        }
        else
        {
            EMBED_CALL(cli_line_character_internal.utf8_append, CliLineLetterCtx, .line = &cased,
                       .character = EMBED_CALL(view_unit_case, ViewCtx, .unit = unit, .upper = args->mode == 1u));
        }
    }
    made->append_length = cased.at;
    const CliPosition cursor = args->view->cursor;
    const CliPosition anchor = args->view->anchor;
    const CliPosition end =
        EMBED_CALL(view_position_end, ViewCtx, .from = from, .text = made->put, .bytes = made->append_length);
    if (!EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = made, .type = CLI_VIEW_TYPE_NONE,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    EMBED_CALL(view_settle, ViewCtx, .view = args->view,
               .cursor = EMBED_CALL(view_position_map, ViewCtx, .place = cursor, .from = from, .to = to, .end = end,
                                    .after = 1),
               .anchor = EMBED_CALL(view_position_map, ViewCtx, .place = anchor, .from = from, .to = to, .end = end,
                                    .after = 0));
    return 1;
}

// the cursor taken past the bracket the one at it pairs with, where one is there
EMBED_INLINE void view_bracket_jump(const ViewCtx *args)
{
    CliPosition pair[2];
    if (EMBED_CALL(view_pair, ViewCtx, .view_read = args->view, .pair = pair))
    {
        EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = (CliPosition){pair[1].line, pair[1].col + 1ULL},
                   .extend = 0, .saved = 0);
    }
}

// the span Expand Selection takes: the tree passes the least first, and the view keeps that one
typedef struct
{
    int found;
    CliSymbolPosition from;
    CliSymbolPosition to;
} CliViewSpan;

static void view_span_save(const CliSpannedCfg *args)
{
    CliSymbolPosition from = args->from;
    CliSymbolPosition to = args->to;
    CliViewSpan *const span = (CliViewSpan *)args->context;
    if (!span->found)
    {
        span->found = 1;
        span->from = from;
        span->to = to;
    }
}

// The read of the spans for Expand Selection. It holds the view, the two ends of the selection and the span it saves.
// It also holds the line for an error and whether the read worked
typedef struct
{
    const CliView *view;
    CliPosition from;
    CliPosition to;
    CliViewSpan span;
    VerbaLinea *err_msg;
    int read;
} ViewGrowRead;

// the spans that hold the selection read off the text the document gives
static void view_grow_spans(const CliEachTextLengthCfg *args)
{
    ViewGrowRead *const grow = (ViewGrowRead *)args->context;
    // a place in a text a view shows is below 2^32 lines and columns
    grow->read = EMBED_CALL(
        cli_symbols_path_text_size_context_err_msg_from_symbol_position.spans,
        CliSymbolsPathTextSizeContextErrMsgFromSymbolPositionCfg, .path = grow->view->path, .text = args->text,
        .size = args->length,
        .from_symbol_position = (CliSymbolPosition){(unsigned int)grow->from.line, (unsigned int)grow->from.col},
        .to_symbol_position = (CliSymbolPosition){(unsigned int)grow->to.line, (unsigned int)grow->to.col},
        .each_spanned = view_span_save, .context = &grow->span, .err_msg = grow->err_msg);
}

// whether the selection is Expand Selection's last, with a step to take back
EMBED_INLINE int view_still_grow(const ViewCtx *args)
{
    return (args->view_read->grown_count != 0u) &&
           (args->view_read->cursor.line == args->view_read->grown_cursor.line) &&
           (args->view_read->cursor.col == args->view_read->grown_cursor.col) &&
           (args->view_read->anchor.line == args->view_read->grown_anchor.line) &&
           (args->view_read->anchor.col == args->view_read->grown_anchor.col);
}

// The selection grown to the least span the tree reads off the text that holds it and is more than it, with whether it
// grew into `any`. A paged text is not in memory whole, and has no spans to grow through. Returns 1, or 0 with why
// given
static int view_selection_spread(const ViewCtx *args)
{
    ViewGrowRead grow = {args->view, {0ULL, 0ULL}, {0ULL, 0ULL}, {0}, args->err_msg, 1};
    grow.span.found = 0;
    *args->any = 0;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &grow.from, .to_pointer = &grow.to);
    if (args->view->paged || !EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = args->view->key,
                                         .each = view_grow_spans, .context = &grow))
    {
        return 1;
    }
    if (!grow.read)
    {
        return 0;
    }
    const CliViewSpan span = grow.span;
    if (span.found)
    {
        *args->any = 1;
        args->view->anchor = (CliPosition){span.from.line, span.from.col};
        EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = (CliPosition){span.to.line, span.to.col},
                   .extend = 1, .saved = 0);
    }
    return 1;
}

// Expand Selection at one cursor of a view that holds more than one
static int view_selection_spread_one(const ViewCtx *args)
{
    int grew = 0;
    return EMBED_CALL(view_selection_spread, ViewCtx, .view = args->view, .any = &grew, .err_msg = args->err_msg);
}

// The selection grown by view_selection_spread. The selection it grew from stays for Shrink Selection. A view that
// holds more than one cursor grows the selection of each, and keeps the cursors of each step
static int view_selection_grow(const ViewCtx *args)
{
    if (args->view->others_count != 0u)
    {
        return EMBED_CALL(view_cursors_grown, ViewCtx, .view = args->view, .run = view_selection_spread_one,
                          .err_msg = args->err_msg);
    }
    const int still = EMBED_CALL(view_still_grow, ViewCtx, .view_read = args->view);
    const CliPosition cursor = args->view->cursor;
    const CliPosition anchor = args->view->anchor;
    int grew = 0;
    const int taken =
        EMBED_CALL(view_selection_spread, ViewCtx, .view = args->view, .any = &grew, .err_msg = args->err_msg);
    if (grew)
    {
        args->view->grown_count = still ? args->view->grown_count : 0u;
        if (args->view->grown_count == CLI_VIEW_GROWN)
        {
            for (unsigned int at = 1u; at < CLI_VIEW_GROWN; at += 1u)
            {
                args->view->grown[at - 1u][0] = args->view->grown[at][0];
                args->view->grown[at - 1u][1] = args->view->grown[at][1];
            }
            args->view->grown_count -= 1u;
        }
        args->view->grown[args->view->grown_count][0] = cursor;
        args->view->grown[args->view->grown_count][1] = anchor;
        args->view->grown_count += 1u;
        args->view->grown_cursor = args->view->cursor;
        args->view->grown_anchor = args->view->anchor;
    }
    return taken;
}

// The last step Expand Selection took taken back, where the selection is still the one it made. A view that holds more
// than one cursor puts back the cursors before its last step
EMBED_INLINE void view_selection_shrunk(const ViewCtx *args)
{
    if (args->view->others_count != 0u)
    {
        EMBED_CALL(view_cursors_shrunk, ViewCtx, .view = args->view);
    }
    else if (EMBED_CALL(view_still_grow, ViewCtx, .view_read = args->view))
    {
        args->view->grown_count -= 1u;
        args->view->anchor = args->view->grown[args->view->grown_count][1];
        EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = args->view->grown[args->view->grown_count][0],
                   .extend = 1, .saved = 0);
        args->view->grown_cursor = args->view->cursor;
        args->view->grown_anchor = args->view->anchor;
    }
}

// The names of the menus' commands that view_command_run takes, in byte order for a binary search. Each name here has
// its branch there, and each branch there has its name here
static const char *const s_view_commands[] = {
    "all-occurrences",  "bracket",        "comment",         "copy-line-down",
    "copy-line-up",     "cursor-above",   "cursor-below",    "expand-line-selection",
    "expand-selection", "fill-paragraph", "fold-all",        "join-lines",
    "lower-case",       "move-line-down", "move-line-up",    "next-occurrence",
    "shrink-selection", "sort-ascending", "sort-descending", "title-case",
    "unfold-all",       "unique-lines",   "upper-case"};
#define VIEW_COMMANDS (sizeof(s_view_commands) / sizeof(s_view_commands[0]))

// How each name of s_view_commands runs at the cursors of a view, at the same place: the CLI_VIEW_RUNS bits, or 0 where
// it runs once for the whole view. The commands that add cursors or fold run once. Expand and Shrink Selection run
// once, and they grow or shrink the selection at each cursor with the steps of all the cursors
#define VIEW_RUNS_LINE_EDIT (CLI_VIEW_RUNS_EACH | CLI_VIEW_RUNS_LINES)
static const unsigned char s_view_command_runs[] = {0u,
                                                    CLI_VIEW_RUNS_EACH,
                                                    VIEW_RUNS_LINE_EDIT,
                                                    VIEW_RUNS_LINE_EDIT | CLI_VIEW_RUNS_BELOW,
                                                    VIEW_RUNS_LINE_EDIT,
                                                    0u,
                                                    0u,
                                                    CLI_VIEW_RUNS_EACH,
                                                    0u,
                                                    VIEW_RUNS_LINE_EDIT,
                                                    0u,
                                                    VIEW_RUNS_LINE_EDIT,
                                                    CLI_VIEW_RUNS_EACH,
                                                    VIEW_RUNS_LINE_EDIT | CLI_VIEW_RUNS_BELOW,
                                                    VIEW_RUNS_LINE_EDIT,
                                                    0u,
                                                    0u,
                                                    VIEW_RUNS_LINE_EDIT,
                                                    VIEW_RUNS_LINE_EDIT,
                                                    CLI_VIEW_RUNS_EACH,
                                                    0u,
                                                    VIEW_RUNS_LINE_EDIT,
                                                    CLI_VIEW_RUNS_EACH};
_Static_assert(sizeof(s_view_command_runs) == VIEW_COMMANDS,
               "s_view_command_runs holds one entry for each name of s_view_commands");

// The place of the name `key` in s_view_commands, by a binary search, or VIEW_COMMANDS where it is none of them
EMBED_INLINE unsigned int view_command_at(const char *key)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = CLI_NAME_MAX_LEN});
    unsigned int low = 0u;
    unsigned int high = (unsigned int)VIEW_COMMANDS;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const char *const name = s_view_commands[middle];
        const unsigned long long other = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_NAME_MAX_LEN});
        // the compare reads the shorter name and its terminator, and stops there
        const unsigned long long bound = ((length < other) ? length : other) + 1ULL;
        const unsigned long long differs =
            cellul.diff(&(CatenaFinitaCfg){.src = key, .cap = bound, .other = name, .other_cap = bound});
        if (differs == bound)
        {
            return middle;
        }
        if ((unsigned char)key[differs] < (unsigned char)name[differs])
        {
            high = middle;
        }
        else
        {
            low = middle + 1u;
        }
    }
    return (unsigned int)VIEW_COMMANDS;
}

int cli_view_command_known(const CliViewAtCfg *args)
{
    return view_command_at(args->key) < VIEW_COMMANDS;
}

int cli_view_command_each(const CliViewAtCfg *args)
{
    const unsigned int at = view_command_at(args->key);
    return (at < VIEW_COMMANDS) && (s_view_command_runs[at] != 0u);
}

// `name` run where it names a line edit of the menus: 1 with whether the view took it into `reserved`, or 0 where it
// names none
static int view_command_run(const ViewCtx *args)
{
    int *reserved = args->reserved;
    if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "comment"))
    {
        if (args->view->comment_line[0] != '\0')
        {
            *reserved = view_lines_comment(args);
        }
        else if (args->view->comment_open[0] != '\0')
        {
            *reserved = view_block_comment(args);
        }
        else
        {
            *reserved = 1;
        }
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "expand-line-selection"))
    {
        view_line_select(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "join-lines"))
    {
        *reserved = view_lines_join(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "fill-paragraph"))
    {
        *reserved = view_lines_fill(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "sort-ascending") ||
             EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "sort-descending"))
    {
        *reserved = EMBED_CALL(view_lines_sort, ViewCtx, .view = args->view,
                               .descending =
                                   EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "sort-descending"),
                               .unique = 0, .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "unique-lines"))
    {
        *reserved = EMBED_CALL(view_lines_sort, ViewCtx, .view = args->view, .descending = 0, .unique = 1,
                               .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "upper-case") ||
             EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "lower-case") ||
             EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "title-case"))
    {
        const unsigned int title_mode =
            EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "title-case") ? 2u : 0u;
        *reserved = EMBED_CALL(
            view_case_change, ViewCtx, .view = args->view,
            .mode = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "upper-case") ? 1u : title_mode,
            .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "copy-line-up") ||
             EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "copy-line-down"))
    {
        *reserved = EMBED_CALL(view_lines_copy, ViewCtx, .view = args->view,
                               .up = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "copy-line-up"),
                               .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "move-line-up") ||
             EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "move-line-down"))
    {
        *reserved = EMBED_CALL(view_lines_move, ViewCtx, .view = args->view,
                               .up = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "move-line-up"),
                               .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "bracket"))
    {
        view_bracket_jump(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "expand-selection"))
    {
        *reserved = view_selection_grow(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "shrink-selection"))
    {
        view_selection_shrunk(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "fold-all"))
    {
        (void)view_folds_all(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "unfold-all"))
    {
        view_folds_none(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "cursor-above") ||
             EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "cursor-below"))
    {
        *reserved =
            EMBED_CALL(view_cursors_add, ViewCtx, .view = args->view,
                       .forward = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "cursor-below"),
                       .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "next-occurrence"))
    {
        *reserved = EMBED_CALL(view_occurrence_next, ViewCtx, .view = args->view, .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "all-occurrences"))
    {
        *reserved = EMBED_CALL(view_occurrences_all, ViewCtx, .view = args->view, .err_msg = args->err_msg);
    }
    else
    {
        return 0;
    }
    return 1;
}

// An Up or Down arrow with Mod or Alt down, taken. With Mod alone, the view scrolls a line, and the cursor stays. With
// Alt alone, the selection's lines move a line, or with Shift they copy. With both, a cursor comes a line up or down
// from each cursor
EMBED_INLINE void view_vertical_key(const ViewCtx *args)
{
    CliView *const view = args->view;
    const int up = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Up");
    if (args->mod && !args->alt && !args->shift)
    {
        view->top = up ? EMBED_CALL(view_up, ViewCtx, .view_read = view, .line = view->top, .count = 1ULL)
                       : EMBED_CALL(view_down, ViewCtx, .view_read = view, .line = view->top, .count = 1ULL);
    }
    else if (args->mod && args->alt && !args->shift)
    {
        *args->reserved = EMBED_CALL(view_cursors_add, ViewCtx, .view = view, .forward = !up, .err_msg = args->err_msg);
    }
    else if (args->alt && !args->mod)
    {
        *args->reserved = args->shift
                              ? EMBED_CALL(view_lines_copy, ViewCtx, .view = view, .up = up, .err_msg = args->err_msg)
                              : EMBED_CALL(view_lines_move, ViewCtx, .view = view, .up = up, .err_msg = args->err_msg);
    }
}

// A key with Mod and not Alt down that selects, joins, comments, deletes, indents, jumps or inserts lines, or deletes a
// word, taken. Returns 1, or 0 where it is none of them
EMBED_INLINE int view_mod_line_key(const ViewCtx *args);

// A key's name taken where it runs a line edit, by the keys the page's editor binds them to. Returns 1 with whether the
// view took it into `reserved`, or 0 where the key is none of them
EMBED_INLINE int view_line_key(const ViewCtx *args)
{
    int *reserved = args->reserved;
    const int vertical = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Up") ||
                         EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Down");
    if (vertical && (args->mod || args->alt))
    {
        view_vertical_key(args);
        return 1;
    }
    if (args->alt && args->shift && !args->mod &&
        EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Right"))
    {
        *reserved = view_selection_grow(args);
        return 1;
    }
    if (args->alt && args->shift && !args->mod &&
        EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Left"))
    {
        view_selection_shrunk(args);
        return 1;
    }
    if (args->mod && !args->alt && view_mod_line_key(args))
    {
        return 1;
    }
    if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Tab"))
    {
        CliPosition from;
        CliPosition to;
        EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
        if (args->shift || (from.line != to.line))
        {
            *reserved = EMBED_CALL(view_lines_indent, ViewCtx, .view = args->view, .deeper = !args->shift,
                                   .err_msg = args->err_msg);
            return 1;
        }
    }
    return 0;
}

EMBED_INLINE int view_mod_line_key(const ViewCtx *args)
{
    int *reserved = args->reserved;
    if (!args->shift && EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "L"))
    {
        view_line_select(args);
        return 1;
    }
    if (!args->shift && EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "J"))
    {
        *reserved = view_lines_join(args);
        return 1;
    }
    if (!args->shift && EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "D"))
    {
        *reserved = EMBED_CALL(view_occurrence_next, ViewCtx, .view = args->view, .err_msg = args->err_msg);
        return 1;
    }
    if (args->shift && EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "L"))
    {
        *reserved = EMBED_CALL(view_occurrences_all, ViewCtx, .view = args->view, .err_msg = args->err_msg);
        return 1;
    }
    if (!args->shift && EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "/"))
    {
        return EMBED_CALL(view_command_run, ViewCtx, .view = args->view, .name = "comment", .reserved = reserved,
                          .err_msg = args->err_msg);
    }
    if (args->shift && EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "K"))
    {
        *reserved = view_lines_delete(args);
        return 1;
    }
    if (!args->shift && (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "]") ||
                         EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "[")))
    {
        *reserved = EMBED_CALL(view_lines_indent, ViewCtx, .view = args->view,
                               .deeper = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "]"),
                               .err_msg = args->err_msg);
        return 1;
    }
    if (args->shift && EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "\\"))
    {
        view_bracket_jump(args);
        return 1;
    }
    if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Enter"))
    {
        *reserved =
            EMBED_CALL(view_line_insert, ViewCtx, .view = args->view, .below = !args->shift, .err_msg = args->err_msg);
        return 1;
    }
    if (!EMBED_CALL(view_select, ViewCtx, .view_read = args->view) &&
        EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Backspace") &&
        (args->view->cursor.col != 0ULL))
    {
        *reserved =
            EMBED_CALL(view_edit, ViewCtx, .view = args->view,
                       .from = EMBED_CALL(view_word_leave, ViewCtx, .view = args->view, .place = args->view->cursor),
                       .to = args->view->cursor, .text = "", .length = 0ULL, .type = CLI_VIEW_TYPE_DELETE,
                       .err_msg = args->err_msg);
        return 1;
    }
    if (!EMBED_CALL(view_select, ViewCtx, .view_read = args->view) &&
        EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Delete") &&
        (args->view->cursor.col <
         EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = args->view->cursor.line)))
    {
        *reserved =
            EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = args->view->cursor,
                       .to = EMBED_CALL(view_word_right, ViewCtx, .view = args->view, .place = args->view->cursor),
                       .text = "", .length = 0ULL, .type = CLI_VIEW_TYPE_DELETE_FORWARD, .err_msg = args->err_msg);
        return 1;
    }
    return 0;
}

// a key's name parsed: the modifier keys down into `mod`, `shift` and `alt`, and the key's own name
EMBED_INLINE const char *view_key_read(const ViewCtx *args)
{
    const char *name = args->name;
    int *mod = args->mod_pointer;
    int *shift = args->shift_pointer;
    int *alt = args->alt_pointer;
    *mod = 0;
    *shift = 0;
    *alt = 0;
    for (;;)
    {
        if (memor.cmp(&(MemoriaCfg){.src = name, .other = "Mod+", .bytes = 4u}) == 0)
        {
            *mod = 1;
            name += 4;
        }
        else if (memor.cmp(&(MemoriaCfg){.src = name, .other = "Shift+", .bytes = 6u}) == 0)
        {
            *shift = 1;
            name += 6;
        }
        else if (memor.cmp(&(MemoriaCfg){.src = name, .other = "Alt+", .bytes = 4u}) == 0)
        {
            *alt = 1;
            name += 4;
        }
        else if (memor.cmp(&(MemoriaCfg){.src = name, .other = "Ctrl+", .bytes = 5u}) == 0)
        {
            *mod = 1;
            name += 5;
        }
        else
        {
            return name;
        }
    }
}

// The cursor moved a unit, or with `mod` a word, left, or where `forward` right. Where `shift` is not down, a selection
// collapses to its end that way. Where it is down, the selection grows
EMBED_INLINE void view_key_across(const ViewCtx *args)
{
    CliView *const view = args->view;
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = view, .from_pointer = &from, .to_pointer = &to);
    CliPosition place;
    if (args->mod)
    {
        place = args->forward ? EMBED_CALL(view_word_right, ViewCtx, .view = view, .place = view->cursor)
                              : EMBED_CALL(view_word_leave, ViewCtx, .view = view, .place = view->cursor);
    }
    else if (!args->shift && EMBED_CALL(view_select, ViewCtx, .view_read = view))
    {
        place = args->forward ? to : from;
    }
    else
    {
        place = args->forward ? EMBED_CALL(view_right, ViewCtx, .view = view, .place = view->cursor)
                              : EMBED_CALL(view_leave, ViewCtx, .view = view, .place = view->cursor);
    }
    EMBED_CALL(view_move, ViewCtx, .view = view, .place = place, .extend = args->shift, .saved = 0);
}

// the cursor moved to the line's first character, or its start where it is there, or with `mod` to the text's start
EMBED_INLINE void view_key_home(const ViewCtx *args)
{
    CliView *const view = args->view;
    CliPosition place = {0ULL, 0ULL};
    if (!args->mod)
    {
        const unsigned long long first =
            EMBED_CALL(view_first_character, ViewCtx, .view = view, .line = view->cursor.line);
        place = (CliPosition){view->cursor.line, (view->cursor.col == first) ? 0ULL : first};
    }
    EMBED_CALL(view_move, ViewCtx, .view = view, .place = place, .extend = args->shift, .saved = 0);
}

// the cursor moved to its line's end, or with `mod` to the text's end
EMBED_INLINE void view_key_end(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned long long lines = EMBED_CALL(view_lines, ViewCtx, .view_read = view);
    const unsigned long long last = (lines != 0ULL) ? lines - 1ULL : 0ULL;
    const unsigned long long line =
        args->mod ? EMBED_CALL(view_displayed_up, ViewCtx, .view_read = view, .line = last) : view->cursor.line;
    const CliPosition place = {line, EMBED_CALL(view_length, ViewCtx, .view = view, .line = line)};
    EMBED_CALL(view_move, ViewCtx, .view = view, .place = place, .extend = args->shift, .saved = 0);
}

// the cursor and the top moved a page up, or where `forward` down. A page is the rows less one: the last row seen
// stays in view
EMBED_INLINE void view_key_page(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned int rows = (view->rows > 1u) ? view->rows : 1u;
    const unsigned long long by = rows - 1u;
    EMBED_CALL(view_vertical, ViewCtx, .view = view, .by = args->forward ? (long long)by : -(long long)by,
               .extend = args->shift);
    // a view that wraps its lines counts rows that are not lines, and the follow places its top
    if (!EMBED_CALL(view_wrapping, ViewCtx, .view_read = view))
    {
        view->top = args->forward ? EMBED_CALL(view_down, ViewCtx, .view_read = view, .line = view->top, .count = by)
                                  : EMBED_CALL(view_up, ViewCtx, .view_read = view, .line = view->top, .count = by);
    }
    EMBED_CALL(view_follow, ViewCtx, .view = view);
}

// a key that moves the cursor taken: an arrow, Home, End or a page key; 1, or 0 where the key is none of them
EMBED_INLINE int view_move_key(const ViewCtx *args)
{
    const char *const name = args->name;
    const int left = EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Left");
    const int up = EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Up");
    const int page_up = EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "PageUp");
    if (left || EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Right"))
    {
        EMBED_CALL(view_key_across, ViewCtx, .view = args->view, .mod = args->mod, .shift = args->shift,
                   .forward = !left);
    }
    else if (up || EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Down"))
    {
        EMBED_CALL(view_vertical, ViewCtx, .view = args->view, .by = up ? -1LL : 1LL, .extend = args->shift);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Home"))
    {
        EMBED_CALL(view_key_home, ViewCtx, .view = args->view, .mod = args->mod, .shift = args->shift);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "End"))
    {
        EMBED_CALL(view_key_end, ViewCtx, .view = args->view, .mod = args->mod, .shift = args->shift);
    }
    else if (page_up || EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "PageDown"))
    {
        EMBED_CALL(view_key_page, ViewCtx, .view = args->view, .shift = args->shift, .forward = !page_up);
    }
    else
    {
        return 0;
    }
    return 1;
}

// This function reads the start and the length of `line` of the stored text `one` into `start` and `length`
EMBED_INLINE void view_line_place(const CliStoredText *one, unsigned long long line, unsigned long long *start,
                                  unsigned long long *length)
{
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = one->lines.starts, .offset = line * sizeof(*start), .dst = start, .bytes = sizeof(*start)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = one->lines.lengths, .offset = line * sizeof(*length), .dst = length, .bytes = sizeof(*length)});
}

// This function puts the selection on the system's clipboard. Where no selection is, it puts the cursor's line and
// its line end. The clipboard reads each line's span from the text's cell, and puts its own line end between lines. It
// writes the span it put into `from_pointer` and `to_pointer`. It gives 1, or 0 where the clipboard took nothing.
// The read runs as a job of the store
// The span that the cursor `one` copies: its selection, or where `lines` its whole line and its line end. The text's
// last line has no line end
EMBED_INLINE void view_copied_span(const CliStoredText *one, const CliViewCursor *cursor, int lines, CliPosition *from,
                                   CliPosition *to)
{
    const int anchored = EMBED_CALL(view_before, ViewCtx, .one = cursor->anchor, .other = cursor->cursor);
    *from = anchored ? cursor->anchor : cursor->cursor;
    *to = anchored ? cursor->cursor : cursor->anchor;
    if (lines)
    {
        unsigned long long start = 0ULL;
        unsigned long long length = 0ULL;
        view_line_place(one, cursor->cursor.line, &start, &length);
        *from = (CliPosition){cursor->cursor.line, 0ULL};
        *to = ((cursor->cursor.line + 1ULL) < one->lines.lines) ? (CliPosition){cursor->cursor.line + 1ULL, 0ULL}
                                                                : (CliPosition){cursor->cursor.line, length};
    }
}

// Whether the cursor at `at` of the `cursors` in order copies a span. With `lines`, it copies its line where the cursor
// before it is on another line. Else it copies its selection where that is not empty
EMBED_INLINE int view_copied_takes(const CliViewCursor *cursors, unsigned int at, int lines)
{
    if (lines)
    {
        return (at == 0u) || (cursors[at].cursor.line != cursors[at - 1u].cursor.line);
    }
    return (cursors[at].cursor.line != cursors[at].anchor.line) || (cursors[at].cursor.col != cursors[at].anchor.col);
}

// The units of the span from `from` to `to` of the stored text `one`: put on the clipboard where `put`, with a line
// end between its lines. Returns how many units it holds
EMBED_INLINE unsigned long long view_copied_units(const CliStoredText *one, CliPosition from, CliPosition to, int put)
{
    unsigned long long count = 0ULL;
    for (unsigned long long line = from.line; line <= to.line; line += 1ULL)
    {
        unsigned long long start = 0ULL;
        unsigned long long length = 0ULL;
        view_line_place(one, line, &start, &length);
        const unsigned long long first = (line == from.line) ? from.col : 0ULL;
        const unsigned long long end = (line == to.line) ? to.col : length;
        count += (end > first) ? (end - first) : 0ULL;
        if (put)
        {
            (void)cli_clipboard_units_append(
                &(CarcerMovableCfg){.cell = one->lines.units,
                                    .offset = (start + first) * sizeof(unsigned short),
                                    .bytes = ((end > first) ? (end - first) : 0ULL) * sizeof(unsigned short)});
        }
        if (put && (line < to.line))
        {
            (void)cli_clipboard_units_break(&(CliClipboardUnitsCtx){.count = 0ULL});
        }
    }
    return count;
}

EMBED_INLINE int view_copied_read(const ViewCtx *args)
{
    const CliView *const view = args->view;
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = view->key);
    if ((one == NULL) || view->paged || (one->lines.lines == 0u))
    {
        return 0;
    }
    // Every cursor in the order of the text. Where each selection is empty, each cursor's line goes, a line once. Else
    // each selection that is not empty goes, with a line end between them
    CliViewCursor own = {view->cursor, view->anchor, 0ULL, 0};
    CliViewCursor *const ordered =
        (view->others_count != 0u) ? EMBED_CALL(view_cursors_ordered, ViewCtx, .view = args->view) : NULL;
    const CliViewCursor *const cursors = (ordered != NULL) ? ordered : &own;
    const unsigned int count = (ordered != NULL) ? view->others_count + 1u : 1u;
    int lines = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        lines = lines && !view_copied_takes(cursors, at, 0);
    }
    unsigned long long units = 0ULL;
    unsigned long long breaks = 0ULL;
    unsigned int spans = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        CliPosition from;
        CliPosition to;
        if (view_copied_takes(cursors, at, lines))
        {
            view_copied_span(one, &cursors[at], lines, &from, &to);
            units += view_copied_units(one, from, to, 0);
            breaks += (to.line - from.line) + (((spans != 0u) && !lines) ? 1ULL : 0ULL);
            spans += 1u;
        }
    }
    int taken = cli_clipboard_units_take(&(CliClipboardUnitsCtx){.count = units, .breaks = breaks});
    spans = 0u;
    for (unsigned int at = 0u; taken && (at < count); at += 1u)
    {
        CliPosition from;
        CliPosition to;
        if (view_copied_takes(cursors, at, lines))
        {
            if ((spans != 0u) && !lines)
            {
                (void)cli_clipboard_units_break(&(CliClipboardUnitsCtx){.count = 0ULL});
            }
            view_copied_span(one, &cursors[at], lines, &from, &to);
            (void)view_copied_units(one, from, to, 1);
            spans += 1u;
        }
    }
    view_copied_span(one, &own, lines, args->from_pointer, args->to_pointer);
    g_platform_guard->buf_release(ordered, g_cli_views_owner);
    taken = taken && cli_clipboard_units_put(&(CliClipboardUnitsCtx){.count = 0ULL});
    return taken;
}

// the copy, as a job of the store
static void view_copied_job(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    ViewStoreCall *const call = (ViewStoreCall *)context;
    call->answer = view_copied_read(call->args);
}

EMBED_INLINE int view_copied(const ViewCtx *args)
{
    ViewStoreCall call = {args, 0};
    cli_document_run(view_copied_job, &call);
    return call.answer;
}

// This function puts the clipboard's text in place of the selection, or at the cursor where no selection is. The
// edit's cell takes the text as UTF-8 straight from the clipboard's own memory. It gives 1, or 0 with why given where
// the edit fails.
EMBED_INLINE int view_pasted(const ViewCtx *args)
{
    CliView *const view = args->view;
    unsigned long long count = 0ULL;
    const unsigned short *const units = cli_clipboard_units_open(&(CliClipboardUnitsCtx){.count_out = &count});
    if ((units == NULL) || (count == 0ULL))
    {
        cli_clipboard_units_close(&(CliClipboardUnitsCtx){.count = 0ULL});
        return 1;
    }
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = view, .from_pointer = &from, .to_pointer = &to);
    // a UTF-16 unit makes at most 3 bytes of UTF-8, and a pair of them at most 4
    const unsigned long long bytes = 3ULL * count;
    CliViewEdit *const made = EMBED_CALL(view_edit_cell, ViewCtx, .view = view, .from = from, .to = to,
                                         .append_bytes = bytes, .append_spans = 0ULL, .err_msg = args->err_msg);
    if (made == NULL)
    {
        cli_clipboard_units_close(&(CliClipboardUnitsCtx){.count = 0ULL});
        return 0;
    }
    VerbaLinea put = {made->put, bytes + 1ULL, 0ULL};
    EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = &put, .units = units,
               .count = count);
    cli_clipboard_units_close(&(CliClipboardUnitsCtx){.count = 0ULL});
    made->append_length = mmgr_line_finish(&put);
    return EMBED_CALL(view_edit_cell_write, ViewCtx, .view = view, .made = made, .type = CLI_VIEW_TYPE_NONE,
                      .err_msg = args->err_msg);
}

// A cut at each cursor of a view that holds more than one: its cursors in order as they were before the cut, whether
// each cuts its line, and the place among them of the next
typedef struct
{
    const CliViewCursor *ordered;
    int lines;
    unsigned int at;
} ViewCutRun;
static ViewCutRun s_view_cut;

// The span that the copy took at the view's cursor taken out: its selection, or its line with its line end. A cursor
// on the line of the cursor before it takes out nothing, as that line went
static int view_cut_one(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned int at = s_view_cut.at;
    s_view_cut.at += 1u;
    if (!view_copied_takes(s_view_cut.ordered, at, s_view_cut.lines))
    {
        return 1;
    }
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = view, .from_pointer = &from, .to_pointer = &to);
    if (s_view_cut.lines)
    {
        const unsigned long long line = view->cursor.line;
        from = (CliPosition){line, 0ULL};
        to = (line + 1ULL < EMBED_CALL(view_lines, ViewCtx, .view_read = view))
                 ? (CliPosition){line + 1ULL, 0ULL}
                 : (CliPosition){line, EMBED_CALL(view_length, ViewCtx, .view = view, .line = line)};
    }
    return EMBED_CALL(view_edit, ViewCtx, .view = view, .from = from, .to = to, .text = "", .length = 0ULL,
                      .type = CLI_VIEW_TYPE_DELETE, .err_msg = args->err_msg);
}

// The copy at each cursor, then the span that each copied taken out, as one step
EMBED_INLINE int view_cut_each(const ViewCtx *args)
{
    CliPosition from;
    CliPosition to;
    CliViewCursor *const ordered = EMBED_CALL(view_cursors_ordered, ViewCtx, .view = args->view);
    if ((ordered == NULL) ||
        !EMBED_CALL(view_copied, ViewCtx, .view = args->view, .from_pointer = &from, .to_pointer = &to))
    {
        g_platform_guard->buf_release(ordered, g_cli_views_owner);
        return 1;
    }
    int lines = 1;
    for (unsigned int at = 0u; at <= args->view->others_count; at += 1u)
    {
        lines = lines && !view_copied_takes(ordered, at, 0);
    }
    s_view_cut = (ViewCutRun){ordered, lines, 0u};
    const int cut =
        EMBED_CALL(view_cursors_each, ViewCtx, .view = args->view, .run = view_cut_one, .err_msg = args->err_msg);
    s_view_cut = (ViewCutRun){NULL, 0, 0u};
    g_platform_guard->buf_release(ordered, g_cli_views_owner);
    return cut;
}

// A paste at each cursor of a view that holds more than one: the clipboard's text as UTF-8 and its bytes, where the
// next line of it starts, and whether each cursor takes a line of it
typedef struct
{
    const char *text;
    unsigned long long length;
    unsigned long long at;
    int spread;
} ViewPasteRun;
static ViewPasteRun s_view_paste;

// The clipboard's text put at the view's cursor in place of its selection: its next line where it spreads, else all
static int view_paste_one(const ViewCtx *args)
{
    const char *piece = s_view_paste.text;
    unsigned long long length = s_view_paste.length;
    if (s_view_paste.spread)
    {
        const unsigned long long start =
            (s_view_paste.at < s_view_paste.length) ? s_view_paste.at : s_view_paste.length;
        const char *const line_end = memor.chr(&(MemoriaCfg){
            .src = s_view_paste.text + start, .val = '\n', .bytes = (embed_word)(s_view_paste.length - start)});
        // the line end is inside the text, after its start
        const unsigned long long end =
            (line_end != NULL) ? (unsigned long long)(line_end - s_view_paste.text) : s_view_paste.length;
        s_view_paste.at = end + 1ULL;
        piece = s_view_paste.text + start;
        length = end - start;
        length -= ((length != 0ULL) && (piece[length - 1ULL] == '\r')) ? 1ULL : 0ULL;
    }
    return EMBED_CALL(view_type, ViewCtx, .view = args->view, .text = piece, .length = length,
                      .type = CLI_VIEW_TYPE_NONE, .err_msg = args->err_msg);
}

// The clipboard's text put at each cursor as one step, as VS Code spreads it. Where its lines, a line end at its end
// left out, are as many as the cursors, each cursor takes one line in the order of the text. Else each takes it all
EMBED_INLINE int view_pasted_each(const ViewCtx *args)
{
    unsigned long long count = 0ULL;
    const unsigned short *const units = cli_clipboard_units_open(&(CliClipboardUnitsCtx){.count_out = &count});
    if ((units == NULL) || (count == 0ULL))
    {
        cli_clipboard_units_close(&(CliClipboardUnitsCtx){.count = 0ULL});
        return 1;
    }
    // a UTF-16 unit makes at most 3 bytes of UTF-8, and a pair of them at most 4
    const unsigned long long bytes = 3ULL * count;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes + 1ULL, g_cli_views_owner);
    if (text == NULL)
    {
        cli_clipboard_units_close(&(CliClipboardUnitsCtx){.count = 0ULL});
        mmgr_line_put(args->err_msg, cli_message("pages-edit.not-enough-memory-edit"));
        return 0;
    }
    VerbaLinea put = {text, bytes + 1ULL, 0ULL};
    EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = &put, .units = units,
               .count = count);
    cli_clipboard_units_close(&(CliClipboardUnitsCtx){.count = 0ULL});
    const unsigned long long length = mmgr_line_finish(&put);
    unsigned long long used = length;
    used -= ((used != 0ULL) && (text[used - 1ULL] == '\n')) ? 1ULL : 0ULL;
    used -= ((used != 0ULL) && (text[used - 1ULL] == '\r')) ? 1ULL : 0ULL;
    unsigned long long lines = 1ULL;
    for (unsigned long long at = 0ULL; at < used;)
    {
        const char *const line_end =
            memor.chr(&(MemoriaCfg){.src = text + at, .val = '\n', .bytes = (embed_word)(used - at)});
        if (line_end == NULL)
        {
            break;
        }
        lines += 1ULL;
        // the line end is inside the text, after `at`
        at = (unsigned long long)(line_end - text) + 1ULL;
    }
    const int spread = lines == (unsigned long long)args->view->others_count + 1ULL;
    s_view_paste = (ViewPasteRun){text, spread ? used : length, 0ULL, spread};
    const int pasted =
        EMBED_CALL(view_cursors_each, ViewCtx, .view = args->view, .run = view_paste_one, .err_msg = args->err_msg);
    s_view_paste = (ViewPasteRun){NULL, 0ULL, 0ULL, 0};
    g_platform_guard->buf_release(text, g_cli_views_owner);
    return pasted;
}

// A key taken: 1, or 0 with why given where an edit it makes fails. The view takes a key it has no use for, and does
// nothing with it
EMBED_INLINE int view_on_key(const ViewCtx *args)
{
    // Vim's keys get the first ask, while find's bar does not have the keys. Vim reaches the table under this key, and
    // the copy goes back to the table before it and reads again after it
    if (!(args->view->find_open && args->view->find_focus))
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_views,
                                .offset = (unsigned long long)args->view->place * sizeof(CliView),
                                .src = args->view,
                                .bytes = sizeof(CliView)});
        const int taken = EMBED_CALL(cli_vim_view.key, CliVimCfg, .key = args->view->key, .name = args->supplied,
                                     .err_msg = args->err_msg);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_views,
                                .offset = (unsigned long long)args->view->place * sizeof(CliView),
                                .dst = args->view,
                                .bytes = sizeof(CliView)});
        args->view->place = args->view->place;
        if (taken)
        {
            return 1;
        }
    }
    int mod = 0;
    int shift = 0;
    int alt = 0;
    const char *const name = EMBED_CALL(view_key_read, ViewCtx, .name = args->supplied, .mod_pointer = &mod,
                                        .shift_pointer = &shift, .alt_pointer = &alt);
    const unsigned long long lines = EMBED_CALL(view_lines, ViewCtx, .view_read = args->view);
    const unsigned long long last = (lines != 0ULL) ? lines - 1ULL : 0ULL;
    if (EMBED_CALL(view_find_key, ViewCtx, .view = args->view, .name = name, .mod = mod, .shift = shift, .alt = alt))
    {
        return 1;
    }
    int reserved = 1;
    if (EMBED_CALL(view_command_run, ViewCtx, .view = args->view, .name = name, .reserved = &reserved,
                   .err_msg = args->err_msg) ||
        EMBED_CALL(view_line_key, ViewCtx, .view = args->view, .name = name, .mod = mod, .shift = shift, .alt = alt,
                   .reserved = &reserved, .err_msg = args->err_msg))
    {
        return reserved;
    }
    if (EMBED_CALL(view_move_key, ViewCtx, .view = args->view, .name = name, .mod = mod, .shift = shift))
    {
        return 1;
    }
    if (mod && shift && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "["))
    {
        (void)EMBED_CALL(view_fold, ViewCtx, .view = args->view, .line = args->view->cursor.line, .exact = 0);
    }
    else if (mod && shift && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "]"))
    {
        (void)EMBED_CALL(view_unfolded, ViewCtx, .view = args->view, .line = args->view->cursor.line);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Backspace"))
    {
        return view_backspace(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Delete"))
    {
        return view_delete(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Enter"))
    {
        return view_newline(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Tab"))
    {
        return view_on_tab(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Escape"))
    {
        EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = args->view->cursor, .extend = 0, .saved = 0);
    }
    else if (mod && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "A"))
    {
        args->view->anchor = (CliPosition){0ULL, 0ULL};
        EMBED_CALL(view_move, ViewCtx, .view = args->view,
                   .place = (CliPosition){last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)},
                   .extend = 1, .saved = 0);
    }
    else if (mod && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Z"))
    {
        return shift ? view_redone(args) : view_undone(args);
    }
    else if (mod && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Y"))
    {
        return view_redone(args);
    }
    else if (mod && !shift && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "C"))
    {
        CliPosition from;
        CliPosition to;
        (void)EMBED_CALL(view_copied, ViewCtx, .view = args->view, .from_pointer = &from, .to_pointer = &to);
    }
    else if (mod && !shift && (args->view->others_count != 0u) &&
             EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "X"))
    {
        return EMBED_CALL(view_cut_each, ViewCtx, .view = args->view, .err_msg = args->err_msg);
    }
    else if (mod && !shift && (args->view->others_count != 0u) &&
             EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "V"))
    {
        return EMBED_CALL(view_pasted_each, ViewCtx, .view = args->view, .err_msg = args->err_msg);
    }
    else if (mod && !shift && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "X"))
    {
        CliPosition from;
        CliPosition to;
        if (EMBED_CALL(view_copied, ViewCtx, .view = args->view, .from_pointer = &from, .to_pointer = &to))
        {
            return EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = from, .to = to, .text = "",
                              .length = 0ULL, .type = CLI_VIEW_TYPE_DELETE, .err_msg = args->err_msg);
        }
    }
    else if (mod && !shift && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "V"))
    {
        return EMBED_CALL(view_pasted, ViewCtx, .view = args->view, .err_msg = args->err_msg);
    }
    return 1;
}

// The pointer taken. A press puts the cursor at its cell, a second press takes the word, and a third the line. A drag
// grows the selection. A press in the gutter opens the fold closed on its row's line, or closes the one the text folds
// there
// The place under the row `row` and the cell `column` of the input, where the view wraps its lines. The rows count from
// the top's first row, a row for each part of a line. A press past a row's end that its line goes on past is at the
// row's last unit
EMBED_INLINE CliPosition view_point_wrapped(const ViewCtx *args)
{
    CliView *const view = args->view;
    ViewWrapRow wrapped[CLI_VIEW_WRAP_ROWS];
    unsigned long long line = view->top;
    unsigned long long row = args->input->row;
    unsigned int count = EMBED_CALL(view_wrap, ViewCtx, .view = view, .line = line, .wrap_out = wrapped);
    while (row >= count)
    {
        const unsigned long long next = EMBED_CALL(view_down, ViewCtx, .view_read = view, .line = line, .count = 1ULL);
        if (next <= line)
        {
            row = count - 1u;
            break;
        }
        row -= count;
        line = next;
        count = EMBED_CALL(view_wrap, ViewCtx, .view = view, .line = line, .wrap_out = wrapped);
    }
    // the row is below the count of the line's rows here
    const ViewWrapRow *const one = &wrapped[row];
    unsigned long long col = EMBED_CALL(view_col_at, ViewCtx, .view = view, .line = line, .cell = args->input->column);
    col = (col < one->from) ? one->from : col;
    if ((row + 1ULL < count) && (col >= one->to))
    {
        col = (one->to > one->from) ? one->to - 1ULL : one->from;
    }
    return (CliPosition){line, col};
}

EMBED_INLINE void view_point(const ViewCtx *args)
{
    const unsigned long long down =
        EMBED_CALL(view_down, ViewCtx, .view_read = args->view, .line = args->view->top, .count = args->input->row);
    const CliPosition place = EMBED_CALL(view_wrapping, ViewCtx, .view_read = args->view)
                                  ? EMBED_CALL(view_point_wrapped, ViewCtx, .view = args->view, .input = args->input)
                                  : (CliPosition){down, EMBED_CALL(view_col_at, ViewCtx, .view = args->view,
                                                                   .line = down, .cell = args->input->column)};
    const unsigned long long line = place.line;
    if (args->input->pointer == CLI_VIEW_POINTER_UP)
    {
        return;
    }
    if (args->input->gutter)
    {
        if ((args->input->pointer == CLI_VIEW_POINTER_DOWN) &&
            !EMBED_CALL(view_unfolded, ViewCtx, .view = args->view, .line = line))
        {
            (void)EMBED_CALL(view_fold, ViewCtx, .view = args->view, .line = line, .exact = 1);
        }
        return;
    }
    if (args->input->pointer == CLI_VIEW_POINTER_MOVED)
    {
        EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = place, .extend = 1, .saved = 0);
        return;
    }
    if (args->input->alt)
    {
        (void)EMBED_CALL(view_cursor_pointed, ViewCtx, .view = args->view, .place = place);
        return;
    }
    if (args->input->clicks >= 3u)
    {
        const unsigned long long below =
            EMBED_CALL(view_down, ViewCtx, .view_read = args->view, .line = line, .count = 1ULL);
        args->view->anchor = (CliPosition){line, 0ULL};
        EMBED_CALL(view_move, ViewCtx, .view = args->view,
                   .place = (below > line) ? (CliPosition){below, 0ULL}
                                           : (CliPosition){line, EMBED_CALL(view_length, ViewCtx, .view = args->view,
                                                                            .line = line)},
                   .extend = 1, .saved = 0);
        return;
    }
    if (args->input->clicks == 2u)
    {
        const CliPosition start =
            EMBED_CALL(view_word_leave, ViewCtx, .view = args->view,
                       .place = EMBED_CALL(view_word_right, ViewCtx, .view = args->view, .place = place));
        args->view->anchor = (start.line == line) ? start : place;
        EMBED_CALL(view_move, ViewCtx, .view = args->view,
                   .place = EMBED_CALL(view_word_right, ViewCtx, .view = args->view, .place = args->view->anchor),
                   .extend = 1, .saved = 0);
        return;
    }
    EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = place, .extend = args->input->shift, .saved = 0);
    // a press past the line's end puts the cursor in the cells past it, where it may go past the ends
    EMBED_CALL(view_past_set, ViewCtx, .view = args->view, .cell = args->input->column);
    if (args->view->past != 0ULL)
    {
        args->view->goal = args->input->column;
        args->view->goal_saved = 1;
    }
}

// Text the input gives, taken. It goes into find's query where find has the focus, a byte a unit at max. Else it goes
// into the text at the cursor. One character goes as a character typed, and a space or more as an edit of its own type.
// Returns 1, or 0 with why given where the edit fails
EMBED_INLINE int view_input_text(const ViewCtx *args)
{
    CliView *const view = args->view;
    const CliViewInput *const input = args->input;
    // Vim's keys get the first ask, while find's bar does not have the keys. Vim reaches the table under this key, and
    // the copy goes back to the table before it and reads again after it
    if (!(view->find_open && view->find_focus))
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_views,
                                .offset = (unsigned long long)view->place * sizeof(CliView),
                                .src = view,
                                .bytes = sizeof(CliView)});
        const int taken = EMBED_CALL(cli_vim_view.text, CliVimCfg, .key = view->key, .text = input->text,
                                     .length = input->length, .err_msg = args->err_msg);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_views,
                                .offset = (unsigned long long)view->place * sizeof(CliView),
                                .dst = view,
                                .bytes = sizeof(CliView)});
        view->place = view->place;
        if (taken)
        {
            return 1;
        }
    }
    const int one = (input->length != 0ULL) && (EMBED_CALL(cli_text_size_byte.characters, CliTextSizeByteCfg,
                                                           .text = input->text, .size = input->length) == 1ULL);
    const int blank =
        (input->length != 0ULL) && ((input->text[0] == ' ') || (input->text[0] == '\t') || (input->text[0] == '\n'));
    unsigned int type = CLI_VIEW_TYPE_NONE;
    if (one)
    {
        type = blank ? CLI_VIEW_TYPE_SPACE : CLI_VIEW_TYPE_TYPE;
    }
    unsigned long long consumed = 0ULL;
    const unsigned int character = one ? EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = input->text,
                                                    .size = input->length, .at = 0ULL, .length = &consumed)
                                       : 0u;
    if (view->find_open && view->find_focus)
    {
        unsigned short *const units =
            g_platform_guard->temporary_buf_alloc((input->length + 1ULL) * sizeof(*units), g_cli_views_owner);
        if (units != NULL)
        {
            EMBED_CALL(view_query_append, ViewCtx, .view = view, .units_read = units,
                       .count = EMBED_CALL(view_units_get, ViewCtx, .text = input->text, .size = input->length,
                                           .units = units, .capacity = input->length + 1ULL));
            g_platform_guard->buf_release(units, g_cli_views_owner);
        }
        return 1;
    }
    // A cursor past its line's end fills the cells up to it with spaces first, and the text goes after them. The spaces
    // join the typing's step. A line break goes from the line's end with no spaces
    if ((view->past != 0ULL) && (input->length != 0ULL) && (input->text[0] != '\n'))
    {
        char spaces[CLI_VIEW_PAST_MAX];
        const unsigned long long count = view->past;
        memor.set(&(MemoriaCfg){.dst = spaces, .val = ' ', .bytes = count});
        if (!EMBED_CALL(view_edit, ViewCtx, .view = view, .from = view->cursor, .to = view->cursor, .text = spaces,
                        .length = count, .type = CLI_VIEW_TYPE_TYPE, .err_msg = args->err_msg))
        {
            return 0;
        }
    }
    view->past = 0ULL;
    if (one && !blank && (character < 0x10000u))
    {
        return EMBED_CALL(view_character_type, ViewCtx, .view = view, .text = input->text, .length = input->length,
                          .character = character, .type = type, .err_msg = args->err_msg);
    }
    return EMBED_CALL(view_type, ViewCtx, .view = view, .text = input->text, .length = input->length, .type = type,
                      .err_msg = args->err_msg);
}

// The view's top put at the line `line`, no further down than the text's last line. A line a closed fold hides goes
// past the fold the way the view scrolls
EMBED_INLINE void view_top_put(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned long long lines = EMBED_CALL(view_lines, ViewCtx, .view_read = view);
    const unsigned long long last = (lines != 0ULL) ? lines - 1ULL : 0ULL;
    const unsigned long long top = (args->line > last) ? last : args->line;
    view->top = (top > view->top) ? EMBED_CALL(view_displayed_down, ViewCtx, .view_read = view, .line = top)
                                  : EMBED_CALL(view_displayed_up, ViewCtx, .view_read = view, .line = top);
}

// A key that moves the cursor among the cells past its line's end. The view takes it where the cursor may go past the
// ends and no selection is. Right at the line's end goes a cell past it. Left or Backspace past the end comes a cell
// back. The goal of a move up or down is the cell that the cursor stands at. Returns 1 where the key moved the cursor,
// else 0
EMBED_INLINE int view_past_key(const ViewCtx *args)
{
    CliView *const view = args->view;
    if (!g_view_past_ends || view->paged || (view->find_open && view->find_focus) ||
        EMBED_CALL(view_select, ViewCtx, .view_read = view))
    {
        return 0;
    }
    const int right = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Right");
    const int back = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Left") ||
                     EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Backspace");
    const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = view, .line = view->cursor.line);
    if (right && (view->cursor.col == length) && (view->past < CLI_VIEW_PAST_MAX))
    {
        view->past += 1ULL;
    }
    else if (back && (view->past != 0ULL))
    {
        view->past -= 1ULL;
    }
    else
    {
        return 0;
    }
    view->goal =
        EMBED_CALL(view_cell_get, ViewCtx, .view = view, .line = view->cursor.line, .col = length) + view->past;
    view->goal_saved = 1;
    return 1;
}

// The key or the text of the input `input` taken at the view's cursor, as one cursor of a view that holds more
static int view_input_one(const ViewCtx *args)
{
    if (args->input->type == CLI_VIEW_TEXT)
    {
        return EMBED_CALL(view_input_text, ViewCtx, .view = args->view, .input = args->input, .err_msg = args->err_msg);
    }
    return EMBED_CALL(view_on_key, ViewCtx, .view = args->view, .supplied = args->input->name,
                      .err_msg = args->err_msg);
}

// How a key with Mod or Alt that edits whole lines runs at the cursors, as the CLI_VIEW_RUNS bits say, or 0 where it
// runs once. Alt with Up or Down moves or copies lines, and from the last cursor where it goes down. With Mod, L
// selects a line and Shift and a backslash jumps to a bracket, at each cursor. J joins, a slash comments, Shift and K
// deletes, a bracket indents, and Enter puts a line, once on each line
EMBED_INLINE unsigned int view_line_key_runs(const ViewCtx *args)
{
    const char *const name = args->name;
    const int vertical = EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Up") ||
                         EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Down");
    if (args->alt && !args->mod && vertical)
    {
        return VIEW_RUNS_LINE_EDIT |
               (EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Down") ? CLI_VIEW_RUNS_BELOW : 0u);
    }
    if (!args->mod || args->alt)
    {
        return 0u;
    }
    if ((!args->shift && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "L")) ||
        (args->shift && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "\\")))
    {
        return CLI_VIEW_RUNS_EACH;
    }
    const int lined = (!args->shift && (EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "J") ||
                                        EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "/") ||
                                        EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "]") ||
                                        EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "["))) ||
                      (args->shift && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "K")) ||
                      EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Enter");
    return lined ? VIEW_RUNS_LINE_EDIT : 0u;
}

// How the input `input` runs at the cursors of the view where it holds more than one, as VS Code runs it: the
// CLI_VIEW_RUNS bits, or 0 where it runs once. Text typed, a key that moves a cursor or edits at it, and a command of
// s_view_commands that edits at a cursor run at each. Find's bar takes its keys at the view's own cursor alone
EMBED_INLINE unsigned int view_input_each(const ViewCtx *args)
{
    if (args->view_read->find_open && args->view_read->find_focus)
    {
        return 0u;
    }
    if (args->input->type == CLI_VIEW_TEXT)
    {
        return CLI_VIEW_RUNS_EACH;
    }
    if (args->input->type != CLI_VIEW_KEY)
    {
        return 0u;
    }
    const unsigned int command = view_command_at(args->input->name);
    if (command < VIEW_COMMANDS)
    {
        return s_view_command_runs[command];
    }
    int mod = 0;
    int shift = 0;
    int alt = 0;
    const char *const name = EMBED_CALL(view_key_read, ViewCtx, .name = args->input->name, .mod_pointer = &mod,
                                        .shift_pointer = &shift, .alt_pointer = &alt);
    const unsigned int line_runs =
        EMBED_CALL(view_line_key_runs, ViewCtx, .name = name, .mod = mod, .shift = shift, .alt = alt);
    if (line_runs != 0u)
    {
        return line_runs;
    }
    const int across = EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Left") ||
                       EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Right") ||
                       EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Home") ||
                       EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "End") ||
                       EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Backspace") ||
                       EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Delete");
    const int down = EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Up") ||
                     EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Down") ||
                     EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "PageUp") ||
                     EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "PageDown");
    const int line = EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Enter") ||
                     EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Tab");
    const int outdent = shift && !mod && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Tab");
    if (!alt && outdent)
    {
        return VIEW_RUNS_LINE_EDIT;
    }
    return (!alt && (across || (down && !mod) || (line && !mod && !shift))) ? CLI_VIEW_RUNS_EACH : 0u;
}

// The input taken by the view `view`, a copy of the record, which the caller writes back. Returns 1 where the view
// keeps the input for itself, 0 where it does not or an edit failed with why into `err_msg`
int view_input_taken(const ViewCtx *args)
{
    CliView *const view = args->view;
    int reserved = 1;
    EMBED_CALL(view_folds_refresh, ViewCtx, .view = view);
    // A press in the text without Alt, or a place put, leaves the view's own cursor alone. Escape lets the cursors
    // beside it go, and does no more. Text and the keys of one cursor run at each cursor
    const int pressed = (args->input->type == CLI_VIEW_POINTER) && (args->input->pointer == CLI_VIEW_POINTER_DOWN) &&
                        !args->input->gutter && !args->input->alt;
    if (pressed || (args->input->type == CLI_VIEW_POSITION))
    {
        EMBED_CALL(view_cursors_none, ViewCtx, .view = view);
    }
    // A key designated for one cursor runs at that cursor alone, in the way that it runs at each
    const int several = view->others_count != 0u;
    const int designated = (args->input->type == CLI_VIEW_KEY) && (args->input->designated != 0u);
    const unsigned int runs =
        (several || designated) ? EMBED_CALL(view_input_each, ViewCtx, .view_read = view, .input = args->input) : 0u;
    const int each = runs != 0u;
    switch (args->input->type)
    {
    case CLI_VIEW_KEY: {
        if (several && !designated && !(view->find_open && view->find_focus) &&
            EMBED_CALL(view_by_name, ViewCtx, .name = args->input->name, .required = "Escape"))
        {
            EMBED_CALL(view_cursors_none, ViewCtx, .view = view);
            break;
        }
        if (designated && (!each || (args->input->designated > view->others_count + 1u)))
        {
            reserved = 0;
            break;
        }
        if (each)
        {
            reserved = EMBED_CALL(view_cursors_each, ViewCtx, .view = view, .input = args->input, .run = view_input_one,
                                  .runs = runs, .designated = args->input->designated, .err_msg = args->err_msg);
            break;
        }
        if (EMBED_CALL(view_past_key, ViewCtx, .view = view, .name = args->input->name))
        {
            break;
        }
        reserved =
            EMBED_CALL(view_on_key, ViewCtx, .view = view, .supplied = args->input->name, .err_msg = args->err_msg);
        break;
    }
    case CLI_VIEW_TEXT: {
        reserved =
            each ? EMBED_CALL(view_cursors_each, ViewCtx, .view = view, .input = args->input, .run = view_input_one,
                              .err_msg = args->err_msg)
                 : EMBED_CALL(view_input_text, ViewCtx, .view = view, .input = args->input, .err_msg = args->err_msg);
        break;
    }
    case CLI_VIEW_POINTER: {
        EMBED_CALL(view_point, ViewCtx, .view = view, .input = args->input);
        break;
    }
    case CLI_VIEW_CURSOR: {
        // the cursor's number is far inside what an unsigned int counts where it is a cursor's at all
        reserved = (args->input->row <= (unsigned long long)CLI_VIEW_CURSORS) &&
                   EMBED_CALL(view_cursor_placed, ViewCtx, .view = view, .at_u32 = (unsigned int)args->input->row,
                              .anchor = args->input->from, .cursor = args->input->to);
        break;
    }
    case CLI_VIEW_SCROLL: {
        EMBED_CALL(view_top_put, ViewCtx, .view = view, .line = args->input->top);
        break;
    }
    case CLI_VIEW_SLIDE: {
        // The first cell column goes no further than the widest line's last columns fill the view. A view that wraps
        // its lines does not slide
        const unsigned long long max =
            ((view->widest > view->columns) && !EMBED_CALL(view_wrapping, ViewCtx, .view_read = view))
                ? view->widest - view->columns
                : 0ULL;
        view->left = (args->input->column < max) ? args->input->column : max;
        break;
    }
    case CLI_VIEW_WHEEL: {
        // A wheel's rows are far inside what a long long represents. Up past the first line, the top stays at it. Down
        // past the line that bounds it, the top stays at that line
        const long long rows = args->input->wheel_rows;
        const unsigned long long up = (rows < 0LL) ? (unsigned long long)(-rows) : 0ULL;
        const unsigned long long down = (rows > 0LL) ? (unsigned long long)rows : 0ULL;
        const unsigned long long line = (view->top > up) ? (view->top - up + down) : down;
        EMBED_CALL(view_top_put, ViewCtx, .view = view, .line = (line < args->input->top) ? line : args->input->top);
        break;
    }
    case CLI_VIEW_SIZE: {
        // A size changed keeps the top line where it is, and the view does not go to the cursor. Thus a part that comes
        // on display or goes away beside the editor leaves the text under the pointer
        view->rows = args->input->rows;
        view->columns = args->input->columns;
        view->top = EMBED_CALL(view_displayed_up, ViewCtx, .view_read = view, .line = view->top);
        break;
    }
    case CLI_VIEW_COMPLETE: {
        // the completion's text written over the units before the cursor it replaces, no more than are before it
        const unsigned long long back =
            (args->input->column < view->cursor.col) ? args->input->column : view->cursor.col;
        const CliPosition from = {view->cursor.line, view->cursor.col - back};
        reserved =
            EMBED_CALL(view_edit, ViewCtx, .view = view, .from = from, .to = view->cursor, .text = args->input->text,
                       .length = args->input->length, .type = CLI_VIEW_TYPE_NONE, .err_msg = args->err_msg);
        break;
    }
    case CLI_VIEW_REPLACE: {
        // the text written over the span as one step of its own, as a rename writes a name
        reserved = EMBED_CALL(view_edit, ViewCtx, .view = view, .from = args->input->from, .to = args->input->to,
                              .text = args->input->text, .length = args->input->length, .type = CLI_VIEW_TYPE_NONE,
                              .err_msg = args->err_msg);
        break;
    }
    case CLI_VIEW_COLUMN: {
        // the column's width set, 0 to give it back to its fields; the view takes the set widths cell once, every
        // width 0
        unsigned long long width = (unsigned long long)args->input->columns;
        const int taken = view->column_set != NULL;
        if ((view->table != 0u) && (args->input->column < CLI_VIEW_TABLE_COLUMNS) &&
            view_cell_taken(&view->column_set, (unsigned long long)CLI_VIEW_TABLE_COLUMNS * sizeof(width)))
        {
            const unsigned long long none = 0ULL;
            for (unsigned int at = 0u; !taken && (at < CLI_VIEW_TABLE_COLUMNS); at += 1u)
            {
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = view->column_set, .offset = at * sizeof(none), .src = &none, .bytes = sizeof(none)});
            }
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = view->column_set,
                                                                          .offset = args->input->column * sizeof(width),
                                                                          .src = &width,
                                                                          .bytes = sizeof(width)});
        }
        break;
    }
    case CLI_VIEW_POSITION: {
        // The cursor put at the line `row` and the unit `column`, each cut to the text, and the top goes with it. A
        // place with `shift` keeps the anchor where it is, and the selection runs from it to the cursor
        const unsigned long long lines = EMBED_CALL(view_lines, ViewCtx, .view_read = view);
        const unsigned long long last = (lines > 0ULL) ? lines - 1ULL : 0ULL;
        const unsigned long long line = (args->input->row < lines) ? args->input->row : last;
        const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = view, .line = line);
        EMBED_CALL(view_move, ViewCtx, .view = view,
                   .place = (CliPosition){line, (args->input->column < length) ? args->input->column : length},
                   .extend = args->input->shift, .saved = 0);
        break;
    }
    default: {
        break;
    }
    }
    // A cursor past its line's end keeps its goal saved. A move or an edit lets the goal go, and the cursor comes back
    // into the text with it
    if (!view->goal_saved)
    {
        view->past = 0ULL;
    }
    // the view's own cursor, moved at it alone, made one with the cursors beside it that it now overlaps
    if (several && !each)
    {
        EMBED_CALL(view_cursors_merged, ViewCtx, .view = view);
    }
    // a paged text's pages learn where the view is, and cache the lines about it
    if (view->paged)
    {
        const unsigned long long rows = (view->rows != 0u) ? view->rows : 1ULL;
        const CliPagesView positioned_view = {view->top,        rows, view->columns, 0ULL, 0ULL, view->top,
                                              view->top + rows, 0ULL, 0ULL};
        CliPagesPositioned positioned;
        (void)EMBED_CALL(cli_pages_view.view, CliPagesViewCfg, .key = view->key, .view = &positioned_view,
                         .positioned = &positioned);
    }
    return reserved;
}
