// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// psd_layers_test.c: the check of the tags of a PSD file. Each file is a list of names from the top down, as Photoshop
// shows its layers. A name after `>` begins a group, and `<` ends it. `-` hides a layer, and `^` is a layer that the
// one under it clips
#include "../../../../../../includes/formats/psd/psd.h"
#include "../../../../../../includes/reddo/reddo2d/psd_layers.h"
#include "../../../ui/cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_RECORDS 32u
#define CHECK_IMAGES 16u
#define CHECK_BONES 8u

static PsdReadLayer s_layers[CHECK_RECORDS];
static Reddo2dPsdRecord s_records[CHECK_RECORDS];
static Reddo2dPsdImage s_images[CHECK_IMAGES];
static Reddo2dPsdBone s_bones[CHECK_BONES];
static Reddo2dPsdSet s_set = {.images = s_images, .bones = s_bones};
static unsigned int s_count;
static unsigned int s_refused;

// the file of the `count` names at `names` read. The answer of the read
static unsigned int file_read(const char *const *names, unsigned int count, unsigned int hidden)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_layers, .val = 0, .bytes = EMBED_SIZEOF(s_layers));
    s_count = count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // the names go from the top down, and the records of a file from the foot up
        PsdReadLayer *const layer = &s_layers[count - 1u - at];
        const char mark = names[at][0];
        const int marked = (mark == '>') || (mark == '<') || (mark == '-') || (mark == '^');
        layer->kind = (mark == '>') ? PSD_READ_GROUP : ((mark == '<') ? PSD_READ_GROUP_END : PSD_READ_LAYER);
        layer->shown = (mark != '-') ? 1u : 0u;
        layer->clipped = (mark == '^') ? 1u : 0u;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = layer->name, .src = names[at] + (marked ? 1u : 0u),
                   .cap = EMBED_SIZEOF(layer->name));
    }
    return EMBED_CALL(reddo2d_psd_layers.read, Reddo2dPsdLayersCfg, .layers = s_layers, .count = count,
                      .hidden = hidden, .records = s_records, .set = &s_set, .images_most = CHECK_IMAGES,
                      .bones_most = CHECK_BONES, .record_out = &s_refused);
}
#define FILE_READ(...)                                                                                                 \
    file_read((const char *const[]){__VA_ARGS__},                                                                      \
              EMBED_SIZEOF(((const char *const[]){__VA_ARGS__})) / EMBED_SIZEOF(char *), 1u)

static int same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_CHAIN_BYTES);
}

// 1 where the image `at` has these names
static int image_is(unsigned int at, const char *slot, const char *skin, const char *placeholder, const char *path)
{
    const Reddo2dPsdImage *const image = &s_images[at];
    return (at < s_set.images_count) && same(image->slot, slot) && same(image->skin, skin) &&
           same(image->placeholder, placeholder) && same(image->path, path);
}

static void names_checked(void)
{
    cli_check((FILE_READ("head", "-arm", ">limbs", "leg", "<") == REDDO2D_READ) && (s_set.images_count == 2u) &&
                  image_is(0u, "leg", "", "leg", "leg") && image_is(1u, "head", "", "head", "head"),
              "a layer with no tag is a slot of its own, from the foot up, and a hidden one stays out");
    cli_check((file_read((const char *const[]){"head", "-arm"}, 2u, 0u) == REDDO2D_READ) && (s_set.images_count == 2u),
              "a hidden layer goes in where the import takes them");
    cli_check((FILE_READ("head [slot:face] left", " [slot] eye [2] ", "[slot : a b ]mouth") == REDDO2D_READ) &&
                  image_is(2u, "face", "", "head left", "head left") &&
                  image_is(1u, "eye [2]", "", "eye [2]", "eye [2]") && image_is(0u, "a b", "", "mouth", "mouth"),
              "a tag stands at any place of a name, and other brackets belong to the name");
    cli_check(
        (FILE_READ(">[slot:hand]", "open", "closed", "<", "[ignore] note", ">[ignore]", "x", "<") == REDDO2D_READ) &&
            (s_set.images_count == 2u) && image_is(0u, "hand", "", "closed", "closed") &&
            image_is(1u, "hand", "", "open", "open"),
        "the slot of a group takes its layers, and ignore leaves a layer and a group out");
}

static void folders_checked(void)
{
    cli_check((FILE_READ(">[skin:blue]", ">parts [folder]", "head [path:face]", "<", "<", ">[skin:red]", "head", "<") ==
               REDDO2D_READ) &&
                  image_is(1u, "head", "blue", "parts/head", "blue/parts/face") &&
                  image_is(0u, "head", "red", "head", "red/head"),
              "a skin is a folder of the path alone, and a folder is one of the placeholder too");
    cli_check(
        (FILE_READ(">[folder:a]", ">[skin:s] [folder:b]", "/head", "arm [path:/x/arm]", "<", "<") == REDDO2D_READ) &&
            image_is(1u, "head", "s", "head", "head") && image_is(0u, "arm", "s", "a/arm", "x/arm"),
        "a slash at the start takes no group, and the skin of a record goes before its folder");
    cli_check((FILE_READ(">[skin:outer]", ">[skin:inner]", "head", "<", "<") == REDDO2D_READ) &&
                  image_is(0u, "head", "inner", "head", "outer/inner/head"),
              "the nearest skin is the skin, and the others are folders");
}

static void patterns_checked(void)
{
    cli_check((FILE_READ(">g [name:front-*] [slot:*-slot] [path:img/*@2x]", "arm", "leg [!name]",
                         "foot [!slot] [!path]", "<") == REDDO2D_READ) &&
                  image_is(2u, "front-arm-slot", "", "front-arm", "img/arm@2x") &&
                  image_is(1u, "leg-slot", "", "leg", "img/leg@2x") &&
                  image_is(0u, "front-foot", "", "front-foot", "front-foot"),
              "a pattern goes on the names of a group, and a layer can keep it away");
    cli_check((FILE_READ(">[slots]", "arm", ">leg", "upper", "lower", "<", "foot [!slots]", "<") == REDDO2D_READ) &&
                  image_is(3u, "arm", "", "arm", "arm") && image_is(2u, "leg", "", "upper", "upper") &&
                  image_is(1u, "leg", "", "lower", "lower") && image_is(0u, "foot", "", "foot", "foot"),
              "slots gives a slot to each record of its own group alone");
}

static void bones_checked(void)
{
    cli_check((FILE_READ(">body [bone]", "chest", ">arm [bone:left-arm]", "hand", "sleeve", "<", "<", "hat [bone]",
                         "ground") == REDDO2D_READ) &&
                  (s_set.bones_count == 3u) && same(s_bones[0].name, "body") && same(s_bones[1].name, "left-arm") &&
                  same(s_bones[2].name, "hat") && (s_bones[0].parent == REDDO2D_NONE) && (s_bones[1].parent == 0u) &&
                  (s_images[0].bone == REDDO2D_NONE) && (s_images[1].bone == 2u) && (s_images[3].bone == 1u) &&
                  (s_images[4].bone == 0u),
              "a bone stands in the bone round it, and an image takes the nearest one");
    cli_check((s_bones[0].first == 4u) && (s_bones[1].first == 3u) && (s_bones[2].first == 1u),
              "a bone has its first image from the top down");
    cli_check((FILE_READ(">[bones] [bone:b-*]", "arm", ">leg", "foot", "<", "ear [!bones]", "<") == REDDO2D_READ) &&
                  (s_set.bones_count == 2u) && same(s_bones[0].name, "b-arm") && same(s_bones[1].name, "b-leg") &&
                  (s_images[0].bone == REDDO2D_NONE) && (s_images[1].bone == 1u) && (s_images[2].bone == 0u),
              "bones gives a bone to each record of its own group, with the pattern of that group");
}

static void values_checked(void)
{
    cli_check((FILE_READ(">[scale:0.5] [pad:3] [trim:canvas]", "a [rotate:-90]", "b [scale:2] [trim] [mesh]",
                         "c [trim:mask] [mesh:x/b]", "<", "d") == REDDO2D_READ) &&
                  (s_images[3].scale == 0.5f) && (s_images[3].rotate == -90.0f) && (s_images[3].pad == 3) &&
                  (s_images[3].trim == REDDO2D_PSD_TRIM_CANVAS) && (s_images[2].scale == 2.0f) &&
                  (s_images[2].trim == REDDO2D_PSD_TRIM_PIXELS) && (s_images[1].trim == REDDO2D_PSD_TRIM_MASK) &&
                  (s_images[0].pad == -1) && (s_images[0].scale == 1.0f) &&
                  (s_images[0].trim == REDDO2D_PSD_TRIM_IMPORT),
              "a layer takes the values of its groups, and its own go before them");
    cli_check((s_images[2].attachment == REDDO2D_PSD_MESHED) && (s_images[1].attachment == REDDO2D_PSD_LINKED) &&
                  (EMBED_CALL(reddo2d_psd_layers.mesh, Reddo2dPsdLayersCfg, .set_read = &s_set, .record = 1u) == 2u),
              "a mesh with a name is a linked mesh of the mesh whose name ends the same");
    cli_check((FILE_READ(">[folder:front]", "head [mesh]", "<", ">[folder:back]", "head [mesh]", "<",
                         "hat [mesh:front/head]") == REDDO2D_READ) &&
                  (EMBED_CALL(reddo2d_psd_layers.mesh, Reddo2dPsdLayersCfg, .set_read = &s_set, .record = 0u) == 2u),
              "the longest name that meets is the mesh");
}

static void swallowed_checked(void)
{
    cli_check((FILE_READ(">face [merge] [slot:f]", "eye", ">deep", "nose", "<", "<", "^shade [slot:s]", "head",
                         ">glow [overlay]", "x", "<", "cross [origin]") == REDDO2D_READ) &&
                  (s_set.images_count == 2u) && image_is(0u, "head", "", "head", "head") &&
                  image_is(1u, "f", "", "face", "face"),
              "a merge is one image, and a clip, an overlay and the origin are none");
    cli_check((s_set.origin == 0u) && (s_records[5].base == 4u) && (s_records[8].swallowed == 11u) &&
                  EMBED_CALL(reddo2d_psd_layers.inside, Reddo2dPsdLayersCfg, .records_read = s_records, .record = 8u,
                             .within = 11u) &&
                  !EMBED_CALL(reddo2d_psd_layers.inside, Reddo2dPsdLayersCfg, .records_read = s_records, .record = 4u,
                              .within = 11u),
              "each record has the one that draws it");
    s_layers[0].blend = PSD_NORMAL;
    cli_check((FILE_READ(">g", "a", "<", "b") == REDDO2D_READ) && (s_images[1].blend == PSD_NORMAL),
              "a layer with no blend is normal");
}

static void refusals_checked(void)
{
    cli_check((FILE_READ("a", "b", "a") == REDDO2D_TWICE) && (s_refused == 2u), "two images of one name are a refusal");
    cli_check((FILE_READ("[slot:x]") == REDDO2D_NAME_UNKNOWN) && (s_refused == 0u),
              "a layer with no name but its tags is a refusal");
    cli_check(FILE_READ("a [scale:big]") == REDDO2D_NUMBER, "a scale of a word is a refusal");
    cli_check(FILE_READ("a [scale:0]") == REDDO2D_NUMBER, "a scale of 0 is a refusal");
    cli_check(FILE_READ("a [scale:]b") == REDDO2D_NUMBER, "a scale with no value is a refusal");
    cli_check(FILE_READ("a [trim:edge]") == REDDO2D_UNKNOWN, "a trim of another word is a refusal");
    cli_check((FILE_READ("a \"b\": 1/2? [slot:x\"y]") == REDDO2D_READ) &&
                  image_is(0u, "xy", "", "a b: 1/2?", "a b 1/2"),
              "a special character goes out of a name, and more of them out of a path");
    cli_check((FILE_READ(">[name:arm-*]", "[slot:s]", "<") == REDDO2D_READ) && image_is(0u, "s", "", "arm-", "arm-"),
              "a pattern can give a layer its whole name");
    cli_check((FILE_READ("[", "a [", "b ]", "[]", "<", "<") == REDDO2D_READ) && (s_set.images_count == 4u),
              "brackets with no end are a part of the name, and an end of no group ends nothing");
    cli_check(FILE_READ(">a [bone]", "1", ">b [bone]", "2", ">c [bone]", "3", ">d [bone]", "4", ">e [bone]", "5",
                        ">f [bone]", "6", ">g [bone]", "7", ">h [bone]", "8", ">i [bone]", "9", "<", "<", "<", "<", "<",
                        "<", "<", "<", "<") == REDDO2D_TABLE_FULL,
              "more bones than the room are a refusal");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    names_checked();
    folders_checked();
    patterns_checked();
    bones_checked();
    values_checked();
    swallowed_checked();
    refusals_checked();
    return cli_on_check();
}
