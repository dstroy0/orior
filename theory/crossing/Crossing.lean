import Crossing.Span
import Crossing.Carry
import Crossing.Movable
import Crossing.Arrival
import Crossing.Protocol
import Crossing.Witness
import Crossing.Barrier
import Crossing.BarrierWitness
import Crossing.Residency
import Crossing.Architecture
import Crossing.Sm86
import Crossing.Scan
import Crossing.Select
import Crossing.Sort
import Crossing.Reduce
import Crossing.Fence
import Crossing.Note

/-!
# The crossing of the host and the device

The model of includes/platform/platform_device.cu. The copy engines carry the bytes of a program between the host and
the device, after a mark at the end of the launches before them. The host waits for a mark at the end of the carry.
A grid of the device copies each span with `memor.cpy` of MMgr and fills each span with `memor.set`. Each block then
adds 1 to an arrival word with the device `atomicAdd` of embedded_types. The last block stores the epoch of the grid
into the done word, in the staging region, a cell of the host pool of MMgr that the device sees.

The host reads the done word until it holds the epoch. A cell of the device pool comes from the take and the give of
MMgr, which the cellblock theory of MMgr proves.

- `Span`: the spans of a grid cover the copy once, in any order of the threads.
- `Carry`: the carry on the copy engines gives the copy and the end of every launch before it.
- `Movable`: a crossing of a movable cell and the growth of a movable cell, each through a temporary cell, over the
  movable option of MMgr. Each one equals the copy, and a witness from the empty store meets its hypotheses.
- `Arrival`: the adds of the blocks answer the word in order, and one add alone answers the last value.
- `Protocol`: the steps of the host and the blocks, with the hypotheses H1, H2 and H3 as guards and effects. A done
  word at the epoch gives the copy, and the end of every launch before the crossing.
- `Witness`: a run that meets every hypothesis and reaches the done word. A state before it, where the view is
  short. The guard of H3, which holds each block at the start.
- `Barrier`: the barrier of the grid of a job kernel. A block passes a round only once every block arrives in it.
- `BarrierWitness`: two blocks through two rounds, and a block that waits for the other.
- `Residency`: the blocks of a processor follow from its limits and the declared use of a job kernel, on any part.
  The grid of the processors times that count holds each processor in its limits, H4 of `Barrier` under H6.
- `Architecture`: the invariants of an architecture. On any architecture that meets them, a job kernel within the
  bounds of the platform runs and fits.
- `Sm86`: the model of sm_86, which proves each invariant.
- `Scan`: the prefix sum of the device in tiles, which writes the exclusive prefix of each word, in any word width.
- `Select`: the selection through the prefix sum, which keeps the words that pass in their order at distinct places.
- `Sort`: the radix sort. Each pass is a stable permutation by one digit. The passes order the keys by their low
  digits, then by the order of the input.
- `Reduce`: the maximum in tiles, which equals the maximum of the words for any tile.
- `Fence`: the bounded launch between two fences on one stream. The done word of the second fence gives the end of
  the launch, and the stamps of the fences bound its run.
- `Note`: the record of the note of the device. Of the claims of the record from 0, exactly one answers 0, and that
  thread alone writes the note.
-/
