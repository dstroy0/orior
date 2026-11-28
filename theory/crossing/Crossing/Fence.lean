import Crossing.Protocol

/-!
# The bounded launch

The platform runs a launch between two fences on one stream. Each fence is a crossing of no bytes
(`Crossing.Protocol`), and its block stamps the clock of the device as it writes. The host reads the done word of
the second fence with no wait on it. It reads again until the word holds the epoch of that fence, or until its bound
passes.

H3 of `Crossing.Protocol` orders the three on the stream. The launch starts only after the first fence ended, and the
second fence starts only after the launch ended. H5 is the clock: the clock of the device never goes back.

The theorems:

- `launch_ended`. Where the done word of the second fence holds its epoch, the launch ended. That is the first
  part of `crossing_read`, because the launch is a launch before the second fence.
- `stamps_bound`. Under H3 and H5, the first stamp is at most the clock at the start of the launch. The second stamp
  is at least the clock at its end. The run of the launch is thus at most the difference of the stamps.
- `bounded_witness`. A stream and a clock that meet H3 and H5, where the launch runs for a time other than 0.
-/

namespace Crossing.Fence

open Crossing.Protocol

theorem launch_ended {j : Job} {s : State} (hbound : j.base.toNat + j.blocks < 2 ^ 64) (hepoch : 0 < j.epoch)
    (hchunk : 0 < j.chunk) (hreach : j.n ≤ j.blocks * j.chunk) (r : Reach j s) (hdone : s.done = j.epoch) :
    s.prior = true :=
  (crossing_read hbound hepoch hchunk hreach r hdone).1

/-- The times on the stream of a bounded launch, in the order of the host. The first fence stamps, then ends. The
    launch starts and ends. The second fence starts, then stamps. -/
structure Stream where
  first_stamp : Nat
  first_end : Nat
  start : Nat
  finish : Nat
  second_start : Nat
  second_stamp : Nat

/-- H3 for the three launches on one stream, with the stamp of each fence inside that fence. -/
structure Ordered (t : Stream) : Prop where
  first_inside : t.first_stamp ≤ t.first_end
  after_first : t.first_end ≤ t.start
  runs : t.start ≤ t.finish
  before_second : t.finish ≤ t.second_start
  second_inside : t.second_start ≤ t.second_stamp

/-- H5: the clock of the device never goes back. -/
def Monotone (clock : Nat → Nat) : Prop := ∀ a b, a ≤ b → clock a ≤ clock b

theorem stamps_bound (t : Stream) (clock : Nat → Nat) (ho : Ordered t) (hm : Monotone clock) :
    clock t.first_stamp ≤ clock t.start ∧ clock t.finish ≤ clock t.second_stamp ∧
      clock t.finish - clock t.start ≤ clock t.second_stamp - clock t.first_stamp := by
  have h1 := hm t.first_stamp t.start (Nat.le_trans ho.first_inside ho.after_first)
  have h2 := hm t.finish t.second_stamp (Nat.le_trans ho.before_second ho.second_inside)
  have h3 := hm t.start t.finish ho.runs
  refine ⟨h1, h2, ?_⟩
  omega

theorem bounded_witness :
    ∃ t clock, Ordered t ∧ Monotone clock ∧ clock t.start < clock t.finish := by
  refine ⟨⟨0, 1, 2, 5, 6, 7⟩, fun x => x, ?_, ?_, ?_⟩
  · exact ⟨by decide, by decide, by decide, by decide, by decide⟩
  · intro a b h; exact h
  · decide

end Crossing.Fence
