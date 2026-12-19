import Arith.Product
import Arith.F32

/-!
# arith, the remainder

`arith_remainder` takes the value less the floor of the rounded quotient times the divisor. The theorems here show it
exact where the value and the divisor are integers `V` and `B` at one power, with `V` and `B` together below
`2 ^ 53` in size. The result is then `V` less the floor of `V / B` times `B`, at that power. It lies from 0 to below
`B` where `B` is above 0, and from above `B` to 0 where `B` is below 0. `arith_remainder_f32` widens, takes this
remainder and narrows.

- `zero_value`. Bits that are a zero have the value 0.
- `div_round`. The value of a quotient of finite values, with a divisor that is not a zero, is that of `round` of the
  exact quotient.
- `near_abs`. `round` of a rational other than 0 lies within half a step of it.
- `quantum_pow`. A step at a rational above 0 is at most the rational times `2 ^ -52`, plus `2 ^ -1074`.
- `floor_quotient`. The floor of `round` of `V / B` is the floor of `V / B`.
- `remainder_value`, `remainderF32_value`. The remainder is exact and lies between 0 and the divisor.
-/

namespace Arith.Remainder

open Arith Arith.Exact Arith.Floor Arith.Round Arith.Near Arith.Split Arith.Product Arith.Functions Arith.F32

/-- Bits that are a zero have the value 0. -/
theorem zero_value (y : Nat) (h : binary64.isZero y = true) : binary64.value y = 0 := by
  unfold Format.isZero at h
  simp only [decide_eq_true_eq] at h
  unfold Format.value Format.significand
  simp [h.1, h.2]

/-- The value of the quotient of two finite values, with a divisor that is not a zero, is the value of `round` of the
exact quotient. Where `round` gives finite bits below `2 ^ 64`, the quotient does too. -/
theorem div_round (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true)
    (hz : binary64.isZero y = false) :
    binary64.value (binary64.div x y) = binary64.value (binary64.round (binary64.value x / binary64.value y)) ∧
      (binary64.finite (binary64.round (binary64.value x / binary64.value y)) = true →
        binary64.round (binary64.value x / binary64.value y) < 2 ^ 64 →
        binary64.finite (binary64.div x y) = true ∧ binary64.div x y < 2 ^ 64) := by
  obtain ⟨xn, xi⟩ := not_special x hx
  obtain ⟨yn, yi⟩ := not_special y hy
  unfold Format.div
  simp only [xn, yn, xi, yi, hz, Bool.false_eq_true, or_self, and_false, ↓reduceIte]
  by_cases z : binary64.value x / binary64.value y = 0
  · simp only [z, ↓reduceIte]
    have r0 : binary64.round 0 = binary64.zero false := by
      unfold Format.round
      simp
    rw [r0]
    obtain ⟨zf, zv, zb⟩ := zero_facts (binary64.sign x ^^ binary64.sign y)
    obtain ⟨-, zv', -⟩ := zero_facts false
    exact ⟨by rw [zv, zv'], fun _ _ => ⟨zf, zb⟩⟩
  · simp only [z, ↓reduceIte]
    exact ⟨trivial, fun f b => ⟨f, b⟩⟩

/-- `round` of a rational other than 0, at most the greatest finite double in size, lies within half a step of it.
The step is `2 ^ quantum` at the size of the rational. -/
theorem near_abs (q : Rat) (hq : q ≠ 0) (big : magnitude q ≤ greatest) :
    2 * (binary64.value (binary64.round q) - q) ≤ pow2 (quantum (magnitude q)) ∧
      2 * (q - binary64.value (binary64.round q)) ≤ pow2 (quantum (magnitude q)) := by
  obtain ⟨-, -, m, val, -, lo, hi⟩ := round_near q hq big
  rw [val]
  generalize quantum (magnitude q) = Q at lo hi ⊢
  have inv : magnitude q * pow2 (-Q) * pow2 Q = magnitude q := by
    rw [Rat.mul_assoc, Rat.mul_comm (pow2 (-Q)), pow2_mul_neg, Rat.mul_one]
  have Rpos := pow2_pos Q
  have two : (1 / 2 : Rat) + 1 / 2 = 1 := by grind
  have lo2 : 2 * (m : Rat) - 1 ≤ 2 * (magnitude q * pow2 (-Q)) := by
    generalize (1 / 2 : Rat) = h at two lo
    grind
  have hi2 : 2 * (magnitude q * pow2 (-Q)) ≤ 2 * (m : Rat) + 1 := by
    generalize (1 / 2 : Rat) = h at two hi
    grind
  have lo3 := Rat.mul_le_mul_of_nonneg_right lo2 (Rat.le_of_lt Rpos)
  have hi3 := Rat.mul_le_mul_of_nonneg_right hi2 (Rat.le_of_lt Rpos)
  rw [Rat.mul_assoc 2 (magnitude q * pow2 (-Q)), inv] at lo3 hi3
  unfold magnitude at lo3 hi3
  unfold signOf
  by_cases neg : q < 0
  · simp only [neg, ↓reduceIte, decide_true] at lo3 hi3 ⊢
    constructor <;> grind
  · simp only [neg, ↓reduceIte, decide_false, Bool.false_eq_true] at lo3 hi3 ⊢
    constructor <;> grind

/-- The step at a rational `a` above 0 is at most `a * 2 ^ -52 + 2 ^ -1074`. -/
theorem quantum_pow (a : Rat) (ha : 0 < a) : pow2 (quantum a) ≤ a * pow2 (-52) + pow2 (-1074) := by
  have b := (floorLog2_bounds a ha).1
  have p52 := pow2_pos (-52)
  have p1074 := pow2_pos (-1074)
  have ap : 0 ≤ a * pow2 (-52) := Rat.mul_nonneg (Rat.le_of_lt ha) (Rat.le_of_lt p52)
  unfold quantum
  by_cases h : -1074 ≤ floorLog2 a - 52
  · rw [Int.max_eq_left h, show floorLog2 a - 52 = floorLog2 a + -52 by omega, pow2_add]
    have := Rat.mul_le_mul_of_nonneg_right b (Rat.le_of_lt p52)
    grind
  · rw [Int.max_eq_right (by omega)]
    grind

/-- The power `2 ^ k` as the rational of an integer. -/
theorem pow2_int (k : Nat) : pow2 (k : Int) = ((2 ^ k : Int) : Rat) := by
  rw [pow2_natCast]
  rfl

/-- The floor `k` of a quotient `x` of integers `V` and `B`, with `B` above 0, has `k * B` at most `V` and
`k * B + B` above `V`. -/
theorem floor_mul (x : Rat) (V B : Int) (hB : 0 < B) (hx : x * B = V) :
    x.floor * B ≤ V ∧ V < x.floor * B + B := by
  have k1 : (x.floor : Rat) ≤ x := Rat.floor_le x
  have k2 : x < ((x.floor + 1 : Int) : Rat) := Rat.lt_floor_add_one x
  have Bq : (0 : Rat) < (B : Rat) := by exact_mod_cast hB
  have kB1 : ((x.floor * B : Int) : Rat) ≤ (V : Rat) := by
    rw [Rat.intCast_mul, ← hx]
    exact Rat.mul_le_mul_of_nonneg_right k1 (Rat.le_of_lt Bq)
  have kB2 : (V : Rat) < ((x.floor * B + B : Int) : Rat) := by
    rw [show x.floor * B + B = (x.floor + 1) * B by rw [Int.add_mul, Int.one_mul], Rat.intCast_mul, ← hx]
    exact Rat.mul_lt_mul_of_pos_right k2 Bq
  exact ⟨Rat.intCast_le_intCast.mp kB1, Rat.intCast_lt_intCast.mp kB2⟩

/-- The floor of `round` of a quotient `x` of integers `V` and `B`, with `B` above 0 and `V` other than 0, is the floor
of `x`. `V` and `B` together are below `2 ^ 53` in size. `round` gives finite bits below `2 ^ 64`. -/
theorem floor_quotient (x : Rat) (V B : Int) (hB : 0 < B) (hV : V ≠ 0) (hx : x * B = V)
    (size : V.natAbs + B.natAbs < 2 ^ 53) :
    binary64.finite (binary64.round x) = true ∧ binary64.round x < 2 ^ 64 ∧
      (binary64.value (binary64.round x)).floor = x.floor := by
  obtain ⟨i1, i2⟩ := floor_mul x V B hB hx
  generalize hk : x.floor = k at i1 i2
  have Bq : (0 : Rat) < (B : Rat) := by exact_mod_cast hB
  by_cases exact : V = k * B
  · have xk : x = (k : Rat) * pow2 0 := by
      rw [pow2_zero, Rat.mul_one]
      have e : x * B = (k : Rat) * B := by rw [hx, exact, Rat.intCast_mul]
      have Bn : (B : Rat) ≠ 0 := Rat.ne_of_gt Bq
      rw [← Rat.mul_div_cancel (a := x) Bn, e, Rat.mul_div_cancel Bn]
    have kle : k.natAbs ≤ V.natAbs := by
      rw [exact, Int.natAbs_mul]
      exact Nat.le_mul_of_pos_right _ (by omega)
    obtain ⟨f, b, v⟩ := exact_int k 0 (by omega) (by decide) (by decide)
    rw [xk]
    refine ⟨f, b, ?_⟩
    rw [v, pow2_zero, Rat.mul_one, Rat.floor_intCast, ← hk, ← Rat.mul_one x, ← pow2_zero, xk, pow2_zero,
      Rat.mul_one, Rat.mul_one, Rat.floor_intCast]
  · have j1 : k * B + 1 ≤ V := by omega
    have j2 : V ≤ k * B + B - 1 := by omega
    have xne : x ≠ 0 := by
      intro x0
      rw [x0, Rat.zero_mul] at hx
      exact hV (by exact_mod_cast hx.symm)
    have Mpos := magnitude_pos x xne
    have p53 : pow2 53 = ((2 ^ 53 : Int) : Rat) := pow2_int 53
    have sizeR : ((V + B + 1 : Int) : Rat) ≤ ((2 ^ 53 : Int) : Rat) ∧
        ((-V + B + 1 : Int) : Rat) ≤ ((2 ^ 53 : Int) : Rat) :=
      ⟨Rat.intCast_le_intCast.mpr (by omega), Rat.intCast_le_intCast.mpr (by omega)⟩
    simp only [Rat.intCast_add, Rat.intCast_neg, Rat.intCast_one] at sizeR
    rw [← p53] at sizeR
    have mB : magnitude x * B + B + 1 ≤ pow2 53 := by
      unfold magnitude
      by_cases neg : x < 0
      · simp only [neg, ↓reduceIte]
        grind
      · simp only [neg, ↓reduceIte]
        grind
    have B1 : (1 : Rat) ≤ B := by exact_mod_cast hB
    have Mle : magnitude x ≤ pow2 53 := by
      have := Rat.mul_le_mul_of_nonneg_left B1 (Rat.le_of_lt Mpos)
      grind
    have big : magnitude x ≤ greatest :=
      Rat.le_trans Mle (Rat.le_trans (pow2_le_pow2 (by decide)) pow1023_le)
    obtain ⟨f, b, -⟩ := round_near x xne big
    obtain ⟨n1, n2⟩ := near_abs x xne big
    have qp := quantum_pow (magnitude x) Mpos
    generalize pow2 (quantum (magnitude x)) = R at n1 n2 qp
    generalize binary64.value (binary64.round x) = r at n1 n2 ⊢
    have p52 := pow2_pos (-52)
    have small : pow2 (-1074) ≤ pow2 (-52) := pow2_le_pow2 (by decide)
    have unit : pow2 53 * pow2 (-52) = 2 := by rw [← pow2_add]; exact pow2_one
    have s1 := Rat.mul_le_mul_of_nonneg_right qp (Rat.le_of_lt Bq)
    have s2 := Rat.mul_le_mul_of_nonneg_right mB (Rat.le_of_lt p52)
    have s3 := Rat.mul_le_mul_of_nonneg_right small (Rat.le_of_lt Bq)
    have RB : R * B < 2 := by grind
    have c1 : ((k * B + 1 : Int) : Rat) ≤ V := Rat.intCast_le_intCast.mpr j1
    have c2 : (V : Rat) ≤ ((k * B + B - 1 : Int) : Rat) := Rat.intCast_le_intCast.mpr j2
    simp only [Rat.intCast_add, Rat.intCast_sub, Rat.intCast_mul, Rat.intCast_one] at c1 c2
    have lower : (k : Rat) ≤ r := by
      apply Rat.not_lt.mp
      intro h
      have t : 2 * (x - k) < R := by grind
      have t2 := Rat.mul_lt_mul_of_pos_right t Bq
      grind
    have upper : r < ((k + 1 : Int) : Rat) := by
      apply Rat.not_le.mp
      intro h
      rw [Rat.intCast_add, Rat.intCast_one] at h
      have t : 2 * ((k : Rat) + 1 - x) ≤ R := by grind
      have t2 := Rat.mul_le_mul_of_nonneg_right t (Rat.le_of_lt Bq)
      grind
    refine ⟨f, b, ?_⟩
    have a1 := Rat.le_floor_iff.mpr lower
    have a2 := Rat.floor_lt_iff.mpr upper
    omega

/-- The remainder of finite bits `v` by finite bits `b`, whose values are integers `V` and `B` at one power `e`. `B` is
other than 0, `V` and `B` together are below `2 ^ 53` in size, and `e` lies from -1074 to 970. The result is
`V - k * B` at the power `e`, with `k` the floor of `V / B`. It lies from 0 to below `B` where `B` is above 0, and
from above `B` to 0 where `B` is below 0. Its bits are finite and below `2 ^ 64`. -/
theorem remainder_value (v b : Nat) (fv : binary64.finite v = true)
    (fb : binary64.finite b = true) (V B e : Int) (hV : binary64.value v = (V : Rat) * pow2 e)
    (hBv : binary64.value b = (B : Rat) * pow2 e) (hB : B ≠ 0) (size : V.natAbs + B.natAbs < 2 ^ 53)
    (he : -1074 ≤ e) (top : e ≤ 970) :
    ∃ k : Int, k = ((V : Rat) / B).floor ∧
      binary64.value (remainder v b) = ((V - k * B : Int) : Rat) * pow2 e ∧
      binary64.finite (remainder v b) = true ∧ remainder v b < 2 ^ 64 ∧
      (0 < B → 0 ≤ V - k * B ∧ V - k * B < B) ∧ (B < 0 → B < V - k * B ∧ V - k * B ≤ 0) := by
  have Bq : (B : Rat) ≠ 0 := by exact_mod_cast hB
  have pne := Rat.ne_of_gt (pow2_pos e)
  have hz : binary64.isZero b = false := by
    cases h : binary64.isZero b
    · rfl
    · have z := zero_value b h
      rw [hBv] at z
      rcases Rat.mul_eq_zero.mp z with z | z
      · exact absurd z Bq
      · exact absurd z pne
  unfold Functions.remainder Functions.sub Functions.mul Functions.div
  obtain ⟨dval, dfin_of⟩ := div_round v b fv fb hz
  generalize hq : binary64.value v / binary64.value b = q at dval dfin_of
  have qB : q * B = V := by
    have h1 : q * ((B : Rat) * pow2 e) = (V : Rat) * pow2 e := by
      rw [← hq, ← hV, ← hBv]
      exact Rat.div_mul_cancel (by rw [hBv]; exact fun z => (Rat.mul_eq_zero.mp z).elim Bq pne)
    calc q * B = q * B * (pow2 e * pow2 (-e)) := by rw [pow2_mul_neg, Rat.mul_one]
      _ = q * ((B : Rat) * pow2 e) * pow2 (-e) := by grind
      _ = (V : Rat) * pow2 e * pow2 (-e) := by rw [h1]
      _ = V := by rw [Rat.mul_assoc, pow2_mul_neg, Rat.mul_one]
  have qV : q = (V : Rat) / B := by rw [← qB, Rat.mul_div_cancel Bq]
  -- the quotient and its floor
  obtain ⟨dfin, db, dfloor⟩ : binary64.finite (binary64.div v b) = true ∧ binary64.div v b < 2 ^ 64 ∧
      (binary64.value (binary64.div v b)).floor = q.floor := by
    by_cases V0 : V = 0
    · have q0 : q = 0 := by rw [qV, V0, Rat.div_def]; simp
      rw [q0] at dval dfin_of
      have r0 : binary64.round 0 = binary64.zero false := by
        unfold Format.round
        simp
      obtain ⟨zf, zv, zb⟩ := zero_facts false
      rw [r0] at dval dfin_of
      obtain ⟨f, b⟩ := dfin_of zf zb
      refine ⟨f, b, ?_⟩
      rw [dval, zv, q0]
    · rcases Int.lt_or_gt_of_ne hB with neg | pos
      · have qB' : q * ((-B : Int) : Rat) = ((-V : Int) : Rat) := by
          rw [Rat.intCast_neg, Rat.intCast_neg, ← qB]
          grind
        obtain ⟨f, b, fl⟩ := floor_quotient q (-V) (-B) (by omega) (by omega) qB' (by omega)
        obtain ⟨rf, rb⟩ := dfin_of f b
        exact ⟨rf, rb, by rw [dval, fl]⟩
      · obtain ⟨f, b, fl⟩ := floor_quotient q V B pos V0 qB size
        obtain ⟨rf, rb⟩ := dfin_of f b
        exact ⟨rf, rb, by rw [dval, fl]⟩
  obtain ⟨ffin, fval⟩ := floor_value _ db dfin
  rw [dfloor] at fval
  -- the bounds of the floor times the divisor
  have kb : (0 < B → q.floor * B ≤ V ∧ V < q.floor * B + B) ∧
      (B < 0 → q.floor * B ≥ V ∧ V > q.floor * B + B) := by
    refine ⟨fun pos => floor_mul q V B pos qB, fun neg => ?_⟩
    have qB' : q * ((-B : Int) : Rat) = ((-V : Int) : Rat) := by
      rw [Rat.intCast_neg, Rat.intCast_neg, ← qB]
      grind
    have := floor_mul q (-V) (-B) (by omega) qB'
    simp only [Int.mul_neg] at this
    omega
  generalize hk : q.floor = k at fval kb
  -- the product of the floor and the divisor
  obtain ⟨mval, mfin_of⟩ := mul_round _ b ffin fb
  have kBsize : (k * B).natAbs < 2 ^ 53 := by
    rcases Int.lt_or_gt_of_ne hB with neg | pos
    · have := kb.2 neg
      omega
    · have := kb.1 pos
      omega
  obtain ⟨m, mf, mb⟩ := step _ _ (k * B) (k * B) e 0 mval mfin_of
    (by rw [fval, hBv]; exact (show (k : Rat) = (k : Rat) * pow2 0 by rw [pow2_zero, Rat.mul_one]) ▸
      unit_mul k B 0 e e (by omega)) (by omega) kBsize (by omega) (by omega)
  -- the value less that product
  obtain ⟨sval, sfin_of⟩ := sub_round v _ fv mf mb
  obtain ⟨s, sf, sb⟩ := step _ _ (V - k * B) (V - k * B) e 0 sval sfin_of
    (by rw [hV, m]; exact unit_sub V (k * B) e) (by omega) (by
      rcases Int.lt_or_gt_of_ne hB with neg | pos
      · have := kb.2 neg
        omega
      · have := kb.1 pos
        omega) (by omega) (by omega)
  refine ⟨k, ?_, s, sf, sb, fun pos => ?_, fun neg => ?_⟩
  · rw [← hk, qV]
  · have := kb.1 pos
    omega
  · have := kb.2 neg
    omega

/-- The remainder of finite floats `v` by `b`, whose values are integers `V` and `B` at one power `e`. `B` is other
than 0, `V` and `B` together are below `2 ^ 24` in size, and `e` lies from -149 to 104. The result is `V - k * B` at
the power `e`, with `k` the floor of `V / B`, as finite float bits below `2 ^ 32`. -/
theorem remainderF32_value (v b : Nat) (fv : binary32.finite v = true) (fb : binary32.finite b = true) (V B e : Int)
    (hV : binary32.value v = (V : Rat) * pow2 e) (hBv : binary32.value b = (B : Rat) * pow2 e) (hB : B ≠ 0)
    (size : V.natAbs + B.natAbs < 2 ^ 24) (he : -149 ≤ e) (top : e ≤ 104) :
    ∃ k : Int, k = ((V : Rat) / B).floor ∧
      binary32.value (remainderF32 v b) = ((V - k * B : Int) : Rat) * pow2 e ∧
      binary32.finite (remainderF32 v b) = true ∧ remainderF32 v b < 2 ^ 32 ∧
      (0 < B → 0 ≤ V - k * B ∧ V - k * B < B) ∧ (B < 0 → B < V - k * B ∧ V - k * B ≤ 0) := by
  obtain ⟨wvf, wvv, -⟩ := widen_value v fv
  obtain ⟨wbf, wbv, -⟩ := widen_value b fb
  rw [hV] at wvv
  rw [hBv] at wbv
  obtain ⟨k, hk, val, fin, -, pos, neg⟩ :=
    remainder_value (widen v) (widen b) wvf wbf V B e wvv wbv hB (by omega) (by omega) (by omega)
  have Rsize : (V - k * B).natAbs < 2 ^ 24 := by
    rcases Int.lt_or_gt_of_ne hB with n | p
    · have := neg n
      omega
    · have := pos p
      omega
  have L : (V - k * B).natAbs.log2 < 24 := by
    rcases Nat.eq_zero_or_pos (V - k * B).natAbs with h | h
    · rw [h]
      decide
    · exact (Nat.log2_lt (by omega)).mpr Rsize
  have sv : binary64.value (remainder (widen v) (widen b)) =
      signOf (decide (V - k * B < 0)) * (((V - k * B).natAbs : Nat) : Rat) * pow2 e := by
    rw [val, int_signed]
  obtain ⟨nf, nv, nb⟩ := narrow_exact _ fin _ _ e sv Rsize he (by omega)
  unfold Functions.remainderF32
  exact ⟨k, hk, by rw [nv, val], nf, nb, pos, neg⟩

end Arith.Remainder
