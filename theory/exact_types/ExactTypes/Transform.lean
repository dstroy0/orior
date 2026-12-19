import ExactTypes.Fourier
import ExactTypes.Multiply

/-!
# exact_types, the product by the Fermat transform

`fermat_transform` multiplies two elements of the ring of `limbs` by a negacyclic convolution of their pieces.
`fermat_multiply` picks the transform, `limbs_product` or the special cases of the top limb. `transform_product` puts
a product in a ring large enough to hold it whole.

- `total_mul_total`, `total_mul_right`, `hits`, `cyclic`. The forward transforms, the products and the inverse
  transform give `2 ^ depth` times the cyclic convolution.
- `nega`, `wrap`, `negacyclic`. With `X ^ count = -1`, the product of two sums of pieces is the negacyclic sum.
- `dvd_small`, `same_small`, `belowZero`, `belowZero_iff`, `magnitude`. A coefficient that is small in the ring
  has one element, and the top bit of the element gives its sign.
- `addAt`, `addAt_value`. `limbs_accumulate` at an offset adds the shifted magnitude where the sum fits.
- `sgn`, `value_cut'`, `foldRun`, `foldRun_spec`. The fold of a sum into the ring, `n` bits at a time with signs in
  turn.
- `pieceOf`, `value_pieces`. The pieces of an element.
- `ceilLog`, `bitsCeilingLog`, `innerBitsOf`, `round_up`, `pow_dvd_of_le`, `pick_dvd`, `innerBits_spec`. The inner
  ring holds two pieces, the depth and 2 bits, in a multiple of the parts and of a limb.
- `weigh_spec`, `total_bound`, `term_bound`, `nega_bound`, `geometric`. The weighed pieces, and the sizes of the
  coefficients and their sums.
- `same_mul_both`, `fold_term`, `coefficient_spec`. Each coefficient after the shift back is the negacyclic
  coefficient of the pieces in the inner ring.
- `spread`, `spread_spec`. The coefficients go into a positive sum and a negative sum.
- `ringZero`, `pieceNum`, `weighed`, `points`, `allSome`, `products`, `coefficients`, `foldSums`, `transformCore`,
  `RingGives`, `forward_in`, `total_signs`, `pieces_value`, `pieceNum_bound`, `coefficient_small`,
  `transformCore_spec`. `fermat_transform` gives the product in the ring wherever it gives an element.
- `transformRun`, `transformRun_spec`, `top_cases`, `ringStep`, `Splits`, `ringStep_gives`, `ringMultiply`,
  `ringMultiply_gives`. `fermat_multiply` and its recursion give the product in the ring.
- `ladderCost`, `depthLoop`, `fermatCost`, `fermatDepth`, `depthLoop_inv`, `top_cost`, `fermatDepth_splits`. The
  depth of the cost model splits the limbs, and its inner ring is smaller than the ring.
- `ceilLog_bound`, `productLimbs`, `productLimbs_bounds`, `transformProduct`, `transformProduct_gives`, `gives_mono`,
  `transform_gives`, `multiply_meets_transform`. `transform_product` gives each product of sides of fewer than
  `2 ^ 56` limbs together. `orior_exact_multiply` with it meets its contract where the pool meets the work block.
-/

namespace ExactTypes.Transform

open ExactTypes.Limbs ExactTypes.Integer ExactTypes.Shift ExactTypes.Product ExactTypes.Karatsuba ExactTypes.Fermat
  ExactTypes.Fourier ExactTypes.Multiply

/-! ## The cyclic convolution -/

/-- A sum times a factor is the sum of the terms times the factor. -/
theorem total_mul_right (f : Nat → Int) (c : Int) (n : Nat) : total f n * c = total (fun k => f k * c) n := by
  rw [Int.mul_comm, ← total_mul]
  apply total_congr
  intro k _
  rw [Int.mul_comm]

/-- A product of two sums is the double sum of the products. -/
theorem total_mul_total (f g : Nat → Int) (n m : Nat) :
    total f n * total g m = total (fun i => total (fun j => f i * g j) m) n := by
  rw [total_mul_right]
  apply total_congr
  intro i _
  rw [← total_mul]

/-- `s + (D - 1) * j` is a multiple of `D` where `s` is `j` or `j + D`, for `s` below `2 * D` and `j` below `D`. -/
theorem hits (D s j : Nat) (hD : 0 < D) (hs : s < 2 * D) (hj : j < D) :
    (s + (D - 1) * j) % D = 0 ↔ (s = j ∨ s = j + D) := by
  have e : (D - 1) * j + j = D * j := by
    rw [Nat.sub_one_mul]
    have := Nat.le_mul_of_pos_left j hD
    omega
  constructor
  · intro h
    have h1 : (s + D * j) % D = j % D := by
      rw [show s + D * j = (s + (D - 1) * j) + j by omega, Nat.add_mod, h, Nat.zero_add, Nat.mod_mod]
    rw [Nat.add_mul_mod_self_left, Nat.mod_eq_of_lt hj] at h1
    by_cases c : s < D
    · left
      rw [Nat.mod_eq_of_lt c] at h1
      exact h1
    · right
      rw [Nat.mod_eq_sub_mod (by omega), Nat.mod_eq_of_lt (by omega)] at h1
      omega
  · rintro (h | h)
    · subst h
      rw [show s + (D - 1) * s = D * s by omega, Nat.mul_mod_right]
    · subst h
      rw [show j + D + (D - 1) * j = D * (j + 1) by rw [Nat.mul_add, Nat.mul_one]; omega, Nat.mul_mod_right]

/-- The forward transforms of `A` and `B` with the root `2 ^ r`, their products, and the inverse transform with the
root `2 ^ (2 * n - r)`. Element `j` is `2 ^ d` times the sum of `A m * B m'` over `m + m'` of `j` or `j + 2 ^ d`. -/
theorem cyclic (limbs d r : Nat) (hd : 1 ≤ d) (hr : r * 2 ^ d = 2 * (32 * limbs)) (A B : Nat → Int) (j : Nat)
    (hj : j < 2 ^ d) :
    Same limbs
      (total (fun k => total (fun m => A m * pw (r * m * k)) (2 ^ d) * total (fun m => B m * pw (r * m * k)) (2 ^ d) *
        pw ((2 * (32 * limbs) - r) * k * j)) (2 ^ d))
      (((2 ^ d : Nat) : Int) * total (fun m => total (fun m' =>
        if m + m' = j ∨ m + m' = j + 2 ^ d then A m * B m' else 0) (2 ^ d)) (2 ^ d)) := by
  have hD := Nat.two_pow_pos d
  have hr' : 2 * (32 * limbs) - r = r * (2 ^ d - 1) := by rw [Nat.mul_sub_one, hr]
  have e1 : ∀ k, total (fun m => A m * pw (r * m * k)) (2 ^ d) * total (fun m => B m * pw (r * m * k)) (2 ^ d) *
      pw ((2 * (32 * limbs) - r) * k * j) =
      total (fun m => total (fun m' => A m * B m' * pw (r * (m + m' + (2 ^ d - 1) * j) * k)) (2 ^ d)) (2 ^ d) := by
    intro k
    rw [total_mul_total, total_mul_right]
    apply total_congr
    intro m _
    rw [total_mul_right]
    apply total_congr
    intro m' _
    rw [hr', show r * (m + m' + (2 ^ d - 1) * j) * k = r * m * k + r * m' * k + r * (2 ^ d - 1) * k * j by grind,
      pw_add, pw_add]
    grind
  rw [total_congr _ _ _ (fun k _ => e1 k), total_swap]
  have e2 : ∀ m, total (fun k => total (fun m' => A m * B m' * pw (r * (m + m' + (2 ^ d - 1) * j) * k)) (2 ^ d))
      (2 ^ d) = total (fun m' => A m * B m' * total (fun k => pw (r * (m + m' + (2 ^ d - 1) * j) * k)) (2 ^ d))
      (2 ^ d) := by
    intro m
    rw [total_swap]
    apply total_congr
    intro m' _
    rw [total_mul]
  rw [total_congr _ _ _ (fun m _ => e2 m), ← total_mul]
  apply same_total
  intro m hm
  rw [← total_mul]
  apply same_total
  intro m' hm'
  have o := orthogonal limbs d r (m + m' + (2 ^ d - 1) * j) hd hr
  refine same_trans _ _ _ _ (same_mul limbs _ _ (A m * B m') o) (same_of_eq' limbs _ _ ?_)
  have h := hits (2 ^ d) (m + m') j hD (by omega) hj
  rw [show m + m' + (2 ^ d - 1) * j = m + m' + (2 ^ d - 1) * j from rfl]
  by_cases c : m + m' = j ∨ m + m' = j + 2 ^ d
  · rw [ite_eq_left (h.mpr c), ite_eq_left c]
    exact Int.mul_comm _ _
  · rw [ite_eq_right (fun x => c (h.mp x)), ite_eq_right c]
    simp

/-! ## The negacyclic product -/

/-- Coefficient `j` of the negacyclic product of `a` and `b` over `D` terms: the products over `m + m' = j`, less the
products over `m + m' = j + D`. -/
def nega (a b : Nat → Int) (D j : Nat) : Int :=
  total (fun m => a m * (if m ≤ j then b (j - m) else -b (j + D - m))) D

/-- With `X = 2 ^ e` and `X ^ D` of -1, the sum of `b m' * X ^ (m + m')` folds back into `D` terms. -/
theorem wrap (limbs D e m : Nat) (he : e * D = 32 * limbs) (hm : m < D) (b : Nat → Int) :
    Same limbs (total (fun m' => b m' * pw (e * (m + m'))) D)
      (total (fun j => (if m ≤ j then b (j - m) else -b (j + D - m)) * pw (e * j)) D) := by
  have s1 := total_append (fun m' => b m' * pw (e * (m + m'))) (D - m) m
  have s2 := total_append (fun j => (if m ≤ j then b (j - m) else -b (j + D - m)) * pw (e * j)) m (D - m)
  rw [show D - m + m = D by omega] at s1
  rw [show m + (D - m) = D by omega] at s2
  rw [s1, s2, Int.add_comm (total _ m)]
  apply same_add
  · apply same_of_eq'
    apply total_congr
    intro i _
    rw [ite_eq_left (Nat.le_add_right m i), Nat.add_sub_cancel_left]
  · apply same_total
    intro i hi
    rw [ite_eq_right (by omega), show D - m + i = i + D - m by omega,
      show e * (m + (i + D - m)) = 32 * limbs + e * i by rw [show m + (i + D - m) = D + i by omega, Nat.mul_add, he]]
    have h := same_mul limbs _ _ (b (i + D - m)) (same_pw_half limbs (e * i))
    rw [Int.mul_neg] at h
    rw [Int.neg_mul]
    exact h

/-- With `X = 2 ^ e` and `X ^ D` of -1, the product of the sums of `a m * X ^ m` and `b m * X ^ m` is the sum of the
negacyclic coefficients times `X ^ j`. -/
theorem negacyclic (limbs D e : Nat) (he : e * D = 32 * limbs) (a b : Nat → Int) :
    Same limbs (total (fun m => a m * pw (e * m)) D * total (fun m => b m * pw (e * m)) D)
      (total (fun j => nega a b D j * pw (e * j)) D) := by
  rw [total_mul_total]
  have inner : ∀ m, m < D → Same limbs (total (fun m' => a m * pw (e * m) * (b m' * pw (e * m'))) D)
      (total (fun j => a m * ((if m ≤ j then b (j - m) else -b (j + D - m)) * pw (e * j))) D) := by
    intro m hm
    have q : total (fun m' => a m * pw (e * m) * (b m' * pw (e * m'))) D =
        a m * total (fun m' => b m' * pw (e * (m + m'))) D := by
      rw [← total_mul]
      apply total_congr
      intro m' _
      rw [Nat.mul_add, pw_add]
      grind
    have r : total (fun j => a m * ((if m ≤ j then b (j - m) else -b (j + D - m)) * pw (e * j))) D =
        a m * total (fun j => (if m ≤ j then b (j - m) else -b (j + D - m)) * pw (e * j)) D := total_mul _ _ _
    rw [q, r]
    exact same_mul limbs _ _ _ (wrap limbs D e m he hm b)
  refine same_trans _ _ _ _ (same_total limbs _ _ D inner) (same_of_eq' limbs _ _ ?_)
  rw [total_swap]
  apply total_congr
  intro j _
  unfold nega
  rw [total_mul_right]
  apply total_congr
  intro m _
  grind

/-! ## The sign of a coefficient -/

/-- A multiple of `N` strictly between `-N` and `N` is 0. -/
theorem dvd_small (N z : Int) (hN : 0 < N) (h : N ∣ z) (h1 : -N < z) (h2 : z < N) : z = 0 := by
  obtain ⟨k, rfl⟩ := h
  rcases Int.lt_trichotomy k 0 with hk | hk | hk
  · have : N * k ≤ N * (-1) := Int.mul_le_mul_of_nonneg_left (by omega) (by omega)
    omega
  · rw [hk, Int.mul_zero]
  · have : N * 1 ≤ N * k := Int.mul_le_mul_of_nonneg_left (by omega) (by omega)
    omega

/-- An element and an integer from 0 up to `2 ^ n` that are the same in the ring are equal. -/
theorem same_small (limbs v : Nat) (c : Int) (hv : v ≤ 2 ^ (32 * limbs)) (hc0 : 0 ≤ c)
    (hc : c ≤ ((2 ^ (32 * limbs) : Nat) : Int)) (h : Same limbs v c) : (v : Int) = c := by
  unfold Same at h
  generalize 2 ^ (32 * limbs) = M at *
  have z := dvd_small _ _ (by omega) h (by omega) (by omega)
  omega

/-- The sign test of `fermat_transform`: the top limb is not 0, or the top bit of the limb below it is 1. -/
def belowZero (inner : Nat) (x : List (BitVec 32)) : Bool :=
  x.getD inner 0 != 0#32 || (x.getD (inner - 1) 0 >>> 31) != 0#32

/-- The top bit of a limb is 1 where the limb is `2 ^ 31` or more. -/
theorem top_bit (limb : BitVec 32) : ((limb >>> 31) != 0#32) = true ↔ 2 ^ 31 ≤ limb.toNat := by
  rw [bne_iff_ne, ne_eq, BitVec.toNat_eq, BitVec.toNat_ushiftRight, Nat.shiftRight_eq_div_pow]
  have := limb.isLt
  simp only [BitVec.toNat_ofNat, Nat.zero_mod]
  omega

/-- On an element of the ring, the sign test holds where the element is `2 ^ (n - 1)` or more. -/
theorem belowZero_iff (inner : Nat) (hi : 1 ≤ inner) (x : List (BitVec 32)) (hx : InRing inner x) :
    belowZero inner x = true ↔ 2 ^ (32 * inner - 1) ≤ value x := by
  have vt := value_top x inner hx.1
  have vs := value_take_succ x (inner - 1) (by rw [hx.1]; omega)
  rw [show inner - 1 + 1 = inner by omega] at vs
  have low := value_take_lt x (inner - 1) (by rw [hx.1]; omega)
  have p : 2 ^ (32 * inner - 1) = 2 ^ (32 * (inner - 1)) * 2 ^ 31 := by
    rw [← Nat.pow_add]
    congr 1
    omega
  have p2 : 2 ^ (32 * inner) = 2 ^ (32 * (inner - 1)) * 2 ^ 32 := by
    rw [← Nat.pow_add]
    congr 1
    omega
  unfold belowZero
  rw [Bool.or_eq_true, top_bit, p]
  have lt := (x.getD (inner - 1) 0).isLt
  by_cases ht : x.getD inner 0 = 0#32
  · have v0 : value x = value (x.take inner) := by
      rw [vt, ht]
      simp
    have f : (x.getD inner 0 != 0#32) = false := by
      rw [ht]
      rfl
    rw [f, v0, vs]
    simp only [Bool.false_eq_true, false_or]
    generalize 2 ^ (32 * (inner - 1)) = B at *
    generalize (x.getD (inner - 1) 0).toNat = L at *
    constructor
    · intro h
      have := Nat.mul_le_mul_left B h
      omega
    · intro h
      by_cases c : 2 ^ 31 ≤ L
      · exact c
      · have : B * L ≤ B * (2 ^ 31 - 1) := Nat.mul_le_mul_left B (by omega)
        rw [Nat.mul_sub_one] at this
        omega
  · have t1 : (x.getD inner 0 != 0#32) = true := bne_iff_ne.mpr ht
    have t2 : 1 ≤ (x.getD inner 0).toNat := by
      have : (x.getD inner 0).toNat ≠ 0 := fun e => ht (BitVec.eq_of_toNat_eq (by rw [e]; rfl))
      omega
    simp only [t1, true_or, true_iff]
    rw [vt]
    have h1 : 2 ^ (32 * inner) ≤ 2 ^ (32 * inner) * (x.getD inner 0).toNat := by
      have := Nat.mul_le_mul_left (2 ^ (32 * inner)) t2
      rwa [Nat.mul_one] at this
    have h2 : 2 ^ (32 * (inner - 1)) * 2 ^ 31 ≤ 2 ^ (32 * inner) := by
      rw [p2]
      exact Nat.mul_le_mul_left _ (by decide)
    omega

/-- An element that is the same as a coefficient below `2 ^ (n - 2)` in size. The sign test holds where the
coefficient is below 0. After the negation on the sign test, the element is the size of the coefficient. -/
theorem magnitude (inner : Nat) (hi : 1 ≤ inner) (x : List (BitVec 32)) (hx : InRing inner x) (c : Int)
    (hs : Same inner (value x) c) (hlo : -((2 ^ (32 * inner - 2) : Nat) : Int) < c)
    (hhi : c < ((2 ^ (32 * inner - 2) : Nat) : Int)) :
    (belowZero inner x = true ↔ c < 0) ∧ InRing inner (if belowZero inner x then ringNegate inner x else x) ∧
      ((value (if belowZero inner x then ringNegate inner x else x) : Nat) : Int) = if c < 0 then -c else c := by
  have bz := belowZero_iff inner hi x hx
  have p4 : 2 ^ (32 * inner) = 4 * 2 ^ (32 * inner - 2) := by
    rw [show 4 = 2 ^ 2 by rfl, ← Nat.pow_add]
    congr 1
    omega
  have p2 : 2 ^ (32 * inner - 1) = 2 * 2 ^ (32 * inner - 2) := by
    rw [← Nat.pow_succ']
    congr 1
    omega
  have p4i : ((2 ^ (32 * inner) : Nat) : Int) = 4 * ((2 ^ (32 * inner - 2) : Nat) : Int) := by
    rw [p4]
    omega
  have hv : ((value x : Nat) : Int) ≤ ((2 ^ (32 * inner) : Nat) : Int) := by exact_mod_cast hx.2
  rw [p2] at bz
  by_cases c0 : c < 0
  · have e : (value x : Int) = c + ((2 ^ (32 * inner) : Nat) : Int) + 1 := by
      unfold Same at hs
      have d := Int.dvd_sub hs (Int.dvd_refl ((2 ^ (32 * inner) + 1 : Nat) : Int))
      have z := dvd_small _ _ (by omega) d (by omega) (by omega)
      omega
    have big : 2 * 2 ^ (32 * inner - 2) ≤ value x := by omega
    have bt : belowZero inner x = true := bz.mpr big
    obtain ⟨n1, n2⟩ := ringNegate_spec inner x hx
    refine ⟨⟨fun _ => c0, fun _ => bt⟩, by simp only [bt, ↓reduceIte]; exact n1, ?_⟩
    simp only [bt, ↓reduceIte, c0]
    apply same_small inner _ _ n1.2 (by omega) (by omega)
    refine same_trans _ _ _ _ n2 (same_of_eq inner _ _ (-1) ?_)
    rw [e]
    omega
  · have e : (value x : Int) = c := same_small inner _ _ hx.2 (by omega) (by omega) hs
    have small : ¬ 2 * 2 ^ (32 * inner - 2) ≤ value x := by omega
    have bf : belowZero inner x = false := by
      cases h : belowZero inner x
      · rfl
      · exact absurd (bz.mp h) small
    refine ⟨⟨fun h => absurd h (by rw [bf]; decide), fun h => absurd h c0⟩,
      by simp only [bf, Bool.false_eq_true, ↓reduceIte]; exact hx, ?_⟩
    simp only [bf, Bool.false_eq_true, ↓reduceIte, c0]
    exact e

/-! ## The sums at an offset and the fold -/

/-- `limbs_accumulate` of `added` into the window of `sum` from `offset` to its end. -/
def addAt (sum : List (BitVec 32)) (offset : Nat) (added : List (BitVec 32)) : List (BitVec 32) :=
  sum.take offset ++ (accumulate (sum.drop offset) added).1

/-- Where the sum fits in its limbs, the add at an offset gives `sum + added * 2 ^ (32 * offset)`. -/
theorem addAt_value (sum added : List (BitVec 32)) (offset : Nat) (h : offset + added.length ≤ sum.length)
    (hb : value sum + value added * 2 ^ (32 * offset) < 2 ^ (32 * sum.length)) :
    (addAt sum offset added).length = sum.length ∧
      value (addAt sum offset added) = value sum + value added * 2 ^ (32 * offset) := by
  have dl : (sum.drop offset).length = sum.length - offset := List.length_drop
  obtain ⟨a1, a2, a3⟩ := accumulate_value (sum.drop offset) added (by rw [dl]; omega)
  have tl : (sum.take offset).length = offset := by rw [List.length_take]; omega
  have cut := value_cut sum offset (by omega)
  unfold addAt
  refine ⟨by rw [List.length_append, tl, a2, dl]; omega, ?_⟩
  rw [value_append, tl]
  rw [dl] at a3
  have pq : 2 ^ (32 * offset) * 2 ^ (32 * (sum.length - offset)) = 2 ^ (32 * sum.length) := by
    rw [← Nat.pow_add]
    congr 1
    omega
  have m := congrArg (fun z => 2 ^ (32 * offset) * z) a3
  simp only [Nat.mul_add] at m
  rw [← Nat.mul_assoc, pq] at m
  rw [Nat.mul_comm (value added)] at hb ⊢
  rcases (show (accumulate (sum.drop offset) added).2.toNat = 0 ∨ (accumulate (sum.drop offset) added).2.toNat = 1
    by omega) with c | c
  · rw [c, Nat.mul_zero, Nat.add_zero] at m
    omega
  · rw [c, Nat.mul_one] at m
    omega

/-- The sign of fold `index`: 1 at the even ones and -1 at the odd ones. -/
def sgn (index : Nat) : Int := if index % 2 = 0 then 1 else -1

/-- A magnitude is its first `k` limbs and the limbs after them times `2 ^ (32 * k)`, for each `k`. -/
theorem value_cut' (x : List (BitVec 32)) (k : Nat) :
    value x = value (x.take k) + 2 ^ (32 * k) * value (x.drop k) := by
  by_cases h : k ≤ x.length
  · exact value_cut x k h
  · rw [List.take_of_length_le (by omega), List.drop_of_length_le (by omega)]
    simp [value]

/-- The fold loop of `fermat_transform` on the limbs `rest` from chunk `index` on. Each chunk of `limbs` limbs and a
top of 0 goes into `into`, with an add at even chunks and a subtract at odd ones, since `2 ^ n` is -1. -/
def foldRun (limbs : Nat) : Nat → List (BitVec 32) → Nat → List (BitVec 32) → List (BitVec 32)
  | 0, _, _, into => into
  | fuel + 1, rest, index, into =>
    if rest = [] then into
    else
      foldRun limbs fuel (rest.drop limbs) (index + 1)
        (if index % 2 = 0 then
          ringAdd limbs into (rest.take limbs ++ List.replicate (limbs + 1 - (rest.take limbs).length) 0#32)
        else ringSubtract limbs into (rest.take limbs ++ List.replicate (limbs + 1 - (rest.take limbs).length) 0#32))

/-- With fuel for each limb, the fold keeps `into` in the ring and adds the signed limbs in the ring. -/
theorem foldRun_spec (limbs : Nat) (hl : 1 ≤ limbs) :
    ∀ fuel rest index into, rest.length ≤ fuel → InRing limbs into →
      InRing limbs (foldRun limbs fuel rest index into) ∧
        Same limbs (value (foldRun limbs fuel rest index into)) (value into + sgn index * value rest)
  | 0, rest, index, into, hr, hi => by
    have : rest = [] := List.eq_nil_of_length_eq_zero (by omega)
    subst this
    have h0 : ((value ([] : List (BitVec 32)) : Nat) : Int) = 0 := rfl
    simp only [foldRun]
    rw [h0, Int.mul_zero, Int.add_zero]
    exact ⟨hi, same_refl _ _⟩
  | fuel + 1, rest, index, into, hr, hi => by
    simp only [foldRun]
    by_cases e : rest = []
    · subst e
      have h0 : ((value ([] : List (BitVec 32)) : Nat) : Int) = 0 := rfl
      rw [ite_eq_left rfl, h0, Int.mul_zero, Int.add_zero]
      exact ⟨hi, same_refl _ _⟩
    · simp only [e, ↓reduceIte]
      have tl : (rest.take limbs).length ≤ limbs := by rw [List.length_take]; omega
      have cv : value (rest.take limbs ++ List.replicate (limbs + 1 - (rest.take limbs).length) 0#32) =
          value (rest.take limbs) := by rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero]
      have hc : InRing limbs (rest.take limbs ++ List.replicate (limbs + 1 - (rest.take limbs).length) 0#32) := by
        refine ⟨by rw [List.length_append, List.length_replicate]; omega, ?_⟩
        rw [cv]
        have := value_lt (rest.take limbs)
        have := Nat.pow_le_pow_right (show 0 < 2 by decide) (show 32 * (rest.take limbs).length ≤ 32 * limbs by omega)
        omega
      have len : rest.length ≠ 0 := fun h => e (List.eq_nil_of_length_eq_zero h)
      have dl : (rest.drop limbs).length ≤ fuel := by rw [List.length_drop]; omega
      have cut := value_cut' rest limbs
      have step : Same limbs (value rest) ((value (rest.take limbs) : Int) - value (rest.drop limbs)) := by
        apply same_of_eq limbs _ _ (value (rest.drop limbs))
        rw [cut]
        push_cast
        rw [Int.mul_add, Int.mul_one, Int.mul_comm]
        omega
      by_cases ev : index % 2 = 0
      · simp only [ev, ↓reduceIte]
        obtain ⟨a1, a2⟩ := ringAdd_spec limbs hl into _ hi hc
        obtain ⟨f1, f2⟩ := foldRun_spec limbs hl fuel (rest.drop limbs) (index + 1) _ dl a1
        refine ⟨f1, same_trans _ _ _ _ f2 ?_⟩
        rw [cv] at a2
        have s1 : sgn (index + 1) = -1 := by unfold sgn; rw [ite_eq_right (by omega)]
        have s0 : sgn index = 1 := by unfold sgn; rw [ite_eq_left ev]
        rw [s1, s0, Int.one_mul]
        have := same_add limbs _ _ _ _ a2 (same_refl limbs (-1 * (value (rest.drop limbs) : Int)))
        refine same_trans _ _ _ _ this ?_
        have st := same_add limbs _ _ _ _ (same_refl limbs (value into : Int)) (same_symm _ _ _ step)
        refine same_trans _ _ _ _ (same_of_eq' limbs _ _ ?_) st
        omega
      · simp only [ev, ↓reduceIte]
        obtain ⟨a1, a2⟩ := ringSubtract_spec limbs into _ hi hc
        obtain ⟨f1, f2⟩ := foldRun_spec limbs hl fuel (rest.drop limbs) (index + 1) _ dl a1
        refine ⟨f1, same_trans _ _ _ _ f2 ?_⟩
        rw [cv] at a2
        have s1 : sgn (index + 1) = 1 := by unfold sgn; rw [ite_eq_left (by omega)]
        have s0 : sgn index = -1 := by unfold sgn; rw [ite_eq_right ev]
        rw [s1, s0, Int.one_mul, Int.neg_one_mul, ← Int.sub_eq_add_neg]
        have := same_add limbs _ _ _ _ a2 (same_refl limbs (value (rest.drop limbs) : Int))
        refine same_trans _ _ _ _ this ?_
        have st := same_sub limbs _ _ _ _ (same_refl limbs (value into : Int)) (same_symm _ _ _ step)
        refine same_trans _ _ _ _ (same_of_eq' limbs _ _ ?_) st
        omega

/-! ## The pieces -/

/-- Piece `index` of `piece` limbs of `x`. -/
def pieceOf (x : List (BitVec 32)) (piece index : Nat) : List (BitVec 32) := (x.drop (index * piece)).take piece

/-- The first `count` pieces of `x` give its first `count * piece` limbs, as the sum of each piece times
`2 ^ (32 * piece * index)`. -/
theorem value_pieces (x : List (BitVec 32)) (piece : Nat) :
    ∀ count, (value (x.take (count * piece)) : Int) =
      total (fun i => (value (pieceOf x piece i) : Int) * pw (32 * piece * i)) count
  | 0 => by simp [total, value]
  | count + 1 => by
    simp only [total]
    rw [← value_pieces x piece count, Nat.add_mul, Nat.one_mul, List.take_add, value_append]
    unfold pieceOf pw
    by_cases h : count * piece ≤ x.length
    · rw [List.length_take, Nat.min_eq_left h]
      push_cast
      rw [show 32 * piece * count = 32 * (count * piece) by grind]
      grind
    · rw [List.drop_of_length_le (by omega), List.take_nil]
      simp [value]


/-! ## The size of the inner ring -/

/-- The loop of `bits_ceiling_log` after `fuel` steps from `power`: it steps up while `2 ^ power` is below
`value`. -/
def ceilLog (value : Nat) : Nat → Nat → Nat
  | 0, power => power
  | fuel + 1, power => if 2 ^ power < value then ceilLog value fuel (power + 1) else power

/-- `bits_ceiling_log`: the loop from 0, with a step for each unit of `value`. Since `2 ^ value` is at or above
`value`, the loop ends within these steps. -/
def bitsCeilingLog (value : Nat) : Nat := ceilLog value value 0

/-- `fermat_inner_bits`: the inner ring for pieces of `pieceBits` in `2 ^ depth` parts. It holds at least
`2 * pieceBits + depth + 2` bits. The bits round up to a multiple of the parts and of a limb. Past `baseLimbs` limbs,
the step grows to about the square root of the least bits. -/
def innerBitsOf (baseLimbs pieceBits depth : Nat) : Nat :=
  let least := 2 * pieceBits + depth + 2
  let parts := 2 ^ depth
  let tightStep := if 32 < parts then parts else 32
  let tight := (least + tightStep - 1) / tightStep * tightStep
  if tight / 32 ≤ baseLimbs then tight
  else
    let step := 32 * 2 ^ ((bitsCeilingLog least + 1) / 2)
    let wide := if step < parts then parts else step
    (least + wide - 1) / wide * wide

/-- A rounding up to a multiple of `step` is at or above `least` and a multiple of `step`. -/
theorem round_up (least step : Nat) (hs : 0 < step) :
    least ≤ (least + step - 1) / step * step ∧ ((least + step - 1) / step * step) % step = 0 := by
  refine ⟨?_, Nat.mul_mod_left _ _⟩
  have d := Nat.div_add_mod (least + step - 1) step
  have m := Nat.mod_lt (least + step - 1) hs
  rw [Nat.mul_comm]
  omega

/-- Of two powers of 2, the lower one divides the higher one. -/
theorem pow_dvd_of_le (a b : Nat) (h : 2 ^ a ≤ 2 ^ b) : 2 ^ a ∣ 2 ^ b := by
  apply Nat.pow_dvd_pow
  by_cases c : a ≤ b
  · exact c
  · have := Nat.pow_lt_pow_right (show 1 < 2 by decide) (show b < a by omega)
    omega

/-- The larger of two powers of 2 is a multiple of both. -/
theorem pick_dvd (d k : Nat) :
    2 ^ d ∣ (if 2 ^ k < 2 ^ d then 2 ^ d else 2 ^ k) ∧ 2 ^ k ∣ (if 2 ^ k < 2 ^ d then 2 ^ d else 2 ^ k) := by
  by_cases c : 2 ^ k < 2 ^ d
  · simp only [c, ↓reduceIte]
    exact ⟨Nat.dvd_refl _, pow_dvd_of_le k d (by omega)⟩
  · simp only [c, ↓reduceIte]
    exact ⟨pow_dvd_of_le d k (by omega), Nat.dvd_refl _⟩

/-- The inner ring holds at least `2 * pieceBits + depth + 2` bits, in a multiple of the parts and of a limb. -/
theorem innerBits_spec (baseLimbs pieceBits depth : Nat) :
    2 * pieceBits + depth + 2 ≤ innerBitsOf baseLimbs pieceBits depth ∧
      innerBitsOf baseLimbs pieceBits depth % 2 ^ depth = 0 ∧ innerBitsOf baseLimbs pieceBits depth % 32 = 0 := by
  unfold innerBitsOf
  simp only []
  have p32 : (32 : Nat) = 2 ^ 5 := rfl
  have of_step : ∀ s, 0 < s → 2 ^ depth ∣ s → 32 ∣ s →
      2 * pieceBits + depth + 2 ≤ (2 * pieceBits + depth + 2 + s - 1) / s * s ∧
        (2 * pieceBits + depth + 2 + s - 1) / s * s % 2 ^ depth = 0 ∧
        (2 * pieceBits + depth + 2 + s - 1) / s * s % 32 = 0 := by
    intro s hs h1 h2
    obtain ⟨r1, r2⟩ := round_up (2 * pieceBits + depth + 2) s hs
    have dv := Nat.dvd_of_mod_eq_zero r2
    exact ⟨r1, Nat.mod_eq_zero_of_dvd (Nat.dvd_trans h1 dv), Nat.mod_eq_zero_of_dvd (Nat.dvd_trans h2 dv)⟩
  have tight := pick_dvd depth 5
  rw [← p32] at tight
  have tpos : 0 < (if 32 < 2 ^ depth then 2 ^ depth else 32) := by split <;> omega
  have e : 32 * 2 ^ ((bitsCeilingLog (2 * pieceBits + depth + 2) + 1) / 2) =
      2 ^ (5 + (bitsCeilingLog (2 * pieceBits + depth + 2) + 1) / 2) := by
    rw [Nat.pow_add]
  have w := pick_dvd depth (5 + (bitsCeilingLog (2 * pieceBits + depth + 2) + 1) / 2)
  rw [← e] at w
  have w32 : 32 ∣ 32 * 2 ^ ((bitsCeilingLog (2 * pieceBits + depth + 2) + 1) / 2) := Nat.dvd_mul_right _ _
  have wpos : 0 < (if 32 * 2 ^ ((bitsCeilingLog (2 * pieceBits + depth + 2) + 1) / 2) < 2 ^ depth then 2 ^ depth
      else 32 * 2 ^ ((bitsCeilingLog (2 * pieceBits + depth + 2) + 1) / 2)) := by
    split
    · exact Nat.two_pow_pos _
    · rw [e]
      exact Nat.two_pow_pos _
  generalize (if 32 < 2 ^ depth then 2 ^ depth else 32) = ts at tight tpos ⊢
  generalize (if 32 * 2 ^ ((bitsCeilingLog (2 * pieceBits + depth + 2) + 1) / 2) < 2 ^ depth then 2 ^ depth
      else 32 * 2 ^ ((bitsCeilingLog (2 * pieceBits + depth + 2) + 1) / 2)) = ws at w wpos ⊢
  by_cases hb : (2 * pieceBits + depth + 2 + ts - 1) / ts * ts / 32 ≤ baseLimbs
  · simp only [hb, ↓reduceIte]
    exact of_step ts tpos tight.1 tight.2
  · simp only [hb, ↓reduceIte]
    exact of_step ws wpos w.1 (Nat.dvd_trans w32 w.2)

/-! ## The pieces in the inner ring -/

/-- A piece with zeros up to `inner + 1` limbs, times `2 ^ e`, is an element of the inner ring that is the same as
the piece times `2 ^ e`. -/
theorem weigh_spec (inner piece index e : Nat) (x : List (BitVec 32)) (hi : 1 ≤ inner) (hp : piece ≤ inner)
    (hx : (index + 1) * piece ≤ x.length) :
    InRing inner (ringShift inner (pieceOf x piece index ++ List.replicate (inner + 1 - piece) 0#32) e) ∧
      Same inner (value (ringShift inner (pieceOf x piece index ++ List.replicate (inner + 1 - piece) 0#32) e))
        ((value (pieceOf x piece index) : Int) * pw e) := by
  have pl : (pieceOf x piece index).length = piece := by
    unfold pieceOf
    rw [List.length_take, List.length_drop, Nat.add_mul, Nat.one_mul] at *
    omega
  have v : value (pieceOf x piece index ++ List.replicate (inner + 1 - piece) 0#32) =
      value (pieceOf x piece index) := by
    rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero]
  have hin : InRing inner (pieceOf x piece index ++ List.replicate (inner + 1 - piece) 0#32) := by
    refine ⟨by rw [List.length_append, List.length_replicate, pl]; omega, ?_⟩
    rw [v]
    have := value_lt (pieceOf x piece index)
    rw [pl] at this
    have := Nat.pow_le_pow_right (show 0 < 2 by decide) (show 32 * piece ≤ 32 * inner by omega)
    omega
  obtain ⟨s1, s2⟩ := ringShift_spec inner hi _ hin e
  rw [v, Int.natCast_mul] at s2
  exact ⟨s1, s2⟩

/-! ## The size of a coefficient -/

/-- A sum of terms from `-M` up to `M` is from `-(n * M)` up to `n * M`. -/
theorem total_bound (f : Nat → Int) (M : Int) :
    ∀ n, (∀ m, m < n → -M ≤ f m ∧ f m ≤ M) → -((n : Int) * M) ≤ total f n ∧ total f n ≤ (n : Int) * M
  | 0, _ => by simp [total]
  | n + 1, h => by
    obtain ⟨a, b⟩ := total_bound f M n (fun m hm => h m (by omega))
    obtain ⟨c, d⟩ := h n (by omega)
    simp only [total]
    push_cast
    rw [Int.add_mul, Int.one_mul]
    omega

/-- A product of a factor from 0 below `X` and a factor above `-X` and below `X` is at most `(X - 1) ^ 2` in
size. -/
theorem term_bound (a b X : Int) (ha0 : 0 ≤ a) (ha : a < X) (hb0 : -X < b) (hb : b < X) :
    -((X - 1) * (X - 1)) ≤ a * b ∧ a * b ≤ (X - 1) * (X - 1) := by
  by_cases c : 0 ≤ b
  · have u := Int.mul_le_mul (show a ≤ X - 1 by omega) (show b ≤ X - 1 by omega) c (by omega)
    have l := Int.mul_nonneg ha0 c
    have : 0 ≤ (X - 1) * (X - 1) := Int.mul_nonneg (by omega) (by omega)
    omega
  · have u := Int.mul_le_mul (show a ≤ X - 1 by omega) (show -b ≤ X - 1 by omega) (by omega) (by omega)
    have l := Int.mul_nonneg ha0 (show 0 ≤ -b by omega)
    rw [Int.mul_neg] at u l
    have : 0 ≤ (X - 1) * (X - 1) := Int.mul_nonneg (by omega) (by omega)
    omega

/-- A negacyclic coefficient of pieces below `X` is at most `D * (X - 1) ^ 2` in size. -/
theorem nega_bound (a b : Nat → Int) (D j : Nat) (X : Int) (ha : ∀ m, 0 ≤ a m ∧ a m < X)
    (hb : ∀ m, 0 ≤ b m ∧ b m < X) :
    -((D : Int) * ((X - 1) * (X - 1))) ≤ nega a b D j ∧ nega a b D j ≤ (D : Int) * ((X - 1) * (X - 1)) := by
  unfold nega
  apply total_bound
  intro m _
  obtain ⟨a0, a1⟩ := ha m
  split
  · obtain ⟨b0, b1⟩ := hb (j - m)
    exact term_bound _ _ _ a0 a1 (by omega) b1
  · obtain ⟨b0, b1⟩ := hb (j + D - m)
    exact term_bound _ _ _ a0 a1 (by omega) (by omega)

/-- A sum of `X ^ i` below `k` is below `X ^ k` for `X` of 2 or more. -/
theorem geometric (X : Nat) (hX : 2 ≤ X) : ∀ k, sumTo (fun i => X ^ i) k < X ^ k
  | 0 => by simp [sumTo]
  | k + 1 => by
    have ih := geometric X hX k
    simp only [sumTo]
    rw [Nat.pow_succ]
    have := Nat.mul_le_mul_left (X ^ k) hX
    omega


/-! ## The coefficients -/

/-- Two products of elements that are the same are the same. -/
theorem same_mul_both (limbs : Nat) (a b c d : Int) (h1 : Same limbs a b) (h2 : Same limbs c d) :
    Same limbs (a * c) (b * d) :=
  same_trans _ _ _ _ (same_mul_right limbs _ _ c h1) (same_mul limbs _ _ b h2)

/-- The fold of one term of the cyclic sum. With `X ^ D` of -1 for `X = 2 ^ w`, the products at `m + m'` of `j` or
`j + D` give `a m` times the negacyclic factor times `X ^ j`. -/
theorem fold_term (inner depth w : Nat) (hw : 32 * inner = 2 ^ depth * w) (xs ys : Nat → List (BitVec 32))
    (a b : Nat → Int) (ha : ∀ m, m < 2 ^ depth → Same inner (num xs m) (a m * pw (m * w)))
    (hb : ∀ m, m < 2 ^ depth → Same inner (num ys m) (b m * pw (m * w))) (j m : Nat) (hj : j < 2 ^ depth)
    (hm : m < 2 ^ depth) :
    Same inner (total (fun m' => if m + m' = j ∨ m + m' = j + 2 ^ depth then num xs m * num ys m' else 0) (2 ^ depth))
      (a m * ((if m ≤ j then b (j - m) else -b (j + 2 ^ depth - m)) * pw (j * w))) := by
  rw [total_single _ (if m ≤ j then j - m else j + 2 ^ depth - m) (2 ^ depth) (by split <;> omega)
    (fun k _ hk => by
      rw [ite_eq_right]
      intro c
      apply hk
      split <;> omega)]
  by_cases c : m ≤ j
  · simp only [c, ↓reduceIte, show m + (j - m) = j by omega, true_or]
    refine same_trans _ _ _ _ (same_mul_both _ _ _ _ _ (ha m hm) (hb (j - m) (by omega))) (same_of_eq' _ _ _ ?_)
    rw [show j * w = m * w + (j - m) * w by rw [← Nat.add_mul]; congr 1; omega, pw_add]
    grind
  · simp only [c, ↓reduceIte, show m + (j + 2 ^ depth - m) = j + 2 ^ depth by omega, or_true]
    refine same_trans _ _ _ _ (same_mul_both _ _ _ _ _ (ha m hm) (hb (j + 2 ^ depth - m) (by omega))) ?_
    have e : m * w + (j + 2 ^ depth - m) * w = 32 * inner + j * w := by
      rw [← Nat.add_mul, hw, show m + (j + 2 ^ depth - m) = 2 ^ depth + j by omega, Nat.add_mul]
    have h := same_mul inner _ _ (a m * b (j + 2 ^ depth - m)) (same_pw_half inner (j * w))
    rw [← e, pw_add] at h
    refine same_trans _ _ _ _ (same_of_eq' _ _ _ ?_) (same_trans _ _ _ _ h (same_of_eq' _ _ _ ?_))
    · grind
    · grind

/-- Coefficient `j` of `fermat_transform`. The forward transforms of the weighed pieces and their products come first.
The inverse transform and the shift back then give the negacyclic coefficient `j` of the pieces in the inner ring.
The products `ps`
are elements of the inner ring, and below `2 ^ depth` each is the product of the two transforms at its index. -/
theorem coefficient_spec (inner depth w : Nat) (hi : 1 ≤ inner) (hd : 1 ≤ depth) (hw : 32 * inner = 2 ^ depth * w)
    (xs ys : Nat → List (BitVec 32)) (hx : ∀ i, InRing inner (xs i)) (hy : ∀ i, InRing inner (ys i))
    (ps : Nat → List (BitVec 32)) (hp : ∀ i, InRing inner (ps i))
    (hps : ∀ i, i < 2 ^ depth →
      Same inner (num ps i) (num (fourier inner (2 * w) depth xs) i * num (fourier inner (2 * w) depth ys) i))
    (a b : Nat → Int) (ha : ∀ m, m < 2 ^ depth → Same inner (num xs m) (a m * pw (m * w)))
    (hb : ∀ m, m < 2 ^ depth → Same inner (num ys m) (b m * pw (m * w))) (j : Nat) (hj : j < 2 ^ depth) :
    InRing inner (ringShift inner (fourier inner (2 * (32 * inner) - 2 * w) depth ps j)
        ((2 * (2 * (32 * inner)) - depth - j * w) % (2 * (32 * inner)))) ∧
      Same inner (value (ringShift inner (fourier inner (2 * (32 * inner) - 2 * w) depth ps j)
        ((2 * (2 * (32 * inner)) - depth - j * w) % (2 * (32 * inner)))))
        (nega a b (2 ^ depth) j) := by
  have hD := Nat.two_pow_pos depth
  have hP2 : 2 ^ depth = 2 * 2 ^ (depth - 1) := by
    rw [← Nat.pow_succ']
    congr 1
    omega
  have hq1 : 2 * w * 2 ^ (depth - 1) = 2 * (32 * inner) * 0 + 32 * inner := by
    rw [hw, hP2]
    grind
  have hq2 : (2 * (32 * inner) - 2 * w) * 2 ^ (depth - 1) =
      2 * (32 * inner) * (2 ^ (depth - 1) - 1) + 32 * inner := by
    have hY : 2 * (w * 2 ^ (depth - 1)) = 32 * inner := by
      rw [hw, hP2]
      grind
    rw [Nat.sub_mul, Nat.mul_sub_one, Nat.mul_assoc 2 w]
    have := Nat.le_mul_of_pos_right (2 * (32 * inner)) (Nat.two_pow_pos (depth - 1))
    omega
  obtain ⟨f1, f2⟩ := fourier_spec inner (2 * w) depth 0 hi hq1 xs hx
  obtain ⟨g1, g2⟩ := fourier_spec inner (2 * w) depth 0 hi hq1 ys hy
  obtain ⟨k1, k2⟩ := fourier_spec inner (2 * (32 * inner) - 2 * w) depth (2 ^ (depth - 1) - 1) hi hq2 _ hp
  have s1 := k2 j hj
  have s2 : Same inner (total (fun m => num ps m * pw ((2 * (32 * inner) - 2 * w) * m * j)) (2 ^ depth))
      (total (fun k => total (fun m => num xs m * pw (2 * w * m * k)) (2 ^ depth) *
        total (fun m => num ys m * pw (2 * w * m * k)) (2 ^ depth) * pw ((2 * (32 * inner) - 2 * w) * k * j))
        (2 ^ depth)) := by
    apply same_total
    intro k hk
    apply same_mul_right
    exact same_trans _ _ _ _ (hps k hk) (same_mul_both _ _ _ _ _ (f2 k hk) (g2 k hk))
  have hr : 2 * w * 2 ^ depth = 2 * (32 * inner) := by
    rw [hw]
    grind
  have s3 := cyclic inner depth (2 * w) hd hr (num xs) (num ys) j hj
  have s4 : Same inner (((2 ^ depth : Nat) : Int) * total (fun m => total (fun m' =>
      if m + m' = j ∨ m + m' = j + 2 ^ depth then num xs m * num ys m' else 0) (2 ^ depth)) (2 ^ depth))
      (((2 ^ depth : Nat) : Int) * (nega a b (2 ^ depth) j * pw (j * w))) := by
    apply same_mul
    unfold nega
    rw [total_mul_right]
    refine same_trans _ _ _ _
      (same_total inner _ _ _ (fun m hm => fold_term inner depth w hw xs ys a b ha hb j m hj hm))
      (same_of_eq' _ _ _ ?_)
    apply total_congr
    intro m _
    rw [Int.mul_assoc]
  have back := same_trans _ _ _ _ s1 (same_trans _ _ _ _ s2 (same_trans _ _ _ _ s3 s4))
  obtain ⟨r1, r2⟩ := ringShift_spec inner hi _ (k1 j) ((2 * (2 * (32 * inner)) - depth - j * w) % (2 * (32 * inner)))
  rw [Int.natCast_mul] at r2
  refine ⟨r1, same_trans _ _ _ _ r2 ?_⟩
  have sb := same_mul_right inner _ _ (pw ((2 * (2 * (32 * inner)) - depth - j * w) % (2 * (32 * inner)))) back
  refine same_trans _ _ _ _ sb ?_
  have wpos : 0 < w := by
    rcases Nat.eq_zero_or_pos w with h | h
    · subst h
      omega
    · exact h
  have jw : j * w < 32 * inner := by
    rw [hw]
    exact Nat.mul_lt_mul_of_pos_right hj wpos
  have dl : depth < 32 * inner := by
    have := Nat.lt_two_pow_self (n := depth)
    have : 2 ^ depth ≤ 32 * inner := by
      rw [hw]
      exact Nat.le_mul_of_pos_right _ wpos
    omega
  have ex : depth + j * w + (2 * (2 * (32 * inner)) - depth - j * w) % (2 * (32 * inner)) =
      2 * (32 * inner) * (2 - (2 * (2 * (32 * inner)) - depth - j * w) / (2 * (32 * inner))) + 0 := by
    have d := Nat.div_add_mod (2 * (2 * (32 * inner)) - depth - j * w) (2 * (32 * inner))
    rw [Nat.mul_sub, Nat.add_zero]
    generalize (2 * (2 * (32 * inner)) - depth - j * w) / (2 * (32 * inner)) = q at d ⊢
    have : 2 * (32 * inner) * q ≤ 2 * (2 * (32 * inner)) := by omega
    omega
  have one := same_pw_cycle inner 0 (2 - (2 * (2 * (32 * inner)) - depth - j * w) / (2 * (32 * inner)))
  rw [← ex] at one
  have m := same_mul inner _ _ (nega a b (2 ^ depth) j) one
  have p0 : pw 0 = 1 := rfl
  rw [pw_add, pw_add, p0, Int.mul_one] at m
  refine same_trans _ _ _ _ (same_of_eq' _ _ _ ?_) m
  unfold pw
  grind

/-! ## The sums of the coefficients -/

/-- The loop over the coefficients in `fermat_transform`, after `k` of them. A coefficient with the sign test goes,
negated, into the negative sum at limb `index * piece`, and the others go into the positive sum. -/
def spread (inner piece : Nat) (coefficient : Nat → List (BitVec 32)) :
    Nat → List (BitVec 32) × List (BitVec 32) → List (BitVec 32) × List (BitVec 32)
  | 0, sums => sums
  | index + 1, sums =>
    if belowZero inner (coefficient index) then
      ((spread inner piece coefficient index sums).1,
        addAt (spread inner piece coefficient index sums).2 (index * piece) (ringNegate inner (coefficient index)))
    else
      (addAt (spread inner piece coefficient index sums).1 (index * piece) (coefficient index),
        (spread inner piece coefficient index sums).2)

/-- The coefficients fit, and each has the weight `2 ^ (32 * piece * index)`. The loop gives the sum of the
coefficients at or above 0, and the sum of the negatives of the others. -/
theorem spread_spec (inner piece total count : Nat) (hi : 1 ≤ inner) (hp : 1 ≤ piece)
    (coefficient : Nat → List (BitVec 32)) (c : Nat → Int)
    (hc : ∀ i, i < count → InRing inner (coefficient i) ∧ Same inner (value (coefficient i)) (c i) ∧
      -((2 ^ (32 * inner - 2) : Nat) : Int) < c i ∧ c i < ((2 ^ (32 * inner - 2) : Nat) : Int))
    (hroom : ∀ i, i < count → i * piece + (inner + 1) ≤ total)
    (hfit : 2 ^ (32 * inner - 2) * (2 ^ (32 * piece)) ^ count ≤ 2 ^ (32 * total)) :
    ∀ k, k ≤ count →
      (spread inner piece coefficient k (List.replicate total 0#32, List.replicate total 0#32)).1.length = total ∧
      (spread inner piece coefficient k (List.replicate total 0#32, List.replicate total 0#32)).2.length = total ∧
      (value (spread inner piece coefficient k (List.replicate total 0#32, List.replicate total 0#32)).1 : Int) =
        Fourier.total (fun i => if c i < 0 then 0 else c i * pw (32 * piece * i)) k ∧
      (value (spread inner piece coefficient k (List.replicate total 0#32, List.replicate total 0#32)).2 : Int) =
        Fourier.total (fun i => if c i < 0 then -c i * pw (32 * piece * i) else 0) k ∧
      value (spread inner piece coefficient k (List.replicate total 0#32, List.replicate total 0#32)).1 +
        value (spread inner piece coefficient k (List.replicate total 0#32, List.replicate total 0#32)).2 ≤
        (2 ^ (32 * inner - 2) - 1) * sumTo (fun i => (2 ^ (32 * piece)) ^ i) k
  | 0, _ => by
    simp [spread, value_replicate, Fourier.total, sumTo]
  | k + 1, hk => by
    obtain ⟨l1, l2, v1, v2, bd⟩ := spread_spec inner piece total count hi hp coefficient c hc hroom hfit k (by omega)
    obtain ⟨ci, cs, clo, chi⟩ := hc k (by omega)
    obtain ⟨m1, m2, m3⟩ := magnitude inner hi _ ci (c k) cs clo chi
    have X2 : 2 ≤ 2 ^ (32 * piece) := by
      have := Nat.pow_le_pow_right (show 0 < 2 by decide) (show 1 ≤ 32 * piece by omega)
      simpa using this
    have geo := geometric (2 ^ (32 * piece)) X2 (k + 1)
    have up : (2 ^ (32 * piece)) ^ (k + 1) ≤ (2 ^ (32 * piece)) ^ count :=
      Nat.pow_le_pow_right (by omega) hk
    have sz : value (if belowZero inner (coefficient k) then ringNegate inner (coefficient k) else coefficient k) ≤
        2 ^ (32 * inner - 2) - 1 := by
      revert m3
      generalize value (if belowZero inner (coefficient k) then ringNegate inner (coefficient k)
        else coefficient k) = V
      generalize 2 ^ (32 * inner - 2) = B at clo chi ⊢
      intro m3
      split at m3 <;> omega
    have pk : 2 ^ (32 * (k * piece)) = (2 ^ (32 * piece)) ^ k := by
      rw [← Nat.pow_mul]
      congr 1
      grind
    have step : sumTo (fun i => (2 ^ (32 * piece)) ^ i) (k + 1) =
        sumTo (fun i => (2 ^ (32 * piece)) ^ i) k + (2 ^ (32 * piece)) ^ k := rfl
    have Bpos := Nat.two_pow_pos (32 * inner - 2)
    have mulb : (2 ^ (32 * inner - 2) - 1) * sumTo (fun i => (2 ^ (32 * piece)) ^ i) (k + 1) <
        2 ^ (32 * total) := by
      have a := Nat.mul_le_mul_right (sumTo (fun i => (2 ^ (32 * piece)) ^ i) (k + 1))
        (show 2 ^ (32 * inner - 2) - 1 ≤ 2 ^ (32 * inner - 2) by omega)
      have b := Nat.mul_lt_mul_of_pos_left geo Bpos
      have c := Nat.mul_le_mul_left (2 ^ (32 * inner - 2)) up
      omega
    have term : value (if belowZero inner (coefficient k) then ringNegate inner (coefficient k) else coefficient k) *
        2 ^ (32 * (k * piece)) ≤ (2 ^ (32 * inner - 2) - 1) * (2 ^ (32 * piece)) ^ k := by
      rw [pk]
      exact Nat.mul_le_mul_right _ sz
    rw [step, Nat.mul_add] at mulb
    have hpk : 32 * piece * k = 32 * (k * piece) := by grind
    by_cases bz : belowZero inner (coefficient k) = true
    · simp only [bz, ↓reduceIte] at m2 m3 term ⊢
      have cneg : c k < 0 := m1.mp bz
      obtain ⟨a1, a2⟩ := addAt_value (spread inner piece coefficient k (List.replicate total 0#32,
        List.replicate total 0#32)).2 (ringNegate inner (coefficient k)) (k * piece)
        (by rw [m2.1, l2]; exact hroom k (by omega)) (by rw [l2]; omega)
      simp only [spread, bz, ↓reduceIte]
      refine ⟨l1, by rw [a1, l2], ?_, ?_, ?_⟩
      · rw [v1]
        simp only [Fourier.total, cneg, ↓reduceIte, Int.add_zero]
      · rw [a2, Int.natCast_add, Int.natCast_mul, v2, m3]
        simp only [Fourier.total, cneg, ↓reduceIte]
        unfold pw
        rw [hpk]
      · rw [a2, step, Nat.mul_add]
        omega
    · have bf : belowZero inner (coefficient k) = false := by
        cases h : belowZero inner (coefficient k)
        · rfl
        · exact absurd h bz
      simp only [bf, Bool.false_eq_true, ↓reduceIte] at m3 term ⊢
      have cpos : ¬ c k < 0 := fun h => bz (m1.mpr h)
      obtain ⟨a1, a2⟩ := addAt_value (spread inner piece coefficient k (List.replicate total 0#32,
        List.replicate total 0#32)).1 (coefficient k) (k * piece)
        (by rw [ci.1, l1]; exact hroom k (by omega)) (by rw [l1]; omega)
      simp only [spread, bf, Bool.false_eq_true, ↓reduceIte]
      refine ⟨by rw [a1, l1], l2, ?_, ?_, ?_⟩
      · rw [a2, Int.natCast_add, Int.natCast_mul, v1, m3]
        simp only [Fourier.total, cpos, ↓reduceIte]
        unfold pw
        rw [hpk]
      · rw [v2]
        simp only [Fourier.total, cpos, ↓reduceIte, Int.add_zero]
      · rw [a2, step, Nat.mul_add]
        omega


/-! ## The transform -/

/-- An element of zeros in the ring of `inner` limbs. -/
def ringZero (inner : Nat) : List (BitVec 32) := List.replicate (inner + 1) 0#32

/-- An element of zeros is in the ring. -/
theorem ringZero_in (inner : Nat) : InRing inner (ringZero inner) := by
  unfold ringZero
  exact ⟨List.length_replicate, by rw [value_replicate]; exact Nat.zero_le _⟩

/-- A piece of an element as an integer. -/
def pieceNum (x : List (BitVec 32)) (piece index : Nat) : Int := (value (pieceOf x piece index) : Int)

/-- The weighed pieces of `fermat_transform`. Piece `index` of `x` has zeros up to `inner + 1` limbs, and the shift
multiplies it by `2 ^ (index * w)`. Past the `count` pieces, the element is 0. -/
def weighed (inner piece count w : Nat) (x : List (BitVec 32)) (index : Nat) : List (BitVec 32) :=
  if index < count then ringShift inner (pieceOf x piece index ++ List.replicate (inner + 1 - piece) 0#32) (index * w)
  else ringZero inner

/-- The products of the forward transforms of the weighed pieces of `left` and `right`, by `mult` in the ring of
`inner` limbs. `none` is a product that `mult` refuses. -/
def points (mult : Nat → List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32)))
    (inner root depth piece w : Nat) (left right : List (BitVec 32)) (index : Nat) : Option (List (BitVec 32)) :=
  mult inner (fourier inner root depth (weighed inner piece (2 ^ depth) w left) index)
    (fourier inner root depth (weighed inner piece (2 ^ depth) w right) index)

/-- `allSome points n`: each of the first `n` products exists. -/
def allSome (points : Nat → Option (List (BitVec 32))) : Nat → Bool
  | 0 => true
  | n + 1 => allSome points n && (points n).isSome

/-- Where `allSome` holds, each of the first `n` products exists. -/
theorem allSome_spec (points : Nat → Option (List (BitVec 32))) :
    ∀ n, allSome points n = true → ∀ i, i < n → ∃ p, points i = some p
  | 0, _, i, hi => absurd hi (Nat.not_lt_zero i)
  | n + 1, h, i, hi => by
    simp only [allSome, Bool.and_eq_true] at h
    by_cases e : i = n
    · subst e
      exact Option.isSome_iff_exists.mp h.2
    · exact allSome_spec points n h.1 i (by omega)

/-- The array of the products. Below `count`, the product at the index, and past it 0. -/
def products (inner count : Nat) (points : Nat → Option (List (BitVec 32))) (index : Nat) : List (BitVec 32) :=
  if index < count then (points index).getD (ringZero inner) else ringZero inner

/-- The coefficients of `fermat_transform`: the inverse transform by the root `cycle - root`, then the shift back by
`(2 * cycle - depth - index * w) % cycle` bits. -/
def coefficients (inner depth w root cycle : Nat) (ps : Nat → List (BitVec 32)) (index : Nat) : List (BitVec 32) :=
  ringShift inner (fourier inner (cycle - root) depth ps index) ((2 * cycle - depth - index * w) % cycle)

/-- The fold of the two sums into the ring of `limbs`, and the difference of the two folds. -/
def foldSums (limbs total : Nat) (sums : List (BitVec 32) × List (BitVec 32)) : List (BitVec 32) :=
  ringSubtract limbs (foldRun limbs total sums.1 0 (ringZero limbs)) (foldRun limbs total sums.2 0 (ringZero limbs))

/-- `fermat_transform` on the ring of `limbs` in `2 ^ depth` pieces. The inner ring has `inner` limbs, the weight
step is `w` bits, the root is `root` bits and the cycle is `cycle` bits. `met` tells if the pool meets the work
blocks. A refused product gives `none`. -/
def transformCore (mult : Nat → List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32))) (met : Bool)
    (limbs depth inner w root cycle : Nat) (left right : List (BitVec 32)) : Option (List (BitVec 32)) :=
  if met && allSome (points mult inner root depth (limbs / 2 ^ depth) w left right) (2 ^ depth) then
    some (foldSums limbs (limbs + (inner + 1) + 1)
      (spread inner (limbs / 2 ^ depth)
        (coefficients inner depth w root cycle
          (products inner (2 ^ depth) (points mult inner root depth (limbs / 2 ^ depth) w left right)))
        (2 ^ depth) (List.replicate (limbs + (inner + 1) + 1) 0#32, List.replicate (limbs + (inner + 1) + 1) 0#32)))
  else none

/-- A multiplier in the rings keeps the elements in the ring and gives their product in the ring, wherever it gives
an element. -/
def RingGives (mult : Nat → List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32))) : Prop :=
  ∀ limbs left right result, 2 * limbs < 2 ^ 64 → InRing limbs left → InRing limbs right →
    mult limbs left right = some result →
      InRing limbs result ∧ Same limbs (value result) ((value left : Int) * value right)

/-- The forward transform by the root `2 * w` keeps the elements in the ring. -/
theorem forward_in (inner depth w : Nat) (hi : 1 ≤ inner) (hd : 1 ≤ depth) (hw : 32 * inner = 2 ^ depth * w)
    (xs : Nat → List (BitVec 32)) (hx : ∀ i, InRing inner (xs i)) :
    ∀ i, InRing inner (fourier inner (2 * w) depth xs i) := by
  have hP2 : 2 ^ depth = 2 * 2 ^ (depth - 1) := by
    rw [← Nat.pow_succ']
    congr 1
    omega
  have hq1 : 2 * w * 2 ^ (depth - 1) = 2 * (32 * inner) * 0 + 32 * inner := by
    rw [hw, hP2]
    grind
  exact (fourier_spec inner (2 * w) depth 0 hi hq1 xs hx).1

/-- The terms at or above 0 less the negatives of the others give the whole sum. -/
theorem total_signs (c : Nat → Int) (e : Nat) : ∀ n,
    total (fun i => if c i < 0 then 0 else c i * pw (e * i)) n -
      total (fun i => if c i < 0 then -c i * pw (e * i) else 0) n = total (fun i => c i * pw (e * i)) n
  | 0 => by simp [total]
  | n + 1 => by
    have ih := total_signs c e n
    simp only [total]
    by_cases h : c n < 0
    · simp only [h, ↓reduceIte]
      rw [Int.neg_mul]
      generalize c n * pw (e * n) = t
      omega
    · simp only [h, ↓reduceIte]
      generalize c n * pw (e * n) = t
      omega

/-- The pieces of an element below `2 ^ (32 * limbs)`, times their weights, give the element. -/
theorem pieces_value (x : List (BitVec 32)) (limbs piece count : Nat) (hc : count * piece = limbs)
    (hx : x.length = limbs + 1) (hx0 : value x < 2 ^ (32 * limbs)) :
    total (fun m => pieceNum x piece m * pw (32 * piece * m)) count = (value x : Int) := by
  unfold pieceNum
  rw [← value_pieces x piece count, hc]
  have t := value_top x limbs hx
  by_cases t0 : (x.getD limbs 0).toNat = 0
  · rw [t0, Nat.mul_zero, Nat.add_zero] at t
    rw [t]
  · have := Nat.le_mul_of_pos_right (2 ^ (32 * limbs)) (Nat.pos_of_ne_zero t0)
    generalize 2 ^ (32 * limbs) * (x.getD limbs 0).toNat = q at t this
    omega

/-- A piece is from 0 up to below `2 ^ (32 * piece)`. -/
theorem pieceNum_bound (x : List (BitVec 32)) (piece m : Nat) :
    0 ≤ pieceNum x piece m ∧ pieceNum x piece m < ((2 ^ (32 * piece) : Nat) : Int) := by
  unfold pieceNum pieceOf
  have v := value_lt ((x.drop (m * piece)).take piece)
  have l := List.length_take_le piece (x.drop (m * piece))
  have p := Nat.pow_le_pow_right (show 0 < 2 by decide)
    (show 32 * ((x.drop (m * piece)).take piece).length ≤ 32 * piece by omega)
  generalize 2 ^ (32 * ((x.drop (m * piece)).take piece).length) = Y at v p
  generalize 2 ^ (32 * piece) = X at p ⊢
  omega

/-- The coefficients of pieces of `32 * piece` bits in `2 ^ depth` parts fit in the inner ring with two bits to
spare. -/
theorem coefficient_small (inner depth piece : Nat) (hroom : 2 * (32 * piece) + depth + 2 ≤ 32 * inner)
    (left right : List (BitVec 32)) (j : Nat) :
    -((2 ^ (32 * inner - 2) : Nat) : Int) < nega (pieceNum left piece) (pieceNum right piece) (2 ^ depth) j ∧
      nega (pieceNum left piece) (pieceNum right piece) (2 ^ depth) j < ((2 ^ (32 * inner - 2) : Nat) : Int) := by
  obtain ⟨lo, hi⟩ := nega_bound (pieceNum left piece) (pieceNum right piece) (2 ^ depth) j _
    (pieceNum_bound left piece) (pieceNum_bound right piece)
  have hD := Nat.two_pow_pos depth
  have X1 := Nat.two_pow_pos (32 * piece)
  have key : 2 ^ depth * ((2 ^ (32 * piece) - 1) * (2 ^ (32 * piece) - 1)) < 2 ^ (32 * inner - 2) := by
    have sq : (2 ^ (32 * piece) - 1) * (2 ^ (32 * piece) - 1) < 2 ^ (32 * piece) * 2 ^ (32 * piece) :=
      Nat.mul_self_lt_mul_self (by omega)
    have e : 2 ^ depth * (2 ^ (32 * piece) * 2 ^ (32 * piece)) = 2 ^ (depth + 2 * (32 * piece)) := by
      rw [← Nat.pow_add, ← Nat.pow_add]
      congr 1
      omega
    have le : 2 ^ (depth + 2 * (32 * piece)) ≤ 2 ^ (32 * inner - 2) := Nat.pow_le_pow_right (by decide) (by omega)
    exact Nat.lt_of_lt_of_le (Nat.mul_lt_mul_of_pos_left sq hD) (by rw [e]; exact le)
  generalize 2 ^ (32 * piece) = X at X1 key lo hi
  generalize 2 ^ (32 * inner - 2) = B at key ⊢
  generalize 2 ^ depth = D at key lo hi
  obtain ⟨Y, rfl⟩ : ∃ Y, X = Y + 1 := ⟨X - 1, by omega⟩
  rw [Nat.add_sub_cancel] at key
  have K : ((D * (Y * Y) : Nat) : Int) < (B : Int) := by exact_mod_cast key
  rw [Int.natCast_mul, Int.natCast_mul] at K
  have e1 : ((Y : Nat) : Int) + ((1 : Nat) : Int) - 1 = ((Y : Nat) : Int) := by omega
  rw [Int.natCast_add, e1] at lo hi
  generalize ((D : Nat) : Int) * (((Y : Nat) : Int) * ((Y : Nat) : Int)) = Q at K lo hi
  omega

/-- `fermat_transform` gives an element of the ring that is the same as the product of two elements below
`2 ^ (32 * limbs)`, wherever it gives an element. The `2 ^ depth` parts divide the limbs, and the inner ring holds
`2 * 32 * piece + depth + 2` bits. -/
theorem transformCore_spec (mult : Nat → List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32)))
    (hm : RingGives mult) (met : Bool) (limbs depth inner w : Nat) (hl : 1 ≤ limbs) (hd : 1 ≤ depth)
    (hs : limbs % 2 ^ depth = 0) (hw : 32 * inner = 2 ^ depth * w)
    (hroom : 2 * (32 * (limbs / 2 ^ depth)) + depth + 2 ≤ 32 * inner) (hsmall : 2 * inner < 2 ^ 64)
    (left right : List (BitVec 32)) (hL : InRing limbs left) (hR : InRing limbs right)
    (hL0 : value left < 2 ^ (32 * limbs)) (hR0 : value right < 2 ^ (32 * limbs)) (result : List (BitVec 32))
    (h : transformCore mult met limbs depth inner w (2 * w) (2 * (32 * inner)) left right = some result) :
    InRing limbs result ∧ Same limbs (value result) ((value left : Int) * value right) := by
  have hDP : 2 ^ depth * (limbs / 2 ^ depth) = limbs := Nat.mul_div_cancel' (Nat.dvd_of_mod_eq_zero hs)
  unfold transformCore at h
  generalize limbs / 2 ^ depth = piece at hDP hroom h
  have hD := Nat.two_pow_pos depth
  have hi : 1 ≤ inner := by omega
  have hp1 : 1 ≤ piece := by
    rcases Nat.eq_zero_or_pos piece with e | e
    · rw [e, Nat.mul_zero] at hDP
      omega
    · exact e
  have hpi : piece ≤ inner := by omega
  have wx : ∀ x : List (BitVec 32), InRing limbs x →
      (∀ i, InRing inner (weighed inner piece (2 ^ depth) w x i)) ∧
        ∀ m, m < 2 ^ depth →
          Same inner (num (weighed inner piece (2 ^ depth) w x) m) (pieceNum x piece m * pw (m * w)) := by
    intro x hx
    have hlen : ∀ m, m < 2 ^ depth → (m + 1) * piece ≤ x.length := by
      intro m hm
      rw [hx.1]
      exact Nat.le_trans (Nat.mul_le_mul_right piece (show m + 1 ≤ 2 ^ depth by omega)) (by rw [hDP]; omega)
    refine ⟨fun i => ?_, fun m hm => ?_⟩
    · unfold weighed
      by_cases c : i < 2 ^ depth
      · simp only [c, ↓reduceIte]
        exact (weigh_spec inner piece i (i * w) x hi hpi (hlen i c)).1
      · simp only [c, ↓reduceIte]
        exact ringZero_in inner
    · unfold num weighed pieceNum
      simp only [hm, ↓reduceIte]
      exact (weigh_spec inner piece m (m * w) x hi hpi (hlen m hm)).2
  obtain ⟨x1, x2⟩ := wx left hL
  obtain ⟨y1, y2⟩ := wx right hR
  have fx := forward_in inner depth w hi hd hw _ x1
  have fy := forward_in inner depth w hi hd hw _ y1
  split at h
  · rename_i hc
    simp only [Bool.and_eq_true] at hc
    have hall := allSome_spec _ _ hc.2
    simp only [Option.some.injEq] at h
    subst h
    have pt : ∀ i, i < 2 ^ depth → ∃ p,
        mult inner (fourier inner (2 * w) depth (weighed inner piece (2 ^ depth) w left) i)
          (fourier inner (2 * w) depth (weighed inner piece (2 ^ depth) w right) i) = some p ∧
        products inner (2 ^ depth) (points mult inner (2 * w) depth piece w left right) i = p := by
      intro i c
      obtain ⟨p, hp⟩ := hall i c
      refine ⟨p, hp, ?_⟩
      unfold products
      rw [ite_eq_left_iff.mpr (fun n => absurd c n), hp, Option.getD_some]
    have hps1 : ∀ i,
        InRing inner (products inner (2 ^ depth) (points mult inner (2 * w) depth piece w left right) i) := by
      intro i
      by_cases c : i < 2 ^ depth
      · obtain ⟨p, hp, e⟩ := pt i c
        rw [e]
        exact (hm inner _ _ p hsmall (fx i) (fy i) hp).1
      · unfold products
        simp only [c, ↓reduceIte]
        exact ringZero_in inner
    have hps2 : ∀ i, i < 2 ^ depth →
        Same inner (num (products inner (2 ^ depth) (points mult inner (2 * w) depth piece w left right)) i)
          (num (fourier inner (2 * w) depth (weighed inner piece (2 ^ depth) w left)) i *
            num (fourier inner (2 * w) depth (weighed inner piece (2 ^ depth) w right)) i) := by
      intro i c
      obtain ⟨p, hp, e⟩ := pt i c
      unfold num
      rw [e]
      exact (hm inner _ _ p hsmall (fx i) (fy i) hp).2
    have hco := fun j (hj : j < 2 ^ depth) => coefficient_spec inner depth w hi hd hw _ _ x1 y1 _ hps1 hps2
      (pieceNum left piece) (pieceNum right piece) x2 y2 j hj
    have hroomS : ∀ i, i < 2 ^ depth → i * piece + (inner + 1) ≤ limbs + (inner + 1) + 1 := by
      intro i c
      have := Nat.le_trans (Nat.mul_le_mul_right piece (Nat.le_of_lt c)) (Nat.le_of_eq hDP)
      omega
    have he : 32 * piece * 2 ^ depth = 32 * limbs := by
      rw [← hDP]
      grind
    have hfit : 2 ^ (32 * inner - 2) * (2 ^ (32 * piece)) ^ (2 ^ depth) ≤ 2 ^ (32 * (limbs + (inner + 1) + 1)) := by
      rw [← Nat.pow_mul, ← Nat.pow_add]
      apply Nat.pow_le_pow_right (by decide)
      generalize 32 * piece * 2 ^ depth = Q at he ⊢
      omega
    obtain ⟨s1, s2, sv1, sv2, -⟩ := spread_spec inner piece (limbs + (inner + 1) + 1) (2 ^ depth) hi hp1
      (coefficients inner depth w (2 * w) (2 * (32 * inner))
        (products inner (2 ^ depth) (points mult inner (2 * w) depth piece w left right)))
      (nega (pieceNum left piece) (pieceNum right piece) (2 ^ depth))
      (fun i c => ⟨(hco i c).1, (hco i c).2, (coefficient_small inner depth piece hroom left right i).1,
        (coefficient_small inner depth piece hroom left right i).2⟩) hroomS hfit (2 ^ depth) (Nat.le_refl _)
    have z := ringZero_in limbs
    obtain ⟨p1, p2⟩ := foldRun_spec limbs hl (limbs + (inner + 1) + 1) _ 0 _ (Nat.le_of_eq s1) z
    obtain ⟨n1, n2⟩ := foldRun_spec limbs hl (limbs + (inner + 1) + 1) _ 0 _ (Nat.le_of_eq s2) z
    unfold foldSums
    obtain ⟨r1, r2⟩ := ringSubtract_spec limbs _ _ p1 n1
    refine ⟨r1, ?_⟩
    have hz : ((value (ringZero limbs) : Nat) : Int) = 0 := by
      unfold ringZero
      rw [value_replicate]
      rfl
    have sg : sgn 0 = 1 := rfl
    rw [hz, sg, Int.zero_add, Int.one_mul, sv1] at p2
    rw [hz, sg, Int.zero_add, Int.one_mul, sv2] at n2
    have st := same_trans _ _ _ _ r2 (same_sub limbs _ _ _ _ p2 n2)
    rw [total_signs] at st
    have ng := negacyclic limbs (2 ^ depth) (32 * piece) he (pieceNum left piece) (pieceNum right piece)
    refine same_trans _ _ _ _ st (same_trans _ _ _ _ (same_symm _ _ _ ng) (same_of_eq' _ _ _ ?_))
    have hc : 2 ^ depth * piece = limbs := hDP
    rw [pieces_value left limbs piece (2 ^ depth) hc hL.1 hL0, pieces_value right limbs piece (2 ^ depth) hc hR.1 hR0]
  · simp at h


/-! ## The product in the ring -/

/-- `fermat_transform` with the sizes of the C. The inner ring has `fermat_inner_bits` bits. The weight step is the
inner bits over the parts. The root is twice the step, and the cycle is twice the inner bits. -/
def transformRun (mult : Nat → List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32))) (met : Bool)
    (limbs depth : Nat) (left right : List (BitVec 32)) : Option (List (BitVec 32)) :=
  transformCore mult met limbs depth (innerBitsOf 64 (limbs / 2 ^ depth * 32) depth / 32)
    (innerBitsOf 64 (limbs / 2 ^ depth * 32) depth / 2 ^ depth)
    (2 * innerBitsOf 64 (limbs / 2 ^ depth * 32) depth / 2 ^ depth) (2 * innerBitsOf 64 (limbs / 2 ^ depth * 32) depth)
    left right

/-- `fermat_transform` with the sizes of the C gives the product in the ring where the parts divide the limbs. -/
theorem transformRun_spec (mult : Nat → List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32)))
    (hm : RingGives mult) (met : Bool) (limbs depth : Nat) (hd : 1 ≤ depth) (hl : 1 ≤ limbs)
    (hs : limbs % 2 ^ depth = 0) (hsmall : 2 * (innerBitsOf 64 (limbs / 2 ^ depth * 32) depth / 32) < 2 ^ 64)
    (left right : List (BitVec 32)) (hL : InRing limbs left) (hR : InRing limbs right)
    (hL0 : value left < 2 ^ (32 * limbs)) (hR0 : value right < 2 ^ (32 * limbs)) (result : List (BitVec 32))
    (h : transformRun mult met limbs depth left right = some result) :
    InRing limbs result ∧ Same limbs (value result) ((value left : Int) * value right) := by
  unfold transformRun at h
  obtain ⟨b1, b2, b3⟩ := innerBits_spec 64 (limbs / 2 ^ depth * 32) depth
  generalize innerBitsOf 64 (limbs / 2 ^ depth * 32) depth = I at b1 b2 b3 h hsmall
  have d1 : 2 ^ depth ∣ I := Nat.dvd_of_mod_eq_zero b2
  have d2 : 32 ∣ I := Nat.dvd_of_mod_eq_zero b3
  have e1 : 2 * I / 2 ^ depth = 2 * (I / 2 ^ depth) := Nat.mul_div_assoc 2 d1
  have e2 : 2 * I = 2 * (32 * (I / 32)) := by rw [Nat.mul_div_cancel' d2]
  rw [e1, e2] at h
  refine transformCore_spec mult hm met limbs depth (I / 32) (I / 2 ^ depth) hl hd hs ?_ ?_ hsmall left right hL hR
    hL0 hR0 result h
  · rw [Nat.mul_div_cancel' d2, Nat.mul_div_cancel' d1]
  · rw [Nat.mul_div_cancel' d2]
    omega

/-- The value of an element by its top limb. With a top limb of 0, the element is below `2 ^ (32 * limbs)` and its
low limbs hold it. With another top limb, it is `2 ^ (32 * limbs)`. -/
theorem top_cases (x : List (BitVec 32)) (limbs : Nat) (hx : InRing limbs x) :
    (x.getD limbs 0 = 0 → value x < 2 ^ (32 * limbs) ∧ value (x.take limbs) = value x) ∧
      (x.getD limbs 0 ≠ 0 → value x = 2 ^ (32 * limbs)) := by
  have t := value_top x limbs hx.1
  have lt := value_lt (x.take limbs)
  have tl : (x.take limbs).length = limbs := by
    rw [List.length_take, hx.1]
    omega
  rw [tl] at lt
  refine ⟨fun a => ?_, fun a => ?_⟩
  · have z : (0 : BitVec 32).toNat = 0 := rfl
    rw [a, z, Nat.mul_zero, Nat.add_zero] at t
    rw [t]
    exact ⟨lt, rfl⟩
  · have nz : (x.getD limbs 0).toNat ≠ 0 := fun e => a (BitVec.eq_of_toNat_eq (by rw [e]; rfl))
    have := Nat.le_mul_of_pos_right (2 ^ (32 * limbs)) (Nat.pos_of_ne_zero nz)
    have h2 := hx.2
    generalize 2 ^ (32 * limbs) * (x.getD limbs 0).toNat = q at t this
    omega

/-- `fermat_multiply` on the ring of `limbs`. A top limb that is not 0 is `2 ^ n`, which is -1. The cost model gives
the depth: below 2, `limbs_product` on the low limbs, and the high half less the low half. Past it, the transform with
`mult` for the products in the inner ring. `met` tells if the pool meets the work blocks of a ring. -/
def ringStep (mult : Nat → List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32)))
    (base : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32))) (depthOf : Nat → Nat) (met : Nat → Bool)
    (limbs : Nat) (left right : List (BitVec 32)) : Option (List (BitVec 32)) :=
  if left.getD limbs 0 ≠ 0 ∨ right.getD limbs 0 ≠ 0 then
    if left.getD limbs 0 ≠ 0 ∧ right.getD limbs 0 ≠ 0 then some (1#32 :: List.replicate limbs 0#32)
    else some (ringNegate limbs (if left.getD limbs 0 ≠ 0 then right else left))
  else if depthOf limbs < 2 then
    if met limbs then
      match base (left.take limbs) (right.take limbs) with
      | some product => some (ringSubtract limbs (product.take limbs ++ [0#32]) (product.drop limbs ++ [0#32]))
      | none => none
    else none
  else transformRun mult (met limbs) limbs (depthOf limbs) left right

/-- A depth of 2 or more splits the limbs into whole pieces, and its inner ring has fewer limbs than the ring. -/
def Splits (depthOf : Nat → Nat) : Prop :=
  ∀ limbs, 2 ≤ depthOf limbs → 1 ≤ limbs ∧ limbs % 2 ^ depthOf limbs = 0 ∧
    innerBitsOf 64 (limbs / 2 ^ depthOf limbs * 32) (depthOf limbs) / 32 < limbs

/-- `fermat_multiply` gives the product in the ring wherever it gives an element. It takes a multiplier for the inner
rings that does the same, a `limbs_product` that gives each product, and depths that split. -/
theorem ringStep_gives (mult : Nat → List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32)))
    (hm : RingGives mult) (base : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32)))
    (hb : Gives (2 ^ 64) base) (depthOf : Nat → Nat) (hsp : Splits depthOf) (met : Nat → Bool) :
    RingGives (ringStep mult base depthOf met) := by
  intro limbs left right result hsz hL hR h
  obtain ⟨l0, l1⟩ := top_cases left limbs hL
  obtain ⟨r0, r1⟩ := top_cases right limbs hR
  unfold ringStep at h
  by_cases a : left.getD limbs 0 = 0 <;> by_cases b : right.getD limbs 0 = 0
  · simp only [a, b, ne_eq, not_true_eq_false, or_self, ↓reduceIte] at h
    by_cases dl : depthOf limbs < 2
    · simp only [dl, ↓reduceIte] at h
      cases mt : met limbs
      · simp [mt] at h
      · simp only [mt, ↓reduceIte] at h
        cases hbp : base (left.take limbs) (right.take limbs) with
        | none => simp [hbp] at h
        | some product =>
          simp only [hbp, Option.some.injEq] at h
          subst h
          have tl : (left.take limbs).length = limbs := by
            rw [List.length_take, hL.1]
            omega
          have tr : (right.take limbs).length = limbs := by
            rw [List.length_take, hR.1]
            omega
          obtain ⟨pl, pv⟩ := hb _ _ product (by rw [tl, tr]; omega) hbp
          rw [tl, tr] at pl
          have lowl : (product.take limbs).length = limbs := by
            rw [List.length_take, pl]
            omega
          have highl : (product.drop limbs).length = limbs := by
            rw [List.length_drop, pl]
            omega
          have lowv := value_lt (product.take limbs)
          have highv := value_lt (product.drop limbs)
          rw [lowl] at lowv
          rw [highl] at highv
          have inLow : InRing limbs (product.take limbs ++ [0#32]) :=
            ⟨by rw [List.length_append, lowl]; rfl, by rw [value_append_zero]; omega⟩
          have inHigh : InRing limbs (product.drop limbs ++ [0#32]) :=
            ⟨by rw [List.length_append, highl]; rfl, by rw [value_append_zero]; omega⟩
          obtain ⟨s1, s2⟩ := ringSubtract_spec limbs _ _ inLow inHigh
          refine ⟨s1, ?_⟩
          rw [value_append_zero, value_append_zero] at s2
          refine same_trans _ _ _ _ s2 (same_of_eq _ _ _ (-(value (product.drop limbs) : Int)) ?_)
          rw [← (l0 a).2, ← (r0 b).2, ← Int.natCast_mul, ← pv, value_cut' product limbs]
          push_cast
          grind
    · simp only [dl, ↓reduceIte] at h
      obtain ⟨h1, h2, h3⟩ := hsp limbs (by omega)
      exact transformRun_spec mult hm (met limbs) limbs (depthOf limbs) (by omega) h1 h2 (by omega) left right hL hR
        (l0 a).1 (r0 b).1 result h
  · simp only [a, b, ne_eq, not_true_eq_false, not_false_eq_true, or_true, false_and, ↓reduceIte] at h
    simp only [Option.some.injEq] at h
    subst h
    obtain ⟨n1, n2⟩ := ringNegate_spec limbs left hL
    refine ⟨n1, same_trans _ _ _ _ n2 ?_⟩
    rw [r1 b]
    have p := same_mul limbs _ _ (value left : Int) (same_pow_n limbs)
    rw [Int.mul_neg_one] at p
    exact same_symm _ _ _ p
  · simp only [a, b, ne_eq, not_true_eq_false, not_false_eq_true, true_or, and_false, ↓reduceIte] at h
    simp only [Option.some.injEq] at h
    subst h
    obtain ⟨n1, n2⟩ := ringNegate_spec limbs right hR
    refine ⟨n1, same_trans _ _ _ _ n2 ?_⟩
    rw [l1 a]
    have p := same_mul_right limbs _ _ (value right : Int) (same_pow_n limbs)
    rw [Int.neg_one_mul] at p
    exact same_symm _ _ _ p
  · simp only [a, b, ne_eq, not_false_eq_true, or_self, and_self, ↓reduceIte] at h
    simp only [Option.some.injEq] at h
    subst h
    have v1 : value (1#32 :: List.replicate limbs 0#32) = 1 := by
      show (1#32).toNat + 2 ^ 32 * value (List.replicate limbs 0#32) = 1
      rw [value_replicate]
      rfl
    refine ⟨⟨by rw [List.length_cons, List.length_replicate], by rw [v1]; exact Nat.one_le_two_pow⟩, ?_⟩
    rw [v1, l1 a, r1 b, ← Int.natCast_mul]
    exact same_symm _ _ _ (same_square limbs)

/-- `fermat_multiply` and its own recursion for the inner rings, `fuel` levels deep. A level past the fuel gives
`none`. With the fuel at the depth of the recursion or more, the model is the C. -/
def ringMultiply (base : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32))) (depthOf : Nat → Nat)
    (met : Nat → Nat → Bool) : Nat → Nat → List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32))
  | 0 => fun _ _ _ => none
  | fuel + 1 => ringStep (ringMultiply base depthOf met fuel) base depthOf (met fuel)

/-- The recursion of `fermat_multiply` gives the product in the ring wherever it gives an element. -/
theorem ringMultiply_gives (base : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32)))
    (hb : Gives (2 ^ 64) base) (depthOf : Nat → Nat) (hsp : Splits depthOf) (met : Nat → Nat → Bool) :
    ∀ fuel, RingGives (ringMultiply base depthOf met fuel)
  | 0 => by
    intro _ _ _ _ _ _ _ h
    simp [ringMultiply] at h
  | fuel + 1 => ringStep_gives _ (ringMultiply_gives base hb depthOf hsp met fuel) base hb depthOf hsp (met fuel)

/-! ## The depth of the transform -/

/-- `fermat_ladder_cost`: the modeled word operations of a product below the transform. Long multiplication below
`ORIOR_EXACT_KARATSUBA_LIMBS`, then three half products and linear passes. The C value is this modulo `2 ^ 64`. -/
def ladderCost (limbs : Nat) : Nat :=
  if h : limbs < 32 then limbs * limbs else 3 * ladderCost ((limbs + 1) / 2) + 8 * limbs
termination_by limbs
decreasing_by omega

/-- The loop over the trials in `fermat_cost`, `fuel` steps from `trial`. A trial runs up to `last` while the parts
divide the limbs. A trial with a cost below the best gives the new best and the new depth. -/
def depthLoop (costAt : Nat → Nat) (limbs last : Nat) : Nat → Nat → Nat × Nat → Nat × Nat
  | 0, _, chosen => chosen
  | fuel + 1, trial, chosen =>
    if trial ≤ last ∧ (limbs >>> trial) <<< trial = limbs then
      depthLoop costAt limbs last fuel (trial + 1) (if costAt trial < chosen.1 then (costAt trial, trial) else chosen)
    else chosen

/-- `fermat_cost`: the best cost and depth for a ring of `limbs`. The ladder below the transform comes first at depth
0. Past `TRANSFORM_BASE_LIMBS`, the loop tries the depths near the balanced split. The cost of a depth is all ones
where its inner ring is no smaller than the ring. Each sum wraps at `2 ^ 64`, as `unsigned long long` does. -/
def fermatCost (limbs : Nat) : Nat × Nat :=
  if limbs ≤ 64 then ((ladderCost limbs + 2 * limbs) % 2 ^ 64, 0)
  else
    depthLoop
      (fun trial =>
        if h : innerBitsOf 64 (limbs / 2 ^ trial * 32) trial / 32 < limbs then
          (6 * 2 ^ trial * trial * (innerBitsOf 64 (limbs / 2 ^ trial * 32) trial / 32 + 1) +
            4 * 2 ^ trial * (innerBitsOf 64 (limbs / 2 ^ trial * 32) trial / 32 + 1) +
            2 ^ trial * (fermatCost (innerBitsOf 64 (limbs / 2 ^ trial * 32) trial / 32)).1) % 2 ^ 64
        else 2 ^ 64 - 1)
      limbs ((bitsCeilingLog (limbs * 32) + 1) / 2 + 1) ((bitsCeilingLog (limbs * 32) + 1) / 2 + 2)
      (if 4 < (bitsCeilingLog (limbs * 32) + 1) / 2 then (bitsCeilingLog (limbs * 32) + 1) / 2 - 2 else 2)
      ((ladderCost limbs + 2 * limbs) % 2 ^ 64, 0)
termination_by limbs
decreasing_by omega

/-- `fermat_depth`: the depth of the best cost. -/
def fermatDepth (limbs : Nat) : Nat := (fermatCost limbs).2

/-- The loop keeps a best below `2 ^ 64`. Its depth is 0, or a trial of 2 or more that divides the limbs with a cost
below all ones. -/
theorem depthLoop_inv (costAt : Nat → Nat) (limbs last : Nat) :
    ∀ fuel trial (chosen : Nat × Nat), 2 ≤ trial → chosen.1 < 2 ^ 64 →
      (chosen.2 = 0 ∨ (2 ≤ chosen.2 ∧ limbs % 2 ^ chosen.2 = 0 ∧ costAt chosen.2 < 2 ^ 64 - 1)) →
      ((depthLoop costAt limbs last fuel trial chosen).2 = 0 ∨
        (2 ≤ (depthLoop costAt limbs last fuel trial chosen).2 ∧
          limbs % 2 ^ (depthLoop costAt limbs last fuel trial chosen).2 = 0 ∧
          costAt (depthLoop costAt limbs last fuel trial chosen).2 < 2 ^ 64 - 1))
  | 0, _, _, _, _, hc => hc
  | fuel + 1, trial, chosen, ht, h1, hc => by
    unfold depthLoop
    split
    · rename_i cond
      have dv : limbs % 2 ^ trial = 0 := by
        have e := cond.2
        rw [Nat.shiftLeft_eq, Nat.shiftRight_eq_div_pow] at e
        have d := Nat.div_add_mod limbs (2 ^ trial)
        rw [Nat.mul_comm] at d
        generalize limbs / 2 ^ trial * 2 ^ trial = q at e d
        omega
      apply depthLoop_inv costAt limbs last fuel (trial + 1) _ (by omega)
      · split <;> (try dsimp only) <;> omega
      · split
        · dsimp only
          exact Or.inr ⟨ht, dv, by omega⟩
        · exact hc
    · exact hc

/-- A cost below all ones comes from a test that holds. -/
theorem top_cost (test : Prop) [Decidable test] (cost : test → Nat)
    (h : (if hp : test then cost hp else 2 ^ 64 - 1) < 2 ^ 64 - 1) : test := by
  by_cases hp : test
  · exact hp
  · rw [dite_eq_right hp] at h
    omega

/-- The depth of `fermat_depth` splits the limbs, and its inner ring has fewer limbs than the ring. -/
theorem fermatDepth_splits : Splits fermatDepth := by
  intro limbs h2
  have key : (fermatCost limbs).2 = 0 ∨ (2 ≤ (fermatCost limbs).2 ∧ 64 < limbs ∧
      limbs % 2 ^ (fermatCost limbs).2 = 0 ∧
      innerBitsOf 64 (limbs / 2 ^ (fermatCost limbs).2 * 32) (fermatCost limbs).2 / 32 < limbs) := by
    rw [fermatCost]
    split
    · exact Or.inl rfl
    · rename_i big
      have ht : 2 ≤ (if 4 < (bitsCeilingLog (limbs * 32) + 1) / 2 then (bitsCeilingLog (limbs * 32) + 1) / 2 - 2
          else 2) := by
        split <;> omega
      rcases depthLoop_inv _ limbs _ _ _ ((ladderCost limbs + 2 * limbs) % 2 ^ 64, 0) ht (Nat.mod_lt _ (by decide))
        (Or.inl rfl) with e | ⟨a, b, c⟩
      · exact Or.inl e
      · refine Or.inr ⟨a, by omega, b, ?_⟩
        exact top_cost _ _ c
  unfold fermatDepth at h2 ⊢
  rcases key with e | ⟨a, b, c, d⟩
  · omega
  · exact ⟨by omega, c, d⟩

/-! ## The product by the transform -/

/-- The loop of `bits_ceiling_log` keeps `2 ^ power` below twice the value. -/
theorem ceilLog_bound (value : Nat) : ∀ fuel power, 2 ^ power < 2 * value → 2 ^ ceilLog value fuel power < 2 * value
  | 0, _, h => h
  | fuel + 1, power, h => by
    unfold ceilLog
    split
    · rename_i lt
      exact ceilLog_bound value fuel (power + 1) (by rw [Nat.pow_succ]; omega)
    · exact h

/-- The limbs of the ring of `transform_product` for `used` limbs of product. The bits round up to a step of about
the square root of the bits. -/
def productLimbs (used : Nat) : Nat :=
  (used * 32 + 32 * 2 ^ ((bitsCeilingLog (used * 32) + 1) / 2) - 1) /
      (32 * 2 ^ ((bitsCeilingLog (used * 32) + 1) / 2)) * (32 * 2 ^ ((bitsCeilingLog (used * 32) + 1) / 2)) / 32

/-- The ring of `transform_product` holds the used limbs, and twice its limbs are below `2 ^ 64` for fewer than
`2 ^ 56` used limbs. -/
theorem productLimbs_bounds (used : Nat) (hu : used < 2 ^ 56) :
    used ≤ productLimbs used ∧ 2 * productLimbs used < 2 ^ 64 := by
  by_cases u0 : used = 0
  · subst u0
    decide
  unfold productLimbs
  have lb := ceilLog_bound (used * 32) (used * 32) 0 (by rw [Nat.pow_zero]; omega)
  unfold bitsCeilingLog
  generalize ceilLog (used * 32) (used * 32) 0 = L at lb ⊢
  have pl := Nat.pow_le_pow_right (show 0 < 2 by decide) (show (L + 1) / 2 ≤ L by omega)
  have stepPos : 0 < 32 * 2 ^ ((L + 1) / 2) := by
    have := Nat.two_pow_pos ((L + 1) / 2)
    omega
  obtain ⟨r1, _⟩ := round_up (used * 32) (32 * 2 ^ ((L + 1) / 2)) stepPos
  have r3 := Nat.div_mul_le_self (used * 32 + 32 * 2 ^ ((L + 1) / 2) - 1) (32 * 2 ^ ((L + 1) / 2))
  generalize (used * 32 + 32 * 2 ^ ((L + 1) / 2) - 1) / (32 * 2 ^ ((L + 1) / 2)) * (32 * 2 ^ ((L + 1) / 2)) = R
    at r1 r3 ⊢
  generalize 2 ^ ((L + 1) / 2) = P at pl stepPos r1 r3 ⊢
  generalize 2 ^ L = Q at pl lb
  omega

/-- `transform_product`: the used limbs of each side get zeros up to the ring of `productLimbs` limbs.
`fermat_multiply` multiplies them, and the call gives the low limbs of the product. `met` tells if the pool meets the
workspace. -/
def transformProduct (ring : Nat → List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32))) (met : Bool)
    (left right : List (BitVec 32)) : Option (List (BitVec 32)) :=
  if met then
    match ring (productLimbs (left.length + right.length))
        (left ++ List.replicate (productLimbs (left.length + right.length) + 1 - left.length) 0#32)
        (right ++ List.replicate (productLimbs (left.length + right.length) + 1 - right.length) 0#32) with
    | some product => some (product.take (left.length + right.length))
    | none => none
  else none

/-- `transform_product` gives each product of sides of fewer than `2 ^ 56` limbs together, wherever the ring
product gives an element. The product is below `2 ^ n`, and the ring leaves it whole. -/
theorem transformProduct_gives (ring : Nat → List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32)))
    (hr : RingGives ring) (met : Bool) : Gives (2 ^ 56) (transformProduct ring met) := by
  intro left right product hs h
  unfold transformProduct at h
  split at h
  · obtain ⟨k1, k2⟩ := productLimbs_bounds (left.length + right.length) hs
    generalize productLimbs (left.length + right.length) = k at h k1 k2
    have widen : ∀ x : List (BitVec 32), x.length ≤ k →
        InRing k (x ++ List.replicate (k + 1 - x.length) 0#32) ∧
          value (x ++ List.replicate (k + 1 - x.length) 0#32) = value x := by
      intro x hx
      have v : value (x ++ List.replicate (k + 1 - x.length) 0#32) = value x := by
        rw [value_append, value_replicate, Nat.mul_zero, Nat.add_zero]
      refine ⟨⟨by rw [List.length_append, List.length_replicate]; omega, ?_⟩, v⟩
      rw [v]
      have := value_lt x
      have := Nat.pow_le_pow_right (show 0 < 2 by decide) (show 32 * x.length ≤ 32 * k by omega)
      omega
    obtain ⟨iL, vL⟩ := widen left (by omega)
    obtain ⟨iR, vR⟩ := widen right (by omega)
    cases hp : ring k (left ++ List.replicate (k + 1 - left.length) 0#32)
        (right ++ List.replicate (k + 1 - right.length) 0#32) with
    | none => simp [hp] at h
    | some wide =>
      simp only [hp, Option.some.injEq] at h
      subst h
      obtain ⟨w1, w2⟩ := hr k _ _ wide k2 iL iR hp
      rw [vL, vR, ← Int.natCast_mul] at w2
      have prod_lt : value left * value right < 2 ^ (32 * (left.length + right.length)) := by
        rw [Nat.mul_add, Nat.pow_add]
        exact Nat.mul_lt_mul'' (value_lt left) (value_lt right)
      have up := Nat.pow_le_pow_right (show 0 < 2 by decide) (show 32 * (left.length + right.length) ≤ 32 * k by omega)
      have eq := same_small k (value wide) ((value left * value right : Nat) : Int) w1.2 (by omega)
        (by exact_mod_cast (show value left * value right ≤ 2 ^ (32 * k) by omega)) w2
      have ev : value wide = value left * value right := by exact_mod_cast eq
      refine ⟨by rw [List.length_take, w1.1]; omega, ?_⟩
      have c := value_cut' wide (left.length + right.length)
      by_cases d0 : value (wide.drop (left.length + right.length)) = 0
      · rw [d0, Nat.mul_zero, Nat.add_zero] at c
        rw [← c, ev]
      · have := Nat.le_mul_of_pos_right (2 ^ (32 * (left.length + right.length))) (Nat.pos_of_ne_zero d0)
        generalize 2 ^ (32 * (left.length + right.length)) * value (wide.drop (left.length + right.length)) = q
          at c this
        omega
  · simp at h

/-- A rung that gives the products below a bound gives them below a lower bound. -/
theorem gives_mono (low high : Nat) (rung : List (BitVec 32) → List (BitVec 32) → Option (List (BitVec 32)))
    (hg : Gives high rung) (hb : low ≤ high) : Gives low rung :=
  fun left right product hs h => hg left right product (by omega) h

/-- `transform_product` with `fermat_multiply` at the depths of `fermat_depth`, and `limbs_product` below them, gives
each product of sides of fewer than `2 ^ 56` limbs together, wherever it gives an element. -/
theorem transform_gives (threshold : Nat) (h4 : 4 ≤ threshold) (fuel : Nat) (ladderMet : Bool)
    (ringMet : Nat → Nat → Bool) (ringFuel : Nat) (met : Bool) :
    Gives (2 ^ 56)
      (transformProduct (ringMultiply (ladder threshold fuel ladderMet) fermatDepth ringMet ringFuel) met) :=
  transformProduct_gives _
    (ringMultiply_gives _ (ladder_gives (2 ^ 64) (Nat.le_refl _) threshold h4 fuel ladderMet) fermatDepth
      fermatDepth_splits ringMet ringFuel) met

/-- `orior_exact_multiply` with the transform of `transform_product`. Where the pool meets the work block, the call
meets the contract with the product. It is `Sound` in each case. The width keeps the sides below `2 ^ 56` limbs
together. -/
theorem multiply_meets_transform (width : Nat) (hw : width + 2 ≤ 2 ^ 56) (wideMet : Bool)
    (transformLimbs threshold fuel : Nat) (h4 : 4 ≤ threshold) (ladderMet : Bool) (ringMet : Nat → Nat → Bool)
    (ringFuel : Nat) (met : Bool) (x y result : Exact) (hx : x.valid width) (hy : y.valid width) :
    Sound width (x.int * y.int) result
        (multiplyBy width wideMet (rungs false transformLimbs
          (transformProduct (ringMultiply (ladder threshold fuel ladderMet) fermatDepth ringMet ringFuel) met)
          (ladder threshold fuel ladderMet)) x y result) ∧
      (wideMet = true → Meets width (x.int * y.int) result
        (multiplyBy width wideMet (rungs false transformLimbs
          (transformProduct (ringMultiply (ladder threshold fuel ladderMet) fermatDepth ringMet ringFuel) met)
          (ladder threshold fuel ladderMet)) x y result)) :=
  multiply_meets width (by omega) wideMet transformLimbs threshold fuel h4 ladderMet _
    (gives_mono _ _ _ (transform_gives threshold h4 fuel ladderMet ringMet ringFuel met) hw) x y result hx hy

end ExactTypes.Transform
