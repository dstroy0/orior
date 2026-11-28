import EmbeddedTypes.Device

/-!
# The arrival of the blocks of a crossing

Each block of a crossing kernel writes its spans and orders them out with the system fence. It then adds 1 to the
arrival word with `atomicAdd` of the device arm, the primitive of `EmbeddedTypes.Device`. The add answers the word
before it. The block whose add answers `base + blocks - 1` is the last. It alone stores the epoch
of the crossing into the done word that the host reads.

The theorems:

- `arrivals_answer`. The adds of `m` blocks from the word `base` answer `base`, `base + 1`, and so on, in the order
  that the device performs them, whatever block performs each.
- `arrivals_word`. After the adds of `m` blocks the word holds `base + m`.
- `last_is_final`. Where no add wraps the word, exactly one add answers `base + blocks - 1`, and it is the add of
  place `blocks - 1`: the last of the `blocks` adds.
- `done_after_all`. In any order of the blocks, the add that stores the done word comes after the add of every block.
  Each block writes its spans before its add. Thus the host that reads the epoch reads every span.
-/

namespace Crossing.Arrival

open EmbeddedTypes.Device

/-- The word after one add of 1, and what the add answers. -/
def arrive (word : BitVec 64) : BitVec 64 × BitVec 64 := atomicAdd word 1

/-- What the adds answer, in order, and the word after them: `m` adds of 1 from `word`. -/
def arrivals : Nat → BitVec 64 → List (BitVec 64) × BitVec 64
  | 0, word => ([], word)
  | m + 1, word =>
    let (next, old) := arrive word
    let (rest, last) := arrivals m next
    (old :: rest, last)

theorem arrivals_length (m : Nat) (word : BitVec 64) : (arrivals m word).1.length = m := by
  induction m generalizing word with
  | zero => rfl
  | succ m ih => simp [arrivals, arrive, atomicAdd, rmw, ih]

theorem arrivals_word (m : Nat) (word : BitVec 64) : (arrivals m word).2 = word + BitVec.ofNat 64 m := by
  induction m generalizing word with
  | zero => simp [arrivals]
  | succ m ih =>
    simp only [arrivals, arrive, atomicAdd, rmw]
    rw [ih]
    rw [BitVec.add_assoc]
    congr 1
    apply BitVec.eq_of_toNat_eq
    simp [BitVec.toNat_add, BitVec.toNat_ofNat]
    omega

theorem arrivals_answer (m : Nat) (word : BitVec 64) (i : Nat) (hi : i < m) :
    (arrivals m word).1[i]'(by rw [arrivals_length]; exact hi) = word + BitVec.ofNat 64 i := by
  induction m generalizing word i with
  | zero => omega
  | succ m ih =>
    cases i with
    | zero => simp [arrivals, arrive, atomicAdd, rmw]
    | succ i =>
      simp only [arrivals, arrive, atomicAdd, rmw, List.getElem_cons_succ]
      rw [ih (word + 1) i (by omega)]
      rw [BitVec.add_assoc]
      congr 1
      apply BitVec.eq_of_toNat_eq
      simp [BitVec.toNat_add, BitVec.toNat_ofNat]
      omega

/-- Two places below the bound of the word answer two words apart. -/
theorem answers_distinct (word : BitVec 64) (i j : Nat) (hbound : word.toNat + i < 2 ^ 64)
    (hbound' : word.toNat + j < 2 ^ 64) (h : word + BitVec.ofNat 64 i = word + BitVec.ofNat 64 j) : i = j := by
  have := congrArg BitVec.toNat h
  simp only [BitVec.toNat_add, BitVec.toNat_ofNat] at this
  have hi : i < 2 ^ 64 := by omega
  have hj : j < 2 ^ 64 := by omega
  rw [Nat.mod_eq_of_lt hi, Nat.mod_eq_of_lt hj, Nat.mod_eq_of_lt (by omega), Nat.mod_eq_of_lt (by omega)] at this
  omega

theorem last_is_final (blocks : Nat) (word : BitVec 64) (hblocks : 0 < blocks)
    (hbound : word.toNat + blocks ≤ 2 ^ 64) (i : Nat) (hi : i < blocks)
    (h : (arrivals blocks word).1[i]'(by rw [arrivals_length]; exact hi) = word + BitVec.ofNat 64 (blocks - 1)) :
    i = blocks - 1 := by
  rw [arrivals_answer blocks word i hi] at h
  exact answers_distinct word i (blocks - 1) (by omega) (by omega) h

/-- One run of a crossing kernel: the place of each block's add in the order of the device. Every block adds once.
    Thus the places of the blocks are the places below `blocks`, each once. -/
structure Run (blocks : Nat) where
  place : Nat → Nat
  below : ∀ b, b < blocks → place b < blocks
  once : ∀ b c, b < blocks → c < blocks → place b = place c → b = c

/-- The block whose add stores the done word: the one at place `blocks - 1`. -/
theorem done_after_all (blocks : Nat) (run : Run blocks) (last : Nat) (hfinal : run.place last = blocks - 1) (b : Nat) (hb : b < blocks) : run.place b ≤ run.place last := by
  have := run.below b hb
  omega

end Crossing.Arrival
