import ExactTypes.Karatsuba

/-!
# exact_types, the product of two integers

`exact_multiply_by` multiplies the used limbs of two integers by the rung of the ladder that the operands reach. A rung
that cannot take its workspace steps down to the rung below, and long multiplication takes no workspace. The work
block of `width + 1` limbs sits on the stack up to `ORIOR_EXACT_STACK_LIMBS`, and on the pool past it. Where the pool
cannot meet it, the call gives `ORIOR_EXACT_WILL_NOT_FIT`.

- `Gives`, `ladder_gives`, `rungs_gives`, `rungs_some`. A rung gives the product of two magnitudes, or `none` where it
  cannot take its workspace. The ladder without the transform always gives the product.
- `used_bounds`, `sign_product`, `fits_of_lt`, `not_fits`. The used limbs, the sign and the width of a product.
- `Sound`, `meets_sound`, `refused_sound`. The contract without the clause that `ORIOR_EXACT_OK` comes where the
  product fits.
- `multiply_spec`. `exact_multiply_by` is `Sound`. Where the pool meets the work block and the rung gives each
  product, it meets the contract.
- `multiply_meets`, `multiply_transform_sound`. `orior_exact_multiply` meets the contract where the pool meets its work
  block. `orior_exact_multiply_transform` is `Sound`.
-/

namespace ExactTypes.Multiply

open ExactTypes.Limbs ExactTypes.Integer ExactTypes.Shift ExactTypes.Product ExactTypes.Karatsuba

/-- A rung gives the product of two magnitudes in as many limbs as the two sides have, or `none` where it cannot take
its workspace. The two sides have fewer than `bound` limbs together. -/
def Gives (bound : Nat) (rung : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32))) : Prop :=
  ∀ left right product, left.length + right.length < bound → rung left right = some product →
    product.length = left.length + right.length ∧ value product = value left * value right

/-- `limbs_product`: the product of `limbs_product_in`, or `none` where the pool cannot meet its workspace. -/
def ladder (threshold fuel : Nat) (met : Bool) (left right : List (BitVec 32)) : Option (List (BitVec 32)) :=
  if met = true then some (productIn threshold fuel left right) else none

/-- With a threshold of 4 or more, `limbs_product` gives each product. -/
theorem ladder_gives (bound : Nat) (hb : bound ≤ 2 ^ 64) (threshold : Nat) (h4 : 4 ≤ threshold) (fuel : Nat)
    (met : Bool) : Gives bound (ladder threshold fuel met) := by
  intro left right product hs h
  unfold ladder at h
  split at h
  · cases h
    exact productIn_value threshold h4 fuel left right (by omega)
  · cases h

/-- The rungs of `exact_multiply_by`. The transform comes first where the caller asks for it alone, or where the
shorter side has `transformLimbs` limbs or more. Where it does not give the product, and the caller does not ask for
the transform alone, `limbs_product` comes next. Long multiplication comes last. -/
def rungs (transformOnly : Bool) (transformLimbs : Nat)
    (transform ladder : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32)))
    (left right : List (BitVec 32)) : Option (List (BitVec 32)) :=
  match (if transformOnly = true ∨ transformLimbs ≤ min left.length right.length then transform left right
      else none) with
  | some wide => some wide
  | none => if transformOnly = true then none else some ((ladder left right).getD (longProduct left right))

/-- With a transform and a ladder that give each product, the rungs give each product. -/
theorem rungs_gives (bound : Nat) (hb : bound ≤ 2 ^ 64) (transformOnly : Bool) (transformLimbs : Nat)
    (transform ladder : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32)))
    (ht : Gives bound transform) (hl : Gives bound ladder) :
    Gives bound (rungs transformOnly transformLimbs transform ladder) := by
  intro left right product hs h
  unfold rungs at h
  generalize hf : (if transformOnly = true ∨ transformLimbs ≤ min left.length right.length then transform left right
    else none) = first at h
  cases first with
  | some wide =>
    cases h
    split at hf
    · exact ht left right product hs hf
    · cases hf
  | none =>
    simp only [] at h
    split at h
    · cases h
    · cases h
      cases hd : ladder left right with
      | none =>
        simp only [Option.getD_none]
        exact longProduct_value left right (by omega)
      | some wide =>
        simp only [Option.getD_some]
        exact hl left right wide hs hd

/-- Where the caller does not ask for the transform alone, the rungs always give the product. Where it does, they give
it where the transform always meets its workspace. -/
theorem rungs_some (transformOnly : Bool) (transformLimbs : Nat)
    (transform ladder : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32)))
    (h : transformOnly = false ∨ ∀ left right, (transform left right).isSome) :
    ∀ left right, (rungs transformOnly transformLimbs transform ladder left right).isSome := by
  intro left right
  unfold rungs
  generalize hf : (if transformOnly = true ∨ transformLimbs ≤ min left.length right.length then transform left right
    else none) = first
  cases first with
  | some wide => rfl
  | none =>
    simp only []
    cases transformOnly with
    | false => simp
    | true =>
      rcases h with h | h
      · cases h
      · simp at hf
        have := h left right
        simp [hf] at this

/-- A magnitude above 0 of `width` limbs has a used count above 0 and up to the width. Its used limbs hold all of it,
and it is at least `2 ^ (32 * (used - 1))`. -/
theorem used_bounds (limbs : List (BitVec 32)) (width : Nat) (hl : limbs.length = width) (hv : 0 < value limbs) :
    0 < usedAt limbs width ∧ usedAt limbs width ≤ width ∧
      value (limbs.take (usedAt limbs width)) = value limbs ∧
      (limbs.take (usedAt limbs width)).length = usedAt limbs width ∧
      2 ^ (32 * (usedAt limbs width - 1)) ≤ value limbs := by
  obtain ⟨u1, u2, u3⟩ := used_facts limbs width (by omega)
  rw [List.take_of_length_le (by omega)] at u2
  have pos : 0 < usedAt limbs width := by
    rcases Nat.eq_zero_or_pos (usedAt limbs width) with h | h
    · rw [h] at u2
      simp [value] at u2
      omega
    · exact h
  have top := u3 pos
  have tn : 1 ≤ (limbs.getD (usedAt limbs width - 1) 0).toNat := by
    rcases Nat.eq_zero_or_pos (limbs.getD (usedAt limbs width - 1) 0).toNat with h | h
    · exact absurd (BitVec.eq_of_toNat_eq (by rw [h]; rfl)) top
    · exact h
  have ts := value_take_succ limbs (usedAt limbs width - 1) (by omega)
  rw [show usedAt limbs width - 1 + 1 = usedAt limbs width by omega] at ts
  have m := Nat.mul_le_mul_left (2 ^ (32 * (usedAt limbs width - 1))) tn
  rw [Nat.mul_one] at m
  refine ⟨pos, u1, u2.symm, by rw [List.length_take]; omega, by omega⟩

/-- The sign of a product of two signs of -1 or 1: 1 where they are equal, and -1 where they are not. -/
theorem sign_product (sx sy : Int) (a b : Nat) (hx : sx = -1 ∨ sx = 1) (hy : sy = -1 ∨ sy = 1) :
    sx * (a : Int) * (sy * (b : Int)) = (if sx = sy then (1 : Int) else -1) * ((a * b : Nat) : Int) := by
  rw [Int.natCast_mul]
  rcases hx with rfl | rfl <;> rcases hy with rfl | rfl <;> simp <;> grind

/-- A product of a sign of -1 or 1 and a magnitude below `p` fits between `-p` and `p`. -/
theorem fits_of_lt (s : Int) (m p : Nat) (hs : s = -1 ∨ s = 1) (h : m < p) :
    -(p : Int) < s * (m : Int) ∧ s * (m : Int) < (p : Int) := by
  rcases hs with rfl | rfl <;> omega

/-- A product of a sign of -1 or 1 and a magnitude of at least `p` does not fit between `-p` and `p`. -/
theorem not_fits (s : Int) (m p : Nat) (hs : s = -1 ∨ s = 1) (h : p ≤ m) :
    ¬ (-(p : Int) < s * (m : Int) ∧ s * (m : Int) < (p : Int)) := by
  rcases hs with rfl | rfl <;> omega

/-- The contract without the clause that `ORIOR_EXACT_OK` comes where the product fits. The call gives
`ORIOR_EXACT_OK` and a `valid` integer that denotes the product, or `ORIOR_EXACT_WILL_NOT_FIT` and `result` as it
was. `ORIOR_EXACT_OK` comes only where the product fits. -/
def Sound (width : Nat) (product : Int) (result : Exact) (out : Status × Exact) : Prop :=
  ((out.1 = .ok ∧ out.2.valid width ∧ out.2.int = product) ∨ (out.1 = .willNotFit ∧ out.2 = result)) ∧
    (out.1 = .ok → -((2 ^ (32 * width) : Nat) : Int) < product ∧ product < ((2 ^ (32 * width) : Nat) : Int))

/-- An outcome that meets the contract is `Sound`. -/
theorem meets_sound (width : Nat) (product : Int) (result : Exact) (out : Status × Exact)
    (h : Meets width product result out) : Sound width product result out :=
  ⟨h.1, fun e => h.2.mp e⟩

/-- `ORIOR_EXACT_WILL_NOT_FIT` with `result` as it was is `Sound`. -/
theorem refused_sound (width : Nat) (product : Int) (result : Exact) :
    Sound width product result (.willNotFit, result) :=
  ⟨Or.inr ⟨rfl, rfl⟩, fun e => (nomatch e)⟩

/-- `exact_multiply_by` on two integers of `width` limbs. `wideMet` is whether the pool meets the work block of
`width + 1` limbs, and `rung` gives the product of the used limbs. The call writes the integer only after it has the
product. -/
def multiplyBy (width : Nat) (wideMet : Bool)
    (rung : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32))) (left right result : Exact) :
    Status × Exact :=
  if left.sign = 0 ∨ right.sign = 0 then (.ok, zero width)
  else if width + 1 < usedAt left.limb width + usedAt right.limb width then (.willNotFit, result)
  else if wideMet = false then (.willNotFit, result)
  else
    match rung (left.limb.take (usedAt left.limb width)) (right.limb.take (usedAt right.limb width)) with
    | none => (.willNotFit, result)
    | some wide =>
      if width < usedAt left.limb width + usedAt right.limb width ∧ wide.getD width 0 ≠ 0 then (.willNotFit, result)
      else
        (.ok, settle (wide.take (min (usedAt left.limb width + usedAt right.limb width) width) ++
          List.replicate (width - min (usedAt left.limb width + usedAt right.limb width) width) 0#32)
          (if left.sign = right.sign then 1 else -1))

/-- `exact_multiply_by` is `Sound`. Where the pool meets the work block and the rung gives each product, it meets the
contract with the product of the two integers. The rung gives the products of sides of `width + 1` limbs together
or fewer. -/
theorem multiply_spec (width : Nat) (wideMet : Bool)
    (rung : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32))) (hg : Gives (width + 2) rung)
    (x y result : Exact) (hx : x.valid width) (hy : y.valid width) :
    Sound width (x.int * y.int) result (multiplyBy width wideMet rung x y result) ∧
      (wideMet = true → (∀ left right, (rung left right).isSome) →
        Meets width (x.int * y.int) result (multiplyBy width wideMet rung x y result)) := by
  have pp := Nat.two_pow_pos (32 * width)
  unfold multiplyBy
  by_cases hz : x.sign = 0 ∨ y.sign = 0
  · simp only [hz, ↓reduceIte]
    have e : x.int * y.int = 0 := by rcases hz with h | h <;> simp [Exact.int, h]
    have m : Meets width (x.int * y.int) result (.ok, zero width) := by
      rw [e]
      exact meets_ok width 0 result _ 0 (by simp) (Or.inr (Or.inl rfl))
        ⟨fun _ => value_replicate width, fun _ => rfl⟩ (by simp) (by omega) (by omega)
    exact ⟨meets_sound _ _ _ _ m, fun _ _ => m⟩
  simp only [hz, ↓reduceIte]
  have cx := valid_cases width x hx
  have cy := valid_cases width y hy
  have hsx : x.sign = -1 ∨ x.sign = 1 := by omega
  have hsy : y.sign = -1 ∨ y.sign = 1 := by omega
  have hvx : 0 < value x.limb := by omega
  have hvy : 0 < value y.limb := by omega
  obtain ⟨ux0, uxw, uxv, uxl, uxlow⟩ := used_bounds x.limb width hx.1 hvx
  obtain ⟨uy0, uyw, uyv, uyl, uylow⟩ := used_bounds y.limb width hy.1 hvy
  have ie : x.int * y.int =
      (if x.sign = y.sign then (1 : Int) else -1) * ((value x.limb * value y.limb : Nat) : Int) := by
    unfold Exact.int
    exact sign_product x.sign y.sign _ _ hsx hsy
  rw [ie]
  generalize hs : (if x.sign = y.sign then (1 : Int) else -1) = s
  have hs' : s = -1 ∨ s = 1 := by
    rw [← hs]
    split
    · exact Or.inr rfl
    · exact Or.inl rfl
  by_cases big : width + 1 < usedAt x.limb width + usedAt y.limb width
  · simp only [big, ↓reduceIte]
    have lowb : 2 ^ (32 * width) ≤ value x.limb * value y.limb :=
      calc 2 ^ (32 * width) ≤ 2 ^ (32 * (usedAt x.limb width - 1)) * 2 ^ (32 * (usedAt y.limb width - 1)) := by
            rw [← Nat.pow_add]
            exact Nat.pow_le_pow_right (by decide) (by omega)
        _ ≤ value x.limb * value y.limb := Nat.mul_le_mul uxlow uylow
    have m := meets_fail width _ result (not_fits s _ _ hs' lowb)
    exact ⟨meets_sound _ _ _ _ m, fun _ _ => m⟩
  simp only [big, ↓reduceIte]
  by_cases wm : wideMet = false
  · simp only [wm, ↓reduceIte]
    exact ⟨refused_sound _ _ _, fun h => absurd h (by simp)⟩
  simp only [wm]
  have hgx := hg (x.limb.take (usedAt x.limb width)) (y.limb.take (usedAt y.limb width))
  cases hr : rung (x.limb.take (usedAt x.limb width)) (y.limb.take (usedAt y.limb width)) with
  | none =>
    refine ⟨refused_sound _ _ _, fun _ all => ?_⟩
    have := all (x.limb.take (usedAt x.limb width)) (y.limb.take (usedAt y.limb width))
    simp [hr] at this
  | some wide =>
    obtain ⟨wl, wv⟩ := hgx wide (by rw [uxl, uyl]; omega) hr
    rw [uxl, uyl] at wl
    rw [uxv, uyv] at wv
    simp only []
    by_cases top : width < usedAt x.limb width + usedAt y.limb width ∧ wide.getD width 0 ≠ 0
    · simp only [top, ne_eq, not_false_eq_true, and_self, ↓reduceIte]
      have ts := value_take_succ wide width (by omega)
      rw [List.take_of_length_le (by omega)] at ts
      have tn : 1 ≤ (wide.getD width 0).toNat := by
        rcases Nat.eq_zero_or_pos (wide.getD width 0).toNat with h | h
        · exact absurd (BitVec.eq_of_toNat_eq (by rw [h]; rfl)) top.2
        · exact h
      have mm := Nat.mul_le_mul_left (2 ^ (32 * width)) tn
      rw [Nat.mul_one] at mm
      have m := meets_fail width _ result (not_fits s (value x.limb * value y.limb) (2 ^ (32 * width)) hs' (by omega))
      exact ⟨meets_sound _ _ _ _ m, fun _ _ => m⟩
    simp only [top, ↓reduceIte]
    generalize hr' : min (usedAt x.limb width + usedAt y.limb width) width = r
    have rw' : r ≤ width ∧ r ≤ wide.length := by omega
    have wt : value (wide.take r) = value wide := by
      by_cases fit : usedAt x.limb width + usedAt y.limb width ≤ width
      · rw [List.take_of_length_le (by omega)]
      · have z : wide.getD width 0 = 0 := by
          by_cases g : wide.getD width 0 = 0
          · exact g
          · exact absurd ⟨by omega, g⟩ top
        have ts := value_take_succ wide width (by omega)
        rw [List.take_of_length_le (by omega), z] at ts
        rw [show r = width by omega]
        simp at ts
        omega
    have mlt : value x.limb * value y.limb < 2 ^ (32 * width) := by
      have := value_take_lt wide r (by omega)
      have up : 2 ^ (32 * r) ≤ 2 ^ (32 * width) := Nat.pow_le_pow_right (by decide) (by omega)
      omega
    rw [settle_eq]
    have hlen : (wide.take r ++ List.replicate (width - r) 0#32).length = width := by
      simp only [List.length_append, List.length_take, List.length_replicate]
      omega
    have vL : value (wide.take r ++ List.replicate (width - r) 0#32) = value x.limb * value y.limb := by
      rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero, wt, wv]
    have sp := settle_parts (wide.take r ++ List.replicate (width - r) 0#32) s hs'
    have fl := fits_of_lt s _ _ hs' mlt
    have m := meets_ok width _ result _ _ hlen sp.1 sp.2.1 (by rw [sp.2.2, vL]) fl.1 fl.2
    exact ⟨meets_sound _ _ _ _ m, fun _ _ => m⟩

/-- `orior_exact_multiply`: the transform from `transformLimbs` limbs on the shorter side, then `limbs_product`, then
long multiplication. Where the pool meets the work block, the call meets the contract with the product. It is
`Sound` in each case. The transform gives the products of sides of `width + 1` limbs together or fewer. -/
theorem multiply_meets (width : Nat) (hw : width + 1 < 2 ^ 64) (wideMet : Bool) (transformLimbs threshold fuel : Nat)
    (h4 : 4 ≤ threshold) (ladderMet : Bool)
    (transform : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32))) (ht : Gives (width + 2) transform)
    (x y result : Exact) (hx : x.valid width) (hy : y.valid width) :
    Sound width (x.int * y.int) result
        (multiplyBy width wideMet (rungs false transformLimbs transform (ladder threshold fuel ladderMet))
          x y result) ∧
      (wideMet = true → Meets width (x.int * y.int) result
        (multiplyBy width wideMet (rungs false transformLimbs transform (ladder threshold fuel ladderMet))
          x y result)) :=
  have s := multiply_spec width wideMet _
    (rungs_gives (width + 2) (by omega) false transformLimbs transform _ ht
      (ladder_gives (width + 2) (by omega) threshold h4 fuel ladderMet)) x y result hx hy
  ⟨s.1, fun w => s.2 w (rungs_some false transformLimbs transform _ (Or.inl rfl))⟩

/-- `orior_exact_multiply_transform`: the transform alone. The call is `Sound`. Where the pool meets the work block
and the transform always meets its workspace, it meets the contract with the product. The transform and the ladder
give the products of sides of `width + 1` limbs together or fewer. -/
theorem multiply_transform_sound (width : Nat) (hw : width + 1 < 2 ^ 64) (wideMet : Bool) (transformLimbs : Nat)
    (transform ladder : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32)))
    (ht : Gives (width + 2) transform) (hl : Gives (width + 2) ladder) (x y result : Exact) (hx : x.valid width)
    (hy : y.valid width) :
    Sound width (x.int * y.int) result
        (multiplyBy width wideMet (rungs true transformLimbs transform ladder) x y result) ∧
      (wideMet = true → (∀ left right, (transform left right).isSome) → Meets width (x.int * y.int) result
        (multiplyBy width wideMet (rungs true transformLimbs transform ladder) x y result)) :=
  have s := multiply_spec width wideMet _
    (rungs_gives (width + 2) (by omega) true transformLimbs transform ladder ht hl) x y result hx hy
  ⟨s.1, fun w all => s.2 w (rungs_some true transformLimbs transform ladder (Or.inr all))⟩

end ExactTypes.Multiply
