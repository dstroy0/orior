import Arith.Format

/-!
# arith, the powers of two

`pow2 k` is two to an integer power over the rationals. The lemmas here give its sums, its order and its values at a
natural power. `floorLog2_bounds` shows that `floorLog2 q` is the largest whole power of two at or below `q`, for each
rational above 0.
-/

namespace Arith

theorem two_ne_zero : (2 : Rat) ≠ 0 := by decide

theorem rat_lt_of_lt_of_le {a b c : Rat} (h1 : a < b) (h2 : b ≤ c) : a < c :=
  Rat.not_le.mp (fun h3 => Rat.not_le.mpr h1 (Rat.le_trans h2 h3))

theorem rat_lt_of_le_of_lt {a b c : Rat} (h1 : a ≤ b) (h2 : b < c) : a < c :=
  Rat.not_le.mp (fun h3 => Rat.not_le.mpr h2 (Rat.le_trans h3 h1))

theorem pow2_add (a b : Int) : pow2 (a + b) = pow2 a * pow2 b := Rat.zpow_add two_ne_zero a b

theorem pow2_pos (k : Int) : 0 < pow2 k := Rat.zpow_pos (by decide)

theorem pow2_ne_zero (k : Int) : pow2 k ≠ 0 := Ne.symm (Rat.ne_of_lt (pow2_pos k))

theorem pow2_zero : pow2 0 = 1 := Rat.zpow_zero 2

theorem pow2_one : pow2 1 = 2 := Rat.zpow_one 2

theorem pow2_natCast (n : Nat) : pow2 (n : Int) = ((2 ^ n : Nat) : Rat) := by
  unfold pow2
  rw [Rat.zpow_natCast, Rat.natCast_pow]
  rfl

theorem pow2_succ (k : Int) : pow2 (k + 1) = pow2 k * 2 := by
  rw [pow2_add, pow2_one]

theorem pow2_mul_neg (k : Int) : pow2 k * pow2 (-k) = 1 := by
  rw [← pow2_add, Int.add_right_neg, pow2_zero]

theorem pow2_sub (a b : Int) : pow2 (a - b) = pow2 a * pow2 (-b) := by
  rw [Int.sub_eq_add_neg, pow2_add]

/-- A power at or above another is at least as large. -/
theorem pow2_le_pow2 {a b : Int} (h : a ≤ b) : pow2 a ≤ pow2 b := by
  obtain ⟨n, hn⟩ := Int.eq_ofNat_of_zero_le (Int.sub_nonneg_of_le h)
  have hb : b = a + n := by omega
  rw [hb, pow2_add, pow2_natCast]
  have one_le : (1 : Rat) ≤ ((2 ^ n : Nat) : Rat) := by
    rw [show (1 : Rat) = ((1 : Nat) : Rat) from rfl, Rat.natCast_le_natCast]
    exact Nat.one_le_two_pow
  have := Rat.mul_le_mul_of_nonneg_left one_le (Rat.le_of_lt (pow2_pos a))
  rwa [Rat.mul_one] at this

/-- A power above another is larger. -/
theorem pow2_lt_pow2 {a b : Int} (h : a < b) : pow2 a < pow2 b := by
  have step : pow2 a < pow2 (a + 1) := by
    rw [pow2_succ]
    have := Rat.mul_lt_mul_of_pos_left (show (1 : Rat) < 2 by decide) (pow2_pos a)
    rwa [Rat.mul_one] at this
  exact rat_lt_of_lt_of_le step (pow2_le_pow2 (by omega))

/-- The order of two powers is the order of their exponents. -/
theorem pow2_lt_iff {a b : Int} : pow2 a < pow2 b ↔ a < b := by
  constructor
  · intro h
    apply Classical.byContradiction
    intro hn
    exact Rat.not_le.mpr h (pow2_le_pow2 (Int.not_lt.mp hn))
  · exact pow2_lt_pow2

theorem pow2_le_iff {a b : Int} : pow2 a ≤ pow2 b ↔ a ≤ b := by
  constructor
  · intro h
    apply Classical.byContradiction
    intro hn
    exact Rat.not_lt.mpr h (pow2_lt_pow2 (Int.not_le.mp hn))
  · exact pow2_le_pow2

/-- A rational above 0 is its numerator over its denominator, each a natural number above 0. -/
theorem num_div_den_pos (q : Rat) (hq : 0 < q) :
    0 < q.num.toNat ∧ q = (q.num.toNat : Rat) / (q.den : Rat) := by
  have nonneg : 0 ≤ q.num := Rat.num_nonneg.mpr (Rat.le_of_lt hq)
  have nonzero : q.num ≠ 0 := fun h => Rat.ne_of_lt hq (Rat.num_eq_zero.mp h).symm
  refine ⟨by omega, ?_⟩
  have cast : ((q.num.toNat : Nat) : Rat) = (q.num : Rat) := by
    rw [← Rat.intCast_natCast, Int.toNat_of_nonneg nonneg]
  have whole := Rat.num_divInt_den q
  rw [Rat.divInt_eq_div] at whole
  rw [cast, ← Rat.intCast_natCast q.den]
  exact whole.symm

/-- Two powers of two bound a quotient of natural numbers by the powers that bound each. -/
theorem quotient_bounds (n d : Nat) (hn : 0 < n) (hd : 0 < d) :
    pow2 ((n.log2 : Int) - (d.log2 : Int) - 1) < (n : Rat) / (d : Rat) ∧
      (n : Rat) / (d : Rat) < pow2 ((n.log2 : Int) - (d.log2 : Int) + 1) := by
  have n_low : 2 ^ n.log2 ≤ n := Nat.log2_self_le (by omega)
  have n_high : n < 2 ^ (n.log2 + 1) := Nat.lt_log2_self
  have d_low : 2 ^ d.log2 ≤ d := Nat.log2_self_le (by omega)
  have d_high : d < 2 ^ (d.log2 + 1) := Nat.lt_log2_self
  have d_pos : (0 : Rat) < (d : Rat) := by
    rw [show (0 : Rat) = ((0 : Nat) : Rat) from rfl, Rat.natCast_lt_natCast]
    exact hd
  have cast_le {a b : Nat} (h : a ≤ b) : (a : Rat) ≤ (b : Rat) := Rat.natCast_le_natCast.mpr h
  have cast_lt {a b : Nat} (h : a < b) : (a : Rat) < (b : Rat) := Rat.natCast_lt_natCast.mpr h
  have ln := pow2_natCast n.log2
  have ln1 := pow2_natCast (n.log2 + 1)
  have ld := pow2_natCast d.log2
  have ld1 := pow2_natCast (d.log2 + 1)
  constructor
  · rw [Rat.lt_div_iff d_pos]
    -- 2^(ln - ld - 1) * d < 2^(ln - ld - 1) * 2^(ld + 1) = 2^ln ≤ n
    have split : pow2 ((n.log2 : Int) - (d.log2 : Int) - 1) * pow2 ((d.log2 + 1 : Nat) : Int) =
        pow2 (n.log2 : Int) := by
      rw [← pow2_add]
      congr 1
      omega
    have lower : pow2 ((n.log2 : Int) - (d.log2 : Int) - 1) * (d : Rat) <
        pow2 ((n.log2 : Int) - (d.log2 : Int) - 1) * pow2 ((d.log2 + 1 : Nat) : Int) := by
      apply Rat.mul_lt_mul_of_pos_left _ (pow2_pos _)
      rw [ld1]
      exact cast_lt d_high
    rw [split, ln] at lower
    exact rat_lt_of_lt_of_le lower (cast_le n_low)
  · rw [Rat.div_lt_iff d_pos]
    have split : pow2 ((n.log2 : Int) - (d.log2 : Int) + 1) * pow2 (d.log2 : Int) =
        pow2 ((n.log2 + 1 : Nat) : Int) := by
      rw [← pow2_add]
      congr 1
      omega
    have upper : pow2 ((n.log2 : Int) - (d.log2 : Int) + 1) * pow2 (d.log2 : Int) ≤
        pow2 ((n.log2 : Int) - (d.log2 : Int) + 1) * (d : Rat) := by
      apply Rat.mul_le_mul_of_nonneg_left _ (Rat.le_of_lt (pow2_pos _))
      rw [ld]
      exact cast_le d_low
    rw [split, ln1] at upper
    exact rat_lt_of_lt_of_le (cast_lt n_high) upper

/-- `floorLog2 q` is the largest whole power of two at or below `q`, for each rational above 0. -/
theorem floorLog2_bounds (q : Rat) (hq : 0 < q) :
    pow2 (floorLog2 q) ≤ q ∧ q < pow2 (floorLog2 q + 1) := by
  obtain ⟨num_pos, hq_eq⟩ := num_div_den_pos q hq
  have bounds := quotient_bounds q.num.toNat q.den num_pos q.den_pos
  rw [← hq_eq] at bounds
  unfold floorLog2
  simp only
  split
  · rename_i below
    refine ⟨Rat.le_of_lt ?_, ?_⟩
    · exact bounds.1
    · rw [Int.sub_add_cancel]
      exact below
  · rename_i above
    exact ⟨Rat.not_lt.mp above, bounds.2⟩

/-- The power of two that bounds a rational above 0 is unique. -/
theorem floorLog2_unique (q : Rat) (k : Int) (low : pow2 k ≤ q) (high : q < pow2 (k + 1)) :
    floorLog2 q = k := by
  have hq : 0 < q := rat_lt_of_lt_of_le (pow2_pos k) low
  have b := floorLog2_bounds q hq
  have one := pow2_lt_iff.mp (rat_lt_of_le_of_lt low b.2)
  have two := pow2_lt_iff.mp (rat_lt_of_le_of_lt b.1 high)
  omega

end Arith
