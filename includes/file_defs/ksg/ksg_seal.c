// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ksg_seal.c: the seal of a file, made as the write of its bytes goes, as ksg.h lays it out. Each line is a leaf that
// passes on as it ends, and the leaves join two by two as they come. At max KSG_DEPTH nodes wait. The root goes over
// the size, the max bytes of a leaf and the top node
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "ksg.h"
#include "memoria_operor/memoria_operor.h"

#include "../../codecs/obsignatio/obsignatio_internal.h"

// `size` bytes signed with `key`, as obsignatio's keyed signum on the host, into `out`: 1
static int ksg_signed(const unsigned char *key, const void *bytes, unsigned long long size, unsigned char *out)
{
    obsignatio_host_digest(key, OBSIGNATIO_MODE_KEYED, (const unsigned char *)bytes, size, out, KSG_SIGNUM_BYTES);
    return 1;
}

// two nodes joined, the left's bytes then the right's signed with the node key, into `out`
static int ksg_joined(const KsgSeal *seal, const unsigned char *left, const unsigned char *right, unsigned char *out)
{
    unsigned char both[2u * KSG_SIGNUM_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = both, .src = left, .bytes = KSG_SIGNUM_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = both + KSG_SIGNUM_BYTES, .src = right, .bytes = KSG_SIGNUM_BYTES);
    return ksg_signed(seal->node_key, both, EMBED_SIZEOF(both), out);
}

// the line carried sealed as a leaf, passed on and joined with those before it, the line emptied: 1, or 0 where it
// could not be
static int ksg_line_sealed(KsgSeal *seal)
{
    unsigned char node[KSG_SIGNUM_BYTES];
    if (!seal->whole || !ksg_signed(seal->row_key, seal->line, seal->carried, node) ||
        !seal->leaf(seal->context, node, seal->lines))
    {
        seal->whole = 0;
        return 0;
    }
    seal->carried = 0u;
    seal->leaves += 1ULL;
    for (unsigned long long count = seal->leaves; (count & 1ULL) == 0ULL; count >>= 1u)
    {
        seal->depth -= 1u;
        if (!ksg_joined(seal, seal->waiting[seal->depth], node, node))
        {
            seal->whole = 0;
            return 0;
        }
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = seal->waiting[seal->depth], .src = node, .bytes = KSG_SIGNUM_BYTES);
    seal->depth += 1u;
    return 1;
}

int ksg_seal_begun(KsgSeal *seal, KsgLeaf leaf, void *context)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = seal, .bytes = EMBED_SIZEOF(*seal), .val = 0);
    seal->leaf = leaf;
    seal->context = context;
    seal->whole = obsignatio_host_level_key(OBSIGNATIO_LEVEL_ROW, seal->row_key) &&
                  obsignatio_host_level_key(OBSIGNATIO_LEVEL_MEMBERS, seal->node_key) &&
                  obsignatio_host_level_key(OBSIGNATIO_LEVEL_FILE, seal->file_key);
    return seal->whole;
}

int ksg_seal_bytes(KsgSeal *seal, const void *bytes, unsigned long long size)
{
    const unsigned char *const from = (const unsigned char *)bytes;
    for (unsigned long long at = 0ULL; seal->whole && (at < size); at += 1ULL)
    {
        seal->line[seal->carried] = from[at];
        seal->carried += 1u;
        const int line_ended = (from[at] == '\n');
        if (line_ended || (seal->carried == KSG_LINE_MAX))
        {
            (void)ksg_line_sealed(seal);
            seal->lines += line_ended ? 1ULL : 0ULL;
        }
    }
    seal->size += size;
    return seal->whole;
}

int ksg_seal_ended(KsgSeal *seal, unsigned char *root, unsigned char *trailer)
{
    // the bytes after the last line feed are a last line, and a file of no bytes is one line of none
    if (((seal->carried > 0u) || (seal->leaves == 0ULL)) && !ksg_line_sealed(seal))
    {
        return 0;
    }
    unsigned char top[KSG_SIGNUM_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = top, .src = seal->waiting[seal->depth - 1u], .bytes = KSG_SIGNUM_BYTES);
    for (unsigned int at = seal->depth - 1u; at > 0u; at -= 1u)
    {
        if (!ksg_joined(seal, seal->waiting[at - 1u], top, top))
        {
            return 0;
        }
    }
    unsigned char rooted[16u + KSG_SIGNUM_BYTES];
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = rooted, .val = seal->size, .width = MMGR_ENDIAN_64);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = rooted + 8u, .val = KSG_LINE_MAX, .width = MMGR_ENDIAN_64);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = rooted + 16u, .src = top, .bytes = KSG_SIGNUM_BYTES);
    if (!ksg_signed(seal->file_key, rooted, EMBED_SIZEOF(rooted), root))
    {
        return 0;
    }
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = trailer, .val = seal->size, .width = MMGR_ENDIAN_64);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = trailer + 8u, .val = KSG_LINE_MAX, .width = MMGR_ENDIAN_64);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = trailer + 16u, .val = seal->leaves,
                     .width = MMGR_ENDIAN_64);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = trailer + 24u, .src = root, .bytes = KSG_SIGNUM_BYTES);
    return 1;
}

int ksg_type_sealed(const char *path)
{
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '.');
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    const char *const back =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\\');
    if ((dot == EMBED_NULL) || ((slash != EMBED_NULL) && (slash > dot)) || ((back != EMBED_NULL) && (back > dot)))
    {
        return 0;
    }
    if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = dot, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".g",
                    .ci = EMBED_FALSE)) ||
        (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = dot, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = ".gsm",
                    .ci = EMBED_FALSE)))
    {
        return 1;
    }
    static const char *const s_own[] = {".ksg", ".ksa", ".ksk", ".kpk"};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_own) / EMBED_SIZEOF(s_own[0])); at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = dot, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = s_own[at],
                       .ci = EMBED_FALSE))
        {
            return 0;
        }
    }
    const embed_word characters =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = dot + 1, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    // every byte of the extension a lower case letter
    const embed_word lower = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = dot + 1, .cap = characters,
                                        .other = "abcdefghijklmnopqrstuvwxyz");
    return (dot[1] == 'k') && (characters >= 3u) && (characters <= 6u) && (lower == characters);
}

void ksg_head(unsigned char *head)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = head, .src = KREP_MAGIC, .bytes = 8u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = head + 8u, .src = KSG_TYPE, .bytes = 4u);
    // the version is one 32-bit limb, low byte first
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = head + 12u, .val = KREP_VERSION, .width = MMGR_ENDIAN_32);
}
