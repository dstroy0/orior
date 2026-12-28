# orior - Copyright (C) 2026 Douglas Quigg (dstroy0)
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py corpora: the text corpora, fetched from their sources onto a drive with room for them.

    harness.py corpora place FOLDER    build/corpora made a link to FOLDER, which the call makes where it is not there.

    harness.py corpora fetch NAME...   each fetcher of utils/maint/data/fetch run in turn, by its name with no fetch_.
                                       A fetcher that knows --take gets it.

    harness.py corpora list            the files of build/corpora counted by the prefix of their names.

Every request carries one plain client name. It holds no address and no name of a project."""

import collections
import glob
import importlib.util
import inspect
import os
import subprocess
import sys
import urllib.request

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402

ROOT = findroot.root()
CORPORA = os.path.join(ROOT, "build", "corpora")
FETCHERS = os.path.join(ROOT, "utils", "maint", "data", "fetch")
CLIENT = "corpus-fetch/1.0"


class PlainRequest(urllib.request.Request):
    """A request whose client name is always CLIENT, whatever its maker asks for."""

    def __init__(self, *words, **named):
        super().__init__(*words, **named)
        self.add_header("User-Agent", CLIENT)

    def add_header(self, key, val):
        super().add_header(key, CLIENT if key.lower() == "user-agent" else val)


def cmd_place(a):
    folder = os.path.abspath(a.folder)
    os.makedirs(folder, exist_ok=True)
    if os.path.lexists(CORPORA):
        same = os.path.realpath(CORPORA) == os.path.realpath(folder)
        print("corpora: build/corpora is %s" % os.path.realpath(CORPORA))
        return 0 if same else 1
    os.makedirs(os.path.dirname(CORPORA), exist_ok=True)
    if os.name == "nt":
        import _winapi

        _winapi.CreateJunction(folder, CORPORA)
    else:
        os.symlink(folder, CORPORA, target_is_directory=True)
    print("corpora: build/corpora is %s" % os.path.realpath(CORPORA))
    return 0


def fetched(name):
    """One fetcher run in this process, with the plain client name in its requests. Its exit code."""
    path = os.path.join(FETCHERS, "fetch_%s.py" % name)
    urllib.request.Request = PlainRequest
    spec = importlib.util.spec_from_file_location("fetch_%s" % name, path)
    module = importlib.util.module_from_spec(spec)
    with open(path, encoding="utf-8") as handle:
        sys.argv = [path] + (["--take"] if '"--take"' in handle.read() else [])
    spec.loader.exec_module(module)
    if hasattr(module, "agent"):
        module.agent = dict
    # a fetcher can take the words of its command line as an argument of its own
    return module.main(sys.argv[1:]) if inspect.signature(module.main).parameters else module.main()


def cmd_fetch(a):
    absent = [name for name in a.names if not os.path.isfile(os.path.join(FETCHERS, "fetch_%s.py" % name))]
    if absent or not os.path.isdir(CORPORA):
        print("corpora: %s" % ("no fetcher %s" % ", ".join(absent) if absent else
                               "no build/corpora: harness.py corpora place FOLDER"))
        return 1
    failed = []
    for name in a.names:
        print("== %s" % name, flush=True)
        command = [sys.executable, "-I", os.path.abspath(__file__), name]
        if subprocess.run(command, cwd=ROOT, stdin=subprocess.DEVNULL).returncode != 0:
            failed.append(name)
    print("corpora: %d of %d fetchers ended whole%s"
          % (len(a.names) - len(failed), len(a.names), ", not " + ", ".join(failed) if failed else ""))
    return 1 if failed else 0


def cmd_list(a):
    held = collections.defaultdict(lambda: [0, 0])
    for path in glob.glob(os.path.join(CORPORA, "*")):
        row = held[os.path.basename(path).split("_")[0]]
        row[0] += 1
        row[1] += os.path.getsize(path)
    for prefix in sorted(held):
        print("  %-14s %4d files %8.1f MB" % (prefix, held[prefix][0], held[prefix][1] / 1e6))
    print("  %d files, %.1f MB in %s" % (sum(row[0] for row in held.values()),
                                       sum(row[1] for row in held.values()) / 1e6, os.path.realpath(CORPORA)))
    return 0


def register(sub):
    group = sub.add_parser("corpora", help="the text corpora, fetched from their sources",
                           description=__doc__).add_subparsers(dest="corpora_command", required=True)
    p = group.add_parser("place", help="build/corpora made a link to a folder")
    p.add_argument("folder", metavar="FOLDER")
    p.set_defaults(fn=cmd_place)
    p = group.add_parser("fetch", help="fetchers of utils/maint/data/fetch run in turn")
    p.add_argument("names", nargs="+", metavar="NAME")
    p.set_defaults(fn=cmd_fetch)
    p = group.add_parser("list", help="the files of build/corpora by prefix")
    p.set_defaults(fn=cmd_list)


if __name__ == "__main__":
    raise SystemExit(fetched(sys.argv[1]))
