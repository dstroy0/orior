import ExactTypes.Decimal

/-!
# exact_types, the decimal expansion of a double

`decimal_double_expand` reads decimal digits at ten to `ex` into limbs `W` and a scale `e2`, with `W * 2 ^ e2` the
value or the value cut down to `B` bits. The width `B` is `ORIOR_EXACT_BITS`. The work holds its used limbs, and the
model keeps the used limbs as a list. Each loop of the C reads a limb below the used count before it writes over it.

- `widestFrom`, `fiveWidest`, `fiveWidest_eq`, `fivePower`, `fivePower_eq`. The widest power of five in an
  `embed_u32` is `5 ^ 13`, and each smaller power lies below it.
- `trimmed_iff`, `multiply`, `multiply_spec`. `decimal_double_multiply` gives the product plus the addend, and a
  refusal exactly where the product passes the room.
- `remainder`, `divide`, `divide_spec`, `topBits`, `bitsOf`, `bitsOf_spec`, `trailingZeros`, `trailingZeros_spec`.
  The divide by a limb, the bit length and the trailing zeros of the used limbs.
- `low_bits`, `two_limbs`, `window_value`, `rightLimb`, `shiftRight`, `leftLimb`, `shiftLeft` and their specs. The
  shifts give the limbs over or times `2 ^ bits`. A shift left past the room is a refusal.
- `multiplyFive`, `divideFive`, `stripWide`, `stripOne`, `stripFive` and their specs. The loops of five take the
  widest power while the count reaches it. The strip takes out `min(max, v)` fives, with `v` the fives of the value.
- `readDigits`, `readDigits_spec`. Within the room, the digit loop refuses exactly where a byte is not a digit.
- `Answer`, `scaled`, `settle`, `narrow`, `scale`, `five_of_two_pow`, `twos_norm`, `narrow_brackets`,
  `exact_brackets`, `scaled_spec`, `settle_spec`, `narrow_spec`. The stages of the scale and their brackets.
- `Expanded`, `scale_spec`. `W * 2 ^ e2` brackets `N * 10 ^ ex` from below within one unit. The answer fits exactly
  where `W * 2 ^ e2` is the value. A value that does not fit carries exactly `B` bits. A value terminates exactly
  where `ex` is 0 or above, or where `5 ^ -ex` divides the digits.
- `expandWork`, `tailBits`, `roomOf`, `expand`, `expand_spec`, `candidate_fits`. Within the bounds of the C, the
  room of the work never runs out. Thus the only refusal after the checks of the request is a byte that is not a
  digit. The candidate takes `B / 32` limbs or fewer.

The model counts in `Nat`. The C counts the tail in an `unsigned long long`. With `|ex|` at most `2^31` and `B` below
`2^32`, the sums stay below `2^64` and the two agree.
-/

namespace ExactTypes.DecimalDouble

open ExactTypes.Limbs ExactTypes.Shift

/-! ## The powers of five -/

/-- The loop of `decimal_double_five_widest`: five times the factor while the product fits in an `embed_u32`. -/
def widestFrom (factor power : Nat) : Nat → Nat × Nat
  | 0 => (factor, power)
  | n + 1 => if factor ≤ 0xFFFFFFFF / 5 then widestFrom (factor * 5) (power + 1) n else (factor, power)

/-- `decimal_double_five_widest`: the widest power of five in an `embed_u32`, and its count. -/
def fiveWidest : Nat × Nat := widestFrom 1 0 32

theorem fiveWidest_eq : fiveWidest = (5 ^ 13, 13) := by decide

/-- `decimal_double_five_power`: five to the power, as an `embed_u32` keeps it. -/
def fivePower (power : Nat) : Nat := 5 ^ power % 2 ^ 32

theorem fivePower_eq (power : Nat) (h : power ≤ 13) : fivePower power = 5 ^ power :=
  Nat.mod_eq_of_lt (Nat.lt_of_le_of_lt (Nat.pow_le_pow_right (by decide) h) (by decide))

/-! ## The used limbs -/

/-- A list with a top limb that is not 0 holds at least `2 ^ (32 * (length - 1))`, and the converse holds. -/
theorem trimmed_iff (limbs : List (BitVec 32)) :
    Divide.Trimmed limbs ↔ (limbs.length = 0 ∨ 2 ^ (32 * (limbs.length - 1)) ≤ value limbs) := by
  constructor
  · intro h
    rcases Nat.eq_zero_or_pos limbs.length with z | p
    · exact Or.inl z
    · have t := Divide.value_top limbs limbs.length p (Nat.le_refl _) (h p)
      rw [List.take_of_length_le (Nat.le_refl _)] at t
      exact Or.inr t
  · intro h p
    rcases h with z | g
    · omega
    · intro top
      have ts := value_take_succ limbs (limbs.length - 1) (by omega)
      rw [show limbs.length - 1 + 1 = limbs.length by omega, List.take_of_length_le (Nat.le_refl _), top] at ts
      have lt := value_lt (limbs.take (limbs.length - 1))
      rw [List.length_take, Nat.min_eq_left (by omega)] at lt
      simp only [show (0 : BitVec 32).toNat = 0 from rfl, Nat.mul_zero, Nat.add_zero] at ts
      omega

/-! ## The multiply by a limb -/

/-- `decimal_double_multiply`: the limbs times the factor, plus the addend. A carry with no room is a refusal. -/
def multiply (room : Nat) (work : List (BitVec 32)) (factor addend : Nat) : Option (List (BitVec 32)) :=
  let r := Decimal.smallChain (BitVec.ofNat 64 factor) work (BitVec.ofNat 64 addend)
  if r.2 = 0#64 then some r.1
  else if work.length = room then none
  else some (r.1 ++ [r.2.setWidth 32])

/-- The multiply gives the product plus the addend within the room, and a refusal exactly where it passes the room. A
factor that is not 0 keeps the top limb not 0. -/
theorem multiply_spec (room : Nat) (work : List (BitVec 32)) (factor addend : Nat) (hf : factor < 2 ^ 32)
    (ha : addend < 2 ^ 32) (hr : work.length ≤ room) :
    (∀ w, multiply room work factor addend = some w →
      value w = value work * factor + addend ∧ w.length ≤ room ∧
        (Divide.Trimmed work → 0 < factor → Divide.Trimmed w)) ∧
    (multiply room work factor addend = none ↔ 2 ^ (32 * room) ≤ value work * factor + addend) := by
  have f64 : (BitVec.ofNat 64 factor).toNat = factor := by rw [BitVec.toNat_ofNat]; omega
  have a64 : (BitVec.ofNat 64 addend).toNat = addend := by rw [BitVec.toNat_ofNat]; omega
  obtain ⟨c1, c2, c3⟩ := Decimal.smallChain_value (BitVec.ofNat 64 factor) (by omega) work (BitVec.ofNat 64 addend)
    (by omega)
  rw [f64, a64] at c1
  unfold multiply
  dsimp only
  generalize Decimal.smallChain (BitVec.ofNat 64 factor) work (BitVec.ofNat 64 addend) = r at c1 c2 c3 ⊢
  have vw := value_lt work
  have vr := value_lt r.1
  rw [c2] at vr
  have big : value work * factor + addend < 2 ^ (32 * work.length) * 2 ^ 32 := by
    have := Nat.mul_le_mul (show value work ≤ 2 ^ (32 * work.length) - 1 by omega)
      (show factor ≤ 2 ^ 32 - 1 by omega)
    generalize 2 ^ (32 * work.length) = H at this vw ⊢
    omega
  have top : ∀ (k : Nat), 2 ^ (32 * k) ≤ 2 ^ (32 * work.length) → Divide.Trimmed work → 0 < factor →
      (work.length = 0 ∨ 2 ^ (32 * (work.length - 1)) ≤ value work * factor + addend) := by
    intro _ _ t f
    rcases (trimmed_iff work).mp t with z | g
    · exact Or.inl z
    · exact Or.inr (Nat.le_trans g (Nat.le_trans (Nat.le_mul_of_pos_right _ f) (Nat.le_add_right _ _)))
  by_cases z : r.2 = 0#64
  · rw [ite_eq_left_of_eq_true _ _ (eq_true z)]
    have zt : r.2.toNat = 0 := by rw [z]; rfl
    rw [zt, Nat.mul_zero, Nat.add_zero] at c1
    refine ⟨fun w e => ?_, ⟨fun e => by simp at e, fun e => ?_⟩⟩
    · cases e
      refine ⟨c1, by omega, fun t f => ?_⟩
      rw [trimmed_iff, c2, c1]
      exact top 0 (Nat.pow_le_pow_right (by decide) (Nat.zero_le _)) t f
    · have := Nat.pow_le_pow_right (n := 2) (by decide) (show 32 * work.length ≤ 32 * room by omega)
      omega
  · rw [ite_eq_right_of_eq_false _ _ (eq_false z)]
    have zt : r.2.toNat ≠ 0 := fun e => z (BitVec.eq_of_toNat_eq (by rw [e]; rfl))
    have over : 2 ^ (32 * work.length) ≤ value work * factor + addend := by
      have := Nat.le_mul_of_pos_right (2 ^ (32 * work.length)) (Nat.pos_of_ne_zero zt)
      omega
    by_cases full : work.length = room
    · rw [ite_eq_left_of_eq_true _ _ (eq_true full)]
      refine ⟨fun w e => by simp at e, ⟨fun _ => by rw [← full]; exact over, fun _ => rfl⟩⟩
    · rw [ite_eq_right_of_eq_false _ _ (eq_false full)]
      have sw : (r.2.setWidth 32).toNat = r.2.toNat := by rw [BitVec.toNat_setWidth]; omega
      have va : value (r.1 ++ [r.2.setWidth 32]) = value work * factor + addend := by
        rw [Integer.value_append, c2, value, value, sw]
        omega
      refine ⟨fun w e => ?_, ⟨fun e => by simp at e, fun e => ?_⟩⟩
      · cases e
        refine ⟨va, by simp [c2]; omega, fun _ _ p => ?_⟩
        simp only [List.length_append, List.length_cons, List.length_nil, Nat.add_sub_cancel] at p ⊢
        rw [List.getD_eq_getElem?_getD, List.getElem?_append_right (by omega)]
        simp only [c2, Nat.sub_self, List.getElem?_cons_zero, Option.getD_some]
        intro e
        exact zt (by rw [← sw, e]; rfl)
      · have := Nat.pow_le_pow_right (n := 2) (by decide) (show 32 * (work.length + 1) ≤ 32 * room by omega)
        rw [show 32 * (work.length + 1) = 32 * work.length + 32 by omega, Nat.pow_add] at this
        omega

/-! ## The divide by a limb -/

/-- `decimal_double_remainder`: the limbs modulo a divisor of one limb. -/
def remainder (work : List (BitVec 32)) (divisor : Nat) : Nat :=
  (Divide.shortDivide (BitVec.ofNat 64 divisor) work 0#64).2.toNat

/-- `decimal_double_divide`: the limbs over a divisor of one limb, and the used limbs of the quotient. -/
def divide (work : List (BitVec 32)) (divisor : Nat) : List (BitVec 32) :=
  Divide.trim (Divide.shortDivide (BitVec.ofNat 64 divisor) work 0#64).1

theorem divide_spec (work : List (BitVec 32)) (divisor : Nat) (hd : 0 < divisor) (hd' : divisor < 2 ^ 32) :
    remainder work divisor = value work % divisor ∧ value (divide work divisor) = value work / divisor ∧
      Divide.Trimmed (divide work divisor) ∧ (divide work divisor).length ≤ work.length := by
  have d64 : (BitVec.ofNat 64 divisor).toNat = divisor := by rw [BitVec.toNat_ofNat]; omega
  obtain ⟨s1, s2, s3⟩ := Divide.shortDivide_value (BitVec.ofNat 64 divisor) (by omega) (by omega) work 0#64
    (by rw [d64]; exact hd)
  rw [d64] at s1 s3
  simp only [BitVec.toNat_zero, Nat.mul_zero, Nat.add_zero] at s3
  obtain ⟨t1, t2, t3⟩ := Divide.trim_facts (Divide.shortDivide (BitVec.ofNat 64 divisor) work 0#64).1
  unfold remainder divide
  generalize Divide.shortDivide (BitVec.ofNat 64 divisor) work 0#64 = q at s1 s2 s3 t1 t2 t3 ⊢
  rw [t1, ← s3, Nat.mul_comm, Nat.mul_add_div hd, Nat.div_eq_of_lt s1, Nat.add_zero, Nat.mul_add_mod,
    Nat.mod_eq_of_lt s1]
  exact ⟨rfl, rfl, t2, by omega⟩

/-! ## The bit length and the trailing zeros -/

/-- The loop of `decimal_double_bits` on the top limb: one bit for each shift until the limb is 0. -/
def topBits : Nat → Nat → Nat
  | _, 0 => 0
  | t, f + 1 => if t ≠ 0 then topBits (t / 2) f + 1 else 0

theorem topBits_zero : ∀ f, topBits 0 f = 0
  | 0 => rfl
  | _ + 1 => by simp [topBits]

theorem topBits_spec : ∀ (f t : Nat), t < 2 ^ f → t < 2 ^ topBits t f ∧ (t ≠ 0 → 2 ^ (topBits t f - 1) ≤ t)
  | 0, t, h => by
    simp only [Nat.pow_zero] at h
    simp only [topBits, Nat.pow_zero]
    omega
  | f + 1, t, h => by
    simp only [topBits]
    by_cases c : t ≠ 0
    · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
      have h2 : t / 2 < 2 ^ f := by
        rw [Nat.div_lt_iff_lt_mul (by decide), ← Nat.pow_succ]
        exact h
      obtain ⟨a, b⟩ := topBits_spec f (t / 2) h2
      by_cases z : t / 2 = 0
      · rw [z, topBits_zero]
        omega
      · have b' := b z
        generalize topBits (t / 2) f = k at a b'
        have k1 : 1 ≤ k := by
          rcases Nat.eq_zero_or_pos k with e | e
          · subst e
            simp at a
            omega
          · exact e
        refine ⟨by rw [Nat.pow_succ]; omega, fun _ => ?_⟩
        rw [show k + 1 - 1 = k - 1 + 1 by omega, Nat.pow_succ]
        omega
    · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
      have : t = 0 := by omega
      subst this
      exact ⟨by simp, fun e => absurd rfl e⟩

/-- `decimal_double_bits`: the bits of the used limbs, 0 for none. -/
def bitsOf (work : List (BitVec 32)) : Nat :=
  if work.length = 0 then 0 else (work.length - 1) * 32 + topBits (work.getD (work.length - 1) 0).toNat 32

/-- Used limbs hold a value below `2 ^ bitsOf`, and a value that is not 0 has its top bit at `bitsOf - 1`. -/
theorem bitsOf_spec (work : List (BitVec 32)) (h : Divide.Trimmed work) :
    value work < 2 ^ bitsOf work ∧ (value work ≠ 0 → 2 ^ (bitsOf work - 1) ≤ value work) := by
  unfold bitsOf
  by_cases z : work.length = 0
  · rw [ite_eq_left_of_eq_true _ _ (eq_true z)]
    rw [List.length_eq_zero_iff] at z
    subst z
    simp [value]
  · rw [ite_eq_right_of_eq_false _ _ (eq_false z)]
    have ts := value_take_succ work (work.length - 1) (by omega)
    rw [show work.length - 1 + 1 = work.length by omega, List.take_of_length_le (Nat.le_refl _)] at ts
    have below := value_lt (work.take (work.length - 1))
    rw [List.length_take, Nat.min_eq_left (by omega)] at below
    have top := (work.getD (work.length - 1) 0).isLt
    have nz : (work.getD (work.length - 1) 0).toNat ≠ 0 := by
      intro e
      exact h (by omega) (BitVec.eq_of_toNat_eq (by rw [e]; rfl))
    obtain ⟨t1, t2⟩ := topBits_spec 32 _ top
    have t2' := t2 nz
    generalize (work.getD (work.length - 1) 0).toNat = T at ts t1 t2' nz top
    generalize topBits T 32 = k at t1 t2'
    have k1 : 1 ≤ k := by
      rcases Nat.eq_zero_or_pos k with e | e
      · subst e
        simp at t1
        omega
      · exact e
    rw [Nat.mul_comm (work.length - 1) 32]
    have e1 : 2 ^ (32 * (work.length - 1) + k) = 2 ^ (32 * (work.length - 1)) * 2 ^ k := Nat.pow_add _ _ _
    have e2 : 2 ^ (32 * (work.length - 1) + k - 1) = 2 ^ (32 * (work.length - 1)) * 2 ^ (k - 1) := by
      rw [show 32 * (work.length - 1) + k - 1 = 32 * (work.length - 1) + (k - 1) by omega, Nat.pow_add]
    rw [e1, e2]
    generalize value (work.take (work.length - 1)) = R at ts below
    generalize 2 ^ (32 * (work.length - 1)) = P at ts below ⊢
    refine ⟨?_, fun _ => ?_⟩
    · have := Nat.mul_le_mul_left P (show T + 1 ≤ 2 ^ k by omega)
      rw [Nat.mul_add, Nat.mul_one] at this
      generalize P * 2 ^ k = Q at this ⊢
      generalize P * T = M at this ts ⊢
      omega
    · have := Nat.mul_le_mul_left P t2'
      generalize P * 2 ^ (k - 1) = A at this ⊢
      generalize P * T = M at this ts ⊢
      omega

/-- `decimal_double_trailing_zeros`: from limb 0 up, the first limb that is not 0 gives its index times 32 and its
trailing zeros. -/
def trailingZeros (work : List (BitVec 32)) : Nat := Gcd.trailingFrom work 0 work.length

theorem trailingZeros_spec (work : List (BitVec 32)) (hz : value work ≠ 0) :
    value work % 2 ^ trailingZeros work = 0 ∧ value work / 2 ^ trailingZeros work % 2 = 1 :=
  Gcd.trailing_spec work hz

/-! ## The shifts -/

/-- The bits from `p` up to `p + 32` of an integer lie in its low 64 bits, for `p` at most 32. -/
theorem low_bits (x p : Nat) (hp : p ≤ 32) : x / 2 ^ p % 2 ^ 32 = x % 2 ^ 64 / 2 ^ p % 2 ^ 32 := by
  have e : x = x % 2 ^ 64 + 2 ^ p * (2 ^ 32 * (2 ^ (32 - p) * (x / 2 ^ 64))) := by
    rw [← Nat.mul_assoc, ← Nat.mul_assoc, ← Nat.pow_add, ← Nat.pow_add, show p + 32 + (32 - p) = 64 by omega]
    exact (Nat.mod_add_div x _).symm
  conv => lhs; rw [e]
  rw [Nat.add_mul_div_left _ _ (Nat.two_pow_pos p), Nat.add_mul_mod_self_left]

/-- Two limbs of an integer from limb `j` up are its 64 bits from `32 * j` up. -/
theorem two_limbs (V j : Nat) : V / 2 ^ (32 * j) % 2 ^ 64 = digit V j + 2 ^ 32 * digit V (j + 1) := by
  unfold digit
  rw [show 32 * (j + 1) = 32 * j + 32 by omega, Nat.pow_add, ← Nat.div_div_eq_div_mul]
  generalize V / 2 ^ (32 * j) = Y
  omega

/-- The or of a limb with a limb above it is their sum. -/
theorem window_value (low high : BitVec 32) :
    ((low.setWidth 64) ||| (high.setWidth 64) <<< 32).toNat = low.toNat + 2 ^ 32 * high.toNat := by
  have l := low.isLt
  have hh := high.isLt
  rw [BitVec.toNat_or, BitVec.toNat_shiftLeft, BitVec.toNat_setWidth, BitVec.toNat_setWidth, Nat.shiftLeft_eq,
    Nat.mod_eq_of_lt (by omega : low.toNat < 2 ^ 64), Nat.mod_eq_of_lt (by omega : high.toNat < 2 ^ 64),
    Nat.mod_eq_of_lt (by omega : high.toNat * 2 ^ 32 < 2 ^ 64), Nat.or_comm, Nat.mul_comm,
    ← Nat.two_pow_add_eq_or_of_lt l]
  omega

/-- The limb that `decimal_double_shift_right` writes at `index`: the window of the limb at `index + whole` and the
limb above it, shifted down by `part`. -/
def rightLimb (work : List (BitVec 32)) (whole part index : Nat) : BitVec 32 :=
  let low : BitVec 64 := (work.getD (index + whole) 0).setWidth 64
  let window : BitVec 64 :=
    if index + whole + 1 < work.length then low ||| (work.getD (index + whole + 1) 0).setWidth 64 <<< 32 else low
  (window >>> part).setWidth 32

theorem rightLimb_digit (work : List (BitVec 32)) (whole part index : Nat) (hp : part < 32) :
    (rightLimb work whole part index).toNat = digit (value work / 2 ^ (32 * whole + part)) index := by
  have dj := value_digit work (index + whole)
  have dk := value_digit work (index + whole + 1)
  have w : (if index + whole + 1 < work.length then
      (work.getD (index + whole) 0).setWidth 64 ||| (work.getD (index + whole + 1) 0).setWidth 64 <<< 32
      else (work.getD (index + whole) 0).setWidth 64).toNat =
      digit (value work) (index + whole) + 2 ^ 32 * digit (value work) (index + whole + 1) := by
    split
    · rw [window_value, dj, dk]
    · rw [digit_high _ work.length (index + whole + 1) (value_lt work) (by omega), BitVec.toNat_setWidth, dj,
        Nat.mod_eq_of_lt (Nat.lt_of_lt_of_le (digit_lt _ _) (by decide))]
      omega
  unfold rightLimb
  dsimp only
  rw [BitVec.toNat_setWidth, BitVec.toNat_ushiftRight, Nat.shiftRight_eq_div_pow, w, ← two_limbs,
    ← low_bits _ _ (by omega)]
  unfold digit
  rw [Nat.div_div_eq_div_mul, Nat.div_div_eq_div_mul, ← Nat.pow_add, ← Nat.pow_add,
    show 32 * (index + whole) + part = 32 * whole + part + 32 * index by omega]

/-- `decimal_double_shift_right`: the used limbs over `2 ^ bits`. -/
def shiftRight (work : List (BitVec 32)) (bits : Nat) : List (BitVec 32) :=
  if work.length ≤ bits / 32 then []
  else Divide.trim ((List.range (work.length - bits / 32)).map (rightLimb work (bits / 32) (bits % 32)))

theorem shiftRight_spec (work : List (BitVec 32)) (bits : Nat) :
    value (shiftRight work bits) = value work / 2 ^ bits ∧ Divide.Trimmed (shiftRight work bits) ∧
      (shiftRight work bits).length ≤ work.length := by
  have vl := value_lt work
  have split : 32 * (bits / 32) + bits % 32 = bits := Nat.div_add_mod bits 32
  unfold shiftRight
  by_cases c : work.length ≤ bits / 32
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
    have : value work < 2 ^ bits :=
      Nat.lt_of_lt_of_le vl (Nat.pow_le_pow_right (by decide) (by omega))
    rw [Nat.div_eq_of_lt this]
    exact ⟨rfl, fun h => absurd h (by simp), by simp⟩
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
    have mv := Divide.value_map_range (rightLimb work (bits / 32) (bits % 32)) (work.length - bits / 32)
      (value work / 2 ^ bits) (fun k _ => by
        rw [rightLimb_digit _ _ _ _ (Nat.mod_lt _ (by decide)), split])
    obtain ⟨t1, t2, t3⟩ := Divide.trim_facts ((List.range (work.length - bits / 32)).map
      (rightLimb work (bits / 32) (bits % 32)))
    refine ⟨?_, t2, by simp at t3; omega⟩
    rw [t1, mv]
    apply Nat.mod_eq_of_lt
    rw [Nat.div_lt_iff_lt_mul (Nat.two_pow_pos _), ← Nat.pow_add]
    exact Nat.lt_of_lt_of_le vl (Nat.pow_le_pow_right (by decide) (by omega))

/-- The limb that `decimal_double_shift_left` writes at `high + whole`: the window of the limb at `high` and the limb
below it, shifted down by `32 - part`. -/
def leftLimb (work : List (BitVec 32)) (part high : Nat) : BitVec 32 :=
  let window : BitVec 64 := (if high < work.length then (work.getD high 0).setWidth 64 <<< 32 else 0#64) |||
    (if 0 < high then (work.getD (high - 1) 0).setWidth 64 else 0#64)
  (window >>> (32 - part)).setWidth 32

theorem leftLimb_digit (work : List (BitVec 32)) (part high : Nat) (hp : part < 32) :
    (leftLimb work part high).toNat = digit (value work * 2 ^ part) high := by
  have vl := value_lt work
  have H : (if high < work.length then (work.getD high 0).setWidth 64 <<< 32 else 0#64).toNat =
      2 ^ 32 * digit (value work) high := by
    split
    · rw [BitVec.toNat_shiftLeft, BitVec.toNat_setWidth, Nat.shiftLeft_eq, value_digit,
        Nat.mod_eq_of_lt (Nat.lt_of_lt_of_le (digit_lt _ _) (by decide)),
        Nat.mod_eq_of_lt (by have := digit_lt (value work) high; omega)]
      omega
    · rw [digit_high _ work.length _ vl (by omega)]
      rfl
  have L : (if 0 < high then (work.getD (high - 1) 0).setWidth 64 else 0#64).toNat =
      if 0 < high then digit (value work) (high - 1) else 0 := by
    split
    · rw [BitVec.toNat_setWidth, value_digit, Nat.mod_eq_of_lt (Nat.lt_of_lt_of_le (digit_lt _ _) (by decide))]
    · rfl
  have win : ((if high < work.length then (work.getD high 0).setWidth 64 <<< 32 else 0#64) |||
      (if 0 < high then (work.getD (high - 1) 0).setWidth 64 else 0#64)).toNat =
      2 ^ 32 * digit (value work) high + (if 0 < high then digit (value work) (high - 1) else 0) := by
    rw [BitVec.toNat_or, H, L, Nat.two_pow_add_eq_or_of_lt]
    split
    · exact digit_lt _ _
    · exact Nat.two_pow_pos 32
  unfold leftLimb
  dsimp only
  rw [BitVec.toNat_setWidth, BitVec.toNat_ushiftRight, Nat.shiftRight_eq_div_pow, win]
  unfold digit
  rcases Nat.eq_zero_or_pos high with z | p
  · subst z
    simp only [Nat.lt_irrefl, ↓reduceIte, Nat.add_zero, Nat.mul_zero, Nat.pow_zero, Nat.div_one]
    have e : 2 ^ 32 * (value work % 2 ^ 32) = value work % 2 ^ 32 * 2 ^ part * 2 ^ (32 - part) := by
      rw [Nat.mul_assoc, ← Nat.pow_add, show part + (32 - part) = 32 by omega, Nat.mul_comm]
    rw [e, Nat.mul_div_cancel _ (Nat.two_pow_pos _), Nat.mul_mod, Nat.mod_mod, ← Nat.mul_mod]
  · rw [ite_eq_left_of_eq_true _ _ (eq_true p)]
    have two := two_limbs (value work) (high - 1)
    rw [show high - 1 + 1 = high by omega] at two
    unfold digit at two
    rw [Nat.add_comm, ← two, ← low_bits _ _ (by omega), Nat.div_div_eq_div_mul, ← Nat.pow_add]
    have e : 2 ^ (32 * high) = 2 ^ (32 * (high - 1) + (32 - part)) * 2 ^ part := by
      rw [← Nat.pow_add]
      congr 1
      omega
    rw [e, Nat.mul_div_mul_right _ _ (Nat.two_pow_pos _)]

/-- `decimal_double_shift_left`: the used limbs times `2 ^ bits`. A shift past the room is a refusal. -/
def shiftLeft (room : Nat) (work : List (BitVec 32)) (bits : Nat) : Option (List (BitVec 32)) :=
  if room < work.length + bits / 32 + 1 then none
  else some (Divide.trim ((List.range (work.length + bits / 32 + 1)).map fun i =>
    if i < bits / 32 then 0#32 else leftLimb work (bits % 32) (i - bits / 32)))

theorem shiftLeft_spec (room : Nat) (work : List (BitVec 32)) (bits : Nat) :
    (∀ w, shiftLeft room work bits = some w →
      value w = value work * 2 ^ bits ∧ Divide.Trimmed w ∧ w.length ≤ room) ∧
    (shiftLeft room work bits = none ↔ room < work.length + bits / 32 + 1) := by
  have vl := value_lt work
  have split : 32 * (bits / 32) + bits % 32 = bits := Nat.div_add_mod bits 32
  have pw : value work * 2 ^ bits = value work * 2 ^ (bits % 32) * 2 ^ (32 * (bits / 32)) := by
    rw [Nat.mul_assoc, ← Nat.pow_add, Nat.add_comm, split]
  unfold shiftLeft
  by_cases c : room < work.length + bits / 32 + 1
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
    exact ⟨fun w e => by simp at e, ⟨fun _ => c, fun _ => rfl⟩⟩
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
    refine ⟨fun w e => ?_, ⟨fun e => by simp at e, fun e => absurd e c⟩⟩
    cases e
    have mv := Divide.value_map_range (fun i => if i < bits / 32 then 0#32 else leftLimb work (bits % 32)
      (i - bits / 32)) (work.length + bits / 32 + 1) (value work * 2 ^ bits) (fun k _ => by
        rw [pw]
        split
        · rw [digit_shift_low _ _ _ (by omega)]
          rfl
        · rw [leftLimb_digit _ _ _ (Nat.mod_lt _ (by decide)), show k = k - bits / 32 + bits / 32 by omega,
            digit_shift_whole, Nat.add_sub_cancel])
    obtain ⟨t1, t2, t3⟩ := Divide.trim_facts ((List.range (work.length + bits / 32 + 1)).map fun i =>
      if i < bits / 32 then 0#32 else leftLimb work (bits % 32) (i - bits / 32))
    refine ⟨?_, t2, by simp at t3; omega⟩
    rw [t1, mv]
    apply Nat.mod_eq_of_lt
    have := Nat.mul_lt_mul_of_pos_right vl (Nat.two_pow_pos bits)
    rw [← Nat.pow_add] at this
    exact Nat.lt_of_lt_of_le this (Nat.pow_le_pow_right (by decide) (by omega))

/-! ## The powers of five on the limbs -/

theorem widest_pos : 0 < fiveWidest.2 := by rw [fiveWidest_eq]; decide

theorem widest_lt : fiveWidest.1 < 2 ^ 32 := by rw [fiveWidest_eq]; decide

theorem fivePower_lt (left : Nat) (h : left < fiveWidest.2) : fivePower left = 5 ^ left ∧ 5 ^ left < 2 ^ 32 := by
  rw [fiveWidest_eq] at h
  exact ⟨fivePower_eq left (by simp at h; omega),
    Nat.lt_of_le_of_lt (Nat.pow_le_pow_right (by decide) (show left ≤ 12 by simp at h; omega)) (by decide)⟩

theorem widest_power (left : Nat) (h : fiveWidest.2 ≤ left) :
    5 ^ left = fiveWidest.1 * 5 ^ (left - fiveWidest.2) := by
  rw [fiveWidest_eq] at h ⊢
  simp only at h ⊢
  rw [← Nat.pow_add]
  congr 1
  omega

/-- `decimal_double_multiply_five`: the limbs times `5 ^ count`, by the widest power while the count reaches it, then
by the power that stays. A refusal at a step is a refusal of the whole. -/
def multiplyFive (room : Nat) (work : List (BitVec 32)) (left : Nat) : Option (List (BitVec 32)) :=
  if _h : fiveWidest.2 ≤ left then
    (multiply room work fiveWidest.1 0).bind fun w => multiplyFive room w (left - fiveWidest.2)
  else multiply room work (fivePower left) 0
termination_by left
decreasing_by have := widest_pos; omega

theorem multiplyFive_spec (room left : Nat) (work : List (BitVec 32)) (hr : work.length ≤ room) :
    (∀ w, multiplyFive room work left = some w →
      value w = value work * 5 ^ left ∧ w.length ≤ room ∧ (Divide.Trimmed work → Divide.Trimmed w)) ∧
    (value work * 5 ^ left < 2 ^ (32 * room) → multiplyFive room work left ≠ none) := by
  rw [multiplyFive]
  by_cases h : fiveWidest.2 ≤ left
  · rw [dite_eq_left_of_eq_true (eq_true h)]
    obtain ⟨m1, m2⟩ := multiply_spec room work fiveWidest.1 0 widest_lt (by decide) hr
    have pw := widest_power left h
    have fp : 0 < fiveWidest.1 := by rw [fiveWidest_eq]; decide
    cases e : multiply room work fiveWidest.1 0 with
    | none =>
      refine ⟨fun w ew => by simp at ew, fun lt => False.elim ?_⟩
      have o := m2.mp e
      have : value work * fiveWidest.1 ≤ value work * 5 ^ left :=
        Nat.mul_le_mul_left _ (by rw [pw]; exact Nat.le_mul_of_pos_right _ (Nat.pow_pos (by decide)))
      omega
    | some w =>
      obtain ⟨v1, v2, v3⟩ := m1 w e
      have ih := multiplyFive_spec room (left - fiveWidest.2) w v2
      rw [Nat.add_zero] at v1
      simp only [Option.bind_some]
      refine ⟨fun w' ew => ?_, fun lt => ih.2 ?_⟩
      · obtain ⟨a, b, c⟩ := ih.1 w' ew
        exact ⟨by rw [a, v1, pw, Nat.mul_assoc], b, fun t => c (v3 t fp)⟩
      · rw [v1, Nat.mul_assoc, ← pw]
        exact lt
  · rw [dite_eq_right_of_eq_false (eq_false h)]
    obtain ⟨fp, flt⟩ := fivePower_lt left (by omega)
    rw [fp]
    obtain ⟨m1, m2⟩ := multiply_spec room work (5 ^ left) 0 flt (by decide) hr
    rw [Nat.add_zero] at m1 m2
    refine ⟨fun w e => ?_, fun lt e => ?_⟩
    · obtain ⟨a, b, c⟩ := m1 w e
      exact ⟨a, b, fun t => c t (Nat.pow_pos (by decide))⟩
    · have := m2.mp e
      omega
termination_by left
decreasing_by have := widest_pos; omega

/-- `decimal_double_divide_five`: the limbs over `5 ^ count`, by the widest power while the count reaches it, then
by the power that stays. -/
def divideFive (work : List (BitVec 32)) (left : Nat) : List (BitVec 32) :=
  if _h : fiveWidest.2 ≤ left then divideFive (divide work fiveWidest.1) (left - fiveWidest.2)
  else divide work (fivePower left)
termination_by left
decreasing_by have := widest_pos; omega

theorem divideFive_spec (left : Nat) (work : List (BitVec 32)) :
    value (divideFive work left) = value work / 5 ^ left ∧ Divide.Trimmed (divideFive work left) ∧
      (divideFive work left).length ≤ work.length := by
  rw [divideFive]
  by_cases h : fiveWidest.2 ≤ left
  · rw [dite_eq_left_of_eq_true (eq_true h)]
    obtain ⟨_, d2, _, d4⟩ := divide_spec work fiveWidest.1 (by rw [fiveWidest_eq]; decide) widest_lt
    obtain ⟨i1, i2, i3⟩ := divideFive_spec (left - fiveWidest.2) (divide work fiveWidest.1)
    refine ⟨by rw [i1, d2, Nat.div_div_eq_div_mul, ← widest_power left h], i2, by omega⟩
  · rw [dite_eq_right_of_eq_false (eq_false h)]
    obtain ⟨fp, flt⟩ := fivePower_lt left (by omega)
    rw [fp]
    obtain ⟨_, d2, d3, d4⟩ := divide_spec work (5 ^ left) (Nat.pow_pos (by decide)) flt
    exact ⟨d2, d3, d4⟩
termination_by left
decreasing_by have := widest_pos; omega

/-- The first loop of `decimal_double_strip_five`: the widest power out, while the limbs divide by it and the count
allows it. -/
def stripWide (work : List (BitVec 32)) (max stripped : Nat) : List (BitVec 32) × Nat :=
  if _h : fiveWidest.2 ≤ max - stripped ∧ remainder work fiveWidest.1 = 0 then
    stripWide (divide work fiveWidest.1) max (stripped + fiveWidest.2)
  else (work, stripped)
termination_by max - stripped
decreasing_by have := widest_pos; omega

/-- The second loop of `decimal_double_strip_five`: one five out, while the limbs divide by it and the count allows
it. -/
def stripOne (work : List (BitVec 32)) (max stripped : Nat) : List (BitVec 32) × Nat :=
  if _h : stripped < max ∧ remainder work 5 = 0 then stripOne (divide work 5) max (stripped + 1)
  else (work, stripped)
termination_by max - stripped

/-- `decimal_double_strip_five`: the fives out of the limbs, at most `max` of them. -/
def stripFive (work : List (BitVec 32)) (max : Nat) : List (BitVec 32) × Nat :=
  stripOne (stripWide work max 0).1 max (stripWide work max 0).2

theorem stripWide_spec (max : Nat) (V : Nat) :
    ∀ (stripped : Nat) (work : List (BitVec 32)), stripped ≤ max → value work * 5 ^ stripped = V →
      Divide.Trimmed work →
      (stripWide work max stripped).2 ≤ max ∧
        value (stripWide work max stripped).1 * 5 ^ (stripWide work max stripped).2 = V ∧
        Divide.Trimmed (stripWide work max stripped).1 ∧
        (stripWide work max stripped).1.length ≤ work.length := by
  intro stripped work hs hv ht
  rw [stripWide]
  by_cases h : fiveWidest.2 ≤ max - stripped ∧ remainder work fiveWidest.1 = 0
  · rw [dite_eq_left_of_eq_true (eq_true h)]
    obtain ⟨d1, d2, d3, d4⟩ := divide_spec work fiveWidest.1 (by rw [fiveWidest_eq]; decide) widest_lt
    obtain ⟨i1, i2, i3, i4⟩ := stripWide_spec max V (stripped + fiveWidest.2) (divide work fiveWidest.1) (by omega)
      (by
        obtain ⟨q, hq⟩ := Nat.dvd_of_mod_eq_zero (by rw [← d1]; exact h.2)
        have pw : fiveWidest.1 = 5 ^ fiveWidest.2 := by rw [fiveWidest_eq]
        rw [d2, hq, Nat.mul_div_cancel_left _ (by rw [fiveWidest_eq]; decide), ← hv, hq, pw, Nat.pow_add]
        simp only [Nat.mul_comm, Nat.mul_left_comm])
      d3
    exact ⟨i1, i2, i3, by omega⟩
  · rw [dite_eq_right_of_eq_false (eq_false h)]
    exact ⟨hs, hv, ht, Nat.le_refl _⟩
termination_by stripped => max - stripped
decreasing_by have := widest_pos; omega

theorem stripOne_spec (max : Nat) (V : Nat) :
    ∀ (stripped : Nat) (work : List (BitVec 32)), stripped ≤ max → value work * 5 ^ stripped = V →
      Divide.Trimmed work →
      (stripOne work max stripped).2 ≤ max ∧
        value (stripOne work max stripped).1 * 5 ^ (stripOne work max stripped).2 = V ∧
        ((stripOne work max stripped).2 < max → value (stripOne work max stripped).1 % 5 ≠ 0) ∧
        Divide.Trimmed (stripOne work max stripped).1 ∧
        (stripOne work max stripped).1.length ≤ work.length := by
  intro stripped work hs hv ht
  rw [stripOne]
  by_cases h : stripped < max ∧ remainder work 5 = 0
  · rw [dite_eq_left_of_eq_true (eq_true h)]
    obtain ⟨d1, d2, d3, d4⟩ := divide_spec work 5 (by decide) (by decide)
    obtain ⟨i1, i2, i3, i4, i5⟩ := stripOne_spec max V (stripped + 1) (divide work 5) (by omega)
      (by
        obtain ⟨q, hq⟩ := Nat.dvd_of_mod_eq_zero (by rw [← d1]; exact h.2)
        rw [d2, hq, Nat.mul_div_cancel_left _ (by decide), ← hv, hq, Nat.pow_succ, Nat.mul_comm (5 ^ stripped) 5,
          Nat.mul_assoc, Nat.mul_left_comm])
      d3
    exact ⟨i1, i2, i3, i4, by omega⟩
  · rw [dite_eq_right_of_eq_false (eq_false h)]
    obtain ⟨d1, _⟩ := divide_spec work 5 (by decide) (by decide)
    refine ⟨hs, hv, fun lt z => h ⟨lt, by rw [d1]; exact z⟩, ht, Nat.le_refl _⟩
termination_by stripped => max - stripped

/-- The strip takes `s` fives out, at most `max`. The limbs times `5 ^ s` give the limbs as they were. Below `max`, the
limbs hold no more fives. -/
theorem stripFive_spec (work : List (BitVec 32)) (max : Nat) (ht : Divide.Trimmed work) :
    (stripFive work max).2 ≤ max ∧ value (stripFive work max).1 * 5 ^ (stripFive work max).2 = value work ∧
      ((stripFive work max).2 < max → value (stripFive work max).1 % 5 ≠ 0) ∧
      Divide.Trimmed (stripFive work max).1 ∧ (stripFive work max).1.length ≤ work.length := by
  obtain ⟨w1, w2, w3, w4⟩ := stripWide_spec max (value work) 0 work (Nat.zero_le _) (by simp) ht
  obtain ⟨o1, o2, o3, o4, o5⟩ := stripOne_spec max (value work) _ _ w1 w2 w3
  exact ⟨o1, o2, o3, o4, by unfold stripFive; omega⟩

/-! ## The digits -/

/-- The digit loop of `decimal_double_expand_work`. Each byte must be an ASCII digit, and the limbs take ten times
themselves plus the digit. -/
def readDigits (room : Nat) : List (BitVec 32) → List Nat → Option (List (BitVec 32))
  | work, [] => some work
  | work, d :: ds =>
    if Decimal.digitByte d = true then (multiply room work 10 (d - 48)).bind fun w => readDigits room w ds else none

/-- Within the room, the loop refuses exactly where a byte is not a digit. Otherwise the limbs hold the digits. -/
theorem readDigits_spec (room : Nat) : ∀ (ds : List Nat) (work : List (BitVec 32)), Divide.Trimmed work →
    work.length ≤ room → (value work + 1) * 10 ^ ds.length ≤ 2 ^ (32 * room) →
    (readDigits room work ds = none ↔ ∃ d ∈ ds, Decimal.digitByte d = false) ∧
    ∀ w, readDigits room work ds = some w →
      value w = value work * 10 ^ ds.length + Decimal.digitsValue ds ∧ Divide.Trimmed w ∧ w.length ≤ room
  | [], work, ht, hr, _ => by
    refine ⟨⟨fun e => by simp [readDigits] at e, fun ⟨d, m, _⟩ => by simp at m⟩, fun w e => ?_⟩
    simp only [readDigits, Option.some.injEq] at e
    subst e
    simp [Decimal.digitsValue, ht, hr]
  | d :: ds, work, ht, hr, hb => by
    simp only [readDigits]
    by_cases c : Decimal.digitByte d = true
    · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
      have dd : d - 48 < 10 := by
        simp only [Decimal.digitByte, decide_eq_true_eq] at c
        omega
      obtain ⟨m1, m2⟩ := multiply_spec room work 10 (d - 48) (by decide) (by omega) hr
      simp only [List.length_cons, Nat.pow_succ] at hb
      have p1 : 1 ≤ 10 ^ ds.length := Nat.pow_pos (by decide)
      have big : (value work + 1) * 10 ≤ (value work + 1) * (10 ^ ds.length * 10) :=
        Nat.mul_le_mul_left _ (by omega)
      cases e : multiply room work 10 (d - 48) with
      | none => exact absurd (m2.mp e) (by omega)
      | some w =>
        obtain ⟨v1, v2, v3⟩ := m1 w e
        have ih := readDigits_spec room ds w (v3 ht (by decide)) v2 (by
          rw [v1]
          have s : value work * 10 + (d - 48) + 1 ≤ (value work + 1) * 10 := by omega
          calc (value work * 10 + (d - 48) + 1) * 10 ^ ds.length
              ≤ (value work + 1) * 10 * 10 ^ ds.length := Nat.mul_le_mul_right _ s
            _ = (value work + 1) * (10 ^ ds.length * 10) := by rw [Nat.mul_assoc, Nat.mul_comm 10]
            _ ≤ _ := hb)
        simp only [Option.bind_some]
        refine ⟨⟨fun n => ?_, fun ⟨x, m, hx⟩ => ?_⟩, fun w' e' => ?_⟩
        · obtain ⟨x, m, hx⟩ := ih.1.mp n
          exact ⟨x, List.mem_cons_of_mem d m, hx⟩
        · rcases List.mem_cons.mp m with h | h
          · subst h
            rw [c] at hx
            exact absurd hx (by decide)
          · exact ih.1.mpr ⟨x, h, hx⟩
        · obtain ⟨a, b, c'⟩ := ih.2 w' e'
          refine ⟨?_, b, c'⟩
          have dv := Decimal.digitsValue_append [d] ds
          simp only [List.cons_append, List.nil_append] at dv
          rw [a, v1, dv, show Decimal.digitsValue [d] = d - 48 by simp [Decimal.digitsValue], List.length_cons,
            Nat.pow_succ]
          generalize 10 ^ ds.length = P
          generalize Decimal.digitsValue ds = Q
          grind
    · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
      exact ⟨⟨fun _ => ⟨d, List.mem_cons_self, by simpa using c⟩, fun _ => rfl⟩, fun w e => by simp at e⟩

/-! ## The scale -/

/-- `DecimalDoubleResult`. -/
structure Answer where
  e2 : Int
  fits : Bool
  terminates : Bool
  neededBits : Nat

/-- The first part of the scale of `decimal_double_expand_work`. Above the point, the limbs take `5 ^ ex`. Below it,
the fives of the places come out of the limbs. Where places stay, the limbs shift up and divide by their fives, and
the value does not terminate. -/
def scaled (room B : Nat) (work : List (BitVec 32)) (ex : Int) : Option (List (BitVec 32) × Answer) :=
  if 0 ≤ ex then (multiplyFive room work ex.toNat).map fun w => (w, ⟨ex, true, true, 0⟩)
  else if (-ex).toNat - (stripFive work (-ex).toNat).2 = 0 then
    some ((stripFive work (-ex).toNat).1, ⟨ex, true, true, 0⟩)
  else
    (shiftLeft room (stripFive work (-ex).toNat).1 (B + 1 + 3 * ((-ex).toNat - (stripFive work (-ex).toNat).2))).map
      fun w => (divideFive w ((-ex).toNat - (stripFive work (-ex).toNat).2),
        ⟨ex - ((B + 1 + 3 * ((-ex).toNat - (stripFive work (-ex).toNat).2) : Nat) : Int), false, false, 0⟩)

/-- A value that terminates loses its trailing zeros, and its bits are the bits that it needs. -/
def settle (w : List (BitVec 32)) (a : Answer) : List (BitVec 32) × Answer :=
  if a.terminates = true then
    (shiftRight w (trailingZeros w),
      {a with e2 := a.e2 + (trailingZeros w : Int), neededBits := bitsOf (shiftRight w (trailingZeros w))})
  else (w, a)

/-- The bits past `B` come out, and the value does not fit. -/
def narrow (B : Nat) (w : List (BitVec 32)) (a : Answer) : List (BitVec 32) × Answer :=
  if B < bitsOf w then
    (shiftRight w (bitsOf w - B), {a with e2 := a.e2 + ((bitsOf w - B : Nat) : Int), fits := false})
  else (w, a)

/-- The scale of `decimal_double_expand_work`, after the digits. No used limbs give 0 at the scale 0. -/
def scale (room B : Nat) (work : List (BitVec 32)) (ex : Int) : Option (List (BitVec 32) × Answer) :=
  if work.length = 0 then some (work, ⟨0, true, true, 0⟩)
  else (scaled room B work ex).map fun r => narrow B (settle r.1 r.2).1 (settle r.1 r.2).2

/-! ## The arithmetic of the scale -/

/-- A product with `2 ^ S` that five divides has a factor that five divides. -/
theorem five_of_two_pow (a : Nat) : ∀ S, (a * 2 ^ S) % 5 = 0 → a % 5 = 0
  | 0, h => by simpa using h
  | S + 1, h => by
    apply five_of_two_pow a S
    rw [Nat.pow_succ, ← Nat.mul_assoc] at h
    generalize a * 2 ^ S = b at h ⊢
    omega

/-- Two counts of twos with the same difference compare the same two sides. -/
theorem twos_norm (A B T S : Nat) (k : Int) (hk : (T : Int) - S = k) :
    (A * 2 ^ T ≤ B * 2 ^ S ↔ A * 2 ^ k.toNat ≤ B * 2 ^ (-k).toNat) ∧
      (B * 2 ^ S < A * 2 ^ T ↔ B * 2 ^ (-k).toNat < A * 2 ^ k.toNat) ∧
      (A * 2 ^ T = B * 2 ^ S ↔ A * 2 ^ k.toNat = B * 2 ^ (-k).toNat) := by
  have e : T + (-k).toNat = k.toNat + S := by omega
  have l : ∀ X : Nat, X * 2 ^ T * 2 ^ (-k).toNat = X * 2 ^ k.toNat * 2 ^ S := by
    intro X
    rw [Nat.mul_assoc, ← Nat.pow_add, e, Nat.pow_add, Nat.mul_assoc]
  have r : ∀ X : Nat, X * 2 ^ S * 2 ^ (-k).toNat = X * 2 ^ (-k).toNat * 2 ^ S := by
    intro X
    rw [Nat.mul_assoc, Nat.mul_assoc, Nat.mul_comm (2 ^ S)]
  refine ⟨?_, ?_, ⟨fun h => ?_, fun h => ?_⟩⟩
  · rw [← Nat.mul_le_mul_right_iff (Nat.two_pow_pos ((-k).toNat)), l, r,
      Nat.mul_le_mul_right_iff (Nat.two_pow_pos S)]
  · rw [← Nat.mul_lt_mul_right (Nat.two_pow_pos ((-k).toNat)), l, r, Nat.mul_lt_mul_right (Nat.two_pow_pos S)]
  · apply Nat.eq_of_mul_eq_mul_right (Nat.two_pow_pos S)
    rw [← l, ← r, h]
  · apply Nat.eq_of_mul_eq_mul_right (Nat.two_pow_pos ((-k).toNat))
    rw [l, r, h]

/-- A value over `2 ^ m` at `m` more twos keeps the bracket around `X`. -/
theorem narrow_brackets (W X c T S m : Nat) (h1 : W * c * 2 ^ T ≤ X * 2 ^ S) (h2 : X * 2 ^ S < (W + 1) * c * 2 ^ T) :
    W / 2 ^ m * c * 2 ^ (T + m) ≤ X * 2 ^ S ∧ X * 2 ^ S < (W / 2 ^ m + 1) * c * 2 ^ (T + m) := by
  have r : ∀ Z, Z * c * 2 ^ (T + m) = Z * 2 ^ m * (c * 2 ^ T) := by
    intro Z
    rw [Nat.pow_add]
    simp only [Nat.mul_assoc, Nat.mul_comm, Nat.mul_left_comm]
  have r' : ∀ Z, Z * c * 2 ^ T = Z * (c * 2 ^ T) := fun Z => Nat.mul_assoc _ _ _
  have lo : W / 2 ^ m * 2 ^ m ≤ W := Nat.div_mul_le_self W (2 ^ m)
  have hi : W + 1 ≤ (W / 2 ^ m + 1) * 2 ^ m := by
    have := Nat.lt_div_mul_add (a := W) (Nat.two_pow_pos m)
    rw [Nat.add_mul, Nat.one_mul]
    omega
  rw [r, r]
  rw [r'] at h1 h2
  exact ⟨Nat.le_trans (Nat.mul_le_mul_right _ lo) h1, Nat.lt_of_lt_of_le h2 (Nat.mul_le_mul_right _ hi)⟩

/-- An exact value is its own bracket. -/
theorem exact_brackets (W X c T S : Nat) (hc : 0 < c) (h : W * c * 2 ^ T = X * 2 ^ S) :
    W * c * 2 ^ T ≤ X * 2 ^ S ∧ X * 2 ^ S < (W + 1) * c * 2 ^ T := by
  refine ⟨Nat.le_of_eq h, ?_⟩
  rw [← h, Nat.add_mul, Nat.one_mul, Nat.add_mul]
  have := Nat.mul_pos hc (Nat.two_pow_pos T)
  omega


/-! ## The contract of the scale -/

theorem pow_ne (b n : Nat) (h : 0 < b) : b ^ n ≠ 0 := Nat.pos_iff_ne_zero.mp (Nat.pow_pos h)

/-- The first part of the scale. Where the places terminate, the limbs hold the digits at their fives exactly. Else
the limbs bracket them at `S` twos, carry at least `B + 1` bits, and no count of twos gives them exactly. -/
theorem scaled_spec (room B : Nat) (work : List (BitVec 32)) (ex : Int) (ht : Divide.Trimmed work)
    (hn : value work ≠ 0) (hr : work.length ≤ room)
    (hpos : 0 ≤ ex → value work * 5 ^ ex.toNat < 2 ^ (32 * room))
    (hneg : ex < 0 → work.length + (B + 1 + 3 * (-ex).toNat) / 32 + 1 ≤ room) :
    ∃ w a, scaled room B work ex = some (w, a) ∧ Divide.Trimmed w ∧ value w ≠ 0 ∧ a.neededBits = 0 ∧
      a.fits = a.terminates ∧ (a.terminates = true ↔ (0 ≤ ex ∨ 5 ^ (-ex).toNat ∣ value work)) ∧
      (a.terminates = true → a.e2 = ex ∧ value w * 5 ^ (-ex).toNat = value work * 5 ^ ex.toNat) ∧
      (a.terminates = false → ∃ S : Nat, a.e2 = ex - S ∧
        value w * 5 ^ (-ex).toNat * 2 ^ 0 ≤ value work * 5 ^ ex.toNat * 2 ^ S ∧
        value work * 5 ^ ex.toNat * 2 ^ S < (value w + 1) * 5 ^ (-ex).toNat * 2 ^ 0 ∧ 2 ^ (B + 1) ≤ value w ∧
        ∀ W T S', W * 5 ^ (-ex).toNat * 2 ^ T ≠ value work * 5 ^ ex.toNat * 2 ^ S') := by
  unfold scaled
  by_cases e0 : 0 ≤ ex
  · rw [ite_eq_left_of_eq_true _ _ (eq_true e0)]
    have p0 : (-ex).toNat = 0 := by omega
    obtain ⟨m1, m2⟩ := multiplyFive_spec room ex.toNat work hr
    cases e : multiplyFive room work ex.toNat with
    | none => exact absurd e (m2 (hpos e0))
    | some w =>
      obtain ⟨v1, v2, v3⟩ := m1 w e
      refine ⟨w, ⟨ex, true, true, 0⟩, rfl, v3 ht, ?_, rfl, rfl, ⟨fun _ => Or.inl e0, fun _ => rfl⟩,
        fun _ => ⟨rfl, by rw [p0, v1, Nat.pow_zero, Nat.mul_one]⟩, fun h => by simp at h⟩
      rw [v1]
      exact Nat.mul_ne_zero hn (pow_ne 5 _ (by decide))
  · rw [ite_eq_right_of_eq_false _ _ (eq_false e0)]
    have q0 : ex.toNat = 0 := by omega
    obtain ⟨s1, s2, s3, s4, s5⟩ := stripFive_spec work (-ex).toNat ht
    generalize stripFive work (-ex).toNat = st at s1 s2 s3 s4 s5 ⊢
    have nz : value st.1 ≠ 0 := by
      intro z
      rw [z, Nat.zero_mul] at s2
      exact hn s2.symm
    by_cases l0 : (-ex).toNat - st.2 = 0
    · rw [ite_eq_left_of_eq_true _ _ (eq_true l0)]
      have sp : st.2 = (-ex).toNat := by omega
      refine ⟨st.1, ⟨ex, true, true, 0⟩, rfl, s4, nz, rfl, rfl,
        ⟨fun _ => Or.inr ⟨value st.1, by rw [← s2, sp, Nat.mul_comm]⟩, fun _ => rfl⟩,
        fun _ => ⟨rfl, by rw [q0, ← sp, s2, Nat.pow_zero, Nat.mul_one]⟩, fun h => by simp at h⟩
    · rw [ite_eq_right_of_eq_false _ _ (eq_false l0)]
      have lt : st.2 < (-ex).toNat := by omega
      have s3' := s3 lt
      generalize hl : (-ex).toNat - st.2 = left at l0 ⊢
      have pl : (-ex).toNat = st.2 + left := by omega
      obtain ⟨h1, h2⟩ := shiftLeft_spec room st.1 (B + 1 + 3 * left)
      cases e : shiftLeft room st.1 (B + 1 + 3 * left) with
      | none =>
        exfalso
        have a := h2.mp e
        have b := hneg (by omega)
        omega
      | some w1 =>
        obtain ⟨g1, _, _⟩ := h1 w1 e
        obtain ⟨f1, f2, _⟩ := divideFive_spec left w1
        generalize value st.1 = N' at nz s2 s3' g1
        generalize hsh : B + 1 + 3 * left = sh at g1 ⊢
        have pp : 5 ^ (-ex).toNat = 5 ^ st.2 * 5 ^ left := by rw [pl, Nat.pow_add]
        have five_l : 5 ^ left ≤ 2 ^ (3 * left) := by
          rw [Nat.pow_mul]
          exact Nat.pow_le_pow_left (by decide) left
        rw [g1] at f1
        have p5 : 0 < 5 ^ left := Nat.pow_pos (by decide)
        have lo : value (divideFive w1 left) * 5 ^ left ≤ N' * 2 ^ sh := by
          rw [f1]
          exact Nat.div_mul_le_self _ _
        have hi : N' * 2 ^ sh < (value (divideFive w1 left) + 1) * 5 ^ left := by
          have := Nat.lt_div_mul_add (a := N' * 2 ^ sh) p5
          rw [f1, Nat.add_mul, Nat.one_mul]
          exact this
        have big : 2 ^ (B + 1) ≤ value (divideFive w1 left) := by
          rw [f1, Nat.le_div_iff_mul_le p5]
          have a : 2 ^ (B + 1) * 5 ^ left ≤ 2 ^ (B + 1) * 2 ^ (3 * left) := Nat.mul_le_mul_left _ five_l
          rw [← Nat.pow_add, hsh] at a
          exact Nat.le_trans a (Nat.le_mul_of_pos_left _ (Nat.pos_of_ne_zero nz))
        have l1 : 1 ≤ left := by omega
        have five_left : 5 ^ left = 5 * 5 ^ (left - 1) := by
          rw [← Nat.pow_succ']
          congr 1
          omega
        refine ⟨divideFive w1 left, ⟨ex - (sh : Int), false, false, 0⟩, rfl, f2,
          Nat.pos_iff_ne_zero.mp (Nat.lt_of_lt_of_le (Nat.two_pow_pos _) big), rfl, rfl,
          ⟨fun h => by simp at h, fun h => False.elim ?_⟩, fun h => by simp at h,
          fun _ => ⟨sh, rfl, ?_, ?_, big, ?_⟩⟩
        · rcases h with h | ⟨c, hc⟩
          · exact e0 h
          · rw [← s2, pp, Nat.mul_assoc] at hc
            rw [Nat.mul_comm N'] at hc
            have := Nat.eq_of_mul_eq_mul_left (Nat.pow_pos (by decide)) hc
            rw [this, five_left, Nat.mul_assoc] at s3'
            exact s3' (Nat.mul_mod_right _ _)
        · rw [q0, Nat.pow_zero, ← s2, pp]
          simp only [Nat.mul_one]
          have := Nat.mul_le_mul_right (5 ^ st.2) lo
          calc value (divideFive w1 left) * (5 ^ st.2 * 5 ^ left)
              = value (divideFive w1 left) * 5 ^ left * 5 ^ st.2 := by
                rw [Nat.mul_comm (5 ^ st.2), Nat.mul_assoc]
            _ ≤ N' * 2 ^ sh * 5 ^ st.2 := this
            _ = N' * 5 ^ st.2 * 2 ^ sh := by rw [Nat.mul_right_comm]
        · rw [q0, Nat.pow_zero, ← s2, pp]
          simp only [Nat.mul_one]
          have := Nat.mul_lt_mul_of_pos_right hi (Nat.pow_pos (n := st.2) (show 0 < 5 by decide))
          calc N' * 5 ^ st.2 * 2 ^ sh = N' * 2 ^ sh * 5 ^ st.2 := by rw [Nat.mul_right_comm]
            _ < (value (divideFive w1 left) + 1) * 5 ^ left * 5 ^ st.2 := this
            _ = (value (divideFive w1 left) + 1) * (5 ^ st.2 * 5 ^ left) := by
                rw [Nat.mul_comm (5 ^ st.2), Nat.mul_assoc]
        · intro W' T S' h
          rw [q0, Nat.pow_zero, Nat.mul_one, ← s2, pp] at h
          have a1 : 5 ^ st.2 * (W' * 5 ^ left * 2 ^ T) = W' * (5 ^ st.2 * 5 ^ left) * 2 ^ T := by
            simp only [Nat.mul_assoc, Nat.mul_comm, Nat.mul_left_comm]
          have a2 : N' * 5 ^ st.2 * 2 ^ S' = 5 ^ st.2 * (N' * 2 ^ S') := by
            simp only [Nat.mul_assoc, Nat.mul_comm, Nat.mul_left_comm]
          have h' : 5 ^ st.2 * (W' * 5 ^ left * 2 ^ T) = 5 ^ st.2 * (N' * 2 ^ S') := by rw [a1, h, a2]
          have c := Nat.eq_of_mul_eq_mul_left (Nat.pow_pos (by decide)) h'
          have m5 : N' * 2 ^ S' % 5 = 0 := by
            rw [← c]
            apply Nat.mod_eq_zero_of_dvd
            refine ⟨W' * 5 ^ (left - 1) * 2 ^ T, ?_⟩
            rw [five_left]
            simp only [Nat.mul_comm, Nat.mul_left_comm]
          exact s3' (five_of_two_pow N' S' m5)


/-- A value that terminates loses its trailing zeros and becomes odd. Its bits are the bits that it needs. -/
theorem settle_spec (w : List (BitVec 32)) (a : Answer) (ht : Divide.Trimmed w) (hn : value w ≠ 0) :
    Divide.Trimmed (settle w a).1 ∧ value (settle w a).1 ≠ 0 ∧ (settle w a).2.fits = a.fits ∧
      (settle w a).2.terminates = a.terminates ∧
      (a.terminates = true → ∃ z : Nat, (settle w a).2.e2 = a.e2 + z ∧ value (settle w a).1 * 2 ^ z = value w ∧
        value (settle w a).1 % 2 = 1 ∧ (settle w a).2.neededBits = bitsOf (settle w a).1) ∧
      (a.terminates = false → settle w a = (w, a)) := by
  unfold settle
  by_cases t : a.terminates = true
  · rw [ite_eq_left_of_eq_true _ _ (eq_true t)]
    obtain ⟨z1, z2⟩ := trailingZeros_spec w hn
    obtain ⟨r1, r2, _⟩ := shiftRight_spec w (trailingZeros w)
    have odd : value (shiftRight w (trailingZeros w)) % 2 = 1 := by rw [r1]; exact z2
    refine ⟨r2, fun e => by rw [e] at odd; simp at odd, rfl, rfl, fun _ => ⟨trailingZeros w, rfl, ?_, odd, rfl⟩,
      fun f => by rw [t] at f; simp at f⟩
    rw [r1]
    exact Nat.div_mul_cancel (Nat.dvd_of_mod_eq_zero z1)
  · rw [ite_eq_right_of_eq_false _ _ (eq_false t)]
    exact ⟨ht, hn, rfl, rfl, fun h => absurd h t, fun _ => rfl⟩

/-- Past `B` bits, the value loses its low bits and keeps exactly `B`. Otherwise it stays. -/
theorem narrow_spec (B : Nat) (hB : 1 ≤ B) (w : List (BitVec 32)) (a : Answer) (ht : Divide.Trimmed w) :
    Divide.Trimmed (narrow B w a).1 ∧ value (narrow B w a).1 < 2 ^ B ∧
      (narrow B w a).2.terminates = a.terminates ∧ (narrow B w a).2.neededBits = a.neededBits ∧
      (B < bitsOf w → ∃ m : Nat, 1 ≤ m ∧ (narrow B w a).2.e2 = a.e2 + m ∧ value (narrow B w a).1 = value w / 2 ^ m ∧
        (narrow B w a).2.fits = false ∧ 2 ^ (B - 1) ≤ value (narrow B w a).1) ∧
      (¬ B < bitsOf w → narrow B w a = (w, a)) := by
  obtain ⟨b1, b2⟩ := bitsOf_spec w ht
  unfold narrow
  by_cases c : B < bitsOf w
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
    obtain ⟨r1, r2, _⟩ := shiftRight_spec w (bitsOf w - B)
    have nz : value w ≠ 0 := by
      intro z
      have := (trimmed_iff w).mp ht
      rw [z] at this
      have len0 : w.length = 0 := by
        rcases this with h | h
        · exact h
        · exact absurd h (Nat.not_le.mpr (Nat.two_pow_pos _))
      unfold bitsOf at c
      rw [ite_eq_left_of_eq_true _ _ (eq_true len0)] at c
      omega
    have top := b2 nz
    have pw : 2 ^ bitsOf w = 2 ^ B * 2 ^ (bitsOf w - B) := by rw [← Nat.pow_add]; congr 1; omega
    have pw' : 2 ^ (bitsOf w - 1) = 2 ^ (B - 1) * 2 ^ (bitsOf w - B) := by rw [← Nat.pow_add]; congr 1; omega
    refine ⟨r2, ?_, rfl, rfl, fun _ => ⟨bitsOf w - B, by omega, rfl, r1, rfl, ?_⟩, fun h => absurd c h⟩
    · rw [r1, Nat.div_lt_iff_lt_mul (Nat.two_pow_pos _), ← pw]
      exact b1
    · rw [r1, Nat.le_div_iff_mul_le (Nat.two_pow_pos _), ← pw']
      exact top
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
    exact ⟨ht, Nat.lt_of_lt_of_le b1 (Nat.pow_le_pow_right (by decide) (by omega)), rfl, rfl,
      fun h => absurd h c, fun _ => rfl⟩

/-- What `decimal_double_expand` gives for the digits `N` at ten to `ex`. The limbs `w` hold their used limbs below
`2 ^ B`, and `w * 2 ^ e2` brackets `N * 10 ^ ex` from below within one unit. Both sides take `5 ^ p`, `5 ^ q` and
`2 ^ -k` to stay whole. The answer fits exactly where the bracket is an equality. A value that does not fit carries
exactly `B` bits. A value that terminates has an odd significand of `neededBits` bits. -/
abbrev Expanded (B N : Nat) (ex : Int) (w : List (BitVec 32)) (a : Answer) : Prop :=
  Divide.Trimmed w ∧ value w < 2 ^ B ∧
    value w * 5 ^ (-ex).toNat * 2 ^ (a.e2 - ex).toNat ≤ N * 5 ^ ex.toNat * 2 ^ (-(a.e2 - ex)).toNat ∧
    N * 5 ^ ex.toNat * 2 ^ (-(a.e2 - ex)).toNat < (value w + 1) * 5 ^ (-ex).toNat * 2 ^ (a.e2 - ex).toNat ∧
    (a.fits = true ↔ value w * 5 ^ (-ex).toNat * 2 ^ (a.e2 - ex).toNat = N * 5 ^ ex.toNat * 2 ^ (-(a.e2 - ex)).toNat) ∧
    (a.fits = false → 2 ^ (B - 1) ≤ value w) ∧
    (a.terminates = true ↔ (0 ≤ ex ∨ 5 ^ (-ex).toNat ∣ N)) ∧
    (a.terminates = false → a.neededBits = 0) ∧
    (N ≠ 0 → a.terminates = true → ∃ M T S : Nat, M % 2 = 1 ∧ M < 2 ^ a.neededBits ∧
      2 ^ (a.neededBits - 1) ≤ M ∧ M * 5 ^ (-ex).toNat * 2 ^ T = N * 5 ^ ex.toNat * 2 ^ S)

/-- The contract of the scale. The limbs bracket the digits times ten to `ex` at the scale `e2`: `W * 2 ^ e2` is at
most the value and `(W + 1) * 2 ^ e2` is above it. Both sides take `5 ^ p`, `5 ^ q` and `2 ^ -k` to stay whole. The
answer fits exactly where the bracket is an equality. A value that does not fit carries exactly `B` bits. -/
theorem scale_spec (room B : Nat) (hB : 1 ≤ B) (work : List (BitVec 32)) (ex : Int) (ht : Divide.Trimmed work)
    (hr : work.length ≤ room)
    (hpos : 0 ≤ ex → value work * 5 ^ ex.toNat < 2 ^ (32 * room))
    (hneg : ex < 0 → work.length + (B + 1 + 3 * (-ex).toNat) / 32 + 1 ≤ room) :
    ∃ w a, scale room B work ex = some (w, a) ∧ Expanded B (value work) ex w a := by
  unfold scale
  by_cases z : work.length = 0
  · rw [ite_eq_left_of_eq_true _ _ (eq_true z)]
    rw [List.length_eq_zero_iff] at z
    subst z
    have p := Nat.mul_pos (Nat.pow_pos (n := (-ex).toNat) (show 0 < 5 by decide))
      (Nat.two_pow_pos ((0 : Int) - ex).toNat)
    have v0 : value [] = 0 := rfl
    refine ⟨[], ⟨0, true, true, 0⟩, rfl, ht, Nat.two_pow_pos B, by simp only [v0, Nat.zero_mul]; exact Nat.le_refl 0,
      by simp only [v0, Nat.zero_mul, Nat.zero_add, Nat.one_mul]; exact p,
      ⟨fun _ => by simp only [v0, Nat.zero_mul], fun _ => rfl⟩,
      fun h => by simp at h, ⟨fun _ => Or.inr (Nat.dvd_zero _), fun _ => rfl⟩, fun h => by simp at h,
      fun h => absurd rfl h⟩
  · rw [ite_eq_right_of_eq_false _ _ (eq_false z)]
    have hn : value work ≠ 0 := by
      have := (trimmed_iff work).mp ht
      rcases this with h | h
      · exact absurd h z
      · exact Nat.pos_iff_ne_zero.mp (Nat.lt_of_lt_of_le (Nat.two_pow_pos _) h)
    obtain ⟨w1, a1, e1, t1, n1, nb1, ft1, tiff, tex, tinex⟩ := scaled_spec room B work ex ht hn hr hpos hneg
    rw [e1]
    obtain ⟨st1, st2, st3, st4, st5, st6⟩ := settle_spec w1 a1 t1 n1
    obtain ⟨nr1, nr2, nr3, nr4, nr5, nr6⟩ := narrow_spec B hB (settle w1 a1).1 (settle w1 a1).2 st1
    refine ⟨(narrow B (settle w1 a1).1 (settle w1 a1).2).1, (narrow B (settle w1 a1).1 (settle w1 a1).2).2, rfl,
      nr1, nr2, ?_⟩
    generalize hS : settle w1 a1 = S at st1 st2 st3 st4 st5 st6 nr1 nr2 nr3 nr4 nr5 nr6
    generalize hR : narrow B S.1 S.2 = R at nr1 nr2 nr3 nr4 nr5 nr6
    rw [nr3, st4, nr4]
    have p5 : 0 < 5 ^ (-ex).toNat := Nat.pow_pos (by decide)
    cases tt : a1.terminates
    · rw [tt] at tiff
      obtain ⟨S0, se, b1, b2, big, nd⟩ := tinex tt
      have same : S = (w1, a1) := st6 tt
      subst same
      have gt : B < bitsOf w1 := by
        have := (bitsOf_spec w1 t1).1
        have : 2 ^ (B + 1) < 2 ^ bitsOf w1 := Nat.lt_of_le_of_lt big this
        have := (Nat.pow_lt_pow_iff_right (by decide : 1 < 2)).mp this
        omega
      obtain ⟨m, _, me, mv, mf, mbig⟩ := nr5 gt
      obtain ⟨n1', n2'⟩ := narrow_brackets (value w1) (value work * 5 ^ ex.toNat) (5 ^ (-ex).toNat) 0 S0 m b1 b2
      rw [← mv, Nat.zero_add] at n1' n2'
      have hk : ((m : Nat) : Int) - (S0 : Nat) = R.2.e2 - ex := by rw [me, se]; omega
      have lo := (twos_norm (value R.1 * 5 ^ (-ex).toNat) (value work * 5 ^ ex.toNat) m S0 _ hk).1.mp n1'
      have hi := (twos_norm ((value R.1 + 1) * 5 ^ (-ex).toNat) (value work * 5 ^ ex.toNat) m S0 _ hk).2.1.mp n2'
      refine ⟨lo, hi, ⟨fun h => by rw [mf] at h; simp at h, fun h => absurd h (nd _ _ _)⟩, fun _ => mbig, tiff,
        fun _ => nb1, fun _ h => by simp at h⟩
    · rw [tt] at tiff
      obtain ⟨ae, ex1⟩ := tex tt
      obtain ⟨z0, ze, zv, zodd, zneed⟩ := st5 tt
      have exact : value S.1 * 5 ^ (-ex).toNat * 2 ^ z0 = value work * 5 ^ ex.toNat * 2 ^ 0 := by
        rw [Nat.pow_zero, Nat.mul_one, ← ex1, ← zv, Nat.mul_right_comm]
      have needed : value work ≠ 0 → true = true → ∃ M T S' : Nat, M % 2 = 1 ∧ M < 2 ^ S.2.neededBits ∧
          2 ^ (S.2.neededBits - 1) ≤ M ∧ M * 5 ^ (-ex).toNat * 2 ^ T = value work * 5 ^ ex.toNat * 2 ^ S' := by
        intro _ _
        obtain ⟨bb1, bb2⟩ := bitsOf_spec S.1 st1
        rw [zneed]
        exact ⟨value S.1, z0, 0, zodd, bb1, bb2 st2, exact⟩
      obtain ⟨eb1, eb2⟩ := exact_brackets (value S.1) (value work * 5 ^ ex.toNat) (5 ^ (-ex).toNat) z0 0 p5 exact
      by_cases nb : B < bitsOf S.1
      · obtain ⟨m, m1, me, mv, mf, mbig⟩ := nr5 nb
        obtain ⟨n1', n2'⟩ := narrow_brackets (value S.1) (value work * 5 ^ ex.toNat) (5 ^ (-ex).toNat) z0 0 m eb1 eb2
        rw [← mv] at n1' n2'
        have hk : ((z0 + m : Nat) : Int) - (0 : Nat) = R.2.e2 - ex := by rw [me, ze, ae]; omega
        have tn := twos_norm (value R.1 * 5 ^ (-ex).toNat) (value work * 5 ^ ex.toNat) (z0 + m) 0 _ hk
        have hi :=
          (twos_norm ((value R.1 + 1) * 5 ^ (-ex).toNat) (value work * 5 ^ ex.toNat) (z0 + m) 0 _ hk).2.1.mp n2'
        refine ⟨tn.1.mp n1', hi, ⟨fun h => by rw [mf] at h; simp at h, fun h => False.elim ?_⟩, fun _ => mbig,
          tiff, fun h => by simp at h, needed⟩
        have e := tn.2.2.mpr h
        rw [← exact] at e
        have e' : value R.1 * 2 ^ m * (5 ^ (-ex).toNat * 2 ^ z0) = value S.1 * (5 ^ (-ex).toNat * 2 ^ z0) := by
          rw [← Nat.mul_assoc (value S.1), ← e, Nat.pow_add]
          simp only [Nat.mul_assoc, Nat.mul_comm, Nat.mul_left_comm]
        have c := Nat.eq_of_mul_eq_mul_right (Nat.mul_pos p5 (Nat.two_pow_pos z0)) e'
        have ev : value S.1 % 2 = 0 := by
          rw [← c, show 2 ^ m = 2 * 2 ^ (m - 1) by rw [← Nat.pow_succ']; congr 1; omega]
          apply Nat.mod_eq_zero_of_dvd
          exact ⟨value R.1 * 2 ^ (m - 1), Nat.mul_left_comm _ _ _⟩
        omega
      · have same : R = (S.1, S.2) := nr6 nb
        subst same
        have hk : ((z0 : Nat) : Int) - (0 : Nat) = S.2.e2 - ex := by rw [ze, ae]; omega
        have tn := twos_norm (value S.1 * 5 ^ (-ex).toNat) (value work * 5 ^ ex.toNat) z0 0 _ hk
        have hi := (twos_norm ((value S.1 + 1) * 5 ^ (-ex).toNat) (value work * 5 ^ ex.toNat) z0 0 _ hk).2.1.mp eb2
        have ft : S.2.fits = true := by rw [st3, ft1, tt]
        refine ⟨tn.1.mp eb1, hi, ⟨fun _ => tn.2.2.mp exact, fun _ => ft⟩, fun h => by rw [ft] at h; simp at h,
          tiff, fun h => by simp at h, needed⟩

/-! ## The entry -/

/-- `decimal_double_expand_work`: the digits into the limbs, then the scale. -/
def expandWork (room B : Nat) (digits : List Nat) (ex : Int) : Option (List (BitVec 32) × Answer) :=
  (readDigits room [] digits).bind fun w => scale room B w ex

/-- The bits that `decimal_double_expand` gives the work past the digits: three for each place, the width and one
bit above it, and three limbs. -/
def tailBits (B : Nat) (ex : Int) : Nat := 3 * ex.natAbs + B + 1 + 3 * 32

/-- The limbs of the work: four bits for each digit, and the tail. -/
def roomOf (B count : Nat) (ex : Int) : Nat := (4 * count + tailBits B ex) / 32

/-- `decimal_double_expand`. No digits, a room past the bounds of the C or a cell that the pool refuses is a
refusal. -/
def expand (B : Nat) (digits : List Nat) (ex : Int) (taken : Bool) : Option (List (BitVec 32) × Answer) :=
  if digits.length = 0 then none
  else if (2 ^ 64 - 1 - tailBits B ex) / 4 < digits.length then none
  else if (2 ^ 64 - 1) / 4 < roomOf B digits.length ex then none
  else if taken = false then none
  else expandWork (roomOf B digits.length ex) B digits ex

theorem ten_pow (c : Nat) : 10 ^ c ≤ 2 ^ (4 * c) := by
  rw [Nat.pow_mul]
  exact Nat.pow_le_pow_left (by decide) c

theorem five_pow (q : Nat) : 5 ^ q ≤ 2 ^ (3 * q) := by
  rw [Nat.pow_mul]
  exact Nat.pow_le_pow_left (by decide) q

/-- Within the bounds of the C and with the cell, `decimal_double_expand` refuses exactly where a byte is not a digit.
Otherwise it gives the limbs and the answer of `Expanded` for the digits. Thus the room of the work never runs out. -/
theorem expand_spec (B : Nat) (hB : 1 ≤ B) (digits : List Nat) (ex : Int) (hc : 0 < digits.length)
    (h1 : digits.length ≤ (2 ^ 64 - 1 - tailBits B ex) / 4) (h2 : roomOf B digits.length ex ≤ (2 ^ 64 - 1) / 4) :
    (expand B digits ex true = none ↔ ∃ d ∈ digits, Decimal.digitByte d = false) ∧
      ∀ w a, expand B digits ex true = some (w, a) → Expanded B (Decimal.digitsValue digits) ex w a := by
  unfold expand
  rw [ite_eq_right_of_eq_false _ _ (eq_false (by omega)), ite_eq_right_of_eq_false _ _ (eq_false (by omega)),
    ite_eq_right_of_eq_false _ _ (eq_false (by omega)), ite_eq_right_of_eq_false _ _ (eq_false (by simp))]
  unfold expandWork
  generalize hroom : roomOf B digits.length ex = room
  have r32 : 4 * digits.length + 3 * ex.natAbs ≤ 32 * room := by
    rw [← hroom]
    unfold roomOf tailBits
    omega
  have tz : Divide.Trimmed ([] : List (BitVec 32)) := fun h => absurd h (by simp)
  have tb : (value [] + 1) * 10 ^ digits.length ≤ 2 ^ (32 * room) := by
    simp only [show value ([] : List (BitVec 32)) = 0 from rfl, Nat.zero_add, Nat.one_mul]
    exact Nat.le_trans (ten_pow _) (Nat.pow_le_pow_right (by decide) (by omega))
  obtain ⟨d1, d2⟩ := readDigits_spec room digits [] tz (Nat.zero_le _) tb
  cases e : readDigits room [] digits with
  | none =>
    exact ⟨⟨fun _ => d1.mp e, fun _ => rfl⟩, fun w a h => by simp at h⟩
  | some w0 =>
    obtain ⟨v1, v2, v3⟩ := d2 w0 e
    simp only [show value ([] : List (BitVec 32)) = 0 from rfl, Nat.zero_mul, Nat.zero_add] at v1
    have all : ∀ x ∈ digits, Decimal.digitByte x = true := by
      intro x m
      cases hd : Decimal.digitByte x
      · exact absurd (d1.mpr ⟨x, m, hd⟩) (by rw [e]; simp)
      · rfl
    have lt : Decimal.digitsValue digits < 2 ^ (4 * digits.length) :=
      Nat.lt_of_lt_of_le (Decimal.digitsValue_lt digits all) (ten_pow _)
    have hpos : 0 ≤ ex → value w0 * 5 ^ ex.toNat < 2 ^ (32 * room) := by
      intro _
      rw [v1]
      have a := Nat.mul_lt_mul_of_lt_of_le lt (five_pow ex.toNat) (Nat.pow_pos (by decide))
      rw [← Nat.pow_add] at a
      exact Nat.lt_of_lt_of_le a (Nat.pow_le_pow_right (by decide) (by omega))
    have hneg : ex < 0 → w0.length + (B + 1 + 3 * (-ex).toNat) / 32 + 1 ≤ room := by
      intro _
      have len : w0.length ≤ (4 * digits.length + 31) / 32 := by
        apply (Divide.trimmed_lt w0 v2 _).mp
        rw [v1]
        exact Nat.lt_of_lt_of_le lt (Nat.pow_le_pow_right (by decide) (by omega))
      rw [← hroom]
      unfold roomOf tailBits
      omega
    obtain ⟨w, a, s1, s2⟩ := scale_spec room B hB w0 ex v2 v3 hpos hneg
    simp only [Option.bind_some, s1]
    refine ⟨⟨fun h => by simp at h, fun ⟨d, m, hd⟩ => absurd (d1.mpr ⟨d, m, hd⟩) (by rw [e]; simp)⟩,
      fun w' a' h => ?_⟩
    simp only [Option.some.injEq, Prod.mk.injEq] at h
    obtain ⟨hw, ha⟩ := h
    subst hw
    subst ha
    rw [← v1]
    exact s2

/-- The candidate takes the limbs: where `B` is `32 * L`, there are `L` limbs or fewer. -/
theorem candidate_fits (B L N : Nat) (ex : Int) (w : List (BitVec 32)) (a : Answer) (hL : B = 32 * L)
    (h : Expanded B N ex w a) : w.length ≤ L :=
  (Divide.trimmed_lt w h.1 L).mp (by rw [← hL]; exact h.2.1)

end ExactTypes.DecimalDouble
