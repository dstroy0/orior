import ExactTypes.Record

/-!
# exact_types, the exact double of a record program

`edouble_record.c` writes the exact double into record programs. A record holds the registers of a mantissa `m`
and an exponent `e`, and its value is `m 2^e`. Each call here writes its steps through the calls of `Record.lean`.
Where the program has not failed, each register holds the value of its contract on the lane.

- `Ext`, `gives_ext`, `ext_trans`, `holds_ext`, `ext_gives`, `ext_then`, `gives_after`. A later call keeps the
  steps and the invariant of an earlier one.
- `Rec`, `HoldsRec`, `constant`, `negate`, `product` and their specs. The product of the mantissas at the sum of
  the exponents.
- `spreadSize`, `spreadPower` and their specs. The power `2^|a - b|` of a known spread.
- `Line`, `lineKnown`, `lineUnknown`, `lineUp`, `LineSpec`, `lined` and their specs. The lift `2^|e_a - e_b|`,
  the flag of the larger exponent, and the side that the program knows.
- `sum`, `sumAt`, `sum_line`, `difference`, `above` and their specs. The mantissas line up at the smaller exponent.
- `floorCeiling`, `FloorOf`, `CeilingOf`, `floor_value`, `floorCeiling_spec`, `floorCeiling_gives`. The floor
  and the ceiling of `n / d` in the form `f d d ≤ n d < (f + 1) d d`.
- `shiftStep`, `shiftLoop`, `shift`, `Search` and their specs, `search_below`. The search finds the shift `K` of a
  cut from its top bit down.
- `Interval`, `HoldsI`, `intervalOf`, `intervalCut`, `cut`, `quotient`, `wrap_two` and their specs. A cut gives
  the floor of the lower end and the ceiling of the upper end over `2^K`, within `2^width` in size.
- `intervalNegate`, `intervalSum`, `intervalDifference`, `intervalProduct`, `corners`, `intervalQuotient`,
  `quotient_corners`, `intervalAbove`, `timesTwoTo`, `intervalAt`, `AtValue` and their specs. The corners bound
  each product, and over a divisor that holds no 0, each quotient.
- `Ball`, `HoldsB`, `ballExact`, `ballNegate`, `ballSum`, `ballDifference`, `size`, `ballProduct`,
  `productRadius`, `ballTimesTwoTo`, `ballDown`, `ballUp`, `ballAbove` and their specs.
- `readKnown`, `readUnknown`, `readAt`, `ReadValue`, `unitAt`, `unitReg`, `close`, `fitsOf`, `ballAt` and their
  specs. A read lifts a mantissa or cuts it at the target exponent, and the close widens the radius by one unit.
- `Kept`, `kept_known`, `known_after`, the lemmas `_kept`, `append_known`, `fold_known`, `step_sum_known`,
  `product_known`. Each call keeps the values that the program knows. The program knows a sum of two values that
  it knows.
- `twoTo_wraps`, `lineUnknown_ext`, `lineUp_known_spec`, `sum_known_spec`, `difference_known_spec`. Where the
  program knows both exponents, a sum takes no bound on the spread of the lane.
- `ratioTop`, `ratioBottom`, `ratioKnown`, `ratioAt`, `RatioValue` and their specs. Where the program does not know
  both exponents, the quotient at an exponent fails the program, and the program then holds nothing.
- `ballQuotient`, `marginOf`, `clearOf`, `radiusTop`, `clear_ne`, `ballQuotient_spec`. The quotient of two balls
  where the program knows the four exponents.
- `val`, `val_at`, `scale_le`, `val_sumAt`, `val_product`, `InBall`, `ballSum_contains`, `ballProduct_contains`,
  `read_center`, `read_radius`, `ballAt_contains`, `fits_keeps`, `ratio_identity`, `center_near`, `radius_holds`,
  `quotient_ball`, `ballQuotient_contains`. In the rationals, each ball that a call gives holds each value of the
  balls that it reads. The read holds them where `fits` is 1, and the quotient where `clear` is 1.

Where a C call takes two calls as arguments, or an initializer takes two calls, C does not set their order. The
model takes them from left to right. `spreadSize` fails the program on a known spread above `2^32 - 1`. The shift
fails it on a width of 0 or a range above 32 bits, and the close fails it on 0 bits. A failed program holds nothing,
and the theorems take no bound on a known spread, a width or a range. Where the lane spread counts, it lies below
`2^range`.

The quotient of two balls takes the radius of the divisor at 0 or above.
-/

namespace ExactTypes.Edouble

open ExactTypes.Record (Prog Lane Table Op Good Gives Holds step knownAt known_spec bin_gives gives_holds holds_value
  holds_gives constant_gives powerTwo_gives absolute_gives twoTo_gives above_gives select_gives signed_gives
  negate_gives regAt_prefix)

variable {lane : Lane} {ts : List Table}

/-! ## The calls that follow each other -/

/-- A later program keeps the invariant and the steps of an earlier one, and fails only where the earlier one
failed. -/
def Ext (lane : Lane) (ts : List Table) (p q : Prog) : Prop :=
  Good lane ts q ∧ p.steps <+: q.steps ∧ (q.failed = false → p.failed = false)

theorem gives_ext {p q : Prog} {x : Nat} {v : Option Int} (h : Gives lane ts p q x v) : Ext lane ts p q :=
  ⟨h.1, h.2.1, fun f => (h.2.2 f).1⟩

theorem ext_trans {p q r : Prog} (h1 : Ext lane ts p q) (h2 : Ext lane ts q r) : Ext lane ts p r :=
  ⟨h2.1, h1.2.1.trans h2.2.1, fun f => h1.2.2 (h2.2.2 f)⟩

theorem ext_refl {p : Prog} (hg : Good lane ts p) : Ext lane ts p p := ⟨hg, List.prefix_refl _, id⟩

theorem holds_ext {q r : Prog} {x : Nat} {a : Int} (h : Holds lane ts q x a) (g : Ext lane ts q r) :
    Holds lane ts r x a := fun f => by
  obtain ⟨xl, xv⟩ := h (g.2.2 f)
  obtain ⟨t, e⟩ := g.2.1
  refine ⟨by rw [← e]; simp; omega, ?_⟩
  rw [regAt_prefix lane ts g.2.1 xl]
  exact xv

theorem ext_gives {p q : Prog} {x : Nat} {a : Int} (e : Ext lane ts p q) (h : Holds lane ts q x a) :
    Gives lane ts p q x (some a) :=
  ⟨e.1, e.2.1, fun f => ⟨e.2.2 f, (h f).1, fun w hw => by cases hw; exact (h f).2⟩⟩

/-- A later program, then a call that gives a register. -/
theorem ext_then {p q r : Prog} {x : Nat} {v : Option Int} (e : Ext lane ts p q) (g : Gives lane ts q r x v) :
    Gives lane ts p r x v :=
  ⟨g.1, e.2.1.trans g.2.1, fun f => ⟨e.2.2 (g.2.2 f).1, (g.2.2 f).2⟩⟩

/-- The register of a call that gives a value, after a later call. -/
theorem gives_after {p q r : Prog} {x : Nat} {a : Int} (h : Gives lane ts p q x (some a)) (g : Ext lane ts q r) :
    Holds lane ts r x a :=
  holds_ext (gives_holds lane ts h) g

/-! ## The exact double -/

/-- `EdoubleRecord`: the registers of the mantissa and the exponent. The value is `m 2^e`. -/
structure Rec where
  mantissa : Nat
  exponent : Nat

/-- The registers of `r` hold the mantissa `m` and the exponent `e`. -/
def HoldsRec (lane : Lane) (ts : List Table) (p : Prog) (r : Rec) (m e : Int) : Prop :=
  Holds lane ts p r.mantissa m ∧ Holds lane ts p r.exponent e

theorem holdsRec_ext {q r : Prog} {x : Rec} {m e : Int} (h : HoldsRec lane ts q x m e) (g : Ext lane ts q r) :
    HoldsRec lane ts r x m e :=
  ⟨holds_ext h.1 g, holds_ext h.2 g⟩

/-- `edouble_record_constant`: the mantissa, then the exponent, each as a signed constant. -/
def constant (p : Prog) (m e : Int) : Prog × Rec :=
  let a := Record.signed p m
  let b := Record.signed a.1 e
  (b.1, ⟨a.2, b.2⟩)

theorem constant_spec (p : Prog) (hg : Good lane ts p) (m e : Int) (hm : -2 ^ 63 ≤ m ∧ m < 2 ^ 63)
    (he : -2 ^ 63 ≤ e ∧ e < 2 ^ 63) :
    Ext lane ts p (constant p m e).1 ∧ HoldsRec lane ts (constant p m e).1 (constant p m e).2 m e := by
  have a := signed_gives lane ts p hg m hm
  have b := signed_gives lane ts _ a.1 e he
  exact ⟨ext_trans (gives_ext a) (gives_ext b), gives_after a (gives_ext b), gives_holds lane ts b⟩

/-- `edouble_record_negate`. -/
def negate (p : Prog) (r : Rec) : Prog × Rec :=
  let n := Record.negate p r.mantissa
  (n.1, ⟨n.2, r.exponent⟩)

theorem negate_spec (p : Prog) (hg : Good lane ts p) (r : Rec) (m e : Int) (h : HoldsRec lane ts p r m e) :
    Ext lane ts p (negate p r).1 ∧ HoldsRec lane ts (negate p r).1 (negate p r).2 (-m) e := by
  have n := negate_gives lane ts p hg r.mantissa m h.1
  exact ⟨gives_ext n, gives_holds lane ts n, holds_ext h.2 (gives_ext n)⟩

/-- `edouble_record_product`: the product of the mantissas at the sum of the exponents. -/
def product (p : Prog) (a b : Rec) : Prog × Rec :=
  let m := step p .product a.mantissa b.mantissa 0
  let s := step m.1 .sum a.exponent b.exponent 0
  (s.1, ⟨m.2, s.2⟩)

theorem product_spec (p : Prog) (hg : Good lane ts p) (a b : Rec) (A ea B eb : Int) (ha : HoldsRec lane ts p a A ea)
    (hb : HoldsRec lane ts p b B eb) :
    Ext lane ts p (product p a b).1 ∧ HoldsRec lane ts (product p a b).1 (product p a b).2 (A * B) (ea + eb) := by
  have m := bin_gives lane ts p hg .product a.mantissa b.mantissa A B (A * B) ha.1 hb.1 rfl rfl rfl
  have s := bin_gives lane ts _ m.1 .sum a.exponent b.exponent ea eb (ea + eb) (holds_ext ha.2 (gives_ext m))
    (holds_ext hb.2 (gives_ext m)) rfl rfl rfl
  exact ⟨ext_trans (gives_ext m) (gives_ext s), gives_after m (gives_ext s), gives_holds lane ts s⟩

/-! ## The power of a known spread -/

/-- `edouble_record_spread_size`: `|a - b|`. A size above `2^32 - 1` fails the program, and the call gives 0. -/
def spreadSize (p : Prog) (a b : Int) : Prog × Nat :=
  if (a - b).natAbs < 2 ^ 32 then (p, (a - b).natAbs) else ((Record.refused p).1, 0)

theorem spreadSize_spec (p : Prog) (hg : Good lane ts p) (a b : Int) :
    Ext lane ts p (spreadSize p a b).1 ∧
      ((spreadSize p a b).1.failed = false → (spreadSize p a b).2 = (a - b).natAbs) := by
  unfold spreadSize
  by_cases c : (a - b).natAbs < 2 ^ 32
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
    exact ⟨ext_refl hg, fun _ => rfl⟩
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
    exact ⟨gives_ext (Record.refused_gives lane ts p none), fun f => by simp [Record.refused] at f⟩

/-- `exact_record_power_two` over `edouble_record_spread_size`: `2^|a - b|`. -/
def spreadPower (p : Prog) (a b : Int) : Prog × Nat :=
  let s := spreadSize p a b
  Record.powerTwo s.1 s.2

theorem spreadPower_gives (p : Prog) (hg : Good lane ts p) (a b : Int) :
    Gives lane ts p (spreadPower p a b).1 (spreadPower p a b).2 (some (2 ^ (a - b).natAbs)) := by
  obtain ⟨se, sv⟩ := spreadSize_spec p hg a b
  have g := powerTwo_gives lane ts _ se.1 (spreadSize p a b).2
  refine ext_then se (Record.gives_sub lane ts g fun f w h => ?_)
  rw [sv (g.2.2 f).1]
  exact h

/-! ## The line-up of two exponents -/

/-- What `edouble_record_line_up` gives: the lift `2^|e_a - e_b|`, the flag of the larger exponent of `a`, and the
side that the program knows. -/
structure Line where
  prog : Prog
  lift : Nat
  aLarger : Nat
  side : Option Bool

/-- The line-up of two known exponents: a known power and a known flag. -/
def lineKnown (p : Prog) (ka kb : Int) : Line :=
  let l := spreadPower p ka kb
  let c := Record.constant l.1 (if 0 ≤ ka - kb then 1 else 0)
  ⟨c.1, l.2, c.2, some (decide (0 ≤ ka - kb))⟩

/-- The line-up of the exponents of each lane: the spread, the flag `1 - [e_b > e_a]`, and two to the size of the
spread. -/
def lineUnknown (p : Prog) (ae be bits : Nat) : Line :=
  let d := step p .difference ae be 0
  let o := Record.constant d.1 1
  let ab := Record.above o.1 be ae
  let al := step ab.1 .difference o.2 ab.2 0
  let ad := Record.absolute al.1 d.2
  let t := Record.twoTo ad.1 ad.2 bits
  ⟨t.1, t.2, al.2, none⟩

/-- `edouble_record_line_up`. -/
def lineUp (p : Prog) (ae be bits : Nat) : Line :=
  match knownAt p ae, knownAt p be with
  | some ka, some kb => lineKnown p ka kb
  | _, _ => lineUnknown p ae be bits

/-- The contract of a line-up. -/
def LineSpec (lane : Lane) (ts : List Table) (p : Prog) (ea eb : Int) (L : Line) : Prop :=
  Ext lane ts p L.prog ∧ Holds lane ts L.prog L.lift (2 ^ (ea - eb).natAbs) ∧
    Holds lane ts L.prog L.aLarger (if eb ≤ ea then 1 else 0) ∧ (L.side = some true → eb ≤ ea) ∧
    (L.side = some false → ea < eb)

theorem lineKnown_spec (p : Prog) (hg : Good lane ts p) (ea eb : Int) :
    LineSpec lane ts p ea eb (lineKnown p ea eb) := by
  have l := spreadPower_gives p hg ea eb
  have c := constant_gives lane ts _ l.1 (if 0 ≤ ea - eb then 1 else 0) (by split <;> decide)
  refine ⟨ext_trans (gives_ext l) (gives_ext c), gives_after l (gives_ext c),
    holds_value lane ts (gives_holds lane ts c) ?_, fun h => ?_, fun h => ?_⟩
  · by_cases s : 0 ≤ ea - eb
    · rw [ite_eq_left_of_eq_true _ _ (eq_true s), ite_eq_left_of_eq_true _ _ (eq_true (by omega))]
      rfl
    · rw [ite_eq_right_of_eq_false _ _ (eq_false s), ite_eq_right_of_eq_false _ _ (eq_false (by omega))]
      rfl
  · simp only [lineKnown, Option.some.injEq, decide_eq_true_eq] at h
    omega
  · simp only [lineKnown, Option.some.injEq, decide_eq_false_iff_not] at h
    omega

theorem lineUnknown_spec (p : Prog) (hg : Good lane ts p) (ae be bits : Nat) (ea eb : Int)
    (ha : Holds lane ts p ae ea) (hb : Holds lane ts p be eb) (hs : (ea - eb).natAbs < 2 ^ bits) :
    LineSpec lane ts p ea eb (lineUnknown p ae be bits) := by
  have d := bin_gives lane ts p hg .difference ae be ea eb (ea - eb) ha hb rfl rfl rfl
  have o := constant_gives lane ts _ d.1 1 (by decide)
  have ab := above_gives lane ts _ o.1 be ae eb ea (holds_ext hb (ext_trans (gives_ext d) (gives_ext o)))
    (holds_ext ha (ext_trans (gives_ext d) (gives_ext o)))
  have al := bin_gives lane ts _ ab.1 .difference _ _ 1 _ _ (gives_after o (gives_ext ab)) (gives_holds lane ts ab)
    rfl rfl rfl
  have ad := absolute_gives lane ts _ al.1 _ (ea - eb)
    (gives_after d (ext_trans (gives_ext o) (ext_trans (gives_ext ab) (gives_ext al))))
  have t := twoTo_gives lane ts _ ad.1 _ bits (ea - eb).natAbs (gives_holds lane ts ad) hs
  refine ⟨ext_trans (gives_ext d) (ext_trans (gives_ext o) (ext_trans (gives_ext ab) (ext_trans (gives_ext al)
    (ext_trans (gives_ext ad) (gives_ext t))))), gives_holds lane ts t,
    holds_value lane ts (gives_after al (ext_trans (gives_ext ad) (gives_ext t))) ?_,
    fun h => by simp [lineUnknown] at h,
    fun h => by simp [lineUnknown] at h⟩
  by_cases c : ea < eb
  · simp [c, Int.not_le.mpr c]
  · simp [c, Int.not_lt.mp c]

theorem lineUp_spec (p : Prog) (hg : Good lane ts p) (ae be bits : Nat) (ea eb : Int)
    (ha : Holds lane ts p ae ea) (hb : Holds lane ts p be eb) (hs : (ea - eb).natAbs < 2 ^ bits) :
    LineSpec lane ts p ea eb (lineUp p ae be bits) := by
  have un := lineUnknown_spec p hg ae be bits ea eb ha hb hs
  cases hka : knownAt p ae with
  | none => simp only [lineUp, hka]; exact un
  | some ka =>
    cases hkb : knownAt p be with
    | none => simp only [lineUp, hka, hkb]; exact un
    | some kb =>
      simp only [lineUp, hka, hkb]
      obtain ⟨f, ra, _⟩ := known_spec lane ts p hg ae ka hka
      obtain ⟨_, rb, _⟩ := known_spec lane ts p hg be kb hkb
      have e1 : ka = ea := by
        have := (ha f).2
        rw [ra] at this
        exact Option.some.inj this
      have e2 : kb = eb := by
        have := (hb f).2
        rw [rb] at this
        exact Option.some.inj this
      subst e1 e2
      exact lineKnown_spec p hg ka kb

/-- `edouble_record_lined`: the sum at the smaller exponent, with the side of the larger exponent times the lift. -/
def lined (p : Prog) (a b lift aLarger : Nat) : Option Bool → Prog × Nat
  | some true =>
    let pr := step p .product a lift 0
    step pr.1 .sum pr.2 b 0
  | some false =>
    let pr := step p .product b lift 0
    step pr.1 .sum a pr.2 0
  | none =>
    let pa := step p .product a lift 0
    let sa := step pa.1 .sum pa.2 b 0
    let pb := step sa.1 .product b lift 0
    let sb := step pb.1 .sum a pb.2 0
    Record.select sb.1 aLarger sa.2 sb.2

theorem lined_spec (p : Prog) (hg : Good lane ts p) (a b lift aLarger : Nat) (side : Option Bool) (A B L F : Int)
    (ha : Holds lane ts p a A) (hb : Holds lane ts p b B) (hl : Holds lane ts p lift L)
    (hf : Holds lane ts p aLarger F) (h01 : F = 0 ∨ F = 1) (st : side = some true → F = 1)
    (sf : side = some false → F = 0) :
    Gives lane ts p (lined p a b lift aLarger side).1 (lined p a b lift aLarger side).2
      (some (if F = 1 then A * L + B else A + B * L)) := by
  rcases side with _ | _ | _
  · have pa := bin_gives lane ts p hg .product a lift A L (A * L) ha hl rfl rfl rfl
    have sa := bin_gives lane ts _ pa.1 .sum _ b _ B (A * L + B) (gives_holds lane ts pa) (holds_ext hb (gives_ext pa))
      rfl rfl rfl
    have e1 := ext_trans (gives_ext pa) (gives_ext sa)
    have pb := bin_gives lane ts _ sa.1 .product b lift B L (B * L) (holds_ext hb e1) (holds_ext hl e1) rfl rfl rfl
    have e2 := ext_trans e1 (gives_ext pb)
    have sb := bin_gives lane ts _ pb.1 .sum a _ A _ (A + B * L) (holds_ext ha e2) (gives_holds lane ts pb) rfl rfl
      rfl
    have e3 := ext_trans (gives_ext pb) (gives_ext sb)
    have se := select_gives lane ts _ sb.1 aLarger _ _ F (A * L + B) (A + B * L) (holds_ext hf (ext_trans e1 e3)) h01
      (gives_after sa e3) (gives_holds lane ts sb)
    exact ext_gives (ext_trans (ext_trans e1 e3) (gives_ext se)) (gives_holds lane ts se)
  · have F0 := sf rfl
    have pr := bin_gives lane ts p hg .product b lift B L (B * L) hb hl rfl rfl rfl
    have s := bin_gives lane ts _ pr.1 .sum a _ A _ (A + B * L) (holds_ext ha (gives_ext pr)) (gives_holds lane ts pr)
      rfl rfl rfl
    refine ext_gives (ext_trans (gives_ext pr) (gives_ext s)) (holds_value lane ts (gives_holds lane ts s) ?_)
    rw [F0]
    rfl
  · have F1 := st rfl
    have pr := bin_gives lane ts p hg .product a lift A L (A * L) ha hl rfl rfl rfl
    have s := bin_gives lane ts _ pr.1 .sum _ b _ B (A * L + B) (gives_holds lane ts pr) (holds_ext hb (gives_ext pr))
      rfl rfl rfl
    refine ext_gives (ext_trans (gives_ext pr) (gives_ext s)) (holds_value lane ts (gives_holds lane ts s) ?_)
    rw [F1]
    rfl

/-! ## The sum -/

/-- `edouble_record_sum`: the mantissas at the smaller exponent. -/
def sum (p : Prog) (a b : Rec) (bits : Nat) : Prog × Rec :=
  let u := lineUp p a.exponent b.exponent bits
  let m := lined u.prog a.mantissa b.mantissa u.lift u.aLarger u.side
  let e := Record.select m.1 u.aLarger b.exponent a.exponent
  (e.1, ⟨m.2, e.2⟩)

/-- The mantissa of the sum of `A 2^ea` and `B 2^eb` at the smaller exponent. -/
def sumAt (A ea B eb : Int) : Int := A * 2 ^ (ea - min ea eb).toNat + B * 2 ^ (eb - min ea eb).toNat

/-- The sum, from the contract of its line-up. -/
theorem sum_line (p : Prog) (a b : Rec) (bits : Nat) (A ea B eb : Int) (ha : HoldsRec lane ts p a A ea)
    (hb : HoldsRec lane ts p b B eb) (hl : LineSpec lane ts p ea eb (lineUp p a.exponent b.exponent bits)) :
    Ext lane ts p (sum p a b bits).1 ∧ HoldsRec lane ts (sum p a b bits).1 (sum p a b bits).2 (sumAt A ea B eb)
      (min ea eb) := by
  unfold sum
  dsimp only
  obtain ⟨ue, ul, uf, ut, uf'⟩ := hl
  generalize lineUp p a.exponent b.exponent bits = u at ue ul uf ut uf' ⊢
  have h01 : (if eb ≤ ea then (1 : Int) else 0) = 0 ∨ (if eb ≤ ea then (1 : Int) else 0) = 1 := by
    split <;> simp
  have m := lined_spec u.prog ue.1 a.mantissa b.mantissa u.lift u.aLarger u.side A B _ _ (holds_ext ha.1 ue)
    (holds_ext hb.1 ue) ul uf h01 (fun h => by rw [ite_eq_left_of_eq_true _ _ (eq_true (ut h))])
    (fun h => by rw [ite_eq_right_of_eq_false _ _ (eq_false (Int.not_le.mpr (uf' h)))])
  have se := select_gives lane ts _ m.1 u.aLarger b.exponent a.exponent _ eb ea (holds_ext uf (gives_ext m)) h01
    (holds_ext hb.2 (ext_trans ue (gives_ext m))) (holds_ext ha.2 (ext_trans ue (gives_ext m)))
  refine ⟨ext_trans ue (ext_trans (gives_ext m) (gives_ext se)), holds_value lane ts (gives_after m (gives_ext se)) ?_,
    holds_value lane ts (gives_holds lane ts se) ?_⟩
  · unfold sumAt
    by_cases c : eb ≤ ea
    · have n1 : (ea - eb).natAbs = (ea - min ea eb).toNat := by omega
      have n2 : (eb - min ea eb).toNat = 0 := by omega
      simp only [c, ↓reduceIte, n1, n2, Int.pow_zero, Int.mul_one]
    · have n1 : (ea - eb).natAbs = (eb - min ea eb).toNat := by omega
      have n2 : (ea - min ea eb).toNat = 0 := by omega
      simp only [c, ↓reduceIte, n1, n2, Int.pow_zero, Int.mul_one]
      simp
  · by_cases c : eb ≤ ea
    · simp only [c, ↓reduceIte]
      omega
    · simp only [c, ↓reduceIte]
      omega

theorem sum_spec (p : Prog) (hg : Good lane ts p) (a b : Rec) (bits : Nat) (A ea B eb : Int)
    (ha : HoldsRec lane ts p a A ea) (hb : HoldsRec lane ts p b B eb) (hs : (ea - eb).natAbs < 2 ^ bits) :
    Ext lane ts p (sum p a b bits).1 ∧ HoldsRec lane ts (sum p a b bits).1 (sum p a b bits).2 (sumAt A ea B eb)
      (min ea eb) :=
  sum_line p a b bits A ea B eb ha hb (lineUp_spec p hg a.exponent b.exponent bits ea eb ha.2 hb.2 hs)

/-- `edouble_record_difference`: the sum with `b` negated. -/
def difference (p : Prog) (a b : Rec) (bits : Nat) : Prog × Rec :=
  let n := negate p b
  sum n.1 a n.2 bits

theorem difference_spec (p : Prog) (hg : Good lane ts p) (a b : Rec) (bits : Nat) (A ea B eb : Int)
    (ha : HoldsRec lane ts p a A ea) (hb : HoldsRec lane ts p b B eb) (hs : (ea - eb).natAbs < 2 ^ bits) :
    Ext lane ts p (difference p a b bits).1 ∧
      HoldsRec lane ts (difference p a b bits).1 (difference p a b bits).2 (sumAt A ea (-B) eb) (min ea eb) := by
  obtain ⟨ne, nh⟩ := negate_spec p hg b B eb hb
  obtain ⟨se, sh⟩ := sum_spec _ ne.1 a _ bits A ea (-B) eb (holdsRec_ext ha ne) nh hs
  exact ⟨ext_trans ne se, sh⟩

/-- `edouble_record_above`: 1 where the mantissa of the difference is above 0. -/
def above (p : Prog) (a b : Rec) (bits : Nat) : Prog × Nat :=
  let d := difference p a b bits
  let z := Record.constant d.1 0
  Record.above z.1 d.2.mantissa z.2

theorem above_spec (p : Prog) (hg : Good lane ts p) (a b : Rec) (bits : Nat) (A ea B eb : Int)
    (ha : HoldsRec lane ts p a A ea) (hb : HoldsRec lane ts p b B eb) (hs : (ea - eb).natAbs < 2 ^ bits) :
    Gives lane ts p (above p a b bits).1 (above p a b bits).2
      (some (if B * 2 ^ (eb - min ea eb).toNat < A * 2 ^ (ea - min ea eb).toNat then 1 else 0)) := by
  obtain ⟨de, dh⟩ := difference_spec p hg a b bits A ea B eb ha hb hs
  have z := constant_gives lane ts _ de.1 0 (by decide)
  have ab := above_gives lane ts _ z.1 _ _ _ 0 (holds_ext dh.1 (gives_ext z)) (gives_holds lane ts z)
  refine ext_gives (ext_trans de (ext_trans (gives_ext z) (gives_ext ab)))
    (holds_value lane ts (gives_holds lane ts ab) ?_)
  unfold sumAt
  simp only [Int.neg_mul]
  by_cases c : B * 2 ^ (eb - min ea eb).toNat < A * 2 ^ (ea - min ea eb).toNat
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c), ite_eq_left_of_eq_true _ _ (eq_true (by omega))]
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c), ite_eq_right_of_eq_false _ _ (eq_false (by omega))]

/-! ## The floor and the ceiling -/

/-- `edouble_record_floor_ceiling`: the quotient toward zero, less 1 where the remainder over `d` is below zero and
more 1 where it is above. -/
def floorCeiling (p : Prog) (n d : Nat) : Prog × Nat × Nat :=
  let q := step p .quotient n d 0
  let r := step q.1 .remainder n d 0
  let z := Record.constant r.1 0
  let c1 := step z.1 .compare r.2 z.2 0
  let c2 := step c1.1 .compare d z.2 0
  let dr := step c2.1 .product c1.2 c2.2 0
  let a1 := Record.above dr.1 z.2 dr.2
  let fl := step a1.1 .difference q.2 a1.2 0
  let a2 := Record.above fl.1 dr.2 z.2
  let ce := step a2.1 .sum q.2 a2.2 0
  (ce.1, fl.2, ce.2)

/-- The floor and the ceiling of `n / d` in the cross form: `d d` is above 0. -/
def FloorOf (n d f : Int) : Prop := f * d * d ≤ n * d ∧ n * d < (f + 1) * d * d

def CeilingOf (n d c : Int) : Prop := (c - 1) * d * d < n * d ∧ n * d ≤ c * d * d

theorem sign_mul_neg (r d : Int) : r.sign * d.sign < 0 ↔ r * d < 0 := by
  rw [← Int.sign_mul]
  rcases Int.lt_trichotomy (r * d) 0 with c | c | c
  · rw [Int.sign_eq_neg_one_of_neg c]
    simp [c]
  · rw [c]
    simp
  · rw [Int.sign_eq_one_of_pos c]
    simp [Int.not_lt.mpr (Int.le_of_lt c)]

theorem sign_mul_pos (r d : Int) : 0 < r.sign * d.sign ↔ 0 < r * d := by
  rw [← Int.sign_mul]
  rcases Int.lt_trichotomy (r * d) 0 with c | c | c
  · rw [Int.sign_eq_neg_one_of_neg c]
    simp [Int.not_lt.mpr (Int.le_of_lt c)]
  · rw [c]
    simp
  · rw [Int.sign_eq_one_of_pos c]
    simp [c]

/-- The remainder toward zero times `d` lies strictly between `-d d` and `d d`. -/
theorem tmod_mul_bound (n d : Int) (hd : d ≠ 0) : -(d * d) < n.tmod d * d ∧ n.tmod d * d < d * d := by
  have lt : (n.tmod d).natAbs < d.natAbs := by
    rw [Int.natAbs_tmod]
    exact Nat.mod_lt _ (Int.natAbs_pos.mpr hd)
  have lt' : ((n.tmod d).natAbs : Int) < (d.natAbs : Int) := Int.ofNat_lt.mpr lt
  rw [Record.natAbs_cast, Record.natAbs_cast] at lt'
  generalize n.tmod d = t at lt'
  by_cases bp : 0 < d
  · have h1 : -d < t ∧ t < d := by split at lt' <;> (try split at lt') <;> omega
    exact ⟨by have := Int.mul_lt_mul_of_pos_right h1.1 bp; grind, Int.mul_lt_mul_of_pos_right h1.2 bp⟩
  · have bn : d < 0 := by omega
    have h1 : d < t ∧ t < -d := by split at lt' <;> (try split at lt') <;> omega
    exact ⟨by have := Int.mul_lt_mul_of_neg_right h1.2 bn; grind, by have := Int.mul_lt_mul_of_neg_right h1.1 bn; grind⟩

theorem floor_value (n d : Int) (hd : d ≠ 0) :
    FloorOf n d (n.tdiv d - if (n.tmod d).sign * d.sign < 0 then 1 else 0) ∧
      CeilingOf n d (n.tdiv d + if 0 < (n.tmod d).sign * d.sign then 1 else 0) := by
  have e := Int.tdiv_mul_add_tmod n d
  have tb := tmod_mul_bound n d hd
  simp only [sign_mul_neg, sign_mul_pos]
  generalize n.tmod d = t at e tb ⊢
  generalize n.tdiv d = q at e
  have nd : n * d = q * d * d + t * d := by rw [← e]; grind
  unfold FloorOf CeilingOf
  rw [nd]
  generalize hP : t * d = P at tb
  generalize hD : d * d = D at tb
  have qd : ∀ x : Int, x * d * d = x * D := fun x => by rw [← hD, Int.mul_assoc]
  simp only [qd]
  have lin : ∀ x : Int, (x + 1) * D = x * D + D ∧ (x - 1) * D = x * D - D := fun x =>
    ⟨by rw [Int.add_mul, Int.one_mul], by rw [Int.sub_mul, Int.one_mul]⟩
  by_cases c1 : P < 0
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c1), ite_eq_right_of_eq_false _ _ (eq_false (by omega))]
    simp only [Int.add_zero, Int.sub_add_cancel, (lin q).2]
    omega
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c1)]
    by_cases c2 : 0 < P
    · rw [ite_eq_left_of_eq_true _ _ (eq_true c2)]
      simp only [Int.sub_zero, Int.add_sub_cancel, (lin q).1]
      omega
    · rw [ite_eq_right_of_eq_false _ _ (eq_false c2)]
      simp only [Int.sub_zero, Int.add_zero, (lin q).1, (lin q).2]
      omega

theorem floorCeiling_spec (p : Prog) (hg : Good lane ts p) (n d : Nat) (N D : Int) (hn : Holds lane ts p n N)
    (hd : Holds lane ts p d D) (h0 : D ≠ 0) :
    Ext lane ts p (floorCeiling p n d).1 ∧
      Holds lane ts (floorCeiling p n d).1 (floorCeiling p n d).2.1
        (N.tdiv D - if (N.tmod D).sign * D.sign < 0 then 1 else 0) ∧
      Holds lane ts (floorCeiling p n d).1 (floorCeiling p n d).2.2
        (N.tdiv D + if 0 < (N.tmod D).sign * D.sign then 1 else 0) := by
  have q := bin_gives lane ts p hg .quotient n d N D (N.tdiv D) hn hd rfl rfl (by simp [Record.opResult, h0])
  have r := bin_gives lane ts _ q.1 .remainder n d N D (N.tmod D) (holds_ext hn (gives_ext q))
    (holds_ext hd (gives_ext q)) rfl rfl (by simp [Record.opResult, h0])
  have z := constant_gives lane ts _ r.1 0 (by decide)
  have c1 := bin_gives lane ts _ z.1 .compare _ _ (N.tmod D) 0 (N.tmod D).sign (gives_after r (gives_ext z))
    (gives_holds lane ts z) rfl rfl (by simp [Record.opResult])
  have c2 := bin_gives lane ts _ c1.1 .compare d _ D 0 D.sign
    (holds_ext hd (ext_trans (gives_ext q) (ext_trans (gives_ext r) (ext_trans (gives_ext z) (gives_ext c1)))))
    (gives_after z (gives_ext c1)) rfl rfl (by simp [Record.opResult])
  have dr := bin_gives lane ts _ c2.1 .product _ _ _ _ ((N.tmod D).sign * D.sign) (gives_after c1 (gives_ext c2))
    (gives_holds lane ts c2) rfl rfl rfl
  have zd := ext_trans (gives_ext c1) (ext_trans (gives_ext c2) (gives_ext dr))
  have a1 := above_gives lane ts _ dr.1 _ _ 0 _ (gives_after z zd) (gives_holds lane ts dr)
  have qa := ext_trans (gives_ext r) (ext_trans (gives_ext z) (ext_trans zd (gives_ext a1)))
  have fl := bin_gives lane ts _ a1.1 .difference _ _ (N.tdiv D) _ _ (gives_after q qa) (gives_holds lane ts a1) rfl rfl
    rfl
  have a2 := above_gives lane ts _ fl.1 _ _ _ 0 (gives_after dr (ext_trans (gives_ext a1) (gives_ext fl)))
    (gives_after z (ext_trans zd (ext_trans (gives_ext a1) (gives_ext fl))))
  have ce := bin_gives lane ts _ a2.1 .sum _ _ (N.tdiv D) _ _ (gives_after q (ext_trans qa (ext_trans (gives_ext fl)
    (gives_ext a2)))) (gives_holds lane ts a2) rfl rfl rfl
  refine ⟨ext_trans (gives_ext q) (ext_trans qa (ext_trans (gives_ext fl) (ext_trans (gives_ext a2) (gives_ext ce)))),
    holds_value lane ts (gives_after fl (ext_trans (gives_ext a2) (gives_ext ce))) ?_,
    holds_value lane ts (gives_holds lane ts ce) ?_⟩
  · by_cases c : (N.tmod D).sign * D.sign < 0 <;> simp [c]
  · by_cases c : 0 < (N.tmod D).sign * D.sign <;> simp [c]

/-! ## The shift of a cut -/

/-- The loop of `edouble_record_shift`, from the bit `bit - 1` down. It tries the shift and its power with `2^bit`
more, and keeps them where the magnitude reaches `half` times the power that it tries. -/
def shiftStep (p : Prog) (mag half one bit sh pw : Nat) : Prog × Nat × Nat :=
  let pt := Record.powerTwo p (2 ^ bit % 2 ^ 32)
  let tr := step pt.1 .product pw pt.2 0
  let hm := step tr.1 .product half tr.2 0
  let df := step hm.1 .difference hm.2 one 0
  let rc := Record.above df.1 mag df.2
  let cs := Record.constant rc.1 (2 ^ bit % 2 ^ 32)
  let pr := step cs.1 .product rc.2 cs.2 0
  let sm := step pr.1 .sum sh pr.2 0
  let se := Record.select sm.1 rc.2 tr.2 pw
  (se.1, sm.2, se.2)

/-- The loop of `edouble_record_shift`, one step for each bit from the top. -/
def shiftLoop (p : Prog) (mag half one : Nat) : Nat → Nat → Nat → Prog × Nat × Nat
  | 0, sh, pw => (p, sh, pw)
  | bit + 1, sh, pw =>
    let s := shiftStep p mag half one bit sh pw
    shiftLoop s.1 mag half one bit s.2.1 s.2.2

/-- `edouble_record_shift`: `half` is `2^(width - 1)`, and the shift and its power start at 0 and 1. A width of 0 or a
range above 32 bits fails the program. -/
def shift (p : Prog) (mag width range : Nat) : Prog × Nat × Nat :=
  if width = 0 ∨ 32 < range then ((Record.refused p).1, 0, 0) else
  let h := Record.powerTwo p (width - 1)
  let o := Record.constant h.1 1
  let z := Record.constant o.1 0
  shiftLoop z.1 mag h.2 o.2 range z.2 o.2

/-- The bounds of the search: the shift `K` reaches `half 2^K` or is 0, and the magnitude is below `half 2^(K + 2^bit)`
or that shift passes the range. -/
def Search (M H : Int) (R K bit : Nat) : Prop :=
  K + 2 ^ bit ≤ 2 ^ R ∧ (K + 2 ^ bit = 2 ^ R ∨ M < H * 2 ^ (K + 2 ^ bit)) ∧ (K = 0 ∨ H * 2 ^ K ≤ M)

/-- A step of the search keeps its bounds with one bit less. -/
theorem shiftStep_spec (mag half one : Nat) (M H : Int) (R bit : Nat) (p : Prog) (sh pw K : Nat) (hg : Good lane ts p)
    (hb : bit + 1 ≤ 32) (hm : Holds lane ts p mag M) (hh : Holds lane ts p half H) (h1 : Holds lane ts p one 1)
    (hs : Holds lane ts p sh K) (hp : Holds lane ts p pw (2 ^ K)) (se : Search M H R K (bit + 1)) :
    ∃ K' : Nat, Ext lane ts p (shiftStep p mag half one bit sh pw).1 ∧
      Holds lane ts (shiftStep p mag half one bit sh pw).1 (shiftStep p mag half one bit sh pw).2.1 K' ∧
      Holds lane ts (shiftStep p mag half one bit sh pw).1 (shiftStep p mag half one bit sh pw).2.2 (2 ^ K') ∧
      Search M H R K' bit := by
  have m : 2 ^ bit % 2 ^ 32 = 2 ^ bit := Nat.mod_eq_of_lt (Nat.pow_lt_pow_right (by decide) (by omega))
  have pt := powerTwo_gives lane ts p hg (2 ^ bit % 2 ^ 32)
  have ptv : Holds lane ts _ _ ((2 : Int) ^ 2 ^ bit) := holds_value lane ts (gives_holds lane ts pt) (by rw [m])
  have tr := bin_gives lane ts _ pt.1 .product pw _ (2 ^ K) (2 ^ 2 ^ bit) (2 ^ (K + 2 ^ bit))
    (holds_ext hp (gives_ext pt))
    ptv rfl rfl (by rw [Int.pow_add]; rfl)
  have e1 := ext_trans (gives_ext pt) (gives_ext tr)
  have hmul := bin_gives lane ts _ tr.1 .product half _ H _ (H * 2 ^ (K + 2 ^ bit)) (holds_ext hh e1)
    (gives_holds lane ts tr) rfl rfl rfl
  have df := bin_gives lane ts _ hmul.1 .difference _ one _ 1 (H * 2 ^ (K + 2 ^ bit) - 1) (gives_holds lane ts hmul)
    (holds_ext h1 (ext_trans e1 (gives_ext hmul))) rfl rfl rfl
  have e2 := ext_trans e1 (ext_trans (gives_ext hmul) (gives_ext df))
  have rc := above_gives lane ts _ df.1 mag _ M _ (holds_ext hm e2) (gives_holds lane ts df)
  have cs := constant_gives lane ts _ rc.1 (2 ^ bit % 2 ^ 32)
    (by rw [m]; exact Nat.pow_lt_pow_right (by decide) (by omega))
  have csv : Holds lane ts _ _ ((2 ^ bit : Nat) : Int) := holds_value lane ts (gives_holds lane ts cs) (by rw [m])
  have F01 : (if H * 2 ^ (K + 2 ^ bit) - 1 < M then (1 : Int) else 0) = 0 ∨
      (if H * 2 ^ (K + 2 ^ bit) - 1 < M then (1 : Int) else 0) = 1 := by split <;> simp
  have pr := bin_gives lane ts _ cs.1 .product _ _ _ _ _ (gives_after rc (gives_ext cs)) csv rfl rfl rfl
  have e3 := ext_trans (gives_ext rc) (ext_trans (gives_ext cs) (gives_ext pr))
  have sm := bin_gives lane ts _ pr.1 .sum sh _ K _ _ (holds_ext hs (ext_trans e2 e3)) (gives_holds lane ts pr) rfl
    rfl rfl
  have e4 := ext_trans (gives_ext pr) (gives_ext sm)
  have sel := select_gives lane ts _ sm.1 _ _ pw _ _ (2 ^ K) (gives_after rc (ext_trans (gives_ext cs) e4)) F01
    (gives_after tr (ext_trans (ext_trans (gives_ext hmul) (gives_ext df)) (ext_trans e3 (gives_ext sm))))
    (holds_ext hp (ext_trans e2 (ext_trans e3 (gives_ext sm))))
  have e5 := ext_trans e2 (ext_trans e3 (ext_trans (gives_ext sm) (gives_ext sel)))
  have pw2 : (2 : Nat) ^ (bit + 1) = 2 ^ bit + 2 ^ bit := by rw [Nat.pow_succ]; omega
  by_cases r : H * 2 ^ (K + 2 ^ bit) ≤ M
  · have c : H * 2 ^ (K + 2 ^ bit) - 1 < M := by omega
    exact ⟨K + 2 ^ bit, e5, holds_value lane ts (gives_after sm (gives_ext sel)) (by simp [c]),
      holds_value lane ts (gives_holds lane ts sel) (by simp [c]),
      ⟨by have := se.1; omega, by rw [show K + 2 ^ bit + 2 ^ bit = K + 2 ^ (bit + 1) by omega]; exact se.2.1,
        Or.inr (by exact_mod_cast r)⟩⟩
  · have c : ¬ H * 2 ^ (K + 2 ^ bit) - 1 < M := by omega
    exact ⟨K, e5, holds_value lane ts (gives_after sm (gives_ext sel)) (by simp [c]),
      holds_value lane ts (gives_holds lane ts sel) (by simp [c]), ⟨by have := se.1; omega, Or.inr (by omega), se.2.2⟩⟩


theorem shiftLoop_spec (mag half one : Nat) (M H : Int) (R : Nat) :
    ∀ (bit : Nat) (p : Prog) (sh pw K : Nat), Good lane ts p → bit ≤ 32 → Holds lane ts p mag M →
      Holds lane ts p half H → Holds lane ts p one 1 → Holds lane ts p sh K → Holds lane ts p pw (2 ^ K) →
      Search M H R K bit →
      ∃ K' : Nat, Ext lane ts p (shiftLoop p mag half one bit sh pw).1 ∧
        Holds lane ts (shiftLoop p mag half one bit sh pw).1 (shiftLoop p mag half one bit sh pw).2.1 K' ∧
        Holds lane ts (shiftLoop p mag half one bit sh pw).1 (shiftLoop p mag half one bit sh pw).2.2 (2 ^ K') ∧
        Search M H R K' 0
  | 0, p, sh, pw, K, hg, _, _, _, _, hs, hp, se => ⟨K, ext_refl hg, hs, hp, se⟩
  | bit + 1, p, sh, pw, K, hg, hb, hm, hh, h1, hs, hp, se => by
    obtain ⟨K1, a1, b1, c1, d1⟩ := shiftStep_spec mag half one M H R bit p sh pw K hg hb hm hh h1 hs hp se
    obtain ⟨K', a, b, c, d⟩ := shiftLoop_spec mag half one M H R bit _ _ _ K1 a1.1 (by omega) (holds_ext hm a1)
      (holds_ext hh a1) (holds_ext h1 a1) b1 c1 d1
    exact ⟨K', ext_trans a1 a, b, c, d⟩

/-- Where the program has not failed, the width is 1 bit or more and the search keeps its bounds. -/
theorem shift_spec (p : Prog) (hg : Good lane ts p) (mag width range : Nat) (M : Int) (hm : Holds lane ts p mag M) :
    ∃ K : Nat, Ext lane ts p (shift p mag width range).1 ∧
      Holds lane ts (shift p mag width range).1 (shift p mag width range).2.1 K ∧
      Holds lane ts (shift p mag width range).1 (shift p mag width range).2.2 (2 ^ K) ∧
      ((shift p mag width range).1.failed = false → 1 ≤ width ∧ Search M (2 ^ (width - 1)) range K 0) := by
  unfold shift
  by_cases refuse : width = 0 ∨ 32 < range
  · rw [ite_eq_left_of_eq_true _ _ (eq_true refuse)]
    exact ⟨0, gives_ext (Record.refused_gives lane ts p none), fun g => by simp [Record.refused] at g,
      fun g => by simp [Record.refused] at g, fun g => by simp [Record.refused] at g⟩
  rw [ite_eq_right_of_eq_false _ _ (eq_false refuse)]
  have hr : range ≤ 32 := by omega
  have hw : 1 ≤ width := by omega
  dsimp only
  have h := powerTwo_gives lane ts p hg (width - 1)
  have o := constant_gives lane ts _ h.1 1 (by decide)
  have z := constant_gives lane ts _ o.1 0 (by decide)
  have e := ext_trans (gives_ext h) (ext_trans (gives_ext o) (gives_ext z))
  obtain ⟨K, a, b, c, d⟩ := shiftLoop_spec mag _ _ M (2 ^ (width - 1)) range range _ _ _ 0 z.1 hr (holds_ext hm e)
    (gives_after h (ext_trans (gives_ext o) (gives_ext z))) (gives_after o (gives_ext z)) (gives_holds lane ts z)
    (holds_value lane ts (gives_after o (gives_ext z)) (by simp)) ⟨by omega, Or.inl (by omega), Or.inl rfl⟩
  exact ⟨K, ext_trans e a, b, c, fun _ => ⟨hw, d⟩⟩

/-- Below `2^(width + 2^range - 1)`, the magnitude lies below `2^(width + K)`. -/
theorem search_below (M : Int) (width range K : Nat) (hw : 1 ≤ width) (s : Search M (2 ^ (width - 1)) range K 0)
    (hM : M < 2 ^ (width + 2 ^ range - 1)) : M < 2 ^ (width + K) := by
  have e : ∀ j, (2 : Int) ^ (width - 1) * 2 ^ j = 2 ^ (width - 1 + j) := fun j => by rw [Int.pow_add]
  rcases s.2.1 with h | h
  · rw [show width + K = width + 2 ^ range - 1 by simp at h; omega]
    exact hM
  · rw [e, show width - 1 + (K + 2 ^ 0) = width + K by simp; omega] at h
    exact h

/-- The floor and the ceiling of `floorCeiling`, in the cross form. -/
theorem floorCeiling_gives (p : Prog) (hg : Good lane ts p) (n d : Nat) (N D : Int) (hn : Holds lane ts p n N)
    (hd : Holds lane ts p d D) (h0 : D ≠ 0) :
    Ext lane ts p (floorCeiling p n d).1 ∧ ∃ f c, Holds lane ts (floorCeiling p n d).1 (floorCeiling p n d).2.1 f ∧
      Holds lane ts (floorCeiling p n d).1 (floorCeiling p n d).2.2 c ∧ FloorOf N D f ∧ CeilingOf N D c :=
  have s := floorCeiling_spec p hg n d N D hn hd h0
  ⟨s.1, _, _, s.2.1, s.2.2, (floor_value N D h0).1, (floor_value N D h0).2⟩

/-- Over `d` above 0, a value strictly within `W d` in size has its floor in `[-W, W)`. -/
theorem floor_bounds (n d f W : Int) (hd : 0 < d) (h : FloorOf n d f) (hn : -(W * d) < n ∧ n < W * d) :
    -W ≤ f ∧ f < W := by
  have a : f * d ≤ n := (Int.mul_le_mul_right hd).mp h.1
  have b : n < (f + 1) * d := (Int.mul_lt_mul_right hd).mp h.2
  constructor
  · have c : -W * d < (f + 1) * d := by rw [Int.neg_mul]; exact Int.lt_trans hn.1 b
    have := (Int.mul_lt_mul_right hd).mp c
    omega
  · exact (Int.mul_lt_mul_right hd).mp (Int.lt_of_le_of_lt a hn.2)

/-- Over `d` above 0, a value strictly within `W d` in size has its ceiling in `(-W, W]`. -/
theorem ceiling_bounds (n d c W : Int) (hd : 0 < d) (h : CeilingOf n d c) (hn : -(W * d) < n ∧ n < W * d) :
    -W < c ∧ c ≤ W := by
  have a : (c - 1) * d < n := (Int.mul_lt_mul_right hd).mp h.1
  have b : n ≤ c * d := (Int.mul_le_mul_right hd).mp h.2
  constructor
  · have e : -W * d < c * d := by rw [Int.neg_mul]; exact Int.lt_of_lt_of_le hn.1 b
    exact (Int.mul_lt_mul_right hd).mp e
  · have := (Int.mul_lt_mul_right hd).mp (Int.lt_trans a hn.2)
    omega

/-! ## Bounded values -/

/-- `EdoubleRecordInterval`: the registers of the lower end, the upper end and the exponent. -/
structure Interval where
  down : Nat
  up : Nat
  exponent : Nat

/-- The registers of `v` hold the ends `d` and `u` and the exponent `e`. -/
def HoldsI (lane : Lane) (ts : List Table) (p : Prog) (v : Interval) (d u e : Int) : Prop :=
  Holds lane ts p v.down d ∧ Holds lane ts p v.up u ∧ Holds lane ts p v.exponent e

theorem holdsI_ext {q r : Prog} {v : Interval} {d u e : Int} (h : HoldsI lane ts q v d u e) (g : Ext lane ts q r) :
    HoldsI lane ts r v d u e :=
  ⟨holds_ext h.1 g, holds_ext h.2.1 g, holds_ext h.2.2 g⟩

/-- `edouble_record_interval_of`: an exact value, both ends its mantissa. -/
def intervalOf (r : Rec) : Interval := ⟨r.mantissa, r.mantissa, r.exponent⟩

theorem intervalOf_spec {p : Prog} {r : Rec} {m e : Int} (h : HoldsRec lane ts p r m e) :
    HoldsI lane ts p (intervalOf r) m m e :=
  ⟨h.1, h.1, h.2⟩

/-! ## The cut -/

/-- `edouble_record_interval_cut`: the shift of the larger end in size. Then the floor of the lower end and the
ceiling of the upper end over its power, each wrapped to `width + 2` bits. -/
def intervalCut (p : Prog) (v : Interval) (width range : Nat) : Prog × Interval :=
  let ad := Record.absolute p v.down
  let au := Record.absolute ad.1 v.up
  let mx := Record.maxOf au.1 ad.2 au.2
  let sh := shift mx.1 mx.2 width range
  let fd := floorCeiling sh.1 v.down sh.2.2
  let fu := floorCeiling fd.1 v.up sh.2.2
  let wd := Record.wrap fu.1 fd.2.1 (width + 2)
  let wu := Record.wrap wd.1 fu.2.2 (width + 2)
  let ex := step wu.1 .sum v.exponent sh.2.1 0
  (ex.1, ⟨wd.2, wu.2, ex.2⟩)

/-- Within `[-2^width, 2^width]`, a value keeps its value through a wrap to `width + 2` bits. -/
theorem wrap_two (a : Int) (width : Nat) (h : -(2 : Int) ^ width ≤ a ∧ a ≤ 2 ^ width) :
    a.bmod (2 ^ (width + 2)) = a := by
  apply Record.wrap_keeps a (width + 2) (by omega)
  have t : (2 : Int) ^ (width + 2 - 1) = 2 * 2 ^ width := by
    rw [show width + 2 - 1 = width + 1 by omega, Int.pow_succ, Int.mul_comm]
  have p : (0 : Int) < 2 ^ width := Int.pow_pos (by decide)
  rw [t]
  omega

set_option maxRecDepth 4000 in
/-- The contract of the cut. Where the program has not failed, and for ends below `2^(width + 2^range - 1)` in size,
the cut finds a shift `K`. The ends become the floor of the lower end and the ceiling of the upper end over `2^K`,
within `2^width` in size, at the exponent `e + K`. A shift above 0 rests on an end of `2^(width - 1 + K)` or more in
size. -/
theorem intervalCut_spec (p : Prog) (hg : Good lane ts p) (v : Interval) (width range : Nat) (Dn Up e : Int)
    (h : HoldsI lane ts p v Dn Up e)
    (hd : Dn.natAbs < 2 ^ (width + 2 ^ range - 1)) (hu : Up.natAbs < 2 ^ (width + 2 ^ range - 1)) :
    Ext lane ts p (intervalCut p v width range).1 ∧ ((intervalCut p v width range).1.failed = false →
    ∃ (K : Nat) (d u : Int),
      HoldsI lane ts (intervalCut p v width range).1 (intervalCut p v width range).2 d u (e + K) ∧
      FloorOf Dn (2 ^ K) d ∧ CeilingOf Up (2 ^ K) u ∧ -2 ^ width ≤ d ∧ d ≤ 2 ^ width ∧ -2 ^ width ≤ u ∧
      u ≤ 2 ^ width ∧ (K = 0 ∨ 2 ^ (width - 1) * 2 ^ K ≤ max (Dn.natAbs : Int) (Up.natAbs : Int))) := by
  have ad := absolute_gives lane ts p hg v.down Dn h.1
  have au := absolute_gives lane ts _ ad.1 v.up Up (holds_ext h.2.1 (gives_ext ad))
  have mx := Record.maxOf_gives lane ts _ au.1 _ _ _ _ (gives_after ad (gives_ext au)) (gives_holds lane ts au)
  obtain ⟨K, se, sk, sp, ss⟩ := shift_spec _ mx.1 _ width range _ (gives_holds lane ts mx)
  have e1 := ext_trans (gives_ext ad) (ext_trans (gives_ext au) (ext_trans (gives_ext mx) se))
  have pK : (0 : Int) < 2 ^ K := Int.pow_pos (by decide)
  obtain ⟨fe, f, _, fh, _, ff, _⟩ := floorCeiling_gives _ se.1 v.down _ Dn (2 ^ K) (holds_ext h.1 e1) sp
    (Int.ne_of_gt pK)
  obtain ⟨ue, _, c, _, uh, _, uc⟩ := floorCeiling_gives _ fe.1 v.up _ Up (2 ^ K) (holds_ext h.2.1 (ext_trans e1 fe))
    (holds_ext sp fe) (Int.ne_of_gt pK)
  have wd := Record.wrap_gives lane ts _ ue.1 _ (width + 2) f (holds_ext fh ue)
  have wu := Record.wrap_gives lane ts _ wd.1 _ (width + 2) c (holds_ext uh (gives_ext wd))
  have ex := bin_gives lane ts _ wu.1 .sum v.exponent _ e K (e + K)
    (holds_ext h.2.2 (ext_trans e1 (ext_trans fe (ext_trans ue (ext_trans (gives_ext wd) (gives_ext wu))))))
    (holds_ext sk (ext_trans fe (ext_trans ue (ext_trans (gives_ext wd) (gives_ext wu))))) rfl rfl rfl
  have after := ext_trans fe (ext_trans ue (ext_trans (gives_ext wd) (ext_trans (gives_ext wu) (gives_ext ex))))
  refine ⟨ext_trans e1 after, fun fin => ?_⟩
  obtain ⟨hw, sr⟩ := ss (after.2.2 fin)
  have hd' : (Dn.natAbs : Int) < 2 ^ (width + 2 ^ range - 1) := by exact_mod_cast hd
  have hu' : (Up.natAbs : Int) < 2 ^ (width + 2 ^ range - 1) := by exact_mod_cast hu
  have below := search_below _ width range K hw sr (by omega)
  have wK : (2 : Int) ^ (width + K) = 2 ^ width * 2 ^ K := Int.pow_add _ _ _
  rw [wK] at below
  have nd := Record.natAbs_cast Dn
  have nu := Record.natAbs_cast Up
  have rd : -(2 ^ width * 2 ^ K) < Dn ∧ Dn < 2 ^ width * 2 ^ K := by split at nd <;> omega
  have ru : -(2 ^ width * 2 ^ K) < Up ∧ Up < 2 ^ width * 2 ^ K := by split at nu <;> omega
  have fb := floor_bounds Dn (2 ^ K) f (2 ^ width) pK ff rd
  have cb := ceiling_bounds Up (2 ^ K) c (2 ^ width) pK uc ru
  exact ⟨K, f, c, ⟨holds_value lane ts (gives_after wd (ext_trans (gives_ext wu) (gives_ext ex)))
    (wrap_two f width ⟨fb.1, by omega⟩), holds_value lane ts (gives_after wu (gives_ext ex))
    (wrap_two c width ⟨by omega, cb.2⟩), gives_holds lane ts ex⟩, ff, uc, fb.1, by omega, by omega, cb.2, sr.2.2⟩

/-- `edouble_record_cut`: the cut of an exact value. -/
def cut (p : Prog) (r : Rec) (width range : Nat) : Prog × Interval := intervalCut p (intervalOf r) width range

/-! ## The quotient -/

/-- `edouble_record_quotient`: the floor and the ceiling of `m_a 2^s / m_b` at `e_a - e_b - s`, with `s` the sum of
the widths. The sum is an `unsigned int`. -/
def quotient (p : Prog) (a b : Rec) (width bits : Nat) : Prog × Interval :=
  let lift := (width + bits) % 2 ^ 32
  let pw := Record.powerTwo p lift
  let lf := step pw.1 .product a.mantissa pw.2 0
  let fc := floorCeiling lf.1 lf.2 b.mantissa
  let d1 := step fc.1 .difference a.exponent b.exponent 0
  let c := Record.constant d1.1 lift
  let d2 := step c.1 .difference d1.2 c.2 0
  (d2.1, ⟨fc.2.1, fc.2.2, d2.2⟩)

theorem quotient_spec (p : Prog) (hg : Good lane ts p) (a b : Rec) (width bits : Nat) (A ea B eb : Int)
    (ha : HoldsRec lane ts p a A ea) (hb : HoldsRec lane ts p b B eb) (h0 : B ≠ 0) (hs : width + bits < 2 ^ 32) :
    ∃ f c, Ext lane ts p (quotient p a b width bits).1 ∧
      HoldsI lane ts (quotient p a b width bits).1 (quotient p a b width bits).2 f c (ea - eb - (width + bits : Nat)) ∧
      FloorOf (A * 2 ^ (width + bits)) B f ∧ CeilingOf (A * 2 ^ (width + bits)) B c := by
  have m : (width + bits) % 2 ^ 32 = width + bits := Nat.mod_eq_of_lt hs
  have pw := powerTwo_gives lane ts p hg ((width + bits) % 2 ^ 32)
  have lf := bin_gives lane ts _ pw.1 .product a.mantissa _ A _ (A * 2 ^ (width + bits)) (holds_ext ha.1 (gives_ext pw))
    (gives_holds lane ts pw) rfl rfl (by rw [m]; rfl)
  have e1 := ext_trans (gives_ext pw) (gives_ext lf)
  obtain ⟨fe, f, c, fh, ch, ff, cc⟩ := floorCeiling_gives _ lf.1 _ b.mantissa _ B (gives_holds lane ts lf)
    (holds_ext hb.1 e1) h0
  have d1 := bin_gives lane ts _ fe.1 .difference a.exponent b.exponent ea eb (ea - eb)
    (holds_ext ha.2 (ext_trans e1 fe))
    (holds_ext hb.2 (ext_trans e1 fe)) rfl rfl rfl
  have c1 := constant_gives lane ts _ d1.1 ((width + bits) % 2 ^ 32) (by omega)
  have d2 := bin_gives lane ts _ c1.1 .difference _ _ _ _ (ea - eb - (width + bits : Nat))
    (gives_after d1 (gives_ext c1))
    (gives_holds lane ts c1) rfl rfl (by rw [m]; rfl)
  have e2 := ext_trans (gives_ext d1) (ext_trans (gives_ext c1) (gives_ext d2))
  exact ⟨f, c, ext_trans e1 (ext_trans fe e2), ⟨holds_ext fh e2, holds_ext ch e2, gives_holds lane ts d2⟩, ff, cc⟩

/-! ## The calls of bounded values -/

/-- `edouble_record_interval_negate`: each end negated, and the ends swapped. -/
def intervalNegate (p : Prog) (v : Interval) : Prog × Interval :=
  let nu := Record.negate p v.up
  let nd := Record.negate nu.1 v.down
  (nd.1, ⟨nu.2, nd.2, v.exponent⟩)

theorem intervalNegate_spec (p : Prog) (hg : Good lane ts p) (v : Interval) (d u e : Int)
    (h : HoldsI lane ts p v d u e) :
    Ext lane ts p (intervalNegate p v).1 ∧
      HoldsI lane ts (intervalNegate p v).1 (intervalNegate p v).2 (-u) (-d) e := by
  have nu := negate_gives lane ts p hg v.up u h.2.1
  have nd := negate_gives lane ts _ nu.1 v.down d (holds_ext h.1 (gives_ext nu))
  have e1 := ext_trans (gives_ext nu) (gives_ext nd)
  exact ⟨e1, gives_after nu (gives_ext nd), gives_holds lane ts nd, holds_ext h.2.2 e1⟩

/-- The value of the line-up of two mantissas: the sum at the smaller exponent. -/
theorem lined_value (A ea B eb : Int) :
    (if (if eb ≤ ea then (1 : Int) else 0) = 1 then A * 2 ^ (ea - eb).natAbs + B else A + B * 2 ^ (ea - eb).natAbs) =
      sumAt A ea B eb := by
  unfold sumAt
  by_cases c : eb ≤ ea
  · have n1 : (ea - eb).natAbs = (ea - min ea eb).toNat := by omega
    have n2 : (eb - min ea eb).toNat = 0 := by omega
    simp only [c, ↓reduceIte, n1, n2, Int.pow_zero, Int.mul_one]
  · have n1 : (ea - eb).natAbs = (eb - min ea eb).toNat := by omega
    have n2 : (ea - min ea eb).toNat = 0 := by omega
    simp only [c, ↓reduceIte, n1, n2, Int.pow_zero, Int.mul_one]
    simp

theorem select_min (ea eb : Int) : (if (if eb ≤ ea then (1 : Int) else 0) = 1 then eb else ea) = min ea eb := by
  by_cases c : eb ≤ ea
  · simp only [c, ↓reduceIte]
    omega
  · simp only [c, ↓reduceIte]
    omega

/-- `edouble_record_interval_sum`: one line-up, then the sums of the lower ends and of the upper ends. -/
def intervalSum (p : Prog) (a b : Interval) (bits : Nat) : Prog × Interval :=
  let u := lineUp p a.exponent b.exponent bits
  let md := lined u.prog a.down b.down u.lift u.aLarger u.side
  let mu := lined md.1 a.up b.up u.lift u.aLarger u.side
  let e := Record.select mu.1 u.aLarger b.exponent a.exponent
  (e.1, ⟨md.2, mu.2, e.2⟩)

theorem intervalSum_spec (p : Prog) (hg : Good lane ts p) (a b : Interval) (bits : Nat) (Da Ua ea Db Ub eb : Int)
    (ha : HoldsI lane ts p a Da Ua ea) (hb : HoldsI lane ts p b Db Ub eb) (hs : (ea - eb).natAbs < 2 ^ bits) :
    Ext lane ts p (intervalSum p a b bits).1 ∧ HoldsI lane ts (intervalSum p a b bits).1 (intervalSum p a b bits).2
      (sumAt Da ea Db eb) (sumAt Ua ea Ub eb) (min ea eb) := by
  unfold intervalSum
  dsimp only
  obtain ⟨ue, ul, uf, ut, uf'⟩ := lineUp_spec p hg a.exponent b.exponent bits ea eb ha.2.2 hb.2.2 hs
  generalize lineUp p a.exponent b.exponent bits = u at ue ul uf ut uf' ⊢
  have h01 : (if eb ≤ ea then (1 : Int) else 0) = 0 ∨ (if eb ≤ ea then (1 : Int) else 0) = 1 := by
    split <;> simp
  have st : u.side = some true → (if eb ≤ ea then (1 : Int) else 0) = 1 :=
    fun h => by rw [ite_eq_left_of_eq_true _ _ (eq_true (ut h))]
  have sf : u.side = some false → (if eb ≤ ea then (1 : Int) else 0) = 0 :=
    fun h => by rw [ite_eq_right_of_eq_false _ _ (eq_false (Int.not_le.mpr (uf' h)))]
  have md := lined_spec u.prog ue.1 a.down b.down u.lift u.aLarger u.side Da Db _ _ (holds_ext ha.1 ue)
    (holds_ext hb.1 ue) ul uf h01 st sf
  have mu := lined_spec _ md.1 a.up b.up u.lift u.aLarger u.side Ua Ub _ _
    (holds_ext ha.2.1 (ext_trans ue (gives_ext md))) (holds_ext hb.2.1 (ext_trans ue (gives_ext md)))
    (holds_ext ul (gives_ext md)) (holds_ext uf (gives_ext md)) h01 st sf
  have e1 := ext_trans ue (ext_trans (gives_ext md) (gives_ext mu))
  have se := select_gives lane ts _ mu.1 u.aLarger b.exponent a.exponent _ eb ea
    (holds_ext uf (ext_trans (gives_ext md) (gives_ext mu))) h01 (holds_ext hb.2.2 e1) (holds_ext ha.2.2 e1)
  refine ⟨ext_trans e1 (gives_ext se), holds_value lane ts (gives_after md (ext_trans (gives_ext mu) (gives_ext se)))
    (lined_value Da ea Db eb), holds_value lane ts (gives_after mu (gives_ext se)) (lined_value Ua ea Ub eb),
    holds_value lane ts (gives_holds lane ts se) (select_min ea eb)⟩

/-- `edouble_record_interval_difference`: the sum with `b` negated. -/
def intervalDifference (p : Prog) (a b : Interval) (bits : Nat) : Prog × Interval :=
  let n := intervalNegate p b
  intervalSum n.1 a n.2 bits

theorem intervalDifference_spec (p : Prog) (hg : Good lane ts p) (a b : Interval) (bits : Nat) (Da Ua ea Db Ub eb : Int)
    (ha : HoldsI lane ts p a Da Ua ea) (hb : HoldsI lane ts p b Db Ub eb) (hs : (ea - eb).natAbs < 2 ^ bits) :
    Ext lane ts p (intervalDifference p a b bits).1 ∧
      HoldsI lane ts (intervalDifference p a b bits).1 (intervalDifference p a b bits).2 (sumAt Da ea (-Ub) eb)
        (sumAt Ua ea (-Db) eb) (min ea eb) := by
  obtain ⟨ne, nh⟩ := intervalNegate_spec p hg b Db Ub eb hb
  obtain ⟨se, sh⟩ := intervalSum_spec _ ne.1 a _ bits Da Ua ea (-Ub) (-Db) eb (holdsI_ext ha ne) nh hs
  exact ⟨ext_trans ne se, sh⟩

/-- `edouble_record_interval_product`: the least and the max of the four corner products. -/
def intervalProduct (p : Prog) (a b : Interval) : Prog × Interval :=
  let c0 := step p .product a.down b.down 0
  let c1 := step c0.1 .product a.down b.up 0
  let c2 := step c1.1 .product a.up b.down 0
  let c3 := step c2.1 .product a.up b.up 0
  let m01 := Record.minOf c3.1 c0.2 c1.2
  let m23 := Record.minOf m01.1 c2.2 c3.2
  let dn := Record.minOf m23.1 m01.2 m23.2
  let x01 := Record.maxOf dn.1 c0.2 c1.2
  let x23 := Record.maxOf x01.1 c2.2 c3.2
  let upr := Record.maxOf x23.1 x01.2 x23.2
  let ex := step upr.1 .sum a.exponent b.exponent 0
  (ex.1, ⟨dn.2, upr.2, ex.2⟩)

/-- The least of the four corners. -/
def cornerMin (Da Ua Db Ub : Int) : Int := min (min (Da * Db) (Da * Ub)) (min (Ua * Db) (Ua * Ub))

/-- The max of the four corners. -/
def cornerMax (Da Ua Db Ub : Int) : Int := max (max (Da * Db) (Da * Ub)) (max (Ua * Db) (Ua * Ub))

set_option maxRecDepth 4000 in
theorem intervalProduct_spec (p : Prog) (hg : Good lane ts p) (a b : Interval) (Da Ua ea Db Ub eb : Int)
    (ha : HoldsI lane ts p a Da Ua ea) (hb : HoldsI lane ts p b Db Ub eb) :
    Ext lane ts p (intervalProduct p a b).1 ∧ HoldsI lane ts (intervalProduct p a b).1 (intervalProduct p a b).2
      (cornerMin Da Ua Db Ub) (cornerMax Da Ua Db Ub) (ea + eb) := by
  have c0 := bin_gives lane ts p hg .product a.down b.down Da Db (Da * Db) ha.1 hb.1 rfl rfl rfl
  have c1 := bin_gives lane ts _ c0.1 .product a.down b.up Da Ub (Da * Ub) (holds_ext ha.1 (gives_ext c0))
    (holds_ext hb.2.1 (gives_ext c0)) rfl rfl rfl
  have e1 := ext_trans (gives_ext c0) (gives_ext c1)
  have c2 := bin_gives lane ts _ c1.1 .product a.up b.down Ua Db (Ua * Db) (holds_ext ha.2.1 e1) (holds_ext hb.1 e1) rfl
    rfl rfl
  have e2 := ext_trans e1 (gives_ext c2)
  have c3 := bin_gives lane ts _ c2.1 .product a.up b.up Ua Ub (Ua * Ub) (holds_ext ha.2.1 e2) (holds_ext hb.2.1 e2) rfl
    rfl rfl
  have e3 := ext_trans e2 (gives_ext c3)
  have k0 := gives_after c0 (ext_trans (gives_ext c1) (ext_trans (gives_ext c2) (gives_ext c3)))
  have k1 := gives_after c1 (ext_trans (gives_ext c2) (gives_ext c3))
  have k2 := gives_after c2 (gives_ext c3)
  have k3 := gives_holds lane ts c3
  have m01 := Record.minOf_gives lane ts _ c3.1 _ _ _ _ k0 k1
  have m23 := Record.minOf_gives lane ts _ m01.1 _ _ _ _ (holds_ext k2 (gives_ext m01)) (holds_ext k3 (gives_ext m01))
  have dn := Record.minOf_gives lane ts _ m23.1 _ _ _ _ (gives_after m01 (gives_ext m23)) (gives_holds lane ts m23)
  have e4 := ext_trans (gives_ext m01) (ext_trans (gives_ext m23) (gives_ext dn))
  have x01 := Record.maxOf_gives lane ts _ dn.1 _ _ _ _ (holds_ext k0 e4) (holds_ext k1 e4)
  have x23 := Record.maxOf_gives lane ts _ x01.1 _ _ _ _ (holds_ext k2 (ext_trans e4 (gives_ext x01)))
    (holds_ext k3 (ext_trans e4 (gives_ext x01)))
  have upr := Record.maxOf_gives lane ts _ x23.1 _ _ _ _ (gives_after x01 (gives_ext x23)) (gives_holds lane ts x23)
  have e5 := ext_trans (gives_ext x01) (ext_trans (gives_ext x23) (gives_ext upr))
  have ex := bin_gives lane ts _ upr.1 .sum a.exponent b.exponent ea eb (ea + eb) (holds_ext ha.2.2 (ext_trans e3
    (ext_trans e4 e5))) (holds_ext hb.2.2 (ext_trans e3 (ext_trans e4 e5))) rfl rfl rfl
  exact ⟨ext_trans e3 (ext_trans e4 (ext_trans e5 (gives_ext ex))),
    gives_after dn (ext_trans e5 (gives_ext ex)), gives_after upr (gives_ext ex), gives_holds lane ts ex⟩

/-- Between two ends, a product with `y` lies between the products of the ends with `y`. -/
theorem between_times (a b x y : Int) (h : a ≤ x ∧ x ≤ b) :
    min (a * y) (b * y) ≤ x * y ∧ x * y ≤ max (a * y) (b * y) := by
  by_cases c : 0 ≤ y
  · have l := Int.mul_le_mul_of_nonneg_right h.1 c
    have r := Int.mul_le_mul_of_nonneg_right h.2 c
    exact ⟨Int.le_trans (Int.min_le_left _ _) l, Int.le_trans r (Int.le_max_right _ _)⟩
  · have l := Int.mul_le_mul_of_nonpos_right (c := y) h.1 (by omega)
    have r := Int.mul_le_mul_of_nonpos_right (c := y) h.2 (by omega)
    exact ⟨Int.le_trans (Int.min_le_right _ _) r, Int.le_trans l (Int.le_max_left _ _)⟩

/-- The corners bound each product of a value of `a` and a value of `b`. -/
theorem corners (Da Ua Db Ub x y : Int) (hx : Da ≤ x ∧ x ≤ Ua) (hy : Db ≤ y ∧ y ≤ Ub) :
    cornerMin Da Ua Db Ub ≤ x * y ∧ x * y ≤ cornerMax Da Ua Db Ub := by
  have t := between_times Da Ua x y hx
  have d := between_times Db Ub y Da hy
  have u := between_times Db Ub y Ua hy
  rw [Int.mul_comm Db Da, Int.mul_comm Ub Da, Int.mul_comm y Da] at d
  rw [Int.mul_comm Db Ua, Int.mul_comm Ub Ua, Int.mul_comm y Ua] at u
  unfold cornerMin cornerMax
  omega

/-! ## The quotient of bounded values -/

theorem floor_pos (n d f : Int) (hd : 0 < d) (h : FloorOf n d f) : f * d ≤ n := (Int.mul_le_mul_right hd).mp h.1

theorem floor_neg (n d f : Int) (hd : d < 0) (h : FloorOf n d f) : n ≤ f * d :=
  (Int.mul_le_mul_right_of_neg hd).mp h.1

theorem ceiling_pos (n d c : Int) (hd : 0 < d) (h : CeilingOf n d c) : n ≤ c * d := (Int.mul_le_mul_right hd).mp h.2

theorem ceiling_neg (n d c : Int) (hd : d < 0) (h : CeilingOf n d c) : c * d ≤ n :=
  (Int.mul_le_mul_right_of_neg hd).mp h.2

/-- Over a divisor that holds no 0, the least floor and the max ceiling of the four corners bound `x S / y` for
each `x` of `a` and each `y` of `b`. -/
theorem quotient_corners (Da Ua Db Ub S x y f0 c0 f1 c1 f2 c2 f3 c3 : Int) (hb : 0 < Db ∨ Ub < 0)
    (hx : Da ≤ x ∧ x ≤ Ua) (hy : Db ≤ y ∧ y ≤ Ub) (hS : 0 < S) (h0 : FloorOf (Da * S) Db f0)
    (k0 : CeilingOf (Da * S) Db c0) (h1 : FloorOf (Da * S) Ub f1) (k1 : CeilingOf (Da * S) Ub c1)
    (h2 : FloorOf (Ua * S) Db f2) (k2 : CeilingOf (Ua * S) Db c2) (h3 : FloorOf (Ua * S) Ub f3)
    (k3 : CeilingOf (Ua * S) Ub c3) :
    min (min f0 f1) (min f2 f3) * y * y ≤ x * S * y ∧ x * S * y ≤ max (max c0 c1) (max c2 c3) * y * y := by
  have xs1 : Da * S ≤ x * S := Int.mul_le_mul_of_nonneg_right hx.1 (Int.le_of_lt hS)
  have xs2 : x * S ≤ Ua * S := Int.mul_le_mul_of_nonneg_right hx.2 (Int.le_of_lt hS)
  have F0 : min (min f0 f1) (min f2 f3) ≤ f0 := by omega
  have F1 : min (min f0 f1) (min f2 f3) ≤ f1 := by omega
  have F2 : min (min f0 f1) (min f2 f3) ≤ f2 := by omega
  have F3 : min (min f0 f1) (min f2 f3) ≤ f3 := by omega
  have C0 : c0 ≤ max (max c0 c1) (max c2 c3) := by omega
  have C1 : c1 ≤ max (max c0 c1) (max c2 c3) := by omega
  have C2 : c2 ≤ max (max c0 c1) (max c2 c3) := by omega
  have C3 : c3 ≤ max (max c0 c1) (max c2 c3) := by omega
  generalize min (min f0 f1) (min f2 f3) = F at F0 F1 F2 F3 ⊢
  generalize max (max c0 c1) (max c2 c3) = C at C0 C1 C2 C3 ⊢
  have bF := between_times Db Ub y F hy
  have bC := between_times Db Ub y C hy
  rw [Int.mul_comm Db F, Int.mul_comm Ub F, Int.mul_comm y F] at bF
  rw [Int.mul_comm Db C, Int.mul_comm Ub C, Int.mul_comm y C] at bC
  rcases hb with pos | neg
  · have up : 0 < Ub := by omega
    have yp : 0 < y := by omega
    have a0 := floor_pos _ _ _ pos h0
    have a1 := floor_pos _ _ _ up h1
    have m0 : F * Db ≤ f0 * Db := Int.mul_le_mul_of_nonneg_right F0 (Int.le_of_lt pos)
    have m1 : F * Ub ≤ f1 * Ub := Int.mul_le_mul_of_nonneg_right F1 (Int.le_of_lt up)
    have b2 := ceiling_pos _ _ _ pos k2
    have b3 := ceiling_pos _ _ _ up k3
    have n2 : c2 * Db ≤ C * Db := Int.mul_le_mul_of_nonneg_right C2 (Int.le_of_lt pos)
    have n3 : c3 * Ub ≤ C * Ub := Int.mul_le_mul_of_nonneg_right C3 (Int.le_of_lt up)
    have fy : F * y ≤ x * S := by omega
    have cy : x * S ≤ C * y := by omega
    exact ⟨Int.mul_le_mul_of_nonneg_right fy (Int.le_of_lt yp), Int.mul_le_mul_of_nonneg_right cy (Int.le_of_lt yp)⟩
  · have dn : Db < 0 := by omega
    have yn : y < 0 := by omega
    have a2 := floor_neg _ _ _ dn h2
    have a3 := floor_neg _ _ _ neg h3
    have m2 : f2 * Db ≤ F * Db := Int.mul_le_mul_of_nonpos_right F2 (Int.le_of_lt dn)
    have m3 : f3 * Ub ≤ F * Ub := Int.mul_le_mul_of_nonpos_right F3 (Int.le_of_lt neg)
    have b0 := ceiling_neg _ _ _ dn k0
    have b1 := ceiling_neg _ _ _ neg k1
    have n0 : C * Db ≤ c0 * Db := Int.mul_le_mul_of_nonpos_right C0 (Int.le_of_lt dn)
    have n1 : C * Ub ≤ c1 * Ub := Int.mul_le_mul_of_nonpos_right C1 (Int.le_of_lt neg)
    have fy : x * S ≤ F * y := by omega
    have cy : C * y ≤ x * S := by omega
    exact ⟨Int.mul_le_mul_of_nonpos_right fy (Int.le_of_lt yn), Int.mul_le_mul_of_nonpos_right cy (Int.le_of_lt yn)⟩

/-- `edouble_record_interval_quotient`: the four corners `m_a 2^s / m_b`, their least floor and their max ceiling,
at `e_a - e_b - s`. -/
def intervalQuotient (p : Prog) (a b : Interval) (width bits : Nat) : Prog × Interval :=
  let lift := (width + bits) % 2 ^ 32
  let sc := Record.powerTwo p lift
  let n0 := step sc.1 .product a.down sc.2 0
  let n1 := step n0.1 .product a.up sc.2 0
  let f0 := floorCeiling n1.1 n0.2 b.down
  let f1 := floorCeiling f0.1 n0.2 b.up
  let f2 := floorCeiling f1.1 n1.2 b.down
  let f3 := floorCeiling f2.1 n1.2 b.up
  let m01 := Record.minOf f3.1 f0.2.1 f1.2.1
  let m23 := Record.minOf m01.1 f2.2.1 f3.2.1
  let dn := Record.minOf m23.1 m01.2 m23.2
  let x01 := Record.maxOf dn.1 f0.2.2 f1.2.2
  let x23 := Record.maxOf x01.1 f2.2.2 f3.2.2
  let upr := Record.maxOf x23.1 x01.2 x23.2
  let d1 := step upr.1 .difference a.exponent b.exponent 0
  let c := Record.constant d1.1 lift
  let d2 := step c.1 .difference d1.2 c.2 0
  (d2.1, ⟨dn.2, upr.2, d2.2⟩)

set_option maxRecDepth 8000 in
/-- The contract of the quotient of bounded values. Over `b` that holds no 0, the ends bound `x 2^s / y` for each `x`
of `a` and each `y` of `b`, at `e_a - e_b - s`. -/
theorem intervalQuotient_spec (p : Prog) (hg : Good lane ts p) (a b : Interval) (width bits : Nat)
    (Da Ua ea Db Ub eb : Int) (ha : HoldsI lane ts p a Da Ua ea) (hb : HoldsI lane ts p b Db Ub eb)
    (h0 : 0 < Db ∨ Ub < 0) (hd : Db ≤ Ub) (hs : width + bits < 2 ^ 32) :
    ∃ F C, Ext lane ts p (intervalQuotient p a b width bits).1 ∧
      HoldsI lane ts (intervalQuotient p a b width bits).1 (intervalQuotient p a b width bits).2 F C
        (ea - eb - (width + bits : Nat)) ∧
      ∀ x y, Da ≤ x → x ≤ Ua → Db ≤ y → y ≤ Ub →
        F * y * y ≤ x * 2 ^ (width + bits) * y ∧ x * 2 ^ (width + bits) * y ≤ C * y * y := by
  have m : (width + bits) % 2 ^ 32 = width + bits := Nat.mod_eq_of_lt hs
  have nDb : Db ≠ 0 := by omega
  have nUb : Ub ≠ 0 := by omega
  have sc := powerTwo_gives lane ts p hg ((width + bits) % 2 ^ 32)
  have scv : Holds lane ts _ _ ((2 : Int) ^ (width + bits)) := holds_value lane ts (gives_holds lane ts sc) (by rw [m])
  have n0 := bin_gives lane ts _ sc.1 .product a.down _ Da _ (Da * 2 ^ (width + bits)) (holds_ext ha.1 (gives_ext sc))
    scv rfl rfl rfl
  have n1 := bin_gives lane ts _ n0.1 .product a.up _ Ua _ (Ua * 2 ^ (width + bits))
    (holds_ext ha.2.1 (ext_trans (gives_ext sc) (gives_ext n0))) (holds_ext scv (gives_ext n0)) rfl rfl rfl
  have e1 := ext_trans (gives_ext sc) (ext_trans (gives_ext n0) (gives_ext n1))
  obtain ⟨g0, f0, c0, fh0, ch0, ff0, cc0⟩ := floorCeiling_gives _ n1.1 _ b.down _ Db (gives_after n0 (gives_ext n1))
    (holds_ext hb.1 e1) nDb
  obtain ⟨g1, f1, c1, fh1, ch1, ff1, cc1⟩ := floorCeiling_gives _ g0.1 _ b.up _ Ub
    (gives_after n0 (ext_trans (gives_ext n1) g0)) (holds_ext hb.2.1 (ext_trans e1 g0)) nUb
  obtain ⟨g2, f2, c2, fh2, ch2, ff2, cc2⟩ := floorCeiling_gives _ g1.1 _ b.down _ Db
    (gives_after n1 (ext_trans g0 g1)) (holds_ext hb.1 (ext_trans e1 (ext_trans g0 g1))) nDb
  obtain ⟨g3, f3, c3, fh3, ch3, ff3, cc3⟩ := floorCeiling_gives _ g2.1 _ b.up _ Ub
    (gives_after n1 (ext_trans g0 (ext_trans g1 g2))) (holds_ext hb.2.1 (ext_trans e1 (ext_trans g0 (ext_trans g1 g2))))
    nUb
  have k0 := holds_ext fh0 (ext_trans g1 (ext_trans g2 g3))
  have k1 := holds_ext fh1 (ext_trans g2 g3)
  have k2 := holds_ext fh2 g3
  have j0 := holds_ext ch0 (ext_trans g1 (ext_trans g2 g3))
  have j1 := holds_ext ch1 (ext_trans g2 g3)
  have j2 := holds_ext ch2 g3
  have m01 := Record.minOf_gives lane ts _ g3.1 _ _ _ _ k0 k1
  have m23 := Record.minOf_gives lane ts _ m01.1 _ _ _ _ (holds_ext k2 (gives_ext m01)) (holds_ext fh3 (gives_ext m01))
  have dn := Record.minOf_gives lane ts _ m23.1 _ _ _ _ (gives_after m01 (gives_ext m23)) (gives_holds lane ts m23)
  have e4 := ext_trans (gives_ext m01) (ext_trans (gives_ext m23) (gives_ext dn))
  have x01 := Record.maxOf_gives lane ts _ dn.1 _ _ _ _ (holds_ext j0 e4) (holds_ext j1 e4)
  have x23 := Record.maxOf_gives lane ts _ x01.1 _ _ _ _ (holds_ext j2 (ext_trans e4 (gives_ext x01)))
    (holds_ext ch3 (ext_trans e4 (gives_ext x01)))
  have upr := Record.maxOf_gives lane ts _ x23.1 _ _ _ _ (gives_after x01 (gives_ext x23)) (gives_holds lane ts x23)
  have e5 := ext_trans (gives_ext x01) (ext_trans (gives_ext x23) (gives_ext upr))
  have eg := ext_trans e1 (ext_trans g0 (ext_trans g1 (ext_trans g2 g3)))
  have d1 := bin_gives lane ts _ upr.1 .difference a.exponent b.exponent ea eb (ea - eb)
    (holds_ext ha.2.2 (ext_trans eg (ext_trans e4 e5))) (holds_ext hb.2.2 (ext_trans eg (ext_trans e4 e5))) rfl rfl rfl
  have cn := constant_gives lane ts _ d1.1 ((width + bits) % 2 ^ 32) (by omega)
  have d2 := bin_gives lane ts _ cn.1 .difference _ _ _ _ (ea - eb - (width + bits : Nat))
    (gives_after d1 (gives_ext cn)) (gives_holds lane ts cn) rfl rfl (by rw [m]; rfl)
  have e6 := ext_trans (gives_ext d1) (ext_trans (gives_ext cn) (gives_ext d2))
  refine ⟨_, _, ext_trans eg (ext_trans e4 (ext_trans e5 e6)),
    ⟨gives_after dn (ext_trans e5 e6), gives_after upr e6, gives_holds lane ts d2⟩, fun x y x1 x2 y1 y2 => ?_⟩
  exact quotient_corners Da Ua Db Ub _ x y f0 c0 f1 c1 f2 c2 f3 c3 h0 ⟨x1, x2⟩ ⟨y1, y2⟩ (Int.pow_pos (by decide))
    ff0 cc0 ff1 cc1 ff2 cc2 ff3 cc3

/-! ## The compare, the move and the read of bounded values -/

/-- `edouble_record_interval_above`: the lower end of `a` above the upper end of `b`. -/
def intervalAbove (p : Prog) (a b : Interval) (bits : Nat) : Prog × Nat :=
  above p ⟨a.down, a.exponent⟩ ⟨b.up, b.exponent⟩ bits

theorem intervalAbove_spec (p : Prog) (hg : Good lane ts p) (a b : Interval) (bits : Nat) (Da Ua ea Db Ub eb : Int)
    (ha : HoldsI lane ts p a Da Ua ea) (hb : HoldsI lane ts p b Db Ub eb) (hs : (ea - eb).natAbs < 2 ^ bits) :
    Gives lane ts p (intervalAbove p a b bits).1 (intervalAbove p a b bits).2
      (some (if Ub * 2 ^ (eb - min ea eb).toNat < Da * 2 ^ (ea - min ea eb).toNat then 1 else 0)) :=
  above_spec p hg _ _ bits Da ea Ub eb ⟨ha.1, ha.2.2⟩ ⟨hb.2.1, hb.2.2⟩ hs

/-- `edouble_record_interval_times_two_to`: the exponent moved by a constant power. -/
def timesTwoTo (p : Prog) (v : Interval) (power : Int) : Prog × Interval :=
  let s := Record.signed p power
  let e := step s.1 .sum v.exponent s.2 0
  (e.1, ⟨v.down, v.up, e.2⟩)

theorem timesTwoTo_spec (p : Prog) (hg : Good lane ts p) (v : Interval) (power d u e : Int)
    (h : HoldsI lane ts p v d u e) (hp : -2 ^ 63 ≤ power ∧ power < 2 ^ 63) :
    Ext lane ts p (timesTwoTo p v power).1 ∧ HoldsI lane ts (timesTwoTo p v power).1 (timesTwoTo p v power).2 d u
      (e + power) := by
  have s := signed_gives lane ts p hg power hp
  have ex := bin_gives lane ts _ s.1 .sum v.exponent _ e power (e + power) (holds_ext h.2.2 (gives_ext s))
    (gives_holds lane ts s) rfl rfl rfl
  have e1 := ext_trans (gives_ext s) (gives_ext ex)
  exact ⟨e1, holds_ext h.1 e1, holds_ext h.2.1 e1, gives_holds lane ts ex⟩

/-- The wraps of `edouble_record_interval_at`: each end to `bits`, at the target. -/
def atClose (p : Prog) (d u target bits : Nat) : Prog × Interval :=
  let wd := Record.wrap p d bits
  let wu := Record.wrap wd.1 u bits
  (wu.1, ⟨wd.2, wu.2, target⟩)

/-- The read at a target where the program knows the exponent `k`. Where `k` is the larger, a lift by a known
power. Else the floor and the ceiling over it. -/
def atKnown (p : Prog) (v : Interval) (target : Nat) (k E : Int) (bits : Nat) : Prog × Interval :=
  let pw := spreadPower p k E
  if 0 ≤ k - E then
    let d := step pw.1 .product v.down pw.2 0
    let u := step d.1 .product v.up pw.2 0
    atClose u.1 d.2 u.2 target bits
  else
    let fd := floorCeiling pw.1 v.down pw.2
    let fu := floorCeiling fd.1 v.up pw.2
    atClose fu.1 fd.2.1 fu.2.2 target bits

/-- The read at a target with the spread of each lane: the lift or the floor and the ceiling, as the lane's own
spread picks. -/
def atUnknown (p : Prog) (v : Interval) (target bits range : Nat) : Prog × Interval :=
  let sp := step p .difference v.exponent target 0
  let o := Record.constant sp.1 1
  let ab := Record.above o.1 target v.exponent
  let li := step ab.1 .difference o.2 ab.2 0
  let ad := Record.absolute li.1 sp.2
  let pw := Record.twoTo ad.1 ad.2 range
  let fd := floorCeiling pw.1 v.down pw.2
  let fu := floorCeiling fd.1 v.up pw.2
  let pd := step fu.1 .product v.down pw.2 0
  let sd := Record.select pd.1 li.2 pd.2 fd.2.1
  let pu := step sd.1 .product v.up pw.2 0
  let su := Record.select pu.1 li.2 pu.2 fu.2.2
  atClose su.1 sd.2 su.2 target bits

/-- `edouble_record_interval_at`. -/
def intervalAt (p : Prog) (v : Interval) (E : Int) (bits range : Nat) : Prog × Interval :=
  let t := Record.signed p E
  match knownAt t.1 v.exponent with
  | some k => atKnown t.1 v t.2 k E bits
  | none => atUnknown t.1 v t.2 bits range

/-- The ends at the target `E`, before the wrap. Where `e` is the larger, the lift of the ends. Else the floor of
the lower end and the ceiling of the upper end. -/
def AtValue (D U e E d u : Int) : Prop :=
  (E ≤ e → d = D * 2 ^ (e - E).toNat ∧ u = U * 2 ^ (e - E).toNat) ∧
    (e < E → FloorOf D (2 ^ (E - e).toNat) d ∧ CeilingOf U (2 ^ (E - e).toNat) u)

theorem atClose_spec (p : Prog) (hg : Good lane ts p) (d u target bits : Nat) (dv uv E : Int)
    (hd : Holds lane ts p d dv) (hu : Holds lane ts p u uv) (ht : Holds lane ts p target E) :
    Ext lane ts p (atClose p d u target bits).1 ∧
      HoldsI lane ts (atClose p d u target bits).1 (atClose p d u target bits).2 (dv.bmod (2 ^ bits))
        (uv.bmod (2 ^ bits)) E := by
  have wd := Record.wrap_gives lane ts p hg d bits dv hd
  have wu := Record.wrap_gives lane ts _ wd.1 u bits uv (holds_ext hu (gives_ext wd))
  have e1 := ext_trans (gives_ext wd) (gives_ext wu)
  exact ⟨e1, gives_after wd (gives_ext wu), gives_holds lane ts wu, holds_ext ht e1⟩

theorem atKnown_spec (p : Prog) (hg : Good lane ts p) (v : Interval) (target bits : Nat) (D U e E : Int)
    (h : HoldsI lane ts p v D U e) (ht : Holds lane ts p target E) :
    ∃ d u, Ext lane ts p (atKnown p v target e E bits).1 ∧
      HoldsI lane ts (atKnown p v target e E bits).1 (atKnown p v target e E bits).2 (d.bmod (2 ^ bits))
        (u.bmod (2 ^ bits)) E ∧ AtValue D U e E d u := by
  have pw := spreadPower_gives p hg e E
  have pwv : Holds lane ts _ _ ((2 : Int) ^ (e - E).natAbs) := gives_holds lane ts pw
  unfold atKnown
  by_cases c : 0 ≤ e - E
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
    have d := bin_gives lane ts _ pw.1 .product v.down _ D _ (D * 2 ^ (e - E).natAbs) (holds_ext h.1 (gives_ext pw)) pwv
      rfl rfl rfl
    have u := bin_gives lane ts _ d.1 .product v.up _ U _ (U * 2 ^ (e - E).natAbs)
      (holds_ext h.2.1 (ext_trans (gives_ext pw) (gives_ext d))) (holds_ext pwv (gives_ext d)) rfl rfl rfl
    have e1 := ext_trans (gives_ext pw) (ext_trans (gives_ext d) (gives_ext u))
    obtain ⟨ce, ch⟩ := atClose_spec _ u.1 _ _ target bits _ _ E (gives_after d (gives_ext u)) (gives_holds lane ts u)
      (holds_ext ht e1)
    have n : (e - E).natAbs = (e - E).toNat := by omega
    refine ⟨_, _, ext_trans e1 ce, ch, fun _ => ⟨by rw [n], by rw [n]⟩, fun h => absurd h (by omega)⟩
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
    have p0 : (2 : Int) ^ (e - E).natAbs ≠ 0 := Int.ne_of_gt (Int.pow_pos (by decide))
    obtain ⟨fe, f, _, fh, _, ff, _⟩ := floorCeiling_gives _ pw.1 v.down _ D _ (holds_ext h.1 (gives_ext pw)) pwv p0
    obtain ⟨ue, _, cu, _, uh, _, uc⟩ := floorCeiling_gives _ fe.1 v.up _ U _
      (holds_ext h.2.1 (ext_trans (gives_ext pw) fe)) (holds_ext pwv fe) p0
    obtain ⟨ce, ch⟩ := atClose_spec _ ue.1 _ _ target bits f cu E (holds_ext fh ue) uh
      (holds_ext ht (ext_trans (gives_ext pw) (ext_trans fe ue)))
    have n : (e - E).natAbs = (E - e).toNat := by omega
    rw [n] at ff uc
    exact ⟨f, cu, ext_trans (gives_ext pw) (ext_trans fe (ext_trans ue ce)), ch, fun h => absurd h (by omega),
      fun _ => ⟨ff, uc⟩⟩

set_option maxRecDepth 8000 in
theorem atUnknown_spec (p : Prog) (hg : Good lane ts p) (v : Interval) (target bits range : Nat) (D U e E : Int)
    (h : HoldsI lane ts p v D U e) (ht : Holds lane ts p target E) (hs : (e - E).natAbs < 2 ^ range) :
    ∃ d u, Ext lane ts p (atUnknown p v target bits range).1 ∧
      HoldsI lane ts (atUnknown p v target bits range).1 (atUnknown p v target bits range).2 (d.bmod (2 ^ bits))
        (u.bmod (2 ^ bits)) E ∧ AtValue D U e E d u := by
  have sp := bin_gives lane ts p hg .difference v.exponent target e E (e - E) h.2.2 ht rfl rfl rfl
  have o := constant_gives lane ts _ sp.1 1 (by decide)
  have e0 := ext_trans (gives_ext sp) (gives_ext o)
  have ab := above_gives lane ts _ o.1 target v.exponent E e (holds_ext ht e0) (holds_ext h.2.2 e0)
  have li := bin_gives lane ts _ ab.1 .difference _ _ 1 _ _ (gives_after o (gives_ext ab)) (gives_holds lane ts ab) rfl
    rfl rfl
  have ad := absolute_gives lane ts _ li.1 _ (e - E)
    (gives_after sp (ext_trans (gives_ext o) (ext_trans (gives_ext ab) (gives_ext li))))
  have pw := twoTo_gives lane ts _ ad.1 _ range (e - E).natAbs (gives_holds lane ts ad) hs
  have e1 := ext_trans e0 (ext_trans (gives_ext ab) (ext_trans (gives_ext li) (ext_trans (gives_ext ad)
    (gives_ext pw))))
  have p0 : (2 : Int) ^ (e - E).natAbs ≠ 0 := Int.ne_of_gt (Int.pow_pos (by decide))
  obtain ⟨fe, f, _, fh, _, ff, _⟩ := floorCeiling_gives _ pw.1 v.down _ D _ (holds_ext h.1 e1) (gives_holds lane ts pw)
    p0
  obtain ⟨ue, _, cu, _, uh, _, uc⟩ := floorCeiling_gives _ fe.1 v.up _ U _ (holds_ext h.2.1 (ext_trans e1 fe))
    (gives_after pw fe) p0
  have e2 := ext_trans fe ue
  have pd := bin_gives lane ts _ ue.1 .product v.down _ D _ (D * 2 ^ (e - E).natAbs) (holds_ext h.1 (ext_trans e1 e2))
    (gives_after pw e2) rfl rfl rfl
  have L01 : (1 - if e < E then 1 else 0 : Int) = 0 ∨ (1 - if e < E then 1 else 0 : Int) = 1 := by split <;> simp
  have lh := gives_after li (ext_trans (gives_ext ad) (ext_trans (gives_ext pw) (ext_trans e2 (gives_ext pd))))
  have sd := select_gives lane ts _ pd.1 _ _ _ _ _ f lh L01 (gives_holds lane ts pd)
    (holds_ext (holds_ext fh ue) (gives_ext pd))
  have e3 := ext_trans (gives_ext pd) (gives_ext sd)
  have pu := bin_gives lane ts _ sd.1 .product v.up _ U _ (U * 2 ^ (e - E).natAbs) (holds_ext h.2.1 (ext_trans e1
    (ext_trans e2 e3))) (gives_after pw (ext_trans e2 e3)) rfl rfl rfl
  have su := select_gives lane ts _ pu.1 _ _ _ _ _ cu (holds_ext lh (ext_trans (gives_ext sd) (gives_ext pu))) L01
    (gives_holds lane ts pu) (holds_ext uh (ext_trans e3 (gives_ext pu)))
  have e4 := ext_trans (gives_ext pu) (gives_ext su)
  obtain ⟨ce, ch⟩ := atClose_spec _ su.1 _ _ _ bits _ _ E (gives_after sd e4) (gives_holds lane ts su)
    (holds_ext ht (ext_trans e1 (ext_trans e2 (ext_trans e3 e4))))
  refine ⟨_, _, ext_trans e1 (ext_trans e2 (ext_trans e3 (ext_trans e4 ce))), ch, fun c => ?_, fun c => ?_⟩
  · have n : (e - E).natAbs = (e - E).toNat := by omega
    have q : ¬ e < E := by omega
    simp [q, n]
  · have n : (e - E).natAbs = (E - e).toNat := by omega
    rw [n] at ff uc
    rw [show (1 - if e < E then (1 : Int) else 0) = 0 by simp [c]]
    simp only [Int.zero_ne_one, ↓reduceIte]
    exact ⟨ff, uc⟩

/-- The contract of the read at a constant exponent. -/
theorem intervalAt_spec (p : Prog) (hg : Good lane ts p) (v : Interval) (E : Int) (bits range : Nat) (D U e : Int)
    (h : HoldsI lane ts p v D U e) (hE : -2 ^ 63 ≤ E ∧ E < 2 ^ 63) (hs : (e - E).natAbs < 2 ^ range) :
    ∃ d u, Ext lane ts p (intervalAt p v E bits range).1 ∧
      HoldsI lane ts (intervalAt p v E bits range).1 (intervalAt p v E bits range).2 (d.bmod (2 ^ bits))
        (u.bmod (2 ^ bits)) E ∧ AtValue D U e E d u := by
  have t := signed_gives lane ts p hg E hE
  have h' := holdsI_ext h (gives_ext t)
  unfold intervalAt
  dsimp only
  cases hk : knownAt (Record.signed p E).1 v.exponent with
  | none =>
    obtain ⟨d, u, a, b, c⟩ := atUnknown_spec _ t.1 v _ bits range D U e E h' (gives_holds lane ts t) hs
    exact ⟨d, u, ext_trans (gives_ext t) a, b, c⟩
  | some k =>
    obtain ⟨f, rk, _⟩ := known_spec lane ts _ t.1 v.exponent k hk
    have ek : k = e := by
      have := (h'.2.2 f).2
      rw [rk] at this
      exact Option.some.inj this
    subst ek
    obtain ⟨d, u, a, b, c⟩ := atKnown_spec _ t.1 v _ bits D U k E h' (gives_holds lane ts t)
    exact ⟨d, u, ext_trans (gives_ext t) a, b, c⟩

/-! ## Balls -/

/-- `EdoubleRecordBall`: the center and the radius. -/
structure Ball where
  center : Rec
  radius : Rec

/-- The registers of `b` hold the center `C 2^ec` and the radius `R 2^er`. -/
def HoldsB (lane : Lane) (ts : List Table) (p : Prog) (b : Ball) (C ec R er : Int) : Prop :=
  HoldsRec lane ts p b.center C ec ∧ HoldsRec lane ts p b.radius R er

theorem holdsB_ext {q r : Prog} {b : Ball} {C ec R er : Int} (h : HoldsB lane ts q b C ec R er) (g : Ext lane ts q r) :
    HoldsB lane ts r b C ec R er :=
  ⟨holdsRec_ext h.1 g, holdsRec_ext h.2 g⟩

/-- `edouble_record_ball_exact`: the radius 0 at the exponent of the value. -/
def ballExact (p : Prog) (r : Rec) : Prog × Ball :=
  let z := Record.constant p 0
  (z.1, ⟨r, ⟨z.2, r.exponent⟩⟩)

theorem ballExact_spec (p : Prog) (hg : Good lane ts p) (r : Rec) (C e : Int) (h : HoldsRec lane ts p r C e) :
    Ext lane ts p (ballExact p r).1 ∧ HoldsB lane ts (ballExact p r).1 (ballExact p r).2 C e 0 e := by
  have z := constant_gives lane ts p hg 0 (by decide)
  exact ⟨gives_ext z, holdsRec_ext h (gives_ext z), gives_holds lane ts z, holds_ext h.2 (gives_ext z)⟩

/-- `edouble_record_ball_negate`: the center negated. -/
def ballNegate (p : Prog) (b : Ball) : Prog × Ball :=
  let n := negate p b.center
  (n.1, ⟨n.2, b.radius⟩)

theorem ballNegate_spec (p : Prog) (hg : Good lane ts p) (b : Ball) (C ec R er : Int)
    (h : HoldsB lane ts p b C ec R er) :
    Ext lane ts p (ballNegate p b).1 ∧ HoldsB lane ts (ballNegate p b).1 (ballNegate p b).2 (-C) ec R er := by
  obtain ⟨ne, nh⟩ := negate_spec p hg b.center C ec h.1
  exact ⟨ne, nh, holdsRec_ext h.2 ne⟩

/-- `edouble_record_ball_sum`: the sum of the centers and the sum of the radii. -/
def ballSum (p : Prog) (a b : Ball) (bits : Nat) : Prog × Ball :=
  let s1 := sum p a.center b.center bits
  let s2 := sum s1.1 a.radius b.radius bits
  (s2.1, ⟨s1.2, s2.2⟩)

theorem ballSum_spec (p : Prog) (hg : Good lane ts p) (a b : Ball) (bits : Nat) (Ca eca Ra era Cb ecb Rb erb : Int)
    (ha : HoldsB lane ts p a Ca eca Ra era) (hb : HoldsB lane ts p b Cb ecb Rb erb)
    (hc : (eca - ecb).natAbs < 2 ^ bits) (hr : (era - erb).natAbs < 2 ^ bits) :
    Ext lane ts p (ballSum p a b bits).1 ∧ HoldsB lane ts (ballSum p a b bits).1 (ballSum p a b bits).2
      (sumAt Ca eca Cb ecb) (min eca ecb) (sumAt Ra era Rb erb) (min era erb) := by
  obtain ⟨e1, h1⟩ := sum_spec p hg a.center b.center bits Ca eca Cb ecb ha.1 hb.1 hc
  obtain ⟨e2, h2⟩ := sum_spec _ e1.1 a.radius b.radius bits Ra era Rb erb (holdsRec_ext ha.2 e1) (holdsRec_ext hb.2 e1)
    hr
  exact ⟨ext_trans e1 e2, holdsRec_ext h1 e2, h2⟩

/-- `edouble_record_ball_difference`: the sum with the center of `b` negated. -/
def ballDifference (p : Prog) (a b : Ball) (bits : Nat) : Prog × Ball :=
  let n := ballNegate p b
  ballSum n.1 a n.2 bits

theorem ballDifference_spec (p : Prog) (hg : Good lane ts p) (a b : Ball) (bits : Nat)
    (Ca eca Ra era Cb ecb Rb erb : Int)
    (ha : HoldsB lane ts p a Ca eca Ra era) (hb : HoldsB lane ts p b Cb ecb Rb erb)
    (hc : (eca - ecb).natAbs < 2 ^ bits) (hr : (era - erb).natAbs < 2 ^ bits) :
    Ext lane ts p (ballDifference p a b bits).1 ∧ HoldsB lane ts (ballDifference p a b bits).1
      (ballDifference p a b bits).2 (sumAt Ca eca (-Cb) ecb) (min eca ecb) (sumAt Ra era Rb erb) (min era erb) := by
  obtain ⟨ne, nh⟩ := ballNegate_spec p hg b Cb ecb Rb erb hb
  obtain ⟨se, sh⟩ := ballSum_spec _ ne.1 a _ bits Ca eca Ra era (-Cb) ecb Rb erb (holdsB_ext ha ne) nh hc hr
  exact ⟨ext_trans ne se, sh⟩

/-- `edouble_record_size`: the magnitude of the mantissa. -/
def size (p : Prog) (r : Rec) : Prog × Rec :=
  let a := Record.absolute p r.mantissa
  (a.1, ⟨a.2, r.exponent⟩)

theorem size_spec (p : Prog) (hg : Good lane ts p) (r : Rec) (m e : Int) (h : HoldsRec lane ts p r m e) :
    Ext lane ts p (size p r).1 ∧ HoldsRec lane ts (size p r).1 (size p r).2 (m.natAbs : Int) e := by
  have a := absolute_gives lane ts p hg r.mantissa m h.1
  exact ⟨gives_ext a, gives_holds lane ts a, holds_ext h.2 (gives_ext a)⟩

/-- `edouble_record_ball_product`: the product of the centers, and the radius `|c_a| r_b + |c_b| r_a + r_a r_b`. -/
def ballProduct (p : Prog) (a b : Ball) (bits : Nat) : Prog × Ball :=
  let s1 := size p a.center
  let f := product s1.1 s1.2 b.radius
  let s2 := size f.1 b.center
  let g := product s2.1 s2.2 a.radius
  let t := product g.1 a.radius b.radius
  let r1 := sum t.1 f.2 g.2 bits
  let r2 := sum r1.1 r1.2 t.2 bits
  let c := product r2.1 a.center b.center
  (c.1, ⟨c.2, r2.2⟩)

/-- The radius of a product of balls, at its exponent. -/
def productRadius (Ca eca Ra era Cb ecb Rb erb : Int) : Int :=
  sumAt (sumAt (Ca.natAbs * Rb) (eca + erb) (Cb.natAbs * Ra) (ecb + era)) (min (eca + erb) (ecb + era)) (Ra * Rb)
    (era + erb)

theorem ballProduct_spec (p : Prog) (hg : Good lane ts p) (a b : Ball) (bits : Nat) (Ca eca Ra era Cb ecb Rb erb : Int)
    (ha : HoldsB lane ts p a Ca eca Ra era) (hb : HoldsB lane ts p b Cb ecb Rb erb)
    (h1 : (eca + erb - (ecb + era)).natAbs < 2 ^ bits)
    (h2 : (min (eca + erb) (ecb + era) - (era + erb)).natAbs < 2 ^ bits) :
    Ext lane ts p (ballProduct p a b bits).1 ∧ HoldsB lane ts (ballProduct p a b bits).1 (ballProduct p a b bits).2
      (Ca * Cb) (eca + ecb) (productRadius Ca eca Ra era Cb ecb Rb erb)
      (min (min (eca + erb) (ecb + era)) (era + erb)) := by
  obtain ⟨s1e, s1h⟩ := size_spec p hg a.center Ca eca ha.1
  obtain ⟨fe, fh⟩ := product_spec _ s1e.1 _ b.radius _ _ Rb erb s1h (holdsRec_ext hb.2 s1e)
  have e1 := ext_trans s1e fe
  obtain ⟨s2e, s2h⟩ := size_spec _ fe.1 b.center Cb ecb (holdsRec_ext hb.1 e1)
  obtain ⟨ge, gh⟩ := product_spec _ s2e.1 _ a.radius _ _ Ra era s2h (holdsRec_ext ha.2 (ext_trans e1 s2e))
  have e2 := ext_trans s2e ge
  obtain ⟨te, th⟩ := product_spec _ ge.1 a.radius b.radius Ra era Rb erb (holdsRec_ext ha.2 (ext_trans e1 e2))
    (holdsRec_ext hb.2 (ext_trans e1 e2))
  obtain ⟨r1e, r1h⟩ := sum_spec _ te.1 _ _ bits _ _ _ _ (holdsRec_ext fh (ext_trans e2 te)) (holdsRec_ext gh te) h1
  obtain ⟨r2e, r2h⟩ := sum_spec _ r1e.1 _ _ bits _ _ _ _ r1h (holdsRec_ext th r1e) h2
  have e3 := ext_trans te (ext_trans r1e r2e)
  obtain ⟨ce, ch⟩ := product_spec _ r2e.1 a.center b.center Ca eca Cb ecb
    (holdsRec_ext ha.1 (ext_trans e1 (ext_trans e2 e3)))
    (holdsRec_ext hb.1 (ext_trans e1 (ext_trans e2 e3)))
  exact ⟨ext_trans e1 (ext_trans e2 (ext_trans e3 ce)), ch, holdsRec_ext r2h ce⟩

/-- `edouble_record_ball_times_two_to`: both exponents moved by a constant power. -/
def ballTimesTwoTo (p : Prog) (b : Ball) (power : Int) : Prog × Ball :=
  let m := Record.signed p power
  let c := step m.1 .sum b.center.exponent m.2 0
  let r := step c.1 .sum b.radius.exponent m.2 0
  (r.1, ⟨⟨b.center.mantissa, c.2⟩, ⟨b.radius.mantissa, r.2⟩⟩)

theorem ballTimesTwoTo_spec (p : Prog) (hg : Good lane ts p) (b : Ball) (power C ec R er : Int)
    (h : HoldsB lane ts p b C ec R er) (hp : -2 ^ 63 ≤ power ∧ power < 2 ^ 63) :
    Ext lane ts p (ballTimesTwoTo p b power).1 ∧
      HoldsB lane ts (ballTimesTwoTo p b power).1 (ballTimesTwoTo p b power).2 C (ec + power) R (er + power) := by
  have m := signed_gives lane ts p hg power hp
  have c := bin_gives lane ts _ m.1 .sum b.center.exponent _ ec power (ec + power) (holds_ext h.1.2 (gives_ext m))
    (gives_holds lane ts m) rfl rfl rfl
  have r := bin_gives lane ts _ c.1 .sum b.radius.exponent _ er power (er + power)
    (holds_ext h.2.2 (ext_trans (gives_ext m) (gives_ext c))) (gives_after m (gives_ext c)) rfl rfl rfl
  have e1 := ext_trans (gives_ext m) (ext_trans (gives_ext c) (gives_ext r))
  exact ⟨e1, ⟨holds_ext h.1.1 e1, gives_after c (gives_ext r)⟩, holds_ext h.2.1 e1, gives_holds lane ts r⟩

/-- `edouble_record_ball_down`: the center less the radius. -/
def ballDown (p : Prog) (b : Ball) (bits : Nat) : Prog × Rec := difference p b.center b.radius bits

/-- `edouble_record_ball_up`: the center more the radius. -/
def ballUp (p : Prog) (b : Ball) (bits : Nat) : Prog × Rec := sum p b.center b.radius bits

/-- `edouble_record_ball_above`: the lower end of `a` above the upper end of `b`. -/
def ballAbove (p : Prog) (a b : Ball) (bits : Nat) : Prog × Nat :=
  let d := ballDown p a bits
  let u := ballUp d.1 b bits
  above u.1 d.2 u.2 bits

theorem ballAbove_spec (p : Prog) (hg : Good lane ts p) (a b : Ball) (bits : Nat) (Ca eca Ra era Cb ecb Rb erb : Int)
    (ha : HoldsB lane ts p a Ca eca Ra era) (hb : HoldsB lane ts p b Cb ecb Rb erb)
    (hra : (eca - era).natAbs < 2 ^ bits) (hrb : (ecb - erb).natAbs < 2 ^ bits)
    (hs : (min eca era - min ecb erb).natAbs < 2 ^ bits) :
    Gives lane ts p (ballAbove p a b bits).1 (ballAbove p a b bits).2
      (some (if sumAt Cb ecb Rb erb * 2 ^ (min ecb erb - min (min eca era) (min ecb erb)).toNat <
        sumAt Ca eca (-Ra) era * 2 ^ (min eca era - min (min eca era) (min ecb erb)).toNat then 1 else 0)) := by
  obtain ⟨de, dh⟩ := difference_spec p hg a.center a.radius bits Ca eca Ra era ha.1 ha.2 hra
  obtain ⟨ue, uh⟩ := sum_spec _ de.1 b.center b.radius bits Cb ecb Rb erb (holdsRec_ext hb.1 de) (holdsRec_ext hb.2 de)
    hrb
  have ab := above_spec _ ue.1 _ _ bits _ _ _ _ (holdsRec_ext dh ue) uh hs
  exact ext_then (ext_trans de ue) ab

/-! ## The read of a ball at an exponent -/

/-- The read of a mantissa at `E` where the program knows its exponent `k`: the lift by a known power where `k` is
the larger. Else the quotient toward zero, or the ceiling. The flag of the cut is a constant. -/
def readKnown (p : Prog) (r : Rec) (k E : Int) (ceiling : Bool) : Prog × Nat × Nat :=
  let pw := spreadPower p k E
  let ct := Record.constant pw.1 (if k - E < 0 then 1 else 0)
  if 0 ≤ k - E then
    let m := step ct.1 .product r.mantissa pw.2 0
    (m.1, m.2, ct.2)
  else if ceiling = false then
    let q := step ct.1 .quotient r.mantissa pw.2 0
    (q.1, q.2, ct.2)
  else
    let fc := floorCeiling ct.1 r.mantissa pw.2
    (fc.1, fc.2.2, ct.2)

/-- The quotient toward zero, or the ceiling, of the read with the spread of each lane. -/
def readDivided (p : Prog) (m pw : Nat) (ceiling : Bool) : Prog × Nat :=
  if ceiling = false then step p .quotient m pw 0
  else
    let fc := floorCeiling p m pw
    (fc.1, fc.2.2)

/-- The read of a mantissa at `E` with the spread of each lane. The flag of the cut is `1 - lifting`. -/
def readUnknown (p : Prog) (r : Rec) (E : Int) (range : Nat) (ceiling : Bool) : Prog × Nat × Nat :=
  let t := Record.signed p E
  let o := Record.constant t.1 1
  let ab := Record.above o.1 t.2 r.exponent
  let li := step ab.1 .difference o.2 ab.2 0
  let df := step li.1 .difference r.exponent t.2 0
  let ad := Record.absolute df.1 df.2
  let pw := Record.twoTo ad.1 ad.2 range
  let o2 := Record.constant pw.1 1
  let ct := step o2.1 .difference o2.2 li.2 0
  let dv := readDivided ct.1 r.mantissa pw.2 ceiling
  let pm := step dv.1 .product r.mantissa pw.2 0
  let se := Record.select pm.1 li.2 pm.2 dv.2
  (se.1, se.2, ct.2)

/-- `edouble_record_read_at`: the value and the flag of the cut. -/
def readAt (p : Prog) (r : Rec) (E : Int) (range : Nat) (ceiling : Bool) : Prog × Nat × Nat :=
  match knownAt p r.exponent with
  | some k => readKnown p r k E ceiling
  | none => readUnknown p r E range ceiling

/-- What a read gives: the lift where `e` is the larger, with no cut. Else a cut, and the quotient toward zero or the
ceiling over `2^(E - e)`. -/
def ReadValue (M e E : Int) (ceiling : Bool) (v cut : Int) : Prop :=
  (E ≤ e → v = M * 2 ^ (e - E).toNat ∧ cut = 0) ∧
    (e < E → cut = 1 ∧ (ceiling = false → v = M.tdiv (2 ^ (E - e).toNat)) ∧
      (ceiling = true → CeilingOf M (2 ^ (E - e).toNat) v))

theorem readDivided_spec (p : Prog) (hg : Good lane ts p) (m pw : Nat) (ceiling : Bool) (M P : Int)
    (hm : Holds lane ts p m M) (hp : Holds lane ts p pw P) (h0 : P ≠ 0) :
    ∃ v, Ext lane ts p (readDivided p m pw ceiling).1 ∧ Holds lane ts (readDivided p m pw ceiling).1
      (readDivided p m pw ceiling).2 v ∧ (ceiling = false → v = M.tdiv P) ∧ (ceiling = true → CeilingOf M P v) := by
  unfold readDivided
  cases ceiling
  · have q := bin_gives lane ts p hg .quotient m pw M P (M.tdiv P) hm hp rfl rfl (by simp [Record.opResult, h0])
    exact ⟨_, gives_ext q, gives_holds lane ts q, fun _ => rfl, fun h => by simp at h⟩
  · obtain ⟨fe, _, c, _, ch, _, cc⟩ := floorCeiling_gives p hg m pw M P hm hp h0
    exact ⟨c, fe, ch, fun h => by simp at h, fun _ => cc⟩

theorem readKnown_spec (p : Prog) (hg : Good lane ts p) (r : Rec) (E : Int) (ceiling : Bool) (M e : Int)
    (h : HoldsRec lane ts p r M e) :
    ∃ v cut, Ext lane ts p (readKnown p r e E ceiling).1 ∧
      Holds lane ts (readKnown p r e E ceiling).1 (readKnown p r e E ceiling).2.1 v ∧
      Holds lane ts (readKnown p r e E ceiling).1 (readKnown p r e E ceiling).2.2 cut ∧
      ReadValue M e E ceiling v cut := by
  have pw := spreadPower_gives p hg e E
  have pwv : Holds lane ts _ _ ((2 : Int) ^ (e - E).natAbs) := gives_holds lane ts pw
  have ct := constant_gives lane ts _ pw.1 (if e - E < 0 then 1 else 0) (by split <;> decide)
  have e1 := ext_trans (gives_ext pw) (gives_ext ct)
  have p0 : (2 : Int) ^ (e - E).natAbs ≠ 0 := Int.ne_of_gt (Int.pow_pos (by decide))
  unfold readKnown
  by_cases c : 0 ≤ e - E
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
    have mm := bin_gives lane ts _ ct.1 .product r.mantissa _ M _ (M * 2 ^ (e - E).natAbs) (holds_ext h.1 e1)
      (holds_ext pwv (gives_ext ct)) rfl rfl rfl
    have n : (e - E).natAbs = (e - E).toNat := by omega
    refine ⟨_, _, ext_trans e1 (gives_ext mm), gives_holds lane ts mm, gives_after ct (gives_ext mm),
      ⟨fun _ => ⟨by rw [n], ?_⟩, fun h => absurd h (by omega)⟩⟩
    simp [Int.not_lt.mpr c]
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
    have n : (e - E).natAbs = (E - e).toNat := by omega
    have cut1 : ((if e - E < 0 then 1 else 0 : Nat) : Int) = 1 := by simp [Int.not_le.mp c]
    cases ceiling
    · simp only [↓reduceIte]
      have q := bin_gives lane ts _ ct.1 .quotient r.mantissa _ M _ (M.tdiv (2 ^ (e - E).natAbs)) (holds_ext h.1 e1)
        (holds_ext pwv (gives_ext ct)) rfl rfl (by simp [Record.opResult, p0])
      refine ⟨_, _, ext_trans e1 (gives_ext q), gives_holds lane ts q, gives_after ct (gives_ext q),
        fun h => absurd h (by omega), fun _ => ⟨cut1, fun _ => by rw [n], fun h => by simp at h⟩⟩
    · simp only [Bool.true_eq_false, ↓reduceIte]
      obtain ⟨fe, _, cv, _, ch, _, cc⟩ := floorCeiling_gives _ ct.1 r.mantissa _ M _ (holds_ext h.1 e1)
        (holds_ext pwv (gives_ext ct)) p0
      rw [n] at cc
      exact ⟨cv, _, ext_trans e1 fe, ch, holds_ext (gives_holds lane ts ct) fe, fun h => absurd h (by omega),
        fun _ => ⟨cut1, fun h => by simp at h, fun _ => cc⟩⟩

set_option maxRecDepth 8000 in
theorem readUnknown_spec (p : Prog) (hg : Good lane ts p) (r : Rec) (E : Int) (range : Nat) (ceiling : Bool)
    (M e : Int) (h : HoldsRec lane ts p r M e) (hE : -2 ^ 63 ≤ E ∧ E < 2 ^ 63) (hs : (e - E).natAbs < 2 ^ range) :
    ∃ v cut, Ext lane ts p (readUnknown p r E range ceiling).1 ∧
      Holds lane ts (readUnknown p r E range ceiling).1 (readUnknown p r E range ceiling).2.1 v ∧
      Holds lane ts (readUnknown p r E range ceiling).1 (readUnknown p r E range ceiling).2.2 cut ∧
      ReadValue M e E ceiling v cut := by
  have t := signed_gives lane ts p hg E hE
  have o := constant_gives lane ts _ t.1 1 (by decide)
  have e0 := ext_trans (gives_ext t) (gives_ext o)
  have ab := above_gives lane ts _ o.1 _ r.exponent E e (gives_after t (gives_ext o)) (holds_ext h.2 e0)
  have li := bin_gives lane ts _ ab.1 .difference _ _ 1 _ _ (gives_after o (gives_ext ab)) (gives_holds lane ts ab) rfl
    rfl rfl
  have e1 := ext_trans e0 (ext_trans (gives_ext ab) (gives_ext li))
  have df := bin_gives lane ts _ li.1 .difference r.exponent _ e E (e - E) (holds_ext h.2 e1)
    (gives_after t (ext_trans (gives_ext o) (ext_trans (gives_ext ab) (gives_ext li)))) rfl rfl rfl
  have ad := absolute_gives lane ts _ df.1 _ (e - E) (gives_holds lane ts df)
  have pw := twoTo_gives lane ts _ ad.1 _ range (e - E).natAbs (gives_holds lane ts ad) hs
  have o2 := constant_gives lane ts _ pw.1 1 (by decide)
  have e2 := ext_trans (gives_ext df) (ext_trans (gives_ext ad) (ext_trans (gives_ext pw) (gives_ext o2)))
  have ct := bin_gives lane ts _ o2.1 .difference _ _ 1 _ _ (gives_holds lane ts o2) (gives_after li (ext_trans e2
    (ext_refl o2.1))) rfl rfl rfl
  have p0 : (2 : Int) ^ (e - E).natAbs ≠ 0 := Int.ne_of_gt (Int.pow_pos (by decide))
  have e3 := ext_trans e1 (ext_trans e2 (gives_ext ct))
  obtain ⟨dv, de, dh, d1, d2⟩ := readDivided_spec _ ct.1 r.mantissa _ ceiling M _ (holds_ext h.1 e3)
    (gives_after pw (ext_trans (gives_ext o2) (gives_ext ct))) p0
  have pm := bin_gives lane ts _ de.1 .product r.mantissa _ M _ (M * 2 ^ (e - E).natAbs)
    (holds_ext h.1 (ext_trans e3 de))
    (gives_after pw (ext_trans (gives_ext o2) (ext_trans (gives_ext ct) de))) rfl rfl rfl
  have L01 : (1 - if e < E then 1 else 0 : Int) = 0 ∨ (1 - if e < E then 1 else 0 : Int) = 1 := by split <;> simp
  have se := select_gives lane ts _ pm.1 _ _ _ _ _ dv
    (gives_after li (ext_trans e2 (ext_trans (gives_ext ct) (ext_trans de (gives_ext pm))))) L01
    (gives_holds lane ts pm) (holds_ext dh (gives_ext pm))
  refine ⟨_, _, ext_trans e3 (ext_trans de (ext_trans (gives_ext pm) (gives_ext se))), gives_holds lane ts se,
    gives_after ct (ext_trans de (ext_trans (gives_ext pm) (gives_ext se))), fun c => ?_, fun c => ?_⟩
  · have n : (e - E).natAbs = (e - E).toNat := by omega
    have q : ¬ e < E := by omega
    simp [q, n]
  · have n : (e - E).natAbs = (E - e).toNat := by omega
    rw [show (1 - if e < E then (1 : Int) else 0) = 0 by simp [c]]
    simp only [Int.zero_ne_one, ↓reduceIte]
    refine ⟨by simp, fun f => by rw [d1 f, n], fun f => by rw [← n]; exact d2 f⟩

theorem readAt_spec (p : Prog) (hg : Good lane ts p) (r : Rec) (E : Int) (range : Nat) (ceiling : Bool) (M e : Int)
    (h : HoldsRec lane ts p r M e) (hE : -2 ^ 63 ≤ E ∧ E < 2 ^ 63) (hs : (e - E).natAbs < 2 ^ range) :
    ∃ v cut, Ext lane ts p (readAt p r E range ceiling).1 ∧
      Holds lane ts (readAt p r E range ceiling).1 (readAt p r E range ceiling).2.1 v ∧
      Holds lane ts (readAt p r E range ceiling).1 (readAt p r E range ceiling).2.2 cut ∧
      ReadValue M e E ceiling v cut := by
  unfold readAt
  cases hk : knownAt p r.exponent with
  | none => exact readUnknown_spec p hg r E range ceiling M e h hE hs
  | some k =>
    obtain ⟨f, rk, _⟩ := known_spec lane ts p hg r.exponent k hk
    have ek : k = e := by
      have := (h.2 f).2
      rw [rk] at this
      exact Option.some.inj this
    subst ek
    exact readKnown_spec p hg r E ceiling M k h

/-! ## The close of a read -/

/-- The unit of `E` at the exponent `Er`. -/
def unitAt (E Er : Int) : Int := if Er ≤ E then 2 ^ (E - Er).toNat else 1

/-- The register of the unit: a power of two where `E` is the larger. -/
def unitReg (p : Prog) (E Er : Int) : Prog × Nat :=
  if Er ≤ E then spreadPower p E Er else Record.constant p 1

theorem unitReg_spec (p : Prog) (hg : Good lane ts p) (E Er : Int) :
    Gives lane ts p (unitReg p E Er).1 (unitReg p E Er).2 (some (unitAt E Er)) := by
  unfold unitReg unitAt
  by_cases c : Er ≤ E
  · simp only [c, ↓reduceIte]
    have g := spreadPower_gives p hg E Er
    rw [show (E - Er).natAbs = (E - Er).toNat by omega] at g
    exact g
  · simp only [c, ↓reduceIte]
    exact constant_gives lane ts p hg 1 (by decide)

/-- `edouble_record_ball_close`: the unit of `E` at `Er` widens the radius where the read cut the center. The flag
`fits` is 1 where the center lies below `2^(bits - 1)` in size and the radius below `2^radius_bits`. The center wraps
to `bits` and the radius narrows to `radius_bits`. A width of 0 bits fails the program, and the call gives register 0
in each place. -/
def close (p : Prog) (center radius cut : Nat) (E : Int) (bits : Nat) (Er : Int) (rbits : Nat) : Prog × Ball × Nat :=
  if bits = 0 then ((Record.refused p).1, ⟨⟨0, 0⟩, ⟨0, 0⟩⟩, 0) else
  let un := unitReg p E Er
  let pc := step un.1 .product cut un.2 0
  let wd := step pc.1 .sum radius pc.2 0
  let one := Record.constant wd.1 1
  let ac := Record.absolute one.1 center
  let mk := Record.mask ac.1 (bits - 1)
  let ab := Record.above mk.1 ac.2 mk.2
  let cf := step ab.1 .difference one.2 ab.2 0
  let mr := Record.mask cf.1 rbits
  let ar := Record.above mr.1 wd.2 mr.2
  let rf := step ar.1 .difference one.2 ar.2 0
  let fi := step rf.1 .product cf.2 rf.2 0
  let wc := Record.wrap fi.1 center bits
  let se := Record.signed wc.1 E
  let nr := Record.narrow se.1 wd.2 rbits
  let sr := Record.signed nr.1 Er
  (sr.1, ⟨⟨wc.2, se.2⟩, ⟨nr.2, sr.2⟩⟩, fi.2)

/-- The flag of the close. -/
def fitsOf (C W : Int) (bits rbits : Nat) : Int :=
  if (C.natAbs : Int) < 2 ^ (bits - 1) ∧ W < 2 ^ rbits then 1 else 0

set_option maxRecDepth 8000 in
theorem close_spec (p : Prog) (hg : Good lane ts p) (center radius cut : Nat) (E : Int) (bits : Nat) (Er : Int)
    (rbits : Nat) (C R F : Int) (hc : Holds lane ts p center C) (hr : Holds lane ts p radius R)
    (hf : Holds lane ts p cut F) (hE : -2 ^ 63 ≤ E ∧ E < 2 ^ 63) (hEr : -2 ^ 63 ≤ Er ∧ Er < 2 ^ 63) :
    Ext lane ts p (close p center radius cut E bits Er rbits).1 ∧
      HoldsB lane ts (close p center radius cut E bits Er rbits).1 (close p center radius cut E bits Er rbits).2.1
        (C.bmod (2 ^ bits)) E (Record.andInt (R + F * unitAt E Er) (2 ^ rbits - 1)) Er ∧
      Holds lane ts (close p center radius cut E bits Er rbits).1 (close p center radius cut E bits Er rbits).2.2
        (fitsOf C (R + F * unitAt E Er) bits rbits) := by
  unfold close
  by_cases z : bits = 0
  · rw [ite_eq_left_of_eq_true _ _ (eq_true z)]
    have f : ∀ x a, Holds lane ts (Record.refused p).1 x a := fun _ _ g => by simp [Record.refused] at g
    exact ⟨gives_ext (Record.refused_gives lane ts p none), ⟨⟨f _ _, f _ _⟩, f _ _, f _ _⟩, f _ _⟩
  rw [ite_eq_right_of_eq_false _ _ (eq_false z)]
  dsimp only
  have un := unitReg_spec p hg E Er
  have pc := bin_gives lane ts _ un.1 .product cut _ F _ (F * unitAt E Er) (holds_ext hf (gives_ext un))
    (gives_holds lane ts un) rfl rfl rfl
  have e1 := ext_trans (gives_ext un) (gives_ext pc)
  have wd := bin_gives lane ts _ pc.1 .sum radius _ R _ (R + F * unitAt E Er) (holds_ext hr e1) (gives_holds lane ts pc)
    rfl rfl rfl
  have one := constant_gives lane ts _ wd.1 1 (by decide)
  have e2 := ext_trans e1 (ext_trans (gives_ext wd) (gives_ext one))
  have ac := absolute_gives lane ts _ one.1 center C (holds_ext hc e2)
  have mk := Record.mask_gives lane ts _ ac.1 (bits - 1)
  have ab := above_gives lane ts _ mk.1 _ _ _ _ (gives_after ac (gives_ext mk)) (gives_holds lane ts mk)
  have e3 := ext_trans (gives_ext ac) (ext_trans (gives_ext mk) (gives_ext ab))
  have cf := bin_gives lane ts _ ab.1 .difference _ _ 1 _ _ (gives_after one e3) (gives_holds lane ts ab) rfl rfl rfl
  have mr := Record.mask_gives lane ts _ cf.1 rbits
  have ar := above_gives lane ts _ mr.1 _ _ _ _ (gives_after wd (ext_trans (gives_ext one) (ext_trans e3
    (ext_trans (gives_ext cf) (gives_ext mr))))) (gives_holds lane ts mr)
  have e4 := ext_trans (gives_ext cf) (ext_trans (gives_ext mr) (gives_ext ar))
  have rf := bin_gives lane ts _ ar.1 .difference _ _ 1 _ _ (gives_after one (ext_trans e3 e4)) (gives_holds lane ts ar)
    rfl rfl rfl
  have fi := bin_gives lane ts _ rf.1 .product _ _ _ _ _ (gives_after cf (ext_trans (gives_ext mr) (ext_trans
    (gives_ext ar) (gives_ext rf)))) (gives_holds lane ts rf) rfl rfl rfl
  have e5 := ext_trans e4 (ext_trans (gives_ext rf) (gives_ext fi))
  have wc := Record.wrap_gives lane ts _ fi.1 center bits C (holds_ext hc (ext_trans e2 (ext_trans e3 e5)))
  have se := signed_gives lane ts _ wc.1 E hE
  have mk2 := Record.mask_gives lane ts _ se.1 rbits
  have an := bin_gives lane ts _ mk2.1 .and _ _ _ _ (Record.andInt (R + F * unitAt E Er) (2 ^ rbits - 1))
    (gives_after wd (ext_trans (gives_ext one) (ext_trans e3 (ext_trans e5 (ext_trans (gives_ext wc)
    (ext_trans (gives_ext se) (gives_ext mk2))))))) (gives_holds lane ts mk2) rfl rfl rfl
  have sr := signed_gives lane ts _ an.1 Er hEr
  have e6 := ext_trans (gives_ext wc) (ext_trans (gives_ext se) (ext_trans (gives_ext mk2) (ext_trans (gives_ext an)
    (gives_ext sr))))
  refine ⟨ext_trans e2 (ext_trans e3 (ext_trans e5 e6)),
    ⟨⟨gives_after wc (ext_trans (gives_ext se) (ext_trans (gives_ext mk2) (ext_trans (gives_ext an) (gives_ext sr)))),
      gives_after se (ext_trans (gives_ext mk2) (ext_trans (gives_ext an) (gives_ext sr)))⟩,
      gives_after an (gives_ext sr), gives_holds lane ts sr⟩, holds_value lane ts (gives_after fi e6) ?_⟩
  unfold fitsOf
  have x1 : (if (2 : Int) ^ (bits - 1) - 1 < (C.natAbs : Int) then (1 : Int) else 0) =
      if (C.natAbs : Int) < 2 ^ (bits - 1) then 0 else 1 := by
    split <;> split <;> omega
  have x2 : (if (2 : Int) ^ rbits - 1 < R + F * unitAt E Er then (1 : Int) else 0) =
      if R + F * unitAt E Er < 2 ^ rbits then 0 else 1 := by
    split <;> split <;> omega
  rw [x1, x2]
  by_cases a : (C.natAbs : Int) < 2 ^ (bits - 1)
  · by_cases b : R + F * unitAt E Er < 2 ^ rbits
    · rw [ite_eq_left_of_eq_true _ _ (eq_true a), ite_eq_left_of_eq_true _ _ (eq_true b),
        ite_eq_left_of_eq_true _ _ (eq_true ⟨a, b⟩)]
      rfl
    · rw [ite_eq_left_of_eq_true _ _ (eq_true a), ite_eq_right_of_eq_false _ _ (eq_false b),
        ite_eq_right_of_eq_false _ _ (eq_false (show ¬ ((C.natAbs : Int) < 2 ^ (bits - 1) ∧
          R + F * unitAt E Er < 2 ^ rbits) from fun h => b h.2))]
      rfl
  · rw [ite_eq_right_of_eq_false _ _ (eq_false a), ite_eq_right_of_eq_false _ _ (eq_false (show ¬ ((C.natAbs : Int) <
      2 ^ (bits - 1) ∧ R + F * unitAt E Er < 2 ^ rbits) from fun h => a h.1))]
    simp

/-! ## The read of a ball -/

/-- `edouble_record_ball_at`: the center read toward zero at `E`, the radius read up at `Er`, then the close. -/
def ballAt (p : Prog) (b : Ball) (E : Int) (bits : Nat) (Er : Int) (rbits range : Nat) : Prog × Ball × Nat :=
  let c := readAt p b.center E range false
  let r := readAt c.1 b.radius Er range true
  close r.1 c.2.1 r.2.1 c.2.2 E bits Er rbits

theorem ballAt_spec (p : Prog) (hg : Good lane ts p) (b : Ball) (E : Int) (bits : Nat) (Er : Int) (rbits range : Nat)
    (C ec R er : Int) (h : HoldsB lane ts p b C ec R er) (hE : -2 ^ 63 ≤ E ∧ E < 2 ^ 63)
    (hEr : -2 ^ 63 ≤ Er ∧ Er < 2 ^ 63) (hc : (ec - E).natAbs < 2 ^ range) (hr : (er - Er).natAbs < 2 ^ range) :
    ∃ cv cut rv rcut, Ext lane ts p (ballAt p b E bits Er rbits range).1 ∧
      HoldsB lane ts (ballAt p b E bits Er rbits range).1 (ballAt p b E bits Er rbits range).2.1 (cv.bmod (2 ^ bits)) E
        (Record.andInt (rv + cut * unitAt E Er) (2 ^ rbits - 1)) Er ∧
      Holds lane ts (ballAt p b E bits Er rbits range).1 (ballAt p b E bits Er rbits range).2.2
        (fitsOf cv (rv + cut * unitAt E Er) bits rbits) ∧
      ReadValue C ec E false cv cut ∧ ReadValue R er Er true rv rcut := by
  obtain ⟨cv, cut, ce, cvh, cuth, cr⟩ := readAt_spec p hg b.center E range false C ec h.1 hE hc
  obtain ⟨rv, rcut, re, rvh, _, rr⟩ := readAt_spec _ ce.1 b.radius Er range true R er (holdsRec_ext h.2 ce) hEr hr
  obtain ⟨xe, xh, xf⟩ := close_spec _ re.1 _ _ _ E bits Er rbits cv rv cut (holds_ext cvh re) rvh (holds_ext cuth re)
    hE hEr
  exact ⟨cv, cut, rv, rcut, ext_trans ce (ext_trans re xe), xh, xf, cr, rr⟩

/-! ## The values that the program knows -/

/-- A later program fails only where an earlier one failed, and keeps each value that the earlier one knows. -/
def Kept (p q : Prog) : Prop := q.failed = false → p.failed = false ∧ p.known <+: q.known

theorem kept_refl (p : Prog) : Kept p p := fun f => ⟨f, List.prefix_refl _⟩

theorem kept_trans {p q r : Prog} (h1 : Kept p q) (h2 : Kept q r) : Kept p r := fun f =>
  ⟨(h1 (h2 f).1).1, (h1 (h2 f).1).2.trans (h2 f).2⟩

theorem kept_known {p q : Prog} (h : Kept p q) {i : Nat} {v : Int} (hk : knownAt p i = some v)
    (f : q.failed = false) : knownAt q i = some v := by
  obtain ⟨pf, t, e⟩ := h f
  unfold knownAt at hk ⊢
  simp only [pf, f, Bool.false_eq_true, ↓reduceIte] at hk ⊢
  rw [List.getD_eq_getElem?_getD] at hk ⊢
  have il : i < p.known.length := by
    rcases Nat.lt_or_ge i p.known.length with c | c
    · exact c
    · rw [List.getElem?_eq_none c] at hk
      simp at hk
  rw [← e, List.getElem?_append_left il]
  exact hk

/-- A value that the program knows, after a later call. -/
theorem known_after {p q : Prog} {i : Nat} {v : Int} (hk : p.failed = false → knownAt p i = some v)
    (h : Kept p q) : q.failed = false → knownAt q i = some v := fun f => kept_known h (hk (h f).1) f

theorem append_kept (p : Prog) (s : Record.Step) (v : Option Int) : Kept p (Record.append p s v).1 := by
  unfold Record.append
  by_cases c : p.failed = false ∧ p.pool p.steps.length = true
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
    exact fun _ => ⟨c.1, List.prefix_append _ _⟩
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
    intro f
    simp at f

theorem fold_kept (p : Prog) (v : Int) : Kept p (Record.fold p v).1 := by
  unfold Record.fold
  split
  · exact append_kept _ _ _
  · exact kept_trans (append_kept _ _ _) (kept_trans (append_kept _ _ _) (append_kept _ _ _))

theorem rest_kept (p : Prog) (op : Op) (l r m : Nat) (ka kb : Option Int) :
    Kept p (Record.rest p op l r m ka kb).1 := by
  unfold Record.rest
  split
  · exact kept_refl p
  split
  · exact kept_refl p
  split
  · exact fold_kept p 0
  split
  · exact kept_refl p
  split
  · exact kept_refl p
  exact append_kept _ _ _

theorem refused_kept (p : Prog) : Kept p (Record.refused p).1 := fun f => by simp [Record.refused] at f

theorem step_kept (p : Prog) (op : Op) (l r m : Nat) : Kept p (step p op l r m).1 := by
  unfold step
  by_cases narrow : op = .wrap ∧ r < 4
  · rw [ite_eq_left_of_eq_true _ _ (eq_true narrow)]
    exact refused_kept p
  rw [ite_eq_right_of_eq_false _ _ (eq_false narrow)]
  dsimp only
  split
  · split
    · exact fold_kept _ _
    · exact rest_kept _ _ _ _ _ _ _
  · exact rest_kept _ _ _ _ _ _ _

theorem constant_kept (p : Prog) (v : Nat) : Kept p (Record.constant p v).1 := append_kept _ _ _

theorem negate_kept (p : Prog) (x : Nat) : Kept p (Record.negate p x).1 :=
  kept_trans (constant_kept _ _) (step_kept _ _ _ _ _)

theorem absolute_kept (p : Prog) (x : Nat) : Kept p (Record.absolute p x).1 := step_kept _ _ _ _ _

theorem above_kept (p : Prog) (l r : Nat) : Kept p (Record.above p l r).1 :=
  kept_trans (step_kept _ _ _ _ _) (kept_trans (step_kept _ _ _ _ _) (kept_trans (step_kept _ _ _ _ _)
    (kept_trans (constant_kept _ _) (step_kept _ _ _ _ _))))

theorem select_kept (p : Prog) (flag x y : Nat) : Kept p (Record.select p flag x y).1 := by
  unfold Record.select
  split
  · exact kept_refl p
  · exact kept_trans (step_kept _ _ _ _ _) (kept_trans (step_kept _ _ _ _ _) (step_kept _ _ _ _ _))

theorem powerTwoLoop_kept : ∀ (k : Nat) (p : Prog) (out : Nat), Kept p (Record.powerTwoLoop p out k).1
  | 0, p, _ => kept_refl p
  | k + 1, _, _ =>
    kept_trans (constant_kept _ _) (kept_trans (step_kept _ _ _ _ _) (powerTwoLoop_kept k _ _))

theorem powerTwo_kept (p : Prog) (bits : Nat) : Kept p (Record.powerTwo p bits).1 :=
  kept_trans (constant_kept _ _) (powerTwoLoop_kept _ _ _)

theorem bitOf_kept (p : Prog) (x k : Nat) : Kept p (Record.bitOf p x k).1 :=
  kept_trans (powerTwo_kept _ _) (kept_trans (step_kept _ _ _ _ _) (step_kept _ _ _ _ _))

theorem twoFrom_kept (e one : Nat) : ∀ (k j : Nat) (p : Prog) (pw : Nat), Kept p (Record.twoFrom p e one pw j k).1
  | 0, _, p, _ => kept_refl p
  | k + 1, j, p, pw => by
    simp only [Record.twoFrom]
    have k1 := bitOf_kept p e j
    generalize Record.bitOf p e j = st at k1 ⊢
    have k2 := powerTwo_kept st.1 (2 ^ j % 2 ^ 32)
    generalize Record.powerTwo st.1 (2 ^ j % 2 ^ 32) = pt at k2 ⊢
    have k3 := select_kept pt.1 st.2 pt.2 one
    generalize Record.select pt.1 st.2 pt.2 one = se at k3 ⊢
    have k4 : Kept se.1 (if j = 0 then se else step se.1 .product pw se.2 0).1 := by
      split
      · exact kept_refl _
      · exact step_kept _ _ _ _ _
    generalize (if j = 0 then se else step se.1 .product pw se.2 0) = pr at k4 ⊢
    exact kept_trans k1 (kept_trans k2 (kept_trans k3 (kept_trans k4 (twoFrom_kept e one k _ _ _))))

theorem twoTo_kept (p : Prog) (e bits : Nat) : Kept p (Record.twoTo p e bits).1 := by
  unfold Record.twoTo
  by_cases wide : 32 < bits
  · rw [ite_eq_left_of_eq_true _ _ (eq_true wide)]
    exact refused_kept p
  rw [ite_eq_right_of_eq_false _ _ (eq_false wide)]
  exact kept_trans (constant_kept _ _) (twoFrom_kept _ _ _ _ _ _)

theorem spreadPower_kept (p : Prog) (a b : Int) : Kept p (spreadPower p a b).1 := by
  unfold spreadPower spreadSize
  by_cases c : (a - b).natAbs < 2 ^ 32
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
    exact powerTwo_kept _ _
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
    exact kept_trans (refused_kept p) (powerTwo_kept _ _)

theorem lineUp_kept (p : Prog) (ae be bits : Nat) : Kept p (lineUp p ae be bits).prog := by
  unfold lineUp
  split
  · exact kept_trans (spreadPower_kept _ _ _) (constant_kept _ _)
  · exact kept_trans (step_kept _ _ _ _ _) (kept_trans (constant_kept _ _) (kept_trans (above_kept _ _ _)
      (kept_trans (step_kept _ _ _ _ _) (kept_trans (absolute_kept _ _) (twoTo_kept _ _ _)))))

theorem lined_kept (p : Prog) (a b lift aLarger : Nat) (side : Option Bool) :
    Kept p (lined p a b lift aLarger side).1 := by
  rcases side with _ | _ | _
  · exact kept_trans (step_kept _ _ _ _ _) (kept_trans (step_kept _ _ _ _ _) (kept_trans (step_kept _ _ _ _ _)
      (kept_trans (step_kept _ _ _ _ _) (select_kept _ _ _ _))))
  · exact kept_trans (step_kept _ _ _ _ _) (step_kept _ _ _ _ _)
  · exact kept_trans (step_kept _ _ _ _ _) (step_kept _ _ _ _ _)

theorem sum_kept (p : Prog) (a b : Rec) (bits : Nat) : Kept p (sum p a b bits).1 :=
  kept_trans (lineUp_kept _ _ _ _) (kept_trans (lined_kept _ _ _ _ _ _) (select_kept _ _ _ _))

theorem product_kept (p : Prog) (a b : Rec) : Kept p (product p a b).1 :=
  kept_trans (step_kept _ _ _ _ _) (step_kept _ _ _ _ _)

theorem difference_kept (p : Prog) (a b : Rec) (bits : Nat) : Kept p (difference p a b bits).1 :=
  kept_trans (negate_kept _ _) (sum_kept _ _ _ _)

theorem size_kept (p : Prog) (r : Rec) : Kept p (size p r).1 := absolute_kept _ _

/-- A step that the program appends gives the value that it knows, and keeps one known value for each step. -/
theorem append_known (p : Prog) (hl : p.failed = false → p.known.length = p.steps.length) (s : Record.Step)
    (v : Option Int) : (Record.append p s v).1.failed = false →
      (Record.append p s v).1.known.length = (Record.append p s v).1.steps.length ∧
      (Record.append p s v).1.known.getD (Record.append p s v).2 none = v := by
  unfold Record.append
  by_cases c : p.failed = false ∧ p.pool p.steps.length = true
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
    intro _
    have l := hl c.1
    refine ⟨by simp [l], ?_⟩
    rw [List.getD_eq_getElem?_getD, ← l]
    simp
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
    intro f
    simp at f

theorem fold_known (p : Prog) (hl : p.failed = false → p.known.length = p.steps.length) (v : Int) :
    (Record.fold p v).1.failed = false → knownAt (Record.fold p v).1 (Record.fold p v).2 = some v := by
  unfold Record.fold
  split
  · intro f
    simp only [knownAt, f, Bool.false_eq_true, ↓reduceIte]
    exact (append_known p hl _ _ f).2
  · dsimp only
    have h0 := append_known p hl ⟨.constant, 0, 0, 0⟩ (some 0)
    generalize Record.append p ⟨.constant, 0, 0, 0⟩ (some 0) = z at h0 ⊢
    have h1 := append_known z.1 (fun g => (h0 g).1) ⟨.constant, (-v).toNat % 2 ^ 32, (-v).toNat / 2 ^ 32, 0⟩
      (some (-v))
    generalize Record.append z.1 ⟨.constant, (-v).toNat % 2 ^ 32, (-v).toNat / 2 ^ 32, 0⟩ (some (-v)) = c at h1 ⊢
    have h2 := append_known c.1 (fun g => (h1 g).1) ⟨.difference, z.2, c.2, 0⟩ (some v)
    intro f
    simp only [knownAt, f, Bool.false_eq_true, ↓reduceIte]
    exact (h2 f).2

/-- A sum of two known values below `2^62` in size is a known value. -/
theorem step_sum_known (p : Prog) (hg : Good lane ts p) (l r : Nat) (a b : Int) (hl : knownAt p l = some a)
    (hr : knownAt p r = some b) (hs : Record.small (a + b) = true) :
    (step p .sum l r 0).1.failed = false → knownAt (step p .sum l r 0).1 (step p .sum l r 0).2 = some (a + b) := by
  have e : step p .sum l r 0 = Record.fold p (a + b) := by
    simp [step, Record.twoOp, Record.oneOp, hl, hr, Record.foldValue, hs]
  rw [e]
  exact fold_known p (fun f => (hg f).1) (a + b)

/-- The exponent of a product of two known exponents, where their sum lies below `2^62` in size. -/
theorem product_known (p : Prog) (hg : Good lane ts p) (a b : Rec) (A ea B eb : Int)
    (hra : HoldsRec lane ts p a A ea) (hrb : HoldsRec lane ts p b B eb)
    (ha : p.failed = false → knownAt p a.exponent = some ea) (hb : p.failed = false → knownAt p b.exponent = some eb)
    (hs : Record.small (ea + eb) = true) :
    (product p a b).1.failed = false → knownAt (product p a b).1 (product p a b).2.exponent = some (ea + eb) := by
  unfold product
  dsimp only
  have m := bin_gives lane ts p hg .product a.mantissa b.mantissa A B (A * B) hra.1 hrb.1 rfl rfl rfl
  intro f
  have mf := (step_kept _ .sum a.exponent b.exponent 0 f).1
  exact step_sum_known _ m.1 _ _ ea eb (known_after ha (step_kept _ _ _ _ _) mf)
    (known_after hb (step_kept _ _ _ _ _) mf) hs f

/-! ## The line-up of known exponents -/

/-- Two to the size of the spread, modulo `2^bits`, with no bound on the spread. -/
theorem twoTo_wraps (p : Prog) (hg : Good lane ts p) (e bits E : Nat) (hE : Holds lane ts p e E) :
    Gives lane ts p (Record.twoTo p e bits).1 (Record.twoTo p e bits).2 (some (2 ^ (E % 2 ^ bits))) := by
  unfold Record.twoTo
  by_cases wide : 32 < bits
  · rw [ite_eq_left_of_eq_true _ _ (eq_true wide)]
    exact Record.refused_gives lane ts p _
  rw [ite_eq_right_of_eq_false _ _ (eq_false wide)]
  dsimp only
  have o := constant_gives lane ts p hg 1 (by decide)
  have one := gives_holds lane ts o
  have g := Record.twoFrom_gives lane ts e (Record.constant p 1).2 E bits 0 _ _ o.1 (by omega)
    (Record.holds_after lane ts hE o) one (holds_value lane ts one (by rw [Nat.mod_one]; rfl))
  rw [Nat.zero_add] at g
  exact Record.gives_trans lane ts o g

/-- The line-up of the exponents of each lane keeps the invariant with no bound on the spread. -/
theorem lineUnknown_ext (p : Prog) (hg : Good lane ts p) (ae be bits : Nat) (ea eb : Int)
    (ha : Holds lane ts p ae ea) (hb : Holds lane ts p be eb) :
    Ext lane ts p (lineUnknown p ae be bits).prog := by
  have d := bin_gives lane ts p hg .difference ae be ea eb (ea - eb) ha hb rfl rfl rfl
  have o := constant_gives lane ts _ d.1 1 (by decide)
  have ab := above_gives lane ts _ o.1 be ae eb ea (holds_ext hb (ext_trans (gives_ext d) (gives_ext o)))
    (holds_ext ha (ext_trans (gives_ext d) (gives_ext o)))
  have al := bin_gives lane ts _ ab.1 .difference _ _ 1 _ _ (gives_after o (gives_ext ab)) (gives_holds lane ts ab)
    rfl rfl rfl
  have ad := absolute_gives lane ts _ al.1 _ (ea - eb)
    (gives_after d (ext_trans (gives_ext o) (ext_trans (gives_ext ab) (gives_ext al))))
  have t := twoTo_wraps _ ad.1 _ bits (ea - eb).natAbs (gives_holds lane ts ad)
  exact ext_trans (gives_ext d) (ext_trans (gives_ext o) (ext_trans (gives_ext ab) (ext_trans (gives_ext al)
    (ext_trans (gives_ext ad) (gives_ext t)))))

/-- Where the program has not failed and knows both exponents, the line-up takes the known power. A failed program
holds nothing. -/
theorem lineUp_known_spec (p : Prog) (hg : Good lane ts p) (ae be bits : Nat) (ea eb : Int)
    (ha : Holds lane ts p ae ea) (hb : Holds lane ts p be eb)
    (hk : p.failed = false → knownAt p ae = some ea ∧ knownAt p be = some eb) :
    LineSpec lane ts p ea eb (lineUp p ae be bits) := by
  cases f : p.failed
  · obtain ⟨k1, k2⟩ := hk f
    simp only [lineUp, k1, k2]
    exact lineKnown_spec p hg ea eb
  · have n1 : knownAt p ae = none := by simp [knownAt, f]
    simp only [lineUp, n1]
    have e := lineUnknown_ext p hg ae be bits ea eb ha hb
    refine ⟨e, fun g => absurd (e.2.2 g) (by simp [f]), fun g => absurd (e.2.2 g) (by simp [f]),
      fun h => by simp [lineUnknown] at h, fun h => by simp [lineUnknown] at h⟩

/-- The sum of two records whose exponents the program knows. Any width of the lane spread serves. -/
theorem sum_known_spec (p : Prog) (hg : Good lane ts p) (a b : Rec) (bits : Nat) (A ea B eb : Int)
    (ha : HoldsRec lane ts p a A ea) (hb : HoldsRec lane ts p b B eb)
    (hk : p.failed = false → knownAt p a.exponent = some ea ∧ knownAt p b.exponent = some eb) :
    Ext lane ts p (sum p a b bits).1 ∧ HoldsRec lane ts (sum p a b bits).1 (sum p a b bits).2 (sumAt A ea B eb)
      (min ea eb) :=
  sum_line p a b bits A ea B eb ha hb (lineUp_known_spec p hg a.exponent b.exponent bits ea eb ha.2 hb.2 hk)

theorem difference_known_spec (p : Prog) (hg : Good lane ts p) (a b : Rec) (bits : Nat) (A ea B eb : Int)
    (ha : HoldsRec lane ts p a A ea) (hb : HoldsRec lane ts p b B eb)
    (hk : p.failed = false → knownAt p a.exponent = some ea ∧ knownAt p b.exponent = some eb) :
    Ext lane ts p (difference p a b bits).1 ∧
      HoldsRec lane ts (difference p a b bits).1 (difference p a b bits).2 (sumAt A ea (-B) eb) (min ea eb) := by
  obtain ⟨ne, nh⟩ := negate_spec p hg b B eb hb
  have k := negate_kept p b.mantissa
  obtain ⟨se, sh⟩ := sum_known_spec _ ne.1 a _ bits A ea (-B) eb (holdsRec_ext ha ne) nh
    (fun f => ⟨known_after (fun g => (hk g).1) k f, known_after (fun g => (hk g).2) k f⟩)
  exact ⟨ext_trans ne se, sh⟩

/-! ## The quotient at an exponent -/

/-- The numerator of a quotient at the shift `s`: lifted by `2^s` where `s` is 0 or above. -/
def ratioTop (N s : Int) : Int := if 0 ≤ s then N * 2 ^ s.toNat else N

/-- The divisor of a quotient at the shift `s`: lifted by `2^(-s)` where `s` is below zero. -/
def ratioBottom (D s : Int) : Int := if 0 ≤ s then D else D * 2 ^ (-s).toNat

/-- The quotient of two known exponents at `E`, where `apart` is `e_n - e_d`. The shift is `apart - E`, and the side
that the shift lifts takes its known power. -/
def ratioKnown (p : Prog) (n d : Rec) (apart E : Int) (ceiling : Bool) : Prog × Nat :=
  let pw := spreadPower p apart E
  let tb : Prog × Nat × Nat :=
    if 0 ≤ apart - E then
      let t := step pw.1 .product n.mantissa pw.2 0
      (t.1, t.2, d.mantissa)
    else
      let b := step pw.1 .product d.mantissa pw.2 0
      (b.1, n.mantissa, b.2)
  readDivided tb.1 tb.2.1 tb.2.2 ceiling

/-- `edouble_record_ratio_at`: the program fails where it does not know both exponents. -/
def ratioAt (p : Prog) (n d : Rec) (E : Int) (ceiling : Bool) : Prog × Nat :=
  match knownAt p n.exponent, knownAt p d.exponent with
  | some en, some ed => ratioKnown p n d (en - ed) E ceiling
  | _, _ => ({p with failed := true}, 0)

/-- What a quotient at an exponent gives: the quotient toward zero, or the ceiling. -/
def RatioValue (N D s : Int) (ceiling : Bool) (v : Int) : Prop :=
  (ceiling = false → v = (ratioTop N s).tdiv (ratioBottom D s)) ∧
    (ceiling = true → CeilingOf (ratioTop N s) (ratioBottom D s) v)

theorem ratioBottom_ne (D s : Int) (h0 : D ≠ 0) : ratioBottom D s ≠ 0 := by
  unfold ratioBottom
  split
  · exact h0
  · exact Int.mul_ne_zero h0 (Int.ne_of_gt (Int.pow_pos (by decide)))

theorem ratio_exists (N D s : Int) (ceiling : Bool) (h0 : D ≠ 0) : ∃ v, RatioValue N D s ceiling v := by
  cases ceiling
  · exact ⟨_, fun _ => rfl, fun h => by simp at h⟩
  · exact ⟨_, fun h => by simp at h, fun _ => (floor_value _ _ (ratioBottom_ne D s h0)).2⟩

theorem ratioKnown_spec (p : Prog) (hg : Good lane ts p) (n d : Rec) (apart E : Int) (ceiling : Bool) (N D : Int)
    (hn : Holds lane ts p n.mantissa N) (hd : Holds lane ts p d.mantissa D) (h0 : D ≠ 0) :
    ∃ v, Ext lane ts p (ratioKnown p n d apart E ceiling).1 ∧
      Holds lane ts (ratioKnown p n d apart E ceiling).1 (ratioKnown p n d apart E ceiling).2 v ∧
      RatioValue N D (apart - E) ceiling v := by
  have pw := spreadPower_gives p hg apart E
  have pwv : Holds lane ts _ _ ((2 : Int) ^ (apart - E).natAbs) := gives_holds lane ts pw
  unfold ratioKnown
  dsimp only
  generalize apart - E = s at pwv ⊢
  by_cases c : 0 ≤ s
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
    have t := bin_gives lane ts _ pw.1 .product n.mantissa _ N _ (N * 2 ^ s.natAbs) (holds_ext hn (gives_ext pw))
      pwv rfl rfl rfl
    have n' : s.natAbs = s.toNat := by omega
    have tv : ratioTop N s = N * 2 ^ s.natAbs := by rw [ratioTop, ite_eq_left_of_eq_true _ _ (eq_true c), n']
    have bv : ratioBottom D s = D := by rw [ratioBottom, ite_eq_left_of_eq_true _ _ (eq_true c)]
    obtain ⟨v, de, dh, d1, d2⟩ := readDivided_spec _ t.1 _ _ ceiling _ D (gives_holds lane ts t)
      (holds_ext hd (ext_trans (gives_ext pw) (gives_ext t))) h0
    refine ⟨v, ext_trans (gives_ext pw) (ext_trans (gives_ext t) de), dh, fun f => ?_, fun f => ?_⟩
    · rw [tv, bv]
      exact d1 f
    · rw [tv, bv]
      exact d2 f
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
    have b := bin_gives lane ts _ pw.1 .product d.mantissa _ D _ (D * 2 ^ s.natAbs) (holds_ext hd (gives_ext pw))
      pwv rfl rfl rfl
    have n' : s.natAbs = (-s).toNat := by omega
    have tv : ratioTop N s = N := by rw [ratioTop, ite_eq_right_of_eq_false _ _ (eq_false c)]
    have bv : ratioBottom D s = D * 2 ^ s.natAbs := by
      rw [ratioBottom, ite_eq_right_of_eq_false _ _ (eq_false c), n']
    have b0 : D * 2 ^ s.natAbs ≠ 0 := by rw [← bv]; exact ratioBottom_ne D s h0
    obtain ⟨v, de, dh, d1, d2⟩ := readDivided_spec _ b.1 _ _ ceiling N _
      (holds_ext hn (ext_trans (gives_ext pw) (gives_ext b))) (gives_holds lane ts b) b0
    refine ⟨v, ext_trans (gives_ext pw) (ext_trans (gives_ext b) de), dh, fun f => ?_, fun f => ?_⟩
    · rw [tv, bv]
      exact d1 f
    · rw [tv, bv]
      exact d2 f

/-- Where the program knows both exponents, the quotient at `E`. Else the program fails, and holds nothing. -/
theorem ratioAt_spec (p : Prog) (hg : Good lane ts p) (n d : Rec) (E : Int) (ceiling : Bool) (N en D ed : Int)
    (hn : HoldsRec lane ts p n N en) (hd : HoldsRec lane ts p d D ed) (h0 : D ≠ 0) :
    ∃ v, Ext lane ts p (ratioAt p n d E ceiling).1 ∧
      Holds lane ts (ratioAt p n d E ceiling).1 (ratioAt p n d E ceiling).2 v ∧
      RatioValue N D (en - ed - E) ceiling v := by
  have failed_case : ∀ q : Prog, q = {p with failed := true} → ∃ v, Ext lane ts p q ∧ Holds lane ts q 0 v ∧
      RatioValue N D (en - ed - E) ceiling v := by
    intro q hq
    obtain ⟨v, hv⟩ := ratio_exists N D (en - ed - E) ceiling h0
    subst hq
    exact ⟨v, ⟨fun f => by simp at f, List.prefix_refl _, fun f => by simp at f⟩, fun f => by simp at f, hv⟩
  unfold ratioAt
  cases k1 : knownAt p n.exponent with
  | none => exact failed_case _ rfl
  | some kn =>
    cases k2 : knownAt p d.exponent with
    | none => exact failed_case _ rfl
    | some kd =>
      obtain ⟨f, r1, _⟩ := known_spec lane ts p hg n.exponent kn k1
      obtain ⟨_, r2, _⟩ := known_spec lane ts p hg d.exponent kd k2
      have e1 : kn = en := by
        have := (hn.2 f).2
        rw [r1] at this
        exact Option.some.inj this
      have e2 : kd = ed := by
        have := (hd.2 f).2
        rw [r2] at this
        exact Option.some.inj this
      subst e1 e2
      exact ratioKnown_spec p hg n d _ _ ceiling N D hn.1 hd.1 h0

/-! ## The quotient of two balls -/

/-- `edouble_record_ball_quotient`. The margin `|c_b| - r_b` of the divisor sets the flag `clear`. Where the flag is 0,
each divisor is 1. The center is the quotient toward zero at `E`. The radius is the ceiling at `Er` of
`(|c_b| r_a + |c_a| r_b) / (|c_b| (|c_b| - r_b))`. -/
def ballQuotient (p : Prog) (a b : Ball) (E : Int) (bits : Nat) (Er : Int) (rbits : Nat) : Prog × Ball × Nat :=
  let sa := size p a.center
  let sb := size sa.1 b.center
  let mg := difference sb.1 sb.2 b.radius 1
  let z := Record.constant mg.1 0
  let cl := Record.above z.1 mg.2.mantissa z.2
  let one := Record.constant cl.1 1
  let dv := Record.select one.1 cl.2 b.center.mantissa one.2
  let p1 := product dv.1 sb.2 a.radius
  let p2 := product p1.1 sa.2 b.radius
  let nu := sum p2.1 p1.2 p2.2 1
  let pr := product nu.1 sb.2 mg.2
  let de := Record.select pr.1 cl.2 pr.2.mantissa one.2
  let ce := ratioAt de.1 a.center ⟨dv.2, b.center.exponent⟩ E false
  let ra := ratioAt ce.1 nu.2 ⟨de.2, pr.2.exponent⟩ Er true
  let cs := close ra.1 ce.2 ra.2 one.2 E bits Er rbits
  let fi := step cs.1 .product cs.2.2 cl.2 0
  (fi.1, cs.2.1, fi.2)

/-- The margin `|c_b| - r_b` at the smaller exponent of the two. -/
def marginOf (Cb ecb Rb erb : Int) : Int := sumAt (Cb.natAbs : Int) ecb (-Rb) erb

/-- The flag of a divisor whose ball holds no 0. -/
def clearOf (Cb ecb Rb erb : Int) : Int := if 0 < marginOf Cb ecb Rb erb then 1 else 0

/-- The numerator of the radius, `|c_b| r_a + |c_a| r_b`, at the smaller exponent of the two. -/
def radiusTop (Ca eca Ra era Cb ecb Rb erb : Int) : Int :=
  sumAt ((Cb.natAbs : Int) * Ra) (ecb + era) ((Ca.natAbs : Int) * Rb) (eca + erb)

/-- Where the flag is 1 and the radius is 0 or above, the center and the margin are not 0. -/
theorem clear_ne (Cb ecb Rb erb : Int) (hRb : 0 ≤ Rb) (h : clearOf Cb ecb Rb erb = 1) :
    (Cb.natAbs : Int) ≠ 0 ∧ marginOf Cb ecb Rb erb ≠ 0 := by
  unfold clearOf at h
  split at h
  · rename_i hm
    refine ⟨fun c => ?_, by omega⟩
    unfold marginOf sumAt at hm
    have r0 : 0 ≤ Rb * 2 ^ (erb - min ecb erb).toNat := Int.mul_nonneg hRb (Int.le_of_lt (Int.pow_pos (by decide)))
    rw [c, Int.zero_mul, Int.neg_mul] at hm
    omega
  · simp at h

set_option maxRecDepth 8000 in
/-- Where the program knows the four exponents, the quotient of two balls. The program fails where it does not know
the exponents of the numerator and the denominator of the radius. -/
theorem ballQuotient_spec (p : Prog) (hg : Good lane ts p) (a b : Ball) (E : Int) (bits : Nat) (Er : Int)
    (rbits : Nat) (Ca eca Ra era Cb ecb Rb erb : Int) (ha : HoldsB lane ts p a Ca eca Ra era)
    (hb : HoldsB lane ts p b Cb ecb Rb erb) (hRb : 0 ≤ Rb)
    (hk : p.failed = false → knownAt p a.center.exponent = some eca ∧ knownAt p a.radius.exponent = some era ∧
      knownAt p b.center.exponent = some ecb ∧ knownAt p b.radius.exponent = some erb)
    (s2 : Record.small (ecb + era) = true) (s3 : Record.small (eca + erb) = true)
    (hE : -2 ^ 63 ≤ E ∧ E < 2 ^ 63) (hEr : -2 ^ 63 ≤ Er ∧ Er < 2 ^ 63) :
    ∃ cv rv, Ext lane ts p (ballQuotient p a b E bits Er rbits).1 ∧
      HoldsB lane ts (ballQuotient p a b E bits Er rbits).1 (ballQuotient p a b E bits Er rbits).2.1
        (cv.bmod (2 ^ bits)) E (Record.andInt (rv + unitAt E Er) (2 ^ rbits - 1)) Er ∧
      Holds lane ts (ballQuotient p a b E bits Er rbits).1 (ballQuotient p a b E bits Er rbits).2.2
        (fitsOf cv (rv + unitAt E Er) bits rbits * clearOf Cb ecb Rb erb) ∧
      RatioValue Ca (if clearOf Cb ecb Rb erb = 1 then Cb else 1) (eca - ecb - E) false cv ∧
      RatioValue (radiusTop Ca eca Ra era Cb ecb Rb erb)
        (if clearOf Cb ecb Rb erb = 1 then (Cb.natAbs : Int) * marginOf Cb ecb Rb erb else 1)
        (min (ecb + era) (eca + erb) - (ecb + min ecb erb) - Er) true rv := by
  obtain ⟨sae, sah⟩ := size_spec p hg a.center Ca eca ha.1
  obtain ⟨sbe, sbh⟩ := size_spec _ sae.1 b.center Cb ecb (holdsRec_ext hb.1 sae)
  have k2 := kept_trans (size_kept p a.center) (size_kept _ b.center)
  have e2 := ext_trans sae sbe
  obtain ⟨mge, mgh⟩ := difference_known_spec _ sbe.1 _ b.radius 1 _ ecb Rb erb sbh (holdsRec_ext hb.2 e2)
    (fun f => ⟨known_after (fun g => (hk g).2.2.1) k2 f, known_after (fun g => (hk g).2.2.2) k2 f⟩)
  have z := constant_gives lane ts _ mge.1 0 (by decide)
  have cl := above_gives lane ts _ z.1 _ _ _ 0 (holds_ext mgh.1 (gives_ext z)) (gives_holds lane ts z)
  have one := constant_gives lane ts _ cl.1 1 (by decide)
  have e4 := ext_trans (gives_ext z) (ext_trans (gives_ext cl) (gives_ext one))
  have e3 := ext_trans e2 mge
  have K : Holds lane ts _ (Record.above _ _ _).2 (clearOf Cb ecb Rb erb) := gives_after cl (gives_ext one)
  have K01 : clearOf Cb ecb Rb erb = 0 ∨ clearOf Cb ecb Rb erb = 1 := by
    unfold clearOf
    split <;> simp
  have dv := select_gives lane ts _ one.1 _ b.center.mantissa _ _ Cb 1 K K01 (holds_ext hb.1.1 (ext_trans e3 e4))
    (gives_holds lane ts one)
  have e5 := ext_trans e4 (gives_ext dv)
  have m5 := ext_trans mge e5
  obtain ⟨p1e, p1h⟩ := product_spec _ dv.1 _ a.radius _ ecb Ra era (holdsRec_ext sbh m5)
    (holdsRec_ext ha.2 (ext_trans e2 m5))
  have p1k := product_known _ dv.1 _ a.radius _ ecb Ra era (holdsRec_ext sbh m5) (holdsRec_ext ha.2 (ext_trans e2 m5))
    (known_after (fun g => (hk g).2.2.1) (kept_trans k2 (kept_trans (difference_kept _ _ _ _)
      (kept_trans (constant_kept _ _) (kept_trans (above_kept _ _ _) (kept_trans (constant_kept _ _)
      (select_kept _ _ _ _)))))))
    (known_after (fun g => (hk g).2.1) (kept_trans k2 (kept_trans (difference_kept _ _ _ _)
      (kept_trans (constant_kept _ _) (kept_trans (above_kept _ _ _) (kept_trans (constant_kept _ _)
      (select_kept _ _ _ _))))))) s2
  have m6 := ext_trans sbe m5
  obtain ⟨p2e, p2h⟩ := product_spec _ p1e.1 _ b.radius _ eca Rb erb (holdsRec_ext sah (ext_trans m6 p1e))
    (holdsRec_ext hb.2 (ext_trans sae (ext_trans m6 p1e)))
  have p2k := product_known _ p1e.1 _ b.radius _ eca Rb erb (holdsRec_ext sah (ext_trans m6 p1e))
    (holdsRec_ext hb.2 (ext_trans sae (ext_trans m6 p1e))) (known_after (fun g => (hk g).1)
    (kept_trans (kept_trans k2 (kept_trans (difference_kept _ _ _ _) (kept_trans (constant_kept _ _)
      (kept_trans (above_kept _ _ _) (kept_trans (constant_kept _ _) (select_kept _ _ _ _)))))) (product_kept _ _ _)))
    (known_after (fun g => (hk g).2.2.2) (kept_trans (kept_trans k2 (kept_trans (difference_kept _ _ _ _)
      (kept_trans (constant_kept _ _) (kept_trans (above_kept _ _ _) (kept_trans (constant_kept _ _)
      (select_kept _ _ _ _)))))) (product_kept _ _ _))) s3
  obtain ⟨nue, nuh⟩ := sum_known_spec _ p2e.1 _ _ 1 _ (ecb + era) _ (eca + erb) (holdsRec_ext p1h p2e) p2h
    (fun f => ⟨known_after p1k (product_kept _ _ _) f, p2k f⟩)
  have m7 := ext_trans p1e (ext_trans p2e nue)
  obtain ⟨pre, prh⟩ := product_spec _ nue.1 _ _ _ ecb _ (min ecb erb) (holdsRec_ext sbh (ext_trans m5 m7))
    (holdsRec_ext mgh (ext_trans e4 (ext_trans (gives_ext dv) m7)))
  have m8 := ext_trans m7 pre
  have de := select_gives lane ts _ pre.1 _ _ _ _ ((Cb.natAbs : Int) * marginOf Cb ecb Rb erb) 1
    (holds_ext K (ext_trans (gives_ext dv) m8)) K01 prh.1 (gives_after one (ext_trans (gives_ext dv) m8))
  have m9 := ext_trans m8 (gives_ext de)
  have dv0 : (if clearOf Cb ecb Rb erb = 1 then Cb else 1) ≠ 0 := by
    split
    · rename_i h
      intro c
      apply (clear_ne Cb ecb Rb erb hRb h).1
      rw [c]
      rfl
    · decide
  have de0 : (if clearOf Cb ecb Rb erb = 1 then (Cb.natAbs : Int) * marginOf Cb ecb Rb erb else 1) ≠ 0 := by
    split
    · rename_i h
      exact Int.mul_ne_zero (clear_ne Cb ecb Rb erb hRb h).1 (clear_ne Cb ecb Rb erb hRb h).2
    · decide
  obtain ⟨cv, cee, ceh, cev⟩ := ratioAt_spec _ de.1 a.center ⟨_, b.center.exponent⟩ E false Ca eca _ ecb
    (holdsRec_ext ha.1 (ext_trans e3 (ext_trans e4 (ext_trans (gives_ext dv) m9))))
    ⟨gives_after dv m9, holds_ext hb.1.2 (ext_trans e3 (ext_trans e4 (ext_trans (gives_ext dv) m9)))⟩ dv0
  obtain ⟨rv, rae, rah, rav⟩ := ratioAt_spec _ cee.1 _ ⟨_, _⟩ Er true _ _ _ (ecb + min ecb erb)
    (holdsRec_ext nuh (ext_trans pre (ext_trans (gives_ext de) cee)))
    ⟨holds_ext (gives_holds lane ts de) cee, holds_ext prh.2 (ext_trans (gives_ext de) cee)⟩ de0
  have m10 := ext_trans cee rae
  obtain ⟨xe, xh, xf⟩ := close_spec _ rae.1 _ _ _ E bits Er rbits cv rv 1 (holds_ext ceh rae) rah
    (holds_ext (gives_holds lane ts one) (ext_trans (gives_ext dv) (ext_trans m8 (ext_trans (gives_ext de) m10))))
    hE hEr
  rw [Int.one_mul] at xh xf
  have fi := bin_gives lane ts _ xe.1 .product _ _ _ _ _ xf
    (holds_ext K (ext_trans (gives_ext dv) (ext_trans m8 (ext_trans (gives_ext de) (ext_trans m10 xe))))) rfl rfl
    rfl
  exact ⟨cv, rv, ext_trans e3 (ext_trans e4 (ext_trans (gives_ext dv) (ext_trans m8 (ext_trans (gives_ext de)
    (ext_trans m10 (ext_trans xe (gives_ext fi))))))), holdsB_ext xh (gives_ext fi), gives_holds lane ts fi, cev,
    rav⟩

/-! ## The values of the exact double -/

/-- The value `m 2^e`. -/
def val (m e : Int) : Rat := (m : Rat) * (2 : Rat) ^ e

theorem two_ne : (2 : Rat) ≠ 0 := by decide

/-- A value at an exponent at or above `s`, as an integer at `s`. -/
theorem val_at (a e s : Int) (h : s ≤ e) : val a e = ((a * 2 ^ (e - s).toNat : Int) : Rat) * 2 ^ s := by
  unfold val
  rw [Rat.intCast_mul, Rat.intCast_pow, Rat.mul_assoc, show ((2 : Int) : Rat) = 2 from rfl, ← Rat.zpow_natCast,
    ← Rat.zpow_add two_ne]
  congr 2
  omega

theorem scale_pos (s : Int) : (0 : Rat) < 2 ^ s := Rat.zpow_pos (by decide)

/-- At one scale, the values compare as their integers. -/
theorem scale_le (X Y s : Int) : (X : Rat) * 2 ^ s ≤ (Y : Rat) * 2 ^ s ↔ X ≤ Y := by
  rw [← Rat.not_lt, Rat.mul_lt_mul_right (scale_pos s), Rat.not_lt, Rat.intCast_le_intCast]

theorem scale_lt (X Y s : Int) : (X : Rat) * 2 ^ s < (Y : Rat) * 2 ^ s ↔ X < Y := by
  rw [Rat.mul_lt_mul_right (scale_pos s), Rat.intCast_lt_intCast]

/-- The sum at the smaller exponent is the sum of the values. -/
theorem val_sumAt (A ea B eb : Int) : val (sumAt A ea B eb) (min ea eb) = val A ea + val B eb := by
  rw [val_at A ea (min ea eb) (by omega), val_at B eb (min ea eb) (by omega)]
  unfold val sumAt
  rw [Rat.intCast_add, Rat.add_mul]

/-- The product of the mantissas at the sum of the exponents is the product of the values. -/
theorem val_product (A ea B eb : Int) : val (A * B) (ea + eb) = val A ea * val B eb := by
  unfold val
  rw [Rat.intCast_mul, Rat.zpow_add two_ne]
  grind

theorem val_neg (A e : Int) : val (-A) e = -val A e := by
  unfold val
  rw [Rat.intCast_neg]
  grind

theorem val_add (A B e : Int) : val (A + B) e = val A e + val B e := by
  unfold val
  rw [Rat.intCast_add, Rat.add_mul]

theorem val_zero (e : Int) : val 0 e = 0 := by
  unfold val
  simp

/-- A magnitude at an exponent is 0 or above. -/
theorem val_natAbs (A e : Int) : 0 ≤ val (A.natAbs : Int) e :=
  Rat.mul_nonneg (by rw [Rat.intCast_nonneg]; omega) (Rat.le_of_lt (scale_pos e))

/-- A value is its magnitude or less its magnitude. -/
theorem val_sign (A e : Int) : val A e = val (A.natAbs : Int) e ∨ val A e = -val (A.natAbs : Int) e := by
  rcases Int.natAbs_eq A with h | h
  · exact Or.inl (congrArg (val · e) h)
  · exact Or.inr (by rw [← val_neg, ← h])

theorem val_nonneg (A e : Int) (h : 0 ≤ A) : 0 ≤ val A e :=
  Rat.mul_nonneg (by rw [Rat.intCast_nonneg]; exact h) (Rat.le_of_lt (scale_pos e))

/-- Every value within the radius of the center. -/
def InBall (x c r : Rat) : Prop := c - r ≤ x ∧ x ≤ c + r

/-- The sum of two balls holds each sum of their values. -/
theorem ballSum_contains (x y : Rat) (Ca eca Ra era Cb ecb Rb erb : Int) (hx : InBall x (val Ca eca) (val Ra era))
    (hy : InBall y (val Cb ecb) (val Rb erb)) :
    InBall (x + y) (val (sumAt Ca eca Cb ecb) (min eca ecb)) (val (sumAt Ra era Rb erb) (min era erb)) := by
  rw [val_sumAt, val_sumAt]
  unfold InBall at *
  constructor <;> grind

/-- A product with a value of size at most `T`, by a value of size `S`. -/
theorem mul_bound (s t S T : Rat) (hS : s = S ∨ s = -S) (S0 : 0 ≤ S) (ht : -T ≤ t ∧ t ≤ T) :
    -(S * T) ≤ s * t ∧ s * t ≤ S * T := by
  have a := Rat.mul_le_mul_of_nonneg_left ht.2 S0
  have b := Rat.mul_le_mul_of_nonneg_left ht.1 S0
  rw [Rat.mul_neg] at b
  rcases hS with h | h
  · subst h
    exact ⟨b, a⟩
  · subst h
    rw [Rat.neg_mul]
    constructor <;> grind

/-- A product of two values of size at most `U` and `V`. -/
theorem mul_bound2 (u v U V : Rat) (hu : -U ≤ u ∧ u ≤ U) (hv : -V ≤ v ∧ v ≤ V) (V0 : 0 ≤ V) :
    -(U * V) ≤ u * v ∧ u * v ≤ U * V := by
  by_cases c : 0 ≤ u
  · have m := mul_bound u v u V (Or.inl rfl) c hv
    have k := Rat.mul_le_mul_of_nonneg_right hu.2 V0
    constructor <;> grind
  · have c' : 0 ≤ -u := by grind
    have m := mul_bound u v (-u) V (Or.inr (by grind)) c' hv
    have k := Rat.mul_le_mul_of_nonneg_right (show -u ≤ U by grind) V0
    constructor <;> grind

/-- `x y - c_a c_b = c_a (y - c_b) + c_b (x - c_a) + (x - c_a)(y - c_b)`, each part within its bound. -/
theorem product_ball (x y a b A B ra rb : Rat) (hA : a = A ∨ a = -A) (hB : b = B ∨ b = -B) (A0 : 0 ≤ A) (B0 : 0 ≤ B)
    (rb0 : 0 ≤ rb) (hx : InBall x a ra) (hy : InBall y b rb) : InBall (x * y) (a * b) (A * rb + B * ra + ra * rb) := by
  unfold InBall at *
  have f := mul_bound a (y - b) A rb hA A0 ⟨by grind, by grind⟩
  have g := mul_bound b (x - a) B ra hB B0 ⟨by grind, by grind⟩
  have h := mul_bound2 (x - a) (y - b) ra rb ⟨by grind, by grind⟩ ⟨by grind, by grind⟩ rb0
  constructor <;> grind

/-- The product of two balls holds each product of their values. -/
theorem ballProduct_contains (x y : Rat) (Ca eca Ra era Cb ecb Rb erb : Int) (hrb : 0 ≤ Rb)
    (hx : InBall x (val Ca eca) (val Ra era)) (hy : InBall y (val Cb ecb) (val Rb erb)) :
    InBall (x * y) (val (Ca * Cb) (eca + ecb)) (val (productRadius Ca eca Ra era Cb ecb Rb erb)
      (min (min (eca + erb) (ecb + era)) (era + erb))) := by
  unfold productRadius
  rw [val_sumAt, val_sumAt, val_product, val_product, val_product, val_product]
  exact product_ball x y _ _ _ _ _ _ (val_sign Ca eca) (val_sign Cb ecb) (val_natAbs Ca eca) (val_natAbs Cb ecb)
    (val_nonneg Rb erb hrb) hx hy

/-! ## The value of the read of a ball -/

/-- Over `d` above 0, the remainder toward zero lies strictly within `d` in size. -/
theorem tmod_lt (n d : Int) (hd : 0 < d) : -d < n.tmod d ∧ n.tmod d < d := by
  have t := tmod_mul_bound n d (Int.ne_of_gt hd)
  constructor
  · have : -d * d < n.tmod d * d := by rw [Int.neg_mul]; exact t.1
    exact (Int.mul_lt_mul_right hd).mp this
  · exact (Int.mul_lt_mul_right hd).mp t.2

theorem scale_le' {X Y s : Int} (h : X ≤ Y) : (X : Rat) * 2 ^ s ≤ (Y : Rat) * 2 ^ s := (scale_le X Y s).mpr h

/-- The center that a read gives lies within the cut, one unit of `E`, of the center that it reads. -/
theorem read_center (C ec E cv cut : Int) (h : ReadValue C ec E false cv cut) :
    val cv E - val cut E ≤ val C ec ∧ val C ec ≤ val cv E + val cut E := by
  by_cases c : E ≤ ec
  · obtain ⟨hv, hc⟩ := h.1 c
    rw [hc, val_zero, hv, val_at C ec E c]
    unfold val
    constructor <;> grind
  · have lt : ec < E := by omega
    obtain ⟨hc, hq, _⟩ := h.2 lt
    have hq' := hq rfl
    have K0 : (0 : Int) < 2 ^ (E - ec).toNat := Int.pow_pos (by decide)
    have tm := tmod_lt C _ K0
    have e := Int.tdiv_mul_add_tmod C (2 ^ (E - ec).toNat)
    rw [hc, hq', val_at _ E ec (by omega), val_at 1 E ec (by omega)]
    have v : val C ec = (C : Rat) * 2 ^ ec := rfl
    rw [v]
    generalize C.tdiv (2 ^ (E - ec).toNat) = q at e
    generalize C.tmod (2 ^ (E - ec).toNat) = r at e tm
    generalize (2 : Int) ^ (E - ec).toNat = K at e tm K0
    have l := scale_le' (s := ec) (show q * K - 1 * K ≤ C by omega)
    have u := scale_le' (s := ec) (show C ≤ q * K + 1 * K by omega)
    rw [Rat.intCast_sub, Rat.intCast_mul, Rat.intCast_mul] at l
    rw [Rat.intCast_add, Rat.intCast_mul, Rat.intCast_mul] at u
    rw [Rat.intCast_mul, Rat.intCast_mul]
    constructor <;> grind

/-- The radius that a read gives holds the radius that it reads. -/
theorem read_radius (R er Er rv rcut : Int) (h : ReadValue R er Er true rv rcut) : val R er ≤ val rv Er := by
  by_cases c : Er ≤ er
  · obtain ⟨hv, _⟩ := h.1 c
    rw [hv, val_at R er Er c]
    exact Rat.le_refl
  · have lt : er < Er := by omega
    obtain ⟨_, _, hc⟩ := h.2 lt
    have K0 : (0 : Int) < 2 ^ (Er - er).toNat := Int.pow_pos (by decide)
    have b := ceiling_pos R _ rv K0 (hc rfl)
    rw [val_at rv Er er (by omega)]
    exact scale_le' b

/-- The unit of `E` at `Er` holds `2^E`. -/
theorem unit_holds (E Er : Int) : val 1 E ≤ val (unitAt E Er) Er := by
  unfold unitAt
  by_cases c : Er ≤ E
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c), val_at 1 E Er c, Int.one_mul]
    exact Rat.le_refl
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c), val_at 1 Er E (by omega)]
    have : (1 : Int) ≤ 1 * 2 ^ (Er - E).toNat := by
      have : (0 : Int) < 2 ^ (Er - E).toNat := Int.pow_pos (by decide)
      omega
    exact (scale_le _ _ E).mpr this

/-- Where `fits` is 1, the ball that the read gives holds each value of the ball that it reads. -/
theorem ballAt_contains (x : Rat) (C ec R er E Er cv cut rv rcut : Int)
    (rc : ReadValue C ec E false cv cut) (rr : ReadValue R er Er true rv rcut) (hcut : cut = 0 ∨ cut = 1)
    (hx : InBall x (val C ec) (val R er)) :
    InBall x (val cv E) (val (rv + cut * unitAt E Er) Er) := by
  have a := read_center C ec E cv cut rc
  have b := read_radius R er Er rv rcut rr
  have u := unit_holds E Er
  rw [val_add]
  have cu : val cut E ≤ val (cut * unitAt E Er) Er := by
    rcases hcut with h | h
    · rw [h, Int.zero_mul, val_zero, val_zero]
      exact Rat.le_refl
    · rw [h, Int.one_mul]
      exact u
  unfold InBall at *
  constructor <;> grind

/-- Where `fits` is 1, the registers hold the center and the radius that the read gives, with no wrap. -/
theorem fits_keeps (cv W : Int) (bits rbits : Nat) (hb : 1 ≤ bits) (h : fitsOf cv W bits rbits = 1) (hW : 0 ≤ W) :
    cv.bmod (2 ^ bits) = cv ∧ Record.andInt W (2 ^ rbits - 1) = W := by
  unfold fitsOf at h
  by_cases c : (cv.natAbs : Int) < 2 ^ (bits - 1) ∧ W < 2 ^ rbits
  · have na := Record.natAbs_cast cv
    refine ⟨Record.wrap_keeps cv bits hb ⟨by split at na <;> omega, by split at na <;> omega⟩, ?_⟩
    obtain ⟨n, rfl⟩ : ∃ n : Nat, W = n := ⟨W.toNat, by omega⟩
    have hn : n < 2 ^ rbits := by exact_mod_cast c.2
    rw [Record.pow_sub_one_cast, Record.andInt_nat, Nat.and_two_pow_sub_one_of_lt_two_pow hn]
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c)] at h
    simp at h

/-! ## The value of the quotient of two balls -/

theorem le_of_mul_le {a b c : Rat} (hc : 0 < c) (h : a * c ≤ b * c) : a ≤ b :=
  Rat.not_lt.mp fun l => Rat.not_lt.mpr h ((Rat.mul_lt_mul_right hc).mpr l)

theorem div_neg_neg (x y : Rat) (hy : y ≠ 0) : (-x) / (-y) = x / y := by
  have hy' : -y ≠ 0 := fun h => hy (by grind)
  have c := Rat.div_mul_cancel (a := x) hy
  have e : -x = x / y * -y := by grind
  rw [e, Rat.mul_div_cancel hy']

/-- A quotient at the shift `e_1 - e_2 - E` keeps the value of `M 2^e_1 / D 2^e_2` at `E`. -/
theorem ratio_identity (M D e1 e2 E : Int) :
    val M e1 * (ratioBottom D (e1 - e2 - E) : Rat) = (ratioTop M (e1 - e2 - E) : Rat) * val D (e2 + E) := by
  unfold ratioTop ratioBottom val
  by_cases c : 0 ≤ e1 - e2 - E
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c), ite_eq_left_of_eq_true _ _ (eq_true c), Rat.intCast_mul,
      Rat.intCast_pow, show ((2 : Int) : Rat) = 2 from rfl, ← Rat.zpow_natCast, Int.toNat_of_nonneg c]
    have h : (2 : Rat) ^ e1 = 2 ^ (e1 - e2 - E) * 2 ^ (e2 + E) := by
      rw [← Rat.zpow_add two_ne]
      congr 1
      omega
    rw [h]
    grind
  · have c' : 0 ≤ -(e1 - e2 - E) := by omega
    rw [ite_eq_right_of_eq_false _ _ (eq_false c), ite_eq_right_of_eq_false _ _ (eq_false c), Rat.intCast_mul,
      Rat.intCast_pow, show ((2 : Int) : Rat) = 2 from rfl, ← Rat.zpow_natCast, Int.toNat_of_nonneg c']
    have h : (2 : Rat) ^ (e2 + E) = 2 ^ e1 * 2 ^ (-(e1 - e2 - E)) := by
      rw [← Rat.zpow_add two_ne]
      congr 1
      omega
    rw [h]
    grind

theorem val_shift (D e E : Int) : val D (e + E) = val D e * 2 ^ E := by
  unfold val
  rw [Rat.zpow_add two_ne]
  grind

theorem val_ne (D e : Int) (h : D ≠ 0) : val D e ≠ 0 := by
  unfold val
  intro c
  rcases Rat.mul_eq_zero.mp c with c | c
  · exact h (Rat.intCast_eq_zero_iff.mp c)
  · have := scale_pos e
    grind

theorem val_pos (D e : Int) (h : 0 < D) : 0 < val D e :=
  Rat.mul_pos (Rat.intCast_pos.mpr h) (scale_pos e)

/-- The center that the quotient toward zero gives lies within one unit of `E` of the quotient of the centers. -/
theorem center_near (Ca eca Cb ecb E cv : Int) (hb : Cb ≠ 0)
    (h : cv = (ratioTop Ca (eca - ecb - E)).tdiv (ratioBottom Cb (eca - ecb - E))) :
    val cv E - val 1 E < val Ca eca / val Cb ecb ∧ val Ca eca / val Cb ecb < val cv E + val 1 E := by
  have B0 := ratioBottom_ne Cb (eca - ecb - E) hb
  have id := ratio_identity Ca Cb eca ecb E
  have vb0 := val_ne Cb ecb hb
  have w1 : val Ca eca / val Cb ecb * val Cb ecb = val Ca eca := Rat.div_mul_cancel vb0
  have e := Int.tdiv_mul_add_tmod (ratioTop Ca (eca - ecb - E)) (ratioBottom Cb (eca - ecb - E))
  have tb := tmod_mul_bound (ratioTop Ca (eca - ecb - E)) _ B0
  rw [← h] at e
  rw [val_shift] at id
  generalize ratioTop Ca (eca - ecb - E) = T at id e tb
  generalize ratioBottom Cb (eca - ecb - E) = B at id e tb B0
  generalize T.tmod B = r at e tb
  generalize val Ca eca / val Cb ecb = w at w1 ⊢
  have h2 : w * B = T * 2 ^ E := by
    calc (w : Rat) * B = w * B * val Cb ecb / val Cb ecb := (Rat.mul_div_cancel vb0).symm
      _ = T * 2 ^ E * val Cb ecb / val Cb ecb := by
        congr 1
        grind
      _ = T * 2 ^ E := Rat.mul_div_cancel vb0
  have eR : (T : Rat) = cv * B + r := by
    rw [← e, Rat.intCast_add, Rat.intCast_mul]
  have t1 := Rat.intCast_lt_intCast.mpr tb.1
  have t2 := Rat.intCast_lt_intCast.mpr tb.2
  rw [Rat.intCast_neg, Rat.intCast_mul, Rat.intCast_mul] at t1
  rw [Rat.intCast_mul, Rat.intCast_mul] at t2
  have bb : (0 : Rat) < B * B := by grind
  have key : (w - cv * 2 ^ E) * (B * B) = r * B * 2 ^ E := by grind
  have u1 := Rat.mul_lt_mul_of_pos_right t2 (scale_pos E)
  have u2 := Rat.mul_lt_mul_of_pos_right t1 (scale_pos E)
  have up : w - cv * 2 ^ E < 2 ^ E := (Rat.mul_lt_mul_right bb).mp (by grind)
  have lo : -2 ^ E < w - cv * 2 ^ E := (Rat.mul_lt_mul_right bb).mp (by grind)
  unfold val
  rw [Rat.intCast_one]
  constructor <;> grind

/-- The radius that the ceiling gives holds the quotient of the numerator by the denominator. -/
theorem radius_holds (N en D ed Er rv : Int) (hD : 0 < D)
    (h : CeilingOf (ratioTop N (en - ed - Er)) (ratioBottom D (en - ed - Er)) rv) :
    val N en ≤ val rv Er * val D ed := by
  have id := ratio_identity N D en ed Er
  have B0 : 0 < ratioBottom D (en - ed - Er) := by
    unfold ratioBottom
    split
    · exact hD
    · exact Int.mul_pos hD (Int.pow_pos (by decide))
  have c : ratioTop N (en - ed - Er) ≤ rv * ratioBottom D (en - ed - Er) := (Int.mul_le_mul_right B0).mp h.2
  rw [val_shift] at id
  generalize ratioTop N (en - ed - Er) = T at id c
  generalize ratioBottom D (en - ed - Er) = B at id c B0
  have cR := Rat.intCast_le_intCast.mpr c
  rw [Rat.intCast_mul] at cR
  have BR : (0 : Rat) < B := Rat.intCast_pos.mpr B0
  have vD := val_pos D ed hD
  have m := Rat.mul_le_mul_of_nonneg_right cR (Rat.le_of_lt (Rat.mul_pos vD (scale_pos Er)))
  refine le_of_mul_le BR ?_
  unfold val at id m ⊢
  grind

/-- Over a divisor above zero whose ball holds no 0, each quotient lies within `(B r_a + A r_b) / (B (B - r_b))` of
the quotient of the centers. -/
theorem quotient_pos (x y a B ra rb A : Rat) (hA : a = A ∨ a = -A) (A0 : 0 ≤ A) (rb0 : 0 ≤ rb) (m : rb < B)
    (hx : InBall x a ra) (hy : InBall y B rb) :
    -(B * ra + A * rb) ≤ (x / y - a / B) * (B * (B - rb)) ∧ (x / y - a / B) * (B * (B - rb)) ≤ B * ra + A * rb := by
  unfold InBall at hx hy
  have B0 : 0 < B := by grind
  have y0 : 0 < y := by grind
  have e1 : x / y * y = x := Rat.div_mul_cancel (by grind)
  have e2 : a / B * B = a := Rat.div_mul_cancel (by grind)
  have key : (x / y - a / B) * (y * B) = (x - a) * B - a * (y - B) := by grind
  have f := mul_bound a (y - B) A rb hA A0 ⟨by grind, by grind⟩
  have g1 := Rat.mul_le_mul_of_nonneg_right hx.2 (Rat.le_of_lt B0)
  have g2 := Rat.mul_le_mul_of_nonneg_right hx.1 (Rat.le_of_lt B0)
  have yb := Rat.mul_le_mul_of_nonneg_right hy.1 (Rat.le_of_lt B0)
  have mb : (0 : Rat) ≤ B * (B - rb) := Rat.mul_nonneg (Rat.le_of_lt B0) (by grind)
  generalize x / y - a / B = d at key ⊢
  by_cases c : 0 ≤ d
  · have u := Rat.mul_le_mul_of_nonneg_left yb c
    have v := Rat.mul_nonneg c mb
    constructor <;> grind
  · have c' : 0 ≤ -d := by grind
    have u := Rat.mul_le_mul_of_nonneg_left yb c'
    have v := Rat.mul_nonneg c' mb
    constructor <;> grind

/-- Over a divisor of either sign whose ball holds no 0, the same bound. -/
theorem quotient_ball (x y a b ra rb A B : Rat) (hA : a = A ∨ a = -A) (hB : b = B ∨ b = -B) (A0 : 0 ≤ A)
    (rb0 : 0 ≤ rb) (m : rb < B) (hx : InBall x a ra) (hy : InBall y b rb) :
    -(B * ra + A * rb) ≤ (x / y - a / b) * (B * (B - rb)) ∧ (x / y - a / b) * (B * (B - rb)) ≤ B * ra + A * rb := by
  rcases hB with h | h
  · subst h
    exact quotient_pos x y a b ra rb A hA A0 rb0 m hx hy
  · subst h
    unfold InBall at hx hy
    have y0 : y ≠ 0 := by grind
    have B0 : B ≠ 0 := by grind
    have e1 := div_neg_neg x y y0
    have e2 : a / -B = (-a) / B := by
      rw [← div_neg_neg (-a) B B0, Rat.neg_neg]
    rw [← e1, e2]
    exact quotient_pos (-x) (-y) (-a) B ra rb A (by grind) A0 rb0 m ⟨by grind, by grind⟩ ⟨by grind, by grind⟩

/-- Where the flag `clear` is 1, the ball that the quotient gives holds each quotient of the values of the two balls.
-/
theorem ballQuotient_contains (x y : Rat) (Ca eca Ra era Cb ecb Rb erb E Er cv rv : Int) (hRb : 0 ≤ Rb)
    (hc : clearOf Cb ecb Rb erb = 1)
    (rc : RatioValue Ca (if clearOf Cb ecb Rb erb = 1 then Cb else 1) (eca - ecb - E) false cv)
    (rr : RatioValue (radiusTop Ca eca Ra era Cb ecb Rb erb)
      (if clearOf Cb ecb Rb erb = 1 then (Cb.natAbs : Int) * marginOf Cb ecb Rb erb else 1)
      (min (ecb + era) (eca + erb) - (ecb + min ecb erb) - Er) true rv)
    (hx : InBall x (val Ca eca) (val Ra era)) (hy : InBall y (val Cb ecb) (val Rb erb)) :
    InBall (x / y) (val cv E) (val (rv + unitAt E Er) Er) := by
  rw [ite_eq_left_of_eq_true _ _ (eq_true hc)] at rc rr
  have mp : 0 < marginOf Cb ecb Rb erb := by
    unfold clearOf at hc
    split at hc
    · assumption
    · simp at hc
  obtain ⟨cb0, _⟩ := clear_ne Cb ecb Rb erb hRb hc
  have cb0' : Cb ≠ 0 := fun c => cb0 (by rw [c]; rfl)
  have cn : 0 < (Cb.natAbs : Int) := by omega
  have ctr := center_near Ca eca Cb ecb E cv cb0' (rc.1 rfl)
  have rad := radius_holds _ _ _ _ Er rv (Int.mul_pos cn mp) (rr.2 rfl)
  have vm : val (marginOf Cb ecb Rb erb) (min ecb erb) = val (Cb.natAbs : Int) ecb - val Rb erb := by
    unfold marginOf
    rw [val_sumAt, val_neg]
    grind
  have vt : val (radiusTop Ca eca Ra era Cb ecb Rb erb) (min (ecb + era) (eca + erb)) =
      val (Cb.natAbs : Int) ecb * val Ra era + val (Ca.natAbs : Int) eca * val Rb erb := by
    unfold radiusTop
    rw [val_sumAt, val_product, val_product]
  rw [vt, val_product, vm] at rad
  have mv : 0 < val (marginOf Cb ecb Rb erb) (min ecb erb) := val_pos _ _ mp
  rw [vm] at mv
  have rb0 := val_nonneg Rb erb hRb
  have q := quotient_ball x y _ _ _ _ _ _ (val_sign Ca eca) (val_sign Cb ecb) (val_natAbs Ca eca) rb0 (by grind) hx hy
  generalize val (Cb.natAbs : Int) ecb = B at q rad mv
  have D0 : 0 < B * (B - val Rb erb) := Rat.mul_pos (by grind) mv
  generalize hd : x / y - val Ca eca / val Cb ecb = d at q
  have d1 : d ≤ val rv Er := le_of_mul_le D0 (by grind)
  have d2 : -val rv Er ≤ d := le_of_mul_le D0 (by grind)
  have u := unit_holds E Er
  unfold InBall
  rw [val_add]
  constructor <;> grind

end ExactTypes.Edouble
