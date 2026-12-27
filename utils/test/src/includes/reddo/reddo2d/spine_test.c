// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_test.c: the check of the import of Spine. Each skeleton of Spine of the samples under build/spine_samples
// imports, and its text reads back as a skeleton. The binary of each sample gives the records that its JSON gives. Its
// atlas then cuts into the folder of its art, and the pose bake of its sheet finds each image. A sample that is not
// there has no check. The text and the art of each go into build/reddo2d_test/spine_tree.
//
// A cut of an atlas of the check puts each region at its offsets in its frame. It turns back a region that its page
// turns. It takes the alpha out of the colors of a page with `pma`. It keeps a file that is there
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/png_art.h"
#include "../../../../../../includes/reddo/reddo2d/png_write.h"
#include "../../../../../../includes/reddo/reddo2d/sheet.h"
#include "../../../../../../includes/reddo/reddo2d/skeleton.h"
#include "../../../../../../includes/reddo/reddo2d/spine.h"
#include "../../../ui/cli/cli_check.h"

// the bytes of a file of the check at most
#define CHECK_FILE (4u << 20u)
static char s_file[CHECK_FILE];
static char s_root[PATH_MAX_LEN];
// the sheet of the bake of a sample, and the bytes of its pages
static Reddo2dSheet s_sheet;
static unsigned long long s_page_bytes;

// the bytes of the text of an import at most
#define CHECK_TEXT (64ULL << 20u)

// A sample of Spine: its folder under build/spine_samples, its JSON, its atlas and the page of the atlas, and the name
// of its skeleton
typedef struct
{
    const char *folder;
    const char *json;
    const char *atlas;
    const char *page;
    const char *name;
} CheckSample;

static const CheckSample s_samples[] = {
    {"3.5/spineboy", "spineboy.json", "spineboy.atlas", "spineboy.png", "spineboy35"},
    {"3.6/spineboy", "spineboy-pro.json", "spineboy.atlas", "spineboy.png", "spineboy36"},
    {"3.7/spineboy", "spineboy-pro.json", "spineboy.atlas", "spineboy.png", "spineboy37"},
    {"3.8/spineboy", "spineboy-pro.json", "spineboy.atlas", "spineboy.png", "spineboy38"},
    {"4.0/spineboy", "spineboy-pro.json", "spineboy.atlas", "spineboy.png", "spineboy40"},
    {"4.1/spineboy", "spineboy-pro.json", "spineboy.atlas", "spineboy.png", "spineboy41"},
    {"4.2/spineboy", "spineboy-pro.json", "spineboy.atlas", "spineboy.png", "spineboy42"},
    {"spineboy", "spineboy-pro.json", "spineboy.atlas", "spineboy.png", "spineboy"},
    {"raptor", "raptor-pro.json", "raptor.atlas", "raptor.png", "raptor"},
    {"owl", "owl-pro.json", "owl.atlas", "owl.png", "owl"},
    {"mix-and-match", "mix-and-match-pro.json", "mix-and-match.atlas", "mix-and-match.png", "mix-and-match"},
    {"stretchyman", "stretchyman-pro.json", "stretchyman.atlas", "stretchyman.png", "stretchyman"},
    {"4.3/spineboy", "spineboy-pro.json", "spineboy.atlas", "spineboy.png", "spineboy43"},
    {"4.3/alien", "alien-pro.json", "alien.atlas", "alien.png", "alien43"},
    {"4.3/cloud-pot", "cloud-pot.json", "cloud-pot.atlas", "cloud-pot.png", "cloud-pot43"},
    {"4.3/coin", "coin-pro.json", "coin.atlas", "coin.png", "coin43"},
    {"4.3/goblins", "goblins-pro.json", "goblins.atlas", "goblins.png", "goblins43"},
    {"4.3/mix-and-match", "mix-and-match-pro.json", "mix-and-match.atlas", "mix-and-match.png", "mix-and-match43"},
    {"4.3/owl", "owl-pro.json", "owl.atlas", "owl.png", "owl43"},
    {"4.3/raptor", "raptor-pro.json", "raptor.atlas", "raptor.png", "raptor43"},
    {"4.3/stretchyman", "stretchyman-pro.json", "stretchyman.atlas", "stretchyman.png", "stretchyman43"},
    {"4.3/diamond", "diamond-pro.json", "diamond.atlas", "diamond.png", "diamond43"},
    {"4.3/hero", "hero-pro.json", "hero.atlas", "hero.png", "hero43"},
    {"4.3/vine", "vine-pro.json", "vine.atlas", "vine.png", "vine43"}};

// A skeleton of the shape of version 3.8. It has skins in a list and a curve as parts of the step. It has a `slot` with
// the name of a child bone of its bone
static const char s_spine38[] =
    "{\"skeleton\":{\"spine\":\"3.8.99\",\"x\":-10,\"y\":-5,\"width\":20,\"height\":30,\"fps\":24},"
    "\"bones\":[{\"name\":\"root\"},{\"name\":\"arm\",\"parent\":\"root\",\"x\":2,\"y\":3,\"rotation\":10,"
    "\"shearY\":4,\"length\":8},{\"name\":\"aim\",\"parent\":\"root\",\"y\":-6}],"
    "\"slots\":[{\"name\":\"sleeve\",\"bone\":\"arm\",\"attachment\":\"sleeve\",\"color\":\"ff000080\"},"
    "{\"name\":\"aim\",\"bone\":\"root\"}],"
    "\"ik\":[{\"name\":\"reach\",\"order\":1,\"bones\":[\"arm\"],\"target\":\"aim\",\"bendPositive\":false}],"
    "\"transform\":[{\"name\":\"follow\",\"bones\":[\"aim\"],\"target\":\"arm\",\"rotation\":15,\"y\":2,"
    "\"rotateMix\":0.5,\"translateMix\":0.25}],"
    "\"skins\":[{\"name\":\"default\",\"attachments\":{\"sleeve\":{\"sleeve\":{\"x\":1,\"y\":2,\"rotation\":5,"
    "\"width\":4,\"height\":6},\"box\":{\"type\":\"boundingbox\",\"vertexCount\":3,"
    "\"vertices\":[0,0,4,0,0,4]}}}}],"
    "\"events\":{\"step\":{\"int\":3,\"string\":\"left\"}},"
    "\"animations\":{\"wave\":{\"bones\":{\"arm\":{\"rotate\":[{\"angle\":10,\"curve\":0.25,\"c3\":0.75},"
    "{\"time\":1,\"angle\":30}],\"translate\":[{\"time\":0.5,\"x\":1,\"y\":2,\"curve\":\"stepped\"},"
    "{\"time\":1,\"x\":3,\"y\":4}]}},"
    "\"slots\":{\"sleeve\":{\"color\":[{\"time\":0,\"color\":\"ffffffff\"}],"
    "\"attachment\":[{\"time\":1,\"name\":null}]}},"
    "\"ik\":{\"reach\":[{\"mix\":0.5,\"bendPositive\":false}]},"
    "\"transform\":{\"follow\":[{\"time\":0.5,\"rotateMix\":0.75}]},"
    "\"events\":[{\"time\":0.5,\"name\":\"step\",\"int\":4,\"float\":0}]}}}";

// A skeleton of the shape of version 3.5: skins in an object, a curve of 4 parts, a deform and a draw order
static const char s_spine35[] =
    "{\"skeleton\":{\"spine\":\"3.5.51\"},"
    "\"bones\":[{\"name\":\"root\"}],"
    "\"slots\":[{\"name\":\"a\",\"bone\":\"root\",\"attachment\":\"m\"},{\"name\":\"b\",\"bone\":\"root\"}],"
    "\"skins\":{\"default\":{\"a\":{\"m\":{\"type\":\"mesh\",\"uvs\":[0,0,1,0,0,1],\"triangles\":[0,1,2],"
    "\"edges\":[0,2],\"vertices\":[0,0,4,0,0,4],\"hull\":3,\"width\":4,\"height\":4}}},"
    "\"red\":{\"a\":{\"m\":{\"type\":\"mesh\",\"uvs\":[0,0,1,0,0,1],\"triangles\":[0,1,2],"
    "\"edges\":[0,2],\"vertices\":[0,0,4,0,0,4],\"hull\":3,\"width\":4,\"height\":4}}}},"
    "\"animations\":{\"bend\":{\"bones\":{\"root\":{\"scale\":[{\"time\":0,\"x\":1,\"y\":1,"
    "\"curve\":[0.25,0,0.75,1]},{\"time\":2,\"x\":2,\"y\":3}]}},"
    "\"deform\":{\"default\":{\"a\":{\"m\":[{\"time\":0,\"offset\":1,\"vertices\":[2,3]}]}},"
    "\"red\":{\"a\":{\"m\":[{\"time\":0,\"offset\":2,\"vertices\":[5]}]}}},"
    "\"drawOrder\":[{\"time\":1,\"offsets\":[{\"slot\":\"a\",\"offset\":1}]},{\"time\":2}]}}}";

// A skeleton of the shape of version 4.3: one list of constraints, and a transform with a map of its properties
static const char s_spine43[] =
    "{\"skeleton\":{\"spine\":\"4.3.01\"},"
    "\"bones\":[{\"name\":\"root\"},{\"name\":\"a\",\"parent\":\"root\"},{\"name\":\"b\",\"parent\":\"root\"}],"
    "\"constraints\":[{\"type\":\"physics\",\"name\":\"sway\",\"bone\":\"a\",\"rotate\":1},"
    "{\"type\":\"transform\",\"name\":\"copy\",\"bones\":[\"b\"],\"source\":\"a\","
    "\"properties\":{\"rotate\":{\"to\":{\"rotate\":{\"max\":100}}},\"y\":{\"to\":{\"y\":{}}}},"
    "\"mixRotate\":0.5,\"mixY\":0.25}],"
    "\"animations\":{\"spin\":{\"bones\":{\"a\":{\"rotate\":[{\"value\":10,\"curve\":[0.25,20,0.75,30]},"
    "{\"time\":1,\"value\":40}]}},"
    "\"transform\":{\"copy\":[{\"mixRotate\":1,\"mixX\":1}]},"
    "\"physics\":{\"sway\":{\"reset\":[{\"time\":0.5}],\"wind\":[{\"value\":2}]}}}}}";

// The text of each fixture. Each y, each turn and each shear changes its sign, and so does the bend of the ik. A curve
// of the version 3.8 or 3.5 takes its time and its value from its keys
static const char s_text38[] =
    "skeleton shape38\n"
    "x -10\n"
    "y -25\n"
    "size 20 30\n"
    "fps 24\n"
    "bone root\n"
    "bone root.arm x 2 y -3 rotation -10 shearY -4 length 8\n"
    "bone root.aim y 6\n"
    "slot root.arm.sleeve attachment sleeve color ff000080\n"
    "slot root.aim-slot\n"
    "ik reach order 1 bones root.arm target root.aim bendPositive true\n"
    "transform follow order 0 bones root.aim target root.arm rotation -15 y -2 mixRotate 0.5 mixX 0.25 mixY 0.25 "
    "mixScaleX 1 mixScaleY 1 mixShearY 1\n"
    "event step int 3 string left\n"
    "skin default\n"
    "attachment root.arm.sleeve.sleeve region x 1 y -2 rotation -5 width 4 height 6\n"
    "attachment root.arm.sleeve.box boundingbox\n"
    "vertices 0 0 4 0 0 -4\n"
    "end\n"
    "end\n"
    "animation wave\n"
    "time 0\n"
    "root.arm.rotate(-10) curve bezier 0.25 -10 0.75 -30\n"
    "root.arm.sleeve.rgba(ffffffff)\n"
    "reach.mix(0.5 0 true false false)\n"
    "time 0.5\n"
    "root.arm.translate(1 -2) curve stepped\n"
    "follow.mix(0.75 1 1 1 1 1)\n"
    "event step int 4 float 0\n"
    "time 1\n"
    "root.arm.rotate(-30)\n"
    "root.arm.translate(3 -4)\n"
    "root.arm.sleeve.attachment\n"
    "end\n";
static const char s_text35[] = "skeleton shape35\n"
                               "x 0\n"
                               "y 0\n"
                               "bone root\n"
                               "slot root.a attachment m\n"
                               "slot root.b\n"
                               "skin default\n"
                               "attachment root.a.m mesh width 4 height 4 hull 3\n"
                               "uvs 0 0 1 0 0 1\n"
                               "triangles 0 1 2\n"
                               "edges 0 1\n"
                               "vertices 0 0 4 0 0 -4\n"
                               "end\n"
                               "end\n"
                               "skin red\n"
                               "attachment root.a.m mesh width 4 height 4 hull 3\n"
                               "uvs 0 0 1 0 0 1\n"
                               "triangles 0 1 2\n"
                               "edges 0 1\n"
                               "vertices 0 0 4 0 0 -4\n"
                               "end\n"
                               "end\n"
                               "animation bend\n"
                               "time 0\n"
                               "root.scale(1 1) curve bezier 0.5 1 1.5 2 0.5 1 1.5 3\n"
                               "root.a.deform(m offset 1)\n"
                               "vertices -2 3\n"
                               "root.a.deform(m skin red offset 2)\n"
                               "vertices 5\n"
                               "time 1\n"
                               "root.a.draworder(1)\n"
                               "time 2\n"
                               "root.scale(2 3)\n"
                               "root.a.draworder(0)\n"
                               "end\n";
static const char s_text43[] = "skeleton shape43\n"
                               "x 0\n"
                               "y 0\n"
                               "bone root\n"
                               "bone root.a\n"
                               "bone root.b\n"
                               "physics sway order 0 bone root.a rotate 1 inertia 0.5 damping 0.85\n"
                               "transform copy order 1 bones root.b target root.a mixRotate 0.5 mixX 0 mixY 0.25 "
                               "mixScaleX 0 mixScaleY 0 mixShearY 0\n"
                               "animation spin\n"
                               "time 0\n"
                               "root.a.rotate(-10) curve bezier 0.25 -20 0.75 -30\n"
                               "copy.mix(1 0 1 0 0 0)\n"
                               "sway.wind(2)\n"
                               "time 0.5\n"
                               "sway.reset\n"
                               "time 1\n"
                               "root.a.rotate(-40)\n"
                               "end\n";

// The skeletons of the three fixtures as binaries of Spine of the versions 3.8, 3.5 and 4.3. Each imports as the text
// of its JSON. The first two hold the data of the editor of Spine
static const unsigned char s_binary38[] = {
    0x05, 0x68, 0x61, 0x73, 0x68, 0x07, 0x33, 0x2e, 0x38, 0x2e, 0x39, 0x39, 0xc1, 0x20, 0x00, 0x00, 0xc0, 0xa0, 0x00,
    0x00, 0x41, 0xa0, 0x00, 0x00, 0x41, 0xf0, 0x00, 0x00, 0x01, 0x41, 0xc0, 0x00, 0x00, 0x01, 0x01, 0x03, 0x07, 0x73,
    0x6c, 0x65, 0x65, 0x76, 0x65, 0x04, 0x62, 0x6f, 0x78, 0x05, 0x73, 0x74, 0x65, 0x70, 0x03, 0x05, 0x72, 0x6f, 0x6f,
    0x74, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x3f, 0x80,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x9b, 0x9b, 0x9b,
    0xff, 0x04, 0x61, 0x72, 0x6d, 0x00, 0x41, 0x20, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x3f,
    0x80, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x41, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x9b, 0x9b, 0x9b, 0xff, 0x04, 0x61, 0x69, 0x6d, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xc0, 0xc0, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x9b, 0x9b, 0x9b, 0xff, 0x02, 0x07, 0x73, 0x6c, 0x65, 0x65, 0x76, 0x65,
    0x01, 0xff, 0x00, 0x00, 0x80, 0xff, 0xff, 0xff, 0xff, 0x01, 0x00, 0x04, 0x61, 0x69, 0x6d, 0x00, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x01, 0x06, 0x72, 0x65, 0x61, 0x63, 0x68, 0x01, 0x00, 0x01, 0x01, 0x02,
    0x3f, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0x00, 0x00, 0x00, 0x01, 0x07, 0x66, 0x6f, 0x6c, 0x6c, 0x6f,
    0x77, 0x00, 0x00, 0x01, 0x02, 0x01, 0x00, 0x00, 0x41, 0x70, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0x00, 0x00, 0x00, 0x3e, 0x80,
    0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x00, 0x01, 0x00, 0x02, 0x01, 0x00, 0x00, 0x00, 0x40,
    0xa0, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00,
    0x40, 0x80, 0x00, 0x00, 0x40, 0xc0, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff, 0x02, 0x00, 0x01, 0x03, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40,
    0x80, 0x00, 0x00, 0x60, 0xf0, 0x00, 0xff, 0x00, 0x01, 0x03, 0x06, 0x00, 0x00, 0x00, 0x00, 0x05, 0x6c, 0x65, 0x66,
    0x74, 0x00, 0x01, 0x05, 0x77, 0x61, 0x76, 0x65, 0x01, 0x00, 0x02, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0xff, 0xff,
    0xff, 0xff, 0x00, 0x01, 0x3f, 0x80, 0x00, 0x00, 0x00, 0x01, 0x01, 0x02, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x41,
    0x20, 0x00, 0x00, 0x02, 0x3e, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0x40, 0x00, 0x00, 0x3f, 0x80, 0x00,
    0x00, 0x3f, 0x80, 0x00, 0x00, 0x41, 0xf0, 0x00, 0x00, 0x01, 0x02, 0x3f, 0x00, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00,
    0x40, 0x00, 0x00, 0x00, 0x01, 0x3f, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x01, 0x00,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x3f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0x00, 0x00, 0x01, 0x00, 0x01,
    0x3f, 0x00, 0x00, 0x00, 0x3f, 0x40, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x3f, 0x80, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x01, 0x3f, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00};
static const unsigned char s_binary35[] = {
    0x05, 0x68, 0x61, 0x73, 0x68, 0x07, 0x33, 0x2e, 0x35, 0x2e, 0x35, 0x31, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x01, 0x41, 0xf0, 0x00, 0x00, 0x01, 0x01, 0x05, 0x72, 0x6f, 0x6f, 0x74, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x9b, 0x9b, 0x9b, 0xff, 0x02, 0x02, 0x61, 0x00, 0xff, 0xff, 0xff,
    0xff, 0x02, 0x6d, 0x00, 0x02, 0x62, 0x00, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01,
    0x02, 0x6d, 0x00, 0x02, 0x00, 0xff, 0xff, 0xff, 0xff, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f,
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x03, 0x02, 0x00, 0x00, 0x00, 0x02, 0x40, 0x80, 0x00, 0x00,
    0x40, 0x80, 0x00, 0x00, 0x01, 0x04, 0x72, 0x65, 0x64, 0x01, 0x00, 0x01, 0x02, 0x6d, 0x00, 0x02, 0x00, 0xff, 0xff,
    0xff, 0xff, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x80,
    0x00, 0x00, 0x03, 0x02, 0x00, 0x00, 0x00, 0x02, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x00, 0x01, 0x05,
    0x62, 0x65, 0x6e, 0x64, 0x00, 0x01, 0x00, 0x01, 0x02, 0x02, 0x00, 0x00, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x3f,
    0x80, 0x00, 0x00, 0x02, 0x3e, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0x40, 0x00, 0x00, 0x3f, 0x80, 0x00,
    0x00, 0x40, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x01,
    0x00, 0x01, 0x02, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x00, 0x02, 0x01, 0x40, 0x00, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00,
    0x01, 0x01, 0x00, 0x01, 0x02, 0x6d, 0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x40, 0xa0, 0x00, 0x00, 0x02, 0x3f,
    0x80, 0x00, 0x00, 0x01, 0x00, 0x01, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00};
static const unsigned char s_binary43[] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0x34, 0x2e, 0x33, 0x2e, 0x30, 0x31, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x42, 0xc8, 0x00, 0x00, 0x00, 0x00, 0x03,
    0x05, 0x72, 0x6f, 0x6f, 0x74, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0x80,
    0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x02, 0x61, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0x80, 0x00,
    0x00, 0x3f, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x02, 0x62, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00,
    0x3f, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x02, 0x05, 0x73, 0x77, 0x61, 0x79, 0x03, 0x01, 0x08, 0x3f, 0x80, 0x00, 0x00, 0x3c, 0x3f, 0x00, 0x00, 0x00, 0x42,
    0xc8, 0x00, 0x00, 0x3f, 0x59, 0x99, 0x9a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x63, 0x6f,
    0x70, 0x79, 0x02, 0x01, 0x02, 0x01, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x42,
    0xc8, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x00, 0x00, 0x00, 0x00, 0x3f,
    0x80, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x00, 0x05, 0x3f, 0x00, 0x00, 0x00, 0x3e, 0x80, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x01, 0x05, 0x73, 0x70, 0x69, 0x6e, 0x04, 0x00, 0x01, 0x01, 0x01, 0x00, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00,
    0x41, 0x20, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x42, 0x20, 0x00, 0x00, 0x02, 0x3e, 0x80, 0x00, 0x00, 0x41, 0xa0,
    0x00, 0x00, 0x3f, 0x40, 0x00, 0x00, 0x41, 0xf0, 0x00, 0x00, 0x00, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x3f, 0x80, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01, 0x02, 0x08, 0x01, 0x3f, 0x00, 0x00, 0x00, 0x05, 0x01, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

// the path `relative` under `root` into `path`
static void path_joined(const char *root, const char *relative, const char *end, char *path)
{
    VerbaLinea line = {path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, root);
    mmgr_line_put(&line, "/");
    mmgr_line_put(&line, relative);
    mmgr_line_put(&line, end);
    (void)mmgr_line_finish(&line);
}

// The text `text` of `size` bytes read as a skeleton into `skeleton`, through a cell of the temporary tier that goes
// back into `cell`. The answer is the answer of the read, with the line of a refusal into `line`
static unsigned int skeleton_read_back(const char *text, unsigned int size, Reddo2dSkeleton *skeleton, void **cell,
                                       unsigned int *line)
{
    Reddo2dSkeletonCounts counts;
    *line = 0u;
    *cell = EMBED_NULL;
    const unsigned int counted =
        EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = size, .counts_out = &counts);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    // the counts are inside their bounds, as the count checks, and their bytes fit a size
    *cell = g_platform_guard->temporary_buf_alloc(
        (embed_word)EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts), g_view_owner);
    if (*cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = *cell, .skeleton = skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = size, .skeleton = skeleton,
                      .owner = g_view_owner, .line_out = line);
}

// The file `file` of the sample folder `folder` copied into the folder `into` through s_file. 1, or 0 where it does
// not read or does not write
static int sample_copied(const char *folder, const char *file, const char *into)
{
    char from[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    path_joined("../spine_samples", folder, "", from);
    path_joined(from, file, "", path);
    unsigned long long size = 0ULL;
    if (!platform_file_read(path, s_file, EMBED_SIZEOF(s_file), &size))
    {
        return 0;
    }
    path_joined(into, file, "", path);
    return platform_file_written(path, s_file, size);
}

// the page `page` of a bake counted into the count at `context`, and its bytes into the bytes of the pages
static void page_counted(void *context, unsigned int page, const Raster *raster)
{
    (void)page;
    // the width of a page widens before the product, which cannot wrap
    s_page_bytes += (unsigned long long)raster->width * raster->height * EMBED_SIZEOF(Color);
    // the context of the bake of the check is the count of its pages
    *(unsigned int *)context += 1u;
}

// The text of `size` bytes at `bytes`, the skeleton of the sample `sample`, read back. Its atlas cuts into the folder
// that `images` names in the folder of the sample, and its sheet bakes each frame onto pages. The check passes where
// each step gives REDDO2D_READ and the bake gives a page
static void sample_baked(const CheckSample *sample, const char *bytes, unsigned int size, const char *images)
{
    char out[PATH_MAX_LEN];
    path_joined(s_root, sample->name, "", out);
    Reddo2dSkeleton skeleton;
    void *cell = EMBED_NULL;
    unsigned int read_line = 0u;
    const unsigned int read_answer = skeleton_read_back(bytes, size, &skeleton, &cell, &read_line);
    const embed_bool whole =
        (read_answer == REDDO2D_READ) && (skeleton.count.bones != 0u) && (skeleton.count.animations != 0u);
    if (cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(cell, g_view_owner);
    }
    char json[PATH_MAX_LEN];
    path_joined(out, sample->json, "", json);
    char refused[REDDO2D_ART_PATH];
    unsigned int cut_line = 0u;
    const unsigned int cut = EMBED_CALL(reddo2d_spine.cut, Reddo2dSpineCfg, .path = json, .images = images,
                                        .owner = g_view_owner, .line_out = &cut_line, .path_out = refused);
    unsigned int bake_line = 0u;
    unsigned int step = 0u;
    unsigned int pages = 0u;
    s_page_bytes = 0ULL;
    // the bake of the skeleton editor, with the setup pose and the bones, and no bound on its bytes
    const unsigned int baked = EMBED_CALL(reddo2d_sheet.made, Reddo2dSheetCfg, .text = bytes, .length = size,
                                          .folder = out, .page_side = REDDO2D_BAKE_SIDE, .bones = 1u, .setup = 1u,
                                          .page_put = page_counted, .context = &pages, .sheet = &s_sheet,
                                          .owner = g_view_owner, .line_out = &bake_line, .step_out = &step);
    if (baked == REDDO2D_READ)
    {
        EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = &s_sheet, .owner = g_view_owner);
    }
    char message[REDDO2D_ART_PATH + 256u];
    VerbaLinea shown = {message, EMBED_SIZEOF(message), 0ULL};
    mmgr_line_put(&shown, "the sample ");
    mmgr_line_put(&shown, sample->name);
    mmgr_line_put(&shown, " reads back, cuts its atlas and finds its art: the read gives ");
    mmgr_line_decimal(&shown, read_answer, 1u);
    mmgr_line_put(&shown, " at line ");
    mmgr_line_decimal(&shown, read_line, 1u);
    mmgr_line_put(&shown, ", the cut ");
    mmgr_line_decimal(&shown, cut, 1u);
    mmgr_line_put(&shown, " at ");
    mmgr_line_put(&shown, refused);
    mmgr_line_ch(&shown, ':');
    mmgr_line_decimal(&shown, cut_line, 1u);
    mmgr_line_put(&shown, ", the bake ");
    mmgr_line_decimal(&shown, baked, 1u);
    mmgr_line_put(&shown, " at step ");
    mmgr_line_decimal(&shown, step, 1u);
    mmgr_line_put(&shown, " line ");
    mmgr_line_decimal(&shown, bake_line, 1u);
    mmgr_line_put(&shown, " onto ");
    mmgr_line_decimal(&shown, pages, 1u);
    mmgr_line_put(&shown, " pages of ");
    mmgr_line_decimal(&shown, s_page_bytes, 1u);
    mmgr_line_put(&shown, " bytes");
    (void)mmgr_line_finish(&shown);
    cli_check(whole && (cut == REDDO2D_READ) && (baked == REDDO2D_READ) && (pages != 0u), message);
}

// The binary of the sample `sample` imported, and its text read back. The check passes where the binary gives as many
// bones, `slot` records, constraints, skins, attachments and animations as the JSON, whose counts are `counts`. The
// file of the JSON and the binary differ in their end alone
static void sample_binary_checked(const CheckSample *sample, const char *folder, const char *out,
                                  const Reddo2dSkeletonCounts *counts)
{
    char path[PATH_MAX_LEN];
    path_joined(folder, sample->json, "", path);
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PATH_MAX_LEN);
    // the path of a sample ends in `.json`, and `.skel` has as many bytes
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path + length - 5u, .src = ".skel", .bytes = 5u);
    unsigned long long size = 0ULL;
    if (!platform_file_read(path, s_file, EMBED_SIZEOF(s_file), &size))
    {
        return;
    }
    PlatformText text;
    platform_text_begun(&text, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int line = 0u;
    // a file of the check is below CHECK_FILE bytes
    const unsigned int imported =
        EMBED_CALL(reddo2d_spine.imported, Reddo2dSpineCfg, .text = s_file, .length = (unsigned int)size,
                   .name = sample->name, .text_out = &text, .owner = g_view_owner, .line_out = &line);
    const unsigned long long written = platform_text_size(&text);
    const char *const bytes = platform_text_bytes(&text);
    path_joined(out, sample->name, "-binary.skeleton", path);
    (void)((bytes != EMBED_NULL) && platform_file_written(path, bytes, written));
    Reddo2dSkeleton skeleton;
    void *cell = EMBED_NULL;
    unsigned int read_line = 0u;
    // the text of a sample is far below 4 GiB
    const unsigned int read_answer =
        ((imported == REDDO2D_READ) && (bytes != EMBED_NULL))
            ? skeleton_read_back(bytes, (unsigned int)written, &skeleton, &cell, &read_line)
            : REDDO2D_UNREAD;
    const embed_bool same =
        (read_answer == REDDO2D_READ) && (skeleton.count.bones == counts->bones) &&
        (skeleton.count.slots == counts->slots) && (skeleton.count.constraints == counts->constraints) &&
        (skeleton.count.skins == counts->skins) && (skeleton.count.attachments == counts->attachments) &&
        (skeleton.count.animations == counts->animations);
    if (cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(cell, g_view_owner);
    }
    char message[256u];
    VerbaLinea shown = {message, EMBED_SIZEOF(message), 0ULL};
    mmgr_line_put(&shown, "the binary of the sample ");
    mmgr_line_put(&shown, sample->name);
    mmgr_line_put(&shown, " gives the records of its JSON: the import gives ");
    mmgr_line_decimal(&shown, imported, 1u);
    mmgr_line_put(&shown, ", the read ");
    mmgr_line_decimal(&shown, read_answer, 1u);
    mmgr_line_put(&shown, " at line ");
    mmgr_line_decimal(&shown, read_line, 1u);
    (void)mmgr_line_finish(&shown);
    cli_check(same, message);
    platform_text_ended(&text);
}

// Each sample that is there imported into a folder of its own with its atlas and its page. The check writes its text,
// reads it back, cuts it and bakes it
static void samples_checked(void)
{
    // the samples are a few rows, and so their count fits an unsigned int
    for (unsigned int at = 0u; at < (unsigned int)(EMBED_SIZEOF(s_samples) / EMBED_SIZEOF(s_samples[0])); at += 1u)
    {
        const CheckSample *const sample = &s_samples[at];
        char out[PATH_MAX_LEN];
        path_joined(s_root, sample->name, "", out);
        char from[PATH_MAX_LEN];
        path_joined("../spine_samples", sample->folder, "", from);
        char path[PATH_MAX_LEN];
        path_joined(from, sample->json, "", path);
        unsigned long long size = 0ULL;
        if (!platform_folder_made(out) || !sample_copied(sample->folder, sample->atlas, out) ||
            !sample_copied(sample->folder, sample->page, out) ||
            !platform_file_read(path, s_file, EMBED_SIZEOF(s_file) - 1u, &size))
        {
            continue;
        }
        s_file[size] = '\0';
        PlatformText text;
        platform_text_begun(&text, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        unsigned int line = 0u;
        char images[REDDO2D_CHAIN_BYTES];
        // a file of the check is below CHECK_FILE bytes
        const unsigned int imported = EMBED_CALL(reddo2d_spine.imported, Reddo2dSpineCfg, .text = s_file,
                                                 .length = (unsigned int)size, .name = sample->name, .text_out = &text,
                                                 .owner = g_view_owner, .line_out = &line, .images_out = images);
        const unsigned long long written = platform_text_size(&text);
        const char *const bytes = platform_text_bytes(&text);
        path_joined(out, sample->name, ".skeleton", path);
        (void)((bytes != EMBED_NULL) && platform_file_written(path, bytes, written));
        char message[256u];
        VerbaLinea shown = {message, EMBED_SIZEOF(message), 0ULL};
        mmgr_line_put(&shown, "the sample ");
        mmgr_line_put(&shown, sample->name);
        mmgr_line_put(&shown, " imports: the import gives ");
        mmgr_line_decimal(&shown, imported, 1u);
        mmgr_line_put(&shown, " at line ");
        mmgr_line_decimal(&shown, line, 1u);
        (void)mmgr_line_finish(&shown);
        cli_check((imported == REDDO2D_READ) && (bytes != EMBED_NULL), message);
        if ((imported == REDDO2D_READ) && (bytes != EMBED_NULL))
        {
            // the text of a sample is far below 4 GiB
            sample_baked(sample, bytes, (unsigned int)written, images);
            Reddo2dSkeletonCounts counts;
            (void)EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = bytes,
                             .length = (unsigned int)written, .counts_out = &counts);
            sample_binary_checked(sample, from, out, &counts);
        }
        platform_text_ended(&text);
    }
}

// The PNG file at `path` read through s_file into `raster`, which the caller gives back. The answer of the read
static unsigned int png_read_back(const char *path, Raster *raster)
{
    *raster = (Raster){.pixels = EMBED_NULL};
    unsigned long long size = 0ULL;
    if (!platform_file_read(path, s_file, EMBED_SIZEOF(s_file), &size))
    {
        return REDDO2D_NAME_UNKNOWN;
    }
    // the bytes of the file read as bytes with no sign, which each char of s_file holds the same
    return EMBED_CALL(reddo2d_png_art.read, Reddo2dPngArtCfg, .bytes = (const unsigned char *)(const void *)s_file,
                      .size = size, .raster_out = raster, .owner = g_view_owner);
}

// the image `name` of Spine, named as a file: whether the name of the file is `file`
static int image_named_as(const char *name, const char *file)
{
    char named[REDDO2D_CHAIN_BYTES];
    return (EMBED_CALL(reddo2d_spine.image_named, Reddo2dSpineCfg, .name = name, .file_out = named) == REDDO2D_READ) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = named, .other = file, .cap = REDDO2D_CHAIN_BYTES);
}

// The page of the cut of the check, 6 by 3. Each pixel is opaque gray at its place, but the first, a color with its
// alpha in it
#define CUT_PAGE_WIDTH 6u
#define CUT_PAGE_HEIGHT 3u
static Color s_page[CUT_PAGE_WIDTH * CUT_PAGE_HEIGHT];

// The atlas of the cut of the check. The region `a` lies at its offsets in a frame of 4 by 3. The page turns `b` 90
// degrees, `c` 180 degrees and `d` 270 degrees. A name ends in `_` and digits, and `keep` has a file that is there
static const char s_cut_atlas[] = "page.png\n"
                                  "size: 6, 3\n"
                                  "pma: true\n"
                                  "a\n"
                                  "  bounds: 0, 0, 2, 1\n"
                                  "  offsets: 1, 1, 4, 3\n"
                                  "b\n"
                                  "  bounds: 2, 0, 3, 2\n"
                                  "  rotate: 90\n"
                                  "c\n"
                                  "  bounds: 4, 0, 2, 1\n"
                                  "  rotate: 180\n"
                                  "d\n"
                                  "  bounds: 4, 1, 2, 1\n"
                                  "  rotate: 270\n"
                                  "boy/eye_01\n"
                                  "  bounds: 0, 2, 1, 1\n"
                                  "keep\n"
                                  "  bounds: 1, 2, 1, 1\n";

// the pixel at `column` and `row` of `raster`, 0 for a raster that did not read
static Color pixel_at(const Raster *raster, unsigned int column, unsigned int row)
{
    return (raster->pixels != EMBED_NULL) ? raster->pixels[(row * raster->width) + column] : 0u;
}

// the cell of the pixels of `raster` given back, where the read took one
static void raster_ended(const Raster *raster)
{
    if (raster->pixels != EMBED_NULL)
    {
        g_platform_guard->buf_release(raster->pixels, g_view_owner);
    }
}

// the names of the files of the images, and the cut of the atlas of the check
static void cut_checked(void)
{
    cli_check(image_named_as("eye_01", "eye-01") && image_named_as("boy/arm_2", "boy/arm-2") &&
                  image_named_as("a_b", "a_b") && image_named_as("x_", "x_") &&
                  image_named_as("girl/hair-strand-back-1", "girl/hair-strand-back-1"),
              "the `_` before the digits that end a name of an image becomes `-`, and nothing else changes");
    cli_check(image_named_as("../a", "%2e%2e/a") && image_named_as("a/../../b", "a/%2e%2e/%2e%2e/b") &&
                  image_named_as("./a", "%2e/a") && image_named_as("..\\a", "%2e%2e%5ca") &&
                  image_named_as("/a", "%2fa") && image_named_as("a//b/", "a/%2fb%2f") &&
                  image_named_as("c:/a", "c%3a/a") && image_named_as("a..b.", "a.%2eb%2e") &&
                  image_named_as("arm.left/hand.2", "arm.left/hand.2"),
              "a name of an image stays in the folder of the art, and each of its folders has a name");
    char bytes[REDDO2D_CHAIN_BYTES];
    char named[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bytes, .val = 'a', .bytes = EMBED_SIZEOF(bytes));
    bytes[REDDO2D_CHAIN_BYTES - 1u] = '\0';
    cli_check(image_named_as(bytes, bytes), "a name at the bound of a chain stays as it is");
    bytes[0u] = '/';
    cli_check(EMBED_CALL(reddo2d_spine.image_named, Reddo2dSpineCfg, .name = bytes, .file_out = named) ==
                  REDDO2D_TEXT_LONG,
              "a name that its escapes put past the bound of a chain is a refusal");
    for (unsigned int at = 0u; at < (CUT_PAGE_WIDTH * CUT_PAGE_HEIGHT); at += 1u)
    {
        s_page[at] = 0xff000000u | (at * 0x00010101u);
    }
    s_page[0u] = 0x80402010u;
    char folder[PATH_MAX_LEN];
    path_joined(s_root, "cut", "", folder);
    char images[PATH_MAX_LEN];
    path_joined(folder, "images", "", images);
    (void)platform_folder_made(folder);
    (void)platform_folder_made(images);
    char path[PATH_MAX_LEN];
    path_joined(images, "keep", ".png", path);
    (void)platform_file_written(path, "kept", 4u);
    const Raster page = {.width = CUT_PAGE_WIDTH, .height = CUT_PAGE_HEIGHT, .pixels = s_page};
    unsigned long long size = 0ULL;
    // The page of the check is a few dozen bytes as a PNG, far inside s_file. The write puts bytes with no sign, which
    // each char of s_file holds the same
    (void)EMBED_CALL(reddo2d_png.written, Reddo2dPngCfg, .width = CUT_PAGE_WIDTH, .height = CUT_PAGE_HEIGHT,
                     .raster = &page, .out = (unsigned char *)(void *)s_file, .room = EMBED_SIZEOF(s_file),
                     .size_out = &size, .owner = g_view_owner);
    path_joined(folder, "page.png", "", path);
    (void)platform_file_written(path, s_file, size);
    path_joined(folder, "cut.atlas", "", path);
    (void)platform_file_written(path, s_cut_atlas, EMBED_SIZEOF(s_cut_atlas) - 1u);
    path_joined(folder, "cut.json", "", path);
    char refused[REDDO2D_ART_PATH];
    unsigned int line = 0u;
    cli_check(EMBED_CALL(reddo2d_spine.cut, Reddo2dSpineCfg, .path = path, .images = "./images/", .owner = g_view_owner,
                         .line_out = &line, .path_out = refused) == REDDO2D_READ,
              "the atlas beside a JSON cuts into the folder of the art");
    Raster frame;
    path_joined(folder, "images/a", ".png", path);
    const unsigned int a_read = png_read_back(path, &frame);
    cli_check((a_read == REDDO2D_READ) && (frame.width == 4u) && (frame.height == 3u) &&
                  (pixel_at(&frame, 1u, 1u) == 0x80804020u) && (pixel_at(&frame, 2u, 1u) == 0xff010101u) &&
                  (pixel_at(&frame, 0u, 0u) == 0u) && (pixel_at(&frame, 3u, 2u) == 0u),
              "a region lies at its offsets in its whole frame, from the bottom, and a color loses its alpha");
    raster_ended(&frame);
    path_joined(folder, "images/b", ".png", path);
    const unsigned int b_read = png_read_back(path, &frame);
    cli_check((b_read == REDDO2D_READ) && (frame.width == 3u) && (frame.height == 2u) &&
                  (pixel_at(&frame, 0u, 0u) == 0xff0e0e0eu) && (pixel_at(&frame, 2u, 0u) == 0xff020202u) &&
                  (pixel_at(&frame, 0u, 1u) == 0xff0f0f0fu),
              "a region that its page turns 90 degrees turns back");
    raster_ended(&frame);
    path_joined(folder, "images/c", ".png", path);
    const unsigned int c_read = png_read_back(path, &frame);
    cli_check((c_read == REDDO2D_READ) && (frame.width == 2u) && (frame.height == 1u) &&
                  (pixel_at(&frame, 0u, 0u) == 0xff050505u) && (pixel_at(&frame, 1u, 0u) == 0xff040404u),
              "a region that its page turns 180 degrees turns back");
    raster_ended(&frame);
    path_joined(folder, "images/d", ".png", path);
    const unsigned int d_read = png_read_back(path, &frame);
    cli_check((d_read == REDDO2D_READ) && (frame.width == 2u) && (frame.height == 1u) &&
                  (pixel_at(&frame, 0u, 0u) == 0xff0a0a0au) && (pixel_at(&frame, 1u, 0u) == 0xff101010u),
              "a region that its page turns 270 degrees turns back");
    raster_ended(&frame);
    path_joined(folder, "images/boy/eye-01", ".png", path);
    const unsigned int eye_read = png_read_back(path, &frame);
    cli_check((eye_read == REDDO2D_READ) && (pixel_at(&frame, 0u, 0u) == 0xff0c0c0cu),
              "a region of a folder goes into that folder, its name as the image names it");
    raster_ended(&frame);
    path_joined(folder, "images/keep", ".png", path);
    cli_check(platform_file_size(path, &size) && (size == 4u), "a file that is there stays");
    path_joined(folder, "cut.atlas", "", path);
    (void)platform_file_removed(path);
    path_joined(folder, "none.json", "", path);
    cli_check(EMBED_CALL(reddo2d_spine.cut, Reddo2dSpineCfg, .path = path, .images = "./images/", .owner = g_view_owner,
                         .line_out = &line, .path_out = refused) == REDDO2D_READ,
              "a JSON with no atlas beside it cuts nothing");
}

// The `length` bytes at `file`, a JSON or a binary, imported as the skeleton `name` into the text of the check. The
// line of a refusal goes into `line`, and the text goes into the folder of the check too. The answer is the answer of
// the import
static unsigned int bytes_imported(const char *file, unsigned int length, const char *name, unsigned int *line)
{
    PlatformText text;
    platform_text_begun(&text, CHECK_TEXT, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const unsigned int answer = EMBED_CALL(reddo2d_spine.imported, Reddo2dSpineCfg, .text = file, .length = length,
                                           .name = name, .text_out = &text, .owner = g_view_owner, .line_out = line);
    const unsigned long long size = platform_text_size(&text);
    const char *const bytes = platform_text_bytes(&text);
    const unsigned long long kept = (size < (EMBED_SIZEOF(s_file) - 1u)) ? size : 0ULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_file, .src = bytes, .bytes = (bytes != EMBED_NULL) ? kept : 0ULL);
    s_file[(bytes != EMBED_NULL) ? kept : 0ULL] = '\0';
    char out[PATH_MAX_LEN];
    path_joined(s_root, name, ".skeleton", out);
    (void)platform_file_written(out, s_file, (bytes != EMBED_NULL) ? kept : 0ULL);
    platform_text_ended(&text);
    return answer;
}

// the terminated JSON `json` imported, as above
static unsigned int fixture_imported(const char *json, const char *name, unsigned int *line)
{
    // a JSON of the check is a few thousand bytes
    return bytes_imported(json, (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = json, .cap = CHECK_FILE),
                          name, line);
}

// the shapes of the fixtures
#define CHECK_SHAPES 3u

// each shape of the fixtures imported, and its text read back
static void shapes_checked(void)
{
    static const char *const s_shapes[CHECK_SHAPES] = {s_spine38, s_spine35, s_spine43};
    static const char *const s_names[CHECK_SHAPES] = {"shape38", "shape35", "shape43"};
    static const char *const s_texts[CHECK_SHAPES] = {s_text38, s_text35, s_text43};
    for (unsigned int at = 0u; at < CHECK_SHAPES; at += 1u)
    {
        unsigned int line = 0u;
        const unsigned int imported = fixture_imported(s_shapes[at], s_names[at], &line);
        cli_check(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_file, .other = s_texts[at], .cap = CHECK_FILE),
                  "the text of a fixture is the text of the check");
        Reddo2dSkeleton skeleton;
        void *cell = EMBED_NULL;
        unsigned int read_line = 0u;
        // the text of a fixture is a few thousand bytes
        const unsigned int text_size =
            (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_file, .cap = CHECK_FILE);
        const unsigned int read_answer = (imported == REDDO2D_READ)
                                             ? skeleton_read_back(s_file, text_size, &skeleton, &cell, &read_line)
                                             : REDDO2D_UNREAD;
        if (cell != EMBED_NULL)
        {
            g_platform_guard->buf_release(cell, g_view_owner);
        }
        char message[256];
        VerbaLinea shown = {message, EMBED_SIZEOF(message), 0ULL};
        mmgr_line_put(&shown, "the fixture ");
        mmgr_line_put(&shown, s_names[at]);
        mmgr_line_put(&shown, " imports, and its text reads back: the import gives ");
        mmgr_line_decimal(&shown, imported, 1u);
        mmgr_line_put(&shown, " at line ");
        mmgr_line_decimal(&shown, line, 1u);
        mmgr_line_put(&shown, ", the read ");
        mmgr_line_decimal(&shown, read_answer, 1u);
        mmgr_line_put(&shown, " at line ");
        mmgr_line_decimal(&shown, read_line, 1u);
        (void)mmgr_line_finish(&shown);
        cli_check((imported == REDDO2D_READ) && (read_answer == REDDO2D_READ), message);
    }
}

// Each binary of the fixtures imported. Its text is the text of its JSON. A binary that ends too early is a refusal
// with an empty text at each of its bytes. A binary with one byte changed imports or is a refusal, and it never reads
// past its end
static void binaries_checked(void)
{
    static const unsigned char *const s_binaries[CHECK_SHAPES] = {s_binary38, s_binary35, s_binary43};
    static const unsigned int s_sizes[CHECK_SHAPES] = {EMBED_SIZEOF(s_binary38), EMBED_SIZEOF(s_binary35),
                                                       EMBED_SIZEOF(s_binary43)};
    static const char *const s_names[CHECK_SHAPES] = {"shape38", "shape35", "shape43"};
    static const char *const s_texts[CHECK_SHAPES] = {s_text38, s_text35, s_text43};
    static char s_changed[EMBED_SIZEOF(s_binary38) + EMBED_SIZEOF(s_binary35) + EMBED_SIZEOF(s_binary43)];
    for (unsigned int at = 0u; at < CHECK_SHAPES; at += 1u)
    {
        const unsigned int size = s_sizes[at];
        unsigned int line = 0u;
        // a char holds each byte of the binary the same
        const char *const file = (const char *)(const void *)s_binaries[at];
        const unsigned int imported = bytes_imported(file, size, s_names[at], &line);
        char message[128];
        VerbaLinea shown = {message, EMBED_SIZEOF(message), 0ULL};
        mmgr_line_put(&shown, "the text of the binary ");
        mmgr_line_put(&shown, s_names[at]);
        mmgr_line_put(&shown, " is the text of its JSON: the import gives ");
        mmgr_line_decimal(&shown, imported, 1u);
        (void)mmgr_line_finish(&shown);
        cli_check((imported == REDDO2D_READ) &&
                      EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_file, .other = s_texts[at], .cap = CHECK_FILE),
                  message);
        embed_bool refused = EMBED_TRUE;
        for (unsigned int length = 0u; length < size; length += 1u)
        {
            refused = (bytes_imported(file, length, "early", &line) != REDDO2D_READ) && (s_file[0] == '\0') &&
                      (line <= 1u) && refused;
        }
        cli_check(refused, "a binary that ends too early is a refusal, and the text stays empty");
        embed_bool whole = EMBED_TRUE;
        for (unsigned int changed = 0u; changed < size; changed += 1u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_changed, .src = file, .bytes = size);
            s_changed[changed] = (char)(unsigned char)~s_binaries[at][changed];
            const unsigned int answer = bytes_imported(s_changed, size, "changed", &line);
            whole = ((answer == REDDO2D_READ) || (s_file[0] == '\0')) && whole;
        }
        cli_check(whole, "a binary with one byte changed imports whole or is a refusal with an empty text");
    }
}

// Each refusal of the import, at the line of its value. A refusal cuts the text back to its size at the call
static void refusals_checked(void)
{
    unsigned int line = 0u;
    cli_check((fixture_imported("{\"skeleton\":", "cut", &line) == REDDO2D_MARKUP) && (s_file[0] == '\0'),
              "a file that does not read as JSON is a refusal, and the text stays empty");
    cli_check(fixture_imported("{\"skeleton\":{\"spine\":\"2.1.27\"},\"bones\":[]}", "old", &line) == REDDO2D_UNKNOWN,
              "a version before 3.5 is a refusal");
    cli_check((fixture_imported("{\"skeleton\":{\"spine\":\"3.8.99\"},\n\"bones\":[{\"name\":\"root\"},\n"
                                "{\"name\":\"arm\",\"parent\":\"hand\"}]}",
                                "lost", &line) == REDDO2D_NAME_UNKNOWN) &&
                  (line == 3u) && (s_file[0] == '\0'),
              "a parent that names no bone before it is a refusal at its line");
    cli_check(fixture_imported("{\"skeleton\":{\"spine\":\"4.2.11\"},"
                               "\"bones\":[{\"name\":\"root\"},{\"name\":\"root\"}]}",
                               "twice", &line) == REDDO2D_TWICE,
              "two bones of one name are a refusal");
    cli_check(fixture_imported("{\"skeleton\":{\"spine\":\"4.2.11\"},\"bones\":[{\"name\":\"root\"}],"
                               "\"slots\":[{\"name\":\"a\",\"bone\":\"root\"}],\"skins\":[{\"name\":\"default\","
                               "\"attachments\":{\"a\":{\"r\":{\"sequence\":{\"count\":-2}}}}}]}",
                               "sequence", &line) == REDDO2D_RANGE,
              "a sequence of images with a count below 0 is a refusal");
    cli_check(fixture_imported("{\"skeleton\":{\"spine\":\"4.3.01\"},\"bones\":[{\"name\":\"root\"}],"
                               "\"constraints\":[{\"type\":\"spring\",\"name\":\"s\"}]}",
                               "slider", &line) == REDDO2D_UNKNOWN,
              "a constraint of a type that the format does not hold is a refusal");
    cli_check(fixture_imported("{\"skeleton\":{\"spine\":\"4.3.01\"},\"bones\":[{\"name\":\"root\"},"
                               "{\"name\":\"a\",\"parent\":\"root\"}],\"constraints\":[{\"type\":\"transform\","
                               "\"name\":\"t\",\"bones\":[\"a\"],\"source\":\"root\","
                               "\"properties\":{\"rotate\":{\"to\":{\"z\":{}}}}}]}",
                               "cross", &line) == REDDO2D_UNKNOWN,
              "a transform that maps a property onto none that the format holds is a refusal");
}

// The image of an attachment of Spine goes into the text as the part of its file
static void image_path_checked(void)
{
    unsigned int line = 0u;
    const unsigned int answer =
        fixture_imported("{\"skeleton\":{\"spine\":\"4.2.11\"},\"bones\":[{\"name\":\"root\"}],"
                         "\"slots\":[{\"name\":\"a\",\"bone\":\"root\"}],\"skins\":[{\"name\":\"default\","
                         "\"attachments\":{\"a\":{\"r\":{\"path\":\"boy/arm_2\"},\"s\":{\"name\":\"s\"},"
                         "\"t\":{\"type\":\"mesh\",\"name\":\"girl/hand\",\"uvs\":[0,0,1,0,0,1],"
                         "\"triangles\":[0,1,2],\"vertices\":[0,0,4,0,0,4]}}}}]}",
                         "image", &line);
    cli_check((answer == REDDO2D_READ) &&
                  EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = s_file, .cap = CHECK_FILE,
                             .other = "attachment root.a.r region path boy.arm-2\n", .other_len = 42u) &&
                  EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = s_file, .cap = CHECK_FILE,
                             .other = "attachment root.a.s region\n", .other_len = 27u) &&
                  EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = s_file, .cap = CHECK_FILE,
                             .other = "attachment root.a.t mesh path girl.hand\n", .other_len = 40u),
              "the image of a region or a mesh is the part of its file, and the name of the attachment goes unsaid");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("spine_tree", s_root);
    shapes_checked();
    binaries_checked();
    refusals_checked();
    image_path_checked();
    cut_checked();
    samples_checked();
    return cli_on_check();
}
