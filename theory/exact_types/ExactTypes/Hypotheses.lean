import ExactTypes.Word
import ExactTypes.Limbs
import ExactTypes.Integer
import ExactTypes.Shift
import ExactTypes.Product
import ExactTypes.Karatsuba
import ExactTypes.Multiply
import ExactTypes.Fermat
import ExactTypes.Fourier
import ExactTypes.Transform
import ExactTypes.Divide
import ExactTypes.Gcd
import ExactTypes.Decimal
import ExactTypes.Hash
import ExactTypes.Line
import ExactTypes.Record
import ExactTypes.DoubleFields
import ExactTypes.DecimalDouble
import ExactTypes.Edouble
import ExactTypes.Arm
import ExactTypes.Widths

/-!
# exact_types, the tests of the hypotheses

Each theorem of `Word.lean`, `Limbs.lean`, `Integer.lean`, `Shift.lean`, `Product.lean`, `Karatsuba.lean`,
`Multiply.lean`, `Fermat.lean`, `Fourier.lean`, `Transform.lean`, `Divide.lean`, `Gcd.lean`, `Decimal.lean`,
`Hash.lean`, `Line.lean`, `Record.lean`, `DoubleFields.lean`, `DecimalDouble.lean`, `Edouble.lean`, `Arm.lean` and
`Widths.lean` holds under its hypotheses. This file gives witnesses: values where all the hypotheses of a theorem hold
at the same time. Thus no theorem holds only because no value meets its hypotheses.

The witnesses of `addSigned_spec`, `add_spec`, `subtract_spec`, `compare_spec`, `equal_spec` and `shiftLeft_spec` are
5, -3 and 0 at a width of 2 limbs. `fromI64_spec` and `zero_valid` give that each one is `valid`.
-/

namespace ExactTypes.Hypotheses

open ExactTypes.Limbs ExactTypes.Integer ExactTypes.Shift ExactTypes.Product ExactTypes.Karatsuba ExactTypes.Multiply
  ExactTypes.Fermat ExactTypes.Fourier ExactTypes.Transform ExactTypes.Divide ExactTypes.Gcd

/-! ## The population count -/

/-- `bitSum_toNat` takes a count of 64 bits or fewer. 64 is one. -/
theorem bitSum_witness : (64 : Nat) ≤ 64 := Nat.le_refl 64

/-! ## The limbs -/

/-- `add_step` and `sub_step` take a carry or a borrow of 0 or 1. 0 and 1 are each one. -/
theorem step_witness : (0#64).toNat ≤ 1 ∧ (1#64).toNat ≤ 1 := by decide

/-- `addChain_value` and `subChain_value` take two arrays of one length and a carry of 0 or 1. -/
theorem chain_witness : [1#32, 2#32].length = [3#32, 4#32].length ∧ (1#64).toNat ≤ 1 := by decide

/-- `value_take_succ` takes an index below the length, and `value_take_lt` takes a count up to the length. -/
theorem take_witness : 1 < [1#32, 2#32].length ∧ 2 ≤ [1#32, 2#32].length := by decide

/-- `compareAt_value`, `compare_value`, `overflowsAt_value` and `overflows_value` take two arrays of the length `n`,
and a count up to `n`. -/
theorem compare_witness : [1#32, 2#32].length = 2 ∧ [3#32, 4#32].length = 2 ∧ 2 ≤ 2 := by decide

/-- `used_facts` takes a count up to the length. -/
theorem used_witness : 2 ≤ [1#32, 0#32].length := by decide

/-! ## The signed integer -/

/-- `fromI64_spec` takes a width of 2 limbs or more. 2 is one. -/
theorem width_witness : 2 ≤ 2 := Nat.le_refl 2

/-- `valid_cases`, `addSigned_spec`, `add_spec`, `subtract_spec`, `compare_spec`, `equal_spec` and `shiftLeft_spec` take
`valid` integers. 5, -3 and 0 at a width of 2 limbs are each one. -/
theorem valid_witness : (fromI64 2 5#64).valid 2 ∧ (fromI64 2 (-3#64)).valid 2 ∧ (zero 2).valid 2 :=
  ⟨(fromI64_spec 2 _ width_witness).1, (fromI64_spec 2 _ width_witness).1, (zero_valid 2).1⟩

/-- `addSigned_spec` takes the sign of the right integer, or the opposite sign. Each one meets it. -/
theorem sign_witness :
    ((fromI64 2 (-3#64)).sign = (fromI64 2 (-3#64)).sign ∨ (fromI64 2 (-3#64)).sign = -(fromI64 2 (-3#64)).sign) ∧
      (-(fromI64 2 (-3#64)).sign = (fromI64 2 (-3#64)).sign ∨
        -(fromI64 2 (-3#64)).sign = -(fromI64 2 (-3#64)).sign) :=
  ⟨Or.inl rfl, Or.inr rfl⟩

/-- `settle_parts` takes the sign -1 or 1. 1 is one. `bit_cases` takes a bit of 0 or 1. 1 is one. -/
theorem settle_witness : ((1 : Int) = -1 ∨ (1 : Int) = 1) ∧ (1 : Nat) ≤ 1 := by decide

/-- The zero of a width of 2 limbs meets the hypotheses of `meets_ok`. -/
theorem meets_ok_witness :
    [0#32, 0#32].length = 2 ∧ ((0 : Int) = -1 ∨ (0 : Int) = 0 ∨ (0 : Int) = 1) ∧
      ((0 : Int) = 0 ↔ value [0#32, 0#32] = 0) ∧ (0 : Int) * (value [0#32, 0#32] : Int) = 0 ∧
      -((2 ^ (32 * 2) : Nat) : Int) < 0 ∧ (0 : Int) < ((2 ^ (32 * 2) : Nat) : Int) := by
  decide

/-- The sum `2 ^ 64` does not fit a width of 2 limbs. It meets the hypothesis of `meets_fail`. -/
theorem meets_fail_witness :
    ¬ (-((2 ^ (32 * 2) : Nat) : Int) < ((2 ^ 64 : Nat) : Int) ∧
      ((2 ^ 64 : Nat) : Int) < ((2 ^ (32 * 2) : Nat) : Int)) := by
  decide

/-! ## The shift to the left -/

/-- `leadingZeros_bounds` takes a limb that is not zero, and `leadingZeros_steps` takes a limb that `k` shifts bring to
bit 31. The limb 1 meets each, with 31 shifts. -/
theorem leading_witness : (1#32 ≠ 0#32) ∧ 2 ^ 31 ≤ (1#32).toNat * 2 ^ 31 := by decide

/-- `digit_shift_low` takes a limb below `whole`, and `digit_high` takes an integer below `2 ^ (32 * used)` and a limb
from `used` up. -/
theorem digit_witness : 0 < 1 ∧ 5 < 2 ^ (32 * 1) ∧ 1 ≤ 1 := by decide

/-- `source_limb` and `shiftValue_digit` take a magnitude below `2 ^ (32 * used)` and a part below 32. -/
theorem source_witness : value [5#32] < 2 ^ (32 * 1) ∧ 3 < 32 := by decide

/-- `shiftValue_congr` takes two lists that agree at the source and below. A list meets it with itself. -/
theorem congr_witness : ∀ i, i ≤ 1 → [1#32, 2#32].getD i 0 = [1#32, 2#32].getD i 0 := fun _ _ => rfl

/-- `getD_set` takes an index below the length. `zeroBelow_getD` takes a count up to the length. -/
theorem set_witness : 0 < [1#32].length ∧ 1 ≤ [1#32, 2#32].length := by decide

/-- `shiftWalk_getD` takes a start of the length of the source, a walk inside it, and agreement below the walk. The
source itself meets each, with `whole` 1 and one step. -/
theorem walk_witness :
    [1#32, 2#32].length = [1#32, 2#32].length ∧ 1 + 1 ≤ [1#32, 2#32].length ∧
      ∀ i, i < 1 + 1 → [1#32, 2#32].getD i 0 = [1#32, 2#32].getD i 0 :=
  ⟨rfl, by decide, fun _ _ => rfl⟩

/-- `bitLength_bounds` takes limbs of the width, with a used count above 0. 5 at a width of 2 limbs meets it. -/
theorem bitLength_witness : [5#32, 0#32].length = 2 ∧ 0 < usedAt [5#32, 0#32] 2 := by decide

/-- `fits_iff` takes a length of 1 or more and an integer in `[2 ^ (length - 1), 2 ^ length)`. 5 with the length 3
meets it. -/
theorem fits_witness : 1 ≤ 3 ∧ 2 ^ (3 - 1) ≤ 5 ∧ 5 < 2 ^ 3 := by decide

/-! ## The long product -/

/-- `sumTo_zero`, `sumTo_congr` and `sumTo_extend` take terms of 0 over a range, or two sums that agree over it. The
sum of 0 meets each, with itself. -/
theorem sum_witness :
    (∀ k, k < 2 → (fun _ => (0 : Nat)) k = (fun _ => (0 : Nat)) k) ∧
      (∀ k, 1 ≤ k → k < 1 + 1 → (fun _ => (0 : Nat)) k = 0) :=
  ⟨fun _ _ => rfl, fun _ _ _ => rfl⟩

/-- `value_sum` takes a count up to the length. -/
theorem value_sum_witness : [1#32, 2#32].length ≤ 2 := by decide

/-- `cauchy` takes a count above 0 for the right side, and two sides that are 0 from their counts up. The sides 3 and
4, with the count 1 each, meet it. -/
theorem cauchy_witness :
    0 < 1 ∧ (∀ a, 1 ≤ a → (if a < 1 then 3 else 0) = 0) ∧ (∀ k, 1 ≤ k → (if k < 1 then 4 else 0) = 0) :=
  ⟨by decide, fun a _ => by simp only [show ¬ a < 1 by omega, ↓reduceIte],
    fun k _ => by simp only [show ¬ k < 1 by omega, ↓reduceIte]⟩

/-- `mulStep_value` and `columnRun_value` take an accumulator and a sum below `2 ^ 128`. 0 and 5 meet each. -/
theorem mulStep_witness : (0#64).toNat * 2 ^ 64 + (0#64).toNat + (5#64).toNat < 2 ^ 128 := by decide

/-- `productColumns_value` takes a count of products below `2 ^ 64` that bounds each column, and an accumulator of at
most the count times `2 ^ 32`. Two left limbs and one right limb meet it, with the count 2. -/
theorem columns_witness :
    2 < 2 ^ 64 ∧ (∀ c, lastOf [1#32, 2#32].length c + 1 - firstOf [3#32].length c ≤ 2) ∧
      (0#64).toNat * 2 ^ 64 + (0#64).toNat ≤ 2 * 2 ^ 32 :=
  ⟨by decide,
    fun c => by simp only [List.length_cons, List.length_nil]; unfold lastOf firstOf; split <;> split <;> omega,
    by decide⟩

/-- `longProduct_value` takes a left side of fewer than `2 ^ 64` limbs, and `colSum_full` takes two sides that are not
empty. Two left limbs and one right limb meet each. -/
theorem product_witness : [1#32, 2#32].length < 2 ^ 64 ∧ 0 < [1#32, 2#32].length ∧ 0 < [3#32].length := by decide

/-- `getD_past` takes an index from the length up. -/
theorem past_witness : [1#32].length ≤ 1 := by decide

/-- `carry_step`, `carryRun_value` and `borrowRun_value` take a carry or a borrow of 0 or 1, and `step_witness` gives
each. `accumulate_value` and `deduct_value` take a shorter side. One limb against two limbs meets each. -/
theorem accumulate_witness : [1#32].length ≤ [1#32, 2#32].length := by decide

/-! ## Karatsuba and the slices -/

/-- `value_cut`, `value_take_add` and `halfSum_value` take a cut inside the limbs, with the low half at most the high
half. `value_take_small` also takes a magnitude below `2 ^ (32 * k)`. The cut 1 in 3 limbs meets each. -/
theorem cut_witness :
    1 ≤ [1#32, 2#32, 0#32].length ∧ 2 * 1 ≤ [1#32, 2#32, 0#32].length ∧ value [1#32, 0#32] < 2 ^ (32 * 1) := by
  decide

/-- `carry_zero` takes a sum below `p`, and `borrow_zero` takes a part at most `x` and a difference below `p`. -/
theorem carry_witness : 3 + 4 * 0 = 3 ∧ 3 < 4 ∧ 1 + 2 = 3 + 4 * 0 ∧ 1 < 4 ∧ 2 ≤ 3 := by decide

/-- `mul_lt_pows` takes two numbers below their bounds. -/
theorem pows_witness : 2 < 3 ∧ 4 < 5 := by decide

/-- `karatsuba_value`, `slicesRun_value` and `ordered_value` take a `mult` that gives each product.
`longProduct_multiplies` gives that `longProduct` is one. `karatsuba_value` also takes two sides of a count of 2 or
more. -/
theorem karatsuba_witness :
    Multiplies longProduct ∧ [1#32, 2#32].length = 2 ∧ [3#32, 4#32].length = 2 ∧ 2 ≤ 2 ∧ 2 * 2 < 2 ^ 64 :=
  ⟨longProduct_multiplies, by decide, by decide, by decide, by decide⟩

/-- `slicesRun_value` takes a result of the full count. The result holds the first `start` limbs of the left side
times the right side, and the steps reach the end of the left side. Three left limbs and two right limbs meet it from
0. -/
theorem slices_witness :
    [1#32, 2#32, 3#32].length + [4#32, 5#32].length < 2 ^ 64 ∧
      (List.replicate 5 0#32).length = [1#32, 2#32, 3#32].length + [4#32, 5#32].length ∧
      value (List.replicate 5 0#32) = value ([1#32, 2#32, 3#32].take 0) * value [4#32, 5#32] ∧
      [1#32, 2#32, 3#32].length ≤ 0 + 3 * [4#32, 5#32].length := by
  decide

/-- `ordered_value`, `productIn_value` and `productIn_fuel` take a threshold of 4 or more, as the C asserts.
`ORIOR_EXACT_KARATSUBA_LIMBS` is 32 by default. -/
theorem threshold_witness : 4 ≤ 32 := by decide

/-- `value_inj` takes two magnitudes of one count and one value. A magnitude meets it with itself. -/
theorem inj_witness : [1#32, 2#32].length = [1#32, 2#32].length ∧ value [1#32, 2#32] = value [1#32, 2#32] := by decide

/-! ## The product of two integers -/

/-- `rungs_gives`, `multiply_meets` and `multiply_transform_sound` take a transform that meets `Gives` below a bound
of `2 ^ 64` or less. A transform that never meets its workspace meets it, and so does long multiplication in the place
of the transform. Long multiplication also always gives the product, as `rungs_some` and `multiply_transform_sound`
take. -/
theorem transform_witness :
    Gives (2 ^ 64) (fun _ _ => none) ∧ Gives (2 ^ 64) (fun left right => some (longProduct left right)) ∧
      ∀ left right : List (BitVec 32),
        ((fun left right => some (longProduct left right)) left right : Option (List (BitVec 32))).isSome := by
  refine ⟨?_, ?_, fun _ _ => rfl⟩
  · intro _ _ _ _ h
    cases h
  · intro left right _ hs h
    cases h
    exact longProduct_value left right (by omega)

/-- `used_bounds` takes a magnitude above 0 of `width` limbs. 5 at a width of 2 limbs meets it. -/
theorem used_bounds_witness : [5#32, 0#32].length = 2 ∧ 0 < value [5#32, 0#32] := by decide

/-- `sign_product`, `fits_of_lt` and `not_fits` take a sign of -1 or 1, and a magnitude below or at least `p`. -/
theorem sign_witness_product : ((1 : Int) = -1 ∨ (1 : Int) = 1) ∧ 3 < 4 ∧ 4 ≤ 5 := by decide

/-- `multiply_meets` and `multiply_transform_sound` take a width with one limb more below `2 ^ 64`. They and
`multiply_spec` take two `valid` integers. 5 and -3 at a width of 2 limbs meet them. -/
theorem multiply_witness : 2 + 1 < 2 ^ 64 ∧ (fromI64 2 5#64).valid 2 ∧ (fromI64 2 (-3#64)).valid 2 :=
  ⟨by decide, (fromI64_spec 2 _ width_witness).1, (fromI64_spec 2 _ width_witness).1⟩

/-! ## The Fermat ring -/

/-- `same_symm`, `same_trans`, `same_add`, `same_sub` and `same_mul` take integers that are the same in the ring.
`2 ^ 32 + 2` and 1 are the same in the ring of 1 limb, by `same_of_eq` with a multiple of 1. -/
theorem same_witness : Same 1 (2 ^ 32 + 2) 1 := same_of_eq 1 _ _ 1 (by decide)

/-- `ringAdd_spec`, `ringSubtract_spec`, `ringNegate_spec`, `scratch_value` and `ringShift_spec` take elements of the
ring. 5 and `2 ^ 32` are elements of the ring of 1 limb, and 5 is below `32 * 1`. -/
theorem ring_witness : 1 ≤ 1 ∧ InRing 1 [5#32, 0#32] ∧ InRing 1 [0#32, 1#32] ∧ 5 < 32 * 1 :=
  ⟨Nat.le_refl 1, ⟨rfl, by decide⟩, ⟨rfl, by decide⟩, by decide⟩

/-- `value_top`, `mend_value` and `scratch_digit` take `limbs + 1` limbs and a part below 32. `value_take_mod` and
`value_drop_div` take a cut at or below the count of limbs. `orAt_getD` takes an index below the count of limbs. -/
theorem top_witness : [5#32, 0#32].length = 1 + 1 ∧ 5 < 32 ∧ 1 ≤ [5#32, 0#32].length ∧ 0 < [5#32, 0#32].length := by
  decide

/-- `borrowRun_wide` takes a borrow in up to `2 ^ 32`. `2 ^ 32` is one. -/
theorem borrow_witness : (BitVec.ofNat 64 (2 ^ 32)).toNat ≤ 2 ^ 32 := by decide

/-- `settle_spec` takes `limbs + 1` limbs with an integer below `3 * 2 ^ n`. `5 + 2 * 2 ^ 32` at 1 limb is one, with
a top limb of 2. -/
theorem ring_settle_witness : 1 ≤ 1 ∧ [5#32, 2#32].length = 1 + 1 ∧ value [5#32, 2#32] < 3 * 2 ^ (32 * 1) := by decide

/-- `mod_mul_low` takes a low part below `n`. 3 and 4 meet it. -/
theorem low_witness : 3 < 4 := by decide

/-- `shiftScratch_getD` takes a scratch of zeros with room for the loop. 4 zeros meet 2 steps at a whole shift of 0. -/
theorem scratch_witness :
    (∀ i, (List.replicate 4 0#32).getD i 0 = 0#32) ∧ 2 + 0 + 1 ≤ (List.replicate 4 0#32).length := by
  refine ⟨fun i => ?_, by decide⟩
  simp only [List.getD_eq_getElem?_getD, List.getElem?_replicate]
  split <;> rfl

/-- `fold_spec` takes a scratch of `2 * limbs + 2` limbs with an integer below `2 ^ n * 2 ^ n`. `1 + 2 * 2 ^ 32` at 1
limb is one. -/
theorem fold_witness :
    [1#32, 2#32, 0#32, 0#32].length = 2 * 1 + 2 ∧
      value [1#32, 2#32, 0#32, 0#32] < 2 ^ (32 * 1) * 2 ^ (32 * 1) := by decide


/-! ## The Fourier transform -/

/-- `total_single` takes one term that is not 0. The term 5 at 1, below 3, meets it. -/
theorem single_witness : 1 < 3 ∧ ∀ k, k < 3 → k ≠ 1 → (fun k => if k = 1 then (5 : Int) else 0) k = 0 :=
  ⟨by decide, fun k _ h => by simp [h]⟩

/-- `total_pairs` takes a power of 2 that is -1. `orthogonal` takes a depth of 1 or more and a root with
`r * 2 ^ d = 2 * n`. At 1 limb, `2 ^ 32` is -1, and the root 16 at a depth of 2 meets them. -/
theorem root_witness : Same 1 (pw (32 * 1)) (-1) ∧ 1 ≤ 2 ∧ 16 * 2 ^ 2 = 2 * (32 * 1) :=
  ⟨same_pow_n 1, by decide, by decide⟩

/-- `odd_part` takes a number above 0 and at or below its bound. 6 meets it. -/
theorem odd_witness : 0 < 6 ∧ 6 ≤ 6 := by decide

/-- `rev_top`, `rev_rev`, `reorder_spec` and `reorder_all` take an index below `2 ^ d`. `rev_shift`, `rev_block` and
`reverseLoop_eq` take a count of bits at or below the depth. The index 3 and 1 bit at a depth of 2 meet them. -/
theorem rev_witness : 3 < 2 ^ (1 + 1) ∧ 3 < 2 ^ 2 ∧ 1 ≤ 2 ∧ 1 < 2 ∧ 2 ≤ 2 ^ 2 := by decide

/-- `butterfly_spec`, `steps_spec`, `blocks_spec`, `stage_step`, `stages_spec` and `fourier_spec` take elements of
the ring and two places that differ. They also take a root with `rootBits * 2 ^ (depth - 1) = 2 * n * q + n`. The
element 5 at 1 limb, the root 16 at a depth of 2 and a `q` of 0 meet them. `stages_spec` gives the transforms at
stage 0 that `stage_step` takes. -/
theorem fourier_witness :
    (∀ _ : Nat, InRing 1 [5#32, 0#32]) ∧ (0 : Nat) ≠ 1 ∧ 16 * 2 ^ (2 - 1) = 2 * (32 * 1) * 0 + 32 * 1 ∧ 0 < 2 ∧
      Spectrum 1 16 2 (num (fun _ => [5#32, 0#32])) (stages 1 16 (2 ^ 2) (reorder 2 (fun _ => [5#32, 0#32]) (2 ^ 2)) 0)
        0 :=
  ⟨fun _ => ring_witness.2.1, by decide, by decide, by decide,
    (stages_spec 1 16 2 0 (Nat.le_refl 1) (by decide) _ (fun _ => ring_witness.2.1) 0 (by decide)).2⟩


/-! ## The product by the Fermat transform -/

/-- `hits` takes a count above 0, a sum below twice the count and an index below the count. 5 and 1 at a count of 4
meet it. -/
theorem hits_witness : 0 < 4 ∧ 5 < 2 * 4 ∧ 1 < 4 := by decide

/-- `cyclic` takes a depth of 1 or more, a root with `r * 2 ^ d = 2 * n` and an index below `2 ^ d`. `wrap` and
`negacyclic` take a weight with `e * D = n` and an index below `D`. At 1 limb, the root 16 at a depth of 2, and the
weight 8 in 4 parts meet them. -/
theorem cyclic_witness : 1 ≤ 2 ∧ 16 * 2 ^ 2 = 2 * (32 * 1) ∧ 1 < 2 ^ 2 ∧ 8 * 4 = 32 * 1 ∧ 1 < 4 := by decide

/-- `dvd_small` takes a modulus above 0 that divides a value inside it. `same_small` takes an element at or below
`2 ^ n` and a value from 0 up to `2 ^ n` that is the same. 0 in 5, and 5 at 1 limb, meet them. -/
theorem small_witness :
    (0 : Int) < 5 ∧ (5 : Int) ∣ 0 ∧ -(5 : Int) < 0 ∧ (0 : Int) < 5 ∧ 5 ≤ 2 ^ (32 * 1) ∧ (0 : Int) ≤ 5 ∧
      (5 : Int) ≤ ((2 ^ (32 * 1) : Nat) : Int) ∧ Same 1 ((5 : Nat) : Int) 5 :=
  ⟨by decide, Int.dvd_zero 5, by decide, by decide, by decide, by decide, by decide, same_refl 1 5⟩

/-- `belowZero_iff` and `magnitude` take an element of a ring of 1 limb or more. `magnitude` also takes a value that is
the same and is inside `2 ^ (32 * inner - 2)`. The element 5 at 1 limb and the value 5 meet them. -/
theorem magnitude_witness :
    1 ≤ 1 ∧ InRing 1 [5#32, 0#32] ∧ Same 1 (value [5#32, 0#32]) 5 ∧ -((2 ^ (32 * 1 - 2) : Nat) : Int) < 5 ∧
      (5 : Int) < ((2 ^ (32 * 1 - 2) : Nat) : Int) :=
  ⟨Nat.le_refl 1, ring_witness.2.1, same_of_eq' 1 _ _ (by decide), by decide, by decide⟩

/-- `addAt_value` takes an added array that ends inside the sum, with a total that fits. 5 at limb 1 of three zeros
meets it. -/
theorem addAt_witness :
    1 + [5#32].length ≤ [0#32, 0#32, 0#32].length ∧
      value [0#32, 0#32, 0#32] + value [5#32] * 2 ^ (32 * 1) < 2 ^ (32 * [0#32, 0#32, 0#32].length) := by decide

/-- `foldRun_spec` takes a ring of 1 limb or more, fuel for each limb and an element of the ring. Three limbs, fuel of
3 and the element 0 at 1 limb meet it. -/
theorem foldRun_witness : 1 ≤ 1 ∧ [5#32, 7#32, 9#32].length ≤ 3 ∧ InRing 1 [0#32, 0#32] :=
  ⟨Nat.le_refl 1, by decide, ⟨rfl, by decide⟩⟩

/-- `round_up` takes a step above 0, and `pow_dvd_of_le` takes two powers of 2 in order. 32, `2 ^ 1` and `2 ^ 3` meet
them. `ceilLog_bound` takes a power of 2 below twice the value. `2 ^ 0` and 1 meet it. -/
theorem round_witness : 0 < 32 ∧ 2 ^ 1 ≤ 2 ^ 3 ∧ 2 ^ 0 < 2 * 1 := by decide

/-- `weigh_spec` takes an inner ring of 1 limb or more, a piece at or below it and a piece inside the element. Piece 1
of 1 limb of `[5, 7, 0]` in a ring of 2 limbs meets it. -/
theorem weigh_witness : 1 ≤ 2 ∧ 1 ≤ 2 ∧ (1 + 1) * 1 ≤ [5#32, 7#32, 0#32].length := by decide

/-- `total_bound` takes terms inside `M`. `term_bound` takes a factor from 0 below `X` and a factor inside `X`.
`nega_bound` takes pieces from 0 below `X`, and `geometric` takes a base of 2 or more. The terms 1 inside 1, the
factors 2 and -3 inside 4, the pieces 2 below 4 and the base 2 meet them. -/
theorem bound_witness :
    (∀ m, m < 3 → -(1 : Int) ≤ (fun _ => (1 : Int)) m ∧ (fun _ => (1 : Int)) m ≤ 1) ∧
      (0 : Int) ≤ 2 ∧ (2 : Int) < 4 ∧ -(4 : Int) < -3 ∧ (-3 : Int) < 4 ∧
      (∀ m : Nat, 0 ≤ (fun _ => (2 : Int)) m ∧ (fun _ => (2 : Int)) m < 4) ∧ 2 ≤ 2 :=
  ⟨fun _ _ => by simp, by decide, by decide, by decide, by decide, fun _ => by simp, by decide⟩

/-- `same_mul_both` takes two pairs that are the same. 5 and 5, and 7 and 7, meet it. -/
theorem both_witness : Same 1 5 5 ∧ Same 1 7 7 := ⟨same_refl 1 5, same_refl 1 7⟩

/-- `fold_term`, `coefficient_spec` and `forward_in` take an inner ring of 1 limb or more, a depth of 1 or more and a
step with `n = 2 ^ depth * w`. They take elements of the ring and pieces that are the same as the weighed elements.
They also take products that are the same as the products of the forward transforms. At 1 limb, a depth of 1 and a
step of 16, elements of 0 meet them, with pieces of 0 and the index 1. -/
theorem coefficient_witness :
    1 ≤ 1 ∧ 1 ≤ 1 ∧ 32 * 1 = 2 ^ 1 * 16 ∧ (∀ i : Nat, InRing 1 ((fun _ => [0#32, 0#32]) i)) ∧
      (∀ i, i < 2 ^ 1 → Same 1 (num (fun _ => [0#32, 0#32]) i)
        (num (fourier 1 (2 * 16) 1 (fun _ => [0#32, 0#32])) i * num (fourier 1 (2 * 16) 1 (fun _ => [0#32, 0#32])) i)) ∧
      (∀ m, m < 2 ^ 1 → Same 1 (num (fun _ => [0#32, 0#32]) m) ((fun _ => (0 : Int)) m * pw (m * 16))) ∧
      1 < 2 ^ 1 := by
  have zin : ∀ i : Nat, InRing 1 ((fun _ => [0#32, 0#32]) i) := fun _ => ringZero_in 1
  have z0 : ∀ i, num (fun _ => [0#32, 0#32]) i = 0 := fun _ => rfl
  refine ⟨Nat.le_refl 1, Nat.le_refl 1, by decide, zin, fun i hi => ?_, fun m _ => ?_, by decide⟩
  · have f := (fourier_spec 1 (2 * 16) 1 0 (Nat.le_refl 1) (by decide) _ zin).2 i hi
    rw [total_zero _ _ (fun k _ => by simp only [z0, Int.zero_mul])] at f
    have p := same_mul_both 1 _ _ _ _ f f
    rw [Int.mul_zero] at p
    rw [z0]
    exact same_symm _ _ _ p
  · rw [z0, Int.zero_mul]
    exact same_refl 1 0

/-- `spread_spec` takes a ring of 1 limb or more, pieces of 1 limb or more, and coefficients in the ring that are the
same as values inside `2 ^ (32 * inner - 2)`. It also takes room for each coefficient and a sum that fits. One
coefficient 5 at 1 limb, pieces of 1 limb and sums of 3 limbs meet it. -/
theorem spread_witness :
    1 ≤ 1 ∧ 1 ≤ 1 ∧
      (∀ i, i < 1 → InRing 1 ((fun _ => [5#32, 0#32]) i) ∧ Same 1 (value ((fun _ => [5#32, 0#32]) i)) 5 ∧
        -((2 ^ (32 * 1 - 2) : Nat) : Int) < 5 ∧ (5 : Int) < ((2 ^ (32 * 1 - 2) : Nat) : Int)) ∧
      (∀ i, i < 1 → i * 1 + (1 + 1) ≤ 3) ∧ 2 ^ (32 * 1 - 2) * (2 ^ (32 * 1)) ^ 1 ≤ 2 ^ (32 * 3) :=
  ⟨Nat.le_refl 1, Nat.le_refl 1,
    fun _ _ => ⟨ring_witness.2.1, magnitude_witness.2.2.1, magnitude_witness.2.2.2⟩,
    fun i hi => by omega, by decide⟩

/-- With all its products, `allSome` holds. -/
theorem allSome_of (points : Nat → Option (List (BitVec 32))) (h : ∀ i, (points i).isSome = true) :
    ∀ n, allSome points n = true
  | 0 => rfl
  | n + 1 => by simp only [allSome, allSome_of points h n, h n, Bool.and_self]

/-- `ringStep` with a depth below 2, a pool that meets its blocks and a base that always gives a product, gives an
element. -/
theorem step_some (mult : Nat → List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32)))
    (base : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32))) (depthOf : Nat → Nat)
    (met : Nat → Bool) (limbs : Nat) (left right : List (BitVec 32)) (hd : depthOf limbs < 2) (hm : met limbs = true)
    (hb : ∀ l r, (base l r).isSome = true) : (ringStep mult base depthOf met limbs left right).isSome = true := by
  unfold ringStep
  by_cases t : left.getD limbs 0 ≠ 0 ∨ right.getD limbs 0 ≠ 0
  · rw [ite_eq_left_of_eq_true _ _ (eq_true t)]
    split <;> rfl
  · rw [ite_eq_right_of_eq_false _ _ (eq_false t), ite_eq_left_of_eq_true _ _ (eq_true hd),
      ite_eq_left_of_eq_true _ _ (eq_true hm)]
    have e := hb (left.take limbs) (right.take limbs)
    cases hp : base (left.take limbs) (right.take limbs) with
    | none => rw [hp] at e; cases e
    | some product => rfl

/-- `allSome_spec` takes products that all exist. Two products of `[0]` meet it. `top_cases` takes an element of the
ring, and the element 5 at 1 limb meets it. -/
theorem allSome_witness : allSome (fun _ => some [0#32]) 2 = true ∧ InRing 1 [5#32, 0#32] :=
  ⟨rfl, ring_witness.2.1⟩

/-- `pieces_value` takes pieces that tile the limbs, `limbs + 1` limbs and a value below `2 ^ (32 * limbs)`. `[5, 7,
0]` in 2 pieces of 1 limb meets it. `coefficient_small` takes an inner ring that holds two pieces, the depth and 2
bits. Pieces of 1 limb at a depth of 1 in 3 limbs meet it. -/
theorem pieces_witness :
    2 * 1 = 2 ∧ [5#32, 7#32, 0#32].length = 2 + 1 ∧ value [5#32, 7#32, 0#32] < 2 ^ (32 * 2) ∧
      2 * (32 * 1) + 1 + 2 ≤ 32 * 3 := by decide

/-- The ring product of the recursion one level deep at depth 0 below 65 limbs. -/
theorem depth_small (n : Nat) (hn : n ≤ 64) : fermatDepth n = 0 := by
  unfold fermatDepth
  rw [fermatCost]
  simp only [hn, ↓reduceIte]

/-- `transformCore_spec` and `transformRun_spec` take a ring product that gives the product, and parts that divide the
limbs. They take an inner ring that holds two pieces, elements below `2 ^ n`, and a transform that gives an element.
The ring product one level deep, 2 limbs at a depth of 1 with an inner ring of 3 limbs, and 5 on each side meet
them. `transformRun` has the inner ring of 3 limbs. -/
theorem core_witness :
    RingGives (ringMultiply (ladder 4 2 true) fermatDepth (fun _ _ => true) 1) ∧ 1 ≤ 2 ∧ 1 ≤ 1 ∧ 2 % 2 ^ 1 = 0 ∧
      32 * 3 = 2 ^ 1 * 48 ∧ 2 * (32 * (2 / 2 ^ 1)) + 1 + 2 ≤ 32 * 3 ∧ 2 * 3 < 2 ^ 64 ∧
      2 * (innerBitsOf 64 (2 / 2 ^ 1 * 32) 1 / 32) < 2 ^ 64 ∧ InRing 2 [5#32, 0#32, 0#32] ∧
      value [5#32, 0#32, 0#32] < 2 ^ (32 * 2) ∧
      (transformCore (ringMultiply (ladder 4 2 true) fermatDepth (fun _ _ => true) 1) true 2 1 3 48 (2 * 48)
        (2 * (32 * 3)) [5#32, 0#32, 0#32] [5#32, 0#32, 0#32]).isSome = true ∧
      transformRun (ringMultiply (ladder 4 2 true) fermatDepth (fun _ _ => true) 1) true 2 1 [5#32, 0#32, 0#32]
          [5#32, 0#32, 0#32] =
        transformCore (ringMultiply (ladder 4 2 true) fermatDepth (fun _ _ => true) 1) true 2 1 3 48 (2 * 48)
          (2 * (32 * 3)) [5#32, 0#32, 0#32] [5#32, 0#32, 0#32] := by
  have pt : ∀ a b, (ringMultiply (ladder 4 2 true) fermatDepth (fun _ _ => true) 1 3 a b).isSome = true :=
    fun a b => step_some _ _ _ _ 3 a b (by rw [depth_small 3 (by decide)]; decide) rfl (fun _ _ => rfl)
  refine ⟨ringMultiply_gives _ (ladder_gives (2 ^ 64) (Nat.le_refl _) 4 (by decide) 2 true) fermatDepth
    fermatDepth_splits _ 1, by decide, by decide, by decide, by decide, by decide, by decide, by decide,
    ⟨rfl, by decide⟩, by decide, ?_, rfl⟩
  unfold transformCore
  have all : allSome (points (ringMultiply (ladder 4 2 true) fermatDepth (fun _ _ => true) 1) 3 (2 * 48) 1
      (2 / 2 ^ 1) 48 [5#32, 0#32, 0#32] [5#32, 0#32, 0#32]) (2 ^ 1) = true :=
    allSome_of _ (fun _ => pt _ _) _
  rw [all]
  rfl

/-- `depthLoop_inv` takes a first trial of 2 or more and a best below `2 ^ 64` at depth 0. `top_cost` takes a cost
below all ones. The trial 2, the best 0 and a test that holds meet them. -/
theorem depth_witness :
    2 ≤ 2 ∧ (0, 0).1 < 2 ^ 64 ∧ ((0, 0) : Nat × Nat).2 = 0 ∧
      (if _ : True then (0 : Nat) else 2 ^ 64 - 1) < 2 ^ 64 - 1 := by decide

/-- `productLimbs_bounds` takes fewer than `2 ^ 56` used limbs, and 5 meets it. `gives_mono` takes a rung that gives
below a bound at or above the low bound. `transform_gives` takes a threshold of 4 or more. `limbs_product` below
`2 ^ 64` and 4 meet them. -/
theorem product_bound_witness :
    5 < 2 ^ 56 ∧ Gives (2 ^ 64) (ladder 4 2 true) ∧ 2 ^ 56 ≤ 2 ^ 64 ∧ 4 ≤ 4 :=
  ⟨by decide, ladder_gives (2 ^ 64) (Nat.le_refl _) 4 (by decide) 2 true, by decide, by decide⟩

/-- `multiply_meets_transform` takes a width that keeps the sides below `2 ^ 56` limbs, a threshold of 4 or more and
two `valid` integers. 5 and -3 at a width of 2 limbs meet it. -/
theorem multiply_transform_witness :
    2 + 2 ≤ 2 ^ 56 ∧ 4 ≤ 4 ∧ (fromI64 2 5#64).valid 2 ∧ (fromI64 2 (-3#64)).valid 2 :=
  ⟨by decide, by decide, multiply_witness.2.1, multiply_witness.2.2⟩

/-! ## The division -/

/-- `join_value` and `narrow_value` take words below `2 ^ 32`, and 1 and 2 are two. `div_mod_of` takes a divisor
above 0, a remainder below it and a sum, and 7 over 3 meets it. `getD_map_range` takes an index below the count.
`value_map_range` takes the digits of an integer, and the limb 0 of the integer 0 meets it. -/
theorem words_witness :
    (1#64).toNat < 2 ^ 32 ∧ (2#64).toNat < 2 ^ 32 ∧ 0 < 3 ∧ 1 < 3 ∧ 2 * 3 + 1 = 7 ∧ 0 < 1 ∧
      ∀ k, k < 1 → (0#32).toNat = digit 0 k := by decide

/-- `value_top` and `compareUsed_spec` take a used count above 0 and up to the length, under a limb that is not 0.
`[5]` with a count of 1 meets them. -/
theorem order_witness : 0 < 1 ∧ 1 ≤ [5#32].length ∧ [5#32].getD (1 - 1) 0 ≠ 0 := by decide

/-- `shortDivide_value` takes a divisor above 0 and below `2 ^ 32`, and a carry below it. The divisor 3 and the carry
0 meet it. `mulSub_step` and `mulSub_value` take an estimate and a carry below `2 ^ 32`, a borrow of 0 or 1, and two
arrays of one length. -/
theorem short_witness :
    0 < (3#64).toNat ∧ (3#64).toNat < 2 ^ 32 ∧ (0#64).toNat < (3#64).toNat ∧ (0#64).toNat < 2 ^ 32 ∧
      (0#64).toNat ≤ 1 ∧ [1#32].length = [2#32].length := by decide

/-- `dec_value` takes a word above 0, `add_value` a sum below `2 ^ 64`, and `mul_value` two words below `2 ^ 32`. 1
and 2 meet them. -/
theorem estimate_words_witness :
    0 < (1#64).toNat ∧ (1#64).toNat + (2#64).toNat < 2 ^ 64 ∧ (1#64).toNat < 2 ^ 32 ∧ (2#64).toNat < 2 ^ 32 := by
  decide

/-- The leading limb `2 ^ 31`, the head 0 and the digit 0 meet the hypotheses of `refine_spec`. Its other limbs are 0.
The estimate 0, the rest 0 and a fuel of 1 meet the hypotheses of its loop. -/
theorem refine_witness :
    0 < (2147483648#64).toNat ∧ (2147483648#64).toNat < 2 ^ 32 ∧ (0#64).toNat < 2 ^ 32 ∧ (0 : Nat) < 2 ^ 32 ∧
      (0 : Nat) < ((2147483648#64).toNat + 1) * 2 ^ 32 ∧
      (∀ e lo, e < 2 ^ 32 → e * (2147483648#64).toNat + lo = 0 → lo * 2 ^ 32 + (0#64).toNat < e * (0#64).toNat →
        0 < e) ∧
      (∀ e, e < 2 ^ 32 → e * ((2147483648#64).toNat * 2 ^ 32 + (0#64).toNat) ≤ 0 * 2 ^ 32 + (0#64).toNat →
        e ≤ 0 + 1) ∧
      (0#64).toNat * (2147483648#64).toNat + (0#64).toNat = 0 ∧ (0#64).toNat < 2 ^ 32 ∧ 0 ≤ (0#64).toNat ∧
      (0#64).toNat < 1 := by
  refine ⟨by decide, by decide, by decide, by decide, by decide, ?_, ?_, by decide, by decide, by decide, by decide⟩
  · intro e lo _ _ h
    simp at h
  · intro e _ h
    simp at h
    omega

/-- `value_top_two` takes a count from 2 up to the length. `place_over`, `place_under`, `place_start` and
`place_head` take the sizes of one place, and small integers meet each. -/
theorem place_numbers_witness :
    (2 ≤ 2 ∧ 2 ≤ [1#32, 2#32].length) ∧
      (1 * (1 + 2 ^ 32 * 0) ≤ 1 ∧ 0 = 0 + 1 * (0 + 2 ^ 32 * 0) ∧ 0 < 1 ∧ 1 * 0 + 0 = 0 ∧ 0 * 2 ^ 32 + 0 < 1 * 1) ∧
      (0 < 1 * (0 + 2 ^ 32 * 1 + 1) ∧ 1 * (0 + 2 ^ 32 * 1) ≤ 2 ^ 32 ∧ 1 ≤ 1 ∧ 1 < 2 ^ 32 ∧
        1 * (1 * 2 ^ 32 + 0) ≤ 1 * 2 ^ 32 + 0) ∧
      (1 * 2 ^ 32 * 0 ≤ 0 ∧ 0 < 1 * 2 ^ 32 * (0 + 1) ∧ 0 * 0 ≤ 0) ∧
      (1 * 2 ^ 32 * 0 ≤ 0 ∧ 0 < 1 * 2 ^ 32 ∧ 1 < 1 * 2 ^ 32 * (0 + 1)) := by decide

/-- `knuthEstimate_spec`, `place_pos` and `knuthStep_spec` take the facts of one place. The divisor `[0, 2 ^ 31]` and
the window `[0, 0, 0]` meet them. -/
theorem place_witness : Place [0#32, 2147483648#32] [0#32, 0#32, 0#32] :=
  ⟨by decide, by decide, by decide, by decide⟩

/-- `back_borrow` and `back_clear` take the sums of the add back. A base of 4, a divisor of 3 and a window of 2 meet
each, with the estimate 1 for the first and 0 for the second. `loop_eq` takes two sums, and zeros meet it. -/
theorem back_witness :
    (3 + 1 * 3 = 2 + 4 * (1 + 0) ∧ 2 = 2 + 4 * 0 ∧ 2 + 4 * 1 = 3 + 3 ∧ 3 * 0 + 2 = 2 ∧ 3 < 4 ∧ 2 < 4 ∧ 1 ≤ 1 ∧
        0 ≤ 1 ∧ 1 ≤ 0 + 1 ∧ 0 < 1 + 0) ∧
      (2 + 0 * 3 = 2 + 4 * (0 + 0) ∧ 2 = 2 + 4 * 0 ∧ 3 * 0 + 2 = 2 ∧ 0 < 3 ∧ 0 ≤ 0 ∧ 2 / 3 = 0 ∧ 0 + 0 ≤ 0) ∧
      (3 * 0 + 0 = 0 ∧ 0 + 1 * 0 + 3 * 0 * (1 * 2 ^ 32) = 0) := by decide

/-- `knuthLoop_spec` takes a divisor of 2 limbs or more with its top bit at 1, and a running remainder below the
divisor. The divisor `[0, 2 ^ 31]`, the remainder `[0, 0]`, no quotient and no places meet it. -/
theorem loop_witness :
    2 ≤ [0#32, 2147483648#32].length ∧ 2 ^ 31 ≤ ([0#32, 2147483648#32].getD (2 - 1) 0).toNat ∧
      0 + [0#32, 2147483648#32].length ≤ [0#32, 0#32].length ∧
      value [0#32, 0#32] < value [0#32, 2147483648#32] * 2 ^ (32 * 0) ∧
      value [0#32, 0#32] + value [0#32, 2147483648#32] * value ([] : List (BitVec 32)) * 2 ^ (32 * 0) = 0 := by
  decide

/-- `shiftUp_value` takes limbs below `2 ^ (32 * used)` and a part below 32, and `shiftDown_digit` and
`shiftOut_value` take a part below 32. `[1]` with 1 used limb and a part of 1 meets them. `shifted_div` takes a
shift above 0 and a remainder below the divisor, and 7 over 3 meets it. -/
theorem shift_witness :
    value [1#32] < 2 ^ (32 * 1) ∧ 1 < 32 ∧ 0 < 1 ∧ 1 < 3 * 1 ∧ 1 + 3 * 1 * 2 = 7 * 1 := by decide

/-- `knuth_spec` takes a divisor of 1 limb or more under a limb that is not 0. `compare_trimmed`, `trimmed_lt`,
`usedAt_trimmed`, `trimmed_bounds` and `trimmed_drop` take used limbs. `[2]` meets them. -/
theorem trimmed_witness :
    1 ≤ [2#32].length ∧ [2#32].getD ([2#32].length - 1) 0 ≠ 0 ∧ Trimmed [2#32] ∧ Trimmed [5#32] ∧
      0 < [2#32].length := by
  refine ⟨by decide, by decide, ?_, ?_, by decide⟩ <;> (unfold Trimmed; decide)

/-- `deduct_exact` takes a side of no more limbs and at most the limbs. `accumulate_exact` takes a sum that fits. 3
with 1 meets them. -/
theorem exact_witness :
    [1#32].length ≤ [3#32].length ∧ value [1#32] ≤ value [3#32] ∧ value [3#32] + value [1#32] < 2 ^ (32 * 1) := by
  decide

/-- `limbs_ladder_product` with no transform gives each product. The rung of no transform gives no product. -/
theorem none_gives : Gives (2 ^ 64) (fun _ _ => none) := fun _ _ _ _ h => nomatch h

/-- `ladderProduct_exactly` takes a bound up to `2 ^ 64`, a transform that gives each product and a threshold of 4 or
more. -/
theorem ladder_exactly : Exactly 5 (ladderProduct 0 (fun _ _ => none) 4 2 true) :=
  ladderProduct_exactly 5 (by decide) 0 _ (gives_mono 5 (2 ^ 64) _ none_gives (by decide)) 4 (by decide) 2 true

/-- `downLoop_spec` takes a divisor above 0, the power `2 ^ 32` at or above it, and a product of the divisor and the
guess. The divisor 2 and the guess 1 meet it, with a fuel of 2. `upLoop_spec` takes a remainder and a guess with
their sum, and a quotient that fits the guess. The divisor 2, the remainder 1 and the guess 3 meet it. -/
theorem loops_witness :
    Trimmed [2#32] ∧ Trimmed (basePower 1) ∧ 0 < value [2#32] ∧ value [2#32] ≤ value (basePower 1) ∧
      value [2#32] = value [2#32] * value [1#32] ∧ value [1#32] < 2 ∧ 1 ≤ [1#32].length ∧ Trimmed [1#32] ∧
      value [1#32] + value [2#32] * value [3#32] = 7 ∧ value [1#32] / value [2#32] < 1 ∧
      7 / value [2#32] < 2 ^ (32 * [3#32].length) := by
  refine ⟨?_, (basePower_facts 1).2.2, by decide, by decide, by decide, by decide, by decide, ?_, by decide,
    by decide, by decide⟩ <;> (unfold Trimmed; decide)

/-- `exactError_value` takes a product of at most `t + 1` limbs and at most `2 ^ (32 * t)`. `power_quotient` and
`exactPass_spec` take a divisor of `t` limbs or fewer, and `exactPass_spec` a guess of `t - n + 2` limbs below the
bound. The divisor 2 at `t` = 1 and the guess `[0, 0]` meet them. -/
theorem pass_witness :
    [2#32].length ≤ 1 + 1 ∧ value [2#32] ≤ 2 ^ (32 * 1) ∧ [2#32].length ≤ 1 ∧
      [0#32, 0#32].length = 1 - [2#32].length + 2 ∧ 1 + 2 < 5 := by decide

/-- `newtonApply_length` takes a correction of no more limbs than the guess. -/
theorem apply_witness : [1#32].length ≤ [1#32, 0#32].length := by decide

/-- `limbs_reciprocal` of the divisor 2 at `t` = 1 gives limbs where the pool meets each take. They meet the
hypothesis of `reciprocal_spec`. -/
theorem reciprocal_witness :
    ∃ x, reciprocal (ladderProduct 0 (fun _ _ => none) 4 2 true) (fun _ => true) [2#32] 1 = some x :=
  Option.isSome_iff_exists.mp (by rw [reciprocal]; simp)

/-- `estimate_le` takes a divisor above 0. `quotient_lt` takes a top of `u` limbs and a divisor of `n` limbs from 1
up to `u`. 7 over 2 at one limb meets them. -/
theorem quotient_witness : 0 < 2 ∧ 1 ≤ 1 ∧ 1 ≤ 1 ∧ 7 < 2 ^ (32 * 1) ∧ 2 ^ (32 * (1 - 1)) ≤ 2 := by decide

/-- `newtonEstimate_facts`, `newtonBack_facts` and `newtonSettle_spec` take the top `[7]`, the divisor `[2]`, one
used limb and the reciprocal `2 ^ 31` in 2 limbs. -/
theorem newton_settle_witness :
    1 ≤ [7#32].length ∧ [2147483648#32, 0#32].length = 1 - 1 + 2 ∧ 1 + (1 - 1 + 2) < 5 ∧ [3#32].length + 1 < 5 ∧
      value ([7#32].take 1) = value [7#32] ∧ [2#32].length ≤ 1 ∧
      value [2147483648#32, 0#32] = 2 ^ (32 * 1) / value [2#32] ∧ 2 * 1 + 2 < 5 := by decide

/-- `limbs_divide_newton` of 7 by 2 gives limbs where the pool meets each take. They meet the hypothesis of
`newtonDivide_spec`. -/
theorem newton_witness :
    ∃ out, newtonDivide (ladderProduct 0 (fun _ _ => none) 4 2 true) (fun _ => true) [7#32] [2#32] = some out := by
  obtain ⟨x, hx⟩ := reciprocal_witness
  have c : ¬ compareUsed [7#32] (usedAt [7#32] [7#32].length) [2#32] [2#32].length < 0 := by decide
  have u : usedAt [7#32] [7#32].length = 1 := by decide
  unfold newtonDivide
  rw [ite_eq_right_of_eq_false _ _ (eq_false c), u, hx]
  exact ⟨_, rfl⟩

/-- `limbs_ladder_divide` of 7 by 2 gives limbs where the pool meets the work. They meet the hypothesis of
`ladderDivide_spec`, and the divisor meets that of `ladderDivide_some`. -/
theorem ladder_divide_witness :
    0 < value [2#32] ∧ 2 * [7#32].length + 2 < 5 ∧
      ∃ out, ladderDivide 0 true (newtonDivide (ladderProduct 0 (fun _ _ => none) 4 2 true) (fun _ => true))
        [7#32] [2#32] = some out :=
  ⟨by decide, by decide, Option.isSome_iff_exists.mp (ladderDivide_some 0 _ [7#32] [2#32] (by decide))⟩

/-- `divisor_facts`, `longDivide_spec` and `magnitudeDivide_spec` take two magnitudes of the width and a divisor above
0. 7 and 2 at a width of 1 meet them, below the bound 5. -/
theorem magnitude_divide_witness :
    [7#32].length = 1 ∧ [2#32].length = 1 ∧ 0 < value [2#32] ∧ 2 * 1 + 2 < 5 := by decide

/-- The magnitude division at a width of 2 limbs divides each pair. -/
theorem divides_witness (newtonOnly : Bool) :
    Divides 2 (magnitudeDivide 2 newtonOnly 0 true
      (newtonDivide (ladderProduct 0 (fun _ _ => none) 4 2 true) (fun _ => true))) :=
  fun top bottom htl hbl hv => magnitudeDivide_spec 2 7 _
    (ladderProduct_exactly 7 (by decide) 0 _ (gives_mono 7 (2 ^ 64) _ none_gives (by decide)) 4 (by decide) 2 true)
    (by decide) newtonOnly 0 true _ top bottom htl hbl hv

/-- `tdiv_signs` takes two signs of -1 or 1. `divideBy_spec` takes a division of magnitudes and two `valid`
integers, and `divide_spec` takes a width that keeps the products below `2 ^ 56` limbs and a threshold of 4 or more.
5 and -3 at a width of 2 limbs meet them. -/
theorem divide_witness :
    ((1 : Int) = -1 ∨ (1 : Int) = 1) ∧ ((-1 : Int) = -1 ∨ (-1 : Int) = 1) ∧ 2 * 2 + 3 ≤ 2 ^ 56 ∧ 4 ≤ 4 ∧
      (fromI64 2 5#64).valid 2 ∧ (fromI64 2 (-3#64)).valid 2 :=
  ⟨by decide, by decide, by decide, by decide, multiply_witness.2.1, multiply_witness.2.2⟩

/-! ## The exact division -/

/-- `wordZeros_spec` takes a word with a bit at 1 below the fuel, and 4 with a fuel of 32 meets it. `zeros_lift`
takes a limb with `z` trailing zeros and `z` below 32, and 4 with 2 meets it. `odd_square` takes an odd integer, and
3 meets it. -/
theorem zeros_witness :
    (4#32).toNat % 2 ^ 32 ≠ 0 ∧ 4 % 2 ^ 32 % 2 ^ 2 = 0 ∧ 4 % 2 ^ 32 / 2 ^ 2 % 2 = 1 ∧ 2 < 32 ∧ 3 % 2 = 1 := by
  decide

/-- `trailingFrom_spec` and `trailing_spec` take a magnitude that is not 0, at 0 below the index, and `[4]` from
index 0 meets them. `shiftDownBy_value` takes `width` limbs, and `getD_past` an index at or past the length. -/
theorem trailing_witness :
    [4#32].length = 0 + 1 ∧ value [4#32] % 2 ^ (32 * 0) = 0 ∧ value [4#32] ≠ 0 ∧ [4#32].length = 1 ∧
      [4#32].length ≤ 1 := by decide

/-- `lowProduct_value` and `inverseStep_value` take sides of the width and a count up to it, below the bound.
`[3]` at a width of 1 below the bound 5 meets them. `negChain_value` takes a carry and a first 1 of 3 at most, and
the carry 2 with the first 1 meets it. -/
theorem low_product_witness :
    Exactly 5 (ladderProduct 0 (fun _ _ => none) 4 2 true) ∧ 1 ≤ [3#32].length ∧ 1 ≤ 1 ∧ 2 * 1 < 5 ∧
      (2#64).toNat + (if true then 1 else 0) ≤ 3 :=
  ⟨ladder_exactly, by decide, by decide, by decide, by decide⟩

/-- `newton_int` takes the equations of one Newton step. `y` = 1, `p` = 2, `k` = 0, `B` = 4, `D` = `E` = `F` = 2,
the step 1, the negation 1 and `z` = 1 meet them. `mod_of_int` takes 3 = 2 · 1 + 1. -/
theorem newton_identity_witness :
    (1 : Int) = 1 * 1 - 4 * 0 ∧ (1 : Int) = 4 + 2 - 1 - 4 * 1 ∧ (1 : Int) = 1 - 4 * 0 ∧ (1 : Int) = 2 * 0 + 1 ∧
      (4 : Int) = 2 * 2 ∧ (2 : Int) * 2 = 2 * 2 ∧ 2 ≤ 2 ∧ ((3 : Nat) : Int) - 1 = ((2 : Nat) : Int) * 1 := by
  decide

/-- `newton_step_mod` takes a guess right to `r` bits and a count `d` up to `2 r` and to the range. The odd integer
3, the guess 3 right to 3 bits and `d` = 6 at one limb meet it. -/
theorem newton_step_witness : 1 ≤ 6 ∧ 6 ≤ 2 * 3 ∧ 6 ≤ 32 * 1 ∧ 3 * 3 % 2 ^ 3 = 1 := by decide

/-- `inverseLoop_spec` and `oddInverse_spec` take an odd magnitude of the width and a count of limbs from 1 up to it.
`[3]` at one limb of a width of 1 meets them, with the guess `[3]` right to 3 bits. -/
theorem inverse_witness :
    [3#32].length = 1 ∧ 1 ≤ 32 * 1 ∧ 32 * 1 ≤ 32 * 1 ∧ 2 * 1 < 5 ∧ 1 ≤ 3 ∧ 32 * 1 - 3 < 32 * 1 ∧
      value [3#32] * value [3#32] % 2 ^ 3 = 1 ∧ 1 ≤ 1 ∧ value [3#32] % 2 = 1 := by decide

/-- `exactQuotient_length`, `exactQuotient_value`, `exactBack_facts`, `exactCheck_cases` and `exactCheck_ok` take
magnitudes of the width, not 0, where the divisor divides the numerator. 6 and 3 at a width of 1 meet them. -/
theorem exact_quotient_witness :
    [6#32].length = 1 ∧ [3#32].length = 1 ∧ value [3#32] ≠ 0 ∧ value [6#32] ≠ 0 ∧ value [3#32] ∣ value [6#32] ∧
      usedAt [2#32] 1 + usedAt [3#32] 1 ≤ 2 * 1 := by decide

/-- `natAbs_signed` takes a sign of -1 or 1. `divideExact_spec` and `divide_exact_spec` take two `valid` integers,
and 5 and -3 at a width of 2 limbs meet them. -/
theorem divide_exact_witness :
    ((-1 : Int) = -1 ∨ (-1 : Int) = 1) ∧ 2 * 2 < 7 ∧ (fromI64 2 5#64).valid 2 ∧ (fromI64 2 (-3#64)).valid 2 :=
  ⟨by decide, by decide, multiply_witness.2.1, multiply_witness.2.2⟩

/-! ## The gcd -/

/-- `side_low` and `side_high` take factors of opposite signs and parts from 0 up to `S`. Factors of 0 with `S` = 1
meet them, with a first sum of 0 for `side_low` and of -1 for `side_high`. -/
theorem side_witness : (0 : Int) ≤ 0 ∧ (0 : Int) ≤ 0 + 0 ∧ (0 : Int) ≤ 1 ∧ (-1 : Int) + 0 ≤ -1 ∧ (1 : Int) ≤ 1 := by
  decide

/-- `lehmer_of`, `lehmer_start`, `wordStep_spec`, `reach_lt`, `wordSteps_spec` and `wordStep_fits` take a state of
the word loop that meets `Lehmer`. The heads `2 ^ 31` and `2 ^ 31 - 1`, with `S` = 1 and no bits below, meet them.
The word loop takes a step there. -/
theorem lehmer_witness :
    Lehmer (2 ^ 31) (2 ^ 31 - 1) (2 ^ 31) (2 ^ 31 - 1) ⟨1, 0, 0, 1, 2 ^ 31, 2 ^ 31 - 1⟩ ∧
      wordGo ⟨1, 0, 0, 1, 2 ^ 31, 2 ^ 31 - 1⟩ = true ∧ (2 ^ 31 : Int) < 2 ^ 32 ∧ (2 ^ 31 - 1 : Int) ≤ 2 ^ 31 ∧
      (2 ^ 31 : Int) = 1 * 2 ^ 31 + 0 ∧ (2 ^ 31 - 1 : Int) = 1 * (2 ^ 31 - 1) + 0 :=
  ⟨lehmer_start _ _ _ _ (by decide) (by decide) (by decide) (by decide) (by decide) (by decide), by decide, by decide,
    by decide, by decide, by decide⟩

/-- `two_digits` takes a part below 32, and `window_value` a magnitude below `2 ^ (32 * used)`. 5 at one used limb
meets them. `scaleChain_value` and `factor_word` take a factor and a carry below `2 ^ 32` in size. -/
theorem window_witness :
    5 < 32 ∧ value [5#32] < 2 ^ (32 * 1) ∧ (3#64).toNat < 2 ^ 32 ∧ (1#64).toNat < 2 ^ 32 ∧ -2 ^ 32 < (3 : Int) ∧
      (3 : Int) < 2 ^ 32 := by decide

/-- `combine_value` takes factors below `2 ^ 32` in size, not both negative, and a combination in `count + 1` limbs.
3 times `[1]` less 2 times `[1]` meets it. `fill_facts` takes writes of `count + 1` limbs and a buffer below its
range. `[5]` into `[0, 0]` with the range 0 meets it. -/
theorem combine_witness :
    1 ≤ [1#32].length ∧ (0 : Int) ≤ 3 ∧ (0 : Int) ≤ 3 * (value ([1#32].take 1) : Int) + -2 * value ([1#32].take 1) ∧
      3 * (value ([1#32].take 1) : Int) + -2 * value ([1#32].take 1) < ((2 ^ (32 * (1 + 1)) : Nat) : Int) ∧
      [5#32].length = 0 + 1 ∧ 0 + 1 ≤ [0#32, 0#32].length ∧ 0 ≤ [0#32, 0#32].length ∧
      value [0#32, 0#32] < 2 ^ (32 * 0) := by decide

/-- `gcd_unimodular` takes cofactors of determinant 1 or -1, and the rows `(1, 0)` and `(0, 1)` meet it.
`wordEuclid_spec` takes fuel past the smaller word. -/
theorem unimodular_witness :
    ((6 : Nat) : Int) = 1 * 6 + 0 * 4 ∧ ((4 : Nat) : Int) = 0 * 6 + 1 * 4 ∧
      ((1 : Int) * 1 - 0 * 0 = 1 ∨ (1 : Int) * 1 - 0 * 0 = -1) ∧ (4#64).toNat < 5 := by decide

/-- `used_value`, `used_low` and `used_three` take a magnitude of `n` limbs, and `used_low` used limbs above 0.
`[5, 0]` at 2 limbs meets them. -/
theorem used_limbs_witness : [5#32, 0#32].length = 2 ∧ 0 < usedAt [5#32, 0#32] 2 := by decide

/-- The pair 6 and 4 at a width of 2 limbs meets `Pair`, with buffers of 0 and full ranges. `divideStep_spec` and
`gcdLoop_spec` take it with a division at that width. -/
theorem pair_witness :
    Pair 2 2 [6#32, 0#32, 0#32] [4#32, 0#32, 0#32] [0#32, 0#32, 0#32] [0#32, 0#32, 0#32] 3 3 3 3 ∧
      0 < value [4#32, 0#32, 0#32] ∧ value [4#32, 0#32, 0#32] < 5 ∧
      Divides 2 (magnitudeDivide 2 false 0 true
        (newtonDivide (ladderProduct 0 (fun _ _ => none) 4 2 true) (fun _ => true))) :=
  ⟨⟨by decide, by decide, by decide, by decide, by decide, by decide⟩, by decide, by decide, divides_witness false⟩

/-- `combineStep_spec` takes a pair with more than two used limbs in the smaller, where the word loop takes a step.
`2 ^ 95` and `(2 ^ 31 - 1) * 2 ^ 64` at a width of 3 limbs meet it. -/
theorem combine_step_witness :
    Pair 3 (2 ^ 64) [0#32, 0#32, 0x80000000#32, 0#32] [0#32, 0#32, 0x7FFFFFFF#32, 0#32] (List.replicate 4 0#32)
        (List.replicate 4 0#32) 4 4 4 4 ∧
      2 < usedAt [0#32, 0#32, 0x7FFFFFFF#32, 0#32] (3 + 1) ∧
      ¬(pairHeads [0#32, 0#32, 0x80000000#32, 0#32] [0#32, 0#32, 0x7FFFFFFF#32, 0#32] (3 + 1)).secondU = 0 :=
  ⟨⟨by decide, by decide, by decide, by decide, by decide, by decide⟩, by decide, by decide⟩

/-- `gcdTail_spec` takes the end of the outer loop. 6 and 4 at a width of 2 limbs meet it, with the gcd 2. -/
theorem tail_witness :
    1 ≤ 2 ∧ [6#32, 0#32, 0#32].length = 2 + 1 ∧ [4#32, 0#32, 0#32].length = 2 + 1 ∧
      value [4#32, 0#32, 0#32] ≤ value [6#32, 0#32, 0#32] ∧ value [6#32, 0#32, 0#32] < 2 ^ (32 * 2) ∧
      Nat.gcd (value [6#32, 0#32, 0#32]) (value [4#32, 0#32, 0#32]) = 2 ∧ usedAt [4#32, 0#32, 0#32] (2 + 1) ≤ 2 := by
  decide

/-- `wordLimbs_value` takes a width of 1 or more and a word below it, and `joinWord_value` a magnitude below `2 ^ 64`.
`natAbs_valid`, `gcdPair_spec`, `gcdExact_spec` and `gcd_spec` take two `valid` integers at a width of 1 or more. 5
and -3 at a width of 2 limbs meet them. -/
theorem gcd_witness :
    1 ≤ 2 ∧ (6#64).toNat < 2 ^ (32 * 2) ∧ value [6#32] < 2 ^ 64 ∧ 2 * 2 + 3 ≤ 2 ^ 56 ∧ 4 ≤ 4 ∧
      (fromI64 2 5#64).valid 2 ∧ (fromI64 2 (-3#64)).valid 2 :=
  ⟨by decide, by decide, by decide, by decide, by decide, multiply_witness.2.1, multiply_witness.2.2⟩

/-! ## The decimal reading -/

/-- `smallChain_value` and `addRun_spec` take a factor and a carry below `2 ^ 32`. 10 and 0 meet them. -/
theorem small_chain_witness : (10#64).toNat < 2 ^ 32 ∧ (0#64).toNat < 2 ^ 32 := by decide

/-- `multiplySmall_spec`, `addSmall_spec` and `scaleTen_spec` take a magnitude at the width with a used count that
bounds it. `scaleTen_spec` takes a power at most its fuel, and `tenTo_value` a step at most 9. `drop_zero` takes a
count at least the used count. 5 at a width of 2 limbs with 1 used limb meets them. -/
theorem small_scale_witness :
    [5#32, 0#32].length = 2 ∧ 1 ≤ 2 ∧ value [5#32, 0#32] < 2 ^ (32 * 1) ∧ 3 ≤ 3 ∧ 9 ≤ 9 ∧ 1 ≤ 2 := by decide

/-- `scaled_none` takes a refusal on a smaller product, at the width. `2 ^ 32` and `2 ^ 33` at a width of 1 limb
meet it. -/
theorem scaled_none_witness : Decimal.Scaled 1 (2 ^ 32) none ∧ 2 ^ 32 ≤ 2 ^ 33 := ⟨by simp [Decimal.Scaled], by decide⟩

/-- `settle_scaled` and `scaleByTen_spec` take a `valid` integer. `settle_scaled` takes limbs at the width that hold
its magnitude times the factor. -3 and 30 at a width of 2 limbs meet them, with the factor 10. -/
theorem scale_witness :
    (fromI64 2 (-3#64)).valid 2 ∧ [30#32, 0#32].length = 2 ∧
      value [30#32, 0#32] = value (fromI64 2 (-3#64)).limb * 10 :=
  ⟨multiply_witness.2.2, by decide, by decide⟩

/-- The text `-1.50(3)`. -/
def measuredText : List Nat := [45, 49, 46, 53, 48, 40, 51, 41]

/-- The layout of `measuredText`: the sign -1, the digits `1`, the fraction `50` and the uncertainty `3`. -/
def measuredLayout : Decimal.Layout := ⟨-1, [49], [53, 48], [51], true⟩

/-- `layout_shaped` takes a text that `decimal_layout` takes, and `layout_of_shaped` a text of the grammar.
`measuredText` meets both. -/
theorem layout_witness :
    Decimal.layout measuredText = some measuredLayout ∧ Decimal.Shaped measuredText measuredLayout :=
  ⟨by rfl, (Decimal.layout_iff _ _).mp (by rfl)⟩

/-- `run_split` takes a run and a byte past it that the test refuses. `run_empty` and `run_empty_all` take a run with
nothing past it, and `head_mem` a first byte. `1` and then `.` meet them for the digits, and a space for the spaces. -/
theorem run_witness :
    (∀ a ∈ [49], Decimal.digitByte a = true) ∧ (∀ b, [46].head? = some b → Decimal.digitByte b = false) ∧
      (∀ a ∈ [32], Decimal.spaceByte a = true) ∧ [32].dropWhile Decimal.spaceByte = [] ∧ [32].head? = some 32 :=
  ⟨by decide, fun b e => by simp at e; rw [← e]; decide, by decide, by decide, by decide⟩

/-- `signOf_eq` takes a sign text and its sign, `pointOf_eq` a point with its digits and a bracket past them, and
`bracketOf_eq` a bracket of digits. The parts of `measuredText` meet them. `space_not` takes a space and `digit_not` a
digit. -/
theorem part_witness :
    (([45] : List Nat) = [] ∧ (-1 : Int) = 1 ∨ [45] = [43] ∧ (-1 : Int) = 1 ∨ [45] = [45] ∧ (-1 : Int) = -1) ∧
      (([46] : List Nat) = [] ∧ [53, 48] = [] ∨ [46] = [46]) ∧ (∀ a ∈ [53, 48], Decimal.digitByte a = true) ∧
      (∀ b, [40].head? = some b → Decimal.digitByte b = false ∧ b ≠ 46) ∧
      ((40 :: ([51] ++ [41]) = [] ∧ true = false ∧ [51] = []) ∨
        (40 :: ([51] ++ [41]) = 40 :: ([51] ++ [41]) ∧ true = true ∧ [51] ≠ [])) ∧
      Decimal.spaceByte 32 = true ∧ Decimal.digitByte 48 = true :=
  ⟨by decide, by decide, by decide, fun b e => by simp at e; rw [← e]; decide, by decide, by decide, by decide⟩

/-- `digitsValue_lt`, `chunk_fold`, `chunkWord_value` and `trim_digits` take a run of digits, and `chunkWord_value` at
most nine of them. `accumulate_spec` takes the zero at the width with no used limb and a fuel past the count.
`decimalOf_eq` takes a printed fraction that the places hold. `15` at a width of 2 limbs and 3 places meets them. -/
theorem digits_witness :
    (∀ a ∈ [49, 53], Decimal.digitByte a = true) ∧ [49, 53].length ≤ 9 ∧
      (0#32).toNat * 10 ^ 2 + Decimal.digitsValue [49, 53] < 2 ^ 32 ∧ (List.replicate 2 0#32).length = 2 ∧ 0 ≤ 2 ∧
      value (List.replicate 2 0#32) < 2 ^ (32 * 0) ∧ [49, 53].length ≤ 2 ∧ measuredLayout.fraction.length ≤ 3 := by
  decide

/-- `readParts_spec` takes a layout of digits, and `settle_valid` limbs at the width with a sign of 1 or -1.
`measuredLayout` meets them, and fits 2 limbs at 3 places. `orior_exact_from_measured` then reads `-1.50(3)` as
-1500 with the uncertainty 30. -/
theorem decimal_witness :
    (∀ a ∈ measuredLayout.integer, Decimal.digitByte a = true) ∧
      (∀ a ∈ measuredLayout.fraction, Decimal.digitByte a = true) ∧
      (∀ a ∈ measuredLayout.uncertainty, Decimal.digitByte a = true) ∧ Decimal.ReadFits 2 3 measuredLayout ∧
      (Decimal.fromMeasured 2 true measuredText 3 (zero 2) (zero 2) false).1 = .ok ∧
      (Decimal.fromMeasured 2 true measuredText 3 (zero 2) (zero 2) false).2.1.int = -1500 ∧
      (Decimal.fromMeasured 2 true measuredText 3 (zero 2) (zero 2) false).2.2.1.int = 30 :=
  ⟨by decide, by decide, by decide, by unfold Decimal.ReadFits; decide, by decide, by decide, by decide⟩

/-! ## The hash and the agreement -/

/-- `valid_eq` and `hash_eq` take two `valid` integers at one width that denote one integer. 5 with itself at a
width of 2 limbs meets them. -/
theorem hash_witness : (fromI64 2 5#64).valid 2 ∧ (fromI64 2 5#64).int = (fromI64 2 5#64).int :=
  ⟨multiply_witness.2.1, rfl⟩

/-- The positions 5, 7 and 5 at a width of 2 limbs. -/
def agreePositions : List Exact := [fromI64 2 5#64, fromI64 2 7#64, fromI64 2 5#64]

/-- The value 1 at each of the three entries. -/
def agreeValues : List (BitVec 64) := [1#64, 1#64, 1#64]

/-- The lag 2 at a width of 2 limbs. -/
def agreeLag : Exact := fromI64 2 2#64

/-- The places of `agreePositions` in the order of their hashes. The hash of 5 is below the hash of 7, and the two
places of 5 keep the order of their entries. -/
def agreeSorted : List Hash.Place :=
  [⟨0xADFDAC1853873813#64, 0⟩, ⟨0xADFDAC1853873813#64, 2⟩, ⟨0xBF50A2185D573569#64, 1⟩]

/-- Each position of `agreePositions` is `valid` at a width of 2 limbs. -/
theorem agree_valid : ∀ i, i < agreePositions.length → (Hash.posAt agreePositions i).valid 2
  | 0, _ => (fromI64_spec 2 5#64 width_witness).1
  | 1, _ => (fromI64_spec 2 7#64 width_witness).1
  | 2, _ => (fromI64_spec 2 5#64 width_witness).1
  | _ + 3, h => absurd h (by simp [agreePositions])

/-- `moveBy_spec`, `scanHit_iff`, `markAll_eq`, `secondHit_eq`, `agreementUsing_spec` and `agreement_spec` take
`valid` positions, a `valid` lag and an `equal` that agrees with the integers. The last four take places that meet
the contract of `memor.sort`. `agreePositions`, `agreeLag`, `orior_exact_equal` and `agreeSorted` meet them. The
agreement at the lag 2 is then 1: the entry 2 at 5 finds 7 at the entry 1 with the same value. -/
theorem agreement_witness :
    Hash.EqualOn 2 (equal 2) ∧ (∀ i, i < agreePositions.length → (Hash.posAt agreePositions i).valid 2) ∧
      agreeLag.valid 2 ∧ Hash.Sorted (Hash.places agreePositions) agreeSorted ∧ 0 < agreePositions.length ∧
      Hash.agreement 2 1000 true true agreePositions agreeValues agreeLag agreeSorted = 1 :=
  ⟨Hash.equal_on 2, agree_valid, (fromI64_spec 2 2#64 width_witness).1, by unfold Hash.Sorted; decide, by decide,
    by decide⟩

/-- `markRun_append` takes a run of one hash and a tail of other hashes. `markGroups_eq`, `sorted_at` and
`placeFirst_spec` take places in the order of their hashes, with a fuel past the count. `placeAt_eq` takes an index
below the count. `agreeSorted` meets them. -/
theorem place_order_witness :
    (∀ q ∈ ([⟨0xADFDAC1853873813#64, 0⟩] : List Hash.Place), q.hash = 0xADFDAC1853873813#64) ∧
      (∀ q ∈ ([⟨0xBF50A2185D573569#64, 1⟩] : List Hash.Place), q.hash ≠ 0xADFDAC1853873813#64) ∧
      agreeSorted.Pairwise (fun a b => a.hash.toNat ≤ b.hash.toNat) ∧ agreeSorted.length ≤ 3 ∧ 0 ≤ 3 ∧ 2 < 3 := by
  decide

/-- `placeWalk_finds` takes a place that the walk takes, with the hash of the run from the start of the walk up to
it. In `agreeSorted` with no marks, the place of 7 at the index 2 meets it, with the walk from 2. -/
theorem agree_walk_witness :
    Hash.Target (equal 2) agreePositions agreeSorted (fromI64 2 7#64) 2 ∧
      ∀ i, 2 ≤ i → i ≤ 2 → (Hash.placeAt agreeSorted i).hash = 0xBF50A2185D573569#64 :=
  ⟨by unfold Hash.Target; decide, fun i a b => by
    have : i = 2 := by omega
    subst this
    decide⟩

/-! ## The least-squares line -/

/-- `orior_exact_multiply` at a width of 2 limbs, with the ladder at the threshold 4 and no transform. -/
def lineMul : Exact → Exact → Exact → Status × Exact :=
  multiplyBy 2 true (rungs false 0 (fun _ _ => none) (ladder 4 2 true))

/-- `lineMul` meets the contract of the multiply where the pool meets its work block. -/
theorem lineMul_meets : Line.MulMeets 2 lineMul := fun x y r hx hy =>
  (multiply_meets 2 (by decide) true 0 4 2 (by decide) true (fun _ _ => none) (fun _ _ _ _ h => nomatch h) x y r hx
    hy).2 rfl

/-- The sums of the points 1 at the place 1 and 1 at the place 2, each with the total 7. -/
def lineSums : Line.Sums :=
  (Line.sumsAdd 2 lineMul (Line.sumsAdd 2 lineMul (Line.sumsZero 2) 1#64 1#64 (fromI64 2 7#64)).2 1#64 2#64
    (fromI64 2 7#64)).2

/-- The line that the fit starts from. -/
def lineStart : Line.Fit := ⟨zero 2, zero 2, zero 2⟩

/-- `lineWord_spec`, `sumsAdd_spec`, `lineFit_spec`, `sumsAdd_holds` and `fit_levels` take a width of 2 limbs or
more, a `Sound` multiply and `valid` sums. `addProduct_spec` and `sumsAdd_spec` take a `valid` total, and
`sumsAdd_holds` an add that gives `ORIOR_EXACT_OK` on sums that hold a list of points. `mulMeets_sound` takes a
multiply that meets its contract. `lineMul`, the zero sums and the total 7 meet them. The two points then fit with
`ORIOR_EXACT_OK`. -/
theorem line_witness :
    2 ≤ 2 ∧ Line.MulMeets 2 lineMul ∧ Line.MulSound 2 lineMul ∧ (Line.sumsZero 2).valid 2 ∧
      Line.Holds (Line.sumsZero 2) [] ∧ (fromI64 2 7#64).valid 2 ∧
      (Line.sumsAdd 2 lineMul (Line.sumsZero 2) 1#64 1#64 (fromI64 2 7#64)).1 = .ok ∧
      (Line.lineFit 2 lineMul lineSums 1#64 1#64 lineStart).1 = .ok :=
  ⟨by decide, lineMul_meets, Line.mulMeets_sound 2 lineMul lineMul_meets, (Line.zero_holds 2).1,
    (Line.zero_holds 2).2, (fromI64_spec 2 7#64 width_witness).1,
    by decide, by decide⟩

/-- Sums whose products pass 2 limbs: `2 ^ 62` in N, B and C, and 0 in A and T. -/
def lineBig : Line.Sums :=
  ⟨fromI64 2 0x4000000000000000#64, zero 2, fromI64 2 0x4000000000000000#64, zero 2,
    fromI64 2 0x4000000000000000#64⟩

/-- `early_fail` takes scales that are not 0 and sums whose early fits fail, and `late_fail` sums with `D` above 0
whose late fits fail. `sound_fail`, `sound_ok` and `sign_nonpos` take a `Sound` outcome or a `valid` integer, which
`line_witness` gives. The scales 1 and `lineBig` meet them. -/
theorem line_fail_witness :
    ¬((1#64 : BitVec 64) = 0#64 ∨ (1#64 : BitVec 64) = 0#64) ∧ ¬Line.EarlyFits 2 lineBig ∧
      0 < lineBig.samples.int * lineBig.alongSquare.int - lineBig.along.int * lineBig.along.int ∧
      ¬Line.LateFits 2 lineBig 1 1 := by
  refine ⟨by decide, ?_, by decide, ?_⟩
  · unfold Line.EarlyFits Hash.Fits
    decide
  · unfold Line.LateFits Hash.Fits
    decide

/-! ## The record programs -/

/-- A pool that meets each room. -/
def recordRoom : Nat → Bool := fun _ => true

/-- A lane that reads 0 from each field, has the number 0 and has no ladder. -/
def recordLane : Record.Lane := ⟨fun _ _ => 0, fun _ _ => 0, 0, fun _ _ => none⟩

/-- The table of the powers of 3. -/
def recordTables : List Record.Table := [Record.hostTable 3]

/-- An open program with the constant 5 in its first register. -/
def recordFive : Record.Prog × Nat := Record.constant (Record.opened recordRoom recordRoom recordRoom) 5

/-- `step_gives` takes a `Good` program, an operation that reads registers, registers below the count and a wrap
of 1 bit or more. `constant_gives` takes a value below `2^64`. `power_gives`, `twoTo_gives` and `powerOf_gives`
take a register that holds an exponent below `2^bits`. `twoTo_gives` takes 32 bits or fewer. `powerOf_gives`
takes a base below `2^64` and the table of its powers at the count of the tables. The program with the constant 5,
the exponent 5 at 3 bits, the base 3 and a wrap of 4 bits meet them. -/
theorem record_witness :
    Record.Good recordLane recordTables recordFive.1 ∧ Record.readsRegister .sum = true ∧
      recordFive.1.failed = false ∧ recordFive.2 < recordFive.1.steps.length ∧ (5 : Nat) < 2 ^ 64 ∧
      (5 : Nat) < 2 ^ 3 ∧ 3 ≤ 32 ∧ 1 ≤ 4 ∧ (3 : Nat) < 2 ^ 64 ∧
      Record.Holds recordLane recordTables recordFive.1 recordFive.2 5 ∧
      recordTables[recordFive.1.tables.length]? = some (Record.hostTable 3) := by
  have g := Record.constant_gives recordLane recordTables _
    (Record.opened_good recordLane recordTables recordRoom recordRoom recordRoom) 5 (by decide)
  exact ⟨g.1, rfl, rfl, by decide, by decide, by decide, by decide, by decide, by decide,
    Record.gives_holds recordLane recordTables g, rfl⟩

/-! ## The fields of a double -/

/-- A lane that reads the words of 1.5 into member 0, and the sign 1, the exponent 1023 and a mantissa of 3 into
member 1. -/
def fieldsLane : Record.Lane := ⟨fun f _ => (([0, 0x3FF80000, 1, 1023, 3, 0] : List Nat).getD f 0 : Int),
  fun _ _ => 0, 0, fun _ _ => none⟩

/-- `record_fields` takes words below `2^32` and a lane that reads them. `fieldsLane` meets them. `scale_bounds`
takes a finite double, and 1.5 is one. -/
theorem fields_witness :
    (0 : Nat) < 2 ^ 32 ∧ (0x3FF80000 : Nat) < 2 ^ 32 ∧ fieldsLane.read 0 0 = (0 : Nat) ∧
      fieldsLane.read 1 0 = (0x3FF80000 : Nat) ∧ fieldsLane.read 2 1 = (1 : Nat) ∧ fieldsLane.read 3 1 = (1023 : Nat) ∧
      fieldsLane.read 4 1 = (3 : Nat) ∧ fieldsLane.read 5 1 = (0 : Nat) ∧
      (DoubleFields.expOf 0x3FF8000000000000#64).toNat ≠ 0x7FF :=
  ⟨by decide, by decide, rfl, rfl, rfl, rfl, rfl, rfl, by decide⟩


/-! ## The digits of a double -/

/-- `expand_spec` takes a width of 1 bit or more, one digit or more and a count and a room within the bounds of the C.
The digits 15 at ten to -1 and a width of 64 bits meet them. `scale_spec` and `scaled_spec` take used limbs, their
count within the room and, for a negative `ex`, the room of the shift. The limb 15 at -1 in 4 limbs meets them.
`trailingZeros_spec` and `settle_spec` take a value that is not 0, and 15 is one. `candidate_fits` takes a width of
`32 * L`, and 64 is `32 * 2`. -/
theorem decimal_double_witness :
    1 ≤ 64 ∧ 0 < [49, 53].length ∧ [49, 53].length ≤ (2 ^ 64 - 1 - DecimalDouble.tailBits 64 (-1)) / 4 ∧
      DecimalDouble.roomOf 64 [49, 53].length (-1) ≤ (2 ^ 64 - 1) / 4 ∧ Trimmed [15#32] ∧
      Limbs.value [15#32] ≠ 0 ∧ [15#32].length ≤ 4 ∧ (0 ≤ (-1 : Int) → Limbs.value [15#32] * 5 ^ (-1 : Int).toNat <
        2 ^ (32 * 4)) ∧ ((-1 : Int) < 0 → [15#32].length + (64 + 1 + 3 * (-(-1 : Int)).toNat) / 32 + 1 ≤ 4) ∧
      (64 : Nat) = 32 * 2 := by
  refine ⟨by decide, by decide, by decide, by decide, ?_, by decide, by decide, fun h => absurd h (by decide),
    fun _ => by decide, rfl⟩
  unfold Trimmed
  decide

/-! ## The exact double -/

/-- The calls of `Edouble.lean` take spreads below `2^bits` or `2^range` with 32 bits or fewer, exponents within 64
bits, a width of 1 bit or more, and a known shift below `2^32`. Exponents 0 at a range of 1 bit meet each one. -/
theorem edouble_spread_witness :
    ((0 : Int) - 0).natAbs < 2 ^ 1 ∧ 1 ≤ 32 ∧ (-2 ^ 63 ≤ (0 : Int) ∧ (0 : Int) < 2 ^ 63) ∧ 1 ≤ 1 ∧
      ((0 : Int) ≤ 0 → ((0 : Int) - 0).toNat < 2 ^ 32) ∧ ((0 : Int) - 0 - 0).natAbs < 2 ^ 32 ∧
      Record.small (0 + 0) = true := by
  decide

/-- `intervalCut_spec` takes the ends below `2^(width + 2^range - 1)` in size. The ends 1 and 2 at a width of 1 bit
and a range of 1 bit meet it. -/
theorem edouble_cut_witness :
    1 ≤ 1 ∧ 1 ≤ 32 ∧ (1 : Int).natAbs < 2 ^ (1 + 2 ^ 1 - 1) ∧ (2 : Int).natAbs < 2 ^ (1 + 2 ^ 1 - 1) := by
  decide

/-- `intervalQuotient_spec` takes a divisor that holds no 0 and a lift below `2^32`. The divisor `[1, 2]` at a width
of 32 bits and 32 bits more meets it. -/
theorem edouble_interval_quotient_witness : ((0 : Int) < 1 ∨ (2 : Int) < 0) ∧ (1 : Int) ≤ 2 ∧ 32 + 32 < 2 ^ 32 := by
  decide

/-- `ballQuotient_spec` and `ballQuotient_contains` take the flag `clear` at 1. The divisor `4 ± 1` and the dividend
`3 ± 1`, each at the exponent 0, read at 0, meet each hypothesis. The quotient at an exponent gives a center and a
radius, and the centers lie in their balls. -/
theorem edouble_quotient_witness : ∃ cv rv, Edouble.clearOf 4 0 1 0 = 1 ∧ (0 : Int) ≤ 1 ∧
    ((0 : Int) - 0).natAbs < 2 ^ 32 ∧ Record.small (0 + 0) = true ∧ ((0 : Int) + 0 - (0 + 0)).natAbs < 2 ^ 32 ∧
    ((0 : Int) - 0 - 0).natAbs < 2 ^ 32 ∧ (min ((0 : Int) + 0) (0 + 0) - (0 + min 0 0) - 0).natAbs < 2 ^ 32 ∧
    Edouble.RatioValue 3 (if Edouble.clearOf 4 0 1 0 = 1 then 4 else 1) (0 - 0 - 0) false cv ∧
    Edouble.RatioValue (Edouble.radiusTop 3 0 1 0 4 0 1 0)
      (if Edouble.clearOf 4 0 1 0 = 1 then ((4 : Int).natAbs : Int) * Edouble.marginOf 4 0 1 0 else 1)
      (min (0 + 0) (0 + 0) - (0 + min 0 0) - 0) true rv ∧
    Edouble.InBall (Edouble.val 3 0) (Edouble.val 3 0) (Edouble.val 1 0) ∧
    Edouble.InBall (Edouble.val 4 0) (Edouble.val 4 0) (Edouble.val 1 0) := by
  obtain ⟨cv, hc⟩ := Edouble.ratio_exists 3 (if Edouble.clearOf 4 0 1 0 = 1 then 4 else 1) (0 - 0 - 0) false
    (by decide)
  obtain ⟨rv, hr⟩ := Edouble.ratio_exists (Edouble.radiusTop 3 0 1 0 4 0 1 0)
    (if Edouble.clearOf 4 0 1 0 = 1 then ((4 : Int).natAbs : Int) * Edouble.marginOf 4 0 1 0 else 1)
    (min (0 + 0) (0 + 0) - (0 + min 0 0) - 0) true (by decide)
  have r := Edouble.val_nonneg 1 0 (by decide)
  unfold Edouble.InBall
  exact ⟨cv, rv, by decide, by decide, by decide, by decide, by decide, by decide, by decide, hc, hr,
    ⟨by grind, by grind⟩, ⟨by grind, by grind⟩⟩

/-! ## The arms -/

/-- The positions 5, 5 and 7 at a width of 2 limbs, in ascending order. -/
def armPositions : List Exact := [fromI64 2 5#64, fromI64 2 5#64, fromI64 2 7#64]

/-- The places of `armPositions` in the order of their hashes. -/
def armSorted : List Hash.Place :=
  [⟨0xADFDAC1853873813#64, 0⟩, ⟨0xADFDAC1853873813#64, 1⟩, ⟨0xBF50A2185D573569#64, 2⟩]

/-- Each position of `armPositions` is `valid` at a width of 2 limbs. -/
theorem arm_valid : ∀ i, i < armPositions.length → (Hash.posAt armPositions i).valid 2
  | 0, _ => (fromI64_spec 2 5#64 width_witness).1
  | 1, _ => (fromI64_spec 2 5#64 width_witness).1
  | 2, _ => (fromI64_spec 2 7#64 width_witness).1
  | _ + 3, h => absurd h (by simp [armPositions])

/-- `armPositions` ascend. -/
theorem arm_ascending : Arm.Ascending armPositions := by
  intro i j hij hj
  have hj' : j < 3 := hj
  have ci : i = 0 ∨ i = 1 ∨ i = 2 := by omega
  have cj : j = 0 ∨ j = 1 ∨ j = 2 := by omega
  rcases ci with rfl | rfl | rfl <;> rcases cj with rfl | rfl | rfl <;> first | omega | decide

/-- `upperBound_spec`, `threadHit_iff`, `kernelCount_spec` and `cudaArmAgreement_spec` take ascending `valid`
positions, fewer than `2 ^ 32` of them, and a `valid` lag. The last takes places that meet the contract of
`memor.sort`. `armPositions`, `agreeLag` and `armSorted` meet them. The CUDA arm at the lag 2 then gives 1, with the
device and without it: the entry 1 at 5 finds 7 at the entry 2 with the same value. -/
theorem cuda_witness :
    (∀ i, i < armPositions.length → (Hash.posAt armPositions i).valid 2) ∧ agreeLag.valid 2 ∧
      Hash.Sorted (Hash.places armPositions) armSorted ∧ Arm.Ascending armPositions ∧
      armPositions.length < 2 ^ 32 ∧ 0 < armPositions.length ∧
      Arm.cudaArmAgreement true 2 1000 true true armPositions agreeValues agreeLag armSorted = 1 ∧
      Arm.cudaArmAgreement false 2 1000 true true armPositions agreeValues agreeLag armSorted = 1 :=
  ⟨arm_valid, (fromI64_spec 2 2#64 width_witness).1, by unfold Hash.Sorted; decide, arm_ascending, by decide,
    by decide, by decide, by decide⟩

/-- `sveEq_spec`, `sveCmp_spec` and `sve_arm` take a vector of at least 1 lane. `sveEqual_spec` and
`sveCompare_spec` also take a block test that finds a lane that differs. 4 lanes and `sveAny` meet them. The equality
of SVE then gives 1 on 5 and 5, and 0 on 5 and 7, over 2 limbs. -/
theorem sve_witness :
    0 < 4 ∧ (∀ a, Arm.sveAny (fromI64 2 5#64).limb (fromI64 2 7#64).limb a 2 4 = true ↔
      ∃ j, j < 4 ∧ a + j < 2 ∧ Arm.limb (fromI64 2 5#64).limb (a + j) ≠ Arm.limb (fromI64 2 7#64).limb (a + j)) ∧
      Arm.sveEq 4 2 (fromI64 2 5#64).limb (fromI64 2 5#64).limb = true ∧
      Arm.sveEq 4 2 (fromI64 2 5#64).limb (fromI64 2 7#64).limb = false :=
  ⟨by decide, Arm.sveAny_spec _ _ 2 4, by rw [Arm.sveEq_spec 4 2 (by decide)]; decide,
    by rw [Arm.sveEq_spec 4 2 (by decide)]; decide⟩

/-- `avx512Rest_spec` takes fewer than 16 limbs left. The loops of AVX2, AVX-512 and NEON then give the order of
`magnitude_compare`: -1 on 5 and 7 over 2 limbs. -/
theorem vector_witness :
    1 < 16 ∧ Arm.avx512Rest (fromI64 2 5#64).limb (fromI64 2 5#64).limb 1 = true ∧
      Arm.avx2Compare 2 (fromI64 2 5#64).limb (fromI64 2 7#64).limb = -1 ∧
      Arm.avx512Compare 2 (fromI64 2 5#64).limb (fromI64 2 7#64).limb = -1 ∧
      Arm.neonCompare 2 (fromI64 2 5#64).limb (fromI64 2 7#64).limb = -1 := by
  rw [Arm.avx2Compare_spec, Arm.avx512Compare_spec, Arm.neonCompare_spec]
  decide

/-! ## The widths -/

/-- `limbs_of_bits` and `digits_fit` take widths that pass the static asserts. The defaults pass them. -/
theorem widths_witness :
    Widths.powerTest 4096 = true ∧ Widths.limbsTest 4096 128 = true ∧ Widths.digitsTest 1024 4096 = true :=
  ⟨Widths.defaults_pass.1, Widths.defaults_pass.2.1, Widths.defaults_pass.2.2.1⟩

end ExactTypes.Hypotheses
