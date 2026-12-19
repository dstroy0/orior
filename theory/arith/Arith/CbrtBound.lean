import Arith.HypotBound

/-!
# arith, the cube root against the real cube root

`arith_cbrt` takes a guess from the bits of the value, divided by 3, plus a constant. Five steps of Newton follow.
Each step takes `r` to `(2 * r + v / (r * r)) / 3`. The theorems here bound each step against the real cube root.

- `two_facts`, `three_facts`. The bits of 2 and 3.
- `exact_cube_step`. The exact step from `r` within `δ * c` of the cube root `c` lies from `c` to
  `c + 6 / 5 * δ ^ 2 * c`.
- `newton_cube_real`. The step with its five roundings lies within `(6 / 5 * δ ^ 2 + 8 * 2 ^ -53) * c` of `c`.
- `div_real`, `cube_ends`, `step_cube_bits`. The same step on the bits, for a cube root from `2 ^ -341` to `2 ^ 342`.
- `cubeEven`, `cubeEvenCarry`, `cubeOne`, `cubeTwo`. The cube of the guess against the value, as polynomials in the
  bits past the fields divided by 3. One for each case of the exponent field mod 3 and the carry into it.
- `cube_ratio_close`. A cube of `T * 2 ^ a` against `X * 2 ^ E`, from such a polynomial bound.
- `guess_cube`. The cube of the guess lies from `9 / 10` to `11 / 10` of a normal value above 0.
-/

namespace Arith.CbrtBound

open Arith Arith.Exact Arith.Bits Arith.Whole Arith.Real Arith.RootBound Arith.HypotBound

/-- The bits of 2: finite, of the value 2, below `2 ^ 64`. -/
theorem two_facts : binary64.finite Functions.two = true ∧ binary64.value Functions.two = 2 ∧
    Functions.two < 2 ^ 64 := by
  have h := Exact.round_exact false 1 1 (by decide) (by decide) (by decide) (by decide)
  have eq : signOf false * ((1 : Nat) : Rat) * pow2 1 = 2 := by
    rw [pow2_one]
    simp [signOf]
  rw [eq] at h
  exact ⟨h.1, h.2.2.1, h.2.2.2⟩

/-- The bits of 3: finite, of the value 3, below `2 ^ 64`. -/
theorem three_facts : binary64.finite Functions.three = true ∧ binary64.value Functions.three = 3 ∧
    Functions.three < 2 ^ 64 := by
  have h := Exact.round_exact false 3 0 (by decide) (by decide) (by decide) (by decide)
  have eq : signOf false * ((3 : Nat) : Rat) * pow2 0 = 3 := by
    rw [pow2_zero]
    simp [signOf]
  rw [eq] at h
  exact ⟨h.1, h.2.2.1, h.2.2.2⟩

/-- The exact step of Newton for the cube root. From `r` within `δ * c` of `c`, with `δ` at most `1 / 16`, it lies
from `c` to `c + 6 / 5 * (δ ^ 2 * c)`. -/
theorem exact_cube_step (c r δ : ℝ) (hc : 0 < c) (hr : |r - c| ≤ δ * c) (hδ : δ ≤ 1 / 16) :
    c ≤ (2 * r + c ^ 3 / (r * r)) / 3 ∧ (2 * r + c ^ 3 / (r * r)) / 3 ≤ c + 6 / 5 * (δ ^ 2 * c) := by
  obtain ⟨r1, r2⟩ := abs_le.mp hr
  have δc : δ * c ≤ 1 / 16 * c := mul_le_mul_of_nonneg_right hδ hc.le
  have rlow : 15 / 16 * c ≤ r := by linarith
  have rpos : 0 < r := by linarith
  have ident : (2 * r + c ^ 3 / (r * r)) / 3 - c = (r - c) ^ 2 * (2 * r + c) / (3 * (r * r)) := by
    field_simp
    ring
  have sq : (r - c) ^ 2 ≤ (δ * c) ^ 2 := by
    rw [← sq_abs]
    exact pow_le_pow_left₀ (abs_nonneg _) hr 2
  have p2 : 0 ≤ 2 * r + c := by linarith
  have k : c * (2 * r + c) ≤ 18 / 5 * (r * r) := by nlinarith
  have δ0 : 0 ≤ δ ^ 2 * c := by positivity
  constructor
  · have : 0 ≤ (r - c) ^ 2 * (2 * r + c) / (3 * (r * r)) := by positivity
    linarith
  · have q : (r - c) ^ 2 * (2 * r + c) / (3 * (r * r)) ≤ 6 / 5 * (δ ^ 2 * c) := by
      rw [div_le_iff₀ (by positivity)]
      calc (r - c) ^ 2 * (2 * r + c) ≤ (δ * c) ^ 2 * (2 * r + c) := mul_le_mul_of_nonneg_right sq p2
        _ = δ ^ 2 * c * (c * (2 * r + c)) := by ring
        _ ≤ δ ^ 2 * c * (18 / 5 * (r * r)) := mul_le_mul_of_nonneg_left k δ0
        _ = 6 / 5 * (δ ^ 2 * c) * (3 * (r * r)) := by ring
    linarith

/-- A step of Newton for the cube root, with five roundings. They come at the square, the quotient, the double, the sum
and the third. From `R` within `δ * c` of the cube root `c`, with `δ` at most `1 / 16`, the step lies within
`(6 / 5 * δ ^ 2 + 8 * 2 ^ -53) * c` of `c`. -/
theorem newton_cube_real (c R Q D M A N δ : ℝ) (hc : 0 < c) (hr : |R - c| ≤ δ * c) (hδ : δ ≤ 1 / 16)
    (hQ : |Q - R * R| ≤ |R * R| * 2 ^ (-53 : ℤ)) (hD : |D - c ^ 3 / Q| ≤ |c ^ 3 / Q| * 2 ^ (-53 : ℤ))
    (hM : |M - 2 * R| ≤ |2 * R| * 2 ^ (-53 : ℤ)) (hA : |A - (M + D)| ≤ |M + D| * 2 ^ (-53 : ℤ))
    (hN : |N - A / 3| ≤ |A / 3| * 2 ^ (-53 : ℤ)) :
    |N - c| ≤ (6 / 5 * δ ^ 2 + 8 * 2 ^ (-53 : ℤ)) * c := by
  obtain ⟨e1, e2⟩ := exact_cube_step c R δ hc hr hδ
  obtain ⟨r1, r2⟩ := abs_le.mp hr
  have δc : δ * c ≤ 1 / 16 * c := mul_le_mul_of_nonneg_right hδ hc.le
  have rlow : 15 / 16 * c ≤ R := by linarith
  have rpos : 0 < R := by linarith
  have R2 : 0 < R * R := by positivity
  have δ0 : 0 ≤ δ := by
    by_contra h
    have : δ * c < 0 := mul_neg_of_neg_of_pos (not_le.mp h) hc
    linarith [abs_nonneg (R - c)]
  have δδ : δ ^ 2 * c ≤ 1 / 256 * c := by
    have : δ ^ 2 ≤ 1 / 256 := by nlinarith
    exact mul_le_mul_of_nonneg_right this hc.le
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  rw [u] at hQ hD hM hA hN ⊢
  -- the square
  rw [abs_of_pos R2] at hQ
  obtain ⟨Q1, Q2⟩ := abs_le.mp hQ
  have Qpos : 0 < Q := by linarith
  -- the quotient, against `K = c ^ 3 / (R * R)`
  have c3 : 0 < c ^ 3 := by positivity
  have Ppos : 0 < c ^ 3 / Q := by positivity
  have PQ : c ^ 3 / Q * Q = c ^ 3 := div_mul_cancel₀ _ Qpos.ne'
  have KR : c ^ 3 / (R * R) * (R * R) = c ^ 3 := div_mul_cancel₀ _ R2.ne'
  generalize hP : c ^ 3 / Q = P at Ppos PQ hD
  generalize hK : c ^ 3 / (R * R) = K at KR e1 e2
  have f1 : K ≤ P * (1 + 1 / 2 ^ 53) := by
    have h1 : P * Q ≤ P * (R * R + R * R * (1 / 2 ^ 53)) := mul_le_mul_of_nonneg_left (by linarith) Ppos.le
    have h2 : K * (R * R) ≤ P * (1 + 1 / 2 ^ 53) * (R * R) := by linarith
    exact le_of_mul_le_mul_right h2 R2
  have f2 : P * (1 - 1 / 2 ^ 53) ≤ K := by
    have h1 : P * (R * R - R * R * (1 / 2 ^ 53)) ≤ P * Q := mul_le_mul_of_nonneg_left (by linarith) Ppos.le
    have h2 : P * (1 - 1 / 2 ^ 53) * (R * R) ≤ K * (R * R) := by linarith
    exact le_of_mul_le_mul_right h2 R2
  rw [abs_of_pos Ppos] at hD
  obtain ⟨D1, D2⟩ := abs_le.mp hD
  -- the double, the sum and the third
  rw [abs_of_pos (by linarith : (0 : ℝ) < 2 * R)] at hM
  obtain ⟨M1, M2⟩ := abs_le.mp hM
  have Kpos : 0 < K := by
    rw [← hK]
    positivity
  have Spos : 0 < M + D := by linarith
  rw [abs_of_pos Spos] at hA
  obtain ⟨A1, A2⟩ := abs_le.mp hA
  have Apos : 0 < A / 3 := by linarith
  rw [abs_of_pos Apos] at hN
  obtain ⟨N1, N2⟩ := abs_le.mp hN
  rw [abs_le]
  constructor <;> linarith

/-- The quotient of finite bits by bits of a value other than 0, of a size from `2 ^ -1022` to `2 ^ 1023`, in the
reals. -/
theorem div_real (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true)
    (hz : binary64.value y ≠ 0)
    (lo : (2 : ℝ) ^ (-1022 : ℤ) ≤ |(binary64.value x : ℝ) / (binary64.value y : ℝ)|)
    (hi : |(binary64.value x : ℝ) / (binary64.value y : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ)) :
    binary64.finite (Functions.div x y) = true ∧ Functions.div x y < 2 ^ 64 ∧
      |(binary64.value (Functions.div x y) : ℝ) - (binary64.value x : ℝ) / (binary64.value y : ℝ)| ≤
        |(binary64.value x : ℝ) / (binary64.value y : ℝ)| * (2 : ℝ) ^ (-53 : ℤ) := by
  have c : ((binary64.value x / binary64.value y : Rat) : ℝ) =
      (binary64.value x : ℝ) / (binary64.value y : ℝ) := by
    push_cast
    rfl
  obtain ⟨g1, g2⟩ := range_ok _ (by rw [c]; exact lo) (by rw [c]; exact hi)
  obtain ⟨m1, m2, mf, mb⟩ := Relative.div_rel x y hx hy hz g1 g2
  have h := rel_real _ _ m1 m2
  rw [c] at h
  unfold Functions.div
  exact ⟨mf, mb, h⟩

/-- The ends of the range of a cube root, against `2 ^ -1022` and `2 ^ 1023`. -/
theorem cube_ends : (2 : ℝ) ^ (-1022 : ℤ) ≤ 1 / 2 * ((2 : ℝ) ^ (-341 : ℤ) * 2 ^ (-341 : ℤ)) ∧
    2 * ((2 : ℝ) ^ (342 : ℤ) * 2 ^ (342 : ℤ)) ≤ (2 : ℝ) ^ (1023 : ℤ) ∧
    (2 : ℝ) ^ (-1022 : ℤ) ≤ 1 / 2 * (2 : ℝ) ^ (-341 : ℤ) ∧
    8 * (2 : ℝ) ^ (342 : ℤ) ≤ (2 : ℝ) ^ (1023 : ℤ) := by
  have h : (1 / 2 : ℝ) = 2 ^ (-1 : ℤ) := by norm_num
  have e8 : (8 : ℝ) = 2 ^ (3 : ℤ) := by norm_num
  have e2 : (2 : ℝ) = 2 ^ (1 : ℤ) := by norm_num
  refine ⟨?_, ?_, ?_, ?_⟩
  · rw [h, ← zpow_add₀ (by norm_num), ← zpow_add₀ (by norm_num)]
    exact zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  · rw [← zpow_add₀ (by norm_num)]
    nth_rewrite 1 [e2]
    rw [← zpow_add₀ (by norm_num)]
    exact zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  · rw [h, ← zpow_add₀ (by norm_num)]
    exact zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  · rw [e8, ← zpow_add₀ (by norm_num)]
    exact zpow_le_zpow_right₀ (by norm_num) (by norm_num)

/-- `cbrtStep` at finite bits `v` of a value `c ^ 3`, from finite bits `r` within `δ * c` of `c`. The cube root `c`
lies from `2 ^ -341` to `2 ^ 342`, and `δ` is at most `1 / 16`. The step gives finite bits below `2 ^ 64`, within
`(6 / 5 * δ ^ 2 + 8 * 2 ^ -53) * c` of `c`. -/
theorem step_cube_bits (v r : Nat) (fv : binary64.finite v = true) (fr : binary64.finite r = true) (c δ : ℝ)
    (hc : 0 < c) (cv : (binary64.value v : ℝ) = c ^ 3) (clo : (2 : ℝ) ^ (-341 : ℤ) ≤ c)
    (chi : c ≤ (2 : ℝ) ^ (342 : ℤ)) (hr : |(binary64.value r : ℝ) - c| ≤ δ * c) (hδ : δ ≤ 1 / 16) :
    binary64.finite (Functions.cbrtStep v r) = true ∧ Functions.cbrtStep v r < 2 ^ 64 ∧
      |(binary64.value (Functions.cbrtStep v r) : ℝ) - c| ≤ (6 / 5 * δ ^ 2 + 8 * 2 ^ (-53 : ℤ)) * c := by
  obtain ⟨E1, E2, E3, E4⟩ := cube_ends
  have Lo0 : (0 : ℝ) < 2 ^ (-341 : ℤ) := by positivity
  have cc1 : (2 : ℝ) ^ (-341 : ℤ) * 2 ^ (-341 : ℤ) ≤ c * c := mul_le_mul clo clo Lo0.le hc.le
  have cc2 : c * c ≤ (2 : ℝ) ^ (342 : ℤ) * 2 ^ (342 : ℤ) := mul_le_mul chi chi hc.le (by positivity)
  generalize (2 : ℝ) ^ (-341 : ℤ) * 2 ^ (-341 : ℤ) = Lo2 at E1 cc1
  generalize (2 : ℝ) ^ (342 : ℤ) * 2 ^ (342 : ℤ) = Hi2 at E2 cc2
  generalize hLo : (2 : ℝ) ^ (-341 : ℤ) = Lo at E3 clo Lo0
  generalize hHi : (2 : ℝ) ^ (342 : ℤ) = Hi at E4 chi
  have K8 : 8 * c ≤ (2 : ℝ) ^ (1023 : ℤ) := le_trans (by linarith only [chi]) E4
  have rr := hr
  obtain ⟨r1, r2⟩ := abs_le.mp hr
  have δc : δ * c ≤ 1 / 16 * c := mul_le_mul_of_nonneg_right hδ hc.le
  generalize hR : (binary64.value r : ℝ) = R at r1 r2 hr
  have rlow : 15 / 16 * c ≤ R := by linarith
  have rhigh : R ≤ 17 / 16 * c := by linarith
  have rpos : (0 : ℝ) < R := by linarith
  have RR1 : 15 / 16 * c * (15 / 16 * c) ≤ R * R := mul_le_mul rlow rlow (by positivity) rpos.le
  have RR2 : R * R ≤ 17 / 16 * c * (17 / 16 * c) := mul_le_mul rhigh rhigh rpos.le (by positivity)
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  unfold Functions.cbrtStep
  -- the square
  have R2 : (0 : ℝ) < R * R := by positivity
  obtain ⟨qf, -, qe⟩ := mul_real r r fr fr
    (by rw [hR, abs_of_pos R2]; generalize (2 : ℝ) ^ (-1022 : ℤ) = L at E1 ⊢; linarith)
    (by rw [hR, abs_of_pos R2]; generalize (2 : ℝ) ^ (1023 : ℤ) = C at E2 ⊢; linarith)
  rw [hR] at qe
  generalize Functions.mul r r = q at qf qe ⊢
  have qe' := qe
  rw [abs_of_pos R2, u] at qe'
  obtain ⟨Q1, Q2⟩ := abs_le.mp qe'
  generalize hQ : (binary64.value q : ℝ) = Q at Q1 Q2 qe
  have Qlo : 4 / 5 * (c * c) ≤ Q := by linarith
  have Qhi : Q ≤ 6 / 5 * (c * c) := by linarith
  have Qpos : 0 < Q := by linarith
  have qne : binary64.value q ≠ 0 := by
    intro z
    rw [z] at hQ
    rw [← hQ] at Qpos
    simp at Qpos
  -- the quotient
  have Ppos : 0 < c ^ 3 / Q := by positivity
  have Plo : 5 / 6 * c ≤ c ^ 3 / Q := by
    rw [le_div_iff₀ Qpos]
    have := mul_le_mul_of_nonneg_left Qhi (by positivity : (0 : ℝ) ≤ 5 / 6 * c)
    linarith
  have Phi : c ^ 3 / Q ≤ 5 / 4 * c := by
    rw [div_le_iff₀ Qpos]
    have := mul_le_mul_of_nonneg_left Qlo (by positivity : (0 : ℝ) ≤ 5 / 4 * c)
    linarith
  obtain ⟨df, -, de⟩ := div_real v q fv qf qne
    (by rw [cv, hQ, abs_of_pos Ppos]; generalize (2 : ℝ) ^ (-1022 : ℤ) = L at E3 ⊢; linarith)
    (by rw [cv, hQ, abs_of_pos Ppos]; exact le_trans (by linarith only [Phi, hc]) K8)
  rw [cv, hQ] at de
  generalize Functions.div v q = d at df de ⊢
  have de' := de
  rw [abs_of_pos Ppos, u] at de'
  obtain ⟨D1, D2⟩ := abs_le.mp de'
  generalize hD : (binary64.value d : ℝ) = D at D1 D2 de
  generalize c ^ 3 / Q = P at Ppos Plo Phi D1 D2
  -- the double
  obtain ⟨tf, tv, -⟩ := two_facts
  have tR : (binary64.value Functions.two : ℝ) = 2 := by rw [tv]; norm_num
  obtain ⟨mf, -, me⟩ := mul_real Functions.two r tf fr
    (by rw [tR, hR, abs_of_pos (by linarith : (0 : ℝ) < 2 * R)]; generalize (2 : ℝ) ^ (-1022 : ℤ) = L at E3 ⊢
        linarith)
    (by rw [tR, hR, abs_of_pos (by linarith : (0 : ℝ) < 2 * R)]; exact le_trans (by linarith only [rhigh, hc]) K8)
  rw [tR, hR] at me
  generalize Functions.mul Functions.two r = m at mf me ⊢
  have me' := me
  rw [abs_of_pos (by linarith : (0 : ℝ) < 2 * R), u] at me'
  obtain ⟨M1, M2⟩ := abs_le.mp me'
  generalize hM : (binary64.value m : ℝ) = M at M1 M2 me
  -- the sum
  have Spos : 0 < M + D := by linarith
  obtain ⟨af, -, ae⟩ := add_real m d mf df
    (by rw [hM, hD, abs_of_pos Spos]; generalize (2 : ℝ) ^ (-1022 : ℤ) = L at E3 ⊢; linarith)
    (by rw [hM, hD, abs_of_pos Spos]; exact le_trans (by linarith only [M2, D2, rhigh, Phi, hc, rpos, Ppos]) K8)
  rw [hM, hD] at ae
  generalize Functions.add m d = a at af ae ⊢
  have ae' := ae
  rw [abs_of_pos Spos, u] at ae'
  obtain ⟨A1, A2⟩ := abs_le.mp ae'
  generalize hA : (binary64.value a : ℝ) = A at A1 A2 ae
  -- the third
  obtain ⟨hf, hv, -⟩ := three_facts
  have hR3 : (binary64.value Functions.three : ℝ) = 3 := by rw [hv]; norm_num
  have Tpos : 0 < A / 3 := by linarith
  have three0 : binary64.value Functions.three ≠ 0 := by rw [hv]; norm_num
  obtain ⟨nf, nb, ne⟩ := div_real a Functions.three af hf three0
    (by rw [hA, hR3, abs_of_pos Tpos]; generalize (2 : ℝ) ^ (-1022 : ℤ) = L at E3 ⊢; linarith)
    (by
      rw [hA, hR3, abs_of_pos Tpos]
      exact le_trans (by linarith only [A2, M2, D2, rhigh, Phi, hc, rpos, Ppos, Spos]) K8)
  rw [hA, hR3] at ne
  refine ⟨nf, nb, ?_⟩
  exact newton_cube_real c R Q D M A _ δ hc hr hδ qe de me ae ne

/-- The cube of the guess, with an exponent field of `0` mod 3 and no carry into it. The bounds are polynomials in `w`
and `b`. `w` is the bits past the fields divided by 3, and `b` is the remainder of that division. A tangent bounds the
cube from below. The chord over the range of `w` bounds it from above. -/
theorem cubeEven (w b : ℝ) (h0 : 0 ≤ w) (h1 : w ≤ 148900204928561) (b0 : 0 ≤ b) (b1 : b ≤ 2) :
    9 * (3 * w + b + 2 ^ 52) * 2 ^ 107 ≤ 10 * (w + 8858299049812430) ^ 3 ∧
      10 * (w + 8858299049812430) ^ 3 ≤ 11 * (3 * w + b + 2 ^ 52) * 2 ^ 107 := by
  constructor
  · have t := mul_nonneg (sq_nonneg (w + 8858299049812430 - 9007199254740990))
      (by linarith : (0 : ℝ) ≤ w + 8858299049812430 + 2 * 9007199254740990)
    linarith
  · have t := mul_nonneg (mul_nonneg h0 (by linarith : (0 : ℝ) ≤ 148900204928561 - w))
      (by linarith : (0 : ℝ) ≤ w + 8858299049812430 + 8858299049812430 + 9007199254740991)
    linarith

/-- The cube of the guess, with an exponent field of `0` mod 3 and a carry into it. -/
theorem cubeEvenCarry (w b : ℝ) (h0 : 148900204928562 ≤ w) (h1 : w ≤ 1501199875790165)
    (b0 : 0 ≤ b) (b1 : b ≤ 2) :
    9 * (3 * w + b + 2 ^ 52) * 2 ^ 104 ≤ 10 * (w + 4354699422441934) ^ 3 ∧
      10 * (w + 4354699422441934) ^ 3 ≤ 11 * (3 * w + b + 2 ^ 52) * 2 ^ 104 := by
  constructor
  · have t := mul_nonneg (sq_nonneg (w + 4354699422441934 - 4503599627370496))
      (by linarith : (0 : ℝ) ≤ w + 4354699422441934 + 2 * 4503599627370496)
    linarith
  · have t := mul_nonneg (mul_nonneg (by linarith : (0 : ℝ) ≤ w - 148900204928562)
      (by linarith : (0 : ℝ) ≤ 1501199875790165 - w))
      (by linarith : (0 : ℝ) ≤ w + 4354699422441934 + 4503599627370496 + 5855899298232099)
    linarith

/-- The cube of the guess, with an exponent field of `1` mod 3. A carry into the field comes in each such case. -/
theorem cubeOne (w b : ℝ) (h0 : 1501199875790165 ≤ w) (h1 : w ≤ 3002399751580330) (b0 : 0 ≤ b) (b1 : b ≤ 2) :
    9 * (3 * w + b) * 2 ^ 105 ≤ 10 * (w + 4354699422441934) ^ 3 ∧
      10 * (w + 4354699422441934) ^ 3 ≤ 11 * (3 * w + b) * 2 ^ 105 := by
  constructor
  · have t := mul_nonneg (sq_nonneg (w + 4354699422441934 - 6532049133662900))
      (by linarith : (0 : ℝ) ≤ w + 4354699422441934 + 2 * 6532049133662900)
    linarith
  · have t := mul_nonneg (mul_nonneg (by linarith : (0 : ℝ) ≤ w - 1501199875790165)
      (by linarith : (0 : ℝ) ≤ 3002399751580330 - w))
      (by linarith : (0 : ℝ) ≤ w + 4354699422441934 + 5855899298232099 + 7357099174022264)
    linarith

/-- The cube of the guess, with an exponent field of `2` mod 3. A carry into the field comes in each such case. -/
theorem cubeTwo (w b : ℝ) (h0 : 3002399751580330 ≤ w) (h1 : w ≤ 4503599627370495) (b0 : 0 ≤ b) (b1 : b ≤ 2) :
    9 * (3 * w + b - 2 ^ 52) * 2 ^ 106 ≤ 10 * (w + 4354699422441934) ^ 3 ∧
      10 * (w + 4354699422441934) ^ 3 ≤ 11 * (3 * w + b - 2 ^ 52) * 2 ^ 106 := by
  constructor
  · have t := mul_nonneg (sq_nonneg (w + 4354699422441934 - 8783848947348148))
      (by linarith : (0 : ℝ) ≤ w + 4354699422441934 + 2 * 8783848947348148)
    linarith
  · have t := mul_nonneg (mul_nonneg (by linarith : (0 : ℝ) ≤ w - 3002399751580330)
      (by linarith : (0 : ℝ) ≤ 4503599627370495 - w))
      (by linarith : (0 : ℝ) ≤ w + 4354699422441934 + 7357099174022264 + 8858299049812429)
    linarith

/-- Where `9 * X * 2 ^ m` is at most `10 * T ^ 3` and `10 * T ^ 3` at most `11 * X * 2 ^ m`, the cube of `T * 2 ^ a`
lies from `9 / 10` to `11 / 10` of `X * 2 ^ E`, with `3 * a + m` equal to `E`. -/
theorem cube_ratio_close (X T : ℝ) (E a : ℤ) (m : ℕ) (ha : 3 * a + m = E) (lo : 9 * X * 2 ^ m ≤ 10 * T ^ 3)
    (hi : 10 * T ^ 3 ≤ 11 * X * 2 ^ m) :
    9 / 10 * (X * 2 ^ E) ≤ (T * 2 ^ a) ^ 3 ∧ (T * 2 ^ a) ^ 3 ≤ 11 / 10 * (X * 2 ^ E) := by
  have e : (T * (2 : ℝ) ^ a) ^ 3 * 2 ^ m = T ^ 3 * 2 ^ E := by
    rw [mul_pow, ← zpow_natCast ((2 : ℝ) ^ a) 3, ← zpow_mul, mul_assoc, ← zpow_natCast (2 : ℝ) m,
      ← zpow_add₀ (by norm_num), ← ha, show a * ((3 : ℕ) : ℤ) + (m : ℤ) = 3 * a + m by push_cast; ring]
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

/-- The guess of `arith_cbrt` at bits `v` of a normal value above 0: finite bits below `2 ^ 64`, above 0, whose cube
lies from `9 / 10` to `11 / 10` of the value. -/
theorem guess_cube (v : Nat) (hv : v < 2 ^ 64) (hs : binary64.sign v = false) (F1 : binary64.field v ≠ 0) :
    binary64.finite (v / 3 + 0x2A9F7893782DA1CE) = true ∧ v / 3 + 0x2A9F7893782DA1CE < 2 ^ 64 ∧
      (0 : ℝ) < (binary64.value (v / 3 + 0x2A9F7893782DA1CE) : ℝ) ∧
      9 / 10 * (binary64.value v : ℝ) ≤ (binary64.value (v / 3 + 0x2A9F7893782DA1CE) : ℝ) ^ 3 ∧
      (binary64.value (v / 3 + 0x2A9F7893782DA1CE) : ℝ) ^ 3 ≤ 11 / 10 * (binary64.value v : ℝ) := by
  obtain ⟨dec, Flt, flt⟩ := decompose v hv
  rw [hs] at dec
  simp only [signPart, Bool.false_eq_true, ↓reduceIte, Nat.zero_add] at dec
  generalize hF : binary64.field v = F at dec Flt F1
  generalize hf : binary64.fraction v = f at dec flt
  generalize hg : v / 3 + 0x2A9F7893782DA1CE = g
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
  generalize hw : (F % 3 * 2 ^ 52 + f) / 3 = w
  generalize hb : (F % 3 * 2 ^ 52 + f) % 3 = b
  have b0 : (0 : ℝ) ≤ (b : ℝ) := by positivity
  have b1 : (b : ℝ) ≤ 2 := by exact_mod_cast (show b ≤ 2 by omega)
  have w0 : (0 : ℝ) ≤ (w : ℝ) := by positivity
  have wb : F % 3 * 2 ^ 52 + f = 3 * w + b := by omega
  have gw : g = (F / 3 + 681) * 2 ^ 52 + w + 4354699422441934 := by omega
  rcases (show F % 3 = 0 ∨ F % 3 = 1 ∨ F % 3 = 2 by omega) with k | k | k
  · by_cases carry : w + 4354699422441934 < 2 ^ 52
    · -- the field is 0 mod 3, with no carry
      have t_eq : ((2 ^ 52 + g % 2 ^ 52 : Nat) : ℝ) = (w : ℝ) + 8858299049812430 := by
        rw [show 2 ^ 52 + g % 2 ^ 52 = w + 8858299049812430 by omega]
        push_cast
        ring
      have x_eq : ((2 ^ 52 + f : Nat) : ℝ) = 3 * (w : ℝ) + (b : ℝ) + 2 ^ 52 := by
        rw [show 2 ^ 52 + f = 3 * w + b + 2 ^ 52 by omega]
        push_cast
        ring
      have w1 : (w : ℝ) ≤ 148900204928561 := by exact_mod_cast (show w ≤ 148900204928561 by omega)
      obtain ⟨lo, hi⟩ := cubeEven _ _ w0 w1 b0 b1
      rw [t_eq, x_eq]
      exact cube_ratio_close _ _ _ _ 107 (by omega) lo hi
    · -- the field is 0 mod 3, with a carry
      have t_eq : ((2 ^ 52 + g % 2 ^ 52 : Nat) : ℝ) = (w : ℝ) + 4354699422441934 := by
        rw [show 2 ^ 52 + g % 2 ^ 52 = w + 4354699422441934 by omega]
        push_cast
        ring
      have x_eq : ((2 ^ 52 + f : Nat) : ℝ) = 3 * (w : ℝ) + (b : ℝ) + 2 ^ 52 := by
        rw [show 2 ^ 52 + f = 3 * w + b + 2 ^ 52 by omega]
        push_cast
        ring
      have w0' : (148900204928562 : ℝ) ≤ (w : ℝ) := by exact_mod_cast (show 148900204928562 ≤ w by omega)
      have w1 : (w : ℝ) ≤ 1501199875790165 := by exact_mod_cast (show w ≤ 1501199875790165 by omega)
      obtain ⟨lo, hi⟩ := cubeEvenCarry _ _ w0' w1 b0 b1
      rw [t_eq, x_eq]
      exact cube_ratio_close _ _ _ _ 104 (by omega) lo hi
  · -- the field is 1 mod 3
    have t_eq : ((2 ^ 52 + g % 2 ^ 52 : Nat) : ℝ) = (w : ℝ) + 4354699422441934 := by
      rw [show 2 ^ 52 + g % 2 ^ 52 = w + 4354699422441934 by omega]
      push_cast
      ring
    have x_eq : ((2 ^ 52 + f : Nat) : ℝ) = 3 * (w : ℝ) + (b : ℝ) := by
      rw [show 2 ^ 52 + f = 3 * w + b by omega]
      push_cast
      ring
    have w0' : (1501199875790165 : ℝ) ≤ (w : ℝ) := by exact_mod_cast (show 1501199875790165 ≤ w by omega)
    have w1 : (w : ℝ) ≤ 3002399751580330 := by exact_mod_cast (show w ≤ 3002399751580330 by omega)
    obtain ⟨lo, hi⟩ := cubeOne _ _ w0' w1 b0 b1
    rw [t_eq, x_eq]
    exact cube_ratio_close _ _ _ _ 105 (by omega) lo hi
  · -- the field is 2 mod 3
    have t_eq : ((2 ^ 52 + g % 2 ^ 52 : Nat) : ℝ) = (w : ℝ) + 4354699422441934 := by
      rw [show 2 ^ 52 + g % 2 ^ 52 = w + 4354699422441934 by omega]
      push_cast
      ring
    have x_eq : ((2 ^ 52 + f : Nat) : ℝ) = 3 * (w : ℝ) + (b : ℝ) - 2 ^ 52 := by
      have n : 2 ^ 52 + f + 2 ^ 52 = 3 * w + b := by omega
      have r : ((2 ^ 52 + f + 2 ^ 52 : Nat) : ℝ) = ((3 * w + b : Nat) : ℝ) := by rw [n]
      push_cast at r ⊢
      linarith
    have w0' : (3002399751580330 : ℝ) ≤ (w : ℝ) := by exact_mod_cast (show 3002399751580330 ≤ w by omega)
    have w1 : (w : ℝ) ≤ 4503599627370495 := by exact_mod_cast (show w ≤ 4503599627370495 by omega)
    obtain ⟨lo, hi⟩ := cubeTwo _ _ w0' w1 b0 b1
    rw [t_eq, x_eq]
    exact cube_ratio_close _ _ _ _ 106 (by omega) lo hi

end Arith.CbrtBound
