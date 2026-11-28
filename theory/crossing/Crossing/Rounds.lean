import Crossing.Span

/-!
# The rounds of a crossing through the staging region

The staging region is one cell of the host pool of MMgr that the device sees, with `stage` bytes. A crossing of `n`
bytes runs as rounds. Round `r` moves the bytes from `r * stage` up, `min stage (n - r * stage)` of them. A crossing
in copies them from the host into the staging region with `memor.cpy`. The grid then copies them to the device.

A crossing out runs the other way. The direction changes only which memory is the source. Thus one theorem holds for
both.

The theorems:

- `round_exact`. One round, the grid of its second hop in any order of its threads, equals the copy of its span.
- `crossing_exact`. The rounds of a crossing, in any order, equal the copy of the `n` bytes.
-/

namespace Crossing.Rounds

open Crossing.Span

/-- One round: the bytes of round `r` copied from `src` into the staging region, and then copied by a grid of
    `threads` threads from the staging region into `dst`. -/
def round (dst staging src : Memory) (into from_ n stage chunk : Nat) (l : List Nat) (r : Nat) : Memory :=
  spansCopied dst (cpy staging src 0 (from_ + r * stage) (spanCount n stage r)) (into + r * stage) 0
    (spanCount n stage r) chunk l

theorem round_exact (dst staging src : Memory) (into from_ n stage chunk threads r : Nat) (hchunk : 0 < chunk)
    (hreach : spanCount n stage r ≤ threads * chunk) (l : List Nat) (hall : ∀ k, k < threads → k ∈ l) :
    round dst staging src into from_ n stage chunk l r = spanCopy dst src into from_ n stage r := by
  simp only [round, spanCopy]
  rw [grid_exact _ _ _ _ _ _ threads hchunk hreach l hall, two_hop]

/-- The rounds of a list, the head last, each with its grid in the order `l`. -/
def rounds (dst staging src : Memory) (into from_ n stage chunk : Nat) (l : List Nat) : List Nat → Memory
  | [] => dst
  | r :: rest => round (rounds dst staging src into from_ n stage chunk l rest) staging src into from_ n stage chunk l r

theorem rounds_are_spans (dst staging src : Memory) (into from_ n stage chunk threads : Nat) (hchunk : 0 < chunk)
    (hreach : stage ≤ threads * chunk) (l : List Nat) (hall : ∀ k, k < threads → k ∈ l) (rs : List Nat) :
    rounds dst staging src into from_ n stage chunk l rs = spansCopied dst src into from_ n stage rs := by
  induction rs with
  | nil => rfl
  | cons r rest ih =>
    simp only [rounds, spansCopied]
    rw [ih]
    exact round_exact _ _ _ _ _ _ _ _ threads r hchunk
      (Nat.le_trans (Nat.min_le_left _ _) hreach) l hall

theorem crossing_exact (dst staging src : Memory) (into from_ n stage chunk threads count : Nat)
    (hstage : 0 < stage) (hchunk : 0 < chunk) (hreach : stage ≤ threads * chunk) (hcount : n ≤ count * stage)
    (l : List Nat) (hall : ∀ k, k < threads → k ∈ l) (rs : List Nat) (hrounds : ∀ r, r < count → r ∈ rs) :
    rounds dst staging src into from_ n stage chunk l rs = cpy dst src into from_ n := by
  rw [rounds_are_spans _ _ _ _ _ _ _ _ threads hchunk hreach l hall]
  exact grid_exact dst src into from_ n stage count hstage hcount rs hrounds

end Crossing.Rounds
