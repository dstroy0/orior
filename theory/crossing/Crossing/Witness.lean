import Crossing.Protocol

/-!
# The witnesses of the hypotheses

A hypothesis that no state meets makes every theorem under it hold for no reason. A hypothesis that every state
meets says nothing. This file gives a grid of two blocks of one byte each, from the source bytes `a + 7`. It
holds each hypothesis of `crossing_read` both ways.

- `done_reached`. A run of the steps meets H1, H2 and H3 and every bound, and its done word reaches the epoch. The
  premise of `crossing_read` thus holds in a reachable state.
- `read_at_done`. In that state the host sees the copy, byte for byte.
- `early_view_short`. One step of that run comes before the end. There the first block fenced and the second did not.
  The done word does not hold the epoch, and the host sees the source byte at address 0 and not at address 1. The
  done word thus carries the order, and the view is not the copy in every state.
- `waits_without_prior`. In each reachable state with `prior` at 0, every block waits. The guard of H3 thus binds the
  run, and no step goes past it.
-/

namespace Crossing.Witness

open Crossing.Span
open Crossing.Protocol

/-- Two blocks of one byte each, epoch 1, the arrival word at 0, a destination of zeros. -/
def job : Job := ⟨2, 1, 0, fun _ => 0, 0, 0, 2, 1⟩

/-- The bytes of the source of the grid. -/
def sourced_bytes : Memory := fun a => a + 7

theorem bound : job.base.toNat + job.blocks < 2 ^ 64 := by decide

theorem epoch_positive : 0 < job.epoch := by decide

/-- The run up to the fence of the first block. -/
def early : State :=
  { (start job sourced_bytes) with
    snapshot := some sourced_bytes, prior := true,
    phase := update (update (update (fun _ => .waiting) 0 .written) 1 .written) 0 .fenced, fenced := [0] }

theorem early_reached : Reach job early :=
  Reach.step
    (Reach.step
      (Reach.step
        (Reach.step
          (Reach.step (Reach.start sourced_bytes) (Step.launch _ rfl))
          (Step.prior_ends _))
        (Step.write _ 0 (by decide) rfl rfl rfl))
      (Step.write _ 1 (by decide) rfl rfl rfl))
    (Step.fence _ 0 rfl)

theorem early_view_short :
    early.done ≠ job.epoch ∧ view job early 0 = sourced_bytes 0 ∧ view job early 1 ≠ sourced_bytes 1 := by
  refine ⟨by decide, ?_, ?_⟩ <;> simp [view, early, job, sourced_bytes, spansCopied, spanCopy, cpy, spanCount]

theorem done_reached : ∃ s, Reach job s ∧ s.done = job.epoch := by
  refine ⟨_, Reach.step
    (Reach.step
      (Reach.step
        (Reach.step early_reached (Step.fence _ 1 rfl))
        (Step.arrive _ 0 rfl))
      (Step.arrive _ 1 rfl))
    (Step.store _ 1 rfl (by decide)), rfl⟩

theorem read_at_done : ∃ s, Reach job s ∧ s.done = job.epoch ∧ s.prior = true ∧
    ∃ src, s.snapshot = some src ∧ view job s = cpy job.dst src job.into job.from_ job.n := by
  obtain ⟨s, r, hd⟩ := done_reached
  exact ⟨s, r, hd, crossing_read bound epoch_positive (by decide) (by decide) r hd⟩

theorem waits_without_prior {s : State} (r : Reach job s) (h : s.prior = false) : ∀ b, s.phase b = .waiting := by
  have i := reach_inv bound epoch_positive r
  intro b
  by_cases hb : s.phase b = .waiting
  · exact hb
  · have := (i.begun b hb).2
    rw [h] at this
    cases this

end Crossing.Witness
