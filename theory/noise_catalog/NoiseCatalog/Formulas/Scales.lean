import NoiseCatalog.Formulas.Term

/-!
# The scales of the lane: the common step, the step with its remainders, the ranks, and the ranks at each site

Four readers of `arto_sieve.c` map the lane's alphabet onto itself and back. They follow `noise_scales.c`:

- "the common step": `noise_step_read` at side 1 reads the least sample and the greatest common divisor of each
  sample less it. `noise_step_stripped` refuses a field where one sample leaves the step. Otherwise it maps each
  sample to its quotient. arto offers nothing where the least is 0 and the step is 1.
- "the step with its remainders": the greatest step of the four sites of the mosaic, where it lies above the whole
  field's step. `noise_remainders_stripped` keeps the quotient in the field and the remainder beside it.
- "the ranks of the values": `noise_ranks_read` at side 1 lists the values present, from the least up.
  `noise_ranks_stripped` maps each sample to its rank. arto offers nothing where the ranks are the values.
- "the ranks at each site of the mosaic": the same at side 2, with one table for each site.

Each check pass of the C walks every sample before the write pass moves one. A refusal thus leaves the field whole.
The model refuses where the C does, and it holds the casts of the C to `unsigned short`.

- `stepRestore_strip`, `remainderRestore_strip` and `rankRestore_strip`: the restore of each strip gives the field
  back.
- `step_no_wrap` and `remainder_no_wrap`: the sums of the C's restores in `unsigned int` never wrap. The sum of the
  remainders' restore reaches 2^32 - 1 at most, one below the wrap.
- `siteValues_ascending` and `siteValues_mem`: the reader's table of a site rises strictly, and it holds each value
  of the site and no other.
- the `read_strips` of each: the strip takes each term its reader reads.
-/

namespace NoiseCatalog.Formulas

open NoiseCatalog Lattice

/-! ## The least sample -/

/-- The least sample, as `noise_step_read` finds it: sample 0, then the lesser of it and each one after. -/
def leastOf (L : Lattice) : Nat := L.samples.foldl min (L.samples.getD 0 0)

theorem foldl_min_le_init (l : List Nat) (a : Nat) : l.foldl min a ≤ a := by
  induction l generalizing a with
  | nil => exact Nat.le_refl a
  | cons x xs ih => exact Nat.le_trans (ih (min a x)) (Nat.min_le_left a x)

theorem foldl_min_le (l : List Nat) (a : Nat) : ∀ v ∈ l, l.foldl min a ≤ v := by
  induction l generalizing a with
  | nil => intro v hv; cases hv
  | cons x xs ih =>
    intro v hv
    rcases List.mem_cons.mp hv with rfl | hv
    · exact Nat.le_trans (foldl_min_le_init xs (min a v)) (Nat.min_le_right a v)
    · exact ih (min a x) v hv

theorem leastOf_le (L : Lattice) : ∀ v ∈ L.samples, leastOf L ≤ v := foldl_min_le _ _

/-! ## The step -/

/-- `noise_divisor` over the samples in order, from a divisor of 0: the greatest common divisor of each sample less
the least. -/
def stepFrom (m : Nat) (vs : List Nat) (d : Nat) : Nat := vs.foldl (fun d v => Nat.gcd (v - m) d) d

theorem stepFrom_dvd (m : Nat) (vs : List Nat) (d : Nat) :
    stepFrom m vs d ∣ d ∧ ∀ v ∈ vs, stepFrom m vs d ∣ v - m := by
  induction vs generalizing d with
  | nil => exact ⟨Nat.dvd_refl d, fun v hv => by cases hv⟩
  | cons x xs ih =>
    obtain ⟨h1, h2⟩ := ih (Nat.gcd (x - m) d)
    refine ⟨Nat.dvd_trans h1 (Nat.gcd_dvd_right _ _), ?_⟩
    intro v hv
    rcases List.mem_cons.mp hv with rfl | hv
    · exact Nat.dvd_trans h1 (Nat.gcd_dvd_left _ _)
    · exact h2 v hv

theorem gcd_le_max (a b : Nat) : Nat.gcd a b ≤ max a b := by
  rcases Nat.eq_zero_or_pos a with rfl | ha
  · simp
  · exact Nat.le_trans (Nat.gcd_le_left b ha) (Nat.le_max_left a b)

theorem stepFrom_le (m : Nat) (vs : List Nat) (d B : Nat) (hv : ∀ v ∈ vs, v - m ≤ B) (hd : d ≤ B) :
    stepFrom m vs d ≤ B := by
  induction vs generalizing d with
  | nil => exact hd
  | cons x xs ih =>
    show stepFrom m xs (Nat.gcd (x - m) d) ≤ B
    exact ih _ (fun v h => hv v (List.mem_cons_of_mem x h))
      (Nat.le_trans (gcd_le_max _ _) (Nat.max_le.mpr ⟨hv x List.mem_cons_self, hd⟩))

/-- The samples of the site `s` of a mosaic of side `side`, in the order of their indices. -/
def siteSamples (L : Lattice) (side s : Nat) : List Nat :=
  ((List.range L.samples.length).filter (fun i => L.site side i == s)).map (sampleAt L)

/-- The step of one site: the divisor, or 1 where the divisor is 0, cast to the lane. -/
def siteStep (L : Lattice) (side m s : Nat) : Nat :=
  let d := stepFrom m (siteSamples L side s) 0
  (if d = 0 then 1 else d) % laneWords

/-- The sides that `noise_side_held` takes. -/
def sideHeld (side : Nat) : Bool := side == 1 || side == 2

/-- `noise_step_read`: the least sample, and the step of each site. -/
def stepRead (L : Lattice) (side : Nat) : Option (Nat × List Nat) :=
  if empty L || !sideHeld side then none
  else some (leastOf L, (List.range (side * side)).map (siteStep L side (leastOf L)))

/-- Each sample of a valid lattice is among the samples of its site. -/
theorem mem_siteSamples (L : Lattice) (side i : Nat) (hi : i < L.samples.length) :
    L.samples[i] ∈ siteSamples L side (L.site side i) := by
  simp only [siteSamples, List.mem_map, List.mem_filter, List.mem_range]
  exact ⟨i, ⟨hi, by simp⟩, by simp [sampleAt, hi]⟩

/-- Each sample of a site is a sample of the lattice. -/
theorem siteSamples_sub (L : Lattice) (side s v : Nat) (hv : v ∈ siteSamples L side s) : v ∈ L.samples := by
  simp only [siteSamples, List.mem_map, List.mem_filter, List.mem_range] at hv
  obtain ⟨i, ⟨hi, _⟩, rfl⟩ := hv
  simp [sampleAt, hi]

/-- The step of a site divides each sample of the site less the least. Below the lane, the cast changes nothing. -/
theorem siteStep_dvd (L : Lattice) (hv : L.Valid) (side m s : Nat) :
    0 < siteStep L side m s ∧ ∀ v ∈ siteSamples L side s, siteStep L side m s ∣ v - m := by
  have hle : stepFrom m (siteSamples L side s) 0 ≤ laneWords - 1 := by
    apply stepFrom_le _ _ _ _ _ (Nat.zero_le _)
    intro v h
    have := hv.2 v (siteSamples_sub L side s v h)
    omega
  have hd := (stepFrom_dvd m (siteSamples L side s) 0).2
  unfold siteStep
  simp only
  split
  · refine ⟨by decide, fun v _ => ?_⟩
    exact Nat.one_dvd _
  · rename_i h0
    rw [Nat.mod_eq_of_lt (by omega)]
    exact ⟨by omega, hd⟩

/-- The site of each index at side 1 is 0, and so the one site holds the whole field. -/
theorem site_one (L : Lattice) (i : Nat) : L.site 1 i = 0 := by
  simp [site, siteOf, Nat.mod_one]

/-- What a read of `noise_step_read` gives: a field, a side it takes, the least, and the step of each site. -/
theorem stepRead_some (L : Lattice) (side m : Nat) (steps : List Nat) (h : stepRead L side = some (m, steps)) :
    empty L = false ∧ sideHeld side = true ∧ m = leastOf L ∧
      steps = (List.range (side * side)).map (siteStep L side (leastOf L)) := by
  unfold stepRead at h
  by_cases hc : (empty L || !sideHeld side) = true
  · simp only [hc, ↓reduceIte] at h
    cases h
  · simp only [hc, Bool.false_eq_true, ↓reduceIte, Option.some.injEq, Prod.mk.injEq] at h
    have hne := Bool.eq_false_iff.mpr hc
    simp only [Bool.or_eq_false_iff, Bool.not_eq_false'] at hne
    exact ⟨hne.1, hne.2, h.1.symm, h.2.symm⟩

/-- The least sample of a valid lattice lies in the lane. -/
theorem leastOf_lt (L : Lattice) (hv : L.Valid) : leastOf L < laneWords := by
  unfold leastOf
  cases hsm : L.samples with
  | nil => simp [laneWords]
  | cons x xs =>
    have hx := hv.2 x (by simp [hsm])
    have := foldl_min_le_init (x :: xs) x
    simp only [List.getD_cons_zero]
    omega

/-- Each step of a site lies in the lane. -/
theorem siteStep_lt (L : Lattice) (side m s : Nat) : siteStep L side m s < laneWords := by
  unfold siteStep
  exact Nat.mod_lt _ (by decide)

/-! ## The common step -/

/-- The C's casts: the least and the step are `unsigned short`. -/
def laneHeld (m g : Nat) : Bool := m < laneWords && g < laneWords

/-- `arto_sieve_step_read`: the step of the one site, or nothing where the least is 0 and the step is 1. -/
def commonStepRead (L : Lattice) : Option (Nat × Nat) :=
  match stepRead L 1 with
  | none => none
  | some (m, steps) =>
    let g := steps.getD 0 1
    if m == 0 && g == 1 then none else some (m, g)

/-- `noise_step_stripped`: refuse a field where one sample lies below the least or off the step, then map each sample
to its quotient. -/
def stepStripL (L : Lattice) (t : Nat × Nat) : Option (Lattice × (Nat × Nat)) :=
  if empty L || t.2 == 0 || !laneHeld t.1 t.2 then none
  else if L.allIdx (fun _ s => t.1 ≤ s && (s - t.1) % t.2 == 0) then
    some (L.mapIdx (fun _ s => (s - t.1) / t.2 % laneWords), t)
  else none

/-- `noise_step_restored`: the least plus the step times each quotient, cast to the lane. -/
def stepRestoreL (R : Lattice) (t : Nat × Nat) : Option Lattice :=
  if empty R || t.2 == 0 || !laneHeld t.1 t.2 then none
  else some (R.mapIdx (fun _ q => (t.1 + t.2 * q) % laneWords))

/-- The sum `least + step * sample` of `noise_step_restored` in `unsigned int` never wraps. -/
theorem step_no_wrap (m g q : Nat) (hm : m < laneWords) (hg : g < laneWords) (hq : q < laneWords) :
    m + g * q < 2 ^ 32 := by
  have : g * q ≤ 65535 * 65535 := Nat.mul_le_mul (by unfold laneWords at hg; omega) (by unfold laneWords at hq; omega)
  unfold laneWords at hm
  omega

theorem stepStrip_valid (L : Lattice) (t : Nat × Nat) (R : Lattice) (k : Nat × Nat) (hv : L.Valid)
    (h : stepStripL L t = some (R, k)) : R.Valid ∧ R.SameExtent L := by
  unfold stepStripL at h
  split at h
  · cases h
  · split at h
    · cases h
      exact ⟨mapIdx_valid L _ hv (fun _ _ => Nat.mod_lt _ (by decide)), ⟨rfl, rfl, rfl⟩⟩
    · cases h

theorem stepRestore_strip (L : Lattice) (t : Nat × Nat) (R : Lattice) (k : Nat × Nat) (hv : L.Valid)
    (h : stepStripL L t = some (R, k)) : stepRestoreL R k = some L := by
  unfold stepStripL at h
  split at h
  · cases h
  · rename_i hg
    split at h
    · rename_i hall
      cases h
      have hg' : (empty (L.mapIdx (fun _ s => (s - t.1) / t.2 % laneWords)) || t.2 == 0 ||
          !laneHeld t.1 t.2) = false := by simpa [empty, mapIdx] using hg
      simp only [stepRestoreL, hg']
      simp only [Bool.false_eq_true, ite_false, Option.some.injEq]
      refine ext_samples _ _ ⟨rfl, rfl, rfl⟩ (by simp [mapIdx]) ?_
      intro i ha hb
      simp only [mapIdx, List.getElem_mapIdx]
      have hc := allIdx_get L _ hall i hb
      have hs := hv.2 _ (List.getElem_mem hb)
      simp only [Bool.and_eq_true, decide_eq_true_eq, beq_iff_eq] at hc
      obtain ⟨hle, hmod⟩ := hc
      have hdvd : t.2 ∣ L.samples[i] - t.1 := Nat.dvd_of_mod_eq_zero hmod
      have hq : (L.samples[i] - t.1) / t.2 < laneWords :=
        Nat.lt_of_le_of_lt (Nat.div_le_self _ _) (by omega)
      rw [Nat.mod_eq_of_lt hq, Nat.mul_div_cancel' hdvd, Nat.add_sub_cancel' hle, Nat.mod_eq_of_lt hs]
    · cases h

theorem commonStepRead_strips (L : Lattice) (hv : L.Valid) (t : Nat × Nat) (h : commonStepRead L = some t) :
    ∃ R k, stepStripL L t = some (R, k) := by
  unfold commonStepRead at h
  cases hs : stepRead L 1 with
  | none => rw [hs] at h; cases h
  | some p =>
    obtain ⟨m, steps⟩ := p
    rw [hs] at h
    obtain ⟨he, _, hm, hsteps⟩ := stepRead_some L 1 m steps hs
    have ht : t = (m, steps.getD 0 1) := by
      simp only at h
      by_cases hc : (m == 0 && steps.getD 0 1 == 1) = true
      · simp only [hc] at h
        cases h
      · simp only [hc] at h
        exact (Option.some.inj h).symm
    subst ht hm hsteps
    simp only [Nat.reduceMul, List.range_one, List.map_cons, List.map_nil, List.getD_cons_zero]
    obtain ⟨hpos, hdvd⟩ := siteStep_dvd L hv 1 (leastOf L) 0
    have hall : L.allIdx (fun _ s => leastOf L ≤ s && (s - leastOf L) % siteStep L 1 (leastOf L) 0 == 0) = true := by
      apply allIdx_of
      intro i hi
      have hmem := mem_siteSamples L 1 i hi
      rw [site_one] at hmem
      simp only [Bool.and_eq_true, decide_eq_true_eq, beq_iff_eq]
      exact ⟨leastOf_le L _ (List.getElem_mem hi), Nat.mod_eq_zero_of_dvd (hdvd _ hmem)⟩
    have hheld : laneHeld (leastOf L) (siteStep L 1 (leastOf L) 0) = true := by
      simp [laneHeld, siteStep_lt, leastOf_lt L hv]
    have hz : (siteStep L 1 (leastOf L) 0 == 0) = false := by
      simp only [beq_eq_false_iff_ne]
      omega
    simp only [stepStripL, he, hz, hheld, hall, Bool.not_true, Bool.or_false, Bool.false_eq_true, ↓reduceIte] <;> exact ⟨_, _, rfl⟩

/-! ## The step with its remainders -/

/-- The greatest of the steps, from the first, as arto's loop over the four sites finds it. -/
def mostOf (steps : List Nat) : Nat := steps.foldl max (steps.getD 0 0)

/-- `arto_sieve_remainders_read`: the greatest step of the four sites, where it lies above the step of the whole
field. The remainders come from the strip. -/
def remaindersRead (L : Lattice) : Option (Nat × Nat × List Nat) :=
  match stepRead L 1, stepRead L 2 with
  | some (m, whole), some (_, steps) =>
    if mostOf steps ≤ whole.getD 0 1 then none else some (m, mostOf steps, [])
  | _, _ => none

/-- `noise_remainders_stripped`: refuse a field with a sample below the least, then keep each quotient in the field
and each remainder beside it. -/
def remainderStripL (L : Lattice) (t : Nat × Nat × List Nat) : Option (Lattice × (Nat × Nat × List Nat)) :=
  if empty L || t.2.1 == 0 || !laneHeld t.1 t.2.1 then none
  else if L.allIdx (fun _ s => t.1 ≤ s) then
    some (L.mapIdx (fun _ s => (s - t.1) / t.2.1 % laneWords),
      (t.1, t.2.1, L.samples.map (fun s => (s - t.1) % t.2.1 % laneWords)))
  else none

/-- `noise_remainders_restored`: refuse a remainder at or above the step, then put each sample back. -/
def remainderRestoreL (R : Lattice) (t : Nat × Nat × List Nat) : Option Lattice :=
  if empty R || t.2.1 == 0 || !laneHeld t.1 t.2.1 || t.2.2.length != R.samples.length then none
  else if R.allIdx (fun i _ => t.2.2.getD i 0 < t.2.1) then
    some (R.mapIdx (fun i q => (t.1 + t.2.1 * q + t.2.2.getD i 0) % laneWords))
  else none

/-- The sum `least + step * sample + remainder` of `noise_remainders_restored` in `unsigned int` reaches 2^32 - 1 at
most, and so it never wraps. -/
theorem remainder_no_wrap (m g q r : Nat) (hm : m < laneWords) (hg : g < laneWords) (hq : q < laneWords)
    (hr : r < laneWords) : m + g * q + r < 2 ^ 32 := by
  have : g * q ≤ 65535 * 65535 := Nat.mul_le_mul (by unfold laneWords at hg; omega) (by unfold laneWords at hq; omega)
  unfold laneWords at hm hr
  omega

/-- The bound of `remainder_no_wrap` is tight: the greatest of each gives 2^32 - 1. -/
example : 65535 + 65535 * 65535 + 65535 = 2 ^ 32 - 1 := by decide

theorem remainderStrip_valid (L : Lattice) (t : Nat × Nat × List Nat) (R : Lattice) (k : Nat × Nat × List Nat)
    (hv : L.Valid) (h : remainderStripL L t = some (R, k)) : R.Valid ∧ R.SameExtent L := by
  unfold remainderStripL at h
  split at h
  · cases h
  · split at h
    · cases h
      exact ⟨mapIdx_valid L _ hv (fun _ _ => Nat.mod_lt _ (by decide)), ⟨rfl, rfl, rfl⟩⟩
    · cases h

theorem remainderRestore_strip (L : Lattice) (t : Nat × Nat × List Nat) (R : Lattice) (k : Nat × Nat × List Nat)
    (hv : L.Valid) (h : remainderStripL L t = some (R, k)) : remainderRestoreL R k = some L := by
  unfold remainderStripL at h
  split at h
  · cases h
  · rename_i hg
    split at h
    · rename_i hall
      cases h
      have hg' := Bool.eq_false_iff.mpr hg
      simp only [Bool.or_eq_false_iff, Bool.not_eq_false', beq_eq_false_iff_ne] at hg'
      obtain ⟨⟨he, hz⟩, hheld⟩ := hg'
      have hgpos : 0 < t.2.1 := Nat.pos_of_ne_zero hz
      have hgl : t.2.1 < laneWords := by simp [laneHeld] at hheld; exact hheld.2
      have hrem : ∀ i (hi : i < L.samples.length),
          (L.samples.map (fun s => (s - t.1) % t.2.1 % laneWords)).getD i 0 = (L.samples[i] - t.1) % t.2.1 := by
        intro i hi
        simp only [List.getD_eq_getElem?_getD, List.getElem?_map, List.getElem?_eq_getElem hi, Option.map_some,
          Option.getD_some]
        exact Nat.mod_eq_of_lt (Nat.lt_trans (Nat.mod_lt _ hgpos) hgl)
      have hchk : (L.mapIdx (fun _ s => (s - t.1) / t.2.1 % laneWords)).allIdx
          (fun i _ => (L.samples.map (fun s => (s - t.1) % t.2.1 % laneWords)).getD i 0 < t.2.1) = true := by
        apply allIdx_of
        intro i hi
        have hi' : i < L.samples.length := by simpa [mapIdx] using hi
        rw [hrem i hi']
        exact decide_eq_true (Nat.mod_lt _ hgpos)
      have hguard : (empty (L.mapIdx (fun _ s => (s - t.1) / t.2.1 % laneWords)) || t.2.1 == 0 ||
          !laneHeld t.1 t.2.1 ||
          (L.samples.map (fun s => (s - t.1) % t.2.1 % laneWords)).length !=
            (L.mapIdx (fun _ s => (s - t.1) / t.2.1 % laneWords)).samples.length) = false := by
        simp only [Bool.or_eq_false_iff, Bool.not_eq_false', bne_eq_false_iff_eq, beq_eq_false_iff_ne]
        exact ⟨⟨⟨he, hz⟩, hheld⟩, by simp [mapIdx]⟩
      simp only [remainderRestoreL, hguard, hchk, Bool.false_eq_true, ite_false, ite_true, Option.some.injEq]
      refine ext_samples _ _ ⟨rfl, rfl, rfl⟩ (by simp [mapIdx]) ?_
      intro i ha hb
      simp only [mapIdx, List.getElem_mapIdx]
      rw [hrem i hb]
      have hc := allIdx_get L _ hall i hb
      have hs := hv.2 _ (List.getElem_mem hb)
      simp only [decide_eq_true_eq] at hc
      have hq : (L.samples[i] - t.1) / t.2.1 < laneWords :=
        Nat.lt_of_le_of_lt (Nat.div_le_self _ _) (by omega)
      rw [Nat.mod_eq_of_lt hq, Nat.add_assoc, Nat.div_add_mod, Nat.add_sub_cancel' hc, Nat.mod_eq_of_lt hs]
    · cases h

/-- The greatest of steps in the lane lies in the lane. -/
theorem mostOf_lt (steps : List Nat) (h : ∀ x ∈ steps, x < laneWords) : mostOf steps < laneWords := by
  unfold mostOf
  have key : ∀ (l : List Nat) (a : Nat), a < laneWords → (∀ x ∈ l, x < laneWords) →
      l.foldl max a < laneWords := by
    intro l
    induction l with
    | nil => intro a ha _; exact ha
    | cons y ys ih =>
      intro a ha hl
      exact ih _ (Nat.max_lt.mpr ⟨ha, hl y List.mem_cons_self⟩) (fun x hx => hl x (List.mem_cons_of_mem y hx))
  apply key _ _ _ h
  cases steps with
  | nil => simp [laneWords]
  | cons x xs => simpa using h x List.mem_cons_self

theorem remaindersRead_strips (L : Lattice) (hv : L.Valid) (t : Nat × Nat × List Nat)
    (h : remaindersRead L = some t) : ∃ R k, remainderStripL L t = some (R, k) := by
  unfold remaindersRead at h
  cases h1 : stepRead L 1 with
  | none => rw [h1] at h; cases h
  | some p =>
    cases h2 : stepRead L 2 with
    | none => rw [h1, h2] at h; cases h
    | some q =>
      obtain ⟨m, whole⟩ := p
      obtain ⟨m2, steps⟩ := q
      rw [h1, h2] at h
      obtain ⟨he, _, hm, _⟩ := stepRead_some L 1 m whole h1
      obtain ⟨_, _, _, hsteps⟩ := stepRead_some L 2 m2 steps h2
      have hmost : ¬ mostOf steps ≤ whole.getD 0 1 ∧ t = (m, mostOf steps, []) := by
        simp only at h
        by_cases hc : mostOf steps ≤ whole.getD 0 1
        · simp only [hc, ↓reduceIte] at h
          cases h
        · simp only [hc, ↓reduceIte] at h
          exact ⟨hc, (Option.some.inj h).symm⟩
      obtain ⟨hc, ht⟩ := hmost
      subst ht hm
      have hpos : (mostOf steps == 0) = false := by
        simp only [beq_eq_false_iff_ne]
        omega
      have hlt : mostOf steps < laneWords := by
        apply mostOf_lt
        rw [hsteps]
        intro x hx
        simp only [List.mem_map] at hx
        obtain ⟨s, _, rfl⟩ := hx
        exact siteStep_lt L 2 _ s
      have hheld : laneHeld (leastOf L) (mostOf steps) = true := by simp [laneHeld, hlt, leastOf_lt L hv]
      have hall : L.allIdx (fun _ s => leastOf L ≤ s) = true := by
        apply allIdx_of
        intro i hi
        exact decide_eq_true (leastOf_le L _ (List.getElem_mem hi))
      simp only [remainderStripL, he, hpos, hheld, hall, Bool.not_true, Bool.or_false, Bool.false_eq_true,
        ↓reduceIte] <;> exact ⟨_, _, rfl⟩

/-! ## The ranks -/

/-- The insert of a value into a list that rises strictly: before the first value above it, and once. -/
def insertSorted (v : Nat) : List Nat → List Nat
  | [] => [v]
  | x :: xs => if v < x then v :: x :: xs else if v = x then x :: xs else x :: insertSorted v xs

theorem mem_insertSorted (v x : Nat) (l : List Nat) : x ∈ insertSorted v l ↔ x = v ∨ x ∈ l := by
  induction l with
  | nil => simp [insertSorted]
  | cons y ys ih =>
    simp only [insertSorted]
    split
    · simp
    · split
      · rename_i h
        subst h
        simp only [List.mem_cons]
        constructor
        · intro hx; exact Or.inr hx
        · intro hx; rcases hx with hx | hx
          · exact Or.inl hx
          · exact hx
      · simp only [List.mem_cons, ih]
        constructor
        · intro hx; rcases hx with hx | hx | hx
          · exact Or.inr (Or.inl hx)
          · exact Or.inl hx
          · exact Or.inr (Or.inr hx)
        · intro hx; rcases hx with hx | hx | hx
          · exact Or.inr (Or.inl hx)
          · exact Or.inl hx
          · exact Or.inr (Or.inr hx)

theorem insertSorted_ascending (v : Nat) (l : List Nat) (h : l.Pairwise (· < ·)) :
    (insertSorted v l).Pairwise (· < ·) := by
  induction l with
  | nil => simp [insertSorted]
  | cons y ys ih =>
    rw [List.pairwise_cons] at h
    obtain ⟨hy, hys⟩ := h
    simp only [insertSorted]
    split
    · rename_i hlt
      rw [List.pairwise_cons]
      refine ⟨?_, List.pairwise_cons.mpr ⟨hy, hys⟩⟩
      intro z hz
      rcases List.mem_cons.mp hz with rfl | hz
      · exact hlt
      · exact Nat.lt_trans hlt (hy z hz)
    · split
      · exact List.pairwise_cons.mpr ⟨hy, hys⟩
      · rename_i h1 h2
        rw [List.pairwise_cons]
        refine ⟨?_, ih hys⟩
        intro z hz
        rcases (mem_insertSorted v z ys).mp hz with rfl | hz
        · omega
        · exact hy z hz

/-- A list that rises strictly, between `lo` and `n`, holds at most `n - lo` values. -/
theorem ascending_length (l : List Nat) (lo n : Nat) (h : l.Pairwise (· < ·)) (hb : ∀ x ∈ l, lo ≤ x ∧ x < n) :
    l.length ≤ n - lo := by
  induction l generalizing lo with
  | nil => simp
  | cons x xs ih =>
    rw [List.pairwise_cons] at h
    have hx := hb x List.mem_cons_self
    have := ih (x + 1) h.2 (fun y hy => ⟨h.1 y hy, (hb y (List.mem_cons_of_mem x hy)).2⟩)
    simp only [List.length_cons]
    omega

/-- The values of the site `s`, from the least up, once each: the table of `noise_ranks_read`. -/
def siteValues (L : Lattice) (side s : Nat) : List Nat :=
  (siteSamples L side s).foldl (fun acc v => insertSorted v acc) []

theorem foldl_insert_spec (vs acc : List Nat) (h : acc.Pairwise (· < ·)) :
    (vs.foldl (fun acc v => insertSorted v acc) acc).Pairwise (· < ·) ∧
      ∀ x, x ∈ vs.foldl (fun acc v => insertSorted v acc) acc ↔ x ∈ acc ∨ x ∈ vs := by
  induction vs generalizing acc with
  | nil => simp [h]
  | cons v vs ih =>
    obtain ⟨h1, h2⟩ := ih (insertSorted v acc) (insertSorted_ascending v acc h)
    refine ⟨h1, fun x => ?_⟩
    simp only [List.foldl_cons, h2, mem_insertSorted, List.mem_cons]
    constructor
    · intro hx; rcases hx with (hx | hx) | hx
      · exact Or.inr (Or.inl hx)
      · exact Or.inl hx
      · exact Or.inr (Or.inr hx)
    · intro hx; rcases hx with hx | hx | hx
      · exact Or.inl (Or.inr hx)
      · exact Or.inl (Or.inl hx)
      · exact Or.inr hx

theorem siteValues_ascending (L : Lattice) (side s : Nat) : (siteValues L side s).Pairwise (· < ·) :=
  (foldl_insert_spec _ [] List.Pairwise.nil).1

theorem siteValues_mem (L : Lattice) (side s x : Nat) : x ∈ siteValues L side s ↔ x ∈ siteSamples L side s := by
  have := (foldl_insert_spec (siteSamples L side s) [] List.Pairwise.nil).2 x
  simpa [siteValues] using this

/-- The table of a site holds at most one value for each word of the lane. -/
theorem siteValues_length (L : Lattice) (hv : L.Valid) (side s : Nat) : (siteValues L side s).length ≤ laneWords := by
  have := ascending_length (siteValues L side s) 0 laneWords (siteValues_ascending L side s) (fun x hx =>
    ⟨Nat.zero_le x, hv.2 x (siteSamples_sub L side s x ((siteValues_mem L side s x).mp hx))⟩)
  omega

/-- The rank of a value in a table: the last index that holds it, as `noise_site_ranks` writes its map. -/
def rankFrom : List Nat → Nat → Nat → Option Nat
  | [], _, _ => none
  | x :: xs, v, ix => (rankFrom xs v (ix + 1)).or (if x = v then some ix else none)

theorem rankFrom_some (l : List Nat) (v a r : Nat) (h : rankFrom l v a = some r) : a ≤ r ∧ l[r - a]? = some v := by
  induction l generalizing a with
  | nil => cases h
  | cons x xs ih =>
    simp only [rankFrom] at h
    cases hr : rankFrom xs v (a + 1) with
    | some r0 =>
      rw [hr] at h
      simp only [Option.some_or] at h
      have hr0 : r0 = r := Option.some.inj h
      subst hr0
      obtain ⟨h1, h2⟩ := ih (a + 1) hr
      refine ⟨by omega, ?_⟩
      have : r0 - a = (r0 - (a + 1)) + 1 := by omega
      rw [this, List.getElem?_cons_succ]
      exact h2
    | none =>
      rw [hr] at h
      simp only [Option.none_or] at h
      split at h
      · rename_i hx
        cases h
        simp [hx]
      · cases h

theorem rankFrom_isSome (l : List Nat) (v a : Nat) (h : v ∈ l) : (rankFrom l v a).isSome = true := by
  induction l generalizing a with
  | nil => cases h
  | cons x xs ih =>
    simp only [rankFrom]
    rcases List.mem_cons.mp h with hx | hm
    · subst hx
      cases rankFrom xs v (a + 1) <;> simp
    · have := ih (a + 1) hm
      cases hr : rankFrom xs v (a + 1) with
      | none => rw [hr] at this; cases this
      | some _ => simp

/-- The table of the site of index `i`, or none where the term holds no table for it. -/
def tableAt (tables : List (List Nat)) (side : Nat) (L : Lattice) (i : Nat) : List Nat := tables.getD (L.site side i) []

/-- The guards of `noise_ranks_stripped` and `noise_ranks_restored`: a field, a side they take, a table for each
site, a count of at most 65,536 at each, and values of `unsigned short`. -/
def ranksHeld (L : Lattice) (side : Nat) (tables : List (List Nat)) : Bool :=
  !empty L && sideHeld side && tables.length == side * side && tables.all (fun t => t.length ≤ laneWords) &&
    tables.all (fun t => t.all (· < laneWords))

/-- arto offers the ranks only where one table is not the run `0, 1, 2, ...`. -/
def moved (tables : List (List Nat)) : Bool :=
  tables.any (fun t => t.length != 0 && t.getD (t.length - 1) 0 != t.length - 1)

/-- `arto_sieve_ranks_read` at side 1 and `arto_sieve_site_ranks_read` at side 2. -/
def ranksRead (side : Nat) (L : Lattice) : Option (Nat × List (List Nat)) :=
  if empty L || !sideHeld side then none
  else
    let tables := (List.range (side * side)).map (siteValues L side)
    if moved tables then some (side, tables) else none

/-- `noise_ranks_stripped`: refuse a field where one sample is not in its site's table, then map each to its rank. -/
def rankStripL (L : Lattice) (t : Nat × List (List Nat)) : Option (Lattice × (Nat × List (List Nat))) :=
  if !ranksHeld L t.1 t.2 then none
  else if L.allIdx (fun i s => (rankFrom (tableAt t.2 t.1 L i) s 0).isSome) then
    some (L.mapIdx (fun i s => (rankFrom (tableAt t.2 t.1 L i) s 0).getD 0), t)
  else none

/-- `noise_ranks_restored`: refuse a rank at or past its site's count, then map each rank to its value. -/
def rankRestoreL (R : Lattice) (t : Nat × List (List Nat)) : Option Lattice :=
  if !ranksHeld R t.1 t.2 then none
  else if R.allIdx (fun i r => r < (tableAt t.2 t.1 R i).length) then
    some (R.mapIdx (fun i r => (tableAt t.2 t.1 R i).getD r 0))
  else none

theorem tableAt_length (tables : List (List Nat)) (side : Nat) (L : Lattice) (i : Nat)
    (h : tables.all (fun t => t.length ≤ laneWords) = true) : (tableAt tables side L i).length ≤ laneWords := by
  unfold tableAt
  rw [List.getD_eq_getElem?_getD]
  cases hk : tables[L.site side i]? with
  | none => simp
  | some t =>
    rw [List.all_eq_true] at h
    have := h t (List.mem_of_getElem? hk)
    simpa using this

theorem rankStrip_valid (L : Lattice) (t : Nat × List (List Nat)) (R : Lattice) (k : Nat × List (List Nat))
    (hv : L.Valid) (h : rankStripL L t = some (R, k)) : R.Valid ∧ R.SameExtent L := by
  unfold rankStripL at h
  split at h
  · cases h
  · rename_i hg
    split at h
    · rename_i hall
      cases h
      have hheld : ranksHeld L t.1 t.2 = true := by simpa using hg
      have hlen : t.2.all (fun t => t.length ≤ laneWords) = true := by
        simp only [ranksHeld, Bool.and_eq_true] at hheld
        exact hheld.1.2
      refine ⟨mapIdx_valid L _ hv ?_, ⟨rfl, rfl, rfl⟩⟩
      intro i hi
      have hs := allIdx_get L _ hall i hi
      cases hr : rankFrom (tableAt t.2 t.1 L i) L.samples[i] 0 with
      | none => rw [hr] at hs; cases hs
      | some r =>
        obtain ⟨_, hget⟩ := rankFrom_some _ _ _ _ hr
        have hlt : r < (tableAt t.2 t.1 L i).length := by
          rw [Nat.sub_zero] at hget
          exact (List.getElem?_eq_some_iff.mp hget).1
        have := tableAt_length t.2 t.1 L i hlen
        simp only [Option.getD_some]
        omega
    · cases h

theorem rankRestore_strip (L : Lattice) (t : Nat × List (List Nat)) (R : Lattice) (k : Nat × List (List Nat))
    (_hv : L.Valid) (h : rankStripL L t = some (R, k)) : rankRestoreL R k = some L := by
  unfold rankStripL at h
  split at h
  · cases h
  · rename_i hg
    split at h
    · rename_i hall
      cases h
      have hheld : ranksHeld (L.mapIdx (fun i s => (rankFrom (tableAt t.2 t.1 L i) s 0).getD 0)) t.1 t.2 = true := by
        have : ranksHeld L t.1 t.2 = true := by simpa using hg
        simpa [ranksHeld, empty, mapIdx] using this
      have hrank : ∀ i (hi : i < L.samples.length), ∃ r, rankFrom (tableAt t.2 t.1 L i) L.samples[i] 0 = some r ∧
          r < (tableAt t.2 t.1 L i).length ∧ (tableAt t.2 t.1 L i).getD r 0 = L.samples[i] := by
        intro i hi
        have hs := allIdx_get L _ hall i hi
        cases hr : rankFrom (tableAt t.2 t.1 L i) L.samples[i] 0 with
        | none => rw [hr] at hs; cases hs
        | some r =>
          obtain ⟨_, hget⟩ := rankFrom_some _ _ _ _ hr
          rw [Nat.sub_zero] at hget
          refine ⟨r, rfl, (List.getElem?_eq_some_iff.mp hget).1, ?_⟩
          rw [List.getD_eq_getElem?_getD, hget]
          rfl
      have hchk : (L.mapIdx (fun i s => (rankFrom (tableAt t.2 t.1 L i) s 0).getD 0)).allIdx
          (fun i r => r < (tableAt t.2 t.1 (L.mapIdx (fun i s => (rankFrom (tableAt t.2 t.1 L i) s 0).getD 0)) i).length)
          = true := by
        apply allIdx_of
        intro i hi
        have hi' : i < L.samples.length := by simpa [mapIdx] using hi
        obtain ⟨r, hr, hlt, _⟩ := hrank i hi'
        simp only [mapIdx, List.getElem_mapIdx, hr, Option.getD_some]
        exact decide_eq_true hlt
      simp only [rankRestoreL, hheld, hchk, Bool.not_true, Bool.false_eq_true, ite_false, ite_true,
        Option.some.injEq]
      refine ext_samples _ _ ⟨rfl, rfl, rfl⟩ (by simp [mapIdx]) ?_
      intro i ha hb
      obtain ⟨r, hr, _, hval⟩ := hrank i hb
      simp only [mapIdx, List.getElem_mapIdx, hr, Option.getD_some]
      exact hval
    · cases h

theorem ranksRead_strips (side : Nat) (L : Lattice) (hv : L.Valid) (t : Nat × List (List Nat))
    (h : ranksRead side L = some t) : ∃ R k, rankStripL L t = some (R, k) := by
  unfold ranksRead at h
  by_cases hc : (empty L || !sideHeld side) = true
  · simp only [hc, ↓reduceIte] at h
    cases h
  · simp only [hc, Bool.false_eq_true, ↓reduceIte] at h
    have hne := Bool.eq_false_iff.mpr hc
    simp only [Bool.or_eq_false_iff, Bool.not_eq_false'] at hne
    obtain ⟨he, hs⟩ := hne
    by_cases hm : moved ((List.range (side * side)).map (siteValues L side)) = true
    · simp only [hm, ↓reduceIte] at h
      have ht := (Option.some.inj h).symm
      subst ht
      have hheld : ranksHeld L side ((List.range (side * side)).map (siteValues L side)) = true := by
        simp only [ranksHeld, he, hs, Bool.not_false, Bool.true_and, List.length_map, List.length_range,
          beq_self_eq_true, Bool.and_eq_true, List.all_eq_true, List.mem_map, List.mem_range, decide_eq_true_eq]
        refine ⟨?_, ?_⟩
        · rintro _ ⟨s, _, rfl⟩
          exact siteValues_length L hv side s
        · rintro _ ⟨s, _, rfl⟩ x hx
          exact hv.2 x (siteSamples_sub L side s x ((siteValues_mem L side s x).mp hx))
      have hside : 0 < side := by
        simp only [sideHeld, Bool.or_eq_true, beq_iff_eq] at hs
        omega
      have hall : L.allIdx (fun i s =>
          (rankFrom (tableAt ((List.range (side * side)).map (siteValues L side)) side L i) s 0).isSome) = true := by
        apply allIdx_of
        intro i hi
        have hlt := site_place_lt L side i hside
        have htab : tableAt ((List.range (side * side)).map (siteValues L side)) side L i =
            siteValues L side (L.site side i) := by
          simp [tableAt, List.getD_eq_getElem?_getD, hlt]
        rw [htab]
        exact rankFrom_isSome _ _ _ ((siteValues_mem L side _ _).mpr (mem_siteSamples L side i hi))
      exact ⟨_, _, by simp only [rankStripL, hheld, hall, Bool.not_true, Bool.false_eq_true, ↓reduceIte]; rfl⟩
    · simp only [hm, Bool.false_eq_true, ↓reduceIte] at h
      cases h

/-! ## The four formulas -/

/-- Four samples on a step of 4 above 100. -/
def stepped : Lattice := ⟨1, 1, 4, [100, 104, 108, 112]⟩

/-- A mosaic of 2 by 2 whose sites keep steps 1, 4, 3 and 7 above 0, while the whole field keeps a step of 1. -/
def sitesApart : Lattice := ⟨1, 2, 2, [0, 4, 3, 7]⟩

/-- Three samples of two values, 5 and 9. -/
def twoValues : Lattice := ⟨1, 1, 3, [5, 9, 5]⟩

/-- A mosaic of 2 by 2 with one value at each site. -/
def oneEach : Lattice := ⟨1, 2, 2, [7, 3, 9, 8]⟩

/-- "the common step": row 14 of the C catalog. -/
def commonStep : Formula where
  name := "the common step"
  places := [14]
  kind := .scale
  shapes := [.scalar]
  Term := Nat × Nat
  read := commonStepRead
  strip := stepStripL
  restore := stepRestoreL
  strip_valid := stepStrip_valid
  restore_strip := stepRestore_strip
  read_strips := fun L t hv h => commonStepRead_strips L hv t h
  witness := stepped
  witness_valid := by decide
  witness_takes := by decide

/-- "the step with its remainders": row 14. -/
def stepRemainders : Formula where
  name := "the step with its remainders"
  places := [14]
  kind := .scale
  shapes := [.scalar]
  Term := Nat × Nat × List Nat
  read := remaindersRead
  strip := remainderStripL
  restore := remainderRestoreL
  strip_valid := remainderStrip_valid
  restore_strip := remainderRestore_strip
  read_strips := fun L t hv h => remaindersRead_strips L hv t h
  witness := sitesApart
  witness_valid := by decide
  witness_takes := by decide

/-- "the ranks of the values": row 25. -/
def valueRanks : Formula where
  name := "the ranks of the values"
  places := [25]
  kind := .scale
  shapes := [.scalar]
  Term := Nat × List (List Nat)
  read := ranksRead 1
  strip := rankStripL
  restore := rankRestoreL
  strip_valid := rankStrip_valid
  restore_strip := rankRestore_strip
  read_strips := fun L t hv h => ranksRead_strips 1 L hv t h
  witness := twoValues
  witness_valid := by decide
  witness_takes := by decide

/-- "the ranks at each site of the mosaic": row 25. -/
def siteRanks : Formula where
  name := "the ranks at each site of the mosaic"
  places := [25]
  kind := .scale
  shapes := [.scalar]
  Term := Nat × List (List Nat)
  read := ranksRead 2
  strip := rankStripL
  restore := rankRestoreL
  strip_valid := rankStrip_valid
  restore_strip := rankRestore_strip
  read_strips := fun L t hv h => ranksRead_strips 2 L hv t h
  witness := oneEach
  witness_valid := by decide
  witness_takes := by decide

/-! ## The rows of the C's own test -/

/-- `test_sites` of `noise_catalog_test.c`: two frames of a mosaic of 3 by 3. -/
def mosaic : Lattice :=
  ⟨2, 3, 3, [100, 204, 108, 300, 113, 304, 104, 208, 112, 108, 204, 100, 308, 117, 300, 112, 212, 104]⟩

/-- The C's steps at side 2: 4, 4, 4 and 1 above the least of 100. -/
example : stepRead mosaic 2 = some (100, [4, 4, 4, 1]) := by decide

/-- The C's counts of the site tables: 4, 3, 3 and 2. -/
example : ((List.range 4).map (fun s => (siteValues mosaic 2 s).length)) = [4, 3, 3, 2] := by decide

/-- The C's ranks at each site. -/
example : (rankStripL mosaic (2, (List.range 4).map (siteValues mosaic 2))).map (·.1.samples) =
    some [0, 0, 2, 0, 0, 1, 1, 1, 3, 2, 0, 0, 2, 1, 0, 3, 2, 1] := by decide

/-- The strip refuses a sample off its site's table, and a side of 3. -/
example : rankStripL mosaic (2, [[100], [204], [300], [113]]) = none ∧ rankStripL mosaic (3, []) = none := by decide

end NoiseCatalog.Formulas
