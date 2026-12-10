import Mathlib
import LuminanceCeiling.Cordic

/-!
# The angle error of the exact CORDIC

The exact CORDIC of `Cordic` takes the hue to a direction. This module proves the error of the angle of that direction.

The angle is in units of 2^-32 of a turn. A hue of 2^-16 of a turn is 65536 units. The start is `(1, 0)` or its half
turn `(-1, 0)`, and the rest of the angle `z` is from `-2^30` to `2^30`. Step `i` turns by `σ atan 2^-i`
exactly, with `σ` the sign of `z`. The table holds `T i`, a whole number near `a i = atan 2^-i` in these units. The step
takes `T i` from `z` with the sign `σ`.

The theorems:

- `arctan_low` and `arctan_high`. The series of `arctan` with an even count of terms is a low bound, and with an odd
  count it is a high bound. A derivative of fixed sign proves each.
- `entry_close`. Each entry of the table is within a half unit of `a i`. The check of each entry is exact on rationals,
  and `pi_gt_d20` and `pi_lt_d20` bound `π`.
- `rest_sum` and `rest_bound`. The rest after `n` steps is the start less the signed sum of the table, and after 28
  steps it is at most 6 units.
- `run_polar`. The run is the start times a positive magnitude times `exp (φ I)`, with `φ` the signed sum of
  `atan 2^-i`.
- `direction_angle`. The direction of each hue is at the angle of the hue within `39 π / 2^32` radians. That is 19.5
  units of 2^-32 of a turn, or 0.000298 of a unit of the hue. The rest gives 6 units, and the 27 inexact entries give a
  half unit each.
-/

namespace LuminanceCeiling.CordicAngle

open Real Complex Finset
open LuminanceCeiling.Cordic (run step step_is_product)

/-! ## The series of arctan -/

/-- The first `n` terms of the series of `arctan`. -/
noncomputable def P (n : ℕ) (x : ℝ) : ℝ := ∑ k ∈ range n, (-1) ^ k * x ^ (2 * k + 1) / (2 * k + 1)

theorem hasDerivAt_P (n : ℕ) (x : ℝ) : HasDerivAt (P n) (∑ k ∈ range n, (-x ^ 2) ^ k) x := by
  have hterm : ∀ k ∈ range n, HasDerivAt (fun y : ℝ => (-1) ^ k * y ^ (2 * k + 1) / (2 * k + 1))
      ((-x ^ 2) ^ k) x := by
    intro k _
    have h := ((hasDerivAt_pow (2 * k + 1) x).const_mul ((-1 : ℝ) ^ k)).div_const (2 * (k : ℝ) + 1)
    convert h using 1
    have hne : (2 * (k : ℝ) + 1) ≠ 0 := by positivity
    rw [show 2 * k + 1 - 1 = 2 * k by omega, neg_pow, ← pow_mul]
    push_cast
    field_simp
  have := HasDerivAt.sum hterm
  unfold P
  convert this using 1
  ext y
  simp

/-- The rest of the series has the derivative `(-x²)^n / (1 + x²)`. -/
theorem hasDerivAt_rest (n : ℕ) (x : ℝ) :
    HasDerivAt (fun y => Real.arctan y - P n y) ((-x ^ 2) ^ n / (1 + x ^ 2)) x := by
  have h := (Real.hasDerivAt_arctan x).sub (hasDerivAt_P n x)
  convert h using 1
  have hpos : (0 : ℝ) < 1 + x ^ 2 := by positivity
  have hgeom := geom_sum_mul_neg (-x ^ 2) n
  rw [sub_neg_eq_add] at hgeom
  have hs : ∑ k ∈ range n, (-x ^ 2) ^ k = (1 - (-x ^ 2) ^ n) / (1 + x ^ 2) := by
    rw [eq_div_iff hpos.ne']
    exact hgeom
  rw [hs, ← sub_div]
  congr 1
  ring

theorem P_zero (n : ℕ) : P n 0 = 0 := by
  unfold P
  apply Finset.sum_eq_zero
  intro k _
  simp

/-- An even count of terms of the series is a low bound of `arctan` from 0. -/
theorem arctan_low (m : ℕ) (x : ℝ) (hx : 0 ≤ x) : P (2 * m) x ≤ Real.arctan x := by
  have hmono : Monotone (fun y => Real.arctan y - P (2 * m) y) := by
    apply monotone_of_deriv_nonneg
    · exact fun y => (hasDerivAt_rest (2 * m) y).differentiableAt
    · intro y
      rw [(hasDerivAt_rest (2 * m) y).deriv, Even.neg_pow (even_two_mul m)]
      positivity
  have := hmono hx
  simp only [Real.arctan_zero, P_zero, sub_zero] at this
  linarith

/-- An odd count of terms of the series is a high bound of `arctan` from 0. -/
theorem arctan_high (m : ℕ) (x : ℝ) (hx : 0 ≤ x) : Real.arctan x ≤ P (2 * m + 1) x := by
  have hanti : Antitone (fun y => Real.arctan y - P (2 * m + 1) y) := by
    apply antitone_of_deriv_nonpos
    · exact fun y => (hasDerivAt_rest (2 * m + 1) y).differentiableAt
    · intro y
      rw [(hasDerivAt_rest (2 * m + 1) y).deriv, Odd.neg_pow (odd_two_mul_add_one m), neg_div]
      have : 0 ≤ (y ^ 2) ^ (2 * m + 1) / (1 + y ^ 2) := by positivity
      linarith
  have := hanti hx
  simp only [Real.arctan_zero, P_zero, sub_zero] at this
  linarith

/-! ## The table -/

/-- The table of `palette.c`: `atan 2^-i` in units of 2^-32 of a turn, to the nearest unit. -/
def T (i : ℕ) : ℤ :=
  [536870912, 316933406, 167458907, 85004756, 42667331, 21354465, 10679838, 5340245, 2670163, 1335087, 667544,
    333772, 166886, 83443, 41722, 20861, 10430, 5215, 2608, 1304, 652, 326, 163, 81, 41, 20, 10, 5].getD i 0

/-- The true angle of step `i` in units of 2^-32 of a turn. -/
noncomputable def a (i : ℕ) : ℝ := Real.arctan (1 / 2 ^ i) * 2 ^ 31 / π

/-- The series on rationals. -/
def Pq (n : ℕ) (x : ℚ) : ℚ := ∑ k ∈ range n, (-1) ^ k * x ^ (2 * k + 1) / (2 * k + 1)

theorem Pq_cast (n : ℕ) (x : ℚ) : ((Pq n x : ℚ) : ℝ) = P n x := by
  unfold Pq P
  push_cast
  rfl

/-- The pairs of terms that bound entry `i` within its margin. -/
def pairs (i : ℕ) : ℕ := [1, 7, 3, 2, 2, 2].getD i 1

/-- The low bound of `π`, as `pi_gt_d20` states it. -/
def piLow : ℚ := 314159265358979323846 / 10 ^ 20

/-- The high bound of `π`, as `pi_lt_d20` states it. -/
def piHigh : ℚ := 314159265358979323847 / 10 ^ 20

/-- The exact check of entry `i` on rationals. -/
def entryOk (i : ℕ) : Bool :=
  decide (((T i : ℚ) - 1 / 2) * piHigh ≤ Pq (2 * pairs i) (1 / 2 ^ i) * 2 ^ 31) &&
    decide (Pq (2 * pairs i + 1) (1 / 2 ^ i) * 2 ^ 31 ≤ ((T i : ℚ) + 1 / 2) * piLow) &&
    decide ((1 : ℚ) / 2 < T i)

theorem entries_ok : ∀ i < 28, 1 ≤ i → entryOk i = true := by decide +kernel

theorem pi_low : ((piLow : ℚ) : ℝ) < π := by
  have := pi_gt_d20
  unfold piLow
  push_cast
  linarith

theorem pi_high : π < ((piHigh : ℚ) : ℝ) := by
  have := pi_lt_d20
  unfold piHigh
  push_cast
  linarith

/-- An entry that passes the check is within a half unit of its true angle. -/
theorem entry_close (i : ℕ) (h : entryOk i = true) : |(T i : ℝ) - a i| ≤ 1 / 2 := by
  simp only [entryOk, Bool.and_eq_true, decide_eq_true_eq] at h
  obtain ⟨⟨hlow, hhigh⟩, hpos⟩ := h
  have hlow' : (((T i : ℚ) - 1 / 2) * piHigh : ℝ) ≤ P (2 * pairs i) (1 / 2 ^ i) * 2 ^ 31 := by
    have := (Rat.cast_le (K := ℝ)).mpr hlow
    push_cast [Pq_cast] at this
    exact this
  have hhigh' : P (2 * pairs i + 1) (1 / 2 ^ i) * 2 ^ 31 ≤ (((T i : ℚ) + 1 / 2) * piLow : ℝ) := by
    have := (Rat.cast_le (K := ℝ)).mpr hhigh
    push_cast [Pq_cast] at this
    exact this
  have hpos' : (1 : ℝ) / 2 < T i := by
    have := (Rat.cast_lt (K := ℝ)).mpr hpos
    push_cast at this
    exact this
  have hx : (0 : ℝ) ≤ 1 / 2 ^ i := by positivity
  have hal := arctan_low (pairs i) (1 / 2 ^ i) hx
  have hah := arctan_high (pairs i) (1 / 2 ^ i) hx
  have hpl := pi_low
  have hph := pi_high
  have hpi := pi_pos
  push_cast at hlow' hhigh'
  unfold a
  rw [abs_le]
  constructor
  · have hup : Real.arctan (1 / 2 ^ i) * 2 ^ 31 / π ≤ (T i : ℝ) + 1 / 2 := by
      rw [div_le_iff₀ hpi]
      have h1 : ((T i : ℝ) + 1 / 2) * (piLow : ℝ) ≤ ((T i : ℝ) + 1 / 2) * π :=
        mul_le_mul_of_nonneg_left hpl.le (by linarith)
      have h2 : Real.arctan (1 / 2 ^ i) * 2 ^ 31 ≤ P (2 * pairs i + 1) (1 / 2 ^ i) * 2 ^ 31 := by linarith
      linarith
    linarith
  · have hdown : (T i : ℝ) - 1 / 2 ≤ Real.arctan (1 / 2 ^ i) * 2 ^ 31 / π := by
      rw [le_div_iff₀ hpi]
      have h1 : ((T i : ℝ) - 1 / 2) * π ≤ ((T i : ℝ) - 1 / 2) * (piHigh : ℝ) :=
        mul_le_mul_of_nonneg_left hph.le (by linarith)
      have h2 : P (2 * pairs i) (1 / 2 ^ i) * 2 ^ 31 ≤ Real.arctan (1 / 2 ^ i) * 2 ^ 31 := by linarith
      linarith
    linarith

/-- Entry 0 is exact: `atan 1` is an eighth of a turn. -/
theorem entry_zero : (T 0 : ℝ) = a 0 := by
  unfold a T
  have hpi := pi_pos.ne'
  simp only [pow_zero, div_one, Real.arctan_one]
  field_simp
  norm_num

/-- Each entry of the table is within a half unit of its true angle. -/
theorem table_close (i : ℕ) (hi : i < 28) : |(T i : ℝ) - a i| ≤ 1 / 2 := by
  rcases Nat.eq_zero_or_pos i with h0 | hpos
  · subst h0
    rw [entry_zero, sub_self, abs_zero]
    norm_num
  · exact entry_close i (entries_ok i hi hpos)

/-! ## The rest of the angle -/

/-- `1` for an up step and `-1` for a down step. -/
def pm (b : Bool) : ℤ := if b then 1 else -1

/-- The rest of the angle after `n` steps from `z0`. -/
def rest (z0 : ℤ) : ℕ → ℤ
  | 0 => z0
  | n + 1 => if 0 ≤ rest z0 n then rest z0 n - T n else rest z0 n + T n

/-- The sign of step `i`: up where the rest is 0 or more. -/
def sgn (z0 : ℤ) (i : ℕ) : Bool := decide (0 ≤ rest z0 i)

/-- The rest is the start less the signed sum of the table. -/
theorem rest_sum (z0 : ℤ) (n : ℕ) : rest z0 n = z0 - ∑ i ∈ range n, pm (sgn z0 i) * T i := by
  induction n with
  | zero => simp [rest]
  | succ n ih =>
    rw [sum_range_succ]
    by_cases h : 0 ≤ rest z0 n
    · have hs : sgn z0 n = true := by simp [sgn, h]
      rw [show rest z0 (n + 1) = rest z0 n - T n by simp [rest, h], hs, ih, show pm true = 1 from rfl]
      ring
    · have hs : sgn z0 n = false := by simp [sgn, h]
      rw [show rest z0 (n + 1) = rest z0 n + T n by simp [rest, h], hs, ih, show pm false = -1 from rfl]
      ring

/-- The bound of the rest after `n` steps from a start within a quarter turn. -/
def bound : ℕ → ℤ
  | 0 => 2 ^ 30
  | n + 1 => max (bound n - T n) (T n)

theorem rest_bound (z0 : ℤ) (hz : |z0| ≤ 2 ^ 30) (n : ℕ) (hT : ∀ i < n, 0 ≤ T i) : |rest z0 n| ≤ bound n := by
  induction n with
  | zero => simpa [rest, bound] using hz
  | succ n ih =>
    have hb := ih (fun i hi => hT i (by omega))
    have ht := hT n (by omega)
    have hm1 : bound n - T n ≤ bound (n + 1) := le_max_left _ _
    have hm2 : T n ≤ bound (n + 1) := le_max_right _ _
    rw [abs_le] at hb ⊢
    generalize bound (n + 1) = M at hm1 hm2 ⊢
    by_cases h : 0 ≤ rest z0 n
    · simp only [rest, h, ↓reduceIte]
      omega
    · simp only [rest, h, ↓reduceIte]
      omega

theorem table_nonneg : ∀ i < 28, 0 ≤ T i := by decide +kernel

theorem bound_28 : bound 28 = 6 := by decide +kernel

/-! ## The polar form of the run -/

/-- A vector of whole numbers as a complex number. -/
def toC (v : ℤ × ℤ) : ℂ := (v.1 : ℂ) + (v.2 : ℂ) * I

/-- A step is the product with `2^i ± i`. -/
theorem step_toC (i : ℕ) (σ : Bool) (v : ℤ × ℤ) :
    toC (step i σ v) = toC v * (((2 : ℝ) ^ i : ℝ) + ((pm σ : ℝ) : ℂ) * I) := by
  have h := congrArg GaussianInt.toComplex (step_is_product i σ v)
  rw [map_mul] at h
  simp only [GaussianInt.toComplex_def'] at h
  unfold toC
  rw [h]
  cases σ <;> simp [pm]

/-- The magnitude of `n` steps from a unit start. -/
noncomputable def M (n : ℕ) : ℝ := ∏ i ∈ range n, 2 ^ i * √(1 + (1 / 2 ^ i) ^ 2)

/-- The turn of `n` steps with the signs `signs`. -/
noncomputable def φ (signs : ℕ → Bool) (n : ℕ) : ℝ := ∑ i ∈ range n, (pm (signs i) : ℝ) * Real.arctan (1 / 2 ^ i)

theorem M_pos (n : ℕ) : 0 < M n := by
  unfold M
  apply prod_pos
  intro i _
  positivity

/-- The factor of a step in polar form. -/
theorem factor_polar (i : ℕ) (σ : Bool) :
    (((2 : ℝ) ^ i : ℝ) : ℂ) + ((pm σ : ℝ) : ℂ) * I =
      ((2 ^ i * √(1 + (1 / 2 ^ i) ^ 2) : ℝ) : ℂ) * exp (((pm σ : ℝ) * Real.arctan (1 / 2 ^ i) : ℝ) * I) := by
  set x : ℝ := 1 / 2 ^ i with hx
  set s : ℝ := (pm σ : ℝ) with hs
  have hs2 : s ^ 2 = 1 := by cases σ <;> simp [hs, pm]
  have hturn : s * Real.arctan x = Real.arctan (s * x) := by
    cases σ
    · simp [hs, pm, Real.arctan_neg]
    · simp [hs, pm]
  have hsq : √(1 + (s * x) ^ 2) = √(1 + x ^ 2) := by rw [mul_pow, hs2, one_mul]
  have hroot : 0 < √(1 + x ^ 2) := Real.sqrt_pos.mpr (by positivity)
  have h2x : (2 : ℝ) ^ i * x = 1 := by rw [hx]; field_simp
  rw [hturn]
  apply Complex.ext
  · simp only [add_re, ofReal_re, mul_re, ofReal_im, I_re, I_im, exp_ofReal_mul_I_re, exp_ofReal_mul_I_im,
      Real.cos_arctan, hsq]
    field_simp
    ring
  · simp only [add_im, ofReal_re, mul_im, ofReal_im, I_re, I_im, exp_ofReal_mul_I_re, exp_ofReal_mul_I_im,
      Real.sin_arctan, hsq]
    field_simp
    have hsx : s * 2 ^ i * x = s := by rw [mul_assoc, h2x, mul_one]
    linarith [hsx]

/-- The run is the start times its magnitude times the phase of its turn. -/
theorem run_polar (signs : ℕ → Bool) (n : ℕ) (v : ℤ × ℤ) :
    toC (run signs n v) = toC v * ((M n : ℝ) : ℂ) * exp ((φ signs n : ℝ) * I) := by
  induction n with
  | zero => simp [run, M, φ]
  | succ n ih =>
    have hM : M (n + 1) = M n * (2 ^ n * √(1 + (1 / 2 ^ n) ^ 2)) := by simp only [M, prod_range_succ]
    have hφ : φ signs (n + 1) = φ signs n + (pm (signs n) : ℝ) * Real.arctan (1 / 2 ^ n) := by
      simp only [φ, sum_range_succ]
    rw [run, step_toC, ih, factor_polar, hM, hφ]
    push_cast
    rw [add_mul, Complex.exp_add]
    ring

/-! ## The direction of a hue -/

/-- The angle of hue `h` in units of 2^-32 of a turn. -/
def angle (h : ℕ) : ℤ := (h : ℤ) * 65536

/-- The start of hue `h`: `(1, 0)`, or `(-1, 0)` for the half turn. -/
def start (h : ℕ) : ℤ × ℤ := if angle h < 2 ^ 30 then (1, 0) else if angle h < 3 * 2 ^ 30 then (-1, 0) else (1, 0)

/-- The rest of the angle of hue `h` after the start. -/
def z0 (h : ℕ) : ℤ :=
  if angle h < 2 ^ 30 then angle h else if angle h < 3 * 2 ^ 30 then angle h - 2 ^ 31 else angle h - 2 ^ 32

/-- The direction of hue `h`: 28 steps from its start. -/
def direction (h : ℕ) : ℤ × ℤ := run (sgn (z0 h)) 28 (start h)

theorem z0_within (h : ℕ) (hh : h < 65536) : |z0 h| ≤ 2 ^ 30 := by
  unfold z0 angle
  rw [abs_le]
  split_ifs <;> omega

/-- The turn of the run is the rest of the hue within 19.5 units of 2^-32 of a turn. -/
theorem turn_close (h : ℕ) (hh : h < 65536) :
    |φ (sgn (z0 h)) 28 - (z0 h : ℝ) * π / 2 ^ 31| ≤ 39 * π / 2 ^ 32 := by
  have hpi := pi_pos
  have hrest : |(rest (z0 h) 28 : ℝ)| ≤ 6 := by
    have := rest_bound (z0 h) (z0_within h hh) 28 table_nonneg
    rw [bound_28] at this
    exact_mod_cast this
  have hsum := rest_sum (z0 h) 28
  have hφ : φ (sgn (z0 h)) 28 = (∑ i ∈ range 28, (pm (sgn (z0 h) i) : ℝ) * a i) * π / 2 ^ 31 := by
    unfold φ a
    rw [sum_mul, sum_div]
    apply sum_congr rfl
    intro i _
    field_simp
  have hz : (z0 h : ℝ) = (∑ i ∈ range 28, (pm (sgn (z0 h) i) : ℝ) * T i) + rest (z0 h) 28 := by
    rw [hsum]
    push_cast
    ring
  have hpm : ∀ i, |(pm (sgn (z0 h) i) : ℝ)| = 1 := by
    intro i
    unfold pm
    split_ifs <;> simp
  have hgap : |(∑ i ∈ range 28, (pm (sgn (z0 h) i) : ℝ) * a i) - (z0 h : ℝ)| ≤ 39 / 2 := by
    rw [hz]
    have hsplit : (∑ i ∈ range 28, (pm (sgn (z0 h) i) : ℝ) * a i) -
        ((∑ i ∈ range 28, (pm (sgn (z0 h) i) : ℝ) * T i) + rest (z0 h) 28) =
        -(∑ i ∈ range 28, (pm (sgn (z0 h) i) : ℝ) * ((T i : ℝ) - a i)) - rest (z0 h) 28 := by
      rw [← sub_sub, ← sum_sub_distrib]
      simp only [mul_sub, sum_sub_distrib]
      ring
    rw [hsplit]
    have htable : |∑ i ∈ range 28, (pm (sgn (z0 h) i) : ℝ) * ((T i : ℝ) - a i)| ≤ 27 / 2 := by
      calc |∑ i ∈ range 28, (pm (sgn (z0 h) i) : ℝ) * ((T i : ℝ) - a i)|
          ≤ ∑ i ∈ range 28, |(pm (sgn (z0 h) i) : ℝ) * ((T i : ℝ) - a i)| := abs_sum_le_sum_abs _ _
        _ = ∑ i ∈ range 28, |(T i : ℝ) - a i| := by
          apply sum_congr rfl
          intro i _
          rw [abs_mul, hpm, one_mul]
        _ = (∑ i ∈ range 27, |(T (i + 1) : ℝ) - a (i + 1)|) + |(T 0 : ℝ) - a 0| := sum_range_succ' _ _
        _ ≤ (∑ _i ∈ range 27, (1 / 2 : ℝ)) + 0 := by
          apply add_le_add
          · apply sum_le_sum
            intro i hi
            exact table_close (i + 1) (by simp at hi; omega)
          · rw [entry_zero, sub_self, abs_zero]
        _ = 27 / 2 := by simp; norm_num
    calc |-(∑ i ∈ range 28, (pm (sgn (z0 h) i) : ℝ) * ((T i : ℝ) - a i)) - rest (z0 h) 28|
        ≤ |-(∑ i ∈ range 28, (pm (sgn (z0 h) i) : ℝ) * ((T i : ℝ) - a i))| + |(rest (z0 h) 28 : ℝ)| :=
          abs_sub _ _
      _ ≤ 27 / 2 + 6 := by rw [abs_neg]; exact add_le_add htable hrest
      _ = 39 / 2 := by norm_num
  rw [hφ]
  have : (∑ i ∈ range 28, (pm (sgn (z0 h) i) : ℝ) * a i) * π / 2 ^ 31 - (z0 h : ℝ) * π / 2 ^ 31 =
      ((∑ i ∈ range 28, (pm (sgn (z0 h) i) : ℝ) * a i) - (z0 h : ℝ)) * (π / 2 ^ 31) := by ring
  rw [this, abs_mul, abs_of_pos (by positivity : (0 : ℝ) < π / 2 ^ 31)]
  calc |(∑ i ∈ range 28, (pm (sgn (z0 h) i) : ℝ) * a i) - (z0 h : ℝ)| * (π / 2 ^ 31)
      ≤ 39 / 2 * (π / 2 ^ 31) := mul_le_mul_of_nonneg_right hgap (by positivity)
    _ = 39 * π / 2 ^ 32 := by ring

/-- The direction of each hue is at the angle of the hue within `39 π / 2^32` radians. -/
theorem direction_angle (h : ℕ) (hh : h < 65536) :
    ∃ m : ℝ, 0 < m ∧ ∃ δ : ℝ, |δ| ≤ 39 * π / 2 ^ 32 ∧
      toC (direction h) = (m : ℂ) * exp (((2 * π * h / 65536 + δ : ℝ)) * I) := by
  refine ⟨M 28, M_pos 28, φ (sgn (z0 h)) 28 - (z0 h : ℝ) * π / 2 ^ 31, turn_close h hh, ?_⟩
  unfold direction
  rw [run_polar]
  have hpi : (2 : ℝ) * π * h / 65536 = (angle h : ℝ) * π / 2 ^ 31 := by
    unfold angle
    push_cast
    ring
  rw [hpi]
  generalize φ (sgn (z0 h)) 28 = ψ
  by_cases h1 : angle h < 2 ^ 30
  · have hs : start h = (1, 0) := by unfold start; simp only [h1, ↓reduceIte]
    have hz : (z0 h : ℝ) = angle h := by unfold z0; simp only [h1, ↓reduceIte]
    have harg : (angle h : ℝ) * π / 2 ^ 31 + (ψ - (z0 h : ℝ) * π / 2 ^ 31) = ψ := by rw [hz]; ring
    rw [hs, harg]
    simp only [toC]
    push_cast
    ring
  by_cases h2 : angle h < 3 * 2 ^ 30
  · have hs : start h = (-1, 0) := by unfold start; simp only [h1, h2, ↓reduceIte]
    have hz : (z0 h : ℝ) = angle h - 2 ^ 31 := by unfold z0; simp only [h1, h2, ↓reduceIte]; push_cast; ring
    have harg : (angle h : ℝ) * π / 2 ^ 31 + (ψ - (z0 h : ℝ) * π / 2 ^ 31) = π + ψ := by rw [hz]; ring
    rw [hs, harg]
    push_cast
    rw [add_mul, Complex.exp_add, Complex.exp_pi_mul_I]
    simp only [toC]
    push_cast
    ring
  · have hs : start h = (1, 0) := by unfold start; simp only [h1, h2, ↓reduceIte]
    have hz : (z0 h : ℝ) = angle h - 2 ^ 32 := by unfold z0; simp only [h1, h2, ↓reduceIte]; push_cast; ring
    have harg : (angle h : ℝ) * π / 2 ^ 31 + (ψ - (z0 h : ℝ) * π / 2 ^ 31) = ψ + 2 * π := by rw [hz]; ring
    rw [hs, harg]
    push_cast
    rw [add_mul, Complex.exp_add, Complex.exp_two_pi_mul_I]
    simp only [toC]
    push_cast
    ring

end LuminanceCeiling.CordicAngle
