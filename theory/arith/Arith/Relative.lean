import Arith.Remainder

/-!
# arith, the relative error of a rounding

In the normal range, `round` of a rational lies within `2 ^ -53` of it, times its size. The theorems of the functions
that a series or a Newton step gives take each rounding in this form.

- `quantum_normal`. At a size from `2 ^ -1022`, the step is at most the size times `2 ^ -52`.
- `rel_round`. `round` of a rational from `2 ^ -1022` to the greatest finite double in size lies within the size times
  `2 ^ -53` of it.
-/

namespace Arith.Relative

open Arith Arith.Exact Arith.Near Arith.Remainder

/-- At a size `a` from `2 ^ -1022`, the step `2 ^ quantum a` is at most `a * 2 ^ -52`. -/
theorem quantum_normal (a : Rat) (low : pow2 (-1022) ≤ a) : pow2 (quantum a) ≤ a * pow2 (-52) := by
  have apos : 0 < a := rat_lt_of_lt_of_le (pow2_pos (-1022)) low
  obtain ⟨b1, b2⟩ := floorLog2_bounds a apos
  have fl : -1022 ≤ floorLog2 a := by
    apply Int.not_lt.mp
    intro h
    have := pow2_le_pow2 (show floorLog2 a + 1 ≤ -1022 by omega)
    exact absurd (rat_lt_of_lt_of_le b2 this) (Rat.not_lt.mpr low)
  unfold quantum
  rw [Int.max_eq_left (by omega), show floorLog2 a - 52 = floorLog2 a + -52 by omega, pow2_add]
  exact Rat.mul_le_mul_of_nonneg_right b1 (Rat.le_of_lt (pow2_pos (-52)))

/-- `round` of a rational `q` from `2 ^ -1022` to the greatest finite double in size lies within
`magnitude q * 2 ^ -53` of it. Its bits are finite and below `2 ^ 64`. -/
theorem rel_round (q : Rat) (low : pow2 (-1022) ≤ magnitude q) (big : magnitude q ≤ greatest) :
    pow2 53 * (binary64.value (binary64.round q) - q) ≤ magnitude q ∧
      pow2 53 * (q - binary64.value (binary64.round q)) ≤ magnitude q ∧
      binary64.finite (binary64.round q) = true ∧ binary64.round q < 2 ^ 64 := by
  have Mpos : 0 < magnitude q := rat_lt_of_lt_of_le (pow2_pos (-1022)) low
  have hq : q ≠ 0 := by
    intro z
    rw [z] at Mpos
    unfold magnitude at Mpos
    exact absurd Mpos (by decide)
  obtain ⟨f, b, -⟩ := round_near q hq big
  obtain ⟨n1, n2⟩ := near_abs q hq big
  have qn := quantum_normal (magnitude q) low
  generalize pow2 (quantum (magnitude q)) = R at n1 n2 qn
  generalize binary64.value (binary64.round q) = r at n1 n2 ⊢
  have p53 := pow2_pos 53
  have unit : pow2 53 * pow2 (-52) = 2 := by rw [← pow2_add]; exact pow2_one
  have s := Rat.mul_le_mul_of_nonneg_left qn (Rat.le_of_lt p53)
  have u2 : pow2 53 * (magnitude q * pow2 (-52)) = 2 * magnitude q := by
    rw [← Rat.mul_assoc, Rat.mul_comm (pow2 53) (magnitude q), Rat.mul_assoc, unit, Rat.mul_comm]
  rw [u2] at s
  have t1 := Rat.mul_le_mul_of_nonneg_left n1 (Rat.le_of_lt p53)
  have t2 := Rat.mul_le_mul_of_nonneg_left n2 (Rat.le_of_lt p53)
  refine ⟨?_, ?_, f, b⟩ <;> grind

/-- The product of two finite values, from `2 ^ -1022` to the greatest finite double in size, lies within its size
times `2 ^ -53` of the exact product. Its bits are finite and below `2 ^ 64`. -/
theorem mul_rel (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true)
    (low : pow2 (-1022) ≤ magnitude (binary64.value x * binary64.value y))
    (big : magnitude (binary64.value x * binary64.value y) ≤ greatest) :
    pow2 53 * (binary64.value (binary64.mul x y) - binary64.value x * binary64.value y) ≤
        magnitude (binary64.value x * binary64.value y) ∧
      pow2 53 * (binary64.value x * binary64.value y - binary64.value (binary64.mul x y)) ≤
        magnitude (binary64.value x * binary64.value y) ∧
      binary64.finite (binary64.mul x y) = true ∧ binary64.mul x y < 2 ^ 64 := by
  obtain ⟨val, fin_of⟩ := Split.mul_round x y hx hy
  obtain ⟨a, b, f, bd⟩ := rel_round _ low big
  rw [val]
  exact ⟨a, b, fin_of f bd⟩

/-- The sum of two finite values, from `2 ^ -1022` to the greatest finite double in size, lies within its size times
`2 ^ -53` of the exact sum. Its bits are finite and below `2 ^ 64`. -/
theorem add_rel (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true)
    (low : pow2 (-1022) ≤ magnitude (binary64.value x + binary64.value y))
    (big : magnitude (binary64.value x + binary64.value y) ≤ greatest) :
    pow2 53 * (binary64.value (binary64.add x y) - (binary64.value x + binary64.value y)) ≤
        magnitude (binary64.value x + binary64.value y) ∧
      pow2 53 * (binary64.value x + binary64.value y - binary64.value (binary64.add x y)) ≤
        magnitude (binary64.value x + binary64.value y) ∧
      binary64.finite (binary64.add x y) = true ∧ binary64.add x y < 2 ^ 64 := by
  obtain ⟨val, fin_of⟩ := Split.add_round x y hx hy
  obtain ⟨a, b, f, bd⟩ := rel_round _ low big
  rw [val]
  exact ⟨a, b, fin_of f bd⟩

/-- The difference of two finite values, from `2 ^ -1022` to the greatest finite double in size, lies within its size
times `2 ^ -53` of the exact difference. Its bits are finite and below `2 ^ 64`. -/
theorem sub_rel (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true) (hy64 : y < 2 ^ 64)
    (low : pow2 (-1022) ≤ magnitude (binary64.value x - binary64.value y))
    (big : magnitude (binary64.value x - binary64.value y) ≤ greatest) :
    pow2 53 * (binary64.value (binary64.sub x y) - (binary64.value x - binary64.value y)) ≤
        magnitude (binary64.value x - binary64.value y) ∧
      pow2 53 * (binary64.value x - binary64.value y - binary64.value (binary64.sub x y)) ≤
        magnitude (binary64.value x - binary64.value y) ∧
      binary64.finite (binary64.sub x y) = true ∧ binary64.sub x y < 2 ^ 64 := by
  obtain ⟨val, fin_of⟩ := Split.sub_round x y hx hy hy64
  obtain ⟨a, b, f, bd⟩ := rel_round _ low big
  rw [val]
  exact ⟨a, b, fin_of f bd⟩

/-- The quotient of two finite values lies within its size times `2 ^ -53` of the exact quotient. The divisor is other
than 0, and the quotient lies from `2 ^ -1022` to the greatest finite double in size. Its bits are finite and below
`2 ^ 64`. -/
theorem div_rel (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true)
    (hz : binary64.value y ≠ 0)
    (low : pow2 (-1022) ≤ magnitude (binary64.value x / binary64.value y))
    (big : magnitude (binary64.value x / binary64.value y) ≤ greatest) :
    pow2 53 * (binary64.value (binary64.div x y) - binary64.value x / binary64.value y) ≤
        magnitude (binary64.value x / binary64.value y) ∧
      pow2 53 * (binary64.value x / binary64.value y - binary64.value (binary64.div x y)) ≤
        magnitude (binary64.value x / binary64.value y) ∧
      binary64.finite (binary64.div x y) = true ∧ binary64.div x y < 2 ^ 64 := by
  have notZero : binary64.isZero y = false := by
    cases h : binary64.isZero y
    · rfl
    · exact absurd (zero_value y h) hz
  obtain ⟨val, fin_of⟩ := div_round x y hx hy notZero
  obtain ⟨a, b, f, bd⟩ := rel_round _ low big
  rw [val]
  exact ⟨a, b, fin_of f bd⟩

end Arith.Relative
