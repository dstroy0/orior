import Arith.TrigBound
import Mathlib.Analysis.SpecialFunctions.Complex.Arctan
import Mathlib.Analysis.SpecialFunctions.Trigonometric.ArctanDeriv
import Mathlib.Analysis.Calculus.Deriv.MeanValue
import Mathlib.Analysis.SpecificLimits.Normed

/-!
# arith, the error of the arc tangent

`arith_atan` folds a size past 1 to its inverse, and a size past `tan (π / 8)` to `(r - 1) / (r + 1)`. It then sums
the series of the arc tangent to the power 27 at the rest.

- `arctan_lip`. The real arc tangent moves no more than its argument.
- `atan_series`. The real arc tangent at `x` with `|x| < 1` lies within `|x| ^ 29 / 29` of its series to the power 27.
- `atanSum`, `atan_sum_eq`. The series by Horner's rule at the square, with exact coefficients.
- `arctan_fold`. The arc tangent of `r` with `-1 < r` is `π / 4` plus the arc tangent of `(r - 1) / (r + 1)`.
- `horner_narrow`, `first_coef`, `arc_close`, `atan_arc`. The series at bits of `σ` with `|σ| ≤ 0.4143` lies within
  `5 * 2 ^ -53 + |σ| ^ 29 / 29` of `arctan σ`.
- `fold_real`, `atan_consts`, `atanUnit_bound`. The unit step at `R` from `-2 ^ -60` to `1 + 2 ^ -40` lies within
  `2 ^ -41` of `arctan R`.
- `atanSize_bound`, `atan_bound`. `arith_atan` of any finite bits of `R` lies within `2 ^ -40` of `arctan R`.
-/

namespace Arith.AtanBound

open Arith Arith.Exact Arith.Real Finset

/-- The real arc tangent moves no more than its argument. -/
theorem arctan_lip (a b : ℝ) : |Real.arctan a - Real.arctan b| ≤ |a - b| := by
  have one_side : ∀ x y : ℝ, x < y → Real.arctan y - Real.arctan x ≤ y - x ∧ 0 ≤ Real.arctan y - Real.arctan x := by
    intro x y hxy
    obtain ⟨c, -, hc⟩ := exists_hasDerivAt_eq_slope Real.arctan (fun t => 1 / (1 + t ^ 2)) hxy
      Real.continuous_arctan.continuousOn (fun t _ => Real.hasDerivAt_arctan t)
    have pos : 0 < y - x := by linarith
    have e : Real.arctan y - Real.arctan x = 1 / (1 + c ^ 2) * (y - x) := by
      rw [hc]
      field_simp
    have d1 : 1 / (1 + c ^ 2) ≤ 1 := by
      rw [div_le_one (by positivity)]
      nlinarith [sq_nonneg c]
    have d0 : 0 ≤ 1 / (1 + c ^ 2) := by positivity
    rw [e]
    constructor
    · nlinarith
    · positivity
  rcases lt_trichotomy a b with h | h | h
  · obtain ⟨h1, h2⟩ := one_side a b h
    rw [abs_sub_comm, abs_of_nonneg h2, abs_sub_comm, abs_of_pos (by linarith)]
    exact h1
  · rw [h, sub_self, sub_self, abs_zero]
  · obtain ⟨h1, h2⟩ := one_side b a h
    rw [abs_of_nonneg h2, abs_of_pos (by linarith)]
    exact h1

/-- The terms of the series of the arc tangent at `y` from 0 to below 1, without their signs. -/
noncomputable def atanTerm (y : ℝ) (i : ℕ) : ℝ := y ^ (2 * i + 1) / ((2 * i + 1 : ℕ) : ℝ)

/-- The real arc tangent at `y` from 0 to below 1 lies within `y ^ 29 / 29` of its series to the power 27. -/
theorem atan_series_pos (y : ℝ) (y0 : 0 ≤ y) (y1 : y < 1) :
    |Real.arctan y - ∑ i ∈ range 14, (-1) ^ i * atanTerm y i| ≤ y ^ 29 / 29 := by
  have hfa : Antitone (atanTerm y) := by
    refine antitone_nat_of_succ_le (fun n => ?_)
    unfold atanTerm
    have p : y ^ (2 * (n + 1) + 1) ≤ y ^ (2 * n + 1) := pow_le_pow_of_le_one y0 y1.le (by omega)
    have c1 : (0 : ℝ) < ((2 * n + 1 : ℕ) : ℝ) := by positivity
    have c2 : ((2 * n + 1 : ℕ) : ℝ) ≤ ((2 * (n + 1) + 1 : ℕ) : ℝ) := by
      exact_mod_cast (by omega : 2 * n + 1 ≤ 2 * (n + 1) + 1)
    calc y ^ (2 * (n + 1) + 1) / ((2 * (n + 1) + 1 : ℕ) : ℝ) ≤ y ^ (2 * n + 1) / ((2 * (n + 1) + 1 : ℕ) : ℝ) :=
          div_le_div_of_nonneg_right p (by positivity)
      _ ≤ y ^ (2 * n + 1) / ((2 * n + 1 : ℕ) : ℝ) := div_le_div_of_nonneg_left (by positivity) c1 c2
  have hfs : Summable (atanTerm y) := by
    have g : Summable (fun n : ℕ => y * (y ^ 2) ^ n) :=
      (summable_geometric_of_lt_one (by positivity) (by nlinarith)).mul_left y
    refine Summable.of_nonneg_of_le (fun n => by unfold atanTerm; positivity) (fun n => ?_) g
    unfold atanTerm
    rw [show y * (y ^ 2) ^ n = y ^ (2 * n + 1) by ring]
    exact div_le_self (by positivity) (by exact_mod_cast (by omega : 1 ≤ 2 * n + 1))
  have hs := Real.hasSum_arctan (x := y) (by rwa [Real.norm_eq_abs, abs_of_nonneg y0])
  have ts : ∑' i : ℕ, (-1) ^ i * atanTerm y i = Real.arctan y := by
    rw [← hs.tsum_eq]
    congr 1
    funext i
    unfold atanTerm
    ring
  have b := alternating_series_error_bound (atanTerm y) hfa hfs 14
  rw [ts] at b
  refine le_trans b (le_of_eq ?_)
  unfold atanTerm
  norm_num

/-- The real arc tangent at `x` with `|x| < 1` lies within `|x| ^ 29 / 29` of its series to the power 27. -/
theorem atan_series (x : ℝ) (hx : |x| < 1) :
    |Real.arctan x - ∑ i ∈ range 14, (-1) ^ i * atanTerm x i| ≤ |x| ^ 29 / 29 := by
  rcases le_or_gt 0 x with h | h
  · rw [abs_of_nonneg h] at hx ⊢
    exact atan_series_pos x h hx
  · have hy := atan_series_pos (-x) (by linarith) (by rw [abs_of_neg h] at hx; exact hx)
    rw [abs_of_neg h]
    have odd : ∀ i, atanTerm (-x) i = -atanTerm x i := by
      intro i
      unfold atanTerm
      rw [Odd.neg_pow (by exact ⟨i, by ring⟩), neg_div]
    simp only [odd, mul_neg, sum_neg_distrib, Real.arctan_neg, sub_neg_eq_add] at hy
    rw [show -Real.arctan x + ∑ i ∈ range 14, (-1) ^ i * atanTerm x i =
      -(Real.arctan x - ∑ i ∈ range 14, (-1) ^ i * atanTerm x i) by ring, abs_neg] at hy
    exact hy

/-- The sum of `arith_atan`'s series by Horner's rule at the square `y`, with exact coefficients. -/
noncomputable def atanSum (y : ℝ) : ℝ :=
  ((((((((((((-1 / 27 * y + 1 / 25) * y - 1 / 23) * y + 1 / 21) * y - 1 / 19) * y + 1 / 17) * y - 1 / 15) * y +
    1 / 13) * y - 1 / 11) * y + 1 / 9) * y - 1 / 7) * y + 1 / 5) * y - 1 / 3) * y + 1

/-- `x * atanSum (x * x)` is the series of the arc tangent at `x` to the power 27. -/
theorem atan_sum_eq (x : ℝ) : x * atanSum (x * x) = ∑ i ∈ range 14, (-1) ^ i * atanTerm x i := by
  simp only [sum_range_succ, sum_range_zero, atanTerm, atanSum]
  push_cast
  ring

/-- The arc tangent of `r` with `-1 < r` is `π / 4` plus the arc tangent of `(r - 1) / (r + 1)`. -/
theorem arctan_fold (r : ℝ) (hr : -1 < r) : Real.arctan r = Real.pi / 4 + Real.arctan ((r - 1) / (r + 1)) := by
  have p : 0 < r + 1 := by linarith
  have h : 1 * ((r - 1) / (r + 1)) < 1 := by
    rw [one_mul, div_lt_one p]
    linarith
  rw [← Real.arctan_one, Real.arctan_add h]
  congr 1
  field_simp
  ring

/-- One step of Horner's rule at bits `x` within `2 ^ -53` of `X`, with `|X| ≤ 1 / 5`. A sum within `8 * 2 ^ -53`
of `T`, with `|T| ≤ 2`, and a coefficient within `2 ^ -53` of `C`, with `|C| ≤ 1`, give a step within `8 * 2 ^ -53`
of `T * X + C`. That value is at most 2 in size. -/
theorem horner_narrow (x s c : Nat) (fx : binary64.finite x = true) (fs : binary64.finite s = true)
    (fc : binary64.finite c = true) (X T C : ℝ) (hX : |X| ≤ 1 / 5)
    (hx : |(binary64.value x : ℝ) - X| ≤ 1 / 2 ^ 53) (hT : |T| ≤ 2)
    (hs : |(binary64.value s : ℝ) - T| ≤ 8 / 2 ^ 53) (hC : |C| ≤ 1)
    (hc : |(binary64.value c : ℝ) - C| ≤ 1 / 2 ^ 53) :
    binary64.finite (Functions.horner x s c) = true ∧ Functions.horner x s c < 2 ^ 64 ∧ |T * X + C| ≤ 2 ∧
      |(binary64.value (Functions.horner x s c) : ℝ) - (T * X + C)| ≤ 8 / 2 ^ 53 := by
  have tiny := ExpBound.tiny_le
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have g : (2 : ℝ) ≤ 2 ^ (1023 : ℤ) := by
    calc (2 : ℝ) = 2 ^ (1 : ℤ) := by norm_num
      _ ≤ 2 ^ (1023 : ℤ) := zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  have sabs : |(binary64.value s : ℝ)| ≤ 2 + 8 / 2 ^ 53 := by
    have := abs_sub_abs_le_abs_sub (binary64.value s : ℝ) T
    linarith
  have xabs : |(binary64.value x : ℝ)| ≤ 1 / 5 + 1 / 2 ^ 53 := by
    have := abs_sub_abs_le_abs_sub (binary64.value x : ℝ) X
    linarith
  have P : |(binary64.value s : ℝ) * (binary64.value x : ℝ)| ≤ (2 + 8 / 2 ^ 53) * (1 / 5 + 1 / 2 ^ 53) := by
    rw [abs_mul]
    exact mul_le_mul sabs xabs (abs_nonneg _) (by positivity)
  have D : |(binary64.value s : ℝ) * (binary64.value x : ℝ) - T * X| ≤
      8 / 2 ^ 53 * (1 / 5 + 1 / 2 ^ 53) + 2 * (1 / 2 ^ 53) := by
    have e : (binary64.value s : ℝ) * (binary64.value x : ℝ) - T * X =
        ((binary64.value s : ℝ) - T) * (binary64.value x : ℝ) + T * ((binary64.value x : ℝ) - X) := by ring
    rw [e]
    have := abs_add_le (((binary64.value s : ℝ) - T) * (binary64.value x : ℝ)) (T * ((binary64.value x : ℝ) - X))
    have h1 : |((binary64.value s : ℝ) - T) * (binary64.value x : ℝ)| ≤ 8 / 2 ^ 53 * (1 / 5 + 1 / 2 ^ 53) := by
      rw [abs_mul]
      exact mul_le_mul hs xabs (abs_nonneg _) (by positivity)
    have h2 : |T * ((binary64.value x : ℝ) - X)| ≤ 2 * (1 / 2 ^ 53) := by
      rw [abs_mul]
      exact mul_le_mul hT hx (abs_nonneg _) (by norm_num)
    linarith
  have TX : |T * X| ≤ 2 * (1 / 5) := by
    rw [abs_mul]
    exact mul_le_mul hT hX (abs_nonneg _) (by norm_num)
  have B : |T * X + C| ≤ 2 := by
    have := abs_add_le (T * X) C
    linarith
  obtain ⟨mf, mb, me⟩ := Absolute.mul_abs s x fs fx (le_trans P (le_trans (by norm_num) g))
  rw [u] at me
  have me' : |(binary64.value (Functions.mul s x) : ℝ) - (binary64.value s : ℝ) * (binary64.value x : ℝ)| ≤
      (2 + 8 / 2 ^ 53) * (1 / 5 + 1 / 2 ^ 53) * (1 / 2 ^ 53) + 1 / 2 ^ 60 := by
    have := mul_le_mul_of_nonneg_right P (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  have M : |(binary64.value (Functions.mul s x) : ℝ) + (binary64.value c : ℝ)| ≤ 2 := by
    have m1 := abs_sub_abs_le_abs_sub (binary64.value (Functions.mul s x) : ℝ)
      ((binary64.value s : ℝ) * (binary64.value x : ℝ))
    have c1 := abs_sub_abs_le_abs_sub (binary64.value c : ℝ) C
    have := abs_add_le (binary64.value (Functions.mul s x) : ℝ) (binary64.value c : ℝ)
    linarith
  obtain ⟨af, ab, ae⟩ := Absolute.add_abs (Functions.mul s x) c mf fc (le_trans M g)
  rw [u] at ae
  unfold Functions.horner
  refine ⟨af, ab, B, ?_⟩
  have ae' : |(binary64.value (Functions.add (Functions.mul s x) c) : ℝ) -
      ((binary64.value (Functions.mul s x) : ℝ) + (binary64.value c : ℝ))| ≤ 2 * (1 / 2 ^ 53) + 1 / 2 ^ 60 := by
    have := mul_le_mul_of_nonneg_right M (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  rw [abs_le] at ae' me' D hc ⊢
  constructor <;> linarith

/-- The sum of `arith_atan`'s series at the bits of a square, as the C sums it. -/
def atanHorner (square : Nat) : Nat :=
  let sum := Functions.div (Functions.lit (-1)) (Functions.lit 27)
  let sum := Functions.horner square sum (Functions.div Functions.one (Functions.lit 25))
  let sum := Functions.horner square sum (Functions.neg (Functions.div Functions.one (Functions.lit 23)))
  let sum := Functions.horner square sum (Functions.div Functions.one (Functions.lit 21))
  let sum := Functions.horner square sum (Functions.neg (Functions.div Functions.one (Functions.lit 19)))
  let sum := Functions.horner square sum (Functions.div Functions.one (Functions.lit 17))
  let sum := Functions.horner square sum (Functions.neg (Functions.div Functions.one (Functions.lit 15)))
  let sum := Functions.horner square sum (Functions.div Functions.one (Functions.lit 13))
  let sum := Functions.horner square sum (Functions.neg (Functions.div Functions.one (Functions.lit 11)))
  let sum := Functions.horner square sum (Functions.div Functions.one (Functions.lit 9))
  let sum := Functions.horner square sum (Functions.neg (Functions.div Functions.one (Functions.lit 7)))
  let sum := Functions.horner square sum (Functions.div Functions.one (Functions.lit 5))
  let sum := Functions.horner square sum (Functions.neg (Functions.div Functions.one (Functions.lit 3)))
  Functions.horner square sum Functions.one

/-- The arc of `arith_atan`'s series at the bits of the rest. -/
def atanArc (small : Nat) : Nat := Functions.mul small (atanHorner (Functions.mul small small))

/-- `arith_atan`'s unit step folds past `tanEighth`, and sums the series at the rest. -/
theorem atanUnit_eq (r : Nat) : Functions.atanUnit r = if Functions.gt r Functions.tanEighth then
    Functions.add (Functions.div Functions.pi (Functions.lit 4))
      (atanArc (Functions.div (Functions.sub r Functions.one) (Functions.add r Functions.one)))
    else atanArc r := by
  unfold Functions.atanUnit atanArc atanHorner
  dsimp only
  split_ifs <;> rfl

/-- The arc at bits `w` within `8 * 2 ^ -53` of `atanSum (σ * σ)`, with `|σ| ≤ 0.4143`, lies within
`5 * 2 ^ -53 + |σ| ^ 29 / 29` of `arctan σ`. -/
theorem arc_close (s w : Nat) (fs : binary64.finite s = true) (fw : binary64.finite w = true)
    (hσ : |(binary64.value s : ℝ)| ≤ 4143 / 10000)
    (hw : |(binary64.value w : ℝ) - atanSum ((binary64.value s : ℝ) * (binary64.value s : ℝ))| ≤ 8 / 2 ^ 53)
    (hB : |atanSum ((binary64.value s : ℝ) * (binary64.value s : ℝ))| ≤ 2) :
    binary64.finite (Functions.mul s w) = true ∧ Functions.mul s w < 2 ^ 64 ∧
      |(binary64.value (Functions.mul s w) : ℝ) - Real.arctan (binary64.value s : ℝ)| ≤
        5 / 2 ^ 53 + |(binary64.value s : ℝ)| ^ 29 / 29 := by
  have tiny := ExpBound.tiny_le
  have ser := atan_series (binary64.value s : ℝ) (by linarith)
  rw [← atan_sum_eq] at ser
  generalize atanSum ((binary64.value s : ℝ) * (binary64.value s : ℝ)) = P at hw hB ser
  have wabs : |(binary64.value w : ℝ)| ≤ 2 + 8 / 2 ^ 53 := by
    have := abs_sub_abs_le_abs_sub (binary64.value w : ℝ) P
    linarith
  have sw : |(binary64.value s : ℝ) * (binary64.value w : ℝ)| ≤ 4143 / 10000 * (2 + 8 / 2 ^ 53) := by
    rw [abs_mul]
    exact mul_le_mul hσ wabs (abs_nonneg _) (by norm_num)
  obtain ⟨mf, mb, me⟩ := Absolute.mul_abs s w fs fw (le_trans sw (le_trans (by norm_num) ExpBound.k_le))
  rw [show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num] at me
  refine ⟨mf, mb, ?_⟩
  have d1 : |(binary64.value s : ℝ) * (binary64.value w : ℝ) - (binary64.value s : ℝ) * P| ≤
      4143 / 10000 * (8 / 2 ^ 53) := by
    rw [← mul_sub, abs_mul]
    exact mul_le_mul hσ hw (abs_nonneg _) (by norm_num)
  have r1 := mul_le_mul_of_nonneg_right sw (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
  have := abs_sub_le (binary64.value (Functions.mul s w) : ℝ) ((binary64.value s : ℝ) * (binary64.value w : ℝ))
    ((binary64.value s : ℝ) * P)
  have := abs_sub_le (binary64.value (Functions.mul s w) : ℝ) ((binary64.value s : ℝ) * P)
    (Real.arctan (binary64.value s : ℝ))
  rw [abs_sub_comm (Real.arctan (binary64.value s : ℝ))] at ser
  linarith

/-- The coefficient `-1 / 27` that opens `arith_atan`'s series is finite, within `8 * 2 ^ -53` of `-1 / 27`. -/
theorem first_coef : binary64.finite (Functions.div (Functions.lit (-1)) (Functions.lit 27)) = true ∧
    |(binary64.value (Functions.div (Functions.lit (-1)) (Functions.lit 27)) : ℝ) - -1 / 27| ≤ 8 / 2 ^ 53 := by
  obtain ⟨mf, -, mv, -⟩ := round_exact true 1 0 (by decide) (by decide) (by decide) (by decide)
  obtain ⟨kf, -, kv, -⟩ := round_exact false 27 0 (by decide) (by decide) (by decide) (by decide)
  have e1 : signOf true * ((1 : Nat) : Rat) * pow2 0 = -1 := by norm_num [signOf, pow2]
  have e2 : signOf false * ((27 : Nat) : Rat) * pow2 0 = 27 := by norm_num [signOf, pow2]
  rw [e1] at mf mv
  rw [e2] at kf kv
  have kR : (binary64.value (binary64.round 27) : ℝ) = 27 := by rw [kv]; norm_num
  have mR : (binary64.value (binary64.round (-1)) : ℝ) = -1 := by rw [mv]; norm_num
  obtain ⟨f, -, e⟩ := Absolute.div_abs _ _ mf kf (by rw [kv]; norm_num)
    (by rw [mR, kR]; exact le_trans (show |(-1 : ℝ) / 27| ≤ 1024 by norm_num [abs_div]) ExpBound.k_le)
  rw [mR, kR, show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num] at e
  unfold Functions.lit
  refine ⟨f, le_trans e ?_⟩
  have a : |(-1 : ℝ) / 27| * (1 / 2 ^ 53) ≤ 1 / 2 ^ 53 := by norm_num [abs_div]
  linarith [ExpBound.tiny_le]

/-- `arith_atan`'s arc at finite bits of `σ` with `|σ| ≤ 0.4143` is finite and below `2 ^ 64`. It lies within
`5 * 2 ^ -53 + |σ| ^ 29 / 29` of `arctan σ`. -/
theorem atan_arc (s : Nat) (fs : binary64.finite s = true) (hσ : |(binary64.value s : ℝ)| ≤ 4143 / 10000) :
    binary64.finite (atanArc s) = true ∧ atanArc s < 2 ^ 64 ∧
      |(binary64.value (atanArc s) : ℝ) - Real.arctan (binary64.value s : ℝ)| ≤
        5 / 2 ^ 53 + |(binary64.value s : ℝ)| ^ 29 / 29 := by
  have tiny := ExpBound.tiny_le
  have tt : |(binary64.value s : ℝ) * (binary64.value s : ℝ)| ≤ 4143 / 10000 * (4143 / 10000) := by
    rw [abs_mul]
    exact mul_le_mul hσ hσ (abs_nonneg _) (by norm_num)
  obtain ⟨qf, -, qe⟩ := Absolute.mul_abs s s fs fs (le_trans tt (le_trans (by norm_num) ExpBound.k_le))
  rw [show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num] at qe
  have qe' : |(binary64.value (Functions.mul s s) : ℝ) - (binary64.value s : ℝ) * (binary64.value s : ℝ)| ≤
      1 / 2 ^ 53 := by
    have := mul_le_mul_of_nonneg_right tt (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  have qa : |(binary64.value s : ℝ) * (binary64.value s : ℝ)| ≤ 1 / 5 := le_trans tt (by norm_num)
  have pc : ∀ k : Nat, 2 ≤ k → |1 / (k : ℝ)| ≤ 1 := fun k hk =>
    le_trans (TrigBound.recip_sizes k hk).2.2 (by norm_num)
  have nc : ∀ k : Nat, 2 ≤ k → |-(1 / (k : ℝ))| ≤ 1 := fun k hk =>
    le_trans (TrigBound.recip_sizes k hk).2.1 (by norm_num)
  obtain ⟨f27, e27⟩ := first_coef
  obtain ⟨f25, -, e25⟩ := ExpBound.recip_facts 25 25 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f23, -, e23⟩ := TrigBound.neg_recip_facts 23 23 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f21, -, e21⟩ := ExpBound.recip_facts 21 21 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f19, -, e19⟩ := TrigBound.neg_recip_facts 19 19 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f17, -, e17⟩ := ExpBound.recip_facts 17 17 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f15, -, e15⟩ := TrigBound.neg_recip_facts 15 15 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f13, -, e13⟩ := ExpBound.recip_facts 13 13 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f11, -, e11⟩ := TrigBound.neg_recip_facts 11 11 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f9, -, e9⟩ := ExpBound.recip_facts 9 9 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f7, -, e7⟩ := TrigBound.neg_recip_facts 7 7 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f5, -, e5⟩ := ExpBound.recip_facts 5 5 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f3, -, e3⟩ := TrigBound.neg_recip_facts 3 3 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨onef, -, onev, -⟩ := Floor.one_facts
  have e1 : |(binary64.value Functions.one : ℝ) - 1| ≤ 1 / 2 ^ 53 := by
    rw [onev]
    norm_num
  obtain ⟨g1, -, B1, E1⟩ := horner_narrow _ _ _ qf f27 f25 _ _ _ qa qe' (by norm_num) e27 (pc _ (by norm_num)) e25
  obtain ⟨g2, -, B2, E2⟩ := horner_narrow _ _ _ qf g1 f23 _ _ _ qa qe' B1 E1 (nc _ (by norm_num)) e23
  obtain ⟨g3, -, B3, E3⟩ := horner_narrow _ _ _ qf g2 f21 _ _ _ qa qe' B2 E2 (pc _ (by norm_num)) e21
  obtain ⟨g4, -, B4, E4⟩ := horner_narrow _ _ _ qf g3 f19 _ _ _ qa qe' B3 E3 (nc _ (by norm_num)) e19
  obtain ⟨g5, -, B5, E5⟩ := horner_narrow _ _ _ qf g4 f17 _ _ _ qa qe' B4 E4 (pc _ (by norm_num)) e17
  obtain ⟨g6, -, B6, E6⟩ := horner_narrow _ _ _ qf g5 f15 _ _ _ qa qe' B5 E5 (nc _ (by norm_num)) e15
  obtain ⟨g7, -, B7, E7⟩ := horner_narrow _ _ _ qf g6 f13 _ _ _ qa qe' B6 E6 (pc _ (by norm_num)) e13
  obtain ⟨g8, -, B8, E8⟩ := horner_narrow _ _ _ qf g7 f11 _ _ _ qa qe' B7 E7 (nc _ (by norm_num)) e11
  obtain ⟨g9, -, B9, E9⟩ := horner_narrow _ _ _ qf g8 f9 _ _ _ qa qe' B8 E8 (pc _ (by norm_num)) e9
  obtain ⟨g10, -, B10, E10⟩ := horner_narrow _ _ _ qf g9 f7 _ _ _ qa qe' B9 E9 (nc _ (by norm_num)) e7
  obtain ⟨g11, -, B11, E11⟩ := horner_narrow _ _ _ qf g10 f5 _ _ _ qa qe' B10 E10 (pc _ (by norm_num)) e5
  obtain ⟨g12, -, B12, E12⟩ := horner_narrow _ _ _ qf g11 f3 _ _ _ qa qe' B11 E11 (nc _ (by norm_num)) e3
  obtain ⟨g13, -, B13, E13⟩ := horner_narrow _ _ _ qf g12 onef _ _ _ qa qe' B12 E12 (by norm_num) e1
  have sv : ∀ y : ℝ, ((((((((((((-1 / 27 * y + 1 / ((25 : ℕ) : ℝ)) * y + -(1 / ((23 : ℕ) : ℝ))) * y +
      1 / ((21 : ℕ) : ℝ)) * y + -(1 / ((19 : ℕ) : ℝ))) * y + 1 / ((17 : ℕ) : ℝ)) * y + -(1 / ((15 : ℕ) : ℝ))) * y +
      1 / ((13 : ℕ) : ℝ)) * y + -(1 / ((11 : ℕ) : ℝ))) * y + 1 / ((9 : ℕ) : ℝ)) * y + -(1 / ((7 : ℕ) : ℝ))) * y +
      1 / ((5 : ℕ) : ℝ)) * y + -(1 / ((3 : ℕ) : ℝ))) * y + 1 = atanSum y := by
    intro y
    unfold atanSum
    push_cast
    ring
  rw [sv] at E13 B13
  unfold atanArc atanHorner
  dsimp only
  exact arc_close s _ fs g13 hσ E13 B13

/-- The fold of `R` from `0.4142` to `1 + 2 ^ -40`, on rounded values. The sum `e` of `R` and 1 is at least `7 / 5`,
and the quotient `d / e` is at most `1 / 2` in size. It lies within `2 * 2 ^ -53` of `(R - 1) / (R + 1)`. -/
theorem fold_real (R d e η : ℝ) (lo : 4142 / 10000 ≤ R) (hi : R ≤ 1 + 1 / 2 ^ 40)
    (η1 : η ≤ 1 / 2 ^ 60) (hd : |d - (R - 1)| ≤ |R - 1| * (1 / 2 ^ 53) + η)
    (he : |e - (R + 1)| ≤ |R + 1| * (1 / 2 ^ 53) + η) :
    7 / 5 ≤ e ∧ |d / e| ≤ 1 / 2 ∧ |d / e - (R - 1) / (R + 1)| ≤ 2 / 2 ^ 53 := by
  have b0 : 0 < R + 1 := by linarith
  have a1 : |R - 1| ≤ 6 / 10 := by
    rw [abs_le]
    constructor <;> linarith
  have b1 : |R + 1| ≤ 21 / 10 := by
    rw [abs_of_pos b0]
    linarith
  have dd : |d - (R - 1)| ≤ 1 / 2 ^ 53 := by
    have := mul_le_mul_of_nonneg_right a1 (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  have ee : |e - (R + 1)| ≤ 3 / 2 ^ 53 := by
    have := mul_le_mul_of_nonneg_right b1 (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  have elo : 7 / 5 ≤ e := by
    rw [abs_le] at ee
    linarith
  have epos : 0 < e := by linarith
  have dabs : |d| ≤ 6 / 10 + 1 / 2 ^ 53 := by
    have := abs_sub_abs_le_abs_sub d (R - 1)
    linarith
  refine ⟨elo, ?_, ?_⟩
  · rw [abs_div, abs_of_pos epos, div_le_iff₀ epos]
    linarith
  · rw [div_sub_div _ _ (ne_of_gt epos) (ne_of_gt b0), abs_div, abs_mul, abs_of_pos epos, abs_of_pos b0,
      div_le_iff₀ (mul_pos epos b0)]
    have e1 : d * (R + 1) - e * (R - 1) = (d - (R - 1)) * (R + 1) - (R - 1) * (e - (R + 1)) := by ring
    rw [e1]
    have := abs_sub ((d - (R - 1)) * (R + 1)) ((R - 1) * (e - (R + 1)))
    have h1 : |(d - (R - 1)) * (R + 1)| ≤ 1 / 2 ^ 53 * (R + 1) := by
      rw [abs_mul, abs_of_pos b0]
      exact mul_le_mul_of_nonneg_right dd b0.le
    have h2 : |(R - 1) * (e - (R + 1))| ≤ 6 / 10 * (3 / 2 ^ 53) := by
      rw [abs_mul]
      exact mul_le_mul a1 ee (abs_nonneg _) (by norm_num)
    have eb : 7 / 5 * (14142 / 10000) ≤ e * (R + 1) := mul_le_mul elo (by linarith) (by norm_num) (by linarith)
    have := mul_le_mul_of_nonneg_left eb (show (0 : ℝ) ≤ 2 / 2 ^ 53 by positivity)
    linarith

/-- The bits of `tanEighth`, `pi`, `lit 4` and `two`. `pi` lies within `2 * 2 ^ -53` of `π`. -/
theorem atan_consts :
    binary64.finite Functions.tanEighth = true ∧
      (binary64.value Functions.tanEighth : ℝ) = 7461808180621106 / 2 ^ 54 ∧
      binary64.finite Functions.pi = true ∧ |(binary64.value Functions.pi : ℝ) - Real.pi| ≤ 2 / 2 ^ 53 ∧
      |(binary64.value Functions.pi : ℝ)| ≤ 4 ∧ binary64.finite (Functions.lit 4) = true ∧
      (binary64.value (Functions.lit 4) : ℝ) = 4 ∧ binary64.finite Functions.two = true ∧
      (binary64.value Functions.two : ℝ) = 2 := by
  obtain ⟨tf, -, tv⟩ := Absolute.lit_value 0.41421356237309503 7461808180621106 (-2) (by norm_num [pow2])
    (by norm_num [pow2]) (by decide) (by decide) (by norm_num [pow2]) (by norm_num [pow2])
  obtain ⟨pf, -, pv⟩ := Absolute.lit_value 3.141592653589793 7074237752028440 1 (by norm_num [pow2])
    (by norm_num [pow2]) (by decide) (by decide) (by norm_num [pow2]) (by norm_num [pow2])
  obtain ⟨ff, -, fv⟩ := Absolute.lit_value 4 4503599627370496 2 (by norm_num [pow2])
    (by norm_num [pow2]) (by decide) (by decide) (by norm_num [pow2]) (by norm_num [pow2])
  obtain ⟨wf, wv, -⟩ := CbrtBound.two_facts
  have pR : (binary64.value Functions.pi : ℝ) = 7074237752028440 / 2 ^ 51 := by
    unfold Functions.pi
    rw [pv]
    push_cast [pow2]
    norm_num
  have p1 := Real.pi_gt_d20
  have p2 := Real.pi_lt_d20
  refine ⟨tf, ?_, pf, ?_, ?_, ff, ?_, wf, ?_⟩
  · unfold Functions.tanEighth
    rw [tv]
    push_cast [pow2]
    norm_num
  · rw [pR, abs_le]
    constructor <;> linarith
  · rw [pR]
    norm_num [abs_div]
  · rw [fv]
    push_cast [pow2]
    norm_num
  · rw [wv]
    norm_num

/-- `arith_atan`'s unit step at finite bits of `R` from `-2 ^ -60` to `1 + 2 ^ -40` is finite and below `2 ^ 64`.
It lies within `2 ^ -41` of `arctan R`. -/
theorem atanUnit_bound (r : Nat) (fr : binary64.finite r = true) (lo : -(1 / 2 ^ 60) ≤ (binary64.value r : ℝ))
    (hi : (binary64.value r : ℝ) ≤ 1 + 1 / 2 ^ 40) :
    binary64.finite (Functions.atanUnit r) = true ∧ Functions.atanUnit r < 2 ^ 64 ∧
      |(binary64.value (Functions.atanUnit r) : ℝ) - Real.arctan (binary64.value r : ℝ)| ≤ 1 / 2 ^ 41 := by
  have tiny := ExpBound.tiny_le
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have η0 : (0 : ℝ) ≤ 2 ^ (-1075 : ℤ) := by positivity
  have k := ExpBound.k_le
  obtain ⟨tf, tR, pif, piN, piA, ff, fR, -, -⟩ := atan_consts
  have num : (4143 / 10000 : ℝ) ^ 29 / 29 ≤ 1 / 2 ^ 41 - 20 / 2 ^ 53 := by norm_num
  have gt_eq : Functions.gt r Functions.tanEighth =
      decide (binary64.value Functions.tanEighth < binary64.value r) := by
    unfold Functions.gt Format.gt
    rw [Floor.lt_finite _ _ tf fr]
  rw [atanUnit_eq, gt_eq]
  by_cases hc : binary64.value Functions.tanEighth < binary64.value r
  · simp only [decide_eq_true hc, ↓reduceIte]
    have hcR := (Rat.cast_lt (K := ℝ)).mpr hc
    rw [tR] at hcR
    have lo' : 4142 / 10000 ≤ (binary64.value r : ℝ) := by
      have : (4142 / 10000 : ℝ) ≤ 7461808180621106 / 2 ^ 54 := by norm_num
      linarith
    obtain ⟨onef, -, onev, oneb⟩ := Floor.one_facts
    have oneR : (binary64.value Functions.one : ℝ) = 1 := by rw [onev]; norm_num
    obtain ⟨df, -, de⟩ := Absolute.sub_abs r Functions.one fr onef oneb
      (by
        rw [oneR]
        exact le_trans (show |(binary64.value r : ℝ) - 1| ≤ 1024 by rw [abs_le]; constructor <;> linarith) k)
    rw [u, oneR] at de
    obtain ⟨ef, -, ee⟩ := Absolute.add_abs r Functions.one fr onef
      (by
        rw [oneR]
        exact le_trans (show |(binary64.value r : ℝ) + 1| ≤ 1024 by rw [abs_le]; constructor <;> linarith) k)
    rw [u, oneR] at ee
    obtain ⟨elo, q, key⟩ := fold_real _ _ _ _ lo' hi tiny de ee
    have ez : binary64.value (Functions.add r Functions.one) ≠ 0 := by
      intro h
      have : (binary64.value (Functions.add r Functions.one) : ℝ) = 0 := by rw [h]; simp
      linarith
    obtain ⟨σf, -, σe⟩ := Absolute.div_abs _ _ df ef ez (le_trans q (le_trans (by norm_num) k))
    rw [u] at σe
    have Sb : |((binary64.value r : ℝ) - 1) / ((binary64.value r : ℝ) + 1)| ≤ 41425 / 100000 := by
      rw [abs_div, abs_of_pos (by linarith : (0 : ℝ) < (binary64.value r : ℝ) + 1),
        div_le_iff₀ (by linarith : (0 : ℝ) < (binary64.value r : ℝ) + 1), abs_le]
      constructor <;> linarith
    have r1 := mul_le_mul_of_nonneg_right q (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    have σS : |(binary64.value (Functions.div (Functions.sub r Functions.one) (Functions.add r Functions.one)) : ℝ) -
        ((binary64.value r : ℝ) - 1) / ((binary64.value r : ℝ) + 1)| ≤ 3 / 2 ^ 53 := by
      have := abs_sub_le (binary64.value (Functions.div (Functions.sub r Functions.one)
        (Functions.add r Functions.one)) : ℝ) ((binary64.value (Functions.sub r Functions.one) : ℝ) /
        (binary64.value (Functions.add r Functions.one) : ℝ)) (((binary64.value r : ℝ) - 1) /
        ((binary64.value r : ℝ) + 1))
      linarith
    have hσ : |(binary64.value (Functions.div (Functions.sub r Functions.one) (Functions.add r Functions.one)) :
        ℝ)| ≤ 4143 / 10000 := by
      have := abs_sub_abs_le_abs_sub (binary64.value (Functions.div (Functions.sub r Functions.one)
        (Functions.add r Functions.one)) : ℝ) (((binary64.value r : ℝ) - 1) / ((binary64.value r : ℝ) + 1))
      linarith
    obtain ⟨af, -, ae⟩ := atan_arc _ σf hσ
    have p29 := pow_le_pow_left₀ (abs_nonneg _) hσ 29
    have fz : binary64.value (Functions.lit 4) ≠ 0 := by
      intro h
      have : (binary64.value (Functions.lit 4) : ℝ) = 0 := by rw [h]; simp
      linarith
    have q4b : |(binary64.value Functions.pi : ℝ) / (binary64.value (Functions.lit 4) : ℝ)| ≤ 1 := by
      rw [fR, abs_div, abs_of_pos (by norm_num : (0 : ℝ) < 4), div_le_one (by norm_num)]
      linarith
    obtain ⟨qf, -, qe⟩ := Absolute.div_abs _ _ pif ff fz (le_trans q4b (le_trans (by norm_num) k))
    rw [u] at qe
    have qe' : |(binary64.value (Functions.div Functions.pi (Functions.lit 4)) : ℝ) - Real.pi / 4| ≤
        2 / 2 ^ 53 := by
      have := mul_le_mul_of_nonneg_right q4b (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
      rw [fR] at qe this
      have e4 : |(binary64.value Functions.pi : ℝ) / 4 - Real.pi / 4| ≤ 2 / 2 ^ 53 / 4 := by
        rw [← sub_div, abs_div, abs_of_pos (by norm_num : (0 : ℝ) < 4)]
        exact div_le_div_of_nonneg_right piN (by norm_num)
      have := abs_sub_le (binary64.value (Functions.div Functions.pi (Functions.lit 4)) : ℝ)
        ((binary64.value Functions.pi : ℝ) / 4) (Real.pi / 4)
      linarith
    have arcabs : |(binary64.value (atanArc (Functions.div (Functions.sub r Functions.one)
        (Functions.add r Functions.one))) : ℝ)| ≤ 1 / 2 := by
      have := Real.abs_arctan_le_abs (x := (binary64.value (Functions.div (Functions.sub r Functions.one)
        (Functions.add r Functions.one)) : ℝ))
      have := abs_sub_abs_le_abs_sub (binary64.value (atanArc (Functions.div (Functions.sub r Functions.one)
        (Functions.add r Functions.one))) : ℝ) (Real.arctan (binary64.value (Functions.div (Functions.sub r
        Functions.one) (Functions.add r Functions.one)) : ℝ))
      linarith
    have qabs : |(binary64.value (Functions.div Functions.pi (Functions.lit 4)) : ℝ)| ≤ 1 := by
      have := abs_sub_abs_le_abs_sub (binary64.value (Functions.div Functions.pi (Functions.lit 4)) : ℝ)
        (Real.pi / 4)
      have : |Real.pi / 4| ≤ 8 / 10 := by
        rw [abs_of_pos (by positivity)]
        linarith [Real.pi_lt_d2]
      linarith
    have sum2 : |(binary64.value (Functions.div Functions.pi (Functions.lit 4)) : ℝ) +
        (binary64.value (atanArc (Functions.div (Functions.sub r Functions.one) (Functions.add r Functions.one))) :
          ℝ)| ≤ 2 := by
      have := abs_add_le (binary64.value (Functions.div Functions.pi (Functions.lit 4)) : ℝ)
        (binary64.value (atanArc (Functions.div (Functions.sub r Functions.one) (Functions.add r Functions.one))) :
          ℝ)
      linarith
    obtain ⟨rf, rb, re⟩ := Absolute.add_abs _ _ qf af (le_trans sum2 (le_trans (by norm_num) k))
    rw [u] at re
    refine ⟨rf, rb, ?_⟩
    have re' := mul_le_mul_of_nonneg_right sum2 (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    have lip := arctan_lip (binary64.value (Functions.div (Functions.sub r Functions.one)
      (Functions.add r Functions.one)) : ℝ) (((binary64.value r : ℝ) - 1) / ((binary64.value r : ℝ) + 1))
    rw [arctan_fold _ (by linarith)]
    rw [abs_le] at re ae lip qe' ⊢
    constructor <;> linarith
  · simp only [decide_eq_false hc, Bool.false_eq_true, ↓reduceIte]
    have hcR : (binary64.value r : ℝ) ≤ 7461808180621106 / 2 ^ 54 := by
      rw [← tR]
      exact_mod_cast not_lt.mp hc
    have hσ : |(binary64.value r : ℝ)| ≤ 4143 / 10000 := by
      rw [abs_le]
      constructor
      · have : (1 : ℝ) / 2 ^ 60 ≤ 4143 / 10000 := by norm_num
        linarith
      · have : (7461808180621106 : ℝ) / 2 ^ 54 ≤ 4143 / 10000 := by norm_num
        linarith
    obtain ⟨af, ab, ae⟩ := atan_arc r fr hσ
    have p29 := pow_le_pow_left₀ (abs_nonneg _) hσ 29
    refine ⟨af, ab, ?_⟩
    linarith

/-- `arith_atan` at the size of its argument, before the sign. -/
def atanSize (r : Nat) : Nat :=
  if Functions.gt (Functions.abs r) Functions.one then
    Functions.sub (Functions.div Functions.pi Functions.two)
      (Functions.atanUnit (Functions.div Functions.one (Functions.abs r)))
  else Functions.atanUnit (Functions.abs r)

/-- `arith_atan` turns the sign of `atanSize` over for an argument below 0. -/
theorem atan_eq (r : Nat) :
    Functions.atan r = if Functions.lt r Functions.zero then Functions.neg (atanSize r) else atanSize r := by
  simp only [Functions.atan, atanSize]

/-- `atanSize` of finite bits of `R` is finite and below `2 ^ 64`. It lies within `2 ^ -40` of `arctan |R|`. -/
theorem atanSize_bound (r : Nat) (hr : r < 2 ^ 64) (fr : binary64.finite r = true) :
    binary64.finite (atanSize r) = true ∧ atanSize r < 2 ^ 64 ∧
      |(binary64.value (atanSize r) : ℝ) - Real.arctan (|(binary64.value r : ℝ)|)| ≤ 1 / 2 ^ 40 := by
  have tiny := ExpBound.tiny_le
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have η0 : (0 : ℝ) ≤ 2 ^ (-1075 : ℤ) := by positivity
  have k := ExpBound.k_le
  obtain ⟨-, -, pif, piN, piA, -, -, wf, wR⟩ := atan_consts
  obtain ⟨af, ab, av⟩ := RoundEven.abs_value r hr fr
  have absR : (binary64.value (Functions.abs r) : ℝ) = |(binary64.value r : ℝ)| := by
    rw [av]
    split_ifs with h
    · have hR : (binary64.value r : ℝ) < 0 := by exact_mod_cast h
      push_cast
      rw [abs_of_neg hR]
    · have hR : (0 : ℝ) ≤ (binary64.value r : ℝ) := by exact_mod_cast not_lt.mp h
      rw [abs_of_nonneg hR]
  obtain ⟨onef, -, onev, oneb⟩ := Floor.one_facts
  have oneR : (binary64.value Functions.one : ℝ) = 1 := by rw [onev]; norm_num
  have gt_eq : Functions.gt (Functions.abs r) Functions.one =
      decide (binary64.value Functions.one < binary64.value (Functions.abs r)) := by
    unfold Functions.gt Format.gt
    rw [Floor.lt_finite _ _ onef af]
  unfold atanSize
  rw [gt_eq]
  by_cases h1 : binary64.value Functions.one < binary64.value (Functions.abs r)
  · simp only [decide_eq_true h1, ↓reduceIte]
    have h1R := (Rat.cast_lt (K := ℝ)).mpr h1
    rw [oneR, absR] at h1R
    have Rpos : 0 < |(binary64.value r : ℝ)| := by linarith
    have inv0 : 0 < 1 / |(binary64.value r : ℝ)| := by positivity
    have inv1 : 1 / |(binary64.value r : ℝ)| < 1 := by
      rw [div_lt_one Rpos]
      exact h1R
    have az : binary64.value (Functions.abs r) ≠ 0 := by
      intro h
      have : (binary64.value (Functions.abs r) : ℝ) = 0 := by rw [h]; simp
      linarith
    have qb : |(binary64.value Functions.one : ℝ) / (binary64.value (Functions.abs r) : ℝ)| ≤ 1 := by
      rw [oneR, absR, abs_of_pos inv0]
      exact inv1.le
    obtain ⟨zf, zb, ze⟩ := Absolute.div_abs _ _ onef af az (le_trans qb (le_trans (by norm_num) k))
    rw [u, oneR, absR, abs_of_pos inv0] at ze
    have ze' : |(binary64.value (Functions.div Functions.one (Functions.abs r)) : ℝ) -
        1 / (|(binary64.value r : ℝ)|)| ≤ 1 / 2 ^ 53 + 1 / 2 ^ 60 := by
      have := mul_le_mul_of_nonneg_right inv1.le (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
      linarith
    have zlo : -(1 / 2 ^ 60) ≤ (binary64.value (Functions.div Functions.one (Functions.abs r)) : ℝ) := by
      rw [abs_le] at ze
      have := mul_nonneg inv0.le (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
      have : 1 / |(binary64.value r : ℝ)| * (1 / 2 ^ 53) ≤ 1 / |(binary64.value r : ℝ)| := by
        have := mul_le_mul_of_nonneg_left (show (1 : ℝ) / 2 ^ 53 ≤ 1 by norm_num) inv0.le
        linarith
      linarith
    have zhi : (binary64.value (Functions.div Functions.one (Functions.abs r)) : ℝ) ≤ 1 + 1 / 2 ^ 40 := by
      rw [abs_le] at ze'
      have : (1 : ℝ) / 2 ^ 53 + 1 / 2 ^ 60 ≤ 1 / 2 ^ 40 := by norm_num
      linarith
    obtain ⟨uf, ub, ue⟩ := atanUnit_bound _ zf zlo zhi
    have wz : binary64.value Functions.two ≠ 0 := by
      intro h
      have : (binary64.value Functions.two : ℝ) = 0 := by rw [h]; simp
      linarith
    have hb : |(binary64.value Functions.pi : ℝ) / (binary64.value Functions.two : ℝ)| ≤ 2 := by
      rw [wR, abs_div, abs_of_pos (by norm_num : (0 : ℝ) < 2), div_le_iff₀ (by norm_num)]
      linarith
    obtain ⟨hf, -, he⟩ := Absolute.div_abs _ _ pif wf wz (le_trans hb (le_trans (by norm_num) k))
    rw [u, wR] at he
    rw [wR] at hb
    have he' : |(binary64.value (Functions.div Functions.pi Functions.two) : ℝ) - Real.pi / 2| ≤ 4 / 2 ^ 53 := by
      have := mul_le_mul_of_nonneg_right hb (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
      have e2 : |(binary64.value Functions.pi : ℝ) / 2 - Real.pi / 2| ≤ 2 / 2 ^ 53 / 2 := by
        rw [← sub_div, abs_div, abs_of_pos (by norm_num : (0 : ℝ) < 2)]
        exact div_le_div_of_nonneg_right piN (by norm_num)
      have := abs_sub_le (binary64.value (Functions.div Functions.pi Functions.two) : ℝ)
        ((binary64.value Functions.pi : ℝ) / 2) (Real.pi / 2)
      linarith
    have habs : |(binary64.value (Functions.div Functions.pi Functions.two) : ℝ)| ≤ 2 := by
      have := abs_sub_abs_le_abs_sub (binary64.value (Functions.div Functions.pi Functions.two) : ℝ)
        (Real.pi / 2)
      have : |Real.pi / 2| ≤ 16 / 10 := by
        rw [abs_of_pos (by positivity)]
        linarith [Real.pi_lt_d2]
      linarith
    have uabs : |(binary64.value (Functions.atanUnit (Functions.div Functions.one (Functions.abs r))) : ℝ)| ≤ 2 := by
      have := Real.abs_arctan_le_abs (x := (binary64.value (Functions.div Functions.one (Functions.abs r)) : ℝ))
      have := abs_sub_abs_le_abs_sub
        (binary64.value (Functions.atanUnit (Functions.div Functions.one (Functions.abs r))) : ℝ)
        (Real.arctan (binary64.value (Functions.div Functions.one (Functions.abs r)) : ℝ))
      have : |(binary64.value (Functions.div Functions.one (Functions.abs r)) : ℝ)| ≤ 1 + 1 / 2 ^ 40 := by
        rw [abs_le]
        constructor <;> linarith
      have : (1 : ℝ) / 2 ^ 41 ≤ 1 / 2 := by norm_num
      linarith
    have db : |(binary64.value (Functions.div Functions.pi Functions.two) : ℝ) -
        (binary64.value (Functions.atanUnit (Functions.div Functions.one (Functions.abs r))) : ℝ)| ≤ 4 := by
      have := abs_sub (binary64.value (Functions.div Functions.pi Functions.two) : ℝ)
        (binary64.value (Functions.atanUnit (Functions.div Functions.one (Functions.abs r))) : ℝ)
      linarith
    obtain ⟨sf, sb, se⟩ := Absolute.sub_abs _ _ hf uf ub (le_trans db (le_trans (by norm_num) k))
    rw [u] at se
    refine ⟨sf, sb, ?_⟩
    have se' := mul_le_mul_of_nonneg_right db (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    have inv := Real.arctan_inv_of_pos inv0
    rw [show (1 / |(binary64.value r : ℝ)|)⁻¹ = |(binary64.value r : ℝ)| by rw [one_div, inv_inv]] at inv
    rw [inv]
    have lip := arctan_lip (binary64.value (Functions.div Functions.one (Functions.abs r)) : ℝ)
      (1 / |(binary64.value r : ℝ)|)
    have : (1 : ℝ) / 2 ^ 41 + 9 / 2 ^ 53 + 3 / 2 ^ 60 ≤ 1 / 2 ^ 40 := by norm_num
    rw [abs_le] at se ue lip he' ⊢
    rw [abs_le] at ze'
    constructor <;> linarith
  · simp only [decide_eq_false h1, Bool.false_eq_true, ↓reduceIte]
    have h1R : (binary64.value (Functions.abs r) : ℝ) ≤ 1 := by
      have := (Rat.cast_le (K := ℝ)).mpr (not_lt.mp h1)
      rw [oneR] at this
      exact this
    have lo : -(1 / 2 ^ 60) ≤ (binary64.value (Functions.abs r) : ℝ) := by
      rw [absR]
      have := abs_nonneg (binary64.value r : ℝ)
      have : (0 : ℝ) ≤ 1 / 2 ^ 60 := by positivity
      linarith
    obtain ⟨uf, ub, ue⟩ := atanUnit_bound _ af lo (by linarith)
    rw [absR] at ue
    refine ⟨uf, ub, le_trans ue (by norm_num)⟩

/-- `arith_atan` of finite bits of `R` is finite and below `2 ^ 64`. It lies within `2 ^ -40` of `arctan R`. -/
theorem atan_bound (r : Nat) (hr : r < 2 ^ 64) (fr : binary64.finite r = true) :
    binary64.finite (Functions.atan r) = true ∧ Functions.atan r < 2 ^ 64 ∧
      |(binary64.value (Functions.atan r) : ℝ) - Real.arctan (binary64.value r : ℝ)| ≤ 1 / 2 ^ 40 := by
  obtain ⟨zf, zv, -⟩ := Round.zero_facts false
  have zbits : Functions.zero = binary64.zero false := rfl
  have lt_eq : Functions.lt r Functions.zero = decide (binary64.value r < 0) := by
    rw [zbits]
    unfold Functions.lt
    rw [Floor.lt_finite _ _ fr zf, zv]
  obtain ⟨sf, sb, se⟩ := atanSize_bound r hr fr
  rw [atan_eq, lt_eq]
  by_cases h0 : binary64.value r < 0
  · simp only [decide_eq_true h0, ↓reduceIte]
    have hR : (binary64.value r : ℝ) < 0 := by exact_mod_cast h0
    rw [abs_of_neg hR] at se
    have n := TrigBound.neg_close _ sf sb _ _ se
    rw [Real.arctan_neg, neg_neg] at n
    exact n
  · simp only [decide_eq_false h0, Bool.false_eq_true, ↓reduceIte]
    have hR : (0 : ℝ) ≤ (binary64.value r : ℝ) := by exact_mod_cast not_lt.mp h0
    rw [abs_of_nonneg hR] at se
    exact ⟨sf, sb, se⟩

end Arith.AtanBound
