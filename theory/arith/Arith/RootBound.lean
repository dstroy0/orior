import Arith.Real
import Arith.Whole
import Arith.Bits
import Arith.Scale

/-!
# arith, the root against the real root

`arith_root` takes a guess from the bits of the value, halved, plus a constant. Four steps of Newton follow. The
theorems here bound the guess and each step against the real root.

- `caseEven`, `caseOdd`, `caseCarry`. The square of the guess against the value, as polynomials in half the fraction.
  One for each case of the parity of the exponent field and the carry of the sum into it.
- `ratio_close`. A square of `T * 2 ^ a` against `X * 2 ^ E`, from such a polynomial bound.
- `guess_square`. The square of the guess lies from `19 / 20` to `11 / 10` of a normal value above 0.
- `newton_real`, `step_bits`, `step_next`. One step of Newton squares the distance to the root, plus a rounding.
- `rootNormal_bound`. Four steps from the guess end within `2 ^ -51` of the real root, times the root.
- `root_bound`. `arith_root` of a finite value above 0 lies within `2 ^ -50` of the real root, times the root. A
  subnormal value scales up by `2 ^ 54`, and its root scales down by `2 ^ 27`.
-/

namespace Arith.RootBound

open Arith Arith.Exact Arith.Bits Arith.Whole Arith.Real

/-- The square of the guess, with an even exponent field: polynomials in half the fraction `h` and its last bit `b`. -/
theorem caseEven (h b : ℝ) (h0 : 0 ≤ h) (h1 : h ≤ 2 ^ 51) (b0 : 0 ≤ b) (b1 : b ≤ 1) :
    19 * (2 ^ 52 + 2 * h + b) * 2 ^ 53 ≤ 20 * (2 ^ 52 + 2150364113378075 + h) ^ 2 ∧
      10 * (2 ^ 52 + 2150364113378075 + h) ^ 2 ≤ 11 * (2 ^ 52 + 2 * h + b) * 2 ^ 53 := by
  constructor
  · nlinarith [sq_nonneg (h - (9 / 10 * 2 ^ 52 - 2150364113378075))]
  · nlinarith [mul_nonneg h0 (sub_nonneg.mpr h1)]

/-- The square of the guess, with an odd exponent field and no carry into it. -/
theorem caseOdd (h b : ℝ) (h0 : 0 ≤ h) (h1 : h ≤ 101435700307173) (b0 : 0 ≤ b) (b1 : b ≤ 1) :
    19 * (2 ^ 52 + 2 * h + b) * 2 ^ 54 ≤ 20 * (2 ^ 52 + 2 ^ 51 + 2150364113378075 + h) ^ 2 ∧
      10 * (2 ^ 52 + 2 ^ 51 + 2150364113378075 + h) ^ 2 ≤ 11 * (2 ^ 52 + 2 * h + b) * 2 ^ 54 := by
  constructor
  · nlinarith [sq_nonneg (h - 101435700307173)]
  · nlinarith [mul_nonneg h0 (sub_nonneg.mpr h1)]

/-- The square of the guess, with an odd exponent field and a carry into it. -/
theorem caseCarry (h b : ℝ) (h0 : 101435700307173 ≤ h) (h1 : h ≤ 2 ^ 51) (b0 : 0 ≤ b) (b1 : b ≤ 1) :
    19 * (2 ^ 52 + 2 * h + b) * 2 ^ 52 ≤ 20 * (2 ^ 51 + 2150364113378075 + h) ^ 2 ∧
      10 * (2 ^ 51 + 2150364113378075 + h) ^ 2 ≤ 11 * (2 ^ 52 + 2 * h + b) * 2 ^ 52 := by
  constructor
  · nlinarith [sq_nonneg (h - 101435700307173)]
  · nlinarith [mul_nonneg (sub_nonneg.mpr h0) (sub_nonneg.mpr h1)]

/-- Where `19 * X * 2 ^ m` is at most `20 * T ^ 2` and `10 * T ^ 2` at most `11 * X * 2 ^ m`, the square of
`T * 2 ^ a` lies from `19 / 20` to `11 / 10` of `X * 2 ^ E`, with `2 * a + m` equal to `E`. -/
theorem ratio_close (X T : ℝ) (E a : ℤ) (m : ℕ) (ha : 2 * a + m = E) (lo : 19 * X * 2 ^ m ≤ 20 * T ^ 2)
    (hi : 10 * T ^ 2 ≤ 11 * X * 2 ^ m) :
    19 / 20 * (X * 2 ^ E) ≤ (T * 2 ^ a) ^ 2 ∧ (T * 2 ^ a) ^ 2 ≤ 11 / 10 * (X * 2 ^ E) := by
  have e : (T * (2 : ℝ) ^ a) ^ 2 * 2 ^ m = T ^ 2 * 2 ^ E := by
    rw [mul_pow, sq ((2 : ℝ) ^ a), ← zpow_add₀ (by norm_num), mul_assoc, ← zpow_natCast (2 : ℝ) m,
      ← zpow_add₀ (by norm_num), ← ha]
    congr 2
    ring
  have P : (0 : ℝ) < 2 ^ E := by positivity
  have Q : (0 : ℝ) < 2 ^ m := by positivity
  have l2 := mul_le_mul_of_nonneg_right lo P.le
  have h2 := mul_le_mul_of_nonneg_right hi P.le
  constructor
  · apply le_of_mul_le_mul_right _ Q
    rw [e]
    linarith
  · apply le_of_mul_le_mul_right _ Q
    rw [e]
    linarith

/-- The guess of `arith_root` at bits `v` of a normal value above 0: finite bits below `2 ^ 64`, above 0, whose square
lies from `19 / 20` to `11 / 10` of the value. -/
theorem guess_square (v : Nat) (hv : v < 2 ^ 64) (hs : binary64.sign v = false) (F1 : binary64.field v ≠ 0) :
    binary64.finite ((v >>> 1) + 0x1FF7A3BEA91D9B1B) = true ∧ (v >>> 1) + 0x1FF7A3BEA91D9B1B < 2 ^ 64 ∧
      (0 : ℝ) < (binary64.value ((v >>> 1) + 0x1FF7A3BEA91D9B1B) : ℝ) ∧
      19 / 20 * (binary64.value v : ℝ) ≤ (binary64.value ((v >>> 1) + 0x1FF7A3BEA91D9B1B) : ℝ) ^ 2 ∧
      (binary64.value ((v >>> 1) + 0x1FF7A3BEA91D9B1B) : ℝ) ^ 2 ≤ 11 / 10 * (binary64.value v : ℝ) := by
  obtain ⟨dec, Flt, flt⟩ := decompose v hv
  rw [hs] at dec
  simp only [signPart, Bool.false_eq_true, ↓reduceIte, Nat.zero_add] at dec
  generalize hF : binary64.field v = F at dec Flt F1
  generalize hf : binary64.fraction v = f at dec flt
  rw [Nat.shiftRight_eq_div_pow, Nat.pow_one]
  generalize hg : v / 2 + 0x1FF7A3BEA91D9B1B = g
  have gdec : g = signPart false + g / 2 ^ 52 * 2 ^ 52 + g % 2 ^ 52 := by
    simp only [signPart, Bool.false_eq_true, ↓reduceIte]
    omega
  obtain ⟨sg, fg, frg⟩ := fields false (g / 2 ^ 52) (g % 2 ^ 52) (by omega) (by omega)
  rw [← gdec] at sg fg frg
  have gfin := finite_of_field g (by rw [fg]; omega)
  have vval := value_normal v (by rw [hF]; exact F1)
  have gval := value_normal g (by rw [fg]; omega)
  rw [hs, hF, hf] at vval
  rw [sg, fg, frg] at gval
  simp only [signOf, Bool.false_eq_true, ↓reduceIte, one_mul] at vval gval
  have vR : (binary64.value v : ℝ) = ((2 ^ 52 + f : Nat) : ℝ) * (2 : ℝ) ^ ((F : ℤ) - 1075) := by
    rw [vval]
    push_cast
    rw [pow2_real]
  have gR : (binary64.value g : ℝ) =
      ((2 ^ 52 + g % 2 ^ 52 : Nat) : ℝ) * (2 : ℝ) ^ (((g / 2 ^ 52 : Nat) : ℤ) - 1075) := by
    rw [gval]
    push_cast
    rw [pow2_real]
  refine ⟨gfin, by omega, by rw [gR]; positivity, ?_⟩
  rw [vR, gR]
  have hb0 : (0 : ℝ) ≤ ((f % 2 : Nat) : ℝ) := by positivity
  have hb1 : ((f % 2 : Nat) : ℝ) ≤ 1 := by exact_mod_cast (show f % 2 ≤ 1 by omega)
  have hh0 : (0 : ℝ) ≤ ((f / 2 : Nat) : ℝ) := by positivity
  have fsplit : ((2 ^ 52 + f : Nat) : ℝ) = 2 ^ 52 + 2 * ((f / 2 : Nat) : ℝ) + ((f % 2 : Nat) : ℝ) := by
    have : 2 ^ 52 + f = 2 ^ 52 + 2 * (f / 2) + f % 2 := by omega
    rw [this]
    push_cast
    ring
  rw [fsplit]
  rcases Nat.mod_two_eq_zero_or_one F with p | p
  · -- an even exponent field: no carry
    have t_eq : 2 ^ 52 + g % 2 ^ 52 = 2 ^ 52 + 2150364113378075 + f / 2 := by omega
    have G_eq : ((g / 2 ^ 52 : Nat) : ℤ) = F / 2 + 511 := by omega
    have hh1 : ((f / 2 : Nat) : ℝ) ≤ 2 ^ 51 := by exact_mod_cast (show f / 2 ≤ 2 ^ 51 by omega)
    obtain ⟨lo, hi⟩ := caseEven _ _ hh0 hh1 hb0 hb1
    rw [t_eq]
    push_cast
    exact ratio_close _ _ _ _ 53 (by omega) (by norm_num at lo ⊢; exact lo) (by norm_num at hi ⊢; exact hi)
  · by_cases carry : f / 2 + 2150364113378075 + 2 ^ 51 < 2 ^ 52
    · have t_eq : 2 ^ 52 + g % 2 ^ 52 = 2 ^ 52 + 2 ^ 51 + 2150364113378075 + f / 2 := by omega
      have G_eq : ((g / 2 ^ 52 : Nat) : ℤ) = F / 2 + 511 := by omega
      have hh1 : ((f / 2 : Nat) : ℝ) ≤ 101435700307173 := by
        exact_mod_cast (show f / 2 ≤ 101435700307173 by omega)
      obtain ⟨lo, hi⟩ := caseOdd _ _ hh0 hh1 hb0 hb1
      rw [t_eq]
      push_cast
      exact ratio_close _ _ _ _ 54 (by omega) (by norm_num at lo ⊢; exact lo) (by norm_num at hi ⊢; exact hi)
    · have t_eq : 2 ^ 52 + g % 2 ^ 52 = 2 ^ 51 + 2150364113378075 + f / 2 := by omega
      have G_eq : ((g / 2 ^ 52 : Nat) : ℤ) = F / 2 + 512 := by omega
      have hh0' : (101435700307173 : ℝ) ≤ ((f / 2 : Nat) : ℝ) := by
        exact_mod_cast (show 101435700307173 ≤ f / 2 by omega)
      have hh1 : ((f / 2 : Nat) : ℝ) ≤ 2 ^ 51 := by exact_mod_cast (show f / 2 ≤ 2 ^ 51 by omega)
      obtain ⟨lo, hi⟩ := caseCarry _ _ hh0' hh1 hb0 hb1
      rw [t_eq]
      push_cast
      exact ratio_close _ _ _ _ 52 (by omega) (by norm_num at lo ⊢; exact lo) (by norm_num at hi ⊢; exact hi)

/-- The exact step of Newton from `r`, within `δ * s` of the root `s`, lies from `s` to `s + 8 / 15 * δ ^ 2 * s`. -/
theorem exact_step (s r δ : ℝ) (hs : 0 < s) (hr : |r - s| ≤ δ * s) (hδ : δ ≤ 1 / 16) :
    s ≤ (r + s ^ 2 / r) / 2 ∧ (r + s ^ 2 / r) / 2 ≤ s + 8 / 15 * (δ ^ 2 * s) := by
  obtain ⟨r1, r2⟩ := abs_le.mp hr
  have rlow : 15 / 16 * s ≤ r := by nlinarith
  have rpos : 0 < r := by linarith
  have ident : (r + s ^ 2 / r) / 2 - s = (r - s) ^ 2 / (2 * r) := by
    field_simp
    ring
  have sq : (r - s) ^ 2 ≤ (δ * s) ^ 2 := by
    rw [← sq_abs]
    exact pow_le_pow_left₀ (abs_nonneg _) hr 2
  constructor
  · have : 0 ≤ (r - s) ^ 2 / (2 * r) := by positivity
    linarith
  · have q : (r - s) ^ 2 / (2 * r) ≤ 8 / 15 * (δ ^ 2 * s) := by
      rw [div_le_iff₀ (by positivity)]
      nlinarith
    linarith

/-- A step of Newton with a rounding at the quotient, at the sum and at the half. From `r` within `δ * s` of the root
`s`, with `δ` at most `1 / 16`, the step lies within `(3 / 5 * δ ^ 2 + 3 * 2 ^ -53) * s` of `s`. -/
theorem newton_real (s r q t n δ : ℝ) (hs : 0 < s) (hr : |r - s| ≤ δ * s) (hδ : δ ≤ 1 / 16)
    (hq : |q - s ^ 2 / r| ≤ |s ^ 2 / r| * 2 ^ (-53 : ℤ)) (ht : |t - (r + q)| ≤ |r + q| * 2 ^ (-53 : ℤ))
    (hn : |n - 1 / 2 * t| ≤ |1 / 2 * t| * 2 ^ (-53 : ℤ)) :
    |n - s| ≤ (3 / 5 * δ ^ 2 + 3 * 2 ^ (-53 : ℤ)) * s := by
  obtain ⟨e1, e2⟩ := exact_step s r δ hs hr hδ
  obtain ⟨r1, r2⟩ := abs_le.mp hr
  have rlow : 15 / 16 * s ≤ r := by nlinarith
  have rpos : 0 < r := by linarith
  have Qpos : 0 < s ^ 2 / r := by positivity
  have Qhi : s ^ 2 / r ≤ 16 / 15 * s := by
    rw [div_le_iff₀ rpos]
    nlinarith
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  rw [u] at hq ht hn ⊢
  rw [abs_of_pos Qpos] at hq
  obtain ⟨q1, q2⟩ := abs_le.mp hq
  have δs : δ ^ 2 * s ≤ 1 / 256 * s := by nlinarith
  have qpos : 0 < r + q := by nlinarith
  rw [abs_of_pos qpos] at ht
  obtain ⟨t1, t2⟩ := abs_le.mp ht
  have tpos : 0 < 1 / 2 * t := by nlinarith
  rw [abs_of_pos tpos] at hn
  obtain ⟨n1, n2⟩ := abs_le.mp hn
  rw [abs_le]
  constructor <;> nlinarith

/-- A rational from `2 ^ -1022` to `2 ^ 1023` in size, as a real, lies in the range of `rel_round`. -/
theorem range_ok (q : Rat) (lo : (2 : ℝ) ^ (-1022 : ℤ) ≤ |(q : ℝ)|)
    (hi : |(q : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ)) :
    pow2 (-1022) ≤ Near.magnitude q ∧ Near.magnitude q ≤ Near.greatest := by
  constructor
  · have h : ((pow2 (-1022) : Rat) : ℝ) ≤ ((Near.magnitude q : Rat) : ℝ) := by
      rw [pow2_real, magnitude_real]
      exact lo
    exact_mod_cast h
  · have h : ((Near.magnitude q : Rat) : ℝ) ≤ ((pow2 1023 : Rat) : ℝ) := by
      rw [pow2_real, magnitude_real]
      exact hi
    exact Rat.le_trans (by exact_mod_cast h) Near.pow1023_le

/-- The ends of the range, against `2 ^ -511` and `2 ^ 512`. -/
theorem range_ends : (2 : ℝ) ^ (-1022 : ℤ) ≤ (2 : ℝ) ^ (-511 : ℤ) / 2 ∧
    4 * (2 : ℝ) ^ (512 : ℤ) ≤ (2 : ℝ) ^ (1023 : ℤ) := by
  constructor
  · have e : (2 : ℝ) ^ (-511 : ℤ) / 2 = 2 ^ (-512 : ℤ) := by
      rw [show (-512 : ℤ) = -511 + -1 by norm_num, zpow_add₀ (by norm_num), zpow_neg_one]
      ring
    rw [e]
    exact zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  · rw [show (1023 : ℤ) = 512 + 511 by norm_num, zpow_add₀ (by norm_num)]
    have four : (4 : ℝ) ≤ 2 ^ (511 : ℤ) := by
      have t : (2 : ℝ) ^ (2 : ℤ) ≤ 2 ^ (511 : ℤ) := zpow_le_zpow_right₀ (by norm_num) (by norm_num)
      rw [show (2 : ℝ) ^ (2 : ℤ) = 4 by norm_num] at t
      exact t
    have p : (0 : ℝ) < 2 ^ (512 : ℤ) := by positivity
    calc 4 * (2 : ℝ) ^ (512 : ℤ) = 2 ^ (512 : ℤ) * 4 := by ring
      _ ≤ 2 ^ (512 : ℤ) * 2 ^ (511 : ℤ) := mul_le_mul_of_nonneg_left four p.le

/-- `rootStep` at finite bits `v` of a value `s ^ 2`, from finite bits `r` within `δ * s` of `s`. The root `s` lies
from `2 ^ -511` to `2 ^ 512`, and `δ` is at most `1 / 16`. The step gives finite bits below `2 ^ 64`, within
`(3 / 5 * δ ^ 2 + 3 * 2 ^ -53) * s` of `s`. -/
theorem step_bits (v r : Nat) (fv : binary64.finite v = true) (fr : binary64.finite r = true) (s δ : ℝ)
    (hs : 0 < s) (sv : (binary64.value v : ℝ) = s ^ 2) (slo : (2 : ℝ) ^ (-511 : ℤ) ≤ s)
    (shi : s ≤ (2 : ℝ) ^ (512 : ℤ)) (hr : |(binary64.value r : ℝ) - s| ≤ δ * s) (hδ : δ ≤ 1 / 16) :
    binary64.finite (Functions.rootStep v r) = true ∧ Functions.rootStep v r < 2 ^ 64 ∧
      |(binary64.value (Functions.rootStep v r) : ℝ) - s| ≤ (3 / 5 * δ ^ 2 + 3 * 2 ^ (-53 : ℤ)) * s := by
  obtain ⟨E1, E2⟩ := range_ends
  have B0 : (0 : ℝ) < 2 ^ (512 : ℤ) := by positivity
  have A0 : (0 : ℝ) < 2 ^ (-511 : ℤ) := by positivity
  generalize hB : (2 : ℝ) ^ (512 : ℤ) = B at *
  generalize hC : (2 : ℝ) ^ (1023 : ℤ) = C at *
  generalize hA : (2 : ℝ) ^ (-511 : ℤ) = A at *
  generalize hL : (2 : ℝ) ^ (-1022 : ℤ) = L at *
  obtain ⟨r1, r2⟩ := abs_le.mp hr
  have δs : 0 ≤ δ * s := le_trans (abs_nonneg _) hr
  have δ16 : δ * s ≤ 1 / 16 * s := mul_le_mul_of_nonneg_right hδ hs.le
  generalize hR : (binary64.value r : ℝ) = R at r1 r2 hr
  have rlow : 15 / 16 * s ≤ R := by linarith
  have rhigh : R ≤ 17 / 16 * s := by linarith
  have rpos : (0 : ℝ) < R := by linarith
  have rne : binary64.value r ≠ 0 := by
    intro z
    rw [z] at hR
    rw [← hR] at rpos
    simp at rpos
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  unfold Functions.rootStep Functions.mul Functions.add Functions.div
  -- the quotient
  have Qpos : 0 < s ^ 2 / R := by positivity
  have Qlo : 16 / 17 * s ≤ s ^ 2 / R := by
    rw [le_div_iff₀ rpos]
    have := mul_le_mul_of_nonneg_left rhigh hs.le
    nlinarith
  have Qhi : s ^ 2 / R ≤ 16 / 15 * s := by
    rw [div_le_iff₀ rpos]
    have := mul_le_mul_of_nonneg_left rlow hs.le
    nlinarith
  generalize hQ : s ^ 2 / R = Q at Qpos Qlo Qhi
  have qcast : ((binary64.value v / binary64.value r : Rat) : ℝ) = Q := by
    push_cast
    rw [sv, hR, hQ]
  have qlo : L ≤ |((binary64.value v / binary64.value r : Rat) : ℝ)| := by
    rw [qcast, abs_of_pos Qpos]
    linarith
  have qhi : |((binary64.value v / binary64.value r : Rat) : ℝ)| ≤ C := by
    rw [qcast, abs_of_pos Qpos]
    linarith only [Qhi, shi, E2, B0]
  obtain ⟨g1, g2⟩ := range_ok _ (by rw [hL]; exact qlo) (by rw [hC]; exact qhi)
  obtain ⟨d1, d2, dfin, -⟩ := Relative.div_rel v r fv fr rne g1 g2
  have hq := rel_real _ _ d1 d2
  rw [qcast] at hq
  generalize binary64.div v r = d at hq dfin ⊢
  generalize hD : (binary64.value d : ℝ) = D at hq
  have hq' := hq
  rw [abs_of_pos Qpos, u] at hq'
  obtain ⟨q1, q2⟩ := abs_le.mp hq'
  -- the sum
  have scast : ((binary64.value r + binary64.value d : Rat) : ℝ) = R + D := by
    push_cast
    rw [hR, hD]
  have Spos : (0 : ℝ) < R + D := by linarith
  have slo' : L ≤ |((binary64.value r + binary64.value d : Rat) : ℝ)| := by
    rw [scast, abs_of_pos Spos]
    linarith
  have shi' : |((binary64.value r + binary64.value d : Rat) : ℝ)| ≤ C := by
    rw [scast, abs_of_pos Spos]
    linarith only [rhigh, q2, Qhi, Qpos, shi, E2, B0]
  obtain ⟨g3, g4⟩ := range_ok _ (by rw [hL]; exact slo') (by rw [hC]; exact shi')
  obtain ⟨a1, a2, afin, -⟩ := Relative.add_rel r d fr dfin g3 g4
  have ht := rel_real _ _ a1 a2
  rw [scast] at ht
  generalize binary64.add r d = a at ht afin ⊢
  generalize hA : (binary64.value a : ℝ) = A at ht
  have ht' := ht
  rw [abs_of_pos Spos, u] at ht'
  obtain ⟨t1, t2⟩ := abs_le.mp ht'
  -- the half
  obtain ⟨hfin, hval, -⟩ := Round.half_facts
  have hcast : ((binary64.value Functions.half * binary64.value a : Rat) : ℝ) = 1 / 2 * A := by
    rw [hval, ← hA]
    push_cast
    ring
  have Hpos : (0 : ℝ) < 1 / 2 * A := by linarith
  have hlo : L ≤ |((binary64.value Functions.half * binary64.value a : Rat) : ℝ)| := by
    rw [hcast, abs_of_pos Hpos]
    linarith
  have hhi : |((binary64.value Functions.half * binary64.value a : Rat) : ℝ)| ≤ C := by
    rw [hcast, abs_of_pos Hpos]
    linarith only [t2, rhigh, rpos, q2, Qhi, Qpos, shi, E2, B0]
  obtain ⟨g5, g6⟩ := range_ok _ (by rw [hL]; exact hlo) (by rw [hC]; exact hhi)
  obtain ⟨m1, m2, mfin, mb⟩ := Relative.mul_rel Functions.half a hfin afin g5 g6
  have hn := rel_real _ _ m1 m2
  rw [hcast] at hn
  refine ⟨mfin, mb, ?_⟩
  rw [← hQ] at hq
  exact newton_real s R D A _ δ hs hr hδ hq ht hn

/-- A normal value above 0 lies from `2 ^ -1022` to below `2 ^ 1024`. -/
theorem normal_range (v : Nat) (hv : v < 2 ^ 64) (hs : binary64.sign v = false) (F1 : binary64.field v ≠ 0)
    (F2 : binary64.field v ≠ 2047) :
    (2 : ℝ) ^ (-1022 : ℤ) ≤ (binary64.value v : ℝ) ∧ (binary64.value v : ℝ) < (2 : ℝ) ^ (1024 : ℤ) := by
  obtain ⟨-, Flt, flt⟩ := decompose v hv
  have vval := value_normal v F1
  rw [hs] at vval
  simp only [signOf, Bool.false_eq_true, ↓reduceIte, one_mul] at vval
  have vR : (binary64.value v : ℝ) = ((2 ^ 52 + binary64.fraction v : Nat) : ℝ) *
      (2 : ℝ) ^ ((binary64.field v : ℤ) - 1075) := by
    rw [vval]
    push_cast
    rw [pow2_real]
  rw [vR]
  have flo : (1 : ℤ) ≤ binary64.field v := by omega
  have fhi : (binary64.field v : ℤ) ≤ 2046 := by omega
  have m1 : (2 : ℝ) ^ (52 : ℕ) ≤ ((2 ^ 52 + binary64.fraction v : Nat) : ℝ) := by
    exact_mod_cast (show 2 ^ 52 ≤ 2 ^ 52 + binary64.fraction v by omega)
  have m2 : ((2 ^ 52 + binary64.fraction v : Nat) : ℝ) < (2 : ℝ) ^ (53 : ℕ) := by
    exact_mod_cast (show 2 ^ 52 + binary64.fraction v < 2 ^ 53 by omega)
  have e1 : (2 : ℝ) ^ (-1022 : ℤ) = 2 ^ (52 : ℕ) * 2 ^ ((1 : ℤ) - 1075) := by
    rw [← zpow_natCast, ← zpow_add₀ (by norm_num)]
    norm_num
  have e2 : (2 : ℝ) ^ (1024 : ℤ) = 2 ^ (53 : ℕ) * 2 ^ ((2046 : ℤ) - 1075) := by
    rw [← zpow_natCast, ← zpow_add₀ (by norm_num)]
    norm_num
  have p1 : (2 : ℝ) ^ ((1 : ℤ) - 1075) ≤ 2 ^ ((binary64.field v : ℤ) - 1075) :=
    zpow_le_zpow_right₀ (by norm_num) (by omega)
  have p2 : (2 : ℝ) ^ ((binary64.field v : ℤ) - 1075) ≤ 2 ^ ((2046 : ℤ) - 1075) :=
    zpow_le_zpow_right₀ (by norm_num) (by omega)
  have q0 : (0 : ℝ) < 2 ^ ((binary64.field v : ℤ) - 1075) := by positivity
  constructor
  · rw [e1]
    exact mul_le_mul m1 p1 (by positivity) (by positivity)
  · rw [e2]
    calc ((2 ^ 52 + binary64.fraction v : Nat) : ℝ) * 2 ^ ((binary64.field v : ℤ) - 1075)
        < 2 ^ (53 : ℕ) * 2 ^ ((binary64.field v : ℤ) - 1075) := mul_lt_mul_of_pos_right m2 q0
      _ ≤ 2 ^ (53 : ℕ) * 2 ^ ((2046 : ℤ) - 1075) := mul_le_mul_of_nonneg_left p2 (by positivity)

/-- The root of a value from `2 ^ -1022` to below `2 ^ 1024` lies from `2 ^ -511` to `2 ^ 512`. -/
theorem sqrt_range (V : ℝ) (lo : (2 : ℝ) ^ (-1022 : ℤ) ≤ V) (hi : V < (2 : ℝ) ^ (1024 : ℤ)) :
    (2 : ℝ) ^ (-511 : ℤ) ≤ Real.sqrt V ∧ Real.sqrt V ≤ (2 : ℝ) ^ (512 : ℤ) := by
  have sq1 : ((2 : ℝ) ^ (-511 : ℤ)) ^ 2 = 2 ^ (-1022 : ℤ) := by
    rw [← zpow_natCast, ← zpow_mul]
    norm_num
  have sq2 : ((2 : ℝ) ^ (512 : ℤ)) ^ 2 = 2 ^ (1024 : ℤ) := by
    rw [← zpow_natCast, ← zpow_mul]
    norm_num
  constructor
  · apply Real.le_sqrt_of_sq_le
    rw [sq1]
    exact lo
  · rw [Real.sqrt_le_left (by positivity)]
    rw [sq2]
    exact hi.le

/-- A guess above 0, whose square lies from `19 / 20` to `11 / 10` of `s ^ 2`, lies within `s / 20` of `s`. -/
theorem guess_near (s G : ℝ) (hs : 0 < s) (hG : 0 < G)
    (lo : 19 / 20 * s ^ 2 ≤ G ^ 2) (hi : G ^ 2 ≤ 11 / 10 * s ^ 2) :
    |G - s| ≤ 1 / 20 * s := by
  rw [abs_le]
  constructor
  · nlinarith
  · nlinarith

/-- The step bound, weakened to a set bound `D'` of the next step. -/
theorem step_next (v r : Nat) (fv : binary64.finite v = true) (fr : binary64.finite r = true) (s D D' : ℝ)
    (hs : 0 < s) (sv : (binary64.value v : ℝ) = s ^ 2) (slo : (2 : ℝ) ^ (-511 : ℤ) ≤ s)
    (shi : s ≤ (2 : ℝ) ^ (512 : ℤ)) (hr : |(binary64.value r : ℝ) - s| ≤ D * s) (hD : D ≤ 1 / 16)
    (next : 3 / 5 * D ^ 2 + 3 * (2 : ℝ) ^ (-53 : ℤ) ≤ D') :
    binary64.finite (Functions.rootStep v r) = true ∧ Functions.rootStep v r < 2 ^ 64 ∧
      |(binary64.value (Functions.rootStep v r) : ℝ) - s| ≤ D' * s := by
  obtain ⟨f, b, h⟩ := step_bits v r fv fr s D hs sv slo shi hr hD
  exact ⟨f, b, le_trans h (mul_le_mul_of_nonneg_right next hs.le)⟩

/-- `rootNormal` at bits of a normal value above 0 lies within `2 ^ -51` of the real root, times the root. -/
theorem rootNormal_bound (v : Nat) (hv : v < 2 ^ 64) (hs : binary64.sign v = false) (F1 : binary64.field v ≠ 0)
    (F2 : binary64.field v ≠ 2047) :
    binary64.finite (Functions.rootNormal v) = true ∧ Functions.rootNormal v < 2 ^ 64 ∧
      |(binary64.value (Functions.rootNormal v) : ℝ) - Real.sqrt (binary64.value v)| ≤
        (2 : ℝ) ^ (-51 : ℤ) * Real.sqrt (binary64.value v) := by
  obtain ⟨Vlo, Vhi⟩ := normal_range v hv hs F1 F2
  have Vpos : (0 : ℝ) < (binary64.value v : ℝ) := lt_of_lt_of_le (by positivity) Vlo
  obtain ⟨slo, shi⟩ := sqrt_range _ Vlo Vhi
  have hs0 : 0 < Real.sqrt (binary64.value v) := Real.sqrt_pos.mpr Vpos
  have sv : (binary64.value v : ℝ) = Real.sqrt (binary64.value v) ^ 2 := (Real.sq_sqrt Vpos.le).symm
  have fv : binary64.finite v = true := finite_of_field v (by have := (decompose v hv).2.1; omega)
  obtain ⟨gf, gb, gpos, glo, ghi⟩ := guess_square v hv hs F1
  generalize Real.sqrt (binary64.value v) = s at hs0 sv slo shi ⊢
  rw [sv] at glo ghi
  have g0 := guess_near s _ hs0 gpos glo ghi
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have u51 : (2 : ℝ) ^ (-51 : ℤ) = 1 / 2 ^ 51 := by norm_num
  unfold Functions.rootNormal
  obtain ⟨f1, b1, h1⟩ := step_next v _ fv gf s (1 / 20) (1 / 600) hs0 sv slo shi g0 (by norm_num)
    (by rw [u]; norm_num)
  obtain ⟨f2, b2, h2⟩ := step_next v _ fv f1 s (1 / 600) (1 / 500000) hs0 sv slo shi h1 (by norm_num)
    (by rw [u]; norm_num)
  obtain ⟨f3, b3, h3⟩ := step_next v _ fv f2 s (1 / 500000) (1 / 2 ^ 38) hs0 sv slo shi h2 (by norm_num)
    (by rw [u]; norm_num)
  obtain ⟨f4, b4, h4⟩ := step_next v _ fv f3 s (1 / 2 ^ 38) (2 ^ (-51 : ℤ)) hs0 sv slo shi h3 (by norm_num)
    (by rw [u, u51]; norm_num)
  exact ⟨f4, b4, h4⟩

/-- Bits with a set sign hold a value at most 0. So bits of a value above 0 have a clear sign. -/
theorem sign_of_pos (v : Nat) (pos : 0 < binary64.value v) : binary64.sign v = false := by
  cases h : binary64.sign v
  · rfl
  · exfalso
    unfold Format.value at pos
    rw [h] at pos
    simp only [↓reduceIte] at pos
    have s0 : (0 : Rat) ≤ (binary64.significand v : Rat) := Rat.natCast_nonneg
    have p0 := pow2_pos (binary64.scale v)
    have : (-1 : Rat) * (binary64.significand v : Rat) * pow2 (binary64.scale v) ≤ 0 := by
      have := Rat.mul_nonneg s0 (Rat.le_of_lt p0)
      grind
    exact absurd pos (Rat.not_lt.mpr this)

/-- The value of bits with an exponent field of 0: the fraction at the power -1074. -/
theorem subnormal_value (v : Nat) (F0 : binary64.field v = 0) :
    binary64.value v = signOf (binary64.sign v) * (binary64.fraction v : Rat) * pow2 (-1074) := by
  unfold Format.value Format.significand Format.scale
  simp only [F0, ↓reduceIte]
  unfold signOf
  rfl

/-- `arith_root` of finite bits of a value above 0 lies within `2 ^ -50` of the real root, times the root. Its bits
are finite and below `2 ^ 64`. -/
theorem root_bound (v : Nat) (hv : v < 2 ^ 64) (fv : binary64.finite v = true) (pos : 0 < binary64.value v) :
    binary64.finite (Functions.root v) = true ∧ Functions.root v < 2 ^ 64 ∧
      |(binary64.value (Functions.root v) : ℝ) - Real.sqrt (binary64.value v)| ≤
        (2 : ℝ) ^ (-50 : ℤ) * Real.sqrt (binary64.value v) := by
  have hs := sign_of_pos v pos
  obtain ⟨-, Flt, flt⟩ := decompose v hv
  have F2 : binary64.field v ≠ 2047 := by
    unfold Format.finite at fv
    rw [Exact.fieldMax] at fv
    simpa using fv
  obtain ⟨zf, zv, -⟩ := Round.zero_facts false
  have zbits : Functions.zero = binary64.zero false := rfl
  have notLe : Functions.le v Functions.zero = false := by
    unfold Functions.le Format.le
    rw [zbits, Floor.lt_finite v _ fv zf, Round.eq_finite v _ fv zf, zv]
    simp only [Bool.or_eq_false_iff, decide_eq_false_iff_not]
    exact ⟨Rat.not_lt.mpr (Rat.le_of_lt pos), fun h => absurd h (Rat.ne_of_gt pos)⟩
  have u50 : (2 : ℝ) ^ (-51 : ℤ) ≤ 2 ^ (-50 : ℤ) := zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  have Vpos : (0 : ℝ) < (binary64.value v : ℝ) := by exact_mod_cast pos
  have s0 : 0 ≤ Real.sqrt (binary64.value v) := Real.sqrt_nonneg _
  unfold Functions.root
  rw [notLe, finite_field, fv, exponent_field]
  simp only [Bool.false_eq_true, ↓reduceIte, Bool.not_true]
  by_cases F0 : binary64.field v = 0
  · -- a subnormal value: scaled up by 2 ^ 54, its root scaled down by 2 ^ 27
    rw [ite_eq_left (by omega)]
    have sv := subnormal_value v F0
    rw [hs] at sv
    have fpos : 0 < binary64.fraction v := by
      rcases Nat.eq_zero_or_pos (binary64.fraction v) with h | h
      · rw [sv, h] at pos
        simp at pos
      · exact h
    have L : (binary64.fraction v).log2 < 52 := (Nat.log2_lt (by omega)).mpr flt
    obtain ⟨wf, wv, wb⟩ := Scale.mul_twoTo v 54 fv (by norm_num) (by norm_num) false (binary64.fraction v) (-1074)
      (by omega) sv (by norm_num) (by omega)
    generalize hw : Functions.mul v (Functions.twoTo 54) = w at wf wv wb ⊢
    have wpos : 0 < binary64.value w := by
      rw [wv]
      exact Rat.mul_pos pos (pow2_pos 54)
    have ws := sign_of_pos w wpos
    obtain ⟨-, Fw, -⟩ := decompose w wb
    have Fw2 : binary64.field w ≠ 2047 := by
      unfold Format.finite at wf
      rw [Exact.fieldMax] at wf
      simpa using wf
    have Fw0 : binary64.field w ≠ 0 := by
      intro h
      have wsv := subnormal_value w h
      rw [ws] at wsv
      have fl : binary64.fraction w < 2 ^ 52 := (decompose w wb).2.2
      have big : pow2 (-1020) ≤ binary64.value w := by
        rw [wv, sv]
        simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul]
        rw [Rat.mul_assoc, ← pow2_add]
        have : (1 : Rat) ≤ (binary64.fraction v : Rat) := by exact_mod_cast fpos
        have := Rat.mul_le_mul_of_nonneg_right this (Rat.le_of_lt (pow2_pos (-1074 + 54)))
        rw [Rat.one_mul] at this
        exact this
      have small : binary64.value w < pow2 (-1022) := by
        rw [wsv]
        simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul]
        have c : ((binary64.fraction w : Nat) : Rat) < ((2 ^ 52 : Nat) : Rat) := by exact_mod_cast fl
        rw [← pow2_natCast 52] at c
        have := Rat.mul_lt_mul_of_pos_right c (pow2_pos (-1074))
        rw [← pow2_add] at this
        exact this
      have := pow2_le_pow2 (show (-1022 : Int) ≤ -1020 by decide)
      exact absurd (Rat.le_trans this big) (Rat.not_le.mpr small)
    obtain ⟨rf, -, rb⟩ := rootNormal_bound w wb ws Fw0 Fw2
    generalize hr : Functions.rootNormal w = r at rf rb ⊢
    -- the root of the scaled value is the root times 2 ^ 27
    obtain ⟨Wlo, Whi⟩ := normal_range w wb ws Fw0 Fw2
    obtain ⟨Slo, Shi⟩ := sqrt_range _ Wlo Whi
    have wR : (binary64.value w : ℝ) = (binary64.value v : ℝ) * 2 ^ (54 : ℤ) := by
      rw [wv]
      push_cast
      rw [pow2_real]
    have root54 : Real.sqrt ((binary64.value v : ℝ) * 2 ^ (54 : ℤ)) =
        Real.sqrt (binary64.value v) * 2 ^ (27 : ℤ) := by
      rw [Real.sqrt_mul' _ (by positivity)]
      congr 1
      rw [show (2 : ℝ) ^ (54 : ℤ) = (2 ^ (27 : ℤ)) ^ 2 by rw [← zpow_natCast, ← zpow_mul]; norm_num]
      exact Real.sqrt_sq (by positivity)
    rw [wR, root54] at rb Slo Shi
    -- the product with 2 ^ -27
    obtain ⟨tf, -, tv, -⟩ := Scale.twoTo_facts (-27) (by norm_num) (by norm_num)
    have xcast : ((binary64.value r * binary64.value (Functions.twoTo (-27)) : Rat) : ℝ) =
        (binary64.value r : ℝ) * 2 ^ (-27 : ℤ) := by
      rw [tv]
      push_cast
      rw [pow2_real]
    have PT : (2 : ℝ) ^ (27 : ℤ) * 2 ^ (-27 : ℤ) = 1 := by
      rw [← zpow_add₀ (by norm_num)]
      norm_num
    have E3 : (2 : ℝ) ^ (-1022 : ℤ) ≤ 1 / 2 * (2 ^ (-511 : ℤ) * 2 ^ (-27 : ℤ)) := by
      rw [← zpow_add₀ (by norm_num)]
      have : (2 : ℝ) ^ (-1022 : ℤ) ≤ 2 ^ (-539 : ℤ) := zpow_le_zpow_right₀ (by norm_num) (by norm_num)
      have e : (2 : ℝ) ^ (-511 + -27 : ℤ) = 2 ^ (-539 : ℤ) * 2 := by
        rw [show (-511 + -27 : ℤ) = -539 + 1 by norm_num, zpow_add₀ (by norm_num), zpow_one]
      rw [e]
      linarith
    have E4 : 2 * (2 ^ (512 : ℤ) * 2 ^ (-27 : ℤ)) ≤ (2 : ℝ) ^ (1023 : ℤ) := by
      have e : (2 : ℝ) * (2 ^ (512 : ℤ) * 2 ^ (-27 : ℤ)) = 2 ^ (486 : ℤ) := by
        rw [← zpow_add₀ (by norm_num), ← zpow_one_add₀ (by norm_num)]
        norm_num
      rw [e]
      exact zpow_le_zpow_right₀ (by norm_num) (by norm_num)
    have u51 : (2 : ℝ) ^ (-51 : ℤ) = 1 / 2 ^ 51 := by norm_num
    have u53 : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
    have u50' : (2 : ℝ) ^ (-50 : ℤ) = 1 / 2 ^ 50 := by norm_num
    have T0 : (0 : ℝ) < 2 ^ (-27 : ℤ) := by positivity
    have spos : 0 < Real.sqrt (binary64.value v) := Real.sqrt_pos.mpr Vpos
    generalize Real.sqrt (binary64.value v) = s at rb s0 spos Slo Shi ⊢
    generalize hR : (binary64.value r : ℝ) = R at rb xcast
    generalize (2 : ℝ) ^ (27 : ℤ) = P at rb Slo Shi PT
    generalize (2 : ℝ) ^ (-27 : ℤ) = T at xcast PT E3 E4 T0
    rw [u51] at rb
    obtain ⟨b1, b2⟩ := abs_le.mp rb
    -- the scaled root s * P times T is s
    have sPT : s * P * T = s := by rw [mul_assoc, PT, mul_one]
    have RT1 : (1 - 1 / 2 ^ 51) * (s * P * T) ≤ R * T := by
      rw [← mul_assoc]
      exact mul_le_mul_of_nonneg_right (by linarith) T0.le
    have RT2 : R * T ≤ (1 + 1 / 2 ^ 51) * (s * P * T) := by
      rw [← mul_assoc]
      exact mul_le_mul_of_nonneg_right (by linarith) T0.le
    have sl : 2 ^ (-511 : ℤ) * T ≤ s * P * T := mul_le_mul_of_nonneg_right Slo T0.le
    have sh : s * P * T ≤ 2 ^ (512 : ℤ) * T := mul_le_mul_of_nonneg_right Shi T0.le
    have xpos : 0 < R * T := by nlinarith
    have xlo : (2 : ℝ) ^ (-1022 : ℤ) ≤
        |((binary64.value r * binary64.value (Functions.twoTo (-27)) : Rat) : ℝ)| := by
      rw [xcast, abs_of_pos xpos]
      nlinarith
    have xhi : |((binary64.value r * binary64.value (Functions.twoTo (-27)) : Rat) : ℝ)| ≤
        (2 : ℝ) ^ (1023 : ℤ) := by
      rw [xcast, abs_of_pos xpos]
      have Y0 : 0 ≤ (2 : ℝ) ^ (512 : ℤ) * T := by positivity
      calc R * T ≤ (1 + 1 / 2 ^ 51) * (s * P * T) := RT2
        _ ≤ (1 + 1 / 2 ^ 51) * (2 ^ (512 : ℤ) * T) := mul_le_mul_of_nonneg_left sh (by norm_num)
        _ ≤ 2 * (2 ^ (512 : ℤ) * T) := mul_le_mul_of_nonneg_right (by norm_num) Y0
        _ ≤ 2 ^ (1023 : ℤ) := E4
    obtain ⟨g1, g2⟩ := range_ok _ xlo xhi
    obtain ⟨m1, m2, mf, mb⟩ := Relative.mul_rel r (Functions.twoTo (-27)) rf tf g1 g2
    have hm := rel_real _ _ m1 m2
    rw [xcast, abs_of_pos xpos, u53] at hm
    obtain ⟨c1, c2⟩ := abs_le.mp hm
    unfold Functions.mul
    refine ⟨mf, mb, ?_⟩
    rw [u50', abs_le]
    constructor <;> nlinarith
  · rw [ite_eq_right (by omega)]
    obtain ⟨f, b, h⟩ := rootNormal_bound v hv hs F0 F2
    exact ⟨f, b, le_trans h (mul_le_mul_of_nonneg_right u50 s0)⟩

end Arith.RootBound
