// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// xml.h: the read of an XML file, for SVG art and for the maps of Tiled. The read keeps the text of the file where it
// is, and its tables hold the places of each piece in it. It reads elements with their attributes, elements that close
// themselves, runs of text, and CDATA. It passes over comments, the declaration, a DOCTYPE, and runs of text that hold
// only blanks.
//
// A read is two passes. The first counts the most nodes and attributes that the text can hold. The caller then takes
// each table once at its count, and the second pass fills it. A text keeps its entities. A call gives a piece of it
// with the five named entities and each number entity put back as its bytes (xml.c)
#ifndef REDDO2D_XML_H
#define REDDO2D_XML_H
#include "embed_dispatch_layout.h"
#include "reddo2d.h"

typedef struct Reddo2dXmlCfg Reddo2dXmlCfg;

// what a node is: an element, or a run of text
#define REDDO2D_XML_ELEMENT 0u
#define REDDO2D_XML_TEXT 1u

// A piece of the text of the file: its first byte and its bytes
typedef struct
{
    unsigned int at;
    unsigned int end_at;
    unsigned int length;
} Reddo2dXmlPiece;

// A node of the file, in the order of the file. It holds what it is, and its parent, REDDO2D_NONE for the top. It holds
// the place past its last node inside it, and its depth. It holds the byte of the file where it begins, and the byte
// past its end.
// An element holds its name, and its first attribute and how many. A run of text holds its text, and whether it is
// CDATA, which keeps its entities as they are
typedef struct
{
    unsigned int kind;
    unsigned int parent;
    unsigned int end;
    unsigned int depth;
    unsigned int at;
    unsigned int end_at;
    Reddo2dXmlPiece name;
    unsigned int first_attribute;
    unsigned int attributes;
    Reddo2dXmlPiece text;
    unsigned int cdata;
} Reddo2dXmlNode;

// an attribute of an element: its name and its value, the value without its quotes
typedef struct
{
    Reddo2dXmlPiece name;
    Reddo2dXmlPiece value;
} Reddo2dXmlAttribute;

// A file as the read gives it. It holds the text of the file, which the caller holds while the file lasts. It holds the
// nodes and the attributes in the tables of the caller. Beside each table are its count and its room
typedef struct
{
    const char *text;
    unsigned int length;
    Reddo2dXmlNode *nodes;
    unsigned int nodes_count;
    unsigned int nodes_room;
    Reddo2dXmlAttribute *attributes;
    unsigned int attributes_count;
    unsigned int attributes_room;
} Reddo2dXml;

// The most nodes and attributes that the `length` bytes at `text` can hold, into `nodes_out` and `attributes_out`.
// The answer is REDDO2D_READ, or REDDO2D_TOO_LARGE where a count passes its bound in reddo2d.h
unsigned int reddo2d_xml_counted(const Reddo2dXmlCfg *args);
// The `length` bytes at `text` read into `xml`, whose tables the caller takes at the counts of the first pass. The
// answer is REDDO2D_READ, or one of these refusals:
// - REDDO2D_MARKUP for markup that does not close, an end tag of another element, or an element open at the end.
// - REDDO2D_TABLE_FULL where a table has no room.
//
// The line of a refusal goes into `line_out`
unsigned int reddo2d_xml_read(const Reddo2dXmlCfg *args);
// The attribute of the element `node` of `xml_read` whose name is the terminated `name`, REDDO2D_NONE where it has none
unsigned int reddo2d_xml_attribute(const Reddo2dXmlCfg *args);
// The piece `piece` of `xml_read` into `out`, which holds `room` bytes, with its entities put back and a 0 at its end.
// A CDATA piece goes as it is where `cdata` is 1. The answer is its bytes, or REDDO2D_NONE where they and the end do
// not fit or an entity names no code point
unsigned int reddo2d_xml_unescaped(const Reddo2dXmlCfg *args);
// the line of the byte `at` of the text of `xml_read`, 1 for the first line
unsigned int reddo2d_xml_line(const Reddo2dXmlCfg *args);
// whether the piece `piece` of `xml_read` holds the bytes of the terminated `name`: 1, or 0
int reddo2d_xml_is(const Reddo2dXmlCfg *args);

struct Reddo2dXmlCfg
{
    const char *text;
    unsigned int length;
    unsigned int *nodes_out;
    unsigned int *attributes_out;
    Reddo2dXml *xml;
    const Reddo2dXml *xml_read;
    unsigned int *line_out;
    unsigned int node;
    const char *name;
    Reddo2dXmlPiece piece;
    unsigned int cdata;
    char *out;
    unsigned int room;
    unsigned int at;
};

typedef struct
{
    unsigned int (*counted)(const Reddo2dXmlCfg *args);
    unsigned int (*read)(const Reddo2dXmlCfg *args);
    unsigned int (*attribute)(const Reddo2dXmlCfg *args);
    unsigned int (*unescaped)(const Reddo2dXmlCfg *args);
    unsigned int (*line)(const Reddo2dXmlCfg *args);
    int (*is)(const Reddo2dXmlCfg *args);
} Reddo2dXmlNs;
EMBED_TABLE_LAYOUT(Reddo2dXmlNs, counted, read, attribute, unescaped, line, is);
EMBED_TABLE_STORAGE Reddo2dXmlNs reddo2d_xml EMBED_UNUSED = {
    .counted = reddo2d_xml_counted,
    .read = reddo2d_xml_read,
    .attribute = reddo2d_xml_attribute,
    .unescaped = reddo2d_xml_unescaped,
    .line = reddo2d_xml_line,
    .is = reddo2d_xml_is,
};

#endif
