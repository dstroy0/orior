import Arith.Near
import Arith.Round

/-!
# arith, the split of Veltkamp

`arith_split` takes `scaled` as the product of the value and `2 ^ 27 + 1`. The high part is `scaled` less the
difference of `scaled` and the value. The low part is the value less the high part. The theorems here show the two
parts exact. The high part is a whole multiple of `2 ^ 27` at the power of the value, at most `2 ^ 26` such steps.
The low part is at most `2 ^ 26` in size at that power, and the two parts sum to the value.

- `add_round`, `mul_round`, `sub_round`. The value of a sum, a product and a difference of finite bits is the value
  of `round` of the exact result. The bits are finite where `round` gives finite bits.
- `log2_eq`. The top bit of a number between two powers of two.
- `exact_int`. `round` of an integer below `2 ^ 53` in size at a power from -1074 is that value.
- `split_value`. The split of finite bits whose value is a normal significand `X` at a power `e` from -1074 to 940.
-/

namespace Arith.Split

open Arith Arith.Exact Arith.Floor Arith.Round Arith.Near Arith.Functions

/-- The value of the sum of two finite values is the value of `round` of the exact sum. Where `round` gives finite
bits below `2 ^ 64`, the sum does too. -/
theorem add_round (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true) :
    binary64.value (binary64.add x y) = binary64.value (binary64.round (binary64.value x + binary64.value y)) ∧
      (binary64.finite (binary64.round (binary64.value x + binary64.value y)) = true →
        binary64.round (binary64.value x + binary64.value y) < 2 ^ 64 →
        binary64.finite (binary64.add x y) = true ∧ binary64.add x y < 2 ^ 64) := by
  obtain ⟨xn, xi⟩ := not_special x hx
  obtain ⟨yn, yi⟩ := not_special y hy
  unfold Format.add
  simp only [xn, yn, xi, yi, Bool.false_eq_true, or_self, and_self, ↓reduceIte]
  by_cases z : binary64.value x + binary64.value y = 0
  · simp only [z, ↓reduceIte]
    have r0 : binary64.round 0 = binary64.zero false := by
      unfold Format.round
      simp
    rw [r0]
    obtain ⟨zf, zv, zb⟩ := zero_facts (binary64.sign x && binary64.sign y)
    obtain ⟨-, zv', -⟩ := zero_facts false
    exact ⟨by rw [zv, zv'], fun _ _ => ⟨zf, zb⟩⟩
  · simp only [z, ↓reduceIte]
    exact ⟨trivial, fun f b => ⟨f, b⟩⟩

/-- The value of the product of two finite values is the value of `round` of the exact product. Where `round` gives
finite bits below `2 ^ 64`, the product does too. -/
theorem mul_round (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true) :
    binary64.value (binary64.mul x y) = binary64.value (binary64.round (binary64.value x * binary64.value y)) ∧
      (binary64.finite (binary64.round (binary64.value x * binary64.value y)) = true →
        binary64.round (binary64.value x * binary64.value y) < 2 ^ 64 →
        binary64.finite (binary64.mul x y) = true ∧ binary64.mul x y < 2 ^ 64) := by
  obtain ⟨xn, xi⟩ := not_special x hx
  obtain ⟨yn, yi⟩ := not_special y hy
  unfold Format.mul
  simp only [xn, yn, xi, yi, Bool.false_eq_true, or_self, false_and, and_false, ↓reduceIte]
  by_cases z : binary64.value x * binary64.value y = 0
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

/-- The value of the difference of two finite values is the value of `round` of the exact difference. Where `round`
gives finite bits below `2 ^ 64`, the difference does too. -/
theorem sub_round (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true) (hy64 : y < 2 ^ 64) :
    binary64.value (binary64.sub x y) = binary64.value (binary64.round (binary64.value x - binary64.value y)) ∧
      (binary64.finite (binary64.round (binary64.value x - binary64.value y)) = true →
        binary64.round (binary64.value x - binary64.value y) < 2 ^ 64 →
        binary64.finite (binary64.sub x y) = true ∧ binary64.sub x y < 2 ^ 64) := by
  obtain ⟨nfin, -, nval, -⟩ := neg_facts y hy64 hy
  unfold Format.sub
  have d : binary64.value x - binary64.value y = binary64.value x + binary64.value (binary64.neg y) := by
    rw [nval, Rat.sub_eq_add_neg]
  rw [d]
  exact add_round x (binary64.neg y) hx nfin

/-- A number from `2 ^ k` to below `2 ^ (k + 1)` has its top bit at `k`. -/
theorem log2_eq (n k : Nat) (lo : 2 ^ k ≤ n) (hi : n < 2 ^ (k + 1)) : n.log2 = k := by
  have ne : n ≠ 0 := by have := Nat.two_pow_pos k; omega
  have a := (Nat.le_log2 ne).mpr lo
  have b := (Nat.log2_lt ne).mpr hi
  omega

/-- `round` of an integer below `2 ^ 53` in size, at a power from -1074 to 970, gives finite bits below `2 ^ 64`
that hold that value. -/
theorem exact_int (N : Int) (e : Int) (hN : N.natAbs < 2 ^ 53) (he : -1074 ≤ e) (top : e ≤ 970) :
    binary64.finite (binary64.round ((N : Rat) * pow2 e)) = true ∧
      binary64.round ((N : Rat) * pow2 e) < 2 ^ 64 ∧
      binary64.value (binary64.round ((N : Rat) * pow2 e)) = (N : Rat) * pow2 e := by
  by_cases z : N = 0
  · have r0 : binary64.round ((N : Rat) * pow2 e) = binary64.zero false := by
      unfold Format.round
      simp [z]
    rw [r0]
    obtain ⟨zf, zv, zb⟩ := zero_facts false
    refine ⟨zf, zb, ?_⟩
    rw [zv, z]
    simp
  · have L : N.natAbs.log2 < 53 := (Nat.log2_lt (by omega)).mpr hN
    have q : (N : Rat) * pow2 e = signOf (decide (N < 0)) * ((N.natAbs : Nat) : Rat) * pow2 e := by
      rw [int_signed N]
    rw [q]
    obtain ⟨f, -, v, b⟩ := round_exact (decide (N < 0)) N.natAbs e (by omega) hN he (by omega)
    exact ⟨f, b, v⟩

/-- The bits of `2 ^ 27 + 1`: finite, of that value, below `2 ^ 64`. -/
theorem veltkamp_facts : binary64.finite (lit 134217729) = true ∧ binary64.value (lit 134217729) = 134217729 ∧
    lit 134217729 < 2 ^ 64 := by
  have h := round_exact false 134217729 0 (by decide) (by decide) (by decide) (by decide)
  have eq : signOf false * ((134217729 : Nat) : Rat) * pow2 0 = 134217729 := by simp [signOf, pow2_zero]
  rw [eq] at h
  exact ⟨h.1, h.2.2.1, h.2.2.2⟩

/-- The split of finite bits whose value is an integer `X` at the power `e`, with `X` a normal significand in size and
`e` from -1074 to 940. The high part is `T` steps of `2 ^ 27` at that power, and the low part `W` at that power. Each
is at most `2 ^ 26` in size, and `T * 2 ^ 27 + W` is `X`. Each part is finite bits below `2 ^ 64`. -/
theorem split_value (v : Nat) (hv : v < 2 ^ 64) (fin : binary64.finite v = true) (X e : Int)
    (hX : binary64.value v = (X : Rat) * pow2 e) (lowX : 2 ^ 52 ≤ X.natAbs) (highX : X.natAbs < 2 ^ 53)
    (he : -1074 ≤ e) (he2 : e ≤ 940) :
    ∃ T W : Int, binary64.value (split v).1 = (T : Rat) * pow2 (e + 27) ∧
      binary64.value (split v).2 = (W : Rat) * pow2 e ∧ T * 2 ^ 27 + W = X ∧ T.natAbs ≤ 2 ^ 26 ∧
      W.natAbs ≤ 2 ^ 26 ∧ binary64.finite (split v).1 = true ∧ (split v).1 < 2 ^ 64 ∧
      binary64.finite (split v).2 = true ∧ (split v).2 < 2 ^ 64 := by
  obtain ⟨cfin, cval, cb⟩ := veltkamp_facts
  unfold Functions.split Functions.sub Functions.mul
  dsimp only
  generalize hγ : binary64.mul v (lit 134217729) = γ
  -- the product with `2 ^ 27 + 1`
  have q1 : binary64.value v * binary64.value (lit 134217729) = ((X * 134217729 : Int) : Rat) * pow2 e := by
    rw [hX, cval, Rat.intCast_mul, Rat.intCast_ofNat]
    grind
  obtain ⟨γval, γfin_of⟩ := mul_round v (lit 134217729) fin cfin
  rw [q1, hγ] at γval γfin_of
  have hN1 : (X * 134217729).natAbs = X.natAbs * 134217729 := by rw [Int.natAbs_mul]; rfl
  obtain ⟨G, gfin, gb, gval, g, hg, gcase⟩ : ∃ G : Int,
      binary64.finite (binary64.round (((X * 134217729 : Int) : Rat) * pow2 e)) = true ∧
      binary64.round (((X * 134217729 : Int) : Rat) * pow2 e) < 2 ^ 64 ∧
      binary64.value (binary64.round (((X * 134217729 : Int) : Rat) * pow2 e)) = (G : Rat) * pow2 e ∧
      ∃ g : Int, G = g * 2 ^ 27 ∧
        ((2 * G ≤ 2 * (X * 134217729) + 2 ^ 27 ∧ 2 * (X * 134217729) ≤ 2 * G + 2 ^ 27) ∨
          (2 ^ 80 ≤ X.natAbs * 134217729 ∧ 2 * G ≤ 2 * (X * 134217729) + 2 ^ 28 ∧
            2 * (X * 134217729) ≤ 2 * G + 2 ^ 28)) := by
    by_cases h80 : X.natAbs * 134217729 < 2 ^ 80
    · have lg : (X * 134217729).natAbs.log2 = 52 + 27 := by
        rw [hN1]
        exact log2_eq _ _ (by omega) (by omega)
      obtain ⟨f, b, M, val, -, i1, i2⟩ := rn_int (X * 134217729) e 27 (by omega) lg he (by omega)
      exact ⟨M * 2 ^ 27, f, b, val, M, rfl, Or.inl ⟨by omega, by omega⟩⟩
    · have lg : (X * 134217729).natAbs.log2 = 52 + 28 := by
        rw [hN1]
        exact log2_eq _ _ (by omega) (by omega)
      obtain ⟨f, b, M, val, -, i1, i2⟩ := rn_int (X * 134217729) e 28 (by omega) lg he (by omega)
      exact ⟨M * 2 ^ 28, f, b, val, 2 * M, by omega, Or.inr ⟨by omega, by omega, by omega⟩⟩
  rw [gval] at γval
  obtain ⟨γfin, γb⟩ := γfin_of gfin gb
  -- the difference of the product and the value
  generalize hσ : binary64.sub γ v = σ
  obtain ⟨σval, σfin_of⟩ := sub_round γ v γfin fin hv
  have q2 : binary64.value γ - binary64.value v = ((G - X : Int) : Rat) * pow2 e := by
    rw [γval, hX, Rat.intCast_sub]
    grind
  rw [q2, hσ] at σval σfin_of
  obtain ⟨D, dfin, db, dval, d, hd, dnear⟩ : ∃ D : Int,
      binary64.finite (binary64.round (((G - X : Int) : Rat) * pow2 e)) = true ∧
      binary64.round (((G - X : Int) : Rat) * pow2 e) < 2 ^ 64 ∧
      binary64.value (binary64.round (((G - X : Int) : Rat) * pow2 e)) = (D : Rat) * pow2 e ∧
      ∃ d : Int, D = d * 2 ^ 27 ∧ 2 * D ≤ 2 * (G - X) + 2 ^ 27 ∧ 2 * (G - X) ≤ 2 * D + 2 ^ 27 := by
    have g_far : (0 < X → X + 2 ^ 25 ≤ g) ∧ (X < 0 → g ≤ X - 2 ^ 25) := by
      constructor <;> intro <;> omega
    have lo79 : 2 ^ 79 ≤ (G - X).natAbs := by omega
    have hi80 : (G - X).natAbs ≤ 2 ^ 80 := by omega
    by_cases h80 : (G - X).natAbs < 2 ^ 80
    · have lg : (G - X).natAbs.log2 = 52 + 27 := log2_eq _ _ lo79 h80
      obtain ⟨f, b, M, val, -, i1, i2⟩ := rn_int (G - X) e 27 (by omega) lg he (by omega)
      exact ⟨M * 2 ^ 27, f, b, val, M, rfl, by omega, by omega⟩
    · have lg : (G - X).natAbs.log2 = 52 + 28 := log2_eq _ _ (by omega) (by omega)
      obtain ⟨f, b, M, val, -, i1, i2⟩ := rn_int (G - X) e 28 (by omega) lg he (by omega)
      exact ⟨M * 2 ^ 28, f, b, val, 2 * M, by omega, by omega, by omega⟩
  rw [dval] at σval
  obtain ⟨σfin, σb⟩ := σfin_of dfin db
  -- the high part: the product less the difference, exact
  have p27 : pow2 27 = ((2 ^ 27 : Int) : Rat) := by
    rw [show (27 : Int) = ((27 : Nat) : Int) from rfl, pow2_natCast]
    rfl
  have T_eq : G - D = (g - d) * 2 ^ 27 := by omega
  have T_near : 2 * ((g - d) * 2 ^ 27 - X) ≤ 2 ^ 27 ∧ -(2 ^ 27) ≤ 2 * ((g - d) * 2 ^ 27 - X) := by omega
  have T_size : (g - d).natAbs ≤ 2 ^ 26 := by omega
  obtain ⟨hval, hfin_of⟩ := sub_round γ σ γfin σfin σb
  have q3 : binary64.value γ - binary64.value σ = ((g - d : Int) : Rat) * pow2 (e + 27) := by
    rw [γval, σval, hg, hd, pow2_add, p27]
    simp only [Rat.intCast_sub, Rat.intCast_mul]
    grind
  rw [q3] at hval hfin_of
  obtain ⟨tfin, tb, tval⟩ := exact_int (g - d) (e + 27) (by omega) (by omega) (by omega)
  rw [tval] at hval
  obtain ⟨hfin, hb⟩ := hfin_of tfin tb
  -- the low part: the value less the high part, exact
  obtain ⟨lval, lfin_of⟩ := sub_round v (binary64.sub γ σ) fin hfin hb
  have q4 : binary64.value v - binary64.value (binary64.sub γ σ) = ((X - (g - d) * 2 ^ 27 : Int) : Rat) * pow2 e := by
    rw [hX, hval, pow2_add, p27]
    simp only [Rat.intCast_sub, Rat.intCast_mul]
    grind
  rw [q4] at lval lfin_of
  obtain ⟨wfin, wb, wval⟩ := exact_int (X - (g - d) * 2 ^ 27) e (by omega) he (by omega)
  rw [wval] at lval
  obtain ⟨lfin, lb⟩ := lfin_of wfin wb
  exact ⟨g - d, X - (g - d) * 2 ^ 27, hval, lval, by omega, T_size, by omega, hfin, hb, lfin, lb⟩

end Arith.Split
