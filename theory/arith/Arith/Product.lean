import Arith.Split

/-!
# arith, the error of a product

`arith_product_error` splits the two values into high and low parts. It takes the products of the parts, and adds
them to the less of the rounded product in an order from the greatest. The theorems here show each step exact. The
result is the exact product less the rounded product, where the two values have normal significands. The sum of their
powers must lie from -1074 to 916.

- `unit_mul`, `unit_shift`, `unit_add`, `unit_sub`. Integers at powers of two, brought to one power.
- `step`. A rounded step whose exact value is an integer at a power, with fewer than 54 bits above a power from -1074
  to 970, holds that value.
- `int_bounds`. The bounds of a product of two integers from the bounds of each.
- `productError_value`. The error of the product of two values with normal significands is exact.
-/

namespace Arith.Product

open Arith Arith.Exact Arith.Floor Arith.Round Arith.Near Arith.Split Arith.Functions

/-- The product of two integers at two powers is their product at the sum of the powers. -/
theorem unit_mul (N M : Int) (e f g : Int) (h : e + f = g) :
    (N : Rat) * pow2 e * ((M : Rat) * pow2 f) = ((N * M : Int) : Rat) * pow2 g := by
  rw [← h, pow2_add, Rat.intCast_mul]
  grind

/-- An integer at the power `e + k` is that integer times `2 ^ k` at the power `e`. -/
theorem unit_shift (M : Int) (e g : Int) (k : Nat) (h : g = e + k) :
    (M : Rat) * pow2 g = ((M * 2 ^ k : Int) : Rat) * pow2 e := by
  rw [h, pow2_add, pow2_natCast, Rat.intCast_mul, Rat.intCast_pow]
  rw [show ((2 : Int) : Rat) = ((2 : Nat) : Rat) from rfl, ← Rat.natCast_pow]
  grind

/-- The sum of two integers at one power. -/
theorem unit_add (N M e : Int) : (N : Rat) * pow2 e + (M : Rat) * pow2 e = ((N + M : Int) : Rat) * pow2 e := by
  rw [Rat.intCast_add]
  grind

/-- The difference of two integers at one power. -/
theorem unit_sub (N M e : Int) : (N : Rat) * pow2 e - (M : Rat) * pow2 e = ((N - M : Int) : Rat) * pow2 e := by
  rw [Rat.intCast_sub]
  grind

/-- A step whose value is the value of `round` of an exact `N` at the power `e` holds that value. `N` is `K` times
`2 ^ k`, with `K` below `2 ^ 53` in size and `e + k` from -1074 to 970. Its bits are finite and below `2 ^ 64`. -/
theorem step (r : Nat) (q : Rat) (N K e : Int) (k : Nat)
    (val : binary64.value r = binary64.value (binary64.round q))
    (fin_of : binary64.finite (binary64.round q) = true → binary64.round q < 2 ^ 64 →
      binary64.finite r = true ∧ r < 2 ^ 64)
    (hq : q = (N : Rat) * pow2 e) (hNK : N = K * 2 ^ k) (hK : K.natAbs < 2 ^ 53) (he : -1074 ≤ e + k)
    (top : e + k ≤ 970) :
    binary64.value r = (N : Rat) * pow2 e ∧ binary64.finite r = true ∧ r < 2 ^ 64 := by
  have q' : q = (K : Rat) * pow2 (e + k) := by
    rw [hq, hNK]
    exact (unit_shift K e (e + k) k rfl).symm
  rw [q'] at val fin_of
  obtain ⟨f, b, v⟩ := exact_int K (e + k) hK he top
  obtain ⟨rf, rb⟩ := fin_of f b
  refine ⟨?_, rf, rb⟩
  rw [val, v, hNK]
  exact unit_shift K e (e + k) k rfl

/-- A product of two integers at most `a` and `b` in size is at most `a * b` in size. -/
theorem int_bounds (x y : Int) (a b : Nat) (hx : x.natAbs ≤ a) (hy : y.natAbs ≤ b) : (x * y).natAbs ≤ a * b := by
  rw [Int.natAbs_mul]
  exact Nat.mul_le_mul hx hy

/-- The error of the product of two finite values with normal significands. The value of `productError` is the exact
product less the value of the rounded product, and its bits are finite and below `2 ^ 64`. -/
theorem productError_value (a b : Nat) (ha : a < 2 ^ 64) (fa : binary64.finite a = true) (hb : b < 2 ^ 64)
    (fb : binary64.finite b = true) (A ea B eb : Int) (hA : binary64.value a = (A : Rat) * pow2 ea)
    (hB : binary64.value b = (B : Rat) * pow2 eb) (lowA : 2 ^ 52 ≤ A.natAbs) (highA : A.natAbs < 2 ^ 53)
    (lowB : 2 ^ 52 ≤ B.natAbs) (highB : B.natAbs < 2 ^ 53) (hea : -1074 ≤ ea) (hea2 : ea ≤ 940)
    (heb : -1074 ≤ eb)
    (heb2 : eb ≤ 940) (hE : -1074 ≤ ea + eb) (hE2 : ea + eb ≤ 916) :
    binary64.value (productError a b) = binary64.value a * binary64.value b - binary64.value (binary64.mul a b) ∧
      binary64.finite (productError a b) = true ∧ productError a b < 2 ^ 64 := by
  obtain ⟨Ta, Wa, ahv, alv, sumA, TaS, WaS, ahf, ahb, alf, alb⟩ :=
    split_value a ha fa A ea hA lowA highA hea hea2
  obtain ⟨Tb, Wb, bhv, blv, sumB, TbS, WbS, bhf, bhb, blf, blb⟩ :=
    split_value b hb fb B eb hB lowB highB heb heb2
  unfold Functions.productError Functions.add Functions.sub Functions.mul
  generalize split a = sa at ahv alv ahf ahb alf alb ⊢
  generalize split b = sb at bhv blv bhf bhb blf blb ⊢
  obtain ⟨ah, al⟩ := sa
  obtain ⟨bh, bl⟩ := sb
  dsimp only at ahv alv ahf ahb alf alb bhv blv bhf bhb blf blb ⊢
  generalize hEdef : ea + eb = E at hE hE2
  -- the integer facts
  have expand : A * B = Ta * Tb * 2 ^ 54 + (Ta * Wb + Wa * Tb) * 2 ^ 27 + Wa * Wb := by
    rw [← sumA, ← sumB]
    grind
  have TT := int_bounds Ta Tb _ _ TaS TbS
  have TW := int_bounds Ta Wb _ _ TaS WbS
  have WT := int_bounds Wa Tb _ _ WaS TbS
  have WW := int_bounds Wa Wb _ _ WaS WbS
  have ABlow : 2 ^ 104 ≤ (A * B).natAbs := by
    rw [Int.natAbs_mul]
    exact Nat.le_trans (by decide) (Nat.mul_le_mul lowA lowB)
  have ABhigh : (A * B).natAbs < 2 ^ 106 := by
    rw [Int.natAbs_mul]
    exact Nat.lt_of_le_of_lt (Nat.mul_le_mul (Nat.le_pred_of_lt highA) (Nat.le_pred_of_lt highB)) (by decide)
  -- the rounded product
  obtain ⟨pval, pfin_of⟩ := mul_round a b fa fb
  have qp : binary64.value a * binary64.value b = ((A * B : Int) : Rat) * pow2 E := by
    rw [hA, hB]
    exact unit_mul A B ea eb E hEdef
  rw [qp] at pval pfin_of
  obtain ⟨P, m, hPm, Pnear1, Pnear2, pv, pf, pb⟩ : ∃ P m : Int, P = m * 2 ^ 52 ∧ P ≤ A * B + 2 ^ 52 ∧
      A * B ≤ P + 2 ^ 52 ∧ binary64.value (binary64.mul a b) = (P : Rat) * pow2 E ∧
      binary64.finite (binary64.mul a b) = true ∧ binary64.mul a b < 2 ^ 64 := by
    by_cases h105 : (A * B).natAbs < 2 ^ 105
    · have lg : (A * B).natAbs.log2 = 52 + 52 := log2_eq _ _ ABlow h105
      obtain ⟨f, b, M, val, -, i1, i2⟩ := rn_int (A * B) E 52 (by omega) lg hE (by omega)
      obtain ⟨rf, rb⟩ := pfin_of f b
      exact ⟨M * 2 ^ 52, M, rfl, by omega, by omega, by rw [pval, val], rf, rb⟩
    · have lg : (A * B).natAbs.log2 = 52 + 53 := log2_eq _ _ (by omega) ABhigh
      obtain ⟨f, b, M, val, -, i1, i2⟩ := rn_int (A * B) E 53 (by omega) lg hE (by omega)
      obtain ⟨rf, rb⟩ := pfin_of f b
      exact ⟨M * 2 ^ 53, 2 * M, by omega, by omega, by omega, by rw [pval, val], rf, rb⟩
  -- the products of the parts
  obtain ⟨v1, f1_of⟩ := mul_round ah bh ahf bhf
  obtain ⟨hh, hhf, hhb⟩ := step _ _ (Ta * Tb * 2 ^ 54) (Ta * Tb) E 54 v1 f1_of
    (by rw [ahv, bhv, unit_mul Ta Tb _ _ (E + 54) (by omega)]; exact unit_shift _ E _ 54 rfl) rfl
    (by omega) (by omega) (by omega)
  obtain ⟨v2, f2_of⟩ := mul_round ah bl ahf blf
  obtain ⟨hl, hlf, hlb⟩ := step _ _ (Ta * Wb * 2 ^ 27) (Ta * Wb) E 27 v2 f2_of
    (by rw [ahv, blv, unit_mul Ta Wb _ _ (E + 27) (by omega)]; exact unit_shift _ E _ 27 rfl) rfl
    (by omega) (by omega) (by omega)
  obtain ⟨v3, f3_of⟩ := mul_round al bh alf bhf
  obtain ⟨lh, lhf, lhb⟩ := step _ _ (Wa * Tb * 2 ^ 27) (Wa * Tb) E 27 v3 f3_of
    (by rw [alv, bhv, unit_mul Wa Tb _ _ (E + 27) (by omega)]; exact unit_shift _ E _ 27 rfl) rfl
    (by omega) (by omega) (by omega)
  obtain ⟨v4, f4_of⟩ := mul_round al bl alf blf
  obtain ⟨ll, llf, llb⟩ := step _ _ (Wa * Wb) (Wa * Wb) E 0 v4 f4_of
    (by rw [alv, blv]; exact unit_mul Wa Wb _ _ E (by omega)) (by omega) (by omega) (by omega) (by omega)
  -- the sums, from the greatest
  obtain ⟨s1, g1_of⟩ := sub_round _ _ hhf pf pb
  obtain ⟨e1, e1f, e1b⟩ := step _ _ (Ta * Tb * 2 ^ 54 - P) (Ta * Tb * 4 - m) E 52 s1 g1_of
    (by rw [hh, pv]; exact unit_sub _ _ E) (by omega) (by omega) (by omega) (by omega)
  obtain ⟨s2, g2_of⟩ := add_round _ _ e1f hlf
  obtain ⟨e2, e2f, e2b⟩ := step _ _ (Ta * Tb * 2 ^ 54 - P + Ta * Wb * 2 ^ 27)
    (Ta * Tb * 2 ^ 27 - m * 2 ^ 25 + Ta * Wb) E 27 s2 g2_of
    (by rw [e1, hl]; exact unit_add _ _ E) (by omega) (by omega) (by omega) (by omega)
  obtain ⟨s3, g3_of⟩ := add_round _ _ e2f lhf
  obtain ⟨e3, e3f, e3b⟩ := step _ _ (Ta * Tb * 2 ^ 54 - P + Ta * Wb * 2 ^ 27 + Wa * Tb * 2 ^ 27)
    (Ta * Tb * 2 ^ 27 - m * 2 ^ 25 + Ta * Wb + Wa * Tb) E 27 s3 g3_of
    (by rw [e2, lh]; exact unit_add _ _ E) (by omega) (by omega) (by omega) (by omega)
  obtain ⟨s4, g4_of⟩ := add_round _ _ e3f llf
  obtain ⟨e4, e4f, e4b⟩ := step _ _ (A * B - P) (A * B - P) E 0 s4 g4_of
    (by rw [e3, ll, unit_add]; congr 2; omega) (by omega) (by omega) (by omega) (by omega)
  refine ⟨?_, e4f, e4b⟩
  rw [e4, qp, pv]
  exact (unit_sub _ _ E).symm

end Arith.Product
