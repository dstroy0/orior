import ExactTypes.Record

/-!
# exact_types, the fields of a double

`double_fields.c` reads the three fields of an IEEE 754 double from its 64 bits: the sign, the biased exponent and
the mantissa. `double_fields_merge` writes the three fields back into 64 bits. `double_fields_from_bits` and
`double_fields_to_bits` read the same union, and the model keeps the bits of a double as a `BitVec 64`.
`double_fields.cu` gives the four calls as one record program, which the engine runs on each lane.

- `signMask`, `expMask`, `mantMask`, `signOf`, `expOf`, `mantOf`, `merge`, `and_shifted`, `or_below`.
- `signOf_toNat`, `expOf_toNat`, `mantOf_toNat`, `merge_toNat`. The sign is the top bit, the exponent the 11 bits
  above bit 52, and the mantissa the low 52 bits.
- `merge_fields`, `fields_merge`. The merge of the fields of a double gives the double. The fields of a merge are
  the low bits of its three inputs.
- `bias`, `scaleMax`, `scaleMin`, `scales`, `scaleOf`, `scale_bounds`. The scale of each finite double lies in
  `[-1074, 971]`, as the static asserts of `double_fields.c` give.
- `steps`, `outputs`, `record_fields`. Take a lane that reads the six 32-bit fields. The first three outputs of
  the program are the sign, the exponent and the mantissa of member 0. The last is the merge of member 1.
-/

namespace ExactTypes.DoubleFields

open ExactTypes.Record

/-! ## The host -/

/-- `ENGINE_DOUBLE_SIGN_MASK`. -/
def signMask : BitVec 64 := 0x8000000000000000#64

/-- `ENGINE_DOUBLE_EXP_MASK`. -/
def expMask : BitVec 64 := 0x7FF0000000000000#64

/-- `ENGINE_DOUBLE_MANT_MASK`. -/
def mantMask : BitVec 64 := 0x000FFFFFFFFFFFFF#64

/-- `double_fields_sign`. -/
def signOf (bits : BitVec 64) : BitVec 64 := (bits &&& signMask) >>> 63

/-- `double_fields_exp`. -/
def expOf (bits : BitVec 64) : BitVec 64 := (bits &&& expMask) >>> 52

/-- `double_fields_mant`. -/
def mantOf (bits : BitVec 64) : BitVec 64 := bits &&& mantMask

/-- `double_fields_merge`. -/
def merge (sign exp mant : BitVec 64) : BitVec 64 :=
  ((sign &&& 1#64) <<< 63) ||| ((exp &&& 0x7FF#64) <<< 52) ||| (mant &&& mantMask)

/-- An and with a mask at bit `k` reads the bits from `k` up. -/
theorem and_shifted (n m k : Nat) : n &&& m * 2 ^ k = (n / 2 ^ k &&& m) * 2 ^ k := by
  apply Nat.eq_of_testBit_eq
  intro i
  rw [Nat.testBit_and, Nat.testBit_mul_two_pow, Nat.testBit_mul_two_pow, Nat.testBit_and, Nat.testBit_div_two_pow]
  by_cases h : k ≤ i
  · simp [h, Nat.sub_add_cancel h]
  · simp [h]

theorem signOf_toNat (bits : BitVec 64) : (signOf bits).toNat = bits.toNat / 2 ^ 63 := by
  have lt := bits.isLt
  simp only [signOf, BitVec.toNat_ushiftRight, BitVec.toNat_and, Nat.shiftRight_eq_div_pow,
    show signMask.toNat = 2 ^ 63 from rfl, and_two_pow, Nat.mul_div_cancel _ (Nat.two_pow_pos 63)]
  omega

theorem expOf_toNat (bits : BitVec 64) : (expOf bits).toNat = bits.toNat / 2 ^ 52 % 2 ^ 11 := by
  simp only [expOf, BitVec.toNat_ushiftRight, BitVec.toNat_and, Nat.shiftRight_eq_div_pow,
    show expMask.toNat = (2 ^ 11 - 1) * 2 ^ 52 from rfl, and_shifted, Nat.mul_div_cancel _ (Nat.two_pow_pos 52),
    Nat.and_two_pow_sub_one_eq_mod]

theorem mantOf_toNat (bits : BitVec 64) : (mantOf bits).toNat = bits.toNat % 2 ^ 52 := by
  simp only [mantOf, BitVec.toNat_and, show mantMask.toNat = 2 ^ 52 - 1 from rfl, Nat.and_two_pow_sub_one_eq_mod]

/-- Bits below `2^i` or into a multiple of `2^i` add. -/
theorem or_below (a b i : Nat) (h : b < 2 ^ i) : a * 2 ^ i ||| b = a * 2 ^ i + b := by
  rw [Nat.mul_comm, Nat.two_pow_add_eq_or_of_lt h]

theorem merge_toNat (sign exp mant : BitVec 64) :
    (merge sign exp mant).toNat = sign.toNat % 2 * 2 ^ 63 + exp.toNat % 2 ^ 11 * 2 ^ 52 + mant.toNat % 2 ^ 52 := by
  have s : (sign &&& 1#64).toNat = sign.toNat % 2 := by
    rw [BitVec.toNat_and, show (1#64).toNat = 2 ^ 1 - 1 from rfl, Nat.and_two_pow_sub_one_eq_mod]
  have e : (exp &&& 0x7FF#64).toNat = exp.toNat % 2 ^ 11 := by
    rw [BitVec.toNat_and, show (0x7FF#64).toNat = 2 ^ 11 - 1 from rfl, Nat.and_two_pow_sub_one_eq_mod]
  have m : (mant &&& mantMask).toNat = mant.toNat % 2 ^ 52 := mantOf_toNat mant
  have s2 : sign.toNat % 2 < 2 := Nat.mod_lt _ (by decide)
  have e2 : exp.toNat % 2 ^ 11 < 2 ^ 11 := Nat.mod_lt _ (by decide)
  have m2 : mant.toNat % 2 ^ 52 < 2 ^ 52 := Nat.mod_lt _ (by decide)
  simp only [merge, BitVec.toNat_or, BitVec.toNat_shiftLeft, Nat.shiftLeft_eq, s, e, m]
  rw [Nat.mod_eq_of_lt (by omega : sign.toNat % 2 * 2 ^ 63 < 2 ^ 64),
    Nat.mod_eq_of_lt (by omega : exp.toNat % 2 ^ 11 * 2 ^ 52 < 2 ^ 64),
    or_below _ _ 63 (by omega : exp.toNat % 2 ^ 11 * 2 ^ 52 < 2 ^ 63),
    show sign.toNat % 2 * 2 ^ 63 + exp.toNat % 2 ^ 11 * 2 ^ 52 =
      (sign.toNat % 2 * 2 ^ 11 + exp.toNat % 2 ^ 11) * 2 ^ 52 by omega,
    or_below _ _ 52 m2]

/-- The merge of the three fields of a double gives the double back. -/
theorem merge_fields (bits : BitVec 64) : merge (signOf bits) (expOf bits) (mantOf bits) = bits := by
  apply BitVec.eq_of_toNat_eq
  have := bits.isLt
  rw [merge_toNat, signOf_toNat, expOf_toNat, mantOf_toNat]
  omega

/-- The fields of a merge are the low bit of the sign, the low 11 bits of the exponent and the low 52 bits of the
mantissa. -/
theorem fields_merge (sign exp mant : BitVec 64) :
    (signOf (merge sign exp mant)).toNat = sign.toNat % 2 ∧
      (expOf (merge sign exp mant)).toNat = exp.toNat % 2 ^ 11 ∧
      (mantOf (merge sign exp mant)).toNat = mant.toNat % 2 ^ 52 := by
  rw [signOf_toNat, expOf_toNat, mantOf_toNat, merge_toNat]
  omega

/-! ## The scales -/

/-- `ENGINE_DOUBLE_BIAS`. -/
def bias : Int := 1023

/-- `ENGINE_DOUBLE_SCALE_MAX`: the top biased exponent of a finite double, less the bias and the 52 bits. -/
def scaleMax : Int := (0x7FF - 1) - bias - 52

/-- `ENGINE_DOUBLE_SCALE_MIN`: the biased exponent 1 of a subnormal, less the bias and the 52 bits. -/
def scaleMin : Int := 1 - bias - 52

theorem scales : scaleMax = 971 ∧ scaleMin = -1074 := ⟨by decide, by decide⟩

/-- The scale of a double: its biased exponent, 1 for a subnormal, less the bias and the 52 bits. -/
def scaleOf (bits : BitVec 64) : Int := (max (expOf bits).toNat 1 : Nat) - bias - 52

/-- The scale of each finite double lies in `[scaleMin, scaleMax]`. -/
theorem scale_bounds (bits : BitVec 64) (h : (expOf bits).toNat ≠ 0x7FF) :
    scaleMin ≤ scaleOf bits ∧ scaleOf bits ≤ scaleMax := by
  have := expOf_toNat bits
  have : (expOf bits).toNat < 2 ^ 11 := by rw [this]; exact Nat.mod_lt _ (by decide)
  unfold scaleOf scaleMin scaleMax bias
  omega

/-! ## The record program -/

/-- `s_double_fields_steps`. Member 0 holds a double, its low word then its high word. Member 1 holds a merge: the
sign, the exponent and the low and the high word of the mantissa. -/
def steps : List Step :=
  [⟨.field, 0, 0, 0⟩, ⟨.field, 1, 0, 0⟩, ⟨.constant, 2147483648, 0, 0⟩, ⟨.quotient, 1, 2, 0⟩,
    ⟨.constant, 1048576, 0, 0⟩, ⟨.quotient, 1, 4, 0⟩, ⟨.constant, 2047, 0, 0⟩, ⟨.and, 5, 6, 0⟩,
    ⟨.constant, 1048575, 0, 0⟩, ⟨.and, 1, 8, 0⟩, ⟨.constant, 0, 1, 0⟩, ⟨.product, 9, 10, 0⟩,
    ⟨.sum, 11, 0, 0⟩, ⟨.field, 2, 0, 1⟩, ⟨.constant, 1, 0, 0⟩, ⟨.and, 13, 14, 0⟩,
    ⟨.constant, 0, 2147483648, 0⟩, ⟨.product, 15, 16, 0⟩, ⟨.field, 3, 0, 1⟩, ⟨.and, 18, 6, 0⟩,
    ⟨.constant, 0, 1048576, 0⟩, ⟨.product, 19, 20, 0⟩, ⟨.field, 4, 0, 1⟩, ⟨.field, 5, 0, 1⟩,
    ⟨.product, 23, 10, 0⟩, ⟨.sum, 24, 22, 0⟩, ⟨.constant, 4294967295, 1048575, 0⟩, ⟨.and, 25, 26, 0⟩,
    ⟨.sum, 17, 21, 0⟩, ⟨.sum, 28, 27, 0⟩]

/-- `s_double_fields_outputs`. -/
def outputs : List Nat := [3, 7, 12, 29]

/-- Take a lane that reads the six 32-bit fields. The first three outputs of the program are `double_fields_sign`,
`double_fields_exp` and `double_fields_mant` of member 0. The last is `double_fields_merge` of member 1. -/
theorem record_fields (lane : Lane) (lo hi sign exp ml mh : Nat) (hlo : lo < 2 ^ 32) (hhi : hi < 2 ^ 32)
    (r0 : lane.read 0 0 = lo) (r1 : lane.read 1 0 = hi) (r2 : lane.read 2 1 = sign) (r3 : lane.read 3 1 = exp)
    (r4 : lane.read 4 1 = ml) (r5 : lane.read 5 1 = mh) :
    regAt lane [] steps 3 = some ((signOf (BitVec.ofNat 64 (lo + 2 ^ 32 * hi))).toNat : Int) ∧
      regAt lane [] steps 7 = some ((expOf (BitVec.ofNat 64 (lo + 2 ^ 32 * hi))).toNat : Int) ∧
      regAt lane [] steps 12 = some ((mantOf (BitVec.ofNat 64 (lo + 2 ^ 32 * hi))).toNat : Int) ∧
      regAt lane [] steps 29 =
        some ((merge (BitVec.ofNat 64 sign) (BitVec.ofNat 64 exp) (BitVec.ofNat 64 (ml + 2 ^ 32 * mh))).toNat :
          Int) := by
  rw [signOf_toNat, expOf_toNat, mantOf_toNat, merge_toNat]
  simp (config := { decide := true }) only [regAt, run, steps, List.foldl_cons, List.foldl_nil, stepValue,
    usesRight, opResult, List.nil_append, List.cons_append, List.getD_cons_zero, List.getD_cons_succ,
    Option.bind_some, r0, r1, r2, r3, r4, r5, ← Int.ofNat_tdiv, andInt_nat, ← Int.natCast_mul, ← Int.natCast_add,
    ite_false, ite_true, BitVec.toNat_ofNat]
  have m1 : ∀ x, x &&& 1 + 2 ^ 32 * 0 = x % 2 ^ 1 := fun x => Nat.and_two_pow_sub_one_eq_mod x 1
  have m11 : ∀ x, x &&& 2047 + 2 ^ 32 * 0 = x % 2 ^ 11 := fun x => Nat.and_two_pow_sub_one_eq_mod x 11
  have m20 : ∀ x, x &&& 1048575 + 2 ^ 32 * 0 = x % 2 ^ 20 := fun x => Nat.and_two_pow_sub_one_eq_mod x 20
  have m52 : ∀ x, x &&& 4294967295 + 2 ^ 32 * 1048575 = x % 2 ^ 52 := fun x => Nat.and_two_pow_sub_one_eq_mod x 52
  simp only [m1, m11, m20, m52, Option.some.injEq, Int.natCast_inj]
  refine ⟨by omega, by omega, by omega, by omega⟩

end ExactTypes.DoubleFields
