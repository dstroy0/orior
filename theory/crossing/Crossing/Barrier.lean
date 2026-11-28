import EmbeddedTypes.Device
import Crossing.Protocol

/-!
# The barrier of a grid

The blocks of a job kernel sync between the stages of the job. Each block reads the generation word, and its first
thread then adds 1 to the arrival word with `atomicAdd` of the device arm of embedded_types. The add that answers
`(generation + 1) * blocks - 1` comes last in its round, and it raises the generation word by 1. Each other block
waits until the generation word moves past the round that it read. Then it passes.

The blocks of the barrier are the blocks of the launch, which each block reads from its grid. A kernel of one thread
sets both words to 0 on the stream before the launch. H3 runs it first.


The model rests on hypothesis H4 on the launch. Every block of the grid is resident at once. Each block that waits
thus lets the others run. H4 is a claim of liveness alone. No theorem here needs it, since each theorem is a claim of
safety.

The blocks that a processor holds follow from the limits of the architecture and the declared use of the job kernel.
The grid is the processors times that count. `Crossing.Residency` shows that each processor then holds its blocks.

The theorems:

- `reach_inv`. In each state that the steps reach, the generation counts the rounds that every block finished. Each
  block stands in the round of the generation, or arrives in it and waits. The arrival word is the generation times the
  blocks, plus the count of blocks that arrived in the round.
- `pass_after_all`. A block passes the barrier of round `k` only where every block arrives in round `k` first.
-/

namespace Crossing.Barrier

open EmbeddedTypes.Device

/-- The phase of one block: at the start of round `k`, or arrived in round `k` until it passes. -/
inductive Phase where
  | ready (k : Nat)
  | waiting (k : Nat)
  deriving DecidableEq

/-- The rounds that a block arrived in. -/
def arrivals : Phase → Nat
  | .ready k => k
  | .waiting k => k + 1

structure State where
  phase : Nat → Phase
  arrival : BitVec 64
  generation : Nat

/-- The grid at its launch: every block at the start of round 0, both words at 0. -/
def start : State := ⟨fun _ => .ready 0, 0, 0⟩

def update (phase : Nat → Phase) (b : Nat) (v : Phase) : Nat → Phase := fun c => if c = b then v else phase c

/-- The blocks below `m` whose phase meets `p`. -/
def count (p : Phase → Bool) (phase : Nat → Phase) : Nat → Nat
  | 0 => 0
  | m + 1 => count p phase m + (if p (phase m) = true then 1 else 0)

/-- 1 for a block that arrived in round `g`. -/
def arrivedIn (g : Nat) : Phase → Bool
  | .waiting k => k == g
  | .ready _ => false

inductive Step (blocks rounds : Nat) : State → State → Prop where
  /-- A block below the grid arrives in the round that it reads in the generation word, below the bound of rounds. -/
  | arrive (s : State) (b k : Nat) (hb : b < blocks) (h : s.phase b = .ready k) (hk : k < rounds) :
      Step blocks rounds s
        { s with phase := update s.phase b (.waiting k), arrival := (atomicAdd s.arrival 1).1,
                 generation := if (atomicAdd s.arrival 1).2 = BitVec.ofNat 64 ((k + 1) * blocks - 1) then k + 1
                               else s.generation }
  /-- A block that waits in round `k` passes once the generation word moved past `k`. -/
  | pass (s : State) (b k : Nat) (h : s.phase b = .waiting k) (hg : k < s.generation) :
      Step blocks rounds s { s with phase := update s.phase b (.ready (k + 1)) }

inductive Reach (blocks rounds : Nat) : State → Prop where
  | launch : Reach blocks rounds Barrier.start
  | step {s t : State} : Reach blocks rounds s → Step blocks rounds s t → Reach blocks rounds t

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

theorem count_none (p : Phase → Bool) (phase : Nat → Phase) (m : Nat) (h : ∀ k, k < m → p (phase k) = false) :
    count p phase m = 0 := by
  induction m with
  | zero => rfl
  | succ m ih =>
    simp only [count, h m (by omega), Bool.false_eq_true, ↓reduceIte, Nat.add_zero]
    exact ih (fun k hk => h k (by omega))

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

structure Inv (blocks : Nat) (s : State) : Prop where
  /-- A block past the grid never arrives. -/
  outside : ∀ b, blocks ≤ b → s.phase b = .ready 0
  /-- Each block below the grid stands in the round of the generation, or arrived in it. -/
  in_round : ∀ b, b < blocks → s.phase b = .ready s.generation ∨ s.phase b = .waiting s.generation ∨
    (∃ k, s.phase b = .waiting k ∧ k + 1 = s.generation)
  /-- The arrival word: the rounds that finished times the blocks, plus the blocks that arrived in this round. -/
  counted : s.arrival.toNat = s.generation * blocks + count (arrivedIn s.generation) s.phase blocks

theorem start_inv (blocks : Nat) : Inv blocks start := by
  refine ⟨fun b _ => rfl, fun b _ => Or.inl rfl, ?_⟩
  simp only [start]
  rw [count_none]
  · simp
  · intro k _; rfl

theorem step_inv {blocks rounds : Nat} {s t : State} (hbound : rounds * blocks < 2 ^ 64) (i : Inv blocks s)
    (st : Step blocks rounds s t) : Inv blocks t := by
  cases st with
  | arrive b k hb h hk =>
    -- the block reads the generation of its round
    have hkg : k = s.generation := by
      rcases i.in_round b hb with e | e | ⟨j, e, _⟩ <;> rw [h] at e <;> cases e
      rfl
    subst hkg
    have hc := count_update (arrivedIn s.generation) s.phase b (.waiting s.generation) blocks
    simp only [hb, h, arrivedIn, true_and, Bool.false_eq_true, ↓reduceIte, Nat.add_zero, beq_self_eq_true,
      and_self] at hc
    have hle := count_le (arrivedIn s.generation) (update s.phase b (.waiting s.generation)) blocks
    have hbelow : count (arrivedIn s.generation) s.phase blocks + 1 ≤ blocks := by omega
    have hkb : (s.generation + 1) * blocks ≤ rounds * blocks := Nat.mul_le_mul_right _ (by omega)
    have hkn : (s.generation + 1) * blocks = s.generation * blocks + blocks := Nat.succ_mul s.generation blocks
    have hword : (atomicAdd s.arrival 1).1.toNat = s.arrival.toNat + 1 := by
      have hone : (1 : BitVec 64).toNat = 1 := rfl
      simp only [atomicAdd, rmw, BitVec.toNat_add, hone]
      rw [Nat.mod_eq_of_lt (by have := i.counted; omega)]
    have hlast : (atomicAdd s.arrival 1).2 = BitVec.ofNat 64 ((s.generation + 1) * blocks - 1) ↔
        count (arrivedIn s.generation) s.phase blocks + 1 = blocks := by
      simp only [atomicAdd, rmw]
      constructor
      · intro e
        have := congrArg BitVec.toNat e
        rw [i.counted, BitVec.toNat_ofNat, Nat.mod_eq_of_lt (by omega)] at this
        omega
      · intro e
        apply BitVec.eq_of_toNat_eq
        rw [i.counted, BitVec.toNat_ofNat, Nat.mod_eq_of_lt (by omega)]
        omega
    by_cases hl : (atomicAdd s.arrival 1).2 = BitVec.ofNat 64 ((s.generation + 1) * blocks - 1)
    · -- the last add of the round: every block arrived, and the generation moves
      have hfull := hlast.mp hl
      have hall := count_full (arrivedIn s.generation) (update s.phase b (.waiting s.generation)) blocks (by omega)
      refine ⟨fun c hc' => ?_, fun c hc' => ?_, ?_⟩
      · simp only [update]
        have : c ≠ b := by omega
        simp only [this, ↓reduceIte]
        exact i.outside c hc'
      · simp only [hl, ↓reduceIte]
        refine Or.inr (Or.inr ⟨s.generation, ?_, rfl⟩)
        have := hall c hc'
        revert this
        cases update s.phase b (.waiting s.generation) c <;> simp [arrivedIn]
      · simp only [hl, ↓reduceIte]
        have hzero : count (arrivedIn (s.generation + 1)) (update s.phase b (.waiting s.generation)) blocks = 0 := by
          apply count_none
          intro c hc'
          have := hall c hc'
          revert this
          cases update s.phase b (.waiting s.generation) c <;> simp [arrivedIn] <;> omega
        rw [hword, i.counted, hzero, hkn]
        omega
    · -- an add before the last: the generation stays
      refine ⟨fun c hc' => ?_, fun c hc' => ?_, ?_⟩
      · simp only [update]
        have : c ≠ b := by omega
        simp only [this, ↓reduceIte]
        exact i.outside c hc'
      · simp only [hl, ↓reduceIte, update]
        by_cases hcb : c = b
        · simp [hcb]
        · simp only [hcb, ↓reduceIte]
          exact i.in_round c hc'
      · simp only [hl, ↓reduceIte]
        rw [hword, i.counted]
        omega
  | pass b k h hg =>
    have hb : b < blocks := by
      by_cases hb : blocks ≤ b
      · have := i.outside b hb; rw [h] at this; cases this
      · omega
    -- the block waits in the round before the generation
    have hkg : k + 1 = s.generation := by
      rcases i.in_round b hb with e | e | ⟨j, e, hj⟩ <;> rw [h] at e <;> cases e
      · omega
      · exact hj
    have hc := count_update (arrivedIn s.generation) s.phase b (.ready (k + 1)) blocks
    have hnot : arrivedIn s.generation (Phase.waiting k) = false := by simp [arrivedIn]; omega
    have hready : arrivedIn s.generation (Phase.ready (k + 1)) = false := rfl
    simp only [hb, h, hnot, hready, Bool.false_eq_true, ↓reduceIte, Nat.add_zero, and_false] at hc
    refine ⟨fun c hc' => ?_, fun c hc' => ?_, ?_⟩
    · simp only [update]
      have : c ≠ b := by omega
      simp only [this, ↓reduceIte]
      exact i.outside c hc'
    · simp only [update]
      by_cases hcb : c = b
      · simp [hcb, hkg]
      · simp only [hcb, ↓reduceIte]
        exact i.in_round c hc'
    · dsimp only
      rw [hc]
      exact i.counted

theorem reach_inv {blocks rounds : Nat} {s : State} (hbound : rounds * blocks < 2 ^ 64)
    (r : Reach blocks rounds s) : Inv blocks s := by
  induction r with
  | launch => exact start_inv blocks
  | step _ st ih => exact step_inv hbound ih st

/-- The guard of the pass of round `k`, a generation past `k`, finds every block of the grid arrived in round `k`. -/
theorem pass_after_all {blocks rounds : Nat} {s : State} (hbound : rounds * blocks < 2 ^ 64)
    (r : Reach blocks rounds s) (k : Nat) (hg : k < s.generation) :
    ∀ c, c < blocks → k + 1 ≤ arrivals (s.phase c) := by
  have i := reach_inv hbound r
  intro c hc
  rcases i.in_round c hc with e | e | ⟨j, e, hj⟩ <;> rw [e] <;> simp only [arrivals] <;> omega

end Crossing.Barrier
