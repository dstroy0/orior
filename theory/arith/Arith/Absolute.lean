import Arith.CbrtBound

/-!
# arith, the error of a rounding at each size

`Relative.lean` bounds a rounding in the normal range. Below `2 ^ -1022` the step of a double stays at `2 ^ -1074`.
A rounding there lies within `2 ^ -1075` of the exact value. The theorems here join the two bounds. A series of the
functions takes each step in this form, where a term can fall below the normal range.

- `abs_round`. `round` of a rational, at most the greatest finite double in size, lies within its size times
  `2 ^ -53`, plus `2 ^ -1075`, of it.
- `big_ok`. A rational at most `2 ^ 1023` in size is at most the greatest finite double.
- `mul_abs`, `add_abs`, `sub_abs`, `div_abs`. The four operations on finite bits, with a result at most `2 ^ 1023`
  in size, in that form.
- `rel_or_zero`, `mul_rel0`, `add_rel0`, `div_rel0`. `round` and three operations, with a result that is 0 or from
  `2 ^ -1022` to `2 ^ 1023` in size, lie within its size times `2 ^ -53` of it.
- `lit_value`. A decimal from `2 ^ k` to below `2 ^ (k + 1)`, within less than half a step of `n * 2 ^ (k - 52)`,
  gives finite bits of the value `n * 2 ^ (k - 52)`.
-/

namespace Arith.Absolute

open Arith Arith.Exact Arith.Near Arith.Real

/-- A rational at most `2 ^ 1023` in size, as a real, is at most the greatest finite double. -/
theorem big_ok (q : Rat) (hi : |(q : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ)) : magnitude q ≤ greatest := by
  have h : ((magnitude q : Rat) : ℝ) ≤ ((pow2 1023 : Rat) : ℝ) := by
    rw [pow2_real, magnitude_real]
    exact hi
  exact Rat.le_trans (by exact_mod_cast h) pow1023_le

/-- `round` of a rational `q`, at most the greatest finite double in size, lies within `|q| * 2 ^ -53 + 2 ^ -1075`
of `q`. Its bits are finite and below `2 ^ 64`. -/
theorem abs_round (q : Rat) (big : magnitude q ≤ greatest) :
    binary64.finite (binary64.round q) = true ∧ binary64.round q < 2 ^ 64 ∧
      |(binary64.value (binary64.round q) : ℝ) - (q : ℝ)| ≤
        |(q : ℝ)| * (2 : ℝ) ^ (-53 : ℤ) + (2 : ℝ) ^ (-1075 : ℤ) := by
  have t0 : (0 : ℝ) < (2 : ℝ) ^ (-1075 : ℤ) := by positivity
  have u0 : (0 : ℝ) ≤ |(q : ℝ)| * (2 : ℝ) ^ (-53 : ℤ) := by positivity
  by_cases hq : q = 0
  · have r0 : binary64.round q = binary64.zero false := by
      unfold Format.round
      exact ite_eq_left hq
    obtain ⟨zf, zv, zb⟩ := Round.zero_facts false
    rw [r0, zv, hq]
    refine ⟨zf, zb, ?_⟩
    simp only [Rat.cast_zero, sub_zero, abs_zero, zero_mul, zero_add]
    exact t0.le
  obtain ⟨f, b, -⟩ := round_near q hq big
  refine ⟨f, b, ?_⟩
  by_cases low : pow2 (-1022) ≤ magnitude q
  · obtain ⟨r1, r2, -⟩ := Relative.rel_round q low big
    have h := rel_real _ _ r1 r2
    linarith
  · have mpos := magnitude_pos q hq
    obtain ⟨lo, -⟩ := floorLog2_bounds (magnitude q) mpos
    have fl : floorLog2 (magnitude q) < -1022 :=
      pow2_lt_iff.mp (rat_lt_of_le_of_lt lo (Rat.not_le.mp low))
    have Q : quantum (magnitude q) = -1074 := by
      unfold quantum
      omega
    obtain ⟨n1, n2⟩ := Remainder.near_abs q hq big
    rw [Q] at n1 n2
    have c1 : ((2 * (binary64.value (binary64.round q) - q) : Rat) : ℝ) ≤ ((pow2 (-1074) : Rat) : ℝ) := by
      exact_mod_cast n1
    have c2 : ((2 * (q - binary64.value (binary64.round q)) : Rat) : ℝ) ≤ ((pow2 (-1074) : Rat) : ℝ) := by
      exact_mod_cast n2
    push_cast at c1 c2
    rw [pow2_real] at c1 c2
    have e : (2 : ℝ) ^ (-1074 : ℤ) = 2 * 2 ^ (-1075 : ℤ) := by
      rw [show (-1074 : ℤ) = 1 + -1075 by norm_num, zpow_add₀ (by norm_num), zpow_one]
    rw [e] at c1 c2
    rw [abs_le]
    constructor <;> linarith

/-- The product of finite bits, at most `2 ^ 1023` in size, lies within its size times `2 ^ -53`, plus `2 ^ -1075`,
of the exact product. -/
theorem mul_abs (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true)
    (hi : |(binary64.value x : ℝ) * (binary64.value y : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ)) :
    binary64.finite (Functions.mul x y) = true ∧ Functions.mul x y < 2 ^ 64 ∧
      |(binary64.value (Functions.mul x y) : ℝ) - (binary64.value x : ℝ) * (binary64.value y : ℝ)| ≤
        |(binary64.value x : ℝ) * (binary64.value y : ℝ)| * (2 : ℝ) ^ (-53 : ℤ) +
          (2 : ℝ) ^ (-1075 : ℤ) := by
  have c : ((binary64.value x * binary64.value y : Rat) : ℝ) =
      (binary64.value x : ℝ) * (binary64.value y : ℝ) := by
    push_cast
    rfl
  obtain ⟨val, fin_of⟩ := Split.mul_round x y hx hy
  obtain ⟨f, b, h⟩ := abs_round _ (big_ok _ (by rw [c]; exact hi))
  rw [c] at h
  unfold Functions.mul
  rw [val]
  exact ⟨(fin_of f b).1, (fin_of f b).2, h⟩

/-- The sum of finite bits, at most `2 ^ 1023` in size, lies within its size times `2 ^ -53`, plus `2 ^ -1075`, of
the exact sum. -/
theorem add_abs (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true)
    (hi : |(binary64.value x : ℝ) + (binary64.value y : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ)) :
    binary64.finite (Functions.add x y) = true ∧ Functions.add x y < 2 ^ 64 ∧
      |(binary64.value (Functions.add x y) : ℝ) - ((binary64.value x : ℝ) + (binary64.value y : ℝ))| ≤
        |(binary64.value x : ℝ) + (binary64.value y : ℝ)| * (2 : ℝ) ^ (-53 : ℤ) +
          (2 : ℝ) ^ (-1075 : ℤ) := by
  have c : ((binary64.value x + binary64.value y : Rat) : ℝ) =
      (binary64.value x : ℝ) + (binary64.value y : ℝ) := by
    push_cast
    rfl
  obtain ⟨val, fin_of⟩ := Split.add_round x y hx hy
  obtain ⟨f, b, h⟩ := abs_round _ (big_ok _ (by rw [c]; exact hi))
  rw [c] at h
  unfold Functions.add
  rw [val]
  exact ⟨(fin_of f b).1, (fin_of f b).2, h⟩

/-- The difference of finite bits, at most `2 ^ 1023` in size, lies within its size times `2 ^ -53`, plus
`2 ^ -1075`, of the exact difference. -/
theorem sub_abs (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true) (hy64 : y < 2 ^ 64)
    (hi : |(binary64.value x : ℝ) - (binary64.value y : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ)) :
    binary64.finite (Functions.sub x y) = true ∧ Functions.sub x y < 2 ^ 64 ∧
      |(binary64.value (Functions.sub x y) : ℝ) - ((binary64.value x : ℝ) - (binary64.value y : ℝ))| ≤
        |(binary64.value x : ℝ) - (binary64.value y : ℝ)| * (2 : ℝ) ^ (-53 : ℤ) +
          (2 : ℝ) ^ (-1075 : ℤ) := by
  have c : ((binary64.value x - binary64.value y : Rat) : ℝ) =
      (binary64.value x : ℝ) - (binary64.value y : ℝ) := by
    push_cast
    rfl
  obtain ⟨val, fin_of⟩ := Split.sub_round x y hx hy hy64
  obtain ⟨f, b, h⟩ := abs_round _ (big_ok _ (by rw [c]; exact hi))
  rw [c] at h
  unfold Functions.sub
  rw [val]
  exact ⟨(fin_of f b).1, (fin_of f b).2, h⟩

/-- The quotient of finite bits by a value other than 0, at most `2 ^ 1023` in size, lies within its size times
`2 ^ -53`, plus `2 ^ -1075`, of the exact quotient. -/
theorem div_abs (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true)
    (hz : binary64.value y ≠ 0)
    (hi : |(binary64.value x : ℝ) / (binary64.value y : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ)) :
    binary64.finite (Functions.div x y) = true ∧ Functions.div x y < 2 ^ 64 ∧
      |(binary64.value (Functions.div x y) : ℝ) - (binary64.value x : ℝ) / (binary64.value y : ℝ)| ≤
        |(binary64.value x : ℝ) / (binary64.value y : ℝ)| * (2 : ℝ) ^ (-53 : ℤ) +
          (2 : ℝ) ^ (-1075 : ℤ) := by
  have c : ((binary64.value x / binary64.value y : Rat) : ℝ) =
      (binary64.value x : ℝ) / (binary64.value y : ℝ) := by
    push_cast
    rfl
  have notZero : binary64.isZero y = false := by
    cases h : binary64.isZero y
    · rfl
    · exact absurd (Remainder.zero_value y h) hz
  obtain ⟨val, fin_of⟩ := Remainder.div_round x y hx hy notZero
  obtain ⟨f, b, h⟩ := abs_round _ (big_ok _ (by rw [c]; exact hi))
  rw [c] at h
  unfold Functions.div
  rw [val]
  exact ⟨(fin_of f b).1, (fin_of f b).2, h⟩

/-- `round` of a rational that is 0, or from `2 ^ -1022` to `2 ^ 1023` in size, lies within its size times
`2 ^ -53` of it. Its bits are finite and below `2 ^ 64`. -/
theorem rel_or_zero (q : Rat) (lo : q = 0 ∨ (2 : ℝ) ^ (-1022 : ℤ) ≤ |(q : ℝ)|)
    (hi : |(q : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ)) :
    binary64.finite (binary64.round q) = true ∧ binary64.round q < 2 ^ 64 ∧
      |(binary64.value (binary64.round q) : ℝ) - (q : ℝ)| ≤ |(q : ℝ)| * (2 : ℝ) ^ (-53 : ℤ) := by
  rcases lo with h0 | hlo
  · have r0 : binary64.round q = binary64.zero false := by
      unfold Format.round
      exact ite_eq_left h0
    obtain ⟨zf, zv, zb⟩ := Round.zero_facts false
    rw [r0, zv, h0]
    exact ⟨zf, zb, by simp⟩
  · obtain ⟨g1, g2⟩ := RootBound.range_ok q hlo hi
    obtain ⟨a, b, f, bd⟩ := Relative.rel_round q g1 g2
    exact ⟨f, bd, rel_real _ _ a b⟩

/-- The product of finite bits, 0 or from `2 ^ -1022` to `2 ^ 1023` in size, lies within its size times `2 ^ -53` of
the exact product. -/
theorem mul_rel0 (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true)
    (lo : (binary64.value x : ℝ) * (binary64.value y : ℝ) = 0 ∨
      (2 : ℝ) ^ (-1022 : ℤ) ≤ |(binary64.value x : ℝ) * (binary64.value y : ℝ)|)
    (hi : |(binary64.value x : ℝ) * (binary64.value y : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ)) :
    binary64.finite (Functions.mul x y) = true ∧ Functions.mul x y < 2 ^ 64 ∧
      |(binary64.value (Functions.mul x y) : ℝ) - (binary64.value x : ℝ) * (binary64.value y : ℝ)| ≤
        |(binary64.value x : ℝ) * (binary64.value y : ℝ)| * (2 : ℝ) ^ (-53 : ℤ) := by
  have c : ((binary64.value x * binary64.value y : Rat) : ℝ) =
      (binary64.value x : ℝ) * (binary64.value y : ℝ) := by
    push_cast
    rfl
  obtain ⟨val, fin_of⟩ := Split.mul_round x y hx hy
  obtain ⟨f, b, h⟩ := rel_or_zero _ (by rw [c]; exact_mod_cast lo) (by rw [c]; exact hi)
  rw [c] at h
  unfold Functions.mul
  rw [val]
  exact ⟨(fin_of f b).1, (fin_of f b).2, h⟩

/-- The sum of finite bits, 0 or from `2 ^ -1022` to `2 ^ 1023` in size, lies within its size times `2 ^ -53` of the
exact sum. -/
theorem add_rel0 (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true)
    (lo : (binary64.value x : ℝ) + (binary64.value y : ℝ) = 0 ∨
      (2 : ℝ) ^ (-1022 : ℤ) ≤ |(binary64.value x : ℝ) + (binary64.value y : ℝ)|)
    (hi : |(binary64.value x : ℝ) + (binary64.value y : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ)) :
    binary64.finite (Functions.add x y) = true ∧ Functions.add x y < 2 ^ 64 ∧
      |(binary64.value (Functions.add x y) : ℝ) - ((binary64.value x : ℝ) + (binary64.value y : ℝ))| ≤
        |(binary64.value x : ℝ) + (binary64.value y : ℝ)| * (2 : ℝ) ^ (-53 : ℤ) := by
  have c : ((binary64.value x + binary64.value y : Rat) : ℝ) =
      (binary64.value x : ℝ) + (binary64.value y : ℝ) := by
    push_cast
    rfl
  obtain ⟨val, fin_of⟩ := Split.add_round x y hx hy
  obtain ⟨f, b, h⟩ := rel_or_zero _ (by rw [c]; exact_mod_cast lo) (by rw [c]; exact hi)
  rw [c] at h
  unfold Functions.add
  rw [val]
  exact ⟨(fin_of f b).1, (fin_of f b).2, h⟩

/-- The quotient of finite bits by a value other than 0, 0 or from `2 ^ -1022` to `2 ^ 1023` in size, lies within
its size times `2 ^ -53` of the exact quotient. -/
theorem div_rel0 (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true)
    (hz : binary64.value y ≠ 0)
    (lo : (binary64.value x : ℝ) / (binary64.value y : ℝ) = 0 ∨
      (2 : ℝ) ^ (-1022 : ℤ) ≤ |(binary64.value x : ℝ) / (binary64.value y : ℝ)|)
    (hi : |(binary64.value x : ℝ) / (binary64.value y : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ)) :
    binary64.finite (Functions.div x y) = true ∧ Functions.div x y < 2 ^ 64 ∧
      |(binary64.value (Functions.div x y) : ℝ) - (binary64.value x : ℝ) / (binary64.value y : ℝ)| ≤
        |(binary64.value x : ℝ) / (binary64.value y : ℝ)| * (2 : ℝ) ^ (-53 : ℤ) := by
  have c : ((binary64.value x / binary64.value y : Rat) : ℝ) =
      (binary64.value x : ℝ) / (binary64.value y : ℝ) := by
    push_cast
    rfl
  have notZero : binary64.isZero y = false := by
    cases h : binary64.isZero y
    · rfl
    · exact absurd (Remainder.zero_value y h) hz
  obtain ⟨val, fin_of⟩ := Remainder.div_round x y hx hy notZero
  obtain ⟨f, b, h⟩ := rel_or_zero _ (by rw [c]; exact_mod_cast lo) (by rw [c]; exact hi)
  rw [c] at h
  unfold Functions.div
  rw [val]
  exact ⟨(fin_of f b).1, (fin_of f b).2, h⟩

/-- A decimal `q` from `2 ^ k` to below `2 ^ (k + 1)`, with `k` from -1022 to 1022, and within less than half a step
of `n * 2 ^ (k - 52)`, gives finite bits below `2 ^ 64`. Their value is `n * 2 ^ (k - 52)`. -/
theorem lit_value (q : Rat) (n : Nat) (k : Int) (lo : pow2 k ≤ q) (hi : q < pow2 (k + 1)) (low : -1022 ≤ k)
    (high : k ≤ 1022) (near1 : (n : Rat) - 1 / 2 < q * pow2 (52 - k))
    (near2 : q * pow2 (52 - k) < (n : Rat) + 1 / 2) :
    binary64.finite (Functions.lit q) = true ∧ Functions.lit q < 2 ^ 64 ∧
      binary64.value (Functions.lit q) = (n : Rat) * pow2 (k - 52) := by
  have qpos : 0 < q := rat_lt_of_lt_of_le (pow2_pos k) lo
  have hq : q ≠ 0 := fun z => absurd qpos (by rw [z]; decide)
  have notNeg : ¬ q < 0 := Rat.not_lt.mpr (Rat.le_of_lt qpos)
  have mq : magnitude q = q := by
    unfold magnitude
    exact ite_eq_right notNeg
  have big : magnitude q ≤ greatest := by
    rw [mq]
    exact Rat.le_trans (Rat.le_of_lt (rat_lt_of_lt_of_le hi (pow2_le_pow2 (show k + 1 ≤ 1023 by omega)))) pow1023_le
  obtain ⟨f, b, m, val, -, n1, n2⟩ := round_near q hq big
  obtain ⟨l1, l2⟩ := floorLog2_bounds q qpos
  have a1 := pow2_lt_iff.mp (rat_lt_of_le_of_lt lo l2)
  have a2 := pow2_lt_iff.mp (rat_lt_of_le_of_lt l1 hi)
  have Q : quantum q = k - 52 := by
    unfold quantum
    omega
  rw [mq, Q, show -(k - 52) = 52 - k by omega] at n1 n2
  rw [mq, Q] at val
  have h1 : (m : Rat) < n + 1 := by linarith
  have h2 : (n : Rat) < m + 1 := by linarith
  have c1 : m < n + 1 := by exact_mod_cast h1
  have c2 : n < m + 1 := by exact_mod_cast h2
  have mn : m = n := by omega
  unfold Functions.lit
  refine ⟨f, b, ?_⟩
  rw [val, mn, decide_eq_false notNeg]
  simp [signOf]

end Arith.Absolute
