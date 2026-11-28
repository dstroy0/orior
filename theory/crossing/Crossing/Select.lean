import Crossing.Scan

/-!
# The selection of the device

The platform keeps the words of a span that a test passes, in their order, through the prefix sum. A flag is 1 for a
word that passes and 0 for one that fails. The exclusive prefix of the flags gives each kept word its place in the
output, and each thread then writes its word there. The count of kept words is the sum of every flag.

The theorems:

- `place_order`. Of two kept words, the earlier one takes the lower place. The output keeps the order of the input,
  and no two kept words share a place.
- `place_below`. Each kept word below `n` takes a place below the count of kept words below `n`.
- `count_split`. The count of kept words is the place of the last word, plus its flag.
-/

namespace Crossing.Select

open Crossing.Scan

/-- The flag of a word: 1 where it passes the test, else 0. -/
def flag (keep : Nat → Bool) (i : Nat) : Nat := if keep i then 1 else 0

/-- The place of the word at `i` in the output: the kept words before it. -/
def place (keep : Nat → Bool) (i : Nat) : Nat := exclusive (flag keep) i

theorem place_mono (keep : Nat → Bool) (i j : Nat) (h : i ≤ j) : place keep i ≤ place keep j := by
  induction j with
  | zero =>
    have : i = 0 := by omega
    subst this; exact Nat.le_refl _
  | succ j ih =>
    by_cases hij : i = j + 1
    · subst hij; exact Nat.le_refl _
    · have := ih (by omega)
      simp only [place, exclusive] at *
      omega

theorem place_order (keep : Nat → Bool) (i j : Nat) (hi : keep i = true) (hij : i < j) :
    place keep i < place keep j := by
  have hstep : place keep (i + 1) = place keep i + 1 := by
    simp [place, exclusive, flag, hi]
  have := place_mono keep (i + 1) j hij
  omega

theorem place_below (keep : Nat → Bool) (i n : Nat) (hi : keep i = true) (hn : i < n) :
    place keep i < place keep n :=
  place_order keep i n hi hn

theorem count_split (keep : Nat → Bool) (n : Nat) :
    place keep (n + 1) = place keep n + flag keep n := rfl

end Crossing.Select
