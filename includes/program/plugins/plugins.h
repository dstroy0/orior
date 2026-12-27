// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plugins.h: plugins, what the window takes in from outside its own code. The file plugins.c finds and reads them. The
// file plugins_draft.c writes one from a few answers, and plugins_text.c lays one out and creates it. A language plugin
// is a folder named by its id. The folder contains plugin.json, with these members:
//
//   id, name, version       The plugin's own name for itself, the name it shows, and its version.
//
//   type                    "language", "tool" or "script". The validation reads a tool plugin. A script plugin has
//                           code of its own: the file that `main` names beside plugin.json, or plugin.js where `main`
//                           names none. `api` names the form of orior's calls that the code uses.
//
//   extensions              The file extensions that the plugin opens, without the dot.
//
//   names                   The whole names of the files that the plugin opens, where it has any.
//
//   each                    { folder, table, unless, except }. The plugin makes a language for each folder of
//                           `folder` in the tree that holds `table`. `{name}` in it is the folder's name. The
//                           language `<id>:<name>` opens the folder's name as an extension.
//
//   comments                { line, block: [open, close] }. The plugin leaves out a member where it has none.
//
//   pairs, quotes           The brackets that the plugin closes and the quotes that it pairs.
//
//   indentAfter             A pattern at the end of a line. The next line goes one level deeper.
//
//   delimiters              { extension: characters } for each extension whose files are tables. The first character
//                           divides a line into fields. The second character, where it is present, encloses a field.
//                           The view puts each field at its column.
//
//   grammar                 Lists of words by name, and the tokenizer that the highlighter reads. A pattern is a
//                           string, or { pattern, flags } where it takes flags. A list can come from a table of the
//                           tree, and a pattern can be the words of a list (plugins_grammar_resolved).
//
//   hovers                  A word and the text that a hover on it shows, where the plugin has any.
//
//   snippets                { label, body } for the completion list. `${1:name}` is a stop in a body.
//
//   reads, writes           The patterns of the tree's files that a script plugin reads and writes. `*` is any
//                           characters but `/`, and `**` is any folders. `reaches` holds the hosts that the plugin
//                           reaches on the network, and `*.` before a host means any host under it. `secrets` holds
//                           the keys of the secrets that the plugin keeps in the system's keychain, and `*` is every
//                           key. The plugin gets only these, and only after the reader permits it.
//
// The plugins that come with orior are under ui/plugins, and the build puts them into the program (plugins_bundled.c,
// from bundle/plugins_bundle.c). The reader's plugins are under `plugins/` in orior's own folder. A reader's plugin
// takes the place of the plugin of the same id that comes with orior.
//
// The generator writes a language plugin from a few answers. The answers give a name, the extensions, the comment
// marks of a line and a block, the keywords, types and constants, and the quotes. With a plugin to start from, the
// generator copies that plugin's grammar and changes what the answers name. Beside plugin.json it writes a sample file
// in the new language to open and try
#ifndef PLUGINS_H
#define PLUGINS_H
#include "../../base/pool/pool.h"
#include "../../graphics/font/font_line.h"
#include "../../graphics/font/font_program.h"
#include "../../text/json_tree/json_tree.h"
#include "embed_dispatch_layout.h"

typedef struct PluginsIdCfg PluginsIdCfg;
typedef struct PluginsErrMsgCfg PluginsErrMsgCfg;
typedef struct PluginsErrMsgJsonCfg PluginsErrMsgJsonCfg;
typedef struct PluginsErrMsgJsonSpecCfg PluginsErrMsgJsonSpecCfg;
typedef struct PluginsJsonCfg PluginsJsonCfg;
typedef struct PluginsErrMsgJsonSpecTypeCfg PluginsErrMsgJsonSpecTypeCfg;
typedef struct PluginsIdKeyCfg PluginsIdKeyCfg;
typedef struct PluginsLanguagesPathCfg PluginsLanguagesPathCfg;
typedef struct PluginsGrammarOfCfg PluginsGrammarOfCfg;
typedef struct PluginsJsonOutCfg PluginsJsonOutCfg;
typedef struct PluginsJsonWriteCfg PluginsJsonWriteCfg;
typedef struct PluginsEachCfg PluginsEachCfg;
typedef struct PluginsIdEachCfg PluginsIdEachCfg;
typedef struct PluginColorCfg PluginColorCfg;
typedef struct PluginsEachIdCfg PluginsEachIdCfg;
typedef struct PluginIdCfg PluginIdCfg;
typedef struct PluginsIdNameValueCfg PluginsIdNameValueCfg;
typedef struct PluginsIdNameCfg PluginsIdNameCfg;
typedef struct PluginsRootCfg PluginsRootCfg;
typedef struct PluginsTreeCfg PluginsTreeCfg;
typedef struct PluginsSettingsOfCfg PluginsSettingsOfCfg;
typedef struct PluginsSettingCfg PluginsSettingCfg;
typedef struct PluginsSettingSetCfg PluginsSettingSetCfg;

// the max keys of extensions, names and paths the languages contain, and the max plugins the reader installs
#define LANGUAGE_PAIRS 4096u
#define USER_PLUGINS 1024u
// the max languages with a grammar, and the max bytes of a directive's mark
#define LANGUAGE_GRAMMARS 1024u
#define LANGUAGE_MARK_MAX 16u

// The grammar of one language as the caller reads it. The record holds the language's id, and the key of the grammar
// in the colorer. It also holds whether the tokens name a declaration. The last two members are the marks at the start
// of a directive's line and of its next line, empty for none
typedef struct
{
    char id[NAME_MAX_LEN];
    char key[NAME_MAX_LEN];
    int declares;
    char directive_mark[LANGUAGE_MARK_MAX];
    char directive_continued[LANGUAGE_MARK_MAX];
} LanguageGrammar;

// the bytes for a plugin's text and for its sample, as the generator writes a plugin
#define PLUGIN_TEXT_CAPACITY (1ULL << 20u)

// A plugin that comes with orior: its id, and the text of its plugin.json, `size` bytes. The record also holds the code
// of a script plugin, `code_size` bytes, EMBED_NULL for a plugin with no code
typedef struct
{
    const char *id;
    const unsigned char *text;
    unsigned long long size;
    const unsigned char *code;
    unsigned long long code_size;
} Bundled;

// the plugins in the program, in the order of their ids (plugins_bundled.c, which the build writes)
const Bundled *bundled_plugins(void);
unsigned int bundled_plugins_count(void);

// A plugin as found: its id, and where it came from, "bundled" or "user". The record holds the folder of a reader's
// own, EMBED_NULL for one that comes with orior, and the text of its plugin.json. `json` is the tree of its settings
// and `root` its root, as the plugins module keeps them in memory. `json` is EMBED_NULL where the text is no JSON. A
// reader reads the tree and does not read the text again (plugins_settings.c)
typedef struct
{
    const char *id;
    const char *source;
    const char *folder;
    const char *text;
    unsigned long long size;
    const Json *json;
    unsigned int root;
} Plugin;

typedef struct
{
    void *context;
    const Plugin *plugin;
} EachPluginCfg;

// every plugin passed to `each`: those that come with orior, then the reader's, each in the order of its id. Each one
// comes from the settings the plugins module keeps, with its tree
void plugins_plugins_each(const PluginsEachCfg *args);
// every plugin passed to `each` as its file holds it, the reader's read from their folder, with no tree. Only the
// build of the settings walks the files (plugins.c)
void plugins_files_each(const PluginsEachCfg *args);

// The settings of the plugins (plugins_settings.c). The plugins module reads each plugin's plugin.json once into a tree
// and keeps it in memory. A reader gets the tree and reaches a setting by its dotted key, as `comments.line` or
// `comments.block.0`. A key part that is a number reaches the item at that place of an array. A member name can carry
// dots, as `palette.keyword.control`, and the longest member name that fits wins.
//
// A change of a setting changes the kept tree in place. A change under the reader's plugins folder reads every plugin
// again.
//
// every plugin passed to `each` from the kept settings, as plugins_plugins_each passes them
void plugins_settings_each(const PluginsEachCfg *args);
// the last plugin of the id `id` passed to `each`. The reader's own takes the place of one that comes with orior. A
// language that a plugin makes for a folder has the id `<plugin>:<folder>`, and it gets its plugin. 1, or 0 where no
// plugin of the id is
int plugins_settings_of(const PluginsSettingsOfCfg *args);
// the node of `json` that the dotted key `key` reaches from the node `node`: the node, or JSON_NONE where the key
// reaches none
unsigned int plugins_setting(const PluginsSettingCfg *args);
// the member `name` made the string `value`, in place of the value it had. The member is in the object that the dotted
// key `object` reaches in the kept settings of the plugin `id`. 1, or 0 where no plugin of the id is, the key reaches
// no object, or the tree has no room
int plugins_setting_set(const PluginsSettingSetCfg *args);
// every plugin's settings read again from its plugin.json, the kept ones given back; and every kept one given back as
// the program ends
void plugins_settings_changed(void);
void plugins_settings_end(void);
// The language that each extension, whole name and pattern of paths opens as. The call reads it again from the
// language plugins into the table of the plugins module. A reader's plugin takes the place of one that comes with
// orior. The next call of plugins_language_for reads the new table.
//
// The watch makes the reader's plugins folder where it is absent, and keeps it open from the window's start to its
// end. A change under the folder reads the table again on the watch's thread. The last call gives back the table as
// the program ends
void plugins_languages_changed(void);
void plugins_watch_start(void);
void plugins_languages_end(void);
// the grammar of the language plugin `id` stored for the colorer under `plugin:<id>`, with its key in `key`, sized for
// NAME_MAX_LEN. The grammar comes from the kept settings of the plugin of that id. The call stores it again only
// where the whole grammar changed since the last store. 1, or 0 with why given (plugins_grammar.c)
int plugins_grammar_store(const PluginsIdKeyCfg *args);
// One color of a language plugin's palette: the name of the token that it colors, as the grammar names tokens. The
// value is as the plugin writes it, `#rrggbbaa`. The alpha is the token's luminosity over the editor's ground
struct PluginColorCfg
{
    void *context;
    const char *name;
    const char *value;
};
typedef void (*PluginColorEach)(const PluginColorCfg *args);
// each color of the palette of the language plugin `id` passed to `each` with `context`, in the order of the plugin.
// The reader's copy of a plugin that comes with orior takes its place. 1 where a plugin of the id has a palette, else
// 0 (plugins_palette.c)
int plugins_palette_each(const PluginsIdEachCfg *args);
struct PluginIdCfg
{
    void *context;
    const char *id;
};
typedef void (*PluginIdEach)(const PluginIdCfg *args);
// the id of each plugin with a palette passed to `each` with `context`, in the order of the plugins. A reader's plugin
// that takes the place of one that comes with orior comes after it (plugins_palette.c)
void plugins_palettes_each(const PluginsEachIdCfg *args);
// the color `name` of the palette of the plugin `id` made `value`. The call then writes the plugin's whole plugin.json
// into a folder of the id under the reader's plugins folder. That file takes the place of the one that comes with
// orior. 1, or 0 where no plugin of the id has a palette or the write fails (plugins_palette.c)
int plugins_palette_set(const PluginsIdNameValueCfg *args);
// the language that the file at `path` opens as, from the table of the plugins module, into `id_out`, sized for
// NAME_MAX_LEN. The whole name comes first where a plugin names it, then a plugin's pattern of paths. The
// extension comes last. 1, or 0 where none fits. The first call reads the table from the plugins
int plugins_language_for(const PluginsLanguagesPathCfg *args);
// the grammar of the language that the file at `path` opens as, or of the language `id`, into the record
// `grammar_out` (LanguageGrammar). Where `store` is 1, the grammar goes to the colorer at the first ask, and the
// plugins module records that it went. 1, or 0 where the language has no grammar or the colorer refuses it
int plugins_grammar_of(const PluginsGrammarOfCfg *args);
// the tree that holds a plugin's tables, as the window opens it. The second call writes that tree into `tree`, sized
// for PATH_MAX_LEN: 1, or 0 where no tree is open (plugins_tables.c)
void plugins_set_tree(const PluginsRootCfg *args);
int plugins_tree(const PluginsTreeCfg *args);
// The grammar at `grammar` in `json` made whole into `out` as JSON, before the colorer stores it. 1, or 0 with why
// given (plugins_tables.c).
//
// A table of the tree `tree` fills a word list of this form:
// `{"table", "columns", "rows": {"column", "match", "skip"}, "match", "skip"}`. `{name}` in the table's path is `name`.
// The list gets the cell of each row that `rows` keeps, in each of `columns`. Each cell gives the first group of
// `match`, or the whole match. A cell that `skip` matches gives no word. A table that does not read gives no words.
//
// A rule whose pattern is a word list, `{"words", "before", "after"}`, gets the words of the list as its pattern. The
// call escapes the words and puts the longest first, between `before` and `after`. A rule whose list has no words goes
// out
int plugins_grammar_resolved(const PluginsErrMsgJsonCfg *args);
// whether the folder `name` is one of the languages of a plugin. The plugin's `each` is at `each` in `json`, with the
// form `{"folder", "table", "unless": {"column", "match"}, "except"}`. The table comes from the folder `name` in
// `folder` of the tree `tree`. The pattern of `unless` matches no row's cell in its column. The name is not among
// `except` (plugins_tables.c)
int plugins_folder_exists(const PluginsJsonCfg *args);
// the code of the script plugin or the font plugin `id` into `out`. The code is the file that its plugin.json names as
// `main`, or each file of a list there in order, with a line's end between. It is plugin.js where `main` names none,
// and font.pen for a font. All the files are
// in the plugin's own folder, and the call refuses a name that leaves it. A plugin that comes with orior has its code
// in the program. 1, or 0 with why given (plugins.c).
//
// The second call reads the same code for the plugin `id` of the folder `folder`, whose plugin.json is `size` bytes of
// `text` (plugins_code.c). Each call with no `out` writes nothing, and puts the bytes of the code into `bytes_out`
int plugins_code_get(const PluginsIdCfg *args);
int plugins_code_in(const PluginsIdCfg *args);

// The max font plugins that load. Then the max bytes of a font's sheet at FONT_PROGRAM_PIXELS_MAX, its largest height
#define PLUGINS_FONTS 8u
#define PLUGINS_FONT_SHEET_BYTES (1ULL << 24u)

typedef struct PluginsFontCfg PluginsFontCfg;

// The broker of the font plugins (plugins_font.c). A font is a program from somebody else. The broker checks each one
// before any part of it loads, and refuses it with the reason where a check fails:
//
// - its plugin.json declares no right but `reads`. A font never writes, reaches, keeps secrets or starts programs;
// - its program reads whole, as font_program_read checks it, and stays resident on the persistent tier;
// - its sheet at the largest height fits PLUGINS_FONT_SHEET_BYTES.
//
// The first call checks the font `id`, whose code is `size` bytes of `text` and whose rights are the bits of
// `declared`. The program goes into `program_out`. 1, or 0 with why given. The caller gives the program back with
// font_program_release.
//
// The second call loads every font plugin, in the order of the plugins, at most PLUGINS_FONTS of them. The
// programs go into `programs_out`, sized for PLUGINS_FONTS, and their count into `count_out`. Each refused font
// posts a failure notice with its reason. A load first gives back the programs and the keys of the load before it.
//
// Each font that passes becomes a part of the comms layer. Its key sends on the channels under input/ alone, the
// macros of text entry (entry.h). It listens on no channel. The load opens the part that takes those macros first.
//
// The third call gives the cells of the grid that the character `code` takes. The first loaded font whose category
// holds the character gives the width of that category. A font that draws the character and puts it in no category
// gives width 1. Where no font names the character, the width is 1, the default of the font format. The CLI's view and
// the window step a character by this width.
//
// The fourth call gives the step of the cursor after the character `code`, a neighbor of font_program.h. The first
// loaded font that names the character gives it: the step of its category, else the step of the font. Where no font
// names the character, the step is east, the default of the font format. The fifth gives 1 where a loaded font gives a
// step with a part west. The window lays a line by these steps (font_line.h)
int plugins_font_read(const PluginsFontCfg *args);
void plugins_fonts_load(const PluginsFontCfg *args);
unsigned int plugins_font_width(const PluginsFontCfg *args);
unsigned int plugins_font_step(const PluginsFontCfg *args);
int plugins_font_west(const PluginsFontCfg *args);

// The inputs of the loaded fonts (font_input.h). One input at most is on, and a load turns it off.
//
// The first call turns on the input `name` of the first loaded font that holds it. The name "off" turns the input off.
// 1, or 0 with why given. The second call puts the names of the inputs on `err_msg`, each after a space. It puts the
// name of the input that is on, or "off", into `name_out`, sized for FONT_PROGRAM_NAME.
//
// The third call gives the key of the kind `kind`, with its byte `byte` for a typed key, to the input that is on. The
// font sends what changed as the macros of text entry with its key (entry.h): the commit first, then the composition.
// The answer holds the bits of font_input.h. It is 0 where no input is on, and the key then goes to the view
int plugins_font_input_choose(const PluginsFontCfg *args);
void plugins_font_inputs(const PluginsFontCfg *args);
unsigned int plugins_font_input_key(const PluginsFontCfg *args);

struct PluginsFontCfg
{
    const char *id;
    const char *text;
    unsigned long long size;
    unsigned int declared;
    FontProgram *program_out;
    VerbaLinea *err_msg;
    const FontProgram **programs_out;
    unsigned int *count_out;
    unsigned int code;
    const char *name;
    char *name_out;
    unsigned int kind;
    char byte;
};
// a name as an id into `id`, sized for NAME_MAX_LEN: its characters and digits in lower case, every run of anything
// else one dash
void plugins_slug(const PluginsIdNameCfg *args);
// The plugin that the answers at `spec` in `json` request, made in `json`: its node, or JSON_NONE with why given.
// The answers are `{name, id, extensions, from, lineComment, blockComment, keywords, types, constants, quotes}`, and
// each can be absent (plugins_draft.c).
//
// The second call puts a tree into `draft`, and buf_release gives it back. The tree has room for the
// answers, for the plugin that they start from, and for what a draft of them makes. The call copies the answers into
// it: their node there, or JSON_NONE with why given
unsigned int plugins_draft(const PluginsErrMsgJsonSpecTypeCfg *args);
unsigned int plugins_draft_tree(const PluginsErrMsgJsonSpecCfg *args);
// a plugin as its file lays it out, each value on one line where it fits in 110 characters (plugins_text.c). The
// second call writes a few lines in the plugin's language to open and try. They hold a comment, a keyword, a type, a
// constant, a string and a number, where the plugin has each. Each line ends with "\n"
void plugins_text_get(const PluginsJsonOutCfg *args);
void plugins_sample_get(const PluginsJsonOutCfg *args);
// The plugin `plugin` of `json` written as plugin.json, laid out as plugins_text_get lays it out, in a folder of
// its id under `dir`. The folder goes into `folder`, sized for PATH_MAX_LEN. The call keeps a plugin.json already
// there, unless `replace`. 1, or 0 with why given (plugins_text.c)
int plugins_json_write(const PluginsJsonWriteCfg *args);
// the plugin that the answers request, written in a folder of its id under `dir`, with a sample file beside it. The
// folder goes into `folder`, sized for PATH_MAX_LEN. The call keeps a plugin of that id already there, unless
// `replace`. The second call does the same under the reader's plugins folder. 1, or 0 with why given
int plugins_create_in(const PluginsErrMsgCfg *args);
int plugins_create(const PluginsErrMsgCfg *args);

struct PluginsIdCfg
{
    const char *id;
    VerbaLinea *err_msg;
    VerbaLinea *out;
    const char *folder_read;
    const char *text;
    unsigned long long size;
    unsigned long long *bytes_out;
};

struct PluginsErrMsgCfg
{
    VerbaLinea *err_msg;
    const Json *json;
    unsigned int spec;
    const char *dir;
    int replace;
    char *folder;
};

struct PluginsErrMsgJsonCfg
{
    VerbaLinea *err_msg;
    const Json *json;
    unsigned int grammar;
    const char *tree;
    const char *name;
    VerbaLinea *out;
};

struct PluginsErrMsgJsonSpecCfg
{
    VerbaLinea *err_msg;
    const Json *json;
    unsigned int spec;
    Json *draft;
};

struct PluginsJsonCfg
{
    const Json *json;
    const char *tree;
    const char *name;
    unsigned int each_u32;
};

struct PluginsErrMsgJsonSpecTypeCfg
{
    VerbaLinea *err_msg;
    Json *json_out;
    unsigned int spec;
};

struct PluginsIdKeyCfg
{
    const char *id;
    char *key;
    VerbaLinea *err_msg;
};

struct PluginsGrammarOfCfg
{
    const char *path;
    const char *id;
    int store;
    LanguageGrammar *grammar_out;
};

struct PluginsLanguagesPathCfg
{
    const char *path;
    char *id_out;
};

struct PluginsJsonOutCfg
{
    const Json *json;
    VerbaLinea *out;
    unsigned int plugin;
};

struct PluginsJsonWriteCfg
{
    const Json *json;
    unsigned int plugin;
    const char *dir;
    int replace;
    char *folder;
    VerbaLinea *err_msg;
};

struct PluginsEachCfg
{
    void (*each)(const EachPluginCfg *args);
    void *context;
};

struct PluginsIdEachCfg
{
    const char *id;
    PluginColorEach each;
    void *context;
};

struct PluginsEachIdCfg
{
    PluginIdEach each;
    void *context;
};

struct PluginsIdNameValueCfg
{
    const char *id;
    const char *name;
    const char *value;
};

typedef struct
{
    void (*palettes_each)(const PluginsEachIdCfg *args);
} PluginsEachIdNs;
EMBED_TABLE_LAYOUT(PluginsEachIdNs, palettes_each);
EMBED_TABLE_STORAGE PluginsEachIdNs plugins_each_id EMBED_UNUSED = {
    .palettes_each = plugins_palettes_each,
};

typedef struct
{
    int (*palette_set)(const PluginsIdNameValueCfg *args);
} PluginsIdNameValueNs;
EMBED_TABLE_LAYOUT(PluginsIdNameValueNs, palette_set);
EMBED_TABLE_STORAGE PluginsIdNameValueNs plugins_id_name_value EMBED_UNUSED = {
    .palette_set = plugins_palette_set,
};

struct PluginsIdNameCfg
{
    char *id_out;
    const char *name;
};

struct PluginsRootCfg
{
    const char *root;
};

struct PluginsTreeCfg
{
    char *tree_out;
};

typedef struct
{
    void (*each)(const PluginsEachCfg *args);
} PluginsEachNs;
EMBED_TABLE_LAYOUT(PluginsEachNs, each);
EMBED_TABLE_STORAGE PluginsEachNs plugins_each_table EMBED_UNUSED = {
    .each = plugins_plugins_each,
};

struct PluginsSettingsOfCfg
{
    const char *id;
    void (*each)(const EachPluginCfg *args);
    void *context;
};

struct PluginsSettingCfg
{
    const Json *json;
    unsigned int node;
    const char *key;
};

struct PluginsSettingSetCfg
{
    const char *id;
    const char *object;
    const char *name;
    const char *value;
};

typedef struct
{
    int (*of)(const PluginsSettingsOfCfg *args);
} PluginsSettingsOfNs;
EMBED_TABLE_LAYOUT(PluginsSettingsOfNs, of);
EMBED_TABLE_STORAGE PluginsSettingsOfNs plugins_settings_of_table EMBED_UNUSED = {
    .of = plugins_settings_of,
};

typedef struct
{
    unsigned int (*setting)(const PluginsSettingCfg *args);
} PluginsSettingNs;
EMBED_TABLE_LAYOUT(PluginsSettingNs, setting);
EMBED_TABLE_STORAGE PluginsSettingNs plugins_setting_table EMBED_UNUSED = {
    .setting = plugins_setting,
};

typedef struct
{
    int (*set)(const PluginsSettingSetCfg *args);
} PluginsSettingSetNs;
EMBED_TABLE_LAYOUT(PluginsSettingSetNs, set);
EMBED_TABLE_STORAGE PluginsSettingSetNs plugins_setting_set_table EMBED_UNUSED = {
    .set = plugins_setting_set,
};

typedef struct
{
    int (*palette_each)(const PluginsIdEachCfg *args);
} PluginsIdEachNs;
EMBED_TABLE_LAYOUT(PluginsIdEachNs, palette_each);
EMBED_TABLE_STORAGE PluginsIdEachNs plugins_id_each EMBED_UNUSED = {
    .palette_each = plugins_palette_each,
};

typedef struct
{
    int (*grammar_store)(const PluginsIdKeyCfg *args);
} PluginsIdKeyNs;
EMBED_TABLE_LAYOUT(PluginsIdKeyNs, grammar_store);
EMBED_TABLE_STORAGE PluginsIdKeyNs plugins_id_key EMBED_UNUSED = {
    .grammar_store = plugins_grammar_store,
};

typedef struct
{
    int (*language_for)(const PluginsLanguagesPathCfg *args);
    int (*grammar_of)(const PluginsGrammarOfCfg *args);
} PluginsLanguagesPathNs;
EMBED_TABLE_LAYOUT(PluginsLanguagesPathNs, language_for, grammar_of);
EMBED_TABLE_STORAGE PluginsLanguagesPathNs plugins_languages_path EMBED_UNUSED = {
    .language_for = plugins_language_for,
    .grammar_of = plugins_grammar_of,
};

typedef struct
{
    void (*set_tree)(const PluginsRootCfg *args);
} PluginsRootNs;
EMBED_TABLE_LAYOUT(PluginsRootNs, set_tree);
EMBED_TABLE_STORAGE PluginsRootNs plugins_root EMBED_UNUSED = {
    .set_tree = plugins_set_tree,
};

typedef struct
{
    int (*tree)(const PluginsTreeCfg *args);
} PluginsTreeNs;
EMBED_TABLE_LAYOUT(PluginsTreeNs, tree);
EMBED_TABLE_STORAGE PluginsTreeNs plugins_tree_table EMBED_UNUSED = {
    .tree = plugins_tree,
};

typedef struct
{
    int (*grammar_resolved)(const PluginsErrMsgJsonCfg *args);
} PluginsErrMsgJsonNs;
EMBED_TABLE_LAYOUT(PluginsErrMsgJsonNs, grammar_resolved);
EMBED_TABLE_STORAGE PluginsErrMsgJsonNs plugins_err_msg_json EMBED_UNUSED = {
    .grammar_resolved = plugins_grammar_resolved,
};

typedef struct
{
    int (*folder_exists)(const PluginsJsonCfg *args);
} PluginsJsonNs;
EMBED_TABLE_LAYOUT(PluginsJsonNs, folder_exists);
EMBED_TABLE_STORAGE PluginsJsonNs plugins_json EMBED_UNUSED = {
    .folder_exists = plugins_folder_exists,
};

typedef struct
{
    int (*code_get)(const PluginsIdCfg *args);
    int (*code_in)(const PluginsIdCfg *args);
} PluginsIdNs;
EMBED_TABLE_LAYOUT(PluginsIdNs, code_get, code_in);
EMBED_TABLE_STORAGE PluginsIdNs plugins_id EMBED_UNUSED = {
    .code_get = plugins_code_get,
    .code_in = plugins_code_in,
};

typedef struct
{
    void (*slug)(const PluginsIdNameCfg *args);
} PluginsIdNameNs;
EMBED_TABLE_LAYOUT(PluginsIdNameNs, slug);
EMBED_TABLE_STORAGE PluginsIdNameNs plugins_id_name EMBED_UNUSED = {
    .slug = plugins_slug,
};

typedef struct
{
    unsigned int (*draft)(const PluginsErrMsgJsonSpecTypeCfg *args);
} PluginsErrMsgJsonSpecTypeNs;
EMBED_TABLE_LAYOUT(PluginsErrMsgJsonSpecTypeNs, draft);
EMBED_TABLE_STORAGE PluginsErrMsgJsonSpecTypeNs plugins_err_msg_json_spec_type EMBED_UNUSED = {
    .draft = plugins_draft,
};

typedef struct
{
    unsigned int (*draft_tree)(const PluginsErrMsgJsonSpecCfg *args);
} PluginsErrMsgJsonSpecNs;
EMBED_TABLE_LAYOUT(PluginsErrMsgJsonSpecNs, draft_tree);
EMBED_TABLE_STORAGE PluginsErrMsgJsonSpecNs plugins_err_msg_json_spec EMBED_UNUSED = {
    .draft_tree = plugins_draft_tree,
};

typedef struct
{
    void (*text_get)(const PluginsJsonOutCfg *args);
    void (*sample_get)(const PluginsJsonOutCfg *args);
} PluginsJsonOutNs;
EMBED_TABLE_LAYOUT(PluginsJsonOutNs, text_get, sample_get);
EMBED_TABLE_STORAGE PluginsJsonOutNs plugins_json_out EMBED_UNUSED = {
    .text_get = plugins_text_get,
    .sample_get = plugins_sample_get,
};

typedef struct
{
    int (*write)(const PluginsJsonWriteCfg *args);
} PluginsJsonWriteNs;
EMBED_TABLE_LAYOUT(PluginsJsonWriteNs, write);
EMBED_TABLE_STORAGE PluginsJsonWriteNs plugins_json_write_table EMBED_UNUSED = {
    .write = plugins_json_write,
};

typedef struct
{
    int (*create_in)(const PluginsErrMsgCfg *args);
    int (*create)(const PluginsErrMsgCfg *args);
} PluginsErrMsgNs;
EMBED_TABLE_LAYOUT(PluginsErrMsgNs, create_in, create);
EMBED_TABLE_STORAGE PluginsErrMsgNs plugins_err_msg EMBED_UNUSED = {
    .create_in = plugins_create_in,
    .create = plugins_create,
};

typedef struct
{
    int (*read)(const PluginsFontCfg *args);
    void (*load)(const PluginsFontCfg *args);
    unsigned int (*width)(const PluginsFontCfg *args);
    unsigned int (*step)(const PluginsFontCfg *args);
    int (*west)(const PluginsFontCfg *args);
    int (*input_choose)(const PluginsFontCfg *args);
    void (*inputs)(const PluginsFontCfg *args);
    unsigned int (*input_key)(const PluginsFontCfg *args);
} PluginsFontNs;
EMBED_TABLE_LAYOUT(PluginsFontNs, read, load, width, step, west, input_choose, inputs, input_key);
EMBED_TABLE_STORAGE PluginsFontNs plugins_font EMBED_UNUSED = {
    .read = plugins_font_read,
    .load = plugins_fonts_load,
    .width = plugins_font_width,
    .step = plugins_font_step,
    .west = plugins_font_west,
    .input_choose = plugins_font_input_choose,
    .inputs = plugins_font_inputs,
    .input_key = plugins_font_input_key,
};

#endif
