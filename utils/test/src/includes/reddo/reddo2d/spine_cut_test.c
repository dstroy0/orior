// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_cut_test.c: the check of the find of the atlases beside a file of Spine, and of the regions that their cut
// takes. An atlas with the name of the file gives each of its regions, and so does the one atlas of a folder. More
// atlases give the images that the skeleton names, and a page with straight alpha goes before one with `pma`.
//
// A file with no `images` takes the folder `./images/`. A folder with no atlas gives a note.
//
// Each frame of an index has a file, and so has the first frame by its name alone. A region that does not cut is a
// refusal at its line, and the other regions of its atlas cut. A value of an atlas that the import does not know, and a
// region with no size, each give a note.
//
// Each page and each region that does not cut gives one line of the refusals. A cut with a record writes over the
// images of the last import, and an image that a person changed stays
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/art.h"
#include "../../../../../../includes/reddo/reddo2d/png_write.h"
#include "../../../../../../includes/reddo/reddo2d/spine.h"
#include "../../../ui/cli/cli_check.h"

// the bytes of a text and of a PNG of the check at most
#define CHECK_TEXT 16384u
static char s_text[CHECK_TEXT];
static char s_notes[CHECK_TEXT];
static char s_errors[CHECK_TEXT];
static unsigned char s_png[CHECK_TEXT];
static char s_root[PATH_MAX_LEN];
// the file and the line of the refusal of the last cut
static char s_refused[REDDO2D_ART_PATH];
static unsigned int s_line;
// the record of the cuts, EMBED_NULL where they take none, and the images that the last cut put and those that stay
static Reddo2dImportRecord *s_record;
static unsigned int s_written;
static unsigned int s_kept;

// the sides of each page of the check
#define CHECK_PAGE_WIDTH 4u
#define CHECK_PAGE_HEIGHT 1u

// The skeleton of the check. It names the images `arm` and `leg`
#define CHECK_BODY                                                                                                     \
    "\"bones\":[{\"name\":\"root\"}],\"slots\":[{\"name\":\"a\",\"bone\":\"root\"}],"                                  \
    "\"skins\":[{\"name\":\"default\",\"attachments\":{\"a\":{\"arm\":{\"width\":2,\"height\":1},"                     \
    "\"shin\":{\"path\":\"leg\",\"width\":1,\"height\":1}}}}]}"
static const char s_json[] = "{\"skeleton\":{\"spine\":\"4.2.11\",\"images\":\"./images/\"}," CHECK_BODY;
static const char s_no_images[] = "{\"skeleton\":{\"spine\":\"4.2.11\"}," CHECK_BODY;

// the path `folder`, a slash and `name` under the root of the check into `path`
static void path_joined(const char *folder, const char *name, char *path)
{
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
}

// the terminated `text` written to the file `name` of `folder`
static void file_made(const char *folder, const char *name, const char *text)
{
    char path[PATH_MAX_LEN];
    path_joined(folder, name, path);
    cli_check(
        platform_file_written(path, text, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_TEXT)),
        name);
}

// a page of one color written to the file `name` of `folder`
static void page_made(const char *folder, const char *name, Color color)
{
    Color pixels[CHECK_PAGE_WIDTH * CHECK_PAGE_HEIGHT];
    for (unsigned int at = 0u; at < (CHECK_PAGE_WIDTH * CHECK_PAGE_HEIGHT); at += 1u)
    {
        pixels[at] = color;
    }
    const Raster page = {.width = CHECK_PAGE_WIDTH, .height = CHECK_PAGE_HEIGHT, .pixels = pixels};
    unsigned long long size = 0ULL;
    (void)EMBED_CALL(reddo2d_png.written, Reddo2dPngCfg, .width = CHECK_PAGE_WIDTH, .height = CHECK_PAGE_HEIGHT,
                     .raster = &page, .out = s_png, .room = EMBED_SIZEOF(s_png), .size_out = &size,
                     .owner = g_view_owner);
    char path[PATH_MAX_LEN];
    path_joined(folder, name, path);
    cli_check((size != 0ULL) && platform_file_written(path, s_png, size), name);
}

// the folder `name` made under the root of the check
static void folder_made(const char *name)
{
    char path[PATH_MAX_LEN];
    path_joined(name, "", path);
    cli_check(platform_folders_made(path, 0755u), name);
}

// The first pixel of the image `name` of `folder`, 0 where the file is not there or does not read
static Color image_color(const char *folder, const char *name)
{
    char path[PATH_MAX_LEN];
    path_joined(folder, name, path);
    unsigned long long size = 0ULL;
    Raster raster = {.pixels = EMBED_NULL};
    Color color = 0u;
    if (platform_file_read(path, s_png, EMBED_SIZEOF(s_png), &size) &&
        (EMBED_CALL(reddo2d_png_art.read, Reddo2dPngArtCfg, .bytes = s_png, .size = size, .raster_out = &raster,
                    .owner = g_view_owner) == REDDO2D_READ))
    {
        color = raster.pixels[0];
    }
    if (raster.pixels != EMBED_NULL)
    {
        g_platform_guard->buf_release(raster.pixels, g_view_owner);
    }
    return color;
}

// The text `text` copied into `out` of CHECK_TEXT bytes, terminated, and then ended. A text past those bytes gives an
// empty one, and each check of it fails
static void text_kept(PlatformText *text, char *out)
{
    const unsigned long long size = platform_text_size(text);
    const unsigned long long kept = (size < CHECK_TEXT) ? size : 0ULL;
    const int whole = platform_text_read(text, 0ULL, out, kept);
    out[whole ? kept : 0ULL] = '\0';
    platform_text_ended(text);
}

// The JSON `json`, the file `name` of `folder`, imported and its atlases cut, as r2d does it. The text goes into
// s_text, the notes of both calls into s_notes, and the refusals into s_errors. The answer is that of the cut
static unsigned int json_cut(const char *folder, const char *name, const char *json)
{
    char path[PATH_MAX_LEN];
    char images[REDDO2D_CHAIN_BYTES];
    path_joined(folder, name, path);
    PlatformText text;
    PlatformText notes;
    PlatformText parts;
    PlatformText errors;
    platform_text_begun(&text, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    platform_text_begun(&notes, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    platform_text_begun(&parts, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    platform_text_begun(&errors, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    // a JSON of the check is a few hundred bytes
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = json, .cap = CHECK_TEXT);
    const unsigned int imported = EMBED_CALL(
        reddo2d_spine.imported, Reddo2dSpineCfg, .text = json, .length = length, .name = "hero", .text_out = &text,
        .owner = g_view_owner, .line_out = &s_line, .images_out = images, .notes_out = &notes, .parts = &parts);
    cli_check(imported == REDDO2D_READ, "the JSON of the check imports");
    const unsigned int answer = EMBED_CALL(
        reddo2d_spine.cut, Reddo2dSpineCfg, .path = path, .images = images, .text_out = &text, .notes_out = &notes,
        .parts = &parts, .owner = g_view_owner, .line_out = &s_line, .path_out = s_refused, .errors_out = &errors,
        .record = s_record, .written_out = &s_written, .kept_out = &s_kept);
    text_kept(&errors, s_errors);
    text_kept(&parts, s_text);
    text_kept(&notes, s_notes);
    text_kept(&text, s_text);
    return answer;
}

// whether the terminated `text` ends in the terminated `end`
static int text_ends(const char *text, const char *end)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_TEXT);
    const embed_word tail = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = end, .cap = CHECK_TEXT);
    return (length >= tail) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text + (length - tail), .other = end, .cap = CHECK_TEXT);
}

// whether the terminated texts are the same
static int same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = CHECK_TEXT);
}

// Two atlases with one region of the same name, the one with `pma` first in the order of the names
static void atlases_checked(void)
{
    folder_made("two");
    page_made("two", "hero.png", 0xffff0000u);
    page_made("two", "hero-pma.png", 0xff0000ffu);
    file_made("two", "hero.atlas", "hero.png\nsize: 4, 1\narm\nbounds: 0, 0, 2, 1\nother\nbounds: 2, 0, 1, 1\n");
    file_made("two", "hero-pma.atlas",
              "hero-pma.png\nsize: 4, 1\npma: true\narm\nbounds: 0, 0, 2, 1\nleg\nbounds: 2, 0, 1, 1\n");
    cli_check(json_cut("two", "hero-ess.json", s_json) == REDDO2D_READ, "two atlases beside a JSON cut");
    cli_check(image_color("two", "images/arm.png") == 0xffff0000u,
              "an image of two atlases comes from the page with straight alpha");
    cli_check(image_color("two", "images/leg.png") == 0xff0000ffu,
              "an image that the page with `pma` has alone comes from there");
    cli_check(image_color("two", "images/other.png") == 0u,
              "a region that no attachment names makes no file, where the folder has more atlases");
    cli_check((s_notes[0] == '\0') && !text_ends(s_text, "images ./images/\n"),
              "a cut that takes each image gives no note, and the text names its folder once");
    file_made("two", "hero-ess.atlas", "hero.png\nsize: 4, 1\nother\nbounds: 2, 0, 1, 1\n");
    cli_check((json_cut("two", "hero-ess.json", s_json) == REDDO2D_READ) &&
                  (image_color("two", "images/other.png") == 0xffff0000u),
              "the atlas with the name of the JSON gives each of its regions");
}

// A page whose image is not there stops the cut only where an image comes from that page
static void missing_checked(void)
{
    folder_made("missing");
    page_made("missing", "b.png", 0xffff0000u);
    file_made("missing", "a.atlas", "a.png\nsize: 4, 1\npma: true\narm\nbounds: 0, 0, 2, 1\n");
    file_made("missing", "b.atlas", "b.png\nsize: 4, 1\narm\nbounds: 0, 0, 2, 1\nleg\nbounds: 2, 0, 1, 1\n");
    cli_check((json_cut("missing", "hero.json", s_json) == REDDO2D_READ) &&
                  (image_color("missing", "images/arm.png") == 0xffff0000u),
              "a page that gives no image does not read");
    file_made("missing", "b.atlas", "b.png\nsize: 4, 1\nleg\nbounds: 2, 0, 1, 1\n");
    file_made("missing", "hero.atlas", "c.png\nsize: 4, 1\nhand\nbounds: 0, 0, 1, 1\n");
    cli_check((json_cut("missing", "hero.json", s_json) == REDDO2D_NAME_UNKNOWN) &&
                  text_ends(s_refused, "missing/c.png"),
              "a page that gives an image and is not there is a refusal at its file");
}

// An atlas that does not read, before the atlas of the images in the order of the names
static void damaged_checked(void)
{
    folder_made("damaged");
    page_made("damaged", "b.png", 0xffff0000u);
    file_made("damaged", "a.atlas", "a.png\nsize: 4\n");
    file_made("damaged", "b.atlas", "b.png\nsize: 4, 1\narm\nbounds: 0, 0, 2, 1\nleg\nbounds: 2, 0, 1, 1\n");
    cli_check((json_cut("damaged", "hero.json", s_json) == REDDO2D_WORD_COUNT) && (s_line == 2u) &&
                  text_ends(s_refused, "damaged/a.atlas"),
              "an atlas that does not read is a refusal at its line");
    cli_check((image_color("damaged", "images/arm.png") == 0xffff0000u) &&
                  (image_color("damaged", "images/leg.png") == 0xffff0000u),
              "an atlas that does not read does not stop the next one");
}

// The frames of an index, and a region whose name gives the file of a frame. The region goes before the frame
static void frames_checked(void)
{
    folder_made("frames");
    page_made("frames", "a.png", 0xffff0000u);
    page_made("frames", "b.png", 0xff0000ffu);
    file_made("frames", "hero.atlas",
              "a.png\nsize: 4, 1\nrun\nindex: 1\nbounds: 0, 0, 1, 1\nrun\nindex: 0\nbounds: 0, 0, 2, 1\n"
              "walk\nindex: 4\nbounds: 0, 0, 1, 1\n\n"
              "b.png\nsize: 4, 1\nrun_0\nbounds: 0, 0, 1, 1\nwalk\nbounds: 0, 0, 1, 1\n");
    cli_check(json_cut("frames", "hero.json", s_json) == REDDO2D_READ, "an atlas with frames of an index cuts");
    cli_check((image_color("frames", "images/run.png") == 0xffff0000u) &&
                  (image_color("frames", "images/run-1.png") == 0xffff0000u) &&
                  (image_color("frames", "images/walk-4.png") == 0xffff0000u),
              "each frame has a file of its index, and the first frame has the file of the name");
    cli_check((image_color("frames", "images/run-0.png") == 0xff0000ffu) &&
                  (image_color("frames", "images/walk.png") == 0xff0000ffu),
              "a region with no index goes before a frame of the same file");
}

// A region whose turn is no multiple of 90 degrees, one past its page, one with no size, and values that the import
// does not know
static void values_checked(void)
{
    folder_made("values");
    page_made("values", "a.png", 0xffff0000u);
    file_made("values", "hero.atlas",
              "a.png\nsize: 4, 1\nformat: ASTC\nodd\nbounds: 0, 0, 1, 1\nrotate: 45\norigin: 1, 2\n"
              "arm\nbounds: 0, 0, 2, 1\norigin: 3, 4\nempty\npast\nbounds: 9, 0, 1, 1\nzero\nbounds: 0, 0, 1, 1\n");
    cli_check((json_cut("values", "hero.json", s_json) == REDDO2D_UNKNOWN) && (s_line == 4u) &&
                  text_ends(s_refused, "values/hero.atlas"),
              "a region that does not cut is a refusal at its line, the first one of them");
    cli_check((image_color("values", "images/arm.png") == 0xffff0000u) &&
                  (image_color("values", "images/zero.png") == 0xffff0000u) &&
                  (image_color("values", "images/odd.png") == 0u) && (image_color("values", "images/empty.png") == 0u),
              "a region that does not cut does not stop the others");
    cli_check(same(s_notes, "0: hero.atlas:1: a value that the import does not know: format\n"
                            "0: hero.atlas:4: a value that the import does not know: origin\n"
                            "0: hero.atlas:11: a region with no size has no image: empty\n"),
              "a value that the import does not know gives one note, and so does a region with no size");
}

// the record `name` of `folder` begun for the cuts of the check. Its end writes the file of that record
static void record_begun(const char *folder, const char *name)
{
    static Reddo2dImportRecord s_kept_record;
    char path[PATH_MAX_LEN];
    path_joined(folder, "", path);
    s_record = &s_kept_record;
    cli_check(EMBED_CALL(reddo2d_import_record.begun, Reddo2dImportRecordCfg, .record = s_record, .folder = path,
                         .name = name, .kind = "spine", .source = "hero.json", .bytes = "", .size = 0ULL,
                         .owner = g_view_owner, .text_place = platform_place_g_view_owner) == REDDO2D_READ,
              "a record begins");
}

static void record_ended(const char *folder, const char *file)
{
    char path[PATH_MAX_LEN];
    path_joined(folder, file, path);
    cli_check(EMBED_CALL(reddo2d_import_record.ended, Reddo2dImportRecordCfg, .record = s_record, .path = path,
                         .owner = g_view_owner) == REDDO2D_READ,
              "a record ends");
    s_record = EMBED_NULL;
}

// a JSON with no `images`, and a folder with no atlas
static void images_checked(void)
{
    folder_made("plain");
    page_made("plain", "page.png", 0xff00ff00u);
    file_made("plain", "page.atlas", "page.png\nsize: 4, 1\narm\nbounds: 0, 0, 2, 1\n");
    cli_check((json_cut("plain", "hero.json", s_no_images) == REDDO2D_READ) &&
                  (image_color("plain", "images/arm.png") == 0xff00ff00u) && text_ends(s_text, "images ./images/\n"),
              "a JSON with no `images` cuts into ./images/, and the text names that folder at its end");
    folder_made("none");
    cli_check((json_cut("none", "hero.json", s_no_images) == REDDO2D_READ) && text_ends(s_text, "\nend\n") &&
                  same(s_notes, "0: no atlas is beside the export\n") && (s_line == 0u),
              "a folder with no atlas gives a note, and the text stays as it is");
    folder_made("strange");
    page_made("strange", "page.png", 0xff00ff00u);
    file_made("strange", "page.atlas", "page.png\nsize: 4, 1\n");
    cli_check((json_cut("strange", "hero.json", s_no_images) == REDDO2D_READ) && text_ends(s_text, "\nend\n"),
              "an atlas with no region names no folder in the text");
    folder_made("drive");
    page_made("drive", "page.png", 0xff00ff00u);
    file_made("drive", "page.atlas", "page.png\nsize: 4, 1\narm\nbounds: 0, 0, 2, 1\nleg\nbounds: 2, 0, 1, 1\n");
    record_begun("drive", "hero");
    cli_check((json_cut("drive", "hero.json",
                        "{\"skeleton\":{\"spine\":\"4.2.11\",\"images\":\"C:/art/\"}," CHECK_BODY) == REDDO2D_READ) &&
                  (image_color("drive", "images/arm.png") == 0xff00ff00u) && (s_written == 2u) &&
                  (s_errors[0] == '\0') && text_ends(s_text, "images ./images/\n") &&
                  same(s_notes, "0: the images are on a drive, and the cut takes ./images/ for them: C:/art/\n"),
              "a JSON whose images are on a drive cuts into ./images/, and the text names that folder at its end");
    record_ended("drive", "hero.import");
}

// The line of the refusals that begins with the path of the file `name` of `folder`, and then `rest`. The answer is
// whether that line comes once
static int refusal_once(const char *folder, const char *name, const char *rest)
{
    char line[PATH_MAX_LEN];
    path_joined(folder, name, line);
    VerbaLinea more = mmgr_line_over(line, EMBED_SIZEOF(line));
    more.at = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = EMBED_SIZEOF(line));
    mmgr_line_put(&more, rest);
    const embed_word length = mmgr_line_finish(&more);
    const char *const first = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_errors, .cap = CHECK_TEXT,
                                         .other = line, .other_len = length);
    return (first != EMBED_NULL) && ((first == s_errors) || (first[-1] == '\n')) &&
           !EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = first + length, .cap = CHECK_TEXT - length, .other = line,
                       .other_len = length);
}

// the lines of the refusals
static unsigned int refusals_counted(void)
{
    unsigned int count = 0u;
    const char *at = s_errors;
    for (;;)
    {
        at = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at, .cap = CHECK_TEXT, .byte = '\n');
        if (at == EMBED_NULL)
        {
            return count;
        }
        at += 1;
        count += 1u;
    }
}

// An atlas with a page that is not there, and with a frame of an index and a region past their page. Then two atlases,
// where one does not read
static void refusals_checked(void)
{
    folder_made("refusals");
    page_made("refusals", "b.png", 0xffff0000u);
    file_made("refusals", "hero.atlas",
              "a.png\nsize: 4, 1\nfar\nindex: 0\nbounds: 0, 0, 1, 1\nfarther\nbounds: 1, 0, 1, 1\n\n"
              "b.png\nsize: 4, 1\nwalk\nindex: 0\nbounds: 9, 0, 1, 1\npast\nbounds: 9, 0, 1, 1\n"
              "arm\nbounds: 0, 0, 2, 1\n");
    cli_check((json_cut("refusals", "hero.json", s_json) == REDDO2D_NAME_UNKNOWN) &&
                  text_ends(s_refused, "refusals/a.png") && (s_line == 0u),
              "the answer of a cut is its first refusal");
    cli_check(refusal_once("refusals", "a.png", ": ") && refusal_once("refusals", "hero.atlas", ":11: ") &&
                  refusal_once("refusals", "hero.atlas", ":14: ") && (refusals_counted() == 3u),
              "a page that is not there gives one line, and so does each region that does not fit");
    cli_check((image_color("refusals", "images/arm.png") == 0xffff0000u) && (s_written == 1u) && (s_kept == 0u),
              "a page that is not there does not stop the next page");
    folder_made("unread");
    page_made("unread", "b.png", 0xffff0000u);
    file_made("unread", "a.atlas", "a.png\nsize: 4\n");
    file_made("unread", "b.atlas", "b.png\nsize: 4, 1\npma: true\narm\nbounds: 0, 0, 2, 1\n");
    cli_check((json_cut("unread", "hero.json", s_json) == REDDO2D_WORD_COUNT) &&
                  refusal_once("unread", "a.atlas", ":2: ") && (refusals_counted() == 1u) && (s_written == 1u),
              "an atlas that does not read gives one line");
}

// Three cuts of one atlas with a record, whose page changes before each. A person changes an image before the third
// one. The atlas gives the file of `run_0` two times, and the region with no index is the first
static void record_checked(void)
{
    folder_made("again");
    page_made("again", "a.png", 0xffff0000u);
    page_made("again", "b.png", 0xff00ff00u);
    file_made("again", "hero.atlas",
              "a.png\nsize: 4, 1\nrun\nindex: 0\nbounds: 0, 0, 1, 1\n\n"
              "b.png\nsize: 4, 1\nrun_0\nbounds: 0, 0, 1, 1\narm\nbounds: 0, 0, 1, 1\n");
    record_begun("again", "hero");
    cli_check((json_cut("again", "hero.json", s_json) == REDDO2D_READ) && (s_written == 3u) && (s_kept == 0u) &&
                  (image_color("again", "images/run-0.png") == 0xff00ff00u) &&
                  (image_color("again", "images/run.png") == 0xffff0000u),
              "a cut with a record puts each file once");
    record_ended("again", "hero.import");
    page_made("again", "b.png", 0xff0000ffu);
    record_begun("again", "hero");
    cli_check((json_cut("again", "hero.json", s_json) == REDDO2D_READ) && (s_written == 3u) && (s_kept == 0u) &&
                  (image_color("again", "images/arm.png") == 0xff0000ffu) &&
                  (image_color("again", "images/run-0.png") == 0xff0000ffu),
              "an image that no person changed gets the pixels of the new page");
    record_ended("again", "hero.import");
    page_made("again", "images/arm.png", 0xff112233u);
    page_made("again", "b.png", 0xffffffffu);
    record_begun("again", "hero");
    cli_check((json_cut("again", "hero.json", s_json) == REDDO2D_READ) && (s_written == 2u) && (s_kept == 1u) &&
                  (image_color("again", "images/arm.png") == 0xff112233u) &&
                  (image_color("again", "images/arm.new.png") == 0xffffffffu),
              "an image that a person changed stays, and the new one goes beside it");
    record_ended("again", "hero.import");
    cli_check((json_cut("again", "hero.json", s_json) == REDDO2D_READ) && (s_written == 0u) && (s_kept == 3u),
              "with no record, each file that is there stays");
    folder_made("own");
    page_made("own", "a.png", 0xffff0000u);
    file_made("own", "hero.atlas", "a.png\nsize: 4, 1\narm\nbounds: 0, 0, 2, 1\nleg\nbounds: 2, 0, 1, 1\n");
    folder_made("own/images");
    page_made("own", "images/arm.png", 0xff112233u);
    for (unsigned int turn = 0u; turn < 2u; turn += 1u)
    {
        record_begun("own", "hero");
        cli_check((json_cut("own", "hero.json", s_json) == REDDO2D_READ) &&
                      (image_color("own", "images/arm.png") == 0xff112233u) &&
                      (image_color("own", "images/arm.new.png") == 0u) &&
                      (image_color("own", "images/leg.png") == 0xffff0000u) && (s_written == 1u) && (s_kept == 1u),
                  "an image that no import wrote stays, and nothing goes beside it");
        record_ended("own", "hero.import");
    }
    folder_made("out");
    folder_made("out/export");
    page_made("out/export", "a.png", 0xffff0000u);
    file_made("out/export", "hero.atlas", "a.png\nsize: 4, 1\narm\nbounds: 0, 0, 2, 1\nleg\nbounds: 2, 0, 1, 1\n");
    folder_made("out/images");
    page_made("out", "images/arm.png", 0xff112233u);
    record_begun("out/export", "hero");
    cli_check(
        (json_cut("out/export", "hero.json",
                  "{\"skeleton\":{\"spine\":\"4.2.11\",\"images\":\"../images/\"}," CHECK_BODY) == REDDO2D_READ) &&
            (image_color("out", "images/arm.png") == 0xff112233u) &&
            (image_color("out", "images/leg.png") == 0xffff0000u) && (s_written == 1u) && (s_kept == 1u) &&
            same(s_notes, "0: the images are outside the folder of the export, and each file that is there "
                          "stays: ../images/\n"),
        "a folder of images outside that of the export cuts with no record, and a note names it");
    record_ended("out/export", "hero.import");
}

// A cut with a record, whose `images` begins with a slash. The art of the skeleton reads that folder from the folder of
// the JSON (art.h)
static void slash_checked(void)
{
    folder_made("slash");
    page_made("slash", "a.png", 0xffff0000u);
    file_made("slash", "hero.atlas", "a.png\nsize: 4, 1\narm\nbounds: 0, 0, 2, 1\nleg\nbounds: 2, 0, 1, 1\n");
    record_begun("slash", "hero");
    cli_check((json_cut("slash", "hero.json",
                        "{\"skeleton\":{\"spine\":\"4.2.11\",\"images\":\"/art/\"}," CHECK_BODY) == REDDO2D_READ) &&
                  (image_color("slash", "art/arm.png") == 0xffff0000u) && (s_written == 2u) && (s_errors[0] == '\0'),
              "a folder of images with a slash before it lies in the folder of the export");
    record_ended("slash", "hero.import");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("spine_cut_tree", s_root);
    atlases_checked();
    missing_checked();
    damaged_checked();
    frames_checked();
    values_checked();
    images_checked();
    refusals_checked();
    record_checked();
    slash_checked();
    return cli_on_check();
}
