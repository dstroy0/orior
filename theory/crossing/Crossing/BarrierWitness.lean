import Crossing.Barrier

/-!
# The witnesses of the barrier

A grid of two blocks that runs two rounds of the barrier.

- `rounds_reached`. A run of the steps takes both blocks through both rounds. The generation reaches 2, and each
  block stands at the start of round 2. The guard of `pass_after_all` thus holds in a reachable state.
- `first_waits`. A state of that run has the first block arrived in round 0 and the second not. The generation is
  still 0 there, and the first block cannot pass. A block thus waits for the others, and the guard binds.
-/

namespace Crossing.BarrierWitness

open Crossing.Barrier

theorem bound : 2 * 2 < 2 ^ 64 := by decide

/-- The first block arrived in round 0, and the second not. -/
theorem first_waits : ∃ s, Reach 2 2 s ∧ s.phase 0 = .waiting 0 ∧ s.phase 1 = .ready 0 ∧ s.generation = 0 :=
  ⟨_, Reach.step Reach.launch (Step.arrive _ 0 0 (by decide) rfl (by decide)), rfl, rfl, by decide⟩

theorem rounds_reached : ∃ s, Reach 2 2 s ∧ s.generation = 2 ∧ s.phase 0 = .ready 2 ∧ s.phase 1 = .ready 2 :=
  ⟨_, Reach.step
    (Reach.step
      (Reach.step
        (Reach.step
          (Reach.step
            (Reach.step
              (Reach.step
                (Reach.step Reach.launch (Step.arrive _ 0 0 (by decide) rfl (by decide)))
                (Step.arrive _ 1 0 (by decide) rfl (by decide)))
              (Step.pass _ 0 0 rfl (by decide)))
            (Step.pass _ 1 0 rfl (by decide)))
          (Step.arrive _ 0 1 (by decide) rfl (by decide)))
        (Step.arrive _ 1 1 (by decide) rfl (by decide)))
      (Step.pass _ 0 1 rfl (by decide)))
    (Step.pass _ 1 1 rfl (by decide)), by decide, rfl, rfl⟩

end Crossing.BarrierWitness
