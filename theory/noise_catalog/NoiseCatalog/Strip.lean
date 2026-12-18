/-!
# The strip of a noise term, and the sieve over the set N*

A frame is a list of exact integers. A noise term is a frame of the same length. The strip takes the term out of each
sample, and the restore adds it back. The compression table's C11 asks that the split of a frame into its structure
and its noise is a bijection. These theorems give that bijection for every term, in the integers and in the 16-bit lane.

The sieve takes the categories of N* one at a time. Each category offers a byte count for the set with its term
taken out: the term's own bytes plus the bytes of the rest. The sieve keeps the term only where that count is below
the count it holds. The build plan asks that the three files of a set take no more bytes than the baseline of kcr.
`sieve_le` gives that bound for every order of N* and every offer.

- `restore_strip` and `strip_restore`: the restore undoes the strip, and the strip undoes the restore.
- `strip_injective`: two frames with one strip of one term are one frame.
- `lane_restore_strip`: the same in the 16-bit lane, where a sample wraps at 65,536.
- `sieve_le`: the sieve never ends above its start.
- `sieve_lt`: one offer below the start puts the end below the start.
-/

namespace NoiseCatalog

/-- A frame: its samples as exact integers. -/
abbrev Frame := List Int

/-- The strip: each sample less the term at its place. -/
def strip (x t : Frame) : Frame := List.zipWith (· - ·) x t

/-- The restore: each sample plus the term at its place. -/
def restore (r t : Frame) : Frame := List.zipWith (· + ·) r t

theorem restore_strip (x t : Frame) (h : x.length = t.length) : restore (strip x t) t = x := by
  induction x generalizing t with
  | nil => simp [strip, restore]
  | cons a xs ih =>
    cases t with
    | nil => simp at h
    | cons b ts =>
      simp only [List.length_cons, Nat.add_right_cancel_iff] at h
      simp only [strip, restore, List.zipWith_cons_cons, List.cons.injEq]
      exact ⟨by omega, ih ts h⟩

theorem strip_restore (r t : Frame) (h : r.length = t.length) : strip (restore r t) t = r := by
  induction r generalizing t with
  | nil => simp [strip, restore]
  | cons a rs ih =>
    cases t with
    | nil => simp at h
    | cons b ts =>
      simp only [List.length_cons, Nat.add_right_cancel_iff] at h
      simp only [strip, restore, List.zipWith_cons_cons, List.cons.injEq]
      exact ⟨by omega, ih ts h⟩

theorem strip_injective (x y t : Frame) (hx : x.length = t.length) (hy : y.length = t.length)
    (h : strip x t = strip y t) : x = y := by
  rw [← restore_strip x t hx, ← restore_strip y t hy, h]

/-- A sample of the 16-bit lane. -/
abbrev Lane := BitVec 16

/-- The strip in the lane: the sample less the term, modulo 65,536. -/
def laneStrip (x t : Lane) : Lane := x - t

/-- The restore in the lane: the sample plus the term, modulo 65,536. -/
def laneRestore (r t : Lane) : Lane := r + t

theorem lane_restore_strip (x t : Lane) : laneRestore (laneStrip x t) t = x :=
  BitVec.sub_add_cancel x t

theorem lane_strip_restore (r t : Lane) : laneStrip (laneRestore r t) t = r :=
  BitVec.add_sub_cancel r t

/-- The sieve. `held` is the byte count of the set as it stands. Each offer is the count with one more term taken
out. The sieve keeps an offer below `held` and passes over the rest. -/
def sieve (held : Nat) : List Nat → Nat
  | [] => held
  | offer :: rest => sieve (if offer < held then offer else held) rest

theorem sieve_le (held : Nat) (offers : List Nat) : sieve held offers ≤ held := by
  induction offers generalizing held with
  | nil => simp [sieve]
  | cons offer rest ih =>
    simp only [sieve]
    split
    · exact Nat.le_trans (ih offer) (Nat.le_of_lt (by assumption))
    · exact ih held

theorem sieve_lt (held : Nat) (offers : List Nat) (h : ∃ o ∈ offers, o < held) : sieve held offers < held := by
  induction offers generalizing held with
  | nil => simp at h
  | cons offer rest ih =>
    simp only [sieve]
    split
    · exact Nat.lt_of_le_of_lt (sieve_le offer rest) (by assumption)
    · obtain ⟨o, ho, hlt⟩ := h
      simp only [List.mem_cons] at ho
      rcases ho with rfl | hr
      · contradiction
      · exact ih held ⟨o, hr, hlt⟩

/-- The terms that the sieve keeps, by their place among the offers. -/
def kept (held : Nat) : List Nat → Nat → List Nat
  | [], _ => []
  | offer :: rest, at_ =>
    if offer < held then at_ :: kept offer rest (at_ + 1) else kept held rest (at_ + 1)

/-- A baseline of 100 bytes and four offers: the sieve keeps the second and the fourth. -/
example : sieve 100 [120, 90, 95, 80] = 80 ∧ kept 100 [120, 90, 95, 80] 0 = [1, 3] := by decide

end NoiseCatalog
