import ExactTypes.Integer

/-!
# exact_types, the shift to the left

`orior_exact_shift_left` multiplies an integer by `2 ^ bits`. It finds the used limbs and the bit length of the
magnitude, and gives `ORIOR_EXACT_WILL_NOT_FIT` where the product needs more bits than the width holds. Otherwise a
walk from the top limb down writes each limb in place from two limbs at its own index or below.

- `digit`, `testBit_digit`, `digit_lt`. Limb `k` of an integer: the 32 bits from bit `32 * k` up.
- `value_digit`, `value_of_digits`. The limbs of a magnitude are the limbs of its integer. Limbs that are the limbs
  of an integer hold that integer below the top of the width.
- `leadingZeros`, `top_bit`, `leadingZeros_steps`, `leadingZeros_bounds`. `limb_leading_zeros` on a limb that is not
  zero.
- `digit_shift_whole`, `digit_shift_low`, `digit_high`. The limbs of an integer times `2 ^ (32 * whole)`, and the
  limbs from the top of an integer up.
- `source_limb`, `shiftValue`, `shiftValue_digit`. The limb that the walk writes is a limb of the integer times
  `2 ^ part`.
- `shiftWalk`, `shiftValue_congr`, `getD_set`, `shiftWalk_getD`. The walk reads each limb before it writes over it.
- `zeroBelow`, `zeroBelow_getD`. The loop that writes 0 below `whole`.
- `bitLength_bounds`, `fits_iff`. The bit length of the C, and the test of the width.
- `shiftLeft`, `shiftLeft_spec`. `orior_exact_shift_left` meets `Meets` with the integer times `2 ^ bits`.
-/

namespace ExactTypes.Shift

open ExactTypes.Limbs ExactTypes.Integer

/-- Limb `k` of the integer `n`: the 32 bits from bit `32 * k` up. -/
def digit (n k : Nat) : Nat := n / 2 ^ (32 * k) % 2 ^ 32

/-- Bit `j` of limb `k` is bit `32 * k + j` of the integer, and each bit from 32 up is 0. -/
theorem testBit_digit (n k j : Nat) : (digit n k).testBit j = (decide (j < 32) && n.testBit (32 * k + j)) := by
  unfold digit
  rw [Nat.testBit_mod_two_pow, Nat.testBit_div_two_pow, Nat.add_comm j]

/-- A limb of an integer is below `2 ^ 32`. -/
theorem digit_lt (n k : Nat) : digit n k < 2 ^ 32 := Nat.mod_lt _ (Nat.two_pow_pos 32)

/-- Each limb of a magnitude is the limb of its integer at the same index. Past the end, both are 0. -/
theorem value_digit (limbs : List (BitVec 32)) : ∀ k, (limbs.getD k 0).toNat = digit (value limbs) k := by
  induction limbs with
  | nil => intro k; simp [value, digit]
  | cons limb rest ih =>
    intro k
    have hl := limb.isLt
    cases k with
    | zero =>
      simp only [List.getD_cons_zero, digit, Nat.mul_zero, Nat.pow_zero, Nat.div_one, value]
      omega
    | succ k =>
      simp only [List.getD_cons_succ, ih k, digit, value]
      rw [show 32 * (k + 1) = 32 + 32 * k by omega, Nat.pow_add, ← Nat.div_div_eq_div_mul]
      rw [show limb.toNat + 2 ^ 32 * value rest = limb.toNat + value rest * 2 ^ 32 by rw [Nat.mul_comm]]
      rw [Nat.add_mul_div_right _ _ (Nat.two_pow_pos 32), Nat.div_eq_of_lt hl, Nat.zero_add]

/-- Limbs that are the limbs of `n` hold `n` below the top of the width. -/
theorem value_of_digits (limbs : List (BitVec 32)) :
    ∀ n, (∀ k, k < limbs.length → (limbs.getD k 0).toNat = digit n k) → value limbs = n % 2 ^ (32 * limbs.length) := by
  induction limbs with
  | nil => intro n _; simp [value, Nat.mod_one]
  | cons limb rest ih =>
    intro n h
    have h0 := h 0 (by simp)
    simp only [List.getD_cons_zero, digit, Nat.mul_zero, Nat.pow_zero, Nat.div_one] at h0
    have hr := ih (n / 2 ^ 32) (fun k hk => by
      have := h (k + 1) (by simp; omega)
      simp only [List.getD_cons_succ] at this
      rw [this]
      unfold digit
      rw [Nat.div_div_eq_div_mul, ← Nat.pow_add, show 32 * (k + 1) = 32 + 32 * k by omega])
    simp only [value, List.length_cons, hr, h0]
    rw [show 32 * (rest.length + 1) = 32 + 32 * rest.length by omega, Nat.pow_add, Nat.mod_mul]

/-- `limb_leading_zeros`: the count of shifts to the left that bring the top bit of the limb to bit 31. The C stops
at the first set top bit. Here a count of 32 steps bounds the loop, which the C does not need on a limb that is not
zero. -/
def leadingZeros (word : BitVec 32) : Nat → Nat
  | 0 => 0
  | k + 1 => if word &&& 0x80000000#32 = 0#32 then leadingZeros (word <<< 1) k + 1 else 0

/-- The top bit test of the C. -/
theorem top_bit (word : BitVec 32) : word &&& 0x80000000#32 = 0#32 ↔ word.toNat < 2 ^ 31 := by
  have e : word &&& 0x80000000#32 = 0#32 ↔ word < 0x80000000#32 := by bv_decide
  rw [e, BitVec.lt_def]
  simp

/-- Take `k` shifts that bring a bit of the limb to bit 31 or above. The count of the C is at most `k`, and the limb
times `2 ^ count` has its top bit at bit 31. -/
theorem leadingZeros_steps : ∀ (k : Nat) (word : BitVec 32), 2 ^ 31 ≤ word.toNat * 2 ^ k →
    leadingZeros word k ≤ k ∧ 2 ^ 31 ≤ word.toNat * 2 ^ leadingZeros word k ∧
      word.toNat * 2 ^ leadingZeros word k < 2 ^ 32 := by
  intro k
  induction k with
  | zero =>
    intro word h
    have := word.isLt
    simp only [leadingZeros, Nat.pow_zero, Nat.mul_one] at h ⊢
    exact ⟨Nat.le_refl 0, h, this⟩
  | succ k ih =>
    intro word h
    have wl := word.isLt
    by_cases t : word &&& 0x80000000#32 = 0#32
    · have lo := (top_bit word).mp t
      have sh : (word <<< 1).toNat = word.toNat * 2 := by
        rw [BitVec.toNat_shiftLeft, Nat.shiftLeft_eq, Nat.pow_one]
        rw [two_32] at wl
        have : (2 : Nat) ^ 31 = 2147483648 := by decide
        omega
      have h' : 2 ^ 31 ≤ (word <<< 1).toNat * 2 ^ k := by
        rw [sh, Nat.mul_assoc, ← Nat.pow_succ']
        exact h
      obtain ⟨a, b, c⟩ := ih (word <<< 1) h'
      simp only [leadingZeros, t, ↓reduceIte]
      rw [sh, Nat.mul_assoc, ← Nat.pow_succ'] at b c
      exact ⟨by omega, b, c⟩
    · have hi : ¬ word.toNat < 2 ^ 31 := fun e => t ((top_bit word).mpr e)
      simp only [leadingZeros, t, ↓reduceIte, Nat.pow_zero, Nat.mul_one]
      exact ⟨Nat.zero_le _, by omega, wl⟩

/-- On a limb that is not zero, the count is at most 31, and the limb lies in `[2 ^ (31 - count), 2 ^ (32 - count))`. -/
theorem leadingZeros_bounds (word : BitVec 32) (h : word ≠ 0#32) :
    leadingZeros word 32 ≤ 31 ∧ 2 ^ 31 ≤ word.toNat * 2 ^ leadingZeros word 32 ∧
      word.toNat * 2 ^ leadingZeros word 32 < 2 ^ 32 := by
  have pos : 0 < word.toNat := by
    have : word.toNat ≠ 0 := fun e => h (BitVec.eq_of_toNat_eq (by simpa using e))
    omega
  obtain ⟨a, b, c⟩ := leadingZeros_steps 32 word (by
    have := Nat.mul_le_mul_right (2 ^ 32) pos
    rw [Nat.one_mul] at this
    exact Nat.le_trans (Nat.pow_le_pow_right (by decide) (by decide)) this)
  refine ⟨?_, b, c⟩
  by_cases e : leadingZeros word 32 = 32
  · rw [e] at c
    have := Nat.mul_le_mul_right (2 ^ 32) pos
    omega
  · omega

/-- The integer times `2 ^ (32 * whole)` has, at index `source + whole`, the limb that it had at `source`. -/
theorem digit_shift_whole (n whole source : Nat) :
    digit (n * 2 ^ (32 * whole)) (source + whole) = digit n source := by
  unfold digit
  rw [show 32 * (source + whole) = 32 * whole + 32 * source by omega, Nat.pow_add, ← Nat.div_div_eq_div_mul,
    Nat.mul_div_cancel _ (Nat.two_pow_pos _)]

/-- The integer times `2 ^ (32 * whole)` has 0 in each limb below `whole`. -/
theorem digit_shift_low (n whole k : Nat) (h : k < whole) : digit (n * 2 ^ (32 * whole)) k = 0 := by
  apply Nat.eq_of_testBit_eq
  intro j
  rw [testBit_digit, Nat.testBit_mul_two_pow, Nat.zero_testBit]
  by_cases hj : j < 32
  · have : ¬ 32 * whole ≤ 32 * k + j := by omega
    simp [this]
  · simp [hj]

/-- An integer below `2 ^ (32 * used)` has 0 in each limb from `used` up. -/
theorem digit_high (n used k : Nat) (hn : n < 2 ^ (32 * used)) (hk : used ≤ k) : digit n k = 0 := by
  unfold digit
  rw [Nat.div_eq_of_lt (Nat.lt_of_lt_of_le hn (Nat.pow_le_pow_right (by decide) (by omega)))]

/-- The limb that the C reads at `source`: the limb of the magnitude below `used`, and 0 from `used` up. It is the limb
of the integer at `source`. -/
theorem source_limb (limbs : List (BitVec 32)) (used : Nat) (hn : value limbs < 2 ^ (32 * used)) (source : Nat) :
    (if source < used then limbs.getD source 0 else 0#32).toNat = digit (value limbs) source := by
  split
  · exact value_digit limbs source
  · rw [digit_high _ used source hn (by omega)]
    rfl

/-- The limb that the walk writes at index `source + whole`. `high` is the limb at `source`, and `low` is the top
`part` bits of the limb at `source - 1`. -/
def shiftValue (cur : List (BitVec 32)) (used part source : Nat) : BitVec 32 :=
  let high := if source < used then cur.getD source 0 else 0#32
  let low := if part ≠ 0 ∧ 0 < source ∧ source - 1 < used then cur.getD (source - 1) 0 >>> (32 - part) else 0#32
  if part ≠ 0 then high <<< part ||| low else high

/-- The walk writes at index `source + whole` the limb at `source` of the integer times `2 ^ part`. -/
theorem shiftValue_digit (limbs : List (BitVec 32)) (used part source : Nat) (hn : value limbs < 2 ^ (32 * used))
    (hp : part < 32) : (shiftValue limbs used part source).toNat = digit (value limbs * 2 ^ part) source := by
  have sl := source_limb limbs used hn
  have bit : ∀ k j, (if k < used then limbs.getD k 0 else 0#32).getLsbD j =
      (decide (j < 32) && (value limbs).testBit (32 * k + j)) := by
    intro k j
    rw [← BitVec.testBit_toNat, sl k, testBit_digit]
  have idx : ∀ a b, a = b → (value limbs).testBit a = (value limbs).testBit b := fun a b h => h ▸ rfl
  apply Nat.eq_of_testBit_eq
  intro j
  rw [BitVec.testBit_toNat, testBit_digit, Nat.testBit_mul_two_pow]
  unfold shiftValue
  by_cases p0 : part = 0
  · simp only [p0, ne_eq, not_true_eq_false, ↓reduceIte, bit, Nat.zero_le, decide_true,
      Bool.true_and, Nat.sub_zero]
  have pn : part ≠ 0 := p0
  simp only [pn, ne_eq, not_false_eq_true, true_and, ↓reduceIte]
  rw [BitVec.getLsbD_or, BitVec.getLsbD_shiftLeft, bit]
  by_cases s0 : source = 0
  · have lz : ¬ (0 < source ∧ source - 1 < used) := by omega
    simp only [lz, ↓reduceIte, BitVec.getLsbD_zero, Bool.or_false]
    subst s0
    by_cases jp : j < part
    · have : ¬ part ≤ 32 * 0 + j := by omega
      simp [jp]
      intro _ h
      omega
    · have : part ≤ 32 * 0 + j := by omega
      by_cases j32 : j < 32
      · simp only [j32, jp, this, decide_true, decide_false, Bool.not_false, Bool.true_and]
        have jl : j - part < 32 := by omega
        simp only [jl, decide_true, Bool.true_and]
        apply idx
        omega
      · simp [j32]
  · have low_eq : (if 0 < source ∧ source - 1 < used then limbs.getD (source - 1) 0 >>> (32 - part) else 0#32) =
        (if source - 1 < used then limbs.getD (source - 1) 0 else 0#32) >>> (32 - part) := by
      by_cases u : source - 1 < used
      · have : 0 < source ∧ source - 1 < used := ⟨by omega, u⟩
        simp only [this, and_self, ↓reduceIte]
      · have : ¬ (0 < source ∧ source - 1 < used) := fun h => u h.2
        simp [u]
    rw [low_eq, BitVec.getLsbD_ushiftRight, bit]
    have ps : part ≤ 32 * source + j := by omega
    by_cases jp : j < part
    · have j32 : j < 32 := by omega
      have r32 : 32 - part + j < 32 := by omega
      simp only [j32, jp, ps, r32, decide_true, Bool.not_true, Bool.false_and, Bool.and_false,
        Bool.false_or, Bool.true_and]
      apply idx
      omega
    · have r32 : ¬ 32 - part + j < 32 := by omega
      by_cases j32 : j < 32
      · simp only [j32, jp, ps, r32, decide_true, decide_false, Bool.not_false, Bool.true_and, Bool.false_and,
          Bool.or_false]
        have jl : j - part < 32 := by omega
        simp only [jl, decide_true, Bool.true_and]
        apply idx
        omega
      · simp [j32, r32]

/-- The walk of the C from the top limb down. Each step writes index `whole + n` from the limbs at `n` and `n - 1` of
the list as it stands. -/
def shiftWalk (used whole part : Nat) (cur : List (BitVec 32)) : Nat → List (BitVec 32)
  | 0 => cur
  | n + 1 => shiftWalk used whole part (cur.set (whole + n) (shiftValue cur used part n)) n

/-- The value of a step reads only the limbs at `source` and below. -/
theorem shiftValue_congr (cur orig : List (BitVec 32)) (used part source : Nat)
    (h : ∀ i, i ≤ source → cur.getD i 0 = orig.getD i 0) :
    shiftValue cur used part source = shiftValue orig used part source := by
  unfold shiftValue
  rw [h source (Nat.le_refl _), h (source - 1) (Nat.sub_le _ _)]

/-- A write at index `at` changes the limb at `at`, and no other. -/
theorem getD_set (cur : List (BitVec 32)) (index i : Nat) (v : BitVec 32) (h : index < cur.length) :
    (cur.set index v).getD i 0 = if i = index then v else cur.getD i 0 := by
  simp only [List.getD_eq_getElem?_getD, List.getElem?_set]
  by_cases e : index = i
  · subst e
    simp [h]
  · have : ¬ i = index := fun x => e x.symm
    simp [e, this]

/-- The walk reads each limb before it writes over it. Thus each limb that it writes is the step value on the limbs of
the start, and each other limb stays. -/
theorem shiftWalk_getD (used whole part : Nat) (orig : List (BitVec 32)) :
    ∀ (n : Nat) (cur : List (BitVec 32)), cur.length = orig.length → whole + n ≤ orig.length →
      (∀ i, i < whole + n → cur.getD i 0 = orig.getD i 0) →
      (shiftWalk used whole part cur n).length = orig.length ∧
        ∀ i, (shiftWalk used whole part cur n).getD i 0 =
          if whole ≤ i ∧ i < whole + n then shiftValue orig used part (i - whole) else cur.getD i 0 := by
  intro n
  induction n with
  | zero =>
    intro cur hl _ _
    refine ⟨hl, fun i => ?_⟩
    have : ¬ (whole ≤ i ∧ i < whole + 0) := by omega
    simp only [shiftWalk, this, ↓reduceIte]
  | succ k ih =>
    intro cur hl hw ha
    have step : shiftValue cur used part k = shiftValue orig used part k :=
      shiftValue_congr cur orig used part k (fun i hi => ha i (by omega))
    have inside : whole + k < cur.length := by omega
    obtain ⟨l1, l2⟩ := ih (cur.set (whole + k) (shiftValue cur used part k)) (by simp [hl]) (by omega)
      (fun i hi => by
        have ne : ¬ i = whole + k := by omega
        rw [getD_set _ _ _ _ inside]
        simp only [ne, ↓reduceIte]
        exact ha i (by omega))
    refine ⟨l1, fun i => ?_⟩
    simp only [shiftWalk]
    rw [l2 i, getD_set _ _ _ _ inside, step]
    by_cases a : whole ≤ i ∧ i < whole + k
    · have b : whole ≤ i ∧ i < whole + (k + 1) := ⟨a.1, by omega⟩
      simp only [a, b, and_self, ↓reduceIte]
    · by_cases e : i = whole + k
      · have b : whole ≤ i ∧ i < whole + (k + 1) := ⟨by omega, by omega⟩
        subst e
        simp
      · have b : ¬ (whole ≤ i ∧ i < whole + (k + 1)) := by omega
        simp only [a, b, e, ↓reduceIte]

/-- The loop of the C that writes 0 to each limb below `whole`. Each write is at its own index, and no write reads a
limb. Thus the order of the writes does not change the limbs. -/
def zeroBelow (cur : List (BitVec 32)) : Nat → List (BitVec 32)
  | 0 => cur
  | n + 1 => zeroBelow (cur.set n 0#32) n

/-- After the loop, each limb below `n` is 0 and each other limb stays. -/
theorem zeroBelow_getD : ∀ (n : Nat) (cur : List (BitVec 32)), n ≤ cur.length →
    (zeroBelow cur n).length = cur.length ∧
      ∀ i, (zeroBelow cur n).getD i 0 = if i < n then 0#32 else cur.getD i 0 := by
  intro n
  induction n with
  | zero => intro cur _; exact ⟨rfl, fun i => by simp [zeroBelow]⟩
  | succ k ih =>
    intro cur h
    obtain ⟨l1, l2⟩ := ih (cur.set k 0#32) (by simp; omega)
    refine ⟨by simp only [zeroBelow, l1, List.length_set], fun i => ?_⟩
    simp only [zeroBelow]
    rw [l2 i, getD_set _ _ _ _ (by omega)]
    by_cases a : i < k
    · have b : i < k + 1 := by omega
      simp [a, b]
    · by_cases e : i = k
      · simp [e]
      · have b : ¬ i < k + 1 := by omega
        simp [a, b, e]


/-- The bit length that the C finds: `used * 32` less `limb_leading_zeros` of the top used limb. The magnitude lies in
`[2 ^ (length - 1), 2 ^ length)`. -/
theorem bitLength_bounds (limbs : List (BitVec 32)) (width : Nat) (hl : limbs.length = width)
    (hu : 0 < usedAt limbs width) :
    leadingZeros (limbs.getD (usedAt limbs width - 1) 0) 32 ≤ 31 ∧
      2 ^ (usedAt limbs width * 32 - leadingZeros (limbs.getD (usedAt limbs width - 1) 0) 32 - 1) ≤ value limbs ∧
      value limbs < 2 ^ (usedAt limbs width * 32 - leadingZeros (limbs.getD (usedAt limbs width - 1) 0) 32) := by
  obtain ⟨u1, u2, u3⟩ := used_facts limbs width (by omega)
  rw [List.take_of_length_le (by omega)] at u2
  generalize usedAt limbs width = used at *
  have top := u3 hu
  generalize ht : limbs.getD (used - 1) 0 = t at *
  obtain ⟨z1, z2, z3⟩ := leadingZeros_bounds t top
  generalize leadingZeros t 32 = z at *
  obtain ⟨u, rfl⟩ : ∃ u, used = u + 1 := ⟨used - 1, by omega⟩
  rw [Nat.add_sub_cancel] at ht
  have split := value_take_succ limbs u (by omega)
  rw [ht] at split
  have below := value_take_lt limbs u (by omega)
  have zp := Nat.two_pow_pos z
  have tl : 2 ^ (31 - z) ≤ t.toNat := by
    apply Classical.byContradiction
    intro h
    have : (t.toNat + 1) * 2 ^ z ≤ 2 ^ (31 - z) * 2 ^ z := Nat.mul_le_mul_right _ (by omega)
    rw [← Nat.pow_add, show 31 - z + z = 31 by omega, Nat.add_mul, Nat.one_mul] at this
    omega
  have th : t.toNat < 2 ^ (32 - z) := by
    apply Classical.byContradiction
    intro h
    have : 2 ^ (32 - z) * 2 ^ z ≤ t.toNat * 2 ^ z := Nat.mul_le_mul_right _ (by omega)
    rw [← Nat.pow_add, show 32 - z + z = 32 by omega] at this
    omega
  rw [u2, split]
  refine ⟨z1, ?_, ?_⟩
  · rw [show (u + 1) * 32 - z - 1 = 32 * u + (31 - z) by omega, Nat.pow_add]
    exact Nat.le_trans (Nat.mul_le_mul_left _ tl) (Nat.le_add_left _ _)
  · rw [show (u + 1) * 32 - z = 32 * u + (32 - z) by omega, Nat.pow_add]
    have : 2 ^ (32 * u) * (t.toNat + 1) ≤ 2 ^ (32 * u) * 2 ^ (32 - z) := Nat.mul_le_mul_left _ th
    rw [Nat.mul_add, Nat.mul_one] at this
    omega

/-- An integer in `[2 ^ (length - 1), 2 ^ length)` times `2 ^ b` is below `2 ^ c` exactly where `length + b ≤ c`. -/
theorem fits_iff (n length b c : Nat) (hl : 1 ≤ length) (lo : 2 ^ (length - 1) ≤ n) (hi : n < 2 ^ length) :
    n * 2 ^ b < 2 ^ c ↔ length + b ≤ c := by
  constructor
  · intro h
    apply Classical.byContradiction
    intro hc
    have big : 2 ^ c ≤ n * 2 ^ b :=
      calc 2 ^ c ≤ 2 ^ (length - 1 + b) := Nat.pow_le_pow_right (by decide) (by omega)
        _ = 2 ^ (length - 1) * 2 ^ b := Nat.pow_add _ _ _
        _ ≤ n * 2 ^ b := Nat.mul_le_mul_right _ lo
    omega
  · intro h
    calc n * 2 ^ b < 2 ^ length * 2 ^ b := Nat.mul_lt_mul_of_pos_right hi (Nat.two_pow_pos b)
      _ = 2 ^ (length + b) := (Nat.pow_add _ _ _).symm
      _ ≤ 2 ^ c := Nat.pow_le_pow_right (by decide) h

/-- `orior_exact_shift_left`. The C returns at once on zero. It gives `ORIOR_EXACT_WILL_NOT_FIT` and leaves the
integer where the bit length and `bits` pass the width. Otherwise the walk writes limbs `whole` to `top`, and the loop
writes 0 below `whole`. The sign stays. -/
def shiftLeft (width : Nat) (x : Exact) (bits : Nat) : Status × Exact :=
  let used := usedAt x.limb width
  if used = 0 then (.ok, x)
  else
    let length := used * 32 - leadingZeros (x.limb.getD (used - 1) 0) 32
    if length + bits > 32 * width then (.willNotFit, x)
    else
      let whole := bits / 32
      let part := bits % 32
      let top := if used + whole < width then used + whole else width - 1
      (.ok, ⟨zeroBelow (shiftWalk used whole part x.limb (top + 1 - whole)) whole, x.sign⟩)

/-- `orior_exact_shift_left` meets the contract with the integer times `2 ^ bits`. Where the product fits the width,
the call gives `ORIOR_EXACT_OK` and a `valid` integer that denotes the product. Where it does not fit, the call gives
`ORIOR_EXACT_WILL_NOT_FIT` and leaves the integer as it was. -/
theorem shiftLeft_spec (width : Nat) (x : Exact) (bits : Nat) (hx : x.valid width) :
    Meets width (x.int * ((2 ^ bits : Nat) : Int)) x (shiftLeft width x bits) := by
  have pp := Nat.two_pow_pos (32 * width)
  obtain ⟨hlen, hsign, hzero⟩ := hx
  obtain ⟨u1, u2, u3⟩ := used_facts x.limb width (by omega)
  rw [List.take_of_length_le (by omega)] at u2
  have mul_cast : ∀ (s : Int) (a b : Nat), s * (a : Int) * (b : Int) = s * ((a * b : Nat) : Int) := by
    intro s a b
    rw [Int.mul_assoc, Int.natCast_mul]
  unfold shiftLeft
  by_cases u0 : usedAt x.limb width = 0
  · simp only [u0, ↓reduceIte]
    have n0 : value x.limb = 0 := by rw [u2, u0]; rfl
    apply meets_ok _ _ _ _ _ hlen hsign hzero
    · simp [Exact.int, n0]
    · simp only [Exact.int, n0]
      omega
    · simp only [Exact.int, n0]
      omega
  simp only [u0, ↓reduceIte]
  obtain ⟨z1, lo, hi⟩ := bitLength_bounds x.limb width hlen (by omega)
  have fit := fits_iff (value x.limb) _ bits (32 * width) (by omega) lo hi
  have pos : 0 < value x.limb := Nat.lt_of_lt_of_le (Nat.two_pow_pos _) lo
  have s1 : x.sign = -1 ∨ x.sign = 1 := by
    have : ¬ x.sign = 0 := fun e => by have := hzero.mp e; omega
    omega
  generalize usedAt x.limb width = used at *
  generalize leadingZeros (x.limb.getD (used - 1) 0) 32 = z at *
  by_cases big : used * 32 - z + bits > 32 * width
  · simp only [big, ↓reduceIte]
    apply meets_fail
    have over : ¬ value x.limb * 2 ^ bits < 2 ^ (32 * width) := fun h => by have := fit.mp h; omega
    simp only [Exact.int]
    rw [mul_cast]
    generalize value x.limb * 2 ^ bits = m at *
    rcases s1 with e | e <;> rw [e] <;> omega
  simp only [big, ↓reduceIte]
  have small : value x.limb * 2 ^ bits < 2 ^ (32 * width) := fit.mpr (by omega)
  have hn : value x.limb < 2 ^ (32 * used) := by
    rw [u2]
    exact value_take_lt x.limb used (by omega)
  have hp : bits % 32 < 32 := Nat.mod_lt _ (by decide)
  have split : value x.limb * 2 ^ bits = value x.limb * 2 ^ (bits % 32) * 2 ^ (32 * (bits / 32)) := by
    rw [Nat.mul_assoc, ← Nat.pow_add, Nat.add_comm, Nat.div_add_mod]
  have wb : 32 * (bits / 32) ≤ bits := Nat.mul_div_le bits 32
  generalize bits / 32 = whole at *
  generalize bits % 32 = part at *
  have wfit : whole < width := by
    have : 32 * whole ≤ bits := by omega
    omega
  generalize ht : (if used + whole < width then used + whole else width - 1) = top
  have top_lt : top < width := by rw [← ht]; split <;> omega
  have top_ge : whole ≤ top := by rw [← ht]; split <;> omega
  obtain ⟨w1, w2⟩ := shiftWalk_getD used whole part x.limb (top + 1 - whole) x.limb rfl (by omega)
    (fun _ _ => rfl)
  obtain ⟨z1', z2'⟩ := zeroBelow_getD whole (shiftWalk used whole part x.limb (top + 1 - whole)) (by omega)
  generalize zeroBelow (shiftWalk used whole part x.limb (top + 1 - whole)) whole = result at *
  have rlen : result.length = width := by omega
  have digits : ∀ k, k < result.length → (result.getD k 0).toNat = digit (value x.limb * 2 ^ bits) k := by
    intro k hk
    rw [split, z2' k, w2 k]
    by_cases kw : k < whole
    · simp only [kw, ↓reduceIte, digit_shift_low _ _ _ kw]
      rfl
    simp only [kw, ↓reduceIte]
    by_cases kt : whole ≤ k ∧ k < whole + (top + 1 - whole)
    · simp only [kt, and_self, ↓reduceIte]
      rw [shiftValue_digit x.limb used part (k - whole) hn hp]
      rw [show k = (k - whole) + whole by omega, digit_shift_whole]
      rw [show k - whole + whole - whole = k - whole by omega]
    · simp only [kt, ↓reduceIte]
      have kn : used + whole < k := by
        rw [← ht] at kt
        split at kt <;> omega
      rw [value_digit, digit_high _ used k hn (by omega)]
      rw [show k = (k - whole) + whole by omega, digit_shift_whole]
      have bound : value x.limb * 2 ^ part < 2 ^ (32 * (used + 1)) :=
        calc value x.limb * 2 ^ part < 2 ^ (32 * used) * 2 ^ part := Nat.mul_lt_mul_of_pos_right hn (Nat.two_pow_pos _)
          _ ≤ 2 ^ (32 * used) * 2 ^ 32 := Nat.mul_le_mul_left _ (Nat.pow_le_pow_right (by decide) (by omega))
          _ = 2 ^ (32 * (used + 1)) := by rw [← Nat.pow_add, show 32 * used + 32 = 32 * (used + 1) by omega]
      rw [digit_high _ (used + 1) _ bound (by omega)]
  have rv := value_of_digits result _ digits
  rw [rlen, Nat.mod_eq_of_lt small] at rv
  apply meets_ok _ _ _ _ _ rlen hsign
  · rw [rv]
    constructor
    · intro e
      rcases s1 with s | s <;> rw [s] at e <;> omega
    · intro e
      have := Nat.mul_le_mul_right (2 ^ bits) pos
      rw [Nat.one_mul] at this
      have := Nat.two_pow_pos bits
      omega
  · simp only [Exact.int]
    rw [mul_cast, rv]
  · simp only [Exact.int]
    rw [mul_cast]
    generalize value x.limb * 2 ^ bits = m at *
    rcases s1 with e | e <;> rw [e] <;> omega
  · simp only [Exact.int]
    rw [mul_cast]
    generalize value x.limb * 2 ^ bits = m at *
    rcases s1 with e | e <;> rw [e] <;> omega

end ExactTypes.Shift
