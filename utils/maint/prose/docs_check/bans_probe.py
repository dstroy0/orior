#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The tier an outside detector marked, sentence by sentence, in this tree's own prose.
#

PROBE = (
    # Tier six, and the first tier that this file did not find by itself. An outside detector scored
    # a 340 word passage of theory/theory/crystallography/chapters/chapter_whose_result.tex. It
    # returned 80.4 percent machine written, and marked the sentences that carried it. Each shape
    # below comes from a marked sentence, and was not already in the table above.
    #
    # The outside number is worth little on its own. A detector of perplexity marks plain
    # declarative technical prose as machine written, because that prose has low perplexity. That
    # is a property of the register, and not of the author. This tier is worth a place because two
    # unrelated instruments picked the same file. A count of the eight patterns below across 53
    # documents came before any of them went in. The file chapter_whose_result.tex is 26 lines long
    # and trips five of them, at lines 10, 16, 18, 20 and 24.
    #
    # No other file in the tree is that dense. Counted first, by the rule of the tiers above: 11,
    # 17, 3, and 1 apiece for the rest.
    #
    # The X-not-Y antithesis with definite articles. Line 30 and line 78 ask for a or an. Thus
    # "the good outcome and not the bad one" walks past both of them.
    r"\b(is|was|are|were) the [\w-]+ and not the [\w-]+",
    # The pseudo-cleft, which holds a plain statement back and then delivers it as a reveal.
    r"\bwhat is \w+ is\b",
    # A hypothetical comparison the work makes about itself.
    r"\bit would be a (worse|better) [\w-]+ to\b",
    # A justification of a label by a pointer at behavior, in a sentence that already gave the label.
    r"\bbecause of what \w+ (does|did|is|was)\b",
    # A name for a thing, and then a restatement that it is one, to give the sentence a second beat.
    r"\band it is one\b",
    # Parallel negation hung off a passive claim.
    r"\band none is (wanted|claimed|needed|asked|offered|sought)\b",
    # The nothing-else tag one preposition away from the form banned above.
    r"\bon nothing else\b",
    # Half of a can-only against cannot pair. Each half is ordinary, and the pair is the tic, which
    # no single pattern reaches. This catches the half that carries it.
    r"\bcan only show (that|whether)\b",

    # ---- Found by a detector probe, and not by a frequency table. ----
    #
    # A frequency compare against a human corpus finds TOKENS. It cannot find a sentence whose each
    # word is ordinary and whose SHAPE is the tell. Those pass the gate and still read wrong. This
    # group is for that half.
    #
    # THE PROCEDURE TO ADD ONE, and the whole warrant for anything in this group. Write prose in the
    # register of the hunt, and score it per sentence, twice, with other words for the same shapes.
    # Keep a sentence only if it scores high AND trips nothing already in this tuple. Keep a shape
    # only if it recurs across both batches, since one high score is detector noise. Send no
    # document from either tree anywhere. The register is the subject, and prose about nothing shows
    # it as well as prose about the work, with nothing at stake in it.
    #
    # Then run the candidate against the whole tree, and read each line that it matches. The phrase
    # "not merely" fails this test. Each line that it reaches is the deliberate idiom of this work:
    # X, and not merely Y. A ban on it removes a construction, and not a tic. Check for that failure
    # before anything goes in here.
    #
    # One calibration note for the next author here. The detector scored "It was a warm afternoon
    # and the window was open" at 0.99. That looks like a false positive, and is not one. The
    # sentence sets a scene, which belongs to fiction, and in technical prose it reads as a register
    # mismatch. Narrative openers are a real shape here, and no pattern below reaches them, because
    # a regex cannot see register. An eye still has to catch them.

    # The hedge that closes a section and concedes nothing.
    r"\b(further|additional|more) (research|work|study|studies|investigation|analysis) (is|are) needed\b",
    # An announcement of emphasis in place of emphasis.
    r"\bit is worth (emphasi[sz]ing|stressing|highlighting)\b",
    # The universal caveat, which says only that cases differ.
    r"\bone-size-fits-all\b",
    # A summary adverb at the start of a sentence that then sums up nothing.
    r"(?m)^\s*Ultimately,",
    # Architectural metaphor in the place of a plain claim.
    r"\bthe foundation (up)?on which\b",
    # Frontier talk. Always about the field, never about the measurement.
    r"\bpush(?:ing|es|ed)? the boundaries\b",
    # Certainty about the future, in a sentence whose claim carries none.
    r"\bwill inevitably\b",
    # The paradox opener, a promise of depth before any shows.
    r"\bdeceptively simple\b",
    r"\bstay(?:ing)? ahead of the curve\b",
    r"\bhas never been more important\b",

)
