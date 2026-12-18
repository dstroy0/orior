import Arith.Round

/-!
# arith, the round of a double to the nearest whole value with a tie to even

`arith_round_even` takes the whole part toward 0 and the distance of the value from it. Below 1/2, the whole part
stays. Above 1/2, the whole part steps by 1 away from 0. At 1/2, half of the whole part tells whether the whole part
is even: an even whole part stays, and an odd one steps away from 0. The theorems here show each step exact. The
value that `roundEven` gives is the nearest whole value, and a tie goes to the even one.

- `sign_of_pos`, `sign_of_neg`. A value above 0 has a clear sign bit, and a value below 0 has a set sign bit.
- `abs_value`. `abs` of finite bits gives finite bits of the magnitude of the value.
- `copysign_one`. 1 with the sign of `x` is 1 or the bits of -1.
- `mul_value`. A product of finite values that a double holds is that product, 0 included.
- `whole_bound`. The whole part of bits below `2 ^ 64` is below `2 ^ 64`.
- `truncate_near`. A whole part that differs from its value lies at most `2 ^ 52` from 0.
- `away_value`. Where the value is not whole, the step of 1 away from 0 is exact.
- `truncate_half`. Half of an integer is whole exactly where the integer is even.
- `nearestEven`. The whole value that `roundEven` gives, from the value and its whole part toward 0.
- `roundEven_value`. `roundEven` of finite bits gives finite bits that hold `nearestEven`.
- `roundEven_nearest`. `nearestEven` is at most 1/2 from the value, each other integer is at least 1/2 from it, and a
  tie goes to an even integer.
-/

namespace Arith.RoundEven

open Arith Arith.Exact Arith.Bits Arith.Whole Arith.Floor Arith.Round Arith.Functions

/-- The value of bits is the sign as a factor, times the significand at its power. -/
theorem value_signed (y : Nat) : binary64.value y =
    signOf (binary64.sign y) * ((binary64.significand y : Rat) * pow2 (binary64.scale y)) := by
  rw [← Rat.mul_assoc]
  rfl

theorem magnitude_nonneg (y : Nat) : 0 ≤ (binary64.significand y : Rat) * pow2 (binary64.scale y) :=
  Rat.mul_nonneg Rat.natCast_nonneg (Rat.le_of_lt (pow2_pos _))

/-- A value above 0 has a clear sign bit. -/
theorem sign_of_pos (y : Nat) (h : 0 < binary64.value y) : binary64.sign y = false := by
  have nn := magnitude_nonneg y
  rw [value_signed] at h
  cases hs : binary64.sign y
  · rfl
  · rw [hs] at h
    simp only [signOf, ↓reduceIte] at h
    grind

/-- A value below 0 has a set sign bit. -/
theorem sign_of_neg (y : Nat) (h : binary64.value y < 0) : binary64.sign y = true := by
  have nn := magnitude_nonneg y
  rw [value_signed] at h
  cases hs : binary64.sign y
  · rw [hs] at h
    simp only [signOf, Bool.false_eq_true, ↓reduceIte] at h
    grind
  · rfl

/-- `abs` of finite bits below `2 ^ 64` gives finite bits below `2 ^ 64` that hold the magnitude of the value. -/
theorem abs_value (y : Nat) (hy : y < 2 ^ 64) (hfin : binary64.finite y = true) :
    binary64.finite (Functions.abs y) = true ∧ Functions.abs y < 2 ^ 64 ∧
      binary64.value (Functions.abs y) = if binary64.value y < 0 then -binary64.value y else binary64.value y := by
  have f_ne : binary64.field y ≠ 2047 := by
    unfold Format.finite at hfin
    rw [fieldMax] at hfin
    simpa using hfin
  obtain ⟨hdec, hf, hr⟩ := decompose y hy
  generalize hs : binary64.sign y = s at hdec
  generalize hF : binary64.field y = f at hdec hf f_ne
  generalize hR : binary64.fraction y = r at hdec hr
  subst hdec
  obtain ⟨sign_y, field_y, fraction_y⟩ := fields s f r hf hr
  have clear : Functions.abs (signPart s + f * 2 ^ 52 + r) = signPart false + f * 2 ^ 52 + r := by
    rw [abs_mod]
    cases s <;> simp [signPart] <;> omega
  rw [clear]
  obtain ⟨sign_a, field_a, fraction_a⟩ := fields false f r hf hr
  refine ⟨finite_of_field _ (by rw [field_a]; omega), by simp [signPart]; omega, ?_⟩
  have sig_eq : binary64.significand (signPart false + f * 2 ^ 52 + r) =
      binary64.significand (signPart s + f * 2 ^ 52 + r) := by
    unfold Format.significand
    rw [field_a, fraction_a, field_y, fraction_y]
  have sc_eq : binary64.scale (signPart false + f * 2 ^ 52 + r) = binary64.scale (signPart s + f * 2 ^ 52 + r) := by
    unfold Format.scale
    rw [field_a, field_y]
  have hM := magnitude_nonneg (signPart s + f * 2 ^ 52 + r)
  rw [value_signed, value_signed (signPart s + f * 2 ^ 52 + r), sig_eq, sc_eq, sign_a, sign_y]
  generalize (binary64.significand (signPart s + f * 2 ^ 52 + r) : Rat) *
    pow2 (binary64.scale (signPart s + f * 2 ^ 52 + r)) = M at hM ⊢
  by_cases hlt : signOf s * M < 0
  · rw [ite_eq_left hlt]
    cases s <;> simp only [signOf, Bool.false_eq_true, ↓reduceIte] at hlt ⊢ <;> grind
  · rw [ite_eq_right hlt]
    cases s <;> simp only [signOf, Bool.false_eq_true, ↓reduceIte] at hlt ⊢ <;> grind

/-- 1 with the sign of `x` is the bits of 1 where the sign bit of `x` is 0, and the bits of -1 where that bit is 1. -/
theorem copysign_one (x : Nat) : copysign one x = if binary64.sign x then binary64.neg one else one := by
  obtain ⟨-, osign, -, obound⟩ := one_facts
  have hlt : one < 2 ^ 63 := by
    obtain ⟨hdec, hf, hr⟩ := decompose one obound
    rw [osign] at hdec
    unfold signPart at hdec
    simp only [Bool.false_eq_true, ↓reduceIte, Nat.zero_add] at hdec
    omega
  have low : one &&& notSign = one := (abs_mod one).trans (Nat.mod_eq_of_lt hlt)
  unfold Functions.copysign Format.neg
  rw [sign_mask, low, osign, signPlace]
  cases binary64.sign x
  · simp only [signPart, Bool.false_eq_true, ↓reduceIte, Nat.or_zero]
  · simp only [signPart, ↓reduceIte, Bool.false_eq_true]
    exact Nat.or_two_pow_eq_add_of_lt hlt

/-- The product of two finite values is the bits of that product, where a double holds the product. The product can
be 0. -/
theorem mul_value (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true)
    (negative : Bool) (m : Nat) (e : Int) (hm53 : m < 2 ^ 53) (he : -1074 ≤ e)
    (top : (m.log2 : Int) + e ≤ 1023)
    (hprod : binary64.value x * binary64.value y = signOf negative * (m : Rat) * pow2 e) :
    binary64.finite (binary64.mul x y) = true ∧
      binary64.value (binary64.mul x y) = binary64.value x * binary64.value y ∧ binary64.mul x y < 2 ^ 64 := by
  obtain ⟨xn, xi⟩ := not_special x hx
  obtain ⟨yn, yi⟩ := not_special y hy
  by_cases m0 : m = 0
  · subst m0
    have q0 : binary64.value x * binary64.value y = 0 := by rw [hprod]; simp
    obtain ⟨zfin, zval, zbound⟩ := zero_facts (binary64.sign x ^^ binary64.sign y)
    unfold Format.mul
    simp only [xn, yn, xi, yi, Bool.false_eq_true, or_self, false_and, and_false, ↓reduceIte, q0]
    exact ⟨zfin, zval, zbound⟩
  · have ne : signOf negative * (m : Rat) * pow2 e ≠ 0 := by
      have pos : 0 < (m : Rat) * pow2 e := Rat.mul_pos (Rat.natCast_lt_natCast.mpr (show 0 < m by omega)) (pow2_pos e)
      cases negative <;> simp only [signOf, Bool.false_eq_true, ↓reduceIte] <;> grind
    obtain ⟨rfin, -, rval, rbound⟩ := round_exact negative m e (by omega) hm53 he top
    unfold Format.mul
    simp only [xn, yn, xi, yi, Bool.false_eq_true, or_self, false_and, and_false, ↓reduceIte, hprod, ne]
    exact ⟨rfin, rval, rbound⟩

/-- The whole part of bits below `2 ^ 64` is below `2 ^ 64`. -/
theorem whole_bound (x : Nat) (hx : x < 2 ^ 64) : whole x < 2 ^ 64 := by
  have wle : whole x ≤ x := by
    unfold Functions.whole
    dsimp only
    split
    · exact Nat.le_refl x
    · split
      · exact Nat.and_le_left
      · exact Nat.and_le_left
  exact Nat.lt_of_le_of_lt wle hx

/-- A whole part toward 0 that differs from its finite value lies from `-2 ^ 52` to `2 ^ 52`. -/
theorem truncate_near (x : Nat) (hx : x < 2 ^ 64) (hfin : binary64.finite x = true)
    (ne : binary64.value x ≠ ((binary64.truncate x : Int) : Rat)) :
    -(2 ^ 52 : Int) ≤ binary64.truncate x ∧ binary64.truncate x ≤ 2 ^ 52 := by
  obtain ⟨-, -, wval, wcase⟩ := whole_value x hx hfin
  have facts := truncate_facts (binary64.value x) (binary64.truncate x) rfl
  have small : -pow2 52 < binary64.value x ∧ binary64.value x < pow2 52 := by
    rcases wcase with same | h
    · rw [wval] at same
      exact absurd same.symm ne
    · exact h
  have p52 : pow2 52 = (((2 ^ 52 : Nat) : Int) : Rat) := pow2_natCast 52
  rw [p52] at small
  generalize hP : ((2 ^ 52 : Nat) : Int) = P at small
  generalize binary64.value x = v at facts small
  generalize binary64.truncate x = T at facts small
  have high : (T : Rat) < ((P + 1 : Int) : Rat) := by
    rw [Rat.intCast_add, Rat.intCast_one]
    by_cases lt : v < T
    · obtain ⟨-, below⟩ := facts.1.1 lt
      grind
    · obtain ⟨le, -⟩ := facts.1.2 lt
      grind
  have low : ((-P - 1 : Int) : Rat) < (T : Rat) := by
    rw [Rat.intCast_sub, Rat.intCast_neg, Rat.intCast_one]
    by_cases lt : (T : Rat) < v
    · obtain ⟨-, above⟩ := facts.2.1 lt
      grind
    · obtain ⟨above, -⟩ := facts.2.2 lt
      grind
  rw [Rat.intCast_lt_intCast] at high low
  omega

/-- Where the finite value is not whole, `add` of the whole part and 1 with the sign of the value is exact. It steps
the whole part by 1 away from 0. -/
theorem away_value (x : Nat) (hx : x < 2 ^ 64) (hfin : binary64.finite x = true)
    (ne : binary64.value x ≠ ((binary64.truncate x : Int) : Rat)) :
    binary64.finite (add (whole x) (copysign one x)) = true ∧
      binary64.value (add (whole x) (copysign one x)) =
        (((if ((binary64.truncate x : Int) : Rat) < binary64.value x then binary64.truncate x + 1
          else binary64.truncate x - 1) : Int) : Rat) := by
  obtain ⟨wfin, -, wval, -⟩ := whole_value x hx hfin
  obtain ⟨cfin, cval⟩ := ceil_value x hx hfin
  obtain ⟨ffin, fval⟩ := floor_value x hx hfin
  have facts := truncate_facts (binary64.value x) (binary64.truncate x) rfl
  by_cases lt : ((binary64.truncate x : Int) : Rat) < binary64.value x
  · obtain ⟨vpos, high⟩ := facts.2.1 lt
    have up : add (whole x) (copysign one x) = ceil x := by
      rw [copysign_one, sign_of_pos x vpos]
      unfold Functions.ceil
      simp only [Bool.false_eq_true, ↓reduceIte, Functions.lt, lt_finite (whole x) x wfin hfin, wval, lt,
        decide_true]
    rw [up, ite_eq_left lt]
    refine ⟨cfin, ?_⟩
    rw [cval]
    generalize binary64.value x = v at lt high
    generalize binary64.truncate x = T at lt high
    have : (-v).floor = -(T + 1) := floor_eq
      (by simp only [Rat.intCast_neg, Rat.intCast_add, Rat.intCast_one]; grind)
      (by simp only [Rat.intCast_neg, Rat.intCast_add, Rat.intCast_one]; grind)
    rw [this, Int.neg_neg]
  · have vlt : binary64.value x < ((binary64.truncate x : Int) : Rat) := by
      exact Rat.lt_of_le_of_ne (Rat.not_lt.mp lt) ne
    obtain ⟨vneg, low⟩ := facts.1.1 vlt
    have down : add (whole x) (copysign one x) = floor x := by
      rw [copysign_one, sign_of_neg x vneg]
      unfold Functions.floor
      simp only [↓reduceIte, Functions.gt, Format.gt, lt_finite x (whole x) hfin wfin, wval, vlt, decide_true]
      rfl
    rw [down, ite_eq_right lt]
    refine ⟨ffin, ?_⟩
    rw [fval, floor_eq (z := binary64.truncate x - 1) (by rw [Rat.intCast_sub, Rat.intCast_one]; exact low)
      (by rw [Int.sub_add_cancel]; exact vlt)]

/-- Bits that hold half of an integer hold a whole value exactly where the integer is even. -/
theorem truncate_half (h : Nat) (T : Int) (hv : binary64.value h = (T : Rat) * (1 / 2)) :
    ((binary64.truncate h : Int) : Rat) = binary64.value h ↔ T % 2 = 0 := by
  constructor
  · intro same
    have twice : ((2 * binary64.truncate h : Int) : Rat) = (T : Rat) := by
      rw [Rat.intCast_mul, same, hv]
      have : ((2 : Int) : Rat) = 2 := rfl
      rw [this]
      grind
    rw [Rat.intCast_inj] at twice
    omega
  · intro even
    obtain ⟨k, hk⟩ : ∃ k : Int, T = 2 * k := ⟨T / 2, by omega⟩
    have hvk : binary64.value h = (k : Rat) := by
      rw [hv, hk, Rat.intCast_mul]
      have : ((2 : Int) : Rat) = 2 := rfl
      rw [this]
      grind
    unfold Format.truncate
    simp only [hvk]
    by_cases neg : (k : Rat) < 0
    · rw [ite_eq_left neg, ← Rat.intCast_neg, Rat.floor_intCast, Int.neg_neg]
    · rw [ite_eq_right neg, Rat.floor_intCast]

/-- The whole value that `arith_round_even` gives, from the value `v` and its whole part `T` toward 0. -/
def nearestEven (v : Rat) (T : Int) : Int :=
  if (if v - T < 0 then -(v - T) else v - T) < 1 / 2 then T
  else if 1 / 2 < (if v - T < 0 then -(v - T) else v - T) then (if (T : Rat) < v then T + 1 else T - 1)
  else if T % 2 = 0 then T else (if (T : Rat) < v then T + 1 else T - 1)

/-- 1/2 lies above 0. -/
theorem half_pos : (0 : Rat) < 1 / 2 := pow2_neg_one ▸ pow2_pos (-1)

/-- `arith_round_even` of finite bits gives finite bits that hold `nearestEven` of the value and its whole part. -/
theorem roundEven_value (x : Nat) (hx : x < 2 ^ 64) (hfin : binary64.finite x = true) :
    binary64.finite (roundEven x) = true ∧
      binary64.value (roundEven x) = ((nearestEven (binary64.value x) (binary64.truncate x) : Int) : Rat) := by
  obtain ⟨wfin, -, wval, -⟩ := whole_value x hx hfin
  obtain ⟨lfin, lval, lbound⟩ := fraction_exact x hx hfin
  obtain ⟨afin, -, aval⟩ := abs_value (sub x (whole x)) lbound lfin
  rw [lval] at aval
  obtain ⟨hfin', hval, -⟩ := half_facts
  unfold Functions.roundEven
  simp only [Functions.lt, Functions.gt, Format.gt, lt_finite (Functions.abs (sub x (whole x))) half afin hfin',
    lt_finite half (Functions.abs (sub x (whole x))) hfin' afin, aval, hval, decide_eq_true_eq]
  unfold nearestEven
  -- the distance of the value from its whole part, as `abs` gives it
  generalize hA : (if binary64.value x - ((binary64.truncate x : Int) : Rat) < 0
    then -(binary64.value x - ((binary64.truncate x : Int) : Rat))
    else binary64.value x - ((binary64.truncate x : Int) : Rat)) = A
  have ne_of : 0 < A → binary64.value x ≠ ((binary64.truncate x : Int) : Rat) := by
    intro pos same
    rw [same, Rat.sub_self] at hA
    simp only [Rat.lt_irrefl, ↓reduceIte] at hA
    rw [← hA] at pos
    exact Rat.lt_irrefl pos
  by_cases h1 : A < 1 / 2
  · simp only [h1, ↓reduceIte]
    exact ⟨wfin, wval⟩
  · have pos : 0 < A := rat_lt_of_lt_of_le half_pos (Rat.not_lt.mp h1)
    have ne := ne_of pos
    by_cases h2 : 1 / 2 < A
    · simp only [h1, h2, ↓reduceIte]
      exact away_value x hx hfin ne
    · simp only [h1, h2, ↓reduceIte]
      -- a tie: half of the whole part tells whether the whole part is even
      obtain ⟨T_low, T_high⟩ := truncate_near x hx hfin ne
      generalize hT : binary64.truncate x = T at T_low T_high wval
      have hrep : binary64.value (whole x) * binary64.value half =
          signOf (decide (T < 0)) * ((T.natAbs : Nat) : Rat) * pow2 (-1) := by
        rw [wval, hval, pow2_neg_one, ← Rat.intCast_natCast]
        by_cases neg : T < 0
        · rw [Int.ofNat_natAbs_of_nonpos (by omega), Rat.intCast_neg]
          simp only [neg, decide_true, signOf, ↓reduceIte]
          grind
        · rw [Int.natAbs_of_nonneg (by omega)]
          simp only [neg, decide_false, signOf, Bool.false_eq_true, ↓reduceIte]
          grind
      have n53 : T.natAbs < 2 ^ 53 := by omega
      have log_le : (T.natAbs).log2 < 53 := by
        by_cases z : T.natAbs = 0
        · rw [z]
          decide
        · exact (Nat.log2_lt z).mpr n53
      obtain ⟨mfin, mval, mbound⟩ := mul_value (whole x) half wfin hfin' (decide (T < 0)) T.natAbs (-1) n53
        (by decide) (by omega) hrep
      rw [wval, hval] at mval
      obtain ⟨hwfin, -, hwval, -⟩ := whole_value (mul (whole x) half) mbound mfin
      have test := truncate_half (mul (whole x) half) T mval
      simp only [Functions.eq, eq_finite (whole (mul (whole x) half)) (mul (whole x) half) hwfin mfin, hwval,
        decide_eq_true_eq]
      by_cases even : T % 2 = 0
      · simp only [test.mpr even, even, ↓reduceIte]
        exact ⟨wfin, wval⟩
      · have odd : ¬ ((binary64.truncate (mul (whole x) half) : Int) : Rat) = binary64.value (mul (whole x) half) :=
          fun h => even (test.mp h)
        simp only [odd, even, ↓reduceIte]
        rw [← hT]
        exact away_value x hx hfin ne

/-- `nearestEven` is at most 1/2 from the value, and each other integer is at least 1/2 from the value. Where the
value lies at 1/2 from it, `nearestEven` is even. -/
theorem roundEven_nearest (v : Rat) (T : Int) (hT : T = if v < 0 then -((-v).floor) else v.floor) :
    ((nearestEven v T : Rat) - 1 / 2 ≤ v ∧ v ≤ (nearestEven v T : Rat) + 1 / 2) ∧
      (∀ z : Int, z ≠ nearestEven v T → (z : Rat) + 1 / 2 ≤ v ∨ v ≤ (z : Rat) - 1 / 2) ∧
      ((nearestEven v T : Rat) - v = 1 / 2 ∨ v - (nearestEven v T : Rat) = 1 / 2 → nearestEven v T % 2 = 0) := by
  obtain ⟨⟨below, -⟩, ⟨above, -⟩⟩ := truncate_facts v T hT
  have two : (1 / 2 : Rat) + 1 / 2 = 1 := by grind
  have pos := half_pos
  have core : ((nearestEven v T : Rat) - 1 / 2 ≤ v ∧ v ≤ (nearestEven v T : Rat) + 1 / 2) ∧
      ((nearestEven v T : Rat) - v = 1 / 2 ∨ v - (nearestEven v T : Rat) = 1 / 2 → nearestEven v T % 2 = 0) := by
    unfold nearestEven
    generalize (1 / 2 : Rat) = h at two pos ⊢
    by_cases dn : v - T < 0
    · -- the value lies below its whole part: the step away from 0 goes down
      have vlt : v < (T : Rat) := by grind
      have tlt : ¬ (T : Rat) < v := by grind
      obtain ⟨-, low⟩ := below vlt
      simp only [dn, tlt, ↓reduceIte]
      by_cases h1 : -(v - T) < h
      · simp only [h1, ↓reduceIte]
        exact ⟨⟨by grind, by grind⟩, fun tie => by exfalso; grind⟩
      · by_cases h2 : h < -(v - T)
        · simp only [h1, h2, ↓reduceIte, Rat.intCast_sub, Rat.intCast_one]
          exact ⟨⟨by grind, by grind⟩, fun tie => by exfalso; grind⟩
        · by_cases even : T % 2 = 0
          · simp only [h1, h2, even, ↓reduceIte]
            exact ⟨⟨by grind, by grind⟩, fun _ => trivial⟩
          · simp only [h1, h2, even, ↓reduceIte, Rat.intCast_sub, Rat.intCast_one]
            exact ⟨⟨by grind, by grind⟩, fun _ => by omega⟩
    · -- the value lies at or above its whole part: the step away from 0 goes up
      have tle : (T : Rat) ≤ v := by grind
      simp only [dn, ↓reduceIte]
      by_cases h1 : v - T < h
      · simp only [h1, ↓reduceIte]
        exact ⟨⟨by grind, by grind⟩, fun tie => by exfalso; grind⟩
      · have tlt : (T : Rat) < v := by grind
        obtain ⟨-, high⟩ := above tlt
        by_cases h2 : h < v - T
        · simp only [h1, h2, tlt, ↓reduceIte, Rat.intCast_add, Rat.intCast_one]
          exact ⟨⟨by grind, by grind⟩, fun tie => by exfalso; grind⟩
        · by_cases even : T % 2 = 0
          · simp only [h1, h2, even, ↓reduceIte]
            exact ⟨⟨by grind, by grind⟩, fun _ => trivial⟩
          · simp only [h1, h2, even, tlt, ↓reduceIte, Rat.intCast_add, Rat.intCast_one]
            exact ⟨⟨by grind, by grind⟩, fun _ => by omega⟩
  refine ⟨core.1, ?_, core.2⟩
  intro z hz
  rcases Int.lt_or_gt_of_ne hz with lt | gt
  · have : (z : Rat) + 1 ≤ (nearestEven v T : Rat) := by
      rw [← Rat.intCast_one, ← Rat.intCast_add, Rat.intCast_le_intCast]
      omega
    left
    have near := core.1.1
    generalize (1 / 2 : Rat) = h at two near ⊢
    grind
  · have : (nearestEven v T : Rat) + 1 ≤ (z : Rat) := by
      rw [← Rat.intCast_one, ← Rat.intCast_add, Rat.intCast_le_intCast]
      omega
    right
    have near := core.1.2
    generalize (1 / 2 : Rat) = h at two near ⊢
    grind

end Arith.RoundEven
