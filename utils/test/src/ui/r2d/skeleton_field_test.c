// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_field_test.c: the check of the fields that take a typed text, with no editor
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_editor.h"
#include "../../../../../ui/r2d/skeleton/skeleton_field.h"
#include "../cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static char s_text[R2D_SKELETON_FIELD_LONG];

// 1 where the field `field` has the owner `owner` and the place `at`
static int owns(unsigned int field, unsigned int owner, unsigned int at)
{
    const R2dSkeletonFieldOwner own = EMBED_CALL(r2d_skeleton_field_rule.owner, R2dSkeletonFieldCfg, .field = field);
    return (own.owner == owner) && (own.at == at);
}

// the text `text` typed into the field `field` after `kept` bytes: the new length, REDDO2D_NONE for a refusal
static unsigned int typed(unsigned int field, const char *text, unsigned int kept)
{
    return EMBED_CALL(r2d_skeleton_field_rule.put, R2dSkeletonFieldCfg, .field = field, .text = text,
                      .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 64u), .kept = kept,
                      .digits = 6u, .text_out = s_text);
}

static R2dSkeletonFieldStep stepped(const char *key)
{
    return EMBED_CALL(r2d_skeleton_field_rule.stepped, R2dSkeletonFieldCfg, .text = key);
}

static void owners_checked(void)
{
    cli_check(owns(R2D_SKELETON_FIELD_END, R2D_SKELETON_FIELD_OF_BAR, 2u), "Loop End belongs to the bar");
    cli_check(owns(R2D_SKELETON_FIELD_VALUES, R2D_SKELETON_FIELD_OF_VALUE, 0u), "a tool has its fields after the bar");
    cli_check(owns(R2D_SKELETON_FIELD_REPLACE, R2D_SKELETON_FIELD_OF_REPLACE, 1u),
              "Find and Replace belong to one pane");
    cli_check(owns(R2D_SKELETON_FIELD_CONSTRAINT + 3u, R2D_SKELETON_FIELD_OF_CONSTRAINT, 3u),
              "a row of a constraint has its place");
    cli_check(owns(R2D_SKELETON_SLIDER(2u, 5u), R2D_SKELETON_FIELD_OF_SLIDER, (2u * R2D_SKELETON_PANE_SLIDERS) + 5u),
              "a slider has its place over each pane");
}

static void typed_checked(void)
{
    cli_check((typed(R2D_SKELETON_FIELD_FRAME, "12.5", 0u) == 4u) && (s_text[2] == '.'),
              "a frame can stand between two frames");
    cli_check(typed(R2D_SKELETON_FIELD_START, "1.5", 0u) == REDDO2D_NONE, "Loop Start is a whole frame");
    cli_check(typed(R2D_SKELETON_FIELD_VALUES, "*2", 1u) == 3u, "a tool takes an act before its number");
    cli_check((typed(R2D_SKELETON_FIELD_VALUES, "clamp(v, 0, 10) += 2", 0u) == 20u) &&
                  (typed(R2D_SKELETON_FIELD_VALUES, "2^3", 0u) == REDDO2D_NONE) &&
                  (typed(R2D_SKELETON_FIELD_VALUES, "2;", 0u) == REDDO2D_NONE) &&
                  (typed(R2D_SKELETON_FIELD_VALUES, "2", R2D_SKELETON_MATH_BYTES - 1u) == REDDO2D_NONE),
              "a tool takes the bytes of math alone, up to the length of a text with math");
    cli_check(typed(R2D_SKELETON_FIELD_COLOR, "ff00", 4u) == REDDO2D_NONE, "a color has no room past its digits");
    cli_check(typed(R2D_SKELETON_FIELD_COLOR, "g", 0u) == REDDO2D_NONE, "a color takes hex digits alone");
    cli_check((typed(R2D_SKELETON_FIELD_RENAME, "left\"arm", 0u) == REDDO2D_NONE) &&
                  (typed(R2D_SKELETON_FIELD_RENAME, "left arm", 0u) == 8u) &&
                  (typed(R2D_SKELETON_FIELD_SEARCH, "left arm", 0u) == 8u),
              "a name can have a blank and no quote, and a search can have a blank");
    // a letter of two bytes after one of one byte
    static const char s_word[4] = "a\xc3\xa9";
    cli_check(EMBED_CALL(r2d_skeleton_field_rule.erased, R2dSkeletonFieldCfg, .text = s_word, .kept = 3u) == 1u,
              "Backspace takes a whole character");
    cli_check(EMBED_CALL(r2d_skeleton_field_rule.erased, R2dSkeletonFieldCfg, .text = s_word, .kept = 0u) == 0u,
              "Backspace in an empty field does nothing");
}

static void steps_checked(void)
{
    cli_check((stepped("Up").steps == 1.0f) && (stepped("Shift+Down").steps == -1.0f) && stepped("Shift+Down").fine,
              "Up and Down step a number, and Shift makes the step smaller");
    cli_check(stepped("Left").steps == 0.0f, "another key is no step");
    cli_check(EMBED_CALL(r2d_skeleton_field_rule.steps, R2dSkeletonFieldCfg, .field = R2D_SKELETON_FIELD_LENGTH) &&
                  !EMBED_CALL(r2d_skeleton_field_rule.steps, R2dSkeletonFieldCfg, .field = R2D_SKELETON_FIELD_COLOR) &&
                  !EMBED_CALL(r2d_skeleton_field_rule.steps, R2dSkeletonFieldCfg, .field = R2D_SKELETON_FIELD_FRAME),
              "a length has steps, and a color and a frame have none");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    owners_checked();
    typed_checked();
    steps_checked();
    return cli_on_check();
}
