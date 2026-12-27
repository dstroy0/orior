// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// maven_internal.h: the POM of Maven as its reader reads it. An XML file has elements, each with its name, its tags and
// its contents. It also has comments, and the reason that stopped the read.
//
// A POM and its parents give properties to its children, and their dependency management gives versions. The header
// also holds the local repository, and the program that runs a build (maven_xml.c, maven_schema.c, maven_model.c,
// maven_check.c, maven_dependencies.c, maven_complete.c, maven_settings.c, maven_set.c)
#ifndef MAVEN_INTERNAL_H
#define MAVEN_INTERNAL_H
#include "../../../../includes/text/text.h"
#include "builds_internal.h"
#include "embed_dispatch_layout.h"

typedef struct CliMavenTextCtx CliMavenTextCtx;
typedef struct CliMavenTextSizeCtx CliMavenTextSizeCtx;
typedef struct CliMavenTextSizeModelCtx CliMavenTextSizeModelCtx;
typedef struct CliMavenSizeCtx CliMavenSizeCtx;
typedef struct CliMavenSizeOutCtx CliMavenSizeOutCtx;
typedef struct CliMavenSizeCheckCtx CliMavenSizeCheckCtx;
typedef struct CliMavenXmlCtx CliMavenXmlCtx;
typedef struct CliMavenXmlOutCtx CliMavenXmlOutCtx;
typedef struct CliMavenSizeModelCtx CliMavenSizeModelCtx;
typedef struct CliMavenOutCtx CliMavenOutCtx;
typedef struct CliMavenSizeNameCtx CliMavenSizeNameCtx;
typedef struct CliMavenXmlErrorCtx CliMavenXmlErrorCtx;
typedef struct CliMavenXmlNameCtx CliMavenXmlNameCtx;
typedef struct CliMavenXmlTextCtx CliMavenXmlTextCtx;
typedef struct CliMavenXmlProjectCtx CliMavenXmlProjectCtx;
typedef struct CliMavenCheckCtx CliMavenCheckCtx;
typedef struct CliMavenXmlAtCtx CliMavenXmlAtCtx;
typedef struct CliMavenCtx CliMavenCtx;

// the max elements of an XML file, comments, and things that prevented it from reading, and no element
#define CLI_XML_ELEMENTS 16384u
#define CLI_XML_COMMENTS 4096u
#define CLI_XML_ERRORS 1024u
#define CLI_XML_NONE 0xffffffffu

// An element: the span of its name in its opening tag, and its contents. Then the span of the name in its closing tag,
// or CLI_XML_NONE where it has no closing tag. Last, its parent and its children: the first, the last and the next of
// each
typedef struct
{
    unsigned long long from;
    unsigned long long to;
    unsigned long long inner_from;
    unsigned long long inner_to;
    unsigned long long close_from;
    unsigned long long close_to;
    int closed;
    unsigned int parent;
    unsigned int first;
    unsigned int last;
    unsigned int next;
    unsigned int children;
} CliXmlElement;

// what prevented an XML file from reading
#define CLI_XML_SKIP_COMMENT 0u
#define CLI_XML_SKIP_CDATA 1u
#define CLI_XML_SKIP_QUESTION 2u
#define CLI_XML_SKIP_BANG 3u
#define CLI_XML_TAG_OPEN 4u
#define CLI_XML_NO_ELEMENT 5u
#define CLI_XML_NOT_CLOSED 6u
#define CLI_XML_CLOSES_NONE 7u

// What prevented an XML file from reading: its span, what it was, and the element or the name it was of
typedef struct
{
    unsigned long long from;
    unsigned long long to;
    unsigned int type;
    unsigned int element;
    unsigned long long name_from;
    unsigned long long name_to;
} CliXmlError;

// An XML file after a read: its text, its elements, the spans of its comments, and the reason that stopped the read.
// Then the elements that its text leaves open, the outermost first. All the lists share one cell. Its size comes from
// the tags that the text can hold, up to the max. buf_release releases it
typedef struct
{
    const char *text;
    unsigned long long size;
    CliXmlElement *element;
    unsigned int elements;
    unsigned int element_capacity;
    unsigned long long *comment_from;
    unsigned long long *comment_to;
    unsigned int comments;
    unsigned int comment_capacity;
    CliXmlError *error;
    unsigned int errors;
    unsigned int error_capacity;
    unsigned int *open;
    unsigned int opens;
} CliXml;

// The parse reads `size` bytes of the text of an XML file into `xml`, as far as it can, in a cell of its own. It does
// not read the old contents of `xml`. The error write writes the reason that stopped the read.
//
// The root element, or CLI_XML_NONE. The first child of `of` with the name `name`, or CLI_XML_NONE. Whether an element
// has the name `name`. The text of an element with no child elements, with its entities decoded, into `out`: 1, or 0
// where it has child elements or no closing tag.
//
// The text of the child `name` of `of`. The element at the end of `path`, `count` names under `of`, where each step is
// the first child with that name. Whether an element is inside a `configuration` or `properties`: its plugin or its
// reader sets what its children mean (maven_xml.c).
//
// The children that the schema lets an element of `size` bytes of `name` hold, into `count`: EMBED_NULL where the
// schema gives none (maven_schema.c)
void cli_xml_parse(const CliMavenXmlTextCtx *args);
void cli_xml_error_write(const CliMavenXmlErrorCtx *args);
unsigned int cli_xml_root(const CliMavenXmlProjectCtx *args);
unsigned int cli_xml_child(const CliMavenXmlOutCtx *args);
int cli_xml_by_name(const CliMavenXmlNameCtx *args);
int cli_xml_text(const CliMavenXmlOutCtx *args);
int cli_xml_text_get(const CliMavenXmlOutCtx *args);
unsigned int cli_xml_at_path(const CliMavenXmlCtx *args);
int cli_xml_inside_free(const CliMavenXmlAtCtx *args);
const char *const *cli_maven_schema(const CliMavenSizeNameCtx *args);

// whether a character goes in an element's name
int cli_xml_name_character(const CliMavenCtx *args);

// the scopes of a dependency, and the phases of the lifecycles of Maven (maven_schema.c)
static const char *const cli_maven_scopes[6] = {"compile", "provided", "runtime", "test", "system", "import"};
static const char *const cli_maven_phases[29] = {"pre-clean",
                                                 "clean",
                                                 "post-clean",
                                                 "validate",
                                                 "initialize",
                                                 "generate-sources",
                                                 "process-sources",
                                                 "generate-resources",
                                                 "process-resources",
                                                 "compile",
                                                 "process-classes",
                                                 "generate-test-sources",
                                                 "process-test-sources",
                                                 "generate-test-resources",
                                                 "process-test-resources",
                                                 "test-compile",
                                                 "process-test-classes",
                                                 "test",
                                                 "prepare-package",
                                                 "package",
                                                 "pre-integration-test",
                                                 "integration-test",
                                                 "post-integration-test",
                                                 "verify",
                                                 "install",
                                                 "deploy",
                                                 "pre-site",
                                                 "site",
                                                 "post-site"};

// the max properties of a POM and its parents, the max dependencies their management gives a version, and the bytes
// they take
#define CLI_MAVEN_PROPERTIES 4096u
#define CLI_MAVEN_MANAGED 4096u
#define CLI_MAVEN_MODEL_TEXT (1u << 20u)

// What a POM gives its children: its properties, each with a name and a value. Then the dependencies that its
// management gives a version, by `group:artifact`. Then whether the read reached it and each parent above it, and
// whether a managed dependency imports a POM. Each is a text of the model.
//
// The lists and the texts share one cell, which the read takes at the max. buf_release releases it
typedef struct
{
    unsigned int *name_at;
    unsigned int *name_size;
    unsigned int *value_at;
    unsigned int *value_size;
    unsigned int properties;
    unsigned int property_capacity;
    unsigned int *managed_at;
    unsigned int *managed_size;
    unsigned int managed;
    unsigned int managed_capacity;
    int imports;
    int whole;
    char *text;
    unsigned int used;
    unsigned int text_capacity;
} CliMavenModel;

// The alloc takes the cell of a model, with no capacities where the pool refuses it. The text store puts `size` bytes
// of `bytes` in the text of the model: their start, or CLI_MAVEN_MODEL_TEXT where they do not fit
void cli_maven_model_alloc(const CliMavenTextSizeModelCtx *args);
unsigned int cli_maven_model_text_store(const CliMavenSizeModelCtx *args);

// What the POM at `path`, with `size` bytes of text, gives its children, into `model`. The read goes up to eight
// parents above it. The value of the property `name` of the model, or EMBED_NULL where the model does not set it.
//
// The resolve writes `value` into `out`, with each property that it names replaced, up to eight, as far as the model
// gives them. Whether Maven, Java or the system give a property of `size` bytes of `name`.
//
// The local repository into `out`, which holds PATH_MAX_LEN bytes: the one that the settings of the user name, or
// `~/.m2/repository`. 1, or 0 where the call knows no home folder. The `settings.xml` of the user, the same way.
//
// The program that runs the Maven build at `folder` of the tree at `root`, into `out`, which holds PATH_MAX_LEN
// bytes. Where a wrapper exists, it is the nearest wrapper above the folder in the tree (maven_model.c)
void cli_maven_model_get(const CliMavenTextSizeModelCtx *args);
const char *cli_maven_property(const CliMavenSizeCtx *args);
void cli_maven_resolve(const CliMavenSizeOutCtx *args);
int cli_maven_free(const CliMavenSizeNameCtx *args);
int cli_maven_local_repository(const CliMavenOutCtx *args);
int cli_maven_user_settings(const CliMavenOutCtx *args);
void cli_maven_program(const CliMavenOutCtx *args);

// The data of the check of a POM: its XML, its model, the lines and the findings. Then its folder in the tree, and the
// program that runs its build
typedef struct
{
    const CliXml *xml;
    const CliMavenModel *model;
    const CliBuildLines *lines;
    CliBuildFindings *found;
    char displayed[PATH_MAX_LEN];
    char program[PATH_MAX_LEN];
} CliMavenCheck;

// The findings of the POM at `path` of the tree at `root`, with `size` bytes of text. The fix that gets the newest
// build of the snapshot `coordinates` (maven_check.c). The findings of the dependencies in the `<dependencies>` at
// `list` (maven_dependencies.c)
void cli_maven_check(const CliMavenTextCtx *args);
void cli_maven_update(const CliMavenSizeCheckCtx *args);
void cli_maven_dependencies(const CliMavenCheckCtx *args);

// The `maven-compiler-plugin` of the build of a POM or of its plugin management, CLI_XML_NONE where it has none. Then
// the home folder of Maven into `out`, which holds PATH_MAX_LEN bytes: the folder that `MAVEN_HOME` or `M2_HOME`
// names, or the folder above the `bin` that contains `mvn`. 1, or 0 where the call knows none (maven_settings.c)
unsigned int cli_maven_compiler_plugin(const CliMavenXmlProjectCtx *args);
int cli_maven_home(const CliMavenOutCtx *args);

// The completions of the word before byte `at` of the POM at `path`. After `<`, the name of an element. After `</`, the
// name of the open element. After `${`, the name of a property. In the text of an element, its values, which include
// the groups, artifacts and versions of the local repository (maven_complete.c)
void cli_maven_complete(const CliMavenTextSizeCtx *args);

struct CliMavenTextCtx
{
    const char *text;
    unsigned long long size;
    const char *path;
    const char *root;
    const CliBuildLines *lines;
    CliBuildFindings *found;
};

struct CliMavenTextSizeCtx
{
    const char *text;
    unsigned long long size;
    const char *path;
    unsigned long long at_u64;
    Completions *items;
};

struct CliMavenTextSizeModelCtx
{
    const char *text;
    unsigned long long size;
    CliMavenModel *model;
    const char *path;
};

struct CliMavenSizeCtx
{
    unsigned long long size;
    const char *name;
    const CliMavenModel *model_read;
    unsigned long long *value_size;
};

struct CliMavenSizeOutCtx
{
    unsigned long long size;
    VerbaLinea *out;
    const CliMavenModel *model_read;
    const char *value;
};

struct CliMavenSizeCheckCtx
{
    unsigned long long size;
    const CliMavenCheck *check;
    unsigned int finding;
    const char *coordinates;
};

struct CliMavenXmlCtx
{
    const CliXml *xml;
    unsigned int of;
    const char *const *path_pointer;
    unsigned int count;
};

struct CliMavenXmlOutCtx
{
    const CliXml *xml;
    VerbaLinea *out;
    unsigned int of;
    const char *name;
};

struct CliMavenSizeModelCtx
{
    unsigned long long size;
    CliMavenModel *model;
    const char *bytes;
};

struct CliMavenOutCtx
{
    char *out_capacity;
    const char *root;
    const char *folder;
};

struct CliMavenSizeNameCtx
{
    unsigned long long size;
    const char *name;
    unsigned int *count_pointer;
};

struct CliMavenXmlErrorCtx
{
    const CliXml *xml;
    const CliXmlError *error;
    VerbaLinea *out;
};

struct CliMavenXmlNameCtx
{
    const CliXml *xml;
    const char *name;
    unsigned int element;
};

struct CliMavenXmlTextCtx
{
    CliXml *xml_out;
    const char *text;
    unsigned long long size;
};

struct CliMavenXmlProjectCtx
{
    const CliXml *xml;
    unsigned int project;
};

struct CliMavenCheckCtx
{
    const CliMavenCheck *check;
    unsigned int list;
};

struct CliMavenXmlAtCtx
{
    const CliXml *xml;
    unsigned int at;
};

struct CliMavenCtx
{
    unsigned int character;
};

typedef struct
{
    void (*xml_parse)(const CliMavenXmlTextCtx *args);
} CliMavenXmlTextNs;
EMBED_TABLE_LAYOUT(CliMavenXmlTextNs, xml_parse);
EMBED_TABLE_STORAGE CliMavenXmlTextNs cli_maven_xml_text_internal EMBED_UNUSED = {
    .xml_parse = cli_xml_parse,
};

typedef struct
{
    void (*xml_error_write)(const CliMavenXmlErrorCtx *args);
} CliMavenXmlErrorNs;
EMBED_TABLE_LAYOUT(CliMavenXmlErrorNs, xml_error_write);
EMBED_TABLE_STORAGE CliMavenXmlErrorNs cli_maven_xml_error_internal EMBED_UNUSED = {
    .xml_error_write = cli_xml_error_write,
};

typedef struct
{
    unsigned int (*xml_root)(const CliMavenXmlProjectCtx *args);
    unsigned int (*compiler_plugin)(const CliMavenXmlProjectCtx *args);
} CliMavenXmlProjectNs;
EMBED_TABLE_LAYOUT(CliMavenXmlProjectNs, xml_root, compiler_plugin);
EMBED_TABLE_STORAGE CliMavenXmlProjectNs cli_maven_xml_project_internal EMBED_UNUSED = {
    .xml_root = cli_xml_root,
    .compiler_plugin = cli_maven_compiler_plugin,
};

typedef struct
{
    unsigned int (*xml_child)(const CliMavenXmlOutCtx *args);
    int (*xml_text)(const CliMavenXmlOutCtx *args);
    int (*xml_text_get)(const CliMavenXmlOutCtx *args);
} CliMavenXmlOutNs;
EMBED_TABLE_LAYOUT(CliMavenXmlOutNs, xml_child, xml_text, xml_text_get);
EMBED_TABLE_STORAGE CliMavenXmlOutNs cli_maven_xml_out_internal EMBED_UNUSED = {
    .xml_child = cli_xml_child,
    .xml_text = cli_xml_text,
    .xml_text_get = cli_xml_text_get,
};

typedef struct
{
    int (*xml_by_name)(const CliMavenXmlNameCtx *args);
} CliMavenXmlNameNs;
EMBED_TABLE_LAYOUT(CliMavenXmlNameNs, xml_by_name);
EMBED_TABLE_STORAGE CliMavenXmlNameNs cli_maven_xml_name_internal EMBED_UNUSED = {
    .xml_by_name = cli_xml_by_name,
};

typedef struct
{
    unsigned int (*xml_at_path)(const CliMavenXmlCtx *args);
} CliMavenXmlNs;
EMBED_TABLE_LAYOUT(CliMavenXmlNs, xml_at_path);
EMBED_TABLE_STORAGE CliMavenXmlNs cli_maven_xml_internal EMBED_UNUSED = {
    .xml_at_path = cli_xml_at_path,
};

typedef struct
{
    int (*xml_inside_free)(const CliMavenXmlAtCtx *args);
} CliMavenXmlAtNs;
EMBED_TABLE_LAYOUT(CliMavenXmlAtNs, xml_inside_free);
EMBED_TABLE_STORAGE CliMavenXmlAtNs cli_maven_xml_at_internal EMBED_UNUSED = {
    .xml_inside_free = cli_xml_inside_free,
};

typedef struct
{
    const char *const *(*schema)(const CliMavenSizeNameCtx *args);
    int (*free)(const CliMavenSizeNameCtx *args);
} CliMavenSizeNameNs;
EMBED_TABLE_LAYOUT(CliMavenSizeNameNs, schema, free);
EMBED_TABLE_STORAGE CliMavenSizeNameNs cli_maven_size_name_internal EMBED_UNUSED = {
    .schema = cli_maven_schema,
    .free = cli_maven_free,
};

typedef struct
{
    int (*xml_name_character)(const CliMavenCtx *args);
} CliMavenNsTable;
EMBED_TABLE_LAYOUT(CliMavenNsTable, xml_name_character);
EMBED_TABLE_STORAGE CliMavenNsTable cli_maven_internal EMBED_UNUSED = {
    .xml_name_character = cli_xml_name_character,
};

typedef struct
{
    void (*model_alloc)(const CliMavenTextSizeModelCtx *args);
    void (*model_get)(const CliMavenTextSizeModelCtx *args);
} CliMavenTextSizeModelNs;
EMBED_TABLE_LAYOUT(CliMavenTextSizeModelNs, model_alloc, model_get);
EMBED_TABLE_STORAGE CliMavenTextSizeModelNs cli_maven_text_size_model_internal EMBED_UNUSED = {
    .model_alloc = cli_maven_model_alloc,
    .model_get = cli_maven_model_get,
};

typedef struct
{
    unsigned int (*model_text_store)(const CliMavenSizeModelCtx *args);
} CliMavenSizeModelNs;
EMBED_TABLE_LAYOUT(CliMavenSizeModelNs, model_text_store);
EMBED_TABLE_STORAGE CliMavenSizeModelNs cli_maven_size_model_internal EMBED_UNUSED = {
    .model_text_store = cli_maven_model_text_store,
};

typedef struct
{
    const char *(*property)(const CliMavenSizeCtx *args);
} CliMavenSizeNs;
EMBED_TABLE_LAYOUT(CliMavenSizeNs, property);
EMBED_TABLE_STORAGE CliMavenSizeNs cli_maven_size_internal EMBED_UNUSED = {
    .property = cli_maven_property,
};

typedef struct
{
    void (*resolve)(const CliMavenSizeOutCtx *args);
} CliMavenSizeOutNs;
EMBED_TABLE_LAYOUT(CliMavenSizeOutNs, resolve);
EMBED_TABLE_STORAGE CliMavenSizeOutNs cli_maven_size_out_internal EMBED_UNUSED = {
    .resolve = cli_maven_resolve,
};

typedef struct
{
    int (*local_repository)(const CliMavenOutCtx *args);
    int (*user_settings)(const CliMavenOutCtx *args);
    void (*program)(const CliMavenOutCtx *args);
    int (*home)(const CliMavenOutCtx *args);
} CliMavenOutNs;
EMBED_TABLE_LAYOUT(CliMavenOutNs, local_repository, user_settings, program, home);
EMBED_TABLE_STORAGE CliMavenOutNs cli_maven_out_internal EMBED_UNUSED = {
    .local_repository = cli_maven_local_repository,
    .user_settings = cli_maven_user_settings,
    .program = cli_maven_program,
    .home = cli_maven_home,
};

typedef struct
{
    void (*check)(const CliMavenTextCtx *args);
} CliMavenTextNs;
EMBED_TABLE_LAYOUT(CliMavenTextNs, check);
EMBED_TABLE_STORAGE CliMavenTextNs cli_maven_text_internal EMBED_UNUSED = {
    .check = cli_maven_check,
};

typedef struct
{
    void (*update)(const CliMavenSizeCheckCtx *args);
} CliMavenSizeCheckNs;
EMBED_TABLE_LAYOUT(CliMavenSizeCheckNs, update);
EMBED_TABLE_STORAGE CliMavenSizeCheckNs cli_maven_size_check_internal EMBED_UNUSED = {
    .update = cli_maven_update,
};

typedef struct
{
    void (*dependencies)(const CliMavenCheckCtx *args);
} CliMavenCheckNs;
EMBED_TABLE_LAYOUT(CliMavenCheckNs, dependencies);
EMBED_TABLE_STORAGE CliMavenCheckNs cli_maven_check_internal EMBED_UNUSED = {
    .dependencies = cli_maven_dependencies,
};

typedef struct
{
    void (*complete)(const CliMavenTextSizeCtx *args);
} CliMavenTextSizeNs;
EMBED_TABLE_LAYOUT(CliMavenTextSizeNs, complete);
EMBED_TABLE_STORAGE CliMavenTextSizeNs cli_maven_text_size_internal EMBED_UNUSED = {
    .complete = cli_maven_complete,
};

#endif
