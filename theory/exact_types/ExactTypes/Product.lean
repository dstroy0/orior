import ExactTypes.Shift

/-!
# exact_types, the long product

`limbs_long_product` multiplies two magnitudes a column at a time. Column `k` sums each `left[i] right[k - i]` into an
accumulator of two words, and the low limb of the accumulator goes out after each column.

- `sumTo`, `sumTo_add`, `sumTo_mul`, `sumTo_congr`, `sumTo_zero`, `sumTo_front`, `sumTo_extend`, `sumTo_append`.
  The sum of `f k` for `k < n`.
- `value_sum`. A magnitude is the sum of its limbs times their powers of `2 ^ 32`.
- `triangle`, `cauchy`. The sum of the columns of two sums is the product of the two sums.
- `term_toNat`, `mulStep_value`, `termSum_le`, `columnRun_value`. The inner loop adds each product of a column to
  the accumulator of two words, and the accumulator does not wrap.
- `columnEnd`, `mod_step`, `productColumns_value`. The end of each column gives the low limb and carries the rest.
- `termSum_eq`, `getD_past`, `colSum_full`, `restSum_sum`. The columns of the C are the columns of the two sums.
- `longProduct_value`. `limbs_long_product` gives the product of the two magnitudes.
- `carry_step`, `carryRun_value`, `accumulate_value`. `limbs_accumulate` adds a shorter magnitude in place.
- `borrowRun_value`, `deduct_value`. `limbs_deduct` takes a shorter magnitude away in place.
-/

namespace ExactTypes.Product

open ExactTypes.Limbs ExactTypes.Integer ExactTypes.Shift

/-- The sum of `f k` for each `k` below `n`. -/
def sumTo (f : Nat → Nat) : Nat → Nat
  | 0 => 0
  | n + 1 => sumTo f n + f n

/-- The sum of two terms is the sum of the two sums. -/
theorem sumTo_add (f g : Nat → Nat) : ∀ n, sumTo (fun k => f k + g k) n = sumTo f n + sumTo g n := by
  intro n
  induction n with
  | zero => rfl
  | succ n ih => simp only [sumTo, ih]; omega

/-- A factor of each term comes out of the sum. -/
theorem sumTo_mul (c : Nat) (f : Nat → Nat) : ∀ n, sumTo (fun k => c * f k) n = c * sumTo f n := by
  intro n
  induction n with
  | zero => simp [sumTo]
  | succ n ih => simp only [sumTo, ih, Nat.mul_add]

/-- Two terms that agree below `n` give the same sum. -/
theorem sumTo_congr (f g : Nat → Nat) : ∀ n, (∀ k, k < n → f k = g k) → sumTo f n = sumTo g n := by
  intro n
  induction n with
  | zero => intro _; rfl
  | succ n ih =>
    intro h
    simp only [sumTo, ih (fun k hk => h k (by omega)), h n (by omega)]

/-- A term that is 0 below `n` gives the sum 0. -/
theorem sumTo_zero (f : Nat → Nat) : ∀ n, (∀ k, k < n → f k = 0) → sumTo f n = 0 := by
  intro n
  induction n with
  | zero => intro _; rfl
  | succ n ih =>
    intro h
    simp only [sumTo, ih (fun k hk => h k (by omega)), h n (by omega)]

/-- The sum over `n + 1` terms is the first term and the sum over the rest. -/
theorem sumTo_front (f : Nat → Nat) : ∀ n, sumTo f (n + 1) = f 0 + sumTo (fun k => f (k + 1)) n := by
  intro n
  induction n with
  | zero => simp [sumTo]
  | succ n ih =>
    rw [sumTo, ih, sumTo]
    omega

/-- Terms past `n` that are 0 do not change the sum. -/
theorem sumTo_extend (f : Nat → Nat) (n : Nat) :
    ∀ m, (∀ k, n ≤ k → k < n + m → f k = 0) → sumTo f (n + m) = sumTo f n := by
  intro m
  induction m with
  | zero => intro _; rfl
  | succ m ih =>
    intro h
    rw [← Nat.add_assoc, sumTo, ih (fun k a b => h k a (by omega)), h (n + m) (by omega) (by omega), Nat.add_zero]

/-- A magnitude is the sum of its limbs times their powers of `2 ^ 32`, over its length or more. -/
theorem value_sum (limbs : List (BitVec 32)) :
    ∀ n, limbs.length ≤ n → value limbs = sumTo (fun k => (limbs.getD k 0).toNat * 2 ^ (32 * k)) n := by
  induction limbs with
  | nil =>
    intro n _
    simp only [value]
    exact (sumTo_zero _ n (fun k _ => by simp)).symm
  | cons limb rest ih =>
    intro n h
    obtain ⟨m, rfl⟩ : ∃ m, n = m + 1 := ⟨n - 1, by simp at h; omega⟩
    rw [sumTo_front]
    simp only [value, List.getD_cons_zero, Nat.mul_zero, Nat.pow_zero, Nat.mul_one, List.getD_cons_succ]
    rw [ih m (by simp at h; omega), ← sumTo_mul]
    have e : sumTo (fun k => 2 ^ 32 * ((rest.getD k 0).toNat * 2 ^ (32 * k))) m =
        sumTo (fun k => (rest.getD k 0).toNat * 2 ^ (32 * (k + 1))) m :=
      sumTo_congr _ _ m (fun k _ => by
        rw [show 32 * (k + 1) = 32 + 32 * k by omega, Nat.pow_add]
        exact Nat.mul_left_comm _ _ _)
    rw [e]

/-- The columns of two sums. Column `c` sums `x a * y (c - a)` for `a` up to `c`, at the power `b ^ c`. Over `n`
columns that is the sum, for each `a` below `n`, of `x a * b ^ a` times the first `n - a` terms of the second sum. -/
theorem triangle (x y : Nat → Nat) (b : Nat) : ∀ n,
    sumTo (fun c => b ^ c * sumTo (fun a => x a * y (c - a)) (c + 1)) n =
      sumTo (fun a => x a * b ^ a * sumTo (fun k => y k * b ^ k) (n - a)) n := by
  intro n
  induction n with
  | zero => rfl
  | succ n ih =>
    rw [sumTo, ih]
    have split : ∀ a, a < n + 1 →
        x a * b ^ a * sumTo (fun k => y k * b ^ k) (n + 1 - a) =
          x a * b ^ a * sumTo (fun k => y k * b ^ k) (n - a) + b ^ n * (x a * y (n - a)) := by
      intro a ha
      rw [show n + 1 - a = (n - a) + 1 by omega, sumTo, Nat.mul_add]
      congr 1
      rw [show b ^ n = b ^ a * b ^ (n - a) by rw [← Nat.pow_add]; congr 1; omega]
      simp only [Nat.mul_comm, Nat.mul_left_comm, Nat.mul_assoc]
    have last : sumTo (fun a => x a * b ^ a * sumTo (fun k => y k * b ^ k) (n - a)) (n + 1) =
        sumTo (fun a => x a * b ^ a * sumTo (fun k => y k * b ^ k) (n - a)) n := by
      rw [sumTo, Nat.sub_self]
      simp [sumTo]
    rw [sumTo_congr _ _ (n + 1) split, sumTo_add, sumTo_mul, last]

/-- The columns of two sums of `p` and `q` terms, over `p + q - 1` columns, sum to the product of the two sums. -/
theorem cauchy (x y : Nat → Nat) (b p q : Nat) (hq : 0 < q) (hx : ∀ a, p ≤ a → x a = 0) (hy : ∀ k, q ≤ k → y k = 0) :
    sumTo (fun c => b ^ c * sumTo (fun a => x a * y (c - a)) (c + 1)) (p + q - 1) =
      sumTo (fun a => x a * b ^ a) p * sumTo (fun k => y k * b ^ k) q := by
  rw [triangle]
  have yy : ∀ a, a < p → sumTo (fun k => y k * b ^ k) (p + q - 1 - a) = sumTo (fun k => y k * b ^ k) q := by
    intro a ha
    rw [show p + q - 1 - a = q + (p - 1 - a) by omega]
    exact sumTo_extend _ q _ (fun k hk _ => by rw [hy k hk, Nat.zero_mul])
  rw [show p + q - 1 = p + (q - 1) by omega, sumTo_extend _ p _ (fun a ha _ => by rw [hx a ha]; simp)]
  rw [sumTo_congr _ (fun a => sumTo (fun k => y k * b ^ k) q * (x a * b ^ a)) p (fun a ha => by
    rw [show p + (q - 1) - a = p + q - 1 - a by omega, yy a ha, Nat.mul_comm])]
  rw [sumTo_mul, Nat.mul_comm]

/-- The sum over `n + m` terms is the sum over the first `n` and the sum over the `m` after them. -/
theorem sumTo_append (g : Nat → Nat) (n : Nat) : ∀ m, sumTo g (n + m) = sumTo g n + sumTo (fun k => g (n + k)) m := by
  intro m
  induction m with
  | zero => rfl
  | succ m ih => rw [← Nat.add_assoc, sumTo, ih, sumTo]; omega

/-- `2 ^ 128`, the bound of the accumulator of two words. -/
theorem two_128 : (2 : Nat) ^ 128 = 340282366920938463463374607431768211456 := by decide

/-- One product of the C: a limb of each side, widened to the accumulator. -/
def term (left right : List (BitVec 32)) (column index : Nat) : BitVec 64 :=
  (left.getD index 0).setWidth 64 * (right.getD (column - index) 0).setWidth 64

/-- The product of two limbs fits the accumulator word, and is at most `(2 ^ 32 - 1) ^ 2`. -/
theorem term_toNat (left right : List (BitVec 32)) (column index : Nat) :
    (term left right column index).toNat = (left.getD index 0).toNat * (right.getD (column - index) 0).toNat ∧
      (term left right column index).toNat ≤ 18446744065119617025 := by
  have a := (left.getD index 0).isLt
  have b := (right.getD (column - index) 0).isLt
  rw [two_32] at a b
  have bound : (left.getD index 0).toNat * (right.getD (column - index) 0).toNat ≤ 18446744065119617025 :=
    Nat.le_trans (Nat.mul_le_mul (by omega : (left.getD index 0).toNat ≤ 4294967295)
      (by omega : (right.getD (column - index) 0).toNat ≤ 4294967295)) (by decide)
  have e : (term left right column index).toNat =
      (left.getD index 0).toNat * (right.getD (column - index) 0).toNat := by
    unfold term
    rw [BitVec.toNat_mul, BitVec.toNat_setWidth, BitVec.toNat_setWidth, two_64]
    rw [Nat.mod_eq_of_lt (by omega : (left.getD index 0).toNat < 18446744073709551616),
      Nat.mod_eq_of_lt (by omega : (right.getD (column - index) 0).toNat < 18446744073709551616)]
    exact Nat.mod_eq_of_lt (by omega)
  exact ⟨e, e ▸ bound⟩

/-- One step of the inner loop of the C: `low += product`, and `high` counts the carry out of `low`. -/
def mulStep (low high product : BitVec 64) : BitVec 64 × BitVec 64 :=
  let sum := low + product
  (sum, high + (if sum < product then 1#64 else 0#64))

/-- Where the sum stays below `2 ^ 128`, the step adds the product to the accumulator `high * 2 ^ 64 + low`. -/
theorem mulStep_value (low high product : BitVec 64)
    (h : high.toNat * 2 ^ 64 + low.toNat + product.toNat < 2 ^ 128) :
    (mulStep low high product).2.toNat * 2 ^ 64 + (mulStep low high product).1.toNat =
      high.toNat * 2 ^ 64 + low.toNat + product.toNat := by
  have hl := low.isLt
  have hp := product.isLt
  have hh := high.isLt
  rw [two_64] at hl hp hh h ⊢
  rw [two_128] at h
  simp only [mulStep]
  have sum : (low + product).toNat = (low.toNat + product.toNat) % 18446744073709551616 := by
    rw [BitVec.toNat_add, two_64]
  by_cases c : low.toNat + product.toNat < 18446744073709551616
  · have no : ¬ (low + product < product) := by
      rw [BitVec.lt_def, sum, Nat.mod_eq_of_lt c]
      omega
    simp only [no, ↓reduceIte, BitVec.add_zero]
    rw [sum, Nat.mod_eq_of_lt c]
    omega
  · have yes : low + product < product := by
      rw [BitVec.lt_def, sum]
      omega
    simp only [yes, ↓reduceIte]
    rw [BitVec.toNat_add, sum, two_64]
    have one : (1#64).toNat = 1 := rfl
    rw [one]
    omega

/-- The inner loop of the C over `n` products from `index` up. -/
def columnRun (left right : List (BitVec 32)) (column : Nat) :
    Nat → Nat → BitVec 64 → BitVec 64 → BitVec 64 × BitVec 64
  | _, 0, low, high => (low, high)
  | index, n + 1, low, high =>
    let s := mulStep low high (term left right column index)
    columnRun left right column (index + 1) n s.1 s.2

/-- The sum of the `n` products of the inner loop from `index` up. -/
def termSum (left right : List (BitVec 32)) (column : Nat) : Nat → Nat → Nat
  | _, 0 => 0
  | index, n + 1 => (term left right column index).toNat + termSum left right column (index + 1) n

/-- The `n` products sum to at most `n` times `(2 ^ 32 - 1) ^ 2`. -/
theorem termSum_le (left right : List (BitVec 32)) (column : Nat) :
    ∀ n index, termSum left right column index n ≤ n * 18446744065119617025 := by
  intro n
  induction n with
  | zero => intro _; simp [termSum]
  | succ n ih =>
    intro index
    have := (term_toNat left right column index).2
    have := ih (index + 1)
    simp only [termSum]
    rw [Nat.add_mul, Nat.one_mul]
    omega

/-- Where the sum stays below `2 ^ 128`, the inner loop adds its `n` products to the accumulator. -/
theorem columnRun_value (left right : List (BitVec 32)) (column : Nat) :
    ∀ n index (low high : BitVec 64),
      high.toNat * 2 ^ 64 + low.toNat + termSum left right column index n < 2 ^ 128 →
      (columnRun left right column index n low high).2.toNat * 2 ^ 64 +
          (columnRun left right column index n low high).1.toNat =
        high.toNat * 2 ^ 64 + low.toNat + termSum left right column index n := by
  intro n
  induction n with
  | zero => intro index low high _; simp [columnRun, termSum]
  | succ n ih =>
    intro index low high h
    simp only [termSum] at h ⊢
    have step := mulStep_value low high (term left right column index) (by rw [two_64, two_128] at *; omega)
    simp only [columnRun]
    have hyp : (mulStep low high (term left right column index)).2.toNat * 2 ^ 64 +
        (mulStep low high (term left right column index)).1.toNat + termSum left right column (index + 1) n <
          2 ^ 128 := by
      rw [step, Nat.add_assoc]
      exact h
    rw [ih (index + 1) _ _ hyp, step]
    exact Nat.add_assoc _ _ _

/-- The end of each column: the low limb goes out, and the accumulator moves down one limb. -/
theorem columnEnd (low high : BitVec 64) :
    ((low &&& mask).setWidth 32).toNat = (high.toNat * 2 ^ 64 + low.toNat) % 2 ^ 32 ∧
      (high >>> 32).toNat * 2 ^ 64 + ((low >>> 32) ||| ((high &&& mask) <<< 32)).toNat =
        (high.toNat * 2 ^ 64 + low.toNat) / 2 ^ 32 := by
  have hl := low.isLt
  have hh := high.isLt
  have e : (low >>> 32) ||| ((high &&& mask) <<< 32) = (low >>> 32) + ((high.setWidth 32).setWidth 64 <<< 32) := by
    simp only [mask]
    bv_decide
  rw [low_limb, e, BitVec.toNat_add, BitVec.toNat_ushiftRight, BitVec.toNat_shiftLeft, BitVec.toNat_setWidth,
    BitVec.toNat_setWidth, BitVec.toNat_ushiftRight, Nat.shiftRight_eq_div_pow, Nat.shiftRight_eq_div_pow,
    Nat.shiftLeft_eq]
  rw [two_32, two_64] at *
  constructor <;> omega

/-- The first index of column `column`: the left limb whose right partner is the top right limb, or 0. -/
def firstOf (rightCount column : Nat) : Nat := if column < rightCount then 0 else column - rightCount + 1

/-- The last index of column `column`: the top left limb, or `column`. -/
def lastOf (leftCount column : Nat) : Nat := if column < leftCount then column else leftCount - 1

/-- The sum of column `column` of the C. -/
def colSum (left right : List (BitVec 32)) (column : Nat) : Nat :=
  termSum left right column (firstOf right.length column)
    (lastOf left.length column + 1 - firstOf right.length column)

/-- The column loop of the C over `n` columns from `column`, and the top column after them. -/
def productColumns (left right : List (BitVec 32)) : Nat → Nat → BitVec 64 → BitVec 64 → List (BitVec 32)
  | _, 0, low, _ => [(low &&& mask).setWidth 32]
  | column, n + 1, low, high =>
    let first := firstOf right.length column
    let s := columnRun left right column first (lastOf left.length column + 1 - first) low high
    (s.1 &&& mask).setWidth 32 ::
      productColumns left right (column + 1) n ((s.1 >>> 32) ||| ((s.2 &&& mask) <<< 32)) (s.2 >>> 32)

/-- The column sums from `column` over `n` columns, at their powers of `2 ^ 32`. -/
def restSum (left right : List (BitVec 32)) : Nat → Nat → Nat
  | _, 0 => 0
  | column, n + 1 => colSum left right column + 2 ^ 32 * restSum left right (column + 1) n

/-- The low limb of `x` and the limbs of `x / 2 ^ 32 + rest` hold the limbs of `x + 2 ^ 32 * rest`. -/
theorem mod_step (x rest k : Nat) :
    x % 2 ^ 32 + 2 ^ 32 * ((x / 2 ^ 32 + rest) % 2 ^ k) = (x + 2 ^ 32 * rest) % (2 ^ 32 * 2 ^ k) := by
  rw [Nat.mod_mul]
  have e : x + 2 ^ 32 * rest = x % 2 ^ 32 + 2 ^ 32 * (x / 2 ^ 32 + rest) := by
    have := Nat.mod_add_div x (2 ^ 32)
    rw [Nat.mul_add]
    omega
  have r : x % 2 ^ 32 < 2 ^ 32 := Nat.mod_lt _ (Nat.two_pow_pos 32)
  rw [e, Nat.add_mul_div_left _ _ (Nat.two_pow_pos 32), Nat.div_eq_of_lt r, Nat.zero_add,
    Nat.add_mul_mod_self_left, Nat.mod_eq_of_lt r]

/-- Each column has at most `count` products, and the accumulator is at most `count * 2 ^ 32`. Then the column loop
gives the limbs of the accumulator and the column sums. -/
theorem productColumns_value (left right : List (BitVec 32)) (count : Nat) (hc : count < 2 ^ 64)
    (terms : ∀ c, lastOf left.length c + 1 - firstOf right.length c ≤ count) :
    ∀ n column (low high : BitVec 64), high.toNat * 2 ^ 64 + low.toNat ≤ count * 2 ^ 32 →
      (productColumns left right column n low high).length = n + 1 ∧
        value (productColumns left right column n low high) =
          (high.toNat * 2 ^ 64 + low.toNat + restSum left right column n) % 2 ^ (32 * (n + 1)) := by
  intro n
  induction n with
  | zero =>
    intro column low high _
    refine ⟨rfl, ?_⟩
    simp only [productColumns, value, restSum, Nat.add_zero, Nat.mul_zero, Nat.zero_add, Nat.mul_one]
    rw [(columnEnd low high).1]
  | succ n ih =>
    intro column low high ha
    have cs := termSum_le left right column (lastOf left.length column + 1 - firstOf right.length column)
      (firstOf right.length column)
    have tc := terms column
    have cbound : colSum left right column ≤ count * 18446744065119617025 := by
      unfold colSum
      exact Nat.le_trans cs (Nat.mul_le_mul_right _ tc)
    rw [two_64] at hc
    have below : high.toNat * 2 ^ 64 + low.toNat + colSum left right column < 2 ^ 128 := by
      rw [two_128, two_32] at *
      rw [two_64]
      omega
    have run := columnRun_value left right column _ (firstOf right.length column) low high below
    simp only [productColumns]
    generalize columnRun left right column (firstOf right.length column)
      (lastOf left.length column + 1 - firstOf right.length column) low high = s at *
    obtain ⟨e1, e2⟩ := columnEnd s.1 s.2
    have next : (s.2 >>> 32).toNat * 2 ^ 64 + ((s.1 >>> 32) ||| ((s.2 &&& mask) <<< 32)).toNat ≤ count * 2 ^ 32 := by
      unfold colSum at cbound
      rw [e2, run]
      rw [two_32, two_64] at *
      omega
    obtain ⟨l1, l2⟩ := ih (column + 1) _ _ next
    refine ⟨by simp [l1], ?_⟩
    simp only [value]
    rw [l2, e1, e2, run]
    simp only [restSum, colSum]
    rw [mod_step, ← Nat.pow_add, show 32 + 32 * (n + 1) = 32 * (n + 1 + 1) by omega]
    simp only [Nat.add_assoc]

/-- The products of the inner loop are the terms `left[a] * right[column - a]` from `index` up. -/
theorem termSum_eq (left right : List (BitVec 32)) (column : Nat) :
    ∀ n index, termSum left right column index n =
      sumTo (fun k => (left.getD (index + k) 0).toNat * (right.getD (column - (index + k)) 0).toNat) n := by
  intro n
  induction n with
  | zero => intro _; rfl
  | succ n ih =>
    intro index
    rw [sumTo_front]
    simp only [termSum, (term_toNat left right column index).1, ih (index + 1), Nat.add_zero]
    congr 1
    apply sumTo_congr
    intro k _
    rw [show index + 1 + k = index + (k + 1) by omega]

/-- A read past the end of a list of limbs gives 0. -/
theorem getD_past (limbs : List (BitVec 32)) (i : Nat) (h : limbs.length ≤ i) : limbs.getD i 0 = 0 := by
  simp [List.getD_eq_getElem?_getD, List.getElem?_eq_none h]

/-- Column `column` of the C sums `left[a] * right[column - a]` over each `a` up to `column`. The C leaves out the
terms where `a` passes the left side or `column - a` passes the right side, and each of them is 0. -/
theorem colSum_full (left right : List (BitVec 32)) (hl : 0 < left.length) (hr : 0 < right.length) (column : Nat) :
    colSum left right column =
      sumTo (fun a => (left.getD a 0).toNat * (right.getD (column - a) 0).toNat) (column + 1) := by
  unfold colSum
  rw [termSum_eq]
  generalize hf : firstOf right.length column = first
  generalize hla : lastOf left.length column = last
  have F : (column < right.length ∧ first = 0) ∨ (right.length ≤ column ∧ first = column - right.length + 1) := by
    rw [← hf]
    unfold firstOf
    split <;> omega
  have L : (column < left.length ∧ last = column) ∨ (left.length ≤ column ∧ last = left.length - 1) := by
    rw [← hla]
    unfold lastOf
    split <;> omega
  have fl : first + (last + 1 - first) ≤ column + 1 := by omega
  rw [show column + 1 = first + (last + 1 - first) + (column + 1 - (first + (last + 1 - first))) by omega]
  rw [sumTo_extend _ _ _ (fun a ha hb => by
    have : left.length ≤ a := by omega
    rw [getD_past left a this]
    simp)]
  rw [sumTo_append, sumTo_zero _ first (fun a ha => by
    have : right.length ≤ column - a := by omega
    rw [getD_past right _ this]
    simp), Nat.zero_add]

/-- The column sums from `column` over `n` columns, at their powers of `2 ^ 32`, as a sum. -/
theorem restSum_sum (left right : List (BitVec 32)) :
    ∀ n column, restSum left right column n = sumTo (fun k => 2 ^ (32 * k) * colSum left right (column + k)) n := by
  intro n
  induction n with
  | zero => intro _; rfl
  | succ n ih =>
    intro column
    rw [sumTo_front]
    simp only [restSum]
    rw [ih (column + 1), ← sumTo_mul]
    have e : sumTo (fun k => 2 ^ 32 * (2 ^ (32 * k) * colSum left right (column + 1 + k))) n =
        sumTo (fun k => 2 ^ (32 * (k + 1)) * colSum left right (column + (k + 1))) n :=
      sumTo_congr _ _ n (fun k _ => by
        rw [show 32 * (k + 1) = 32 + 32 * k by omega, Nat.pow_add, show column + 1 + k = column + (k + 1) by omega,
          Nat.mul_assoc])
    rw [e, Nat.mul_zero, Nat.pow_zero, Nat.one_mul, Nat.add_zero]

/-- `limbs_long_product`. Where either side has no limbs, the C writes 0 to each limb of the result. -/
def longProduct (left right : List (BitVec 32)) : List (BitVec 32) :=
  if left.length = 0 ∨ right.length = 0 then List.replicate (left.length + right.length) 0#32
  else productColumns left right 0 (left.length + right.length - 1) 0#64 0#64

/-- `limbs_long_product` writes `left.length + right.length` limbs, and they hold the product of the two sides. The
left side has fewer than `2 ^ 64` limbs, as a `size_t` count does. -/
theorem longProduct_value (left right : List (BitVec 32)) (hc : left.length < 2 ^ 64) :
    (longProduct left right).length = left.length + right.length ∧
      value (longProduct left right) = value left * value right := by
  unfold longProduct
  by_cases z : left.length = 0 ∨ right.length = 0
  · simp only [z, ↓reduceIte, List.length_replicate, value_replicate, true_and]
    rcases z with e | e
    · rw [List.eq_nil_of_length_eq_zero e]
      simp [value]
    · rw [List.eq_nil_of_length_eq_zero e]
      simp [value]
  simp only [z, ↓reduceIte]
  have hl : 0 < left.length := by omega
  have hr : 0 < right.length := by omega
  obtain ⟨l1, l2⟩ := productColumns_value left right left.length hc
    (fun c => by unfold lastOf; split <;> omega) (left.length + right.length - 1) 0 0#64 0#64 (by simp)
  refine ⟨by rw [l1]; omega, ?_⟩
  rw [l2]
  have z0 : (0#64).toNat = 0 := rfl
  try simp only [z0, Nat.zero_mul, Nat.zero_add]
  rw [restSum_sum]
  have pw : ∀ k, 2 ^ (32 * k) = (2 ^ 32) ^ k := fun k => Nat.pow_mul 2 32 k
  rw [sumTo_congr _ (fun c => (2 ^ 32) ^ c *
      sumTo (fun a => (left.getD a 0).toNat * (right.getD (c - a) 0).toNat) (c + 1)) _
    (fun k _ => by rw [Nat.zero_add, colSum_full left right hl hr, pw])]
  have hc := cauchy (fun a => (left.getD a 0).toNat) (fun b => (right.getD b 0).toNat) (2 ^ 32) left.length
    right.length hr (fun a ha => by show (left.getD a 0).toNat = 0; rw [getD_past _ _ ha]; simp)
    (fun b hb => by show (right.getD b 0).toNat = 0; rw [getD_past _ _ hb]; simp)
  rw [hc]
  have vl := value_sum left left.length (Nat.le_refl _)
  have vr := value_sum right right.length (Nat.le_refl _)
  rw [sumTo_congr _ (fun a => (left.getD a 0).toNat * (2 ^ 32) ^ a) _ (fun k _ => by rw [pw])] at vl
  rw [sumTo_congr _ (fun a => (right.getD a 0).toNat * (2 ^ 32) ^ a) _ (fun k _ => by rw [pw])] at vr
  rw [← vl, ← vr]
  apply Nat.mod_eq_of_lt
  have al := value_lt left
  have ar := value_lt right
  rw [show 32 * (left.length + right.length - 1 + 1) = 32 * left.length + 32 * right.length by omega, Nat.pow_add]
  by_cases r0 : value right = 0
  · rw [r0, Nat.mul_zero]
    exact Nat.mul_pos (Nat.two_pow_pos _) (Nat.two_pow_pos _)
  calc value left * value right < 2 ^ (32 * left.length) * value right :=
        Nat.mul_lt_mul_of_pos_right al (by omega)
    _ ≤ 2 ^ (32 * left.length) * 2 ^ (32 * right.length) := Nat.mul_le_mul_left _ (Nat.le_of_lt ar)

/-- One step of the carry run: `total = limb + carry`. With a carry of 0 or 1 the total does not wrap. -/
theorem carry_step (limb : BitVec 32) (carry : BitVec 64) (hc : carry.toNat ≤ 1) :
    ((limb.setWidth 64 + carry &&& mask).setWidth 32).toNat = (limb.toNat + carry.toNat) % 2 ^ 32 ∧
      ((limb.setWidth 64 + carry) >>> 32).toNat = (limb.toNat + carry.toNat) / 2 ^ 32 := by
  have hl := limb.isLt
  have ht : (limb.setWidth 64 + carry).toNat = limb.toNat + carry.toNat := by
    simp only [BitVec.toNat_add, BitVec.toNat_setWidth]
    rw [two_64] at *
    rw [two_32] at hl
    omega
  refine ⟨?_, ?_⟩
  · rw [low_limb, ht]
  · rw [BitVec.toNat_ushiftRight, Nat.shiftRight_eq_div_pow, ht]

/-- The second loop of `limbs_accumulate`: the carry runs up through the rest of the limbs, and the loop stops where
the carry is 0. -/
def carryRun : List (BitVec 32) → BitVec 64 → List (BitVec 32) × BitVec 64
  | [], carry => ([], carry)
  | limb :: limbs, carry =>
    if carry = 0#64 then (limb :: limbs, carry)
    else
      let total := limb.setWidth 64 + carry
      let rest := carryRun limbs (total >>> 32)
      ((total &&& mask).setWidth 32 :: rest.1, rest.2)

/-- The carry run with a carry in of 0 or 1 keeps the count of limbs, and its carry out is 0 or 1. The limbs and the
carry out times `2 ^ (32 * n)` are the limbs before it and the carry in. -/
theorem carryRun_value : ∀ (limbs : List (BitVec 32)) (carry : BitVec 64), carry.toNat ≤ 1 →
    (carryRun limbs carry).2.toNat ≤ 1 ∧ (carryRun limbs carry).1.length = limbs.length ∧
      value (carryRun limbs carry).1 + 2 ^ (32 * limbs.length) * (carryRun limbs carry).2.toNat =
        value limbs + carry.toNat := by
  intro limbs
  induction limbs with
  | nil => intro carry hc; simp [carryRun, value, hc]
  | cons limb limbs ih =>
    intro carry hc
    by_cases z : carry = 0#64
    · subst z
      simp [carryRun]
    · obtain ⟨s1, s2⟩ := carry_step limb carry hc
      generalize ht : limb.setWidth 64 + carry = total at s1 s2
      have hl' := limb.isLt
      rw [two_32] at s1 s2 hl'
      have c1 : (total >>> 32).toNat ≤ 1 := by omega
      obtain ⟨i1, i2, i3⟩ := ih (total >>> 32) c1
      simp only [carryRun, z, ↓reduceIte, ht]
      generalize carryRun limbs (total >>> 32) = rest at i1 i2 i3
      simp only [value, List.length_cons]
      rw [show 32 * (limbs.length + 1) = 32 + 32 * limbs.length by omega, Nat.pow_add, Nat.mul_assoc]
      generalize 2 ^ (32 * limbs.length) * rest.2.toNat = q at i3 ⊢
      rw [two_32]
      refine ⟨i1, by omega, ?_⟩
      omega

/-- `limbs_accumulate`: `value += added`, the add loop over the limbs of `added` and then the carry run up through
the rest of `value`. It gives the limbs of `value` and the carry out of its top. -/
def accumulate (limbs added : List (BitVec 32)) : List (BitVec 32) × BitVec 64 :=
  let sum := addChain (limbs.take added.length) added 0#64
  let rest := carryRun (limbs.drop added.length) sum.2
  (sum.1 ++ rest.1, rest.2)

/-- Where `added` has at most the count of `limbs`, `limbs_accumulate` keeps the count, and its carry out is 0 or 1.
The limbs and the carry out times `2 ^ (32 * count)` are the sum of the two sides. -/
theorem accumulate_value (limbs added : List (BitVec 32)) (h : added.length ≤ limbs.length) :
    (accumulate limbs added).2.toNat ≤ 1 ∧ (accumulate limbs added).1.length = limbs.length ∧
      value (accumulate limbs added).1 + 2 ^ (32 * limbs.length) * (accumulate limbs added).2.toNat =
        value limbs + value added := by
  have tl : (limbs.take added.length).length = added.length := by simp [List.length_take]; omega
  obtain ⟨a1, a2, a3⟩ := addChain_value (limbs.take added.length) added 0#64 tl (by decide)
  obtain ⟨r1, r2, r3⟩ := carryRun_value (limbs.drop added.length) _ a1
  have split := value_append (limbs.take added.length) (limbs.drop added.length)
  rw [List.take_append_drop] at split
  have dl : (limbs.drop added.length).length = limbs.length - added.length := List.length_drop
  simp only [accumulate]
  refine ⟨r1, by simp only [List.length_append, a2, r2, tl, dl]; omega, ?_⟩
  rw [value_append, a2, tl]
  rw [tl] at a3
  rw [dl] at r3
  have e : 32 * limbs.length = 32 * added.length + 32 * (limbs.length - added.length) := by omega
  rw [e, Nat.pow_add, split, tl]
  have z0 : (0#64).toNat = 0 := rfl
  rw [z0] at a3
  generalize (addChain (limbs.take added.length) added 0#64).2 = c at r3 a3
  generalize (carryRun (limbs.drop added.length) c).2.toNat = d at r3
  generalize value (carryRun (limbs.drop added.length) c).1 = v at r3
  generalize value (addChain (limbs.take added.length) added 0#64).1 = w at a3
  generalize 2 ^ (32 * added.length) = p at *
  generalize 2 ^ (32 * (limbs.length - added.length)) = q at *
  have m : p * v + p * (q * d) = p * value (limbs.drop added.length) + p * c.toNat := by
    rw [← Nat.mul_add, ← Nat.mul_add, r3]
  rw [Nat.mul_assoc]
  omega

/-- The second loop of `limbs_deduct`: the borrow runs up through the rest of the limbs, and the loop stops where
the borrow is 0. -/
def borrowRun : List (BitVec 32) → BitVec 64 → List (BitVec 32) × BitVec 64
  | [], borrow => ([], borrow)
  | limb :: limbs, borrow =>
    if borrow = 0#64 then (limb :: limbs, borrow)
    else
      let total := base + limb.setWidth 64 - borrow
      let rest := borrowRun limbs (if total < base then 1#64 else 0#64)
      ((total &&& mask).setWidth 32 :: rest.1, rest.2)

/-- The borrow run with a borrow in of 0 or 1 keeps the count of limbs, and its borrow out is 0 or 1. The limbs and the
borrow in are the limbs before it and the borrow out times `2 ^ (32 * n)`. -/
theorem borrowRun_value : ∀ (limbs : List (BitVec 32)) (borrow : BitVec 64), borrow.toNat ≤ 1 →
    (borrowRun limbs borrow).2.toNat ≤ 1 ∧ (borrowRun limbs borrow).1.length = limbs.length ∧
      value (borrowRun limbs borrow).1 + borrow.toNat =
        value limbs + 2 ^ (32 * limbs.length) * (borrowRun limbs borrow).2.toNat := by
  intro limbs
  induction limbs with
  | nil => intro borrow hb; simp [borrowRun, value, hb]
  | cons limb limbs ih =>
    intro borrow hb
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
      obtain ⟨i1, i2, i3⟩ := ih (if total < base then 1#64 else 0#64) c1
      simp only [borrowRun, z, ↓reduceIte, ht]
      generalize borrowRun limbs (if total < base then 1#64 else 0#64) = rest at i1 i2 i3
      rw [next] at i3
      simp only [value, List.length_cons]
      rw [show 32 * (limbs.length + 1) = 32 + 32 * limbs.length by omega, Nat.pow_add, Nat.mul_assoc]
      generalize 2 ^ (32 * limbs.length) * rest.2.toNat = q at i3 ⊢
      rw [s3]
      rw [two_32] at *
      refine ⟨i1, by omega, ?_⟩
      split at i3 <;> omega

/-- `limbs_deduct`: `value -= taken`, the subtract loop over the limbs of `taken` and then the borrow run up through
the rest of `value`. It gives the limbs of `value` and the borrow out of its top. -/
def deduct (limbs taken : List (BitVec 32)) : List (BitVec 32) × BitVec 64 :=
  let difference := subChain (limbs.take taken.length) taken 0#64
  let rest := borrowRun (limbs.drop taken.length) difference.2
  (difference.1 ++ rest.1, rest.2)

/-- Where `taken` has at most the count of `limbs`, `limbs_deduct` keeps the count, and its borrow out is 0 or 1. The
limbs and `taken` are the limbs before it and the borrow out times `2 ^ (32 * count)`. -/
theorem deduct_value (limbs taken : List (BitVec 32)) (h : taken.length ≤ limbs.length) :
    (deduct limbs taken).2.toNat ≤ 1 ∧ (deduct limbs taken).1.length = limbs.length ∧
      value (deduct limbs taken).1 + value taken =
        value limbs + 2 ^ (32 * limbs.length) * (deduct limbs taken).2.toNat := by
  have tl : (limbs.take taken.length).length = taken.length := by simp [List.length_take]; omega
  obtain ⟨a1, a2, a3⟩ := subChain_value (limbs.take taken.length) taken 0#64 tl (by decide)
  obtain ⟨r1, r2, r3⟩ := borrowRun_value (limbs.drop taken.length) _ a1
  have split := value_append (limbs.take taken.length) (limbs.drop taken.length)
  rw [List.take_append_drop] at split
  have dl : (limbs.drop taken.length).length = limbs.length - taken.length := List.length_drop
  simp only [deduct]
  refine ⟨r1, by simp only [List.length_append, a2, r2, tl, dl]; omega, ?_⟩
  rw [value_append, a2, tl]
  rw [tl] at a3
  rw [dl] at r3
  have e : 32 * limbs.length = 32 * taken.length + 32 * (limbs.length - taken.length) := by omega
  rw [e, Nat.pow_add, split, tl]
  have z0 : (0#64).toNat = 0 := rfl
  rw [z0] at a3
  generalize (subChain (limbs.take taken.length) taken 0#64).2 = c at r3 a3
  generalize (borrowRun (limbs.drop taken.length) c).2.toNat = d at r3
  generalize value (borrowRun (limbs.drop taken.length) c).1 = v at r3
  generalize value (subChain (limbs.take taken.length) taken 0#64).1 = w at a3
  generalize 2 ^ (32 * taken.length) = p at *
  generalize 2 ^ (32 * (limbs.length - taken.length)) = q at *
  have m : p * v + p * c.toNat = p * value (limbs.drop taken.length) + p * (q * d) := by
    rw [← Nat.mul_add, ← Nat.mul_add, r3]
  rw [Nat.mul_assoc]
  omega

end ExactTypes.Product
