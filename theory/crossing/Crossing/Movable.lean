import Crossing.Span
import Crossing.Carry
import LocusCarcerum.Vector

/-!
# The crossings of a movable cell

A movable cell of the device pool is a cell of the movable option of MMgr (`LocusCarcerum.Vector`). Its handle names
it, and no address does. A read copies a span of the cell out to a buffer (`mmgr_movable_buf_read`), and a write copies
a buffer into a span of the cell (`mmgr_movable_buf_write`). The option has no copy from one cell to another
(`LocusCarcerum.Vector.no_copy`). A copy engine needs an address, and so it cannot carry the bytes of a movable cell.

The span grid of a movable cell (includes/platform/platform_device.cu, `platform_device_movable_span_kernel`) thus goes
through a temporary cell of the device, which has an address. Thread `k` of the grid reads span `k` of the movable cell
into the temporary cell, or writes span `k` of the temporary cell into the movable cell. The span of thread `k` is the
span of `Crossing.Span`. The bytes of a cell are the elements of its payload.

- A crossing into a movable cell (`platform_device_movable_crossed_into`) is the carry of the bytes of the host into
  the temporary cell (`Crossing.Carry`), then the grid of the writes.
- A crossing out of a movable cell (`platform_device_movable_crossed_out`) is the grid of the reads into the temporary
  cell, then the carry of the temporary cell to the host.
- The growth of a movable cell (`platform_device_movable_grown`) is the grid of the reads of the old cell into the
  temporary cell, then the grid of the writes of the temporary cell into the new cell.

The theorems:

- `read_exact`. The reads of the spans of every thread, in any order, put into the temporary cell the copy of the `n`
  bytes of the payload.
- `written_exact`. The writes of the spans of every thread, in any order, give the payload the copy of the `n` bytes
  of the temporary cell. The writes change the payload of no other cell, and they take no identity.
- `crossed_into_read`. Where the carry reached its done mark, the grid of the writes gives the movable cell the copy of
  the bytes of the host.
- `crossed_out_read`. Where the carry of the temporary cell reached its done mark, the host holds the copy of the
  bytes of the movable cell.
- `grown_exact`. The growth gives the new cell the copy of the kept bytes of the old cell, and the old cell keeps its
  payload until it goes back.

The witnesses. Each one gives a store that the steps of the movable option reach from the empty store. All the
hypotheses of its theorem hold there at the same time, and the claim changes a byte. So no theorem holds only because
no state meets its hypotheses.

- `read_witness`, `written_witness`, `crossed_into_witness`, `crossed_out_witness` and `grown_witness`, one for each
  theorem above. Each carry in them reaches its done mark through `Crossing.Carry.done_each`.
-/

namespace Crossing.Movable

open Crossing.Span
open LocusCarcerum.Vector

/-- `count` bytes of the memory `m` from `place`, as a buffer. -/
def bytesOf (m : Memory) (place count : Nat) : List Nat := (List.range count).map fun i => m (place + i)

theorem bytesOf_length (m : Memory) (place count : Nat) : (bytesOf m place count).length = count := by
  simp [bytesOf]

theorem bytesOf_getD (m : Memory) (place count i : Nat) (h : i < count) :
    (bytesOf m place count).getD i 0 = m (place + i) := by
  simp [bytesOf, List.getD_eq_getElem?_getD, h]

/-- The slice of a payload is the buffer of its elements. -/
theorem slice_bytes (p : Payload Nat) (place count : Nat) : slice p place count = bytesOf p.elem place count := rfl

/-- A buffer put into the memory of a temporary cell from `place`. -/
def put (dst : Memory) (place : Nat) (buf : List Nat) : Memory :=
  fun a => if place ≤ a ∧ a < place + buf.length then buf.getD (a - place) 0 else dst a

/-- A buffer of the bytes of `m`, put into `dst`, is the copy of those bytes. -/
theorem put_bytes (dst m : Memory) (place from_ count : Nat) :
    put dst place (bytesOf m from_ count) = cpy dst m place from_ count := by
  funext a
  simp only [put, cpy, bytesOf_length]
  by_cases h : place ≤ a ∧ a < place + count
  · rw [ite_eq_left h, ite_eq_left h]
    exact bytesOf_getD m from_ count (a - place) (by omega)
  · simp only [h, ↓reduceIte]

/-- A buffer of the bytes of `m`, written over a payload, is the copy of those bytes into its elements. -/
theorem spliced_bytes (q : Payload Nat) (m : Memory) (place from_ count : Nat) :
    spliced q place (bytesOf m from_ count) = ⟨q.len, cpy q.elem m place from_ count⟩ := by
  simp only [spliced, bytesOf_length]
  congr 1
  funext j
  simp only [cpy]
  by_cases h : place ≤ j ∧ j < place + count
  · rw [ite_eq_left h, ite_eq_left h]
    exact bytesOf_getD m from_ count (j - place) (by omega)
  · simp only [h, ↓reduceIte]

/-- A write whose span passes the payload changes nothing. -/
theorem write_unfit (s : Store Nat) (id place : Nat) (buf : List Nat) (q : Payload Nat) (hq : s.payload id = some q)
    (h : ¬place + buf.length ≤ q.len) : write s id place buf = s := by
  simp [write, hq, h]

/-! ## The grid of the reads -/

/-- Thread `k` of the grid of the reads: span `k` of the movable cell `id` from `off`, read out and put into the
    temporary cell from `into`. A read that the cell refuses puts nothing. -/
def spanRead (s : Store Nat) (id off : Nat) (dst : Memory) (into n chunk k : Nat) : Memory :=
  match read s id (off + k * chunk) (spanCount n chunk k) with
  | some buf => put dst (into + k * chunk) buf
  | none => dst

/-- The reads of a list of threads, in the order of the list, the head last. -/
def spansRead (s : Store Nat) (id off : Nat) (dst : Memory) (into n chunk : Nat) : List Nat → Memory
  | [] => dst
  | k :: rest => spanRead s id off (spansRead s id off dst into n chunk rest) into n chunk k

theorem span_read_copy (s : Store Nat) (id off : Nat) (dst : Memory) (into n chunk k : Nat) (p : Payload Nat)
    (hp : s.payload id = some p) (hfit : off + n ≤ p.len) :
    spanRead s id off dst into n chunk k = spanCopy dst p.elem into off n chunk k := by
  unfold spanRead spanCopy
  by_cases hfits : off + k * chunk + spanCount n chunk k ≤ p.len
  · rw [read_fits s id _ _ p hp hfits]
    exact put_bytes dst p.elem (into + k * chunk) (off + k * chunk) (spanCount n chunk k)
  · have hz : spanCount n chunk k = 0 := by
      simp only [spanCount] at hfits ⊢
      omega
    have hnot : ¬off + k * chunk ≤ p.len := by
      rw [hz] at hfits
      omega
    have hr : read s id (off + k * chunk) 0 = none := by simp [LocusCarcerum.Vector.read, hp, hnot]
    rw [hz, cpy_zero, hr]

theorem spansRead_copied (s : Store Nat) (id off : Nat) (dst : Memory) (into n chunk : Nat) (p : Payload Nat)
    (hp : s.payload id = some p) (hfit : off + n ≤ p.len) (l : List Nat) :
    spansRead s id off dst into n chunk l = spansCopied dst p.elem into off n chunk l := by
  induction l with
  | nil => rfl
  | cons k rest ih =>
    rw [spansRead, spansCopied, ih]
    exact span_read_copy s id off _ into n chunk k p hp hfit

theorem read_exact (s : Store Nat) (id off : Nat) (dst : Memory) (into n chunk threads : Nat) (p : Payload Nat)
    (hp : s.payload id = some p) (hfit : off + n ≤ p.len) (hchunk : 0 < chunk) (hreach : n ≤ threads * chunk)
    (l : List Nat) (hall : ∀ k, k < threads → k ∈ l) :
    spansRead s id off dst into n chunk l = cpy dst p.elem into off n := by
  rw [spansRead_copied s id off dst into n chunk p hp hfit l, grid_exact _ _ _ _ _ _ threads hchunk hreach l hall]

/-! ## The grid of the writes -/

/-- The writes of a list of threads, in the order of the list, the head last. Thread `k` writes span `k` of the
    temporary cell from `from_` into the movable cell `id` from `off`. -/
def spansWritten (s : Store Nat) (id off : Nat) (src : Memory) (from_ n chunk : Nat) : List Nat → Store Nat
  | [] => s
  | k :: rest =>
    write (spansWritten s id off src from_ n chunk rest) id (off + k * chunk)
      (bytesOf src (from_ + k * chunk) (spanCount n chunk k))

theorem written_payload (s : Store Nat) (id off : Nat) (src : Memory) (from_ n chunk : Nat) (p : Payload Nat)
    (hp : s.payload id = some p) (hfit : off + n ≤ p.len) (l : List Nat) :
    (spansWritten s id off src from_ n chunk l).payload id = some ⟨p.len, spansCopied p.elem src off from_ n chunk l⟩ := by
  induction l with
  | nil =>
    rw [spansWritten, hp]
    rfl
  | cons k rest ih =>
    rw [spansWritten, spansCopied, spanCopy]
    by_cases hfits : off + k * chunk + spanCount n chunk k ≤ p.len
    · rw [write_here _ id _ _ _ ih (by rw [bytesOf_length]; exact hfits), spliced_bytes]
    · have hz : spanCount n chunk k = 0 := by
        simp only [spanCount] at hfits ⊢
        omega
      rw [write_unfit _ id _ _ _ ih (by rw [bytesOf_length]; exact hfits), hz, cpy_zero]
      exact ih

theorem written_other (s : Store Nat) (id off : Nat) (src : Memory) (from_ n chunk : Nat) (l : List Nat) (y : Nat)
    (hy : y ≠ id) : (spansWritten s id off src from_ n chunk l).payload y = s.payload y := by
  induction l with
  | nil => rfl
  | cons k rest ih => rw [spansWritten, write_other _ _ _ _ y hy, ih]

theorem written_next (s : Store Nat) (id off : Nat) (src : Memory) (from_ n chunk : Nat) (l : List Nat) :
    (spansWritten s id off src from_ n chunk l).next = s.next := by
  induction l with
  | nil => rfl
  | cons k rest ih => rw [spansWritten, write_next, ih]

theorem written_exact (s : Store Nat) (id off : Nat) (src : Memory) (from_ n chunk threads : Nat) (p : Payload Nat)
    (hp : s.payload id = some p) (hfit : off + n ≤ p.len) (hchunk : 0 < chunk) (hreach : n ≤ threads * chunk)
    (l : List Nat) (hall : ∀ k, k < threads → k ∈ l) :
    (spansWritten s id off src from_ n chunk l).payload id = some ⟨p.len, cpy p.elem src off from_ n⟩ := by
  rw [written_payload s id off src from_ n chunk p hp hfit l, grid_exact _ _ _ _ _ _ threads hchunk hreach l hall]

/-! ## The crossings and the growth -/

theorem crossed_into_read (s : Store Nat) (id offset : Nat) (working host : Memory) (from_ n chunk threads : Nat)
    (p : Payload Nat) (hp : s.payload id = some p) (hfit : offset + n ≤ p.len) (hchunk : 0 < chunk)
    (hreach : n ≤ threads * chunk) (l : List Nat) (hall : ∀ k, k < threads → k ∈ l) {t : Carry.State}
    (r : Carry.Reach ⟨host, working, 0, from_, n⟩ t) (hdone : t.done = true) :
    (spansWritten s id offset t.dst 0 n chunk l).payload id = some ⟨p.len, cpy p.elem host offset from_ n⟩ := by
  rw [(Carry.carry_read r hdone).2]
  dsimp only
  rw [written_exact s id offset _ 0 n chunk threads p hp hfit hchunk hreach l hall, two_hop]

theorem crossed_out_read (s : Store Nat) (id offset : Nat) (working host : Memory) (into n chunk threads : Nat)
    (p : Payload Nat) (hp : s.payload id = some p) (hfit : offset + n ≤ p.len) (hchunk : 0 < chunk)
    (hreach : n ≤ threads * chunk) (l : List Nat) (hall : ∀ k, k < threads → k ∈ l) {t : Carry.State}
    (r : Carry.Reach ⟨spansRead s id offset working 0 n chunk l, host, into, 0, n⟩ t) (hdone : t.done = true) :
    t.dst = cpy host p.elem into offset n := by
  rw [(Carry.carry_read r hdone).2]
  dsimp only
  rw [read_exact s id offset working 0 n chunk threads p hp hfit hchunk hreach l hall, two_hop]

theorem grown_exact (s : Store Nat) (old grown : Nat) (working : Memory) (kept chunk threads : Nat)
    (p q : Payload Nat) (hp : s.payload old = some p) (hq : s.payload grown = some q) (hne : grown ≠ old)
    (hkept : kept ≤ p.len) (hroom : kept ≤ q.len) (hchunk : 0 < chunk) (hreach : kept ≤ threads * chunk)
    (l : List Nat) (hall : ∀ k, k < threads → k ∈ l) :
    (spansWritten s grown 0 (spansRead s old 0 working 0 kept chunk l) 0 kept chunk l).payload grown =
        some ⟨q.len, cpy q.elem p.elem 0 0 kept⟩ ∧
      (spansWritten s grown 0 (spansRead s old 0 working 0 kept chunk l) 0 kept chunk l).payload old = some p := by
  refine ⟨?_, ?_⟩
  · rw [written_exact s grown 0 _ 0 kept chunk threads q hq (by omega) hchunk hreach l hall,
      read_exact s old 0 working 0 kept chunk threads p hp (by omega) hchunk hreach l hall, two_hop]
  · rw [written_other _ _ _ _ _ _ _ _ old (Ne.symm hne)]
    exact hp

/-- A give of the movable option changes the payload of no other identity. -/
theorem release_keeps (s : Store Nat) (id y : Nat) (hy : y ≠ id) : (release s id).payload y = s.payload y := by
  simp [release, LocusCarcerum.Vector.update, hy]

/-! ## The witnesses of the hypotheses

The store of each witness comes from the steps of the movable option of MMgr (`LocusCarcerum.Vector.apply`), from the
empty store of the guard. Cell 0 holds the 4 bytes 5, 6, 7 and 8. The grid has 2 threads of 3 bytes, and so the span
of thread 1 is short. The threads run in the order 1, then 0. In each witness, all the hypotheses of a theorem hold
at the same time, and its claim moves a byte that the state before did not hold. -/

/-- A temporary cell of zeros. -/
def zeros : Memory := fun _ => 0

/-- The bytes of the host: the byte at address `a` is `a + 20`. -/
def host : Memory := fun a => a + 20

/-- The empty store of the guard. -/
def empty : Store Nat := (emptyGuard : Guarded Nat).store

/-- A take of 4 bytes, which names cell 0, and a write of the bytes 5, 6, 7 and 8 into it. -/
def filled : Store Nat := apply (apply empty (.take 4 0)) (.put 0 0 [5, 6, 7, 8])

/-- The payload of cell 0 in `filled`. -/
def filledPayload : Payload Nat := spliced ⟨4, fun _ => 0⟩ 0 [5, 6, 7, 8]

/-- A take of 6 bytes after `filled`, which names cell 1, the new cell of a growth. -/
def grownStore : Store Nat := apply filled (.take 6 0)

theorem filled_payload : filled.payload 0 = some filledPayload := rfl

theorem grownStore_old : grownStore.payload 0 = some filledPayload := rfl

theorem grownStore_new : grownStore.payload 1 = some ⟨6, fun _ => 0⟩ := rfl

theorem threads_all : ∀ k, k < 2 → k ∈ [1, 0] := by decide

/-- The reads of cell 0 put its 4 bytes into the temporary cell. Byte 3 of the temporary cell was 0 and is 8. -/
theorem read_witness :
    spansRead filled 0 0 zeros 0 4 3 [1, 0] = cpy zeros filledPayload.elem 0 0 4 ∧
      zeros 3 = 0 ∧ spansRead filled 0 0 zeros 0 4 3 [1, 0] 3 = 8 := by
  have h := read_exact filled 0 0 zeros 0 4 3 2 filledPayload filled_payload (by decide) (by decide) (by decide)
    [1, 0] threads_all
  refine ⟨h, rfl, ?_⟩
  rw [h]
  decide

/-- The writes put 4 bytes of the host from address 1 into cell 0. Byte 3 of the cell was 8 and is 24. -/
theorem written_witness :
    (spansWritten filled 0 0 host 1 4 3 [1, 0]).payload 0 = some ⟨4, cpy filledPayload.elem host 0 1 4⟩ ∧
      filledPayload.elem 3 = 8 ∧ cpy filledPayload.elem host 0 1 4 3 = 24 :=
  ⟨written_exact filled 0 0 host 1 4 3 2 filledPayload filled_payload (by decide) (by decide) (by decide) [1, 0]
    threads_all, by decide, by decide⟩

/-- A crossing into cell 0: the carry of 4 bytes of the host from address 1 into the temporary cell reaches its done
    mark, and the grid of the writes gives cell 0 those bytes. -/
theorem crossed_into_witness :
    ∃ t, Carry.Reach ⟨host, zeros, 0, 1, 4⟩ t ∧ t.done = true ∧
      (spansWritten filled 0 0 t.dst 0 4 3 [1, 0]).payload 0 = some ⟨4, cpy filledPayload.elem host 0 1 4⟩ := by
  obtain ⟨t, r, hd⟩ := Carry.done_each ⟨host, zeros, 0, 1, 4⟩
  exact ⟨t, r, hd, crossed_into_read filled 0 0 zeros host 1 4 3 2 filledPayload filled_payload (by decide)
    (by decide) (by decide) [1, 0] threads_all r hd⟩

/-- A crossing out of cell 0: the grid of the reads, then the carry of the temporary cell to address 2 of a host of
    zeros, reaches its done mark. Byte 5 of the host was 0 and is 8. -/
theorem crossed_out_witness :
    ∃ t, Carry.Reach ⟨spansRead filled 0 0 zeros 0 4 3 [1, 0], zeros, 2, 0, 4⟩ t ∧ t.done = true ∧
      t.dst = cpy zeros filledPayload.elem 2 0 4 ∧ t.dst 5 = 8 := by
  obtain ⟨t, r, hd⟩ := Carry.done_each ⟨spansRead filled 0 0 zeros 0 4 3 [1, 0], zeros, 2, 0, 4⟩
  have h := crossed_out_read filled 0 0 zeros zeros 2 4 3 2 filledPayload filled_payload (by decide) (by decide)
    (by decide) [1, 0] threads_all r hd
  refine ⟨t, r, hd, h, ?_⟩
  rw [h]
  decide

/-- The growth of cell 0 into cell 1 of 6 bytes. The two grids give cell 1 the 4 kept bytes, and cell 0 keeps its
    payload. After the give of cell 0, cell 0 names no payload, and cell 1 keeps the kept bytes. Byte 3 of cell 1 was 0
    and is 8, and byte 5 stays 0. -/
theorem grown_witness :
    (release (spansWritten grownStore 1 0 (spansRead grownStore 0 0 zeros 0 4 3 [1, 0]) 0 4 3 [1, 0]) 0).payload 1 =
        some ⟨6, cpy (fun _ => 0) filledPayload.elem 0 0 4⟩ ∧
      (release (spansWritten grownStore 1 0 (spansRead grownStore 0 0 zeros 0 4 3 [1, 0]) 0 4 3 [1, 0]) 0).payload 0 =
        none ∧
      cpy (fun _ => 0) filledPayload.elem 0 0 4 3 = 8 ∧ cpy (fun _ => 0) filledPayload.elem 0 0 4 5 = 0 := by
  have h := grown_exact grownStore 0 1 zeros 4 3 2 filledPayload ⟨6, fun _ => 0⟩ grownStore_old grownStore_new
    (by decide) (by decide) (by decide) (by decide) (by decide) [1, 0] threads_all
  refine ⟨?_, ?_, by decide, by decide⟩
  · rw [release_keeps _ _ _ (by decide)]
    exact h.1
  · simp [release, LocusCarcerum.Vector.update]

end Crossing.Movable
