import EmbeddedTypes.Device
import Crossing.Span

/-!
# The protocol of one crossing

One grid of the device as the steps of its parties. The grid copies spans of a source on the device, such as the
temporary cell of a crossing of a movable cell, or fills them. The host launches the grid. Then each block
of the grid writes its span, fences, and adds 1 to the arrival word with `atomicAdd` of the device arm of
embedded_types. The block whose add answers `base + blocks - 1` stores the epoch into the done word. The host reads
the done word until it holds the epoch.

The steps carry the three hypotheses on the part and its driver. Each one is a guard or an effect of a step, as the
futex contract is one step in `EmbeddedTypes.Manifold.Wake`. A hypothesis that no state can meet would make a
theorem hold for no reason. `Crossing.Witness` thus gives a run that meets all of them and reaches the done word.

- H1, the launch. The grid reads its source as it is at the launch. The `launch` step takes that snapshot. The
  source changes only before the launch.
- H2, the system fence. The host sees the span of a block only after the fence of that block. The `fence` step adds
  the block to the spans that the host sees. Each other step leaves those spans as they are.
- H3, the stream. A block of the crossing starts only after every launch before it ended. The `write` step needs
  `prior`, and the `prior_ends` step sets it.

The theorems:

- `reach_inv`. Each state that the steps reach holds the invariant `Inv`. The arrival word is the base plus the
  count of blocks that added. Each block outside the snapshot of the launch still waits. The spans that the host
  sees are those of the fenced blocks.
- `done_after_all`. Where the done word holds the epoch, every block below `blocks` added.
- `crossing_read`. Where the done word holds the epoch, every launch before the crossing ended. The host then sees,
  in the destination, the copy of `n` bytes of the snapshot (`Span.grid_exact`).
-/

namespace Crossing.Protocol

open Crossing.Span
open EmbeddedTypes.Device

/-- The phase of one block of the grid. -/
inductive Phase where
  | waiting
  | written
  | fenced
  | arrived
  | stored
  deriving DecidableEq

/-- 1 for a block whose fence ran. -/
def isFenced : Phase → Bool
  | .fenced => true
  | .arrived => true
  | .stored => true
  | _ => false

/-- 1 for a block whose add ran. -/
def isArrived : Phase → Bool
  | .arrived => true
  | .stored => true
  | _ => false

/-- The fixed parts of one crossing: its blocks, its epoch, the arrival word before it, and the destination. Each
    block copies `chunk` bytes of the `n` from `from_` into `into`. -/
structure Job where
  blocks : Nat
  epoch : Nat
  base : BitVec 64
  dst : Memory
  into : Nat
  from_ : Nat
  n : Nat
  chunk : Nat

/-- One state of the crossing. -/
structure State where
  /-- The source of the grid as it is now. -/
  source : Memory
  /-- The source as the grid reads it, from the launch on (H1). -/
  snapshot : Option Memory
  /-- 1 once every launch before the crossing ended (H3). -/
  prior : Bool
  phase : Nat → Phase
  /-- The blocks whose fence ran, newest first (H2). -/
  fenced : List Nat
  arrival : BitVec 64
  /-- The block whose add answered `base + blocks - 1`. -/
  last : Option Nat
  done : Nat

/-- The phase of block `b` changed to `v`. -/
def update (phase : Nat → Phase) (b : Nat) (v : Phase) : Nat → Phase := fun c => if c = b then v else phase c

/-- The state before the launch: no block began, and the done word holds the epoch before. -/
def start (j : Job) (source : Memory) : State :=
  ⟨source, none, false, fun _ => .waiting, [], j.base, none, j.epoch - 1⟩

/-- What the host sees of the destination: the spans of the fenced blocks over the snapshot (H2). -/
def view (j : Job) (s : State) : Memory :=
  match s.snapshot with
  | none => j.dst
  | some src => spansCopied j.dst src j.into j.from_ j.n j.chunk s.fenced

/-- What the add of a block answers, and the word after it: `atomicAdd` of the device arm. -/
def added (word : BitVec 64) : BitVec 64 × BitVec 64 := atomicAdd word 1

inductive Step (j : Job) : State → State → Prop where
  /-- The source changes, before the launch alone (H1). -/
  | sourced (s : State) (m : Memory) (h : s.snapshot = none) : Step j s { s with source := m }
  /-- The launch: the grid reads the source as it stands now (H1). -/
  | launch (s : State) (h : s.snapshot = none) : Step j s { s with snapshot := some s.source }
  /-- Every launch before the crossing ended (H3). -/
  | prior_ends (s : State) : Step j s { s with prior := true }
  /-- A block writes its span. It starts after the launch and after every launch before it (H1, H3). -/
  | write (s : State) (b : Nat) (hb : b < j.blocks) (hs : s.snapshot.isSome = true) (hp : s.prior = true)
      (h : s.phase b = .waiting) : Step j s { s with phase := update s.phase b .written }
  /-- A block fences. The host then sees its span (H2). -/
  | fence (s : State) (b : Nat) (h : s.phase b = .written) :
      Step j s { s with phase := update s.phase b .fenced, fenced := b :: s.fenced }
  /-- A block adds 1 to the arrival word. The add that answers `base + blocks - 1` names its block the last. -/
  | arrive (s : State) (b : Nat) (h : s.phase b = .fenced) :
      Step j s { s with phase := update s.phase b .arrived, arrival := (added s.arrival).1,
                        last := if (added s.arrival).2 = j.base + BitVec.ofNat 64 (j.blocks - 1) then some b
                                else s.last }
  /-- The last block stores the epoch into the done word. -/
  | store (s : State) (b : Nat) (h : s.phase b = .arrived) (hl : s.last = some b) :
      Step j s { s with phase := update s.phase b .stored, done := j.epoch }

inductive Reach (j : Job) : State → Prop where
  | start (source : Memory) : Reach j (start j source)
  | step {s t : State} : Reach j s → Step j s t → Reach j t

/-! ## The count of the blocks that added -/

/-- The blocks below `m` whose phase meets `p`. -/
def count (p : Phase → Bool) (phase : Nat → Phase) : Nat → Nat
  | 0 => 0
  | m + 1 => count p phase m + (if p (phase m) = true then 1 else 0)

theorem count_le (p : Phase → Bool) (phase : Nat → Phase) (m : Nat) : count p phase m ≤ m := by
  induction m with
  | zero => simp [count]
  | succ m ih =>
    simp only [count]
    split <;> omega

theorem count_full (p : Phase → Bool) (phase : Nat → Phase) (m : Nat) (h : count p phase m = m) :
    ∀ k, k < m → p (phase k) = true := by
  induction m with
  | zero => intro k hk; omega
  | succ m ih =>
    intro k hk
    simp only [count] at h
    have hle := count_le p phase m
    by_cases hp : p (phase m) = true
    · simp only [hp, ↓reduceIte] at h
      by_cases hk' : k = m
      · rw [hk']; exact hp
      · exact ih (by omega) k (by omega)
    · simp only [hp, Bool.false_eq_true, ↓reduceIte] at h
      omega

theorem count_update (p : Phase → Bool) (phase : Nat → Phase) (b : Nat) (v : Phase) (m : Nat) :
    count p (update phase b v) m + (if b < m ∧ p (phase b) = true then 1 else 0) =
      count p phase m + (if b < m ∧ p v = true then 1 else 0) := by
  induction m with
  | zero => simp [count]
  | succ m ih =>
    simp only [count, update]
    by_cases hb : m = b
    · subst hb
      have hnot : ¬(m < m) := Nat.lt_irrefl m
      simp only [hnot, false_and, ↓reduceIte, Nat.add_zero] at ih
      have hold := ih
      by_cases hv : p v = true <;> by_cases hph : p (phase m) = true <;>
        simp only [hv, hph, Nat.lt_succ_self, and_self, and_false, ↓reduceIte, Bool.false_eq_true] at * <;>
        omega
    · have hne : ¬(m = b) := hb
      simp only [hne, ↓reduceIte]
      by_cases hlt : b < m
      · have hlt' : b < m + 1 := by omega
        by_cases hv : p v = true <;> by_cases hph : p (phase b) = true <;>
          simp only [hv, hph, hlt, hlt', and_self, and_false, ↓reduceIte, Bool.false_eq_true] at * <;>
          omega
      · have hnot : ¬(b < m + 1) := by omega
        simp only [hlt, hnot, false_and, ↓reduceIte] at *
        omega

/-! ## The invariant -/

structure Inv (j : Job) (s : State) : Prop where
  /-- A block past the grid never begins. -/
  waiting_past : ∀ b, j.blocks ≤ b → s.phase b = .waiting
  /-- A block that began saw the launch and the end of every launch before it. -/
  begun : ∀ b, s.phase b ≠ .waiting → s.snapshot.isSome = true ∧ s.prior = true
  /-- The spans that the host sees are those of the fenced blocks. -/
  fenced_list : ∀ b, b ∈ s.fenced ↔ (b < j.blocks ∧ isFenced (s.phase b) = true)
  /-- The arrival word: the base plus the blocks that added. -/
  counted : s.arrival.toNat = j.base.toNat + count isArrived s.phase j.blocks
  /-- A last block exists only once every block added. -/
  lasting : ∀ b, s.last = some b → count isArrived s.phase j.blocks = j.blocks
  /-- A block stores only where it is the last. -/
  stored_last : ∀ b, s.phase b = .stored → s.last = some b
  /-- The done word holds the epoch only after a store. -/
  done_stored : s.done = j.epoch → ∃ b, s.phase b = .stored

theorem start_inv (j : Job) (source : Memory) (hepoch : 0 < j.epoch) : Inv j (start j source) := by
  refine ⟨fun _ _ => rfl, fun b h => absurd rfl h, fun b => ?_, ?_, fun b h => by simp [start] at h,
    fun b h => by simp [start] at h, fun h => by simp [start] at h; omega⟩
  · simp [start, isFenced]
  · simp only [start]
    have : count isArrived (fun _ => Phase.waiting) j.blocks = 0 := by
      induction j.blocks with
      | zero => rfl
      | succ m ih => simp [count, ih, isArrived]
    omega

/-- A block that began is below the grid. -/
theorem began_below {j : Job} {s : State} (i : Inv j s) {b : Nat} (h : s.phase b ≠ .waiting) : b < j.blocks := by
  by_cases hb : j.blocks ≤ b
  · exact absurd (i.waiting_past b hb) h
  · omega

theorem step_inv {j : Job} {s t : State} (hbound : j.base.toNat + j.blocks < 2 ^ 64) (i : Inv j s)
    (st : Step j s t) : Inv j t := by
  cases st with
  | sourced m h =>
    refine ⟨i.waiting_past, fun b hb => ?_, i.fenced_list, i.counted, i.lasting, i.stored_last, i.done_stored⟩
    have := (i.begun b hb).1
    simp [h] at this
  | launch h =>
    refine ⟨i.waiting_past, fun b hb => ?_, i.fenced_list, i.counted, i.lasting, i.stored_last, i.done_stored⟩
    have := (i.begun b hb).1
    simp [h] at this
  | prior_ends =>
    refine ⟨i.waiting_past, fun b hb => ⟨(i.begun b hb).1, rfl⟩, i.fenced_list, i.counted, i.lasting,
      i.stored_last, i.done_stored⟩
  | write b hb hs hp h =>
    have hc := count_update isArrived s.phase b .written j.blocks
    simp only [hb, h, isArrived, true_and, Bool.false_eq_true, ↓reduceIte, Nat.add_zero] at hc
    refine ⟨fun c hc' => ?_, fun c _ => ⟨hs, hp⟩, fun c => ?_, ?_, fun c hl => ?_, fun c hst => ?_, fun hd => ?_⟩
    · simp only [update]
      have : c ≠ b := by omega
      simp only [this, ↓reduceIte]
      exact i.waiting_past c hc'
    · rw [i.fenced_list c]
      simp only [update]
      by_cases hcb : c = b
      · subst hcb; simp [h, isFenced]
      · simp [hcb]
    · simp only
      rw [hc]
      exact i.counted
    · simp only at hl
      rw [hc]
      exact i.lasting c hl
    · simp only [update] at hst
      by_cases hcb : c = b
      · simp [hcb] at hst
      · simp only [hcb, ↓reduceIte] at hst
        exact i.stored_last c hst
    · obtain ⟨c, hcst⟩ := i.done_stored hd
      refine ⟨c, ?_⟩
      simp only [update]
      have : c ≠ b := fun e => by rw [e, h] at hcst; cases hcst
      simp [this, hcst]
  | fence b h =>
    have hb := began_below i (by rw [h]; intro e; cases e)
    have hc := count_update isArrived s.phase b .fenced j.blocks
    simp only [hb, h, isArrived, true_and, Bool.false_eq_true, ↓reduceIte, Nat.add_zero] at hc
    refine ⟨fun c hc' => ?_, fun c hc' => ?_, fun c => ?_, ?_, fun c hl => ?_, fun c hst => ?_, fun hd => ?_⟩
    · simp only [update]
      have : c ≠ b := by omega
      simp only [this, ↓reduceIte]
      exact i.waiting_past c hc'
    · by_cases hcb : c = b
      · exact i.begun b (by rw [h]; intro e; cases e)
      · simp only [update, hcb, ↓reduceIte] at hc'
        exact i.begun c hc'
    · simp only [List.mem_cons, update]
      rw [i.fenced_list c]
      by_cases hcb : c = b
      · subst hcb; simp [hb, isFenced]
      · simp [hcb]
    · simp only
      rw [hc]
      exact i.counted
    · simp only at hl
      rw [hc]
      exact i.lasting c hl
    · simp only [update] at hst
      by_cases hcb : c = b
      · simp [hcb] at hst
      · simp only [hcb, ↓reduceIte] at hst
        exact i.stored_last c hst
    · obtain ⟨c, hcst⟩ := i.done_stored hd
      refine ⟨c, ?_⟩
      simp only [update]
      have : c ≠ b := fun e => by rw [e, h] at hcst; cases hcst
      simp [this, hcst]
  | arrive b h =>
    have hb := began_below i (by rw [h]; intro e; cases e)
    have hc := count_update isArrived s.phase b .arrived j.blocks
    simp only [hb, h, isArrived, true_and, Bool.false_eq_true, ↓reduceIte, Nat.add_zero] at hc
    -- the block that adds has not added. The count before the add is thus below the blocks
    have hbelow : count isArrived s.phase j.blocks < j.blocks := by
      have hle := count_le isArrived s.phase j.blocks
      by_cases hfull : count isArrived s.phase j.blocks = j.blocks
      · have := count_full isArrived s.phase j.blocks hfull b hb
        simp [h, isArrived] at this
      · omega
    have hword : (added s.arrival).1.toNat = s.arrival.toNat + 1 := by
      have hone : (1 : BitVec 64).toNat = 1 := rfl
      simp only [added, atomicAdd, rmw, BitVec.toNat_add, hone]
      rw [Nat.mod_eq_of_lt (by have := i.counted; omega)]
    have hlast : ((added s.arrival).2 = j.base + BitVec.ofNat 64 (j.blocks - 1)) ↔
        count isArrived s.phase j.blocks = j.blocks - 1 := by
      simp only [added, atomicAdd, rmw]
      constructor
      · intro e
        have := congrArg BitVec.toNat e
        rw [i.counted, BitVec.toNat_add, BitVec.toNat_ofNat, Nat.mod_eq_of_lt (a := j.blocks - 1) (by omega),
          Nat.mod_eq_of_lt (by omega)] at this
        omega
      · intro e
        apply BitVec.eq_of_toNat_eq
        rw [i.counted, BitVec.toNat_add, BitVec.toNat_ofNat, Nat.mod_eq_of_lt (a := j.blocks - 1) (by omega),
          Nat.mod_eq_of_lt (by omega)]
        omega
    refine ⟨fun c hc' => ?_, fun c hc' => ?_, fun c => ?_, ?_, fun c hl => ?_, fun c hst => ?_, fun hd => ?_⟩
    · simp only [update]
      have : c ≠ b := by omega
      simp only [this, ↓reduceIte]
      exact i.waiting_past c hc'
    · by_cases hcb : c = b
      · exact i.begun b (by rw [h]; intro e; cases e)
      · simp only [update, hcb, ↓reduceIte] at hc'
        exact i.begun c hc'
    · rw [i.fenced_list c]
      simp only [update]
      by_cases hcb : c = b
      · subst hcb; simp [h, isFenced]
      · simp [hcb]
    · simp only
      rw [hword, i.counted]
      omega
    · dsimp only at hl ⊢
      rw [hc]
      by_cases hl' : (added s.arrival).2 = j.base + BitVec.ofNat 64 (j.blocks - 1)
      · have := hlast.mp hl'
        omega
      · simp only [hl', ↓reduceIte] at hl
        have := i.lasting c hl
        omega
    · simp only [update] at hst
      by_cases hcb : c = b
      · simp [hcb] at hst
      · simp only [hcb, ↓reduceIte] at hst
        have hl := i.stored_last c hst
        have hfull := i.lasting c hl
        omega
    · obtain ⟨c, hcst⟩ := i.done_stored hd
      have hl := i.stored_last c hcst
      have hfull := i.lasting c hl
      omega
  | store b h hl =>
    have hb := began_below i (by rw [h]; intro e; cases e)
    have hc := count_update isArrived s.phase b .stored j.blocks
    simp only [hb, h, isArrived, true_and, ↓reduceIte] at hc
    have hc' : count isArrived (update s.phase b .stored) j.blocks = count isArrived s.phase j.blocks := by omega
    refine ⟨fun c hc'' => ?_, fun c hc'' => ?_, fun c => ?_, ?_, fun c hl' => ?_, fun c hst => ?_, fun _ => ?_⟩
    · simp only [update]
      have : c ≠ b := by omega
      simp only [this, ↓reduceIte]
      exact i.waiting_past c hc''
    · by_cases hcb : c = b
      · exact i.begun b (by rw [h]; intro e; cases e)
      · simp only [update, hcb, ↓reduceIte] at hc''
        exact i.begun c hc''
    · rw [i.fenced_list c]
      simp only [update]
      by_cases hcb : c = b
      · subst hcb; simp [h, isFenced]
      · simp [hcb]
    · simp only
      rw [hc']
      exact i.counted
    · simp only at hl'
      rw [hc']
      exact i.lasting c hl'
    · simp only [update] at hst
      by_cases hcb : c = b
      · rw [hcb]; exact hl
      · simp only [hcb, ↓reduceIte] at hst
        exact i.stored_last c hst
    · exact ⟨b, by simp [update]⟩

theorem reach_inv {j : Job} {s : State} (hbound : j.base.toNat + j.blocks < 2 ^ 64) (hepoch : 0 < j.epoch)
    (r : Reach j s) : Inv j s := by
  induction r with
  | start source => exact start_inv j source hepoch
  | step _ st ih => exact step_inv hbound ih st

/-! ## What the host reads -/

theorem done_after_all {j : Job} {s : State} (hbound : j.base.toNat + j.blocks < 2 ^ 64) (hepoch : 0 < j.epoch)
    (r : Reach j s) (hdone : s.done = j.epoch) : ∀ b, b < j.blocks → isArrived (s.phase b) = true := by
  have i := reach_inv hbound hepoch r
  obtain ⟨c, hc⟩ := i.done_stored hdone
  exact count_full isArrived s.phase j.blocks (i.lasting c (i.stored_last c hc))

theorem crossing_read {j : Job} {s : State} (hbound : j.base.toNat + j.blocks < 2 ^ 64) (hepoch : 0 < j.epoch)
    (hchunk : 0 < j.chunk) (hreach : j.n ≤ j.blocks * j.chunk) (r : Reach j s) (hdone : s.done = j.epoch) :
    s.prior = true ∧ ∃ src, s.snapshot = some src ∧ view j s = cpy j.dst src j.into j.from_ j.n := by
  have i := reach_inv hbound hepoch r
  obtain ⟨c, hc⟩ := i.done_stored hdone
  have hbegun := i.begun c (by rw [hc]; intro e; cases e)
  have hall := done_after_all hbound hepoch r hdone
  obtain ⟨hsnap, hprior⟩ := hbegun
  refine ⟨hprior, ?_⟩
  cases hs : s.snapshot with
  | none => rw [hs] at hsnap; cases hsnap
  | some src =>
    refine ⟨src, rfl, ?_⟩
    simp only [view, hs]
    apply grid_exact _ _ _ _ _ _ j.blocks hchunk hreach
    intro k hk
    rw [i.fenced_list k]
    refine ⟨hk, ?_⟩
    have := hall k hk
    revert this
    cases s.phase k <;> simp [isArrived, isFenced]

end Crossing.Protocol
