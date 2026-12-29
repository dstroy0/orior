# orior - Copyright (C) 2026 Douglas Quigg (dstroy0)
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""The books of Project Gutenberg by title, author and language, from its own catalog file.

The site gives the catalog to programs as one file of comma separated values. The first call puts it in build/gutenberg,
and each later call reads it there. Remove that file to get a new one. The books come in the order of their numbers, and
two runs over one catalog thus choose the same books.
"""
import collections
import csv
import os
import re
import unicodedata
import urllib.error
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))))
CORPORA = os.path.join(ROOT, "build", "corpora")
CATALOG = os.path.join(ROOT, "build", "gutenberg", "pg_catalog.csv")
FEED = "https://www.gutenberg.org/cache/epub/feeds/pg_catalog.csv"
TEXTS = ("https://www.gutenberg.org/cache/epub/%d/pg%d.txt", "https://www.gutenberg.org/files/%d/%d-0.txt")
AGENT = {"User-Agent": "corpus-fetch/1.0"}

# The years of the first author. A year before the common era is negative
Book = collections.namedtuple("Book", "number title author born died")
YEARS = re.compile(r"(\d+)?\??( BCE)?-(\d+)?\??( BCE)?$")
WORD = re.compile(r"\w+")

_books = []


def get(url, timeout=120):
    request = urllib.request.Request(url, headers=AGENT)
    with urllib.request.urlopen(request, timeout=timeout) as response:
        return response.read()


def folded(text):
    """A text in lower case with no accent."""
    return "".join(one for one in unicodedata.normalize("NFKD", text).casefold() if not unicodedata.combining(one))


def _years(author):
    found = YEARS.search(author)
    if not found:
        return None, None
    born, before, died, ended = found.groups()
    return (int(born) * (-1 if before else 1)) if born else None, (int(died) * (-1 if ended else 1)) if died else None


def books():
    """Every text of the catalog as a Book, with its languages and the words that a search reads."""
    if not _books:
        if not os.path.isfile(CATALOG):
            os.makedirs(os.path.dirname(CATALOG), exist_ok=True)
            data = get(FEED)
            with open(CATALOG, "wb") as handle:
                handle.write(data)
        with open(CATALOG, encoding="utf-8", newline="") as handle:
            for row in csv.DictReader(handle):
                if row["Type"] != "Text":
                    continue
                author = row["Authors"].split(";")[0].strip()
                title = " ".join(row["Title"].split())
                book = Book(int(row["Text#"]), title, author, *_years(author))
                languages = [one.strip() for one in row["Language"].split(";")]
                _books.append((book, languages, set(WORD.findall(folded("%s %s" % (title, row["Authors"]))))))
        _books.sort(key=lambda one: one[0].number)
    return _books


def search(words, language):
    """The books of a language with each of the words in their title or in the names of their authors."""
    wanted = set(WORD.findall(folded(words)))
    return [book for book, languages, held in books() if (language in languages) and (wanted <= held)]


def numbered(number):
    """The book of a number, or None."""
    for book, _, _ in books():
        if book.number == number:
            return book
    return None


def strip_wrapper(text):
    """A text with no header and no footer of the site."""
    start = re.search(r"\*\*\*\s*START OF TH[EI]S? PROJECT GUTENBERG[^\*]*\*\*\*", text)
    if start:
        text = text[start.end():]
    stop = re.search(r"\*\*\*\s*END OF TH[EI]S? PROJECT GUTENBERG[^\*]*\*\*\*", text)
    if stop:
        text = text[:stop.start()]
    return text


def text_of(book):
    """The text of a book, or None where the site has no plain text of it."""
    for address in TEXTS:
        try:
            return strip_wrapper(get(address % (book.number, book.number)).decode("utf-8", errors="replace"))
        except urllib.error.HTTPError as error:
            if error.code != 404:
                raise
    return None
