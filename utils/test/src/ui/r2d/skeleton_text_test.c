// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_text_test.c: the check of the skeleton that r2d keeps. Two uses of one text get the same tables. A text that
// changes gives its new values. A use inside a use gets the skeleton of its own text, and the first use keeps its own.
// A text that is no skeleton makes no call
#include "../../../../../includes/develop/editor/document.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_text.h"
#include "../cli/cli_check.h"

// the check has no window that says a reason
void r2d_said(const R2dCfg *args)
{
    (void)args;
}

int r2d_refused(const R2dCfg *args)
{
    (void)args;
    return 1;
}

#define CHECK_ONE "check:one.skeleton"
#define CHECK_OTHER "check:other.skeleton"

static const char s_one[] = "skeleton a\nbone b x 1\nevent e string \"left foot\"\n";
static const char s_changed[] = "; a line before\nskeleton a\nbone b x 2\nbone b.c\nevent e string right\n";
static const char s_other[] = "skeleton o\nbone o x 9\n";
static const char s_refused[] = "bone b\n";

// what a use saw: its calls, the table of the bones with their count, and the x of the first. Then whether the string
// of the event is `string`. `inside` is a text for a use inside the use, NULL for none
typedef struct
{
    unsigned int calls;
    const Reddo2dBone *bones;
    unsigned int count;
    double x;
    const char *string;
    int same;
    const char *inside;
    int whole;
} CheckSeen;

static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 256u);
}

static void stored(const char *key, const char *text)
{
    EditorShape shape;
    cli_check(EMBED_CALL(document_text.store, DocumentTextCfg, .key = key, .text = text, .size = length_of(text),
                         .shape = &shape),
              "the store takes the text of the check");
}

static void seen_used(const Reddo2dSkeleton *skeleton, void *context)
{
    CheckSeen *const seen = (CheckSeen *)context;
    seen->calls += 1u;
    seen->bones = skeleton->bones;
    seen->count = skeleton->count.bones;
    seen->x = skeleton->bones[0].value[REDDO2D_BONE_X];
    if (seen->inside != NULL)
    {
        CheckSeen inner = {0};
        skeleton_text_used(&(SkeletonTextCfg){.key = seen->inside, .use = seen_used, .context = &inner});
        const int other = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = seen->inside, .other = CHECK_OTHER, .cap = 64u);
        seen->whole = (inner.calls == 1u) && (inner.x == (other ? 9.0 : seen->x)) &&
                      ((inner.bones != seen->bones) == (other != 0)) &&
                      (skeleton->bones[0].value[REDDO2D_BONE_X] == seen->x) && (skeleton->count.bones == seen->count);
    }
    if (seen->string != NULL)
    {
        // the text of the skeleton is there for the whole use, after a use inside it too
        const unsigned int *const text = skeleton->events[0].text;
        seen->same = (text[1] == length_of(seen->string)) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = skeleton->strings + text[0], .other = seen->string,
                                 .bytes = text[1]) == 0);
    }
}

static CheckSeen seen_of(const char *key, const char *string, const char *inside)
{
    CheckSeen seen = {.string = string, .inside = inside};
    skeleton_text_used(&(SkeletonTextCfg){.key = key, .use = seen_used, .context = &seen});
    return seen;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    stored(CHECK_ONE, s_one);
    stored(CHECK_OTHER, s_other);
    const CheckSeen first = seen_of(CHECK_ONE, "left foot", NULL);
    const CheckSeen second = seen_of(CHECK_ONE, "left foot", NULL);
    cli_check((first.calls == 1u) && (first.x == 1.0) && first.same, "the first use reads the text");
    cli_check((second.calls == 1u) && (second.bones == first.bones) && (second.x == 1.0) && second.same,
              "a later use gets the same skeleton, with its text");
    const CheckSeen nested = seen_of(CHECK_ONE, "left foot", CHECK_ONE);
    cli_check(nested.whole && nested.same, "a use inside a use of the same text gets the same skeleton");
    const CheckSeen across = seen_of(CHECK_ONE, "left foot", CHECK_OTHER);
    cli_check(across.whole && across.same, "a use of another text inside a use leaves the first skeleton whole");
    stored(CHECK_ONE, s_changed);
    const CheckSeen changed = seen_of(CHECK_ONE, "right", NULL);
    cli_check((changed.calls == 1u) && (changed.x == 2.0) && (changed.count == 2u) && changed.same,
              "a text that changes gives its new skeleton");
    R2dSkeletonRun run = {.line = 0u};
    CheckSeen ran = {0};
    skeleton_text_used(&(SkeletonTextCfg){.key = CHECK_ONE, .use = seen_used, .context = &ran, .run = &run});
    cli_check((ran.calls == 1u) && (run.length == length_of(s_changed)) && (run.owner != NULL),
              "a run takes the text and the owner");
    // the setup of a text goes up to the first animation with no statement of the setup after it
    static const char s_split[] = "skeleton a\nbone b x 1\nanimation one\nend\n"
                                  "bone b.late x 3\nanimation two\nend\n";
    stored(CHECK_ONE, s_split);
    (void)seen_of(CHECK_ONE, NULL, NULL);
    R2dSkeletonRun setup = {.line = 0u};
    CheckSeen half = {0};
    skeleton_text_used(
        &(SkeletonTextCfg){.key = CHECK_ONE, .use = seen_used, .context = &half, .run = &setup, .setup = 1});
    const size_t front = sizeof(s_split) - sizeof("animation two\nend\n");
    cli_check((half.calls == 1u) && (half.count == 2u) && (setup.length == front) && (setup.past == 6u),
              "a run of the setup has each statement of the setup, and ends with a line end");
    stored(CHECK_ONE, s_refused);
    cli_check((seen_of(CHECK_ONE, NULL, NULL).calls == 0u) && (seen_of(CHECK_ONE, NULL, NULL).calls == 0u),
              "a text that is no skeleton makes no call");
    stored(CHECK_ONE, s_one);
    cli_check(seen_of(CHECK_ONE, "left foot", NULL).same, "a text that reads again gives its skeleton again");
    EMBED_CALL(editor_document.release, DocumentCfg, .key = CHECK_ONE);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = CHECK_OTHER);
    cli_check(seen_of(CHECK_ONE, NULL, NULL).calls == 0u, "a view that is not there makes no call");
    return cli_on_check();
}
