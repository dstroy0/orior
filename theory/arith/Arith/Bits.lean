import Arith.Exact
import Arith.Functions

/-!
# arith, the bits of a double

The functions of `arith.c` that read a double's bits do it with masks and shifts. The theorems here tie each to the
fields of `binary64`. A double is its 64 bits. Each theorem takes `x < 2 ^ 64`.

- `decompose`. The bits are the sign bit, the exponent field at bit 52, and the fraction.
- `exponent_field`, `finite_field`, `abs_mod`, `sign_mask`. `arith_exponent`, `arith_finite`, `arith_abs` and the
  sign mask, each as the fields give it.
- `clear_low`. The mask that clears the low `k` bits leaves `2 ^ k * (x / 2 ^ k)`.
- `isNaN_field`, `isInfinite_field`. `arith_is_nan` and `arith_is_infinite` are the tests of the format.
-/

namespace Arith.Bits

open Arith Arith.Exact Arith.Functions

/-- The sign bit as a value: `2 ^ 63` for a set sign, and 0 for a clear one. -/
def signPart (negative : Bool) : Nat := if negative then 2 ^ 63 else 0

theorem decompose (x : Nat) (hx : x < 2 ^ 64) :
    x = signPart (binary64.sign x) + binary64.field x * 2 ^ 52 + binary64.fraction x ∧
      binary64.field x < 2048 ∧ binary64.fraction x < 2 ^ 52 := by
  unfold signPart Format.sign Format.field Format.fraction
  rw [signPlace, fractionBits, exponentBits]
  by_cases h : x / 2 ^ 63 % 2 = 1 <;> simp [h] <;> omega

/-- `arith_exponent` is the exponent field less the bias. -/
theorem exponent_field (x : Nat) : exponent x = (binary64.field x : Int) - 1023 := by
  unfold exponent Format.field
  rw [Nat.shiftRight_eq_div_pow, show (0x7FF : Nat) = 2 ^ 11 - 1 by decide, Nat.and_two_pow_sub_one_eq_mod,
    fractionBits, exponentBits]

/-- `arith_finite` is the test of the format. -/
theorem finite_field (x : Nat) : Functions.finite x = binary64.finite x := by
  unfold Functions.finite Format.finite
  rw [Nat.shiftRight_eq_div_pow, show (0x7FF : Nat) = 2 ^ 11 - 1 by decide, Nat.and_two_pow_sub_one_eq_mod, fieldMax]
  unfold Format.field
  rw [fractionBits, exponentBits]

/-- `arith_abs` clears the sign bit: the bits below it. -/
theorem abs_mod (x : Nat) : Functions.abs x = x % 2 ^ 63 := by
  unfold Functions.abs notSign
  exact Nat.and_two_pow_sub_one_eq_mod x 63

/-- A mask of one bit keeps that bit alone. -/
theorem and_two_pow (x n : Nat) : x &&& 2 ^ n = if x.testBit n then 2 ^ n else 0 := by
  apply Nat.eq_of_testBit_eq
  intro i
  rw [Nat.testBit_and, Nat.testBit_two_pow]
  by_cases hi : n = i
  · subst hi
    by_cases hb : x.testBit n <;> simp [hb, Nat.testBit_two_pow]
  · by_cases hb : x.testBit n <;> simp [hb, hi, Nat.testBit_two_pow]

/-- The sign mask keeps the sign bit: `2 ^ 63` for a set sign, and 0 for a clear one. -/
theorem sign_mask (x : Nat) : x &&& signMask = signPart (binary64.sign x) := by
  unfold signMask signPart Format.sign
  rw [and_two_pow, Nat.testBit_eq_decide_div_mod_eq, signPlace]

/-- The mask with each bit at `k` and above, below 64, keeps `2 ^ k * (x / 2 ^ k)` of a value of 64 bits. -/
theorem clear_low (x k : Nat) (hx : x < 2 ^ 64) (hk : k ≤ 64) :
    x &&& (2 ^ 64 - 1 - (2 ^ k - 1)) = 2 ^ k * (x / 2 ^ k) := by
  have split : 2 ^ 64 - 1 - (2 ^ k - 1) = 2 ^ k * (2 ^ (64 - k) - 1) := by
    have whole : 2 ^ 64 = 2 ^ k * 2 ^ (64 - k) := by rw [← Nat.pow_add]; congr 1; omega
    have pos : 0 < 2 ^ (64 - k) := Nat.two_pow_pos _
    have kpos : 0 < 2 ^ k := Nat.two_pow_pos _
    rw [Nat.mul_sub_one, ← whole]
    omega
  rw [split]
  apply Nat.eq_of_testBit_eq
  intro j
  rw [Nat.testBit_and, Nat.testBit_two_pow_mul, Nat.testBit_two_pow_mul, Nat.testBit_two_pow_sub_one,
    Nat.testBit_div_two_pow]
  by_cases above : k ≤ j
  · have back : j - k + k = j := by omega
    rw [back]
    by_cases top : j < 64
    · simp [above, show j - k < 64 - k by omega]
    · have gone : x.testBit j = false :=
        Nat.testBit_lt_two_pow (Nat.lt_of_lt_of_le hx (Nat.pow_le_pow_right (by decide) (by omega)))
      simp [gone]
  · simp [above]

/-- `arith_is_nan` is the test of the format. -/
theorem isNaN_field (x : Nat) : Functions.isNaN x = binary64.isNaN x := by
  unfold Functions.isNaN Format.isNaN
  rw [finite_field]
  unfold Format.finite fractionMask Format.fraction
  rw [Nat.and_two_pow_sub_one_eq_mod, fractionBits]
  by_cases h : binary64.field x = binary64.fieldMax <;> simp [h]

/-- `arith_is_infinite` is the test of the format. -/
theorem isInfinite_field (x : Nat) : Functions.isInfinite x = binary64.isInf x := by
  unfold Functions.isInfinite Format.isInf
  rw [finite_field]
  unfold Format.finite fractionMask Format.fraction
  rw [Nat.and_two_pow_sub_one_eq_mod, fractionBits]
  by_cases h : binary64.field x = binary64.fieldMax <;> simp [h]

end Arith.Bits
