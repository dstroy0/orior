import EmbeddedTypes.Device

/-!
# The note of the device

A thread of the device that finds a fault writes one note for the host. The note goes into a record of the host
memory that the device sees. The thread claims the record first with `atomicOr` of 1 on the claim word, from the
device arm of embedded_types. The device runs each `atomicOr` on the word as a whole, one after another, in some
order. The thread whose `atomicOr` answers 0 writes the note. Each other thread finds the record taken and adds 1 to
the count of notes that went out with no text.

The theorems:

- `claims_from_zero`. From a claim word of 0, the first claim answers 0, and each claim after it answers 1, in any
  order of the claimers.
- `one_writer`. Of `n + 1` claims from a word of 0, exactly one answers 0. One thread alone thus writes the note.
- `cleared_again`. Once the host stores 0 into the claim word, the next claim answers 0 again.
-/

namespace Crossing.Note

open EmbeddedTypes.Device

/-- The answers of `n` claims of the record, one after another, from the claim word `word`. -/
def claims : Nat → BitVec 64 → List (BitVec 64)
  | 0, _ => []
  | n + 1, word => (atomicOr word 1).2 :: claims n (atomicOr word 1).1

theorem or_one_one : (1 : BitVec 64) ||| 1 = 1 := by decide

theorem claims_one (n : Nat) : claims n 1 = List.replicate n 1 := by
  induction n with
  | zero => rfl
  | succ n ih =>
    simp only [claims, atomicOr, rmw, or_one_one, ih, List.replicate_succ]

theorem claims_from_zero (n : Nat) : claims (n + 1) 0 = 0 :: List.replicate n 1 := by
  simp only [claims, atomicOr, rmw]
  have : (0 : BitVec 64) ||| 1 = 1 := by decide
  rw [this, claims_one]

theorem one_writer (n : Nat) : (claims (n + 1) 0).count 0 = 1 := by
  rw [claims_from_zero, List.count_cons]
  have : (List.replicate n (1 : BitVec 64)).count 0 = 0 := by
    rw [List.count_replicate]
    simp
  rw [this]
  simp

theorem cleared_again (n : Nat) : (claims (n + 1) 0).head? = some 0 := by
  rw [claims_from_zero]
  rfl

end Crossing.Note
