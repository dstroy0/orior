// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// play.h: a game made ready to play from the path of its `.game` file. The play reads the game and the font of its
// texts. Then it reads each atlas with its regions, each map with the files of its tilesets, and each sound. An atlas
// that is a `.skeleton` bakes once, as the play begins.
//
// An atlas that is the `.json` or the `.skel` of a skeleton of Spine imports first. The atlas beside that file cuts
// into the folder of its art, and then the skeleton bakes (spine.h). Then the scene of the game comes, and each of its
// images reads once. The play multiplies the colors of each image by their alpha, except the pages of an atlas whose
// pages hold them so.
//
// Last, the play makes its drawn set at the scale of the window, where the caller gives that scale. Each input file
// reads once into one cell at its size, and that cell goes back after the read. What the play keeps, it keeps on the
// persistent tier: the process reads it once and keeps it while it runs. The game compositor and the runner each make
// a play through this one call (play.c, play_image.c, play_scale.c, play_sound.c, runner.c)
#ifndef REDDO2D_PLAY_H
#define REDDO2D_PLAY_H
#include "../../base/callback_cfg/callback_cfg.h"
#include "../audio/audio.h"
#include "scene.h"
#include "sheet.h"

typedef struct Reddo2dPlayCfg Reddo2dPlayCfg;

// The texts of the files of a play that an editor holds, which the play reads in place of the files. A call gives the
// text of the file at `path` to `each` with `context`, and answers 1. It answers 0 where the editor holds no text of
// that file, and then the play reads the file
typedef int (*Reddo2dOpenTexts)(const char *path, void (*each)(const EachTextLengthCfg *args), void *context);

// A companion of a page that a bake of the play gave: the place of its atlas, its page and its kind
// (REDDO2D_COMPANION_*). Then comes its raster in a cell of the play
typedef struct
{
    unsigned int file;
    unsigned int page;
    unsigned int kind;
    Raster raster;
} Reddo2dPlayCompanion;

// A play. It holds the path of its game, and the open texts that an editor gives in place of its files, EMBED_NULL for
// none. It holds the game, and the cell of the tables of the game. It holds each atlas, and the cell of its regions and
// its pages. It holds whether the atlas is a skeleton that the play baked, with the pages of the bake.
//
// It holds the normal maps and the masks of those pages in one list, with their count. A page with no companion is not
// in the list. A scene names REDDO2D_SCENE_BASES pages at most, and each has two of them at most. A skeleton that two
// atlases name gives them for the first of the two alone. The scene has one image for each page of the two.
//
// It holds the live limbs of a skeleton of strokes alone, and their cell (live.h). It holds each map, and the list of
// the atlases and of the maps that the scene and the world take.
//
// It holds the scene, and the raster of each of its images at the scale 1, with whether the play took its cell. Then
// it holds the drawn images at the drawn scale of the scene, with whether the play took each cell and their count. It
// holds the sheet that a bake works through, and the atlases and the maps that it read. It holds each sound of the game
// at AUDIO_RATE, its cell, and the count of the sounds that it read. Then it holds the path of the file of a refusal
// and its line. Last, it holds the font of the texts of the game, and whether the play read it
typedef struct
{
    char game_path[REDDO2D_MAP_PATH_BYTES];
    Reddo2dOpenTexts open_texts;
    Reddo2dGame game;
    void *game_cell;
    FontProgram font;
    unsigned int font_read;
    Reddo2dAtlas atlases[REDDO2D_MAPS];
    void *atlas_cells[REDDO2D_MAPS];
    unsigned int baked[REDDO2D_MAPS];
    Raster pages[REDDO2D_MAPS][REDDO2D_PAGES];
    Reddo2dPlayCompanion companions[REDDO2D_COMPANIONS * REDDO2D_SCENE_BASES];
    unsigned int companions_count;
    Reddo2dLive lives[REDDO2D_MAPS];
    void *live_cells[REDDO2D_MAPS];
    Reddo2dMap maps[REDDO2D_MAPS];
    const Reddo2dAtlas *atlas_list[REDDO2D_MAPS];
    const Reddo2dMap *map_list[REDDO2D_MAPS];
    Reddo2dScene scene;
    Raster images[REDDO2D_SCENE_IMAGES];
    unsigned int taken[REDDO2D_SCENE_IMAGES];
    Raster drawn[REDDO2D_SCENE_IMAGES];
    unsigned int drawn_taken[REDDO2D_SCENE_IMAGES];
    unsigned int drawn_count;
    Reddo2dSheet sheet;
    unsigned int atlases_read;
    unsigned int maps_read;
    AudioSound sounds[REDDO2D_SOUNDS];
    void *sound_cells[REDDO2D_SOUNDS];
    unsigned int sounds_read;
    char path[REDDO2D_MAP_PATH_BYTES];
    unsigned int line;
} Reddo2dPlay;

// The game at `path` made into `play`, with its cells from `owner`. Its drawn set comes at the whole scale `scale` as
// reddo2d_play_scaled makes it. A scale of 0 makes no drawn set, and the caller makes it through reddo2d_play_scaled
// when it knows the scale of its window. Where `text` is not EMBED_NULL, its `length` bytes are the game in place of
// the file at `path`. The other files of the game read from beside `path`.
//
// Where `open_texts` is not EMBED_NULL, each text file of the game reads through it first: the game, each atlas, each
// skeleton, each map and each tileset. Thus an editor gives the texts of its views before a save.
//
// The answer is REDDO2D_READ, or a refusal of a read of game_format.md, of atlas.h, of map.h, of sheet.h or of
// scene.h. A refusal puts the path of its file into the path of the play. It puts its line into the line of the play,
// 0 where it names no line. A file that does not read is REDDO2D_UNREAD, and a file past 64 MiB is REDDO2D_TOO_LARGE.
// A refusal gives back each cell of the play
unsigned int reddo2d_play_made(const Reddo2dPlayCfg *args);
// The drawn images and the drawn frames of `play` made again at the whole scale `scale` of the window, 1 where it is
// 0. The world keeps the boxes of its sprites at the scale 1. Thus a replay plays the same at each scale.
//
// At the scale 1 the drawn set is the set that the play read. At a larger scale each skeleton bakes again at the
// scale, with its normal maps and its masks, and each SVG paints at the scale. Each PNG takes each pixel as a square of
// that side. The cells of the last drawn set go back first. The answer is REDDO2D_READ, or a refusal put into the play
// (play_scale.c)
unsigned int reddo2d_play_scaled(const Reddo2dPlayCfg *args);
// Each drawn image of `play` given to `compositor` at its handle. Then the texts bake as reddo2d_play_texts bakes them
unsigned int reddo2d_play_shown(const Reddo2dPlayCfg *args);
// Each glyph of the texts of the game baked once into the atlas of `compositor` at the whole scale `scale` of the
// window. The bake takes one cell from `owner`, and the call gives it back. The answer is REDDO2D_READ, or a refusal of
// reddo2d_scene_texts put into the play at the line of its rule
unsigned int reddo2d_play_texts(const Reddo2dPlayCfg *args);
// The path into `path_out` of `name` from the folder of the file at `path`, as the play reads each file of a game.
// The answer is REDDO2D_READ, or REDDO2D_TEXT_LONG for a path past REDDO2D_MAP_PATH_BYTES
unsigned int reddo2d_play_beside(const Reddo2dPlayCfg *args);
// The text file at `path` read into one cell from `owner` on the temporary tier, with a 0 after its bytes. Where the
// open texts of `play_read` hold a text of the file, the cell takes that text, else the text of the disk. The cell goes
// into `text_out` and its bytes into `length_out`, and the caller gives the cell back. The answer is REDDO2D_READ,
// REDDO2D_UNREAD for a file that does not read, REDDO2D_TOO_LARGE, or REDDO2D_NO_CELL
unsigned int reddo2d_play_text_read(const Reddo2dPlayCfg *args);
// Each cell of `play` given back to `owner`
void reddo2d_play_ended(const Reddo2dPlayCfg *args);

struct Reddo2dPlayCfg
{
    Reddo2dPlay *play;
    const Reddo2dPlay *play_read;
    const char *path;
    const char *text;
    unsigned int length;
    Reddo2dOpenTexts open_texts;
    const CellOwner *owner;
    Compositor *compositor;
    unsigned int scale;
    const char *name;
    char *path_out;
    char **text_out;
    unsigned int *length_out;
};

typedef struct
{
    unsigned int (*made)(const Reddo2dPlayCfg *args);
    unsigned int (*scaled)(const Reddo2dPlayCfg *args);
    unsigned int (*shown)(const Reddo2dPlayCfg *args);
    unsigned int (*texts)(const Reddo2dPlayCfg *args);
    void (*ended)(const Reddo2dPlayCfg *args);
    unsigned int (*beside)(const Reddo2dPlayCfg *args);
    unsigned int (*text_read)(const Reddo2dPlayCfg *args);
} Reddo2dPlayNs;
EMBED_TABLE_LAYOUT(Reddo2dPlayNs, made, scaled, shown, texts, ended, beside, text_read);
EMBED_TABLE_STORAGE Reddo2dPlayNs reddo2d_play EMBED_UNUSED = {
    .made = reddo2d_play_made,
    .scaled = reddo2d_play_scaled,
    .shown = reddo2d_play_shown,
    .texts = reddo2d_play_texts,
    .ended = reddo2d_play_ended,
    .beside = reddo2d_play_beside,
    .text_read = reddo2d_play_text_read,
};

#endif
