import Crossing.Span

/-!
# The carry of a crossing on the copy engines

A crossing of `n` bytes between the host and the device goes on the copy engines
(includes/platform/platform_device.cu, `platform_device_crossing_carried`). The copy engines have a stream apart from
the stream of the launches. The host records the mark `after` on the stream of the launches. The stream of the copy
engines waits for `after`, copies the `n` bytes, and records the mark `done`. The host queries `done` until the driver
reached it.

The steps carry four hypotheses on the driver:

- C1, the mark. The driver reaches `after` only once every launch before it ended.
- C2, the order of the stream. The copy starts only once the driver reached `after`.
- C3, the copy. The copy writes the `n` bytes of the source at `from_` into the destination at `into`, as `cpy`
  does. It changes no other byte. The host does not write the source while the copy runs.
- C4, the done mark. The driver reaches `done` only once the copy ended.

A movable cell has no address that a copy engine can take. A crossing of a movable cell thus goes through a temporary
cell of the device, and `Crossing.Movable` proves it.

The theorems:

- `reach_inv`. Each state that the steps reach holds the invariant `Inv`.
- `carry_read`. Where the driver reached `done`, every launch before the crossing ended. The destination then holds
  the copy of the `n` bytes.
- `done_reachable` and `read_at_done`. A run meets every hypothesis and reaches `done`, and there the destination
  holds the byte of the source.
- `ready_view_short`. A state of that run before the copy, where `done` is not reached and the destination does not
  hold the byte of the source.
- `waits_without_after`. In each reachable state where the driver did not reach `after`, the copy did not start.
- `done_each`. Each job has a run to `done`. The premise of `carry_read` thus holds for each job.
-/

namespace Crossing.Carry

open Crossing.Span

/-- The fixed parts of one carry: the source, the destination before the carry, and the `n` bytes from `from_` into
    `into`. -/
structure Job where
  src : Memory
  dst : Memory
  into : Nat
  from_ : Nat
  n : Nat

/-- One state of the carry. -/
structure State where
  /-- 1 once every launch before the crossing ended. -/
  prior : Bool
  /-- 1 once the driver reached the mark `after` (C1). -/
  after : Bool
  /-- 1 once the copy ended (C3). -/
  copied : Bool
  /-- 1 once the driver reached the mark `done` (C4). -/
  done : Bool
  /-- The bytes of the destination. -/
  dst : Memory

/-- The state before the crossing: no mark reached, and the destination as it was. -/
def start (j : Job) : State := ⟨false, false, false, false, j.dst⟩

inductive Step (j : Job) : State → State → Prop where
  /-- Every launch before the crossing ended. -/
  | prior_ends (s : State) : Step j s { s with prior := true }
  /-- The driver reaches `after`, only once every launch before it ended (C1). -/
  | after_reached (s : State) (h : s.prior = true) : Step j s { s with after := true }
  /-- The copy, only once the driver reached `after` (C2). It writes the `n` bytes and no other byte (C3). -/
  | copy (s : State) (h : s.after = true) (hc : s.copied = false) :
      Step j s { s with copied := true, dst := cpy s.dst j.src j.into j.from_ j.n }
  /-- The driver reaches `done`, only once the copy ended (C4). -/
  | done_reached (s : State) (h : s.copied = true) : Step j s { s with done := true }

inductive Reach (j : Job) : State → Prop where
  | start : Reach j (start j)
  | step {s t : State} : Reach j s → Step j s t → Reach j t

/-! ## The invariant -/

structure Inv (j : Job) (s : State) : Prop where
  /-- The driver reached `after` only once every launch before it ended. -/
  after_prior : s.after = true → s.prior = true
  /-- The copy ran only once the driver reached `after`. -/
  copied_after : s.copied = true → s.after = true
  /-- The driver reached `done` only once the copy ended. -/
  done_copied : s.done = true → s.copied = true
  /-- The destination: the copy where it ran, else the bytes before the crossing. -/
  bytes : s.dst = if s.copied = true then cpy j.dst j.src j.into j.from_ j.n else j.dst

theorem start_inv (j : Job) : Inv j (start j) :=
  ⟨fun h => by simp [start] at h, fun h => by simp [start] at h, fun h => by simp [start] at h, by simp [start]⟩

theorem step_inv {j : Job} {s t : State} (i : Inv j s) (st : Step j s t) : Inv j t := by
  cases st with
  | prior_ends => exact ⟨fun _ => rfl, i.copied_after, i.done_copied, i.bytes⟩
  | after_reached h => exact ⟨fun _ => h, fun _ => rfl, i.done_copied, i.bytes⟩
  | copy h hc =>
    have hd : s.dst = j.dst := by
      have := i.bytes
      simp [hc] at this
      exact this
    refine ⟨i.after_prior, fun _ => h, fun _ => rfl, ?_⟩
    simp [hd]
  | done_reached h => exact ⟨i.after_prior, i.copied_after, fun _ => h, i.bytes⟩

theorem reach_inv {j : Job} {s : State} (r : Reach j s) : Inv j s := by
  induction r with
  | start => exact start_inv j
  | step _ st ih => exact step_inv ih st

/-! ## What the host reads -/

theorem carry_read {j : Job} {s : State} (r : Reach j s) (hdone : s.done = true) :
    s.prior = true ∧ s.dst = cpy j.dst j.src j.into j.from_ j.n := by
  have i := reach_inv r
  have hc := i.done_copied hdone
  refine ⟨i.after_prior (i.copied_after hc), ?_⟩
  have := i.bytes
  simp [hc] at this
  exact this

theorem waits_without_after {j : Job} {s : State} (r : Reach j s) (h : s.after = false) :
    s.copied = false ∧ s.done = false := by
  have i := reach_inv r
  constructor
  · cases hc : s.copied
    · rfl
    · have := i.copied_after hc
      rw [h] at this
      cases this
  · cases hd : s.done
    · rfl
    · have := i.copied_after (i.done_copied hd)
      rw [h] at this
      cases this

/-! ## The witnesses of the hypotheses -/

/-- A carry of one byte: the byte 7 at address 0 of the source, into address 1 of a destination of zeros. -/
def job : Job := ⟨fun _ => 7, fun _ => 0, 1, 0, 1⟩

/-- The run up to the mark `after`, before the copy. -/
def ready : State := { start job with prior := true, after := true }

theorem ready_reached : Reach job ready :=
  Reach.step (Reach.step Reach.start (Step.prior_ends _)) (Step.after_reached _ rfl)

theorem ready_view_short : ready.done = false ∧ ready.dst 1 ≠ job.src 0 := ⟨rfl, by decide⟩

theorem done_reachable : ∃ s, Reach job s ∧ s.done = true :=
  ⟨_, Reach.step (Reach.step ready_reached (Step.copy _ rfl rfl)) (Step.done_reached _ rfl), rfl⟩

theorem read_at_done : ∃ s, Reach job s ∧ s.done = true ∧ s.dst 1 = job.src 0 := by
  obtain ⟨s, r, hd⟩ := done_reachable
  refine ⟨s, r, hd, ?_⟩
  rw [(carry_read r hd).2]
  simp [cpy, job]

/-- Each carry has a run of the steps to its done mark. So the premise of `carry_read` holds in a reachable state of
    every job, and not only of `job`. -/
theorem done_each (j : Job) : ∃ s, Reach j s ∧ s.done = true :=
  ⟨_, Reach.step
    (Reach.step
      (Reach.step
        (Reach.step Reach.start (Step.prior_ends _))
        (Step.after_reached _ rfl))
      (Step.copy _ rfl rfl))
    (Step.done_reached _ rfl), rfl⟩

end Crossing.Carry
