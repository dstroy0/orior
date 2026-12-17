#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The font substitution that the two Lyon papers need, and where each form of it applies.
#
#   Usage:  from font_repair import REPAIR, repaired, repaired_prose
#
# The PDFs of both papers wrote plain characters in place of the orthography. The text arrives as
# iP naPì ʼqwQaylqs where it should read iʔ naʔɬ ʼqwʕaylqs. A test backs the mapping, and no
# assumption does. The script font_substitution.py applies it to the damaged tokens, and counts the
# ones that become forms attested in Lyon's later papers on the same language. Before the mapping, 1
# token of 3599 had an attestation, and after it 811; on the other paper, 2 of 4332 became 965. A wrong
# mapping cannot do that, because a wrong substitution makes strings that the language does not have.
#
# The mistake was to apply it to each character of both papers. P and Q are ordinary capitals in
# Lyon's English. The repair turned Pierre into ʔierre, Quilchena into ʕuilchena, INCEPT into
# INCEʔT and jmlyon@sfu.ca into jmlyonəsfu.ca. Those went into the record as words, and the coverage
# check then reported them as holes: a defect that made its own evidence.
#
# No test on a token separates the two. Paks, Pitx, Psiwst, Qip, Qant and Pums are words of the
# language; Pierre, Peter, Press, Priest and Quilchena are not. And each one of them is a capital
# with lowercase ASCII after it. Against the attested-form oracle, a rule that skipped that shape
# skipped ten real words to save eighteen English ones.
#
# The place of the token separates them. These papers print their interlinear a column at a time,
# and the reader knows the column that it holds. The first two are the language, and the rest are gloss
# and translation. Thus the repair comes in two forms. Inside a language column, and inside the
# running text of a story, each substitution applies. Everywhere else only the two that cannot be
# English apply, which leaves an all-caps gloss label and an address alone.

from salish_marking import CAPS_RUN, bare_token, tagged_spans

# The mapping, in order. The caron entries go first, because this font writes the caron as its own
# character ahead of its character. X̌ arrives as ˇx. A replace of the bare characters first would
# consume them and strand the caron.
REPAIR = (("ˇx", "x̌"), ("ˇc", "č"), ("ˇs", "š"),
          ("@", "ə"), ("P", "ʔ"), ("ì", "ɬ"), ("Q", "ʕ"))

# CAPS_RUN comes from salish_marking, where each reader here gets it. It protects the run inside a
# token, because a gloss puts a lexical gloss and a label in one token. Examples: tell.story-APPL, know+INCH,
# -manage.to-DIR-3ERG. A guard of whole tokens left those open, and wrote tell.story-AʔʔL into the
# record.
#
# The rule needs two capitals, and that makes it safe here. The language arrives as a single one,
# in P@ and in the P of iP.


def repaired(text):
    """One line of the language, with every substitution applied.

    For a line known to be the language: a transcription or segmentation column, or the running
    text of a story. Nothing is withheld. Paks becomes ʔaks and Qip becomes ʕip.
    """
    for was, becomes in REPAIR:
        text = text.replace(was, becomes)
    return text


def is_address(token):
    """Whether a token is an email address, whose at sign is its own and not a damaged schwa."""
    if ("@" not in token) or ("." not in token) or not token.isascii():
        return False
    return all(one.islower() for one in token if one.isalpha())


def guarded(token):
    """One token repaired, with its runs of two or more capitals left as they arrived."""
    pieces = []
    at = 0
    for found in CAPS_RUN.finditer(token):
        pieces.append(repaired(token[at:found.start()]))
        pieces.append(found.group(0))
        at = found.end()
    pieces.append(repaired(token[at:]))
    return "".join(pieces)


# Characters of the damaged orthography alone: the schwa and lateral of the font,
# the stranded caron, and the accented vowels of stress in these papers.
#
# The typographic apostrophe is absent by design. This font writes the ejective with it, and English
# writes a possessive with it. Society’s and ’qwQaylqs are alike to any test built on one, and an
# acknowledgment about the American Philosophical Society reached a corpus that way.
ORTHOGRAPHY = "@ìˇáéíóúàèòù"


def carries_orthography(token):
    """Whether a token holds something that only the damaged orthography writes.

    A capital P or Q inside a token is one. English does not put a capital in the middle of a word,
    and iP, kwaP and naPì all do. At the front of a token it is not one. Pierre, Priest and
    Philosophical arrive that way, as Paks does, and a word-initial capital decides nothing on its own.
    """
    if any(one in token for one in ORTHOGRAPHY):
        return True
    return any(one in "PQ" for one in token[1:])


def language_line(text, floor=1):
    """Whether a line of a damaged paper is the language, and not a line of English prose.

    One token is enough, and thus the test above has to be the sharp one. These stories wrap across
    the page and leave lines as short as sámaP. and t@mxwúlaPxw. A rule of two tokens threw forty-nine
    of them out of the running text of one paper. A rule of one, on a test that a capital at the front
    of an English word cannot satisfy, keeps them. It still errors on an acknowledgment about the
    American Philosophical Society.
    """
    return sum(1 for token in text.split() if carries_orthography(token)) >= floor


def repaired_line(text):
    """One line repaired a span at a time, with the English kept and the language restored.

    For any place without a column: a footnote, a reference, a line of front matter, a
    rest after a free translation, a slipped block. A whole-line choice is not enough for
    those. One reference line carries both a word of the language and the word Papers. Any one
    repair of the line is wrong for half of it.

    Thus the call cuts a line with the language into its English and target spans, and each span
    takes its own repair. The span rule already needs two tokens in a row that look English before it
    opens an English span. That keeps a lone Paks among target words on the target side of the cut.

    The call does not cut a line with none of the language. The span rule counts a word of under three
    characters as not English. At, an, in and BC break an English sentence into single words. They
    leave Quilchena as a lone token in a target span that is not there. A first question, whether the
    line is the language at all, settles that, and twenty-eight cases with it.
    """
    if not language_line(text):
        return repaired_english(text)
    out = []
    for mark, run in tagged_spans(text):
        out.append(repaired_english(run) if mark == "N" else repaired_prose(run))
    return " ".join(out)


def english_word_shape(token):
    """Whether a token is an ordinary English word or name: ASCII, one capital, at the front.

    The test takes the token without the punctuation around it. Quilchena.’ closes with a typographic
    apostrophe. A test of the whole token for ASCII answered no. It sent the name to a
    repair inside a translation that the reader already called English.
    """
    plain = bare_token(token)
    characters = [one for one in plain if one.isalpha()]
    if (len(characters) < 3) or not plain.isascii():
        return False
    return characters[0].isupper() and all(one.islower() for one in characters[1:])


def repaired_english(text):
    """One line of Lyon's own English, with no substitution that would break a word.

    For a gloss, a translation, a commentary, an acknowledgment, or any line that the reader already
    decided is English. Here the call leaves alone a capital at the front of a word, which
    repaired_prose cannot do. A line that might still hold Paks or Qip needs that capital repaired,
    and a line of known English does not. The type of the line decides it, and that comes from the
    reader's own structure. Nothing in the token decides it.
    """
    out = []
    for token in text.split():
        if is_address(token) or english_word_shape(token):
            out.append(token)
        else:
            out.append(guarded(token))
    return " ".join(out)


def repaired_prose(text):
    """One line that is not a language column, without the ambiguous substitutions.

    For a gloss, a translation, a commentary, or any of Lyon's own text. A gloss label and an address
    keep each character that they arrived with. The call repairs the rest, since a word of the
    language cited inside an English sentence still needs its characters back.

    This does not save an English word in ordinary case: the call repairs Pierre and Quilchena here,
    and they come out wrong. Paks, Pitx, Pums, Qant and Qip are words of the language in the same
    shape. Against the attested-form oracle, a rule that skipped the shape lost ten real words to save
    eighteen English ones. The language wins that trade.
    """
    out = []
    for token in text.split():
        out.append(token if is_address(token) else guarded(token))
    return " ".join(out)
