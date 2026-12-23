// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map_internal.h: what the sources of the map share. A source is the read of a file, TMX or TMJ. A node of it is an
// element of the XML or a token of the JSON. The field of a node is an attribute or a member. The fill of each
// record reads its fields through the source, and one fill serves both forms. The readers of TMX and TMJ count the
// records of a file, and walk its nodes in the order of the file to fill them
#ifndef REDDO2D_MAP_INTERNAL_H
#define REDDO2D_MAP_INTERNAL_H
#include "../../formats/cfg_json/cfg_json.h"
#include "map.h"
#include "statement.h"
#include "xml.h"

// The read of a file: its form, its XML or its text and its tokens
typedef struct
{
    unsigned int kind;
    const Reddo2dXml *xml;
    const char *text;
    const CfgJsonToken *tokens;
} MapSource;

// the counts of the tiles of a tileset: its flags, its animations, and the frames of all of them
typedef struct
{
    unsigned int flags;
    unsigned int animations;
    unsigned int frames;
} MapTileCounts;

// The counts of a file: the node of its map, its layers, and its layers of tiles. Then its tilesets, its objects,
// and the counts of the tiles of all its tilesets together
typedef struct
{
    unsigned int root;
    unsigned int layers;
    unsigned int tile_layers;
    unsigned int tilesets;
    unsigned int objects;
    MapTileCounts tiles;
} MapCounts;

// What a group gives the layers inside it. That is the sum of the offsets, and the product of the parallaxes and
// of the opacities. Then it is whether each group is visible, and the product of the tints as 0xaarrggbb
typedef struct
{
    double offset_x;
    double offset_y;
    double parallax_x;
    double parallax_y;
    double opacity;
    unsigned int visible;
    embed_u32 tint;
} MapGroup;

// the top of a gid with its flips
#define MAP_GID_TOP 4294967295.0

// The bytes between the numbers of CSV data, the digits of a number, and the most digits of a gid
#define MAP_CSV_BETWEEN ", \t\r\n"
#define MAP_DIGITS "0123456789"
#define MAP_GID_DIGITS 10u

// a color that keeps each color that it multiplies, white with its alpha whole
#define MAP_TINT_NONE 0xffffffffu

// A read of a file into a map: the source, the map, and the owner of the cells. Last is the node of the last fill,
// for the line of a refusal
typedef struct
{
    const MapSource *source;
    Reddo2dMap *map;
    const CellOwner *owner;
    unsigned int node;
} MapRead;

// The field `name` of the node `node`: its bytes in the file, with no quotes. The bytes are none where the node has no
// such field. A JSON string keeps its escapes
StatementWord map_word(const MapSource *source, unsigned int node, const char *name);
// The field `name` of the node `node` into `out` of `room` bytes, with its escapes put back and a 0 at its end. A field
// that the node does not have gives an empty text. The answer is REDDO2D_READ, or REDDO2D_TEXT_LONG
unsigned int map_text(const MapSource *source, unsigned int node, const char *name, char *out, unsigned int room);
// the line of the node `node`, 1 for the first line
unsigned int map_line(const MapSource *source, unsigned int node);
// The field read as a whole number from 0 to `high` into `value`, which keeps its value where the node has no such
// field. The word is a piece of the file, and the byte past it is no byte of a number. The answer is REDDO2D_READ,
// REDDO2D_NUMBER, or REDDO2D_RANGE
unsigned int map_whole(StatementWord word, double high, unsigned int *value);
// The field read as a number into `value`, as above. The answer is REDDO2D_RANGE for a number past those of a double
unsigned int map_number(StatementWord word, double *value);

// The head of the map at the node `node` into the map of `read`: its size, its tiles and its grid. The answer is
// REDDO2D_READ or a refusal of reddo2d_map_read
unsigned int map_head_filled(MapRead *read, unsigned int node);
// The tileset at the node `node` into `tileset`, without its image, its flags or its animations. The answer is as above
unsigned int map_tileset_filled(MapRead *read, unsigned int node, Reddo2dMapTileset *tileset);
// The image of a tileset from the fields `names` of the node `node`: its path, its width and its height
unsigned int map_image_filled(MapRead *read, unsigned int node, const char *const names[3], Reddo2dMapTileset *tileset);
// The move of the tiles of a tileset at the node `node` into `tileset`: the `tileoffset` element of TMX, or the member
// of that name in TMJ. The answer is as above
unsigned int map_offset_filled(MapRead *read, unsigned int node, Reddo2dMapTileset *tileset);
// The flag of the property at the node `node` of the tile `tile` into `flag`, where it is a bool that is true. The
// answer is REDDO2D_READ with `kept` 1 for a flag and 0 for any other property, or a refusal
unsigned int map_flag_filled(MapRead *read, unsigned int node, unsigned int tile, Reddo2dMapFlag *flag,
                             unsigned int *kept);
// The frame at the node `node` put next in `tileset`, in its last animation. The answer is REDDO2D_READ, or a refusal.
// It is REDDO2D_RANGE for a tile past those of the tileset, or an animation whose time passes 32 bits
unsigned int map_frame_filled(MapRead *read, unsigned int node, Reddo2dMapTileset *tileset);
// The tables of the next tileset of the map file into `tileset`, at the next free flag, animation and frame of `map`
void map_tiles_begun(const Reddo2dMap *map, Reddo2dMapTileset *tileset);
// The flags, the animations and the frames of `tileset` counted in the tables of `map`, after its read
void map_tiles_ended(Reddo2dMap *map, const Reddo2dMapTileset *tileset);
// The layer at the node `node` of the kind `kind`, inside the groups `group`, put next in the map. The answer is as
// above
unsigned int map_layer_put(MapRead *read, unsigned int node, unsigned int kind, const MapGroup *group);
// The group at the node `node` inside `outer` into `group`. The answer is as above
unsigned int map_group_filled(MapRead *read, unsigned int node, const MapGroup *outer, MapGroup *group);
// The object at the node `node` put next in the map, in its last layer. The answer is as above
unsigned int map_object_put(MapRead *read, unsigned int node);
// The data `data` of the last layer of the map, in the encoding `encoding` with the compression `compression`. The
// answer is as above
unsigned int map_data_read(MapRead *read, StatementWord data, StatementWord encoding, StatementWord compression);
// The words `encoding` and `compression` of the data of a layer as the codes of map_data.h, REDDO2D_MAP_CSV or
// REDDO2D_MAP_BASE64 and the compression. The answer is REDDO2D_READ, or REDDO2D_UNKNOWN for a word that Tiled does not
// write or CSV with a compression
unsigned int map_data_coded(StatementWord encoding, StatementWord compression, unsigned int *encoding_out,
                            unsigned int *compression_out);
// Whether `data` has an escape of a JSON text. No byte of CSV or of base64 is a backslash
int map_escaped(StatementWord data);
// The bytes `data` in those codes into the `places` gids at `gids`. An escape of JSON reads as its character. A
// compression and an escape each take one cell of the temporary tier from `owner`, and give it back. The answer is
// REDDO2D_READ, REDDO2D_NUMBER for data that does not read, REDDO2D_RANGE for another count of tiles, or
// REDDO2D_NO_CELL
unsigned int map_gids_read(StatementWord data, unsigned int encoding, unsigned int compression, embed_u32 *gids,
                           unsigned int places, const CellOwner *owner);

// The parse of a file: its source, its XML where it is TMX, and the cell of its tables
typedef struct
{
    MapSource source;
    Reddo2dXml xml;
    void *cell;
} MapParse;

// The parse of the `length` bytes at `text` into `parse`, as XML where its first byte past the blanks is `<` and as
// JSON where it is `{`. The file can start with a byte order mark, and each place of the parse counts from the first
// byte of the file. The answer is REDDO2D_READ, REDDO2D_MARKUP, a refusal of the XML, or REDDO2D_NO_CELL
unsigned int map_parsed(const char *text, unsigned int length, MapParse *parse, const CellOwner *owner,
                        unsigned int *line_out);
// the parse given back
void map_parse_ended(MapParse *parse, const CellOwner *owner);
// The node of the layer `layer` of the parsed file, in the order that the read puts the layers in the map. A group is
// not a layer, and the layers inside it count in their place. The node is REDDO2D_NONE past the last layer.
//
// The TMJ walk takes one cell of the temporary tier from `owner`, and gives it back. It puts the node into `node_out`,
// and the token of the array that holds the layer into `parent_out`. Its answer is REDDO2D_READ or REDDO2D_NO_CELL
unsigned int map_tmx_layer_node(const Reddo2dXml *xml, unsigned int layer);
unsigned int map_tmj_layer_node(const MapSource *source, unsigned int layer, const CellOwner *owner,
                                unsigned int *node_out, unsigned int *parent_out);

// The counts of the TMX `xml` into `counts`. The answer is REDDO2D_READ, or REDDO2D_MARKUP for a file with no map
unsigned int map_tmx_counted(const Reddo2dXml *xml, MapCounts *counts);
// The TMX of `read` into its map, in its laid tables. The answer is REDDO2D_READ or a refusal
unsigned int map_tmx_read(MapRead *read);
// The counts of the tiles of the TSX `xml` into `tiles`, and the TSX read into `tileset` with its flags and its
// animations. The answer is as above
unsigned int map_tsx_counted(const Reddo2dXml *xml, MapTileCounts *tiles);
unsigned int map_tsx_read(MapRead *read, Reddo2dMapTileset *tileset);
// The same four of TMJ and TSJ, from the `tokens` of `text`. The count and the read of TMJ take one cell of the
// temporary tier each, and give it back. Each can answer REDDO2D_NO_CELL
unsigned int map_tmj_counted(const MapSource *source, const CellOwner *owner, MapCounts *counts);
unsigned int map_tmj_read(MapRead *read);
unsigned int map_tsj_counted(const char *text, const CfgJsonToken *tokens, MapTileCounts *tiles);
unsigned int map_tsj_read(MapRead *read, Reddo2dMapTileset *tileset);

#endif
