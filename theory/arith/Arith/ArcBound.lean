import Arith.AtanBound
import Arith.RootBound
import Arith.MinMax

/-!
# arith, the error of the arc sine, the arc cosine and the two-argument arc tangent

`arith_asin` clamps its argument to `[-1, 1]`, and gives `π / 2` at the ends. Between them it takes the arc tangent of
`b / √((1 - b) * (1 + b))`. `arith_acos` clamps its argument the same way, and gives `π` at `-1`. Above `-1` it takes
twice the arc tangent of `√((1 - b) / (1 + b))`.

- `grid`, `below_one`. A double below 1 in size is at most `1 - 2 ^ -53` in size.
- `sqrt_rel`. The root moves by at most the relative error of its argument.
- `arctan_rel`. A relative error `δ` in the argument moves the arc tangent by at most `2 * δ` and the absolute part.
- `asin_real`. The quotient of `arith_asin` on rounded values lies within `2 ^ -47` of `b / √(1 - b ^ 2)`, relative.
- `le_test`, `ge_test`. `le` and `ge` of finite bits are the order of their values.
- `halfPi_facts`. The bits of `π / 2` lie within `4 * 2 ^ -53` of `π / 2`.
- `minus_one_facts`, `pi_bits`, `clamp_facts`. The bits of `-1`, `π` and a clamped argument.
- `asin_bound`. `arith_asin` of any finite argument lies within `2 ^ -39` of `arcsin`.
- `half_angle`. The arc cosine of `b` in `(-1, 1]` is twice the arc tangent of `√((1 - b) / (1 + b))`.
- `sqrt_holder`, `sqrt_near`. The root moves by at most the root of the change, and by a relative and absolute part.
- `acos_real`. The quotient of `arith_acos` on rounded values lies within `5 * 2 ^ -53` of `(1 - b) / (1 + b)`,
  relative.
- `root_near`. `arith_root` of any finite bits lies within `2 ^ -50` of the real root, relative.
- `acos_bound`. `arith_acos` of any finite argument lies within `2 ^ -38` of `arccos`.
- `lt_test`, `gt_test`. `lt` and `gt` of finite bits are the order of their values.
- `arcsin_ratio`, `arg_right`, `arg_left_up`, `arg_left_down`. The argument of `A + D i` through the arc tangent of
  `D / A`.
- `atan_quotient`. The arc tangent of a rounded quotient lies within `2 ^ -40 + 3 * 2 ^ -53` of that of the quotient.
- `atan2_bound`. `arith_atan2` of finite arguments, with `|D / A|` at most `2 ^ 1023`, lies within `2 ^ -39` of the
  argument of `A + D i`.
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

/-- The bits of `-1` are finite, of value `-1`, and below `2 ^ 64`. -/
theorem minus_one_facts : binary64.finite (Functions.lit (-1)) = true ∧ binary64.value (Functions.lit (-1)) = -1 ∧
    Functions.lit (-1) < 2 ^ 64 := by
  obtain ⟨m1f, -, m1v, m1b⟩ := round_exact true 1 0 (by decide) (by decide) (by decide) (by decide)
  have e1 : signOf true * ((1 : Nat) : Rat) * pow2 0 = -1 := by norm_num [signOf, pow2]
  rw [e1] at m1f m1v m1b
  exact ⟨m1f, m1v, m1b⟩

/-- The bits of `π` are below `2 ^ 64`. -/
theorem pi_bits : Functions.pi < 2 ^ 64 := by
  unfold Functions.pi
  exact (Absolute.lit_value 3.141592653589793 7074237752028440 1 (by norm_num [pow2]) (by norm_num [pow2]) (by decide)
    (by decide) (by norm_num [pow2]) (by norm_num [pow2])).2.1

/-- `clamp` of finite bits of `S` to `[-1, 1]` is finite and below `2 ^ 64`, and its value is `S` clamped. -/
theorem clamp_facts (s : Nat) (hs : s < 2 ^ 64) (fs : binary64.finite s = true) :
    binary64.finite (Functions.clamp s (Functions.lit (-1)) Functions.one) = true ∧
      Functions.clamp s (Functions.lit (-1)) Functions.one < 2 ^ 64 ∧
      binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one) =
        if 1 < (if binary64.value s < -1 then -1 else binary64.value s) then 1
        else (if binary64.value s < -1 then -1 else binary64.value s) := by
  obtain ⟨m1f, m1v, m1b⟩ := minus_one_facts
  obtain ⟨onef, -, onev, oneb⟩ := Floor.one_facts
  have Bc : Functions.clamp s (Functions.lit (-1)) Functions.one = s ∨
      Functions.clamp s (Functions.lit (-1)) Functions.one = Functions.lit (-1) ∨
      Functions.clamp s (Functions.lit (-1)) Functions.one = Functions.one := by
    unfold Functions.clamp Functions.minimum Functions.maximum
    split_ifs
    · exact Or.inr (Or.inr rfl)
    · exact Or.inr (Or.inl rfl)
    · exact Or.inr (Or.inr rfl)
    · exact Or.inl rfl
  refine ⟨MinMax.minimum_finite _ _ (MinMax.maximum_finite _ _ fs m1f) onef, ?_, ?_⟩
  · rcases Bc with h | h | h
    · rw [h]
      exact hs
    · rw [h]
      exact m1b
    · rw [h]
      exact oneb
  · unfold Functions.clamp
    rw [MinMax.minimum_value _ _ (MinMax.maximum_finite _ _ fs m1f) onef, MinMax.maximum_value _ _ fs m1f, onev, m1v]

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
  obtain ⟨m1f', m1v', -⟩ := minus_one_facts
  obtain ⟨onef, -, onev, -⟩ := Floor.one_facts
  obtain ⟨hpf, hpb, hpe⟩ := halfPi_facts
  obtain ⟨Bf, Bb, Bv⟩ := clamp_facts s hs fs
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

/-- The arc cosine of `b` in `(-1, 1]` is twice the arc tangent of `√((1 - b) / (1 + b))`. -/
theorem half_angle (b : ℝ) (lo : -1 < b) (hi : b ≤ 1) :
    Real.arccos b = 2 * Real.arctan (Real.sqrt ((1 - b) / (1 + b))) := by
  have t0 := Real.arccos_nonneg b
  have t1 : Real.arccos b < Real.pi := Real.arccos_lt_pi.mpr lo
  have pp := Real.pi_pos
  have cb : Real.cos (Real.arccos b) = b := Real.cos_arccos lo.le hi
  have hc := Real.cos_half (x := Real.arccos b) (by linarith) t1.le
  have hs := Real.sin_half_eq_sqrt (x := Real.arccos b) t0 (by linarith)
  rw [cb] at hc hs
  have cne : (1 + b) ≠ 0 := ne_of_gt (by linarith)
  have tn : Real.tan (Real.arccos b / 2) = Real.sqrt ((1 - b) / (1 + b)) := by
    rw [Real.tan_eq_sin_div_cos, hs, hc, ← Real.sqrt_div (by linarith : (0 : ℝ) ≤ (1 - b) / 2)]
    congr 1
    field_simp
  rw [← tn, Real.arctan_tan (by linarith) (by linarith)]
  ring

/-- The root of `q` lies within the root of `|q - X|` of the root of `X`. -/
theorem sqrt_holder (q X : ℝ) (X0 : 0 ≤ X) : |Real.sqrt q - Real.sqrt X| ≤ Real.sqrt |q - X| := by
  apply Real.abs_le_sqrt
  have c0 := Real.sqrt_nonneg X
  have cc := Real.mul_self_sqrt X0
  rcases le_or_gt 0 q with q0 | q0
  · have a0 := Real.sqrt_nonneg q
    have aa := Real.mul_self_sqrt q0
    have ac : |Real.sqrt q - Real.sqrt X| ≤ Real.sqrt q + Real.sqrt X := by
      rw [abs_le]
      constructor <;> linarith
    have e : q - X = (Real.sqrt q - Real.sqrt X) * (Real.sqrt q + Real.sqrt X) := by
      calc q - X = Real.sqrt q * Real.sqrt q - Real.sqrt X * Real.sqrt X := by rw [aa, cc]
        _ = (Real.sqrt q - Real.sqrt X) * (Real.sqrt q + Real.sqrt X) := by ring
    rw [e, abs_mul, abs_of_nonneg (add_nonneg a0 c0), ← sq_abs]
    rw [sq]
    exact mul_le_mul_of_nonneg_left ac (abs_nonneg _)
  · rw [Real.sqrt_eq_zero'.mpr q0.le, zero_sub, neg_sq, sq, cc, abs_of_neg (by linarith)]
    linarith

/-- A value `q` within `δ * X + η` of `X` has its root within `δ * √X + √(2 * η)` of `√X`. -/
theorem sqrt_near (q X δ η : ℝ) (X0 : 0 ≤ X) (δ0 : 0 ≤ δ) (δ1 : δ ≤ 1 / 2) (η0 : 0 ≤ η) (h : |q - X| ≤ δ * X + η) :
    |Real.sqrt q - Real.sqrt X| ≤ δ * Real.sqrt X + Real.sqrt (2 * η) := by
  have sX := Real.sqrt_nonneg X
  have δX : δ * X ≤ X / 2 := by nlinarith
  have s2 : Real.sqrt η ≤ Real.sqrt (2 * η) := Real.sqrt_le_sqrt (by linarith)
  have dsX : 0 ≤ δ * Real.sqrt X := mul_nonneg δ0 sX
  rcases le_or_gt X η with hX | hX
  · have t : |q - X| ≤ 2 * η := by linarith
    have := le_trans (sqrt_holder q X X0) (Real.sqrt_le_sqrt t)
    linarith
  · have Xp : 0 < X := lt_of_le_of_lt η0 hX
    rcases le_or_gt q 0 with q0 | q0
    · rw [Real.sqrt_eq_zero'.mpr q0, zero_sub, abs_neg, abs_of_nonneg sX]
      have : X ≤ 2 * η := by
        rw [abs_le] at h
        linarith
      have := Real.sqrt_le_sqrt this
      linarith
    · have st := Real.sqrt_nonneg q
      have sXp : 0 < Real.sqrt X := Real.sqrt_pos.mpr Xp
      have sp : 0 < Real.sqrt q + Real.sqrt X := by linarith
      have e : Real.sqrt q - Real.sqrt X = (q - X) / (Real.sqrt q + Real.sqrt X) := by
        rw [eq_div_iff (ne_of_gt sp), show (Real.sqrt q - Real.sqrt X) * (Real.sqrt q + Real.sqrt X) =
          Real.sqrt q * Real.sqrt q - Real.sqrt X * Real.sqrt X by ring, Real.mul_self_sqrt q0.le,
          Real.mul_self_sqrt X0]
      rw [e, abs_div, abs_of_pos sp, div_le_iff₀ sp]
      have ηX : Real.sqrt η ≤ Real.sqrt X := Real.sqrt_le_sqrt hX.le
      have p1 : Real.sqrt η * Real.sqrt η ≤ Real.sqrt (2 * η) * Real.sqrt X :=
        mul_le_mul s2 ηX (Real.sqrt_nonneg _) (Real.sqrt_nonneg _)
      rw [Real.mul_self_sqrt η0] at p1
      have p2 : (δ * Real.sqrt X + Real.sqrt (2 * η)) * Real.sqrt X ≤
          (δ * Real.sqrt X + Real.sqrt (2 * η)) * (Real.sqrt q + Real.sqrt X) :=
        mul_le_mul_of_nonneg_left (by linarith) (add_nonneg dsX (Real.sqrt_nonneg _))
      have p3 : (δ * Real.sqrt X + Real.sqrt (2 * η)) * Real.sqrt X = δ * X + Real.sqrt (2 * η) * Real.sqrt X := by
        rw [add_mul, mul_assoc, Real.mul_self_sqrt X0]
      linarith

/-- `arith_acos`'s quotient on rounded values. For `b` in `(-1, 1]` with `1 + b` at least `2 ^ -53`, `m` and `p`
lie near `1 - b` and `1 + b`, and `q` lies near `m / p`. Then `q` lies within `5 * 2 ^ -53` of `(1 - b) / (1 + b)`,
relative, and `2 ^ -130` absolute. -/
theorem acos_real (b m p η : ℝ) (lo : 1 / 2 ^ 53 ≤ 1 + b) (hi : b ≤ 1) (η1 : η ≤ 1 / 2 ^ 250)
    (hm : |m - (1 - b)| ≤ |1 - b| * (1 / 2 ^ 53) + η) (hp : |p - (1 + b)| ≤ |1 + b| * (1 / 2 ^ 53) + η) :
    0 < p ∧ |m / p| ≤ 2 ^ 56 ∧ ∀ q : ℝ, |q - m / p| ≤ |m / p| * (1 / 2 ^ 53) + η →
      |q - (1 - b) / (1 + b)| ≤ 5 / 2 ^ 53 * ((1 - b) / (1 + b)) + 1 / 2 ^ 130 := by
  have a0 : 0 ≤ 1 - b := by linarith
  have c0 : 0 < 1 + b := lt_of_lt_of_le (by positivity) lo
  rw [abs_of_nonneg a0] at hm
  rw [abs_of_pos c0] at hp
  have small : (1 : ℝ) / 2 ^ 250 ≤ 1 / 2 ^ 53 * (1 / 2 ^ 60) := by norm_num
  have ηc : η ≤ (1 + b) * (1 / 2 ^ 60) := by nlinarith
  have pk : (1 + b) * (1 - 2 / 2 ^ 53) ≤ p := by
    rw [abs_le] at hp
    linarith
  have ppos : 0 < p := by linarith
  have X0 : 0 ≤ (1 - b) / (1 + b) := div_nonneg a0 c0.le
  have Xle : (1 - b) / (1 + b) ≤ 2 ^ 54 := by
    rw [div_le_iff₀ c0]
    linarith
  have near : |m / p - (1 - b) / (1 + b)| ≤ 3 / 2 ^ 53 * ((1 - b) / (1 + b)) + 1 / 2 ^ 140 := by
    have e : m / p - (1 - b) / (1 + b) =
        ((m - (1 - b)) * (1 + b) - (p - (1 + b)) * (1 - b)) / (p * (1 + b)) := by
      rw [div_sub_div _ _ (ne_of_gt ppos) (ne_of_gt c0)]
      congr 1
      ring
    rw [e, abs_div, abs_of_pos (mul_pos ppos c0), div_le_iff₀ (mul_pos ppos c0)]
    have n1 : |(m - (1 - b)) * (1 + b) - (p - (1 + b)) * (1 - b)| ≤
        ((1 - b) * (1 / 2 ^ 53) + η) * (1 + b) + ((1 + b) * (1 / 2 ^ 53) + η) * (1 - b) := by
      refine le_trans (abs_sub _ _) ?_
      rw [abs_mul, abs_mul, abs_of_pos c0, abs_of_nonneg a0]
      exact add_le_add (mul_le_mul_of_nonneg_right hm c0.le) (mul_le_mul_of_nonneg_right hp a0)
    have r : (1 - b) / (1 + b) * (p * (1 + b)) = (1 - b) * p := by
      calc (1 - b) / (1 + b) * (p * (1 + b)) = (1 - b) * p * ((1 + b) / (1 + b)) := by ring
        _ = (1 - b) * p := by rw [div_self (ne_of_gt c0), mul_one]
    rw [add_mul, mul_assoc (3 / 2 ^ 53), r]
    have h1 : (1 - b) * ((1 + b) * (1 - 2 / 2 ^ 53)) ≤ (1 - b) * p := mul_le_mul_of_nonneg_left pk a0
    have h2 : (1 + b) * ((1 + b) * (1 - 2 / 2 ^ 53)) ≤ (1 + b) * p := mul_le_mul_of_nonneg_left pk c0.le
    have h3 : 1 / 2 ^ 53 * (1 / 2 ^ 53) ≤ (1 + b) * (1 + b) := mul_le_mul lo lo (by positivity) c0.le
    have hac : 0 ≤ (1 - b) * (1 + b) := mul_nonneg a0 c0.le
    nlinarith
  have mpb : |m / p| ≤ (1 + 3 / 2 ^ 53) * ((1 - b) / (1 + b)) + 1 / 2 ^ 140 := by
    have := abs_sub_abs_le_abs_sub (m / p) ((1 - b) / (1 + b))
    rw [abs_of_nonneg X0] at this
    linarith
  refine ⟨ppos, by linarith, ?_⟩
  intro q hq
  have := abs_sub_le q (m / p) ((1 - b) / (1 + b))
  have := mul_le_mul_of_nonneg_right mpb (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
  nlinarith

/-- `arith_root` of finite bits is finite and below `2 ^ 64`, within `2 ^ -50` of the real root, times the root. At
or below 0 it gives 0, and the real root is 0. -/
theorem root_near (q : Nat) (hq : q < 2 ^ 64) (fq : binary64.finite q = true) :
    binary64.finite (Functions.root q) = true ∧ Functions.root q < 2 ^ 64 ∧
      |(binary64.value (Functions.root q) : ℝ) - Real.sqrt (binary64.value q)| ≤
        1 / 2 ^ 50 * Real.sqrt (binary64.value q) := by
  rcases le_or_gt (binary64.value q) 0 with h | h
  · obtain ⟨zf, zv, zb⟩ := Round.zero_facts false
    have zbits : Functions.zero = binary64.zero false := rfl
    have r0 : Functions.root q = Functions.zero := by
      unfold Functions.root
      rw [le_test _ _ fq (by rw [zbits]; exact zf), zbits, zv]
      simp [h]
    have hR : (binary64.value q : ℝ) ≤ 0 := by exact_mod_cast h
    rw [r0, zbits, zv, Real.sqrt_eq_zero'.mpr hR]
    exact ⟨zf, zb, by simp⟩
  · obtain ⟨f, b, e⟩ := RootBound.root_bound q hq fq h
    rw [show (2 : ℝ) ^ (-50 : ℤ) = 1 / 2 ^ 50 by norm_num] at e
    exact ⟨f, b, e⟩

/-- `arith_acos` of finite bits of `C` is finite and below `2 ^ 64`. It lies within `2 ^ -38` of `arccos C`. -/
theorem acos_bound (s : Nat) (hs : s < 2 ^ 64) (fs : binary64.finite s = true) :
    binary64.finite (Functions.acos s) = true ∧ Functions.acos s < 2 ^ 64 ∧
      |(binary64.value (Functions.acos s) : ℝ) - Real.arccos (binary64.value s : ℝ)| ≤ 1 / 2 ^ 38 := by
  have tiny := ExpBound.tiny_le
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have k := ExpBound.k_le
  have η250 : (2 : ℝ) ^ (-1075 : ℤ) ≤ 1 / 2 ^ 250 := by
    rw [show (1 : ℝ) / 2 ^ 250 = 2 ^ (-250 : ℤ) by norm_num]
    exact zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  obtain ⟨m1f, m1v, -⟩ := minus_one_facts
  obtain ⟨onef, -, onev, -⟩ := Floor.one_facts
  obtain ⟨-, -, pif, piN, -, -, -, twof, twoR⟩ := AtanBound.atan_consts
  obtain ⟨Bf, Bb, Bv⟩ := clamp_facts s hs fs
  have oneR : (binary64.value Functions.one : ℝ) = 1 := by rw [onev]; norm_num
  unfold Functions.acos
  dsimp only
  rw [show Functions.minimum (Functions.maximum s (Functions.lit (-1))) Functions.one =
    Functions.clamp s (Functions.lit (-1)) Functions.one from rfl, le_test _ _ Bf m1f, m1v]
  rcases le_or_gt (binary64.value s) (-1) with h2 | h2
  · have b2 : binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one) = -1 := by
      rw [Bv]
      split_ifs <;> linarith
    rw [b2]
    simp only [le_refl, decide_true, ↓reduceIte]
    refine ⟨pif, pi_bits, ?_⟩
    rw [Real.arccos_of_le_neg_one (by exact_mod_cast h2)]
    have : (2 : ℝ) / 2 ^ 53 ≤ 1 / 2 ^ 38 := by norm_num
    linarith
  have bgt : -1 < binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one) := by
    rw [Bv]
    split_ifs <;> linarith
  have hiQ : binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one) ≤ 1 := by
    rw [Bv]
    split_ifs <;> linarith
  simp only [show ¬ (binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one) ≤ -1) from not_le.mpr bgt,
    decide_false, Bool.false_eq_true, ↓reduceIte]
  have hacos : Real.arccos (binary64.value s : ℝ) =
      Real.arccos (binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one) : ℝ) := by
    rcases le_or_gt 1 (binary64.value s) with h1 | h1
    · have b1 : binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one) = 1 := by
        rw [Bv]
        split_ifs <;> linarith
      rw [b1, Real.arccos_of_one_le (by exact_mod_cast h1)]
      push_cast
      rw [Real.arccos_one]
    · have b3 : binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one) = binary64.value s := by
        rw [Bv]
        split_ifs <;> linarith
      rw [b3]
  have lo : 1 / 2 ^ 53 ≤ 1 + (binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one) : ℝ) := by
    rcases lt_or_ge (binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one)) 1 with h | h
    · have hR : (binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one) : ℝ) < 1 := by
        exact_mod_cast h
      have gR : -1 < (binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one) : ℝ) := by
        exact_mod_cast bgt
      have := below_one _ (by rw [abs_lt]; exact ⟨gR, hR⟩)
      rw [abs_le] at this
      linarith
    · have : (1 : ℝ) ≤ binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one) := by exact_mod_cast h
      have : (1 : ℝ) / 2 ^ 53 ≤ 2 := by norm_num
      linarith
  have hi : (binary64.value (Functions.clamp s (Functions.lit (-1)) Functions.one) : ℝ) ≤ 1 := by exact_mod_cast hiQ
  rw [hacos, half_angle _ (by linarith) hi]
  generalize Functions.clamp s (Functions.lit (-1)) Functions.one = B at Bf Bb lo hi ⊢
  obtain ⟨mf, mb, me⟩ := Absolute.sub_abs _ _ onef Bf Bb
    (by
      rw [oneR]
      exact le_trans (show |1 - (binary64.value B : ℝ)| ≤ 1024 by rw [abs_le]; constructor <;> linarith) k)
  rw [u, oneR] at me
  obtain ⟨pf, -, pe⟩ := Absolute.add_abs _ _ onef Bf
    (by
      rw [oneR]
      exact le_trans (show |1 + (binary64.value B : ℝ)| ≤ 1024 by rw [abs_le]; constructor <;> linarith) k)
  rw [u, oneR] at pe
  obtain ⟨ppos, mpb, rest⟩ := acos_real _ _ _ _ lo hi η250 me pe
  generalize Functions.sub Functions.one B = M at mf mb ppos mpb rest ⊢
  generalize Functions.add Functions.one B = P at pf ppos mpb rest ⊢
  have pz : binary64.value P ≠ 0 := by
    intro h
    have : (binary64.value P : ℝ) = 0 := by rw [h]; simp
    linarith
  have g56 : (2 : ℝ) ^ 56 ≤ 2 ^ (1023 : ℤ) := by
    calc (2 : ℝ) ^ 56 = 2 ^ (56 : ℤ) := by norm_num
      _ ≤ 2 ^ (1023 : ℤ) := zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  obtain ⟨qf, qb, qe⟩ := Absolute.div_abs _ _ mf pf pz (le_trans mpb g56)
  rw [u] at qe
  have hq := rest _ qe
  generalize Functions.div M P = Q at qf qb hq ⊢
  obtain ⟨wf, wb, we⟩ := root_near Q qb qf
  generalize Functions.root Q = W at wf wb we ⊢
  have X0 : 0 ≤ (1 - (binary64.value B : ℝ)) / (1 + (binary64.value B : ℝ)) :=
    div_nonneg (by linarith) (by linarith)
  generalize (1 - (binary64.value B : ℝ)) / (1 + (binary64.value B : ℝ)) = X at X0 hq ⊢
  have sn := sqrt_near _ _ (5 / 2 ^ 53) (1 / 2 ^ 130) X0 (by positivity) (by norm_num) (by positivity) hq
  have s130 : Real.sqrt (2 * (1 / 2 ^ 130)) ≤ 1 / 2 ^ 64 := by
    rw [show (1 : ℝ) / 2 ^ 64 = Real.sqrt ((1 / 2 ^ 64) ^ 2) by rw [Real.sqrt_sq (by positivity)]]
    exact Real.sqrt_le_sqrt (by norm_num)
  have sX := Real.sqrt_nonneg X
  have sq : Real.sqrt (binary64.value Q) ≤ (1 + 5 / 2 ^ 53) * Real.sqrt X + 1 / 2 ^ 64 := by
    rw [abs_le] at sn
    linarith
  have wX : |(binary64.value W : ℝ) - Real.sqrt X| ≤ 1 / 2 ^ 49 * |Real.sqrt X| + 1 / 2 ^ 63 := by
    rw [abs_of_nonneg sX]
    have := abs_sub_le (binary64.value W : ℝ) (Real.sqrt (binary64.value Q)) (Real.sqrt X)
    have := mul_le_mul_of_nonneg_left sq (show (0 : ℝ) ≤ 1 / 2 ^ 50 by positivity)
    linarith
  have rel := arctan_rel _ _ (1 / 2 ^ 49) (1 / 2 ^ 63) (by positivity) (by norm_num) (by positivity) (by norm_num)
    wX
  obtain ⟨af, -, ae⟩ := AtanBound.atan_bound _ wb wf
  generalize Functions.atan W = A at af ae ⊢
  have arcb : |Real.arctan (Real.sqrt X)| ≤ 2 := by
    have := Real.arctan_lt_pi_div_two (Real.sqrt X)
    have := Real.neg_pi_div_two_lt_arctan (Real.sqrt X)
    have := Real.pi_lt_d2
    rw [abs_le]
    constructor <;> linarith
  have aA := abs_sub_le (binary64.value A : ℝ) (Real.arctan (binary64.value W)) (Real.arctan (Real.sqrt X))
  have Ab : |2 * (binary64.value A : ℝ)| ≤ 6 := by
    rw [abs_mul, abs_of_pos (by norm_num : (0 : ℝ) < 2)]
    have := abs_sub_abs_le_abs_sub (binary64.value A : ℝ) (Real.arctan (Real.sqrt X))
    have : (1 : ℝ) / 2 ^ 40 + 2 * (1 / 2 ^ 49) + 1 / 2 ^ 63 ≤ 1 := by norm_num
    linarith
  obtain ⟨rf, rb, re⟩ := Absolute.mul_abs _ _ twof af
    (by
      rw [twoR]
      exact le_trans Ab (le_trans (by norm_num) k))
  rw [u, twoR] at re
  refine ⟨rf, rb, ?_⟩
  have e2 : |2 * (binary64.value A : ℝ) - 2 * Real.arctan (Real.sqrt X)| =
      2 * |(binary64.value A : ℝ) - Real.arctan (Real.sqrt X)| := by
    rw [← mul_sub, abs_mul, abs_of_pos (by norm_num : (0 : ℝ) < 2)]
  have := abs_sub_le (binary64.value (Functions.mul Functions.two A) : ℝ) (2 * (binary64.value A : ℝ))
    (2 * Real.arctan (Real.sqrt X))
  have := mul_le_mul_of_nonneg_right Ab (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
  have : (6 : ℝ) / 2 ^ 53 + 1 / 2 ^ 60 + 2 * (1 / 2 ^ 40 + 2 * (1 / 2 ^ 49) + 1 / 2 ^ 63) ≤ 1 / 2 ^ 38 := by
    norm_num
  linarith

/-- `lt` of finite bits is the order of their values. -/
theorem lt_test (x y : Nat) (fx : binary64.finite x = true) (fy : binary64.finite y = true) :
    Functions.lt x y = decide (binary64.value x < binary64.value y) := by
  unfold Functions.lt
  exact Floor.lt_finite _ _ fx fy

/-- `gt` of finite bits is the order of their values. -/
theorem gt_test (x y : Nat) (fx : binary64.finite x = true) (fy : binary64.finite y = true) :
    Functions.gt x y = decide (binary64.value y < binary64.value x) := by
  unfold Functions.gt Format.gt
  exact Floor.lt_finite _ _ fy fx

/-- For `A` above 0, the arc sine of `D / √(A ^ 2 + D ^ 2)` is the arc tangent of `D / A`. -/
theorem arcsin_ratio (A D : ℝ) (hA : 0 < A) :
    Real.arcsin (D / Real.sqrt (A ^ 2 + D ^ 2)) = Real.arctan (D / A) := by
  have r0 : 0 < Real.sqrt (A ^ 2 + D ^ 2) := Real.sqrt_pos.mpr (by positivity)
  have r2 : Real.sqrt (A ^ 2 + D ^ 2) ^ 2 = A ^ 2 + D ^ 2 := Real.sq_sqrt (by positivity)
  generalize Real.sqrt (A ^ 2 + D ^ 2) = r at r0 r2 ⊢
  have hD := abs_lt_of_sq_lt_sq (show D ^ 2 < r ^ 2 by rw [r2]; nlinarith) r0.le
  have An : A ≠ 0 := ne_of_gt hA
  have rn : r ≠ 0 := ne_of_gt r0
  rw [abs_lt] at hD
  have y1 : D / r ∈ Set.Ioo (-1 : ℝ) 1 :=
    ⟨by rw [lt_div_iff₀ r0]; linarith, by rw [div_lt_iff₀ r0]; linarith⟩
  rw [Real.arcsin_eq_arctan y1]
  congr 1
  have e : 1 - (D / r) ^ 2 = (A / r) ^ 2 := by
    rw [div_pow, div_pow, eq_div_iff (pow_ne_zero 2 rn), sub_mul, div_mul_cancel₀ _ (pow_ne_zero 2 rn)]
    linarith
  rw [e, Real.sqrt_sq (div_nonneg hA.le r0.le)]
  field_simp

/-- For `A` above 0, the argument of `A + D i` is the arc tangent of `D / A`. -/
theorem arg_right (A D : ℝ) (hA : 0 < A) : Complex.arg ⟨A, D⟩ = Real.arctan (D / A) := by
  rw [Complex.arg_of_re_nonneg (x := ⟨A, D⟩) hA.le, Complex.norm_eq_sqrt_sq_add_sq]
  exact arcsin_ratio A D hA

/-- For `A` below 0 and `D` at least 0, the argument of `A + D i` is the arc tangent of `D / A`, plus `π`. -/
theorem arg_left_up (A D : ℝ) (hA : A < 0) (hD : 0 ≤ D) :
    Complex.arg ⟨A, D⟩ = Real.arctan (D / A) + Real.pi := by
  rw [Complex.arg_of_re_neg_of_im_nonneg (x := ⟨A, D⟩) hA hD, Complex.norm_eq_sqrt_sq_add_sq, Complex.neg_im]
  have := arcsin_ratio (-A) (-D) (by linarith)
  rw [neg_sq, neg_sq, neg_div_neg_eq] at this
  show Real.arcsin (-D / Real.sqrt (A ^ 2 + D ^ 2)) + Real.pi = _
  rw [this]

/-- For `A` and `D` below 0, the argument of `A + D i` is the arc tangent of `D / A`, less `π`. -/
theorem arg_left_down (A D : ℝ) (hA : A < 0) (hD : D < 0) :
    Complex.arg ⟨A, D⟩ = Real.arctan (D / A) - Real.pi := by
  rw [Complex.arg_of_re_neg_of_im_neg (x := ⟨A, D⟩) hA hD, Complex.norm_eq_sqrt_sq_add_sq, Complex.neg_im]
  have := arcsin_ratio (-A) (-D) (by linarith)
  rw [neg_sq, neg_sq, neg_div_neg_eq] at this
  show Real.arcsin (-D / Real.sqrt (A ^ 2 + D ^ 2)) - Real.pi = _
  rw [this]

/-- The arc tangent of the rounded quotient of finite bits lies within `2 ^ -40 + 3 * 2 ^ -53` of the arc tangent of
the quotient. -/
theorem atan_quotient (d a : Nat) (fd : binary64.finite d = true) (fa : binary64.finite a = true)
    (hz : binary64.value a ≠ 0)
    (hq : |(binary64.value d : ℝ) / (binary64.value a : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ)) :
    binary64.finite (Functions.atan (Functions.div d a)) = true ∧ Functions.atan (Functions.div d a) < 2 ^ 64 ∧
      |(binary64.value (Functions.atan (Functions.div d a)) : ℝ) -
        Real.arctan ((binary64.value d : ℝ) / (binary64.value a : ℝ))| ≤ 1 / 2 ^ 40 + 3 / 2 ^ 53 := by
  have tiny := ExpBound.tiny_le
  obtain ⟨qf, qb, qe⟩ := Absolute.div_abs _ _ fd fa hz hq
  rw [show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num] at qe
  obtain ⟨af, ab, ae⟩ := AtanBound.atan_bound _ qb qf
  have rel := arctan_rel ((binary64.value d : ℝ) / (binary64.value a : ℝ)) (binary64.value (Functions.div d a))
    (1 / 2 ^ 53) _ (by positivity) (by norm_num) (by positivity) (le_trans tiny (by norm_num)) (by linarith)
  refine ⟨af, ab, ?_⟩
  have := abs_sub_le (binary64.value (Functions.atan (Functions.div d a)) : ℝ)
    (Real.arctan (binary64.value (Functions.div d a))) (Real.arctan ((binary64.value d : ℝ) / (binary64.value a : ℝ)))
  linarith

/-- `arith_atan2` of finite bits of `D` and `A`, with `|D / A|` at most `2 ^ 1023`, is finite and below `2 ^ 64`. It
lies within `2 ^ -39` of the argument of `A + D i`. -/
theorem atan2_bound (d a : Nat) (fd : binary64.finite d = true) (fa : binary64.finite a = true)
    (hq : |(binary64.value d : ℝ) / (binary64.value a : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ)) :
    binary64.finite (Functions.atan2 d a) = true ∧ Functions.atan2 d a < 2 ^ 64 ∧
      |(binary64.value (Functions.atan2 d a) : ℝ) -
        Complex.arg ⟨(binary64.value a : ℝ), (binary64.value d : ℝ)⟩| ≤ 1 / 2 ^ 39 := by
  have tiny := ExpBound.tiny_le
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have k := ExpBound.k_le
  obtain ⟨zf, zv, zb⟩ := Round.zero_facts false
  have zf' : binary64.finite Functions.zero = true := zf
  have zv' : binary64.value Functions.zero = 0 := zv
  have zb' : Functions.zero < 2 ^ 64 := zb
  obtain ⟨-, -, pif, piN, -, -, -, -, -⟩ := AtanBound.atan_consts
  obtain ⟨hpf, hpb, hpe⟩ := halfPi_facts
  have p3 := Real.pi_gt_three
  have p4 := Real.pi_lt_d2
  have small : (1 : ℝ) / 2 ^ 40 + 3 / 2 ^ 53 ≤ 1 / 100 := by norm_num
  unfold Functions.atan2
  simp only [gt_test _ _ fa zf', lt_test _ _ fa zf', ge_test _ _ fd zf', gt_test _ _ fd zf', lt_test _ _ fd zf', zv']
  rcases lt_trichotomy (binary64.value a) 0 with hA | hA | hA
  · have AR : (binary64.value a : ℝ) < 0 := by exact_mod_cast hA
    simp only [decide_eq_false (not_lt.mpr hA.le), decide_eq_true hA, Bool.false_eq_true, ↓reduceIte]
    obtain ⟨af, -, ae⟩ := atan_quotient d a fd fa (ne_of_lt hA) hq
    generalize Functions.atan (Functions.div d a) = T at af ae ⊢
    have arcb := Real.arctan_lt_pi_div_two ((binary64.value d : ℝ) / (binary64.value a : ℝ))
    have arcb' := Real.neg_pi_div_two_lt_arctan ((binary64.value d : ℝ) / (binary64.value a : ℝ))
    have Tb : |(binary64.value T : ℝ)| ≤ 2 := by
      rw [abs_le] at ae ⊢
      constructor <;> linarith
    rcases le_or_gt 0 (binary64.value d) with hD | hD
    · have DR : (0 : ℝ) ≤ binary64.value d := by exact_mod_cast hD
      simp only [decide_eq_true hD, ↓reduceIte]
      have Pb : |(binary64.value Functions.pi : ℝ)| ≤ 4 := by
        rw [abs_le] at piN ⊢
        constructor <;> linarith
      have sb : |(binary64.value T : ℝ) + (binary64.value Functions.pi : ℝ)| ≤ 6 :=
        le_trans (abs_add_le _ _) (by linarith)
      obtain ⟨rf, rb, re⟩ := Absolute.add_abs _ _ af pif (le_trans sb (le_trans (by norm_num) k))
      rw [u] at re
      refine ⟨rf, rb, ?_⟩
      rw [arg_left_up _ _ AR DR]
      have e2 : |(binary64.value T : ℝ) + (binary64.value Functions.pi : ℝ) -
          (Real.arctan ((binary64.value d : ℝ) / (binary64.value a : ℝ)) + Real.pi)| ≤
          |(binary64.value T : ℝ) - Real.arctan ((binary64.value d : ℝ) / (binary64.value a : ℝ))| +
            |(binary64.value Functions.pi : ℝ) - Real.pi| := by
        rw [show (binary64.value T : ℝ) + (binary64.value Functions.pi : ℝ) -
          (Real.arctan ((binary64.value d : ℝ) / (binary64.value a : ℝ)) + Real.pi) =
          ((binary64.value T : ℝ) - Real.arctan ((binary64.value d : ℝ) / (binary64.value a : ℝ))) +
            ((binary64.value Functions.pi : ℝ) - Real.pi) by ring]
        exact abs_add_le _ _
      have := abs_sub_le (binary64.value (Functions.add T Functions.pi) : ℝ)
        ((binary64.value T : ℝ) + (binary64.value Functions.pi : ℝ))
        (Real.arctan ((binary64.value d : ℝ) / (binary64.value a : ℝ)) + Real.pi)
      have := mul_le_mul_of_nonneg_right sb (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
      have : (1 : ℝ) / 2 ^ 40 + 3 / 2 ^ 53 + 2 / 2 ^ 53 + 6 / 2 ^ 53 + 1 / 2 ^ 60 ≤ 1 / 2 ^ 39 := by norm_num
      linarith
    · have DR : (binary64.value d : ℝ) < 0 := by exact_mod_cast hD
      simp only [decide_eq_false (not_le.mpr hD), Bool.false_eq_true, ↓reduceIte]
      obtain ⟨nf, nb, ne⟩ := TrigBound.neg_close _ pif pi_bits _ _ piN
      have Pb : |(binary64.value (Functions.neg Functions.pi) : ℝ)| ≤ 4 := by
        rw [abs_le] at ne ⊢
        constructor <;> linarith
      have sb : |(binary64.value T : ℝ) + (binary64.value (Functions.neg Functions.pi) : ℝ)| ≤ 6 :=
        le_trans (abs_add_le _ _) (by linarith)
      obtain ⟨rf, rb, re⟩ := Absolute.add_abs _ _ af nf (le_trans sb (le_trans (by norm_num) k))
      rw [u] at re
      refine ⟨rf, rb, ?_⟩
      rw [arg_left_down _ _ AR DR]
      have e2 : |(binary64.value T : ℝ) + (binary64.value (Functions.neg Functions.pi) : ℝ) -
          (Real.arctan ((binary64.value d : ℝ) / (binary64.value a : ℝ)) - Real.pi)| ≤
          |(binary64.value T : ℝ) - Real.arctan ((binary64.value d : ℝ) / (binary64.value a : ℝ))| +
            |(binary64.value (Functions.neg Functions.pi) : ℝ) - -Real.pi| := by
        rw [show (binary64.value T : ℝ) + (binary64.value (Functions.neg Functions.pi) : ℝ) -
          (Real.arctan ((binary64.value d : ℝ) / (binary64.value a : ℝ)) - Real.pi) =
          ((binary64.value T : ℝ) - Real.arctan ((binary64.value d : ℝ) / (binary64.value a : ℝ))) +
            ((binary64.value (Functions.neg Functions.pi) : ℝ) - -Real.pi) by ring]
        exact abs_add_le _ _
      have := abs_sub_le (binary64.value (Functions.add T (Functions.neg Functions.pi)) : ℝ)
        ((binary64.value T : ℝ) + (binary64.value (Functions.neg Functions.pi) : ℝ))
        (Real.arctan ((binary64.value d : ℝ) / (binary64.value a : ℝ)) - Real.pi)
      have := mul_le_mul_of_nonneg_right sb (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
      have : (1 : ℝ) / 2 ^ 40 + 3 / 2 ^ 53 + 2 / 2 ^ 53 + 6 / 2 ^ 53 + 1 / 2 ^ 60 ≤ 1 / 2 ^ 39 := by norm_num
      linarith
  · simp only [hA, lt_self_iff_false, decide_false, Bool.false_eq_true, ↓reduceIte, Rat.cast_zero]
    have q4 : (4 : ℝ) / 2 ^ 53 ≤ 1 / 2 ^ 39 := by norm_num
    rcases lt_trichotomy (binary64.value d) 0 with hD | hD | hD
    · have DR : (binary64.value d : ℝ) < 0 := by exact_mod_cast hD
      simp only [decide_eq_false (not_lt.mpr hD.le), decide_eq_true hD, Bool.false_eq_true, ↓reduceIte]
      obtain ⟨nf, nb, ne⟩ := TrigBound.neg_close _ hpf hpb _ _ hpe
      refine ⟨nf, nb, ?_⟩
      rw [Complex.arg_eq_neg_pi_div_two_iff.mpr ⟨rfl, DR⟩]
      linarith
    · simp only [hD, lt_self_iff_false, decide_false, Bool.false_eq_true, ↓reduceIte]
      refine ⟨zf', zb', ?_⟩
      rw [Rat.cast_zero, zv', show (⟨0, 0⟩ : ℂ) = 0 from Complex.ext (by simp) (by simp), Complex.arg_zero]
      norm_num
    · have DR : (0 : ℝ) < binary64.value d := by exact_mod_cast hD
      simp only [decide_eq_true hD, ↓reduceIte]
      refine ⟨hpf, hpb, ?_⟩
      rw [Complex.arg_eq_pi_div_two_iff.mpr ⟨rfl, DR⟩]
      linarith
  · have AR : (0 : ℝ) < binary64.value a := by exact_mod_cast hA
    simp only [decide_eq_true hA, ↓reduceIte]
    obtain ⟨af, ab, ae⟩ := atan_quotient d a fd fa (ne_of_gt hA) hq
    refine ⟨af, ab, ?_⟩
    rw [arg_right _ _ AR]
    have : (1 : ℝ) / 2 ^ 40 + 3 / 2 ^ 53 ≤ 1 / 2 ^ 39 := by norm_num
    linarith

end Arith.ArcBound
