#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The prose view of a file: comments, tex bodies, and the lines that are neither.
#

import re

from .files import DASH_SUFFIXES, HEADER_SUFFIXES, MATLAB_SUFFIXES, SEMICOLON_SUFFIXES, build_file, hash_file
from .legal import legal_blank
from .quoting import QUIET_CLOSE, quieted



# The audit on the mechanism above, because the mechanism is easy to misuse. A marker pair protects
# a quotation, and a quotation has edges: it opens and closes where a sentence does. A pair that
# somebody uses to silence a finding lands wherever the token sits, in the middle of a sentence. A
# correct pair closes on a finished sentence; a misused one closes on a fragment.
#
# The test takes only the closing marker. An opening marker sits above the quoted material in both
# shapes, and tells them apart from nothing.
#
# Both halves of the tell have to agree: no punctuation that ends a sentence before the
# marker, and a lowercase word after it. Either half alone fires on a table that ends in a bracket,
# or on a paragraph that happens to open lowercase.
#
# A report, and never an error. The evidence is six pairs, four correct against two misused. The
# failure mode is a legitimate quotation of a fragment, which a writer can really want. The one
# correct pair that quotes two words closes cleanly because its author wrote the sentence around it
# to close cleanly. That will not hold for each future one. A rise of this to breaking needs more
# pairs of proof, and not more confidence about six.
SENTENCE_END = (".", "?", "!", ":", ";", '"', "'", ")", "`")
CONTINUATION = re.compile(r"^[a-z]")


def near_marker(lines, at, step):
    """The nearest line with text on one side of a marker, without its comment marker.

    The walk steps over blank lines and bare comment markers. A pair set off by an empty comment line
    above and below is the shape that reads best. A stop on one would report each block that its
    author laid out with any care.
    """
    walk = at + step
    while 0 <= walk < len(lines):
        body = lines[walk].strip().lstrip("#/*%").strip()
        if body:
            return body
        walk += step
    return None


def marker_edges(lines):
    """Findings for a quiet block whose closing marker cuts a sentence in half."""
    found = []
    for at, line in enumerate(lines):
        if QUIET_CLOSE not in line:
            continue
        before = near_marker(lines, at, -1)
        after = near_marker(lines, at, 1)
        if (before is None) or (after is None):
            continue
        if before.endswith(SENTENCE_END) or not CONTINUATION.match(after):
            continue
        found.append(
            (
                at + 1,
                "quiet block closes in the middle of a sentence. A marker pair "
                "protects a quotation, and this pair is hiding a finding",
            )
        )
    return found


# The environments of a listing. A listing holds code and no sentence. Each line from the opener to
# the closer is blank, and a finding does not point into a listing.
LISTING_OPEN = re.compile(r"\\begin\s*\{(Verbatim|BVerbatim|LVerbatim|verbatim|lstlisting|minted)\*?\}")
LISTING_CLOSE = re.compile(r"\\end\s*\{(Verbatim|BVerbatim|LVerbatim|verbatim|lstlisting|minted)\*?\}")


def tex_prose(lines):
    """A LaTeX source with its markup blanked and its sentences left, with the same line numbers.

    A .tex file is prose all the way down, unlike a source file where prose sits in the comments. The
    markup has to come out, and only the markup that is not language. A \\textbf or an \\emph wraps a
    sentence that somebody wrote, and it stays. A \\texttt wraps a path and a \\label wraps an
    identifier, and a read of either as prose reports findings against a filename.

    The math goes whole. A displayed equation is symbols, and an inline $x$ carries no sentence.

    Nothing here parses TeX. It removes the constructs that give false findings and leaves the rest,
    the same trade as prose_only already makes about string literals in source.
    """
    retained = []
    # A code block typesets each of its lines as written. Its lines are code and no prose, and its
    # opening and closing lines go with it
    listing = False
    for line in lines:
        # A line of a listing, the opener and the closer with it, is blank
        if listing or LISTING_OPEN.search(line):
            listing = not LISTING_CLOSE.search(line)
            retained.append("")
            continue
        held = line

        # Comment to end of line, on an unescaped percent. A note to a co-author is prose, worth a
        # check. It is also where a stray brace or a half sentence lives. It goes with
        # the markup, and the report does not count it.
        held = re.sub(r"(?<!\\)%.*$", "", held)

        # Math, inline and displayed. Done before commands, since a command inside math goes with
        # it.
        held = re.sub(r"\$\$.*?\$\$", " ", held)
        held = re.sub(r"(?<!\\)\$.*?(?<!\\)\$", " ", held)
        held = re.sub(r"\\\[.*?\\\]", " ", held)
        held = re.sub(r"\\\(.*?\\\)", " ", held)

        # A quotation in TeX's own markup, ``like this'', is a sentence somebody else wrote, and it
        # goes the way a string literal goes in source. TeX marks the quotation itself, and no
        # comment in the file has to.
        held = re.sub(r"``.*?''", " ", held)

        # Commands whose braces hold an identifier and never a sentence. The argument goes with the
        # command. \allowbreak{} appears mid-path in this tree's citations and would otherwise leave
        # its fragments behind as words.
        held = re.sub(
            r"\\(texttt|verb|url|href|path|label|ref|eqref|cite\w*|input|include|"
            r"includegraphics|usepackage|documentclass|bibliography\w*|hypersetup|"
            r"newcommand|renewcommand|def|allowbreak|textbackslash)\s*(\[[^\]]*\])?"
            r"(\{[^{}]*\})*",
            " ",
            held,
        )

        # Environment openers and closers, which name the environment and carry no sentence.
        held = re.sub(
            r"\\(begin|end)\s*\{[^{}]*\}(\[[^\]]*\])?(\{[^{}]*\})*", " ", held
        )

        # Each other command keeps its content, since \textbf{a sentence} is a sentence. The
        # command name itself goes, and so do the braces around it.
        held = re.sub(r"\\[A-Za-z@]+\s*(\[[^\]]*\])?", " ", held)
        held = held.replace("{", " ").replace("}", " ")

        # Alignment and cell separators in a table, which glue unrelated words into a phrase.
        held = held.replace("&", " ").replace("\\\\", " ")

        retained.append(held)
    return quieted(retained)


# A quoted or apostrophized span, blanked before the search for a `#`. A hash inside a string does
# not read as a comment marker. From ai_words.py, which this pass replaces.
STRING_SPAN = re.compile(r"\"(?:[^\"\\]|\\.)*\"|'(?:[^'\\]|\\.)*'")


def marked_tail(line, mark):
    """The comment that the character `mark` opens on one line, or empty where there is none.

    The mark has to open a word: at the start of the line, or after whitespace. Without that rule,
    `$#` in a shell script and `${#name}` in shell and CMake read as comment markers. Then the check
    reads a run of argument arithmetic as prose.

    The call masks strings first. `message("count: #1")` does not read as a comment either.
    """
    masked = STRING_SPAN.sub(lambda hit: " " * len(hit.group(0)), line)
    for at, character in enumerate(masked):
        if character != mark:
            continue
        if at == 0 or masked[at - 1].isspace():
            return line[at:]
    return ""


def hash_tail(line):
    """The `#` comment on one line, or empty where there is none."""
    return marked_tail(line, "#")


def dash_prose(lines):
    """The comment text of a Lean or a VHDL file, with the code blanked and the line numbers kept.

    Both write a `--` comment to the end of the line. Lean also writes a `/- -/` block, and a block
    can hold a block. The doc forms `/-- -/` and `/-! -/` are blocks too. The marks become spaces, because the
    checker reads `--` as a dash. The reader skips a `"` string, and a mark inside it opens nothing.
    """
    retained = []
    depth = 0
    for line in lines:
        stored = []
        at = 0
        while at < len(line):
            two = line[at:at + 2]
            if depth:
                if two == "/-":
                    depth += 1
                    stored.append("  ")
                    at += 2
                elif two == "-/":
                    depth -= 1
                    stored.append("  ")
                    at += 2
                else:
                    stored.append(line[at])
                    at += 1
                continue
            if two == "--":
                stored.append("  " + line[at + 2:])
                break
            if two == "/-":
                depth = 1
                stored.append("  ")
                at += 2
                # The `-` of `/--` and the `!` of `/-!` mark a doc block. They are not prose.
                if at < len(line) and line[at] in "-!":
                    stored.append(" ")
                    at += 1
                continue
            if line[at] == '"':
                close = line.find('"', at + 1)
                at = len(line) if close < 0 else close + 1
                continue
            stored.append(" ")
            at += 1
        retained.append("".join(stored) if "".join(stored).strip() else "")
    return retained


def matlab_prose(lines):
    """The comment text of a MATLAB file, with the code blanked and the line numbers kept.

    MATLAB writes a `%` comment to the end of the line, and a `%{` line and a `%}` line hold a block
    between them. The mark becomes a space.
    """
    retained = []
    in_block = False
    for line in lines:
        stripped = line.strip()
        if stripped == "%{":
            in_block = True
            retained.append("")
            continue
        if in_block:
            in_block = stripped != "%}"
            retained.append(line if in_block else "")
            continue
        tail = marked_tail(line, "%")
        retained.append(" " + tail[1:] if tail else "")
    return retained


def comment_prose(lines):
    """The comment text of a build file, with the rest blanked, and with the same line numbers.

    Blanked, and thus a finding still names the line that a reader has to open. Handles the `#` form
    that shell, CMake, YAML and make all share, and PowerShell's `<# ... #>` block.

    The call drops a shebang. It is the only line of a shell script that is an instruction to the
    kernel and not a sentence. The line `#!/usr/bin/env python3` reported nothing, and the read took
    it each time.

    BY DESIGN, THE CHECK DOES NOT READ THE CMake STRING. A CMakeLists.txt can put a banned phrase
    inside a `set(... CACHE BOOL "...")` description, which is a string that reaches a person through
    `ccmake`. A read of it needs a CMake parser, and a guess at one would report each quoted path in
    each add_custom_command. Named here because it is a known gap, and not an oversight.
    """
    retained = []
    in_block = False
    for at, line in enumerate(lines):
        if at == 0 and line.startswith("#!"):
            retained.append("")
            continue
        if in_block:
            retained.append(line)
            if "#>" in line:
                in_block = False
            continue
        if "<#" in line:
            in_block = "#>" not in line
            retained.append(line)
            continue
        retained.append(hash_tail(line))
    return retained


def c_code_of(line):
    """The C line `line` with the text of each string and character literal turned to spaces.

    The search for the comment markers takes this form. A `/*` inside a literal, as the `"%s/*"` of a
    folder walk, does not open a block, and a `//` inside a literal does not open a comment. A literal
    does not go past the end of its line. The text of a comment on the line stays as it is, and a
    quote inside a comment does not open a literal.
    """
    masked = []
    at = 0
    while at < len(line):
        two = line[at:at + 2]
        if two == "//":
            masked.append(line[at:])
            break
        if two == "/*":
            close = line.find("*/", at + 2)
            end = len(line) if close < 0 else close + 2
            masked.append(line[at:end])
            at = end
            continue
        character = line[at]
        if character not in "\"'":
            masked.append(character)
            at += 1
            continue
        masked.append(character)
        at += 1
        while at < len(line) and line[at] != character:
            masked.append("  " if (line[at] == "\\" and at + 1 < len(line)) else " ")
            at += 2 if line[at] == "\\" else 1
        if at < len(line):
            masked.append(character)
            at += 1
    return "".join(masked)


def prose_only(path, lines, ledger=None):
    """The comment and docstring lines of a source file, with the code blanked out.

    The line numbers stay, because the call replaces code with an empty string and does not drop it.
    A finding still points at the line that a reader has to open. Crude about string literals by
    design: a banned word inside one is worth a look, since it is usually output text.

    THE LEGAL BLANK HAPPENS HERE AND NOWHERE ELSE, on each branch, and that keeps a skip out of each
    of the four stages. The calls em_dashes, markdown_leftovers and banned_tokens all read what this
    returns. An em dash inside a copyright grant and a British form inside one go quiet together, by
    one rule. The calls empty_tables and dead_links read the raw lines. A table
    and a link are structure, and a legal block holds neither.
    """
    if path.endswith(".md"):
        return legal_blank(quieted(lines), path, ledger)
    if path.endswith(".tex"):
        return legal_blank(tex_prose(lines), path, ledger)
    # Tested before .py, because a build file can have a name or an extension, and a .py always has one.
    if build_file(path) or hash_file(path):
        return legal_blank(quieted(comment_prose(lines)), path, ledger)
    # A table or a word list: only a line that starts with `#` is a header comment.
    if path.endswith(HEADER_SUFFIXES):
        return legal_blank(quieted([line if line.startswith("#") else "" for line in lines]), path, ledger)
    if path.endswith(DASH_SUFFIXES):
        return legal_blank(quieted(dash_prose(lines)), path, ledger)
    if path.endswith(MATLAB_SUFFIXES):
        return legal_blank(quieted(matlab_prose(lines)), path, ledger)
    if path.endswith(SEMICOLON_SUFFIXES):
        tails = (marked_tail(line, ";") for line in lines)
        return legal_blank(quieted([" " + tail[1:] if tail else "" for tail in tails]), path, ledger)

    retained = []
    in_block = False
    for line in lines:
        stripped = line.strip()
        if path.endswith(".py"):
            # Count the markers on the line, and do not test its start and end. The earlier form
            # closed a block on a test that the line was longer than five characters. A closing
            # triple quote on its own line measured three, and opened again the block that it closed.
            # The check then read each code line after the first multi-line docstring in a file as
            # prose. The line EM_DASH = "-" then reported itself as an em dash, and a
            # `for row in summary` reported itself as the filler phrase.
            #
            # A comment line outside a docstring opens none, whatever its text names. A comment that
            # names the marker as three literal quotes otherwise opened a block, and the check read
            # the code after it as prose.
            if not in_block and stripped.startswith("#"):
                retained.append(line)
                continue
            marks = stripped.count('"""') + stripped.count("'''")
            if marks:
                retained.append(line)
                # An odd count opens or closes. An even count is a docstring written on one line.
                if marks % 2:
                    in_block = not in_block
                continue
            retained.append(line if (in_block or stripped.startswith("#")) else "")
            continue

        # C and its headers. The read takes the markers off the line with its literals blanked. The
        # part of a line inside a block that is already open is comment text as it stands.
        if in_block:
            close = line.find("*/")
            code = line if close < 0 else line[:close + 2] + c_code_of(line[close + 2:])
        else:
            code = c_code_of(line)
        if "/*" in code:
            in_block = True
        was = in_block
        if "*/" in code:
            in_block = False
        if was or stripped.startswith("//"):
            retained.append(line)
        elif "//" in code:
            # A trailing // or ///< comment on a code line. The text from the first // outside a
            # literal to the end of the line is comment text, and the code before it is blank. The
            # line number of a finding stays the line a reader opens. The block test above reads a
            # trailing /* */ block.
            cut = code.index("//")
            tail = line[cut:]
            # A plain trailing // comment is a note on its own line of code, as a ///< comment is. It takes the
            # member mark. The STE stage then reads it as an item of its own, and not as one paragraph with the
            # notes of the next lines.
            retained.append(tail if tail.startswith(("///<", "//!<")) else "///<" + tail[2:])
        else:
            retained.append("")
    return legal_blank(quieted(retained), path, ledger)
