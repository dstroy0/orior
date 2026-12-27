// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// psd_import.c: a PSD file as a skeleton. The import reads the records of the file and what their names ask for. Then
// it draws each image and puts it through the record of the import. The text of the skeleton comes last, as the places
// of its bones and its attachments come from the images.
//
// The bones move their attachments and do not turn them. Thus the place of an attachment is its place in the file less
// that of its bone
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
// the rounds of a place and of a scale
#define PSD_PLACE 100.0
#define PSD_SCALE 10000.0

// the words of the blends, by the numbers of psd.h
static const char *const s_blends[4] = {"normal", "additive", "multiply", "screen"};

void reddo2d_psd_import_begun(const Reddo2dPsdImportCfg *args)
{
    *args->settings = (Reddo2dPsdSettings){.scale = 1.0f, .pad = PSD_PAD, .trim = 1u, .hidden = 1u};
}

// the name of the layer `record` put into the refusal of the import. The answer is `answer`
static unsigned int psd_refused(const PsdImport *import, unsigned int answer, unsigned int record)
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
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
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
    VerbaLinea there = mmgr_line_over(whole, sizeof(whole));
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
    unsigned char *const file = g_platform_guard->temporary_buf_alloc((size_t)bound, owner);
    if (file == NULL)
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

// The place of the bone `bone` from the origin into `x` and `y`. It is the middle of its first image. Where the image
// has no pixel, it is the place of the bone round it
static void psd_bone_place(const PsdImport *import, unsigned int bone, double *x, double *y)
{
    unsigned int at = bone;
    *x = 0.0;
    *y = 0.0;
    while (at != REDDO2D_NONE)
    {
        const unsigned int first = import->set.bones[at].first;
        if ((first != REDDO2D_NONE) && (import->placed[first].width != 0u))
        {
            // a bone stands at a place that its text holds, and its attachments go from there
            *x = arith_round(import->placed[first].x * PSD_PLACE) / PSD_PLACE;
            *y = arith_round(import->placed[first].y * PSD_PLACE) / PSD_PLACE;
            return;
        }
        at = import->set.bones[at].parent;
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

// The chain of the bone `bone` with `name` after it into `chain` of REDDO2D_CHAIN_BYTES bytes. An empty `name` gives
// the chain of the bone alone. 1, or 0 where it does not fit
static int psd_chain_put(const PsdImport *import, unsigned int bone, const char *name, char *chain)
{
    // the chain grows from its end, as each bone knows the one round it
    unsigned int at = REDDO2D_CHAIN_BYTES - 1u;
    chain[at] = '\0';
    int fits = (name[0] == '\0') || psd_chain_before(chain, &at, name);
    for (unsigned int next = bone; fits && (next != REDDO2D_NONE); next = import->set.bones[next].parent)
    {
        fits = psd_chain_before(chain, &at, import->set.bones[next].name);
    }
    fits = fits && psd_chain_before(chain, &at, PSD_ROOT);
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = chain, .src = chain + at, .bytes = REDDO2D_CHAIN_BYTES - at);
    return fits;
}

// 1 where the image `at` is on the skeleton, as an image with no pixel is not
static int psd_shown(const PsdImport *import, unsigned int at)
{
    return import->placed[at].width != 0u;
}

// The first image on the skeleton with the name that the image `at` has at `name`, one of the names of its record. It
// is `at` where no image before it has that name
static unsigned int psd_first(const PsdImport *import, unsigned int at, size_t name)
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
    mmgr_line_put(out, "\nbone " PSD_ROOT "\n");
    for (unsigned int bone = 0u; bone < import->set.bones_count; bone += 1u)
    {
        char chain[REDDO2D_CHAIN_BYTES];
        double x = 0.0;
        double y = 0.0;
        double from_x = 0.0;
        double from_y = 0.0;
        if (!psd_chain_put(import, bone, "", chain))
        {
            return REDDO2D_TEXT_LONG;
        }
        psd_bone_place(import, bone, &x, &y);
        psd_bone_place(import, import->set.bones[bone].parent, &from_x, &from_y);
        mmgr_line_put(out, "bone ");
        statement_name_put(out, chain);
        mmgr_line_put(out, " x");
        edit_number_put(out, (float)(x - from_x), PSD_PLACE);
        mmgr_line_put(out, " y");
        edit_number_put(out, (float)(y - from_y), PSD_PLACE);
        mmgr_line_ch(out, '\n');
    }
    return REDDO2D_READ;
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

// The `slot` records onto `out`, in the order of their first images. The setup pose of each has the highest of its
// images that shows
static unsigned int psd_slots_put(const PsdImport *import, VerbaLinea *out)
{
    const size_t slot = offsetof(Reddo2dPsdImage, slot);
    unsigned int slots = 0u;
    for (unsigned int at = 0u; at < import->set.images_count; at += 1u)
    {
        if (!psd_shown(import, at) || (psd_first(import, at, slot) != at))
        {
            continue;
        }
        const Reddo2dPsdImage *const image = &import->set.images[at];
        unsigned int setup = REDDO2D_NONE;
        slots += 1u;
        if (slots > REDDO2D_SLOTS)
        {
            return psd_refused(import, REDDO2D_TABLE_FULL, image->record);
        }
        for (unsigned int other = at; other < import->set.images_count; other += 1u)
        {
            const int same = psd_shown(import, other) && (psd_first(import, other, slot) == at);
            setup = (same && psd_visible(import, other)) ? other : setup;
        }
        char chain[REDDO2D_CHAIN_BYTES];
        if (!psd_chain_put(import, image->bone, image->slot, chain))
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
    }
    return REDDO2D_READ;
}

// The four corners of the image `at` as the vertices of a mesh onto `out`, from the place `x`, `y` of its middle
static void psd_mesh_put(const PsdImport *import, unsigned int at, double x, double y, VerbaLinea *out)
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
        // a place of the file is far inside a float
        edit_number_put(out, (float)(x + (across * arith_cos(turn)) - (down * arith_sin(turn))), PSD_PLACE);
        edit_number_put(out, (float)(y + (across * arith_sin(turn)) + (down * arith_cos(turn))), PSD_PLACE);
    }
    mmgr_line_put(out, "\nend\n");
}

// the attachment of the image `at` onto `out`
static unsigned int psd_attachment_put(const PsdImport *import, unsigned int at, VerbaLinea *out)
{
    static const char *const s_types[3] = {" region", " mesh", " linkedmesh"};
    const Reddo2dPsdImage *const image = &import->set.images[at];
    const PsdPlaced *const placed = &import->placed[at];
    const size_t slotted = offsetof(Reddo2dPsdImage, slot);
    // the `slot` stands on the bone of its first image
    const unsigned int bone = import->set.images[psd_first(import, at, slotted)].bone;
    char chain[REDDO2D_CHAIN_BYTES];
    char slot[REDDO2D_CHAIN_BYTES];
    double x = 0.0;
    double y = 0.0;
    psd_bone_place(import, bone, &x, &y);
    x = placed->x - x;
    y = placed->y - y;
    VerbaLinea named = mmgr_line_over(chain, sizeof(chain));
    const int slots = psd_chain_put(import, bone, image->slot, slot);
    mmgr_line_put(&named, slots ? slot : "");
    mmgr_line_ch(&named, '.');
    mmgr_line_put(&named, image->placeholder);
    if (!slots || (mmgr_line_finish(&named) == 0u))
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
        if (!psd_chain_put(import, import->set.images[psd_first(import, mesh, slotted)].bone, source->slot, slot))
        {
            return psd_refused(import, REDDO2D_TEXT_LONG, source->record);
        }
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
        edit_number_put(out, (float)x, PSD_PLACE);
        mmgr_line_put(out, " y");
        edit_number_put(out, (float)y, PSD_PLACE);
        if (image->rotate != 0.0f)
        {
            // the turn of the attachment takes that of the image back
            mmgr_line_put(out, " rotation");
            edit_number_put(out, -image->rotate, PSD_PLACE);
        }
        if (image->scale != 1.0f)
        {
            mmgr_line_put(out, " scaleX");
            edit_number_put(out, 1.0f / image->scale, PSD_SCALE);
            mmgr_line_put(out, " scaleY");
            edit_number_put(out, 1.0f / image->scale, PSD_SCALE);
        }
    }
    mmgr_line_put(out, " width ");
    mmgr_line_decimal(out, placed->width, 1u);
    mmgr_line_put(out, " height ");
    mmgr_line_decimal(out, placed->height, 1u);
    if (image->attachment == REDDO2D_PSD_MESHED)
    {
        psd_mesh_put(import, at, x, y, out);
        return REDDO2D_READ;
    }
    mmgr_line_ch(out, '\n');
    return REDDO2D_READ;
}

// the attachments of the skin with the name `skin` onto `out`, an empty one for the default skin
static unsigned int psd_skin_put(const PsdImport *import, const char *skin, VerbaLinea *out)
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
    const size_t skin = offsetof(Reddo2dPsdImage, skin);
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

// the images of the set drawn and put through the record, one at a time
static unsigned int psd_images_put(PsdImport *import)
{
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (at < import->set.images_count) && (answer == REDDO2D_READ); at += 1u)
    {
        Raster raster;
        answer = psd_image_drawn(import, at, &raster);
        if (raster.pixels != NULL)
        {
            answer = psd_file_put(import, at, &raster);
            g_platform_guard->buf_release(raster.pixels, import->args->owner);
        }
        answer = (answer == REDDO2D_READ) ? answer : psd_refused(import, answer, import->set.images[at].record);
    }
    return answer;
}

// The tables of the import in one cell: the records, what their names give, the images, the bones and the places
typedef struct
{
    PsdReadLayer *layers;
    Reddo2dPsdRecord *records;
    Reddo2dPsdImage *images;
    Reddo2dPsdBone *bones;
    PsdPlaced *placed;
} PsdTables;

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
    const unsigned long long before = platform_text_size(args->text_out);
    answer = (answer == REDDO2D_READ) ? psd_text_put(import, &args->text_out->line) : answer;
    if ((answer == REDDO2D_READ) && !mmgr_line_ok(&args->text_out->line))
    {
        answer = REDDO2D_NO_CELL;
    }
    if (answer != REDDO2D_READ)
    {
        platform_text_cut(args->text_out, before);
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
    // The tables whose records have places of 8 bytes come first, and thus each starts at its alignment. A file has
    // 32768 records at most, and thus the bytes fit a size
    const size_t bytes = (layers * sizeof(PsdReadLayer)) + (images_most * sizeof(PsdPlaced)) +
                         (layers * sizeof(Reddo2dPsdRecord)) + (images_most * sizeof(Reddo2dPsdImage)) +
                         (bones_most * sizeof(Reddo2dPsdBone));
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(bytes, args->owner);
    if (cell == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    PsdTables tables;
    // Explicit casts read each part of the cell as its table
    tables.layers = (PsdReadLayer *)(void *)cell;
    tables.placed = (PsdPlaced *)(void *)(tables.layers + layers);
    tables.records = (Reddo2dPsdRecord *)(void *)(tables.placed + images_most);
    tables.images = (Reddo2dPsdImage *)(void *)(tables.records + layers);
    tables.bones = (Reddo2dPsdBone *)(void *)(tables.images + images_most);
    import.layers = tables.layers;
    import.placed = tables.placed;
    import.records = tables.records;
    import.set.images = tables.images;
    import.set.bones = tables.bones;
    const unsigned int answer = psd_skeleton_made(&import, images_most, bones_most);
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}
