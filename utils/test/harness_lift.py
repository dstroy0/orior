# Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""The functions of a state machine that only read its records, taken out into modules that hold no state.

    harness.py source lift FILE --plan PLAN [--leave LEAVE] [--write]

FILE is the C file of the state machine. Its records are its static data, and they stay in it with each function that
writes one. The types of the records go into a header, with a struct of const pointers to the records. A function that
only reads goes into a module, and it reads the records through that struct. The compiler then refuses a write.

PLAN is a table with a tab between its fields. The lines `state`, `read`, `records` and `prefix` give the names:

    state	skeleton_state.h	SkeletonState
    read	skeleton_read.h	SkeletonReadCfg
    prefix	skeleton_read_	skeleton_editor_
    records	s_skeleton_editor	editor
    macro	TREE_FOUND	STATE_TREE_FOUND
    module	skeleton_read_tree.c	the tree	tree fold folder

A `prefix` line gives the start of the new names, and the start that an old name loses. A `records` line gives a record
its name in the struct. A `macro` line gives the name of a macro of the state header that takes the place of one of FILE.
A `module` line gives a file, what its head comment says, and the first words of the names that go there.

LEAVE has the name of a function a line that stays in FILE. Without --write, the command writes nothing and prints the
counts.
"""

import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

LICENSE = 2
WORD = re.compile(r"\b[A-Za-z_]\w*\b")
RECORD = re.compile(r"^static (?!const\b)(.*?)\b(s_\w+)((?:\[[^\]]*\])*)\s*(?:=|;)", re.S)


class Item:
    """One part of a C file at its top level: its kind, its name, its comment and its text."""

    def __init__(self, kind, name, comment, text):
        self.kind = kind
        self.name = name
        self.comment = comment
        self.text = text


def balanced(text):
    """1 where each bracket of `text` closes."""
    depth = 0
    for char in re.sub(r"//[^\n]*|\"(?:\\.|[^\"\\])*\"|'(?:\\.|[^'\\])*'", "", text):
        depth += (char in "({[") - (char in ")}]")
    return depth == 0


def items_of(text):
    """The parts of a C file in their order. Their texts with their comments give the file again."""
    lines = text.split("\n")
    items = []
    comment = []
    at = 0
    while at < len(lines):
        line = lines[at]
        if line.startswith("//"):
            comment.append(line)
            at += 1
            continue
        if not line.strip():
            if comment:
                items.append(Item("comment", "", "", "\n".join(comment)))
                comment = []
            items.append(Item("blank", "", "", line))
            at += 1
            continue
        end = at
        if line.startswith("#"):
            while lines[end].endswith("\\"):
                end += 1
            named = re.match(r"#\s*define\s+(\w+)(\()?", line)
            kind = ("macro" if named.group(2) else "define") if named else "hash"
            name = named.group(1) if named else ""
        else:
            while True:
                part = "\n".join(lines[at:end + 1])
                if balanced(part) and (lines[end].rstrip().endswith(";") or lines[end] == "}"):
                    break
                end += 1
            part = "\n".join(lines[at:end + 1])
            if line.startswith("typedef"):
                kind, name = "type", re.findall(r"(\w+)(?:\[[^\]]*\])*;\s*$", part)[-1]
            elif lines[end] == "}":
                kind, name = "function", re.search(r"(\w+)\(", part).group(1)
            elif RECORD.match(part):
                kind, name = "record", RECORD.match(part).group(2)
            elif re.match(r"static const\b", part) and re.search(r"\b(s_\w+)[^(]*(=|;)", part):
                kind, name = "table", re.search(r"\b(s_\w+)", part).group(1)
            elif part.startswith("_Static_assert"):
                kind, name = "assert", ""
            elif re.search(r"\w+\(", part):
                kind, name = "prototype", re.search(r"(\w+)\(", part).group(1)
            else:
                kind, name = "other", ""
        items.append(Item(kind, name, "\n".join(comment), "\n".join(lines[at:end + 1])))
        comment = []
        at = end + 1
    if comment:
        items.append(Item("comment", "", "", "\n".join(comment)))
    return items


def joined(items):
    """The text of the parts `items`."""
    return "\n".join((item.comment + "\n" if item.comment else "") + item.text for item in items)


def bare(text):
    """The code of `text` with no comments and no strings."""
    return re.sub(r"//[^\n]*|\"(?:\\.|[^\"\\])*\"", " ", text)


def parts_of(text):
    """The arguments of a call, split at the commas that stand in no bracket."""
    parts = []
    depth = 0
    start = 0
    at = 0
    while at < len(text):
        char = text[at]
        if char in "\"'":
            at += 1
            while text[at] != char:
                at += 2 if text[at] == "\\" else 1
        depth += (char in "({[") - (char in ")}]")
        if (char == ",") and (depth == 0):
            parts.append(text[start:at])
            start = at + 1
        at += 1
    parts.append(text[start:])
    return [part.strip() for part in parts]


class Function:
    """A function: its result, its parameters as (type, name), and its body from its first bracket."""

    def __init__(self, item):
        head, _, body = item.text.partition("\n{")
        self.item = item
        self.body = "{" + body
        opened = head.index("(")
        self.result = re.sub(r"\s+", " ", head[:head.rindex(item.name, 0, opened + 1)]).strip()
        inside = head[opened + 1:head.rindex(")")]
        self.simple = "(" not in inside
        self.parameters = []
        for part in parts_of(re.sub(r"\s+", " ", inside)) if self.simple else []:
            if part in ("void", ""):
                continue
            array = re.search(r"\[[^\]]*\]$", part)
            name = re.search(r"(\w+)(?:\[[^\]]*\])*$", part).group(1)
            kind = part[:part.rindex(name)].strip()
            kind = re.sub(r"\*\s*const$", "*", kind)
            self.parameters.append((kind + (" *" if array else ""), name))
        self.code = bare(self.body)
        self.members = {}

    def member(self, kind):
        """The type `kind` as that of a member, with no const of its own."""
        return kind if "*" in kind else re.sub(r"^const ", "", kind)


def plan_read(path):
    """The fields of the lines of a plan, by the first word of each line."""
    plan = {}
    with open(path, encoding="utf-8") as handle:
        for line in handle:
            fields = line.rstrip("\n").split("\t")
            if len(fields) > 1:
                plan.setdefault(fields[0], []).append(fields[1:])
    return plan


def writes(code, records):
    """1 where `code` takes a record through a pointer that can write, or gives one a value."""
    for name in set(WORD.findall(code)) & records:
        if re.search(r"(?<!const )\b\w+ \*const \w+ = &?" + name + r"\b", code):
            before = re.search(r"([\w ]+)\*const \w+ = &?" + name + r"\b", code).group(1)
            if "const" not in before:
                return True
        if re.search(r"(?<![\w.>])" + name + r"(?:(?:->|\.)\w+|\[[^\]]*\])*\s*(?:[-+|&^*]|<<|>>)?=(?!=)", code):
            return True
    return False


class Lift:
    """The file of a state machine, its plan, and the functions that can leave it."""

    def __init__(self, path, plan, leave):
        self.path = path
        self.folder = os.path.dirname(path)
        with open(os.path.join(ROOT, path), encoding="utf-8", newline="") as handle:
            self.items = items_of(handle.read())
        self.plan = plan
        self.state_file, self.state_type = plan["state"][0]
        self.read_file, self.read_type = plan["read"][0]
        self.prefix, self.loses = plan["prefix"][0]
        self.macros = dict(plan.get("macro", []))
        self.renamed = dict(plan.get("records", []))
        self.functions = {item.name: Function(item) for item in self.items if item.kind == "function"}
        self.records = {item.name: RECORD.match(item.text) for item in self.items if item.kind == "record"}
        self.tables = {item.name for item in self.items if item.kind == "table"}
        self.local_macros = {item.name for item in self.items if item.kind == "macro"}
        self.reasons = {}
        self.moved = self.chosen(leave)

    def member_of(self, record):
        """The name of the record in the struct of the state."""
        return self.renamed.get(record, record[2:])

    def shape_of(self, record):
        """`struct` for one record, `array` for a table, `pointer` for a pointer, and `number` for another type."""
        kind = self.records[record].group(1).strip()
        if self.records[record].group(3):
            return "pointer" if kind.endswith("*") else "array"
        if "*" in kind:
            return "pointer"
        return "struct" if re.match(r"[A-Z]", kind.split()[-1]) else "number"

    def module_of(self, name):
        """The module of the function `name`, from the first word of its name with no prefix, or None."""
        words = re.sub("^(?:%s)" % self.loses, "", name).split("_")
        for module, _, starts in self.plan["module"]:
            if words[0] in starts.split():
                return module
        return None

    def refused(self, name):
        """The reason why the function `name` stays, or an empty text."""
        function = self.functions[name]
        code = function.code
        if not function.item.text.startswith("static"):
            return "a call of the header"
        if not function.simple:
            return "a parameter is a function"
        if self.module_of(name) is None:
            return "no module"
        if re.search(r"\bstatic (?!const\b)", code):
            return "a static of its own"
        used = set(WORD.findall(code))
        if writes(code, set(self.records)):
            return "writes"
        if any(self.shape_of(record) == "pointer" for record in used & set(self.records)):
            return "a record is a pointer"
        if re.search(r"sizeof\((%s)\)" % "|".join(self.records), code):
            return "the size of a record"
        if (used & self.local_macros) - set(self.macros):
            return "a macro of the file"
        if used & self.tables:
            return "a table of the file"
        if "state" in used and not re.search(r"\.state\b|->state\b", code):
            return "a name of the lift"
        return ""

    def chosen(self, leave):
        """The names of the functions that leave. Each function that one of them calls leaves too, or has a header."""
        moved = set()
        for name in self.functions:
            reason = "left" if name in leave else self.refused(name)
            if reason:
                self.reasons[name] = reason
            else:
                moved.add(name)
        # a name that stands with no call gives its address, and the new function has another type
        whole = "\n".join(bare(item.text) for item in self.items if item.kind != "prototype")
        for name in sorted(moved):
            if re.search(r"\b" + name + r"\b(?!\()", whole):
                self.reasons[name] = "its address is taken"
                moved.discard(name)
        kinds = {}
        for name in moved:
            for kind, parameter in self.functions[name].parameters:
                kinds.setdefault(parameter, set()).add(self.functions[name].member(kind))
        members = {}
        for name in sorted(moved):
            function = self.functions[name]
            for kind, parameter in function.parameters:
                kind = function.member(kind)
                # a parameter that some calls only read and others write has a member for each
                written = ("*" in kind) and not kind.startswith("const ") and (len(kinds[parameter]) > 1)
                member = parameter + "_out" if written and not parameter.endswith("_out") else parameter
                function.members[parameter] = member
                if members.setdefault(member, kind) != kind:
                    self.reasons[name] = "the parameter %s has two types" % parameter
                    moved.discard(name)
        while True:
            stays = {name for name in moved
                     if (set(WORD.findall(self.functions[name].code)) & set(self.functions)) - moved - {name}}
            if not stays:
                return moved
            for name in stays:
                self.reasons[name] = "calls a function that stays"
            moved -= stays

    def new_name(self, name):
        """The name of the function `name` in its module."""
        return self.prefix + re.sub("^(?:%s)" % self.loses, "", name)

    def calls_written(self, text, inside):
        """`text` with each call of a moved function written for its new parameter."""
        found = re.compile(r"\b(%s)\(" % "|".join(sorted(self.moved, key=len, reverse=True)))
        out = []
        at = 0
        while True:
            match = found.search(text, at)
            if not match:
                out.append(text[at:])
                return "".join(out)
            depth = 1
            end = match.end()
            while depth:
                depth += (text[end] in "([{") - (text[end] in ")]}")
                end += 1
            given = parts_of(self.calls_written(text[match.end():end - 1], inside))
            function = self.functions[match.group(1)]
            out.append(text[at:match.start()] + self.new_name(match.group(1)) + "(")
            if not function.parameters:
                out.append("args" if inside else "&s_read")
            else:
                members = ", ".join(".%s = %s" % (function.members[name], value)
                                    for (_, name), value in zip(function.parameters, given))
                out.append("&(%s){.state = %s, %s}" % (self.read_type, "args->state" if inside else "&s_state",
                                                       members))
            out.append(")")
            at = end

    def body_written(self, name):
        """The body of the function `name` in its module."""
        function = self.functions[name]
        text = function.body
        for macro, own in self.macros.items():
            text = re.sub(r"\b%s\(" % macro, own + "(", text)
        # a parameter with the name of the new one goes first, as the others get that name before them
        for _, parameter in sorted(function.parameters, key=lambda pair: pair[1] != "args"):
            given = re.search(r"(?<![\w.>*])" + parameter + r"\s*(?:[-+|&^*]|<<|>>)?=(?!=)", function.code)
            if given:
                raise ValueError("%s gives its parameter %s a value" % (name, parameter))
            text = re.sub(r"(?<![\w.>])" + parameter + r"\b(?!\()", "args->" + function.members[parameter], text)
        for record in sorted(set(WORD.findall(function.code)) & set(self.records), key=len, reverse=True):
            place = "args->state->" + self.member_of(record)
            shape = self.shape_of(record)
            if shape == "struct":
                text = re.sub(r"(?<![\w])" + record + r"\.", place + "->", text)
                text = re.sub(r"&" + record + r"\b", place, text)
                text = re.sub(r"\b" + record + r"\b", "(*" + place + ")", text)
            else:
                text = re.sub(r"\b" + record + r"\b", place if shape == "array" else "(*" + place + ")", text)
        text = self.calls_written(text, True)
        if not re.search(r"\bargs\b", bare(text)):
            text = "{\n    (void)args;" + text[1:]
        return text

    def comment_of(self, name):
        """The comment of the function `name`, that of its prototype before that of its definition."""
        for kind in ("prototype", "function"):
            for item in self.items:
                if (item.kind == kind) and (item.name == name) and item.comment:
                    return re.sub(r"\s*\(%s\)" % re.escape(os.path.basename(self.path)), "", item.comment)
        return "// the function %s of the state machine" % name

    def names_used(self, texts):
        """The names in `texts`."""
        return set(WORD.findall(bare("\n".join(texts))))

    def head(self, file, says):
        """The license and the head comment of a file."""
        license_lines = self.items[0].text.split("\n") if self.items[0].kind == "comment" else \
            self.items[0].comment.split("\n")
        return "\n".join(license_lines[:LICENSE]) + "\n// %s: %s" % (file, says)

    def written(self):
        """The new files by their paths, the file of the state machine among them."""
        files = {}
        used = sorted({record for name in self.moved
                       for record in set(WORD.findall(self.functions[name].code)) & set(self.records)})
        types = [item for item in self.items if item.kind == "type"]
        bodies = {name: self.body_written(name) for name in self.moved}
        wanted = self.names_used([item.text for item in types] + list(bodies.values()))
        for macro in self.items:
            if macro.kind == "macro" and macro.name in self.macros and self.macros[macro.name] in wanted:
                wanted |= self.names_used([macro.text])
        defines = [item for item in self.items if item.kind == "define"]
        size = -1
        while size != len(wanted):
            size = len(wanted)
            for item in defines:
                if item.name in wanted:
                    wanted |= self.names_used([item.text])
        lifted = {id(item) for item in types} | {id(item) for item in defines if item.name in wanted}
        includes = [item.text for item in self.items if item.kind == "hash" and "#include" in item.text]
        guard = re.sub(r"\W", "_", "R2D_" + self.state_file).upper()
        state = [self.head(self.state_file, "the records of the state machine of %s. The records stay in that file.\n"
                           "// Another file reads them through the const pointers of %s" %
                           (os.path.basename(self.path), self.state_type)),
                 "#ifndef %s\n#define %s" % (guard, guard), "\n".join(includes), ""]
        for item in self.items:
            if id(item) in lifted:
                state.append((item.comment + "\n" if item.comment else "") + item.text + "\n")
        state.append("// the records, each through a pointer that cannot write\ntypedef struct\n{")
        for record in used:
            kind = re.sub(r"\s+", " ", self.records[record].group(1)).strip()
            bounds = re.sub(r"^\[[^\]]*\]", "", self.records[record].group(3))
            name = self.member_of(record)
            state.append("    const %s %s;" % (kind, "(*%s)%s" % (name, bounds) if bounds else "*" + name))
        state.append("} %s;\n\n#endif\n" % self.state_type)
        files[self.state_file] = "\n".join(state)
        files[self.read_file] = self.read_written()
        for module, says, _ in self.plan["module"]:
            names = [item.name for item in self.items
                     if item.kind == "function" and item.name in self.moved and self.module_of(item.name) == module]
            if names:
                text = [self.head(module, says), '#include "%s"\n' % self.read_file]
                for name in names:
                    result = re.sub(r"^static ", "", self.functions[name].result)
                    text.append("%s%s%s(const %s *args)\n%s\n" % (result, "" if result.endswith("*") else " ",
                                                                self.new_name(name), self.read_type, bodies[name]))
                files[module] = "\n".join(text)
        files[os.path.basename(self.path)] = self.rest_written(lifted, used)
        return files

    def read_written(self):
        """The header of the modules: the parameter of the calls and their prototypes."""
        guard = re.sub(r"\W", "_", "R2D_" + self.read_file).upper()
        members = {}
        for name in sorted(self.moved):
            for kind, parameter in self.functions[name].parameters:
                members[self.functions[name].members[parameter]] = self.functions[name].member(kind)
        text = [self.head(self.read_file, "what the state machine of %s shows and answers. Each call reads the\n"
                          "// records through `state` and holds no state" % os.path.basename(self.path)),
                "#ifndef %s\n#define %s\n#include \"%s\"\n" % (guard, guard, self.state_file),
                "// the records, and the values that a call takes\ntypedef struct\n{\n    const %s *state;" %
                self.state_type]
        for parameter, kind in members.items():
            text.append("    %s%s%s;" % (kind, "" if kind.endswith("*") else " ", parameter))
        text.append("} %s;\n" % self.read_type)
        for item in self.items:
            if (item.kind == "macro") and (item.name in self.macros):
                own = re.sub(r"\b%s\b" % item.name, self.macros[item.name], item.text)
                for record in self.records:
                    own = re.sub(r"\b" + record + r"\.", "args->state->" + self.member_of(record) + "->", own)
                text.append((item.comment + "\n" if item.comment else "") + own + "\n")
        for item in self.items:
            if (item.kind == "function") and (item.name in self.moved):
                result = re.sub(r"^static ", "", self.functions[item.name].result)
                text.append("%s\n%s%s%s(const %s *args);" % (self.comment_of(item.name), result,
                                                          "" if result.endswith("*") else " ",
                                                          self.new_name(item.name), self.read_type))
        text.append("\n#endif\n")
        return "\n".join(text)

    def rest_written(self, lifted, used):
        """The file of the state machine with no moved function and no moved type."""
        out = []
        for at, item in enumerate(self.items):
            gone = (id(item) in lifted) or ((item.kind in ("function", "prototype")) and (item.name in self.moved))
            if gone:
                following = self.items[at + 1] if at + 1 < len(self.items) else None
                if (item.kind == "prototype") and following and (following.kind == "prototype") and \
                        not following.comment:
                    following.comment = item.comment
                continue
            out.append(Item(item.kind, item.name, item.comment, item.text))
        last = max(at for at, item in enumerate(out) if item.kind == "hash" and "#include" in item.text)
        out.insert(last + 1, Item("other", "", "\n// the records and the calls that read them, whose values stand at "
                                  "the end of the file",
                                  "static const %s s_state;\nstatic const %s s_read;" %
                                  (self.state_type, self.read_type)))
        text = joined(out)
        head, rest = text.split("static const %s s_read;" % self.read_type, 1)
        text = head + "static const %s s_read;" % self.read_type + self.calls_written(rest, False)
        text = re.sub(r"\n{3,}", "\n\n", text).rstrip("\n") + "\n"
        pointers = ["    .%s = %s%s," % (self.member_of(record), "" if self.shape_of(record) == "array" else "&", record)
                    for record in used]
        text += "\nstatic const %s s_state = {\n%s\n};\nstatic const %s s_read = {.state = &s_state};\n" % (
            self.state_type, "\n".join(pointers), self.read_type)
        return re.sub(r'(#include "[^"\n]+"\n)(?=\n// the records and the calls)',
                      lambda match: match.group(1) + '#include "%s"\n' % self.read_file, text, count=1)


def cmd_source_lift(a):
    leave = set()
    if a.leave:
        with open(a.leave, encoding="utf-8") as handle:
            leave = {line.strip() for line in handle if line.strip()}
    lift = Lift(a.file, plan_read(a.plan), leave)
    counts = {}
    for name, reason in lift.reasons.items():
        counts.setdefault(re.sub(r"parameter \w+ has", "parameter has", reason), []).append(name)
    for reason, names in sorted(counts.items(), key=lambda pair: -len(pair[1])):
        print("  stay %4d: %s" % (len(names), reason))
        if a.names:
            print("    " + " ".join(sorted(names)))
    files = lift.written()
    for file, text in files.items():
        print("  %6d lines %s" % (text.count("\n"), file))
    print("%d functions leave %s" % (len(lift.moved), a.file))
    if a.write:
        for file, text in files.items():
            with open(os.path.join(ROOT, lift.folder, file), "w", encoding="utf-8", newline="") as handle:
                handle.write(text)
        print("written")
    return 0


def register(source):
    """The lift command added to the source group's subparsers."""
    p = source.add_parser("lift", help="the functions of a state machine that only read taken out into modules")
    p.add_argument("file", help="the C file of the state machine, from the top of the tree")
    p.add_argument("--plan", required=True, help="the table of the new files and names")
    p.add_argument("--leave", default="", help="a file with a function a line that stays")
    p.add_argument("--names", action="store_true", help="the names of the functions that stay, with their reasons")
    p.add_argument("--write", action="store_true", help="the files written; else the counts alone")
    p.set_defaults(fn=cmd_source_lift)
