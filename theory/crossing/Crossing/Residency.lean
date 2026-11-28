/-!
# The residency of the grid of a job

A job kernel declares at compile time what one block of it takes. That is its threads, its registers a thread under
its launch bounds, and its shared bytes. It also declares the blocks that one processor holds. The stack of a thread
is the stack of the platform for every kernel, the same for each block. The launch gives the grid the
processors times the declared blocks. The part places the blocks on the processors in turn, block `b` on processor
`b % processors`.

The model rests on hypothesis H6 on the part. The part runs each block of a launch on a processor that has the
room for it. With H6, `resident` gives H4 of `Crossing.Barrier`.

The theorems:

- `load_grid`. Placed in turn, a grid of `processors * blocksEach` blocks puts exactly `blocksEach` blocks on each
  processor.
- `resident`. Where the declared blocks fit one processor, each processor holds its blocks within its limits of
  threads, registers, shared bytes and blocks.
- `sm86_fits`. A kernel of 256 threads with 40 registers a thread, 6 blocks a processor, fits a processor of sm_86. So
  the hypothesis of `resident` holds for a real part, and the bound is not empty.
- `sm86_seven_over`. A seventh such block does not fit. Seven blocks thus fail the hypothesis, and it binds.
-/

namespace Crossing.Residency

/-- The limits of one processor of a part. -/
structure Processor where
  threads : Nat
  registers : Nat
  shared : Nat
  blocks : Nat

/-- What a job kernel declares at compile time for one block, and the blocks of it that a processor holds. -/
structure Declared where
  threads : Nat
  registers : Nat
  shared : Nat
  blocksEach : Nat

/-- 1 where `count` blocks of the kernel fit one processor. -/
def fitsCount (p : Processor) (d : Declared) (count : Nat) : Prop :=
  count * d.threads ≤ p.threads ∧ count * d.threads * d.registers ≤ p.registers ∧ count * d.shared ≤ p.shared ∧
    count ≤ p.blocks

/-- 1 where the declared blocks fit one processor. -/
def fits (p : Processor) (d : Declared) : Prop := fitsCount p d d.blocksEach

/-- The blocks among the first `n` that the part places on processor `q`, in turn. -/
def load (processors q : Nat) : Nat → Nat
  | 0 => 0
  | n + 1 => load processors q n + (if n % processors = q then 1 else 0)

theorem load_part (processors q k r : Nat) (hq : q < processors) (hr : r ≤ processors)
    (hbase : load processors q (processors * k) = k) :
    load processors q (processors * k + r) = k + (if q < r then 1 else 0) := by
  induction r with
  | zero => simp [hbase]
  | succ r ih =>
    have hstep : processors * k + (r + 1) = (processors * k + r) + 1 := by omega
    have hmod : (processors * k + r) % processors = r := by
      rw [Nat.mul_add_mod]
      exact Nat.mod_eq_of_lt (by omega)
    rw [hstep, load, ih (by omega), hmod]
    by_cases h1 : q < r
    · have : q < r + 1 := by omega
      have : r ≠ q := by omega
      simp [*]
    · by_cases h2 : r = q
      · subst h2; simp
      · have : ¬(q < r + 1) := by omega
        simp [*]

theorem load_grid (processors blocksEach q : Nat) (hq : q < processors) :
    load processors q (processors * blocksEach) = blocksEach := by
  induction blocksEach with
  | zero => simp [load]
  | succ k ih =>
    rw [Nat.mul_succ, load_part processors q k processors hq (Nat.le_refl _) ih]
    simp [hq]

theorem resident (p : Processor) (d : Declared) (processors q : Nat) (hq : q < processors) (hfit : fits p d) :
    fitsCount p d (load processors q (processors * d.blocksEach)) := by
  rw [load_grid processors d.blocksEach q hq]
  exact hfit

/-- One processor of sm_86: 1536 threads, 65536 registers, 102400 shared bytes, 16 blocks. -/
def sm86 : Processor := ⟨1536, 65536, 102400, 16⟩

/-- A job kernel of 256 threads, 40 registers a thread, no shared bytes, 6 blocks a processor. -/
def job : Declared := ⟨256, 40, 0, 6⟩

theorem sm86_fits : fits sm86 job := by
  unfold fits fitsCount sm86 job
  decide

theorem sm86_seven_over : ¬fitsCount sm86 job 7 := by
  unfold fitsCount sm86 job
  decide

end Crossing.Residency
