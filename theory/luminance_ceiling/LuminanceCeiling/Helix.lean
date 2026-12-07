/-!
# The helix of a concern of each scheme

`includes/window/palette.c` puts the colors of one concern of a scheme on a helix in OKLCH. A concern is the tokens
of a language, or the chrome of the window. The colors of the concern rank by their contrast with the dark ground,
the most first. Each distinct color is one rung. Rung `i` of `count` gets three coordinates, each a whole number:

- its rise in units of 2^-16: `ink + i * span / (count - 1)`. Its depth is the rise, and `ceiling` at the most. A
  depth is the cube root of a luminance, the OKLab lightness of a gray of that luminance. The ladder of the depths is
  thus the ladder of the luminance.
- its hue, in units of a turn of 2^16: `(start + i * golden) % turn`. The step `golden` is the golden angle.
- its radius, the OKLCH chroma in units of 2^-16. Its shell is `reach * share / unit * part / unit`. `reach` is the
  end of the span of chroma from gray that sRGB holds at the rung's depth and hue. `part` is `floor` and a share of
  the rest, by the color's own chroma. The radius is the shell, and at the most the chroma whose weighed lightness
  fills the room below `ceiling`.

A saturated color looks lighter than a gray of its luminance. `weight` gives the lightness that a unit of chroma adds
at a hue, in units of 2^-16. The effective luminance of a rung is its depth and its radius times its weight. The
ceiling is the comfort threshold of the scheme.

In the light scheme the strongest color is the darkest, and it is the first rung. The ceiling is the lightest that a
rung of text looks: a contrast of 3 with the light ground. In the dark scheme the strongest color is the lightest. The
dark helix reads the same helix from its last rung: dark rung `i` is rung `count - 1 - i`. Its first rung is the
dimmest, a contrast of 3 with the dark ground at the least. The ceiling is the glare cap: the lightest that a rung
looks, a contrast of 14 with the dark ground.

The theorems:

- `rise_gap` and `rise_strict`. Where the span holds a unit for each step, a later rung rises by `span / (count - 1)`
  at the least. Thus the rungs keep the order of the ladder, and no two rungs share a rise.
- `rise_first`, `rise_last` and `rise_within`. The first rung is at `ink` and the last at `ink + span`. Each rung is
  between them.
- `rise_step`. Each rung rises from the rung before it by `span / (count - 1)` or by one unit more. The pitch of the
  helix is thus the same along it.
- `depth_rise`, `depth_strict` and `depth_monotone`. Where `ink + span` is at most `ceiling`, the depth of a rung is its
  rise, and the depths keep the ladder strictly. At every ceiling, a later rung is at the least as deep.
- `golden_inverse` and `hue_distinct`. The golden step has an inverse in the turn. Thus two rungs below a turn never
  share a hue.
- `hue_step`. Each rung turns from the rung before it by the golden step. The angle and the depth thus go up together.
- `part_floor` and `part_within`. A color's part is `floor` at the least and a unit at the most.
- `radius_held`. A rung's radius is at most the chroma that sRGB holds there. Thus each rung is a color of sRGB.
- `weight_within`. The weight of `palette.c` is a unit at the most at every hue.
- `luminance_ceiling`. The effective luminance of every rung is at most `ceiling`. This holds for every helix, every
  reach, share and part, and every weight. Thus no terms of a scheme put a rung over the comfort threshold.
- `dark_within` and `dark_turn`. Each dark rung is a rung of the helix, and reading twice gives the rung back.
- `dark_first` and `dark_last`. The first dark rung, the strongest, is at `ink + span`. The last, the dimmest, is at
  `ink`.
- `dark_strict` and `dark_monotone`. Where the span holds a unit for each step and `ink + span` is at most `ceiling`,
  a later dark rung is less deep. At every ceiling, a later dark rung is at the most as deep.
- `dark_hue_distinct` and `dark_hue_step`. Two dark rungs below a turn never share a hue. Each dark rung turns back
  from the rung before it by the golden step.
- `dark_luminance_ceiling`. The effective luminance of every dark rung is at most the glare cap.
-/

namespace LuminanceCeiling.Helix

/-- A turn of hue, in the units that `palette.c` counts it in. -/
def turn : Nat := 65536

/-- The golden angle as a share of `turn`: 65536 (1 - 1/φ), rounded. -/
def golden : Nat := 25033

/-- A unit of depth, of radius, of a share and of a weight, as `palette.c` counts it: 2^16. -/
def unit : Nat := 65536

/-- The helix of one concern. -/
structure Helix where
  /-- the depth of the first rung -/
  ink : Nat
  /-- the rise from the first rung to the last -/
  span : Nat
  /-- the rungs -/
  count : Nat
  /-- the hue of the first rung -/
  start : Nat
  /-- the comfort threshold: the most effective luminance of a rung -/
  ceiling : Nat

/-- The rise of rung `rung`. A helix of one rung divides by 0, and Lean and `palette.c` both give 0 there. -/
def rise (h : Helix) (rung : Nat) : Nat := h.ink + rung * h.span / (h.count - 1)

/-- The depth of rung `rung`: its rise, and `ceiling` at the most. -/
def depth (h : Helix) (rung : Nat) : Nat := min (rise h rung) h.ceiling

/-- The hue of rung `rung`. -/
def hue (h : Helix) (rung : Nat) : Nat := (h.start + rung * golden) % turn

/-- Two quotients by `k` added are at most the quotient of the sum. -/
theorem div_add_div_le (a b k : Nat) (hk : 0 < k) : a / k + b / k ≤ (a + b) / k := by
  apply (Nat.le_div_iff_mul_le hk).mpr
  rw [Nat.add_mul]
  exact Nat.add_le_add (Nat.div_mul_le_self a k) (Nat.div_mul_le_self b k)

/-- The quotient of a sum is at most the two quotients and one more. -/
theorem div_add_le (a b k : Nat) (hk : 0 < k) : (a + b) / k ≤ a / k + b / k + 1 := by
  have ha := Nat.lt_mul_div_succ a hk
  have hb := Nat.lt_mul_div_succ b hk
  apply Nat.le_of_lt_succ
  apply (Nat.div_lt_iff_lt_mul hk).mpr
  rw [Nat.succ_eq_add_one, Nat.add_mul, Nat.add_mul, Nat.add_mul, Nat.one_mul]
  rw [Nat.mul_comm (a / k), Nat.mul_comm (b / k)]
  rw [Nat.mul_add, Nat.mul_one] at ha hb
  omega

/-- A later rung rises by `span / (count - 1)` at the least. -/
theorem rise_gap (h : Helix) (i j : Nat) (hij : i < j) (hj : j < h.count) :
    rise h i + h.span / (h.count - 1) ≤ rise h j := by
  unfold rise
  have hk : 0 < h.count - 1 := by omega
  have hmul : i * h.span + h.span ≤ j * h.span := by
    have := Nat.mul_le_mul_right h.span (Nat.succ_le_of_lt hij)
    rw [Nat.succ_mul] at this
    exact this
  have hsum := div_add_div_le (i * h.span) h.span (h.count - 1) hk
  have hmono := Nat.div_le_div_right (c := h.count - 1) hmul
  omega

/-- Where the span holds a unit for each step, a later rung rises higher. -/
theorem rise_strict (h : Helix) (hspan : h.count - 1 ≤ h.span) (i j : Nat) (hij : i < j) (hj : j < h.count) :
    rise h i < rise h j := by
  have hk : 0 < h.count - 1 := by omega
  have hone : 1 ≤ h.span / (h.count - 1) := (Nat.le_div_iff_mul_le hk).mpr (by omega)
  have := rise_gap h i j hij hj
  omega

/-- The first rung is at `ink`. -/
theorem rise_first (h : Helix) : rise h 0 = h.ink := by
  simp [rise]

/-- The last rung is at `ink + span`. -/
theorem rise_last (h : Helix) (hc : 2 ≤ h.count) : rise h (h.count - 1) = h.ink + h.span := by
  unfold rise
  rw [Nat.mul_div_cancel_left _ (by omega)]

/-- Each rung is between `ink` and `ink + span`. -/
theorem rise_within (h : Helix) (rung : Nat) (hr : rung < h.count) :
    h.ink ≤ rise h rung ∧ rise h rung ≤ h.ink + h.span := by
  unfold rise
  constructor
  · exact Nat.le_add_right _ _
  · have hle : rung * h.span ≤ (h.count - 1) * h.span := Nat.mul_le_mul_right _ (by omega)
    have := Nat.div_le_div_right (c := h.count - 1) hle
    by_cases hc : h.count - 1 = 0
    · simp [hc]
    · rw [Nat.mul_div_cancel_left _ (by omega)] at this
      omega

/-- Each rung rises from the rung before it by `span / (count - 1)` or by one unit more. -/
theorem rise_step (h : Helix) (i : Nat) (hi : i + 1 < h.count) :
    rise h i + h.span / (h.count - 1) ≤ rise h (i + 1) ∧
      rise h (i + 1) ≤ rise h i + h.span / (h.count - 1) + 1 := by
  constructor
  · exact rise_gap h i (i + 1) (Nat.lt_succ_self i) hi
  · unfold rise
    have hk : 0 < h.count - 1 := by omega
    rw [Nat.succ_mul]
    have := div_add_le (i * h.span) h.span (h.count - 1) hk
    omega

/-- Where `ink + span` is at most `ceiling`, the depth of a rung is its rise. -/
theorem depth_rise (h : Helix) (hc : h.ink + h.span ≤ h.ceiling) (rung : Nat) (hr : rung < h.count) :
    depth h rung = rise h rung := by
  have := (rise_within h rung hr).2
  unfold depth
  omega

/-- Where the span holds a unit for each step and `ink + span` is at most `ceiling`, a later rung is deeper. -/
theorem depth_strict (h : Helix) (hspan : h.count - 1 ≤ h.span) (hc : h.ink + h.span ≤ h.ceiling) (i j : Nat)
    (hij : i < j) (hj : j < h.count) : depth h i < depth h j := by
  rw [depth_rise h hc i (by omega), depth_rise h hc j hj]
  exact rise_strict h hspan i j hij hj

/-- At every ceiling, a later rung is at the least as deep. -/
theorem depth_monotone (h : Helix) (i j : Nat) (hij : i < j) (hj : j < h.count) : depth h i ≤ depth h j := by
  have hle : rise h i ≤ rise h j := Nat.le_trans (Nat.le_add_right _ _) (rise_gap h i j hij hj)
  unfold depth
  simp only [Nat.min_def]
  split <;> split <;> omega

/-- The golden step times its inverse is one in the turn. -/
theorem golden_inverse : golden * 34937 % turn = 1 := by decide

/-- A multiple of the golden step that a turn divides is a multiple of the turn. -/
theorem golden_kernel (d : Nat) (hd : d * golden % turn = 0) : d % turn = 0 := by
  have hinv : d % turn = d * (golden * 34937 % turn) % turn := by
    rw [golden_inverse, Nat.mul_one]
  rw [hinv, Nat.mul_mod_mod, ← Nat.mul_assoc, Nat.mul_mod, hd, Nat.zero_mul, Nat.zero_mod]

/-- Two rungs below a turn never share a hue. -/
theorem hue_distinct (h : Helix) (i j : Nat) (hij : i < j) (hj : j < turn) : hue h i ≠ hue h j := by
  intro heq
  unfold hue at heq
  have hsplit : h.start + j * golden = (h.start + i * golden) + (j - i) * golden := by
    rw [Nat.add_assoc, ← Nat.add_mul, Nat.add_sub_cancel' (Nat.le_of_lt hij)]
  rw [hsplit, Nat.add_mod] at heq
  have hzero : (j - i) * golden % turn = 0 := by
    have hlt := Nat.mod_lt ((j - i) * golden) (show 0 < turn by decide)
    have hlt2 := Nat.mod_lt (h.start + i * golden) (show 0 < turn by decide)
    unfold turn at *
    omega
  have := golden_kernel (j - i) hzero
  unfold turn at this hj
  omega

/-- Each rung turns from the rung before it by the golden step. -/
theorem hue_step (h : Helix) (i : Nat) : hue h (i + 1) = (hue h i + golden) % turn := by
  unfold hue turn golden
  omega

/-- The part of a color's chroma: `floor` and a share of the rest. The share is `own` of `most`. -/
def part (floor own most : Nat) : Nat := floor + (unit - floor) * own / most

/-- A part is `floor` at the least. -/
theorem part_floor (floor own most : Nat) : floor ≤ part floor own most := by
  unfold part
  exact Nat.le_add_right _ _

/-- A part is a unit at the most, where `floor` is a unit at the most and `own` is `most` at the most. -/
theorem part_within (floor own most : Nat) (hf : floor ≤ unit) (ho : own ≤ most) : part floor own most ≤ unit := by
  unfold part
  by_cases hm : most = 0
  · simp [hm]
    exact hf
  · have hle := Nat.div_le_div_right (c := most) (Nat.mul_le_mul_left (unit - floor) ho)
    rw [Nat.mul_div_cancel _ (by omega)] at hle
    omega

/-- The shell of a rung: `share` of the chroma `reach` that sRGB holds at its depth and hue, times `part`. -/
def shell (reach share part : Nat) : Nat := reach * share / unit * part / unit

/-- The room of rung `rung`: the most chroma whose weighed lightness fits between its depth and `ceiling`. -/
def room (h : Helix) (rung : Nat) (weight : Nat → Nat) : Nat :=
  (h.ceiling - depth h rung) * unit / weight (hue h rung)

/-- The radius of rung `rung`: its shell, and its room at the most. A hue of no weight has no limit of room. -/
def radius (h : Helix) (rung reach share part : Nat) (weight : Nat → Nat) : Nat :=
  if weight (hue h rung) = 0 then shell reach share part else min (shell reach share part) (room h rung weight)

/-- The effective luminance of a color: its depth, and the lightness that its radius adds at its hue. -/
def effective_luminance (depth radius : Nat) (weight : Nat → Nat) (hue : Nat) : Nat :=
  depth + radius * weight hue / unit

/-- A quotient by a unit of a product with at most a unit is at most the first factor. -/
theorem scaled_le (x s : Nat) (hs : s ≤ unit) : x * s / unit ≤ x := by
  apply Nat.div_le_of_le_mul
  rw [Nat.mul_comm unit x]
  exact Nat.mul_le_mul_left x hs

/-- A rung's radius is at most the chroma that sRGB holds there. Thus each rung is a color of sRGB. -/
theorem radius_held (h : Helix) (rung reach share part : Nat) (weight : Nat → Nat) (hs : share ≤ unit)
    (hp : part ≤ unit) : radius h rung reach share part weight ≤ reach := by
  have hshell : shell reach share part ≤ reach :=
    Nat.le_trans (scaled_le _ part hp) (scaled_le reach share hs)
  unfold radius
  split
  · exact hshell
  · exact Nat.le_trans (Nat.min_le_left _ _) hshell

/-- The effective luminance of every rung is at most `ceiling`, for every helix, reach, share, part and weight. -/
theorem luminance_ceiling (h : Helix) (rung reach share part : Nat) (weight : Nat → Nat) :
    effective_luminance (depth h rung) (radius h rung reach share part weight) weight (hue h rung) ≤ h.ceiling := by
  have hdepth : depth h rung ≤ h.ceiling := Nat.min_le_right _ _
  unfold effective_luminance
  by_cases hw : weight (hue h rung) = 0
  · rw [hw, Nat.mul_zero, Nat.zero_div, Nat.add_zero]
    exact hdepth
  · have hr : radius h rung reach share part weight ≤ room h rung weight := by
      unfold radius
      simp only [hw, ite_false]
      exact Nat.min_le_right _ _
    have hprod : radius h rung reach share part weight * weight (hue h rung) ≤ (h.ceiling - depth h rung) * unit := by
      unfold room at hr
      exact Nat.le_trans (Nat.mul_le_mul_right _ hr) (Nat.div_mul_le_self _ _)
    have hadd : radius h rung reach share part weight * weight (hue h rung) / unit ≤ h.ceiling - depth h rung := by
      apply Nat.div_le_of_le_mul
      rw [Nat.mul_comm unit]
      exact hprod
    omega

/-- The rung of the helix that dark rung `rung` reads: the helix from its last rung. -/
def dark (h : Helix) (rung : Nat) : Nat := h.count - 1 - rung

/-- Each dark rung is a rung of the helix. -/
theorem dark_within (h : Helix) (rung : Nat) (hr : rung < h.count) : dark h rung < h.count := by
  unfold dark
  omega

/-- Reading a dark rung twice gives the rung back. -/
theorem dark_turn (h : Helix) (rung : Nat) (hr : rung < h.count) : dark h (dark h rung) = rung := by
  unfold dark
  omega

/-- The first dark rung, the strongest, is at `ink + span`. -/
theorem dark_first (h : Helix) (hc : 2 ≤ h.count) : rise h (dark h 0) = h.ink + h.span := by
  unfold dark
  rw [Nat.sub_zero]
  exact rise_last h hc

/-- The last dark rung, the dimmest, is at `ink`. -/
theorem dark_last (h : Helix) (hc : 1 ≤ h.count) : rise h (dark h (h.count - 1)) = h.ink := by
  unfold dark
  rw [show h.count - 1 - (h.count - 1) = 0 by omega]
  exact rise_first h

/-- Where the span holds a unit for each step and `ink + span` is at most `ceiling`, a later dark rung is less deep. -/
theorem dark_strict (h : Helix) (hspan : h.count - 1 ≤ h.span) (hc : h.ink + h.span ≤ h.ceiling) (i j : Nat)
    (hij : i < j) (hj : j < h.count) : depth h (dark h j) < depth h (dark h i) := by
  apply depth_strict h hspan hc (dark h j) (dark h i)
  · unfold dark
    omega
  · exact dark_within h i (by omega)

/-- At every ceiling, a later dark rung is at the most as deep. -/
theorem dark_monotone (h : Helix) (i j : Nat) (hij : i < j) (hj : j < h.count) :
    depth h (dark h j) ≤ depth h (dark h i) := by
  apply depth_monotone h (dark h j) (dark h i)
  · unfold dark
    omega
  · exact dark_within h i (by omega)

/-- Two dark rungs below a turn never share a hue. -/
theorem dark_hue_distinct (h : Helix) (hc : h.count ≤ turn) (i j : Nat) (hij : i < j) (hj : j < h.count) :
    hue h (dark h i) ≠ hue h (dark h j) := by
  intro heq
  have hlt : dark h j < dark h i := by
    unfold dark
    omega
  have hbelow : dark h i < turn := Nat.lt_of_lt_of_le (dark_within h i (by omega)) hc
  exact hue_distinct h (dark h j) (dark h i) hlt hbelow heq.symm

/-- Each dark rung turns back from the rung before it by the golden step. -/
theorem dark_hue_step (h : Helix) (i : Nat) (hi : i + 1 < h.count) :
    hue h (dark h i) = (hue h (dark h (i + 1)) + golden) % turn := by
  have hnext : dark h i = dark h (i + 1) + 1 := by
    unfold dark
    omega
  rw [hnext]
  exact hue_step h (dark h (i + 1))

/-- The effective luminance of every dark rung is at most the glare cap, `ceiling`. -/
theorem dark_luminance_ceiling (h : Helix) (rung reach share part : Nat) (weight : Nat → Nat) :
    effective_luminance (depth h (dark h rung)) (radius h (dark h rung) reach share part weight) weight
        (hue h (dark h rung)) ≤ h.ceiling :=
  luminance_ceiling h (dark h rung) reach share part weight

/-- The weight of `palette.c` at 64 hues, in units of 2^-16. Entry `i` is the largest of CIECAM97C's hue term
`|sin(h / 2 - 45°)|` over the sixty-fourth `i` of the OKLab turn, with `h` the CIELAB hue there. -/
def weights : List Nat :=
  [46435, 43458, 41217, 37721, 34757, 31276, 28445, 25095, 22379, 19423, 16486, 13971, 10881, 8455, 6308, 3735,
   2051, 4876, 7241, 10540, 13570, 16808, 19817, 23386, 26584, 29756, 32865, 35697, 38580, 41045, 43694, 46258,
   48725, 50651, 53459, 55745, 57483, 59556, 61105, 62459, 63846, 64660, 65136, 65455, 65536, 65536, 65462, 65267,
   65031, 64640, 64178, 63716, 63073, 62521, 61805, 61016, 60247, 59057, 58012, 56635, 54787, 53209, 51330, 49007]

/-- The weight at the hue `hue`: the weight of the sixty-fourth of the turn that holds it. -/
def weight (hue : Nat) : Nat := weights.getD (hue % turn * 64 / turn) 0

/-- Each of the 64 weights is a unit at the most. -/
theorem weights_within : ∀ at_, at_ < 64 → weights.getD at_ 0 ≤ unit := by decide

/-- The weight of `palette.c` is a unit at the most at every hue. -/
theorem weight_within (hue : Nat) : weight hue ≤ unit := by
  unfold weight
  apply weights_within
  have := Nat.mod_lt hue (show 0 < turn by decide)
  unfold turn at *
  omega

end LuminanceCeiling.Helix
