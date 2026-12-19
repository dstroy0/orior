import Arith.MinMax
import Arith.RootWhole
import Arith.Scale
import Arith.Integer
import Arith.F32
import Arith.ArcBound

/-!
# arith, the tests of the hypotheses

Each theorem of `Pow2.lean`, `Exact.lean`, `Bits.lean`, `Whole.lean`, `Floor.lean`, `MinMax.lean`, `RootWhole.lean`,
`Round.lean`, `RoundEven.lean`, `Scale.lean`, `Integer.lean`, `Exact32.lean`, `F32.lean`, `Near.lean`, `Split.lean`,
`Product.lean`, `Remainder.lean`, `Relative.lean`, `Real.lean`, `RootBound.lean`, `HypotBound.lean`, `CbrtBound.lean`,
`Absolute.lean`, `ExpBound.lean`, `LogBound.lean`, `LogFamily.lean`, `PowBound.lean`, `ExpFamily.lean`,
`TrigBound.lean`, `AtanBound.lean` and `ArcBound.lean` holds under its hypotheses.
This file gives witnesses: values where all the hypotheses of a theorem hold at the same time. So no theorem holds only
because no value meets its hypotheses.

The witnesses of `round_exact` are its ends: the least subnormal, the greatest finite double, and 1. The witnesses of
`whole_value` are one double in each branch of `arith_whole`: 0.5 below the point, 2.5 with the point inside the
fraction, and `2 ^ 60` past it. The witnesses of `floor_value` and `ceil_value` are 2.5 and -2.5.

The witnesses of `round_value` are 2.5, -2.5 and 2.25, one in each branch of `arith_round`. The witnesses of
`roundEven_value` are 2.25, 2.75, 2.5 and 3.5, one in each branch of `arith_round_even`. The witnesses of
`frexp_value` are 1 and the least subnormal, one in each branch of `arith_frexp`. The witnesses of `ldexp_exact` are
the least subnormal by `2 ^ 2000` and 1 by `2 ^ -1074`, one through each loop of `arith_ldexp`. The witnesses of
`rootWhole_exact` are 0 and the greatest word.
-/

namespace Arith.Hypotheses

open Arith Arith.Exact Arith.Bits Arith.Whole Arith.Floor Arith.Round Arith.Scale Arith.Functions

/-! ## The power of two of a rational -/

/-- `floorLog2_bounds` takes a rational above 0. 3 is one, and 1 is one. -/
theorem floorLog2_witness : (0 : Rat) < 3 ∧ (0 : Rat) < 1 := ⟨by decide, by decide⟩

/-! ## The values that a double holds -/

/-- `encode_value` at the least subnormal, at the least normal, and at the greatest finite double. -/
theorem encode_witness :
    (1 < 2 ^ 53 ∧ -1074 ≤ (-1074 : Int) ∧ (-1074 : Int) ≤ 971 ∧ (2 ^ 52 ≤ 1 ∨ (-1074 : Int) = -1074)) ∧
      (2 ^ 52 < 2 ^ 53 ∧ -1074 ≤ (-1074 : Int) ∧ (-1074 : Int) ≤ 971 ∧
        (2 ^ 52 ≤ 2 ^ 52 ∨ (-1074 : Int) = -1074)) ∧
      (2 ^ 53 - 1 < 2 ^ 53 ∧ -1074 ≤ (971 : Int) ∧ (971 : Int) ≤ 971 ∧
        (2 ^ 52 ≤ 2 ^ 53 - 1 ∨ (971 : Int) = -1074)) := by
  decide

/-- `round_exact` at the least subnormal: the significand 1 at the power -1074. -/
theorem round_least :
    0 < 1 ∧ 1 < 2 ^ 53 ∧ -1074 ≤ (-1074 : Int) ∧ ((Nat.log2 1 : Nat) : Int) + -1074 ≤ 1023 := by
  decide

/-- `round_exact` at the greatest finite double: the significand `2 ^ 53 - 1` at the power 971. -/
theorem round_greatest :
    0 < 2 ^ 53 - 1 ∧ 2 ^ 53 - 1 < 2 ^ 53 ∧ -1074 ≤ (971 : Int) ∧
      ((Nat.log2 (2 ^ 53 - 1) : Nat) : Int) + 971 ≤ 1023 := by
  decide

/-- `round_exact` at 1: the significand 1 at the power 0. -/
theorem round_one : 0 < 1 ∧ 1 < 2 ^ 53 ∧ -1074 ≤ (0 : Int) ∧ ((Nat.log2 1 : Nat) : Int) + 0 ≤ 1023 := by
  decide

/-- The bits of `round_greatest`, as `arith.h` writes ARITH_F64_MAX. -/
theorem round_greatest_bits : binary64.encode false (2 ^ 53 - 1) 971 = 0x7FEFFFFFFFFFFFFF := by decide

/-! ## The bits of a double -/

/-- The bits of 0.5, of 2.5 and of `2 ^ 60`. -/
def half : Nat := 0x3FE0000000000000
def twoAndHalf : Nat := 0x4004000000000000
def twoTo60 : Nat := 0x43B0000000000000

/-- `decompose` and `whole_value` take bits below `2 ^ 64` of a finite value. Each witness is one. -/
theorem whole_witness :
    (half < 2 ^ 64 ∧ binary64.finite half = true) ∧
      (twoAndHalf < 2 ^ 64 ∧ binary64.finite twoAndHalf = true) ∧
      (twoTo60 < 2 ^ 64 ∧ binary64.finite twoTo60 = true) := by
  decide

/-- Each witness falls in its own branch of `arith_whole`: the exponent below 0, from 0 to 51, and at 52 or more. -/
theorem whole_branches : exponent half < 0 ∧ (0 ≤ exponent twoAndHalf ∧ exponent twoAndHalf < 52) ∧
    52 ≤ exponent twoTo60 := by
  decide

/-- The bits that `whole` gives at each witness: the zero of the sign, 2, and `2 ^ 60` as it is. -/
theorem whole_bits : whole half = 0 ∧ whole twoAndHalf = 0x4000000000000000 ∧ whole twoTo60 = twoTo60 := by
  decide

/-- `clear_low` takes bits below `2 ^ 64` and a count of bits at most 64. The mask of 51 bits of `arith_whole` at 2.5
is one. -/
theorem clear_low_witness : twoAndHalf < 2 ^ 64 ∧ 51 ≤ 64 := by decide

/-! ## The floor, the ceiling and the sums they take -/

/-- The bits of -2.5. `floor` steps its whole part -2 down by 1, and `ceil` keeps it. -/
def negTwoAndHalf : Nat := 0xC004000000000000

/-- `floor_value`, `floor_bits` and `ceil_value` take the hypotheses of `whole_value`. 2.5 and -2.5 meet them, one on
each side of 0, where `floor` and `ceil` each step once. -/
theorem floor_witness :
    (twoAndHalf < 2 ^ 64 ∧ binary64.finite twoAndHalf = true) ∧
      (negTwoAndHalf < 2 ^ 64 ∧ binary64.finite negTwoAndHalf = true) := by
  decide

/-- `neg_facts` takes finite bits below `2 ^ 64`. The bits of 1 are such bits. -/
theorem neg_witness : one < 2 ^ 64 ∧ binary64.finite one = true := ⟨one_facts.2.2.2, one_facts.1⟩

/-- `add_exact` at 1 and 1: a sum of 2, the significand 2 at the power 0. -/
theorem add_witness :
    binary64.finite one = true ∧ 0 < 2 ∧ 2 < 2 ^ 53 ∧ -1074 ≤ (0 : Int) ∧
      ((Nat.log2 2 : Nat) : Int) + 0 ≤ 1023 ∧
      binary64.value one + binary64.value one = signOf false * ((2 : Nat) : Rat) * pow2 0 := by
  refine ⟨one_facts.1, by decide, by decide, by decide, by decide, ?_⟩
  rw [one_facts.2.2.1, pow2_zero]
  simp only [signOf, Bool.false_eq_true, ↓reduceIte]
  grind

/-- `integer_exact` at its ends, 1 and `2 ^ 52`. -/
theorem integer_witness : (0 < 1 ∧ 1 ≤ 2 ^ 52) ∧ (0 < 2 ^ 52 ∧ 2 ^ 52 ≤ 2 ^ 52) := by decide

/-! ## The round to the nearest whole value -/

/-- The bits of 2.25. `round` keeps its whole part 2. -/
def twoAndQuarter : Nat := 0x4002000000000000

/-- `fraction_exact` and `round_value` take finite bits below `2 ^ 64`. 2.5, -2.5 and 2.25 meet them. `round` steps
2.5 up, steps -2.5 down, and keeps the whole part of 2.25. -/
theorem round_witness :
    (twoAndHalf < 2 ^ 64 ∧ binary64.finite twoAndHalf = true) ∧
      (negTwoAndHalf < 2 ^ 64 ∧ binary64.finite negTwoAndHalf = true) ∧
      (twoAndQuarter < 2 ^ 64 ∧ binary64.finite twoAndQuarter = true) := by
  decide

/-- `add_value` at 1 and -1: a sum of 0, the significand 0 at the power 0. -/
theorem add_value_witness :
    binary64.finite one = true ∧ binary64.finite (binary64.neg one) = true ∧ 0 < 2 ^ 53 ∧
      -1074 ≤ (0 : Int) ∧ ((Nat.log2 0 : Nat) : Int) + 0 ≤ 1023 ∧
      binary64.value one + binary64.value (binary64.neg one) = signOf false * ((0 : Nat) : Rat) * pow2 0 := by
  obtain ⟨nfin, -, nval, -⟩ := neg_facts one one_facts.2.2.2 one_facts.1
  refine ⟨one_facts.1, nfin, by decide, by decide, by decide, ?_⟩
  rw [nval, one_facts.2.2.1, pow2_zero]
  simp only [signOf, Bool.false_eq_true, ↓reduceIte]
  grind

/-- `eq_finite` takes finite bits. The bits of 1 and of 1/2 are such bits. -/
theorem eq_witness : binary64.finite one = true ∧ binary64.finite Functions.half = true :=
  ⟨one_facts.1, half_facts.1⟩

/-- `half_gap` at 1 and 1/2. -/
theorem half_gap_witness : (1 : Rat) - 1 / 2 = 1 / 2 := by grind

/-- `round_nearest` takes the whole part toward 0 of the value. Each value has one. -/
theorem nearest_witness (v : Rat) : ∃ T : Int, T = if v < 0 then -((-v).floor) else v.floor := ⟨_, rfl⟩

/-! ## The round to the nearest whole value with a tie to even -/

/-- The bits of 2.75. `roundEven` steps its whole part 2 up. -/
def twoAndThreeQuarters : Nat := 0x4006000000000000

/-- The bits of 3.5. `roundEven` steps its odd whole part 3 up. -/
def threeAndHalf : Nat := 0x400C000000000000

/-- `abs_value`, `whole_bound` and `roundEven_value` take finite bits below `2 ^ 64`. 2.25, 2.75, 2.5 and 3.5 meet
them, one in each branch of `arith_round_even`: below 1/2, above 1/2, a tie with an even whole part, and a tie with an
odd whole part. -/
theorem roundEven_witness :
    (twoAndQuarter < 2 ^ 64 ∧ binary64.finite twoAndQuarter = true) ∧
      (twoAndThreeQuarters < 2 ^ 64 ∧ binary64.finite twoAndThreeQuarters = true) ∧
      (twoAndHalf < 2 ^ 64 ∧ binary64.finite twoAndHalf = true) ∧
      (threeAndHalf < 2 ^ 64 ∧ binary64.finite threeAndHalf = true) := by
  decide

/-- `sign_of_pos` takes a value above 0, and `sign_of_neg` a value below 0. 1 and -1 are such values. -/
theorem sign_witness : 0 < binary64.value one ∧ binary64.value (binary64.neg one) < 0 := by
  obtain ⟨-, -, nval, -⟩ := neg_facts one one_facts.2.2.2 one_facts.1
  rw [nval, one_facts.2.2.1]
  exact ⟨by decide, by decide⟩

/-- `mul_value` at 1 and 1: a product of 1, the significand 1 at the power 0. -/
theorem mul_witness :
    binary64.finite one = true ∧ 1 < 2 ^ 53 ∧ -1074 ≤ (0 : Int) ∧ ((Nat.log2 1 : Nat) : Int) + 0 ≤ 1023 ∧
      binary64.value one * binary64.value one = signOf false * ((1 : Nat) : Rat) * pow2 0 := by
  refine ⟨one_facts.1, by decide, by decide, by decide, ?_⟩
  rw [one_facts.2.2.1, pow2_zero]
  simp [signOf]

/-- `truncate_near` and `away_value` take finite bits below `2 ^ 64` whose value is not whole. The bits of 1/2 are
such bits: their whole part toward 0 is 0. -/
theorem away_witness : binary64.finite Functions.half = true ∧ Functions.half < 2 ^ 64 ∧
    binary64.value Functions.half ≠ ((binary64.truncate Functions.half : Int) : Rat) := by
  obtain ⟨hfin, hval, hbound⟩ := half_facts
  have two : (1 / 2 : Rat) + 1 / 2 = 1 := by grind
  have below_one : (1 / 2 : Rat) < 1 := by
    have pos := Arith.RoundEven.half_pos
    generalize (1 / 2 : Rat) = h at two pos ⊢
    grind
  have t0 : binary64.truncate Functions.half = 0 := by
    unfold Format.truncate
    simp only [hval]
    rw [ite_eq_right (Rat.not_lt.mpr (Rat.le_of_lt Arith.RoundEven.half_pos))]
    exact floor_eq (Rat.le_of_lt Arith.RoundEven.half_pos) (by rw [Int.zero_add, Rat.intCast_one]; exact below_one)
  refine ⟨hfin, hbound, ?_⟩
  rw [t0, hval]
  exact Rat.ne_of_gt Arith.RoundEven.half_pos

/-- `truncate_half` takes bits that hold half of an integer. The bits of 1/2 hold half of 1. -/
theorem truncate_half_witness : binary64.value Functions.half = ((1 : Int) : Rat) * (1 / 2) := by
  rw [half_facts.2.1, Rat.intCast_one, Rat.one_mul]

/-! ## The powers of two, the scale by one, and the split into a significand and a power -/

/-- `and_split` and `or_split` take low parts below `2 ^ i`. At the bit 1, 0 and 1 are such parts. -/
theorem split_witness : 0 < 2 ^ 1 ∧ 1 < 2 ^ 1 := by decide

/-- `twoTo_bits`, `twoTo_facts` and `ldexp_near` take a power from -1022 to 1023. Its ends and 0 are such powers. -/
theorem twoTo_witness : (-1022 ≤ (-1022 : Int) ∧ (-1022 : Int) ≤ 1023) ∧
    (-1022 ≤ (0 : Int) ∧ (0 : Int) ≤ 1023) ∧ (-1022 ≤ (1023 : Int) ∧ (1023 : Int) ≤ 1023) := by decide

/-- `mul_twoTo` at 1 and the power 1: 1 is the significand 1 at the power 0, and 2 is a double. -/
theorem mul_twoTo_witness :
    binary64.finite one = true ∧ 1 < 2 ^ 53 ∧
      binary64.value one = signOf false * ((1 : Nat) : Rat) * pow2 0 ∧ -1074 ≤ (0 : Int) + 1 ∧
      ((Nat.log2 1 : Nat) : Int) + (0 + 1) ≤ 1023 := by
  refine ⟨one_facts.1, by decide, ?_, by decide, by decide⟩
  rw [one_facts.2.2.1, pow2_zero]
  simp [signOf]

/-- `frexp_bits` takes an exponent field below 2048 and a fraction below `2 ^ 52`. The bits of 2.5 have such parts. -/
theorem frexp_bits_witness : binary64.field twoAndHalf < 2048 ∧ binary64.fraction twoAndHalf < 2 ^ 52 := by decide

/-- `frexp_normal` takes finite bits below `2 ^ 64` with an exponent field other than 0. The bits of 2.5 are such
bits. -/
theorem frexp_normal_witness :
    twoAndHalf < 2 ^ 64 ∧ binary64.field twoAndHalf ≠ 0 ∧ binary64.finite twoAndHalf = true := by decide

/-- The bits of the least subnormal value, `2 ^ -1074`. -/
def leastSubnormal : Nat := 1

/-- `frexp_value` takes finite bits below `2 ^ 64` of a value other than 0. The bits of 1 are such bits on the normal
branch, and the bits of the least subnormal value on the branch that scales up by `2 ^ 54`. -/
theorem frexp_witness :
    (one < 2 ^ 64 ∧ binary64.finite one = true ∧ binary64.value one ≠ 0) ∧
      (leastSubnormal < 2 ^ 64 ∧ binary64.finite leastSubnormal = true ∧ exponent leastSubnormal = -1023 ∧
        binary64.value leastSubnormal ≠ 0) := by
  refine ⟨⟨one_facts.2.2.2, one_facts.1, by rw [one_facts.2.2.1]; decide⟩, by decide, by decide, by decide, ?_⟩
  have f0 : binary64.field leastSubnormal = 0 := by decide
  rw [value_subnormal leastSubnormal f0, show binary64.sign leastSubnormal = false by decide,
    show binary64.fraction leastSubnormal = 1 by decide]
  simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul]
  have one_cast : ((1 : Nat) : Rat) = 1 := by simp
  rw [one_cast, Rat.one_mul]
  exact Rat.ne_of_gt (pow2_pos (-1074))

/-- The value of the least subnormal bits is the significand 1 at the power -1074. -/
theorem leastSubnormal_value : binary64.value leastSubnormal = signOf false * ((1 : Nat) : Rat) * pow2 (-1074) := by
  have f0 : binary64.field leastSubnormal = 0 := by decide
  rw [value_subnormal leastSubnormal f0, show binary64.sign leastSubnormal = false by decide,
    show binary64.fraction leastSubnormal = 1 by decide]

/-- `ldexpUp_exact` and `ldexp_exact` take finite bits of a significand `m` at a power `e`, and a power that keeps
the result a double. The least subnormal by `2 ^ 2000` meets them, through the loop up with fuel 3. -/
theorem ldexpUp_witness :
    binary64.finite leastSubnormal = true ∧
      binary64.value leastSubnormal = signOf false * ((1 : Nat) : Rat) * pow2 (-1074) ∧ 1 < 2 ^ 53 ∧
      (-1074 : Int) ≤ -1074 ∧ ((Nat.log2 1 : Nat) : Int) + -1074 ≤ 1023 ∧ (-1074 : Int) ≤ -1074 + 2000 ∧
      ((Nat.log2 1 : Nat) : Int) + (-1074 + 2000) ≤ 1023 ∧ ((Nat.log2 1 : Nat) : Int) + -1074 + 2000 ≤ 1023 ∧
      (2000 : Int) ≤ 1023 + ((3 : Nat) : Int) * 1023 :=
  ⟨by decide, leastSubnormal_value, by decide, by decide, by decide, by decide, by decide, by decide, by decide⟩

/-- `ldexpDown_exact` and `ldexp_exact` take the same, with a power below -1022. The bits of 1 by `2 ^ -1074` meet
them, through the loop down with fuel 2. -/
theorem ldexpDown_witness :
    binary64.finite one = true ∧ binary64.value one = signOf false * ((1 : Nat) : Rat) * pow2 0 ∧ 1 < 2 ^ 53 ∧
      (-1074 : Int) ≤ 0 ∧ ((Nat.log2 1 : Nat) : Int) + 0 ≤ 1023 ∧ (-1074 : Int) ≤ 0 + -1074 ∧
      ((Nat.log2 1 : Nat) : Int) + (0 + -1074) ≤ 1023 ∧ (-1074 : Int) ≤ 1023 ∧
      -1022 - ((2 : Nat) : Int) * 969 ≤ -1074 := by
  refine ⟨one_facts.1, ?_, by decide, by decide, by decide, by decide, by decide, by decide, by decide⟩
  rw [one_facts.2.2.1, pow2_zero]
  simp [signOf]

/-! ## The whole values as integers of 64 bits -/

/-- The floor, the ceiling and the nearest whole value of the bits of 1 are each 1. -/
theorem one_whole : (binary64.value one).floor = 1 ∧ -((-binary64.value one).floor) = 1 ∧
    nearest (binary64.value one) (binary64.truncate one) = 1 := by
  have one_int : binary64.value one = ((1 : Int) : Rat) := by
    rw [one_facts.2.2.1]
    rfl
  have t1 := Integer.truncate_int one 1 one_int
  rw [t1, one_int, ← Rat.intCast_neg, Rat.floor_intCast, Rat.floor_intCast]
  refine ⟨rfl, rfl, ?_⟩
  unfold nearest
  have below : (-1 / 2 : Rat) < 0 := (Rat.div_lt_iff (by decide)).mpr (by rw [Rat.zero_mul]; decide)
  rw [Rat.sub_self, ite_eq_right (Rat.not_le.mpr RoundEven.half_pos), ite_eq_right (Rat.not_le.mpr below)]

/-- `floorWhole_value`, `ceilWhole_value` and `roundWhole_value` take finite bits below `2 ^ 64`, whose whole value
lies from `-2 ^ 63` to below `2 ^ 63`. The bits of 1 meet them, with each whole value 1. -/
theorem whole_int_witness :
    one < 2 ^ 64 ∧ binary64.finite one = true ∧
      (-(2 ^ 63) ≤ (binary64.value one).floor ∧ (binary64.value one).floor < 2 ^ 63) ∧
      (-(2 ^ 63) ≤ -((-binary64.value one).floor) ∧ -((-binary64.value one).floor) < 2 ^ 63) ∧
      (-(2 ^ 63) ≤ nearest (binary64.value one) (binary64.truncate one) ∧
        nearest (binary64.value one) (binary64.truncate one) < 2 ^ 63) := by
  obtain ⟨f1, c1, r1⟩ := one_whole
  rw [f1, c1, r1]
  exact ⟨one_facts.2.2.2, one_facts.1, by decide, by decide, by decide⟩

/-! ## The values that a float holds -/

/-- `Exact32.encode_value` at the least subnormal, at the least normal, and at the greatest finite float. -/
theorem encode32_witness :
    (1 < 2 ^ 24 ∧ -149 ≤ (-149 : Int) ∧ (-149 : Int) ≤ 104 ∧ (2 ^ 23 ≤ 1 ∨ (-149 : Int) = -149)) ∧
      (2 ^ 23 < 2 ^ 24 ∧ -149 ≤ (-149 : Int) ∧ (-149 : Int) ≤ 104 ∧
        (2 ^ 23 ≤ 2 ^ 23 ∨ (-149 : Int) = -149)) ∧
      (2 ^ 24 - 1 < 2 ^ 24 ∧ -149 ≤ (104 : Int) ∧ (104 : Int) ≤ 104 ∧
        (2 ^ 23 ≤ 2 ^ 24 - 1 ∨ (104 : Int) = -149)) := by
  decide

/-- `Exact32.roundMagnitude_exact` and `Exact32.round_exact` at the least subnormal float, at 1, and at the greatest
finite float. -/
theorem round32_witness :
    (0 < 1 ∧ 1 < 2 ^ 24 ∧ -149 ≤ (-149 : Int) ∧ ((Nat.log2 1 : Nat) : Int) + -149 ≤ 127) ∧
      (0 < 1 ∧ 1 < 2 ^ 24 ∧ -149 ≤ (0 : Int) ∧ ((Nat.log2 1 : Nat) : Int) + 0 ≤ 127) ∧
      (0 < 2 ^ 24 - 1 ∧ 2 ^ 24 - 1 < 2 ^ 24 ∧ -149 ≤ (104 : Int) ∧
        ((Nat.log2 (2 ^ 24 - 1) : Nat) : Int) + 104 ≤ 127) := by
  decide

/-! ## The float forms -/

/-- The bits of the float 2.5 and of the float 1. -/
def twoAndHalf32 : Nat := 0x40200000
def one32 : Nat := 0x3F800000

/-- The value of the float bits of 1 is 1. -/
theorem one32_value : binary32.value one32 = 1 := by
  rw [F32.value32, show binary32.sign one32 = false by decide, show binary32.significand one32 = 2 ^ 23 by decide,
    show binary32.scale one32 = -23 by decide, show (-23 : Int) = -((23 : Nat) : Int) from rfl]
  simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul]
  rw [← pow2_natCast, pow2_mul_neg]

/-- `widen_value`, `floorF32_value`, `ceilF32_value`, `roundF32_value` and `absF32_value` take finite float bits.
`lt32_finite`, `minF32_value`, `maxF32_value`, `minF32_finite` and `maxF32_finite` take two. The bits of 2.5, and of
1, are such bits. -/
theorem f32_witness : binary32.finite twoAndHalf32 = true ∧ binary32.finite one32 = true := by decide

/-- `clampF32_between` takes finite float bits, with `least` at most `most`. The float bits of 1 as the value and as
each bound meet them all. -/
theorem clamp32_witness : binary32.finite one32 = true ∧ binary32.value one32 ≤ binary32.value one32 :=
  ⟨by decide, Rat.le_refl⟩

/-- `narrow_exact` takes finite double bits of a value that a float holds. The double bits of 1 are such bits, the
significand 1 at the power 0. -/
theorem narrow_witness :
    binary64.finite one = true ∧ binary64.value one = signOf false * ((1 : Nat) : Rat) * pow2 0 ∧ 1 < 2 ^ 24 ∧
      -149 ≤ (0 : Int) ∧ ((Nat.log2 1 : Nat) : Int) + 0 ≤ 127 := by
  refine ⟨one_facts.1, ?_, by decide, by decide, by decide⟩
  rw [one_facts.2.2.1, pow2_zero]
  simp [signOf]

/-- `int_holds` takes an integer from `-2 ^ 23` to `2 ^ 23`. Each end is one. -/
theorem int_holds_witness :
    (-(2 ^ 23) ≤ (-(2 ^ 23) : Int) ∧ (-(2 ^ 23) : Int) ≤ 2 ^ 23) ∧
      (-(2 ^ 23) ≤ ((2 ^ 23) : Int) ∧ ((2 ^ 23) : Int) ≤ 2 ^ 23) := by
  decide

/-- `floor_holds` and `round_holds` take a significand below `2 ^ 24` at a power from -149. The significand 1 at the
power 0 is one on the branch of a whole value, and 5 at the power -1, the value 2.5, on the branch below `2 ^ 23`.
`round_holds` takes the whole part toward 0 as its `T`, and that part exists for each value. -/
theorem floor_holds_witness :
    (1 < 2 ^ 24 ∧ -149 ≤ (0 : Int) ∧ ((Nat.log2 1 : Nat) : Int) + 0 ≤ 127 ∧ 0 ≤ (0 : Int)) ∧
      (5 < 2 ^ 24 ∧ -149 ≤ (-1 : Int) ∧ ((Nat.log2 5 : Nat) : Int) + -1 ≤ 127 ∧ (-1 : Int) < 0) := by
  decide

/-- `floorWholeF32_value`, `ceilWholeF32_value` and `roundWholeF32_value` take finite float bits whose whole value
lies from `-2 ^ 63` to below `2 ^ 63`. The float bits of 1 meet them, with each whole value 1. -/
theorem whole_f32_witness :
    binary32.finite one32 = true ∧
      (-(2 ^ 63) ≤ (binary32.value one32).floor ∧ (binary32.value one32).floor < 2 ^ 63) ∧
      (-(2 ^ 63) ≤ -((-binary32.value one32).floor) ∧ -((-binary32.value one32).floor) < 2 ^ 63) ∧
      (-(2 ^ 63) ≤ nearest (binary32.value one32) (binary64.truncate (widen one32)) ∧
        nearest (binary32.value one32) (binary64.truncate (widen one32)) < 2 ^ 63) := by
  obtain ⟨-, wval, -⟩ := F32.widen_value one32 (by decide)
  rw [one32_value] at wval
  have t1 := Integer.truncate_int (widen one32) 1 (by rw [wval]; rfl)
  have v1 : binary32.value one32 = ((1 : Int) : Rat) := by
    rw [one32_value]
    rfl
  have below : (-1 / 2 : Rat) < 0 := (Rat.div_lt_iff (by decide)).mpr (by rw [Rat.zero_mul]; decide)
  rw [t1, v1, ← Rat.intCast_neg, Rat.floor_intCast, Rat.floor_intCast]
  unfold nearest
  rw [Rat.sub_self, ite_eq_right (Rat.not_le.mpr RoundEven.half_pos), ite_eq_right (Rat.not_le.mpr below)]
  exact ⟨by decide, by decide, by decide, by decide⟩

/-! ## The rounding of a value that a double does not hold -/

/-- 1 lies from 0 to the greatest finite double. -/
theorem one_le_greatest : (1 : Rat) ≤ Near.greatest := by
  rw [← pow2_zero]
  exact Rat.le_trans (pow2_le_pow2 (by decide)) Near.pow1023_le

/-- `roundMagnitude_near`, `magnitude_signed`, `magnitude_pos`, `quantum_le` and `round_near` take a rational above 0,
or other than 0, at most the greatest finite double. 1 is one. -/
theorem near_witness : (0 : Rat) < 1 ∧ (1 : Rat) ≠ 0 ∧ Near.magnitude 1 ≤ Near.greatest := by
  refine ⟨by decide, by decide, ?_⟩
  rw [show Near.magnitude 1 = 1 by unfold Near.magnitude; exact ite_eq_right (by decide)]
  exact one_le_greatest

/-- `rn_int` takes an integer other than 0 with its top bit at `52 + j`, at a power `e` from -1074, with
`52 + j + e` at most 1022. `2 ^ 52` at `j = 0` is one, and `2 ^ 53 + 1` at `j = 1`, which rounds. -/
theorem rn_int_witness :
    ((2 ^ 52 : Int) ≠ 0 ∧ (2 ^ 52 : Int).natAbs.log2 = 52 + 0 ∧ -1074 ≤ (0 : Int) ∧
        (52 + 0 : Int) + 0 ≤ 1022) ∧
      ((2 ^ 53 + 1 : Int) ≠ 0 ∧ (2 ^ 53 + 1 : Int).natAbs.log2 = 52 + 1 ∧ -1074 ≤ (0 : Int) ∧
        (52 + 1 : Int) + 0 ≤ 1022) := by
  decide

/-- `log2_eq` takes a number from `2 ^ k` to below `2 ^ (k + 1)`. 32 at `k = 5` is one. `exact_int` takes an integer
below `2 ^ 53` in size at a power from -1074 to 970. 1 at the power 0 is one. -/
theorem log2_exact_witness :
    (2 ^ 5 ≤ 32 ∧ 32 < 2 ^ (5 + 1)) ∧
      ((1 : Int).natAbs < 2 ^ 53 ∧ -1074 ≤ (0 : Int) ∧ (0 : Int) ≤ 970) := by
  decide

/-- `add_round`, `mul_round` and `sub_round` take finite bits, and `sub_round` its second below `2 ^ 64`. The bits of
1 are such bits. -/
theorem ops_witness : binary64.finite one = true ∧ one < 2 ^ 64 := ⟨one_facts.1, one_facts.2.2.2⟩

/-- `split_value` takes finite bits below `2 ^ 64` of a normal significand `X` at a power from -1074 to 940. The bits
of 1 are `2 ^ 52` at the power -52. -/
theorem veltkamp_witness :
    one < 2 ^ 64 ∧ binary64.finite one = true ∧
      binary64.value one = ((2 ^ 52 : Int) : Rat) * pow2 (-52) ∧ 2 ^ 52 ≤ (2 ^ 52 : Int).natAbs ∧
      (2 ^ 52 : Int).natAbs < 2 ^ 53 ∧ -1074 ≤ (-52 : Int) ∧ (-52 : Int) ≤ 940 := by
  refine ⟨one_facts.2.2.2, one_facts.1, ?_, by decide, by decide, by decide, by decide⟩
  rw [one_facts.2.2.1, show ((2 ^ 52 : Int) : Rat) = pow2 ((52 : Nat) : Int) by rw [pow2_natCast]; rfl,
    show (-52 : Int) = -((52 : Nat) : Int) from rfl, pow2_mul_neg]

/-- `productError_value` takes two such values, with the sum of their powers from -1074 to 916. The bits of 1 twice
are such values, at the sum -104. -/
theorem product_witness : -1074 ≤ (-52 : Int) + -52 ∧ (-52 : Int) + -52 ≤ 916 := by decide

/-! ## The remainder -/

/-- The value 1 is 1 at the power 0. -/
theorem one_unit : ((1 : Int) : Rat) * pow2 0 = 1 := by rw [pow2_zero, Rat.mul_one]; rfl

/-- `zero_value` takes bits that are a zero. The bits of the zero of a clear sign are one. `div_round` takes a divisor
that is not a zero. The bits of 1 are one. -/
theorem zero_div_witness : binary64.isZero (binary64.zero false) = true ∧ binary64.isZero one = false := by
  refine ⟨by decide, ?_⟩
  cases h : binary64.isZero one
  · rfl
  · have z := Remainder.zero_value one h
    rw [one_facts.2.2.1] at z
    exact absurd z (by decide)

/-- `quantum_pow` takes a rational above 0. `floor_mul` and `floor_quotient` take a quotient `x` of `V` by `B`, with
`B` above 0, `V` other than 0, and the two below `2 ^ 53` together. 1 for each is one. -/
theorem quotient_witness : (0 : Rat) < 1 ∧ (0 : Int) < 1 ∧ (1 : Int) ≠ 0 ∧
    (1 : Rat) * ((1 : Int) : Rat) = ((1 : Int) : Rat) ∧
    (1 : Int).natAbs + (1 : Int).natAbs < 2 ^ 53 := by
  refine ⟨by decide, by decide, by decide, ?_, by decide⟩
  rw [Rat.one_mul]

/-- `remainder_value` takes finite bits of `V` and `B` at one power, with `B` other than 0. The two together lie below
`2 ^ 53`, at a power from -1074 to 970. The bits of 1 for each, at the power 0, meet them all. -/
theorem remainder_witness : binary64.finite one = true ∧ binary64.value one = ((1 : Int) : Rat) * pow2 0 ∧
    (1 : Int) ≠ 0 ∧ (1 : Int).natAbs + (1 : Int).natAbs < 2 ^ 53 ∧ -1074 ≤ (0 : Int) ∧ (0 : Int) ≤ 970 := by
  refine ⟨one_facts.1, ?_, by decide, by decide, by decide, by decide⟩
  rw [one_unit, one_facts.2.2.1]

/-- `remainderF32_value` takes finite float bits of `V` and `B` at one power, with `B` other than 0. The two together
lie below `2 ^ 24`, at a power from -149 to 104. The float bits of 1 for each, at the power 0, meet them all. -/
theorem remainder32_witness : binary32.finite one32 = true ∧ binary32.value one32 = ((1 : Int) : Rat) * pow2 0 ∧
    (1 : Int).natAbs + (1 : Int).natAbs < 2 ^ 24 ∧ -149 ≤ (0 : Int) ∧ (0 : Int) ≤ 104 := by
  refine ⟨by decide, ?_, by decide, by decide, by decide⟩
  rw [one_unit, one32_value]

/-! ## The relative error of a rounding -/

/-- The size of 1 is 1. -/
theorem magnitude_one : Near.magnitude 1 = 1 := by unfold Near.magnitude; exact ite_eq_right (by decide)

/-- `quantum_normal` and `rel_round` take a rational from `2 ^ -1022` to the greatest finite double in size. 1 is one.
`mul_rel`, `add_rel`, `sub_rel` and `div_rel` take finite bits whose exact result is such a rational, and `sub_rel`
its second bits below `2 ^ 64`. 1 by 1, 1 and 0, and 1 by 1 meet them, with a divisor other than 0. -/
theorem relative_witness : pow2 (-1022) ≤ Near.magnitude 1 ∧ Near.magnitude 1 ≤ Near.greatest ∧
    binary64.value one * binary64.value one = 1 ∧ binary64.value one + binary64.value (binary64.zero false) = 1 ∧
    binary64.value one - binary64.value (binary64.zero false) = 1 ∧ binary64.value one / binary64.value one = 1 ∧
    binary64.value one ≠ 0 ∧ binary64.finite (binary64.zero false) = true ∧ binary64.zero false < 2 ^ 64 := by
  obtain ⟨zf, zv, zb⟩ := zero_facts false
  rw [magnitude_one, one_facts.2.2.1, zv]
  refine ⟨?_, one_le_greatest, Rat.mul_one 1, Rat.add_zero 1, sub_zero 1, div_one 1, by decide, zf, zb⟩
  rw [← pow2_zero]
  exact pow2_le_pow2 (by decide)

/-- `rel_real` takes a value within the size of `q` times `2 ^ -53` of `q` on each side. 1 for each is one. -/
theorem rel_real_witness : pow2 53 * ((1 : Rat) - 1) ≤ Near.magnitude 1 := by
  rw [magnitude_one, Rat.sub_self, Rat.mul_zero]
  decide

/-! ## The root against the real root -/

/-- `caseEven` and `caseOdd` take half the fraction from 0, and `caseCarry` from `101435700307173`, with a last bit from
0 to 1. 0 and `2 ^ 51` with the bit 0 meet them. `ratio_close` takes `X` and `T` with the two polynomial bounds. 1, 1,
the power 0 and `m = 0` meet them. -/
theorem root_cases_witness : ((0 : ℝ) ≤ 0 ∧ (0 : ℝ) ≤ 2 ^ 51 ∧ (0 : ℝ) ≤ 101435700307173) ∧
    ((101435700307173 : ℝ) ≤ 2 ^ 51) ∧
    (19 * (1 : ℝ) * 2 ^ 0 ≤ 20 * 1 ^ 2 ∧ 10 * (1 : ℝ) ^ 2 ≤ 11 * 1 * 2 ^ 0) ∧
    2 * (0 : ℤ) + ((0 : ℕ) : ℤ) = 0 := by
  norm_num

/-- `guess_square` takes bits of a clear sign and an exponent field other than 0. The bits `0x3FF0000000000000` of 1
are such bits. -/
theorem root_guess_witness : 0x3FF0000000000000 < 2 ^ 64 ∧ binary64.sign 0x3FF0000000000000 = false ∧
    binary64.field 0x3FF0000000000000 ≠ 0 := by
  decide

/-- `exact_step`, `newton_real` and `step_bits` take a root `s` above 0 and a guess within `δ * s` of it, with `δ` at
most `1 / 16`. The root 1, the guess 1 and `δ = 0` meet them, with a quotient of 1, a sum of 2 and a half of 1. The
root 1 lies from `2 ^ -511` to `2 ^ 512`. `range_ok` takes a rational from `2 ^ -1022` to `2 ^ 1023` in size. 1 is
one. -/
theorem newton_witness : (0 : ℝ) < 1 ∧ |(1 : ℝ) - 1| ≤ 0 * 1 ∧ (0 : ℝ) ≤ 1 / 16 ∧
    |(1 : ℝ) - 1 ^ 2 / 1| ≤ |(1 : ℝ) ^ 2 / 1| * 2 ^ (-53 : ℤ) ∧
    |(2 : ℝ) - (1 + 1)| ≤ |(1 : ℝ) + 1| * 2 ^ (-53 : ℤ) ∧
    |(1 : ℝ) - 1 / 2 * 2| ≤ |(1 : ℝ) / 2 * 2| * 2 ^ (-53 : ℤ) ∧
    (2 : ℝ) ^ (-511 : ℤ) ≤ 1 ∧ (1 : ℝ) ≤ 2 ^ (512 : ℤ) ∧
    (2 : ℝ) ^ (-1022 : ℤ) ≤ |((1 : Rat) : ℝ)| ∧ |((1 : Rat) : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ) ∧
    ((binary64.value one : Rat) : ℝ) = 1 ^ 2 := by
  refine ⟨by norm_num, by norm_num, by norm_num, by norm_num, by norm_num, by norm_num, ?_, ?_, ?_, ?_, ?_⟩
  · exact zpow_le_one_of_nonpos₀ (by norm_num) (by norm_num)
  · exact one_le_zpow₀ (by norm_num) (by norm_num)
  · rw [Rat.cast_one, abs_one]
    exact zpow_le_one_of_nonpos₀ (by norm_num) (by norm_num)
  · rw [Rat.cast_one, abs_one]
    exact one_le_zpow₀ (by norm_num) (by norm_num)
  · rw [one_facts.2.2.1]
    norm_num

/-- `step` takes a step whose value is that of `round` of an integer at a power. The bits of 1 are `round` of 1, and
1 is 1 times `2 ^ 0` at the power 0. -/
theorem step_witness : binary64.value one = binary64.value (binary64.round ((1 : Int) * pow2 0)) ∧
    binary64.finite one = true ∧ one < 2 ^ 64 ∧ (1 : Int) = 1 * 2 ^ 0 ∧ (1 : Int).natAbs < 2 ^ 53 ∧
    -1074 ≤ (0 : Int) + (0 : Nat) ∧ (0 : Int) + (0 : Nat) ≤ 970 := by
  refine ⟨?_, one_facts.1, one_facts.2.2.2, by decide, by decide, by decide, by decide⟩
  rw [show ((1 : Int) : Rat) * pow2 0 = 1 by rw [pow2_zero, Rat.mul_one]; rfl]
  rfl

/-! ## The least, the greatest and the clamp -/

/-- `minimum_value`, `maximum_value` and `clamp_between` take finite bits, with `least` at most `most`. The bits of 1
as the value and as each bound meet them all. -/
theorem clamp_witness : binary64.finite one = true ∧ binary64.value one ≤ binary64.value one :=
  ⟨one_facts.1, Rat.le_refl⟩

/-- `clamp_nan` takes the bits of a NaN. The quiet NaN of `arith_nan` is one. -/
theorem clamp_nan_witness : binary64.isNaN Functions.nan = true := by decide

/-! ## The whole root -/

/-- `rootWhole_exact` takes a value below `2 ^ 64`. 0 is one, and the greatest word is one. -/
theorem root_witness : 0 < 2 ^ 64 ∧ 2 ^ 64 - 1 < 2 ^ 64 := by decide

/-- `loops_exact` takes a guess at or below `rootWholeMax`. `rootWholeMax` itself is one, and 0 is one. -/
theorem guess_witness : rootWholeMax ≤ rootWholeMax ∧ 0 ≤ rootWholeMax := by decide

/-- `normal_range` and `rootNormal_bound` take bits below `2 ^ 64` with a clear sign and an exponent field neither 0 nor
2047. The bits of 1 meet them. -/
theorem root_normal_witness : 0x3FF0000000000000 < 2 ^ 64 ∧ binary64.sign 0x3FF0000000000000 = false ∧
    binary64.field 0x3FF0000000000000 ≠ 0 ∧ binary64.field 0x3FF0000000000000 ≠ 2047 := by
  decide

/-- `sqrt_range` takes a value from `2 ^ -1022` to below `2 ^ 1024`. `guess_near` takes a root and a guess above 0,
with the square of the guess from `19 / 20` to `11 / 10` of the square of the root. The value 1, the root 1 and the
guess 1 meet them. -/
theorem root_range_witness : (2 : ℝ) ^ (-1022 : ℤ) ≤ 1 ∧ (1 : ℝ) < 2 ^ (1024 : ℤ) ∧ (0 : ℝ) < 1 ∧
    19 / 20 * (1 : ℝ) ^ 2 ≤ 1 ^ 2 ∧ (1 : ℝ) ^ 2 ≤ 11 / 10 * 1 ^ 2 := by
  refine ⟨zpow_le_one_of_nonpos₀ (by norm_num) (by norm_num), ?_, by norm_num, by norm_num, by norm_num⟩
  exact one_lt_zpow₀ (by norm_num) (by norm_num)

/-- `root_bound` takes finite bits below `2 ^ 64` of a value above 0. `sign_of_pos` takes bits of a value above 0. The
bits of 1 meet them. -/
theorem root_bound_witness : one < 2 ^ 64 ∧ binary64.finite one = true ∧ 0 < binary64.value one := by
  obtain ⟨f, -, v, b⟩ := one_facts
  refine ⟨b, f, ?_⟩
  rw [v]
  decide

/-- `subnormal_value` takes bits with an exponent field of 0. The bits of the least subnormal meet it. -/
theorem subnormal_witness : binary64.field 1 = 0 := by decide

/-- `rootWhole_unique` takes two whole roots of one value. At 24, 4 is a whole root. -/
theorem unique_witness : 4 * 4 ≤ 24 ∧ 24 < (4 + 1) * (4 + 1) := by decide

/-- `mul_real` and `add_real` take finite bits with a product or a sum from `2 ^ -1022` to `2 ^ 1023` in size.
`square_range` and `hypot_bound` take values from `2 ^ -511` to `2 ^ 510` in size. The bits of 1 meet them all.
`sqrt_near` takes `u` from 0 to 1 and a value from `(1 - u) ^ 2` to `(1 + u) ^ 2` times `X`. At `u = 0`, 1 meets it. -/
theorem hypot_witness :
    binary64.finite one = true ∧ (2 : ℝ) ^ (-511 : ℤ) ≤ |(binary64.value one : ℝ)| ∧
      |(binary64.value one : ℝ)| ≤ (2 : ℝ) ^ (510 : ℤ) ∧
      (2 : ℝ) ^ (-1022 : ℤ) ≤ |(binary64.value one : ℝ) * (binary64.value one : ℝ)| ∧
      |(binary64.value one : ℝ) * (binary64.value one : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ) ∧
      (2 : ℝ) ^ (-1022 : ℤ) ≤ |(binary64.value one : ℝ) + (binary64.value one : ℝ)| ∧
      |(binary64.value one : ℝ) + (binary64.value one : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ) ∧
      (0 : ℝ) ≤ 0 ∧ (0 : ℝ) ≤ 1 ∧ (1 - (0 : ℝ)) ^ 2 * 1 ≤ 1 ∧ (1 : ℝ) ≤ (1 + 0) ^ 2 * 1 := by
  obtain ⟨f, -, v, -⟩ := one_facts
  rw [v, Rat.cast_one, mul_one, abs_one, one_add_one_eq_two, abs_two]
  have l1 : (2 : ℝ) ^ (-511 : ℤ) ≤ 1 := zpow_le_one_of_nonpos₀ (by norm_num) (by norm_num)
  have l2 : (1 : ℝ) ≤ 2 ^ (510 : ℤ) := one_le_zpow₀ (by norm_num) (by norm_num)
  have l3 : (2 : ℝ) ^ (-1022 : ℤ) ≤ 1 := zpow_le_one_of_nonpos₀ (by norm_num) (by norm_num)
  have l4 : (1 : ℝ) ≤ 2 ^ (1023 : ℤ) := one_le_zpow₀ (by norm_num) (by norm_num)
  have l5 : (2 : ℝ) ^ (1 : ℤ) ≤ 2 ^ (1023 : ℤ) := zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  rw [zpow_one] at l5
  exact ⟨f, l1, l2, l3, l4, le_trans l3 (by norm_num), l5, le_refl 0, by norm_num, by norm_num, by norm_num⟩

/-- `exact_cube_step` and `newton_cube_real` take a cube root `c` above 0, a guess within `δ * c` of it with `δ` at
most `1 / 16`, and five roundings. The root 1, the guess 1 and `δ = 0` meet them, with a square of 1, a quotient of 1,
a double of 2, a sum of 3 and a third of 1. -/
theorem cube_step_witness : (0 : ℝ) < 1 ∧ |(1 : ℝ) - 1| ≤ 0 * 1 ∧ (0 : ℝ) ≤ 1 / 16 ∧
    |(1 : ℝ) - 1 * 1| ≤ |(1 : ℝ) * 1| * 2 ^ (-53 : ℤ) ∧
    |(1 : ℝ) - 1 ^ 3 / 1| ≤ |(1 : ℝ) ^ 3 / 1| * 2 ^ (-53 : ℤ) ∧
    |(2 : ℝ) - 2 * 1| ≤ |(2 : ℝ) * 1| * 2 ^ (-53 : ℤ) ∧
    |(3 : ℝ) - (2 + 1)| ≤ |(2 : ℝ) + 1| * 2 ^ (-53 : ℤ) ∧
    |(1 : ℝ) - 3 / 3| ≤ |(3 : ℝ) / 3| * 2 ^ (-53 : ℤ) := by
  refine ⟨by norm_num, by norm_num, by norm_num, ?_, ?_, ?_, ?_, ?_⟩ <;>
    exact le_trans (by norm_num) (mul_nonneg (abs_nonneg _) (by positivity))

/-- `div_real` takes finite bits and bits of a value other than 0, with a quotient from `2 ^ -1022` to `2 ^ 1023` in
size. `step_cube_bits` takes finite bits of `c ^ 3` with `c` from `2 ^ -341` to `2 ^ 342`. The bits of 1 and the root
1 meet them. -/
theorem cube_bits_witness : binary64.finite one = true ∧ binary64.value one ≠ 0 ∧
    (2 : ℝ) ^ (-1022 : ℤ) ≤ |(binary64.value one : ℝ) / (binary64.value one : ℝ)| ∧
    |(binary64.value one : ℝ) / (binary64.value one : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ) ∧
    (binary64.value one : ℝ) = 1 ^ 3 ∧ (2 : ℝ) ^ (-341 : ℤ) ≤ 1 ∧ (1 : ℝ) ≤ 2 ^ (342 : ℤ) := by
  obtain ⟨f, -, v, -⟩ := one_facts
  rw [v, Rat.cast_one, div_one, abs_one]
  exact ⟨f, by decide, zpow_le_one_of_nonpos₀ (by norm_num) (by norm_num),
    one_le_zpow₀ (by norm_num) (by norm_num), by norm_num, zpow_le_one_of_nonpos₀ (by norm_num) (by norm_num),
    one_le_zpow₀ (by norm_num) (by norm_num)⟩

/-- `cubeEven`, `cubeEvenCarry`, `cubeOne` and `cubeTwo` take `w` in a range and `b` from 0 to 2. The least `w` of each
range and `b = 0` meet them. -/
theorem cube_cases_witness : (0 : ℝ) ≤ 0 ∧ (0 : ℝ) ≤ 148900204928561 ∧
    (148900204928562 : ℝ) ≤ 148900204928562 ∧ (148900204928562 : ℝ) ≤ 1501199875790165 ∧
    (1501199875790165 : ℝ) ≤ 1501199875790165 ∧ (1501199875790165 : ℝ) ≤ 3002399751580330 ∧
    (3002399751580330 : ℝ) ≤ 3002399751580330 ∧ (3002399751580330 : ℝ) ≤ 4503599627370495 ∧
    (0 : ℝ) ≤ 0 ∧ (0 : ℝ) ≤ 2 := by
  norm_num

/-- `cube_ratio_close` takes `3 * a + m = E` and the cube of `T` from `9 / 10` to `11 / 10` of `X * 2 ^ m`. At
`X = T = 1` with `E = a = m = 0` they hold. `guess_cube` takes bits below `2 ^ 64` with a clear sign and an exponent
field other than 0. The bits of 1 meet them. -/
theorem cube_guess_witness : 3 * (0 : ℤ) + ((0 : ℕ) : ℤ) = 0 ∧ 9 * (1 : ℝ) * 2 ^ (0 : ℕ) ≤ 10 * 1 ^ 3 ∧
    10 * (1 : ℝ) ^ 3 ≤ 11 * 1 * 2 ^ (0 : ℕ) ∧ 0x3FF0000000000000 < 2 ^ 64 ∧
    binary64.sign 0x3FF0000000000000 = false ∧ binary64.field 0x3FF0000000000000 ≠ 0 := by
  refine ⟨by norm_num, by norm_num, by norm_num, ?_⟩
  decide

/-- The bits of 1 have an exponent field other than 0: a subnormal value lies below `2 ^ -1022`, and 1 does not. -/
theorem one_field_ne : binary64.field one ≠ 0 := by
  intro h
  obtain ⟨-, s1, v1, b1⟩ := one_facts
  have sv := RootBound.subnormal_value one h
  rw [s1, v1] at sv
  simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul] at sv
  have fl : binary64.fraction one < 2 ^ 52 := (decompose one b1).2.2
  have q : ((binary64.fraction one : Nat) : Rat) < ((2 ^ 52 : Nat) : Rat) := by exact_mod_cast fl
  rw [← pow2_natCast 52] at q
  have lt := Rat.mul_lt_mul_of_pos_right q (pow2_pos (-1074))
  rw [← pow2_add, ← sv] at lt
  have le := pow2_le_pow2 (show ((52 : Nat) : Int) + -1074 ≤ 0 by decide)
  rw [pow2_zero] at le
  exact absurd (lt_of_lt_of_le lt le) (lt_irrefl _)

/-- `cube_range`, `guess_cube_near`, `step_cube_next`, `cube_chain`, `tail_bound`, `sign_finish`, `nonneg_of_sign`,
`copysign_pos` and `cbrt_bound` take finite bits below `2 ^ 64` with a clear sign and an exponent field other than 0.
They take a value of `c ^ 3`, with `c` in range, and a magnitude near `c`. The bits of 1 with `c = 1` meet them. -/
theorem cbrt_witness :
    one < 2 ^ 64 ∧ binary64.finite one = true ∧ binary64.sign one = false ∧ binary64.field one ≠ 0 ∧
      binary64.value one ≠ 0 ∧ (binary64.value one : ℝ) = 1 ^ 3 ∧ (0 : ℝ) < (binary64.value one : ℝ) ∧
      (2 : ℝ) ^ (-1022 : ℤ) ≤ 1 ^ 3 ∧ (1 : ℝ) ^ 3 < 2 ^ (1024 : ℤ) ∧
      (2 : ℝ) ^ (-1021 : ℤ) ≤ 1 ∧ (1 : ℝ) ≤ 2 ^ (1021 : ℤ) ∧
      |(binary64.value one : ℝ) * 1 - 1| ≤ 2 ^ (-49 : ℤ) * 1 ∧
      |(binary64.value one : ℝ) - 1| ≤ 2 ^ (-48 : ℤ) * 1 ∧
      9 / 10 * (1 : ℝ) ^ 3 ≤ 1 ^ 3 ∧ (1 : ℝ) ^ 3 ≤ 11 / 10 * 1 ^ 3 ∧
      6 / 5 * (0 : ℝ) ^ 2 + 8 * 2 ^ (-53 : ℤ) ≤ 1 := by
  obtain ⟨f, s, v, b⟩ := one_facts
  have vR : (binary64.value one : ℝ) = 1 := by rw [v]; norm_num
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  rw [vR, one_pow, u]
  refine ⟨b, f, s, one_field_ne, by rw [v]; norm_num, by norm_num, by norm_num,
    zpow_le_one_of_nonpos₀ (by norm_num) (by norm_num), one_lt_zpow₀ (by norm_num) (by norm_num),
    zpow_le_one_of_nonpos₀ (by norm_num) (by norm_num), one_le_zpow₀ (by norm_num) (by norm_num),
    by rw [mul_one, sub_self, abs_zero]; positivity, by rw [sub_self, abs_zero]; positivity, by norm_num, by norm_num,
    by norm_num⟩

/-- `abs_round`, `big_ok`, `mul_abs`, `add_abs`, `sub_abs`, `div_abs` and `lit_value` hold at the value 1 and the bits
of 1. The decimal 1 lies from `2 ^ 0` to below `2 ^ 1`, at `2 ^ 52` steps of `2 ^ -52`. -/
theorem absolute_witness :
    Near.magnitude (1 : Rat) ≤ Near.greatest ∧ |((1 : Rat) : ℝ)| ≤ 2 ^ (1023 : ℤ) ∧
      binary64.finite one = true ∧ one < 2 ^ 64 ∧ binary64.value one ≠ 0 ∧
      |(binary64.value one : ℝ) * (binary64.value one : ℝ)| ≤ 2 ^ (1023 : ℤ) ∧
      |(binary64.value one : ℝ) + (binary64.value one : ℝ)| ≤ 2 ^ (1023 : ℤ) ∧
      |(binary64.value one : ℝ) - (binary64.value one : ℝ)| ≤ 2 ^ (1023 : ℤ) ∧
      |(binary64.value one : ℝ) / (binary64.value one : ℝ)| ≤ 2 ^ (1023 : ℤ) ∧
      pow2 0 ≤ (1 : Rat) ∧ (1 : Rat) < pow2 (0 + 1) ∧ (-1022 : Int) ≤ 0 ∧ (0 : Int) ≤ 1022 ∧
      ((2 ^ 52 : Nat) : Rat) - 1 / 2 < 1 * pow2 (52 - 0) ∧ 1 * pow2 (52 - 0) < ((2 ^ 52 : Nat) : Rat) + 1 / 2 := by
  obtain ⟨f, -, v, b⟩ := one_facts
  have vR : (binary64.value one : ℝ) = 1 := by rw [v]; norm_num
  have g1 : (1 : ℝ) ≤ 2 ^ (1023 : ℤ) := one_le_zpow₀ (by norm_num) (by norm_num)
  have g2 : (2 : ℝ) ≤ 2 ^ (1023 : ℤ) := by
    calc (2 : ℝ) = 2 ^ (1 : ℤ) := by norm_num
      _ ≤ 2 ^ (1023 : ℤ) := zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  rw [vR]
  refine ⟨Rat.le_trans (by unfold Near.magnitude; norm_num [pow2]; exact one_le_pow₀ (by norm_num)) Near.pow1023_le,
    by norm_num; exact g1, f, b,
    by rw [v]; norm_num, by norm_num; exact g1, by norm_num; exact g2, by norm_num,
    by norm_num; exact g1, by norm_num [pow2], by norm_num [pow2], by decide, by decide, by norm_num [pow2],
    by norm_num [pow2]⟩

/-- `recip_facts` and `recip_small` hold at the whole 2. `horner_step` and `exp_series` hold at the bits of 0 as `x`
and the bits of 1 as the sum and the coefficient, with `T = C = 1`. -/
theorem exp_witness :
    (2 : Rat) = ((2 : Nat) : Rat) ∧ 2 ≤ 2 ∧ 2 < 2 ^ 53 ∧
      binary64.finite zero = true ∧ binary64.finite one = true ∧ |(binary64.value zero : ℝ)| ≤ 7 / 20 ∧
      |(1 : ℝ)| ≤ 2 ∧ |(binary64.value one : ℝ) - 1| ≤ 6 / 2 ^ 53 ∧ |(1 : ℝ)| ≤ 1 ∧
      |(binary64.value one : ℝ) - 1| ≤ 1 / 2 ^ 53 := by
  obtain ⟨f, -, v, -⟩ := one_facts
  obtain ⟨zf, zv, -⟩ := zero_facts false
  have zbits : zero = binary64.zero false := rfl
  rw [v, zbits, zv]
  exact ⟨by norm_num, by decide, by decide, zf, f, by norm_num, by norm_num, by norm_num, by norm_num, by norm_num⟩

/-- `count_facts`, `left_facts`, `exp_steps` and `exp_bound` hold at the bits of 0, a power from -708 to 709.
`scale_exact` holds at the bits of 1 and the power `p = 0`. -/
theorem exp_bound_witness :
    binary64.finite zero = true ∧ (-708 : ℝ) ≤ (binary64.value zero : ℝ) ∧
      (binary64.value zero : ℝ) ≤ 709 ∧
      one < 2 ^ 64 ∧ binary64.finite one = true ∧ (-1022 : Int) ≤ 0 ∧ (0 : Int) ≤ 1023 ∧
      (2 : ℝ) ^ (-1022 : ℤ) ≤ |(binary64.value one : ℝ) * 2 ^ (0 : ℤ)| ∧
      |(binary64.value one : ℝ) * 2 ^ (0 : ℤ)| < (2 : ℝ) ^ (1024 : ℤ) := by
  obtain ⟨f, -, v, b⟩ := one_facts
  obtain ⟨zf, zv, -⟩ := zero_facts false
  have zbits : zero = binary64.zero false := rfl
  rw [v, zbits, zv]
  refine ⟨zf, by norm_num, by norm_num, b, f, by decide, by decide, ?_, ?_⟩
  · simp only [Rat.cast_one, zpow_zero, mul_one, abs_one]
    exact zpow_le_one_of_nonpos₀ (by norm_num) (by norm_num)
  · simp only [Rat.cast_one, zpow_zero, mul_one, abs_one]
    exact one_lt_zpow₀ (by norm_num) (by norm_num)

/-! ## The logarithm against the real logarithm -/

/-- The bits of 1 meet the hypotheses of `field_of_big`, `logm_normal`, `log_parts`, `log_fold`, `ratio_facts`,
`log_steps` and `log_bound`. 1 times `2 ^ 0` meets those of `int_exact`. The zero-or-normal operations of
`Absolute.lean` hold at 1 and 1. -/
theorem log_witness :
    one < 2 ^ 64 ∧ binary64.finite one = true ∧ 0 < binary64.value one ∧ binary64.sign one = false ∧
      binary64.field one ≠ 0 ∧ pow2 (-1022) ≤ binary64.value one ∧
      Functions.le one Functions.zero = false ∧ Functions.finite one = true ∧
      (1 : Int).natAbs < 2 ^ 53 ∧ (-1074 : Int) ≤ 0 ∧ (0 : Int) ≤ 970 ∧
      ((1 : Rat) = 0 ∨ (2 : ℝ) ^ (-1022 : ℤ) ≤ |((1 : Rat) : ℝ)|) ∧ |((1 : Rat) : ℝ)| ≤ 2 ^ (1023 : ℤ) ∧
      ((binary64.value one : ℝ) * (binary64.value one : ℝ) = 0 ∨
        (2 : ℝ) ^ (-1022 : ℤ) ≤ |(binary64.value one : ℝ) * (binary64.value one : ℝ)|) ∧
      |(binary64.value one : ℝ) * (binary64.value one : ℝ)| ≤ 2 ^ (1023 : ℤ) ∧
      ((binary64.value one : ℝ) + (binary64.value one : ℝ) = 0 ∨
        (2 : ℝ) ^ (-1022 : ℤ) ≤ |(binary64.value one : ℝ) + (binary64.value one : ℝ)|) ∧
      |(binary64.value one : ℝ) + (binary64.value one : ℝ)| ≤ 2 ^ (1023 : ℤ) ∧ binary64.value one ≠ 0 ∧
      ((binary64.value one : ℝ) / (binary64.value one : ℝ) = 0 ∨
        (2 : ℝ) ^ (-1022 : ℤ) ≤ |(binary64.value one : ℝ) / (binary64.value one : ℝ)|) ∧
      |(binary64.value one : ℝ) / (binary64.value one : ℝ)| ≤ 2 ^ (1023 : ℤ) := by
  obtain ⟨f, s, v, b⟩ := one_facts
  obtain ⟨zf, zv, -⟩ := zero_facts false
  have zbits : zero = binary64.zero false := rfl
  have notLe : Functions.le one Functions.zero = false := by
    unfold Functions.le Format.le
    rw [zbits, Floor.lt_finite one _ f zf, Round.eq_finite one _ f zf, zv, v]
    decide
  have vR : (binary64.value one : ℝ) = 1 := by rw [v]; norm_num
  have g0 : (2 : ℝ) ^ (-1022 : ℤ) ≤ 1 := zpow_le_one_of_nonpos₀ (by norm_num) (by norm_num)
  have g1 : (1 : ℝ) ≤ 2 ^ (1023 : ℤ) := one_le_zpow₀ (by norm_num) (by norm_num)
  have g2 : (2 : ℝ) ≤ 2 ^ (1023 : ℤ) := le_trans (by norm_num) ExpBound.k_le
  rw [vR]
  refine ⟨b, f, by rw [v]; decide, s, one_field_ne,
    by rw [v]; norm_num [pow2]; exact inv_le_one_of_one_le₀ (one_le_pow₀ (by norm_num)), notLe,
    by rw [Bits.finite_field]; exact f, by decide, by decide, by decide, ?_, ?_, ?_, ?_, ?_, ?_,
    by rw [v]; decide, ?_, ?_⟩ <;> norm_num
  · exact g0
  · exact g1
  · exact g0
  · exact g1
  · exact le_trans g0 (by norm_num)
  · exact g2
  · exact g0
  · exact g1

/-- Zero bits and the real 0 meet the hypotheses of `log_series`, and with the bits of 1 those of `log_horner`. 0
meets those of `log_tail` and `poly_bounds`. A power of 0, a ratio of 0 and `LN = l2 = 0.7` meet those of
`log_sum_ok` and `log_combine`. -/
theorem log_series_witness :
    binary64.finite zero = true ∧ binary64.finite one = true ∧ |(0 : ℝ)| ≤ 1 / 32 ∧
      |(binary64.value zero : ℝ) - 0| ≤ 1 / 2 ^ 54 ∧ |(1 : ℝ)| ≤ 2 ∧
      |(binary64.value one : ℝ) - 1| ≤ 4 / 2 ^ 53 ∧ |(1 : ℝ)| ≤ 1 ∧ |(binary64.value one : ℝ) - 1| ≤ 1 / 2 ^ 53 ∧
      |(0 : ℝ)| ≤ 17158 / 100000 ∧ (0 : ℝ) ≤ 0 ∧ (0 : ℝ) ≤ 3 / 100 ∧
      ((0 : ℝ) = 0 ∨ 1 ≤ |(0 : ℝ)|) ∧ |(0 : ℝ)| ≤ 1100 ∧ (69 / 100 : ℝ) ≤ 7 / 10 ∧ (7 / 10 : ℝ) ≤ 7 / 10 ∧
      |(0 : ℝ) - 0 * (7 / 10)| ≤ |(0 : ℝ) * (7 / 10)| * (1 / 2 ^ 53) ∧ ((0 : ℝ) = 0 ∨ 1 / 2 ^ 58 ≤ |(0 : ℝ)|) ∧
      |(0 : ℝ)| ≤ 36 / 100 ∧ (6931 / 10000 : ℝ) ≤ 7 / 10 ∧ |(7 / 10 : ℝ) - 7 / 10| ≤ 1 / 2 ^ 55 ∧
      (0 : ℝ) < 7 / 10 ∧ |(0 : ℝ) - 0| ≤ 4 / 2 ^ 53 * |(0 : ℝ)| ∧ (1 : ℝ) ≤ 1 ∧ (1 : ℝ) ≤ 103 / 100 ∧
      |(0 : ℝ) - 2 * 0 * 1| ≤ 2 * |(0 : ℝ)| * (82 / 10 / 2 ^ 53) ∧ |(1 : ℝ) - 1| ≤ 4 / 2 ^ 53 ∧
      |(0 : ℝ) - 2 * 0| ≤ |2 * (0 : ℝ)| * (1 / 2 ^ 53) ∧ |(0 : ℝ) - 0 * 1| ≤ |(0 : ℝ) * 1| * (1 / 2 ^ 53) ∧
      |(0 : ℝ) - (0 + 0)| ≤ |(0 : ℝ) + 0| * (1 / 2 ^ 53) := by
  obtain ⟨f, -, v, -⟩ := one_facts
  obtain ⟨zf, zv, -⟩ := zero_facts false
  have zbits : zero = binary64.zero false := rfl
  rw [zbits, zv, v]
  refine ⟨zf, f, ?_⟩
  norm_num

/-! ## The functions over the logarithm -/

/-- The bits of `-1 / 2` meet the hypotheses of `near_minus_one`. The bits of 1 meet those of `log_size`,
`log10_bound`, `log1p_outer` and `log1p_bound`. `w = x = 1` meets those of `log_near`. A value of 0, a sum of 2, a
ratio of 0 and `η = 0` meet those of `ratio_near` and `log1p_combine`. -/
theorem log_family_witness :
    binary64.finite (binary64.round (-1 / 2)) = true ∧ binary64.round (-1 / 2) < 2 ^ 64 ∧
      (-1 : ℝ) < (binary64.value (binary64.round (-1 / 2)) : ℝ) ∧
      (binary64.value (binary64.round (-1 / 2)) : ℝ) ≤ -1 / 2 ∧
      one < 2 ^ 64 ∧ binary64.finite one = true ∧ 0 < binary64.value one ∧
      (-1 : ℝ) < (binary64.value one : ℝ) ∧ (binary64.value one : ℝ) ≤ 2 ^ (1022 : ℤ) ∧
      ((binary64.value one : ℝ) < -1 / 4 ∨ 1 / 4 < (binary64.value one : ℝ)) ∧
      (0 : ℝ) < 1 ∧ |(1 : ℝ) - 1| ≤ 1 * (1 / 2 ^ 53) ∧
      |(0 : ℝ)| ≤ 1 / 4 ∧ |(2 : ℝ) - (2 + 0)| ≤ (2 + 0) * (1 / 2 ^ 53) ∧
      |(0 : ℝ) - 0 / 2| ≤ |(0 : ℝ) / 2| * (1 / 2 ^ 53) + 0 ∧
      (0 : ℝ) ≤ 0 ∧ |(0 : ℝ) - 0| ≤ 2001 / 1000 / 2 ^ 53 * |(0 : ℝ)| + 0 ∧ (1 : ℝ) ≤ 1 ∧
      (1 : ℝ) ≤ 103 / 100 ∧ |(0 : ℝ) - 2 * 0 * 1| ≤ 2 * |(0 : ℝ)| * (82 / 10 / 2 ^ 53) ∧
      |(1 : ℝ) - 1| ≤ 4 / 2 ^ 53 ∧ |(0 : ℝ) - 2 * 0| ≤ |2 * (0 : ℝ)| * (1 / 2 ^ 53) + 0 ∧
      |(0 : ℝ) - 0 * 1| ≤ |(0 : ℝ) * 1| * (1 / 2 ^ 53) + 0 := by
  obtain ⟨hf, -, hv, hb⟩ := round_exact true 1 (-1) (by decide) (by decide) (by decide) (by decide)
  have e : signOf true * ((1 : Nat) : Rat) * pow2 (-1) = -1 / 2 := by norm_num [signOf, pow2]
  rw [e] at hf hv hb
  obtain ⟨f, -, v, b⟩ := one_facts
  have g : (1 : ℝ) ≤ 2 ^ (1022 : ℤ) := one_le_zpow₀ (by norm_num) (by norm_num)
  rw [hv, v]
  refine ⟨hf, hb, ?_, ?_, b, f, by decide, ?_, ?_, ?_⟩
  · norm_num
  · norm_num
  · norm_num
  · push_cast
    exact g
  · norm_num

/-- The bits of 1 meet the hypotheses of `log2_bound`, and 1 is at least 1. `l = c = 1`, `P = 0` and every other
value 0 meet those of `log2_combine`. -/
theorem log2_witness :
    one < 2 ^ 64 ∧ binary64.finite one = true ∧ 0 < binary64.value one ∧ (1 : ℝ) ≤ (binary64.value one : ℝ) ∧
      (0 : ℝ) < 1 ∧ |(1 : ℝ) * 1 - 1| ≤ 1 / 2 ^ 55 ∧ (0 : ℝ) ≤ 0 ∧ (0 : ℝ) < 1 ∧
      |(0 : ℝ) - 0 * 1| ≤ 1 / 2 ^ 48 * (0 * 1) ∧ |(0 : ℝ) - 0 * 1| ≤ |(0 : ℝ) * 1| * (1 / 2 ^ 53) ∧
      (0 : ℝ) ≤ 1 / 2 ^ 60 ∧ |(0 : ℝ) - (((0 : ℤ) : ℝ) + 0)| ≤ |((0 : ℤ) : ℝ) + 0| * (1 / 2 ^ 53) + 0 := by
  obtain ⟨f, -, v, b⟩ := one_facts
  rw [v]
  refine ⟨b, f, by decide, ?_⟩
  norm_num

/-! ## The power -/

/-- The bits of 1, as the base and as the power, meet the hypotheses of `pow_bound`. `P = l = y = T = t = s = 0`,
`η = 0` and `r = 1` meet those of `pow_product`, `pow_step` and `pow_combine`. -/
theorem pow_witness :
    one < 2 ^ 64 ∧ binary64.finite one = true ∧ 0 < binary64.value one ∧
      (-707 : ℝ) ≤ (binary64.value one : ℝ) * Real.log (binary64.value one : ℝ) ∧
      (binary64.value one : ℝ) * Real.log (binary64.value one : ℝ) ≤ 708 ∧
      |(0 : ℝ) - 0| ≤ 1 / 2 ^ 48 * |(0 : ℝ)| ∧ |(0 : ℝ) * 0| ≤ 708 ∧ (0 : ℝ) ≤ 1 / 2 ^ 60 ∧
      |(0 : ℝ) * 0 - 0 * 0| ≤ 1 / 2 ^ 48 * |(0 : ℝ) * 0| ∧ (-707 : ℝ) ≤ 0 * 0 ∧
      |(0 : ℝ) - 0 * 0| ≤ |(0 : ℝ) * 0| * (1 / 2 ^ 53) + 0 ∧ |(0 : ℝ)| ≤ 708 ∧
      |(0 : ℝ) - 0| ≤ 104 / 100 / 2 ^ 48 * |(0 : ℝ)| + 0 ∧ |(1 : ℝ) - Real.exp 0| ≤ 1 / 2 ^ 49 * Real.exp 0 := by
  obtain ⟨f, -, v, b⟩ := one_facts
  rw [v]
  refine ⟨b, f, by decide, ?_⟩
  norm_num

/-! ## The functions over the exponential -/

/-- The bits of 1 meet the hypotheses of `exp2_bound`. `f = fh = t = s = 0`, `c = l = 7 / 10`, `η = 0` and `r = 1`
meet those of `exp2_frac`, `exp2_scale` and `exp2_zero`. -/
theorem exp2_witness :
    one < 2 ^ 64 ∧ binary64.finite one = true ∧ (-1021 : ℝ) ≤ (binary64.value one : ℝ) ∧
      (binary64.value one : ℝ) ≤ 1022 ∧
      (0 : ℝ) ≤ 0 ∧ (0 : ℝ) < 1 ∧ (0 : ℝ) < 7 / 10 ∧ (7 / 10 : ℝ) ≤ 7 / 10 ∧
      |(7 / 10 : ℝ) - 7 / 10| ≤ 1 / 2 ^ 55 ∧ (0 : ℝ) ≤ 1 / 2 ^ 60 ∧ |(0 : ℝ) - 0| ≤ |(0 : ℝ)| * (1 / 2 ^ 53) + 0 ∧
      |(0 : ℝ) - 0 * (7 / 10)| ≤ |(0 : ℝ) * (7 / 10)| * (1 / 2 ^ 53) + 0 ∧ |(0 : ℝ) - 0| ≤ 1 / 2 ^ 51 ∧
      |(1 : ℝ) - Real.exp 0| ≤ 1 / 2 ^ 49 * Real.exp 0 := by
  obtain ⟨f, -, v, b⟩ := one_facts
  rw [v]
  refine ⟨b, f, ?_⟩
  norm_num

/-- The bits of 1 meet the hypotheses of `expm1_bound`. The bits of 0 as the power, the bits of 1 as the sum, `S = 1`
and `k = 2` meet those of `expm1_step` and `expm1_steps`. -/
theorem expm1_witness :
    binary64.finite one = true ∧ (-708 : ℝ) ≤ (binary64.value one : ℝ) ∧ (binary64.value one : ℝ) ≤ 708 ∧
      binary64.finite zero = true ∧ |(binary64.value zero : ℝ)| ≤ 1 / 2 ∧ 2 ≤ (2 : ℕ) ∧ (2 : ℕ) ≤ 100 ∧
      one < 2 ^ 64 ∧ |(1 : ℝ)| ≤ 3 / 2 ∧ |(binary64.value one : ℝ) - 1| ≤ 3 / 2 ^ 53 := by
  obtain ⟨f, -, v, b⟩ := one_facts
  obtain ⟨zf, zv, -⟩ := zero_facts false
  have zbits : zero = binary64.zero false := rfl
  rw [zbits, zv, v]
  refine ⟨f, ?_, ?_, zf, ?_, by decide, by decide, b, ?_⟩ <;> norm_num

/-- `P = 0`, `k = 2`, `S = s = a = 1`, `d = m = 0` and `η = 0` meet the hypotheses of `expm1_step_real`. They meet
those of `expm1Real_near`, `expm1_size` and `expm1_inner` with `r = 0`. `P = 1`, `x = exp 1` and `r = exp 1 - 1`
meet those of `expm1_far`. -/
theorem expm1_real_witness :
    |(0 : ℝ)| ≤ 1 / 2 ∧ (2 : ℝ) ≤ 2 ∧ |(1 : ℝ)| ≤ 3 / 2 ∧ |(1 : ℝ) - 1| ≤ 3 / 2 ^ 53 ∧ (0 : ℝ) ≤ 0 ∧
      (0 : ℝ) ≤ 1 / 2 ^ 60 ∧ |(0 : ℝ) - 0 / 2| ≤ |(0 : ℝ) / 2| * (1 / 2 ^ 53) + 0 ∧
      |(0 : ℝ) - 0 * 1| ≤ |(0 : ℝ) * 1| * (1 / 2 ^ 53) + 0 ∧ |(1 : ℝ) - (1 + 0)| ≤ |(1 : ℝ) + 0| * (1 / 2 ^ 53) + 0 ∧
      |(0 : ℝ) * 1 - (Real.exp 0 - 1)| ≤ |(0 : ℝ)| * (1 / 2 ^ 60) ∧
      ((1 : ℝ) < -1 / 2 ∨ 1 / 2 < (1 : ℝ)) ∧ |Real.exp 1 - Real.exp 1| ≤ 1 / 2 ^ 49 * Real.exp 1 ∧
      |(Real.exp 1 - 1) - (Real.exp 1 - 1)| ≤ |Real.exp 1 - 1| * (1 / 2 ^ 53) + 0 := by
  have e : 0 < Real.exp 1 := Real.exp_pos 1
  refine ⟨by norm_num, by norm_num, by norm_num, by norm_num, le_refl _, by norm_num, by norm_num, by norm_num,
    by norm_num, by simp, by norm_num, ?_, ?_⟩
  · rw [sub_self, abs_zero]
    positivity
  · rw [sub_self, abs_zero, add_zero]
    positivity

/-! ## The sine and the cosine -/

/-- `t = 0` meets the hypothesis of `trig_taylor`. The bits of 0 as `x`, `s` and `c`, with `X = T = C = 0`, meet
those of `horner_wide`. -/
theorem trig_witness :
    |(0 : ℝ)| ≤ 1 ∧ binary64.finite zero = true ∧ |(0 : ℝ)| ≤ 13 / 20 ∧
      |(binary64.value zero : ℝ) - 0| ≤ 1 / 2 ^ 53 ∧ |(0 : ℝ)| ≤ 2 ∧ |(binary64.value zero : ℝ) - 0| ≤ 20 / 2 ^ 53 ∧
      |(0 : ℝ)| ≤ 1 / 2 := by
  obtain ⟨zf, zv, -⟩ := zero_facts false
  have zbits : zero = binary64.zero false := rfl
  rw [zbits, zv]
  refine ⟨by norm_num, zf, ?_⟩
  norm_num

/-- The bits of 0 meet the hypotheses of `sin_small`, `cos_small`, `quadrant_facts`, `trig_parts`, `sin_bound`,
`cos_bound` and `tan_bound` together. -/
theorem trig_bound_witness :
    zero < 2 ^ 64 ∧ binary64.finite zero = true ∧ |(binary64.value zero : ℝ)| ≤ 4 / 5 ∧
      |(binary64.value zero : ℝ)| ≤ 2 ^ 40 ∧
      4 * (1 / 2 ^ 43 + |(binary64.value zero : ℝ)| / 2 ^ 52) ≤ |Real.cos (binary64.value zero : ℝ)| := by
  obtain ⟨zf, zv, zb⟩ := zero_facts false
  have zbits : zero = binary64.zero false := rfl
  rw [zbits, zv]
  refine ⟨zb, zf, by norm_num, by norm_num, ?_⟩
  rw [Rat.cast_zero, Real.cos_zero]
  norm_num

/-- The bits of `2 * 10 ^ 15` meet the hypotheses of `trig_far`. -/
theorem trig_far_witness :
    ∃ a : Nat, a < 2 ^ 64 ∧ binary64.finite a = true ∧ (10 : ℝ) ^ 15 < |(binary64.value a : ℝ)| := by
  obtain ⟨f, b, v⟩ := Absolute.lit_value 2.0e15 8000000000000000 50 (by norm_num [pow2]) (by norm_num [pow2])
    (by decide) (by decide) (by norm_num [pow2]) (by norm_num [pow2])
  refine ⟨_, b, f, ?_⟩
  rw [v]
  push_cast [pow2]
  norm_num

/-- `A = 0`, with `K = 0`, `h = 15707963 / 10 ^ 7` and each rounded value exact, meets the hypotheses of
`reduce_real`. `n = N = 0` and `d = D = 1`, with `ε = 2 ^ -43` and `r = 0`, meet those of `quotient_near` and
`quotient_round`. -/
theorem reduce_witness :
    let h : ℝ := 15707963 / 10 ^ 7
    (15707963 / 10 ^ 7 ≤ h ∧ h ≤ 15707964 / 10 ^ 7 ∧ |(0 : ℝ)| ≤ 2 ^ 40 ∧ (0 : ℝ) ≤ 0 ∧ (0 : ℝ) ≤ 1 / 2 ^ 60 ∧
      |1 / h - 1 / h| ≤ 1 / 2 ^ 54 ∧ |(0 : ℝ) - 0 * (1 / h)| ≤ |0 * (1 / h)| * (1 / 2 ^ 53) + 0 ∧
      |(0 : ℝ) - 0| ≤ 1 / 2 ∧ |h - h| ≤ 1 / 2 ^ 53 ∧ |(0 : ℝ)| ≤ 1 / 2 ^ 53 ∧ |h + 0 - h| ≤ 1 / 10 ^ 20 ∧
      |(0 : ℝ) - 0 * h| ≤ |0 * h| * (1 / 2 ^ 53) + 0 ∧ |(0 : ℝ) - (0 - 0)| ≤ |(0 : ℝ) - 0| * (1 / 2 ^ 53) + 0 ∧
      |(0 : ℝ) - 0 * 0| ≤ |(0 : ℝ) * 0| * (1 / 2 ^ 53) + 0) ∧
    (|(0 : ℝ) - 0| ≤ 1 / 2 ^ 43 ∧ |(1 : ℝ) - 1| ≤ 1 / 2 ^ 43 ∧ |(0 : ℝ)| ≤ 1 ∧ (1 : ℝ) / 2 ^ 43 ≤ 1 / 2 ^ 43 ∧
      4 * (1 / 2 ^ 43) ≤ |(1 : ℝ)| ∧ |(1 : ℝ)| ≤ 1 ∧ (0 : ℝ) ≤ 1 / 2 ^ 60 ∧
      |(0 : ℝ) - 0 / 1| ≤ |(0 : ℝ) / 1| * (1 / 2 ^ 53) + 0) := by
  intro h
  refine ⟨⟨le_refl _, by norm_num [h], ?_⟩, ?_⟩ <;> norm_num

/-! ## The arc tangent -/

/-- The bits of 0 meet the hypotheses of `atan_bound`, `atanSize_bound`, `atanUnit_bound` and `atan_arc`. With the
bits of 1 as the sum, they meet those of `arc_close`. -/
theorem atan_witness :
    zero < 2 ^ 64 ∧ binary64.finite zero = true ∧ -(1 / 2 ^ 60) ≤ (binary64.value zero : ℝ) ∧
      (binary64.value zero : ℝ) ≤ 1 + 1 / 2 ^ 40 ∧ |(binary64.value zero : ℝ)| ≤ 4143 / 10000 ∧
      binary64.finite one = true ∧
      |(binary64.value one : ℝ) - AtanBound.atanSum ((binary64.value zero : ℝ) * (binary64.value zero : ℝ))| ≤
        8 / 2 ^ 53 ∧
      |AtanBound.atanSum ((binary64.value zero : ℝ) * (binary64.value zero : ℝ))| ≤ 2 := by
  obtain ⟨zf, zv, zb⟩ := zero_facts false
  obtain ⟨onef, -, onev, -⟩ := one_facts
  have zbits : zero = binary64.zero false := rfl
  rw [zbits, zv, onev]
  refine ⟨zb, zf, by norm_num, by norm_num, by norm_num, onef, ?_, ?_⟩ <;> norm_num [AtanBound.atanSum]

/-- `R = 1 / 2`, with `d = R - 1`, `e = R + 1` and `η = 0`, meets the hypotheses of `fold_real`. The reals 0 meet
those of `horner_narrow` with the bits of 0. -/
theorem fold_witness :
    (4142 / 10000 : ℝ) ≤ 1 / 2 ∧ (1 / 2 : ℝ) ≤ 1 + 1 / 2 ^ 40 ∧ (0 : ℝ) ≤ 1 / 2 ^ 60 ∧
      |(-1 / 2 : ℝ) - (1 / 2 - 1)| ≤ |(1 / 2 : ℝ) - 1| * (1 / 2 ^ 53) + 0 ∧
      |(3 / 2 : ℝ) - (1 / 2 + 1)| ≤ |(1 / 2 : ℝ) + 1| * (1 / 2 ^ 53) + 0 ∧
      |(0 : ℝ)| ≤ 1 / 5 ∧ |(binary64.value zero : ℝ) - 0| ≤ 1 / 2 ^ 53 ∧ |(0 : ℝ)| ≤ 2 ∧
      |(binary64.value zero : ℝ) - 0| ≤ 8 / 2 ^ 53 ∧ |(0 : ℝ)| ≤ 1 := by
  obtain ⟨-, zv, -⟩ := zero_facts false
  have zbits : zero = binary64.zero false := rfl
  rw [zbits, zv]
  norm_num

/-- The bits of 0 meet the hypotheses of `below_one` and `asin_bound`. `t = T = 1` with `ε = 0` meets those of
`sqrt_rel`. `X = Q = 2` with `δ = η = 0` meets those of `arctan_rel_far` and `arctan_rel`. -/
theorem arc_witness :
    |(binary64.value zero : ℝ)| < 1 ∧ zero < 2 ^ 64 ∧ binary64.finite zero = true ∧
      (0 : ℝ) < 1 ∧ |(1 : ℝ) - 1| ≤ 0 * 1 ∧
      (2 : ℝ) ≤ 2 ∧ (0 : ℝ) ≤ 0 ∧ (0 : ℝ) ≤ 1 / 4 ∧ |(2 : ℝ) - 2| ≤ 0 * 2 + 0 ∧ |(2 : ℝ) - 2| ≤ 0 * |(2 : ℝ)| + 0 := by
  obtain ⟨zf, zv, zb⟩ := zero_facts false
  have zbits : zero = binary64.zero false := rfl
  rw [zbits, zv]
  refine ⟨by norm_num, zb, zf, ?_⟩
  norm_num

/-- `S = 0`, `m = p = 1` and `η = 0` meet the hypotheses of `asin_real`. Then `t = 1`, `w = 1` and `q = 0` meet the
hypotheses it states in turn. -/
theorem asin_witness :
    |(0 : ℝ)| ≤ 1 - 1 / 2 ^ 53 ∧ (0 : ℝ) ≤ 1 / 2 ^ 200 ∧
      |(1 : ℝ) - (1 - 0)| ≤ |(1 : ℝ) - 0| * (1 / 2 ^ 53) + 0 ∧ |(1 : ℝ) - (1 + 0)| ≤ |(1 : ℝ) + 0| * (1 / 2 ^ 53) + 0 ∧
      |(1 : ℝ) - 1 * 1| ≤ |(1 : ℝ) * 1| * (1 / 2 ^ 53) + 0 ∧ |(1 : ℝ) - Real.sqrt 1| ≤ 1 / 2 ^ 50 * Real.sqrt 1 ∧
      |(0 : ℝ) - 0 / 1| ≤ |(0 : ℝ) / 1| * (1 / 2 ^ 53) + 0 := by
  rw [Real.sqrt_one]
  norm_num

/-- `b = 0` meets the hypotheses of `half_angle`. `q = X = 1` with `δ = η = 0` meets those of `sqrt_holder` and
`sqrt_near`. `b = 0`, `m = p = 1` and `η = 0` meet those of `acos_real`, and `q = 1` meets the hypothesis it states.
The bits of 0 meet those of `root_near`, `clamp_facts` and `acos_bound`. -/
theorem acos_witness :
    (-1 : ℝ) < 0 ∧ (0 : ℝ) ≤ 1 ∧ (0 : ℝ) ≤ 0 ∧ (0 : ℝ) ≤ 1 / 2 ∧ |(1 : ℝ) - 1| ≤ 0 * 1 + 0 ∧
      (1 : ℝ) / 2 ^ 53 ≤ 1 + 0 ∧ (0 : ℝ) ≤ 1 / 2 ^ 250 ∧
      |(1 : ℝ) - (1 - 0)| ≤ |(1 : ℝ) - 0| * (1 / 2 ^ 53) + 0 ∧ |(1 : ℝ) - (1 + 0)| ≤ |(1 : ℝ) + 0| * (1 / 2 ^ 53) + 0 ∧
      |(1 : ℝ) - 1 / 1| ≤ |(1 : ℝ) / 1| * (1 / 2 ^ 53) + 0 ∧ zero < 2 ^ 64 ∧ binary64.finite zero = true := by
  obtain ⟨zf, -, zb⟩ := zero_facts false
  have zbits : zero = binary64.zero false := rfl
  rw [zbits]
  refine ⟨by norm_num, by norm_num, le_refl _, by norm_num, by norm_num, by norm_num, by norm_num, by norm_num,
    by norm_num, by norm_num, zb, zf⟩

/-- `A = 1` meets the hypothesis of `arcsin_ratio` and `arg_right`. `A = -1` with `D = 0` meets those of
`arg_left_up`, and with `D = -1` those of `arg_left_down`. The bits of 0 over the bits of 1 meet those of
`atan_quotient`, and the bits of 0 over the bits of 0 meet those of `atan2_bound`. -/
theorem atan2_witness :
    (0 : ℝ) < 1 ∧ (-1 : ℝ) < 0 ∧ (0 : ℝ) ≤ 0 ∧ (-1 : ℝ) < 0 ∧ binary64.finite zero = true ∧
      binary64.finite one = true ∧ binary64.value one ≠ 0 ∧
      |(binary64.value zero : ℝ) / (binary64.value one : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ) ∧
      |(binary64.value zero : ℝ) / (binary64.value zero : ℝ)| ≤ (2 : ℝ) ^ (1023 : ℤ) := by
  obtain ⟨zf, zv, -⟩ := zero_facts false
  obtain ⟨onef, -, onev, -⟩ := one_facts
  have zbits : zero = binary64.zero false := rfl
  rw [zbits, zv, onev]
  refine ⟨by norm_num, by norm_num, le_refl _, by norm_num, zf, onef, by norm_num, ?_, ?_⟩ <;> norm_num

end Arith.Hypotheses
