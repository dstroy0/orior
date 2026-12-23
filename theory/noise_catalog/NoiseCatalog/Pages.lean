/-
orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
-/
import NoiseCatalog.Grid

/-!
# The tiles of a TIFF array and the chunks of its pages

A TIFF page keeps its samples in chunks, its strips or its tiles. A tile of the grid holds whole chunks of a group of
pages. The bridge fills each chunk from its tile and codes it again. This file models the geometry of `tiff_shard.c`.

- `tiles_same`: the record counts its tiles in chunks, and the grid in samples. Both counts are the same.
- `chunks_once`: the tiles write each chunk of each page, one time.
- `sample_back`: a sample of a chunk comes from the place in the tile that the read gave it.
- `tile_covered`: the chunks of a tile fill it whole.
- `constant_is`: a tile that `tiff_record_constant` takes holds one value at each place.
- `row_constant`: the two compares of `tiff_chunk_scanned` tell a row of one value.
- `fitted_room`: a tile of `tiff_grid_fitted` stays within its room.

The file's order and its CRC-32 are in `Crc.gapped`.
-/

namespace NoiseCatalog.Pages

open NoiseCatalog.Grid

/-! ## One axis of a page -/

/-- The samples of an axis, those of a chunk, and the chunks of a tile. -/
structure Side where
  size : Nat
  chunk : Nat
  count : Nat

def Side.Ok (a : Side) : Prop := 0 < a.size ∧ 0 < a.chunk ∧ 0 < a.count

/-- The chunks across an axis. -/
def Side.chunks (a : Side) : Nat := (a.size + a.chunk - 1) / a.chunk

/-- The samples of a whole tile, `side_y` or `side_x`. -/
def Side.side (a : Side) : Nat := a.count * a.chunk

/-- The tiles across an axis, as `tiff_grid_shape` counts them. -/
def Side.tiles (a : Side) : Nat := (a.size + a.side - 1) / a.side

/-- The samples of the tile `t` inside the image (`tiff_tile_place`). -/
def Side.length (a : Side) (t : Nat) : Nat := if a.size - t * a.side < a.side then a.size - t * a.side else a.side

/-- The chunks of the tile `t` (`tiff_tile_chunks`). -/
def Side.across (a : Side) (t : Nat) : Nat := (a.length t + a.chunk - 1) / a.chunk

/-- The samples of the chunk `i` inside the image (`tiff_chunk_inside`). -/
def Side.inside (a : Side) (i : Nat) : Nat := if a.size - i * a.chunk < a.chunk then a.size - i * a.chunk else a.chunk

theorem lt_ceil (n c i : Nat) (hc : 0 < c) : i < (n + c - 1) / c ↔ i * c < n := by
  rw [Nat.lt_iff_add_one_le, Nat.le_div_iff_mul_le hc, Nat.add_mul, Nat.one_mul]
  omega

theorem side_pos (a : Side) (h : a.Ok) : 0 < a.side := Nat.mul_pos h.2.2 h.2.1

theorem start_chunk (a : Side) (h : a.Ok) (t : Nat) : t * a.side / a.chunk = t * a.count := by
  rw [Side.side, ← Nat.mul_assoc, Nat.mul_div_cancel _ h.2.1]

/-- The chunks of a tile are the next `count` chunks of the axis, as far as it goes. -/
theorem in_tile (a : Side) (h : a.Ok) (t i : Nat) (ht : t < a.tiles) :
    i < a.across t ↔ i < a.count ∧ t * a.count + i < a.chunks := by
  have h1 := (lt_ceil a.size a.side t (side_pos a h)).mp ht
  have h2 := @Nat.mul_lt_mul_right a.chunk i a.count h.2.1
  have h3 : (t * a.count + i) * a.chunk = t * a.side + i * a.chunk := by
    rw [Nat.add_mul, Side.side, Nat.mul_assoc]
  rw [Side.across, Side.chunks, lt_ceil _ _ _ h.2.1, lt_ceil _ _ _ h.2.1, h3, ← h2, Side.length]
  have h4 : a.side = a.count * a.chunk := rfl
  split <;> omega

/-- The tile of a chunk is a tile of the axis. -/
theorem tile_of (a : Side) (h : a.Ok) (i : Nat) (hi : i < a.chunks) : i / a.count < a.tiles := by
  rw [Side.chunks, lt_ceil _ _ _ h.2.1] at hi
  rw [Side.tiles, lt_ceil _ _ _ (side_pos a h), Side.side, ← Nat.mul_assoc]
  exact Nat.lt_of_le_of_lt (Nat.mul_le_mul_right _ (Nat.div_mul_le_self i a.count)) hi

/-- The samples of a chunk lie inside its tile. -/
theorem chunk_inside (a : Side) (h : a.Ok) (t i : Nat) (ht : t < a.tiles) (hi : i < a.across t) :
    i * a.chunk + a.inside (t * a.count + i) ≤ a.length t := by
  have h1 := (in_tile a h t i ht).mp hi
  have h2 := Nat.mul_le_mul_right a.chunk (Nat.succ_le_of_lt h1.1)
  have h3 : (t * a.count + i) * a.chunk = t * a.side + i * a.chunk := by
    rw [Nat.add_mul, Side.side, Nat.mul_assoc]
  have h4 : a.side = a.count * a.chunk := rfl
  rw [Nat.succ_mul] at h2
  rw [Side.across, lt_ceil _ _ _ h.2.1] at hi
  unfold Side.length at hi ⊢
  unfold Side.inside
  rw [h3]
  split at hi <;> split <;> omega

/-- Each sample of a tile lies in one of its chunks. -/
theorem sample_chunk (a : Side) (h : a.Ok) (t q : Nat) (hq : q < a.length t) :
    q / a.chunk < a.across t ∧ q % a.chunk < a.inside (t * a.count + q / a.chunk) := by
  have h1 := Nat.div_add_mod q a.chunk
  have h2 := Nat.mod_lt q h.2.1
  have h3 : (t * a.count + q / a.chunk) * a.chunk = t * a.side + q / a.chunk * a.chunk := by
    rw [Nat.add_mul, Side.side, Nat.mul_assoc]
  rw [Nat.mul_comm] at h1
  refine ⟨by rw [Side.across, lt_ceil _ _ _ h.2.1]; omega, ?_⟩
  unfold Side.length at hq
  unfold Side.inside
  rw [h3]
  split at hq <;> split <;> omega

/-- `tiff_record_tiles` counts the tiles from the chunks, and gives the grid's own count. The writer's compare of the
two thus never refuses a good record. -/
theorem tiles_same (a : Side) (h : a.Ok) : (a.chunks + a.count - 1) / a.count = a.tiles := by
  have key : ∀ t, t < (a.chunks + a.count - 1) / a.count ↔ t < a.tiles := by
    intro t
    rw [lt_ceil _ _ _ h.2.2, Side.chunks, lt_ceil _ _ _ h.2.1, Side.tiles, lt_ceil _ _ _ (side_pos a h), Side.side,
      Nat.mul_assoc]
  have h1 := key ((a.chunks + a.count - 1) / a.count)
  have h2 := key a.tiles
  omega

/-! ## The tiles of the array -/

/-- A page of `y` and `x`, the pages of the array, and those of a group. -/
structure Array where
  y : Side
  x : Side
  outer : Nat
  group : Nat

def Array.Ok (g : Array) : Prop := g.y.Ok ∧ g.x.Ok ∧ 0 < g.group

def Array.pageTiles (g : Array) : Nat := g.y.tiles * g.x.tiles

def Array.groups (g : Array) : Nat := (g.outer + g.group - 1) / g.group

/-- The place of the tile `T` along each axis, in tiles. -/
def Array.down (g : Array) (T : Nat) : Nat := T % g.pageTiles / g.x.tiles

def Array.over (g : Array) (T : Nat) : Nat := T % g.pageTiles % g.x.tiles

/-- The first page of the tile, and the page past its last. -/
def Array.first (g : Array) (T : Nat) : Nat := T / g.pageTiles * g.group

def Array.last (g : Array) (T : Nat) : Nat := if g.first T + g.group < g.outer then g.first T + g.group else g.outer

/-- The index of the chunk `at_` of the tile in its page (`tiff_tile_chunk`). -/
def Array.index (g : Array) (T at_ : Nat) : Nat :=
  (g.down T * g.y.side / g.y.chunk + at_ / g.x.across (g.over T)) * g.x.chunks +
    (g.over T * g.x.side / g.x.chunk + at_ % g.x.across (g.over T))

/-- The chunks of the tile on one page. -/
def Array.held (g : Array) (T : Nat) : Nat := g.y.across (g.down T) * g.x.across (g.over T)

theorem tiles_pos (a : Side) (h : a.Ok) : 0 < a.tiles := by
  rw [Side.tiles, lt_ceil _ _ _ (side_pos a h), Nat.zero_mul]
  exact h.1

theorem tile_place (g : Array) (h : g.Ok) (T : Nat) : g.down T < g.y.tiles ∧ g.over T < g.x.tiles := by
  have hx := tiles_pos g.x h.2.1
  have hy := tiles_pos g.y h.1
  exact ⟨(Nat.div_lt_iff_lt_mul hx).mpr (Nat.mod_lt T (Nat.mul_pos hy hx)), Nat.mod_lt _ hx⟩

/-- The chunk `at_` of a tile, as its row and its column of chunks in the page. -/
theorem index_is (g : Array) (h : g.Ok) (T at_ : Nat) (hat : at_ < g.held T) :
    ∃ i j, i < g.y.across (g.down T) ∧ j < g.x.across (g.over T) ∧ at_ = i * g.x.across (g.over T) + j ∧
      i = at_ / g.x.across (g.over T) ∧ j = at_ % g.x.across (g.over T) ∧
      g.index T at_ = (g.down T * g.y.count + i) * g.x.chunks + (g.over T * g.x.count + j) := by
  have hA : 0 < g.x.across (g.over T) := by
    rcases Nat.eq_zero_or_pos (g.x.across (g.over T)) with h0 | h0
    · rw [Array.held, h0, Nat.mul_zero] at hat
      omega
    · exact h0
  have hd := Nat.div_add_mod at_ (g.x.across (g.over T))
  rw [Nat.mul_comm] at hd
  refine ⟨_, _, (Nat.div_lt_iff_lt_mul hA).mpr hat, Nat.mod_lt at_ hA, hd.symm, rfl, rfl, ?_⟩
  rw [Array.index, start_chunk g.y h.1, start_chunk g.x h.2.1]

/-- The tile and the turn that write a chunk. Each chunk of each page has one, and no other tile or turn writes it. -/
theorem chunks_once (g : Array) (h : g.Ok) (plane index T at_ : Nat) (hp : plane < g.outer)
    (hi : index < g.y.chunks * g.x.chunks) :
    (T < g.groups * g.pageTiles ∧ g.first T ≤ plane ∧ plane < g.last T ∧ at_ < g.held T ∧ g.index T at_ = index) ↔
      (T = plane / g.group * g.pageTiles +
          (index / g.x.chunks / g.y.count * g.x.tiles + index % g.x.chunks / g.x.count) ∧
        at_ = index / g.x.chunks % g.y.count * g.x.across (index % g.x.chunks / g.x.count) +
          index % g.x.chunks % g.x.count) := by
  have hX : 0 < g.x.chunks := by
    rcases Nat.eq_zero_or_pos g.x.chunks with h0 | h0
    · rw [h0, Nat.mul_zero] at hi
      omega
    · exact h0
  have hD : index / g.x.chunks < g.y.chunks := (Nat.div_lt_iff_lt_mul hX).mpr hi
  have hO : index % g.x.chunks < g.x.chunks := Nat.mod_lt index hX
  have tx := tiles_pos g.x h.2.1
  have ty := tiles_pos g.y h.1
  have hP : 0 < g.pageTiles := Nat.mul_pos ty tx
  constructor
  · rintro ⟨_, h2, h3, h4, h5⟩
    obtain ⟨p1, p2⟩ := tile_place g h T
    obtain ⟨i, j, hi', hj', e1, _, _, e2⟩ := index_is g h T at_ h4
    have a1 := (in_tile g.y h.1 _ i p1).mp hi'
    have a2 := (in_tile g.x h.2.1 _ j p2).mp hj'
    rw [h5] at e2
    obtain ⟨d1, d2⟩ := two_digits (g.down T * g.y.count + i) (g.over T * g.x.count + j) _ a2.2
    obtain ⟨d3, d4⟩ := two_digits (g.down T) i _ a1.1
    obtain ⟨d5, d6⟩ := two_digits (g.over T) j _ a2.1
    rw [e2, d1, d2, d3, d4, d5, d6]
    refine ⟨?_, e1⟩
    have g1 : plane / g.group = T / g.pageTiles := by
      rw [Nat.div_eq_iff h.2.2]
      unfold Array.first at h2
      unfold Array.last Array.first at h3
      split at h3 <;> omega
    have r1 := Nat.div_add_mod T g.pageTiles
    have r2 := Nat.div_add_mod (T % g.pageTiles) g.x.tiles
    rw [Nat.mul_comm] at r1 r2
    rw [g1, Array.down, Array.over, r2, r1]
  · rintro ⟨rfl, rfl⟩
    have t1 := tile_of g.y h.1 _ hD
    have t2 := tile_of g.x h.2.1 _ hO
    have t3 := digits_lt _ _ _ _ t1 t2
    obtain ⟨d1, d2⟩ := two_digits (plane / g.group) _ g.pageTiles t3
    obtain ⟨d3, d4⟩ := two_digits (index / g.x.chunks / g.y.count) _ g.x.tiles t2
    have q1 := Nat.div_add_mod plane g.group
    have q2 := Nat.mod_lt plane h.2.2
    have q3 := Nat.div_add_mod (index / g.x.chunks) g.y.count
    have q4 := Nat.div_add_mod (index % g.x.chunks) g.x.count
    have q5 := Nat.div_add_mod index g.x.chunks
    rw [Nat.mul_comm] at q1 q3 q4 q5
    have b1 := (in_tile g.y h.1 _ (index / g.x.chunks % g.y.count) t1).mpr
      ⟨Nat.mod_lt _ h.1.2.2, by rw [q3]; exact hD⟩
    have b2 := (in_tile g.x h.2.1 _ (index % g.x.chunks % g.x.count) t2).mpr
      ⟨Nat.mod_lt _ h.2.1.2.2, by rw [q4]; exact hO⟩
    obtain ⟨d5, d6⟩ := two_digits (index / g.x.chunks % g.y.count) _ _ b2
    have f1 : ∀ T, T = plane / g.group * g.pageTiles + (index / g.x.chunks / g.y.count * g.x.tiles +
        index % g.x.chunks / g.x.count) → g.down T = index / g.x.chunks / g.y.count ∧
          g.over T = index % g.x.chunks / g.x.count ∧ g.first T = plane / g.group * g.group := by
      rintro T rfl
      simp only [Array.down, Array.over, Array.first, d1, d2, d3, d4, and_self]
    obtain ⟨f2, f3, f4⟩ := f1 _ rfl
    refine ⟨digits_lt _ _ _ _ ?_ t3, ?_, ?_, ?_, ?_⟩
    · rw [Array.groups, lt_ceil _ _ _ h.2.2]
      omega
    · rw [f4]
      omega
    · rw [Array.last, f4]
      split <;> omega
    · rw [Array.held, f2, f3]
      exact digits_lt _ _ _ _ b1 b2
    · rw [Array.index, f2, f3, start_chunk g.y h.1, start_chunk g.x h.2.1, d5, d6, q3, q4, q5]

/-! ## The samples of a tile and of its chunks -/

/-- The samples of a tile on one page. -/
def Array.rows (g : Array) (T : Nat) : Nat := g.y.length (g.down T)

def Array.columns (g : Array) (T : Nat) : Nat := g.x.length (g.over T)

/-- The place in the tile of a sample of its chunk `at_`: `tile_row` and `tile_column` come from `tiff_tile_chunk`. The
read puts a sample there (`tiff_grid_tile_read`), and the write takes it from there (`tiff_chunk_filled`). -/
def Array.place (g : Array) (T plane at_ line sample : Nat) : Nat :=
  let down := g.down T * g.y.side / g.y.chunk + at_ / g.x.across (g.over T)
  let over := g.over T * g.x.side / g.x.chunk + at_ % g.x.across (g.over T)
  ((plane * g.rows T + (down * g.y.chunk - g.down T * g.y.side) + line) * g.columns T +
    (over * g.x.chunk - g.over T * g.x.side)) + sample

/-- The tile's samples in the array's order: the page among the tile's own, the row and the column. -/
def Array.tile {E : Type} (g : Array) (image : Nat → Nat → Nat → E) (T n : Nat) : E :=
  image (g.first T + n / g.columns T / g.rows T) (g.down T * g.y.side + n / g.columns T % g.rows T)
    (g.over T * g.x.side + n % g.columns T)

/-- Both walks of a chunk go through the places of its own samples. The sample at `line` and `sample` of a chunk is the
array's at the chunk's place in the page, and its place lies inside the tile's bytes. -/
theorem sample_back {E : Type} (g : Array) (h : g.Ok) (image : Nat → Nat → Nat → E) (T plane at_ line sample : Nat)
    (hat : at_ < g.held T) (hl : line < g.y.inside (g.index T at_ / g.x.chunks))
    (hs : sample < g.x.inside (g.index T at_ % g.x.chunks)) (planes : Nat) (hp : plane < planes) :
    g.place T plane at_ line sample < planes * g.rows T * g.columns T ∧
      g.tile image T (g.place T plane at_ line sample) = image (g.first T + plane)
        (g.index T at_ / g.x.chunks * g.y.chunk + line) (g.index T at_ % g.x.chunks * g.x.chunk + sample) := by
  obtain ⟨p1, p2⟩ := tile_place g h T
  obtain ⟨i, j, hi, hj, _, ei, ej, e2⟩ := index_is g h T at_ hat
  have a2 := (in_tile g.x h.2.1 _ j p2).mp hj
  obtain ⟨d1, d2⟩ := two_digits (g.down T * g.y.count + i) (g.over T * g.x.count + j) _ a2.2
  rw [e2] at hl hs ⊢
  rw [d1] at hl ⊢
  rw [d2] at hs ⊢
  have c1 := chunk_inside g.y h.1 _ i p1 hi
  have c2 := chunk_inside g.x h.2.1 _ j p2 hj
  have m1 : (g.down T * g.y.count + i) * g.y.chunk = g.down T * g.y.side + i * g.y.chunk := by
    rw [Nat.add_mul, Side.side, Nat.mul_assoc]
  have m2 : (g.over T * g.x.count + j) * g.x.chunk = g.over T * g.x.side + j * g.x.chunk := by
    rw [Nat.add_mul, Side.side, Nat.mul_assoc]
  have pl : g.place T plane at_ line sample =
      (plane * g.rows T + (i * g.y.chunk + line)) * g.columns T + (j * g.x.chunk + sample) := by
    simp only [Array.place, start_chunk g.y h.1, start_chunk g.x h.2.1, ← ei, ← ej, m1, m2, Nat.add_sub_cancel_left,
      Nat.add_assoc]
  have r1 : i * g.y.chunk + line < g.rows T := by
    unfold Array.rows
    omega
  have r2 : j * g.x.chunk + sample < g.columns T := by
    unfold Array.columns
    omega
  obtain ⟨u1, u2⟩ := two_digits (plane * g.rows T + (i * g.y.chunk + line)) _ _ r2
  obtain ⟨v1, v2⟩ := two_digits plane _ _ r1
  rw [pl]
  refine ⟨digits_lt _ _ _ _ (digits_lt _ _ _ _ hp r1) r2, ?_⟩
  rw [Array.tile, u1, u2, v1, v2, m1, m2, Nat.add_assoc, Nat.add_assoc]

/-- The chunks of a tile fill it whole: each of its places is a sample of one of its chunks. -/
theorem tile_covered (g : Array) (h : g.Ok) (T planes n : Nat) (hn : n < planes * g.rows T * g.columns T) :
    ∃ plane at_ line sample, plane < planes ∧ at_ < g.held T ∧ line < g.y.inside (g.index T at_ / g.x.chunks) ∧
      sample < g.x.inside (g.index T at_ % g.x.chunks) ∧ g.place T plane at_ line sample = n := by
  have hC : 0 < g.columns T := by
    rcases Nat.eq_zero_or_pos (g.columns T) with h0 | h0
    · rw [h0, Nat.mul_zero] at hn
      omega
    · exact h0
  have hR : 0 < g.rows T := by
    rcases Nat.eq_zero_or_pos (g.rows T) with h0 | h0
    · rw [h0, Nat.mul_zero, Nat.zero_mul] at hn
      omega
    · exact h0
  have hl : n / g.columns T < planes * g.rows T := (Nat.div_lt_iff_lt_mul hC).mpr hn
  obtain ⟨y1, y2⟩ := sample_chunk g.y h.1 (g.down T) (n / g.columns T % g.rows T) (Nat.mod_lt _ hR)
  obtain ⟨x1, x2⟩ := sample_chunk g.x h.2.1 (g.over T) (n % g.columns T) (Nat.mod_lt _ hC)
  obtain ⟨p1, p2⟩ := tile_place g h T
  have hat := digits_lt _ _ _ _ y1 x1
  obtain ⟨d1, d2⟩ := two_digits (n / g.columns T % g.rows T / g.y.chunk) _ _ x1
  have a2 := (in_tile g.x h.2.1 _ _ p2).mp x1
  obtain ⟨d3, d4⟩ := two_digits (g.down T * g.y.count + n / g.columns T % g.rows T / g.y.chunk) _ _ a2.2
  refine ⟨n / g.columns T / g.rows T, _, n / g.columns T % g.rows T % g.y.chunk, n % g.columns T % g.x.chunk,
    (Nat.div_lt_iff_lt_mul hR).mpr hl, hat, ?_, ?_, ?_⟩
  · rw [Array.index, start_chunk g.y h.1, start_chunk g.x h.2.1, d1, d2, d3]
    exact y2
  · rw [Array.index, start_chunk g.y h.1, start_chunk g.x h.2.1, d1, d2, d4]
    exact x2
  · have q1 := Nat.div_add_mod n (g.columns T)
    have q2 := Nat.div_add_mod (n / g.columns T) (g.rows T)
    have q3 := Nat.div_add_mod (n / g.columns T % g.rows T) g.y.chunk
    have q4 := Nat.div_add_mod (n % g.columns T) g.x.chunk
    rw [Nat.mul_comm] at q1 q2 q3 q4
    have m1 : (g.down T * g.y.count + n / g.columns T % g.rows T / g.y.chunk) * g.y.chunk =
        g.down T * g.y.side + n / g.columns T % g.rows T / g.y.chunk * g.y.chunk := by
      rw [Nat.add_mul, Side.side, Nat.mul_assoc]
    have m2 : (g.over T * g.x.count + n % g.columns T / g.x.chunk) * g.x.chunk =
        g.over T * g.x.side + n % g.columns T / g.x.chunk * g.x.chunk := by
      rw [Nat.add_mul, Side.side, Nat.mul_assoc]
    simp only [Array.place, start_chunk g.y h.1, start_chunk g.x h.2.1, d1, d2, m1, m2, Nat.add_sub_cancel_left]
    rw [Nat.add_assoc (n / g.columns T / g.rows T * g.rows T), q3, q2, Nat.add_assoc, q4, q1]

/-! ## A tile of one value -/

/-- What `tiff_record_constant` reads of a tile: the kind and the first element of each chunk that its loops pass. They
go over the pages of the tile, and over its rows and columns of chunks as far as the page goes. -/
def Array.oneValue {E : Type} (g : Array) (constant : Nat → Nat → Prop) (value : Nat → Nat → E) (T : Nat) (v : E) :
    Prop :=
  ∀ plane line over, g.first T ≤ plane → plane < g.last T →
    g.down T * g.y.count ≤ line → line < min (g.down T * g.y.count + g.y.count) g.y.chunks →
    g.over T * g.x.count ≤ over → over < min (g.over T * g.x.count + g.x.count) g.x.chunks →
      constant plane (line * g.x.chunks + over) ∧ value plane (line * g.x.chunks + over) = v

/-- Such a tile holds the value at each of its places. The scan gave each chunk its kind from the chunk's samples. -/
theorem constant_is {E : Type} (g : Array) (h : g.Ok) (image : Nat → Nat → Nat → E) (constant : Nat → Nat → Prop)
    (value : Nat → Nat → E)
    (scanned : ∀ plane index, constant plane index → ∀ line sample, line < g.y.inside (index / g.x.chunks) →
      sample < g.x.inside (index % g.x.chunks) → image plane (index / g.x.chunks * g.y.chunk + line)
        (index % g.x.chunks * g.x.chunk + sample) = value plane index)
    (T : Nat) (v : E) (hv : g.oneValue constant value T v) (n : Nat)
    (hn : n < (g.last T - g.first T) * g.rows T * g.columns T) : g.tile image T n = v := by
  obtain ⟨plane, at_, line, sample, h1, h2, h3, h4, rfl⟩ := tile_covered g h T _ n hn
  rw [(sample_back g h image T plane at_ line sample h2 h3 h4 _ h1).2]
  obtain ⟨p1, p2⟩ := tile_place g h T
  obtain ⟨i, j, hi, hj, _, _, _, e2⟩ := index_is g h T at_ h2
  have a1 := (in_tile g.y h.1 _ i p1).mp hi
  have a2 := (in_tile g.x h.2.1 _ j p2).mp hj
  obtain ⟨c1, c2⟩ := hv (g.first T + plane) (g.down T * g.y.count + i) (g.over T * g.x.count + j) (by omega) (by omega)
    (by omega) (by omega) (by omega) (by omega)
  rw [← e2] at c1 c2
  rw [scanned _ _ c1 _ _ h3 h4, c2]

/-- A row whose first element is the value, and whose elements each equal the one before, holds the value alone. -/
theorem row_constant {E : Type} (v : E) (row : List E) (h0 : row.head? = some v) (h1 : row.tail = row.dropLast) :
    ∀ e ∈ row, e = v := by
  induction row with
  | nil => simp
  | cons a row ih =>
    simp only [List.head?_cons, Option.some.injEq] at h0
    subst h0
    cases row with
    | nil => simp
    | cons b row =>
      simp only [List.tail_cons, List.dropLast_cons_cons, List.cons.injEq] at h1
      obtain ⟨rfl, h2⟩ := h1
      intro e he
      rcases List.mem_cons.mp he with rfl | he
      · rfl
      · exact ih rfl (by simpa using h2) e he

/-! ## The size of a tile -/

/-- `tiff_grid_fitted`: the chunks of a tile down and across, for a square of `side` samples. -/
def fitted (width height chunksAcross chunksDown side : Nat) : Nat × Nat :=
  let room := side * side
  let fit := side / width
  let across := if fit = 0 then 1 else if fit < chunksAcross then fit else chunksAcross
  let samples := across * width
  let rows := if samples ≤ room / height then room / (samples * height) else 0
  (if rows < chunksDown then rows else chunksDown, across)

theorem pick (r most : Nat) : (if r < most then r else most) ≤ r ∧ (if r < most then r else most) ≤ most := by
  split <;> omega

theorem rows_fit (samples room height : Nat) :
    (if samples ≤ room / height then room / (samples * height) else 0) ≤ room / (samples * height) := by
  split
  · exact Nat.le_refl _
  · exact Nat.zero_le _

/-- The samples of a tile of that shape fit in the square, and its chunks fit in the page. -/
theorem fitted_room (width height chunksAcross chunksDown side : Nat) (ha : 0 < chunksAcross) :
    let t := fitted width height chunksAcross chunksDown side
    t.1 * height * (t.2 * width) ≤ side * side ∧ t.1 ≤ chunksDown ∧ 0 < t.2 ∧ t.2 ≤ chunksAcross := by
  intro t
  have h1 : 0 < t.2 ∧ t.2 ≤ chunksAcross := by
    simp only [t, fitted]
    generalize side / width = f
    split
    · omega
    · split <;> omega
  have h2 : t.1 ≤ side * side / (t.2 * width * height) ∧ t.1 ≤ chunksDown :=
    ⟨Nat.le_trans (pick _ _).1 (rows_fit _ _ _), (pick _ _).2⟩
  refine ⟨?_, h2.2, h1⟩
  have h3 := Nat.mul_le_mul_right (t.2 * width * height) h2.1
  have h4 := Nat.div_mul_le_self (side * side) (t.2 * width * height)
  rw [Nat.mul_assoc, Nat.mul_comm height]
  omega

end NoiseCatalog.Pages
