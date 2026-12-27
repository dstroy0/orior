// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_sort.c: the calls of view_sort.h, with the steps that only they take
#include "view_sort.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/edits.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/regexp/regexp.h"
#include "../../../../includes/text/text.h"
#include "../preview/preview.h"
#include "../remote/remote_views.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "document_internal.h"
#include "editorconfig.h"
#include "embed_types.h"
#include "pages.h"
#include "view_edits.h"
#include "view_types.h"
#include "view_units.h"
#include "vim.h"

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

EMBED_INLINE int view_numbers_compared(const ViewCtx *args);
EMBED_INLINE int view_case_compared(const ViewCtx *args);
EMBED_INLINE void view_lines_merge_pass(const ViewCtx *args);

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
        .src = args->text, .cap = (embed_word)shorter, .other = args->supplied, .other_cap = (embed_word)shorter});
    if (differs < shorter)
    {
        return ((unsigned char)args->text[differs] > (unsigned char)args->supplied[differs]) ? -1 : 1;
    }
    return 0;
}

// Two lines as the numeric collator orders them: by rank, and a run of digits by the number it writes. Where those are
// level, a small character comes before its capital. Returns below 0, 0 or above 0
int view_lines_collated(const CompareCfg *args)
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
int view_lines_bytes(const CompareCfg *args)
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
                const int compared = EMBED_CALL(args->compare, CompareCfg, .one = args->text + args->start[one],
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
void view_lines_merge(const ViewCtx *args)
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
        memor.cpy(&(MemoriaCfg){.dst = args->order,
                                .src = from,
                                .bytes = (unsigned long long)args->count_u32 * EMBED_SIZEOF(*args->order)});
    }
}
