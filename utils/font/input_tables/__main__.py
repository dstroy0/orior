# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The key tables of a font (deps/base/includes/graphics/font/font_format.md). The call is `python -I utils/font/input_tables <font.pen>`.
# It puts the input blocks at the end of the font in place of the ones that it holds.
#
# The inputs are kana and zhuyin, which commit each sign as it is whole. Then Hangul, whose jamo compose into
# syllables.
import sys

VOWELS = "aiueo"
# each row of kana: its consonant in romaji, and its five kana from a to o, `-` where the row has no kana there
ROWS = {
    "": "あいうえお", "k": "かきくけこ", "s": "さしすせそ", "t": "たちつてと", "n": "なにぬねの", "h": "はひふへほ",
    "m": "まみむめも", "y": "や-ゆ-よ", "r": "らりるれろ", "w": "わ---を", "g": "がぎぐげご", "z": "ざじずぜぞ",
    "d": "だぢづでど", "b": "ばびぶべぼ", "p": "ぱぴぷぺぽ",
}
# the other forms of a kana in romaji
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
    # Each form in romaji and its kana. A doubled consonant before a kana gives a small tsu before it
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


def main():
    font = sys.argv[1]
    text = open(font, encoding="utf-8").read().split("\n")
    kana = key_lines(kana_keys())
    blocks = ["input kana ja-JP", *kana, "end",
              "input zhuyin zh-TW", *key_lines(dict((w[:-1], w[-1]) for w in ZHUYIN.split())), "end",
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
    print("kana %d keys" % len(kana))


main()
