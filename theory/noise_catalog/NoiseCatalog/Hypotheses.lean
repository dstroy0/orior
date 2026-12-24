import NoiseCatalog.Efficacy
import NoiseCatalog.Formulas.Causal

/-!
# The noise catalog, the tests of the hypotheses

Each theorem of `Formula.lean`, `Integrated.lean`, `Arto.lean`, `Efficacy.lean` and the formulas holds under its
hypotheses. This file tests those hypotheses in three ways, as `LocusCarcerum.Hypotheses` tests mmgr's.

* The facts of the build. A hypothesis on a width, a side or a count is a fact that the C fixes at compile time. Each
  test here takes the formula of the C at each value it can take, and shows the hypothesis holds there.

* The catalog. Each reader names the categories of `noise_catalog_rows` that it reads. Each test here shows that the
  categories exist, and that each names the reader's kind of strip and shape. No reader claims a drawn category.
  A reader that claimed a drawn category would claim to code the floor below its bound.

* The witnesses. Each test here gives a field where all the hypotheses of a theorem hold at once. So no theorem holds
  only because no field meets its hypotheses.

A formula that joins the catalog joins `Arto.readers`, and the tests below then check it with no new proof. Its own
witness and its efficacy's witness are fields of its structures, and `formulas_witnessed` collects them.
-/

namespace NoiseCatalog.Hypotheses

open NoiseCatalog NoiseCatalog.Formulas NoiseCatalog.Arto Lattice

/-! ## The facts of the build -/

/-- `NOISE_LANE_VALUES` and `NOISE_SITE_VALUES`: the words of 16 bits. -/
theorem lane_words : laneWords = 2 ^ 16 ∧ laneWords = 65536 := by decide

/-- `noise_side_held` takes the sides 1 and 2 alone, and `NOISE_MOSAIC_SITES_MOST` is the square of the greatest. -/
theorem sides_held (s : Nat) : sideHeld s = true ↔ s = 1 ∨ s = 2 := by
  simp [sideHeld]

theorem sites_most : 2 * 2 = 4 := by decide

/-- arto's top: 255 for a parent of one byte an element, 65,535 for one of two. Each is the greatest word of its width,
and each lies in the lane. -/
theorem tops : ∀ b ∈ [1, 2], 2 ^ (8 * b) - 1 < laneWords := by decide

/-- The sums of the restores of the step and the remainders at the greatest words. Neither passes `unsigned int`. -/
theorem restores_at_most : 65535 + 65535 * 65535 < 2 ^ 32 ∧ 65535 + 65535 * 65535 + 65535 = 2 ^ 32 - 1 := by decide

/-- The words of a gap at the greatest gap of 48 bits give it back. At 2^48 they give 0, and so
`priced_restore` needs its hypothesis on the size of the field. -/
theorem gaps_at_most : join48 (split48 (2 ^ 48 - 1)) = 2 ^ 48 - 1 ∧ join48 (split48 (2 ^ 48)) = 0 := by decide

/-- The ranks of the quartiles: the first at or below the third, and the third at or below the count of samples. So
the census reaches each rank. -/
theorem quartile_ranks (n : Nat) (hn : 0 < n) : firstRank n ≤ thirdRank n ∧ thirdRank n ≤ n := by
  unfold firstRank thirdRank
  omega

/-- The room holds at least one point on each field. -/
theorem room_pos (L : Lattice) : 0 < room L := by
  unfold room
  omega

/-! ## The catalog -/

/-- A reader names the category at `p` rightly: the category exists, and it names the reader's kind of strip and one of
its shapes. -/
def namesRightly (f : Formula) (p : Nat) : Bool :=
  match catalog[p]? with
  | some c => c.strip == f.kind && f.shapes.contains c.shape
  | none => false

/-- Each reader of arto names its categories rightly, at each width of the parent. -/
theorem readers_match_catalog : ∀ (wide : Bool) (picks : Picks),
    (readers wide picks).all (fun f => f.places.all (namesRightly f)) = true := by
  intro wide picks
  cases wide <;> rfl

/-- No reader of arto claims a drawn category: none strips the floor. -/
theorem readers_not_drawn : ∀ (wide : Bool) (picks : Picks),
    (readers wide picks).all (fun f => f.kind != .drawn) = true := by
  intro wide picks
  cases wide <;> rfl

/-- The places of the categories with a term that no reader reads yet, as `arto_sieve_unread` lists them. -/
def unread (wide : Bool) : List Nat :=
  (List.range catalog.length).filter (fun p =>
    (catalog[p]?.map (·.shape)) != some .none && !((readers wide).any (fun f => f.places.contains p)))

/-- The formulas that have their proofs and no reader in arto yet. -/
def proposed : List Formula := [columnParity, persistence, chargeTrail]

/-- Each proposed formula names its categories rightly, and arto reads none of them. -/
theorem proposed_match_catalog :
    proposed.all (fun f => f.places.all (namesRightly f)) = true ∧
      ∀ wide : Bool, proposed.all (fun f => f.places.all (unread wide).contains) = true :=
  ⟨by decide, fun wide => by cases wide <;> decide⟩

/-- Each proposed formula has a field that its reader reads, its strip changes, and its restore gives back. -/
theorem proposed_witnessed : ∀ f ∈ proposed,
    ∃ R k, stripRead f.read f.strip f.witness = some (R, k) ∧ R ≠ f.witness ∧ f.restore R k = some f.witness :=
  fun f _ => f.witness_restores

/-- The open work of the catalog: 11 categories with a term and no reader. -/
theorem unread_places : ∀ wide : Bool, unread wide = [9, 13, 15, 18, 19, 20, 27, 30, 38, 40, 41] := by
  intro wide
  cases wide <;> decide

theorem unread_names : [9, 13, 15, 18, 19, 20, 27, 30, 38, 40, 41].map (fun p => names.getD p "") =
    ["shared light scale", "quantum efficiency", "optical crosstalk", "PRNU", "hot pixels", "dust",
      "mitosis or lysis bump", "random telegraph noise", "alternating column noise", "persistence", "charge transfer trail"] := by decide

/-! ## The witnesses of the formulas -/

/-- Each reader of arto has a field that its reader reads, its strip changes, and its restore gives back. -/
theorem formulas_witnessed : ∀ (wide : Bool) (picks : Picks), ∀ f ∈ readers wide picks,
    ∃ R k, stripRead f.read f.strip f.witness = some (R, k) ∧ R ≠ f.witness ∧ f.restore R k = some f.witness :=
  fun _ _ f _ => f.witness_restores

/-- Each efficacy has a field where its hypothesis holds and its measure falls strictly. -/
theorem efficacy_witnessed :
    (∃ R k, stripRead commonStep.read commonStep.strip stepped = some (R, k) ∧ total R < total stepped) ∧
      (∃ R k, stripRead stepRemainders.read stepRemainders.strip sitesApart = some (R, k) ∧
        total R < total sitesApart) ∧
      (∃ R k, stripRead valueRanks.read valueRanks.strip twoValues = some (R, k) ∧ total R < total twoValues) ∧
      (∃ R k, stripRead siteRanks.read siteRanks.strip oneEach = some (R, k) ∧ total R < total oneEach) ∧
      (∃ R k, stripRead meanImage.read meanImage.strip twoFrames = some (R, k) ∧ total R < total twoFrames) ∧
      (∃ R k, stripRead rowBands.read rowBands.strip bands = some (R, k) ∧ total R < total bands) ∧
      (∃ R k, stripRead columnBands.read columnBands.strip bands = some (R, k) ∧ total R < total bands) ∧
      (∃ R k, stripRead frameLevels.read frameLevels.strip twoFrames = some (R, k) ∧ total R < total twoFrames) ∧
      (∃ R k, stripRead clips16.read clips16.strip clippedRow = some (R, k) ∧ span R < span clippedRow) ∧
      (∃ R k, stripRead clips8.read clips8.strip clippedTop = some (R, k) ∧ span R < span clippedTop) ∧
      (∃ R k, stripRead impulses.read impulses.strip spike = some (R, k) ∧ span R < span spike) ∧
      (∃ R k, stripRead bandRanks.read bandRanks.strip twoLevels = some (R, k) ∧ total R < total twoLevels) ∧
      (∃ R k, stripRead (outputBands fun _ => 2).read (outputBands fun _ => 2).strip twoLevelRow = some (R, k) ∧
        total R < total twoLevelRow) ∧
      (∃ R k, stripRead (resetPages fun _ => 2).read (resetPages fun _ => 2).strip twoResets = some (R, k) ∧
        total R < total twoResets) :=
  ⟨commonStepEfficacy.witness_falls, remaindersEfficacy.witness_falls, valueRanksEfficacy.witness_falls,
    siteRanksEfficacy.witness_falls, meanImageEfficacy.witness_falls, rowBandsEfficacy.witness_falls,
    columnBandsEfficacy.witness_falls, frameLevelsEfficacy.witness_falls, clips16Efficacy.witness_falls,
    clips8Efficacy.witness_falls, impulsesEfficacy.witness_falls,
    bandRanksEfficacy.witness_falls, (outputBandsEfficacy (fun _ => 2) rfl).witness_falls,
    (resetPagesEfficacy (fun _ => 2) rfl).witness_falls⟩

/-! ## The witnesses of arto's sieve -/

/-- Two frames of one row of four samples, the same in each frame. -/
def twoRows : Lattice := ⟨2, 1, 4, [10, 20, 30, 40, 10, 20, 30, 40]⟩

/-- A term's crystal costs one byte, and the rest costs the sum of its samples. -/
def ownOne : Own := fun _ _ => 1

/-- The run of `arto -N` on `twoRows` from the count of its sum, 200. -/
def twoRowsRun : Sieve := Arto.sieve ownOne total twoRows 200 false (readers true)

/-- The hypotheses of `sieve_restores` and `sieve_held` hold on `twoRows`. Eight readers read a term, and each
pays alone. The first pass orders them by their counts alone, and a tie keeps the order of `arto_sieve_readers[]`.
The mean image and the column bands tie at 1, and the sites and the remainders at 5. The step and the ranks tie at
13, and the row bands and the level of each frame at 121. The second pass keeps the mean image alone, and the rest is 0 at each sample.

The count falls from 200 to 1, the one byte of the mean image plus the rest's 0. The restore gives `twoRows`
back. -/
theorem sieve_witness :
    twoRows.Valid ∧
      (order (alone ownOne total twoRows 200) (admits (alone ownOne total twoRows 200) 200 twoRows false)
          (readers true)).map (·.name) =
        ["the mean image", "the column bands", "the ranks at each site of the mosaic", "the step with its remainders",
          "the common step", "the ranks of the values", "the row bands", "the level of each frame"] ∧
      twoRowsRun.kept.map (·.f.name) = ["the mean image"] ∧ twoRowsRun.held = 1 ∧
      twoRowsRun.field.samples = [0, 0, 0, 0, 0, 0, 0, 0] ∧
      restoreKept twoRowsRun.kept twoRowsRun.field = some twoRows := by
  decide

/-- The count of `twoRowsRun` is the kept term and the rest, as `sieve_held` states. -/
theorem held_witness : twoRowsRun.held = paid ownOne twoRowsRun + total twoRowsRun.field := by
  decide +kernel

/-- The row bands, offered after the mean image, read a term of zeros. Its price is 2 against the 1 the sieve holds,
and so the sieve passes over it. The hypotheses of `passed_restores` hold there, and the offer leaves the state. -/
theorem passed_witness :
    let s : Sieve := ⟨⟨2, 1, 4, [0, 0, 0, 0, 0, 0, 0, 0]⟩, [], 1⟩
    (stripRead rowBands.read rowBands.strip s.field).isSome = true ∧
      (offer (artoPrice ownOne total) s rowBands).held = 1 ∧
      (offer (artoPrice ownOne total) s rowBands).field = s.field := by
  decide

end NoiseCatalog.Hypotheses
