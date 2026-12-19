import Std.Tactic.BVDecide

/-!
# exact_types, the count of the set bits of a word

`exact_word_population` of `integers/exact_word.h` sums the bits of a word in pairs, then in nibbles, then in bytes.
One multiply adds the bytes into the top byte.

- `population`. The steps of the C on the 64 bits of the word.
- `bitSum`, `setBits`. The sum of the bits of the word as a word, and as a count.
- `population_sum`. The C gives the sum of the 64 bits on every word. `bv_decide` checks it.
- `bitSum_toNat`, `population_count`. The sum is the count of the set bits, 0 to 64.
-/

namespace ExactTypes.Word

/-- `exact_word_population`: pairs, nibbles, bytes, and the multiply that adds the bytes into the top byte. -/
def population (word : BitVec 64) : BitVec 32 :=
  let pairs := word - ((word >>> 1) &&& 0x5555555555555555#64)
  let nibbles := (pairs &&& 0x3333333333333333#64) + ((pairs >>> 2) &&& 0x3333333333333333#64)
  let bytes := (nibbles + (nibbles >>> 4)) &&& 0x0F0F0F0F0F0F0F0F#64
  ((bytes * 0x0101010101010101#64) >>> 56).setWidth 32

/-- The sum of the bits of `word` below bit `n`, as a word. -/
def bitSum (word : BitVec 64) : Nat → BitVec 64
  | 0 => 0#64
  | n + 1 => bitSum word n + ((word >>> n) &&& 1#64)

/-- The count of the set bits of `word` below bit `n`. -/
def setBits (word : BitVec 64) : Nat → Nat
  | 0 => 0
  | n + 1 => setBits word n + if word.getLsbD n then 1 else 0

/-- The C gives the sum of the 64 bits of every word. -/
theorem population_sum (word : BitVec 64) : population word = (bitSum word 64).setWidth 32 := by
  simp only [population, bitSum]
  bv_decide (config := { timeout := 900 })

/-- Bit `n` of the word, moved to bit 0, is 1 where bit `n` is 1, and 0 where bit `n` is 0. -/
theorem bit_toNat (word : BitVec 64) (n : Nat) :
    ((word >>> n) &&& 1#64).toNat = if word.getLsbD n then 1 else 0 := by
  rw [BitVec.toNat_and, BitVec.toNat_ushiftRight, BitVec.getLsbD, Nat.testBit]
  have one : (1#64).toNat = 1 := rfl
  rw [one]
  have h := Nat.and_one_is_mod (word.toNat >>> n)
  rw [h]
  rcases Nat.mod_two_eq_zero_or_one (word.toNat >>> n) with e | e <;> simp [e]

/-- Below bit `n`, at most 64, the sum of the bits as a word is the count of the set bits. -/
theorem bitSum_toNat (word : BitVec 64) (n : Nat) (hn : n ≤ 64) :
    (bitSum word n).toNat = setBits word n ∧ setBits word n ≤ n := by
  induction n with
  | zero => exact ⟨rfl, Nat.le_refl 0⟩
  | succ k ih =>
    obtain ⟨e, b⟩ := ih (by omega)
    have bit := bit_toNat word k
    have small : (if word.getLsbD k then 1 else 0) ≤ 1 := by split <;> omega
    refine ⟨?_, ?_⟩
    · simp only [bitSum, setBits]
      rw [BitVec.toNat_add, e, bit]
      apply Nat.mod_eq_of_lt
      have : (2 : Nat) ^ 64 = 18446744073709551616 := by decide
      omega
    · simp only [setBits]
      omega

/-- `exact_word_population` of every word is the count of its set bits, 0 to 64. -/
theorem population_count (word : BitVec 64) :
    (population word).toNat = setBits word 64 ∧ setBits word 64 ≤ 64 := by
  obtain ⟨e, b⟩ := bitSum_toNat word 64 (Nat.le_refl 64)
  refine ⟨?_, b⟩
  rw [population_sum, BitVec.toNat_setWidth, e]
  apply Nat.mod_eq_of_lt
  have : (2 : Nat) ^ 32 = 4294967296 := by decide
  omega

end ExactTypes.Word
