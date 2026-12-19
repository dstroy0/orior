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
- `cube_range`, `guess_cube_near`, `step_cube_next`, `cube_chain`. Five steps from the guess end within `2 ^ -49`
  of the real cube root, times the root.
- `cbrtUp_facts`, `cbrtDown_facts`, `tail_bound`. The scales `2 ^ 54` and `2 ^ -18`, and the last product.
- `nonneg_of_sign`, `copysign_pos`, `sign_finish`. The sign of the value goes back on the magnitude.
- `cbrt_bound`. `arith_cbrt` of a finite value other than 0 lies within `2 ^ -48` of the real cube root, times the
  size of that root. A subnormal value scales up by `2 ^ 54`, and its cube root scales down by `2 ^ 18`.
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

/-- A cube from `2 ^ -1022` to below `2 ^ 1024` has its root from `2 ^ -341` to `2 ^ 342`. -/
theorem cube_range (c : ℝ) (hc : 0 < c) (lo : (2 : ℝ) ^ (-1022 : ℤ) ≤ c ^ 3)
    (hi : c ^ 3 < (2 : ℝ) ^ (1024 : ℤ)) :
    (2 : ℝ) ^ (-341 : ℤ) ≤ c ∧ c ≤ (2 : ℝ) ^ (342 : ℤ) := by
  have e1 : ((2 : ℝ) ^ (-341 : ℤ)) ^ 3 = 2 ^ (-1023 : ℤ) := by
    rw [← zpow_natCast, ← zpow_mul]
    norm_num
  have e2 : ((2 : ℝ) ^ (342 : ℤ)) ^ 3 = 2 ^ (1026 : ℤ) := by
    rw [← zpow_natCast, ← zpow_mul]
    norm_num
  have m1 : (2 : ℝ) ^ (-1023 : ℤ) < 2 ^ (-1022 : ℤ) := zpow_lt_zpow_right₀ (by norm_num) (by norm_num)
  have m2 : (2 : ℝ) ^ (1024 : ℤ) < 2 ^ (1026 : ℤ) := zpow_lt_zpow_right₀ (by norm_num) (by norm_num)
  constructor
  · by_contra h
    have := pow_lt_pow_left₀ (not_le.mp h) hc.le (by norm_num : (3 : ℕ) ≠ 0)
    rw [e1] at this
    linarith
  · by_contra h
    have := pow_lt_pow_left₀ (not_le.mp h) (by positivity) (by norm_num : (3 : ℕ) ≠ 0)
    rw [e2] at this
    exact lt_asymm (lt_trans hi m2) this

/-- A guess above 0, whose cube lies from `9 / 10` to `11 / 10` of `c ^ 3`, lies within `c / 25` of `c`. -/
theorem guess_cube_near (c G : ℝ) (hc : 0 < c) (hG : 0 < G) (lo : 9 / 10 * c ^ 3 ≤ G ^ 3)
    (hi : G ^ 3 ≤ 11 / 10 * c ^ 3) :
    |G - c| ≤ 1 / 25 * c := by
  have c3 : 0 < c ^ 3 := by positivity
  rw [abs_le]
  constructor
  · by_contra h
    have lt : G < 24 / 25 * c := by linarith [not_le.mp h]
    have := pow_lt_pow_left₀ lt hG.le (by norm_num : (3 : ℕ) ≠ 0)
    rw [mul_pow] at this
    linarith
  · by_contra h
    have lt : 26 / 25 * c < G := by linarith [not_le.mp h]
    have := pow_lt_pow_left₀ lt (by positivity) (by norm_num : (3 : ℕ) ≠ 0)
    rw [mul_pow] at this
    linarith

/-- The cube step bound, weakened to a set bound `D'` of the next step. -/
theorem step_cube_next (v r : Nat) (fv : binary64.finite v = true) (fr : binary64.finite r = true) (c D D' : ℝ)
    (hc : 0 < c) (cv : (binary64.value v : ℝ) = c ^ 3) (clo : (2 : ℝ) ^ (-341 : ℤ) ≤ c)
    (chi : c ≤ (2 : ℝ) ^ (342 : ℤ)) (hr : |(binary64.value r : ℝ) - c| ≤ D * c) (hD : D ≤ 1 / 16)
    (next : 6 / 5 * D ^ 2 + 8 * (2 : ℝ) ^ (-53 : ℤ) ≤ D') :
    binary64.finite (Functions.cbrtStep v r) = true ∧ Functions.cbrtStep v r < 2 ^ 64 ∧
      |(binary64.value (Functions.cbrtStep v r) : ℝ) - c| ≤ D' * c := by
  obtain ⟨f, b, h⟩ := step_cube_bits v r fv fr c D hc cv clo chi hr hD
  exact ⟨f, b, le_trans h (mul_le_mul_of_nonneg_right next hc.le)⟩

/-- Five steps from the guess, at bits `s` of a normal value `c ^ 3` above 0, end within `2 ^ -49` of `c`, times `c`.
Their bits are finite and below `2 ^ 64`. -/
theorem cube_chain (s : Nat) (hs : s < 2 ^ 64) (fs : binary64.finite s = true) (ss : binary64.sign s = false)
    (F1 : binary64.field s ≠ 0) (c : ℝ) (hc : 0 < c) (cs : (binary64.value s : ℝ) = c ^ 3) :
    binary64.finite (Functions.cbrtStep s (Functions.cbrtStep s (Functions.cbrtStep s (Functions.cbrtStep s
        (Functions.cbrtStep s (s / 3 + 0x2A9F7893782DA1CE)))))) = true ∧
      Functions.cbrtStep s (Functions.cbrtStep s (Functions.cbrtStep s (Functions.cbrtStep s
        (Functions.cbrtStep s (s / 3 + 0x2A9F7893782DA1CE))))) < 2 ^ 64 ∧
      |(binary64.value (Functions.cbrtStep s (Functions.cbrtStep s (Functions.cbrtStep s (Functions.cbrtStep s
        (Functions.cbrtStep s (s / 3 + 0x2A9F7893782DA1CE)))))) : ℝ) - c| ≤ (2 : ℝ) ^ (-49 : ℤ) * c := by
  have F2 : binary64.field s ≠ 2047 := by
    unfold Format.finite at fs
    rw [Exact.fieldMax] at fs
    simpa using fs
  obtain ⟨Vlo, Vhi⟩ := normal_range s hs ss F1 F2
  rw [cs] at Vlo Vhi
  obtain ⟨clo, chi⟩ := cube_range c hc Vlo Vhi
  obtain ⟨gf, -, gpos, glo, ghi⟩ := guess_cube s hs ss F1
  rw [cs] at glo ghi
  have g0 := guess_cube_near c _ hc gpos glo ghi
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have u49 : (2 : ℝ) ^ (-49 : ℤ) = 1 / 2 ^ 49 := by norm_num
  obtain ⟨f1, -, h1⟩ := step_cube_next s _ fs gf c (1 / 25) (1 / 500) hc cs clo chi g0 (by norm_num)
    (by rw [u]; norm_num)
  obtain ⟨f2, -, h2⟩ := step_cube_next s _ fs f1 c (1 / 500) (1 / 200000) hc cs clo chi h1 (by norm_num)
    (by rw [u]; norm_num)
  obtain ⟨f3, -, h3⟩ := step_cube_next s _ fs f2 c (1 / 200000) (1 / 2 ^ 34) hc cs clo chi h2 (by norm_num)
    (by rw [u]; norm_num)
  obtain ⟨f4, -, h4⟩ := step_cube_next s _ fs f3 c (1 / 2 ^ 34) (2 ^ (-49 : ℤ)) hc cs clo chi h3 (by norm_num)
    (by rw [u, u49]; norm_num)
  exact step_cube_next s _ fs f4 c (2 ^ (-49 : ℤ)) (2 ^ (-49 : ℤ)) hc cs clo chi h4 (by rw [u49]; norm_num)
    (by rw [u, u49]; norm_num)

/-- The bits of `2 ^ 54`, the scale of a subnormal value before its cube root. -/
theorem cbrtUp_facts : binary64.finite Functions.cbrtUp = true ∧ binary64.value Functions.cbrtUp = pow2 54 ∧
    Functions.cbrtUp < 2 ^ 64 := by
  have h := Exact.round_exact false 1 54 (by decide) (by decide) (by decide) (by decide)
  have e : Functions.cbrtUp = binary64.round (signOf false * ((1 : Nat) : Rat) * pow2 54) := by
    unfold Functions.cbrtUp Functions.lit
    congr 1
    norm_num [pow2, signOf]
  rw [e]
  refine ⟨h.1, ?_, h.2.2.2⟩
  rw [h.2.2.1]
  simp [signOf]

/-- The bits of `2 ^ -18`, the scale of the cube root of a subnormal value after its steps. -/
theorem cbrtDown_facts : binary64.finite Functions.cbrtDown = true ∧
    binary64.value Functions.cbrtDown = pow2 (-18) ∧
    Functions.cbrtDown < 2 ^ 64 := by
  have h := Exact.round_exact false 1 (-18) (by decide) (by decide) (by decide) (by decide)
  have e : Functions.cbrtDown = binary64.round (signOf false * ((1 : Nat) : Rat) * pow2 (-18)) := by
    unfold Functions.cbrtDown Functions.lit
    congr 1
    norm_num [pow2, signOf]
  rw [e]
  refine ⟨h.1, ?_, h.2.2.2⟩
  rw [h.2.2.1]
  simp [signOf]

/-- Bits with a clear sign hold a value at least 0. -/
theorem nonneg_of_sign (v : Nat) (h : binary64.sign v = false) : 0 ≤ binary64.value v := by
  unfold Format.value
  rw [h]
  simp only [Bool.false_eq_true, ↓reduceIte]
  have s0 : (0 : Rat) ≤ (binary64.significand v : Rat) := Rat.natCast_nonneg
  have p0 := pow2_pos (binary64.scale v)
  have := Rat.mul_nonneg s0 (Rat.le_of_lt p0)
  grind

/-- A magnitude `m` with a clear sign, with the sign of `x`: the bits of `m` where the sign bit of `x` is 0, and of
`-m` where that bit is 1. -/
theorem copysign_pos (m x : Nat) (hm : m < 2 ^ 64) (sm : binary64.sign m = false) :
    Functions.copysign m x = if binary64.sign x then binary64.neg m else m := by
  have hlt : m < 2 ^ 63 := by
    obtain ⟨hdec, hf, hr⟩ := decompose m hm
    rw [sm] at hdec
    unfold signPart at hdec
    simp only [Bool.false_eq_true, ↓reduceIte, Nat.zero_add] at hdec
    omega
  have low : m &&& Functions.notSign = m := (abs_mod m).trans (Nat.mod_eq_of_lt hlt)
  unfold Functions.copysign Format.neg
  rw [sign_mask, low, sm, signPlace]
  cases binary64.sign x
  · simp only [signPart, Bool.false_eq_true, ↓reduceIte, Nat.or_zero]
  · simp only [signPart, ↓reduceIte, Bool.false_eq_true]
    exact Nat.or_two_pow_eq_add_of_lt hlt

/-- The last product of `arith_cbrt`. Bits `r` whose value times `τ` lies within `2 ^ -49` of `c`, times `c`, and
bits `t` of the value `τ`, give a product within `2 ^ -48` of `c`, times `c`. -/
theorem tail_bound (r t : Nat) (fr : binary64.finite r = true) (ft : binary64.finite t = true) (c τ : ℝ)
    (hc : 0 < c) (tv : (binary64.value t : ℝ) = τ) (clo : (2 : ℝ) ^ (-1021 : ℤ) ≤ c)
    (chi : c ≤ (2 : ℝ) ^ (1021 : ℤ)) (hr : |(binary64.value r : ℝ) * τ - c| ≤ (2 : ℝ) ^ (-49 : ℤ) * c) :
    binary64.finite (Functions.mul r t) = true ∧ Functions.mul r t < 2 ^ 64 ∧
      0 < (binary64.value (Functions.mul r t) : ℝ) ∧
      |(binary64.value (Functions.mul r t) : ℝ) - c| ≤ (2 : ℝ) ^ (-48 : ℤ) * c := by
  have e1 : (2 : ℝ) ^ (-1022 : ℤ) = 1 / 2 * 2 ^ (-1021 : ℤ) := by
    rw [show (-1021 : ℤ) = 1 + -1022 by norm_num, zpow_add₀ (by norm_num), zpow_one]
    ring
  have e2 : (2 : ℝ) ^ (1023 : ℤ) = 4 * 2 ^ (1021 : ℤ) := by
    rw [show (1023 : ℤ) = 2 + 1021 by norm_num, zpow_add₀ (by norm_num)]
    norm_num
  have u49 : (2 : ℝ) ^ (-49 : ℤ) = 1 / 2 ^ 49 := by norm_num
  have u48 : (2 : ℝ) ^ (-48 : ℤ) = 1 / 2 ^ 48 := by norm_num
  have u53 : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  rw [u49] at hr
  obtain ⟨h1, h2⟩ := abs_le.mp hr
  have Ppos : 0 < (binary64.value r : ℝ) * τ := by linarith
  obtain ⟨mf, mb, me⟩ := mul_real r t fr ft
    (by
      rw [tv, abs_of_pos Ppos, e1]
      generalize (2 : ℝ) ^ (-1021 : ℤ) = L at clo ⊢
      linarith)
    (by
      rw [tv, abs_of_pos Ppos, e2]
      generalize (2 : ℝ) ^ (1021 : ℤ) = H at chi ⊢
      linarith)
  rw [tv, abs_of_pos Ppos, u53] at me
  obtain ⟨m1, m2⟩ := abs_le.mp me
  generalize (binary64.value r : ℝ) * τ = P at Ppos h1 h2 m1 m2
  refine ⟨mf, mb, by nlinarith, ?_⟩
  rw [u48, abs_le]
  constructor <;> nlinarith

/-- The magnitude `m` with the sign of `v`. Where `m` lies within `2 ^ -48` of `c`, times `c`, the result lies within
the same bound of `c` with the sign of the value of `v`. -/
theorem sign_finish (m v : Nat) (mf : binary64.finite m = true) (mb : m < 2 ^ 64)
    (mpos : 0 < (binary64.value m : ℝ)) (nz : binary64.value v ≠ 0) (c : ℝ)
    (me : |(binary64.value m : ℝ) - c| ≤ (2 : ℝ) ^ (-48 : ℤ) * c) :
    binary64.finite (Functions.copysign m v) = true ∧ Functions.copysign m v < 2 ^ 64 ∧
      |(binary64.value (Functions.copysign m v) : ℝ) - (if binary64.value v < 0 then -c else c)| ≤
        (2 : ℝ) ^ (-48 : ℤ) * c := by
  have ms := sign_of_pos m (by exact_mod_cast mpos)
  rw [copysign_pos m v mb ms]
  by_cases sv : binary64.sign v = true
  · have vneg : binary64.value v < 0 := by
      rcases lt_or_gt_of_ne nz with h | h
      · exact h
      · have := sign_of_pos v h
        rw [this] at sv
        exact absurd sv (by decide)
    rw [ite_eq_left sv, ite_eq_left vneg]
    obtain ⟨nf, -, nv, nb⟩ := Floor.neg_facts m mb mf
    refine ⟨nf, nb, ?_⟩
    rw [nv]
    push_cast
    rw [show -(binary64.value m : ℝ) - -c = -((binary64.value m : ℝ) - c) by ring, abs_neg]
    exact me
  · have sf : binary64.sign v = false := by simpa using sv
    have vpos : ¬ binary64.value v < 0 := Rat.not_lt.mpr (nonneg_of_sign v sf)
    rw [ite_eq_right sv, ite_eq_right vpos]
    exact ⟨mf, mb, me⟩

/-- `arith_cbrt` of finite bits of a value other than 0 lies within `2 ^ -48` of the real cube root, times the size of
that root. Its bits are finite and below `2 ^ 64`. -/
theorem cbrt_bound (v : Nat) (hv : v < 2 ^ 64) (fv : binary64.finite v = true) (nz : binary64.value v ≠ 0) :
    binary64.finite (Functions.cbrt v) = true ∧ Functions.cbrt v < 2 ^ 64 ∧
      |(binary64.value (Functions.cbrt v) : ℝ) -
          (if binary64.value v < 0 then -(|(binary64.value v : ℝ)| ^ ((1 : ℝ) / 3))
            else |(binary64.value v : ℝ)| ^ ((1 : ℝ) / 3))| ≤
        (2 : ℝ) ^ (-48 : ℤ) * |(binary64.value v : ℝ)| ^ ((1 : ℝ) / 3) := by
  have a0 : 0 < |(binary64.value v : ℝ)| := abs_pos.mpr (by exact_mod_cast nz)
  have hc : 0 < |(binary64.value v : ℝ)| ^ ((1 : ℝ) / 3) := Real.rpow_pos_of_pos a0 _
  have c3 : (|(binary64.value v : ℝ)| ^ ((1 : ℝ) / 3)) ^ 3 = |(binary64.value v : ℝ)| := by
    rw [← Real.rpow_natCast, ← Real.rpow_mul a0.le]
    norm_num
  obtain ⟨zf, zv, -⟩ := Round.zero_facts false
  have zbits : Functions.zero = binary64.zero false := rfl
  have notEq : Functions.eq v Functions.zero = false := by
    unfold Functions.eq
    rw [zbits, Round.eq_finite v _ fv zf, zv]
    simp [nz]
  obtain ⟨af, ab, av⟩ := RoundEven.abs_value v hv fv
  unfold Functions.cbrt
  rw [notEq, finite_field, fv]
  simp only [Bool.false_or, Bool.not_true, Bool.false_eq_true, ↓reduceIte]
  generalize hs : Functions.abs v = s at af ab av ⊢
  have aR : (binary64.value s : ℝ) = |(binary64.value v : ℝ)| := by
    rw [av]
    split_ifs with h
    · push_cast
      rw [abs_of_neg (by exact_mod_cast h)]
    · rw [abs_of_nonneg (by exact_mod_cast (not_lt.mp h))]
  have spos : 0 < binary64.value s := by
    have : (0 : ℝ) < (binary64.value s : ℝ) := by rw [aR]; exact a0
    exact_mod_cast this
  have ss := sign_of_pos s spos
  generalize |(binary64.value v : ℝ)| ^ ((1 : ℝ) / 3) = c at hc c3 ⊢
  rw [← aR] at c3
  obtain ⟨-, Fs, -⟩ := decompose s ab
  have Fs2 : binary64.field s ≠ 2047 := by
    unfold Format.finite at af
    rw [Exact.fieldMax] at af
    simpa using af
  rw [exponent_field]
  by_cases F0 : binary64.field s = 0
  · -- a subnormal value: scaled up by `2 ^ 54`, its cube root scaled down by `2 ^ 18`
    rw [ite_eq_left (show (binary64.field s : ℤ) - 1023 = -1023 by omega)]
    dsimp only
    have sv := subnormal_value s F0
    rw [ss] at sv
    have flt : binary64.fraction s < 2 ^ 52 := (decompose s ab).2.2
    have fpos : 0 < binary64.fraction s := by
      rcases Nat.eq_zero_or_pos (binary64.fraction s) with h | h
      · rw [sv, h] at spos
        simp at spos
      · exact h
    have L : (binary64.fraction s).log2 < 52 := (Nat.log2_lt (by omega)).mpr flt
    obtain ⟨upf, upv, -⟩ := cbrtUp_facts
    have hprod : binary64.value s * binary64.value Functions.cbrtUp =
        signOf false * (binary64.fraction s : Rat) * pow2 (-1074 + 54) := by
      rw [sv, upv, Rat.mul_assoc (signOf false * (binary64.fraction s : Rat)), ← pow2_add]
    obtain ⟨wf, wv, wb⟩ := RoundEven.mul_value s Functions.cbrtUp af upf false (binary64.fraction s) (-1074 + 54)
      (by omega) (by omega) (by omega) hprod
    have wdef : Functions.mul s Functions.cbrtUp = binary64.mul s Functions.cbrtUp := rfl
    rw [wdef]
    rw [upv] at wv
    generalize binary64.mul s Functions.cbrtUp = w at wf wv wb ⊢
    have wpos : 0 < binary64.value w := by
      rw [wv]
      exact Rat.mul_pos spos (pow2_pos 54)
    have ws := sign_of_pos w wpos
    have Fw0 : binary64.field w ≠ 0 := by
      intro h
      have wsv := subnormal_value w h
      rw [ws] at wsv
      have fl : binary64.fraction w < 2 ^ 52 := (decompose w wb).2.2
      have big : pow2 (-1020) ≤ binary64.value w := by
        rw [wv, sv]
        simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul]
        rw [Rat.mul_assoc, ← pow2_add]
        have : (1 : Rat) ≤ (binary64.fraction s : Rat) := by exact_mod_cast fpos
        have := Rat.mul_le_mul_of_nonneg_right this (Rat.le_of_lt (pow2_pos (-1074 + 54)))
        rw [Rat.one_mul] at this
        exact this
      have small : binary64.value w < pow2 (-1022) := by
        rw [wsv]
        simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul]
        have q : ((binary64.fraction w : Nat) : Rat) < ((2 ^ 52 : Nat) : Rat) := by exact_mod_cast fl
        rw [← pow2_natCast 52] at q
        have := Rat.mul_lt_mul_of_pos_right q (pow2_pos (-1074))
        rw [← pow2_add] at this
        exact this
      have := pow2_le_pow2 (show (-1022 : Int) ≤ -1020 by decide)
      exact absurd (Rat.le_trans this big) (Rat.not_le.mpr small)
    have Fw2 : binary64.field w ≠ 2047 := by
      unfold Format.finite at wf
      rw [Exact.fieldMax] at wf
      simpa using wf
    -- the cube root of the scaled value is `c * 2 ^ 18`
    have wR : (binary64.value w : ℝ) = (c * 2 ^ (18 : ℤ)) ^ 3 := by
      rw [wv]
      push_cast
      rw [← c3, mul_pow]
      norm_num [pow2_real]
    have c18 : 0 < c * 2 ^ (18 : ℤ) := by positivity
    obtain ⟨Wlo, Whi⟩ := normal_range w wb ws Fw0 Fw2
    rw [wR] at Wlo Whi
    obtain ⟨clo, chi⟩ := cube_range _ c18 Wlo Whi
    obtain ⟨f5, -, h5⟩ := cube_chain w wb wf ws Fw0 _ c18 wR
    obtain ⟨dnf, dnv, -⟩ := cbrtDown_facts
    have dR : (binary64.value Functions.cbrtDown : ℝ) = 2 ^ (-18 : ℤ) := by
      rw [dnv, pow2_real]
    have PT : (2 : ℝ) ^ (18 : ℤ) * 2 ^ (-18 : ℤ) = 1 := by
      rw [← zpow_add₀ (by norm_num)]
      norm_num
    have T0 : (0 : ℝ) < 2 ^ (-18 : ℤ) := by positivity
    have hr : |(binary64.value (Functions.cbrtStep w (Functions.cbrtStep w (Functions.cbrtStep w
        (Functions.cbrtStep w (Functions.cbrtStep w (w / 3 + 0x2A9F7893782DA1CE)))))) : ℝ) * 2 ^ (-18 : ℤ) - c| ≤
        (2 : ℝ) ^ (-49 : ℤ) * c := by
      have e : c = c * 2 ^ (18 : ℤ) * 2 ^ (-18 : ℤ) := by rw [mul_assoc, PT, mul_one]
      rw [e, ← sub_mul, abs_mul, abs_of_pos T0, ← mul_assoc]
      exact mul_le_mul_of_nonneg_right h5 T0.le
    have cl : (2 : ℝ) ^ (-1021 : ℤ) ≤ c := by
      have e : c = c * 2 ^ (18 : ℤ) * 2 ^ (-18 : ℤ) := by rw [mul_assoc, PT, mul_one]
      rw [e]
      have m := mul_le_mul_of_nonneg_right clo T0.le
      rw [← zpow_add₀ (by norm_num)] at m
      exact le_trans (zpow_le_zpow_right₀ (by norm_num) (by norm_num)) m
    have ch : c ≤ (2 : ℝ) ^ (1021 : ℤ) := by
      have e : c = c * 2 ^ (18 : ℤ) * 2 ^ (-18 : ℤ) := by rw [mul_assoc, PT, mul_one]
      rw [e]
      have m := mul_le_mul_of_nonneg_right chi T0.le
      rw [← zpow_add₀ (by norm_num)] at m
      exact le_trans m (zpow_le_zpow_right₀ (by norm_num) (by norm_num))
    obtain ⟨mf, mb, mpos, me⟩ := tail_bound _ _ f5 dnf c _ hc dR cl ch hr
    exact sign_finish _ v mf mb mpos nz c me
  · rw [ite_eq_right (show ¬((binary64.field s : ℤ) - 1023 = -1023) by omega)]
    dsimp only
    have cs : (binary64.value s : ℝ) = c ^ 3 := c3.symm
    obtain ⟨Vlo, Vhi⟩ := normal_range s ab ss F0 Fs2
    rw [cs] at Vlo Vhi
    obtain ⟨clo, chi⟩ := cube_range c hc Vlo Vhi
    obtain ⟨f5, -, h5⟩ := cube_chain s ab af ss F0 c hc cs
    obtain ⟨onef, -, onev, -⟩ := Floor.one_facts
    have oR : (binary64.value Functions.one : ℝ) = 1 := by rw [onev]; norm_num
    have cl : (2 : ℝ) ^ (-1021 : ℤ) ≤ c := le_trans (zpow_le_zpow_right₀ (by norm_num) (by norm_num)) clo
    have ch : c ≤ (2 : ℝ) ^ (1021 : ℤ) := le_trans chi (zpow_le_zpow_right₀ (by norm_num) (by norm_num))
    obtain ⟨mf, mb, mpos, me⟩ := tail_bound _ _ f5 onef c _ hc oR cl ch (by rw [mul_one]; exact h5)
    exact sign_finish _ v mf mb mpos nz c me

end Arith.CbrtBound
