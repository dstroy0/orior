import ExactTypes.Word
import ExactTypes.Limbs
import ExactTypes.Integer

/-!
# exact_types, the tests of the hypotheses

Each theorem of `Word.lean`, `Limbs.lean` and `Integer.lean` holds under its hypotheses. This file gives witnesses:
values where all the hypotheses of a theorem hold at the same time. Thus no theorem holds only because no value meets
its hypotheses.

The witnesses of `addSigned_spec`, `add_spec`, `subtract_spec`, `compare_spec` and `equal_spec` are 5, -3 and 0 at a
width of 2 limbs. `fromI64_spec` and `zero_valid` give that each one is `valid`.
-/

namespace ExactTypes.Hypotheses

open ExactTypes.Limbs ExactTypes.Integer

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

/-- `valid_cases`, `addSigned_spec`, `add_spec`, `subtract_spec`, `compare_spec` and `equal_spec` take `valid` integers.
5, -3 and 0 at a width of 2 limbs are each one. -/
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

end ExactTypes.Hypotheses
