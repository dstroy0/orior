# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""casmi_rank.py: the ranker of the CASMI driver in Python, for the Kaggle notebook.

The stages are the driver's: ion, window, match, peak, score, structure and list. The orders are the
driver's, and every verdict is exact. A double is its stored bits, m 2^(E - 1075). A mass is an integer
count of 10^-16 Da. A score is an exact fraction. On the same files, the submission is the driver's,
byte for byte.

    python casmi_rank.py validate TRAIN.parquet
    python casmi_rank.py test TRAIN.parquet TEST.parquet SUBMISSION.csv

SUBMISSION.csv must be the current directory or a place in it.
"""
import os
import sys
import time
from bisect import bisect_left, bisect_right
from fractions import Fraction

import numpy as np
import pandas as pd
import pyarrow as pa
import pyarrow.compute as pc
import pyarrow.parquet as pq

# the most structures of a list
LIST_MAX = 25

# the text columns, in the driver's order
TEXT_COLUMNS = ("ingest_lib", "ionization_mode", "adduct", "molecular_formula", "inchikey14", "normalized_smiles",
                "molecule_id")
LIBRARY, MODE, ADDUCT, FORMULA, KEY, SMILES, MOLECULE = range(len(TEXT_COLUMNS))
PRECURSOR_COLUMN = "precursor_mz"
MZ_COLUMN = "ms2_mzs"
INTENSITY_COLUMN = "ms2_normalized_intensities"

MODE_NAMES = ("positive", "negative")
QUERY_LIBRARY = "enveda-np-examples"

# The envelope of each mode, from cfg/casmi.cfg: (low_D, low_N, high_D, high_N). An error e / n is inside where
# low_D / low_N <= e / n <= high_D / high_N
ENVELOPE = (
    (-0xbfca9e1b26730f7b08000000, 0x1910dd37381b09eb8000000000000, 0x16abb40993daf6eab9d800000,
     0x1e0e273f37cae83b8000000000000),
    (-0x270207c31c53a55b145800000, 0x1c42c05d9412eca48000000000000, 0x1297a067543d8fa7e56000000,
     0x24b7f989deeb2a248000000000000),
)

# CODATA 2022 electron mass in 10^-16 Da
ELECTRON_MASS = 5485799090441

# 10^-16 Da in one femtodalton, and in one dalton
TENTHS_PER_FEMTODALTON = 10
PER_DALTON = 10**16

# the driver refuses a sum of masses past this, and so does this ranker
MASS_LIMIT = 1 << 62

# the most distinct elements of one formula
FORMULA_ELEMENTS_MAX = 32

# the most distinct adducts that the queries name
ADDUCTS_MAX = 64

# the exponent of a double's integer mantissa: x = m 2^(E - 1075)
UNIT_EXPONENT = 1075

# The relative width that the match adds to each side of a float range of m/z. Each peak in the range takes the
# exact test, except the peaks that sit inside by more than CERTAIN. A float product is in error by 10^-15 at max
CANDIDATE = 1e-9
CERTAIN = 1e-12

# Each symbol's monoisotope mass in femtodaltons: the isotope of greatest abundance that NIST lists, or the lone
# isotope where NIST gives no abundance. The driver's src/mass/isotope_table.h holds every isotope
MONOISOTOPE_FEMTODALTONS = {
    "H": 1007825032230000, "D": 2014101778120000, "T": 3016049277900000, "He": 4002603254130000,
    "Li": 7016003436600000, "Be": 9012183065000000, "B": 11009305360000000, "C": 12000000000000000,
    "N": 14003074004430000, "O": 15994914619570000, "F": 18998403162730000, "Ne": 19992440176200000,
    "Na": 22989769282000000, "Mg": 23985041697000000, "Al": 26981538410000000, "Si": 27976926534650000,
    "P": 30973761998420000, "S": 31972071174400000, "Cl": 34968852682000000, "Ar": 39962383123700000,
    "K": 38963706486400000, "Ca": 39962590863000000, "Sc": 44955908280000000, "Ti": 47947941980000000,
    "V": 50943957040000000, "Cr": 51940506230000000, "Mn": 54938043910000000, "Fe": 55934936330000000,
    "Co": 58933194290000000, "Ni": 57935342410000000, "Cu": 62929597720000000, "Zn": 63929142010000000,
    "Ga": 68925573500000000, "Ge": 73921177761000000, "As": 74921595700000000, "Se": 79916521800000000,
    "Br": 78918337600000000, "Kr": 83911497728200000, "Rb": 84911789737900000, "Sr": 87905612500000000,
    "Y": 88905838200000000, "Zr": 89904697700000000, "Nb": 92906373000000000, "Mo": 97905404820000000,
    "Ru": 101904344100000000, "Rh": 102905498000000000, "Pd": 105903480400000000, "Ag": 106905091600000000,
    "Cd": 113903365090000000, "In": 114903878776000000, "Sn": 119902201630000000, "Sb": 120903812000000000,
    "Te": 129906222748000000, "I": 126904471900000000, "Xe": 131904155085600000, "Cs": 132905451961000000,
    "Ba": 137905247000000000, "La": 138906356300000000, "Ce": 139905448700000000, "Pr": 140907657600000000,
    "Nd": 141907729000000000, "Sm": 151919739700000000, "Eu": 152921238000000000, "Gd": 157924112300000000,
    "Tb": 158925354700000000, "Dy": 163929181900000000, "Ho": 164930328800000000, "Er": 165930299500000000,
    "Tm": 168934217900000000, "Yb": 173938866400000000, "Lu": 174940777200000000, "Hf": 179946557000000000,
    "Ta": 180947999600000000, "W": 183950932600000000, "Re": 186955750100000000, "Os": 191961477000000000,
    "Ir": 192962921600000000, "Pt": 194964791700000000, "Au": 196966570100000000, "Hg": 201970643400000000,
    "Tl": 204974427800000000, "Pb": 207976652500000000, "Bi": 208980399100000000, "Th": 232038055800000000,
    "Pa": 231035884200000000, "U": 238050788400000000,
}


# ---- a stored double ----

def double_parts(values):
    """Each double's mantissa m and exponent E, x = m 2^(E - 1075), from its 64 stored bits. A zero is m = 0 at E =
    1075, and a subnormal has E = 1."""
    bits = np.ascontiguousarray(values, dtype=np.float64).view(np.uint64)
    biased = (bits >> np.uint64(52)) & np.uint64(0x7FF)
    fraction = bits & np.uint64((1 << 52) - 1)
    mantissa = fraction | np.where(biased != 0, np.uint64(1 << 52), np.uint64(0))
    exponent = np.where(mantissa == 0, UNIT_EXPONENT, np.where(biased != 0, biased.astype(np.int64), 1))
    return mantissa, exponent.astype(np.int64)


# ---- formulas and adducts ----

def count_read(text, end, at):
    """A run of decimal digits from `at`, and the place after it. An absent run is 1. None past 2^31."""
    value = 0
    seen = False
    while at < end and "0" <= text[at] <= "9":
        value = (value * 10) + (ord(text[at]) - ord("0"))
        if value > (1 << 31):
            return None, at
        seen = True
        at += 1
    return (value if seen else 1), at


def formula_add(text, start, end, sign, counts):
    """Add sign times the formula text[start:end] to counts, a symbol's count at its symbol. False on a symbol
    that NIST does not list, on any other character, or on an empty text."""
    at = start
    if at == end:
        return False
    while at < end:
        if not ("A" <= text[at] <= "Z"):
            return False
        symbol_start = at
        at += 1
        if at < end and "a" <= text[at] <= "z":
            at += 1
        symbol = text[symbol_start:at]
        if symbol not in MONOISOTOPE_FEMTODALTONS:
            return False
        count, at = count_read(text, end, at)
        if count is None:
            return False
        if symbol not in counts and len(counts) >= FORMULA_ELEMENTS_MAX:
            return False
        counts[symbol] = counts.get(symbol, 0) + (sign * count)
    return True


def formula_read(text):
    """A formula such as C10H12N2O as each symbol's count, or None where it does not read."""
    counts = {}
    if not text or not formula_add(text, 0, len(text), 1, counts):
        return None
    return counts


def adduct_terms_read(text, at, length):
    """The terms of an adduct from `at` to its "]", as (terms, the place of the "]"). The terms are each symbol's
    signed count. None where a term does not read, or where no "]" ends the terms."""
    terms = {}
    while at < length and text[at] != "]":
        if text[at] == "+":
            sign = 1
        elif text[at] == "-":
            sign = -1
        else:
            return None
        times, at = count_read(text, length, at + 1)
        if times is None:
            return None
        term_start = at
        while at < length and text[at] not in "+-]":
            at += 1
        if not formula_add(text, term_start, at, sign * times, terms):
            return None
    if at >= length:
        return None
    return terms, at


def adduct_charge_read(text, at, length):
    """The signed charge after the "]" at `at`, such as + or 2-. The sign is the last character of the text. None
    where the charge does not read."""
    charge, at = count_read(text, length, at + 1)
    if charge is None or at + 1 != length:
        return None
    if text[at] == "-":
        return -charge
    if text[at] == "+":
        return charge
    return None


def adduct_terms_bounded(terms):
    """True where each term's mass and each running sum of the terms stay inside MASS_LIMIT, as the driver
    requires."""
    total = 0
    for symbol, count in terms.items():
        mass = MONOISOTOPE_FEMTODALTONS[symbol]
        if count != 0 and mass > MASS_LIMIT // abs(count):
            return False
        total += count * mass
        if abs(total) > MASS_LIMIT:
            return False
    return True


def adduct_read(text):
    """An adduct such as [M+H]+, [2M+Na]+ or [M-H2O+H]+ as (molecules, charge, terms), or None where it does not
    read. The terms are each symbol's signed count."""
    length = len(text)
    if length < 4 or text[0] != "[":
        return None
    molecules, at = count_read(text, length, 1)
    if molecules is None or at >= length or text[at] != "M":
        return None
    read = adduct_terms_read(text, at + 1, length)
    if read is None:
        return None
    terms, at = read
    charge = adduct_charge_read(text, at, length)
    if charge is None or not adduct_terms_bounded(terms):
        return None
    return molecules, charge, terms


def ion_mass(formula, adduct):
    """The ion's exact mass in 10^-16 Da: molecules times the formula, plus the adduct's terms, less the charge's
    electrons."""
    molecules, charge, terms = adduct
    neutral = sum(count * MONOISOTOPE_FEMTODALTONS[symbol] for symbol, count in formula.items())
    added = sum(count * MONOISOTOPE_FEMTODALTONS[symbol] for symbol, count in terms.items())
    return ((molecules * neutral) + added) * TENTHS_PER_FEMTODALTON - (charge * ELECTRON_MASS)


# ---- the set ----

def items_of(first, items, picks):
    """The items of each pick in turn. Pick p holds items[first[p]:first[p + 1]]. Where items is None, the
    places of the items."""
    picks = np.asarray(picks, dtype=np.int64)
    starts = first[picks]
    counts = first[picks + 1] - starts
    ends = np.cumsum(counts)
    total = int(ends[-1]) if len(ends) else 0
    places = np.arange(total, dtype=np.int64) + np.repeat(starts - (ends - counts), counts)
    return places if items is None else items[places]


def peaks_read(table, name, path, values):
    """The flat values of the list column `name`, put onto `values` one array a chunk, and each row's count of them.
    A ValueError where a value is absent."""
    row_lengths = []
    for chunk in table.column(name).chunks:
        flat = chunk.flatten()
        if flat.null_count != 0:
            raise ValueError(f"a peak has no value: {name}, {path}")
        values.append(flat.to_numpy())
        row_lengths.append(pc.list_value_length(chunk).fill_null(0).to_numpy().astype(np.int64))
    return np.concatenate(row_lengths)


class SpectrumSet:
    """The spectra of every file, the train file first. Each spectrum's text ids, -1 where the row has none, its
    precursor, and its peaks' m/z and intensities. Spectrum s's peaks go from row_start[s] up to row_start[s + 1].
    The strings of a text column take their ids in the order of their first rows."""

    def __init__(self, paths):
        precursors, lengths, mzs, intensities, texts = [], [], [], [], [[] for _ in TEXT_COLUMNS]
        self.file_spectra = []
        for path in paths:
            self.file_read(path, precursors, lengths, (mzs, intensities), texts)
        self.spectra = sum(self.file_spectra)
        self.precursor = np.concatenate(precursors)
        self.mz = np.concatenate(mzs)
        del mzs
        self.intensity = np.concatenate(intensities)
        del intensities
        self.row_start = np.zeros(self.spectra + 1, dtype=np.int64)
        self.row_start[1:] = np.cumsum(np.concatenate(lengths))
        self.peaks = np.diff(self.row_start)
        self.text = []
        self.strings = []
        for text in range(len(TEXT_COLUMNS)):
            ids, strings = pd.factorize(np.concatenate(texts[text]), sort=False, use_na_sentinel=True)
            self.text.append(ids.astype(np.int64))
            self.strings.append([str(each) for each in strings])
        del texts
        self.bounds_checked()

    def file_read(self, path, precursors, lengths, peak_values, texts):
        """The precursors, peak counts, peaks and text columns of one file. Each goes onto its list. peak_values is the
        list of the m/z and the list of the intensities. A text column that the file does not hold gives None for
        each row."""
        mzs, intensities = peak_values
        names = pq.ParquetFile(path).schema_arrow.names
        columns = [PRECURSOR_COLUMN, MZ_COLUMN, INTENSITY_COLUMN] + [n for n in TEXT_COLUMNS if n in names]
        table = pq.read_table(path, columns=columns)
        rows = table.num_rows
        precursor = table.column(PRECURSOR_COLUMN)
        if precursor.null_count != 0:
            raise ValueError(f"a row has no precursor: {path}")
        precursors.append(precursor.to_numpy())
        mz_lengths = peaks_read(table, MZ_COLUMN, path, mzs)
        if not np.array_equal(mz_lengths, peaks_read(table, INTENSITY_COLUMN, path, intensities)):
            raise ValueError(f"a row is not as many intensities as m/z: {path}")
        lengths.append(mz_lengths)
        for text, name in enumerate(TEXT_COLUMNS):
            texts[text].append(table.column(name).cast(pa.large_string()).to_numpy(zero_copy_only=False)
                               if name in names else np.full(rows, None, dtype=object))
        self.file_spectra.append(rows)

    def bounds_checked(self):
        """Every value is 0 or above, and every precursor and m/z is below 2^53, as the driver requires."""
        for name, values, whole in (("precursor", self.precursor, True), ("m/z", self.mz, True),
                                    ("intensity", self.intensity, False)):
            bits = values.view(np.uint64)
            if np.any(bits >> np.uint64(63)):
                raise ValueError(f"a {name} is below 0")
            if whole and np.any(((bits >> np.uint64(52)) & np.uint64(0x7FF)) > UNIT_EXPONENT):
                raise ValueError(f"a {name} is 2^53 or more")

    def find(self, text, wanted):
        """A string's id in a text column, -1 where the set holds no such string."""
        strings = self.strings[text]
        return strings.index(wanted) if wanted in strings else -1


# ---- the stages ----

class Ranker:
    """The driver's stages over one set. In validate the queries are the query library's spectra, grouped by
    inchikey14. In test they are the test file's spectra, grouped by molecule_id."""

    def __init__(self, spectrum_set, validate):
        self.set = spectrum_set
        self.validate = validate
        self.norms = {}
        self.tally = {"inside": 0, "pairs": 0, "groups": 0, "retained": 0}
        for low_d, low_n, high_d, high_n in ENVELOPE:
            if low_n <= 0 or high_n <= 0 or (low_d + low_n) <= 0 or (high_d + high_n) <= 0:
                raise ValueError("an envelope needs N > 0 and D + N > 0")

    def run(self):
        self.sides()
        self.references()
        self.queries()
        self.adducts()
        self.formulas()
        self.windows()
        self.matches()
        self.lists()

    def sides(self):
        """Each spectrum's mode, 0 or 1 and -1 where it has none, and whether it is a query."""
        s = self.set
        mode_ids = [s.find(MODE, name) for name in MODE_NAMES]
        named = s.text[MODE]
        self.mode = np.where(named == mode_ids[0], 0, np.where(named == mode_ids[1], 1, -1))
        if self.validate:
            library = s.find(LIBRARY, QUERY_LIBRARY)
            if library < 0:
                raise ValueError(f"the query library is no library of the set: {QUERY_LIBRARY}")
            self.is_query = s.text[LIBRARY] == library
        else:
            self.is_query = np.arange(s.spectra) >= s.file_spectra[0]

    def references(self):
        """Each structure's reference spectra in spectrum order: every spectrum of a known mode and structure that
        is not a query."""
        s = self.set
        self.structures = len(s.strings[KEY])
        self.reference = (self.mode >= 0) & (s.text[KEY] >= 0) & ~self.is_query
        spectra = np.nonzero(self.reference)[0]
        keys = s.text[KEY][spectra]
        order = np.argsort(keys, kind="stable")
        self.structure_reference = spectra[order]
        self.structure_reference_first = np.zeros(self.structures + 1, dtype=np.int64)
        self.structure_reference_first[1:] = np.cumsum(np.bincount(keys, minlength=self.structures))
        print(f"  reference spectra: {len(spectra)}")

    def queries(self):
        """The query spectra of a known mode, in spectrum order, and their molecules in the order of their first
        query."""
        s = self.set
        molecule_text = KEY if self.validate else MOLECULE
        names = s.text[molecule_text]
        self.query = np.nonzero(self.is_query & (self.mode >= 0) & (names >= 0))[0]
        query_molecule, molecule_names = pd.factorize(names[self.query], sort=False)
        self.molecule_name = np.asarray(molecule_names, dtype=np.int64)
        self.molecule_queries = [[] for _ in range(len(self.molecule_name))]
        for each, molecule in enumerate(query_molecule):
            self.molecule_queries[molecule].append(each)
        print(f"  queries: {len(self.query)} spectra of {len(self.molecule_name)} molecules")

    def adducts(self):
        """Each query's adduct, read once for each name: None where it does not read or its charge is 0. The first
        ADDUCTS_MAX names read, and the ranker refuses the names past them."""
        s = self.set
        read = {}
        self.query_adduct = []
        for spectrum in self.query:
            name = int(s.text[ADDUCT][spectrum])
            if name >= 0 and name not in read and len(read) < ADDUCTS_MAX:
                read[name] = adduct_read(s.strings[ADDUCT][name])
            adduct = read.get(name)
            self.query_adduct.append(name if (adduct is not None and adduct[1] != 0) else -1)
        self.adduct = read
        refused = sum(1 for name in self.query_adduct if name < 0)
        print(f"  query adducts: {len(read)} read; query spectra whose adduct was refused {refused}")

    def formulas(self):
        """The candidate formulas. Each structure that has a reference spectrum takes the formula of its first
        spectrum that names one. The formulas take their numbers in structure order, and each formula keeps its
        structures in structure order."""
        s = self.set
        named = np.nonzero((s.text[KEY] >= 0) & (s.text[FORMULA] >= 0))[0]
        keys, first = np.unique(s.text[KEY][named], return_index=True)
        formula_text_of_structure = np.full(self.structures, -1, dtype=np.int64)
        formula_text_of_structure[keys] = s.text[FORMULA][named[first]]
        has_reference = np.diff(self.structure_reference_first) > 0
        number_of_text = {}
        self.formula = []
        formula_of_structure = np.full(self.structures, -1, dtype=np.int64)
        candidates = 0
        refused = 0
        for structure in np.nonzero(has_reference & (formula_text_of_structure >= 0))[0]:
            text = int(formula_text_of_structure[structure])
            candidates += 1
            if text not in number_of_text:
                counts = formula_read(s.strings[FORMULA][text])
                number_of_text[text] = len(self.formula) if counts is not None else -1
                if counts is not None:
                    self.formula.append(counts)
                else:
                    refused += 1
            formula_of_structure[structure] = number_of_text[text]
        structures = np.nonzero(formula_of_structure >= 0)[0]
        order = np.argsort(formula_of_structure[structures], kind="stable")
        self.formula_structure = structures[order]
        self.formula_structure_first = np.zeros(len(self.formula) + 1, dtype=np.int64)
        self.formula_structure_first[1:] = np.cumsum(np.bincount(formula_of_structure[structures],
                                                                 minlength=len(self.formula)))
        self.formula_text_of_structure = formula_text_of_structure
        print(f"  candidate structures: {candidates}; formulas read {len(self.formula)}, refused {refused}")

    def windows(self):
        """The formulas inside each query's window, in formula order. x is the precursor and I the ion. A formula
        is inside where low_D / low_N <= (x |z| - I) / I <= high_D / high_N. With N > 0 and D + N > 0 that is
        x |z| N_high / (D_high + N_high) <= I <= x |z| N_low / (D_low + N_low).

        An ion of mass 0 or below has an error above 0 and an n of 0 or below. It is inside only where I = 0 and
        x = 0."""
        s = self.set
        by_adduct = {}
        for name, adduct in self.adduct.items():
            if adduct is None or adduct[1] == 0:
                continue
            ions = sorted((ion_mass(formula, adduct), number) for number, formula in enumerate(self.formula))
            above = [(ion, number) for ion, number in ions if ion > 0]
            zero = [number for ion, number in ions if ion == 0]
            by_adduct[name] = ([ion for ion, _ in above], [number for _, number in above], zero)
        mantissa, exponent = double_parts(s.precursor[self.query])
        self.inside = []
        for each, name in enumerate(self.query_adduct):
            if name < 0:
                self.inside.append([])
                continue
            low_d, low_n, high_d, high_n = ENVELOPE[self.mode[self.query[each]]]
            charge = self.adduct[name][1]
            measured = int(mantissa[each]) * abs(charge) * PER_DALTON
            denominator = 1 << (UNIT_EXPONENT - int(exponent[each]))
            least = -((-measured * high_n) // (denominator * (high_d + high_n)))
            most = (measured * low_n) // (denominator * (low_d + low_n))
            ions, numbers, zero = by_adduct[name]
            inside = numbers[bisect_left(ions, least):bisect_right(ions, most)] + (zero if measured == 0 else [])
            inside.sort()
            self.inside.append(inside)
            self.tally["inside"] += len(inside)
        empty = sum(1 for inside in self.inside if not inside)
        print(f"  window: (query, formula) inside {self.tally['inside']}; queries containing none {empty}")

    def norm(self, spectrum):
        """A spectrum's least intensity exponent, and its sum of I^2. Each intensity is I = m 2^(E - least), on
        that power of two. Every score cancels that scale."""
        found = self.norms.get(spectrum)
        if found is None:
            s = self.set
            mantissa, exponent = double_parts(s.intensity[s.row_start[spectrum]:s.row_start[spectrum + 1]])
            nonzero = mantissa != 0
            least = int(exponent[nonzero].min()) if nonzero.any() else UNIT_EXPONENT
            total = sum((m << (e - least)) ** 2
                        for m, e in zip(mantissa[nonzero].tolist(), exponent[nonzero].tolist()))
            found = (least, total)
            self.norms[spectrum] = found
        return found

    def scaled(self, peaks, least):
        """The intensities of the peaks at `peaks` as integers on the power of two 2^(least - 1075)."""
        mantissa, exponent = double_parts(self.set.intensity[peaks])
        return [m << (e - least) if m != 0 else 0 for m, e in zip(mantissa.tolist(), exponent.tolist())]

    def match_query(self, each):
        """A query against every reference spectrum of its mode whose structure's formula is inside its window. The
        result is each pair (reference spectrum, score) that holds a matched peak, in the order of the spectra.

        A query peak q and a reference peak r match where low_D / low_N <= (q - r) / r <= high_D / high_N, both
        intensities above 0. That is r inside [q N_high / (D_high + N_high), q N_low / (D_low + N_low)]. Each
        query peak keeps its heaviest match in each spectrum. The pair's score is M^2 / (Q R). M is the sum of those
        weights I_q I_r, and Q and R are the sums of I^2 over the two spectra."""
        s = self.set
        spectrum_q = int(self.query[each])
        if s.peaks[spectrum_q] == 0 or not self.inside[each]:
            return []
        query_mode = self.mode[spectrum_q]
        structures = items_of(self.formula_structure_first, self.formula_structure, self.inside[each])
        spectra = items_of(self.structure_reference_first, self.structure_reference, structures)
        spectra = spectra[(self.mode[spectra] == query_mode) & (s.peaks[spectra] > 0)]
        if len(spectra) == 0:
            return []
        # the reference peaks above 0, each with its spectrum's place in `spectra`, in order of m/z
        peaks = items_of(s.row_start, None, spectra)
        owner = np.repeat(np.arange(len(spectra)), s.peaks[spectra])
        above = s.intensity[peaks] > 0
        peaks, owner = peaks[above], owner[above]
        order = np.argsort(s.mz[peaks], kind="stable")
        peaks, owner = peaks[order], owner[order]
        reference_mz = s.mz[peaks]
        # the query peaks above 0
        query_peaks = np.arange(s.row_start[spectrum_q], s.row_start[spectrum_q + 1])
        query_peaks = query_peaks[s.intensity[query_peaks] > 0]
        query_mz = s.mz[query_peaks]
        low_d, low_n, high_d, high_n = ENVELOPE[query_mode]
        lowest = float(Fraction(high_n, high_d + high_n))
        highest = float(Fraction(low_n, low_d + low_n))
        start = np.searchsorted(reference_mz, query_mz * lowest * (1 - CANDIDATE), side="left")
        stop = np.searchsorted(reference_mz, query_mz * highest * (1 + CANDIDATE), side="right")
        count = np.maximum(stop - start, 0)
        query_at = np.repeat(np.arange(len(query_peaks)), count)
        ends = np.cumsum(count)
        reference_at = np.arange(int(ends[-1]) if len(ends) else 0) + np.repeat(start - (ends - count), count)
        q = query_mz[query_at]
        r = reference_mz[reference_at]
        certain = (r >= q * lowest * (1 + CERTAIN)) & (r <= q * highest * (1 - CERTAIN))
        inside = certain.copy()
        for at in np.nonzero(~certain)[0]:
            exact_q, exact_r = Fraction(float(q[at])), Fraction(float(r[at]))
            inside[at] = (exact_q * high_n <= exact_r * (high_d + high_n)) and (
                exact_q * low_n >= exact_r * (low_d + low_n))
        query_at, reference_at = query_at[inside], reference_at[inside]
        self.tally["retained"] += len(query_at)
        if len(query_at) == 0:
            return []
        # each (spectrum, query peak) group's heaviest reference intensity: the first of its run, heaviest first
        group_owner = owner[reference_at]
        weight = s.intensity[peaks[reference_at]]
        order = np.lexsort((-weight, query_at, group_owner))
        group_owner, query_at, reference_at = group_owner[order], query_at[order], reference_at[order]
        first = np.ones(len(order), dtype=bool)
        first[1:] = (group_owner[1:] != group_owner[:-1]) | (query_at[1:] != query_at[:-1])
        group_owner, query_at, reference_at = group_owner[first], query_at[first], reference_at[first]
        self.tally["groups"] += len(group_owner)
        least_q, norm_q = self.norm(spectrum_q)
        intensity_q = self.scaled(query_peaks, least_q)
        pairs = []
        bounds = np.nonzero(np.diff(np.concatenate(([-1], group_owner, [len(spectra)]))))[0]
        for run in range(len(bounds) - 1):
            run_start, run_stop = bounds[run], bounds[run + 1]
            spectrum = int(spectra[group_owner[run_start]])
            least_r, norm_r = self.norm(spectrum)
            intensity_r = self.scaled(peaks[reference_at[run_start:run_stop]], least_r)
            matched = sum(intensity_q[at] * weight_r
                          for at, weight_r in zip(query_at[run_start:run_stop].tolist(), intensity_r))
            pairs.append((spectrum, Fraction(matched * matched, norm_q * norm_r)))
        self.tally["pairs"] += len(pairs)
        return pairs

    def matches(self):
        """Every query's pairs."""
        started = time.time()
        self.pairs = []
        for each in range(len(self.query)):
            self.pairs.append(self.match_query(each))
        t = self.tally
        print(f"  match: pairs containing a matched peak {t['pairs']}; (pair, query peak) groups {t['groups']}; "
              f"matched lanes retained {t['retained']}; {time.time() - started:.0f} s")

    def molecule_list(self, molecule):
        """A molecule's list and its scored structures. Each structure's score is its heaviest pair over the
        molecule's queries, the first where two are equal. The scored structures go heaviest first, in the order
        of their first pairs where two are equal. Then the unscored candidates go in structure order, to 25."""
        s = self.set
        best = {}
        for each in self.molecule_queries[molecule]:
            for spectrum, score in self.pairs[each]:
                structure = int(s.text[KEY][spectrum])
                if structure not in best or score > best[structure]:
                    best[structure] = score
        ranked = sorted(best.items(), key=lambda item: item[1], reverse=True)
        listed = [structure for structure, _ in ranked[:LIST_MAX]]
        candidates = set()
        for each in self.molecule_queries[molecule]:
            for number in self.inside[each]:
                start, stop = self.formula_structure_first[number], self.formula_structure_first[number + 1]
                candidates.update(self.formula_structure[start:stop].tolist())
        for structure in sorted(candidates):
            if len(listed) >= LIST_MAX:
                break
            if structure not in best:
                listed.append(structure)
        return listed, best, candidates

    def lists(self):
        """Every molecule's list."""
        self.listed = []
        for molecule in range(len(self.molecule_name)):
            self.listed.append(self.molecule_list(molecule))


# ---- the outputs ----

def validated(ranker):
    """Each answer's place in its molecule's list, and the MRR@25 in parts per million, floored."""
    places = [0] * (LIST_MAX + 1)
    unscored = 0
    for molecule, (listed, best, candidates) in enumerate(ranker.listed):
        truth = int(ranker.molecule_name[molecule])
        place = listed.index(truth) + 1 if truth in listed else 0
        places[place] += 1
        unscored += 1 if (truth in candidates and truth not in best) else 0
    molecules = len(ranker.listed)
    common = 1
    for place in range(1, LIST_MAX + 1):
        common = common * place // gcd(common, place)
    numerator = sum(places[place] * (common // place) for place in range(1, LIST_MAX + 1))
    parts = (numerator * 1000000) // (common * molecules) if molecules else 0
    print(f"  answers: molecules {molecules}; candidate with no matched peak {unscored}")
    print("  answers at each place, 1 to 25, then not listed: " + " ".join(str(c) for c in places[1:]) +
          f"; {places[0]}")
    print(f"  MRR@25: {parts} parts per million, floored")


def gcd(one, other):
    while other:
        one, other = other, one % other
    return one


def inside_current_directory(path):
    """The path, resolved. A ValueError where the resolved path is not the current directory or a place in it."""
    resolved = os.path.realpath(path)
    base = os.path.realpath(os.getcwd())
    if resolved != base and not resolved.startswith(base + os.sep):
        raise ValueError(f"the path is out of the current directory: {path}")
    return resolved


def submitted(ranker, path):
    """The submission: each molecule's id, then its list's SMILES joined by ';', or C where it lists none. A
    structure's SMILES is that of its first reference spectrum that names one. A test molecule with no query of a
    known mode follows, given C. The path must be the current directory or a place in it."""
    resolved = inside_current_directory(path)
    s = ranker.set
    named = np.nonzero(ranker.reference & (s.text[SMILES] >= 0))[0]
    keys, first = np.unique(s.text[KEY][named], return_index=True)
    smiles_of = dict(zip(keys.tolist(), s.text[SMILES][named[first]].tolist()))
    written = set()
    given_none = 0
    with open(resolved, "w", encoding="utf-8", newline="") as out:
        out.write("molecule_id,smiles\n")
        for molecule, (listed, _, _) in enumerate(ranker.listed):
            name = int(ranker.molecule_name[molecule])
            smiles = [s.strings[SMILES][smiles_of[structure]] for structure in listed if structure in smiles_of]
            out.write(s.strings[MOLECULE][name] + "," + (";".join(smiles) if smiles else "C") + "\n")
            given_none += 0 if smiles else 1
            written.add(name)
        unranked = 0
        for spectrum in range(s.file_spectra[0], s.spectra):
            name = int(s.text[MOLECULE][spectrum])
            if name >= 0 and name not in written:
                out.write(s.strings[MOLECULE][name] + ",C\n")
                written.add(name)
                unranked += 1
    print(f"  submission {path}: molecules {len(ranker.listed) + unranked}; with no candidate, given C, "
          f"{given_none}; with no query of a known mode, given C, {unranked}")


def main(arguments):
    started = time.time()
    validate = len(arguments) == 2 and arguments[0] == "validate"
    test = len(arguments) == 4 and arguments[0] == "test"
    if not validate and not test:
        print("  validate TRAIN.parquet, or test TRAIN.parquet TEST.parquet SUBMISSION.csv")
        return 1
    paths = [arguments[1]] if validate else [arguments[1], arguments[2]]
    spectrum_set = SpectrumSet(paths)
    print(f"  read: {spectrum_set.spectra} spectra, {len(spectrum_set.mz)} peaks, "
          f"{len(spectrum_set.strings[KEY])} structures; {time.time() - started:.0f} s")
    ranker = Ranker(spectrum_set, validate)
    ranker.run()
    if validate:
        validated(ranker)
    else:
        submitted(ranker, arguments[3])
    print(f"  ended at {time.time() - started:.0f} s")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
