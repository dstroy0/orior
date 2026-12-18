// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_internal.h: what the sources of the read of a game share. That is the state of the read, and the reads of
// the statements of the first walk. Then it is the reads of the lines that name an object. The sources of the game
// alone include this (game.c, game_statement.c, game_rule.c)
#ifndef REDDO2D_GAME_INTERNAL_H
#define REDDO2D_GAME_INTERNAL_H
#include "game.h"
#include "statement.h"

// the bits of `given` hold one value each
_Static_assert(REDDO2D_OBJECT_VALUES <= 32u, "the values of an object must fit the bits of `given`");

// The state of the first walk: the game, the text of the file, the line, and whether the head came
typedef struct
{
    Reddo2dGame *game;
    const char *text;
    unsigned int line;
    int headed;
} GameRead;

// The statements of the top of a game. A line whose first word is none of them is a rule
#define GAME_STATEMENT_GAME 0u
#define GAME_STATEMENT_VIEW 1u
#define GAME_STATEMENT_SPEED 2u
#define GAME_STATEMENT_ATLAS 3u
#define GAME_STATEMENT_MAP 4u
#define GAME_STATEMENT_OBJECT 5u
#define GAME_STATEMENT_VARIABLE 6u
#define GAME_STATEMENT_INSTANCE 7u
#define GAME_STATEMENT_FONT 8u
#define GAME_STATEMENT_SOUND 9u
#define GAME_STATEMENTS 10u

// the words of the statements, in the order of their codes (game_statement.c)
extern const StatementWords g_game_statements;

// The statement of the words of one line of the first walk, which begins at `at` in the text. The answer is
// REDDO2D_READ, or a refusal of game_format.md (game_statement.c)
unsigned int game_statement_read(GameRead *read, const StatementWord *words, unsigned int count, unsigned int at);
// The object of each variable and each instance found, the parent of each object, and the values that each object
// takes from its parent. Then the variables of each object, those of its parents first. The answer is REDDO2D_READ,
// or a refusal at the line in `line_out`. The text is the `length` bytes at `text` (game_statement.c)
unsigned int game_objects_resolved(Reddo2dGame *game, const char *text, unsigned int length, const CellOwner *owner,
                                   unsigned int *line_out);
// The rule of the line at the place `at` of the `length` bytes at `text`, read into `rule`. The answer is
// REDDO2D_READ, or a refusal of game_format.md (game_rule.c)
unsigned int game_rule_read(const Reddo2dGame *game, const char *text, unsigned int length, unsigned int at,
                            Reddo2dRule *rule);
// The code of the variable that the world keeps and whose name is the word, REDDO2D_NONE where none (game_rule.c)
unsigned int game_variable_kept(StatementWord word);
// whether the rows of the verbs are in the order of their bytes: 1, or 0 (game_rule.c)
int game_verbs_sorted(void);
// the terminated text as a word (game_rule.c)
StatementWord game_word(const char *text);
// the place of the thing of the kind `kind` that the terminated `name` names, REDDO2D_NONE where none (game_rule.c)
unsigned int game_named(const Reddo2dGame *game, const char *name, unsigned int kind);
// The values of the action of the game of the chain `chain` of the rule `rule` into `action`, whose verb the read
// found. The answer is REDDO2D_READ, or a refusal (game_world.c)
unsigned int game_world_read(const Reddo2dGame *game, const Reddo2dRule *rule, const Reddo2dChain *chain,
                             Reddo2dAction *action);
// The source of the terminated `word` of the rule `rule` into `action`: `self.<variable>`, `other.<variable>` in a
// collision, or `<object>.<variable>`. The answer is REDDO2D_NONE for a word that names no source, and the source is
// then a number. Else it is REDDO2D_READ, or a refusal for a variable that is not there or is a count or a sprite
// (game_rule.c)
unsigned int game_source_read(const Reddo2dGame *game, const Reddo2dRule *rule, const char *word,
                              Reddo2dAction *action);
// The amount and the corners of a `draw_healthbar` of the rule `rule`, from the chain `chain` into `action`. The answer
// is REDDO2D_READ, or a refusal (game_world.c)
unsigned int game_healthbar_read(const Reddo2dGame *game, const Reddo2dRule *rule, const Reddo2dChain *chain,
                                 Reddo2dAction *action);
// The variable of the star `star` of an instance of the object `object` into `variable`. The answer is REDDO2D_READ,
// or REDDO2D_NAME_UNKNOWN (game_rule.c)
unsigned int game_variable_found(const Reddo2dGame *game, unsigned int object, const char *star,
                                 unsigned int *variable);
// The text and the place of a `draw_text` of the rule `rule`, from the chain `chain` into `action`. The answer is
// REDDO2D_READ, or a refusal (game_world.c)
unsigned int game_text_read(const Reddo2dGame *game, const Reddo2dRule *rule, const Reddo2dChain *chain,
                            Reddo2dAction *action);

#endif
