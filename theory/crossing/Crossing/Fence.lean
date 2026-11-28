import Crossing.Arrival

/-!
# The wait for the device

The host waits for the device with a fence: a crossing of no bytes, launched after the kernels that it waits for.
The host then reads the done word until it holds the epoch of the fence.

The model rests on three hypotheses about the hardware and its driver. They are the contract of the platform with the
part, and no proof here reaches past them:

- H1. A kernel reads every byte that the host wrote into the staging region before the launch of the kernel.
- H2. The bytes that a block writes before its system fence reach the host before any write of the block after the
  fence. The done word is such a later write.
- H3. The device finishes the launches of the stream of the host in the order of their launch.

The theorems:

- `fence_waits`. Under H3, a fence that finished finds every launch before it finished.
- `epoch_read`. A done word that holds the epoch of a crossing holds a value that only the last add of that
  crossing stores. Under H2 the host then reads every span of every block.
-/

namespace Crossing.Fence

/-- The stream of the host under H3: the launches that finished are the first `finished` launches. -/
structure Stream where
  finished : Nat

/-- 1 where launch `i` of the stream finished. -/
def done (s : Stream) (i : Nat) : Prop := i < s.finished

theorem fence_waits (s : Stream) (fence : Nat) (hfence : done s fence) (i : Nat) (hi : i ≤ fence) : done s i := by
  simp only [done] at *
  omega

/-- The done word: the epoch of the last crossing whose last add stored it. A crossing that has not stored it leaves
    the epoch of the crossing before. Epochs rise by 1 a crossing. -/
structure DoneWord where
  epoch : Nat

/-- The store of the last add of the crossing of epoch `e`. -/
def stored (_ : DoneWord) (e : Nat) : DoneWord := ⟨e⟩

theorem epoch_read (w : DoneWord) (e : Nat) (hbefore : w.epoch < e) (after : DoneWord)
    (hstores : after = w ∨ after = stored w e) (hread : after.epoch = e) : after = stored w e := by
  rcases hstores with h | h
  · rw [h] at hread
    omega
  · exact h

end Crossing.Fence
