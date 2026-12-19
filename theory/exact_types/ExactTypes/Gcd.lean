import ExactTypes.Divide

/-!
# exact_types, the exact division and the gcd

`orior_exact_divide_exact` divides by a divisor that divides the numerator. It shifts out the trailing zeros of the
divisor and multiplies the numerator by the inverse of the odd part, modulo `2 ^ (32 * limbs)`. The quotient times
the divisor must give the numerator back.

`orior_exact_gcd` is Lehmer's gcd. The leading 32 bits of the pair run Euclid's steps in words while the quotient is
certain. The cofactors of those steps then give the next pair in one pass. Where no step is certain, one long
division gives it. Two words or fewer finish in a long division and Euclid in words.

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
- `Heads`, `wordGo`, `wordStep`, `wordSteps`, `Heads.smallerOf`, `Heads.largerOf`, `Heads.reach`, `Lehmer`,
  `lehmer_of`, `side_low`, `side_high`, `lehmer_start`, `wordStep_spec`, `reach_lt`, `wordSteps_spec`. The rows of
  cofactors alternate in sign with a determinant of 1 or -1. Their test bounds the true quotient on both sides. Thus
  each word step is a true step of Euclid, and the true values stay in order and not negative. The size of the
  second row grows at each step and stays below `2 ^ 33`. Thus the word loop ends by its test.
- `wordStep_fits`. Each value of a word step lies below `2 ^ 34` in size. Thus the `embed_i64` of the C holds it.
- `window`, `two_digits`, `window_value`. `limbs_window` gives the 32 bits from a bit up.
- `scaleChain`, `scaleChain_value`, `combine`, `factor_word`, `combine_value`, `fill`, `fill_facts`.
  `limbs_combine` gives the combination of the pair by the cofactors. The writes into a buffer give that value.
- `gcd_unimodular`, `wordEuclid`, `wordEuclid_spec`. Cofactors of determinant 1 or -1 keep the gcd, and Euclid in
  words gives it.
- `used_value`, `used_low`, `used_three`, `topBits`, `firstHeads`, `pairHeads`, `gcdLoop`, `Pair`,
  `divideStep_spec`, `combineStep_spec`, `Ends`, `gcdLoop_spec`. Each pass of the outer loop keeps the gcd of the
  pair and lowers the smaller. Thus the loop ends by its test.
- `joinWord`, `joinWord_value`, `wordLimbs`, `wordLimbs_value`, `gcdTail`, `gcdTail_spec`. The end gives the gcd.
- `pad_value`, `gcdPair`, `gcdPair_spec`, `gcdExact`, `GcdAnswers`, `natAbs_valid`, `gcdExact_spec`, `gcd_spec`.
  `orior_exact_gcd` gives the gcd of the two integers with the sign 1, or 0 where both are 0.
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

/-! ## The word steps of the gcd -/

/-- The cofactors and the heads of the word steps of `orior_exact_gcd`: `first_u`, `second_u`, `first_v`,
`second_v`, `larger_head` and `smaller_head`. -/
structure Heads where
  firstU : Int
  secondU : Int
  firstV : Int
  secondV : Int
  larger : Int
  smaller : Int

/-- The test of the word loop: both denominators are not 0, and both quotients agree. -/
def wordGo (s : Heads) : Bool :=
  s.smaller + s.firstV != 0 && s.smaller + s.secondV != 0 &&
    (s.larger + s.firstU).tdiv (s.smaller + s.firstV) == (s.larger + s.secondU).tdiv (s.smaller + s.secondV)

/-- One word step: Euclid's step on the heads with the quotient of the test, and the same step on the cofactors. -/
def wordStep (s : Heads) : Heads :=
  ⟨s.firstV, s.secondV, s.firstU - (s.larger + s.firstU).tdiv (s.smaller + s.firstV) * s.firstV,
    s.secondU - (s.larger + s.firstU).tdiv (s.smaller + s.firstV) * s.secondV, s.smaller,
    s.larger - (s.larger + s.firstU).tdiv (s.smaller + s.firstV) * s.smaller⟩

/-- The word loop of `orior_exact_gcd`. -/
def wordSteps : Nat → Heads → Heads
  | 0, s => s
  | fuel + 1, s => if wordGo s then wordSteps fuel (wordStep s) else s

/-- The cofactors of the second row applied to the true larger `u` and the true smaller `v`. -/
def Heads.smallerOf (s : Heads) (u v : Int) : Int := s.firstV * u + s.secondV * v

/-- The cofactors of the first row applied to the true larger `u` and the true smaller `v`. -/
def Heads.largerOf (s : Heads) (u v : Int) : Int := s.firstU * u + s.secondU * v

/-- The size of the second row: its two cofactors have opposite signs, thus this is the sum of their sizes. -/
def Heads.reach (s : Heads) : Nat := (s.secondV - s.firstV).natAbs

/-- What holds of the word steps. `x` and `y` are the first heads, and `u` and `v` are the true larger and smaller.
The rows alternate in sign, with a determinant of 1 or -1, and the heads are the rows applied to `x` and `y`. The
second row applied to `u` and `v` is not negative. It is no larger than the first row applied to them, and that is
no larger than `u`. -/
structure Lehmer (x y u v : Int) (s : Heads) : Prop where
  signs : (0 ≤ s.firstU ∧ s.secondU ≤ 0 ∧ s.firstV ≤ 0 ∧ 0 ≤ s.secondV ∧
      s.firstU * s.secondV - s.secondU * s.firstV = 1) ∨
    (s.firstU ≤ 0 ∧ 0 ≤ s.secondU ∧ 0 ≤ s.firstV ∧ s.secondV ≤ 0 ∧
      s.firstU * s.secondV - s.secondU * s.firstV = -1)
  larger_eq : s.larger = s.firstU * x + s.secondU * y
  smaller_eq : s.smaller = s.firstV * x + s.secondV * y
  heads : 1 ≤ s.larger ∧ s.larger ≤ x ∧ 0 ≤ s.smaller ∧ s.smaller ≤ x
  sums : 0 ≤ s.larger + s.firstU ∧ 0 ≤ s.larger + s.secondU ∧ 0 ≤ s.smaller + s.firstV ∧
    0 ≤ s.smaller + s.secondV
  bounds : -2 ^ 32 < s.firstU ∧ s.firstU < 2 ^ 32 ∧ -2 ^ 32 < s.secondU ∧ s.secondU < 2 ^ 32 ∧
    -2 ^ 32 < s.firstV ∧ s.firstV < 2 ^ 32 ∧ -2 ^ 32 < s.secondV ∧ s.secondV < 2 ^ 32
  values : 0 ≤ s.smallerOf u v ∧ s.smallerOf u v ≤ s.largerOf u v ∧ s.largerOf u v ≤ u

/-- `Lehmer` of a state from its parts. -/
theorem lehmer_of (x y u v a b c d h g : Int)
    (sg : (0 ≤ a ∧ b ≤ 0 ∧ c ≤ 0 ∧ 0 ≤ d ∧ a * d - b * c = 1) ∨ (a ≤ 0 ∧ 0 ≤ b ∧ 0 ≤ c ∧ d ≤ 0 ∧ a * d - b * c = -1))
    (eh : h = a * x + b * y) (eg : g = c * x + d * y) (hd : 1 ≤ h ∧ h ≤ x ∧ 0 ≤ g ∧ g ≤ x)
    (sm : 0 ≤ h + a ∧ 0 ≤ h + b ∧ 0 ≤ g + c ∧ 0 ≤ g + d)
    (bd : -2 ^ 32 < a ∧ a < 2 ^ 32 ∧ -2 ^ 32 < b ∧ b < 2 ^ 32 ∧ -2 ^ 32 < c ∧ c < 2 ^ 32 ∧ -2 ^ 32 < d ∧ d < 2 ^ 32)
    (vl : 0 ≤ c * u + d * v ∧ c * u + d * v ≤ a * u + b * v ∧ a * u + b * v ≤ u) : Lehmer x y u v ⟨a, b, c, d, h, g⟩ :=
  ⟨sg, eh, eg, hd, sm, bd, vl⟩

/-- Take a factor not negative on a part not negative, and a factor not positive on a part up to `S`. Their sum with
`S * t` is not negative where `t` and the second factor give a sum not negative. -/
theorem side_low (S t A B eu ev : Int) (hA : 0 ≤ A) (hB : B ≤ 0) (htB : 0 ≤ t + B) (heu : 0 ≤ eu) (hev : ev ≤ S)
    (hS : 0 ≤ S) : 0 ≤ S * t + A * eu + B * ev := by
  have h1 : 0 ≤ A * eu := Int.mul_nonneg hA heu
  have h2 : 0 ≤ B * (ev - S) := Int.mul_nonneg_of_nonpos_of_nonpos hB (by omega)
  have h3 : 0 ≤ S * (t + B) := Int.mul_nonneg hS htB
  rw [Int.mul_sub, Int.mul_comm B S] at h2
  rw [Int.mul_add] at h3
  omega

/-- Take a factor not negative on a part up to `S`, and a factor not positive on a part not negative. Their sum with
`S * t` is negative where `t` and the first factor give a sum below 0. -/
theorem side_high (S t A B eu ev : Int) (hA : 0 ≤ A) (hB : B ≤ 0) (htA : t + A ≤ -1) (heu : eu ≤ S) (hev : 0 ≤ ev)
    (hS : 1 ≤ S) : S * t + A * eu + B * ev < 0 := by
  have h1 : B * ev ≤ 0 := Int.mul_nonpos_of_nonpos_of_nonneg hB hev
  have h2 : 0 ≤ A * (S - eu) := Int.mul_nonneg hA (by omega)
  have h3 : S * (t + A) ≤ S * (-1) := Int.mul_le_mul_of_nonneg_left htA (by omega)
  rw [Int.mul_sub, Int.mul_comm A S] at h2
  rw [Int.mul_add] at h3
  omega

/-- The first state of the word loop meets `Lehmer`, where the larger head has its top bit at 1 and the smaller is
no larger. -/
theorem lehmer_start (x y u v : Int) (hx : 2 ^ 31 ≤ x) (hx' : x < 2 ^ 32) (hy : 0 ≤ y) (hyx : y ≤ x) (hv : 0 ≤ v)
    (hvu : v ≤ u) : Lehmer x y u v ⟨1, 0, 0, 1, x, y⟩ := by
  exact lehmer_of x y u v 1 0 0 1 x y (Or.inl ⟨by decide, by decide, by decide, by decide, by decide⟩) (by omega)
    (by omega) ⟨by omega, by omega, by omega, by omega⟩ ⟨by omega, by omega, by omega, by omega⟩
    ⟨by decide, by decide, by decide, by decide, by decide, by decide, by decide, by decide⟩
    ⟨by omega, by omega, by omega⟩

/-- One word step keeps `Lehmer`. The second row applied to `u` and `v` falls, and the size of the second row
grows. -/
theorem wordStep_spec (x y S eu ev u v : Int) (hx : x < 2 ^ 32) (hyx : y ≤ x) (hS : 1 ≤ S) (heu : 0 ≤ eu)
    (heuS : eu ≤ S) (hev : 0 ≤ ev) (hevS : ev ≤ S) (hu : u = S * x + eu) (hv : v = S * y + ev) (s : Heads)
    (hs : Lehmer x y u v s) (hg : wordGo s = true) :
    Lehmer x y u v (wordStep s) ∧ (wordStep s).smallerOf u v < s.smallerOf u v ∧ s.reach < (wordStep s).reach := by
  obtain ⟨a, b, c, d, h, g⟩ := s
  obtain ⟨sg, eh, eg, ⟨h1, hxl, g0, gx⟩, ⟨sa, sb, sc, sd⟩, ⟨ba1, ba2, bb1, bb2, bc1, bc2, bd1, bd2⟩, ⟨v0, vU, Uu⟩⟩ := hs
  simp only [wordGo, Bool.and_eq_true, bne_iff_ne, ne_eq, beq_iff_eq] at hg
  obtain ⟨⟨gc, gd⟩, qe⟩ := hg
  simp only [Heads.smallerOf, Heads.largerOf, Heads.reach] at *
  unfold wordStep
  dsimp only
  generalize hq : (h + a).tdiv (g + c) = q at qe ⊢
  rw [Int.tdiv_eq_ediv_of_nonneg sa] at hq
  rw [Int.tdiv_eq_ediv_of_nonneg sb] at qe
  have r1 := Int.mul_ediv_add_emod (h + a) (g + c)
  have r1n := Int.emod_nonneg (h + a) gc
  have r1l := Int.emod_lt_of_pos (h + a) (show 0 < g + c by omega)
  have r2 := Int.mul_ediv_add_emod (h + b) (g + d)
  have r2n := Int.emod_nonneg (h + b) gd
  have r2l := Int.emod_lt_of_pos (h + b) (show 0 < g + d by omega)
  have q0 : 0 ≤ q := by rw [← hq]; exact Int.ediv_nonneg sa (by omega)
  rw [hq] at r1
  rw [← qe] at r2
  generalize (h + a) % (g + c) = m1 at r1 r1n r1l
  generalize (h + b) % (g + d) = m2 at r2 r2n r2l
  have e1 : (g + c) * q = q * g + q * c := by rw [Int.add_mul, Int.mul_comm g q, Int.mul_comm c q]
  have e2 : (g + d) * q = q * g + q * d := by rw [Int.add_mul, Int.mul_comm g q, Int.mul_comm d q]
  have qg : 0 ≤ q * g := Int.mul_nonneg q0 g0
  have iy : a * g - c * h = (a * d - b * c) * y := by rw [eg, eh]; grind
  have ix : d * h - b * g = (a * d - b * c) * x := by rw [eg, eh]; grind
  have lowId : (a - q * c) * u + (b - q * d) * v = S * (h - q * g) + (a - q * c) * eu + (b - q * d) * ev := by
    rw [hu, hv, eh, eg]; grind
  have highId : (a - q * c) * u + (b - q * d) * v - (c * u + d * v) =
      S * (h - q * g - g) + (a - q * c - c) * eu + (b - q * d - d) * ev := by
    rw [hu, hv, eh, eg]; grind
  have cy : (a - q * c) * g - c * (h - q * g) = a * g - c * h := by grind
  have dx : d * (h - q * g) - (b - q * d) * g = d * h - b * g := by grind
  have det' : c * (b - q * d) - d * (a - q * c) = -(a * d - b * c) := by grind
  rcases sg with ⟨pa, pb, pc, pd, det⟩ | ⟨pa, pb, pc, pd, det⟩
  · rw [det, Int.one_mul] at iy ix
    have qc : q * c ≤ 0 := Int.mul_nonpos_of_nonneg_of_nonpos q0 pc
    have qd : 0 ≤ q * d := Int.mul_nonneg q0 pd
    have hg : q * g ≤ h := by omega
    have c1 : a - q * c < 2 ^ 32 := by
      have k2 : c * (h - q * g) ≤ 0 := Int.mul_nonpos_of_nonpos_of_nonneg pc (by omega)
      have k3 : (a - q * c) * 1 ≤ (a - q * c) * g := Int.mul_le_mul_of_nonneg_left (by omega) (by omega)
      rw [Int.mul_one] at k3
      omega
    have d1 : -2 ^ 32 < b - q * d := by
      have k2 : 0 ≤ d * (h - q * g) := Int.mul_nonneg pd (by omega)
      have k3 : (q * d - b) * 1 ≤ (q * d - b) * g := Int.mul_le_mul_of_nonneg_left (by omega) (by omega)
      rw [Int.mul_one, Int.sub_mul] at k3
      have k4 : (b - q * d) * g = b * g - q * d * g := Int.sub_mul _ _ _
      omega
    have lo := side_low S (h - q * g) (a - q * c) (b - q * d) eu ev (by omega) (by omega) (by omega) heu hevS
      (by omega)
    have hi := side_high S (h - q * g - g) (a - q * c - c) (b - q * d - d) eu ev (by omega) (by omega) (by omega)
      heuS hev hS
    have lt : (a - q * c) * u + (b - q * d) * v < c * u + d * v := by omega
    have q1 : 1 ≤ q := by
      by_cases q1 : 1 ≤ q
      · exact q1
      · have z : q = 0 := by omega
        subst z
        simp only [Int.zero_mul, Int.sub_zero] at lt
        omega
    have ab : 1 ≤ a - b := by
      by_cases ab : 1 ≤ a - b
      · exact ab
      · have za : a = 0 := by omega
        have zb : b = 0 := by omega
        subst za zb
        simp at det
    have grow : 1 * (d - c) ≤ q * (d - c) := Int.mul_le_mul_of_nonneg_right q1 (by omega)
    rw [Int.one_mul, Int.mul_sub] at grow
    refine ⟨lehmer_of x y u v c d (a - q * c) (b - q * d) g (h - q * g)
      (Or.inr ⟨pc, pd, by omega, by omega, by omega⟩) eg (by rw [eh, eg]; grind) ⟨by omega, gx, by omega, by omega⟩
      ⟨by omega, by omega, by omega, by omega⟩ ⟨bc1, bc2, bd1, bd2, by omega, c1, d1, by omega⟩
      ⟨by omega, by omega, by omega⟩, lt, ?_⟩
    have e : (b - q * d - (a - q * c)).natAbs = (a - q * c - (b - q * d)).natAbs := by
      rw [show b - q * d - (a - q * c) = -(a - q * c - (b - q * d)) by omega, Int.natAbs_neg]
    rw [e]
    apply Int.ofNat_lt.mp
    rw [Int.natAbs_of_nonneg (show 0 ≤ d - c by omega),
      Int.natAbs_of_nonneg (show 0 ≤ a - q * c - (b - q * d) by omega)]
    omega
  · have iy' : c * h - a * g = y := by rw [det] at iy; omega
    have ix' : b * g - d * h = x := by rw [det] at ix; omega
    have qc : 0 ≤ q * c := Int.mul_nonneg q0 pc
    have qd : q * d ≤ 0 := Int.mul_nonpos_of_nonneg_of_nonpos q0 pd
    have hg : q * g ≤ h := by omega
    have c1 : -2 ^ 32 < a - q * c := by
      have k2 : 0 ≤ c * (h - q * g) := Int.mul_nonneg pc (by omega)
      have k3 : (q * c - a) * 1 ≤ (q * c - a) * g := Int.mul_le_mul_of_nonneg_left (by omega) (by omega)
      rw [Int.mul_one, Int.sub_mul] at k3
      have k4 : (a - q * c) * g = a * g - q * c * g := Int.sub_mul _ _ _
      omega
    have d1 : b - q * d < 2 ^ 32 := by
      have k2 : d * (h - q * g) ≤ 0 := Int.mul_nonpos_of_nonpos_of_nonneg pd (by omega)
      have k3 : (b - q * d) * 1 ≤ (b - q * d) * g := Int.mul_le_mul_of_nonneg_left (by omega) (by omega)
      rw [Int.mul_one] at k3
      omega
    have lo := side_low S (h - q * g) (b - q * d) (a - q * c) ev eu (by omega) (by omega) (by omega) hev heuS
      (by omega)
    have hi := side_high S (h - q * g - g) (b - q * d - d) (a - q * c - c) ev eu (by omega) (by omega) (by omega)
      hevS heu hS
    have lt : (a - q * c) * u + (b - q * d) * v < c * u + d * v := by omega
    have q1 : 1 ≤ q := by
      by_cases q1 : 1 ≤ q
      · exact q1
      · have z : q = 0 := by omega
        subst z
        simp only [Int.zero_mul, Int.sub_zero] at lt
        omega
    have ab : 1 ≤ b - a := by
      by_cases ab : 1 ≤ b - a
      · exact ab
      · have za : a = 0 := by omega
        have zb : b = 0 := by omega
        subst za zb
        simp at det
    have grow : 1 * (c - d) ≤ q * (c - d) := Int.mul_le_mul_of_nonneg_right q1 (by omega)
    rw [Int.one_mul, Int.mul_sub] at grow
    refine ⟨lehmer_of x y u v c d (a - q * c) (b - q * d) g (h - q * g)
      (Or.inl ⟨pc, pd, by omega, by omega, by omega⟩) eg (by rw [eh, eg]; grind) ⟨by omega, gx, by omega, by omega⟩
      ⟨by omega, by omega, by omega, by omega⟩ ⟨bc1, bc2, bd1, bd2, c1, by omega, by omega, d1⟩
      ⟨by omega, by omega, by omega⟩, lt, ?_⟩
    have e : (d - c).natAbs = (c - d).natAbs := by rw [show d - c = -(c - d) by omega, Int.natAbs_neg]
    rw [e]
    apply Int.ofNat_lt.mp
    rw [Int.natAbs_of_nonneg (show 0 ≤ c - d by omega),
      Int.natAbs_of_nonneg (show 0 ≤ b - q * d - (a - q * c) by omega)]
    omega

/-- The second row of a state that meets `Lehmer` is below `2 ^ 33` in size. -/
theorem reach_lt (x y u v : Int) (s : Heads) (hs : Lehmer x y u v s) : s.reach < 2 ^ 33 := by
  obtain ⟨sg, -, -, -, -, ⟨-, -, -, -, b1, b2, b3, b4⟩, -⟩ := hs
  unfold Heads.reach
  rcases sg with ⟨-, -, pc, pd, -⟩ | ⟨-, -, pc, pd, -⟩
  · apply Int.ofNat_lt.mp
    rw [Int.natAbs_of_nonneg (show 0 ≤ s.secondV - s.firstV by omega)]
    omega
  · rw [show s.secondV - s.firstV = -(s.firstV - s.secondV) by omega, Int.natAbs_neg]
    apply Int.ofNat_lt.mp
    rw [Int.natAbs_of_nonneg (show 0 ≤ s.firstV - s.secondV by omega)]
    omega

/-- The word loop keeps `Lehmer`. It ends where it began, or with the second row applied to `u` and `v` below where
it began. With fuel past `2 ^ 33` less the size of the second row, it ends by its test. -/
theorem wordSteps_spec (x y S eu ev u v : Int) (hx : x < 2 ^ 32) (hyx : y ≤ x) (hS : 1 ≤ S) (heu : 0 ≤ eu)
    (heuS : eu ≤ S) (hev : 0 ≤ ev) (hevS : ev ≤ S) (hu : u = S * x + eu) (hv : v = S * y + ev) :
    ∀ (fuel : Nat) (s : Heads), Lehmer x y u v s →
      Lehmer x y u v (wordSteps fuel s) ∧
        (wordSteps fuel s = s ∨ (wordSteps fuel s).smallerOf u v < s.smallerOf u v) ∧
        (2 ^ 33 ≤ fuel + s.reach → wordGo (wordSteps fuel s) = false) := by
  intro fuel
  induction fuel with
  | zero =>
    intro s hs
    have := reach_lt x y u v s hs
    exact ⟨hs, Or.inl rfl, fun h => by omega⟩
  | succ fuel ih =>
    intro s hs
    unfold wordSteps
    by_cases go : wordGo s = true
    · rw [ite_eq_left_of_eq_true _ _ (eq_true go)]
      obtain ⟨n1, n2, n3⟩ := wordStep_spec x y S eu ev u v hx hyx hS heu heuS hev hevS hu hv s hs go
      obtain ⟨i1, i2, i3⟩ := ih (wordStep s) n1
      refine ⟨i1, Or.inr ?_, fun h => i3 (by omega)⟩
      rcases i2 with e | e
      · rw [e]; exact n2
      · omega
    · rw [ite_eq_right_of_eq_false _ _ (eq_false go)]
      exact ⟨hs, Or.inl rfl, fun _ => by simpa using go⟩

/-- Each value of a word step lies below `2 ^ 34` in size. These are the quotient, its products with the cofactors
and the smaller head, and the sums of the test. Thus the `embed_i64` of the C holds each of them, and the model in
`Int` is the C. -/
theorem wordStep_fits (x y S eu ev u v : Int) (hx : x < 2 ^ 32) (hyx : y ≤ x) (hS : 1 ≤ S) (heu : 0 ≤ eu)
    (heuS : eu ≤ S) (hev : 0 ≤ ev) (hevS : ev ≤ S) (hu : u = S * x + eu) (hv : v = S * y + ev) (s : Heads)
    (hs : Lehmer x y u v s) (hg : wordGo s = true) :
    0 ≤ (s.larger + s.firstU).tdiv (s.smaller + s.firstV) ∧ (s.larger + s.firstU).tdiv (s.smaller + s.firstV) < 2 ^ 33 ∧
      -2 ^ 33 < (s.larger + s.firstU).tdiv (s.smaller + s.firstV) * s.firstV ∧
      (s.larger + s.firstU).tdiv (s.smaller + s.firstV) * s.firstV < 2 ^ 33 ∧
      -2 ^ 33 < (s.larger + s.firstU).tdiv (s.smaller + s.firstV) * s.secondV ∧
      (s.larger + s.firstU).tdiv (s.smaller + s.firstV) * s.secondV < 2 ^ 33 ∧
      0 ≤ (s.larger + s.firstU).tdiv (s.smaller + s.firstV) * s.smaller ∧
      (s.larger + s.firstU).tdiv (s.smaller + s.firstV) * s.smaller < 2 ^ 32 ∧
      s.larger + s.firstU < 2 ^ 33 ∧ s.larger + s.secondU < 2 ^ 33 ∧ s.smaller + s.firstV < 2 ^ 33 ∧
      s.smaller + s.secondV < 2 ^ 33 := by
  obtain ⟨n, -, -⟩ := wordStep_spec x y S eu ev u v hx hyx hS heu heuS hev hevS hu hv s hs hg
  obtain ⟨-, -, -, ⟨-, -, ng0, -⟩, -, ⟨-, -, -, -, nc1, nc2, nd1, nd2⟩, -⟩ := n
  obtain ⟨-, -, -, ⟨h1, hxl, g0, gx⟩, ⟨sa, sb, sc, sd⟩, ⟨ba1, ba2, bb1, bb2, bc1, bc2, bd1, bd2⟩, -⟩ := hs
  simp only [wordGo, Bool.and_eq_true, bne_iff_ne, ne_eq, beq_iff_eq] at hg
  obtain ⟨⟨gc, gd⟩, -⟩ := hg
  dsimp only [wordStep] at ng0 nc1 nc2 nd1 nd2
  have hq := Int.tdiv_eq_ediv_of_nonneg sa (b := s.smaller + s.firstV)
  have q0 : 0 ≤ (s.larger + s.firstU) / (s.smaller + s.firstV) := Int.ediv_nonneg sa (by omega)
  have r1 := Int.mul_ediv_add_emod (s.larger + s.firstU) (s.smaller + s.firstV)
  have r1n := Int.emod_nonneg (s.larger + s.firstU) gc
  rw [← hq] at q0 r1
  generalize (s.larger + s.firstU).tdiv (s.smaller + s.firstV) = q at *
  generalize (s.larger + s.firstU) % (s.smaller + s.firstV) = m at r1 r1n
  have k : 1 * q ≤ (s.smaller + s.firstV) * q := Int.mul_le_mul_of_nonneg_right (by omega) q0
  have qg : 0 ≤ q * s.smaller := Int.mul_nonneg q0 g0
  rw [Int.one_mul] at k
  refine ⟨q0, by omega, by omega, by omega, by omega, by omega, qg, by omega, by omega, by omega, by omega, by omega⟩

/-! ## The limbs of the gcd -/

/-- `limbs_window`: the 32 bits of the magnitude from bit `start` up. The limbs at or past `used` read 0. -/
def window (limbs : List (BitVec 32)) (used start : Nat) : BitVec 64 :=
  (((if start / 32 < used then (limbs.getD (start / 32) 0).setWidth 64 else 0#64) |||
      ((if start / 32 + 1 < used then (limbs.getD (start / 32 + 1) 0).setWidth 64 else 0#64) <<< 32)) >>>
    (start % 32)) &&& mask

/-- Two digits from digit `k` up, over `2 ^ part` with `part` below 32, give the 32 bits from bit `32 k + part`. -/
theorem two_digits (n k part : Nat) (hp : part < 32) :
    (digit n (k + 1) * 2 ^ 32 + digit n k) / 2 ^ part % 2 ^ 32 = n / 2 ^ (32 * k + part) % 2 ^ 32 := by
  unfold digit
  have e1 : n / 2 ^ (32 * (k + 1)) = n / 2 ^ (32 * k) / 2 ^ 32 := by
    rw [Nat.div_div_eq_div_mul, ← Nat.pow_add, Nat.mul_add, Nat.mul_one]
  have e2 : n / 2 ^ (32 * k + part) = n / 2 ^ (32 * k) / 2 ^ part := by
    rw [Nat.div_div_eq_div_mul, ← Nat.pow_add]
  rw [e1, e2]
  generalize n / 2 ^ (32 * k) = N
  have m : N % (2 ^ 32 * 2 ^ 32) = N % 2 ^ 32 + 2 ^ 32 * (N / 2 ^ 32 % 2 ^ 32) := Nat.mod_mul
  rw [show N / 2 ^ 32 % 2 ^ 32 * 2 ^ 32 + N % 2 ^ 32 = N % (2 ^ 32 * 2 ^ 32) by rw [m, Nat.mul_comm]; omega,
    show (2 : Nat) ^ 32 * 2 ^ 32 = 2 ^ part * 2 ^ (64 - part) by rw [← Nat.pow_add, ← Nat.pow_add]; congr 1; omega,
    Nat.mod_mul_right_div_self, Nat.mod_mod_of_dvd _ (Nat.pow_dvd_pow 2 (by omega))]

/-- The window of a magnitude below `2 ^ (32 * used)` is the magnitude over `2 ^ start`, modulo `2 ^ 32`. -/
theorem window_value (limbs : List (BitVec 32)) (used start : Nat) (hu : value limbs < 2 ^ (32 * used)) :
    (window limbs used start).toNat = value limbs / 2 ^ start % 2 ^ 32 := by
  have lo : (if start / 32 < used then (limbs.getD (start / 32) 0).setWidth 64 else 0#64).toNat =
      digit (value limbs) (start / 32) := by
    split
    · rw [widen_value, value_digit]
    · rw [digit_high _ used _ hu (by omega)]
      rfl
  have hi : (if start / 32 + 1 < used then (limbs.getD (start / 32 + 1) 0).setWidth 64 else 0#64).toNat =
      digit (value limbs) (start / 32 + 1) := by
    split
    · rw [widen_value, value_digit]
    · rw [digit_high _ used _ hu (by omega)]
      rfl
  unfold window
  generalize (if start / 32 < used then (limbs.getD (start / 32) 0).setWidth 64 else 0#64) = L at lo ⊢
  generalize (if start / 32 + 1 < used then (limbs.getD (start / 32 + 1) 0).setWidth 64 else 0#64) = H at hi ⊢
  rw [mask_value, BitVec.toNat_ushiftRight, Nat.shiftRight_eq_div_pow, BitVec.or_comm,
    join_value H L (by rw [hi]; exact digit_lt _ _) (by rw [lo]; exact digit_lt _ _), hi, lo,
    two_digits _ _ _ (Nat.mod_lt _ (by decide)), Nat.div_add_mod]

/-- The scalar loop of `limbs_combine`: each limb times the factor plus the carry, and the last carry on top. -/
def scaleChain (factor : BitVec 64) : List (BitVec 32) → BitVec 64 → List (BitVec 32)
  | limb :: rest, carry =>
    ((factor * limb.setWidth 64 + carry) &&& mask).setWidth 32 ::
      scaleChain factor rest ((factor * limb.setWidth 64 + carry) >>> 32)
  | [], carry => [carry.setWidth 32]

/-- The scalar loop with a factor and a carry below `2 ^ 32` gives the factor times the limbs plus the carry, in one
limb more. -/
theorem scaleChain_value (factor : BitVec 64) (hf : factor.toNat < 2 ^ 32) :
    ∀ (limbs : List (BitVec 32)) (carry : BitVec 64), carry.toNat < 2 ^ 32 →
      value (scaleChain factor limbs carry) = factor.toNat * value limbs + carry.toNat ∧
        (scaleChain factor limbs carry).length = limbs.length + 1 := by
  intro limbs
  induction limbs with
  | nil =>
    intro carry hc
    simp [scaleChain, value, narrow_value carry hc]
  | cons limb rest ih =>
    intro carry hc
    have lw := widen_value limb
    have ll := limb.isLt
    have pm := mul_value factor (limb.setWidth 64) hf (by rw [lw]; exact ll)
    rw [lw] at pm
    have pb : factor.toNat * limb.toNat ≤ (2 ^ 32 - 1) * (2 ^ 32 - 1) :=
      Nat.mul_le_mul (by omega) (by omega)
    have tv := add_value (factor * limb.setWidth 64) carry (by rw [pm]; rw [two_32] at *; rw [two_64]; omega)
    rw [pm] at tv
    simp only [scaleChain]
    generalize factor * limb.setWidth 64 + carry = total at tv ⊢
    have cv : (total >>> 32).toNat = total.toNat / 2 ^ 32 := by
      rw [BitVec.toNat_ushiftRight, Nat.shiftRight_eq_div_pow]
    have cl : (total >>> 32).toNat < 2 ^ 32 := by
      rw [cv, tv]
      apply Nat.div_lt_of_lt_mul
      rw [two_32] at *
      omega
    obtain ⟨i1, i2⟩ := ih (total >>> 32) cl
    refine ⟨?_, by simp [i2]⟩
    simp only [value, low_limb, i1, cv, tv]
    generalize value rest = vr at *
    generalize factor.toNat = f at *
    generalize limb.toNat = l at *
    generalize carry.toNat = c at *
    have e2 : f * (l + 2 ^ 32 * vr) = f * l + 2 ^ 32 * (f * vr) := by rw [Nat.mul_add, Nat.mul_left_comm]
    rw [e2]
    have d := Nat.div_add_mod (f * l + c) (2 ^ 32)
    generalize f * l = P at *
    generalize f * vr = Q at *
    rw [two_32] at *
    omega

/-- `limbs_combine`: the first side times the size of its factor, and the second side times the size of its factor,
over `count` limbs and one above. Both factors not negative give the sum. Otherwise the side with the factor not
negative less the other gives the difference. -/
def combine (first : List (BitVec 32)) (firstFactor : Int) (second : List (BitVec 32)) (secondFactor : Int)
    (count : Nat) : List (BitVec 32) :=
  if 0 ≤ firstFactor ∧ 0 ≤ secondFactor then
    (addChain (scaleChain (BitVec.ofNat 64 firstFactor.natAbs) (first.take count) 0#64)
      (scaleChain (BitVec.ofNat 64 secondFactor.natAbs) (second.take count) 0#64) 0#64).1
  else if 0 ≤ firstFactor then
    (subChain (scaleChain (BitVec.ofNat 64 firstFactor.natAbs) (first.take count) 0#64)
      (scaleChain (BitVec.ofNat 64 secondFactor.natAbs) (second.take count) 0#64) 0#64).1
  else
    (subChain (scaleChain (BitVec.ofNat 64 secondFactor.natAbs) (second.take count) 0#64)
      (scaleChain (BitVec.ofNat 64 firstFactor.natAbs) (first.take count) 0#64) 0#64).1

/-- A factor below `2 ^ 32` in size, as the word of its size. -/
theorem factor_word (f : Int) (hf1 : -2 ^ 32 < f) (hf2 : f < 2 ^ 32) :
    (BitVec.ofNat 64 f.natAbs).toNat = f.natAbs ∧ f.natAbs < 2 ^ 32 := by
  have : f.natAbs < 2 ^ 32 := by omega
  refine ⟨?_, this⟩
  rw [BitVec.toNat_ofNat]
  apply Nat.mod_eq_of_lt
  rw [two_32] at this
  rw [two_64]
  omega

/-- The combine of two factors below `2 ^ 32` in size, not both negative, gives the combination where that lies in
`count + 1` limbs. -/
theorem combine_value (first second : List (BitVec 32)) (f s : Int) (count : Nat) (hc1 : count ≤ first.length)
    (hc2 : count ≤ second.length) (hf1 : -2 ^ 32 < f) (hf2 : f < 2 ^ 32) (hs1 : -2 ^ 32 < s) (hs2 : s < 2 ^ 32)
    (hsign : 0 ≤ f ∨ 0 ≤ s) (h0 : 0 ≤ f * value (first.take count) + s * value (second.take count))
    (hlt : f * value (first.take count) + s * value (second.take count) < ((2 ^ (32 * (count + 1)) : Nat) : Int)) :
    (value (combine first f second s count) : Int) = f * value (first.take count) + s * value (second.take count) ∧
      (combine first f second s count).length = count + 1 := by
  obtain ⟨fw, fl⟩ := factor_word f hf1 hf2
  obtain ⟨sw, sl⟩ := factor_word s hs1 hs2
  have lf : (first.take count).length = count := by rw [List.length_take]; omega
  have ls : (second.take count).length = count := by rw [List.length_take]; omega
  obtain ⟨a1, a2⟩ := scaleChain_value (BitVec.ofNat 64 f.natAbs) (by rw [fw]; exact fl) (first.take count) 0#64
    (by decide)
  obtain ⟨b1, b2⟩ := scaleChain_value (BitVec.ofNat 64 s.natAbs) (by rw [sw]; exact sl) (second.take count) 0#64
    (by decide)
  rw [fw] at a1
  rw [lf] at a2
  rw [sw] at b1
  rw [ls] at b2
  simp only [BitVec.toNat_ofNat, Nat.zero_mod, Nat.add_zero] at a1 b1
  unfold combine
  generalize scaleChain (BitVec.ofNat 64 f.natAbs) (first.take count) 0#64 = A at a1 a2
  generalize scaleChain (BitVec.ofNat 64 s.natAbs) (second.take count) 0#64 = B at b1 b2
  generalize value (first.take count) = F at *
  generalize value (second.take count) = G at *
  have vA := value_lt A
  have vB := value_lt B
  rw [a2] at vA
  rw [b2] at vB
  by_cases c1 : 0 ≤ f ∧ 0 ≤ s
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c1)]
    obtain ⟨-, k2, k3⟩ := addChain_value A B 0#64 (by rw [a2, b2]) (by decide)
    rw [a2] at k2 k3
    generalize 2 ^ (32 * (count + 1)) = M at *
    refine ⟨?_, k2⟩
    have ef : (f.natAbs : Int) = f := Int.natAbs_of_nonneg c1.1
    have es : (s.natAbs : Int) = s := Int.natAbs_of_nonneg c1.2
    have e : ((f.natAbs * F + s.natAbs * G : Nat) : Int) = f * F + s * G := by
      push_cast
      rw [ef, es]
    have lt : f.natAbs * F + s.natAbs * G < M := by omega
    simp only [BitVec.toNat_ofNat, Nat.zero_mod, Nat.add_zero] at k3
    rw [a1, b1] at k3
    have k4 : (addChain A B 0#64).2.toNat = 0 := by
      by_cases z : (addChain A B 0#64).2.toNat = 0
      · exact z
      · have : M ≤ M * (addChain A B 0#64).2.toNat := Nat.le_mul_of_pos_right _ (by omega)
        omega
    rw [k4, Nat.mul_zero, Nat.add_zero] at k3
    rw [k3, e]
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c1)]
    by_cases c2 : 0 ≤ f
    · rw [ite_eq_left_of_eq_true _ _ (eq_true c2)]
      have sn : s < 0 := by omega
      obtain ⟨k1, k2, k3⟩ := subChain_value A B 0#64 (by rw [a2, b2]) (by decide)
      rw [a2] at k2 k3
      have vr := value_lt (subChain A B 0#64).1
      rw [k2] at vr
      generalize 2 ^ (32 * (count + 1)) = M at *
      refine ⟨?_, k2⟩
      have ef : (f.natAbs : Int) = f := Int.natAbs_of_nonneg c2
      have es : (s.natAbs : Int) = -s := Int.ofNat_natAbs_of_nonpos (by omega)
      have ge : s.natAbs * G ≤ f.natAbs * F := by
        have e : ((f.natAbs * F : Nat) : Int) - ((s.natAbs * G : Nat) : Int) = f * F + s * G := by
          push_cast
          rw [ef, es, Int.neg_mul]
          omega
        omega
      simp only [BitVec.toNat_ofNat, Nat.zero_mod, Nat.add_zero] at k3
      rw [a1, b1] at k3
      have k4 : (subChain A B 0#64).2.toNat = 0 := by
        rcases bit_cases _ k1 with z | z
        · exact z
        · rw [z, Nat.mul_one] at k3
          omega
      rw [k4, Nat.mul_zero, Nat.add_zero] at k3
      have e : ((value (subChain A B 0#64).1 : Nat) : Int) = (f.natAbs * F : Nat) - (s.natAbs * G : Nat) := by omega
      rw [e]
      push_cast
      rw [ef, es, Int.neg_mul]
      omega
    · rw [ite_eq_right_of_eq_false _ _ (eq_false c2)]
      have sp : 0 ≤ s := by omega
      obtain ⟨k1, k2, k3⟩ := subChain_value B A 0#64 (by rw [a2, b2]) (by decide)
      rw [b2] at k2 k3
      have vr := value_lt (subChain B A 0#64).1
      rw [k2] at vr
      generalize 2 ^ (32 * (count + 1)) = M at *
      refine ⟨?_, k2⟩
      have es : (s.natAbs : Int) = s := Int.natAbs_of_nonneg sp
      have ef : (f.natAbs : Int) = -f := Int.ofNat_natAbs_of_nonpos (by omega)
      have ge : f.natAbs * F ≤ s.natAbs * G := by
        have e : ((s.natAbs * G : Nat) : Int) - ((f.natAbs * F : Nat) : Int) = f * F + s * G := by
          push_cast
          rw [ef, es, Int.neg_mul]
          omega
        omega
      simp only [BitVec.toNat_ofNat, Nat.zero_mod, Nat.add_zero] at k3
      rw [a1, b1] at k3
      have k4 : (subChain B A 0#64).2.toNat = 0 := by
        rcases bit_cases _ k1 with z | z
        · exact z
        · rw [z, Nat.mul_one] at k3
          omega
      rw [k4, Nat.mul_zero, Nat.add_zero] at k3
      have e : ((value (subChain B A 0#64).1 : Nat) : Int) = (s.natAbs * G : Nat) - (f.natAbs * F : Nat) := by omega
      rw [e]
      push_cast
      rw [ef, es, Int.neg_mul]
      omega

/-- The writes of a combine into a buffer: `count + 1` limbs, then 0 up to `range`, then the buffer as it was. -/
def fill (buffer written : List (BitVec 32)) (count range : Nat) : List (BitVec 32) :=
  written ++ List.replicate (range - (count + 1)) 0#32 ++ buffer.drop (max range (count + 1))

/-- A buffer below `2 ^ (32 * range)` takes the value of the writes, and keeps its length. -/
theorem fill_facts (buffer written : List (BitVec 32)) (count range : Nat) (hw : written.length = count + 1)
    (hc : count + 1 ≤ buffer.length) (hr : range ≤ buffer.length) (hv : value buffer < 2 ^ (32 * range)) :
    value (fill buffer written count range) = value written ∧
      (fill buffer written count range).length = buffer.length := by
  unfold fill
  have d : value (buffer.drop (max range (count + 1))) = 0 := by
    rw [value_drop]
    apply Nat.div_eq_of_lt
    exact Nat.lt_of_lt_of_le hv (Nat.pow_le_pow_right (by decide) (by omega))
  refine ⟨?_, ?_⟩
  · rw [value_append, value_append, value_replicate, d]
    simp
  · simp only [List.length_append, List.length_replicate, List.length_drop, hw]
    omega

/-- Cofactors of determinant 1 or -1 keep the gcd. -/
theorem gcd_unimodular (u v U V : Nat) (a b c d : Int) (hU : (U : Int) = a * u + b * v)
    (hV : (V : Int) = c * u + d * v) (det : a * d - b * c = 1 ∨ a * d - b * c = -1) : Nat.gcd U V = Nat.gcd u v := by
  have back1 : (a * d - b * c) * u = d * U - b * V := by rw [hU, hV]; grind
  have back2 : (a * d - b * c) * v = a * V - c * U := by rw [hU, hV]; grind
  apply Nat.dvd_antisymm
  · have g1 : ((Nat.gcd U V : Nat) : Int) ∣ U := Int.natCast_dvd_natCast.mpr (Nat.gcd_dvd_left U V)
    have g2 : ((Nat.gcd U V : Nat) : Int) ∣ V := Int.natCast_dvd_natCast.mpr (Nat.gcd_dvd_right U V)
    have k1 : ((Nat.gcd U V : Nat) : Int) ∣ (a * d - b * c) * u := by
      rw [back1]
      exact Int.dvd_sub (Int.dvd_trans g1 (Int.dvd_mul_left _ _)) (Int.dvd_trans g2 (Int.dvd_mul_left _ _))
    have k2 : ((Nat.gcd U V : Nat) : Int) ∣ (a * d - b * c) * v := by
      rw [back2]
      exact Int.dvd_sub (Int.dvd_trans g2 (Int.dvd_mul_left _ _)) (Int.dvd_trans g1 (Int.dvd_mul_left _ _))
    apply Nat.dvd_gcd
    · apply Int.natCast_dvd_natCast.mp
      rcases det with e | e <;> rw [e] at k1 <;> simpa using k1
    · apply Int.natCast_dvd_natCast.mp
      rcases det with e | e <;> rw [e] at k2 <;> simpa using k2
  · have g1 : ((Nat.gcd u v : Nat) : Int) ∣ u := Int.natCast_dvd_natCast.mpr (Nat.gcd_dvd_left u v)
    have g2 : ((Nat.gcd u v : Nat) : Int) ∣ v := Int.natCast_dvd_natCast.mpr (Nat.gcd_dvd_right u v)
    apply Nat.dvd_gcd
    · apply Int.natCast_dvd_natCast.mp
      rw [hU]
      exact Int.dvd_add (Int.dvd_trans g1 (Int.dvd_mul_left _ _)) (Int.dvd_trans g2 (Int.dvd_mul_left _ _))
    · apply Int.natCast_dvd_natCast.mp
      rw [hV]
      exact Int.dvd_add (Int.dvd_trans g1 (Int.dvd_mul_left _ _)) (Int.dvd_trans g2 (Int.dvd_mul_left _ _))

/-- Euclid in words, the last loop of `orior_exact_gcd`. -/
def wordEuclid : Nat → BitVec 64 → BitVec 64 → BitVec 64
  | 0, larger, _ => larger
  | fuel + 1, larger, smaller => if smaller ≠ 0#64 then wordEuclid fuel smaller (larger % smaller) else larger

/-- Euclid in words with fuel past the smaller word gives the gcd. -/
theorem wordEuclid_spec : ∀ (fuel : Nat) (larger smaller : BitVec 64), smaller.toNat < fuel →
    (wordEuclid fuel larger smaller).toNat = Nat.gcd larger.toNat smaller.toNat := by
  intro fuel
  induction fuel with
  | zero => intro _ _ h; omega
  | succ fuel ih =>
    intro larger smaller h
    unfold wordEuclid
    by_cases z : smaller = 0#64
    · rw [ite_eq_right_of_eq_false _ _ (eq_false (by simpa using z)), z]
      simp
    · rw [ite_eq_left_of_eq_true _ _ (eq_true z)]
      have p : 0 < smaller.toNat := by
        have : smaller.toNat ≠ 0 := fun e => z (BitVec.eq_of_toNat_eq (by simpa using e))
        omega
      have m : (larger % smaller).toNat < smaller.toNat := by
        rw [BitVec.toNat_umod]
        exact Nat.mod_lt _ p
      rw [ih smaller (larger % smaller) (by omega), BitVec.toNat_umod]
      exact (Nat.gcd_comm _ _).trans ((Nat.gcd_rec _ _).symm.trans (Nat.gcd_comm _ _))

/-! ## The outer loop of the gcd -/

/-- A magnitude of `n` limbs lies below `2 ^ (32 * used)`, with `used` from `limbs_used`. -/
theorem used_value (limbs : List (BitVec 32)) (n : Nat) (hl : limbs.length = n) :
    value limbs < 2 ^ (32 * usedAt limbs n) := by
  obtain ⟨u1, u2, -⟩ := used_facts limbs n (by omega)
  rw [List.take_of_length_le (by omega)] at u2
  rw [u2]
  have := value_lt (limbs.take (usedAt limbs n))
  rw [List.length_take] at this
  exact Nat.lt_of_lt_of_le this (Nat.pow_le_pow_right (by decide) (by omega))

/-- A magnitude reaches `2 ^ (32 * (used - 1))`, with `used` from `limbs_used` above 0. -/
theorem used_low (limbs : List (BitVec 32)) (n : Nat) (hl : limbs.length = n) (hu : 0 < usedAt limbs n) :
    2 ^ (32 * (usedAt limbs n - 1)) ≤ value limbs := by
  obtain ⟨u1, u2, u3⟩ := used_facts limbs n (by omega)
  rw [List.take_of_length_le (by omega)] at u2
  rw [u2]
  exact value_top limbs _ hu (by omega) (u3 hu)

/-- More than two used limbs is a magnitude of `2 ^ 64` or more. -/
theorem used_three (limbs : List (BitVec 32)) (n : Nat) (hl : limbs.length = n) :
    2 < usedAt limbs n ↔ 2 ^ 64 ≤ value limbs := by
  constructor
  · intro h
    exact Nat.le_trans (Nat.pow_le_pow_right (by decide) (by omega)) (used_low limbs n hl (by omega))
  · intro h
    have v := used_value limbs n hl
    apply Classical.byContradiction
    intro c
    have : 2 ^ (32 * usedAt limbs n) ≤ 2 ^ 64 := Nat.pow_le_pow_right (by decide) (by omega)
    omega

/-- The bit length of a magnitude of `used` limbs: `(used - 1) * 32` and the bits of the top used limb. -/
def topBits (limbs : List (BitVec 32)) (used : Nat) : Nat :=
  (used - 1) * 32 + (32 - leadingZeros (limbs.getD (used - 1) 0) 32)

/-- The first state of the word loop: the 32 bits of each side from the bit length of the larger less 32. -/
def firstHeads (larger smaller : List (BitVec 32)) (count : Nat) : Heads :=
  ⟨1, 0, 0, 1, ((window larger (usedAt larger count) (topBits larger (usedAt larger count) - 32)).toNat : Int),
    ((window smaller (usedAt smaller count) (topBits larger (usedAt larger count) - 32)).toNat : Int)⟩

/-- The word loop of `orior_exact_gcd` on the heads of the pair. -/
def pairHeads (larger smaller : List (BitVec 32)) (count : Nat) : Heads :=
  wordSteps (2 ^ 33) (firstHeads larger smaller count)

/-- The outer loop of `orior_exact_gcd`. It holds the pair `larger`, `smaller` and the other pair `first`, `second`,
each with the range past which it is 0. While the smaller has more than two used limbs, the cofactors of the word
loop give the next pair. Where the word loop takes no step, one long division gives it. -/
def gcdLoop (width : Nat) (divide : List (BitVec 32) → List (BitVec 32) → List (BitVec 32) × List (BitVec 32)) :
    Nat → List (BitVec 32) → List (BitVec 32) → List (BitVec 32) → List (BitVec 32) → Nat → Nat → Nat → Nat →
      List (BitVec 32) × List (BitVec 32)
  | 0, larger, smaller, _, _, _, _, _, _ => (larger, smaller)
  | fuel + 1, larger, smaller, first, second, largerRange, smallerRange, firstRange, secondRange =>
    if 2 < usedAt smaller (width + 1) then
      if (pairHeads larger smaller (width + 1)).secondU = 0 then
        gcdLoop width divide fuel smaller ((divide (larger.take width) (smaller.take width)).2 ++ second.drop width)
          larger smaller (width + 1) (width + 1) largerRange smallerRange
      else
        gcdLoop width divide fuel
          (fill first (combine larger (pairHeads larger smaller (width + 1)).firstU smaller
            (pairHeads larger smaller (width + 1)).secondU (usedAt larger (width + 1))) (usedAt larger (width + 1))
            firstRange)
          (fill second (combine larger (pairHeads larger smaller (width + 1)).firstV smaller
            (pairHeads larger smaller (width + 1)).secondV (usedAt larger (width + 1))) (usedAt larger (width + 1))
            secondRange)
          larger smaller (usedAt larger (width + 1) + 1) (usedAt larger (width + 1) + 1) largerRange smallerRange
    else (larger, smaller)

/-- What holds of the outer loop. The four buffers have `width + 1` limbs and lie below `2 ^ (32 * width)`. Each lies
below `2 ^ (32 * range)`, with its range at most `width + 1`. The pair is in order, and its gcd is `G`. -/
structure Pair (width G : Nat) (larger smaller first second : List (BitVec 32))
    (largerRange smallerRange firstRange secondRange : Nat) : Prop where
  lengths : larger.length = width + 1 ∧ smaller.length = width + 1 ∧ first.length = width + 1 ∧
    second.length = width + 1
  tops : value larger < 2 ^ (32 * width) ∧ value first < 2 ^ (32 * width) ∧ value second < 2 ^ (32 * width)
  order : value smaller ≤ value larger
  ranges : largerRange ≤ width + 1 ∧ smallerRange ≤ width + 1 ∧ firstRange ≤ width + 1 ∧ secondRange ≤ width + 1
  belows : value larger < 2 ^ (32 * largerRange) ∧ value smaller < 2 ^ (32 * smallerRange) ∧
    value first < 2 ^ (32 * firstRange) ∧ value second < 2 ^ (32 * secondRange)
  gcd : Nat.gcd (value larger) (value smaller) = G

/-- The long division of the outer loop keeps `Pair`, and the smaller falls. -/
theorem divideStep_spec (width G : Nat)
    (divide : List (BitVec 32) → List (BitVec 32) → List (BitVec 32) × List (BitVec 32)) (hd : Divides width divide)
    (larger smaller first second : List (BitVec 32)) (lr sr fr tr : Nat)
    (hp : Pair width G larger smaller first second lr sr fr tr) (hv : 0 < value smaller) :
    Pair width G smaller ((divide (larger.take width) (smaller.take width)).2 ++ second.drop width) larger smaller
        (width + 1) (width + 1) lr sr ∧
      value ((divide (larger.take width) (smaller.take width)).2 ++ second.drop width) < value smaller := by
  obtain ⟨⟨l1, l2, l3, l4⟩, ⟨t1, t2, t3⟩, ord, ⟨r1, r2, r3, r4⟩, ⟨b1, b2, b3, b4⟩, gG⟩ := hp
  have tS0 : value smaller < 2 ^ (32 * width) := Nat.lt_of_le_of_lt ord t1
  have tL : value (larger.take width) = value larger := by
    rw [value_take_mod larger width (by omega), Nat.mod_eq_of_lt t1]
  have tS : value (smaller.take width) = value smaller := by
    rw [value_take_mod smaller width (by omega), Nat.mod_eq_of_lt tS0]
  obtain ⟨-, q2, -, q4⟩ := hd (larger.take width) (smaller.take width) (by rw [List.length_take]; omega)
    (by rw [List.length_take]; omega) (by rw [tS]; exact hv)
  rw [tL, tS] at q2
  have d0 : value (second.drop width) = 0 := by rw [value_drop]; exact Nat.div_eq_of_lt t3
  have rv : value ((divide (larger.take width) (smaller.take width)).2 ++ second.drop width) =
      value larger % value smaller := by rw [value_append, d0, Nat.mul_zero, Nat.add_zero, q2]
  have rl : ((divide (larger.take width) (smaller.take width)).2 ++ second.drop width).length = width + 1 := by
    rw [List.length_append, q4, List.length_drop]
    omega
  have ml := Nat.mod_lt (value larger) hv
  have pw : 2 ^ (32 * width) ≤ 2 ^ (32 * (width + 1)) := Nat.pow_le_pow_right (by decide) (by omega)
  refine ⟨⟨⟨l2, rl, l1, l2⟩, ⟨tS0, t1, tS0⟩, by rw [rv]; exact Nat.le_of_lt ml, ⟨by omega, by omega, r1, r2⟩,
    ⟨by omega, by rw [rv]; omega, b1, b2⟩, ?_⟩, by rw [rv]; exact ml⟩
  rw [rv]
  exact (Nat.gcd_comm _ _).trans ((Nat.gcd_rec _ _).symm.trans ((Nat.gcd_comm _ _).trans gG))

/-- The step of the cofactors keeps `Pair`, and the smaller falls. This holds where the smaller has more than two
used limbs and the word loop takes a step. -/
theorem combineStep_spec (width G : Nat) (larger smaller first second : List (BitVec 32)) (lr sr fr tr : Nat)
    (hp : Pair width G larger smaller first second lr sr fr tr) (h3 : 2 < usedAt smaller (width + 1))
    (hb : ¬(pairHeads larger smaller (width + 1)).secondU = 0) :
    Pair width G
        (fill first (combine larger (pairHeads larger smaller (width + 1)).firstU smaller
          (pairHeads larger smaller (width + 1)).secondU (usedAt larger (width + 1))) (usedAt larger (width + 1)) fr)
        (fill second (combine larger (pairHeads larger smaller (width + 1)).firstV smaller
          (pairHeads larger smaller (width + 1)).secondV (usedAt larger (width + 1))) (usedAt larger (width + 1)) tr)
        larger smaller (usedAt larger (width + 1) + 1) (usedAt larger (width + 1) + 1) lr sr ∧
      value (fill second (combine larger (pairHeads larger smaller (width + 1)).firstV smaller
          (pairHeads larger smaller (width + 1)).secondV (usedAt larger (width + 1))) (usedAt larger (width + 1)) tr) <
        value smaller := by
  obtain ⟨⟨l1, l2, l3, l4⟩, ⟨t1, t2, t3⟩, ord, ⟨r1, r2, r3, r4⟩, ⟨b1, b2, b3, b4⟩, gG⟩ := hp
  have s64 := (used_three smaller (width + 1) l2).mp h3
  have Lpos : 0 < value larger := by omega
  have u1 := (used_bounds larger (width + 1) l1 Lpos).1
  have Lu := used_value larger (width + 1) l1
  have Llow := used_low larger (width + 1) l1 u1
  have Su := used_value smaller (width + 1) l2
  obtain ⟨z1, z2, z3⟩ := bitLength_bounds larger (width + 1) l1 u1
  generalize hlu : usedAt larger (width + 1) = lu at *
  have luw : lu ≤ width := by
    apply Classical.byContradiction
    intro c
    have : 2 ^ (32 * width) ≤ 2 ^ (32 * (lu - 1)) := Nat.pow_le_pow_right (by decide) (by omega)
    omega
  have tb : topBits larger lu = lu * 32 - leadingZeros (larger.getD (lu - 1) 0) 32 := by
    unfold topBits
    omega
  generalize leadingZeros (larger.getD (lu - 1) 0) 32 = lz at z1 z2 z3 tb
  have t65 : 65 ≤ lu * 32 - lz := by
    apply Classical.byContradiction
    intro c
    have : 2 ^ (lu * 32 - lz) ≤ 2 ^ 64 := Nat.pow_le_pow_right (by decide) (by omega)
    omega
  have tbs : topBits larger lu - 32 = lu * 32 - lz - 32 := by omega
  generalize lu * 32 - lz - 32 = s at tbs
  rw [show lu * 32 - lz = s + 32 by omega, Nat.pow_add] at z3
  rw [show lu * 32 - lz - 1 = s + 31 by omega, Nat.pow_add] at z2
  have xlt : value larger / 2 ^ s < 2 ^ 32 := Nat.div_lt_of_lt_mul z3
  have xge : 2 ^ 31 ≤ value larger / 2 ^ s :=
    (Nat.le_div_iff_mul_le (Nat.two_pow_pos s)).mpr (by rw [Nat.mul_comm]; exact z2)
  have yx : value smaller / 2 ^ s ≤ value larger / 2 ^ s := Nat.div_le_div_right ord
  have wx : (window larger lu s).toNat = value larger / 2 ^ s := by
    rw [window_value larger lu s Lu, Nat.mod_eq_of_lt xlt]
  have wy : (window smaller (usedAt smaller (width + 1)) s).toNat = value smaller / 2 ^ s := by
    rw [window_value smaller _ s Su, Nat.mod_eq_of_lt (by omega)]
  have ph : pairHeads larger smaller (width + 1) =
      wordSteps (2 ^ 33) ⟨1, 0, 0, 1, ((value larger / 2 ^ s : Nat) : Int), ((value smaller / 2 ^ s : Nat) : Int)⟩ := by
    unfold pairHeads firstHeads
    rw [hlu, tbs, wx, wy]
  rw [ph] at hb ⊢
  have dL := Nat.div_add_mod (value larger) (2 ^ s)
  have dS := Nat.div_add_mod (value smaller) (2 ^ s)
  have mL := Nat.mod_lt (value larger) (Nat.two_pow_pos s)
  have mS := Nat.mod_lt (value smaller) (Nat.two_pow_pos s)
  have P1 := Nat.two_pow_pos s
  generalize value larger / 2 ^ s = X at *
  generalize value smaller / 2 ^ s = Y at *
  generalize value larger % 2 ^ s = EU at *
  generalize value smaller % 2 ^ s = EV at *
  generalize 2 ^ s = P at *
  have st := lehmer_start (X : Int) Y (value larger) (value smaller) (by omega) (by omega) (by omega) (by omega)
    (by omega) (by omega)
  obtain ⟨w1, w2, -⟩ := wordSteps_spec X Y P EU EV (value larger) (value smaller) (by omega) (by omega) (by omega)
    (by omega) (by omega) (by omega) (by omega) (by exact_mod_cast dL.symm) (by exact_mod_cast dS.symm) (2 ^ 33) _ st
  generalize wordSteps (2 ^ 33) ⟨1, 0, 0, 1, (X : Int), (Y : Int)⟩ = w at w1 w2 hb ⊢
  have prog : w.smallerOf (value larger) (value smaller) < value smaller := by
    rcases w2 with e | e
    · rw [e] at hb
      exact absurd rfl hb
    · simp only [Heads.smallerOf] at e ⊢
      omega
  obtain ⟨sg, -, -, -, -, ⟨fa1, fa2, fb1, fb2, fc1, fc2, fd1, fd2⟩, ⟨v0, vU, Uu⟩⟩ := w1
  simp only [Heads.smallerOf, Heads.largerOf] at v0 vU Uu prog
  have tL : value (larger.take lu) = value larger := by
    rw [value_take_mod larger lu (by omega), Nat.mod_eq_of_lt Lu]
  have tS : value (smaller.take lu) = value smaller := by
    rw [value_take_mod smaller lu (by omega), Nat.mod_eq_of_lt (Nat.lt_of_le_of_lt ord Lu)]
  have pw : ((value larger : Nat) : Int) < ((2 ^ (32 * (lu + 1)) : Nat) : Int) := by
    exact_mod_cast Nat.lt_of_lt_of_le Lu (Nat.pow_le_pow_right (by decide) (by omega))
  have so1 : 0 ≤ w.firstU ∨ 0 ≤ w.secondU := by
    rcases sg with ⟨h, -⟩ | ⟨-, h, -⟩
    · exact Or.inl h
    · exact Or.inr h
  have so2 : 0 ≤ w.firstV ∨ 0 ≤ w.secondV := by
    rcases sg with ⟨-, -, -, h, -⟩ | ⟨-, -, h, -⟩
    · exact Or.inr h
    · exact Or.inl h
  have det : w.firstU * w.secondV - w.secondU * w.firstV = 1 ∨ w.firstU * w.secondV - w.secondU * w.firstV = -1 := by
    rcases sg with ⟨-, -, -, -, h⟩ | ⟨-, -, -, -, h⟩
    · exact Or.inl h
    · exact Or.inr h
  obtain ⟨c1, c1l⟩ := combine_value larger smaller w.firstU w.secondU lu (by omega) (by omega) fa1 fa2 fb1 fb2 so1
    (by rw [tL, tS]; omega) (by rw [tL, tS]; omega)
  obtain ⟨c2, c2l⟩ := combine_value larger smaller w.firstV w.secondV lu (by omega) (by omega) fc1 fc2 fd1 fd2 so2
    (by rw [tL, tS]; omega) (by rw [tL, tS]; omega)
  rw [tL, tS] at c1 c2
  generalize combine larger w.firstU smaller w.secondU lu = C1 at c1 c1l ⊢
  generalize combine larger w.firstV smaller w.secondV lu = C2 at c2 c2l ⊢
  obtain ⟨f1, f1l⟩ := fill_facts first C1 lu fr c1l (by omega) (by omega) b3
  obtain ⟨f2, f2l⟩ := fill_facts second C2 lu tr c2l (by omega) (by omega) b4
  have v1 := value_lt C1
  have v2 := value_lt C2
  rw [c1l] at v1
  rw [c2l] at v2
  have g := gcd_unimodular (value larger) (value smaller) (value C1) (value C2) w.firstU w.secondU w.firstV w.secondV
    c1 c2 det
  have UL : value C1 ≤ value larger := by omega
  have VU : value C2 ≤ value C1 := by omega
  refine ⟨⟨⟨by rw [f1l, l3], by rw [f2l, l4], l1, l2⟩, ⟨by rw [f1]; exact Nat.lt_of_le_of_lt UL t1, t1,
    Nat.lt_of_le_of_lt ord t1⟩, by rw [f1, f2]; exact VU, ⟨by omega, by omega, r1, r2⟩,
    ⟨by rw [f1]; exact v1, by rw [f2]; exact v2, b1, b2⟩, by rw [f1, f2, g, gG]⟩, ?_⟩
  rw [f2]
  omega

/-- What the outer loop ends with: two buffers of `width + 1` limbs in order, below `2 ^ (32 * width)`, with the gcd
`G`, and at most two used limbs in the smaller. -/
def Ends (width G : Nat) (out : List (BitVec 32) × List (BitVec 32)) : Prop :=
  out.1.length = width + 1 ∧ out.2.length = width + 1 ∧ value out.2 ≤ value out.1 ∧ value out.1 < 2 ^ (32 * width) ∧
    Nat.gcd (value out.1) (value out.2) = G ∧ usedAt out.2 (width + 1) ≤ 2

/-- The outer loop with fuel past the smaller ends by its test, with the gcd of the pair that it began with. -/
theorem gcdLoop_spec (width G : Nat)
    (divide : List (BitVec 32) → List (BitVec 32) → List (BitVec 32) × List (BitVec 32)) (hd : Divides width divide) :
    ∀ (fuel : Nat) (larger smaller first second : List (BitVec 32)) (lr sr fr tr : Nat),
      Pair width G larger smaller first second lr sr fr tr → value smaller < fuel →
        Ends width G (gcdLoop width divide fuel larger smaller first second lr sr fr tr) := by
  intro fuel
  induction fuel with
  | zero => intro _ _ _ _ _ _ _ _ _ h; omega
  | succ fuel ih =>
    intro larger smaller first second lr sr fr tr hp hf
    unfold gcdLoop
    by_cases h3 : 2 < usedAt smaller (width + 1)
    · rw [ite_eq_left_of_eq_true _ _ (eq_true h3)]
      have s64 := (used_three smaller (width + 1) hp.1.2.1).mp h3
      by_cases hb : (pairHeads larger smaller (width + 1)).secondU = 0
      · rw [ite_eq_left_of_eq_true _ _ (eq_true hb)]
        obtain ⟨n1, n2⟩ := divideStep_spec width G divide hd larger smaller first second lr sr fr tr hp (by omega)
        exact ih _ _ _ _ _ _ _ _ n1 (by omega)
      · rw [ite_eq_right_of_eq_false _ _ (eq_false hb)]
        obtain ⟨n1, n2⟩ := combineStep_spec width G larger smaller first second lr sr fr tr hp h3 hb
        exact ih _ _ _ _ _ _ _ _ n1 (by omega)
    · rw [ite_eq_right_of_eq_false _ _ (eq_false h3)]
      obtain ⟨⟨l1, l2, -, -⟩, ⟨t1, -, -⟩, ord, -, -, gG⟩ := hp
      exact ⟨l1, l2, ord, t1, gG, by show usedAt smaller (width + 1) ≤ 2; omega⟩

/-! ## The end of the gcd -/

/-- The two low limbs as one word: `limb[1] << 32 | limb[0]`. -/
def joinWord (limbs : List (BitVec 32)) : BitVec 64 :=
  (limbs.getD 1 0).setWidth 64 <<< 32 ||| (limbs.getD 0 0).setWidth 64

/-- The word of a magnitude below `2 ^ 64` is the magnitude. -/
theorem joinWord_value (limbs : List (BitVec 32)) (h : value limbs < 2 ^ 64) :
    (joinWord limbs).toNat = value limbs := by
  unfold joinWord
  rw [join_value _ _ (by rw [widen_value]; exact BitVec.isLt _) (by rw [widen_value]; exact BitVec.isLt _),
    widen_value, widen_value, value_digit, value_digit]
  unfold digit
  have m : value limbs % (2 ^ 32 * 2 ^ 32) = value limbs % 2 ^ 32 + 2 ^ 32 * (value limbs / 2 ^ 32 % 2 ^ 32) :=
    Nat.mod_mul
  rw [← Nat.pow_add, Nat.mod_eq_of_lt h] at m
  simp only [Nat.mul_zero, Nat.pow_zero, Nat.div_one, Nat.mul_one]
  rw [two_32] at m ⊢
  omega

/-- The word in the low limbs of the width, and 0 above: limb 1 only where the width has it. -/
def wordLimbs (word : BitVec 64) (width : Nat) : List (BitVec 32) :=
  [(word &&& mask).setWidth 32, (word >>> 32).setWidth 32].take width ++ List.replicate (width - 2) 0#32

/-- A word below `2 ^ (32 * width)` in the limbs of the width keeps its value. -/
theorem wordLimbs_value (word : BitVec 64) (width : Nat) (hw : 1 ≤ width) (hv : word.toNat < 2 ^ (32 * width)) :
    value (wordLimbs word width) = word.toNat ∧ (wordLimbs word width).length = width := by
  have lo : ((word &&& mask).setWidth 32).toNat = word.toNat % 2 ^ 32 := low_limb word
  have hi : ((word >>> 32).setWidth 32).toNat = word.toNat / 2 ^ 32 := by
    have sv : (word >>> 32).toNat = word.toNat / 2 ^ 32 := by
      rw [BitVec.toNat_ushiftRight, Nat.shiftRight_eq_div_pow]
    rw [narrow_value _ (by rw [sv]; exact Nat.div_lt_of_lt_mul (by rw [← Nat.pow_add]; exact word.isLt)), sv]
  unfold wordLimbs
  rcases Nat.lt_or_ge width 2 with h | h
  · have w1 : width = 1 := by omega
    subst w1
    have hv' : word.toNat < 2 ^ 32 := by simpa using hv
    have e : [(word &&& mask).setWidth 32, (word >>> 32).setWidth 32].take 1 ++ List.replicate (1 - 2) 0#32 =
        [(word &&& mask).setWidth 32] := rfl
    rw [e]
    refine ⟨?_, rfl⟩
    simp only [value, lo, Nat.mul_zero, Nat.add_zero]
    exact Nat.mod_eq_of_lt hv'
  · rw [List.take_of_length_le (by simp; omega)]
    refine ⟨?_, by simp; omega⟩
    rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero]
    simp only [value, lo, hi, Nat.mul_zero, Nat.add_zero]
    exact Nat.mod_add_div _ _

/-- The end of `orior_exact_gcd`. Where the smaller is not 0, one long division and Euclid in words give the gcd in
the low limbs. Otherwise the larger is the gcd. -/
def gcdTail (width : Nat) (divide : List (BitVec 32) → List (BitVec 32) → List (BitVec 32) × List (BitVec 32))
    (larger smaller : List (BitVec 32)) : List (BitVec 32) :=
  if joinWord smaller ≠ 0#64 then
    wordLimbs (wordEuclid (2 ^ 64) (joinWord smaller)
      (joinWord ((divide (larger.take width) (smaller.take width)).2 ++ [0#32]))) width
  else larger.take width

/-- The end gives the gcd in `width` limbs. -/
theorem gcdTail_spec (width G : Nat)
    (divide : List (BitVec 32) → List (BitVec 32) → List (BitVec 32) × List (BitVec 32)) (hd : Divides width divide)
    (hw : 1 ≤ width) (larger smaller : List (BitVec 32)) (l1 : larger.length = width + 1)
    (l2 : smaller.length = width + 1) (ord : value smaller ≤ value larger) (t1 : value larger < 2 ^ (32 * width))
    (gG : Nat.gcd (value larger) (value smaller) = G) (u2 : usedAt smaller (width + 1) ≤ 2) :
    value (gcdTail width divide larger smaller) = G ∧ (gcdTail width divide larger smaller).length = width := by
  have s64 : value smaller < 2 ^ 64 :=
    Nat.lt_of_lt_of_le (used_value smaller (width + 1) l2) (Nat.pow_le_pow_right (by decide) (by omega))
  have jw := joinWord_value smaller s64
  have tL : value (larger.take width) = value larger := by
    rw [value_take_mod larger width (by omega), Nat.mod_eq_of_lt t1]
  unfold gcdTail
  by_cases z : value smaller = 0
  · have j0 : joinWord smaller = 0#64 := BitVec.eq_of_toNat_eq (by rw [jw, z]; rfl)
    rw [ite_eq_right_of_eq_false _ _ (eq_false (by simpa using j0))]
    refine ⟨?_, by rw [List.length_take]; omega⟩
    rw [tL, ← gG, z, Nat.gcd_zero_right]
  · have j0 : joinWord smaller ≠ 0#64 := fun e => z (by rw [← jw, e]; rfl)
    rw [ite_eq_left_of_eq_true _ _ (eq_true j0)]
    have tS : value (smaller.take width) = value smaller := by
      rw [value_take_mod smaller width (by omega), Nat.mod_eq_of_lt (Nat.lt_of_le_of_lt ord t1)]
    obtain ⟨-, q2, -, -⟩ := hd (larger.take width) (smaller.take width) (by rw [List.length_take]; omega)
      (by rw [List.length_take]; omega) (by rw [tS]; omega)
    rw [tL, tS] at q2
    have ml := Nat.mod_lt (value larger) (show 0 < value smaller by omega)
    have v0 : value ((divide (larger.take width) (smaller.take width)).2 ++ [0#32]) = value larger % value smaller := by
      rw [value_append, q2]
      simp [value]
    have rv : (joinWord ((divide (larger.take width) (smaller.take width)).2 ++ [0#32])).toNat =
        value larger % value smaller := by
      rw [joinWord_value _ (by rw [v0]; omega), v0]
    have ge := wordEuclid_spec (2 ^ 64) (joinWord smaller)
      (joinWord ((divide (larger.take width) (smaller.take width)).2 ++ [0#32])) (by rw [rv]; omega)
    rw [rv, jw, (Nat.gcd_comm _ _).trans ((Nat.gcd_rec _ _).symm.trans ((Nat.gcd_comm _ _).trans gG))] at ge
    have Gl : G ≤ value larger := by rw [← gG]; exact Nat.gcd_le_left _ (by omega)
    obtain ⟨k1, k2⟩ := wordLimbs_value _ width hw (by rw [ge]; omega)
    exact ⟨by rw [k1, ge], k2⟩

/-! ## The gcd -/

/-- A limb of 0 above keeps the value. -/
theorem pad_value (limbs : List (BitVec 32)) : value (limbs ++ [0#32]) = value limbs := by
  rw [value_append]
  simp [value]

/-- The first pair of `orior_exact_gcd`: the larger magnitude and the other, each with a limb of 0 above, and two
buffers of 0, all with the full range. -/
def gcdPair (width : Nat) (divide : List (BitVec 32) → List (BitVec 32) → List (BitVec 32) × List (BitVec 32))
    (left right : Exact) : List (BitVec 32) × List (BitVec 32) :=
  gcdLoop width divide (2 ^ (32 * width))
    ((if 0 ≤ compareAt left.limb right.limb width then left.limb else right.limb) ++ [0#32])
    ((if 0 ≤ compareAt left.limb right.limb width then right.limb else left.limb) ++ [0#32])
    (List.replicate (width + 1) 0#32) (List.replicate (width + 1) 0#32) (width + 1) (width + 1) (width + 1) (width + 1)

/-- The first pair meets `Pair` with the gcd of the two magnitudes, and the outer loop ends with that gcd. -/
theorem gcdPair_spec (width : Nat)
    (divide : List (BitVec 32) → List (BitVec 32) → List (BitVec 32) × List (BitVec 32)) (hd : Divides width divide)
    (left right : Exact) (hl : left.limb.length = width) (hr : right.limb.length = width) :
    Ends width (Nat.gcd (value left.limb) (value right.limb)) (gcdPair width divide left right) := by
  have cv := compare_value left.limb right.limb width hl hr
  have vl := value_lt left.limb
  have vr := value_lt right.limb
  rw [hl] at vl
  rw [hr] at vr
  have pw : 2 ^ (32 * width) ≤ 2 ^ (32 * (width + 1)) := Nat.pow_le_pow_right (by decide) (by omega)
  have zl : (List.replicate (width + 1) 0#32).length = width + 1 := List.length_replicate
  have zv : value (List.replicate (width + 1) 0#32) = 0 := value_replicate _
  have p0 := Nat.two_pow_pos (32 * width)
  have p1 := Nat.two_pow_pos (32 * (width + 1))
  unfold gcdPair
  by_cases c : 0 ≤ compareAt left.limb right.limb width
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c), ite_eq_left_of_eq_true _ _ (eq_true c)]
    have o : value right.limb ≤ value left.limb := by
      rw [cv] at c
      unfold order at c
      split at c
      · omega
      · split at c <;> omega
    apply gcdLoop_spec width _ divide hd
    · exact ⟨⟨by simp [hl], by simp [hr], zl, zl⟩, ⟨by rw [pad_value]; exact vl, by rw [zv]; exact p0,
        by rw [zv]; exact p0⟩, by rw [pad_value, pad_value]; exact o, ⟨by omega, by omega, by omega, by omega⟩,
        ⟨by rw [pad_value]; omega, by rw [pad_value]; omega, by rw [zv]; exact p1, by rw [zv]; exact p1⟩,
        by rw [pad_value, pad_value]⟩
    · rw [pad_value]
      omega
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c), ite_eq_right_of_eq_false _ _ (eq_false c)]
    have o : value left.limb ≤ value right.limb := by
      rw [cv] at c
      unfold order at c
      split at c
      · omega
      · split at c <;> omega
    apply gcdLoop_spec width _ divide hd
    · exact ⟨⟨by simp [hr], by simp [hl], zl, zl⟩, ⟨by rw [pad_value]; exact vr, by rw [zv]; exact p0,
        by rw [zv]; exact p0⟩, by rw [pad_value, pad_value]; exact o, ⟨by omega, by omega, by omega, by omega⟩,
        ⟨by rw [pad_value]; omega, by rw [pad_value]; omega, by rw [zv]; exact p1, by rw [zv]; exact p1⟩,
        by rw [pad_value, pad_value, Nat.gcd_comm]⟩
    · rw [pad_value]
      omega

/-- `orior_exact_gcd`: a left of sign 0 gives the right with the sign 0 or 1, and a right of sign 0 gives the left
with the sign 1. `ORIOR_EXACT_WILL_NOT_FIT` comes where the pool cannot meet the scratch. Otherwise the outer loop
and the end give the gcd with the sign 1. -/
def gcdExact (width : Nat) (scratchMet : Bool)
    (divide : List (BitVec 32) → List (BitVec 32) → List (BitVec 32) × List (BitVec 32))
    (left right result : Exact) : Status × Exact :=
  if left.sign = 0 then (.ok, ⟨right.limb, if right.sign = 0 then 0 else 1⟩)
  else if right.sign = 0 then (.ok, ⟨left.limb, 1⟩)
  else if scratchMet = false then (.willNotFit, result)
  else (.ok, settle (gcdTail width divide (gcdPair width divide left right).1 (gcdPair width divide left right).2) 1)

/-- The outcomes that `orior_exact_gcd` allows. Where an integer is 0 or the pool meets the scratch, the call gives
`ORIOR_EXACT_OK` and a `valid` gcd of the two integers. This gcd is 0 or above. Otherwise it gives
`ORIOR_EXACT_WILL_NOT_FIT` and the result as it was. -/
def GcdAnswers (width : Nat) (scratchMet : Bool) (left right result : Exact) (out : Status × Exact) : Prop :=
  ((left.int = 0 ∨ right.int = 0 ∨ scratchMet = true) →
      out.1 = .ok ∧ out.2.valid width ∧ out.2.int = (Int.gcd left.int right.int : Int)) ∧
    (left.int ≠ 0 → right.int ≠ 0 → scratchMet = false → out = (.willNotFit, result))

/-- The size of a `valid` integer is its magnitude. -/
theorem natAbs_valid (width : Nat) (x : Exact) (h : x.valid width) : x.int.natAbs = value x.limb := by
  unfold Exact.int
  rcases valid_cases width x h with ⟨s, v⟩ | ⟨s, v⟩ | ⟨s, v⟩ <;> rw [s] <;> simp [v]

/-- `orior_exact_gcd` with a division that gives each remainder gives the outcomes that it allows. -/
theorem gcdExact_spec (width : Nat) (hw : 1 ≤ width) (scratchMet : Bool)
    (divide : List (BitVec 32) → List (BitVec 32) → List (BitVec 32) × List (BitVec 32)) (hd : Divides width divide)
    (left right result : Exact) (hl : left.valid width) (hr : right.valid width) :
    GcdAnswers width scratchMet left right result (gcdExact width scratchMet divide left right result) := by
  have zl : left.int = 0 ↔ left.sign = 0 := by
    unfold Exact.int
    rcases valid_cases width left hl with ⟨s, v⟩ | ⟨s, v⟩ | ⟨s, v⟩ <;> simp [s] <;> omega
  have zr : right.int = 0 ↔ right.sign = 0 := by
    unfold Exact.int
    rcases valid_cases width right hr with ⟨s, v⟩ | ⟨s, v⟩ | ⟨s, v⟩ <;> simp [s] <;> omega
  have gi : Int.gcd left.int right.int = Nat.gcd (value left.limb) (value right.limb) := by
    unfold Int.gcd
    rw [natAbs_valid width left hl, natAbs_valid width right hr]
  unfold gcdExact
  refine ⟨fun h => ?_, fun h1 h2 h3 => ?_⟩
  · rw [gi]
    by_cases s1 : left.sign = 0
    · rw [ite_eq_left_of_eq_true _ _ (eq_true s1)]
      rw [hl.2.2.mp s1, Nat.gcd_zero_left]
      by_cases s2 : right.sign = 0
      · rw [ite_eq_left_of_eq_true _ _ (eq_true s2)]
        have v2 := hr.2.2.mp s2
        refine ⟨rfl, ⟨hr.1, Or.inr (Or.inl rfl), ⟨fun _ => v2, fun _ => rfl⟩⟩, ?_⟩
        simp [Exact.int, v2]
      · rw [ite_eq_right_of_eq_false _ _ (eq_false s2)]
        refine ⟨rfl, ⟨hr.1, Or.inr (Or.inr rfl), ⟨fun e => by simp at e, fun e => absurd (hr.2.2.mpr e) s2⟩⟩,
          ?_⟩
        simp [Exact.int]
    · rw [ite_eq_right_of_eq_false _ _ (eq_false s1)]
      by_cases s2 : right.sign = 0
      · rw [ite_eq_left_of_eq_true _ _ (eq_true s2)]
        rw [hr.2.2.mp s2, Nat.gcd_zero_right]
        refine ⟨rfl, ⟨hl.1, Or.inr (Or.inr rfl), ⟨fun e => by simp at e, fun e => absurd (hl.2.2.mpr e) s1⟩⟩,
          ?_⟩
        simp [Exact.int]
      · rw [ite_eq_right_of_eq_false _ _ (eq_false s2)]
        have m : scratchMet = true := by
          rcases h with e | e | e
          · exact absurd (zl.mp e) s1
          · exact absurd (zr.mp e) s2
          · exact e
        rw [m, ite_eq_right_of_eq_false _ _ (eq_false (by simp : ¬(true = false)))]
        obtain ⟨e1, e2, e3, e4, e5, e6⟩ := gcdPair_spec width divide hd left right hl.1 hr.1
        obtain ⟨k1, k2⟩ := gcdTail_spec width _ divide hd hw _ _ e1 e2 e3 e4 e5 e6
        have lp : 0 < value left.limb := by
          have := mt hl.2.2.mpr s1
          omega
        have gp := Nat.gcd_pos_of_pos_left (value right.limb) lp
        have G0 : Nat.gcd (value left.limb) (value right.limb) ≠ 0 := by omega
        rw [settle_eq, k1, ite_eq_right_of_eq_false _ _ (eq_false G0)]
        generalize gcdTail width divide (gcdPair width divide left right).1 (gcdPair width divide left right).2 = T
          at k1 k2
        refine ⟨rfl, ⟨k2, Or.inr (Or.inr rfl), ⟨fun e => by simp at e, fun e => absurd (by rw [← k1]; exact e) G0⟩⟩,
          ?_⟩
        show (1 : Int) * (value T : Int) = _
        rw [k1, Int.one_mul]
  · rw [ite_eq_right_of_eq_false _ _ (eq_false (mt zl.mpr h1)), ite_eq_right_of_eq_false _ _ (eq_false (mt zr.mpr h2)),
      h3]
    rfl

/-- `orior_exact_gcd` with `magnitude_divide` over `limbs_ladder_product` and the transform of `transform_product`
gives the outcomes that it allows, whatever the pool meets. The width keeps the products below `2 ^ 56` limbs. -/
theorem gcd_spec (width : Nat) (hw1 : 1 ≤ width) (hw : 2 * width + 3 ≤ 2 ^ 56) (scratchMet fullMet : Bool)
    (newtonLimbs : Nat) (met : Nat → Bool) (transformLimbs threshold fuel : Nat) (h4 : 4 ≤ threshold)
    (ladderMet : Bool) (ringMet : Nat → Nat → Bool) (ringFuel : Nat) (transformMet : Bool)
    (left right result : Exact) (hl : left.valid width) (hr : right.valid width) :
    GcdAnswers width scratchMet left right result
      (gcdExact width scratchMet (magnitudeDivide width false newtonLimbs fullMet (newtonDivide
        (ladderProduct transformLimbs
          (transformProduct (ringMultiply (ladder threshold fuel ladderMet) fermatDepth ringMet ringFuel)
            transformMet) threshold fuel ladderMet) met)) left right result) :=
  gcdExact_spec width hw1 scratchMet _
    (fun top bottom htl hbl hv => magnitudeDivide_spec width (2 * width + 3) _
      (ladderProduct_exactly (2 * width + 3) (Nat.le_trans hw (by decide)) transformLimbs _
        (gives_mono _ _ _ (transform_gives threshold h4 fuel ladderMet ringMet ringFuel transformMet) hw)
        threshold h4 fuel ladderMet)
      (by omega) false newtonLimbs fullMet met top bottom htl hbl hv) left right result hl hr

end ExactTypes.Gcd
