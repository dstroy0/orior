import Arith.LogBound

/-!
# arith, the functions over the logarithm

`arith_log10` scales the logarithm by `log10E`. `arith_log1p` takes the logarithm of `1 + V` where `V` is at least
`1 / 4` in size. Below that, it sums the odd series at the ratio `V / (2 + V)`. `arith_log2` splits `V` into a power of
two and a fraction, and scales the logarithm of the fraction by `log2E`. The theorems here bound all three against
the real logarithm.

- `log_size`. The real logarithm of a finite value above 0 is at most 800 in size.
- `log10EValue`, `log10E_facts`. The bits of `log10E` hold `7823553867474190 * 2 ^ -54`.
- `log_five_fourths`, `log_ten_near`, `log10E_near`. `log 10` is `3 * log 2 + log (5 / 4)`, and the series of
  `-log (1 - x)` at `x = 1 / 5` gives `log (5 / 4)`. `log10E` times `log 10` lies within `2 ^ -54` of 1.
- `log10_bound`. `arith_log10` of a value `V` above 0 lies within `2 ^ -47` of `log V / log 10`, times its size.
- `quarter_facts`. The bits of `1 / 4` and `-1 / 4`.
- `near_minus_one`. A value from above -1 to `-1 / 2` is a whole times `2 ^ -53`. `1 + V` is then at least `2 ^ -53`.
- `log_near`. A rounding of `x` has a logarithm within `2 * 2 ^ -53` of `log x`.
- `log1p_outer`. The branch of `arith_log1p` through `arith_log`.
- `ratio_near`, `log1p_combine`. The ratio and the error budget of the branch of `arith_log1p` through the series.
  A subnormal ratio rounds to a step of `2 ^ -1074`. The bound carries a term in `2 ^ -1075` for it.
- `log1p_bound`. `arith_log1p` of a value `V` from above -1 to `2 ^ 1022` lies within `2 ^ -47` of `log (1 + V)`,
  times its size, plus `2 ^ -1069`.
- `log2E_near`. `log2E` times `log 2` lies within `2 ^ -55` of 1.
- `log2_combine`. The error budget of `arith_log2`. The whole part of the result is exact. The share below it
  carries the error of `arith_log`.
- `log2_bound`. `arith_log2` of a value `V` above 0 lies within `2 ^ -47` of `log V / log 2`, times its size plus 1.
  From `1 / 2` to 1, the result adds -1 to a value near 1, and the bound cannot be relative there. Outside that
  range, the bound is `2 ^ -47` times the size, plus `2 ^ -1075`.
-/

namespace Arith.LogFamily

open Arith Arith.Exact Arith.Real

/-- The real logarithm of a finite value above 0 is at most 800 in size. -/
theorem log_size (v : Nat) (hv : v < 2 ^ 64) (fv : binary64.finite v = true) (pos : 0 < binary64.value v) :
    |Real.log (binary64.value v : ℝ)| ≤ 800 := by
  obtain ⟨K, k1, k2, back, mv, -, -, -, -, -⟩ := LogBound.ratio_facts v hv fv pos
  have Kpos : (0 : ℝ) < (K : ℝ) / 2 ^ 53 := by
    have : (0 : ℝ) < K := by exact_mod_cast (show 0 < K by omega)
    positivity
  have Vr : (binary64.value v : ℝ) = (K : ℝ) / 2 ^ 53 * (2 : ℝ) ^ (LogBound.logE v) := by
    rw [back, mv]
    push_cast
    rw [pow2_real, pow2_real, show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num]
    ring
  obtain ⟨Elo, Ehi⟩ := LogBound.logE_range v
  generalize LogBound.logE v = E at Vr Elo Ehi
  have Mlo : 7 / 10 ≤ (K : ℝ) / 2 ^ 53 := by
    have : (6369051672525773 : ℝ) ≤ K := by exact_mod_cast k1.le
    rw [le_div_iff₀ (by positivity)]
    linarith
  have Mhi : (K : ℝ) / 2 ^ 53 ≤ 3 / 2 := by
    have : (K : ℝ) ≤ 12738103345051546 := by exact_mod_cast k2
    rw [div_le_iff₀ (by positivity)]
    linarith
  rw [Vr, Real.log_mul Kpos.ne' (zpow_ne_zero _ (by norm_num)), Real.log_zpow]
  have l1 := Real.log_le_sub_one_of_pos Kpos
  have l2 := Real.one_sub_inv_le_log_of_pos Kpos
  have inv : ((K : ℝ) / 2 ^ 53)⁻¹ ≤ 10 / 7 := by
    have := inv_anti₀ (by norm_num) Mlo
    rwa [show ((7 : ℝ) / 10)⁻¹ = 10 / 7 by norm_num] at this
  have near := LogBound.lnTwo_near
  have e2 : ((LogBound.lnTwoValue : Rat) : ℝ) = 6243314768165359 / 2 ^ 53 := by
    unfold LogBound.lnTwoValue
    push_cast
    rw [pow2_real]
    norm_num
  rw [e2, abs_le] at near
  have t2 : Real.log 2 ≤ 7 / 10 := by linarith [near.2]
  have t0 : 0 ≤ Real.log 2 := Real.log_nonneg (by norm_num)
  have Eabs : |(E : ℝ)| ≤ 1100 := by
    rw [abs_le]
    exact ⟨by exact_mod_cast Elo, by exact_mod_cast Ehi⟩
  have El : |(E : ℝ) * Real.log 2| ≤ 1100 * (7 / 10) := by
    rw [abs_mul, abs_of_nonneg t0]
    exact mul_le_mul Eabs t2 t0 (by norm_num)
  rw [abs_le] at El ⊢
  constructor <;> linarith [El.1, El.2]

/-- The value of `log10E` as a rational. -/
def log10EValue : Rat := 7823553867474190 * pow2 (-54)

/-- The bits of `log10E` hold `log10EValue`. -/
theorem log10E_facts : binary64.finite Functions.log10E = true ∧ Functions.log10E < 2 ^ 64 ∧
    binary64.value Functions.log10E = log10EValue := by
  obtain ⟨f, b, v⟩ := Absolute.lit_value 0.4342944819032518 7823553867474190 (-2) (by norm_num [pow2])
    (by norm_num [pow2]) (by decide) (by decide) (by norm_num [pow2]) (by norm_num [pow2])
  unfold Functions.log10E
  refine ⟨f, b, ?_⟩
  rw [v, show (-2 : Int) - 52 = -54 by decide]
  rfl

/-- The series of `-log (1 - x)` at `x = 1 / 5`, to 30 terms, lies within `2 ^ -70` of `log (5 / 4)`. -/
theorem log_five_fourths :
    |Real.log (5 / 4) - ∑ i ∈ Finset.range 30, (1 / 5 : ℝ) ^ (i + 1) / (i + 1)| ≤ 1 / 2 ^ 70 := by
  have t : |(1 / 5 : ℝ)| = 1 / 5 := by rw [abs_of_pos]; norm_num
  have z := Real.abs_log_sub_add_sum_range_le (show |(1 / 5 : ℝ)| < 1 by rw [t]; norm_num) 30
  rw [t] at z
  have e : Real.log (1 - 1 / 5) = -Real.log (5 / 4) := by
    rw [show (1 : ℝ) - 1 / 5 = (5 / 4)⁻¹ by norm_num, Real.log_inv]
  rw [e] at z
  generalize ∑ i ∈ Finset.range 30, (1 / 5 : ℝ) ^ (i + 1) / (i + 1) = s at z ⊢
  have r : (1 / 5 : ℝ) ^ (30 + 1) / (1 - 1 / 5) ≤ 1 / 2 ^ 70 := by norm_num
  rw [abs_le] at z ⊢
  constructor <;> linarith [z.1, z.2]

/-- `3 * (ln2High + ln2Low)` plus the series of `log (5 / 4)` lies within `2 ^ -68` of `log 10`. -/
theorem log_ten_near :
    |Real.log 10 - (3 * ((ExpBound.ln2HighValue + ExpBound.ln2LowValue : Rat) : ℝ) +
      ∑ i ∈ Finset.range 30, (1 / 5 : ℝ) ^ (i + 1) / (i + 1))| ≤ 1 / 2 ^ 68 := by
  have h2 := ExpBound.log_two_near
  have h5 := log_five_fourths
  have e : Real.log 10 = 3 * Real.log 2 + Real.log (5 / 4) := by
    rw [show (10 : ℝ) = 2 ^ 3 * (5 / 4) by norm_num, Real.log_mul (by norm_num) (by norm_num), Real.log_pow]
    push_cast
    ring
  rw [e]
  rw [show (2 : ℝ) ^ (-84 : ℤ) = 1 / 2 ^ 84 by norm_num] at h2
  generalize Real.log 2 = l2 at h2 ⊢
  generalize Real.log (5 / 4) = l5 at h5 ⊢
  generalize ((ExpBound.ln2HighValue + ExpBound.ln2LowValue : Rat) : ℝ) = c2 at h2 ⊢
  generalize ∑ i ∈ Finset.range 30, (1 / 5 : ℝ) ^ (i + 1) / (i + 1) = s at h5 ⊢
  rw [abs_le] at h2 h5 ⊢
  constructor <;> linarith [h2.1, h2.2, h5.1, h5.2]

/-- `log10E` times `log 10` lies within `2 ^ -54` of 1. -/
theorem log10E_near : |((log10EValue : Rat) : ℝ) * Real.log 10 - 1| ≤ 1 / 2 ^ 54 := by
  have h := log_ten_near
  have L : ((log10EValue : Rat) : ℝ) = 7823553867474190 / 2 ^ 54 := by
    unfold log10EValue
    push_cast
    rw [pow2_real]
    norm_num
  have c : |7823553867474190 / 2 ^ 54 * (3 * ((ExpBound.ln2HighValue + ExpBound.ln2LowValue : Rat) : ℝ) +
      ∑ i ∈ Finset.range 30, (1 / 5 : ℝ) ^ (i + 1) / (i + 1)) - 1| ≤ 26 / 10 ^ 18 := by
    unfold ExpBound.ln2HighValue ExpBound.ln2LowValue
    push_cast
    rw [pow2_real, pow2_real]
    rw [abs_le]
    constructor <;> norm_num [Finset.sum_range_succ]
  rw [L]
  generalize 3 * ((ExpBound.ln2HighValue + ExpBound.ln2LowValue : Rat) : ℝ) +
    ∑ i ∈ Finset.range 30, (1 / 5 : ℝ) ^ (i + 1) / (i + 1) = c10 at h c
  have d : |7823553867474190 / 2 ^ 54 * (Real.log 10 - c10)| ≤ 1 / 2 * (1 / 2 ^ 68) := by
    rw [abs_mul, abs_of_pos (by norm_num)]
    exact mul_le_mul (by norm_num) h (abs_nonneg _) (by norm_num)
  rw [abs_le] at c d ⊢
  constructor <;> nlinarith [c.1, c.2, d.1, d.2]

/-- `arith_log10` of finite bits of a value `V` above 0 lies within `2 ^ -47` of `log V / log 10`, times its size.
Its bits are finite and below `2 ^ 64`. -/
theorem log10_bound (v : Nat) (hv : v < 2 ^ 64) (fv : binary64.finite v = true) (pos : 0 < binary64.value v) :
    binary64.finite (Functions.log10 v) = true ∧ Functions.log10 v < 2 ^ 64 ∧
      |(binary64.value (Functions.log10 v) : ℝ) - Real.log (binary64.value v : ℝ) / Real.log 10| ≤
        (2 : ℝ) ^ (-47 : ℤ) * |Real.log (binary64.value v : ℝ) / Real.log 10| := by
  obtain ⟨zf, zv, -⟩ := Round.zero_facts false
  have zbits : Functions.zero = binary64.zero false := rfl
  have notLe : Functions.le v Functions.zero = false := by
    unfold Functions.le Format.le
    rw [zbits, Floor.lt_finite v _ fv zf, Round.eq_finite v _ fv zf, zv]
    simp only [Bool.or_eq_false_iff, decide_eq_false_iff_not]
    exact ⟨Rat.not_lt.mpr (Rat.le_of_lt pos), fun h => absurd h (Rat.ne_of_gt pos)⟩
  unfold Functions.log10
  rw [notLe]
  simp only [Bool.false_eq_true, ↓reduceIte]
  obtain ⟨lf, -, le, lz⟩ := LogBound.log_bound v hv fv pos
  have size := log_size v hv fv pos
  obtain ⟨Lf, -, Lv⟩ := log10E_facts
  have LR : (binary64.value Functions.log10E : ℝ) = 7823553867474190 / 2 ^ 54 := by
    rw [Lv]
    unfold log10EValue
    push_cast
    rw [pow2_real]
    norm_num
  have near := log10E_near
  have L : ((log10EValue : Rat) : ℝ) = 7823553867474190 / 2 ^ 54 := by
    unfold log10EValue
    push_cast
    rw [pow2_real]
    norm_num
  rw [L] at near
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have u48 : (2 : ℝ) ^ (-48 : ℤ) = 1 / 2 ^ 48 := by norm_num
  rw [u48] at le
  have g1023 : (1000 : ℝ) ≤ 2 ^ (1023 : ℤ) := le_trans (by norm_num) ExpBound.k_le
  have vabs : |(binary64.value (Functions.log v) : ℝ)| ≤ |Real.log (binary64.value v : ℝ)| * (1 + 1 / 2 ^ 48) := by
    have := abs_sub_abs_le_abs_sub (binary64.value (Functions.log v) : ℝ) (Real.log (binary64.value v : ℝ))
    linarith
  obtain ⟨mf, mb, me⟩ := Absolute.mul_rel0 _ _ lf Lf
    (by
      rw [LR]
      rcases lz with h | h
      · left
        rw [h, zero_mul]
      · right
        rw [abs_mul, abs_of_pos (by norm_num : (0 : ℝ) < 7823553867474190 / 2 ^ 54)]
        have := mul_le_mul_of_nonneg_right h (show (0 : ℝ) ≤ 7823553867474190 / 2 ^ 54 by norm_num)
        refine le_trans ?_ this
        refine le_trans (zpow_le_zpow_right₀ (by norm_num) (show (-1022 : ℤ) ≤ -113 by norm_num)) ?_
        norm_num)
    (by
      rw [LR, abs_mul, abs_of_pos (by norm_num : (0 : ℝ) < 7823553867474190 / 2 ^ 54)]
      have := mul_le_mul_of_nonneg_right vabs (show (0 : ℝ) ≤ 7823553867474190 / 2 ^ 54 by norm_num)
      refine le_trans this (le_trans ?_ g1023)
      have := mul_le_mul_of_nonneg_right size (show (0 : ℝ) ≤ (1 + 1 / 2 ^ 48) * (7823553867474190 / 2 ^ 54) by
        norm_num)
      nlinarith [abs_nonneg (Real.log (binary64.value v : ℝ))])
  rw [LR, u] at me
  refine ⟨mf, mb, ?_⟩
  have l10 : 0 < Real.log 10 := Real.log_pos (by norm_num)
  rw [show (2 : ℝ) ^ (-47 : ℤ) = 1 / 2 ^ 47 by norm_num]
  generalize (binary64.value (Functions.mul (Functions.log v) Functions.log10E) : ℝ) = res at me ⊢
  generalize (binary64.value (Functions.log v) : ℝ) = y at le vabs me
  generalize Real.log (binary64.value v : ℝ) = lv at le vabs size ⊢
  generalize Real.log 10 = t at near l10 ⊢
  have key : |res * t - lv| ≤ 1 / 2 ^ 47 * |lv| := by
    have w : 7823553867474190 / 2 ^ 54 * t ≤ 1 + 1 / 2 ^ 54 := by
      rw [abs_le] at near
      linarith [near.2]
    have p1 : |res - y * (7823553867474190 / 2 ^ 54)| * t ≤
        |y * (7823553867474190 / 2 ^ 54)| * (1 / 2 ^ 53) * t := mul_le_mul_of_nonneg_right me l10.le
    have p2 : |y * (7823553867474190 / 2 ^ 54)| * t = |y| * (7823553867474190 / 2 ^ 54 * t) := by
      rw [abs_mul, abs_of_pos (by norm_num : (0 : ℝ) < 7823553867474190 / 2 ^ 54)]
      ring
    have p3 : |y| * (7823553867474190 / 2 ^ 54 * t) ≤ |y| * (1 + 1 / 2 ^ 54) :=
      mul_le_mul_of_nonneg_left w (abs_nonneg y)
    have p4 : |y * (7823553867474190 / 2 ^ 54 * t - 1)| ≤ |y| * (1 / 2 ^ 54) := by
      rw [abs_mul]
      exact mul_le_mul_of_nonneg_left near (abs_nonneg y)
    have e : res * t - lv = (res - y * (7823553867474190 / 2 ^ 54)) * t +
        y * (7823553867474190 / 2 ^ 54 * t - 1) + (y - lv) := by ring
    have q : |(res - y * (7823553867474190 / 2 ^ 54)) * t| =
        |res - y * (7823553867474190 / 2 ^ 54)| * t := by
      rw [abs_mul, abs_of_pos l10]
    rw [e]
    have := abs_add_three ((res - y * (7823553867474190 / 2 ^ 54)) * t)
      (y * (7823553867474190 / 2 ^ 54 * t - 1)) (y - lv)
    nlinarith [abs_nonneg y, abs_nonneg lv]
  have e : res - lv / t = (res * t - lv) / t := by field_simp
  rw [e, abs_div, abs_of_pos l10, abs_div, abs_of_pos l10, mul_div_assoc']
  exact div_le_div_of_nonneg_right key l10.le

/-- The bits of `lit (1 / 4)` hold `1 / 4`, and those of `lit (-1 / 4)` hold `-1 / 4`. -/
theorem quarter_facts : binary64.finite (Functions.lit (1 / 4)) = true ∧
    binary64.value (Functions.lit (1 / 4)) = 1 / 4 ∧ binary64.finite (Functions.lit (-1 / 4)) = true ∧
    binary64.value (Functions.lit (-1 / 4)) = -1 / 4 := by
  obtain ⟨f1, -, v1, -⟩ := round_exact false 1 (-2) (by decide) (by decide) (by decide) (by decide)
  obtain ⟨f2, -, v2, -⟩ := round_exact true 1 (-2) (by decide) (by decide) (by decide) (by decide)
  have e1 : signOf false * ((1 : Nat) : Rat) * pow2 (-2) = 1 / 4 := by norm_num [signOf, pow2]
  have e2 : signOf true * ((1 : Nat) : Rat) * pow2 (-2) = -1 / 4 := by norm_num [signOf, pow2]
  rw [e1] at f1 v1
  rw [e2] at f2 v2
  exact ⟨f1, v1, f2, v2⟩

/-- A finite value `V` from above -1 to `-1 / 2` holds `-n * 2 ^ -53` for a whole `n` below `2 ^ 53`. `1 + V` is then
at least `2 ^ -53`. -/
theorem near_minus_one (v : Nat) (hv : v < 2 ^ 64) (fv : binary64.finite v = true)
    (lo : (-1 : ℝ) < (binary64.value v : ℝ)) (hi : (binary64.value v : ℝ) ≤ -1 / 2) :
    1 / 2 ^ 53 ≤ 1 + (binary64.value v : ℝ) := by
  have nz : binary64.value v ≠ 0 := by
    intro h
    rw [h] at hi
    norm_num at hi
  obtain ⟨n, n1, n2, -, -, mv, back⟩ := Scale.frexp_value v hv fv nz
  have sv : binary64.sign v = true := by
    cases h : binary64.sign v
    · exfalso
      have : (0 : Rat) ≤ binary64.value v := by
        rw [back, mv, h]
        simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul]
        exact Rat.mul_nonneg (Rat.mul_nonneg (by exact_mod_cast Nat.zero_le n) (Rat.le_of_lt (pow2_pos _)))
          (Rat.le_of_lt (pow2_pos _))
      have : (0 : ℝ) ≤ (binary64.value v : ℝ) := by exact_mod_cast this
      linarith
    · rfl
  generalize (Functions.frexp v).2 = p at back
  have VR : (binary64.value v : ℝ) = -((n : ℝ) / 2 ^ 53 * (2 : ℝ) ^ p) := by
    rw [back, mv, sv]
    push_cast
    rw [pow2_real, pow2_real, show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num]
    simp only [signOf, ↓reduceIte]
    push_cast
    ring
  have nlo : (2 : ℝ) ^ 52 ≤ n := by exact_mod_cast n1
  have nhi : (n : ℝ) + 1 ≤ 2 ^ 53 := by exact_mod_cast n2
  have m1 : (1 : ℝ) / 2 ≤ (n : ℝ) / 2 ^ 53 := by
    rw [le_div_iff₀ (by positivity)]
    linarith
  have m2 : (n : ℝ) / 2 ^ 53 < 1 := by
    rw [div_lt_iff₀ (by positivity)]
    linarith
  have p0 : p = 0 := by
    rcases lt_trichotomy p 0 with h | h | h
    · exfalso
      have : (2 : ℝ) ^ p ≤ 2 ^ (-1 : ℤ) := zpow_le_zpow_right₀ (by norm_num) (by omega)
      have q : (n : ℝ) / 2 ^ 53 * (2 : ℝ) ^ p < 1 * 2 ^ (-1 : ℤ) :=
        mul_lt_mul m2 this (by positivity) (by norm_num)
      norm_num at q
      linarith
    · exact h
    · exfalso
      have : (2 : ℝ) ^ (1 : ℤ) ≤ 2 ^ p := zpow_le_zpow_right₀ (by norm_num) (by omega)
      have q : 1 / 2 * (2 : ℝ) ^ (1 : ℤ) ≤ (n : ℝ) / 2 ^ 53 * (2 : ℝ) ^ p :=
        mul_le_mul m1 this (by positivity) (by positivity)
      norm_num at q
      linarith
  rw [VR, p0, zpow_zero, mul_one]
  have : (n : ℝ) / 2 ^ 53 ≤ 1 - 1 / 2 ^ 53 := by
    rw [div_le_iff₀ (by positivity)]
    linarith
  linarith

/-- A positive real `w` within `2 ^ -53` of a positive `x`, times `x`, has a logarithm within `2 * 2 ^ -53` of the
logarithm of `x`. -/
theorem log_near (w x : ℝ) (hx : 0 < x) (h : |w - x| ≤ x * (1 / 2 ^ 53)) :
    0 < w ∧ |Real.log w - Real.log x| ≤ 2 / 2 ^ 53 := by
  have wpos : 0 < w := by
    rw [abs_le] at h
    nlinarith [h.1]
  have dδ : |w / x - 1| ≤ 1 / 2 ^ 53 := by
    rw [div_sub_one hx.ne', abs_div, abs_of_pos hx, div_le_iff₀ hx]
    linarith
  have e : Real.log w - Real.log x = Real.log (1 - -(w / x - 1)) := by
    rw [← Real.log_div wpos.ne' hx.ne']
    congr 1
    ring
  refine ⟨wpos, ?_⟩
  rw [e]
  generalize w / x - 1 = δ at dδ
  have z := Real.abs_log_sub_add_sum_range_le (show |(-δ)| < 1 by rw [abs_neg]; linarith) 0
  rw [Finset.sum_range_zero, zero_add, zero_add, pow_one, abs_neg] at z
  refine le_trans z ?_
  rw [div_le_iff₀ (by linarith)]
  linarith [abs_nonneg δ]

/-- `arith_log` of `1 + V`, rounded, for a finite `V` from above -1 to `2 ^ 1022` and at least `1 / 4` in size,
lies within `2 ^ -47` of `log (1 + V)`, times its size. -/
theorem log1p_outer (v : Nat) (hv : v < 2 ^ 64) (fv : binary64.finite v = true)
    (lo : (-1 : ℝ) < (binary64.value v : ℝ)) (hi : (binary64.value v : ℝ) ≤ 2 ^ (1022 : ℤ))
    (far : (binary64.value v : ℝ) < -1 / 4 ∨ 1 / 4 < (binary64.value v : ℝ)) :
    binary64.finite (Functions.log (Functions.add Functions.one v)) = true ∧
      Functions.log (Functions.add Functions.one v) < 2 ^ 64 ∧
      |(binary64.value (Functions.log (Functions.add Functions.one v)) : ℝ) -
        Real.log (1 + (binary64.value v : ℝ))| ≤ 1 / 2 ^ 47 * |Real.log (1 + (binary64.value v : ℝ))| := by
  obtain ⟨of, -, ov, -⟩ := Floor.one_facts
  have oR : (binary64.value Functions.one : ℝ) = 1 := by rw [ov]; norm_num
  have lb : 1 / 2 ^ 53 ≤ 1 + (binary64.value v : ℝ) := by
    by_cases h : (binary64.value v : ℝ) ≤ -1 / 2
    · exact near_minus_one v hv fv lo h
    · push Not at h
      linarith
  have g1022 : (2 : ℝ) ^ (-1022 : ℤ) ≤ 1 / 2 ^ 53 := by
    rw [show (1 : ℝ) / 2 ^ 53 = 2 ^ (-53 : ℤ) by norm_num]
    exact zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  have g1023 : 1 + (2 : ℝ) ^ (1022 : ℤ) ≤ 2 ^ (1023 : ℤ) := by
    have one_le : (1 : ℝ) ≤ 2 ^ (1022 : ℤ) := one_le_zpow₀ (by norm_num) (by norm_num)
    have e : (2 : ℝ) ^ (1023 : ℤ) = 2 ^ (1022 : ℤ) + 2 ^ (1022 : ℤ) := by
      rw [show (1023 : ℤ) = 1 + 1022 by norm_num, zpow_add₀ (by norm_num), zpow_one]
      ring
    rw [e]
    exact add_le_add_left one_le _
  have p1 : (0 : ℝ) < 1 + (binary64.value v : ℝ) := by linarith
  obtain ⟨af, ab, ae⟩ := Absolute.add_rel0 _ _ of fv
    (by
      right
      rw [oR, abs_of_pos p1]
      exact le_trans g1022 lb)
    (by
      rw [oR, abs_of_pos p1]
      exact le_trans (add_le_add_right hi 1) g1023)
  rw [oR, abs_of_pos p1, show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num] at ae
  obtain ⟨wpos, near⟩ := log_near _ _ (by linarith) ae
  have wposQ : 0 < binary64.value (Functions.add Functions.one v) := by exact_mod_cast wpos
  obtain ⟨Lf, Lb, Le, -⟩ := LogBound.log_bound _ ab af wposQ
  refine ⟨Lf, Lb, ?_⟩
  rw [show (2 : ℝ) ^ (-48 : ℤ) = 1 / 2 ^ 48 by norm_num] at Le
  have big : 1 / 5 ≤ |Real.log (1 + (binary64.value v : ℝ))| := by
    rcases far with h | h
    · have := Real.log_le_sub_one_of_pos p1
      rw [abs_of_neg (by linarith : Real.log (1 + (binary64.value v : ℝ)) < 0)]
      linarith
    · have := Real.one_sub_inv_le_log_of_pos p1
      have inv : (1 + (binary64.value v : ℝ))⁻¹ ≤ 4 / 5 := by
        have := inv_anti₀ (by norm_num) (show (5 / 4 : ℝ) ≤ 1 + (binary64.value v : ℝ) by linarith)
        rwa [show ((5 : ℝ) / 4)⁻¹ = 4 / 5 by norm_num] at this
      rw [abs_of_pos (by linarith : 0 < Real.log (1 + (binary64.value v : ℝ)))]
      linarith
  generalize Real.log (binary64.value (Functions.add Functions.one v) : ℝ) = lw at Le near
  generalize Real.log (1 + (binary64.value v : ℝ)) = L at near big ⊢
  generalize (binary64.value (Functions.log (Functions.add Functions.one v)) : ℝ) = res at Le ⊢
  have lwabs : |lw| ≤ |L| + 2 / 2 ^ 53 := by
    have := abs_sub_abs_le_abs_sub lw L
    linarith
  have e : res - L = (res - lw) + (lw - L) := by ring
  rw [e]
  have := abs_add_le (res - lw) (lw - L)
  nlinarith [abs_nonneg L]

/-- The ratio of `arith_log1p`: `V` over `a`, where `a` lies within `2 ^ -53` of `2 + V`, rounded. It lies within
`2.001 * 2 ^ -53` of `r = V / (2 + V)`, times `|r|`, plus `η`. `|r|` is at most `1 / 7`. -/
theorem ratio_near (V a ρ η : ℝ) (hV : |V| ≤ 1 / 4) (ha : |a - (2 + V)| ≤ (2 + V) * (1 / 2 ^ 53))
    (hρ : |ρ - V / a| ≤ |V / a| * (1 / 2 ^ 53) + η) :
    |ρ - V / (2 + V)| ≤ 2001 / 1000 / 2 ^ 53 * |V / (2 + V)| + η ∧ |V / (2 + V)| ≤ 1 / 7 := by
  rw [abs_le] at hV
  have Vp : (7 : ℝ) / 4 ≤ 2 + V := by linarith [hV.1]
  have apos : 0 < a := by
    rw [abs_le] at ha
    nlinarith [ha.1]
  have rabs : |V / (2 + V)| ≤ 1 / 7 := by
    rw [abs_div, abs_of_pos (by linarith : (0 : ℝ) < 2 + V), div_le_iff₀ (by linarith)]
    rw [abs_le]
    constructor <;> linarith [hV.1, hV.2]
  have qr : |V / a - V / (2 + V)| ≤ |V / a| * (1 / 2 ^ 53) := by
    have a0 : a ≠ 0 := apos.ne'
    have b0 : 2 + V ≠ 0 := by linarith
    have e : V / a - V / (2 + V) = V / a * ((2 + V - a) / (2 + V)) := by
      field_simp
    rw [e, abs_mul]
    apply mul_le_mul_of_nonneg_left _ (abs_nonneg _)
    rw [abs_div, abs_of_pos (by linarith : (0 : ℝ) < 2 + V), div_le_iff₀ (by linarith), abs_sub_comm]
    linarith
  refine ⟨?_, rabs⟩
  generalize V / a = q at hρ qr
  generalize V / (2 + V) = r at qr rabs ⊢
  have qb : |q| ≤ 10001 / 10000 * |r| := by
    have := abs_sub_abs_le_abs_sub q r
    nlinarith [abs_nonneg r, abs_nonneg q]
  have e : ρ - r = (ρ - q) + (q - r) := by ring
  rw [e]
  have := abs_add_le (ρ - q) (q - r)
  linarith [abs_nonneg r]

/-- The error budget of the inner branch of `arith_log1p` over the reals. `ρ` is the ratio, within its bound of `r`,
and `P` is the polynomial. `vs` holds the bits of `P`, and `t2` is the product of 2 and `ρ`. `B` is the product of
`t2` and `vs`. Each rounding adds at most `η`. `B` lies within `2 ^ -47` of `L`, times `|L|`, plus `64 * η`. -/
theorem log1p_combine (r ρ P L vs t2 B η : ℝ) (hη : 0 ≤ η)
    (hρ : |ρ - r| ≤ 2001 / 1000 / 2 ^ 53 * |r| + η) (P1 : 1 ≤ P) (P2 : P ≤ 103 / 100)
    (hL : |L - 2 * r * P| ≤ 2 * |r| * (82 / 10 / 2 ^ 53)) (hvs : |vs - P| ≤ 4 / 2 ^ 53)
    (ht2 : |t2 - 2 * ρ| ≤ |2 * ρ| * (1 / 2 ^ 53) + η)
    (hB : |B - t2 * vs| ≤ |t2 * vs| * (1 / 2 ^ 53) + η) :
    |B - L| ≤ 1 / 2 ^ 47 * |L| + 64 * η := by
  have ρabs : |ρ| ≤ |r| + (2001 / 1000 / 2 ^ 53 * |r| + η) := by
    have := abs_sub_abs_le_abs_sub ρ r
    linarith
  have two_ρ : |2 * ρ| = 2 * |ρ| := by rw [abs_mul, abs_two]
  have t2a : |t2 - 2 * r| ≤ 607 / 100 / 2 ^ 53 * |r| + 4 * η := by
    have e : t2 - 2 * r = (t2 - 2 * ρ) + 2 * (ρ - r) := by ring
    have h2 : |2 * (ρ - r)| = 2 * |ρ - r| := by rw [abs_mul, abs_two]
    rw [e]
    have := abs_add_le (t2 - 2 * ρ) (2 * (ρ - r))
    linarith [abs_nonneg r]
  have t2abs : |t2| ≤ 2 * |r| + (607 / 100 / 2 ^ 53 * |r| + 4 * η) := by
    have := abs_sub_abs_le_abs_sub t2 (2 * r)
    rw [abs_mul, abs_two] at this
    linarith
  have vsabs : |vs| ≤ 103 / 100 + 4 / 2 ^ 53 := by
    have := abs_sub_abs_le_abs_sub vs P
    rw [abs_of_pos (by linarith : 0 < P)] at this
    linarith
  have p1 : |(t2 - 2 * r) * vs| ≤ (607 / 100 / 2 ^ 53 * |r| + 4 * η) * (103 / 100 + 4 / 2 ^ 53) := by
    rw [abs_mul]
    exact mul_le_mul t2a vsabs (abs_nonneg _) (by linarith [abs_nonneg r])
  have p2 : |2 * r * (vs - P)| ≤ 2 * |r| * (4 / 2 ^ 53) := by
    rw [abs_mul, abs_mul, abs_two]
    exact mul_le_mul_of_nonneg_left hvs (by positivity)
  have p3 : |t2 * vs| ≤ (2 * |r| + (607 / 100 / 2 ^ 53 * |r| + 4 * η)) * (103 / 100 + 4 / 2 ^ 53) := by
    rw [abs_mul]
    exact mul_le_mul t2abs vsabs (abs_nonneg _) (by linarith [abs_nonneg r])
  have aP : |2 * r * P| = 2 * |r| * P := by rw [abs_mul, abs_mul, abs_two, abs_of_pos (by linarith : 0 < P)]
  have aP1 : 2 * |r| * 1 ≤ 2 * |r| * P := mul_le_mul_of_nonneg_left P1 (by positivity)
  have BL : |B - L| ≤ 33 / 2 ^ 53 * |r| + 6 * η := by
    have e : B - L = (B - t2 * vs) + ((t2 - 2 * r) * vs + 2 * r * (vs - P)) + (2 * r * P - L) := by ring
    rw [e]
    have := abs_add_three (B - t2 * vs) ((t2 - 2 * r) * vs + 2 * r * (vs - P)) (2 * r * P - L)
    have := abs_add_le ((t2 - 2 * r) * vs) (2 * r * (vs - P))
    have := abs_sub_comm (2 * r * P) L
    linarith [abs_nonneg r]
  have Lr : 2 * |r| - 164 / 10 / 2 ^ 53 * |r| ≤ |L| := by
    have := abs_sub_abs_le_abs_sub (2 * r * P) L
    have := abs_sub_comm (2 * r * P) L
    linarith
  linarith [abs_nonneg r, abs_nonneg L]

/-- `arith_log1p` of a finite value `V` from above -1 to `2 ^ 1022` lies within `2 ^ -47` of `log (1 + V)`, times its
size, plus `2 ^ -1069`. Its bits are finite and below `2 ^ 64`. -/
theorem log1p_bound (v : Nat) (hv : v < 2 ^ 64) (fv : binary64.finite v = true)
    (lo : (-1 : ℝ) < (binary64.value v : ℝ)) (hi : (binary64.value v : ℝ) ≤ 2 ^ (1022 : ℤ)) :
    binary64.finite (Functions.log1p v) = true ∧ Functions.log1p v < 2 ^ 64 ∧
      |(binary64.value (Functions.log1p v) : ℝ) - Real.log (1 + (binary64.value v : ℝ))| ≤
        1 / 2 ^ 47 * |Real.log (1 + (binary64.value v : ℝ))| + (2 : ℝ) ^ (-1069 : ℤ) := by
  obtain ⟨qf, qv, mf, mv⟩ := quarter_facts
  have ltq : Functions.lt v (Functions.lit (-1 / 4)) = decide (binary64.value v < -1 / 4) := by
    unfold Functions.lt
    rw [Floor.lt_finite v _ fv mf, mv]
  have gtq : Functions.gt v (Functions.lit (1 / 4)) = decide (1 / 4 < binary64.value v) := by
    unfold Functions.gt Format.gt
    rw [Floor.lt_finite _ v qf fv, qv]
  have η0 : (0 : ℝ) ≤ 2 ^ (-1075 : ℤ) := by positivity
  have η1 := ExpBound.tiny_le
  have e69 : (2 : ℝ) ^ (-1069 : ℤ) = 64 * 2 ^ (-1075 : ℤ) := by
    rw [show (-1069 : ℤ) = 6 + -1075 by norm_num, zpow_add₀ (by norm_num)]
    norm_num
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have g1 : (1 : ℝ) ≤ 2 ^ (1023 : ℤ) := one_le_zpow₀ (by norm_num) (by norm_num)
  unfold Functions.log1p
  rw [ltq, gtq, ← Bool.decide_or]
  by_cases far : binary64.value v < -1 / 4 ∨ 1 / 4 < binary64.value v
  · rw [ite_eq_left (decide_eq_true far)]
    have farR : (binary64.value v : ℝ) < -1 / 4 ∨ 1 / 4 < (binary64.value v : ℝ) := by
      rcases far with h | h
      · left
        have := (Rat.cast_lt (K := ℝ)).mpr h
        push_cast at this
        linarith
      · right
        have := (Rat.cast_lt (K := ℝ)).mpr h
        push_cast at this
        linarith
    obtain ⟨f, b, e⟩ := log1p_outer v hv fv lo hi farR
    refine ⟨f, b, le_trans e ?_⟩
    have : (0 : ℝ) ≤ 2 ^ (-1069 : ℤ) := by positivity
    linarith
  · rw [ite_eq_right (by simp only [decide_eq_true_eq]; exact far)]
    push Not at far
    have hV : |(binary64.value v : ℝ)| ≤ 1 / 4 := by
      have h1 := (Rat.cast_le (K := ℝ)).mpr far.1
      have h2 := (Rat.cast_le (K := ℝ)).mpr far.2
      push_cast at h1 h2
      rw [abs_le]
      constructor <;> linarith
    have hV' := abs_le.mp hV
    dsimp only
    obtain ⟨twf, twv, -⟩ := CbrtBound.two_facts
    have twR : (binary64.value Functions.two : ℝ) = 2 := by
      rw [twv]
      norm_num
    have Vp : (0 : ℝ) < 2 + (binary64.value v : ℝ) := by linarith [hV'.1]
    -- the sum `2 + V`
    obtain ⟨af, -, ae⟩ := Absolute.add_rel0 _ _ twf fv
      (by
        rw [twR]
        right
        rw [abs_of_pos Vp]
        exact le_trans (zpow_le_one_of_nonpos₀ (by norm_num) (by norm_num)) (by linarith [hV'.1]))
      (by
        rw [twR, abs_of_pos Vp]
        exact le_trans (show 2 + (binary64.value v : ℝ) ≤ 3 by linarith [hV'.2])
          (le_trans (by norm_num) ExpBound.k_le))
    rw [twR, abs_of_pos Vp, u] at ae
    have apos : (0 : ℝ) < (binary64.value (Functions.add Functions.two v) : ℝ) := by
      rw [abs_le] at ae
      nlinarith [ae.1]
    have alo : (17 / 10 : ℝ) ≤ (binary64.value (Functions.add Functions.two v) : ℝ) := by
      rw [abs_le] at ae
      nlinarith [ae.1, hV'.1]
    have anz : binary64.value (Functions.add Functions.two v) ≠ 0 := by
      intro h
      rw [h, Rat.cast_zero] at apos
      exact lt_irrefl _ apos
    -- the ratio
    obtain ⟨ρf, -, ρe⟩ := Absolute.div_abs _ _ fv af anz
      (by
        rw [abs_div, abs_of_pos apos, div_le_iff₀ apos]
        refine le_trans hV ?_
        calc (1 : ℝ) / 4 ≤ 1 * (17 / 10) := by norm_num
          _ ≤ 2 ^ (1023 : ℤ) * (binary64.value (Functions.add Functions.two v) : ℝ) :=
            mul_le_mul g1 alo (by norm_num) (by positivity))
    rw [u] at ρe
    obtain ⟨ρr, rabs⟩ := ratio_near _ _ _ _ hV ae ρe
    set r := (binary64.value v : ℝ) / (2 + (binary64.value v : ℝ)) with hr
    have ρabs : |(binary64.value (Functions.div v (Functions.add Functions.two v)) : ℝ)| ≤ 3 / 20 := by
      have := abs_sub_abs_le_abs_sub (binary64.value (Functions.div v (Functions.add Functions.two v)) : ℝ) r
      have := mul_le_mul_of_nonneg_left rabs (show (0 : ℝ) ≤ 2001 / 1000 / 2 ^ 53 by positivity)
      linarith
    -- the square of the ratio
    obtain ⟨sf, -, se⟩ := Absolute.mul_abs _ _ ρf ρf
      (by
        rw [abs_mul]
        exact le_trans (mul_le_mul ρabs ρabs (abs_nonneg _) (by norm_num)) (le_trans (by norm_num) g1))
    rw [u] at se
    have X : |r ^ 2| ≤ 1 / 32 := by
      rw [abs_pow]
      exact le_trans (pow_le_pow_left₀ (abs_nonneg r) rabs 2) (by norm_num)
    have σX : |(binary64.value (Functions.mul (Functions.div v (Functions.add Functions.two v))
        (Functions.div v (Functions.add Functions.two v))) : ℝ) - r ^ 2| ≤ 1 / 2 ^ 54 := by
      generalize (binary64.value (Functions.mul (Functions.div v (Functions.add Functions.two v))
        (Functions.div v (Functions.add Functions.two v))) : ℝ) = σ at se ⊢
      generalize (binary64.value (Functions.div v (Functions.add Functions.two v)) : ℝ) = ρ at se ρr ρabs
      have p : |ρ * ρ| ≤ 9 / 400 := by
        rw [abs_mul]
        have := mul_le_mul ρabs ρabs (abs_nonneg _) (by norm_num)
        linarith
      have re' : |ρ - r| ≤ 2001 / 1000 / 2 ^ 53 * (1 / 7) + 1 / 2 ^ 60 := by
        have := mul_le_mul_of_nonneg_left rabs (show (0 : ℝ) ≤ 2001 / 1000 / 2 ^ 53 by positivity)
        linarith
      have ρr2 : |ρ + r| ≤ 3 / 10 := by
        have := abs_add_le ρ r
        linarith
      have d : |(ρ - r) * (ρ + r)| ≤ (2001 / 1000 / 2 ^ 53 * (1 / 7) + 1 / 2 ^ 60) * (3 / 10) := by
        rw [abs_mul]
        exact mul_le_mul re' ρr2 (abs_nonneg _) (by positivity)
      have e : σ - r ^ 2 = (σ - ρ * ρ) + (ρ - r) * (ρ + r) := by ring
      rw [e]
      have := abs_add_le (σ - ρ * ρ) ((ρ - r) * (ρ + r))
      have := mul_le_mul_of_nonneg_right p (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
      linarith
    -- the series and its tail
    obtain ⟨vf, -, ve⟩ := LogBound.log_series _ sf (r ^ 2) X σX
    have r2 : r ^ 2 ≤ 3 / 100 := by
      rw [abs_of_nonneg (sq_nonneg r)] at X
      have := pow_le_pow_left₀ (abs_nonneg r) rabs 2
      rw [sq_abs] at this
      linarith
    obtain ⟨P1, P2⟩ := LogBound.poly_bounds (r ^ 2) (sq_nonneg r) r2
    have tail := LogBound.log_tail r (by linarith)
    have vsabs : |(binary64.value (Functions.logSeries (Functions.mul (Functions.div v (Functions.add Functions.two v))
        (Functions.div v (Functions.add Functions.two v)))) : ℝ)| ≤ 1031 / 1000 := by
      have := abs_sub_abs_le_abs_sub
        (binary64.value (Functions.logSeries (Functions.mul (Functions.div v (Functions.add Functions.two v))
          (Functions.div v (Functions.add Functions.two v)))) : ℝ) (LogBound.logPoly (r ^ 2))
      rw [abs_of_pos (by linarith : 0 < LogBound.logPoly (r ^ 2))] at this
      linarith
    -- twice the ratio
    obtain ⟨tf, -, te⟩ := Absolute.mul_abs _ _ twf ρf
      (by
        rw [twR, abs_mul, abs_two]
        exact le_trans (by linarith) g1)
    rw [twR, u] at te
    have t2abs : |(binary64.value (Functions.mul Functions.two (Functions.div v (Functions.add Functions.two v))) : ℝ)|
        ≤ 31 / 100 := by
      have := abs_sub_abs_le_abs_sub
        (binary64.value (Functions.mul Functions.two (Functions.div v (Functions.add Functions.two v))) : ℝ)
        (2 * (binary64.value (Functions.div v (Functions.add Functions.two v)) : ℝ))
      rw [abs_mul, abs_two] at this te
      linarith
    -- the product
    obtain ⟨Bf, Bb, Be⟩ := Absolute.mul_abs _ _ tf vf
      (by
        rw [abs_mul]
        exact le_trans (mul_le_mul t2abs vsabs (abs_nonneg _) (by norm_num)) (le_trans (by norm_num) g1))
    rw [u] at Be
    refine ⟨Bf, Bb, ?_⟩
    have hlog : Real.log (1 + (binary64.value v : ℝ)) = Real.log (1 + r) - Real.log (1 - r) := by
      have rabs' := abs_le.mp rabs
      have b0 : 2 + (binary64.value v : ℝ) ≠ 0 := Vp.ne'
      have e : 1 + (binary64.value v : ℝ) = (1 + r) / (1 - r) := by
        rw [hr]
        field_simp
        ring
      rw [e, Real.log_div (by linarith [rabs'.1]) (by linarith [rabs'.2])]
    rw [hlog, e69]
    exact log1p_combine r _ (LogBound.logPoly (r ^ 2)) _ _ _ _ _ η0 ρr P1 P2 tail ve te Be

/-- `log2E` times `log 2` lies within `2 ^ -55` of 1. -/
theorem log2E_near : |(6497320848556798 / 2 ^ 52 : ℝ) * Real.log 2 - 1| ≤ 1 / 2 ^ 55 := by
  have h := ExpBound.log_two_near
  rw [show (2 : ℝ) ^ (-84 : ℤ) = 1 / 2 ^ 84 by norm_num] at h
  have c : |(6497320848556798 / 2 ^ 52 : ℝ) * ((ExpBound.ln2HighValue + ExpBound.ln2LowValue : Rat) : ℝ) - 1| ≤
      15 / 10 ^ 18 := by
    unfold ExpBound.ln2HighValue ExpBound.ln2LowValue
    push_cast
    rw [pow2_real, pow2_real, abs_le]
    constructor <;> norm_num
  generalize Real.log 2 = l2 at h ⊢
  generalize ((ExpBound.ln2HighValue + ExpBound.ln2LowValue : Rat) : ℝ) = c2 at h c
  rw [abs_le] at h c ⊢
  constructor <;> nlinarith [h.1, h.2, c.1, c.2]

/-- The error budget of `arith_log2`. `w` is the share of `log2 V` below its whole part `P`, from 0 to below 1. `y`
holds `w * log 2` within `2 ^ -48` of its size. `z` holds `y * c` and `res` holds `P + z`, each within one rounding.
`res` lies within `2 ^ -47` of `P + w`, times the size of `P + w` plus 1. Where `P` is not -1 or `w` is 0, `w` is at
most the size of `P + w`, and the bound is relative. -/
theorem log2_combine (l c w y z res η : ℝ) (P : ℤ) (hl : 0 < l) (hc : 0 < c) (near : |c * l - 1| ≤ 1 / 2 ^ 55)
    (w0 : 0 ≤ w) (w1 : w < 1) (hy : |y - w * l| ≤ 1 / 2 ^ 48 * (w * l)) (hz : |z - y * c| ≤ |y * c| * (1 / 2 ^ 53))
    (η1 : η ≤ 1 / 2 ^ 60) (hs : |res - ((P : ℝ) + z)| ≤ |(P : ℝ) + z| * (1 / 2 ^ 53) + η) :
    |res - ((P : ℝ) + w)| ≤ 1 / 2 ^ 47 * (|(P : ℝ) + w| + 1) ∧
      (0 ≤ P ∨ P ≤ -2 ∨ w = 0 → |res - ((P : ℝ) + w)| ≤ 1 / 2 ^ 47 * |(P : ℝ) + w| + η) := by
  have k1 := (abs_le.mp near).2
  have k0 := (abs_le.mp near).1
  have wk : w * (c * l) ≤ w * (1 + 1 / 2 ^ 55) := mul_le_mul_of_nonneg_left (by linarith) w0
  have a1 : |y * c - w * (c * l)| ≤ 1 / 2 ^ 48 * (w * (c * l)) := by
    rw [show y * c - w * (c * l) = c * (y - w * l) by ring, abs_mul, abs_of_pos hc]
    have := mul_le_mul_of_nonneg_left hy hc.le
    linarith [show c * (1 / 2 ^ 48 * (w * l)) = 1 / 2 ^ 48 * (w * (c * l)) by ring]
  have a2 : |w * (c * l) - w| ≤ w * (1 / 2 ^ 55) := by
    rw [show w * (c * l) - w = w * (c * l - 1) by ring, abs_mul, abs_of_nonneg w0]
    exact mul_le_mul_of_nonneg_left near w0
  have a3 : |y * c| ≤ w * (c * l) + 1 / 2 ^ 48 * (w * (c * l)) := by
    have := abs_sub_abs_le_abs_sub (y * c) (w * (c * l))
    have : 0 ≤ w * (c * l) := mul_nonneg w0 (by positivity)
    rw [abs_of_nonneg this] at *
    linarith
  have zw : |z - w| ≤ 105 / 100 / 2 ^ 48 * w := by
    have e : z - w = (z - y * c) + (y * c - w * (c * l)) + (w * (c * l) - w) := by ring
    rw [e]
    have := abs_add_three (z - y * c) (y * c - w * (c * l)) (w * (c * l) - w)
    have := mul_le_mul_of_nonneg_right a3 (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    nlinarith
  have sum : |(P : ℝ) + z| ≤ |(P : ℝ) + w| + 105 / 100 / 2 ^ 48 * w := by
    have := abs_add_le ((P : ℝ) + w) (z - w)
    rw [show (P : ℝ) + w + (z - w) = (P : ℝ) + z by ring] at this
    linarith
  have total : |res - ((P : ℝ) + w)| ≤ |(P : ℝ) + w| * (1 / 2 ^ 53) + 106 / 100 / 2 ^ 48 * w + η := by
    have e : res - ((P : ℝ) + w) = (res - ((P : ℝ) + z)) + (z - w) := by ring
    rw [e]
    have := abs_add_le (res - ((P : ℝ) + z)) (z - w)
    have := mul_le_mul_of_nonneg_right sum (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    have w1' : 105 / 100 / 2 ^ 48 * w * (1 / 2 ^ 53) ≤ 1 / 100 / 2 ^ 48 * w := by
      have : (0 : ℝ) ≤ w := w0
      nlinarith
    linarith
  have L0 := abs_nonneg ((P : ℝ) + w)
  constructor
  · linarith
  · intro h
    have wL : w ≤ |(P : ℝ) + w| := by
      rcases h with h | h | h
      · have : (0 : ℝ) ≤ P := by exact_mod_cast h
        rw [abs_of_nonneg (by linarith)]
        linarith
      · have : (P : ℝ) ≤ -2 := by exact_mod_cast h
        rw [abs_of_neg (by linarith)]
        linarith
      · rw [h]
        exact abs_nonneg _
    linarith

/-- `arith_log2` of finite bits of a value `V` above 0 is finite and below `2 ^ 64`. It lies within `2 ^ -47` of
`log V / log 2`, times its size plus 1. Where `V` is at most `1 / 2` or at least 1, the bound is `2 ^ -47` times the
size, plus `2 ^ -1075`. -/
theorem log2_bound (v : Nat) (hv : v < 2 ^ 64) (fv : binary64.finite v = true) (pos : 0 < binary64.value v) :
    binary64.finite (Functions.log2 v) = true ∧ Functions.log2 v < 2 ^ 64 ∧
      |(binary64.value (Functions.log2 v) : ℝ) - Real.log (binary64.value v : ℝ) / Real.log 2| ≤
        1 / 2 ^ 47 * (|Real.log (binary64.value v : ℝ) / Real.log 2| + 1) ∧
      ((binary64.value v : ℝ) ≤ 1 / 2 ∨ 1 ≤ (binary64.value v : ℝ) →
        |(binary64.value (Functions.log2 v) : ℝ) - Real.log (binary64.value v : ℝ) / Real.log 2| ≤
          1 / 2 ^ 47 * |Real.log (binary64.value v : ℝ) / Real.log 2| + (2 : ℝ) ^ (-1075 : ℤ)) := by
  obtain ⟨zf, zv, -⟩ := Round.zero_facts false
  have zbits : Functions.zero = binary64.zero false := rfl
  have notLe : Functions.le v Functions.zero = false := by
    unfold Functions.le Format.le
    rw [zbits, Floor.lt_finite v _ fv zf, Round.eq_finite v _ fv zf, zv]
    simp only [Bool.or_eq_false_iff, decide_eq_false_iff_not]
    exact ⟨Rat.not_lt.mpr (Rat.le_of_lt pos), fun h => absurd h (Rat.ne_of_gt pos)⟩
  have size := log_size v hv fv pos
  obtain ⟨n, n1, n2, mf, mb, mv, back⟩ := Scale.frexp_value v hv fv (Rat.ne_of_gt pos)
  have sv : binary64.sign v = false := by
    cases h : binary64.sign v
    · rfl
    · exfalso
      have : binary64.value v ≤ 0 := by
        rw [back, mv, h]
        simp only [signOf, ↓reduceIte]
        have : (0 : Rat) ≤ (n : Rat) * pow2 (-53) * pow2 (Functions.frexp v).2 :=
          Rat.mul_nonneg (Rat.mul_nonneg (by exact_mod_cast Nat.zero_le n) (Rat.le_of_lt (pow2_pos _)))
            (Rat.le_of_lt (pow2_pos _))
        rw [show (-1 : Rat) * (n : Rat) * pow2 (-53) * pow2 (Functions.frexp v).2 =
          -((n : Rat) * pow2 (-53) * pow2 (Functions.frexp v).2) by ring]
        linarith
      exact absurd pos (Rat.not_lt.mpr this)
  rw [sv] at mv
  unfold Functions.log2
  rw [notLe]
  simp only [Bool.false_eq_true, ↓reduceIte]
  rcases hq : Functions.frexp v with ⟨m, power⟩
  rw [hq] at mf mb mv back
  dsimp only
  obtain ⟨twf, twv, -⟩ := CbrtBound.two_facts
  -- the double of the fraction is exact
  have L53 : n.log2 < 53 := (Nat.log2_lt (by omega)).mpr n2
  obtain ⟨Mf, Mv, Mb⟩ := RoundEven.mul_value m Functions.two mf twf false n (-52) n2 (by decide) (by omega)
    (by
      rw [mv, twv, show (-52 : Int) = -53 + 1 by decide, pow2_add]
      simp only [signOf, Bool.false_eq_true, ↓reduceIte]
      norm_num [pow2]
      ring)
  have mdef : Functions.mul m Functions.two = binary64.mul m Functions.two := rfl
  rw [← mdef] at Mf Mv Mb
  have MR : (binary64.value (Functions.mul m Functions.two) : ℝ) = (n : ℝ) / 2 ^ 52 := by
    rw [Mv, mv, twv]
    simp only [signOf, Bool.false_eq_true, ↓reduceIte]
    push_cast
    rw [pow2_real, show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num]
    ring
  have nlo : (2 : ℝ) ^ 52 ≤ n := by exact_mod_cast n1
  have nhi : (n : ℝ) + 1 ≤ 2 ^ 53 := by exact_mod_cast n2
  have M1 : (1 : ℝ) ≤ (n : ℝ) / 2 ^ 52 := by
    rw [le_div_iff₀ (by positivity)]
    linarith
  have M2 : (n : ℝ) / 2 ^ 52 < 2 := by
    rw [div_lt_iff₀ (by positivity)]
    linarith
  have Mpos : 0 < binary64.value (Functions.mul m Functions.two) := by
    have : (0 : ℝ) < (binary64.value (Functions.mul m Functions.two) : ℝ) := by rw [MR]; linarith
    exact_mod_cast this
  -- the logarithm of the double
  obtain ⟨lf, -, le, lz⟩ := LogBound.log_bound _ Mb Mf Mpos
  rw [MR] at le
  have l2 : 0 < Real.log 2 := Real.log_pos (by norm_num)
  have near2 := LogBound.lnTwo_near
  have e2 : ((LogBound.lnTwoValue : Rat) : ℝ) = 6243314768165359 / 2 ^ 53 := by
    unfold LogBound.lnTwoValue
    push_cast
    rw [pow2_real]
    norm_num
  rw [e2, abs_le] at near2
  have l2lo : (69 / 100 : ℝ) < Real.log 2 := by linarith [near2.1]
  have l2hi : Real.log 2 < 7 / 10 := by linarith [near2.2]
  have lam0 : 0 ≤ Real.log ((n : ℝ) / 2 ^ 52) := Real.log_nonneg M1
  have lam1 : Real.log ((n : ℝ) / 2 ^ 52) < Real.log 2 := Real.log_lt_log (by linarith) M2
  rw [abs_of_nonneg lam0, show (2 : ℝ) ^ (-48 : ℤ) = 1 / 2 ^ 48 by norm_num] at le
  have yabs : |(binary64.value (Functions.log (Functions.mul m Functions.two)) : ℝ)| ≤ 1 := by
    have := abs_sub_abs_le_abs_sub (binary64.value (Functions.log (Functions.mul m Functions.two)) : ℝ)
      (Real.log ((n : ℝ) / 2 ^ 52))
    rw [abs_of_nonneg lam0] at this
    have : 1 / 2 ^ 48 * Real.log ((n : ℝ) / 2 ^ 52) ≤ 1 / 2 ^ 48 := by
      have : Real.log ((n : ℝ) / 2 ^ 52) ≤ 1 := by linarith
      linarith
    linarith
  -- the product by `log2E`
  obtain ⟨cf, -, cv⟩ := ExpBound.log2E_facts
  have CR : (binary64.value Functions.log2E : ℝ) = 6497320848556798 / 2 ^ 52 := by
    rw [cv]
    unfold ExpBound.log2EValue
    push_cast
    rw [pow2_real]
    norm_num
  have g1023 : (1024 : ℝ) ≤ 2 ^ (1023 : ℤ) := ExpBound.k_le
  obtain ⟨zf', -, ze⟩ := Absolute.mul_rel0 _ _ lf cf
    (by
      rw [CR]
      rcases lz with h | h
      · left
        rw [h, zero_mul]
      · right
        rw [abs_mul, abs_of_pos (by norm_num : (0 : ℝ) < 6497320848556798 / 2 ^ 52)]
        have := mul_le_mul_of_nonneg_right h (show (0 : ℝ) ≤ 6497320848556798 / 2 ^ 52 by norm_num)
        refine le_trans ?_ this
        refine le_trans (zpow_le_zpow_right₀ (by norm_num) (show (-1022 : ℤ) ≤ -113 by norm_num)) ?_
        norm_num)
    (by
      rw [CR, abs_mul, abs_of_pos (by norm_num : (0 : ℝ) < 6497320848556798 / 2 ^ 52)]
      have := mul_le_mul_of_nonneg_right yabs (show (0 : ℝ) ≤ 6497320848556798 / 2 ^ 52 by norm_num)
      refine le_trans this (le_trans ?_ g1023)
      norm_num)
  rw [CR, show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num] at ze
  -- the whole part
  have VR : (binary64.value v : ℝ) = (n : ℝ) / 2 ^ 52 * (2 : ℝ) ^ (power - 1) := by
    rw [back, mv]
    simp only [signOf, Bool.false_eq_true, ↓reduceIte]
    push_cast
    rw [pow2_real, pow2_real, zpow_sub₀ (by norm_num), zpow_one, show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num]
    field_simp
  generalize power - 1 = P at VR ⊢
  have hlog : Real.log (binary64.value v : ℝ) = Real.log ((n : ℝ) / 2 ^ 52) + (P : ℝ) * Real.log 2 := by
    rw [VR, Real.log_mul (by positivity) (zpow_ne_zero _ (by norm_num)), Real.log_zpow]
  have Pu : (P : ℝ) ≤ 1200 := by
    by_contra h
    push Not at h
    have := mul_lt_mul_of_pos_right h l2
    have := (abs_le.mp size).2
    linarith
  have Pl : (-1200 : ℝ) ≤ P := by
    by_contra h
    push Not at h
    have := mul_lt_mul_of_pos_right h l2
    have := (abs_le.mp size).1
    linarith
  have PuZ : P ≤ 1200 := by exact_mod_cast Pu
  have PlZ : -1200 ≤ P := by exact_mod_cast Pl
  obtain ⟨of', -, ov'⟩ := LogBound.int_exact P 0 (by omega) (by decide) (by decide)
  rw [pow2_zero, Rat.mul_one] at of' ov'
  have oi : Functions.ofInt P = binary64.round (P : Rat) := rfl
  rw [oi]
  have ER : (binary64.value (binary64.round (P : Rat)) : ℝ) = (P : ℝ) := by
    rw [ov', Rat.cast_intCast]
  have zabs : |(binary64.value (Functions.mul (Functions.log (Functions.mul m Functions.two)) Functions.log2E) : ℝ)|
      ≤ 2 := by
    have := abs_sub_abs_le_abs_sub
      (binary64.value (Functions.mul (Functions.log (Functions.mul m Functions.two)) Functions.log2E) : ℝ)
      ((binary64.value (Functions.log (Functions.mul m Functions.two)) : ℝ) * (6497320848556798 / 2 ^ 52))
    rw [abs_mul, abs_of_pos (by norm_num : (0 : ℝ) < 6497320848556798 / 2 ^ 52)] at this ze
    have := mul_le_mul_of_nonneg_right yabs (show (0 : ℝ) ≤ 6497320848556798 / 2 ^ 52 by norm_num)
    have := mul_le_mul_of_nonneg_right this (show (0 : ℝ) ≤ 1 / 2 ^ 53 by norm_num)
    linarith
  -- the sum
  obtain ⟨sf, sb, se⟩ := Absolute.add_abs _ _ of' zf'
    (by
      rw [ER]
      have s1 := abs_add_le (P : ℝ)
        (binary64.value (Functions.mul (Functions.log (Functions.mul m Functions.two)) Functions.log2E) : ℝ)
      have s2 : |(P : ℝ)| ≤ 1200 := abs_le.mpr ⟨Pl, Pu⟩
      exact le_trans s1 (le_trans (add_le_add s2 zabs) (le_trans (by norm_num) (show (2048 : ℝ) ≤ 2 ^ (1023 : ℤ) from
        le_trans (by norm_num : (2048 : ℝ) ≤ 2 ^ (11 : ℤ)) (zpow_le_zpow_right₀ (by norm_num) (by norm_num))))))
  rw [ER, show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num] at se
  refine ⟨sf, sb, ?_⟩
  have hw : Real.log (binary64.value v : ℝ) / Real.log 2 = (P : ℝ) + Real.log ((n : ℝ) / 2 ^ 52) / Real.log 2 := by
    rw [hlog]
    field_simp
    ring
  have hy : |(binary64.value (Functions.log (Functions.mul m Functions.two)) : ℝ) -
      Real.log ((n : ℝ) / 2 ^ 52) / Real.log 2 * Real.log 2| ≤
        1 / 2 ^ 48 * (Real.log ((n : ℝ) / 2 ^ 52) / Real.log 2 * Real.log 2) := by
    rw [div_mul_cancel₀ _ l2.ne']
    exact le
  obtain ⟨A, B⟩ := log2_combine (Real.log 2) (6497320848556798 / 2 ^ 52) _ _ _ _ _ P l2 (by norm_num) log2E_near
    (div_nonneg lam0 l2.le) ((div_lt_one l2).mpr lam1) hy ze ExpBound.tiny_le se
  rw [hw]
  refine ⟨A, fun h => B ?_⟩
  have pw : ∀ k : ℤ, k ≤ -1 → (n : ℝ) / 2 ^ 52 * (2 : ℝ) ^ k < 1 := by
    intro k hk
    have : (2 : ℝ) ^ k ≤ 2 ^ (-1 : ℤ) := zpow_le_zpow_right₀ (by norm_num) hk
    calc (n : ℝ) / 2 ^ 52 * (2 : ℝ) ^ k < 2 * 2 ^ (-1 : ℤ) := mul_lt_mul M2 this (by positivity) (by norm_num)
      _ = 1 := by norm_num
  rcases h with h | h
  · rcases le_or_gt 0 P with p | p
    · exact Or.inl p
    · rcases eq_or_lt_of_le (show P ≤ -1 by omega) with e | e
      · right
        right
        rw [VR, e] at h
        norm_num at h
        have : (n : ℝ) / 2 ^ 52 = 1 := by linarith
        rw [this, Real.log_one, zero_div]
      · exact Or.inr (Or.inl (by omega))
  · left
    by_contra p
    push Not at p
    have := pw P (by omega)
    rw [← VR] at this
    linarith

end Arith.LogFamily
