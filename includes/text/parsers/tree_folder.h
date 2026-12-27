// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tree_folder.h: a folder of the tree named from the folder of a source file, with no `..` in it. The writer of the
// run files no path that climbs
#ifndef TREE_FOLDER_H
#define TREE_FOLDER_H

#include "cellularum_laboro/cellularum_laboro.h"
#include "verba_scribo/verba_linea.h"

#include "embed_types.h"

// the most folders that the path of a source file holds, far past the depth of the tree; a deeper path gives 0
#define TREE_FOLDER_SEGMENTS 64u

// The folder `rest` names from the folder `ups` folders above the one that holds the source file `file`, into
// `folder`, `bytes` of it, its separators `/`. Where `file` holds no separator, the folder climbs from where the
// process is. 1 where the whole folder fit, else 0
static inline int tree_folder_from(const char *file, unsigned int ups, const char *rest, char *folder, embed_word bytes)
{
    VerbaLinea line = mmgr_line_over(folder, bytes);
    embed_word end = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = file, .cap = (embed_word)-1);
    embed_word slash = end;
    for (embed_word at = 0u; at < end; at += 1u)
    {
        slash = ((file[at] == '/') || (file[at] == '\\')) ? at : slash;
    }
    if (slash == end)
    {
        for (unsigned int up = 0u; up < ups; up += 1u)
        {
            mmgr_line_put(&line, "../");
        }
        mmgr_line_put(&line, rest);
        return (mmgr_line_finish(&line) != 0u) && (mmgr_line_ok(&line) != 0);
    }
    // A compiler names the file as its command line named it, which can hold `..` and `.`. The call first reads the
    // folders of the file as segments: a `.` is no folder, and a `..` takes off the folder before it. The climb then
    // takes off `ups` of those that remain, and the result holds no `..`
    embed_word starts[TREE_FOLDER_SEGMENTS];
    embed_word lengths[TREE_FOLDER_SEGMENTS];
    unsigned int count = 0u;
    embed_word first = 0u;
    for (embed_word at = 0u; at <= slash; at += 1u)
    {
        if ((at != slash) && (file[at] != '/') && (file[at] != '\\'))
        {
            continue;
        }
        const embed_word length = at - first;
        const int stays = (length == 1u) && (file[first] == '.');
        const int climbs = (length == 2u) && (file[first] == '.') && (file[first + 1u] == '.');
        if (climbs && (count > 0u))
        {
            count -= 1u;
        }
        else if ((length != 0u) && !stays && !climbs)
        {
            if (count == TREE_FOLDER_SEGMENTS)
            {
                return 0;
            }
            starts[count] = first;
            lengths[count] = length;
            count += 1u;
        }
        first = at + 1u;
    }
    if (ups > count)
    {
        return 0;
    }
    count -= ups;
    // a file named from the root keeps the root
    if ((file[0] == '/') || (file[0] == '\\'))
    {
        mmgr_line_ch(&line, '/');
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        for (embed_word byte = 0u; byte < lengths[at]; byte += 1u)
        {
            mmgr_line_ch(&line, file[starts[at] + byte]);
        }
        mmgr_line_ch(&line, '/');
    }
    mmgr_line_put(&line, rest);
    return (mmgr_line_finish(&line) != 0u) && (mmgr_line_ok(&line) != 0);
}

#endif
