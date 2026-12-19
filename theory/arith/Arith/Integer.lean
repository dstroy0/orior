import Arith.Round

/-!
# arith, the whole values as integers of 64 bits

`arith_floor_whole`, `arith_ceil_whole` and `arith_round_whole` convert the floor, the ceiling and the nearest whole
value to a `long long`. The C defines this conversion only where the whole value lies from `-2 ^ 63` to below
`2 ^ 63`. The theorems here show that, in that range, each function gives the exact integer.

- `truncate_int`. The whole part toward 0 of a value that is an integer is that integer.
- `toLong_int`. The conversion to `long long` of finite bits whose value is an integer in range is that integer.
- `floorWhole_value`, `ceilWhole_value`, `roundWhole_value`. Each of the three gives its whole value as an integer.
-/

namespace Arith.Integer

open Arith Arith.Exact Arith.Floor Arith.Round Arith.Functions

/-- The whole part toward 0 of a value that is the integer `k` is `k`. -/
theorem truncate_int (y : Nat) (k : Int) (hv : binary64.value y = (k : Rat)) : binary64.truncate y = k := by
  unfold Format.truncate
  simp only [hv]
  by_cases neg : (k : Rat) < 0
  · rw [ite_eq_left neg, ← Rat.intCast_neg, Rat.floor_intCast, Int.neg_neg]
  · rw [ite_eq_right neg, Rat.floor_intCast]

/-- The conversion to `long long` of finite bits whose value is the integer `k`, from `-2 ^ 63` to below `2 ^ 63`,
is `k`. -/
theorem toLong_int (y : Nat) (k : Int) (fin : binary64.finite y = true) (hv : binary64.value y = (k : Rat))
    (low : -(2 ^ 63) ≤ k) (high : k < 2 ^ 63) : toLong y = k := by
  unfold Functions.toLong Functions.toSigned
  have range : -(2 ^ (64 - 1) : Int) ≤ k ∧ k < 2 ^ (64 - 1) := ⟨low, high⟩
  simp only [fin, ↓reduceIte, truncate_int y k hv]
  exact ite_eq_left range

/-- `arith_floor_whole` of finite bits gives the floor of the value, where the floor lies in the range of
`long long`. -/
theorem floorWhole_value (x : Nat) (hx : x < 2 ^ 64) (hfin : binary64.finite x = true)
    (low : -(2 ^ 63) ≤ (binary64.value x).floor) (high : (binary64.value x).floor < 2 ^ 63) :
    floorWhole x = (binary64.value x).floor := by
  obtain ⟨ffin, fval⟩ := floor_value x hx hfin
  exact toLong_int (floor x) _ ffin fval low high

/-- `arith_ceil_whole` of finite bits gives the ceiling of the value, where the ceiling lies in the range of
`long long`. -/
theorem ceilWhole_value (x : Nat) (hx : x < 2 ^ 64) (hfin : binary64.finite x = true)
    (low : -(2 ^ 63) ≤ -((-binary64.value x).floor)) (high : -((-binary64.value x).floor) < 2 ^ 63) :
    ceilWhole x = -((-binary64.value x).floor) := by
  obtain ⟨cfin, cval⟩ := ceil_value x hx hfin
  exact toLong_int (ceil x) _ cfin cval low high

/-- `arith_round_whole` of finite bits gives the nearest whole value, with a tie away from 0, where it lies in the
range of `long long`. -/
theorem roundWhole_value (x : Nat) (hx : x < 2 ^ 64) (hfin : binary64.finite x = true)
    (low : -(2 ^ 63) ≤ nearest (binary64.value x) (binary64.truncate x))
    (high : nearest (binary64.value x) (binary64.truncate x) < 2 ^ 63) :
    roundWhole x = nearest (binary64.value x) (binary64.truncate x) := by
  obtain ⟨rfin, rval⟩ := round_value x hx hfin
  exact toLong_int (round x) _ rfin rval low high

end Arith.Integer
