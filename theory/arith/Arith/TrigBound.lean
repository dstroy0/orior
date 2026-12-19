import Arith.ExpFamily
import Mathlib.Analysis.Real.Pi.Bounds

/-!
# arith, the error of the sine, the cosine and the tangent

`arith_sin`, `arith_cos` and `arith_tan` reduce the angle by whole quarters of a turn, and then sum a series at the
rest. The rest lies from `-π / 4` to `π / 4`, near enough. The series of the sine stops at the power 13, and that of
the cosine at the power 14. The bounds hold for an angle `A` with `|A| ≤ 2 ^ 40`. Past `10 ^ 15` the three give 0.

- `exp_series_split`. The series of `exp (t * I)` splits into the series of the cosine and of the sine.
- `trig_taylor`. The real cosine and sine at `t` with `|t| ≤ 1` lie within `|t| ^ 16 * 17 / (16! * 16)` of their
  series to the power 15.
- `horner_wide`. A step of Horner's rule at a rounded square at most `13 / 20` in size.
- `sin_small`, `cos_small`. The two series at bits of `t` with `|t| ≤ 4 / 5` lie within `2 ^ -44` and `2 ^ -48` of
  `sin t` and `cos t`.
- `reduce_real`, `quarter_consts`, `quadrant_facts`. The rest lies within `|A| / 2 ^ 52 + 2 ^ -50` of
  `A - K * π / 2`, for the whole count `K` of quarters, and is at most `4 / 5` in size.
- `quarter_turns`. The sine and the cosine at `x + K * π / 2`, by the two low bits of `K`.
- `angle_test`, `trig_far`. The test against `angleMax`, and the result 0 past `10 ^ 15`.
- `sin_bound`, `cos_bound`. `arith_sin` and `arith_cos` lie within `2 ^ -43 + |A| / 2 ^ 52` of `sin A` and `cos A`.
- `quotient_near`, `quotient_round`, `quotient_bits`. A rounded quotient of two near values.
- `tan_bound`. Where `|cos A|` is at least four times `ε = 2 ^ -43 + |A| / 2 ^ 52`, `arith_tan` lies within
  `5 * ε / cos A ^ 2` of `tan A`.
-/

namespace Arith.TrigBound

open Arith Arith.Exact Arith.Real Complex

/-- The sum of the series of `exp (t * I)` to the power 15 splits into the series of the cosine and of the sine. -/
theorem exp_series_split (t : ℝ) :
    ∑ m ∈ Finset.range 16, ((t : ℂ) * I) ^ m / (m.factorial : ℂ) =
      (((1 - t ^ 2 / 2 + t ^ 4 / 24 - t ^ 6 / 720 + t ^ 8 / 40320 - t ^ 10 / 3628800 + t ^ 12 / 479001600 -
          t ^ 14 / 87178291200 : ℝ) : ℂ)) +
        (((t - t ^ 3 / 6 + t ^ 5 / 120 - t ^ 7 / 5040 + t ^ 9 / 362880 - t ^ 11 / 39916800 +
          t ^ 13 / 6227020800 - t ^ 15 / 1307674368000 : ℝ) : ℂ)) * I := by
  simp only [Finset.sum_range_succ, Finset.sum_range_zero, Nat.factorial]
  push_cast
  have i2 : I ^ 2 = -1 := I_sq
  ring_nf
  rw [show I ^ 3 = I ^ 2 * I by ring, show I ^ 4 = (I ^ 2) ^ 2 by ring, show I ^ 5 = (I ^ 2) ^ 2 * I by ring,
    show I ^ 6 = (I ^ 2) ^ 3 by ring, show I ^ 7 = (I ^ 2) ^ 3 * I by ring, show I ^ 8 = (I ^ 2) ^ 4 by ring,
    show I ^ 9 = (I ^ 2) ^ 4 * I by ring, show I ^ 10 = (I ^ 2) ^ 5 by ring,
    show I ^ 11 = (I ^ 2) ^ 5 * I by ring, show I ^ 12 = (I ^ 2) ^ 6 by ring,
    show I ^ 13 = (I ^ 2) ^ 6 * I by ring, show I ^ 14 = (I ^ 2) ^ 7 by ring,
    show I ^ 15 = (I ^ 2) ^ 7 * I by ring, i2]
  ring

/-- The real cosine and sine at `t` with `|t| ≤ 1` lie within `|t| ^ 16 * 17 / (16! * 16)` of their series to the
power 15. -/
theorem trig_taylor (t : ℝ) (ht : |t| ≤ 1) :
    |Real.cos t - (1 - t ^ 2 / 2 + t ^ 4 / 24 - t ^ 6 / 720 + t ^ 8 / 40320 - t ^ 10 / 3628800 + t ^ 12 / 479001600 -
        t ^ 14 / 87178291200)| ≤ |t| ^ 16 * ((Nat.succ 16 : ℝ) / ((Nat.factorial 16 : ℝ) * (16 : ℕ))) ∧
      |Real.sin t - (t - t ^ 3 / 6 + t ^ 5 / 120 - t ^ 7 / 5040 + t ^ 9 / 362880 - t ^ 11 / 39916800 +
        t ^ 13 / 6227020800 - t ^ 15 / 1307674368000)| ≤
          |t| ^ 16 * ((Nat.succ 16 : ℝ) / ((Nat.factorial 16 : ℝ) * (16 : ℕ))) := by
  have nx : ‖(t : ℂ) * I‖ = |t| := by simp
  have h := Complex.exp_bound (x := (t : ℂ) * I) (by rw [nx]; exact ht) (n := 16) (by norm_num)
  rw [exp_series_split, nx] at h
  have hre := Complex.abs_re_le_norm (exp ((t : ℂ) * I) -
    ((((1 - t ^ 2 / 2 + t ^ 4 / 24 - t ^ 6 / 720 + t ^ 8 / 40320 - t ^ 10 / 3628800 + t ^ 12 / 479001600 -
      t ^ 14 / 87178291200 : ℝ) : ℂ)) + (((t - t ^ 3 / 6 + t ^ 5 / 120 - t ^ 7 / 5040 + t ^ 9 / 362880 -
      t ^ 11 / 39916800 + t ^ 13 / 6227020800 - t ^ 15 / 1307674368000 : ℝ) : ℂ)) * I))
  have him := Complex.abs_im_le_norm (exp ((t : ℂ) * I) -
    ((((1 - t ^ 2 / 2 + t ^ 4 / 24 - t ^ 6 / 720 + t ^ 8 / 40320 - t ^ 10 / 3628800 + t ^ 12 / 479001600 -
      t ^ 14 / 87178291200 : ℝ) : ℂ)) + (((t - t ^ 3 / 6 + t ^ 5 / 120 - t ^ 7 / 5040 + t ^ 9 / 362880 -
      t ^ 11 / 39916800 + t ^ 13 / 6227020800 - t ^ 15 / 1307674368000 : ℝ) : ℂ)) * I))
  rw [Complex.sub_re, Complex.exp_ofReal_mul_I_re, Complex.add_re, Complex.ofReal_re, Complex.re_ofReal_mul,
    Complex.I_re, mul_zero, add_zero] at hre
  rw [Complex.sub_im, Complex.exp_ofReal_mul_I_im, Complex.add_im, Complex.ofReal_im, Complex.im_ofReal_mul,
    Complex.I_im, mul_one, zero_add] at him
  exact ⟨le_trans hre h, le_trans him h⟩

/-- One step of Horner's rule at bits `x` within `2 ^ -53` of `X`, with `|X| ≤ 13 / 20`. A sum within `20 * 2 ^ -53`
of `T`, with `|T| ≤ 2`, and a coefficient within `2 ^ -53` of `C`, with `|C| ≤ 1 / 2`, give a step within
`20 * 2 ^ -53` of `T * X + C`. That value is at most 2 in size. -/
theorem horner_wide (x s c : Nat) (fx : binary64.finite x = true) (fs : binary64.finite s = true)
    (fc : binary64.finite c = true) (X T C : ℝ) (hX : |X| ≤ 13 / 20)
    (hx : |(binary64.value x : ℝ) - X| ≤ 1 / 2 ^ 53) (hT : |T| ≤ 2)
    (hs : |(binary64.value s : ℝ) - T| ≤ 20 / 2 ^ 53) (hC : |C| ≤ 1 / 2)
    (hc : |(binary64.value c : ℝ) - C| ≤ 1 / 2 ^ 53) :
    binary64.finite (Functions.horner x s c) = true ∧ Functions.horner x s c < 2 ^ 64 ∧ |T * X + C| ≤ 2 ∧
      |(binary64.value (Functions.horner x s c) : ℝ) - (T * X + C)| ≤ 20 / 2 ^ 53 := by
  have tiny := ExpBound.tiny_le
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have g : (2 : ℝ) ≤ 2 ^ (1023 : ℤ) := by
    calc (2 : ℝ) = 2 ^ (1 : ℤ) := by norm_num
      _ ≤ 2 ^ (1023 : ℤ) := zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  have sabs : |(binary64.value s : ℝ)| ≤ 2 + 20 / 2 ^ 53 := by
    have := abs_sub_abs_le_abs_sub (binary64.value s : ℝ) T
    linarith
  have xabs : |(binary64.value x : ℝ)| ≤ 13 / 20 + 1 / 2 ^ 53 := by
    have := abs_sub_abs_le_abs_sub (binary64.value x : ℝ) X
    linarith
  have P : |(binary64.value s : ℝ) * (binary64.value x : ℝ)| ≤ (2 + 20 / 2 ^ 53) * (13 / 20 + 1 / 2 ^ 53) := by
    rw [abs_mul]
    exact mul_le_mul sabs xabs (abs_nonneg _) (by positivity)
  have D : |(binary64.value s : ℝ) * (binary64.value x : ℝ) - T * X| ≤
      20 / 2 ^ 53 * (13 / 20 + 1 / 2 ^ 53) + 2 * (1 / 2 ^ 53) := by
    have e : (binary64.value s : ℝ) * (binary64.value x : ℝ) - T * X =
        ((binary64.value s : ℝ) - T) * (binary64.value x : ℝ) + T * ((binary64.value x : ℝ) - X) := by ring
    rw [e]
    have := abs_add_le (((binary64.value s : ℝ) - T) * (binary64.value x : ℝ)) (T * ((binary64.value x : ℝ) - X))
    have h1 : |((binary64.value s : ℝ) - T) * (binary64.value x : ℝ)| ≤ 20 / 2 ^ 53 * (13 / 20 + 1 / 2 ^ 53) := by
      rw [abs_mul]
      exact mul_le_mul hs xabs (abs_nonneg _) (by positivity)
    have h2 : |T * ((binary64.value x : ℝ) - X)| ≤ 2 * (1 / 2 ^ 53) := by
      rw [abs_mul]
      exact mul_le_mul hT hx (abs_nonneg _) (by norm_num)
    linarith
  have TX : |T * X| ≤ 2 * (13 / 20) := by
    rw [abs_mul]
    exact mul_le_mul hT hX (abs_nonneg _) (by norm_num)
  have B : |T * X + C| ≤ 2 := by
    have := abs_add_le (T * X) C
    linarith
  obtain ⟨mf, mb, me⟩ := Absolute.mul_abs s x fs fx (le_trans P (le_trans (by norm_num) g))
  rw [u] at me
  have me' : |(binary64.value (Functions.mul s x) : ℝ) - (binary64.value s : ℝ) * (binary64.value x : ℝ)| ≤
      (2 + 20 / 2 ^ 53) * (13 / 20 + 1 / 2 ^ 53) * (1 / 2 ^ 53) + 1 / 2 ^ 60 := by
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

/-- `neg (div one (lit q))` of a whole `q = k` from 2 to below `2 ^ 53` gives finite bits within `2 ^ -53` of
`-1 / k`. -/
theorem neg_recip_facts (q : Rat) (k : Nat) (hq : q = k) (hk : 2 ≤ k) (hk53 : k < 2 ^ 53) :
    binary64.finite (Functions.neg (Functions.div Functions.one (Functions.lit q))) = true ∧
      Functions.neg (Functions.div Functions.one (Functions.lit q)) < 2 ^ 64 ∧
      |(binary64.value (Functions.neg (Functions.div Functions.one (Functions.lit q))) : ℝ) - -(1 / (k : ℝ))| ≤
        1 / 2 ^ 53 := by
  obtain ⟨f, b, e⟩ := ExpBound.recip_facts q k hq hk hk53
  obtain ⟨nf, -, nv, nb⟩ := Floor.neg_facts _ b f
  refine ⟨nf, nb, ?_⟩
  unfold Functions.neg
  rw [nv, Rat.cast_neg, show -(binary64.value (Functions.div Functions.one (Functions.lit q)) : ℝ) - -(1 / (k : ℝ)) =
    -((binary64.value (Functions.div Functions.one (Functions.lit q)) : ℝ) - 1 / (k : ℝ)) by ring, abs_neg]
  exact e

/-- The sum of `arith_sin`'s series by Horner's rule at the square `y`, with exact coefficients. -/
noncomputable def sinSum (y : ℝ) : ℝ :=
  ((((1 / 6227020800 * y - 1 / 39916800) * y + 1 / 362880) * y - 1 / 5040) * y + 1 / 120) * y - 1 / 6

/-- The sum of `arith_cos`'s series by Horner's rule at the square `y`, with exact coefficients. -/
noncomputable def cosSum (y : ℝ) : ℝ :=
  (((((-1 / 87178291200 * y + 1 / 479001600) * y - 1 / 3628800) * y + 1 / 40320) * y - 1 / 720) * y + 1 / 24) * y -
    1 / 2

/-- The sine at `t` with `|t| ≤ 4 / 5` lies within `3 * 2 ^ -46` of `t + t * t ^ 2 * sinSum (t ^ 2)`. -/
theorem sin_series_near (t : ℝ) (ht : |t| ≤ 4 / 5) :
    |Real.sin t - (t + t * (t * t) * sinSum (t * t))| ≤ 3 / 2 ^ 46 := by
  obtain ⟨-, hs⟩ := trig_taylor t (le_trans ht (by norm_num))
  have e : t + t * (t * t) * sinSum (t * t) = t - t ^ 3 / 6 + t ^ 5 / 120 - t ^ 7 / 5040 + t ^ 9 / 362880 -
      t ^ 11 / 39916800 + t ^ 13 / 6227020800 := by
    unfold sinSum
    ring
  rw [e]
  have p15 : |t| ^ 15 ≤ (4 / 5) ^ 15 := pow_le_pow_left₀ (abs_nonneg t) ht 15
  have p16 : |t| ^ 16 ≤ (4 / 5) ^ 16 := pow_le_pow_left₀ (abs_nonneg t) ht 16
  have q15 : |t ^ 15 / 1307674368000| ≤ (4 / 5) ^ 15 / 1307674368000 := by
    rw [abs_div, abs_pow, abs_of_pos (by norm_num : (0 : ℝ) < 1307674368000)]
    exact div_le_div_of_nonneg_right p15 (by norm_num)
  have r16 : |t| ^ 16 * ((Nat.succ 16 : ℝ) / ((Nat.factorial 16 : ℝ) * (16 : ℕ))) ≤
      (4 / 5) ^ 16 * ((Nat.succ 16 : ℝ) / ((Nat.factorial 16 : ℝ) * (16 : ℕ))) :=
    mul_le_mul_of_nonneg_right p16 (by positivity)
  have tot : (4 / 5 : ℝ) ^ 15 / 1307674368000 + (4 / 5) ^ 16 * ((Nat.succ 16 : ℝ) /
      ((Nat.factorial 16 : ℝ) * (16 : ℕ))) ≤ 3 / 2 ^ 46 := by
    norm_num [Nat.factorial]
  have := abs_add_le (Real.sin t - (t - t ^ 3 / 6 + t ^ 5 / 120 - t ^ 7 / 5040 + t ^ 9 / 362880 -
      t ^ 11 / 39916800 + t ^ 13 / 6227020800 - t ^ 15 / 1307674368000)) (-(t ^ 15 / 1307674368000))
  rw [abs_neg] at this
  have e2 : Real.sin t - (t - t ^ 3 / 6 + t ^ 5 / 120 - t ^ 7 / 5040 + t ^ 9 / 362880 -
      t ^ 11 / 39916800 + t ^ 13 / 6227020800 - t ^ 15 / 1307674368000) + -(t ^ 15 / 1307674368000) =
      Real.sin t - (t - t ^ 3 / 6 + t ^ 5 / 120 - t ^ 7 / 5040 + t ^ 9 / 362880 -
      t ^ 11 / 39916800 + t ^ 13 / 6227020800) := by ring
  rw [e2] at this
  linarith

/-- The cosine at `t` with `|t| ≤ 4 / 5` lies within `2 ^ -49` of `1 + t ^ 2 * cosSum (t ^ 2)`. -/
theorem cos_series_near (t : ℝ) (ht : |t| ≤ 4 / 5) :
    |Real.cos t - (1 + t * t * cosSum (t * t))| ≤ 1 / 2 ^ 49 := by
  obtain ⟨hc, -⟩ := trig_taylor t (le_trans ht (by norm_num))
  have e : 1 + t * t * cosSum (t * t) = 1 - t ^ 2 / 2 + t ^ 4 / 24 - t ^ 6 / 720 + t ^ 8 / 40320 -
      t ^ 10 / 3628800 + t ^ 12 / 479001600 - t ^ 14 / 87178291200 := by
    unfold cosSum
    ring
  rw [e]
  have p16 : |t| ^ 16 ≤ (4 / 5) ^ 16 := pow_le_pow_left₀ (abs_nonneg t) ht 16
  have r16 : |t| ^ 16 * ((Nat.succ 16 : ℝ) / ((Nat.factorial 16 : ℝ) * (16 : ℕ))) ≤
      (4 / 5) ^ 16 * ((Nat.succ 16 : ℝ) / ((Nat.factorial 16 : ℝ) * (16 : ℕ))) :=
    mul_le_mul_of_nonneg_right p16 (by positivity)
  have tot : (4 / 5 : ℝ) ^ 16 * ((Nat.succ 16 : ℝ) / ((Nat.factorial 16 : ℝ) * (16 : ℕ))) ≤ 1 / 2 ^ 49 := by
    norm_num [Nat.factorial]
  linarith

/-- A layer of Horner's rule at `y` from 0 to 1: `|a * y - c|` is at most a bound on `|a|`, plus `|c|`. -/
theorem layer (a y c B : ℝ) (y0 : 0 ≤ y) (y1 : y ≤ 1) (ha : |a| ≤ B) : |a * y - c| ≤ B + |c| := by
  have m : |a * y| ≤ |a| := by
    rw [abs_mul, abs_of_nonneg y0]
    exact mul_le_of_le_one_right (abs_nonneg _) y1
  have := abs_sub (a * y) c
  linarith

/-- At `y` from 0 to 1, `sinSum y` is at most `1 / 5` in size, and `cosSum y` at most `3 / 5`. -/
theorem sums_small (y : ℝ) (y0 : 0 ≤ y) (y1 : y ≤ 1) : |sinSum y| ≤ 1 / 5 ∧ |cosSum y| ≤ 3 / 5 := by
  unfold sinSum cosSum
  constructor
  · have l1 := layer (1 / 6227020800) y (1 / 39916800) _ y0 y1 (le_refl _)
    have l2 := layer _ y (-(1 / 362880)) _ y0 y1 l1
    rw [sub_neg_eq_add] at l2
    have l3 := layer _ y (1 / 5040) _ y0 y1 l2
    have l4 := layer _ y (-(1 / 120)) _ y0 y1 l3
    rw [sub_neg_eq_add] at l4
    have l5 := layer _ y (1 / 6) _ y0 y1 l4
    refine le_trans l5 ?_
    norm_num [abs_div]
  · have l1 := layer (-1 / 87178291200) y (-(1 / 479001600)) _ y0 y1 (le_refl _)
    rw [sub_neg_eq_add] at l1
    have l2 := layer _ y (1 / 3628800) _ y0 y1 l1
    have l3 := layer _ y (-(1 / 40320)) _ y0 y1 l2
    rw [sub_neg_eq_add] at l3
    have l4 := layer _ y (1 / 720) _ y0 y1 l3
    have l5 := layer _ y (-(1 / 24)) _ y0 y1 l4
    rw [sub_neg_eq_add] at l5
    have l6 := layer _ y (1 / 2) _ y0 y1 l5
    refine le_trans l6 ?_
    norm_num [abs_div]

/-- The tail of `arith_sin`'s series on rounded values. The square `X`, the sum `σ` and the three roundings after it
give `r` within `12 * 2 ^ -53` of `t + t * t ^ 2 * sinSum (t ^ 2)`. -/
theorem sin_small_real (t X σ p1 p2 r η : ℝ) (ht : |t| ≤ 4 / 5) (η0 : 0 ≤ η) (η1 : η ≤ 1 / 2 ^ 60)
    (hX : |X - t * t| ≤ 1 / 2 ^ 53) (hσ : |σ - sinSum (t * t)| ≤ 20 / 2 ^ 53)
    (hp1 : |p1 - t * X| ≤ |t * X| * (1 / 2 ^ 53) + η) (hp2 : |p2 - p1 * σ| ≤ |p1 * σ| * (1 / 2 ^ 53) + η)
    (hr : |r - (t + p2)| ≤ |t + p2| * (1 / 2 ^ 53) + η) :
    |r - (t + t * (t * t) * sinSum (t * t))| ≤ 12 / 2 ^ 53 := by
  have y0 : 0 ≤ t * t := mul_self_nonneg t
  have y1 : t * t ≤ 16 / 25 := by
    have := mul_le_mul ht ht (abs_nonneg t) (by norm_num)
    rw [← abs_mul, abs_of_nonneg y0] at this
    linarith
  have S := (sums_small (t * t) y0 (by linarith)).1
  generalize sinSum (t * t) = Sv at S hσ ⊢
  have σabs : |σ| ≤ 1 / 5 + 20 / 2 ^ 53 := by
    have := abs_sub_abs_le_abs_sub σ Sv
    linarith
  have Xabs : |X| ≤ 16 / 25 + 1 / 2 ^ 53 := by
    have := abs_sub_abs_le_abs_sub X (t * t)
    rw [abs_of_nonneg y0] at this
    linarith
  have tX : |t * X| ≤ 4 / 5 * (16 / 25 + 1 / 2 ^ 53) := by
    rw [abs_mul]
    exact mul_le_mul ht Xabs (abs_nonneg _) (by norm_num)
  have d1 : |p1 - t * (t * t)| ≤ 4 / 5 * (16 / 25 + 1 / 2 ^ 53) * (1 / 2 ^ 53) + η + 4 / 5 * (1 / 2 ^ 53) := by
    have e : p1 - t * (t * t) = (p1 - t * X) + t * (X - t * t) := by ring
    rw [e]
    have := abs_add_le (p1 - t * X) (t * (X - t * t))
    have h2 : |t * (X - t * t)| ≤ 4 / 5 * (1 / 2 ^ 53) := by
      rw [abs_mul]
      exact mul_le_mul ht hX (abs_nonneg _) (by norm_num)
    have := mul_le_mul_of_nonneg_right tX (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  have t3 : |t * (t * t)| ≤ 4 / 5 * (16 / 25) := by
    rw [abs_mul, abs_of_nonneg y0]
    exact mul_le_mul ht y1 y0 (by norm_num)
  have p1abs : |p1| ≤ 53 / 100 := by
    have := abs_sub_abs_le_abs_sub p1 (t * (t * t))
    linarith
  have d2 : |p1 * σ - t * (t * t) * Sv| ≤
      (4 / 5 * (16 / 25 + 1 / 2 ^ 53) * (1 / 2 ^ 53) + η + 4 / 5 * (1 / 2 ^ 53)) * (1 / 5 + 20 / 2 ^ 53) +
        4 / 5 * (16 / 25) * (20 / 2 ^ 53) := by
    have e : p1 * σ - t * (t * t) * Sv = (p1 - t * (t * t)) * σ + t * (t * t) * (σ - Sv) := by ring
    rw [e]
    have := abs_add_le ((p1 - t * (t * t)) * σ) (t * (t * t) * (σ - Sv))
    have h1 : |(p1 - t * (t * t)) * σ| ≤
        (4 / 5 * (16 / 25 + 1 / 2 ^ 53) * (1 / 2 ^ 53) + η + 4 / 5 * (1 / 2 ^ 53)) * (1 / 5 + 20 / 2 ^ 53) := by
      rw [abs_mul]
      exact mul_le_mul d1 σabs (abs_nonneg _) (by linarith)
    have h2 : |t * (t * t) * (σ - Sv)| ≤ 4 / 5 * (16 / 25) * (20 / 2 ^ 53) := by
      rw [abs_mul]
      exact mul_le_mul t3 hσ (abs_nonneg _) (by norm_num)
    linarith
  have pσ : |p1 * σ| ≤ 53 / 100 * (1 / 5 + 20 / 2 ^ 53) := by
    rw [abs_mul]
    exact mul_le_mul p1abs σabs (abs_nonneg _) (by norm_num)
  have tp2 : |t + p2| ≤ 1 := by
    have := abs_add_le t p2
    have := abs_sub_abs_le_abs_sub p2 (p1 * σ)
    have := mul_le_mul_of_nonneg_right pσ (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  have e : r - (t + t * (t * t) * Sv) = (r - (t + p2)) + (p2 - p1 * σ) + (p1 * σ - t * (t * t) * Sv) := by ring
  rw [e]
  have := abs_add_three (r - (t + p2)) (p2 - p1 * σ) (p1 * σ - t * (t * t) * Sv)
  have := mul_le_mul_of_nonneg_right tp2 (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
  have := mul_le_mul_of_nonneg_right pσ (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
  have := abs_nonneg η
  nlinarith

/-- The tail of `arith_cos`'s series on rounded values. The square `X`, the sum `σ` and the two roundings after it
give `r` within `2 ^ -49` of `1 + t ^ 2 * cosSum (t ^ 2)`. -/
theorem cos_small_real (t X σ p r η : ℝ) (ht : |t| ≤ 4 / 5) (η1 : η ≤ 1 / 2 ^ 60)
    (hX : |X - t * t| ≤ 1 / 2 ^ 53) (hσ : |σ - cosSum (t * t)| ≤ 20 / 2 ^ 53)
    (hp : |p - X * σ| ≤ |X * σ| * (1 / 2 ^ 53) + η) (hr : |r - (1 + p)| ≤ |1 + p| * (1 / 2 ^ 53) + η) :
    |r - (1 + t * t * cosSum (t * t))| ≤ 1 / 2 ^ 49 := by
  have y0 : 0 ≤ t * t := mul_self_nonneg t
  have y1 : t * t ≤ 16 / 25 := by
    have := mul_le_mul ht ht (abs_nonneg t) (by norm_num)
    rw [← abs_mul, abs_of_nonneg y0] at this
    linarith
  have C := (sums_small (t * t) y0 (by linarith)).2
  generalize cosSum (t * t) = Cv at C hσ ⊢
  have σabs : |σ| ≤ 3 / 5 + 20 / 2 ^ 53 := by
    have := abs_sub_abs_le_abs_sub σ Cv
    linarith
  have Xabs : |X| ≤ 16 / 25 + 1 / 2 ^ 53 := by
    have := abs_sub_abs_le_abs_sub X (t * t)
    rw [abs_of_nonneg y0] at this
    linarith
  have d : |X * σ - t * t * Cv| ≤ 1 / 2 ^ 53 * (3 / 5 + 20 / 2 ^ 53) + 16 / 25 * (20 / 2 ^ 53) := by
    have e : X * σ - t * t * Cv = (X - t * t) * σ + t * t * (σ - Cv) := by ring
    rw [e]
    have := abs_add_le ((X - t * t) * σ) (t * t * (σ - Cv))
    have h1 : |(X - t * t) * σ| ≤ 1 / 2 ^ 53 * (3 / 5 + 20 / 2 ^ 53) := by
      rw [abs_mul]
      exact mul_le_mul hX σabs (abs_nonneg _) (by positivity)
    have h2 : |t * t * (σ - Cv)| ≤ 16 / 25 * (20 / 2 ^ 53) := by
      rw [abs_mul, abs_of_nonneg y0]
      exact mul_le_mul y1 hσ (abs_nonneg _) (by norm_num)
    linarith
  have Xσ : |X * σ| ≤ (16 / 25 + 1 / 2 ^ 53) * (3 / 5 + 20 / 2 ^ 53) := by
    rw [abs_mul]
    exact mul_le_mul Xabs σabs (abs_nonneg _) (by positivity)
  have p1 : |1 + p| ≤ 3 / 2 := by
    have := abs_add_le 1 p
    rw [abs_one] at this
    have := abs_sub_abs_le_abs_sub p (X * σ)
    have := mul_le_mul_of_nonneg_right Xσ (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  have e : r - (1 + t * t * Cv) = (r - (1 + p)) + (p - X * σ) + (X * σ - t * t * Cv) := by ring
  rw [e]
  have := abs_add_three (r - (1 + p)) (p - X * σ) (X * σ - t * t * Cv)
  have := mul_le_mul_of_nonneg_right p1 (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
  have := mul_le_mul_of_nonneg_right Xσ (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
  have := abs_nonneg η
  nlinarith

/-- A whole numeral from 2 is at most 2 in size as `1 / k`, and at most `1 / 2` as `-1 / k`. -/
theorem recip_sizes (k : Nat) (hk : 2 ≤ k) : |1 / (k : ℝ)| ≤ 2 ∧ |-(1 / (k : ℝ))| ≤ 1 / 2 ∧ |1 / (k : ℝ)| ≤ 1 / 2 := by
  have k2 : (2 : ℝ) ≤ (k : ℝ) := by exact_mod_cast hk
  have r : |1 / (k : ℝ)| ≤ 1 / 2 := by
    rw [abs_of_pos (by positivity)]
    exact one_div_le_one_div_of_le (by norm_num) k2
  rw [abs_neg]
  exact ⟨le_trans r (by norm_num), r, r⟩

/-- The square of finite bits of `t` with `|t| ≤ 4 / 5` is finite, and lies within `2 ^ -53` of `t * t`. -/
theorem square_facts (s : Nat) (fs : binary64.finite s = true) (ht : |(binary64.value s : ℝ)| ≤ 4 / 5) :
    binary64.finite (Functions.mul s s) = true ∧ Functions.mul s s < 2 ^ 64 ∧
      |(binary64.value (Functions.mul s s) : ℝ) - (binary64.value s : ℝ) * (binary64.value s : ℝ)| ≤ 1 / 2 ^ 53 ∧
      |(binary64.value s : ℝ) * (binary64.value s : ℝ)| ≤ 13 / 20 := by
  have tt : |(binary64.value s : ℝ) * (binary64.value s : ℝ)| ≤ 4 / 5 * (4 / 5) := by
    rw [abs_mul]
    exact mul_le_mul ht ht (abs_nonneg _) (by norm_num)
  obtain ⟨f, b, e⟩ := Absolute.mul_abs s s fs fs (le_trans tt (le_trans (by norm_num) ExpBound.k_le))
  rw [show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num] at e
  refine ⟨f, b, ?_, le_trans tt (by norm_num)⟩
  have := mul_le_mul_of_nonneg_right tt (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
  have := ExpBound.tiny_le
  linarith

/-- `arith_sin`'s series at finite bits of `t` with `|t| ≤ 4 / 5` is finite and below `2 ^ 64`. It lies within
`2 ^ -44` of `sin t`. -/
theorem sin_small (s : Nat) (fs : binary64.finite s = true) (ht : |(binary64.value s : ℝ)| ≤ 4 / 5) :
    binary64.finite (Functions.sinSmall s) = true ∧ Functions.sinSmall s < 2 ^ 64 ∧
      |(binary64.value (Functions.sinSmall s) : ℝ) - Real.sin (binary64.value s : ℝ)| ≤ 1 / 2 ^ 44 := by
  have tiny := ExpBound.tiny_le
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have g : (1 : ℝ) ≤ 2 ^ (1023 : ℤ) := le_trans (by norm_num) ExpBound.k_le
  obtain ⟨qf, -, qe, qa⟩ := square_facts s fs ht
  obtain ⟨f13, -, e13⟩ := ExpBound.recip_facts 6227020800 6227020800 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f11, -, e11⟩ := neg_recip_facts 39916800 39916800 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f9, -, e9⟩ := ExpBound.recip_facts 362880 362880 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f7, -, e7⟩ := neg_recip_facts 5040 5040 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f5, -, e5⟩ := ExpBound.recip_facts 120 120 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f3, -, e3⟩ := neg_recip_facts 6 6 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨g1, -, B1, E1⟩ := horner_wide _ _ _ qf f13 f11 _ _ _ qa qe (recip_sizes _ (by norm_num)).1
    (le_trans e13 (by norm_num)) (recip_sizes _ (by norm_num)).2.1 e11
  obtain ⟨g2, -, B2, E2⟩ := horner_wide _ _ _ qf g1 f9 _ _ _ qa qe B1 E1 (recip_sizes _ (by norm_num)).2.2 e9
  obtain ⟨g3, -, B3, E3⟩ := horner_wide _ _ _ qf g2 f7 _ _ _ qa qe B2 E2 (recip_sizes _ (by norm_num)).2.1 e7
  obtain ⟨g4, -, B4, E4⟩ := horner_wide _ _ _ qf g3 f5 _ _ _ qa qe B3 E3 (recip_sizes _ (by norm_num)).2.2 e5
  obtain ⟨g5, -, B5, E5⟩ := horner_wide _ _ _ qf g4 f3 _ _ _ qa qe B4 E4 (recip_sizes _ (by norm_num)).2.1 e3
  have sv : ((((((1 / ((6227020800 : ℕ) : ℝ)) * ((binary64.value s : ℝ) * (binary64.value s : ℝ)) +
      -(1 / ((39916800 : ℕ) : ℝ))) * ((binary64.value s : ℝ) * (binary64.value s : ℝ)) + 1 / ((362880 : ℕ) : ℝ)) *
      ((binary64.value s : ℝ) * (binary64.value s : ℝ)) + -(1 / ((5040 : ℕ) : ℝ))) *
      ((binary64.value s : ℝ) * (binary64.value s : ℝ)) + 1 / ((120 : ℕ) : ℝ)) *
      ((binary64.value s : ℝ) * (binary64.value s : ℝ)) + -(1 / ((6 : ℕ) : ℝ))) =
      sinSum ((binary64.value s : ℝ) * (binary64.value s : ℝ)) := by
    unfold sinSum
    push_cast
    ring
  rw [sv] at E5
  unfold Functions.sinSmall
  dsimp only
  generalize Functions.horner (Functions.mul s s) (Functions.horner (Functions.mul s s) (Functions.horner
    (Functions.mul s s) (Functions.horner (Functions.mul s s) (Functions.horner (Functions.mul s s)
    (Functions.div Functions.one (Functions.lit 6227020800)) (Functions.neg (Functions.div Functions.one
    (Functions.lit 39916800)))) (Functions.div Functions.one (Functions.lit 362880))) (Functions.neg
    (Functions.div Functions.one (Functions.lit 5040)))) (Functions.div Functions.one (Functions.lit 120)))
    (Functions.neg (Functions.div Functions.one (Functions.lit 6))) = σ at g5 E5
  have σabs : |(binary64.value σ : ℝ)| ≤ 1 := by
    have y0 : 0 ≤ (binary64.value s : ℝ) * (binary64.value s : ℝ) := mul_self_nonneg _
    have := (sums_small _ y0 (le_trans (le_abs_self _) (le_trans qa (by norm_num)))).1
    have := abs_sub_abs_le_abs_sub (binary64.value σ : ℝ) (sinSum ((binary64.value s : ℝ) * (binary64.value s : ℝ)))
    linarith
  have Xabs : |(binary64.value (Functions.mul s s) : ℝ)| ≤ 1 := by
    have := abs_sub_abs_le_abs_sub (binary64.value (Functions.mul s s) : ℝ)
      ((binary64.value s : ℝ) * (binary64.value s : ℝ))
    linarith
  have tX : |(binary64.value s : ℝ) * (binary64.value (Functions.mul s s) : ℝ)| ≤ 1 := by
    rw [abs_mul]
    have := mul_le_mul ht Xabs (abs_nonneg _) (by norm_num)
    linarith
  obtain ⟨p1f, -, p1e⟩ := Absolute.mul_abs _ _ fs qf (le_trans tX g)
  rw [u] at p1e
  have p1abs : |(binary64.value (Functions.mul s (Functions.mul s s)) : ℝ)| ≤ 2 := by
    have := abs_sub_abs_le_abs_sub (binary64.value (Functions.mul s (Functions.mul s s)) : ℝ)
      ((binary64.value s : ℝ) * (binary64.value (Functions.mul s s) : ℝ))
    have := mul_le_mul_of_nonneg_right tX (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  have pσ : |(binary64.value (Functions.mul s (Functions.mul s s)) : ℝ) * (binary64.value σ : ℝ)| ≤ 2 := by
    rw [abs_mul]
    have := mul_le_mul p1abs σabs (abs_nonneg _) (by norm_num)
    linarith
  obtain ⟨p2f, -, p2e⟩ := Absolute.mul_abs _ _ p1f g5 (le_trans pσ (le_trans (by norm_num) ExpBound.k_le))
  rw [u] at p2e
  have p2abs : |(binary64.value (Functions.mul (Functions.mul s (Functions.mul s s)) σ) : ℝ)| ≤ 3 := by
    have := abs_sub_abs_le_abs_sub (binary64.value (Functions.mul (Functions.mul s (Functions.mul s s)) σ) : ℝ)
      ((binary64.value (Functions.mul s (Functions.mul s s)) : ℝ) * (binary64.value σ : ℝ))
    have := mul_le_mul_of_nonneg_right pσ (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  obtain ⟨rf, rb, re⟩ := Absolute.add_abs _ _ fs p2f
    (by
      have := abs_add_le (binary64.value s : ℝ)
        (binary64.value (Functions.mul (Functions.mul s (Functions.mul s s)) σ) : ℝ)
      exact le_trans this (le_trans (by linarith) ExpBound.k_le))
  rw [u] at re
  refine ⟨rf, rb, ?_⟩
  have A := sin_small_real _ _ _ _ _ _ _ ht (by positivity) tiny qe E5 p1e p2e re
  have Bn := sin_series_near _ ht
  have := abs_sub_le (binary64.value (Functions.add s (Functions.mul (Functions.mul s (Functions.mul s s)) σ)) : ℝ)
    ((binary64.value s : ℝ) + (binary64.value s : ℝ) * ((binary64.value s : ℝ) * (binary64.value s : ℝ)) *
      sinSum ((binary64.value s : ℝ) * (binary64.value s : ℝ))) (Real.sin (binary64.value s : ℝ))
  rw [abs_sub_comm (Real.sin (binary64.value s : ℝ))] at Bn
  linarith

/-- `arith_cos`'s series at finite bits of `t` with `|t| ≤ 4 / 5` is finite and below `2 ^ 64`. It lies within
`2 ^ -48` of `cos t`. -/
theorem cos_small (s : Nat) (fs : binary64.finite s = true) (ht : |(binary64.value s : ℝ)| ≤ 4 / 5) :
    binary64.finite (Functions.cosSmall s) = true ∧ Functions.cosSmall s < 2 ^ 64 ∧
      |(binary64.value (Functions.cosSmall s) : ℝ) - Real.cos (binary64.value s : ℝ)| ≤ 1 / 2 ^ 48 := by
  have tiny := ExpBound.tiny_le
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have g : (1 : ℝ) ≤ 2 ^ (1023 : ℤ) := le_trans (by norm_num) ExpBound.k_le
  obtain ⟨qf, -, qe, qa⟩ := square_facts s fs ht
  -- the first coefficient, `-1 / 14!`
  obtain ⟨mf, -, mv, -⟩ := round_exact true 1 0 (by decide) (by decide) (by decide) (by decide)
  obtain ⟨kf, -, kv, -⟩ := round_exact false 87178291200 0 (by decide) (by decide) (by decide) (by decide)
  have e1 : signOf true * ((1 : Nat) : Rat) * pow2 0 = -1 := by norm_num [signOf, pow2]
  have e2 : signOf false * ((87178291200 : Nat) : Rat) * pow2 0 = 87178291200 := by norm_num [signOf, pow2]
  rw [e1] at mf mv
  rw [e2] at kf kv
  have kR : (binary64.value (binary64.round 87178291200) : ℝ) = 87178291200 := by rw [kv]; norm_num
  have mR : (binary64.value (binary64.round (-1)) : ℝ) = -1 := by rw [mv]; norm_num
  obtain ⟨f14, -, e14⟩ := Absolute.div_abs _ _ mf kf (by rw [kv]; norm_num)
    (by rw [mR, kR]; exact le_trans (by norm_num) g)
  rw [mR, kR, u] at e14
  have e14' : |(binary64.value (Functions.div (Functions.lit (-1)) (Functions.lit 87178291200)) : ℝ) -
      -1 / 87178291200| ≤ 20 / 2 ^ 53 := by
    unfold Functions.lit
    refine le_trans e14 ?_
    have a : |(-1 : ℝ) / 87178291200| * (1 / 2 ^ 53) ≤ 1 / 2 ^ 53 := by norm_num [abs_div]
    linarith
  obtain ⟨f12, -, e12⟩ := ExpBound.recip_facts 479001600 479001600 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f10, -, e10⟩ := neg_recip_facts 3628800 3628800 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f8, -, e8⟩ := ExpBound.recip_facts 40320 40320 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f6, -, e6⟩ := neg_recip_facts 720 720 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨f4, -, e4⟩ := ExpBound.recip_facts 24 24 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨hf, hv, hb⟩ := Round.half_facts
  obtain ⟨nf, -, nv, -⟩ := Floor.neg_facts _ hb hf
  have e2' : |(binary64.value (Functions.neg Functions.half) : ℝ) - -(1 / 2)| ≤ 1 / 2 ^ 53 := by
    unfold Functions.neg
    rw [nv, hv]
    norm_num
  have f14' : binary64.finite (Functions.div (Functions.lit (-1)) (Functions.lit 87178291200)) = true := f14
  obtain ⟨g1, -, B1, E1⟩ := horner_wide _ _ _ qf f14' f12 _ (-1 / 87178291200) _ qa qe (by norm_num) e14'
    (recip_sizes _ (by norm_num)).2.2 e12
  obtain ⟨g2, -, B2, E2⟩ := horner_wide _ _ _ qf g1 f10 _ _ _ qa qe B1 E1 (recip_sizes _ (by norm_num)).2.1 e10
  obtain ⟨g3, -, B3, E3⟩ := horner_wide _ _ _ qf g2 f8 _ _ _ qa qe B2 E2 (recip_sizes _ (by norm_num)).2.2 e8
  obtain ⟨g4, -, B4, E4⟩ := horner_wide _ _ _ qf g3 f6 _ _ _ qa qe B3 E3 (recip_sizes _ (by norm_num)).2.1 e6
  obtain ⟨g5, -, B5, E5⟩ := horner_wide _ _ _ qf g4 f4 _ _ _ qa qe B4 E4 (recip_sizes _ (by norm_num)).2.2 e4
  have nf' : binary64.finite (Functions.neg Functions.half) = true := nf
  obtain ⟨g6, -, B6, E6⟩ := horner_wide _ _ _ qf g5 nf' _ _ _ qa qe B5 E5 (by norm_num) e2'
  have cv : (((((-1 / 87178291200 * ((binary64.value s : ℝ) * (binary64.value s : ℝ)) +
      1 / ((479001600 : ℕ) : ℝ)) * ((binary64.value s : ℝ) * (binary64.value s : ℝ)) +
      -(1 / ((3628800 : ℕ) : ℝ))) * ((binary64.value s : ℝ) * (binary64.value s : ℝ)) + 1 / ((40320 : ℕ) : ℝ)) *
      ((binary64.value s : ℝ) * (binary64.value s : ℝ)) + -(1 / ((720 : ℕ) : ℝ))) *
      ((binary64.value s : ℝ) * (binary64.value s : ℝ)) + 1 / ((24 : ℕ) : ℝ)) *
      ((binary64.value s : ℝ) * (binary64.value s : ℝ)) + -(1 / 2) =
      cosSum ((binary64.value s : ℝ) * (binary64.value s : ℝ)) := by
    unfold cosSum
    push_cast
    ring
  rw [cv] at E6
  unfold Functions.cosSmall
  dsimp only
  generalize Functions.horner (Functions.mul s s) (Functions.horner (Functions.mul s s) (Functions.horner
    (Functions.mul s s) (Functions.horner (Functions.mul s s) (Functions.horner (Functions.mul s s) (Functions.horner
    (Functions.mul s s) (Functions.div (Functions.lit (-1)) (Functions.lit 87178291200)) (Functions.div
    Functions.one (Functions.lit 479001600))) (Functions.neg (Functions.div Functions.one (Functions.lit 3628800))))
    (Functions.div Functions.one (Functions.lit 40320))) (Functions.neg (Functions.div Functions.one
    (Functions.lit 720)))) (Functions.div Functions.one (Functions.lit 24))) (Functions.neg Functions.half) = σ
    at g6 E6
  have σabs : |(binary64.value σ : ℝ)| ≤ 1 := by
    have y0 : 0 ≤ (binary64.value s : ℝ) * (binary64.value s : ℝ) := mul_self_nonneg _
    have := (sums_small _ y0 (le_trans (le_abs_self _) (le_trans qa (by norm_num)))).2
    have := abs_sub_abs_le_abs_sub (binary64.value σ : ℝ) (cosSum ((binary64.value s : ℝ) * (binary64.value s : ℝ)))
    linarith
  have Xabs : |(binary64.value (Functions.mul s s) : ℝ)| ≤ 1 := by
    have := abs_sub_abs_le_abs_sub (binary64.value (Functions.mul s s) : ℝ)
      ((binary64.value s : ℝ) * (binary64.value s : ℝ))
    linarith
  have Xσ : |(binary64.value (Functions.mul s s) : ℝ) * (binary64.value σ : ℝ)| ≤ 1 := by
    rw [abs_mul]
    have := mul_le_mul Xabs σabs (abs_nonneg _) (by norm_num)
    linarith
  obtain ⟨pf, -, pe⟩ := Absolute.mul_abs _ _ qf g6 (le_trans Xσ g)
  rw [u] at pe
  have pabs : |(binary64.value (Functions.mul (Functions.mul s s) σ) : ℝ)| ≤ 2 := by
    have := abs_sub_abs_le_abs_sub (binary64.value (Functions.mul (Functions.mul s s) σ) : ℝ)
      ((binary64.value (Functions.mul s s) : ℝ) * (binary64.value σ : ℝ))
    have := mul_le_mul_of_nonneg_right Xσ (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  obtain ⟨onef, -, onev, -⟩ := Floor.one_facts
  have oneR : (binary64.value Functions.one : ℝ) = 1 := by rw [onev]; norm_num
  obtain ⟨rf, rb, re⟩ := Absolute.add_abs _ _ onef pf
    (by
      rw [oneR]
      have := abs_add_le 1 (binary64.value (Functions.mul (Functions.mul s s) σ) : ℝ)
      rw [abs_one] at this
      exact le_trans this (le_trans (by linarith) ExpBound.k_le))
  rw [oneR, u] at re
  refine ⟨rf, rb, ?_⟩
  have A := cos_small_real _ _ _ _ _ _ ht tiny qe E6 pe re
  have Bn := cos_series_near _ ht
  have := abs_sub_le (binary64.value (Functions.add Functions.one (Functions.mul (Functions.mul s s) σ)) : ℝ)
    (1 + (binary64.value s : ℝ) * (binary64.value s : ℝ) * cosSum ((binary64.value s : ℝ) * (binary64.value s : ℝ)))
    (Real.cos (binary64.value s : ℝ))
  rw [abs_sub_comm (Real.cos (binary64.value s : ℝ))] at Bn
  linarith

/-- The reduction of `arith_sin` and `arith_cos` on rounded values. `h` stands for a quarter of a turn, and `A` is at
most `2 ^ 40` in size. The count `K` of quarters is at most `2 ^ 40 + 1` in size. The rest `L` is at most `4 / 5` in
size, and lies within `|A| / 2 ^ 52 + 2 ^ -50` of `A - K * h`. -/
theorem reduce_real (A w P K H1 H2 m1 d1 m2 L h η : ℝ) (h0 : 15707963 / 10 ^ 7 ≤ h) (h1 : h ≤ 15707964 / 10 ^ 7)
    (hA : |A| ≤ 2 ^ 40) (η0 : 0 ≤ η) (η1 : η ≤ 1 / 2 ^ 60) (hw : |w - 1 / h| ≤ 1 / 2 ^ 54)
    (hP : |P - A * w| ≤ |A * w| * (1 / 2 ^ 53) + η) (hK : |K - P| ≤ 1 / 2) (hH1 : |H1 - h| ≤ 1 / 2 ^ 53)
    (hH2 : |H2| ≤ 1 / 2 ^ 53) (hH : |H1 + H2 - h| ≤ 1 / 10 ^ 20)
    (hm1 : |m1 - K * H1| ≤ |K * H1| * (1 / 2 ^ 53) + η) (hd1 : |d1 - (A - m1)| ≤ |A - m1| * (1 / 2 ^ 53) + η)
    (hm2 : |m2 - K * H2| ≤ |K * H2| * (1 / 2 ^ 53) + η) (hL : |L - (d1 - m2)| ≤ |d1 - m2| * (1 / 2 ^ 53) + η) :
    |K| ≤ 2 ^ 40 + 1 ∧ |L| ≤ 4 / 5 ∧ |L - (A - K * h)| ≤ |A| / 2 ^ 52 + 1 / 2 ^ 50 := by
  have a0 := abs_nonneg A
  have hpos : 0 < h := by linarith
  have ih : 1 / h ≤ 637 / 1000 := by
    rw [div_le_iff₀ hpos]
    linarith
  have ih0 : 0 < 1 / h := by positivity
  have wabs : |w| ≤ 64 / 100 := by
    have := abs_sub_abs_le_abs_sub w (1 / h)
    rw [abs_of_pos ih0] at this
    linarith
  have Aw : |A * w| ≤ |A| * (64 / 100) := by
    rw [abs_mul]
    exact mul_le_mul_of_nonneg_left wabs a0
  have ediff : |K - A * (1 / h)| ≤ 1 / 2 + |A| * (64 / 100) * (1 / 2 ^ 53) + η + |A| * (1 / 2 ^ 54) := by
    have e : K - A * (1 / h) = (K - P) + (P - A * w) + A * (w - 1 / h) := by ring
    rw [e]
    have := abs_add_three (K - P) (P - A * w) (A * (w - 1 / h))
    have h3 : |A * (w - 1 / h)| ≤ |A| * (1 / 2 ^ 54) := by
      rw [abs_mul]
      exact mul_le_mul_of_nonneg_left hw a0
    have := mul_le_mul_of_nonneg_right Aw (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  generalize hE : 1 / 2 + |A| * (64 / 100) * (1 / 2 ^ 53) + η + |A| * (1 / 2 ^ 54) = E at ediff
  have E0 : 0 ≤ E := by
    rw [← hE]
    positivity
  have Lp : |A - K * h| ≤ E * (15707964 / 10 ^ 7) := by
    have e : A - K * h = -((K - A * (1 / h)) * h) := by
      field_simp
      ring
    rw [e, abs_neg, abs_mul, abs_of_pos hpos]
    exact le_trans (mul_le_mul_of_nonneg_right ediff hpos.le) (mul_le_mul_of_nonneg_left h1 E0)
  have Kb : |K| ≤ |A| + 1 := by
    have := abs_sub_abs_le_abs_sub K (A * (1 / h))
    have : |A * (1 / h)| ≤ |A| * (637 / 1000) := by
      rw [abs_mul, abs_of_pos ih0]
      exact mul_le_mul_of_nonneg_left ih a0
    linarith
  have H1abs : |H1| ≤ 16 / 10 := by
    have := abs_sub_abs_le_abs_sub H1 h
    rw [abs_of_pos hpos] at this
    linarith
  have KH1 : |K * H1| ≤ (|A| + 1) * (16 / 10) := by
    rw [abs_mul]
    exact mul_le_mul Kb H1abs (abs_nonneg _) (by positivity)
  have KH2 : |K * H2| ≤ (|A| + 1) * (1 / 2 ^ 53) := by
    rw [abs_mul]
    exact mul_le_mul Kb hH2 (abs_nonneg _) (by positivity)
  have Kd1 : |K * (h - H1)| ≤ (|A| + 1) * (1 / 2 ^ 53) := by
    rw [abs_mul, abs_sub_comm]
    exact mul_le_mul Kb hH1 (abs_nonneg _) (by positivity)
  have Kd : |K * (h - (H1 + H2))| ≤ (|A| + 1) * (1 / 10 ^ 20) := by
    rw [abs_mul, abs_sub_comm]
    exact mul_le_mul Kb hH (abs_nonneg _) (by positivity)
  have r1 := mul_le_mul_of_nonneg_right KH1 (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
  have r3 := mul_le_mul_of_nonneg_right KH2 (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
  have Am1 : |A - m1| ≤ 1 := by
    have e : A - m1 = (A - K * h) + K * (h - H1) + -(m1 - K * H1) := by ring
    rw [e]
    have := abs_add_three (A - K * h) (K * (h - H1)) (-(m1 - K * H1))
    rw [abs_neg] at this
    linarith
  have r2 := mul_le_mul_of_nonneg_right Am1 (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
  have m2abs : |m2| ≤ (|A| + 1) * (1 / 2 ^ 53) + (|A| + 1) * (1 / 2 ^ 53) * (1 / 2 ^ 53) + η := by
    have := abs_sub_abs_le_abs_sub m2 (K * H2)
    linarith
  have dm : |d1 - m2| ≤ 2 := by
    have e : d1 - m2 = (A - m1) + (d1 - (A - m1)) + -m2 := by ring
    rw [e]
    have := abs_add_three (A - m1) (d1 - (A - m1)) (-m2)
    rw [abs_neg] at this
    linarith
  have r4 := mul_le_mul_of_nonneg_right dm (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
  have D : |L - (A - K * h)| ≤ |A| / 2 ^ 52 + 1 / 2 ^ 50 := by
    have e : L - (A - K * h) = (K * (h - (H1 + H2)) + -(m1 - K * H1) + (d1 - (A - m1))) + -(m2 - K * H2) +
        (L - (d1 - m2)) := by ring
    rw [e]
    have t1 := abs_add_three (K * (h - (H1 + H2))) (-(m1 - K * H1)) (d1 - (A - m1))
    have t2 := abs_add_three (K * (h - (H1 + H2)) + -(m1 - K * H1) + (d1 - (A - m1))) (-(m2 - K * H2))
      (L - (d1 - m2))
    rw [abs_neg] at t1 t2
    linarith
  refine ⟨by linarith, ?_, D⟩
  have := abs_sub_abs_le_abs_sub L (A - K * h)
  rw [← hE] at Lp
  linarith

/-- The bits of `twoOverPi`, `halfPiHigh` and `halfPiLow` are finite and below `2 ^ 64`. They lie near `2 / π`, near
`π / 2`, and near the rest of `π / 2`, and the sum of the last two lies within `10 ^ -20` of `π / 2`. -/
theorem quarter_consts :
    binary64.finite Functions.twoOverPi = true ∧ Functions.twoOverPi < 2 ^ 64 ∧
      |(binary64.value Functions.twoOverPi : ℝ) - 1 / (Real.pi / 2)| ≤ 1 / 2 ^ 54 ∧
      binary64.finite Functions.halfPiHigh = true ∧ Functions.halfPiHigh < 2 ^ 64 ∧
      |(binary64.value Functions.halfPiHigh : ℝ) - Real.pi / 2| ≤ 1 / 2 ^ 53 ∧
      binary64.finite Functions.halfPiLow = true ∧ Functions.halfPiLow < 2 ^ 64 ∧
      |(binary64.value Functions.halfPiLow : ℝ)| ≤ 1 / 2 ^ 53 ∧
      |(binary64.value Functions.halfPiHigh : ℝ) + (binary64.value Functions.halfPiLow : ℝ) - Real.pi / 2| ≤
        1 / 10 ^ 20 ∧
      15707963 / 10 ^ 7 ≤ Real.pi / 2 ∧ Real.pi / 2 ≤ 15707964 / 10 ^ 7 := by
  obtain ⟨wf, wb, wv⟩ := Absolute.lit_value 0.6366197723675814 5734161139222659 (-1) (by norm_num [pow2])
    (by norm_num [pow2]) (by decide) (by decide) (by norm_num [pow2]) (by norm_num [pow2])
  obtain ⟨hf, hb, hv⟩ := Absolute.lit_value 1.5707963267948966 7074237752028440 0 (by norm_num [pow2])
    (by norm_num [pow2]) (by decide) (by decide) (by norm_num [pow2]) (by norm_num [pow2])
  obtain ⟨lf, lb, lv⟩ := Absolute.lit_value 6.123233995736766e-17 4967757600021511 (-54) (by norm_num [pow2])
    (by norm_num [pow2]) (by decide) (by decide) (by norm_num [pow2]) (by norm_num [pow2])
  have wR : (binary64.value Functions.twoOverPi : ℝ) = 5734161139222659 / 2 ^ 53 := by
    unfold Functions.twoOverPi
    rw [wv]
    push_cast [pow2]
    norm_num
  have hR : (binary64.value Functions.halfPiHigh : ℝ) = 7074237752028440 / 2 ^ 52 := by
    unfold Functions.halfPiHigh
    rw [hv]
    push_cast [pow2]
    norm_num
  have lR : (binary64.value Functions.halfPiLow : ℝ) = 4967757600021511 / 2 ^ 106 := by
    unfold Functions.halfPiLow
    rw [lv]
    push_cast [pow2]
    norm_num
  have p1 := Real.pi_gt_d20
  have p2 := Real.pi_lt_d20
  have i1 : 2 / Real.pi < 2 / 3.14159265358979323846 := div_lt_div_of_pos_left (by norm_num) (by norm_num) p1
  have i2 : 2 / 3.14159265358979323847 < 2 / Real.pi := div_lt_div_of_pos_left (by norm_num) (by positivity) p2
  have n1 : (2 : ℝ) / 3.14159265358979323846 ≤ 5734161139222659 / 2 ^ 53 + 1 / 2 ^ 54 := by norm_num
  have n2 : (5734161139222659 : ℝ) / 2 ^ 53 - 1 / 2 ^ 54 ≤ 2 / 3.14159265358979323847 := by norm_num
  rw [wR, hR, lR, one_div_div]
  refine ⟨wf, wb, ?_, hf, hb, ?_, lf, lb, by norm_num, ?_, by linarith, by linarith⟩
  · rw [abs_le]
    constructor <;> linarith
  · rw [abs_le]
    constructor <;> linarith
  · rw [abs_le]
    constructor <;> linarith

/-- The reduction of finite bits of `A` with `|A| ≤ 2 ^ 40`. For a whole count `K` of quarters of a turn, the rest
is finite, below `2 ^ 64` and at most `4 / 5` in size. It lies within `|A| / 2 ^ 52 + 2 ^ -50` of `A - K * π / 2`,
and the two low bits of `K` come back with it. -/
theorem quadrant_facts (a : Nat) (fa : binary64.finite a = true) (hA : |(binary64.value a : ℝ)| ≤ 2 ^ 40) :
    ∃ K : Int, binary64.finite (Functions.quadrant a).1 = true ∧ (Functions.quadrant a).1 < 2 ^ 64 ∧
      (Functions.quadrant a).2 = (K % 4).toNat ∧ |(binary64.value (Functions.quadrant a).1 : ℝ)| ≤ 4 / 5 ∧
      |(binary64.value (Functions.quadrant a).1 : ℝ) - ((binary64.value a : ℝ) - K * (Real.pi / 2))| ≤
        |(binary64.value a : ℝ)| / 2 ^ 52 + 1 / 2 ^ 50 := by
  have tiny := ExpBound.tiny_le
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have g : (2 : ℝ) ^ 50 ≤ 2 ^ (1023 : ℤ) := by
    calc (2 : ℝ) ^ 50 = 2 ^ (50 : ℤ) := by norm_num
      _ ≤ 2 ^ (1023 : ℤ) := zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  have η0 : (0 : ℝ) ≤ 2 ^ (-1075 : ℤ) := by positivity
  obtain ⟨wf, -, hw, h1f, h1b, hH1, h2f, h2b, hH2, hH, q0, q1⟩ := quarter_consts
  have a0 := abs_nonneg (binary64.value a : ℝ)
  have wabs : |(binary64.value Functions.twoOverPi : ℝ)| ≤ 1 := by
    have := abs_sub_abs_le_abs_sub (binary64.value Functions.twoOverPi : ℝ) (1 / (Real.pi / 2))
    have : |1 / (Real.pi / 2)| ≤ 637 / 1000 := by
      rw [abs_of_pos (by positivity : (0 : ℝ) < 1 / (Real.pi / 2)), div_le_iff₀ (by positivity : (0 : ℝ) < Real.pi / 2)]
      linarith
    linarith
  have Aw : |(binary64.value a : ℝ) * (binary64.value Functions.twoOverPi : ℝ)| ≤ 2 ^ 40 := by
    rw [abs_mul]
    have := mul_le_mul hA wabs (abs_nonneg _) (by norm_num)
    linarith
  obtain ⟨pf, pb, pe⟩ := Absolute.mul_abs a _ fa wf (le_trans Aw (le_trans (by norm_num) g))
  rw [u] at pe
  obtain ⟨rf, rv⟩ := Round.round_value _ pb pf
  have nh := ExpBound.nearest_half (Functions.mul a Functions.twoOverPi)
  generalize Round.nearest (binary64.value (Functions.mul a Functions.twoOverPi))
    (binary64.truncate (Functions.mul a Functions.twoOverPi)) = K at rv nh
  have KR : (binary64.value (Functions.round (Functions.mul a Functions.twoOverPi)) : ℝ) = (K : ℝ) := by
    rw [rv]
    push_cast
    ring
  have Kc : |(K : ℝ)| ≤ 2 ^ 41 := by
    have := abs_sub_abs_le_abs_sub (K : ℝ) (binary64.value (Functions.mul a Functions.twoOverPi) : ℝ)
    have := abs_sub_abs_le_abs_sub (binary64.value (Functions.mul a Functions.twoOverPi) : ℝ)
      ((binary64.value a : ℝ) * (binary64.value Functions.twoOverPi : ℝ))
    have := mul_le_mul_of_nonneg_right Aw (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  have H1abs : |(binary64.value Functions.halfPiHigh : ℝ)| ≤ 2 := by
    have := abs_sub_abs_le_abs_sub (binary64.value Functions.halfPiHigh : ℝ) (Real.pi / 2)
    rw [abs_of_pos (by positivity : (0 : ℝ) < Real.pi / 2)] at this
    linarith
  have KH1 : |(K : ℝ) * (binary64.value Functions.halfPiHigh : ℝ)| ≤ 2 ^ 42 := by
    rw [abs_mul]
    have := mul_le_mul Kc H1abs (abs_nonneg _) (by norm_num)
    linarith
  have KH2 : |(K : ℝ) * (binary64.value Functions.halfPiLow : ℝ)| ≤ 1 := by
    rw [abs_mul]
    have := mul_le_mul Kc hH2 (abs_nonneg _) (by norm_num)
    linarith
  obtain ⟨m1f, m1b, m1e⟩ := Absolute.mul_abs _ _ rf h1f (by rw [KR]; exact le_trans KH1 (le_trans (by norm_num) g))
  rw [u, KR] at m1e
  obtain ⟨m2f, m2b, m2e⟩ := Absolute.mul_abs _ _ rf h2f (by rw [KR]; exact le_trans KH2 (le_trans (by norm_num) g))
  rw [u, KR] at m2e
  have m1abs : |(binary64.value (Functions.mul (Functions.round (Functions.mul a Functions.twoOverPi))
      Functions.halfPiHigh) : ℝ)| ≤ 2 ^ 43 := by
    have := abs_sub_abs_le_abs_sub (binary64.value (Functions.mul (Functions.round (Functions.mul a
      Functions.twoOverPi)) Functions.halfPiHigh) : ℝ) ((K : ℝ) * (binary64.value Functions.halfPiHigh : ℝ))
    have := mul_le_mul_of_nonneg_right KH1 (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  have m2abs : |(binary64.value (Functions.mul (Functions.round (Functions.mul a Functions.twoOverPi))
      Functions.halfPiLow) : ℝ)| ≤ 2 := by
    have := abs_sub_abs_le_abs_sub (binary64.value (Functions.mul (Functions.round (Functions.mul a
      Functions.twoOverPi)) Functions.halfPiLow) : ℝ) ((K : ℝ) * (binary64.value Functions.halfPiLow : ℝ))
    have := mul_le_mul_of_nonneg_right KH2 (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  have D1 : |(binary64.value a : ℝ) - (binary64.value (Functions.mul (Functions.round (Functions.mul a
      Functions.twoOverPi)) Functions.halfPiHigh) : ℝ)| ≤ 2 ^ 44 := by
    have := abs_sub (binary64.value a : ℝ) (binary64.value (Functions.mul (Functions.round (Functions.mul a
      Functions.twoOverPi)) Functions.halfPiHigh) : ℝ)
    linarith
  obtain ⟨d1f, -, d1e⟩ := Absolute.sub_abs _ _ fa m1f m1b (le_trans D1 (le_trans (by norm_num) g))
  rw [u] at d1e
  have d1abs : |(binary64.value (Functions.sub a (Functions.mul (Functions.round (Functions.mul a
      Functions.twoOverPi)) Functions.halfPiHigh)) : ℝ)| ≤ 2 ^ 45 := by
    have := abs_sub_abs_le_abs_sub (binary64.value (Functions.sub a (Functions.mul (Functions.round
      (Functions.mul a Functions.twoOverPi)) Functions.halfPiHigh)) : ℝ) ((binary64.value a : ℝ) -
      (binary64.value (Functions.mul (Functions.round (Functions.mul a Functions.twoOverPi))
      Functions.halfPiHigh) : ℝ))
    have := mul_le_mul_of_nonneg_right D1 (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  have D2 : |(binary64.value (Functions.sub a (Functions.mul (Functions.round (Functions.mul a
      Functions.twoOverPi)) Functions.halfPiHigh)) : ℝ) - (binary64.value (Functions.mul (Functions.round
      (Functions.mul a Functions.twoOverPi)) Functions.halfPiLow) : ℝ)| ≤ 2 ^ 46 := by
    have := abs_sub (binary64.value (Functions.sub a (Functions.mul (Functions.round (Functions.mul a
      Functions.twoOverPi)) Functions.halfPiHigh)) : ℝ) (binary64.value (Functions.mul (Functions.round
      (Functions.mul a Functions.twoOverPi)) Functions.halfPiLow) : ℝ)
    linarith
  obtain ⟨Lf, Lb, Le⟩ := Absolute.sub_abs _ _ d1f m2f m2b (le_trans D2 (le_trans (by norm_num) g))
  rw [u] at Le
  have hK : |(K : ℝ) - (binary64.value (Functions.mul a Functions.twoOverPi) : ℝ)| ≤ 1 / 2 := nh
  obtain ⟨Kb, Lsmall, Ld⟩ := reduce_real _ _ _ _ _ _ _ _ _ _ _ _ q0 q1 hA η0 tiny hw pe hK hH1 hH2 hH m1e d1e
    m2e Le
  have Klo : -(2 ^ 63) ≤ K := by
    have : (-(2 ^ 63) : ℝ) ≤ (K : ℝ) := by
      rw [abs_le] at Kb
      linarith
    exact_mod_cast this
  have Khi : K < 2 ^ 63 := by
    have : (K : ℝ) < 2 ^ 63 := by
      rw [abs_le] at Kb
      linarith
    exact_mod_cast this
  have toK : Functions.toLong (Functions.round (Functions.mul a Functions.twoOverPi)) = K :=
    Integer.toLong_int _ K rf rv Klo Khi
  refine ⟨K, Lf, Lb, ?_, Lsmall, Ld⟩
  show (Functions.toLong (Functions.round (Functions.mul a Functions.twoOverPi)) % 4).toNat = (K % 4).toNat
  rw [toK]

/-- The sine and the cosine at `x` plus `K` quarters of a turn, by the two low bits of `K`. -/
theorem quarter_turns (x : ℝ) (K : Int) :
    (K % 4 = 0 → Real.sin (x + K * (Real.pi / 2)) = Real.sin x ∧ Real.cos (x + K * (Real.pi / 2)) = Real.cos x) ∧
      (K % 4 = 1 → Real.sin (x + K * (Real.pi / 2)) = Real.cos x ∧
        Real.cos (x + K * (Real.pi / 2)) = -Real.sin x) ∧
      (K % 4 = 2 → Real.sin (x + K * (Real.pi / 2)) = -Real.sin x ∧
        Real.cos (x + K * (Real.pi / 2)) = -Real.cos x) ∧
      (K % 4 = 3 → Real.sin (x + K * (Real.pi / 2)) = -Real.cos x ∧
        Real.cos (x + K * (Real.pi / 2)) = Real.sin x) := by
  have key : ∀ r : Int, K % 4 = r → Real.sin (x + K * (Real.pi / 2)) = Real.sin (x + r * (Real.pi / 2)) ∧
      Real.cos (x + K * (Real.pi / 2)) = Real.cos (x + r * (Real.pi / 2)) := by
    intro r hr
    have d := Int.emod_add_ediv_mul K 4
    rw [hr] at d
    have c : (K : ℝ) = (r : ℝ) + ((K / 4 : Int) : ℝ) * 4 := by exact_mod_cast d.symm
    have e : x + K * (Real.pi / 2) = x + r * (Real.pi / 2) + ((K / 4 : Int) : ℝ) * (2 * Real.pi) := by
      rw [c]
      ring
    rw [e, Real.sin_add_int_mul_two_pi, Real.cos_add_int_mul_two_pi]
    exact ⟨rfl, rfl⟩
  refine ⟨fun h => ?_, fun h => ?_, fun h => ?_, fun h => ?_⟩ <;> rw [(key _ h).1, (key _ h).2]
  · simp
  · push_cast
    rw [one_mul, Real.sin_add_pi_div_two, Real.cos_add_pi_div_two]
    exact ⟨rfl, rfl⟩
  · push_cast
    rw [show x + 2 * (Real.pi / 2) = x + Real.pi by ring, Real.sin_add_pi, Real.cos_add_pi]
    exact ⟨rfl, rfl⟩
  · push_cast
    rw [show x + 3 * (Real.pi / 2) = x + Real.pi / 2 + Real.pi by ring, Real.sin_add_pi, Real.cos_add_pi,
      Real.sin_add_pi_div_two, Real.cos_add_pi_div_two]
    constructor <;> ring

/-- The bits of `angleMax` are finite and hold `10 ^ 15`. -/
theorem angleMax_facts : binary64.finite Functions.angleMax = true ∧ binary64.value Functions.angleMax = 10 ^ 15 := by
  obtain ⟨f, -, v⟩ := Absolute.lit_value 1.0e15 8000000000000000 49 (by norm_num [pow2]) (by norm_num [pow2])
    (by decide) (by decide) (by norm_num [pow2]) (by norm_num [pow2])
  unfold Functions.angleMax
  refine ⟨f, ?_⟩
  rw [v]
  norm_num [pow2]

/-- The test of `arith_sin`, `arith_cos` and `arith_tan` against `angleMax` is true just where `10 ^ 15 < |A|`. -/
theorem angle_test (a : Nat) (ha : a < 2 ^ 64) (fa : binary64.finite a = true) :
    Functions.gt (Functions.abs a) Functions.angleMax = decide ((10 : ℝ) ^ 15 < |(binary64.value a : ℝ)|) := by
  obtain ⟨mf, mv⟩ := angleMax_facts
  obtain ⟨af, -, av⟩ := RoundEven.abs_value a ha fa
  unfold Functions.gt Format.gt
  rw [Floor.lt_finite _ _ mf af, mv, av]
  have e : (if binary64.value a < 0 then -binary64.value a else binary64.value a) = |binary64.value a| := by
    split_ifs with h
    · exact (abs_of_neg h).symm
    · exact (abs_of_nonneg (not_lt.mp h)).symm
  rw [e]
  apply decide_eq_decide.mpr
  rw [← Rat.cast_abs]
  constructor
  · intro h
    exact_mod_cast h
  · intro h
    exact_mod_cast h

/-- `arith_sin`, `arith_cos` and `arith_tan` of finite bits of `A` with `10 ^ 15 < |A|` give 0. -/
theorem trig_far (a : Nat) (ha : a < 2 ^ 64) (fa : binary64.finite a = true)
    (far : (10 : ℝ) ^ 15 < |(binary64.value a : ℝ)|) :
    Functions.sin a = Functions.zero ∧ Functions.cos a = Functions.zero ∧ Functions.tan a = Functions.zero := by
  have t := angle_test a ha fa
  rw [decide_eq_true far] at t
  unfold Functions.sin Functions.cos Functions.tan
  simp only [t, ↓reduceIte]
  exact ⟨trivial, trivial, trivial⟩

/-- The common part of `arith_sin`, `arith_cos` and `arith_tan` at finite bits of `A` with `|A| ≤ 2 ^ 40`. The two
series at the rest lie within `2 ^ -43 + |A| / 2 ^ 52` of the sine and the cosine of `A - K * π / 2`. -/
theorem trig_parts (a : Nat) (ha : a < 2 ^ 64) (fa : binary64.finite a = true)
    (hA : |(binary64.value a : ℝ)| ≤ 2 ^ 40) :
    Functions.gt (Functions.abs a) Functions.angleMax = false ∧ ∃ K : Int,
      (Functions.quadrant a).2 = (K % 4).toNat ∧
      binary64.finite (Functions.sinSmall (Functions.quadrant a).1) = true ∧
      Functions.sinSmall (Functions.quadrant a).1 < 2 ^ 64 ∧
      binary64.finite (Functions.cosSmall (Functions.quadrant a).1) = true ∧
      Functions.cosSmall (Functions.quadrant a).1 < 2 ^ 64 ∧
      |(binary64.value (Functions.sinSmall (Functions.quadrant a).1) : ℝ) -
        Real.sin ((binary64.value a : ℝ) - K * (Real.pi / 2))| ≤ 1 / 2 ^ 43 + |(binary64.value a : ℝ)| / 2 ^ 52 ∧
      |(binary64.value (Functions.cosSmall (Functions.quadrant a).1) : ℝ) -
        Real.cos ((binary64.value a : ℝ) - K * (Real.pi / 2))| ≤ 1 / 2 ^ 43 + |(binary64.value a : ℝ)| / 2 ^ 52 := by
  have t := angle_test a ha fa
  rw [decide_eq_false (not_lt.mpr (le_trans hA (by norm_num)))] at t
  refine ⟨t, ?_⟩
  obtain ⟨K, lf, -, hq, ls, ld⟩ := quadrant_facts a fa hA
  obtain ⟨sf, sb, se⟩ := sin_small _ lf ls
  obtain ⟨cf, cb, ce⟩ := cos_small _ lf ls
  have ds := Real.abs_sin_sub_sin_le (binary64.value (Functions.quadrant a).1 : ℝ)
    ((binary64.value a : ℝ) - K * (Real.pi / 2))
  have dc := Real.abs_cos_sub_cos_le (binary64.value (Functions.quadrant a).1 : ℝ)
    ((binary64.value a : ℝ) - K * (Real.pi / 2))
  refine ⟨K, hq, sf, sb, cf, cb, ?_, ?_⟩
  · have := abs_sub_le (binary64.value (Functions.sinSmall (Functions.quadrant a).1) : ℝ)
      (Real.sin (binary64.value (Functions.quadrant a).1 : ℝ)) (Real.sin ((binary64.value a : ℝ) - K * (Real.pi / 2)))
    linarith
  · have := abs_sub_le (binary64.value (Functions.cosSmall (Functions.quadrant a).1) : ℝ)
      (Real.cos (binary64.value (Functions.quadrant a).1 : ℝ)) (Real.cos ((binary64.value a : ℝ) - K * (Real.pi / 2)))
    linarith

/-- A sign turned over on both sides keeps the distance between two values. -/
theorem neg_close (s : Nat) (sf : binary64.finite s = true) (sb : s < 2 ^ 64) (y ε : ℝ)
    (h : |(binary64.value s : ℝ) - y| ≤ ε) :
    binary64.finite (Functions.neg s) = true ∧ Functions.neg s < 2 ^ 64 ∧
      |(binary64.value (Functions.neg s) : ℝ) - -y| ≤ ε := by
  obtain ⟨nf, -, nv, nb⟩ := Floor.neg_facts s sb sf
  unfold Functions.neg
  refine ⟨nf, nb, ?_⟩
  rw [nv, Rat.cast_neg, show -(binary64.value s : ℝ) - -y = -((binary64.value s : ℝ) - y) by ring, abs_neg]
  exact h

/-- `arith_sin` of finite bits of `A` with `|A| ≤ 2 ^ 40` is finite and below `2 ^ 64`. It lies within
`2 ^ -43 + |A| / 2 ^ 52` of `sin A`. -/
theorem sin_bound (a : Nat) (ha : a < 2 ^ 64) (fa : binary64.finite a = true)
    (hA : |(binary64.value a : ℝ)| ≤ 2 ^ 40) :
    binary64.finite (Functions.sin a) = true ∧ Functions.sin a < 2 ^ 64 ∧
      |(binary64.value (Functions.sin a) : ℝ) - Real.sin (binary64.value a : ℝ)| ≤
        1 / 2 ^ 43 + |(binary64.value a : ℝ)| / 2 ^ 52 := by
  obtain ⟨t, K, hq, sf, sb, cf, cb, se, ce⟩ := trig_parts a ha fa hA
  obtain ⟨S0, S1, S2, S3⟩ := quarter_turns ((binary64.value a : ℝ) - K * (Real.pi / 2)) K
  rw [sub_add_cancel] at S0 S1 S2 S3
  unfold Functions.sin
  simp only [t, Bool.false_eq_true, ↓reduceIte]
  generalize Functions.quadrant a = Q at hq sf sb cf cb se ce
  obtain ⟨l, q⟩ := Q
  dsimp only at hq sf sb cf cb se ce ⊢
  split_ifs with h0 h1 h2
  · rw [(S0 (by omega)).1]
    exact ⟨sf, sb, se⟩
  · rw [(S1 (by omega)).1]
    exact ⟨cf, cb, ce⟩
  · rw [(S2 (by omega)).1]
    exact neg_close _ sf sb _ _ se
  · rw [(S3 (by omega)).1]
    exact neg_close _ cf cb _ _ ce

/-- `arith_cos` of finite bits of `A` with `|A| ≤ 2 ^ 40` is finite and below `2 ^ 64`. It lies within
`2 ^ -43 + |A| / 2 ^ 52` of `cos A`. -/
theorem cos_bound (a : Nat) (ha : a < 2 ^ 64) (fa : binary64.finite a = true)
    (hA : |(binary64.value a : ℝ)| ≤ 2 ^ 40) :
    binary64.finite (Functions.cos a) = true ∧ Functions.cos a < 2 ^ 64 ∧
      |(binary64.value (Functions.cos a) : ℝ) - Real.cos (binary64.value a : ℝ)| ≤
        1 / 2 ^ 43 + |(binary64.value a : ℝ)| / 2 ^ 52 := by
  obtain ⟨t, K, hq, sf, sb, cf, cb, se, ce⟩ := trig_parts a ha fa hA
  obtain ⟨S0, S1, S2, S3⟩ := quarter_turns ((binary64.value a : ℝ) - K * (Real.pi / 2)) K
  rw [sub_add_cancel] at S0 S1 S2 S3
  unfold Functions.cos
  simp only [t, Bool.false_eq_true, ↓reduceIte]
  generalize Functions.quadrant a = Q at hq sf sb cf cb se ce
  obtain ⟨l, q⟩ := Q
  dsimp only at hq sf sb cf cb se ce ⊢
  split_ifs with h0 h1 h2
  · rw [(S0 (by omega)).2]
    exact ⟨cf, cb, ce⟩
  · rw [(S1 (by omega)).2]
    exact neg_close _ sf sb _ _ se
  · rw [(S2 (by omega)).2]
    exact neg_close _ cf cb _ _ ce
  · rw [(S3 (by omega)).2]
    exact ⟨sf, sb, se⟩

/-- Values `n` and `d` within `ε` of `N` and `D`, with `|N| ≤ 1`, `2 ^ -43 ≤ ε` and `4 * ε ≤ |D| ≤ 1`. Then `d` is
not 0, `n / d` is at most `2 ^ 43` in size, and it lies within `8 / 3 * ε / D ^ 2` of `N / D`. -/
theorem quotient_near (n d N D ε : ℝ) (hn : |n - N| ≤ ε) (hd : |d - D| ≤ ε) (hN : |N| ≤ 1) (ε0 : 1 / 2 ^ 43 ≤ ε)
    (hD : 4 * ε ≤ |D|) (hD1 : |D| ≤ 1) :
    d ≠ 0 ∧ |n / d| ≤ 2 ^ 43 ∧ |n / d - N / D| ≤ 8 / 3 * ε / D ^ 2 := by
  have εp : 0 < ε := lt_of_lt_of_le (by positivity) ε0
  have Dp : 0 < |D| := by linarith
  have dlow : 3 / 4 * |D| ≤ |d| := by
    have := abs_sub_abs_le_abs_sub D d
    rw [abs_sub_comm] at this
    linarith
  have dp : 0 < |d| := by linarith
  have d0 : d ≠ 0 := abs_pos.mp dp
  have D0 : D ≠ 0 := abs_pos.mp Dp
  have nabs : |n| ≤ 2 := by
    have := abs_sub_abs_le_abs_sub n N
    linarith
  refine ⟨d0, ?_, ?_⟩
  · rw [abs_div, div_le_iff₀ dp]
    have : 3 / 2 ^ 43 ≤ |d| := by linarith
    linarith
  · rw [div_sub_div _ _ d0 D0, abs_div, abs_mul, div_le_div_iff₀ (mul_pos dp Dp) (by positivity)]
    have num : |n * D - d * N| ≤ 2 * ε := by
      have e : n * D - d * N = (n - N) * D - N * (d - D) := by ring
      rw [e]
      have := abs_sub ((n - N) * D) (N * (d - D))
      have h1 : |(n - N) * D| ≤ ε * 1 := by
        rw [abs_mul]
        exact mul_le_mul hn hD1 (abs_nonneg _) εp.le
      have h2 : |N * (d - D)| ≤ 1 * ε := by
        rw [abs_mul]
        exact mul_le_mul hN hd (abs_nonneg _) (by norm_num)
      linarith
    have Dsq : D ^ 2 = |D| * |D| := by
      rw [abs_mul_abs_self]
      ring
    have h1 := mul_le_mul_of_nonneg_right num (sq_nonneg D)
    have h2 : D ^ 2 ≤ 4 / 3 * (|d| * |D|) := by
      rw [Dsq]
      have := mul_le_mul_of_nonneg_right dlow Dp.le
      linarith
    have h3 := mul_le_mul_of_nonneg_left h2 (show (0 : ℝ) ≤ 2 * ε by linarith)
    linarith

/-- The quotient `n / d` of `quotient_near`, rounded within `|n / d| * 2 ^ -53 + η` with `η ≤ 2 ^ -60`, lies within
`5 * ε / D ^ 2` of `N / D`. -/
theorem quotient_round (n d N D ε r η : ℝ) (hn : |n - N| ≤ ε) (hd : |d - D| ≤ ε) (hN : |N| ≤ 1)
    (ε0 : 1 / 2 ^ 43 ≤ ε) (hD : 4 * ε ≤ |D|) (hD1 : |D| ≤ 1) (η1 : η ≤ 1 / 2 ^ 60)
    (hr : |r - n / d| ≤ |n / d| * (1 / 2 ^ 53) + η) : |r - N / D| ≤ 5 * ε / D ^ 2 := by
  obtain ⟨-, -, key0⟩ := quotient_near n d N D ε hn hd hN ε0 hD hD1
  have εp : 0 < ε := lt_of_lt_of_le (by positivity) ε0
  have Dp : 0 < |D| := by linarith
  have D2 : 0 < D ^ 2 := by
    rw [← sq_abs]
    positivity
  have D2le : D ^ 2 ≤ |D| := by
    rw [← sq_abs, sq]
    exact mul_le_of_le_one_left Dp.le hD1
  generalize hu : 1 / D ^ 2 = u
  have u1 : 1 ≤ u := by
    rw [← hu, le_div_iff₀ D2]
    nlinarith [abs_nonneg D]
  have key : |n / d - N / D| ≤ 8 / 3 * ε * u := by
    rw [← hu]
    calc |n / d - N / D| ≤ 8 / 3 * ε / D ^ 2 := key0
      _ = 8 / 3 * ε * (1 / D ^ 2) := by ring
  have ND : |N / D| ≤ u := by
    rw [← hu, abs_div]
    calc |N| / |D| ≤ 1 / |D| := div_le_div_of_nonneg_right hN Dp.le
      _ ≤ 1 / D ^ 2 := one_div_le_one_div_of_le D2 D2le
  have εu : ε * u ≤ 1 / 4 * u := mul_le_mul_of_nonneg_right (by linarith) (by linarith)
  have nd : |n / d| ≤ 2 * u := by
    have := abs_sub_abs_le_abs_sub (n / d) (N / D)
    linarith
  have r1 := mul_le_mul_of_nonneg_right nd (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
  have r2 := mul_le_mul_of_nonneg_right ε0 (show (0 : ℝ) ≤ u by linarith)
  have goal : |r - N / D| ≤ 5 * ε * u := by
    have := abs_sub_le r (n / d) (N / D)
    nlinarith
  calc |r - N / D| ≤ 5 * ε * u := goal
    _ = 5 * ε / D ^ 2 := by rw [← hu]; ring

/-- The rounded quotient of two finite bits within `ε` of `N` and `D`, as `quotient_near` asks, is finite and below
`2 ^ 64`. It lies within `5 * ε / D ^ 2` of `N / D`. -/
theorem quotient_bits (x y : Nat) (fx : binary64.finite x = true) (fy : binary64.finite y = true) (N D ε : ℝ)
    (hn : |(binary64.value x : ℝ) - N| ≤ ε) (hd : |(binary64.value y : ℝ) - D| ≤ ε) (hN : |N| ≤ 1)
    (ε0 : 1 / 2 ^ 43 ≤ ε) (hD : 4 * ε ≤ |D|) (hD1 : |D| ≤ 1) :
    binary64.finite (Functions.div x y) = true ∧ Functions.div x y < 2 ^ 64 ∧
      |(binary64.value (Functions.div x y) : ℝ) - N / D| ≤ 5 * ε / D ^ 2 := by
  obtain ⟨d0, q43, -⟩ := quotient_near _ _ N D ε hn hd hN ε0 hD hD1
  have g : (2 : ℝ) ^ 43 ≤ 2 ^ (1023 : ℤ) := by
    calc (2 : ℝ) ^ 43 = 2 ^ (43 : ℤ) := by norm_num
      _ ≤ 2 ^ (1023 : ℤ) := zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  have z : binary64.value y ≠ 0 := fun h => d0 (by rw [h]; simp)
  obtain ⟨qf, qb, qe⟩ := Absolute.div_abs x y fx fy z (le_trans q43 g)
  rw [show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num] at qe
  exact ⟨qf, qb, quotient_round _ _ N D ε _ _ hn hd hN ε0 hD hD1 ExpBound.tiny_le qe⟩

/-- `arith_tan` of finite bits of `A` with `|A| ≤ 2 ^ 40`, where `|cos A|` is at least four times `ε`, is finite and
below `2 ^ 64`. Here `ε` is `2 ^ -43 + |A| / 2 ^ 52`. The result lies within `5 * ε / cos A ^ 2` of `tan A`. -/
theorem tan_bound (a : Nat) (ha : a < 2 ^ 64) (fa : binary64.finite a = true)
    (hA : |(binary64.value a : ℝ)| ≤ 2 ^ 40)
    (hc : 4 * (1 / 2 ^ 43 + |(binary64.value a : ℝ)| / 2 ^ 52) ≤ |Real.cos (binary64.value a : ℝ)|) :
    binary64.finite (Functions.tan a) = true ∧ Functions.tan a < 2 ^ 64 ∧
      |(binary64.value (Functions.tan a) : ℝ) - Real.tan (binary64.value a : ℝ)| ≤
        5 * (1 / 2 ^ 43 + |(binary64.value a : ℝ)| / 2 ^ 52) / Real.cos (binary64.value a : ℝ) ^ 2 := by
  obtain ⟨t, K, hq, sf, sb, cf, cb, se, ce⟩ := trig_parts a ha fa hA
  obtain ⟨S0, S1, S2, S3⟩ := quarter_turns ((binary64.value a : ℝ) - K * (Real.pi / 2)) K
  rw [sub_add_cancel] at S0 S1 S2 S3
  have ε0 : 1 / 2 ^ 43 ≤ 1 / 2 ^ 43 + |(binary64.value a : ℝ)| / 2 ^ 52 := by
    have := abs_nonneg (binary64.value a : ℝ)
    have : 0 ≤ |(binary64.value a : ℝ)| / 2 ^ 52 := by positivity
    linarith
  have sn := Real.abs_sin_le_one ((binary64.value a : ℝ) - K * (Real.pi / 2))
  have cn := Real.abs_cos_le_one ((binary64.value a : ℝ) - K * (Real.pi / 2))
  rw [Real.tan_eq_sin_div_cos]
  unfold Functions.tan
  simp only [t, Bool.false_eq_true, ↓reduceIte]
  generalize Functions.quadrant a = Q at hq sf sb cf cb se ce
  obtain ⟨l, q⟩ := Q
  dsimp only at hq sf sb cf cb se ce ⊢
  generalize Real.sin ((binary64.value a : ℝ) - K * (Real.pi / 2)) = SL at S0 S1 S2 S3 se sn
  generalize Real.cos ((binary64.value a : ℝ) - K * (Real.pi / 2)) = CL at S0 S1 S2 S3 ce cn
  split_ifs with h
  · have odd : K % 4 = 1 ∨ K % 4 = 3 := by omega
    have ct : Real.sin (binary64.value a : ℝ) / Real.cos (binary64.value a : ℝ) = -(CL / SL) ∧
        Real.cos (binary64.value a : ℝ) ^ 2 = SL ^ 2 ∧ |Real.cos (binary64.value a : ℝ)| = |SL| := by
      rcases odd with o | o
      · rw [(S1 o).1, (S1 o).2, abs_neg]
        exact ⟨by ring, by ring, rfl⟩
      · rw [(S3 o).1, (S3 o).2]
        exact ⟨by ring, rfl, rfl⟩
    obtain ⟨e1, e2, e3⟩ := ct
    rw [e3] at hc
    rw [e1, e2]
    obtain ⟨qf, qb, qe⟩ := quotient_bits _ _ cf sf CL SL _ ce se cn ε0 hc sn
    exact neg_close _ qf qb _ _ qe
  · have even : K % 4 = 0 ∨ K % 4 = 2 := by omega
    have ct : Real.sin (binary64.value a : ℝ) / Real.cos (binary64.value a : ℝ) = SL / CL ∧
        Real.cos (binary64.value a : ℝ) ^ 2 = CL ^ 2 ∧ |Real.cos (binary64.value a : ℝ)| = |CL| := by
      rcases even with o | o
      · rw [(S0 o).1, (S0 o).2]
        exact ⟨rfl, rfl, rfl⟩
      · rw [(S2 o).1, (S2 o).2, abs_neg]
        exact ⟨by rw [neg_div_neg_eq], by ring, rfl⟩
    obtain ⟨e1, e2, e3⟩ := ct
    rw [e3] at hc
    rw [e1, e2]
    exact quotient_bits _ _ sf cf SL CL _ se ce sn ε0 hc cn

end Arith.TrigBound
