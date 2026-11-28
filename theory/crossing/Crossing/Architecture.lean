import Crossing.Residency

/-!
# The invariants of an architecture

An architecture is the limits of one of its processors, with the proofs of the invariants that the platform reads in
them. A model of an architecture gives the limits and proves each invariant. The theorems of this file then hold on
that architecture, with no word of it past its fields.

The invariants:

- `threads_positive`, `blocks_positive`. A processor holds a thread and a block.
- `warp_whole`. Its threads are whole warps of 32 lanes.
- `block_threads`. It holds a block of 1024 threads, the most that a block takes.
- `block_registers`. It holds the registers of a block of 1024 threads at 64 registers a thread, the budget of a job
  kernel of the platform.
- `block_shared`. It holds the 48 KB of shared bytes that any block takes with no attribute of its kernel.

The theorems:

- `job_runs`. On any architecture that meets the invariants, a job kernel within the bounds of the platform gets at
  least one block a processor. The grid of the job is thus never empty.
- `job_fits`. On the same architecture, the grid of the processors times that count holds each processor within its
  limits.
-/

namespace Crossing.Architecture

open Crossing.Residency

/-- The shared bytes that a block of any kernel takes with no attribute of the kernel set. -/
def sharedBlock : Nat := 49152

/-- The registers a thread of a job kernel of the platform, PLATFORM_DEVICE_JOB_REGISTERS. -/
def jobRegisters : Nat := 64

/-- An architecture: the number that `__CUDA_ARCH__` gives it, the limits of one processor, and the invariants. -/
structure Architecture where
  number : Nat
  processor : Processor
  threads_positive : 0 < processor.threads
  blocks_positive : 0 < processor.blocks
  warp_whole : processor.threads % 32 = 0
  block_threads : 1024 ≤ processor.threads
  block_registers : 1024 * jobRegisters ≤ processor.registers
  block_shared : sharedBlock ≤ processor.shared

/-- A job kernel within the bounds of the platform. It has up to 1024 threads and the register budget of the
    platform, and it takes at max the shared bytes of any block. -/
structure Job where
  declared : Declared
  threads_positive : 0 < declared.threads
  threads_most : declared.threads ≤ 1024
  registers_budget : declared.registers ≤ jobRegisters
  shared_most : declared.shared ≤ sharedBlock

theorem per_positive (limit take : Nat) (h : take ≤ limit) (hl : 0 < limit) : 0 < per limit take := by
  unfold per
  split
  · exact hl
  · exact Nat.div_pos h (by omega)

theorem job_runs (a : Architecture) (j : Job) : 0 < blocksEach a.processor j.declared := by
  have ht := j.threads_positive
  have hm := j.threads_most
  have hr := j.registers_budget
  have hs := j.shared_most
  have h1 : 0 < per a.processor.threads j.declared.threads :=
    per_positive _ _ (Nat.le_trans hm a.block_threads) a.threads_positive
  have hregs : j.declared.threads * j.declared.registers ≤ 1024 * jobRegisters :=
    Nat.mul_le_mul hm hr
  have h2 : 0 < per a.processor.registers (j.declared.threads * j.declared.registers) :=
    per_positive _ _ (Nat.le_trans hregs a.block_registers)
      (Nat.lt_of_lt_of_le (by decide) a.block_registers)
  have h3 : 0 < per a.processor.shared j.declared.shared :=
    per_positive _ _ (Nat.le_trans hs a.block_shared) (Nat.lt_of_lt_of_le (by decide) a.block_shared)
  have h4 := a.blocks_positive
  simp only [blocksEach]
  omega

theorem job_fits (a : Architecture) (j : Job) (processors q : Nat) (hq : q < processors) :
    fitsCount a.processor j.declared (load processors q (processors * blocksEach a.processor j.declared)) :=
  resident a.processor j.declared processors q hq

end Crossing.Architecture
