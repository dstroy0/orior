import NoiseCatalog.Integrated
import NoiseCatalog.Formulas.Points
import NoiseCatalog.Formulas.Parts
import NoiseCatalog.Formulas.Ranks

/-!
# arto's sieve: its readers, its two passes, and the count it holds

`arto_sieve.c` runs the sieve over the 13 readers of `arto_sieve_readers[]` in two passes.

1. `arto_sieve_alone`: each reader alone on the source. Its count is the bytes of its term's crystal plus the bytes of
   the rest's crystal. The restore follows at once. Each reader that reads a term joins the order. It goes after
   each reader whose count lies at or below its own. A reader that costs alone can still pay after the terms
   before it.
2. `arto_sieve_sieved`: the readers of the order, each on the field as the terms kept before it left it. The price of
   an offer is `run->paid + own + rest`: the bytes of the kept terms, of this term, and of the rest. A term that does not
   pay goes back at once. While no term is kept, a reader that cost alone goes by with no read.

`arto_sieve_rebuilt` then restores the kept terms, last first, and counts the samples that differ from the source.

The price of a crystal comes from kcr, which this model does not hold. So `own` and `rest` are any functions, and each
theorem holds for every pair of them.

- `sieve_restores`: arto's sieve restores the source, and `arto_sieve_rebuilt` counts 0 samples that differ.
- `sieve_held`: the count the sieve holds is the start, or else exactly the bytes of the kept terms plus the bytes of
  the rest. The comment of `arto_sieve_sieved` asks for that count. So the sieve's last count is the size of what a
  writer of its terms and its rest would write.
- `order_ascending`, `order_reads` and `order_sub`: the order rises by the counts alone, holds only readers that
  read a term, and holds only readers of the list.
- `order_payers_first`: a reader that pays alone comes before each reader that costs alone.
- `sieve_skip`: the second pass passes over a reader that cost alone with no read while no term is kept. It ends where
  the sieve without the skip ends. With no term kept the field is the source, and the price repeats the first pass.
- `admitted_reads`, `gated_pays` and `size_admits_all`: -P's goal picks the order. Under the size it holds each
  reader that reads a term. Under the encode and the decode it holds only the readers that pay alone.
-/

namespace NoiseCatalog.Arto

open NoiseCatalog NoiseCatalog.Formulas Lattice

/-- The counts that `arto_sieve_parts_picked` gives to the two readers of parts. The price of a crop sets them, and so
each is any function of the field. The defaults serve the witnesses alone. -/
structure Picks where
  outputs : Lattice → Nat := fun _ => 1
  integrations : Lattice → Nat := fun _ => 2

/-- `arto_sieve_readers[]` in its order. `wide` is a parent of two bytes an element, whose top is 65,535. -/
def readers (wide : Bool) (picks : Picks := {}) : List Formula :=
  [meanImage, rowBands, columnBands, frameLevels, commonStep, valueRanks, if wide then clips16 else clips8, impulses,
    siteRanks, stepRemainders, outputBands picks.outputs, resetPages picks.integrations, bandRanks]

/-- `ARTO_SIEVE_READERS`. -/
theorem readers_count (wide : Bool) (picks : Picks) : (readers wide picks).length = 13 := by
  cases wide <;> rfl

/-- The bytes of a term's crystal. -/
abbrev Own := (f : Formula) → f.Term → Nat

/-- `run->paid`: the bytes of the kept terms' crystals. -/
def paid (own : Own) (s : Sieve) : Nat := (s.kept.map (fun k => own k.f k.term)).sum

/-- The price of `arto_sieve_sieved`: `run->paid + own + rest`. -/
def artoPrice (own : Own) (rest : Lattice → Nat) : Price := fun s f k R => paid own s + own f k + rest R

/-- `run->alone[at]` of the first pass: `own + rest`, or the start where the reader offers nothing. -/
def alone (own : Own) (rest : Lattice → Nat) (L : Lattice) (start : Nat) (f : Formula) : Nat :=
  match stripRead f.read f.strip L with
  | none => start
  | some (R, k) => own f k + rest R

/-- The insert of `arto_sieve_alone`: before the first reader whose count lies above the new one's. -/
def insertOrder (a : Formula → Nat) (f : Formula) : List Formula → List Formula
  | [] => [f]
  | g :: gs => if a g > a f then f :: g :: gs else g :: insertOrder a f gs

/-- Whether a reader reads a term on the field: `arto_sieve_alone` skips the reader that reads none. -/
def reads (L : Lattice) (f : Formula) : Bool := (stripRead f.read f.strip L).isSome

/-- The order of the first pass: the readers that read a term, by their counts alone. -/
def order (a : Formula → Nat) (r : Formula → Bool) (fs : List Formula) : List Formula :=
  fs.foldl (fun o f => if r f then insertOrder a f o else o) []

/-- The readers that the first pass orders. `gate` is false under -P's size: each reader that reads a term. It is true
under the encode and the decode: only the readers whose count alone lies below the start. -/
def admits (a : Formula → Nat) (start : Nat) (L : Lattice) (gate : Bool) (f : Formula) : Bool :=
  reads L f && (!gate || decide (a f < start))

/-- The whole of `arto -N` on a field: the first pass, then the sieve over the order. -/
def sieve (own : Own) (rest : Lattice → Nat) (L : Lattice) (start : Nat) (gate : Bool) (fs : List Formula) :
    Sieve :=
  run (artoPrice own rest) ⟨L, [], start⟩
    (order (alone own rest L start) (admits (alone own rest L start) start L gate) fs)

/-! ## The restore -/

/-- arto's sieve restores the source. The rest is valid and of its extent, and the restore of the kept terms gives the
source. The count never rises above the start. -/
theorem sieve_restores (own : Own) (rest : Lattice → Nat) (L : Lattice) (start : Nat) (gate : Bool)
    (fs : List Formula) (hv : L.Valid) :
    let s := sieve own rest L start gate fs
    s.field.Valid ∧ s.field.SameExtent L ∧ restoreKept s.kept s.field = some L ∧ s.held ≤ start :=
  run_restores _ L start _ hv

/-! ## The count the sieve holds -/

/-- The count is the start before a term is kept, and the bytes of the kept terms and the rest after. -/
def Counted (own : Own) (rest : Lattice → Nat) (start : Nat) (s : Sieve) : Prop :=
  (s.kept = [] ∧ s.held = start) ∨ s.held = paid own s + rest s.field

theorem offer_counted (own : Own) (rest : Lattice → Nat) (start : Nat) (s : Sieve) (f : Formula)
    (h : Counted own rest start s) : Counted own rest start (offer (artoPrice own rest) s f) := by
  unfold offer
  cases hs : stripRead f.read f.strip s.field with
  | none => exact h
  | some p =>
    obtain ⟨R, k⟩ := p
    simp only
    split
    · right
      simp only [artoPrice, paid, List.map_cons, List.sum_cons]
      omega
    · exact h

theorem sieve_held (own : Own) (rest : Lattice → Nat) (L : Lattice) (start : Nat) (gate : Bool)
    (fs : List Formula) : Counted own rest start (sieve own rest L start gate fs) := by
  unfold sieve
  generalize order (alone own rest L start) (admits (alone own rest L start) start L gate) fs = os
  have key : ∀ (os : List Formula) (s : Sieve), Counted own rest start s →
      Counted own rest start (run (artoPrice own rest) s os) := by
    intro os
    induction os with
    | nil => intro s h; exact h
    | cons f rest' ih =>
      intro s h
      simp only [run, List.foldl_cons]
      exact ih _ (offer_counted own rest start s f h)
  exact key os _ (Or.inl ⟨rfl, rfl⟩)

/-! ## The order of the first pass -/

theorem mem_insertOrder (a : Formula → Nat) (f x : Formula) (l : List Formula) :
    x ∈ insertOrder a f l ↔ x = f ∨ x ∈ l := by
  induction l with
  | nil => simp [insertOrder]
  | cons g gs ih =>
    simp only [insertOrder]
    split
    · simp
    · simp only [List.mem_cons, ih]
      constructor
      · intro hx
        rcases hx with hx | hx | hx
        · exact Or.inr (Or.inl hx)
        · exact Or.inl hx
        · exact Or.inr (Or.inr hx)
      · intro hx
        rcases hx with hx | hx | hx
        · exact Or.inr (Or.inl hx)
        · exact Or.inl hx
        · exact Or.inr (Or.inr hx)

theorem insertOrder_ascending (a : Formula → Nat) (f : Formula) (l : List Formula)
    (h : l.Pairwise (fun x y => a x ≤ a y)) : (insertOrder a f l).Pairwise (fun x y => a x ≤ a y) := by
  induction l with
  | nil => simp [insertOrder]
  | cons g gs ih =>
    rw [List.pairwise_cons] at h
    simp only [insertOrder]
    split
    · rename_i hgt
      rw [List.pairwise_cons]
      refine ⟨?_, List.pairwise_cons.mpr h⟩
      intro y hy
      rcases List.mem_cons.mp hy with rfl | hy
      · omega
      · exact Nat.le_trans (by omega) (h.1 y hy)
    · rename_i hle
      rw [List.pairwise_cons]
      refine ⟨?_, ih h.2⟩
      intro y hy
      rcases (mem_insertOrder a f y gs).mp hy with rfl | hy
      · omega
      · exact h.1 y hy

/-- What holds of the order as the first pass builds it. -/
def OrderHolds (a : Formula → Nat) (r : Formula → Bool) (fs o : List Formula) : Prop :=
  o.Pairwise (fun x y => a x ≤ a y) ∧ (∀ x ∈ o, r x = true) ∧ (∀ x ∈ o, x ∈ fs)

theorem order_holds (a : Formula → Nat) (r : Formula → Bool) (fs : List Formula) :
    OrderHolds a r fs (order a r fs) := by
  unfold order
  have key : ∀ (rest o : List Formula), (∀ x ∈ rest, x ∈ fs) → OrderHolds a r fs o →
      OrderHolds a r fs (rest.foldl (fun o f => if r f then insertOrder a f o else o) o) := by
    intro rest
    induction rest with
    | nil => intro o _ h; exact h
    | cons f fs' ih =>
      intro o hsub h
      simp only [List.foldl_cons]
      apply ih _ (fun x hx => hsub x (List.mem_cons_of_mem f hx))
      split
      · rename_i hpay
        obtain ⟨h1, h2, h3⟩ := h
        refine ⟨insertOrder_ascending a f o h1, ?_, ?_⟩
        · intro x hx
          rcases (mem_insertOrder a f x o).mp hx with rfl | hx
          · exact hpay
          · exact h2 x hx
        · intro x hx
          rcases (mem_insertOrder a f x o).mp hx with rfl | hx
          · exact hsub x List.mem_cons_self
          · exact h3 x hx
      · exact h
  exact key fs [] (fun x hx => hx)
    ⟨List.Pairwise.nil, fun _ hx => absurd hx List.not_mem_nil, fun _ hx => absurd hx List.not_mem_nil⟩

theorem order_ascending (a : Formula → Nat) (r : Formula → Bool) (fs : List Formula) :
    (order a r fs).Pairwise (fun x y => a x ≤ a y) := (order_holds a r fs).1

theorem order_reads (a : Formula → Nat) (r : Formula → Bool) (fs : List Formula) :
    ∀ x ∈ order a r fs, r x = true :=
  (order_holds a r fs).2.1

theorem order_sub (a : Formula → Nat) (r : Formula → Bool) (fs : List Formula) : ∀ x ∈ order a r fs, x ∈ fs :=
  (order_holds a r fs).2.2

/-- Of two readers in the order, the later one pays alone only if the earlier one does too. The sieve thus offers
every reader that pays alone before any reader that costs alone. -/
theorem order_payers_first (a : Formula → Nat) (r : Formula → Bool) (start : Nat) (fs : List Formula) :
    (order a r fs).Pairwise (fun x y => a y < start → a x < start) :=
  (order_ascending a r fs).imp (fun hxy hy => Nat.lt_of_le_of_lt hxy hy)

/-! ## The skip of the second pass -/

/-- With no term kept, the sieve still stands at the source and at the start. -/
def Idle (L : Lattice) (start : Nat) (s : Sieve) : Prop := s.kept = [] → s.field = L ∧ s.held = start

/-- An offer keeps the sieve idle, or else it keeps a term. -/
theorem offer_idle (price : Price) (L : Lattice) (start : Nat) (s : Sieve) (f : Formula) (h : Idle L start s) :
    Idle L start (offer price s f) := by
  unfold offer
  split
  · exact h
  · split
    · intro hk
      cases hk
    · exact h

/-- An offer to an idle sieve of a reader whose sum alone lies at or above the start changes nothing. -/
theorem offer_skipped (own : Own) (rest : Lattice → Nat) (L : Lattice) (start : Nat) (s : Sieve) (f : Formula)
    (hk : s.kept = []) (hi : Idle L start s) (ha : start ≤ alone own rest L start f) :
    offer (artoPrice own rest) s f = s := by
  obtain ⟨hf, hh⟩ := hi hk
  unfold offer
  rw [hf]
  cases hs : stripRead f.read f.strip L with
  | none => rfl
  | some p =>
    obtain ⟨R, k⟩ := p
    have hal : alone own rest L start f = own f k + rest R := by
      unfold alone
      rw [hs]
    have hp : paid own s = 0 := by
      unfold paid
      rw [hk]
      rfl
    have hnot : ¬ (artoPrice own rest s f k R < s.held) := by
      unfold artoPrice
      rw [hp, hh]
      omega
    simp only [hnot, ↓reduceIte]

/-- The offer of `arto_sieve_sieved`: a reader that cost alone goes by with no read while no term is kept. -/
def skipOffer (own : Own) (rest : Lattice → Nat) (L : Lattice) (start : Nat) (s : Sieve) (f : Formula) : Sieve :=
  if s.kept.isEmpty && decide (start ≤ alone own rest L start f) then s else offer (artoPrice own rest) s f

/-- The skip changes no state of the sieve: the second pass with it ends where the sieve without it ends. -/
theorem skip_run (own : Own) (rest : Lattice → Nat) (L : Lattice) (start : Nat) (fs : List Formula) (s : Sieve)
    (h : Idle L start s) : fs.foldl (skipOffer own rest L start) s = run (artoPrice own rest) s fs := by
  induction fs generalizing s with
  | nil => rfl
  | cons f fs ih =>
    simp only [List.foldl_cons, run] at ih ⊢
    have hstep : skipOffer own rest L start s f = offer (artoPrice own rest) s f := by
      unfold skipOffer
      split
      · rename_i hc
        simp only [Bool.and_eq_true, List.isEmpty_iff, decide_eq_true_eq] at hc
        exact (offer_skipped own rest L start s f hc.1 h hc.2).symm
      · rfl
    rw [hstep]
    exact ih _ (offer_idle _ L start s f h)

/-- `arto -N` with the skip ends where the sieve of `sieve` ends, for every price of the crystals. -/
theorem sieve_skip (own : Own) (rest : Lattice → Nat) (L : Lattice) (start : Nat) (gate : Bool)
    (fs : List Formula) :
    (order (alone own rest L start) (admits (alone own rest L start) start L gate) fs).foldl
        (skipOffer own rest L start) ⟨L, [], start⟩ =
      sieve own rest L start gate fs :=
  skip_run own rest L start _ _ (fun _ => ⟨rfl, rfl⟩)

/-! ## The goal -/

/-- Each reader of the order reads a term, under either goal. -/
theorem admitted_reads (a : Formula → Nat) (start : Nat) (L : Lattice) (gate : Bool) (fs : List Formula) :
    ∀ x ∈ order a (admits a start L gate) fs, reads L x = true := by
  intro x hx
  have h := order_reads a _ fs x hx
  simp only [admits, Bool.and_eq_true] at h
  exact h.1

/-- Under the encode and the decode, each reader of the order pays alone. -/
theorem gated_pays (a : Formula → Nat) (start : Nat) (L : Lattice) (fs : List Formula) :
    ∀ x ∈ order a (admits a start L true) fs, a x < start := by
  intro x hx
  have h := order_reads a _ fs x hx
  simp only [admits, Bool.and_eq_true, Bool.not_true, Bool.false_or, decide_eq_true_eq] at h
  exact h.2

/-- Under the size, the order holds each reader of the list that reads a term. -/
theorem size_admits_all (a : Formula → Nat) (start : Nat) (L : Lattice) (fs : List Formula) (x : Formula)
    (hx : x ∈ fs) (hr : reads L x = true) : x ∈ order a (admits a start L false) fs := by
  have hadm : admits a start L false x = true := by
    simp only [admits, hr, Bool.not_false, Bool.true_or, Bool.and_self]
  unfold order
  have key : ∀ (rest o : List Formula), (x ∈ rest ∨ x ∈ o) →
      x ∈ rest.foldl (fun o f => if admits a start L false f then insertOrder a f o else o) o := by
    intro rest
    induction rest with
    | nil => intro o h; simpa using h
    | cons f fs' ih =>
      intro o h
      simp only [List.foldl_cons]
      apply ih
      rcases h with h | h
      · rcases List.mem_cons.mp h with rfl | h
        · right
          simp only [hadm, ↓reduceIte]
          exact (mem_insertOrder a x x o).mpr (Or.inl rfl)
        · exact Or.inl h
      · right
        split
        · exact (mem_insertOrder a f x o).mpr (Or.inr h)
        · exact h
  exact key fs [] (Or.inl hx)

end NoiseCatalog.Arto
