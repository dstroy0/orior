// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_settings_test.c: the check of the settings of an export. A file in the members of Spine reads into the
// settings, and a write of the settings reads back the same. A refusal gives its line
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/platform/platform_pool.h"
#include "../../../../../../includes/reddo/reddo2d/export_settings.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_TEXT (1ULL << 16u)

static Reddo2dExportSettings s_settings;
static Reddo2dExportSettings s_again;
static unsigned int s_line;

// the members of an export of frames as PNG files, with the packer
static const char s_png[] =
    "{\n\"class\": \"export-png\",\n\"exportType\": \"animation\",\n\"skeletonType\": \"single\",\n"
    "\"skeleton\": \"spineboy-pro\",\n\"animationType\": \"single\",\n\"animation\": \"run\",\n\"skin\": null,\n"
    "\"renderImages\": true,\n\"scale\": 50,\n\"background\": null,\n\"fps\": 15,\n\"cropWidth\": 0,\n"
    "\"rangeStart\": -1,\n\"packAtlas\": {\n\t\"stripWhitespaceX\": false,\n\t\"maxWidth\": 1024,\n"
    "\t\"scale\": [ 1, 0.5 ],\n\t\"scaleSuffix\": [ \"\", \"-half\" ],\n\t\"scaleResampling\": [ \"bicubic\" ],\n"
    "\t\"filterMin\": \"MipMapLinearLinear\",\n\t\"webp\": null\n},\n\"compression\": 9,\n\"bruteForce\": true,\n"
    "\"output\": \"out/run-\",\n\"open\": false\n}\n";

// the settings of `text` read into `settings`
static unsigned int settings_read(const char *text, Reddo2dExportSettings *settings)
{
    // a text of the check is a few hundred bytes
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = (embed_word)CHECK_TEXT);
    return EMBED_CALL(reddo2d_export_settings.read, Reddo2dExportSettingsCfg, .text = text, .length = length,
                      .settings = settings, .owner = g_view_owner, .line_out = &s_line);
}

// 1 where the terminated texts `one` and `other` are the same
static int same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_CHAIN_BYTES) ? 1 : 0;
}

static void read_checked(void)
{
    cli_check(settings_read(s_png, &s_settings) == REDDO2D_READ, "a settings file of Spine reads");
    cli_check((s_settings.format == REDDO2D_FORMAT_PNG) && (s_settings.animation_type == REDDO2D_EXPORT_SINGLE) &&
                  same(s_settings.animation, "run") && same(s_settings.skeleton, "spineboy-pro"),
              "the format, the skeleton and the animation come from the file");
    cli_check((s_settings.scale == 50.0) && (s_settings.fps == 15.0) && (s_settings.has_background == 0u) &&
                  same(s_settings.output, "out/run-"),
              "the numbers and the output come from the file");
    cli_check(EMBED_CALL(reddo2d_export_settings.several, Reddo2dExportSettingsCfg, .settings_read = &s_settings) == 1,
              "the frames of a PNG export are more than one file");
    cli_check((s_settings.smoothing == 8.0) && (s_settings.images == 1u) && (s_settings.range[1] == -1.0),
              "a member that the file leaves out has its default");
    const Reddo2dPackSettings *const packer = &s_settings.packer;
    cli_check((s_settings.pack == 1u) && (packer->strip_x == 0u) && (packer->strip_y == 1u) &&
                  (packer->most[0] == 1024.0) && (packer->most[1] == 2048.0),
              "the settings of the packer come from their object");
    cli_check((packer->scales_count == 2u) && (packer->scales[1] == 0.5) && same(packer->suffixes[1], "-half") &&
                  (packer->resamplings_count == 1u) && (packer->resamplings[0] == 3u) && (packer->filters[0] == 6u),
              "the lists and the words of the packer read");
}

// the settings `s_settings` written, and the text of them read into `s_again`
static int again(void)
{
    PlatformText text;
    platform_text_begun(&text, CHECK_TEXT, platform_owner_place(g_view_owner), PLATFORM_TIER_MOVABLE);
    int whole = EMBED_CALL(reddo2d_export_settings.written, Reddo2dExportSettingsCfg, .settings_read = &s_settings,
                           .text_out = &text) == REDDO2D_READ;
    const char *const bytes = platform_text_bytes(&text);
    whole = whole && (bytes != EMBED_NULL) && (settings_read(bytes, &s_again) == REDDO2D_READ);
    platform_text_ended(&text);
    return whole;
}

static void version_checked(void)
{
    static const char s_old[] = "{\"class\":\"export-json\",\"version\":\"3.8.99\",\"warnings\":false}";
    static const char s_late[] = "{\"class\":\"export-json\",\"version\":\"4.9.01\"}";
    static const char s_before[] = "{\"class\":\"export-json\",\"version\":\"2.1.27\"}";
    cli_check((settings_read(s_old, &s_settings) == REDDO2D_READ) && (s_settings.version == 4u) &&
                  (s_settings.warnings == 0u) && (again() != 0) && (s_again.version == 4u),
              "a version reads by its first two numbers, and is written back");
    cli_check((settings_read(s_late, &s_settings) == REDDO2D_READ) && (s_settings.version == 0u),
              "a version after the newest one is the newest one");
    cli_check(settings_read(s_before, &s_settings) == REDDO2D_UNKNOWN, "a version before 3.5 is a refusal");
    static const char s_paths[] = "{\"class\":\"export-gif\",\"output\":\"out/a.gif\",\"input\":\"in/a.skeleton\"}";
    cli_check((settings_read(s_paths, &s_settings) == REDDO2D_READ) && again() &&
                  same(s_again.input, "in/a.skeleton") && same(s_again.output, "out/a.gif") &&
                  !EMBED_CALL(reddo2d_export_settings.several, Reddo2dExportSettingsCfg, .settings_read = &s_settings),
              "the input reads and is written back, and a GIF is one file");
}

static void written_checked(void)
{
    cli_check(again() && (s_again.scale == 50.0) && same(s_again.output, "out/run-") && (s_again.pack == 1u) &&
                  (s_again.packer.scales[1] == 0.5) && same(s_again.packer.suffixes[1], "-half") &&
                  (s_again.packer.filters[0] == 6u),
              "a write of the settings reads back the same");
    int whole = 1;
    for (unsigned int format = 0u; format < REDDO2D_FORMATS; format += 1u)
    {
        EMBED_CALL(reddo2d_export_settings.begun, Reddo2dExportSettingsCfg, .format = format, .settings = &s_settings);
        s_settings.has_background = 1u;
        s_settings.background = 0x80ff4020u;
        const int render = format > REDDO2D_FORMAT_BINARY;
        whole = whole && again() && (s_again.format == format) && (s_again.encoding == s_settings.encoding) &&
                (s_again.fps == s_settings.fps) && (s_again.nonessential == s_settings.nonessential) &&
                (!render || (s_again.background == s_settings.background));
    }
    cli_check(whole, "the defaults of each format read back the same");
}

static void words_checked(void)
{
    cli_check((settings_read("{\"class\": \"binary\", \"extension\": \".skel\", \"nonessential\": \"true\"}",
                             &s_settings) == REDDO2D_READ) &&
                  (s_settings.format == REDDO2D_FORMAT_BINARY) && (s_settings.nonessential == 1u),
              "a class with no `export-` and a truth in quotes read");
    cli_check((settings_read("{\"class\": \"export-mov\", \"background\": {\"r\": 1, \"g\": 0.5, \"a\": 1}}",
                             &s_settings) == REDDO2D_READ) &&
                  (s_settings.has_background == 1u) && (s_settings.background == 0xffff8000u),
              "a color as an object of channels reads");
    cli_check(
        (settings_read("{\n\"class\": \"export-png\",\n\"skinType\": \"other\"\n}", &s_settings) == REDDO2D_UNKNOWN) &&
            (s_line == 3u),
        "a word that Spine does not have refuses at its line");
    cli_check((settings_read("{\n\"class\": \"export-png\",\n\n\"fps\": \"fast\"\n}", &s_settings) == REDDO2D_NUMBER) &&
                  (s_line == 4u),
              "a value that is not a number refuses at its line");
    cli_check(settings_read("{\"fps\": 30}", &s_settings) == REDDO2D_NO_HEAD, "a file with no class refuses");
    cli_check(settings_read("[ 1 ]", &s_settings) == REDDO2D_MARKUP, "a file that is no object refuses");
    cli_check((settings_read("{ // data\nclass: export-json\nextension: .js\nwarnings: false,\n}", &s_settings) ==
               REDDO2D_READ) &&
                  (s_settings.format == REDDO2D_FORMAT_JSON) && (s_settings.warnings == 0u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_settings.extension, .other = ".js", .cap = 8u),
              "a file with no quotes and with a comment reads");
}

// the settings of the packer written as a `pack.json`, and read back over the defaults
static void packer_checked(void)
{
    static Reddo2dExportSettings s_read;
    EMBED_CALL(reddo2d_export_settings.begun, Reddo2dExportSettingsCfg, .settings = &s_settings);
    s_read = s_settings;
    s_settings.packer.alpha_threshold = 9.0;
    s_settings.packer.current_project = 0u;
    s_settings.packer.flatten_paths = 1u;
    PlatformText text;
    platform_text_begun(&text, 65536u, platform_owner_place(g_view_owner), PLATFORM_TIER_MOVABLE);
    const unsigned int written = EMBED_CALL(reddo2d_export_settings.packer_written, Reddo2dExportSettingsCfg,
                                            .packer = &s_settings.packer, .text_out = &text);
    // the file is a few hundred bytes, far inside an unsigned int
    const unsigned int read =
        EMBED_CALL(reddo2d_export_settings.packer_read, Reddo2dExportSettingsCfg, .text = platform_text_bytes(&text),
                   .length = (unsigned int)platform_text_size(&text), .packer = &s_read.packer, .owner = g_view_owner,
                   .line_out = &s_line);
    platform_text_ended(&text);
    cli_check((written == REDDO2D_READ) && (read == REDDO2D_READ) && (s_read.packer.alpha_threshold == 9.0) &&
                  (s_read.packer.current_project == 0u) && (s_read.packer.flatten_paths == 1u) &&
                  (s_read.packer.strip_x == s_settings.packer.strip_x),
              "the settings of the packer write as a pack.json that reads back");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    read_checked();
    written_checked();
    version_checked();
    words_checked();
    packer_checked();
    return cli_on_check();
}
