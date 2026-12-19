import ExactTypes.Transform

/-!
# exact_types, the division

`orior_exact_divide` and `orior_exact_divide_newton` divide two integers of the width. The quotient and the
remainder round toward 0. Long division and the division by a Newton reciprocal give the quotient of the magnitudes.

- `join_value`, `mask_value`, `narrow_value`, `widen_value`, `div_mod_of`, `getD_map_range`, `value_map_range`.
  The words of the 64-bit arithmetic, and the quotient and the remainder from their sum.
- `compareUsed`, `compareAt_take`, `value_top`, `compareUsed_spec`. `limbs_compare` orders two magnitudes by their
  used limbs.
- `shortDivide`, `shortDivide_value`. The division by one limb.
- `mulSubChain`, `mulSub_step`, `mulSub_value`. The multiply and subtract of one place.
- `dec_value`, `add_value`, `mul_value`, `refine`, `refine_spec`. The test of the estimate stops at the digit or
  1 above it, below `2 ^ 32`. No product passes 64 bits.
- `value_top_two`, `place_over`, `place_under`, `place_start`, `place_head`, `knuthEstimate`, `Place`,
  `knuthEstimate_spec`, `knuthBack`, `knuthStep`, `place_pos`, `back_borrow`, `back_clear`, `knuthStep_spec`.
  One place gives its digit of the quotient and the remainder of its window.
- `knuthLoop`, `loop_eq`, `knuthLoop_spec`. The places from the top down give the quotient of the shifted top.
- `shiftUp`, `shiftUp_value`, `shiftDown`, `shiftDown_digit`, `shiftOut`, `shiftOut_value`. The shifts of the
  normalization, up and back down.
- `topZeros`, `knuthPlaces`, `knuth`, `shifted_div`, `knuth_spec`. `limbs_divide` gives the quotient and the
  remainder.
- `trim`, `Trimmed`, `trim_facts`, `compare_trimmed`, `trimmed_lt`, `deduct_exact`, `accumulate_exact`,
  `basePower`, `basePower_facts`, `Exactly`. The used limbs, the exact subtract and add, `2 ^ (32 * t)` in limbs,
  and a product that gives each product.
- `downLoop`, `downLoop_spec`, `upLoop`, `upLoop_spec`, `exactDown`, `exactError`, `exactPass`,
  `exactError_value`, `trimmed_bounds`, `power_quotient`, `exactPass_spec`. The exact pass gives `2 ^ (32 * t)` over
  the divisor from each guess.
- `newtonError`, `newtonCorrection`, `newtonApply`, `newtonStep`, `newtonCorrection_length`, `newtonApply_length`,
  `newtonStep_length`. The Newton step keeps the limbs of the guess.
- `usedAt_trimmed`, `trimmed_drop`, `reciprocal`, `reciprocal_spec`. `limbs_reciprocal` gives `2 ^ (32 * t)` over
  the divisor wherever the pool meets its takes.
- `value_drop`, `estimate_le`, `quotient_lt`, `newtonEstimate`, `newtonBack`, `newtonSettle`, `newtonDivide`,
  `newtonEstimate_facts`, `newtonBack_facts`, `newtonSettle_spec`, `newtonDivide_spec`. The estimate from the
  reciprocal is at most the quotient, and the remainder settles it. `limbs_divide_newton` gives the quotient and the
  remainder wherever it gives limbs.
- `ladderProduct`, `ladderProduct_exactly`. `limbs_ladder_product` gives each product.
- `longDivide`, `magnitudeDivide`, `divisor_facts`, `longDivide_spec`, `magnitudeDivide_spec`, `ladderDivide`,
  `ladderDivide_spec`, `ladderDivide_some`. `magnitude_divide_by` and `limbs_ladder_divide` give the quotient and the
  remainder on each path.
- `Divides`, `divideBy`, `tdiv_signs`, `Quotient`, `divideBy_spec`, `Answers`, `divide_spec`. A divisor of 0 gives
  `ORIOR_EXACT_BY_ZERO`. Otherwise `orior_exact_divide` and `orior_exact_divide_newton` give the quotient and the
  remainder, or `ORIOR_EXACT_WILL_NOT_FIT` where the pool cannot meet the scratch.
-/

namespace ExactTypes.Divide

open ExactTypes.Limbs ExactTypes.Integer ExactTypes.Shift ExactTypes.Product ExactTypes.Karatsuba
  ExactTypes.Multiply ExactTypes.Transform

/-! ## Words -/

/-- A word below `2 ^ 32` over a word below `2 ^ 32`: `(high << 32) | low` is `high * 2 ^ 32 + low`. -/
theorem join_value (high low : BitVec 64) (hh : high.toNat < 2 ^ 32) (hl : low.toNat < 2 ^ 32) :
    (high <<< 32 ||| low).toNat = high.toNat * 2 ^ 32 + low.toNat := by
  rw [BitVec.toNat_or, BitVec.toNat_shiftLeft, Nat.shiftLeft_eq]
  have b : high.toNat * 2 ^ 32 < 2 ^ 64 := by
    have := hh
    rw [two_32] at this
    rw [two_32, two_64]
    omega
  rw [Nat.mod_eq_of_lt b, Nat.mul_comm high.toNat, ← Nat.two_pow_add_eq_or_of_lt hl, Nat.mul_comm]

/-- `x & LIMB_MASK` keeps the low 32 bits of `x`. -/
theorem mask_value (x : BitVec 64) : (x &&& mask).toNat = x.toNat % 2 ^ 32 := by
  have m : mask.toNat = 2 ^ 32 - 1 := rfl
  rw [BitVec.toNat_and, m, Nat.and_two_pow_sub_one_eq_mod]

/-- A word below `2 ^ 32` keeps its value as a limb. -/
theorem narrow_value (x : BitVec 64) (h : x.toNat < 2 ^ 32) : (x.setWidth 32).toNat = x.toNat := by
  rw [BitVec.toNat_setWidth, Nat.mod_eq_of_lt h]

/-- A limb keeps its value as a word. -/
theorem widen_value (x : BitVec 32) : (x.setWidth 64).toNat = x.toNat := by
  rw [BitVec.toNat_setWidth]
  exact Nat.mod_eq_of_lt (Nat.lt_of_lt_of_le x.isLt (by decide))

/-- A quotient and a remainder below the divisor are the quotient and the remainder of the division. -/
theorem div_mod_of (total divisor q r : Nat) (hd : 0 < divisor) (hr : r < divisor) (h : q * divisor + r = total) :
    total / divisor = q ∧ total % divisor = r := by
  subst h
  constructor
  · rw [Nat.add_comm, Nat.add_mul_div_right _ _ hd, Nat.div_eq_of_lt hr, Nat.zero_add]
  · rw [Nat.add_comm, Nat.add_mul_mod_self_right, Nat.mod_eq_of_lt hr]

/-- The limb at `k` of a list of `n` limbs, each from `f`, is `f k`. -/
theorem getD_map_range (f : Nat → BitVec 32) (n k : Nat) (h : k < n) :
    ((List.range n).map f).getD k 0 = f k := by
  simp [List.getD_eq_getElem?_getD, h]

/-- Limbs, each the limb of an integer at its index, hold the integer below the top of their count. -/
theorem value_map_range (f : Nat → BitVec 32) (n x : Nat) (h : ∀ k, k < n → (f k).toNat = digit x k) :
    value ((List.range n).map f) = x % 2 ^ (32 * n) := by
  have e := value_of_digits ((List.range n).map f) x (by
    intro k hk
    simp only [List.length_map, List.length_range] at hk
    rw [getD_map_range f n k hk]
    exact h k hk)
  simpa using e

/-! ## The order of two magnitudes -/

/-- `limbs_compare`: the longer magnitude is the larger. Two of one length are in the order of the first limb from
the top that differs. -/
def compareUsed (left : List (BitVec 32)) (leftUsed : Nat) (right : List (BitVec 32)) (rightUsed : Nat) : Int :=
  if leftUsed ≠ rightUsed then (if leftUsed < rightUsed then -1 else 1) else compareAt left right leftUsed

/-- The loop of `magnitude_compare` reads only the limbs below `k`. -/
theorem compareAt_take (left right : List (BitVec 32)) (n : Nat) :
    ∀ k, k ≤ n → compareAt left right k = compareAt (left.take n) (right.take n) k := by
  intro k
  induction k with
  | zero => intro _; rfl
  | succ k ih =>
    intro hk
    have gl : (left.take n).getD k 0 = left.getD k 0 := by
      simp [List.getD_eq_getElem?_getD, show k < n by omega]
    have gr : (right.take n).getD k 0 = right.getD k 0 := by
      simp [List.getD_eq_getElem?_getD, show k < n by omega]
    simp only [compareAt, gl, gr, ih (by omega)]

/-- Limbs with a top limb that is not zero hold at least `2 ^ (32 * (used - 1))`. -/
theorem value_top (limbs : List (BitVec 32)) (used : Nat) (hu : 0 < used) (hl : used ≤ limbs.length)
    (ht : limbs.getD (used - 1) 0 ≠ 0) : 2 ^ (32 * (used - 1)) ≤ value (limbs.take used) := by
  have ts := value_take_succ limbs (used - 1) (by omega)
  rw [show used - 1 + 1 = used by omega] at ts
  have tn : 1 ≤ (limbs.getD (used - 1) 0).toNat := by
    rcases Nat.eq_zero_or_pos (limbs.getD (used - 1) 0).toNat with h | h
    · exact absurd (BitVec.eq_of_toNat_eq (by rw [h]; rfl)) ht
    · exact h
  have m := Nat.mul_le_mul_left (2 ^ (32 * (used - 1))) tn
  rw [Nat.mul_one] at m
  omega

/-- With their top limbs not zero, `limbs_compare` orders the two magnitudes. -/
theorem compareUsed_spec (left right : List (BitVec 32)) (leftUsed rightUsed : Nat) (hl : leftUsed ≤ left.length)
    (hr : rightUsed ≤ right.length) (tl : 0 < leftUsed → left.getD (leftUsed - 1) 0 ≠ 0)
    (tr : 0 < rightUsed → right.getD (rightUsed - 1) 0 ≠ 0) :
    compareUsed left leftUsed right rightUsed = order (value (left.take leftUsed)) (value (right.take rightUsed)) := by
  unfold compareUsed
  by_cases e : leftUsed = rightUsed
  · subst e
    simp only [ne_eq, not_true_eq_false, ↓reduceIte]
    rw [compareAt_take left right leftUsed leftUsed (Nat.le_refl _)]
    exact compare_value _ _ leftUsed (by simp [List.length_take]; omega) (by simp [List.length_take]; omega)
  · simp only [ne_eq, e, not_false_eq_true, ↓reduceIte]
    have vl := value_lt (left.take leftUsed)
    have vr := value_lt (right.take rightUsed)
    rw [List.length_take, Nat.min_eq_left hl] at vl
    rw [List.length_take, Nat.min_eq_left hr] at vr
    by_cases lt : leftUsed < rightUsed
    · have b := value_top right rightUsed (by omega) hr (tr (by omega))
      have p : 2 ^ (32 * leftUsed) ≤ 2 ^ (32 * (rightUsed - 1)) := Nat.pow_le_pow_right (by decide) (by omega)
      have : value (left.take leftUsed) < value (right.take rightUsed) := by omega
      simp [lt, order, this]
    · have b := value_top left leftUsed (by omega) hl (tl (by omega))
      have p : 2 ^ (32 * rightUsed) ≤ 2 ^ (32 * (leftUsed - 1)) := Nat.pow_le_pow_right (by decide) (by omega)
      have h1 : ¬ value (left.take leftUsed) < value (right.take rightUsed) := by omega
      have h2 : ¬ value (left.take leftUsed) = value (right.take rightUsed) := by omega
      simp [lt, order, h1, h2]

/-! ## Division by one limb -/

/-- The loop of `limbs_divide` for a divisor of one limb, from the top limb down. Each step divides the carried
remainder over the next limb. -/
def shortDivide (divisor : BitVec 64) : List (BitVec 32) → BitVec 64 → List (BitVec 32) × BitVec 64
  | [], carried => ([], carried)
  | limb :: limbs, carried =>
    (((((shortDivide divisor limbs carried).2 <<< 32) ||| limb.setWidth 64) / divisor).setWidth 32 ::
        (shortDivide divisor limbs carried).1,
      (((shortDivide divisor limbs carried).2 <<< 32) ||| limb.setWidth 64) % divisor)

/-- With a carried remainder below the divisor, the loop gives a limb of quotient for each limb, and a remainder
below the divisor. The quotient times the divisor and the remainder are the limbs and the carried remainder. -/
theorem shortDivide_value (divisor : BitVec 64) (hd : 0 < divisor.toNat) (hd' : divisor.toNat < 2 ^ 32) :
    ∀ (limbs : List (BitVec 32)) (carried : BitVec 64), carried.toNat < divisor.toNat →
      (shortDivide divisor limbs carried).2.toNat < divisor.toNat ∧
      (shortDivide divisor limbs carried).1.length = limbs.length ∧
      value (shortDivide divisor limbs carried).1 * divisor.toNat + (shortDivide divisor limbs carried).2.toNat =
        value limbs + 2 ^ (32 * limbs.length) * carried.toNat := by
  intro limbs
  induction limbs with
  | nil => intro carried hc; simp [shortDivide, value]; exact hc
  | cons limb limbs ih =>
    intro carried hc
    obtain ⟨i1, i2, i3⟩ := ih carried hc
    simp only [shortDivide]
    generalize shortDivide divisor limbs carried = high at i1 i2 i3
    have hl := limb.isLt
    have cur := join_value high.2 (limb.setWidth 64) (by omega) (by rw [widen_value]; exact hl)
    rw [widen_value] at cur
    generalize high.2 <<< 32 ||| limb.setWidth 64 = current at cur
    have qd := Nat.div_add_mod current.toNat divisor.toNat
    have qb : current.toNat / divisor.toNat < 2 ^ 32 := by
      rw [Nat.div_lt_iff_lt_mul hd]
      have := Nat.mul_le_mul_right (2 ^ 32) (show high.2.toNat + 1 ≤ divisor.toNat by omega)
      rw [Nat.add_mul, Nat.one_mul] at this
      rw [Nat.mul_comm (2 ^ 32)]
      omega
    refine ⟨?_, ?_, ?_⟩
    · rw [BitVec.toNat_umod]
      exact Nat.mod_lt _ hd
    · simp [i2]
    · simp only [value, List.length_cons]
      rw [narrow_value _ (by rw [BitVec.toNat_udiv]; exact qb), BitVec.toNat_udiv, BitVec.toNat_umod]
      rw [show 32 * (limbs.length + 1) = 32 + 32 * limbs.length by omega, Nat.pow_add, Nat.mul_assoc, Nat.add_mul,
        Nat.mul_assoc, Nat.mul_comm (current.toNat / divisor.toNat)]
      generalize divisor.toNat * (current.toNat / divisor.toNat) = qd' at qd ⊢
      generalize value high.1 * divisor.toNat = vq at i3 ⊢
      generalize 2 ^ (32 * limbs.length) * carried.toNat = pc at i3 ⊢
      rw [two_32] at cur ⊢
      omega

/-! ## The multiply and subtract -/

/-- The multiply and subtract of `limbs_divide`: the window less the estimate times the divisor, limb by limb from
index 0 up. The carry of the product and the borrow of the difference go in two words. -/
def mulSubChain (estimate : BitVec 64) :
    List (BitVec 32) → List (BitVec 32) → BitVec 64 → BitVec 64 → List (BitVec 32) × BitVec 64 × BitVec 64
  | running :: runnings, limb :: limbs, carry, borrow =>
    let product := estimate * limb.setWidth 64 + carry
    let difference := running.setWidth 64 - (product &&& mask) - borrow
    let rest := mulSubChain estimate runnings limbs (product >>> 32) (difference >>> 63)
    ((difference &&& mask).setWidth 32 :: rest.1, rest.2)
  | _, _, carry, borrow => ([], carry, borrow)

/-- One step of the multiply and subtract. The product does not wrap, and a difference that wraps has its top bit
at 1. The limb, the product and the two carries in are the running limb and the two carries out times `2 ^ 32`. -/
theorem mulSub_step (estimate carry borrow : BitVec 64) (running limb : BitVec 32) (he : estimate.toNat < 2 ^ 32)
    (hc : carry.toNat < 2 ^ 32) (hb : borrow.toNat ≤ 1) :
    ((estimate * limb.setWidth 64 + carry) >>> 32).toNat < 2 ^ 32 ∧
    ((running.setWidth 64 - (estimate * limb.setWidth 64 + carry &&& mask) - borrow) >>> 63).toNat ≤ 1 ∧
    (((running.setWidth 64 - (estimate * limb.setWidth 64 + carry &&& mask) - borrow) &&& mask).setWidth 32).toNat +
        estimate.toNat * limb.toNat + carry.toNat + borrow.toNat =
      running.toNat + 2 ^ 32 * (((estimate * limb.setWidth 64 + carry) >>> 32).toNat +
        ((running.setWidth 64 - (estimate * limb.setWidth 64 + carry &&& mask) - borrow) >>> 63).toNat) := by
  have hr := running.isLt
  have hl := limb.isLt
  have pb : estimate.toNat * limb.toNat ≤ 18446744065119617025 :=
    Nat.le_trans (Nat.mul_le_mul (show estimate.toNat ≤ 4294967295 by rw [two_32] at he; omega)
      (show limb.toNat ≤ 4294967295 by rw [two_32] at hl; omega)) (by decide)
  have hp : (estimate * limb.setWidth 64 + carry).toNat = estimate.toNat * limb.toNat + carry.toNat := by
    rw [BitVec.toNat_add, BitVec.toNat_mul, widen_value, two_64]
    rw [two_32] at hc
    omega
  generalize estimate * limb.setWidth 64 + carry = product at hp ⊢
  have pm := mask_value product
  generalize hd : running.setWidth 64 - (product &&& mask) - borrow = difference
  have dv : difference.toNat =
      (2 ^ 64 - borrow.toNat + (2 ^ 64 - (product &&& mask).toNat + running.toNat) % 2 ^ 64) % 2 ^ 64 := by
    rw [← hd, BitVec.toNat_sub, BitVec.toNat_sub, widen_value]
  rw [low_limb, BitVec.toNat_ushiftRight, BitVec.toNat_ushiftRight, Nat.shiftRight_eq_div_pow,
    Nat.shiftRight_eq_div_pow, hp]
  rw [pm, hp] at dv
  generalize estimate.toNat * limb.toNat = P at *
  have p63 : (2 : Nat) ^ 63 = 9223372036854775808 := by decide
  rw [p63]
  rw [two_32, two_64] at *
  refine ⟨by omega, by omega, by omega⟩

/-- The multiply and subtract over `n` limbs each side, with an estimate below `2 ^ 32`. It writes `n` limbs, a carry
below `2 ^ 32` and a borrow of 0 or 1. The limbs, the estimate times the divisor and the two carries in are the
window and the two carries out times `2 ^ (32 * n)`. -/
theorem mulSub_value (estimate : BitVec 64) (he : estimate.toNat < 2 ^ 32) (runnings : List (BitVec 32)) :
    ∀ (limbs : List (BitVec 32)) (carry borrow : BitVec 64), runnings.length = limbs.length →
      carry.toNat < 2 ^ 32 → borrow.toNat ≤ 1 →
      (mulSubChain estimate runnings limbs carry borrow).2.1.toNat < 2 ^ 32 ∧
      (mulSubChain estimate runnings limbs carry borrow).2.2.toNat ≤ 1 ∧
      (mulSubChain estimate runnings limbs carry borrow).1.length = runnings.length ∧
      value (mulSubChain estimate runnings limbs carry borrow).1 + estimate.toNat * value limbs + carry.toNat +
          borrow.toNat =
        value runnings + 2 ^ (32 * runnings.length) *
          ((mulSubChain estimate runnings limbs carry borrow).2.1.toNat +
            (mulSubChain estimate runnings limbs carry borrow).2.2.toNat) := by
  induction runnings with
  | nil =>
    intro limbs carry borrow hl hc hb
    cases limbs with
    | nil => simp [mulSubChain, value]; omega
    | cons limb limbs => simp at hl
  | cons running runnings ih =>
    intro limbs carry borrow hl hc hb
    cases limbs with
    | nil => simp at hl
    | cons limb limbs =>
      simp only [List.length_cons, Nat.add_right_cancel_iff] at hl
      obtain ⟨s1, s2, s3⟩ := mulSub_step estimate carry borrow running limb he hc hb
      simp only [mulSubChain]
      generalize estimate * limb.setWidth 64 + carry = product at s1 s2 s3 ⊢
      generalize running.setWidth 64 - (product &&& mask) - borrow = difference at s2 s3 ⊢
      obtain ⟨i1, i2, i3, i4⟩ := ih limbs (product >>> 32) (difference >>> 63) hl s1 s2
      generalize mulSubChain estimate runnings limbs (product >>> 32) (difference >>> 63) = rest at i1 i2 i3 i4
      refine ⟨i1, i2, by simp [i3], ?_⟩
      simp only [value, List.length_cons]
      rw [show 32 * (runnings.length + 1) = 32 + 32 * runnings.length by omega, Nat.pow_add, Nat.mul_assoc,
        Nat.mul_add, Nat.mul_left_comm estimate.toNat]
      generalize estimate.toNat * value limbs = ev at i4 ⊢
      generalize estimate.toNat * limb.toNat = el at s3 ⊢
      generalize 2 ^ (32 * runnings.length) * (rest.2.1.toNat + rest.2.2.toNat) = top at i4 ⊢
      rw [two_32] at s3 ⊢
      omega

/-! ## The estimate -/

/-- A word above 0 less 1 does not wrap. -/
theorem dec_value (x : BitVec 64) (h : 0 < x.toNat) : (x - 1).toNat = x.toNat - 1 := by
  have o : (1 : BitVec 64).toNat = 1 := rfl
  have hx := x.isLt
  rw [BitVec.toNat_sub, o, two_64]
  rw [two_64] at hx
  omega

/-- A sum of two words below `2 ^ 64` does not wrap. -/
theorem add_value (x y : BitVec 64) (h : x.toNat + y.toNat < 2 ^ 64) : (x + y).toNat = x.toNat + y.toNat := by
  rw [BitVec.toNat_add, Nat.mod_eq_of_lt h]

/-- A product of two words below `2 ^ 32` does not wrap. -/
theorem mul_value (x y : BitVec 64) (hx : x.toNat < 2 ^ 32) (hy : y.toNat < 2 ^ 32) :
    (x * y).toNat = x.toNat * y.toNat := by
  rw [BitVec.toNat_mul]
  apply Nat.mod_eq_of_lt
  have := Nat.mul_lt_mul_of_lt_of_le hx (Nat.le_of_lt hy) (by omega)
  exact Nat.lt_of_lt_of_le this (by rw [two_32, two_64]; decide)

/-- The loop of `limbs_divide` that brings the estimate down. It steps down while the estimate is `2 ^ 32` or more,
or while the second limb of the divisor shows it high. It stops where the remainder of the top limbs reaches
`2 ^ 32`. -/
def refine (leading second below : BitVec 64) : Nat → BitVec 64 → BitVec 64 → BitVec 64
  | 0, estimate, _ => estimate
  | fuel + 1, estimate, leftOver =>
    if base ≤ estimate ∨ (leftOver <<< 32 ||| below) < estimate * second then
      if base ≤ leftOver + leading then estimate - 1
      else refine leading second below fuel (estimate - 1) (leftOver + leading)
    else estimate

/-- The loop keeps the estimate at or above the quotient `q`, and stops at `q` or `q + 1` below `2 ^ 32`. The two
tests on the estimate are what `over` and `under` state of `q`. `head` is the top two limbs of the window, and it is
the estimate times the leading limb with the left over. -/
theorem refine_spec (leading second below : BitVec 64) (q head : Nat) (hl : 0 < leading.toNat)
    (hl' : leading.toNat < 2 ^ 32) (hs : second.toNat < 2 ^ 32) (hb : below.toNat < 2 ^ 32) (hq : q < 2 ^ 32)
    (hh : head < (leading.toNat + 1) * 2 ^ 32)
    (over : ∀ e lo, e < 2 ^ 32 → e * leading.toNat + lo = head → lo * 2 ^ 32 + below.toNat < e * second.toNat →
      q < e)
    (under : ∀ e, e < 2 ^ 32 → e * (leading.toNat * 2 ^ 32 + second.toNat) ≤ head * 2 ^ 32 + below.toNat →
      e ≤ q + 1) :
    ∀ fuel (estimate leftOver : BitVec 64), estimate.toNat * leading.toNat + leftOver.toNat = head →
      leftOver.toNat < 2 ^ 32 → q ≤ estimate.toNat → estimate.toNat < fuel →
      q ≤ (refine leading second below fuel estimate leftOver).toNat ∧
      (refine leading second below fuel estimate leftOver).toNat ≤ q + 1 ∧
      (refine leading second below fuel estimate leftOver).toNat < 2 ^ 32 := by
  intro fuel
  induction fuel with
  | zero => intro _ _ _ _ _ h; omega
  | succ fuel ih =>
    intro estimate leftOver he hlo hqe hf
    have bv : base.toNat = 2 ^ 32 := rfl
    have jv := join_value leftOver below hlo hb
    have hs' := hs
    have hl2 := hl'
    rw [two_32] at hs' hl2
    simp only [refine]
    by_cases c : base ≤ estimate ∨ (leftOver <<< 32 ||| below) < estimate * second
    · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
      have hq' : q < estimate.toNat := by
        rcases c with c | c
        · have := BitVec.le_def.mp c
          rw [bv] at this
          omega
        · have c' := BitVec.lt_def.mp c
          by_cases big : 2 ^ 32 ≤ estimate.toNat
          · omega
          · rw [jv, mul_value estimate second (by omega) hs] at c'
            exact over _ _ (by omega) he c'
      have e1 := dec_value estimate (by omega)
      have l1 := add_value leftOver leading (by rw [two_64]; rw [two_32] at hlo; omega)
      obtain ⟨e', he'⟩ : ∃ e', estimate.toNat = e' + 1 := ⟨estimate.toNat - 1, by omega⟩
      rw [he'] at e1 he hf hq'
      rw [Nat.add_mul, Nat.one_mul] at he
      rw [Nat.add_sub_cancel] at e1
      by_cases s : base ≤ leftOver + leading
      · rw [ite_eq_left_of_eq_true _ _ (eq_true s)]
        have s' := BitVec.le_def.mp s
        rw [bv, l1] at s'
        rw [e1]
        have hh' := hh
        rw [Nat.add_mul, Nat.one_mul] at hh'
        rw [two_32] at s' hh' ⊢
        have small : e' < 4294967296 := by
          apply Nat.lt_of_not_le
          intro hc
          have := Nat.mul_le_mul_right leading.toNat hc
          omega
        refine ⟨by omega, ?_, small⟩
        apply under e' (by rw [two_32]; exact small)
        rw [Nat.mul_add, ← Nat.mul_assoc]
        have es : e' * second.toNat ≤ 18446744065119617025 :=
          Nat.le_trans (Nat.mul_le_mul (show e' ≤ 4294967295 by omega) (show second.toNat ≤ 4294967295 by omega))
            (by decide)
        generalize e' * second.toNat = B at es
        generalize e' * leading.toNat = A at he
        rw [two_32, ← he]
        omega
      · rw [ite_eq_right_of_eq_false _ _ (eq_false s)]
        have s' : ¬ 2 ^ 32 ≤ leftOver.toNat + leading.toNat := by
          intro h
          exact s (BitVec.le_def.mpr (by rw [bv, l1]; exact h))
        exact ih (estimate - 1) (leftOver + leading) (by rw [e1, l1]; omega) (by rw [l1]; omega) (by rw [e1]; omega)
          (by rw [e1]; omega)
    · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
      have nb : estimate.toNat < 2 ^ 32 := by
        apply Nat.lt_of_not_le
        intro h
        exact c (Or.inl (BitVec.le_def.mpr (by rw [bv]; exact h)))
      have nt : ¬ leftOver.toNat * 2 ^ 32 + below.toNat < estimate.toNat * second.toNat := by
        intro h
        exact c (Or.inr (BitVec.lt_def.mpr (by rw [jv, mul_value estimate second nb hs]; exact h)))
      refine ⟨hqe, under _ nb ?_, nb⟩
      rw [Nat.mul_add, ← Nat.mul_assoc]
      generalize estimate.toNat * second.toNat = B at nt
      generalize estimate.toNat * leading.toNat = A at he
      rw [← he, two_32]
      rw [two_32] at nt
      omega

/-! ## One place of the quotient -/

/-- The first `n` limbs hold the first `n - 2` limbs and the two limbs at `n - 2` and `n - 1`. -/
theorem value_top_two (limbs : List (BitVec 32)) (n : Nat) (hn : 2 ≤ n) (hl : n ≤ limbs.length) :
    value (limbs.take n) = value (limbs.take (n - 2)) +
      2 ^ (32 * (n - 2)) * ((limbs.getD (n - 2) 0).toNat + 2 ^ 32 * (limbs.getD (n - 1) 0).toNat) := by
  have a := value_take_succ limbs (n - 2) (by omega)
  have b := value_take_succ limbs (n - 1) (by omega)
  rw [show n - 2 + 1 = n - 1 by omega] at a
  rw [show n - 1 + 1 = n by omega, show 32 * (n - 1) = 32 * (n - 2) + 32 by omega, Nat.pow_add] at b
  rw [Nat.mul_add, ← Nat.mul_assoc]
  omega

/-- An estimate whose test shows it high is above the quotient. `K` is the weight of the limb at `n - 2`, and the
window is below its three top limbs plus 1 at that weight. -/
theorem place_over (K Tw u H L1 L2 V W e lo : Nat) (hV : K * (L2 + 2 ^ 32 * L1) ≤ V)
    (hW : W = Tw + K * (u + 2 ^ 32 * H)) (hTw : Tw < K) (hel : e * L1 + lo = H) (hlt : lo * 2 ^ 32 + u < e * L2) :
    W < e * V := by
  have m1 : u + 2 ^ 32 * H + 1 ≤ e * (L2 + 2 ^ 32 * L1) := by
    rw [Nat.mul_add, Nat.mul_left_comm, ← hel, Nat.mul_add]
    rw [two_32] at hlt ⊢
    omega
  have m2 := Nat.mul_le_mul_left K m1
  have m3 : K * (e * (L2 + 2 ^ 32 * L1)) ≤ e * V := by
    rw [Nat.mul_left_comm]
    exact Nat.mul_le_mul_left e hV
  rw [Nat.mul_add K _ 1, Nat.mul_one] at m2
  omega

/-- An estimate that passes the test is at most 1 above the quotient: the estimate less 1 times the divisor is at most
the window. -/
theorem place_under (K u H L1 L2 V W e : Nat) (hV : V < K * (L2 + 2 ^ 32 * L1 + 1))
    (hW : K * (u + 2 ^ 32 * H) ≤ W) (hL1 : 1 ≤ L1) (he : e < 2 ^ 32)
    (hle : e * (L1 * 2 ^ 32 + L2) ≤ H * 2 ^ 32 + u) : (e - 1) * V ≤ W := by
  cases e with
  | zero => simp
  | succ e =>
    rw [Nat.add_sub_cancel]
    have big := Nat.mul_le_mul_left (2 ^ 32) hL1
    rw [Nat.mul_one] at big
    have a : e * (L2 + 2 ^ 32 * L1) + (L2 + 2 ^ 32 * L1) ≤ u + 2 ^ 32 * H := by
      have h2 := hle
      rw [Nat.add_mul, Nat.one_mul, Nat.mul_comm L1, Nat.add_comm (2 ^ 32 * L1), Nat.mul_comm H] at h2
      omega
    have b : e * (L2 + 2 ^ 32 * L1 + 1) ≤ u + 2 ^ 32 * H := by
      rw [Nat.mul_succ]
      omega
    have c : e * V ≤ e * (K * (L2 + 2 ^ 32 * L1 + 1)) := Nat.mul_le_mul_left _ (Nat.le_of_lt hV)
    rw [Nat.mul_left_comm] at c
    have d := Nat.mul_le_mul_left K b
    omega

/-- The quotient times the leading limb is at most the top two limbs of the window. -/
theorem place_start (K H L1 V W q : Nat) (hV : K * 2 ^ 32 * L1 ≤ V) (hW : W < K * 2 ^ 32 * (H + 1))
    (hq : q * V ≤ W) : q * L1 ≤ H := by
  have a := Nat.mul_le_mul_left q hV
  rw [Nat.mul_left_comm] at a
  have b : K * 2 ^ 32 * (q * L1) < K * 2 ^ 32 * (H + 1) := by omega
  have := Nat.lt_of_mul_lt_mul_left b
  omega

/-- The top two limbs of a window below the divisor times `2 ^ 32` are below the leading limb plus 1 times
`2 ^ 32`. -/
theorem place_head (K H L1 V W : Nat) (hW : K * 2 ^ 32 * H ≤ W) (hlt : W < V * 2 ^ 32)
    (hV : V < K * 2 ^ 32 * (L1 + 1)) : H < (L1 + 1) * 2 ^ 32 := by
  have a := Nat.mul_lt_mul_of_pos_right hV (show 0 < 2 ^ 32 by decide)
  rw [Nat.mul_assoc] at a
  have b : K * 2 ^ 32 * H < K * 2 ^ 32 * ((L1 + 1) * 2 ^ 32) := by omega
  exact Nat.lt_of_mul_lt_mul_left b

/-- The estimate of `limbs_divide` at one place: the top two limbs of the window over the leading limb of the
divisor, brought down by `refine`. -/
def knuthEstimate (divisor window : List (BitVec 32)) : BitVec 64 :=
  refine ((divisor.getD (divisor.length - 1) 0).setWidth 64) ((divisor.getD (divisor.length - 2) 0).setWidth 64)
    ((window.getD (divisor.length - 2) 0).setWidth 64) (2 ^ 64)
    (((window.getD divisor.length 0).setWidth 64 <<< 32 ||| (window.getD (divisor.length - 1) 0).setWidth 64) /
      (divisor.getD (divisor.length - 1) 0).setWidth 64)
    (((window.getD divisor.length 0).setWidth 64 <<< 32 ||| (window.getD (divisor.length - 1) 0).setWidth 64) %
      (divisor.getD (divisor.length - 1) 0).setWidth 64)

/-- The facts of one place: the divisor of `n` limbs from 2 up with its top bit at 1, and a window of `n + 1` limbs
below the divisor times `2 ^ 32`. -/
structure Place (divisor window : List (BitVec 32)) : Prop where
  two : 2 ≤ divisor.length
  long : window.length = divisor.length + 1
  top : 2 ^ 31 ≤ (divisor.getD (divisor.length - 1) 0).toNat
  below : value window < value divisor * 2 ^ 32

/-- The estimate is the limb of quotient or 1 more, and it is below `2 ^ 32`. -/
theorem knuthEstimate_spec (divisor window : List (BitVec 32)) (h : Place divisor window) :
    value window / value divisor ≤ (knuthEstimate divisor window).toNat ∧
    (knuthEstimate divisor window).toNat ≤ value window / value divisor + 1 ∧
    (knuthEstimate divisor window).toNat < 2 ^ 32 := by
  obtain ⟨hn, hw, ht, hlt⟩ := h
  generalize hN : divisor.length = n at hn hw ht
  have dv := value_top_two divisor n hn (by omega)
  rw [List.take_of_length_le (by omega)] at dv
  have wv := value_top_two window n hn (by omega)
  have ws := value_take_succ window n (by omega)
  rw [List.take_of_length_le (show window.length ≤ n + 1 by omega),
    show 32 * n = 32 * (n - 2) + 32 + 32 by omega, Nat.pow_add, Nat.pow_add] at ws
  have tv := value_lt (divisor.take (n - 2))
  have tw := value_lt (window.take (n - 2))
  rw [List.length_take, Nat.min_eq_left (by omega)] at tv tw
  have d1 := (divisor.getD (n - 1) 0).isLt
  have d2 := (divisor.getD (n - 2) 0).isLt
  have w0 := (window.getD n 0).isLt
  have w1 := (window.getD (n - 1) 0).isLt
  have w2 := (window.getD (n - 2) 0).isLt
  have jv := join_value ((window.getD n 0).setWidth 64) ((window.getD (n - 1) 0).setWidth 64)
    (by rw [widen_value]; exact w0) (by rw [widen_value]; exact w1)
  rw [widen_value, widen_value] at jv
  unfold knuthEstimate
  rw [hN]
  generalize (window.getD n 0).setWidth 64 <<< 32 ||| (window.getD (n - 1) 0).setWidth 64 = head at jv ⊢
  generalize hL1 : (divisor.getD (n - 1) 0).toNat = L1 at dv ht d1
  generalize hL2 : (divisor.getD (n - 2) 0).toNat = L2 at dv d2
  generalize hx : (window.getD n 0).toNat = x at ws w0 jv
  generalize hy : (window.getD (n - 1) 0).toNat = y at wv w1 jv
  generalize hu : (window.getD (n - 2) 0).toNat = u at wv w2
  generalize 2 ^ (32 * (n - 2)) = K at dv wv ws tv tw
  generalize value (divisor.take (n - 2)) = Tv at dv tv
  generalize value (window.take (n - 2)) = Tw at wv tw
  generalize value divisor = V at dv hlt ⊢
  generalize value window = W at ws hlt ⊢
  have hK : 0 < K := by omega
  have eW : W = Tw + K * (u + 2 ^ 32 * (x * 2 ^ 32 + y)) := by
    rw [ws, wv]
    simp only [Nat.mul_add, Nat.mul_left_comm, Nat.mul_comm, Nat.add_assoc, Nat.add_comm]
  generalize x * 2 ^ 32 + y = H at jv eW
  have vlo : K * (L2 + 2 ^ 32 * L1) ≤ V := by omega
  have vhi : V < K * (L2 + 2 ^ 32 * L1 + 1) := by rw [Nat.mul_add K _ 1, Nat.mul_one]; omega
  have wlo : K * (u + 2 ^ 32 * H) ≤ W := by omega
  have whi : W < K * 2 ^ 32 * (H + 1) := by
    have := Nat.mul_le_mul_left K (show u + 1 ≤ 2 ^ 32 by omega)
    rw [Nat.mul_add K _ 1, Nat.mul_one] at this
    rw [Nat.mul_add, Nat.mul_one, Nat.mul_assoc, eW, Nat.mul_add]
    omega
  have vstart : K * 2 ^ 32 * L1 ≤ V := by
    have := Nat.mul_le_mul_left K (show 2 ^ 32 * L1 ≤ L2 + 2 ^ 32 * L1 by omega)
    rw [← Nat.mul_assoc] at this
    omega
  have vhead : V < K * 2 ^ 32 * (L1 + 1) := by
    have := Nat.mul_le_mul_left K (show L2 + 2 ^ 32 * L1 + 1 ≤ 2 ^ 32 * (L1 + 1) by rw [Nat.mul_add]; omega)
    rw [← Nat.mul_assoc] at this
    omega
  have whead : K * 2 ^ 32 * H ≤ W := by
    have := Nat.mul_le_mul_left K (show 2 ^ 32 * H ≤ u + 2 ^ 32 * H by omega)
    rw [← Nat.mul_assoc] at this
    omega
  have hV : 0 < V := by
    have := Nat.mul_le_mul_left (K * 2 ^ 32) (show 1 ≤ L1 by omega)
    have k2 : 0 < K * 2 ^ 32 := Nat.mul_pos hK (by decide)
    omega
  have hq : W / V < 2 ^ 32 := (Nat.div_lt_iff_lt_mul hV).mpr (by rw [Nat.mul_comm]; exact hlt)
  have start : W / V ≤ H / L1 :=
    (Nat.le_div_iff_mul_le (by omega)).mpr (place_start K H L1 V W (W / V) vstart whi (Nat.div_mul_le_self W V))
  have hh := place_head K H L1 V W whead hlt vhead
  have R := refine_spec ((divisor.getD (n - 1) 0).setWidth 64) ((divisor.getD (n - 2) 0).setWidth 64)
    ((window.getD (n - 2) 0).setWidth 64) (W / V) H (by rw [widen_value, hL1]; omega)
    (by rw [widen_value, hL1]; exact d1) (by rw [widen_value, hL2]; exact d2) (by rw [widen_value, hu]; exact w2) hq
    (by rw [widen_value, hL1]; exact hh)
    (by
      intro e lo he hel hlt'
      rw [widen_value, hL1] at hel
      rw [widen_value, hu, widen_value, hL2] at hlt'
      exact (Nat.div_lt_iff_lt_mul hV).mpr (place_over K Tw u H L1 L2 V W e lo vlo eW tw hel hlt'))
    (by
      intro e he hle
      rw [widen_value, hL1, widen_value, hL2, widen_value, hu] at hle
      have := place_under K u H L1 L2 V W e vhi wlo (by omega) he hle
      have := (Nat.le_div_iff_mul_le hV).mpr this
      omega)
  have e0 : (head / (divisor.getD (n - 1) 0).setWidth 64).toNat * ((divisor.getD (n - 1) 0).setWidth 64).toNat +
      (head % (divisor.getD (n - 1) 0).setWidth 64).toNat = H := by
    rw [BitVec.toNat_udiv, BitVec.toNat_umod, widen_value, hL1, jv]
    exact Nat.div_add_mod' H L1
  exact R (2 ^ 64) _ _ e0
    (by rw [BitVec.toNat_umod, widen_value, hL1]; exact Nat.lt_trans (Nat.mod_lt _ (by omega)) d1)
    (by rw [BitVec.toNat_udiv, widen_value, hL1, jv]; exact start) (BitVec.isLt _)

/-- The end of one place of `limbs_divide`. The top limb of the window less the carry and the borrow of the multiply
and subtract tells if the estimate was 1 high. Where it was, the divisor goes back once, and the estimate is 1
lower. -/
def knuthBack (divisor : List (BitVec 32)) (estimate : BitVec 64) (sub : List (BitVec 32) × BitVec 64 × BitVec 64)
    (top : BitVec 32) : BitVec 32 × List (BitVec 32) :=
  if (top.setWidth 64 - sub.2.1 - sub.2.2) >>> 63 ≠ 0#64 then
    ((estimate - 1).setWidth 32, (addChain sub.1 divisor 0#64).1 ++
      [((((top.setWidth 64 - sub.2.1 - sub.2.2) &&& mask).setWidth 32).setWidth 64 +
        (addChain sub.1 divisor 0#64).2 &&& mask).setWidth 32])
  else (estimate.setWidth 32, sub.1 ++ [((top.setWidth 64 - sub.2.1 - sub.2.2) &&& mask).setWidth 32])

/-- One place of the loop of `limbs_divide`, on the window of `n + 1` limbs at that place. It gives the limb of
quotient and the window less that limb times the divisor. -/
def knuthStep (divisor window : List (BitVec 32)) : BitVec 32 × List (BitVec 32) :=
  knuthBack divisor (knuthEstimate divisor window)
    (mulSubChain (knuthEstimate divisor window) (window.take divisor.length) divisor 0#64 0#64)
    (window.getD divisor.length 0)

/-- A divisor with its top bit at 1 is above 0. -/
theorem place_pos (divisor window : List (BitVec 32)) (h : Place divisor window) : 0 < value divisor := by
  have t := value_top divisor divisor.length (by have := h.two; omega) (Nat.le_refl _)
    (by intro e; have := h.top; rw [e] at this; simp at this)
  rw [List.take_of_length_le (Nat.le_refl _)] at t
  exact Nat.lt_of_lt_of_le (Nat.two_pow_pos _) t

/-- The arithmetic of a place that borrows. The estimate is 1 high, the carry of the add back is 1, and the window
less the divisor once more is the remainder. -/
theorem back_borrow (vo vs V W T Bn c b x e q r carry : Nat) (hm : vo + e * V = T + Bn * (c + b))
    (hw : W = T + Bn * x) (ha : vs + Bn * carry = vo + V) (hd : V * q + r = W) (hvo : vo < Bn)
    (hvs : vs < Bn) (hc : carry ≤ 1) (h1 : q ≤ e) (h2 : e ≤ q + 1) (borrow : x < c + b) :
    e = q + 1 ∧ c + b = x + 1 ∧ carry = 1 ∧ vs = r := by
  obtain ⟨D, hD⟩ : ∃ D, c + b = x + D := ⟨c + b - x, by omega⟩
  rw [hD, Nat.mul_add] at hm
  have big := Nat.mul_le_mul_left Bn (show 1 ≤ D by omega)
  rw [Nat.mul_one] at big
  have eq : e = q + 1 := by
    rcases (show e = q ∨ e = q + 1 by omega) with h | h
    · rw [h, Nat.mul_comm] at hm
      omega
    · exact h
  rw [eq, Nat.succ_mul, Nat.mul_comm q] at hm
  rcases bit_cases carry hc with h | h
  · rw [h, Nat.mul_zero] at ha
    omega
  · rw [h, Nat.mul_one] at ha
    by_cases d1 : D = 1
    · exact ⟨eq, by omega, h, by rw [d1, Nat.mul_one] at hm; omega⟩
    · have := Nat.mul_le_mul_left Bn (show 2 ≤ D by omega)
      omega

/-- The arithmetic of a place that does not borrow. The estimate is the limb of quotient, and the window less it
times the divisor is the remainder. -/
theorem back_clear (vo V W T Bn c b x e q r : Nat) (hm : vo + e * V = T + Bn * (c + b)) (hw : W = T + Bn * x)
    (hd : V * q + r = W) (hV : 0 < V) (h1 : q ≤ e) (hq : W / V = q) (clear : c + b ≤ x) :
    e = q ∧ vo + Bn * (x - (c + b)) = r := by
  have split : Bn * x = Bn * (c + b) + Bn * (x - (c + b)) := by
    rw [← Nat.mul_add]
    congr 1
    omega
  have le : e * V ≤ W := by omega
  have eq : e = q := Nat.le_antisymm (by rw [← hq]; exact (Nat.le_div_iff_mul_le hV).mpr le) h1
  rw [eq, Nat.mul_comm] at hm
  exact ⟨eq, by omega⟩

/-- One place gives the limb of quotient of the window over the divisor, and the window less that limb times the
divisor in `n + 1` limbs. -/
theorem knuthStep_spec (divisor window : List (BitVec 32)) (h : Place divisor window) :
    (knuthStep divisor window).1.toNat = value window / value divisor ∧
    (knuthStep divisor window).2.length = divisor.length + 1 ∧
    value (knuthStep divisor window).2 = value window % value divisor := by
  obtain ⟨e1, e2, e3⟩ := knuthEstimate_spec divisor window h
  have hV := place_pos divisor window h
  have hw := h.long
  have tl : (window.take divisor.length).length = divisor.length := by simp; omega
  obtain ⟨m1, m2, m3, m4⟩ := mulSub_value _ e3 (window.take divisor.length) divisor 0#64 0#64 tl (by decide)
    (by decide)
  unfold knuthStep
  generalize knuthEstimate divisor window = est at e1 e2 e3 m1 m2 m3 m4
  generalize mulSubChain est (window.take divisor.length) divisor 0#64 0#64 = sub at m1 m2 m3 m4
  rw [tl] at m3 m4
  obtain ⟨a1, a2, a3⟩ := addChain_value sub.1 divisor 0#64 (by omega) (by decide)
  have va := value_lt (addChain sub.1 divisor 0#64).1
  unfold knuthBack
  generalize addChain sub.1 divisor 0#64 = add at a1 a2 a3 va ⊢
  rw [a2, m3] at va
  rw [m3] at a3
  have ws := value_take_succ window divisor.length (by omega)
  rw [List.take_of_length_le (show window.length ≤ divisor.length + 1 by omega)] at ws
  have vo := value_lt sub.1
  rw [m3] at vo
  have vd := value_lt divisor
  have hw2 := (window.getD divisor.length 0).isLt
  have dm := Nat.div_add_mod (value window) (value divisor)
  have dl := Nat.mod_lt (value window) hV
  generalize hd : (window.getD divisor.length 0).setWidth 64 - sub.2.1 - sub.2.2 = difference
  have dv : difference.toNat =
      (2 ^ 64 - sub.2.2.toNat + (2 ^ 64 - sub.2.1.toNat + (window.getD divisor.length 0).toNat) % 2 ^ 64) %
        2 ^ 64 := by
    rw [← hd, BitVec.toNat_sub, BitVec.toNat_sub, widen_value]
  have p63 : (2 : Nat) ^ 63 = 9223372036854775808 := by decide
  have dbit : (difference >>> 63).toNat =
      if (window.getD divisor.length 0).toNat < sub.2.1.toNat + sub.2.2.toNat then 1 else 0 := by
    rw [BitVec.toNat_ushiftRight, Nat.shiftRight_eq_div_pow, dv, p63]
    have m1' := m1
    have hw2' := hw2
    rw [two_32] at m1' hw2'
    rw [two_64]
    split <;> omega
  have dlow := low_limb difference
  rw [dv] at dlow
  have tv : ((((difference &&& mask).setWidth 32).setWidth 64 + add.2 &&& mask).setWidth 32).toNat =
      (((difference &&& mask).setWidth 32).toNat + add.2.toNat) % 2 ^ 32 := by
    have := ((difference &&& mask).setWidth 32).isLt
    rw [low_limb, BitVec.toNat_add, widen_value, two_64]
    rw [two_32] at this ⊢
    omega
  simp only [BitVec.toNat_ofNat, Nat.zero_mod, Nat.add_zero] at m4 a3
  generalize hq : value window / value divisor = q at e1 e2 dm ⊢
  generalize value window % value divisor = r at dm dl ⊢
  by_cases borrow : (window.getD divisor.length 0).toNat < sub.2.1.toNat + sub.2.2.toNat
  · have ne : difference >>> 63 ≠ 0#64 := by
      intro h0
      have := congrArg BitVec.toNat h0
      rw [dbit, ite_eq_left_of_eq_true _ _ (eq_true borrow)] at this
      exact absurd this (by decide)
    rw [ite_eq_left_of_eq_true _ _ (eq_true ne)]
    obtain ⟨s1, s2, s3, s4⟩ := back_borrow _ _ _ _ _ _ _ _ _ _ _ _ _ m4 ws a3 dm vo va a1 e1 e2 borrow
    have hc := m1
    rw [two_32] at hc
    refine ⟨?_, by simp [a2, m3], ?_⟩
    · rw [narrow_value _ (by rw [dec_value est (by omega)]; omega), dec_value est (by omega)]
      omega
    · rw [value_append, a2, m3]
      simp only [value, Nat.mul_zero, Nat.add_zero]
      rw [tv, dlow, s3]
      rw [two_32, two_64]
      have : (18446744073709551616 - sub.2.2.toNat +
          (18446744073709551616 - sub.2.1.toNat + (window.getD divisor.length 0).toNat) % 18446744073709551616) %
            18446744073709551616 % 4294967296 + 1 = 4294967296 := by omega
      rw [this]
      simp [s4]
  · have ne : ¬ (difference >>> 63 ≠ 0#64) := by
      intro h0
      apply h0
      apply BitVec.eq_of_toNat_eq
      rw [dbit, ite_eq_right_of_eq_false _ _ (eq_false borrow)]
      rfl
    rw [ite_eq_right_of_eq_false _ _ (eq_false ne)]
    obtain ⟨s1, s2⟩ := back_clear _ _ _ _ _ _ _ _ _ _ _ m4 ws dm hV e1 hq (by omega)
    refine ⟨by rw [narrow_value _ e3]; exact s1, by simp [m3], ?_⟩
    rw [value_append, m3]
    simp only [value, Nat.mul_zero, Nat.add_zero]
    rw [dlow]
    rw [← s2]
    congr 2
    have hc := m1
    rw [two_32] at hc hw2
    rw [two_32, two_64]
    omega

/-! ## The places from the top down -/

/-- The loop of `limbs_divide` over the places from `k - 1` down to 0. Each place takes the window of `n + 1` limbs
at its index. It writes the window less the limb of quotient times the divisor in its place. It puts the limb of
quotient below the limbs that come before it. -/
def knuthLoop (divisor : List (BitVec 32)) : Nat → List (BitVec 32) → List (BitVec 32) →
    List (BitVec 32) × List (BitVec 32)
  | 0, running, quotient => (running, quotient)
  | k + 1, running, quotient =>
    knuthLoop divisor k
      (running.take k ++ (knuthStep divisor ((running.drop k).take (divisor.length + 1))).2 ++
        (running.drop k).drop (divisor.length + 1))
      ((knuthStep divisor ((running.drop k).take (divisor.length + 1))).1 :: quotient)

/-- The sum that one place keeps: the remainder at a place and the limbs of quotient above it. -/
theorem loop_eq (Tk P W V q r vq total : Nat) (hd : V * q + r = W) (h : Tk + P * W + V * vq * (P * 2 ^ 32) = total) :
    Tk + P * r + V * (q + 2 ^ 32 * vq) * P = total := by
  rw [← h, ← hd]
  simp only [Nat.mul_add, Nat.mul_assoc, Nat.mul_comm, Nat.mul_left_comm]
  omega

/-- Before each place the running limbs are below the divisor times the weight of the place. The running limbs and
the quotient so far times the divisor at that weight keep their sum. After the last place the running limbs are the
remainder. -/
theorem knuthLoop_spec (divisor : List (BitVec 32)) (hn : 2 ≤ divisor.length)
    (ht : 2 ^ 31 ≤ (divisor.getD (divisor.length - 1) 0).toNat) (total : Nat) :
    ∀ k (running quotient : List (BitVec 32)), k + divisor.length ≤ running.length →
      value running < value divisor * 2 ^ (32 * k) →
      value running + value divisor * value quotient * 2 ^ (32 * k) = total →
      (knuthLoop divisor k running quotient).1.length = running.length ∧
      (knuthLoop divisor k running quotient).2.length = quotient.length + k ∧
      value (knuthLoop divisor k running quotient).1 < value divisor ∧
      value (knuthLoop divisor k running quotient).1 +
        value divisor * value (knuthLoop divisor k running quotient).2 = total := by
  intro k
  induction k with
  | zero =>
    intro running quotient _ hlt heq
    simp only [Nat.mul_zero, Nat.pow_zero, Nat.mul_one] at hlt heq
    exact ⟨rfl, rfl, hlt, heq⟩
  | succ k ih =>
    intro running quotient hl hlt heq
    simp only [knuthLoop]
    have hk : k ≤ running.length := by omega
    have dl : (running.drop k).length = running.length - k := List.length_drop
    have c1 := value_cut running k hk
    have c2 := value_cut (running.drop k) (divisor.length + 1) (by omega)
    have tk := value_lt (running.take k)
    rw [List.length_take, Nat.min_eq_left hk] at tk
    have vd := value_lt divisor
    have wl : ((running.drop k).take (divisor.length + 1)).length = divisor.length + 1 := by
      rw [List.length_take, dl]
      omega
    generalize (running.drop k).take (divisor.length + 1) = window at c2 wl ⊢
    have rl : ((running.drop k).drop (divisor.length + 1)).length = running.length - k - (divisor.length + 1) := by
      simp only [List.length_drop]
    generalize (running.drop k).drop (divisor.length + 1) = rest at c2 rl ⊢
    have pk : 2 ^ (32 * (k + 1)) = 2 ^ (32 * k) * 2 ^ 32 := by
      rw [show 32 * (k + 1) = 32 * k + 32 by omega, Nat.pow_add]
    rw [pk] at hlt heq
    have zero : value rest = 0 := by
      apply Nat.eq_zero_of_not_pos
      intro pos
      have a := Nat.mul_le_mul_left (2 ^ (32 * (divisor.length + 1))) pos
      rw [Nat.mul_one] at a
      have b := Nat.mul_le_mul_left (2 ^ (32 * k)) a
      have c := Nat.mul_lt_mul_of_pos_right vd (show 0 < 2 ^ (32 * k) * 2 ^ 32 by
        exact Nat.mul_pos (Nat.two_pow_pos _) (Nat.two_pow_pos _))
      have e : 2 ^ (32 * k) * 2 ^ (32 * (divisor.length + 1)) =
          2 ^ (32 * divisor.length) * (2 ^ (32 * k) * 2 ^ 32) := by
        rw [← Nat.pow_add, ← Nat.pow_add, ← Nat.pow_add,
          show 32 * k + 32 * (divisor.length + 1) = 32 * divisor.length + (32 * k + 32) by omega]
      rw [c1, c2, Nat.mul_add] at hlt
      have f : 2 ^ (32 * k) * (2 ^ (32 * (divisor.length + 1)) * value rest) =
          2 ^ (32 * k) * 2 ^ (32 * (divisor.length + 1)) * value rest := by rw [Nat.mul_assoc]
      omega
    rw [zero, Nat.mul_zero, Nat.add_zero] at c2
    rw [c2] at c1
    have below : value window < value divisor * 2 ^ 32 := by
      have : 2 ^ (32 * k) * value window < 2 ^ (32 * k) * (value divisor * 2 ^ 32) := by
        rw [Nat.mul_left_comm]
        omega
      exact Nat.lt_of_mul_lt_mul_left this
    obtain ⟨s1, s2, s3⟩ := knuthStep_spec divisor window ⟨hn, wl, ht, below⟩
    generalize knuthStep divisor window = step at s1 s2 s3 ⊢
    have nl : (running.take k ++ step.2 ++ rest).length = running.length := by
      simp only [List.length_append, List.length_take, Nat.min_eq_left hk, s2, rl]
      omega
    have nv : value (running.take k ++ step.2 ++ rest) = value (running.take k) + 2 ^ (32 * k) * value step.2 := by
      rw [value_append, value_append, zero, Nat.mul_zero, Nat.add_zero, List.length_take, Nat.min_eq_left hk]
    rw [s3] at nv
    have ml := Nat.mod_lt (value window) (place_pos divisor window ⟨hn, wl, ht, below⟩)
    have lt : value (running.take k ++ step.2 ++ rest) < value divisor * 2 ^ (32 * k) := by
      have m := Nat.mul_le_mul_left (2 ^ (32 * k)) (show value window % value divisor + 1 ≤ value divisor from ml)
      rw [Nat.mul_add, Nat.mul_one] at m
      rw [nv, Nat.mul_comm (value divisor)]
      omega
    have eq : value (running.take k ++ step.2 ++ rest) + value divisor * value (step.1 :: quotient) *
        2 ^ (32 * k) = total := by
      rw [nv]
      simp only [value, s1]
      exact loop_eq _ _ _ _ _ _ _ _ (Nat.div_add_mod _ _) (by rw [← c1]; exact heq)
    obtain ⟨i1, i2, i3, i4⟩ := ih (running.take k ++ step.2 ++ rest) (step.1 :: quotient) (by rw [nl]; omega) lt eq
    refine ⟨by rw [i1, nl], by rw [i2]; simp; omega, i3, i4⟩

/-! ## The shifts of the normalization -/

/-- The limbs of `limbs` times `2 ^ part` from index 0 to `count - 1`. `limbs_divide` writes the divisor and the
running limbs this way. -/
def shiftUp (limbs : List (BitVec 32)) (used part count : Nat) : List (BitVec 32) :=
  (List.range count).map (shiftValue limbs used part)

/-- Below the top of the count, the shift up holds the integer times `2 ^ part`. -/
theorem shiftUp_value (limbs : List (BitVec 32)) (used part count : Nat) (hn : value limbs < 2 ^ (32 * used))
    (hp : part < 32) : value (shiftUp limbs used part count) = value limbs * 2 ^ part % 2 ^ (32 * count) ∧
      (shiftUp limbs used part count).length = count := by
  refine ⟨value_map_range _ count _ (fun k _ => shiftValue_digit limbs used part k hn hp), by simp [shiftUp]⟩

/-- The limb at `index` of the rest of `limbs_divide`: the running limb at `index` and the one above it, shifted down
by `part` bits. -/
def shiftDown (cur : List (BitVec 32)) (part index : Nat) : BitVec 32 :=
  cur.getD index 0 >>> part ||| (if part ≠ 0 then cur.getD (index + 1) 0 <<< (32 - part) else 0#32)

/-- The limb that the shift down writes is the limb of the integer over `2 ^ part`. -/
theorem shiftDown_digit (cur : List (BitVec 32)) (part index : Nat) (hp : part < 32) :
    (shiftDown cur part index).toNat = digit (value cur / 2 ^ part) index := by
  have bit : ∀ k j, (cur.getD k 0).getLsbD j = (decide (j < 32) && (value cur).testBit (32 * k + j)) := by
    intro k j
    rw [← BitVec.testBit_toNat, value_digit cur k, testBit_digit]
  have idx : ∀ a b, a = b → (value cur).testBit a = (value cur).testBit b := fun a b h => h ▸ rfl
  apply Nat.eq_of_testBit_eq
  intro j
  rw [BitVec.testBit_toNat, testBit_digit, Nat.testBit_div_two_pow]
  unfold shiftDown
  rw [BitVec.getLsbD_or, BitVec.getLsbD_ushiftRight, bit]
  by_cases p0 : part = 0
  · subst p0
    simp only [ne_eq, not_true_eq_false, ↓reduceIte, BitVec.getLsbD_zero, Bool.or_false, Nat.zero_add,
      Nat.add_zero]
  · simp only [ne_eq, p0, not_false_eq_true, ↓reduceIte]
    rw [BitVec.getLsbD_shiftLeft, bit]
    by_cases j1 : j < 32 - part
    · have a : part + j < 32 := by omega
      have b : j < 32 := by omega
      simp only [a, b, j1, decide_true, Bool.true_and, Bool.not_true, Bool.false_and, Bool.and_false,
        Bool.or_false]
      apply idx
      omega
    · by_cases j2 : j < 32
      · have a : ¬ part + j < 32 := by omega
        have c : j - (32 - part) < 32 := by omega
        simp only [a, j1, j2, c, decide_true, decide_false, Bool.false_and, Bool.false_or, Bool.not_false,
          Bool.true_and]
        apply idx
        omega
      · have a : ¬ part + j < 32 := by omega
        simp [a, j2]

/-- The limbs of the rest of `limbs_divide`, from index 0 to `count - 1`. -/
def shiftOut (running : List (BitVec 32)) (part count : Nat) : List (BitVec 32) :=
  (List.range count).map (shiftDown running part)

/-- Below the top of the count, the shift down holds the integer over `2 ^ part`. -/
theorem shiftOut_value (running : List (BitVec 32)) (part count : Nat) (hp : part < 32) :
    value (shiftOut running part count) = value running / 2 ^ part % 2 ^ (32 * count) ∧
      (shiftOut running part count).length = count :=
  ⟨value_map_range _ count _ (fun k _ => shiftDown_digit running part k hp), by simp [shiftOut]⟩

/-! ## The long division -/

/-- The shift of `limbs_divide`: the leading zeros of the top limb of the divisor. -/
def topZeros (bottom : List (BitVec 32)) : Nat := leadingZeros (bottom.getD (bottom.length - 1) 0) 32

/-- The places of `limbs_divide` on the divisor and the top, both shifted up by `topZeros`. -/
def knuthPlaces (top bottom : List (BitVec 32)) (used : Nat) : List (BitVec 32) × List (BitVec 32) :=
  knuthLoop (shiftUp bottom bottom.length (topZeros bottom) bottom.length) (used + 1 - bottom.length)
    (shiftUp (top.take used) used (topZeros bottom) (used + 1)) []

/-- `limbs_divide` on the limbs of `top` and the `n` limbs of `bottom`, the top limb of `bottom` not 0. It counts the
used limbs of `top`. A top below the bottom gives a quotient of zeros and the top as the rest. A bottom of one limb
divides limb by limb. Otherwise both sides shift up until the top bit of the divisor is 1. The places run from the
top down, and the rest shifts back down. -/
def knuth (top bottom : List (BitVec 32)) : List (BitVec 32) × List (BitVec 32) :=
  if compareUsed top (usedAt top top.length) bottom bottom.length < 0 then
    (List.replicate (usedAt top top.length + 1 - bottom.length) 0#32,
      top.take (usedAt top top.length) ++ List.replicate (bottom.length - usedAt top top.length) 0#32)
  else if bottom.length = 1 then
    ((shortDivide ((bottom.getD 0 0).setWidth 64) (top.take (usedAt top top.length)) 0#64).1,
      [(shortDivide ((bottom.getD 0 0).setWidth 64) (top.take (usedAt top top.length)) 0#64).2.setWidth 32])
  else
    ((knuthPlaces top bottom (usedAt top top.length)).2,
      shiftOut (knuthPlaces top bottom (usedAt top top.length)).1 (topZeros bottom) bottom.length)

/-- The division by the shifted divisor gives the quotient, and the shifted remainder. -/
theorem shifted_div (N V S Q R : Nat) (hS : 0 < S) (hlt : R < V * S) (h : R + V * S * Q = N * S) :
    N / V = Q ∧ N % V = R / S ∧ R = R / S * S := by
  have hV : 0 < V := by
    rcases Nat.eq_zero_or_pos V with e | e
    · rw [e, Nat.zero_mul] at hlt
      omega
    · exact e
  have le : V * Q * S ≤ N * S := by rw [Nat.mul_right_comm]; omega
  have le' := Nat.le_of_mul_le_mul_right le hS
  obtain ⟨r, hr⟩ : ∃ r, N = V * Q + r := ⟨N - V * Q, by omega⟩
  rw [hr, Nat.add_mul, Nat.mul_right_comm] at h
  have rs : R = r * S := by omega
  have rl : r < V := by
    rw [rs] at hlt
    exact Nat.lt_of_mul_lt_mul_right hlt
  have rd : R / S = r := by rw [rs, Nat.mul_div_cancel _ hS]
  obtain ⟨d1, d2⟩ := div_mod_of N V Q r hV rl (by rw [hr, Nat.mul_comm])
  exact ⟨d1, by rw [d2, rd], by rw [rd, rs]⟩

/-- `limbs_divide` gives the quotient and the remainder of the top over a bottom whose top limb is not 0. The rest
has the limbs of the bottom. Where the top has at least as many used limbs, the quotient has one more than their
difference. -/
theorem knuth_spec (top bottom : List (BitVec 32)) (hb : 1 ≤ bottom.length)
    (ht : bottom.getD (bottom.length - 1) 0 ≠ 0) :
    value (knuth top bottom).1 = value top / value bottom ∧ value (knuth top bottom).2 = value top % value bottom ∧
    (knuth top bottom).2.length = bottom.length ∧
    (bottom.length ≤ usedAt top top.length →
      (knuth top bottom).1.length = usedAt top top.length + 1 - bottom.length) := by
  obtain ⟨u1, u2, u3⟩ := used_facts top top.length (Nat.le_refl _)
  rw [List.take_of_length_le (Nat.le_refl _)] at u2
  have tl : (top.take (usedAt top top.length)).length = usedAt top top.length := by
    rw [List.length_take]
    omega
  have vb := value_top bottom bottom.length (by omega) (Nat.le_refl _) ht
  rw [List.take_of_length_le (Nat.le_refl _)] at vb
  have vbp : 0 < value bottom := Nat.lt_of_lt_of_le (Nat.two_pow_pos _) vb
  have vbl := value_lt bottom
  have vtl := value_lt (top.take (usedAt top top.length))
  rw [tl] at vtl
  have cmp := compareUsed_spec top bottom (usedAt top top.length) bottom.length u1 (Nat.le_refl _) u3 (fun _ => ht)
  rw [List.take_of_length_le (Nat.le_refl _), ← u2] at cmp
  unfold knuth
  by_cases lt : value top < value bottom
  · have c : compareUsed top (usedAt top top.length) bottom bottom.length < 0 := by
      rw [cmp]
      simp [order, lt]
    rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
    have ul : usedAt top top.length ≤ bottom.length := by
      apply Nat.le_of_not_lt
      intro h
      have vt := value_top top (usedAt top top.length) (by omega) u1 (u3 (by omega))
      have p : 2 ^ (32 * bottom.length) ≤ 2 ^ (32 * (usedAt top top.length - 1)) :=
        Nat.pow_le_pow_right (by decide) (by omega)
      omega
    refine ⟨?_, ?_, ?_, ?_⟩
    · rw [value_replicate, Nat.div_eq_of_lt lt]
    · rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero, ← u2, Nat.mod_eq_of_lt lt]
    · simp only [List.length_append, List.length_replicate, tl]
      omega
    · intro _
      simp
  · have c : ¬ compareUsed top (usedAt top top.length) bottom bottom.length < 0 := by
      rw [cmp]
      unfold order
      split
      · omega
      · split <;> omega
    rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
    have ul : bottom.length ≤ usedAt top top.length := by
      apply Nat.le_of_not_lt
      intro h
      have p : 2 ^ (32 * usedAt top top.length) ≤ 2 ^ (32 * (bottom.length - 1)) :=
        Nat.pow_le_pow_right (by decide) (by omega)
      omega
    by_cases one : bottom.length = 1
    · rw [ite_eq_left_of_eq_true _ _ (eq_true one)]
      have single : value bottom = (bottom.getD 0 0).toNat := by
        have := value_take_succ bottom 0 (by omega)
        rw [List.take_of_length_le (by omega)] at this
        simp [this, value]
      have d1 : 0 < ((bottom.getD 0 0).setWidth 64).toNat := by rw [widen_value, ← single]; omega
      have d2 : ((bottom.getD 0 0).setWidth 64).toNat < 2 ^ 32 := by
        rw [widen_value]
        exact (bottom.getD 0 0).isLt
      obtain ⟨s1, s2, s3⟩ := shortDivide_value _ d1 d2 (top.take (usedAt top top.length)) 0#64 d1
      rw [widen_value, ← single] at s1 s3
      simp only [BitVec.toNat_ofNat, Nat.zero_mod, Nat.mul_zero, Nat.add_zero, ← u2] at s3
      obtain ⟨q1, q2⟩ := div_mod_of _ _ _ _ (by omega) s1 s3
      refine ⟨q1.symm, ?_, by simp [one], ?_⟩
      · simp only [value, Nat.mul_zero, Nat.add_zero]
        rw [narrow_value _ (by omega), q2]
      · intro _
        rw [s2, tl]
        omega
    · rw [ite_eq_right_of_eq_false _ _ (eq_false one)]
      unfold knuthPlaces
      have lz : topZeros bottom ≤ 31 ∧ 2 ^ 31 ≤ (bottom.getD (bottom.length - 1) 0).toNat * 2 ^ topZeros bottom ∧
          (bottom.getD (bottom.length - 1) 0).toNat * 2 ^ topZeros bottom < 2 ^ 32 :=
        leadingZeros_bounds _ ht
      generalize topZeros bottom = s at lz ⊢
      have hs : s < 32 := by omega
      generalize hU : usedAt top top.length = used at u1 u2 u3 tl vtl ul ⊢
      have vt := value_take_succ bottom (bottom.length - 1) (by omega)
      rw [show bottom.length - 1 + 1 = bottom.length by omega, List.take_of_length_le (Nat.le_refl _)] at vt
      have tlow := value_lt (bottom.take (bottom.length - 1))
      rw [List.length_take, Nat.min_eq_left (by omega)] at tlow
      generalize (bottom.getD (bottom.length - 1) 0).toNat = vtop at lz vt
      have e32 : 2 ^ 32 = 2 ^ (32 - s) * 2 ^ s := by rw [← Nat.pow_add, Nat.sub_add_cancel (by omega)]
      have vt1 : vtop < 2 ^ (32 - s) := by
        apply Nat.lt_of_mul_lt_mul_right (a := 2 ^ s)
        rw [← e32]
        exact lz.2.2
      have vb1 : value bottom < 2 ^ (32 * (bottom.length - 1)) * (vtop + 1) := by
        rw [vt, Nat.mul_add, Nat.mul_one]
        omega
      have vs : value bottom * 2 ^ s < 2 ^ (32 * bottom.length) := by
        have a := Nat.mul_lt_mul_of_pos_right vb1 (Nat.two_pow_pos s)
        have b : 2 ^ (32 * (bottom.length - 1)) * (vtop + 1) * 2 ^ s ≤
            2 ^ (32 * (bottom.length - 1)) * 2 ^ (32 - s) * 2 ^ s :=
          Nat.mul_le_mul_right _ (Nat.mul_le_mul_left _ vt1)
        have e : 2 ^ (32 * (bottom.length - 1)) * 2 ^ (32 - s) * 2 ^ s = 2 ^ (32 * bottom.length) := by
          rw [← Nat.pow_add, ← Nat.pow_add, show 32 * (bottom.length - 1) + (32 - s) + s = 32 * bottom.length by omega]
        omega
      obtain ⟨dv1, dv2⟩ := shiftUp_value bottom bottom.length s bottom.length vbl hs
      rw [Nat.mod_eq_of_lt vs] at dv1
      have dtop : 2 ^ 31 ≤ ((shiftUp bottom bottom.length s bottom.length).getD
          ((shiftUp bottom bottom.length s bottom.length).length - 1) 0).toNat := by
        rw [dv2, value_digit, dv1]
        unfold digit
        have lowq : value bottom * 2 ^ s < 2 ^ (32 * (bottom.length - 1)) * 2 ^ 32 := by
          rw [← Nat.pow_add, show 32 * (bottom.length - 1) + 32 = 32 * bottom.length by omega]
          exact vs
        rw [Nat.mod_eq_of_lt (Nat.div_lt_of_lt_mul lowq)]
        apply (Nat.le_div_iff_mul_le (Nat.two_pow_pos _)).mpr
        have a : 2 ^ (32 * (bottom.length - 1)) * vtop ≤ value bottom := by rw [vt]; omega
        have b := Nat.mul_le_mul_right (2 ^ s) a
        rw [Nat.mul_assoc] at b
        have c := Nat.mul_le_mul_left (2 ^ (32 * (bottom.length - 1))) lz.2.1
        rw [Nat.mul_comm (2 ^ 31)]
        omega
      have ns : value top * 2 ^ s < 2 ^ (32 * (used + 1)) := by
        rw [show 32 * (used + 1) = 32 * used + 32 by omega, Nat.pow_add]
        exact Nat.mul_lt_mul_of_lt_of_le (by rw [u2]; exact vtl)
          (Nat.pow_le_pow_right (by decide) (by omega)) (Nat.two_pow_pos _)
      obtain ⟨rv1, rv2⟩ := shiftUp_value (top.take used) used s (used + 1) vtl hs
      rw [← u2, Nat.mod_eq_of_lt ns] at rv1
      have start : value top * 2 ^ s < value bottom * 2 ^ s * 2 ^ (32 * (used + 1 - bottom.length)) := by
        have a : value top < value bottom * 2 ^ (32 * (used + 1 - bottom.length)) := by
          have p : 2 ^ (32 * used) = 2 ^ (32 * (bottom.length - 1)) * 2 ^ (32 * (used + 1 - bottom.length)) := by
            rw [← Nat.pow_add, show 32 * (bottom.length - 1) + 32 * (used + 1 - bottom.length) = 32 * used by omega]
          have q := Nat.mul_le_mul_right (2 ^ (32 * (used + 1 - bottom.length))) vb
          rw [u2]
          omega
        have := Nat.mul_lt_mul_of_pos_right a (Nat.two_pow_pos s)
        rw [Nat.mul_right_comm] at this
        exact this
      obtain ⟨l1, l2, l3, l4⟩ := knuthLoop_spec (shiftUp bottom bottom.length s bottom.length) (by rw [dv2]; omega)
        dtop (value top * 2 ^ s) (used + 1 - bottom.length) (shiftUp (top.take used) used s (used + 1)) []
        (by rw [dv2, rv2]; omega) (by rw [rv1, dv1]; exact start) (by rw [rv1]; simp [value])
      generalize knuthLoop (shiftUp bottom bottom.length s bottom.length) (used + 1 - bottom.length)
        (shiftUp (top.take used) used s (used + 1)) [] = res at l1 l2 l3 l4 ⊢
      rw [dv1] at l3 l4
      obtain ⟨o1, o2⟩ := shiftOut_value res.1 s bottom.length hs
      obtain ⟨f1, f2, -⟩ := shifted_div (value top) (value bottom) (2 ^ s) (value res.2) (value res.1)
        (Nat.two_pow_pos _) l3 l4
      refine ⟨f1.symm, ?_, o2, ?_⟩
      · rw [o1, ← f2]
        exact Nat.mod_eq_of_lt (Nat.lt_trans (Nat.mod_lt _ vbp) vbl)
      · intro _
        rw [l2]
        simp

/-! ## Used limbs -/

/-- The used limbs of a list, as `limbs_used` counts them: the list up to its top limb that is not 0. -/
def trim (limbs : List (BitVec 32)) : List (BitVec 32) := limbs.take (usedAt limbs limbs.length)

/-- A list whose top limb is not 0, or an empty list. `limbs_compare` takes its sides this way. -/
def Trimmed (limbs : List (BitVec 32)) : Prop := 0 < limbs.length → limbs.getD (limbs.length - 1) 0 ≠ 0

/-- The used limbs hold the same integer, and their top limb is not 0. -/
theorem trim_facts (limbs : List (BitVec 32)) :
    value (trim limbs) = value limbs ∧ Trimmed (trim limbs) ∧ (trim limbs).length ≤ limbs.length := by
  obtain ⟨u1, u2, u3⟩ := used_facts limbs limbs.length (Nat.le_refl _)
  rw [List.take_of_length_le (Nat.le_refl _)] at u2
  have tl : (trim limbs).length = usedAt limbs limbs.length := by
    unfold trim
    rw [List.length_take]
    omega
  refine ⟨u2.symm, ?_, by omega⟩
  intro h
  rw [tl] at h ⊢
  have g : (trim limbs).getD (usedAt limbs limbs.length - 1) 0 = limbs.getD (usedAt limbs limbs.length - 1) 0 := by
    unfold trim
    simp [List.getD_eq_getElem?_getD, show usedAt limbs limbs.length - 1 < usedAt limbs limbs.length by omega]
  rw [g]
  exact u3 h

/-- `limbs_compare` on two lists of used limbs orders their integers. -/
theorem compare_trimmed (left right : List (BitVec 32)) (hl : Trimmed left) (hr : Trimmed right) :
    compareUsed left left.length right right.length = order (value left) (value right) := by
  have := compareUsed_spec left right left.length right.length (Nat.le_refl _) (Nat.le_refl _) hl hr
  rwa [List.take_of_length_le (Nat.le_refl _), List.take_of_length_le (Nat.le_refl _)] at this

/-- Used limbs are below `2 ^ (32 * k)` where there are at most `k` of them, and only there. -/
theorem trimmed_lt (limbs : List (BitVec 32)) (h : Trimmed limbs) (k : Nat) :
    value limbs < 2 ^ (32 * k) ↔ limbs.length ≤ k := by
  constructor
  · intro hv
    apply Nat.le_of_not_lt
    intro hk
    have t := value_top limbs limbs.length (by omega) (Nat.le_refl _) (h (by omega))
    rw [List.take_of_length_le (Nat.le_refl _)] at t
    have p : 2 ^ (32 * k) ≤ 2 ^ (32 * (limbs.length - 1)) := Nat.pow_le_pow_right (by decide) (by omega)
    omega
  · intro hk
    exact Nat.lt_of_lt_of_le (value_lt limbs) (Nat.pow_le_pow_right (by decide) (by omega))

/-- `limbs_deduct` of a side at most the limbs, with no more limbs, takes it away exactly. -/
theorem deduct_exact (limbs taken : List (BitVec 32)) (h : taken.length ≤ limbs.length)
    (hv : value taken ≤ value limbs) :
    value (deduct limbs taken).1 = value limbs - value taken ∧ (deduct limbs taken).1.length = limbs.length := by
  obtain ⟨d1, d2, d3⟩ := deduct_value limbs taken h
  have lt := value_lt (deduct limbs taken).1
  rw [d2] at lt
  refine ⟨?_, d2⟩
  rcases bit_cases _ d1 with b | b
  · rw [b, Nat.mul_zero] at d3
    omega
  · rw [b, Nat.mul_one] at d3
    omega

/-- `limbs_accumulate` of a sum that fits the limbs adds exactly. -/
theorem accumulate_exact (limbs added : List (BitVec 32)) (h : added.length ≤ limbs.length)
    (hv : value limbs + value added < 2 ^ (32 * limbs.length)) :
    value (accumulate limbs added).1 = value limbs + value added ∧
      (accumulate limbs added).1.length = limbs.length := by
  obtain ⟨a1, a2, a3⟩ := accumulate_value limbs added h
  have lt := value_lt (accumulate limbs added).1
  rw [a2] at lt
  refine ⟨?_, a2⟩
  rcases bit_cases _ a1 with b | b
  · rw [b, Nat.mul_zero] at a3
    omega
  · rw [b, Nat.mul_one] at a3
    omega

/-- `2 ^ (32 * t)` in `t + 1` limbs: zeros and a top limb of 1, as `limbs_reciprocal` writes it. -/
def basePower (t : Nat) : List (BitVec 32) := List.replicate t 0#32 ++ [1#32]

/-- The limbs of `basePower` hold `2 ^ (32 * t)`, and their top limb is 1. -/
theorem basePower_facts (t : Nat) :
    value (basePower t) = 2 ^ (32 * t) ∧ (basePower t).length = t + 1 ∧ Trimmed (basePower t) := by
  refine ⟨?_, by simp [basePower], ?_⟩
  · rw [basePower, value_append, value_replicate, List.length_replicate]
    simp [value]
  · intro _
    simp [basePower, List.getD_eq_getElem?_getD]

/-- A product: limbs as many as the two sides, and the integer of the two sides multiplied. The two sides have
fewer than `bound` limbs together. `limbs_ladder_product` is one where its rungs give each product. -/
def Exactly (bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) : Prop :=
  ∀ left right, left.length + right.length < bound →
    (product left right).length = left.length + right.length ∧ value (product left right) = value left * value right

/-! ## The exact pass -/

/-- The first loop of the exact pass of `limbs_reciprocal`: while `d x` is above `2 ^ (32 * t)`, the guess and the
product step down by 1 and by `d`. -/
def downLoop (d power : List (BitVec 32)) : Nat → List (BitVec 32) → List (BitVec 32) →
    List (BitVec 32) × List (BitVec 32)
  | 0, guess, product => (guess, product)
  | fuel + 1, guess, product =>
    if 0 < compareUsed product product.length power power.length then
      downLoop d power fuel (deduct guess [1#32]).1 (trim (deduct product d).1)
    else (guess, product)

/-- The loop keeps the product at `d` times the guess, and it stops with the product at most the power. -/
theorem downLoop_spec (d power : List (BitVec 32)) (hd : Trimmed d) (hp : Trimmed power) (hV : 0 < value d)
    (hVp : value d ≤ value power) :
    ∀ fuel (guess product : List (BitVec 32)), Trimmed product → value product = value d * value guess →
      value guess < fuel → 1 ≤ guess.length →
      value (downLoop d power fuel guess product).2 = value d * value (downLoop d power fuel guess product).1 ∧
      Trimmed (downLoop d power fuel guess product).2 ∧
      value (downLoop d power fuel guess product).2 ≤ value power ∧
      (downLoop d power fuel guess product).1.length = guess.length := by
  intro fuel
  induction fuel with
  | zero => intro _ _ _ _ h _; omega
  | succ fuel ih =>
    intro guess product ht hv hf hl
    simp only [downLoop]
    rw [compare_trimmed product power ht hp]
    by_cases c : value power < value product
    · have oc : 0 < order (value product) (value power) := (order_pos _ _).mpr c
      rw [ite_eq_left_of_eq_true _ _ (eq_true oc)]
      have g1 : 1 ≤ value guess := by
        apply Nat.pos_of_ne_zero
        intro z
        rw [z, Nat.mul_zero] at hv
        omega
      have one : value [1#32] = 1 := by simp [value]
      obtain ⟨a1, a2⟩ := deduct_exact guess [1#32] (by simp; omega) (by rw [one]; exact g1)
      have dl : d.length ≤ product.length := by
        have t := (trimmed_lt d hd product.length).mp (Nat.lt_of_le_of_lt (Nat.le_trans hVp (Nat.le_of_lt c))
          (value_lt product))
        exact t
      have vle : value d ≤ value product := by
        rw [hv]
        exact Nat.le_mul_of_pos_right _ g1
      obtain ⟨b1, b2⟩ := deduct_exact product d dl vle
      obtain ⟨t1, t2, -⟩ := trim_facts (deduct product d).1
      have r := ih (deduct guess [1#32]).1 (trim (deduct product d).1) t2
        (by rw [t1, b1, a1, one, hv, Nat.mul_sub_one]) (by rw [a1, one]; omega) (by rw [a2]; exact hl)
      rw [a2] at r
      exact r
    · have oc : ¬ 0 < order (value product) (value power) := fun e => c ((order_pos _ _).mp e)
      rw [ite_eq_right_of_eq_false _ _ (eq_false oc)]
      exact ⟨hv, ht, Nat.le_of_not_lt c, rfl⟩

/-- The second loop of the exact pass, and the loop of `limbs_divide_newton`. While the remainder is at least `d`, the
guess steps up by 1 and the remainder down by `d`. -/
def upLoop (d : List (BitVec 32)) : Nat → List (BitVec 32) → List (BitVec 32) → List (BitVec 32) × List (BitVec 32)
  | 0, guess, rest => (guess, rest)
  | fuel + 1, guess, rest =>
    if 0 ≤ compareUsed rest rest.length d d.length then
      upLoop d fuel (accumulate guess [1#32]).1 (trim (deduct rest d).1)
    else (guess, rest)

/-- The loop keeps the remainder and `d` times the guess at `total`, and it stops with the remainder below `d`. The
quotient of `total` fits the limbs of the guess. -/
theorem upLoop_spec (d : List (BitVec 32)) (hd : Trimmed d) (hV : 0 < value d) (total : Nat) :
    ∀ fuel (guess rest : List (BitVec 32)), Trimmed rest → value rest + value d * value guess = total →
      value rest / value d < fuel → total / value d < 2 ^ (32 * guess.length) → 1 ≤ guess.length →
      value (upLoop d fuel guess rest).2 + value d * value (upLoop d fuel guess rest).1 = total ∧
      value (upLoop d fuel guess rest).2 < value d ∧ Trimmed (upLoop d fuel guess rest).2 ∧
      (upLoop d fuel guess rest).1.length = guess.length := by
  intro fuel
  induction fuel with
  | zero => intro _ _ _ _ h _ _; exact absurd h (Nat.not_lt_zero _)
  | succ fuel ih =>
    intro guess rest ht hv hf hq hl
    simp only [upLoop]
    rw [compare_trimmed rest d ht hd]
    by_cases c : value d ≤ value rest
    · have oc : 0 ≤ order (value rest) (value d) := by
        unfold order
        split
        · omega
        · split <;> omega
      rw [ite_eq_left_of_eq_true _ _ (eq_true oc)]
      have one : value [1#32] = 1 := by simp [value]
      have tq : total / value d = value guess + value rest / value d := by
        rw [← hv, Nat.add_mul_div_left _ _ hV, Nat.add_comm]
      have rq : 1 ≤ value rest / value d := (Nat.le_div_iff_mul_le hV).mpr (by omega)
      obtain ⟨a1, a2⟩ := accumulate_exact guess [1#32] (by simp; omega) (by rw [one]; omega)
      have dl : d.length ≤ rest.length := (trimmed_lt d hd rest.length).mp
        (Nat.lt_of_le_of_lt c (value_lt rest))
      obtain ⟨b1, b2⟩ := deduct_exact rest d dl c
      obtain ⟨t1, t2, -⟩ := trim_facts (deduct rest d).1
      have sub : (value rest - value d) / value d = value rest / value d - 1 := by
        obtain ⟨s, hs⟩ : ∃ s, value rest = s + value d := ⟨value rest - value d, by omega⟩
        rw [hs, Nat.add_sub_cancel, Nat.add_div_right _ hV, Nat.add_sub_cancel]
      have r := ih (accumulate guess [1#32]).1 (trim (deduct rest d).1) t2
        (by rw [t1, b1, a1, one, Nat.mul_add, Nat.mul_one]; omega) (by rw [t1, b1, sub]; omega)
        (by rw [a2]; exact hq) (by rw [a2]; exact hl)
      rw [a2] at r
      exact r
    · have oc : ¬ 0 ≤ order (value rest) (value d) := by
        unfold order
        simp [show value rest < value d by omega]
      rw [ite_eq_right_of_eq_false _ _ (eq_false oc)]
      exact ⟨hv, Nat.lt_of_not_le c, ht, rfl⟩

/-- The first loop of the exact pass, from the product of `d` and the used limbs of the guess. -/
def exactDown (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) (d : List (BitVec 32)) (t : Nat)
    (guess : List (BitVec 32)) : List (BitVec 32) × List (BitVec 32) :=
  downLoop d (basePower t) (2 ^ (32 * guess.length)) guess (trim (product d (guess.take (usedAt guess guess.length))))

/-- The error of the exact pass: `2 ^ (32 * t)` less a product, from the subtract over `t + 1` limbs, as used limbs. -/
def exactError (t : Nat) (prod : List (BitVec 32)) : List (BitVec 32) :=
  trim (subChain (basePower t) (prod ++ List.replicate (t + 1 - prod.length) 0#32) 0#64).1

/-- The exact pass of `limbs_reciprocal`. The guess steps down while `d x` is above `2 ^ (32 * t)`. Then the guess
steps up while the error is at least `d`. -/
def exactPass (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) (d : List (BitVec 32)) (t : Nat)
    (guess : List (BitVec 32)) : List (BitVec 32) :=
  (upLoop d (2 ^ (32 * (t + 1))) (exactDown product d t guess).1 (exactError t (exactDown product d t guess).2)).1

/-- A product of at most `t + 1` limbs and at most `2 ^ (32 * t)` leaves the error `2 ^ (32 * t)` less it. -/
theorem exactError_value (t : Nat) (prod : List (BitVec 32)) (hl : prod.length ≤ t + 1)
    (hv : value prod ≤ 2 ^ (32 * t)) : value (exactError t prod) = 2 ^ (32 * t) - value prod ∧
      Trimmed (exactError t prod) := by
  obtain ⟨bp1, bp2, -⟩ := basePower_facts t
  have padv : value (prod ++ List.replicate (t + 1 - prod.length) 0#32) = value prod := by
    rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero]
  have padl : (prod ++ List.replicate (t + 1 - prod.length) 0#32).length = t + 1 := by
    simp only [List.length_append, List.length_replicate]
    omega
  obtain ⟨s1, s2, s3⟩ := subChain_value (basePower t) (prod ++ List.replicate (t + 1 - prod.length) 0#32) 0#64
    (by rw [bp2, padl]) (by decide)
  rw [padv, bp1, bp2] at s3
  simp only [BitVec.toNat_ofNat, Nat.zero_mod, Nat.add_zero] at s3
  have sl := value_lt (subChain (basePower t) (prod ++ List.replicate (t + 1 - prod.length) 0#32) 0#64).1
  rw [s2, bp2] at sl
  obtain ⟨t1, t2, -⟩ := trim_facts (subChain (basePower t) (prod ++ List.replicate (t + 1 - prod.length) 0#32) 0#64).1
  unfold exactError
  refine ⟨?_, t2⟩
  rw [t1]
  rcases bit_cases _ s1 with b | b
  · rw [b, Nat.mul_zero] at s3
    omega
  · rw [b, Nat.mul_one] at s3
    omega

/-- A divisor of used limbs is at least `2 ^ (32 * (n - 1))`, and below `2 ^ (32 * n)`. -/
theorem trimmed_bounds (d : List (BitVec 32)) (hd : Trimmed d) (h1 : 1 ≤ d.length) :
    2 ^ (32 * (d.length - 1)) ≤ value d ∧ value d < 2 ^ (32 * d.length) := by
  have t := value_top d d.length (by omega) (Nat.le_refl _) (hd (by omega))
  rw [List.take_of_length_le (Nat.le_refl _)] at t
  exact ⟨t, value_lt d⟩

/-- `2 ^ (32 * t)` over a divisor of `n` limbs fits `t - n + 2` limbs. -/
theorem power_quotient (d : List (BitVec 32)) (hd : Trimmed d) (h1 : 1 ≤ d.length) (t : Nat) (ht : d.length ≤ t) :
    2 ^ (32 * t) / value d < 2 ^ (32 * (t - d.length + 2)) := by
  obtain ⟨b1, -⟩ := trimmed_bounds d hd h1
  have pos : 0 < value d := Nat.lt_of_lt_of_le (Nat.two_pow_pos _) b1
  apply (Nat.div_lt_iff_lt_mul pos).mpr
  have m := Nat.mul_le_mul_left (2 ^ (32 * (t - d.length + 2))) b1
  have e : 2 ^ (32 * (t - d.length + 2)) * 2 ^ (32 * (d.length - 1)) = 2 ^ (32 * t) * 2 ^ 32 := by
    rw [← Nat.pow_add, ← Nat.pow_add, show 32 * (t - d.length + 2) + 32 * (d.length - 1) = 32 * t + 32 by omega]
  have p := Nat.two_pow_pos (32 * t)
  have q : 2 ^ (32 * t) < 2 ^ (32 * t) * 2 ^ 32 := by
    have := Nat.mul_lt_mul_of_pos_left (show 1 < 2 ^ 32 by decide) p
    rw [Nat.mul_one] at this
    exact this
  omega

/-- From a guess of `t - n + 2` limbs, the exact pass gives `2 ^ (32 * t)` over `d` in as many limbs. The guess may
be any integer that the limbs hold. -/
theorem exactPass_spec (bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (hp : Exactly bound product) (d : List (BitVec 32)) (t : Nat) (guess : List (BitVec 32)) (hd : Trimmed d)
    (h1 : 1 ≤ d.length) (ht : d.length ≤ t) (hg : guess.length = t - d.length + 2) (hb : t + 2 < bound) :
    value (exactPass product d t guess) = 2 ^ (32 * t) / value d ∧
      (exactPass product d t guess).length = guess.length := by
  obtain ⟨b1, b2⟩ := trimmed_bounds d hd h1
  have pos : 0 < value d := Nat.lt_of_lt_of_le (Nat.two_pow_pos _) b1
  obtain ⟨bp1, bp2, bp3⟩ := basePower_facts t
  have vp : value d ≤ value (basePower t) := by
    rw [bp1]
    exact Nat.le_of_lt (Nat.lt_of_lt_of_le b2 (Nat.pow_le_pow_right (by decide) (by omega)))
  obtain ⟨u1, u2, -⟩ := used_facts guess guess.length (Nat.le_refl _)
  rw [List.take_of_length_le (Nat.le_refl _)] at u2
  have gl : (guess.take (usedAt guess guess.length)).length = usedAt guess guess.length := by
    rw [List.length_take]
    omega
  obtain ⟨p1, p2⟩ := hp d (guess.take (usedAt guess guess.length)) (by omega)
  obtain ⟨tr1, tr2, -⟩ := trim_facts (product d (guess.take (usedAt guess guess.length)))
  have D : value (exactDown product d t guess).2 = value d * value (exactDown product d t guess).1 ∧
      Trimmed (exactDown product d t guess).2 ∧ value (exactDown product d t guess).2 ≤ value (basePower t) ∧
      (exactDown product d t guess).1.length = guess.length := by
    unfold exactDown
    exact downLoop_spec d (basePower t) hd bp3 pos vp _ guess _ tr2 (by rw [tr1, p2, ← u2])
      (value_lt guess) (by omega)
  unfold exactPass
  generalize exactDown product d t guess = down at D ⊢
  obtain ⟨d1, d2, d3, d4⟩ := D
  rw [bp1] at d3
  have dl : down.2.length ≤ t + 1 :=
    (trimmed_lt down.2 d2 (t + 1)).mp (Nat.lt_of_le_of_lt d3 (Nat.pow_lt_pow_right (by decide) (by omega)))
  obtain ⟨sv, e2⟩ := exactError_value t down.2 dl d3
  have pt : 2 ^ (32 * t) < 2 ^ (32 * (t + 1)) := Nat.pow_lt_pow_right (by decide) (by omega)
  have U := upLoop_spec d hd pos (2 ^ (32 * t)) (2 ^ (32 * (t + 1))) down.1 (exactError t down.2) e2
    (by rw [sv, ← d1]; omega)
    (Nat.lt_of_le_of_lt (Nat.div_le_self _ _) (by rw [sv]; omega))
    (by rw [d4, hg]; exact power_quotient d hd h1 t ht) (by omega)
  obtain ⟨r1, r2, -, r4⟩ := U
  generalize upLoop d (2 ^ (32 * (t + 1))) down.1 (exactError t down.2) = out at r1 r2 r4 ⊢
  obtain ⟨q1, -⟩ := div_mod_of (2 ^ (32 * t)) (value d) (value out.1) (value out.2) pos r2
    (by rw [Nat.mul_comm, Nat.add_comm]; exact r1)
  exact ⟨q1.symm, by rw [r4, d4]⟩

/-- The error of the Newton step: `d x` less `2 ^ (32 * t)` where `d x` is above, and `2 ^ (32 * t)` less `d x`
otherwise, from the subtract over the wider of the two. -/
def newtonError (t : Nat) (prod : List (BitVec 32)) : List (BitVec 32) :=
  if 0 < compareUsed prod prod.length (basePower t) (t + 1) then
    (subChain prod (basePower t ++ List.replicate (prod.length - (t + 1)) 0#32) 0#64).1
  else (subChain (basePower t) (prod ++ List.replicate (t + 1 - prod.length) 0#32) 0#64).1

/-- The correction of the Newton step: the product of the guess and the error taken down by `t` limbs, at most
`width` limbs of it. -/
def newtonCorrection (step : List (BitVec 32)) (t width : Nat) : List (BitVec 32) :=
  (step.drop t).take (min (step.length - t) width)

/-- The correction off the guess where `d x` is above, and onto it otherwise. -/
def newtonApply (above : Bool) (guess correction : List (BitVec 32)) : List (BitVec 32) :=
  if above then (deduct guess correction).1 else (accumulate guess correction).1

/-- The Newton step of `limbs_reciprocal`: the error and its sign, then the correction off the guess or onto it. An
error of 0 leaves the guess. -/
def newtonStep (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) (d : List (BitVec 32)) (t : Nat)
    (guess : List (BitVec 32)) : List (BitVec 32) :=
  let guessUsed := guess.take (usedAt guess guess.length)
  let prod := trim (product d guessUsed)
  let error := trim (newtonError t prod)
  if error.length = 0 then guess
  else newtonApply (decide (0 < compareUsed prod prod.length (basePower t) (t + 1))) guess
    (newtonCorrection (trim (product guessUsed error)) t guess.length)

/-- The correction has at most `width` limbs. -/
theorem newtonCorrection_length (step : List (BitVec 32)) (t width : Nat) :
    (newtonCorrection step t width).length ≤ width := by
  unfold newtonCorrection
  rw [List.length_take]
  omega

/-- A correction of no more limbs than the guess keeps the limbs of the guess. -/
theorem newtonApply_length (above : Bool) (guess correction : List (BitVec 32)) (h : correction.length ≤ guess.length) :
    (newtonApply above guess correction).length = guess.length := by
  unfold newtonApply
  split
  · exact (deduct_value guess correction h).2.1
  · exact (accumulate_value guess correction h).2.1

/-- The Newton step keeps the limbs of the guess. -/
theorem newtonStep_length (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) (d : List (BitVec 32))
    (t : Nat) (guess : List (BitVec 32)) : (newtonStep product d t guess).length = guess.length := by
  unfold newtonStep
  dsimp only
  split
  · rfl
  · exact newtonApply_length _ _ _ (newtonCorrection_length _ _ _)

/-! ## The reciprocal -/

/-- `limbs_used` of used limbs counts each of them. -/
theorem usedAt_trimmed (limbs : List (BitVec 32)) (h : Trimmed limbs) : usedAt limbs limbs.length = limbs.length := by
  cases e : limbs.length with
  | zero => rfl
  | succ n =>
    have := h (by omega)
    rw [e, Nat.add_sub_cancel] at this
    simp only [usedAt]
    exact ite_eq_right_of_eq_false _ _ (eq_false this)

/-- A drop from used limbs keeps a top limb that is not 0. -/
theorem trimmed_drop (limbs : List (BitVec 32)) (h : Trimmed limbs) (k : Nat) (hk : k < limbs.length) :
    Trimmed (limbs.drop k) := by
  intro _
  have g : (limbs.drop k).getD ((limbs.drop k).length - 1) 0 = limbs.getD (limbs.length - 1) 0 := by
    simp only [List.getD_eq_getElem?_getD, List.getElem?_drop, List.length_drop]
    congr 2
    omega
  rw [g]
  exact h (by omega)

/-- `limbs_reciprocal`: `2 ^ (32 * t)` over the `n` used limbs of `d`, in `t - n + 2` limbs. At a precision
`t - n` or an `n` of 32 or less, long division gives it. Otherwise the reciprocal of the top limbs of `d` to half the
precision, shifted up, is the guess for one Newton step and the exact pass. `met` tells if the pool meets a take of
that many words, and the call gives `none` where it does not. -/
def reciprocal (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) (met : Nat → Bool)
    (d : List (BitVec 32)) (t : Nat) : Option (List (BitVec 32)) :=
  if t - d.length ≤ 32 ∨ d.length ≤ 32 then
    if met ((t + 1) + (t + 2) + d.length + (t + d.length + 2)) = true then some (knuth (basePower t) d).1 else none
  else if met (5 * (t + (t - d.length) + 8) + (t - d.length + 2)) = true then
    match reciprocal product met (d.drop (d.length - min d.length ((t - d.length) - (t - d.length) / 2 + 2)))
        (min d.length ((t - d.length) - (t - d.length) / 2 + 2) + ((t - d.length) - (t - d.length) / 2)) with
    | none => none
    | some inner =>
      some (exactPass product d t (newtonStep product d t (List.replicate ((t - d.length) / 2) 0#32 ++ inner)))
  else none
termination_by t - d.length
decreasing_by
  simp only [List.length_drop]
  omega

/-- Where `limbs_reciprocal` gives limbs, they are `2 ^ (32 * t)` over `d` in `t - n + 2` limbs. -/
theorem reciprocal_spec (bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (hp : Exactly bound product) (met : Nat → Bool) :
    ∀ m (d : List (BitVec 32)) (t : Nat), t - d.length = m → Trimmed d → 1 ≤ d.length → d.length ≤ t →
      t + 2 < bound → ∀ x, reciprocal product met d t = some x →
      value x = 2 ^ (32 * t) / value d ∧ x.length = t - d.length + 2 := by
  intro m
  induction m using Nat.strongRecOn with
  | ind m ih =>
    intro d t hm hd h1 ht hb x hx
    rw [reciprocal] at hx
    split at hx
    · split at hx
      · obtain rfl := Option.some.inj hx
        obtain ⟨b1, -⟩ := trimmed_bounds d hd h1
        have k := knuth_spec (basePower t) d h1 (hd (by omega))
        obtain ⟨bp1, bp2, bp3⟩ := basePower_facts t
        rw [bp1] at k
        rw [usedAt_trimmed _ bp3, bp2] at k
        exact ⟨k.1, by rw [k.2.2.2 (by omega)]; omega⟩
      · nomatch hx
    · split at hx
      · split at hx
        · nomatch hx
        · rename_i inner hi
          obtain rfl := Option.some.inj hx
          have dl : (d.drop (d.length - min d.length ((t - d.length) - (t - d.length) / 2 + 2))).length =
              min d.length ((t - d.length) - (t - d.length) / 2 + 2) := by
            simp only [List.length_drop]
            omega
          obtain ⟨i1, i2⟩ := ih _ (by omega) _ _ rfl (trimmed_drop d hd _ (by omega)) (by rw [dl]; omega)
            (by rw [dl]; omega) (by omega) inner hi
          rw [dl] at i2
          have gl : (List.replicate ((t - d.length) / 2) 0#32 ++ inner).length = t - d.length + 2 := by
            simp only [List.length_append, List.length_replicate, i2]
            omega
          obtain ⟨e1, e2⟩ := exactPass_spec bound product hp d t
            (newtonStep product d t (List.replicate ((t - d.length) / 2) 0#32 ++ inner)) hd h1 ht
            (by rw [newtonStep_length, gl]) hb
          exact ⟨e1, by rw [e2, newtonStep_length, gl]⟩
      · nomatch hx

/-! ## Division by the reciprocal -/

/-- The limbs above the first `k` hold the integer over `2 ^ (32 * k)`. -/
theorem value_drop (limbs : List (BitVec 32)) (k : Nat) : value (limbs.drop k) = value limbs / 2 ^ (32 * k) := by
  have pos := Nat.two_pow_pos (32 * k)
  by_cases h : k ≤ limbs.length
  · have c := value_cut limbs k h
    have lt := value_lt (limbs.take k)
    rw [List.length_take, Nat.min_eq_left h] at lt
    rw [c, Nat.add_mul_div_left _ _ pos, Nat.div_eq_of_lt lt, Nat.zero_add]
  · rw [List.drop_of_length_le (by omega)]
    have lt : value limbs < 2 ^ (32 * k) :=
      Nat.lt_of_lt_of_le (value_lt limbs) (Nat.pow_le_pow_right (by decide) (by omega))
    rw [Nat.div_eq_of_lt lt]
    rfl

/-- The estimate `top x / 2 ^ (32 * u)` with `x` the reciprocal `2 ^ (32 * u) / d` is at most the quotient. -/
theorem estimate_le (top d u : Nat) (hd : 0 < d) : top * (2 ^ (32 * u) / d) / 2 ^ (32 * u) ≤ top / d := by
  have hB := Nat.two_pow_pos (32 * u)
  generalize 2 ^ (32 * u) = B at hB ⊢
  have h1 := Nat.div_mul_le_self (top * (B / d)) B
  have h2 := Nat.div_mul_le_self B d
  apply (Nat.le_div_iff_mul_le hd).mpr
  apply Nat.le_of_mul_le_mul_right _ hB
  calc top * (B / d) / B * d * B = top * (B / d) / B * B * d := by rw [Nat.mul_right_comm]
    _ ≤ top * (B / d) * d := Nat.mul_le_mul_right _ h1
    _ = top * (B / d * d) := by rw [Nat.mul_assoc]
    _ ≤ top * B := Nat.mul_le_mul_left _ h2

/-- A top of `u` limbs over a divisor of `n` limbs fits `u - n + 1` limbs. -/
theorem quotient_lt (top d u n : Nat) (h1 : 1 ≤ n) (hn : n ≤ u) (ht : top < 2 ^ (32 * u))
    (hd : 2 ^ (32 * (n - 1)) ≤ d) : top / d < 2 ^ (32 * (u - n + 1)) := by
  have pos : 0 < d := Nat.lt_of_lt_of_le (Nat.two_pow_pos _) hd
  apply (Nat.div_lt_iff_lt_mul pos).mpr
  have e : 2 ^ (32 * u) = 2 ^ (32 * (u - n + 1)) * 2 ^ (32 * (n - 1)) := by
    rw [← Nat.pow_add, show 32 * (u - n + 1) + 32 * (n - 1) = 32 * u by omega]
  have m := Nat.mul_le_mul_left (2 ^ (32 * (u - n + 1))) hd
  omega

/-- The estimate of `limbs_divide_newton`: the product of the used limbs of the top and the reciprocal, taken down by
`used` limbs. -/
def newtonEstimate (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) (top : List (BitVec 32))
    (used : Nat) (recip : List (BitVec 32)) : List (BitVec 32) :=
  (trim (product (top.take used) (trim recip))).drop used

/-- The product of the estimate and the divisor, as used limbs. An empty estimate gives no limbs. -/
def newtonBack (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (estimate bottom : List (BitVec 32)) : List (BitVec 32) :=
  if estimate.length = 0 then [] else trim (product estimate bottom)

/-- The end of `limbs_divide_newton`: the remainder `top - q d` from the estimate, then up while it is at least `d`.
It gives the `used - n + 1` limbs of the quotient and the remainder in `n` limbs. -/
def newtonSettle (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) (top bottom : List (BitVec 32))
    (used : Nat) (recip : List (BitVec 32)) : List (BitVec 32) × List (BitVec 32) :=
  let estimate := newtonEstimate product top used recip
  let out := upLoop bottom (2 ^ (32 * used))
    (estimate ++ List.replicate (used - bottom.length + 2 - estimate.length) 0#32)
    (trim (deduct (top.take used) (newtonBack product estimate bottom)).1)
  (out.1.take (used - bottom.length + 1), out.2 ++ List.replicate (bottom.length - out.2.length) 0#32)

/-- `limbs_divide_newton`: a top below the divisor is the remainder. Otherwise the reciprocal to the limbs of the top
gives the estimate, and the remainder settles it. `met` tells if the pool meets a take of that many words, and the
call gives `none` where it does not. -/
def newtonDivide (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) (met : Nat → Bool)
    (top bottom : List (BitVec 32)) : Option (List (BitVec 32) × List (BitVec 32)) :=
  if compareUsed top (usedAt top top.length) bottom bottom.length < 0 then
    some (List.replicate (usedAt top top.length + 1 - bottom.length) 0#32,
      top.take (usedAt top top.length) ++ List.replicate (bottom.length - usedAt top top.length) 0#32)
  else if met ((usedAt top top.length - bottom.length + 2) + 2 * (2 * usedAt top top.length + 8)) = true then
    match reciprocal product met bottom (usedAt top top.length) with
    | none => none
    | some recip => some (newtonSettle product top bottom (usedAt top top.length) recip)
  else none

/-- The estimate is the product over `2 ^ (32 * used)`, in at most `used - n + 2` limbs. -/
theorem newtonEstimate_facts (bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (hp : Exactly bound product) (top : List (BitVec 32)) (used n : Nat) (recip : List (BitVec 32))
    (hu : used ≤ top.length) (hl : recip.length = used - n + 2) (hb : used + (used - n + 2) < bound) :
    value (newtonEstimate product top used recip) =
        value (top.take used) * value recip / 2 ^ (32 * used) ∧
      (newtonEstimate product top used recip).length ≤ used - n + 2 := by
  obtain ⟨r1, -, r3⟩ := trim_facts recip
  have tl : (top.take used).length = used := by
    rw [List.length_take]
    omega
  obtain ⟨p1, p2⟩ := hp (top.take used) (trim recip) (by omega)
  obtain ⟨s1, -, s3⟩ := trim_facts (product (top.take used) (trim recip))
  unfold newtonEstimate
  refine ⟨by rw [value_drop, s1, p2, r1], ?_⟩
  rw [List.length_drop]
  omega

/-- The product of the estimate and the divisor holds their product, as used limbs. -/
theorem newtonBack_facts (bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (hp : Exactly bound product) (estimate bottom : List (BitVec 32)) (hb : estimate.length + bottom.length < bound) :
    value (newtonBack product estimate bottom) = value estimate * value bottom ∧
      Trimmed (newtonBack product estimate bottom) := by
  unfold newtonBack
  by_cases e : estimate.length = 0
  · rw [ite_eq_left_of_eq_true _ _ (eq_true e), List.eq_nil_of_length_eq_zero e]
    exact ⟨by simp [value], fun h => absurd h (by simp)⟩
  · rw [ite_eq_right_of_eq_false _ _ (eq_false e)]
    obtain ⟨t1, t2, -⟩ := trim_facts (product estimate bottom)
    exact ⟨by rw [t1, (hp estimate bottom hb).2], t2⟩

/-- From the reciprocal to `used` limbs, the end of `limbs_divide_newton` gives the quotient in `used - n + 1` limbs
and the remainder in `n` limbs. -/
theorem newtonSettle_spec (bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (hp : Exactly bound product) (top bottom : List (BitVec 32)) (used : Nat) (recip : List (BitVec 32))
    (hd : Trimmed bottom) (h1 : 1 ≤ bottom.length) (hu : used ≤ top.length)
    (ht : value (top.take used) = value top) (hn : bottom.length ≤ used)
    (hr : value recip = 2 ^ (32 * used) / value bottom) (hl : recip.length = used - bottom.length + 2)
    (hb : 2 * used + 2 < bound) :
    value (newtonSettle product top bottom used recip).1 = value top / value bottom ∧
      value (newtonSettle product top bottom used recip).2 = value top % value bottom ∧
      (newtonSettle product top bottom used recip).2.length = bottom.length ∧
      (newtonSettle product top bottom used recip).1.length = used + 1 - bottom.length := by
  obtain ⟨b1, b2⟩ := trimmed_bounds bottom hd h1
  have pos : 0 < value bottom := Nat.lt_of_lt_of_le (Nat.two_pow_pos _) b1
  have tl : (top.take used).length = used := by
    rw [List.length_take]
    omega
  have tlt : value top < 2 ^ (32 * used) := by
    have := value_lt (top.take used)
    rw [tl, ht] at this
    exact this
  obtain ⟨e1, e2⟩ := newtonEstimate_facts bound product hp top used bottom.length recip hu hl (by omega)
  rw [hr, ht] at e1
  have eq := estimate_le (value top) (value bottom) used pos
  rw [← e1] at eq
  unfold newtonSettle
  dsimp only
  generalize newtonEstimate product top used recip = estimate at e1 e2 eq ⊢
  obtain ⟨k1, k2⟩ := newtonBack_facts bound product hp estimate bottom (by omega)
  generalize newtonBack product estimate bottom = back at k1 k2 ⊢
  have dle : value estimate * value bottom ≤ value top :=
    Nat.le_trans (Nat.mul_le_mul_right _ eq) (Nat.div_mul_le_self _ _)
  have bl : back.length ≤ (top.take used).length := by
    rw [tl]
    exact (trimmed_lt back k2 used).mp (by omega)
  obtain ⟨d1, -⟩ := deduct_exact (top.take used) back bl (by rw [k1, ht]; exact dle)
  rw [ht, k1] at d1
  obtain ⟨m1, m2, -⟩ := trim_facts (deduct (top.take used) back).1
  rw [d1] at m1
  generalize trim (deduct (top.take used) back).1 = rem at m1 m2 ⊢
  have gv : value (estimate ++ List.replicate (used - bottom.length + 2 - estimate.length) 0#32) = value estimate := by
    rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero]
  have gl : (estimate ++ List.replicate (used - bottom.length + 2 - estimate.length) 0#32).length =
      used - bottom.length + 2 := by
    simp only [List.length_append, List.length_replicate]
    omega
  have ql := quotient_lt (value top) (value bottom) used bottom.length h1 hn tlt b1
  have U := upLoop_spec bottom hd pos (value top) (2 ^ (32 * used))
    (estimate ++ List.replicate (used - bottom.length + 2 - estimate.length) 0#32) rem m2
    (by rw [m1, gv, Nat.mul_comm (value bottom)]; omega)
    (Nat.lt_of_le_of_lt (Nat.div_le_self _ _) (by omega))
    (by rw [gl]; exact Nat.lt_of_lt_of_le ql (Nat.pow_le_pow_right (by decide) (by omega))) (by rw [gl]; omega)
  obtain ⟨r1, r2, r3, r4⟩ := U
  generalize upLoop bottom (2 ^ (32 * used))
    (estimate ++ List.replicate (used - bottom.length + 2 - estimate.length) 0#32) rem = out at r1 r2 r3 r4 ⊢
  rw [gl] at r4
  obtain ⟨q1, q2⟩ := div_mod_of (value top) (value bottom) (value out.1) (value out.2) pos r2
    (by rw [Nat.mul_comm, Nat.add_comm]; exact r1)
  have rl : out.2.length ≤ bottom.length := (trimmed_lt out.2 r3 bottom.length).mp (by omega)
  refine ⟨?_, ?_, ?_, ?_⟩
  · rw [value_take_small out.1 _ (by omega) (by rw [← q1]; exact ql), q1]
  · rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero, q2]
  · simp only [List.length_append, List.length_replicate]
    omega
  · rw [List.length_take]
    omega

/-- Where `limbs_divide_newton` gives limbs, they are the quotient and the remainder. The remainder has `n` limbs,
and the quotient has `used - n + 1` where the top has `n` used limbs or more. -/
theorem newtonDivide_spec (bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (hp : Exactly bound product) (met : Nat → Bool) (top bottom : List (BitVec 32)) (hd : Trimmed bottom)
    (h1 : 1 ≤ bottom.length) (hb : 2 * top.length + 2 < bound) (q r : List (BitVec 32))
    (h : newtonDivide product met top bottom = some (q, r)) :
    value q = value top / value bottom ∧ value r = value top % value bottom ∧ r.length = bottom.length ∧
      (bottom.length ≤ usedAt top top.length → q.length = usedAt top top.length + 1 - bottom.length) := by
  obtain ⟨u1, u2, u3⟩ := used_facts top top.length (Nat.le_refl _)
  rw [List.take_of_length_le (Nat.le_refl _)] at u2
  obtain ⟨tv, tt, -⟩ := trim_facts top
  have tl : (top.take (usedAt top top.length)).length = usedAt top top.length := by
    rw [List.length_take]
    omega
  obtain ⟨b1, b2⟩ := trimmed_bounds bottom hd h1
  have pos : 0 < value bottom := Nat.lt_of_lt_of_le (Nat.two_pow_pos _) b1
  have cmp := compareUsed_spec top bottom (usedAt top top.length) bottom.length u1 (Nat.le_refl _) u3
    (fun _ => hd (by omega))
  rw [List.take_of_length_le (Nat.le_refl _), ← u2] at cmp
  unfold newtonDivide at h
  rw [cmp] at h
  by_cases c : value top < value bottom
  · have oc : order (value top) (value bottom) < 0 := by
      unfold order
      simp [c]
    rw [ite_eq_left_of_eq_true _ _ (eq_true oc)] at h
    obtain ⟨rfl, rfl⟩ := Prod.mk.inj (Option.some.inj h)
    have ul : usedAt top top.length ≤ bottom.length := by
      have := (trimmed_lt (trim top) tt bottom.length).mp (by rw [tv]; omega)
      unfold trim at this
      omega
    refine ⟨by rw [value_replicate, Nat.div_eq_of_lt c], ?_, ?_, fun _ => by simp only [List.length_replicate]⟩
    · rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero, Nat.mod_eq_of_lt c, ← u2]
    · simp only [List.length_append, List.length_replicate, tl]
      omega
  · have oc : ¬ order (value top) (value bottom) < 0 := by
      unfold order
      simp [c]
      split <;> omega
    rw [ite_eq_right_of_eq_false _ _ (eq_false oc)] at h
    have hn : bottom.length ≤ usedAt top top.length := by
      have := (trimmed_lt bottom hd (usedAt top top.length)).mp (by
        have := value_lt (top.take (usedAt top top.length))
        rw [tl, ← u2] at this
        omega)
      exact this
    split at h
    · split at h
      · nomatch h
      · rename_i recip hrec
        obtain ⟨x1, x2⟩ := reciprocal_spec bound product hp met _ bottom (usedAt top top.length) rfl hd h1 hn
          (by omega) recip hrec
        have s := newtonSettle_spec bound product hp top bottom (usedAt top top.length) recip hd h1 u1 u2.symm hn
          x1 x2 (by omega)
        rw [Option.some.inj h] at s
        exact ⟨s.1, s.2.1, s.2.2.1, fun _ => s.2.2.2⟩
    · nomatch h

/-! ## The ladder product -/

/-- `limbs_ladder_product`: the rungs of the product without the transform alone. Long multiplication is the last
rung, and it always gives the product. -/
def ladderProduct (transformLimbs : Nat) (transform : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32)))
    (threshold fuel : Nat) (met : Bool) (left right : List (BitVec 32)) : List (BitVec 32) :=
  (rungs false transformLimbs transform (ladder threshold fuel met) left right).getD (longProduct left right)

/-- With a transform that gives each product, `limbs_ladder_product` gives each product. -/
theorem ladderProduct_exactly (bound : Nat) (hb : bound ≤ 2 ^ 64) (transformLimbs : Nat)
    (transform : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32))) (ht : Gives bound transform)
    (threshold : Nat) (h4 : 4 ≤ threshold) (fuel : Nat) (met : Bool) :
    Exactly bound (ladderProduct transformLimbs transform threshold fuel met) := by
  intro left right hs
  have g := rungs_gives bound hb false transformLimbs transform _ ht (ladder_gives bound hb threshold h4 fuel met)
  have sm := rungs_some false transformLimbs transform (ladder threshold fuel met) (Or.inl rfl) left right
  unfold ladderProduct
  cases e : rungs false transformLimbs transform (ladder threshold fuel met) left right with
  | none =>
    rw [e] at sm
    cases sm
  | some p => exact g left right p hs e

/-! ## The full-width division -/

/-- The long division of `magnitude_divide_by` on two magnitudes of `width` limbs. A top with fewer used limbs than
the divisor is the remainder. -/
def longDivide (width : Nat) (top bottom : List (BitVec 32)) : List (BitVec 32) × List (BitVec 32) :=
  if usedAt top width < usedAt bottom width then
    (List.replicate width 0#32, top.take (usedAt top width) ++ List.replicate (width - usedAt top width) 0#32)
  else
    ((knuth top (bottom.take (usedAt bottom width))).1 ++
        List.replicate (width - (knuth top (bottom.take (usedAt bottom width))).1.length) 0#32,
      (knuth top (bottom.take (usedAt bottom width))).2 ++
        List.replicate (width - (knuth top (bottom.take (usedAt bottom width))).2.length) 0#32)

/-- `magnitude_divide_by`: the Newton division where the caller asks for it, or where the divisor and the quotient
both reach `newtonLimbs` limbs. `fullMet` tells if the pool meets the take of the whole quotient. The long division
comes where the top is below the divisor in used limbs, and where the Newton division gives nothing. -/
def magnitudeDivide (width : Nat) (newtonOnly : Bool) (newtonLimbs : Nat) (fullMet : Bool)
    (newton : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32) × List (BitVec 32)))
    (top bottom : List (BitVec 32)) : List (BitVec 32) × List (BitVec 32) :=
  if usedAt bottom width ≤ usedAt top width ∧ (newtonOnly = true ∨ (newtonLimbs ≤ usedAt bottom width ∧
      newtonLimbs ≤ usedAt top width - usedAt bottom width + 1)) ∧ fullMet = true then
    match newton top (bottom.take (usedAt bottom width)) with
    | some out =>
      (out.1.take (min (usedAt top width - usedAt bottom width + 1) width) ++
          List.replicate (width - min (usedAt top width - usedAt bottom width + 1) width) 0#32,
        out.2 ++ List.replicate (width - out.2.length) 0#32)
    | none => longDivide width top bottom
  else longDivide width top bottom

/-- The used limbs of a divisor above 0 at the width: as many as `limbs_used` counts, the whole integer, and a top
limb that is not 0. -/
theorem divisor_facts (width : Nat) (bottom : List (BitVec 32)) (hl : bottom.length = width) (hv : 0 < value bottom) :
    Trimmed (bottom.take (usedAt bottom width)) ∧ value (bottom.take (usedAt bottom width)) = value bottom ∧
      (bottom.take (usedAt bottom width)).length = usedAt bottom width ∧ 1 ≤ usedAt bottom width ∧
      usedAt bottom width ≤ width ∧ 2 ^ (32 * (usedAt bottom width - 1)) ≤ value bottom := by
  obtain ⟨p1, p2, p3, p4, p5⟩ := used_bounds bottom width hl hv
  have t := (trim_facts bottom).2.1
  unfold trim at t
  rw [hl] at t
  exact ⟨t, p3, p4, p1, p2, p5⟩

/-- The long division of `magnitude_divide_by` gives the quotient and the remainder in `width` limbs each. -/
theorem longDivide_spec (width : Nat) (top bottom : List (BitVec 32)) (htl : top.length = width)
    (hbl : bottom.length = width) (hv : 0 < value bottom) :
    value (longDivide width top bottom).1 = value top / value bottom ∧
      value (longDivide width top bottom).2 = value top % value bottom ∧
      (longDivide width top bottom).1.length = width ∧ (longDivide width top bottom).2.length = width := by
  obtain ⟨bt, bv, bl, b1, bw, bp⟩ := divisor_facts width bottom hbl hv
  obtain ⟨tu1, tu2, -⟩ := used_facts top width (by omega)
  rw [List.take_of_length_le (by omega)] at tu2
  have ttl : (top.take (usedAt top width)).length = usedAt top width := by
    rw [List.length_take]
    omega
  have tlt : value top < 2 ^ (32 * usedAt top width) := by
    have := value_lt (top.take (usedAt top width))
    rw [ttl, ← tu2] at this
    exact this
  unfold longDivide
  by_cases c : usedAt top width < usedAt bottom width
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
    have lt : value top < value bottom :=
      Nat.lt_of_lt_of_le tlt (Nat.le_trans (Nat.pow_le_pow_right (by decide) (by omega)) bp)
    refine ⟨by rw [value_replicate, Nat.div_eq_of_lt lt], ?_, by rw [List.length_replicate], ?_⟩
    · rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero, Nat.mod_eq_of_lt lt, ← tu2]
    · simp only [List.length_append, List.length_replicate, ttl]
      omega
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
    have k := knuth_spec top (bottom.take (usedAt bottom width)) (by omega) (bt (by omega))
    rw [bv, bl, htl] at k
    obtain ⟨k1, k2, k3, k4⟩ := k
    have kl := k4 (by omega)
    refine ⟨?_, ?_, ?_, ?_⟩
    · rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero, k1]
    · rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero, k2]
    · simp only [List.length_append, List.length_replicate, kl]
      omega
    · simp only [List.length_append, List.length_replicate, k3]
      omega

/-- `magnitude_divide_by` with the Newton division of a product that gives each product. It gives the quotient and
the remainder in `width` limbs each, on each path. -/
theorem magnitudeDivide_spec (width bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (hp : Exactly bound product) (hb : 2 * width + 2 < bound) (newtonOnly : Bool) (newtonLimbs : Nat)
    (fullMet : Bool) (met : Nat → Bool) (top bottom : List (BitVec 32)) (htl : top.length = width)
    (hbl : bottom.length = width) (hv : 0 < value bottom) :
    value (magnitudeDivide width newtonOnly newtonLimbs fullMet (newtonDivide product met) top bottom).1 =
        value top / value bottom ∧
      value (magnitudeDivide width newtonOnly newtonLimbs fullMet (newtonDivide product met) top bottom).2 =
        value top % value bottom ∧
      (magnitudeDivide width newtonOnly newtonLimbs fullMet (newtonDivide product met) top bottom).1.length =
        width ∧
      (magnitudeDivide width newtonOnly newtonLimbs fullMet (newtonDivide product met) top bottom).2.length =
        width := by
  have L := longDivide_spec width top bottom htl hbl hv
  obtain ⟨bt, bv, bl, b1, bw, -⟩ := divisor_facts width bottom hbl hv
  unfold magnitudeDivide
  split
  · rename_i hc
    split
    · rename_i out hrec
      obtain ⟨n1, n2, n3, n4⟩ := newtonDivide_spec bound product hp met top (bottom.take (usedAt bottom width)) bt
        (by omega) (by omega) out.1 out.2 (by rw [hrec])
      rw [bv] at n1 n2
      rw [bl] at n3 n4
      rw [htl] at n4
      have ql := n4 hc.1
      have tw := (used_facts top width (by omega)).1
      have m : min (usedAt top width - usedAt bottom width + 1) width = out.1.length := by omega
      refine ⟨?_, ?_, ?_, ?_⟩
      · rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero, m, List.take_of_length_le (Nat.le_refl _), n1]
      · rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero, n2]
      · simp only [List.length_append, List.length_replicate, List.length_take]
        omega
      · simp only [List.length_append, List.length_replicate, n3]
        omega
    · exact L
  · exact L

/-- `limbs_ladder_divide` on two lists of limbs. A divisor of no used limbs gives `none`. A top with fewer used limbs
than the divisor is the remainder, with a quotient of one limb 0. The Newton division comes where the divisor and the
quotient both reach `newtonLimbs` limbs. Long division comes otherwise, or where the Newton division gives nothing.
`workMet` tells if the pool meets the work of the long division. -/
def ladderDivide (newtonLimbs : Nat) (workMet : Bool)
    (newton : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32) × List (BitVec 32)))
    (top bottom : List (BitVec 32)) : Option (List (BitVec 32) × List (BitVec 32)) :=
  if usedAt bottom bottom.length = 0 then none
  else if usedAt top top.length < usedAt bottom bottom.length then
    some ([0#32], top.take (usedAt top top.length) ++
      List.replicate (usedAt bottom bottom.length - usedAt top top.length) 0#32)
  else
    match (if newtonLimbs ≤ usedAt bottom bottom.length ∧
        newtonLimbs ≤ usedAt top top.length - usedAt bottom bottom.length + 1 then
        newton top (trim bottom) else none) with
    | some out => some out
    | none => if workMet = true then some (knuth top (trim bottom)) else none

/-- Where `limbs_ladder_divide` gives limbs, the divisor is above 0, and they are the quotient and the remainder. The
count of limbs of the remainder is the used count of the divisor. -/
theorem ladderDivide_spec (bound : Nat) (product : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (hp : Exactly bound product) (met : Nat → Bool) (newtonLimbs : Nat) (workMet : Bool)
    (top bottom : List (BitVec 32)) (hb : 2 * top.length + 2 < bound) (q r : List (BitVec 32))
    (h : ladderDivide newtonLimbs workMet (newtonDivide product met) top bottom = some (q, r)) :
    0 < value bottom ∧ value q = value top / value bottom ∧ value r = value top % value bottom ∧
      r.length = usedAt bottom bottom.length := by
  obtain ⟨tv, tt, -⟩ := trim_facts bottom
  obtain ⟨u1, u2, u3⟩ := used_facts top top.length (Nat.le_refl _)
  rw [List.take_of_length_le (Nat.le_refl _)] at u2
  have ttl : (top.take (usedAt top top.length)).length = usedAt top top.length := by
    rw [List.length_take]
    omega
  have bl : (trim bottom).length = usedAt bottom bottom.length := by
    unfold trim
    rw [List.length_take]
    have := (used_facts bottom bottom.length (Nat.le_refl _)).1
    omega
  unfold ladderDivide at h
  by_cases z : usedAt bottom bottom.length = 0
  · rw [ite_eq_left_of_eq_true _ _ (eq_true z)] at h
    nomatch h
  rw [ite_eq_right_of_eq_false _ _ (eq_false z)] at h
  obtain ⟨b1, b2⟩ := trimmed_bounds (trim bottom) tt (by omega)
  rw [tv, bl] at b1
  have pos : 0 < value bottom := Nat.lt_of_lt_of_le (Nat.two_pow_pos _) b1
  refine ⟨pos, ?_⟩
  by_cases c : usedAt top top.length < usedAt bottom bottom.length
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c)] at h
    obtain ⟨rfl, rfl⟩ := Prod.mk.inj (Option.some.inj h)
    have tlt : value top < 2 ^ (32 * usedAt top top.length) := by
      have := value_lt (top.take (usedAt top top.length))
      rw [ttl, ← u2] at this
      exact this
    have lt : value top < value bottom :=
      Nat.lt_of_lt_of_le tlt (Nat.le_trans (Nat.pow_le_pow_right (by decide) (by omega)) b1)
    refine ⟨by rw [Nat.div_eq_of_lt lt]; rfl, ?_, ?_⟩
    · rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero, Nat.mod_eq_of_lt lt, ← u2]
    · simp only [List.length_append, List.length_replicate, ttl]
      omega
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c)] at h
    have kn : workMet = true → knuth top (trim bottom) = (q, r) →
        value q = value top / value bottom ∧ value r = value top % value bottom ∧
          r.length = usedAt bottom bottom.length := by
      intro _ e
      have k := knuth_spec top (trim bottom) (by omega) (tt (by omega))
      rw [e, tv, bl] at k
      exact ⟨k.1, k.2.1, k.2.2.1⟩
    split at h
    · rename_i out hrec
      split at hrec
      · have n := newtonDivide_spec bound product hp met top (trim bottom) tt (by omega) hb out.1 out.2
          (by rw [hrec])
        rw [Option.some.inj h, tv, bl] at n
        exact ⟨n.1, n.2.1, n.2.2.1⟩
      · nomatch hrec
    · split at h
      · rename_i w
        exact kn w (Option.some.inj h)
      · nomatch h

/-- Where the divisor is above 0 and the pool meets the work of the long division, `limbs_ladder_divide` gives
limbs. -/
theorem ladderDivide_some (newtonLimbs : Nat)
    (newton : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32) × List (BitVec 32)))
    (top bottom : List (BitVec 32)) (hv : 0 < value bottom) :
    (ladderDivide newtonLimbs true newton top bottom).isSome := by
  obtain ⟨tv, -, -⟩ := trim_facts bottom
  have nz : usedAt bottom bottom.length ≠ 0 := by
    intro z
    unfold trim at tv
    rw [z] at tv
    simp [value] at tv
    omega
  unfold ladderDivide
  rw [ite_eq_right_of_eq_false _ _ (eq_false nz)]
  split
  · rfl
  · split
    · rfl
    · simp

/-! ## The signed division -/

/-- A division of magnitudes: the quotient and the remainder of two magnitudes of `width` limbs, each in `width`
limbs. -/
def Divides (width : Nat) (divide : List (BitVec 32) → List (BitVec 32) → List (BitVec 32) × List (BitVec 32)) :
    Prop :=
  ∀ top bottom, top.length = width → bottom.length = width → 0 < value bottom →
    value (divide top bottom).1 = value top / value bottom ∧ value (divide top bottom).2 = value top % value bottom ∧
      (divide top bottom).1.length = width ∧ (divide top bottom).2.length = width

/-- `exact_divide_by`: `ORIOR_EXACT_BY_ZERO` on a divisor of sign 0, and `ORIOR_EXACT_WILL_NOT_FIT` where the pool
cannot meet the scratch. Otherwise the quotient takes the product of the two signs and the remainder the sign of the
numerator. The call reads the signs and divides the magnitudes before it writes an output. It gives the status, the
quotient and the remainder. -/
def divideBy (scratchMet : Bool)
    (divide : List (BitVec 32) → List (BitVec 32) → List (BitVec 32) × List (BitVec 32))
    (numerator divisor quotient remainder : Exact) : Status × Exact × Exact :=
  if divisor.sign = 0 then (.byZero, quotient, remainder)
  else if scratchMet = false then (.willNotFit, quotient, remainder)
  else (.ok, settle (divide numerator.limb divisor.limb).1 (numerator.sign * divisor.sign),
    settle (divide numerator.limb divisor.limb).2 numerator.sign)

/-- The quotient and the remainder of signed integers that round toward 0, from the magnitudes and the signs. -/
theorem tdiv_signs (sx sy : Int) (a b : Nat) (hx : sx = -1 ∨ sx = 1) (hy : sy = -1 ∨ sy = 1) :
    Int.tdiv (sx * (a : Int)) (sy * (b : Int)) = sx * sy * ((a / b : Nat) : Int) ∧
      Int.tmod (sx * (a : Int)) (sy * (b : Int)) = sx * ((a % b : Nat) : Int) := by
  rcases hx with rfl | rfl <;> rcases hy with rfl | rfl <;>
    simp [Int.neg_tdiv, Int.tdiv_neg, Int.neg_tmod, Int.tmod_neg] <;> rfl

/-- An outcome `ORIOR_EXACT_OK` of `exact_divide_by`: two `valid` integers, the quotient and the remainder of the two
integers, that round toward 0. -/
def Quotient (width : Nat) (numerator divisor : Exact) (out : Status × Exact × Exact) : Prop :=
  out.1 = .ok ∧ out.2.1.valid width ∧ out.2.1.int = Int.tdiv numerator.int divisor.int ∧ out.2.2.valid width ∧
    out.2.2.int = Int.tmod numerator.int divisor.int

/-- `exact_divide_by` with a division of magnitudes. A divisor of 0 gives `ORIOR_EXACT_BY_ZERO`, and a scratch that
the pool cannot meet gives `ORIOR_EXACT_WILL_NOT_FIT`. Both leave the outputs as they were. Otherwise the call gives
the quotient and the remainder. -/
theorem divideBy_spec (width : Nat) (scratchMet : Bool)
    (divide : List (BitVec 32) → List (BitVec 32) → List (BitVec 32) × List (BitVec 32)) (hd : Divides width divide)
    (x y quotient remainder : Exact) (hx : x.valid width) (hy : y.valid width) :
    (y.int = 0 → divideBy scratchMet divide x y quotient remainder = (.byZero, quotient, remainder)) ∧
      (y.int ≠ 0 → scratchMet = false →
        divideBy scratchMet divide x y quotient remainder = (.willNotFit, quotient, remainder)) ∧
      (y.int ≠ 0 → scratchMet = true → Quotient width x y (divideBy scratchMet divide x y quotient remainder)) := by
  have zy : y.int = 0 ↔ y.sign = 0 := by
    unfold Exact.int
    rcases valid_cases width y hy with ⟨s, v⟩ | ⟨s, v⟩ | ⟨s, v⟩ <;> simp [s] <;> omega
  unfold divideBy
  refine ⟨fun z => by rw [ite_eq_left_of_eq_true _ _ (eq_true (zy.mp z))], fun z m => ?_, fun z m => ?_⟩
  · rw [ite_eq_right_of_eq_false _ _ (eq_false (mt zy.mpr z)), m]
    rfl
  · rw [ite_eq_right_of_eq_false _ _ (eq_false (mt zy.mpr z)), m]
    simp only [Bool.true_eq_false, ↓reduceIte]
    have sy : y.sign = -1 ∨ y.sign = 1 := by
      rcases valid_cases width y hy with ⟨s, v⟩ | ⟨s, v⟩ | ⟨s, v⟩
      · exact Or.inl s
      · exact absurd (zy.mpr s) z
      · exact Or.inr s
    have vy : 0 < value y.limb := by
      rcases valid_cases width y hy with ⟨s, v⟩ | ⟨s, v⟩ | ⟨s, v⟩
      · exact v
      · exact absurd (zy.mpr s) z
      · exact v
    obtain ⟨d1, d2, d3, d4⟩ := hd x.limb y.limb hx.1 hy.1 vy
    rw [settle_eq, settle_eq]
    unfold Quotient
    dsimp only
    by_cases s0 : x.sign = 0
    · have v : value x.limb = 0 := hx.2.2.mp s0
      have q0 : value (divide x.limb y.limb).1 = 0 := by rw [d1, v, Nat.zero_div]
      have r0 : value (divide x.limb y.limb).2 = 0 := by rw [d2, v, Nat.zero_mod]
      refine ⟨rfl, ⟨d3, ?_, ?_⟩, ?_, ⟨d4, ?_, ?_⟩, ?_⟩ <;> simp [q0, r0, Exact.int, s0]
    · have sx : x.sign = -1 ∨ x.sign = 1 := by
        rcases hx.2.1 with h | h | h
        · exact Or.inl h
        · exact absurd h s0
        · exact Or.inr h
      have sxy : x.sign * y.sign = -1 ∨ x.sign * y.sign = 1 := by
        rcases sx with h | h <;> rcases sy with g | g <;> simp [h, g]
      obtain ⟨p1, p2, p3⟩ := settle_parts (divide x.limb y.limb).1 _ sxy
      obtain ⟨t1, t2, t3⟩ := settle_parts (divide x.limb y.limb).2 _ sx
      obtain ⟨e1, e2⟩ := tdiv_signs x.sign y.sign (value x.limb) (value y.limb) sx sy
      refine ⟨rfl, ⟨d3, p1, p2⟩, ?_, ⟨d4, t1, t2⟩, ?_⟩
      · unfold Exact.int
        dsimp only
        rw [p3, d1, e1]
      · unfold Exact.int
        dsimp only
        rw [t3, d2, e2]

/-- The outcomes that `exact_divide_by` allows. A divisor of 0 gives `ORIOR_EXACT_BY_ZERO`, and a scratch that the
pool cannot meet gives `ORIOR_EXACT_WILL_NOT_FIT`. Both leave the outputs as they were. Otherwise the call gives the
quotient and the remainder. -/
def Answers (width : Nat) (scratchMet : Bool) (x y quotient remainder : Exact) (out : Status × Exact × Exact) :
    Prop :=
  (y.int = 0 → out = (.byZero, quotient, remainder)) ∧
    (y.int ≠ 0 → scratchMet = false → out = (.willNotFit, quotient, remainder)) ∧
    (y.int ≠ 0 → scratchMet = true → Quotient width x y out)

/-- `orior_exact_divide` and `orior_exact_divide_newton`, the first with `newtonOnly` false and the second with it
true. `limbs_ladder_product` has the transform of `transform_product`. Each call gives the outcomes that
`exact_divide_by` allows, whatever the pool meets. The width keeps the products below `2 ^ 56` limbs. -/
theorem divide_spec (width : Nat) (hw : 2 * width + 3 ≤ 2 ^ 56) (scratchMet fullMet newtonOnly : Bool)
    (newtonLimbs : Nat) (met : Nat → Bool) (transformLimbs threshold fuel : Nat) (h4 : 4 ≤ threshold)
    (ladderMet : Bool) (ringMet : Nat → Nat → Bool) (ringFuel : Nat) (transformMet : Bool)
    (x y quotient remainder : Exact) (hx : x.valid width) (hy : y.valid width) :
    Answers width scratchMet x y quotient remainder
      (divideBy scratchMet (magnitudeDivide width newtonOnly newtonLimbs fullMet (newtonDivide
        (ladderProduct transformLimbs
          (transformProduct (ringMultiply (ladder threshold fuel ladderMet) fermatDepth ringMet ringFuel)
            transformMet) threshold fuel ladderMet) met)) x y quotient remainder) :=
  divideBy_spec width scratchMet _
    (fun top bottom htl hbl hv => magnitudeDivide_spec width (2 * width + 3) _
      (ladderProduct_exactly (2 * width + 3) (Nat.le_trans hw (by decide)) transformLimbs _
        (gives_mono _ _ _ (transform_gives threshold h4 fuel ladderMet ringMet ringFuel transformMet) hw)
        threshold h4 fuel ladderMet)
      (by omega) newtonOnly newtonLimbs fullMet met top bottom htl hbl hv) x y quotient remainder hx hy

end ExactTypes.Divide
