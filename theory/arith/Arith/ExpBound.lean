import Mathlib.Analysis.SpecialFunctions.Log.Deriv
import Mathlib.Analysis.Complex.Exponential
import Arith.Absolute

/-!
# arith, the exponential against the real exponential

`arith_exp` takes the nearest whole count of `ln 2` in the power. It takes the rest of the power from the count times
`ln 2` in two parts, and sums the series of the exponential at the rest. A scale by `2 ^ count` gives the result.

- `log_two_near`. The two parts `ln2High` and `ln2Low` of `ln 2` add to within `2 ^ -84` of the real `log 2`.
- `recip_facts`, `recip_small`. A coefficient `1 / k` of the series lies within `2 ^ -53` of `1 / k`.
- `horner_step`. One step of Horner's rule at a value of at most `7 / 20` in size keeps the sum within
  `6 * 2 ^ -53` of the exact step.
- `expSum`, `exp_series`. The series to the term of `1 / 12!` lies within `8 * 2 ^ -53` of the real exponential.
- `log2EValue`, `ln2High_facts`, `ln2Low_facts`, `log2E_facts`, `expEnds_facts`. The values of the constants.
- `nearest_half`. `nearest` of a value and its whole part lies within 1/2 of the value.
- `scale_exact`. A product by `2 ^ p` is exact where it lies from `2 ^ -1022` to below `2 ^ 1024` in size.
- `expCount`, `expLeft`, `count_facts`, `left_facts`. The count `N` lies from -1021 to 1023. The rest lies within
  `2 ^ -53` of `V - N * log 2`, and that real rest is at most `0.3466` in size.
- `exp_steps`, `half_step`, `exp_bound`. `arith_exp` of a power `V` from -708 to 709 lies within `2 ^ -49` of the
  real exponential of `V`, times that exponential.
-/

namespace Arith.ExpBound

open Arith Arith.Exact Arith.Real

/-- The value of `ln2High` as a rational. -/
def ln2HighValue : Rat := 6243314766446592 * pow2 (-53)

/-- The value of `ln2Low` as a rational. -/
def ln2LowValue : Rat := 7382048951581814 * pow2 (-85)

/-- `ln2High` and `ln2Low` add to within `2 ^ -84` of the real `log 2`. The series of `log (1 - x)` at `x = 1 / 2`, to
85 terms, lies within `2 ^ -85` of `-log 2`. -/
theorem log_two_near :
    |Real.log 2 - ((ln2HighValue + ln2LowValue : Rat) : ℝ)| ≤ (2 : ℝ) ^ (-84 : ℤ) := by
  have t : |(2⁻¹ : ℝ)| = 2⁻¹ := by rw [abs_of_pos]; simp
  have z := Real.abs_log_sub_add_sum_range_le (show |(2⁻¹ : ℝ)| < 1 by rw [t]; norm_num) 85
  rw [t] at z
  norm_num1 at z
  rw [one_div (2 : ℝ), Real.log_inv, ← sub_eq_add_neg, _root_.abs_sub_comm] at z
  unfold ln2HighValue ln2LowValue
  norm_num [pow2]
  rw [abs_le] at z ⊢
  constructor <;> linarith [z.1, z.2]

/-- `div one (lit q)` of a whole `q = k` from 2 to below `2 ^ 53` gives finite bits within `2 ^ -53` of `1 / k`. -/
theorem recip_facts (q : Rat) (k : Nat) (hq : q = k) (hk : 2 ≤ k) (hk53 : k < 2 ^ 53) :
    binary64.finite (Functions.div Functions.one (Functions.lit q)) = true ∧
      Functions.div Functions.one (Functions.lit q) < 2 ^ 64 ∧
      |(binary64.value (Functions.div Functions.one (Functions.lit q)) : ℝ) - 1 / (k : ℝ)| ≤ 1 / 2 ^ 53 := by
  have form : q = signOf false * (k : Rat) * pow2 0 := by
    rw [hq, pow2_zero]
    simp [signOf]
  have L : k.log2 < 53 := (Nat.log2_lt (by omega)).mpr hk53
  obtain ⟨lf, -, lv, -⟩ := round_exact false k 0 (by omega) hk53 (by decide) (by omega)
  rw [← form] at lf lv
  have lv' : binary64.value (Functions.lit q) = (k : Rat) := by
    unfold Functions.lit
    rw [lv, form, pow2_zero]
    simp [signOf]
  obtain ⟨of, -, ov, -⟩ := Floor.one_facts
  have kR : (binary64.value (Functions.lit q) : ℝ) = (k : ℝ) := by rw [lv']; norm_num
  have oR : (binary64.value Functions.one : ℝ) = 1 := by rw [ov]; norm_num
  have k2 : (2 : ℝ) ≤ (k : ℝ) := by exact_mod_cast hk
  have nz : binary64.value (Functions.lit q) ≠ 0 := by
    rw [lv']
    exact_mod_cast (show k ≠ 0 by omega)
  have r0 : 0 < 1 / (k : ℝ) := by positivity
  have r1 : 1 / (k : ℝ) ≤ 1 / 2 := one_div_le_one_div_of_le (by norm_num) k2
  have g : (1 : ℝ) ≤ 2 ^ (1023 : ℤ) := one_le_zpow₀ (by norm_num) (by norm_num)
  obtain ⟨df, db, de⟩ := Absolute.div_abs Functions.one (Functions.lit q) of lf nz
    (by rw [oR, kR, abs_of_pos r0]; exact le_trans (le_trans r1 (by norm_num)) g)
  rw [oR, kR, abs_of_pos r0] at de
  have η : (2 : ℝ) ^ (-1075 : ℤ) ≤ 1 / 2 ^ 60 := by
    rw [show (1 : ℝ) / 2 ^ 60 = 2 ^ (-60 : ℤ) by norm_num]
    exact zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  rw [u] at de
  refine ⟨df, db, le_trans de ?_⟩
  nlinarith

/-- One step of Horner's rule at `x` with `|x| ≤ 7 / 20`. A sum within `6 * 2 ^ -53` of `T`, with `|T| ≤ 2`, and a
coefficient within `2 ^ -53` of `C`, with `|C| ≤ 1`, give a step within `6 * 2 ^ -53` of `T * x + C`. That value is
at most 2 in size. -/
theorem horner_step (x s c : Nat) (fx : binary64.finite x = true) (fs : binary64.finite s = true)
    (fc : binary64.finite c = true) (T C : ℝ) (hx : |(binary64.value x : ℝ)| ≤ 7 / 20) (hT : |T| ≤ 2)
    (hs : |(binary64.value s : ℝ) - T| ≤ 6 / 2 ^ 53) (hC : |C| ≤ 1)
    (hc : |(binary64.value c : ℝ) - C| ≤ 1 / 2 ^ 53) :
    binary64.finite (Functions.horner x s c) = true ∧ Functions.horner x s c < 2 ^ 64 ∧
      |T * (binary64.value x : ℝ) + C| ≤ 2 ∧
      |(binary64.value (Functions.horner x s c) : ℝ) - (T * (binary64.value x : ℝ) + C)| ≤ 6 / 2 ^ 53 := by
  have η0 : (0 : ℝ) ≤ 2 ^ (-1075 : ℤ) := by positivity
  have η1 : (2 : ℝ) ^ (-1075 : ℤ) ≤ 1 / 2 ^ 60 := by
    rw [show (1 : ℝ) / 2 ^ 60 = 2 ^ (-60 : ℤ) by norm_num]
    exact zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have g : (2 : ℝ) ≤ 2 ^ (1023 : ℤ) := by
    calc (2 : ℝ) = 2 ^ (1 : ℤ) := by norm_num
      _ ≤ 2 ^ (1023 : ℤ) := zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  have sabs : |(binary64.value s : ℝ)| ≤ 2 + 6 / 2 ^ 53 := by
    have := abs_sub_abs_le_abs_sub (binary64.value s : ℝ) T
    linarith
  have P : |(binary64.value s : ℝ) * (binary64.value x : ℝ)| ≤ 71 / 100 := by
    rw [abs_mul]
    have := mul_le_mul sabs hx (abs_nonneg _) (by positivity)
    linarith
  have D : |(binary64.value s : ℝ) * (binary64.value x : ℝ) - T * (binary64.value x : ℝ)| ≤
      6 / 2 ^ 53 * (7 / 20) := by
    rw [← sub_mul, abs_mul]
    exact mul_le_mul hs hx (abs_nonneg _) (by positivity)
  have Tx : |T * (binary64.value x : ℝ)| ≤ 7 / 10 := by
    rw [abs_mul]
    have := mul_le_mul hT hx (abs_nonneg _) (by norm_num)
    linarith
  have B : |T * (binary64.value x : ℝ) + C| ≤ 2 := by
    have := abs_add_le (T * (binary64.value x : ℝ)) C
    linarith
  obtain ⟨mf, mb, me⟩ := Absolute.mul_abs s x fs fx (le_trans P (le_trans (by norm_num) g))
  rw [u] at me
  have me' : |(binary64.value (Functions.mul s x) : ℝ) - (binary64.value s : ℝ) * (binary64.value x : ℝ)| ≤
      71 / 100 * (1 / 2 ^ 53) + 1 / 2 ^ 60 := by
    have := mul_le_mul_of_nonneg_right P (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  have M : |(binary64.value (Functions.mul s x) : ℝ) + (binary64.value c : ℝ)| ≤ 2 := by
    have m1 := abs_sub_abs_le_abs_sub (binary64.value (Functions.mul s x) : ℝ)
      ((binary64.value s : ℝ) * (binary64.value x : ℝ))
    have c1 := abs_sub_abs_le_abs_sub (binary64.value c : ℝ) C
    have := abs_add_le (binary64.value (Functions.mul s x) : ℝ) (binary64.value c : ℝ)
    linarith
  obtain ⟨af, ab, ae⟩ := Absolute.add_abs (Functions.mul s x) c mf fc (le_trans M g)
  rw [u] at ae
  unfold Functions.horner
  refine ⟨af, ab, B, ?_⟩
  have ae' : |(binary64.value (Functions.add (Functions.mul s x) c) : ℝ) -
      ((binary64.value (Functions.mul s x) : ℝ) + (binary64.value c : ℝ))| ≤ 2 * (1 / 2 ^ 53) + 1 / 2 ^ 60 := by
    have := mul_le_mul_of_nonneg_right M (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  rw [abs_le] at ae' me' D hc ⊢
  constructor <;> linarith

/-- The series of `arith_exp` at the bits `left`: the terms from `1 / 12!` down to 1, by Horner's rule. -/
def expSum (left : Nat) : Nat :=
  let sum := Functions.div Functions.one (Functions.lit 479001600)
  let sum := Functions.horner left sum (Functions.div Functions.one (Functions.lit 39916800))
  let sum := Functions.horner left sum (Functions.div Functions.one (Functions.lit 3628800))
  let sum := Functions.horner left sum (Functions.div Functions.one (Functions.lit 362880))
  let sum := Functions.horner left sum (Functions.div Functions.one (Functions.lit 40320))
  let sum := Functions.horner left sum (Functions.div Functions.one (Functions.lit 5040))
  let sum := Functions.horner left sum (Functions.div Functions.one (Functions.lit 720))
  let sum := Functions.horner left sum (Functions.div Functions.one (Functions.lit 120))
  let sum := Functions.horner left sum (Functions.div Functions.one (Functions.lit 24))
  let sum := Functions.horner left sum (Functions.div Functions.one (Functions.lit 6))
  let sum := Functions.horner left sum Functions.half
  let sum := Functions.horner left sum Functions.one
  Functions.horner left sum Functions.one

/-- A coefficient of at most 1 in size, within `2 ^ -53` of a whole `k` from 2, in the form of `horner_step`. -/
theorem recip_small (k : Nat) (hk : 2 ≤ k) : |1 / (k : ℝ)| ≤ 1 := by
  have k2 : (2 : ℝ) ≤ (k : ℝ) := by exact_mod_cast hk
  rw [abs_of_pos (by positivity)]
  exact le_trans (one_div_le_one_div_of_le (by norm_num) k2) (by norm_num)

/-- The series of `arith_exp` at finite bits of a value `x` with `|x| ≤ 7 / 20` lies within `8 * 2 ^ -53` of the real
exponential of `x`. Its bits are finite and below `2 ^ 64`. -/
theorem exp_series (x : Nat) (fx : binary64.finite x = true) (hx : |(binary64.value x : ℝ)| ≤ 7 / 20) :
    binary64.finite (expSum x) = true ∧ expSum x < 2 ^ 64 ∧
      |(binary64.value (expSum x) : ℝ) - Real.exp (binary64.value x : ℝ)| ≤ 8 / 2 ^ 53 := by
  obtain ⟨f12, -, e12⟩ := recip_facts 479001600 479001600 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨g11, -, c11⟩ := recip_facts 39916800 39916800 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨g10, -, c10⟩ := recip_facts 3628800 3628800 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨g9, -, c9⟩ := recip_facts 362880 362880 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨g8, -, c8⟩ := recip_facts 40320 40320 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨g7, -, c7⟩ := recip_facts 5040 5040 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨g6, -, c6⟩ := recip_facts 720 720 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨g5, -, c5⟩ := recip_facts 120 120 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨g4, -, c4⟩ := recip_facts 24 24 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨g3, -, c3⟩ := recip_facts 6 6 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨hf, hv, -⟩ := Round.half_facts
  obtain ⟨of, -, ov, -⟩ := Floor.one_facts
  have c2 : |(binary64.value Functions.half : ℝ) - 1 / 2| ≤ 1 / 2 ^ 53 := by
    rw [hv]
    norm_num
  have c1 : |(binary64.value Functions.one : ℝ) - 1| ≤ 1 / 2 ^ 53 := by
    rw [ov]
    norm_num
  have T12 : |1 / ((479001600 : Nat) : ℝ)| ≤ 2 := le_trans (recip_small _ (by norm_num)) (by norm_num)
  obtain ⟨f11, -, B11, e11⟩ := horner_step x _ _ fx f12 g11 _ _ hx T12 (le_trans e12 (by norm_num))
    (recip_small _ (by norm_num)) c11
  obtain ⟨f10, -, B10, e10⟩ := horner_step x _ _ fx f11 g10 _ _ hx B11 e11 (recip_small _ (by norm_num)) c10
  obtain ⟨f9, -, B9, e9⟩ := horner_step x _ _ fx f10 g9 _ _ hx B10 e10 (recip_small _ (by norm_num)) c9
  obtain ⟨f8, -, B8, e8⟩ := horner_step x _ _ fx f9 g8 _ _ hx B9 e9 (recip_small _ (by norm_num)) c8
  obtain ⟨f7, -, B7, e7⟩ := horner_step x _ _ fx f8 g7 _ _ hx B8 e8 (recip_small _ (by norm_num)) c7
  obtain ⟨f6, -, B6, e6⟩ := horner_step x _ _ fx f7 g6 _ _ hx B7 e7 (recip_small _ (by norm_num)) c6
  obtain ⟨f5, -, B5, e5⟩ := horner_step x _ _ fx f6 g5 _ _ hx B6 e6 (recip_small _ (by norm_num)) c5
  obtain ⟨f4, -, B4, e4⟩ := horner_step x _ _ fx f5 g4 _ _ hx B5 e5 (recip_small _ (by norm_num)) c4
  obtain ⟨f3, -, B3, e3⟩ := horner_step x _ _ fx f4 g3 _ _ hx B4 e4 (recip_small _ (by norm_num)) c3
  obtain ⟨f2, -, B2, e2⟩ := horner_step x _ _ fx f3 hf _ _ hx B3 e3 (by norm_num) c2
  obtain ⟨f1, -, B1, e1⟩ := horner_step x _ _ fx f2 of _ _ hx B2 e2 (by norm_num) c1
  obtain ⟨f0, b0, -, e0⟩ := horner_step x _ _ fx f1 of _ _ hx B1 e1 (by norm_num) c1
  unfold expSum
  dsimp only
  refine ⟨f0, b0, ?_⟩
  generalize (binary64.value x : ℝ) = X at hx e0 ⊢
  have tb := Real.exp_bound (x := X) (by linarith [abs_nonneg X]) (n := 13) (by norm_num)
  have p13 : |X| ^ 13 ≤ (7 / 20) ^ 13 := pow_le_pow_left₀ (abs_nonneg X) hx 13
  have r : |X| ^ 13 * ((Nat.succ 13 : ℝ) / ((Nat.factorial 13 : ℝ) * (13 : ℕ))) ≤ 2 / 2 ^ 53 := by
    refine le_trans (mul_le_mul_of_nonneg_right p13 (by positivity)) ?_
    norm_num [Nat.factorial]
  have tb2 := le_trans tb r
  simp only [Finset.sum_range_succ, Finset.sum_range_zero, Nat.factorial] at tb2
  push_cast at tb2 e0
  rw [abs_le] at tb2 e0 ⊢
  constructor <;> linarith [tb2.1, tb2.2, e0.1, e0.2]

/-- The value of `log2E` as a rational. -/
def log2EValue : Rat := 6497320848556798 * pow2 (-52)

/-- The bits of `ln2High` hold `ln2HighValue`. -/
theorem ln2High_facts : binary64.finite Functions.ln2High = true ∧ Functions.ln2High < 2 ^ 64 ∧
    binary64.value Functions.ln2High = ln2HighValue := by
  obtain ⟨f, b, v⟩ := Absolute.lit_value 0.6931471803691238 6243314766446592 (-1) (by norm_num [pow2])
    (by norm_num [pow2]) (by decide) (by decide) (by norm_num [pow2]) (by norm_num [pow2])
  unfold Functions.ln2High
  refine ⟨f, b, ?_⟩
  rw [v, show (-1 : Int) - 52 = -53 by decide]
  rfl

/-- The bits of `ln2Low` hold `ln2LowValue`. -/
theorem ln2Low_facts : binary64.finite Functions.ln2Low = true ∧ Functions.ln2Low < 2 ^ 64 ∧
    binary64.value Functions.ln2Low = ln2LowValue := by
  obtain ⟨f, b, v⟩ := Absolute.lit_value 1.9082149292705877e-10 7382048951581814 (-33) (by norm_num [pow2])
    (by norm_num [pow2]) (by decide) (by decide) (by norm_num [pow2]) (by norm_num [pow2])
  unfold Functions.ln2Low
  refine ⟨f, b, ?_⟩
  rw [v, show (-33 : Int) - 52 = -85 by decide]
  rfl

/-- The bits of `log2E` hold `log2EValue`. -/
theorem log2E_facts : binary64.finite Functions.log2E = true ∧ Functions.log2E < 2 ^ 64 ∧
    binary64.value Functions.log2E = log2EValue := by
  obtain ⟨f, b, v⟩ := Absolute.lit_value 1.4426950408889634 6497320848556798 0 (by norm_num [pow2])
    (by norm_num [pow2]) (by decide) (by decide) (by norm_num [pow2]) (by norm_num [pow2])
  unfold Functions.log2E
  refine ⟨f, b, ?_⟩
  rw [v, show (0 : Int) - 52 = -52 by decide]
  rfl

/-- The bits of `expMax` hold 709, and the bits of `expMin` hold -745. -/
theorem expEnds_facts : binary64.finite Functions.expMax = true ∧ binary64.value Functions.expMax = 709 ∧
    binary64.finite Functions.expMin = true ∧ binary64.value Functions.expMin = -745 := by
  obtain ⟨f1, -, v1, -⟩ := round_exact false 709 0 (by decide) (by decide) (by decide) (by decide)
  obtain ⟨f2, -, v2, -⟩ := round_exact true 745 0 (by decide) (by decide) (by decide) (by decide)
  have e1 : signOf false * ((709 : Nat) : Rat) * pow2 0 = 709 := by norm_num [signOf, pow2]
  have e2 : signOf true * ((745 : Nat) : Rat) * pow2 0 = -745 := by norm_num [signOf, pow2]
  rw [e1] at f1 v1
  rw [e2] at f2 v2
  exact ⟨f1, v1, f2, v2⟩

/-- `nearest` of the value of bits and their whole part lies within 1/2 of the value. -/
theorem nearest_half (y : Nat) :
    |((Round.nearest (binary64.value y) (binary64.truncate y) : Int) : ℝ) - (binary64.value y : ℝ)| ≤ 1 / 2 := by
  unfold Format.truncate
  generalize binary64.value y = q
  have near : (q : ℝ) - 1 < ((if q < 0 then -(-q).floor else q.floor : Int) : ℝ) ∧
      ((if q < 0 then -(-q).floor else q.floor : Int) : ℝ) < (q : ℝ) + 1 := by
    have a1 := Rat.floor_le (-q)
    have a2 := Rat.lt_floor_add_one (-q)
    have b1 := Rat.floor_le q
    have b2 := Rat.lt_floor_add_one q
    have c1 : (((-q).floor : Int) : ℝ) ≤ ((-q : Rat) : ℝ) := by exact_mod_cast a1
    have c2 : ((-q : Rat) : ℝ) < (((-q).floor : Int) : ℝ) + 1 := by exact_mod_cast a2
    have d1 : ((q.floor : Int) : ℝ) ≤ (q : ℝ) := by exact_mod_cast b1
    have d2 : (q : ℝ) < ((q.floor : Int) : ℝ) + 1 := by exact_mod_cast b2
    push_cast at c1 c2
    split_ifs <;> push_cast <;> constructor <;> linarith
  generalize (if q < 0 then -(-q).floor else q.floor : Int) = T at near ⊢
  unfold Round.nearest
  split_ifs with h1 h2
  · have h1' := (Rat.cast_le (K := ℝ)).mpr h1
    push_cast at h1' ⊢
    rw [abs_le]
    constructor <;> linarith
  · have h2' := (Rat.cast_le (K := ℝ)).mpr h2
    push_cast at h2' ⊢
    rw [abs_le]
    constructor <;> linarith
  · have h1' := (Rat.cast_lt (K := ℝ)).mpr (not_le.mp h1)
    have h2' := (Rat.cast_lt (K := ℝ)).mpr (not_le.mp h2)
    push_cast at h1' h2'
    rw [abs_le]
    constructor <;> linarith

/-- Finite bits below `2 ^ 64` times `2 ^ p`, with `p` from -1022 to 1023, are exact where the product lies from
`2 ^ -1022` to below `2 ^ 1024` in size. -/
theorem scale_exact (v : Nat) (p : Int) (hv : v < 2 ^ 64) (fv : binary64.finite v = true) (low : -1022 ≤ p)
    (high : p ≤ 1023) (lo : (2 : ℝ) ^ (-1022 : ℤ) ≤ |(binary64.value v : ℝ) * 2 ^ p|)
    (hi : |(binary64.value v : ℝ) * 2 ^ p| < (2 : ℝ) ^ (1024 : ℤ)) :
    binary64.finite (Functions.mul v (Functions.twoTo p)) = true ∧
      binary64.value (Functions.mul v (Functions.twoTo p)) = binary64.value v * pow2 p ∧
      Functions.mul v (Functions.twoTo p) < 2 ^ 64 := by
  have hval : binary64.value v = signOf (binary64.sign v) * (binary64.significand v : Rat) *
      pow2 (binary64.scale v) := rfl
  have frac := (Bits.decompose v hv).2.2
  have hm53 : binary64.significand v < 2 ^ 53 := by
    unfold Format.significand
    split <;> (try rw [fractionBits]) <;> omega
  have mag : |(binary64.value v : ℝ) * 2 ^ p| =
      (binary64.significand v : ℝ) * 2 ^ (binary64.scale v + p) := by
    rw [hval, zpow_add₀ (by norm_num)]
    push_cast
    rw [pow2_real]
    unfold signOf
    split <;> simp only [abs_mul, Nat.abs_cast, abs_zpow, abs_two] <;> ring
  rw [mag] at lo hi
  have m53 : (binary64.significand v : ℝ) < 2 ^ (53 : ℤ) := by
    calc (binary64.significand v : ℝ) < (2 : ℝ) ^ (53 : ℕ) := by exact_mod_cast hm53
      _ = 2 ^ (53 : ℤ) := by norm_num
  have he : -1074 ≤ binary64.scale v + p := by
    by_contra h
    have h' : binary64.scale v + p ≤ -1075 := by omega
    have z := zpow_le_zpow_right₀ (show (1 : ℝ) ≤ 2 by norm_num) h'
    have m0 : (0 : ℝ) ≤ (binary64.significand v : ℝ) := by positivity
    have := mul_le_mul_of_nonneg_left z m0
    have w : (binary64.significand v : ℝ) * 2 ^ (-1075 : ℤ) < 2 ^ (53 : ℤ) * 2 ^ (-1075 : ℤ) :=
      mul_lt_mul_of_pos_right m53 (by positivity)
    rw [← zpow_add₀ (by norm_num), show (53 : ℤ) + -1075 = -1022 by norm_num] at w
    exact absurd (lt_of_le_of_lt (le_trans lo this) w) (lt_irrefl _)
  have mpos : 0 < binary64.significand v := by
    rcases Nat.eq_zero_or_pos (binary64.significand v) with h | h
    · rw [h] at lo
      simp at lo
      exact absurd lo (not_le.mpr (by positivity))
    · exact h
  have top : ((binary64.significand v).log2 : Int) + (binary64.scale v + p) ≤ 1023 := by
    have pl : 2 ^ (binary64.significand v).log2 ≤ binary64.significand v := Nat.log2_self_le (by omega)
    have pl' : (2 : ℝ) ^ ((binary64.significand v).log2 : ℤ) ≤ (binary64.significand v : ℝ) := by
      rw [zpow_natCast]
      exact_mod_cast pl
    have := mul_le_mul_of_nonneg_right pl' (show (0 : ℝ) ≤ 2 ^ (binary64.scale v + p) by positivity)
    rw [← zpow_add₀ (by norm_num)] at this
    have lt := lt_of_le_of_lt this hi
    have := (zpow_lt_zpow_iff_right₀ (show (1 : ℝ) < 2 by norm_num)).mp lt
    omega
  exact Scale.mul_twoTo v p fv low high (binary64.sign v) _ _ hm53 hval he (by rw [← add_assoc] at top; omega)

/-- The count of `arith_exp`: the nearest whole value of the power times `log2E`. -/
def expCount (p : Nat) : Nat := Functions.round (Functions.mul p Functions.log2E)

/-- The rest of the power of `arith_exp`, less the count times `ln2High` and the count times `ln2Low`. -/
def expLeft (p : Nat) : Nat :=
  Functions.sub (Functions.sub p (Functions.mul (expCount p) Functions.ln2High))
    (Functions.mul (expCount p) Functions.ln2Low)

/-- `2 ^ -1075` is at most `2 ^ -60`. -/
theorem tiny_le : (2 : ℝ) ^ (-1075 : ℤ) ≤ 1 / 2 ^ 60 := by
  rw [show (1 : ℝ) / 2 ^ 60 = 2 ^ (-60 : ℤ) by norm_num]
  exact zpow_le_zpow_right₀ (by norm_num) (by norm_num)

/-- `1024` is at most `2 ^ 1023`. -/
theorem k_le : (1024 : ℝ) ≤ 2 ^ (1023 : ℤ) := by
  calc (1024 : ℝ) = 2 ^ (10 : ℤ) := by norm_num
    _ ≤ 2 ^ (1023 : ℤ) := zpow_le_zpow_right₀ (by norm_num) (by norm_num)

/-- The count of a power from -708 to 709 is a whole `N` from -1021 to 1023, within `1 / 2 + 2 ^ -42` of the power
times `log2E`. -/
theorem count_facts (p : Nat) (fp : binary64.finite p = true)
    (lo : (-708 : ℝ) ≤ (binary64.value p : ℝ)) (hi : (binary64.value p : ℝ) ≤ 709) :
    ∃ N : Int, binary64.finite (expCount p) = true ∧ binary64.value (expCount p) = (N : Rat) ∧
      -1021 ≤ N ∧ N ≤ 1023 ∧
      |(N : ℝ) - (binary64.value p : ℝ) * (6497320848556798 / 2 ^ 52)| ≤ 1 / 2 + 1 / 2 ^ 42 := by
  obtain ⟨ef, -, ev⟩ := log2E_facts
  have ER : (binary64.value Functions.log2E : ℝ) = 6497320848556798 / 2 ^ 52 := by
    rw [ev]
    unfold log2EValue
    push_cast
    rw [pow2_real]
    norm_num
  have VE : |(binary64.value p : ℝ) * (binary64.value Functions.log2E : ℝ)| ≤ 1024 := by
    rw [ER, abs_le]
    constructor <;> linarith
  obtain ⟨mf, mb, me⟩ := Absolute.mul_abs p Functions.log2E fp ef (le_trans VE k_le)
  rw [show (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 by norm_num] at me
  have me' : |(binary64.value (Functions.mul p Functions.log2E) : ℝ) -
      (binary64.value p : ℝ) * (binary64.value Functions.log2E : ℝ)| ≤ 1024 * (1 / 2 ^ 53) + 1 / 2 ^ 60 := by
    have := mul_le_mul_of_nonneg_right VE (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith [tiny_le]
  obtain ⟨rf, rv⟩ := Round.round_value (Functions.mul p Functions.log2E) mb mf
  have nh := nearest_half (Functions.mul p Functions.log2E)
  unfold expCount
  refine ⟨_, rf, rv, ?_⟩
  generalize Round.nearest (binary64.value (Functions.mul p Functions.log2E))
    (binary64.truncate (Functions.mul p Functions.log2E)) = N at nh ⊢
  rw [ER] at me'
  have close : |(N : ℝ) - (binary64.value p : ℝ) * (6497320848556798 / 2 ^ 52)| ≤ 1 / 2 + 1 / 2 ^ 42 := by
    rw [abs_le] at nh me' ⊢
    constructor <;> linarith
  rw [abs_le] at close
  have n1 : (-1022 : ℝ) < (N : ℝ) := by linarith
  have n2 : (N : ℝ) < 1024 := by linarith
  have n1' : -1022 < N := by exact_mod_cast n1
  have n2' : N < 1024 := by exact_mod_cast n2
  refine ⟨by omega, by omega, ?_⟩
  rw [abs_le]
  exact close

/-- The rest of a power `V` from -708 to 709 is finite, within `2 ^ -53` of `V - N * log 2` for the count `N`. That
real rest is at most `0.3466` in size. -/
theorem left_facts (p : Nat) (fp : binary64.finite p = true)
    (lo : (-708 : ℝ) ≤ (binary64.value p : ℝ)) (hi : (binary64.value p : ℝ) ≤ 709) :
    ∃ N : Int, binary64.finite (expCount p) = true ∧ binary64.value (expCount p) = (N : Rat) ∧
      -1021 ≤ N ∧ N ≤ 1023 ∧ binary64.finite (expLeft p) = true ∧ expLeft p < 2 ^ 64 ∧
      |(binary64.value p : ℝ) - (N : ℝ) * Real.log 2| ≤ 3466 / 10000 ∧
      |(binary64.value (expLeft p) : ℝ) - ((binary64.value p : ℝ) - (N : ℝ) * Real.log 2)| ≤ 1 / 2 ^ 53 := by
  obtain ⟨N, cf, cv, n1, n2, close⟩ := count_facts p fp lo hi
  refine ⟨N, cf, cv, n1, n2, ?_⟩
  obtain ⟨hf, -, hv⟩ := ln2High_facts
  obtain ⟨lf, -, lv⟩ := ln2Low_facts
  have L : (N.natAbs * 2977044471).log2 < 53 := by
    rcases Nat.eq_zero_or_pos (N.natAbs * 2977044471) with h | h
    · rw [h]
      decide
    · exact (Nat.log2_lt (by omega)).mpr (by omega)
  have hprod : binary64.value (expCount p) * binary64.value Functions.ln2High =
      signOf (decide (N < 0)) * ((N.natAbs * 2977044471 : Nat) : Rat) * pow2 (-32) := by
    rw [cv, hv, Near.int_signed N]
    unfold ln2HighValue
    have e : (6243314766446592 : Rat) * pow2 (-53) = 2977044471 * pow2 (-32) := by norm_num [pow2]
    rw [e]
    push_cast
    ring
  obtain ⟨pf, pv, pb⟩ := RoundEven.mul_value (expCount p) Functions.ln2High cf hf (decide (N < 0))
    (N.natAbs * 2977044471) (-32) (by omega) (by decide) (by omega) hprod
  have pdef : Functions.mul (expCount p) Functions.ln2High = binary64.mul (expCount p) Functions.ln2High := rfl
  rw [← pdef] at pf pv pb
  have HR : (binary64.value Functions.ln2High : ℝ) = 6243314766446592 / 2 ^ 53 := by
    rw [hv]
    unfold ln2HighValue
    push_cast
    rw [pow2_real]
    norm_num
  have LR : (binary64.value Functions.ln2Low : ℝ) = 7382048951581814 / 2 ^ 85 := by
    rw [lv]
    unfold ln2LowValue
    push_cast
    rw [pow2_real]
    norm_num
  have NR : (binary64.value (expCount p) : ℝ) = (N : ℝ) := by rw [cv]; push_cast; rfl
  have PR : (binary64.value (Functions.mul (expCount p) Functions.ln2High) : ℝ) =
      (N : ℝ) * (6243314766446592 / 2 ^ 53) := by
    rw [pv]
    push_cast
    rw [← HR, ← NR]
  have lg := log_two_near
  have HL : ((ln2HighValue + ln2LowValue : Rat) : ℝ) = 6243314766446592 / 2 ^ 53 + 7382048951581814 / 2 ^ 85 := by
    unfold ln2HighValue ln2LowValue
    push_cast
    rw [pow2_real, pow2_real]
    norm_num
  rw [HL, show (2 : ℝ) ^ (-84 : ℤ) = 1 / 2 ^ 84 by norm_num] at lg
  have n1R : (-1021 : ℝ) ≤ (N : ℝ) := by exact_mod_cast n1
  have n2R : (N : ℝ) ≤ 1023 := by exact_mod_cast n2
  have NA : |(N : ℝ)| ≤ 1023 := by rw [abs_le]; constructor <;> linarith
  generalize Real.log 2 = g at lg ⊢
  have prod1 : |(N : ℝ) * (g - (6243314766446592 / 2 ^ 53 + 7382048951581814 / 2 ^ 85))| ≤ 1023 * (1 / 2 ^ 84) := by
    rw [abs_mul]
    exact mul_le_mul NA lg (abs_nonneg _) (by norm_num)
  have ge : |(6497320848556798 / 2 ^ 52 : ℝ) * g - 1| ≤ 2 / 2 ^ 55 := by
    rw [abs_le] at lg ⊢
    constructor <;> nlinarith [lg.1, lg.2]
  have prodE : |(binary64.value p : ℝ) * ((6497320848556798 / 2 ^ 52 : ℝ) * g - 1)| ≤ 709 * (2 / 2 ^ 55) := by
    rw [abs_mul]
    exact mul_le_mul (by rw [abs_le]; constructor <;> linarith) ge (abs_nonneg _) (by norm_num)
  have g0 : 0 ≤ g := by rw [abs_le] at lg; linarith [lg.1]
  have g1 : g ≤ 69315 / 100000 := by rw [abs_le] at lg; linarith [lg.2]
  have prodL : |g * ((binary64.value p : ℝ) * (6497320848556798 / 2 ^ 52) - (N : ℝ))| ≤
      69315 / 100000 * (1 / 2 + 1 / 2 ^ 42) := by
    rw [abs_mul, abs_of_nonneg g0, abs_sub_comm]
    exact mul_le_mul g1 close (abs_nonneg _) (by norm_num)
  have xs : |(binary64.value p : ℝ) - (N : ℝ) * g| ≤ 3466 / 10000 := by
    rw [abs_le] at prodL prodE ⊢
    constructor <;> linarith [prodL.1, prodL.2, prodE.1, prodE.2]
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have t := tiny_le
  have aIn : |(binary64.value p : ℝ) - (N : ℝ) * (6243314766446592 / 2 ^ 53)| ≤ 35 / 100 := by
    rw [abs_le] at xs prod1 ⊢
    constructor <;> linarith [xs.1, xs.2, prod1.1, prod1.2]
  obtain ⟨af, ab, ae⟩ := Absolute.sub_abs p _ fp pf pb
    (by rw [PR]; exact le_trans aIn (le_trans (by norm_num) k_le))
  rw [PR, u] at ae
  have ae' : |(binary64.value (Functions.sub p (Functions.mul (expCount p) Functions.ln2High)) : ℝ) -
      ((binary64.value p : ℝ) - (N : ℝ) * (6243314766446592 / 2 ^ 53))| ≤
        35 / 100 * (1 / 2 ^ 53) + 1 / 2 ^ 60 := by
    have := mul_le_mul_of_nonneg_right aIn (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  have NL : |(N : ℝ) * (7382048951581814 / 2 ^ 85)| ≤ 1 / 1000 := by
    rw [abs_le]
    constructor <;> linarith
  obtain ⟨bf, bb, be⟩ := Absolute.mul_abs (expCount p) Functions.ln2Low cf lf
    (by rw [NR, LR]; exact le_trans NL (le_trans (by norm_num) k_le))
  rw [NR, LR, u] at be
  have be' : |(binary64.value (Functions.mul (expCount p) Functions.ln2Low) : ℝ) -
      (N : ℝ) * (7382048951581814 / 2 ^ 85)| ≤ 1 / 1000 * (1 / 2 ^ 53) + 1 / 2 ^ 60 := by
    have := mul_le_mul_of_nonneg_right NL (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  have abIn : |(binary64.value (Functions.sub p (Functions.mul (expCount p) Functions.ln2High)) : ℝ) -
      (binary64.value (Functions.mul (expCount p) Functions.ln2Low) : ℝ)| ≤ 36 / 100 := by
    rw [abs_le] at ae' be' aIn NL ⊢
    constructor <;> linarith [ae'.1, ae'.2, be'.1, be'.2, aIn.1, aIn.2, NL.1, NL.2]
  obtain ⟨xf, xb, xe⟩ := Absolute.sub_abs _ _ af bf bb (le_trans abIn (le_trans (by norm_num) k_le))
  rw [u] at xe
  have xe' : |(binary64.value (expLeft p) : ℝ) -
      ((binary64.value (Functions.sub p (Functions.mul (expCount p) Functions.ln2High)) : ℝ) -
        (binary64.value (Functions.mul (expCount p) Functions.ln2Low) : ℝ))| ≤
      36 / 100 * (1 / 2 ^ 53) + 1 / 2 ^ 60 := by
    have := mul_le_mul_of_nonneg_right abIn (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    unfold expLeft
    linarith
  unfold expLeft at xe' ⊢
  refine ⟨xf, xb, xs, ?_⟩
  rw [abs_le] at xe' ae' be' prod1 ⊢
  constructor <;> linarith [xe'.1, xe'.2, ae'.1, ae'.2, be'.1, be'.2, prod1.1, prod1.2]

/-- `arith_exp` of a power from -708 to 709 takes the scale steps after its two tests. -/
theorem exp_steps (p : Nat) (fp : binary64.finite p = true) (lo : (-708 : ℝ) ≤ (binary64.value p : ℝ))
    (hi : (binary64.value p : ℝ) ≤ 709) :
    Functions.exp p = Functions.mul (Functions.mul (expSum (expLeft p))
        (Functions.twoTo ((Functions.toLong (expCount p)).tdiv 2)))
      (Functions.twoTo (Functions.toLong (expCount p) - (Functions.toLong (expCount p)).tdiv 2)) := by
  obtain ⟨xf, xv, nf, nv⟩ := expEnds_facts
  have hiQ : binary64.value p ≤ 709 := by exact_mod_cast hi
  have loQ : -708 ≤ binary64.value p := by exact_mod_cast lo
  have g1 : Functions.gt p Functions.expMax = false := by
    unfold Functions.gt Format.gt
    rw [Floor.lt_finite _ _ xf fp, xv]
    exact decide_eq_false (Rat.not_lt.mpr hiQ)
  have g2 : Functions.lt p Functions.expMin = false := by
    unfold Functions.lt
    rw [Floor.lt_finite _ _ fp nf, nv]
    exact decide_eq_false (Rat.not_lt.mpr (Rat.le_trans (by norm_num) loQ))
  unfold Functions.exp
  simp only [g1, g2, Bool.false_eq_true, ↓reduceIte]
  rfl

/-- `2 ^ (k - 1)` is at most `0.65 * 2 ^ k`. -/
theorem half_step (k : ℤ) : (2 : ℝ) ^ (k - 1) ≤ 65 / 100 * 2 ^ k := by
  rw [zpow_sub₀ (by norm_num), zpow_one]
  have : (0 : ℝ) < 2 ^ k := by positivity
  linarith

/-- `arith_exp` of finite bits of a power `V` from -708 to 709 lies within `2 ^ -49` of the real exponential of `V`,
times that exponential. Its bits are finite and below `2 ^ 64`. -/
theorem exp_bound (p : Nat) (fp : binary64.finite p = true) (lo : (-708 : ℝ) ≤ (binary64.value p : ℝ))
    (hi : (binary64.value p : ℝ) ≤ 709) :
    binary64.finite (Functions.exp p) = true ∧ Functions.exp p < 2 ^ 64 ∧
      |(binary64.value (Functions.exp p) : ℝ) - Real.exp (binary64.value p : ℝ)| ≤
        (2 : ℝ) ^ (-49 : ℤ) * Real.exp (binary64.value p : ℝ) := by
  rw [exp_steps p fp lo hi]
  obtain ⟨N, cf, cv, n1, n2, lf, -, xs, xe⟩ := left_facts p fp lo hi
  have toN : Functions.toLong (expCount p) = N := Integer.toLong_int _ N cf cv (by omega) (by omega)
  rw [toN]
  have r := Int.mul_tdiv_add_tmod N 2
  have r2 := Int.tmod_two_eq N
  generalize N.tdiv 2 = first at r ⊢
  have f1 : -1022 ≤ first := by omega
  have f2 : first ≤ 1023 := by omega
  have s1 : -1022 ≤ N - first := by omega
  have s2 : N - first ≤ 1023 := by omega
  -- the series at the rest, against the exponential of the real rest
  have xa : |(binary64.value (expLeft p) : ℝ)| ≤ 7 / 20 := by
    rw [abs_le] at xs xe ⊢
    constructor <;> linarith [xs.1, xs.2, xe.1, xe.2]
  obtain ⟨sf, sb, se⟩ := exp_series (expLeft p) lf xa
  generalize hxs : (binary64.value p : ℝ) - (N : ℝ) * Real.log 2 = xr at xs xe
  have d1 : |(binary64.value (expLeft p) : ℝ) - xr| ≤ 1 := le_trans xe (by norm_num)
  have ed := Real.abs_exp_sub_one_le d1
  have split : Real.exp (binary64.value (expLeft p) : ℝ) - Real.exp xr =
      Real.exp xr * (Real.exp ((binary64.value (expLeft p) : ℝ) - xr) - 1) := by
    rw [mul_sub, ← Real.exp_add]
    ring_nf
  have Epos : 0 < Real.exp xr := Real.exp_pos xr
  have near : |Real.exp (binary64.value (expLeft p) : ℝ) - Real.exp xr| ≤ Real.exp xr * (2 / 2 ^ 53) := by
    rw [split, abs_mul, abs_of_pos Epos]
    exact mul_le_mul_of_nonneg_left (le_trans ed (by linarith)) Epos.le
  have Elo : 6534 / 10000 ≤ Real.exp xr := by
    have := Real.add_one_le_exp xr
    rw [abs_le] at xs
    linarith [xs.1]
  have Ehi : Real.exp xr ≤ 17 / 10 := by
    have := Real.abs_exp_sub_one_le (le_trans xs (by norm_num))
    rw [abs_le] at this
    linarith [this.2, xs]
  have sclose : |(binary64.value (expSum (expLeft p)) : ℝ) - Real.exp xr| ≤
      8 / 2 ^ 53 + Real.exp xr * (2 / 2 ^ 53) := by
    have := abs_sub_le (binary64.value (expSum (expLeft p)) : ℝ) (Real.exp (binary64.value (expLeft p) : ℝ))
      (Real.exp xr)
    linarith
  have slo : 65 / 100 ≤ (binary64.value (expSum (expLeft p)) : ℝ) := by
    rw [abs_le] at sclose
    nlinarith [sclose.1]
  have shi : (binary64.value (expSum (expLeft p)) : ℝ) < 2 := by
    rw [abs_le] at sclose
    nlinarith [sclose.2]
  -- the two exact scales
  have scaleLo : ∀ k : ℤ, -1022 ≤ k - 1 →
      (2 : ℝ) ^ (-1022 : ℤ) ≤ |(binary64.value (expSum (expLeft p)) : ℝ) * 2 ^ k| := by
    intro k hk
    rw [abs_of_pos (by positivity)]
    calc (2 : ℝ) ^ (-1022 : ℤ) ≤ 2 ^ (k - 1) := zpow_le_zpow_right₀ (by norm_num) hk
      _ ≤ 65 / 100 * 2 ^ k := half_step k
      _ ≤ _ := mul_le_mul_of_nonneg_right slo (by positivity)
  have scaleHi : ∀ k : ℤ, k + 1 ≤ 1024 →
      |(binary64.value (expSum (expLeft p)) : ℝ) * 2 ^ k| < (2 : ℝ) ^ (1024 : ℤ) := by
    intro k hk
    rw [abs_of_pos (by positivity)]
    calc (binary64.value (expSum (expLeft p)) : ℝ) * 2 ^ k < 2 * 2 ^ k :=
          mul_lt_mul_of_pos_right shi (by positivity)
      _ = 2 ^ (k + 1) := by rw [zpow_add_one₀ (by norm_num)]; ring
      _ ≤ 2 ^ (1024 : ℤ) := zpow_le_zpow_right₀ (by norm_num) hk
  obtain ⟨m1f, m1v, m1b⟩ := scale_exact (expSum (expLeft p)) first sb sf f1 f2 (scaleLo first (by omega))
    (scaleHi first (by omega))
  have m1R : (binary64.value (Functions.mul (expSum (expLeft p)) (Functions.twoTo first)) : ℝ) =
      (binary64.value (expSum (expLeft p)) : ℝ) * 2 ^ first := by
    rw [m1v]
    push_cast
    rw [pow2_real]
  have NS : (2 : ℝ) ^ first * 2 ^ (N - first) = 2 ^ N := by
    rw [← zpow_add₀ (by norm_num)]
    congr 1
    ring
  obtain ⟨m2f, m2v, m2b⟩ := scale_exact _ (N - first) m1b m1f s1 s2
    (by rw [m1R, mul_assoc, NS]; exact scaleLo N (by omega))
    (by rw [m1R, mul_assoc, NS]; exact scaleHi N (by omega))
  refine ⟨m2f, m2b, ?_⟩
  have RR : (binary64.value (Functions.mul (Functions.mul (expSum (expLeft p)) (Functions.twoTo first))
      (Functions.twoTo (N - first))) : ℝ) = (binary64.value (expSum (expLeft p)) : ℝ) * 2 ^ N := by
    rw [m2v]
    push_cast
    rw [pow2_real, m1R, mul_assoc, NS]
  -- the real exponential of the power is the exponential of the rest, times `2 ^ N`
  have EV : Real.exp (binary64.value p : ℝ) = Real.exp xr * 2 ^ N := by
    have v : (binary64.value p : ℝ) = xr + (N : ℝ) * Real.log 2 := by rw [← hxs]; ring
    rw [v, Real.exp_add, mul_comm (N : ℝ), ← Real.rpow_def_of_pos (by norm_num), Real.rpow_intCast]
  rw [RR, EV]
  have P : (0 : ℝ) < 2 ^ N := by positivity
  rw [show (binary64.value (expSum (expLeft p)) : ℝ) * 2 ^ N - Real.exp xr * 2 ^ N =
      ((binary64.value (expSum (expLeft p)) : ℝ) - Real.exp xr) * 2 ^ N by ring, abs_mul, abs_of_pos P,
    show (2 : ℝ) ^ (-49 : ℤ) = 16 / 2 ^ 53 by norm_num]
  have key : |(binary64.value (expSum (expLeft p)) : ℝ) - Real.exp xr| ≤ 16 / 2 ^ 53 * Real.exp xr := by
    linarith
  calc |(binary64.value (expSum (expLeft p)) : ℝ) - Real.exp xr| * 2 ^ N ≤ 16 / 2 ^ 53 * Real.exp xr * 2 ^ N :=
        mul_le_mul_of_nonneg_right key P.le
    _ = 16 / 2 ^ 53 * (Real.exp xr * 2 ^ N) := by ring

end Arith.ExpBound

