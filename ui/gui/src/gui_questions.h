// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_questions.h: the questions that the program asks in the dialog of the window. One is the trust of the tree, and
// the other is a right that a script plugin asks for. Each step of the window takes the answer of the question in the
// dialog (gui_questions.c)
#ifndef GUI_QUESTIONS_H
#define GUI_QUESTIONS_H
#include "embed_dispatch_layout.h"

// whether the trust question is in the dialog, and whether the question of a right is
typedef struct
{
    int trust;
    int right;
} GuiQuestions;

const GuiQuestions *gui_questions_state(void);
// no question asked, as the window begins
void gui_questions_clear(void);
// the trust question asked: 1, or 0 where the dialog did not open
int gui_questions_trust_ask(void);
// the answer of the trust question taken, once the dialog ends
void gui_questions_trust_answered(void);
// the question of a right that waits asked, where no question and no dialog shows
void gui_questions_rights_ask(void);
// the answer of the question of a right taken, once the dialog ends
void gui_questions_rights_answered(void);

typedef struct
{
    const GuiQuestions *(*state)(void);
    void (*clear)(void);
    int (*trust_ask)(void);
    void (*trust_answered)(void);
    void (*rights_ask)(void);
    void (*rights_answered)(void);
} GuiQuestionsNs;
EMBED_TABLE_LAYOUT(GuiQuestionsNs, state, clear, trust_ask, trust_answered, rights_ask, rights_answered);
EMBED_TABLE_STORAGE GuiQuestionsNs gui_questions EMBED_UNUSED = {
    .state = gui_questions_state,
    .clear = gui_questions_clear,
    .trust_ask = gui_questions_trust_ask,
    .trust_answered = gui_questions_trust_answered,
    .rights_ask = gui_questions_rights_ask,
    .rights_answered = gui_questions_rights_answered,
};

#endif
