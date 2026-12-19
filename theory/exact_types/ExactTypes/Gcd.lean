import ExactTypes.Divide

/-!
# exact_types, the exact division

`orior_exact_divide_exact` divides by a divisor that divides the numerator. It shifts out the trailing zeros of the
divisor and multiplies the numerator by the inverse of the odd part, modulo `2 ^ (32 * limbs)`. The quotient times
the divisor must give the numerator back.

- `wordZeros`, `wordZeros_spec`, `trailingFrom`, `zeros_lift`, `trailingFrom_spec`, `trailing_spec`.
  `magnitude_trailing_zeros` gives the power of 2 that divides the magnitude, with an odd quotient.
- `shiftDownBy`, `getD_past`, `digit_add`, `shiftDownBy_value`. `magnitude_shift_down` divides by `2 ^ bits`.
- `lowProduct`, `lowProduct_value`. `magnitude_low_product` gives the product modulo `2 ^ (32 * limbs)`.
- `negChain`, `negChain_value`, `odd_square`, `newton_int`, `mod_of_int`, `newton_step_mod`, `inverseStep`,
  `inverseStep_value`, `inverseLoop`, `inverseLoop_spec`, `oddInverse`, `oddInverse_spec`. Each Newton step
  doubles the bits that are right, and `magnitude_odd_inverse` gives the inverse modulo `2 ^ (32 * limbs)`.
- `oddPart`, `topPart`, `exactQuotient`, `exactBack`, `exactCheck`, `divideExact`, `exactQuotient_length`,
  `exactQuotient_value`, `exactBack_facts`, `exactCheck_cases`, `exactCheck_ok`. Where the divisor divides the
  numerator, the quotient is right and the test passes. The test passes only where the quotient is right.
- `natAbs_signed`, `ExactAnswers`, `divideExact_spec`, `divide_exact_spec`. `orior_exact_divide_exact` gives
  `ORIOR_EXACT_OK` where the divisor divides the numerator, and only there.
-/

namespace ExactTypes.Gcd

open ExactTypes.Limbs ExactTypes.Integer ExactTypes.Shift ExactTypes.Product ExactTypes.Karatsuba
  ExactTypes.Multiply ExactTypes.Fermat ExactTypes.Transform ExactTypes.Divide

/-! ## The trailing zeros -/

/-- The loop of `magnitude_trailing_zeros` in one limb: while the low bit is 0, the count steps up and the limb shifts
down by 1. A count of 32 steps bounds the loop, which the C does not need on a limb that is not 0. -/
def wordZeros (word : BitVec 32) : Nat → Nat
  | 0 => 0
  | fuel + 1 => if word &&& 1#32 = 0#32 then wordZeros (word >>> 1) fuel + 1 else 0

/-- On a word whose low `fuel` bits are not all 0, the count is the trailing zeros. The word divides by 2 to that
count, and the quotient is odd. -/
theorem wordZeros_spec : ∀ (fuel : Nat) (word : BitVec 32), word.toNat % 2 ^ fuel ≠ 0 →
    word.toNat % 2 ^ wordZeros word fuel = 0 ∧ word.toNat / 2 ^ wordZeros word fuel % 2 = 1 ∧
      wordZeros word fuel < fuel := by
  intro fuel
  induction fuel with
  | zero =>
    intro word h
    rw [Nat.pow_zero, Nat.mod_one] at h
    exact absurd rfl h
  | succ fuel ih =>
    intro word h
    simp only [wordZeros]
    have e : (word &&& 1#32 = 0#32) ↔ word.toNat % 2 = 0 := by
      constructor
      · intro a
        have := congrArg BitVec.toNat a
        simpa [BitVec.toNat_and] using this
      · intro a
        apply BitVec.eq_of_toNat_eq
        simp [BitVec.toNat_and, a]
    by_cases c : word.toNat % 2 = 0
    · rw [ite_eq_left_of_eq_true _ _ (eq_true (e.mpr c))]
      have sh : (word >>> 1).toNat = word.toNat / 2 := by
        simp [BitVec.toNat_ushiftRight, Nat.shiftRight_eq_div_pow]
      have hh : (word >>> 1).toNat % 2 ^ fuel ≠ 0 := by
        rw [sh]
        intro z
        apply h
        rw [Nat.pow_succ, Nat.mul_comm (2 ^ fuel) 2, Nat.mod_mul, c, z]
      obtain ⟨i1, i2, i3⟩ := ih (word >>> 1) hh
      rw [sh] at i1 i2
      generalize wordZeros (word >>> 1) fuel = z at i1 i2 i3
      refine ⟨?_, ?_, by omega⟩
      · rw [Nat.pow_succ, Nat.mul_comm (2 ^ z) 2, Nat.mod_mul, c, i1]
      · rw [Nat.pow_succ, Nat.mul_comm (2 ^ z) 2, ← Nat.div_div_eq_div_mul]
        exact i2
    · rw [ite_eq_right_of_eq_false _ _ (eq_false (fun a => c (e.mp a)))]
      exact ⟨by rw [Nat.pow_zero, Nat.mod_one], by rw [Nat.pow_zero, Nat.div_one]; omega, by omega⟩

/-- `magnitude_trailing_zeros`: from limb `index` up, the first limb that is not 0 gives its index times 32 and its
trailing zeros. A magnitude of 0 gives 0. -/
def trailingFrom (limbs : List (BitVec 32)) : Nat → Nat → Nat
  | _, 0 => 0
  | index, count + 1 =>
    if limbs.getD index 0 ≠ 0#32 then index * 32 + wordZeros (limbs.getD index 0) 32
    else trailingFrom limbs (index + 1) count

/-- A limb `u % 2 ^ 32` with `z` trailing zeros gives `u` the same trailing zeros. -/
theorem zeros_lift (u z : Nat) (h1 : u % 2 ^ 32 % 2 ^ z = 0) (h2 : u % 2 ^ 32 / 2 ^ z % 2 = 1) (hz : z < 32) :
    u % 2 ^ z = 0 ∧ u / 2 ^ z % 2 = 1 := by
  have d : 2 ^ z ∣ 2 ^ 32 := Nat.pow_dvd_pow 2 (by omega)
  rw [Nat.mod_mod_of_dvd _ d] at h1
  refine ⟨h1, ?_⟩
  have p : 2 ^ z * (2 * 2 ^ (31 - z)) = 2 ^ 32 := by
    rw [← Nat.pow_succ', ← Nat.pow_add, show z + (31 - z + 1) = 32 by omega]
  have e : u = u % 2 ^ 32 + 2 ^ z * (2 * 2 ^ (31 - z)) * (u / 2 ^ 32) := by
    rw [p]
    have := Nat.mod_add_div u (2 ^ 32)
    omega
  rw [e, Nat.mul_assoc, Nat.add_mul_div_left _ _ (Nat.two_pow_pos z), Nat.mul_assoc, Nat.add_mul_mod_self_left]
  exact h2

/-- Where the limbs below `index` are 0 and the magnitude is not 0, the count divides the magnitude by 2 to the
trailing zeros, and the quotient is odd. -/
theorem trailingFrom_spec (limbs : List (BitVec 32)) :
    ∀ (count index : Nat), limbs.length = index + count → value limbs % 2 ^ (32 * index) = 0 → value limbs ≠ 0 →
      value limbs % 2 ^ trailingFrom limbs index count = 0 ∧
        value limbs / 2 ^ trailingFrom limbs index count % 2 = 1 := by
  intro count
  induction count with
  | zero =>
    intro index hl hm hz
    have := value_lt limbs
    rw [hl, Nat.add_zero] at this
    rw [Nat.mod_eq_of_lt this] at hm
    exact absurd hm hz
  | succ count ih =>
    intro index hl hm hz
    simp only [trailingFrom]
    have dg := value_digit limbs index
    by_cases c : limbs.getD index 0 ≠ 0#32
    · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
      have wn : (limbs.getD index 0).toNat % 2 ^ 32 ≠ 0 := by
        rw [Nat.mod_eq_of_lt (BitVec.isLt _)]
        intro z
        exact c (BitVec.eq_of_toNat_eq (by rw [z]; rfl))
      obtain ⟨w1, w2, w3⟩ := wordZeros_spec 32 _ wn
      generalize wordZeros (limbs.getD index 0) 32 = z at w1 w2 w3
      rw [dg] at w1 w2
      unfold digit at w1 w2
      have l := zeros_lift (value limbs / 2 ^ (32 * index)) z w1 w2 w3
      have split : value limbs = 2 ^ (32 * index) * (value limbs / 2 ^ (32 * index)) := by
        have := Nat.mod_add_div (value limbs) (2 ^ (32 * index))
        omega
      generalize value limbs / 2 ^ (32 * index) = u at l split
      rw [split, show index * 32 = 32 * index by omega, Nat.pow_add, Nat.mul_mod_mul_left, l.1, Nat.mul_zero,
        ← Nat.div_div_eq_div_mul, Nat.mul_div_cancel_left _ (Nat.two_pow_pos _)]
      exact ⟨rfl, l.2⟩
    · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
      apply ih (index + 1) (by omega) _ hz
      have z : (limbs.getD index 0).toNat = 0 := by
        have := Classical.not_not.mp c
        rw [this]
        rfl
      rw [dg] at z
      unfold digit at z
      have a := Nat.mod_add_div (value limbs) (2 ^ (32 * index))
      have b := Nat.mod_add_div (value limbs / 2 ^ (32 * index)) (2 ^ 32)
      rw [hm, Nat.zero_add] at a
      rw [z, Nat.zero_add] at b
      rw [show 32 * (index + 1) = 32 * index + 32 by omega, Nat.pow_add]
      have e : value limbs = 2 ^ (32 * index) * 2 ^ 32 * (value limbs / 2 ^ (32 * index) / 2 ^ 32) := by
        rw [Nat.mul_assoc, b]
        exact a.symm
      rw [e, Nat.mul_mod_right]

/-- `magnitude_trailing_zeros` on a magnitude that is not 0: the magnitude divides by 2 to the count, and the
quotient is odd. -/
theorem trailing_spec (limbs : List (BitVec 32)) (hz : value limbs ≠ 0) :
    value limbs % 2 ^ trailingFrom limbs 0 limbs.length = 0 ∧
      value limbs / 2 ^ trailingFrom limbs 0 limbs.length % 2 = 1 :=
  trailingFrom_spec limbs limbs.length 0 (by omega) (by rw [Nat.mul_zero, Nat.pow_zero, Nat.mod_one]) hz

/-! ## The shift down -/

/-- `magnitude_shift_down`: limb `index` takes the bits from `index * 32 + bits` up. A source past the width reads 0.
Each step reads limbs at or above its index before it writes its index. -/
def shiftDownBy (limbs : List (BitVec 32)) (bits width : Nat) : List (BitVec 32) :=
  (List.range width).map fun index =>
    if bits % 32 = 0 then (if index + bits / 32 < width then limbs.getD (index + bits / 32) 0 else 0#32)
    else (if index + bits / 32 < width then limbs.getD (index + bits / 32) 0 else 0#32) >>> (bits % 32) |||
      (if index + bits / 32 + 1 < width then limbs.getD (index + bits / 32 + 1) 0 else 0#32) <<< (32 - bits % 32)

/-- The limbs past the length read 0. -/
theorem getD_past (limbs : List (BitVec 32)) (k : Nat) (h : limbs.length ≤ k) : limbs.getD k 0 = 0#32 := by
  simp [List.getD_eq_getElem?_getD, List.getElem?_eq_none h]

/-- The digit `index + whole` of `n` is the digit `index` of `n` over `2 ^ (32 * whole)`. -/
theorem digit_add (n index whole : Nat) : digit n (index + whole) = digit (n / 2 ^ (32 * whole)) index := by
  unfold digit
  rw [Nat.div_div_eq_div_mul, ← Nat.pow_add, show 32 * whole + 32 * index = 32 * (index + whole) by omega]

/-- The shift down of a magnitude of `width` limbs is the magnitude over `2 ^ bits`. -/
theorem shiftDownBy_value (limbs : List (BitVec 32)) (bits width : Nat) (hl : limbs.length = width) :
    value (shiftDownBy limbs bits width) = value limbs / 2 ^ bits ∧ (shiftDownBy limbs bits width).length = width := by
  refine ⟨?_, by simp [shiftDownBy]⟩
  unfold shiftDownBy
  rw [value_map_range _ width (value limbs / 2 ^ bits)]
  · apply Nat.mod_eq_of_lt
    have := value_lt limbs
    rw [hl] at this
    exact Nat.lt_of_le_of_lt (Nat.div_le_self _ _) this
  · intro k _
    have g : ∀ j, (if j < width then limbs.getD j 0 else 0#32) = limbs.getD j 0 := by
      intro j
      by_cases h : j < width
      · rw [ite_eq_left_of_eq_true _ _ (eq_true h)]
      · rw [ite_eq_right_of_eq_false _ _ (eq_false h), getD_past limbs j (by omega)]
    simp only [g]
    have sd := shiftDown_digit limbs (bits % 32) (k + bits / 32) (Nat.mod_lt _ (by decide))
    unfold shiftDown at sd
    have e : value limbs / 2 ^ bits = value limbs / 2 ^ (bits % 32) / 2 ^ (32 * (bits / 32)) := by
      rw [Nat.div_div_eq_div_mul, ← Nat.pow_add, show bits % 32 + 32 * (bits / 32) = bits by omega]
    rw [e, ← digit_add, ← sd]
    by_cases p : bits % 32 = 0
    · rw [ite_eq_left_of_eq_true _ _ (eq_true p), p]
      simp
    · rw [ite_eq_right_of_eq_false _ _ (eq_false p), ite_eq_left_of_eq_true _ _ (eq_true p)]

/-! ## The low product -/

/-- `magnitude_low_product`: the product of the first `limbs` limbs of each side, cut to `limbs` limbs, with the
rest of the width at 0. -/
def lowProduct (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) (left right : List (BitVec 32))
    (limbs width : Nat) : List (BitVec 32) :=
  (product (left.take limbs) (right.take limbs)).take limbs ++ List.replicate (width - limbs) 0#32

/-- The low product is the product modulo `2 ^ (32 * limbs)`, in `width` limbs. -/
theorem lowProduct_value (bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (hp : Exactly bound product) (left right : List (BitVec 32)) (limbs width : Nat) (hl : limbs ≤ left.length)
    (hr : limbs ≤ right.length) (hw : limbs ≤ width) (hb : 2 * limbs < bound) :
    value (lowProduct product left right limbs width) = value left * value right % 2 ^ (32 * limbs) ∧
      (lowProduct product left right limbs width).length = width := by
  have tl : (left.take limbs).length = limbs := by rw [List.length_take]; omega
  have tr : (right.take limbs).length = limbs := by rw [List.length_take]; omega
  obtain ⟨p1, p2⟩ := hp (left.take limbs) (right.take limbs) (by omega)
  unfold lowProduct
  refine ⟨?_, ?_⟩
  · rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero, value_take_mod _ _ (by omega), p2,
      value_take_mod _ _ hl, value_take_mod _ _ hr, ← Nat.mul_mod]
  · simp only [List.length_append, List.length_take, List.length_replicate, p1]
    omega

/-! ## The Newton inverse -/

/-- The negation loop of `magnitude_odd_inverse`: the complement of each limb, plus the carry, plus 1 at the first
limb. With a carry of 2 it gives `2 - t` modulo `2 ^ (32 * count)`. -/
def negChain : List (BitVec 32) → BitVec 64 → Bool → List (BitVec 32)
  | [], _, _ => []
  | limb :: rest, carry, first =>
    ((((~~~limb).setWidth 64 + carry + (if first then 1#64 else 0#64)) &&& mask).setWidth 32) ::
      negChain rest (((~~~limb).setWidth 64 + carry + (if first then 1#64 else 0#64)) >>> 32) false

/-- The negation loop gives the complement plus the carry and the first 1, modulo `2 ^ (32 * count)`. -/
theorem negChain_value : ∀ (limbs : List (BitVec 32)) (carry : BitVec 64) (first : Bool),
    carry.toNat + (if first then 1 else 0) ≤ 3 →
    value (negChain limbs carry first) =
      (2 ^ (32 * limbs.length) - 1 - value limbs + carry.toNat + (if first then 1 else 0)) %
        2 ^ (32 * limbs.length) := by
  intro limbs
  induction limbs with
  | nil => intro _ _ _; simp [negChain, value, Nat.mod_one]
  | cons limb rest ih =>
    intro carry first hc
    have ln := limb.isLt
    have one : (if first then 1#64 else 0#64).toNat = (if first then 1 else 0) := by cases first <;> rfl
    simp only [negChain, value, List.length_cons]
    have tv : ((~~~limb).setWidth 64 + carry + (if first then 1#64 else 0#64)).toNat =
        (2 ^ 32 - 1 - limb.toNat) + carry.toNat + (if first then 1 else 0) := by
      rw [BitVec.toNat_add, BitVec.toNat_add, one, BitVec.toNat_setWidth, BitVec.toNat_not]
      rw [two_64, two_32] at *
      rw [Nat.mod_eq_of_lt (by omega), Nat.mod_eq_of_lt (by omega), Nat.mod_eq_of_lt (by omega)]
    generalize ((~~~limb).setWidth 64 + carry + (if first then 1#64 else 0#64)) = total at tv ⊢
    have low := low_limb total
    have hi : (total >>> 32).toNat = total.toNat / 2 ^ 32 := by
      simp [BitVec.toNat_ushiftRight, Nat.shiftRight_eq_div_pow]
    have r := ih (total >>> 32) false (by
      simp only [Bool.false_eq_true, ↓reduceIte, Nat.add_zero]
      rw [hi, tv]
      rw [two_32] at *
      omega)
    simp only [Bool.false_eq_true, ↓reduceIte, Nat.add_zero] at r
    rw [r, low, hi]
    have vr := value_lt rest
    rw [show 32 * (rest.length + 1) = 32 + 32 * rest.length by omega, Nat.pow_add]
    generalize value rest = v at vr ⊢
    generalize 2 ^ (32 * rest.length) = M at vr ⊢
    generalize total.toNat = T at tv ⊢
    have ex : 2 ^ 32 * M - 1 - (limb.toNat + 2 ^ 32 * v) + carry.toNat + (if first then 1 else 0) =
        T + 2 ^ 32 * (M - 1 - v) := by
      rw [two_32] at *
      omega
    rw [ex, Nat.mod_mul, Nat.add_mul_mod_self_left, Nat.add_mul_div_left _ _ (Nat.two_pow_pos 32),
      Nat.add_comm (T / 2 ^ 32)]

/-- An odd `m` squared is 1 modulo 8. -/
theorem odd_square (m : Nat) (h : m % 2 = 1) : m * m % 8 = 1 := by
  rw [Nat.mul_mod]
  have : m % 8 = 1 ∨ m % 8 = 3 ∨ m % 8 = 5 ∨ m % 8 = 7 := by omega
  rcases this with e | e | e | e <;> rw [e]

/-- The Newton step in integers. Where `y` is 1 modulo `p`, the step `y (2 - y)` modulo `B` is 1 modulo each `D`
that divides `p * p` and `B`. -/
theorem newton_int (y z neg step w c b k p D E F B : Int) (h1 : z = y * neg - B * w)
    (h2 : neg = B + 2 - step - B * b) (h3 : step = y - B * c) (h4 : y = p * k + 1) (hB : B = D * E)
    (hp : p * p = D * F) : z - 1 = D * (E * (y + y * c - y * b - w) - F * k * k) := by
  subst h1 h2 h3 h4 hB
  have : p * p * k * k = D * F * k * k := by rw [hp]
  grind

/-- An integer that is 1 above a multiple of `D`, with `D` at least 2, is 1 modulo `D`. -/
theorem mod_of_int (z D : Nat) (W : Int) (hD : 2 ≤ D) (h : (z : Int) - 1 = (D : Int) * W) : z % D = 1 := by
  have w0 : 0 ≤ W := by
    apply Classical.byContradiction
    intro hw
    have : (D : Int) * W ≤ (D : Int) * (-1) := Int.mul_le_mul_of_nonneg_left (by omega) (by omega)
    omega
  obtain ⟨n, rfl⟩ := Int.eq_ofNat_of_zero_le w0
  have e : z = 1 + D * n := by
    have : ((D * n : Nat) : Int) = (D : Int) * (n : Int) := by push_cast; rfl
    omega
  rw [e, Nat.add_mul_mod_self_left, Nat.mod_eq_of_lt (by omega)]

/-- The Newton step modulo `2 ^ (32 * range)`. Where `odd x` is 1 modulo `2 ^ r`, the step `x (2 - odd x)` makes it 1
modulo `2 ^ d` for each `d` up to `2 r` and to the bits of the range. -/
theorem newton_step_mod (odd guess r d range : Nat) (hd1 : 1 ≤ d) (hd : d ≤ 2 * r) (hdr : d ≤ 32 * range)
    (h : odd * guess % 2 ^ r = 1) :
    odd * (guess * ((2 ^ (32 * range) + 2 - odd * guess % 2 ^ (32 * range)) % 2 ^ (32 * range)) %
      2 ^ (32 * range)) % 2 ^ d = 1 := by
  have hB : 2 ^ (32 * range) = 2 ^ d * 2 ^ (32 * range - d) := by
    rw [← Nat.pow_add, show d + (32 * range - d) = 32 * range by omega]
  have hP : 2 ^ r * 2 ^ r = 2 ^ d * 2 ^ (2 * r - d) := by
    rw [← Nat.pow_add, ← Nat.pow_add, show d + (2 * r - d) = r + r by omega]
  have D2 : 2 ≤ 2 ^ d := by
    have := Nat.pow_le_pow_right (show 0 < 2 by decide) hd1
    simpa using this
  have Bp := Nat.two_pow_pos (32 * range)
  generalize 2 ^ (32 * range) = B at hB Bp ⊢
  generalize 2 ^ d = D at hB hP D2 ⊢
  generalize 2 ^ r = p at hP h
  generalize 2 ^ (32 * range - d) = E at hB
  generalize 2 ^ (2 * r - d) = F at hP
  have sl : odd * guess % B < B := Nat.mod_lt _ Bp
  generalize hs : odd * guess % B = s at sl
  have e3 := Nat.mod_add_div (odd * guess) B
  rw [hs] at e3
  have e2 := Nat.mod_add_div (B + 2 - s) B
  generalize hn : (B + 2 - s) % B = neg at e2
  have e1 := Nat.mod_add_div (guess * neg) B
  generalize hg : guess * neg % B = g' at e1
  have e4 := Nat.mod_add_div (odd * guess) p
  rw [h] at e4
  have h1n : odd * g' + B * (odd * (guess * neg / B)) = odd * guess * neg := by
    rw [Nat.mul_left_comm B odd, ← Nat.mul_add, e1, Nat.mul_assoc]
  have h1 : ((odd * g' : Nat) : Int) = ((odd * guess : Nat) : Int) * (neg : Int) - (B : Int) *
      ((odd * (guess * neg / B) : Nat) : Int) := by
    have := congrArg (Nat.cast (R := Int)) h1n
    push_cast at this ⊢
    omega
  have h2 : (neg : Int) = (B : Int) + 2 - (s : Int) - (B : Int) * (((B + 2 - s) / B : Nat) : Int) := by
    have := congrArg (Nat.cast (R := Int)) e2
    push_cast at this ⊢
    omega
  have h3 : (s : Int) = ((odd * guess : Nat) : Int) - (B : Int) * ((odd * guess / B : Nat) : Int) := by
    have := congrArg (Nat.cast (R := Int)) e3
    push_cast at this ⊢
    omega
  have h4 : ((odd * guess : Nat) : Int) = (p : Int) * ((odd * guess / p : Nat) : Int) + 1 := by
    have := congrArg (Nat.cast (R := Int)) e4
    push_cast at this ⊢
    omega
  have hB' : (B : Int) = (D : Int) * (E : Int) := by rw [hB]; push_cast; rfl
  have hP' : (p : Int) * (p : Int) = (D : Int) * (F : Int) := by
    have := congrArg (Nat.cast (R := Int)) hP
    push_cast at this
    exact this
  exact mod_of_int (odd * g') D _ D2 (newton_int _ _ _ _ _ _ _ _ _ _ _ _ _ h1 h2 h3 h4 hB' hP')

/-- One step of `magnitude_odd_inverse` at `range` limbs. It takes the low product of the odd magnitude and the
guess, and its negation plus 2. The new guess is the low product of the guess and that. -/
def inverseStep (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) (odd guess : List (BitVec 32))
    (range width : Nat) : List (BitVec 32) :=
  lowProduct product guess
    (negChain ((lowProduct product odd guess range width).take range) 2#64 true ++
      (lowProduct product odd guess range width).drop range) range width

/-- The step gives the guess times `2 - odd x`, all modulo `2 ^ (32 * range)`, in `width` limbs. -/
theorem inverseStep_value (bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (hp : Exactly bound product) (odd guess : List (BitVec 32)) (range width : Nat) (ho : odd.length = width)
    (hg : guess.length = width) (hr : range ≤ width) (hb : 2 * range < bound) :
    value (inverseStep product odd guess range width) =
        value guess * ((2 ^ (32 * range) + 2 - value odd * value guess % 2 ^ (32 * range)) % 2 ^ (32 * range)) %
          2 ^ (32 * range) ∧
      (inverseStep product odd guess range width).length = width := by
  obtain ⟨s1, s2⟩ := lowProduct_value bound product hp odd guess range width (by omega) (by omega) hr hb
  unfold inverseStep
  generalize lowProduct product odd guess range width = step at s1 s2 ⊢
  have tl : (step.take range).length = range := by rw [List.length_take]; omega
  have sv : value (step.take range) = value odd * value guess % 2 ^ (32 * range) := by
    rw [value_take_mod _ _ (by omega), s1, Nat.mod_mod]
  have sd : value (step.drop range) = 0 := by
    rw [value_drop_div _ _ (by omega), s1, Nat.div_eq_of_lt (Nat.mod_lt _ (Nat.two_pow_pos _))]
  have nv := negChain_value (step.take range) 2#64 true (by decide)
  rw [tl, sv] at nv
  have nl : (negChain (step.take range) 2#64 true).length = range := by
    have : ∀ (l : List (BitVec 32)) c f, (negChain l c f).length = l.length := by
      intro l
      induction l with
      | nil => intro _ _; rfl
      | cons _ _ ih => intro _ _; simp [negChain, ih]
    rw [this, tl]
  have sm := Nat.mod_lt (value odd * value guess) (Nat.two_pow_pos (32 * range))
  have full : value (negChain (step.take range) 2#64 true ++ step.drop range) =
      (2 ^ (32 * range) + 2 - value odd * value guess % 2 ^ (32 * range)) % 2 ^ (32 * range) := by
    rw [value_append, sd, Nat.mul_zero, Nat.add_zero, nv]
    congr 1
    simp only [BitVec.toNat_ofNat, ↓reduceIte]
    omega
  have fl : (negChain (step.take range) 2#64 true ++ step.drop range).length = width := by
    rw [List.length_append, nl, List.length_drop]
    omega
  obtain ⟨g1, g2⟩ := lowProduct_value bound product hp guess (negChain (step.take range) 2#64 true ++ step.drop range)
    range width (by omega) (by omega) hr hb
  rw [g1, full, Nat.mul_mod, Nat.mod_mod, ← Nat.mul_mod]
  exact ⟨rfl, g2⟩

/-- The loop of `magnitude_odd_inverse`: while `right` bits are right and fewer than `total`, the step at the
doubled count, at most `total`, over the limbs that hold it. -/
def inverseLoop (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) (odd : List (BitVec 32))
    (total width : Nat) : Nat → Nat → List (BitVec 32) → List (BitVec 32)
  | 0, _, guess => guess
  | fuel + 1, right, guess =>
    if right < total then
      inverseLoop product odd total width fuel (min (2 * right) total)
        (inverseStep product odd guess ((min (2 * right) total + 31) / 32) width)
    else guess

/-- The loop keeps the guess at `width` limbs, and it ends with `odd x` at 1 modulo `2 ^ total`. -/
theorem inverseLoop_spec (bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (hp : Exactly bound product) (odd : List (BitVec 32)) (total width : Nat) (ho : odd.length = width)
    (ht1 : 1 ≤ total) (hw : total ≤ 32 * width) (hb : 2 * width < bound) :
    ∀ fuel right (guess : List (BitVec 32)), guess.length = width → 1 ≤ right → total - right < fuel →
      value odd * value guess % 2 ^ right = 1 →
      value odd * value (inverseLoop product odd total width fuel right guess) % 2 ^ total = 1 ∧
        (inverseLoop product odd total width fuel right guess).length = width := by
  intro fuel
  induction fuel with
  | zero => intro _ _ _ _ h _; omega
  | succ fuel ih =>
    intro right guess hg hr hf hm
    simp only [inverseLoop]
    by_cases c : right < total
    · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
      obtain ⟨v1, v2⟩ := inverseStep_value bound product hp odd guess ((min (2 * right) total + 31) / 32) width ho hg
        (by omega) (by omega)
      apply ih _ _ v2 (by omega) (by omega)
      rw [v1]
      exact newton_step_mod _ _ right _ _ (by omega) (by omega) (by omega) hm
    · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
      refine ⟨?_, hg⟩
      rw [← Nat.mod_mod_of_dvd _ (Nat.pow_dvd_pow 2 (show total ≤ right by omega)), hm]
      exact Nat.mod_eq_of_lt (Nat.one_lt_two_pow (by omega))

/-- `magnitude_odd_inverse` to `limbs` limbs: the first guess is the low limb of the odd magnitude, right to 3 bits.
-/
def oddInverse (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) (odd : List (BitVec 32))
    (limbs width : Nat) : List (BitVec 32) :=
  inverseLoop product odd (32 * limbs) width (32 * limbs) 3 ([odd.getD 0 0] ++ List.replicate (width - 1) 0#32)

/-- The inverse of an odd magnitude: `odd x` is 1 modulo `2 ^ (32 * limbs)`, in `width` limbs. -/
theorem oddInverse_spec (bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (hp : Exactly bound product) (odd : List (BitVec 32)) (limbs width : Nat) (ho : odd.length = width)
    (hl : 1 ≤ limbs) (hlw : limbs ≤ width) (hodd : value odd % 2 = 1) (hb : 2 * width < bound) :
    value odd * value (oddInverse product odd limbs width) % 2 ^ (32 * limbs) = 1 ∧
      (oddInverse product odd limbs width).length = width := by
  have g0 : value ([odd.getD 0 0] ++ List.replicate (width - 1) 0#32) = value odd % 2 ^ 32 := by
    rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero]
    simp only [value, Nat.mul_zero, Nat.add_zero]
    rw [value_digit odd 0]
    unfold digit
    simp
  have gl : ([odd.getD 0 0] ++ List.replicate (width - 1) 0#32).length = width := by
    simp only [List.length_append, List.length_singleton, List.length_replicate]
    omega
  have start : value odd * value ([odd.getD 0 0] ++ List.replicate (width - 1) 0#32) % 2 ^ 3 = 1 := by
    rw [g0, show (2 : Nat) ^ 3 = 8 by rfl, Nat.mul_mod, Nat.mod_mod_of_dvd _ (show 8 ∣ 2 ^ 32 by decide),
      ← Nat.mul_mod]
    exact odd_square _ hodd
  exact inverseLoop_spec bound product hp odd (32 * limbs) width ho (by omega) (by omega) hb _ 3 _ gl (by decide)
    (by omega) start

/-! ## The exact division -/

/-- The odd part of the divisor: the divisor shifted down by its trailing zeros. -/
def oddPart (width : Nat) (bottom : List (BitVec 32)) : List (BitVec 32) :=
  shiftDownBy bottom (trailingFrom bottom 0 width) width

/-- The numerator shifted down by the trailing zeros of the divisor. -/
def topPart (width : Nat) (top bottom : List (BitVec 32)) : List (BitVec 32) :=
  shiftDownBy top (trailingFrom bottom 0 width) width

/-- The quotient of `orior_exact_divide_exact`: the shifted numerator times the inverse of the odd part, modulo
`2 ^ (32 * limbs)` with `limbs` the used limbs of the shifted numerator. A shifted numerator of 0 gives 0. -/
def exactQuotient (width : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (top bottom : List (BitVec 32)) : List (BitVec 32) :=
  if usedAt (topPart width top bottom) width ≠ 0 then
    lowProduct product (topPart width top bottom)
      (oddInverse product (oddPart width bottom) (usedAt (topPart width top bottom) width) width)
      (usedAt (topPart width top bottom) width) width
  else List.replicate width 0#32

/-- The product back: the used limbs of the quotient times the used limbs of the divisor, at 0 up to `2 * width`
limbs. -/
def exactBack (width : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (low bottom : List (BitVec 32)) : List (BitVec 32) :=
  product (low.take (usedAt low width)) (bottom.take (usedAt bottom width)) ++
    List.replicate (2 * width - usedAt low width - usedAt bottom width) 0#32

/-- The test of `orior_exact_divide_exact`: the quotient times the divisor must give the numerator, with the limbs
above the width at 0. -/
def exactCheck (width : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (numerator divisor quotient : Exact) : Status × Exact :=
  if usedAt (exactQuotient width product numerator.limb divisor.limb) width ≠ 0 ∧
      usedAt (exactQuotient width product numerator.limb divisor.limb) width + usedAt divisor.limb width ≤
        2 * width then
    if compareAt (exactBack width product (exactQuotient width product numerator.limb divisor.limb) divisor.limb)
          numerator.limb width = 0 ∧
        isZero ((exactBack width product (exactQuotient width product numerator.limb divisor.limb)
          divisor.limb).drop width) = true then
      (.ok, settle (exactQuotient width product numerator.limb divisor.limb) (numerator.sign * divisor.sign))
    else (.notExact, quotient)
  else (.notExact, quotient)

/-- `orior_exact_divide_exact`: `ORIOR_EXACT_BY_ZERO` on a divisor of sign 0, 0 on a numerator of sign 0, and
`ORIOR_EXACT_WILL_NOT_FIT` where the pool cannot meet the scratch. Otherwise the test gives the quotient or
`ORIOR_EXACT_NOT_EXACT`. -/
def divideExact (width : Nat) (scratchMet : Bool) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (numerator divisor quotient : Exact) : Status × Exact :=
  if divisor.sign = 0 then (.byZero, quotient)
  else if numerator.sign = 0 then (.ok, zero width)
  else if scratchMet = false then (.willNotFit, quotient)
  else exactCheck width product numerator divisor quotient

/-- The quotient has `width` limbs. -/
theorem exactQuotient_length (bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (hp : Exactly bound product) (width : Nat) (hb : 2 * width < bound) (top bottom : List (BitVec 32))
    (ht : top.length = width) :
    (exactQuotient width product top bottom).length = width := by
  unfold exactQuotient
  split
  · unfold lowProduct
    have tl : (topPart width top bottom).length = width :=
      (shiftDownBy_value top (trailingFrom bottom 0 width) width ht).2
    have u := (used_facts (topPart width top bottom) width (by omega)).1
    generalize usedAt (topPart width top bottom) width = L at u ⊢
    have p1 := (hp ((topPart width top bottom).take L) ((oddInverse product (oddPart width bottom) L width).take L)
      (by simp only [List.length_take]; omega)).1
    simp only [List.length_append, List.length_take, List.length_replicate, p1]
    omega
  · exact List.length_replicate

/-- Where the divisor divides the numerator, and neither is 0, the quotient is the numerator over the divisor. -/
theorem exactQuotient_value (bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (hp : Exactly bound product) (width : Nat) (hb : 2 * width < bound) (top bottom : List (BitVec 32))
    (ht : top.length = width) (hl : bottom.length = width) (hz : value bottom ≠ 0) (hx : value top ≠ 0)
    (hd : value bottom ∣ value top) :
    value (exactQuotient width product top bottom) = value top / value bottom := by
  obtain ⟨z1, z2⟩ := trailing_spec bottom hz
  rw [hl] at z1 z2
  obtain ⟨o1, o2⟩ := shiftDownBy_value bottom (trailingFrom bottom 0 width) width hl
  obtain ⟨t1, t2⟩ := shiftDownBy_value top (trailingFrom bottom 0 width) width ht
  have ov : value (oddPart width bottom) = value bottom / 2 ^ trailingFrom bottom 0 width := o1
  have tv : value (topPart width top bottom) = value top / 2 ^ trailingFrom bottom 0 width := t1
  obtain ⟨q, hq⟩ := hd
  have pz := Nat.two_pow_pos (trailingFrom bottom 0 width)
  have eb : value bottom = 2 ^ trailingFrom bottom 0 width * (value bottom / 2 ^ trailingFrom bottom 0 width) := by
    have := Nat.mod_add_div (value bottom) (2 ^ trailingFrom bottom 0 width)
    omega
  generalize value bottom / 2 ^ trailingFrom bottom 0 width = o at eb z2 ov
  have tq : value (topPart width top bottom) = o * q := by
    rw [tv, hq, eb, Nat.mul_assoc, Nat.mul_div_cancel_left _ pz]
  have qv : value top / value bottom = q := by
    rw [hq, Nat.mul_div_cancel_left _ (by omega)]
  rw [qv]
  have q0 : q ≠ 0 := by
    intro e
    rw [e, Nat.mul_zero] at hq
    exact hx hq
  have o0 : o ≠ 0 := by omega
  have tl : (topPart width top bottom).length = width := t2
  obtain ⟨u1, u2, -⟩ := used_facts (topPart width top bottom) width (by omega)
  rw [List.take_of_length_le (by omega)] at u2
  have ttl : ((topPart width top bottom).take (usedAt (topPart width top bottom) width)).length =
      usedAt (topPart width top bottom) width := by
    rw [List.length_take]
    omega
  have tlt := value_lt ((topPart width top bottom).take (usedAt (topPart width top bottom) width))
  rw [ttl, ← u2, tq] at tlt
  have L0 : usedAt (topPart width top bottom) width ≠ 0 := by
    intro e
    rw [e, Nat.mul_zero, Nat.pow_zero] at tlt
    have : 1 ≤ o * q := Nat.mul_pos (by omega) (by omega)
    omega
  unfold exactQuotient
  rw [ite_eq_left_of_eq_true _ _ (eq_true L0)]
  obtain ⟨i1, i2⟩ := oddInverse_spec bound product hp (oddPart width bottom) (usedAt (topPart width top bottom) width)
    width o2 (by omega) u1 (by rw [ov]; exact z2) hb
  rw [ov] at i1
  obtain ⟨l1, -⟩ := lowProduct_value bound product hp (topPart width top bottom)
    (oddInverse product (oddPart width bottom) (usedAt (topPart width top bottom) width) width)
    (usedAt (topPart width top bottom) width) width (by omega) (by omega) u1 (by omega)
  rw [l1, tq]
  generalize 2 ^ (32 * usedAt (topPart width top bottom) width) = M at i1 tlt ⊢
  generalize value (oddInverse product (oddPart width bottom) (usedAt (topPart width top bottom) width) width) = v
    at i1 ⊢
  have qm : q < M := Nat.lt_of_le_of_lt (Nat.le_mul_of_pos_left q (by omega)) tlt
  rw [Nat.mul_comm o q, Nat.mul_assoc, Nat.mul_mod, i1, Nat.mul_one, Nat.mod_mod, Nat.mod_eq_of_lt qm]

/-- The product back holds the quotient times the divisor, in `2 * width` limbs. -/
theorem exactBack_facts (bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (hp : Exactly bound product) (width : Nat) (hb : 2 * width < bound) (low bottom : List (BitVec 32))
    (hl : low.length = width) (hd : bottom.length = width)
    (hs : usedAt low width + usedAt bottom width ≤ 2 * width) :
    value (exactBack width product low bottom) = value low * value bottom ∧
      (exactBack width product low bottom).length = 2 * width := by
  obtain ⟨a1, a2, -⟩ := used_facts low width (by omega)
  obtain ⟨b1, b2, -⟩ := used_facts bottom width (by omega)
  rw [List.take_of_length_le (by omega)] at a2 b2
  have la : (low.take (usedAt low width)).length = usedAt low width := by rw [List.length_take]; omega
  have lb : (bottom.take (usedAt bottom width)).length = usedAt bottom width := by rw [List.length_take]; omega
  obtain ⟨p1, p2⟩ := hp (low.take (usedAt low width)) (bottom.take (usedAt bottom width)) (by omega)
  unfold exactBack
  refine ⟨?_, ?_⟩
  · rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero, p2, ← a2, ← b2]
  · simp only [List.length_append, List.length_replicate, p1, la, lb]
    omega

/-- The test gives `ORIOR_EXACT_OK` only with a quotient that times the divisor gives the numerator. Otherwise it
gives `ORIOR_EXACT_NOT_EXACT` and the quotient as it was. -/
theorem exactCheck_cases (bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (hp : Exactly bound product) (width : Nat) (hb : 2 * width < bound) (x y quotient : Exact)
    (hx : x.limb.length = width) (hy : y.limb.length = width) :
    (exactCheck width product x y quotient = (.ok, settle (exactQuotient width product x.limb y.limb)
        (x.sign * y.sign)) ∧
      value (exactQuotient width product x.limb y.limb) * value y.limb = value x.limb) ∨
    exactCheck width product x y quotient = (.notExact, quotient) := by
  have ql := exactQuotient_length bound product hp width hb x.limb y.limb hx
  unfold exactCheck
  generalize exactQuotient width product x.limb y.limb = low at ql ⊢
  by_cases c1 : usedAt low width ≠ 0 ∧ usedAt low width + usedAt y.limb width ≤ 2 * width
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c1)]
    obtain ⟨k1, k2⟩ := exactBack_facts bound product hp width hb low y.limb ql hy c1.2
    generalize exactBack width product low y.limb = back at k1 k2 ⊢
    by_cases c2 : compareAt back x.limb width = 0 ∧ isZero (back.drop width) = true
    · rw [ite_eq_left_of_eq_true _ _ (eq_true c2)]
      refine Or.inl ⟨rfl, ?_⟩
      have d0 := (isZero_value _).mp c2.2
      have cut := value_cut back width (by omega)
      rw [d0, Nat.mul_zero, Nat.add_zero] at cut
      have ct := compareAt_take back x.limb width width (Nat.le_refl _)
      rw [List.take_of_length_le (show x.limb.length ≤ width by omega)] at ct
      have cv := compare_value (back.take width) x.limb width (by rw [List.length_take]; omega) hx
      rw [← ct, c2.1, ← cut] at cv
      rw [← k1]
      exact (order_zero _ _).mp cv.symm
    · rw [ite_eq_right_of_eq_false _ _ (eq_false c2)]
      exact Or.inr rfl
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c1)]
    exact Or.inr rfl

/-- Where the divisor divides the numerator, and neither is 0, the test gives `ORIOR_EXACT_OK`. -/
theorem exactCheck_ok (bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (hp : Exactly bound product) (width : Nat) (hb : 2 * width < bound) (x y quotient : Exact)
    (hx : x.limb.length = width) (hy : y.limb.length = width) (hzx : value x.limb ≠ 0) (hzy : value y.limb ≠ 0)
    (hd : value y.limb ∣ value x.limb) : (exactCheck width product x y quotient).1 = .ok := by
  have qv := exactQuotient_value bound product hp width hb x.limb y.limb hx hy hzy hzx hd
  have ql := exactQuotient_length bound product hp width hb x.limb y.limb hx
  have back : value x.limb / value y.limb * value y.limb = value x.limb := Nat.div_mul_cancel hd
  have q0 : value x.limb / value y.limb ≠ 0 := by
    intro e
    rw [e, Nat.zero_mul] at back
    exact hzx back.symm
  unfold exactCheck
  generalize exactQuotient width product x.limb y.limb = low at qv ql ⊢
  have lu : usedAt low width ≠ 0 := by
    intro e
    obtain ⟨-, u2, -⟩ := used_facts low width (by omega)
    rw [e, List.take_of_length_le (by omega)] at u2
    simp [value] at u2
    omega
  have s1 := (used_facts low width (by omega)).1
  have s2 := (used_facts y.limb width (by omega)).1
  have c1 : usedAt low width ≠ 0 ∧ usedAt low width + usedAt y.limb width ≤ 2 * width := ⟨lu, by omega⟩
  rw [ite_eq_left_of_eq_true _ _ (eq_true c1)]
  obtain ⟨k1, k2⟩ := exactBack_facts bound product hp width hb low y.limb ql hy c1.2
  rw [qv, back] at k1
  generalize exactBack width product low y.limb = b at k1 k2 ⊢
  have xl := value_lt x.limb
  rw [hx] at xl
  have c2 : compareAt b x.limb width = 0 ∧ isZero (b.drop width) = true := by
    refine ⟨?_, ?_⟩
    · have ct := compareAt_take b x.limb width width (Nat.le_refl _)
      rw [List.take_of_length_le (show x.limb.length ≤ width by omega)] at ct
      rw [ct, compare_value (b.take width) x.limb width (by rw [List.length_take]; omega) hx,
        value_take_mod _ _ (by omega), k1, Nat.mod_eq_of_lt xl]
      exact (order_zero _ _).mpr rfl
    · apply (isZero_value _).mpr
      rw [value_drop_div _ _ (by omega), k1, Nat.div_eq_of_lt xl]
  rw [ite_eq_left_of_eq_true _ _ (eq_true c2)]

/-- The magnitude of an integer of sign -1 or 1. -/
theorem natAbs_signed (s : Int) (v : Nat) (h : s = -1 ∨ s = 1) : (s * (v : Int)).natAbs = v := by
  rcases h with rfl | rfl <;> simp

/-- The outcomes that `orior_exact_divide_exact` allows. A divisor of 0 gives `ORIOR_EXACT_BY_ZERO`, and a scratch
that the pool cannot meet gives `ORIOR_EXACT_WILL_NOT_FIT`. Both leave the quotient as it was. A numerator of 0
gives 0. Otherwise the call gives a `valid` quotient that times the divisor gives the numerator, or
`ORIOR_EXACT_NOT_EXACT` and the quotient as it was. The first comes where the divisor divides the numerator, and
only there. -/
def ExactAnswers (width : Nat) (scratchMet : Bool) (x y quotient : Exact) (out : Status × Exact) : Prop :=
  (y.int = 0 → out = (.byZero, quotient)) ∧
    (y.int ≠ 0 → x.int = 0 → out.1 = .ok ∧ out.2.valid width ∧ out.2.int = 0) ∧
    (y.int ≠ 0 → x.int ≠ 0 → scratchMet = false → out = (.willNotFit, quotient)) ∧
    (y.int ≠ 0 → x.int ≠ 0 → scratchMet = true →
      ((out.1 = .ok ∧ out.2.valid width ∧ out.2.int * y.int = x.int) ∨
        (out.1 = .notExact ∧ out.2 = quotient)) ∧
      (out.1 = .ok ↔ y.int ∣ x.int))

/-- `orior_exact_divide_exact` with a product that gives each product gives the outcomes that it allows. -/
theorem divideExact_spec (bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (hp : Exactly bound product) (width : Nat) (hb : 2 * width < bound) (scratchMet : Bool)
    (x y quotient : Exact) (hx : x.valid width) (hy : y.valid width) :
    ExactAnswers width scratchMet x y quotient (divideExact width scratchMet product x y quotient) := by
  have zy : y.int = 0 ↔ y.sign = 0 := by
    unfold Exact.int
    rcases valid_cases width y hy with ⟨s, v⟩ | ⟨s, v⟩ | ⟨s, v⟩ <;> simp [s] <;> omega
  have zx : x.int = 0 ↔ x.sign = 0 := by
    unfold Exact.int
    rcases valid_cases width x hx with ⟨s, v⟩ | ⟨s, v⟩ | ⟨s, v⟩ <;> simp [s] <;> omega
  unfold divideExact
  refine ⟨fun z => by rw [ite_eq_left_of_eq_true _ _ (eq_true (zy.mp z))], fun z w => ?_, fun z w m => ?_,
    fun z w m => ?_⟩
  · rw [ite_eq_right_of_eq_false _ _ (eq_false (mt zy.mpr z)), ite_eq_left_of_eq_true _ _ (eq_true (zx.mp w))]
    exact ⟨rfl, (zero_valid width).1, (zero_valid width).2⟩
  · rw [ite_eq_right_of_eq_false _ _ (eq_false (mt zy.mpr z)), ite_eq_right_of_eq_false _ _ (eq_false (mt zx.mpr w)),
      m]
    rfl
  · rw [ite_eq_right_of_eq_false _ _ (eq_false (mt zy.mpr z)), ite_eq_right_of_eq_false _ _ (eq_false (mt zx.mpr w)),
      m]
    simp only [Bool.true_eq_false, ↓reduceIte]
    have sx : x.sign = -1 ∨ x.sign = 1 := by
      rcases hx.2.1 with h | h | h
      · exact Or.inl h
      · exact absurd (zx.mpr h) w
      · exact Or.inr h
    have sy : y.sign = -1 ∨ y.sign = 1 := by
      rcases hy.2.1 with h | h | h
      · exact Or.inl h
      · exact absurd (zy.mpr h) z
      · exact Or.inr h
    have vx : value x.limb ≠ 0 := fun e => (mt zx.mpr w) (hx.2.2.mpr e)
    have vy : value y.limb ≠ 0 := fun e => (mt zy.mpr z) (hy.2.2.mpr e)
    have dv : y.int ∣ x.int ↔ value y.limb ∣ value x.limb := by
      rw [← Int.natAbs_dvd_natAbs]
      unfold Exact.int
      rw [natAbs_signed _ _ sx, natAbs_signed _ _ sy]
    have sxy : x.sign * y.sign = -1 ∨ x.sign * y.sign = 1 := by
      rcases sx with h | h <;> rcases sy with g | g <;> simp [h, g]
    rcases exactCheck_cases bound product hp width hb x y quotient hx.1 hy.1 with ⟨e, ev⟩ | e
    · rw [e]
      have ql := exactQuotient_length bound product hp width hb x.limb y.limb hx.1
      generalize exactQuotient width product x.limb y.limb = low at ev ql
      obtain ⟨p1, p2, p3⟩ := settle_parts low _ sxy
      rw [settle_eq]
      have ei : ((value low : Nat) : Int) * ((value y.limb : Nat) : Int) = ((value x.limb : Nat) : Int) := by
        rw [← ev]
        push_cast
        rfl
      refine ⟨Or.inl ⟨rfl, ⟨ql, p1, p2⟩, ?_⟩, ⟨fun _ => dv.mpr ⟨value low, by rw [← ev, Nat.mul_comm]⟩,
        fun _ => rfl⟩⟩
      unfold Exact.int
      dsimp only
      rw [p3]
      rcases sx with h | h <;> rcases sy with g | g <;> rw [h, g] <;> grind
    · rw [e]
      refine ⟨Or.inr ⟨rfl, rfl⟩, ⟨fun h => (nomatch h), fun d => ?_⟩⟩
      have ok := exactCheck_ok bound product hp width hb x y quotient hx.1 hy.1 vx vy (dv.mp d)
      rw [e] at ok
      exact ok

/-- `orior_exact_divide_exact` with `limbs_ladder_product` and the transform of `transform_product` gives the
outcomes that it allows, whatever the pool meets. The width keeps the products below `2 ^ 56` limbs. -/
theorem divide_exact_spec (width : Nat) (hw : 2 * width + 3 ≤ 2 ^ 56) (scratchMet : Bool)
    (transformLimbs threshold fuel : Nat) (h4 : 4 ≤ threshold) (ladderMet : Bool) (ringMet : Nat → Nat → Bool)
    (ringFuel : Nat) (transformMet : Bool) (x y quotient : Exact) (hx : x.valid width) (hy : y.valid width) :
    ExactAnswers width scratchMet x y quotient
      (divideExact width scratchMet (ladderProduct transformLimbs
        (transformProduct (ringMultiply (ladder threshold fuel ladderMet) fermatDepth ringMet ringFuel)
          transformMet) threshold fuel ladderMet) x y quotient) :=
  divideExact_spec (2 * width + 3) _
    (ladderProduct_exactly (2 * width + 3) (Nat.le_trans hw (by decide)) transformLimbs _
      (gives_mono _ _ _ (transform_gives threshold h4 fuel ladderMet ringMet ringFuel transformMet) hw)
      threshold h4 fuel ladderMet)
    width (by omega) scratchMet x y quotient hx hy

end ExactTypes.Gcd
