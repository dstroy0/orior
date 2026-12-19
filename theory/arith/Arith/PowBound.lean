import Arith.LogFamily

/-!
# arith, the error of `arith_pow`

`arith_pow` of a base `B` above 0 and a power `P` takes `exp` of `P` times `log B`. The error of the logarithm grows
with the size of `P * log B`. `exp` adds its own error to that, times the result.

- `pow_combine`. A value `s` near `t`, and `r` near `exp s`, give `r` near `exp t`.
- `pow_bound`. `arith_pow` of a base `B` above 0 and a power `P`, where `P * log B` lies from -707 to 708, lies within
  `2 ^ -48` plus `2 ^ -46` times the size of `P * log B` of `B ^ P`, times `B ^ P`.
-/

namespace Arith.PowBound

open Arith Arith.Exact Arith.Real

/-- `s` lies within `1.04 * 2 ^ -48` of `t`, times the size of `t`, plus `η`. `r` lies within `2 ^ -49` of `exp s`,
times `exp s`. `r` then lies within `2 ^ -48` plus `2 ^ -46` times the size of `t` of `exp t`, times `exp t`. -/
theorem pow_combine (t s r η : ℝ) (ht : |t| ≤ 708) (η1 : η ≤ 1 / 2 ^ 60)
    (hs : |s - t| ≤ 104 / 100 / 2 ^ 48 * |t| + η) (hr : |r - Real.exp s| ≤ 1 / 2 ^ 49 * Real.exp s) :
    |r - Real.exp t| ≤ (1 / 2 ^ 48 + 1 / 2 ^ 46 * |t|) * Real.exp t := by
  have E0 : 0 < Real.exp t := Real.exp_pos t
  have d1 : |s - t| ≤ 1 := by
    have := mul_le_mul_of_nonneg_left ht (show (0 : ℝ) ≤ 104 / 100 / 2 ^ 48 by positivity)
    linarith
  have ed := Real.abs_exp_sub_one_le d1
  have es : Real.exp s = Real.exp t * Real.exp (s - t) := by
    rw [← Real.exp_add]
    ring_nf
  have edle : Real.exp (s - t) ≤ 1 + 2 * |s - t| := by
    have := (abs_le.mp ed).2
    linarith
  have e : r - Real.exp t = (r - Real.exp s) + Real.exp t * (Real.exp (s - t) - 1) := by
    rw [es]
    ring
  rw [e]
  have h1 := abs_add_le (r - Real.exp s) (Real.exp t * (Real.exp (s - t) - 1))
  have h2 : |Real.exp t * (Real.exp (s - t) - 1)| ≤ Real.exp t * (2 * |s - t|) := by
    rw [abs_mul, abs_of_pos E0]
    exact mul_le_mul_of_nonneg_left ed E0.le
  have h3 : 1 / 2 ^ 49 * Real.exp s ≤ Real.exp t * (1 / 2 ^ 49 * (1 + 2 * |s - t|)) := by
    rw [es, show 1 / 2 ^ 49 * (Real.exp t * Real.exp (s - t)) = Real.exp t * (1 / 2 ^ 49 * Real.exp (s - t)) by ring]
    exact mul_le_mul_of_nonneg_left (mul_le_mul_of_nonneg_left edle (by positivity)) E0.le
  have h4 : 1 / 2 ^ 49 * (1 + 2 * |s - t|) + 2 * |s - t| ≤ 1 / 2 ^ 48 + 1 / 2 ^ 46 * |t| := by
    have := abs_nonneg t
    linarith
  have h5 := mul_le_mul_of_nonneg_left h4 E0.le
  nlinarith

/-- `y` lies within `2 ^ -48` of `l`, times the size of `l`. `P * l` is at most 708 in size. `P * y` then lies within
`2 ^ -48` of `P * l`, times its size, and is at most 709 in size. -/
theorem pow_product (P l y : ℝ) (hy : |y - l| ≤ 1 / 2 ^ 48 * |l|) (tabs : |P * l| ≤ 708) :
    |P * y - P * l| ≤ 1 / 2 ^ 48 * |P * l| ∧ |P * y| ≤ 709 := by
  have py : |P * y - P * l| ≤ 1 / 2 ^ 48 * |P * l| := by
    rw [← mul_sub, abs_mul, abs_mul]
    have := mul_le_mul_of_nonneg_left hy (abs_nonneg P)
    linarith [show |P| * (1 / 2 ^ 48 * |l|) = 1 / 2 ^ 48 * (|P| * |l|) by ring]
  refine ⟨py, ?_⟩
  have := abs_sub_abs_le_abs_sub (P * y) (P * l)
  have := mul_le_mul_of_nonneg_left tabs (show (0 : ℝ) ≤ 1 / 2 ^ 48 by positivity)
  linarith

/-- `T` holds `P * y` within one rounding, and `P * y` lies within `2 ^ -48` of `P * l`, times its size. `T` then lies
within `1.04 * 2 ^ -48` of `P * l`, times its size, plus `η`. Where `P * l` lies from -707 to 708, `T` lies from -708 to
709. -/
theorem pow_step (P l y T η : ℝ) (η1 : η ≤ 1 / 2 ^ 60) (py : |P * y - P * l| ≤ 1 / 2 ^ 48 * |P * l|)
    (tabs : |P * l| ≤ 708) (lo : -707 ≤ P * l)
    (hT : |T - P * y| ≤ |P * y| * (1 / 2 ^ 53) + η) :
    |T - P * l| ≤ 104 / 100 / 2 ^ 48 * |P * l| + η ∧ -708 ≤ T ∧ T ≤ 709 := by
  have e : T - P * l = (T - P * y) + (P * y - P * l) := by ring
  have up : |P * y| ≤ |P * l| + 1 / 2 ^ 48 * |P * l| := by
    have := abs_sub_abs_le_abs_sub (P * y) (P * l)
    linarith
  have := mul_le_mul_of_nonneg_right up (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
  have sd : |T - P * l| ≤ 104 / 100 / 2 ^ 48 * |P * l| + η := by
    rw [e]
    have := abs_add_le (T - P * y) (P * y - P * l)
    have := abs_nonneg (P * l)
    linarith
  refine ⟨sd, ?_, ?_⟩
  · have := (abs_le.mp sd).1
    have := (abs_le.mp tabs).1
    have := mul_le_mul_of_nonneg_left tabs (show (0 : ℝ) ≤ 104 / 100 / 2 ^ 48 by positivity)
    linarith
  · have := (abs_le.mp sd).2
    have := (abs_le.mp tabs).2
    have := mul_le_mul_of_nonneg_left tabs (show (0 : ℝ) ≤ 104 / 100 / 2 ^ 48 by positivity)
    linarith

/-- `arith_pow` of finite bits of a base `B` above 0 and finite bits of a power `P` is finite and below `2 ^ 64`,
where `P * log B` lies from -707 to 708. It lies within `2 ^ -48` plus `2 ^ -46` times the size of `P * log B` of
`B ^ P`, times `B ^ P`. -/
theorem pow_bound (b p : Nat) (hb : b < 2 ^ 64) (fb : binary64.finite b = true) (fp : binary64.finite p = true)
    (pos : 0 < binary64.value b)
    (lo : (-707 : ℝ) ≤ (binary64.value p : ℝ) * Real.log (binary64.value b : ℝ))
    (hi : (binary64.value p : ℝ) * Real.log (binary64.value b : ℝ) ≤ 708) :
    binary64.finite (Functions.pow b p) = true ∧ Functions.pow b p < 2 ^ 64 ∧
      |(binary64.value (Functions.pow b p) : ℝ) - (binary64.value b : ℝ) ^ (binary64.value p : ℝ)| ≤
        (1 / 2 ^ 48 + 1 / 2 ^ 46 * |(binary64.value p : ℝ) * Real.log (binary64.value b : ℝ)|) *
          (binary64.value b : ℝ) ^ (binary64.value p : ℝ) := by
  obtain ⟨zf, zv, -⟩ := Round.zero_facts false
  have zbits : Functions.zero = binary64.zero false := rfl
  have notLe : Functions.le b Functions.zero = false := by
    unfold Functions.le Format.le
    rw [zbits, Floor.lt_finite b _ fb zf, Round.eq_finite b _ fb zf, zv]
    simp only [Bool.or_eq_false_iff, decide_eq_false_iff_not]
    exact ⟨Rat.not_lt.mpr (Rat.le_of_lt pos), fun h => absurd h (Rat.ne_of_gt pos)⟩
  unfold Functions.pow
  rw [notLe]
  simp only [Bool.false_eq_true, ↓reduceIte]
  have posR : (0 : ℝ) < (binary64.value b : ℝ) := by exact_mod_cast pos
  rw [Real.rpow_def_of_pos posR, mul_comm (Real.log (binary64.value b : ℝ))]
  obtain ⟨lf, -, le, -⟩ := LogBound.log_bound b hb fb pos
  rw [show (2 : ℝ) ^ (-48 : ℤ) = 1 / 2 ^ 48 by norm_num] at le
  have tabs : |(binary64.value p : ℝ) * Real.log (binary64.value b : ℝ)| ≤ 708 := abs_le.mpr ⟨by linarith, hi⟩
  have py := pow_product _ _ _ le tabs
  obtain ⟨mf, -, me⟩ := Absolute.mul_abs p _ fp lf (le_trans py.2 (le_trans (by norm_num) ExpBound.k_le))
  rw [show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num] at me
  obtain ⟨sd, s1, s2⟩ := pow_step _ _ _ _ _ ExpBound.tiny_le py.1 tabs lo me
  obtain ⟨rf, rb, re⟩ := ExpBound.exp_bound _ mf s1 s2
  rw [show (2 : ℝ) ^ (-49 : ℤ) = 1 / 2 ^ 49 by norm_num] at re
  exact ⟨rf, rb, pow_combine _ _ _ _ tabs ExpBound.tiny_le sd re⟩

end Arith.PowBound
