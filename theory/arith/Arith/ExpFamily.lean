import Arith.PowBound

/-!
# arith, the functions over the exponential

`arith_exp2` splits its power `P` into its floor `W` and the fraction `f = P - W` from 0 to below 1. It takes `exp`
of `f` times the bits of `log 2`, and scales that by `2 ^ W`. The scale is exact where the result is normal.

- `exp2_frac`. The rounded fraction times the bits of `log 2` lies within `2 ^ -51` of `f * log 2`.
- `exp2_scale`. `exp` of that lies within `2 ^ -48` of `exp (f * log 2)`, times its size.
- `exp2_zero`. Where the rounded fraction is 0, 1 lies within `2 ^ -48` of `exp (f * log 2)`, times its size.
- `exp2_bound`. `arith_exp2` of a power `P` from -1021 to 1022 lies within `2 ^ -48` of `2 ^ P`, times `2 ^ P`.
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

end Arith.ExpFamily
