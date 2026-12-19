import ExactTypes.Gcd

/-!
# exact_types, the decimal reading

`orior_exact_scale_by_ten` multiplies by ten to a power, nine powers a step. `orior_exact_from_decimal` and
`orior_exact_from_measured` read a decimal text at a count of places. The text is spaces, a sign, digits, a point and
its digits, a bracketed uncertainty, and spaces. The two entries share one reading. Thus they take the same texts.

- `smallChain`, `smallChain_value`, `multiplySmall`, `Scaled`, `drop_zero`, `multiplySmall_spec`.
  `magnitude_multiply_small` gives the product by a limb, or a refusal where the product passes the width.
- `addRun`, `addRun_spec`, `addSmall`, `addSmall_spec`. `magnitude_add_small` gives the sum with a limb, or a
  refusal where the sum passes the width.
- `tenTo`, `tenTo_value`, `scaleTen`, `scaleTen_spec`. `magnitude_scale_by_ten` gives the magnitude times ten
  to the power, or a refusal.
- `scaleByTen`, `ScaleAnswers`, `settle_scaled`, `scaleByTen_spec`. `orior_exact_scale_by_ten` gives
  `ORIOR_EXACT_OK` and the scaled integer where it fits. Otherwise the value stays as it was.
- `spaceByte`, `digitByte`, `run_all`, `run_split`, `run_empty`, `run_empty_all`, `head_mem`. A run of
  `cellul.span` cuts the text at the first byte that its set does not hold.
- `Layout`, `signOf`, `pointOf`, `bracketOf`, `layout`, `Shaped`, `signOf_spec`, `pointOf_spec`,
  `bracketOf_spec`, `layout_shaped`, `signOf_eq`, `pointOf_eq`, `bracketOf_eq`, `space_not`, `digit_not`,
  `layout_of_shaped`, `layout_iff`. `decimal_layout` takes a text exactly where the text has the shape of the
  grammar, and it gives the parts of that shape.
- `digitsValue`, `fold_shift`, `digitsValue_append`, `digitsValue_lt`, `digitsValue_zeros`, `chunkWord`,
  `chunk_fold`, `chunkWord_value`. Nine digits or fewer fold in an `embed_u32` with no wrap.
- `accumulate`, `scaled_none`, `accumulate_spec`. `magnitude_accumulate_digits` gives the magnitude times ten to
  the count of digits, plus their integer. A refusal at a step is a refusal of the whole.
- `trim`, `trim_split`, `trim_digits`, `trim_value`, `decimalOf`, `decimalOf_eq`, `spreadOf`. The zeros at
  the end of the fraction are not places. The value is the digits at the places, and the uncertainty counts units
  of the last printed place.
- `ReadFits`, `readParts`, `readParts_spec`, `decimalRead`, `settle_valid`, `decimalRead_spec`.
  `decimal_read` gives the value and the uncertainty where they fit, and a refusal where they do not.
- `fromDecimal`, `fromMeasured`, `MeasuredAnswers`, `fromMeasured_spec`, `DecimalAnswers`, `fromDecimal_spec`.
  Each entry gives `ORIOR_EXACT_NOT_DECIMAL` off the grammar. On it, the entry gives `ORIOR_EXACT_OK` with the
  read where it fits and `ORIOR_EXACT_WILL_NOT_FIT` where it does not. Each refusal leaves the outputs as they were.
-/

namespace ExactTypes.Decimal

open ExactTypes.Limbs ExactTypes.Integer ExactTypes.Shift ExactTypes.Product ExactTypes.Karatsuba ExactTypes.Fermat
  ExactTypes.Transform ExactTypes.Divide ExactTypes.Gcd

/-! ## The small scaling -/

/-- The loop of `magnitude_multiply_small` over the used limbs: each limb times the factor, plus the carry. -/
def smallChain (factor : BitVec 64) : List (BitVec 32) → BitVec 64 → List (BitVec 32) × BitVec 64
  | limb :: rest, carry =>
    let total := limb.setWidth 64 * factor + carry
    let next := smallChain factor rest (total >>> 32)
    ((total &&& mask).setWidth 32 :: next.1, next.2)
  | [], carry => ([], carry)

/-- The loop with a factor and a carry below `2 ^ 32` writes the low limbs of the product. The carry out is below
`2 ^ 32` and holds the rest. -/
theorem smallChain_value (factor : BitVec 64) (hf : factor.toNat < 2 ^ 32) :
    ∀ (limbs : List (BitVec 32)) (carry : BitVec 64), carry.toNat < 2 ^ 32 →
      value (smallChain factor limbs carry).1 + 2 ^ (32 * limbs.length) * (smallChain factor limbs carry).2.toNat =
          value limbs * factor.toNat + carry.toNat ∧
        (smallChain factor limbs carry).1.length = limbs.length ∧ (smallChain factor limbs carry).2.toNat < 2 ^ 32 := by
  intro limbs
  induction limbs with
  | nil => intro carry hc; simp [smallChain, value, hc]
  | cons limb rest ih =>
    intro carry hc
    have lw := widen_value limb
    have ll := limb.isLt
    have pm := mul_value (limb.setWidth 64) factor (by rw [lw]; exact ll) hf
    rw [lw] at pm
    have pb : limb.toNat * factor.toNat ≤ (2 ^ 32 - 1) * (2 ^ 32 - 1) := Nat.mul_le_mul (by omega) (by omega)
    have tv := add_value (limb.setWidth 64 * factor) carry (by rw [pm]; rw [two_32] at *; rw [two_64]; omega)
    rw [pm] at tv
    simp only [smallChain]
    generalize limb.setWidth 64 * factor + carry = total at tv ⊢
    have cv : (total >>> 32).toNat = total.toNat / 2 ^ 32 := by
      rw [BitVec.toNat_ushiftRight, Nat.shiftRight_eq_div_pow]
    have cl : (total >>> 32).toNat < 2 ^ 32 := by
      rw [cv, tv]
      apply Nat.div_lt_of_lt_mul
      rw [two_32] at *
      omega
    obtain ⟨i1, i2, i3⟩ := ih (total >>> 32) cl
    refine ⟨?_, by simp [i2], i3⟩
    simp only [value, low_limb, List.length_cons]
    rw [cv, tv] at i1
    rw [tv, show 32 * (rest.length + 1) = 32 + 32 * rest.length by omega, Nat.pow_add, Nat.mul_assoc]
    have e1 : (limb.toNat + 2 ^ 32 * value rest) * factor.toNat =
        limb.toNat * factor.toNat + 2 ^ 32 * (value rest * factor.toNat) := by rw [Nat.add_mul, Nat.mul_assoc]
    rw [e1]
    have d := Nat.div_add_mod (limb.toNat * factor.toNat + carry.toNat) (2 ^ 32)
    generalize limb.toNat * factor.toNat = P at *
    generalize value rest * factor.toNat = R at *
    generalize 2 ^ (32 * rest.length) * (smallChain factor rest (total >>> 32)).2.toNat = Q at *
    rw [two_32] at *
    omega

/-- `magnitude_multiply_small`: the product over the used limbs. A carry out goes into the next limb, and a carry out
at the width is a refusal. A refusal gives nothing, as each caller discards the limbs on it. -/
def multiplySmall (width : Nat) (limbs : List (BitVec 32)) (used : Nat) (factor : BitVec 32) :
    Option (List (BitVec 32) × Nat) :=
  if (smallChain (factor.setWidth 64) (limbs.take used) 0#64).2 = 0#64 then
    some ((smallChain (factor.setWidth 64) (limbs.take used) 0#64).1 ++ limbs.drop used, used)
  else if used = width then none
  else
    some ((smallChain (factor.setWidth 64) (limbs.take used) 0#64).1 ++
        [(smallChain (factor.setWidth 64) (limbs.take used) 0#64).2.setWidth 32] ++ limbs.drop (used + 1), used + 1)

/-- What a small scaling gives: a refusal where the product reaches `2 ^ (32 * width)`. Otherwise it gives the product
in `width` limbs, with a count of used limbs at most the width that bounds it. -/
def Scaled (width product : Nat) : Option (List (BitVec 32) × Nat) → Prop
  | none => 2 ^ (32 * width) ≤ product
  | some out => value out.1 = product ∧ out.1.length = width ∧ out.2 ≤ width ∧ value out.1 < 2 ^ (32 * out.2)

/-- The limbs at or past a count that bounds the magnitude are 0. -/
theorem drop_zero (limbs : List (BitVec 32)) (used k : Nat) (hv : value limbs < 2 ^ (32 * used)) (hk : used ≤ k) :
    value (limbs.drop k) = 0 := by
  rw [value_drop]
  exact Nat.div_eq_of_lt (Nat.lt_of_lt_of_le hv (Nat.pow_le_pow_right (by decide) (by omega)))

/-- `magnitude_multiply_small` gives the product, or a refusal where the product passes the width. -/
theorem multiplySmall_spec (width : Nat) (limbs : List (BitVec 32)) (used : Nat) (factor : BitVec 32)
    (hl : limbs.length = width) (hu : used ≤ width) (hv : value limbs < 2 ^ (32 * used)) :
    Scaled width (value limbs * factor.toNat) (multiplySmall width limbs used factor) := by
  have tv : value (limbs.take used) = value limbs := by
    rw [value_take_mod limbs used (by omega), Nat.mod_eq_of_lt hv]
  have tl : (limbs.take used).length = used := by rw [List.length_take]; omega
  obtain ⟨s1, s2, s3⟩ := smallChain_value (factor.setWidth 64) (by rw [widen_value]; exact factor.isLt)
    (limbs.take used) 0#64 (by decide)
  rw [tl, tv, widen_value] at s1
  rw [tl] at s2
  unfold multiplySmall
  generalize smallChain (factor.setWidth 64) (limbs.take used) 0#64 = r at s1 s2 s3
  simp only [BitVec.toNat_ofNat, Nat.zero_mod, Nat.add_zero] at s1
  have rl := value_lt r.1
  rw [s2] at rl
  by_cases c0 : r.2 = 0#64
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c0)]
    have cz : r.2.toNat = 0 := by rw [c0]; rfl
    rw [cz, Nat.mul_zero, Nat.add_zero] at s1
    simp only [Scaled]
    refine ⟨?_, by simp [s2]; omega, hu, ?_⟩
    · rw [value_append, drop_zero limbs used used hv (Nat.le_refl _), Nat.mul_zero, Nat.add_zero, s1]
    · rw [value_append, drop_zero limbs used used hv (Nat.le_refl _), Nat.mul_zero, Nat.add_zero]
      exact rl
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c0)]
    have cp : 0 < r.2.toNat := by
      have : r.2.toNat ≠ 0 := fun e => c0 (BitVec.eq_of_toNat_eq (by rw [e]; rfl))
      omega
    by_cases uw : used = width
    · rw [ite_eq_left_of_eq_true _ _ (eq_true uw)]
      simp only [Scaled]
      rw [← s1, ← uw]
      have : 2 ^ (32 * used) ≤ 2 ^ (32 * used) * r.2.toNat := Nat.le_mul_of_pos_right _ cp
      omega
    · rw [ite_eq_right_of_eq_false _ _ (eq_false uw)]
      simp only [Scaled]
      have nv := narrow_value r.2 s3
      have top : value (r.1 ++ [r.2.setWidth 32]) = value r.1 + 2 ^ (32 * used) * r.2.toNat := by
        rw [value_append, s2]
        simp [value, nv]
      have tl2 : (r.1 ++ [r.2.setWidth 32]).length = used + 1 := by simp [s2]
      refine ⟨?_, by simp [s2]; omega, by omega, ?_⟩
      · rw [value_append, drop_zero limbs used (used + 1) hv (by omega), Nat.mul_zero, Nat.add_zero, top, s1]
      · rw [value_append, drop_zero limbs used (used + 1) hv (by omega), Nat.mul_zero, Nat.add_zero]
        have := value_lt (r.1 ++ [r.2.setWidth 32])
        rwa [tl2] at this

/-- The loop of `magnitude_add_small`: while the carry is not 0, each limb takes the carry. It gives the limbs, the
carry out and the count of steps. -/
def addRun : List (BitVec 32) → BitVec 64 → List (BitVec 32) × BitVec 64 × Nat
  | limb :: rest, carry =>
    if carry ≠ 0#64 then
      let total := limb.setWidth 64 + carry
      let next := addRun rest (total >>> 32)
      ((total &&& mask).setWidth 32 :: next.1, next.2.1, next.2.2 + 1)
    else (limb :: rest, carry, 0)
  | [], carry => ([], carry, 0)

/-- The loop with a carry below `2 ^ 32` gives the sum, and leaves the limbs past its steps as they were. A carry out
that is not 0 comes only after a step on each limb. -/
theorem addRun_spec : ∀ (limbs : List (BitVec 32)) (carry : BitVec 64), carry.toNat < 2 ^ 32 →
    (addRun limbs carry).1.length = limbs.length ∧ (addRun limbs carry).2.2 ≤ limbs.length ∧
      (addRun limbs carry).1.drop (addRun limbs carry).2.2 = limbs.drop (addRun limbs carry).2.2 ∧
      value (addRun limbs carry).1 + 2 ^ (32 * limbs.length) * (addRun limbs carry).2.1.toNat =
        value limbs + carry.toNat ∧
      ((addRun limbs carry).2.1 ≠ 0#64 → (addRun limbs carry).2.2 = limbs.length) := by
  intro limbs
  induction limbs with
  | nil => intro carry _; simp [addRun, value]
  | cons limb rest ih =>
    intro carry hc
    by_cases c0 : carry = 0#64
    · subst c0
      simp [addRun]
    · simp only [addRun, ne_eq, c0, not_false_eq_true, ↓reduceIte]
      have lw := widen_value limb
      have ll := limb.isLt
      have tv := add_value (limb.setWidth 64) carry (by rw [lw]; rw [two_32] at *; rw [two_64]; omega)
      rw [lw] at tv
      generalize limb.setWidth 64 + carry = total at tv ⊢
      have cv : (total >>> 32).toNat = total.toNat / 2 ^ 32 := by
        rw [BitVec.toNat_ushiftRight, Nat.shiftRight_eq_div_pow]
      have cl : (total >>> 32).toNat < 2 ^ 32 := by
        rw [cv, tv]
        apply Nat.div_lt_of_lt_mul
        rw [two_32] at *
        omega
      obtain ⟨i1, i2, i3, i4, i5⟩ := ih (total >>> 32) cl
      refine ⟨by simp [i1], by simp; omega, by simpa using i3, ?_, fun h => by simp [i5 h]⟩
      simp only [value, low_limb, List.length_cons]
      rw [cv, tv] at i4
      rw [tv, show 32 * (rest.length + 1) = 32 + 32 * rest.length by omega, Nat.pow_add, Nat.mul_assoc]
      have d := Nat.div_add_mod (limb.toNat + carry.toNat) (2 ^ 32)
      generalize 2 ^ (32 * rest.length) * (addRun rest (total >>> 32)).2.1.toNat = Q at *
      rw [two_32] at *
      omega

/-- `magnitude_add_small`: the sum over the width, with the used count raised to the steps of the carry. A carry
off the top limb is a refusal. -/
def addSmall (width : Nat) (limbs : List (BitVec 32)) (used : Nat) (added : BitVec 32) :
    Option (List (BitVec 32) × Nat) :=
  if (addRun (limbs.take width) (added.setWidth 64)).2.1 ≠ 0#64 then none
  else
    some ((addRun (limbs.take width) (added.setWidth 64)).1 ++ limbs.drop width,
      max used (addRun (limbs.take width) (added.setWidth 64)).2.2)

/-- `magnitude_add_small` gives the sum, or a refusal where the sum passes the width. -/
theorem addSmall_spec (width : Nat) (limbs : List (BitVec 32)) (used : Nat) (added : BitVec 32)
    (hl : limbs.length = width) (hu : used ≤ width) (hv : value limbs < 2 ^ (32 * used)) :
    Scaled width (value limbs + added.toNat) (addSmall width limbs used added) := by
  unfold addSmall
  rw [List.take_of_length_le (by omega), List.drop_of_length_le (by omega), List.append_nil]
  obtain ⟨a1, a2, a3, a4, a5⟩ := addRun_spec limbs (added.setWidth 64) (by rw [widen_value]; exact added.isLt)
  rw [widen_value, hl] at a4
  rw [hl] at a1 a2 a5
  generalize addRun limbs (added.setWidth 64) = r at a1 a2 a3 a4 a5
  obtain ⟨L, c, k⟩ := r
  simp only at a1 a2 a3 a4 a5 ⊢
  by_cases c0 : c ≠ 0#64
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c0)]
    simp only [Scaled]
    have cp : 0 < c.toNat := by
      have : c.toNat ≠ 0 := fun e => c0 (BitVec.eq_of_toNat_eq (by rw [e]; rfl))
      omega
    have : 2 ^ (32 * width) ≤ 2 ^ (32 * width) * c.toNat := Nat.le_mul_of_pos_right _ cp
    omega
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c0)]
    have cz : c.toNat = 0 := by
      have : c = 0#64 := by simpa using c0
      rw [this]
      rfl
    rw [cz, Nat.mul_zero, Nat.add_zero] at a4
    simp only [Scaled]
    refine ⟨a4, a1, by omega, ?_⟩
    have split : value L = value (L.take k) + 2 ^ (32 * k) * value (limbs.drop k) := by
      rw [value_cut' L k, a3]
    have tk := value_lt (L.take k)
    rw [List.length_take, show min k L.length = k by omega] at tk
    by_cases ku : used ≤ k
    · rw [split, drop_zero limbs used k hv ku, Nat.mul_zero, Nat.add_zero, show max used k = k by omega]
      exact tk
    · have dl : value (limbs.drop k) < 2 ^ (32 * (used - k)) := by
        rw [value_drop]
        apply Nat.div_lt_of_lt_mul
        rw [← Nat.pow_add, show 32 * k + 32 * (used - k) = 32 * used by omega]
        exact hv
      have m : 2 ^ (32 * k) * (value (limbs.drop k) + 1) ≤ 2 ^ (32 * k) * 2 ^ (32 * (used - k)) :=
        Nat.mul_le_mul_left _ dl
      rw [← Nat.pow_add, show 32 * k + 32 * (used - k) = 32 * used by omega, Nat.mul_add, Nat.mul_one] at m
      rw [split, show max used k = used by omega]
      omega

/-- Ten to a power of at most nine, as one limb: `TEN_TO`. -/
def tenTo (step : Nat) : BitVec 32 := BitVec.ofNat 32 (10 ^ step)

/-- A limb holds each power of ten up to `10 ^ 9`. -/
theorem tenTo_value (step : Nat) (h : step ≤ 9) : (tenTo step).toNat = 10 ^ step := by
  unfold tenTo
  rw [BitVec.toNat_ofNat]
  apply Nat.mod_eq_of_lt
  exact Nat.lt_of_le_of_lt (Nat.pow_le_pow_right (by decide) h) (by decide)

/-- `magnitude_scale_by_ten`: nine powers of ten at a time, then the rest. -/
def scaleTen (width : Nat) : Nat → List (BitVec 32) → Nat → Nat → Option (List (BitVec 32) × Nat)
  | 0, limbs, used, _ => some (limbs, used)
  | fuel + 1, limbs, used, power =>
    if 0 < power then
      match multiplySmall width limbs used (tenTo (min power 9)) with
      | none => none
      | some next => scaleTen width fuel next.1 next.2 (power - min power 9)
    else some (limbs, used)

/-- `magnitude_scale_by_ten` with fuel past the power gives the magnitude times ten to the power, or a refusal where
that passes the width. -/
theorem scaleTen_spec (width : Nat) : ∀ (fuel : Nat) (limbs : List (BitVec 32)) (used power : Nat),
    limbs.length = width → used ≤ width → value limbs < 2 ^ (32 * used) → power ≤ fuel →
      Scaled width (value limbs * 10 ^ power) (scaleTen width fuel limbs used power) := by
  intro fuel
  induction fuel with
  | zero =>
    intro limbs used power hl hu hv hp
    have p0 : power = 0 := by omega
    subst p0
    simp only [scaleTen, Scaled, Nat.pow_zero, Nat.mul_one]
    exact ⟨trivial, hl, hu, hv⟩
  | succ fuel ih =>
    intro limbs used power hl hu hv hp
    unfold scaleTen
    by_cases p0 : 0 < power
    · rw [ite_eq_left_of_eq_true _ _ (eq_true p0)]
      have ms := multiplySmall_spec width limbs used (tenTo (min power 9)) hl hu hv
      rw [tenTo_value _ (by omega)] at ms
      have grow : value limbs * 10 ^ min power 9 ≤ value limbs * 10 ^ power :=
        Nat.mul_le_mul_left _ (Nat.pow_le_pow_right (by decide) (by omega))
      cases h : multiplySmall width limbs used (tenTo (min power 9)) with
      | none =>
        rw [h] at ms
        simp only [Scaled] at ms ⊢
        omega
      | some next =>
        rw [h] at ms
        simp only [Scaled] at ms
        obtain ⟨m1, m2, m3, m4⟩ := ms
        have r := ih next.1 next.2 (power - min power 9) m2 m3 m4 (by omega)
        rw [m1, Nat.mul_assoc, ← Nat.pow_add, show min power 9 + (power - min power 9) = power by omega] at r
        exact r
    · rw [ite_eq_right_of_eq_false _ _ (eq_false p0)]
      have p : power = 0 := by omega
      subst p
      simp only [Scaled, Nat.pow_zero, Nat.mul_one]
      exact ⟨trivial, hl, hu, hv⟩

/-- `orior_exact_scale_by_ten`: the scaling on a copy, which the value takes only where it fits. -/
def scaleByTen (width : Nat) (scratchMet : Bool) (x : Exact) (power : Nat) : Status × Exact :=
  if scratchMet = false then (.willNotFit, x)
  else
    match scaleTen width power x.limb (usedAt x.limb width) power with
    | some out => (.ok, settle out.1 x.sign)
    | none => (.willNotFit, x)

/-- The outcomes that `orior_exact_scale_by_ten` allows. Where the pool meets the scratch and the product fits the
width, the call gives `ORIOR_EXACT_OK` and a `valid` product. Otherwise it gives `ORIOR_EXACT_WILL_NOT_FIT` and the
value as it was. -/
def ScaleAnswers (width : Nat) (scratchMet : Bool) (x : Exact) (power : Nat) (out : Status × Exact) : Prop :=
  (scratchMet = true ∧ value x.limb * 10 ^ power < 2 ^ (32 * width) →
      out.1 = .ok ∧ out.2.valid width ∧ out.2.int = x.int * 10 ^ power) ∧
    (¬(scratchMet = true ∧ value x.limb * 10 ^ power < 2 ^ (32 * width)) → out = (.willNotFit, x))

/-- A settle of a product of a `valid` integer with the sign of that integer gives the integer times the factor. -/
theorem settle_scaled (width : Nat) (x : Exact) (hx : x.valid width) (limbs : List (BitVec 32)) (k : Nat)
    (hl : limbs.length = width) (hv : value limbs = value x.limb * k) :
    (settle limbs x.sign).valid width ∧ (settle limbs x.sign).int = x.int * k := by
  rw [settle_eq]
  refine ⟨⟨hl, ?_, ?_⟩, ?_⟩
  · by_cases z : value limbs = 0
    · simp [z]
    · simp only [z, ↓reduceIte]
      exact hx.2.1
  · by_cases z : value limbs = 0
    · simp [z]
    · simp only [z, ↓reduceIte, iff_false]
      intro s
      have := hx.2.2.mp s
      rw [this, Nat.zero_mul] at hv
      exact z hv
  · unfold Exact.int
    by_cases z : value limbs = 0
    · simp only [z, ↓reduceIte, Int.zero_mul]
      rw [hv] at z
      rcases Nat.mul_eq_zero.mp z with e | e
      · simp [e]
      · simp [e]
    · rw [ite_eq_right_of_eq_false _ _ (eq_false z), hv]
      push_cast
      rw [Int.mul_assoc]

/-- `orior_exact_scale_by_ten` gives the outcomes that it allows. -/
theorem scaleByTen_spec (width : Nat) (scratchMet : Bool) (x : Exact) (power : Nat) (hx : x.valid width) :
    ScaleAnswers width scratchMet x power (scaleByTen width scratchMet x power) := by
  have uf := (used_facts x.limb width (Nat.le_of_eq hx.1.symm)).1
  have st := scaleTen_spec width power x.limb (usedAt x.limb width) power hx.1 uf
    (used_value x.limb width hx.1) (Nat.le_refl _)
  unfold scaleByTen
  by_cases m : scratchMet = false
  · rw [ite_eq_left_of_eq_true _ _ (eq_true m)]
    refine ⟨fun h => absurd h.1 (by simp [m]), fun _ => rfl⟩
  · rw [ite_eq_right_of_eq_false _ _ (eq_false m)]
    have mt : scratchMet = true := by simpa using m
    cases h : scaleTen width power x.limb (usedAt x.limb width) power with
    | none =>
      rw [h] at st
      simp only [Scaled] at st
      refine ⟨fun c => absurd c.2 (by omega), fun _ => rfl⟩
    | some out =>
      rw [h] at st
      simp only [Scaled] at st
      obtain ⟨o1, o2, o3, o4⟩ := st
      have fit : value x.limb * 10 ^ power < 2 ^ (32 * width) := by
        rw [← o1]
        exact Nat.lt_of_lt_of_le o4 (Nat.pow_le_pow_right (by decide) (by omega))
      obtain ⟨v1, v2⟩ := settle_scaled width x hx out.1 (10 ^ power) o2 o1
      refine ⟨fun _ => ⟨rfl, v1, ?_⟩, fun c => absurd ⟨mt, fit⟩ c⟩
      rw [v2]
      push_cast
      rfl

/-! ## The grammar -/

/-- A byte of `DECIMAL_SPACES`: a space, a tab, a carriage return or a line feed. -/
def spaceByte (b : Nat) : Bool := decide (b = 32 ∨ b = 9 ∨ b = 13 ∨ b = 10)

/-- A byte of `DECIMAL_DIGITS`, from `'0'` to `'9'`. -/
def digitByte (b : Nat) : Bool := decide (48 ≤ b ∧ b ≤ 57)

/-- Each byte of a run holds the test of the run. -/
theorem run_all (p : Nat → Bool) : ∀ (l : List Nat), ∀ a ∈ l.takeWhile p, p a = true := by
  intro l
  induction l with
  | nil => simp
  | cons b rest ih =>
    intro a h
    by_cases pb : p b = true
    · rw [List.takeWhile_cons_of_pos pb] at h
      rcases List.mem_cons.mp h with e | e
      · rw [e]
        exact pb
      · exact ih a e
    · rw [List.takeWhile_cons_of_neg pb] at h
      simp at h

/-- A text that starts with a run and goes on with a byte that the test refuses cuts at the end of the run. -/
theorem run_split (p : Nat → Bool) (l rest : List Nat) (h1 : ∀ a ∈ l, p a = true)
    (h2 : ∀ b, rest.head? = some b → p b = false) : (l ++ rest).takeWhile p = l ∧ (l ++ rest).dropWhile p = rest := by
  rw [List.takeWhile_append_of_pos h1, List.dropWhile_append_of_pos h1]
  cases rest with
  | nil => simp
  | cons b r =>
    have e := h2 b rfl
    simp [List.takeWhile_cons_of_neg, List.dropWhile_cons_of_neg, e]

/-- A text whose bytes all hold the test leaves nothing past its run. -/
theorem run_empty (p : Nat → Bool) (l : List Nat) (h : ∀ a ∈ l, p a = true) : l.dropWhile p = [] := by
  have := (run_split p l [] h (by simp)).2
  rwa [List.append_nil] at this

/-- A text that leaves nothing past its run holds the test on each byte. -/
theorem run_empty_all (p : Nat → Bool) (l : List Nat) (h : l.dropWhile p = []) : ∀ a ∈ l, p a = true := by
  have w := List.takeWhile_append_dropWhile (p := p) (l := l)
  rw [h, List.append_nil] at w
  rw [← w]
  exact run_all p l

/-- The first byte of a list is in the list. -/
theorem head_mem (l : List Nat) (b : Nat) (h : l.head? = some b) : b ∈ l := by
  cases l with
  | nil => simp at h
  | cons c rest =>
    simp at h
    rw [h]
    exact List.mem_cons_self

/-- Where each part of a decimal text sits: `DecimalLayout`. `decimal_run` counts the bytes from a place that its set
holds, with `cellul.span`. A terminator ends that count too, and no set holds the 0 byte. The model thus cuts the rest
of the text at the count. `takeWhile` gives the run, and `dropWhile` gives the text past it. Each range of the C is a
part here, and an empty range is an empty part. -/
structure Layout where
  sign : Int
  integer : List Nat
  fraction : List Nat
  uncertainty : List Nat
  carried : Bool

/-- The sign of `decimal_layout`: a `'+'` or a `'-'` at the place, or no sign. -/
def signOf : List Nat → Int × List Nat
  | b :: rest => if b = 43 then (1, rest) else if b = 45 then (-1, rest) else (1, b :: rest)
  | [] => (1, [])

/-- The point of `decimal_layout`: a `'.'` and the run of digits past it, or no point. -/
def pointOf : List Nat → List Nat × List Nat
  | b :: rest => if b = 46 then (rest.takeWhile digitByte, rest.dropWhile digitByte) else ([], b :: rest)
  | [] => ([], [])

/-- The brackets of `decimal_layout`: a `'('`, a run of digits that is not empty and a `')'`, or no brackets. A `'('`
with no such run and `')'` is a refusal. -/
def bracketOf : List Nat → Option (List Nat × Bool × List Nat)
  | b :: rest =>
    if b = 40 then
      match rest.dropWhile digitByte with
      | c :: after =>
        if rest.takeWhile digitByte ≠ [] ∧ c = 41 then some (rest.takeWhile digitByte, true, after) else none
      | [] => none
    else some ([], false, b :: rest)
  | [] => some ([], false, [])

/-- `decimal_layout`: the spaces, the sign, the digits, the point and its digits, the brackets, and the spaces. A text
with no digit before or after the point, a bad bracket, or a byte past the last spaces is a refusal. -/
def layout (text : List Nat) : Option Layout :=
  let signed := signOf (text.dropWhile spaceByte)
  let integer := signed.2.takeWhile digitByte
  let pointed := pointOf (signed.2.dropWhile digitByte)
  if integer = [] ∧ pointed.1 = [] then none
  else
    match bracketOf pointed.2 with
    | none => none
    | some b =>
      if b.2.2.dropWhile spaceByte = [] then some ⟨signed.1, integer, pointed.1, b.1, b.2.1⟩ else none

/-- The grammar that `orior_exact_from_decimal` documents. The text is spaces, a sign or none, and the digits. Then
come a point with its digits or none, a bracketed run of digits or none, and spaces. There is a digit before or after
the point. -/
def Shaped (text : List Nat) (L : Layout) : Prop :=
  ∃ lead signText point bracket trail : List Nat,
    text = lead ++ (signText ++ (L.integer ++ (point ++ (L.fraction ++ (bracket ++ trail))))) ∧
      (∀ b ∈ lead, spaceByte b = true) ∧ (∀ b ∈ trail, spaceByte b = true) ∧
      ((signText = [] ∧ L.sign = 1) ∨ (signText = [43] ∧ L.sign = 1) ∨ (signText = [45] ∧ L.sign = -1)) ∧
      (∀ b ∈ L.integer, digitByte b = true) ∧ (∀ b ∈ L.fraction, digitByte b = true) ∧
      (∀ b ∈ L.uncertainty, digitByte b = true) ∧ ((point = [] ∧ L.fraction = []) ∨ point = [46]) ∧
      (L.integer ≠ [] ∨ L.fraction ≠ []) ∧
      ((bracket = [] ∧ L.carried = false ∧ L.uncertainty = []) ∨
        (bracket = 40 :: (L.uncertainty ++ [41]) ∧ L.carried = true ∧ L.uncertainty ≠ []))

/-- The sign cuts off no byte, a `'+'` or a `'-'`. -/
theorem signOf_spec (r : List Nat) : ∃ st, r = st ++ (signOf r).2 ∧
    ((st = [] ∧ (signOf r).1 = 1) ∨ (st = [43] ∧ (signOf r).1 = 1) ∨ (st = [45] ∧ (signOf r).1 = -1)) := by
  cases r with
  | nil => exact ⟨[], by simp [signOf]⟩
  | cons b rest =>
    by_cases h1 : b = 43
    · subst h1
      exact ⟨[43], by simp [signOf]⟩
    · by_cases h2 : b = 45
      · subst h2
        exact ⟨[45], by simp [signOf]⟩
      · exact ⟨[], by simp [signOf, h1, h2]⟩

/-- The point cuts off no byte or a `'.'`, and then a run of digits. A text with no point has no digits after one. -/
theorem pointOf_spec (r : List Nat) : ∃ pt, r = pt ++ ((pointOf r).1 ++ (pointOf r).2) ∧
    (∀ a ∈ (pointOf r).1, digitByte a = true) ∧ ((pt = [] ∧ (pointOf r).1 = []) ∨ pt = [46]) := by
  cases r with
  | nil => exact ⟨[], by simp [pointOf]⟩
  | cons b rest =>
    by_cases h : b = 46
    · subst h
      refine ⟨[46], by simp [pointOf], ?_, Or.inr rfl⟩
      intro a ha
      simp only [pointOf, ↓reduceIte] at ha
      exact run_all digitByte rest a ha
    · exact ⟨[], by simp [pointOf, h]⟩

/-- Brackets that the layout takes cut off no byte, or a `'('`, a run of digits that is not empty and a `')'`. -/
theorem bracketOf_spec (r : List Nat) (b : List Nat × Bool × List Nat) (h : bracketOf r = some b) :
    ∃ br, r = br ++ b.2.2 ∧ (∀ a ∈ b.1, digitByte a = true) ∧
      ((br = [] ∧ b.2.1 = false ∧ b.1 = []) ∨ (br = 40 :: (b.1 ++ [41]) ∧ b.2.1 = true ∧ b.1 ≠ [])) := by
  cases r with
  | nil =>
    simp only [bracketOf, Option.some.injEq] at h
    subst h
    exact ⟨[], by simp⟩
  | cons c rest =>
    by_cases h40 : c = 40
    · subst h40
      simp only [bracketOf, ↓reduceIte] at h
      have whole := List.takeWhile_append_dropWhile (p := digitByte) (l := rest)
      generalize rest.dropWhile digitByte = d at h whole
      cases d with
      | nil => simp at h
      | cons e after =>
        simp only at h
        by_cases cond : rest.takeWhile digitByte ≠ [] ∧ e = 41
        · rw [ite_eq_left_of_eq_true _ _ (eq_true cond), Option.some.injEq] at h
          subst h
          obtain ⟨c1, c2⟩ := cond
          subst c2
          refine ⟨40 :: (rest.takeWhile digitByte ++ [41]), ?_, run_all digitByte rest, Or.inr ⟨rfl, rfl, c1⟩⟩
          simp only [List.cons_append, List.append_assoc, List.cons.injEq, true_and]
          exact whole.symm
        · rw [ite_eq_right_of_eq_false _ _ (eq_false cond)] at h
          cases h
    · simp only [bracketOf, h40, ↓reduceIte, Option.some.injEq] at h
      subst h
      exact ⟨[], by simp⟩

/-- Each text that `decimal_layout` takes has the shape of the grammar, with the parts that the layout gives. -/
theorem layout_shaped (text : List Nat) (L : Layout) (h : layout text = some L) : Shaped text L := by
  unfold layout at h
  dsimp only at h
  obtain ⟨st, hs1, hs2⟩ := signOf_spec (text.dropWhile spaceByte)
  generalize signOf (text.dropWhile spaceByte) = signed at h hs1 hs2
  obtain ⟨pt, hp1, hp2, hp3⟩ := pointOf_spec (signed.2.dropWhile digitByte)
  generalize pointOf (signed.2.dropWhile digitByte) = pointed at h hp1 hp2 hp3
  by_cases e : signed.2.takeWhile digitByte = [] ∧ pointed.1 = []
  · rw [ite_eq_left_of_eq_true _ _ (eq_true e)] at h
    cases h
  · rw [ite_eq_right_of_eq_false _ _ (eq_false e)] at h
    cases hb : bracketOf pointed.2 with
    | none =>
      rw [hb] at h
      cases h
    | some b =>
      rw [hb] at h
      simp only at h
      obtain ⟨br, hb1, hb2, hb3⟩ := bracketOf_spec pointed.2 b hb
      by_cases t : b.2.2.dropWhile spaceByte = []
      · rw [ite_eq_left_of_eq_true _ _ (eq_true t), Option.some.injEq] at h
        subst h
        refine ⟨text.takeWhile spaceByte, st, pt, br, b.2.2, ?_, run_all spaceByte text,
          run_empty_all spaceByte _ t, hs2, run_all digitByte _, hp2, hb2, hp3, ?_, hb3⟩
        · dsimp only
          rw [← hb1, ← hp1, List.takeWhile_append_dropWhile, ← hs1, List.takeWhile_append_dropWhile]
        · dsimp only
          by_cases a : signed.2.takeWhile digitByte = []
          · exact Or.inr (fun c => e ⟨a, c⟩)
          · exact Or.inl a
      · rw [ite_eq_right_of_eq_false _ _ (eq_false t)] at h
        cases h

/-- With no sign text, the sign is 1 and the text stays. With a `'+'` or a `'-'`, the sign cuts it off. -/
theorem signOf_eq (st r : List Nat) (sign : Int)
    (hs : (st = [] ∧ sign = 1) ∨ (st = [43] ∧ sign = 1) ∨ (st = [45] ∧ sign = -1))
    (hr : st = [] → ∀ b, r.head? = some b → b ≠ 43 ∧ b ≠ 45) : signOf (st ++ r) = (sign, r) := by
  rcases hs with ⟨rfl, rfl⟩ | ⟨rfl, rfl⟩ | ⟨rfl, rfl⟩
  · cases r with
    | nil => rfl
    | cons b rest =>
      obtain ⟨n1, n2⟩ := hr rfl b rfl
      simp [signOf, n1, n2]
  · simp [signOf]
  · simp [signOf]

/-- The point and its digits cut off as the grammar gives them. The text past them must not go on with a digit or a
point. -/
theorem pointOf_eq (pt f r : List Nat) (hpt : (pt = [] ∧ f = []) ∨ pt = [46]) (hf : ∀ a ∈ f, digitByte a = true)
    (hr : ∀ b, r.head? = some b → digitByte b = false ∧ b ≠ 46) : pointOf (pt ++ (f ++ r)) = (f, r) := by
  rcases hpt with ⟨rfl, rfl⟩ | rfl
  · cases r with
    | nil => rfl
    | cons b rest =>
      have n := (hr b rfl).2
      simp [pointOf, n]
  · obtain ⟨s1, s2⟩ := run_split digitByte f r hf (fun b e => (hr b e).1)
    simp [pointOf, s1, s2]

/-- The brackets cut off as the grammar gives them, where the spaces past them do not start with `'('`. -/
theorem bracketOf_eq (br trail u : List Nat) (carried : Bool)
    (hbr : (br = [] ∧ carried = false ∧ u = []) ∨ (br = 40 :: (u ++ [41]) ∧ carried = true ∧ u ≠ []))
    (hu : ∀ a ∈ u, digitByte a = true) (ht : ∀ b, trail.head? = some b → spaceByte b = true) :
    bracketOf (br ++ trail) = some (u, carried, trail) := by
  rcases hbr with ⟨rfl, rfl, rfl⟩ | ⟨rfl, rfl, hne⟩
  · cases trail with
    | nil => rfl
    | cons b rest =>
      have s := ht b rfl
      have n : b ≠ 40 := by
        intro e
        rw [e] at s
        simp [spaceByte] at s
      simp [bracketOf, n]
  · obtain ⟨s1, s2⟩ := run_split digitByte u (41 :: trail) hu (fun b e => by simp at e; rw [← e]; decide)
    simp only [List.cons_append, List.append_assoc, List.nil_append, bracketOf, ↓reduceIte]
    rw [s2]
    simp [s1, hne]

/-- A space is not a digit, a sign, a point or a bracket. -/
theorem space_not (b : Nat) (h : spaceByte b = true) :
    digitByte b = false ∧ b ≠ 43 ∧ b ≠ 45 ∧ b ≠ 46 ∧ b ≠ 40 := by
  simp only [spaceByte, decide_eq_true_eq] at h
  simp only [digitByte, decide_eq_false_iff_not]
  omega

/-- A digit is not a space, a sign or a point. -/
theorem digit_not (b : Nat) (h : digitByte b = true) : spaceByte b = false ∧ b ≠ 43 ∧ b ≠ 45 ∧ b ≠ 46 := by
  simp only [digitByte, decide_eq_true_eq] at h
  simp only [spaceByte, decide_eq_false_iff_not]
  omega

/-- `decimal_layout` takes each text of the grammar, and gives the parts of it. -/
theorem layout_of_shaped (text : List Nat) (L : Layout) (h : Shaped text L) : layout text = some L := by
  obtain ⟨lead, st, pt, br, trail, ht, hlead, htrail, hsign, hi, hf, hu, hpt, hne, hbr⟩ := h
  subst ht
  have th : ∀ b, trail.head? = some b → spaceByte b = true := fun b e => htrail b (head_mem trail b e)
  -- The text past the fraction starts with a bracket or a space, or is empty.
  have h4 : ∀ b, (br ++ trail).head? = some b → digitByte b = false ∧ b ≠ 46 ∧ b ≠ 40 ∨ b = 40 := by
    intro b e
    rcases hbr with ⟨rfl, -, -⟩ | ⟨rfl, -, -⟩
    · have := space_not b (th b (by simpa using e))
      exact Or.inl ⟨this.1, this.2.2.2.1, this.2.2.2.2⟩
    · simp at e
      exact Or.inr e.symm
  have h4' : ∀ b, (br ++ trail).head? = some b → digitByte b = false ∧ b ≠ 46 := by
    intro b e
    rcases h4 b e with c | c
    · exact ⟨c.1, c.2.1⟩
    · rw [c]
      decide
  have h3 : ∀ b, (pt ++ (L.fraction ++ (br ++ trail))).head? = some b → digitByte b = false := by
    intro b e
    rcases hpt with ⟨rfl, hf0⟩ | rfl
    · rw [hf0] at e
      exact (h4' b (by simpa using e)).1
    · simp at e
      rw [← e]
      decide
  have h2 : ∀ b, (L.integer ++ (pt ++ (L.fraction ++ (br ++ trail)))).head? = some b →
      spaceByte b = false ∧ b ≠ 43 ∧ b ≠ 45 := by
    intro b e
    cases hI : L.integer with
    | cons d rest =>
      rw [hI] at e
      simp at e
      rw [← e]
      have := digit_not d (hi d (by rw [hI]; exact List.mem_cons_self))
      exact ⟨this.1, this.2.1, this.2.2.1⟩
    | nil =>
      rw [hI] at e
      rcases hpt with ⟨rfl, hf0⟩ | rfl
      · rw [hI] at hne
        exact absurd hf0 (by simpa using hne)
      · simp at e
        rw [← e]
        decide
  have h1 : ∀ b, (st ++ (L.integer ++ (pt ++ (L.fraction ++ (br ++ trail))))).head? = some b →
      spaceByte b = false := by
    intro b e
    rcases hsign with ⟨rfl, -⟩ | ⟨rfl, -⟩ | ⟨rfl, -⟩
    · exact (h2 b (by simpa using e)).1
    · simp at e
      rw [← e]
      decide
    · simp at e
      rw [← e]
      decide
  have d1 := (run_split spaceByte lead _ hlead h1).2
  have s1 := signOf_eq st _ L.sign hsign (fun _ b e => (h2 b e).2)
  obtain ⟨t1, t2⟩ := run_split digitByte L.integer _ hi h3
  have p1 := pointOf_eq pt L.fraction (br ++ trail) hpt hf h4'
  have b1 := bracketOf_eq br trail L.uncertainty L.carried hbr hu th
  have e1 := run_empty spaceByte trail htrail
  have n1 : ¬(L.integer = [] ∧ L.fraction = []) := fun c => by
    rcases hne with a | a
    · exact a c.1
    · exact a c.2
  simp only [layout, d1, s1, t1, t2, p1]
  rw [ite_eq_right_of_eq_false _ _ (eq_false n1), b1]
  simp only [e1, ↓reduceIte]

/-- `decimal_layout` takes a text exactly where the text has the shape of the grammar, and gives its parts. -/
theorem layout_iff (text : List Nat) (L : Layout) : layout text = some L ↔ Shaped text L :=
  ⟨layout_shaped text L, layout_of_shaped text L⟩

/-! ## The digits -/

/-- The integer that a run of ASCII digits writes, the first digit the most significant. -/
def digitsValue (ds : List Nat) : Nat := ds.foldl (fun a d => a * 10 + (d - 48)) 0

/-- The digits folded onto an integer give that integer times ten to the count of digits, plus their own integer. -/
theorem fold_shift : ∀ (ds : List Nat) (a : Nat),
    ds.foldl (fun a d => a * 10 + (d - 48)) a = a * 10 ^ ds.length + digitsValue ds := by
  intro ds
  induction ds with
  | nil => intro a; simp [digitsValue]
  | cons d rest ih =>
    intro a
    simp only [List.foldl_cons, digitsValue]
    rw [ih, ih (0 * 10 + (d - 48)), List.length_cons, Nat.pow_succ]
    generalize 10 ^ rest.length = P
    generalize digitsValue rest = D
    rw [Nat.zero_mul, Nat.zero_add, Nat.add_mul, Nat.mul_assoc a 10 P, Nat.mul_comm 10 P]
    omega

/-- Digits set one after the other write the first times ten to the count of the second, plus the second. -/
theorem digitsValue_append (x y : List Nat) : digitsValue (x ++ y) = digitsValue x * 10 ^ y.length + digitsValue y := by
  unfold digitsValue
  rw [List.foldl_append]
  exact fold_shift y _

/-- A run of digits writes an integer below ten to its count. -/
theorem digitsValue_lt : ∀ (ds : List Nat), (∀ a ∈ ds, digitByte a = true) → digitsValue ds < 10 ^ ds.length := by
  intro ds
  induction ds with
  | nil => intro _; simp [digitsValue]
  | cons d rest ih =>
    intro h
    have dd := h d List.mem_cons_self
    simp only [digitByte, decide_eq_true_eq] at dd
    have r := ih (fun a m => h a (List.mem_cons_of_mem d m))
    have e : digitsValue (d :: rest) = (d - 48) * 10 ^ rest.length + digitsValue rest := by
      rw [show d :: rest = [d] ++ rest from rfl, digitsValue_append]
      simp [digitsValue]
    rw [e, List.length_cons, Nat.pow_succ]
    have : (d - 48) * 10 ^ rest.length ≤ 9 * 10 ^ rest.length := Nat.mul_le_mul_right _ (by omega)
    omega

/-- Zero digits write 0. -/
theorem digitsValue_zeros (z : Nat) : digitsValue (List.replicate z 48) = 0 := by
  induction z with
  | zero => rfl
  | succ k ih =>
    rw [List.replicate_succ', digitsValue_append, ih]
    simp [digitsValue]

/-- The fold of `magnitude_accumulate_digits` over at most nine digits, in an `embed_u32`. -/
def chunkWord (ds : List Nat) : BitVec 32 := ds.foldl (fun a d => a * 10#32 + BitVec.ofNat 32 (d - 48)) 0#32

/-- The fold in a word does not wrap where the integer that it reaches is below `2 ^ 32`. -/
theorem chunk_fold : ∀ (ds : List Nat) (a : BitVec 32), (∀ d ∈ ds, digitByte d = true) →
    a.toNat * 10 ^ ds.length + digitsValue ds < 2 ^ 32 →
      (ds.foldl (fun a d => a * 10#32 + BitVec.ofNat 32 (d - 48)) a).toNat =
        a.toNat * 10 ^ ds.length + digitsValue ds := by
  intro ds
  induction ds with
  | nil => intro a _ _; simp [digitsValue]
  | cons d rest ih =>
    intro a h hb
    have dd := h d List.mem_cons_self
    simp only [digitByte, decide_eq_true_eq] at dd
    have e : digitsValue (d :: rest) = (d - 48) * 10 ^ rest.length + digitsValue rest := by
      rw [show d :: rest = [d] ++ rest from rfl, digitsValue_append]
      simp [digitsValue]
    rw [e, List.length_cons, Nat.pow_succ] at hb
    rw [e, List.length_cons, Nat.pow_succ]
    have p1 : 1 ≤ 10 ^ rest.length := Nat.pow_pos (by decide)
    have shift : (a.toNat * 10 + (d - 48)) * 10 ^ rest.length + digitsValue rest =
        a.toNat * (10 ^ rest.length * 10) + ((d - 48) * 10 ^ rest.length + digitsValue rest) := by
      rw [Nat.add_mul, Nat.mul_assoc a.toNat 10 (10 ^ rest.length), Nat.mul_comm 10 (10 ^ rest.length)]
      omega
    have small : a.toNat * 10 + (d - 48) < 2 ^ 32 := by
      have : a.toNat * 10 + (d - 48) ≤ (a.toNat * 10 + (d - 48)) * 10 ^ rest.length := Nat.le_mul_of_pos_right _ p1
      omega
    have step : (a * 10#32 + BitVec.ofNat 32 (d - 48)).toNat = a.toNat * 10 + (d - 48) := by
      rw [BitVec.toNat_add, BitVec.toNat_mul, BitVec.toNat_ofNat, BitVec.toNat_ofNat]
      have d9 : d - 48 < 2 ^ 32 := by omega
      rw [Nat.mod_eq_of_lt d9, show (10 : Nat) % 2 ^ 32 = 10 by decide]
      rw [two_32] at small
      rw [two_32]
      omega
    simp only [List.foldl_cons]
    rw [ih _ (fun x m => h x (List.mem_cons_of_mem d m)) (by rw [step, shift]; exact hb), step, shift]

/-- Nine digits or fewer fold in a word to the integer that they write. -/
theorem chunkWord_value (ds : List Nat) (h : ∀ d ∈ ds, digitByte d = true) (hl : ds.length ≤ 9) :
    (chunkWord ds).toNat = digitsValue ds := by
  have lt := digitsValue_lt ds h
  have p9 : 10 ^ ds.length ≤ 10 ^ 9 := Nat.pow_le_pow_right (by decide) hl
  have := chunk_fold ds 0#32 h (by simp; omega)
  unfold chunkWord
  simpa using this

/-- `magnitude_accumulate_digits`: nine digits a step, each step a multiply by ten to its count and an add of its
digits. -/
def accumulate (width : Nat) : Nat → List (BitVec 32) → Nat → List Nat → Option (List (BitVec 32) × Nat)
  | 0, limbs, used, _ => some (limbs, used)
  | fuel + 1, limbs, used, ds =>
    if ds = [] then some (limbs, used)
    else
      match multiplySmall width limbs used (tenTo (min ds.length 9)) with
      | none => none
      | some a =>
        match addSmall width a.1 a.2 (chunkWord (ds.take (min ds.length 9))) with
        | none => none
        | some b => accumulate width fuel b.1 b.2 (ds.drop (min ds.length 9))

/-- A refusal on a smaller product stays a refusal on a larger one. -/
theorem scaled_none (width a b : Nat) (h : Scaled width a none) (hab : a ≤ b) : Scaled width b none := by
  simp only [Scaled] at h ⊢
  omega

/-- `magnitude_accumulate_digits` gives the magnitude times ten to the count of digits plus their integer, or a refusal
where that passes the width. A refusal at a step is thus a refusal of the whole: each partial value is at most the
finished one. -/
theorem accumulate_spec (width : Nat) : ∀ (fuel : Nat) (limbs : List (BitVec 32)) (used : Nat) (ds : List Nat),
    limbs.length = width → used ≤ width → value limbs < 2 ^ (32 * used) → (∀ d ∈ ds, digitByte d = true) →
      ds.length ≤ fuel →
        Scaled width (value limbs * 10 ^ ds.length + digitsValue ds) (accumulate width fuel limbs used ds) := by
  intro fuel
  induction fuel with
  | zero =>
    intro limbs used ds hl hu hv _ hf
    have d0 : ds = [] := List.eq_nil_of_length_eq_zero (by omega)
    subst d0
    simp only [accumulate, Scaled, List.length_nil, Nat.pow_zero, Nat.mul_one]
    exact ⟨by simp [digitsValue], hl, hu, hv⟩
  | succ fuel ih =>
    intro limbs used ds hl hu hv hd hf
    unfold accumulate
    by_cases d0 : ds = []
    · subst d0
      simp only [↓reduceIte, Scaled, List.length_nil, Nat.pow_zero, Nat.mul_one]
      exact ⟨by simp [digitsValue], hl, hu, hv⟩
    · rw [ite_eq_right_of_eq_false _ _ (eq_false d0)]
      have lp : 0 < ds.length := List.length_pos_iff.mpr d0
      generalize hs : min ds.length 9 = s
      have s9 : s ≤ 9 := by omega
      have sl : s ≤ ds.length := by omega
      have whole : digitsValue ds = digitsValue (ds.take s) * 10 ^ (ds.drop s).length + digitsValue (ds.drop s) := by
        rw [← digitsValue_append, List.take_append_drop]
      have len : ds.length = s + (ds.drop s).length := by rw [List.length_drop]; omega
      have tl : (ds.take s).length = s := by rw [List.length_take]; omega
      have td : ∀ d ∈ ds.take s, digitByte d = true := fun d m => hd d (List.mem_of_mem_take m)
      have dd : ∀ d ∈ ds.drop s, digitByte d = true := fun d m => hd d (List.mem_of_mem_drop m)
      have cw := chunkWord_value (ds.take s) td (by omega)
      have ms := multiplySmall_spec width limbs used (tenTo s) hl hu hv
      rw [tenTo_value s s9] at ms
      generalize hr : ds.drop s = rest at whole len dd
      generalize ds.take s = tk at whole tl td cw
      have p1 : 1 ≤ 10 ^ rest.length := Nat.pow_pos (by decide)
      have total : value limbs * 10 ^ ds.length + digitsValue ds =
          (value limbs * 10 ^ s + digitsValue tk) * 10 ^ rest.length + digitsValue rest := by
        rw [whole, len, Nat.pow_add, Nat.add_mul, Nat.mul_assoc]
        omega
      have grow : ∀ x, x ≤ x * 10 ^ rest.length := fun x => Nat.le_mul_of_pos_right _ p1
      rw [total]
      cases hm : multiplySmall width limbs used (tenTo s) with
      | none =>
        rw [hm] at ms
        apply scaled_none width _ _ ms
        have := grow (value limbs * 10 ^ s + digitsValue tk)
        omega
      | some a =>
        rw [hm] at ms
        simp only [Scaled] at ms
        obtain ⟨m1, m2, m3, m4⟩ := ms
        have as := addSmall_spec width a.1 a.2 (chunkWord tk) m2 m3 m4
        rw [m1, cw] at as
        simp only
        cases ha : addSmall width a.1 a.2 (chunkWord tk) with
        | none =>
          rw [ha] at as
          apply scaled_none width _ _ as
          have := grow (value limbs * 10 ^ s + digitsValue tk)
          omega
        | some b =>
          rw [ha] at as
          simp only [Scaled] at as
          obtain ⟨a1, a2, a3, a4⟩ := as
          simp only
          have r := ih b.1 b.2 rest a2 a3 a4 dd (by omega)
          rwa [a1] at r

/-! ## The reading -/

/-- The fraction with its zeros at the end dropped. `decimal_read` counts those zeros with `cellul.span_last`. -/
def trim (fraction : List Nat) : List Nat := (fraction.reverse.dropWhile (fun b => decide (b = 48))).reverse

/-- A fraction is its trim and then its zeros at the end. -/
theorem trim_split (f : List Nat) : ∃ z, f = trim f ++ List.replicate z 48 := by
  have w := List.takeWhile_append_dropWhile (p := fun b => decide (b = 48)) (l := f.reverse)
  have all := run_all (fun b => decide (b = 48)) f.reverse
  refine ⟨(f.reverse.takeWhile (fun b => decide (b = 48))).length, ?_⟩
  have rep : (f.reverse.takeWhile (fun b => decide (b = 48))).reverse =
      List.replicate (f.reverse.takeWhile (fun b => decide (b = 48))).length 48 := by
    apply List.eq_replicate_iff.mpr
    refine ⟨by simp, fun b hb => ?_⟩
    have := all b (List.mem_reverse.mp hb)
    simpa using this
  unfold trim
  rw [← rep, ← List.reverse_append, w, List.reverse_reverse]

/-- The trim of a run of digits is a run of digits. -/
theorem trim_digits (f : List Nat) (h : ∀ a ∈ f, digitByte a = true) : ∀ a ∈ trim f, digitByte a = true := by
  obtain ⟨z, e⟩ := trim_split f
  intro a m
  exact h a (by rw [e]; exact List.mem_append_left _ m)

/-- The zeros at the end of the fraction scale its integer and change nothing else. -/
theorem trim_value (i f : List Nat) :
    ∃ z, digitsValue (i ++ f) = digitsValue (i ++ trim f) * 10 ^ z ∧ f.length = (trim f).length + z := by
  obtain ⟨z, e⟩ := trim_split f
  refine ⟨z, ?_, ?_⟩
  · conv => lhs; rw [e]
    rw [← List.append_assoc, digitsValue_append, digitsValue_zeros, List.length_replicate, Nat.add_zero]
  · conv => lhs; rw [e]
    simp

/-- The integer that `decimal_read` gives for the value, at `digits` places. -/
def decimalOf (digits : Nat) (L : Layout) : Nat :=
  digitsValue (L.integer ++ trim L.fraction) * 10 ^ (digits - (trim L.fraction).length)

/-- Where the printed fraction fits the places, the value is the digits before and after the point at those places. -/
theorem decimalOf_eq (digits : Nat) (L : Layout) (h : L.fraction.length ≤ digits) :
    decimalOf digits L = digitsValue (L.integer ++ L.fraction) * 10 ^ (digits - L.fraction.length) := by
  obtain ⟨z, e1, e2⟩ := trim_value L.integer L.fraction
  unfold decimalOf
  rw [e1, Nat.mul_assoc, ← Nat.pow_add, e2]
  congr 2
  omega

/-- The integer that `decimal_read` gives for the uncertainty: the bracketed digits count units of the last printed
place. With no brackets it is 0. -/
def spreadOf (digits : Nat) (L : Layout) : Nat :=
  if L.carried then digitsValue L.uncertainty * 10 ^ (digits - L.fraction.length) else 0

/-- What `decimal_read` needs past the grammar: the places hold the trimmed fraction and the printed fraction where
there are brackets. The value and the uncertainty fit the width. -/
def ReadFits (width digits : Nat) (L : Layout) : Prop :=
  (trim L.fraction).length ≤ digits ∧ decimalOf digits L < 2 ^ (32 * width) ∧
    (L.carried = true → L.fraction.length ≤ digits ∧ spreadOf digits L < 2 ^ (32 * width))

/-- The arithmetic of `decimal_read` past the layout: the value at `digits` places, then the uncertainty. -/
def readParts (width digits : Nat) (L : Layout) : Option (List (BitVec 32) × List (BitVec 32)) :=
  if digits < (trim L.fraction).length then none
  else
    match accumulate width L.integer.length (List.replicate width 0#32) 0 L.integer with
    | none => none
    | some a =>
      match accumulate width (trim L.fraction).length a.1 a.2 (trim L.fraction) with
      | none => none
      | some b =>
        match scaleTen width (digits - (trim L.fraction).length) b.1 b.2 (digits - (trim L.fraction).length) with
        | none => none
        | some c =>
          if L.carried then
            if digits < L.fraction.length then none
            else
              match accumulate width L.uncertainty.length (List.replicate width 0#32) 0 L.uncertainty with
              | none => none
              | some u =>
                match scaleTen width (digits - L.fraction.length) u.1 u.2 (digits - L.fraction.length) with
                | none => none
                | some v => some (c.1, v.1)
          else some (c.1, List.replicate width 0#32)

/-- The arithmetic gives the value and the uncertainty where they fit, and a refusal where they do not. -/
theorem readParts_spec (width digits : Nat) (L : Layout) (hi : ∀ a ∈ L.integer, digitByte a = true)
    (hf : ∀ a ∈ L.fraction, digitByte a = true) (hu : ∀ a ∈ L.uncertainty, digitByte a = true) :
    (ReadFits width digits L → ∃ p, readParts width digits L = some p ∧ p.1.length = width ∧
        value p.1 = decimalOf digits L ∧ p.2.length = width ∧ value p.2 = spreadOf digits L) ∧
      (¬ReadFits width digits L → readParts width digits L = none) := by
  have z0 := value_replicate width
  have zl : (List.replicate width 0#32).length = width := List.length_replicate
  have zb : value (List.replicate width 0#32) < 2 ^ (32 * 0) := by rw [z0]; decide
  have ht := trim_digits L.fraction hf
  have grow : ∀ x k, x ≤ x * 10 ^ k := fun x k =>
    Nat.le_mul_of_pos_right _ (Nat.pow_pos (by decide))
  have m1 : digitsValue L.integer ≤ decimalOf digits L := by
    unfold decimalOf
    rw [digitsValue_append]
    have := grow (digitsValue L.integer) (trim L.fraction).length
    have := grow (digitsValue L.integer * 10 ^ (trim L.fraction).length + digitsValue (trim L.fraction))
      (digits - (trim L.fraction).length)
    omega
  have m2 : digitsValue (L.integer ++ trim L.fraction) ≤ decimalOf digits L := grow _ _
  unfold readParts
  by_cases d1 : digits < (trim L.fraction).length
  · rw [ite_eq_left_of_eq_true _ _ (eq_true d1)]
    exact ⟨fun f => absurd f.1 (by omega), fun _ => rfl⟩
  rw [ite_eq_right_of_eq_false _ _ (eq_false d1)]
  have a1 := accumulate_spec width L.integer.length _ 0 L.integer zl (Nat.zero_le _) zb hi (Nat.le_refl _)
  rw [z0, Nat.zero_mul, Nat.zero_add] at a1
  cases ha : accumulate width L.integer.length (List.replicate width 0#32) 0 L.integer with
  | none =>
    rw [ha] at a1
    simp only [Scaled] at a1
    exact ⟨fun f => absurd f.2.1 (by omega), fun _ => rfl⟩
  | some a =>
    rw [ha] at a1
    simp only [Scaled] at a1
    obtain ⟨a1v, a1l, a1u, a1b⟩ := a1
    simp only
    have b1 := accumulate_spec width (trim L.fraction).length a.1 a.2 (trim L.fraction) a1l a1u a1b ht (Nat.le_refl _)
    rw [a1v, ← digitsValue_append] at b1
    cases hb : accumulate width (trim L.fraction).length a.1 a.2 (trim L.fraction) with
    | none =>
      rw [hb] at b1
      simp only [Scaled] at b1
      exact ⟨fun f => absurd f.2.1 (by omega), fun _ => rfl⟩
    | some b =>
      rw [hb] at b1
      simp only [Scaled] at b1
      obtain ⟨b1v, b1l, b1u, b1b⟩ := b1
      simp only
      have c1 := scaleTen_spec width (digits - (trim L.fraction).length) b.1 b.2 (digits - (trim L.fraction).length)
        b1l b1u b1b (Nat.le_refl _)
      rw [b1v] at c1
      cases hc : scaleTen width (digits - (trim L.fraction).length) b.1 b.2 (digits - (trim L.fraction).length) with
      | none =>
        rw [hc] at c1
        simp only [Scaled] at c1
        exact ⟨fun f => absurd f.2.1 (by unfold decimalOf; omega), fun _ => rfl⟩
      | some c =>
        rw [hc] at c1
        simp only [Scaled] at c1
        obtain ⟨c1v, c1l, c1u, c1b⟩ := c1
        have cv : value c.1 = decimalOf digits L := c1v
        have cfit : decimalOf digits L < 2 ^ (32 * width) := by
          rw [← cv]
          exact Nat.lt_of_lt_of_le c1b (Nat.pow_le_pow_right (by decide) (by omega))
        simp only
        by_cases car : L.carried = true
        · rw [ite_eq_left_of_eq_true _ _ (eq_true car)]
          by_cases d2 : digits < L.fraction.length
          · rw [ite_eq_left_of_eq_true _ _ (eq_true d2)]
            exact ⟨fun f => absurd (f.2.2 car).1 (by omega), fun _ => rfl⟩
          · rw [ite_eq_right_of_eq_false _ _ (eq_false d2)]
            have sv : spreadOf digits L = digitsValue L.uncertainty * 10 ^ (digits - L.fraction.length) := by
              simp [spreadOf, car]
            have u1 := accumulate_spec width L.uncertainty.length _ 0 L.uncertainty zl (Nat.zero_le _) zb hu
              (Nat.le_refl _)
            rw [z0, Nat.zero_mul, Nat.zero_add] at u1
            cases hu1 : accumulate width L.uncertainty.length (List.replicate width 0#32) 0 L.uncertainty with
            | none =>
              rw [hu1] at u1
              simp only [Scaled] at u1
              have := grow (digitsValue L.uncertainty) (digits - L.fraction.length)
              exact ⟨fun f => absurd (f.2.2 car).2 (by omega), fun _ => rfl⟩
            | some u =>
              rw [hu1] at u1
              simp only [Scaled] at u1
              obtain ⟨u1v, u1l, u1u, u1b⟩ := u1
              simp only
              have v1 := scaleTen_spec width (digits - L.fraction.length) u.1 u.2 (digits - L.fraction.length)
                u1l u1u u1b (Nat.le_refl _)
              rw [u1v] at v1
              cases hv : scaleTen width (digits - L.fraction.length) u.1 u.2 (digits - L.fraction.length) with
              | none =>
                rw [hv] at v1
                simp only [Scaled] at v1
                exact ⟨fun f => absurd (f.2.2 car).2 (by omega), fun _ => rfl⟩
              | some v =>
                rw [hv] at v1
                simp only [Scaled] at v1
                obtain ⟨v1v, v1l, v1u, v1b⟩ := v1
                have vfit : spreadOf digits L < 2 ^ (32 * width) := by
                  rw [sv, ← v1v]
                  exact Nat.lt_of_lt_of_le v1b (Nat.pow_le_pow_right (by decide) (by omega))
                refine ⟨fun _ => ⟨(c.1, v.1), rfl, c1l, cv, v1l, by rw [sv]; exact v1v⟩, fun nf => ?_⟩
                exact absurd ⟨by omega, cfit, fun _ => ⟨by omega, vfit⟩⟩ nf
        · rw [ite_eq_right_of_eq_false _ _ (eq_false car)]
          have sv : spreadOf digits L = 0 := by simp [spreadOf, car]
          refine ⟨fun _ => ⟨_, rfl, c1l, cv, zl, by rw [sv, z0]⟩, fun nf => ?_⟩
          exact absurd ⟨by omega, cfit, fun c => absurd c car⟩ nf

/-- `decimal_read`: the layout, then the arithmetic, then the signs. The status is `ORIOR_EXACT_NOT_DECIMAL` where the
grammar refuses the text. Each entry discards the staging integers on an error, and the model gives zero there. -/
def decimalRead (width digits : Nat) (text : List Nat) : Status × Exact × Exact × Bool :=
  match layout text with
  | none => (.notDecimal, zero width, zero width, false)
  | some L =>
    match readParts width digits L with
    | none => (.willNotFit, zero width, zero width, false)
    | some p => (.ok, settle p.1 L.sign, settle p.2 1, L.carried)

/-- A settle of limbs at the width with a sign of 1 or -1 gives a `valid` integer, the sign times the magnitude. -/
theorem settle_valid (width : Nat) (limbs : List (BitVec 32)) (sign : Int) (hl : limbs.length = width)
    (hs : sign = 1 ∨ sign = -1) :
    (settle limbs sign).valid width ∧ (settle limbs sign).int = sign * (value limbs : Int) := by
  rw [settle_eq]
  refine ⟨⟨hl, ?_, ?_⟩, ?_⟩
  · by_cases z : value limbs = 0
    · simp [z]
    · simp only [z, ↓reduceIte]
      omega
  · by_cases z : value limbs = 0
    · simp [z]
    · simp only [z, ↓reduceIte, iff_false]
      omega
  · unfold Exact.int
    by_cases z : value limbs = 0
    · simp [z]
    · simp [z]

/-- What `decimal_read` gives: `ORIOR_EXACT_NOT_DECIMAL` off the grammar. On it the call gives `ORIOR_EXACT_OK` with the
value and the uncertainty where they fit, and `ORIOR_EXACT_WILL_NOT_FIT` where they do not. -/
theorem decimalRead_spec (width digits : Nat) (text : List Nat) :
    (layout text = none → (decimalRead width digits text).1 = .notDecimal) ∧
      ∀ L, layout text = some L →
        (ReadFits width digits L → (decimalRead width digits text).1 = .ok ∧
            (decimalRead width digits text).2.1.valid width ∧
            (decimalRead width digits text).2.1.int = L.sign * (decimalOf digits L : Int) ∧
            (decimalRead width digits text).2.2.1.valid width ∧
            (decimalRead width digits text).2.2.1.int = (spreadOf digits L : Int) ∧
            (decimalRead width digits text).2.2.2 = L.carried) ∧
          (¬ReadFits width digits L → (decimalRead width digits text).1 = .willNotFit) := by
  refine ⟨fun h => by simp [decimalRead, h], fun L h => ?_⟩
  obtain ⟨_, _, _, _, _, -, -, -, hsign, hi, hf, hu, -, -, -⟩ := layout_shaped text L h
  have s1 : L.sign = 1 ∨ L.sign = -1 := by
    rcases hsign with ⟨-, e⟩ | ⟨-, e⟩ | ⟨-, e⟩ <;> omega
  obtain ⟨r1, r2⟩ := readParts_spec width digits L hi hf hu
  unfold decimalRead
  rw [h]
  simp only
  refine ⟨fun fit => ?_, fun nf => by rw [r2 nf]⟩
  obtain ⟨p, hp, pl, pv, ql, qv⟩ := r1 fit
  rw [hp]
  obtain ⟨v1, v2⟩ := settle_valid width p.1 L.sign pl s1
  obtain ⟨w1, w2⟩ := settle_valid width p.2 1 ql (Or.inl rfl)
  refine ⟨rfl, v1, by rw [v2, pv], w1, by rw [w2, qv, Int.one_mul], rfl⟩

/-- `orior_exact_from_decimal`: the read into local integers, which the value takes only on `ORIOR_EXACT_OK`. The
call reads the uncertainty and drops it. -/
def fromDecimal (width : Nat) (scratchMet : Bool) (text : List Nat) (digits : Nat) (x : Exact) : Status × Exact :=
  if scratchMet = false then (.willNotFit, x)
  else if (decimalRead width digits text).1 = .ok then (.ok, (decimalRead width digits text).2.1)
  else ((decimalRead width digits text).1, x)

/-- `orior_exact_from_measured`: the read into local integers, which the value, the uncertainty and the bracket flag
take only on `ORIOR_EXACT_OK`. -/
def fromMeasured (width : Nat) (scratchMet : Bool) (text : List Nat) (digits : Nat) (x u : Exact) (carried : Bool) :
    Status × Exact × Exact × Bool :=
  if scratchMet = false then (.willNotFit, x, u, carried)
  else if (decimalRead width digits text).1 = .ok then decimalRead width digits text
  else ((decimalRead width digits text).1, x, u, carried)

/-- The outcomes that `orior_exact_from_measured` allows. Where the pool does not meet the scratch, the call gives
`ORIOR_EXACT_WILL_NOT_FIT`. Off the grammar it gives `ORIOR_EXACT_NOT_DECIMAL`. On it, the call gives `ORIOR_EXACT_OK`
with the value, the uncertainty and the bracket flag where they fit. Otherwise it gives `ORIOR_EXACT_WILL_NOT_FIT`.
Each refusal leaves the three outputs as they were. -/
def MeasuredAnswers (width : Nat) (scratchMet : Bool) (text : List Nat) (digits : Nat) (x u : Exact) (carried : Bool)
    (out : Status × Exact × Exact × Bool) : Prop :=
  (scratchMet = false → out = (.willNotFit, x, u, carried)) ∧
    (scratchMet = true → layout text = none → out = (.notDecimal, x, u, carried)) ∧
    (scratchMet = true → ∀ L, layout text = some L →
      (ReadFits width digits L → out.1 = .ok ∧ out.2.1.valid width ∧ out.2.1.int = L.sign * (decimalOf digits L : Int) ∧
          out.2.2.1.valid width ∧ out.2.2.1.int = (spreadOf digits L : Int) ∧ out.2.2.2 = L.carried) ∧
        (¬ReadFits width digits L → out = (.willNotFit, x, u, carried)))

/-- `orior_exact_from_measured` gives the outcomes that it allows. -/
theorem fromMeasured_spec (width : Nat) (scratchMet : Bool) (text : List Nat) (digits : Nat) (x u : Exact)
    (carried : Bool) :
    MeasuredAnswers width scratchMet text digits x u carried
      (fromMeasured width scratchMet text digits x u carried) := by
  obtain ⟨n1, n2⟩ := decimalRead_spec width digits text
  unfold fromMeasured
  refine ⟨fun m => by rw [ite_eq_left_of_eq_true _ _ (eq_true m)], fun m h => ?_, fun m L h => ?_⟩
  · rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [m])),
      ite_eq_right_of_eq_false _ _ (eq_false (by rw [n1 h]; decide)), n1 h]
  · rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [m]))]
    obtain ⟨f1, f2⟩ := n2 L h
    refine ⟨fun fit => ?_, fun nf => ?_⟩
    · obtain ⟨o1, rest⟩ := f1 fit
      rw [ite_eq_left_of_eq_true _ _ (eq_true o1)]
      exact ⟨o1, rest⟩
    · rw [ite_eq_right_of_eq_false _ _ (eq_false (by rw [f2 nf]; decide)), f2 nf]

/-- The outcomes that `orior_exact_from_decimal` allows. Where the pool does not meet the scratch, the call gives
`ORIOR_EXACT_WILL_NOT_FIT`. Off the grammar it gives `ORIOR_EXACT_NOT_DECIMAL`. On it, the call gives `ORIOR_EXACT_OK`
with the value where the value and the uncertainty fit. Otherwise it gives `ORIOR_EXACT_WILL_NOT_FIT`. Each refusal
leaves the value as it was. -/
def DecimalAnswers (width : Nat) (scratchMet : Bool) (text : List Nat) (digits : Nat) (x : Exact)
    (out : Status × Exact) : Prop :=
  (scratchMet = false → out = (.willNotFit, x)) ∧
    (scratchMet = true → layout text = none → out = (.notDecimal, x)) ∧
    (scratchMet = true → ∀ L, layout text = some L →
      (ReadFits width digits L →
          out.1 = .ok ∧ out.2.valid width ∧ out.2.int = L.sign * (decimalOf digits L : Int)) ∧
        (¬ReadFits width digits L → out = (.willNotFit, x)))

/-- `orior_exact_from_decimal` gives the outcomes that it allows. -/
theorem fromDecimal_spec (width : Nat) (scratchMet : Bool) (text : List Nat) (digits : Nat) (x : Exact) :
    DecimalAnswers width scratchMet text digits x (fromDecimal width scratchMet text digits x) := by
  obtain ⟨n1, n2⟩ := decimalRead_spec width digits text
  unfold fromDecimal
  refine ⟨fun m => by rw [ite_eq_left_of_eq_true _ _ (eq_true m)], fun m h => ?_, fun m L h => ?_⟩
  · rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [m])),
      ite_eq_right_of_eq_false _ _ (eq_false (by rw [n1 h]; decide)), n1 h]
  · rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [m]))]
    obtain ⟨f1, f2⟩ := n2 L h
    refine ⟨fun fit => ?_, fun nf => ?_⟩
    · obtain ⟨o1, o2, o3, -⟩ := f1 fit
      rw [ite_eq_left_of_eq_true _ _ (eq_true o1)]
      exact ⟨rfl, o2, o3⟩
    · rw [ite_eq_right_of_eq_false _ _ (eq_false (by rw [f2 nf]; decide)), f2 nf]

end ExactTypes.Decimal
