import Arith.Exact32
import Arith.Integer
import Arith.RoundEven

/-!
# arith, the float forms

Each `_f32` function of `arith.c` widens its float to a double, calls the function on doubles, and narrows the result
back to a float. This file shows each step exact where the theorems of the double give a value that a float holds.

- `value32`, `parts32`. The value of float bits is a significand below `2 ^ 24` at a power from -149 to 104.
- `widen_value`. The widening of finite float bits gives finite double bits of the same value.
- `zero_of_value`. Double bits of the value 0 are a zero.
- `narrow_exact`. The narrowing of finite double bits whose value a float holds gives float bits of that value.
- `int_holds`, `floor_holds`. An integer from `-2 ^ 23` to `2 ^ 23`, and the floor of a value that a float holds, are
  values that a float holds.
- `floorF32_value`, `ceilF32_value`. `arith_floor_f32` and `arith_ceil_f32` give the floor and the ceiling.
- `round_holds`, `roundF32_value`. The nearest whole value of a value that a float holds is one too, and
  `arith_round_f32` gives it, with a tie away from 0.
- `absF32_value`. `arith_abs_f32` gives the magnitude.
- `lt32_finite`, `minF32_value`, `maxF32_value`, `minF32_finite`, `maxF32_finite`, `clampF32_between`. The least, the
  greatest and the clamp of floats, in the shape of `MinMax.lean`.
- `floorWholeF32_value`, `ceilWholeF32_value`, `roundWholeF32_value`. The whole values of a float as integers of 64
  bits, in the range of `long long`.
-/

namespace Arith.F32

open Arith Arith.Exact Arith.Whole Arith.Functions

/-- The value of float bits is its sign, its significand and its power. -/
theorem value32 (x : Nat) :
    binary32.value x = signOf (binary32.sign x) * ((binary32.significand x : Nat) : Rat) *
      pow2 (binary32.scale x) := rfl

/-- The significand of finite float bits lies below `2 ^ 24`, at a power from -149 to 104. The significand is 0
only on a zero. -/
theorem parts32 (x : Nat) (fin : binary32.finite x = true) :
    binary32.significand x < 2 ^ 24 ∧ -149 ≤ binary32.scale x ∧ binary32.scale x ≤ 104 ∧
      (binary32.significand x = 0 ↔ binary32.isZero x = true) := by
  have hf : binary32.field x < 256 := by
    unfold Format.field
    rw [Exact32.fractionBits, Exact32.exponentBits]
    exact Nat.mod_lt _ (by decide)
  have hr : binary32.fraction x < 2 ^ 23 := by
    unfold Format.fraction
    rw [Exact32.fractionBits]
    exact Nat.mod_lt _ (by decide)
  have hne : binary32.field x ≠ 255 := by
    unfold Format.finite at fin
    rw [Exact32.fieldMax] at fin
    simpa using fin
  unfold Format.isZero
  unfold Format.significand Format.scale
  rw [Exact32.fractionBits, Exact32.minScale]
  by_cases z : binary32.field x = 0
  · simp only [z, ↓reduceIte]
    refine ⟨by omega, by omega, by omega, ?_⟩
    simp
  · simp only [z, ↓reduceIte]
    refine ⟨by omega, by omega, by omega, ?_⟩
    simp

/-- Finite bits of a format are neither a NaN nor an infinity. -/
theorem not_special (g : Format) (x : Nat) (fin : g.finite x = true) : g.isNaN x = false ∧ g.isInf x = false := by
  have hne : g.field x ≠ g.fieldMax := by
    unfold Format.finite at fin
    simpa using fin
  unfold Format.isNaN Format.isInf
  simp [hne]

/-- The zero of a sign is the bits that `encode` gives for the significand 0. -/
theorem zero_encode (g : Format) (s : Bool) (low : ¬ g.maxScale < g.minScale) :
    g.zero s = g.encode s 0 g.minScale := by
  unfold Format.encode Format.zero
  rw [ite_eq_right low, ite_eq_left (Nat.two_pow_pos _)]
  rfl

/-- The widening of finite float bits gives finite double bits of the same value, below `2 ^ 64`. -/
theorem widen_value (x : Nat) (fin : binary32.finite x = true) :
    binary64.finite (widen x) = true ∧ binary64.value (widen x) = binary32.value x ∧ widen x < 2 ^ 64 := by
  obtain ⟨nan, inf⟩ := not_special binary32 x fin
  obtain ⟨hm, hlow, hhigh, hz⟩ := parts32 x fin
  unfold Functions.widen Format.convert
  simp only [nan, inf, Bool.false_eq_true, ↓reduceIte]
  by_cases z : binary32.isZero x = true
  · simp only [z, ↓reduceIte]
    rw [zero_encode binary64 _ (by rw [Exact.maxScale, Exact.minScale]; decide), Exact.minScale]
    obtain ⟨efin, -, eval, ebound⟩ := encode_value (binary32.sign x) 0 (-1074) (by decide) (by decide) (by decide)
      (Or.inr rfl)
    refine ⟨efin, ?_, ebound⟩
    rw [eval, value32, hz.mpr z]
    simp
  · simp only [z, Bool.false_eq_true, ↓reduceIte]
    have pos : 0 < binary32.significand x := by
      rcases Nat.eq_zero_or_pos (binary32.significand x) with h | h
      · exact absurd (hz.mp h) z
      · exact h
    have L : (binary32.significand x).log2 < 24 := (Nat.log2_lt (by omega)).mpr hm
    rw [value32]
    obtain ⟨rfin, -, rval, rbound⟩ := round_exact (binary32.sign x) (binary32.significand x) (binary32.scale x) pos
      (by omega) (by omega) (by omega)
    exact ⟨rfin, rval, rbound⟩

/-- Double bits of the value 0 are a zero. -/
theorem zero_of_value (y : Nat) (h : binary64.value y = 0) : binary64.isZero y = true := by
  unfold Format.value at h
  have sign_ne : (if binary64.sign y then (-1 : Rat) else 1) ≠ 0 := by split <;> decide
  have sig0 : ((binary64.significand y : Nat) : Rat) = 0 := by
    rcases Rat.mul_eq_zero.mp h with h1 | h1
    · rcases Rat.mul_eq_zero.mp h1 with h2 | h2
      · exact absurd h2 sign_ne
      · exact h2
    · exact absurd h1 (Rat.ne_of_gt (pow2_pos _))
  have sig_zero : binary64.significand y = 0 := by exact_mod_cast sig0
  unfold Format.significand at sig_zero
  unfold Format.isZero
  by_cases z : binary64.field y = 0
  · simp only [z, ↓reduceIte] at sig_zero
    simp [z, sig_zero]
  · simp only [z, ↓reduceIte] at sig_zero
    have : 0 < 2 ^ binary64.fractionBits := Nat.two_pow_pos _
    omega

/-- Here the value of finite double bits is a significand `m` below `2 ^ 24` at a power `e` from -149. Its top bit
lies at most at the power 127. The narrowing of these bits gives finite float bits of that value, below `2 ^ 32`. -/
theorem narrow_exact (y : Nat) (fin : binary64.finite y = true) (s : Bool) (m : Nat) (e : Int)
    (hv : binary64.value y = signOf s * (m : Rat) * pow2 e) (hm : m < 2 ^ 24) (he : -149 ≤ e)
    (top : (m.log2 : Int) + e ≤ 127) :
    binary32.finite (narrow y) = true ∧ binary32.value (narrow y) = binary64.value y ∧ narrow y < 2 ^ 32 := by
  obtain ⟨nan, inf⟩ := not_special binary64 y fin
  unfold Functions.narrow Format.convert
  simp only [nan, inf, Bool.false_eq_true, ↓reduceIte]
  by_cases z : binary64.isZero y = true
  · simp only [z, ↓reduceIte]
    rw [zero_encode binary32 _ (by rw [Exact32.maxScale, Exact32.minScale]; decide), Exact32.minScale]
    obtain ⟨efin, -, eval, ebound⟩ := Exact32.encode_value (binary64.sign y) 0 (-149) (by decide) (by decide)
      (by decide) (Or.inr rfl)
    refine ⟨efin, ?_, ebound⟩
    rw [eval]
    unfold Format.isZero at z
    simp only [decide_eq_true_eq] at z
    rw [value_subnormal y z.1, z.2]
    simp
  · simp only [z, Bool.false_eq_true, ↓reduceIte]
    have pos : 0 < m := by
      rcases Nat.eq_zero_or_pos m with h | h
      · rw [h] at hv
        have hv0 : binary64.value y = 0 := by rw [hv]; simp
        exact absurd (zero_of_value y hv0) z
      · exact h
    rw [hv]
    obtain ⟨rfin, -, rval, rbound⟩ := Exact32.round_exact s m e pos hm he top
    exact ⟨rfin, rval, rbound⟩

/-- An integer from `-2 ^ 23` to `2 ^ 23` is a significand below `2 ^ 24` at the power 0, with its sign. -/
theorem int_holds (F : Int) (low : -(2 ^ 23) ≤ F) (high : F ≤ 2 ^ 23) :
    (F : Rat) = signOf (decide (F < 0)) * (F.natAbs : Rat) * pow2 0 ∧ F.natAbs < 2 ^ 24 ∧ -149 ≤ (0 : Int) ∧
      ((F.natAbs.log2 : Nat) : Int) + 0 ≤ 127 := by
  have nb : F.natAbs ≤ 2 ^ 23 := by omega
  have L : F.natAbs.log2 ≤ 23 := by
    rcases Nat.eq_zero_or_pos F.natAbs with h | h
    · rw [h]
      decide
    · have := (Nat.log2_lt (by omega)).mpr (show F.natAbs < 2 ^ 24 by omega)
      omega
  refine ⟨?_, by omega, by decide, by omega⟩
  rw [pow2_zero, Rat.mul_one]
  by_cases neg : F < 0
  · have hF : F = -((F.natAbs : Nat) : Int) := by omega
    simp only [neg, decide_true, signOf, ↓reduceIte]
    conv => lhs; rw [hF]
    rw [Rat.intCast_neg, Rat.intCast_natCast]
    grind
  · have hF : F = ((F.natAbs : Nat) : Int) := by omega
    simp only [neg, decide_false, signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul]
    conv => lhs; rw [hF]
    rw [Rat.intCast_natCast]

/-- The floor of a value that a float holds is a value that a float holds. Where the power is at least 0, the value
is whole and is its own floor. Where the power lies below 0, the value lies between `-2 ^ 23` and `2 ^ 23`, and so
does its floor. -/
theorem floor_holds (s : Bool) (m : Nat) (e : Int) (hm : m < 2 ^ 24) (he : -149 ≤ e)
    (top : (m.log2 : Int) + e ≤ 127) :
    ∃ (s' : Bool) (m' : Nat) (e' : Int),
      (((signOf s * (m : Rat) * pow2 e).floor : Int) : Rat) = signOf s' * (m' : Rat) * pow2 e' ∧
      m' < 2 ^ 24 ∧ -149 ≤ e' ∧ (m'.log2 : Int) + e' ≤ 127 := by
  by_cases big : 0 ≤ e
  · obtain ⟨n, hn⟩ : ∃ n : Nat, (n : Int) = e := ⟨e.toNat, by omega⟩
    have whole : signOf s * (m : Rat) * pow2 e =
        ((if s then -((m * 2 ^ n : Nat) : Int) else ((m * 2 ^ n : Nat) : Int) : Int) : Rat) := by
      rw [← hn, pow2_natCast]
      cases s
      · simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul, Rat.intCast_natCast, Rat.natCast_mul]
      · simp only [signOf, ↓reduceIte, Rat.intCast_neg, Rat.intCast_natCast, Rat.natCast_mul]
        grind
    refine ⟨s, m, e, ?_, hm, he, top⟩
    rw [whole, Rat.floor_intCast]
  · have m_lt : (m : Rat) < ((2 ^ 24 : Nat) : Rat) := Rat.natCast_lt_natCast.mpr hm
    have small : (m : Rat) * pow2 e < pow2 23 := by
      have step : (m : Rat) * pow2 e ≤ (m : Rat) * pow2 (-1) :=
        Rat.mul_le_mul_of_nonneg_left (pow2_le_pow2 (by omega)) (Rat.natCast_nonneg)
      have top_lt : (m : Rat) * pow2 (-1) < pow2 24 * pow2 (-1) := by
        rw [show (24 : Int) = ((24 : Nat) : Int) from rfl, pow2_natCast]
        exact Rat.mul_lt_mul_of_pos_right m_lt (pow2_pos _)
      have join : pow2 24 * pow2 (-1) = pow2 23 := by rw [← pow2_add]; rfl
      rw [join] at top_lt
      exact rat_lt_of_le_of_lt step top_lt
    have nonneg : 0 ≤ (m : Rat) * pow2 e := Rat.mul_nonneg Rat.natCast_nonneg (Rat.le_of_lt (pow2_pos e))
    obtain ⟨lo, hi⟩ := signed_bound s ((m : Rat) * pow2 e) (pow2 23) nonneg small
    rw [← Rat.mul_assoc] at lo hi
    generalize signOf s * (m : Rat) * pow2 e = q at lo hi ⊢
    have p23 : pow2 23 = (((2 ^ 23 : Nat) : Int) : Rat) := by
      rw [show (23 : Int) = ((23 : Nat) : Int) from rfl, pow2_natCast, Rat.intCast_natCast]
    rw [p23] at lo hi
    have f_le := Rat.floor_le q
    have f_gt := Rat.lt_floor_add_one q
    have high : q.floor < ((2 ^ 23 : Nat) : Int) :=
      Rat.intCast_lt_intCast.mp (rat_lt_of_le_of_lt f_le hi)
    have low : -(((2 ^ 23 : Nat) : Int)) < q.floor + 1 := by
      have := rat_lt_of_lt_of_le lo (Rat.le_of_lt f_gt)
      rw [← Rat.intCast_neg, Rat.intCast_lt_intCast] at this
      exact this
    obtain ⟨hv, hm', he', top'⟩ := int_holds q.floor (by omega) (by omega)
    exact ⟨_, _, _, hv, hm', he', top'⟩

/-- `arith_floor_f32` of finite float bits gives finite float bits that hold the floor of the value. -/
theorem floorF32_value (x : Nat) (fin : binary32.finite x = true) :
    binary32.finite (floorF32 x) = true ∧
      binary32.value (floorF32 x) = (((binary32.value x).floor : Int) : Rat) ∧ floorF32 x < 2 ^ 32 := by
  obtain ⟨wfin, wval, wbound⟩ := widen_value x fin
  obtain ⟨ffin, fval⟩ := Floor.floor_value (widen x) wbound wfin
  rw [wval] at fval
  obtain ⟨hm, hlow, hhigh, -⟩ := parts32 x fin
  have L : (binary32.significand x).log2 < 24 := by
    rcases Nat.eq_zero_or_pos (binary32.significand x) with h | h
    · rw [h]
      decide
    · exact (Nat.log2_lt (by omega)).mpr hm
  obtain ⟨s', m', e', hv, hm', he', top'⟩ := floor_holds (binary32.sign x) (binary32.significand x)
    (binary32.scale x) hm hlow (by omega)
  rw [← value32] at hv
  obtain ⟨nfin, nval, nbound⟩ := narrow_exact (floor (widen x)) ffin s' m' e' (by rw [fval, hv]) hm' he' top'
  unfold Functions.floorF32
  exact ⟨nfin, by rw [nval, fval], nbound⟩

/-- `arith_ceil_f32` of finite float bits gives finite float bits that hold the ceiling of the value. -/
theorem ceilF32_value (x : Nat) (fin : binary32.finite x = true) :
    binary32.finite (ceilF32 x) = true ∧
      binary32.value (ceilF32 x) = ((-((-binary32.value x).floor) : Int) : Rat) ∧ ceilF32 x < 2 ^ 32 := by
  obtain ⟨wfin, wval, wbound⟩ := widen_value x fin
  obtain ⟨cfin, cval⟩ := Floor.ceil_value (widen x) wbound wfin
  rw [wval] at cval
  obtain ⟨hm, hlow, hhigh, -⟩ := parts32 x fin
  have L : (binary32.significand x).log2 < 24 := by
    rcases Nat.eq_zero_or_pos (binary32.significand x) with h | h
    · rw [h]
      decide
    · exact (Nat.log2_lt (by omega)).mpr hm
  have neg_value : -binary32.value x =
      signOf (!binary32.sign x) * ((binary32.significand x : Nat) : Rat) * pow2 (binary32.scale x) := by
    rw [value32]
    cases binary32.sign x <;> simp only [signOf, Bool.not_false, Bool.not_true, Bool.false_eq_true, ↓reduceIte] <;>
      grind
  obtain ⟨s', m', e', hv, hm', he', top'⟩ := floor_holds (!binary32.sign x) (binary32.significand x)
    (binary32.scale x) hm hlow (by omega)
  rw [← neg_value] at hv
  have neg_hv : ((-((-binary32.value x).floor) : Int) : Rat) = signOf (!s') * (m' : Rat) * pow2 e' := by
    rw [Rat.intCast_neg, hv]
    cases s' <;> simp only [signOf, Bool.not_false, Bool.not_true, Bool.false_eq_true, ↓reduceIte] <;> grind
  obtain ⟨nfin, nval, nbound⟩ := narrow_exact (ceil (widen x)) cfin (!s') m' e' (by rw [cval, neg_hv]) hm' he'
    top'
  unfold Functions.ceilF32
  exact ⟨nfin, by rw [nval, cval], nbound⟩

/-- The nearest whole value of a value that a float holds, with a tie away from 0, is a value that a float holds.
Where the power is at least 0, the value is whole and is its own nearest whole value. Where the power lies below 0,
the nearest whole value lies from `-2 ^ 23` to `2 ^ 23`. -/
theorem round_holds (s : Bool) (m : Nat) (e : Int) (hm : m < 2 ^ 24) (he : -149 ≤ e)
    (top : (m.log2 : Int) + e ≤ 127) (T : Int)
    (hT : T = if signOf s * (m : Rat) * pow2 e < 0 then -((-(signOf s * (m : Rat) * pow2 e)).floor)
      else (signOf s * (m : Rat) * pow2 e).floor) :
    ∃ (s' : Bool) (m' : Nat) (e' : Int),
      ((Round.nearest (signOf s * (m : Rat) * pow2 e) T : Int) : Rat) = signOf s' * (m' : Rat) * pow2 e' ∧
      m' < 2 ^ 24 ∧ -149 ≤ e' ∧ (m'.log2 : Int) + e' ≤ 127 := by
  have below : (-1 / 2 : Rat) < 0 := (Rat.div_lt_iff (by decide)).mpr (by rw [Rat.zero_mul]; decide)
  by_cases big : 0 ≤ e
  · obtain ⟨n, hn⟩ : ∃ n : Nat, (n : Int) = e := ⟨e.toNat, by omega⟩
    obtain ⟨z, hz⟩ : ∃ z : Int, signOf s * (m : Rat) * pow2 e = (z : Rat) := by
      refine ⟨if s then -((m * 2 ^ n : Nat) : Int) else ((m * 2 ^ n : Nat) : Int), ?_⟩
      rw [← hn, pow2_natCast]
      cases s
      · simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul, Rat.intCast_natCast, Rat.natCast_mul]
      · simp only [signOf, ↓reduceIte, Rat.intCast_neg, Rat.intCast_natCast, Rat.natCast_mul]
        grind
    have Tz : T = z := by
      rw [hT, hz]
      split
      · rw [← Rat.intCast_neg, Rat.floor_intCast, Int.neg_neg]
      · rw [Rat.floor_intCast]
    have nz : Round.nearest (signOf s * (m : Rat) * pow2 e) T = z := by
      unfold Round.nearest
      rw [hz, Tz, Rat.sub_self, ite_eq_right (Rat.not_le.mpr RoundEven.half_pos), ite_eq_right (Rat.not_le.mpr below)]
    refine ⟨s, m, e, ?_, hm, he, top⟩
    rw [nz, ← hz]
  · have m_lt : (m : Rat) < ((2 ^ 24 : Nat) : Rat) := Rat.natCast_lt_natCast.mpr hm
    have small : (m : Rat) * pow2 e < pow2 23 := by
      have step : (m : Rat) * pow2 e ≤ (m : Rat) * pow2 (-1) :=
        Rat.mul_le_mul_of_nonneg_left (pow2_le_pow2 (by omega)) (Rat.natCast_nonneg)
      have top_lt : (m : Rat) * pow2 (-1) < pow2 24 * pow2 (-1) := by
        rw [show (24 : Int) = ((24 : Nat) : Int) from rfl, pow2_natCast]
        exact Rat.mul_lt_mul_of_pos_right m_lt (pow2_pos _)
      have join : pow2 24 * pow2 (-1) = pow2 23 := by rw [← pow2_add]; rfl
      rw [join] at top_lt
      exact rat_lt_of_le_of_lt step top_lt
    have nonneg : 0 ≤ (m : Rat) * pow2 e := Rat.mul_nonneg Rat.natCast_nonneg (Rat.le_of_lt (pow2_pos e))
    obtain ⟨lo, hi⟩ := signed_bound s ((m : Rat) * pow2 e) (pow2 23) nonneg small
    rw [← Rat.mul_assoc] at lo hi
    have near := (Round.round_nearest (signOf s * (m : Rat) * pow2 e) T hT).1
    generalize signOf s * (m : Rat) * pow2 e = q at lo hi near ⊢
    generalize Round.nearest q T = N at near ⊢
    have p23 : pow2 23 = (((2 ^ 23 : Nat) : Int) : Rat) := by
      rw [show (23 : Int) = ((23 : Nat) : Int) from rfl, pow2_natCast, Rat.intCast_natCast]
    rw [p23] at lo hi
    obtain ⟨n1, n2⟩ := near
    have two : (1 / 2 : Rat) + 1 / 2 = 1 := by grind
    have pos := RoundEven.half_pos
    generalize (1 / 2 : Rat) = h at two pos n1 n2
    have up : (N : Rat) < (((2 ^ 23 : Nat) : Int) : Rat) + 1 := by grind
    have dn : -((((2 ^ 23 : Nat) : Int)) : Rat) < (N : Rat) + 1 := by grind
    rw [← Rat.intCast_one, ← Rat.intCast_add, Rat.intCast_lt_intCast] at up
    rw [← Rat.intCast_neg, ← Rat.intCast_one, ← Rat.intCast_add, Rat.intCast_lt_intCast] at dn
    obtain ⟨hv, hm', he', top'⟩ := int_holds N (by omega) (by omega)
    exact ⟨_, _, _, hv, hm', he', top'⟩

/-- `arith_round_f32` of finite float bits gives finite float bits that hold the nearest whole value, with a tie away
from 0. -/
theorem roundF32_value (x : Nat) (fin : binary32.finite x = true) :
    binary32.finite (roundF32 x) = true ∧
      binary32.value (roundF32 x) = ((Round.nearest (binary32.value x) (binary64.truncate (widen x)) : Int) : Rat) ∧
      roundF32 x < 2 ^ 32 := by
  obtain ⟨wfin, wval, wbound⟩ := widen_value x fin
  obtain ⟨rfin, rval⟩ := Round.round_value (widen x) wbound wfin
  rw [wval] at rval
  have hT : binary64.truncate (widen x) = if binary32.value x < 0 then -((-binary32.value x).floor)
      else (binary32.value x).floor := by
    unfold Format.truncate
    simp only [wval]
  obtain ⟨hm, hlow, hhigh, -⟩ := parts32 x fin
  have L : (binary32.significand x).log2 < 24 := by
    rcases Nat.eq_zero_or_pos (binary32.significand x) with h | h
    · rw [h]
      decide
    · exact (Nat.log2_lt (by omega)).mpr hm
  rw [value32] at hT
  obtain ⟨s', m', e', hv, hm', he', top'⟩ := round_holds (binary32.sign x) (binary32.significand x)
    (binary32.scale x) hm hlow (by omega) (binary64.truncate (widen x)) hT
  rw [← value32] at hv
  obtain ⟨nfin, nval, nbound⟩ := narrow_exact (round (widen x)) rfin s' m' e' (by rw [rval, hv]) hm' he' top'
  unfold Functions.roundF32
  exact ⟨nfin, by rw [nval, rval], nbound⟩

/-- `arith_abs_f32` of finite float bits gives finite float bits that hold the magnitude of the value. -/
theorem absF32_value (x : Nat) (fin : binary32.finite x = true) :
    binary32.finite (absF32 x) = true ∧
      binary32.value (absF32 x) = (if binary32.value x < 0 then -binary32.value x else binary32.value x) ∧
      absF32 x < 2 ^ 32 := by
  obtain ⟨wfin, wval, wbound⟩ := widen_value x fin
  obtain ⟨afin, -, aval⟩ := RoundEven.abs_value (widen x) wbound wfin
  rw [wval] at aval
  obtain ⟨hm, hlow, hhigh, -⟩ := parts32 x fin
  have L : (binary32.significand x).log2 < 24 := by
    rcases Nat.eq_zero_or_pos (binary32.significand x) with h | h
    · rw [h]
      decide
    · exact (Nat.log2_lt (by omega)).mpr hm
  have nonneg : 0 ≤ ((binary32.significand x : Nat) : Rat) * pow2 (binary32.scale x) :=
    Rat.mul_nonneg Rat.natCast_nonneg (Rat.le_of_lt (pow2_pos _))
  have magnitude : (if binary32.value x < 0 then -binary32.value x else binary32.value x) =
      signOf false * ((binary32.significand x : Nat) : Rat) * pow2 (binary32.scale x) := by
    rw [value32, Rat.mul_assoc, Rat.mul_assoc]
    generalize ((binary32.significand x : Nat) : Rat) * pow2 (binary32.scale x) = M at nonneg ⊢
    cases binary32.sign x <;> simp only [signOf, Bool.false_eq_true, ↓reduceIte] <;> split <;> grind
  obtain ⟨nfin, nval, nbound⟩ := narrow_exact (Functions.abs (widen x)) afin false (binary32.significand x)
    (binary32.scale x) (by rw [aval, magnitude]) hm hlow (by omega)
  unfold Functions.absF32
  exact ⟨nfin, by rw [nval, aval], nbound⟩

/-- On finite float bits, `lt` of `binary32` compares the two values. -/
theorem lt32_finite (x y : Nat) (hx : binary32.finite x = true) (hy : binary32.finite y = true) :
    binary32.lt x y = decide (binary32.value x < binary32.value y) := by
  obtain ⟨xn, xi⟩ := not_special binary32 x hx
  obtain ⟨yn, yi⟩ := not_special binary32 y hy
  unfold Format.lt
  simp only [xn, yn, xi, yi, Bool.false_eq_true, or_self, ↓reduceIte]

/-- `arith_min_f32` and `arith_max_f32` of finite float bits give the least and the greatest of the two values. -/
theorem minF32_value (a b : Nat) (ha : binary32.finite a = true) (hb : binary32.finite b = true) :
    binary32.value (minF32 a b) = if binary32.value b < binary32.value a then binary32.value b
      else binary32.value a := by
  unfold minF32
  rw [lt32_finite b a hb ha]
  by_cases h : binary32.value b < binary32.value a <;> simp [h]

theorem maxF32_value (a b : Nat) (ha : binary32.finite a = true) (hb : binary32.finite b = true) :
    binary32.value (maxF32 a b) = if binary32.value a < binary32.value b then binary32.value b
      else binary32.value a := by
  unfold maxF32 Format.gt
  rw [lt32_finite a b ha hb]
  by_cases h : binary32.value a < binary32.value b <;> simp [h]

/-- `arith_min_f32` and `arith_max_f32` of finite float bits give finite float bits: one of the two they take. -/
theorem minF32_finite (a b : Nat) (ha : binary32.finite a = true) (hb : binary32.finite b = true) :
    binary32.finite (minF32 a b) = true := by
  unfold minF32
  split <;> assumption

theorem maxF32_finite (a b : Nat) (ha : binary32.finite a = true) (hb : binary32.finite b = true) :
    binary32.finite (maxF32 a b) = true := by
  unfold maxF32
  split <;> assumption

/-- On finite float values with `least` at most `most`, `arith_clamp_f32` lies from `least` to `most`. Where the value
lies there already, the clamp is the value. -/
theorem clampF32_between (v least most : Nat) (hv : binary32.finite v = true) (hl : binary32.finite least = true)
    (hm : binary32.finite most = true) (order : binary32.value least ≤ binary32.value most) :
    binary32.value least ≤ binary32.value (clampF32 v least most) ∧
      binary32.value (clampF32 v least most) ≤ binary32.value most ∧
      (binary32.value least ≤ binary32.value v → binary32.value v ≤ binary32.value most →
        binary32.value (clampF32 v least most) = binary32.value v) := by
  unfold clampF32
  have inner := maxF32_value v least hv hl
  have outer := minF32_value (maxF32 v least) most (maxF32_finite v least hv hl) hm
  rw [outer, inner]
  by_cases h1 : binary32.value v < binary32.value least <;>
    by_cases h2 : binary32.value most < binary32.value least <;>
    by_cases h3 : binary32.value most < binary32.value v <;> simp only [h1, h2, h3, ↓reduceIte] <;> grind

/-- `arith_floor_whole_f32` and `arith_ceil_whole_f32` of finite float bits give the floor and the ceiling of the
value, where each lies in the range of `long long`. -/
theorem floorWholeF32_value (x : Nat) (fin : binary32.finite x = true)
    (low : -(2 ^ 63) ≤ (binary32.value x).floor) (high : (binary32.value x).floor < 2 ^ 63) :
    floorWholeF32 x = (binary32.value x).floor := by
  obtain ⟨wfin, wval, wbound⟩ := widen_value x fin
  unfold Functions.floorWholeF32
  rw [← wval] at low high ⊢
  exact Integer.floorWhole_value (widen x) wbound wfin low high

theorem ceilWholeF32_value (x : Nat) (fin : binary32.finite x = true)
    (low : -(2 ^ 63) ≤ -((-binary32.value x).floor)) (high : -((-binary32.value x).floor) < 2 ^ 63) :
    ceilWholeF32 x = -((-binary32.value x).floor) := by
  obtain ⟨wfin, wval, wbound⟩ := widen_value x fin
  unfold Functions.ceilWholeF32
  rw [← wval] at low high ⊢
  exact Integer.ceilWhole_value (widen x) wbound wfin low high

/-- `arith_round_whole_f32` of finite float bits gives the nearest whole value, with a tie away from 0, where it lies
in the range of `long long`. -/
theorem roundWholeF32_value (x : Nat) (fin : binary32.finite x = true)
    (low : -(2 ^ 63) ≤ Round.nearest (binary32.value x) (binary64.truncate (widen x)))
    (high : Round.nearest (binary32.value x) (binary64.truncate (widen x)) < 2 ^ 63) :
    roundWholeF32 x = Round.nearest (binary32.value x) (binary64.truncate (widen x)) := by
  obtain ⟨wfin, wval, wbound⟩ := widen_value x fin
  unfold Functions.roundWholeF32
  rw [← wval] at low high ⊢
  exact Integer.roundWhole_value (widen x) wbound wfin low high

end Arith.F32
