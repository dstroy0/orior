// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_replace.c: Find and replace over the names of the nodes, or over the paths of the images. The engine lists
// the nodes and judges the new names (edit_tree_find.c, edit_tree_rename.c), and the finds go through regexp.h
//
// A replace with Regular expression takes the group `n` of the match for `$n`, and `\\` before a character takes the
// character itself. With an empty Find, `Unused` and `Missing images` match each node that they leave
#include "skeleton_replace.h"

#include "../../../includes/platform/platform.h"
#include "../../../includes/text/regexp/regexp.h"
#include "../../../includes/text/text.h"
#include "skeleton_sorted.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

int r2d_skeleton_replace_on(const unsigned long long *off, unsigned int match)
{
    return ((off[match / 64u] >> (match % 64u)) & 1ULL) == 0ULL;
}

// 1 where the option `at` of the read is on
static int replace_option(const R2dSkeletonReplaceRead *read, unsigned int at)
{
    return ((read->settings->options >> at) & 1u) != 0u;
}

// The names of a find. The cell holds the pattern first, then the name of each match and its new name. The rename then
// takes the nodes, their new names and the answers of the judge, one for each match that changes
typedef struct
{
    Regexp regexp;
    unsigned int *asked;
    const char **names;
    unsigned int *place;
    unsigned char *fits;
    char (*made)[REDDO2D_CHAIN_BYTES];
    unsigned int changes;
} ReplaceNames;

// the replacement of the match of the groups `groups` in the name `name` onto `out`
static void replace_with_put(const R2dSkeletonReplaceRead *read, const char *name, const unsigned int *bytes,
                             const RegexpSpan *groups, unsigned int count, VerbaLinea *out)
{
    const char *const with = read->settings->with;
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = with, .cap = R2D_SKELETON_FIELD_LONG);
    if (!replace_option(read, R2D_SKELETON_REPLACE_REGEX))
    {
        mmgr_line_put_n(out, with, length);
        return;
    }
    size_t at = 0u;
    while (at < length)
    {
        const size_t run =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = with + at, .cap = length - at, .other = "$\\");
        mmgr_line_put_n(out, with + at, run);
        at += run;
        if (at >= length)
        {
            continue;
        }
        const char next = ((at + 1u) < length) ? with[at + 1u] : '\0';
        const int digit = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (uint8_t)next});
        if ((with[at] == '$') && digit)
        {
            // a digit less the digit 0 is from 0 to 9
            const unsigned int group = (unsigned int)(next - '0');
            if ((group <= count) && groups[group].set)
            {
                mmgr_line_put_n(out, name + bytes[groups[group].from],
                                bytes[groups[group].to] - bytes[groups[group].from]);
            }
            at += 2u;
        }
        else if ((with[at] == '\\') && (next != '\0'))
        {
            mmgr_line_ch(out, next);
            at += 2u;
        }
        else
        {
            mmgr_line_ch(out, with[at]);
            at += 1u;
        }
    }
}

// The bytes of the folders before the own name of the node `node`, whose whole name is `name`. 0 with `Show folders`
// on, and for a node that stands in no folder
static size_t replace_folders(const R2dSkeletonReplaceRead *read, unsigned int node, const char *name)
{
    const unsigned int kind = REDDO2D_SKELETON_KIND(node);
    const int foldered = (kind == REDDO2D_SKELETON_SLOT) || (kind == REDDO2D_SKELETON_CONSTRAINT) ||
                         (kind == REDDO2D_SKELETON_EVENT) || (kind == REDDO2D_SKELETON_SKIN) ||
                         (kind == REDDO2D_SKELETON_ANIMATION);
    const char *const slash =
        (foldered && !replace_option(read, R2D_SKELETON_REPLACE_FOLDERS))
            ? EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES, .byte = '/')
            : NULL;
    // the slash stands in the name, at or after its first byte
    return (slash != NULL) ? ((size_t)(slash - name) + 1u) : 0u;
}

// The name `whole` with each match of the pattern after its first `folders` bytes replaced into `made`. `made` is empty
// for a name that is too long, and for folders with no name after them. The answer is the count of the matches
static unsigned int replace_name_made(const R2dSkeletonReplaceRead *read, const Regexp *regexp, const char *whole,
                                      size_t folders, char *made)
{
    const char *const name = whole + folders;
    unsigned int characters[REDDO2D_CHAIN_BYTES];
    // the byte that each character starts at, and the end of the name after the last one
    unsigned int bytes[REDDO2D_CHAIN_BYTES + 1u];
    const size_t size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES - folders);
    const unsigned long long count = EMBED_CALL(regexp_text.characters, RegexpTextCfg, .text = name, .size = size,
                                                .characters = characters, .capacity_u64 = REDDO2D_CHAIN_BYTES);
    bytes[0] = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int one = characters[at];
        bytes[at + 1u] = bytes[at] + 1u + (unsigned int)(one >= 0x80u) + (unsigned int)(one >= 0x800u) +
                         (unsigned int)(one >= 0x10000u);
    }
    made[0] = '\0';
    // a name that is not UTF-8 has no match, as its characters give no byte
    if (bytes[count] != size)
    {
        return 0u;
    }
    VerbaLinea line = mmgr_line_over(made, REDDO2D_CHAIN_BYTES);
    mmgr_line_put_n(&line, whole, folders);
    unsigned int found = 0u;
    unsigned long long kept = 0ULL;
    const int once = replace_option(read, R2D_SKELETON_REPLACE_FIRST);
    for (unsigned long long at = 0ULL; at <= count;)
    {
        RegexpSpan groups[REGEXP_GROUPS + 1u] = {0};
        const int matched = !(once && (found != 0u)) &&
                            EMBED_CALL(regexp_text_u_32s.match_into, RegexpTextU32sCfg, .regexp = regexp,
                                       .text_u32s = characters, .length = count, .at = at, .groups = groups);
        if (!matched)
        {
            at += 1ULL;
            continue;
        }
        mmgr_line_put_n(&line, name + bytes[kept], bytes[at] - bytes[kept]);
        replace_with_put(read, name, bytes, groups, regexp->groups, &line);
        found += 1u;
        kept = groups[0].to;
        // a match of no character goes on after the next one
        at = (kept > at) ? kept : (at + 1ULL);
    }
    mmgr_line_put_n(&line, name + bytes[kept], size - bytes[kept]);
    if (mmgr_line_finish(&line) <= folders)
    {
        made[0] = '\0';
    }
    return found;
}

// the text of Find read as a pattern into the work state `work_state`. 1, or 0 where it does not read
static int replace_pattern_read(const R2dSkeletonReplaceRead *read, RegexpWorkState *work_state, Regexp *regexp)
{
    char source[(2u * R2D_SKELETON_FIELD_LONG) + 1u];
    VerbaLinea line = mmgr_line_over(source, sizeof(source));
    if (replace_option(read, R2D_SKELETON_REPLACE_REGEX))
    {
        mmgr_line_put(&line, read->settings->find);
    }
    else
    {
        EMBED_CALL(text_size_set.append_mark, TextSizeSetCfg, .out = &line, .text = read->settings->find,
                   .set = ".*+?^${}()|[]\\", .mark = '\\');
    }
    (void)mmgr_line_finish(&line);
    char reason[R2D_SKELETON_FIELD_LONG];
    VerbaLinea refusal = mmgr_line_over(reason, sizeof(reason));
    EMBED_CALL(regexp_capacity.capacity, RegexpWorkStateCfg, .regexp_out = regexp, .work_state = work_state);
    return EMBED_CALL(regexp_source.read, RegexpSourceCfg, .regexp_out = regexp, .source = source,
                      .flags = replace_option(read, R2D_SKELETON_REPLACE_CASE) ? "" : "i", .err_msg = &refusal);
}

// 1 where the scope and `Missing images` leave the node `node`
static int replace_scoped(const R2dSkeletonReplaceRead *read, unsigned int node)
{
    const unsigned int index = REDDO2D_SKELETON_INDEX(node);
    const unsigned int kind = REDDO2D_SKELETON_KIND(node);
    // the selection holds an attachment, and not its path
    const unsigned int own =
        (kind == REDDO2D_NODE_PATH) ? REDDO2D_SKELETON_PLACE(REDDO2D_NODE_ATTACHMENT, index) : node;
    const int selected = (read->settings->scope != R2D_SKELETON_REPLACE_SELECTION) ||
                         EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = read->nodes,
                                    .count = read->count, .bytes = sizeof(unsigned int), .name = own);
    const int imaged = (kind == REDDO2D_NODE_ATTACHMENT) || (kind == REDDO2D_NODE_PATH);
    const int missing = !replace_option(read, R2D_SKELETON_REPLACE_MISSING) ||
                        (imaged && (((read->missing[index / 64u] >> (index % 64u)) & 1ULL) != 0ULL));
    return selected && missing;
}

// The nodes of the pane listed again, and those with a match kept, with their new names at `names`
static void replace_matched(const Reddo2dSkeleton *skeleton, const R2dSkeletonReplaceRead *read, unsigned int listed,
                            ReplaceNames *names)
{
    // with no text to find, an option that leaves some nodes matches each of them
    const int empty = read->settings->find[0] == '\0';
    const int leaves =
        replace_option(read, R2D_SKELETON_REPLACE_UNUSED) || replace_option(read, R2D_SKELETON_REPLACE_MISSING);
    read->matches->count = 0u;
    for (unsigned int at = 0u; at < listed; at += 1u)
    {
        const unsigned int node = read->matches->node[at];
        const char *const name = replace_scoped(read, node)
                                     ? EMBED_CALL(reddo2d_edit_tree.named, Reddo2dEditTreeCfg,
                                                  .skeleton_read = skeleton, .nodes_read = &node, .nodes = 1u)
                                     : NULL;
        char *const made = names->made[read->matches->count];
        if (name == NULL)
        {
            continue;
        }
        if (empty)
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = made, .src = name, .cap = REDDO2D_CHAIN_BYTES);
        }
        const int matches =
            empty ? leaves
                  : (replace_name_made(read, &names->regexp, name, replace_folders(read, node, name), made) != 0u);
        read->matches->node[read->matches->count] = node;
        read->matches->count += matches ? 1u : 0u;
    }
}

// The matches with a check whose name changes, asked of the judge
static void replace_judged(const Reddo2dSkeleton *skeleton, const R2dSkeletonReplaceRead *read, ReplaceNames *names)
{
    names->changes = 0u;
    read->matches->checked = 0u;
    for (unsigned int match = 0u; match < read->matches->count; match += 1u)
    {
        const char *const name = EMBED_CALL(reddo2d_edit_tree.named, Reddo2dEditTreeCfg, .skeleton_read = skeleton,
                                            .nodes_read = &read->matches->node[match], .nodes = 1u);
        const int on = r2d_skeleton_replace_on(read->off, match);
        read->matches->checked += on ? 1u : 0u;
        names->place[names->changes] = match;
        names->asked[names->changes] = read->matches->node[match];
        names->names[names->changes] = names->made[match];
        names->changes += (on && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = names->made[match],
                                             .cap = REDDO2D_CHAIN_BYTES))
                              ? 1u
                              : 0u;
    }
    if ((names->changes != 0u) &&
        !EMBED_CALL(reddo2d_edit_tree.judged, Reddo2dEditTreeCfg, .skeleton_read = skeleton, .nodes_read = names->asked,
                    .names_read = names->names, .nodes = names->changes, .fits_out = names->fits,
                    .owner = read->run.owner))
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = names->fits, .val = 0, .bytes = names->changes);
    }
}

// the matches on show put into the rows of the pane
static void replace_rows_put(const Reddo2dSkeleton *skeleton, const R2dSkeletonReplaceRead *read,
                             const ReplaceNames *names)
{
    const unsigned int most =
        (read->matches->count > R2D_SKELETON_REPLACE_ROWS) ? (read->matches->count - R2D_SKELETON_REPLACE_ROWS) : 0u;
    read->matches->first = (read->matches->first < most) ? read->matches->first : most;
    read->matches->rows = 0u;
    unsigned int change = 0u;
    for (unsigned int match = read->matches->first;
         (match < read->matches->count) && (read->matches->rows < R2D_SKELETON_REPLACE_ROWS); match += 1u)
    {
        while ((change < names->changes) && (names->place[change] < match))
        {
            change += 1u;
        }
        const int changes = (change < names->changes) && (names->place[change] == match);
        R2dSkeletonReplaceRow *const row = &read->matches->row[read->matches->rows];
        *row = (R2dSkeletonReplaceRow){.on = r2d_skeleton_replace_on(read->off, match),
                                       .changes = changes,
                                       .fits = !changes || ((names->fits[change] != 0u) && !read->refused)};
        const char *const name = EMBED_CALL(reddo2d_edit_tree.named, Reddo2dEditTreeCfg, .skeleton_read = skeleton,
                                            .nodes_read = &read->matches->node[match], .nodes = 1u);
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = row->name, .src = name, .cap = REDDO2D_CHAIN_BYTES);
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = row->made, .src = names->made[match],
                   .cap = REDDO2D_CHAIN_BYTES);
        read->matches->rows += 1u;
    }
}

// The new names put into the run of the read. A name that cannot go stays out
static void replace_run_made(const Reddo2dSkeleton *skeleton, ReplaceNames *names, R2dSkeletonReplaceRead *read)
{
    unsigned int count = 0u;
    size_t room = read->run.length + 1u;
    for (unsigned int change = 0u; change < names->changes; change += 1u)
    {
        names->asked[count] = names->asked[change];
        names->names[count] = names->names[change];
        if (names->fits[change] == 0u)
        {
            continue;
        }
        const char *const old = EMBED_CALL(reddo2d_edit_tree.named, Reddo2dEditTreeCfg, .skeleton_read = skeleton,
                                           .nodes_read = &names->asked[count], .nodes = 1u);
        const size_t was = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = old, .cap = REDDO2D_CHAIN_BYTES);
        const size_t length =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = names->names[count], .cap = REDDO2D_CHAIN_BYTES);
        // each use of the name grows by the difference and two quotes, and a statement can take a ` path ` of its own
        room += (EMBED_CALL(r2d_skeleton_run.names, R2dSkeletonRunCfg, .run = &read->run, .name = old) *
                 (2u + ((length > was) ? (length - was) : 0u))) +
                length + was + 16u;
        count += 1u;
    }
    read->run.cell = (count != 0u) ? g_platform_guard->temporary_buf_alloc(room, read->run.owner) : NULL;
    if (read->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(read->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    const int made = EMBED_CALL(reddo2d_edit_tree.renamed, Reddo2dEditTreeCfg, .skeleton_read = skeleton,
                                // a text under REDDO2D_FILE_BYTES fits an unsigned int
                                .text = read->run.text, .length = (unsigned int)read->run.length,
                                .nodes_read = names->asked, .names_read = names->names, .nodes = count,
                                .options = REDDO2D_RENAME_KEEP_PATH, .out = &out, .places_out = places,
                                .pieces_out = EMBED_CALL(r2d_skeleton_run.pieced, R2dSkeletonRunCfg, .run = &read->run,
                                                         .way = REDDO2D_PIECES_RENAME),
                                .owner = read->run.owner);
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &read->run, .places_read = places, .bytes = out.at,
               .line = made ? 1u : 0u);
}

void r2d_skeleton_replace_read(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonReplaceRead *const read = (R2dSkeletonReplaceRead *)context;
    read->matches->wrong = 0;
    read->matches->rows = 0u;
    const unsigned int skin = read->skin;
    // a skeleton with no skin has no node in the skin
    const int skinless = (read->settings->scope == R2D_SKELETON_REPLACE_SKIN) && (skin == REDDO2D_NONE);
    const unsigned int listed =
        skinless ? 0u
                 : EMBED_CALL(reddo2d_edit_tree.listed, Reddo2dEditTreeCfg, .skeleton_read = skeleton,
                              .types = read->settings->types, .paths = read->settings->paths,
                              .unused = replace_option(read, R2D_SKELETON_REPLACE_UNUSED),
                              .skin = (read->settings->scope == R2D_SKELETON_REPLACE_SKIN) ? skin : REDDO2D_NONE,
                              .nodes_out = read->matches->node, .room = R2D_SKELETON_REPLACE_NODES);
    read->matches->count = 0u;
    read->matches->checked = 0u;
    // the pattern, the pointers and the numbers stand before the names, each at the alignment of a pointer
    const size_t rows = (size_t)listed + 1u;
    const size_t pointers = rows * sizeof(const char *);
    const size_t numbers = ((rows + 1u) & ~(size_t)1u) * sizeof(unsigned int);
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(
        sizeof(RegexpWorkState) + pointers + (2u * numbers) + (rows * REDDO2D_CHAIN_BYTES) + rows, read->run.owner);
    if (cell == NULL)
    {
        return;
    }
    unsigned char *const after = cell + sizeof(RegexpWorkState);
    ReplaceNames names = {.names = (const char **)(void *)after,
                          .asked = (unsigned int *)(void *)(after + pointers),
                          .place = (unsigned int *)(void *)(after + pointers + numbers),
                          .made = (char (*)[REDDO2D_CHAIN_BYTES])(void *)(after + pointers + (2u * numbers)),
                          .fits = after + pointers + (2u * numbers) + (rows * REDDO2D_CHAIN_BYTES)};
    read->matches->wrong = !replace_pattern_read(read, (RegexpWorkState *)(void *)cell, &names.regexp);
    if (!read->matches->wrong)
    {
        replace_matched(skeleton, read, listed, &names);
        replace_judged(skeleton, read, &names);
        replace_rows_put(skeleton, read, &names);
    }
    if (!read->matches->wrong && read->puts)
    {
        replace_run_made(skeleton, &names, read);
    }
    g_platform_guard->buf_release(cell, read->run.owner);
}

unsigned int r2d_skeleton_replace_nodes(const R2dSkeletonReplaceMatches *matches, const unsigned long long *off,
                                        unsigned int *nodes_out)
{
    unsigned int count = 0u;
    for (unsigned int match = 0u; match < matches->count; match += 1u)
    {
        const unsigned int node = matches->node[match];
        const int pathed = REDDO2D_SKELETON_KIND(node) == REDDO2D_NODE_PATH;
        nodes_out[count] =
            pathed ? REDDO2D_SKELETON_PLACE(REDDO2D_NODE_ATTACHMENT, REDDO2D_SKELETON_INDEX(node)) : node;
        count += r2d_skeleton_replace_on(off, match) ? 1u : 0u;
    }
    return count;
}
