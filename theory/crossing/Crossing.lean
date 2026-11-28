import Crossing.Span
import Crossing.Rounds
import Crossing.Arrival
import Crossing.Fence

/-!
# The crossing of the host and the device

The model of includes/platform/platform_device.cu. The bytes of a program cross through one staging region. That
region is a cell of the host pool of MMgr that the device sees. A grid of the device copies each span with
`memor.cpy` of MMgr and fills each span with `memor.set`. Each block then adds 1 to an arrival word with the device
`atomicAdd` of embedded_types. The last block stores the epoch of the crossing into the done word.

The host
reads the done word until it holds the epoch. A cell of the device pool comes from the take and the give of MMgr,
which the cellblock theory of MMgr proves.

- `Span`: the spans of a grid cover the copy once, in any order of the threads.
- `Rounds`: the rounds through the staging region are the one copy, in either direction.
- `Arrival`: the last add is the add after every block, and it alone stores the epoch.
- `Fence`: the wait for the device, and the hypotheses H1, H2 and H3 that the model rests on.
-/
