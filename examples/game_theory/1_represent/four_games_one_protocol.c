// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: GAM-1-001
//
// Four games that have their own answers, behind one protocol that knows none of them apart.
//
//   Usage:  examples/game_theory/build_game_theory.sh four_games_one_protocol
//
// What does a game keep, and what does it throw away? A position has a board, the side to move, and all else that the
// rules need to say what happens next. It has nothing of how it came to be, as no rule asks for that. The things that a
// rule does ask for are in the position. The rights to castle are in that of chess, and so is the en passant square.
//
// The four games differ in two properties: does chance deal, and does the opponent choose? They decide if a search can
// give the shares of the outcomes or only estimate them. Blackjack has chance and no choice of the opponent. Checkers
// has the choice and no chance. Poker has both. Chess has the choice alone, and is far too large in any case.
#include "platform/platform.h"

#include "../game_blackjack.h"
#include "../game_checkers.h"
#include "../game_chess.h"
#include "../game_poker.h"

#define PROTOCOL_WIDTH 78u

// each position is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

static void protocol_title_put(VerbaLinea *line, const char *title)
{
    mmgr_line_ch(line, '\n');
    game_rule_put(line, '=', PROTOCOL_WIDTH);
    mmgr_line_put(line, title);
    mmgr_line_ch(line, '\n');
    game_rule_put(line, '=', PROTOCOL_WIDTH);
}

static void protocol_game_put(VerbaLinea *line, const char *title, const Game *game, const GameState *state)
{
    static const char *const movers[] = {"player one", "player two", "chance"};
    GameMove moves[GAME_MOVES_MOST];
    const GameMover mover = game->to_move(game, state);
    const unsigned int count = game->moves(game, state, moves);
    const GameOutcome verdict = game->verdict(game, state);
    protocol_title_put(line, title);
    game->described(game, state, line);
    mmgr_line_put(line, "\n\n  to move      : ");
    mmgr_line_put(line, movers[mover]);
    mmgr_line_put(line, "\n  legal moves  : ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, "\n  state is     : ");
    mmgr_line_decimal(line, game->fields, 1u);
    mmgr_line_put(line, " fields, hashable, no history\n  verdict      : ");
    mmgr_line_put(line, (verdict == GAME_RUNNING) ? "still running" : game_outcome_name(verdict));
    mmgr_line_ch(line, '\n');
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    const Game poker = poker_game(&poker_small_deck);
    const GameState chess = chess_from_rows(chess_opening, GAME_PLAYER_ONE, CHESS_RIGHTS_ALL);
    const GameState checkers = checkers_opening();
    const GameState blackjack = blackjack_sixteen();
    const GameState sevens = poker_sevens(&poker);
    mmgr_line_put(line, "Four games, one protocol. Every backend answers the same six calls:\n"
                        "  initial, to_move, moves, weights, apply, verdict\n");
    protocol_game_put(line, "CHESS -- opponent chooses, no chance, and no hope of enumeration", &game_chess, &chess);
    protocol_game_put(line, "CHECKERS -- opponent chooses, no chance, endgames small enough to solve", &game_checkers,
                      &checkers);
    protocol_game_put(line, "BLACKJACK -- chance deals, the dealer never chooses", &game_blackjack, &blackjack);
    protocol_game_put(line, "POKER -- chance deals and the opponent chooses without seeing our hand", &poker, &sevens);
    protocol_title_put(line, "What the representation cost");
    mmgr_line_put(line, "Nothing was rounded to build any of these. A card is an integer, a square is an index, and\n"
                        "a deck is a count per rank. There is neither scale, tolerance nor grid anywhere in this\n"
                        "stage. The later stages can therefore compare two readings with == instead of a\n"
                        "tolerance. The subject was chosen partly for that: a game is a domain where the exact\n"
                        "representation is the obvious one. Nothing is lost on the way in and any loss further\n"
                        "down belongs to the measurement and not to the reader.\n");
    return 0;
}
