/-
orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
-/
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

The model holds the count of each chunk's elements, and not the elements. The chunks of a side are distinct chunks of
the grid, and a store may lack some. The C puts the last entry in the place of an entry that goes, and the order of the
table is thus free here.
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
