import NoiseCatalog.Arto

/-!
# The efficacy of the scale, term and point formulas

A formula's efficacy names a measure and a hypothesis, and proves that the strip never raises the measure where the
hypothesis holds. A witness shows the measure falls strictly. The measure here is the sum of the rest's samples, the
magnitude that a coder of the rest meets. It measures the rest alone, since the sieve prices the bytes of the term.
`Arto.sieve_held` gives the sieve's count as the bytes of the kept terms and the rest together.

- `commonStepEfficacy` and `remaindersEfficacy`: each quotient `(s - least) / step` lies at or below its sample.
- `valueRanksEfficacy` and `siteRanksEfficacy`: each rank lies at or below its value, since the table rises strictly
  from 0. A table that rises strictly holds at its place `r` a value of at least `r`.
- `meanImageEfficacy`, `rowBandsEfficacy`, `columnBandsEfficacy` and `frameLevelsEfficacy`: where the read does not
  wrap, each rest is its sample less a value no larger than the sample (`term_lowers`). The hypothesis `NoWrap` asks
  that each value of the term less the least rest lies at or above 0.
- `outputBandsEfficacy` and `resetPagesEfficacy`: the same for a term of groups, under any pick of the count
  (`group_lowers`). `bandRanksEfficacy`: the ranks of `valueRanksEfficacy` under any grouping (`ranked_lowers`).
- `clips16Efficacy`, `clips8Efficacy` and `impulsesEfficacy`: the span of the rest never widens (`points_lowers`). A
  marked sample becomes its prediction, a neighbor in its own row (`prediction_mem`). Thus each rest is a sample of
  the field. The total can rise here, since a clip at 0 takes its neighbor's value.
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

/-- The ranks under any grouping never raise the total of the rest. -/
theorem ranked_lowers (g : Grouping) (hlt : ∀ (L : Lattice) (i : Nat), empty L = false → g.group L i < g.count L)
    (L R : Lattice) (t k : List (List Nat)) (hr : rankedRead g L = some t) (h : rankedStrip g L t = some (R, k)) :
    total R ≤ total L := by
  have ht : t = (List.range (g.count L)).map (tableOf g L) ∧ empty L = false := by
    unfold rankedRead at hr
    split at hr
    · cases hr
    · rename_i he
      split at hr
      · cases hr
        exact ⟨rfl, by simpa using he⟩
      · cases hr
  obtain ⟨ht, he⟩ := ht
  unfold rankedStrip at h
  split at h
  · cases h
  · split at h
    · rename_i _ hall
      have hR := (Prod.mk.inj (Option.some.inj h)).1
      subst hR
      apply mapIdx_total_le
      intro i hi
      obtain ⟨r, hrank, hltr, hval⟩ := ranked_at g L t hall i hi
      have htab : groupTable g t L i = tableOf g L (g.group L i) := by
        rw [ht]
        simp [groupTable, List.getD_eq_getElem?_getD, hlt L i he]
      rw [hrank, Option.getD_some]
      rw [htab] at hltr hval
      rw [List.getD_eq_getElem?_getD, List.getElem?_eq_getElem hltr, Option.getD_some] at hval
      have := ascending_at _ 0 (tableOf_ascending g L _) (fun x _ => Nat.zero_le x) r hltr
      omega
    · cases h

/-- The ranks in bands of rows: on two rows of two values each, the total falls from 133 to 3. -/
def bandRanksEfficacy : Efficacy bandRanks where
  measureName := "the sum of the rest's samples"
  measure := total
  Applies := fun L => (bandsRead L).isSome = true
  applies_strips := fun L hv ha => by
    cases hr : bandsRead L with
    | none => rw [hr] at ha; cases ha
    | some t =>
      obtain ⟨R, k, hs⟩ := bandRanks.read_strips L t hv hr
      exact ⟨R, k, by simp only [bandRanks, stripRead, hr, Option.bind_some]; exact hs⟩
  lowers := fun L R k _ _ h => by
    simp only [bandRanks, stripRead] at h
    cases hr : bandsRead L with
    | none => rw [hr] at h; cases h
    | some t =>
      rw [hr, Option.bind_some] at h
      exact ranked_lowers rowBandsOf rowBandsOf_lt L R t k (bandsRead_some L t hr) h
  witness := twoLevels
  witness_valid := by decide
  witness_applies := by decide
  witness_falls := ⟨⟨1, 2, 3, [0, 1, 0, 1, 0, 1]⟩, [[7, 9], [30, 40]], rfl, by decide⟩

/-! ## The terms -/

/-- The read of a term does not wrap. The field holds a sample, and each value of the term less the least rest lies at
or above 0. `arto_sieve_term_read` raises each value by the least, and so the rest's least is then 0. -/
def NoWrap (shape : TermShape) (L : Lattice) : Prop :=
  empty L = false ∧
    ∀ i, i < L.size → 0 ≤ ((shapeRead L shape).getD (termIndex L shape i) 0 : Int) +
      lowest L ⟨shape, shapeRead L shape⟩

instance (shape : TermShape) (L : Lattice) : Decidable (NoWrap shape L) := by
  unfold NoWrap
  infer_instance

theorem foldl_min_int_le (l : List Int) (a : Int) : ∀ x ∈ l, l.foldl min a ≤ x := by
  induction l generalizing a with
  | nil => intro x hx; cases hx
  | cons y ys ih =>
    intro x hx
    simp only [List.foldl_cons]
    rcases List.mem_cons.mp hx with rfl | hx
    · have hinit : ∀ (m : List Int) (b : Int), m.foldl min b ≤ b := by
        intro m
        induction m with
        | nil => intro b; exact Int.le_refl b
        | cons z zs ihm => intro b; exact Int.le_trans (ihm (min b z)) (Int.min_le_left b z)
      exact Int.le_trans (hinit ys (min a x)) (Int.min_le_right a x)
    · exact ih (min a y) x hx

/-- The least rest lies at or below each sample less its term. -/
theorem lowest_le (L : Lattice) (t : LaneTerm) (i : Nat) (hi : i < L.size) :
    lowest L t ≤ (sampleAt L i : Int) - (t.at L i : Int) :=
  foldl_min_int_le _ _ _ (List.mem_map.mpr ⟨i, List.mem_range.mpr hi, rfl⟩)

/-- Where the read does not wrap, each rest is its sample less a value no larger than the sample. The total of the
rest thus never rises. -/
theorem term_lowers (shape : TermShape) (L : Lattice) (hv : L.Valid) (ha : NoWrap shape L) (R : Lattice)
    (k : LaneTerm) (h : stripRead (termRead shape) termStrip L = some (R, k)) : total R ≤ total L := by
  obtain ⟨hne, hw⟩ := ha
  unfold stripRead termRead at h
  rw [hne] at h
  simp only [Bool.false_eq_true, ↓reduceIte, Option.bind_some] at h
  unfold termStrip at h
  split at h
  · cases h
    apply mapIdx_total_le
    intro i hi
    have hsz : i < L.size := by rw [← hv.1]; exact hi
    have hs : L.samples[i] < laneWords := hv.2 _ (List.getElem_mem hi)
    have hsa : sampleAt L i = L.samples[i] := by
      unfold sampleAt
      rw [List.getD_eq_getElem?_getD, List.getElem?_eq_getElem hi, Option.getD_some]
    have hlow := lowest_le L ⟨shape, shapeRead L shape⟩ i hsz
    have hwi := hw i hsz
    simp only [LaneTerm.at] at hlow ⊢
    rw [hsa] at hlow
    rw [List.getD_eq_getElem?_getD, List.getElem?_map]
    rw [List.getD_eq_getElem?_getD] at hlow hwi
    cases hvi : (shapeRead L shape)[termIndex L shape i]? with
    | none =>
      simp only [Option.map_none, Option.getD_none]
      unfold laneSub laneWords at *
      omega
    | some v =>
      rw [hvi] at hlow hwi
      simp only [Option.map_some, Option.getD_some] at hlow hwi ⊢
      unfold laneSub laneAdd laneOf laneWords at *
      omega
  · cases h

/-! ## The terms of groups -/

/-- The read of a term of groups does not wrap, as `NoWrap` says it of a page or a depth. -/
def GroupNoWrap (of : List Nat → Nat) (g : Grouping) (L : Lattice) : Prop :=
  empty L = false ∧
    ∀ i, i < L.size → 0 ≤ ((groupValues of g L).getD (g.group L i) 0 : Int) + groupLeast g L (groupValues of g L)

instance (of : List Nat → Nat) (g : Grouping) (L : Lattice) : Decidable (GroupNoWrap of g L) := by
  unfold GroupNoWrap
  infer_instance

/-- Where the read does not wrap, the total of the rest never rises, for any value of a group and any grouping. -/
theorem group_lowers (of : List Nat → Nat) (g : Grouping) (L : Lattice) (hv : L.Valid) (ha : GroupNoWrap of g L)
    (R : Lattice) (u k : List Nat) (hr : groupRead of g L = some u) (h : groupStrip g L u = some (R, k)) :
    total R ≤ total L := by
  obtain ⟨hne, hw⟩ := ha
  unfold groupRead at hr
  rw [hne] at hr
  simp only [Bool.false_eq_true, ↓reduceIte, Option.some.injEq] at hr
  subst hr
  unfold groupStrip at h
  split at h
  · cases h
    apply mapIdx_total_le
    intro i hi
    have hsz : i < L.size := by rw [← hv.1]; exact hi
    have hs : L.samples[i] < laneWords := hv.2 _ (List.getElem_mem hi)
    have hsa : sampleAt L i = L.samples[i] := by
      unfold sampleAt
      rw [List.getD_eq_getElem?_getD, List.getElem?_eq_getElem hi, Option.getD_some]
    have hlow : groupLeast g L (groupValues of g L) ≤
        (sampleAt L i : Int) - ((groupValues of g L).getD (g.group L i) 0 : Int) :=
      foldl_min_int_le _ _ _ (List.mem_map.mpr ⟨i, List.mem_range.mpr hsz, rfl⟩)
    have hwi := hw i hsz
    rw [hsa] at hlow
    dsimp only
    rw [List.getD_eq_getElem?_getD, List.getElem?_map]
    rw [List.getD_eq_getElem?_getD] at hlow hwi
    cases hvi : (groupValues of g L)[g.group L i]? with
    | none =>
      simp only [Option.map_none, Option.getD_none]
      unfold laneSub laneWords at *
      omega
    | some v =>
      rw [hvi] at hlow hwi
      simp only [Option.map_some, Option.getD_some] at hlow hwi ⊢
      unfold laneSub laneAdd laneOf laneWords at *
      omega
  · cases h

/-- What the hypothesis of a split asks: the reader offers the count that the pick gives, and its read does not wrap. -/
def SplitApplies (s : Split) (of : List Nat → Nat) (pick : Lattice → Nat) (L : Lattice) : Prop :=
  s.offered (s.taken pick L) L = true ∧ GroupNoWrap of (s.grouping (s.taken pick L)) L

theorem split_applies_strips (s : Split) (of : List Nat → Nat) (pick : Lattice → Nat) (L : Lattice)
    (ha : SplitApplies s of pick L) : ∃ R k, stripRead (splitRead s of pick) (splitStrip s) L = some (R, k) := by
  have hr : ∃ t, splitRead s of pick L = some t := by
    simp [splitRead, ha.1, groupRead, ha.2.1]
  obtain ⟨t, hr⟩ := hr
  obtain ⟨R, k, hs⟩ := splitRead_strips s of pick L t hr
  exact ⟨R, k, by rw [stripRead, hr, Option.bind_some, hs]⟩

theorem split_lowers (s : Split) (of : List Nat → Nat) (pick : Lattice → Nat) (L R : Lattice) (k : Nat × List Nat)
    (hv : L.Valid) (ha : SplitApplies s of pick L)
    (h : stripRead (splitRead s of pick) (splitStrip s) L = some (R, k)) : total R ≤ total L := by
  cases hr : splitRead s of pick L with
  | none => rw [stripRead, hr] at h; cases h
  | some t =>
    rw [stripRead, hr, Option.bind_some] at h
    unfold splitRead at hr
    rw [ha.1] at hr
    obtain ⟨u, hu, rfl⟩ := Option.map_eq_some_iff.mp hr
    exact group_lowers of _ L hv ha.2 R u k.2 hu (splitStrip_some s L _ R k h).2.2

/-- Two picks that agree on a field read one term there. -/
theorem splitRead_pick (s : Split) (of : List Nat → Nat) (p q : Lattice → Nat) (L : Lattice) (h : p L = q L) :
    splitRead s of p L = splitRead s of q L := by
  unfold splitRead Split.taken
  rw [h]

/-- One row of two outputs of 16 columns, the first at 5 and the second at 9. -/
def twoLevelRow : Lattice := ⟨1, 1, 32, List.replicate 16 5 ++ List.replicate 16 9⟩

/-- The row bands of each output, under any pick. With two outputs the total of `twoLevelRow` falls from 224 to 0. -/
def outputBandsEfficacy (pick : Lattice → Nat) (h : pick twoLevelRow = 2) : Efficacy (outputBands pick) where
  measureName := "the sum of the rest's samples"
  measure := total
  Applies := SplitApplies outputSplit median pick
  applies_strips := fun L _ ha => split_applies_strips _ _ pick L ha
  lowers := fun L R k hv ha hs => split_lowers _ _ pick L R k hv ha hs
  witness := twoLevelRow
  witness_valid := by decide
  witness_applies := by
    unfold SplitApplies Split.taken
    rw [h]
    decide +kernel
  witness_falls := by
    have key : splitRead outputSplit median (fun _ => 2) twoLevelRow = some (2, [5, 9]) ∧
        splitStrip outputSplit twoLevelRow (2, [5, 9]) = some (⟨1, 1, 32, List.replicate 32 0⟩, (2, [5, 9])) := by
      decide +kernel
    refine ⟨⟨1, 1, 32, List.replicate 32 0⟩, (2, [5, 9]), ?_, by decide⟩
    show (splitRead outputSplit median pick twoLevelRow).bind (splitStrip outputSplit twoLevelRow) = _
    rw [splitRead_pick outputSplit median pick (fun _ => 2) twoLevelRow h, key.1]
    exact key.2

/-- The image of each integration, under any pick. On `twoResets` the total falls from 122 to 0. -/
def resetPagesEfficacy (pick : Lattice → Nat) (h : pick twoResets = 2) : Efficacy (resetPages pick) where
  measureName := "the sum of the rest's samples"
  measure := total
  Applies := SplitApplies integrationSplit rounded pick
  applies_strips := fun L _ ha => split_applies_strips _ _ pick L ha
  lowers := fun L R k hv ha hs => split_lowers _ _ pick L R k hv ha hs
  witness := twoResets
  witness_valid := by decide
  witness_applies := by
    unfold SplitApplies Split.taken
    rw [h]
    decide +kernel
  witness_falls := by
    have key : splitRead integrationSplit rounded (fun _ => 2) twoResets = some (2, [10, 20, 14, 17]) ∧
        splitStrip integrationSplit twoResets (2, [10, 20, 14, 17]) =
          some (⟨4, 1, 2, List.replicate 8 0⟩, (2, [10, 20, 14, 17])) := by
      decide +kernel
    refine ⟨⟨4, 1, 2, List.replicate 8 0⟩, (2, [10, 20, 14, 17]), ?_, by decide⟩
    show (splitRead integrationSplit rounded pick twoResets).bind (splitStrip integrationSplit twoResets) = _
    rw [splitRead_pick integrationSplit rounded pick (fun _ => 2) twoResets h, key.1]
    exact key.2

/-- The efficacy of a term formula, with a field where the hypothesis holds and the total falls. -/
def termEfficacy (name : String) (places : List Nat) (shapes : List Shape) (shape : TermShape) (w : Lattice)
    (hw : w.Valid) (ht : takes (termRead shape) termStrip w = true) (x : Lattice) (hx : x.Valid)
    (hxa : NoWrap shape x)
    (hfall : ∃ R k, stripRead (termRead shape) termStrip x = some (R, k) ∧ total R < total x) :
    Efficacy (termFormula name places shapes shape w hw ht) where
  measureName := "the sum of the rest's samples"
  measure := total
  Applies := NoWrap shape
  applies_strips := fun L _ ha => by
    show ∃ R k, stripRead (termRead shape) termStrip L = some (R, k)
    have hne := ha.1
    have hr : termRead shape L = some ⟨shape, (shapeRead L shape).map (fun v => laneAdd v (laneOf (lowest L
        ⟨shape, shapeRead L shape⟩)))⟩ := by
      unfold termRead
      rw [hne]
      rfl
    obtain ⟨R, k, hs⟩ := termRead_strips shape L _ hr
    exact ⟨R, k, by unfold stripRead; rw [hr, Option.bind_some]; exact hs⟩
  lowers := fun L R k hv ha h => term_lowers shape L hv ha R k h
  witness := x
  witness_valid := hx
  witness_applies := hxa
  witness_falls := hfall

/-- The mean image never raises the total where its read does not wrap. On `twoFrames` the total falls from 64 to 4. -/
def meanImageEfficacy : Efficacy meanImage :=
  termEfficacy _ _ _ .page _ _ _ twoFrames (by decide) (by decide)
    ⟨⟨2, 1, 2, [0, 0, 2, 2]⟩, ⟨.page, [10, 20]⟩, rfl, by decide⟩

/-- The row bands: on `bands` the total falls from 28 to 4. -/
def rowBandsEfficacy : Efficacy rowBands :=
  termEfficacy _ _ _ (.depth .row) _ _ _ bands (by decide) (by decide)
    ⟨⟨1, 2, 2, [0, 2, 0, 2]⟩, ⟨.depth .row, [3, 9]⟩, rfl, by decide⟩

/-- The column bands: on `bands` the total falls from 28 to 12. -/
def columnBandsEfficacy : Efficacy columnBands :=
  termEfficacy _ _ _ (.depth .column) _ _ _ bands (by decide) (by decide)
    ⟨⟨1, 2, 2, [0, 0, 6, 6]⟩, ⟨.depth .column, [3, 5]⟩, rfl, by decide⟩

/-- The level of each frame: on `twoFrames` the total falls from 64 to 20. -/
def frameLevelsEfficacy : Efficacy frameLevels :=
  termEfficacy _ _ _ .scalar _ _ _ twoFrames (by decide) (by decide)
    ⟨⟨2, 1, 2, [0, 10, 0, 10]⟩, ⟨.scalar, [10, 12]⟩, rfl, by decide⟩

/-! ## The points -/

/-- The greatest sample, from 0. -/
def hiOf (L : Lattice) : Nat := L.samples.foldl max 0

/-- The least sample, from the top of the lane. -/
def loOf (L : Lattice) : Nat := L.samples.foldl min 65535

/-- The span of the samples: the reach of the values that a coder of the rest meets. -/
def span (L : Lattice) : Nat := hiOf L - loOf L

theorem foldl_max_init (l : List Nat) (a : Nat) : a ≤ l.foldl max a := by
  induction l generalizing a with
  | nil => exact Nat.le_refl a
  | cons x xs ih => exact Nat.le_trans (Nat.le_max_left a x) (ih (max a x))

theorem foldl_max_ge (l : List Nat) (a : Nat) : ∀ x ∈ l, x ≤ l.foldl max a := by
  induction l generalizing a with
  | nil => intro x hx; cases hx
  | cons y ys ih =>
    intro x hx
    rcases List.mem_cons.mp hx with rfl | hx
    · exact Nat.le_trans (Nat.le_max_right a x) (foldl_max_init ys (max a x))
    · exact ih (max a y) x hx

theorem foldl_max_le (l : List Nat) (a B : Nat) (ha : a ≤ B) (h : ∀ x ∈ l, x ≤ B) : l.foldl max a ≤ B := by
  induction l generalizing a with
  | nil => exact ha
  | cons y ys ih =>
    exact ih (max a y) (Nat.max_le.mpr ⟨ha, h y (by simp)⟩) (fun x hx => h x (by simp [hx]))

theorem foldl_min_ge (l : List Nat) (a B : Nat) (ha : B ≤ a) (h : ∀ x ∈ l, B ≤ x) : B ≤ l.foldl min a := by
  induction l generalizing a with
  | nil => exact ha
  | cons y ys ih =>
    exact ih (min a y) (Nat.le_min.mpr ⟨ha, h y (by simp)⟩) (fun x hx => h x (by simp [hx]))

/-- A lattice whose samples are each a sample of `L` spans no more than `L`. -/
theorem span_le (L R : Lattice) (h : ∀ x ∈ R.samples, x ∈ L.samples) : span R ≤ span L := by
  have hhi : hiOf R ≤ hiOf L :=
    foldl_max_le R.samples 0 (hiOf L) (Nat.zero_le _) (fun x hx => foldl_max_ge L.samples 0 x (h x hx))
  have hlo : loOf L ≤ loOf R :=
    foldl_min_ge R.samples 65535 (loOf L) (foldl_min_le_init L.samples 65535)
      (fun x hx => foldl_min_le L.samples 65535 x (h x hx))
  unfold span
  omega

/-- The sample at an index of the field lies among its samples. -/
theorem sampleAt_mem (L : Lattice) (hv : L.Valid) (j : Nat) (hj : j < L.size) : sampleAt L j ∈ L.samples := by
  have hj' : j < L.samples.length := by rw [hv.1]; exact hj
  unfold sampleAt
  rw [List.getD_eq_getElem?_getD, List.getElem?_eq_getElem hj', Option.getD_some]
  exact List.getElem_mem hj'

/-- A sample of the row of `i`: its column lies inside the row. Its index thus lies inside the field. -/
theorem lineAt_mem (L : Lattice) (hv : L.Valid) (i k : Nat) (hi : i < L.size) (hk : k < L.columns) :
    lineAt L i k ∈ L.samples := by
  apply sampleAt_mem L hv
  have hsz : L.size = L.columns * (L.frames * L.rows) := by
    unfold size
    rw [Nat.mul_comm]
  have hq : i / L.columns < L.frames * L.rows := Nat.div_lt_of_lt_mul (by rw [← hsz]; exact hi)
  have h1 : (i / L.columns + 1) * L.columns ≤ L.frames * L.rows * L.columns := Nat.mul_le_mul_right _ hq
  have h2 : (i / L.columns + 1) * L.columns = i / L.columns * L.columns + L.columns := Nat.succ_mul _ _
  unfold size
  omega

/-- The prediction is a sample of the field: a neighbor in the row, or the sample itself in a row of one column. -/
theorem prediction_mem (L : Lattice) (hv : L.Valid) (i : Nat) (hi : i < L.size) : prediction L i ∈ L.samples := by
  have hc : 0 < L.columns := by
    unfold size at hi
    rcases Nat.eq_zero_or_pos L.columns with h | h
    · rw [h, Nat.mul_zero] at hi
      omega
    · exact h
  have hcol : L.column i < L.columns := Nat.mod_lt _ hc
  unfold prediction
  simp only
  split
  · exact lineAt_mem L hv i 0 hi hc
  · split
    · exact lineAt_mem L hv i 1 hi (by omega)
    · split
      · exact lineAt_mem L hv i _ hi (by omega)
      · split
        · exact lineAt_mem L hv i _ hi (by omega)
        · exact lineAt_mem L hv i _ hi (by omega)

/-- The points at one address: the reader's point there, or none. -/
theorem pointSum_from (L : Lattice) (marked : Nat → Bool) (i : Nat) (l : List Nat) (hl : l.Nodup) :
    (((l.filterMap (fun j => if marked j then some (pointAt L j) else none)).filter
      (fun p => p.address L == i)).map (·.value)).sum =
      if i ∈ l ∧ marked i = true then (pointAt L i).value else 0 := by
  induction l with
  | nil => simp
  | cons j t ih =>
    obtain ⟨hjt, ht⟩ := List.nodup_cons.mp hl
    rw [List.filterMap_cons]
    by_cases hm : marked j = true
    · simp only [hm, ↓reduceIte, List.filter_cons, pointAt_address]
      by_cases hji : j = i
      · subst hji
        simp only [beq_self_eq_true, ↓reduceIte, List.map_cons, List.sum_cons, ih ht, List.mem_cons, true_or,
          hjt, false_and, hm, and_self]
        omega
      · have hb : (j == i) = false := by simpa using hji
        simp only [hb, Bool.false_eq_true, ↓reduceIte, ih ht, List.mem_cons]
        by_cases hit : i ∈ t <;> simp [hit, Ne.symm hji]
    · have hm' : marked j = false := by simpa using hm
      simp only [hm', Bool.false_eq_true, ↓reduceIte, ih ht, List.mem_cons]
      by_cases hji : i = j
      · subst hji
        simp [hjt, hm']
      · simp [hji]

theorem pointSum_pointsOf (L : Lattice) (marked : Nat → Bool) (i : Nat) :
    pointSum L (pointsOf L marked) i = if i < L.size ∧ marked i = true then (pointAt L i).value else 0 := by
  unfold pointSum pointsOf
  rw [pointSum_from L marked i _ List.nodup_range]
  simp only [List.mem_range]

/-- The rest of a strip of the reader's own points holds samples of the field alone. A marked sample becomes its
prediction, and the rest keep their values. -/
theorem points_rest_mem (L : Lattice) (hv : L.Valid) (marked : Nat → Bool) :
    ∀ x ∈ (subAt L (pointSum L (pointsOf L marked))).samples, x ∈ L.samples := by
  intro x hx
  obtain ⟨i, hi, rfl⟩ := List.getElem_of_mem hx
  have hil : i < L.samples.length := by simpa [subAt, mapIdx] using hi
  have hsz : i < L.size := by rw [← hv.1]; exact hil
  have hs : L.samples[i] < laneWords := hv.2 _ (List.getElem_mem hil)
  have hsa : sampleAt L i = L.samples[i] := by
    unfold sampleAt
    rw [List.getD_eq_getElem?_getD, List.getElem?_eq_getElem hil, Option.getD_some]
  simp only [subAt, mapIdx, List.getElem_mapIdx]
  rw [pointSum_pointsOf]
  by_cases hm : marked i = true
  · simp only [hsz, hm, and_self, ↓reduceIte, pointAt]
    have hp := prediction_mem L hv i hsz
    have hpl : prediction L i < laneWords := hv.2 _ hp
    rw [hsa]
    have : laneSub L.samples[i] (laneSub L.samples[i] (prediction L i)) = prediction L i := by
      unfold laneSub laneWords at *
      omega
    rw [this]
    exact hp
  · have hm' : marked i = false := by simpa using hm
    simp only [hm', Bool.false_eq_true, and_false, ↓reduceIte]
    have : laneSub L.samples[i] 0 = L.samples[i] := by
      unfold laneSub laneWords at *
      omega
    rw [this]
    exact List.getElem_mem hil

/-- A strip of the reader's own points never widens the span. -/
theorem points_lowers (L : Lattice) (hv : L.Valid) (marked : Nat → Bool) (R : Lattice) (k : List CPoint)
    (h : (offered L (pointsOf L marked)).bind (pointStrip L) = some (R, k)) : span R ≤ span L := by
  unfold offered at h
  split at h
  · cases h
  · simp only [Option.bind_some] at h
    unfold pointStrip at h
    split at h
    · cases h
      exact span_le L _ (points_rest_mem L hv marked)
    · cases h

theorem clips_lowers (top : Nat) (L : Lattice) (hv : L.Valid) (R : Lattice) (k : List CPoint)
    (h : stripRead (clipsRead top) pointStrip L = some (R, k)) : span R ≤ span L := by
  unfold stripRead clipsRead at h
  split at h
  · cases h
  · exact points_lowers L hv _ R k h

theorem impulses_lowers (L : Lattice) (hv : L.Valid) (R : Lattice) (k : List CPoint)
    (h : stripRead impulsesRead pointStrip L = some (R, k)) : span R ≤ span L := by
  unfold stripRead impulsesRead at h
  split at h
  · cases h
  · exact points_lowers L hv _ R k h

/-- The efficacy of a clips formula: the span of the rest never widens. -/
def clipsEfficacy (top : Nat) (w : Lattice) (hw : w.Valid) (ht : takes (clipsRead top) pointStrip w = true)
    (x : Lattice) (hx : x.Valid) (hxa : (clipsRead top x).isSome = true)
    (hfall : ∃ R k, stripRead (clipsRead top) pointStrip x = some (R, k) ∧ span R < span x) :
    Efficacy (clipsFormula top w hw ht) where
  measureName := "the span of the rest's samples"
  measure := span
  Applies := fun L => (clipsRead top L).isSome = true
  applies_strips := fun L _ ha => by
    show ∃ R k, stripRead (clipsRead top) pointStrip L = some (R, k)
    cases hr : clipsRead top L with
    | none => rw [hr] at ha; cases ha
    | some ps =>
      obtain ⟨R, k, hs⟩ := clipsRead_strips top L ps hr
      exact ⟨R, k, by unfold stripRead; rw [hr, Option.bind_some]; exact hs⟩
  lowers := fun L R k hv _ h => clips_lowers top L hv R k h
  witness := x
  witness_valid := hx
  witness_applies := hxa
  witness_falls := hfall

/-- The clips at 65,535 and 0: the clip at 0 takes its neighbor's 7, and the span falls from 9 to 2. -/
def clips16Efficacy : Efficacy clips16 :=
  clipsEfficacy 65535 _ _ _ clippedRow (by decide) (by decide)
    ⟨⟨1, 1, 3, [7, 7, 9]⟩, [⟨0, 0, 0, 65529⟩], rfl, by decide⟩

/-- The clips at 255 and 0: the clip at 255 takes its neighbor's 7, and the span falls from 248 to 2. -/
def clips8Efficacy : Efficacy clips8 :=
  clipsEfficacy 255 _ _ _ clippedTop (by decide) (by decide)
    ⟨⟨1, 1, 3, [7, 7, 9]⟩, [⟨0, 0, 0, 248⟩], rfl, by decide⟩

/-- The impulses: the spike takes its neighbor's 10, and the span falls from 80 to 0. -/
def impulsesEfficacy : Efficacy impulses where
  measureName := "the span of the rest's samples"
  measure := span
  Applies := fun L => (impulsesRead L).isSome = true
  applies_strips := fun L _ ha => by
    show ∃ R k, stripRead impulsesRead pointStrip L = some (R, k)
    cases hr : impulsesRead L with
    | none => rw [hr] at ha; cases ha
    | some ps =>
      obtain ⟨R, k, hs⟩ := impulsesRead_strips L ps hr
      exact ⟨R, k, by unfold stripRead; rw [hr, Option.bind_some]; exact hs⟩
  lowers := fun L R k hv _ h => impulses_lowers L hv R k h
  witness := spike
  witness_valid := by decide
  witness_applies := by decide
  witness_falls := ⟨⟨1, 1, 5, [10, 10, 10, 10, 10]⟩, [⟨0, 0, 4, 80⟩], rfl, by decide⟩

end NoiseCatalog.Formulas
