/-
orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
-/
import NoiseCatalog.Grid

/-!
# The compressed tiles of a FITS image

A tile-compressed FITS image keeps one row of a table for each tile, and the coded tiles in a heap. The reader puts the
integers of each tile into the image. It then codes them again, and a tile that comes back byte for byte leaves the side
bytes. The bridge codes such a tile from the image into its hole. This file models `fits_tiles.c`, for any coder.

- `got_put`: `fits_element_got` reads from an element the integer that the reader's mask gives.
- `offsets_are`: the odometer of `fits_tile_offsets` gives the place of each pixel of a tile in the image.
- `tiles_apart` and `tiles_cover`: each element of the image is one pixel of one tile.
- `image_got`: the bridge reads from the image what the mask gave for each tile, whatever the order of the tiles.
- `image_raw`: the same of a tile of raw words.
- `tiled_back`: the bridge gives the table and the heap back byte for byte.
- `unmasked_fails`: a witness that the test without the mask passes a tile that does not come back.

The coder is any function from integers to bytes. The proof needs its determinism alone, since the reader tests each
tile. A list of axes here has the slow axis first, and the C counts them from the fast one.
-/

namespace NoiseCatalog.Tiles

open NoiseCatalog.Grid

/-! ## An integer and its element -/

/-- `fits_element_put` with the flip aside: the low bytes of the integer in two's complement. -/
def put (width : Nat) (v : Int) : Nat := (v % (2 : Int) ^ (8 * width)).toNat

/-- `fits_element_got` with the flip aside. A byte has no sign, and an element of 8 bytes must extend its low 4. -/
def got (width : Nat) (element : Nat) : Option Int :=
  if width = 1 then some element
  else if width = 2 then some (if 2 ^ 15 ≤ element then (element : Int) - 2 ^ 16 else element)
  else if width = 4 then some (if 2 ^ 31 ≤ element then (element : Int) - 2 ^ 32 else element)
  else
    let low : Nat := element % 2 ^ 32
    let value : Int := if 2 ^ 31 ≤ low then (low : Int) - 2 ^ 32 else low
    if element / 2 ^ 32 = (if value < 0 then 2 ^ 32 - 1 else 0) then some value else none

/-- The mask of `fits_tile_decoded`, which leaves an integer of 4 bytes or more alone. -/
def kept (width : Nat) (v : Int) : Int :=
  if width = 1 then v % 2 ^ 8
  else if width = 2 then ((((v % 2 ^ 16).toNat ^^^ 2 ^ 15 : Nat) : Int)) - 2 ^ 15
  else v

/-- The flip goes on in `fits_element_put` and off in `fits_element_got`. -/
theorem flip_back (element flip : Nat) : (element ^^^ flip) ^^^ flip = element := by
  rw [Nat.xor_assoc, Nat.xor_self, Nat.xor_zero]

theorem top_on (x : Nat) (h : x < 2 ^ 15) : x ^^^ 2 ^ 15 = 2 ^ 15 + x := by
  apply Nat.eq_of_testBit_eq
  intro j
  rw [Nat.testBit_xor, Nat.testBit_two_pow]
  rcases Nat.lt_trichotomy j 15 with hj | hj | hj
  · rw [Nat.testBit_two_pow_add_gt hj]
    simp [show ¬ 15 = j by omega]
  · subst hj
    rw [Nat.testBit_two_pow_add_eq]
    simp
  · have h1 : x < 2 ^ j := Nat.lt_of_lt_of_le h (Nat.pow_le_pow_right (by omega) (by omega))
    have h2 : 2 ^ 15 + x < 2 ^ j := by
      have := Nat.pow_le_pow_right (show 0 < 2 by omega) (show 16 ≤ j by omega)
      omega
    rw [Nat.testBit_lt_two_pow h1, Nat.testBit_lt_two_pow h2]
    simp [show ¬ 15 = j by omega]

theorem top_off (x : Nat) (h : 2 ^ 15 ≤ x) (h1 : x < 2 ^ 16) : x ^^^ 2 ^ 15 = x - 2 ^ 15 := by
  have := top_on (x - 2 ^ 15) (by omega)
  rw [show 2 ^ 15 + (x - 2 ^ 15) = x by omega] at this
  conv => lhs; rw [← this]
  exact flip_back _ _

/-- For each width of an element and any integer of the coder, the bridge reads what the mask gives. -/
theorem got_put (width : Nat) (hw : width = 1 ∨ width = 2 ∨ width = 4 ∨ width = 8) (v : Int) (h0 : -2 ^ 31 ≤ v)
    (h1 : v < 2 ^ 31) : got width (put width v) = some (kept width v) := by
  rcases hw with rfl | rfl | rfl | rfl
  · have h2 : (put 1 v : Int) = v % 2 ^ 8 := by
      simp only [put]
      omega
    simp [got, kept, h2]
  · have h2 : (v % 2 ^ 16).toNat = put 2 v := rfl
    have h3 : put 2 v < 2 ^ 16 := by omega
    simp only [kept, h2]
    generalize put 2 v = x at h3
    by_cases h4 : 2 ^ 15 ≤ x
    · have e : got 2 x = some ((x : Int) - 2 ^ 16) := by simp [got, show 32768 ≤ x from h4]
      rw [e, top_off x h4 h3]
      simp
      omega
    · have e : got 2 x = some (x : Int) := by simp [got, show ¬ 32768 ≤ x from h4]
      rw [e, top_on x (by omega)]
      simp
      omega
  · have h2 : (put 4 v : Int) = v % 2 ^ 32 := by
      simp only [put]
      omega
    have k : kept 4 v = v := by simp [kept]
    rw [k]
    generalize put 4 v = x at h2
    by_cases h4 : 2 ^ 31 ≤ x
    · have e : got 4 x = some ((x : Int) - 2 ^ 32) := by simp [got, show 2147483648 ≤ x from h4]
      rw [e, Option.some.injEq]
      omega
    · have e : got 4 x = some (x : Int) := by simp [got, show ¬ 2147483648 ≤ x from h4]
      rw [e, Option.some.injEq]
      omega
  · have h2 : (put 8 v : Int) = v % 2 ^ 64 := by
      simp only [put]
      omega
    have k : kept 8 v = v := by simp [kept]
    rw [k]
    generalize put 8 v = x at h2
    have e : ∀ low high : Nat, low = x % 2 ^ 32 → high = x / 2 ^ 32 → ∀ value : Int,
        value = (if 2 ^ 31 ≤ low then (low : Int) - 2 ^ 32 else (low : Int)) →
          high = (if value < 0 then 2 ^ 32 - 1 else 0) → got 8 x = some value := by
      rintro low high rfl rfl value rfl hh
      simp only [got, show ¬ (8 = 1) by omega, show ¬ (8 = 2) by omega, show ¬ (8 = 4) by omega, ite_false]
      rw [ite_eq_left hh]
    apply e _ _ rfl rfl v
    · split <;> omega
    · split <;> omega

/-! ## The odometer of a tile -/

/-- The counters of the pixel `n` of the tile `T`. -/
def counters : List Axis → Nat → Nat → List Nat
  | [], _, _ => []
  | _ :: as, T, n => n / tileElements as (T % total as) :: counters as (T % total as) (n % tileElements as (T % total as))

/-- How far the counters move the offset. -/
def moved : List Axis → Nat → Nat → Nat
  | [], _, _ => 0
  | _ :: as, T, n => n / tileElements as (T % total as) * chunkElements (oneChunk as) +
      moved as (T % total as) (n % tileElements as (T % total as))

/-- The offset of the tile's first pixel. -/
def first : List Axis → Nat → Nat
  | [], _ => 0
  | a :: as, T => T / total as * a.tile * chunkElements (oneChunk as) + first as (T % total as)

/-- `reach`: the pixels of the tile along its first axis. -/
def reach (a : Axis) (start : Nat) : Nat := if a.tile < a.size - start then a.tile else a.size - start

/-- One turn of the loop of `fits_tile_offsets` over the axes from the fast one. The flag tells that every axis was
full, and that the next one takes the carry. -/
def turn : List Axis → Nat → List Nat → Nat → List Nat × Nat × Bool
  | a :: as, T, c :: cs, offset =>
    match turn as (T % total as) cs offset with
    | (cs', offset', false) => (c :: cs', offset', false)
    | (cs', offset', true) =>
      if c + 1 < reach a (T / total as * a.tile) then ((c + 1) :: cs', offset' + chunkElements (oneChunk as), false)
      else (0 :: cs', offset' + chunkElements (oneChunk as) - (c + 1) * chunkElements (oneChunk as), true)
  | _, _, _, offset => ([], offset, true)

theorem reach_is (a : Axis) (start : Nat) : reach a start = min (start + a.tile) a.size - start := by
  unfold reach
  split <;> omega

theorem elements_pos (as : List Axis) (T n : Nat) (h : n < tileElements as T) : 0 < tileElements as T :=
  Nat.lt_of_le_of_lt (Nat.zero_le n) h

theorem counters_zero (as : List Axis) (T : Nat) : moved as T 0 = 0 := by
  induction as generalizing T with
  | nil => rfl
  | cons a as ih => simp [moved, ih]

/-- A turn takes the counters and the offset of a pixel to those of the next, and the last pixel back to the first. -/
theorem turn_is (as : List Axis) (T n base : Nat) (h : n < tileElements as T) :
    turn as T (counters as T n) (base + moved as T n) =
      if n + 1 < tileElements as T then (counters as T (n + 1), base + moved as T (n + 1), false)
      else (counters as T 0, base, true) := by
  induction as generalizing T n base with
  | nil =>
    simp only [tileElements] at h ⊢
    simp [turn, counters, moved]
  | cons a as ih =>
    simp only [tileElements, ← reach_is] at h ⊢
    simp only [counters, moved, turn]
    generalize hE : tileElements as (T % total as) = M at h ih ⊢
    generalize chunkElements (oneChunk as) = S
    generalize hR : reach a (T / total as * a.tile) = R at h ⊢
    have hM : 0 < M := by
      rcases Nat.eq_zero_or_pos M with h0 | h0
      · rw [h0] at h
        omega
      · exact h0
    have hc : n / M < R := (Nat.div_lt_iff_lt_mul hM).mpr h
    have hm := Nat.mod_lt n hM
    have hd := Nat.div_add_mod n M
    rw [Nat.mul_comm] at hd
    have hi := ih (T % total as) (n % M) (base + n / M * S) (by rw [hE]; exact hm)
    rw [hE] at hi
    rw [← Nat.add_assoc, hi]
    generalize n / M = c at hc hd ⊢
    generalize n % M = m at hm hd ⊢
    by_cases h1 : m + 1 < M
    · obtain ⟨e1, e2⟩ := two_digits c (m + 1) M h1
      have e3 : n + 1 = c * M + (m + 1) := by omega
      have e4 := digits_lt c (m + 1) R M hc h1
      rw [ite_eq_left h1]
      simp only
      rw [e3, ite_eq_left e4, e1, e2, Nat.add_assoc]
    · have e3 : n + 1 = (c + 1) * M + 0 := by
        rw [Nat.add_mul]
        omega
      obtain ⟨e1, e2⟩ := two_digits (c + 1) 0 M hM
      rw [ite_eq_right h1]
      simp only
      by_cases h2 : c + 1 < R
      · have e4 := digits_lt (c + 1) 0 R M h2 hM
        rw [ite_eq_left h2, e3, ite_eq_left e4, e1, e2, counters_zero, Nat.add_mul]
        simp [Nat.add_assoc]
      · have e4 : ¬ (c + 1) * M + 0 < R * M := by
          have := Nat.mul_le_mul_right M (show R ≤ c + 1 by omega)
          omega
        rw [ite_eq_right h2, e3, ite_eq_right e4]
        simp only [Nat.zero_div, Nat.zero_mod, Nat.add_mul, Nat.one_mul]
        rw [Nat.add_assoc, Nat.add_sub_cancel]

/-- The offsets that the loop writes: the offset at each pixel, and a turn after it. -/
def offsets (as : List Axis) (T : Nat) : Nat → List Nat → Nat → List Nat
  | 0, _, _ => []
  | n + 1, cs, offset => offset :: offsets as T n (turn as T cs offset).1 (turn as T cs offset).2.1

/-- The place of an element in the image's order. -/
def inImage (as : List Axis) (p : List Nat) : Nat := toChunk (oneChunk as) (as.map fun _ => 0) p

theorem place_offset (as : List Axis) (T n : Nat) : inImage as (tilePlace as T n) = first as T + moved as T n := by
  induction as generalizing T n with
  | nil => rfl
  | cons a as ih =>
    have := ih (T % total as) (n % tileElements as (T % total as))
    simp only [inImage] at this
    simp only [inImage, oneChunk, List.map_cons, tilePlace, toChunk, Nat.zero_mul, Nat.sub_zero, first, moved]
    simp only [oneChunk] at this
    rw [this, Nat.add_mul]
    omega

/-- The loop of `fits_tile_offsets` gives the place in the image of each pixel of the tile, in the tile's order. -/
theorem offsets_are (as : List Axis) (T : Nat) :
    offsets as T (tileElements as T) (counters as T 0) (first as T) =
      (List.range (tileElements as T)).map fun n => inImage as (tilePlace as T n) := by
  have key : ∀ k n, n + k = tileElements as T → offsets as T k (counters as T n) (first as T + moved as T n) =
      (List.range' n k).map fun n => inImage as (tilePlace as T n) := by
    intro k
    induction k with
    | zero =>
      intro n _
      simp [offsets]
    | succ k ih =>
      intro n hn
      rw [offsets, turn_is as T n (first as T) (by omega), List.range'_succ, List.map_cons, place_offset]
      by_cases h : n + 1 < tileElements as T
      · rw [ite_eq_left h]
        simp only
        rw [ih (n + 1) (by omega)]
      · have hk : k = 0 := by omega
        subst hk
        simp [offsets]
  have := key (tileElements as T) 0 (by omega)
  rw [counters_zero, Nat.add_zero] at this
  rw [this, List.range_eq_range']

/-! ## The tiles over the image -/

/-- The image as one chunk has one chunk, and every place of a tile lies in it. -/
theorem zero_chunk (as : List Axis) (h : ∀ a ∈ as, a.Ok) : (as.map fun _ => 0) ∈ allChunks (oneChunk as) := by
  induction as with
  | nil => simp [oneChunk, allChunks]
  | cons a as ih =>
    simp only [oneChunk, List.map_cons, allChunks, mem_pairs]
    refine ⟨0, ?_, _, ih (fun b hb => h b (by simp [hb])), rfl⟩
    rw [List.mem_range]
    have := h a (by simp)
    unfold Axis.Ok at this
    exact chunks_pos _ (by unfold Axis.Ok; simp only; omega)

theorem one_ok (as : List Axis) (h : ∀ a ∈ as, a.Ok) : ∀ a ∈ oneChunk as, a.Ok := by
  intro a ha
  obtain ⟨b, hb, rfl⟩ := List.mem_map.mp ha
  have := h b hb
  unfold Axis.Ok at this ⊢
  simp only
  omega

theorem one_total (as : List Axis) : total (oneChunk as) = total as := by
  induction as with
  | nil => rfl
  | cons a as ih =>
    have := ih
    simp only [oneChunk] at this
    simp only [oneChunk, List.map_cons, total, this, Axis.tiles]

theorem one_num (as : List Axis) (p : List Nat) : num (oneChunk as) p = num as p := by
  induction as generalizing p with
  | nil => rfl
  | cons a as ih =>
    cases p with
    | nil => rfl
    | cons q qs =>
      have h1 := ih qs
      have h2 := one_total as
      simp only [oneChunk] at h1 h2
      simp only [oneChunk, List.map_cons, num, h1, h2]

/-- Each pixel of a tile lies in the image and in that tile, and its place gives the pixel back. -/
theorem pixel_in (as : List Axis) (h : ∀ a ∈ as, a.Ok) (T n : Nat) (hT : T < total as) (hn : n < tileElements as T) :
    tilePlace as T n ∈ places (oneChunk as) (as.map fun _ => 0) ∧ num as (tilePlace as T n) = T ∧
      fromTile as T (tilePlace as T n) = n := by
  induction as generalizing T n with
  | nil =>
    simp only [total] at hT
    simp only [tileElements] at hn
    simp only [tilePlace, oneChunk, List.map_nil, places, num, fromTile, List.mem_singleton, true_and]
    omega
  | cons a as ih =>
    have ha := h a (by simp)
    have has : ∀ b ∈ as, b.Ok := fun b hb => h b (by simp [hb])
    simp only [tileElements] at hn
    generalize hE : tileElements as (T % total as) = M at hn
    have hM : 0 < M := by
      rcases Nat.eq_zero_or_pos M with h0 | h0
      · rw [h0] at hn
        omega
      · exact h0
    have hc := (Nat.div_lt_iff_lt_mul hM).mpr hn
    have h0 := Nat.zero_le (n / M)
    obtain ⟨h1, h2, h3⟩ := ih has (T % total as) (n % M) (Nat.mod_lt T (total_pos as has))
      (by rw [hE]; exact Nat.mod_lt n hM)
    have hd := Nat.div_add_mod n M
    rw [Nat.mul_comm] at hd
    have hq : (T / total as * a.tile + n / M) / a.tile = T / total as := by
      rw [Nat.div_eq_iff ha.2.1]
      have : min (T / total as * a.tile + a.tile) a.size - T / total as * a.tile ≤ a.tile := by omega
      omega
    simp only [tilePlace, hE, num, hq, h2, fromTile, h3, Nat.add_sub_cancel_left, hd, and_true]
    refine ⟨?_, ?_⟩
    · simp only [oneChunk, List.map_cons, places, mem_pairs]
      refine ⟨_, ?_, _, h1, rfl⟩
      have hs : T / total as * a.tile + n / M < a.size := by omega
      simp [along, hs, Nat.div_eq_of_lt hs]
    · have := Nat.div_add_mod T (total as)
      rw [Nat.mul_comm] at this
      exact this

theorem apart_ok (as : List Axis) (h : ∀ a ∈ as, a.Ok) (T n T' n' : Nat) (hT : T < total as) (hT' : T' < total as)
    (hn : n < tileElements as T) (hn' : n' < tileElements as T')
    (e : inImage as (tilePlace as T n) = inImage as (tilePlace as T' n')) : T = T' ∧ n = n' := by
  obtain ⟨p1, p2, p3⟩ := pixel_in as h T n hT hn
  obtain ⟨q1, q2, q3⟩ := pixel_in as h T' n' hT' hn'
  have b1 := (toChunk_back _ (one_ok as h) _ _ (zero_chunk as h) p1).2
  have b2 := (toChunk_back _ (one_ok as h) _ _ (zero_chunk as h) q1).2
  simp only [inImage] at e
  rw [e, b2] at b1
  rw [← b1] at p2 p3
  have hTT : T = T' := by rw [← p2, q2]
  subst hTT
  exact ⟨rfl, by rw [← p3, q3]⟩

theorem cover_ok (as : List Axis) (h : ∀ a ∈ as, a.Ok) (i : Nat) (hi : i < chunkElements (oneChunk as)) :
    ∃ T n, T < total as ∧ n < tileElements as T ∧ inImage as (tilePlace as T n) = i := by
  obtain ⟨h1, h2⟩ := one_place as i hi
  have ho := one_ok as h
  have hz := zero_chunk as h
  have hb := chunkPlace_back (oneChunk as) _ hz i hi
  rw [h1] at hb
  have hT := num_lt (oneChunk as) ho _ _ hz h2
  rw [one_total, one_num] at hT
  have back : ∀ (as : List Axis) (T : Nat) (p : List Nat),
      tileElements (oneChunk as) T = tileElements as T ∧ fromTile (oneChunk as) T p = fromTile as T p ∧
        ∀ n, tilePlace (oneChunk as) T n = tilePlace as T n := by
    intro as
    induction as with
    | nil => exact fun _ _ => ⟨rfl, rfl, fun _ => rfl⟩
    | cons a as ih =>
      intro T p
      have t := one_total as
      have i1 := fun T p => (ih T p).1
      have i2 := fun T p => (ih T p).2.1
      have i3 := fun T p => (ih T p).2.2
      simp only [oneChunk] at t i1 i2 i3
      refine ⟨by simp only [oneChunk, List.map_cons, tileElements, t, i1 _ p], ?_, fun n => ?_⟩
      · cases p with
        | nil => rfl
        | cons q qs => simp only [oneChunk, List.map_cons, fromTile, t, i1 _ qs, i2]
      · simp only [oneChunk, List.map_cons, tilePlace, t, i1 _ p, i3 _ p]
  obtain ⟨f1, f2⟩ := fromTile_back (oneChunk as) ho _ _ hz h2 _ (one_num as (arrayPlace as i))
  obtain ⟨g1, g2, g3⟩ := back as (num as (arrayPlace as i)) (arrayPlace as i)
  rw [g1, g2] at f1
  rw [g2, g3] at f2
  exact ⟨_, _, hT, f1, by rw [f2]; exact hb⟩

/-- What the reader knows of the axes of a tiled image. A tile may be longer than its axis (`widest`). -/
def Sized (as : List Axis) : Prop := ∀ a ∈ as, 0 < a.size ∧ 0 < a.tile

/-- The axes with each tile cut to its axis. -/
def clipped (as : List Axis) : List Axis := as.map fun a => ⟨a.size, a.size, min a.tile a.size⟩

theorem clipped_ok (as : List Axis) (h : Sized as) : ∀ a ∈ clipped as, a.Ok := by
  intro a ha
  obtain ⟨b, hb, rfl⟩ := List.mem_map.mp ha
  have := h b hb
  unfold Axis.Ok
  simp only
  omega

theorem clipped_total (as : List Axis) (h : Sized as) : total (clipped as) = total as := by
  induction as with
  | nil => rfl
  | cons a as ih =>
    have i1 := ih (fun b hb => h b (by simp [hb]))
    have ha := h a (by simp)
    simp only [clipped] at i1
    simp only [clipped, List.map_cons, total, Axis.tiles, i1, (side_clipped a.size a.tile 0 ha.1 ha.2).1]

theorem clipped_image (as : List Axis) (p : List Nat) :
    inImage (clipped as) p = inImage as p ∧ chunkElements (oneChunk (clipped as)) = chunkElements (oneChunk as) := by
  induction as generalizing p with
  | nil => exact ⟨rfl, rfl⟩
  | cons a as ih =>
    have i1 := fun p => (ih p).1
    have i2 := (ih p).2
    simp only [inImage, oneChunk, clipped, List.map_map] at i1 i2
    refine ⟨?_, by simp only [oneChunk, clipped, List.map_map, List.map_cons, chunkElements, i2]⟩
    cases p with
    | nil => rfl
    | cons q qs => simp only [inImage, oneChunk, clipped, List.map_map, List.map_cons, toChunk, i1 qs, i2]

/-- A tile past its axis gives the same tiles as the axis's own size. -/
theorem clipped_tile (as : List Axis) (h : Sized as) (T : Nat) (hT : T < total as) :
    tileElements (clipped as) T = tileElements as T ∧ ∀ n, tilePlace (clipped as) T n = tilePlace as T n := by
  induction as generalizing T with
  | nil => exact ⟨rfl, fun _ => rfl⟩
  | cons a as ih =>
    have has : Sized as := fun b hb => h b (by simp [hb])
    have ha := h a (by simp)
    have t := clipped_total as has
    have hp : 0 < total as := by
      rcases Nat.eq_zero_or_pos (total as) with h0 | h0
      · rw [total, h0, Nat.mul_zero] at hT
        omega
      · exact h0
    obtain ⟨i1, i2⟩ := ih has (T % total as) (Nat.mod_lt T hp)
    obtain ⟨s1, s2⟩ := (side_clipped a.size a.tile (T / total as) ha.1 ha.2).2 ((Nat.div_lt_iff_lt_mul hp).mpr hT)
    have s3 : min (T / total as * a.tile + min a.tile a.size) a.size - T / total as * a.tile =
        min (T / total as * a.tile + a.tile) a.size - T / total as * a.tile := by omega
    simp only [clipped] at t i1 i2
    refine ⟨?_, fun n => ?_⟩
    · simp only [clipped, List.map_cons, tileElements, t, i1, s1, s3]
    · simp only [clipped, List.map_cons, tilePlace, t, i1, i2, s1]

/-- No two pixels of the tiles share an element of the image. -/
theorem tiles_apart (as : List Axis) (h : Sized as) (T n T' n' : Nat) (hT : T < total as) (hT' : T' < total as)
    (hn : n < tileElements as T) (hn' : n' < tileElements as T')
    (e : inImage as (tilePlace as T n) = inImage as (tilePlace as T' n')) : T = T' ∧ n = n' := by
  have t := clipped_total as h
  obtain ⟨a1, a2⟩ := clipped_tile as h T hT
  obtain ⟨b1, b2⟩ := clipped_tile as h T' hT'
  apply apart_ok (clipped as) (clipped_ok as h) T n T' n' (by omega) (by omega) (by omega) (by omega)
  rw [(clipped_image as _).1, (clipped_image as _).1, a2, b2, e]

/-- Each element of the image is a pixel of a tile. -/
theorem tiles_cover (as : List Axis) (h : Sized as) (i : Nat) (hi : i < chunkElements (oneChunk as)) :
    ∃ T n, T < total as ∧ n < tileElements as T ∧ inImage as (tilePlace as T n) = i := by
  rw [← (clipped_image as []).2] at hi
  obtain ⟨T, n, h1, h2, h3⟩ := cover_ok (clipped as) (clipped_ok as h) i hi
  rw [clipped_total as h] at h1
  obtain ⟨a1, a2⟩ := clipped_tile as h T h1
  rw [(clipped_image as _).1, a2] at h3
  exact ⟨T, n, h1, by omega, h3⟩

/-! ## The image between the reader and the bridge -/

/-- The elements that the reader puts for some tiles in turn, each pixel at its offset. -/
def drawn (as : List Axis) (width : Nat) (values : Nat → Nat → Int) (image : Nat → Nat) : List Nat → Nat → Nat
  | [] => image
  | T :: Ts => drawn as width values (put_tile as width (values T) T image) Ts
where
  /-- One tile's pixels into the image. -/
  put_tile (as : List Axis) (width : Nat) (values : Nat → Int) (T : Nat) (image : Nat → Nat) : Nat → Nat :=
    Grid.put image ((List.range (tileElements as T)).map fun n => (inImage as (tilePlace as T n), put width (values n)))

theorem drawn_keeps (as : List Axis) (h : Sized as) (width : Nat) (values : Nat → Nat → Int) (T n : Nat)
    (hT : T < total as) (hn : n < tileElements as T) (Ts : List Nat) (hTs : ∀ t ∈ Ts, t < total as) (image : Nat → Nat)
    (h0 : T ∈ Ts ∨ image (inImage as (tilePlace as T n)) = put width (values T n)) :
    drawn as width values image Ts (inImage as (tilePlace as T n)) = put width (values T n) := by
  induction Ts generalizing image with
  | nil => simpa [drawn] using h0
  | cons t Ts ih =>
    rw [drawn]
    apply ih (fun u hu => hTs u (by simp [hu]))
    by_cases hin : T ∈ Ts
    · exact Or.inl hin
    · refine Or.inr (put_value _ _ _ _ ?_ ?_)
      · intro w hw e
        obtain ⟨m, hm, rfl⟩ := List.mem_map.mp hw
        obtain ⟨e1, e2⟩ := tiles_apart as h t m T n (hTs t (by simp)) hT (List.mem_range.mp hm) hn e
        subst e1 e2
        rfl
      · rcases h0 with h0 | h0
        · rcases List.mem_cons.mp h0 with rfl | h0
          · exact Or.inl ⟨_, List.mem_map.mpr ⟨n, List.mem_range.mpr hn, rfl⟩, rfl⟩
          · exact absurd h0 hin
        · exact Or.inr h0

/-- After every tile, in any order, the bridge reads from the image the integers that the mask gave the reader. -/
theorem image_got (as : List Axis) (h : Sized as) (width : Nat)
    (hw : width = 1 ∨ width = 2 ∨ width = 4 ∨ width = 8) (values : Nat → Nat → Int)
    (blank : Nat → Nat) (Ts : List Nat) (hTs : ∀ t ∈ Ts, t < total as) (T : Nat) (hT : T ∈ Ts)
    (hv : ∀ n, -2 ^ 31 ≤ values T n ∧ values T n < 2 ^ 31) :
    (offsets as T (tileElements as T) (counters as T 0) (first as T)).map
        (fun o => got width (drawn as width values blank Ts o)) =
      (List.range (tileElements as T)).map fun n => some (kept width (values T n)) := by
  rw [offsets_are, List.map_map]
  apply List.map_congr_left
  intro n hn
  simp only [Function.comp]
  rw [drawn_keeps as h width values T n (hTs T hT) (List.mem_range.mp hn) Ts hTs blank (Or.inl hT)]
  exact got_put width hw _ (hv n).1 (hv n).2

/-- A tile of raw words has the words themselves as its elements, and the bridge reads each one back whole. -/
theorem image_raw (as : List Axis) (h : Sized as) (width : Nat) (values : Nat → Nat → Int) (blank : Nat → Nat)
    (Ts : List Nat) (hTs : ∀ t ∈ Ts, t < total as) (T : Nat) (hT : T ∈ Ts) (words : Nat → Nat)
    (hv : ∀ n, values T n = words n ∧ words n < 2 ^ (8 * width)) :
    (offsets as T (tileElements as T) (counters as T 0) (first as T)).map (drawn as width values blank Ts) =
      (List.range (tileElements as T)).map words := by
  rw [offsets_are, List.map_map]
  apply List.map_congr_left
  intro n hn
  simp only [Function.comp]
  rw [drawn_keeps as h width values T n (hTs T hT) (List.mem_range.mp hn) Ts hTs blank (Or.inl hT), put, (hv n).1]
  have h1 : ((2 : Int) ^ (8 * width)) = ((2 ^ (8 * width) : Nat) : Int) := by simp
  rw [h1, ← Int.natCast_emod, Int.toNat_natCast, Nat.mod_eq_of_lt (hv n).2]

/-! ## The holes of the heap -/

/-- The side bytes of a unit: the file less its holes, each a first place and a count. `at_` bytes went before. -/
def aside : List (Nat × Nat) → Nat → List Nat → List Nat
  | [], _, file => file
  | (o, n) :: hs, at_, file => file.take (o - at_) ++ aside hs (o + n) (file.drop (o - at_ + n))

/-- The loop of `fits_tiled_written` over the holes: the bytes of the gap, then the coded tile. -/
def rebuilt (tile : Nat × Nat → List Nat) : List (Nat × Nat) → Nat → List Nat → List Nat
  | [], _, literal => literal
  | (o, n) :: hs, at_, literal =>
    literal.take (o - at_) ++ (tile (o, n) ++ rebuilt tile hs (o + n) (literal.drop (o - at_)))

/-- What `fits_holes` checks after its sort: each hole starts at the end of the one before or past it, and ends inside
the unit. -/
def Apart : List (Nat × Nat) → Nat → Nat → Prop
  | [], at_, whole => at_ ≤ whole
  | (o, n) :: hs, at_, whole => at_ ≤ o ∧ Apart hs (o + n) whole

theorem apart_end (hs : List (Nat × Nat)) (at_ whole : Nat) (h : Apart hs at_ whole) : at_ ≤ whole := by
  induction hs generalizing at_ with
  | nil => exact h
  | cons a hs ih =>
    have := ih _ h.2
    have := h.1
    omega

theorem rebuilt_aside (tile : Nat × Nat → List Nat) (hs : List (Nat × Nat)) (at_ : Nat) (file : List Nat)
    (h : Apart hs at_ (at_ + file.length))
    (ht : ∀ a ∈ hs, tile a = (file.drop (a.1 - at_)).take a.2) : rebuilt tile hs at_ (aside hs at_ file) = file := by
  induction hs generalizing at_ file with
  | nil => rfl
  | cons a hs ih =>
    obtain ⟨o, n⟩ := a
    have h1 := h.1
    have h2 := apart_end _ _ _ h.2
    have hl : (file.take (o - at_)).length = o - at_ := by
      rw [List.length_take]
      omega
    simp only [rebuilt, aside]
    rw [List.take_left' hl, List.drop_left' hl, ih (o + n) (file.drop (o - at_ + n)), ht (o, n) (by simp)]
    · rw [← List.drop_drop, List.take_append_drop, List.take_append_drop]
    · rw [List.length_drop, show o + n + (file.length - (o - at_ + n)) = at_ + file.length by omega]
      exact h.2
    · have later : ∀ (hs : List (Nat × Nat)) (e w : Nat), Apart hs e w → ∀ a ∈ hs, e ≤ a.1 := by
        intro hs
        induction hs with
        | nil => simp
        | cons b hs ih =>
          intro e w hh a ha
          rcases List.mem_cons.mp ha with rfl | ha
          · exact hh.1
          · have := ih _ _ hh.2 a ha
            have := hh.1
            omega
      intro a ha
      have h3 := later _ _ _ h.2 a ha
      rw [ht a (by simp [ha]), List.drop_drop]
      congr 2
      omega

/-- The bridge gives the unit's table and heap back. `holes` reads the holes from the table, and the bridge has the table
before it needs them. `seen` holds what the image keeps of a tile. The reader tested that `code` gives the bytes of the
hole from it, and the bridge reads the same from the image (`image_got`, `image_raw`). -/
theorem tiled_back (table heap : List Nat) (holes : List Nat → List (Nat × Nat))
    (ha : Apart (holes table) table.length (table.length + heap.length))
    (code : Nat × Nat → List Int → Option (List Nat)) (seen image : Nat × Nat → List Int)
    (tested : ∀ a ∈ holes table, code a (seen a) = some ((heap.drop (a.1 - table.length)).take a.2))
    (read : ∀ a ∈ holes table, image a = seen a) :
    let side := table ++ aside (holes table) table.length heap
    let front := side.take table.length
    front ++ rebuilt (fun a => (code a (image a)).getD []) (holes front) table.length (side.drop table.length) =
      table ++ heap := by
  intro side front
  have h1 : front = table := List.take_left' rfl
  have h2 : side.drop table.length = aside (holes table) table.length heap := List.drop_left' rfl
  rw [h1, h2, rebuilt_aside _ _ _ _ ha]
  intro a hin
  rw [read a hin, tested a hin]
  rfl

/-! ## The test without the mask -/

/-- The integer 40000 in an element of 2 bytes. A coder may write the integer as it stands. The reader without the mask
then gets the bytes of the file back, and the bridge gets others. -/
theorem unmasked_fails : got 2 (put 2 40000) = some (-25536) ∧ kept 2 40000 = -25536 ∧
    ∃ code : List Int → List Int, code [40000] ≠ code [kept 2 40000] :=
  ⟨by decide, by decide, id, by decide⟩

end NoiseCatalog.Tiles
