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

A second run takes the functions that write a record too. Its plan has two more lines. `keep` gives the records that
no function outside of FILE writes, and `reads` gives the parameter and the header of the first run:

    keep	s_skeleton_editor
    reads	SkeletonReadCfg	skeleton_read.h	s_read

Each call then gets the records that it writes from its caller, as pointers that can write. It reads each other record
through the const pointers, and the state header gets the ones that it does not have.

With a line `callbacks`, a function that a read of a text calls back goes too. Each place that gives it must give a
context after it. The read then gets a use of skeleton_text.h with the parameter of the call and that context.

With a line `entries` and a count of lines, a call of the header of FILE that is longer goes too. FILE keeps the call
with one statement, and its body has the end `_called` on its name.

The line `one` gives records of which a function can write one at most. A function that writes two of them changes the
state from one thing to another, and it stays in FILE.

The lines `due` give transitions that stay in FILE, each a function with no parameter, and the constant of each:

    due	skeleton_editor_tree_read	SKELETON_DUE_TREE_READ
    queue	s_due	skeleton_due_put	skeleton_editor_due_done

A function whose last work is such a transition can leave. It puts the constant into the queue through the second name
of `queue`. FILE keeps the name of the function, which calls the new one and then does each transition of the queue.

A line of WRITES has a function and a record that it writes, with a tab between them. The compiler shows such a write
where the names do not.

LEAVE has the name of a function a line that stays in FILE. Without --write, the command writes nothing and prints the
counts.
"""

import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

LICENSE = 2
# the end of the name of a member whose name another type has
ENDS = {"unsigned long long": "_u64", "unsigned int": "_u32", "int": "_i32", "float": "_f32", "double": "_f64"}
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
        # a parameter that is a function has its type with an @ in the place of its name
        self.simple = not re.search(r"\((?!\*\w+\)\()", re.sub(r"\(\*\w+\)\([^()]*\)", "", inside))
        self.calls = set()
        self.parameters = []
        for part in parts_of(re.sub(r"\s+", " ", inside)) if self.simple else []:
            if part in ("void", ""):
                continue
            called = re.search(r"\(\*(\w+)\)", part)
            if called:
                self.calls.add(called.group(1))
                self.parameters.append((part.replace(called.group(0), "(*@)", 1), called.group(1)))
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
    """The records that `code` takes through a pointer that can write, or gives a value."""
    found = set()
    for name in set(WORD.findall(code)) & records:
        taken = re.search(r"([\w ]+)\*const \w+ = &?" + name + r"\b", code)
        given = re.search(r"(?<![\w.>])" + name + r"(?:(?:->|\.)\w+|\[[^\]]*\])*\s*(?:[-+|&^*]|<<|>>)?=(?!=)", code)
        handed = re.search(r"\.own_\w+ = &?" + name + r"\b", code)
        if (taken and ("const" not in taken.group(1))) or given or handed:
            found.add(name)
    return found


# the parameters of the two functions that a read of a text calls back
USES = {("const Reddo2dSkeleton *", "void *"): "skeleton", ("const EachTextLengthCfg *",): "text"}


def ends_with(code, name):
    """1 where each call of `name` in the body `code` is the last work of the function. The value that the function gives
    back after it is then a number or a local, which no transition changes."""
    lines = [line for line in code.split("\n") if line.strip()]
    depth = [len(line) - len(line.lstrip()) for line in lines]
    for at, line in enumerate(lines):
        if not re.search(r"(?<![.\w])" + name + r"\(", line):
            continue
        start = at
        while (start > 0) and not re.search(r"[;{}]\s*$", lines[start - 1]):
            start -= 1
        first = lines[start].strip()
        if not re.match(r"(return |\(void\))?" + name + r"\(", first):
            return False
        level = depth[start]
        # a loop round the call does it again
        inner = level
        for before in range(start - 1, -1, -1):
            if (depth[before] < inner) and lines[before].strip() not in "{}":
                inner = depth[before]
                if re.match(r"(for|while|do|switch)\b", lines[before].strip()):
                    return False
        if first.startswith("return "):
            continue
        end = at
        while not lines[end].rstrip().endswith(";"):
            end += 1
        other = None
        for after in range(end + 1, len(lines)):
            text = lines[after].strip()
            if text in ("{", "}"):
                level = min(level, depth[after]) if text == "}" else level
                continue
            if (other is not None) and (depth[after] > other):
                continue
            other = None
            if text.startswith("else"):
                other = depth[after]
                continue
            if re.fullmatch(r"return( [\w.]+( [!=]= [\w.]+)?)?;", text) and not re.search(r"\bs_", text):
                break
            return False
    return True


def value_end(text, at):
    """The place after the value that begins at `at` of `text`, at its comma or its closing bracket."""
    depth = 0
    while depth or (text[at] not in ",)}"):
        depth += (text[at] in "([{") - (text[at] in ")]}")
        at += 1
    return at


class Lift:
    """The file of a state machine, its plan, and the functions that can leave it."""

    def __init__(self, path, plan, leave, written=()):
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
        self.keep = {name for line in plan.get("keep", []) for name in line}
        self.second = bool(self.keep)
        self.one = {name for line in plan.get("one", []) for name in line}
        self.whole_names = set()
        self.due = dict(plan.get("due", []))
        self.queue = plan.get("queue", [["", "", ""]])[0]
        self.duers = set()
        self.reads = plan.get("reads", [[self.read_type, self.read_file, "s_read"]])[0]
        self.tables = {item.name for item in self.items if item.kind == "table"} - {"s_state", self.reads[2]}
        self.sets = {name: writes(function.code, set(self.records)) for name, function in self.functions.items()}
        for name, record in written:
            self.sets.setdefault(name, set()).add(record)
        for name, function in self.functions.items():
            if set(WORD.findall(function.code)) & set(self.due):
                self.sets[name].add(self.queue[0])
        self.own = {}
        self.callbacks = bool(plan.get("callbacks"))
        self.entries = int(plan.get("entries", [["0"]])[0][0])
        self.local_macros = {item.name for item in self.items if item.kind == "macro"}
        # the tables of the header of the file, whose calls go to the state machine
        self.up = set()
        header = os.path.join(ROOT, os.path.splitext(path)[0] + ".h")
        if os.path.exists(header):
            with open(header, encoding="utf-8") as handle:
                self.up = set(re.findall(r"EMBED_TABLE_STORAGE \w+ (\w+) EMBED_UNUSED", handle.read()))
        self.reasons = {}
        self.moved = self.chosen(leave)
        self.closed()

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
        if not function.item.text.startswith("static") and not self.entry(name):
            return "a call of the header"
        if not function.simple:
            return "a parameter is a function"
        if self.module_of(name) is None:
            return "no module"
        if re.search(r"\bstatic (?!const\b)", code):
            return "a static of its own"
        used = set(WORD.findall(code))
        if any(table in self.up for table in re.findall(r"\b(\w+)\.\w+,", code)):
            return "calls the state machine"
        if self.sets[name] and not self.second:
            return "writes"
        if self.sets[name] & self.keep:
            return "writes a record that stays"
        if any(self.shape_of(record) == "pointer" for record in used & set(self.records)):
            return "a record is a pointer"
        if any(self.shape_of(record) == "array" for record in
               re.findall(r"sizeof\((%s)\)" % "|".join(self.records), code)):
            return "the size of a record"
        if (used & self.local_macros) - set(self.macros):
            return "a macro of the file"
        if (used & self.tables) and not self.second:
            return "a table of the file"
        if "state" in used and not re.search(r"\.state\b|->state\b", code):
            return "a name of the lift"
        return ""

    def entry(self, name):
        """1 where `name` is a call of the header that is long enough to give its body away."""
        text = self.functions[name].item.text
        return bool(self.entries) and not text.startswith("static") and (text.count("\n") > self.entries)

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
            taken = len(re.findall(r"(?<!\.)\b" + name + r"\b(?!\()", whole))
            if taken and (taken != len(self.places_of(name, whole))):
                self.reasons[name] = "its address is taken"
                moved.discard(name)
        # two functions can differ in the start of their names alone, and the longer name then loses less
        given = {}
        for name in moved:
            given.setdefault(self.new_name(name), []).append(name)
        for names in given.values():
            for name in sorted(names, key=len)[1:]:
                self.whole_names.add(name)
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
                # two calls can give one name to values of two types, and the second type then ends the name
                if members.setdefault(member, kind) != kind:
                    member += ENDS.get(kind, "_read" if kind.startswith("const ") else "_out")
                if members.setdefault(member, kind) != kind:
                    # a third type ends it with its own name
                    own = re.sub(r"^(?:R2dSkeleton|Skeleton|Reddo2d)", "", re.sub(r"\bconst\b|[ *]", "", kind))
                    member = parameter + re.sub(r"(?=[A-Z])", "_", own).lower() if re.fullmatch(r"\w+", own) else member
                function.members[parameter] = member
                if members.setdefault(member, kind) != kind:
                    self.reasons[name] = "the parameter %s has two types" % parameter
                    moved.discard(name)
        moved -= set(self.due)
        while True:
            stays = {name for name in moved
                     if (set(WORD.findall(self.functions[name].code)) & set(self.functions)) - moved - {name} -
                     set(self.due)}
            for name in stays:
                self.reasons[name] = "calls a function that stays"
            moved -= stays
            if not stays and self.due:
                self.moved = moved
                self.closed()
                self.duers = {name for name in moved if self.queue[0] in self.own[name]}
                for name in self.duers:
                    calls = set(WORD.findall(self.functions[name].code)) & (self.duers | set(self.due)) - {name}
                    if self.places_of(name, whole) or not all(
                            ends_with(self.functions[name].code, call) for call in calls):
                        stays.add(name)
                        self.reasons[name] = "does more after a transition"
                moved -= stays
                self.duers -= stays
            if not stays and self.one:
                self.moved = moved
                self.closed()
                stays = {name for name in moved if len(self.own[name] & self.one) > 1}
                for name in stays:
                    self.reasons[name] = "writes two records of the state"
                moved -= stays
            if not stays:
                # a table goes with the functions that read it, and they all have one module
                for table in self.tables:
                    readers = {name for name in self.functions if table in WORD.findall(self.functions[name].code)}
                    if (readers & moved) and ((readers - moved) or (len({self.module_of(name) for name in readers}) > 1)
                                              or self.table_shared(table)):
                        stays |= readers & moved
                for name in stays:
                    self.reasons[name] = "a table of the file"
                moved -= stays
            if not stays:
                return moved

    def table_shared(self, table):
        """1 where another part of the file than a function has the name `table`."""
        return any((item.kind != "function") and (item.name != table) and (table in WORD.findall(bare(item.text)))
                   for item in self.items)

    def use_of(self, name):
        """`skeleton` or `text` for a function that a read of a text can call back, or None."""
        function = self.functions[name]
        given = tuple(re.sub(r"\*\s*$", "*", kind) for kind, _ in function.parameters)
        return USES.get(given) if self.callbacks and (function.result == "static void") else None

    def places_of(self, name, text):
        """The places of `text` that give the function `name` with a context, as the start, the end and the context."""
        use = self.use_of(name)
        if use is None:
            return []
        found = []
        for match in re.finditer(r"(?<!\.)\b" + name + r"\b(?!\()", text):
            before = text[max(0, match.start() - 60):match.start()]
            member = re.search(r"\.(use|each) = $", before)
            after = re.match(r",\s*(\.context = )?(?!\.)", text[match.end():])
            if after and (bool(member) == bool(after.group(1))):
                start = match.end() + after.end()
                end = value_end(text, start)
                found.append((match.start(), end, text[start:end], member.group(1) if member else ""))
            elif member and (use == "skeleton") and re.search(r"R2dSkeletonVertexRead\)?\s*(?:\w+ = )?\{[^{}]*$", text[:match.start()]):
                found.append((match.start() - len(".use = "), match.end(), None, ""))
        return found

    def uses_written(self, text, inside):
        """`text` with each callback that moves given as a use with the parameter of its call."""
        for name in sorted(self.moved, key=len, reverse=True):
            if not self.use_of(name):
                continue
            for start, end, context, member in reversed(self.places_of(name, text)):
                call = "&(%s){%s}" % (self.read_type, ", ".join(
                    [".state = " + ("args->state" if inside else "&s_state")] +
                    [".own_%s = %s" % (self.member_of(record), self.given(record, inside))
                     for record in sorted(self.own[name])]))
                adapter = self.new_name(name) + "_used"
                if context is None:
                    given = ".called = %s, .call = %s" % (adapter, call)
                elif self.use_of(name) == "text":
                    given = "%s, .context = &(SkeletonTextUse){.call = %s, .context = %s}" % (adapter, call, context)
                else:
                    given = "skeleton_text_use, %s&(SkeletonTextUse){%s, %s, %s}" % (
                        ".context = " if member else "", adapter, call, context)
                text = text[:start] + given + text[end:]
        return text

    def adapter(self, name):
        """The function that a read calls back for the moved function `name`, as its head and its body."""
        function = self.functions[name]
        members = [function.members[parameter] for _, parameter in function.parameters]
        new = self.new_name(name)
        if self.use_of(name) == "text":
            return ("void %s_used(const EachTextLengthCfg *args)" % new,
                    "{\n    const SkeletonTextUse *const held = (const SkeletonTextUse *)args->context;\n"
                    "    EachTextLengthCfg text = *args;\n    text.context = held->context;\n"
                    "    %s own = *(const %s *)held->call;\n    own.%s = &text;\n    %s(&own);\n}" %
                    (self.read_type, self.read_type, members[0], new))
        return ("void %s_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)" % new,
                "{\n    %s own = *(const %s *)call;\n    own.%s = skeleton;\n    own.%s = context;\n    %s(&own);\n}" %
                (self.read_type, self.read_type, members[0], members[1], new))

    def closed(self):
        """The records that each moved function writes, with those of the calls in it."""
        self.own = {name: set(self.sets[name]) for name in self.moved}
        grows = True
        while grows:
            grows = False
            for name in self.moved:
                for call in set(WORD.findall(self.functions[name].code)) & self.moved:
                    if not self.own[call] <= self.own[name]:
                        self.own[name] |= self.own[call]
                        grows = True

    def new_name(self, name):
        """The name of the function `name` in its module."""
        ends = "" if self.functions[name].item.text.startswith("static") else "_called"
        loses = "skeleton_|r2d_skeleton_" if name in self.whole_names else self.loses
        return self.prefix + re.sub("^(?:%s)" % loses, "", name) + ends

    def calls_written(self, text, inside, lifted=False):
        """`text` with each call of a moved function written for its new parameter."""
        found = re.compile(r"\b(%s)\(" % "|".join(sorted(self.moved, key=len, reverse=True)))
        out = []
        at = 0
        while True:
            match = found.search(text, at)
            if not match:
                out.append(text[at:])
                return "".join(out)
            line = text[text.rfind("\n", 0, match.start()) + 1:match.start()]
            if not inside and line and not line[0].isspace() and not self.functions[match.group(1)].item.text.startswith(
                    "static"):
                # the head of an entry that stays is no call
                out.append(text[at:match.end()])
                at = match.end()
                continue
            if not inside and not lifted and (match.group(1) in self.duers):
                # the function that keeps this name does the transitions too
                out.append(text[at:match.end()])
                at = match.end()
                continue
            depth = 1
            end = match.end()
            while depth:
                depth += (text[end] in "([{") - (text[end] in ")]}")
                end += 1
            given = parts_of(self.calls_written(text[match.end():end - 1], inside))
            function = self.functions[match.group(1)]
            out.append(text[at:match.start()] + self.new_name(match.group(1)) + "(")
            own = sorted(self.own[match.group(1)])
            if not function.parameters and not own:
                out.append("args" if inside else "&(%s){.state = &s_state}" % self.read_type if self.second
                           else "&s_read")
            else:
                members = [".own_%s = %s" % (self.member_of(record), self.given(record, inside)) for record in own]
                members += [".%s = %s" % (function.members[name], value)
                            for (_, name), value in zip(function.parameters, given)]
                members = ", ".join(members)
                out.append("&(%s){.state = %s, %s}" % (self.read_type, "args->state" if inside else "&s_state",
                                                       members))
            out.append(")")
            at = end

    def given(self, record, inside):
        """The pointer to `record` that a call gets."""
        if inside:
            return "args->own_" + self.member_of(record)
        return record if self.shape_of(record) == "array" else "&" + record

    def body_written(self, name):
        """The body of the function `name` in its module."""
        function = self.functions[name]
        text = function.body
        for macro, own in self.macros.items():
            text = re.sub(r"\b%s\(" % macro, own + "(", text)
        # a parameter with the name of the new one goes first, as the others get that name before them
        for _, parameter in sorted(function.parameters, key=lambda pair: pair[1] != "args"):
            given = re.search(r"(?<![\w.>*)])" + parameter + r"\s*(?:[-+|&^*]|<<|>>)?=(?!=)", function.code)
            if given:
                raise ValueError("%s gives its parameter %s a value: %s" % (name, parameter, given.group(0)))
            text = re.sub(r"(?<![\w.>])" + parameter + (r"\b" if parameter in function.calls else r"\b(?!\()"), "args->" + function.members[parameter], text)
        for due, constant in self.due.items():
            text = re.sub(r"\b%s\(\)" % due, "%s(args->own_%s, %s)" % (
                self.queue[1], self.member_of(self.queue[0]), constant), text)
        for record in sorted(set(WORD.findall(function.code)) & set(self.records), key=len, reverse=True):
            place = ("args->own_" if record in self.own[name] else "args->state->") + self.member_of(record)
            shape = self.shape_of(record)
            if shape == "struct":
                text = re.sub(r"(?<![\w])" + record + r"\.", place + "->", text)
                text = re.sub(r"&" + record + r"\b", place, text)
                text = re.sub(r"\b" + record + r"\b", "(*" + place + ")", text)
            else:
                text = re.sub(r"\b" + record + r"\b", place if shape == "array" else "(*" + place + ")", text)
        text = self.calls_written(self.uses_written(text, True), True)
        text = re.sub(r"&%s\b" % self.reads[2], "&(%s){.state = args->state}" % self.reads[0], text)
        text = re.sub(r"\.state = &s_state\b", ".state = args->state", text)
        if not re.search(r"\bargs\b", bare(text)):
            text = "{\n    (void)args;" + text[1:]
        return text

    def comment_of(self, name):
        """The comment of the function `name`, that of its prototype before that of its definition."""
        if not self.functions[name].item.text.startswith("static"):
            return "// the work of `%s` (%s.h)" % (name, os.path.splitext(os.path.basename(self.path))[0])
        for kind in ("prototype", "function"):
            for item in self.items:
                if (item.kind == kind) and (item.name == name) and item.comment:
                    return re.sub(r"\s*\(%s\)" % re.escape(os.path.basename(self.path)), "", item.comment)
        return "// the function %s of the state machine" % name

    def pointer(self, record, const, prefix):
        """The member of a struct that points at `record`."""
        kind = re.sub(r"\s+", " ", self.records[record].group(1)).strip()
        bounds = re.sub(r"^\[[^\]]*\]", "", self.records[record].group(3))
        name = prefix + self.member_of(record)
        return "    %s%s %s;" % (const, kind, "(*%s)%s" % (name, bounds) if bounds else "*" + name)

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
        wanted = self.names_used([item.text for item in types + [item for item in self.items if item.kind == "table"]] +
                                 list(bodies.values()))
        if self.second:
            # the records stand at the top of the file, before each macro of it
            wanted |= self.names_used([item.text for item in self.items if item.kind == "record"])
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
            state.append(self.pointer(record, "const ", ""))
        state.append("} %s;\n\n#endif\n" % self.state_type)
        files[self.state_file] = self.state_grown(used, lifted) if self.second else "\n".join(state)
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
                    if self.use_of(name):
                        text.append("%s\n%s\n" % self.adapter(name))
                tables = [item for item in self.items if (item.kind == "table") and
                          (item.name in self.names_used([bodies[name] for name in names]))]
                text[2:2] = [(item.comment + "\n" if item.comment else "") + item.text + "\n" for item in tables
                             if item.name in self.tables]
                files[module] = "\n".join(text)
        files[os.path.basename(self.path)] = self.rest_written(lifted, used)
        return files

    def state_grown(self, used, lifted):
        """The state header of the first run with each type, each macro and each record that it does not have."""
        with open(os.path.join(ROOT, self.folder, self.state_file), encoding="utf-8", newline="") as handle:
            text = handle.read()
        struct = text.rindex("// the records, each through a pointer")
        new = "".join((item.comment + "\n" if item.comment else "") + item.text + "\n\n"
                      for item in self.items if id(item) in lifted)
        text = text[:struct] + new + text[struct:]
        end = text.rindex("} %s;" % self.state_type)
        struct = text.rindex("// the records, each through a pointer")
        pointers = [self.pointer(record, "const ", "") for record in used
                    if not re.search(r"\*%s[;)]" % self.member_of(record), text[struct:end])]
        return text[:end] + "".join(line + "\n" for line in pointers) + text[end:]

    def read_written(self):
        """The header of the modules: the parameter of the calls and their prototypes."""
        guard = re.sub(r"\W", "_", "R2D_" + self.read_file).upper()
        members = {}
        for name in sorted(self.moved):
            for kind, parameter in self.functions[name].parameters:
                members[self.functions[name].members[parameter]] = self.functions[name].member(kind)
        says = ("the changes of the panes of %s. Each call reads the records\n// through `state`. It writes no record "
                "but those that its caller gives it in the members `own_`. The\n// calls hold no state")
        if self.second:
            says = says % os.path.basename(self.path)
        text = [self.head(self.read_file, says if self.second else "what the state machine of %s shows and answers. Each call reads the\n"
                          "// records through `state` and holds no state" % os.path.basename(self.path)),
                "#ifndef %s\n#define %s\n#include \"%s\"\n" % (guard, guard, self.reads[1] if self.second
                                                              else self.state_file),
                "// the records, and the values that a call takes\ntypedef struct\n{\n    const %s *state;" %
                self.state_type]
        for record in sorted({record for name in self.moved for record in self.own[name]}):
            text.append(self.pointer(record, "", "own_"))
        for parameter, kind in members.items():
            text.append("    %s;" % (kind.replace("@", parameter) if "@" in kind else "%s%s%s" % (
                kind, "" if kind.endswith("*") else " ", parameter)))
        text.append("} %s;\n" % self.read_type)
        for item in self.items:
            if (item.kind == "macro") and (item.name in self.macros) and not self.second:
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
                if self.use_of(item.name):
                    text.append("%s;" % self.adapter(item.name)[0])
        text.append("\n#endif\n")
        return "\n".join(text)

    def rest_written(self, lifted, used):
        """The file of the state machine with no moved function and no moved type."""
        out = []
        for at, item in enumerate(self.items):
            gone = (id(item) in lifted) or ((item.kind in ("function", "prototype")) and (item.name in self.moved))
            if (item.kind == "table") and (item.name in self.tables) and any(
                    item.name in WORD.findall(self.functions[name].code) for name in self.moved):
                gone = True
            if gone and (item.name in self.duers) and ((item.kind == "prototype") or self.named(item.name)):
                if self.named(item.name):
                    text = item.text if item.kind == "prototype" else self.wrapped(item)
                    out.append(Item(item.kind, item.name, item.comment, text))
                    continue
            elif gone and (item.kind == "function") and self.entry(item.name):
                function = self.functions[item.name]
                given = [name for _, name in function.parameters]
                call = "%s(%s);" % (item.name, ", ".join(given))
                out.append(Item("function", item.name, item.comment, item.text[:item.text.index("\n{")] + "\n{\n    %s%s\n}" %
                                ("" if function.result == "void" else "return ", call)))
                continue
            if gone:
                following = self.items[at + 1] if at + 1 < len(self.items) else None
                if (item.kind == "prototype") and following and (following.kind == "prototype") and \
                        not following.comment:
                    following.comment = item.comment
                continue
            out.append(Item(item.kind, item.name, item.comment, item.text))
        if self.second:
            return self.rest_grown(out, used)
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


    def named(self, name):
        """1 where the file keeps the name of the function `name`, as another part of it that stays has it."""
        return (not self.functions[name].item.text.startswith("static")) or any(
            name in WORD.findall(bare(item.text)) for item in self.items
            if (item.kind not in ("prototype", "comment")) and (item.name not in self.moved))

    def wrapped(self, item):
        """The function `item` with its work in its module and its transitions after it."""
        function = self.functions[item.name]
        head = item.text[:item.text.index("\n{")]
        call = self.calls_written("%s(%s)" % (item.name, ", ".join(name for _, name in function.parameters)), False, True)
        result = re.sub(r"^static ", "", function.result)
        if result == "void":
            return "%s\n{\n    %s;\n    %s();\n}" % (head, call, self.queue[2])
        kept = "%sconst answer" % result if result.endswith("*") else "const %s answer" % re.sub(r"^const ", "", result)
        return "%s\n{\n    %s = %s;\n    %s();\n    return answer;\n}" % (head, kept, call, self.queue[2])

    def rest_grown(self, out, used):
        """The parts `out` of the file of a second run, with the new header and the new records of the state."""
        records = [item for item in out if item.kind == "record"]
        out = [item for item in out if item.kind != "record"]
        reads = next(at for at, item in enumerate(out) if (item.kind == "table") and (item.name == self.reads[2]))
        out[reads + 1:reads + 1] = [Item("blank", "", "", "")] + records + [Item("blank", "", "", "")]
        text = re.sub(r"\n{3,}", "\n\n", self.calls_written(self.uses_written(joined(out), False), False)).rstrip("\n") + "\n"
        text = text.replace('#include "%s"\n' % self.reads[1], '#include "%s"\n#include "%s"\n' % (
            self.reads[1], self.read_file), 1)
        start = text.rindex("static const %s s_state = {" % self.state_type)
        end = text.index("\n};", start)
        pointers = ["\n    .%s = %s," % (self.member_of(record), self.given(record, False)) for record in used
                    if not re.search(r"\.%s =" % self.member_of(record), text[start:end])]
        return text[:end] + "".join(pointers) + text[end:]


def cmd_source_lift(a):
    leave = set()
    if a.leave:
        with open(a.leave, encoding="utf-8") as handle:
            leave = {line.strip() for line in handle if line.strip()}
    written = []
    if a.writes:
        with open(a.writes, encoding="utf-8") as handle:
            written = [line.rstrip("\n").split("\t")[:2] for line in handle if "\t" in line]
    lift = Lift(a.file, plan_read(a.plan), leave, written)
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
        # a new file must not take the place of a file that the command did not write
        for file in [lift.read_file] + [module[0] for module in lift.plan["module"]]:
            place = os.path.join(ROOT, lift.folder, file)
            if os.path.exists(place):
                with open(place, encoding="utf-8") as handle:
                    if lift.read_type not in handle.read():
                        print("Error: %s is another file. Give the plan another name" % file)
                        return 1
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
    p.add_argument("--writes", default="", help="a file with a function and a record that it writes on each line")
    p.add_argument("--names", action="store_true", help="the names of the functions that stay, with their reasons")
    p.add_argument("--write", action="store_true", help="the files written; else the counts alone")
    p.set_defaults(fn=cmd_source_lift)
