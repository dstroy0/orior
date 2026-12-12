# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The inputs of a font: its key tables and its dictionaries (includes/font/font_format.md). The call is
# `python -I utils/font/input_tables <unihan folder> <font.pen>`. The folder holds the text files of Unihan.
#
# The call writes each dictionary beside the font, and puts the input blocks at the end of the font in place of the
# ones that it holds. A dictionary holds the characters that the font draws, and no other. Its lines go in the order of
# the bytes of their codes, and the candidates of a code go with the most frequent first.
#
# The inputs are kana and zhuyin, which commit each sign as it is whole. Then Hangul, whose jamo compose into
# syllables. Then pinyin and Cangjie, each a code of letters with a dictionary, and kanji, whose kana are the code.
#
# Unihan is under the Unicode License v3, in LICENSES/Unicode-3.0.txt. Each input from it names Unihan and its version
# as its source.
import os
import re
import sys
import unicodedata

# the bounds of a line of a dictionary and of its candidates (includes/font/font_input.h)
LINE = 1024
ITEMS = 128

VOWELS = "aiueo"
# each row of kana: its consonant in romaji, and its five kana from a to o, `-` where the row has no kana there
ROWS = {
    "": "あいうえお", "k": "かきくけこ", "s": "さしすせそ", "t": "たちつてと", "n": "なにぬねの", "h": "はひふへほ",
    "m": "まみむめも", "y": "や-ゆ-よ", "r": "らりるれろ", "w": "わ---を", "g": "がぎぐげご", "z": "ざじずぜぞ",
    "d": "だぢづでど", "b": "ばびぶべぼ", "p": "ぱぴぷぺぽ",
}
# the other spellings of a kana in romaji
SPELLINGS = {"shi": "し", "chi": "ち", "tsu": "つ", "fu": "ふ", "ji": "じ", "wo": "を", "nn": "ん", "n'": "ん",
             "n": "ん", "-": "ー", ",": "、", ".": "。", "[": "「", "]": "」",
             "xa": "ぁ", "xi": "ぃ", "xu": "ぅ", "xe": "ぇ", "xo": "ぉ", "xya": "ゃ", "xyu": "ゅ", "xyo": "ょ",
             "xtu": "っ", "xtsu": "っ", "la": "ぁ", "li": "ぃ", "lu": "ぅ", "le": "ぇ", "lo": "ぉ", "ltu": "っ"}
# the kana with a small ya, yu or yo after it, by the romaji before y
CONTRACTED = {"k": "き", "s": "し", "t": "ち", "n": "に", "h": "ひ", "m": "み", "r": "り", "g": "ぎ", "z": "じ",
              "b": "び", "p": "ぴ", "sh": "し", "ch": "ち", "j": "じ"}

# the standard zhuyin keys of Taiwan: each key and its sign, then the four tone marks
ZHUYIN = ("1ㄅ qㄆ aㄇ zㄈ 2ㄉ wㄊ sㄋ xㄌ eㄍ dㄎ cㄏ rㄐ fㄑ vㄒ 5ㄓ tㄔ gㄕ bㄖ yㄗ hㄘ nㄙ uㄧ jㄨ mㄩ 8ㄚ iㄛ kㄜ "
          ",ㄝ 9ㄞ oㄟ lㄠ .ㄡ 0ㄢ pㄣ ;ㄤ /ㄥ -ㄦ 3ˇ 4ˋ 6ˊ 7˙")

# the two-set Hangul keys of KS X 5002, the keys with shift that differ, and the pairs of jamo that join
HANGUL = "qㅂ wㅈ eㄷ rㄱ tㅅ yㅛ uㅕ iㅑ oㅐ pㅔ aㅁ sㄴ dㅇ fㄹ gㅎ hㅗ jㅓ kㅏ lㅣ zㅋ xㅌ cㅊ vㅍ bㅠ nㅜ mㅡ"
HANGUL_SHIFT = "Qㅃ Wㅉ Eㄸ Rㄲ Tㅆ Oㅒ Pㅖ"
HANGUL_PAIRS = ("ㅗㅏㅘ ㅗㅐㅙ ㅗㅣㅚ ㅜㅓㅝ ㅜㅔㅞ ㅜㅣㅟ ㅡㅣㅢ ㄱㅅㄳ ㄴㅈㄵ ㄴㅎㄶ ㄹㄱㄺ ㄹㅁㄻ ㄹㅂㄼ ㄹㅅㄽ ㄹㅌㄾ "
                "ㄹㅍㄿ ㄹㅎㅀ ㅂㅅㅄ")


def code(text):
    return " ".join("U+%04X" % ord(c) for c in text)


def kana_keys():
    # Each spelling in romaji and its kana. A doubled consonant before a kana gives a small tsu before it
    keys = dict(SPELLINGS)
    for consonant, row in ROWS.items():
        for vowel, kana in zip(VOWELS, row):
            if kana != "-":
                keys[consonant + vowel] = kana
    for before, kana in CONTRACTED.items():
        for vowel, small in (("a", "ゃ"), ("u", "ゅ"), ("o", "ょ")):
            keys[before + ("" if before in ("sh", "ch", "j") else "y") + vowel] = kana + small
    for spelling, kana in list(keys.items()):
        first = spelling[0]
        if first.isalpha() and first not in VOWELS + "nxl" and len(spelling) > 1:
            keys[first + spelling] = "っ" + kana
    return keys


def key_lines(keys):
    out = []
    for keyed in sorted(keys):
        if len(keyed.encode()) > 7 or len(keys[keyed]) > 4:
            raise SystemExit("the key %s passes its bound" % keyed)
        out.append("key %s %s" % (keyed, code(keys[keyed])))
    return out


def fields_of(folder):
    fields = {}
    for name in sorted(os.listdir(folder)):
        if not name.endswith(".txt"):
            continue
        for line in open(os.path.join(folder, name), encoding="utf-8"):
            if line.startswith("U+"):
                point, field, value = line.rstrip("\n").split("\t", 2)
                fields.setdefault(field, {})[int(point[2:], 16)] = value
    return fields


def version_of(folder):
    for line in open(os.path.join(folder, "Unihan_Readings.txt"), encoding="utf-8"):
        found = re.match(r"# Unicode Version (\S+)", line)
        if found:
            return found.group(1)
    raise SystemExit("Unihan_Readings.txt names no version")


def toneless(reading):
    plain = "".join(c for c in unicodedata.normalize("NFD", reading) if not unicodedata.combining(c))
    return plain.replace("ü", "v").lower()


def hiragana(text):
    return "".join(chr(ord(c) - 0x60) if "ァ" <= c <= "ヶ" else c for c in text)


def rank_of(fields):
    # The order of the characters: the most frequent in the counts of kHanyuPinlu first, then the order of the
    # 2013 table of general standard characters in kTGH, then the order of their characters
    def rank(point):
        counts = [int(n) for n in re.findall(r"\((\d+)\)", fields.get("kHanyuPinlu", {}).get(point, ""))]
        serial = re.search(r"2013:(\d+)", fields.get("kTGH", {}).get(point, ""))
        return (-sum(counts), int(serial.group(1)) if serial else 99999, point)
    return rank


def kanji_rank_of(fields, rank):
    # The order of the kanji: the kanji of the Jōyō table in kJoyoKanji first, then the order of `rank`
    def kanji_rank(point):
        return (point not in fields.get("kJoyoKanji", {}),) + rank(point)
    return kanji_rank


def dictionary(table, rank, path):
    # The lines of the codes of `table` written to `path` in the order of the bytes of their codes
    lines = []
    for key in sorted(table, key=lambda k: k.encode()):
        items = sorted(set(table[key]), key=rank)
        line = "%s\t%s\n" % (key, " ".join(chr(p) for p in items))
        if len(items) > ITEMS or len(line.encode()) >= LINE:
            raise SystemExit("the code %s passes the bounds of a line" % key)
        lines.append(line)
    open(path, "w", encoding="utf-8", newline="\n").write("".join(lines))
    return len(lines)


def main():
    folder, font = sys.argv[1], sys.argv[2]
    text = open(font, encoding="utf-8").read().split("\n")
    drawn = {int(line.split()[2][2:], 16) for line in text if line.startswith("glyph ") and len(line.split()) > 2}
    fields = fields_of(folder)
    rank = rank_of(fields)
    source = "Unihan %s" % version_of(folder)
    pinyin, cangjie, kanji = {}, {}, {}
    for point in drawn:
        readings = set(fields.get("kMandarin", {}).get(point, "").split())
        readings |= set(re.findall(r":([^\s,]+)", fields.get("kTGHZ2013", {}).get(point, "")))
        readings |= set(re.findall(r"([^\s(]+)\(", fields.get("kHanyuPinlu", {}).get(point, "")))
        for reading in readings:
            pinyin.setdefault(toneless(reading), []).append(point)
        if point in fields.get("kCangjie", {}):
            cangjie.setdefault(fields["kCangjie"][point].lower(), []).append(point)
        for reading in fields.get("kJapanese", {}).get(point, "").split():
            kanji.setdefault(hiragana(reading), []).append(point)
    here = os.path.dirname(os.path.abspath(font))
    counts = {"pinyin": dictionary(pinyin, rank, os.path.join(here, "pinyin.dict")),
              "cangjie": dictionary(cangjie, rank, os.path.join(here, "cangjie.dict")),
              "kanji": dictionary(kanji, kanji_rank_of(fields, rank), os.path.join(here, "kanji.dict"))}
    kana = key_lines(kana_keys())
    blocks = ["input kana ja-JP", *kana, "end",
              "input kanji ja-JP source \"%s\"" % source, *kana, "dictionary kanji.dict", "end",
              "input zhuyin zh-TW", *key_lines(dict((w[:-1], w[-1]) for w in ZHUYIN.split())), "end",
              "input pinyin zh-CN source \"%s\"" % source, "dictionary pinyin.dict", "end",
              "input cangjie zh-HK source \"%s\"" % source, "dictionary cangjie.dict", "end",
              "input hangul ko-KR", "compose hangul",
              *key_lines(dict([(w[0], w[1]) for w in HANGUL.split()] + [(w[0].upper(), w[1]) for w in HANGUL.split()]
                              + [(w[0], w[1]) for w in HANGUL_SHIFT.split()])),
              *("pair %s" % code(w) for w in HANGUL_PAIRS.split()), "end"]
    kept, at = [], 0
    while at < len(text):
        if text[at].startswith("input "):
            at = text.index("end", at) + 1
            continue
        kept.append(text[at])
        at += 1
    while kept and kept[-1] == "":
        kept.pop()
    open(font, "w", encoding="utf-8", newline="\n").write("\n".join(kept + blocks) + "\n")
    print("pinyin %d, cangjie %d and kanji %d codes; kana %d keys" % (counts["pinyin"], counts["cangjie"],
                                                                       counts["kanji"], len(kana)))


main()
