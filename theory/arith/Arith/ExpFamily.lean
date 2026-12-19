import Arith.PowBound

/-!
# arith, the functions over the exponential

`arith_exp2` splits its power `P` into its floor `W` and the fraction `f = P - W` from 0 to below 1. It takes `exp`
of `f` times the bits of `log 2`, and scales that by `2 ^ W`. The scale is exact where the result is normal.

- `exp2_frac`. The rounded fraction times the bits of `log 2` lies within `2 ^ -51` of `f * log 2`.
- `exp2_scale`. `exp` of that lies within `2 ^ -48` of `exp (f * log 2)`, times its size.
- `exp2_zero`. Where the rounded fraction is 0, 1 lies within `2 ^ -48` of `exp (f * log 2)`, times its size.
- `exp2_bound`. `arith_exp2` of a power `P` from -1021 to 1022 lies within `2 ^ -48` of `2 ^ P`, times `2 ^ P`.

`arith_expm1` takes `exp P - 1` where `P` is past `1 / 2` in size. Below that, it runs a loop from the term 18 down
to 2, and the sum becomes `1 + P / term * sum`. The result is `P` times the sum.

- `expm1Real`, `expm1Real_sum`, `expm1Real_near`. The real loop is the series of `exp P` less 1, over `P`, to the
  term 18. Times `P`, it lies within `2 ^ -60` of `exp P - 1`, times `|P|`.
- `expm1_size`. Where `P` is at most `1 / 2` in size, `exp P - 1` is at least `2 / 3` of `|P|` in size.
- `expm1_step_real`, `expm1_step`, `expm1_steps`. Each step on bits stays within `3 * 2 ^ -53` of the real step.
- `expm1_far`, `expm1_inner`. The error budget of each branch.
- `expm1_bound`. `arith_expm1` of a power `P` from -708 to 708 lies within `2 ^ -47` of `exp P - 1`, times its size,
  plus `2 ^ -1075`.
-/

namespace Arith.ExpFamily

open Arith Arith.Exact Arith.Real

/-- `fh` holds `f` within one rounding, and `t` holds `fh * c` within one rounding. `c` lies within `2 ^ -55` of `l`.
`t` then lies within `2 ^ -51` of `f * l`. -/
theorem exp2_frac (f fh c l t η : ℝ) (f0 : 0 ≤ f) (f1 : f < 1) (c0 : 0 < c) (c1 : c ≤ 7 / 10)
    (hc : |c - l| ≤ 1 / 2 ^ 55) (η0 : 0 ≤ η) (η1 : η ≤ 1 / 2 ^ 60) (hfh : |fh - f| ≤ |f| * (1 / 2 ^ 53) + η)
    (ht : |t - fh * c| ≤ |fh * c| * (1 / 2 ^ 53) + η) :
    |t - f * l| ≤ 1 / 2 ^ 51 := by
  rw [abs_of_nonneg f0] at hfh
  have fhabs : |fh| ≤ 101 / 100 := by
    have := abs_sub_abs_le_abs_sub fh f
    rw [abs_of_nonneg f0] at this
    linarith
  have a : |fh * c| ≤ 71 / 100 := by
    rw [abs_mul, abs_of_pos c0]
    have := mul_le_mul fhabs c1 c0.le (by norm_num)
    linarith
  have b : |(fh - f) * c| ≤ (1 / 2 ^ 53 + η) * (7 / 10) := by
    rw [abs_mul, abs_of_pos c0]
    exact mul_le_mul (by linarith) c1 c0.le (by positivity)
  have d : |f * (c - l)| ≤ 1 / 2 ^ 55 := by
    rw [abs_mul, abs_of_nonneg f0]
    have := mul_le_mul f1.le hc (abs_nonneg _) (by norm_num)
    linarith
  have e : t - f * l = (t - fh * c) + (fh - f) * c + f * (c - l) := by ring
  rw [e]
  have := abs_add_three (t - fh * c) ((fh - f) * c) (f * (c - l))
  have := mul_le_mul_of_nonneg_right a (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
  linarith

/-- `s` lies within `2 ^ -51` of `t`, and `r` lies within `2 ^ -49` of `exp s`, times `exp s`. `r` then lies within
`2 ^ -48` of `exp t`, times `exp t`. -/
theorem exp2_scale (t s r : ℝ) (hs : |s - t| ≤ 1 / 2 ^ 51) (hr : |r - Real.exp s| ≤ 1 / 2 ^ 49 * Real.exp s) :
    |r - Real.exp t| ≤ 1 / 2 ^ 48 * Real.exp t := by
  have E0 : 0 < Real.exp t := Real.exp_pos t
  have d1 : |s - t| ≤ 1 := le_trans hs (by norm_num)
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
  have h4 : 1 / 2 ^ 49 * (1 + 2 * |s - t|) + 2 * |s - t| ≤ 1 / 2 ^ 48 := by linarith
  have h5 := mul_le_mul_of_nonneg_left h4 E0.le
  nlinarith

/-- 0 holds `f` within one rounding. `f` is then at most `2 * η`, and 1 lies within `2 ^ -48` of `exp (f * l)`, times
its size. -/
theorem exp2_zero (f l η : ℝ) (f0 : 0 ≤ f) (l0 : 0 < l) (l1 : l ≤ 7 / 10) (η1 : η ≤ 1 / 2 ^ 60)
    (hfh : |0 - f| ≤ |f| * (1 / 2 ^ 53) + η) :
    |1 - Real.exp (f * l)| ≤ 1 / 2 ^ 48 * Real.exp (f * l) := by
  rw [zero_sub, abs_neg, abs_of_nonneg f0] at hfh
  have fs : f ≤ 2 * η := by linarith
  have fl : |f * l| ≤ 7 / 5 * η := by
    rw [abs_of_nonneg (mul_nonneg f0 l0.le)]
    have := mul_le_mul fs l1 l0.le (by linarith)
    linarith
  have ed := Real.abs_exp_sub_one_le (le_trans fl (by linarith))
  have E1 : 1 ≤ Real.exp (f * l) := Real.one_le_exp (mul_nonneg f0 l0.le)
  rw [abs_sub_comm]
  linarith

/-- `arith_exp2` of finite bits of a power `P` from -1021 to 1022 is finite and below `2 ^ 64`. It lies within
`2 ^ -48` of `2 ^ P`, times `2 ^ P`. -/
theorem exp2_bound (p : Nat) (hp : p < 2 ^ 64) (fp : binary64.finite p = true)
    (lo : (-1021 : ℝ) ≤ (binary64.value p : ℝ)) (hi : (binary64.value p : ℝ) ≤ 1022) :
    binary64.finite (Functions.exp2 p) = true ∧ Functions.exp2 p < 2 ^ 64 ∧
      |(binary64.value (Functions.exp2 p) : ℝ) - (2 : ℝ) ^ (binary64.value p : ℝ)| ≤
        1 / 2 ^ 48 * (2 : ℝ) ^ (binary64.value p : ℝ) := by
  have loQ : (-1021 : Rat) ≤ binary64.value p := by exact_mod_cast lo
  have hiQ : binary64.value p ≤ 1022 := by exact_mod_cast hi
  -- the three tests at the start
  have nan : Functions.isNaN p = false := by
    rw [Bits.isNaN_field]
    exact (F32.not_special binary64 p fp).1
  obtain ⟨kf, -, kv, -⟩ := round_exact false 1 10 (by decide) (by decide) (by decide) (by decide)
  obtain ⟨mf, -, mv, -⟩ := round_exact true 1075 0 (by decide) (by decide) (by decide) (by decide)
  have e1 : signOf false * ((1 : Nat) : Rat) * pow2 10 = 1024 := by norm_num [signOf, pow2]
  have e2 : signOf true * ((1075 : Nat) : Rat) * pow2 0 = -1075 := by norm_num [signOf, pow2]
  rw [e1] at kf kv
  rw [e2] at mf mv
  have g1 : Functions.ge p (Functions.lit 1024) = false := by
    unfold Functions.ge Format.ge Format.le Functions.lit
    rw [Floor.lt_finite _ _ kf fp, Round.eq_finite _ _ kf fp, kv]
    simp only [Bool.or_eq_false_iff, decide_eq_false_iff_not]
    constructor
    · exact Rat.not_lt.mpr (Rat.le_trans hiQ (by norm_num))
    · intro h
      rw [← h] at hiQ
      exact absurd hiQ (by norm_num)
  have g2 : Functions.lt p (Functions.lit (-1075)) = false := by
    unfold Functions.lt Functions.lit
    rw [Floor.lt_finite _ _ fp mf, mv]
    exact decide_eq_false (Rat.not_lt.mpr (Rat.le_trans (by norm_num) loQ))
  unfold Functions.exp2
  simp only [nan, g1, g2, Bool.false_eq_true, ↓reduceIte]
  -- the floor and the fraction
  obtain ⟨wf, wv⟩ := Floor.floor_value p hp fp
  have wb := Floor.floor_bits p hp fp
  have fl1 := Rat.floor_le (binary64.value p)
  have fl2 := Rat.lt_floor_add_one (binary64.value p)
  generalize hW : (binary64.value p).floor = W at wv fl1 fl2
  push_cast at fl2
  have Wlo : -1021 ≤ W := by
    have : (-1022 : Rat) < W := by linarith
    have : (-1022 : Int) < W := by exact_mod_cast this
    omega
  have Whi : W ≤ 1022 := by
    have : (W : Rat) ≤ 1022 := Rat.le_trans fl1 hiQ
    exact_mod_cast this
  have WR1 : ((W : ℝ)) ≤ (binary64.value p : ℝ) := by exact_mod_cast fl1
  have WR2 : (binary64.value p : ℝ) < (W : ℝ) + 1 := by exact_mod_cast fl2
  have wvR : (binary64.value (Functions.floor p) : ℝ) = (W : ℝ) := by rw [wv, Rat.cast_intCast]
  obtain ⟨ff, fb, fe⟩ := Absolute.sub_abs p _ fp wf wb
    (by
      rw [wvR, abs_of_nonneg (by linarith)]
      exact le_trans (show (binary64.value p : ℝ) - W ≤ 1 by linarith) (le_trans (by norm_num) ExpBound.k_le))
  rw [wvR, show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num] at fe
  have toW : Functions.toInt32 (Functions.floor p) = W := by
    unfold Functions.toInt32 Functions.toSigned
    have range : -(2 ^ (32 - 1) : Int) ≤ W ∧ W < 2 ^ (32 - 1) := ⟨by omega, by omega⟩
    simp only [wf, ↓reduceIte, Integer.truncate_int _ W wv]
    exact ite_eq_left range
  rw [toW, Scale.ldexp_near _ W (by omega) (by omega)]
  -- the real constants
  have l2 : 0 < Real.log 2 := Real.log_pos (by norm_num)
  have near2 := LogBound.lnTwo_near
  have e3 : ((LogBound.lnTwoValue : Rat) : ℝ) = 6243314768165359 / 2 ^ 53 := by
    unfold LogBound.lnTwoValue
    push_cast
    rw [pow2_real]
    norm_num
  rw [e3] at near2
  have l2hi : Real.log 2 ≤ 7 / 10 := by linarith [(abs_le.mp near2).2]
  have f0 : 0 ≤ (binary64.value p : ℝ) - W := by linarith
  have f1 : (binary64.value p : ℝ) - W < 1 := by linarith
  have tiny := ExpBound.tiny_le
  have E1 : 1 ≤ Real.exp (((binary64.value p : ℝ) - W) * Real.log 2) := Real.one_le_exp (mul_nonneg f0 l2.le)
  have E2 : Real.exp (((binary64.value p : ℝ) - W) * Real.log 2) < 2 := by
    calc Real.exp (((binary64.value p : ℝ) - W) * Real.log 2) < Real.exp (Real.log 2) :=
          Real.exp_lt_exp.mpr (by nlinarith)
      _ = 2 := Real.exp_log (by norm_num)
  -- the scale: 1 where the fraction rounds to 0, `exp` of the fraction times `log 2` where not
  obtain ⟨zf, zv, -⟩ := Round.zero_facts false
  have zbits : Functions.zero = binary64.zero false := rfl
  obtain ⟨onef, -, onev, oneb⟩ := Floor.one_facts
  generalize hS : (if Functions.eq (Functions.sub p (Functions.floor p)) Functions.zero = true then Functions.one
    else Functions.exp (Functions.mul (Functions.sub p (Functions.floor p))
      (Functions.add Functions.ln2High Functions.ln2Low))) = S
  have Sfacts : binary64.finite S = true ∧ S < 2 ^ 64 ∧
      |(binary64.value S : ℝ) - Real.exp (((binary64.value p : ℝ) - W) * Real.log 2)| ≤
        1 / 2 ^ 48 * Real.exp (((binary64.value p : ℝ) - W) * Real.log 2) := by
    rw [← hS]
    have eqz : Functions.eq (Functions.sub p (Functions.floor p)) Functions.zero =
        decide (binary64.value (Functions.sub p (Functions.floor p)) = 0) := by
      unfold Functions.eq
      rw [zbits, Round.eq_finite _ _ ff zf, zv]
    rw [eqz]
    by_cases z : binary64.value (Functions.sub p (Functions.floor p)) = 0
    · rw [ite_eq_left (decide_eq_true z)]
      have zR : (binary64.value (Functions.sub p (Functions.floor p)) : ℝ) = 0 := by rw [z, Rat.cast_zero]
      rw [zR] at fe
      refine ⟨onef, oneb, ?_⟩
      rw [onev, Rat.cast_one]
      exact exp2_zero _ _ _ f0 l2 l2hi tiny fe
    · rw [ite_eq_right (by simp only [decide_eq_true_eq]; exact z)]
      obtain ⟨cf, -, cv⟩ := LogBound.lnTwo_facts
      have cR : (binary64.value (Functions.add Functions.ln2High Functions.ln2Low) : ℝ) =
          6243314768165359 / 2 ^ 53 := by
        rw [cv, e3]
      have fhabs : |(binary64.value (Functions.sub p (Functions.floor p)) : ℝ)| ≤ 2 := by
        have := abs_sub_abs_le_abs_sub (binary64.value (Functions.sub p (Functions.floor p)) : ℝ)
          ((binary64.value p : ℝ) - W)
        rw [abs_of_nonneg f0] at this fe
        linarith
      obtain ⟨tf, -, te⟩ := Absolute.mul_abs _ _ ff cf
        (by
          rw [cR, abs_mul, abs_of_pos (by norm_num : (0 : ℝ) < 6243314768165359 / 2 ^ 53)]
          have := mul_le_mul_of_nonneg_right fhabs (show (0 : ℝ) ≤ 6243314768165359 / 2 ^ 53 by norm_num)
          exact le_trans this (le_trans (by norm_num) ExpBound.k_le))
      rw [cR, show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num] at te
      have hc : |6243314768165359 / 2 ^ 53 - Real.log 2| ≤ 1 / 2 ^ 55 := by
        rw [abs_sub_comm]
        exact near2
      have st := exp2_frac _ _ _ _ _ _ f0 f1 (by norm_num) (by norm_num) hc (by positivity) tiny fe te
      have tabs := abs_le.mp st
      have fl0 : 0 ≤ ((binary64.value p : ℝ) - W) * Real.log 2 := mul_nonneg f0 l2.le
      have fl1 : ((binary64.value p : ℝ) - W) * Real.log 2 ≤ 7 / 10 := by nlinarith
      obtain ⟨rf, rb, re⟩ := ExpBound.exp_bound _ tf (by linarith [tabs.1]) (by linarith [tabs.2])
      rw [show (2 : ℝ) ^ (-49 : ℤ) = 1 / 2 ^ 49 by norm_num] at re
      exact ⟨rf, rb, exp2_scale _ _ _ st re⟩
  obtain ⟨Sf, Sb, Se⟩ := Sfacts
  -- the scale by `2 ^ W`
  have Sabs := abs_le.mp Se
  have Slo : (1 / 2 : ℝ) ≤ (binary64.value S : ℝ) := by nlinarith
  have Shi : (binary64.value S : ℝ) ≤ 3 := by nlinarith
  have P0 : (0 : ℝ) < (2 : ℝ) ^ W := by positivity
  have Wl : (2 : ℝ) ^ (-1021 : ℤ) ≤ 2 ^ W := zpow_le_zpow_right₀ (by norm_num) Wlo
  have Wh : (2 : ℝ) ^ W ≤ 2 ^ (1022 : ℤ) := zpow_le_zpow_right₀ (by norm_num) Whi
  have q1 : (2 : ℝ) ^ (-1021 : ℤ) = 2 * 2 ^ (-1022 : ℤ) := by
    rw [show (-1021 : ℤ) = 1 + -1022 by norm_num, zpow_add₀ (by norm_num), zpow_one]
  have q2 : (2 : ℝ) ^ (1024 : ℤ) = 4 * 2 ^ (1022 : ℤ) := by
    rw [show (1024 : ℤ) = 2 + 1022 by norm_num, zpow_add₀ (by norm_num)]
    norm_num
  have Spos : (0 : ℝ) < (binary64.value S : ℝ) := by linarith
  obtain ⟨rf, rv, rb⟩ := ExpBound.scale_exact S W Sb Sf (by omega) (by omega)
    (by
      rw [abs_of_pos (mul_pos Spos P0)]
      have := mul_le_mul Slo Wl (by positivity) Spos.le
      linarith)
    (by
      rw [abs_of_pos (mul_pos Spos P0)]
      rw [q2]
      have := mul_le_mul Shi Wh P0.le (by norm_num)
      have X0 : (0 : ℝ) < 2 ^ (1022 : ℤ) := by positivity
      generalize (2 : ℝ) ^ (1022 : ℤ) = X at this X0 ⊢
      linarith)
  refine ⟨rf, rb, ?_⟩
  rw [rv]
  push_cast
  rw [pow2_real]
  have pw : (2 : ℝ) ^ (binary64.value p : ℝ) = 2 ^ W * Real.exp (((binary64.value p : ℝ) - W) * Real.log 2) := by
    rw [Real.rpow_def_of_pos (by norm_num), ← Real.rpow_intCast, Real.rpow_def_of_pos (by norm_num), ← Real.exp_add]
    ring_nf
  rw [pw]
  generalize Real.exp (((binary64.value p : ℝ) - W) * Real.log 2) = E at Se ⊢
  rw [show (binary64.value S : ℝ) * 2 ^ W - 2 ^ W * E = 2 ^ W * ((binary64.value S : ℝ) - E) by ring, abs_mul,
    abs_of_pos P0]
  have := mul_le_mul_of_nonneg_left Se P0.le
  linarith [show 2 ^ W * (1 / 2 ^ 48 * E) = 1 / 2 ^ 48 * (2 ^ W * E) by ring]

/-- The real loop of `arith_expm1`: from the term `term` down to 2, the sum becomes `1 + P / term * sum`. -/
noncomputable def expm1Real (P : ℝ) : ℕ → ℝ → ℝ
  | 0, S => S
  | term + 1, S => if term + 1 ≤ 1 then S else expm1Real P term (1 + P / ((term + 1 : ℕ) : ℝ) * S)

/-- One step of the loop of `arith_expm1` at a power `P` at most `1 / 2` in size and a whole `k` from 2. A sum `s`
within `3 * 2 ^ -53` of `S`, with `|S| ≤ 3 / 2`, gives a step within `3 * 2 ^ -53` of `1 + P / k * S`. That value is
at most `3 / 2` in size. -/
theorem expm1_step_real (P k S s d m a η : ℝ) (hP : |P| ≤ 1 / 2) (hk : 2 ≤ k) (hS : |S| ≤ 3 / 2)
    (hs : |s - S| ≤ 3 / 2 ^ 53) (η0 : 0 ≤ η) (η1 : η ≤ 1 / 2 ^ 60) (hd : |d - P / k| ≤ |P / k| * (1 / 2 ^ 53) + η)
    (hm : |m - d * s| ≤ |d * s| * (1 / 2 ^ 53) + η) (ha : |a - (1 + m)| ≤ |1 + m| * (1 / 2 ^ 53) + η) :
    |a - (1 + P / k * S)| ≤ 3 / 2 ^ 53 ∧ |1 + P / k * S| ≤ 3 / 2 := by
  have k0 : 0 < k := by linarith
  have q : |P / k| ≤ 1 / 4 := by
    rw [abs_div, abs_of_pos k0, div_le_iff₀ k0]
    nlinarith
  have sabs : |s| ≤ 3 / 2 + 3 / 2 ^ 53 := by
    have := abs_sub_abs_le_abs_sub s S
    linarith
  have dabs : |d| ≤ 1 / 4 + 1 / 2 ^ 54 := by
    have := abs_sub_abs_le_abs_sub d (P / k)
    have := mul_le_mul_of_nonneg_right q (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  have ds : |d * s| ≤ (1 / 4 + 1 / 2 ^ 54) * (3 / 2 + 3 / 2 ^ 53) := by
    rw [abs_mul]
    exact mul_le_mul dabs sabs (abs_nonneg _) (by positivity)
  have e1 : |d * s - P / k * S| ≤ (1 / 4 * (1 / 2 ^ 53) + η) * (3 / 2 + 3 / 2 ^ 53) + 1 / 4 * (3 / 2 ^ 53) := by
    have e : d * s - P / k * S = (d - P / k) * s + P / k * (s - S) := by ring
    rw [e]
    have := abs_add_le ((d - P / k) * s) (P / k * (s - S))
    have h1 : |(d - P / k) * s| ≤ (1 / 4 * (1 / 2 ^ 53) + η) * (3 / 2 + 3 / 2 ^ 53) := by
      rw [abs_mul]
      have := mul_le_mul_of_nonneg_right q (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
      exact mul_le_mul (by linarith) sabs (abs_nonneg _) (by positivity)
    have h2 : |P / k * (s - S)| ≤ 1 / 4 * (3 / 2 ^ 53) := by
      rw [abs_mul]
      exact mul_le_mul q hs (abs_nonneg _) (by norm_num)
    linarith
  have mabs : |m| ≤ (1 / 4 + 1 / 2 ^ 54) * (3 / 2 + 3 / 2 ^ 53) * (1 + 1 / 2 ^ 53) + η := by
    have := abs_sub_abs_le_abs_sub m (d * s)
    have := mul_le_mul_of_nonneg_right ds (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    nlinarith
  have one_m : |1 + m| ≤ 1 + ((1 / 4 + 1 / 2 ^ 54) * (3 / 2 + 3 / 2 ^ 53) * (1 + 1 / 2 ^ 53) + η) := by
    have := abs_add_le 1 m
    rw [abs_one] at this
    linarith
  have qS : |P / k * S| ≤ 1 / 4 * (3 / 2) := by
    rw [abs_mul]
    exact mul_le_mul q hS (abs_nonneg _) (by norm_num)
  constructor
  · have e : a - (1 + P / k * S) = (a - (1 + m)) + (m - d * s) + (d * s - P / k * S) := by ring
    rw [e]
    have := abs_add_three (a - (1 + m)) (m - d * s) (d * s - P / k * S)
    have := mul_le_mul_of_nonneg_right one_m (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    have := mul_le_mul_of_nonneg_right ds (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    nlinarith
  · have := abs_add_le 1 (P / k * S)
    rw [abs_one] at this
    linarith

/-- The real loop of `arith_expm1` from the term 18 down to 2, at the sum 1, times `P`, is the series of `exp P`
to the term `P ^ 18 / 18!`, less 1. -/
theorem expm1Real_sum (P : ℝ) :
    P * expm1Real P 18 1 = (∑ m ∈ Finset.range 19, P ^ m / (Nat.factorial m : ℝ)) - 1 := by
  simp only [expm1Real, Finset.sum_range_succ, Finset.sum_range_zero, Nat.factorial]
  norm_num
  ring

/-- The real loop of `arith_expm1` from the term 18, times `P` with `|P| ≤ 1 / 2`, lies within `2 ^ -60` of
`exp P - 1`, times `|P|`. -/
theorem expm1Real_near (P : ℝ) (hP : |P| ≤ 1 / 2) :
    |P * expm1Real P 18 1 - (Real.exp P - 1)| ≤ |P| * (1 / 2 ^ 60) := by
  rw [expm1Real_sum]
  have tb := Real.exp_bound (x := P) (by linarith [abs_nonneg P]) (n := 19) (by norm_num)
  have p18 : |P| ^ 18 ≤ (1 / 2) ^ 18 := pow_le_pow_left₀ (abs_nonneg P) hP 18
  have r : |P| ^ 19 * ((Nat.succ 19 : ℝ) / ((Nat.factorial 19 : ℝ) * (19 : ℕ))) ≤ |P| * (1 / 2 ^ 60) := by
    rw [pow_succ, mul_comm (|P| ^ 18) |P|, mul_assoc]
    refine mul_le_mul_of_nonneg_left ?_ (abs_nonneg P)
    refine le_trans (mul_le_mul_of_nonneg_right p18 (by positivity)) ?_
    norm_num [Nat.factorial]
  have := le_trans tb r
  rw [abs_sub_comm] at this
  generalize ∑ m ∈ Finset.range 19, P ^ m / (Nat.factorial m : ℝ) = T at this ⊢
  rw [show T - 1 - (Real.exp P - 1) = T - Real.exp P by ring]
  exact this

/-- At a power `P` at most `1 / 2` in size, `exp P - 1` is at least `2 / 3` of `|P|` in size. -/
theorem expm1_size (P : ℝ) (hP : |P| ≤ 1 / 2) : 2 / 3 * |P| ≤ |Real.exp P - 1| := by
  rcases le_or_gt 0 P with h | h
  · have := Real.add_one_le_exp P
    rw [abs_of_nonneg h, abs_of_nonneg (by linarith)]
    linarith
  · have e1 := Real.add_one_le_exp (-P)
    have ep : 0 < Real.exp P := Real.exp_pos P
    have m : Real.exp P * Real.exp (-P) = 1 := by rw [← Real.exp_add]; simp
    have hP' := (abs_le.mp hP).1
    have lt1 : Real.exp P < 1 := by
      have := Real.exp_lt_exp.mpr h
      rwa [Real.exp_zero] at this
    rw [abs_of_neg h, abs_of_neg (by linarith)]
    nlinarith

/-- The branch of `arith_expm1` through `exp`. Outside `-1 / 2` to `1 / 2`, `exp P` is at most 2.6 times
`|exp P - 1|`. `x` within `2 ^ -49` of `exp P` and `r` within one rounding of `x - 1` then give `r` within `2 ^ -47`
of `exp P - 1`, times its size, plus `η`. -/
theorem expm1_far (P x r η : ℝ) (far : P < -1 / 2 ∨ 1 / 2 < P)
    (hx : |x - Real.exp P| ≤ 1 / 2 ^ 49 * Real.exp P) (hr : |r - (x - 1)| ≤ |x - 1| * (1 / 2 ^ 53) + η) :
    |r - (Real.exp P - 1)| ≤ 1 / 2 ^ 47 * |Real.exp P - 1| + η := by
  have ep : 0 < Real.exp P := Real.exp_pos P
  have half : (13 / 8 : ℝ) ≤ Real.exp (1 / 2) := by
    have := Real.quadratic_le_exp_of_nonneg (show (0 : ℝ) ≤ 1 / 2 by norm_num)
    linarith
  have key : Real.exp P ≤ 26 / 10 * |Real.exp P - 1| := by
    rcases far with h | h
    · have lt : Real.exp P ≤ Real.exp (-1 / 2) := Real.exp_le_exp.mpr h.le
      have m : Real.exp (-1 / 2) * Real.exp (1 / 2) = 1 := by rw [← Real.exp_add]; norm_num
      have : Real.exp (-1 / 2) ≤ 8 / 13 := by nlinarith [Real.exp_pos (-1 / 2)]
      rw [abs_of_neg (by linarith)]
      linarith
    · have lt : Real.exp (1 / 2) ≤ Real.exp P := Real.exp_le_exp.mpr h.le
      rw [abs_of_pos (by linarith)]
      linarith
  have x1 : |x - 1| ≤ |Real.exp P - 1| + 1 / 2 ^ 49 * Real.exp P := by
    have := abs_sub_abs_le_abs_sub (x - 1) (Real.exp P - 1)
    rw [show x - 1 - (Real.exp P - 1) = x - Real.exp P by ring] at this
    linarith
  have e : r - (Real.exp P - 1) = (r - (x - 1)) + (x - Real.exp P) := by ring
  rw [e]
  have := abs_add_le (r - (x - 1)) (x - Real.exp P)
  have := mul_le_mul_of_nonneg_right x1 (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
  have := abs_nonneg (Real.exp P - 1)
  nlinarith

/-- The branch of `arith_expm1` through the loop. `s` lies within `3 * 2 ^ -53` of `S`, and `P * S` lies within
`2 ^ -60` of `exp P - 1`, times `|P|`. `r` holds `P * s` within one rounding. `r` then lies within `2 ^ -47` of
`exp P - 1`, times its size, plus `η`. -/
theorem expm1_inner (P s S r η : ℝ) (hP : |P| ≤ 1 / 2) (hS : |S| ≤ 3 / 2) (hs : |s - S| ≤ 3 / 2 ^ 53)
    (hG : |P * S - (Real.exp P - 1)| ≤ |P| * (1 / 2 ^ 60)) (hr : |r - P * s| ≤ |P * s| * (1 / 2 ^ 53) + η) :
    |r - (Real.exp P - 1)| ≤ 1 / 2 ^ 47 * |Real.exp P - 1| + η := by
  have size := expm1_size P hP
  have sabs : |s| ≤ 3 / 2 + 3 / 2 ^ 53 := by
    have := abs_sub_abs_le_abs_sub s S
    linarith
  have Ps : |P * s| ≤ |P| * (3 / 2 + 3 / 2 ^ 53) := by
    rw [abs_mul]
    exact mul_le_mul_of_nonneg_left sabs (abs_nonneg P)
  have PsS : |P * s - P * S| ≤ |P| * (3 / 2 ^ 53) := by
    rw [← mul_sub, abs_mul]
    exact mul_le_mul_of_nonneg_left hs (abs_nonneg P)
  have e : r - (Real.exp P - 1) = (r - P * s) + (P * s - P * S) + (P * S - (Real.exp P - 1)) := by ring
  rw [e]
  have := abs_add_three (r - P * s) (P * s - P * S) (P * S - (Real.exp P - 1))
  have := mul_le_mul_of_nonneg_right Ps (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
  have := abs_nonneg P
  nlinarith

/-- One step of the loop of `arith_expm1` on bits, at a whole `k` from 2 to 100. It meets `expm1_step_real`. -/
theorem expm1_step (p s : Nat) (k : ℕ) (fp : binary64.finite p = true) (fs : binary64.finite s = true)
    (hk2 : 2 ≤ k) (hk : k ≤ 100) (hP : |(binary64.value p : ℝ)| ≤ 1 / 2) (S : ℝ) (hS : |S| ≤ 3 / 2)
    (hs : |(binary64.value s : ℝ) - S| ≤ 3 / 2 ^ 53) :
    binary64.finite (Functions.add Functions.one (Functions.mul (Functions.div p (Functions.ofInt (k : ℤ))) s)) =
        true ∧
      Functions.add Functions.one (Functions.mul (Functions.div p (Functions.ofInt (k : ℤ))) s) < 2 ^ 64 ∧
      |(binary64.value (Functions.add Functions.one (Functions.mul (Functions.div p (Functions.ofInt (k : ℤ))) s)) :
          ℝ) - (1 + (binary64.value p : ℝ) / (k : ℝ) * S)| ≤ 3 / 2 ^ 53 ∧
      |1 + (binary64.value p : ℝ) / (k : ℝ) * S| ≤ 3 / 2 := by
  obtain ⟨kf, -, kv⟩ := LogBound.int_exact (k : ℤ) 0 (by omega) (by decide) (by decide)
  rw [pow2_zero, Rat.mul_one] at kf kv
  have oi : Functions.ofInt (k : ℤ) = binary64.round ((k : ℤ) : Rat) := rfl
  rw [oi]
  have kR : (binary64.value (binary64.round ((k : ℤ) : Rat)) : ℝ) = (k : ℝ) := by
    rw [kv]
    push_cast
    rfl
  have k2 : (2 : ℝ) ≤ (k : ℝ) := by exact_mod_cast hk2
  have nz : binary64.value (binary64.round ((k : ℤ) : Rat)) ≠ 0 := by
    intro h
    have : (binary64.value (binary64.round ((k : ℤ) : Rat)) : ℝ) = 0 := by rw [h, Rat.cast_zero]
    rw [kR] at this
    linarith
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have g : (2 : ℝ) ≤ 2 ^ (1023 : ℤ) := by
    calc (2 : ℝ) = 2 ^ (1 : ℤ) := by norm_num
      _ ≤ 2 ^ (1023 : ℤ) := zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  have tiny := ExpBound.tiny_le
  have q : |(binary64.value p : ℝ) / (k : ℝ)| ≤ 1 / 4 := by
    rw [abs_div, abs_of_pos (by linarith : (0 : ℝ) < k), div_le_iff₀ (by linarith : (0 : ℝ) < k)]
    nlinarith
  obtain ⟨df, -, de⟩ := Absolute.div_abs p _ fp kf nz (by rw [kR]; exact le_trans q (le_trans (by norm_num) g))
  rw [kR, u] at de
  have dabs : |(binary64.value (Functions.div p (binary64.round ((k : ℤ) : Rat))) : ℝ)| ≤ 1 / 2 := by
    have := abs_sub_abs_le_abs_sub (binary64.value (Functions.div p (binary64.round ((k : ℤ) : Rat))) : ℝ)
      ((binary64.value p : ℝ) / (k : ℝ))
    have := mul_le_mul_of_nonneg_right q (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  have sabs : |(binary64.value s : ℝ)| ≤ 2 := by
    have := abs_sub_abs_le_abs_sub (binary64.value s : ℝ) S
    linarith
  have ds : |(binary64.value (Functions.div p (binary64.round ((k : ℤ) : Rat))) : ℝ) * (binary64.value s : ℝ)| ≤ 1 := by
    rw [abs_mul]
    have := mul_le_mul dabs sabs (abs_nonneg _) (by norm_num)
    linarith
  obtain ⟨mf, -, me⟩ := Absolute.mul_abs _ _ df fs (le_trans ds (le_trans (by norm_num) g))
  rw [u] at me
  obtain ⟨onef, -, onev, -⟩ := Floor.one_facts
  have oneR : (binary64.value Functions.one : ℝ) = 1 := by rw [onev]; norm_num
  have mabs : |(binary64.value (Functions.mul (Functions.div p (binary64.round ((k : ℤ) : Rat))) s) : ℝ)| ≤
      1 + 1 / 2 ^ 52 := by
    have := abs_sub_abs_le_abs_sub
      (binary64.value (Functions.mul (Functions.div p (binary64.round ((k : ℤ) : Rat))) s) : ℝ)
      ((binary64.value (Functions.div p (binary64.round ((k : ℤ) : Rat))) : ℝ) * (binary64.value s : ℝ))
    have := mul_le_mul_of_nonneg_right ds (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  obtain ⟨af, ab, ae⟩ := Absolute.add_abs _ _ onef mf
    (by
      rw [oneR]
      have := abs_add_le 1 (binary64.value (Functions.mul (Functions.div p (binary64.round ((k : ℤ) : Rat))) s) : ℝ)
      rw [abs_one] at this
      exact le_trans this (le_trans (by linarith) (le_trans (by norm_num : (3 : ℝ) ≤ 1024) ExpBound.k_le)))
  rw [oneR, u] at ae
  obtain ⟨r1, r2⟩ := expm1_step_real _ _ _ _ _ _ _ _ hP k2 hS hs (by positivity) tiny de me ae
  exact ⟨af, ab, r1, r2⟩

/-- The loop of `arith_expm1` on bits, `n` steps at most 100, stays within `3 * 2 ^ -53` of the real loop. -/
theorem expm1_steps (p : Nat) (fp : binary64.finite p = true) (hP : |(binary64.value p : ℝ)| ≤ 1 / 2) :
    ∀ n : ℕ, n ≤ 100 → ∀ (s : Nat) (S : ℝ), binary64.finite s = true → s < 2 ^ 64 → |S| ≤ 3 / 2 →
      |(binary64.value s : ℝ) - S| ≤ 3 / 2 ^ 53 →
      binary64.finite (Functions.expm1Steps p n s) = true ∧ Functions.expm1Steps p n s < 2 ^ 64 ∧
        |(binary64.value (Functions.expm1Steps p n s) : ℝ) - expm1Real (binary64.value p : ℝ) n S| ≤ 3 / 2 ^ 53 ∧
        |expm1Real (binary64.value p : ℝ) n S| ≤ 3 / 2 := by
  intro n
  induction n with
  | zero =>
    intro _ s S fs bs hS hs
    simp only [Functions.expm1Steps, expm1Real]
    exact ⟨fs, bs, hs, hS⟩
  | succ t ih =>
    intro hn s S fs bs hS hs
    by_cases h : t + 1 ≤ 1
    · simp only [Functions.expm1Steps, expm1Real, h, ↓reduceIte]
      exact ⟨fs, bs, hs, hS⟩
    · simp only [Functions.expm1Steps, expm1Real, h, ↓reduceIte]
      obtain ⟨f', b', e', B'⟩ := expm1_step p s (t + 1) fp fs (by omega) hn hP S hS hs
      have ci : ((t + 1 : ℕ) : ℤ) = (t : ℤ) + 1 := by push_cast; ring
      rw [ci] at f' b' e'
      exact ih (by omega) _ _ f' b' B' e'

/-- `arith_expm1` of finite bits of a power `P` from -708 to 708 is finite and below `2 ^ 64`. It lies within
`2 ^ -47` of `exp P - 1`, times its size, plus `2 ^ -1075`. -/
theorem expm1_bound (p : Nat) (fp : binary64.finite p = true) (lo : (-708 : ℝ) ≤ (binary64.value p : ℝ))
    (hi : (binary64.value p : ℝ) ≤ 708) :
    binary64.finite (Functions.expm1 p) = true ∧ Functions.expm1 p < 2 ^ 64 ∧
      |(binary64.value (Functions.expm1 p) : ℝ) - (Real.exp (binary64.value p : ℝ) - 1)| ≤
        1 / 2 ^ 47 * |Real.exp (binary64.value p : ℝ) - 1| + (2 : ℝ) ^ (-1075 : ℤ) := by
  obtain ⟨nf, nv⟩ := Round.neg_half_facts
  obtain ⟨hf, hv, -⟩ := Round.half_facts
  obtain ⟨onef, -, onev, oneb⟩ := Floor.one_facts
  have oneR : (binary64.value Functions.one : ℝ) = 1 := by rw [onev]; norm_num
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have c1 : Functions.lt p (Functions.lit (-1 / 2)) = decide (binary64.value p < -1 / 2) := by
    unfold Functions.lt
    rw [Floor.lt_finite _ _ fp nf, nv]
  have c2 : Functions.gt p Functions.half = decide (1 / 2 < binary64.value p) := by
    unfold Functions.gt Format.gt
    rw [Floor.lt_finite _ _ hf fp, hv]
  unfold Functions.expm1
  rw [c1, c2, ← Bool.decide_or]
  by_cases far : binary64.value p < -1 / 2 ∨ 1 / 2 < binary64.value p
  · rw [ite_eq_left (decide_eq_true far)]
    have farR : (binary64.value p : ℝ) < -1 / 2 ∨ 1 / 2 < (binary64.value p : ℝ) := by
      rcases far with h | h
      · left
        have := (Rat.cast_lt (K := ℝ)).mpr h
        push_cast at this
        linarith
      · right
        have := (Rat.cast_lt (K := ℝ)).mpr h
        push_cast at this
        linarith
    obtain ⟨xf, -, xe⟩ := ExpBound.exp_bound p fp lo (by linarith)
    rw [show (2 : ℝ) ^ (-49 : ℤ) = 1 / 2 ^ 49 by norm_num] at xe
    have e1 : (2 : ℝ) ≤ Real.exp 1 := by linarith [Real.add_one_le_exp (1 : ℝ)]
    have near2 := LogBound.lnTwo_near
    have e3 : ((LogBound.lnTwoValue : Rat) : ℝ) = 6243314768165359 / 2 ^ 53 := by
      unfold LogBound.lnTwoValue
      push_cast
      rw [pow2_real]
      norm_num
    rw [e3, abs_le] at near2
    have top : Real.exp 709 ≤ (2 : ℝ) ^ (1023 : ℤ) := by
      have : Real.exp (1023 * Real.log 2) = (2 : ℝ) ^ (1023 : ℤ) := by
        rw [show (1023 : ℝ) * Real.log 2 = Real.log ((2 : ℝ) ^ (1023 : ℕ)) by rw [Real.log_pow]; norm_num,
          Real.exp_log (by positivity), ← zpow_natCast]
        norm_num
      rw [← this]
      exact Real.exp_le_exp.mpr (by linarith [near2.1])
    have ep708 : Real.exp (binary64.value p : ℝ) ≤ Real.exp 708 := Real.exp_le_exp.mpr hi
    have e709 : Real.exp 709 = Real.exp 1 * Real.exp 708 := by rw [← Real.exp_add]; norm_num
    have ge1 : 709 ≤ Real.exp 708 := by linarith [Real.add_one_le_exp (708 : ℝ)]
    obtain ⟨sf, sb, se⟩ := Absolute.sub_abs _ _ xf onef oneb
      (by
        rw [oneR]
        have s1 := abs_sub (binary64.value (Functions.exp p) : ℝ) 1
        rw [abs_one] at s1
        have xabs : |(binary64.value (Functions.exp p) : ℝ)| ≤
            Real.exp (binary64.value p : ℝ) * (1 + 1 / 2 ^ 49) := by
          have := abs_sub_abs_le_abs_sub (binary64.value (Functions.exp p) : ℝ) (Real.exp (binary64.value p : ℝ))
          rw [abs_of_pos (Real.exp_pos _)] at this
          linarith
        have two : 2 * Real.exp 708 ≤ Real.exp 1 * Real.exp 708 := by nlinarith
        refine le_trans s1 (le_trans ?_ top)
        rw [e709]
        linarith)
    rw [oneR, u] at se
    exact ⟨sf, sb, expm1_far _ _ _ _ farR xe se⟩
  · rw [ite_eq_right (by simp only [decide_eq_true_eq]; exact far)]
    push Not at far
    have hP : |(binary64.value p : ℝ)| ≤ 1 / 2 := by
      have h1 := (Rat.cast_le (K := ℝ)).mpr far.1
      have h2 := (Rat.cast_le (K := ℝ)).mpr far.2
      push_cast at h1 h2
      rw [abs_le]
      constructor <;> linarith
    obtain ⟨sf, sb, se, sS⟩ := expm1_steps p fp hP 18 (by norm_num) Functions.one 1 onef oneb (by norm_num)
      (by rw [oneR]; norm_num)
    have sabs : |(binary64.value (Functions.expm1Steps p 18 Functions.one) : ℝ)| ≤ 2 := by
      have := abs_sub_abs_le_abs_sub (binary64.value (Functions.expm1Steps p 18 Functions.one) : ℝ)
        (expm1Real (binary64.value p : ℝ) 18 1)
      linarith
    obtain ⟨rf, rb, re⟩ := Absolute.mul_abs _ _ fp sf
      (by
        rw [abs_mul]
        have := mul_le_mul hP sabs (abs_nonneg _) (by norm_num)
        exact le_trans this (le_trans (by norm_num) ExpBound.k_le))
    rw [u] at re
    exact ⟨rf, rb, expm1_inner _ _ _ _ _ hP sS se (expm1Real_near _ hP) re⟩

end Arith.ExpFamily
