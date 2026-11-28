import Crossing.Architecture

/-!
# sm_86

The model of the architecture of compute capability 8.6. One processor holds 1536 threads, 65536 registers, 102400
shared bytes and 16 blocks, as Tables 33 and 34 of the CUDA C++ Programming Guide give them. The model proves each
invariant of `Crossing.Architecture` for these limits.

The theorems:

- `sm86_job`. A job kernel of 256 threads at the register budget of the platform gets 4 blocks a processor on sm_86.
  The registers bound the count, as 256 threads at 64 registers each take a quarter of the registers of a processor.
- `sm86_job_runs`, `sm86_job_fits`. The theorems of `Crossing.Architecture` on sm_86.
- `sm86_in_table`. The limits of this model are the limits of the table that the platform holds for 860.
-/

namespace Crossing.Sm86

open Crossing.Residency
open Crossing.Architecture

/-- The limits of one processor of sm_86. -/
def processor : Processor := ⟨1536, 65536, 102400, 16⟩

/-- sm_86, with a proof of each invariant. -/
def sm86 : Architecture where
  number := 860
  processor := processor
  threads_positive := by decide
  blocks_positive := by decide
  warp_whole := by decide
  block_threads := by decide
  block_registers := by decide
  block_shared := by decide

/-- A job kernel of 256 threads at the register budget of the platform, with no shared bytes. -/
def job : Job where
  declared := ⟨256, jobRegisters, 0⟩
  threads_positive := by decide
  threads_most := by decide
  registers_budget := by decide
  shared_most := by decide

theorem sm86_job : blocksEach sm86.processor job.declared = 4 := by decide

theorem sm86_job_runs : 0 < blocksEach sm86.processor job.declared := job_runs sm86 job

theorem sm86_job_fits (processors q : Nat) (hq : q < processors) :
    fitsCount sm86.processor job.declared (load processors q (processors * blocksEach sm86.processor job.declared)) :=
  job_fits sm86 job processors q hq

theorem sm86_in_table : (sm86.number, sm86.processor) ∈ table := by decide

end Crossing.Sm86
