// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// maven_check.c: a POM checked: the faults that stopped the read of its XML, each element that it leaves open, and its
// model version. Also each element where its parent may not contain it, with the elements near its name, outside a
// `configuration` and a `properties`. Then each property that it names outside its comments that neither it, its
// parents nor Maven set, where the call read every parent. Last, its dependencies, a parent that is a snapshot, and
// each execution's phase that no lifecycle has
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "maven_internal.h"

typedef struct
{
    const CliMavenCheck *check;
    const VerbaLinea *msg;
    unsigned long long from;
    unsigned long long to;
    unsigned int severity;
    const char *code;
    const CliXml *xml;
    unsigned long long at;
    unsigned int index;
} MavenCheckCtx;

// a finding over the bytes `from` to `to` that reports `msg`
EMBED_INLINE unsigned int check_finding_append(const MavenCheckCtx *args)
{
    unsigned long long from = args->from;
    unsigned long long to = args->to;
    unsigned int severity = args->severity;
    const char *code = args->code;
    return EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found,
                      .message = args->msg, .lines = args->check->lines, .from = from, .to = to, .severity = severity,
                      .code = code);
}

void cli_maven_update(const CliMavenSizeCheckCtx *args)
{
    unsigned int finding = args->finding;
    VerbaLinea title = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
    command_line_message_put(&(MessageCfg){.id = "maven-check.update-snapshot",
                                           .out = &title,
                                           .names = (const char *const[]){"coordinates"},
                                           .values = (const char *const[]){args->coordinates},
                                           .sizes = (const unsigned long long[]){(unsigned long long)(args->size)},
                                           .count = 1u});
    char line[PATH_MAX_LEN * 2u];
    VerbaLinea command = {line, EMBED_SIZEOF(line), 0ULL};
    mmgr_line_put(&command, args->check->program);
    mmgr_line_put(&command, " -U dependency:get -Dartifact=");
    mmgr_line_put_n(&command, args->coordinates, args->size);
    EMBED_CALL(cli_builds_found.build_run_fix, CliBuildsFoundCfg, .found = args->check->found, .finding = finding,
               .title = &title, .folder = args->check->displayed,
               .folder_size = cellul.len(&(CatenaFinitaCfg){.src = args->check->displayed, .cap = POOL_BYTES}),
               .line_text = line, .line_size = command.at);
}

// each element where its parent may not contain it, with the fixes that name it as one its parent contains
EMBED_INLINE void check_elements(const MavenCheckCtx *args)
{
    const CliXml *const xml = args->check->xml;
    for (unsigned int index = 0u; index < xml->elements; index += 1u)
    {
        const CliXmlElement *const element = &xml->element[index];
        if (element->parent == CLI_XML_NONE)
        {
            continue;
        }
        const CliXmlElement *const parent = &xml->element[element->parent];
        unsigned int count = 0u;
        const char *const *const allowed =
            EMBED_CALL(cli_maven_size_name_internal.schema, CliMavenSizeNameCtx, .name = xml->text + parent->from,
                       .size = parent->to - parent->from, .count_pointer = &count);
        if ((allowed == EMBED_NULL) ||
            EMBED_CALL(cli_maven_xml_at_internal.xml_inside_free, CliMavenXmlAtCtx, .xml = xml, .at = index))
        {
            continue;
        }
        const char *const name = xml->text + element->from;
        const unsigned long long size = element->to - element->from;
        int known = 0;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            known |= (cellul.len(&(CatenaFinitaCfg){.src = allowed[at], .cap = POOL_BYTES}) == size) &&
                     (memor.cmp(&(MemoriaCfg){.src = allowed[at], .other = name, .bytes = (embed_word)size}) == 0);
        }
        if (known)
        {
            continue;
        }
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
        command_line_message_put(
            &(MessageCfg){.id = "maven-check.no-element",
                          .out = &msg,
                          .names = (const char *const[]){"name", "from"},
                          .values = (const char *const[]){name, xml->text + parent->from},
                          .sizes = (const unsigned long long[]){(unsigned long long)(size),
                                                                (unsigned long long)(parent->to - parent->from)},
                          .count = 2u});
        const unsigned int finding =
            EMBED_CALL(check_finding_append, MavenCheckCtx, .check = args->check, .msg = &msg, .from = element->from,
                       .to = element->to, .severity = CLI_BUILD_WARNING, .code = "pom-element");
        CliBuildAdjacent adjacent;
        EMBED_CALL(cli_builds_size.build_adjacent_begin, CliBuildsSizeCfg, .adjacent = &adjacent, .name = name,
                   .size = size);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            EMBED_CALL(cli_builds_size_adjacent.build_adjacent_offer, CliBuildsSizeAdjacentCfg, .adjacent = &adjacent,
                       .one = allowed[at],
                       .size = cellul.len(&(CatenaFinitaCfg){.src = allowed[at], .cap = POOL_BYTES}));
        }
        for (unsigned int at = 0u; at < adjacent.count; at += 1u)
        {
            VerbaLinea title =
                EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
            command_line_message_put(&(MessageCfg){.id = "maven-check.change-to-element",
                                                   .out = &title,
                                                   .names = (const char *const[]){"name"},
                                                   .values = (const char *const[]){adjacent.adjacent[at]},
                                                   .sizes = (const unsigned long long[]){adjacent.adjacent_size[at]},
                                                   .count = 1u});
            if (element->closed && (element->close_from != element->from))
            {
                EMBED_CALL(cli_builds_text.build_edit_fix_twice, CliBuildsTextCfg, .found = args->check->found,
                           .finding = finding, .title = &title, .lines = args->check->lines, .from = element->from,
                           .to = element->to, .also_from = element->close_from, .also_to = element->close_to,
                           .text = adjacent.adjacent[at], .size = adjacent.adjacent_size[at]);
            }
            else
            {
                EMBED_CALL(cli_builds_text.build_edit_fix, CliBuildsTextCfg, .found = args->check->found,
                           .finding = finding, .title = &title, .lines = args->check->lines, .from = element->from,
                           .to = element->to, .text = adjacent.adjacent[at], .size = adjacent.adjacent_size[at]);
            }
        }
    }
}

// whether the byte at `at` is in one of the POM's comments
EMBED_INLINE int check_in_comment(const MavenCheckCtx *args)
{
    for (unsigned int one = 0u; one < args->xml->comments; one += 1u)
    {
        if ((args->xml->comment_from[one] <= args->at) && (args->at < args->xml->comment_to[one]))
        {
            return 1;
        }
    }
    return 0;
}

// each property the POM names outside its comments that neither it, its parents nor Maven set
EMBED_INLINE void check_properties(const MavenCheckCtx *args)
{
    const CliXml *const xml = args->check->xml;
    const char *const text = xml->text;
    const CliMavenModel *const model = args->check->model;
    for (unsigned long long at = 0ULL; at + 1u < xml->size;)
    {
        unsigned long long off = 0ULL;
        if (!EMBED_CALL(text_size_at.find, TextSizeAtCfg, .text = text + at, .length_value = xml->size - at,
                        .required = "${", .size = 2u, .at_pointer = &off))
        {
            return;
        }
        const unsigned long long start = at + off;
        at = start + 2u;
        if (EMBED_CALL(check_in_comment, MavenCheckCtx, .xml = xml, .at = start))
        {
            continue;
        }
        unsigned long long end = at;
        end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = end, .size = xml->size,
                         .set = "}\n<");
        if ((end >= xml->size) || (text[end] != '}'))
        {
            continue;
        }
        unsigned long long value = 0ULL;
        if ((end == at) ||
            (EMBED_CALL(cli_maven_size_internal.property, CliMavenSizeCtx, .model_read = model, .name = text + at,
                        .size = end - at, .value_size = &value) != EMBED_NULL) ||
            EMBED_CALL(cli_maven_size_name_internal.free, CliMavenSizeNameCtx, .name = text + at, .size = end - at))
        {
            continue;
        }
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
        mmgr_line_put(&msg, command_line_message("maven-check.no-property"));
        mmgr_line_put_n(&msg, text + at, end - at);
        mmgr_line_put(&msg, command_line_message("maven-check.set-pom-parents-maven"));
        const unsigned int finding =
            EMBED_CALL(check_finding_append, MavenCheckCtx, .check = args->check, .msg = &msg, .from = at, .to = end,
                       .severity = CLI_BUILD_WARNING, .code = "pom-property");
        CliBuildAdjacent adjacent;
        EMBED_CALL(cli_builds_size.build_adjacent_begin, CliBuildsSizeCfg, .adjacent = &adjacent, .name = text + at,
                   .size = end - at);
        for (unsigned int one = 0u; one < model->properties; one += 1u)
        {
            EMBED_CALL(cli_builds_size_adjacent.build_adjacent_offer, CliBuildsSizeAdjacentCfg, .adjacent = &adjacent,
                       .one = model->text + model->name_at[one], .size = model->name_size[one]);
        }
        for (unsigned int one = 0u; one < adjacent.count; one += 1u)
        {
            VerbaLinea title =
                EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
            command_line_message_put(&(MessageCfg){.id = "maven-check.change-to-property",
                                                   .out = &title,
                                                   .names = (const char *const[]){"name"},
                                                   .values = (const char *const[]){adjacent.adjacent[one]},
                                                   .sizes = (const unsigned long long[]){adjacent.adjacent_size[one]},
                                                   .count = 1u});
            EMBED_CALL(cli_builds_text.build_edit_fix, CliBuildsTextCfg, .found = args->check->found,
                       .finding = finding, .title = &title, .lines = args->check->lines, .from = at, .to = end,
                       .text = adjacent.adjacent[one], .size = adjacent.adjacent_size[one]);
        }
    }
}

// What one call of check_parent works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char texts[3][1u << 12u];
} CliCheckParentCell;

// check_parent, working in `cell`
EMBED_INLINE void check_parent_with(const MavenCheckCtx *args, CliCheckParentCell *cell)
{
    const CliMavenCheck *check = args->check;
    const CliXml *const xml = check->xml;
    static const char *const s_names[3] = {"groupId", "artifactId", "version"};
    unsigned long long sizes[3] = {0ULL, 0ULL, 0ULL};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        VerbaLinea one = {cell->texts[at], EMBED_SIZEOF(cell->texts[at]), 0ULL};
        if (!EMBED_CALL(cli_maven_xml_out_internal.xml_text_get, CliMavenXmlOutCtx, .xml = xml, .of = args->index,
                        .name = s_names[at], .out = &one) ||
            !mmgr_line_ok(&one))
        {
            return;
        }
        sizes[at] = one.at;
    }
    if (!EMBED_CALL(cli_builds_size_version.build_snapshot, CliBuildsSizeVersionCfg, .version = cell->texts[2],
                    .size = sizes[2]))
    {
        return;
    }
    const unsigned int version = EMBED_CALL(cli_maven_xml_out_internal.xml_child, CliMavenXmlOutCtx, .xml = xml,
                                            .of = args->index, .name = "version");
    const CliXmlElement *const at = &xml->element[(version != CLI_XML_NONE) ? version : args->index];
    char coordinates_text[1u << 14u];
    VerbaLinea coordinates = {coordinates_text, EMBED_SIZEOF(coordinates_text), 0ULL};
    for (unsigned int one = 0u; one < 3u; one += 1u)
    {
        mmgr_line_put(&coordinates, (one > 0u) ? ":" : "");
        mmgr_line_put_n(&coordinates, cell->texts[one], sizes[one]);
    }
    VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = check->found);
    command_line_message_put(&(MessageCfg){.id = "maven-check.parent-snapshot",
                                           .out = &msg,
                                           .names = (const char *const[]){"coordinates"},
                                           .values = (const char *const[]){coordinates_text},
                                           .sizes = (const unsigned long long[]){coordinates.at},
                                           .count = 1u});
    const unsigned int finding =
        EMBED_CALL(check_finding_append, MavenCheckCtx, .check = check, .msg = &msg, .from = at->inner_from,
                   .to = at->inner_to, .severity = CLI_BUILD_NOTE, .code = "snapshot");
    mmgr_line_put(&coordinates, ":pom");
    EMBED_CALL(cli_maven_size_check_internal.update, CliMavenSizeCheckCtx, .check = check, .finding = finding,
               .coordinates = coordinates_text, .size = coordinates.at);
}

// a parent that is a snapshot noted, with the fix that fetches its newest build
EMBED_INLINE void check_parent(const MavenCheckCtx *args)
{
    CliCheckParentCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_xml_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    check_parent_with(args, cell);
    g_platform_guard->buf_release(cell, g_xml_owner);
}

// an execution's phase no lifecycle of Maven's has, with the phases near it
EMBED_INLINE void check_phase(const MavenCheckCtx *args)
{
    const CliXml *const xml = args->check->xml;
    char phase_text[1u << 12u];
    VerbaLinea phase = {phase_text, EMBED_SIZEOF(phase_text), 0ULL};
    unsigned long long found = 0ULL;
    if (!EMBED_CALL(cli_maven_xml_out_internal.xml_text, CliMavenXmlOutCtx, .xml = xml, .of = args->index,
                    .out = &phase) ||
        !mmgr_line_ok(&phase) ||
        EMBED_CALL(text_size_at.find, TextSizeAtCfg, .text = phase_text, .length_value = phase.at, .required = "${",
                   .size = 2u, .at_pointer = &found))
    {
        return;
    }
    for (unsigned int at = 0u; at < 29u; at += 1u)
    {
        if ((cellul.len(&(CatenaFinitaCfg){.src = cli_maven_phases[at], .cap = POOL_BYTES}) == phase.at) &&
            (memor.cmp(&(MemoriaCfg){.src = cli_maven_phases[at], .other = phase_text, .bytes = phase.at}) == 0))
        {
            return;
        }
    }
    const CliXmlElement *const element = &xml->element[args->index];
    VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
    mmgr_line_ch(&msg, '`');
    mmgr_line_put_n(&msg, phase_text, phase.at);
    mmgr_line_put(&msg, command_line_message("maven-check.no-phase-maven-s"));
    const unsigned int finding =
        EMBED_CALL(check_finding_append, MavenCheckCtx, .check = args->check, .msg = &msg, .from = element->inner_from,
                   .to = element->inner_to, .severity = CLI_BUILD_WARNING, .code = "pom-phase");
    CliBuildAdjacent adjacent;
    EMBED_CALL(cli_builds_size.build_adjacent_begin, CliBuildsSizeCfg, .adjacent = &adjacent, .name = phase_text,
               .size = phase.at);
    for (unsigned int at = 0u; at < 29u; at += 1u)
    {
        EMBED_CALL(cli_builds_size_adjacent.build_adjacent_offer, CliBuildsSizeAdjacentCfg, .adjacent = &adjacent,
                   .one = cli_maven_phases[at],
                   .size = cellul.len(&(CatenaFinitaCfg){.src = cli_maven_phases[at], .cap = POOL_BYTES}));
    }
    for (unsigned int at = 0u; at < adjacent.count; at += 1u)
    {
        VerbaLinea title = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
        command_line_message_put(
            &(MessageCfg){.id = "gradle-check.change-2",
                          .out = &title,
                          .names = (const char *const[]){"adjacent"},
                          .values = (const char *const[]){adjacent.adjacent[at]},
                          .sizes = (const unsigned long long[]){(unsigned long long)(adjacent.adjacent_size[at])},
                          .count = 1u});
        EMBED_CALL(cli_builds_text.build_edit_fix, CliBuildsTextCfg, .found = args->check->found, .finding = finding,
                   .title = &title, .lines = args->check->lines, .from = element->inner_from, .to = element->inner_to,
                   .text = adjacent.adjacent[at], .size = adjacent.adjacent_size[at]);
    }
}

// What one call of cli_maven_check works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliXml xml;
    CliMavenModel model;
    CliMavenCheck check;
} CliMavenCheckCell;

// cli_maven_check, working in `cell`
static void cli_maven_check_with(const CliMavenTextCtx *args, CliMavenCheckCell *cell)
{
    const char *root = args->root;
    const CliBuildLines *lines = args->lines;
    CliBuildFindings *found = args->found;
    EMBED_CALL(cli_maven_xml_text_internal.xml_parse, CliMavenXmlTextCtx, .text = args->text, .size = args->size,
               .xml_out = &cell->xml);
    cell->check.xml = &cell->xml;
    cell->check.model = &cell->model;
    cell->check.lines = lines;
    cell->check.found = found;
    for (unsigned int at = 0u; at < cell->xml.errors; at += 1u)
    {
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = found);
        EMBED_CALL(cli_maven_xml_error_internal.xml_error_write, CliMavenXmlErrorCtx, .xml = &cell->xml,
                   .error = &cell->xml.error[at], .out = &msg);
        (void)EMBED_CALL(check_finding_append, MavenCheckCtx, .check = &cell->check, .msg = &msg,
                         .from = cell->xml.error[at].from, .to = cell->xml.error[at].to, .severity = CLI_BUILD_ERROR,
                         .code = "pom-xml");
    }
    for (unsigned int at = 0u; at < cell->xml.opens; at += 1u)
    {
        const CliXmlError left = {0ULL, 0ULL, CLI_XML_NOT_CLOSED, cell->xml.open[at], 0ULL, 0ULL};
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = found);
        EMBED_CALL(cli_maven_xml_error_internal.xml_error_write, CliMavenXmlErrorCtx, .xml = &cell->xml, .error = &left,
                   .out = &msg);
        const CliXmlElement *const element = &cell->xml.element[cell->xml.open[at]];
        (void)EMBED_CALL(check_finding_append, MavenCheckCtx, .check = &cell->check, .msg = &msg, .from = element->from,
                         .to = element->to, .severity = CLI_BUILD_ERROR, .code = "pom-xml");
    }
    const unsigned int project =
        EMBED_CALL(cli_maven_xml_project_internal.xml_root, CliMavenXmlProjectCtx, .xml = &cell->xml);
    if ((project == CLI_XML_NONE) || !EMBED_CALL(cli_maven_xml_name_internal.xml_by_name, CliMavenXmlNameCtx,
                                                 .xml = &cell->xml, .element = project, .name = "project"))
    {
        g_platform_guard->buf_release(cell->xml.element, g_xml_owner);
        cell->xml = (CliXml){cell->xml.text, 0ULL, EMBED_NULL, 0u,         0u, EMBED_NULL, EMBED_NULL, 0u, 0u,
                             EMBED_NULL,     0u,   0u,         EMBED_NULL, 0u};
        return;
    }
    EMBED_CALL(cli_maven_text_size_model_internal.model_get, CliMavenTextSizeModelCtx, .path = args->path,
               .text = args->text, .size = args->size, .model = &cell->model);
    const unsigned int version = EMBED_CALL(cli_maven_xml_out_internal.xml_child, CliMavenXmlOutCtx, .xml = &cell->xml,
                                            .of = project, .name = "modelVersion");
    char version_text[1u << 12u];
    VerbaLinea model_version = {version_text, EMBED_SIZEOF(version_text), 0ULL};
    if ((version != CLI_XML_NONE) &&
        EMBED_CALL(cli_maven_xml_out_internal.xml_text, CliMavenXmlOutCtx, .xml = &cell->xml, .of = version,
                   .out = &model_version) &&
        !((model_version.at == 5u) &&
          (memor.cmp(&(MemoriaCfg){.src = version_text, .other = "4.0.0", .bytes = 5u}) == 0)))
    {
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = found);
        mmgr_line_put(&msg, "A POM's `<modelVersion>` is `4.0.0`");
        (void)EMBED_CALL(check_finding_append, MavenCheckCtx, .check = &cell->check, .msg = &msg,
                         .from = cell->xml.element[version].inner_from, .to = cell->xml.element[version].inner_to,
                         .severity = CLI_BUILD_ERROR, .code = "pom-model");
    }
    EMBED_CALL(check_elements, MavenCheckCtx, .check = &cell->check);
    if (cell->model.whole)
    {
        EMBED_CALL(check_properties, MavenCheckCtx, .check = &cell->check);
    }
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = args->path, .out = folder))
    {
        VerbaLinea copy = {folder, EMBED_SIZEOF(folder), 0ULL};
        mmgr_line_put(&copy, root);
        (void)mmgr_line_finish(&copy);
    }
    EMBED_CALL(cli_maven_out_internal.program, CliMavenOutCtx, .root = root, .folder = folder,
               .out_capacity = cell->check.program);
    EMBED_CALL(cli_builds_root.build_inside, CliBuildsRootCfg, .root = root, .folder = folder,
               .out_capacity = cell->check.displayed);
    for (unsigned int index = 0u; index < cell->xml.elements; index += 1u)
    {
        const CliXmlElement *const element = &cell->xml.element[index];
        if (EMBED_CALL(cli_maven_xml_name_internal.xml_by_name, CliMavenXmlNameCtx, .xml = &cell->xml, .element = index,
                       .name = "dependencies") &&
            !EMBED_CALL(cli_maven_xml_at_internal.xml_inside_free, CliMavenXmlAtCtx, .xml = &cell->xml, .at = index))
        {
            EMBED_CALL(cli_maven_check_internal.dependencies, CliMavenCheckCtx, .check = &cell->check, .list = index);
        }
        else if (EMBED_CALL(cli_maven_xml_name_internal.xml_by_name, CliMavenXmlNameCtx, .xml = &cell->xml,
                            .element = index, .name = "parent") &&
                 (element->parent == project))
        {
            EMBED_CALL(check_parent, MavenCheckCtx, .check = &cell->check, .index = index);
        }
        else if (EMBED_CALL(cli_maven_xml_name_internal.xml_by_name, CliMavenXmlNameCtx, .xml = &cell->xml,
                            .element = index, .name = "phase") &&
                 EMBED_CALL(cli_maven_xml_name_internal.xml_by_name, CliMavenXmlNameCtx, .xml = &cell->xml,
                            .element = (element->parent != CLI_XML_NONE) ? element->parent : index,
                            .name = "execution"))
        {
            EMBED_CALL(check_phase, MavenCheckCtx, .check = &cell->check, .index = index);
        }
    }
    g_platform_guard->buf_release(cell->xml.element, g_xml_owner);
    cell->xml = (CliXml){cell->xml.text, 0ULL, EMBED_NULL, 0u,         0u, EMBED_NULL, EMBED_NULL, 0u, 0u,
                         EMBED_NULL,     0u,   0u,         EMBED_NULL, 0u};
    g_platform_guard->buf_release(cell->model.name_at, g_maven_model_owner);
    cell->model = (CliMavenModel){EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u, 0u, EMBED_NULL, EMBED_NULL, 0u,
                                  0u,         0,          0,          EMBED_NULL, 0u, 0u};
}

void cli_maven_check(const CliMavenTextCtx *args)
{
    CliMavenCheckCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_xml_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    cli_maven_check_with(args, cell);
    g_platform_guard->buf_release(cell, g_xml_owner);
}
