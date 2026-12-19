import Arith.RootBound

/-!
# arith, the length of a vector against the real length

`arith_hypot` takes the root of the sum of the two squares. Each square and the sum round once, and the root keeps
its bound from `RootBound.lean`. The theorems here bound the length against the real root of the sum of the squares.

- `mul_real`, `add_real`. A product and a sum of finite bits, of a size from `2 ^ -1022` to `2 ^ 1023`, lie within
  `2 ^ -53` of the exact result, times its size.
- `square_range`. The square of a value from `2 ^ -511` to `2 ^ 510` in size lies from `2 ^ -1022` to `2 ^ 1020`.
- `sqrt_near`. A value from `(1 - u) ^ 2` to `(1 + u) ^ 2` times `X` has its root within `u` of the root of `X`.
- `hypot_bound`. The length lies within `2 ^ -49` of the real length, times the real length.
-/

namespace Arith.HypotBound

open Arith Arith.Exact Arith.Real Arith.RootBound

/-- The product of finite bits, of a size from `2 ^ -1022` to `2 ^ 1023`, in the reals. -/
theorem mul_real (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true)
    (lo : (2 : ℝ) ^ (-1022 : ℤ) ≤ |(binary64.value x : ℝ) * (binary64.value y : ℝ)|)
    (hi : |(binary64.value x : ℝ) * (binary64.value y : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ)) :
    binary64.finite (Functions.mul x y) = true ∧ Functions.mul x y < 2 ^ 64 ∧
      |(binary64.value (Functions.mul x y) : ℝ) - (binary64.value x : ℝ) * (binary64.value y : ℝ)| ≤
        |(binary64.value x : ℝ) * (binary64.value y : ℝ)| * (2 : ℝ) ^ (-53 : ℤ) := by
  have c : ((binary64.value x * binary64.value y : Rat) : ℝ) =
      (binary64.value x : ℝ) * (binary64.value y : ℝ) := by
    push_cast
    rfl
  obtain ⟨g1, g2⟩ := range_ok _ (by rw [c]; exact lo) (by rw [c]; exact hi)
  obtain ⟨m1, m2, mf, mb⟩ := Relative.mul_rel x y hx hy g1 g2
  have h := rel_real _ _ m1 m2
  rw [c] at h
  unfold Functions.mul
  exact ⟨mf, mb, h⟩

/-- The sum of finite bits, of a size from `2 ^ -1022` to `2 ^ 1023`, in the reals. -/
theorem add_real (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true)
    (lo : (2 : ℝ) ^ (-1022 : ℤ) ≤ |(binary64.value x : ℝ) + (binary64.value y : ℝ)|)
    (hi : |(binary64.value x : ℝ) + (binary64.value y : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ)) :
    binary64.finite (Functions.add x y) = true ∧ Functions.add x y < 2 ^ 64 ∧
      |(binary64.value (Functions.add x y) : ℝ) - ((binary64.value x : ℝ) + (binary64.value y : ℝ))| ≤
        |(binary64.value x : ℝ) + (binary64.value y : ℝ)| * (2 : ℝ) ^ (-53 : ℤ) := by
  have c : ((binary64.value x + binary64.value y : Rat) : ℝ) =
      (binary64.value x : ℝ) + (binary64.value y : ℝ) := by
    push_cast
    rfl
  obtain ⟨g1, g2⟩ := range_ok _ (by rw [c]; exact lo) (by rw [c]; exact hi)
  obtain ⟨m1, m2, mf, mb⟩ := Relative.add_rel x y hx hy g1 g2
  have h := rel_real _ _ m1 m2
  rw [c] at h
  unfold Functions.add
  exact ⟨mf, mb, h⟩

/-- The square of a value from `2 ^ -511` to `2 ^ 510` in size lies from `2 ^ -1022` to `2 ^ 1020`. -/
theorem square_range (x : ℝ) (lo : (2 : ℝ) ^ (-511 : ℤ) ≤ |x|) (hi : |x| ≤ (2 : ℝ) ^ (510 : ℤ)) :
    (2 : ℝ) ^ (-1022 : ℤ) ≤ x * x ∧ x * x ≤ (2 : ℝ) ^ (1020 : ℤ) := by
  have sq : x * x = |x| * |x| := (abs_mul_abs_self x).symm
  have e1 : (2 : ℝ) ^ (-1022 : ℤ) = 2 ^ (-511 : ℤ) * 2 ^ (-511 : ℤ) := by
    rw [← zpow_add₀ (by norm_num)]
    norm_num
  have e2 : (2 : ℝ) ^ (1020 : ℤ) = 2 ^ (510 : ℤ) * 2 ^ (510 : ℤ) := by
    rw [← zpow_add₀ (by norm_num)]
    norm_num
  rw [sq, e1, e2]
  constructor
  · exact mul_le_mul lo lo (by positivity) (abs_nonneg x)
  · exact mul_le_mul hi hi (abs_nonneg x) (by positivity)

/-- A value from `(1 - u) ^ 2` to `(1 + u) ^ 2` times `X` has its root within `u` of the root of `X`, times that
root. -/
theorem sqrt_near (X S u : ℝ) (u0 : 0 ≤ u) (u1 : u ≤ 1) (lo : (1 - u) ^ 2 * X ≤ S)
    (hi : S ≤ (1 + u) ^ 2 * X) :
    |Real.sqrt S - Real.sqrt X| ≤ u * Real.sqrt X := by
  have r1 : Real.sqrt ((1 - u) ^ 2 * X) = (1 - u) * Real.sqrt X := by
    rw [Real.sqrt_mul (sq_nonneg _), Real.sqrt_sq (by linarith)]
  have r2 : Real.sqrt ((1 + u) ^ 2 * X) = (1 + u) * Real.sqrt X := by
    rw [Real.sqrt_mul (sq_nonneg _), Real.sqrt_sq (by linarith)]
  have a1 := Real.sqrt_le_sqrt lo
  have a2 := Real.sqrt_le_sqrt hi
  rw [r1] at a1
  rw [r2] at a2
  rw [abs_le]
  constructor <;> linarith

/-- `arith_hypot` of finite bits, each from `2 ^ -511` to `2 ^ 510` in size, lies within `2 ^ -49` of the real length,
times the real length. Its bits are finite and below `2 ^ 64`. -/
theorem hypot_bound (a d : Nat) (fa : binary64.finite a = true) (fd : binary64.finite d = true)
    (alo : (2 : ℝ) ^ (-511 : ℤ) ≤ |(binary64.value a : ℝ)|)
    (ahi : |(binary64.value a : ℝ)| ≤ (2 : ℝ) ^ (510 : ℤ))
    (dlo : (2 : ℝ) ^ (-511 : ℤ) ≤ |(binary64.value d : ℝ)|)
    (dhi : |(binary64.value d : ℝ)| ≤ (2 : ℝ) ^ (510 : ℤ)) :
    binary64.finite (Functions.hypot a d) = true ∧ Functions.hypot a d < 2 ^ 64 ∧
      |(binary64.value (Functions.hypot a d) : ℝ) -
          Real.sqrt ((binary64.value a : ℝ) ^ 2 + (binary64.value d : ℝ) ^ 2)| ≤
        (2 : ℝ) ^ (-49 : ℤ) * Real.sqrt ((binary64.value a : ℝ) ^ 2 + (binary64.value d : ℝ) ^ 2) := by
  unfold Functions.hypot
  rw [sq, sq]
  obtain ⟨A1, A2⟩ := square_range _ alo ahi
  obtain ⟨D1, D2⟩ := square_range _ dlo dhi
  have e3 : (2 : ℝ) ^ (1023 : ℤ) = 8 * 2 ^ (1020 : ℤ) := by
    rw [show (1023 : ℤ) = 3 + 1020 by norm_num, zpow_add₀ (by norm_num)]
    norm_num
  have L0 : (0 : ℝ) < 2 ^ (-1022 : ℤ) := by positivity
  have M0 : (0 : ℝ) < 2 ^ (1020 : ℤ) := by positivity
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have A0 : 0 ≤ (binary64.value a : ℝ) * (binary64.value a : ℝ) := mul_self_nonneg _
  have D0 : 0 ≤ (binary64.value d : ℝ) * (binary64.value d : ℝ) := mul_self_nonneg _
  obtain ⟨pf, -, pe⟩ := mul_real a a fa fa (by rw [abs_of_nonneg A0]; exact A1)
    (by rw [abs_of_nonneg A0, e3]; generalize (2 : ℝ) ^ (1020 : ℤ) = M at A2 M0 ⊢; linarith)
  obtain ⟨qf, -, qe⟩ := mul_real d d fd fd (by rw [abs_of_nonneg D0]; exact D1)
    (by rw [abs_of_nonneg D0, e3]; generalize (2 : ℝ) ^ (1020 : ℤ) = M at D2 M0 ⊢; linarith)
  rw [abs_of_nonneg A0, u] at pe
  rw [abs_of_nonneg D0, u] at qe
  generalize hp : Functions.mul a a = p at pf pe ⊢
  generalize hq : Functions.mul d d = q at qf qe ⊢
  generalize (binary64.value a : ℝ) * (binary64.value a : ℝ) = A at A0 A1 A2 pe ⊢
  generalize (binary64.value d : ℝ) * (binary64.value d : ℝ) = D at D0 D1 D2 qe ⊢
  obtain ⟨p1, p2⟩ := abs_le.mp pe
  obtain ⟨q1, q2⟩ := abs_le.mp qe
  -- the sum of the two rounded squares
  have T0 : 0 < (binary64.value p : ℝ) + (binary64.value q : ℝ) := by linarith
  obtain ⟨sf, sb, se⟩ := add_real p q pf qf (by rw [abs_of_pos T0]; linarith)
    (by
      rw [abs_of_pos T0, e3]
      generalize (2 : ℝ) ^ (1020 : ℤ) = M at A2 D2 M0 ⊢
      linarith)
  rw [abs_of_pos T0, u] at se
  generalize hs : Functions.add p q = s at sf sb se ⊢
  obtain ⟨s1, s2⟩ := abs_le.mp se
  generalize (binary64.value p : ℝ) = P at T0 p1 p2 s1 s2
  generalize (binary64.value q : ℝ) = Q at T0 q1 q2 s1 s2
  have Spos : (0 : ℝ) < (binary64.value s : ℝ) := by nlinarith
  obtain ⟨hf, hb, he⟩ := root_bound s sb sf (by exact_mod_cast Spos)
  -- the sum lies from `(1 - u) ^ 2` to `(1 + u) ^ 2` times the exact sum
  generalize (binary64.value s : ℝ) = S at Spos s1 s2 he
  have k : (0 : ℝ) ≤ 1 / 2 ^ 53 := by norm_num
  have T1 : (1 - 1 / 2 ^ 53) * (A + D) ≤ P + Q := by linarith
  have T2 : P + Q ≤ (1 + 1 / 2 ^ 53) * (A + D) := by linarith
  have S1 : (1 - 1 / 2 ^ 53) * (P + Q) ≤ S := by linarith
  have S2 : S ≤ (1 + 1 / 2 ^ 53) * (P + Q) := by linarith
  have W1 : (1 - 1 / 2 ^ 53) ^ 2 * (A + D) ≤ S := by
    calc (1 - 1 / 2 ^ 53) ^ 2 * (A + D) = (1 - 1 / 2 ^ 53) * ((1 - 1 / 2 ^ 53) * (A + D)) := by ring
      _ ≤ (1 - 1 / 2 ^ 53) * (P + Q) := mul_le_mul_of_nonneg_left T1 (by norm_num)
      _ ≤ S := S1
  have W2 : S ≤ (1 + 1 / 2 ^ 53) ^ 2 * (A + D) := by
    calc S ≤ (1 + 1 / 2 ^ 53) * (P + Q) := S2
      _ ≤ (1 + 1 / 2 ^ 53) * ((1 + 1 / 2 ^ 53) * (A + D)) := mul_le_mul_of_nonneg_left T2 (by norm_num)
      _ = (1 + 1 / 2 ^ 53) ^ 2 * (A + D) := by ring
  have near := sqrt_near (A + D) S (1 / 2 ^ 53) k (by norm_num) W1 W2
  -- the root of the rounded sum, then the root of the exact sum
  refine ⟨hf, hb, ?_⟩
  have r0 := Real.sqrt_nonneg (A + D)
  obtain ⟨n1, n2⟩ := abs_le.mp near
  obtain ⟨h1, h2⟩ := abs_le.mp he
  rw [show (2 : ℝ) ^ (-50 : ℤ) = 1 / 2 ^ 50 by norm_num] at h1 h2
  rw [show (2 : ℝ) ^ (-49 : ℤ) = 1 / 2 ^ 49 by norm_num, abs_le]
  generalize Real.sqrt S = R at h1 h2 n1 n2
  generalize Real.sqrt (A + D) = r at r0 n1 n2 ⊢
  constructor <;> linarith

end Arith.HypotBound
