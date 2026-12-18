import Arith.Bits

/-!
# arith, the whole part of a double

`arith_whole` clears the bits of a double below its point. The theorem here shows that the bits it keeps hold the
whole part of the value toward 0, with the sign of the value. `truncate` of `binary64` states that whole part as the
rationals give it.

- `fields`. The sign, the exponent field and the fraction of bits built from them.
- `value_normal`, `value_subnormal`. The value of bits as the sign, the significand and the power give it.
- `floor_eq`, `floor_scaled`, `scaled_cancel`. The floor of a natural number scaled down by a power of two.
- `truncate_of`. The whole part of a value with a sign is the floor of its magnitude, with that sign.
- `below_pow`, `below_one`, `signed_bound`. The bounds of a significand at a power.
- `finite_of_field`. Bits with an exponent field below `fieldMax` are finite.
- `whole_value`. `whole` of finite bits gives finite bits of the same sign that hold the whole part of the value.
  Where the value changes, it lies between `-2 ^ 52` and `2 ^ 52`.
-/

namespace Arith.Whole

open Arith Arith.Exact Arith.Bits Arith.Functions

theorem fields (s : Bool) (f r : Nat) (hf : f < 2048) (hr : r < 2 ^ 52) :
    binary64.sign (signPart s + f * 2 ^ 52 + r) = s ∧
      binary64.field (signPart s + f * 2 ^ 52 + r) = f ∧
      binary64.fraction (signPart s + f * 2 ^ 52 + r) = r := by
  unfold signPart Format.sign Format.field Format.fraction
  rw [signPlace, fractionBits, exponentBits]
  cases s <;> simp <;> omega

theorem value_normal (y : Nat) (hfield : binary64.field y ≠ 0) :
    binary64.value y = signOf (binary64.sign y) * ((2 ^ 52 + binary64.fraction y : Nat) : Rat) *
      pow2 ((binary64.field y : Int) - 1075) := by
  unfold Format.value Format.significand Format.scale
  simp only [hfield, ↓reduceIte]
  rw [fractionBits, minScale, show (binary64.field y : Int) + -1074 - 1 = (binary64.field y : Int) - 1075 by omega]
  rfl

theorem value_subnormal (y : Nat) (hfield : binary64.field y = 0) :
    binary64.value y = signOf (binary64.sign y) * ((binary64.fraction y : Nat) : Rat) * pow2 (-1074) := by
  unfold Format.value Format.significand Format.scale
  simp only [hfield, ↓reduceIte]
  rw [minScale]
  rfl

theorem floor_eq {q : Rat} {z : Int} (h1 : (z : Rat) ≤ q) (h2 : q < ((z + 1 : Int) : Rat)) : q.floor = z := by
  have low := Rat.le_floor_iff.mpr h1
  have high := Rat.floor_lt_iff.mpr h2
  omega

theorem scaled_cancel (z k : Nat) : ((2 ^ k * z : Nat) : Rat) * pow2 (-(k : Int)) = (z : Rat) := by
  rw [Rat.natCast_mul, ← pow2_natCast, Rat.mul_comm (pow2 (k : Int)), Rat.mul_assoc, pow2_mul_neg, Rat.mul_one]

/-- A natural number scaled down by `2 ^ k` has the quotient of natural numbers as its floor. -/
theorem floor_scaled (N k : Nat) : ((N : Rat) * pow2 (-(k : Int))).floor = ((N / 2 ^ k : Nat) : Int) := by
  have hP : 0 < 2 ^ k := Nat.two_pow_pos k
  have low : 2 ^ k * (N / 2 ^ k) ≤ N := Nat.mul_div_le N (2 ^ k)
  have high : N < 2 ^ k * (N / 2 ^ k + 1) := by
    have := Nat.div_add_mod N (2 ^ k)
    have := Nat.mod_lt N hP
    rw [Nat.mul_add, Nat.mul_one]
    omega
  apply floor_eq
  · rw [Rat.intCast_natCast, ← scaled_cancel (N / 2 ^ k) k]
    exact Rat.mul_le_mul_of_nonneg_right (Rat.natCast_le_natCast.mpr low) (Rat.le_of_lt (pow2_pos _))
  · rw [show ((N / 2 ^ k : Nat) : Int) + 1 = ((N / 2 ^ k + 1 : Nat) : Int) by omega, Rat.intCast_natCast,
      ← scaled_cancel (N / 2 ^ k + 1) k]
    exact Rat.mul_lt_mul_of_pos_right (Rat.natCast_lt_natCast.mpr high) (pow2_pos _)

/-- A natural number has itself as its floor. -/
theorem floor_natCast (n : Nat) : ((n : Rat)).floor = (n : Int) := by
  rw [← Rat.intCast_natCast, Rat.floor_intCast]

/-- The whole part of a value with a sign is the floor of its magnitude, with that sign. -/
theorem truncate_of (y : Nat) (s : Bool) (M : Rat) (hv : binary64.value y = signOf s * M) (hM : 0 ≤ M) :
    ((binary64.truncate y : Int) : Rat) = signOf s * ((M.floor : Int) : Rat) := by
  unfold Format.truncate
  simp only [hv]
  cases s
  · simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul]
    rw [ite_eq_right (Rat.not_lt.mpr hM)]
  · simp only [signOf, ↓reduceIte]
    by_cases zero : M = 0
    · subst zero
      simp only [Rat.mul_zero, Rat.lt_irrefl, ↓reduceIte]
      rw [show (0 : Rat) = ((0 : Int) : Rat) from rfl, Rat.floor_intCast]
      simp
    · have pos : 0 < M := Rat.lt_of_le_of_ne hM (Ne.symm zero)
      have neg : -1 * M < 0 := by grind
      rw [ite_eq_left neg, show -(-1 * M) = M by grind, Rat.intCast_neg]
      grind

/-- A significand below `2 ^ 53` at a power at most `j - 53` is below `2 ^ j`. -/
theorem below_pow (n : Nat) (e j : Int) (hn : n < 2 ^ 53) (he : e ≤ j - 53) : (n : Rat) * pow2 e < pow2 j := by
  have step : (n : Rat) * pow2 e ≤ (n : Rat) * pow2 (j - 53) :=
    Rat.mul_le_mul_of_nonneg_left (pow2_le_pow2 he) Rat.natCast_nonneg
  have top : (n : Rat) * pow2 (j - 53) < ((2 ^ 53 : Nat) : Rat) * pow2 (j - 53) :=
    Rat.mul_lt_mul_of_pos_right (Rat.natCast_lt_natCast.mpr hn) (pow2_pos _)
  have whole : ((2 ^ 53 : Nat) : Rat) * pow2 (j - 53) = pow2 j := by
    rw [← pow2_natCast, ← pow2_add]
    congr 1
    omega
  exact rat_lt_of_le_of_lt step (whole ▸ top)

/-- A significand below `2 ^ 53` at a power at most -53 is below 1. -/
theorem below_one (n : Nat) (e : Int) (hn : n < 2 ^ 53) (he : e ≤ -53) : (n : Rat) * pow2 e < 1 :=
  pow2_zero ▸ below_pow n e 0 hn (by omega)

/-- Bits with an exponent field below `fieldMax` are finite. -/
theorem finite_of_field (y : Nat) (h : binary64.field y < 2047) : binary64.finite y = true := by
  unfold Format.finite
  rw [fieldMax]
  simp only [ne_eq, decide_eq_true_eq]
  omega

/-- A magnitude below `j`, with either sign, lies between `-j` and `j`. -/
theorem signed_bound (s : Bool) (M j : Rat) (h0 : 0 ≤ M) (h1 : M < j) : -j < signOf s * M ∧ signOf s * M < j := by
  cases s <;> simp only [signOf, Bool.false_eq_true, ↓reduceIte] <;> constructor <;> grind

/-- `arith_whole` of finite bits gives finite bits of the same sign, and its bits hold the whole part of the value
toward 0. Where the value changes, the value lies between `-2 ^ 52` and `2 ^ 52`. -/
theorem whole_value (x : Nat) (hx : x < 2 ^ 64) (hfin : binary64.finite x = true) :
    binary64.finite (whole x) = true ∧ binary64.sign (whole x) = binary64.sign x ∧
      binary64.value (whole x) = ((binary64.truncate x : Int) : Rat) ∧
      (binary64.value (whole x) = binary64.value x ∨
        (-pow2 52 < binary64.value x ∧ binary64.value x < pow2 52)) := by
  have f_ne : binary64.field x ≠ 2047 := by
    unfold Format.finite at hfin
    rw [fieldMax] at hfin
    simpa using hfin
  obtain ⟨hdec, hf, hr⟩ := decompose x hx
  generalize hs : binary64.sign x = s at hdec
  generalize hF : binary64.field x = f at hdec hf f_ne
  generalize hR : binary64.fraction x = r at hdec hr
  subst hdec
  have f_lt : f < 2047 := by omega
  obtain ⟨sign_x, field_x, fraction_x⟩ := fields s f r hf hr
  simp only [Functions.whole, exponent_field, field_x]
  by_cases big : 52 ≤ (f : Int) - 1023
  · -- the point is at or past the last bit: the bits are whole already
    rw [ite_eq_left big]
    refine ⟨finite_of_field _ (by rw [field_x]; omega), sign_x, ?_, Or.inl rfl⟩
    have hv := value_normal (signPart s + f * 2 ^ 52 + r) (by rw [field_x]; omega)
    rw [field_x, fraction_x, sign_x] at hv
    have hj : (f : Int) - 1075 = ((f - 1075 : Nat) : Int) := by omega
    rw [hj, pow2_natCast, Rat.mul_assoc, ← Rat.natCast_mul] at hv
    rw [truncate_of _ s _ hv Rat.natCast_nonneg, floor_natCast, Rat.intCast_natCast, hv]
  rw [ite_eq_right big]
  by_cases small : (f : Int) - 1023 < 0
  · -- the value is below 1: the sign bit alone stays, a zero of the sign
    rw [ite_eq_left small, sign_mask, sign_x]
    have z := fields s 0 0 (by decide) (by decide)
    rw [Nat.zero_mul, Nat.add_zero] at z
    obtain ⟨M, hv, hM, hM1⟩ :
        ∃ M : Rat, binary64.value (signPart s + f * 2 ^ 52 + r) = signOf s * M ∧ 0 ≤ M ∧ M < 1 := by
      by_cases f0 : f = 0
      · have hv := value_subnormal (signPart s + f * 2 ^ 52 + r) (by rw [field_x]; exact f0)
        rw [fraction_x, sign_x] at hv
        exact ⟨(r : Rat) * pow2 (-1074), by rw [hv, Rat.mul_assoc],
          Rat.mul_nonneg Rat.natCast_nonneg (Rat.le_of_lt (pow2_pos _)), below_one r _ (by omega) (by omega)⟩
      · have hv := value_normal (signPart s + f * 2 ^ 52 + r) (by rw [field_x]; exact f0)
        rw [field_x, fraction_x, sign_x] at hv
        exact ⟨((2 ^ 52 + r : Nat) : Rat) * pow2 ((f : Int) - 1075), by rw [hv, Rat.mul_assoc],
          Rat.mul_nonneg Rat.natCast_nonneg (Rat.le_of_lt (pow2_pos _)), below_one _ _ (by omega) (by omega)⟩
    have one_le : (1 : Rat) ≤ pow2 52 := by
      rw [← pow2_zero]
      exact pow2_le_pow2 (by decide)
    refine ⟨finite_of_field _ (by rw [z.2.1]; decide), z.1, ?_, Or.inr ?_⟩
    · rw [value_subnormal _ z.2.1, z.2.2, truncate_of _ s M hv hM,
        floor_eq (z := 0) (by simpa using hM) (by simpa using hM1)]
      simp
    · rw [hv]
      exact signed_bound s M _ hM (rat_lt_of_lt_of_le hM1 one_le)
  · -- the point falls inside the fraction: the mask clears the k bits below it
    rw [ite_eq_right small]
    have k_eq : 52 - ((f : Int) - 1023).toNat = 1075 - f := by omega
    rw [k_eq]
    generalize hk : 1075 - f = k
    unfold wordMask
    rw [clear_low _ k hx (by omega)]
    have split52 : 2 ^ 52 = 2 ^ k * 2 ^ (52 - k) := by rw [← Nat.pow_add]; congr 1; omega
    have split63 : 2 ^ 63 = 2 ^ k * 2 ^ (63 - k) := by rw [← Nat.pow_add]; congr 1; omega
    have hB : signPart s + f * 2 ^ 52 = 2 ^ k * ((if s then 2 ^ (63 - k) else 0) + f * 2 ^ (52 - k)) := by
      unfold signPart
      cases s
      · simp only [Bool.false_eq_true, ↓reduceIte, Nat.zero_add]
        rw [split52, Nat.mul_left_comm]
      · simp only [↓reduceIte]
        rw [Nat.mul_add, split63, split52, Nat.mul_left_comm f]
    generalize (if s then 2 ^ (63 - k) else 0) + f * 2 ^ (52 - k) = B at hB
    have hdiv : (signPart s + f * 2 ^ 52 + r) / 2 ^ k = B + r / 2 ^ k := by
      rw [hB, Nat.add_comm (2 ^ k * B) r, Nat.add_mul_div_left r B (Nat.two_pow_pos k), Nat.add_comm]
    rw [hdiv, Nat.mul_add, ← hB]
    have low_le : 2 ^ k * (r / 2 ^ k) ≤ r := Nat.mul_div_le r (2 ^ k)
    obtain ⟨sign_w, field_w, fraction_w⟩ := fields s f (2 ^ k * (r / 2 ^ k)) hf (by omega)
    have power : (f : Int) - 1075 = -(k : Int) := by omega
    have hv := value_normal (signPart s + f * 2 ^ 52 + r) (by rw [field_x]; omega)
    rw [field_x, fraction_x, sign_x, power, Rat.mul_assoc] at hv
    have hM := Rat.mul_nonneg (Rat.natCast_nonneg (a := 2 ^ 52 + r)) (Rat.le_of_lt (pow2_pos (-(k : Int))))
    refine ⟨finite_of_field _ (by rw [field_w]; omega), sign_w, ?_, Or.inr ?_⟩
    rotate_left
    · rw [hv]
      exact signed_bound s _ _ hM (below_pow _ _ 52 (by omega) (by omega))
    have N_div : (2 ^ 52 + r) / 2 ^ k = 2 ^ (52 - k) + r / 2 ^ k := by
      rw [split52, Nat.add_comm (2 ^ k * 2 ^ (52 - k)) r, Nat.add_mul_div_left r _ (Nat.two_pow_pos k), Nat.add_comm]
    have sig_w : 2 ^ 52 + 2 ^ k * (r / 2 ^ k) = 2 ^ k * ((2 ^ 52 + r) / 2 ^ k) := by
      rw [N_div, Nat.mul_add, ← split52]
    rw [value_normal _ (by rw [field_w]; omega), field_w, fraction_w, sign_w, sig_w, power, Rat.mul_assoc,
      scaled_cancel]
    rw [truncate_of _ s _ hv hM, floor_scaled, Rat.intCast_natCast]

end Arith.Whole
