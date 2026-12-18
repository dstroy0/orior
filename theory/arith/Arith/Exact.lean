import Arith.Pow2

/-!
# arith, the values a double holds exactly

A double holds `±m * 2 ^ e` exactly where `m < 2 ^ 53`, `-1074 ≤ e`, and the value is below `2 ^ 1024`. This file
shows that `round` gives back such a value, with its sign. Each exact step of `arith.c` rests on it: a sum, a
difference or a product whose exact result a double holds gives that result.

- `encode_value`. The bits that `encode` gives for a significand and a power hold that value, below `2 ^ 64`.
- `roundMagnitude_exact`. On a value that a double holds, `roundMagnitude` finds its significand and its power.
- `round_exact`. `round` gives the bits of a value that a double holds, with its sign, below `2 ^ 64`.
-/

namespace Arith.Exact

open Arith

/-- The constants of `binary64`. -/
theorem fractionBits : binary64.fractionBits = 52 := rfl
theorem exponentBits : binary64.exponentBits = 11 := rfl
theorem minScale : binary64.minScale = -1074 := by decide
theorem maxScale : binary64.maxScale = 971 := by decide
theorem fieldMax : binary64.fieldMax = 2047 := by decide
theorem signPlace : binary64.signPlace = 63 := by decide

/-- The sign of `negative` as a rational factor. -/
def signOf (negative : Bool) : Rat := if negative then -1 else 1

/-- The bits that `encode` gives for a significand below `2 ^ 53` and a power from -1074 to 971 hold that value. A
significand below `2 ^ 52` is subnormal, at the power -1074. -/
theorem encode_value (negative : Bool) (n : Nat) (E : Int) (hn : n < 2 ^ 53) (low : -1074 ≤ E) (high : E ≤ 971)
    (normal : 2 ^ 52 ≤ n ∨ E = -1074) :
    binary64.finite (binary64.encode negative n E) = true ∧
      binary64.sign (binary64.encode negative n E) = negative ∧
      binary64.value (binary64.encode negative n E) = signOf negative * (n : Rat) * pow2 E ∧
      binary64.encode negative n E < 2 ^ 64 := by
  have not_over : ¬ binary64.maxScale < E := by rw [maxScale]; omega
  obtain ⟨t, ht⟩ : ∃ t : Nat, (t : Int) = E + 1074 := ⟨(E + 1074).toNat, by omega⟩
  have s_bits : binary64.signBits negative = if negative then 2 ^ 63 else 0 := by
    unfold Format.signBits
    rw [signPlace]
  by_cases sub : n < 2 ^ 52
  · -- a subnormal significand, at the power -1074
    have hE : E = -1074 := by
      rcases normal with h | h
      · omega
      · exact h
    have bits : binary64.encode negative n E = (if negative then 2 ^ 63 else 0) + n := by
      unfold Format.encode
      rw [ite_eq_right not_over, fractionBits, ite_eq_left sub, s_bits]
    rw [bits]
    have field0 : binary64.field ((if negative then 2 ^ 63 else 0) + n) = 0 := by
      unfold Format.field
      rw [fractionBits, exponentBits]
      cases negative <;> simp <;> omega
    have fraction_n : binary64.fraction ((if negative then 2 ^ 63 else 0) + n) = n := by
      unfold Format.fraction
      rw [fractionBits]
      cases negative <;> simp <;> omega
    have sign_s : binary64.sign ((if negative then 2 ^ 63 else 0) + n) = negative := by
      unfold Format.sign
      rw [signPlace]
      cases negative <;> simp <;> omega
    refine ⟨?_, sign_s, ?_, by cases negative <;> simp <;> omega⟩
    · unfold Format.finite
      rw [field0, fieldMax]
      decide
    · unfold Format.value Format.significand Format.scale
      rw [field0, fraction_n, sign_s, minScale, hE]
      simp [signOf]
  · -- a normal significand: the field is the power and 1075, and the fraction is the significand less its top bit
    have hnorm : 2 ^ 52 ≤ n := Nat.le_of_not_lt sub
    have bits : binary64.encode negative n E =
        (if negative then 2 ^ 63 else 0) + (t + 1) * 2 ^ 52 + (n - 2 ^ 52) := by
      unfold Format.encode
      rw [ite_eq_right not_over, fractionBits, ite_eq_right sub, s_bits, minScale]
      have : (E - -1074 + 1).toNat = t + 1 := by omega
      rw [this]
    rw [bits]
    have t_max : t ≤ 2045 := by omega
    have field_t : binary64.field ((if negative then 2 ^ 63 else 0) + (t + 1) * 2 ^ 52 + (n - 2 ^ 52)) = t + 1 := by
      unfold Format.field
      rw [fractionBits, exponentBits]
      cases negative <;> simp <;> omega
    have fraction_n : binary64.fraction ((if negative then 2 ^ 63 else 0) + (t + 1) * 2 ^ 52 + (n - 2 ^ 52)) =
        n - 2 ^ 52 := by
      unfold Format.fraction
      rw [fractionBits]
      cases negative <;> simp <;> omega
    have sign_s : binary64.sign ((if negative then 2 ^ 63 else 0) + (t + 1) * 2 ^ 52 + (n - 2 ^ 52)) = negative := by
      unfold Format.sign
      rw [signPlace]
      cases negative <;> simp <;> omega
    refine ⟨?_, sign_s, ?_, by cases negative <;> simp <;> omega⟩
    · unfold Format.finite
      rw [field_t, fieldMax]
      simp
      omega
    · unfold Format.value Format.significand Format.scale
      rw [field_t, fraction_n, sign_s, minScale, fractionBits]
      have field_ne : t + 1 ≠ 0 := by omega
      have whole : 2 ^ 52 + (n - 2 ^ 52) = n := by omega
      have power : ((t + 1 : Nat) : Int) + -1074 - 1 = E := by omega
      simp only [field_ne, ite_false, whole, power]
      rfl

/-- The whole power of two of `m * 2 ^ e` is the power of the top bit of `m`, plus `e`. -/
theorem floorLog2_scaled (m : Nat) (e : Int) (hm : 0 < m) :
    floorLog2 ((m : Rat) * pow2 e) = (m.log2 : Int) + e := by
  apply floorLog2_unique
  · rw [pow2_add, pow2_natCast]
    exact Rat.mul_le_mul_of_nonneg_right (Rat.natCast_le_natCast.mpr (Nat.log2_self_le (by omega)))
      (Rat.le_of_lt (pow2_pos e))
  · rw [show (m.log2 : Int) + e + 1 = ((m.log2 + 1 : Nat) : Int) + e by omega, pow2_add, pow2_natCast]
    exact Rat.mul_lt_mul_of_pos_right (Rat.natCast_lt_natCast.mpr Nat.lt_log2_self) (pow2_pos e)

/-- The power that `roundMagnitude` chooses for `m * 2 ^ e`: 52 below the power of the top bit, and -1074 at least. -/
def chosen (m : Nat) (e : Int) : Int := max ((m.log2 : Int) + e - 52) (-1074)

/-- On a value that a double holds, `roundMagnitude` gives the significand `m * 2 ^ (e - chosen)` at the chosen
power. -/
theorem roundMagnitude_exact (m : Nat) (e : Int) (hm : 0 < m) (hm53 : m < 2 ^ 53) (he : -1074 ≤ e) :
    binary64.roundMagnitude ((m : Rat) * pow2 e) = (m * 2 ^ (e - chosen m e).toNat, chosen m e) := by
  have L53 : m.log2 < 53 := (Nat.log2_lt (by omega)).mpr hm53
  have below : chosen m e ≤ e := by unfold chosen; omega
  obtain ⟨d, hd⟩ : ∃ d : Nat, (d : Int) = e - chosen m e := ⟨(e - chosen m e).toNat, by omega⟩
  have d_eq : (e - chosen m e).toNat = d := by omega
  rw [d_eq]
  have m_high : m < 2 ^ (m.log2 + 1) := Nat.lt_log2_self
  have n_bound : m * 2 ^ d < 2 ^ 53 := by
    have d_le : m.log2 + 1 + d ≤ 53 := by unfold chosen at hd; omega
    calc m * 2 ^ d < 2 ^ (m.log2 + 1) * 2 ^ d := Nat.mul_lt_mul_of_pos_right m_high (Nat.two_pow_pos d)
      _ = 2 ^ (m.log2 + 1 + d) := (Nat.pow_add 2 (m.log2 + 1) d).symm
      _ ≤ 2 ^ 53 := Nat.pow_le_pow_right (by decide) d_le
  have scaled : (m : Rat) * pow2 e * pow2 (-chosen m e) = ((m * 2 ^ d : Nat) : Rat) := by
    rw [Rat.mul_assoc, ← pow2_add, ← Int.sub_eq_add_neg, ← hd, pow2_natCast, Rat.natCast_mul]
  unfold Format.roundMagnitude
  simp only [floorLog2_scaled m e hm, fractionBits, minScale]
  have chosen_eq : max ((m.log2 : Int) + e - ((52 : Nat) : Int)) (-1074) = chosen m e := rfl
  rw [chosen_eq, scaled]
  have floor_n : (((m * 2 ^ d : Nat) : Rat).floor).toNat = m * 2 ^ d := by
    rw [← Rat.intCast_natCast, Rat.floor_intCast]
    rfl
  rw [floor_n]
  have rest_zero : ((m * 2 ^ d : Nat) : Rat) - ((m * 2 ^ d : Nat) : Rat) = 0 := Rat.sub_self
  rw [rest_zero]
  have no_up : ¬ ((1 : Rat) / 2 < 0 ∨ ((0 : Rat) = 1 / 2 ∧ m * 2 ^ d % 2 = 1)) := by grind
  rw [ite_eq_right no_up]
  have no_carry : m * 2 ^ d ≠ 2 ^ (52 + 1) := by omega
  rw [ite_eq_right no_carry]

/-- A double holds `±m * 2 ^ e` with `m` from 1 to below `2 ^ 53`, `e` at least -1074, and its top bit at most at the
power 1023. `round` gives its bits, a finite value of its sign. -/
theorem round_exact (negative : Bool) (m : Nat) (e : Int) (hm : 0 < m) (hm53 : m < 2 ^ 53) (he : -1074 ≤ e)
    (top : (m.log2 : Int) + e ≤ 1023) :
    binary64.finite (binary64.round (signOf negative * (m : Rat) * pow2 e)) = true ∧
      binary64.sign (binary64.round (signOf negative * (m : Rat) * pow2 e)) = negative ∧
      binary64.value (binary64.round (signOf negative * (m : Rat) * pow2 e)) = signOf negative * (m : Rat) * pow2 e ∧
      binary64.round (signOf negative * (m : Rat) * pow2 e) < 2 ^ 64 := by
  have m_pos : (0 : Rat) < (m : Rat) := Rat.natCast_lt_natCast.mpr hm
  have magnitude_pos : 0 < (m : Rat) * pow2 e := Rat.mul_pos m_pos (pow2_pos e)
  have q_eq : signOf negative * (m : Rat) * pow2 e = signOf negative * ((m : Rat) * pow2 e) := Rat.mul_assoc _ _ _
  have q_ne : signOf negative * ((m : Rat) * pow2 e) ≠ 0 := by
    cases negative <;> simp only [signOf] <;> grind
  have q_neg : decide (signOf negative * ((m : Rat) * pow2 e) < 0) = negative := by
    cases negative
    · rw [decide_eq_false_iff_not]
      simp only [signOf]
      grind
    · rw [decide_eq_true_iff]
      simp only [signOf]
      grind
  have q_abs : (if signOf negative * ((m : Rat) * pow2 e) < 0 then -(signOf negative * ((m : Rat) * pow2 e))
      else signOf negative * ((m : Rat) * pow2 e)) = (m : Rat) * pow2 e := by
    cases negative <;> simp only [signOf] <;> split <;> grind
  have L53 : m.log2 < 53 := (Nat.log2_lt (by omega)).mpr hm53
  have below : chosen m e ≤ e := by unfold chosen; omega
  obtain ⟨d, hd⟩ : ∃ d : Nat, (d : Int) = e - chosen m e := ⟨(e - chosen m e).toNat, by omega⟩
  have d_eq : (e - chosen m e).toNat = d := by omega
  have m_low : 2 ^ m.log2 ≤ m := Nat.log2_self_le (by omega)
  have m_high : m < 2 ^ (m.log2 + 1) := Nat.lt_log2_self
  have n_bound : m * 2 ^ d < 2 ^ 53 := by
    have d_le : m.log2 + 1 + d ≤ 53 := by unfold chosen at hd; omega
    calc m * 2 ^ d < 2 ^ (m.log2 + 1) * 2 ^ d := Nat.mul_lt_mul_of_pos_right m_high (Nat.two_pow_pos d)
      _ = 2 ^ (m.log2 + 1 + d) := (Nat.pow_add 2 (m.log2 + 1) d).symm
      _ ≤ 2 ^ 53 := Nat.pow_le_pow_right (by decide) d_le
  have normal : 2 ^ 52 ≤ m * 2 ^ d ∨ chosen m e = -1074 := by
    by_cases at_least : -1074 ≤ (m.log2 : Int) + e - 52
    · left
      have d_val : d = 52 - m.log2 := by unfold chosen at hd; omega
      calc 2 ^ 52 = 2 ^ m.log2 * 2 ^ d := by rw [← Nat.pow_add, d_val]; congr 1; omega
        _ ≤ m * 2 ^ d := Nat.mul_le_mul_right _ m_low
    · right
      unfold chosen
      omega
  have encoded := encode_value negative (m * 2 ^ d) (chosen m e) n_bound (by unfold chosen; omega)
    (by unfold chosen; omega) normal
  have value_eq : signOf negative * ((m * 2 ^ d : Nat) : Rat) * pow2 (chosen m e) =
      signOf negative * (m : Rat) * pow2 e := by
    rw [Rat.natCast_mul, Rat.natCast_pow, Rat.mul_assoc, Rat.mul_assoc, Rat.mul_assoc]
    congr 1
    congr 1
    rw [show ((2 : Nat) : Rat) ^ d = pow2 (d : Int) by rw [pow2_natCast, Rat.natCast_pow], ← pow2_add, hd]
    congr 1
    omega
  unfold Format.round
  rw [q_eq, ite_eq_right q_ne]
  simp only [q_abs]
  simp only [q_neg]
  rw [roundMagnitude_exact m e hm hm53 he, d_eq]
  refine ⟨encoded.1, encoded.2.1, ?_, encoded.2.2.2⟩
  rw [encoded.2.2.1, value_eq]
  exact q_eq

end Arith.Exact
