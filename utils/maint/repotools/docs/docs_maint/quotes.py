#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""Each quotation in src/, checked against the RFC text that it names as its source.

The file docs/learn/RFC/README.md states the rule of this tool: read the section, and do not recall
it. A comment that puts an RFC sentence in quotation marks makes a claim that a check can settle:
the sentence sits in docs/learn/RFC. Nothing else in the tree settles it. A quotation drifts by a
word, and no compiler, test or reviewer that reads the comment against the code will see it. The
comment still says something true about the code. It is no longer true about the RFC.

    python tools/dev_env/quotes.py            the report
    python tools/dev_env/quotes.py --check    exit nonzero when any quotation's words differ
    python tools/dev_env/quotes.py --list     also print the ones that matched, and how

Three outcomes, and the design rests on the difference between the first two:

  verbatim   found in the RFC with only its typesetting undone. The [Page n] footer, the form feed
             and the running header go, and words join again across the 72-column wrap.

  retyped    found once both sides become only their words. A faithful quotation still differs by
             these, and none of them is an error. A nested quotation has to turn " into '. A
             reflowed list gains the commas that the RFC wrote as line breaks. A sentence cut short
             gains a period. RFC 9293 numbers requirements inline, as in "An application MUST
             (MUST-21) be able to", and a quotation may drop the number.

  differs    the words themselves are not the RFC's. Either the quotation is a paraphrase in
             quotation marks, or it is an accurate quote from another RFC than the named one.

The split of the first two from the third is the majority of the work. Each normalization here came
after the tool reported a correct quotation as an invention:

  - Page furniture goes line by line. An earlier cut of the line on either side of the form feed
    also ate the body text next to a page break. RFC 2236's report-suppression sentence, correct in
    igmp.h, came back as a miss.
  - A hyphen at the wrap is ambiguous, and the text cannot settle it. RFC 8200 breaks
    "first-arriving" where the hyphen IS the wrap. RFC 9293 breaks "option-length" where it belongs
    to the word. The tool builds both readings, and either may match. A read of each break as a wrap
    loses the second type.
  - A run of // lines is one comment. The function code_mask marks the newline at the end of a //
    comment as code. A read of the mask alone gives one block per line, and cuts each quotation
    across two of them. That hid 591 quotations, two fifths of the total, and each odd quote-mark
    count that made blocks unreadable.
  - A block often cites a bare "sec 5.4.2" against the subject document of the FILE, and not the
    last RFC that it named. The file dad.h quotes six RFC 4862 sections that way. The tool also
    tries the RFCs in the file's own @file comment, or those six read as inventions.

  The tool skips a comment block whose quote marks still do not pair after all that, and does not
  guess. The report names it. With an odd count, each candidate after the stray mark is the gap
  BETWEEN two quotations, and the report would call each an invented sentence.

WHAT THIS DOES NOT SETTLE.

An RFC figure, state table or pseudo-code block lies in columns with rules through it. A phrase from
one does not appear as running text. RFC 2236's "send report, set flag, start timer" is three table
cells, and comes back as differs, with no error. Nor is a quoted phrase that was never the RFC's,
such as the title of another work, a field name or a label. This tool cannot tell those from a
quotation. Read the list of differs, and do not act on its count.

Not a pass/fail gate by default, for the same reason as harness.py deps and unwired.py. A paraphrase
in quotation marks is a real defect, but it is a documentation defect. A build that failed on one
would put pressure on the wrong thing. The flag --check enforces it on request.
"""

import argparse
import collections
import io
import os
import re
import sys

ROOT = os.getcwd()
sys.path.insert(0, os.path.join(ROOT, "tools", "dev_env"))
from codemask import code_mask

RFC_DIR = os.path.join(ROOT, "docs", "learn", "RFC")

RFC_REF = re.compile(r"\bRFC\s*(\d{1,4})\b")
FOOTER = re.compile(r"\[Page \d+\]\s*$")
HEADER = re.compile(r"^RFC \d+\s")
WRAP = re.compile(r"(?<=\w)-[ \t]*\n[ \t]*(?=\w)")
MARKER = re.compile(r"\(\s*(?:MUST|SHOULD|SHLD|MAY|REQ|RFC)[- ]?\d+\s*\)", re.I)

# A quotation is prose. These are the shapes that are not: a path, an identifier, a snippet.
NOT_PROSE = re.compile(r"[/\\]|->|::|^#|^%|_[a-z]|^\{|^<")
LEADS_WITH_PUNCT = re.compile(r"^[,;:.)\]]")

_corpus = {}


def norm(s):
    """Whitespace, and the punctuation an encoding changes. Nothing that alters a word."""
    for a, b in (
        ("’", "'"),
        ("‘", "'"),
        ("“", '"'),
        ("”", '"'),
        ("–", "-"),
        ("—", "-"),
    ):
        s = s.replace(a, b)
    return re.sub(r"\s+", " ", s).strip()


def words(s):
    """The words alone. A faithful quotation preserves that."""
    s = MARKER.sub(" ", norm(s)).lower()
    return re.sub(r"\s+", " ", re.sub(r"[^a-z0-9]+", " ", s)).strip()


def corpus(num):
    """((wrap-joined, wrap-retained), words) for an RFC, or None when the tree has no copy."""
    if num in _corpus:
        return _corpus[num]
    path = os.path.join(RFC_DIR, "rfc{}.txt".format(num))
    if not os.path.exists(path):
        _corpus[num] = None
        return None
    raw = io.open(path, encoding="utf-8", errors="replace").read()
    body = "\n".join(
        line
        for line in raw.split("\n")
        if "\f" not in line and not FOOTER.search(line) and not HEADER.match(line)
    )
    retained = norm(WRAP.sub("-", body))
    _corpus[num] = ((norm(WRAP.sub("", body)), retained), words(retained))
    return _corpus[num]


def unwrap(block):
    """A comment block as prose: leaders off, wrapping gone."""
    out = []
    for line in block.splitlines():
        line = re.sub(r"^(///|//|/\*+|\*+/|\*)", "", line.strip()).strip()
        out.append(re.sub(r"\*/$", "", line).strip())
    return norm(" ".join(out))


def comment_blocks(text):
    """Each comment in the file, as (line number, raw text).

    A run of // lines is ONE comment, and the call has to return it as one. The function code_mask
    marks the newline that ends a // comment as code. A scan of the mask alone yields one block per
    line, and cuts each quotation across two of them: the majority of the long ones. The call merges
    adjacent // blocks back together here.
    """
    mask = code_mask(text)
    raw, i, n = [], 0, len(text)
    while i < n:
        if mask[i] or text[i] in " \t\r\n":
            i += 1
            continue
        j = i
        while j < n and not mask[j]:
            j += 1
        chunk = text[i:j]
        if chunk.lstrip().startswith(("//", "/*")):
            start = text.count("\n", 0, i) + 1
            raw.append([start, start + chunk.count("\n"), chunk])
        i = j

    out = []
    for start, end, chunk in raw:
        if (
            out
            and chunk.lstrip().startswith("//")
            and out[-1][2].lstrip().startswith("//")
            and start == out[-1][1] + 1
        ):
            out[-1][1] = end
            out[-1][2] += "\n" + chunk
        else:
            out.append([start, end, chunk])
    return [(start, chunk) for start, _, chunk in out]


def fragments(quote):
    """A quotation split at its elisions. The search has to find each side on its own."""
    parts = re.split(r"\s*\.\.\.\s*|\s*\[\.\.\.\]\s*", quote)
    return [norm(p) for p in parts if len(norm(p)) >= 12]


def quote_line(block, block_start, quote):
    """The first line of the quotation itself, and not the first line of its comment block.

    A report of the block is no use for a check of a claim. A file-level @brief can run eighty lines,
    and the reader has to hunt for the sentence. The call matches the quotation back into the raw
    block through the comment leaders and the wrap, and returns the line where it lands.
    """
    tokens = [re.escape(t) for t in quote.split()[:5] if t]
    if not tokens:
        return block_start
    between = r"(?:[ \t]*(?:\n[ \t]*(?://+|\*+)?)?[ \t]*)"
    hit = re.search(between.join(tokens), block)
    return block_start + block.count("\n", 0, hit.start()) if hit else block_start


def verdict(frags, num):
    """'verbatim', 'retyped', 'differs', or None when the tree has no copy of the RFC."""
    body = corpus(num)
    if body is None:
        return None
    forms, bag = body
    if any(all(f in form for f in frags) for form in forms):
        return "verbatim"
    if all(words(f) in bag for f in frags):
        return "retyped"
    return "differs"


def sources():
    """Every .c and .h under src/, in a stable order."""
    for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, "src")):
        dirnames[:] = sorted(dirnames)
        for name in sorted(filenames):
            if name.endswith((".c", ".h")):
                path = os.path.join(dirpath, name)
                yield os.path.relpath(path, ROOT).replace("\\", "/"), path


def file_context(blocks):
    """The RFCs that the file's own head comment names.

    A block often cites a bare "sec 5.4.2" and means the subject document of the FILE. The file dad.h
    quotes six RFC 4862 sections that way, and never names 4862 again after its @file line. A read of
    only the RFCs in the same block checks those against the last mention, which was RFC 4291. It then
    reports six correct quotations as inventions. The head comment is the absent context.
    """
    for lineno, block in blocks:
        if "@file" in block or "@brief" in block:
            return RFC_REF.findall(unwrap(block))
    return []


def scan():
    """Every quotation, with what became of it."""
    found, unpaired, skipped, unvendored = [], [], 0, 0
    for rel, path in sources():
        text = io.open(path, encoding="utf-8").read()
        blocks = comment_blocks(text)
        context = file_context(blocks)
        for lineno, block in blocks:
            prose = unwrap(block)
            refs = RFC_REF.findall(prose)
            if not refs:
                continue
            marks = [i for i, ch in enumerate(prose) if ch == '"']
            if len(marks) % 2:
                if len(marks) >= 3:
                    unpaired.append((rel, lineno))
                continue
            for a, b in zip(marks[0::2], marks[1::2]):
                quote = prose[a + 1 : b].strip()
                if (
                    len(quote) < 12
                    or " " not in quote
                    or NOT_PROSE.search(quote)
                    or LEADS_WITH_PUNCT.match(quote)
                ):
                    skipped += 1
                    continue
                frags = fragments(quote)
                if not frags:
                    skipped += 1
                    continue
                order, seen = [], set()
                for num in RFC_REF.findall(prose[:a])[::-1] + refs + context:
                    if num not in seen:
                        seen.add(num)
                        order.append(num)
                results = [(num, verdict(frags, num)) for num in order]
                if all(v is None for _, v in results):
                    unvendored += 1
                    continue
                for rank in ("verbatim", "retyped"):
                    hit = next((num for num, v in results if v == rank), None)
                    if hit:
                        found.append(
                            (rel, quote_line(block, lineno, quote), hit, quote, rank)
                        )
                        break
                else:
                    found.append(
                        (
                            rel,
                            quote_line(block, lineno, quote),
                            order[0],
                            quote,
                            "differs",
                        )
                    )
    return found, unpaired, skipped, unvendored


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument(
        "--check", action="store_true", help="exit nonzero when any quotation differs"
    )
    ap.add_argument(
        "--list", action="store_true", help="print the matches too, not just the misses"
    )
    args = ap.parse_args()

    found, unpaired, skipped, unvendored = scan()
    tally = collections.Counter(rank for _, _, _, _, rank in found)

    print("quotations checked against a vendored RFC : {}".format(len(found)))
    print("  verbatim                               : {}".format(tally["verbatim"]))
    print("  retyped, same words                    : {}".format(tally["retyped"]))
    print("  WORDS DIFFER                           : {}".format(tally["differs"]))
    print("not prose, skipped                       : {}".format(skipped))
    print("RFC not vendored                         : {}".format(unvendored))
    print("blocks skipped, quote marks do not pair  : {}".format(len(unpaired)))

    if args.list:
        print("\n--- matched ---")
        for rel, lineno, num, quote, rank in found:
            if rank != "differs":
                print(
                    "{:<9} {}:{}  RFC {}\n    {}".format(
                        rank, rel, lineno, num, quote[:150]
                    )
                )

    differs = [f for f in found if f[4] == "differs"]
    if differs:
        print("\n" + "=" * 94)
        print("WORDS DIFFER - a paraphrase in quotation marks, or the wrong RFC named")
        print("=" * 94)
        for rel, lineno, num, quote, _ in differs:
            print("{}:{}  says RFC {}".format(rel, lineno, num))
            print("    {}".format(quote[:230]))

    if unpaired:
        print("\n" + "=" * 94)
        print(
            "NOT CHECKED - the quote marks in these blocks do not pair. Read them by hand"
        )
        print("=" * 94)
        for rel, lineno in unpaired:
            print("  {}:{}".format(rel, lineno))

    return 1 if (args.check and differs) else 0


if __name__ == "__main__":
    sys.exit(main())
