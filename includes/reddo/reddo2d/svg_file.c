// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_file.c: the read of an SVG file in three steps. Each step counts its tables and takes one cell at those counts.
// It lays its tables in the cell aligned to 8 bytes, as the read of a skeleton lays its tables (skeleton.c)
#include "svg_file.h"
#include "../../platform/platform_pool.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of a table of `count` records of `size` bytes, aligned to 8
static unsigned long long file_table_bytes(unsigned int count, unsigned long long size)
{
    return (((unsigned long long)count * size) + 7ULL) & ~7ULL;
}

// A cell of `bytes` for the step `step` of the file, from the tier of the file. A cell of no bytes takes 8, for the
// read of an empty table
static void *file_cell(Reddo2dSvgFile *file, unsigned int step, unsigned long long bytes, const CellOwner *owner)
{
    const embed_word size = (embed_word)((bytes == 0ULL) ? 8ULL : bytes);
    file->cells[step] = (file->persistent != 0u) ? g_platform_guard->persistent_buf_alloc(size, owner)
                                                 : g_platform_guard->temporary_buf_alloc(size, owner);
    return file->cells[step];
}

void reddo2d_svg_file_ended(const Reddo2dSvgFileCfg *args)
{
    Reddo2dSvgFile *const file = args->file;
    for (unsigned int at = REDDO2D_SVG_FILE_CELLS; at > 0u; at -= 1u)
    {
        if (file->cells[at - 1u] != EMBED_NULL)
        {
            g_platform_guard->buf_release(file->cells[at - 1u], args->owner);
            file->cells[at - 1u] = EMBED_NULL;
        }
    }
}

// The XML of the text, in its cell. The answer is REDDO2D_READ, or the refusal of the count or of the read
static unsigned int file_xml_read(const Reddo2dSvgFileCfg *args)
{
    Reddo2dSvgFile *const file = args->file;
    unsigned int nodes = 0u;
    unsigned int attributes = 0u;
    const unsigned int counted = EMBED_CALL(reddo2d_xml.counted, Reddo2dXmlCfg, .text = args->text,
                                            .length = args->length, .nodes_out = &nodes, .attributes_out = &attributes);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    const unsigned long long node_bytes = file_table_bytes(nodes, EMBED_SIZEOF(Reddo2dXmlNode));
    unsigned char *const cell =
        file_cell(file, 0u, node_bytes + file_table_bytes(attributes, EMBED_SIZEOF(Reddo2dXmlAttribute)), args->owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    file->xml = (Reddo2dXml){.nodes = (Reddo2dXmlNode *)(void *)cell,
                             .nodes_room = nodes,
                             .attributes = (Reddo2dXmlAttribute *)(void *)(cell + node_bytes),
                             .attributes_room = attributes};
    return EMBED_CALL(reddo2d_xml.read, Reddo2dXmlCfg, .text = args->text, .length = args->length, .xml = &file->xml,
                      .line_out = args->line_out);
}

// The rules of the sheet of the XML, in their cell. The answer is REDDO2D_READ, or the refusal of the sheet
static unsigned int file_rules_read(const Reddo2dSvgFileCfg *args)
{
    Reddo2dSvgFile *const file = args->file;
    unsigned int rules = 0u;
    EMBED_CALL(reddo2d_svg_style.rules_counted, Reddo2dSvgStyleCfg, .xml_read = &file->xml, .count_out = &rules);
    file->rules = file_cell(file, 1u, file_table_bytes(rules, EMBED_SIZEOF(Reddo2dSvgRule)), args->owner);
    if (file->rules == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    return EMBED_CALL(reddo2d_svg_style.sheet_read, Reddo2dSvgStyleCfg, .xml_read = &file->xml, .rules = file->rules,
                      .rules_room = rules, .count_out = &file->rules_count, .owner = args->owner,
                      .line_out = args->line_out);
}

// The document of the XML and its rules, in its cell. The answer is REDDO2D_READ, or the refusal of the count or of
// the read
static unsigned int file_document_read(const Reddo2dSvgFileCfg *args)
{
    Reddo2dSvgFile *const file = args->file;
    unsigned int shapes = 0u;
    unsigned int layers = 0u;
    unsigned int resources = 0u;
    unsigned int groups = 0u;
    unsigned int ids = 0u;
    const unsigned int counted = EMBED_CALL(
        reddo2d_svg_document.counted, Reddo2dSvgDocumentCfg, .xml_read = &file->xml, .rules_read = file->rules,
        .rules_count = file->rules_count, .shapes_out = &shapes, .layers_out = &layers, .resources_out = &resources,
        .groups_out = &groups, .ids_out = &ids, .owner = args->owner, .line_out = args->line_out);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    const unsigned long long bytes[6] = {file_table_bytes(shapes, EMBED_SIZEOF(Reddo2dSvgShape)),
                                         file_table_bytes(layers, EMBED_SIZEOF(Reddo2dSvgLayer)),
                                         file_table_bytes(resources, EMBED_SIZEOF(Reddo2dSvgResource)),
                                         file_table_bytes(groups, EMBED_SIZEOF(Reddo2dSvgGroup)),
                                         file_table_bytes(groups, EMBED_SIZEOF(Reddo2dNameKey)),
                                         file_table_bytes(ids, EMBED_SIZEOF(Reddo2dSvgId))};
    unsigned char *const cell =
        file_cell(file, 2u, bytes[0] + bytes[1] + bytes[2] + bytes[3] + bytes[4] + bytes[5], args->owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned char *tables[6];
    unsigned char *place = cell;
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        tables[at] = place;
        place += bytes[at];
    }
    file->document = (Reddo2dSvgDocument){.shapes = (Reddo2dSvgShape *)(void *)tables[0],
                                          .shapes_room = shapes,
                                          .layers = (Reddo2dSvgLayer *)(void *)tables[1],
                                          .layers_room = layers,
                                          .resources = (Reddo2dSvgResource *)(void *)tables[2],
                                          .resources_room = resources,
                                          .groups = (Reddo2dSvgGroup *)(void *)tables[3],
                                          .groups_room = groups,
                                          .names = (Reddo2dNameKey *)(void *)tables[4],
                                          .ids = (Reddo2dSvgId *)(void *)tables[5],
                                          .ids_room = ids};
    return EMBED_CALL(reddo2d_svg_document.read, Reddo2dSvgDocumentCfg, .xml_read = &file->xml,
                      .rules_read = file->rules, .rules_count = file->rules_count, .document = &file->document,
                      .owner = args->owner, .line_out = args->line_out);
}

unsigned int reddo2d_svg_file_read(const Reddo2dSvgFileCfg *args)
{
    Reddo2dSvgFile *const file = args->file;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = file, .val = 0, .bytes = EMBED_SIZEOF(Reddo2dSvgFile));
    file->persistent = args->persistent;
    *args->line_out = 0u;
    unsigned int answer = file_xml_read(args);
    answer = (answer == REDDO2D_READ) ? file_rules_read(args) : answer;
    answer = (answer == REDDO2D_READ) ? file_document_read(args) : answer;
    if (answer != REDDO2D_READ)
    {
        EMBED_CALL(reddo2d_svg_file.ended, Reddo2dSvgFileCfg, .file = file, .owner = args->owner);
    }
    return answer;
}
