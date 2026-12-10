import LuminanceCeiling.Helix

/-!
# The light scheme as the inverse of the dark scheme

WCAG 2 measures the contrast of two colors as `(Y₁ + 0.05) / (Y₂ + 0.05)`, the lighter over the darker. Write `u` for
the luminance of a color and 0.05, in whole units. A color `u` of the dark scheme sits over the dark ground `gd`, and
its contrast is `u / gd`. Its color `v` in the light scheme sits under the light ground `gl`, and its contrast is
`gl / v`. The two contrasts are equal where `u * v = gd * gl`. `kept` is that relation.

The theorems:

- `kept_ground`. The dark ground goes to the light ground.
- `kept_symm`. The relation reads both ways. Thus the map from the light scheme back to the dark scheme is the same
  map. The light scheme is the inverse of the dark scheme.
- `kept_unique` and `kept_injective`. Each color has one color in the other scheme, and two colors never share one.
  Thus the map is a bijection between the colors it holds.
- `kept_reverses` and `kept_contrast`. A lighter dark color goes to a darker light color, and its contrast with its
  own ground stays the larger. Thus the ladder of contrast is the same in each scheme.
- `ladder_inverse`. On the helix, the depths of the light scheme rise with the rank of a color, and those of the dark
  scheme fall with it. The order of the ranks is the same.
- `depth_ceiling_monotone`, `room_ceiling_monotone`, `radius_ceiling_monotone` and `effective_ceiling_monotone`. A
  preset raises or lowers the ceiling. A higher ceiling never makes a rung less deep, never gives it less room or a
  smaller radius, and never makes it look less bright.

Each hypothesis holds for the colors of `palette.c`. The examples at the end show it, with the grounds and the helices
of the C plugin's tokens. Thus no theorem here holds because its hypotheses are false.

The examples also show that the ceiling does not hold by a zero chroma. Each light rung and each dark rung below the
cap has a positive radius. The strongest dark rung is at the cap, and it has a radius of zero: it is a gray.
-/

namespace LuminanceCeiling.Inversion

open LuminanceCeiling.Helix

/-- The color `u` of the dark scheme over the ground `gd`, and the color `v` of the light scheme under the ground `gl`,
have one contrast. -/
def kept (gd gl u v : Nat) : Prop := u * v = gd * gl

/-- The dark ground goes to the light ground. -/
theorem kept_ground (gd gl : Nat) : kept gd gl gd gl := rfl

/-- The relation reads both ways. -/
theorem kept_symm (gd gl u v : Nat) (hk : kept gd gl u v) : kept gd gl v u := by
  unfold kept at *
  rw [Nat.mul_comm]
  exact hk

/-- A color of the dark scheme has one color in the light scheme. -/
theorem kept_unique (gd gl u v w : Nat) (hu : 0 < u) (hv : kept gd gl u v) (hw : kept gd gl u w) : v = w := by
  unfold kept at hv hw
  exact Nat.eq_of_mul_eq_mul_left hu (hv.trans hw.symm)

/-- Two colors of the dark scheme never share a color of the light scheme. -/
theorem kept_injective (gd gl u u' v : Nat) (hv : 0 < v) (hu : kept gd gl u v) (hu' : kept gd gl u' v) : u = u' := by
  unfold kept at hu hu'
  exact Nat.eq_of_mul_eq_mul_right hv (hu.trans hu'.symm)

/-- A lighter color of the dark scheme goes to a darker color of the light scheme. -/
theorem kept_reverses (gd gl u₁ u₂ v₁ v₂ : Nat) (hu : u₁ < u₂) (h₁ : kept gd gl u₁ v₁) (h₂ : kept gd gl u₂ v₂)
    (hv : 0 < v₁) : v₂ < v₁ := by
  unfold kept at h₁ h₂
  apply Nat.lt_of_not_le
  intro hle
  have hlt : u₁ * v₁ < u₂ * v₂ :=
    Nat.lt_of_lt_of_le (Nat.mul_lt_mul_of_pos_right hu hv) (Nat.mul_le_mul_left u₂ hle)
  omega

/-- The lighter dark color has the larger contrast with the dark ground. Its light color has the larger contrast with
the light ground. Contrast is a ratio, and the cross products compare it with no division. -/
theorem kept_contrast (gd gl u₁ u₂ v₁ v₂ : Nat) (hu : u₁ < u₂) (h₁ : kept gd gl u₁ v₁) (h₂ : kept gd gl u₂ v₂)
    (hv : 0 < v₁) (hgd : 0 < gd) (hgl : 0 < gl) : u₁ * gd < u₂ * gd ∧ gl * v₂ < gl * v₁ := by
  have hrev := kept_reverses gd gl u₁ u₂ v₁ v₂ hu h₁ h₂ hv
  exact ⟨Nat.mul_lt_mul_of_pos_right hu hgd, Nat.mul_lt_mul_of_pos_left hrev hgl⟩

/-- On the helix, the depths of the light scheme rise with the rank of a color, and those of the dark scheme fall
with it. -/
theorem ladder_inverse (light dark : Helix) (hn : light.count = dark.count)
    (hls : light.count - 1 ≤ light.span) (hlc : light.ink + light.span ≤ light.ceiling)
    (hds : dark.count - 1 ≤ dark.span) (hdc : dark.ink + dark.span ≤ dark.ceiling) (i j : Nat) (hij : i < j)
    (hj : j < light.count) :
    depth light i < depth light j ∧ depth dark (Helix.dark dark j) < depth dark (Helix.dark dark i) := by
  exact ⟨depth_strict light hls hlc i j hij hj, dark_strict dark hds hdc i j hij (hn ▸ hj)⟩

/-- A higher ceiling never makes a rung less deep. -/
theorem depth_ceiling_monotone (h : Helix) (c : Nat) (hc : h.ceiling ≤ c) (rung : Nat) :
    depth h rung ≤ depth { h with ceiling := c } rung := by
  show min (rise h rung) h.ceiling ≤ min (rise h rung) c
  simp only [Nat.min_def]
  split <;> split <;> omega

/-- A higher ceiling never gives a rung less room for chroma. Where the old ceiling clips the rise, the old room is
zero. -/
theorem room_ceiling_monotone (h : Helix) (c : Nat) (hc : h.ceiling ≤ c) (rung : Nat) (weight : Nat → Nat) :
    room h rung weight ≤ room { h with ceiling := c } rung weight := by
  show (h.ceiling - min (rise h rung) h.ceiling) * unit / weight (hue h rung) ≤
    (c - min (rise h rung) c) * unit / weight (hue h rung)
  have key : h.ceiling - min (rise h rung) h.ceiling ≤ c - min (rise h rung) c := by
    simp only [Nat.min_def]
    split <;> split <;> omega
  exact Nat.div_le_div_right (Nat.mul_le_mul_right unit key)

/-- A higher ceiling never gives a rung a smaller radius. -/
theorem radius_ceiling_monotone (h : Helix) (c : Nat) (hc : h.ceiling ≤ c) (rung reach share part : Nat)
    (weight : Nat → Nat) :
    radius h rung reach share part weight ≤ radius { h with ceiling := c } rung reach share part weight := by
  have hroom := room_ceiling_monotone h c hc rung weight
  show (if weight (hue h rung) = 0 then shell reach share part
      else min (shell reach share part) (room h rung weight)) ≤
    (if weight (hue h rung) = 0 then shell reach share part
      else min (shell reach share part) (room { h with ceiling := c } rung weight))
  split
  · exact Nat.le_refl _
  · simp only [Nat.min_def]
    split <;> split <;> omega

/-- A higher ceiling never makes a rung look less bright. Thus a lower ceiling never makes a rung look brighter. -/
theorem effective_ceiling_monotone (h : Helix) (c : Nat) (hc : h.ceiling ≤ c) (rung reach share part : Nat)
    (weight : Nat → Nat) :
    effective_luminance (depth h rung) (radius h rung reach share part weight) weight (hue h rung) ≤
      effective_luminance (depth { h with ceiling := c } rung)
        (radius { h with ceiling := c } rung reach share part weight) weight (hue { h with ceiling := c } rung) := by
  have hd := depth_ceiling_monotone h c hc rung
  have hr := radius_ceiling_monotone h c hc rung reach share part weight
  show depth h rung + radius h rung reach share part weight * weight (hue h rung) / unit ≤
    depth { h with ceiling := c } rung +
      radius { h with ceiling := c } rung reach share part weight * weight (hue h rung) / unit
  exact Nat.add_le_add hd (Nat.div_le_div_right (Nat.mul_le_mul_right _ hr))

/-- The grounds of `palette.c` as luminance and 0.05, in units of 10^-5: #131331, and its hue at an OKLab lightness of
0.97. Twice and four times the dark ground go to a half and a quarter of the light ground. The lighter goes to the
darker. -/
example : kept 5826 95976 11652 47988 ∧ kept 5826 95976 23304 23994 ∧ 23994 < 47988 := by
  unfold kept
  decide

/-- The helix of the C plugin's tokens in the light scheme, in units of 2^-16. -/
def lightC : Helix := { ink := 25168, span := 14070, count := 14, start := 0, ceiling := 42354 }

/-- The helix of the C plugin's tokens in the dark scheme. Its strongest rung is at the glare cap. -/
def darkC : Helix := { ink := 35675, span := 24279, count := 14, start := 0, ceiling := 59954 }

/-- Both helices meet each hypothesis of `ladder_inverse`. -/
example : lightC.count - 1 ≤ lightC.span ∧ lightC.ink + lightC.span ≤ lightC.ceiling ∧
    darkC.count - 1 ≤ darkC.span ∧ darkC.ink + darkC.span ≤ darkC.ceiling := by decide

/-- Thus the ladder of the C plugin's tokens is strict in each scheme, and inverse between them. -/
theorem ladder_C (i j : Nat) (hij : i < j) (hj : j < 14) :
    depth lightC i < depth lightC j ∧ depth darkC (Helix.dark darkC j) < depth darkC (Helix.dark darkC i) :=
  ladder_inverse lightC darkC rfl (by decide) (by decide) (by decide) (by decide) i j hij hj

/-- The strongest dark rung of the C plugin's tokens is at the glare cap. -/
example : depth darkC (Helix.dark darkC 0) = darkC.ceiling := by decide

/-- The light helix of the C plugin's tokens has room below its ceiling at its last rung. Thus the comfort threshold
does not take all the chroma of the light scheme. -/
example : 0 < lightC.ceiling - depth lightC 13 := by decide

/-- The ceiling does not hold by a zero chroma. The terms are a reach of 0.1, a share of 0.9 and a whole part. They
give a positive radius to each rung of the light helix, and to each dark rung below the cap. -/
example : ∀ rung, rung < 14 → 0 < radius lightC rung 6554 58982 unit weight := by decide

example : ∀ rung, rung < 13 → 0 < radius darkC (Helix.dark darkC (rung + 1)) 6554 58982 unit weight := by decide

/-- A preset with a cap of 10:1, a depth of 53123, makes the strongest dark rung less deep and keeps the dimmest. Thus a
preset changes the spread, and the monotone theorems do not hold because a preset changes nothing. -/
example : depth { darkC with ceiling := 53123 } (Helix.dark darkC 0) < depth darkC (Helix.dark darkC 0) ∧
    depth { darkC with ceiling := 53123 } (Helix.dark darkC 13) = depth darkC (Helix.dark darkC 13) := by decide

/-- The strongest dark rung is at the glare cap. It has no room for chroma, and thus it is a gray. -/
example : radius darkC (Helix.dark darkC 0) 6554 58982 unit weight = 0 := by decide

end LuminanceCeiling.Inversion
