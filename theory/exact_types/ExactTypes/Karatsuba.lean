import ExactTypes.Product

/-!
# exact_types, Karatsuba and the product by slices

`limbs_product_in` multiplies two magnitudes by the rung that fits. Below `ORIOR_EXACT_KARATSUBA_LIMBS` limbs on the
shorter side it calls `limbs_long_product`. On two sides of one length it calls `limbs_karatsuba_in`. Else it cuts the
longer side into slices of the length of the shorter side.

- `value_cut`, `value_take_small`, `value_take_add`, `value_take_le`. The first `k` limbs of a magnitude.
- `carry_zero`, `borrow_zero`, `mul_lt_pows`, `carry_limb`. A carry or a borrow of 0 where the sum fits.
- `halves_product`, `sums_product`. The two identities of Karatsuba.
- `halfSum_value`. The sum of the two halves of a side, with its carry as one more limb.
- `karatsuba_value`. `limbs_karatsuba_in` gives the product of two sides of one length.
- `slicesRun_value`. The loop over slices gives the product of the two sides.
- `ordered_value`, `productIn_value`. `limbs_product_in` gives the product of the two sides.
- `value_inj`, `productIn_fuel`. The limbs of a magnitude of a known count are unique, and the fuel of the model does
  not change them.
- `longProduct_multiplies`. `limbs_long_product` gives each product.
-/

namespace ExactTypes.Karatsuba

open ExactTypes.Limbs ExactTypes.Integer ExactTypes.Shift ExactTypes.Product

/-- A magnitude is its first `k` limbs and the rest of its limbs times `2 ^ (32 * k)`. -/
theorem value_cut (limbs : List (BitVec 32)) (k : Nat) (hk : k ≤ limbs.length) :
    value limbs = value (limbs.take k) + 2 ^ (32 * k) * value (limbs.drop k) := by
  have e := value_append (limbs.take k) (limbs.drop k)
  rw [List.take_append_drop] at e
  rw [e, List.length_take, Nat.min_eq_left hk]

/-- A carry out times `p` on top of `v` gives `x`. Where `x` is below `p`, the carry is 0 and `v` is `x`. -/
theorem carry_zero (v x p c : Nat) (h : v + p * c = x) (hx : x < p) : c = 0 ∧ v = x := by
  rcases Nat.eq_zero_or_pos c with e | e
  · subst e
    rw [Nat.mul_zero, Nat.add_zero] at h
    exact ⟨rfl, h⟩
  · have := Nat.mul_le_mul_left p e
    omega

/-- A difference `v` and the part `t` give `x` and a borrow out times `p`. Where `v` is below `p` and `t` is at most
`x`, the borrow is 0. -/
theorem borrow_zero (v t x p d : Nat) (h : v + t = x + p * d) (hv : v < p) (ht : t ≤ x) : d = 0 ∧ v + t = x := by
  rcases Nat.eq_zero_or_pos d with e | e
  · subst e
    rw [Nat.mul_zero, Nat.add_zero] at h
    exact ⟨rfl, h⟩
  · have := Nat.mul_le_mul_left p e
    omega

/-- The product of two numbers below `x` and `y` is below `x * y`. -/
theorem mul_lt_pows (a b x y : Nat) (ha : a < x) (hb : b < y) : a * b < x * y :=
  calc a * b ≤ a * y := Nat.mul_le_mul_left a (Nat.le_of_lt hb)
    _ < x * y := Nat.mul_lt_mul_of_pos_right ha (by omega)

/-- Where a magnitude is below `2 ^ (32 * k)`, its first `k` limbs hold all of it. -/
theorem value_take_small (limbs : List (BitVec 32)) (k : Nat) (hk : k ≤ limbs.length)
    (h : value limbs < 2 ^ (32 * k)) : value (limbs.take k) = value limbs := by
  have c := value_cut limbs k hk
  exact (carry_zero _ _ _ _ c.symm h).2

/-- The first `s + r` limbs are the first `s` limbs and the `r` limbs after them times `2 ^ (32 * s)`. -/
theorem value_take_add (limbs : List (BitVec 32)) (s r : Nat) (hs : s ≤ limbs.length) :
    value (limbs.take (s + r)) = value (limbs.take s) + 2 ^ (32 * s) * value ((limbs.drop s).take r) := by
  rw [List.take_add, value_append, List.length_take, Nat.min_eq_left hs]

/-- The first `k` limbs of a magnitude hold at most the magnitude. -/
theorem value_take_le (limbs : List (BitVec 32)) (k : Nat) : value (limbs.take k) ≤ value limbs := by
  by_cases hk : k ≤ limbs.length
  · have := value_cut limbs k hk
    omega
  · rw [List.take_of_length_le (by omega)]
    exact Nat.le_refl _

/-- One limb from a carry of 0 or 1 holds the carry. -/
theorem carry_limb (c : BitVec 64) (h : c.toNat ≤ 1) : value [c.setWidth 32] = c.toNat := by
  simp only [value, Nat.mul_zero, Nat.add_zero, BitVec.toNat_setWidth]
  rw [two_32]
  omega

/-- The product of two sides cut at `p`: the low parts, the middle terms and the high parts. -/
theorem halves_product (a0 a1 b0 b1 p : Nat) :
    (a0 + p * a1) * (b0 + p * b1) = a0 * b0 + p * p * (a1 * b1) + p * (a0 * b1 + a1 * b0) := by
  grind

/-- The product of the sums of the halves is the two half products and the middle terms. -/
theorem sums_product (a0 a1 b0 b1 : Nat) : (a0 + a1) * (b0 + b1) = a0 * b0 + a1 * b1 + (a0 * b1 + a1 * b0) := by
  grind

/-- The sum of the halves of a side, as `limbs_karatsuba_in` builds it. It is the high half with the low half added
in, and the carry out as one more limb. -/
def halfSum (limbs : List (BitVec 32)) (low : Nat) : List (BitVec 32) :=
  let sum := accumulate (limbs.drop low) (limbs.take low)
  sum.1 ++ [sum.2.setWidth 32]

/-- Where the low half is at most the high half, the sum of the halves has one limb more than the high half. It holds
the sum of the two halves. -/
theorem halfSum_value (limbs : List (BitVec 32)) (low : Nat) (h : 2 * low ≤ limbs.length) :
    (halfSum limbs low).length = limbs.length - low + 1 ∧
      value (halfSum limbs low) = value (limbs.take low) + value (limbs.drop low) := by
  have tl : (limbs.take low).length = low := by rw [List.length_take]; omega
  have dl : (limbs.drop low).length = limbs.length - low := List.length_drop
  obtain ⟨a1, a2, a3⟩ := accumulate_value (limbs.drop low) (limbs.take low) (by omega)
  rw [dl] at a3
  unfold halfSum
  refine ⟨?_, ?_⟩
  · simp only [List.length_append, List.length_singleton]
    rw [a2, dl]
  · rw [value_append, carry_limb _ a1, a2, dl]
    omega

/-- A function of two magnitudes that gives their product, in as many limbs as the two sides have. -/
def Multiplies (mult : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) : Prop :=
  ∀ left right : List (BitVec 32), left.length + right.length < 2 ^ 64 →
    (mult left right).length = left.length + right.length ∧ value (mult left right) = value left * value right

/-- `limbs_karatsuba_in` on two sides of `count` limbs, with `mult` for its three products. The middle is the product
of the sums of the halves, less the two half products, and it adds in at the limb `low`. -/
def karatsuba (mult : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) (left right : List (BitVec 32))
    (count : Nat) : List (BitVec 32) :=
  let low := count / 2
  let high := count - low
  let lows := mult (left.take low) (right.take low)
  let highs := mult (left.drop low) (right.drop low)
  let middle := mult (halfSum left low) (halfSum right low)
  let middle := (deduct (deduct middle lows).1 highs).1
  let result := lows ++ highs
  let sum := accumulate (result.drop low) (middle.take (min (2 * (high + 1)) (2 * count - low)))
  result.take low ++ sum.1

/-- With a `mult` that gives each product, `limbs_karatsuba_in` on two sides of `count` limbs gives `2 * count` limbs
that hold the product of the two sides. -/
theorem karatsuba_value (mult : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) (hm : Multiplies mult)
    (left right : List (BitVec 32)) (count : Nat) (hl : left.length = count) (hr : right.length = count)
    (hc : 2 ≤ count) (hs : 2 * count < 2 ^ 64) :
    (karatsuba mult left right count).length = 2 * count ∧
      value (karatsuba mult left right count) = value left * value right := by
  have bound := mul_lt_pows _ _ _ _ (value_lt left) (value_lt right)
  rw [hl, hr] at bound
  rw [two_64] at hs
  simp only [karatsuba]
  generalize hlow : count / 2 = low
  generalize hmc : min (2 * (count - low + 1)) (2 * count - low) = mc
  have lb : 1 ≤ low ∧ 2 * low ≤ count ∧ count ≤ 2 * low + 1 := by omega
  have tl : (left.take low).length = low := by rw [List.length_take]; omega
  have dl : (left.drop low).length = count - low := by rw [List.length_drop]; omega
  have trl : (right.take low).length = low := by rw [List.length_take]; omega
  have drl : (right.drop low).length = count - low := by rw [List.length_drop]; omega
  obtain ⟨p0l, p0v⟩ := hm (left.take low) (right.take low) (by rw [tl, trl, two_64]; omega)
  obtain ⟨p1l, p1v⟩ := hm (left.drop low) (right.drop low) (by rw [dl, drl, two_64]; omega)
  obtain ⟨sl, sv⟩ := halfSum_value left low (by omega)
  obtain ⟨sr, srv⟩ := halfSum_value right low (by omega)
  obtain ⟨ml, mv⟩ := hm (halfSum left low) (halfSum right low) (by rw [sl, sr, hl, hr, two_64]; omega)
  rw [tl, trl] at p0l
  rw [dl, drl] at p1l
  rw [sl, sr, hl, hr] at ml
  rw [sv, srv] at mv
  have cl := value_cut left low (by omega)
  have cr := value_cut right low (by omega)
  have la0 := value_lt (left.take low)
  have la1 := value_lt (left.drop low)
  have lb0 := value_lt (right.take low)
  have lb1 := value_lt (right.drop low)
  rw [tl] at la0
  rw [dl] at la1
  rw [trl] at lb0
  rw [drl] at lb1
  generalize mult (left.take low) (right.take low) = lows at p0l p0v ⊢
  generalize mult (left.drop low) (right.drop low) = highs at p1l p1v ⊢
  generalize mult (halfSum left low) (halfSum right low) = middle at ml mv ⊢
  generalize value left = va at cl bound ⊢
  generalize value right = vb at cr bound ⊢
  generalize value (left.take low) = a0 at *
  generalize value (left.drop low) = a1 at *
  generalize value (right.take low) = b0 at *
  generalize value (right.drop low) = b1 at *
  have e := sums_product a0 a1 b0 b1
  obtain ⟨_, d1l, d1v⟩ := deduct_value middle lows (by omega)
  obtain ⟨_, m1⟩ := borrow_zero _ _ _ _ _ d1v
    (by have := value_lt (deduct middle lows).1; rwa [d1l] at this)
    (by rw [p0v, mv]; exact Nat.mul_le_mul (Nat.le_add_right _ _) (Nat.le_add_right _ _))
  generalize (deduct middle lows).1 = mid1 at d1l m1 ⊢
  obtain ⟨_, d2l, d2v⟩ := deduct_value mid1 highs (by omega)
  obtain ⟨_, m2⟩ := borrow_zero _ _ _ _ _ d2v
    (by have := value_lt (deduct mid1 highs).1; rwa [d2l] at this)
    (by rw [p1v]; omega)
  generalize (deduct mid1 highs).1 = mid2 at d2l m2 ⊢
  have vm : value mid2 = a0 * b1 + a1 * b0 := by omega
  have mb : a0 * b1 + a1 * b0 < 2 ^ (32 * mc) := by
    have x1 := mul_lt_pows a0 b1 _ _ la0 lb1
    have x2 := mul_lt_pows a1 b0 _ _ la1 lb0
    rw [← Nat.pow_add, show 32 * low + 32 * (count - low) = 32 * count by omega] at x1
    rw [← Nat.pow_add, show 32 * (count - low) + 32 * low = 32 * count by omega] at x2
    have up : 2 ^ (32 * count + 1) ≤ 2 ^ (32 * mc) := Nat.pow_le_pow_right (by decide) (by omega)
    rw [Nat.pow_succ] at up
    omega
  have tk := value_take_small mid2 mc (by omega) (by rw [vm]; exact mb)
  rw [vm] at tk
  have rl : (lows ++ highs).length = 2 * count := by rw [List.length_append, p0l, p1l]; omega
  have rv := value_append lows highs
  rw [p0l, p0v, p1v, show 32 * (low + low) = 32 * low + 32 * low by omega, Nat.pow_add] at rv
  have tlr : ((lows ++ highs).take low).length = low := by rw [List.length_take]; omega
  have dlr : ((lows ++ highs).drop low).length = 2 * count - low := by rw [List.length_drop]; omega
  obtain ⟨_, c3l, c3v⟩ := accumulate_value ((lows ++ highs).drop low) (mid2.take mc)
    (by rw [List.length_take, dlr]; omega)
  rw [tk, dlr] at c3v
  have rc := value_cut (lows ++ highs) low (by omega)
  refine ⟨by rw [List.length_append, tlr, c3l, dlr]; omega, ?_⟩
  rw [value_append, tlr]
  have hp := halves_product a0 a1 b0 b1 (2 ^ (32 * low))
  have h1 : 2 ^ (32 * low) * value (accumulate ((lows ++ highs).drop low) (mid2.take mc)).1 +
      2 ^ (32 * low) * (2 ^ (32 * (2 * count - low)) * (accumulate ((lows ++ highs).drop low) (mid2.take mc)).2.toNat) =
        2 ^ (32 * low) * value ((lows ++ highs).drop low) + 2 ^ (32 * low) * (a0 * b1 + a1 * b0) := by
    rw [← Nat.mul_add, ← Nat.mul_add, c3v]
  rw [← Nat.mul_assoc] at h1
  have pq : 2 ^ (32 * low) * 2 ^ (32 * (2 * count - low)) = 2 ^ (32 * count) * 2 ^ (32 * count) := by
    rw [← Nat.pow_add, ← Nat.pow_add, show 32 * low + 32 * (2 * count - low) = 32 * count + 32 * count by omega]
  rw [pq] at h1
  rw [cl, cr] at bound
  have z := carry_zero _ _ _ _ (show value ((lows ++ highs).take low) +
      2 ^ (32 * low) * value (accumulate ((lows ++ highs).drop low) (mid2.take mc)).1 +
      2 ^ (32 * count) * 2 ^ (32 * count) * (accumulate ((lows ++ highs).drop low) (mid2.take mc)).2.toNat =
        (a0 + 2 ^ (32 * low) * a1) * (b0 + 2 ^ (32 * low) * b1) by omega) bound
  rw [cl, cr]
  exact z.2

/-- The loop of `limbs_product_in` over slices of the left side, each of `right.length` limbs or the rest. Each slice
product adds in at the limb `start` of the result, and the loop runs while `start` is below the left count. -/
def slicesRun (mult : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) (left right : List (BitVec 32)) :
    Nat → Nat → List (BitVec 32) → List (BitVec 32)
  | 0, _, result => result
  | n + 1, start, result =>
    if start < left.length then
      let sum := accumulate (result.drop start) (mult ((left.drop start).take right.length) right)
      slicesRun mult left right n (start + right.length) (result.take start ++ sum.1)
    else result

/-- The loop over slices keeps `left.length + right.length` limbs. Where the result holds the first `start` limbs of
the left side times the right side, the loop ends with the product of the two sides. -/
theorem slicesRun_value (mult : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) (hm : Multiplies mult)
    (left right : List (BitVec 32)) (hs : left.length + right.length < 2 ^ 64) :
    ∀ n start (result : List (BitVec 32)), result.length = left.length + right.length →
      value result = value (left.take start) * value right → left.length ≤ start + n * right.length →
      (slicesRun mult left right n start result).length = left.length + right.length ∧
        value (slicesRun mult left right n start result) = value left * value right := by
  intro n
  induction n with
  | zero =>
    intro start result hl hv hn
    rw [Nat.zero_mul, Nat.add_zero] at hn
    rw [List.take_of_length_le hn] at hv
    exact ⟨hl, hv⟩
  | succ n ih =>
    intro start result hl hv hn
    by_cases hst : start < left.length
    · simp only [slicesRun, hst, ↓reduceIte]
      have pl : ((left.drop start).take right.length).length ≤ left.length - start := by
        rw [List.length_take, List.length_drop]; omega
      obtain ⟨ql, qv⟩ := hm ((left.drop start).take right.length) right (by omega)
      have dl : (result.drop start).length = left.length + right.length - start := by rw [List.length_drop, hl]
      obtain ⟨_, al, av⟩ := accumulate_value (result.drop start)
        (mult ((left.drop start).take right.length) right) (by rw [ql, dl]; omega)
      rw [dl, qv] at av
      have tl : (result.take start).length = start := by rw [List.length_take]; omega
      apply ih
      · rw [List.length_append, tl, al, dl]; omega
      · rw [value_append, tl, value_take_add left start right.length (by omega)]
        have rc := value_cut result start (by omega)
        have up := value_take_le left (start + right.length)
        rw [value_take_add left start right.length (by omega)] at up
        have bd := mul_lt_pows _ _ _ _ (Nat.lt_of_le_of_lt up (value_lt left)) (value_lt right)
        rw [← Nat.pow_add, show 32 * left.length + 32 * right.length =
          32 * start + 32 * (left.length + right.length - start) by omega, Nat.pow_add] at bd
        have h1 : 2 ^ (32 * start) * value (accumulate (result.drop start)
            (mult ((left.drop start).take right.length) right)).1 +
            2 ^ (32 * start) * 2 ^ (32 * (left.length + right.length - start)) *
              (accumulate (result.drop start) (mult ((left.drop start).take right.length) right)).2.toNat =
            2 ^ (32 * start) * value (result.drop start) +
              2 ^ (32 * start) * (value ((left.drop start).take right.length) * value right) := by
          rw [Nat.mul_assoc, ← Nat.mul_add, ← Nat.mul_add, av]
        have ex : (value (left.take start) + 2 ^ (32 * start) * value ((left.drop start).take right.length)) *
            value right = value (left.take start) * value right +
              2 ^ (32 * start) * (value ((left.drop start).take right.length) * value right) := by
          rw [Nat.add_mul, Nat.mul_assoc]
        rw [ex] at bd ⊢
        have z := carry_zero _ _ _ _ (show value (result.take start) + 2 ^ (32 * start) * value (accumulate
            (result.drop start) (mult ((left.drop start).take right.length) right)).1 +
            2 ^ (32 * start) * 2 ^ (32 * (left.length + right.length - start)) *
              (accumulate (result.drop start) (mult ((left.drop start).take right.length) right)).2.toNat =
            value (left.take start) * value right +
              2 ^ (32 * start) * (value ((left.drop start).take right.length) * value right) by omega) bd
        exact z.2
      · rw [Nat.succ_mul] at hn
        omega
    · simp only [slicesRun, hst, ↓reduceIte]
      rw [List.take_of_length_le (by omega)] at hv
      exact ⟨hl, hv⟩

/-- `limbs_product_in` on a longer side and a shorter side. It uses long multiplication below `threshold` limbs,
Karatsuba on two sides of one length, and slices of the longer side else. `mult` gives the products inside each rung.
-/
def ordered (threshold : Nat) (mult : List (BitVec 32) → List (BitVec 32) → List (BitVec 32))
    (longer shorter : List (BitVec 32)) : List (BitVec 32) :=
  if shorter.length < threshold then longProduct longer shorter
  else if longer.length = shorter.length then karatsuba mult longer shorter longer.length
  else slicesRun mult longer shorter longer.length 0 (List.replicate (longer.length + shorter.length) 0#32)

/-- `limbs_product_in`: the longer side goes on the left, and `ordered` picks the rung. Each fuel step is one call
of the C, and the products inside the rung take one step less. The C has no fuel. `productIn_fuel` gives that each
fuel gives the same limbs. -/
def productIn (threshold : Nat) : Nat → List (BitVec 32) → List (BitVec 32) → List (BitVec 32)
  | 0, left, right => longProduct left right
  | fuel + 1, left, right =>
    if left.length < right.length then ordered threshold (productIn threshold fuel) right left
    else ordered threshold (productIn threshold fuel) left right

/-- With a `mult` that gives each product, `ordered` gives the product of a longer side and a shorter side. -/
theorem ordered_value (threshold : Nat) (h4 : 4 ≤ threshold)
    (mult : List (BitVec 32) → List (BitVec 32) → List (BitVec 32)) (hm : Multiplies mult)
    (longer shorter : List (BitVec 32))
    (hs : longer.length + shorter.length < 2 ^ 64) :
    (ordered threshold mult longer shorter).length = longer.length + shorter.length ∧
      value (ordered threshold mult longer shorter) = value longer * value shorter := by
  unfold ordered
  by_cases ht : shorter.length < threshold
  · simp only [ht, ↓reduceIte]
    exact longProduct_value longer shorter (by omega)
  · simp only [ht, ↓reduceIte]
    by_cases he : longer.length = shorter.length
    · simp only [he, ↓reduceIte]
      obtain ⟨kl, kv⟩ := karatsuba_value mult hm longer shorter shorter.length he rfl (by omega) (by omega)
      exact ⟨by rw [kl]; omega, kv⟩
    · simp only [he, ↓reduceIte]
      apply slicesRun_value mult hm longer shorter hs
      · simp
      · simp only [List.take_zero, value_replicate]
        simp [value]
      · have := Nat.le_mul_of_pos_right longer.length (show 0 < shorter.length by omega)
        omega

/-- The C asserts at build time that the threshold is at least 4. Then `limbs_product_in` gives the product of the two
sides, in as many limbs as the two sides have. -/
theorem productIn_value (threshold : Nat) (h4 : 4 ≤ threshold) : ∀ fuel, Multiplies (productIn threshold fuel) := by
  intro fuel
  induction fuel with
  | zero =>
    intro left right hs
    exact longProduct_value left right (by omega)
  | succ fuel ih =>
    intro left right hs
    simp only [productIn]
    by_cases hlt : left.length < right.length
    · simp only [hlt, ↓reduceIte]
      obtain ⟨ol, ov⟩ := ordered_value threshold h4 _ ih right left (by omega)
      exact ⟨by rw [ol]; omega, by rw [ov, Nat.mul_comm]⟩
    · simp only [hlt, ↓reduceIte]
      exact ordered_value threshold h4 _ ih left right hs

/-- Two magnitudes of one count and one value have the same limbs. -/
theorem value_inj : ∀ (first second : List (BitVec 32)), first.length = second.length →
    value first = value second → first = second
  | [], [], _, _ => rfl
  | [], _ :: _, hl, _ => by simp at hl
  | _ :: _, [], hl, _ => by simp at hl
  | a :: as, b :: bs, hl, hv => by
    simp only [value] at hv
    have ha := a.isLt
    have hb := b.isLt
    rw [two_32] at ha hb hv
    have e1 : a.toNat = b.toNat := by omega
    have e2 : value as = value bs := by omega
    rw [BitVec.eq_of_toNat_eq e1, value_inj as bs (by simp only [List.length_cons] at hl; omega) e2]

/-- Each fuel gives the same limbs of `limbs_product_in`. -/
theorem productIn_fuel (threshold : Nat) (h4 : 4 ≤ threshold) (first second : Nat) (left right : List (BitVec 32))
    (hs : left.length + right.length < 2 ^ 64) :
    productIn threshold first left right = productIn threshold second left right := by
  obtain ⟨l1, v1⟩ := productIn_value threshold h4 first left right hs
  obtain ⟨l2, v2⟩ := productIn_value threshold h4 second left right hs
  exact value_inj _ _ (by rw [l1, l2]) (by rw [v1, v2])

/-- `limbs_long_product` gives each product. -/
theorem longProduct_multiplies : Multiplies longProduct :=
  fun left right hs => longProduct_value left right (by omega)

end ExactTypes.Karatsuba
