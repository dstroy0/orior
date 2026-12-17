# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""notebook_built.py: the Kaggle notebook, built from casmi_rank.py beside it.

    python notebook_built.py OUT.ipynb

OUT.ipynb must be the current directory or a place in it.

The notebook holds the ranker whole in one cell, and a second cell runs it in test mode. That cell finds
train.parquet and test.parquet under /kaggle/input and writes /kaggle/working/submission.csv.
"""
import json
import os
import sys
from pathlib import Path

INTRODUCTION = """# CASMI 2026: exact spectral match

Each query molecule's candidates are the train file's structures whose formula's ion puts the query's precursor
inside the envelope of its ionization mode. Each candidate's reference spectra meet the query's spectra peak by
peak. A query peak and a reference peak match where (q - r) / r is inside the same envelope. Each query peak keeps
its heaviest match, and a pair scores its cosine squared. A structure scores its best pair. The list gives the
scored structures best first, then the unscored candidates, to 25.

Every value is the stored bits of its double, and every verdict is exact: masses are integers in 10^-16 Da, and
scores are exact fractions. The orders are the orders of the reference driver, and on the same files the
submission is the driver's, byte for byte."""

RUN = "\n".join([
    "import glob",
    "",
    'train = sorted(glob.glob("/kaggle/input/**/train.parquet", recursive=True))[0]',
    'test = sorted(glob.glob("/kaggle/input/**/test.parquet", recursive=True))[0]',
    'status = main(["test", train, test, "/kaggle/working/submission.csv"])',
])


def cell(kind, text):
    lines = text.splitlines(keepends=True)
    body = {"cell_type": kind, "metadata": {}, "source": lines}
    if kind == "code":
        body["execution_count"] = None
        body["outputs"] = []
    return body


def inside_current_directory(path):
    """The path, resolved. A ValueError where the resolved path is not the current directory or a place in it."""
    resolved = os.path.realpath(path)
    base = os.path.realpath(os.getcwd())
    if resolved != base and not resolved.startswith(base + os.sep):
        raise ValueError(f"the path is out of the current directory: {path}")
    return resolved


def main(out):
    resolved = inside_current_directory(out)
    source = (Path(__file__).parent / "casmi_rank.py").read_text(encoding="utf-8")
    ranker = source.replace('if __name__ == "__main__":\n    sys.exit(main(sys.argv[1:]))\n', "")
    notebook = {
        "cells": [cell("markdown", INTRODUCTION), cell("code", ranker.rstrip() + "\n"), cell("code", RUN)],
        "metadata": {"kernelspec": {"display_name": "Python 3", "language": "python", "name": "python3"},
                     "language_info": {"name": "python"}},
        "nbformat": 4,
        "nbformat_minor": 4,
    }
    Path(resolved).parent.mkdir(parents=True, exist_ok=True)
    Path(resolved).write_text(json.dumps(notebook, indent=1) + "\n", encoding="utf-8")
    print(f"  notebook {out}: {len(notebook['cells'])} cells")


if __name__ == "__main__":
    main(sys.argv[1])
