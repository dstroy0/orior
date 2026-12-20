/-!
# exact_types, the widths

`exact_integer_widths.h` sets the width in limbs and in bits, and the floor of decimal digits. It also sets the rungs
that choose each arm of the product and the quotient. Its static asserts hold the build to a sound width.

- `powerTest`, `powerTest_iff`. The test `bits >= 64 && (bits & (bits - 1)) == 0` passes exactly on a power of two
  of at least 64.
- `limbsTest`, `limbs_of_bits`. Where the bits pass and name the limbs, the limbs are a power of two of at least 2.
- `digitsTest`, `digits_fit`. Where `digits * 3322 / 1000 + 1 <= bits`, each integer of `digits` decimal digits is
  below `2 ^ bits`.
- `defaults_pass`. The defaults pass each assert: 128 limbs, 4096 bits, 1024 digits, and the rungs 1, 32 and 8192.
-/

namespace ExactTypes.Widths

/-- The first static assert: `bits >= 64 && (bits & (bits - 1)) == 0`. -/
def powerTest (bits : Nat) : Bool := decide (64 ≤ bits) && decide (bits &&& (bits - 1) = 0)

/-- A number with no bit in common with the number below it is a power of two, and each power of two is one. -/
theorem and_pred_iff (n : Nat) (hn : 0 < n) : n &&& (n - 1) = 0 ↔ ∃ k, n = 2 ^ k := by
  constructor
  · intro h
    refine ⟨n.log2, ?_⟩
    have lo := Nat.log2_self_le (Nat.ne_of_gt hn)
    have hi : n < 2 ^ (n.log2 + 1) := Nat.lt_log2_self
    rw [Nat.pow_succ] at hi
    generalize n.log2 = L at lo hi ⊢
    apply Classical.byContradiction
    intro ne
    obtain ⟨r, rfl⟩ : ∃ r, n = 2 ^ L + r := ⟨n - 2 ^ L, by omega⟩
    have b := congrArg (fun x => Nat.testBit x L) h
    simp only [Nat.testBit_and, Nat.zero_testBit] at b
    rw [show 2 ^ L + r - 1 = 2 ^ L + (r - 1) by omega, Nat.testBit_two_pow_add_eq, Nat.testBit_two_pow_add_eq,
      Nat.testBit_lt_two_pow (by omega), Nat.testBit_lt_two_pow (by omega)] at b
    simp at b
  · rintro ⟨k, rfl⟩
    rw [Nat.and_two_pow_sub_one_eq_mod, Nat.mod_self]

/-- The test passes exactly on a power of two of at least 64. -/
theorem powerTest_iff (bits : Nat) : powerTest bits = true ↔ ∃ k, 6 ≤ k ∧ bits = 2 ^ k := by
  unfold powerTest
  simp only [Bool.and_eq_true, decide_eq_true_eq]
  constructor
  · intro ⟨h1, h2⟩
    obtain ⟨k, hk⟩ := (and_pred_iff bits (by omega)).mp h2
    refine ⟨k, ?_, hk⟩
    apply Classical.byContradiction
    intro lt
    have : 2 ^ k ≤ 2 ^ 5 := Nat.pow_le_pow_right (by decide) (by omega)
    omega
  · intro ⟨k, h1, h2⟩
    have : 2 ^ 6 ≤ 2 ^ k := Nat.pow_le_pow_right (by decide) h1
    refine ⟨by omega, (and_pred_iff bits (by omega)).mpr ⟨k, h2⟩⟩

/-- The second static assert: the bits and the limbs name the same width. -/
def limbsTest (bits limbs : Nat) : Bool := decide (bits = limbs * 32)

/-- Where both tests pass, the limbs are a power of two of at least 2. -/
theorem limbs_of_bits (bits limbs : Nat) (hp : powerTest bits = true) (hl : limbsTest bits limbs = true) :
    ∃ j, 1 ≤ j ∧ limbs = 2 ^ j := by
  obtain ⟨k, hk, e⟩ := (powerTest_iff bits).mp hp
  unfold limbsTest at hl
  simp only [decide_eq_true_eq] at hl
  refine ⟨k - 5, by omega, ?_⟩
  have s : 2 ^ k = 2 ^ (k - 5) * 32 := by
    rw [show (32 : Nat) = 2 ^ 5 by rfl, ← Nat.pow_add, show k - 5 + 5 = k by omega]
  rw [e, s] at hl
  exact (Nat.eq_of_mul_eq_mul_right (by decide) hl).symm

/-- The third static assert: the floor of decimal digits fits the width. -/
def digitsTest (digits bits : Nat) : Bool := decide (digits * 3322 / 1000 + 1 ≤ bits)

set_option exponentiation.threshold 4000 in
/-- `3322 / 1000` is above `log2 10`: a thousand decimal digits fit 3322 bits. -/
theorem thousand_digits : 10 ^ 1000 < 2 ^ 3322 := by decide

set_option exponentiation.threshold 4000 in
/-- Where the floor passes, each integer of `digits` decimal digits is below `2 ^ bits`. -/
theorem digits_fit (digits bits : Nat) (h : digitsTest digits bits = true) : 10 ^ digits < 2 ^ bits := by
  unfold digitsTest at h
  simp only [decide_eq_true_eq] at h
  have top : 10 ^ digits < 2 ^ (digits * 3322 / 1000 + 1) := by
    by_cases d : digits = 0
    · subst d
      decide
    apply Classical.byContradiction
    intro ge
    have ge' : 2 ^ (digits * 3322 / 1000 + 1) ≤ 10 ^ digits := by omega
    have p1 := Nat.pow_le_pow_left ge' 1000
    rw [← Nat.pow_mul, ← Nat.pow_mul] at p1
    have p2 : 2 ^ (digits * 3322) ≤ 2 ^ ((digits * 3322 / 1000 + 1) * 1000) :=
      Nat.pow_le_pow_right (by decide) (by omega)
    have p3 := Nat.pow_lt_pow_left thousand_digits d
    rw [← Nat.pow_mul, ← Nat.pow_mul, Nat.mul_comm 1000, Nat.mul_comm 3322] at p3
    omega
  exact Nat.lt_of_lt_of_le top (Nat.pow_le_pow_right (by decide) h)

/-- The defaults: `ORIOR_EXACT_LIMBS` 128, `ORIOR_EXACT_BITS` 4096, `ORIOR_EXACT_DIGITS` 1024, and the rungs of
Newton, Karatsuba and the transform at 8192, 32 and 8192 limbs. They pass each assert. -/
theorem defaults_pass :
    powerTest 4096 = true ∧ limbsTest 4096 128 = true ∧ digitsTest 1024 4096 = true ∧
      1 ≤ 8192 ∧ 4 ≤ 32 ∧ 32 ≤ 8192 := by
  decide

end ExactTypes.Widths
