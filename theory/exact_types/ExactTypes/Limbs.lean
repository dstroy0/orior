import Std.Tactic.BVDecide

/-!
# exact_types, the carry chains over limbs

A magnitude is a `List (BitVec 32)` of 32-bit limbs, the least significant limb at index 0. The loops of
`integers/exact_integer_add.c` and `integers/exact_integer_limbs.c` keep a carry or a borrow in a 64-bit accumulator.
Here a limb is its 32 bits and the accumulator is its 64 bits. A list holds the limbs from index 0 up.

- `value`, `value_lt`. The integer that the limbs hold, below `2 ^ (32 * n)` for `n` limbs.
- `add_step`, `sub_step`. One step of each loop. The accumulator does not wrap, and it holds the sum or the
  difference of the step exactly.
- `addChain`, `addChain_value`. `limbs_add` and `magnitude_add`: the limbs of the sum and the carry out of the top.
- `subChain`, `subChain_value`. `limbs_subtract` and `magnitude_subtract`: the limbs of the difference and the
  borrow out of the top.
- `value_take_succ`, `value_take_lt`. The first `k` limbs, and the limb above them.
- `compareAt`, `compare_value`. `magnitude_compare` orders the two integers.
- `usedAt`, `used_facts`. `magnitude_used` keeps the integer, and the limb under the count is not zero.
- `isZero`, `isZero_value`. `magnitude_is_zero` finds the zero magnitude, and no other.
- `overflowsAt`, `overflows_value`. `magnitude_add_overflows` finds a sum that needs more limbs, and no other.
-/

namespace ExactTypes.Limbs

/-- `LIMB_MASK`: the bits below the limb boundary. -/
def mask : BitVec 64 := 0xFFFFFFFF#64

/-- `LIMB_BASE`: the base that a limb counts in. -/
def base : BitVec 64 := 0x100000000#64

/-- The integer that the limbs hold, the limb at index 0 the least significant. -/
def value : List (BitVec 32) → Nat
  | [] => 0
  | limb :: rest => limb.toNat + 2 ^ 32 * value rest

theorem two_32 : (2 : Nat) ^ 32 = 4294967296 := by decide

theorem two_64 : (2 : Nat) ^ 64 = 18446744073709551616 := by decide

/-- `n` limbs hold an integer below `2 ^ (32 * n)`. -/
theorem value_lt (limbs : List (BitVec 32)) : value limbs < 2 ^ (32 * limbs.length) := by
  induction limbs with
  | nil => simp [value]
  | cons limb rest ih =>
    simp only [value, List.length_cons]
    rw [show 32 * (rest.length + 1) = 32 + 32 * rest.length by omega, Nat.pow_add]
    have l := limb.isLt
    have m := Nat.mul_le_mul_left (2 ^ 32) (show value rest + 1 ≤ 2 ^ (32 * rest.length) from ih)
    rw [Nat.mul_add] at m
    omega

/-- A limb widened to the accumulator and masked back gives the low 32 bits of the accumulator. -/
theorem low_limb (total : BitVec 64) : ((total &&& mask).setWidth 32).toNat = total.toNat % 2 ^ 32 := by
  have e : (total &&& mask).setWidth 32 = total.setWidth 32 := by
    simp only [mask]
    bv_decide
  rw [e, BitVec.toNat_setWidth]

/-- One step of the add loop: `total = left + right + carry`. With a carry of 0 or 1 the total does not wrap. -/
theorem add_step (left right : BitVec 32) (carry : BitVec 64) (hc : carry.toNat ≤ 1) :
    ((left.setWidth 64 + right.setWidth 64 + carry &&& mask).setWidth 32).toNat =
        (left.toNat + right.toNat + carry.toNat) % 2 ^ 32 ∧
      ((left.setWidth 64 + right.setWidth 64 + carry) >>> 32).toNat =
        (left.toNat + right.toNat + carry.toNat) / 2 ^ 32 := by
  have hl := left.isLt
  have hr := right.isLt
  have ht : (left.setWidth 64 + right.setWidth 64 + carry).toNat = left.toNat + right.toNat + carry.toNat := by
    simp only [BitVec.toNat_add, BitVec.toNat_setWidth]
    rw [two_64] at *
    rw [two_32] at hl hr
    omega
  refine ⟨?_, ?_⟩
  · rw [low_limb, ht]
  · rw [BitVec.toNat_ushiftRight, Nat.shiftRight_eq_div_pow, ht]

/-- `limbs_add` and `magnitude_add`: the loop from index 0 up, with the carry in the accumulator. It gives the limbs
of the sum and the carry out of the top limb. -/
def addChain : List (BitVec 32) → List (BitVec 32) → BitVec 64 → List (BitVec 32) × BitVec 64
  | left :: lefts, right :: rights, carry =>
    let total := left.setWidth 64 + right.setWidth 64 + carry
    let rest := addChain lefts rights (total >>> 32)
    ((total &&& mask).setWidth 32 :: rest.1, rest.2)
  | _, _, carry => ([], carry)

/-- The add loop over `n` limbs each side, with a carry in of 0 or 1. Its carry out is 0 or 1, and it writes `n` limbs.
The limbs and the carry out times `2 ^ (32 * n)` are the sum of the two sides and the carry in. -/
theorem addChain_value (lefts : List (BitVec 32)) : ∀ (rights : List (BitVec 32)) (carry : BitVec 64),
    lefts.length = rights.length → carry.toNat ≤ 1 →
      (addChain lefts rights carry).2.toNat ≤ 1 ∧ (addChain lefts rights carry).1.length = lefts.length ∧
        value (addChain lefts rights carry).1 + 2 ^ (32 * lefts.length) * (addChain lefts rights carry).2.toNat =
          value lefts + value rights + carry.toNat := by
  induction lefts with
  | nil =>
    intro rights carry hl hc
    cases rights with
    | nil =>
      simp [addChain, value] <;> omega
    | cons right rights => simp at hl
  | cons left lefts ih =>
    intro rights carry hl hc
    cases rights with
    | nil => simp at hl
    | cons right rights =>
      simp only [List.length_cons, Nat.add_right_cancel_iff] at hl
      obtain ⟨s1, s2⟩ := add_step left right carry hc
      generalize ht : left.setWidth 64 + right.setWidth 64 + carry = total at s1 s2
      have hl' := left.isLt
      have hr' := right.isLt
      rw [two_32] at s1 s2 hl' hr'
      have c1 : (total >>> 32).toNat ≤ 1 := by omega
      obtain ⟨i1, i2, i3⟩ := ih rights (total >>> 32) hl c1
      simp only [addChain, ht]
      generalize addChain lefts rights (total >>> 32) = rest at i1 i2 i3
      simp only [value, List.length_cons]
      rw [show 32 * (lefts.length + 1) = 32 + 32 * lefts.length by omega, Nat.pow_add, Nat.mul_assoc]
      generalize 2 ^ (32 * lefts.length) * rest.2.toNat = q at i3 ⊢
      rw [two_32]
      refine ⟨i1, by omega, ?_⟩
      omega

/-- One step of the subtract loop: `total = LIMB_BASE + left - right - borrow`. With a borrow of 0 or 1 the total
does not wrap. -/
theorem sub_step (left right : BitVec 32) (borrow : BitVec 64) (hb : borrow.toNat ≤ 1) :
    (base + left.setWidth 64 - right.setWidth 64 - borrow).toNat =
      2 ^ 32 + left.toNat - right.toNat - borrow.toNat ∧ right.toNat + borrow.toNat ≤ 2 ^ 32 + left.toNat := by
  have hl := left.isLt
  have hr := right.isLt
  have bv : base.toNat = 2 ^ 32 := rfl
  simp only [BitVec.toNat_sub, BitVec.toNat_add, BitVec.toNat_setWidth, bv]
  rw [two_64]
  rw [two_32] at *
  omega

/-- `limbs_subtract` and `magnitude_subtract`: the loop from index 0 up, with the borrow in the accumulator. It gives
the limbs of the difference and the borrow out of the top limb. -/
def subChain : List (BitVec 32) → List (BitVec 32) → BitVec 64 → List (BitVec 32) × BitVec 64
  | left :: lefts, right :: rights, borrow =>
    let total := base + left.setWidth 64 - right.setWidth 64 - borrow
    let rest := subChain lefts rights (if total < base then 1#64 else 0#64)
    ((total &&& mask).setWidth 32 :: rest.1, rest.2)
  | _, _, borrow => ([], borrow)

/-- The subtract loop over `n` limbs each side, with a borrow in of 0 or 1. Its borrow out is 0 or 1, and it writes
`n` limbs. The limbs, the right side and the borrow in are the left side and the borrow out times `2 ^ (32 * n)`. -/
theorem subChain_value (lefts : List (BitVec 32)) : ∀ (rights : List (BitVec 32)) (borrow : BitVec 64),
    lefts.length = rights.length → borrow.toNat ≤ 1 →
      (subChain lefts rights borrow).2.toNat ≤ 1 ∧ (subChain lefts rights borrow).1.length = lefts.length ∧
        value (subChain lefts rights borrow).1 + value rights + borrow.toNat =
          value lefts + 2 ^ (32 * lefts.length) * (subChain lefts rights borrow).2.toNat := by
  induction lefts with
  | nil =>
    intro rights borrow hl hb
    cases rights with
    | nil =>
      simp [subChain, value] <;> omega
    | cons right rights => simp at hl
  | cons left lefts ih =>
    intro rights borrow hl hb
    cases rights with
    | nil => simp at hl
    | cons right rights =>
      simp only [List.length_cons, Nat.add_right_cancel_iff] at hl
      obtain ⟨s1, s2⟩ := sub_step left right borrow hb
      have s3 := low_limb (base + left.setWidth 64 - right.setWidth 64 - borrow)
      generalize ht : base + left.setWidth 64 - right.setWidth 64 - borrow = total at s1 s3
      have hl' := left.isLt
      have hr' := right.isLt
      have bv : base.toNat = 2 ^ 32 := rfl
      have next : (if total < base then 1#64 else 0#64).toNat =
          if total.toNat < 2 ^ 32 then 1 else 0 := by
        rw [← bv]
        by_cases h : total < base
        · have h' : total.toNat < base.toNat := BitVec.lt_def.mp h
          simp only [h, h', ↓reduceIte]
          all_goals rfl
        · have h' : ¬ total.toNat < base.toNat := fun e => h (BitVec.lt_def.mpr e)
          simp only [h, h', ↓reduceIte]
          all_goals rfl
      have c1 : (if total < base then 1#64 else 0#64).toNat ≤ 1 := by
        rw [next]
        split <;> omega
      obtain ⟨i1, i2, i3⟩ := ih rights (if total < base then 1#64 else 0#64) hl c1
      simp only [subChain, ht]
      generalize subChain lefts rights (if total < base then 1#64 else 0#64) = rest at i1 i2 i3
      rw [next] at i3
      simp only [value, List.length_cons]
      rw [show 32 * (lefts.length + 1) = 32 + 32 * lefts.length by omega, Nat.pow_add, Nat.mul_assoc]
      generalize 2 ^ (32 * lefts.length) * rest.2.toNat = q at i3 ⊢
      rw [s3]
      rw [two_32] at *
      refine ⟨i1, by omega, ?_⟩
      split at i3 <;> omega

/-- The first `k + 1` limbs hold the first `k` limbs and limb `k` times `2 ^ (32 * k)`. -/
theorem value_take_succ : ∀ (limbs : List (BitVec 32)) (k : Nat), k < limbs.length →
    value (limbs.take (k + 1)) = value (limbs.take k) + 2 ^ (32 * k) * (limbs.getD k 0).toNat
  | [], _, h => absurd h (Nat.not_lt_zero _)
  | limb :: rest, 0, _ => by simp [value]
  | limb :: rest, k + 1, h => by
    have h' : k < rest.length := by simp at h; omega
    rw [List.take_succ_cons, List.take_succ_cons, List.getD_cons_succ]
    simp only [value]
    rw [value_take_succ rest k h', show 32 * (k + 1) = 32 + 32 * k by omega, Nat.pow_add, Nat.mul_add, Nat.mul_assoc]
    omega

/-- The first `k` limbs hold an integer below `2 ^ (32 * k)`. -/
theorem value_take_lt (limbs : List (BitVec 32)) (k : Nat) (hk : k ≤ limbs.length) :
    value (limbs.take k) < 2 ^ (32 * k) := by
  have := value_lt (limbs.take k)
  rwa [List.length_take, Nat.min_eq_left hk] at this

/-- -1, 0 or 1 as `a` is below, at or above `b`. -/
def order (a b : Nat) : Int := if a < b then -1 else if a = b then 0 else 1

/-- `magnitude_compare`: the loop from limb `k - 1` down, which stops at the first limb that differs. -/
def compareAt (lefts rights : List (BitVec 32)) : Nat → Int
  | 0 => 0
  | index + 1 =>
    if lefts.getD index 0 ≠ rights.getD index 0 then (if lefts.getD index 0 < rights.getD index 0 then -1 else 1)
    else compareAt lefts rights index

/-- The loop over the first `k` limbs of two magnitudes orders the integers that those limbs hold. -/
theorem compareAt_value (lefts rights : List (BitVec 32)) (n : Nat) (hl : lefts.length = n)
    (hr : rights.length = n) :
    ∀ k, k ≤ n → compareAt lefts rights k = order (value (lefts.take k)) (value (rights.take k)) := by
  intro k
  induction k with
  | zero => intro _; simp [compareAt, order, value]
  | succ k ih =>
    intro hk
    have ih' := ih (by omega)
    have tl := value_take_succ lefts k (by omega)
    have tr := value_take_succ rights k (by omega)
    have al := value_take_lt lefts k (by omega)
    have ar := value_take_lt rights k (by omega)
    rw [tl, tr]
    simp only [compareAt]
    generalize lefts.getD k 0 = x at *
    generalize rights.getD k 0 = y at *
    generalize value (lefts.take k) = A at *
    generalize value (rights.take k) = B at *
    generalize 2 ^ (32 * k) = P at *
    unfold order at ih' ⊢
    by_cases hxy : x = y
    · subst hxy
      simp only [ne_eq, not_true_eq_false, ↓reduceIte]
      rw [ih']
      repeat' split
      all_goals omega
    · have hn : x.toNat ≠ y.toNat := fun e => hxy (BitVec.eq_of_toNat_eq e)
      simp only [ne_eq, hxy, not_false_eq_true, ↓reduceIte, BitVec.lt_def]
      rcases Nat.lt_or_gt_of_ne hn with h | h
      · have m := Nat.mul_le_mul_left P h
        rw [Nat.mul_succ] at m
        repeat' split
        all_goals omega
      · have m := Nat.mul_le_mul_left P h
        rw [Nat.mul_succ] at m
        repeat' split
        all_goals omega

/-- `magnitude_compare` over `n` limbs each side orders the two magnitudes. -/
theorem compare_value (lefts rights : List (BitVec 32)) (n : Nat) (hl : lefts.length = n) (hr : rights.length = n) :
    compareAt lefts rights n = order (value lefts) (value rights) := by
  have := compareAt_value lefts rights n hl hr n (Nat.le_refl n)
  rwa [List.take_of_length_le (by omega), List.take_of_length_le (by omega)] at this

/-- `magnitude_used`: the loop from the top down, which stops below the first limb that is not zero. -/
def usedAt (limbs : List (BitVec 32)) : Nat → Nat
  | 0 => 0
  | n + 1 => if limbs.getD n 0 = 0 then usedAt limbs n else n + 1

/-- Over the first `n` limbs the used count is at most `n`. The limbs below it hold the same integer, and the limb
under it is not zero. -/
theorem used_facts (limbs : List (BitVec 32)) (n : Nat) (hn : n ≤ limbs.length) :
    usedAt limbs n ≤ n ∧ value (limbs.take n) = value (limbs.take (usedAt limbs n)) ∧
      (0 < usedAt limbs n → limbs.getD (usedAt limbs n - 1) 0 ≠ 0) := by
  induction n with
  | zero => simp [usedAt]
  | succ k ih =>
    obtain ⟨i1, i2, i3⟩ := ih (by omega)
    simp only [usedAt]
    by_cases h : limbs.getD k 0 = 0
    · simp only [h, ↓reduceIte]
      refine ⟨by omega, ?_, i3⟩
      rw [value_take_succ limbs k (by omega), h, i2]
      simp
    · simp only [h, ↓reduceIte]
      exact ⟨by simp, by simp, fun _ => by simpa using h⟩

/-- `magnitude_is_zero`: the loop from index 0 up, which stops at the first limb that is not zero. -/
def isZero : List (BitVec 32) → Bool
  | [] => true
  | limb :: rest => if limb ≠ 0 then false else isZero rest

/-- The loop finds no limb that is not zero exactly where the magnitude is zero. -/
theorem isZero_value (limbs : List (BitVec 32)) : isZero limbs = true ↔ value limbs = 0 := by
  induction limbs with
  | nil => simp [isZero, value]
  | cons limb rest ih =>
    simp only [isZero, value]
    by_cases h : limb = 0
    · have z : (0 : BitVec 32).toNat = 0 := rfl
      simp only [h, ne_eq, not_true_eq_false, ↓reduceIte, ih, z]
      constructor <;> intro e <;> omega
    · have hn : limb.toNat ≠ 0 := fun e => h (BitVec.eq_of_toNat_eq (by simpa using e))
      simp only [ne_eq, h, not_false_eq_true, ↓reduceIte, Bool.false_eq_true, false_iff]
      omega

/-- `magnitude_add_overflows`: the loop from limb `k - 1` down. Each limb of the left side meets the headroom that
the right side leaves, `~right`, and the first that differs decides. -/
def overflowsAt (lefts rights : List (BitVec 32)) : Nat → Bool
  | 0 => false
  | index + 1 =>
    let headroom := ~~~(rights.getD index 0)
    if lefts.getD index 0 ≠ headroom then decide (lefts.getD index 0 > headroom) else overflowsAt lefts rights index

/-- Over the first `k` limbs, the loop finds an overflow exactly where the two sides add to `2 ^ (32 * k)` or more. -/
theorem overflowsAt_value (lefts rights : List (BitVec 32)) (n : Nat) (hl : lefts.length = n)
    (hr : rights.length = n) :
    ∀ k, k ≤ n → (overflowsAt lefts rights k = true ↔ 2 ^ (32 * k) ≤ value (lefts.take k) + value (rights.take k)) := by
  intro k
  induction k with
  | zero => intro _; simp [overflowsAt, value]
  | succ k ih =>
    intro hk
    have ih' := ih (by omega)
    have tl := value_take_succ lefts k (by omega)
    have tr := value_take_succ rights k (by omega)
    have al := value_take_lt lefts k (by omega)
    have ar := value_take_lt rights k (by omega)
    rw [tl, tr, show 32 * (k + 1) = 32 * k + 32 by omega, Nat.pow_add]
    simp only [overflowsAt]
    have nt := BitVec.toNat_not (x := rights.getD k 0)
    generalize lefts.getD k 0 = x at *
    generalize rights.getD k 0 = y at *
    generalize value (lefts.take k) = A at *
    generalize value (rights.take k) = B at *
    generalize 2 ^ (32 * k) = P at *
    have hx := x.isLt
    have hy := y.isLt
    rw [two_32] at hx hy nt ⊢
    by_cases hxy : x = ~~~y
    · have e : x.toNat + y.toNat = 4294967295 := by rw [hxy, nt]; omega
      have same : ¬ (x ≠ ~~~y) := fun h => h hxy
      simp only [same, ↓reduceIte]
      rw [ih']
      have m : P * (x.toNat + y.toNat) = P * 4294967295 := by rw [e]
      rw [Nat.mul_add] at m
      omega
    · have hn : x.toNat ≠ (~~~y).toNat := fun e => hxy (BitVec.eq_of_toNat_eq e)
      rw [nt] at hn
      simp only [ne_eq, hxy, not_false_eq_true, ↓reduceIte, decide_eq_true_eq, gt_iff_lt, BitVec.lt_def, nt]
      rcases Nat.lt_or_gt_of_ne hn with h | h
      · have m := Nat.mul_le_mul_left P (show x.toNat + y.toNat ≤ 4294967294 by omega)
        rw [Nat.mul_add] at m
        constructor
        · intro c; omega
        · intro c; omega
      · have m := Nat.mul_le_mul_left P (show 4294967296 ≤ x.toNat + y.toNat by omega)
        rw [Nat.mul_add] at m
        constructor
        · intro _; omega
        · intro _; omega

/-- `magnitude_add_overflows` over `n` limbs each side finds an overflow exactly where the sum needs more limbs. -/
theorem overflows_value (lefts rights : List (BitVec 32)) (n : Nat) (hl : lefts.length = n)
    (hr : rights.length = n) :
    overflowsAt lefts rights n = true ↔ 2 ^ (32 * n) ≤ value lefts + value rights := by
  have := overflowsAt_value lefts rights n hl hr n (Nat.le_refl n)
  rwa [List.take_of_length_le (by omega), List.take_of_length_le (by omega)] at this

end ExactTypes.Limbs
