import Arith.RoundEven

/-!
# arith, the powers of two, the scale of a double by one, and its split into a significand and a power

`arith_two_to` writes a biased power into the exponent field. `arith_ldexp` multiplies by such powers, and
`arith_frexp` reads the power back out of the exponent field. It keeps the sign and the fraction under the field of
1/2. The theorems here show each of the three exact.

- `and_split`, `or_split`. `&&&` and `|||` of two numbers, each split at the bit `i`, act on each part alone.
- `twoTo_bits`, `twoTo_facts`. `twoTo` of a power from -1022 to 1023 is the bits of that power of two.
- `mul_twoTo`. A product with a power of two that a double holds is exact.
- `ldexp_near`. `ldexp` by a power from -1022 to 1023 is one product with `twoTo`, and so exact where a double holds
  the result.
- `ldexpUp_exact`, `ldexpDown_exact`. Each step of the loops of `arith_ldexp`, by `2 ^ 1023` up or by `2 ^ -969`
  down, is exact while the value it makes is a double.
- `ldexp_exact`. `ldexp` by any power is exact where a double holds the result.
- `frexp_bits`. The sign and the fraction of bits under the exponent field 1022.
- `fraction_lt`. The fraction of bits lies below `2 ^ 52`.
- `frexp_normal`. The significand and the power that `arith_frexp` reads from normal bits give back the value.
- `frexp_value`. `frexp` of finite bits other than 0 gives a significand from `2 ^ 52` to below `2 ^ 53` at the power
  -53, with the sign of the value. Times two to the power that `frexp` gives, it is the value. Subnormal values
  included.
-/

namespace Arith.Scale

open Arith Arith.Exact Arith.Bits Arith.Whole Arith.Floor Arith.Round Arith.RoundEven Arith.Functions

/-- `&&&` of two numbers, each a high part above the bit `i` and a low part below it, acts on each part alone. -/
theorem and_split (i a c r d : Nat) (hr : r < 2 ^ i) (hd : d < 2 ^ i) :
    (2 ^ i * a + r) &&& (2 ^ i * c + d) = 2 ^ i * (a &&& c) + (r &&& d) := by
  apply Nat.eq_of_testBit_eq
  intro j
  rw [Nat.testBit_and, Nat.testBit_two_pow_mul_add a hr, Nat.testBit_two_pow_mul_add c hd,
    Nat.testBit_two_pow_mul_add (a &&& c) (Nat.and_lt_two_pow r hd)]
  split <;> simp

/-- `|||` of two numbers, each a high part above the bit `i` and a low part below it, acts on each part alone. -/
theorem or_split (i a c r d : Nat) (hr : r < 2 ^ i) (hd : d < 2 ^ i) :
    (2 ^ i * a + r) ||| (2 ^ i * c + d) = 2 ^ i * (a ||| c) + (r ||| d) := by
  apply Nat.eq_of_testBit_eq
  intro j
  rw [Nat.testBit_or, Nat.testBit_two_pow_mul_add a hr, Nat.testBit_two_pow_mul_add c hd,
    Nat.testBit_two_pow_mul_add (a ||| c) (Nat.or_lt_two_pow hr hd)]
  split <;> simp

/-- `twoTo` of a power from -1022 to 1023 is a clear sign, the biased power in the exponent field, and no fraction. -/
theorem twoTo_bits (p : Int) (low : -1022 ≤ p) (high : p ≤ 1023) :
    twoTo p = signPart false + (p + 1023).toNat * 2 ^ 52 + 0 := by
  unfold Functions.twoTo signPart
  simp only [Bool.false_eq_true, ↓reduceIte, Nat.zero_add, Nat.add_zero]
  apply Nat.mod_eq_of_lt
  have : (p + 1023).toNat ≤ 2046 := by omega
  omega

/-- `twoTo` of a power from -1022 to 1023 gives finite bits of a clear sign, below `2 ^ 64`, of that power of two. -/
theorem twoTo_facts (p : Int) (low : -1022 ≤ p) (high : p ≤ 1023) :
    binary64.finite (twoTo p) = true ∧ binary64.sign (twoTo p) = false ∧ binary64.value (twoTo p) = pow2 p ∧
      twoTo p < 2 ^ 64 := by
  rw [twoTo_bits p low high]
  obtain ⟨sign_t, field_t, fraction_t⟩ := fields false ((p + 1023).toNat) 0 (by omega) (by decide)
  refine ⟨finite_of_field _ (by rw [field_t]; omega), sign_t, ?_,
    by simp only [signPart, Bool.false_eq_true, ↓reduceIte]; omega⟩
  rw [value_normal _ (by rw [field_t]; omega), field_t, fraction_t, sign_t, Nat.add_zero, ← pow2_natCast 52]
  simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul]
  rw [← pow2_add]
  congr 1
  omega

/-- The product of finite bits and `twoTo p` is that product of values, where a double holds it. -/
theorem mul_twoTo (v : Nat) (p : Int) (hfin : binary64.finite v = true) (low : -1022 ≤ p) (high : p ≤ 1023)
    (negative : Bool) (m : Nat) (e : Int) (hm53 : m < 2 ^ 53)
    (hv : binary64.value v = signOf negative * (m : Rat) * pow2 e)
    (he : -1074 ≤ e + p) (top : (m.log2 : Int) + (e + p) ≤ 1023) :
    binary64.finite (mul v (twoTo p)) = true ∧ binary64.value (mul v (twoTo p)) = binary64.value v * pow2 p ∧
      mul v (twoTo p) < 2 ^ 64 := by
  obtain ⟨tfin, -, tval, -⟩ := twoTo_facts p low high
  have hprod : binary64.value v * binary64.value (twoTo p) = signOf negative * (m : Rat) * pow2 (e + p) := by
    rw [hv, tval, Rat.mul_assoc (signOf negative * (m : Rat)), ← pow2_add]
  obtain ⟨mfin, mval, mbound⟩ := mul_value v (twoTo p) hfin tfin negative m (e + p) hm53 he top hprod
  exact ⟨mfin, by rw [Functions.mul, mval, tval], mbound⟩

/-- `ldexp` by a power from -1022 to 1023 takes no step of its loops: it is one product with `twoTo`. -/
theorem ldexp_near (v : Nat) (p : Int) (low : -1022 ≤ p) (high : p ≤ 1023) : ldexp v p = mul v (twoTo p) := by
  unfold Functions.ldexp
  generalize p.natAbs / 969 = k
  have up : ¬ (1023 < p) := by omega
  have down : ¬ (p < -1022) := by omega
  simp only [Functions.ldexpUp, Functions.ldexpDown, up, down, ↓reduceIte]

/-- The loop up of `ldexp` keeps the value a significand at a power, and each step by `2 ^ 1023` is exact. The power
left ends at 1023 or below. Where it starts past 1023, it ends above 0. -/
theorem ldexpUp_exact (fuel scaled : Nat) (left : Int) (s : Bool) (m : Nat) (E : Int)
    (fin : binary64.finite scaled = true) (hv : binary64.value scaled = signOf s * (m : Rat) * pow2 E)
    (hm53 : m < 2 ^ 53) (hE : -1074 ≤ E) (top : (m.log2 : Int) + E + left ≤ 1023)
    (enough : left ≤ 1023 + (fuel : Int) * 1023) :
    binary64.finite (ldexpUp fuel scaled left).1 = true ∧
      binary64.value (ldexpUp fuel scaled left).1 =
        signOf s * (m : Rat) * pow2 (E + left - (ldexpUp fuel scaled left).2) ∧
      (ldexpUp fuel scaled left).2 ≤ 1023 ∧ (ldexpUp fuel scaled left).2 ≤ left ∧
      (left ≤ 1023 → (ldexpUp fuel scaled left).2 = left) ∧
      (1023 < left → 0 < (ldexpUp fuel scaled left).2) := by
  induction fuel generalizing scaled left E with
  | zero =>
    have e0 : ldexpUp 0 scaled left = (scaled, left) := rfl
    rw [e0]
    dsimp only
    refine ⟨fin, by rw [hv]; congr 2; omega, by omega, by omega, fun _ => rfl, fun _ => by omega⟩
  | succ fuel ih =>
    by_cases step : 1023 < left
    · have e1 : ldexpUp (fuel + 1) scaled left = ldexpUp fuel (mul scaled (twoTo 1023)) (left - 1023) :=
        ite_eq_left step
      rw [e1]
      obtain ⟨sfin, sval, -⟩ := mul_twoTo scaled 1023 fin (by decide) (by decide) s m E hm53 hv (by omega)
        (by omega)
      have sval' : binary64.value (mul scaled (twoTo 1023)) = signOf s * (m : Rat) * pow2 (E + 1023) := by
        rw [sval, hv, Rat.mul_assoc (signOf s * _), ← pow2_add]
      obtain ⟨rfin, rval, r_top, r_le, r_same, r_pos⟩ :=
        ih (mul scaled (twoTo 1023)) (left - 1023) (E + 1023) sfin sval' (by omega) (by omega) (by omega)
      refine ⟨rfin, by rw [rval]; congr 2; omega, r_top, by omega, fun h => absurd h (by omega), fun _ => ?_⟩
      by_cases more : 1023 < left - 1023
      · exact r_pos more
      · rw [r_same (by omega)]
        omega
    · have e1 : ldexpUp (fuel + 1) scaled left = (scaled, left) := ite_eq_right step
      rw [e1]
      dsimp only
      refine ⟨fin, by rw [hv]; congr 2; omega, by omega, by omega, fun _ => rfl, fun h => absurd h step⟩

/-- The loop down of `ldexp` keeps the value a significand at a power. Each step by `2 ^ -969` is exact where the
result `E + left` is a power that a double holds. The power left ends at -1022 or above. -/
theorem ldexpDown_exact (fuel scaled : Nat) (left : Int) (s : Bool) (m : Nat) (E : Int)
    (fin : binary64.finite scaled = true) (hv : binary64.value scaled = signOf s * (m : Rat) * pow2 E)
    (hm53 : m < 2 ^ 53) (hE : -1074 ≤ E) (top : (m.log2 : Int) + E ≤ 1023) (res : -1074 ≤ E + left)
    (high : left ≤ 1023) (enough : -1022 - (fuel : Int) * 969 ≤ left) :
    binary64.finite (ldexpDown fuel scaled left).1 = true ∧
      binary64.value (ldexpDown fuel scaled left).1 =
        signOf s * (m : Rat) * pow2 (E + left - (ldexpDown fuel scaled left).2) ∧
      -1022 ≤ (ldexpDown fuel scaled left).2 ∧ (ldexpDown fuel scaled left).2 ≤ 1023 ∧
      left ≤ (ldexpDown fuel scaled left).2 := by
  induction fuel generalizing scaled left E with
  | zero =>
    have e0 : ldexpDown 0 scaled left = (scaled, left) := rfl
    rw [e0]
    dsimp only
    refine ⟨fin, by rw [hv]; congr 2; omega, by omega, high, by omega⟩
  | succ fuel ih =>
    by_cases step : left < -1022
    · have e1 : ldexpDown (fuel + 1) scaled left = ldexpDown fuel (mul scaled (twoTo (-969))) (left + 969) :=
        ite_eq_left step
      rw [e1]
      obtain ⟨sfin, sval, -⟩ := mul_twoTo scaled (-969) fin (by decide) (by decide) s m E hm53 hv (by omega)
        (by omega)
      have sval' : binary64.value (mul scaled (twoTo (-969))) = signOf s * (m : Rat) * pow2 (E + -969) := by
        rw [sval, hv, Rat.mul_assoc (signOf s * _), ← pow2_add]
      obtain ⟨rfin, rval, r_low, r_high, r_ge⟩ := ih (mul scaled (twoTo (-969))) (left + 969) (E + -969) sfin sval'
        (by omega) (by omega) (by omega) (by omega) (by omega)
      exact ⟨rfin, by rw [rval]; congr 2; omega, r_low, r_high, by omega⟩
    · have e1 : ldexpDown (fuel + 1) scaled left = (scaled, left) := ite_eq_right step
      rw [e1]
      dsimp only
      exact ⟨fin, by rw [hv]; congr 2; omega, by omega, high, by omega⟩

/-- `ldexp` of finite bits, a significand `m` at the power `e`, by any power `p` is exact where a double holds the
result: the significand `m` at the power `e + p`. -/
theorem ldexp_exact (v : Nat) (p : Int) (s : Bool) (m : Nat) (e : Int) (fin : binary64.finite v = true)
    (hv : binary64.value v = signOf s * (m : Rat) * pow2 e) (hm53 : m < 2 ^ 53) (he : -1074 ≤ e)
    (topv : (m.log2 : Int) + e ≤ 1023) (res : -1074 ≤ e + p) (top : (m.log2 : Int) + (e + p) ≤ 1023) :
    binary64.finite (ldexp v p) = true ∧ binary64.value (ldexp v p) = binary64.value v * pow2 p := by
  generalize hF : p.natAbs / 969 + 1 = F
  have fuel_big : (p.natAbs : Int) < (F : Int) * 969 := by omega
  have abs_ge : -(p.natAbs : Int) ≤ p ∧ p ≤ (p.natAbs : Int) := by omega
  have hl : ldexp v p = mul (ldexpDown F (ldexpUp F v p).1 (ldexpUp F v p).2).1
      (twoTo (ldexpDown F (ldexpUp F v p).1 (ldexpUp F v p).2).2) := by
    rw [← hF]
    rfl
  rw [hl]
  have upf := ldexpUp_exact F v p s m e fin hv hm53 he (by omega) (by omega)
  generalize ldexpUp F v p = U at upf ⊢
  obtain ⟨u, l1⟩ := U
  obtain ⟨ufin, uval, u_top, u_le, u_same, u_pos⟩ := upf
  dsimp only at ufin uval u_top u_le u_same u_pos ⊢
  have downf := ldexpDown_exact F u l1 s m (e + p - l1) ufin uval hm53 (by omega)
    (by by_cases small : p ≤ 1023
        · rw [u_same small]; omega
        · have := u_pos (by omega); omega)
    (by omega) u_top
    (by by_cases small : p ≤ 1023
        · rw [u_same small]; omega
        · have := u_pos (by omega); omega)
  generalize ldexpDown F u l1 = D at downf ⊢
  obtain ⟨d, l2⟩ := D
  obtain ⟨dfin, dval, d_low, d_high, -⟩ := downf
  dsimp only at dfin dval d_low d_high ⊢
  have dval' : binary64.value d = signOf s * (m : Rat) * pow2 (e + p - l2) := by
    rw [dval]
    congr 2
    omega
  obtain ⟨rfin, rval, -⟩ := mul_twoTo d l2 dfin d_low d_high s m (e + p - l2) hm53 dval' (by omega) (by omega)
  refine ⟨rfin, ?_⟩
  rw [rval, dval', hv, Rat.mul_assoc (signOf s * _), Rat.mul_assoc (signOf s * _), ← pow2_add, ← pow2_add]
  congr 2
  omega

/-- The sign and the fraction of bits, kept under the exponent field 1022 of 1/2. -/
theorem frexp_bits (s : Bool) (f r : Nat) (hf : f < 2048) (hr : r < 2 ^ 52) :
    ((signPart s + f * 2 ^ 52 + r) &&& (signMask ||| fractionMask)) ||| (1022 * 2 ^ 52) =
      signPart s + 1022 * 2 ^ 52 + r := by
  have b_eq : signPart s = 2 ^ 52 * (2 ^ 11 * (if s then 1 else 0)) := by
    cases s <;> simp [signPart]
  have y_eq : signPart s + f * 2 ^ 52 + r = 2 ^ 52 * (2 ^ 11 * (if s then 1 else 0) + f) + r := by
    rw [b_eq, Nat.mul_add, Nat.mul_comm f]
  have mask_eq : signMask ||| fractionMask = 2 ^ 52 * (2 ^ 11 * 1 + 0) + (2 ^ 52 - 1) := by
    unfold signMask fractionMask
    have h := or_split 52 (2 ^ 11) 0 0 (2 ^ 52 - 1) (by decide) (by decide)
    simp only [Nat.mul_zero, Nat.add_zero, Nat.or_zero, Nat.zero_or, Nat.zero_add] at h
    rw [show (2 : Nat) ^ 63 = 2 ^ 52 * 2 ^ 11 by decide, h]
  have low_eq : 1022 * 2 ^ 52 = 2 ^ 52 * 1022 + 0 := by rw [Nat.mul_comm]
  have hb : (if s then 1 else 0) < 2 := by cases s <;> decide
  rw [y_eq, mask_eq, and_split 52 _ _ r (2 ^ 52 - 1) hr (by decide),
    show r &&& (2 ^ 52 - 1) = r from (Nat.and_two_pow_sub_one_eq_mod r 52).trans (Nat.mod_eq_of_lt hr),
    and_split 11 _ 1 f 0 (by omega) (by decide), Nat.and_zero, Nat.add_zero, low_eq,
    or_split 52 _ 1022 r 0 hr (by decide), Nat.or_zero,
    show 2 ^ 11 * ((if s then 1 else 0) &&& 1) ||| 1022 = 2 ^ 11 * (if s then 1 else 0) + 1022 by
      cases s <;> decide]
  cases s <;> simp [signPart] <;> omega

/-- The fraction of bits lies below `2 ^ 52`. -/
theorem fraction_lt (y : Nat) : binary64.fraction y < 2 ^ 52 := by
  unfold Format.fraction
  rw [fractionBits]
  exact Nat.mod_lt y (Nat.two_pow_pos 52)

/-- The significand that `arith_frexp` reads from normal bits, with the power one above the exponent, gives back the
value. The significand is the fraction under the bit above it, at the power -53. -/
theorem frexp_normal (y : Nat) (hy : y < 2 ^ 64) (hfield : binary64.field y ≠ 0) (hfin : binary64.finite y = true) :
    binary64.finite ((y &&& (signMask ||| fractionMask)) ||| (1022 * 2 ^ 52)) = true ∧
      (y &&& (signMask ||| fractionMask)) ||| (1022 * 2 ^ 52) < 2 ^ 64 ∧
      binary64.value ((y &&& (signMask ||| fractionMask)) ||| (1022 * 2 ^ 52)) =
        signOf (binary64.sign y) * ((2 ^ 52 + binary64.fraction y : Nat) : Rat) * pow2 (-53) ∧
      binary64.value y =
        binary64.value ((y &&& (signMask ||| fractionMask)) ||| (1022 * 2 ^ 52)) * pow2 (exponent y + 1) := by
  have f_ne : binary64.field y ≠ 2047 := by
    unfold Format.finite at hfin
    rw [fieldMax] at hfin
    simpa using hfin
  rw [exponent_field]
  have hv := value_normal y hfield
  obtain ⟨hdec, hf, hr⟩ := decompose y hy
  generalize hs : binary64.sign y = s at hdec hv ⊢
  generalize hF : binary64.field y = f at hdec hf f_ne hfield hv ⊢
  generalize hR : binary64.fraction y = r at hdec hr hv ⊢
  rw [hdec, frexp_bits s f r hf hr]
  obtain ⟨sign_m, field_m, fraction_m⟩ := fields s 1022 r (by decide) hr
  have mval : binary64.value (signPart s + 1022 * 2 ^ 52 + r) =
      signOf s * ((2 ^ 52 + r : Nat) : Rat) * pow2 (-53) := by
    rw [value_normal _ (by rw [field_m]; decide), field_m, fraction_m, sign_m]
    rfl
  refine ⟨finite_of_field _ (by rw [field_m]; decide), by cases s <;> simp [signPart] <;> omega, mval, ?_⟩
  rw [← hdec, hv, mval, Rat.mul_assoc (signOf s * _), ← pow2_add]
  congr 2
  omega

/-- `frexp` of finite bits other than 0 gives finite bits of a significand from `2 ^ 52` to below `2 ^ 53` at the
power -53, with the sign of the value. Times two to the power that `frexp` gives, it is the value. -/
theorem frexp_value (v : Nat) (hv : v < 2 ^ 64) (hfin : binary64.finite v = true) (nz : binary64.value v ≠ 0) :
    ∃ n : Nat, 2 ^ 52 ≤ n ∧ n < 2 ^ 53 ∧ binary64.finite (frexp v).1 = true ∧ (frexp v).1 < 2 ^ 64 ∧
      binary64.value (frexp v).1 = signOf (binary64.sign v) * (n : Rat) * pow2 (-53) ∧
      binary64.value v = binary64.value (frexp v).1 * pow2 (frexp v).2 := by
  obtain ⟨zfin, zval, -⟩ := zero_facts false
  have zero_eq : Functions.zero = binary64.zero false := by decide
  have ez : Functions.eq v Functions.zero = false := by
    rw [Functions.eq, eq_finite v Functions.zero hfin (zero_eq ▸ zfin), zero_eq, zval]
    simp [nz]
  have fin : Functions.finite v = true := by rw [finite_field]; exact hfin
  unfold Functions.frexp
  simp only [ez, fin, Bool.not_true, Bool.or_false, Bool.false_eq_true, ↓reduceIte]
  by_cases sub : exponent v = -1023
  · -- a subnormal value: the product with `2 ^ 54` is normal, and its power comes back down by 54
    simp only [sub, ↓reduceIte]
    have field0 : binary64.field v = 0 := by rw [exponent_field] at sub; omega
    have hval := value_subnormal v field0
    have r_pos : 0 < binary64.fraction v := by
      refine Nat.pos_of_ne_zero (fun z => nz ?_)
      rw [hval, z]
      simp
    have r_lt : binary64.fraction v < 2 ^ 52 := fraction_lt v
    have log_lt : (binary64.fraction v).log2 < 52 := (Nat.log2_lt (by omega)).mpr r_lt
    obtain ⟨nfin, nval, nbound⟩ := mul_twoTo v 54 hfin (by decide) (by decide) (binary64.sign v)
      (binary64.fraction v) (-1074) (by omega) hval (by decide) (by omega)
    -- the product lies at or above `2 ^ -1020`, which no subnormal value reaches
    have nfield : binary64.field (mul v (twoTo 54)) ≠ 0 := by
      intro f0
      have small := value_subnormal (mul v (twoTo 54)) f0
      rw [nval, hval, Rat.mul_assoc (signOf _ * _), ← pow2_add] at small
      rw [Rat.mul_assoc, Rat.mul_assoc] at small
      have big : pow2 (-1020) ≤ ((binary64.fraction v : Nat) : Rat) * pow2 (-1074 + 54) := by
        have : (1 : Rat) ≤ ((binary64.fraction v : Nat) : Rat) := by
          have one_le := Rat.natCast_le_natCast.mpr r_pos
          simpa using one_le
        have := Rat.mul_le_mul_of_nonneg_right this (Rat.le_of_lt (pow2_pos (-1074 + 54)))
        rw [Rat.one_mul] at this
        exact this
      have tiny := below_pow (binary64.fraction (mul v (twoTo 54))) (-1074) (-1021)
        (by have := fraction_lt (mul v (twoTo 54)); omega)
        (by decide)
      have step : pow2 (-1021) ≤ pow2 (-1020) := pow2_le_pow2 (by decide)
      have M0 := Rat.mul_nonneg (Rat.natCast_nonneg (a := binary64.fraction (mul v (twoTo 54))))
        (Rat.le_of_lt (pow2_pos (-1074)))
      generalize ((binary64.fraction v : Nat) : Rat) * pow2 (-1074 + 54) = X at big small
      generalize ((binary64.fraction (mul v (twoTo 54)) : Nat) : Rat) * pow2 (-1074) = Y at tiny small M0
      generalize pow2 (-1020) = P at big step
      generalize pow2 (-1021) = Q at tiny step
      cases hs1 : binary64.sign v <;> cases hs2 : binary64.sign (mul v (twoTo 54)) <;>
        simp only [hs1, hs2, signOf, Bool.false_eq_true, ↓reduceIte] at small <;> grind
    obtain ⟨mfin, mbound, mval, back⟩ := frexp_normal (mul v (twoTo 54)) nbound nfield nfin
    have sign_n : binary64.sign (mul v (twoTo 54)) = binary64.sign v := by
      have pos : (0 : Rat) < pow2 54 := pow2_pos 54
      cases hs : binary64.sign v
      · have : 0 < binary64.value v := by
          rw [hval, hs]
          simp only [signOf, Bool.false_eq_true, ↓reduceIte, Rat.one_mul]
          exact Rat.mul_pos (Rat.natCast_lt_natCast.mpr r_pos) (pow2_pos _)
        exact sign_of_pos _ (by rw [nval]; exact Rat.mul_pos this pos)
      · have : binary64.value v < 0 := by
          rw [hval, hs]
          simp only [signOf, ↓reduceIte]
          have := Rat.mul_pos (Rat.natCast_lt_natCast.mpr r_pos) (pow2_pos (-1074))
          grind
        have neg := Rat.mul_lt_mul_of_pos_right this pos
        rw [Rat.zero_mul] at neg
        exact sign_of_neg _ (by rw [nval]; exact neg)
    refine ⟨2 ^ 52 + binary64.fraction (mul v (twoTo 54)), by omega,
      by have := fraction_lt (mul v (twoTo 54)); omega,
      mfin, mbound, by rw [mval, sign_n], ?_⟩
    have undo : binary64.value v = binary64.value (mul v (twoTo 54)) * pow2 (-54) := by
      rw [nval, Rat.mul_assoc, pow2_mul_neg, Rat.mul_one]
    rw [undo, back, Rat.mul_assoc, ← pow2_add]
    congr 2
  · -- a normal value: its own exponent field holds its power
    simp only [sub, ↓reduceIte]
    have nfield : binary64.field v ≠ 0 := by rw [exponent_field] at sub; omega
    obtain ⟨mfin, mbound, mval, back⟩ := frexp_normal v hv nfield hfin
    refine ⟨2 ^ 52 + binary64.fraction v, by omega,
      by have := fraction_lt v; omega,
      mfin, mbound, mval, ?_⟩
    rw [back]
    congr 2
    omega

end Arith.Scale
