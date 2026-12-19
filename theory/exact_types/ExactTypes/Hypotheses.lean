import ExactTypes.Word
import ExactTypes.Limbs
import ExactTypes.Integer
import ExactTypes.Shift
import ExactTypes.Product
import ExactTypes.Karatsuba
import ExactTypes.Multiply
import ExactTypes.Fermat
import ExactTypes.Fourier

/-!
# exact_types, the tests of the hypotheses

Each theorem of `Word.lean`, `Limbs.lean`, `Integer.lean`, `Shift.lean`, `Product.lean`, `Karatsuba.lean`,
`Multiply.lean`, `Fermat.lean` and `Fourier.lean` holds under its hypotheses. This file gives witnesses: values where
all the hypotheses of a theorem hold at the same time. Thus no theorem holds only because no value meets its
hypotheses.

The witnesses of `addSigned_spec`, `add_spec`, `subtract_spec`, `compare_spec`, `equal_spec` and `shiftLeft_spec` are
5, -3 and 0 at a width of 2 limbs. `fromI64_spec` and `zero_valid` give that each one is `valid`.
-/

namespace ExactTypes.Hypotheses

open ExactTypes.Limbs ExactTypes.Integer ExactTypes.Shift ExactTypes.Product ExactTypes.Karatsuba ExactTypes.Multiply
  ExactTypes.Fermat ExactTypes.Fourier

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

/-- `rungs_gives`, `multiply_meets` and `multiply_transform_sound` take a transform that meets `Gives`. A transform that
never meets its workspace meets it, and so does long multiplication in the place of the transform. Long
multiplication also always gives the product, as `rungs_some` and `multiply_transform_sound` take. -/
theorem transform_witness :
    Gives (fun _ _ => none) ∧ Gives (fun left right => some (longProduct left right)) ∧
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

/-- `multiply_spec`, `multiply_meets` and `multiply_transform_sound` take a width with one limb more below `2 ^ 64`,
and two `valid` integers. 5 and -3 at a width of 2 limbs meet them. -/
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

end ExactTypes.Hypotheses
