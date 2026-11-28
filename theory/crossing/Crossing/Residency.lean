/-!
# The residency of the grid of a job

A job kernel declares at compile time what one block of it takes: its threads, its registers a thread and its shared
bytes. The compiler caps the registers on every architecture. The stack of a thread is the stack of the platform for every
kernel, the same for each block.

Each architecture has its limits for one processor: threads, registers, shared bytes and blocks. The blocks of the kernel that one processor holds follow from the two. The launch gives the grid the
processors times that count. The part places the blocks on the processors in turn, block `b` on processor
`b % processors`.

The model rests on hypothesis H6 on the part. The part runs each block of a launch on a processor that has the
room for it. With H6, `resident` gives H4 of `Crossing.Barrier`.

The theorems:

- `computed_fits`. On any processor, the blocks that `blocksEach` computes fit within each of its limits. This holds
  for every architecture and every kernel, with no table.
- `load_grid`. Placed in turn, a grid of `processors * blocksEach` blocks puts exactly `blocksEach` blocks on each
  processor.
- `resident`. Each processor of that grid holds its blocks within its limits.
- `table_runs`. For each architecture of the table, a kernel of 256 threads and 40 registers a thread gets at least
  one block a processor. The count is thus not 0 on any part of the table.
- `table_tight`. For each architecture of the table, one block past the count does not fit. The count is thus the
  most that fits, and the bound binds.
-/

namespace Crossing.Residency

/-- The limits of one processor of an architecture. -/
structure Processor where
  threads : Nat
  registers : Nat
  shared : Nat
  blocks : Nat
  deriving DecidableEq

/-- What a job kernel declares at compile time for one block. -/
structure Declared where
  threads : Nat
  registers : Nat
  shared : Nat

/-- 1 where `count` blocks of the kernel fit one processor. -/
def fitsCount (p : Processor) (d : Declared) (count : Nat) : Prop :=
  count * d.threads ≤ p.threads ∧ count * (d.threads * d.registers) ≤ p.registers ∧ count * d.shared ≤ p.shared ∧
    count ≤ p.blocks

instance (p : Processor) (d : Declared) (count : Nat) : Decidable (fitsCount p d count) := by
  unfold fitsCount; infer_instance

/-- The quotient of a limit by what one block takes, or the limit itself where a block takes none of it. -/
def per (limit take : Nat) : Nat := if take = 0 then limit else limit / take

/-- The blocks of the kernel that one processor holds: the least of the four counts that its limits allow. -/
def blocksEach (p : Processor) (d : Declared) : Nat :=
  min (min (per p.threads d.threads) (per p.registers (d.threads * d.registers))) (min (per p.shared d.shared) p.blocks)

theorem per_fits (limit take count : Nat) (h : count ≤ per limit take) (hle : take = 0 → count ≤ limit) :
    count * take ≤ limit := by
  by_cases ht : take = 0
  · subst ht; simp
  · simp only [per, ht, ↓reduceIte] at h
    exact Nat.le_trans (Nat.mul_le_mul_right take h) (Nat.div_mul_le_self limit take)

theorem computed_fits (p : Processor) (d : Declared) : fitsCount p d (blocksEach p d) := by
  have h1 : blocksEach p d ≤ per p.threads d.threads := by
    simp only [blocksEach]; omega
  have h2 : blocksEach p d ≤ per p.registers (d.threads * d.registers) := by
    simp only [blocksEach]; omega
  have h3 : blocksEach p d ≤ per p.shared d.shared := by
    simp only [blocksEach]; omega
  have h4 : blocksEach p d ≤ p.blocks := by
    simp only [blocksEach]; omega
  refine ⟨per_fits _ _ _ h1 (fun _ => by simp_all [per]), ?_, per_fits _ _ _ h3 (fun _ => by simp_all [per]), h4⟩
  rw [Nat.mul_comm (blocksEach p d)] at *
  have := per_fits p.registers (d.threads * d.registers) (blocksEach p d) h2 (fun _ => by simp_all [per])
  rw [Nat.mul_comm] at this
  exact this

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

theorem load_grid (processors count q : Nat) (hq : q < processors) :
    load processors q (processors * count) = count := by
  induction count with
  | zero => simp [load]
  | succ k ih =>
    rw [Nat.mul_succ, load_part processors q k processors hq (Nat.le_refl _) ih]
    simp [hq]

theorem resident (p : Processor) (d : Declared) (processors q : Nat) (hq : q < processors) :
    fitsCount p d (load processors q (processors * blocksEach p d)) := by
  rw [load_grid processors (blocksEach p d) q hq]
  exact computed_fits p d

/-- The limits of one processor of each architecture of the table, by its number as `__CUDA_ARCH__` gives it. They
    are its threads, its registers, its most shared bytes and its blocks. Tables 33 and 34 of the CUDA C++
    Programming Guide give them. -/
def table : List (Nat × Processor) :=
  [(750, ⟨1024, 65536, 65536, 16⟩), (800, ⟨2048, 65536, 167936, 32⟩), (860, ⟨1536, 65536, 102400, 16⟩),
   (870, ⟨1536, 65536, 167936, 16⟩), (890, ⟨1536, 65536, 102400, 24⟩), (900, ⟨2048, 65536, 233472, 32⟩),
   (1000, ⟨2048, 65536, 233472, 32⟩), (1030, ⟨2048, 65536, 233472, 32⟩), (1100, ⟨1024, 65536, 233472, 16⟩),
   (1200, ⟨1536, 65536, 102400, 24⟩), (1210, ⟨1536, 65536, 102400, 24⟩)]

/-- A job kernel of 256 threads, 40 registers a thread, and no shared bytes. -/
def job : Declared := ⟨256, 40, 0⟩

theorem table_runs : ∀ e ∈ table, 0 < blocksEach e.2 job := by decide

theorem table_tight : ∀ e ∈ table, ¬fitsCount e.2 job (blocksEach e.2 job + 1) := by decide

end Crossing.Residency
