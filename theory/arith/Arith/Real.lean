import Mathlib.Analysis.SpecialFunctions.Sqrt
import Mathlib.Analysis.SpecialFunctions.Pow.Real
import Arith.Relative

/-!
# arith, the values of doubles as reals

The theorems of the functions that the reals define take each rounding in the form of `Relative`, with the rationals
cast to the reals.

- `pow2_real`. `pow2` as a real is the power of two in the reals.
- `rel_real`. A value that lies within its size times `2 ^ -53` of an exact value, as reals.
-/

namespace Arith.Real

open Arith Arith.Exact Arith.Near

/-- `pow2 k` as a real is `2 ^ k` in the reals. -/
theorem pow2_real (k : Int) : ((pow2 k : Rat) : ℝ) = (2 : ℝ) ^ k := by
  unfold pow2
  push_cast
  rfl

/-- The size of a rational, as a real, is the absolute value of the real. -/
theorem magnitude_real (q : Rat) : ((magnitude q : Rat) : ℝ) = |(q : ℝ)| := by
  unfold magnitude
  split_ifs with h
  · have : (q : ℝ) < 0 := by exact_mod_cast h
    rw [abs_of_neg this]
    push_cast
    rfl
  · have : (0 : ℝ) ≤ q := by exact_mod_cast (not_lt.mp h)
    rw [abs_of_nonneg this]

/-- A value `r` within `magnitude q * 2 ^ -53` of `q` on each side lies within `|q| * 2 ^ -53` of it as reals. -/
theorem rel_real (r q : Rat) (h1 : pow2 53 * (r - q) ≤ magnitude q) (h2 : pow2 53 * (q - r) ≤ magnitude q) :
    |(r : ℝ) - q| ≤ |(q : ℝ)| * (2 : ℝ) ^ (-53 : Int) := by
  have c1 : ((pow2 53 * (r - q) : Rat) : ℝ) ≤ ((magnitude q : Rat) : ℝ) := by exact_mod_cast h1
  have c2 : ((pow2 53 * (q - r) : Rat) : ℝ) ≤ ((magnitude q : Rat) : ℝ) := by exact_mod_cast h2
  push_cast at c1 c2
  rw [pow2_real, magnitude_real] at c1 c2
  have p : (0 : ℝ) < 2 ^ (53 : Int) := by positivity
  have inv : (2 : ℝ) ^ (-53 : Int) * 2 ^ (53 : Int) = 1 := by
    rw [← zpow_add₀ (by norm_num)]
    norm_num
  rw [abs_le]
  constructor <;> nlinarith [abs_nonneg (q : ℝ)]

end Arith.Real
