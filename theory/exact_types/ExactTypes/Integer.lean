import ExactTypes.Limbs

/-!
# exact_types, the signed integer

`OriorExactInteger` holds a magnitude in `ORIOR_EXACT_LIMBS` limbs and a sign of -1, 0 or 1. Zero is the only value
with sign 0. Here `width` is `ORIOR_EXACT_LIMBS`, and the build holds it at 2 or more.

- `Exact`, `Exact.int`, `Exact.valid`. The integer, the value that it denotes, and what the API holds of each one.
- `valid_cases`. A `valid` integer is negative, zero or positive, with a magnitude above 0 where its sign is not 0.
- `zero`, `zero_valid`. `orior_exact_zero`.
- `value_replicate`, `value_append`. Zero limbs hold zero, and limbs set one after the other add.
- `settle`, `settle_eq`, `settle_parts`. `settle_sign`: the sign of a magnitude, 0 where the magnitude is zero.
- `order_zero`, `order_pos`, `bit_cases`. The order of two magnitudes, and a carry of 0 or 1.
- `Meets`, `meets_ok`, `meets_fail`. The two outcomes of a sum. Where the sum fits the width, the call gives
  `ORIOR_EXACT_OK` and the sum. Where it does not fit, the call gives `ORIOR_EXACT_WILL_NOT_FIT` and leaves `result`
  as it was.
- `addSigned`, `addSigned_spec`. `exact_add_signed`, which `orior_exact_add` and `orior_exact_subtract` call, meets
  `Meets`.
- `add_spec`, `subtract_spec`. The two entries: the sum and the difference.
- `compare`, `compare_spec`, `equal`, `equal_spec`. `orior_exact_compare` and `orior_exact_equal` order the two
  integers that they read.
- `fromI64`, `fromI64_spec`. `orior_exact_from_i64` holds each 64-bit integer, -2 ^ 63 too.
-/

namespace ExactTypes.Integer

open ExactTypes.Limbs

/-- `OriorExactStatus`. -/
inductive Status where
  | ok
  | willNotFit
  | notDecimal
  | byZero
  | notExact
  deriving DecidableEq, Repr

/-- `OriorExactInteger`: the limbs of the magnitude, the limb at index 0 the least significant, and the sign. -/
structure Exact where
  limb : List (BitVec 32)
  sign : Int

/-- The integer that the sign and the magnitude denote. -/
def Exact.int (x : Exact) : Int := x.sign * (value x.limb : Int)

/-- What the API holds of each integer at the width: `width` limbs and a sign of -1, 0 or 1. The sign is 0 on the
zero magnitude and on no other. -/
def Exact.valid (width : Nat) (x : Exact) : Prop :=
  x.limb.length = width ∧ (x.sign = -1 ∨ x.sign = 0 ∨ x.sign = 1) ∧ (x.sign = 0 ↔ value x.limb = 0)

/-- A `valid` integer is negative, zero or positive. Its magnitude is above 0 where its sign is not 0. -/
theorem valid_cases (width : Nat) (x : Exact) (h : x.valid width) :
    (x.sign = -1 ∧ 0 < value x.limb) ∨ (x.sign = 0 ∧ value x.limb = 0) ∨ (x.sign = 1 ∧ 0 < value x.limb) := by
  obtain ⟨-, h2, h3⟩ := h
  rcases h2 with s | s | s
  · exact Or.inl ⟨s, by have := mt h3.mpr (by omega); omega⟩
  · exact Or.inr (Or.inl ⟨s, h3.mp s⟩)
  · exact Or.inr (Or.inr ⟨s, by have := mt h3.mpr (by omega); omega⟩)

/-- Zero limbs hold zero. -/
theorem value_replicate (n : Nat) : value (List.replicate n 0#32) = 0 := by
  induction n with
  | zero => rfl
  | succ k ih => simp [List.replicate_succ, value, ih]

/-- Limbs set one after the other hold the first and the second times `2 ^ (32 * n)`, `n` the first's count. -/
theorem value_append (first second : List (BitVec 32)) :
    value (first ++ second) = value first + 2 ^ (32 * first.length) * value second := by
  induction first with
  | nil => simp [value]
  | cons limb rest ih =>
    simp only [List.cons_append, value, List.length_cons, ih]
    rw [show 32 * (rest.length + 1) = 32 + 32 * rest.length by omega, Nat.pow_add, Nat.mul_add, Nat.mul_assoc]
    omega

/-- `orior_exact_zero`: each limb 0 and the sign 0. -/
def zero (width : Nat) : Exact := ⟨List.replicate width 0#32, 0⟩

/-- The zero of the width is `valid` and denotes 0. -/
theorem zero_valid (width : Nat) : (zero width).valid width ∧ (zero width).int = 0 := by
  simp [zero, Exact.valid, Exact.int, value_replicate]

/-- `settle_sign`: the limbs with the sign, and the sign 0 where the magnitude is zero. -/
def settle (limbs : List (BitVec 32)) (sign : Int) : Exact := ⟨limbs, if isZero limbs then 0 else sign⟩

/-- The settle keeps the limbs, and gives the sign 0 to the zero magnitude and the sign `sign` to each other. -/
theorem settle_eq (limbs : List (BitVec 32)) (sign : Int) :
    settle limbs sign = ⟨limbs, if value limbs = 0 then 0 else sign⟩ := by
  unfold settle
  by_cases h : value limbs = 0
  · simp [h, (isZero_value limbs).mpr h]
  · have hz : isZero limbs = false := by
      cases e : isZero limbs
      · rfl
      · exact absurd ((isZero_value limbs).mp e) h
    simp [h, hz]

/-- `exact_add_signed`: the sum of `left` and the magnitude of `right` with the sign `rightSign`. The C writes
`result` only where the sum fits. Each loop reads the limbs at an index before it writes that index. Thus `result`
can be the same object as either input. -/
def addSigned (width : Nat) (left right : Exact) (rightSign : Int) (result : Exact) : Status × Exact :=
  if left.sign = 0 then (.ok, { right with sign := rightSign })
  else if rightSign = 0 then (.ok, left)
  else if left.sign = rightSign then
    if overflowsAt left.limb right.limb width then (.willNotFit, result)
    else (.ok, settle (addChain left.limb right.limb 0#64).1 left.sign)
  else
    let order := compareAt left.limb right.limb width
    if order = 0 then (.ok, zero width)
    else if order > 0 then (.ok, settle (subChain left.limb right.limb 0#64).1 left.sign)
    else (.ok, settle (subChain right.limb left.limb 0#64).1 rightSign)

/-- `order`, which `magnitude_compare` gives, is 0 on equal magnitudes and on no others. -/
theorem order_zero (a b : Nat) : order a b = 0 ↔ a = b := by
  unfold order
  split
  · constructor <;> intro <;> omega
  · split <;> constructor <;> intro <;> omega

/-- `order` is above 0 where the left magnitude is the greater. -/
theorem order_pos (a b : Nat) : order a b > 0 ↔ b < a := by
  unfold order
  split
  · constructor <;> intro <;> omega
  · split <;> constructor <;> intro <;> omega

/-- A carry or a borrow is 0 or 1. -/
theorem bit_cases (c : Nat) (h : c ≤ 1) : c = 0 ∨ c = 1 := by omega

/-- The sign that `settle_sign` gives to a magnitude, with the sign `sign` of -1 or 1. -/
theorem settle_parts (limbs : List (BitVec 32)) (sign : Int) (hs : sign = -1 ∨ sign = 1) :
    ((if value limbs = 0 then (0 : Int) else sign) = -1 ∨ (if value limbs = 0 then (0 : Int) else sign) = 0 ∨
        (if value limbs = 0 then (0 : Int) else sign) = 1) ∧
      ((if value limbs = 0 then (0 : Int) else sign) = 0 ↔ value limbs = 0) ∧
      (if value limbs = 0 then (0 : Int) else sign) * (value limbs : Int) = sign * (value limbs : Int) := by
  by_cases h : value limbs = 0
  · simp [h]
  · have t : (if value limbs = 0 then (0 : Int) else sign) = sign := by simp [h]
    rw [t]
    exact ⟨by omega, ⟨fun e => by omega, fun e => absurd e h⟩, rfl⟩

/-- The two outcomes that `exact_add_signed` allows: `ORIOR_EXACT_OK` and a `valid` integer that denotes the sum,
or `ORIOR_EXACT_WILL_NOT_FIT` and `result` as it was. The first comes where the sum fits the width, and the second
comes where it does not. -/
def Meets (width : Nat) (sum : Int) (result : Exact) (out : Status × Exact) : Prop :=
  ((out.1 = .ok ∧ out.2.valid width ∧ out.2.int = sum) ∨ (out.1 = .willNotFit ∧ out.2 = result)) ∧
    (out.1 = .ok ↔ (-((2 ^ (32 * width) : Nat) : Int) < sum ∧ sum < ((2 ^ (32 * width) : Nat) : Int)))

/-- The result `ORIOR_EXACT_OK` meets the contract where the integer is `valid`, denotes the sum, and the sum fits. -/
theorem meets_ok (width : Nat) (sum : Int) (result : Exact) (limbs : List (BitVec 32)) (sign : Int)
    (hlen : limbs.length = width) (hsign : sign = -1 ∨ sign = 0 ∨ sign = 1) (hzero : sign = 0 ↔ value limbs = 0)
    (e : sign * (value limbs : Int) = sum) (lo : -((2 ^ (32 * width) : Nat) : Int) < sum)
    (hi : sum < ((2 ^ (32 * width) : Nat) : Int)) : Meets width sum result (.ok, ⟨limbs, sign⟩) :=
  ⟨Or.inl ⟨rfl, ⟨hlen, hsign, hzero⟩, e⟩, ⟨fun _ => ⟨lo, hi⟩, fun _ => rfl⟩⟩

/-- The result `ORIOR_EXACT_WILL_NOT_FIT` meets the contract where the sum does not fit. -/
theorem meets_fail (width : Nat) (sum : Int) (result : Exact)
    (h : ¬ (-((2 ^ (32 * width) : Nat) : Int) < sum ∧ sum < ((2 ^ (32 * width) : Nat) : Int))) :
    Meets width sum result (.willNotFit, result) :=
  ⟨Or.inr ⟨rfl, rfl⟩, ⟨fun e => (nomatch e), fun b => absurd b h⟩⟩

/-- Where the sum of `left` and `right` with the sign `rightSign` fits the width, `exact_add_signed` gives
`ORIOR_EXACT_OK` and a `valid` integer that denotes the sum. Where the sum does not fit, it gives
`ORIOR_EXACT_WILL_NOT_FIT` and leaves `result` as it was. -/
theorem addSigned_spec (width : Nat) (left right result : Exact) (rightSign : Int)
    (hl : left.valid width) (hr : right.valid width) (hs : rightSign = right.sign ∨ rightSign = -right.sign) :
    Meets width (left.int + rightSign * (value right.limb : Int)) result
      (addSigned width left right rightSign result) := by
  have lc := valid_cases width left hl
  have rc := valid_cases width right hr
  obtain ⟨hl1, hl2, hl3⟩ := hl
  obtain ⟨hr1, -, -⟩ := hr
  have rs3 : (rightSign = -1 ∧ 0 < value right.limb) ∨ (rightSign = 0 ∧ value right.limb = 0) ∨
      (rightSign = 1 ∧ 0 < value right.limb) := by
    rcases hs with hs | hs <;> subst hs <;> omega
  have la := value_lt left.limb
  have ra := value_lt right.limb
  rw [hl1] at la
  rw [hr1] at ra
  have ov : overflowsAt left.limb right.limb width = decide (2 ^ (32 * width) ≤ value left.limb + value right.limb) :=
    Bool.eq_iff_iff.mpr ((overflows_value left.limb right.limb width hl1 hr1).trans decide_eq_true_iff.symm)
  have cv := compare_value left.limb right.limb width hl1 hr1
  obtain ⟨a1, a2, a3⟩ := addChain_value left.limb right.limb 0#64 (hl1.trans hr1.symm) (by decide)
  obtain ⟨s1, s2, s3⟩ := subChain_value left.limb right.limb 0#64 (hl1.trans hr1.symm) (by decide)
  obtain ⟨t1, t2, t3⟩ := subChain_value right.limb left.limb 0#64 (hr1.trans hl1.symm) (by decide)
  have sa := value_lt (addChain left.limb right.limb 0#64).1
  have ss := value_lt (subChain left.limb right.limb 0#64).1
  have st := value_lt (subChain right.limb left.limb 0#64).1
  rw [a2] at sa
  rw [s2] at ss
  rw [t2] at st
  rw [hl1] at sa a2 a3 ss s2 s3
  rw [hr1] at st t2 t3
  have z64 : (0#64).toNat = 0 := rfl
  rw [z64] at a3 s3 t3
  simp only [Exact.int]
  unfold addSigned
  by_cases h0 : left.sign = 0
  · simp only [h0, ↓reduceIte]
    have A0 : value left.limb = 0 := by omega
    rw [A0]
    apply meets_ok _ _ _ _ _ hr1 (by omega) ⟨fun _ => by omega, fun _ => by omega⟩
    · simp
    · rcases rs3 with ⟨e, _⟩ | ⟨e, _⟩ | ⟨e, _⟩ <;> rw [e] <;> omega
    · rcases rs3 with ⟨e, _⟩ | ⟨e, _⟩ | ⟨e, _⟩ <;> rw [e] <;> omega
  simp only [h0, ↓reduceIte]
  have sL : left.sign = -1 ∨ left.sign = 1 := by omega
  by_cases r0 : rightSign = 0
  · simp only [r0, ↓reduceIte]
    apply meets_ok _ _ _ _ _ hl1 hl2 hl3
    · simp
    · rcases sL with e | e <;> rw [e] <;> omega
    · rcases sL with e | e <;> rw [e] <;> omega
  simp only [r0, ↓reduceIte]
  have sR : rightSign = -1 ∨ rightSign = 1 := by omega
  by_cases same : left.sign = rightSign
  · simp only [same, ↓reduceIte, ov, decide_eq_true_eq]
    by_cases o : 2 ^ (32 * width) ≤ value left.limb + value right.limb
    · simp only [o, ↓reduceIte]
      apply meets_fail
      intro ⟨lo, hi⟩
      rcases sR with e | e <;> rw [e] at lo hi <;> omega
    · simp only [o, ↓reduceIte, settle_eq]
      have c0 : (addChain left.limb right.limb 0#64).2.toNat = 0 := by
        rcases bit_cases _ a1 with c | c
        · exact c
        · rw [c, Nat.mul_one] at a3
          omega
      simp only [c0, Nat.mul_zero, Nat.add_zero] at a3
      obtain ⟨p1, p2, p3⟩ := settle_parts (addChain left.limb right.limb 0#64).1 rightSign sR
      apply meets_ok _ _ _ _ _ a2 p1 p2
      · rw [p3, a3]
        rcases sR with e | e <;> rw [e] <;> omega
      · rcases sR with e | e <;> rw [e] <;> omega
      · rcases sR with e | e <;> rw [e] <;> omega
  have flip : rightSign = -left.sign := by omega
  simp only [same, ↓reduceIte, cv, order_zero, order_pos]
  rw [flip]
  by_cases eq : value left.limb = value right.limb
  · simp only [eq, ↓reduceIte, zero]
    apply meets_ok _ _ _ _ _ (List.length_replicate ..) (by omega)
      ⟨fun _ => value_replicate width, fun _ => rfl⟩
    · rw [value_replicate]
      rcases sL with e | e <;> rw [e] <;> omega
    · rcases sL with e | e <;> rw [e] <;> omega
    · rcases sL with e | e <;> rw [e] <;> omega
  simp only [eq, ↓reduceIte]
  by_cases gt : value right.limb < value left.limb
  · simp only [gt, ↓reduceIte, settle_eq]
    have b0 : (subChain left.limb right.limb 0#64).2.toNat = 0 := by
      rcases bit_cases _ s1 with c | c
      · exact c
      · rw [c, Nat.mul_one] at s3
        omega
    simp only [b0, Nat.mul_zero, Nat.add_zero] at s3
    obtain ⟨p1, p2, p3⟩ := settle_parts (subChain left.limb right.limb 0#64).1 left.sign sL
    apply meets_ok _ _ _ _ _ s2 p1 p2
    · rw [p3]
      rcases sL with e | e <;> rw [e] <;> omega
    · rcases sL with e | e <;> rw [e] <;> omega
    · rcases sL with e | e <;> rw [e] <;> omega
  simp only [gt, ↓reduceIte, settle_eq]
  have b0 : (subChain right.limb left.limb 0#64).2.toNat = 0 := by
    rcases bit_cases _ t1 with c | c
    · exact c
    · rw [c, Nat.mul_one] at t3
      omega
  simp only [b0, Nat.mul_zero, Nat.add_zero] at t3
  have sN : -left.sign = -1 ∨ -left.sign = 1 := by omega
  obtain ⟨p1, p2, p3⟩ := settle_parts (subChain right.limb left.limb 0#64).1 (-left.sign) sN
  apply meets_ok _ _ _ _ _ t2 p1 p2
  · rw [p3]
    rcases sL with e | e <;> rw [e] <;> omega
  · rcases sL with e | e <;> rw [e] <;> omega
  · rcases sL with e | e <;> rw [e] <;> omega



/-- `orior_exact_add` meets the contract with the sum of the two integers. -/
theorem add_spec (width : Nat) (left right result : Exact) (hl : left.valid width) (hr : right.valid width) :
    Meets width (left.int + right.int) result (addSigned width left right right.sign result) :=
  addSigned_spec width left right result right.sign hl hr (Or.inl rfl)

/-- `orior_exact_subtract` meets the contract with the difference of the two integers. -/
theorem subtract_spec (width : Nat) (left right result : Exact) (hl : left.valid width) (hr : right.valid width) :
    Meets width (left.int - right.int) result (addSigned width left right (-right.sign) result) := by
  have h := addSigned_spec width left right result (-right.sign) hl hr (Or.inr rfl)
  have e : left.int + -right.sign * (value right.limb : Int) = left.int - right.int := by
    simp only [Exact.int, Int.neg_mul, Int.sub_eq_add_neg]
  rwa [e] at h

/-- `orior_exact_compare`: -1, 0 or 1 from the signs, and from the magnitudes where the signs agree. -/
def compare (width : Nat) (left right : Exact) : Int :=
  if left.sign ≠ right.sign then (if left.sign < right.sign then -1 else 1)
  else if left.sign < 0 then -compareAt left.limb right.limb width
  else compareAt left.limb right.limb width

/-- `orior_exact_compare` gives -1, 0 or 1 as the left integer is below, equal to or above the right integer. -/
theorem compare_spec (width : Nat) (left right : Exact) (hl : left.valid width) (hr : right.valid width) :
    compare width left right = if left.int < right.int then -1 else if left.int = right.int then 0 else 1 := by
  have lc := valid_cases width left hl
  have rc := valid_cases width right hr
  have cv := compare_value left.limb right.limb width hl.1 hr.1
  unfold compare Exact.int
  rw [cv]
  unfold order
  rcases lc with ⟨ls, lp⟩ | ⟨ls, lp⟩ | ⟨ls, lp⟩ <;> rcases rc with ⟨rs, rp⟩ | ⟨rs, rp⟩ | ⟨rs, rp⟩ <;>
    rw [ls, rs] <;> repeat' split
  all_goals omega

/-- `orior_exact_equal`: 0 where the signs differ, and otherwise 1 where the magnitudes agree. -/
def equal (width : Nat) (left right : Exact) : Bool :=
  if left.sign ≠ right.sign then false else decide (compareAt left.limb right.limb width = 0)

/-- `orior_exact_equal` gives 1 where the two integers are equal, and 0 where they are not. -/
theorem equal_spec (width : Nat) (left right : Exact) (hl : left.valid width) (hr : right.valid width) :
    equal width left right = true ↔ left.int = right.int := by
  have lc := valid_cases width left hl
  have rc := valid_cases width right hr
  have cv := compare_value left.limb right.limb width hl.1 hr.1
  unfold equal Exact.int
  rw [cv]
  unfold order
  rcases lc with ⟨ls, lp⟩ | ⟨ls, lp⟩ | ⟨ls, lp⟩ <;> rcases rc with ⟨rs, rp⟩ | ⟨rs, rp⟩ | ⟨rs, rp⟩ <;>
    rw [ls, rs] <;> repeat' split
  all_goals constructor
  all_goals intro h
  all_goals try simp only [Bool.false_eq_true, decide_eq_true_eq] at h ⊢
  all_goals omega

/-- `orior_exact_from_i64`: the magnitude of `number` in the two low limbs, each limb above them 0, and the sign
of `number`. The C reads `number` as an `embed_i64`, and here its 64 bits stand for it. -/
def fromI64 (width : Nat) (number : BitVec 64) : Exact :=
  let magnitude := if number.toInt < 0 then 0#64 - number else number
  ⟨(magnitude &&& mask).setWidth 32 :: (magnitude >>> 32).setWidth 32 :: List.replicate (width - 2) 0#32,
    if number.toInt < 0 then -1 else if 0 < number.toInt then 1 else 0⟩

/-- At a width of 2 limbs or more, `orior_exact_from_i64` gives a `valid` integer that denotes `number`, the least
number -2 ^ 63 too. -/
theorem fromI64_spec (width : Nat) (number : BitVec 64) (hw : 2 ≤ width) :
    (fromI64 width number).valid width ∧ (fromI64 width number).int = number.toInt := by
  have hv : ∀ m : BitVec 64,
      value ((m &&& mask).setWidth 32 :: (m >>> 32).setWidth 32 :: List.replicate (width - 2) 0#32) = m.toNat := by
    intro m
    have ml := m.isLt
    simp only [value, value_replicate]
    rw [low_limb]
    simp only [BitVec.toNat_setWidth, BitVec.toNat_ushiftRight, Nat.shiftRight_eq_div_pow]
    omega
  have tc := BitVec.toInt_eq_toNat_cond number
  have nl := number.isLt
  have len : ∀ m : BitVec 64,
      ((m &&& mask).setWidth 32 :: (m >>> 32).setWidth 32 :: List.replicate (width - 2) 0#32).length = width := by
    intro m
    simp only [List.length_cons, List.length_replicate]
    omega
  unfold fromI64 Exact.valid Exact.int
  by_cases neg : number.toInt < 0
  · simp only [neg, ↓reduceIte, hv, len]
    have ns : (0#64 - number).toNat = 2 ^ 64 - number.toNat := by
      simp only [BitVec.toNat_sub, BitVec.toNat_ofNat]
      split at tc <;> omega
    rw [ns]
    split at tc <;> refine ⟨⟨?_, ?_, ?_⟩, ?_⟩ <;> first | trivial | omega | (constructor <;> intro <;> omega)
  · simp only [neg, ↓reduceIte, hv, len]
    split at tc <;> refine ⟨⟨?_, ?_, ?_⟩, ?_⟩ <;> (repeat' split) <;>
      first | trivial | omega | (constructor <;> intro <;> omega)

end ExactTypes.Integer
