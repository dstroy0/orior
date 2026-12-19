import Arith.Whole

/-!
# arith, the floor and the ceiling of a double

`arith_floor` takes the whole part toward 0, and steps it down by 1 where it lies above the value. `arith_ceil` steps
it up by 1 where it lies below. The step is a sum of doubles. The theorems here show it exact. A whole part that a
step changes lies between `-2 ^ 52` and `2 ^ 52`, and a double holds each integer there.

- `not_special`. Finite bits are neither a NaN nor an infinity.
- `lt_finite`. `<` of finite values compares the values.
- `add_exact`. A sum of finite values that a double holds is that sum.
- `one_facts`, `neg_facts`. The bits of 1, and the bits of a value with its sign turned over.
- `floor_value`, `ceil_value`. `floor` and `ceil` of finite bits give finite bits of the floor and the ceiling.
- `floor_bits`. `floor` of bits below `2 ^ 64` gives bits below `2 ^ 64`.
-/

namespace Arith.Floor

open Arith Arith.Exact Arith.Bits Arith.Whole Arith.Functions

theorem not_special (x : Nat) (h : binary64.finite x = true) :
    binary64.isNaN x = false ∧ binary64.isInf x = false := by
  unfold Format.finite at h
  unfold Format.isNaN Format.isInf
  constructor <;> simp_all

/-- `<` of two finite values compares the values. -/
theorem lt_finite (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true) :
    binary64.lt x y = decide (binary64.value x < binary64.value y) := by
  obtain ⟨xn, xi⟩ := not_special x hx
  obtain ⟨yn, yi⟩ := not_special y hy
  unfold Format.lt
  simp only [xn, yn, xi, yi, Bool.false_eq_true, or_self, ↓reduceIte]

/-- The sum of two finite values is the bits of that sum, where a double holds the sum and the sum is not 0. -/
theorem add_exact (x y : Nat) (hx : binary64.finite x = true) (hy : binary64.finite y = true)
    (negative : Bool) (m : Nat) (e : Int) (hm : 0 < m) (hm53 : m < 2 ^ 53) (he : -1074 ≤ e)
    (top : (m.log2 : Int) + e ≤ 1023)
    (hsum : binary64.value x + binary64.value y = signOf negative * (m : Rat) * pow2 e) :
    binary64.finite (binary64.add x y) = true ∧ binary64.sign (binary64.add x y) = negative ∧
      binary64.value (binary64.add x y) = signOf negative * (m : Rat) * pow2 e ∧ binary64.add x y < 2 ^ 64 := by
  obtain ⟨xn, xi⟩ := not_special x hx
  obtain ⟨yn, yi⟩ := not_special y hy
  have ne : signOf negative * (m : Rat) * pow2 e ≠ 0 := by
    have pos : 0 < (m : Rat) * pow2 e := Rat.mul_pos (Rat.natCast_lt_natCast.mpr hm) (pow2_pos e)
    cases negative <;> simp only [signOf, Bool.false_eq_true, ↓reduceIte] <;> grind
  unfold Format.add
  simp only [xn, yn, xi, yi, Bool.false_eq_true, or_self, and_self, ↓reduceIte, hsum, ne]
  exact round_exact negative m e hm hm53 he top

/-- The bits of 1: finite, of a clear sign, below `2 ^ 64`. -/
theorem one_facts : binary64.finite one = true ∧ binary64.sign one = false ∧ binary64.value one = 1 ∧
    one < 2 ^ 64 := by
  have h := round_exact false 1 0 (by decide) (by decide) (by decide) (by decide)
  have eq : signOf false * ((1 : Nat) : Rat) * pow2 0 = 1 := by simp [signOf, pow2_zero]
  rw [eq] at h
  exact h

/-- The bits of a finite value with the sign bit turned over hold the value with its sign turned over. -/
theorem neg_facts (y : Nat) (hy : y < 2 ^ 64) (hfin : binary64.finite y = true) :
    binary64.finite (binary64.neg y) = true ∧ binary64.sign (binary64.neg y) = !binary64.sign y ∧
      binary64.value (binary64.neg y) = -binary64.value y ∧ binary64.neg y < 2 ^ 64 := by
  have f_ne : binary64.field y ≠ 2047 := by
    unfold Format.finite at hfin
    rw [fieldMax] at hfin
    simpa using hfin
  obtain ⟨hdec, hf, hr⟩ := decompose y hy
  generalize hs : binary64.sign y = s at hdec
  generalize hF : binary64.field y = f at hdec hf f_ne
  generalize hR : binary64.fraction y = r at hdec hr
  subst hdec
  obtain ⟨sign_y, field_y, fraction_y⟩ := fields s f r hf hr
  have flip : binary64.neg (signPart s + f * 2 ^ 52 + r) = signPart (!s) + f * 2 ^ 52 + r := by
    unfold Format.neg
    rw [sign_y, signPlace]
    cases s <;> simp [signPart] <;> omega
  rw [flip]
  obtain ⟨sign_n, field_n, fraction_n⟩ := fields (!s) f r hf hr
  refine ⟨finite_of_field _ (by rw [field_n]; omega), by simp [sign_n], ?_,
    by cases s <;> simp [signPart] <;> omega⟩
  unfold Format.value Format.significand Format.scale
  rw [field_n, fraction_n, sign_n, field_y, fraction_y, sign_y]
  cases s <;> simp <;> grind

/-- The facts of the whole part toward 0 that the floor and the ceiling use. -/
theorem truncate_facts (v : Rat) (T : Int) (hT : T = if v < 0 then -((-v).floor) else v.floor) :
    ((v < T → v < 0 ∧ (T - 1 : Rat) ≤ v) ∧ (¬ v < T → (T : Rat) ≤ v ∧ v < T + 1)) ∧
      ((T < v → 0 < v ∧ v ≤ (T + 1 : Rat)) ∧ (¬ T < v → v ≤ (T : Rat) ∧ (T - 1 : Rat) < v)) := by
  have f1 := Rat.floor_le v
  have f2 := Rat.lt_floor_add_one v
  have g1 := Rat.floor_le (-v)
  have g2 := Rat.lt_floor_add_one (-v)
  rw [Rat.intCast_add, Rat.intCast_one] at f2 g2
  have z0 : v = 0 → v.floor = 0 := by
    intro h
    subst h
    exact Rat.floor_intCast 0
  by_cases neg : v < 0
  · rw [ite_eq_left neg] at hT
    subst hT
    rw [Rat.intCast_neg]
    refine ⟨⟨fun _ => ⟨neg, by grind⟩, fun h => ⟨by grind, by grind⟩⟩,
      ⟨fun h => by grind, fun _ => ⟨by grind, by grind⟩⟩⟩
  · rw [ite_eq_right neg] at hT
    subst hT
    have above : (v.floor : Rat) < v → 0 < v := by
      intro h
      refine Rat.not_le.mp (fun hle => ?_)
      have e : v = 0 := Rat.le_antisymm hle (Rat.not_lt.mp neg)
      rw [z0 e, e] at h
      exact Rat.lt_irrefl h
    refine ⟨⟨fun h => by grind, fun _ => ⟨f1, f2⟩⟩,
      ⟨fun h => ⟨above h, by grind⟩, fun h => ⟨by grind, by grind⟩⟩⟩

/-- An integer from 1 to `2 ^ 52` is a significand at the power 0, as `add_exact` takes it. -/
theorem integer_exact (n : Nat) (h1 : 0 < n) (h2 : n ≤ 2 ^ 52) :
    0 < n ∧ n < 2 ^ 53 ∧ -1074 ≤ (0 : Int) ∧ ((n.log2 : Nat) : Int) + 0 ≤ 1023 := by
  have L : n.log2 < 53 := (Nat.log2_lt (by omega)).mpr (by omega)
  omega

/-- `arith_floor` of finite bits gives finite bits that hold the floor of the value. -/
theorem floor_value (x : Nat) (hx : x < 2 ^ 64) (hfin : binary64.finite x = true) :
    binary64.finite (floor x) = true ∧ binary64.value (floor x) = (((binary64.value x).floor : Int) : Rat) := by
  obtain ⟨wfin, -, wval, wcase⟩ := whole_value x hx hfin
  obtain ⟨ofin, -, oval, obound⟩ := one_facts
  obtain ⟨nfin, -, nval, -⟩ := neg_facts one obound ofin
  have facts := truncate_facts (binary64.value x) (binary64.truncate x) rfl
  unfold Functions.floor Functions.sub Format.sub
  simp only [Functions.gt, Format.gt]
  simp only [lt_finite x (whole x) hfin wfin, wval]
  generalize binary64.value x = v at facts wcase ⊢
  generalize binary64.truncate x = T at facts wval wcase ⊢
  by_cases hlt : v < T
  · simp only [hlt, decide_true, ↓reduceIte]
    obtain ⟨vneg, low⟩ := facts.1.1 hlt
    have small : -pow2 52 < v := by
      rcases wcase with same | ⟨h, _⟩
      · rw [wval] at same
        grind
      · exact h
    have p52 : pow2 52 = (((2 ^ 52 : Nat) : Int) : Rat) := pow2_natCast 52
    rw [p52] at small
    have T_low : -(2 ^ 52 : Int) < T := by
      have := rat_lt_of_lt_of_le small (Rat.le_of_lt hlt)
      rw [← Rat.intCast_neg, Rat.intCast_lt_intCast] at this
      exact this
    have T_high : T ≤ 0 := by
      have : (T : Rat) < 1 := by grind
      rw [← Rat.intCast_one, Rat.intCast_lt_intCast] at this
      omega
    obtain ⟨n, hn⟩ : ∃ n : Nat, (n : Int) = 1 - T := ⟨(1 - T).toNat, by omega⟩
    obtain ⟨n1, n2, n3, n4⟩ := integer_exact n (by omega) (by omega)
    have hsum : (T : Rat) + binary64.value (binary64.neg one) = signOf true * (n : Rat) * pow2 0 := by
      rw [nval, oval, pow2_zero, ← Rat.intCast_natCast, hn, Rat.intCast_sub, Rat.intCast_one]
      simp only [signOf, ↓reduceIte]
      grind
    rw [← wval] at hsum
    obtain ⟨sfin, -, sval, -⟩ := add_exact (whole x) (binary64.neg one) wfin nfin true n 0 n1 n2 n3 n4 hsum
    refine ⟨sfin, ?_⟩
    rw [sval, floor_eq (z := T - 1) (by rw [Rat.intCast_sub, Rat.intCast_one]; exact low)
      (by rw [Int.sub_add_cancel]; exact hlt)]
    rw [Rat.intCast_sub, Rat.intCast_one, ← Rat.intCast_natCast, hn, Rat.intCast_sub, Rat.intCast_one, pow2_zero]
    simp only [signOf, ↓reduceIte]
    grind
  · simp only [hlt, decide_false, Bool.false_eq_true, ↓reduceIte]
    obtain ⟨low, high⟩ := facts.1.2 hlt
    refine ⟨wfin, ?_⟩
    rw [wval, floor_eq (z := T) low (by rw [Rat.intCast_add, Rat.intCast_one]; exact high)]

/-- `arith_floor` of finite bits below `2 ^ 64` gives bits below `2 ^ 64`. -/
theorem floor_bits (x : Nat) (hx : x < 2 ^ 64) (hfin : binary64.finite x = true) : floor x < 2 ^ 64 := by
  obtain ⟨wfin, -, wval, wcase⟩ := whole_value x hx hfin
  obtain ⟨ofin, -, oval, obound⟩ := one_facts
  obtain ⟨nfin, -, nval, -⟩ := neg_facts one obound ofin
  have wle : whole x < 2 ^ 64 := by
    unfold Functions.whole
    dsimp only
    split
    · exact hx
    · split
      · exact Nat.lt_of_le_of_lt Nat.and_le_left hx
      · exact Nat.lt_of_le_of_lt Nat.and_le_left hx
  have facts := truncate_facts (binary64.value x) (binary64.truncate x) rfl
  unfold Functions.floor Functions.sub Format.sub
  simp only [Functions.gt, Format.gt]
  simp only [lt_finite x (whole x) hfin wfin, wval]
  generalize binary64.value x = v at facts wcase ⊢
  generalize binary64.truncate x = T at facts wval wcase ⊢
  by_cases hlt : v < T
  · simp only [hlt, decide_true, ↓reduceIte]
    obtain ⟨vneg, low⟩ := facts.1.1 hlt
    have small : -pow2 52 < v := by
      rcases wcase with same | ⟨h, _⟩
      · rw [wval] at same
        grind
      · exact h
    have p52 : pow2 52 = (((2 ^ 52 : Nat) : Int) : Rat) := pow2_natCast 52
    rw [p52] at small
    have T_low : -(2 ^ 52 : Int) < T := by
      have := rat_lt_of_lt_of_le small (Rat.le_of_lt hlt)
      rw [← Rat.intCast_neg, Rat.intCast_lt_intCast] at this
      exact this
    have T_high : T ≤ 0 := by
      have : (T : Rat) < 1 := by grind
      rw [← Rat.intCast_one, Rat.intCast_lt_intCast] at this
      omega
    obtain ⟨n, hn⟩ : ∃ n : Nat, (n : Int) = 1 - T := ⟨(1 - T).toNat, by omega⟩
    obtain ⟨n1, n2, n3, n4⟩ := integer_exact n (by omega) (by omega)
    have hsum : (T : Rat) + binary64.value (binary64.neg one) = signOf true * (n : Rat) * pow2 0 := by
      rw [nval, oval, pow2_zero, ← Rat.intCast_natCast, hn, Rat.intCast_sub, Rat.intCast_one]
      simp only [signOf, ↓reduceIte]
      grind
    rw [← wval] at hsum
    exact (add_exact (whole x) (binary64.neg one) wfin nfin true n 0 n1 n2 n3 n4 hsum).2.2.2
  · simp only [hlt, decide_false, Bool.false_eq_true, ↓reduceIte]
    exact wle

/-- `arith_ceil` of finite bits gives finite bits that hold the ceiling of the value. -/
theorem ceil_value (x : Nat) (hx : x < 2 ^ 64) (hfin : binary64.finite x = true) :
    binary64.finite (ceil x) = true ∧ binary64.value (ceil x) = ((-((-binary64.value x).floor) : Int) : Rat) := by
  obtain ⟨wfin, -, wval, wcase⟩ := whole_value x hx hfin
  obtain ⟨ofin, -, oval, -⟩ := one_facts
  have facts := truncate_facts (binary64.value x) (binary64.truncate x) rfl
  unfold Functions.ceil Functions.add
  simp only [Functions.lt]
  simp only [lt_finite (whole x) x wfin hfin, wval]
  generalize binary64.value x = v at facts wcase ⊢
  generalize binary64.truncate x = T at facts wval wcase ⊢
  have neg_floor : ∀ z : Int, (z : Rat) - 1 < v → v ≤ (z : Rat) → -((-v).floor) = z := by
    intro z h1 h2
    have : (-v).floor = -z := floor_eq (by rw [Rat.intCast_neg]; grind)
      (by rw [Rat.intCast_add, Rat.intCast_neg, Rat.intCast_one]; grind)
    omega
  by_cases hlt : (T : Rat) < v
  · simp only [hlt, decide_true, ↓reduceIte]
    obtain ⟨vpos, high⟩ := facts.2.1 hlt
    have small : v < pow2 52 := by
      rcases wcase with same | ⟨_, h⟩
      · rw [wval] at same
        grind
      · exact h
    have p52 : pow2 52 = (((2 ^ 52 : Nat) : Int) : Rat) := pow2_natCast 52
    rw [p52] at small
    have T_high : T < 2 ^ 52 := by
      have := rat_lt_of_lt_of_le hlt (Rat.le_of_lt small)
      rw [Rat.intCast_lt_intCast] at this
      exact this
    have T_low : 0 ≤ T := by
      have : (-1 : Rat) < T := by grind
      rw [← Rat.intCast_one, ← Rat.intCast_neg, Rat.intCast_lt_intCast] at this
      omega
    obtain ⟨n, hn⟩ : ∃ n : Nat, (n : Int) = T + 1 := ⟨(T + 1).toNat, by omega⟩
    obtain ⟨n1, n2, n3, n4⟩ := integer_exact n (by omega) (by omega)
    have hsum : (T : Rat) + binary64.value one = signOf false * (n : Rat) * pow2 0 := by
      rw [oval, pow2_zero, ← Rat.intCast_natCast, hn, Rat.intCast_add, Rat.intCast_one]
      simp only [signOf, Bool.false_eq_true, ↓reduceIte]
      grind
    rw [← wval] at hsum
    obtain ⟨sfin, -, sval, -⟩ := add_exact (whole x) one wfin ofin false n 0 n1 n2 n3 n4 hsum
    refine ⟨sfin, ?_⟩
    rw [sval, neg_floor (T + 1) (by rw [Rat.intCast_add, Rat.intCast_one]; grind)
      (by rw [Rat.intCast_add, Rat.intCast_one]; exact high)]
    rw [← hn, Rat.intCast_natCast, pow2_zero]
    simp only [signOf, Bool.false_eq_true, ↓reduceIte]
    grind
  · simp only [hlt, decide_false, Bool.false_eq_true, ↓reduceIte]
    obtain ⟨high, low⟩ := facts.2.2 hlt
    refine ⟨wfin, ?_⟩
    rw [wval, neg_floor T low high]

end Arith.Floor
