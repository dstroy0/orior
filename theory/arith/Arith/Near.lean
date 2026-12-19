import Arith.Exact

/-!
# arith, the rounding of a value that a double does not hold

`round` gives the double nearest a rational. Where a double holds the rational, `Exact.lean` shows that `round` gives
it back. This file covers each other rational: `round` gives a whole multiple of `2 ^ quantum`, at most half a step
from the rational. The step `2 ^ quantum` is the place of the last bit of a double at the size of the rational.

- `quantum`. The power of the last bit of a double at the size of a rational: 52 below its top bit, and -1074 at least.
- `magnitude`. A rational with its sign taken off.
- `roundMagnitude_near`. `roundMagnitude` gives a whole multiple `m` of `2 ^ quantum`, at most half a step from the
  rational, with its significand and its power in range.
- `round_near`. `round` of a rational other than 0, at most the greatest finite double in size, gives finite bits.
  Their value is the sign of the rational times that multiple.
-/

namespace Arith.Near

open Arith Arith.Exact

/-- The power of the last bit of a double at the size of `a`: 52 below the top bit of `a`, and -1074 at least. -/
def quantum (a : Rat) : Int := max (floorLog2 a - 52) (-1074)

/-- 2 to the power -1 is 1/2. -/
theorem half_eq : pow2 (-1) = 1 / 2 := by
  have h := pow2_mul_neg 1
  rw [pow2_one] at h
  grind

/-- The rational `q` with its sign taken off. -/
def magnitude (q : Rat) : Rat := if q < 0 then -q else q

/-- `roundMagnitude` of a rational `a` above 0 gives a whole multiple `m` of `2 ^ quantum a`, with `m` at most
`2 ^ 53`. The multiple lies at most half a step from `a`. The significand lies below `2 ^ 53` and is normal, or it is
at the power -1074. The power is the quantum, or one above it where the multiple carries to `2 ^ 53`. -/
theorem roundMagnitude_near (a : Rat) (ha : 0 < a) :
    ∃ m : Nat,
      (((binary64.roundMagnitude a).1 : Nat) : Rat) * pow2 (binary64.roundMagnitude a).2 =
        (m : Rat) * pow2 (quantum a) ∧
      m ≤ 2 ^ 53 ∧ (m : Rat) - 1 / 2 ≤ a * pow2 (-quantum a) ∧ a * pow2 (-quantum a) ≤ (m : Rat) + 1 / 2 ∧
      (binary64.roundMagnitude a).1 < 2 ^ 53 ∧ -1074 ≤ (binary64.roundMagnitude a).2 ∧
      (2 ^ 52 ≤ (binary64.roundMagnitude a).1 ∨ (binary64.roundMagnitude a).2 = -1074) ∧
      ((binary64.roundMagnitude a).2 = quantum a ∨
        ((binary64.roundMagnitude a).2 = quantum a + 1 ∧ m = 2 ^ 53)) := by
  obtain ⟨lo, hi⟩ := floorLog2_bounds a ha
  have e_ge : floorLog2 a - 52 ≤ quantum a := by unfold quantum; omega
  have e_low : -1074 ≤ quantum a := by unfold quantum; omega
  have e_cases : quantum a = floorLog2 a - 52 ∨ quantum a = -1074 := by unfold quantum; omega
  have s_pos : 0 < a * pow2 (-quantum a) := Rat.mul_pos ha (pow2_pos _)
  have s_lt : a * pow2 (-quantum a) < pow2 53 := by
    have step : a * pow2 (-quantum a) < pow2 (floorLog2 a + 1) * pow2 (-quantum a) :=
      Rat.mul_lt_mul_of_pos_right hi (pow2_pos _)
    rw [← pow2_add] at step
    exact rat_lt_of_lt_of_le step (pow2_le_pow2 (by omega))
  have s_ge : quantum a = floorLog2 a - 52 → pow2 52 ≤ a * pow2 (-quantum a) := by
    intro h
    have step : pow2 (floorLog2 a) * pow2 (-quantum a) ≤ a * pow2 (-quantum a) :=
      Rat.mul_le_mul_of_nonneg_right lo (Rat.le_of_lt (pow2_pos _))
    rw [← pow2_add, show floorLog2 a + -quantum a = 52 by omega] at step
    exact step
  have p53 : pow2 53 = (((2 ^ 53 : Nat) : Int) : Rat) := by
    rw [show (53 : Int) = ((53 : Nat) : Int) from rfl, pow2_natCast, Rat.intCast_natCast]
  have p52 : pow2 52 = (((2 ^ 52 : Nat) : Int) : Rat) := by
    rw [show (52 : Int) = ((52 : Nat) : Int) from rfl, pow2_natCast, Rat.intCast_natCast]
  unfold Format.roundMagnitude
  simp only [fractionBits, minScale, Nat.reduceAdd]
  rw [show max (floorLog2 a - ((52 : Nat) : Int)) (-1074) = quantum a from rfl]
  generalize a * pow2 (-quantum a) = s at s_pos s_lt s_ge ⊢
  have f_nonneg : 0 ≤ s.floor := Rat.le_floor_iff.mpr (by rw [Rat.intCast_ofNat]; exact Rat.le_of_lt s_pos)
  have f1 := Rat.floor_le s
  have f2 := Rat.lt_floor_add_one s
  rw [Rat.intCast_add, Rat.intCast_one] at f2
  have n_cast : ((s.floor.toNat : Nat) : Rat) = (s.floor : Rat) := by
    rw [← Rat.intCast_natCast, Int.toNat_of_nonneg f_nonneg]
  have n_lt : s.floor.toNat < 2 ^ 53 := by
    have : s.floor < ((2 ^ 53 : Nat) : Int) := Rat.intCast_lt_intCast.mp (rat_lt_of_le_of_lt f1 (p53 ▸ s_lt))
    omega
  have n_ge : quantum a = floorLog2 a - 52 → 2 ^ 52 ≤ s.floor.toNat := by
    intro h
    have : ((2 ^ 52 : Nat) : Int) ≤ s.floor := Rat.le_floor_iff.mpr (p52 ▸ s_ge h)
    omega
  rw [← n_cast] at f1 f2
  generalize s.floor.toNat = n at f1 f2 n_lt n_ge
  have two : (1 / 2 : Rat) + 1 / 2 = 1 := by grind
  have half := pow2_pos (-1)
  rw [half_eq] at half
  have one_cast : ((n + 1 : Nat) : Rat) = (n : Rat) + 1 := by rw [Rat.natCast_add]; rfl
  have carry_value : ((2 ^ 52 : Nat) : Rat) * pow2 (quantum a + 1) = ((2 ^ 53 : Nat) : Rat) * pow2 (quantum a) := by
    rw [pow2_succ, show ((2 ^ 53 : Nat) : Rat) = ((2 ^ 52 : Nat) : Rat) * 2 by
      rw [show (2 ^ 53 : Nat) = 2 ^ 52 * 2 from rfl, Rat.natCast_mul]; rfl]
    grind
  by_cases up : 1 / 2 < s - (n : Rat) ∨ (s - (n : Rat) = 1 / 2 ∧ n % 2 = 1)
  · rw [ite_eq_left up]
    have rest_ge : 1 / 2 ≤ s - (n : Rat) := by
      rcases up with h | h
      · exact Rat.le_of_lt h
      · rw [h.1]
        exact Rat.le_refl
    have m_le : n + 1 ≤ 2 ^ 53 := by omega
    by_cases carry : n + 1 = 2 ^ 53
    · rw [ite_eq_left carry]
      dsimp only
      refine ⟨n + 1, ?_, m_le, ?_, ?_, show 2 ^ 52 < 2 ^ 53 by decide, by omega, Or.inl (Nat.le_refl _),
        Or.inr ⟨rfl, carry⟩⟩
      · rw [carry]
        exact carry_value
      · rw [one_cast]
        generalize (1 / 2 : Rat) = h at two half rest_ge ⊢
        grind
      · rw [one_cast]
        generalize (1 / 2 : Rat) = h at two half f2 ⊢
        grind
    · rw [ite_eq_right carry]
      dsimp only
      refine ⟨n + 1, rfl, m_le, ?_, ?_, by omega, e_low, ?_, Or.inl rfl⟩
      · rw [one_cast]
        generalize (1 / 2 : Rat) = h at two half rest_ge ⊢
        grind
      · rw [one_cast]
        generalize (1 / 2 : Rat) = h at two half f2 ⊢
        grind
      · rcases e_cases with h | h
        · exact Or.inl (by have := n_ge h; omega)
        · exact Or.inr h
  · rw [ite_eq_right up]
    have rest_le : s - (n : Rat) ≤ 1 / 2 := by
      by_cases h : 1 / 2 < s - (n : Rat)
      · exact absurd (Or.inl h) up
      · exact Rat.not_lt.mp h
    have no_carry : n ≠ 2 ^ 53 := by omega
    rw [ite_eq_right no_carry]
    dsimp only
    refine ⟨n, rfl, by omega, ?_, ?_, n_lt, e_low, ?_, Or.inl rfl⟩
    · generalize (1 / 2 : Rat) = h at two half f1 ⊢
      grind
    · generalize (1 / 2 : Rat) = h at two half rest_le ⊢
      grind
    · rcases e_cases with h | h
      · exact Or.inl (n_ge h)
      · exact Or.inr h

/-- The greatest finite double: the significand `2 ^ 53 - 1` at the power 971. -/
def greatest : Rat := ((2 ^ 53 - 1 : Nat) : Rat) * pow2 971

/-- The greatest finite double lies below `2 ^ 1024`. -/
theorem greatest_lt : greatest < pow2 1024 := by
  unfold greatest
  have step : ((2 ^ 53 - 1 : Nat) : Rat) < pow2 53 := by
    rw [show (53 : Int) = ((53 : Nat) : Int) from rfl, pow2_natCast]
    exact Rat.natCast_lt_natCast.mpr (by decide)
  have := Rat.mul_lt_mul_of_pos_right step (pow2_pos 971)
  rw [← pow2_add] at this
  exact this

/-- The quantum of a rational above 0 and at most the greatest finite double is at most 971. -/
theorem quantum_le (a : Rat) (ha : 0 < a) (big : a ≤ greatest) : quantum a ≤ 971 := by
  obtain ⟨lo, -⟩ := floorLog2_bounds a ha
  have := pow2_lt_iff.mp (rat_lt_of_le_of_lt lo (rat_lt_of_le_of_lt big greatest_lt))
  unfold quantum
  omega

/-- The magnitude of a rational other than 0 lies above 0. -/
theorem magnitude_pos (q : Rat) (hq : q ≠ 0) : 0 < magnitude q := by
  unfold magnitude
  split
  · rename_i h
    grind
  · rename_i h
    exact Rat.lt_of_le_of_ne (Rat.not_lt.mp h) (Ne.symm hq)

/-- A rational is its sign times its magnitude. -/
theorem sign_magnitude (q : Rat) : q = signOf (decide (q < 0)) * magnitude q := by
  unfold magnitude signOf
  by_cases h : q < 0 <;> simp [h] <;> grind

/-- `round` of a rational `q` other than 0, at most the greatest finite double in size, gives finite bits below
`2 ^ 64`. Their value is the sign of `q` times a whole multiple `m` of `2 ^ quantum`, at most half a step from the
magnitude of `q`. -/
theorem round_near (q : Rat) (hq : q ≠ 0) (big : magnitude q ≤ greatest) :
    binary64.finite (binary64.round q) = true ∧ binary64.round q < 2 ^ 64 ∧
      ∃ m : Nat, binary64.value (binary64.round q) =
          signOf (decide (q < 0)) * (m : Rat) * pow2 (quantum (magnitude q)) ∧ m ≤ 2 ^ 53 ∧
        (m : Rat) - 1 / 2 ≤ magnitude q * pow2 (-quantum (magnitude q)) ∧
        magnitude q * pow2 (-quantum (magnitude q)) ≤ (m : Rat) + 1 / 2 := by
  have apos := magnitude_pos q hq
  obtain ⟨m, hval, hm, near1, near2, r53, rlow, rnormal, rcase⟩ := roundMagnitude_near (magnitude q) apos
  have qle := quantum_le (magnitude q) apos big
  have rhigh : (binary64.roundMagnitude (magnitude q)).2 ≤ 971 := by
    rcases rcase with h | ⟨h, hm2⟩
    · omega
    · by_cases top : quantum (magnitude q) = 971
      · exfalso
        have scaled_le : magnitude q * pow2 (-quantum (magnitude q)) ≤ ((2 ^ 53 - 1 : Nat) : Rat) := by
          have := Rat.mul_le_mul_of_nonneg_right big (Rat.le_of_lt (pow2_pos (-quantum (magnitude q))))
          unfold greatest at this
          rw [top, Rat.mul_assoc, ← pow2_add, show (971 : Int) + -971 = 0 from rfl, pow2_zero, Rat.mul_one] at this
          rw [top]
          exact this
        rw [hm2] at near1
        have gap : ((2 ^ 53 : Nat) : Rat) = ((2 ^ 53 - 1 : Nat) : Rat) + 1 := by
          rw [show (2 ^ 53 : Nat) = (2 ^ 53 - 1) + 1 from rfl, Rat.natCast_add]
          rfl
        rw [gap] at near1
        have two : (1 / 2 : Rat) + 1 / 2 = 1 := by grind
        have half := pow2_pos (-1)
        rw [half_eq] at half
        generalize (1 / 2 : Rat) = h at two half near1
        grind
      · omega
  obtain ⟨efin, -, eval, ebound⟩ := encode_value (decide (q < 0)) (binary64.roundMagnitude (magnitude q)).1
    (binary64.roundMagnitude (magnitude q)).2 r53 rlow rhigh rnormal
  have unfolded : binary64.round q =
      binary64.encode (decide (q < 0)) (binary64.roundMagnitude (magnitude q)).1
        (binary64.roundMagnitude (magnitude q)).2 := by
    unfold Format.round
    rw [ite_eq_right hq]
    rfl
  rw [unfolded]
  refine ⟨efin, ebound, m, ?_, hm, near1, near2⟩
  rw [eval, Rat.mul_assoc, hval, ← Rat.mul_assoc]

/-- `2 ^ 1023` lies at or below the greatest finite double. -/
theorem pow1023_le : pow2 1023 ≤ greatest := by
  unfold greatest
  have step : pow2 52 ≤ ((2 ^ 53 - 1 : Nat) : Rat) := by
    rw [show (52 : Int) = ((52 : Nat) : Int) from rfl, pow2_natCast]
    exact Rat.natCast_le_natCast.mpr (by decide)
  have := Rat.mul_le_mul_of_nonneg_right step (Rat.le_of_lt (pow2_pos 971))
  rw [← pow2_add] at this
  exact this

/-- The magnitude of a sign times a rational above 0 is that rational, and the sign is the sign of the product. -/
theorem magnitude_signed (s : Bool) (P : Rat) (hP : 0 < P) :
    magnitude (signOf s * P) = P ∧ decide (signOf s * P < 0) = s := by
  unfold magnitude signOf
  cases s
  · simp only [Bool.false_eq_true, ↓reduceIte, Rat.one_mul]
    have : ¬ P < 0 := Rat.not_lt.mpr (Rat.le_of_lt hP)
    simp [this]
  · simp only [↓reduceIte]
    have : -1 * P < 0 := by grind
    simp only [this, ↓reduceIte, decide_true, and_true]
    grind

/-- An integer is its sign times its size. -/
theorem int_signed (N : Int) : (N : Rat) = signOf (decide (N < 0)) * ((N.natAbs : Nat) : Rat) := by
  unfold signOf
  by_cases neg : N < 0
  · have hN : N = -((N.natAbs : Nat) : Int) := by omega
    simp only [neg, decide_true, ↓reduceIte]
    conv => lhs; rw [hN]
    rw [Rat.intCast_neg, Rat.intCast_natCast]
    grind
  · have hN : N = ((N.natAbs : Nat) : Int) := by omega
    simp only [neg, decide_false, Bool.false_eq_true, ↓reduceIte, Rat.one_mul]
    conv => lhs; rw [hN]
    rw [Rat.intCast_natCast]

/-- `round` of an integer `N` other than 0 at the power `e`, where the top bit of `N` lies at `52 + j`, gives finite
bits below `2 ^ 64`. Their value is `M * 2 ^ j` at the power `e`, with `M` at most `2 ^ 53` in size. `M * 2 ^ j`
lies at most `2 ^ j / 2` from `N`. -/
theorem rn_int (N : Int) (e : Int) (j : Nat) (hN : N ≠ 0) (hlog : N.natAbs.log2 = 52 + j) (he : -1074 ≤ e)
    (top : (52 + j : Int) + e ≤ 1022) :
    binary64.finite (binary64.round ((N : Rat) * pow2 e)) = true ∧ binary64.round ((N : Rat) * pow2 e) < 2 ^ 64 ∧
      ∃ M : Int, binary64.value (binary64.round ((N : Rat) * pow2 e)) = ((M * 2 ^ j : Int) : Rat) * pow2 e ∧
        M.natAbs ≤ 2 ^ 53 ∧ 2 ^ j * (2 * M) ≤ 2 * N + 2 ^ j ∧ 2 * N ≤ 2 ^ j * (2 * M) + 2 ^ j := by
  have A_pos : 0 < N.natAbs := by omega
  have P_pos : 0 < ((N.natAbs : Nat) : Rat) * pow2 e := Rat.mul_pos (Rat.natCast_lt_natCast.mpr A_pos) (pow2_pos e)
  have q_eq : (N : Rat) * pow2 e = signOf (decide (N < 0)) * (((N.natAbs : Nat) : Rat) * pow2 e) := by
    rw [int_signed N, Rat.mul_assoc]
  obtain ⟨hmag, hsign⟩ := magnitude_signed (decide (N < 0)) _ P_pos
  have q_ne : (N : Rat) * pow2 e ≠ 0 := by
    intro h
    rcases Rat.mul_eq_zero.mp h with h1 | h1
    · exact hN (by exact_mod_cast h1)
    · exact pow2_ne_zero e h1
  have hq : quantum (((N.natAbs : Nat) : Rat) * pow2 e) = (j : Int) + e := by
    unfold quantum
    rw [floorLog2_scaled N.natAbs e A_pos, hlog]
    omega
  have below : magnitude ((N : Rat) * pow2 e) ≤ greatest := by
    rw [q_eq, hmag]
    have high : ((N.natAbs : Nat) : Rat) < pow2 ((53 + j : Nat) : Int) := by
      rw [pow2_natCast]
      exact Rat.natCast_lt_natCast.mpr (by
        have h := @Nat.lt_log2_self N.natAbs
        rw [hlog, show 52 + j + 1 = 53 + j by omega] at h
        exact h)
    have := Rat.mul_lt_mul_of_pos_right high (pow2_pos e)
    rw [← pow2_add] at this
    exact Rat.le_of_lt (rat_lt_of_lt_of_le this
      (Rat.le_trans (pow2_le_pow2 (by omega)) pow1023_le))
  obtain ⟨rfin, rbound, m, rval, hm, near1, near2⟩ := round_near _ q_ne below
  refine ⟨rfin, rbound, if N < 0 then -(m : Int) else (m : Int), ?_, ?_, ?_⟩
  · rw [rval, q_eq, hsign, hmag, hq, pow2_add]
    rw [show pow2 (j : Int) = ((2 ^ j : Nat) : Rat) from pow2_natCast j]
    by_cases neg : N < 0
    · simp only [neg, decide_true, signOf, ↓reduceIte]
      rw [Rat.intCast_mul, Rat.intCast_neg, Rat.intCast_natCast, Rat.intCast_pow, Rat.natCast_pow]
      grind
    · simp only [neg, decide_false, signOf, Bool.false_eq_true, ↓reduceIte]
      rw [Rat.intCast_mul, Rat.intCast_natCast, Rat.intCast_pow, Rat.natCast_pow]
      grind
  · split <;> omega
  · rw [q_eq, hmag, hq] at near1 near2
    have scale : ((N.natAbs : Nat) : Rat) * pow2 e * pow2 (-((j : Int) + e)) * pow2 (j : Int) =
        ((N.natAbs : Nat) : Rat) := by
      rw [Rat.mul_assoc, Rat.mul_assoc, ← pow2_add, ← pow2_add,
        show e + (-((j : Int) + e) + (j : Int)) = 0 by omega,
        pow2_zero, Rat.mul_one]
    have P := pow2_pos (j : Int)
    have up := Rat.mul_le_mul_of_nonneg_right near1 (Rat.le_of_lt P)
    have dn := Rat.mul_le_mul_of_nonneg_right near2 (Rat.le_of_lt P)
    rw [scale] at up dn
    rw [show pow2 (j : Int) = ((2 ^ j : Nat) : Rat) from pow2_natCast j, Rat.natCast_pow] at up dn P
    have up' : ((2 * (m * 2 ^ j) : Nat) : Rat) ≤ ((2 * N.natAbs + 2 ^ j : Nat) : Rat) := by
      simp only [Rat.natCast_mul, Rat.natCast_add, Rat.natCast_pow]
      have two : (1 / 2 : Rat) + 1 / 2 = 1 := by grind
      generalize ((2 : Nat) : Rat) ^ j = Q at up P ⊢
      have hQ : 1 / 2 * Q + 1 / 2 * Q = Q := by rw [← Rat.add_mul, two, Rat.one_mul]
      generalize (1 / 2 : Rat) = h at two up hQ
      have e2 : ((2 : Nat) : Rat) = 2 := rfl
      rw [e2]
      grind
    have dn' : ((2 * N.natAbs : Nat) : Rat) ≤ ((2 * (m * 2 ^ j) + 2 ^ j : Nat) : Rat) := by
      simp only [Rat.natCast_mul, Rat.natCast_add, Rat.natCast_pow]
      have two : (1 / 2 : Rat) + 1 / 2 = 1 := by grind
      generalize ((2 : Nat) : Rat) ^ j = Q at dn P ⊢
      have hQ : 1 / 2 * Q + 1 / 2 * Q = Q := by rw [← Rat.add_mul, two, Rat.one_mul]
      generalize (1 / 2 : Rat) = h at two dn hQ
      have e2 : ((2 : Nat) : Rat) = 2 := rfl
      rw [e2]
      grind
    have u := Rat.natCast_le_natCast.mp up'
    have d := Rat.natCast_le_natCast.mp dn'
    have cast_pow : ((2 ^ j : Nat) : Int) = (2 : Int) ^ j := by simp
    generalize hK : 2 ^ j = K at u d cast_pow
    rw [← cast_pow]
    have mK : ((m * K : Nat) : Int) = (m : Int) * (K : Int) := by simp
    by_cases neg : N < 0
    · simp only [neg, ↓reduceIte]
      have : ((K : Nat) : Int) * (2 * -(m : Int)) = -(2 * ((m * K : Nat) : Int)) := by rw [mK]; grind
      rw [this]
      omega
    · simp only [neg, ↓reduceIte]
      have : ((K : Nat) : Int) * (2 * (m : Int)) = 2 * ((m * K : Nat) : Int) := by rw [mK]; grind
      rw [this]
      omega

end Arith.Near
