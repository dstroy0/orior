import Arith.Floor

/-!
# arith, the round of a double to the nearest whole value

`arith_round` takes the whole part toward 0 and the part that remains. It steps the whole part up by 1 where the part
left is at least 1/2, and down by 1 where the part left is at most -1/2. The theorems here show each step exact. The
value that `round` gives is the nearest whole value, and a tie goes away from 0.

- `zero_facts`. The bits of a zero of either sign: finite, of the value 0.
- `add_value`. A sum of finite values that a double holds is that sum, 0 included.
- `eq_finite`. `==` of finite values compares the values.
- `pow2_neg_one`, `half_facts`, `neg_half_facts`. The bits of 1/2 and of -1/2.
- `fraction_split`. The value less its whole part toward 0 is a significand below `2 ^ 53` at a power of a double.
- `fraction_exact`. The difference of finite bits and their whole part is exact.
- `nearest`. The whole value that `round` gives, from the value and its whole part toward 0.
- `round_value`. `round` of finite bits gives finite bits that hold `nearest`.
- `round_nearest`. `nearest` is at most 1/2 from the value, each other integer is at least 1/2 from it, and a tie
  goes away from 0.
-/

namespace Arith.Round

open Arith Arith.Exact Arith.Bits Arith.Whole Arith.Floor Arith.Functions

/-- The bits of a zero of either sign are finite, below `2 ^ 64`, and of the value 0. -/
theorem zero_facts (s : Bool) : binary64.finite (binary64.zero s) = true ∧ binary64.value (binary64.zero s) = 0 ∧
    binary64.zero s < 2 ^ 64 := by
  have sig : binary64.significand (binary64.zero s) = 0 := by cases s <;> decide
  refine ⟨by cases s <;> decide, ?_, by cases s <;> decide⟩
  unfold Format.value
  rw [sig]
  simp

/-- The sum of two finite values is the bits of that sum, where a double holds the sum. The sum can be 0. -/
theorem add_value (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true)
    (negative : Bool) (m : Nat) (e : Int) (hm53 : m < 2 ^ 53) (he : -1074 ≤ e)
    (top : (m.log2 : Int) + e ≤ 1023)
    (hsum : binary64.value x + binary64.value y = signOf negative * (m : Rat) * pow2 e) :
    binary64.finite (binary64.add x y) = true ∧
      binary64.value (binary64.add x y) = binary64.value x + binary64.value y ∧ binary64.add x y < 2 ^ 64 := by
  by_cases m0 : m = 0
  · subst m0
    have q0 : binary64.value x + binary64.value y = 0 := by rw [hsum]; simp
    obtain ⟨xn, xi⟩ := not_special x hx
    obtain ⟨yn, yi⟩ := not_special y hy
    obtain ⟨zfin, zval, zbound⟩ := zero_facts (binary64.sign x && binary64.sign y)
    unfold Format.add
    simp only [xn, yn, xi, yi, Bool.false_eq_true, or_self, and_self, ↓reduceIte, q0]
    exact ⟨zfin, zval, zbound⟩
  · obtain ⟨sfin, -, sval, sbound⟩ := add_exact x y hx hy negative m e (by omega) hm53 he top hsum
    exact ⟨sfin, by rw [sval, hsum], sbound⟩

/-- `==` of two finite values compares the values. -/
theorem eq_finite (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true) :
    binary64.eq x y = decide (binary64.value x = binary64.value y) := by
  obtain ⟨xn, xi⟩ := not_special x hx
  obtain ⟨yn, yi⟩ := not_special y hy
  unfold Format.eq
  simp only [xn, yn, xi, yi, Bool.false_eq_true, or_self, ↓reduceIte]

theorem pow2_neg_one : pow2 (-1) = 1 / 2 := by
  have h := pow2_mul_neg 1
  rw [pow2_one] at h
  grind

/-- The bits of 1/2: finite, of the value 1/2, below `2 ^ 64`. -/
theorem half_facts : binary64.finite half = true ∧ binary64.value half = 1 / 2 ∧ half < 2 ^ 64 := by
  have h := round_exact false 1 (-1) (by decide) (by decide) (by decide) (by decide)
  have eq : signOf false * ((1 : Nat) : Rat) * pow2 (-1) = 1 / 2 := by
    rw [pow2_neg_one]
    simp [signOf]
  rw [eq] at h
  exact ⟨h.1, h.2.2.1, h.2.2.2⟩

/-- The bits of -1/2: finite, of the value -1/2. -/
theorem neg_half_facts : binary64.finite (lit (-1 / 2)) = true ∧ binary64.value (lit (-1 / 2)) = -1 / 2 := by
  have h := round_exact true 1 (-1) (by decide) (by decide) (by decide) (by decide)
  have eq : signOf true * ((1 : Nat) : Rat) * pow2 (-1) = -1 / 2 := by
    rw [pow2_neg_one]
    simp only [signOf, ↓reduceIte]
    grind
  rw [eq] at h
  exact ⟨h.1, h.2.2.1⟩

/-- The value of bits less its whole part toward 0 is a significand below `2 ^ 53` at a power that a double holds. -/
theorem fraction_split (x : Nat) : ∃ (s : Bool) (m : Nat) (e : Int),
    binary64.value x - ((binary64.truncate x : Int) : Rat) = signOf s * (m : Rat) * pow2 e ∧ m < 2 ^ 53 ∧
      -1074 ≤ e ∧ (m.log2 : Int) + e ≤ 1023 := by
  have hv : binary64.value x =
      signOf (binary64.sign x) * ((binary64.significand x : Rat) * pow2 (binary64.scale x)) := by
    rw [← Rat.mul_assoc]
    rfl
  have hN : binary64.significand x < 2 ^ 53 := by
    unfold Format.significand Format.fraction
    rw [fractionBits]
    have := Nat.mod_lt x (Nat.two_pow_pos 52)
    split <;> omega
  have hE : -1074 ≤ binary64.scale x := by
    unfold Format.scale
    rw [minScale]
    split <;> omega
  have hM := Rat.mul_nonneg (Rat.natCast_nonneg (a := binary64.significand x))
    (Rat.le_of_lt (pow2_pos (binary64.scale x)))
  have hT := truncate_of x (binary64.sign x) _ hv hM
  rw [hT, hv]
  generalize binary64.significand x = N at hN
  generalize binary64.scale x = E at hE
  generalize binary64.sign x = s
  by_cases up : 0 ≤ E
  · -- the power is at 0 or above: the value is whole, and nothing remains
    obtain ⟨n, hn⟩ := Int.eq_ofNat_of_zero_le up
    subst hn
    rw [pow2_natCast, ← Rat.natCast_mul, floor_natCast, Rat.intCast_natCast]
    refine ⟨false, 0, 0, ?_, by decide, by decide, by decide⟩
    rw [Rat.sub_self]
    simp
  · -- the power is below 0: the bits below the point remain
    obtain ⟨k, hk⟩ : ∃ k : Nat, E = -(k : Int) := ⟨(-E).toNat, by omega⟩
    subst hk
    rw [floor_scaled, Rat.intCast_natCast]
    have whole_mod := Nat.div_add_mod N (2 ^ k)
    have left_eq : (N : Rat) * pow2 (-(k : Int)) =
        ((N / 2 ^ k : Nat) : Rat) + ((N % 2 ^ k : Nat) : Rat) * pow2 (-(k : Int)) := by
      conv => lhs; rw [← whole_mod]
      rw [Rat.natCast_add, Rat.add_mul, scaled_cancel]
    have hm : N % 2 ^ k < 2 ^ 53 := Nat.lt_of_le_of_lt (Nat.mod_le N _) hN
    have log_le : (N % 2 ^ k).log2 < 53 := by
      by_cases z : N % 2 ^ k = 0
      · rw [z]
        decide
      · exact (Nat.log2_lt z).mpr hm
    refine ⟨s, N % 2 ^ k, -(k : Int), ?_, hm, hE, by omega⟩
    rw [left_eq]
    grind

/-- The difference of finite bits and their whole part toward 0 is finite and exact. -/
theorem fraction_exact (x : Nat) (hx : x < 2 ^ 64) (hfin : binary64.finite x = true) :
    binary64.finite (sub x (whole x)) = true ∧
      binary64.value (sub x (whole x)) = binary64.value x - ((binary64.truncate x : Int) : Rat) ∧
      sub x (whole x) < 2 ^ 64 := by
  obtain ⟨wfin, -, wval, -⟩ := whole_value x hx hfin
  have wle : whole x ≤ x := by
    unfold Functions.whole
    dsimp only
    split
    · exact Nat.le_refl x
    · split
      · exact Nat.and_le_left
      · exact Nat.and_le_left
  obtain ⟨nfin, -, nval, -⟩ := neg_facts (whole x) (Nat.lt_of_le_of_lt wle hx) wfin
  obtain ⟨s, m, e, hsplit, hm, he, top⟩ := fraction_split x
  have hsum : binary64.value x + binary64.value (binary64.neg (whole x)) = signOf s * (m : Rat) * pow2 e := by
    rw [nval, wval, ← hsplit]
    grind
  obtain ⟨sfin, sval, sbound⟩ := add_value x (binary64.neg (whole x)) hfin nfin s m e hm he top hsum
  unfold Functions.sub Format.sub
  refine ⟨sfin, ?_, sbound⟩
  rw [sval, nval, wval]
  grind

/-- The whole value that `arith_round` gives, from the value `v` and its whole part `T` toward 0. -/
def nearest (v : Rat) (T : Int) : Int :=
  if 1 / 2 ≤ v - T then T + 1 else if v - T ≤ -1 / 2 then T - 1 else T

/-- `arith_round` of finite bits gives finite bits that hold `nearest` of the value and its whole part. -/
theorem round_value (x : Nat) (hx : x < 2 ^ 64) (hfin : binary64.finite x = true) :
    binary64.finite (round x) = true ∧
      binary64.value (round x) = ((nearest (binary64.value x) (binary64.truncate x) : Int) : Rat) := by
  obtain ⟨wfin, -, wval, -⟩ := whole_value x hx hfin
  obtain ⟨lfin, lval, -⟩ := fraction_exact x hx hfin
  obtain ⟨hfin', hval, -⟩ := half_facts
  obtain ⟨nfin, nval⟩ := neg_half_facts
  obtain ⟨cfin, cval⟩ := ceil_value x hx hfin
  obtain ⟨ffin, fval⟩ := floor_value x hx hfin
  have facts := truncate_facts (binary64.value x) (binary64.truncate x) rfl
  have up : ((binary64.truncate x : Int) : Rat) < binary64.value x → add (whole x) one = ceil x := by
    intro h
    unfold Functions.ceil
    simp only [Functions.lt, lt_finite (whole x) x wfin hfin, wval, h, decide_true, ↓reduceIte]
  have down : binary64.value x < ((binary64.truncate x : Int) : Rat) → sub (whole x) one = floor x := by
    intro h
    unfold Functions.floor
    simp only [Functions.gt, Format.gt, lt_finite x (whole x) hfin wfin, wval, h, decide_true, ↓reduceIte]
  unfold Functions.round
  simp only [Functions.ge, Format.ge, Functions.le, Format.le, lt_finite half (sub x (whole x)) hfin' lfin,
    eq_finite half (sub x (whole x)) hfin' lfin, lt_finite (sub x (whole x)) (lit (-1 / 2)) lfin nfin,
    eq_finite (sub x (whole x)) (lit (-1 / 2)) lfin nfin, lval, hval, nval, Bool.or_eq_true, decide_eq_true_eq]
  unfold nearest
  generalize binary64.value x = v at facts up down cval fval ⊢
  generalize binary64.truncate x = T at facts up down cval fval wval ⊢
  by_cases h1 : 1 / 2 ≤ v - T
  · have c : 1 / 2 < v - T ∨ 1 / 2 = v - T := by grind
    have lt : (T : Rat) < v := by grind
    obtain ⟨-, high⟩ := facts.2.1 lt
    simp only [c, h1, ↓reduceIte]
    rw [up lt]
    refine ⟨cfin, ?_⟩
    rw [cval, show -((-v).floor) = T + 1 from ?_]
    have : (-v).floor = -(T + 1) := floor_eq
      (by simp only [Rat.intCast_neg, Rat.intCast_add, Rat.intCast_one]; grind)
      (by simp only [Rat.intCast_neg, Rat.intCast_add, Rat.intCast_one]; grind)
    omega
  · have c : ¬ (1 / 2 < v - T ∨ 1 / 2 = v - T) := fun h =>
      h1 (h.elim Rat.le_of_lt (fun e => e ▸ Rat.le_refl))
    simp only [c, h1, ↓reduceIte]
    by_cases h2 : v - T ≤ -1 / 2
    · have d : v - T < -1 / 2 ∨ v - T = -1 / 2 := by grind
      have lt : v < (T : Rat) := by grind
      obtain ⟨-, low⟩ := facts.1.1 lt
      simp only [d, h2, ↓reduceIte]
      rw [down lt]
      refine ⟨ffin, ?_⟩
      rw [fval, floor_eq (z := T - 1) (by rw [Rat.intCast_sub, Rat.intCast_one]; exact low)
        (by rw [Int.sub_add_cancel]; exact lt)]
    · have d : ¬ (v - T < -1 / 2 ∨ v - T = -1 / 2) := fun h =>
        h2 (h.elim Rat.le_of_lt (fun e => e ▸ Rat.le_refl))
      simp only [d, h2, ↓reduceIte]
      exact ⟨wfin, wval⟩

/-- A value 1/2 above another lies above it. -/
theorem half_gap {a b : Rat} (tie : a - b = 1 / 2) : b < a := by
  refine Rat.not_le.mp (fun h => ?_)
  have s := (Rat.le_iff_sub_nonneg a b).mp h
  rw [← Rat.neg_sub, tie] at s
  have hpos : (0 : Rat) < 1 / 2 := pow2_neg_one ▸ pow2_pos (-1)
  grind

/-- `nearest` is at most 1/2 from the value. Each other integer is at least 1/2 from the value. Where the value lies
at 1/2 from it, `nearest` lies away from 0. -/
theorem round_nearest (v : Rat) (T : Int) (hT : T = if v < 0 then -((-v).floor) else v.floor) :
    ((nearest v T : Rat) - 1 / 2 ≤ v ∧ v ≤ (nearest v T : Rat) + 1 / 2) ∧
      (∀ z : Int, z ≠ nearest v T → (z : Rat) + 1 / 2 ≤ v ∨ v ≤ (z : Rat) - 1 / 2) ∧
      (v - (nearest v T : Rat) = 1 / 2 → v < 0) ∧ ((nearest v T : Rat) - v = 1 / 2 → 0 < v) := by
  have facts := truncate_facts v T hT
  have near : (nearest v T : Rat) - 1 / 2 ≤ v ∧ v ≤ (nearest v T : Rat) + 1 / 2 := by
    unfold nearest
    by_cases h1 : 1 / 2 ≤ v - T
    · simp only [h1, ↓reduceIte, Rat.intCast_add, Rat.intCast_one]
      obtain ⟨-, high⟩ := facts.2.1 (by grind)
      constructor <;> grind
    · simp only [h1, ↓reduceIte]
      by_cases h2 : v - T ≤ -1 / 2
      · simp only [h2, ↓reduceIte, Rat.intCast_sub, Rat.intCast_one]
        obtain ⟨-, low⟩ := facts.1.1 (by grind)
        constructor <;> grind
      · simp only [h2, ↓reduceIte]
        constructor <;> grind
  refine ⟨near, ?_, ?_, ?_⟩
  · intro z hz
    rcases Int.lt_or_gt_of_ne hz with lt | gt
    · have : (z : Rat) + 1 ≤ (nearest v T : Rat) := by
        rw [← Rat.intCast_one, ← Rat.intCast_add, Rat.intCast_le_intCast]
        omega
      left
      grind
    · have : (nearest v T : Rat) + 1 ≤ (z : Rat) := by
        rw [← Rat.intCast_one, ← Rat.intCast_add, Rat.intCast_le_intCast]
        omega
      right
      grind
  · intro tie
    unfold nearest at tie
    generalize hcast : ((T : Int) : Rat) = t at facts
    obtain ⟨⟨below, -⟩, ⟨above, -⟩⟩ := facts
    by_cases h1 : 1 / 2 ≤ v - T
    · simp only [h1, ↓reduceIte, Rat.intCast_add, Rat.intCast_one] at tie
      rw [hcast] at h1 tie
      obtain ⟨-, high⟩ := above (by grind)
      exact (Rat.not_le.mpr (half_gap tie) high).elim
    · simp only [h1, ↓reduceIte] at tie
      by_cases h2 : v - T ≤ -1 / 2
      · rw [hcast] at h2
        exact (below (by grind)).1
      · simp only [h2, ↓reduceIte] at tie
        exact (h1 (by rw [tie]; exact Rat.le_refl)).elim
  · intro tie
    unfold nearest at tie
    generalize hcast : ((T : Int) : Rat) = t at facts
    obtain ⟨⟨below, -⟩, ⟨above, -⟩⟩ := facts
    by_cases h1 : 1 / 2 ≤ v - T
    · rw [hcast] at h1
      exact (above (by grind)).1
    · simp only [h1, ↓reduceIte] at tie
      by_cases h2 : v - T ≤ -1 / 2
      · simp only [h2, ↓reduceIte, Rat.intCast_sub, Rat.intCast_one] at tie
        rw [hcast] at h2 tie
        obtain ⟨-, low⟩ := below (by grind)
        exact (Rat.not_le.mpr (half_gap tie) low).elim
      · simp only [h2, ↓reduceIte] at tie
        have at_half : v - T = -1 / 2 := by grind
        exact (h2 (by rw [at_half]; exact Rat.le_refl)).elim

end Arith.Round
