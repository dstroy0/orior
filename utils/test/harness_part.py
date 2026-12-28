# Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""The logic of a state machine taken out into modules in one move. The records and the state changes stay in its file.

    harness.py source part FILE --plan PLAN [--names] [--write]

A static function of FILE leaves where it writes none of the records that `keep` names, and calls no function that
writes one. A function that uses a record gets a first parameter, `part`, with two tables. `part->state` has a const
pointer to each record, and `part->owns` has a pointer that can write. The functions of the header of FILE stay.

PLAN is a table with a tab between its fields:

    header	game_part.h	GamePart	GamePartState	GamePartOwns	GamePartUse
    prefix	game_
    keep	s_editor
    stay	game_texts_each
    module	game_part_tree.c	the tree	tree sections order
    writes	game_region_marks	s_region

A line `writes` gives a function and a record that it writes where the names do not show it, and the compiler tells so.

`header` gives the new header with its types: the parameter, the two tables, and the context of a callback. `prefix` is
the start of each name that more than one file uses. `stay` names a function that stays. A `module` line gives a file, what
its head comment says, and the first words of the names that go there. A name with no such word goes to the last module.

A callback gets the parameter through its context. FILE and the modules then give a GamePartUse as that context, with the
context of before in it. A callback has one parameter with a member `context`, or a first parameter `context`.

A second run on the same FILE adds to the modules and to the header. Its plan can have three more lines:

    jobs	GamePartJobs	s_part_jobs
    job	editor_followed	followed
    entries	12
    short	r2d_game_picks_has

A `job` is a function of FILE with no parameter that changes the state. It stays, and a module runs it through the job ring
of the state machine (deps/base/includes/base/job_ring). `entries` lets a call of the header leave where it has more lines than that,
and `short` lets one leave by its name. One that another function of FILE calls leaves too. FILE keeps such a call with one statement.

A module never calls the header of FILE. The command writes each such call as one of the function that left, and it
refuses a call of one that stays.

Without --write, the command prints the counts alone.
"""

import os
import re

import harness_lift

ROOT = harness_lift.ROOT
CALLBACK = "const EachTextLengthCfg *"


class Part:
    """The file of a state machine, its plan, and the functions that leave it."""

    def __init__(self, path, plan):
        self.path = path
        self.folder = os.path.dirname(path)
        with open(os.path.join(ROOT, path), encoding="utf-8", newline="") as handle:
            self.items = harness_lift.items_of(handle.read())
        self.plan = plan
        self.header, self.kind, self.state, self.owns, self.use = plan["header"][0]
        self.prefix = plan["prefix"][0][0]
        self.grows = os.path.exists(os.path.join(ROOT, self.folder, self.header))
        self.entries = int(plan.get("entries", [["0"]])[0][0])
        self.short = {name for line in plan.get("short", []) for name in line}
        self.jobs = dict(plan.get("job", []))
        self.job_kind, self.job_table = plan.get("jobs", [["", ""]])[0]
        self.tables_of_header()
        self.keep = {name for line in plan.get("keep", []) for name in line}
        self.functions = {item.name: harness_lift.Function(item) for item in self.items if item.kind == "function"}
        self.records = {item.name: harness_lift.RECORD.match(item.text) for item in self.items if item.kind == "record"}
        self.tables = {item.name: item for item in self.items if (item.kind == "table") and not item.name.startswith("s_part")}
        self.code = "\n".join(harness_lift.bare(item.text) for item in self.items if item.kind != "prototype")
        self.used = {name: set(harness_lift.WORD.findall(function.code)) for name, function in self.functions.items()}
        self.users = {}
        for name, words in self.used.items():
            for word in words & set(self.functions):
                self.users.setdefault(word, set()).add(name)
        self.calls = {name: (self.words(name) & set(self.functions)) - {name} for name in self.functions}
        self.written = {name: harness_lift.writes(function.code, set(self.records)) | self.handed(function.code)
                        for name, function in self.functions.items()}
        for name, record in plan.get("writes", []):
            self.written[name].add(record)
        self.taken = self.names_taken()
        self.reasons = {}
        self.moved = self.chosen({name for line in plan.get("stay", []) for name in line})
        self.needs = self.needing()
        self.callbacks = {name for name in self.needs if self.given_away(name)}
        self.homes = {name: self.home(name) for name in self.moved}
        self.tables_placed()

    def tables_of_header(self):
        """The functions behind the tables of the header of FILE, and each call of FILE through one as a plain call."""
        self.up = {}
        place = os.path.join(ROOT, os.path.splitext(self.path)[0] + ".h")
        if not (self.grows and os.path.exists(place)):
            return
        with open(place, encoding="utf-8") as handle:
            for match in re.finditer(r"EMBED_TABLE_STORAGE \w+ (\w+) EMBED_UNUSED = \{([^}]*)\}", handle.read()):
                for member, name in re.findall(r"\.(\w+) = (\w+)", match.group(2)):
                    self.up[match.group(1) + "." + member] = name
        for item in self.items:
            if item.kind == "function":
                item.text = self.plain(item.text)

    def plain(self, text):
        """`text` with each call through a table of the header as a plain call of the function."""
        for member, name in self.up.items():
            while True:
                match = re.search(r"EMBED_CALL\(\s*%s,\s*(\w+)\s*" % re.escape(member), text)
                if not match:
                    break
                end = self.closing(text, match.end())
                text = "%s%s(&(%s){%s})%s" % (text[:match.start()], name, match.group(1),
                                              text[match.end():end].lstrip(", \n"), text[end + 1:])
            text = self.outside(r"(?<![\w.])%s\(" % re.escape(member), name + "(", text)
        return text

    def words(self, name):
        """The words of the code of the function `name`."""
        return self.used[name]

    def names_taken(self):
        """The names of the functions in the folder of the file and in the folders over it, up to that of the program."""
        top = os.path.join(ROOT, *self.folder.replace(os.sep, "/").split("/")[:2])
        names = set(self.functions)
        for folder, _, files in os.walk(top):
            for file in files:
                if file.endswith((".c", ".h")) and (file != self.header) and (file not in [line[0] for line in self.plan["module"]]):
                    with open(os.path.join(folder, file), encoding="utf-8") as handle:
                        names |= set(re.findall(r"(?m)^[a-zA-Z][^;(]*?\b(\w+)\(", handle.read()))
        return names

    def handed(self, code):
        """The records that `code` gives by their address. The one who gets it can write."""
        return {record for record in set(harness_lift.WORD.findall(code)) & set(self.records)
                if re.search(r"&%s\b|(?<![\w.&])%s\s*[,)};]" % (record, record), code)}

    def given_away(self, name):
        """1 where the file gives the address of the function `name`."""
        for match in re.finditer(r"(?<![.\w])" + name + r"\b(?!\()", self.code):
            before = self.code[max(0, match.start() - 14):match.start()]
            if not re.search(r"EMBED_CALL\(\s*$", before):
                return True
        return False

    def chosen(self, stay):
        """The names of the functions that leave."""
        moved = set()
        for name, function in self.functions.items():
            lines = function.item.text.count("\n") + 1
            if not function.item.text.startswith("static") and (name not in self.short) and not (
                    self.grows and self.users.get(name, set()) - {name}) and not (
                    self.entries and (lines > self.entries)):
                self.reasons[name] = "a call of the header"
            elif name in self.jobs:
                self.reasons[name] = "a job of the state machine"
            elif name in stay:
                self.reasons[name] = "the plan keeps it"
            elif harness_lift.writes(function.code, set(self.records)) & self.keep:
                self.reasons[name] = "writes the state"
            else:
                moved.add(name)
        while True:
            back = {name for name in moved if self.calls[name] - moved - set(self.jobs)}
            for name in back:
                self.reasons[name] = "calls a function that stays"
            if not back:
                return moved
            moved -= back

    def needing(self):
        """The moved functions that use a record, by themselves or by a call."""
        needs = {name for name in self.moved if self.words(name) & (set(self.records) | set(self.jobs) | {"s_part"})}
        while True:
            more = {name for name in self.moved - needs if self.calls[name] & needs}
            if not more:
                return needs
            needs |= more

    def home(self, name):
        """The module of the function `name`."""
        first = re.sub("^(?:r2d_)?(?:%s)?" % self.prefix, "", name).split("_")[0]
        for module, _, starts in self.plan["module"]:
            if first in starts.split():
                return module
        return self.plan["module"][-1][0]

    def tables_placed(self):
        """Each reader of a table in one module, that of its first reader. A table that FILE reads too goes to the header."""
        self.shared = set()
        for table in self.tables:
            readers = [name for name in self.functions if table in self.words(name)]
            going = [name for name in readers if name in self.moved]
            if not going:
                continue
            if len(going) != len(readers):
                self.shared.add(table)
                continue
            for name in going:
                self.homes[name] = self.homes[going[0]]

    def outer(self, name):
        """1 where another file than its module calls the function `name`."""
        return not self.functions[name].item.text.startswith("static") or any((other not in self.moved) or (self.homes[other] != self.homes[name])
                   for other in self.users.get(name, ()))

    def new_name(self, name):
        """The name of the moved function `name`, with the prefix where another file uses it."""
        if not self.functions[name].item.text.startswith("static"):
            return "%s_%s" % (os.path.splitext(self.header)[0], re.sub("^(?:r2d_)?(?:%s)?" % self.prefix, "", name))
        if name.startswith(self.prefix) or not self.outer(name):
            return name
        new = self.prefix + name
        # another function of the program can have that name
        return new if new not in self.taken else os.path.splitext(self.header)[0] + "_" + name

    def member(self, record):
        """The name of the record in the two tables."""
        return record[2:]

    def shape(self, record):
        """`array` for a table, `struct` for a record with members, else `number`."""
        if self.records[record].group(3):
            return "array"
        return "struct" if re.match(r"[A-Z]", self.records[record].group(1).split()[-1]) else "number"

    def pointer(self, record, const):
        """The member of a table that points at the record."""
        kind = re.sub(r"\s+", " ", self.records[record].group(1)).strip()
        rest = re.sub(r"^\[[^\]]*\]", "", self.records[record].group(3))
        name = self.member(record)
        return "    %s%s %s;" % (const, kind, "(*%s)%s" % (name, rest) if rest else "*" + name)

    def records_written(self, text, name):
        """The body `text` of the function `name` with each record reached through `part`."""
        for record in sorted(self.words(name) & set(self.records), key=len, reverse=True):
            place = ("part->owns->" if record in self.written[name] else "part->state->") + self.member(record)
            shape = self.shape(record)
            if shape == "array":
                size = "(%s)" % " * ".join(["(size_t)" + part for part in re.findall(
                    r"\[([^\]]*)\]", self.records[record].group(3))] + ["sizeof(%s)" % self.records[record].group(1).strip()])
                text = self.outside(r"\bsizeof\(%s\)" % record, size, text)
                text = self.outside(r"\b%s\b" % record, place, text)
            elif shape == "struct":
                text = self.outside(r"\b%s\." % record, place + "->", text)
                text = self.outside(r"&%s\b" % record, place, text)
                text = self.outside(r"\b%s\b" % record, "(*%s)" % place, text)
            else:
                text = self.outside(r"&%s\b" % record, place, text)
                text = self.outside(r"\b%s\b" % record, "(*%s)" % place, text)
        return text

    @staticmethod
    def outside(pattern, new, text):
        """`text` with `new` for each match that stands in no comment and in no string."""
        return re.sub(r"//[^\n]*|\"(?:\\.|[^\"\\])*\"|(?:" + pattern + ")",
                      lambda match: match.group(0) if match.group(0)[0] in "/\"" else new, text)

    def calls_written(self, text, own):
        """`text` with each call of a moved function under its new name, and `own`, the value of `part`, first where it needs one."""
        for name in sorted(self.moved & set(harness_lift.WORD.findall(text)), key=len, reverse=True):
            new = self.new_name(name)
            if name in self.callbacks:
                text = self.context_written(text, name, new, own)
                continue
            first = own + ", " if name in self.needs else ""
            # a call through the macro of the parameter becomes a plain call
            while True:
                match = re.search(r"EMBED_CALL\(\s*%s,\s*(\w+)\s*" % name, text)
                if not match:
                    break
                end = self.closing(text, match.end())
                given = text[match.end():end].lstrip(", \n")
                text = "%s\0%s(%s&(%s){%s})%s" % (text[:match.start()], new, first, match.group(1), given, text[end + 1:])
            text = re.sub(r"//[^\n]*|\"(?:\\.|[^\"\\])*\"|(?<![\w.\0])%s\((\s*\))?" % name,
                          lambda match, new=new, first=first: match.group(0) if match.group(0)[0] in "/\"" else
                          "\0%s(%s" % (new, first.rstrip(", ") + ")" if match.group(1) else first), text)
        return text

    @staticmethod
    def closing(text, at):
        """The place of the bracket that closes the one before `at`."""
        depth = 0
        while depth or text[at] != ")":
            depth += (text[at] in "([{") - (text[at] in ")]}")
            at += 1
        return at

    def context_written(self, text, name, new, own):
        """`text` with the callback `name` given under its new name, and the context after it with `own` in it."""
        out = []
        at = 0
        for match in re.finditer(r"(?<![\w.])%s\b(?!\()" % name, text):
            if match.start() < at:
                continue
            rest = re.compile(r",\s*\.context = ").match(text, match.end())
            if not rest:
                # the caller gives the callback no context of its own
                out.append("%s%s, .context = &(%s){%s, NULL}" % (text[at:match.start()], new, self.use, own))
                at = match.end()
                continue
            end = harness_lift.value_end(text, rest.end())
            given = re.sub(r"^\(void \*\)", "", text[rest.end():end])
            out.append("%s%s%s&(%s){%s, (void *)%s}" % (text[at:match.start()], new, rest.group(0), self.use, own, given))
            at = end
        return "".join(out) + text[at:]

    def text_of(self, name):
        """The function `name` in its module."""
        function = self.functions[name]
        head = function.item.text[:function.item.text.index("\n{")]
        body = function.body
        for job, member in self.jobs.items():
            body = self.outside(r"\b%s\(\);" % job, "job_ring_run(part->jobs->ring, part->jobs->%s, NULL);" % member, body)
        body = self.calls_written(self.records_written(self.outside(r"&s_part\b", "part", body), name), "part")
        body = body.replace("\0", "")
        new = self.new_name(name)
        opened = head.index("(", head.index(name))
        inside = head[opened + 1:head.rindex(")")]
        if name in self.callbacks:
            inside, body = self.callback_begun(name, inside, body)
        elif name in self.needs:
            inside = "const %s *part" % self.kind + ("" if inside.strip() == "void" else ", " + inside)
        result = head[:head.index(name)]
        if self.outer(name):
            result = re.sub(r"^static ", "", result)
        return result + new + "(" + inside + ")", body

    def callback_begun(self, name, inside, body):
        """The parameters and the body of a callback, which takes `part` and its own context from the context."""
        kind, first = self.functions[name].parameters[0]
        if kind == CALLBACK:
            begun = ("\n    // Explicit cast reads the context as the records with the context of the caller\n"
                     "    const %s *const held = (const %s *)given->context;\n    const %s *const part = held->part;\n"
                     "    EachTextLengthCfg text = *given;\n    text.context = held->context;\n"
                     "    const EachTextLengthCfg *const %s = &text;" % (self.use, self.use, self.kind, first))
            return CALLBACK + "given", "{" + begun + body[1:]
        if first != "context":
            raise ValueError("%s is a callback with no context" % name)
        begun = ("\n    // Explicit cast reads the context as the records with the context of the caller\n"
                 "    const %s *const held = (const %s *)given;\n    const %s *const part = held->part;\n"
                 "    %s%sconst context = held->context;" % (self.use, self.use, self.kind, kind,
                                                             "" if kind.endswith("*") else " "))
        return re.sub(r"\bcontext\b", "given", inside, count=1), "{" + begun + body[1:]

    def comment_of(self, name):
        """The comment of the function `name`, that of its prototype before that of its definition."""
        pointer = r"\s*\(%s\)" % re.escape(os.path.basename(self.path))
        for kind in ("prototype", "function"):
            for item in self.items:
                if (item.kind == kind) and (item.name == name) and item.comment:
                    return re.sub(pointer, "", item.comment) + "\n"
        return ""

    def files(self):
        """The new files by their paths, FILE among them."""
        files = {}
        license_lines = "\n".join((self.items[0].comment or self.items[0].text).split("\n")[:harness_lift.LICENSE])
        base = os.path.basename(self.path)
        texts = {name: self.text_of(name) for name in self.moved}
        if self.grows:
            return self.files_grown(base, texts)
        used = {record for record in self.records if any(record in self.words(name) for name in self.moved)}
        for module, says, _ in self.plan["module"]:
            names = [name for name in self.functions if self.homes.get(name) == module]
            if not names:
                continue
            parts = ["%s\n// %s: %s\n#include \"%s\"\n" % (license_lines, module, says, self.header)]
            own = [table for table, item in self.tables.items() if (table not in self.shared) and any(
                table in self.words(name) for name in names)]
            for item in self.items:
                if (item.kind == "table") and (item.name in own):
                    parts.append((item.comment + "\n" if item.comment else "") + item.text + "\n")
                if (item.kind == "assert") and any(table in item.text for table in own):
                    parts.append((item.comment + "\n" if item.comment else "") + item.text + "\n")
            inner = [name for name in names if not self.outer(name)]
            parts += [self.comment_of(name) + texts[name][0] + ";" for name in inner]
            parts += [("\n" if inner else "") + "\n\n".join(
                ("" if name in inner or not self.functions[name].item.comment else "") + texts[name][0] + "\n" + texts[name][1]
                for name in names) + "\n"]
            files[module] = "\n".join(parts)
        files[self.header] = self.header_text(license_lines, base, texts, used)
        files[base] = self.rest(used)
        return files

    def read(self, file):
        """The text of a file of the folder."""
        with open(os.path.join(ROOT, self.folder, file), encoding="utf-8", newline="") as handle:
            return handle.read()

    def files_grown(self, base, texts):
        """The files of a second run. The functions go after those of their modules. A call of a module to the header of FILE
        becomes a call of the function that left."""
        files = {}
        gone = {name for name in self.moved if not self.functions[name].item.text.startswith("static")}
        license_lines = "\n".join((self.items[0].comment or self.items[0].text).split("\n")[:harness_lift.LICENSE])
        for module, says, _ in self.plan["module"]:
            there = os.path.exists(os.path.join(ROOT, self.folder, module))
            text = self.read(module) if there else "%s\n// %s: %s\n#include \"%s\"\n" % (license_lines, module, says, self.header)
            text = self.calls_written(self.plain(text), "part").replace("\0", "")
            stays = sorted({name for name in set(self.up.values()) - gone if re.search(r"\b%s\(" % name, harness_lift.bare(text))})
            if stays:
                self.ups = getattr(self, "ups", []) + ["%s calls the state machine: %s" % (module, " ".join(stays))]
            names = [name for name in self.functions if self.homes.get(name) == module]
            inner = [name for name in names if not self.outer(name)]
            for item in self.tables.values():
                if any(item.name in self.words(name) for name in names) and (item.name not in self.shared):
                    text += "\n" + (item.comment + "\n" if item.comment else "") + item.text + "\n"
            text += "".join("\n" + self.comment_of(name) + texts[name][0] + ";" for name in inner) + ("\n" if inner else "")
            files[module] = text + "".join("\n%s\n%s\n" % texts[name] for name in names)
        head = self.read(self.header)
        used = [record for record in self.records if any(record in self.words(name) for name in self.moved)]
        for kind, const in ((self.state, "const "), (self.owns, "")):
            end = head.index("} %s;" % kind)
            start = head.rindex("typedef struct", 0, end)
            more = [self.pointer(record, const) for record in used
                    if not re.search(r"\*%s[;)]" % self.member(record), head[start:end])]
            head = head[:end] + "".join(line + "\n" for line in more) + head[end:]
        if self.jobs and (self.job_kind not in head):
            place = head.index("// the records of the state machine, for a call that uses them")
            head = head[:place] + "// The state changes as jobs of the ring of the state machine. A module runs one with job_ring_run, and it runs whole\n" \
                "// before that call returns\ntypedef struct\n{\n    JobRing *ring;\n" + "".join(
                    "    void (*%s)(void *context);\n" % member for member in self.jobs.values()) + "} %s;\n\n" % self.job_kind + head[place:]
            head = head.replace("} %s;" % self.kind, "    const %s *jobs;\n} %s;" % (self.job_kind, self.kind), 1)
            first = head.index('#include "../')
            head = head[:first] + '#include "../../../deps/base/includes/base/job_ring/job_ring.h"\n' + head[first:]
        end = head.rindex("#endif")
        files[self.header] = head[:end].rstrip("\n") + "\n" + "".join(
            "\n" + self.comment_of(name) + texts[name][0] + ";" for name in self.functions
            if (name in self.moved) and self.outer(name)) + "\n\n" + head[end:]
        files[base] = self.rest_grown()
        return files

    def rest_grown(self):
        """FILE after a second run: each call of the header that left as one statement, and the jobs at the end."""
        out = []
        for item in self.items:
            left = (item.kind in ("function", "prototype")) and (item.name in self.moved)
            if left and item.text.startswith("static"):
                continue
            if (item.kind == "table") and (item.name in self.tables) and any(item.name in self.words(name) for name in self.moved):
                continue
            text = item.text
            if (item.kind == "function") and left:
                function = self.functions[item.name]
                given = ["&s_part"] * (item.name in self.needs) + [name for _, name in function.parameters]
                text = "%s\n{\n    %s%s(%s);\n}" % (text[:text.index("\n{")], "" if function.result == "void" else "return ",
                                                     self.new_name(item.name), ", ".join(given))
            elif item.kind == "function":
                head, _, body = text.partition("\n{")
                text = head + "\n" + self.calls_written("{" + body, "&s_part").replace("\0", "")
            out.append(harness_lift.Item(item.kind, item.name, item.comment, text))
        text = harness_lift.joined(out)
        for kind, name, const in ((self.state, "s_part_state", 1), (self.owns, "s_part_owns", 0)):
            start = text.index("static const %s %s = {" % (kind, name))
            end = text.index("\n};", start)
            more = [record for record in self.records if any(record in self.words(moved) for moved in self.moved)
                    and not re.search(r"\.%s =" % self.member(record), text[start:end])]
            text = text[:end] + "".join("\n    .%s = %s%s," % (self.member(record), "" if self.shape(record) == "array" else "&", record)
                                       for record in more) + text[end:]
        if self.jobs and (self.job_table not in text):
            text = text.replace("static const %s s_part = {" % self.kind,
                                "// the ring of the state changes, and those changes as its jobs\nstatic JobRing s_part_ring = JOB_RING_INIT(s_part_ring);\n"
                                "static const %s %s;\nstatic const %s s_part = {.jobs = &%s, " % (self.job_kind, self.job_table, self.kind, self.job_table), 1)
            text = text.rstrip("\n") + "\n\n" + "".join(
                "static void %s_job(void *context)\n{\n    (void)context;\n    %s();\n}\n\n" % (member, job) for job, member in self.jobs.items())
            text += "static const %s %s = {\n    .ring = &s_part_ring,\n%s};\n" % (self.job_kind, self.job_table, "".join(
                "    .%s = %s_job,\n" % (member, member) for member in self.jobs.values()))
        return re.sub(r"\n{3,}", "\n\n", text).rstrip("\n") + "\n"

    def header_text(self, license_lines, base, texts, used):
        """The header of the modules: the includes, the types, the tables of the records and the prototypes."""
        guard = "R2D_" + re.sub(r"\W", "_", self.header).upper()
        out = ["%s\n// %s: the logic of the state machine of %s, in modules. Each call reads the records through\n"
               "// `part->state`, and writes them through `part->owns` alone. The records stay in that file, and the calls hold no\n"
               "// state\n#ifndef %s\n#define %s" % (license_lines, self.header, base, guard, guard)]
        out += [item.text for item in self.items if (item.kind == "hash") and "#include" in item.text]
        out.append("")
        placed = {table for table in self.tables if table not in self.shared}
        for item in self.items:
            if item.kind in ("type", "define") or ((item.kind == "table") and (item.name in self.shared)) or (
                    (item.kind == "assert") and not any(table in item.text for table in placed)):
                out.append((item.comment + "\n" if item.comment else "") + item.text)
                if item.kind != "define":
                    out.append("")
        for kind, const, says in ((self.state, "const ", "the records, each through a pointer that cannot write"),
                                  (self.owns, "", "the records, each through a pointer that can write")):
            out.append("\n// %s\ntypedef struct\n{" % says)
            out += [self.pointer(record, const) for record in self.records if record in used]
            out.append("} %s;" % kind)
        out.append("\n// the records of the state machine, for a call that uses them\ntypedef struct\n{\n    const %s *state;\n"
                   "    const %s *owns;\n} %s;" % (self.state, self.owns, self.kind))
        out.append("\n// the context of a callback: the records, and the context of the caller\ntypedef struct\n{\n"
                   "    const %s *part;\n    void *context;\n} %s;\n" % (self.kind, self.use))
        for name in self.functions:
            if (name in self.moved) and self.outer(name):
                out.append(self.comment_of(name) + texts[name][0] + ";")
        out.append("\n#endif\n")
        return "\n".join(out)

    def rest(self, used):
        """FILE with no function that left, and with the two tables of its records."""
        own = "&s_part"
        out = []
        for item in self.items:
            gone = (item.kind in ("type", "define", "assert")) or (
                (item.kind in ("function", "prototype")) and (item.name in self.moved)) or (
                (item.kind == "table") and any(item.name in self.words(name) for name in self.moved)) or (
                (item.kind == "hash") and ("#include" in item.text) and (self.header not in item.text)
                and not item.text.endswith('"%s.h"' % os.path.splitext(os.path.basename(self.path))[0]))
            if not gone:
                out.append(harness_lift.Item(item.kind, item.name, item.comment, item.text))
        records = [item for item in out if item.kind == "record"]
        out = [item for item in out if item.kind != "record"]
        first = max(at for at, item in enumerate(out) if item.kind == "hash")
        names = [record for record in self.records if record in used]

        def table(kind, name):
            return "static const %s %s = {\n%s\n};" % (kind, name, "\n".join(
                "    .%s = %s%s," % (self.member(record), "" if self.shape(record) == "array" else "&", record)
                for record in names))
        tables = harness_lift.Item("other", "", "\n// the records again, as the modules read them and write them", "\n".join((
            table(self.state, "s_part_state"), table(self.owns, "s_part_owns"),
            "static const %s s_part = {.state = &s_part_state, .owns = &s_part_owns};\n" % self.kind)))
        out[first + 1:first + 1] = [harness_lift.Item("hash", "", "", '#include "%s"\n' % self.header)] + records + [tables]
        for item in out:
            if item.kind == "function":
                head, _, body = item.text.partition("\n{")
                item.text = head + "\n" + self.calls_written("{" + body, own).replace("\0", "")
        return re.sub(r"\n{3,}", "\n\n", harness_lift.joined(out)).rstrip("\n") + "\n"


def cmd_source_part(a):
    part = Part(a.file, harness_lift.plan_read(a.plan))
    counts = {}
    for name, reason in part.reasons.items():
        counts.setdefault(reason, []).append(name)
    for reason, names in sorted(counts.items(), key=lambda pair: -len(pair[1])):
        print("  stay %4d: %s" % (len(names), reason))
        if a.names:
            print("    " + " ".join(sorted(names)))
    files = part.files()
    for file, text in files.items():
        print("  %6d lines %s" % (text.count("\n"), file))
    print("%d functions leave %s" % (len(part.moved), a.file))
    if getattr(part, "ups", None):
        print("Error: " + "\n".join(part.ups))
        return 1
    if a.write:
        for file in files:
            place = os.path.join(ROOT, part.folder, file)
            if (file != os.path.basename(a.file)) and os.path.exists(place):
                with open(place, encoding="utf-8") as handle:
                    if part.kind not in handle.read():
                        print("Error: %s is another file. Give the plan another name" % file)
                        return 1
        for file, text in files.items():
            with open(os.path.join(ROOT, part.folder, file), "w", encoding="utf-8", newline="") as handle:
                handle.write(text)
        print("written")
    return 0


def register(source):
    """The part command added to the source group's subparsers."""
    p = source.add_parser("part", help="the logic of a state machine taken out into modules in one move")
    p.add_argument("file", help="the C file of the state machine, from the top of the tree")
    p.add_argument("--plan", required=True, help="the table of the new files and names")
    p.add_argument("--names", action="store_true", help="the names of the functions that stay, with their reasons")
    p.add_argument("--write", action="store_true", help="the files written; else the counts alone")
    p.set_defaults(fn=cmd_source_part)
