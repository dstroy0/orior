# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py example: an example in C compared with the same example in Python, line by line.

    harness.py example compare language/4_measure/identity --texts FOLDER --as lang_french_1,lang_french_2,...

        The Python example runs on the Python engine, both read from their commits into build/example_compare. The C
        example runs through the build script of its folder, examples/<folder>/build_<folder>.sh. Both read one corpus
        folder. The .txt files of FOLDER fill it in the order of their names, each text joined from the next files up
        to --least bytes. The texts take the names of --as. Without --texts, the folder is build/corpora.

        A script that reads another folder of build/, such as build/papers, takes its name in --folder. One that reads
        no folder has --alone, and the C example then gets the arguments alone.

        An old example can call the engine in a form that its commit does not have. A pair of texts in --replace then
        changes the first to the second in the Python example before it runs.

        The command prints each line that differs, and it fails where one does. The arguments after `--` go to both."""

import difflib
import io
import os
import shutil
import subprocess
import sys
import tarfile

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402

import harness_script  # noqa: E402

ROOT = findroot.root()
# the commit that holds the Python engine, and the one that holds every Python example that imports it
ENGINE = "c5f39d1f495146ba09c19b0707bbb272e6ab0513"
SCRIPTS = "7de2f1a48"
OUT = os.path.join(ROOT, "build", "example_compare")
# the most lines of a difference that the command prints
SHOWN = 40


def archived(commit, path):
    """`path` as `commit` holds it, written under the comparison folder."""
    held = subprocess.run(["git", "-C", ROOT, "archive", "--format=tar", commit, path],
                          capture_output=True, check=True, stdin=subprocess.DEVNULL)
    with tarfile.open(fileobj=io.BytesIO(held.stdout)) as archive:
        archive.extractall(OUT, filter="data")


def engine_ready():
    """The Python engine in the comparison folder, with the folder by which each example knows its root."""
    if not os.path.isfile(os.path.join(OUT, "src", "python", "manifest.py")):
        archived(ENGINE, "src/python")
    os.makedirs(os.path.join(OUT, "src", "cu", "engine"), exist_ok=True)


def corpora_ready(folder, texts, names, least):
    """The corpus folder of the comparison, filled with the texts under their names. Without `texts` it is a link to
    the folder of that name in build/. The count of its files."""
    corpora = os.path.join(OUT, "build", folder)
    if os.path.islink(corpora) or (hasattr(os.path, "isjunction") and os.path.isjunction(corpora)):
        os.unlink(corpora)
    elif os.path.isdir(corpora):
        shutil.rmtree(corpora)
    os.makedirs(os.path.dirname(corpora), exist_ok=True)
    if texts is None:
        held = os.path.realpath(os.path.join(ROOT, "build", folder))
        os.makedirs(held, exist_ok=True)
        if os.name == "nt":
            import _winapi

            _winapi.CreateJunction(held, corpora)
        else:
            os.symlink(held, corpora, target_is_directory=True)
        return len(os.listdir(corpora))
    os.makedirs(corpora)
    files = iter([one for one in sorted(os.listdir(texts)) if one.endswith(".txt")])
    made = 0
    for name in names:
        size = 0
        path = os.path.join(corpora, name if "." in name else name + ".txt")
        with io.open(path, "wb") as handle:
            while size < least and (one := next(files, None)) is not None:
                with io.open(os.path.join(texts, one), "rb") as source:
                    size += handle.write(source.read())
        if size < least:
            os.remove(path)
            break
        made += 1
    return made


def lines_of(command, cwd):
    """The exit code of a command and the lines of its output, with its errors on this command's own stream."""
    done = subprocess.run(command, cwd=cwd, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE)
    return done.returncode, done.stdout.decode("utf-8", "replace").replace("\r\n", "\n").splitlines()


def cmd_compare(a):
    engine_ready()
    script = "examples/%s.py" % a.name
    # a script can import another one of its folder
    archived(a.script, os.path.dirname(script))
    for old, new in a.replace:
        path = os.path.join(OUT, script)
        with io.open(path, encoding="utf-8", newline="") as handle:
            text = handle.read()
        if old not in text:
            sys.exit("stopped: %s has no %r" % (script, old))
        with io.open(path, "w", encoding="utf-8", newline="") as handle:
            handle.write(text.replace(old, new))
    count = corpora_ready(a.folder, a.texts, a.names.split(",") if a.names else [], a.least)
    corpora = os.path.join(OUT, "build", a.folder)
    folder, name = a.name.split("/")[0], a.name.split("/")[-1]
    python_code, python_lines = lines_of([sys.executable, os.path.join(OUT, script), *a.arguments], OUT)
    build = "examples/%s/build_%s.sh" % (folder, folder)
    read = [] if a.alone else [corpora.replace("\\", "/")]
    c_code, c_lines = lines_of([harness_script.bash(), build, name, *read, *a.arguments], ROOT)
    for side, lines in (("python", python_lines), ("c", c_lines)):
        with io.open(os.path.join(OUT, "%s.%s.txt" % (name, side)), "w", encoding="utf-8", newline="\n") as handle:
            handle.write("\n".join(lines) + "\n")
    apart = list(difflib.unified_diff(python_lines, c_lines, "python", "c", lineterm="", n=0))
    for line in apart[:SHOWN]:
        print(line)
    same = not apart and python_code == c_code
    print("  example %s: %d texts, %d lines of Python, %d of C, exit %d and %d: %s"
          % (a.name, count, len(python_lines), len(c_lines), python_code, c_code, "equal" if same else "DIFFERENT"))
    return 0 if same else 1


def register(sub):
    group = sub.add_parser("example", help="an example in C compared with the same example in Python",
                           description=__doc__).add_subparsers(dest="example_command", required=True)
    p = group.add_parser("compare", help="both examples run on one corpus folder, and their lines compared")
    p.add_argument("name", metavar="FOLDER/STAGE/NAME")
    p.add_argument("--texts", metavar="FOLDER", help="a folder of .txt files to read as the corpora")
    p.add_argument("--folder", default="corpora", metavar="NAME", help="the folder of build/ to read (corpora)")
    p.add_argument("--as", dest="names", metavar="NAME,...",
                   help="the corpus name of each text, .txt where it has no suffix")
    p.add_argument("--alone", action="store_true", help="the C example takes no folder")
    p.add_argument("--replace", nargs=2, action="append", default=[], metavar=("OLD", "NEW"),
                   help="a text of the Python example to change before it runs")
    p.add_argument("--script", default=SCRIPTS, metavar="COMMIT",
                   help="the commit of the Python example (%s)" % SCRIPTS)
    p.add_argument("--least", type=int, default=90000, metavar="BYTES", help="the least size of a text (90000)")
    p.add_argument("arguments", nargs="*", metavar="ARGUMENT", help="words that both examples take, after --")
    p.set_defaults(fn=cmd_compare)
