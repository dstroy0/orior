import Arith.ExpFamily

/-!
# arith, the error of the sine and the cosine

`arith_sin` and `arith_cos` reduce the angle by whole quarters of a turn, and then sum a series at the rest. The rest
lies from `-π / 4` to `π / 4`, near enough. The series of the sine stops at the power 13, and that of the cosine at
the power 14.

- `exp_series_split`. The series of `exp (t * I)` splits into the series of the cosine and of the sine.
- `trig_taylor`. The real cosine and sine at `t` with `|t| ≤ 1` lie within `|t| ^ 16 * 17 / (16! * 16)` of their
  series to the power 15.
- `horner_wide`. A step of Horner's rule at a rounded square at most `13 / 20` in size.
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

end Arith.TrigBound
