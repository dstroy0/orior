import Arith.Floor

/-!
# arith, the least, the greatest and the clamp of doubles

`arith_min` gives `b` where `b < a`, and `a` in each other case. `arith_max` gives `b` where `b > a`, and `a` in each
other case. `arith_clamp` is the least of `most` and the greatest of `value` and `least`.

- `minimum_value`, `maximum_value`. On finite values, the least and the greatest of the two values.
- `clamp_between`. On finite values with `least` at most `most`, the clamp lies from `least` to `most`, and it is the
  value where the value lies there already.
- `clamp_nan`. A NaN value comes back as it is, as `arith.h` states.
-/

namespace Arith.MinMax

open Arith Arith.Floor Arith.Functions

theorem minimum_value (a b : Nat) (ha : binary64.finite a = true) (hb : binary64.finite b = true) :
    binary64.value (minimum a b) = if binary64.value b < binary64.value a then binary64.value b
      else binary64.value a := by
  unfold minimum Functions.lt
  rw [lt_finite b a hb ha]
  by_cases h : binary64.value b < binary64.value a <;> simp [h]

theorem maximum_value (a b : Nat) (ha : binary64.finite a = true) (hb : binary64.finite b = true) :
    binary64.value (maximum a b) = if binary64.value a < binary64.value b then binary64.value b
      else binary64.value a := by
  unfold maximum Functions.gt Format.gt
  rw [lt_finite a b ha hb]
  by_cases h : binary64.value a < binary64.value b <;> simp [h]

/-- `minimum` and `maximum` of finite bits give finite bits: one of the two they take. -/
theorem minimum_finite (a b : Nat) (ha : binary64.finite a = true) (hb : binary64.finite b = true) :
    binary64.finite (minimum a b) = true := by
  unfold minimum
  split <;> assumption

theorem maximum_finite (a b : Nat) (ha : binary64.finite a = true) (hb : binary64.finite b = true) :
    binary64.finite (maximum a b) = true := by
  unfold maximum
  split <;> assumption

/-- On finite values with `least` at most `most`, the clamp lies from `least` to `most`. Where the value lies there
already, the clamp is the value. -/
theorem clamp_between (v least most : Nat) (hv : binary64.finite v = true) (hl : binary64.finite least = true)
    (hm : binary64.finite most = true) (order : binary64.value least ≤ binary64.value most) :
    binary64.value least ≤ binary64.value (clamp v least most) ∧
      binary64.value (clamp v least most) ≤ binary64.value most ∧
      (binary64.value least ≤ binary64.value v → binary64.value v ≤ binary64.value most →
        binary64.value (clamp v least most) = binary64.value v) := by
  unfold clamp
  have inner := maximum_value v least hv hl
  have outer := minimum_value (maximum v least) most (maximum_finite v least hv hl) hm
  rw [outer, inner]
  by_cases h1 : binary64.value v < binary64.value least <;>
    by_cases h2 : binary64.value most < binary64.value least <;>
    by_cases h3 : binary64.value most < binary64.value v <;> simp only [h1, h2, h3, ↓reduceIte] <;> grind

/-- A NaN value comes back from the clamp as it is, whatever the bounds. -/
theorem clamp_nan (v least most : Nat) (h : binary64.isNaN v = true) : clamp v least most = v := by
  unfold clamp minimum maximum Functions.lt Functions.gt Format.gt Format.lt
  simp [h]

end Arith.MinMax
