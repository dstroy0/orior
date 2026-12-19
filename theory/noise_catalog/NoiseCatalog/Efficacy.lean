import NoiseCatalog.Arto

/-!
# The efficacy of the scale formulas

A formula's efficacy names a measure and a hypothesis, and proves that the strip never raises the measure where the
hypothesis holds. A witness shows the measure falls strictly. The measure here is the sum of the rest's samples, the
magnitude that a coder of the rest meets. It measures the rest alone, since the sieve prices the bytes of the term.
`Arto.sieve_held` gives the sieve's count as the bytes of the kept terms and the rest together.

- `commonStepEfficacy` and `remaindersEfficacy`: each quotient `(s - least) / step` lies at or below its sample.
- `valueRanksEfficacy` and `siteRanksEfficacy`: each rank lies at or below its value, since the table rises strictly
  from 0. A table that rises strictly holds at its place `r` a value of at least `r`.
-/

namespace NoiseCatalog.Formulas

open NoiseCatalog Lattice

/-- The sum of the samples. -/
def total (L : Lattice) : Nat := L.samples.sum

/-- A map that lowers no sample lowers no sum. -/
theorem mapIdx_sum_le (l : List Nat) (f : Nat → Nat → Nat) (h : ∀ i (hi : i < l.length), f i l[i] ≤ l[i]) :
    (l.mapIdx f).sum ≤ l.sum := by
  induction l generalizing f with
  | nil => simp
  | cons a l ih =>
    rw [List.mapIdx_cons, List.sum_cons, List.sum_cons]
    have h0 := h 0 (by simp)
    have ht := ih (fun i => f (i + 1)) (fun i hi => by
      have := h (i + 1) (by simp; omega)
      simpa using this)
    simp only [List.getElem_cons_zero] at h0
    omega

/-- A strip whose map lowers no sample lowers the total. -/
theorem mapIdx_total_le (L : Lattice) (f : Nat → Nat → Nat)
    (h : ∀ i (hi : i < L.samples.length), f i L.samples[i] ≤ L.samples[i]) : total (L.mapIdx f) ≤ total L :=
  mapIdx_sum_le L.samples f h

/-- A list that rises strictly from at least `lo` holds at its place `r` at least `lo + r`. -/
theorem ascending_at (l : List Nat) (lo : Nat) (h : l.Pairwise (· < ·)) (hb : ∀ x ∈ l, lo ≤ x) (r : Nat)
    (hr : r < l.length) : lo + r ≤ l[r] := by
  induction l generalizing lo r with
  | nil => cases hr
  | cons x xs ih =>
    rw [List.pairwise_cons] at h
    cases r with
    | zero => simpa using hb x List.mem_cons_self
    | succ r =>
      simp only [List.getElem_cons_succ]
      have hx := hb x List.mem_cons_self
      have := ih (lo + 1) h.2 (fun y hy => Nat.le_trans (Nat.succ_le_of_lt (Nat.lt_of_le_of_lt hx (h.1 y hy)))
        (Nat.le_refl y)) r (by simpa using hr)
      omega

/-! ## The common step -/

theorem commonStep_lowers (L R : Lattice) (k : Nat × Nat)
    (h : stripRead commonStepRead stepStripL L = some (R, k)) : total R ≤ total L := by
  unfold stripRead at h
  cases hr : commonStepRead L with
  | none => rw [hr] at h; cases h
  | some t =>
    rw [hr] at h
    simp only [Option.bind_some] at h
    unfold stepStripL at h
    split at h
    · cases h
    · split at h
      · cases h
        apply mapIdx_total_le
        intro i _
        exact Nat.le_trans (Nat.mod_le _ _) (Nat.le_trans (Nat.div_le_self _ _) (Nat.sub_le _ _))
      · cases h

/-- The common step never raises the total of the rest. On four samples at 100, 104, 108 and 112, the total falls from
424 to 6. -/
def commonStepEfficacy : Efficacy commonStep where
  measureName := "the sum of the rest's samples"
  measure := total
  Applies := fun L => (commonStepRead L).isSome = true
  applies_strips := fun L hv ha => by
    cases hr : commonStepRead L with
    | none => rw [hr] at ha; cases ha
    | some t =>
      obtain ⟨R, k, hs⟩ := commonStepRead_strips L hv t hr
      exact ⟨R, k, by simp only [commonStep, stripRead, hr, Option.bind_some]; exact hs⟩
  lowers := fun L R k _ _ h => commonStep_lowers L R k h
  witness := stepped
  witness_valid := by decide
  witness_applies := by decide
  witness_falls := ⟨⟨1, 1, 4, [0, 1, 2, 3]⟩, (100, 4), rfl, by decide⟩

/-! ## The step with its remainders -/

theorem remainders_lowers (L R : Lattice) (k : Nat × Nat × List Nat)
    (h : stripRead remaindersRead remainderStripL L = some (R, k)) : total R ≤ total L := by
  unfold stripRead at h
  cases hr : remaindersRead L with
  | none => rw [hr] at h; cases h
  | some t =>
    rw [hr] at h
    simp only [Option.bind_some] at h
    unfold remainderStripL at h
    split at h
    · cases h
    · split at h
      · cases h
        apply mapIdx_total_le
        intro i _
        exact Nat.le_trans (Nat.mod_le _ _) (Nat.le_trans (Nat.div_le_self _ _) (Nat.sub_le _ _))
      · cases h

/-- The step with its remainders never raises the total of the rest. On the mosaic 0, 4, 3 and 7, the greatest site
step is 7, and the total falls from 14 to 1. -/
def remaindersEfficacy : Efficacy stepRemainders where
  measureName := "the sum of the rest's samples"
  measure := total
  Applies := fun L => (remaindersRead L).isSome = true
  applies_strips := fun L hv ha => by
    cases hr : remaindersRead L with
    | none => rw [hr] at ha; cases ha
    | some t =>
      obtain ⟨R, k, hs⟩ := remaindersRead_strips L hv t hr
      exact ⟨R, k, by simp only [stepRemainders, stripRead, hr, Option.bind_some]; exact hs⟩
  lowers := fun L R k _ _ h => remainders_lowers L R k h
  witness := sitesApart
  witness_valid := by decide
  witness_applies := by decide
  witness_falls := ⟨⟨1, 2, 2, [0, 0, 0, 1]⟩, (0, 7, [0, 4, 3, 0]), rfl, by decide⟩

/-! ## The ranks -/

theorem ranks_lowers (side : Nat) (L R : Lattice) (k : Nat × List (List Nat))
    (h : stripRead (ranksRead side) rankStripL L = some (R, k)) : total R ≤ total L := by
  unfold stripRead at h
  cases hr : ranksRead side L with
  | none => rw [hr] at h; cases h
  | some t =>
    rw [hr] at h
    simp only [Option.bind_some] at h
    have ht : t.1 = side ∧ t.2 = (List.range (side * side)).map (siteValues L side) ∧ 0 < side := by
      unfold ranksRead at hr
      by_cases hc : (empty L || !sideHeld side) = true
      · simp only [hc, ↓reduceIte] at hr
        cases hr
      · simp only [hc, Bool.false_eq_true, ↓reduceIte] at hr
        have hne := Bool.eq_false_iff.mpr hc
        simp only [Bool.or_eq_false_iff, Bool.not_eq_false', sideHeld, Bool.or_eq_true, beq_iff_eq] at hne
        by_cases hm : moved ((List.range (side * side)).map (siteValues L side)) = true
        · simp only [hm, ↓reduceIte] at hr
          cases hr
          exact ⟨rfl, rfl, by omega⟩
        · simp only [hm, Bool.false_eq_true, ↓reduceIte] at hr
          cases hr
    obtain ⟨h1, h2, hside⟩ := ht
    unfold rankStripL at h
    split at h
    · cases h
    · split at h
      · rename_i _ hall
        have hR := (Prod.mk.inj (Option.some.inj h)).1
        subst hR
        apply mapIdx_total_le
        intro i hi
        have hs := allIdx_get L _ hall i hi
        have htab : tableAt t.2 t.1 L i = siteValues L side (L.site side i) := by
          rw [h1, h2]
          simp [tableAt, List.getD_eq_getElem?_getD, site_place_lt L side i hside]
        rw [htab] at hs ⊢
        cases hrank : rankFrom (siteValues L side (L.site side i)) L.samples[i] 0 with
        | none => rw [hrank] at hs; cases hs
        | some r =>
          obtain ⟨_, hget⟩ := rankFrom_some _ _ _ _ hrank
          rw [Nat.sub_zero] at hget
          obtain ⟨hlt, heq⟩ := List.getElem?_eq_some_iff.mp hget
          have := ascending_at _ 0 (siteValues_ascending L side _) (fun x _ => Nat.zero_le x) r hlt
          simp only [Option.getD_some]
          omega
      · cases h

/-- The ranks of the values never raise the total of the rest. On 5, 9 and 5, the total falls from 19 to 1. -/
def valueRanksEfficacy : Efficacy valueRanks where
  measureName := "the sum of the rest's samples"
  measure := total
  Applies := fun L => (ranksRead 1 L).isSome = true
  applies_strips := fun L hv ha => by
    cases hr : ranksRead 1 L with
    | none => rw [hr] at ha; cases ha
    | some t =>
      obtain ⟨R, k, hs⟩ := ranksRead_strips 1 L hv t hr
      exact ⟨R, k, by simp only [valueRanks, stripRead, hr, Option.bind_some]; exact hs⟩
  lowers := fun L R k _ _ h => ranks_lowers 1 L R k h
  witness := twoValues
  witness_valid := by decide
  witness_applies := by decide
  witness_falls := ⟨⟨1, 1, 3, [0, 1, 0]⟩, (1, [[5, 9]]), rfl, by decide⟩

/-- The ranks at each site never raise the total of the rest. On one value at each site, the total falls from 27
to 0. -/
def siteRanksEfficacy : Efficacy siteRanks where
  measureName := "the sum of the rest's samples"
  measure := total
  Applies := fun L => (ranksRead 2 L).isSome = true
  applies_strips := fun L hv ha => by
    cases hr : ranksRead 2 L with
    | none => rw [hr] at ha; cases ha
    | some t =>
      obtain ⟨R, k, hs⟩ := ranksRead_strips 2 L hv t hr
      exact ⟨R, k, by simp only [siteRanks, stripRead, hr, Option.bind_some]; exact hs⟩
  lowers := fun L R k _ _ h => ranks_lowers 2 L R k h
  witness := oneEach
  witness_valid := by decide
  witness_applies := by decide
  witness_falls := ⟨⟨1, 2, 2, [0, 0, 0, 0]⟩, (2, [[7], [3], [9], [8]]), rfl, by decide⟩

end NoiseCatalog.Formulas
