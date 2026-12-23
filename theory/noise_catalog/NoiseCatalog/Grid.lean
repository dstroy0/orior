/-
orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
-/
import NoiseCatalog.Crc
import NoiseCatalog.Head

/-!
# The tiles of a zarr image and its open chunks

A crystal codes a tile of an image, and a zarr store keeps the image in chunks of another shape. The writer fills each
chunk from the tiles that meet it, and a chunk stays open from its first tile to its last. This file models the grid,
the count that sizes the table of open chunks, and the table itself. It holds for any count of axes.

- `box_digits`: the odometer of `zarr_shard_tile_box` gives the place of a tile on each axis.
- `meets_count` and `whole_count`: the products of the C count the elements of a chunk in a tile, and in the array.
- `open_bound`: the count bounds the chunks that a grid keeps open at one time.
- `loop_min`: the loop of `zarr_shard_open_count` gives that count, or the chunks of the side where they are fewer.
- `count_fits`: no product of the loop passes the chunks of the side, and so none wraps.
- `image_ends`: over the tiles of an image no chunk finds the table full. Each chunk goes to its file whole, one time,
  and the table ends empty.
- `small_table`: a witness that a table one entry smaller refuses a good grid.
- `odometer_walks`: the loop of `zarr_shard_box_copied` walks each place of the box of a tile and a chunk, in order.
- `runs_inside`: each run of its copies stays inside the bytes of the chunk and of the tile.
- `chunk_filled`: after the tiles, each element of a chunk is the array's own, or the fill value past the array's end.
- `array_filled`: the same of an image in one run. The tiles give the whole array back.
- `fits_places` and `fits_filled`: the places of `fits_shard_tile` are those, and its tiles give the image back.
- `fits_crc`: the fold over the pieces of the tiles gives the CRC-32 of the file up to the image's end.
- `fits_pieces_once`: one row of one tile sets each entry that the fold reads.

The chunks of a side are distinct chunks of the grid, and a store may lack some. A chunk that streams to its coder has
no model yet. The C puts the last entry in the place of an entry that goes, and the order of the table is thus free
here.
-/

namespace NoiseCatalog.Grid

/-- One axis: the places of the array, and the places of a chunk and of a tile. The c axis has no entry. -/
structure Axis where
  size : Nat
  chunk : Nat
  tile : Nat

/-- What `zarr_shard_chunk_read` checks of an axis with a tile. -/
def Axis.Ok (a : Axis) : Prop := 0 < a.chunk ∧ 0 < a.tile ∧ a.tile ≤ a.size

/-- The chunks across an axis, as `zarr_shard_open_count` counts them. -/
def Axis.chunks (a : Axis) : Nat := a.size / a.chunk + (if a.size % a.chunk ≠ 0 then 1 else 0)

/-- The tiles across an axis. -/
def Axis.tiles (a : Axis) : Nat := (a.size + a.tile - 1) / a.tile

/-- The tiles of an image. -/
def total : List Axis → Nat
  | [] => 1
  | a :: as => a.tiles * total as

theorem lt_chunks (a : Axis) (h : a.Ok) (x : Nat) : x < a.chunks ↔ x * a.chunk < a.size := by
  obtain ⟨hc, _, _⟩ := h
  have hd := Nat.div_add_mod a.size a.chunk
  have hm := Nat.mod_lt a.size hc
  rw [Nat.mul_comm] at hd
  unfold Axis.chunks
  constructor
  · intro hx
    by_cases h0 : a.size % a.chunk = 0
    · simp only [h0, ne_eq, not_true_eq_false, ↓reduceIte, Nat.add_zero] at hx
      have := Nat.mul_lt_mul_of_pos_right hx hc
      omega
    · have h1 : x ≤ a.size / a.chunk := by
        simp only [ne_eq, h0, not_false_eq_true, ↓reduceIte] at hx
        omega
      have := Nat.mul_le_mul_right a.chunk h1
      omega
  · intro hx
    by_cases h1 : x < a.size / a.chunk
    · omega
    · have h2 := Nat.mul_le_mul_right a.chunk (Nat.le_of_not_lt h1)
      have h0 : a.size % a.chunk ≠ 0 := by omega
      have h3 : x ≤ a.size / a.chunk := by
        rw [Nat.le_div_iff_mul_le hc]
        omega
      simp only [ne_eq, h0, not_false_eq_true, ↓reduceIte]
      omega

theorem div_lt_tiles (a : Axis) (h : a.Ok) (q : Nat) (hq : q < a.size) : q / a.tile < a.tiles := by
  obtain ⟨_, ht, _⟩ := h
  have h1 : (q + a.tile) / a.tile ≤ (a.size + a.tile - 1) / a.tile := Nat.div_le_div_right (by omega)
  rw [Nat.add_div_right _ ht] at h1
  exact h1

theorem chunks_pos (a : Axis) (h : a.Ok) : 1 ≤ a.chunks := by
  have := (lt_chunks a h 0).mpr (by have := h.2; omega)
  omega

theorem quotient_pos (n d : Nat) (h : 0 < n) (h0 : n % d = 0) : 1 ≤ n / d := by
  have h1 := Nat.div_add_mod n d
  rcases Nat.eq_zero_or_pos (n / d) with h3 | h3
  · rw [h3] at h1
    omega
  · exact h3

theorem two_more (c : Prop) [Decidable c] (n : Nat) : 1 ≤ (if c then 1 else n + 2) := by
  split
  · exact Nat.le_refl 1
  · exact Nat.le_add_left 1 _

/-! ## Counts over lists -/

/-- Each value of a list before each row of another. -/
def pairs (l : List Nat) (m : List (List Nat)) : List (List Nat) := l.flatMap fun x => m.map (x :: ·)

theorem mem_pairs (l : List Nat) (m : List (List Nat)) (v : List Nat) :
    v ∈ pairs l m ↔ ∃ x ∈ l, ∃ xs ∈ m, v = x :: xs := by
  simp only [pairs, List.mem_flatMap, List.mem_map]
  constructor <;> (rintro ⟨x, hx, xs, hxs, rfl⟩; exact ⟨x, hx, xs, hxs, rfl⟩)

theorem countP_pairs (l : List Nat) (m : List (List Nat)) (p : Nat → Bool) (q : List Nat → Bool) (r : List Nat → Bool)
    (h : ∀ x ∈ l, ∀ xs ∈ m, r (x :: xs) = (p x && q xs)) :
    List.countP r (pairs l m) = List.countP p l * List.countP q m := by
  induction l with
  | nil => simp [pairs]
  | cons x l ih =>
    have hi := ih (fun y hy => h y (by simp [hy]))
    have h1 : List.countP r (m.map (x :: ·)) = if p x then List.countP q m else 0 := by
      rw [List.countP_map]
      cases hp : p x with
      | true =>
        simp only [↓reduceIte]
        apply List.countP_congr
        intro xs hxs
        simp [Function.comp, h x (by simp) xs hxs, hp]
      | false =>
        simp only [Bool.false_eq_true, ↓reduceIte, List.countP_eq_zero]
        intro xs hxs
        simp [Function.comp, h x (by simp) xs hxs, hp]
    unfold pairs at hi ⊢
    rw [List.flatMap_cons, List.countP_append, hi, h1, List.countP_cons]
    cases hp : p x <;> simp [Nat.add_mul, Nat.add_comm]

theorem countP_pairs_le (l : List Nat) (m : List (List Nat)) (p : Nat → Bool) (q : List Nat → Bool)
    (r : List Nat → Bool) (h : ∀ x ∈ l, ∀ xs ∈ m, r (x :: xs) = true → p x = true ∧ q xs = true) :
    List.countP r (pairs l m) ≤ List.countP p l * List.countP q m := by
  have h1 : List.countP r (pairs l m) ≤
      List.countP (fun v => p (v.headD 0) && q v.tail) (pairs l m) := by
    apply List.countP_mono_left
    intro v hv hr
    obtain ⟨x, hx, xs, hxs, rfl⟩ := (mem_pairs l m v).mp hv
    simp [h x hx xs hxs hr]
  rw [countP_pairs l m p q (fun v => p (v.headD 0) && q v.tail) (fun _ _ _ _ => rfl)] at h1
  exact h1

theorem pairs_length (l : List Nat) (m : List (List Nat)) : (pairs l m).length = l.length * m.length := by
  have := countP_pairs l m (fun _ => true) (fun _ => true) (fun _ => true) (fun _ _ _ _ => rfl)
  simpa using this

/-- The values of a range between two bounds. -/
theorem count_interval (n lo hi : Nat) :
    List.countP (fun q => decide (lo ≤ q) && decide (q < hi)) (List.range n) = min n hi - lo := by
  induction n with
  | zero => simp
  | succ n ih =>
    rw [List.range_succ, List.countP_append, ih, List.countP_singleton]
    by_cases h1 : lo ≤ n <;> by_cases h2 : n < hi <;> simp [h1, h2] <;> omega

theorem count_within (n lo hi : Nat) (p : Nat → Bool) (h : ∀ q, q < n → p q = true → lo ≤ q ∧ q < hi) :
    List.countP p (List.range n) ≤ hi - lo := by
  have h1 : List.countP p (List.range n) ≤
      List.countP (fun q => decide (lo ≤ q) && decide (q < hi)) (List.range n) := by
    apply List.countP_mono_left
    intro q hq hp
    simpa using h q (List.mem_range.mp hq) hp
  rw [count_interval] at h1
  omega

/-! ## Places, chunks and tiles -/

/-- Every chunk of the grid, as its place on each axis. -/
def allChunks : List Axis → List (List Nat)
  | [] => [[]]
  | a :: as => pairs (List.range a.chunks) (allChunks as)

/-- The places of the array on one axis that lie in the chunk `x`. -/
def along (a : Axis) (x : Nat) : List Nat := (List.range a.size).filter fun q => q / a.chunk == x

/-- The places of the array that lie in a chunk. -/
def places : List Axis → List Nat → List (List Nat)
  | a :: as, x :: xs => pairs (along a x) (places as xs)
  | _, _ => [[]]

/-- The number of the tile that holds a place, the last axis the fastest. -/
def num : List Axis → List Nat → Nat
  | a :: as, q :: qs => q / a.tile * total as + num as qs
  | _, _ => 0

theorem mem_along (a : Axis) (h : a.Ok) (x q : Nat) :
    q ∈ along a x ↔ q < a.size ∧ x * a.chunk ≤ q ∧ q < (x + 1) * a.chunk := by
  simp only [along, List.mem_filter, List.mem_range, beq_iff_eq, and_congr_right_iff]
  intro _
  have h1 := @Nat.le_div_iff_mul_le a.chunk x q h.1
  have h2 := @Nat.div_lt_iff_lt_mul a.chunk q (x + 1) h.1
  omega

theorem total_pos (as : List Axis) (h : ∀ a ∈ as, a.Ok) : 0 < total as := by
  induction as with
  | nil => simp [total]
  | cons a as ih =>
    have ha := h a (by simp)
    have h1 := div_lt_tiles a ha 0 (by have := ha.2; omega)
    exact Nat.mul_pos (Nat.lt_of_le_of_lt (Nat.zero_le _) h1) (ih (fun b hb => h b (by simp [hb])))

theorem num_lt (as : List Axis) (h : ∀ a ∈ as, a.Ok) (k p : List Nat) (hk : k ∈ allChunks as) (hp : p ∈ places as k) :
    num as p < total as := by
  induction as generalizing k p with
  | nil => simp [num, total]
  | cons a as ih =>
    obtain ⟨x, _, xs, hxs, rfl⟩ := (mem_pairs _ _ _).mp hk
    obtain ⟨q, hq, qs, hqs, rfl⟩ := (mem_pairs _ _ _).mp hp
    have ha := h a (by simp)
    have h1 := ih (fun b hb => h b (by simp [hb])) xs qs hxs hqs
    have h2 := div_lt_tiles a ha q ((mem_along a ha x q).mp hq).1
    have h3 := Nat.mul_le_mul_right (total as) (Nat.succ_le_of_lt h2)
    rw [Nat.succ_mul] at h3
    simp only [num, total]
    omega

/-- A number in two digits. -/
theorem digit_le (d r R T : Nat) (hr : r < R) :
    (d * R + r ≤ T → d ≤ T / R) ∧ (T ≤ d * R + r → T / R ≤ d) ∧
      (d = T / R → ((d * R + r ≤ T ↔ r ≤ T % R) ∧ (T ≤ d * R + r ↔ T % R ≤ r))) ∧
      (d * R + r = T ↔ d = T / R ∧ r = T % R) := by
  have hR : 0 < R := by omega
  have hT := Nat.div_add_mod T R
  rw [Nat.mul_comm] at hT
  have hm := Nat.mod_lt T hR
  have h1 : d * R + r ≤ T → d ≤ T / R := by
    intro h
    rw [Nat.le_div_iff_mul_le hR]
    omega
  have h2 : T ≤ d * R + r → T / R ≤ d := by
    intro h
    have : T / R < d + 1 := by
      rw [Nat.div_lt_iff_lt_mul hR, Nat.add_mul]
      omega
    omega
  have h3 : d = T / R → d * R = T / R * R := fun h => by rw [h]
  refine ⟨h1, h2, ?_, ?_⟩
  · intro h
    have := h3 h
    omega
  · constructor
    · intro h
      have hd : d = T / R := Nat.le_antisymm (h1 (by omega)) (h2 (by omega))
      have := h3 hd
      omega
    · rintro ⟨h, h'⟩
      have := h3 h
      omega

/-! ## The odometer of the tiles -/

/-- `zarr_shard_tile_box`: the tile on each axis, from the last axis to the first, and the rest of the number. -/
def odometer : List Axis → Nat → List Nat × Nat
  | [], T => ([], T)
  | a :: as, T => ((odometer as T).2 % a.tiles :: (odometer as T).1, (odometer as T).2 / a.tiles)

/-- The tile on each axis of the tile `T`. -/
def digits : List Axis → Nat → List Nat
  | [], _ => []
  | _ :: as, T => T / total as :: digits as (T % total as)

theorem odometer_digits (as : List Axis) (T : Nat) : odometer as T = (digits as (T % total as), T / total as) := by
  induction as with
  | nil => simp [odometer, digits, total]
  | cons a as ih =>
    simp only [odometer, digits, total, ih, Nat.mod_mul_left_div_self, Nat.mod_mul_left_mod]
    rw [Nat.div_div_eq_div_mul, Nat.mul_comm (total as)]

theorem box_digits (as : List Axis) (T : Nat) (h : T < total as) : (odometer as T).1 = digits as T := by
  rw [odometer_digits, Nat.mod_eq_of_lt h]

/-! ## The counts of the C -/

/-- The end of a chunk on an axis: the array's end where the chunk passes it. -/
def Axis.stop (a : Axis) (x : Nat) : Nat := min (x * a.chunk + a.chunk) a.size

/-- `zarr_shard_meets`: the elements of a chunk in the tile `T`. -/
def meets : List Axis → List Nat → Nat → Nat
  | a :: as, x :: xs, T =>
    (min (min (T / total as * a.tile + a.tile) a.size) (a.stop x) - max (T / total as * a.tile) (x * a.chunk)) *
      meets as xs (T % total as)
  | _, _, _ => 1

/-- The same function's elements of a chunk inside the array. -/
def whole : List Axis → List Nat → Nat
  | a :: as, x :: xs => (a.stop x - x * a.chunk) * whole as xs
  | _, _ => 1

theorem countP_along (a : Axis) (h : a.Ok) (x : Nat) (p : Nat → Bool) (lo hi : Nat)
    (hp : ∀ q, p q = (decide (lo ≤ q) && decide (q < hi))) :
    List.countP p (along a x) = min (min hi a.size) (a.stop x) - max lo (x * a.chunk) := by
  have h1 : List.countP p (along a x) = List.countP
      (fun q => decide (max lo (x * a.chunk) ≤ q) && decide (q < min hi (x * a.chunk + a.chunk))) (List.range a.size) := by
    unfold along
    rw [List.countP_filter]
    apply List.countP_congr
    intro q hq
    have hm := mem_along a h x q
    simp only [along, List.mem_filter, hq, true_and, beq_iff_eq, List.mem_range.mp hq, Nat.add_mul, Nat.one_mul] at hm
    simp only [hp, Bool.and_eq_true, decide_eq_true_eq, beq_iff_eq, hm]
    omega
  rw [h1, count_interval]
  unfold Axis.stop
  omega

/-- The product of the C counts the elements of the chunk that lie in the tile. -/
theorem meets_count (as : List Axis) (h : ∀ a ∈ as, a.Ok) (k : List Nat) (hk : k ∈ allChunks as) (T : Nat) :
    meets as k T = List.countP (fun p => num as p == T) (places as k) ∨ total as ≤ T := by
  induction as generalizing k T with
  | nil =>
    simp only [allChunks, List.mem_singleton] at hk
    subst hk
    by_cases h0 : T = 0
    · subst h0
      exact Or.inl (by simp [meets, places, num])
    · exact Or.inr (by simp only [total]; omega)
  | cons a as ih =>
    obtain ⟨x, _, xs, hxs, rfl⟩ := (mem_pairs _ _ _).mp hk
    have ha := h a (by simp)
    have has : ∀ b ∈ as, b.Ok := fun b hb => h b (by simp [hb])
    have hR := total_pos as has
    refine Or.inl ?_
    have hi : meets as xs (T % total as) = List.countP (fun p => num as p == T % total as) (places as xs) := by
      rcases ih has xs hxs (T % total as) with h1 | h1
      · exact h1
      · have := Nat.mod_lt T hR
        omega
    simp only [meets, places]
    rw [countP_pairs (along a x) (places as xs) (fun q => decide (T / total as * a.tile ≤ q) &&
      decide (q < T / total as * a.tile + a.tile)) (fun p => num as p == T % total as), hi,
      countP_along a ha x _ _ _ (fun _ => rfl)]
    intro q _ qs hqs
    have hd := (digit_le (q / a.tile) (num as qs) (total as) T (num_lt as has xs qs hxs hqs)).2.2.2
    have h1 := @Nat.le_div_iff_mul_le a.tile (T / total as) q ha.2.1
    have h2 := @Nat.div_lt_iff_lt_mul a.tile q (T / total as + 1) ha.2.1
    rw [Nat.add_mul, Nat.one_mul] at h2
    rw [Bool.eq_iff_iff]
    simp only [num, beq_iff_eq, Bool.and_eq_true, decide_eq_true_eq, hd]
    omega

/-- The other product counts all of its elements inside the array. -/
theorem whole_count (as : List Axis) (h : ∀ a ∈ as, a.Ok) (k : List Nat) (hk : k ∈ allChunks as) :
    whole as k = (places as k).length := by
  induction as generalizing k with
  | nil =>
    simp only [allChunks, List.mem_singleton] at hk
    subst hk
    rfl
  | cons a as ih =>
    obtain ⟨x, _, xs, hxs, rfl⟩ := (mem_pairs _ _ _).mp hk
    have ha := h a (by simp)
    have h1 := countP_along a ha x (fun q => decide (0 ≤ q) && decide (q < a.size)) 0 a.size (fun _ => rfl)
    have h2 : List.countP (fun q => decide (0 ≤ q) && decide (q < a.size)) (along a x) = (along a x).length := by
      rw [List.countP_eq_length]
      intro q hq
      simpa using ((mem_along a ha x q).mp hq).1
    rw [h2] at h1
    simp only [whole, places, pairs_length, ih (fun b hb => h b (by simp [hb])) xs hxs, h1]
    unfold Axis.stop
    congr 1
    omega

/-- Each chunk has a place in the array. -/
theorem places_some (as : List Axis) (h : ∀ a ∈ as, a.Ok) (k : List Nat) (hk : k ∈ allChunks as) :
    0 < (places as k).length := by
  induction as generalizing k with
  | nil =>
    simp only [allChunks, List.mem_singleton] at hk
    subst hk
    simp [places]
  | cons a as ih =>
    obtain ⟨x, hx, xs, hxs, rfl⟩ := (mem_pairs _ _ _).mp hk
    have ha := h a (by simp)
    have h1 := (lt_chunks a ha x).mp (List.mem_range.mp hx)
    have h2 : x * a.chunk ∈ along a x := by
      rw [mem_along a ha, Nat.add_mul]
      have := ha.1
      omega
    simp only [places, pairs_length]
    exact Nat.mul_pos (List.length_pos_of_mem h2) (ih (fun b hb => h b (by simp [hb])) xs hxs)

/-! ## The bound of the open chunks -/

/-- A chunk with a place in the tile `T` or before it, and a place in `T` or after it. -/
def isOpen (as : List Axis) (T : Nat) (k : List Nat) : Bool :=
  (places as k).any (fun p => decide (num as p ≤ T)) && (places as k).any (fun p => decide (T ≤ num as p))

/-- Whether a tile cuts a chunk on some axis. -/
def isCut : List Axis → Bool
  | [] => false
  | a :: as => if a.tile = a.size then isCut as else if a.tile % a.chunk = 0 then isCut as else true

/-- Every chunk across some axes. -/
def across : List Axis → Nat
  | [] => 1
  | a :: as => a.chunks * across as

/-- The most chunks that a tile and the tiles before it leave open. -/
def bound : List Axis → Nat
  | [] => 1
  | a :: as =>
    if a.tile = a.size then a.chunks * bound as
    else if a.tile % a.chunk = 0 then a.tile / a.chunk * bound as
    else (if a.chunk % a.tile = 0 then 1 else a.tile / a.chunk + 2) * across as

theorem allChunks_length (as : List Axis) : (allChunks as).length = across as := by
  induction as with
  | nil => rfl
  | cons a as ih => simp only [allChunks, pairs_length, List.length_range, ih, across]

theorem isOpen_iff (as : List Axis) (T : Nat) (k : List Nat) : isOpen as T k = true ↔
    (∃ p ∈ places as k, num as p ≤ T) ∧ (∃ p ∈ places as k, T ≤ num as p) := by
  simp [isOpen]

/-- On an axis whose tiles cut no chunk, a chunk's places lie in one tile. -/
theorem same_tile (a : Axis) (hc : a.tile = a.size ∨ a.tile % a.chunk = 0) (x q : Nat)
    (hq : q ∈ along a x) : q / a.tile = (if a.tile = a.size then 0 else x / (a.tile / a.chunk)) := by
  have hm := hq
  simp only [along, List.mem_filter, List.mem_range, beq_iff_eq] at hm
  split
  · rename_i ht
    rw [Nat.div_eq_zero_iff]
    omega
  · rename_i ht
    have h0 : a.tile % a.chunk = 0 := by
      rcases hc with h1 | h1
      · exact absurd h1 ht
      · exact h1
    have h1 : a.tile = a.chunk * (a.tile / a.chunk) := by
      have := Nat.div_add_mod a.tile a.chunk
      omega
    rw [← hm.2, Nat.div_div_eq_div_mul, ← h1]

theorem open_bound (as : List Axis) (h : ∀ a ∈ as, a.Ok) (T : Nat) :
    List.countP (isOpen as T) (allChunks as) ≤ bound as := by
  induction as generalizing T with
  | nil => exact List.countP_le_length
  | cons a as ih =>
    have ha := h a (by simp)
    have has : ∀ b ∈ as, b.Ok := fun b hb => h b (by simp [hb])
    have hi := ih has (T % total as)
    -- the two places of an open chunk, each as its first axis and the rest
    have parts : ∀ x ∈ List.range a.chunks, ∀ xs ∈ allChunks as, isOpen (a :: as) T (x :: xs) = true →
        ∃ q ∈ along a x, ∃ qs ∈ places as xs, ∃ q' ∈ along a x, ∃ qs' ∈ places as xs,
          (num as qs < total as ∧ q / a.tile * total as + num as qs ≤ T) ∧
            (num as qs' < total as ∧ T ≤ q' / a.tile * total as + num as qs') := by
      intro x _ xs hxs ho
      obtain ⟨⟨p, hp, h1⟩, ⟨p', hp', h2⟩⟩ := (isOpen_iff _ _ _).mp ho
      obtain ⟨q, hq, qs, hqs, rfl⟩ := (mem_pairs _ _ _).mp hp
      obtain ⟨q', hq', qs', hqs', rfl⟩ := (mem_pairs _ _ _).mp hp'
      exact ⟨q, hq, qs, hqs, q', hq', qs', hqs', ⟨num_lt as has xs qs hxs hqs, h1⟩,
        ⟨num_lt as has xs qs' hxs hqs', h2⟩⟩
    -- with one tile for each chunk of the axis, an open chunk has that tile, and the rest of it is open
    have one : (a.tile = a.size ∨ a.tile % a.chunk = 0) → ∀ (n : Nat),
        List.countP (fun x => (if a.tile = a.size then 0 else x / (a.tile / a.chunk)) == T / total as)
          (List.range a.chunks) ≤ n → List.countP (isOpen (a :: as) T) (allChunks (a :: as)) ≤ n * bound as := by
      intro hc n hn
      refine Nat.le_trans (countP_pairs_le _ _ _ (isOpen as (T % total as)) _ ?_) (Nat.mul_le_mul hn hi)
      intro x hx xs hxs ho
      obtain ⟨q, hq, qs, hqs, q', hq', qs', hqs', ⟨l1, l2⟩, ⟨r1, r2⟩⟩ := parts x hx xs hxs ho
      have e1 := same_tile a hc x q hq
      have e2 := same_tile a hc x q' hq'
      have d1 := digit_le (q / a.tile) (num as qs) (total as) T l1
      have d2 := digit_le (q' / a.tile) (num as qs') (total as) T r1
      have b1 := d1.1 l2
      have b2 := d2.2.1 r2
      have e : q / a.tile = T / total as := by omega
      have e' : q' / a.tile = T / total as := by omega
      refine ⟨by rw [beq_iff_eq]; omega, (isOpen_iff _ _ _).mpr ⟨⟨qs, hqs, ?_⟩, ⟨qs', hqs', ?_⟩⟩⟩
      · exact ((d1.2.2.1 e).1).mp l2
      · exact ((d2.2.2.1 e').2).mp r2
    unfold bound
    split
    · rename_i ht
      apply one (Or.inl ht)
      have := @List.countP_le_length Nat
        (fun x => (if a.tile = a.size then 0 else x / (a.tile / a.chunk)) == T / total as) (List.range a.chunks)
      rwa [List.length_range] at this
    · rename_i ht
      split
      · rename_i h0
        apply one (Or.inr h0)
        have hw : 0 < a.tile / a.chunk := quotient_pos _ _ ha.2.1 h0
        have hcw := count_within a.chunks (T / total as * (a.tile / a.chunk))
          (T / total as * (a.tile / a.chunk) + a.tile / a.chunk)
          (fun x => (if a.tile = a.size then 0 else x / (a.tile / a.chunk)) == T / total as) (by
            intro x _ hx
            simp only [ht, ↓reduceIte, beq_iff_eq] at hx
            have h1 := @Nat.le_div_iff_mul_le (a.tile / a.chunk) (T / total as) x hw
            have h2 := @Nat.div_lt_iff_lt_mul (a.tile / a.chunk) x (T / total as + 1) hw
            rw [Nat.add_mul, Nat.one_mul] at h2
            omega)
        rwa [Nat.add_sub_cancel_left] at hcw
      · rename_i h0
        -- an open chunk has a place before the row's end and a place past the row's start
        have near : ∀ x ∈ List.range a.chunks, ∀ xs ∈ allChunks as, isOpen (a :: as) T (x :: xs) = true →
            x * a.chunk < (T / total as + 1) * a.tile ∧ T / total as * a.tile < (x + 1) * a.chunk := by
          intro x hx xs hxs ho
          obtain ⟨q, hq, qs, hqs, q', hq', qs', hqs', ⟨l1, l2⟩, ⟨r1, r2⟩⟩ := parts x hx xs hxs ho
          have b1 := (digit_le (q / a.tile) (num as qs) (total as) T l1).1 l2
          have b2 := (digit_le (q' / a.tile) (num as qs') (total as) T r1).2.1 r2
          have m1 := (mem_along a ha x q).mp hq
          have m2 := (mem_along a ha x q').mp hq'
          have h1 := (@Nat.div_lt_iff_lt_mul a.tile q (T / total as + 1) ha.2.1).mp (by omega)
          have h2 := (@Nat.le_div_iff_mul_le a.tile (T / total as) q' ha.2.1).mp b2
          omega
        refine Nat.le_trans (countP_pairs_le _ _ (fun x => decide (x * a.chunk < (T / total as + 1) * a.tile) &&
          decide (T / total as * a.tile < (x + 1) * a.chunk)) (fun _ => true) _ ?_) ?_
        · intro x hx xs hxs ho
          simpa using near x hx xs hxs ho
        · rw [List.countP_true, allChunks_length]
          apply Nat.mul_le_mul_right
          generalize T / total as = i
          split
          · rename_i hd
            have hm : a.chunk = a.tile * (a.chunk / a.tile) := by
              have := Nat.div_add_mod a.chunk a.tile
              omega
            have hw : 0 < a.chunk / a.tile := quotient_pos _ _ ha.1 hd
            have hcw := count_within a.chunks (i / (a.chunk / a.tile)) (i / (a.chunk / a.tile) + 1)
              (fun x => decide (x * a.chunk < (i + 1) * a.tile) && decide (i * a.tile < (x + 1) * a.chunk)) (by
                intro x _ hx
                simp only [Bool.and_eq_true, decide_eq_true_eq] at hx
                obtain ⟨h1, h2⟩ := hx
                generalize a.chunk / a.tile = w at hm hw ⊢
                rw [hm, Nat.mul_comm a.tile w, ← Nat.mul_assoc] at h1 h2
                have h1 := Nat.lt_of_mul_lt_mul_right h1
                have h2 := Nat.lt_of_mul_lt_mul_right h2
                have h3 := (@Nat.le_div_iff_mul_le w x i hw).mpr (by omega)
                have h4 := (@Nat.div_lt_iff_lt_mul w i (x + 1) hw).mpr h2
                omega)
            omega
          · have hcw := count_within a.chunks (i * a.tile / a.chunk) (i * a.tile / a.chunk + (a.tile / a.chunk + 2))
              (fun x => decide (x * a.chunk < (i + 1) * a.tile) && decide (i * a.tile < (x + 1) * a.chunk)) (by
                intro x _ hx
                simp only [Bool.and_eq_true, decide_eq_true_eq] at hx
                obtain ⟨h1, h2⟩ := hx
                have h3 := (@Nat.div_lt_iff_lt_mul a.chunk (i * a.tile) (x + 1) ha.1).mpr h2
                refine ⟨by omega, ?_⟩
                have h4 : i * a.tile < (i * a.tile / a.chunk + 1) * a.chunk :=
                  (Nat.div_lt_iff_lt_mul ha.1).mp (Nat.lt_succ_self _)
                have h5 : a.tile < (a.tile / a.chunk + 1) * a.chunk :=
                  (Nat.div_lt_iff_lt_mul ha.1).mp (Nat.lt_succ_self _)
                apply Nat.lt_of_mul_lt_mul_right (a := a.chunk)
                rw [Nat.add_mul, Nat.one_mul] at h1 h4 h5
                rw [Nat.add_mul, Nat.add_mul]
                omega)
            rwa [Nat.add_sub_cancel_left] at hcw

/-- Where no tile cuts a chunk, all of a chunk lies in one tile. -/
theorem uncut_single (as : List Axis) (h : ∀ a ∈ as, a.Ok) (hc : isCut as = false) (k p p' : List Nat)
    (hk : k ∈ allChunks as) (hp : p ∈ places as k) (hp' : p' ∈ places as k) : num as p = num as p' := by
  induction as generalizing k p p' with
  | nil => simp [num]
  | cons a as ih =>
    obtain ⟨x, _, xs, hxs, rfl⟩ := (mem_pairs _ _ _).mp hk
    obtain ⟨q, hq, qs, hqs, rfl⟩ := (mem_pairs _ _ _).mp hp
    obtain ⟨q', hq', qs', hqs', rfl⟩ := (mem_pairs _ _ _).mp hp'
    have ha := h a (by simp)
    have hu : (a.tile = a.size ∨ a.tile % a.chunk = 0) ∧ isCut as = false := by
      unfold isCut at hc
      split at hc
      · rename_i h1
        exact ⟨Or.inl h1, hc⟩
      · split at hc
        · rename_i h1
          exact ⟨Or.inr h1, hc⟩
        · simp at hc
    simp only [num]
    rw [same_tile a hu.1 x q hq, same_tile a hu.1 x q' hq',
      ih (fun b hb => h b (by simp [hb])) hu.2 xs qs qs' hxs hqs hqs']

/-! ## The loop of `zarr_shard_open_count` -/

/-- One axis of the loop, over the count so far and whether an axis before it cut a chunk. -/
def step (leaves : Nat) (s : Nat × Bool) (a : Axis) : Nat × Bool :=
  let here := s.2 = false ∧ a.tile ≠ a.size
  let wide := if here then
      (if a.tile % a.chunk = 0 then a.tile / a.chunk else if a.chunk % a.tile = 0 then 1 else a.tile / a.chunk + 2)
    else a.chunks
  (if leaves / s.1 < wide then leaves else s.1 * wide, if here then decide (a.tile % a.chunk ≠ 0) else s.2)

/-- `zarr_shard_open_count`. -/
def openCount (leaves : Nat) (as : List Axis) : Nat :=
  let r := as.foldl (step leaves) (1, false)
  if r.2 then r.1 else 1

/-- What the axes left multiply the count by. -/
def factor (cut : Bool) (as : List Axis) : Nat := if cut then across as else bound as

theorem across_pos (as : List Axis) (h : ∀ a ∈ as, a.Ok) : 1 ≤ across as := by
  rw [← allChunks_length]
  induction as with
  | nil => simp [allChunks]
  | cons a as ih =>
    rw [allChunks, pairs_length, List.length_range]
    exact Nat.mul_pos (chunks_pos a (h a (by simp))) (ih (fun b hb => h b (by simp [hb])))

theorem bound_pos (as : List Axis) (h : ∀ a ∈ as, a.Ok) : 1 ≤ bound as := by
  induction as with
  | nil => simp [bound]
  | cons a as ih =>
    have ha := h a (by simp)
    have has : ∀ b ∈ as, b.Ok := fun b hb => h b (by simp [hb])
    unfold bound
    split
    · exact Nat.mul_pos (chunks_pos a ha) (ih has)
    · split
      · rename_i h0
        exact Nat.mul_pos (quotient_pos _ _ ha.2.1 h0) (ih has)
      · exact Nat.mul_pos (two_more _ _) (across_pos as has)

/-- The step multiplies the count by the axis's part of the factor, and stops at `leaves`. -/
theorem step_factor (leaves : Nat) (a : Axis) (ha : a.Ok) (as : List Axis) (o : Nat) (cut : Bool) :
    ∃ wide, 1 ≤ wide ∧ step leaves (o, cut) a =
        (if leaves / o < wide then leaves else o * wide, (step leaves (o, cut) a).2) ∧
      factor cut (a :: as) = wide * factor (step leaves (o, cut) a).2 as := by
  cases cut with
  | true =>
    refine ⟨a.chunks, chunks_pos a ha, ?_, ?_⟩ <;> simp [step, factor, across]
  | false =>
    by_cases h1 : a.tile = a.size
    · refine ⟨a.chunks, chunks_pos a ha, ?_, ?_⟩ <;> simp [step, factor, bound, h1]
    · by_cases h2 : a.tile % a.chunk = 0
      · refine ⟨a.tile / a.chunk, quotient_pos _ _ ha.2.1 h2, ?_, ?_⟩ <;> simp [step, factor, bound, h1, h2]
      · refine ⟨if a.chunk % a.tile = 0 then 1 else a.tile / a.chunk + 2, two_more _ _, ?_, ?_⟩ <;>
          simp [step, factor, bound, h1, h2]

/-- Each count of the loop is 1 to `leaves`, and no product passes it. -/
theorem count_fits (leaves o wide : Nat) (h1 : 1 ≤ o) (h2 : o ≤ leaves) (hw : 1 ≤ wide) :
    1 ≤ (if leaves / o < wide then leaves else o * wide) ∧ (if leaves / o < wide then leaves else o * wide) ≤ leaves ∧
      ((if leaves / o < wide then leaves else o * wide) = min leaves (o * wide)) := by
  have h3 := @Nat.div_lt_iff_lt_mul o leaves wide h1
  rw [Nat.mul_comm wide o] at h3
  have h4 := Nat.mul_le_mul h1 hw
  split <;> omega

theorem min_mul (leaves n f : Nat) (hf : 1 ≤ f) : min leaves (min leaves n * f) = min leaves (n * f) := by
  rcases Nat.le_total leaves n with h | h
  · rw [Nat.min_eq_left h]
    have h1 := Nat.mul_le_mul_left leaves hf
    have h2 := Nat.mul_le_mul h hf
    omega
  · rw [Nat.min_eq_right h]

theorem loop_min (leaves : Nat) (as : List Axis) (h : ∀ a ∈ as, a.Ok) (o : Nat) (cut : Bool) (h1 : 1 ≤ o)
    (h2 : o ≤ leaves) : (as.foldl (step leaves) (o, cut)).1 = min leaves (o * factor cut as) ∧
      (as.foldl (step leaves) (o, cut)).2 = (cut || isCut as) := by
  induction as generalizing o cut with
  | nil =>
    cases cut <;> simp [factor, across, bound, isCut] <;> omega
  | cons a as ih =>
    have ha := h a (by simp)
    have has : ∀ b ∈ as, b.Ok := fun b hb => h b (by simp [hb])
    obtain ⟨wide, hw, hs, hf⟩ := step_factor leaves a ha as o cut
    obtain ⟨c1, c2, c3⟩ := count_fits leaves o wide h1 h2 hw
    have hi := ih has _ (step leaves (o, cut) a).2 c1 c2
    rw [List.foldl_cons, hs]
    refine ⟨?_, ?_⟩
    · rw [hi.1, c3, hf, ← Nat.mul_assoc]
      apply min_mul
      unfold factor
      split
      · exact across_pos as has
      · exact bound_pos as has
    · rw [hi.2]
      cases cut with
      | true => simp [step]
      | false =>
        by_cases e1 : a.tile = a.size
        · simp [step, isCut, e1]
        · by_cases e2 : a.tile % a.chunk = 0 <;> simp [step, isCut, e1, e2]

theorem count_is (leaves : Nat) (hl : 1 ≤ leaves) (as : List Axis) (h : ∀ a ∈ as, a.Ok) :
    openCount leaves as = if isCut as then min leaves (bound as) else 1 := by
  obtain ⟨h1, h2⟩ := loop_min leaves as h 1 false (Nat.le_refl 1) hl
  simp only [openCount, h1, h2, Bool.false_or, factor, Nat.one_mul, Bool.false_eq_true, ↓reduceIte]

/-! ## The table of open chunks -/

/-- The elements of a chunk in the tiles before `T`. -/
def before (as : List Axis) (T : Nat) (k : List Nat) : Nat := List.countP (fun p => decide (num as p < T)) (places as k)

theorem before_next (as : List Axis) (T : Nat) (k : List Nat) :
    before as (T + 1) k = before as T k + List.countP (fun p => num as p == T) (places as k) := by
  unfold before
  induction places as k with
  | nil => rfl
  | cons p ps ih =>
    simp only [List.countP_cons, ih]
    by_cases h1 : num as p < T <;> by_cases h3 : num as p = T <;> by_cases h2 : num as p < T + 1 <;>
      simp [h1, h2, h3] <;> omega

theorem before_most (as : List Axis) (T : Nat) (k : List Nat) : before as T k ≤ (places as k).length :=
  List.countP_le_length

/-- The entries of the table, a chunk and the count of its elements so far, and the chunks that went to their files. -/
structure State where
  table : List (List Nat × Nat)
  given : List (List Nat)

/-- One chunk of `zarr_shard_tile`, for the tile `T` and a table of `room` entries. None where the table is full. -/
def visit (room : Nat) (as : List Axis) (T : Nat) (s : State) (k : List Nat) : Option State :=
  if meets as k T = 0 then some s
  else
    let found := s.table.find? fun e => e.1 == k
    if found.isNone ∧ ¬ s.table.length < room then none
    else
      let held := (found.map (·.2)).getD 0 + meets as k T
      let rest := s.table.filter fun e => e.1 != k
      if held = whole as k then some ⟨rest, s.given ++ [k]⟩ else some ⟨(k, held) :: rest, s.given⟩

/-- The tiles of an image from `T` on, over the chunks `ms` of the side. -/
def tiles (room : Nat) (as : List Axis) (ms : List (List Nat)) : Nat → Nat → State → Option State
  | 0, _, s => some s
  | n + 1, T, s => (ms.foldlM (visit room as T) s).bind (tiles room as ms n (T + 1))

/-- The table holds each chunk of `ms` with some elements and not all, by the counts `f`, and no other. The chunks with
all of theirs are the ones that went. -/
structure Inv (as : List Axis) (ms : List (List Nat)) (f : List Nat → Nat) (s : State) : Prop where
  distinct : (s.table.map (·.1)).Nodup
  entry : ∀ k h, (k, h) ∈ s.table ↔ k ∈ ms ∧ h = f k ∧ 0 < h ∧ h < (places as k).length
  once : s.given.Nodup
  went : ∀ k, k ∈ s.given ↔ k ∈ ms ∧ f k = (places as k).length

theorem inv_same (as : List Axis) (ms : List (List Nat)) (f g : List Nat → Nat) (s : State)
    (h : ∀ k ∈ ms, f k = g k) (hi : Inv as ms f s) : Inv as ms g s := by
  refine ⟨hi.distinct, fun k n => ?_, hi.once, fun k => ?_⟩
  · rw [hi.entry]
    constructor <;> (rintro ⟨h1, h2⟩; refine ⟨h1, ?_⟩; have := h k h1; omega)
  · rw [hi.went]
    constructor <;> (rintro ⟨h1, h2⟩; refine ⟨h1, ?_⟩; have := h k h1; omega)

/-- The entry of a chunk, as the search of `zarr_shard_opened` finds it. -/
theorem found_entry (as : List Axis) (ms : List (List Nat)) (f : List Nat → Nat) (s : State) (hi : Inv as ms f s)
    (k : List Nat) (hk : k ∈ ms) (hf : f k < (places as k).length) :
    (((s.table.find? fun e => e.1 == k).map (·.2)).getD 0 = f k) ∧
      ((s.table.find? fun e => e.1 == k).isNone = true → k ∉ s.table.map (·.1)) := by
  cases hs : s.table.find? fun e => e.1 == k with
  | none =>
    rw [List.find?_eq_none] at hs
    have hn : k ∉ s.table.map (·.1) := by
      intro hm
      obtain ⟨e, he, rfl⟩ := List.mem_map.mp hm
      exact hs e he (by simp)
    refine ⟨?_, fun _ => hn⟩
    simp only [Option.map_none, Option.getD_none]
    by_cases h0 : f k = 0
    · omega
    · exact absurd (List.mem_map_of_mem ((hi.entry k (f k)).mpr ⟨hk, rfl, by omega, hf⟩)) hn
  | some e =>
    have h1 := List.mem_of_find?_eq_some hs
    have h2 := List.find?_some hs
    simp only [beq_iff_eq] at h2
    subst h2
    have := (hi.entry e.1 e.2).mp h1
    simp only [Option.map_some, Option.getD_some, Option.isNone_some, Bool.false_eq_true, false_implies, and_true]
    exact this.2.1

/-- The table has room for each chunk that opens. -/
theorem table_room (as : List Axis) (h : ∀ a ∈ as, a.Ok) (ms : List (List Nat)) (hs : ∀ k ∈ ms, k ∈ allChunks as)
    (T : Nat) (f : List Nat → Nat) (hf : ∀ j ∈ ms, f j = before as T j ∨ f j = before as (T + 1) j) (s : State)
    (hi : Inv as ms f s) (k : List Nat) (hk : k ∈ ms) (hn : k ∉ s.table.map (·.1))
    (hm : ∃ p ∈ places as k, num as p = T) : s.table.length < openCount ms.length as := by
  have hl : 1 ≤ ms.length := List.length_pos_of_mem hk
  -- a chunk in the table has a place on each side of the tile
  have two : ∀ e ∈ s.table, e.1 ∈ ms ∧ (∃ p ∈ places as e.1, num as p ≤ T) ∧ (∃ p ∈ places as e.1, T ≤ num as p) ∧
      (∃ p ∈ places as e.1, ∃ p' ∈ places as e.1, num as p ≠ num as p') := by
    intro e he
    obtain ⟨h1, h2, h3, h4⟩ := (hi.entry e.1 e.2).mp he
    have split : ∀ U, 0 < before as U e.1 → before as U e.1 < (places as e.1).length →
        (∃ p ∈ places as e.1, num as p < U) ∧ (∃ p ∈ places as e.1, U ≤ num as p) := by
      intro U h5 h6
      constructor
      · obtain ⟨p, hp, h7⟩ := List.countP_pos_iff.mp h5
        exact ⟨p, hp, by simpa using h7⟩
      · refine Classical.byContradiction fun hx => ?_
        have : before as U e.1 = (places as e.1).length := by
          unfold before
          rw [List.countP_eq_length]
          intro p hp
          have : ¬ U ≤ num as p := fun h7 => hx ⟨p, hp, h7⟩
          simp only [decide_eq_true_eq]
          omega
        omega
    rcases hf e.1 h1 with h5 | h5
    · obtain ⟨⟨p, hp, h7⟩, ⟨p', hp', h8⟩⟩ := split T (by omega) (by omega)
      exact ⟨h1, ⟨p, hp, by omega⟩, ⟨p', hp', h8⟩, ⟨p, hp, p', hp', by omega⟩⟩
    · obtain ⟨⟨p, hp, h7⟩, ⟨p', hp', h8⟩⟩ := split (T + 1) (by omega) (by omega)
      exact ⟨h1, ⟨p, hp, by omega⟩, ⟨p', hp', by omega⟩, ⟨p, hp, p', hp', by omega⟩⟩
  rw [count_is ms.length hl as h]
  split
  · have keys : (k :: s.table.map (·.1)).Nodup := List.nodup_cons.mpr ⟨hn, hi.distinct⟩
    have l1 : (k :: s.table.map (·.1)).length ≤ ms.length := by
      apply List.Nodup.length_le_of_subset keys
      intro j hj
      rcases List.mem_cons.mp hj with rfl | hj
      · exact hk
      · obtain ⟨e, he, rfl⟩ := List.mem_map.mp hj
        exact (two e he).1
    have l2 : (k :: s.table.map (·.1)).length ≤ ((allChunks as).filter (isOpen as T)).length := by
      apply List.Nodup.length_le_of_subset keys
      intro j hj
      rw [List.mem_filter, isOpen_iff]
      rcases List.mem_cons.mp hj with rfl | hj
      · obtain ⟨p, hp, h1⟩ := hm
        exact ⟨hs j hk, ⟨p, hp, by omega⟩, ⟨p, hp, by omega⟩⟩
      · obtain ⟨e, he, rfl⟩ := List.mem_map.mp hj
        have := two e he
        exact ⟨hs _ this.1, this.2.1, this.2.2.1⟩
    rw [← List.countP_eq_length_filter] at l2
    have l3 := open_bound as h T
    simp only [List.length_cons, List.length_map] at l1 l2
    omega
  · rename_i hc
    cases ht : s.table with
    | nil => simp
    | cons e t =>
      obtain ⟨h1, _, _, ⟨p, hp, p', hp', h2⟩⟩ := two e (by simp [ht])
      exact absurd (uncut_single as h (by simpa using hc) e.1 p p' (hs _ h1) hp hp') h2

/-- One chunk's step: the table has room, and the counts move on by the tile's elements. -/
theorem visit_ok (as : List Axis) (h : ∀ a ∈ as, a.Ok) (ms : List (List Nat)) (hs : ∀ k ∈ ms, k ∈ allChunks as)
    (T : Nat) (hT : T < total as) (f : List Nat → Nat)
    (hf : ∀ j ∈ ms, f j = before as T j ∨ f j = before as (T + 1) j) (s : State) (hi : Inv as ms f s) (k : List Nat)
    (hk : k ∈ ms) (hb : f k = before as T k) : ∃ s', visit (openCount ms.length as) as T s k = some s' ∧
      Inv as ms (fun j => if j = k then before as (T + 1) k else f j) s' := by
  have hm : meets as k T = List.countP (fun p => num as p == T) (places as k) := by
    rcases meets_count as h k (hs k hk) T with h1 | h1
    · exact h1
    · omega
  have hn := before_next as T k
  have hl := before_most as (T + 1) k
  rw [← hm] at hn
  unfold visit
  by_cases h0 : meets as k T = 0
  · refine ⟨s, by simp [h0], inv_same as ms f _ s (fun j _ => ?_) hi⟩
    split
    · rename_i hj
      subst hj
      omega
    · rfl
  · have hx : ∃ p ∈ places as k, num as p = T := by
      rw [hm] at h0
      obtain ⟨p, hp, h1⟩ := List.countP_pos_iff.mp (Nat.pos_of_ne_zero h0)
      exact ⟨p, hp, by simpa using h1⟩
    obtain ⟨e1, e2⟩ := found_entry as ms f s hi k hk (by omega)
    have hr : ¬ ((s.table.find? fun e => e.1 == k).isNone = true ∧ ¬ s.table.length < openCount ms.length as) := by
      rintro ⟨h1, h2⟩
      exact h2 (table_room as h ms hs T f hf s hi k hk (e2 h1) hx)
    have hrest : ∀ j n, (j, n) ∈ s.table.filter (fun e => e.1 != k) ↔ j ≠ k ∧ (j, n) ∈ s.table := by
      intro j n
      simp only [List.mem_filter, bne_iff_ne, ne_eq]
      exact ⟨fun h => ⟨h.2, h.1⟩, fun h => ⟨h.2, h.1⟩⟩
    have hd : ((s.table.filter fun e => e.1 != k).map (·.1)).Nodup :=
      List.Nodup.sublist (List.Sublist.map _ List.filter_sublist) hi.distinct
    have hg : k ∉ s.given := by
      rw [hi.went]
      omega
    simp only [h0, ↓reduceIte, hr, e1, hb, ← hn, whole_count as h k (hs k hk)]
    by_cases hw : before as (T + 1) k = (places as k).length
    · refine ⟨_, by rw [ite_eq_left hw], ⟨hd, fun j n => ?_, ?_, fun j => ?_⟩⟩
      · rw [hrest, hi.entry]
        by_cases hj : j = k
        · subst hj
          simp only [ne_eq, not_true_eq_false, false_and, ↓reduceIte, false_iff]
          omega
        · simp [hj]
      · rw [List.nodup_append]
        refine ⟨hi.once, by simp, ?_⟩
        intro a ha b hb' hab
        simp only [List.mem_singleton] at hb'
        subst hb'
        subst hab
        exact hg ha
      · rw [List.mem_append, List.mem_singleton, hi.went]
        by_cases hj : j = k
        · subst hj
          simp [hk, hw]
        · simp [hj]
    · refine ⟨⟨(k, before as (T + 1) k) :: s.table.filter fun e => e.1 != k, s.given⟩, by rw [ite_eq_right hw],
        ⟨?_, fun j n => ?_, hi.once, fun j => ?_⟩⟩
      · rw [List.map_cons, List.nodup_cons]
        refine ⟨?_, hd⟩
        intro hin
        obtain ⟨e, he, h1⟩ := List.mem_map.mp hin
        exact ((hrest e.1 e.2).mp he).1 h1
      · rw [List.mem_cons, hrest, hi.entry, Prod.mk.injEq]
        by_cases hj : j = k
        · subst hj
          simp only [true_and, ne_eq, not_true_eq_false, false_and, or_false, ↓reduceIte, hk]
          omega
        · simp [hj]
      · rw [hi.went]
        by_cases hj : j = k
        · subst hj
          simp only [hk, true_and, ↓reduceIte]
          omega
        · simp [hj]

/-- One tile: every chunk of the side in turn. -/
theorem tile_ok (as : List Axis) (h : ∀ a ∈ as, a.Ok) (ms : List (List Nat)) (hs : ∀ k ∈ ms, k ∈ allChunks as)
    (T : Nat) (hT : T < total as) (todo : List (List Nat)) (hd : todo.Nodup) (hsub : ∀ k ∈ todo, k ∈ ms)
    (f : List Nat → Nat) (h1 : ∀ j ∈ todo, f j = before as T j)
    (h2 : ∀ j ∈ ms, j ∉ todo → f j = before as (T + 1) j) (s : State) (hi : Inv as ms f s) :
    ∃ s', todo.foldlM (visit (openCount ms.length as) as T) s = some s' ∧ Inv as ms (before as (T + 1)) s' := by
  induction todo generalizing f s with
  | nil => exact ⟨s, rfl, inv_same as ms f _ s (fun k hk => h2 k hk (by simp)) hi⟩
  | cons k todo ih =>
    rw [List.nodup_cons] at hd
    have hf : ∀ j ∈ ms, f j = before as T j ∨ f j = before as (T + 1) j := by
      intro j hj
      by_cases hx : j ∈ k :: todo
      · exact Or.inl (h1 j hx)
      · exact Or.inr (h2 j hj hx)
    obtain ⟨s1, e1, i1⟩ := visit_ok as h ms hs T hT f hf s hi k (hsub k (by simp)) (h1 k (by simp))
    obtain ⟨s2, e2, i2⟩ := ih hd.2 (fun j hj => hsub j (by simp [hj])) _ (fun j hj => by
        have hx : j ≠ k := fun e => hd.1 (e ▸ hj)
        simp only [hx, ↓reduceIte]
        exact h1 j (by simp [hj])) (fun j hj hx => by
        by_cases hy : j = k
        · subst hy
          simp
        · simp only [hy, ↓reduceIte]
          exact h2 j hj (by simp [hy, hx])) s1 i1
    exact ⟨s2, by rw [List.foldlM_cons, e1]; exact e2, i2⟩

theorem tiles_ok (as : List Axis) (h : ∀ a ∈ as, a.Ok) (ms : List (List Nat)) (hd : ms.Nodup)
    (hs : ∀ k ∈ ms, k ∈ allChunks as) (n T : Nat) (hT : T + n ≤ total as) (s : State)
    (hi : Inv as ms (before as T) s) :
    ∃ s', tiles (openCount ms.length as) as ms n T s = some s' ∧ Inv as ms (before as (T + n)) s' := by
  induction n generalizing T s with
  | zero => exact ⟨s, rfl, hi⟩
  | succ n ih =>
    obtain ⟨s1, e1, i1⟩ := tile_ok as h ms hs T (by omega) ms hd (fun _ hk => hk) _ (fun _ _ => rfl)
      (fun _ hj hx => absurd hj hx) s hi
    obtain ⟨s2, e2, i2⟩ := ih (T + 1) (by omega) s1 i1
    refine ⟨s2, ?_, ?_⟩
    · rw [tiles, e1]
      exact e2
    · rw [show T + (n + 1) = T + 1 + n by omega]
      exact i2

/-- Over the tiles of an image, no chunk finds the table full. The table ends empty, and each chunk of the side went to
its file whole, one time. -/
theorem image_ends (as : List Axis) (h : ∀ a ∈ as, a.Ok) (ms : List (List Nat)) (hd : ms.Nodup)
    (hs : ∀ k ∈ ms, k ∈ allChunks as) : ∃ given, tiles (openCount ms.length as) as ms (total as) 0 ⟨[], []⟩ =
      some ⟨[], given⟩ ∧ given.Nodup ∧ ∀ k, k ∈ given ↔ k ∈ ms := by
  have hz : ∀ k, before as 0 k = 0 := fun k => by simp [before]
  have hi : Inv as ms (before as 0) ⟨[], []⟩ := by
    refine ⟨by simp, fun k n => ?_, by simp, fun k => ?_⟩
    · simp only [List.not_mem_nil, hz, false_iff]
      omega
    · simp only [List.not_mem_nil, hz, false_iff, not_and]
      intro hk
      have := places_some as h k (hs k hk)
      omega
  obtain ⟨s, e, i⟩ := tiles_ok as h ms hd hs (total as) 0 (by omega) ⟨[], []⟩ hi
  rw [Nat.zero_add] at i
  have hw : ∀ k ∈ ms, before as (total as) k = (places as k).length := by
    intro k hk
    unfold before
    rw [List.countP_eq_length]
    intro p hp
    simpa using num_lt as h k p (hs k hk) hp
  obtain ⟨table, given⟩ := s
  have ht : table = [] := by
    cases table with
    | nil => rfl
    | cons x t =>
      have h1 := (i.entry x.1 x.2).mp (by simp)
      have h2 := hw x.1 h1.1
      omega
  subst ht
  refine ⟨given, e, i.once, fun k => ?_⟩
  rw [i.went]
  exact ⟨fun h1 => h1.1, fun h1 => ⟨h1, hw k h1⟩⟩

/-! ## The place of an element in a chunk and in a tile -/

/-- The elements of a chunk, those past the array's end too. -/
def chunkElements : List Axis → Nat
  | [] => 1
  | a :: as => a.chunk * chunkElements as

/-- The elements of the tile `T`. -/
def tileElements : List Axis → Nat → Nat
  | [], _ => 1
  | a :: as, T => (min (T / total as * a.tile + a.tile) a.size - T / total as * a.tile) * tileElements as (T % total as)

/-- The sum over `chunk_stride` in `zarr_shard_box_copied`: the place of an element in the chunk's bytes. -/
def toChunk : List Axis → List Nat → List Nat → Nat
  | a :: as, x :: xs, q :: qs => (q - x * a.chunk) * chunkElements as + toChunk as xs qs
  | _, _, _ => 0

/-- The sum over `tile_stride`: the place of an element in the tile's bytes. -/
def fromTile : List Axis → Nat → List Nat → Nat
  | a :: as, T, q :: qs => (q - T / total as * a.tile) * tileElements as (T % total as) + fromTile as (T % total as) qs
  | _, _, _ => 0

/-- The place in the array of the element `n` of a chunk. -/
def chunkPlace : List Axis → List Nat → Nat → List Nat
  | a :: as, x :: xs, n => (x * a.chunk + n / chunkElements as) :: chunkPlace as xs (n % chunkElements as)
  | _, _, _ => []

/-- The place in the array of the element `n` of the tile `T`. -/
def tilePlace : List Axis → Nat → Nat → List Nat
  | a :: as, T, n => (T / total as * a.tile + n / tileElements as (T % total as)) ::
      tilePlace as (T % total as) (n % tileElements as (T % total as))
  | [], _, _ => []

theorem two_digits (d r R : Nat) (hr : r < R) : (d * R + r) / R = d ∧ (d * R + r) % R = r := by
  have h := ((digit_le d r R (d * R + r) hr).2.2.2).mp rfl
  exact ⟨h.1.symm, h.2.symm⟩

theorem digits_lt (d r e R : Nat) (hd : d < e) (hr : r < R) : d * R + r < e * R := by
  have := Nat.mul_le_mul_right R (Nat.succ_le_of_lt hd)
  rw [Nat.succ_mul] at this
  omega

/-- An element of a chunk lies inside the chunk's bytes, and its place there gives the place in the array back. Two
elements thus never share a place. -/
theorem toChunk_back (as : List Axis) (h : ∀ a ∈ as, a.Ok) (k p : List Nat) (hk : k ∈ allChunks as)
    (hp : p ∈ places as k) : toChunk as k p < chunkElements as ∧ chunkPlace as k (toChunk as k p) = p := by
  induction as generalizing k p with
  | nil =>
    simp only [allChunks, List.mem_singleton] at hk
    subst hk
    simp only [places, List.mem_singleton] at hp
    subst hp
    simp [toChunk, chunkElements, chunkPlace]
  | cons a as ih =>
    obtain ⟨x, _, xs, hxs, rfl⟩ := (mem_pairs _ _ _).mp hk
    obtain ⟨q, hq, qs, hqs, rfl⟩ := (mem_pairs _ _ _).mp hp
    have m := (mem_along a (h a (by simp)) x q).mp hq
    rw [Nat.add_mul, Nat.one_mul] at m
    obtain ⟨h1, h2⟩ := ih (fun b hb => h b (by simp [hb])) xs qs hxs hqs
    obtain ⟨e1, e2⟩ := two_digits (q - x * a.chunk) _ _ h1
    simp only [toChunk, chunkPlace, chunkElements, e1, e2, h2]
    refine ⟨digits_lt _ _ _ _ (by omega) h1, ?_⟩
    congr 1
    omega

/-- Each element of a chunk has its own place in the array, or past the array's end. -/
theorem chunkPlace_back (as : List Axis) (k : List Nat) (hk : k ∈ allChunks as) (n : Nat)
    (hn : n < chunkElements as) : toChunk as k (chunkPlace as k n) = n := by
  induction as generalizing k n with
  | nil =>
    simp only [chunkElements] at hn
    simp only [toChunk]
    omega
  | cons a as ih =>
    obtain ⟨x, _, xs, hxs, rfl⟩ := (mem_pairs _ _ _).mp hk
    simp only [chunkElements] at hn
    have hE : 0 < chunkElements as := by
      rcases Nat.eq_zero_or_pos (chunkElements as) with h0 | h0
      · rw [h0] at hn
        omega
      · exact h0
    have hd := Nat.div_add_mod n (chunkElements as)
    rw [Nat.mul_comm] at hd
    simp only [toChunk, chunkPlace, ih xs hxs _ (Nat.mod_lt n hE), Nat.add_sub_cancel_left]
    exact hd

/-- An element of a tile lies inside the tile's bytes, and its place there gives the place in the array back. -/
theorem fromTile_back (as : List Axis) (h : ∀ a ∈ as, a.Ok) (k p : List Nat) (hk : k ∈ allChunks as)
    (hp : p ∈ places as k) (T : Nat) (hT : num as p = T) :
    fromTile as T p < tileElements as T ∧ tilePlace as T (fromTile as T p) = p := by
  induction as generalizing k p T with
  | nil =>
    simp only [allChunks, List.mem_singleton] at hk
    subst hk
    simp only [places, List.mem_singleton] at hp
    subst hp
    simp [fromTile, tileElements, tilePlace]
  | cons a as ih =>
    obtain ⟨x, _, xs, hxs, rfl⟩ := (mem_pairs _ _ _).mp hk
    obtain ⟨q, hq, qs, hqs, rfl⟩ := (mem_pairs _ _ _).mp hp
    have ha := h a (by simp)
    have has : ∀ b ∈ as, b.Ok := fun b hb => h b (by simp [hb])
    have m := (mem_along a ha x q).mp hq
    obtain ⟨d1, d2⟩ := ((digit_le (q / a.tile) (num as qs) (total as) T (num_lt as has xs qs hxs hqs)).2.2.2).mp hT
    have g1 := (@Nat.le_div_iff_mul_le a.tile (T / total as) q ha.2.1).mp (by omega)
    have g2 := (@Nat.div_lt_iff_lt_mul a.tile q (T / total as + 1) ha.2.1).mp (by omega)
    rw [Nat.add_mul, Nat.one_mul] at g2
    obtain ⟨h1, h2⟩ := ih has xs qs hxs hqs (T % total as) d2
    obtain ⟨e1, e2⟩ := two_digits (q - T / total as * a.tile) _ _ h1
    simp only [fromTile, tilePlace, tileElements, e1, e2, h2]
    refine ⟨digits_lt _ _ _ _ (by omega) h1, ?_⟩
    congr 1
    omega

/-! ## The box of a tile and a chunk, and its odometer -/

/-- `zarr_shard_meets`: the box where the tile `T` meets a chunk, its first place and its end on each axis. -/
def box : List Axis → List Nat → Nat → List (Nat × Nat)
  | a :: as, x :: xs, T =>
    (max (T / total as * a.tile) (x * a.chunk), min (min (T / total as * a.tile + a.tile) a.size) (a.stop x)) ::
      box as xs (T % total as)
  | _, _, _ => []

/-- The places of a box, the last axis the fastest. -/
def inBox : List (Nat × Nat) → List (List Nat)
  | [] => [[]]
  | b :: bs => pairs (List.range' b.1 (b.2 - b.1)) (inBox bs)

/-- The box holds the chunk's places in the tile, and no other. -/
theorem mem_box (as : List Axis) (h : ∀ a ∈ as, a.Ok) (k : List Nat) (hk : k ∈ allChunks as) (T : Nat)
    (hT : T < total as) (p : List Nat) : p ∈ inBox (box as k T) ↔ p ∈ places as k ∧ num as p = T := by
  induction as generalizing k T p with
  | nil =>
    simp only [allChunks, List.mem_singleton] at hk
    subst hk
    simp only [total] at hT
    have h0 : T = 0 := by omega
    subst h0
    simp [box, inBox, places, num]
  | cons a as ih =>
    obtain ⟨x, _, xs, hxs, rfl⟩ := (mem_pairs _ _ _).mp hk
    have ha := h a (by simp)
    have has : ∀ b ∈ as, b.Ok := fun b hb => h b (by simp [hb])
    have hi := ih has xs hxs (T % total as) (Nat.mod_lt T (total_pos as has))
    have hq : ∀ q, q ∈ List.range' (max (T / total as * a.tile) (x * a.chunk))
        (min (min (T / total as * a.tile + a.tile) a.size) (a.stop x) - max (T / total as * a.tile) (x * a.chunk)) ↔
          q ∈ along a x ∧ q / a.tile = T / total as := by
      intro q
      have g1 := @Nat.le_div_iff_mul_le a.tile (T / total as) q ha.2.1
      have g2 := @Nat.div_lt_iff_lt_mul a.tile q (T / total as + 1) ha.2.1
      rw [Nat.add_mul, Nat.one_mul] at g2
      rw [mem_along a ha, List.mem_range'_1, Nat.add_mul, Nat.one_mul]
      unfold Axis.stop
      omega
    simp only [box, inBox, places, mem_pairs]
    constructor
    · rintro ⟨q, h1, qs, h2, rfl⟩
      obtain ⟨h3, h4⟩ := (hq q).mp h1
      obtain ⟨h5, h6⟩ := (hi qs).mp h2
      exact ⟨⟨q, h3, qs, h5, rfl⟩,
        ((digit_le (q / a.tile) (num as qs) (total as) T (num_lt as has xs qs hxs h5)).2.2.2).mpr ⟨h4, h6⟩⟩
    · rintro ⟨⟨q, h3, qs, h5, rfl⟩, h6⟩
      obtain ⟨h7, h8⟩ := ((digit_le (q / a.tile) (num as qs) (total as) T (num_lt as has xs qs hxs h5)).2.2.2).mp h6
      exact ⟨q, (hq q).mpr ⟨h3, h7⟩, qs, (hi qs).mpr ⟨h5, h8⟩, rfl⟩

/-- The step of the odometer: the last axis that can count on does, and each axis after it starts again. -/
def next : List (Nat × Nat) → List Nat → Option (List Nat)
  | b :: bs, p :: ps =>
    match next bs ps with
    | some ps' => some (p :: ps')
    | none => if p + 1 < b.2 then some ((p + 1) :: bs.map (·.1)) else none
  | _, _ => none

/-- A list that the loop walks: each place steps to the one after it, and the last one ends the loop. -/
def Walk (bs : List (Nat × Nat)) : List (List Nat) → Prop
  | [] => False
  | [p] => next bs p = none
  | p :: q :: r => next bs p = some q ∧ Walk bs (q :: r)

theorem walk_row (b : Nat × Nat) (bs : List (Nat × Nat)) (x : Nat) (l : List (List Nat)) (hl : Walk bs l)
    (rest : List (List Nat)) (hr : if x + 1 < b.2 then Walk (b :: bs) rest ∧ rest.head? = some ((x + 1) :: bs.map (·.1))
      else rest = []) : Walk (b :: bs) (l.map (x :: ·) ++ rest) := by
  induction l with
  | nil => exact absurd hl (by simp [Walk])
  | cons p l ih =>
    cases l with
    | nil =>
      simp only [Walk] at hl
      split at hr
      · rename_i hx
        cases rest with
        | nil => simp at hr
        | cons q r =>
          simp only [List.head?_cons, Option.some.injEq] at hr
          simp only [List.map_cons, List.map_nil, List.cons_append, List.nil_append, Walk, next, hl, hx, ↓reduceIte,
            hr.2, true_and]
          rw [← hr.2]
          exact hr.1
      · rename_i hx
        subst hr
        simp [Walk, next, hl, hx]
    | cons q r =>
      simp only [Walk] at hl
      have := ih hl.2
      simp only [List.map_cons, List.cons_append] at this ⊢
      simp only [Walk, next, hl.1, true_and]
      exact this

/-- The loop starts at the first place of a box and walks every place of it in order. -/
theorem odometer_walks (bs : List (Nat × Nat)) (h : ∀ b ∈ bs, b.1 < b.2) :
    Walk bs (inBox bs) ∧ (inBox bs).head? = some (bs.map (·.1)) := by
  induction bs with
  | nil => simp [inBox, Walk, next]
  | cons b bs ih =>
    obtain ⟨h1, h2⟩ := ih (fun c hc => h c (by simp [hc]))
    have hb := h b (by simp)
    have key : ∀ n x, x + (n + 1) = b.2 → Walk (b :: bs) (pairs (List.range' x (n + 1)) (inBox bs)) ∧
        (pairs (List.range' x (n + 1)) (inBox bs)).head? = some (x :: bs.map (·.1)) := by
      intro n
      induction n with
      | zero =>
        intro x hx
        have := walk_row b bs x _ h1 [] (by rw [ite_eq_right (by omega)])
        refine ⟨by simpa [pairs, List.range'] using this, ?_⟩
        simp [pairs, List.range', h2]
      | succ n ihn =>
        intro x hx
        obtain ⟨i1, i2⟩ := ihn (x + 1) (by omega)
        have := walk_row b bs x _ h1 _ (by rw [ite_eq_left (show x + 1 < b.2 by omega)]; exact ⟨i1, i2⟩)
        refine ⟨by simpa [pairs, List.range'_succ] using this, ?_⟩
        simp [pairs, List.range'_succ, h2]
    have := key (b.2 - b.1 - 1) b.1 (by omega)
    rw [show b.2 - b.1 - 1 + 1 = b.2 - b.1 by omega] at this
    exact this

/-! ## The copies -/

/-- The box with its last axis at its first place alone, where each run of `zarr_shard_box_copied` starts. -/
def heads : List (Nat × Nat) → List (Nat × Nat)
  | [] => []
  | [b] => [(b.1, b.1 + 1)]
  | b :: c :: bs => b :: heads (c :: bs)

/-- The elements of a run: the box on its last axis. -/
def run : List (Nat × Nat) → Nat
  | [] => 1
  | [b] => b.2 - b.1
  | _ :: c :: bs => run (c :: bs)

theorem box_cons (a : Axis) (as : List Axis) (x : Nat) (xs : List Nat) (T : Nat) :
    ∃ b, box (a :: as) (x :: xs) T = b :: box as xs (T % total as) ∧ x * a.chunk ≤ b.1 ∧
      T / total as * a.tile ≤ b.1 :=
  ⟨_, rfl, Nat.le_max_right _ _, Nat.le_max_left _ _⟩

/-- The runs copy the same pairs of places as the box, one element at a time, does. -/
theorem runs_same (as : List Axis) (k : List Nat) (hk : k ∈ allChunks as) (T : Nat) (h0 : 0 < run (box as k T))
    (w : Nat × Nat) :
    (∃ o ∈ inBox (heads (box as k T)), ∃ j, j < run (box as k T) ∧ w = (toChunk as k o + j, fromTile as T o + j)) ↔
      ∃ p ∈ inBox (box as k T), w = (toChunk as k p, fromTile as T p) := by
  induction as generalizing k T w with
  | nil =>
    simp only [allChunks, List.mem_singleton] at hk
    subst hk
    simp only [box, heads, inBox, run, List.mem_singleton, toChunk, fromTile]
    constructor
    · rintro ⟨_, rfl, j, hj, rfl⟩
      exact ⟨[], rfl, by simp only [Prod.mk.injEq]; omega⟩
    · rintro ⟨_, rfl, rfl⟩
      exact ⟨[], rfl, 0, by omega, rfl⟩
  | cons a as ih =>
    obtain ⟨x, _, xs, hxs, rfl⟩ := (mem_pairs _ _ _).mp hk
    obtain ⟨b, hb, b1, b2⟩ := box_cons a as x xs T
    rw [hb] at h0 ⊢
    cases as with
    | nil =>
      simp only [allChunks, List.mem_singleton] at hxs
      subst hxs
      simp only [box, heads, run, inBox, mem_pairs, List.mem_singleton, List.mem_range'_1] at h0 ⊢
      constructor
      · rintro ⟨_, ⟨q, hq, _, rfl, rfl⟩, j, hj, rfl⟩
        refine ⟨_, ⟨q + j, by omega, _, rfl, rfl⟩, ?_⟩
        simp only [toChunk, fromTile, chunkElements, tileElements, Nat.mul_one, Nat.add_zero, Prod.mk.injEq]
        omega
      · rintro ⟨_, ⟨q, hq, _, rfl, rfl⟩, rfl⟩
        refine ⟨_, ⟨b.1, by omega, _, rfl, rfl⟩, q - b.1, by omega, ?_⟩
        simp only [toChunk, fromTile, chunkElements, tileElements, Nat.mul_one, Nat.add_zero, Prod.mk.injEq]
        omega
    | cons a' as =>
      obtain ⟨x', _, xs', _, rfl⟩ := (mem_pairs _ _ _).mp hxs
      obtain ⟨c, hc, _, _⟩ := box_cons a' as x' xs' (T % total (a' :: as))
      have hh : heads (b :: box (a' :: as) (x' :: xs') (T % total (a' :: as))) =
          b :: heads (box (a' :: as) (x' :: xs') (T % total (a' :: as))) := by rw [hc]; rfl
      have hr : run (b :: box (a' :: as) (x' :: xs') (T % total (a' :: as))) =
          run (box (a' :: as) (x' :: xs') (T % total (a' :: as))) := by rw [hc]; rfl
      rw [hr] at h0
      rw [hh, hr]
      have hi := ih (x' :: xs') hxs (T % total (a' :: as)) h0
      generalize a' :: as = rest at hi ⊢
      generalize x' :: xs' = xs at hi ⊢
      simp only [inBox, mem_pairs]
      constructor
      · rintro ⟨_, ⟨q, hq, o, ho, rfl⟩, j, hj, rfl⟩
        obtain ⟨p, hp, e⟩ := (hi _).mp ⟨o, ho, j, hj, rfl⟩
        simp only [Prod.mk.injEq] at e
        refine ⟨_, ⟨q, hq, p, hp, rfl⟩, ?_⟩
        simp only [toChunk, fromTile, Prod.mk.injEq]
        omega
      · rintro ⟨_, ⟨q, hq, p, hp, rfl⟩, rfl⟩
        obtain ⟨o, ho, j, hj, e⟩ := (hi _).mpr ⟨p, hp, rfl⟩
        simp only [Prod.mk.injEq] at e
        refine ⟨_, ⟨q, hq, o, ho, rfl⟩, j, hj, ?_⟩
        simp only [toChunk, fromTile, Prod.mk.injEq]
        omega

/-- The writes of one tile into a chunk, each a place and an element: a run at each head. `tile` holds the tile's
elements in the array's order. -/
def writes {E : Type} (as : List Axis) (k : List Nat) (T : Nat) (tile : Nat → E) : List (Nat × E) :=
  (inBox (heads (box as k T))).flatMap fun o =>
    (List.range (run (box as k T))).map fun j => (toChunk as k o + j, tile (fromTile as T o + j))

/-- The elements of a chunk after some writes. -/
def put {E : Type} (raw : Nat → E) : List (Nat × E) → Nat → E
  | [] => raw
  | w :: ws => put (fun n => if n = w.1 then w.2 else raw n) ws

theorem put_value {E : Type} (ws : List (Nat × E)) (raw : Nat → E) (n : Nat) (v : E)
    (h : ∀ w ∈ ws, w.1 = n → w.2 = v) (h0 : (∃ w ∈ ws, w.1 = n) ∨ raw n = v) : put raw ws n = v := by
  induction ws generalizing raw with
  | nil => simpa [put] using h0
  | cons w ws ih =>
    rw [put]
    apply ih _ (fun u hu => h u (by simp [hu]))
    by_cases hw : n = w.1
    · exact Or.inr (by simp only [hw, ↓reduceIte]; exact h w (by simp) hw.symm)
    · rcases h0 with ⟨u, hu, e⟩ | h0
      · rcases List.mem_cons.mp hu with rfl | hu
        · exact absurd e.symm hw
        · exact Or.inl ⟨u, hu, e⟩
      · exact Or.inr (by simp only [hw, ↓reduceIte]; exact h0)

/-- Each write takes an element of the tile to the place in the chunk of the same place in the array. -/
theorem mem_writes {E : Type} (as : List Axis) (h : ∀ a ∈ as, a.Ok) (k : List Nat) (hk : k ∈ allChunks as) (T : Nat)
    (hT : T < total as) (h0 : 0 < run (box as k T)) (image : List Nat → E) (w : Nat × E) :
    w ∈ writes as k T (fun n => image (tilePlace as T n)) ↔
      ∃ p ∈ places as k, num as p = T ∧ w = (toChunk as k p, image p) := by
  simp only [writes, List.mem_flatMap, List.mem_map, List.mem_range]
  constructor
  · rintro ⟨o, ho, j, hj, rfl⟩
    obtain ⟨p, hp, e⟩ := (runs_same as k hk T h0 _).mp ⟨o, ho, j, hj, rfl⟩
    obtain ⟨h1, h2⟩ := (mem_box as h k hk T hT p).mp hp
    simp only [Prod.mk.injEq] at e
    refine ⟨p, h1, h2, ?_⟩
    rw [e.1, e.2, (fromTile_back as h k p hk h1 T h2).2]
  · rintro ⟨p, h1, h2, rfl⟩
    obtain ⟨o, ho, j, hj, e⟩ := (runs_same as k hk T h0 _).mpr ⟨p, (mem_box as h k hk T hT p).mpr ⟨h1, h2⟩, rfl⟩
    simp only [Prod.mk.injEq] at e
    refine ⟨o, ho, j, hj, ?_⟩
    rw [← e.1, ← e.2, (fromTile_back as h k p hk h1 T h2).2]

/-- Each run stays inside the chunk's bytes and the tile's bytes. -/
theorem runs_inside (as : List Axis) (h : ∀ a ∈ as, a.Ok) (k : List Nat) (hk : k ∈ allChunks as) (T : Nat)
    (hT : T < total as) (o : List Nat) (ho : o ∈ inBox (heads (box as k T))) (j : Nat) (hj : j < run (box as k T)) :
    toChunk as k o + j < chunkElements as ∧ fromTile as T o + j < tileElements as T := by
  obtain ⟨p, hp, e⟩ := (runs_same as k hk T (by omega) _).mp ⟨o, ho, j, hj, rfl⟩
  obtain ⟨h1, h2⟩ := (mem_box as h k hk T hT p).mp hp
  simp only [Prod.mk.injEq] at e
  rw [e.1, e.2]
  exact ⟨(toChunk_back as h k p hk h1).1, (fromTile_back as h k p hk h1 T h2).1⟩

/-- A chunk of the store: the array's element at each place, and the fill value past the array's end. -/
def chunkOf {E : Type} (as : List Axis) (k : List Nat) (image : List Nat → E) (fill : E) (n : Nat) : E :=
  if chunkPlace as k n ∈ places as k then image (chunkPlace as k n) else fill

/-- The chunk after the tiles before `T`. A tile that does not meet the chunk writes nothing (`zarr_shard_tile`). -/
def filled {E : Type} (as : List Axis) (k : List Nat) (image : List Nat → E) (fill : E) : Nat → Nat → E
  | 0 => fun _ => fill
  | T + 1 => if meets as k T = 0 then filled as k image fill T
    else put (filled as k image fill T) (writes as k T fun n => image (tilePlace as T n))

/-- A box with places has a run of them. -/
theorem run_pos (bs : List (Nat × Nat)) (p : List Nat) (hp : p ∈ inBox bs) : 0 < run bs := by
  induction bs generalizing p with
  | nil => simp [run]
  | cons b bs ih =>
    obtain ⟨q, hq, qs, hqs, rfl⟩ := (mem_pairs _ _ _).mp hp
    rw [List.mem_range'_1] at hq
    cases bs with
    | nil =>
      simp only [run]
      omega
    | cons c bs => exact ih qs hqs

theorem filled_so_far {E : Type} (as : List Axis) (h : ∀ a ∈ as, a.Ok) (k : List Nat) (hk : k ∈ allChunks as)
    (image : List Nat → E) (fill : E) (T : Nat) (hT : T ≤ total as) (n : Nat) (hn : n < chunkElements as) :
    filled as k image fill T n =
      if chunkPlace as k n ∈ places as k ∧ num as (chunkPlace as k n) < T then image (chunkPlace as k n) else fill := by
  induction T with
  | zero => simp [filled]
  | succ T ih =>
    have hi := ih (by omega)
    have hb := chunkPlace_back as k hk n hn
    have hm : meets as k T = List.countP (fun p => num as p == T) (places as k) := by
      rcases meets_count as h k hk T with h1 | h1
      · exact h1
      · omega
    rw [filled]
    split
    · rename_i h0
      rw [hm, List.countP_eq_zero] at h0
      rw [hi]
      by_cases hp : chunkPlace as k n ∈ places as k
      · have := h0 _ hp
        simp only [beq_iff_eq] at this
        simp only [hp, true_and]
        congr 1
        simp only [eq_iff_iff]
        omega
      · simp [hp]
    · rename_i h0
      obtain ⟨p0, hp0, e0⟩ := List.countP_pos_iff.mp (Nat.pos_of_ne_zero (hm ▸ h0))
      have hrun := run_pos _ p0 ((mem_box as h k hk T (by omega) p0).mpr ⟨hp0, by simpa using e0⟩)
      have hw := mem_writes as h k hk T (by omega) hrun image
      -- a write to this place comes from this place of the array
      have only : ∀ w ∈ writes as k T (fun n => image (tilePlace as T n)), w.1 = n →
          chunkPlace as k n ∈ places as k ∧ num as (chunkPlace as k n) = T ∧ w.2 = image (chunkPlace as k n) := by
        intro w hin e
        obtain ⟨p, h1, h2, rfl⟩ := (hw w).mp hin
        have h3 := (toChunk_back as h k p hk h1).2
        simp only at e
        rw [e] at h3
        rw [h3]
        exact ⟨h1, h2, rfl⟩
      by_cases hp : chunkPlace as k n ∈ places as k ∧ num as (chunkPlace as k n) < T + 1
      · rw [ite_eq_left hp]
        apply put_value _ _ _ _ (fun w hin e => (only w hin e).2.2)
        by_cases ht : num as (chunkPlace as k n) = T
        · exact Or.inl ⟨(n, image (chunkPlace as k n)), (hw _).mpr ⟨_, hp.1, ht, by rw [hb]⟩, rfl⟩
        · exact Or.inr (by rw [hi, ite_eq_left ⟨hp.1, by omega⟩])
      · rw [ite_eq_right hp]
        apply put_value
        · intro w hin e
          have := only w hin e
          exact absurd ⟨this.1, by omega⟩ hp
        · exact Or.inr (by rw [hi, ite_eq_right (fun hx => hp ⟨hx.1, by omega⟩)])

/-- After the tiles of the image, each element of each chunk is the array's own, or the fill value past its end. -/
theorem chunk_filled {E : Type} (as : List Axis) (h : ∀ a ∈ as, a.Ok) (k : List Nat) (hk : k ∈ allChunks as)
    (image : List Nat → E) (fill : E) (n : Nat) (hn : n < chunkElements as) :
    filled as k image fill (total as) n = chunkOf as k image fill n := by
  rw [filled_so_far as h k hk image fill (total as) (Nat.le_refl _) n hn]
  unfold chunkOf
  by_cases hp : chunkPlace as k n ∈ places as k
  · simp [hp, num_lt as h k _ hk hp]
  · simp [hp]

/-! ## A file whose image is one run -/

/-- The array as one chunk. The image of a FITS file lies so. -/
def oneChunk (as : List Axis) : List Axis := as.map fun a => ⟨a.size, a.size, a.tile⟩

/-- The place of the element `n` of an array in its own order. -/
def arrayPlace : List Axis → Nat → List Nat
  | [], _ => []
  | _ :: as, n => n / chunkElements (oneChunk as) :: arrayPlace as (n % chunkElements (oneChunk as))

theorem one_place (as : List Axis) (n : Nat) (hn : n < chunkElements (oneChunk as)) :
    chunkPlace (oneChunk as) (as.map fun _ => 0) n = arrayPlace as n ∧
      arrayPlace as n ∈ places (oneChunk as) (as.map fun _ => 0) := by
  induction as generalizing n with
  | nil => simp [oneChunk, chunkPlace, arrayPlace, places]
  | cons a as ih =>
    simp only [oneChunk, List.map_cons, chunkElements] at hn ih ⊢
    generalize hE : chunkElements (List.map (fun a => (⟨a.size, a.size, a.tile⟩ : Axis)) as) = R at hn ih
    have hR : 0 < R := by
      rcases Nat.eq_zero_or_pos R with h0 | h0
      · rw [h0] at hn
        omega
      · exact h0
    obtain ⟨h1, h2⟩ := ih (n % R) (Nat.mod_lt n hR)
    have hd : n / R < a.size := (Nat.div_lt_iff_lt_mul hR).mpr hn
    simp only [chunkPlace, arrayPlace, oneChunk, hE, places, h1, Nat.zero_mul, Nat.zero_add, true_and, mem_pairs]
    refine ⟨n / R, ?_, _, h2, rfl⟩
    simp [along, hd, Nat.div_eq_of_lt hd]

/-- The tiles of a grid, each written at its own place, give the whole array back in its own order. -/
theorem array_filled {E : Type} (as : List Axis) (h : ∀ a ∈ as, a.Ok) (image : List Nat → E) (fill : E) (n : Nat)
    (hn : n < chunkElements (oneChunk as)) :
    filled (oneChunk as) (as.map fun _ => 0) image fill (total (oneChunk as)) n = image (arrayPlace as n) := by
  have ho : ∀ a ∈ oneChunk as, a.Ok := by
    intro a ha
    obtain ⟨b, hb, rfl⟩ := List.mem_map.mp ha
    have := h b hb
    unfold Axis.Ok at this ⊢
    simp only
    omega
  have hk : (as.map fun _ => 0) ∈ allChunks (oneChunk as) := by
    clear hn n
    induction as with
    | nil => simp [oneChunk, allChunks]
    | cons a as ih =>
      simp only [oneChunk, List.map_cons, allChunks, mem_pairs]
      refine ⟨0, ?_, _, ih (fun b hb => h b (by simp [hb])) (fun b hb => ho b (by
        simp only [oneChunk, List.map_cons, List.mem_cons]
        exact Or.inr hb)), rfl⟩
      rw [List.mem_range]
      exact chunks_pos _ (ho _ (by simp [oneChunk]))
  obtain ⟨h1, h2⟩ := one_place as n hn
  rw [chunk_filled (oneChunk as) ho _ hk image fill n hn, chunkOf, h1, ite_eq_left h2]

/-- The axes of a FITS grid: the planes, all in one tile, and the rows and the columns with the grid's side. The C clips
a side past the end of an axis, and the axis then has one tile of its own size. -/
def fitsAxes (outer rows columns side : Nat) : List Axis :=
  [⟨outer, outer, outer⟩, ⟨rows, rows, min side rows⟩, ⟨columns, columns, min side columns⟩]

/-- A side past the end of an axis gives the same tiles as the axis's own size: their count, first place and end. -/
theorem side_clipped (n side t : Nat) (hn : 0 < n) (hs : 0 < side) :
    (n + min side n - 1) / min side n = (n + side - 1) / side ∧
      (t < (n + side - 1) / side →
        t * min side n = t * side ∧ min (t * min side n + min side n) n - t * min side n = min (n - t * side) side) := by
  rcases Nat.le_total side n with h | h
  · rw [Nat.min_eq_left h]
    exact ⟨rfl, fun _ => ⟨rfl, by omega⟩⟩
  · rw [Nat.min_eq_right h]
    have h1 : (n + side - 1) / side = 1 := by
      rw [show n + side - 1 = (n - 1) + side by omega, Nat.add_div_right _ hs, Nat.div_eq_of_lt (by omega)]
    have h2 : (n + n - 1) / n = 1 := by
      rw [show n + n - 1 = (n - 1) + n by omega, Nat.add_div_right _ hn, Nat.div_eq_of_lt (by omega)]
    refine ⟨by rw [h1, h2], fun ht => ?_⟩
    have h0 : t = 0 := by omega
    subst h0
    simp [Nat.min_eq_left h]

/-- The sums of `fits_grid_tile_place` and `fits_shard_tile` are the places of the model. A row of a tile goes to
`(line * columns) + column` of the image, where the line is `(plane * rows) + row + at`. It comes from the tile's
elements in turn, and the tile has as many as the C asks of a crystal. -/
theorem fits_places (outer rows columns side T plane down : Nat) (hr : 0 < rows) (hc : 0 < columns)
    (hs : 0 < side) (hT : T < (rows + side - 1) / side * ((columns + side - 1) / side)) :
    let across := (columns + side - 1) / side
    let row := T / across * side
    let column := T % across * side
    let high := min (rows - row) side
    let wide := min (columns - column) side
    toChunk (fitsAxes outer rows columns side) [0, 0, 0] [plane, row + down, column] =
        (plane * rows + row + down) * columns + column ∧
      fromTile (fitsAxes outer rows columns side) T [plane, row + down, column] = (plane * high + down) * wide ∧
      tileElements (fitsAxes outer rows columns side) T = outer * high * wide := by
  intro across row column high wide
  have hX : 0 < across := by
    rcases Nat.eq_zero_or_pos across with h0 | h0
    · rw [show (columns + side - 1) / side = 0 from h0, Nat.mul_zero] at hT
      omega
    · exact h0
  have hy : T / across < (rows + side - 1) / side := (Nat.div_lt_iff_lt_mul hX).mpr hT
  have hx : T % across < (columns + side - 1) / side := Nat.mod_lt T hX
  obtain ⟨r1, r2⟩ := side_clipped rows side (T / across) hr hs
  obtain ⟨c1, c2⟩ := side_clipped columns side (T % across) hc hs
  obtain ⟨r3, r4⟩ := r2 hy
  obtain ⟨c3, c4⟩ := c2 hx
  rw [r3] at r4
  rw [c3] at c4
  have t1 : T / ((rows + side - 1) / side * across) = 0 := Nat.div_eq_of_lt hT
  have t2 : T % ((rows + side - 1) / side * across) = T := Nat.mod_eq_of_lt hT
  have e : (columns + side - 1) / side = across := rfl
  have e1 : row + down - T / across * side = down := Nat.add_sub_cancel_left _ _
  have e2 : column - T % across * side = 0 := Nat.sub_self _
  simp only [fitsAxes, toChunk, fromTile, tileElements, chunkElements, total, Axis.tiles, r1, c1, e, Nat.mul_one,
    Nat.div_one, t1, t2, r3, r4, c3, c4, e1, e2, Nat.zero_mul, Nat.zero_add, Nat.sub_zero, Nat.add_zero,
    Nat.min_self]
  refine ⟨?_, ?_, ?_⟩
  · simp only [Nat.add_mul, Nat.mul_assoc, Nat.add_assoc]
  · simp only [Nat.add_mul, Nat.mul_assoc, high, wide, row, column]
  · simp only [Nat.mul_assoc, high, wide, row, column]

/-- The tiles of a FITS grid give each element of the image back at its own place. -/
theorem fits_filled {E : Type} (outer rows columns side : Nat) (ho : 0 < outer) (hr : 0 < rows) (hc : 0 < columns)
    (hs : 0 < side) (image : List Nat → E) (fill : E) (n : Nat) (hn : n < outer * (rows * columns)) :
    filled (fitsAxes outer rows columns side) [0, 0, 0] image fill (total (fitsAxes outer rows columns side)) n =
      image (arrayPlace (fitsAxes outer rows columns side) n) := by
  apply array_filled (fitsAxes outer rows columns side) _ image fill n
  · simpa [oneChunk, fitsAxes, chunkElements] using hn
  · intro a ha
    simp only [fitsAxes, List.mem_cons, List.not_mem_nil, or_false] at ha
    unfold Axis.Ok
    rcases ha with rfl | rfl | rfl <;> simp only <;> omega

/-! ## The CRC of a FITS grid -/

/-- Cuts of `side` elements each, one after the other, give a list back. -/
theorem cuts_whole {E : Type} (l : List E) (side n : Nat) (h : l.length ≤ n * side) :
    (List.range n).flatMap (fun o => (l.drop (o * side)).take side) = l := by
  have key : ∀ m, (List.range m).flatMap (fun o => (l.drop (o * side)).take side) = l.take (m * side) := by
    intro m
    induction m with
    | zero => simp
    | succ m ih => simp [List.range_succ, ih, Nat.add_mul, List.take_add]
  rw [key, List.take_of_length_le h]

/-- The piece of the image's line `line` in the tiles `over` along x, whose CRC `piece_crc` keeps. -/
def piece {E : Type} (image : List E) (columns side line over : Nat) : List E :=
  (((image.drop (line * columns)).take columns).drop (over * side)).take side

theorem piece_length {E : Type} (image : List E) (lines columns side line over : Nat)
    (hi : image.length = lines * columns) (hl : line < lines) :
    (piece image columns side line over).length = min (columns - over * side) side := by
  have := Nat.mul_le_mul_right columns (Nat.succ_le_of_lt hl)
  rw [Nat.succ_mul] at this
  simp only [piece, List.length_take, List.length_drop, hi]
  omega

theorem flatMap_length {E B : Type} (enc : E → List B) (width : Nat) (he : ∀ e, (enc e).length = width) (l : List E) :
    (l.flatMap enc).length = l.length * width := by
  induction l with
  | nil => simp
  | cons e l ih => rw [List.flatMap_cons, List.length_append, he, ih, List.length_cons, Nat.succ_mul, Nat.add_comm]

/-- The fold at the end of `fits_shard_tile` starts at the CRC of the bytes before the image. It takes the CRC of each
piece in turn, and gives the CRC of the file up to the image's end. `enc` gives the bytes of an element. -/
theorem fits_crc {E : Type} (enc : E → List Crc.Byte) (width : Nat) (he : ∀ e, (enc e).length = width)
    (before : List Crc.Byte) (image : List E) (lines columns side : Nat) (hs : 0 < side)
    (hi : image.length = lines * columns) :
    (List.range lines).foldl (fun c line => (List.range ((columns + side - 1) / side)).foldl (fun c over =>
        Crc.combined c (Crc.crc 0#32 ((piece image columns side line over).flatMap enc))
          (min (columns - over * side) side * width)) c) (Crc.crc 0#32 before) =
      Crc.crc 0#32 (before ++ image.flatMap enc) := by
  have hw : columns ≤ (columns + side - 1) / side * side := by
    have := Nat.div_add_mod (columns + side - 1) side
    have := Nat.mod_lt (columns + side - 1) hs
    rw [Nat.mul_comm]
    omega
  have line_is : ∀ line, line < lines → ∀ b, (List.range ((columns + side - 1) / side)).foldl (fun c over =>
      Crc.combined c (Crc.crc 0#32 ((piece image columns side line over).flatMap enc))
        (min (columns - over * side) side * width)) (Crc.crc 0#32 b) =
          Crc.crc 0#32 (b ++ ((image.drop (line * columns)).take columns).flatMap enc) := by
    intro line hl b
    have h1 := Crc.folded b ((List.range ((columns + side - 1) / side)).map fun over =>
      (piece image columns side line over).flatMap enc)
    rw [List.foldl_map] at h1
    simp only [flatMap_length enc width he, piece_length image lines columns side line _ hi hl] at h1
    rw [h1, ← List.flatMap_def, ← List.flatMap_assoc]
    unfold piece
    rw [cuts_whole _ side _ (Nat.le_trans (List.length_take_le _ _) hw)]
  have key : ∀ m, m ≤ lines → (List.range m).foldl (fun c line => (List.range ((columns + side - 1) / side)).foldl
      (fun c over => Crc.combined c (Crc.crc 0#32 ((piece image columns side line over).flatMap enc))
        (min (columns - over * side) side * width)) c) (Crc.crc 0#32 before) =
          Crc.crc 0#32 (before ++ ((List.range m).flatMap fun line =>
            (image.drop (line * columns)).take columns).flatMap enc) := by
    intro m
    induction m with
    | zero => simp
    | succ m ih =>
      intro hm
      rw [List.range_succ, List.foldl_append, ih (by omega), List.foldl_cons, List.foldl_nil, line_is m (by omega),
        List.flatMap_append, List.flatMap_append, List.append_assoc]
      simp
  rw [key lines (Nat.le_refl _), cuts_whole image columns lines (by omega)]

/-- Each entry of `piece_crc` takes one row of one tile. The line and the place along x name the tile, the plane and the
row down the tile, and no other row writes that entry. The fold thus reads no entry that a tile left unset. -/
theorem fits_pieces_once (outer rows columns side line over : Nat) (hs : 0 < side) (hl : line < outer * rows)
    (ho : over < (columns + side - 1) / side) (T plane down : Nat) :
    let across := (columns + side - 1) / side
    (T < (rows + side - 1) / side * across ∧ plane < outer ∧ down < min (rows - T / across * side) side ∧
        plane * rows + T / across * side + down = line ∧ T % across = over) ↔
      T = line % rows / side * across + over ∧ plane = line / rows ∧ down = line % rows % side := by
  intro across
  have hR : 0 < rows := by
    rcases Nat.eq_zero_or_pos rows with h0 | h0
    · rw [h0] at hl
      omega
    · exact h0
  have hX : 0 < across := Nat.lt_of_le_of_lt (Nat.zero_le _) ho
  constructor
  · rintro ⟨_, _, h3, h4, h5⟩
    have e1 := two_digits plane (T / across * side + down) rows (by omega)
    rw [← Nat.add_assoc, h4] at e1
    have e2 := two_digits (T / across) down side (by omega)
    rw [e1.1, e1.2, e2.1, e2.2]
    refine ⟨?_, rfl, rfl⟩
    have := Nat.div_add_mod T across
    rw [Nat.mul_comm, h5] at this
    exact this.symm
  · rintro ⟨rfl, rfl, rfl⟩
    have e1 := two_digits (line % rows / side) over across ho
    have h1 := Nat.div_add_mod line rows
    have h2 := Nat.div_add_mod (line % rows) side
    have h3 := Nat.mod_lt line hR
    have h4 := Nat.mod_lt (line % rows) hs
    rw [Nat.mul_comm] at h1 h2
    rw [e1.1, e1.2]
    refine ⟨digits_lt _ _ _ _ ?_ ho, (Nat.div_lt_iff_lt_mul hR).mpr hl, by omega, by omega, rfl⟩
    rw [Nat.div_lt_iff_lt_mul hs]
    have h5 := Nat.div_add_mod (rows + side - 1) side
    have h6 := Nat.mod_lt (rows + side - 1) hs
    rw [Nat.mul_comm] at h5
    omega

/-! ## Rows -/

/-- Two rows and three columns in chunks of a column, and tiles of a row. -/
def columns : List Axis := [⟨2, 2, 1⟩, ⟨3, 1, 3⟩]

/-- A table one entry smaller than the count refuses a good grid. -/
theorem small_table : openCount 3 columns = 3 ∧ (tiles 3 columns (allChunks columns) (total columns) 0 ⟨[], []⟩).isSome ∧
    (tiles 2 columns (allChunks columns) (total columns) 0 ⟨[], []⟩).isNone := by decide

/-- The stores of the workbook: 64, 65 and 81 chunks across y and x under slabs of z. A side of 13 chunks stops the
count there, as a damaged side of the check does. -/
theorem count_rows : openCount 66 [⟨1, 1, 1⟩, ⟨8, 8, 1⟩, ⟨1024, 128, 128⟩, ⟨1024, 128, 128⟩] = 64 ∧
    openCount 81 [⟨1, 1, 1⟩, ⟨8, 8, 1⟩, ⟨1152, 128, 128⟩, ⟨1152, 128, 128⟩] = 81 ∧
    openCount 65 [⟨2, 2, 1⟩, ⟨65, 5, 65⟩] = 13 ∧ openCount 5 [⟨2, 2, 1⟩, ⟨65, 5, 65⟩] = 5 := by decide

end NoiseCatalog.Grid
