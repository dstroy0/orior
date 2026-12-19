import ExactTypes.Karatsuba

/-!
# exact_types, the Fermat ring

The transform multiplies in the ring of the integers modulo `2 ^ n + 1`, with `n = 32 * limbs`. An element holds
`limbs + 1` limbs, and its integer runs from 0 up to `2 ^ n`. The top limb is 0, or 1 on `2 ^ n` alone. `2 ^ n` is
-1 in the ring.

- `Same`, `same_refl`, `same_symm`, `same_trans`, `same_add`, `same_sub`, `same_mul`, `same_of_eq`. Two integers that
  differ by a multiple of `2 ^ n + 1`.
- `InRing`, `value_top`, `value_take_mod`, `value_drop_div`, `value_append_zero`, `value_one`. An element of the ring,
  and its limbs.
- `borrowRun_wide`. The borrow run with a borrow in up to `2 ^ 32`.
- `settle_spec`. `fermat_settle` folds the top limb back in, since `2 ^ n` is -1.
- `ringAdd_spec`. `fermat_add` gives the sum in the ring.
- `mod_mul_low`, `mend_value`. `fermat_mend` adds `2 ^ n + 1` modulo the limbs.
- `ringSubtract_spec`, `ringNegate_spec`. `fermat_subtract` and `fermat_negate` give the difference and the negative
  in the ring.
- `same_pow_n`, `same_square`, `same_cycle`. `2 ^ n` is -1, and a power of 2 repeats with the period `2 * n`.
- `orAt`, `shiftScratch`, `scratchWord`, `shiftScratch_getD`, `scratch_digit`, `scratch_value`. The loop of
  `fermat_shift` that puts `x * 2 ^ s` in the scratch.
- `fold_spec`, `ringShift_spec`. `fermat_shift` gives `x * 2 ^ shift` in the ring.
-/

namespace ExactTypes.Fermat

open ExactTypes.Limbs ExactTypes.Integer ExactTypes.Shift ExactTypes.Product ExactTypes.Karatsuba

/-- Two integers are the same element of the ring of `limbs`: they differ by a multiple of `2 ^ (32 * limbs) + 1`. -/
def Same (limbs : Nat) (a b : Int) : Prop := ((2 ^ (32 * limbs) + 1 : Nat) : Int) ∣ a - b

/-- Each integer is the same as itself. -/
theorem same_refl (limbs : Nat) (a : Int) : Same limbs a a := by
  unfold Same
  rw [Int.sub_self]
  exact Int.dvd_zero _

/-- `Same` holds both ways. -/
theorem same_symm (limbs : Nat) (a b : Int) (h : Same limbs a b) : Same limbs b a := by
  unfold Same at *
  have e : b - a = 0 - (a - b) := by omega
  rw [e]
  exact Int.dvd_sub (Int.dvd_zero _) h

/-- `Same` passes along a chain. -/
theorem same_trans (limbs : Nat) (a b c : Int) (h1 : Same limbs a b) (h2 : Same limbs b c) : Same limbs a c := by
  unfold Same at *
  have e : a - c = (a - b) + (b - c) := by omega
  rw [e]
  exact Int.dvd_add h1 h2

/-- The sums of two pairs of the same elements are the same. -/
theorem same_add (limbs : Nat) (a b c d : Int) (h1 : Same limbs a b) (h2 : Same limbs c d) :
    Same limbs (a + c) (b + d) := by
  unfold Same at *
  have e : a + c - (b + d) = (a - b) + (c - d) := by omega
  rw [e]
  exact Int.dvd_add h1 h2

/-- The differences of two pairs of the same elements are the same. -/
theorem same_sub (limbs : Nat) (a b c d : Int) (h1 : Same limbs a b) (h2 : Same limbs c d) :
    Same limbs (a - c) (b - d) := by
  unfold Same at *
  have e : a - c - (b - d) = (a - b) - (c - d) := by omega
  rw [e]
  exact Int.dvd_sub h1 h2

/-- The products of the same elements by one integer are the same. -/
theorem same_mul (limbs : Nat) (a b c : Int) (h : Same limbs a b) : Same limbs (c * a) (c * b) := by
  unfold Same at *
  rw [← Int.mul_sub]
  exact Int.dvd_trans h (Int.dvd_mul_left c (a - b))

/-- An integer and the same integer plus a multiple of `2 ^ (32 * limbs) + 1` are the same. -/
theorem same_of_eq (limbs : Nat) (a b k : Int) (h : a = b + k * ((2 ^ (32 * limbs) + 1 : Nat) : Int)) :
    Same limbs a b := by
  unfold Same
  have e : a - b = k * ((2 ^ (32 * limbs) + 1 : Nat) : Int) := by omega
  rw [e]
  exact Int.dvd_mul_left _ _

/-- An element of the ring of `limbs`: `limbs + 1` limbs that hold an integer from 0 up to `2 ^ (32 * limbs)`. -/
def InRing (limbs : Nat) (x : List (BitVec 32)) : Prop := x.length = limbs + 1 ∧ value x ≤ 2 ^ (32 * limbs)

/-- `limbs + 1` limbs hold their first `limbs` limbs and their top limb times `2 ^ (32 * limbs)`. -/
theorem value_top (x : List (BitVec 32)) (limbs : Nat) (h : x.length = limbs + 1) :
    value x = value (x.take limbs) + 2 ^ (32 * limbs) * (x.getD limbs 0).toNat := by
  have e := value_take_succ x limbs (by omega)
  rw [List.take_of_length_le (by omega)] at e
  exact e

/-- The first `k` limbs hold the integer modulo `2 ^ (32 * k)`. -/
theorem value_take_mod (x : List (BitVec 32)) (k : Nat) (hk : k ≤ x.length) :
    value (x.take k) = value x % 2 ^ (32 * k) := by
  have c := value_cut x k hk
  have l := value_take_lt x k hk
  rw [c, Nat.add_mul_mod_self_left, Nat.mod_eq_of_lt l]

/-- The limbs from `k` up hold the integer divided by `2 ^ (32 * k)`. -/
theorem value_drop_div (x : List (BitVec 32)) (k : Nat) (hk : k ≤ x.length) :
    value (x.drop k) = value x / 2 ^ (32 * k) := by
  have c := value_cut x k hk
  have l := value_take_lt x k hk
  rw [c, Nat.add_mul_div_left _ _ (Nat.two_pow_pos _), Nat.div_eq_of_lt l, Nat.zero_add]

/-- A limb of 0 on top adds nothing. -/
theorem value_append_zero (x : List (BitVec 32)) : value (x ++ [0#32]) = value x := by
  rw [value_append]
  simp [value]

/-- The limb 1 holds 1. -/
theorem value_one : value [1#32] = 1 := by simp [value]

/-- The borrow run with a borrow in up to `2 ^ 32` keeps the count of limbs. The limbs and the borrow in are the limbs
before it and the borrow out times `2 ^ (32 * n)`. Over limbs that are not empty, the borrow out is 0 or 1. -/
theorem borrowRun_wide (limbs : List (BitVec 32)) (borrow : BitVec 64) (hb : borrow.toNat ≤ 2 ^ 32) :
    (borrowRun limbs borrow).1.length = limbs.length ∧
      value (borrowRun limbs borrow).1 + borrow.toNat =
        value limbs + 2 ^ (32 * limbs.length) * (borrowRun limbs borrow).2.toNat ∧
      (limbs ≠ [] → (borrowRun limbs borrow).2.toNat ≤ 1) := by
  cases limbs with
  | nil => simp [borrowRun, value]
  | cons limb limbs =>
    by_cases z : borrow = 0#64
    · subst z
      simp [borrowRun]
    · have hl := limb.isLt
      have bv : base.toNat = 2 ^ 32 := rfl
      have s1 : (base + limb.setWidth 64 - borrow).toNat = 2 ^ 32 + limb.toNat - borrow.toNat := by
        simp only [BitVec.toNat_sub, BitVec.toNat_add, BitVec.toNat_setWidth, bv]
        rw [two_64]
        rw [two_32] at *
        omega
      have s3 := low_limb (base + limb.setWidth 64 - borrow)
      generalize ht : base + limb.setWidth 64 - borrow = total at s1 s3
      have next : (if total < base then 1#64 else 0#64).toNat = if total.toNat < 2 ^ 32 then 1 else 0 := by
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
      obtain ⟨i1, i2, i3⟩ := borrowRun_value limbs (if total < base then 1#64 else 0#64) c1
      simp only [borrowRun, z, ↓reduceIte, ht]
      generalize borrowRun limbs (if total < base then 1#64 else 0#64) = rest at i1 i2 i3
      rw [next] at i3
      simp only [value, List.length_cons]
      rw [show 32 * (limbs.length + 1) = 32 + 32 * limbs.length by omega, Nat.pow_add, Nat.mul_assoc]
      generalize 2 ^ (32 * limbs.length) * rest.2.toNat = q at i3 ⊢
      rw [s3]
      rw [two_32] at *
      refine ⟨by omega, ?_, fun _ => i1⟩
      split at i3 <;> omega

/-- `fermat_settle`: the top limb goes to 0, and the borrow run takes it from the limbs below. Where the run borrows
out of the top, an add of 1 brings the integer back up, and its carry goes to the top limb. -/
def settleRing (limbs : Nat) (x : List (BitVec 32)) : List (BitVec 32) :=
  let run := borrowRun (x.take limbs) ((x.getD limbs 0).setWidth 64)
  if run.2 = 0#64 then run.1 ++ [0#32]
  else
    let one := accumulate run.1 [1#32]
    one.1 ++ [one.2.setWidth 32]

/-- Where the integer of the `limbs + 1` limbs is below `3 * 2 ^ n`, `fermat_settle` gives an element of the ring.
The element is the same as the integer. -/
theorem settle_spec (limbs : Nat) (hl : 1 ≤ limbs) (x : List (BitVec 32)) (hx : x.length = limbs + 1)
    (hv : value x < 3 * 2 ^ (32 * limbs)) :
    InRing limbs (settleRing limbs x) ∧ Same limbs (value (settleRing limbs x)) (value x) := by
  have np := Nat.two_pow_pos (32 * limbs)
  have vt := value_top x limbs hx
  have tl : (x.take limbs).length = limbs := by rw [List.length_take]; omega
  have lt := value_lt (x.take limbs)
  rw [tl] at lt
  unfold settleRing
  generalize x.getD limbs 0 = top at vt ⊢
  have t2 : top.toNat ≤ 2 := by
    apply Classical.byContradiction
    intro h
    have := Nat.mul_le_mul_left (2 ^ (32 * limbs)) (show 3 ≤ top.toNat by omega)
    omega
  have tw : (top.setWidth 64).toNat = top.toNat := by
    rw [BitVec.toNat_setWidth, Nat.mod_eq_of_lt (by have := top.isLt; rw [two_32] at this; rw [two_64]; omega)]
  obtain ⟨r1, r2, r3⟩ := borrowRun_wide (x.take limbs) (top.setWidth 64) (by rw [tw, two_32]; omega)
  have ne : x.take limbs ≠ [] := by
    intro e
    rw [e] at tl
    simp at tl
    omega
  have r4 := r3 ne
  simp only []
  generalize borrowRun (x.take limbs) (top.setWidth 64) = run at r1 r2 r4 ⊢
  rw [tl, tw] at r2
  have rl := value_lt run.1
  rw [r1, tl] at rl
  by_cases b0 : run.2 = 0#64
  · simp only [b0, ↓reduceIte]
    have z : run.2.toNat = 0 := by rw [b0]; rfl
    rw [z, Nat.mul_zero, Nat.add_zero] at r2
    rw [value_append_zero]
    refine ⟨⟨by simp [r1, tl], by rw [value_append_zero]; omega⟩, ?_⟩
    apply same_symm
    rcases (show top.toNat = 0 ∨ top.toNat = 1 ∨ top.toNat = 2 by omega) with e | e | e <;>
    · apply same_of_eq limbs _ _ (top.toNat : Int)
      rw [vt, e]
      rw [e] at r2
      generalize 2 ^ (32 * limbs) = n at *
      push_cast
      omega
  · simp only [b0, ↓reduceIte]
    have b1 : run.2.toNat = 1 := by
      have : run.2.toNat ≠ 0 := fun e => b0 (BitVec.eq_of_toNat_eq (by rw [e]; rfl))
      omega
    rw [b1, Nat.mul_one] at r2
    obtain ⟨a1, a2, a3⟩ := accumulate_value run.1 [1#32] (by simp [r1, tl]; omega)
    rw [r1, tl, value_one] at a3
    rw [r1, tl] at a2
    have ve : value ((accumulate run.1 [1#32]).1 ++ [(accumulate run.1 [1#32]).2.setWidth 32]) =
        value run.1 + 1 := by
      rw [value_append, carry_limb _ a1, a2]
      exact a3
    rw [ve]
    have t1 : 1 ≤ top.toNat := by omega
    refine ⟨⟨by simp [a2], by omega⟩, ?_⟩
    apply same_symm
    rcases (show top.toNat = 1 ∨ top.toNat = 2 by omega) with e | e <;>
    · apply same_of_eq limbs _ _ ((top.toNat - 1 : Nat) : Int)
      rw [vt, e]
      rw [e] at r2
      generalize 2 ^ (32 * limbs) = n at *
      push_cast
      omega

/-- `fermat_add`: the add loop over the `limbs + 1` limbs, then `fermat_settle`. -/
def ringAdd (limbs : Nat) (left right : List (BitVec 32)) : List (BitVec 32) :=
  settleRing limbs (addChain left right 0#64).1

/-- `fermat_add` on two elements gives an element that is the same as their sum. -/
theorem ringAdd_spec (limbs : Nat) (hl : 1 ≤ limbs) (left right : List (BitVec 32)) (hL : InRing limbs left)
    (hR : InRing limbs right) :
    InRing limbs (ringAdd limbs left right) ∧
      Same limbs (value (ringAdd limbs left right)) (value left + value right) := by
  have np := Nat.two_pow_pos (32 * limbs)
  obtain ⟨c1, c2, c3⟩ := addChain_value left right 0#64 (by rw [hL.1, hR.1]) (by decide)
  rw [hL.1, show 32 * (limbs + 1) = 32 * limbs + 32 by omega, Nat.pow_add] at c3
  have z0 : (0#64).toNat = 0 := rfl
  rw [z0, Nat.add_zero] at c3
  have big : value left + value right < 2 ^ (32 * limbs) * 2 ^ 32 := by
    have := Nat.mul_le_mul_left (2 ^ (32 * limbs)) (show 3 ≤ 2 ^ 32 by decide)
    have := hL.2
    have := hR.2
    omega
  obtain ⟨_, cv⟩ := carry_zero _ _ _ _ c3 big
  have s := settle_spec limbs hl (addChain left right 0#64).1 (by rw [c2, hL.1]) (by have := hL.2; have := hR.2; omega)
  unfold ringAdd
  refine ⟨s.1, ?_⟩
  rw [cv] at s
  push_cast at s
  exact s.2

/-- An integer of the form `lo + N * a`, with `lo` below `N`, modulo `N * B`. -/
theorem mod_mul_low (lo a n b : Nat) (h : lo < n) : (lo + n * a) % (n * b) = lo + n * (a % b) := by
  rw [Nat.mod_mul, Nat.add_mul_mod_self_left, Nat.mod_eq_of_lt h, Nat.add_mul_div_left _ _ (by omega),
    Nat.div_eq_of_lt h, Nat.zero_add]

/-- `fermat_mend`: an add of 1 over the `limbs + 1` limbs, and then an add of 1 to the top limb. The carries out of
the top drop. -/
def mend (limbs : Nat) (x : List (BitVec 32)) : List (BitVec 32) :=
  let one := accumulate x [1#32]
  one.1.take limbs ++ [one.1.getD limbs 0 + 1#32]

/-- `fermat_mend` adds `2 ^ n + 1` modulo `2 ^ (n + 32)`, the bound of the `limbs + 1` limbs. -/
theorem mend_value (limbs : Nat) (x : List (BitVec 32)) (hx : x.length = limbs + 1) :
    (mend limbs x).length = limbs + 1 ∧
      value (mend limbs x) = (value x + 2 ^ (32 * limbs) + 1) % (2 ^ (32 * limbs) * 2 ^ 32) := by
  obtain ⟨a1, a2, a3⟩ := accumulate_value x [1#32] (by simp; omega)
  rw [hx, value_one, show 32 * (limbs + 1) = 32 * limbs + 32 by omega, Nat.pow_add] at a3
  rw [hx] at a2
  unfold mend
  simp only []
  generalize accumulate x [1#32] = one at a1 a2 a3 ⊢
  have tl : (one.1.take limbs).length = limbs := by rw [List.length_take]; omega
  have vt := value_top one.1 limbs a2
  have lo := value_lt (one.1.take limbs)
  rw [tl] at lo
  refine ⟨by simp [tl], ?_⟩
  rw [value_append, tl]
  have top : value [one.1.getD limbs 0 + 1#32] = ((one.1.getD limbs 0).toNat + 1) % 2 ^ 32 := by
    simp only [value, Nat.mul_zero, Nat.add_zero, BitVec.toNat_add]
    rfl
  rw [top, ← mod_mul_low _ _ _ _ lo]
  have e : value x + 2 ^ (32 * limbs) + 1 = value (one.1.take limbs) + 2 ^ (32 * limbs) *
      ((one.1.getD limbs 0).toNat + 1) + 2 ^ (32 * limbs) * 2 ^ 32 * one.2.toNat := by
    rw [Nat.mul_add, Nat.mul_one]
    omega
  rw [e, Nat.add_mul_mod_self_left]

/-- `fermat_subtract`: the subtract loop over the `limbs + 1` limbs, and `fermat_mend` where it borrows out of the
top. -/
def ringSubtract (limbs : Nat) (left right : List (BitVec 32)) : List (BitVec 32) :=
  let difference := subChain left right 0#64
  if difference.2 = 0#64 then difference.1 else mend limbs difference.1

/-- `fermat_subtract` on two elements gives an element that is the same as their difference. -/
theorem ringSubtract_spec (limbs : Nat) (left right : List (BitVec 32)) (hL : InRing limbs left)
    (hR : InRing limbs right) :
    InRing limbs (ringSubtract limbs left right) ∧
      Same limbs (value (ringSubtract limbs left right)) (value left - value right) := by
  have np := Nat.two_pow_pos (32 * limbs)
  obtain ⟨s1, s2, s3⟩ := subChain_value left right 0#64 (by rw [hL.1, hR.1]) (by decide)
  rw [hL.1, show 32 * (limbs + 1) = 32 * limbs + 32 by omega, Nat.pow_add] at s3
  rw [hL.1] at s2
  have z0 : (0#64).toNat = 0 := rfl
  rw [z0, Nat.add_zero] at s3
  have dl := value_lt (subChain left right 0#64).1
  rw [s2, show 32 * (limbs + 1) = 32 * limbs + 32 by omega, Nat.pow_add] at dl
  have big := Nat.mul_le_mul_left (2 ^ (32 * limbs)) (show 2 ≤ 2 ^ 32 by decide)
  have hl := hL.2
  have hr := hR.2
  unfold ringSubtract
  simp only []
  generalize subChain left right 0#64 = d at s1 s2 s3 dl ⊢
  by_cases b0 : d.2 = 0#64
  · simp only [b0, ↓reduceIte]
    have z : d.2.toNat = 0 := by rw [b0]; rfl
    rw [z, Nat.mul_zero, Nat.add_zero] at s3
    refine ⟨⟨s2, by omega⟩, ?_⟩
    apply same_of_eq limbs _ _ 0
    omega
  · simp only [b0, ↓reduceIte]
    have b1 : d.2.toNat = 1 := by
      have : d.2.toNat ≠ 0 := fun e => b0 (BitVec.eq_of_toNat_eq (by rw [e]; rfl))
      omega
    rw [b1, Nat.mul_one] at s3
    obtain ⟨m1, m2⟩ := mend_value limbs d.1 s2
    have below : value left < value right := by omega
    have e : value d.1 + 2 ^ (32 * limbs) + 1 =
        (value left + 2 ^ (32 * limbs) + 1 - value right) + 2 ^ (32 * limbs) * 2 ^ 32 := by omega
    rw [e, Nat.add_mod_right, Nat.mod_eq_of_lt (by omega)] at m2
    refine ⟨⟨m1, by omega⟩, ?_⟩
    rw [m2]
    apply same_of_eq limbs _ _ 1
    generalize 2 ^ (32 * limbs) = n at *
    omega

/-- `fermat_negate`: the subtract loop from 0 over the `limbs + 1` limbs, and `fermat_mend` where it borrows out of
the top. It is `fermat_subtract` from the element 0. -/
def ringNegate (limbs : Nat) (x : List (BitVec 32)) : List (BitVec 32) :=
  ringSubtract limbs (List.replicate (limbs + 1) 0#32) x

/-- `fermat_negate` on an element gives an element that is the same as its negative. -/
theorem ringNegate_spec (limbs : Nat) (x : List (BitVec 32)) (hx : InRing limbs x) :
    InRing limbs (ringNegate limbs x) ∧ Same limbs (value (ringNegate limbs x)) (-(value x : Int)) := by
  have s := ringSubtract_spec limbs (List.replicate (limbs + 1) 0#32) x
    ⟨List.length_replicate, by rw [value_replicate]; exact Nat.zero_le _⟩ hx
  rw [value_replicate] at s
  have e : ((0 : Nat) : Int) - (value x : Int) = -(value x : Int) := by omega
  rw [e] at s
  exact s

/-- `2 ^ n` is -1 in the ring. -/
theorem same_pow_n (limbs : Nat) : Same limbs ((2 ^ (32 * limbs) : Nat) : Int) (-1) := by
  apply same_of_eq limbs _ _ 1
  omega

/-- `2 ^ n * 2 ^ n` is 1 in the ring. -/
theorem same_square (limbs : Nat) : Same limbs ((2 ^ (32 * limbs) * 2 ^ (32 * limbs) : Nat) : Int) 1 := by
  apply same_of_eq limbs _ _ ((2 ^ (32 * limbs) - 1 : Nat) : Int)
  have np := Nat.two_pow_pos (32 * limbs)
  generalize 2 ^ (32 * limbs) = n at *
  obtain ⟨m, rfl⟩ : ∃ m, n = m + 1 := ⟨n - 1, by omega⟩
  rw [Nat.add_sub_cancel]
  push_cast
  grind

/-- A power of 2 in the ring repeats with the period `2 * n`. -/
theorem same_cycle (limbs a r : Nat) : ∀ q,
    Same limbs ((a * 2 ^ (2 * (32 * limbs) * q + r) : Nat) : Int) ((a * 2 ^ r : Nat) : Int) := by
  intro q
  induction q with
  | zero => simp only [Nat.mul_zero, Nat.zero_add]; exact same_refl _ _
  | succ q ih =>
    have e : a * 2 ^ (2 * (32 * limbs) * (q + 1) + r) =
        a * 2 ^ (2 * (32 * limbs) * q + r) * (2 ^ (32 * limbs) * 2 ^ (32 * limbs)) := by
      rw [Nat.mul_assoc a, ← Nat.pow_add, ← Nat.pow_add, Nat.mul_add, Nat.mul_one]
      congr 2
      omega
    rw [e, Int.natCast_mul]
    have m := same_mul limbs _ _ ((a * 2 ^ (2 * (32 * limbs) * q + r) : Nat) : Int) (same_square limbs)
    rw [Int.mul_one] at m
    exact same_trans _ _ _ _ m ih

/-- The `|=` of the C into one limb of the scratch. -/
def orAt (scratch : List (BitVec 32)) (index : Nat) (word : BitVec 32) : List (BitVec 32) :=
  scratch.set index (scratch.getD index 0 ||| word)

/-- An `|=` changes the limb at its index alone. -/
theorem orAt_getD (scratch : List (BitVec 32)) (index : Nat) (word : BitVec 32) (i : Nat)
    (h : index < scratch.length) :
    (orAt scratch index word).getD i 0 = if i = index then scratch.getD index 0 ||| word else scratch.getD i 0 := by
  unfold orAt
  rw [getD_set _ _ _ _ h]

/-- An `|=` keeps the count of limbs. -/
theorem orAt_length (scratch : List (BitVec 32)) (index : Nat) (word : BitVec 32) :
    (orAt scratch index word).length = scratch.length := List.length_set

/-- The loop of `fermat_shift` over the limbs of `x` from 0 up. Limb `n` goes into the scratch at `n + whole`, shifted
up by `part`. Where `part` is not 0, its top bits go into the next limb of the scratch. -/
def shiftScratch (x : List (BitVec 32)) (whole part : Nat) : Nat → List (BitVec 32) → List (BitVec 32)
  | 0, scratch => scratch
  | n + 1, scratch =>
    let low := orAt (shiftScratch x whole part n scratch) (n + whole) (x.getD n 0 <<< part)
    if part ≠ 0 then orAt low (n + whole + 1) (x.getD n 0 >>> (32 - part)) else low

/-- Limb `i` of the scratch after `n` steps of the loop: the low bits of limb `i - whole`, and the top bits of limb
`i - whole - 1`. -/
def scratchWord (x : List (BitVec 32)) (whole part n i : Nat) : BitVec 32 :=
  (if whole ≤ i ∧ i - whole < n then x.getD (i - whole) 0 <<< part else 0#32) |||
    (if part ≠ 0 ∧ whole + 1 ≤ i ∧ i - whole - 1 < n then x.getD (i - whole - 1) 0 >>> (32 - part) else 0#32)

/-- From a scratch of zeros, the loop gives `scratchWord` at each limb. -/
theorem shiftScratch_getD (x : List (BitVec 32)) (whole part : Nat) :
    ∀ n (scratch : List (BitVec 32)), (∀ i, scratch.getD i 0 = 0#32) → n + whole + 1 ≤ scratch.length →
      (shiftScratch x whole part n scratch).length = scratch.length ∧
        ∀ i, (shiftScratch x whole part n scratch).getD i 0 = scratchWord x whole part n i := by
  intro n
  induction n with
  | zero =>
    intro scratch hz _
    refine ⟨rfl, fun i => ?_⟩
    show scratch.getD i 0 = _
    rw [hz]
    simp [scratchWord]
  | succ n ih =>
    intro scratch hz hl
    obtain ⟨l1, g1⟩ := ih scratch hz (by omega)
    simp only [shiftScratch]
    generalize shiftScratch x whole part n scratch = s at l1 g1
    have lo_len : (orAt s (n + whole) (x.getD n 0 <<< part)).length = scratch.length := by
      rw [orAt_length, l1]
    have lo_get : ∀ i, (orAt s (n + whole) (x.getD n 0 <<< part)).getD i 0 =
        if i = n + whole then scratchWord x whole part n i ||| x.getD n 0 <<< part
        else scratchWord x whole part n i := by
      intro i
      rw [orAt_getD _ _ _ _ (by omega)]
      split
      · rename_i h
        subst h
        rw [g1]
      · rw [g1]
    have same_a : ∀ i, i ≠ n + whole →
        ((whole ≤ i ∧ i - whole < n) ↔ (whole ≤ i ∧ i - whole < n + 1)) := by
      intro i h
      omega
    by_cases hp : part = 0
    · subst hp
      simp only [ne_eq, not_true_eq_false, ↓reduceIte]
      refine ⟨lo_len, fun i => ?_⟩
      rw [lo_get]
      unfold scratchWord
      by_cases h1 : i = n + whole
      · subst h1
        simp
      · simp only [h1, ↓reduceIte, same_a i h1, ne_eq, not_true_eq_false, false_and]
    · simp only [ne_eq, hp, not_false_eq_true, ↓reduceIte]
      refine ⟨by rw [orAt_length, lo_len], fun i => ?_⟩
      rw [orAt_getD _ _ _ _ (by omega)]
      simp only [lo_get]
      unfold scratchWord
      by_cases h2 : i = n + whole + 1
      · subst h2
        rw [show n + whole + 1 - whole = n + 1 by omega, show n + 1 - 1 = n by omega]
        have f1 : ¬ (n + whole + 1 = n + whole) := by omega
        have f2 : ¬ (whole ≤ n + whole + 1 ∧ n + 1 < n) := by omega
        have f4 : ¬ (whole + 1 ≤ n + whole + 1 ∧ n < n) := by omega
        have f5 : whole + 1 ≤ n + whole + 1 ∧ n < n + 1 := by omega
        simp only [f1, f2, f5, ne_eq, hp, not_false_eq_true, true_and, Nat.lt_irrefl, and_false, ↓reduceIte,
          BitVec.zero_or]
      · by_cases h1 : i = n + whole
        · subst h1
          rw [show n + whole - whole = n by omega]
          have hb : (whole + 1 ≤ n + whole ∧ n - 1 < n) ↔ (whole + 1 ≤ n + whole ∧ n - 1 < n + 1) := by omega
          have f1 : ¬ (n + whole = n + whole + 1) := by omega
          have f2 : ¬ (whole ≤ n + whole ∧ n < n) := by omega
          have f3 : whole ≤ n + whole ∧ n < n + 1 := by omega
          simp only [f1, f3, hb, ne_eq, hp, not_false_eq_true, true_and, Nat.lt_irrefl, and_false, ↓reduceIte,
            BitVec.zero_or]
          rw [BitVec.or_comm]
        · have hb : (whole + 1 ≤ i ∧ i - whole - 1 < n) ↔ (whole + 1 ≤ i ∧ i - whole - 1 < n + 1) := by omega
          simp only [h1, h2, ↓reduceIte, same_a i h1, ne_eq, hp, not_false_eq_true, true_and, hb]

/-- After the loop over the `limbs + 1` limbs, limb `i` of the scratch is limb `i` of `x * 2 ^ (32 * whole + part)`. -/
theorem scratch_digit (x : List (BitVec 32)) (limbs whole part : Nat) (hx : x.length = limbs + 1) (hp : part < 32)
    (i : Nat) : (scratchWord x whole part (limbs + 1) i).toNat = digit (value x * 2 ^ part * 2 ^ (32 * whole)) i := by
  by_cases hw : whole ≤ i
  · have e : scratchWord x whole part (limbs + 1) i = shiftValue x (limbs + 1) part (i - whole) := by
      unfold scratchWord shiftValue
      by_cases hp0 : part = 0
      · subst hp0
        simp [hw]
      · have hb : (whole + 1 ≤ i ∧ i - whole - 1 < limbs + 1) ↔ (0 < i - whole ∧ i - whole - 1 < limbs + 1) := by
          omega
        simp only [ne_eq, hp0, not_false_eq_true, true_and, hb, ↓reduceIte, hw]
        congr 1
        split <;> simp
    rw [e, shiftValue_digit x (limbs + 1) part (i - whole) (by have := value_lt x; rwa [hx] at this) hp]
    have d := digit_shift_whole (value x * 2 ^ part) whole (i - whole)
    rw [show i - whole + whole = i by omega] at d
    exact d.symm
  · have e : scratchWord x whole part (limbs + 1) i = 0#32 := by
      unfold scratchWord
      have h1 : ¬ (whole ≤ i ∧ i - whole < limbs + 1) := by omega
      have h2 : ¬ (part ≠ 0 ∧ whole + 1 ≤ i ∧ i - whole - 1 < limbs + 1) := by omega
      simp only [h1, h2, ↓reduceIte, BitVec.zero_or]
    rw [e, digit_shift_low _ _ _ (by omega)]
    rfl

/-- `fermat_shift`: `x * 2 ^ shift` in the ring. The shift goes modulo `2 * n`, and from `n` up it is a negative
shift below `n`. The scratch of `2 * limbs + 2` limbs takes `x` shifted. Its low `limbs` limbs with a top of 0, less
the `limbs + 1` limbs above them, give the element. -/
def ringShift (limbs : Nat) (x : List (BitVec 32)) (shift : Nat) : List (BitVec 32) :=
  let reduced := shift % (2 * (32 * limbs))
  let negated := decide (32 * limbs ≤ reduced)
  let s := if negated then reduced - 32 * limbs else reduced
  let scratch := shiftScratch x (s / 32) (s % 32) (limbs + 1) (List.replicate (2 * limbs + 2) 0#32)
  let result := ringSubtract limbs (scratch.take limbs ++ [0#32]) ((scratch.drop limbs).take (limbs + 1))
  if negated then ringNegate limbs result else result

/-- The scratch holds `x * 2 ^ s` for a shift `s` below `n`. -/
theorem scratch_value (x : List (BitVec 32)) (limbs s : Nat) (hx : InRing limbs x)
    (hs : s < 32 * limbs) :
    (shiftScratch x (s / 32) (s % 32) (limbs + 1) (List.replicate (2 * limbs + 2) 0#32)).length = 2 * limbs + 2 ∧
      value (shiftScratch x (s / 32) (s % 32) (limbs + 1) (List.replicate (2 * limbs + 2) 0#32)) =
        value x * 2 ^ s := by
  obtain ⟨l1, g1⟩ := shiftScratch_getD x (s / 32) (s % 32) (limbs + 1) (List.replicate (2 * limbs + 2) 0#32)
    (fun i => by simp [List.getD_eq_getElem?_getD, List.getElem?_replicate]; split <;> rfl) (by simp; omega)
  rw [List.length_replicate] at l1
  refine ⟨l1, ?_⟩
  have v := value_of_digits _ (value x * 2 ^ (s % 32) * 2 ^ (32 * (s / 32)))
    (fun k _ => by rw [g1]; exact scratch_digit x limbs _ _ hx.1 (Nat.mod_lt _ (by decide)) k)
  rw [v, l1, Nat.mul_assoc, ← Nat.pow_add, show s % 32 + 32 * (s / 32) = s by omega]
  apply Nat.mod_eq_of_lt
  have b := Nat.mul_le_mul_right (2 ^ s) hx.2
  have up : 2 ^ (32 * limbs) * 2 ^ s < 2 ^ (32 * (2 * limbs + 2)) := by
    rw [← Nat.pow_add]
    exact Nat.pow_lt_pow_right (by decide) (by omega)
  omega

/-- The low limbs less the high limbs of the scratch: an element that is the same as `x * 2 ^ s`. -/
theorem fold_spec (limbs : Nat) (hl : 1 ≤ limbs) (scratch : List (BitVec 32)) (hs : scratch.length = 2 * limbs + 2)
    (hv : value scratch < 2 ^ (32 * limbs) * 2 ^ (32 * limbs)) :
    InRing limbs (ringSubtract limbs (scratch.take limbs ++ [0#32]) ((scratch.drop limbs).take (limbs + 1))) ∧
      Same limbs (value (ringSubtract limbs (scratch.take limbs ++ [0#32]) ((scratch.drop limbs).take (limbs + 1))))
        (value scratch : Int) := by
  have np := Nat.two_pow_pos (32 * limbs)
  have lo : value (scratch.take limbs ++ [0#32]) = value scratch % 2 ^ (32 * limbs) := by
    rw [value_append_zero, value_take_mod _ _ (by omega)]
  have dl : (scratch.drop limbs).length = limbs + 2 := by rw [List.length_drop]; omega
  have hi : value ((scratch.drop limbs).take (limbs + 1)) = value scratch / 2 ^ (32 * limbs) := by
    rw [value_take_mod _ _ (by omega), value_drop_div _ _ (by omega)]
    apply Nat.mod_eq_of_lt
    have := Nat.div_lt_of_lt_mul hv
    have up : 2 ^ (32 * limbs) ≤ 2 ^ (32 * (limbs + 1)) := Nat.pow_le_pow_right (by decide) (by omega)
    omega
  have hL : InRing limbs (scratch.take limbs ++ [0#32]) :=
    ⟨by simp [List.length_take]; omega, by rw [lo]; exact Nat.le_of_lt (Nat.mod_lt _ np)⟩
  have hH : InRing limbs ((scratch.drop limbs).take (limbs + 1)) :=
    ⟨by rw [List.length_take]; omega, by rw [hi]; exact Nat.le_of_lt (Nat.div_lt_of_lt_mul hv)⟩
  obtain ⟨r1, r2⟩ := ringSubtract_spec limbs _ _ hL hH
  refine ⟨r1, same_trans _ _ _ _ r2 ?_⟩
  rw [lo, hi]
  apply same_symm
  apply same_of_eq limbs _ _ ((value scratch / 2 ^ (32 * limbs) : Nat) : Int)
  have d := Nat.mod_add_div (value scratch) (2 ^ (32 * limbs))
  generalize value scratch % 2 ^ (32 * limbs) = m at *
  generalize value scratch / 2 ^ (32 * limbs) = q at *
  rw [← d]
  push_cast
  grind

/-- `fermat_shift` on an element gives an element that is the same as `x * 2 ^ shift`. -/
theorem ringShift_spec (limbs : Nat) (hl : 1 ≤ limbs) (x : List (BitVec 32)) (hx : InRing limbs x) (shift : Nat) :
    InRing limbs (ringShift limbs x shift) ∧
      Same limbs (value (ringShift limbs x shift)) ((value x * 2 ^ shift : Nat) : Int) := by
  have np := Nat.two_pow_pos (32 * limbs)
  have cyc := same_cycle limbs (value x) (shift % (2 * (32 * limbs))) (shift / (2 * (32 * limbs)))
  rw [Nat.div_add_mod] at cyc
  unfold ringShift
  simp only []
  generalize hr : shift % (2 * (32 * limbs)) = reduced at cyc
  have rlt : reduced < 2 * (32 * limbs) := by rw [← hr]; exact Nat.mod_lt _ (by omega)
  by_cases neg : 32 * limbs ≤ reduced
  · simp only [neg, decide_true, ↓reduceIte]
    obtain ⟨s1, s2⟩ := scratch_value x limbs (reduced - 32 * limbs) hx (by omega)
    have small : value x * 2 ^ (reduced - 32 * limbs) < 2 ^ (32 * limbs) * 2 ^ (32 * limbs) := by
      have b := Nat.mul_le_mul_right (2 ^ (reduced - 32 * limbs)) hx.2
      have up : 2 ^ (reduced - 32 * limbs) < 2 ^ (32 * limbs) := Nat.pow_lt_pow_right (by decide) (by omega)
      have := Nat.mul_lt_mul_of_pos_left up np
      omega
    rw [← s2] at small
    obtain ⟨f1, f2⟩ := fold_spec limbs hl _ s1 small
    obtain ⟨n1, n2⟩ := ringNegate_spec limbs _ f1
    refine ⟨n1, same_trans _ _ _ _ n2 ?_⟩
    rw [s2] at f2
    have e : value x * 2 ^ reduced = value x * 2 ^ (reduced - 32 * limbs) * 2 ^ (32 * limbs) := by
      rw [Nat.mul_assoc, ← Nat.pow_add, show reduced - 32 * limbs + 32 * limbs = reduced by omega]
    rw [e, Int.natCast_mul] at cyc
    have m := same_mul limbs _ _ ((value x * 2 ^ (reduced - 32 * limbs) : Nat) : Int) (same_pow_n limbs)
    have nf := same_sub limbs 0 0 _ _ (same_refl limbs 0) f2
    apply same_trans _ _ _ _ _ (same_symm _ _ _ cyc)
    apply same_trans _ _ _ _ _ (same_symm _ _ _ m)
    rw [Int.mul_neg, Int.mul_one]
    simp only [Int.zero_sub] at nf
    exact nf
  · simp only [neg, decide_false]
    obtain ⟨s1, s2⟩ := scratch_value x limbs reduced hx (by omega)
    have small : value x * 2 ^ reduced < 2 ^ (32 * limbs) * 2 ^ (32 * limbs) := by
      have b := Nat.mul_le_mul_right (2 ^ reduced) hx.2
      have up : 2 ^ reduced < 2 ^ (32 * limbs) := Nat.pow_lt_pow_right (by decide) (by omega)
      have := Nat.mul_lt_mul_of_pos_left up np
      omega
    rw [← s2] at small
    obtain ⟨f1, f2⟩ := fold_spec limbs hl _ s1 small
    rw [s2] at f2
    exact ⟨f1, same_trans _ _ _ _ f2 (same_symm _ _ _ cyc)⟩

end ExactTypes.Fermat
