import LuminanceCeiling.Helix

/-!
# The hue weight as an upper bound of the CIECAM97C hue factor

CIECAM97C adds the Helmholtz-Kohlrausch lift to the lightness: `J_HK = J + (100 - J) (C / 300) |sin(h / 2 - 45°)|`.
The hue factor is `|sin(h / 2 - 45°)|`. The half-angle formula gives its square as `(1 - cos(h - 90°)) / 2`, and that
is `(1 - sin h) / 2`. A color with the opponent axes `a` and `b` and the chroma `c` has `sin h = b / c`. Thus the
square of the factor is `(c - b) / (2 c)`, and it has no angle.

A weight `w` in units of 2^-16 bounds the factor of that color where `w` squared is at the least the square of the
factor. With the denominators cleared, that is `unit² (c - b) ≤ 2 c w²`. `bounds` is that inequality.

The theorems:

- `unit_bounds`. A unit bounds the factor of every color. The proof uses only `a² + b² = c²` and `0 ≤ c`. Thus it
  holds in each space of opponent axes, CIECAM97, CIELAB and OKLab among them. It needs no map from the hue of OKLab to
  the hue of the term.
- `weight_bounds`. Thus the weight of `palette.c` bounds the factor at every hue of the helix and every color.
- `below_unit_fails`. No constant weight below a unit bounds the factor of every color. At `b = -c`, a hue of 270°,
  the factor is one.

The examples show that the hypotheses hold for a color, and that a weight of a half fails at 270°.
-/

namespace LuminanceCeiling.Weight

open LuminanceCeiling.Helix

/-- The weight `w` is at the least the hue factor of a color with the axis `b` and the chroma `c`. -/
def bounds (w b c : Int) : Prop := (65536 : Int) * 65536 * (c - b) ≤ 2 * c * (w * w)

/-- A square is never negative. -/
theorem square_nonneg (a : Int) : 0 ≤ a * a := by
  rcases Int.le_total 0 a with ha | ha
  · exact Int.mul_nonneg ha ha
  · have hn : 0 ≤ -a := by omega
    have := Int.mul_nonneg hn hn
    rwa [Int.neg_mul_neg] at this

/-- The axis `b` of a color is at the least the negative of its chroma. -/
theorem axis_within (a b c : Int) (hc : 0 ≤ c) (hp : a * a + b * b = c * c) : -b ≤ c := by
  apply Int.not_lt.mp
  intro hlt
  have hsq : c * c < (-b) * (-b) := Int.mul_self_lt_mul_self hc hlt
  rw [Int.neg_mul_neg] at hsq
  have ha : 0 ≤ a * a := square_nonneg a
  omega

/-- A unit bounds the hue factor of every color. -/
theorem unit_bounds (a b c : Int) (hc : 0 ≤ c) (hp : a * a + b * b = c * c) : bounds 65536 b c := by
  unfold bounds
  have hb := axis_within a b c hc hp
  have hle : c - b ≤ 2 * c := by omega
  have hscaled := Int.mul_le_mul_of_nonneg_left hle (show (0 : Int) ≤ 65536 * 65536 by decide)
  rw [Int.mul_comm (2 * c)]
  exact hscaled

/-- The weight of `palette.c` bounds the hue factor at every hue of a helix and every color. -/
theorem weight_bounds (h : Helix) (rung : Nat) (a b c : Int) (hc : 0 ≤ c) (hp : a * a + b * b = c * c) :
    bounds (weight (hue h rung) : Int) b c := by
  unfold weight unit
  exact unit_bounds a b c hc hp

/-- No constant weight below a unit bounds the hue factor of every color: it fails at `b = -c`. -/
theorem below_unit_fails (w c : Int) (hw : 0 ≤ w) (hlt : w < 65536) (hc : 0 < c) : ¬ bounds w (-c) c := by
  unfold bounds
  intro hb
  have hsq : w * w < 65536 * 65536 := Int.mul_self_lt_mul_self hw hlt
  have hpos : 0 < 2 * c := by omega
  have hmul : 2 * c * (w * w) < 2 * c * (65536 * 65536) := Int.mul_lt_mul_of_pos_left hsq hpos
  have heq : (65536 : Int) * 65536 * (c - -c) = 2 * c * (65536 * 65536) := by
    rw [Int.sub_neg, ← Int.two_mul, Int.mul_comm]
  omega

/-- The color `a = 3`, `b = 4`, `c = 5` meets the hypotheses, and a unit bounds its factor. -/
example : (3 : Int) * 3 + 4 * 4 = 5 * 5 ∧ bounds 65536 4 5 := by
  unfold bounds
  decide

/-- At a hue of 270°, `a = 0`, `b = -5` and `c = 5`, a weight of a half fails. -/
example : ¬ bounds 32768 (-5) 5 := by
  unfold bounds
  decide

end LuminanceCeiling.Weight
