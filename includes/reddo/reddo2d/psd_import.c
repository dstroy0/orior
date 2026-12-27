// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// psd_import.c: a PSD file as a skeleton. The import reads the records of the file and what their names ask for. Then
// it draws each image and puts it through the record of the import. The text of the skeleton comes last, as the places
// of its bones and its attachments come from the images.
//
// A new bone does not turn, and a bone of a skeleton that takes the import can. The place of an attachment thus goes
// through the frame of its bone
#include "psd_import.h"

#include "../../base/arith/arith.h"
#include "../../formats/psd/psd.h"
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "edit_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "png_write.h"
#include "psd_import_internal.h"
#include "statement.h"

// the settings of an import that a person did not change
#define PSD_PAD 1u
// the name of the bone round all others, and the frames of a second of the bake
#define PSD_ROOT "root"
#define PSD_FPS "fps 30\n"
// the least determinant of a bone that has an inverse
#define PSD_FRAME_LEAST 0.0000001
// the rounds of a place and of a scale
#define PSD_PLACE 100.0
#define PSD_SCALE 10000.0

// the words of the blends, by the numbers of psd.h
static const char *const s_blends[4] = {"normal", "additive", "multiply", "screen"};

void reddo2d_psd_import_begun(const Reddo2dPsdImportCfg *args)
{
    *args->settings = (Reddo2dPsdSettings){.scale = 1.0f, .pad = PSD_PAD, .trim = 1u, .hidden = 1u};
}

void reddo2d_psd_import_kept(const Reddo2dPsdImportCfg *args)
{
    const double *const value = args->file_read->value;
    // the read of the skeleton has the scale and the padding inside their bounds
    *args->settings = (Reddo2dPsdSettings){.scale = (float)value[REDDO2D_PSD_FILE_SCALE],
                                           .pad = (unsigned int)value[REDDO2D_PSD_FILE_PAD],
                                           .trim = value[REDDO2D_PSD_FILE_TRIM] != 0.0,
                                           .hidden = value[REDDO2D_PSD_FILE_HIDDEN] == 0.0,
                                           .clears = value[REDDO2D_PSD_FILE_DELETE] != 0.0,
                                           .into = 1u,
                                           .replace = value[REDDO2D_PSD_FILE_REPLACE] != 0.0};
}

void psd_source_put(const PsdImport *import, VerbaLinea *out)
{
    const Reddo2dPsdSettings *const settings = import->args->settings_read;
    mmgr_line_put(out, "psd ");
    statement_name_put(out, import->args->source);
    if ((settings->scale < 1.0f) || (settings->scale > 1.0f))
    {
        mmgr_line_put(out, " scale ");
        statement_float_put(out, (double)settings->scale);
    }
    if (settings->pad != PSD_PAD)
    {
        mmgr_line_put(out, " pad ");
        mmgr_line_decimal(out, settings->pad, 1u);
    }
    mmgr_line_put(out, (settings->trim == 0u) ? " trim false" : "");
    mmgr_line_put(out, (settings->hidden == 0u) ? " hidden true" : "");
    mmgr_line_put(out, (settings->clears != 0u) ? " delete true" : "");
    mmgr_line_put(out, (settings->replace != 0u) ? " replace true" : "");
    mmgr_line_ch(out, '\n');
}

// 1 where the last link of the chain `chain` is `name`. A name can have a dot, and thus the ends go against each other
static int psd_named_last(const char *chain, const char *name)
{
    const embed_word whole = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = chain, .cap = REDDO2D_CHAIN_BYTES);
    const embed_word own = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES);
    return (own <= whole) && ((own == whole) || (chain[whole - own - 1u] == '.')) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = chain + (whole - own), .other = name, .bytes = own) == 0);
}

// the name of the layer `record` put into the refusal of the import. The answer is `answer`
unsigned int psd_refused(const PsdImport *import, unsigned int answer, unsigned int record)
{
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = import->args->layer_out,
               .src = (record < import->file.layers) ? import->layers[record].name : "", .cap = REDDO2D_CHAIN_BYTES);
    return answer;
}

// The `size` bytes of a PNG file at `bytes` put through the record as the image `at`. An image that no import wrote is
// the art of a person, and it stays as it is
static unsigned int psd_bytes_put(const PsdImport *import, unsigned int at, const unsigned char *bytes,
                                  unsigned long long size)
{
    const Reddo2dPsdImportCfg *const args = import->args;
    char path[REDDO2D_ART_PATH];
    char put[REDDO2D_ART_PATH];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, args->images);
    mmgr_line_put(&line, import->set.images[at].path);
    mmgr_line_put(&line, ".png");
    if (mmgr_line_finish(&line) == 0u)
    {
        return REDDO2D_TEXT_LONG;
    }
    const unsigned int kept = args->record->kept;
    const Reddo2dImportRecordCfg file = {
        .record = args->record, .bytes = bytes, .size = size, .path = path, .owner = args->owner, .path_out = put};
    const int own = (reddo2d_import_record.lined(&file) == 0u) && (reddo2d_import_record.changed(&file) != 0u);
    char whole[REDDO2D_ART_PATH];
    VerbaLinea there = mmgr_line_over(whole, EMBED_SIZEOF(whole));
    mmgr_line_put(&there, args->record->folder);
    mmgr_line_ch(&there, '/');
    mmgr_line_put(&there, path);
    unsigned long long has = 0ULL;
    // a path that the record does not take has no file of a person at it
    if (own && ((mmgr_line_finish(&there) == 0u) || !platform_file_size(whole, &has)))
    {
        return REDDO2D_UNKNOWN;
    }
    const unsigned int answer = own ? REDDO2D_READ : reddo2d_import_record.put(&file);
    if (answer == REDDO2D_READ)
    {
        const unsigned int stays = (own || (args->record->kept != kept)) ? 1u : 0u;
        *args->kept_out += stays;
        *args->written_out += 1u - stays;
    }
    return answer;
}

// the raster `raster` put as the PNG file of the image `at`
static unsigned int psd_file_put(const PsdImport *import, unsigned int at, const Raster *raster)
{
    const CellOwner *const owner = import->args->owner;
    const unsigned long long bound =
        EMBED_CALL(reddo2d_png.bound, Reddo2dPngCfg, .width = raster->width, .height = raster->height);
    if (bound == 0ULL)
    {
        return REDDO2D_RANGE;
    }
    // the bound of an image of the art fits a size
    unsigned char *const file = g_platform_guard->temporary_buf_alloc((embed_word)bound, owner);
    if (file == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned long long size = 0ULL;
    unsigned int answer =
        EMBED_CALL(reddo2d_png.written, Reddo2dPngCfg, .width = raster->width, .height = raster->height,
                   .raster = raster, .out = file, .room = bound, .size_out = &size, .owner = owner);
    answer = (answer == REDDO2D_READ) ? psd_bytes_put(import, at, file, size) : answer;
    g_platform_guard->buf_release(file, owner);
    return answer;
}

// the place `x`, `y` of the world on the frame `frame`, into `x` and `y`
static void psd_framed(const PsdFrame *frame, double *x, double *y)
{
    const double across = *x - frame->x;
    const double down = *y - frame->y;
    const double whole = (frame->a * frame->d) - (frame->b * frame->c);
    // a bone with a scale of 0 has no inverse, and its attachments then stand at the bone
    const double by = (arith_abs(whole) > PSD_FRAME_LEAST) ? (1.0 / whole) : 0.0;
    *x = ((frame->d * across) - (frame->b * down)) * by;
    *y = ((frame->a * down) - (frame->c * across)) * by;
}

// the frame of the bone `bone` of the skeleton that takes the import
static PsdFrame psd_frame_of(const PsdImport *import, unsigned int bone)
{
    const Reddo2dPoseBone *const own = &import->pose->bones[bone];
    // a double holds each float as it is
    return (PsdFrame){(double)own->a, (double)own->b,       (double)own->c,
                      (double)own->d, (double)own->world_x, (double)own->world_y};
}

const PsdFrame *psd_frame(const PsdImport *import, unsigned int bone)
{
    return &import->frames[(bone != REDDO2D_NONE) ? bone : import->set.bones_count];
}

// The bone of the skeleton that takes the import with the name `name` as the last link of its chain, REDDO2D_NONE where
// it has none
static unsigned int psd_bone_found(const PsdImport *import, const char *name)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u;
         (import->into != EMBED_NULL) && (found == REDDO2D_NONE) && (at < import->into->count.bones); at += 1u)
    {
        found = psd_named_last(import->into->bones[at].name, name) ? at : REDDO2D_NONE;
    }
    return found;
}

void psd_frames_made(PsdImport *import)
{
    import->frames[import->set.bones_count] =
        (import->into != EMBED_NULL) ? psd_frame_of(import, 0u) : (PsdFrame){1.0, 0.0, 0.0, 1.0, 0.0, 0.0};
    for (unsigned int bone = 0u; bone < import->set.bones_count; bone += 1u)
    {
        // each bone stands after the bone round it
        const Reddo2dPsdBone *const own = &import->set.bones[bone];
        const PsdFrame *const round = psd_frame(import, own->parent);
        PsdFrame *const frame = &import->frames[bone];
        import->bones_into[bone] = psd_bone_found(import, own->name);
        if (import->bones_into[bone] != REDDO2D_NONE)
        {
            *frame = psd_frame_of(import, import->bones_into[bone]);
            continue;
        }
        *frame = *round;
        const int placed = (own->first != REDDO2D_NONE) && (import->placed[own->first].width != 0u);
        double x = placed ? import->placed[own->first].x : round->x;
        double y = placed ? import->placed[own->first].y : round->y;
        psd_framed(round, &x, &y);
        // the text holds the place with its round, and the attachments go from there
        x = arith_round(x * PSD_PLACE) / PSD_PLACE;
        y = arith_round(y * PSD_PLACE) / PSD_PLACE;
        frame->x = round->x + (round->a * x) + (round->b * y);
        frame->y = round->y + (round->c * x) + (round->d * y);
    }
}

// The name `part` put before the chain that starts at `at` of `chain`, with a dot between them. 1, or 0 where it does
// not fit
static int psd_chain_before(char *chain, unsigned int *at, const char *part)
{
    // a name is under REDDO2D_CHAIN_BYTES bytes
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = part, .cap = REDDO2D_CHAIN_BYTES);
    const unsigned int dot = (chain[*at] != '\0') ? 1u : 0u;
    if ((length + dot) > *at)
    {
        return 0;
    }
    *at -= length + dot;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = chain + *at, .src = part, .bytes = length);
    if (dot != 0u)
    {
        chain[*at + length] = '.';
    }
    return 1;
}

int psd_chain_put(const PsdImport *import, unsigned int bone, const char *name, char *chain)
{
    // the chain grows from its end, as each bone knows the one round it
    unsigned int at = REDDO2D_CHAIN_BYTES - 1u;
    chain[at] = '\0';
    int fits = (name[0] == '\0') || psd_chain_before(chain, &at, name);
    unsigned int next = bone;
    while (fits && (next != REDDO2D_NONE) && (import->bones_into[next] == REDDO2D_NONE))
    {
        fits = psd_chain_before(chain, &at, import->set.bones[next].name);
        next = import->set.bones[next].parent;
    }
    // a bone of the skeleton that takes the import has its whole chain
    const unsigned int into = (next != REDDO2D_NONE) ? import->bones_into[next] : 0u;
    fits =
        fits && psd_chain_before(chain, &at, (import->into != EMBED_NULL) ? import->into->bones[into].name : PSD_ROOT);
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = chain, .src = chain + at, .bytes = REDDO2D_CHAIN_BYTES - at);
    return fits;
}

// 1 where a bone of the import or of the skeleton that takes it has the chain `chain`
static int psd_chain_boned(const PsdImport *import, const char *chain)
{
    char own[REDDO2D_CHAIN_BYTES];
    int found = 0;
    for (unsigned int bone = 0u; !found && (bone < import->set.bones_count); bone += 1u)
    {
        found = psd_chain_put(import, bone, "", own) &&
                EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = own, .other = chain, .cap = EMBED_SIZEOF(own));
    }
    for (unsigned int bone = 0u; (import->into != EMBED_NULL) && !found && (bone < import->into->count.bones);
         bone += 1u)
    {
        found = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = import->into->bones[bone].name, .other = chain,
                           .cap = REDDO2D_CHAIN_BYTES);
    }
    return found;
}

unsigned int psd_slot_put(const PsdImport *import, unsigned int at, char *chain)
{
    const Reddo2dSkeleton *const into = import->into;
    const Reddo2dPsdImage *const image =
        &import->set.images[psd_first(import, at, EMBED_OFFSETOF(Reddo2dPsdImage, slot))];
    for (unsigned int slot = 0u; (into != EMBED_NULL) && (slot < into->count.slots); slot += 1u)
    {
        if (psd_named_last(into->slots[slot].name, image->slot))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = chain, .src = into->slots[slot].name,
                       .bytes = REDDO2D_CHAIN_BYTES);
            return slot;
        }
    }
    // a bone and a slot do not share a chain, and the slot then takes the first number from 2 that is free
    char name[REDDO2D_CHAIN_BYTES];
    int fits = psd_chain_put(import, image->bone, image->slot, chain);
    for (unsigned int number = 2u; fits && psd_chain_boned(import, chain); number += 1u)
    {
        fits = edit_name_numbered(name, image->slot, number) && psd_chain_put(import, image->bone, name, chain);
    }
    chain[0] = fits ? chain[0] : '\0';
    for (unsigned int slot = 0u; (into != EMBED_NULL) && (slot < into->count.slots); slot += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = into->slots[slot].name, .other = chain,
                       .cap = REDDO2D_CHAIN_BYTES))
        {
            return slot;
        }
    }
    return REDDO2D_NONE;
}

// 1 where the image `at` is on the skeleton, as an image with no pixel is not
int psd_shown(const PsdImport *import, unsigned int at)
{
    return import->placed[at].width != 0u;
}

// The first image on the skeleton with the name that the image `at` has at `name`, one of the names of its record. It
// is `at` where no image before it has that name
unsigned int psd_first(const PsdImport *import, unsigned int at, embed_word name)
{
    const char *const own = (const char *)&import->set.images[at] + name;
    unsigned int first = 0u;
    while ((first < at) &&
           (!psd_shown(import, first) ||
            !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = (const char *)&import->set.images[first] + name,
                        .other = own, .cap = REDDO2D_CHAIN_BYTES)))
    {
        first += 1u;
    }
    return first;
}

unsigned int psd_bone_put(const PsdImport *import, unsigned int bone, VerbaLinea *out)
{
    const unsigned int parent = import->set.bones[bone].parent;
    const PsdFrame *const frame = psd_frame(import, bone);
    char chain[REDDO2D_CHAIN_BYTES];
    if (!psd_chain_put(import, bone, "", chain))
    {
        return REDDO2D_TEXT_LONG;
    }
    double x = frame->x;
    double y = frame->y;
    psd_framed(psd_frame(import, parent), &x, &y);
    mmgr_line_put(out, "bone ");
    statement_name_put(out, chain);
    mmgr_line_put(out, " x");
    // each place of the file is far inside a float
    edit_number_put(out, (float)x, PSD_PLACE);
    mmgr_line_put(out, " y");
    edit_number_put(out, (float)y, PSD_PLACE);
    mmgr_line_ch(out, '\n');
    return REDDO2D_READ;
}

// the head of the skeleton and its bones onto `out`
static unsigned int psd_bones_put(const PsdImport *import, VerbaLinea *out)
{
    const double scale = (double)import->args->settings_read->scale;
    mmgr_line_put(out, "skeleton ");
    statement_name_put(out, import->args->name);
    mmgr_line_put(out, "\nx");
    // each place of the file is far inside a float
    edit_number_put(out, (float)(-import->origin[0] * scale), PSD_PLACE);
    mmgr_line_put(out, "\ny");
    edit_number_put(out, (float)(-import->origin[1] * scale), PSD_PLACE);
    mmgr_line_put(out, "\nsize");
    edit_number_put(out, (float)arith_max(arith_ceil((double)import->file.width * scale), 1.0), 1.0);
    edit_number_put(out, (float)arith_max(arith_ceil((double)import->file.height * scale), 1.0), 1.0);
    mmgr_line_put(out, "\n" PSD_FPS "images ");
    statement_name_put(out, import->args->images);
    mmgr_line_ch(out, '\n');
    if (import->args->source != EMBED_NULL)
    {
        psd_source_put(import, out);
    }
    mmgr_line_put(out, "bone " PSD_ROOT "\n");
    unsigned int answer = REDDO2D_READ;
    for (unsigned int bone = 0u; (answer == REDDO2D_READ) && (bone < import->set.bones_count); bone += 1u)
    {
        answer = psd_bone_put(import, bone, out);
    }
    return answer;
}

// 1 where the record of the image `at` shows, with each group round it
static int psd_visible(const PsdImport *import, unsigned int at)
{
    unsigned int record = import->set.images[at].record;
    while ((record != REDDO2D_NONE) && (import->layers[record].shown != 0u))
    {
        record = import->records[record].parent;
    }
    return record == REDDO2D_NONE;
}

unsigned int psd_slot_statement_put(const PsdImport *import, unsigned int at, const char *chain, VerbaLinea *out)
{
    const Reddo2dPsdImage *const image = &import->set.images[at];
    const embed_word slot = EMBED_OFFSETOF(Reddo2dPsdImage, slot);
    // the setup pose has the highest of the images that shows
    unsigned int setup = REDDO2D_NONE;
    for (unsigned int other = at; other < import->set.images_count; other += 1u)
    {
        const int same = psd_shown(import, other) && (psd_first(import, other, slot) == at);
        setup = (same && psd_visible(import, other)) ? other : setup;
    }
    if (chain[0] == '\0')
    {
        return psd_refused(import, REDDO2D_TEXT_LONG, image->record);
    }
    mmgr_line_put(out, "slot ");
    statement_name_put(out, chain);
    if (setup != REDDO2D_NONE)
    {
        mmgr_line_put(out, " attachment ");
        statement_name_put(out, import->set.images[setup].placeholder);
    }
    if (image->blend != PSD_NORMAL)
    {
        mmgr_line_put(out, " blend ");
        mmgr_line_put(out, s_blends[image->blend]);
    }
    mmgr_line_ch(out, '\n');
    return REDDO2D_READ;
}

// the `slot` records onto `out`, in the order of their first images
static unsigned int psd_slots_put(const PsdImport *import, VerbaLinea *out)
{
    unsigned int slots = 0u;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < import->set.images_count); at += 1u)
    {
        if (!psd_shown(import, at) || (psd_first(import, at, EMBED_OFFSETOF(Reddo2dPsdImage, slot)) != at))
        {
            continue;
        }
        char chain[REDDO2D_CHAIN_BYTES];
        (void)psd_slot_put(import, at, chain);
        slots += 1u;
        answer = (slots > REDDO2D_SLOTS) ? psd_refused(import, REDDO2D_TABLE_FULL, import->set.images[at].record)
                                         : psd_slot_statement_put(import, at, chain, out);
    }
    return answer;
}

// The image `at` on the frame of the bone of its `slot`: its middle, its turn in degrees and its scale across and down
typedef struct
{
    PsdFrame frame;
    double x;
    double y;
    double rotation;
    double scale[2];
} PsdOnBone;

// the image `at`, whose `slot` is `slot` of the skeleton that takes the import, REDDO2D_NONE for a new one
static PsdOnBone psd_on_bone(const PsdImport *import, unsigned int at, unsigned int slot)
{
    const Reddo2dPsdImage *const image = &import->set.images[at];
    const unsigned int first = psd_first(import, at, EMBED_OFFSETOF(Reddo2dPsdImage, slot));
    PsdOnBone own = {.frame = (slot != REDDO2D_NONE) ? psd_frame_of(import, import->into->slots[slot].bone)
                                                     : *psd_frame(import, import->set.images[first].bone),
                     .x = import->placed[at].x,
                     .y = import->placed[at].y};
    psd_framed(&own.frame, &own.x, &own.y);
    // the turn and the scale take those of the image and of the bone back
    const double turn = arith_atan2(own.frame.c, own.frame.a);
    const double across = (own.frame.a * arith_cos(turn)) + (own.frame.c * arith_sin(turn));
    const double whole = (own.frame.a * own.frame.d) - (own.frame.b * own.frame.c);
    const int inverts = (arith_abs(across) > PSD_FRAME_LEAST) && (arith_abs(whole) > PSD_FRAME_LEAST);
    own.rotation = -(double)image->rotate - (turn * 180.0 / ARITH_PI);
    own.scale[0] = (inverts ? (1.0 / across) : 1.0) / (double)image->scale;
    own.scale[1] = (inverts ? (across / whole) : 1.0) / (double)image->scale;
    return own;
}

// The four corners of the image `at` as the vertices of a mesh onto `out`, on the frame of its bone
static void psd_mesh_put(const PsdImport *import, unsigned int at, const PsdOnBone *own, VerbaLinea *out)
{
    const Reddo2dPsdImage *const image = &import->set.images[at];
    static const double s_corners[8] = {-0.5, -0.5, 0.5, -0.5, 0.5, 0.5, -0.5, 0.5};
    const double turn = -(double)image->rotate * ARITH_PI / 180.0;
    const double wide = (double)import->placed[at].width / (double)image->scale;
    const double high = (double)import->placed[at].height / (double)image->scale;
    mmgr_line_put(out, " hull 4\nuvs 0 0 1 0 1 1 0 1\ntriangles 0 1 2 0 2 3\nvertices");
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        const double across = s_corners[2u * corner] * wide;
        const double down = s_corners[(2u * corner) + 1u] * high;
        double x = import->placed[at].x + (across * arith_cos(turn)) - (down * arith_sin(turn));
        double y = import->placed[at].y + (across * arith_sin(turn)) + (down * arith_cos(turn));
        psd_framed(&own->frame, &x, &y);
        // a place of the file is far inside a float
        edit_number_put(out, (float)x, PSD_PLACE);
        edit_number_put(out, (float)y, PSD_PLACE);
    }
    mmgr_line_put(out, "\nend\n");
}

// a blank, the key `word` and its number onto `out`, where the number is not `plain` after its round
static void psd_key_put(VerbaLinea *out, const char *word, double number, double plain, double round)
{
    if (arith_round(number * round) != arith_round(plain * round))
    {
        mmgr_line_put(out, word);
        // a turn and a scale are far inside a float
        edit_number_put(out, (float)number, round);
    }
}

unsigned int psd_attachment_put(const PsdImport *import, unsigned int at, VerbaLinea *out)
{
    static const char *const s_types[3] = {" region", " mesh", " linkedmesh"};
    const Reddo2dPsdImage *const image = &import->set.images[at];
    const PsdPlaced *const placed = &import->placed[at];
    char chain[REDDO2D_CHAIN_BYTES];
    char slot[REDDO2D_CHAIN_BYTES];
    const PsdOnBone own = psd_on_bone(import, at, psd_slot_put(import, at, slot));
    VerbaLinea named = mmgr_line_over(chain, EMBED_SIZEOF(chain));
    mmgr_line_put(&named, slot);
    mmgr_line_ch(&named, '.');
    mmgr_line_put(&named, image->placeholder);
    if ((slot[0] == '\0') || (mmgr_line_finish(&named) == 0u))
    {
        return psd_refused(import, REDDO2D_TEXT_LONG, image->record);
    }
    mmgr_line_put(out, "attachment ");
    statement_name_put(out, chain);
    mmgr_line_put(out, s_types[image->attachment]);
    if (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = image->placeholder, .other = image->path,
                    .cap = REDDO2D_CHAIN_BYTES))
    {
        mmgr_line_put(out, " path ");
        statement_name_put(out, image->path);
    }
    if (image->attachment == REDDO2D_PSD_LINKED)
    {
        const unsigned int mesh =
            EMBED_CALL(reddo2d_psd_layers.mesh, Reddo2dPsdLayersCfg, .set_read = &import->set, .record = at);
        if ((mesh == REDDO2D_NONE) || !psd_shown(import, mesh))
        {
            return psd_refused(import, REDDO2D_NAME_UNKNOWN, image->record);
        }
        const Reddo2dPsdImage *const source = &import->set.images[mesh];
        (void)psd_slot_put(import, mesh, slot);
        mmgr_line_put(out, " parent ");
        statement_name_put(out, source->placeholder);
        mmgr_line_put(out, " skin ");
        statement_name_put(out, (source->skin[0] != '\0') ? source->skin : "default");
        mmgr_line_put(out, " slot ");
        statement_name_put(out, slot);
    }
    if (image->attachment == REDDO2D_PSD_REGION)
    {
        mmgr_line_put(out, " x");
        // a place of the file is far inside a float
        edit_number_put(out, (float)own.x, PSD_PLACE);
        mmgr_line_put(out, " y");
        edit_number_put(out, (float)own.y, PSD_PLACE);
        psd_key_put(out, " rotation", own.rotation, 0.0, PSD_PLACE);
        psd_key_put(out, " scaleX", own.scale[0], 1.0, PSD_SCALE);
        psd_key_put(out, " scaleY", own.scale[1], 1.0, PSD_SCALE);
    }
    mmgr_line_put(out, " width ");
    mmgr_line_decimal(out, placed->width, 1u);
    mmgr_line_put(out, " height ");
    mmgr_line_decimal(out, placed->height, 1u);
    if (image->attachment == REDDO2D_PSD_MESHED)
    {
        psd_mesh_put(import, at, &own, out);
        return REDDO2D_READ;
    }
    mmgr_line_ch(out, '\n');
    return REDDO2D_READ;
}

// the attachments of the skin with the name `skin` onto `out`, an empty one for the default skin
unsigned int psd_skin_put(const PsdImport *import, const char *skin, VerbaLinea *out)
{
    unsigned int answer = REDDO2D_READ;
    mmgr_line_put(out, "skin ");
    statement_name_put(out, (skin[0] != '\0') ? skin : "default");
    mmgr_line_ch(out, '\n');
    for (unsigned int at = 0u; (at < import->set.images_count) && (answer == REDDO2D_READ); at += 1u)
    {
        if (psd_shown(import, at) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = import->set.images[at].skin,
                                                .other = skin, .cap = REDDO2D_CHAIN_BYTES))
        {
            answer = psd_attachment_put(import, at, out);
        }
    }
    mmgr_line_put(out, "end\n");
    return answer;
}

// the whole text of the skeleton onto `out`. The default skin goes first, and the others go in the order of the images
static unsigned int psd_text_put(const PsdImport *import, VerbaLinea *out)
{
    const embed_word skin = EMBED_OFFSETOF(Reddo2dPsdImage, skin);
    unsigned int answer = psd_bones_put(import, out);
    answer = (answer == REDDO2D_READ) ? psd_slots_put(import, out) : answer;
    answer = (answer == REDDO2D_READ) ? psd_skin_put(import, "", out) : answer;
    for (unsigned int at = 0u; (at < import->set.images_count) && (answer == REDDO2D_READ); at += 1u)
    {
        if (psd_shown(import, at) && (import->set.images[at].skin[0] != '\0') && (psd_first(import, at, skin) == at))
        {
            answer = psd_skin_put(import, import->set.images[at].skin, out);
        }
    }
    return answer;
}

// the origin of the file in its pixels, from the layer with `origin`, from the guides, or from the middle
static void psd_origin_read(PsdImport *import)
{
    const unsigned int sides[2] = {import->file.width, import->file.height};
    const unsigned int record = import->set.origin;
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        import->origin[side] = (import->file.guided[side] != 0u)
                                   ? ((double)import->file.guides[side] / (double)PSD_READ_GUIDE_PARTS)
                                   : (0.5 * (double)sides[side]);
    }
    if (record != REDDO2D_NONE)
    {
        const PsdReadRect *const place = &import->layers[record].place;
        import->origin[0] = (double)place->left + (0.5 * (double)place->width);
        import->origin[1] = (double)place->top + (0.5 * (double)place->height);
    }
}

// 1 where the skeleton that takes the import has an attachment with the path of the image `at`. That image keeps its
// file, as the attachment can stay
static int psd_image_used(const PsdImport *import, unsigned int at)
{
    int used = 0;
    for (unsigned int one = 0u; (import->into != EMBED_NULL) && !used && (one < import->into->count.attachments);
         one += 1u)
    {
        used = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = import->into->attachments[one].path,
                          .other = import->set.images[at].path, .cap = REDDO2D_CHAIN_BYTES);
    }
    return used;
}

// The image before the image `at` with the same source and the same pixels, REDDO2D_NONE where there is none. Both are
// smart objects. The digest of the pixels `raster` of the image goes into its place. A layer with a path of its own
// keeps that path
static unsigned int psd_image_shared(const PsdImport *import, unsigned int at, const Raster *raster)
{
    const unsigned int record = import->set.images[at].record;
    const PsdReadLayer *const layer = &import->layers[record];
    PsdPlaced *const placed = &import->placed[at];
    const int pathed = (import->records[record].tags & (1u << REDDO2D_PSD_PATH)) != 0u;
    placed->shared = ((layer->source_bytes != 0ULL) && !pathed) ? 1u : 0u;
    if (placed->shared == 0u)
    {
        return REDDO2D_NONE;
    }
    blake3(raster->pixels, (unsigned long long)raster->width * raster->height * EMBED_SIZEOF(Color), placed->digest);
    unsigned int found = REDDO2D_NONE;
    for (unsigned int one = 0u; (found == REDDO2D_NONE) && (one < at); one += 1u)
    {
        const PsdPlaced *const other = &import->placed[one];
        const PsdReadLayer *const own = &import->layers[import->set.images[one].record];
        // the ids are inside the file, whose bytes a size holds
        const int same = (other->shared != 0u) && (own->source_bytes == layer->source_bytes) &&
                         (other->width == placed->width) && (other->height == placed->height) &&
                         (EMBED_CALL(memor.cmp, MemoriaCfg, .src = other->digest, .other = placed->digest,
                                     .bytes = BLAKE3_BYTES) == 0) &&
                         (EMBED_CALL(memor.cmp, MemoriaCfg, .src = import->args->bytes + own->source_at,
                                     .other = import->args->bytes + layer->source_at,
                                     .bytes = (embed_word)layer->source_bytes) == 0);
        found = same ? one : REDDO2D_NONE;
    }
    return ((found != REDDO2D_NONE) && !psd_image_used(import, at)) ? found : REDDO2D_NONE;
}

// The images of the set drawn and put through the record, one at a time. A smart object that shows as one before it
// does takes the path of that image, and it writes no file
static unsigned int psd_images_put(PsdImport *import)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (at < import->set.images_count) && (answer == REDDO2D_READ); at += 1u)
    {
        Raster raster;
        answer = psd_image_drawn(import, at, &raster);
        if (raster.pixels != EMBED_NULL)
        {
            const unsigned int shared = (answer == REDDO2D_READ) ? psd_image_shared(import, at, &raster) : REDDO2D_NONE;
            if (shared != REDDO2D_NONE)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = import->set.images[at].path,
                           .src = import->set.images[shared].path, .bytes = REDDO2D_CHAIN_BYTES);
            }
            else
            {
                answer = psd_file_put(import, at, &raster);
            }
            g_platform_guard->buf_release(raster.pixels, import->args->owner);
        }
        answer = (answer == REDDO2D_READ) ? answer : psd_refused(import, answer, import->set.images[at].record);
    }
    return answer;
}

// the records of the open file of `import` read, and its skeleton made
static unsigned int psd_skeleton_made(PsdImport *import, unsigned int images_most, unsigned int bones_most)
{
    const Reddo2dPsdImportCfg *const args = import->args;
    const unsigned int read =
        EMBED_CALL(psd_read.layers, PsdReadCfg, .file_read = &import->file, .layers = import->layers);
    if (read != PSD_READ_WHOLE)
    {
        *args->read_out = read;
        return REDDO2D_MARKUP;
    }
    unsigned int record = REDDO2D_NONE;
    unsigned int answer =
        EMBED_CALL(reddo2d_psd_layers.read, Reddo2dPsdLayersCfg, .layers = import->layers, .count = import->file.layers,
                   .hidden = args->settings_read->hidden, .records = import->records, .set = &import->set,
                   .images_most = images_most, .bones_most = bones_most, .record_out = &record);
    if (answer != REDDO2D_READ)
    {
        return psd_refused(import, answer, record);
    }
    psd_origin_read(import);
    answer = psd_images_put(import);
    psd_frames_made(import);
    const unsigned long long before = platform_text_size(args->text_out);
    answer = (answer == REDDO2D_READ) ? ((import->into != EMBED_NULL) ? psd_merge_put(import, &args->text_out->line)
                                                                      : psd_text_put(import, &args->text_out->line))
                                      : answer;
    if ((answer == REDDO2D_READ) && !mmgr_line_ok(&args->text_out->line))
    {
        answer = REDDO2D_NO_CELL;
    }
    if (answer != REDDO2D_READ)
    {
        platform_text_cut(args->text_out, before);
    }
    else if (args->settings_read->clears != 0u)
    {
        EMBED_CALL(reddo2d_import_record.cleared, Reddo2dImportRecordCfg, .record = args->record, .path = args->images,
                   .owner = args->owner);
    }
    return answer;
}

unsigned int reddo2d_psd_import_made(const Reddo2dPsdImportCfg *args)
{
    PsdImport import = {.args = args};
    args->layer_out[0] = '\0';
    *args->written_out = 0u;
    *args->kept_out = 0u;
    *args->read_out =
        EMBED_CALL(psd_read.opened, PsdReadCfg, .bytes = args->bytes, .size = args->size, .file = &import.file);
    if (*args->read_out != PSD_READ_WHOLE)
    {
        const int damaged = (*args->read_out == PSD_READ_OTHER) || (*args->read_out == PSD_READ_DAMAGED);
        return damaged ? REDDO2D_MARKUP : REDDO2D_UNREAD;
    }
    const unsigned int layers = import.file.layers + 1u;
    const unsigned int images_most = (layers < REDDO2D_ATTACHMENTS) ? layers : REDDO2D_ATTACHMENTS;
    // the root is a bone of the skeleton too
    const unsigned int bones_most = (layers < REDDO2D_BONES) ? layers : (REDDO2D_BONES - 1u);
    const embed_word posed = (args->skeleton_read != EMBED_NULL) ? EMBED_SIZEOF(Reddo2dPose) : 0u;
    // The tables whose records have places of 8 bytes come first, and thus each starts at its alignment. A file has
    // 32768 records at most, and thus the bytes fit a size
    const embed_word bytes = posed + (layers * EMBED_SIZEOF(PsdReadLayer)) + (images_most * EMBED_SIZEOF(PsdPlaced)) +
                             ((bones_most + 1u) * EMBED_SIZEOF(PsdFrame)) + (layers * EMBED_SIZEOF(Reddo2dPsdRecord)) +
                             (images_most * EMBED_SIZEOF(Reddo2dPsdImage)) +
                             (bones_most * EMBED_SIZEOF(Reddo2dPsdBone)) + (bones_most * EMBED_SIZEOF(unsigned int));
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(bytes, args->owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    // Explicit casts read each part of the cell as its table
    import.into = args->skeleton_read;
    import.pose = (posed != 0u) ? (Reddo2dPose *)(void *)cell : EMBED_NULL;
    import.layers = (PsdReadLayer *)(void *)(cell + posed);
    import.placed = (PsdPlaced *)(void *)(import.layers + layers);
    import.frames = (PsdFrame *)(void *)(import.placed + images_most);
    import.records = (Reddo2dPsdRecord *)(void *)(import.frames + bones_most + 1u);
    import.set.images = (Reddo2dPsdImage *)(void *)(import.records + layers);
    import.set.bones = (Reddo2dPsdBone *)(void *)(import.set.images + images_most);
    import.bones_into = (unsigned int *)(void *)(import.set.bones + bones_most);
    if (import.pose != EMBED_NULL)
    {
        EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = import.into, .pose = import.pose,
                   .skin = REDDO2D_NONE);
        EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = import.pose);
    }
    const unsigned int answer = psd_skeleton_made(&import, images_most, bones_most);
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}
