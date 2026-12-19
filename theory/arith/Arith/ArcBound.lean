import Arith.AtanBound
import Arith.RootBound
import Arith.MinMax

/-!
# arith, the error of the arc sine

`arith_asin` clamps its argument to `[-1, 1]`, and gives `π / 2` at the ends. Between them it takes the arc tangent of
`b / √((1 - b) * (1 + b))`.

- `grid`, `below_one`. A double below 1 in size is at most `1 - 2 ^ -53` in size.
- `sqrt_rel`. The root moves by at most the relative error of its argument.
- `arctan_rel`. A relative error `δ` in the argument moves the arc tangent by at most `2 * δ` and the absolute part.
- `asin_real`. The quotient of `arith_asin` on rounded values lies within `2 ^ -47` of `b / √(1 - b ^ 2)`, relative.
- `le_test`, `ge_test`. `le` and `ge` of finite bits are the order of their values.
- `halfPi_facts`. The bits of `π / 2` lie within `4 * 2 ^ -53` of `π / 2`.
- `asin_bound`. `arith_asin` of any finite argument lies within `2 ^ -39` of `arcsin`.
-/

namespace Arith.ArcBound

open Arith Arith.Exact Arith.Bits Arith.Real

/-- The value of bits is a sign, a significand below `2 ^ 53`, and a power from `-1074`. -/
theorem grid (x : Nat) : ∃ (s : Bool) (N : Nat) (E : Int),
    binary64.value x = signOf s * ((N : Rat) * pow2 E) ∧ N < 2 ^ 53 ∧ -1074 ≤ E := by
  refine ⟨binary64.sign x, binary64.significand x, binary64.scale x, ?_, ?_, ?_⟩
  · rw [← Rat.mul_assoc]
    rfl
  · unfold Format.significand Format.fraction
    rw [fractionBits]
    have := Nat.mod_lt x (Nat.two_pow_pos 52)
    split <;> omega
  · unfold Format.scale
    rw [minScale]
    split <;> omega

/-- A double below 1 in size is at most `1 - 2 ^ -53` in size. -/
theorem below_one (x : Nat) (h : |(binary64.value x : ℝ)| < 1) : |(binary64.value x : ℝ)| ≤ 1 - 1 / 2 ^ 53 := by
  obtain ⟨s, N, E, hv, hN, -⟩ := grid x
  have av : |(binary64.value x : ℝ)| = (N : ℝ) * (2 : ℝ) ^ E := by
    rw [hv]
    have p : (0 : ℝ) ≤ (N : ℝ) * (2 : ℝ) ^ E := by positivity
    cases s <;> simp only [signOf, pow2] <;> push_cast <;> simp [abs_of_nonneg p]
  rw [av] at h ⊢
  have N1 : (N : ℝ) ≤ 2 ^ 53 - 1 := by
    have : N + 1 ≤ 2 ^ 53 := hN
    have : (N : ℝ) + 1 ≤ 2 ^ 53 := by exact_mod_cast this
    linarith
  by_cases half : (N : ℝ) * (2 : ℝ) ^ E ≤ 1 / 2
  · have : (1 : ℝ) / 2 ≤ 1 - 1 / 2 ^ 53 := by norm_num
    linarith
  · push Not at half
    have Elo : -53 ≤ E := by
      by_contra hE
      push Not at hE
      have p : (2 : ℝ) ^ E ≤ 1 / 2 ^ 54 := by
        rw [show (1 : ℝ) / 2 ^ 54 = 2 ^ (-54 : ℤ) by norm_num]
        exact zpow_le_zpow_right₀ (by norm_num) (by omega)
      have := mul_le_mul N1 p (by positivity) (by norm_num)
      have : ((2 : ℝ) ^ 53 - 1) * (1 / 2 ^ 54) < 1 / 2 := by norm_num
      linarith
    obtain ⟨j, hj⟩ : ∃ j : Nat, E = -53 + (j : Int) := ⟨(E + 53).toNat, by omega⟩
    have pe : (2 : ℝ) ^ E = (2 : ℝ) ^ j / 2 ^ 53 := by
      rw [hj, zpow_add₀ (by norm_num), zpow_natCast, show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num]
      ring
    rw [pe] at h ⊢
    have M : ((N * 2 ^ j : Nat) : ℝ) = (N : ℝ) * 2 ^ j := by push_cast; ring
    have Mlt : ((N * 2 ^ j : Nat) : ℝ) < 2 ^ 53 := by
      rw [M]
      have : (N : ℝ) * ((2 : ℝ) ^ j / 2 ^ 53) = (N : ℝ) * 2 ^ j / 2 ^ 53 := by ring
      rw [this, div_lt_one (by positivity)] at h
      exact h
    have Mn : N * 2 ^ j < 2 ^ 53 := by exact_mod_cast Mlt
    have Mle : ((N * 2 ^ j : Nat) : ℝ) ≤ 2 ^ 53 - 1 := by
      have : N * 2 ^ j + 1 ≤ 2 ^ 53 := Mn
      have : ((N * 2 ^ j : Nat) : ℝ) + 1 ≤ 2 ^ 53 := by exact_mod_cast this
      linarith
    rw [M] at Mle
    have : (N : ℝ) * ((2 : ℝ) ^ j / 2 ^ 53) = (N : ℝ) * 2 ^ j / 2 ^ 53 := by ring
    rw [this, div_le_iff₀ (by positivity)]
    have : (1 - 1 / 2 ^ 53 : ℝ) * 2 ^ 53 = 2 ^ 53 - 1 := by norm_num
    linarith

/-- The root moves by at most the relative error of its argument. -/
theorem sqrt_rel (t T ε : ℝ) (hT : 0 < T) (ht : |t - T| ≤ ε * T) :
    |Real.sqrt t - Real.sqrt T| ≤ ε * Real.sqrt T := by
  have sT : 0 < Real.sqrt T := Real.sqrt_pos.mpr hT
  have ε0 : 0 ≤ ε := by
    by_contra h
    push Not at h
    have := abs_nonneg (t - T)
    have : ε * T < 0 := mul_neg_of_neg_of_pos h hT
    linarith
  by_cases t0 : t ≤ 0
  · rw [Real.sqrt_eq_zero'.mpr t0, zero_sub, abs_neg, abs_of_pos sT]
    have : T ≤ ε * T := by
      rw [abs_le] at ht
      linarith
    have e1 : 1 ≤ ε := by
      by_contra h
      push Not at h
      have := mul_lt_mul_of_pos_right h hT
      linarith
    nlinarith
  · push Not at t0
    have st : 0 ≤ Real.sqrt t := Real.sqrt_nonneg t
    have sp : 0 < Real.sqrt t + Real.sqrt T := by linarith
    have e : Real.sqrt t - Real.sqrt T = (t - T) / (Real.sqrt t + Real.sqrt T) := by
      rw [eq_div_iff (ne_of_gt sp), show (Real.sqrt t - Real.sqrt T) * (Real.sqrt t + Real.sqrt T) =
        Real.sqrt t * Real.sqrt t - Real.sqrt T * Real.sqrt T by ring, Real.mul_self_sqrt t0.le,
        Real.mul_self_sqrt hT.le]
    rw [e, abs_div, abs_of_pos sp, div_le_iff₀ sp]
    have : ε * T = ε * Real.sqrt T * Real.sqrt T := by
      rw [mul_assoc, Real.mul_self_sqrt hT.le]
    have := mul_le_mul_of_nonneg_left (show Real.sqrt T ≤ Real.sqrt t + Real.sqrt T by linarith)
      (show 0 ≤ ε * Real.sqrt T by positivity)
    linarith

/-- For `X` at least 2, a value `Q` within `δ * X + η` of `X` moves the arc tangent by at most `2 * δ + η`. -/
theorem arctan_rel_far (X Q δ η : ℝ) (hX : 2 ≤ X) (δ0 : 0 ≤ δ) (δ1 : δ ≤ 1 / 4) (η0 : 0 ≤ η) (η1 : η ≤ 1 / 4)
    (h : |Q - X| ≤ δ * X + η) : |Real.arctan Q - Real.arctan X| ≤ 2 * δ + η := by
  have Qlo : X * (3 / 4) - 1 / 4 ≤ Q := by
    rw [abs_le] at h
    nlinarith
  have Qp : 0 < Q := by linarith
  have Xp : 0 < X := by linarith
  have iQ := Real.arctan_inv_of_pos Qp
  have iX := Real.arctan_inv_of_pos Xp
  have e : Real.arctan Q - Real.arctan X = Real.arctan X⁻¹ - Real.arctan Q⁻¹ := by linarith
  rw [e]
  refine le_trans (AtanBound.arctan_lip _ _) ?_
  rw [inv_sub_inv (ne_of_gt Xp) (ne_of_gt Qp), abs_div, abs_of_pos (mul_pos Xp Qp), div_le_iff₀ (mul_pos Xp Qp)]
  have h1 : X ≤ X * Q := by nlinarith
  have h2 : 1 ≤ X * Q := by nlinarith
  have := mul_le_mul_of_nonneg_left h1 (show 0 ≤ 2 * δ by linarith)
  have := mul_le_mul_of_nonneg_left h2 η0
  have := mul_nonneg δ0 Xp.le
  linarith

/-- A value `Q` within `δ * |X| + η` of `X` moves the arc tangent by at most `2 * δ + η`. -/
theorem arctan_rel (X Q δ η : ℝ) (δ0 : 0 ≤ δ) (δ1 : δ ≤ 1 / 4) (η0 : 0 ≤ η) (η1 : η ≤ 1 / 4)
    (h : |Q - X| ≤ δ * |X| + η) : |Real.arctan Q - Real.arctan X| ≤ 2 * δ + η := by
  rcases le_or_gt |X| 2 with hX | hX
  · refine le_trans (AtanBound.arctan_lip _ _) ?_
    have := mul_le_mul_of_nonneg_left hX δ0
    linarith
  · rcases le_or_gt 0 X with s | s
    · rw [abs_of_nonneg s] at h hX
      exact arctan_rel_far X Q δ η hX.le δ0 δ1 η0 η1 h
    · rw [abs_of_neg s] at h hX
      have h' : |(-Q) - (-X)| ≤ δ * (-X) + η := by
        rw [show (-Q) - (-X) = -(Q - X) by ring, abs_neg]
        exact h
      have := arctan_rel_far (-X) (-Q) δ η hX.le δ0 δ1 η0 η1 h'
      rw [Real.arctan_neg, Real.arctan_neg, show -Real.arctan Q - -Real.arctan X =
        -(Real.arctan Q - Real.arctan X) by ring, abs_neg] at this
      exact this

/-- `arith_asin`'s quotient on rounded values, for `S` at most `1 - 2 ^ -53` in size. `m` and `p` lie near `1 - S`
and `1 + S`, `t` near their product, `w` near the root of `t`, and `q` near `S / w`. Then `q` lies within `2 ^ -47` of
`S / √((1 - S) * (1 + S))`, relative, plus the absolute part. -/
theorem asin_real (S m p η : ℝ) (hS : |S| ≤ 1 - 1 / 2 ^ 53) (η1 : η ≤ 1 / 2 ^ 200)
    (hm : |m - (1 - S)| ≤ |1 - S| * (1 / 2 ^ 53) + η) (hp : |p - (1 + S)| ≤ |1 + S| * (1 / 2 ^ 53) + η) :
    |m * p| ≤ 2 ∧ ∀ t : ℝ, |t - m * p| ≤ |m * p| * (1 / 2 ^ 53) + η → 0 < t ∧
      ∀ w : ℝ, |w - Real.sqrt t| ≤ 1 / 2 ^ 50 * Real.sqrt t → (0 < w ∧ |S / w| ≤ 2 ^ 28) ∧
        ∀ q : ℝ, |q - S / w| ≤ |S / w| * (1 / 2 ^ 53) + η →
          |q - S / Real.sqrt ((1 - S) * (1 + S))| ≤ 1 / 2 ^ 47 * |S / Real.sqrt ((1 - S) * (1 + S))| + η := by
  rw [abs_le] at hS
  obtain ⟨hS1, hS2⟩ := hS
  have Sabs : |S| ≤ 1 := by
    rw [abs_le]
    constructor <;> linarith
  have a0 : 1 / 2 ^ 53 ≤ 1 - S := by linarith
  have b0 : 1 / 2 ^ 53 ≤ 1 + S := by linarith
  rw [abs_of_pos (by linarith : (0 : ℝ) < 1 - S)] at hm
  rw [abs_of_pos (by linarith : (0 : ℝ) < 1 + S)] at hp
  have ab0 : 1 / 2 ^ 53 ≤ (1 - S) * (1 + S) := by
    rcases le_or_gt 0 S with h | h
    · nlinarith
    · nlinarith
  have ab1 : (1 - S) * (1 + S) ≤ 1 := by nlinarith [sq_nonneg S]
  have small : (1 : ℝ) / 2 ^ 200 ≤ 1 / 2 ^ 53 * (1 / 2 ^ 60) := by norm_num
  have ηa : η ≤ (1 - S) * (1 / 2 ^ 60) := by nlinarith
  have ηb : η ≤ (1 + S) * (1 / 2 ^ 60) := by nlinarith
  have ηab : η ≤ (1 - S) * (1 + S) * (1 / 2 ^ 60) := by nlinarith
  have hm' : |m - (1 - S)| ≤ (1 - S) * (1 / 2 ^ 53 + 1 / 2 ^ 60) := by linarith
  have hp' : |p - (1 + S)| ≤ (1 + S) * (1 / 2 ^ 53 + 1 / 2 ^ 60) := by linarith
  have pabs : |p| ≤ (1 + S) * (1 + (1 / 2 ^ 53 + 1 / 2 ^ 60)) := by
    have := abs_sub_abs_le_abs_sub p (1 + S)
    rw [abs_of_pos (by linarith : (0 : ℝ) < 1 + S)] at this
    linarith
  have mp : |m * p - (1 - S) * (1 + S)| ≤ (1 - S) * (1 + S) * (3 / 2 ^ 53) := by
    have e : m * p - (1 - S) * (1 + S) = (m - (1 - S)) * p + (1 - S) * (p - (1 + S)) := by ring
    rw [e]
    have := abs_add_le ((m - (1 - S)) * p) ((1 - S) * (p - (1 + S)))
    have h1 : |(m - (1 - S)) * p| ≤ (1 - S) * (1 / 2 ^ 53 + 1 / 2 ^ 60) * ((1 + S) * (1 + (1 / 2 ^ 53 +
        1 / 2 ^ 60))) := by
      rw [abs_mul]
      exact mul_le_mul hm' pabs (abs_nonneg _) (by nlinarith)
    have h2 : |(1 - S) * (p - (1 + S))| ≤ (1 - S) * ((1 + S) * (1 / 2 ^ 53 + 1 / 2 ^ 60)) := by
      rw [abs_mul, abs_of_pos (by linarith : (0 : ℝ) < 1 - S)]
      exact mul_le_mul_of_nonneg_left hp' (by linarith)
    nlinarith
  have mpabs : |m * p| ≤ (1 - S) * (1 + S) * (1 + 3 / 2 ^ 53) := by
    have := abs_sub_abs_le_abs_sub (m * p) ((1 - S) * (1 + S))
    rw [abs_of_pos (by linarith : (0 : ℝ) < (1 - S) * (1 + S))] at this
    linarith
  refine ⟨by nlinarith, ?_⟩
  intro t ht
  have tt : |t - (1 - S) * (1 + S)| ≤ 5 / 2 ^ 53 * ((1 - S) * (1 + S)) := by
    have := abs_sub_le t (m * p) ((1 - S) * (1 + S))
    have := mul_le_mul_of_nonneg_right mpabs (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    nlinarith
  have tpos : 0 < t := by
    rw [abs_le] at tt
    nlinarith
  refine ⟨tpos, ?_⟩
  intro w hw
  have abp : 0 < (1 - S) * (1 + S) := by linarith
  have st := sqrt_rel t ((1 - S) * (1 + S)) (5 / 2 ^ 53) abp tt
  generalize hr : Real.sqrt ((1 - S) * (1 + S)) = r at st ⊢
  have r27 : 1 / 2 ^ 27 ≤ r := by
    rw [← hr, show (1 : ℝ) / 2 ^ 27 = Real.sqrt ((1 / 2 ^ 27) ^ 2) by rw [Real.sqrt_sq (by positivity)]]
    exact Real.sqrt_le_sqrt (by nlinarith)
  have rpos : 0 < r := lt_of_lt_of_le (by positivity) r27
  have stle : Real.sqrt t ≤ r * (1 + 5 / 2 ^ 53) := by
    rw [abs_le] at st
    linarith
  have wr : |w - r| ≤ 1 / 2 ^ 49 * r := by
    have := abs_sub_le w (Real.sqrt t) r
    have := mul_le_mul_of_nonneg_left stle (show (0 : ℝ) ≤ 1 / 2 ^ 50 by positivity)
    linarith
  have wlo : r / 2 ≤ w := by
    rw [abs_le] at wr
    linarith
  have wpos : 0 < w := by linarith
  refine ⟨⟨wpos, ?_⟩, ?_⟩
  · rw [abs_div, abs_of_pos wpos, div_le_iff₀ wpos]
    linarith
  · intro q hq
    have key : |S / w - S / r| ≤ 1 / 2 ^ 48 * (|S| / r) := by
      rw [div_sub_div _ _ (ne_of_gt wpos) (ne_of_gt rpos), abs_div, abs_of_pos (mul_pos wpos rpos),
        div_le_iff₀ (mul_pos wpos rpos), show S * r - w * S = S * (r - w) by ring, abs_mul,
        show 1 / 2 ^ 48 * (|S| / r) * (w * r) = 1 / 2 ^ 48 * |S| * w by field_simp]
      have : |r - w| ≤ 1 / 2 ^ 48 * w := by
        rw [abs_sub_comm]
        linarith
      calc |S| * |r - w| ≤ |S| * (1 / 2 ^ 48 * w) := mul_le_mul_of_nonneg_left this (abs_nonneg _)
        _ = 1 / 2 ^ 48 * |S| * w := by ring
    rw [abs_div, abs_of_pos rpos]
    have sw : |S / w| ≤ (1 + 1 / 2 ^ 48) * (|S| / r) := by
      have := abs_sub_abs_le_abs_sub (S / w) (S / r)
      rw [abs_div S r, abs_of_pos rpos] at this
      linarith
    have := mul_le_mul_of_nonneg_right sw (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    have := abs_sub_le q (S / w) (S / r)
    have : 0 ≤ |S| / r := by positivity
    nlinarith

/-- `le` of finite bits is the order of their values. -/
theorem le_test (x y : Nat) (fx : binary64.finite x = true) (fy : binary64.finite y = true) :
    Functions.le x y = decide (binary64.value x ≤ binary64.value y) := by
  unfold Functions.le Format.le
  rw [Floor.lt_finite _ _ fx fy, Round.eq_finite _ _ fx fy]
  apply Bool.eq_iff_iff.mpr
  simp only [Bool.or_eq_true, decide_eq_true_eq]
  exact ⟨fun h => h.elim le_of_lt le_of_eq, fun h => lt_or_eq_of_le h⟩

/-- `ge` of finite bits is the order of their values. -/
theorem ge_test (x y : Nat) (fx : binary64.finite x = true) (fy : binary64.finite y = true) :
    Functions.ge x y = decide (binary64.value y ≤ binary64.value x) := by
  have := le_test y x fy fx
  unfold Functions.le at this
  unfold Functions.ge Format.ge
  exact this

/-- The bits of `π / 2` are finite and below `2 ^ 64`, within `4 * 2 ^ -53` of `π / 2`. -/
theorem halfPi_facts : binary64.finite (Functions.div Functions.pi Functions.two) = true ∧
    Functions.div Functions.pi Functions.two < 2 ^ 64 ∧
    |(binary64.value (Functions.div Functions.pi Functions.two) : ℝ) - Real.pi / 2| ≤ 4 / 2 ^ 53 := by
  have tiny := ExpBound.tiny_le
  obtain ⟨-, -, pif, piN, piA, -, -, wf, wR⟩ := AtanBound.atan_consts
  have wz : binary64.value Functions.two ≠ 0 := by
    intro h
    have : (binary64.value Functions.two : ℝ) = 0 := by rw [h]; simp
    linarith
  have hb : |(binary64.value Functions.pi : ℝ) / (binary64.value Functions.two : ℝ)| ≤ 2 := by
    rw [wR, abs_div, abs_of_pos (by norm_num : (0 : ℝ) < 2), div_le_iff₀ (by norm_num)]
    linarith
  obtain ⟨hf, hbits, he⟩ := Absolute.div_abs _ _ pif wf wz (le_trans hb (le_trans (by norm_num) ExpBound.k_le))
  rw [show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num, wR] at he
  rw [wR] at hb
  refine ⟨hf, hbits, ?_⟩
  have := mul_le_mul_of_nonneg_right hb (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
  have e2 : |(binary64.value Functions.pi : ℝ) / 2 - Real.pi / 2| ≤ 2 / 2 ^ 53 / 2 := by
    rw [← sub_div, abs_div, abs_of_pos (by norm_num : (0 : ℝ) < 2)]
    exact div_le_div_of_nonneg_right piN (by norm_num)
  have := abs_sub_le (binary64.value (Functions.div Functions.pi Functions.two) : ℝ)
    ((binary64.value Functions.pi : ℝ) / 2) (Real.pi / 2)
  linarith

/-- `arith_asin` of finite bits of `S` is finite and below `2 ^ 64`. It lies within `2 ^ -39` of `arcsin S`. -/
theorem asin_bound (s : Nat) (hs : s < 2 ^ 64) (fs : binary64.finite s = true) :
    binary64.finite (Functions.asin s) = true ∧ Functions.asin s < 2 ^ 64 ∧
      |(binary64.value (Functions.asin s) : ℝ) - Real.arcsin (binary64.value s : ℝ)| ≤ 1 / 2 ^ 39 := by
  have tiny := ExpBound.tiny_le
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have k := ExpBound.k_le
  have η200 : (2 : ℝ) ^ (-1075 : ℤ) ≤ 1 / 2 ^ 200 := by
    rw [show (1 : ℝ) / 2 ^ 200 = 2 ^ (-200 : ℤ) by norm_num]
    exact zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  have η0 : (0 : ℝ) ≤ 2 ^ (-1075 : ℤ) := by positivity
  obtain ⟨m1f, -, m1v, m1b⟩ := round_exact true 1 0 (by decide) (by decide) (by decide) (by decide)
  have e1 : signOf true * ((1 : Nat) : Rat) * pow2 0 = -1 := by norm_num [signOf, pow2]
  rw [e1] at m1f m1v m1b
  have m1f' : binary64.finite (Functions.lit (-1)) = true := m1f
  have m1v' : binary64.value (Functions.lit (-1)) = -1 := m1v
  have m1b' : Functions.lit (-1) < 2 ^ 64 := m1b
  obtain ⟨onef, -, onev, oneb⟩ := Floor.one_facts
  obtain ⟨hpf, hpb, hpe⟩ := halfPi_facts
  have Bf : binary64.finite (Functions.clamp s (Functions.lit (-1)) Functions.one) = true :=
    MinMax.minimum_finite _ _ (MinMax.maximum_finite _ _ fs m1f') onef
  have Bc : Functions.clamp s (Functions.lit (-1)) Functions.one = s ∨
      Functions.clamp s (Functions.lit (-1)) Functions.one = Functions.lit (-1) ∨
      Functions.clamp s (Functions.lit (-1)) Functions.one = Functions.one := by
    unfold Functions.clamp Functions.minimum Functions.maximum
    split_ifs
    · exact Or.inr (Or.inr rfl)
    · exact Or.inr (Or.inl rfl)
    · exact Or.inr (Or.inr rfl)
    · exact Or.inl rfl
  have Bb : Functions.clamp s (Functions.lit (-1)) Functions.one < 2 ^ 64 := by
    rcases Bc with h | h | h
    · rw [h]
      exact hs
    · rw [h]
      exact m1b'
    · rw [h]
      exact oneb
  have Bv : binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one) =
      if 1 < (if binary64.value s < -1 then -1 else binary64.value s) then 1
      else (if binary64.value s < -1 then -1 else binary64.value s) := by
    unfold Functions.clamp
    rw [MinMax.minimum_value _ _ (MinMax.maximum_finite _ _ fs m1f') onef, MinMax.maximum_value _ _ fs m1f', onev,
      m1v']
  unfold Functions.asin
  dsimp only
  rw [ge_test _ _ Bf onef, le_test _ _ Bf m1f', onev, m1v']
  rcases le_or_gt 1 (binary64.value s) with h1 | h1
  · have b1 : binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one) = 1 := by
      rw [Bv]
      split_ifs <;> linarith
    rw [b1]
    simp only [le_refl, decide_true, ↓reduceIte]
    refine ⟨hpf, hpb, ?_⟩
    rw [Real.arcsin_of_one_le (by exact_mod_cast h1)]
    linarith
  rcases le_or_gt (binary64.value s) (-1) with h2 | h2
  · have b2 : binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one) = -1 := by
      rw [Bv]
      split_ifs <;> linarith
    rw [b2]
    simp only [show ¬ ((1 : Rat) ≤ -1) by norm_num, decide_false, Bool.false_eq_true, ↓reduceIte, le_refl,
      decide_true]
    obtain ⟨nf, nb, ne⟩ := TrigBound.neg_close _ hpf hpb _ _ hpe
    refine ⟨nf, nb, ?_⟩
    rw [Real.arcsin_of_le_neg_one (by exact_mod_cast h2)]
    linarith
  have b3 : binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one) = binary64.value s := by
    rw [Bv]
    split_ifs <;> linarith
  rw [b3]
  simp only [show ¬ ((1 : Rat) ≤ binary64.value s) from not_le.mpr h1,
    show ¬ (binary64.value s ≤ -1) from not_le.mpr h2, decide_false, Bool.false_eq_true, ↓reduceIte]
  have SR : (binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one) : ℝ) =
      (binary64.value s : ℝ) := by rw [b3]
  have oneR : (binary64.value Functions.one : ℝ) = 1 := by rw [onev]; norm_num
  have h1R : (binary64.value s : ℝ) < 1 := by exact_mod_cast h1
  have h2R : -1 < (binary64.value s : ℝ) := by exact_mod_cast h2
  have hS := below_one s (by rw [abs_lt]; exact ⟨h2R, h1R⟩)
  generalize Functions.clamp s (Functions.lit (-1)) Functions.one = B at Bf Bb SR ⊢
  obtain ⟨mf, mb, me⟩ := Absolute.sub_abs _ _ onef Bf Bb
    (by
      rw [oneR, SR]
      exact le_trans (show |1 - (binary64.value s : ℝ)| ≤ 1024 by rw [abs_le]; constructor <;> linarith) k)
  rw [u, oneR, SR] at me
  obtain ⟨pf, -, pe⟩ := Absolute.add_abs _ _ onef Bf
    (by
      rw [oneR, SR]
      exact le_trans (show |1 + (binary64.value s : ℝ)| ≤ 1024 by rw [abs_le]; constructor <;> linarith) k)
  rw [u, oneR, SR] at pe
  obtain ⟨mp2, rest⟩ := asin_real _ _ _ _ hS η200 me pe
  obtain ⟨tf, tb, te⟩ := Absolute.mul_abs _ _ mf pf (le_trans mp2 (le_trans (by norm_num) k))
  rw [u] at te
  obtain ⟨tpos, rest2⟩ := rest _ te
  obtain ⟨wf, -, we⟩ := RootBound.root_bound _ tb tf (by exact_mod_cast tpos)
  rw [show (2 : ℝ) ^ (-50 : ℤ) = 1 / 2 ^ 50 by norm_num] at we
  obtain ⟨⟨wpos, qb⟩, rest3⟩ := rest2 _ we
  have wz : binary64.value (Functions.root (Functions.mul (Functions.sub Functions.one B)
      (Functions.add Functions.one B))) ≠ 0 := by
    intro h
    have : (binary64.value (Functions.root (Functions.mul (Functions.sub Functions.one B)
      (Functions.add Functions.one B))) : ℝ) = 0 := by rw [h]; simp
    linarith
  have g28 : (2 : ℝ) ^ 28 ≤ 2 ^ (1023 : ℤ) := by
    calc (2 : ℝ) ^ 28 = 2 ^ (28 : ℤ) := by norm_num
      _ ≤ 2 ^ (1023 : ℤ) := zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  obtain ⟨qf, qbits, qe⟩ := Absolute.div_abs _ _ Bf wf wz
    (by
      rw [SR]
      exact le_trans qb g28)
  rw [u, SR] at qe
  have hq := rest3 _ qe
  obtain ⟨af, ab, ae⟩ := AtanBound.atan_bound _ qbits qf
  refine ⟨af, ab, ?_⟩
  have rel := arctan_rel _ _ (1 / 2 ^ 47) _ (by positivity) (by norm_num) η0 (le_trans tiny (by norm_num)) hq
  rw [Real.arcsin_eq_arctan ⟨h2R, h1R⟩,
    show 1 - (binary64.value s : ℝ) ^ 2 = (1 - (binary64.value s : ℝ)) * (1 + (binary64.value s : ℝ)) by ring]
  have := abs_sub_le (binary64.value (Functions.atan (Functions.div B (Functions.root (Functions.mul
    (Functions.sub Functions.one B) (Functions.add Functions.one B))))) : ℝ)
    (Real.arctan (binary64.value (Functions.div B (Functions.root (Functions.mul (Functions.sub Functions.one B)
      (Functions.add Functions.one B)))) : ℝ))
    (Real.arctan ((binary64.value s : ℝ) / Real.sqrt ((1 - (binary64.value s : ℝ)) * (1 + (binary64.value s : ℝ)))))
  have : (1 : ℝ) / 2 ^ 40 + 2 * (1 / 2 ^ 47) + 1 / 2 ^ 60 ≤ 1 / 2 ^ 39 := by norm_num
  linarith

end Arith.ArcBound
