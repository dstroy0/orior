// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// review_comments.c: the table of a tree's review comments and the draft. A comment's id is a number one past the
// greatest of the tree's ids. Thus no two comments of a tree share one, across runs too. The texts of the
// comments lie in one table, each with its end. A delete builds the table again from the comments that stay
#include "review_comments.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// the key of the tree's comments in orior's folder, the tree's folder after it
#define COMMENTS_KEY "review:"
// the bytes of the largest text of a comment: its path, its line's text or its body, each with its end
#define COMMENTS_LARGER(one, other) (((one) > (other)) ? (one) : (other))
#define COMMENTS_FIELD COMMENTS_LARGER(COMMENTS_LARGER(PATH_MAX_LEN, CLI_COMMENTS_LINE), CLI_COMMENTS_DRAFT)

// A comment as the table holds it: its id, and where its path, its line's text and its body start in the texts. Then
// its line's number, and whether the reader resolved it
typedef struct
{
    char id[CLI_COMMENT_ID];
    unsigned int path_at;
    unsigned int text_at;
    unsigned int body_at;
    unsigned int line;
    int done;
} CommentRecord;

// The comments: the tree's folder, the comments and how many, the texts with the bytes in use, and the greatest id's
// number. Also how many times they changed. Then the draft: whether the reader writes one, its file's path, its line
// and the line's text, its body and the body's bytes
static struct
{
    char root[PATH_MAX_LEN];
    CommentRecord record[CLI_COMMENTS_MAX];
    unsigned int count;
    char text[CLI_COMMENTS_TEXT];
    unsigned int used;
    unsigned long long greatest;
    unsigned long long changes;
    int drafting;
    char draft_path[PATH_MAX_LEN];
    unsigned int draft_line;
    char draft_text[CLI_COMMENTS_LINE];
    char draft_body[CLI_COMMENTS_DRAFT];
    unsigned int draft_length;
} s_comments;

typedef struct
{
    const char *src;
    unsigned long long length;
    unsigned int *at_out;
    const char *json;
    const CfgJsonToken *tokens;
    unsigned int token;
    const char *name;
    char *out;
    unsigned long long capacity;
} CommentsCtx;

// `length` bytes of `src` put at the end of the texts with an end after them, their place into `at_out`: 1, or 0 where
// the texts have no room
EMBED_INLINE int comments_text_put(const CommentsCtx *args)
{
    if ((args->length + 1ULL) > (unsigned long long)(CLI_COMMENTS_TEXT - s_comments.used))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_comments.text + s_comments.used, .src = args->src, .bytes = args->length});
    s_comments.text[s_comments.used + args->length] = '\0';
    *args->at_out = s_comments.used;
    // the length fits the texts, whose bytes an unsigned int counts
    s_comments.used += (unsigned int)args->length + 1u;
    return 1;
}

// the key of the tree's comments into `out`, sized for `capacity`: 1, or 0 where it does not fit or the table has no
// tree
EMBED_INLINE int comments_key(const CommentsCtx *args)
{
    VerbaLinea keyed = {args->out, args->capacity, 0ULL};
    mmgr_line_put(&keyed, COMMENTS_KEY);
    mmgr_line_put(&keyed, s_comments.root);
    return (s_comments.root[0] != '\0') && (mmgr_line_finish(&keyed) != 0ULL);
}

// The comments saved in orior's folder as a JSON array, each an object of its id, path, line, text, body and done. A
// save that the folder refuses leaves the comments as they are, for the next change to save
static void comments_saved(void)
{
    // each change saves, and thus the count of changes moves here
    s_comments.changes += 1ULL;
    char key[PATH_MAX_LEN + EMBED_SIZEOF(COMMENTS_KEY)];
    char folder[PATH_MAX_LEN];
    // a byte of a text becomes at most six in its JSON, and each comment's names and marks take fewer than 128
    const unsigned long long bytes = (6ULL * s_comments.used) + (128ULL * s_comments.count) + 8ULL;
    char *const json_text = g_platform_guard->temporary_buf_alloc(bytes, g_git_owner);
    if ((json_text == EMBED_NULL) ||
        !EMBED_CALL(comments_key, CommentsCtx, .out = key, .capacity = EMBED_SIZEOF(key)) ||
        !EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        g_platform_guard->buf_release(json_text, g_git_owner);
        return;
    }
    VerbaLinea json = {json_text, bytes, 0ULL};
    mmgr_line_ch(&json, '[');
    for (unsigned int at = 0u; at < s_comments.count; at += 1u)
    {
        const CommentRecord *const record = &s_comments.record[at];
        static const char *const s_names[4] = {"{\"id\":", ",\"path\":", ",\"text\":", ",\"body\":"};
        const char *const texts[4] = {record->id, s_comments.text + record->path_at, s_comments.text + record->text_at,
                                      s_comments.text + record->body_at};
        mmgr_line_put(&json, (at != 0u) ? "," : "");
        for (unsigned int part = 0u; part < 4u; part += 1u)
        {
            mmgr_line_put(&json, s_names[part]);
            EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &json, .text = texts[part],
                       .length = cellul.len(&(CatenaFinitaCfg){.src = texts[part], .cap = CLI_COMMENTS_TEXT}));
        }
        mmgr_line_put(&json, ",\"line\":");
        mmgr_line_decimal(&json, record->line, 1u);
        mmgr_line_put(&json, record->done ? ",\"done\":true}" : ",\"done\":false}");
    }
    mmgr_line_ch(&json, ']');
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (mmgr_line_finish(&json) != 0ULL)
    {
        (void)state_value_save(&(StateValueCfg){.folder = folder, .key = key, .value = json_text, .err_msg = &err_msg});
    }
    g_platform_guard->buf_release(json_text, g_git_owner);
}

// the string member `name` of the object `token` into `out`, sized for `capacity`: 1, or 0 where it has none
EMBED_INLINE int comments_member(const CommentsCtx *args)
{
    const unsigned int value = cfg_json_member(args->json, args->tokens, args->token, args->name);
    return (value != 0u) && (args->tokens[value].type == CFG_JSON_STRING) &&
           cfg_json_string(args->json, &args->tokens[value], args->out, args->capacity);
}

// The comments read from `length` bytes of the saved JSON `src`. A comment that does not read, or does not fit,
// stays out
EMBED_INLINE void comments_read(const CommentsCtx *args)
{
    const unsigned int count =
        EMBED_CALL(json_tree_text.json_tokens_count, JsonTreeTextCfg, .text = args->src, .size = args->length) + 1u;
    CfgJsonToken *const tokens =
        g_platform_guard->temporary_buf_alloc((unsigned long long)count * EMBED_SIZEOF(CfgJsonToken), g_git_owner);
    CfgJsonParse parse;
    // a saved text is far below what an embed_word counts
    if ((tokens == EMBED_NULL) ||
        !cfg_json_parse_metadata(args->src, (embed_word)args->length, tokens, count, &parse) ||
        (tokens[0].type != CFG_JSON_ARRAY))
    {
        g_platform_guard->buf_release(tokens, g_git_owner);
        return;
    }
    char *const value = g_platform_guard->temporary_buf_alloc(COMMENTS_FIELD, g_git_owner);
    unsigned int token = 1u;
    for (unsigned int each = 0u; (value != EMBED_NULL) && (each < tokens[0].count); each += 1u)
    {
        CommentRecord record = {.done = 0};
        const unsigned int line = cfg_json_member(args->src, tokens, token, "line");
        const unsigned int done = cfg_json_member(args->src, tokens, token, "done");
        unsigned long long number = 0ULL;
        int read = (s_comments.count < CLI_COMMENTS_MAX) && (tokens[token].type == CFG_JSON_OBJECT) &&
                   EMBED_CALL(comments_member, CommentsCtx, .json = args->src, .tokens = tokens, .token = token,
                              .name = "id", .out = record.id, .capacity = EMBED_SIZEOF(record.id)) &&
                   (line != 0u) && cfg_json_unsigned(args->src, &tokens[line], &number) && (number <= 0xffffffffULL);
        // the number is within an unsigned int
        record.line = (unsigned int)number;
        record.done = (done != 0u) && (tokens[done].type == CFG_JSON_TRUE);
        static const char *const s_names[3] = {"path", "text", "body"};
        unsigned int *const places[3] = {&record.path_at, &record.text_at, &record.body_at};
        const unsigned int used = s_comments.used;
        for (unsigned int part = 0u; read && (part < 3u); part += 1u)
        {
            read = EMBED_CALL(comments_member, CommentsCtx, .json = args->src, .tokens = tokens, .token = token,
                              .name = s_names[part], .out = value, .capacity = COMMENTS_FIELD) &&
                   EMBED_CALL(comments_text_put, CommentsCtx, .src = value,
                              .length = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = COMMENTS_FIELD}),
                              .at_out = places[part]);
        }
        if (read)
        {
            // the id is the letter c and a number, and the greatest number names the next id
            unsigned long long id_number = 0ULL;
            for (unsigned int at = 1u; (record.id[at] >= '0') && (record.id[at] <= '9'); at += 1u)
            {
                id_number = (id_number * 10ULL) + (unsigned long long)(record.id[at] - '0');
            }
            s_comments.greatest = (id_number > s_comments.greatest) ? id_number : s_comments.greatest;
            s_comments.record[s_comments.count] = record;
            s_comments.count += 1u;
        }
        else
        {
            s_comments.used = used;
        }
        token = tokens[token].next;
    }
    g_platform_guard->buf_release(value, g_git_owner);
    g_platform_guard->buf_release(tokens, g_git_owner);
}

void cli_comments_begin(const CliCommentsCfg *args)
{
    s_comments.count = 0u;
    s_comments.used = 0u;
    s_comments.greatest = 0ULL;
    s_comments.drafting = 0;
    s_comments.changes += 1ULL;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_comments.root,
                                         .src = (args->root != EMBED_NULL) ? args->root : "",
                                         .cap = EMBED_SIZEOF(s_comments.root)});
    char key[PATH_MAX_LEN + EMBED_SIZEOF(COMMENTS_KEY)];
    if ((args->entries == EMBED_NULL) ||
        !EMBED_CALL(comments_key, CommentsCtx, .out = key, .capacity = EMBED_SIZEOF(key)))
    {
        return;
    }
    // the saved text copied out of the entries for this call alone: a cell of the temporary tier
    const unsigned long long size = state_entry_size(&(StateEntryCfg){.entries = args->entries, .key = key});
    char *const text = (size != 0ULL) ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_git_owner) : EMBED_NULL;
    const char *const saved = (text != EMBED_NULL)
                                  ? state_entry_value(&(StateEntryCfg){
                                        .entries = args->entries, .key = key, .out = text, .capacity = size + 1ULL})
                                  : EMBED_NULL;
    if (saved != EMBED_NULL)
    {
        EMBED_CALL(comments_read, CommentsCtx, .src = saved,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = saved, .cap = size + 1ULL}));
    }
    g_platform_guard->buf_release(text, g_git_owner);
}

unsigned int cli_comments_count(const CliCommentsCfg *args)
{
    (void)args;
    return s_comments.count;
}

int cli_comments_at(const CliCommentsCfg *args)
{
    if (args->at >= s_comments.count)
    {
        return 0;
    }
    const CommentRecord *const record = &s_comments.record[args->at];
    memor.cpy(&(MemoriaCfg){.dst = args->comment_out->id, .src = record->id, .bytes = EMBED_SIZEOF(record->id)});
    args->comment_out->path = s_comments.text + record->path_at;
    args->comment_out->text = s_comments.text + record->text_at;
    args->comment_out->body = s_comments.text + record->body_at;
    args->comment_out->line = record->line;
    args->comment_out->done = record->done;
    return 1;
}

unsigned int cli_comments_find(const CliCommentsCfg *args)
{
    for (unsigned int at = 0u; (args->id != EMBED_NULL) && (at < s_comments.count); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_comments.record[at].id, .other = args->id, .cap = CLI_COMMENT_ID}))
        {
            return at;
        }
    }
    return CLI_COMMENTS_NONE;
}

int cli_comments_add(const CliCommentsCfg *args)
{
    CommentRecord record = {.line = args->line, .done = 0};
    const unsigned int used = s_comments.used;
    const char *const texts[3] = {args->path, args->text, args->body};
    unsigned int *const places[3] = {&record.path_at, &record.text_at, &record.body_at};
    int fits = s_comments.count < CLI_COMMENTS_MAX;
    for (unsigned int part = 0u; fits && (part < 3u); part += 1u)
    {
        fits = EMBED_CALL(comments_text_put, CommentsCtx, .src = texts[part],
                          .length = cellul.len(&(CatenaFinitaCfg){.src = texts[part], .cap = COMMENTS_FIELD}),
                          .at_out = places[part]);
    }
    if (!fits)
    {
        s_comments.used = used;
        mmgr_line_put(args->err_msg, command_line_message("review-comments.no-room"));
        return 0;
    }
    s_comments.greatest += 1ULL;
    VerbaLinea id = {record.id, EMBED_SIZEOF(record.id), 0ULL};
    mmgr_line_ch(&id, 'c');
    mmgr_line_decimal(&id, s_comments.greatest, 1u);
    (void)mmgr_line_finish(&id);
    s_comments.record[s_comments.count] = record;
    s_comments.count += 1u;
    comments_saved();
    return 1;
}

int cli_comments_resolve(const CliCommentsCfg *args)
{
    const unsigned int at = cli_comments_find(args);
    if (at == CLI_COMMENTS_NONE)
    {
        return 0;
    }
    s_comments.record[at].done = args->done;
    comments_saved();
    return 1;
}

int cli_comments_delete(const CliCommentsCfg *args)
{
    const unsigned int at = cli_comments_find(args);
    if (at == CLI_COMMENTS_NONE)
    {
        return 0;
    }
    // The texts of the comments that stay, built again from their start. Each moves down to the next free byte, which
    // is never after it
    for (unsigned int each = at; (each + 1u) < s_comments.count; each += 1u)
    {
        s_comments.record[each] = s_comments.record[each + 1u];
    }
    s_comments.count -= 1u;
    unsigned int used = 0u;
    for (unsigned int each = 0u; each < s_comments.count; each += 1u)
    {
        unsigned int *const places[3] = {&s_comments.record[each].path_at, &s_comments.record[each].text_at,
                                         &s_comments.record[each].body_at};
        for (unsigned int part = 0u; part < 3u; part += 1u)
        {
            const char *const from = s_comments.text + *places[part];
            const unsigned int length =
                (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = from, .cap = CLI_COMMENTS_TEXT}) + 1u;
            memor.move_down(&(MemoriaCfg){.dst = s_comments.text + used, .src = from, .bytes = length});
            *places[part] = used;
            used += length;
        }
    }
    s_comments.used = used;
    comments_saved();
    return 1;
}

int cli_comments_anchor(const CliCommentsCfg *args)
{
    if (args->at >= s_comments.count)
    {
        return 0;
    }
    const CommentRecord *const record = &s_comments.record[args->at];
    const char *const text = s_comments.text + record->text_at;
    const unsigned long long text_length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_COMMENTS_TEXT});
    unsigned int best = CLI_COMMENTS_NONE;
    unsigned int best_apart = CLI_COMMENTS_NONE;
    // the line count is far below what an unsigned int counts
    const unsigned int count = (unsigned int)args->length;
    for (unsigned int line = 0u; line < count; line += 1u)
    {
        const unsigned int apart = (line > record->line) ? (line - record->line) : (record->line - line);
        if ((args->lengths[line] == text_length) && (apart < best_apart) &&
            (memor.cmp(&(MemoriaCfg){.src = args->lines[line], .other = text, .bytes = text_length}) == 0))
        {
            best = line;
            best_apart = apart;
        }
    }
    if (best != CLI_COMMENTS_NONE)
    {
        *args->line_out = best;
        return 1;
    }
    *args->line_out = ((count != 0u) && (record->line >= count)) ? (count - 1u) : record->line;
    return 0;
}

int cli_comments_anchored(const CliCommentsCfg *args)
{
    if (args->at >= s_comments.count)
    {
        return 0;
    }
    const CommentRecord *const record = &s_comments.record[args->at];
    char full[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    unsigned long long size = 0ULL;
    *args->line_out = record->line;
    const unsigned char *const bytes =
        EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = args->root,
                   .relative = s_comments.text + record->path_at, .joined = full, .err_msg = &err_msg)
            ? EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full, .size_pointer = &size,
                         .owner = g_git_owner)
            : EMBED_NULL;
    if (bytes == EMBED_NULL)
    {
        return 0;
    }
    unsigned int lines = 1u;
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        lines += (bytes[at] == '\n') ? 1u : 0u;
    }
    const char **const starts = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)lines * (EMBED_SIZEOF(char *) + EMBED_SIZEOF(unsigned long long)), g_git_owner);
    int anchored = 0;
    if (starts != EMBED_NULL)
    {
        unsigned long long *const lengths = (unsigned long long *)(void *)(starts + lines);
        // the file's bytes are its text, and the last line stops at the text's end
        const char *const text = (const char *)bytes;
        unsigned int count = 0u;
        for (unsigned long long at = 0ULL; count < lines;)
        {
            const TextLine line = EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = text, .at = at, .size = size);
            starts[count] = text + at;
            lengths[count] = line.cut - at;
            count += 1u;
            if (line.stop == size)
            {
                break;
            }
            at = line.next;
        }
        anchored = cli_comments_anchor(&(CliCommentsCfg){
            .at = args->at, .lines = starts, .lengths = lengths, .length = count, .line_out = args->line_out});
    }
    g_platform_guard->buf_release((void *)starts, g_git_owner);
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_git_owner);
    return anchored;
}

void cli_comments_draft_begin(const CliCommentsCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = s_comments.draft_path, .src = args->path, .cap = EMBED_SIZEOF(s_comments.draft_path)});
    VerbaLinea text = {s_comments.draft_text, EMBED_SIZEOF(s_comments.draft_text), 0ULL};
    mmgr_line_put_n(&text, args->text, args->length);
    (void)mmgr_line_finish(&text);
    s_comments.draft_line = args->line;
    s_comments.draft_length = 0u;
    s_comments.draft_body[0] = '\0';
    s_comments.drafting = 1;
}

void cli_comments_draft_type(const CliCommentsCfg *args)
{
    if (!s_comments.drafting || ((args->length + 1ULL) > (CLI_COMMENTS_DRAFT - s_comments.draft_length)))
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){
        .dst = s_comments.draft_body + s_comments.draft_length, .src = args->text, .bytes = args->length});
    // the length fits the draft, whose bytes an unsigned int counts
    s_comments.draft_length += (unsigned int)args->length;
    s_comments.draft_body[s_comments.draft_length] = '\0';
}

int cli_comments_draft_key(const CliCommentsCfg *args)
{
    if (!s_comments.drafting)
    {
        return 0;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Enter", .cap = 16ULL}))
    {
        cli_comments_draft_type(&(CliCommentsCfg){.text = "\n", .length = 1ULL});
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Backspace", .cap = 16ULL}))
    {
        // the last character goes, each byte that continues it with it
        while ((s_comments.draft_length != 0u) &&
               ((s_comments.draft_body[s_comments.draft_length - 1u] & 0xc0) == 0x80))
        {
            s_comments.draft_length -= 1u;
        }
        s_comments.draft_length -= (s_comments.draft_length != 0u) ? 1u : 0u;
        s_comments.draft_body[s_comments.draft_length] = '\0';
        return 1;
    }
    return 0;
}

int cli_comments_draft_keep(const CliCommentsCfg *args)
{
    if (!s_comments.drafting || (s_comments.draft_length == 0u))
    {
        mmgr_line_put(args->err_msg, command_line_message("review-comments.empty"));
        return 0;
    }
    if (!cli_comments_add(&(CliCommentsCfg){.path = s_comments.draft_path,
                                            .line = s_comments.draft_line,
                                            .text = s_comments.draft_text,
                                            .body = s_comments.draft_body,
                                            .err_msg = args->err_msg}))
    {
        return 0;
    }
    s_comments.drafting = 0;
    return 1;
}

void cli_comments_draft_drop(const CliCommentsCfg *args)
{
    (void)args;
    s_comments.drafting = 0;
}

int cli_comments_draft(const CliCommentsCfg *args)
{
    if (!s_comments.drafting)
    {
        return 0;
    }
    args->comment_out->id[0] = '\0';
    args->comment_out->path = s_comments.draft_path;
    args->comment_out->text = s_comments.draft_text;
    args->comment_out->body = s_comments.draft_body;
    args->comment_out->line = s_comments.draft_line;
    args->comment_out->done = 0;
    *args->length_out = s_comments.draft_length;
    return 1;
}

unsigned long long cli_comments_changes(const CliCommentsCfg *args)
{
    (void)args;
    return s_comments.changes;
}
