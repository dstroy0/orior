/-!
# The prefix sum of the device

The platform sums the prefixes of `n` words on the device in three phases. The words fall in tiles of `tile` words,
tile `b` from word `b * tile` on. In the first phase each tile sums its words. In the second one thread sums the
prefixes of the tile sums. In the third each tile writes the prefix of each of its words. That is the prefix of its
tile sum, plus the sum of the words of the tile before it.

Each block splits its tile among its threads the same way, and the same theorems hold at that level.

The C adds in a word of 32 or 64 bits, and every sum is thus modulo `2 ^ w`. The remainder of a sum is the sum of the
remainders (`exclusive_mod`). Each theorem here thus holds for the words of the C.

The theorems:

- `exclusive_split`. The prefix to `a + len` is the prefix to `a` plus the sum of the `len` words from `a`.
- `exclusive_tiles`. The prefix to the start of tile `b` is the prefix of the first `b` tile sums.
- `tiled_exact`. For every word and any tile above 0, the three phases write the exclusive prefix. The inclusive
  prefix of a word is the exclusive prefix of the next word (`inclusive_next`).
- `exclusive_mod`. The prefix of the remainders is the remainder of the prefix.
-/

namespace Crossing.Scan

/-- The exclusive prefix: the sum of the words below `i`. -/
def exclusive (f : Nat → Nat) : Nat → Nat
  | 0 => 0
  | i + 1 => exclusive f i + f i

/-- The sum of the `len` words from `a`. -/
def segment (f : Nat → Nat) (a : Nat) : Nat → Nat
  | 0 => 0
  | len + 1 => segment f a len + f (a + len)

/-- The inclusive prefix: the sum of the words to `i`, with `i` among them. -/
def inclusive (f : Nat → Nat) (i : Nat) : Nat := exclusive f i + f i

theorem inclusive_next (f : Nat → Nat) (i : Nat) : inclusive f i = exclusive f (i + 1) := rfl

theorem exclusive_split (f : Nat → Nat) (a len : Nat) :
    exclusive f (a + len) = exclusive f a + segment f a len := by
  induction len with
  | zero => rfl
  | succ len ih =>
    rw [show a + (len + 1) = (a + len) + 1 from by omega, exclusive, ih, segment]
    omega

/-- The sum of the words of tile `b`, the first phase. -/
def tileSum (f : Nat → Nat) (tile b : Nat) : Nat := segment f (b * tile) tile

theorem exclusive_tiles (f : Nat → Nat) (tile b : Nat) :
    exclusive f (b * tile) = exclusive (tileSum f tile) b := by
  induction b with
  | zero => simp [exclusive]
  | succ b ih =>
    rw [Nat.succ_mul, exclusive_split, ih, exclusive, tileSum]

/-- The word that the third phase writes at `i`. It is the prefix of the tile sums before its tile, the second
    phase, plus the words of its tile before it. -/
def written (f : Nat → Nat) (tile i : Nat) : Nat :=
  exclusive (tileSum f tile) (i / tile) + segment f (i / tile * tile) (i % tile)

theorem tiled_exact (f : Nat → Nat) (tile i : Nat) : written f tile i = exclusive f i := by
  unfold written
  rw [← exclusive_tiles, ← exclusive_split]
  congr 1
  have := Nat.div_add_mod i tile
  rw [Nat.mul_comm] at this
  omega

/-- The prefix of the words, each sum taken modulo `m`. -/
def exclusiveMod (m : Nat) (f : Nat → Nat) : Nat → Nat
  | 0 => 0
  | i + 1 => (exclusiveMod m f i + f i % m) % m

theorem exclusive_mod (m : Nat) (f : Nat → Nat) (i : Nat) : exclusiveMod m f i = exclusive f i % m := by
  induction i with
  | zero => simp [exclusiveMod, exclusive]
  | succ i ih =>
    simp only [exclusiveMod, exclusive, ih]
    simp [Nat.add_mod]

end Crossing.Scan
