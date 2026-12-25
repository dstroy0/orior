// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// icons.c: the icons as the page's icons module draws them. Each path is in the path language of SVG, and its dots
// are circles. The read of includes/vector cuts a path into short lines.
//
// The draw puts a capsule on each line. A pixel within half the line's width of it takes the cover of the distance
// left to its edge. The cover of a pixel is the max that any capsule gives it. Thus the line has round ends and joins.
// A dot is a capsule of no length. The draw of the cog starts from its teeth
#include "icons.h"
#include "embed_types.h"
#include "palette.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "../arith/arith.h"
#include "../vector/vector.h"
#include "block.h"

// the paths of an icon at most
#define ICONS_PATHS 3u

// The shape of an icon. It holds its name, its paths, and its dots as `fills` triples of center x, center y and radius.
// It holds whether it is the cog, which the code draws from its teeth.
//
// Where it does not draw on the square of sixteen, it holds its own box: left, top, width and height in its units. The
// code fits the box to the square and centers it. Where it has a closed path to fill whole, it holds that path
typedef struct
{
    const char *name;
    const char *path[ICONS_PATHS];
    const float *fill;
    unsigned int fills;
    int cog;
    const float *box;
    const char *filled;
} IconShape;

// The shapes of the icons follow. Each path is in the path language of SVG, on the square of sixteen units or on a box
// of its own. Only the eye of the wordmark has a box of its own

// the eye of the wordmark, the line art of the page. Each stroke is the center line of one line of the drawing. The
// iris is its one filled shape, in the own units of the drawing within its box
static const char s_logo_strokes[] =
    "M164.8 30.5L164.2 32.8L164.5 65M136.5 42.2L140.5 68M191.5 42.8L188.5 63L188 67L188.2 68.2"
    "M113.2 55.2L113.8 58.2L119.8 74.8M215.5 55.8L208.5 75M231.5 71.2L225.7 82.2L224.5 83.5"
    "M96.8 71.5L103.1 82.8L103.2 84.2M83.8 87.2L89 93.8M244.8 87.2L239.2 93.8M256.2 101.2L252.8 105.2"
    "M72.8 102L75.8 105.5M164.8 106L164.5 107.5"
    "M164.5 107.5L162.4 109.2L141 146.5L140.6 148.2L141.3 149.3L147.8 149.5L149.8 150"
    "M164.5 107.5L166.6 109.2L187.1 144.8L188.5 148.8M164.8 127L164.5 127.8"
    "M164.2 128L162.4 129.8L153.9 144.5L152.9 146.5L152.5 148.8"
    "M164.8 128L166.4 129.5L173.7 142L176.2 146.8L176.8 149M77.8 136.5L76.2 138.1L64.8 145.8L61 147.2"
    "M250.2 136.5L251.5 137.9L262 145L268.5 148.8"
    "M60.8 147L61.9 143.9L65.5 139.5L71 133.5L83.2 121.8L97.2 110.5L104.2 105.7L113 100.6L121 96.4L128 93.4L141.5 89.1"
    "L147.5 87.7L160 86L172 86L184 87.6L196.2 90.9L203.8 93.6L210 96.5L217.8 100.6L226 105.7L240.8 116.9L253.4 128.8"
    "L267.6 144.5L268.7 147L268.8 148.8"
    "M60.5 147.2L59.2 150.8M152.2 149L150 150M152.5 149L155 149.5L176.5 149.2"
    "M188.2 149L187 149.5L181.2 149.5L179.2 150M188.8 149L189.8 149.2M268.8 149L269 150.8"
    "M75.5 149.2L64.8 150.8L59.5 151M177 149.2L178.5 149.5L179 150M252.5 149.2L263.2 150.8L268.8 151"
    "M149.8 150.2L148.9 153.2L141.2 166.5L140.6 168.5L141.1 169.6L187.9 169.6L188.4 168.5L187.8 166.5L180.2 "
    "153.5L179.2 150.2"
    "M59.2 151.2L59.2 152.5L59.7 154L61.8 156.2M269 151.2L269.2 151.8M272.2 151.8L269.5 152"
    "M269.2 152.2L268.8 154M268.5 154.2L263 155.4L251.5 159.8M268.8 154.5L267.9 157.5L265.8 160.2"
    "M62.2 156.2L63.8 155.5L65.2 155.7L75.5 159.4L76.8 159.5M62 156.5L63 159.2L65 161.2"
    "M265.2 160.2L262.5 161.1L253.2 167.7L241 175.2L230 180.8L215.8 186.6L199 191.4L197.5 192.2"
    "M265.5 160.5L264.9 162.8L263.8 164.5L251.8 177.1L240.5 187.1L227.5 196.6L214.5 204.2L202.5 209.7L189 214L182.5 "
    "215.1L181 214.8"
    "M65.5 161.2L68.8 162.3L84.8 172.1L96.2 178.1L113.2 185.1L125.2 188.8L128.8 190.2"
    "M65.2 161.5L65.7 163.2L66.9 165.2L78.8 177.2L88.5 185.8L103 196.6L115.5 204L127.8 209.6L140.5 213.7L142.8 "
    "214.1L144.5 213.8"
    "M38.8 168.5L43.8 174L52.5 182.6L53.8 185M290 169L277.1 183.2L276 185.5M53.5 185.2L50 189.5"
    "M54 185.2L56.8 186.5L69.2 197.2L70.5 199.2M275.8 185.8L273 187.2L261.8 196.9L260.4 198.2L259.8 199.8"
    "M276 185.8L279.8 189.5M129 190.5L131 190.4L141.5 192.6L144.2 192"
    "M128.8 190.8L129.5 194.5L132.8 200.5L137.2 206L143.2 211L144.8 213.5"
    "M197 192.2L195.2 192.2L184.2 193.8L181 193.2"
    "M197.2 192.5L196.5 196L191.9 203.2L187.5 207.8L181.8 211.9L180 214.5M70.2 199.5L69.2 201.2L64 207.8"
    "M70.8 199.5L72.8 200.1L74.2 201.1L87 210L88.5 211.8"
    "M259.5 200L258 200.3L256.2 201.3L243 210.5L241.2 212.2M259.8 200L265.8 207.8M146 200.8L150 204.8"
    "M180.2 201L176.5 204.8M88.8 212L91.8 213L109 222.5M88.5 212.2L87.5 214.8L80.2 227.2"
    "M241 212.5L238.8 213.2L229 218.6L222.5 221.7L220.8 223.2M241.2 212.5L249.2 227.2"
    "M145 213.8L153.5 215.9L159.2 216.8L170.5 216.5L173.5 216.2L180 214.5"
    "M181.2 214.2L181.5 214L181.5 214.5M180 214.5L181 214.8"
    "M109.2 222.8L112 223.4L126 228.7L133.8 230.8L135.2 231.8M109 223L108.3 225.8L100.2 248.2"
    "M220.5 223.5L217.5 224L205 228.6L197 230.7L194.5 232M220.8 223.8L227.7 243.5L228.9 246.5L229.8 247.5"
    "M135.2 231.8L139 231.9L142 232.6L151.5 234L162.5 234.6L164.2 235.2M135.2 231.8L130.5 263.2"
    "M194.5 232L192.8 231.8L180.8 233.8L166.8 234.8L164.5 235.2M194.5 232L199 263"
    "M164.5 235.5L164.2 276.5L164.8 278.8";
static const char s_logo_iris[] = "M163 209.4L158.8 208.9L155.5 207.9L151.2 205.4L145.4 199.5L142.6 194.8L145.2 "
                                  "192.1L159 193.6L176.2 193.6L180.2 193.1"
                                  "L183.1 196L180.9 199.8L175.2 205.4L173 206.9L167.5 208.9L163 209.4Z";
static const float s_logo_box[4] = {36.8f, 28.5f, 255.2f, 252.2f};
// the eye's line in its units, as the page strokes it
#define ICONS_EYE_STROKE 2.2f

static const float s_more_dots[] = {3.5f, 8.0f, 1.2f, 8.0f, 8.0f, 1.2f, 12.5f, 8.0f, 1.2f};
static const float s_problems_dots[] = {8.0f, 11.1f, 0.9f};
static const float s_git_dots[] = {5.0f, 3.0f, 1.5f, 5.0f, 13.0f, 1.5f, 11.0f, 4.6f, 1.5f};
static const float s_rect_dots[] = {3.0f, 4.0f, 1.3f, 13.0f, 4.0f, 1.3f, 3.0f, 12.0f, 1.3f, 13.0f, 12.0f, 1.3f};
static const float s_render_dots[] = {10.6f, 6.1f, 1.1f};
static const float s_view_dots[] = {8.0f, 8.0f, 1.9f};
static const float s_tag_dots[] = {5.4f, 5.4f, 1.0f};

#define ICONS_BOX                                                                                                      \
    "M3.4 3h9.2A1.4 1.4 0 0 1 14 4.4v7.2a1.4 1.4 0 0 1-1.4 1.4H3.4A1.4 1.4 0 0 1 2 11.6V4.4A1.4 1.4 0 0 1 3.4 3z"
#define ICONS_LOCK_BODY "M4.6 7.4h6.8a.9.9 0 0 1 .9.9v4.6a.9.9 0 0 1-.9.9H4.6a.9.9 0 0 1-.9-.9V8.3a.9.9 0 0 1 .9-.9z"

#define ICONS_HAND_FINGERS                                                                                             \
    "M5 9.2V4.3a.95.95 0 0 1 1.9 0V8M6.9 7.6V3a.95.95 0 0 1 1.9 0v4.6M8.8 7.6V3.6a.95.95 0 0 1 1.9 0V8"
#define ICONS_HAND_PALM                                                                                                \
    "M10.7 8V5.2a.95.95 0 0 1 1.9 0v4.4a4.4 4.4 0 0 1-4.4 4.4c-1.6 0-2.7-.7-3.5-2L2.6 8.9a.95.95 0 0 1 1.6-1L5 9.2"

// the dots of the icons of the bones: the iris of the eye, and the particles
static const float s_bone_eye_dots[] = {8.0f, 8.0f, 2.0f};
static const float s_bone_particles[] = {5.0f, 4.0f,  1.0f, 8.5f,  2.8f,  1.0f, 3.0f, 7.2f,  1.0f,
                                         7.5f, 7.2f,  1.0f, 11.2f, 6.2f,  1.0f, 5.2f, 10.6f, 1.0f,
                                         9.5f, 10.6f, 1.0f, 12.8f, 10.0f, 1.0f, 7.8f, 13.2f, 1.0f};
static const IconShape s_shapes[] = {
    {"alert", {"M8 2.4L14.4 13.4H1.6z", "M8 6.2V9.8M8 11.5V11.7", NULL}, NULL, 0u, 0},
    {"angle", {"M13.4 12.6H2.6L10.6 3.4", "M9 12.6a5 5 0 0 0-1.7-5.4", NULL}, NULL, 0u, 0},
    {"bell", {"M4.2 11.2V7.6a3.8 3.8 0 0 1 7.6 0v3.6l1.2 1.4H3z", "M6.6 13.9a1.5 1.5 0 0 0 2.8 0", NULL}, NULL, 0u, 0},
    {"bone_arrowLeftRight",
     {NULL, NULL, NULL},
     NULL,
     0u,
     0,
     NULL,
     "M1.5 8L5.5 4V6.5H10.5V4L14.5 8L10.5 12V9.5H5.5V12z"},
    {"bone_arrowUpDown", {NULL, NULL, NULL}, NULL, 0u, 0, NULL, "M8 1.5L12 5.5H9.5V10.5H12L8 14.5L4 10.5H6.5V5.5H4z"},
    {"bone_arrows",
     {NULL, NULL, NULL},
     NULL,
     0u,
     0,
     NULL,
     "M8 1.5L11 5H8.8V7H7.2V5H5zM8 14.5L5 11H7.2V9H8.8V11H11zM1.5 8L5 5V7.2H6.6V8.8H5V11zM14.5 8L11 "
     "11V8.8H9.4V7.2H11V5z"},
    {"bone_arrowsB",
     {NULL, NULL, NULL},
     NULL,
     0u,
     0,
     NULL,
     "M8 1.5L10.8 4.5H9V7H11.5V5.2L14.5 8L11.5 10.8V9H9V11.5H10.8L8 14.5L5.2 11.5H7V9H4.5V10.8L1.5 8L4.5 "
     "5.2V7H7V4.5H5.2z"},
    {"bone_asterisk", {"M8 2.5v11M3.2 5.2l9.6 5.6M12.8 5.2l-9.6 5.6", NULL, NULL}, NULL, 0u, 0},
    {"bone_bone", {NULL, NULL, NULL}, NULL, 0u, 0, NULL, "M2.5 9.8L14 2.5L6.8 13.5H2.5z"},
    {"bone_circle", {"M8 2.5a5.5 5.5 0 1 1 0 11a5.5 5.5 0 0 1 0-11z", "M8 2.5v4", NULL}, NULL, 0u, 0},
    {"bone_diamond", {"M8 2L14 8L8 14L2 8z", "M8 2v4", NULL}, NULL, 0u, 0},
    {"bone_diamondB",
     {"M4.5 3H11.5L14.5 6.5L8 13.5L1.5 6.5z", "M1.5 6.5H14.5M5.2 6.5L8 13.5L10.8 6.5", NULL},
     NULL,
     0u,
     0},
    {"bone_eye",
     {"M1.5 8C3.5 4.6 5.7 3.5 8 3.5S12.5 4.6 14.5 8C12.5 11.4 10.3 12.5 8 12.5S3.5 11.4 1.5 8z", NULL, NULL},
     s_bone_eye_dots,
     1u,
     0},
    {"bone_gear", {NULL, "M8 5.9a2.1 2.1 0 1 1 0 4.2a2.1 2.1 0 0 1 0-4.2z", NULL}, NULL, 0u, 1},
    {"bone_handLeft",
     {NULL, NULL, NULL},
     NULL,
     0u,
     0,
     NULL,
     "M4 8V4.5a.7.7 0 0 1 1.4 0V7.5h.5V3a.7.7 0 0 1 1.4 0v4.3h.5V2.7a.7.7 0 0 1 1.4 0v4.6h.5V3.8a.7.7 0 0 1 1.4 "
     "0V9l1.2-1.4a.8.8 0 0 1 1.3 1L11 12.2C10.2 13.6 9 14 7.6 14C5 14 4 12.4 4 10.4z"},
    {"bone_handRight",
     {NULL, NULL, NULL},
     NULL,
     0u,
     0,
     NULL,
     "M12 8V4.5a.7.7 0 0 0-1.4 0V7.5h-.5V3a.7.7 0 0 0-1.4 0v4.3h-.5V2.7a.7.7 0 0 0-1.4 0v4.6h-.5V3.8a.7.7 0 0 0-1.4 "
     "0V9l-1.2-1.4a.8.8 0 0 0-1.3 1L5 12.2C5.8 13.6 7 14 8.4 14C11 14 12 12.4 12 10.4z"},
    {"bone_ik",
     {"M8 3.5a4.5 4.5 0 1 1 0 9a4.5 4.5 0 0 1 0-9z", "M8 1.5v4M8 10.5v4M1.5 8h4M10.5 8h4", NULL},
     NULL,
     0u,
     0},
    {"bone_mouth",
     {"M1.5 8C4 5 6 4.6 8 5.6C10 4.6 12 5 14.5 8C12 11.5 10 12 8 12S4 11.5 1.5 8z", "M3.5 8.2C6 8.9 10 8.9 12.5 8.2",
      NULL},
     NULL,
     0u,
     0},
    {"bone_muzzleFlash",
     {NULL, NULL, NULL},
     NULL,
     0u,
     0,
     NULL,
     "M14.5 8L9.5 10.5H6L7 12.8L4.5 11.5L4 13.8L2.5 11L2 8L2.5 5L4 2.2L4.5 4.5L7 3.2L6 5.5H9.5z"},
    {"bone_particles", {NULL, NULL, NULL}, s_bone_particles, 9u, 0},
    {"bone_romanII", {"M4.5 2.5h7M4.5 13.5h7", "M6.5 2.5v11M9.5 2.5v11", NULL}, NULL, 0u, 0},
    {"bone_spiral",
     {"M3 13.2C8 14.4 13.5 12 13.5 7.5A5 5 0 0 0 3.5 7.5A3.4 3.4 0 0 0 10.3 7.5A1.8 1.8 0 0 0 6.9 7.5", NULL, NULL},
     NULL,
     0u,
     0},
    {"bone_square", {"M2.5 2.5h11v11h-11z", "M8 2.5v4", NULL}, NULL, 0u, 0},
    {"bone_star",
     {NULL, NULL, NULL},
     NULL,
     0u,
     0,
     NULL,
     "M8 1.8L9.8 6.1L14.4 6.4L10.9 9.4L12 13.9L8 11.5L4 13.9L5.1 9.4L1.6 6.4L6.2 6.1z"},
    {"bone_triangle", {"M8 3L14 12.5H2z", "M8 3v4", NULL}, NULL, 0u, 0},
    {"bone_warning", {"M8 2.5a5.5 5.5 0 1 1 0 11a5.5 5.5 0 0 1 0-11z", "M4.2 11.8l7.6-7.6", NULL}, NULL, 0u, 0},
    {"check",
     {"M3.6 2.6h8.8a1 1 0 0 1 1 1v8.8a1 1 0 0 1-1 1H3.6a1 1 0 0 1-1-1V3.6a1 1 0 0 1 1-1z", "M5.4 8.3l1.9 1.9 3.5-4",
      NULL},
     NULL,
     0u,
     0},
    {"chevron", {"M6 4l4 4-4 4", NULL, NULL}, NULL, 0u, 0},
    {"close", {"M4.2 4.2l7.6 7.6M11.8 4.2l-7.6 7.6", NULL, NULL}, NULL, 0u, 0},
    {"collapse", {"M4.5 2.5L8 6l3.5-3.5M4.5 13.5L8 10l3.5 3.5", NULL, NULL}, NULL, 0u, 0},
    {"colors",
     {"M8 2.2a3.1 3.1 0 1 1 0 6.2a3.1 3.1 0 0 1 0-6.2z", "M5.3 7.2a3.1 3.1 0 1 1 0 6.2a3.1 3.1 0 0 1 0-6.2z",
      "M10.7 7.2a3.1 3.1 0 1 1 0 6.2a3.1 3.1 0 0 1 0-6.2z"},
     NULL,
     0u,
     0},
    {"commit", {"M1.5 8h4M10.5 8h4", "M8 5.4a2.6 2.6 0 1 1 0 5.2a2.6 2.6 0 0 1 0-5.2z", NULL}, NULL, 0u, 0},
    {"comms",
     {"M8 6.3a1.7 1.7 0 1 1 0 3.4a1.7 1.7 0 0 1 0-3.4z", "M8 6.3V3.6M6.5 8.9l-2.3 1.4M9.5 8.9l2.3 1.4",
      "M8 1.6a1 1 0 1 1 0 2a1 1 0 0 1 0-2zM3.3 10a1 1 0 1 1 0 2a1 1 0 0 1 0-2zM12.7 10a1 1 0 1 1 0 2a1 1 0 0 1 0-2z"},
     NULL,
     0u,
     0},
    {"containers", {"M2.5 5L8 2.5 13.5 5v6L8 13.5 2.5 11z", "M2.5 5L8 7.5 13.5 5M8 7.5v6", NULL}, NULL, 0u, 0},
    {"copy", {"M5.8 5.8h7.4v7.4H5.8z", "M10.2 5.8V2.8H2.8v7.4h3", NULL}, NULL, 0u, 0},
    {"database",
     {"M3 4.2C3 3 5.2 2 8 2s5 1 5 2.2-2.2 2.2-5 2.2-5-1-5-2.2z", "M3 4.2v7.6C3 13 5.2 14 8 14s5-1 5-2.2V4.2",
      "M3 8c0 1.2 2.2 2.2 5 2.2s5-1 5-2.2"},
     NULL,
     0u,
     0},
    {"debug", {"M8 1.8l5.4 3.1v6.2L8 14.2l-5.4-3.1V4.9z", "M6.7 5.9v4.2L10.1 8z", NULL}, NULL, 0u, 0},
    {"down", {"M4 6l4 4 4-4", NULL, NULL}, NULL, 0u, 0},
    {"expand", {"M4.5 6L8 2.5L11.5 6M4.5 10L8 13.5l3.5-3.5", NULL, NULL}, NULL, 0u, 0},
    {"eye", {s_logo_strokes, NULL, NULL}, NULL, 0u, 0, s_logo_box, s_logo_iris},
    {"filter", {"M2.2 3h11.6L9.4 8.4v4.4l-2.8 1.4V8.4z", NULL, NULL}, NULL, 0u, 0},
    {"first", {NULL, NULL, NULL}, NULL, 0u, 0, NULL, "M3 3h2v10H3zM13 3v10L5.6 8z"},
    {"folder",
     {"M2 4.6A1.6 1.6 0 0 1 3.6 3h2.8l1.6 1.6h4.4A1.6 1.6 0 0 1 14 6.2v5.2a1.6 1.6 0 0 1-1.6 1.6H3.6A1.6 1.6 0 0 1 2 "
      "11.4z",
      NULL, NULL},
     NULL,
     0u,
     0},
    {"gear", {NULL, "M8 5.9a2.1 2.1 0 1 1 0 4.2a2.1 2.1 0 0 1 0-4.2z", NULL}, NULL, 0u, 1},
    {"git", {"M5 3.6v8.8", "M5 10c0-2.6 6-2.2 6-5", NULL}, s_git_dots, 3u, 0},
    {"gizmos", {"M8 2a6 6 0 1 1 0 12a6 6 0 0 1 0-12z", "M2 8c0 1.6 2.7 2.6 6 2.6s6-1 6-2.6", NULL}, NULL, 0u, 0},
    {"grid", {ICONS_BOX, "M6 2.4v11.2M10 2.4v11.2", "M2.4 6h11.2M2.4 10h11.2"}, NULL, 0u, 0},
    {"hammer", {"M6.4 4.6 9.6 1.4l4.9 4.9-3.2 3.2z", "M8 6.2 2.2 12a1.1 1.1 0 0 0 1.6 1.6L9.6 7.8", NULL}, NULL, 0u, 0},
    {"hand", {ICONS_HAND_FINGERS, ICONS_HAND_PALM, NULL}, NULL, 0u, 0},
    {"hand_off", {ICONS_HAND_FINGERS, ICONS_HAND_PALM, "M2 2l12 12"}, NULL, 0u, 0},
    {"heart", {NULL, NULL, NULL}, NULL, 0u, 0, NULL, "M8 13.5 2.9 8.6a3.4 3.4 0 0 1 5.1-4.2 3.4 3.4 0 0 1 5.1 4.2z"},
    {"increment", {"M2.4 8h11.2", "M2.4 5.4v5.2M6.1 6.4v3.2M9.8 6.4v3.2M13.6 5.4v5.2", NULL}, NULL, 0u, 0},
    {"ingest",
     {"M8 2.2v7.3M5 6.6l3 3 3-3", "M2.5 10.2v1.9a1.4 1.4 0 0 0 1.4 1.4h8.2a1.4 1.4 0 0 0 1.4-1.4v-1.9", NULL},
     NULL,
     0u,
     0},
    {"last", {NULL, NULL, NULL}, NULL, 0u, 0, NULL, "M11 3h2v10h-2zM3 3v10l7.4-5z"},
    {"launch", {"M2.6 3.6 7 8l-4.4 4.4", "M8.4 3.6 12.8 8l-4.4 4.4", NULL}, NULL, 0u, 0},
    {"light",
     {"M8 5.2a2.8 2.8 0 1 1 0 5.6a2.8 2.8 0 0 1 0-5.6z", "M8 1.6v1.8M8 12.6v1.8M1.6 8h1.8M12.6 8h1.8",
      "M3.5 3.5l1.2 1.2M11.3 11.3l1.2 1.2M12.5 3.5l-1.2 1.2M4.7 11.3l-1.2 1.2"},
     NULL,
     0u,
     0},
    {"link",
     {"M6.8 9.2a2.4 2.4 0 0 0 3.4 0l2.2-2.2a2.4 2.4 0 0 0-3.4-3.4l-1 1",
      "M9.2 6.8a2.4 2.4 0 0 0-3.4 0L3.6 9a2.4 2.4 0 0 0 3.4 3.4l1-1", NULL},
     NULL,
     0u,
     0},
    {"lock", {ICONS_LOCK_BODY, "M5.9 7.4V5.6a2.1 2.1 0 0 1 4.2 0v1.8", NULL}, NULL, 0u, 0},
    {"magnet",
     {"M3.5 2.5v5.5a4.5 4.5 0 0 0 9 0V2.5h-3v5.5a1.5 1.5 0 0 1-3 0V2.5z", "M3.5 5.2h3M9.5 5.2h3", NULL},
     NULL,
     0u,
     0},
    {"maximize", {"M4 4h8v8H4z", NULL, NULL}, NULL, 0u, 0},
    {"minimize", {"M3.5 8h9", NULL, NULL}, NULL, 0u, 0},
    {"more", {NULL, NULL, NULL}, s_more_dots, 3u, 0},
    {"move",
     {"M8 1.8v12.4M1.8 8h12.4", "M6.2 3.6 8 1.8l1.8 1.8M6.2 12.4 8 14.2l1.8-1.8",
      "M3.6 6.2 1.8 8l1.8 1.8M12.4 6.2 14.2 8l-1.8 1.8"},
     NULL,
     0u,
     0},
    {"multiplier", {"M2.4 13.6V9h4.6v4.6z", "M9.4 2.6l4.2 4.2M13.6 2.6 9.4 6.8", NULL}, NULL, 0u, 0},
    {"mute", {"M2.4 6.2h2.4L8 3.4v9.2L4.8 9.8H2.4z", "M10.4 6.2l3.6 3.6M14 6.2l-3.6 3.6", NULL}, NULL, 0u, 0},
    {"next", {"M6 3.5 10.5 8 6 12.5", NULL, NULL}, NULL, 0u, 0},
    {"origin", {"M8 3v10M3 8h10", NULL, NULL}, NULL, 0u, 0},
    {"origin_held", {"M8 3v10M3 8h10", "M8 2a6 6 0 1 1 0 12A6 6 0 0 1 8 2z", NULL}, NULL, 0u, 0},
    {"paperclip",
     {"M12.9 7.4 7.7 12.6a3 3 0 0 1-4.2-4.2l5.3-5.3a2 2 0 0 1 2.8 2.8l-5.2 5.2a1 1 0 0 1-1.4-1.4l4.6-4.6", NULL, NULL},
     NULL,
     0u,
     0},
    {"path", {"M2.5 12.5C4.5 2.5 11.5 13.5 13.5 3.5", NULL, NULL}, NULL, 0u, 0},
    {"pause", {NULL, NULL, NULL}, NULL, 0u, 0, NULL, "M4 3h3v10H4zM9 3h3v10H9z"},
    {"pencil", {"M11 2.8l2.2 2.2-7.8 7.8-3 .8 .8-3zM9.6 4.2l2.2 2.2", NULL, NULL}, NULL, 0u, 0},
    {"pin", {"M5 2.4h6M6.4 2.4v4.4L4.2 9.6h7.6L9.6 6.8V2.4", "M8 9.6v4", NULL}, NULL, 0u, 0},
    {"pipeline", {"M1.5 6h3.2v4H1.5zM6.4 6h3.2v4H6.4zM11.3 6h3.2v4h-3.2z", "M4.7 8h1.7M9.6 8h1.7", NULL}, NULL, 0u, 0},
    {"play", {NULL, NULL, NULL}, NULL, 0u, 0, NULL, "M4 2.5v11L13 8z"},
    {"plugins",
     {"M3.25 4.75h2.5a1.5 1.5 0 1 1 3 0h2.5v2.5a1.5 1.5 0 1 1 0 3v2.5h-2.5a1.5 1.5 0 1 0-3 0h-2.5z", NULL, NULL},
     NULL,
     0u,
     0},
    {"plus", {"M8 3v10M3 8h10", NULL, NULL}, NULL, 0u, 0},
    {"pointer", {"M4 2.2v10.4l2.7-2.5 1.7 3.7 1.8-.8-1.7-3.6h3.7z", NULL, NULL}, NULL, 0u, 0},
    {"previous", {"M10 3.5 5.5 8l4.5 4.5", NULL, NULL}, NULL, 0u, 0},
    {"problems", {"M8 2a6 6 0 1 1 0 12A6 6 0 0 1 8 2z", "M8 4.9v3.8", NULL}, s_problems_dots, 1u, 0},
    {"profile", {"M2 13.5h12M3 10.5h8.5M4 7.5h5M5 4.5h2", NULL, NULL}, NULL, 0u, 0},
    {"program",
     {"M4.6 4.6h6.8v6.8H4.6z",
      "M6.6 2.2v2.4M9.4 2.2v2.4M6.6 11.4v2.4M9.4 11.4v2.4M2.2 6.6h2.4M2.2 9.4h2.4M11.4 6.6h2.4M11.4 9.4h2.4", NULL},
     NULL,
     0u,
     0},
    {"protocol",
     {"M3.5 2.5v11M12.5 2.5v11", "M3.5 5.5h7.4M9.4 4l1.5 1.5-1.5 1.5", "M12.5 10.5H5.1M6.6 9l-1.5 1.5 1.5 1.5"},
     NULL,
     0u,
     0},
    {"pull", {"M8 2.5v8M4.8 7.6 8 10.8l3.2-3.2", "M3 13.5h10", NULL}, NULL, 0u, 0},
    {"push", {"M8 13.5v-8M4.8 8.4 8 5.2l3.2 3.2", "M3 2.5h10", NULL}, NULL, 0u, 0},
    {"rect", {"M3 4h10v8H3z", NULL, NULL}, s_rect_dots, 4u, 0},
    {"references", {"M6 3.5h7.5M6 8h7.5M6 12.5h7.5", "M2.5 3.5h1M2.5 8h1M2.5 12.5h1", NULL}, NULL, 0u, 0},
    {"refresh", {"M13 8a5 5 0 1 1-1.5-3.6", "M13 2.4v3.2H9.8", NULL}, NULL, 0u, 0},
    {"render", {ICONS_BOX, "M2.4 11.4 6 7.8l2.6 2.6 1.6-1.6 3.4 3.4", NULL}, s_render_dots, 1u, 0},
    {"replace", {"M2.5 5.5h9M8.8 2.8l2.7 2.7-2.7 2.7", "M13.5 10.5h-9M7.2 7.8l-2.7 2.7 2.7 2.7", NULL}, NULL, 0u, 0},
    {"restore", {"M4 6h6v6H4z", "M6 6V4h6v6h-2", NULL}, NULL, 0u, 0},
    {"reverse", {NULL, NULL, NULL}, NULL, 0u, 0, NULL, "M12 2.5v11L3 8z"},
    {"review", {"M2.5 3h11v7.5H7.6l-3.1 2.6v-2.6h-2z", "M5 5.8h6M5 8h4", NULL}, NULL, 0u, 0},
    {"rotate", {"M13 8a5 5 0 1 1-1.5-3.6", "M13 2.4v3.2H9.8", "M8 7.9v.2"}, NULL, 0u, 0},
    {"ruler", {"M2 5h12v6H2z", "M5 5v2.6M8 5v3.6M11 5v2.6", NULL}, NULL, 0u, 0},
    {"run", {"M2 13.5h12", "M3.2 10.8 6.4 7.3l2.7 2.2 3.7-4.8", NULL}, NULL, 0u, 0},
    {"runs", {"M1.5 8.5h2.8l1.6-4.2 2.7 7.4 1.6-3.2h4.3", NULL, NULL}, NULL, 0u, 0},
    {"scale", {"M2.5 9h4.5v4.5H2.5z", "M8.5 7.5l5-5M9.8 2.5h3.7v3.7", NULL}, NULL, 0u, 0},
    {"scroll", {"M2.5 4h7M2.5 8h4M2.5 12h7", "M13.5 8H9M11 6L9 8l2 2", NULL}, NULL, 0u, 0},
    {"search", {"M6.8 2.4a4.4 4.4 0 1 1 0 8.8a4.4 4.4 0 0 1 0-8.8z", "M10 10l3.9 3.9", NULL}, NULL, 0u, 0},
    {"shear", {"M5.5 3.5h8L10.5 12.5h-8z", NULL, NULL}, NULL, 0u, 0},
    {"sim", {"M1.8 8.6C3.3 3.4 4.9 3.4 6.4 8.2s3.2 4.8 4.7.4c.9-2.6 2-3.4 3.1-2.6", NULL, NULL}, NULL, 0u, 0},
    {"skin",
     {"M5.6 2.5 2 4.6l1.5 2.8 1.6-.8v6.9h5.8V6.6l1.6.8L14 4.6l-3.6-2.1a2.4 2.4 0 0 1-4.8 0z", NULL, NULL},
     NULL,
     0u,
     0},
    {"slot", {"M8 3.4a4.6 4.6 0 1 1 0 9.2a4.6 4.6 0 0 1 0-9.2z", NULL, NULL}, NULL, 0u, 0},
    {"spring", {"M1.5 8H3.5L5 4 7.5 12 10 4 12 8H14.5", NULL, NULL}, NULL, 0u, 0},
    {"stage", {"M8 2.3 14 5.3 8 8.3 2 5.3z", "M2 8.1l6 3 6-3", "M2 10.9l6 3 6-3"}, NULL, 0u, 0},
    {"structure", {"M2.5 2.5h4v3h-4zM9.5 6.5h4v3h-4zM9.5 11h4v3h-4z", "M4.5 5.5v7h5M4.5 8h5", NULL}, NULL, 0u, 0},
    {"tag", {"M2.5 2.5h5l6 6-5 5-6-6z", NULL, NULL}, s_tag_dots, 1u, 0},
    {"terminal", {ICONS_BOX, "M5 6.4 7 8l-2 1.6M8.6 10h2.6", NULL}, NULL, 0u, 0},
    {"tests",
     {"M6.2 2h3.6", "M6.8 2v4.3L3.1 12.5A1 1 0 0 0 4 14h8a1 1 0 0 0 .9-1.5L9.2 6.3V2", "M4.7 10.4h6.6"},
     NULL,
     0u,
     0},
    {"transform", {"M8 2.2v11.6M2.2 8h11.6", "M8 4.4a3.6 3.6 0 1 1 0 7.2a3.6 3.6 0 0 1 0-7.2z", NULL}, NULL, 0u, 0},
    {"trash", {"M3 4.6h10M6.2 4.6V2.8h3.6v1.8", "M4.2 4.6l.6 8.8h6.4l.6-8.8", "M6.8 7v4M9.2 7v4"}, NULL, 0u, 0},
    {"undo", {"M5.5 4 2.5 7l3 3", "M2.8 7H10a3.5 3.5 0 0 1 0 7H7", NULL}, NULL, 0u, 0},
    {"unlock", {ICONS_LOCK_BODY, "M5.9 7.4V5.6a2.1 2.1 0 0 1 4-.9", NULL}, NULL, 0u, 0},
    {"view",
     {"M1.5 8C3.2 4.8 5.4 3.5 8 3.5s4.8 1.3 6.5 4.5c-1.7 3.2-3.9 4.5-6.5 4.5S3.2 11.2 1.5 8z", NULL, NULL},
     s_view_dots,
     1u,
     0},
    {"view_off",
     {"M1.5 8C3.2 4.8 5.4 3.5 8 3.5s4.8 1.3 6.5 4.5c-1.7 3.2-3.9 4.5-6.5 4.5S3.2 11.2 1.5 8z", "M2.5 13.5l11-11", NULL},
     NULL,
     0u,
     0},
    {"wrench",
     {"M10.8 2.2a3.2 3.2 0 0 0-3.9 4.3L2.4 11a1.5 1.5 0 0 0 2.1 2.1l4.5-4.5a3.2 3.2 0 0 0 4.3-3.9l-2 2-1.9-.6-.6-1.9z",
      NULL, NULL},
     NULL,
     0u,
     0},
};
#define ICONS_SHAPES ((unsigned int)(sizeof(s_shapes) / sizeof(s_shapes[0])))

// The pen that draws a path. It holds:
//   - the cover that it draws into, floats of 0 to 1 a pixel of the square, and the side of the square.
//   - the pixels of a unit, and the units where the box of the shape starts.
//   - the pixels from the top left of the square to the box.
//   - the half width of the line in pixels.
typedef struct
{
    float *cover;
    unsigned int side;
    float scale;
    float left;
    float top;
    float pad_x;
    float pad_y;
    float radius;
} Pen;

// The points and the contours of the outline of an icon at most. The longest path of an icon, the eye at its largest
// size, cuts into far fewer points
#define ICONS_POINTS 8192u
#define ICONS_CONTOURS 128u
// the bytes of the path of an icon at most
#define ICONS_PATH_BYTES 65536u
// the bytes of the name of an icon at most
#define ICONS_NAME 32u

// The outline that the pen draws now, and the crossings of its fill. One icon draws at a time, as the work parts of the
// block hold the cover of one icon
// The icon cache of the program. Each call of this file reads and writes it.
static Icons s_icons;
static VectorPoint s_points[ICONS_POINTS];
static unsigned int s_ends[ICONS_CONTOURS];
static unsigned char s_closed[ICONS_CONTOURS];
static VectorCrossing s_crossings[ICONS_POINTS];
static VectorCrossing s_crossings_scratch[ICONS_POINTS];

typedef struct
{
    const Pen *pen_read;
    float x;
    float y;
    const char *d;
    const char *name;
    unsigned int *index;
    const IconShape *shape;
    unsigned int size;
    float stroke;
    RasterMask *mask_bits;
    VectorOutline *outline;
    float *cover;
    unsigned int width;
    unsigned int height;
} IconsCtx;

// a place in units as pixels of the square across and down
EMBED_INLINE float pen_px(const IconsCtx *args)
{
    return ((args->x - args->pen_read->left) * args->pen_read->scale) + args->pen_read->pad_x;
}

EMBED_INLINE float pen_py(const IconsCtx *args)
{
    return ((args->y - args->pen_read->top) * args->pen_read->scale) + args->pen_read->pad_y;
}

// the outline of the icon, with no point and no contour
EMBED_INLINE VectorOutline icons_outline_empty(void)
{
    VectorOutline outline;
    outline.points = s_points;
    outline.points_room = ICONS_POINTS;
    outline.points_count = 0u;
    outline.ends = s_ends;
    outline.closed = s_closed;
    outline.contours_room = ICONS_CONTOURS;
    outline.contours_count = 0u;
    return outline;
}

// each point of `outline`, in the units of the shape, moved to its pixel of the square
EMBED_INLINE void icons_outline_placed(const IconsCtx *args)
{
    for (unsigned int at = 0u; at < args->outline->points_count; at += 1u)
    {
        VectorPoint *const point = &args->outline->points[at];
        const float x = EMBED_CALL(pen_px, IconsCtx, .pen_read = args->pen_read, .x = point->x);
        const float y = EMBED_CALL(pen_py, IconsCtx, .pen_read = args->pen_read, .y = point->y);
        point->x = x;
        point->y = y;
    }
}

// the path `d` read into `outline` in the pixels of the square. A path that the read refuses keeps each part before
// the refusal
EMBED_INLINE void icons_path_read(const IconsCtx *args)
{
    // a path of an icon is far shorter than an unsigned int counts
    const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = args->d, .cap = ICONS_PATH_BYTES});
    (void)EMBED_CALL(vector_path.read, VectorCfg, .text = args->d, .length = length, .pixels = args->pen_read->scale,
                     .outline = args->outline);
    EMBED_CALL(icons_outline_placed, IconsCtx, .pen_read = args->pen_read, .outline = args->outline);
}

// each line of each contour of `outline` drawn by the round pen, the half width of the line of the pen from it
EMBED_INLINE void icons_outline_stroked(const IconsCtx *args)
{
    const Pen *const pen = args->pen_read;
    unsigned int first = 0u;
    for (unsigned int contour = 0u; contour < args->outline->contours_count; contour += 1u)
    {
        const unsigned int end = args->outline->ends[contour];
        for (unsigned int at = first + 1u; at < end; at += 1u)
        {
            const VectorPoint *const from = &args->outline->points[at - 1u];
            const VectorPoint *const to = &args->outline->points[at];
            EMBED_CALL(vector_cover.capsule, VectorCfg, .cover = pen->cover, .width = pen->side, .height = pen->side,
                       .x0 = from->x, .y0 = from->y, .x1 = to->x, .y1 = to->y, .radius = pen->radius);
        }
        first = end;
    }
}

// The outline `outline` filled on `cover`, `width` by `height`, by the rule nonzero. The row counts lie in the work
// part of the block for a fill, one fill at a time
EMBED_INLINE void icons_outline_filled(const IconsCtx *args)
{
    unsigned char *const counts =
        EMBED_CALL(block_part.span, BlockPartCfg, .part = BLOCK_FILL_WORK, .bytes = args->width);
    if (counts == NULL)
    {
        return;
    }
    EMBED_CALL(vector_cover.fill, VectorCfg, .outline_read = args->outline, .rule = VECTOR_NONZERO,
               .cover = args->cover, .width = args->width, .height = args->height, .counts = counts,
               .crossings = s_crossings, .scratch = s_crossings_scratch);
}

void icons_polygon_fill(const IconsCoverCfg *args)
{
    if (args->corners < 3u)
    {
        return;
    }
    VectorOutline outline = icons_outline_empty();
    const unsigned int saved = (args->corners < ICONS_POINTS) ? args->corners : ICONS_POINTS;
    for (unsigned int at = 0u; at < saved; at += 1u)
    {
        s_points[at].x = args->corner[at * 2u];
        s_points[at].y = args->corner[(at * 2u) + 1u];
    }
    outline.points_count = saved;
    s_ends[0] = saved;
    s_closed[0] = 1u;
    outline.contours_count = 1u;
    EMBED_CALL(icons_outline_filled, IconsCtx, .outline = &outline, .cover = args->cover, .width = args->width,
               .height = args->height);
}

// The cog drawn: eight teeth around a wheel, each tooth's top a little narrower than its root. The outline holds the
// corners of the teeth, in units, and their line back to the first
EMBED_INLINE void pen_cog(const IconsCtx *args)
{
    const float outer = 6.6f;
    const float inner = 4.9f;
    const float step = (2.0f * 3.14159265f) / 8.0f;
    VectorOutline *const outline = args->outline;
    const unsigned int first = outline->points_count;
    for (unsigned int tooth = 0u; tooth < 8u; tooth += 1u)
    {
        const float middle = (float)tooth * step;
        const float turns[4] = {middle - (step * 0.32f), middle - (step * 0.18f), middle + (step * 0.18f),
                                middle + (step * 0.32f)};
        const float radii[4] = {inner, outer, outer, inner};
        for (unsigned int corner = 0u; corner < 4u; corner += 1u)
        {
            outline->points[outline->points_count].x = 8.0f + (radii[corner] * arith_cos_f32(turns[corner]));
            outline->points[outline->points_count].y = 8.0f + (radii[corner] * arith_sin_f32(turns[corner]));
            outline->points_count += 1u;
        }
    }
    outline->points[outline->points_count] = outline->points[first];
    outline->points_count += 1u;
    outline->ends[outline->contours_count] = outline->points_count;
    outline->closed[outline->contours_count] = 1u;
    outline->contours_count += 1u;
    EMBED_CALL(icons_outline_placed, IconsCtx, .pen_read = args->pen_read, .outline = outline);
}

// the shape named `name`, or NULL. The table is in the byte order of the names, and the search halves it
EMBED_INLINE const IconShape *icons_shape(const IconsCtx *args)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = ICONS_NAME);
    unsigned int low = 0u;
    unsigned int high = ICONS_SHAPES;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        // The compare goes to the end of the shorter name, its zero with it, since no zero stops it. The names differ
        // first at `apart`, and the bytes there give the order
        const size_t other = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_shapes[middle].name, .cap = ICONS_NAME);
        const size_t reach = ((length < other) ? length : other) + 1u;
        const size_t apart =
            EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = args->name, .other = s_shapes[middle].name, .cap = reach);
        // Explicit casts read the two bytes as their code points
        const int order =
            (apart >= reach) ? 0
                             : (int)(unsigned char)args->name[apart] - (int)(unsigned char)s_shapes[middle].name[apart];
        if (order == 0)
        {
            *args->index = middle;
            return &s_shapes[middle];
        }
        if (order < 0)
        {
            high = middle;
        }
        else
        {
            low = middle + 1u;
        }
    }
    return NULL;
}

int icon_exists(const IconsCfg *args)
{
    unsigned int index = 0u;
    return EMBED_CALL(icons_shape, IconsCtx, .name = args->name, .index = &index) != NULL;
}

void icons_init(const IconsCfg *args)
{
    (void)args;
    memor.set(&(MemoriaCfg){.dst = &s_icons, .val = 0, .bytes = sizeof(s_icons)});
    s_icons.ready = 1;
}

int icons_ready(const IconsCfg *args)
{
    (void)args;
    return s_icons.ready;
}

void icons_end(const IconsCfg *args)
{
    (void)args;
    for (unsigned int at = 0u; at < ICON_CACHE_ENTRIES; at += 1u)
    {
        if (s_icons.entry[at].used)
        {
            s_icons.entry[at].mask_bits.cover = NULL;
            s_icons.entry[at].used = 0;
        }
    }
    s_icons.count = 0u;
    s_icons.ready = 0;
}

// the shape `index`, drawn at `size` with its line `stroke` wide into `mask`, with the cover in a cell of its own. The
// result is 1, or 0 where the call cannot take a cell
EMBED_INLINE int icons_draw(const IconsCtx *args)
{
    const unsigned long long pixels = (unsigned long long)args->size * args->size;
    // the coverage floats lie in the icons' work part of the block, one icon's at a time
    float *const floats = (float *)(void *)EMBED_CALL(block_part.span, BlockPartCfg, .part = BLOCK_ICON_WORK,
                                                      .bytes = pixels * sizeof(*floats));
    // the cover comes from the covers ring of the block. The cache empties that ring before it as it fills
    unsigned char *const cover = EMBED_CALL(block_part.take, BlockPartCfg, .part = BLOCK_ICON_COVERS,
                                            .cursor = &s_icons.covers_used, .bytes = pixels);
    if ((floats == NULL) || (cover == NULL))
    {
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = floats, .val = 0, .bytes = pixels * sizeof(*floats)});
    Pen pen;
    memor.set(&(MemoriaCfg){.dst = &pen, .val = 0, .bytes = sizeof(pen)});
    pen.cover = floats;
    pen.side = args->size;
    // a shape on its own box fits the square by the longer side of the box, centered along its shorter side. A shape
    // on no box of its own is on the square of the icon
    static const float s_square[4] = {0.0f, 0.0f, ICON_UNITS, ICON_UNITS};
    const float *const box = (args->shape->box != NULL) ? args->shape->box : s_square;
    const float box_width = box[2];
    const float box_height = box[3];
    const float longer = (box_width > box_height) ? box_width : box_height;
    pen.scale = (float)args->size / longer;
    pen.left = box[0];
    pen.top = box[1];
    pen.pad_x = (longer - box_width) * pen.scale / 2.0f;
    pen.pad_y = (longer - box_height) * pen.scale / 2.0f;
    pen.radius = args->stroke / 2.0f;
    // each outline draws as the call makes it, and the next takes its room
    if (args->shape->cog)
    {
        VectorOutline cog = icons_outline_empty();
        EMBED_CALL(pen_cog, IconsCtx, .pen_read = &pen, .outline = &cog);
        EMBED_CALL(icons_outline_stroked, IconsCtx, .pen_read = &pen, .outline = &cog);
    }
    for (unsigned int part = 0u; part < ICONS_PATHS; part += 1u)
    {
        if (args->shape->path[part] != NULL)
        {
            VectorOutline path = icons_outline_empty();
            EMBED_CALL(icons_path_read, IconsCtx, .pen_read = &pen, .d = args->shape->path[part], .outline = &path);
            EMBED_CALL(icons_outline_stroked, IconsCtx, .pen_read = &pen, .outline = &path);
        }
    }
    for (unsigned int dot = 0u; dot < args->shape->fills; dot += 1u)
    {
        const float *const fill = &args->shape->fill[dot * 3u];
        const float x = EMBED_CALL(pen_px, IconsCtx, .pen_read = &pen, .x = fill[0]);
        const float y = EMBED_CALL(pen_py, IconsCtx, .pen_read = &pen, .y = fill[1]);
        EMBED_CALL(vector_cover.capsule, VectorCfg, .cover = pen.cover, .width = pen.side, .height = pen.side, .x0 = x,
                   .y0 = y, .x1 = x, .y1 = y, .radius = fill[2] * pen.scale);
    }
    if (args->shape->filled != NULL)
    {
        VectorOutline filled = icons_outline_empty();
        EMBED_CALL(icons_path_read, IconsCtx, .pen_read = &pen, .d = args->shape->filled, .outline = &filled);
        EMBED_CALL(icons_outline_filled, IconsCtx, .outline = &filled, .cover = pen.cover, .width = pen.side,
                   .height = pen.side);
    }
    for (unsigned long long at = 0ULL; at < pixels; at += 1ULL)
    {
        // a coverage from 0 to 1 by 255, rounded, is a byte
        cover[at] = (unsigned char)((floats[at] * 255.0f) + 0.5f);
    }
    args->mask_bits->width = args->size;
    args->mask_bits->height = args->size;
    args->mask_bits->left = 0;
    args->mask_bits->top = 0;
    args->mask_bits->cover = cover;
    return 1;
}

const RasterMask *icon_get(const IconsCfg *args)
{
    unsigned int size = args->size;
    float stroke = args->stroke;
    unsigned int index = 0u;
    const IconShape *const shape = EMBED_CALL(icons_shape, IconsCtx, .name = args->name, .index = &index);
    if ((shape == NULL) || (size == 0u))
    {
        return NULL;
    }
    for (unsigned int at = 0u; at < ICON_CACHE_ENTRIES; at += 1u)
    {
        const IconCacheEntry *const entry = &s_icons.entry[at];
        if (entry->used && (entry->icon == index) && (entry->size == size) && (entry->stroke == stroke))
        {
            return &entry->mask_bits;
        }
    }
    // where the cache is full of entries, or its covers ring has no room for this one, the call first empties it
    if ((s_icons.count >= ICON_CACHE_ENTRIES) || (s_icons.covers_used + ((unsigned long long)size * size) >
                                                  EMBED_CALL(window_block_size.raster_bytes, BlockSizeCfg)))
    {
        for (unsigned int at = 0u; at < ICON_CACHE_ENTRIES; at += 1u)
        {
            if (s_icons.entry[at].used)
            {
                s_icons.entry[at].mask_bits.cover = NULL;
                s_icons.entry[at].used = 0;
            }
        }
        s_icons.count = 0u;
        s_icons.covers_used = 0ULL;
    }
    IconCacheEntry *const entry = &s_icons.entry[s_icons.count];
    if (!EMBED_CALL(icons_draw, IconsCtx, .shape = shape, .size = size, .stroke = stroke,
                    .mask_bits = &entry->mask_bits))
    {
        return NULL;
    }
    entry->used = 1;
    entry->icon = index;
    entry->size = size;
    entry->stroke = stroke;
    s_icons.count += 1u;
    return &entry->mask_bits;
}
