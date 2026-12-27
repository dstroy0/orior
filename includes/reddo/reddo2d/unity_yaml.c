// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// unity_yaml.c: the read of a text file of Unity. The read takes one line at a time. The column of the first byte of a
// line closes each open map and list past it. The line then puts an item, a key, or both.
//
// A key with no value waits for the next line, which gives it a map, a list or a scalar. A flow map and a scalar in
// quotes take the lines up to their end. Each scan is a span or a find of the string calls.
//
// The shape is the shape of the read of XML (xml.c). It has a context of the read, a call for each part, and the count
// before the read. The open maps and lists stand on a stack in the cell, and thus no call calls itself
#include "unity_yaml_internal.h"

// the blanks of a line, and the bytes that end a plain word of a flow
static const char s_blanks[] = " \t\r";
static const char s_flow_ends[] = ",[]{}";

// the first three bytes of the line that begins a document, and the words of that line
static const char s_marker[] = "---";
static const char s_tag[] = "!u!";
static const char s_stripped[] = "stripped";

// The read of a text. It holds the line of the read and its number. It holds the place of the read in that line, and
// the place past its last byte that is no blank. `more` is 0 past the last line.
//
// `levels` is the count of the open maps and lists. `waits` is the node of a key or an item with no value yet, or
// REDDO2D_NONE. `least` is the least column of a line that gives that node a value. `refused` is the line of a refusal
typedef struct
{
    UnityYaml *yaml;
    StatementLine line;
    unsigned int number;
    unsigned int at;
    unsigned int end;
    int more;
    unsigned int levels;
    unsigned int waits;
    unsigned int least;
    unsigned int refused;
} YamlRead;

unsigned int yaml_bytes_counted(const char *text, unsigned int length, char byte)
{
    unsigned int count = 0u;
    unsigned int at = 0u;
    while (at < length)
    {
        const char *const found =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at, .cap = length - at, .byte = (embed_u8)byte);
        if (found == EMBED_NULL)
        {
            break;
        }
        count += 1u;
        // the byte lies inside the text
        at = (unsigned int)(found - text) + 1u;
    }
    return count;
}

// whether a `-` before a blank or before `end` stands at `at`, which begins an item of a list
static int yaml_dash_is(const char *text, unsigned int at, unsigned int end)
{
    return (at < end) && (text[at] == '-') && (((at + 1u) == end) || (text[at + 1u] == ' ') || (text[at + 1u] == '\t'));
}

// whether the line from `from` to `end` begins a document: `---`, and then a blank or the end
static int yaml_marker_is(const char *text, unsigned int from, unsigned int end)
{
    return yaml_begins(text, from, end, s_marker, 3u) &&
           (((from + 3u) == end) || (text[from + 3u] == ' ') || (text[from + 3u] == '\t'));
}

// Whether the line from `from` to `end` is a mark of a merge conflict: 7 bytes of one kind, then a blank or the end
static int yaml_conflict_is(const char *text, unsigned int from, unsigned int end)
{
    static const char *const s_conflicts[] = {"<<<<<<<", "=======", ">>>>>>>"};
    int conflict = 0;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        conflict = conflict || (yaml_begins(text, from, end, s_conflicts[at], 7u) &&
                                (((from + 7u) == end) || (text[from + 7u] == ' ')));
    }
    return conflict;
}

// The first `:` from `from` to `to` of `text` with a blank or `to` after it, which ends a key. REDDO2D_NONE where none
static unsigned int yaml_colon_found(const char *text, unsigned int from, unsigned int to)
{
    unsigned int at = from;
    while (at < to)
    {
        const char *const found =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text + at, .cap = to - at, .byte = ':');
        if (found == EMBED_NULL)
        {
            break;
        }
        // the colon lies inside the text
        const unsigned int place = (unsigned int)(found - text);
        if (((place + 1u) == to) || (text[place + 1u] == ' ') || (text[place + 1u] == '\t'))
        {
            return place;
        }
        at = place + 1u;
    }
    return REDDO2D_NONE;
}

// The quote that closes the scalar whose first byte after its open quote is at `from`, before `to`. Two single quotes
// are a quote of the scalar, and a `\` takes the byte after it. REDDO2D_NONE where the scalar does not close
static unsigned int yaml_quote_end(const char *text, unsigned int from, unsigned int to)
{
    const int single = (text[from - 1u] == '\'');
    unsigned int at = from;
    while (at < to)
    {
        // a span lies inside the text
        at += (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at, .cap = to - at,
                                       .other = single ? "'" : "\"\\");
        if (at >= to)
        {
            break;
        }
        const int twice = single && ((at + 1u) < to) && (text[at + 1u] == '\'');
        if (!twice && (text[at] != '\\'))
        {
            return at;
        }
        at += 2u;
    }
    return REDDO2D_NONE;
}

unsigned int unity_yaml_counted(const UnityYamlCfg *args)
{
    const char *const text = args->text;
    const unsigned int length = args->length;
    if (length > REDDO2D_FILE_BYTES)
    {
        return REDDO2D_TOO_LARGE;
    }
    if (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = length) != length)
    {
        return REDDO2D_NOT_TEXT;
    }
    // a text with no line that begins a document is one document, and its map has a node of its own
    UnityYamlCounts counts = {.nodes = 1u, .documents = 1u};
    for (unsigned int at = 0u; at < length;)
    {
        const StatementLine line = statement_line(text, length, at);
        // the bytes of the line lie inside the text
        unsigned int place = (unsigned int)(line.text - text);
        const unsigned int end = place + line.length;
        counts.documents += yaml_marker_is(text, at, end) ? 1u : 0u;
        // a line puts one key or one scalar, and one node for each dash before it
        counts.nodes += 1u;
        while (yaml_dash_is(text, place, end))
        {
            counts.nodes += 1u;
            place += 1u + yaml_spanned(text, place + 1u, end, s_blanks);
        }
        at = line.next;
    }
    // Each value of a flow comes after a bracket or a comma. The bytes of a scalar can hold them too, and the count is
    // then larger than the nodes
    counts.nodes += yaml_bytes_counted(text, length, ',') + yaml_bytes_counted(text, length, '{') +
                    yaml_bytes_counted(text, length, '[');
    *args->counts_out = counts;
    return REDDO2D_READ;
}

unsigned long long unity_yaml_bytes(const UnityYamlCfg *args)
{
    const UnityYamlCounts *const counts = args->counts;
    return ((unsigned long long)counts->documents * EMBED_SIZEOF(UnityYamlDocument)) +
           ((unsigned long long)counts->nodes * (EMBED_SIZEOF(UnityYamlNode) + EMBED_SIZEOF(UnityYamlLevel)));
}

void unity_yaml_laid(const UnityYamlCfg *args)
{
    UnityYaml *const yaml = args->yaml;
    const UnityYamlCounts *const counts = args->counts;
    // the documents hold 64 bits, and so they go first
    yaml->documents = (UnityYamlDocument *)args->cell;
    yaml->nodes = (UnityYamlNode *)(void *)(yaml->documents + counts->documents);
    yaml->levels = (UnityYamlLevel *)(void *)(yaml->nodes + counts->nodes);
    yaml->room = *counts;
    yaml->documents_count = 0u;
    yaml->nodes_count = 0u;
}

// the refusal `answer` at the line `number`
static unsigned int yaml_refused(YamlRead *read, unsigned int number, unsigned int answer)
{
    read->refused = number;
    return answer;
}

// the read put at the first byte of the line at `from` that is no blank
static void yaml_line_set(YamlRead *read, unsigned int from)
{
    read->line = statement_line(read->yaml->text, read->yaml->length, from);
    // the bytes of the line lie inside the text
    read->at = (unsigned int)(read->line.text - read->yaml->text);
    read->end = read->at + read->line.length;
}

// the read put on the next line: 1, or 0 where the text has no more
static int yaml_line_next(YamlRead *read)
{
    read->more = read->line.next < read->yaml->length;
    if (read->more)
    {
        read->number += 1u;
        yaml_line_set(read, read->line.next);
    }
    return read->more;
}

// the read put at `place`, on the line of the read or on a line after it
static void yaml_place_set(YamlRead *read, unsigned int place)
{
    while ((place >= read->line.next) && yaml_line_next(read))
    {
    }
    read->at = place;
}

// A scalar of no bytes put last in the table as a child of the open map or list, with the line of the read. The answer
// is its node, or REDDO2D_NONE where the table has no room
static unsigned int yaml_node_put(YamlRead *read)
{
    UnityYaml *const yaml = read->yaml;
    if (yaml->nodes_count >= yaml->room.nodes)
    {
        return REDDO2D_NONE;
    }
    const unsigned int place = yaml->nodes_count;
    yaml->nodes[place] = (UnityYamlNode){.type = UNITY_YAML_SCALAR, .next = place + 1u, .line = read->number};
    yaml->nodes_count += 1u;
    if (read->levels != 0u)
    {
        yaml->nodes[yaml->levels[read->levels - 1u].node].count += 1u;
    }
    return place;
}

// The node `node` opened as a map or a list of `type`, with the column `indent`. A node opens one time, and thus the
// levels have room for it
static void yaml_level_opened(YamlRead *read, unsigned int node, unsigned int type, unsigned int indent)
{
    read->yaml->nodes[node].type = type;
    read->yaml->levels[read->levels] = (UnityYamlLevel){.node = node, .indent = indent};
    read->levels += 1u;
}

// the last open map or list closed, its last child the last node
static void yaml_level_closed(YamlRead *read)
{
    read->levels -= 1u;
    read->yaml->nodes[read->yaml->levels[read->levels].node].next = read->yaml->nodes_count;
}

// Whether a key begins at the read, before `to`: a word, plain or in quotes, and a `:` after it. Its bytes go into the
// node `key`, and the place past its `:` into `past`
static int yaml_key_found(const YamlRead *read, unsigned int to, UnityYamlNode *key, unsigned int *past)
{
    const char *const text = read->yaml->text;
    const unsigned int at = read->at;
    if ((at >= to) || (text[at] == '{') || (text[at] == '['))
    {
        return 0;
    }
    const int quoted = (text[at] == '\'') || (text[at] == '"');
    const unsigned int close = quoted ? yaml_quote_end(text, at + 1u, to) : 0u;
    if (close == REDDO2D_NONE)
    {
        return 0;
    }
    const unsigned int after = close + 1u;
    const unsigned int colon =
        quoted ? (after + yaml_spanned(text, after, to, s_blanks)) : yaml_colon_found(text, at, to);
    if ((colon >= to) || (text[colon] != ':') || (colon == at))
    {
        return 0;
    }
    key->key_at = quoted ? (at + 1u) : at;
    // the blanks before the colon are not of the key
    key->key_length = quoted ? (close - at - 1u)
                             : (colon - at -
                                (unsigned int)EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = text + at,
                                                         .cap = colon - at, .other = s_blanks));
    *past = colon + 1u;
    return 1;
}

// The scalar in quotes at the read put into the node `node`, and the read put past its last quote. The answer is
// REDDO2D_READ, or REDDO2D_MARKUP at the line of its first quote
static unsigned int yaml_quoted_read(YamlRead *read, unsigned int node)
{
    const unsigned int from = read->at + 1u;
    const unsigned int close = yaml_quote_end(read->yaml->text, from, read->yaml->length);
    if (close == REDDO2D_NONE)
    {
        return yaml_refused(read, read->number, REDDO2D_MARKUP);
    }
    read->yaml->nodes[node].at = from;
    read->yaml->nodes[node].length = close - from;
    yaml_place_set(read, close + 1u);
    return REDDO2D_READ;
}

// The read put at the next byte of a flow that is no blank, over its line ends. 1, or 0 at the end of the text and at a
// merge conflict
static int yaml_flow_next(YamlRead *read)
{
    const char *const text = read->yaml->text;
    // the blanks at the end of a line are not before `end`
    read->at += yaml_spanned(text, read->at, read->end, s_blanks);
    while (read->at >= read->end)
    {
        if (!yaml_line_next(read) || yaml_conflict_is(text, read->line.at, read->end))
        {
            return 0;
        }
    }
    return 1;
}

// The plain scalar of a flow at the read put into the node `node`. It ends at a comma, at a bracket, or at the last
// byte before them that is no blank. The answer is 1, or 0 where the text ends first and for a scalar with a key in it
static int yaml_flow_plain_read(YamlRead *read, unsigned int node)
{
    const char *const text = read->yaml->text;
    const unsigned int from = read->at;
    unsigned int last = from;
    for (;;)
    {
        // a span lies inside the text
        const unsigned int stop =
            read->at + (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + read->at,
                                                .cap = read->end - read->at, .other = s_flow_ends);
        if (yaml_colon_found(text, read->at, stop) != REDDO2D_NONE)
        {
            return 0;
        }
        last = (stop == read->at)
                   ? last
                   : (stop - (unsigned int)EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = text + read->at,
                                                      .cap = stop - read->at, .other = s_blanks));
        const int whole = (stop < read->end);
        read->at = stop;
        if (whole)
        {
            break;
        }
        if (!yaml_flow_next(read))
        {
            return 0;
        }
    }
    read->yaml->nodes[node].at = from;
    read->yaml->nodes[node].length = last - from;
    return 1;
}

// The next element of the open flow map or list read, its key and then its value. A value that is a flow map or a flow
// list opens. `ended` is 1 where the element ends, and 0 where it opens. The answer is REDDO2D_READ, REDDO2D_MARKUP or
// REDDO2D_TABLE_FULL
static unsigned int yaml_flow_element_read(YamlRead *read, int map, int *ended)
{
    const char *const text = read->yaml->text;
    UnityYamlNode key = {0};
    if (map)
    {
        const int quoted = (text[read->at] == '\'') || (text[read->at] == '"');
        // the word of a plain key ends before the next comma or bracket, and a key stands on one line
        const unsigned int to =
            quoted ? read->end
                   : (read->at + (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + read->at,
                                                          .cap = read->end - read->at, .other = s_flow_ends));
        unsigned int past = 0u;
        if (!yaml_key_found(read, to, &key, &past))
        {
            return REDDO2D_MARKUP;
        }
        read->at = past;
    }
    const unsigned int number = read->number;
    if (!yaml_flow_next(read))
    {
        return REDDO2D_MARKUP;
    }
    const unsigned int node = yaml_node_put(read);
    if (node == REDDO2D_NONE)
    {
        return REDDO2D_TABLE_FULL;
    }
    UnityYamlNode *const put = &read->yaml->nodes[node];
    put->key_at = key.key_at;
    put->key_length = key.key_length;
    put->line = number;
    const char byte = text[read->at];
    *ended = (byte != '{') && (byte != '[');
    if (!*ended)
    {
        yaml_level_opened(read, node, (byte == '{') ? UNITY_YAML_MAP : UNITY_YAML_LIST, 0u);
        read->at += 1u;
        return REDDO2D_READ;
    }
    if ((byte == '\'') || (byte == '"'))
    {
        return yaml_quoted_read(read, node);
    }
    if (map && ((byte == ',') || (byte == '}')))
    {
        // a key with no value
        return REDDO2D_READ;
    }
    return (yaml_flow_plain_read(read, node) && (put->length != 0u)) ? REDDO2D_READ : REDDO2D_MARKUP;
}

// The flow map or the flow list at the read put into the node `node`, up to its last bracket. The answer is
// REDDO2D_READ, REDDO2D_TABLE_FULL, or REDDO2D_MARKUP at the line of its first bracket
static unsigned int yaml_flow_read(YamlRead *read, unsigned int node)
{
    const char *const text = read->yaml->text;
    const unsigned int number = read->number;
    const unsigned int bottom = read->levels;
    yaml_level_opened(read, node, (text[read->at] == '{') ? UNITY_YAML_MAP : UNITY_YAML_LIST, 0u);
    read->at += 1u;
    unsigned int answer = REDDO2D_READ;
    int ended = 0;
    while ((answer == REDDO2D_READ) && (read->levels > bottom))
    {
        if (!yaml_flow_next(read))
        {
            answer = REDDO2D_MARKUP;
            break;
        }
        const int map = (read->yaml->nodes[read->yaml->levels[read->levels - 1u].node].type == UNITY_YAML_MAP);
        const char byte = text[read->at];
        if (byte == (map ? '}' : ']'))
        {
            yaml_level_closed(read);
            read->at += 1u;
            ended = 1;
        }
        else if (ended)
        {
            // an element has a comma after it, or the bracket that closes its map or list
            answer = (byte == ',') ? REDDO2D_READ : REDDO2D_MARKUP;
            read->at += 1u;
            ended = 0;
        }
        else
        {
            answer = yaml_flow_element_read(read, map, &ended);
        }
    }
    // the line of a merge conflict is the line of its own mark
    const int conflict = yaml_conflict_is(text, read->line.at, read->end);
    return (answer == REDDO2D_READ) ? answer : yaml_refused(read, conflict ? read->number : number, answer);
}

// The plain scalar at the read put into the node `node`. Each line after it from the column `least` on goes on with it.
// The read is then on the line after it. The answer is REDDO2D_READ, or REDDO2D_MARKUP for a key on such a line
static unsigned int yaml_plain_read(YamlRead *read, unsigned int node, unsigned int least)
{
    UnityYamlNode *const put = &read->yaml->nodes[node];
    put->at = read->at;
    put->length = read->end - read->at;
    while (yaml_line_next(read) && ((read->at == read->end) || ((read->at - read->line.at) >= least)))
    {
        if (yaml_colon_found(read->yaml->text, read->at, read->end) != REDDO2D_NONE)
        {
            return yaml_refused(read, read->number, REDDO2D_MARKUP);
        }
        // an empty line counts where a line of the scalar comes after it
        put->length = (read->at == read->end) ? put->length : (read->end - put->at);
    }
    return REDDO2D_READ;
}

// Whether the value at the read is the mark of a block scalar: `|` or `>`, and then signs and digits. Unity writes none
static int yaml_block_is(const YamlRead *read)
{
    const char *const text = read->yaml->text;
    return ((text[read->at] == '|') || (text[read->at] == '>')) &&
           (yaml_spanned(text, read->at + 1u, read->end, "+-0123456789") == (read->end - read->at - 1u));
}

// The value at the read put into the node `node`, with the read on the line after it. `least` is the least column of
// its next lines. The answer is REDDO2D_READ or a refusal
static unsigned int yaml_value_read(YamlRead *read, unsigned int node, unsigned int least)
{
    const char byte = read->yaml->text[read->at];
    if (yaml_block_is(read))
    {
        return yaml_refused(read, read->number, REDDO2D_MARKUP);
    }
    const int flow = (byte == '{') || (byte == '[');
    if (!flow && (byte != '\'') && (byte != '"'))
    {
        return yaml_plain_read(read, node, least);
    }
    const unsigned int answer = flow ? yaml_flow_read(read, node) : yaml_quoted_read(read, node);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if (yaml_spanned(read->yaml->text, read->at, read->end, s_blanks) != (read->end - read->at))
    {
        return yaml_refused(read, read->number, REDDO2D_MARKUP);
    }
    (void)yaml_line_next(read);
    return REDDO2D_READ;
}

// Each open map and list closed, and the last document ended. Its node is the map of its fields
static void yaml_document_ended(YamlRead *read)
{
    UnityYaml *const yaml = read->yaml;
    while (read->levels != 0u)
    {
        yaml_level_closed(read);
    }
    read->waits = REDDO2D_NONE;
    if (yaml->documents_count == 0u)
    {
        return;
    }
    UnityYamlDocument *const document = &yaml->documents[yaml->documents_count - 1u];
    const int named = (document->class_id != 0u) && (yaml->nodes[document->node].count != 0u);
    // the one child of the map of a document is the map of its fields, and its key is the name of the class
    document->node += named ? 1u : 0u;
    UnityYamlNode *const node = &yaml->nodes[document->node];
    // a document with no field is an empty map
    node->type = ((node->type == UNITY_YAML_SCALAR) && (node->length == 0u)) ? UNITY_YAML_MAP : node->type;
}

// A document of the class 0 begun at the line of the read, with a node that waits for its map. The answer is
// REDDO2D_READ or REDDO2D_TABLE_FULL
static unsigned int yaml_document_begun(YamlRead *read)
{
    UnityYaml *const yaml = read->yaml;
    yaml_document_ended(read);
    const unsigned int node = (yaml->documents_count < yaml->room.documents) ? yaml_node_put(read) : REDDO2D_NONE;
    if (node == REDDO2D_NONE)
    {
        return yaml_refused(read, read->number, REDDO2D_TABLE_FULL);
    }
    yaml->documents[yaml->documents_count] = (UnityYamlDocument){.node = node, .line = read->number};
    yaml->documents_count += 1u;
    read->waits = node;
    read->least = 0u;
    return REDDO2D_READ;
}

// The line of the read, which begins a document, read into a new one: `--- !u!<class> &<file ID>`, and `stripped` for a
// stripped one. The answer is REDDO2D_READ or a refusal
static unsigned int yaml_marker_read(YamlRead *read)
{
    const char *const text = read->yaml->text;
    unsigned int answer = yaml_document_begun(read);
    unsigned int at = read->at + 3u;
    at += yaml_spanned(text, at, read->end, s_blanks);
    while ((answer == REDDO2D_READ) && (at < read->end))
    {
        UnityYamlDocument *const document = &read->yaml->documents[read->yaml->documents_count - 1u];
        // the word lies inside the line
        const StatementWord word = {.text = text + at,
                                    .length =
                                        (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text + at,
                                                                 .cap = read->end - at, .other = s_blanks)};
        if (yaml_begins(text, at, at + word.length, s_tag, 3u))
        {
            embed_i64 class_id = 0;
            answer = yaml_whole_read((StatementWord){.text = word.text + 3u, .length = word.length - 3u}, &class_id);
            answer = ((class_id < 0) || (class_id > (embed_i64)0xffffffffu)) ? REDDO2D_NUMBER : answer;
            // the class is from 0 to the greatest number of 32 bits
            document->class_id = (answer == REDDO2D_READ) ? (unsigned int)class_id : 0u;
        }
        else if (word.text[0] == '&')
        {
            answer = yaml_whole_read((StatementWord){.text = word.text + 1u, .length = word.length - 1u},
                                     &document->file_id);
        }
        else
        {
            document->stripped = statement_word_is(word, s_stripped) ? 1u : 0u;
            answer = (document->stripped != 0u) ? REDDO2D_READ : REDDO2D_MARKUP;
        }
        at += word.length;
        at += yaml_spanned(text, at, read->end, s_blanks);
    }
    if (answer != REDDO2D_READ)
    {
        return yaml_refused(read, read->number, answer);
    }
    (void)yaml_line_next(read);
    return REDDO2D_READ;
}

// The maps and the lists closed that the column `indent` of a line ends. `target` takes the node that the line gives a
// value, REDDO2D_NONE where the line goes on with an open map or list. The answer is 1, or 0 for a column that no open
// map or list has
static int yaml_indent_read(YamlRead *read, unsigned int indent, int dash, unsigned int *target)
{
    const UnityYaml *const yaml = read->yaml;
    const UnityYamlLevel *const top = (read->levels != 0u) ? &yaml->levels[read->levels - 1u] : EMBED_NULL;
    // the items of the list of a key can stand at the column of that key
    const int listed =
        dash && (top != EMBED_NULL) && (top->indent == indent) && (yaml->nodes[top->node].type == UNITY_YAML_MAP);
    *target = ((read->waits != REDDO2D_NONE) && ((indent >= read->least) || listed)) ? read->waits : REDDO2D_NONE;
    read->waits = REDDO2D_NONE;
    if (*target != REDDO2D_NONE)
    {
        return 1;
    }
    int same = 0;
    while ((read->levels != 0u) && !same)
    {
        const UnityYamlLevel level = yaml->levels[read->levels - 1u];
        const int list = (yaml->nodes[level.node].type == UNITY_YAML_LIST);
        same = (level.indent == indent) && (list == dash);
        if ((level.indent < indent) || ((level.indent == indent) && !same && !list))
        {
            break;
        }
        if (!same)
        {
            yaml_level_closed(read);
        }
    }
    return same;
}

// The line of the read put into the document that is open: its items, its key, and its value. The read is then on the
// line after them. The answer is REDDO2D_READ or a refusal
static unsigned int yaml_line_read(YamlRead *read)
{
    UnityYaml *const yaml = read->yaml;
    const char *const text = yaml->text;
    unsigned int target = REDDO2D_NONE;
    int dash = yaml_dash_is(text, read->at, read->end);
    if (!yaml_indent_read(read, read->at - read->line.at, dash, &target))
    {
        return yaml_refused(read, read->number, REDDO2D_MARKUP);
    }
    while (dash)
    {
        const unsigned int indent = read->at - read->line.at;
        if ((target != REDDO2D_NONE) && (read->levels == 0u))
        {
            // a document is a map
            return yaml_refused(read, read->number, REDDO2D_MARKUP);
        }
        if (target != REDDO2D_NONE)
        {
            yaml_level_opened(read, target, UNITY_YAML_LIST, indent);
        }
        target = yaml_node_put(read);
        if (target == REDDO2D_NONE)
        {
            return yaml_refused(read, read->number, REDDO2D_TABLE_FULL);
        }
        read->least = indent + 1u;
        read->at += 1u + yaml_spanned(text, read->at + 1u, read->end, s_blanks);
        dash = yaml_dash_is(text, read->at, read->end);
    }
    UnityYamlNode key = {0};
    unsigned int past = 0u;
    if (yaml_key_found(read, read->end, &key, &past))
    {
        const unsigned int indent = read->at - read->line.at;
        if (target != REDDO2D_NONE)
        {
            yaml_level_opened(read, target, UNITY_YAML_MAP, indent);
        }
        const UnityYamlDocument *const document = &yaml->documents[yaml->documents_count - 1u];
        if ((read->levels == 1u) && (document->class_id != 0u) && (yaml->nodes[document->node].count != 0u))
        {
            // the map of a document of a class has one key, the name of the class
            return yaml_refused(read, read->number, REDDO2D_MARKUP);
        }
        target = yaml_node_put(read);
        if (target == REDDO2D_NONE)
        {
            return yaml_refused(read, read->number, REDDO2D_TABLE_FULL);
        }
        yaml->nodes[target].key_at = key.key_at;
        yaml->nodes[target].key_length = key.key_length;
        read->least = indent + 1u;
        read->at = past + yaml_spanned(text, past, read->end, s_blanks);
    }
    else if ((target == REDDO2D_NONE) || ((read->levels == 0u) && (text[read->at] != '{')))
    {
        // a line of an open map has a key, and a document is a map
        return yaml_refused(read, read->number, REDDO2D_MARKUP);
    }
    if (read->at < read->end)
    {
        return yaml_value_read(read, target, read->least);
    }
    read->waits = target;
    (void)yaml_line_next(read);
    return REDDO2D_READ;
}

// the order of two documents by their file IDs, and of two with one file ID by their nodes, which is by their lines
static int yaml_document_order(const void *left, const void *right)
{
    const UnityYamlDocument *const one = (const UnityYamlDocument *)left;
    const UnityYamlDocument *const other = (const UnityYamlDocument *)right;
    if (one->file_id != other->file_id)
    {
        return (one->file_id < other->file_id) ? -1 : 1;
    }
    return (one->node < other->node) ? -1 : ((one->node > other->node) ? 1 : 0);
}

unsigned int unity_yaml_read(const UnityYamlCfg *args)
{
    UnityYaml *const yaml = args->yaml;
    yaml->text = args->text;
    yaml->length = args->length;
    YamlRead read = {.yaml = yaml, .number = 1u, .more = (args->length != 0u), .waits = REDDO2D_NONE};
    yaml_line_set(&read, 0u);
    unsigned int answer = REDDO2D_READ;
    while (read.more && (answer == REDDO2D_READ))
    {
        const unsigned int from = read.line.at;
        if ((read.at == read.end) || ((yaml->documents_count == 0u) && (args->text[from] == '%')))
        {
            // an empty line, or a line of the head of the file
            (void)yaml_line_next(&read);
        }
        else if (yaml_conflict_is(args->text, from, read.end))
        {
            answer = yaml_refused(&read, read.number, REDDO2D_MARKUP);
        }
        else if (yaml_marker_is(args->text, from, read.end))
        {
            answer = yaml_marker_read(&read);
        }
        else
        {
            answer = (yaml->documents_count == 0u) ? yaml_document_begun(&read) : REDDO2D_READ;
            answer = (answer == REDDO2D_READ) ? yaml_line_read(&read) : answer;
        }
    }
    yaml_document_ended(&read);
    if ((answer == REDDO2D_READ) &&
        (statement_sorted(yaml->documents, yaml->documents_count, EMBED_SIZEOF(UnityYamlDocument), yaml_document_order,
                          args->owner) == REDDO2D_NONE))
    {
        answer = REDDO2D_NO_CELL;
    }
    if (answer != REDDO2D_READ)
    {
        yaml->documents_count = 0u;
        yaml->nodes_count = 0u;
    }
    *args->line_out = read.refused;
    return answer;
}

unsigned int unity_yaml_document(const UnityYamlCfg *args)
{
    const UnityYaml *const yaml = args->yaml_read;
    unsigned int low = 0u;
    unsigned int high = yaml->documents_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = yaml->documents[middle].file_id < args->file_id;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    const int there = (low < yaml->documents_count) && (yaml->documents[low].file_id == args->file_id);
    return there ? low : REDDO2D_NONE;
}

unsigned int unity_yaml_member(const UnityYamlCfg *args)
{
    const UnityYaml *const yaml = args->yaml_read;
    if ((args->node == REDDO2D_NONE) || (yaml->nodes[args->node].type != UNITY_YAML_MAP))
    {
        return REDDO2D_NONE;
    }
    unsigned int child = args->node + 1u;
    for (unsigned int at = 0u; at < yaml->nodes[args->node].count; at += 1u)
    {
        const UnityYamlNode *const node = &yaml->nodes[child];
        if (statement_word_is((StatementWord){.text = yaml->text + node->key_at, .length = node->key_length},
                              args->key))
        {
            return child;
        }
        child = node->next;
    }
    return REDDO2D_NONE;
}

unsigned int unity_yaml_item(const UnityYamlCfg *args)
{
    const UnityYaml *const yaml = args->yaml_read;
    if ((args->node == REDDO2D_NONE) || (args->at >= yaml->nodes[args->node].count))
    {
        return REDDO2D_NONE;
    }
    unsigned int child = args->node + 1u;
    for (unsigned int at = 0u; at < args->at; at += 1u)
    {
        child = yaml->nodes[child].next;
    }
    return child;
}
