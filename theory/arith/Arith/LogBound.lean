import Arith.ExpBound

/-!
# arith, the logarithm against the real logarithm

`arith_log` takes a value above 0 apart into a power of two and a significand `M` near 1. It folds `M` below
`rootTwo`, and sums the odd series of the logarithm at the ratio `(M - 1) / (M + 1)`. The power times `ln 2` adds to
that sum.

- `logNormal`, `logM0`, `logE0`, `logM`, `logE`. The steps of `arith_log` that take the value apart.
- `field_of_big`. Bits with a clear sign and a value from `2 ^ -1022` have an exponent field other than 0.
- `logm_normal`, `log_parts`. The significand bits hold `n * 2 ^ -52` with `n` from `2 ^ 52` to below `2 ^ 53`.
  Times `2 ^ logE0`, they give the value.
- `rootTwo_facts`, `log_fold`. After the fold the significand holds `K * 2 ^ -53`, with `K` above the bits of
  `rootTwo` and at most twice them.
- `int_exact`. A whole below `2 ^ 53` in size, times a power of two, rounds to itself.
- `logRatio`, `ratio_facts`. The ratio lies within `4 * 2 ^ -53` of the real ratio `r`, times `|r|`. The real ratio
  is at most `0.17158` in size, and it is 0 or at least `2 ^ -55` in size.
- `logE_range`. The power of two lies from -1100 to 1100.
- `lnTwoValue`, `lnTwo_facts`, `lnTwo_near`. The sum of `ln2High` and `ln2Low` holds `lnTwoValue`, within `2 ^ -55`
  of `log 2`.
- `logPoly`, `log_horner`, `log_series`. The series of `arith_log` lies within `4 * 2 ^ -53` of `logPoly`.
- `log_tail`. The odd series past its first 9 terms is at most `2 * |r| * 8.2 * 2 ^ -53` in size.
- `poly_bounds`, `log_sum_ok`, `log_combine`. The error budget over the reals.
- `log_steps`, `log_bound`. `arith_log` of a value `V` above 0 lies within `2 ^ -48` of `log V`, times `|log V|`.
-/

namespace Arith.LogBound

open Arith Arith.Exact Arith.Real Arith.Bits

/-- The bits of a value above 0, scaled up by `2 ^ 54` where it is subnormal, and the power of that scale. -/
def logNormal (v : Nat) : Nat × Int :=
  if Functions.exponent v = -1023 then (Functions.mul v (Functions.twoTo 54), 54) else (v, 0)

/-- The significand of `arith_log` from 1 to below 2: the fraction under the exponent field 1023. -/
def logM0 (v : Nat) : Nat := ((logNormal v).1 &&& Functions.fractionMask) ||| (1023 * 2 ^ 52)

/-- The power of two of `arith_log` before the fold. -/
def logE0 (v : Nat) : Int := Functions.exponent (logNormal v).1 - (logNormal v).2

/-- The significand after the fold: half of it where it lies past `rootTwo`. -/
def logM (v : Nat) : Nat :=
  if Functions.gt (logM0 v) Functions.rootTwo then Functions.mul (logM0 v) Functions.half else logM0 v

/-- The power of two after the fold. -/
def logE (v : Nat) : Int := if Functions.gt (logM0 v) Functions.rootTwo then logE0 v + 1 else logE0 v

/-- Bits with a clear sign and a value from `2 ^ -1022` have an exponent field other than 0. -/
theorem field_of_big (y : Nat) (hs : binary64.sign y = false) (lo : pow2 (-1022) ≤ binary64.value y) :
    binary64.field y ≠ 0 := by
  intro h
  have sv := Whole.value_subnormal y h
  rw [hs] at sv
  simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul] at sv
  have fl := Scale.fraction_lt y
  have q : ((binary64.fraction y : Nat) : Rat) < ((2 ^ 52 : Nat) : Rat) := by exact_mod_cast fl
  rw [← pow2_natCast 52] at q
  have lt := Rat.mul_lt_mul_of_pos_right q (pow2_pos (-1074))
  rw [← pow2_add, ← sv] at lt
  rw [show ((52 : Nat) : Int) + -1074 = -1022 by decide] at lt
  exact absurd lo (Rat.not_le.mpr lt)

/-- The significand bits of normal bits with a clear sign: the fraction under the field 1023. They hold
`(2 ^ 52 + fraction) * 2 ^ -52`, and times `2 ^ exponent` they give the value. -/
theorem logm_normal (y : Nat) (hy : y < 2 ^ 64) (hfield : binary64.field y ≠ 0) (hs : binary64.sign y = false) :
    binary64.finite ((y &&& Functions.fractionMask) ||| (1023 * 2 ^ 52)) = true ∧
      (y &&& Functions.fractionMask) ||| (1023 * 2 ^ 52) < 2 ^ 64 ∧
      binary64.value ((y &&& Functions.fractionMask) ||| (1023 * 2 ^ 52)) =
        ((2 ^ 52 + binary64.fraction y : Nat) : Rat) * pow2 (-52) ∧
      binary64.value y =
        binary64.value ((y &&& Functions.fractionMask) ||| (1023 * 2 ^ 52)) * pow2 (Functions.exponent y) := by
  rw [Bits.exponent_field]
  have hv := Whole.value_normal y hfield
  obtain ⟨hdec, hf, hr⟩ := Bits.decompose y hy
  rw [hs] at hdec hv
  generalize binary64.field y = f at hdec hf hfield hv ⊢
  generalize hR : binary64.fraction y = r at hdec hr hv ⊢
  have bits : (y &&& Functions.fractionMask) ||| (1023 * 2 ^ 52) = signPart false + 1023 * 2 ^ 52 + r := by
    have ye : y = 2 ^ 52 * f + r := by
      rw [hdec]
      simp only [signPart, Bool.false_eq_true, ↓reduceIte, Nat.zero_add]
      ring
    have me : Functions.fractionMask = 2 ^ 52 * 0 + (2 ^ 52 - 1) := by
      unfold Functions.fractionMask
      simp
    have oe : 1023 * 2 ^ 52 = 2 ^ 52 * 1023 + 0 := by ring
    rw [ye, me, Scale.and_split 52 f 0 r (2 ^ 52 - 1) hr (by decide), Nat.and_zero,
      show r &&& (2 ^ 52 - 1) = r from (Nat.and_two_pow_sub_one_eq_mod r 52).trans (Nat.mod_eq_of_lt hr),
      Nat.mul_zero, Nat.zero_add, oe, show r = 2 ^ 52 * 0 + r by ring,
      Scale.or_split 52 0 1023 r 0 hr (by decide), Nat.or_zero, Nat.zero_or]
    simp only [signPart, Bool.false_eq_true, ↓reduceIte]
    ring
  rw [bits]
  obtain ⟨sign_m, field_m, fraction_m⟩ := Whole.fields false 1023 r (by decide) hr
  have mval : binary64.value (signPart false + 1023 * 2 ^ 52 + r) = ((2 ^ 52 + r : Nat) : Rat) * pow2 (-52) := by
    rw [Whole.value_normal _ (by rw [field_m]; decide), field_m, fraction_m, sign_m]
    simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul]
    rfl
  refine ⟨Whole.finite_of_field _ (by rw [field_m]; decide),
    by simp only [signPart, Bool.false_eq_true, ↓reduceIte]; omega, mval, ?_⟩
  rw [hv, mval]
  simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul]
  rw [Rat.mul_assoc, ← pow2_add, show (f : Int) - 1075 = -52 + ((f : Int) - 1023) by omega]

/-- The significand bits of a finite value above 0 hold `n * 2 ^ -52` with `n` from `2 ^ 52` to below `2 ^ 53`.
Times `2 ^ logE0`, they give the value. A subnormal value takes the scale by `2 ^ 54` first. -/
theorem log_parts (v : Nat) (hv : v < 2 ^ 64) (fv : binary64.finite v = true) (pos : 0 < binary64.value v) :
    ∃ n : Nat, 2 ^ 52 ≤ n ∧ n < 2 ^ 53 ∧ binary64.finite (logM0 v) = true ∧ logM0 v < 2 ^ 64 ∧
      binary64.value (logM0 v) = (n : Rat) * pow2 (-52) ∧
      binary64.value v = binary64.value (logM0 v) * pow2 (logE0 v) := by
  have sv := RootBound.sign_of_pos v pos
  unfold logM0 logE0 logNormal
  by_cases sub : Functions.exponent v = -1023
  · simp only [sub, ↓reduceIte]
    have field0 : binary64.field v = 0 := by rw [Bits.exponent_field] at sub; omega
    have hval := Whole.value_subnormal v field0
    rw [sv] at hval
    have r_pos : 0 < binary64.fraction v := by
      rcases Nat.eq_zero_or_pos (binary64.fraction v) with h | h
      · rw [hval, h] at pos
        simp at pos
      · exact h
    have log_lt : (binary64.fraction v).log2 < 52 := (Nat.log2_lt (by omega)).mpr (Scale.fraction_lt v)
    obtain ⟨nfin, nval, nbound⟩ := Scale.mul_twoTo v 54 fv (by decide) (by decide) false (binary64.fraction v)
      (-1074) (by have := Scale.fraction_lt v; omega) hval (by decide) (by omega)
    have npos : 0 < binary64.value (Functions.mul v (Functions.twoTo 54)) := by
      rw [nval]
      exact Rat.mul_pos pos (pow2_pos 54)
    have ns := RootBound.sign_of_pos _ npos
    have nbig : pow2 (-1022) ≤ binary64.value (Functions.mul v (Functions.twoTo 54)) := by
      rw [nval, hval]
      simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul]
      rw [Rat.mul_assoc, ← pow2_add]
      have one : (1 : Rat) ≤ ((binary64.fraction v : Nat) : Rat) := by exact_mod_cast r_pos
      have := Rat.mul_le_mul_of_nonneg_right one (Rat.le_of_lt (pow2_pos (-1074 + 54)))
      rw [Rat.one_mul] at this
      exact Rat.le_trans (pow2_le_pow2 (by decide)) this
    have nfield := field_of_big _ ns nbig
    obtain ⟨mf, mb, mv, back⟩ := logm_normal _ nbound nfield ns
    refine ⟨2 ^ 52 + binary64.fraction (Functions.mul v (Functions.twoTo 54)), by omega,
      by have := Scale.fraction_lt (Functions.mul v (Functions.twoTo 54)); omega, mf, mb, mv, ?_⟩
    have undo : binary64.value v = binary64.value (Functions.mul v (Functions.twoTo 54)) * pow2 (-54) := by
      rw [nval, Rat.mul_assoc, pow2_mul_neg, Rat.mul_one]
    rw [undo, back, Rat.mul_assoc, ← pow2_add]
    rw [show ∀ a : Int, a + -54 = a - 54 from fun a => by omega]
  · simp only [sub, ↓reduceIte]
    have nfield : binary64.field v ≠ 0 := by rw [Bits.exponent_field] at sub; omega
    obtain ⟨mf, mb, mv, back⟩ := logm_normal v hv nfield sv
    refine ⟨2 ^ 52 + binary64.fraction v, by omega, by have := Scale.fraction_lt v; omega, mf, mb, mv, ?_⟩
    rw [back, Int.sub_zero]

/-- The bits of `rootTwo` hold `6369051672525773 * 2 ^ -52`. -/
theorem rootTwo_facts : binary64.finite Functions.rootTwo = true ∧ Functions.rootTwo < 2 ^ 64 ∧
    binary64.value Functions.rootTwo = (6369051672525773 : Nat) * pow2 (-52) := by
  obtain ⟨f, b, v⟩ := Absolute.lit_value 1.4142135623730951 6369051672525773 0 (by norm_num [pow2])
    (by norm_num [pow2]) (by decide) (by decide) (by norm_num [pow2]) (by norm_num [pow2])
  unfold Functions.rootTwo
  refine ⟨f, b, ?_⟩
  rw [v, show (0 : Int) - 52 = -52 by decide]

/-- The significand of a finite value above 0 after the fold holds `K * 2 ^ -53`, with `K` from above
`6369051672525773` to `12738103345051546`. Times `2 ^ logE`, it gives the value. -/
theorem log_fold (v : Nat) (hv : v < 2 ^ 64) (fv : binary64.finite v = true) (pos : 0 < binary64.value v) :
    ∃ K : Nat, 6369051672525773 < K ∧ K ≤ 12738103345051546 ∧ binary64.finite (logM v) = true ∧
      logM v < 2 ^ 64 ∧ binary64.value (logM v) = (K : Rat) * pow2 (-53) ∧
      binary64.value v = binary64.value (logM v) * pow2 (logE v) := by
  obtain ⟨n, n1, n2, mf, mb, mv, back⟩ := log_parts v hv fv pos
  obtain ⟨rf, -, rv⟩ := rootTwo_facts
  have g : Functions.gt (logM0 v) Functions.rootTwo =
      decide ((6369051672525773 : Nat) * pow2 (-52) < (n : Rat) * pow2 (-52)) := by
    unfold Functions.gt Format.gt
    rw [Floor.lt_finite _ _ rf mf, rv, mv]
  unfold logM logE
  rw [g]
  by_cases fold : ((6369051672525773 : Nat) : Rat) * pow2 (-52) < (n : Rat) * pow2 (-52)
  · simp only [fold, decide_true, ↓reduceIte]
    have nq : ((6369051672525773 : Nat) : Rat) < (n : Rat) := lt_of_mul_lt_mul_right fold (le_of_lt (pow2_pos _))
    have nlt : 6369051672525773 < n := by exact_mod_cast nq
    obtain ⟨hf, hv', -⟩ := Round.half_facts
    have L : n.log2 < 53 := (Nat.log2_lt (by omega)).mpr n2
    have hprod : binary64.value (logM0 v) * binary64.value Functions.half =
        signOf false * (n : Rat) * pow2 (-53) := by
      rw [mv, hv', show (-53 : Int) = -52 + -1 by decide, pow2_add, ← Near.half_eq]
      simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul]
      rw [Rat.mul_assoc]
    obtain ⟨pf, pv, pb⟩ := RoundEven.mul_value (logM0 v) Functions.half mf hf false n (-53) n2 (by decide)
      (by omega) hprod
    have pdef : Functions.mul (logM0 v) Functions.half = binary64.mul (logM0 v) Functions.half := rfl
    rw [pdef]
    refine ⟨n, nlt, by omega, pf, pb, ?_, ?_⟩
    · rw [pv, hprod]
      simp [signOf]
    · rw [pv, hprod, back, mv, pow2_add]
      simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul]
      rw [Rat.mul_assoc, Rat.mul_assoc, ← pow2_add, ← pow2_add]
      rw [show (-52 : Int) + logE0 v = -53 + (logE0 v + 1) by omega, pow2_add]
  · simp only [fold, decide_false, Bool.false_eq_true, ↓reduceIte]
    have nq : (n : Rat) ≤ ((6369051672525773 : Nat) : Rat) :=
      le_of_mul_le_mul_right (not_lt.mp fold) (pow2_pos _)
    have nle : n ≤ 6369051672525773 := by exact_mod_cast nq
    refine ⟨2 * n, by omega, by omega, mf, mb, ?_, back⟩
    rw [mv, show (-52 : Int) = 1 + -53 by decide, pow2_add, pow2_one]
    push_cast
    ring

/-- `round` of a whole `D` times `2 ^ e`, with `|D|` below `2 ^ 53` and `e` from -1074 to 970, gives finite bits of
that value. -/
theorem int_exact (D : Int) (e : Int) (hD : D.natAbs < 2 ^ 53) (he : -1074 ≤ e) (top : e ≤ 970) :
    binary64.finite (binary64.round ((D : Rat) * pow2 e)) = true ∧ binary64.round ((D : Rat) * pow2 e) < 2 ^ 64 ∧
      binary64.value (binary64.round ((D : Rat) * pow2 e)) = (D : Rat) * pow2 e := by
  by_cases D0 : D = 0
  · rw [D0]
    have r0 : binary64.round (((0 : Int) : Rat) * pow2 e) = binary64.zero false := by
      unfold Format.round
      exact ite_eq_left (by simp)
    obtain ⟨zf, zv, zb⟩ := Round.zero_facts false
    rw [r0, zv]
    exact ⟨zf, zb, by simp⟩
  · have L : D.natAbs.log2 < 53 := (Nat.log2_lt (by omega)).mpr hD
    rw [Near.int_signed D]
    obtain ⟨f, -, v, b⟩ := round_exact (decide (D < 0)) D.natAbs e (by omega) hD he (by omega)
    exact ⟨f, b, v⟩

/-- The ratio of `arith_log`: `(M - 1) / (M + 1)` at the folded significand. -/
def logRatio (v : Nat) : Nat :=
  Functions.div (Functions.sub (logM v) Functions.one) (Functions.add (logM v) Functions.one)

/-- The ratio of a finite value above 0 lies within `4 * 2 ^ -53` of the real ratio `r`, times `|r|`. The real
ratio is at most `0.17158` in size, and it is 0 or at least `2 ^ -55` in size. -/
theorem ratio_facts (v : Nat) (hv : v < 2 ^ 64) (fv : binary64.finite v = true) (pos : 0 < binary64.value v) :
    ∃ K : Nat, 6369051672525773 < K ∧ K ≤ 12738103345051546 ∧
      binary64.value v = binary64.value (logM v) * pow2 (logE v) ∧
      binary64.value (logM v) = (K : Rat) * pow2 (-53) ∧
      binary64.finite (logRatio v) = true ∧ logRatio v < 2 ^ 64 ∧
      |((K : ℝ) / 2 ^ 53 - 1) / ((K : ℝ) / 2 ^ 53 + 1)| ≤ 17158 / 100000 ∧
      (((K : ℝ) / 2 ^ 53 - 1) / ((K : ℝ) / 2 ^ 53 + 1) = 0 ∨
        1 / 2 ^ 55 ≤ |((K : ℝ) / 2 ^ 53 - 1) / ((K : ℝ) / 2 ^ 53 + 1)|) ∧
      |(binary64.value (logRatio v) : ℝ) - ((K : ℝ) / 2 ^ 53 - 1) / ((K : ℝ) / 2 ^ 53 + 1)| ≤
        4 / 2 ^ 53 * |((K : ℝ) / 2 ^ 53 - 1) / ((K : ℝ) / 2 ^ 53 + 1)| := by
  obtain ⟨K, k1, k2, mf, mb, mv, back⟩ := log_fold v hv fv pos
  refine ⟨K, k1, k2, back, mv, ?_⟩
  obtain ⟨of, -, ov, ob⟩ := Floor.one_facts
  have KR : (6369051672525773 : ℝ) < K ∧ (K : ℝ) ≤ 12738103345051546 :=
    ⟨by exact_mod_cast k1, by exact_mod_cast k2⟩
  have MR : (binary64.value (logM v) : ℝ) = (K : ℝ) / 2 ^ 53 := by
    rw [mv]
    push_cast
    rw [pow2_real]
    norm_num
    ring
  have oR : (binary64.value Functions.one : ℝ) = 1 := by rw [ov]; norm_num
  -- the difference with 1 is exact
  obtain ⟨sval, sfin⟩ := Split.sub_round (logM v) Functions.one mf of ob
  have diff : binary64.value (logM v) - binary64.value Functions.one =
      (((K : Int) - 2 ^ 53 : Int) : Rat) * pow2 (-53) := by
    rw [mv, ov]
    push_cast
    rw [sub_mul]
    norm_num [pow2]
  obtain ⟨df, db, dv⟩ := int_exact ((K : Int) - 2 ^ 53) (-53) (by omega) (by decide) (by decide)
  rw [← diff] at df db dv
  obtain ⟨sf, sb⟩ := sfin df db
  have sdef : Functions.sub (logM v) Functions.one = binary64.sub (logM v) Functions.one := rfl
  rw [← sdef] at sf sb
  have SR : (binary64.value (Functions.sub (logM v) Functions.one) : ℝ) = (K : ℝ) / 2 ^ 53 - 1 := by
    rw [sdef, sval, dv]
    push_cast
    rw [MR, oR]
  -- the sum with 1 rounds once
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have g1 : (2 : ℝ) ^ (-1022 : ℤ) ≤ 1 := zpow_le_one_of_nonpos₀ (by norm_num) (by norm_num)
  have g2 : (4 : ℝ) ≤ 2 ^ (1023 : ℤ) := le_trans (by norm_num) ExpBound.k_le
  have Apos : 0 < (K : ℝ) / 2 ^ 53 + 1 := by positivity
  have A1 : 1 ≤ (K : ℝ) / 2 ^ 53 + 1 := by
    have : 0 ≤ (K : ℝ) / 2 ^ 53 := by positivity
    linarith
  have A3 : (K : ℝ) / 2 ^ 53 + 1 ≤ 3 := by
    have : (K : ℝ) / 2 ^ 53 ≤ 2 := by rw [div_le_iff₀ (by positivity)]; linarith
    linarith
  obtain ⟨af, ab, ae⟩ := HypotBound.add_real (logM v) Functions.one mf of
    (by rw [MR, oR, abs_of_pos Apos]; exact le_trans g1 A1)
    (by rw [MR, oR, abs_of_pos Apos]; exact le_trans (by linarith) g2)
  rw [MR, oR, abs_of_pos Apos, u] at ae
  have apos : 0 < (binary64.value (Functions.add (logM v) Functions.one) : ℝ) := by
    rw [abs_le] at ae
    nlinarith [ae.1]
  have ahalf : (K : ℝ) / 2 ^ 53 + 1 ≤ 2 * (binary64.value (Functions.add (logM v) Functions.one) : ℝ) := by
    rw [abs_le] at ae
    nlinarith [ae.1]
  have anz : binary64.value (Functions.add (logM v) Functions.one) ≠ 0 := by
    intro h
    rw [h] at apos
    simp at apos
  -- the real ratio, its size, and its distance from 0
  have rb : |((K : ℝ) / 2 ^ 53 - 1) / ((K : ℝ) / 2 ^ 53 + 1)| ≤ 17158 / 100000 := by
    rw [abs_le]
    constructor
    · rw [le_div_iff₀ Apos]
      rw [div_add_one (by positivity), div_sub_one (by positivity)]
      have : (6369051672525773 : ℝ) / 2 ^ 53 < (K : ℝ) / 2 ^ 53 := div_lt_div_of_pos_right KR.1 (by positivity)
      rw [← div_add_one (by positivity), ← div_sub_one (by positivity)]
      norm_num at this ⊢
      linarith
    · rw [div_le_iff₀ Apos]
      have : (K : ℝ) / 2 ^ 53 ≤ 12738103345051546 / 2 ^ 53 := div_le_div_of_nonneg_right KR.2 (by positivity)
      norm_num at this ⊢
      linarith
  have Nfar : (K : ℝ) / 2 ^ 53 - 1 = 0 ∨ 1 / 2 ^ 53 ≤ |(K : ℝ) / 2 ^ 53 - 1| := by
    have e : (K : ℝ) / 2 ^ 53 - 1 = ((K : ℝ) - 2 ^ 53) / 2 ^ 53 := by field_simp
    rw [e, abs_div, abs_of_pos (by positivity : (0 : ℝ) < 2 ^ 53)]
    rcases lt_trichotomy K (2 ^ 53) with h | h | h
    · right
      have : (K : ℝ) ≤ 2 ^ 53 - 1 := by
        have h1 : K + 1 ≤ 2 ^ 53 := by omega
        have h2 : (K : ℝ) + 1 ≤ 2 ^ 53 := by exact_mod_cast h1
        linarith
      rw [abs_of_neg (by linarith)]
      exact div_le_div_of_nonneg_right (by linarith) (by positivity)
    · left
      rw [h]
      push_cast
      ring
    · right
      have : (2 : ℝ) ^ 53 + 1 ≤ K := by
        have : 2 ^ 53 + 1 ≤ K := by omega
        exact_mod_cast this
      rw [abs_of_pos (by linarith)]
      exact div_le_div_of_nonneg_right (by linarith) (by positivity)
  have rz : ((K : ℝ) / 2 ^ 53 - 1) / ((K : ℝ) / 2 ^ 53 + 1) = 0 ∨
      1 / 2 ^ 55 ≤ |((K : ℝ) / 2 ^ 53 - 1) / ((K : ℝ) / 2 ^ 53 + 1)| := by
    rcases Nfar with h | h
    · left
      rw [h, zero_div]
    · right
      rw [abs_div, abs_of_pos Apos, le_div_iff₀ Apos]
      nlinarith
  -- the quotient rounds once
  have SA : (binary64.value (Functions.sub (logM v) Functions.one) : ℝ) /
      (binary64.value (Functions.add (logM v) Functions.one) : ℝ) =
      ((K : ℝ) / 2 ^ 53 - 1) / ((K : ℝ) / 2 ^ 53 + 1) *
        (((K : ℝ) / 2 ^ 53 + 1) / (binary64.value (Functions.add (logM v) Functions.one) : ℝ)) := by
    rw [SR]
    field_simp
  generalize ((K : ℝ) / 2 ^ 53 - 1) / ((K : ℝ) / 2 ^ 53 + 1) = r at rb rz SA ⊢
  have tclose : |((K : ℝ) / 2 ^ 53 + 1) / (binary64.value (Functions.add (logM v) Functions.one) : ℝ) - 1| ≤
      2 / 2 ^ 53 := by
    rw [div_sub_one apos.ne', abs_div, abs_of_pos apos, div_le_iff₀ apos, abs_sub_comm]
    nlinarith [ae]
  generalize ((K : ℝ) / 2 ^ 53 + 1) / (binary64.value (Functions.add (logM v) Functions.one) : ℝ) = t
    at SA tclose
  have tb : |t| ≤ 1 + 2 / 2 ^ 53 := by
    have := abs_sub_abs_le_abs_sub t 1
    rw [abs_one] at this
    linarith
  have qb : |r * t| ≤ |r| * (1 + 2 / 2 ^ 53) := by
    rw [abs_mul]
    exact mul_le_mul_of_nonneg_left tb (abs_nonneg r)
  have g3 : (2 : ℝ) ^ (-1022 : ℤ) ≤ 1 / 2 ^ 56 := by
    rw [show (1 : ℝ) / 2 ^ 56 = 2 ^ (-56 : ℤ) by norm_num]
    exact zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  have tlo : 1 / 2 ≤ |t| := by
    have := abs_sub_abs_le_abs_sub 1 t
    rw [abs_one, abs_sub_comm] at this
    linarith
  obtain ⟨qf, qb', qe⟩ := Absolute.div_rel0 _ _ sf af anz
    (by
      rw [SA]
      rcases rz with h | h
      · left
        rw [h, zero_mul]
      · right
        rw [abs_mul]
        refine le_trans g3 ?_
        nlinarith [abs_nonneg r, abs_nonneg t])
    (by
      rw [SA]
      have b4 : |r| * (1 + 2 / 2 ^ 53) ≤ 4 := by nlinarith [abs_nonneg r]
      exact le_trans qb (le_trans b4 g2))
  rw [SA, u] at qe
  unfold logRatio
  refine ⟨qf, qb', rb, rz, ?_⟩
  have rt : |r * t - r| ≤ |r| * (2 / 2 ^ 53) := by
    rw [show r * t - r = r * (t - 1) by ring, abs_mul]
    exact mul_le_mul_of_nonneg_left tclose (abs_nonneg r)
  have qe' : |(binary64.value (Functions.div (Functions.sub (logM v) Functions.one)
      (Functions.add (logM v) Functions.one)) : ℝ) - r * t| ≤ |r| * (1 + 2 / 2 ^ 53) * (1 / 2 ^ 53) :=
    le_trans qe (mul_le_mul_of_nonneg_right qb (by positivity))
  have := abs_sub_le (binary64.value (Functions.div (Functions.sub (logM v) Functions.one)
      (Functions.add (logM v) Functions.one)) : ℝ) (r * t) r
  nlinarith [abs_nonneg r]

/-- The power of two of `arith_log` lies from -1100 to 1100. -/
theorem logE_range (v : Nat) : -1100 ≤ logE v ∧ logE v ≤ 1100 := by
  have f : binary64.field (logNormal v).1 < 2048 := by
    unfold Format.field
    exact Nat.mod_lt _ (by decide)
  have two : (logNormal v).2 = 0 ∨ (logNormal v).2 = 54 := by
    unfold logNormal
    split <;> simp
  have ex := Bits.exponent_field (logNormal v).1
  unfold logE logE0
  split <;> omega

/-- The value of the sum of `ln2High` and `ln2Low` as a rational. -/
def lnTwoValue : Rat := 6243314768165359 * pow2 (-53)

/-- The sum of `ln2High` and `ln2Low` holds `lnTwoValue`. -/
theorem lnTwo_facts : binary64.finite (Functions.add Functions.ln2High Functions.ln2Low) = true ∧
    Functions.add Functions.ln2High Functions.ln2Low < 2 ^ 64 ∧
    binary64.value (Functions.add Functions.ln2High Functions.ln2Low) = lnTwoValue := by
  obtain ⟨hf, -, hv⟩ := ExpBound.ln2High_facts
  obtain ⟨lf, -, lv⟩ := ExpBound.ln2Low_facts
  obtain ⟨val, fin_of⟩ := Split.add_round _ _ hf lf
  rw [hv, lv] at val fin_of
  obtain ⟨f, b, v⟩ := Absolute.lit_value (ExpBound.ln2HighValue + ExpBound.ln2LowValue) 6243314768165359 (-1)
    (by norm_num [ExpBound.ln2HighValue, ExpBound.ln2LowValue, pow2])
    (by norm_num [ExpBound.ln2HighValue, ExpBound.ln2LowValue, pow2]) (by decide) (by decide)
    (by norm_num [ExpBound.ln2HighValue, ExpBound.ln2LowValue, pow2])
    (by norm_num [ExpBound.ln2HighValue, ExpBound.ln2LowValue, pow2])
  unfold Functions.lit at f b v
  obtain ⟨af, ab⟩ := fin_of f b
  have adef : Functions.add Functions.ln2High Functions.ln2Low =
      binary64.add Functions.ln2High Functions.ln2Low := rfl
  rw [adef]
  refine ⟨af, ab, ?_⟩
  rw [val, v, show (-1 : Int) - 52 = -53 by decide]
  rfl

/-- `lnTwoValue` lies within `2 ^ -55` of `log 2`. -/
theorem lnTwo_near : |Real.log 2 - ((lnTwoValue : Rat) : ℝ)| ≤ 1 / 2 ^ 55 := by
  have h := ExpBound.log_two_near
  have e1 : ((ExpBound.ln2HighValue + ExpBound.ln2LowValue : Rat) : ℝ) =
      6243314766446592 / 2 ^ 53 + 7382048951581814 / 2 ^ 85 := by
    unfold ExpBound.ln2HighValue ExpBound.ln2LowValue
    push_cast
    rw [pow2_real, pow2_real]
    norm_num
  have e2 : ((lnTwoValue : Rat) : ℝ) = 6243314768165359 / 2 ^ 53 := by
    unfold lnTwoValue
    push_cast
    rw [pow2_real]
    norm_num
  rw [e1, show (2 : ℝ) ^ (-84 : ℤ) = 1 / 2 ^ 84 by norm_num] at h
  rw [e2]
  rw [abs_le] at h ⊢
  constructor <;> linarith [h.1, h.2]

/-- The polynomial of `logSeries`: the terms from `s ^ 8 / 17` down to 1, by Horner's rule. -/
noncomputable def logPoly (s : ℝ) : ℝ :=
  (((((((1 / 17 * s + 1 / 15) * s + 1 / 13) * s + 1 / 11) * s + 1 / 9) * s + 1 / 7) * s + 1 / 5) * s + 1 / 3) * s + 1

/-- One step of Horner's rule at bits `x` within `2 ^ -54` of a real `X`, with `|X| ≤ 1 / 32`. The result lies within
`4 * 2 ^ -53` of `T * X + C`. -/
theorem log_horner (x s c : Nat) (fx : binary64.finite x = true) (fs : binary64.finite s = true)
    (fc : binary64.finite c = true) (T C X : ℝ) (hX : |X| ≤ 1 / 32)
    (hx : |(binary64.value x : ℝ) - X| ≤ 1 / 2 ^ 54) (hT : |T| ≤ 2)
    (hs : |(binary64.value s : ℝ) - T| ≤ 4 / 2 ^ 53) (hC : |C| ≤ 1)
    (hc : |(binary64.value c : ℝ) - C| ≤ 1 / 2 ^ 53) :
    binary64.finite (Functions.horner x s c) = true ∧ Functions.horner x s c < 2 ^ 64 ∧
      |T * X + C| ≤ 2 ∧ |(binary64.value (Functions.horner x s c) : ℝ) - (T * X + C)| ≤ 4 / 2 ^ 53 := by
  have η0 : (0 : ℝ) ≤ 2 ^ (-1075 : ℤ) := by positivity
  have η1 := ExpBound.tiny_le
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have g : (2 : ℝ) ≤ 2 ^ (1023 : ℤ) := le_trans (by norm_num) ExpBound.k_le
  have xabs : |(binary64.value x : ℝ)| ≤ 1 / 31 := by
    have := abs_sub_abs_le_abs_sub (binary64.value x : ℝ) X
    linarith
  have sabs : |(binary64.value s : ℝ)| ≤ 2 + 4 / 2 ^ 53 := by
    have := abs_sub_abs_le_abs_sub (binary64.value s : ℝ) T
    linarith
  have P : |(binary64.value s : ℝ) * (binary64.value x : ℝ)| ≤ 7 / 100 := by
    rw [abs_mul]
    have := mul_le_mul sabs xabs (abs_nonneg _) (by positivity)
    linarith
  have D1 : |((binary64.value s : ℝ) - T) * (binary64.value x : ℝ)| ≤ 4 / 2 ^ 53 * (1 / 31) := by
    rw [abs_mul]
    exact mul_le_mul hs xabs (abs_nonneg _) (by positivity)
  have D2 : |T * ((binary64.value x : ℝ) - X)| ≤ 2 * (1 / 2 ^ 54) := by
    rw [abs_mul]
    exact mul_le_mul hT hx (abs_nonneg _) (by norm_num)
  have D : (binary64.value s : ℝ) * (binary64.value x : ℝ) - T * X =
      ((binary64.value s : ℝ) - T) * (binary64.value x : ℝ) + T * ((binary64.value x : ℝ) - X) := by ring
  have TX : |T * X| ≤ 1 / 16 := by
    rw [abs_mul]
    have := mul_le_mul hT hX (abs_nonneg _) (by norm_num)
    linarith
  have B : |T * X + C| ≤ 2 := by
    have := abs_add_le (T * X) C
    linarith
  obtain ⟨mf, mb, me⟩ := Absolute.mul_abs s x fs fx (le_trans P (le_trans (by norm_num) g))
  rw [u] at me
  have me' : |(binary64.value (Functions.mul s x) : ℝ) - (binary64.value s : ℝ) * (binary64.value x : ℝ)| ≤
      7 / 100 * (1 / 2 ^ 53) + 1 / 2 ^ 60 := by
    have := mul_le_mul_of_nonneg_right P (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  have M : |(binary64.value (Functions.mul s x) : ℝ) + (binary64.value c : ℝ)| ≤ 108 / 100 := by
    have m1 := abs_sub_abs_le_abs_sub (binary64.value (Functions.mul s x) : ℝ)
      ((binary64.value s : ℝ) * (binary64.value x : ℝ))
    have c1 := abs_sub_abs_le_abs_sub (binary64.value c : ℝ) C
    have := abs_add_le (binary64.value (Functions.mul s x) : ℝ) (binary64.value c : ℝ)
    linarith
  obtain ⟨af, ab, ae⟩ := Absolute.add_abs (Functions.mul s x) c mf fc (le_trans M (le_trans (by norm_num) g))
  rw [u] at ae
  unfold Functions.horner
  refine ⟨af, ab, B, ?_⟩
  have ae' : |(binary64.value (Functions.add (Functions.mul s x) c) : ℝ) -
      ((binary64.value (Functions.mul s x) : ℝ) + (binary64.value c : ℝ))| ≤
        108 / 100 * (1 / 2 ^ 53) + 1 / 2 ^ 60 := by
    have := mul_le_mul_of_nonneg_right M (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  rw [abs_le] at ae' me' D1 D2 hc ⊢
  constructor <;> linarith [D]

/-- The series of `arith_log` at finite bits within `2 ^ -54` of a real `X`, with `|X| ≤ 1 / 32`, lies within
`4 * 2 ^ -53` of `logPoly X`. Its bits are finite and below `2 ^ 64`. -/
theorem log_series (x : Nat) (fx : binary64.finite x = true) (X : ℝ) (hX : |X| ≤ 1 / 32)
    (hx : |(binary64.value x : ℝ) - X| ≤ 1 / 2 ^ 54) :
    binary64.finite (Functions.logSeries x) = true ∧ Functions.logSeries x < 2 ^ 64 ∧
      |(binary64.value (Functions.logSeries x) : ℝ) - logPoly X| ≤ 4 / 2 ^ 53 := by
  obtain ⟨f17, -, e17⟩ := ExpBound.recip_facts 17 17 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨g15, -, c15⟩ := ExpBound.recip_facts 15 15 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨g13, -, c13⟩ := ExpBound.recip_facts 13 13 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨g11, -, c11⟩ := ExpBound.recip_facts 11 11 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨g9, -, c9⟩ := ExpBound.recip_facts 9 9 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨g7, -, c7⟩ := ExpBound.recip_facts 7 7 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨g5, -, c5⟩ := ExpBound.recip_facts 5 5 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨g3, -, c3⟩ := ExpBound.recip_facts 3 3 (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨of, -, ov, -⟩ := Floor.one_facts
  have c1 : |(binary64.value Functions.one : ℝ) - 1| ≤ 1 / 2 ^ 53 := by
    rw [ov]
    norm_num
  have T17 : |1 / ((17 : Nat) : ℝ)| ≤ 2 := le_trans (ExpBound.recip_small _ (by norm_num)) (by norm_num)
  obtain ⟨f15, -, B15, e15⟩ := log_horner x _ _ fx f17 g15 _ _ X hX hx T17 (le_trans e17 (by norm_num))
    (ExpBound.recip_small _ (by norm_num)) c15
  obtain ⟨f13, -, B13, e13⟩ := log_horner x _ _ fx f15 g13 _ _ X hX hx B15 e15
    (ExpBound.recip_small _ (by norm_num)) c13
  obtain ⟨f11, -, B11, e11⟩ := log_horner x _ _ fx f13 g11 _ _ X hX hx B13 e13
    (ExpBound.recip_small _ (by norm_num)) c11
  obtain ⟨f9, -, B9, e9⟩ := log_horner x _ _ fx f11 g9 _ _ X hX hx B11 e11 (ExpBound.recip_small _ (by norm_num)) c9
  obtain ⟨f7, -, B7, e7⟩ := log_horner x _ _ fx f9 g7 _ _ X hX hx B9 e9 (ExpBound.recip_small _ (by norm_num)) c7
  obtain ⟨f5, -, B5, e5⟩ := log_horner x _ _ fx f7 g5 _ _ X hX hx B7 e7 (ExpBound.recip_small _ (by norm_num)) c5
  obtain ⟨f3, -, B3, e3⟩ := log_horner x _ _ fx f5 g3 _ _ X hX hx B5 e5 (ExpBound.recip_small _ (by norm_num)) c3
  obtain ⟨f1, b1, -, e1⟩ := log_horner x _ _ fx f3 of _ _ X hX hx B3 e3 (by norm_num) c1
  unfold Functions.logSeries
  dsimp only
  refine ⟨f1, b1, ?_⟩
  unfold logPoly
  push_cast at e1
  exact e1

/-- The odd series of `log ((1 + r) / (1 - r))` past its first 9 terms is at most `2 * |r| * 8.2 * 2 ^ -53` in size,
for `|r| ≤ 0.17158`. -/
theorem log_tail (r : ℝ) (hr : |r| ≤ 17158 / 100000) :
    |Real.log (1 + r) - Real.log (1 - r) - 2 * r * logPoly (r ^ 2)| ≤ 2 * |r| * (82 / 10 / 2 ^ 53) := by
  have r1 : |r| < 1 := by linarith
  have hs := (hasSum_nat_add_iff' 9).mpr (Real.hasSum_log_sub_log_of_abs_lt_one r1)
  have first : ∑ i ∈ Finset.range 9, (2 : ℝ) * (1 / (2 * (i : ℝ) + 1)) * r ^ (2 * i + 1) =
      2 * r * logPoly (r ^ 2) := by
    simp only [Finset.sum_range_succ, Finset.sum_range_zero]
    unfold logPoly
    push_cast
    ring
  have c2 : r ^ 2 ≤ (17158 / 100000) ^ 2 := by
    rw [← sq_abs]
    exact pow_le_pow_left₀ (abs_nonneg r) hr 2
  have r2 : r ^ 2 < 1 := by linarith
  have geo := (hasSum_geometric_of_lt_one (sq_nonneg r) r2).mul_left (2 / 19 * |r| ^ 19)
  have term : ∀ i : ℕ, ‖(2 : ℝ) * (1 / (2 * ((i + 9 : ℕ) : ℝ) + 1)) * r ^ (2 * (i + 9) + 1)‖ ≤
      2 / 19 * |r| ^ 19 * (r ^ 2) ^ i := by
    intro i
    rw [Real.norm_eq_abs, abs_mul, abs_mul, abs_pow, show 2 * (i + 9) + 1 = 19 + 2 * i by ring, pow_add,
      pow_mul, sq_abs]
    have i0 : (0 : ℝ) ≤ (i : ℝ) := Nat.cast_nonneg i
    have q : |1 / (2 * ((i + 9 : ℕ) : ℝ) + 1)| ≤ 1 / 19 := by
      push_cast
      rw [abs_of_pos (by positivity)]
      exact one_div_le_one_div_of_le (by norm_num) (by linarith)
    have pos : (0 : ℝ) ≤ |r| ^ 19 * (r ^ 2) ^ i := by positivity
    have := mul_le_mul_of_nonneg_right q pos
    rw [abs_two]
    nlinarith
  have bound := hs.norm_le_of_bounded geo term
  rw [first, Real.norm_eq_abs] at bound
  refine le_trans bound ?_
  have p18 := pow_le_pow_left₀ (abs_nonneg r) hr 18
  have inv : (1 - r ^ 2)⁻¹ ≤ (1 - (17158 / 100000 : ℝ) ^ 2)⁻¹ := inv_anti₀ (by norm_num) (by linarith)
  have m := mul_le_mul p18 inv (inv_nonneg.mpr (by linarith)) (by positivity)
  have m2 := mul_le_mul_of_nonneg_left m (by positivity : (0 : ℝ) ≤ 2 * |r|)
  have num : (17158 / 100000 : ℝ) ^ 18 * (1 - (17158 / 100000 : ℝ) ^ 2)⁻¹ ≤ 19 * (82 / 10 / 2 ^ 53) := by
    norm_num
  have m3 := mul_le_mul_of_nonneg_left num (by positivity : (0 : ℝ) ≤ 2 * |r|)
  have e : 2 / 19 * |r| ^ 19 * (1 - r ^ 2)⁻¹ = 2 * |r| * (|r| ^ 18 * (1 - r ^ 2)⁻¹) / 19 := by ring
  rw [e]
  linarith

/-- `logPoly s` lies from 1 to `1.03` for `s` from 0 to `0.03`. -/
theorem poly_bounds (s : ℝ) (h0 : 0 ≤ s) (h1 : s ≤ 3 / 100) : 1 ≤ logPoly s ∧ logPoly s ≤ 103 / 100 := by
  have step : ∀ a c : ℝ, 0 ≤ a → a ≤ 1 → 0 ≤ c → c ≤ 1 / 3 →
      0 ≤ a * s + c ∧ a * s + c ≤ 1 := by
    intro a c a0 a1 c0 c1
    have := mul_le_mul_of_nonneg_right a1 h0
    exact ⟨add_nonneg (mul_nonneg a0 h0) c0, by linarith⟩
  obtain ⟨a15, b15⟩ := step (1 / 17) (1 / 15) (by norm_num) (by norm_num) (by norm_num) (by norm_num)
  obtain ⟨a13, b13⟩ := step _ (1 / 13) a15 b15 (by norm_num) (by norm_num)
  obtain ⟨a11, b11⟩ := step _ (1 / 11) a13 b13 (by norm_num) (by norm_num)
  obtain ⟨a9, b9⟩ := step _ (1 / 9) a11 b11 (by norm_num) (by norm_num)
  obtain ⟨a7, b7⟩ := step _ (1 / 7) a9 b9 (by norm_num) (by norm_num)
  obtain ⟨a5, b5⟩ := step _ (1 / 5) a7 b7 (by norm_num) (by norm_num)
  obtain ⟨a3, b3⟩ := step _ (1 / 3) a5 b5 (by norm_num) (by norm_num)
  unfold logPoly
  have := mul_le_mul_of_nonneg_right b3 h0
  have := mul_nonneg a3 h0
  constructor <;> linarith

/-- The sum of the two terms of `arith_log` is 0 or at least `2 ^ -58` in size, and at most 1000 in size. -/
theorem log_sum_ok (E LN A B : ℝ) (hE : E = 0 ∨ 1 ≤ |E|) (Ehi : |E| ≤ 1100) (LNlo : 69 / 100 ≤ LN)
    (LNle : LN ≤ 7 / 10) (hA : |A - E * LN| ≤ |E * LN| * (1 / 2 ^ 53)) (hB : B = 0 ∨ 1 / 2 ^ 58 ≤ |B|)
    (Bhi : |B| ≤ 36 / 100) : (A + B = 0 ∨ 1 / 2 ^ 58 ≤ |A + B|) ∧ |A + B| ≤ 1000 := by
  rcases hE with h | h
  · rw [h, zero_mul, sub_zero, abs_zero, zero_mul] at hA
    rw [abs_nonpos_iff.mp hA, zero_add]
    exact ⟨hB, by linarith⟩
  · have EL : |E * LN| = |E| * LN := by rw [abs_mul, abs_of_pos (by linarith : (0 : ℝ) < LN)]
    have EL1 : 1 * (69 / 100) ≤ |E| * LN := mul_le_mul h LNlo (by norm_num) (abs_nonneg _)
    have EL2 : |E| * LN ≤ 1100 * (7 / 10) := mul_le_mul Ehi LNle (by linarith) (by norm_num)
    have Aa := abs_sub_abs_le_abs_sub (E * LN) A
    have Ab := abs_sub_abs_le_abs_sub A (E * LN)
    rw [abs_sub_comm] at Aa
    have AB1 := abs_sub_abs_le_abs_sub A (-B)
    rw [abs_neg, sub_neg_eq_add] at AB1
    have AB2 := abs_add_le A B
    constructor
    · right
      linarith
    · linarith

/-- The error budget of `arith_log` over the reals. `E` is the power, `r` is the ratio, and `ρ` holds its bits. `P` is
the polynomial, and `vs` holds its bits. `t2` is the product of 2 and `ρ`, and `B` is the product of `t2` and `vs`.
`A` is the product of `E` and the bits `LN` of `log 2`, and `res` is the sum. The sum lies within `2 ^ -48` of
`E * log 2 + L`, times its size. -/
theorem log_combine (E l2 LN r ρ P L vs t2 B A res : ℝ) (hE : E = 0 ∨ 1 ≤ |E|) (l2lo : 6931 / 10000 ≤ l2)
    (hLN : |LN - l2| ≤ 1 / 2 ^ 55) (LNpos : 0 < LN) (LNle : LN ≤ 7 / 10) (hr : |r| ≤ 17158 / 100000)
    (hρ : |ρ - r| ≤ 4 / 2 ^ 53 * |r|) (P1 : 1 ≤ P) (P2 : P ≤ 103 / 100)
    (hL : |L - 2 * r * P| ≤ 2 * |r| * (82 / 10 / 2 ^ 53)) (hvs : |vs - P| ≤ 4 / 2 ^ 53)
    (ht2 : |t2 - 2 * ρ| ≤ |2 * ρ| * (1 / 2 ^ 53)) (hB : |B - t2 * vs| ≤ |t2 * vs| * (1 / 2 ^ 53))
    (hA : |A - E * LN| ≤ |E * LN| * (1 / 2 ^ 53)) (hres : |res - (A + B)| ≤ |A + B| * (1 / 2 ^ 53)) :
    |res - (E * l2 + L)| ≤ 1 / 2 ^ 48 * |E * l2 + L| := by
  have ρabs : |ρ| ≤ |r| + 4 / 2 ^ 53 * |r| := by
    have := abs_sub_abs_le_abs_sub ρ r
    linarith
  have two_ρ : |2 * ρ| = 2 * |ρ| := by rw [abs_mul, abs_two]
  have t2a : |t2 - 2 * r| ≤ 1001 / 100 / 2 ^ 53 * |r| := by
    have e : t2 - 2 * r = (t2 - 2 * ρ) + 2 * (ρ - r) := by ring
    have h2 : |2 * (ρ - r)| = 2 * |ρ - r| := by rw [abs_mul, abs_two]
    rw [e]
    have := abs_add_le (t2 - 2 * ρ) (2 * (ρ - r))
    linarith [abs_nonneg r]
  have t2abs : |t2| ≤ 2 * |r| + 1001 / 100 / 2 ^ 53 * |r| := by
    have := abs_sub_abs_le_abs_sub t2 (2 * r)
    rw [abs_mul, abs_two] at this
    linarith
  have vsabs : |vs| ≤ 103 / 100 + 4 / 2 ^ 53 := by
    have := abs_sub_abs_le_abs_sub vs P
    rw [abs_of_pos (by linarith : 0 < P)] at this
    linarith
  have p1 : |(t2 - 2 * r) * vs| ≤ 1001 / 100 / 2 ^ 53 * |r| * (103 / 100 + 4 / 2 ^ 53) := by
    rw [abs_mul]
    exact mul_le_mul t2a vsabs (abs_nonneg _) (by positivity)
  have p2 : |2 * r * (vs - P)| ≤ 2 * |r| * (4 / 2 ^ 53) := by
    rw [abs_mul, abs_mul, abs_two]
    exact mul_le_mul_of_nonneg_left hvs (by positivity)
  have p3 : |t2 * vs| ≤ (2 * |r| + 1001 / 100 / 2 ^ 53 * |r|) * (103 / 100 + 4 / 2 ^ 53) := by
    rw [abs_mul]
    exact mul_le_mul t2abs vsabs (abs_nonneg _) (by positivity)
  have aP : |2 * r * P| = 2 * |r| * P := by rw [abs_mul, abs_mul, abs_two, abs_of_pos (by linarith : 0 < P)]
  have aP1 : 2 * |r| * 1 ≤ 2 * |r| * P := mul_le_mul_of_nonneg_left P1 (by positivity)
  have aP2 : 2 * |r| * P ≤ 2 * |r| * (103 / 100) := mul_le_mul_of_nonneg_left P2 (by positivity)
  have BL : |B - L| ≤ 37 / 2 ^ 53 * |r| := by
    have e : B - L = (B - t2 * vs) + ((t2 - 2 * r) * vs + 2 * r * (vs - P)) + (2 * r * P - L) := by ring
    rw [e]
    have := abs_add_three (B - t2 * vs) ((t2 - 2 * r) * vs + 2 * r * (vs - P)) (2 * r * P - L)
    have := abs_add_le ((t2 - 2 * r) * vs) (2 * r * (vs - P))
    have := abs_sub_comm (2 * r * P) L
    linarith [abs_nonneg r]
  have Lr : 2 * |r| - 164 / 10 / 2 ^ 53 * |r| ≤ |L| := by
    have := abs_sub_abs_le_abs_sub (2 * r * P) L
    have := abs_sub_comm (2 * r * P) L
    linarith
  have Lmax : |L| ≤ 3536 / 10000 := by
    have := abs_sub_abs_le_abs_sub L (2 * r * P)
    linarith [abs_nonneg r]
  have cases : 339 / 1000 * |E| ≤ |E * l2 + L| ∧ |L| ≤ 105 / 100 * |E * l2 + L| := by
    rcases hE with h | h
    · rw [h, zero_mul, zero_add, abs_zero, mul_zero]
      exact ⟨abs_nonneg L, by linarith [abs_nonneg L]⟩
    · have El : |E * l2| = |E| * l2 := by rw [abs_mul, abs_of_pos (by linarith : (0 : ℝ) < l2)]
      have El2 : |E| * (6931 / 10000) ≤ |E| * l2 := mul_le_mul_of_nonneg_left l2lo (abs_nonneg E)
      have tri := abs_sub_abs_le_abs_sub (E * l2) (-L)
      rw [abs_neg, sub_neg_eq_add] at tri
      constructor <;> linarith
  obtain ⟨c1, c2⟩ := cases
  have EL : |E * LN| = |E| * LN := by rw [abs_mul, abs_of_pos LNpos]
  have EL2 : |E| * LN ≤ |E| * (7 / 10) := mul_le_mul_of_nonneg_left LNle (abs_nonneg E)
  have Ed : |E * (LN - l2)| ≤ |E| * (1 / 2 ^ 55) := by
    rw [abs_mul]
    exact mul_le_mul_of_nonneg_left hLN (abs_nonneg E)
  have AE : |A - E * l2| ≤ 95 / 100 / 2 ^ 53 * |E| := by
    have e : A - E * l2 = (A - E * LN) + E * (LN - l2) := by ring
    rw [e]
    have := abs_add_le (A - E * LN) (E * (LN - l2))
    linarith
  have rL : |r| ≤ 5001 / 10000 * |L| := by linarith [abs_nonneg r]
  have AB : |A + B| ≤ |E * l2 + L| + 95 / 100 / 2 ^ 53 * |E| + 37 / 2 ^ 53 * |r| := by
    have e : A + B = (E * l2 + L) + (A - E * l2) + (B - L) := by ring
    rw [e]
    have := abs_add_three (E * l2 + L) (A - E * l2) (B - L)
    linarith
  have e : res - (E * l2 + L) = (res - (A + B)) + (A - E * l2) + (B - L) := by ring
  rw [e]
  have := abs_add_three (res - (A + B)) (A - E * l2) (B - L)
  linarith [abs_nonneg r, abs_nonneg E, abs_nonneg L]

/-- The steps of `arith_log` at finite bits that are not at most 0. -/
theorem log_steps (v : Nat) (hz : Functions.le v Functions.zero = false) (fv : Functions.finite v = true) :
    Functions.log v = Functions.add
      (Functions.mul (Functions.ofInt (logE v)) (Functions.add Functions.ln2High Functions.ln2Low))
      (Functions.mul (Functions.mul Functions.two (logRatio v))
        (Functions.logSeries (Functions.mul (logRatio v) (logRatio v)))) := by
  unfold Functions.log logRatio logE logM logE0 logM0 logNormal
  simp only [hz, fv, Bool.false_eq_true, Bool.not_true, ↓reduceIte]
  split_ifs <;> rfl

/-- A real within `2 ^ -53` of `y`, times `|y|`, where `y` is 0 or at least `2 ^ -58` in size, is 0 or at least
`2 ^ -59` in size. -/
theorem zero_or_big (x y : ℝ) (h : |x - y| ≤ |y| * (1 / 2 ^ 53)) (hy : y = 0 ∨ 1 / 2 ^ 58 ≤ |y|) :
    x = 0 ∨ 1 / 2 ^ 59 ≤ |x| := by
  rcases hy with h0 | h0
  · left
    rw [h0, sub_zero, abs_zero, zero_mul] at h
    exact abs_nonpos_iff.mp h
  · right
    have := abs_sub_abs_le_abs_sub y x
    rw [abs_sub_comm] at this
    have := mul_le_mul_of_nonneg_right (le_refl |y|) (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    nlinarith [abs_nonneg y]

/-- `arith_log` of finite bits of a value `V` above 0 lies within `2 ^ -48` of the real logarithm of `V`, times the
size of that logarithm. Its bits are finite and below `2 ^ 64`, and their value is 0 or at least `2 ^ -59` in size. -/
theorem log_bound (v : Nat) (hv : v < 2 ^ 64) (fv : binary64.finite v = true) (pos : 0 < binary64.value v) :
    binary64.finite (Functions.log v) = true ∧ Functions.log v < 2 ^ 64 ∧
      |(binary64.value (Functions.log v) : ℝ) - Real.log (binary64.value v : ℝ)| ≤
        (2 : ℝ) ^ (-48 : ℤ) * |Real.log (binary64.value v : ℝ)| ∧
      ((binary64.value (Functions.log v) : ℝ) = 0 ∨ 1 / 2 ^ 59 ≤ |(binary64.value (Functions.log v) : ℝ)|) := by
  obtain ⟨zf, zv, -⟩ := Round.zero_facts false
  have zbits : Functions.zero = binary64.zero false := rfl
  have notLe : Functions.le v Functions.zero = false := by
    unfold Functions.le Format.le
    rw [zbits, Floor.lt_finite v _ fv zf, Round.eq_finite v _ fv zf, zv]
    simp only [Bool.or_eq_false_iff, decide_eq_false_iff_not]
    exact ⟨Rat.not_lt.mpr (Rat.le_of_lt pos), fun h => absurd h (Rat.ne_of_gt pos)⟩
  rw [log_steps v notLe (by rw [Bits.finite_field]; exact fv)]
  obtain ⟨K, k1, -, back, mv, rf, -, rb, rz, re⟩ := ratio_facts v hv fv pos
  have u : (2 : ℝ) ^ (-53 : ℤ) = 1 / 2 ^ 53 := by norm_num
  have g1023 : (1 : ℝ) ≤ 2 ^ (1023 : ℤ) := le_trans (by norm_num) ExpBound.k_le
  have g56 : (2 : ℝ) ^ (-1022 : ℤ) ≤ 1 / 2 ^ 58 := by
    rw [show (1 : ℝ) / 2 ^ 58 = 2 ^ (-58 : ℤ) by norm_num]
    exact zpow_le_zpow_right₀ (by norm_num) (by norm_num)
  have Kpos : (0 : ℝ) < (K : ℝ) / 2 ^ 53 := by
    have : (0 : ℝ) < K := by exact_mod_cast (show 0 < K by omega)
    positivity
  have Vr : (binary64.value v : ℝ) = (K : ℝ) / 2 ^ 53 * (2 : ℝ) ^ (logE v) := by
    rw [back, mv]
    push_cast
    rw [pow2_real, pow2_real, u]
    ring
  obtain ⟨Elo, Ehi⟩ := logE_range v
  generalize logE v = E at Vr Elo Ehi ⊢
  generalize (K : ℝ) / 2 ^ 53 = Mr at Kpos Vr rb rz re
  generalize hr : (Mr - 1) / (Mr + 1) = r at rb rz re
  have M1 : (0 : ℝ) < Mr + 1 := by linarith
  have M1' : Mr + 1 ≠ 0 := M1.ne'
  -- the real logarithm: the power times `log 2`, plus the odd series at `r`
  have hlog : Real.log (binary64.value v : ℝ) = (E : ℝ) * Real.log 2 + (Real.log (1 + r) - Real.log (1 - r)) := by
    have e1 : 1 + r = 2 * Mr / (Mr + 1) := by
      rw [← hr]
      field_simp
      ring
    have e2 : 1 - r = 2 / (Mr + 1) := by
      rw [← hr]
      field_simp
      ring
    rw [Vr, Real.log_mul Kpos.ne' (zpow_ne_zero _ (by norm_num)), Real.log_zpow, e1, e2,
      Real.log_div (mul_pos two_pos Kpos).ne' M1', Real.log_div (by norm_num : (2 : ℝ) ≠ 0) M1',
      Real.log_mul (by norm_num : (2 : ℝ) ≠ 0) Kpos.ne']
    ring
  -- the ratio: 0, or at least `2 ^ -56` in size
  have ρabs : |(binary64.value (logRatio v) : ℝ)| ≤ 17159 / 100000 := by
    have := abs_sub_abs_le_abs_sub (binary64.value (logRatio v) : ℝ) r
    have := mul_le_mul_of_nonneg_left rb (show (0 : ℝ) ≤ 4 / 2 ^ 53 by positivity)
    linarith
  have ρz : (binary64.value (logRatio v) : ℝ) = 0 ∨ 1 / 2 ^ 56 ≤ |(binary64.value (logRatio v) : ℝ)| := by
    rcases rz with h | h
    · left
      rw [h, sub_zero, abs_zero, mul_zero] at re
      exact abs_nonpos_iff.mp re
    · right
      have := abs_sub_abs_le_abs_sub r (binary64.value (logRatio v) : ℝ)
      rw [abs_sub_comm] at this
      have := mul_le_mul_of_nonneg_left rb (show (0 : ℝ) ≤ 4 / 2 ^ 53 by positivity)
      linarith
  -- the square of the ratio
  obtain ⟨sf, -, se⟩ := Absolute.mul_rel0 _ _ rf rf
    (by
      rcases ρz with h | h
      · left
        rw [h, mul_zero]
      · right
        rw [abs_mul]
        have := mul_le_mul h h (by positivity) (abs_nonneg _)
        refine le_trans ?_ this
        rw [show (1 : ℝ) / 2 ^ 56 * (1 / 2 ^ 56) = 2 ^ (-112 : ℤ) by norm_num]
        exact zpow_le_zpow_right₀ (by norm_num) (by norm_num))
    (by
      rw [abs_mul]
      have := mul_le_mul ρabs ρabs (abs_nonneg _) (by norm_num)
      exact le_trans this (le_trans (by norm_num) g1023))
  rw [u] at se
  have X : |r ^ 2| ≤ 1 / 32 := by
    rw [abs_pow]
    exact le_trans (pow_le_pow_left₀ (abs_nonneg r) rb 2) (by norm_num)
  have σX : |(binary64.value (Functions.mul (logRatio v) (logRatio v)) : ℝ) - r ^ 2| ≤ 1 / 2 ^ 54 := by
    have p : |(binary64.value (logRatio v) : ℝ) * (binary64.value (logRatio v) : ℝ)| ≤ 3 / 100 := by
      rw [abs_mul]
      have := mul_le_mul ρabs ρabs (abs_nonneg _) (by norm_num)
      linarith
    have re' : |(binary64.value (logRatio v) : ℝ) - r| ≤ 4 / 2 ^ 53 * (17158 / 100000) :=
      le_trans re (mul_le_mul_of_nonneg_left rb (by positivity))
    have ρr : |(binary64.value (logRatio v) : ℝ) + r| ≤ 35 / 100 := by
      have := abs_add_le (binary64.value (logRatio v) : ℝ) r
      linarith
    have d : |((binary64.value (logRatio v) : ℝ) - r) * ((binary64.value (logRatio v) : ℝ) + r)| ≤
        4 / 2 ^ 53 * (17158 / 100000) * (35 / 100) := by
      rw [abs_mul]
      exact mul_le_mul re' ρr (abs_nonneg _) (by positivity)
    have e : (binary64.value (Functions.mul (logRatio v) (logRatio v)) : ℝ) - r ^ 2 =
        ((binary64.value (Functions.mul (logRatio v) (logRatio v)) : ℝ) -
          (binary64.value (logRatio v) : ℝ) * (binary64.value (logRatio v) : ℝ)) +
        ((binary64.value (logRatio v) : ℝ) - r) * ((binary64.value (logRatio v) : ℝ) + r) := by ring
    rw [e]
    have := abs_add_le ((binary64.value (Functions.mul (logRatio v) (logRatio v)) : ℝ) -
      (binary64.value (logRatio v) : ℝ) * (binary64.value (logRatio v) : ℝ))
      (((binary64.value (logRatio v) : ℝ) - r) * ((binary64.value (logRatio v) : ℝ) + r))
    have := mul_le_mul_of_nonneg_right p (show (0 : ℝ) ≤ 1 / 2 ^ 53 by positivity)
    linarith
  -- the series and its tail
  obtain ⟨vf, -, ve⟩ := log_series _ sf (r ^ 2) X σX
  have r2 : r ^ 2 ≤ 3 / 100 := by
    calc r ^ 2 = |r| ^ 2 := (sq_abs r).symm
      _ ≤ (17158 / 100000) ^ 2 := pow_le_pow_left₀ (abs_nonneg r) rb 2
      _ ≤ 3 / 100 := by norm_num
  obtain ⟨P1, P2⟩ := poly_bounds (r ^ 2) (sq_nonneg r) r2
  have tail := log_tail r rb
  have vsabs : |(binary64.value (Functions.logSeries (Functions.mul (logRatio v) (logRatio v))) : ℝ)| ≤
      1031 / 1000 ∧
      99 / 100 ≤ |(binary64.value (Functions.logSeries (Functions.mul (logRatio v) (logRatio v))) : ℝ)| := by
    have := abs_sub_abs_le_abs_sub
      (binary64.value (Functions.logSeries (Functions.mul (logRatio v) (logRatio v))) : ℝ) (logPoly (r ^ 2))
    have := abs_sub_abs_le_abs_sub (logPoly (r ^ 2))
      (binary64.value (Functions.logSeries (Functions.mul (logRatio v) (logRatio v))) : ℝ)
    rw [abs_sub_comm] at this
    rw [abs_of_pos (by linarith : 0 < logPoly (r ^ 2))] at *
    constructor <;> linarith
  -- twice the ratio
  obtain ⟨twf, twv, -⟩ := CbrtBound.two_facts
  have twR : (binary64.value Functions.two : ℝ) = 2 := by
    rw [twv]
    norm_num
  obtain ⟨tf, -, te⟩ := Absolute.mul_rel0 _ _ twf rf
    (by
      rw [twR]
      rcases ρz with h | h
      · left
        rw [h, mul_zero]
      · right
        rw [abs_mul, abs_two]
        linarith)
    (by
      rw [twR, abs_mul, abs_two]
      exact le_trans (by linarith) g1023)
  rw [twR, u] at te
  have t2z : (binary64.value (Functions.mul Functions.two (logRatio v)) : ℝ) = 0 ∨
      1 / 2 ^ 57 ≤ |(binary64.value (Functions.mul Functions.two (logRatio v)) : ℝ)| := by
    rcases ρz with h | h
    · left
      rw [h, mul_zero, sub_zero, abs_zero, zero_mul] at te
      exact abs_nonpos_iff.mp te
    · right
      have := abs_sub_abs_le_abs_sub (2 * (binary64.value (logRatio v) : ℝ))
        (binary64.value (Functions.mul Functions.two (logRatio v)) : ℝ)
      rw [abs_sub_comm, abs_mul, abs_two] at this
      rw [abs_mul, abs_two] at te
      linarith
  have t2abs : |(binary64.value (Functions.mul Functions.two (logRatio v)) : ℝ)| ≤ 3433 / 10000 := by
    have := abs_sub_abs_le_abs_sub (binary64.value (Functions.mul Functions.two (logRatio v)) : ℝ)
      (2 * (binary64.value (logRatio v) : ℝ))
    rw [abs_mul, abs_two] at this te
    linarith
  -- the product of twice the ratio and the series
  obtain ⟨Bf, -, Be⟩ := Absolute.mul_rel0 _ _ tf vf
    (by
      rcases t2z with h | h
      · left
        rw [h, zero_mul]
      · right
        rw [abs_mul]
        have := mul_le_mul h vsabs.2 (by norm_num) (abs_nonneg _)
        exact le_trans g56 (le_trans (by norm_num) this))
    (by
      rw [abs_mul]
      have := mul_le_mul t2abs vsabs.1 (abs_nonneg _) (by norm_num)
      exact le_trans this (le_trans (by norm_num) g1023))
  rw [u] at Be
  have Bz : (binary64.value (Functions.mul (Functions.mul Functions.two (logRatio v))
      (Functions.logSeries (Functions.mul (logRatio v) (logRatio v)))) : ℝ) = 0 ∨
      1 / 2 ^ 58 ≤ |(binary64.value (Functions.mul (Functions.mul Functions.two (logRatio v))
        (Functions.logSeries (Functions.mul (logRatio v) (logRatio v)))) : ℝ)| := by
    rcases t2z with h | h
    · left
      rw [h, zero_mul, sub_zero, abs_zero, zero_mul] at Be
      exact abs_nonpos_iff.mp Be
    · right
      have m := mul_le_mul h vsabs.2 (by norm_num) (abs_nonneg _)
      rw [← abs_mul] at m
      have := abs_sub_abs_le_abs_sub
        ((binary64.value (Functions.mul Functions.two (logRatio v)) : ℝ) *
          (binary64.value (Functions.logSeries (Functions.mul (logRatio v) (logRatio v))) : ℝ))
        (binary64.value (Functions.mul (Functions.mul Functions.two (logRatio v))
          (Functions.logSeries (Functions.mul (logRatio v) (logRatio v)))) : ℝ)
      rw [abs_sub_comm] at this
      have p : |(binary64.value (Functions.mul Functions.two (logRatio v)) : ℝ) *
          (binary64.value (Functions.logSeries (Functions.mul (logRatio v) (logRatio v))) : ℝ)| ≤ 1 := by
        rw [abs_mul]
        have := mul_le_mul t2abs vsabs.1 (abs_nonneg _) (by norm_num)
        linarith
      linarith
  have Bhi : |(binary64.value (Functions.mul (Functions.mul Functions.two (logRatio v))
      (Functions.logSeries (Functions.mul (logRatio v) (logRatio v)))) : ℝ)| ≤ 36 / 100 := by
    have p : |(binary64.value (Functions.mul Functions.two (logRatio v)) : ℝ) *
        (binary64.value (Functions.logSeries (Functions.mul (logRatio v) (logRatio v))) : ℝ)| ≤
          3433 / 10000 * (1031 / 1000) := by
      rw [abs_mul]
      exact mul_le_mul t2abs vsabs.1 (abs_nonneg _) (by norm_num)
    have := abs_sub_abs_le_abs_sub
      (binary64.value (Functions.mul (Functions.mul Functions.two (logRatio v))
        (Functions.logSeries (Functions.mul (logRatio v) (logRatio v)))) : ℝ)
      ((binary64.value (Functions.mul Functions.two (logRatio v)) : ℝ) *
        (binary64.value (Functions.logSeries (Functions.mul (logRatio v) (logRatio v))) : ℝ))
    linarith
  -- the power times the bits of `log 2`
  obtain ⟨of', -, ov'⟩ := int_exact E 0 (by omega) (by decide) (by decide)
  rw [pow2_zero, Rat.mul_one] at of' ov'
  have oi : Functions.ofInt E = binary64.round (E : Rat) := rfl
  rw [oi]
  obtain ⟨lnf, -, lnv⟩ := lnTwo_facts
  have LNR : (binary64.value (Functions.add Functions.ln2High Functions.ln2Low) : ℝ) =
      6243314768165359 / 2 ^ 53 := by
    rw [lnv]
    unfold lnTwoValue
    push_cast
    rw [pow2_real]
    norm_num
  have ER : (binary64.value (binary64.round (E : Rat)) : ℝ) = (E : ℝ) := by
    rw [ov', Rat.cast_intCast]
  have hE : (E : ℝ) = 0 ∨ 1 ≤ |(E : ℝ)| := by
    rcases eq_or_ne E 0 with h | h
    · left
      rw [h, Int.cast_zero]
    · right
      have : (1 : ℤ) ≤ |E| := Int.one_le_abs h
      exact_mod_cast this
  have Eabs : |(E : ℝ)| ≤ 1100 := by
    rw [abs_le]
    exact ⟨by exact_mod_cast Elo, by exact_mod_cast Ehi⟩
  obtain ⟨Af, -, Ae⟩ := Absolute.mul_rel0 _ _ of' lnf
    (by
      rw [ER, LNR]
      rcases hE with h | h
      · left
        rw [h, zero_mul]
      · right
        rw [abs_mul, abs_of_pos (by norm_num : (0 : ℝ) < 6243314768165359 / 2 ^ 53)]
        have := mul_le_mul_of_nonneg_right h (show (0 : ℝ) ≤ 6243314768165359 / 2 ^ 53 by norm_num)
        exact le_trans (le_trans g56 (by norm_num : (1 : ℝ) / 2 ^ 58 ≤ 1 * (6243314768165359 / 2 ^ 53))) this)
    (by
      rw [ER, LNR, abs_mul, abs_of_pos (by norm_num : (0 : ℝ) < 6243314768165359 / 2 ^ 53)]
      have := mul_le_mul_of_nonneg_right Eabs (show (0 : ℝ) ≤ 6243314768165359 / 2 ^ 53 by norm_num)
      exact le_trans this (le_trans (by norm_num) ExpBound.k_le))
  rw [ER, LNR, u] at Ae
  -- the sum
  obtain ⟨sumz, sumhi⟩ := log_sum_ok _ _ _ _ hE Eabs (by norm_num) (by norm_num) Ae Bz Bhi
  obtain ⟨resf, resb, rese⟩ := Absolute.add_rel0 _ _ Af Bf
    (by
      rcases sumz with h | h
      · exact Or.inl h
      · exact Or.inr (le_trans g56 h))
    (le_trans sumhi (le_trans (by norm_num) ExpBound.k_le))
  rw [u] at rese
  refine ⟨resf, resb, ?_, zero_or_big _ _ rese sumz⟩
  have l2 := lnTwo_near
  have e2 : ((lnTwoValue : Rat) : ℝ) = 6243314768165359 / 2 ^ 53 := by
    unfold lnTwoValue
    push_cast
    rw [pow2_real]
    norm_num
  rw [e2, abs_sub_comm] at l2
  have l2lo : 6931 / 10000 ≤ Real.log 2 := by
    rw [abs_le] at l2
    linarith [l2.1]
  rw [hlog, show (2 : ℝ) ^ (-48 : ℤ) = 1 / 2 ^ 48 by norm_num]
  exact log_combine _ _ _ r _ (logPoly (r ^ 2)) _ _ _ _ _ _ hE l2lo l2 (by norm_num) (by norm_num) rb re P1 P2
    tail ve te Be Ae rese

end Arith.LogBound
