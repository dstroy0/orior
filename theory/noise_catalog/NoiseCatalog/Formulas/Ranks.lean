/-
orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
-/
import NoiseCatalog.Formulas.Groups
import NoiseCatalog.Formulas.Points

/-!
# The ranks under any grouping

`noise_scales.c` ranks the samples of a field in one table, at each site of a mosaic, or in bands of rows. One walk
serves the three. This file holds the ranks for any grouping, and the bands of rows are its case.

- `rankedRestore_strip`: the restore of the strip gives the field back, for any grouping and any tables.
- `rankedRead_strips`: the strip takes each table that the reader reads.
- `band_rows`: the rows that `noise_site_walk` visits in a band are those of the band, and no other.
- `table_gaps_restore`: arto prices each table by the gaps of its values, and the gaps give the table back.
- `bandRanks`: the ranks in bands of rows.
-/

namespace NoiseCatalog.Formulas

open NoiseCatalog Lattice

/-- The values of the group `j`, from the least up, once each. -/
def tableOf (g : Grouping) (L : Lattice) (j : Nat) : List Nat :=
  (members g L j).foldl (fun acc v => insertSorted v acc) []

theorem tableOf_ascending (g : Grouping) (L : Lattice) (j : Nat) : (tableOf g L j).Pairwise (· < ·) :=
  (foldl_insert_spec _ [] List.Pairwise.nil).1

theorem tableOf_mem (g : Grouping) (L : Lattice) (j x : Nat) : x ∈ tableOf g L j ↔ x ∈ members g L j := by
  have := (foldl_insert_spec (members g L j) [] List.Pairwise.nil).2 x
  simpa [tableOf] using this

theorem members_lane (g : Grouping) (L : Lattice) (hv : L.Valid) (j x : Nat) (h : x ∈ members g L j) :
    x < laneWords := by
  simp only [members, List.mem_map, List.mem_filter, List.mem_range] at h
  obtain ⟨i, ⟨hi, _⟩, rfl⟩ := h
  have hi' : i < L.samples.length := by rw [hv.1]; exact hi
  unfold sampleAt
  rw [List.getD_eq_getElem?_getD, List.getElem?_eq_getElem hi', Option.getD_some]
  exact hv.2 _ (List.getElem_mem hi')

theorem mem_members (g : Grouping) (L : Lattice) (hv : L.Valid) (i : Nat) (hi : i < L.samples.length) :
    L.samples[i] ∈ members g L (g.group L i) := by
  simp only [members, List.mem_map, List.mem_filter, List.mem_range]
  refine ⟨i, ⟨by rw [← hv.1]; exact hi, by simp⟩, ?_⟩
  unfold sampleAt
  rw [List.getD_eq_getElem?_getD, List.getElem?_eq_getElem hi, Option.getD_some]

theorem tableOf_length (g : Grouping) (L : Lattice) (hv : L.Valid) (j : Nat) :
    (tableOf g L j).length ≤ laneWords := by
  have := ascending_length (tableOf g L j) 0 laneWords (tableOf_ascending g L j) (fun x hx =>
    ⟨Nat.zero_le x, members_lane g L hv j x ((tableOf_mem g L j x).mp hx)⟩)
  omega

/-- The table of the group of index `i`. -/
def groupTable (g : Grouping) (tables : List (List Nat)) (L : Lattice) (i : Nat) : List Nat :=
  tables.getD (g.group L i) []

/-- The guards of `noise_split_stripped`: a field, a table for each group, and tables of words of the lane. -/
def rankedHeld (g : Grouping) (L : Lattice) (tables : List (List Nat)) : Bool :=
  !empty L && tables.length == g.count L && tables.all (fun t => t.length ≤ laneWords) &&
    tables.all (fun t => t.all (· < laneWords))

def rankedRead (g : Grouping) (L : Lattice) : Option (List (List Nat)) :=
  if empty L then none
  else if moved ((List.range (g.count L)).map (tableOf g L)) then some ((List.range (g.count L)).map (tableOf g L))
  else none

/-- `noise_split_stripped`: refuse a field where one sample is not in its table, then map each to its rank. -/
def rankedStrip (g : Grouping) (L : Lattice) (t : List (List Nat)) : Option (Lattice × List (List Nat)) :=
  if !rankedHeld g L t then none
  else if L.allIdx (fun i s => (rankFrom (groupTable g t L i) s 0).isSome) then
    some (L.mapIdx (fun i s => (rankFrom (groupTable g t L i) s 0).getD 0), t)
  else none

/-- `noise_split_restored`: refuse a rank at or past the count of its table, then map each rank to its value. -/
def rankedRestore (g : Grouping) (R : Lattice) (t : List (List Nat)) : Option Lattice :=
  if !rankedHeld g R t then none
  else if R.allIdx (fun i r => r < (groupTable g t R i).length) then
    some (R.mapIdx (fun i r => (groupTable g t R i).getD r 0))
  else none

theorem groupTable_length (g : Grouping) (tables : List (List Nat)) (L : Lattice) (i : Nat)
    (h : tables.all (fun t => t.length ≤ laneWords) = true) : (groupTable g tables L i).length ≤ laneWords := by
  unfold groupTable
  rw [List.getD_eq_getElem?_getD]
  cases hk : tables[g.group L i]? with
  | none => simp
  | some t =>
    rw [List.all_eq_true] at h
    have := h t (List.mem_of_getElem? hk)
    simpa using this

/-- Each sample of a field that the strip takes has a rank in its table, and that rank names it back. -/
theorem ranked_at (g : Grouping) (L : Lattice) (t : List (List Nat))
    (h : L.allIdx (fun i s => (rankFrom (groupTable g t L i) s 0).isSome) = true) (i : Nat)
    (hi : i < L.samples.length) : ∃ r, rankFrom (groupTable g t L i) L.samples[i] 0 = some r ∧
      r < (groupTable g t L i).length ∧ (groupTable g t L i).getD r 0 = L.samples[i] := by
  have hs := allIdx_get L _ h i hi
  cases hr : rankFrom (groupTable g t L i) L.samples[i] 0 with
  | none => rw [hr] at hs; cases hs
  | some r =>
    obtain ⟨_, hget⟩ := rankFrom_some _ _ _ _ hr
    rw [Nat.sub_zero] at hget
    refine ⟨r, rfl, (List.getElem?_eq_some_iff.mp hget).1, ?_⟩
    rw [List.getD_eq_getElem?_getD, hget]
    rfl

theorem rankedStrip_valid (g : Grouping) (L : Lattice) (t : List (List Nat)) (R : Lattice) (k : List (List Nat))
    (hv : L.Valid) (h : rankedStrip g L t = some (R, k)) : R.Valid ∧ R.SameExtent L := by
  unfold rankedStrip at h
  split at h
  · cases h
  · rename_i hg
    split at h
    · rename_i hall
      cases h
      have hheld : rankedHeld g L t = true := by simpa using hg
      have hlen : t.all (fun t => t.length ≤ laneWords) = true := by
        simp only [rankedHeld, Bool.and_eq_true] at hheld
        exact hheld.1.2
      refine ⟨mapIdx_valid L _ hv ?_, ⟨rfl, rfl, rfl⟩⟩
      intro i hi
      obtain ⟨r, hr, hlt, _⟩ := ranked_at g L t hall i hi
      have := groupTable_length g t L i hlen
      simp only [hr, Option.getD_some]
      omega
    · cases h

theorem rankedRestore_strip (g : Grouping) (L : Lattice) (t : List (List Nat)) (R : Lattice) (k : List (List Nat))
    (_hv : L.Valid) (h : rankedStrip g L t = some (R, k)) : rankedRestore g R k = some L := by
  unfold rankedStrip at h
  split at h
  · cases h
  · rename_i hg
    split at h
    · rename_i hall
      cases h
      generalize hR : L.mapIdx (fun i s => (rankFrom (groupTable g t L i) s 0).getD 0) = R
      have hext : R.SameExtent L := by subst hR; exact ⟨rfl, rfl, rfl⟩
      obtain ⟨hc, hgr⟩ := g.extent R L hext
      have htab : groupTable g t R = groupTable g t L := by
        funext i
        simp only [groupTable, hgr]
      have hheld : rankedHeld g R t = true := by
        have h0 : rankedHeld g L t = true := by simpa using hg
        have hem : empty R = empty L := by
          obtain ⟨h1, h2, h3⟩ := hext
          simp only [empty, h1, h2, h3]
        unfold rankedHeld at h0 ⊢
        rw [hem, hc]
        exact h0
      have hchk : R.allIdx (fun i r => r < (groupTable g t R i).length) = true := by
        rw [htab]
        subst hR
        apply allIdx_of
        intro i hi
        have hi' : i < L.samples.length := by simpa [mapIdx] using hi
        obtain ⟨r, hr, hlt, _⟩ := ranked_at g L t hall i hi'
        simp only [mapIdx, List.getElem_mapIdx, hr, Option.getD_some]
        exact decide_eq_true hlt
      unfold rankedRestore
      rw [hheld, hchk, htab]
      simp only [Bool.not_true, Bool.false_eq_true, ite_false, ite_true, Option.some.injEq]
      subst hR
      refine ext_samples _ _ ⟨rfl, rfl, rfl⟩ (by simp [mapIdx]) ?_
      intro i ha hb
      obtain ⟨r, hr, _, hval⟩ := ranked_at g L t hall i hb
      simp only [mapIdx, List.getElem_mapIdx, hr, Option.getD_some]
      exact hval
    · cases h

/-- The strip takes each table that the reader reads, where the grouping names a group below its count. -/
theorem rankedRead_strips (g : Grouping) (hlt : ∀ (L : Lattice) (i : Nat), empty L = false → g.group L i < g.count L)
    (L : Lattice) (hv : L.Valid) (t : List (List Nat)) (h : rankedRead g L = some t) :
    ∃ R k, rankedStrip g L t = some (R, k) := by
  unfold rankedRead at h
  split at h
  · cases h
  · rename_i he
    have he' : empty L = false := by simpa using he
    split at h
    · cases h
      have hheld : rankedHeld g L ((List.range (g.count L)).map (tableOf g L)) = true := by
        simp only [rankedHeld, he', Bool.not_false, Bool.true_and, List.length_map, List.length_range,
          beq_self_eq_true, Bool.and_eq_true, List.all_eq_true, List.mem_map, List.mem_range, decide_eq_true_eq]
        refine ⟨?_, ?_⟩
        · rintro _ ⟨s, _, rfl⟩
          exact tableOf_length g L hv s
        · rintro _ ⟨s, _, rfl⟩ x hx
          exact members_lane g L hv s x ((tableOf_mem g L s x).mp hx)
      have hall : L.allIdx (fun i s =>
          (rankFrom (groupTable g ((List.range (g.count L)).map (tableOf g L)) L i) s 0).isSome) = true := by
        apply allIdx_of
        intro i hi
        have htab : groupTable g ((List.range (g.count L)).map (tableOf g L)) L i = tableOf g L (g.group L i) := by
          simp [groupTable, List.getD_eq_getElem?_getD, hlt L i he']
        rw [htab]
        exact rankFrom_isSome _ _ _ ((tableOf_mem g L _ _).mpr (mem_members g L hv i hi))
      exact ⟨_, _, by simp only [rankedStrip, hheld, hall, Bool.not_true, Bool.false_eq_true, ↓reduceIte]; rfl⟩
    · cases h

/-! ## The bands of rows -/

/-- arto's count of the bands: 16, or the count of the rows where that is less. -/
def bandCount (L : Lattice) : Nat := min 16 L.rows

/-- The row `r` lies in the band `r * bands / rows`. -/
def rowBandsOf : Grouping where
  count := bandCount
  group L i := L.row i * bandCount L / L.rows
  extent L M h := by
    obtain ⟨h1, h2, h3⟩ := h
    simp [bandCount, Lattice.row, h2, h3]

/-- `noise_band_row`: the first row of a band, and of the band past the last, the count of the rows. -/
def bandRow (rows bands b : Nat) : Nat := (rows * b + bands - 1) / bands

/-- The rows that the walk of the C visits in the band `b` are the rows whose band is `b`. -/
theorem band_rows (rows bands b r : Nat) (hr : 0 < rows) (hb : 0 < bands) :
    (bandRow rows bands b ≤ r ∧ r < bandRow rows bands (b + 1)) ↔ r * bands / rows = b := by
  unfold bandRow
  have h1 : (rows * b + bands - 1) / bands ≤ r ↔ rows * b ≤ r * bands := by
    rw [← Nat.lt_succ_iff, Nat.div_lt_iff_lt_mul hb, Nat.succ_mul]
    omega
  have h2 : r < (rows * (b + 1) + bands - 1) / bands ↔ r * bands < rows * (b + 1) := by
    rw [Nat.lt_iff_add_one_le, Nat.le_div_iff_mul_le hb, Nat.succ_mul]
    omega
  rw [h1, h2, Nat.div_eq_iff hr, Nat.mul_comm rows b, Nat.mul_comm rows (b + 1), Nat.succ_mul]
  omega

/-- The bands cover the rows from 0 to the last, and so the walks visit each row in one band. -/
theorem band_ends (rows bands : Nat) (hb : 0 < bands) : bandRow rows bands 0 = 0 ∧ bandRow rows bands bands = rows := by
  unfold bandRow
  constructor
  · rw [Nat.mul_zero, Nat.zero_add]
    exact Nat.div_eq_of_lt (by omega)
  · rw [Nat.add_sub_assoc hb, Nat.mul_comm, Nat.mul_add_div hb, Nat.div_eq_of_lt (by omega), Nat.add_zero]

theorem rowBandsOf_lt (L : Lattice) (i : Nat) (h : empty L = false) : rowBandsOf.group L i < rowBandsOf.count L := by
  have hr : 0 < L.rows := by
    simp only [empty, Bool.or_eq_false_iff, beq_eq_false_iff_ne] at h
    omega
  have hb : 0 < bandCount L := by unfold bandCount; omega
  show L.row i * bandCount L / L.rows < bandCount L
  rw [Nat.div_lt_iff_lt_mul hr, Nat.mul_comm]
  exact Nat.mul_lt_mul_of_pos_left (Nat.mod_lt _ hr) hb

/-- `arto_sieve_split_ranks_read` in bands: one band is the whole field, which the ranks of the values take. -/
def bandsRead (L : Lattice) : Option (List (List Nat)) :=
  if 2 ≤ bandCount L then rankedRead rowBandsOf L else none

theorem bandsRead_some (L : Lattice) (t : List (List Nat)) (h : bandsRead L = some t) :
    rankedRead rowBandsOf L = some t := by
  unfold bandsRead at h
  split at h
  · exact h
  · cases h

/-- The gaps of a table from 0 give the table back, and each gap fits in a lane. arto prices these gaps. -/
theorem table_gaps_restore (g : Grouping) (L : Lattice) (hv : L.Valid) (j : Nat) :
    ungapsFrom (gapsFrom (tableOf g L j) 0) 0 = tableOf g L j ∧
      ∀ gap ∈ gapsFrom (tableOf g L j) 0, gap < laneWords :=
  ⟨gaps_restore _ 0 (tableOf_ascending g L j) (fun a _ => Nat.zero_le a),
    gaps_lt _ 0 laneWords (fun a ha => members_lane g L hv j a ((tableOf_mem g L j a).mp ha))⟩

/-- Two rows with two values each, and no value in both. -/
def twoLevels : Lattice := ⟨1, 2, 3, [7, 9, 7, 40, 30, 40]⟩

/-- "the ranks in bands of rows": row 25 of the C catalog. -/
def bandRanks : Formula where
  name := "the ranks in bands of rows"
  places := [25]
  kind := .scale
  shapes := [.scalar]
  Term := List (List Nat)
  read := bandsRead
  strip := rankedStrip rowBandsOf
  restore := rankedRestore rowBandsOf
  strip_valid := rankedStrip_valid rowBandsOf
  restore_strip := rankedRestore_strip rowBandsOf
  read_strips := fun L t hv h => rankedRead_strips rowBandsOf rowBandsOf_lt L hv t (bandsRead_some L t h)
  witness := twoLevels
  witness_valid := by decide
  witness_takes := by decide

/-- The C's own case: a table for each row, and the ranks 0, 1, 0 and 1, 0, 1. -/
example : bandsRead twoLevels = some [[7, 9], [30, 40]] ∧
    (rankedStrip rowBandsOf twoLevels [[7, 9], [30, 40]]).map (·.1.samples) = some [0, 1, 0, 1, 0, 1] := by decide

/-- The bands of 5 rows in 2: the rows 0 to 2, and the rows 3 and 4. -/
example : (List.range 3).map (bandRow 5 2) = [0, 3, 5] := by decide

end NoiseCatalog.Formulas
