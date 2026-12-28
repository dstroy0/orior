# Game theory

**Purpose:** Measure how much of a game's result is still open after the choice of a move. Use four
games that carry their own answer key. Show what a prune of the opponent's replies does to that number.
**Scope:** `examples/game_theory/`, over [`src/python/includes/formats/representation/game/`](https://github.com/dstroy0/orior/tree/c5f39d1f495146ba09c19b0707bbb272e6ab0513/src/python/includes/formats/representation/game),
[`src/python/engine/analysis/measure/outcome_entropy.py`](https://github.com/dstroy0/orior/blob/c5f39d1f495146ba09c19b0707bbb272e6ab0513/src/python/engine/analysis/measure/outcome_entropy.py) and [`src/python/engine/analysis/measure/periodicity.py`](https://github.com/dstroy0/orior/blob/c5f39d1f495146ba09c19b0707bbb272e6ab0513/src/python/engine/analysis/measure/periodicity.py)

| stage         | script                                     | what it answers                                                            |
| ------------- | ------------------------------------------ | -------------------------------------------------------------------------- |
| `1_represent` | `four_games_one_protocol.py`               | what a position retains, and what six calls a game has to answer             |
| `1_represent` | `reversi_positions.py`                     | a played board and the same pieces drawn, side by side                     |
| `2_partition` | `what_the_branching_costs.py`              | how fast a position subdivides, and where enumeration stops being possible |
| `2_partition` | `board_width.cu`                           | Reversi returns 8; a grid with two axes of structure returns one of them   |
| `3_reference` | `what_random_play_reaches.py`              | what the same position returns when nobody is trying                       |
| `3_reference` | `position_null.py`                         | the departure is the flip rule, not the board                              |
| `4_measure`   | `entropy_of_the_outcome_given_the_move.py` | H(Y\|X), and how many bits the choice of move is worth                     |
| `4_measure`   | `grundy_period.cu`                         | 383 of 383 readable subtraction games return their exact Grundy period     |
| `4_measure`   | `rules_and_play.py`                        | the departure reads the rules and does not order the players               |
| `5_sift`      | `survivorship_changes_the_question.py`     | what pruning the opponent's branches does to the quantity being reported   |
| `6_oracle`    | `against_published_values.py`              | whether any of it matches what somebody else published                     |
| `6_oracle`    | `bouton_and_wythoff.cu`                    | Bouton 1901 and Wythoff 1907, off grids built without either               |
| `6_oracle`    | `sturmian_convergents.cu`                  | what the period detector returns on a sequence with no period              |

## Why a game

Each other subject in this tree measures something whose right answer is either unknown, or came
from here. A game is different: by the rules, a terminal position is win, loss or draw. The outcome
distribution under a move is a quantity with a true value. For a game small enough to enumerate, a
computation gets that value outright, with no estimate. An estimator that disagrees with it is wrong
in a way that no amount of samples can argue with.

The four games are the four corners of two properties. They decide whether the true value is
reachable: whether chance deals, and whether the opponent chooses.

|                  | opponent chooses | opponent has no choice |
| ---------------- | ---------------- | ---------------------- |
| **chance deals** | poker            | blackjack              |
| **no chance**    | checkers, chess  | --                     |

Blackjack, checkers endgames and small-deck poker give a solved arm. Chess does not, and it is here
for that reason. A chess position after four plies has more continuations than the other three games have
positions. The chess number needs an estimate, and nothing local can catch it when it is wrong. The
only thing behind it is whether the same estimator reproduced the games that have a solution. This
subject exists to make that boundary visible, and not to hide it.

## What the stages found

**A prune of the opponent's replies turns a lost checkers ending into a certain win.** Same
position, same budget, same code. The run computes three conditionings side by side. Each carries the
sentence that says which quantity it is:

| conditioning | what it measures                                  | win          | loss     | unresolved |
| ------------ | ------------------------------------------------- | ------------ | -------- | ---------- |
| null         | P(outcome \| move), both sides uniform            | 0.089039     | 0.032665 | 0.878296   |
| survivor     | P(outcome \| move, both sides play into our line) | **1.000000** | 0.000000 | 0.000000   |
| adversary    | P(outcome \| move, opponent plays its best reply) | **0.000000** | 0.039802 | 0.960198   |

That is the finding that this subject exists for. The cost of a prune is not that the number gets
bigger. The cost is that it stops as the number of its name. `P(outcome | move)` and
`P(outcome | move, the opponent plays into our line)` are different quantities about different
things, and the second does not estimate the first. A report of the second under the first's name
is the way that this work would be quietly wrong.

**In poker the pruning changes the recommendation as well as the probability.** Take a pair of sevens
over a twelve card deck. The survivorship reading wins 0.833333, and the adversary reading 0.361111, a
gap of 0.472222. They do not agree on what to do.

Unpruned, the best move is to discard `2s 7s`.
Pruned, it is to keep the hand. A wrong probability can carry a caveat. Somebody acts on a wrong
recommendation.

**Blackjack is the control that makes those two numbers evidence and not a curiosity.** Its
dealer has exactly one legal move at each turn. There is nothing to prune, and the pruned and
unpruned readings must come out identical. They do, to the digit: gap `0.000000`.

Without that, three
different numbers from three conditionings could just be three different bugs. The same holds on a
forced back rank mate in chess, where the gap is also exactly zero. The structural reason is the
same: a mate survives any opponent. A prune removes nothing that mattered.

**A shallow budget can drive the information gain to zero on a position that is entirely decided.**
Take a back rank mate in one at two plies, read over the resolved outcomes alone. `I(X;Y)` is
`0.0000`. Nineteen of the twenty moves resolved nothing, and the sum dropped them. Only the mate
stays, and a single certain outcome has no entropy to lose. The reading covers `1/20` of the move set,
and says so.

Read over all four categories, the same position reports `I(X;Y) = 0.2864`. Whether the game ends here
is itself one of the things that the move tells you. Thus the run prints both readings with the
covered share beside them, and says why neither is the number.

**Every published value checked, and the negative control rejects.** Stage six runs 13 checks against
numbers that existed before this code did, and one deliberately broken generator that has to fail.

| check                                                              | measured              | published             |
| ------------------------------------------------------------------ | --------------------- | --------------------- |
| chess perft(1..4) from the opening                                 | 20, 400, 8902, 197281 | 20, 400, 8902, 197281 |
| chess perft(1..2) from Kiwipete                                    | 48, 2039              | 48, 2039              |
| checkers legal moves from the opening                              | 7                     | 7                     |
| blackjack dealer bust rate, ten showing                            | 0.2099                | 0.2120 ± 0.010        |
| blackjack: located on 16 can never draw                           | 0.0                   | 0.0                   |
| blackjack basic strategy, 16 against a ten                         | hit                   | hit                   |
| poker: all nine hand categories in order                           | yes                   | yes                   |
| poker: ace low straight is a straight                              | yes                   | yes                   |
| **negative control** -- perft(1) with the pawn double step removed | 12                    | not 20                |

Kiwipete is in there for a specific reason. The opening position does not exercise castling, en
passant or promotion. A generator can be wrong in three ways and still pass perft from the start.

The blackjack dealer bust rate is the only check with a window. The call states the window, and
nobody chose it after the result passed. The published figure is for an infinite deck, and this is
one deck with three cards already removed. The two differ by composition. A stand on 16 wins only
where the dealer busts, and that single number checks the whole dealer rule.

## Played boards and impartial games

Seven of the scripts read two more types of object, through `representation/game/board.py` and
`representation/game/combinatorial.py`, and they are not the same type of evidence as each other.

A **played board** is a position: a square is a point and the piece on it is its value. The null is
the same pieces on the same squares in a drawn order. A board is the only corpus in this work where
the two ingredients of an object can vary separately. The rules do not change and are public, and the play is
a choice.

An **impartial game** is a position index with a Grundy value. This subject closes a hole that the
workbook names in its own words. Each reach claim here has a quantifier over a set that nobody
enumerated. To close one needs a controlled series inside a domain with an outside answer on each row. Subtraction games give that for the price of the arithmetic, and the answers are theorems.

None of the seven fetches anything. The arithmetic that defines the game generates each corpus that
they read. A row costs a second and the count of rows is a choice instead of a budget.

The one to read first is `6_oracle/sturmian_convergents.cu`. It is the only script here that corrects
something outside its own subject. Pass `sequence_period` an aperiodic word, and it returns a number.
That number clears its own shuffle floor by 3 to 29 times, and it is still not a period. It is the
denominator of a continued fraction convergent of the word's slope, and it grows as the window
widens. The word "period" on that output is wrong and the margin does not catch it.

The diagnostic that does catch it needs no oracle. A real period is the same number at every window.
115 of 115 subtraction games with a true period give one answer across five windows; 0 of 9 aperiodic
words give one answer across seven. `measure.periodicity.stable_period` runs that test.

## What is not folded in, and why the numbers look worse for it

A bounded search has to do something with the positions it never resolved. The usual answer is an
evaluation function: score the unresolved position and fold that score into the result. That converts
a bound on the search into a number that looks like an outcome, and nothing downstream can tell the
two apart afterwards.

This does not do that. Unresolved mass stays as its own outcome, and never spreads again over win,
loss and draw. Thus the checkers table above reads 0.96 unresolved under an adversary, and not a
draw that looks confident. That is also why the chess opening at four plies resolves almost nothing,
and says so.

A firm rule in this tree bans bounds: no tolerances or parameters picked by judgment. A search
depth is a bound. This page allows it only because it is a declared input. It appears beside each
result, and is visible in the distribution that it produced.

This is the same failure crystallography records, in a different domain. A 0.25 angstrom grid applied
on the way in silently became the answer, and every number downstream carried the grid instead of the
deposit. An evaluation function is that grid.

For the same reason, the report gives entropy twice. `H_res` is over the resolved outcomes
renormalized: the position's uncertainty. `H_all` is over all four categories, and includes the
search's own ignorance. Neither is right on its own. A report of only `H_res` hides how little
resolved. A report of only `H_all` lets a bigger budget look like a more certain position.

## Where the one float is

All upstream of the logarithm is exact. Outcome distributions are `fractions.Fraction`, built from
exact integer weights over deck counts and uniform move priors. The comparison of two distributions
from different routes uses `==`, and not a tolerance. `log2` of a rational is irrational
except at powers of two. The entropy is a float and carries sixteen digits.

That boundary comes as late as possible. Each probability printed beside an entropy is the exact
rational, and not a rounded copy. A reader who distrusts the entropy can recompute it.
The quantity compared between conditionings is the distribution; the entropy is a summary of it.

This subject uses no banned library anywhere: no numpy, scipy, sympy, mpmath, pandas, torch, jax,
cupy, numba or sklearn. Python's own integers and `fractions.Fraction` carry all of it.

## Two routes or it does not ship

Stage three computes the null twice. Once it enumerates each continuation exactly. Once it plays
seeded games out, and counts. They answer the same question by different routes, and have to agree
where both can run.

The sampled arm converges to the enumerated one, and does not equal it. That gap
is sample error, and it shrinks with the trial count. A gap that does not shrink would mean that one
of the two routes is wrong. The run would print it, and not tune it away.

The seed is an input of the measurement, as the budget is, and the report gives it with the
result. A sampled number that nobody can reproduce is not a measurement.

## Running one

```
python examples/game_theory/6_oracle/against_published_values.py
python examples/game_theory/5_sift/survivorship_changes_the_question.py
python examples/game_theory/2_partition/what_the_branching_costs.py 5
python examples/game_theory/3_reference/what_random_play_reaches.py 20000
bash examples/game_theory/build_game_theory.sh grundy_period 10 4
```

Run stage six first. It is the positive control and takes a few seconds. If it fails, no other
stage in the subject means anything. Stage two is the slow one: its chess arm is a perft,
and the node count is exponential. A larger ply count costs what the game charges.

## What is not here

The write-up of what these measurements mean is the research paper at `theory/theory/game_theory`. This directory is
the implementation and the measurements.

The model of poker has no bets. The model of blackjack has no double, split, insurance or surrender.
All of those change what a hand pays.

This subject measures which of win, loss and draw a game
reaches, and not how much it wins. The model of chess has no fifty move rule, threefold repetition or
insufficient material. Each turns a long game into a draw. This subject reports a game that the
budget did not finish as unresolved, and not as a draw.

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
