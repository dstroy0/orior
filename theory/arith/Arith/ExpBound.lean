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

end Arith.ExpBound
