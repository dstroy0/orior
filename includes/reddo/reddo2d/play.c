// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// play.c: the make of a play, in the order of what each step needs. The game comes first, as it names the other
// files. Then the atlases and the maps come, then the scene that reads them, and the images that the scene names. Last
// is the drawn set at the scale of the window. The font of the texts comes after the game. A refusal at any step ends
// the play, and each cell that it took goes back
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "play_internal.h"
#include "spine.h"
#include "verba_scribo/verba_linea.h"

// the end of the path of an atlas that is a skeleton, which the play bakes
static const char s_skeleton_end[] = ".skeleton";
// the end of the path of an atlas that is a skeleton of Spine, which the play imports, then bakes
static const char s_spine_end[] = ".json";
static const char s_spine_binary_end[] = ".skel";
_Static_assert(EMBED_SIZEOF(s_spine_end) == EMBED_SIZEOF(s_spine_binary_end),
               "the two ends of a file of Spine have one length");
// the pixel of a companion where no image has one: the flat normal, and white
#define PLAY_NORMAL_FLAT 0xff8080ffu
#define PLAY_MASK_WHITE 0xffffffffu

// A bake of the play. It holds the play and the place of the atlas. It holds the table of its pages, and the table of
// its companions, EMBED_NULL for the list of the play. Then it holds the owner of their cells. Its answer is
// REDDO2D_NO_CELL where a page or a companion found no cell, and REDDO2D_TABLE_FULL where a companion found no room in
// its table
typedef struct
{
    Reddo2dPlay *play;
    unsigned int file;
    Raster *pages;
    Raster *companions;
    const CellOwner *owner;
    unsigned int answer;
} PlayBake;

// The first byte of the name of the file at `path`, after its last separator of either kind. A path with no separator
// is a bare name, and the name starts at the path
static const char *play_name_start(const char *path)
{
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = REDDO2D_MAP_PATH_BYTES, .byte = '/');
    const char *const back =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = REDDO2D_MAP_PATH_BYTES, .byte = '\\');
    const char *const last = ((slash != EMBED_NULL) && ((back == EMBED_NULL) || (slash > back))) ? slash : back;
    return (last != EMBED_NULL) ? (last + 1u) : path;
}

unsigned int play_beside(char *out, const char *file, const char *name)
{
    const char *const start = play_name_start(file);
    VerbaLinea line = mmgr_line_over(out, REDDO2D_MAP_PATH_BYTES);
    // the name starts inside the path, at or after its start
    (void)mmgr_line_put_n(&line, file, (embed_word)(start - file));
    mmgr_line_put(&line, name);
    return (mmgr_line_finish(&line) > 0u) ? REDDO2D_READ : REDDO2D_TEXT_LONG;
}

unsigned int play_file_read(const char *path, const CellOwner *owner, char **text_out, unsigned int *length_out)
{
    unsigned long long size = 0ULL;
    if (!platform_file_size(path, &size))
    {
        return REDDO2D_UNREAD;
    }
    if (size > PLAY_FILE_BYTES)
    {
        return REDDO2D_TOO_LARGE;
    }
    char *const text = (char *)g_platform_guard->temporary_buf_alloc(size + 1ULL, owner);
    if (text == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned long long got = 0ULL;
    if (!platform_file_read(path, text, size, &got) || (got != size))
    {
        g_platform_guard->buf_release(text, owner);
        return REDDO2D_UNREAD;
    }
    text[size] = '\0';
    *text_out = text;
    // a file of the play is 64 MiB at most, which an unsigned int holds
    *length_out = (unsigned int)size;
    return REDDO2D_READ;
}

// The copy of a text that an editor gives: the owner of its cell, the cell and its bytes, and the answer of the copy
typedef struct
{
    const CellOwner *owner;
    char *text;
    unsigned int length;
    unsigned int answer;
} PlayTextCopy;

// the text of the context copied into one cell of its owner on the temporary tier, with a 0 after its bytes
static void play_text_copied(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the copy of the text
    PlayTextCopy *const copy = (PlayTextCopy *)args->context;
    copy->answer = (args->length > PLAY_FILE_BYTES) ? REDDO2D_TOO_LARGE : REDDO2D_READ;
    copy->text = (copy->answer == REDDO2D_READ)
                     ? (char *)g_platform_guard->temporary_buf_alloc(args->length + 1ULL, copy->owner)
                     : EMBED_NULL;
    copy->answer = ((copy->answer == REDDO2D_READ) && (copy->text == EMBED_NULL)) ? REDDO2D_NO_CELL : copy->answer;
    if (copy->answer != REDDO2D_READ)
    {
        return;
    }
    // the text is at most PLAY_FILE_BYTES, as checked
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copy->text, .src = args->text, .bytes = (embed_word)args->length);
    copy->text[args->length] = '\0';
    // a file of the play is 64 MiB at most, which an unsigned int holds
    copy->length = (unsigned int)args->length;
}

unsigned int play_text_read(const Reddo2dPlay *play, const char *path, const CellOwner *owner, char **text_out,
                            unsigned int *length_out)
{
    PlayTextCopy copy = {.owner = owner, .text = EMBED_NULL, .length = 0u, .answer = REDDO2D_UNREAD};
    if ((play->open_texts == EMBED_NULL) || !play->open_texts(path, play_text_copied, &copy))
    {
        return play_file_read(path, owner, text_out, length_out);
    }
    *text_out = copy.text;
    *length_out = copy.length;
    return copy.answer;
}

unsigned int play_refused(Reddo2dPlay *play, const char *path, unsigned int line, unsigned int answer)
{
    VerbaLinea text = mmgr_line_over(play->path, REDDO2D_MAP_PATH_BYTES);
    mmgr_line_put(&text, path);
    (void)mmgr_line_finish(&text);
    play->line = line;
    return answer;
}

// The game of the play read from the `given_length` bytes at `given`, else from its path, its tables in a cell of
// their own. The call gives back only the text that it read from the file
static unsigned int play_game_read(Reddo2dPlay *play, const char *given, unsigned int given_length,
                                   const CellOwner *owner)
{
    char *read = EMBED_NULL;
    unsigned int length = given_length;
    unsigned int answer =
        (given != EMBED_NULL) ? REDDO2D_READ : play_text_read(play, play->game_path, owner, &read, &length);
    if (answer != REDDO2D_READ)
    {
        return play_refused(play, play->game_path, 0u, answer);
    }
    const char *const text = (given != EMBED_NULL) ? given : read;
    Reddo2dGameCounts counts;
    answer = EMBED_CALL(reddo2d_game.counted, Reddo2dGameCfg, .text = text, .length = length, .counts_out = &counts);
    const unsigned long long bytes =
        (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_game.bytes, Reddo2dGameCfg, .counts = &counts) : 0ULL;
    // The tables last as long as the play, past this call: the persistent tier
    play->game_cell = (answer == REDDO2D_READ) ? g_platform_guard->persistent_buf_alloc(bytes, owner) : EMBED_NULL;
    answer = ((answer == REDDO2D_READ) && (play->game_cell == EMBED_NULL)) ? REDDO2D_NO_CELL : answer;
    unsigned int line = 0u;
    if (answer == REDDO2D_READ)
    {
        EMBED_CALL(reddo2d_game.laid, Reddo2dGameCfg, .counts = &counts, .cell = play->game_cell, .game = &play->game);
        answer = EMBED_CALL(reddo2d_game.read, Reddo2dGameCfg, .text = text, .length = length, .game = &play->game,
                            .owner = owner, .line_out = &line);
    }
    if (read != EMBED_NULL)
    {
        g_platform_guard->buf_release(read, owner);
    }
    return (answer == REDDO2D_READ) ? answer : play_refused(play, play->game_path, line, answer);
}

// The answer of reddo2d for each answer of the read of a font, in the order of the font's codes (font_program.h). A
// fault of the order of a font goes as a name that names nothing, and a fault of its bounds as a full table
#define PLAY_FONT_ANSWERS 22u
static const unsigned int s_font_answers[PLAY_FONT_ANSWERS] = {
    REDDO2D_READ,       REDDO2D_NO_CELL,    REDDO2D_TOO_LARGE,    REDDO2D_NOT_TEXT,     REDDO2D_NO_HEAD,
    REDDO2D_UNKNOWN,    REDDO2D_WORD_COUNT, REDDO2D_NUMBER,       REDDO2D_RANGE,        REDDO2D_TEXT_LONG,
    REDDO2D_UNKNOWN,    REDDO2D_TWICE,      REDDO2D_NAME_UNKNOWN, REDDO2D_NAME_UNKNOWN, REDDO2D_TABLE_FULL,
    REDDO2D_TABLE_FULL, REDDO2D_UNKNOWN,    REDDO2D_NAME_UNKNOWN, REDDO2D_BLOCK,        REDDO2D_BUDGET,
    REDDO2D_RANGE,      REDDO2D_UNKNOWN};

// The font of the texts of the game read from beside the game. The play keeps it on the persistent tier, as the glyphs
// bake from it after the make, and gives it back at its end. A game with no `font` line reads none. The answer is
// REDDO2D_READ, or a refusal put into the play
static unsigned int play_font_read(Reddo2dPlay *play, const CellOwner *owner)
{
    const Reddo2dGame *const game = &play->game;
    if (game->font_line == 0u)
    {
        return REDDO2D_READ;
    }
    char path[REDDO2D_MAP_PATH_BYTES];
    if (play_beside(path, play->game_path, game->font) != REDDO2D_READ)
    {
        return play_refused(play, play->game_path, game->font_line, REDDO2D_TEXT_LONG);
    }
    char *text = EMBED_NULL;
    unsigned int length = 0u;
    const unsigned int answer = play_file_read(path, owner, &text, &length);
    if (answer != REDDO2D_READ)
    {
        return play_refused(play, path, 0u, answer);
    }
    unsigned int line = 0u;
    const unsigned int read = EMBED_CALL(font_program.read, FontProgramCfg, .text = text, .size = length,
                                         .owner = owner, .program_out = &play->font, .line_out = &line, .kept = 1);
    g_platform_guard->buf_release(text, owner);
    play->font_read = (read == FONT_READ) ? 1u : 0u;
    const unsigned int refusal = (read < PLAY_FONT_ANSWERS) ? s_font_answers[read] : REDDO2D_UNKNOWN;
    return (read == FONT_READ) ? REDDO2D_READ : play_refused(play, path, line, refusal);
}

// the copy of the page `page` of a bake, which lasts while the play does
static void play_page_put(void *context, unsigned int page, const Raster *raster)
{
    PlayBake *const bake = (PlayBake *)context;
    const unsigned long long bytes = (unsigned long long)raster->width * raster->height * EMBED_SIZEOF(Color);
    Color *const pixels = (Color *)g_platform_guard->persistent_buf_alloc(bytes, bake->owner);
    if ((pixels == EMBED_NULL) || (page >= REDDO2D_PAGES))
    {
        bake->answer = REDDO2D_NO_CELL;
        g_platform_guard->buf_release(pixels, bake->owner);
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pixels, .src = raster->pixels, .bytes = (embed_word)bytes);
    bake->pages[page] = (Raster){.width = raster->width, .height = raster->height, .pixels = pixels};
}

// Whether `raster` is the pixels of no companion of the kind `kind` alone: the flat normal, or white (bake.h)
static int play_companion_plain(unsigned int kind, const Raster *raster)
{
    const Color none = (kind == REDDO2D_COMPANION_NORMALS) ? PLAY_NORMAL_FLAT : PLAY_MASK_WHITE;
    const embed_word pixels = (embed_word)raster->width * raster->height;
    // a raster of one color is the same as itself one pixel on
    return (pixels != 0u) && (raster->pixels[0] == none) &&
           ((pixels == 1u) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = raster->pixels, .other = raster->pixels + 1u,
                                          .bytes = (pixels - 1u) * EMBED_SIZEOF(Color)) == 0));
}

// Whether an atlas of the game of `play` before the atlas `file` names the same file. The scene has one image for each
// page of the two, and that image is the page of the first (scene.c)
static int play_atlas_shared(const Reddo2dPlay *play, unsigned int file)
{
    int shared = 0;
    for (unsigned int at = 0u; !shared && (at < file); at += 1u)
    {
        shared = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = play->game.atlases[at].path,
                            .other = play->game.atlases[file].path, .cap = REDDO2D_PATH_BYTES);
    }
    return shared;
}

// The copy of the companion `kind` of the page `page` of a bake. It goes into the list of the play, or into the table
// of the bake where the bake has one. Its cell is persistent, as the compositor reads the pixels while the play lasts.
//
// A companion with nothing on it takes no cell and no place. The list also has no companion of an atlas whose file an
// atlas before it names, as the scene reads those of the first
static void play_companion_put(void *context, unsigned int kind, unsigned int page, const Raster *raster)
{
    PlayBake *const bake = (PlayBake *)context;
    Reddo2dPlay *const play = bake->play;
    const int listed = bake->companions == EMBED_NULL;
    if (play_companion_plain(kind, raster) || (listed && play_atlas_shared(play, bake->file)))
    {
        return;
    }
    const int full = listed ? (play->companions_count == (REDDO2D_COMPANIONS * REDDO2D_SCENE_BASES))
                            : (page >= REDDO2D_SCENE_IMAGES);
    if (full)
    {
        bake->answer = REDDO2D_TABLE_FULL;
        return;
    }
    const unsigned long long bytes = (unsigned long long)raster->width * raster->height * EMBED_SIZEOF(Color);
    Color *const pixels = (Color *)g_platform_guard->persistent_buf_alloc(bytes, bake->owner);
    if (pixels == EMBED_NULL)
    {
        bake->answer = REDDO2D_NO_CELL;
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pixels, .src = raster->pixels, .bytes = (embed_word)bytes);
    const Raster copy = {.width = raster->width, .height = raster->height, .pixels = pixels};
    if (!listed)
    {
        bake->companions[(kind * REDDO2D_SCENE_IMAGES) + page] = copy;
        return;
    }
    play->companions[play->companions_count] =
        (Reddo2dPlayCompanion){.file = bake->file, .page = page, .kind = kind, .raster = copy};
    play->companions_count += 1u;
}

// One cell of the play for the tables of the atlas `file`, `regions` regions and then `pages` pages. The cell lasts
// while the play does. The answer is REDDO2D_READ or REDDO2D_NO_CELL
static unsigned int play_atlas_laid(Reddo2dPlay *play, unsigned int file, unsigned int regions, unsigned int pages,
                                    const CellOwner *owner)
{
    // each region and each page is a line of a text of PLAY_FILE_BYTES at most, or of a bake inside its bounds. Thus
    // the bytes of both fit a size
    const embed_word regions_bytes = (embed_word)regions * EMBED_SIZEOF(Reddo2dAtlasRegion);
    unsigned char *const cell = (unsigned char *)g_platform_guard->persistent_buf_alloc(
        regions_bytes + ((embed_word)pages * EMBED_SIZEOF(Reddo2dAtlasPage)) + 8u, owner);
    play->atlas_cells[file] = cell;
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    // a page and a region hold numbers of 32 bits at most, and so the pages follow the regions in line
    play->atlases[file] = (Reddo2dAtlas){.pages = (Reddo2dAtlasPage *)(void *)(cell + regions_bytes),
                                         .pages_room = pages,
                                         .regions = (Reddo2dAtlasRegion *)(void *)cell,
                                         .regions_room = regions};
    return REDDO2D_READ;
}

// The atlas of the sheet of `play` copied into the atlas `file` with its regions and its pages, as the sheet gives its
// own back. The answer is REDDO2D_READ or REDDO2D_NO_CELL
static unsigned int play_atlas_kept(Reddo2dPlay *play, unsigned int file, const CellOwner *owner)
{
    const Reddo2dAtlas *const baked = &play->sheet.atlas;
    Reddo2dAtlas *const atlas = &play->atlases[file];
    if (play_atlas_laid(play, file, baked->regions_count, baked->pages_count, owner) != REDDO2D_READ)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = atlas->regions, .src = baked->regions,
               .bytes = (embed_word)baked->regions_count * EMBED_SIZEOF(Reddo2dAtlasRegion));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = atlas->pages, .src = baked->pages,
               .bytes = (embed_word)baked->pages_count * EMBED_SIZEOF(Reddo2dAtlasPage));
    atlas->regions_count = baked->regions_count;
    atlas->pages_count = baked->pages_count;
    return REDDO2D_READ;
}

// The live limbs of the sheet copied into a cell of the play, where the skeleton plays live. The answer is
// REDDO2D_READ or REDDO2D_NO_CELL
static unsigned int play_live_kept(Reddo2dPlay *play, unsigned int file, const CellOwner *owner)
{
    const Reddo2dLive *const live = &play->sheet.live;
    if (play->sheet.live_cell == EMBED_NULL)
    {
        return REDDO2D_READ;
    }
    const unsigned long long bytes = EMBED_CALL(reddo2d_live.bytes, Reddo2dLiveCfg, .capsules = live->capsules_count,
                                                .frames = live->frames, .slots = live->slots);
    // The limbs last as long as the play, past this call: the persistent tier
    play->live_cells[file] = g_platform_guard->persistent_buf_alloc(bytes + 8ULL, owner);
    if (play->live_cells[file] == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    // the tables lie in one cell, the capsules first, as reddo2d_live_laid lays them
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = play->live_cells[file], .src = live->capsules, .bytes = (embed_word)bytes);
    EMBED_CALL(reddo2d_live.laid, Reddo2dLiveCfg, .capsules = live->capsules_count, .frames = live->frames,
               .slots = live->slots, .live = &play->lives[file], .cell = play->live_cells[file]);
    return REDDO2D_READ;
}

// whether the path `path` ends in `end` of `end_bytes` bytes, its 0 among them
static int play_ends(const char *path, const char *end, embed_word end_bytes)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = REDDO2D_MAP_PATH_BYTES);
    return (length + 1u >= end_bytes) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = path + length + 1u - end_bytes,
                                                     .other = end, .bytes = end_bytes) == 0);
}

// whether the path `path` is the JSON or the binary of a skeleton of Spine
static embed_bool play_of_spine(const char *path)
{
    return play_ends(path, s_spine_end, EMBED_SIZEOF(s_spine_end)) ||
           play_ends(path, s_spine_binary_end, EMBED_SIZEOF(s_spine_binary_end));
}

// The JSON or the binary of Spine at `path`, `length` bytes at `text`, written onto `skeleton_out` as the text of a
// skeleton. The skeleton takes the name of the file without its end. Then the atlas beside the JSON cuts into the
// folder of the art, before the bake reads that art. A head with no box takes the box of its setup pose. A
// folder with more atlases gives the images that the skeleton names. An import into a project does the same.
//
// The answer is REDDO2D_READ, or a refusal put into the play. A refusal of the import names its line in the JSON. A
// refusal of the cut names its file and its line in the atlas
static unsigned int play_spine_imported(Reddo2dPlay *play, const char *path, const char *text, unsigned int length,
                                        PlatformText *skeleton_out, const CellOwner *owner)
{
    const char *const start = play_name_start(path);
    const embed_word path_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = REDDO2D_MAP_PATH_BYTES);
    const char *const end = path + path_length + 1u - EMBED_SIZEOF(s_spine_end);
    char name[REDDO2D_CHAIN_BYTES];
    VerbaLinea name_line = mmgr_line_over(name, REDDO2D_CHAIN_BYTES);
    // The caller checks the end of the path first. A separator is never in the end, and so the end is at or after
    // the start of the name
    (void)mmgr_line_put_n(&name_line, start, (embed_word)(end - start));
    if (mmgr_line_finish(&name_line) == 0u)
    {
        return play_refused(play, path, 0u, REDDO2D_TEXT_LONG);
    }
    unsigned int line = 0u;
    unsigned int boxed = 0u;
    char images[REDDO2D_CHAIN_BYTES];
    // the images that the skeleton names grow across many writes, as the text of the skeleton does
    PlatformText parts;
    // the place of an owner is a row of the list of owners, which an unsigned int holds
    platform_text_begun(&parts, PLAY_FILE_BYTES, platform_owner_place(owner), PLATFORM_TIER_MOVABLE);
    unsigned int answer = EMBED_CALL(reddo2d_spine.imported, Reddo2dSpineCfg, .text = text, .length = length,
                                     .name = name, .text_out = skeleton_out, .owner = owner, .line_out = &line,
                                     .images_out = images, .parts = &parts, .boxed_out = &boxed);
    if ((answer == REDDO2D_READ) && (boxed == 0u))
    {
        answer = EMBED_CALL(reddo2d_spine.boxed, Reddo2dSpineCfg, .text_out = skeleton_out, .owner = owner,
                            .line_out = &line);
        // a line of the text of the import is no line of the JSON
        line = 0u;
    }
    if (answer != REDDO2D_READ)
    {
        platform_text_ended(&parts);
        return play_refused(play, path, line, answer);
    }
    char refused[REDDO2D_ART_PATH];
    const unsigned int cut =
        EMBED_CALL(reddo2d_spine.cut, Reddo2dSpineCfg, .path = path, .images = images, .text_out = skeleton_out,
                   .parts = &parts, .owner = owner, .line_out = &line, .path_out = refused);
    platform_text_ended(&parts);
    // a cut that refuses before it names a file names the JSON
    return (cut == REDDO2D_READ) ? cut : play_refused(play, (refused[0u] != '\0') ? refused : path, line, cut);
}

unsigned int play_sheet_baked(Reddo2dPlay *play, unsigned int file, const char *path, unsigned int scale,
                              unsigned int live, Raster *pages, Raster *companions, const CellOwner *owner)
{
    char folder[REDDO2D_MAP_PATH_BYTES];
    (void)play_beside(folder, path, ".");
    char *read = EMBED_NULL;
    unsigned int length = 0u;
    unsigned int answer = play_text_read(play, path, owner, &read, &length);
    if (answer != REDDO2D_READ)
    {
        return play_refused(play, path, 0u, answer);
    }
    // The import of a skeleton of Spine grows across many writes, and so it takes the movable tier, as each text of a
    // run does. The JSON goes back after the import, and the bake reads the text of the import
    const embed_bool of_spine = play_of_spine(path);
    PlatformText imported;
    // the place of an owner is a row of the list of owners, which an unsigned int holds
    platform_text_begun(&imported, PLAY_FILE_BYTES, platform_owner_place(owner), PLATFORM_TIER_MOVABLE);
    const char *text = read;
    if (of_spine)
    {
        answer = play_spine_imported(play, path, read, length, &imported, owner);
        g_platform_guard->buf_release(read, owner);
        read = EMBED_NULL;
        text = (answer == REDDO2D_READ) ? platform_text_bytes(&imported) : EMBED_NULL;
        answer =
            ((answer == REDDO2D_READ) && (text == EMBED_NULL)) ? play_refused(play, path, 0u, REDDO2D_NO_CELL) : answer;
        // the text of the import is PLAY_FILE_BYTES at most, which an unsigned int holds
        length = (unsigned int)platform_text_size(&imported);
    }
    if (answer != REDDO2D_READ)
    {
        platform_text_ended(&imported);
        return answer;
    }
    PlayBake bake = {play, file, pages, companions, owner, REDDO2D_READ};
    unsigned int line = 0u;
    unsigned int step = REDDO2D_SHEET_SKELETON;
    answer = EMBED_CALL(reddo2d_sheet.made, Reddo2dSheetCfg, .text = text, .length = length, .folder = folder,
                        .page_side = REDDO2D_BAKE_SIDE, .scale = scale, .live = live, .page_put = play_page_put,
                        .companion_put = play_companion_put, .context = &bake, .sheet = &play->sheet, .owner = owner,
                        .line_out = &line, .step_out = &step);
    g_platform_guard->buf_release(read, owner);
    platform_text_ended(&imported);
    if ((answer == REDDO2D_READ) && (bake.answer != REDDO2D_READ))
    {
        EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = &play->sheet, .owner = owner);
        answer = bake.answer;
    }
    char art[REDDO2D_MAP_PATH_BYTES];
    const int of_art = (answer != REDDO2D_READ) && (step == REDDO2D_SHEET_ART) &&
                       (play_beside(art, path, play->sheet.skeleton.images) == REDDO2D_READ);
    // a line of the imported text is not a line of the JSON, and thus a refusal of the skeleton names no line
    const unsigned int refused_line = (of_spine && !of_art) ? 0u : line;
    return (answer == REDDO2D_READ) ? answer : play_refused(play, of_art ? art : path, refused_line, answer);
}

// The skeleton at `path` baked into the atlas `file` of the play, with its pages. The answer is REDDO2D_READ, or a
// refusal of its sheet at its file, the skeleton or its art
static unsigned int play_skeleton_baked(Reddo2dPlay *play, unsigned int file, const char *path, const CellOwner *owner)
{
    play->baked[file] = 1u;
    unsigned int answer = play_sheet_baked(play, file, path, 1u, 1u, play->pages[file], EMBED_NULL, owner);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    answer = play_atlas_kept(play, file, owner);
    answer = (answer == REDDO2D_READ) ? play_live_kept(play, file, owner) : answer;
    EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = &play->sheet, .owner = owner);
    return (answer == REDDO2D_READ) ? answer : play_refused(play, path, 0u, answer);
}

// The atlas `file` of the game read, or baked where it is a skeleton. The answer is REDDO2D_READ, or a refusal put
// into the play
static unsigned int play_atlas_read(Reddo2dPlay *play, unsigned int file, const CellOwner *owner)
{
    char path[REDDO2D_MAP_PATH_BYTES];
    const Reddo2dGameFile *const named = &play->game.atlases[file];
    if (play_beside(path, play->game_path, named->path) != REDDO2D_READ)
    {
        return play_refused(play, play->game_path, named->line, REDDO2D_TEXT_LONG);
    }
    if (play_ends(path, s_skeleton_end, EMBED_SIZEOF(s_skeleton_end)) || play_of_spine(path))
    {
        return play_skeleton_baked(play, file, path, owner);
    }
    char *text = EMBED_NULL;
    unsigned int length = 0u;
    unsigned int answer = play_text_read(play, path, owner, &text, &length);
    if (answer != REDDO2D_READ)
    {
        return play_refused(play, path, 0u, answer);
    }
    unsigned int pages = 0u;
    unsigned int regions = 0u;
    unsigned int line = 0u;
    answer = EMBED_CALL(reddo2d_atlas.counted, Reddo2dAtlasCfg, .text = text, .length = length, .pages_out = &pages,
                        .regions_out = &regions);
    answer = (answer == REDDO2D_READ) ? play_atlas_laid(play, file, regions, pages, owner) : answer;
    answer = (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_atlas.read, Reddo2dAtlasCfg, .text = text, .length = length,
                                                   .atlas = &play->atlases[file], .owner = owner, .line_out = &line)
                                      : answer;
    g_platform_guard->buf_release(text, owner);
    return (answer == REDDO2D_READ) ? answer : play_refused(play, path, line, answer);
}

// The text of the file at `path` read into the map `map`, or into its tileset `tileset` where `tileset` is not
// REDDO2D_NONE. The answer is REDDO2D_READ, or a refusal put into the play
static unsigned int play_map_part_read(Reddo2dPlay *play, Reddo2dMap *map, const char *path, unsigned int tileset,
                                       const CellOwner *owner)
{
    char *text = EMBED_NULL;
    unsigned int length = 0u;
    unsigned int answer = play_text_read(play, path, owner, &text, &length);
    if (answer != REDDO2D_READ)
    {
        return play_refused(play, path, 0u, answer);
    }
    unsigned int line = 0u;
    answer = (tileset == REDDO2D_NONE)
                 ? EMBED_CALL(reddo2d_map.read, Reddo2dMapCfg, .text = text, .length = length, .map = map,
                              .persistent = 1u, .owner = owner, .line_out = &line)
                 : EMBED_CALL(reddo2d_map.tileset_read, Reddo2dMapCfg, .text = text, .length = length, .map = map,
                              .tileset = tileset, .persistent = 1u, .owner = owner, .line_out = &line);
    g_platform_guard->buf_release(text, owner);
    return (answer == REDDO2D_READ) ? answer : play_refused(play, path, line, answer);
}

// The map `file` of the game read with the file of each tileset that has one, and finished. The answer is
// REDDO2D_READ, or a refusal put into the play
static unsigned int play_map_read(Reddo2dPlay *play, unsigned int file, const CellOwner *owner)
{
    char path[REDDO2D_MAP_PATH_BYTES];
    const Reddo2dGameFile *const named = &play->game.maps[file];
    if (play_beside(path, play->game_path, named->path) != REDDO2D_READ)
    {
        return play_refused(play, play->game_path, named->line, REDDO2D_TEXT_LONG);
    }
    Reddo2dMap *const map = &play->maps[file];
    unsigned int answer = play_map_part_read(play, map, path, REDDO2D_NONE, owner);
    play->maps_read += (answer == REDDO2D_READ) ? 1u : 0u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < map->tilesets_count); at += 1u)
    {
        char tileset[REDDO2D_MAP_PATH_BYTES];
        const int own = map->tilesets[at].source[0] != '\0';
        answer = !own ? REDDO2D_READ
                 : (play_beside(tileset, path, map->tilesets[at].source) == REDDO2D_READ)
                     ? play_map_part_read(play, map, tileset, at, owner)
                     : play_refused(play, path, map->tilesets[at].line, REDDO2D_TEXT_LONG);
    }
    unsigned int line = 0u;
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_map.finished, Reddo2dMapCfg, .map = map, .owner = owner, .line_out = &line)
                 : answer;
    return ((answer == REDDO2D_READ) || (play->path[0] != '\0')) ? answer : play_refused(play, path, line, answer);
}

unsigned int reddo2d_play_made(const Reddo2dPlayCfg *args)
{
    Reddo2dPlay *const play = args->play;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = play, .val = 0, .bytes = EMBED_SIZEOF(Reddo2dPlay));
    play->open_texts = args->open_texts;
    VerbaLinea line = mmgr_line_over(play->game_path, REDDO2D_MAP_PATH_BYTES);
    mmgr_line_put(&line, args->path);
    if (mmgr_line_finish(&line) == 0u)
    {
        return play_refused(play, "", 0u, REDDO2D_TEXT_LONG);
    }
    unsigned int answer = play_game_read(play, args->text, args->length, args->owner);
    answer = (answer == REDDO2D_READ) ? play_font_read(play, args->owner) : answer;
    for (unsigned int file = 0u; (answer == REDDO2D_READ) && (file < play->game.count.atlases); file += 1u)
    {
        answer = play_atlas_read(play, file, args->owner);
        play->atlas_list[file] = &play->atlases[file];
        play->atlases_read += 1u;
    }
    for (unsigned int file = 0u; (answer == REDDO2D_READ) && (file < play->game.count.maps); file += 1u)
    {
        answer = play_map_read(play, file, args->owner);
        play->map_list[file] = &play->maps[file];
    }
    answer = (answer == REDDO2D_READ) ? play_sounds_read(play, args->owner) : answer;
    unsigned int scene_line = 0u;
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_scene.made, Reddo2dSceneCfg, .scene = &play->scene, .game_read = &play->game,
                              .atlases = play->atlas_list, .maps = play->map_list, .lives = play->lives,
                              .owner = args->owner, .line_out = &scene_line)
                 : answer;
    answer = ((answer != REDDO2D_READ) && (play->path[0] == '\0'))
                 ? play_refused(play, play->game_path, scene_line, answer)
                 : answer;
    answer = (answer == REDDO2D_READ) ? play_images_read(play, args->owner) : answer;
    const unsigned int outlined =
        (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_scene.outlined, Reddo2dSceneCfg, .scene = &play->scene,
                                              .game_read = &play->game, .owner = args->owner, .images = play->images)
                                 : answer;
    answer = ((answer == REDDO2D_READ) && (outlined != REDDO2D_READ))
                 ? play_refused(play, play->game_path, 0u, outlined)
                 : answer;
    answer =
        ((answer == REDDO2D_READ) && (args->scale != 0u))
            ? EMBED_CALL(reddo2d_play.scaled, Reddo2dPlayCfg, .play = play, .scale = args->scale, .owner = args->owner)
            : answer;
    if (answer != REDDO2D_READ)
    {
        EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = play, .owner = args->owner);
    }
    return answer;
}

void reddo2d_play_ended(const Reddo2dPlayCfg *args)
{
    Reddo2dPlay *const play = args->play;
    for (unsigned int image = 0u; image < REDDO2D_SCENE_IMAGES; image += 1u)
    {
        g_platform_guard->buf_release((play->taken[image] != 0u) ? play->images[image].pixels : EMBED_NULL,
                                      args->owner);
        play->taken[image] = 0u;
        g_platform_guard->buf_release((play->drawn_taken[image] != 0u) ? play->drawn[image].pixels : EMBED_NULL,
                                      args->owner);
        play->drawn_taken[image] = 0u;
    }
    play->drawn_count = 0u;
    EMBED_CALL(reddo2d_scene.ended, Reddo2dSceneCfg, .scene = &play->scene, .owner = args->owner);
    for (unsigned int file = 0u; file < play->maps_read; file += 1u)
    {
        EMBED_CALL(reddo2d_map.ended, Reddo2dMapCfg, .map = &play->maps[file], .owner = args->owner);
    }
    for (unsigned int file = 0u; file < play->atlases_read; file += 1u)
    {
        for (unsigned int page = 0u; page < REDDO2D_PAGES; page += 1u)
        {
            g_platform_guard->buf_release(play->pages[file][page].pixels, args->owner);
            play->pages[file][page].pixels = EMBED_NULL;
        }
        g_platform_guard->buf_release(play->atlas_cells[file], args->owner);
        play->atlas_cells[file] = EMBED_NULL;
        g_platform_guard->buf_release(play->live_cells[file], args->owner);
        play->live_cells[file] = EMBED_NULL;
        play->lives[file] = (Reddo2dLive){0};
    }
    for (unsigned int at = 0u; at < play->companions_count; at += 1u)
    {
        g_platform_guard->buf_release(play->companions[at].raster.pixels, args->owner);
        play->companions[at].raster.pixels = EMBED_NULL;
    }
    play->companions_count = 0u;
    if (play->font_read != 0u)
    {
        EMBED_CALL(font_program.release, FontProgramCfg, .program = &play->font);
    }
    play->font_read = 0u;
    play_sounds_ended(play, args->owner);
    g_platform_guard->buf_release(play->game_cell, args->owner);
    play->game_cell = EMBED_NULL;
    play->maps_read = 0u;
    play->atlases_read = 0u;
}

unsigned int reddo2d_play_beside(const Reddo2dPlayCfg *args)
{
    return play_beside(args->path_out, args->path, args->name);
}

unsigned int reddo2d_play_text_read(const Reddo2dPlayCfg *args)
{
    return play_text_read(args->play_read, args->path, args->owner, args->text_out, args->length_out);
}
