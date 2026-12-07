import LuminanceCeiling.Helix

/-!
# The integer helix of `palette.c` and the model

Each function here states one function of `includes/window/palette.c` as C computes it. An `unsigned int` is a whole
number modulo 2^32, and an `unsigned long long` one modulo 2^64. Each sum, product and cast of the C source is a step
here, with its wrap. The theorems prove that, within the bounds that `palette.c` keeps, no step wraps. Thus each C
function gives the value of the model.

The bounds: a depth, an ink and a span are 2^16 at the most, as `palette_depth_of` and `palette_helix_place` keep
them. A helix has 2^16 rungs at the most, since a concern has `GUI_PALETTE_TOKENS` colors. A start is below the turn.

The theorems:

- `rise_refines`, `depth_refines` and `hue_refines`. `palette_helix_rise`, `palette_helix_depth` and
  `palette_helix_hue` give `rise`, `depth` and `hue`.
- `place_span`, `place_unit` and `place_ceiling`. The helix that `palette_helix_place` builds has a span with a unit
  for each step, and its last rung is at a depth of 1 at the most. The dimmest depth can be at most the ceiling, with
  a unit for each step from the ink to it. Then the last rung is under the ceiling. These are
  the hypotheses of `depth_strict` and `dark_strict`.

The model does not state the float steps of `palette.c`: the room, the shell, the reach and the colors. `Gamut` proves
the search of the reach over the steps that a float holds with no error.
-/

namespace LuminanceCeiling.Refinement

open LuminanceCeiling.Helix

/-- An `unsigned int`. -/
def u32 (x : Nat) : Nat := x % 2 ^ 32

/-- An `unsigned long long`. -/
def u64 (x : Nat) : Nat := x % 2 ^ 64

/-- `palette_helix_rise`: `ink + ((count > 1u) ? (unsigned int)(((unsigned long long)rung * span) / (count - 1u)) : 0u)`.
-/
def cRise (ink span count rung : Nat) : Nat :=
  u32 (ink + if count > 1 then u32 (u64 (u64 (rung * span) / u32 (count - 1))) else 0)

/-- `palette_helix_depth`: `(rise < ceiling) ? rise : ceiling`. -/
def cDepth (ink span count ceiling rung : Nat) : Nat :=
  if cRise ink span count rung < ceiling then cRise ink span count rung else ceiling

/-- `palette_helix_hue`: `(unsigned int)((start + ((unsigned long long)rung * PALETTE_GOLDEN)) % PALETTE_TURN)`. -/
def cHue (start rung : Nat) : Nat := u32 (u64 (u64 (start + u64 (rung * golden))) % turn)

/-- The ends and span of `palette_helix_place`: `least`, `wanted`, `span`, and the ink moved down where `ink + span`
passes a unit. The result is the ink and the span. -/
def cPlace (ink quiet rungs : Nat) : Nat × Nat :=
  let least := if rungs > 1 then u32 (rungs - 1) else 0
  let wanted := if quiet > ink then u32 (quiet - ink) else 0
  let span := if wanted > least then wanted else least
  (if u32 (ink + span) ≤ unit then ink else u32 (unit - span), span)

/-- A number under the modulus is its own residue. -/
theorem small (x m : Nat) (h : x < m) : x % m = x := Nat.mod_eq_of_lt h

/-- `palette_helix_rise` gives `rise`. -/
theorem rise_refines (ink span count rung : Nat) (hi : ink ≤ unit) (hs : span ≤ unit) (hc : count ≤ unit)
    (hr : rung < count) :
    cRise ink span count rung = rise ⟨ink, span, count, 0, 0⟩ rung := by
  unfold cRise rise u32 u64
  unfold unit at hi hs hc
  have hprod : rung * span ≤ 65536 * 65536 := Nat.mul_le_mul (by omega) hs
  rw [small (rung * span) _ (by omega)]
  by_cases h1 : count > 1
  · simp only [h1, ↓reduceIte]
    rw [small (count - 1) _ (by omega)]
    have hq : rung * span / (count - 1) ≤ span := by
      apply Nat.div_le_of_le_mul
      exact Nat.mul_le_mul_right span (by omega)
    rw [small (rung * span / (count - 1)) (2 ^ 64) (by omega),
      small (rung * span / (count - 1)) (2 ^ 32) (by omega)]
    exact small _ _ (by omega)
  · simp only [h1, ↓reduceIte]
    rw [show count - 1 = 0 by omega, Nat.div_zero]
    exact small _ _ (by omega)

/-- `palette_helix_depth` gives `depth`. -/
theorem depth_refines (ink span count ceiling rung : Nat) (hi : ink ≤ unit) (hs : span ≤ unit) (hc : count ≤ unit)
    (hr : rung < count) :
    cDepth ink span count ceiling rung = depth ⟨ink, span, count, 0, ceiling⟩ rung := by
  unfold cDepth depth
  rw [rise_refines ink span count rung hi hs hc hr]
  show (if rise ⟨ink, span, count, 0, 0⟩ rung < ceiling then rise ⟨ink, span, count, 0, 0⟩ rung else ceiling) =
    min (rise ⟨ink, span, count, 0, ceiling⟩ rung) ceiling
  have heq : rise ⟨ink, span, count, 0, ceiling⟩ rung = rise ⟨ink, span, count, 0, 0⟩ rung := rfl
  rw [heq, Nat.min_def]
  split <;> split <;> omega

/-- `palette_helix_hue` gives `hue`. -/
theorem hue_refines (start rung : Nat) (hs : start < turn) (hr : rung ≤ unit) :
    cHue start rung = hue ⟨0, 0, 0, start, 0⟩ rung := by
  unfold cHue hue u32 u64
  unfold turn unit golden at *
  have hprod : rung * 25033 ≤ 65536 * 25033 := Nat.mul_le_mul_right 25033 hr
  rw [small (rung * 25033) _ (by omega), small (start + rung * 25033) _ (by omega),
    small (start + rung * 25033) _ (by omega)]
  have := Nat.mod_lt (start + rung * 25033) (show 0 < 65536 by decide)
  exact small _ _ (by omega)

/-- The span that `palette_helix_place` builds holds a unit for each step. -/
theorem place_span (ink quiet rungs : Nat) (hr : rungs ≤ unit) :
    rungs - 1 ≤ (cPlace ink quiet rungs).2 := by
  unfold cPlace u32
  unfold unit at *
  simp only
  split <;> split <;> split <;> omega

/-- The last rung of that helix is at a depth of 1 at the most. -/
theorem place_unit (ink quiet rungs : Nat) (hi : ink ≤ unit) (hq : quiet ≤ unit) (hr : rungs ≤ unit) :
    (cPlace ink quiet rungs).1 + (cPlace ink quiet rungs).2 ≤ unit := by
  unfold cPlace u32
  unfold unit at *
  simp only
  split <;> split <;> split <;> split <;> omega

/-- Let the dimmest depth be at most the ceiling, with a unit for each step from the ink to it. Then the last rung of
that helix is under the ceiling. -/
theorem place_ceiling (ink quiet rungs ceiling : Nat) (hi : ink ≤ quiet) (hq : quiet ≤ ceiling)
    (hc : ceiling ≤ unit) (hr : rungs - 1 ≤ quiet - ink) :
    (cPlace ink quiet rungs).1 + (cPlace ink quiet rungs).2 ≤ ceiling := by
  unfold cPlace u32
  unfold unit at *
  simp only
  split <;> split <;> split <;> split <;> omega

/-- The terms of the dark helix of the C tokens meet each hypothesis, and `palette_helix_place` keeps them. -/
example : cPlace 35675 59954 14 = (35675, 24279) ∧ cPlace 25168 39238 14 = (25168, 14070) := by decide

/-- Where the dimmest depth is under the ink by less than a unit for each step, the span grows to a unit a step. The
last rung can then pass the ceiling: this is why `place_ceiling` needs its last hypothesis. -/
example : cPlace 60000 60005 14 = (60000, 13) ∧ 60000 + 13 > 60005 := by decide

end LuminanceCeiling.Refinement
