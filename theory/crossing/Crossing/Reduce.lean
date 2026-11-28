/-!
# The maximum of the device

The platform takes the maximum of `n` words the way it takes their prefix sum (`Crossing.Scan`). The words fall in
tiles of `tile` words, each tile takes the maximum of its words, and one thread takes the maximum of the tile maxima.

The theorems:

- `most_split`. The maximum of the words to `a + len` is the larger of the maximum to `a` and that of the `len` words
  from `a`.
- `tiled_most`. The maximum of the tile maxima is the maximum of the words, for any tile.
-/

namespace Crossing.Reduce

/-- The maximum of the words below `i`, from `low`, the value that no word lies below. -/
def most (low : Nat) (f : Nat → Nat) : Nat → Nat
  | 0 => low
  | i + 1 => max (most low f i) (f i)

/-- The maximum of the `len` words from `a`. -/
def segmentMost (low : Nat) (f : Nat → Nat) (a : Nat) : Nat → Nat
  | 0 => low
  | len + 1 => max (segmentMost low f a len) (f (a + len))

theorem most_low (low : Nat) (f : Nat → Nat) (i : Nat) : low ≤ most low f i := by
  induction i with
  | zero => exact Nat.le_refl _
  | succ i ih => simp only [most]; omega

theorem most_split (low : Nat) (f : Nat → Nat) (a len : Nat) :
    most low f (a + len) = max (most low f a) (segmentMost low f a len) := by
  induction len with
  | zero =>
    have := most_low low f a
    simp only [Nat.add_zero, segmentMost]
    omega
  | succ len ih =>
    rw [show a + (len + 1) = (a + len) + 1 from by omega, most, ih, segmentMost]
    omega

/-- The maximum of the words of tile `b`. -/
def tileMost (low : Nat) (f : Nat → Nat) (tile b : Nat) : Nat := segmentMost low f (b * tile) tile

theorem tiled_most (low : Nat) (f : Nat → Nat) (tile b : Nat) :
    most low f (b * tile) = most low (tileMost low f tile) b := by
  induction b with
  | zero => simp [most]
  | succ b ih =>
    rw [Nat.succ_mul, most_split, ih, most, tileMost]

end Crossing.Reduce
