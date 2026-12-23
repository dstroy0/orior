// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf_page.c: the content of a page run into the raster, as sections 8 and 9 of ISO 32000 give the operators. The state
// of the graphics goes on a stack at each q. A form and a glyph that is a content run as contents of their own, with
// the state of the one that names them. An operator that the reader does not have passes with its operands
#include "pdf_internal.h"

#include "../../arith/arith.h"

// the operands of one operator, and the deepest states
#define PAGE_OPERANDS 48u
#define PAGE_STATES 256u
// the steps and the points of one glyph's outline
#define PAGE_GLYPH_STEPS (1u << 15u)

// the name of an operator of up to three bytes as one number
#define OPERATOR_OF(first_, second_, third_)                                                                          \
    ((unsigned int)(first_) | ((unsigned int)(second_) << 8u) | ((unsigned int)(third_) << 16u))

// The color of the fill or of the stroke: its space, its components, the color that they give, and its alpha. A
// pattern takes the place of the color
typedef struct
{
    PdfSpace space;
    float value[PDF_COMPONENTS];
    Color color;
    float alpha;
    PdfValue pattern;
} PageInk;

// The state of the graphics: the matrix from the units of the user to pixels, the clip, and the two colors. Then the
// pen, the blend mode and the state of the text
typedef struct
{
    float matrix[6];
    PdfClip clip;
    PageInk fill;
    PageInk stroke;
    unsigned int blend;
    PdfPen pen;
    const PdfFont *font;
    float size;
    float letter;
    float word;
    float across;
    float leading;
    float rise;
    unsigned int mode;
} PageState;

// The run of a page. It holds the document, the raster, the fonts, the states and their count, and the path of a
// glyph. `depth` counts the contents inside others, and `states` the states of them all
typedef struct
{
    PdfDocument *document;
    PdfCanvas canvas;
    PdfFonts fonts;
    PageState *state;
    unsigned int states;
    PdfPath glyph;
    unsigned int depth;
} PageRun;

// One content: its resources and its path, with the path's point now and first point in the units of the user. Then
// the two matrices of its text, its operands, and the clip that the next path operator makes. The colors do not
// change where `plain` is 1, as a glyph that is a shape asks
typedef struct
{
    PageRun *run;
    PdfValue resources;
    PdfPath path;
    float now[2];
    float first[2];
    float text[6];
    float line[6];
    PdfValue operand[PAGE_OPERANDS];
    unsigned int operands;
    unsigned int clips;
    int plain;
    unsigned int least;
} PageContent;

static void content_run(PageRun *run, PdfValue resources, const unsigned char *bytes, unsigned long long size,
                        int plain);

static PageState *state_now(const PageRun *run)
{
    return &run->state[run->states - 1u];
}

// the operand `at` as a number, 0 where there is none
static float operand_number(const PageContent *content, unsigned int at)
{
    return (at < content->operands) ? pdf_number(content->operand[at], 0.0f) : 0.0f;
}

// the last operand, no value where there is none
static PdfValue operand_last(const PageContent *content)
{
    return (content->operands != 0u) ? content->operand[content->operands - 1u] : (PdfValue){0};
}

// the resource of the kind `kind` that the name `name` names
static PdfValue resource_found(const PageContent *content, const char *kind, PdfValue name)
{
    PdfDocument *const document = content->run->document;
    PdfValue cursor = pdf_walk(pdf_key(document, content->resources, kind));
    PdfValue key;
    PdfValue value;
    const unsigned long long length = name.end - name.at;
    while ((name.bytes != NULL) && pdf_pair_next(&cursor, &key, &value))
    {
        if (((key.end - key.at) == length) &&
            (memor.cmp(&(MemoriaCfg){
                 .src = key.bytes + key.at, .other = name.bytes + name.at, .bytes = length}) == 0))
        {
            return pdf_resolved(document, value);
        }
    }
    return (PdfValue){0};
}

// ---- the states ----

static void state_saved(PageRun *run)
{
    if (run->states < PAGE_STATES)
    {
        run->state[run->states] = run->state[run->states - 1u];
        run->states += 1u;
    }
}

static void state_restored(PageRun *run, unsigned int least)
{
    run->states -= (run->states > least) ? 1u : 0u;
}

// the state that the dictionary of an ExtGState sets
static void state_set(PageContent *content, PdfValue dictionary)
{
    PageRun *const run = content->run;
    PdfDocument *const document = run->document;
    PageState *const state = state_now(run);
    state->fill.alpha = pdf_number(pdf_key(document, dictionary, "ca"), state->fill.alpha);
    state->stroke.alpha = pdf_number(pdf_key(document, dictionary, "CA"), state->stroke.alpha);
    state->pen.width = pdf_number(pdf_key(document, dictionary, "LW"), state->pen.width);
    state->pen.miter = pdf_number(pdf_key(document, dictionary, "ML"), state->pen.miter);
    // the forms of a cap and of a join are 0 to 2
    state->pen.cap = (unsigned int)pdf_whole(pdf_key(document, dictionary, "LC"), (long long)state->pen.cap) & 3u;
    state->pen.join = (unsigned int)pdf_whole(pdf_key(document, dictionary, "LJ"), (long long)state->pen.join) & 3u;
    const PdfValue blend = pdf_key(document, dictionary, "BM");
    const PdfValue mode = (pdf_kind(blend) == PDF_TOKEN_ARRAY) ? pdf_item(document, blend, 0u) : blend;
    static const char *const s_blends[7] = {"Normal",  "Multiply", "Screen", "Darken",
                                            "Lighten", "HardLight", "Difference"};
    // the light of HardLight is that of the ground in Overlay, which stands for both here
    static const unsigned int s_modes[7] = {0u, 1u, 2u, 3u, 4u, 5u, 6u};
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        state->blend = pdf_named(mode, s_blends[at]) ? s_modes[at] : state->blend;
    }
    const PdfValue font = pdf_key(document, dictionary, "Font");
    if (pdf_kind(font) == PDF_TOKEN_ARRAY)
    {
        state->font = pdf_font(document, &run->fonts, pdf_item(document, font, 0u));
        state->size = pdf_number(pdf_item(document, font, 1u), state->size);
    }
}

// ---- the colors ----

// `ink` in the space `space`, at its first color
static void ink_spaced(PageContent *content, PageInk *ink, PdfSpace space)
{
    ink->space = space;
    ink->pattern = (PdfValue){0};
    pdf_space_begun(&ink->space, ink->value);
    ink->color = pdf_color(content->run->document, &ink->space, ink->value);
}

// the components of `ink` from the operands, and the pattern that the last of them names
static void ink_colored(PageContent *content, PageInk *ink)
{
    const PdfValue last = operand_last(content);
    if (pdf_kind(last) == PDF_TOKEN_NAME)
    {
        ink->pattern = resource_found(content, "Pattern", last);
        return;
    }
    ink->pattern = (PdfValue){0};
    for (unsigned int part = 0u; (part < content->operands) && (part < PDF_COMPONENTS); part += 1u)
    {
        ink->value[part] = operand_number(content, part);
    }
    ink->color = pdf_color(content->run->document, &ink->space, ink->value);
}

// `ink` in the device space of its `count` operands
static void ink_plain(PageContent *content, PageInk *ink, unsigned int count)
{
    ink->space = (PdfSpace){.kind = (count == 4u) ? PDF_SPACE_CMYK : ((count == 3u) ? PDF_SPACE_RGB : PDF_SPACE_GRAY),
                            .components = count};
    ink_colored(content, ink);
}

// ---- the paths ----

// a point of the path from the units of the user to pixels, into `out`
static void path_pixel(PageContent *content, float x, float y, float *out)
{
    pdf_matrix_point(state_now(content->run)->matrix, x, y, out);
    content->now[0] = x;
    content->now[1] = y;
}

static void path_moved(PageContent *content, float x, float y)
{
    float point[2];
    path_pixel(content, x, y, point);
    content->first[0] = x;
    content->first[1] = y;
    pdf_path_step(&content->path, PDF_MOVE, point);
}

static void path_lined(PageContent *content, float x, float y)
{
    float point[2];
    path_pixel(content, x, y, point);
    pdf_path_step(&content->path, PDF_LINE, point);
}

static void path_curved(PageContent *content, const float *by)
{
    float point[3][2];
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        path_pixel(content, by[2u * at], by[(2u * at) + 1u], point[at]);
    }
    pdf_path_step(&content->path, PDF_CURVE, point[0]);
}

static void path_closed(PageContent *content)
{
    pdf_path_step(&content->path, PDF_CLOSE, NULL);
    content->now[0] = content->first[0];
    content->now[1] = content->first[1];
}

// the path filled with the color of the state
static void shape_filled(PageRun *run, const PdfPath *path, int even)
{
    const PageState *const state = state_now(run);
    if (state->fill.pattern.bytes != NULL)
    {
        return;
    }
    const PdfPaint paint = {.color = state->fill.color, .alpha = state->fill.alpha, .blend = state->blend};
    pdf_path_filled(&run->canvas, path, even, &state->clip, &paint);
}

static void shape_stroked(PageRun *run, const PdfPath *path)
{
    const PageState *const state = state_now(run);
    if (state->stroke.pattern.bytes != NULL)
    {
        return;
    }
    PdfPen pen = state->pen;
    memor.cpy(&(MemoriaCfg){.dst = pen.matrix, .src = state->matrix, .bytes = sizeof(pen.matrix)});
    const PdfPaint paint = {.color = state->stroke.color, .alpha = state->stroke.alpha, .blend = state->blend};
    pdf_path_stroked(&run->canvas, path, &pen, &state->clip, &paint);
}

// The path painted and let go. `fill` is 0 for no fill, 1 for the nonzero rule and 2 for the even and odd one. The clip
// that an operator before asked for cuts after the paint
static void path_painted(PageContent *content, unsigned int fill, int stroke, int close)
{
    PageRun *const run = content->run;
    if (close)
    {
        path_closed(content);
    }
    if (fill != 0u)
    {
        shape_filled(run, &content->path, fill == 2u);
    }
    if (stroke)
    {
        shape_stroked(run, &content->path);
    }
    if (content->clips != 0u)
    {
        pdf_path_clipped(&run->canvas, &content->path, content->clips == 2u, &state_now(run)->clip);
    }
    content->clips = 0u;
    content->path.steps = 0u;
    content->path.points = 0u;
}

// ---- the images ----

// What an image paints: its pixels, and the matrix from the pixels of the raster to its own. `reach` is the half of
// the box that one pixel of the raster covers there. A stencil takes `color`
typedef struct
{
    const PdfImage *image;
    float back[6];
    float reach[2];
    Color color;
} PageSource;

// The mean of the image under the pixel at `x` and `y`, by the share of each of its pixels
static Color source_color(const void *source, int x, int y)
{
    const PageSource *const from = source;
    const PdfImage *const image = from->image;
    float middle[2];
    pdf_matrix_point(from->back, (float)x + 0.5f, (float)y + 0.5f, middle);
    const float side[2] = {(float)image->width, (float)image->height};
    float least[2];
    float most[2];
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        // a pixel at the edge takes the nearest part of the image
        const float at = arith_clamp_f32(middle[axis], 0.0f, side[axis] - 0.001f);
        least[axis] = arith_clamp_f32(at - from->reach[axis], 0.0f, side[axis]);
        most[axis] = arith_clamp_f32(at + from->reach[axis], 0.0f, side[axis]);
    }
    float sum[4] = {0.0f};
    float whole = 0.0f;
    // the clamps keep each place in the image
    for (unsigned int row = (unsigned int)least[1]; (row < image->height) && ((float)row < most[1]); row += 1u)
    {
        const float down = arith_min_f32(most[1], (float)row + 1.0f) - arith_max_f32(least[1], (float)row);
        for (unsigned int column = (unsigned int)least[0]; (column < image->width) && ((float)column < most[0]);
             column += 1u)
        {
            const float across =
                arith_min_f32(most[0], (float)column + 1.0f) - arith_max_f32(least[0], (float)column);
            const Color color = image->pixels[((unsigned long long)row * image->width) + column];
            const float share = across * down;
            const float alpha = share * (float)ALPHA_OF(color);
            sum[0] += alpha * (float)RED_OF(color);
            sum[1] += alpha * (float)GREEN_OF(color);
            sum[2] += alpha * (float)BLUE_OF(color);
            sum[3] += alpha;
            whole += share;
        }
    }
    if ((whole <= 0.0f) || (sum[3] <= 0.0f))
    {
        return 0u;
    }
    // each mean is at most 255
    const unsigned int alpha = (unsigned int)((sum[3] / whole) + 0.5f);
    if (image->stencil)
    {
        return (from->color & 0x00ffffffu) | ((Color)alpha << 24u);
    }
    return RGBA((unsigned int)((sum[0] / sum[3]) + 0.5f), (unsigned int)((sum[1] / sum[3]) + 0.5f),
                (unsigned int)((sum[2] / sum[3]) + 0.5f), alpha);
}

// the image `image` drawn over the unit square of the user
static void image_drawn(PageRun *run, const PdfImage *image)
{
    const PageState *const state = state_now(run);
    PageSource source = {.image = image, .color = state->fill.color};
    // the image's first row is at the top of the square
    const float place[6] = {1.0f / (float)image->width, 0.0f, 0.0f, -1.0f / (float)image->height, 0.0f, 1.0f};
    float joined[6];
    pdf_matrix_joined(place, state->matrix, joined);
    if (!pdf_matrix_back(joined, source.back))
    {
        return;
    }
    source.reach[0] = (arith_abs_f32(source.back[0]) + arith_abs_f32(source.back[2])) / 2.0f;
    source.reach[1] = (arith_abs_f32(source.back[1]) + arith_abs_f32(source.back[3])) / 2.0f;
    static const float s_corners[4][2] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
    unsigned char step[5] = {PDF_MOVE, PDF_LINE, PDF_LINE, PDF_LINE, PDF_CLOSE};
    float point[4][2];
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        pdf_matrix_point(state->matrix, s_corners[corner][0], s_corners[corner][1], point[corner]);
    }
    const PdfPath path = {.step = step, .point = point, .steps = 5u, .points = 4u, .steps_max = 5u, .points_max = 4u};
    const PdfPaint paint = {
        .alpha = state->fill.alpha, .blend = state->blend, .at = source_color, .source = &source};
    pdf_path_filled(&run->canvas, &path, 0, &state->clip, &paint);
}

// the form `form` run inside the state now, with its own matrix, clip and resources
static void form_run(PageContent *content, PdfValue form)
{
    PageRun *const run = content->run;
    PdfDocument *const document = run->document;
    const unsigned char *bytes = NULL;
    unsigned long long size = 0ULL;
    const unsigned int cells = document->cells;
    if ((run->depth >= PDF_DEPTH) || (pdf_stream(document, form, &bytes, &size) != PDF_STREAM_BYTES))
    {
        return;
    }
    const unsigned int states = run->states;
    state_saved(run);
    if (run->states == states)
    {
        return;
    }
    PageState *const state = state_now(run);
    float matrix[6] = {1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
    float box[4] = {0.0f};
    (void)pdf_numbers(document, pdf_key(document, form, "Matrix"), matrix, 6u);
    pdf_matrix_joined(matrix, state->matrix, state->matrix);
    if (pdf_numbers(document, pdf_key(document, form, "BBox"), box, 4u) == 4u)
    {
        unsigned char step[5] = {PDF_MOVE, PDF_LINE, PDF_LINE, PDF_LINE, PDF_CLOSE};
        float point[4][2];
        pdf_matrix_point(state->matrix, box[0], box[1], point[0]);
        pdf_matrix_point(state->matrix, box[2], box[1], point[1]);
        pdf_matrix_point(state->matrix, box[2], box[3], point[2]);
        pdf_matrix_point(state->matrix, box[0], box[3], point[3]);
        const PdfPath path = {
            .step = step, .point = point, .steps = 5u, .points = 4u, .steps_max = 5u, .points_max = 4u};
        pdf_path_clipped(&run->canvas, &path, 0, &state->clip);
    }
    const PdfValue resources = pdf_key(document, form, "Resources");
    content_run(run, (resources.bytes != NULL) ? resources : content->resources, bytes, size, content->plain);
    run->states = states;
    pdf_let(document, cells);
}

// the form or the image that the operator Do names
static void object_drawn(PageContent *content)
{
    PdfDocument *const document = content->run->document;
    const PdfValue object = resource_found(content, "XObject", operand_last(content));
    const PdfValue type = pdf_key(document, object, "Subtype");
    if (pdf_named(type, "Form"))
    {
        form_run(content, object);
        return;
    }
    if (!pdf_named(type, "Image"))
    {
        return;
    }
    const unsigned int cells = document->cells;
    const unsigned char *bytes = NULL;
    unsigned long long size = 0ULL;
    PdfImage image;
    const unsigned int read = pdf_stream(document, object, &bytes, &size);
    if (pdf_image(document, content->resources, object, bytes, size, read, &image))
    {
        image_drawn(content->run, &image);
    }
    pdf_let(document, cells);
}

// The image inside a content, from the word BI. Its dictionary goes up to the word ID. Its data ends at the word EI, or
// after the bytes that its size gives where no filter applies
static void inline_drawn(PageContent *content, PdfValue *cursor)
{
    PdfDocument *const document = content->run->document;
    PdfValue token;
    const unsigned long long from = cursor->at;
    unsigned long long to = from;
    for (unsigned int kind = pdf_token(cursor, 0, &token);
         (kind != PDF_TOKEN_END) && !((kind == PDF_TOKEN_WORD) && pdf_worded(token, "ID"));
         kind = pdf_token(cursor, 0, &token))
    {
        to = token.end;
    }
    // the pairs stand with no brackets, thus the reader gives them a dictionary of their own
    const unsigned int cells = document->cells;
    unsigned char *const pairs = pdf_taken(document, (to - from) + 6ULL);
    if ((pairs == NULL) || (cursor->at >= cursor->end))
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = pairs, .src = "<< ", .bytes = 3u});
    memor.cpy(&(MemoriaCfg){.dst = pairs + 3, .src = cursor->bytes + from, .bytes = to - from});
    memor.cpy(&(MemoriaCfg){.dst = pairs + 3 + (to - from), .src = " >>", .bytes = 3u});
    const PdfValue dictionary = {pairs, 0ULL, (to - from) + 6ULL};
    const unsigned long long data = cursor->at + 1ULL;
    unsigned long long end = data;
    // the word EI stands between blanks, and what follows it reads as a content
    do
    {
        end = pdf_found(cursor->bytes, end + 1ULL, cursor->end, "EI");
    } while ((end < cursor->end) && !((cursor->bytes[end - 1ULL] <= ' ') &&
                                      (((end + 2ULL) >= cursor->end) || (cursor->bytes[end + 2ULL] <= ' '))));
    cursor->at = ((end + 2ULL) < cursor->end) ? end + 2ULL : cursor->end;
    const unsigned char *bytes = NULL;
    unsigned long long size = 0ULL;
    PdfImage image;
    const unsigned int read =
        (end > data) ? pdf_decoded(document, dictionary, cursor->bytes + data, end - data, &bytes, &size)
                     : PDF_STREAM_NONE;
    if (pdf_image(document, content->resources, dictionary, bytes, size, read, &image))
    {
        image_drawn(content->run, &image);
    }
    pdf_let(document, cells);
}

// ---- the text ----

// the glyph of `code` drawn where the text is now, with `matrix` from the em of the glyph to pixels
static void glyph_drawn(PageContent *content, const PdfFont *font, unsigned int glyph, unsigned int code,
                        const float *matrix)
{
    PageRun *const run = content->run;
    const PageState *const state = state_now(run);
    if (font->kind == PDF_FONT_CONTENT)
    {
        const unsigned char *bytes = NULL;
        unsigned long long size = 0ULL;
        PdfDocument *const document = run->document;
        const unsigned int cells = document->cells;
        const PdfValue shape = pdf_resolved(document, font->content[code & 0xffu]);
        if ((run->depth >= PDF_DEPTH) || (state->mode == 3u) || (run->states >= PAGE_STATES) ||
            (pdf_stream(document, shape, &bytes, &size) != PDF_STREAM_BYTES))
        {
            return;
        }
        const unsigned int states = run->states;
        state_saved(run);
        pdf_matrix_joined(font->matrix, matrix, state_now(run)->matrix);
        content_run(run, (font->resources.bytes != NULL) ? font->resources : content->resources, bytes, size,
                    content->plain);
        run->states = states;
        pdf_let(document, cells);
        return;
    }
    run->glyph.steps = 0u;
    run->glyph.points = 0u;
    pdf_font_outline(&run->fonts, font, glyph, matrix, &run->glyph);
    const unsigned int mode = state->mode & 3u;
    if ((mode == 0u) || (mode == 2u))
    {
        shape_filled(run, &run->glyph, 0);
    }
    if ((mode == 1u) || (mode == 2u))
    {
        shape_stroked(run, &run->glyph);
    }
}

// the text moved on by `by` in its own units
static void text_moved(PageContent *content, float by)
{
    content->text[4] += by * content->text[0];
    content->text[5] += by * content->text[1];
}

// the string `string` shown, each code with its glyph and its width
static void text_shown(PageContent *content, PdfValue string)
{
    PageRun *const run = content->run;
    PdfDocument *const document = run->document;
    const PdfFont *const font = state_now(run)->font;
    const unsigned int cells = document->cells;
    const unsigned long long room = string.end - string.at;
    unsigned char *const bytes = (font != NULL) ? pdf_taken(document, room) : NULL;
    if (bytes == NULL)
    {
        return;
    }
    const unsigned long long count = pdf_string(string, bytes, room);
    const unsigned int width = font->wide ? 2u : 1u;
    for (unsigned long long at = 0ULL; (at + width) <= count; at += width)
    {
        // a content inside the text can move the states, thus each glyph asks for the one now
        const PageState *const state = state_now(run);
        const unsigned int code = font->wide ? (((unsigned int)bytes[at] << 8u) | bytes[at + 1ULL]) : bytes[at];
        unsigned int cid = 0u;
        const unsigned int glyph = pdf_font_glyph(font, code, &cid);
        const float place[6] = {state->size * state->across, 0.0f, 0.0f, state->size, 0.0f, state->rise};
        float matrix[6];
        pdf_matrix_joined(place, content->text, matrix);
        pdf_matrix_joined(matrix, state->matrix, matrix);
        glyph_drawn(content, font, glyph, code, matrix);
        const float advance = ((cid < font->advances) ? font->advance[cid] : font->otherwise) / 1000.0f;
        const float word = (!font->wide && (code == 32u)) ? state->word : 0.0f;
        text_moved(content, ((advance * state->size) + state->letter + word) * state->across);
    }
    pdf_let(document, cells);
}

// the strings of the array `array` shown, with the moves between them in thousandths of the em
static void text_parts_shown(PageContent *content, PdfValue array)
{
    PdfValue cursor = pdf_walk(array);
    PdfValue value;
    while (cursor.bytes != NULL)
    {
        const unsigned int kind = pdf_value_next(&cursor, 0, &value);
        if ((kind == PDF_TOKEN_END) || (kind == PDF_TOKEN_ARRAY_END))
        {
            return;
        }
        if (kind == PDF_TOKEN_NUMBER)
        {
            const PageState *const state = state_now(content->run);
            text_moved(content, (-pdf_number(value, 0.0f) / 1000.0f) * state->size * state->across);
        }
        else
        {
            text_shown(content, value);
        }
    }
}

// the text set at the start of a line, `x` and `y` from the start of the line before
static void text_lined(PageContent *content, float x, float y)
{
    const float moved[6] = {1.0f, 0.0f, 0.0f, 1.0f, x, y};
    pdf_matrix_joined(moved, content->line, content->line);
    memor.cpy(&(MemoriaCfg){.dst = content->text, .src = content->line, .bytes = sizeof(content->text)});
}

// ---- the operators ----

// the dashes of the operator d: the array of their lengths, and the phase
static void dashes_set(PageContent *content)
{
    PdfPen *const pen = &state_now(content->run)->pen;
    pen->dashes = (content->operands == 2u) ? pdf_numbers(content->run->document, content->operand[0], pen->dash,
                                                          PDF_DASHES / 2u)
                                            : 0u;
    pen->phase = arith_max_f32(operand_number(content, 1u), 0.0f);
    float whole = 0.0f;
    for (unsigned int dash = 0u; dash < pen->dashes; dash += 1u)
    {
        pen->dash[dash] = arith_max_f32(pen->dash[dash], 0.0f);
        whole += pen->dash[dash];
    }
    if ((pen->dashes % 2u) != 0u)
    {
        // an odd count of lengths goes round twice, thus the pen draws and rests in turn
        memor.cpy(&(MemoriaCfg){
            .dst = pen->dash + pen->dashes, .src = pen->dash, .bytes = pen->dashes * sizeof(float)});
        pen->dashes *= 2u;
        whole *= 2.0f;
    }
    pen->dashes = (whole > 0.0f) ? pen->dashes : 0u;
    // the phase goes no further than one round of the dashes
    pen->phase = (whole > 0.0f) ? pen->phase - (whole * arith_floor_f32(pen->phase / whole)) : 0.0f;
}

// the operator `name` run where it sets the state or the text. 1, or 0 where it is none of those
static int operator_state(PageContent *content, unsigned int name)
{
    PageRun *const run = content->run;
    PdfDocument *const document = run->document;
    PageState *const state = state_now(run);
    float number[6];
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        number[at] = operand_number(content, at);
    }
    switch (name)
    {
    case OPERATOR_OF('q', 0u, 0u):
        state_saved(run);
        return 1;
    case OPERATOR_OF('Q', 0u, 0u):
        state_restored(run, content->least);
        return 1;
    case OPERATOR_OF('c', 'm', 0u):
        pdf_matrix_joined(number, state->matrix, state->matrix);
        return 1;
    case OPERATOR_OF('w', 0u, 0u):
        state->pen.width = arith_abs_f32(number[0]);
        return 1;
    case OPERATOR_OF('J', 0u, 0u):
        // the forms of a cap and of a join are 0 to 2
        state->pen.cap = (unsigned int)pdf_whole(operand_last(content), 0LL) & 3u;
        return 1;
    case OPERATOR_OF('j', 0u, 0u):
        state->pen.join = (unsigned int)pdf_whole(operand_last(content), 0LL) & 3u;
        return 1;
    case OPERATOR_OF('M', 0u, 0u):
        state->pen.miter = number[0];
        return 1;
    case OPERATOR_OF('d', 0u, 0u):
        dashes_set(content);
        return 1;
    case OPERATOR_OF('g', 's', 0u):
        state_set(content, resource_found(content, "ExtGState", operand_last(content)));
        return 1;
    case OPERATOR_OF('B', 'T', 0u):
        memor.cpy(&(MemoriaCfg){.dst = content->text,
                                .src = (float[6]){1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f},
                                .bytes = sizeof(content->text)});
        memor.cpy(&(MemoriaCfg){.dst = content->line, .src = content->text, .bytes = sizeof(content->line)});
        return 1;
    case OPERATOR_OF('E', 'T', 0u):
        return 1;
    case OPERATOR_OF('T', 'c', 0u):
        state->letter = number[0];
        return 1;
    case OPERATOR_OF('T', 'w', 0u):
        state->word = number[0];
        return 1;
    case OPERATOR_OF('T', 'z', 0u):
        state->across = number[0] / 100.0f;
        return 1;
    case OPERATOR_OF('T', 'L', 0u):
        state->leading = number[0];
        return 1;
    case OPERATOR_OF('T', 's', 0u):
        state->rise = number[0];
        return 1;
    case OPERATOR_OF('T', 'r', 0u):
        // the modes are 0 to 7
        state->mode = (unsigned int)pdf_whole(operand_last(content), 0LL) & 7u;
        return 1;
    case OPERATOR_OF('T', 'f', 0u):
        state->font = (content->operands >= 2u)
                          ? pdf_font(document, &run->fonts, resource_found(content, "Font", content->operand[0]))
                          : NULL;
        state->size = number[1];
        return 1;
    case OPERATOR_OF('T', 'd', 0u):
        text_lined(content, number[0], number[1]);
        return 1;
    case OPERATOR_OF('T', 'D', 0u):
        state->leading = -number[1];
        text_lined(content, number[0], number[1]);
        return 1;
    case OPERATOR_OF('T', 'm', 0u):
        memor.cpy(&(MemoriaCfg){.dst = content->text, .src = number, .bytes = sizeof(content->text)});
        memor.cpy(&(MemoriaCfg){.dst = content->line, .src = number, .bytes = sizeof(content->line)});
        return 1;
    case OPERATOR_OF('T', '*', 0u):
        text_lined(content, 0.0f, -state->leading);
        return 1;
    case OPERATOR_OF('T', 'j', 0u):
        text_shown(content, operand_last(content));
        return 1;
    case OPERATOR_OF('T', 'J', 0u):
        text_parts_shown(content, operand_last(content));
        return 1;
    case OPERATOR_OF('\'', 0u, 0u):
        text_lined(content, 0.0f, -state->leading);
        text_shown(content, operand_last(content));
        return 1;
    case OPERATOR_OF('"', 0u, 0u):
        state->word = number[0];
        state->letter = number[1];
        text_lined(content, 0.0f, -state->leading);
        text_shown(content, operand_last(content));
        return 1;
    default:
        return 0;
    }
}

// the operator `name` run where it makes or paints a path. 1, or 0 where it is none of those
static int operator_path(PageContent *content, unsigned int name)
{
    float number[6];
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        number[at] = operand_number(content, at);
    }
    switch (name)
    {
    case OPERATOR_OF('m', 0u, 0u):
        path_moved(content, number[0], number[1]);
        return 1;
    case OPERATOR_OF('l', 0u, 0u):
        path_lined(content, number[0], number[1]);
        return 1;
    case OPERATOR_OF('c', 0u, 0u):
        path_curved(content, number);
        return 1;
    case OPERATOR_OF('v', 0u, 0u): {
        const float by[6] = {content->now[0], content->now[1], number[0], number[1], number[2], number[3]};
        path_curved(content, by);
        return 1;
    }
    case OPERATOR_OF('y', 0u, 0u): {
        const float by[6] = {number[0], number[1], number[2], number[3], number[2], number[3]};
        path_curved(content, by);
        return 1;
    }
    case OPERATOR_OF('h', 0u, 0u):
        path_closed(content);
        return 1;
    case OPERATOR_OF('r', 'e', 0u):
        path_moved(content, number[0], number[1]);
        path_lined(content, number[0] + number[2], number[1]);
        path_lined(content, number[0] + number[2], number[1] + number[3]);
        path_lined(content, number[0], number[1] + number[3]);
        path_closed(content);
        return 1;
    case OPERATOR_OF('S', 0u, 0u):
        path_painted(content, 0u, 1, 0);
        return 1;
    case OPERATOR_OF('s', 0u, 0u):
        path_painted(content, 0u, 1, 1);
        return 1;
    case OPERATOR_OF('f', 0u, 0u):
    case OPERATOR_OF('F', 0u, 0u):
        path_painted(content, 1u, 0, 0);
        return 1;
    case OPERATOR_OF('f', '*', 0u):
        path_painted(content, 2u, 0, 0);
        return 1;
    case OPERATOR_OF('B', 0u, 0u):
        path_painted(content, 1u, 1, 0);
        return 1;
    case OPERATOR_OF('B', '*', 0u):
        path_painted(content, 2u, 1, 0);
        return 1;
    case OPERATOR_OF('b', 0u, 0u):
        path_painted(content, 1u, 1, 1);
        return 1;
    case OPERATOR_OF('b', '*', 0u):
        path_painted(content, 2u, 1, 1);
        return 1;
    case OPERATOR_OF('n', 0u, 0u):
        path_painted(content, 0u, 0, 0);
        return 1;
    case OPERATOR_OF('W', 0u, 0u):
        content->clips = 1u;
        return 1;
    case OPERATOR_OF('W', '*', 0u):
        content->clips = 2u;
        return 1;
    case OPERATOR_OF('D', 'o', 0u):
        object_drawn(content);
        return 1;
    default:
        return 0;
    }
}

// the operator `name` run where it sets a color
static void operator_color(PageContent *content, unsigned int name)
{
    PageRun *const run = content->run;
    PdfDocument *const document = run->document;
    PageState *const state = state_now(run);
    if (name == OPERATOR_OF('d', '1', 0u))
    {
        // the glyph is a shape alone, and takes the color of the text
        content->plain = 1;
        return;
    }
    if (content->plain)
    {
        return;
    }
    switch (name)
    {
    case OPERATOR_OF('g', 0u, 0u):
        ink_plain(content, &state->fill, 1u);
        break;
    case OPERATOR_OF('G', 0u, 0u):
        ink_plain(content, &state->stroke, 1u);
        break;
    case OPERATOR_OF('r', 'g', 0u):
        ink_plain(content, &state->fill, 3u);
        break;
    case OPERATOR_OF('R', 'G', 0u):
        ink_plain(content, &state->stroke, 3u);
        break;
    case OPERATOR_OF('k', 0u, 0u):
        ink_plain(content, &state->fill, 4u);
        break;
    case OPERATOR_OF('K', 0u, 0u):
        ink_plain(content, &state->stroke, 4u);
        break;
    case OPERATOR_OF('c', 's', 0u):
        ink_spaced(content, &state->fill, pdf_space(document, content->resources, operand_last(content)));
        break;
    case OPERATOR_OF('C', 'S', 0u):
        ink_spaced(content, &state->stroke, pdf_space(document, content->resources, operand_last(content)));
        break;
    case OPERATOR_OF('s', 'c', 0u):
    case OPERATOR_OF('s', 'c', 'n'):
        ink_colored(content, &state->fill);
        break;
    case OPERATOR_OF('S', 'C', 0u):
    case OPERATOR_OF('S', 'C', 'N'):
        ink_colored(content, &state->stroke);
        break;
    default:
        break;
    }
}

// the content of `size` bytes of `bytes` run in the state now
static void content_run(PageRun *run, PdfValue resources, const unsigned char *bytes, unsigned long long size,
                        int plain)
{
    PdfDocument *const document = run->document;
    PageContent *const content = pdf_taken(document, sizeof(PageContent));
    if (content == NULL)
    {
        return;
    }
    memor.set(&(MemoriaCfg){.dst = content, .val = 0, .bytes = sizeof(*content)});
    content->run = run;
    content->resources = resources;
    content->plain = plain;
    content->least = run->states;
    // An operator of a path takes two bytes at least, and gives five steps at most, in the eleven bytes of a box. A
    // point takes four bytes at least
    if (!pdf_path_taken(document, &content->path, (size / 2ULL) + 8ULL, (size / 2ULL) + 8ULL))
    {
        return;
    }
    run->depth += 1u;
    PdfValue cursor = {bytes, 0ULL, size};
    PdfValue value;
    for (unsigned int kind = pdf_value_next(&cursor, 0, &value); kind != PDF_TOKEN_END;
         kind = pdf_value_next(&cursor, 0, &value))
    {
        const int literal = pdf_worded(value, "true") || pdf_worded(value, "false") || pdf_worded(value, "null");
        if ((kind != PDF_TOKEN_WORD) || literal)
        {
            if (content->operands < PAGE_OPERANDS)
            {
                content->operand[content->operands] = value;
                content->operands += 1u;
            }
            continue;
        }
        const unsigned long long length = value.end - value.at;
        const unsigned int name =
            OPERATOR_OF(value.bytes[value.at], (length > 1ULL) ? value.bytes[value.at + 1ULL] : 0u,
                        (length > 2ULL) ? value.bytes[value.at + 2ULL] : 0u);
        if (name == OPERATOR_OF('B', 'I', 0u))
        {
            inline_drawn(content, &cursor);
        }
        else if ((length <= 3ULL) && !operator_path(content, name) && !operator_state(content, name))
        {
            operator_color(content, name);
        }
        content->operands = 0u;
    }
    run->depth -= 1u;
    run->states = content->least;
}

// ---- the calls ----

// the matrix from the units of the page to the pixels of a raster of `width` by `height`, into `out`
static void page_matrix(const PdfPage *page, float width, float height, float *out)
{
    const float wide = page->box[2] - page->box[0];
    const float tall = page->box[3] - page->box[1];
    // the box as a unit square with y down, for each turn
    static const float s_turns[4][6] = {{1.0f, 0.0f, 0.0f, -1.0f, 0.0f, 1.0f},
                                        {0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f},
                                        {-1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f},
                                        {0.0f, -1.0f, -1.0f, 0.0f, 1.0f, 1.0f}};
    const float unit[6] = {1.0f / wide, 0.0f, 0.0f, 1.0f / tall, -page->box[0] / wide, -page->box[1] / tall};
    const float size[6] = {width, 0.0f, 0.0f, height, 0.0f, 0.0f};
    pdf_matrix_joined(unit, s_turns[page->turn], out);
    pdf_matrix_joined(out, size, out);
}

// the width and the height of `page` as it shows, into `size`
static void page_sized(const PdfPage *page, float *size)
{
    const unsigned int turned = page->turn % 2u;
    size[turned] = page->box[2] - page->box[0];
    size[1u - turned] = page->box[3] - page->box[1];
}

unsigned int pdf_head(const PdfCfg *args)
{
    PdfDocument document;
    PdfPage page;
    unsigned int answer = pdf_opened(&document, args);
    if (document.cell == NULL)
    {
        return answer;
    }
    if (answer == PDF_READ)
    {
        args->head->pages = pdf_pages(&document);
        answer = pdf_page_found(&document, args->page, &page) ? PDF_READ : PDF_NO_PAGE;
    }
    if (answer == PDF_READ)
    {
        float size[2];
        page_sized(&page, size);
        args->head->width = size[0];
        args->head->height = size[1];
        // a page that does not read takes the size of the first one
        for (unsigned int at = 0u; (args->sizes != NULL) && (at < args->head->pages) && (at < args->sizes_most); at += 1u)
        {
            PdfPage one;
            const unsigned int cells = document.cells;
            page_sized(pdf_page_found(&document, at, &one) ? &one : &page, args->sizes[at]);
            pdf_let(&document, cells);
        }
    }
    pdf_closed(&document);
    return answer;
}

unsigned int pdf_page(const PdfCfg *args)
{
    PdfDocument document;
    PdfPage page;
    Raster *const raster = args->raster;
    unsigned int answer = pdf_opened(&document, args);
    if (document.cell == NULL)
    {
        return answer;
    }
    answer = ((answer == PDF_READ) && !pdf_page_found(&document, args->page, &page)) ? PDF_NO_PAGE : answer;
    PageRun *const run = (answer == PDF_READ) ? pdf_taken(&document, sizeof(PageRun)) : NULL;
    if (run != NULL)
    {
        memor.set(&(MemoriaCfg){.dst = run, .val = 0, .bytes = sizeof(*run)});
        run->document = &document;
        run->canvas = (PdfCanvas){.document = &document, .raster = raster};
        run->state = pdf_taken(&document, PAGE_STATES * sizeof(PageState));
        const unsigned long long pixels = (unsigned long long)raster->width * raster->height;
        memor.set(&(MemoriaCfg){.dst = raster->pixels, .val = 0xff, .bytes = pixels * sizeof(Color)});
        const unsigned char *bytes = NULL;
        unsigned long long size = 0ULL;
        if ((run->state != NULL) &&
            pdf_path_taken(&document, &run->glyph, PAGE_GLYPH_STEPS, 3ULL * PAGE_GLYPH_STEPS))
        {
            PageState *const state = run->state;
            memor.set(&(MemoriaCfg){.dst = state, .val = 0, .bytes = sizeof(*state)});
            run->states = 1u;
            // the sides of a raster are far inside what an int represents
            state->clip = (PdfClip){0, 0, (int)raster->width, (int)raster->height, 0u};
            page_matrix(&page, (float)raster->width, (float)raster->height, state->matrix);
            state->fill = (PageInk){.space = {.components = 1u}, .color = 0xff000000u, .alpha = 1.0f};
            state->stroke = state->fill;
            state->pen.width = 1.0f;
            state->pen.miter = 10.0f;
            state->across = 1.0f;
            if (pdf_page_content(&document, &page, &bytes, &size))
            {
                content_run(run, page.resources, bytes, size, 0);
            }
        }
    }
    answer = ((answer == PDF_READ) && document.short_of_cells) ? PDF_NO_CELL : answer;
    pdf_closed(&document);
    return answer;
}
