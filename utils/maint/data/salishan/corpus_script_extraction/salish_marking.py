#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The T and N marking convention that each per-paper Salish extractor shares.
#
#   Usage:  from salish_marking import rendered, tagged_spans, is_mixed
#
# Each paper has its own extractor, because the papers differ in layout. One rule across all of them takes
# the layout that it fits and mangles the rest with no report. What the extractors share is the mark of a
# line once they find it. That lives here, and thus the convention cannot drift between files.
#
# T is the target language. N is anything else. The extractor never cuts a line into separate rows: a
# speaker who moves between her languages inside one sentence said one sentence. The marks go on the spans
# in place and in order, and the line keeps its identity. That also leaves the switches grouped by line and
# sortable, where the boundaries of the morphological system show.
#
# An N span opens only after two tokens in a row that look English. Several clitics of these languages use
# plain characters, and a single plain token is as likely to be one of those as English. A word left inside
# T is the harmless direction of error, and a word wrongly pulled out of her sentence is not.

# The marked characters of these orthographies. A token with any of them is the language. Both ɬ and ł
# are here: papers differ on the letter for the lateral fricative. LaFontaine and Janzen write ł
# throughout where Hall and Phillips write ɬ. With only one, each token of the other paper is invisible
# to the marking and to any coverage check built on it.
import re

MARKED = "ʔʕɬłƛəχ"

# A run of two or more capitals is a gloss label or an acronym in the papers that use this.
# Examples: APPL, INCEPT, 1SG.POSS, D/C, NMLZ. One in a line that should hold a word tells a reader that it lost
# its place in a block.
#
# USE IT INSIDE A READER THAT KNOWS ITS OWN PAPER, NEVER CORPUS WIDE. Some of these
# orthographies do write a word that way. Nater writes his roots and his
# headwords in capitals, which is his convention and not a label: √ALATS', ALH7ALHTSIM, S7AYK'S.
# Kim writes reduplication templates the same way, CVC-CV́C and C1VC2-C1V́C2X.
#
# Measured over each oracle, with a count of only the tokens that already pass is_language_token
# under the marks of their own paper. This test, corpus wide, would strike 311 distinct tokens of the
# hand extractions: 151 of them in 2013_Nater and 152 in 22-Nater-Bella-Coola-tale-10. That is the
# majority of what those two papers carry, and it would strike them silently. The four readers that
# use it today each apply it inside the one paper that they fit. For that reason it is safe where it is.
CAPS_RUN = re.compile(r"[A-Z]{2,}")

PUNCTUATION = ".,!?;:“”‘’\"'()[]…"

# Typographic ligatures: one codepoint in place of two or three characters joined mid-word. Five of
# these papers have 476 of them. They are not a decision about a glyph, as the font substitutions are:
# ﬁ is fi. The read applies this with no test.
#
# Left alone, they put ﬁve into a corpus and make a word fail to match itself. A case-sensitive match
# against the pure corpus found it that way: it turned up five against ﬁve.
LIGATURES = (("ﬃ", "ffi"), ("ﬄ", "ffl"), ("ﬁ", "fi"), ("ﬂ", "fl"),
             ("ﬀ", "ff"), ("ﬅ", "st"), ("ﬆ", "st"))


def unligatured(text):
    """One line with its typographic ligatures written back out as the characters they are for."""
    for was, becomes in LIGATURES:
        text = text.replace(was, becomes)
    return text


def bare_token(token):
    """A token with the punctuation around it taken off."""
    return token.strip(PUNCTUATION)


# Some of these languages use a practical orthography of plain keyboard characters. St'át'imcets
# writes the glottal stop as the digit 7. Cw7aoz, skúza7 and ts7ásas carry none of the marks above,
# and a test built only on them cannot see them. A digit inside a word does not occur in English, and
# that makes it a reliable mark where a paper uses it.
PRACTICAL = "7"

# Each character of the alphabets of these orthographies, as one set. This is the space of a Salishan
# text. A test built on the alphabet of one paper reads the others as with no language, and then reports
# no hole in them either.
#
# What the three above do not carry: ̓ ̔ ̕, the glottalization marks that a paper stacks on a
# consonant. Also ʷ for labialization, and ˽ for the raised space of a clitic boundary in Nater.
#
# Two files had their own copy of this union, salish_unsorted and the papers of hand_extraction, and
# MARKED was the default wherever a caller passed nothing. Both read from here now. A per-paper set is
# this plus what that paper adds, and never its own alphabet.
#
# THIS SET CARRIES NO PHONETIC CONTENT. Both ɬ and ł are members because both occur, and nothing here
# says that the two are one sound. A distribution over these characters is a distribution over what a
# transcriber typed. The table from a written form to its sound is build/experiments/salish_phonemes.py.
# A chapter of the Salishan research paper covers the way from the page to a distribution over sounds.
# It names the three stages, character, segment and sound, with the tool of each and the result of a
# measurement without a stage.
TEXT_SPACE = MARKED + PRACTICAL + "̓̔̕ʷ˽"


def looks_english(token, marks=MARKED):
    """A token with no marked character, long enough and vowelled enough to be an English word.

    Two characters is the length of several clitics written in plain characters. The floor is three.
    """
    plain = bare_token(token)
    if (len(plain) < 3) or (not plain.isascii()) or (not plain.isalpha()):
        return False
    if any(mark in token for mark in marks):
        return False
    return any(vowel in plain.lower() for vowel in "aeiou")


def tagged_spans(text, marks=MARKED):
    """The line as consecutive spans, each marked T for the target language or N for anything else."""
    tokens = text.split()
    if not tokens:
        return []
    flags = [looks_english(one, marks) for one in tokens]

    # A lone token that looks English joins the target span around it.
    for index in range(len(flags)):
        if not flags[index]:
            continue
        before = flags[index - 1] if index > 0 else False
        after = flags[index + 1] if (index + 1) < len(flags) else False
        if not (before or after):
            flags[index] = False

    spans = []
    held = [tokens[0]]
    current = flags[0]
    for index in range(1, len(tokens)):
        if flags[index] == current:
            held.append(tokens[index])
            continue
        spans.append(("N" if current else "T", " ".join(held)))
        held = [tokens[index]]
        current = flags[index]
    spans.append(("N" if current else "T", " ".join(held)))
    return spans


SPOKEN = "spoken"
DERIVED = "derived"

# Where a line goes when the extractor cannot say what it is. It carries the language. It is not for
# the bin or for the corpus, and nobody knows more about it. The category takes its name from the limit
# of the tool, which keeps it honest: a program failed to sort the line. Each extractor writes these to
# a file of their own beside its output. A person can then work through them, and they stay out of the
# pure stream until someone does.
UNCLASSIFIED = "unclassifiable by tool"


def rendered(text, layer=None, subcategory=None, marks=MARKED):
    """One line as its tagged spans, in the order of speech.

    Three marks go on. T or N says the language of a span. The layer says whether the speaker said it
    or a linguist worked it out afterward. The subcategory says the job of the line.

    The layer of the read has to be right. Both of these papers state that their segmentation line
    normalizes each morpheme to an underlying form. Only the transcription line has the words as the
    speaker said them. A segmentation line is target-language material and belongs in the record,
    and it holds forms that nobody said. A corpus of speech without that distinction holds invented
    words. The English translations carry the spoken mark where the speaker made them herself, as both
    papers say, and the gloss is always derived.
    """
    parts = [one for one in (layer, subcategory) if one]
    if not parts:
        return ", ".join("%s:{%s}" % (mark, run) for mark, run in tagged_spans(text, marks))
    tail = ".".join(parts)
    return ", ".join("%s.%s:{%s}" % (mark, tail, run) for mark, run in tagged_spans(text, marks))


def switches(text, marks=MARKED):
    """How many times a line crosses between languages.

    Takes a marking set for the reason tagged_spans does, and had no way to take one until now. The
    1983 typescript writes the glottal stop as ? and the schwa as ~, and Lyon's two papers arrive in
    the TeX font's own codes. Neither holds a character of the set below. Every line of all three
    came back as one English span and this returned 0 for the whole of them.
    """
    return max(0, len(tagged_spans(text, marks)) - 1)


def is_mixed(text, marks=MARKED):
    """Whether a line in the target language also holds words in another one.

    The caller passes the marking set for the same reason as tagged_spans takes one. A paper that writes
    the glottal stop as 7 carries none of the marked consonants. A test built on the default set reads
    each line of it as English.
    """
    return any(mark == "N" for mark, run in tagged_spans(text, marks))
