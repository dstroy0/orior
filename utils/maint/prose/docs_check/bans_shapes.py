#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The shapes a search dated after 2020 and nobody wrote before.
#

SHAPES = (
    # Tier four, and the test for it was a search. A search for each shape below
    # returned no result dated before 2020. A phrase people did not write until models wrote it is a
    # phrase to cut. The distance instrument reads the same tree the same way: 79.6 percent of
    # the margin on docs/research/index.md sat on sentence shape.
    #
    # A clause that announces a conclusion and carries no fact.
    r"\bthat is (what|why|the (difference|point|whole|answer|test|reason|rule|shape|cost))\b",
    # A search with the word of measure attached gave the same answer: "which is how far" returns
    # nothing dated before 2020 either. The exemption that it seemed to deserve was not there.
    r"\bwhich is (what|why|how|the (difference|point|whole|answer|reason|rule))\b",
    # Bounded to the same noun list its sibling three lines up already carries. The bare `the`
    # arm was drift between two patterns written for one shape. It fired on code-documentation:133,
    # where the clause carries the fact and does not stand in for one.
    r"\band that is (what|why|the (difference|point|whole|answer|test|reason|rule|shape|cost))\b",
    # A definition of a thing by what it is not.
    r"\b(checking|reading|running|measuring|saying) [a-z]+ is not [a-z]+ing\b",
    r"\bis not an? (accusation|argument|claim|answer|excuse|guess|estimate)\b",
    # The words proof and evidence are the field's own here. The claim that a row that checked
    # nothing is no evidence of anything is a precise claim about a bench, and it stays.
    r"\bis not (a pass|passing|failing)\b",
    # WITHDRAWN: \bworse than (not|nothing|none|no |having)\b and \bis worse than a\b. Both
    # fired on the standards: code-documentation:84 and :165, and code-comments:122, which repeats
    # the first about a MISRA rule number. A comparison of two failure modes by cost is the ordinary
    # way to state which one to prefer.
    #
    # WITHDRAWN: \bstated (once|twice)\b, \btwo facts that\b and \bone fact per\b. These banned
    # the own rule text of the standards: both files at :21, code-documentation at :146, and
    # code-comments at :199. A checker that reports the statement of a rule as a violation of that
    # rule is the over-reach class that this pass removes.
    #
    # Machinery given intent. A run does not say anything, and a file does not answer. A run of
    # characters is the field's own term and is older than all of this. The ban covers only the
    # execution sense. The verb has to be one that a program does.
    r"\ba run that (finishes|reads|reports|says|passes|fails|completes|knows|decides)\b",
    r"\b(the (file|tool|check|hook|run|number|count|table)) (says|answers|knows|decides)\b",
    # Hedges, and a pointer left behind after a cut took the thing that it pointed at.
    r"\bthe ordinary (case|answer)\b",
    r"\bnothing else here\b",
    # "nothing here is a timing claim" states a scope and stays. The banned form is the flourish
    # that closes a paragraph on nothing.
    r"\bnothing here is (new|magic|special|clever|hidden|secret|surprising)\b",
    # The pattern \band nothing else\b belongs near the head of this tuple, beside the
    # and-nothing-more and and-no-more forms. Do not write it here a second time. One rule in two
    # places is two rules that edits can pull apart. The dedupe in banned_hits on (line, offset,
    # token) only hides the duplicate, and does not stop it.
    #
    # This is the preachy register. A text about a corpus of somebody else pulls prose toward the
    # sermon, and the sermon is worse than useless here. Each line in this repository carries one
    # person's name. A paragraph that tells the reader how to feel about the material reads as a
    # performance by that person, and not as a statement. The ethics are in the permission column
    # and in the errors of the gates. They need no narration on top.
    #
    # The rule of this tier: state a fact once, flat, and leave it alone.
    #
    # Moral entitlement. The license and SPEECH.tsv settle any debt here.
    r"\b(is|are|was|were) (the least|what) (they|we|he|she|you|somebody) (are |is |)?(owed|deserve)",
    r"\b(the least|more) (they|we|you) (deserve|are owed)\b",
    r"\bwe owe (them|him|her|you|it)\b",
    r"\bentitled to (make|take|say|claim)\b",
    # A rank of two things by worth: three shapes belong outside this group, and nobody may add
    # them. The first, "a miss is worth more than a hit here", is a claim about what a diagnostic
    # tells you. The second, "the whole point of the file", names the purpose of a function. The
    # third, "as distinctive as it should be", is a measurement against a prediction. A ban on them
    # costs true sentences at a worse rate than it catches tics. The rest is the shape that shows up
    # only in a sermon.
    r"\bthe more valuable\b",
    r"\bthe (smallest|least) part of what\b",
    r"\bworth more than (the|their|his|her|any) \w+ (itself|themselves)\b",
    # Aphorism built on a moral antithesis. "something done, never something suffered" is the
    # shape.
    r"\b(something|anything) [a-z]+ed, never (something|anything)\b",
    r"\bnever something (suffered|taken|lost|given)\b",
    # A declaration of what a thing means to the reader.
    r"\bis what makes it (beautiful|worth|matter|special|right)\b",
    r"\bthat is the (beauty|tragedy|point) of\b",
    r"\ba person is not a\b",
    # Piety markers and the invitation to reflect.
    r"\b(it bears remembering|let us remember|we must remember|never forget)\b",
    r"\bwith the respect (it|they|that) deserve",
    r"\b(honou?r|honou?ring) (the|their|his|her) (memory|words|wishes|legacy)\b",
    # A claim of one's own virtue for the ordinary thing. The comma separates the flourish from
    # the measurement. The text "as distinctive as it should be" is a comparison, and the text
    # ", as it should be" is a pat on the back.
    r"\bthe right thing to do\b",
    r",\s*as it should be\b",
    # The second half of the preachy tier, added after the first half missed a whole page of it.
    # The moral vocabulary went, and the register stayed. In its place stood a comment that argued
    # for its own design against an imagined skeptic, with a closing line for emphasis. A header
    # states what a thing does and what it covers. Its reader can decide whether that was a good
    # idea.
    #
    # Closers. A sentence added after the fact was already stated, to land it.
    r"\bis the type nobody\b",
    r"\bnobody (looks at twice|reads twice|rechecks|checks twice)\b",
    r"\band they could not have\b",
    r"\bwhich is the whole\b",
    # Emphasis by a verb against its own negation. No ban here may reach "holds something" and
    # "holds nothing". Sites across this tree use them for what they say: "a shuffle
    # holds nothing beyond one symbol" and "a domain that holds nothing". The preachy version
    # repeats the verb against itself across a clause, and no pattern separates that from the plain
    # use. Run any candidate over the tree, and read what it reaches before you keep it.
    r"\bwould (prove|buy) nothing\b",
    # A bare abstraction located in for the subject, usually in a closing clause.
    r"\bthe (reproducible|checkable|measurable|honest|valuable) thing\b",
    # An argument for the design in place of a description of it.
    r"\bagainst how (somebody|someone|anybody|people)\b",
    r"\bin nearly every (respect|way|case)\b",
    r"\bdoes not put a (reader|person|user) on the path\b",
    r"\ba (rule|check|gate|test) added here\b",
)
