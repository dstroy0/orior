import ExactTypes.Multiply
import ExactTypes.Hash

/-!
# exact_types, the least-squares line

`orior_exact_line_sums_add` adds points to the sums N, A, B, T and C. `orior_exact_line_fit` gives the slope, the
intercept and the denominator `D` of the least-squares line from them. Each call works on a copy, which the output
takes only where each step gives `ORIOR_EXACT_OK`. The multiply is any multiply that is `Sound`, as
`orior_exact_multiply` is. Where it meets its contract and each step fits, the calls give `ORIOR_EXACT_OK`.

- `lineWord`, `lineWord_spec`. `line_word` gives an unsigned word as a `valid` integer.
- `MulSound`, `MulMeets`, `mulMeets_sound`, `sound_fail`, `sound_ok`, `addInto`, `addProduct`, `addProduct_spec`.
  `line_add_product` adds a product to a sum, or leaves the sum.
- `Sums`, `Sums.valid`, `sumsZero`, `sumsAdd`, `Gained`, `sumsAdd_spec`. `orior_exact_line_sums_add` gives
  the sums with the point, or the sums as they were.
- `Fit`, `subtractOf`, `lineFit`, `EarlyFits`, `LateFits`, `Fitted`, `FitAnswers`, `early_fail`, `late_fail`,
  `sign_nonpos`, `lineFit_spec`. `orior_exact_line_fit` gives the line with `D` above 0, or a status with the
  line as it was.
- `Point`, `samplesOf`, `alongOf`, `alongSquareOf`, `measuredOf`, `crossOf`, `Holds`, `zero_holds`,
  `sums_append`, `sumsAdd_holds`. The sums hold the sums of the points that the calls add.
- `spread`, `spread_eq`, `denominatorOf`, `denominator_cons`, `square_nonneg`, `square_pos`, `product_pos`,
  `spread_spec`, `denominator_spec`, `fit_levels`. The Cauchy-Schwarz inequality over the counts: `N B - A^2` is
  0 or above, and above 0 exactly where two points with a count sit at two places. Thus the fit gives
  `ORIOR_EXACT_OK` only where the places span two levels.
-/

namespace ExactTypes.Line

open ExactTypes.Limbs ExactTypes.Integer ExactTypes.Karatsuba ExactTypes.Multiply ExactTypes.Hash

/-! ## The word and the steps -/

/-- `line_word`: an unsigned word as an exact integer, its low and its high 32 bits, and a sign of 1 or 0. -/
def lineWord (width : Nat) (word : BitVec 64) : Exact :=
  ⟨(word &&& mask).setWidth 32 :: (word >>> 32).setWidth 32 :: List.replicate (width - 2) 0#32,
    if word = 0#64 then 0 else 1⟩

/-- At a width of 2 limbs or more, `line_word` gives a `valid` integer that denotes the word. -/
theorem lineWord_spec (width : Nat) (hw : 2 ≤ width) (word : BitVec 64) :
    (lineWord width word).valid width ∧ (lineWord width word).int = (word.toNat : Int) := by
  have lo := low_limb word
  have wl := word.isLt
  have hi : ((word >>> 32).setWidth 32).toNat = word.toNat / 2 ^ 32 := by
    rw [BitVec.toNat_setWidth, BitVec.toNat_ushiftRight, Nat.shiftRight_eq_div_pow]
    apply Nat.mod_eq_of_lt
    apply Nat.div_lt_of_lt_mul
    rw [two_64] at wl
    rw [two_32]
    omega
  have v : value (lineWord width word).limb = word.toNat := by
    simp only [lineWord, value]
    rw [value_replicate, lo, hi]
    have := Nat.div_add_mod word.toNat (2 ^ 32)
    omega
  have z : word = 0#64 ↔ word.toNat = 0 := by
    constructor
    · intro e
      rw [e]
      rfl
    · intro e
      exact BitVec.eq_of_toNat_eq (by rw [e]; rfl)
  refine ⟨⟨by simp [lineWord]; omega, ?_, ?_⟩, ?_⟩
  · by_cases w0 : word = 0#64 <;> simp [lineWord, w0]
  · rw [v]
    by_cases w0 : word = 0#64
    · simp [lineWord, w0]
    · simp only [lineWord, w0, ↓reduceIte]
      have : word.toNat ≠ 0 := fun e => w0 (z.mpr e)
      omega
  · unfold Exact.int
    rw [v]
    by_cases w0 : word = 0#64
    · simp [lineWord, w0]
    · simp [lineWord, w0]

/-- A multiply that is `Sound` on `valid` integers at the width: `orior_exact_multiply` in each case. -/
def MulSound (width : Nat) (mul : Exact → Exact → Exact → Status × Exact) : Prop :=
  ∀ x y result, x.valid width → y.valid width → Sound width (x.int * y.int) result (mul x y result)

/-- A multiply that meets the contract on `valid` integers at the width: `orior_exact_multiply` where the pool meets
its work block. -/
def MulMeets (width : Nat) (mul : Exact → Exact → Exact → Status × Exact) : Prop :=
  ∀ x y result, x.valid width → y.valid width → Meets width (x.int * y.int) result (mul x y result)

/-- A multiply that meets the contract is `Sound`. -/
theorem mulMeets_sound (width : Nat) (mul : Exact → Exact → Exact → Status × Exact) (h : MulMeets width mul) :
    MulSound width mul := fun x y r hx hy => meets_sound _ _ _ _ (h x y r hx hy)

/-- A `Sound` outcome that is not `ORIOR_EXACT_OK` is `ORIOR_EXACT_WILL_NOT_FIT`. -/
theorem sound_fail (width : Nat) (v : Int) (result : Exact) (out : Status × Exact) (h : Sound width v result out)
    (n : out.1 ≠ .ok) : out.1 = .willNotFit := by
  rcases h.1 with ⟨o, _⟩ | ⟨w, _⟩
  · exact absurd o n
  · exact w

/-- A `Sound` outcome of `ORIOR_EXACT_OK` is a `valid` integer that denotes the value. -/
theorem sound_ok (width : Nat) (v : Int) (result : Exact) (out : Status × Exact) (h : Sound width v result out)
    (o : out.1 = .ok) : out.2.valid width ∧ out.2.int = v := by
  rcases h.1 with ⟨_, a, b⟩ | ⟨w, _⟩
  · exact ⟨a, b⟩
  · rw [o] at w
    cases w

/-- The add of `orior_exact_add` into its left operand. -/
def addInto (width : Nat) (sum term : Exact) : Status × Exact := addSigned width sum term term.sign sum

/-- `line_add_product`: the sum gains the product of `left` and `right`. A failed multiply leaves the sum. -/
def addProduct (width : Nat) (mul : Exact → Exact → Exact → Status × Exact) (sum left right : Exact) :
    Status × Exact :=
  if (mul left right (zero width)).1 = .ok then addInto width sum (mul left right (zero width)).2
  else ((mul left right (zero width)).1, sum)

/-- `line_add_product` is `Sound` with the sum plus the product. Where the multiply meets its contract, the product
and the sum fit and the call gives `ORIOR_EXACT_OK`. -/
theorem addProduct_spec (width : Nat) (mul : Exact → Exact → Exact → Status × Exact) (hm : MulSound width mul)
    (sum left right : Exact) (hs : sum.valid width) (hl : left.valid width) (hr : right.valid width) :
    Sound width (sum.int + left.int * right.int) sum (addProduct width mul sum left right) ∧
      (MulMeets width mul → Fits width (left.int * right.int) → Fits width (sum.int + left.int * right.int) →
        (addProduct width mul sum left right).1 = .ok) := by
  have ps := hm left right (zero width) hl hr
  unfold addProduct
  refine ⟨?_, fun mm f1 f2 => ?_⟩
  · by_cases o : (mul left right (zero width)).1 = .ok
    · rw [ite_eq_left_of_eq_true _ _ (eq_true o)]
      obtain ⟨pv, pi⟩ := sound_ok _ _ _ _ ps o
      have a := add_spec width sum _ sum hs pv
      rw [pi] at a
      exact meets_sound _ _ _ _ a
    · rw [ite_eq_right_of_eq_false _ _ (eq_false o)]
      rw [sound_fail _ _ _ _ ps o]
      exact refused_sound _ _ _
  · have pm := mm left right (zero width) hl hr
    have o : (mul left right (zero width)).1 = .ok := pm.2.mpr f1
    rw [ite_eq_left_of_eq_true _ _ (eq_true o)]
    obtain ⟨pv, pi⟩ := sound_ok _ _ _ _ (meets_sound _ _ _ _ pm) o
    have a := add_spec width sum _ sum hs pv
    rw [pi] at a
    exact a.2.mpr f2

/-! ## The sums -/

/-- `OriorExactLineSums`: N, A, B, T and C. -/
structure Sums where
  samples : Exact
  along : Exact
  alongSquare : Exact
  measured : Exact
  cross : Exact

/-- Each sum is `valid` at the width. -/
def Sums.valid (width : Nat) (s : Sums) : Prop :=
  s.samples.valid width ∧ s.along.valid width ∧ s.alongSquare.valid width ∧ s.measured.valid width ∧
    s.cross.valid width

/-- `orior_exact_line_sums_zero`: each sum 0. -/
def sumsZero (width : Nat) : Sums := ⟨zero width, zero width, zero width, zero width, zero width⟩

/-- `orior_exact_line_sums_add`: the steps on a copy, each one only where the one before it gives `ORIOR_EXACT_OK`.
The sums take the copy only where each step gives `ORIOR_EXACT_OK`. -/
def sumsAdd (width : Nat) (mul : Exact → Exact → Exact → Status × Exact) (sums : Sums) (count place : BitVec 64)
    (total : Exact) : Status × Sums :=
  if (addInto width sums.samples (lineWord width count)).1 ≠ .ok then
    ((addInto width sums.samples (lineWord width count)).1, sums)
  else if (mul (lineWord width count) (lineWord width place) (zero width)).1 ≠ .ok then
    ((mul (lineWord width count) (lineWord width place) (zero width)).1, sums)
  else if (addInto width sums.along (mul (lineWord width count) (lineWord width place) (zero width)).2).1 ≠ .ok then
    ((addInto width sums.along (mul (lineWord width count) (lineWord width place) (zero width)).2).1, sums)
  else if (addProduct width mul sums.alongSquare (mul (lineWord width count) (lineWord width place) (zero width)).2
      (lineWord width place)).1 ≠ .ok then
    ((addProduct width mul sums.alongSquare (mul (lineWord width count) (lineWord width place) (zero width)).2
      (lineWord width place)).1, sums)
  else if (addInto width sums.measured total).1 ≠ .ok then ((addInto width sums.measured total).1, sums)
  else if (addProduct width mul sums.cross (lineWord width place) total).1 ≠ .ok then
    ((addProduct width mul sums.cross (lineWord width place) total).1, sums)
  else
    (.ok, ⟨(addInto width sums.samples (lineWord width count)).2,
      (addInto width sums.along (mul (lineWord width count) (lineWord width place) (zero width)).2).2,
      (addProduct width mul sums.alongSquare (mul (lineWord width count) (lineWord width place) (zero width)).2
        (lineWord width place)).2,
      (addInto width sums.measured total).2, (addProduct width mul sums.cross (lineWord width place) total).2⟩)

/-- The sums after a point of `count` points at `place` whose measurements sum to `total`. -/
def Gained (width : Nat) (sums : Sums) (c p t : Int) (out : Sums) : Prop :=
  out.valid width ∧ out.samples.int = sums.samples.int + c ∧ out.along.int = sums.along.int + c * p ∧
    out.alongSquare.int = sums.alongSquare.int + c * p * p ∧ out.measured.int = sums.measured.int + t ∧
    out.cross.int = sums.cross.int + p * t

/-- `orior_exact_line_sums_add` gives `ORIOR_EXACT_OK` and the sums with the point, or `ORIOR_EXACT_WILL_NOT_FIT` and
the sums as they were. Where the multiply meets its contract and each step fits, it gives `ORIOR_EXACT_OK`. -/
theorem sumsAdd_spec (width : Nat) (hw : 2 ≤ width) (mul : Exact → Exact → Exact → Status × Exact)
    (hm : MulSound width mul) (sums : Sums) (hs : sums.valid width) (count place : BitVec 64) (total : Exact)
    (ht : total.valid width) :
    ((sumsAdd width mul sums count place total).1 = .ok →
        Gained width sums count.toNat place.toNat total.int (sumsAdd width mul sums count place total).2) ∧
      ((sumsAdd width mul sums count place total).1 ≠ .ok →
        (sumsAdd width mul sums count place total).1 = .willNotFit ∧
          (sumsAdd width mul sums count place total).2 = sums) ∧
      (MulMeets width mul → Fits width (sums.samples.int + count.toNat) →
        Fits width ((count.toNat : Int) * place.toNat) → Fits width (sums.along.int + count.toNat * place.toNat) →
        Fits width ((count.toNat : Int) * place.toNat * place.toNat) →
        Fits width (sums.alongSquare.int + count.toNat * place.toNat * place.toNat) →
        Fits width (sums.measured.int + total.int) → Fits width ((place.toNat : Int) * total.int) →
        Fits width (sums.cross.int + place.toNat * total.int) →
        (sumsAdd width mul sums count place total).1 = .ok) := by
  obtain ⟨hs1, hs2, hs3, hs4, hs5⟩ := hs
  obtain ⟨nv, ni⟩ := lineWord_spec width hw count
  obtain ⟨lv, li⟩ := lineWord_spec width hw place
  have a1 := add_spec width sums.samples _ sums.samples hs1 nv
  have m1 := hm _ _ (zero width) nv lv
  have a4 := add_spec width sums.measured _ sums.measured hs4 ht
  have p5 := addProduct_spec width mul hm sums.cross _ _ hs5 lv ht
  rw [ni] at a1 m1
  rw [li] at m1 p5
  unfold sumsAdd addInto
  generalize addSigned width sums.samples (lineWord width count) (lineWord width count).sign sums.samples = s1 at a1 ⊢
  generalize s2eq : mul (lineWord width count) (lineWord width place) (zero width) = s2 at m1 ⊢
  -- The steps after the multiply read its product, which is `valid` where the multiply gives `ORIOR_EXACT_OK`.
  by_cases o1 : s1.1 = .ok
  · obtain ⟨v1, i1⟩ := sound_ok _ _ _ _ (meets_sound _ _ _ _ a1) o1
    rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [o1]))]
    by_cases o2 : s2.1 = .ok
    · obtain ⟨v2, i2⟩ := sound_ok _ _ _ _ m1 o2
      rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [o2]))]
      have a2 := add_spec width sums.along _ sums.along hs2 v2
      have p3 := addProduct_spec width mul hm sums.alongSquare _ _ hs3 v2 lv
      rw [i2] at a2 p3
      rw [li] at p3
      generalize addSigned width sums.along s2.2 s2.2.sign sums.along = s3 at a2 ⊢
      generalize addProduct width mul sums.alongSquare s2.2 (lineWord width place) = s4 at p3 ⊢
      by_cases o3 : s3.1 = .ok
      · obtain ⟨v3, i3⟩ := sound_ok _ _ _ _ (meets_sound _ _ _ _ a2) o3
        rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [o3]))]
        by_cases o4 : s4.1 = .ok
        · obtain ⟨v4, i4⟩ := sound_ok _ _ _ _ p3.1 o4
          rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [o4]))]
          generalize addSigned width sums.measured total total.sign sums.measured = s5 at a4 ⊢
          generalize addProduct width mul sums.cross (lineWord width place) total = s6 at p5 ⊢
          by_cases o5 : s5.1 = .ok
          · obtain ⟨v5, i5⟩ := sound_ok _ _ _ _ (meets_sound _ _ _ _ a4) o5
            rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [o5]))]
            by_cases o6 : s6.1 = .ok
            · obtain ⟨v6, i6⟩ := sound_ok _ _ _ _ p5.1 o6
              rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [o6]))]
              refine ⟨fun _ => ⟨⟨v1, v3, v4, v5, v6⟩, i1, i3, i4, i5, i6⟩, fun n => absurd rfl n, ?_⟩
              intro _ _ _ _ _ _ _ _ _
              rfl
            · rw [ite_eq_left_of_eq_true _ _ (eq_true (by simpa using o6))]
              refine ⟨fun e => absurd e o6, fun _ => ⟨sound_fail _ _ _ _ p5.1 o6, rfl⟩, ?_⟩
              intro mm _ _ _ _ _ _ f7 f8
              exact absurd (p5.2 mm f7 f8) o6
          · rw [ite_eq_left_of_eq_true _ _ (eq_true (by simpa using o5))]
            refine ⟨fun e => absurd e o5, fun _ => ⟨sound_fail _ _ _ _ (meets_sound _ _ _ _ a4) o5, rfl⟩, ?_⟩
            intro _ _ _ _ _ _ f6 _ _
            exact absurd (a4.2.mpr f6) o5
        · rw [ite_eq_left_of_eq_true _ _ (eq_true (by simpa using o4))]
          refine ⟨fun e => absurd e o4, fun _ => ⟨sound_fail _ _ _ _ p3.1 o4, rfl⟩, ?_⟩
          intro mm _ _ _ f4 f5 _ _ _
          exact absurd (p3.2 mm f4 f5) o4
      · rw [ite_eq_left_of_eq_true _ _ (eq_true (by simpa using o3))]
        refine ⟨fun e => absurd e o3, fun _ => ⟨sound_fail _ _ _ _ (meets_sound _ _ _ _ a2) o3, rfl⟩, ?_⟩
        intro _ _ _ f3 _ _ _ _ _
        exact absurd (a2.2.mpr f3) o3
    · rw [ite_eq_left_of_eq_true _ _ (eq_true (by simpa using o2))]
      refine ⟨fun e => absurd e o2, fun _ => ⟨sound_fail _ _ _ _ m1 o2, rfl⟩, ?_⟩
      intro mm _ f2 _ _ _ _ _ _
      have mt := mm _ _ (zero width) nv lv
      rw [ni, li] at mt
      have := mt.2.mpr f2
      rw [s2eq] at this
      exact absurd this o2
  · rw [ite_eq_left_of_eq_true _ _ (eq_true (by simpa using o1))]
    refine ⟨fun e => absurd e o1, fun _ => ⟨sound_fail _ _ _ _ (meets_sound _ _ _ _ a1) o1, rfl⟩, ?_⟩
    intro _ f1 _ _ _ _ _ _ _
    exact absurd (a1.2.mpr f1) o1

/-! ## The fit -/

/-- `OriorExactLine`: the slope, the intercept and the denominator. -/
structure Fit where
  slope : Exact
  intercept : Exact
  denominator : Exact

/-- The subtract of `orior_exact_subtract`. -/
def subtractOf (width : Nat) (left right : Exact) : Status × Exact :=
  addSigned width left right (-right.sign) (zero width)

/-- `orior_exact_line_fit`: a scale of 0 is a refusal. Then `D = N B - A^2`, which must be above 0. Then
`slope = (N C - A T) level_scale`, `intercept = T B - A C` and `D measurement_scale`. Each step comes only where
the one before it gives `ORIOR_EXACT_OK`, and the line takes the fit only at the end. -/
def lineFit (width : Nat) (mul : Exact → Exact → Exact → Status × Exact) (sums : Sums)
    (levelScale measurementScale : BitVec 64) (line : Fit) : Status × Fit :=
  if levelScale = 0#64 ∨ measurementScale = 0#64 then (.byZero, line)
  else
    let l1 := mul sums.samples sums.alongSquare (zero width)
    if l1.1 ≠ .ok then (l1.1, line)
    else
      let r1 := mul sums.along sums.along (zero width)
      if r1.1 ≠ .ok then (r1.1, line)
      else
        let d := subtractOf width l1.2 r1.2
        if d.1 ≠ .ok then (d.1, line)
        else if d.2.sign ≤ 0 then (.byZero, line)
        else
          let l2 := mul sums.samples sums.cross (zero width)
          if l2.1 ≠ .ok then (l2.1, line)
          else
            let r2 := mul sums.along sums.measured (zero width)
            if r2.1 ≠ .ok then (r2.1, line)
            else
              let s := subtractOf width l2.2 r2.2
              if s.1 ≠ .ok then (s.1, line)
              else
                let s2 := mul s.2 (lineWord width levelScale) s.2
                if s2.1 ≠ .ok then (s2.1, line)
                else
                  let l3 := mul sums.measured sums.alongSquare (zero width)
                  if l3.1 ≠ .ok then (l3.1, line)
                  else
                    let r3 := mul sums.along sums.cross (zero width)
                    if r3.1 ≠ .ok then (r3.1, line)
                    else
                      let i := subtractOf width l3.2 r3.2
                      if i.1 ≠ .ok then (i.1, line)
                      else
                        let d2 := mul d.2 (lineWord width measurementScale) d.2
                        if d2.1 ≠ .ok then (d2.1, line)
                        else (.ok, ⟨s2.2, i.2, d2.2⟩)

/-- The early fits: `N B`, `A^2` and `D`. -/
def EarlyFits (width : Nat) (sums : Sums) : Prop :=
  Fits width (sums.samples.int * sums.alongSquare.int) ∧ Fits width (sums.along.int * sums.along.int) ∧
    Fits width (sums.samples.int * sums.alongSquare.int - sums.along.int * sums.along.int)

/-- The late fits: each product and difference past `D`. -/
def LateFits (width : Nat) (sums : Sums) (ls ms : Nat) : Prop :=
  Fits width (sums.samples.int * sums.cross.int) ∧ Fits width (sums.along.int * sums.measured.int) ∧
    Fits width (sums.samples.int * sums.cross.int - sums.along.int * sums.measured.int) ∧
    Fits width ((sums.samples.int * sums.cross.int - sums.along.int * sums.measured.int) * ls) ∧
    Fits width (sums.measured.int * sums.alongSquare.int) ∧ Fits width (sums.along.int * sums.cross.int) ∧
    Fits width (sums.measured.int * sums.alongSquare.int - sums.along.int * sums.cross.int) ∧
    Fits width ((sums.samples.int * sums.alongSquare.int - sums.along.int * sums.along.int) * ms)

/-- The line that the fit gives. -/
def Fitted (width : Nat) (sums : Sums) (ls ms : Nat) (out : Fit) : Prop :=
  out.slope.valid width ∧ out.intercept.valid width ∧ out.denominator.valid width ∧
    out.slope.int = (sums.samples.int * sums.cross.int - sums.along.int * sums.measured.int) * ls ∧
    out.intercept.int = sums.measured.int * sums.alongSquare.int - sums.along.int * sums.cross.int ∧
    out.denominator.int = (sums.samples.int * sums.alongSquare.int - sums.along.int * sums.along.int) * ms ∧
    0 < sums.samples.int * sums.alongSquare.int - sums.along.int * sums.along.int

/-- The outcomes that `orior_exact_line_fit` allows. A scale of 0 gives `ORIOR_EXACT_BY_ZERO`. `ORIOR_EXACT_OK` comes
with the fit. Each other status leaves the line as it was, and `ORIOR_EXACT_BY_ZERO` comes only where a scale is 0 or
`D` is not above 0. Where the multiply meets its contract and the steps fit, `D` decides between the two. -/
def FitAnswers (width : Nat) (mul : Exact → Exact → Exact → Status × Exact) (sums : Sums)
    (ls ms : BitVec 64) (line : Fit) (out : Status × Fit) : Prop :=
  ((ls = 0#64 ∨ ms = 0#64) → out = (.byZero, line)) ∧
    (out.1 = .ok → Fitted width sums ls.toNat ms.toNat out.2) ∧
    (out.1 ≠ .ok → out.2 = line ∧ (out.1 = .byZero ∨ out.1 = .willNotFit)) ∧
    (out.1 = .byZero → ls = 0#64 ∨ ms = 0#64 ∨
      sums.samples.int * sums.alongSquare.int - sums.along.int * sums.along.int ≤ 0) ∧
    (MulMeets width mul → ¬(ls = 0#64 ∨ ms = 0#64) → EarlyFits width sums →
      (sums.samples.int * sums.alongSquare.int - sums.along.int * sums.along.int ≤ 0 → out.1 = .byZero) ∧
      (0 < sums.samples.int * sums.alongSquare.int - sums.along.int * sums.along.int →
        LateFits width sums ls.toNat ms.toNat → out.1 = .ok))

/-- A refusal before the test of `D`, where the early fits do not all hold under a multiply that meets its
contract. -/
theorem early_fail (width : Nat) (mul : Exact → Exact → Exact → Status × Exact) (sums : Sums) (ls ms : BitVec 64)
    (line : Fit) (z : ¬(ls = 0#64 ∨ ms = 0#64)) (hk : MulMeets width mul → ¬EarlyFits width sums) :
    FitAnswers width mul sums ls ms line (.willNotFit, line) :=
  ⟨fun h => absurd h z, fun h => by simp at h, fun _ => ⟨rfl, Or.inr rfl⟩, fun h => by simp at h,
    fun mm _ e => absurd e (hk mm)⟩

/-- A refusal after the test of `D`, where `D` is above 0 and the late fits do not all hold under a multiply that
meets its contract. -/
theorem late_fail (width : Nat) (mul : Exact → Exact → Exact → Status × Exact) (sums : Sums) (ls ms : BitVec 64)
    (line : Fit) (z : ¬(ls = 0#64 ∨ ms = 0#64))
    (hd : 0 < sums.samples.int * sums.alongSquare.int - sums.along.int * sums.along.int)
    (hk : MulMeets width mul → ¬LateFits width sums ls.toNat ms.toNat) :
    FitAnswers width mul sums ls ms line (.willNotFit, line) :=
  ⟨fun h => absurd h z, fun h => by simp at h, fun _ => ⟨rfl, Or.inr rfl⟩, fun h => by simp at h,
    fun mm _ _ => ⟨fun h => absurd h (by omega), fun _ l => absurd l (hk mm)⟩⟩

/-- A `valid` integer has a sign of 0 or below exactly where it is 0 or below. -/
theorem sign_nonpos (width : Nat) (x : Exact) (hx : x.valid width) : x.sign ≤ 0 ↔ x.int ≤ 0 := by
  unfold Exact.int
  rcases valid_cases width x hx with ⟨s, p⟩ | ⟨s, p⟩ | ⟨s, p⟩ <;> rw [s] <;> simp <;> omega

/-- `orior_exact_line_fit` gives the outcomes that it allows. -/
theorem lineFit_spec (width : Nat) (hw : 2 ≤ width) (mul : Exact → Exact → Exact → Status × Exact)
    (hm : MulSound width mul) (sums : Sums) (hs : sums.valid width) (ls ms : BitVec 64) (line : Fit) :
    FitAnswers width mul sums ls ms line (lineFit width mul sums ls ms line) := by
  obtain ⟨hN, hA, hB, hT, hC⟩ := hs
  obtain ⟨lsv, lsi⟩ := lineWord_spec width hw ls
  obtain ⟨msv, msi⟩ := lineWord_spec width hw ms
  unfold lineFit
  dsimp only
  by_cases z : ls = 0#64 ∨ ms = 0#64
  · rw [ite_eq_left_of_eq_true _ _ (eq_true z)]
    refine ⟨fun _ => rfl, fun h => by simp at h, fun _ => ⟨rfl, Or.inl rfl⟩, fun _ => ?_,
      fun _ nz => absurd z nz⟩
    rcases z with e | e
    · exact Or.inl e
    · exact Or.inr (Or.inl e)
  rw [ite_eq_right_of_eq_false _ _ (eq_false z)]
  have m1 := hm _ _ (zero width) hN hB
  generalize e1 : mul sums.samples sums.alongSquare (zero width) = l1 at m1 ⊢
  by_cases o1 : l1.1 ≠ .ok
  · rw [ite_eq_left_of_eq_true _ _ (eq_true (by simpa using o1)), sound_fail _ _ _ _ m1 o1]
    exact early_fail _ _ _ _ _ _ z (fun mm ⟨f, _, _⟩ => o1 (by rw [← e1]; exact (mm _ _ _ hN hB).2.mpr f))
  replace o1 : l1.1 = .ok := by simpa using o1
  rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [o1]))]
  obtain ⟨v1, i1⟩ := sound_ok _ _ _ _ m1 o1
  have m2 := hm _ _ (zero width) hA hA
  generalize e2 : mul sums.along sums.along (zero width) = r1 at m2 ⊢
  by_cases o2 : r1.1 ≠ .ok
  · rw [ite_eq_left_of_eq_true _ _ (eq_true (by simpa using o2)), sound_fail _ _ _ _ m2 o2]
    exact early_fail _ _ _ _ _ _ z (fun mm ⟨_, f, _⟩ => o2 (by rw [← e2]; exact (mm _ _ _ hA hA).2.mpr f))
  replace o2 : r1.1 = .ok := by simpa using o2
  rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [o2]))]
  obtain ⟨v2, i2⟩ := sound_ok _ _ _ _ m2 o2
  have m3 := subtract_spec width l1.2 r1.2 (zero width) v1 v2
  rw [i1, i2] at m3
  unfold subtractOf
  generalize addSigned width l1.2 r1.2 (-r1.2.sign) (zero width) = d at m3 ⊢
  by_cases o3 : d.1 ≠ .ok
  · rw [ite_eq_left_of_eq_true _ _ (eq_true (by simpa using o3)), sound_fail _ _ _ _ (meets_sound _ _ _ _ m3) o3]
    exact early_fail _ _ _ _ _ _ z (fun _ ⟨_, _, f⟩ => o3 (m3.2.mpr f))
  replace o3 : d.1 = .ok := by simpa using o3
  rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [o3]))]
  obtain ⟨v3, i3⟩ := sound_ok _ _ _ _ (meets_sound _ _ _ _ m3) o3
  have sn := sign_nonpos width d.2 v3
  rw [i3] at sn
  by_cases o4 : d.2.sign ≤ 0
  · rw [ite_eq_left_of_eq_true _ _ (eq_true o4)]
    have dn := sn.mp o4
    exact ⟨fun h => absurd h z, fun h => by simp at h, fun _ => ⟨rfl, Or.inl rfl⟩, fun _ => Or.inr (Or.inr dn),
      fun _ _ _ => ⟨fun _ => rfl, fun h => absurd h (by omega)⟩⟩
  rw [ite_eq_right_of_eq_false _ _ (eq_false o4)]
  have dp : 0 < sums.samples.int * sums.alongSquare.int - sums.along.int * sums.along.int := by
    have := mt sn.mpr o4
    omega
  have m5 := hm _ _ (zero width) hN hC
  generalize e5 : mul sums.samples sums.cross (zero width) = l2 at m5 ⊢
  by_cases o5 : l2.1 ≠ .ok
  · rw [ite_eq_left_of_eq_true _ _ (eq_true (by simpa using o5)), sound_fail _ _ _ _ m5 o5]
    exact late_fail _ _ _ _ _ _ z dp (fun mm ⟨f, _⟩ => o5 (by rw [← e5]; exact (mm _ _ _ hN hC).2.mpr f))
  replace o5 : l2.1 = .ok := by simpa using o5
  rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [o5]))]
  obtain ⟨v5, i5⟩ := sound_ok _ _ _ _ m5 o5
  have m6 := hm _ _ (zero width) hA hT
  generalize e6 : mul sums.along sums.measured (zero width) = r2 at m6 ⊢
  by_cases o6 : r2.1 ≠ .ok
  · rw [ite_eq_left_of_eq_true _ _ (eq_true (by simpa using o6)), sound_fail _ _ _ _ m6 o6]
    exact late_fail _ _ _ _ _ _ z dp (fun mm ⟨_, f, _⟩ => o6 (by rw [← e6]; exact (mm _ _ _ hA hT).2.mpr f))
  replace o6 : r2.1 = .ok := by simpa using o6
  rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [o6]))]
  obtain ⟨v6, i6⟩ := sound_ok _ _ _ _ m6 o6
  have m7 := subtract_spec width l2.2 r2.2 (zero width) v5 v6
  rw [i5, i6] at m7
  generalize addSigned width l2.2 r2.2 (-r2.2.sign) (zero width) = s at m7 ⊢
  by_cases o7 : s.1 ≠ .ok
  · rw [ite_eq_left_of_eq_true _ _ (eq_true (by simpa using o7)), sound_fail _ _ _ _ (meets_sound _ _ _ _ m7) o7]
    exact late_fail _ _ _ _ _ _ z dp (fun _ ⟨_, _, f, _⟩ => o7 (m7.2.mpr f))
  replace o7 : s.1 = .ok := by simpa using o7
  rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [o7]))]
  obtain ⟨v7, i7⟩ := sound_ok _ _ _ _ (meets_sound _ _ _ _ m7) o7
  have m8 := hm _ _ s.2 v7 lsv
  rw [i7, lsi] at m8
  generalize e8 : mul s.2 (lineWord width ls) s.2 = s2 at m8 ⊢
  by_cases o8 : s2.1 ≠ .ok
  · rw [ite_eq_left_of_eq_true _ _ (eq_true (by simpa using o8)), sound_fail _ _ _ _ m8 o8]
    refine late_fail _ _ _ _ _ _ z dp (fun mm ⟨_, _, _, f, _⟩ => o8 ?_)
    have := (mm _ _ s.2 v7 lsv).2
    rw [i7, lsi, e8] at this
    exact this.mpr f
  replace o8 : s2.1 = .ok := by simpa using o8
  rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [o8]))]
  obtain ⟨v8, i8⟩ := sound_ok _ _ _ _ m8 o8
  have m9 := hm _ _ (zero width) hT hB
  generalize e9 : mul sums.measured sums.alongSquare (zero width) = l3 at m9 ⊢
  by_cases o9 : l3.1 ≠ .ok
  · rw [ite_eq_left_of_eq_true _ _ (eq_true (by simpa using o9)), sound_fail _ _ _ _ m9 o9]
    exact late_fail _ _ _ _ _ _ z dp
      (fun mm ⟨_, _, _, _, f, _⟩ => o9 (by rw [← e9]; exact (mm _ _ _ hT hB).2.mpr f))
  replace o9 : l3.1 = .ok := by simpa using o9
  rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [o9]))]
  obtain ⟨v9, i9⟩ := sound_ok _ _ _ _ m9 o9
  have m10 := hm _ _ (zero width) hA hC
  generalize e10 : mul sums.along sums.cross (zero width) = r3 at m10 ⊢
  by_cases o10 : r3.1 ≠ .ok
  · rw [ite_eq_left_of_eq_true _ _ (eq_true (by simpa using o10)), sound_fail _ _ _ _ m10 o10]
    exact late_fail _ _ _ _ _ _ z dp
      (fun mm ⟨_, _, _, _, _, f, _⟩ => o10 (by rw [← e10]; exact (mm _ _ _ hA hC).2.mpr f))
  replace o10 : r3.1 = .ok := by simpa using o10
  rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [o10]))]
  obtain ⟨v10, i10⟩ := sound_ok _ _ _ _ m10 o10
  have m11 := subtract_spec width l3.2 r3.2 (zero width) v9 v10
  rw [i9, i10] at m11
  generalize addSigned width l3.2 r3.2 (-r3.2.sign) (zero width) = i at m11 ⊢
  by_cases o11 : i.1 ≠ .ok
  · rw [ite_eq_left_of_eq_true _ _ (eq_true (by simpa using o11)),
      sound_fail _ _ _ _ (meets_sound _ _ _ _ m11) o11]
    exact late_fail _ _ _ _ _ _ z dp (fun _ ⟨_, _, _, _, _, _, f, _⟩ => o11 (m11.2.mpr f))
  replace o11 : i.1 = .ok := by simpa using o11
  rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [o11]))]
  obtain ⟨v11, i11⟩ := sound_ok _ _ _ _ (meets_sound _ _ _ _ m11) o11
  have m12 := hm _ _ d.2 v3 msv
  rw [i3, msi] at m12
  generalize e12 : mul d.2 (lineWord width ms) d.2 = d2 at m12 ⊢
  by_cases o12 : d2.1 ≠ .ok
  · rw [ite_eq_left_of_eq_true _ _ (eq_true (by simpa using o12)), sound_fail _ _ _ _ m12 o12]
    refine late_fail _ _ _ _ _ _ z dp (fun mm ⟨_, _, _, _, _, _, _, f⟩ => o12 ?_)
    have := (mm _ _ d.2 v3 msv).2
    rw [i3, msi, e12] at this
    exact this.mpr f
  replace o12 : d2.1 = .ok := by simpa using o12
  rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [o12]))]
  obtain ⟨v12, i12⟩ := sound_ok _ _ _ _ m12 o12
  exact ⟨fun h => absurd h z, fun _ => ⟨v8, v11, v12, i8, i11, i12, dp⟩, fun h => absurd rfl h, fun h => by simp at h,
    fun _ _ _ => ⟨fun h => absurd h (by omega), fun _ _ => rfl⟩⟩

/-! ## The points -/

/-- A point of the sums: a count of points at a place, whose measurements sum to a total. -/
structure Point where
  count : Nat
  place : Nat
  total : Int

/-- N over a list of points. -/
def samplesOf : List Point → Int
  | [] => 0
  | q :: rest => q.count + samplesOf rest

/-- A over a list of points. -/
def alongOf : List Point → Int
  | [] => 0
  | q :: rest => q.count * q.place + alongOf rest

/-- B over a list of points. -/
def alongSquareOf : List Point → Int
  | [] => 0
  | q :: rest => q.count * q.place * q.place + alongSquareOf rest

/-- T over a list of points. -/
def measuredOf : List Point → Int
  | [] => 0
  | q :: rest => q.total + measuredOf rest

/-- C over a list of points. -/
def crossOf : List Point → Int
  | [] => 0
  | q :: rest => q.place * q.total + crossOf rest

/-- The sums hold the sums of a list of points. -/
def Holds (sums : Sums) (pts : List Point) : Prop :=
  sums.samples.int = samplesOf pts ∧ sums.along.int = alongOf pts ∧ sums.alongSquare.int = alongSquareOf pts ∧
    sums.measured.int = measuredOf pts ∧ sums.cross.int = crossOf pts

/-- `orior_exact_line_sums_zero` gives the sums of no point. -/
theorem zero_holds (width : Nat) : (sumsZero width).valid width ∧ Holds (sumsZero width) [] := by
  have z := zero_valid width
  exact ⟨⟨z.1, z.1, z.1, z.1, z.1⟩, z.2, z.2, z.2, z.2, z.2⟩

/-- A point at the end of the list adds its terms to each sum. -/
theorem sums_append (pts : List Point) (q : Point) :
    samplesOf (pts ++ [q]) = samplesOf pts + q.count ∧ alongOf (pts ++ [q]) = alongOf pts + q.count * q.place ∧
      alongSquareOf (pts ++ [q]) = alongSquareOf pts + q.count * q.place * q.place ∧
      measuredOf (pts ++ [q]) = measuredOf pts + q.total ∧ crossOf (pts ++ [q]) = crossOf pts + q.place * q.total := by
  induction pts with
  | nil => simp [samplesOf, alongOf, alongSquareOf, measuredOf, crossOf]
  | cons x rest ih =>
    obtain ⟨i1, i2, i3, i4, i5⟩ := ih
    simp only [List.cons_append, samplesOf, alongOf, alongSquareOf, measuredOf, crossOf, i1, i2, i3, i4, i5]
    refine ⟨?_, ?_, ?_, ?_, ?_⟩ <;> omega

/-- Where the sums hold the sums of a list of points, `orior_exact_line_sums_add` with `ORIOR_EXACT_OK` gives the
sums of the list with the new point at its end. -/
theorem sumsAdd_holds (width : Nat) (hw : 2 ≤ width) (mul : Exact → Exact → Exact → Status × Exact)
    (hm : MulSound width mul) (sums : Sums) (hs : sums.valid width) (pts : List Point) (hh : Holds sums pts)
    (count place : BitVec 64) (total : Exact) (ht : total.valid width)
    (ok : (sumsAdd width mul sums count place total).1 = .ok) :
    (sumsAdd width mul sums count place total).2.valid width ∧
      Holds (sumsAdd width mul sums count place total).2 (pts ++ [⟨count.toNat, place.toNat, total.int⟩]) := by
  obtain ⟨g0, g1, g2, g3, g4, g5⟩ := (sumsAdd_spec width hw mul hm sums hs count place total ht).1 ok
  obtain ⟨a1, a2, a3, a4, a5⟩ := sums_append pts ⟨count.toNat, place.toNat, total.int⟩
  obtain ⟨h1, h2, h3, h4, h5⟩ := hh
  refine ⟨g0, ?_, ?_, ?_, ?_, ?_⟩
  · rw [g1, a1, h1]
  · rw [g2, a2, h2]
  · rw [g3, a3, h3]
  · rw [g4, a4, h4]
  · rw [g5, a5, h5]

/-- The spread of the points about a place: the sum of each count times the square of its distance from it. -/
def spread : List Point → Int → Int
  | [], _ => 0
  | q :: rest, p => q.count * ((q.place - p) * (q.place - p)) + spread rest p

/-- The spread is `B - 2 A p + N p^2`. -/
theorem spread_eq : ∀ (pts : List Point) (p : Int),
    spread pts p = alongSquareOf pts - 2 * alongOf pts * p + samplesOf pts * p * p
  | [], p => by simp [spread, alongSquareOf, alongOf, samplesOf]
  | q :: rest, p => by
    simp only [spread, alongSquareOf, alongOf, samplesOf]
    rw [spread_eq rest p]
    grind

/-- The denominator `N B - A^2` of a list of points. -/
def denominatorOf (pts : List Point) : Int := samplesOf pts * alongSquareOf pts - alongOf pts * alongOf pts

/-- A point at the front adds its count times the spread of the rest about its place. -/
theorem denominator_cons (q : Point) (rest : List Point) :
    denominatorOf (q :: rest) = denominatorOf rest + q.count * spread rest q.place := by
  unfold denominatorOf
  rw [spread_eq]
  simp only [samplesOf, alongSquareOf, alongOf]
  grind

/-- A square is 0 or above. -/
theorem square_nonneg (d : Int) : 0 ≤ d * d := by
  by_cases h : 0 ≤ d
  · exact Int.mul_nonneg h h
  · exact Int.mul_nonneg_of_nonpos_of_nonpos (by omega) (by omega)

/-- The square of an integer that is not 0 is above 0. -/
theorem square_pos (d : Int) (h : d ≠ 0) : 0 < d * d := by
  by_cases p : 0 < d
  · exact Int.mul_pos p p
  · have n : 0 < -d * -d := Int.mul_pos (by omega) (by omega)
    rwa [Int.neg_mul_neg] at n

/-- A product of two integers that are 0 or above is above 0 exactly where each one is. -/
theorem product_pos (a b : Int) (ha : 0 ≤ a) (hb : 0 ≤ b) : 0 < a * b ↔ 0 < a ∧ 0 < b := by
  constructor
  · intro h
    refine ⟨?_, ?_⟩
    · apply Classical.byContradiction
      intro c
      have : a = 0 := by omega
      rw [this, Int.zero_mul] at h
      omega
    · apply Classical.byContradiction
      intro c
      have : b = 0 := by omega
      rw [this, Int.mul_zero] at h
      omega
  · intro ⟨p, q⟩
    exact Int.mul_pos p q

/-- The spread is 0 or above. It is above 0 exactly where some point with a count sits away from the place. -/
theorem spread_spec : ∀ (pts : List Point) (p : Int),
    0 ≤ spread pts p ∧ (0 < spread pts p ↔ ∃ x ∈ pts, 0 < x.count ∧ (x.place : Int) ≠ p)
  | [], p => by simp [spread]
  | q :: rest, p => by
    obtain ⟨r1, r2⟩ := spread_spec rest p
    have t0 : 0 ≤ (q.count : Int) * ((q.place - p) * (q.place - p)) :=
      Int.mul_nonneg (by omega) (square_nonneg _)
    have tp := product_pos (q.count : Int) ((q.place - p) * (q.place - p)) (by omega) (square_nonneg _)
    simp only [spread]
    refine ⟨by omega, ?_⟩
    constructor
    · intro h
      by_cases c : 0 < spread rest p
      · obtain ⟨x, m, x1, x2⟩ := r2.mp c
        exact ⟨x, List.mem_cons_of_mem q m, x1, x2⟩
      · obtain ⟨c1, c2⟩ := tp.mp (by omega)
        refine ⟨q, List.mem_cons_self, by omega, fun e => ?_⟩
        rw [e, Int.sub_self, Int.zero_mul] at c2
        omega
    · intro ⟨x, m, x1, x2⟩
      rcases List.mem_cons.mp m with e | e
      · rw [e] at x1 x2
        have := tp.mpr ⟨by omega, square_pos _ (by omega)⟩
        omega
      · have := r2.mpr ⟨x, e, x1, x2⟩
        omega

/-- The Cauchy-Schwarz inequality over the counts. `N B - A^2` is 0 or above. It is above 0 exactly where two points
with a count sit at two places. -/
theorem denominator_spec : ∀ (pts : List Point),
    0 ≤ denominatorOf pts ∧
      (0 < denominatorOf pts ↔ ∃ x ∈ pts, ∃ y ∈ pts, 0 < x.count ∧ 0 < y.count ∧ x.place ≠ y.place)
  | [] => by simp [denominatorOf, samplesOf, alongSquareOf, alongOf]
  | q :: rest => by
    obtain ⟨d1, d2⟩ := denominator_spec rest
    obtain ⟨s1, s2⟩ := spread_spec rest q.place
    have tp := product_pos (q.count : Int) (spread rest q.place) (by omega) s1
    have t0 : 0 ≤ (q.count : Int) * spread rest q.place := Int.mul_nonneg (by omega) s1
    rw [denominator_cons]
    refine ⟨by omega, ?_⟩
    constructor
    · intro h
      by_cases c : 0 < denominatorOf rest
      · obtain ⟨x, xm, y, ym, x1, y1, xy⟩ := d2.mp c
        exact ⟨x, List.mem_cons_of_mem q xm, y, List.mem_cons_of_mem q ym, x1, y1, xy⟩
      · obtain ⟨c1, c2⟩ := tp.mp (by omega)
        obtain ⟨y, ym, y1, y2⟩ := s2.mp c2
        exact ⟨q, List.mem_cons_self, y, List.mem_cons_of_mem q ym, by omega, y1, fun e => y2 (by rw [e])⟩
    · intro ⟨x, xm, y, ym, x1, y1, xy⟩
      rcases List.mem_cons.mp xm with ex | ex <;> rcases List.mem_cons.mp ym with ey | ey
      · rw [ex, ey] at xy
        exact absurd rfl xy
      · rw [ex] at x1 xy
        have := tp.mpr ⟨by omega, s2.mpr ⟨y, ey, y1, fun e => xy (by omega)⟩⟩
        omega
      · rw [ey] at y1 xy
        have := tp.mpr ⟨by omega, s2.mpr ⟨x, ex, x1, fun e => xy (by omega)⟩⟩
        omega
      · have := d2.mpr ⟨x, ex, y, ey, x1, y1, xy⟩
        omega

/-- Where the sums hold the sums of a list of points, `orior_exact_line_fit` gives `ORIOR_EXACT_OK` only where two
points with a count sit at two places. Where all the points with a count sit at one place, `D` is 0. Thus the fit
gives `ORIOR_EXACT_BY_ZERO` under a multiply that meets its contract, where the early steps fit and the scales are
not 0. -/
theorem fit_levels (width : Nat) (hw : 2 ≤ width) (mul : Exact → Exact → Exact → Status × Exact)
    (hm : MulSound width mul) (sums : Sums) (hs : sums.valid width) (pts : List Point) (hh : Holds sums pts)
    (ls ms : BitVec 64) (line : Fit) :
    ((lineFit width mul sums ls ms line).1 = .ok →
        ∃ x ∈ pts, ∃ y ∈ pts, 0 < x.count ∧ 0 < y.count ∧ x.place ≠ y.place) ∧
      (MulMeets width mul → ¬(ls = 0#64 ∨ ms = 0#64) → EarlyFits width sums →
        (¬∃ x ∈ pts, ∃ y ∈ pts, 0 < x.count ∧ 0 < y.count ∧ x.place ≠ y.place) →
        (lineFit width mul sums ls ms line).1 = .byZero) := by
  have f := lineFit_spec width hw mul hm sums hs ls ms line
  have d := denominator_spec pts
  have de : sums.samples.int * sums.alongSquare.int - sums.along.int * sums.along.int = denominatorOf pts := by
    unfold denominatorOf
    rw [hh.1, hh.2.1, hh.2.2.1]
  unfold FitAnswers Fitted at f
  rw [de] at f
  refine ⟨fun ok => d.2.mp (f.2.1 ok).2.2.2.2.2.2, fun mm nz ef no => ?_⟩
  have : denominatorOf pts ≤ 0 := by
    have := mt d.2.mp no
    omega
  exact ((f.2.2.2.2 mm nz ef).1 this)

end ExactTypes.Line
