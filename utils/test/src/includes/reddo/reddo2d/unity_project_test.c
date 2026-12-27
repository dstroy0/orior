// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// unity_project_test.c: the check of the assets of a project of Unity. The check writes a small project and finds its
// top from a file in it. Each `.meta` gives its asset by its guid. Two assets with one guid, a `.meta` with no guid,
// and a folder that is no project go to the caller.
//
// The project under build/unity_samples gives a sprite by its guid too. A project that is not there has no check
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/unity_project.h"
#include "../../../ui/cli/cli_check.h"

// the guids of the check
#define CHECK_BALL "eff080ca3ace8a04d895f3147e146c55"
#define CHECK_SCRIPT "0123456789ABCDEF0123456789abcdef"
#define CHECK_OTHER "ffffffffffffffffffffffffffffffff"
#define CHECK_META(guid_) "fileFormatVersion: 2\nguid: " guid_ "\nNativeFormatImporter:\n  userData: \n"

static char s_folder[PATH_MAX_LEN];
static UnityProject s_project;

// the last path that the project gave to the check with its reason and its other path, and the count of them
static unsigned int s_noted;
static unsigned int s_reason;
static char s_path[REDDO2D_ART_PATH];
static char s_other[REDDO2D_ART_PATH];

// whether two terminated texts are one
static int same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_ART_PATH);
}

// the whole path of `name` in the folder of the check, whose bytes last to the next call
static const char *path_of(const char *name)
{
    static char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, s_folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    return path;
}

// the terminated `text` written into the file `name` of the folder of the check
static int wrote(const char *name, const char *text)
{
    return platform_file_written(path_of(name), text,
                                 EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PATH_MAX_LEN));
}

// The call of the project. A `context` is the count of the `.meta` files that this call writes into a folder that the
// walk has yet to list, and it is then 0
static void noted(void *context, unsigned int reason, const char *path, const char *other)
{
    unsigned int *const late = (unsigned int *)context;
    if ((late != EMBED_NULL) && (*late != 0u))
    {
        *late = (wrote("game/Packages/own/late.png.meta", CHECK_META("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa")) &&
                 wrote("game/Packages/own/later.png.meta", CHECK_META("bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb")))
                    ? 0u
                    : *late;
    }
    s_noted += 1u;
    s_reason = reason;
    VerbaLinea line = mmgr_line_over(s_path, EMBED_SIZEOF(s_path));
    mmgr_line_put(&line, path);
    (void)mmgr_line_finish(&line);
    line = mmgr_line_over(s_other, EMBED_SIZEOF(s_other));
    mmgr_line_put(&line, (other != EMBED_NULL) ? other : "");
    (void)mmgr_line_finish(&line);
}

// the folder `name` made in the folder of the check
static int folder_made(const char *name)
{
    return platform_folders_made(path_of(name), 0755u);
}

// the project of the whole path `path` read
static unsigned int begun(const char *path)
{
    s_noted = 0u;
    return EMBED_CALL(unity_project.begun, UnityProjectCfg, .project = &s_project, .path = path, .owner = g_view_owner,
                      .noted = noted);
}

static void ended(void)
{
    EMBED_CALL(unity_project.ended, UnityProjectCfg, .project = &s_project, .owner = g_view_owner);
}

// the 32 hex digits `text` as a guid, whose bytes last to the next call
static const unsigned char *guid_of(const char *text)
{
    static unsigned char guid[UNITY_GUID_BYTES];
    (void)EMBED_CALL(unity_project.guid_read, UnityProjectCfg, .text = text, .length = UNITY_GUID_DIGITS,
                     .guid_out = guid);
    return guid;
}

// whether the asset with the guid `guid` is at the path `path`, and at none where `path` is EMBED_NULL
static int asset_is(const char *guid, const char *path)
{
    const char *const found =
        EMBED_CALL(unity_project.found, UnityProjectCfg, .project_read = &s_project, .guid = guid_of(guid));
    return (path == EMBED_NULL) ? (found == EMBED_NULL) : ((found != EMBED_NULL) && same(found, path));
}

static void guids_checked(void)
{
    unsigned char guid[UNITY_GUID_BYTES] = {0};
    cli_check(
        EMBED_CALL(unity_project.guid_read, UnityProjectCfg, .text = CHECK_SCRIPT, .length = 32u, .guid_out = guid) &&
            (guid[0] == 0x01u) && (guid[7] == 0xefu) && (guid[15] == 0xefu),
        "32 hex digits are the 16 bytes of a guid");
    cli_check(
        !EMBED_CALL(unity_project.guid_read, UnityProjectCfg, .text = CHECK_SCRIPT, .length = 31u, .guid_out = guid) &&
            !EMBED_CALL(unity_project.guid_read, UnityProjectCfg, .text = "0123456789abcdeg0123456789abcdef",
                        .length = 32u, .guid_out = guid),
        "31 digits and a letter past f are no guid");
    cli_check(
        EMBED_CALL(unity_project.inside, UnityProjectCfg, .guid = guid_of("0000000000000000f000000000000000")) &&
            EMBED_CALL(unity_project.inside, UnityProjectCfg, .guid = guid_of("0000000000000000e000000000000000")) &&
            !EMBED_CALL(unity_project.inside, UnityProjectCfg, .guid = guid_of("0000000000000000d000000000000000")) &&
            !EMBED_CALL(unity_project.inside, UnityProjectCfg, .guid = guid_of("0000000000000001f000000000000000")) &&
            !EMBED_CALL(unity_project.inside, UnityProjectCfg, .guid = guid_of("0000000000000000f000000000000001")),
        "the two guids of the assets inside Unity have a call of their own");
}

static void project_checked(void)
{
    cli_check(
        folder_made("game/Assets/x/deep") && folder_made("game/ProjectSettings") &&
            wrote("game/Assets/a.png.meta", CHECK_META(CHECK_BALL)) &&
            wrote("game/Assets/x/b.cs.meta", "fileFormatVersion: 2\r\nguid: " CHECK_SCRIPT "\r\nMonoImporter:\r\n") &&
            wrote("game/Assets/x/b.cs", "class b {}\n") && wrote("game/Assets/x/.meta", "") &&
            wrote("game/ProjectSettings/c.asset.meta", CHECK_META(CHECK_OTHER)),
        "a project is there to read");
    cli_check((begun(path_of("game/Assets/x/deep/Level.unity")) == REDDO2D_READ) &&
                  same(s_project.top, path_of("game")) && (s_noted == 0u),
              "the top of a project is the nearest folder with its two folders");
    cli_check((s_project.count == 2u) && asset_is(CHECK_BALL, "Assets/a.png") &&
                  asset_is(CHECK_SCRIPT, "Assets/x/b.cs") && asset_is(CHECK_OTHER, EMBED_NULL),
              "each asset has its path by its guid, and a guid of no asset gives none");
    ended();
    cli_check((begun(path_of("game")) == REDDO2D_READ) && same(s_project.top, path_of("game")) &&
                  (s_project.count == 2u) && (s_noted == 0u),
              "the folder of a project is its own top");
    ended();
    cli_check(folder_made("game/Packages/own") && wrote("game/Packages/own/p.png.meta", CHECK_META(CHECK_OTHER)) &&
                  (begun(path_of("game/Assets/")) == REDDO2D_READ) && same(s_project.top, path_of("game")) &&
                  (s_project.count == 3u) && asset_is(CHECK_OTHER, "Packages/own/p.png"),
              "the packages in the folder of the project have their assets too");
    ended();
}

static void noted_checked(void)
{
    cli_check(wrote("game/Assets/x/a2.png.meta", CHECK_META(CHECK_BALL)) && (begun(path_of("game")) == REDDO2D_READ) &&
                  (s_project.count == 3u) && asset_is(CHECK_BALL, "Assets/a.png") && (s_noted == 1u) &&
                  (s_reason == REDDO2D_TWICE) && same(s_path, "Assets/a.png") && same(s_other, "Assets/x/a2.png"),
              "the first by its path of two assets with one guid stays, and the caller gets both");
    ended();
    cli_check(platform_file_removed(path_of("game/Assets/x/a2.png.meta")) &&
                  wrote("game/Assets/bad.png.meta", "fileFormatVersion: 2\nguid: 12\n") &&
                  (begun(path_of("game")) == REDDO2D_READ) && (s_project.count == 3u) && (s_noted == 1u) &&
                  (s_reason == REDDO2D_MARKUP) && same(s_path, "Assets/bad.png.meta"),
              "a `.meta` with no guid stays out, and the caller gets its path");
    ended();
    cli_check(wrote("game/Assets/bad.png.meta", "") && (begun(path_of("game")) == REDDO2D_READ) &&
                  (s_project.count == 3u) && (s_reason == REDDO2D_MARKUP),
              "a `.meta` of no bytes has no guid");
    ended();
    unsigned int late = 2u;
    s_noted = 0u;
    cli_check((EMBED_CALL(unity_project.begun, UnityProjectCfg, .project = &s_project, .path = path_of("game"),
                          .owner = g_view_owner, .noted = noted, .context = &late) == REDDO2D_READ) &&
                  (late == 0u) && (s_project.count == 3u) && (s_noted == 3u) && (s_reason == REDDO2D_TABLE_FULL),
              "two `.meta` files that come between the walks pass no room, and the caller gets what stays out");
    ended();
    cli_check(folder_made("loose") && (begun(path_of("loose/Level.unity")) == REDDO2D_READ) &&
                  same(s_project.top, path_of("loose")) && (s_project.count == 0u) && (s_noted == 1u) &&
                  (s_reason == REDDO2D_NAME_UNKNOWN) && same(s_path, path_of("loose")) &&
                  asset_is(CHECK_BALL, EMBED_NULL),
              "a file in no project has its own folder as the top, and the caller gets that");
    ended();
    static char path[REDDO2D_ART_PATH + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = path, .val = 'a', .bytes = REDDO2D_ART_PATH);
    cli_check(begun(path) == REDDO2D_TEXT_LONG, "a path past its bound is a refusal");
    ended();
    cli_check((begun("Level.unity") == REDDO2D_READ) && same(s_project.top, ".") && (s_noted >= 1u),
              "a name with no folder is in the folder of the program");
    ended();
    cli_check((begun("/Level.unity") == REDDO2D_READ) && same(s_project.top, "/") && (s_noted == 1u),
              "a file at the top of a disk reads the assets of that folder alone");
    ended();
}

// A folder with no project over it gives the assets in it and below it
static void loose_checked(void)
{
    cli_check(folder_made("loose/deep") && wrote("loose/a.png.meta", CHECK_META(CHECK_BALL)) &&
                  wrote("loose/deep/b.png.meta", CHECK_META(CHECK_OTHER)) &&
                  (begun(path_of("loose/Level.unity")) == REDDO2D_READ) && same(s_project.top, path_of("loose")) &&
                  (s_project.count == 2u) && (s_noted == 1u) && asset_is(CHECK_BALL, "a.png") &&
                  asset_is(CHECK_OTHER, "deep/b.png"),
              "a file in no project has the assets of its folder and below it");
    ended();
    int made = 1;
    for (unsigned int at = 0u; at <= UNITY_PROJECT_LOOSE; at += 1u)
    {
        char name[64];
        VerbaLinea line = mmgr_line_over(name, EMBED_SIZEOF(name));
        mmgr_line_put(&line, "loose/deep/");
        mmgr_line_decimal(&line, at, 1u);
        (void)mmgr_line_finish(&line);
        made = made && folder_made(name);
    }
    cli_check(made && (begun(path_of("loose/Level.unity")) == REDDO2D_READ) && (s_project.count == 2u) &&
                  (s_noted == 2u) && (s_reason == REDDO2D_TABLE_FULL),
              "the walk of a folder in no project stops at its bound, and the caller gets that");
    ended();
}

// the names that Unity hides, and the packages that Unity puts into the folder of its own work
static void hidden_checked(void)
{
    cli_check(folder_made("hidden/Assets/.git") && folder_made("hidden/Assets/old~") &&
                  folder_made("hidden/Assets/CVS") && folder_made("hidden/ProjectSettings") &&
                  folder_made("hidden/Packages/own") && folder_made("hidden/Library/PackageCache/own@1") &&
                  folder_made("hidden/Library/other") &&
                  wrote("hidden/Assets/.git/a.png.meta", CHECK_META("00000000000000000000000000000001")) &&
                  wrote("hidden/Assets/old~/a.png.meta", CHECK_META("00000000000000000000000000000002")) &&
                  wrote("hidden/Assets/CVS/a.png.meta", CHECK_META("00000000000000000000000000000003")) &&
                  wrote("hidden/Assets/.a.png.meta", CHECK_META("00000000000000000000000000000004")) &&
                  wrote("hidden/Assets/a.png~.meta", CHECK_META("00000000000000000000000000000005")) &&
                  wrote("hidden/Assets/a.tmp.meta", CHECK_META("00000000000000000000000000000006")) &&
                  wrote("hidden/Library/other/a.png.meta", CHECK_META("00000000000000000000000000000007")) &&
                  wrote("hidden/Assets/a.png.meta", CHECK_META("00000000000000000000000000000008")) &&
                  (begun(path_of("hidden")) == REDDO2D_READ) && (s_project.count == 1u) && (s_noted == 0u) &&
                  asset_is("00000000000000000000000000000008", "Assets/a.png"),
              "the walk passes over each name that Unity hides");
    ended();
    cli_check(wrote("hidden/Library/PackageCache/own@1/p.png.meta", CHECK_META(CHECK_OTHER)) &&
                  wrote("hidden/Library/PackageCache/own@1/q.png.meta", CHECK_META(CHECK_BALL)) &&
                  wrote("hidden/Packages/own/p.png.meta", CHECK_META(CHECK_OTHER)) &&
                  (begun(path_of("hidden")) == REDDO2D_READ) && (s_project.count == 3u) && (s_noted == 1u) &&
                  (s_reason == REDDO2D_TWICE) && asset_is(CHECK_OTHER, "Packages/own/p.png") &&
                  asset_is(CHECK_BALL, "Library/PackageCache/own@1/q.png"),
              "a package that Unity put on the disk goes after the package in the project");
    ended();
}

// Forty folders, one in another, and a folder of 300 assets
static void many_checked(void)
{
    char name[REDDO2D_ART_PATH];
    VerbaLinea line = mmgr_line_over(name, EMBED_SIZEOF(name));
    mmgr_line_put(&line, "many/Assets");
    for (unsigned int at = 0u; at < 40u; at += 1u)
    {
        mmgr_line_put(&line, "/f");
    }
    (void)mmgr_line_finish(&line);
    int made = folder_made(name) && folder_made("many/ProjectSettings");
    for (unsigned int at = 0u; at < 300u; at += 1u)
    {
        char text[128];
        VerbaLinea guid = mmgr_line_over(text, EMBED_SIZEOF(text));
        mmgr_line_put(&guid, "fileFormatVersion: 2\nguid: ");
        mmgr_line_hex(&guid, (at * 7919u) & 0xffffu, 32u);
        mmgr_line_ch(&guid, '\n');
        (void)mmgr_line_finish(&guid);
        char path[REDDO2D_ART_PATH];
        VerbaLinea file = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&file, name);
        mmgr_line_ch(&file, '/');
        mmgr_line_decimal(&file, at, 1u);
        mmgr_line_put(&file, ".png.meta");
        (void)mmgr_line_finish(&file);
        made = made && wrote(path, text);
    }
    cli_check(made && (begun(path_of("many")) == REDDO2D_READ) && (s_project.count == 300u) && (s_noted == 0u),
              "a folder 40 deep gives its 300 assets");
    unsigned int found = 0u;
    for (unsigned int at = 0u; at < 300u; at += 1u)
    {
        char guid[UNITY_GUID_DIGITS + 1u];
        VerbaLinea digits = mmgr_line_over(guid, EMBED_SIZEOF(guid));
        mmgr_line_hex(&digits, (at * 7919u) & 0xffffu, 32u);
        (void)mmgr_line_finish(&digits);
        char path[REDDO2D_ART_PATH];
        VerbaLinea file = mmgr_line_over(path, EMBED_SIZEOF(path));
        // the path from the top of the project, after `many/`
        mmgr_line_put(&file, name + 5u);
        mmgr_line_ch(&file, '/');
        mmgr_line_decimal(&file, at, 1u);
        mmgr_line_put(&file, ".png");
        (void)mmgr_line_finish(&file);
        found += asset_is(guid, path) ? 1u : 0u;
    }
    cli_check(found == 300u, "each of 300 assets has its path");
    ended();
}

static void samples_checked(void)
{
    if (platform_folder_is("../unity_samples/unity_2d_techdemos"))
    {
        cli_check((begun("../unity_samples/unity_2d_techdemos/Assets/Tilemap/Brick/Brick.unity") == REDDO2D_READ) &&
                      same(s_project.top, "../unity_samples/unity_2d_techdemos") && (s_project.count == 531u) &&
                      (s_noted == 0u) && asset_is(CHECK_BALL, "Assets/Tilemap/Brick/Sprites/Ball.png"),
                  "a project of Unity gives its 531 assets, and a sprite of a scene by its guid");
        ended();
    }
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("unity_project", s_folder);
    const embed_word before = mmgr_owner_in_use(g_view_owner);
    guids_checked();
    project_checked();
    noted_checked();
    loose_checked();
    hidden_checked();
    many_checked();
    samples_checked();
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of a project goes back");
    return cli_on_check();
}
