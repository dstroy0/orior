import Mathlib

/-!
# The exact check of a placed color

`palette.c` checks each placed byte color against the ceiling with whole numbers. This module states that check and
proves it sound over the real numbers.

The lift is CIECAM97C's `(100 - J) (C / 300) |sin(h / 2 - 45°)|`, with CIELAB `L*`, `C*` and `h` in place of `J`, `C`
and `h`. CIELAB here takes the cube root at each ratio, and the white is the sum of each row of the sRGB matrix. With
`fy` the cube root of the luminance, `L* = 116 fy - 16`, and a unit of depth is 116 units of `L*`. Thus the effective
luminance in units of depth is `fy + (1 - fy) C* factor / 300`, with `C* = √((500 (fx - fy))² + (200 (fy - fz))²)`.
The theorem `unit_bounds` of `Weight` gives `factor ≤ 1`.

The check takes brackets of the three cube roots at the scale `S = 2^20`. A low bracket `lo` and a high bracket `hi` of
a ratio `n / d` meet `lo³ d ≤ n S³ ≤ hi³ d`. It takes a high bracket `up` of the chroma, with `up² ≥ A² + B²`. Then it
tests one inequality on whole numbers.

The theorems:

- `bracket_low` and `bracket_high`. A bracket bounds the real cube root.
- `spread_bound`. Two roots in their brackets differ by the spread at the most.
- `chroma_le`. The brackets bound the chroma by `up / S`.
- `check_sound`. Where the brackets are valid and the check passes, the effective luminance is at most the ceiling.
  This holds for each hue factor of 1 or less.
- `black_passes`. Black passes under each ceiling.
- `search_passes` and `checked_passes`. The searches of `palette_shell_checked` keep a color that passes. Thus the
  answer passes where black passes.

The examples show a check that passes and a check that fails.
-/

namespace LuminanceCeiling.ColorCheck

/-- The scale of a bracket: 2^20. -/
def S : ℕ := 2 ^ 20

/-- `lo` and `hi` bracket the cube root of `n / d` at the scale `S`. -/
def Bracket (lo hi n d : ℕ) : Prop := lo ^ 3 * d ≤ n * S ^ 3 ∧ n * S ^ 3 ≤ hi ^ 3 * d

/-- The spread of two roots: the larger of `xhi - ylo` and `yhi - xlo`. -/
def spread (xlo xhi ylo yhi : ℕ) : ℤ := max ((xhi : ℤ) - ylo) ((yhi : ℤ) - xlo)

/-- The check of `palette.c`. `c` is the ceiling in units of 2^-16, and `up` a high bracket of the chroma. -/
def check (ylo yhi up c : ℕ) : Prop := yhi * 300 * S + (S - ylo) * up ≤ c * 16 * 300 * S

instance (ylo yhi up c : ℕ) : Decidable (check ylo yhi up c) := by unfold check; infer_instance

theorem S_pos : (0 : ℝ) < S := by unfold S; positivity

theorem S_value : (S : ℝ) = 1048576 := by unfold S; norm_num

/-- A low bracket is at most the real cube root. -/
theorem bracket_low (lo hi n d : ℕ) (hd : 0 < d) (hb : Bracket lo hi n d) (f : ℝ) (hf : 0 ≤ f)
    (hcube : f ^ 3 = (n : ℝ) / d) : (lo : ℝ) / S ≤ f := by
  have hS := S_pos
  have hdr : (0 : ℝ) < d := by exact_mod_cast hd
  have hle : ((lo : ℝ) / S) ^ 3 ≤ f ^ 3 := by
    rw [hcube, div_pow, div_le_div_iff₀ (by positivity) hdr]
    have := hb.1
    exact_mod_cast this
  exact le_of_pow_le_pow_left₀ (by norm_num) hf hle

/-- A high bracket is at least the real cube root. -/
theorem bracket_high (lo hi n d : ℕ) (hd : 0 < d) (hb : Bracket lo hi n d) (f : ℝ)
    (hcube : f ^ 3 = (n : ℝ) / d) : f ≤ (hi : ℝ) / S := by
  have hS := S_pos
  have hdr : (0 : ℝ) < d := by exact_mod_cast hd
  have hle : f ^ 3 ≤ ((hi : ℝ) / S) ^ 3 := by
    rw [hcube, div_pow, div_le_div_iff₀ hdr (by positivity)]
    have := hb.2
    exact_mod_cast this
  exact le_of_pow_le_pow_left₀ (by norm_num) (by positivity) hle

/-- Two roots inside their brackets differ by the spread at the most. -/
theorem spread_bound (xlo xhi ylo yhi : ℕ) (fx fy : ℝ) (hxl : (xlo : ℝ) / S ≤ fx) (hxh : fx ≤ (xhi : ℝ) / S)
    (hyl : (ylo : ℝ) / S ≤ fy) (hyh : fy ≤ (yhi : ℝ) / S) :
    |fx - fy| ≤ (spread xlo xhi ylo yhi : ℝ) / S := by
  have hS := S_pos
  unfold spread
  rw [abs_le]
  push_cast
  constructor
  · have : ((yhi : ℝ) - xlo) / S ≤ (max ((xhi : ℝ) - ylo) ((yhi : ℝ) - xlo)) / S :=
      div_le_div_of_nonneg_right (le_max_right _ _) hS.le
    have h2 : fy - fx ≤ ((yhi : ℝ) - xlo) / S := by rw [sub_div]; linarith
    linarith
  · have : ((xhi : ℝ) - ylo) / S ≤ (max ((xhi : ℝ) - ylo) ((yhi : ℝ) - xlo)) / S :=
      div_le_div_of_nonneg_right (le_max_left _ _) hS.le
    have h2 : fx - fy ≤ ((xhi : ℝ) - ylo) / S := by rw [sub_div]; linarith
    linarith

/-- A bound on a number gives a bound on its square. -/
theorem sq_bound (a X s : ℝ) (h : |a| ≤ X / s) : a ^ 2 ≤ X ^ 2 / s ^ 2 := by
  have := pow_le_pow_left₀ (abs_nonneg a) h 2
  rwa [sq_abs, div_pow] at this

/-- A scaled difference keeps the bound of the difference. -/
theorem scaled (m e X s : ℝ) (hm : 0 < m) (h : |e| ≤ X / s) : |m * e| ≤ (m * X) / s := by
  rw [abs_mul, abs_of_pos hm, mul_div_assoc]
  exact mul_le_mul_of_nonneg_left h hm.le

/-- The two parts of the chroma bound the chroma. -/
theorem chroma_le (a b X Y U s chroma : ℝ) (hs : 0 < s) (ha : |a| ≤ X / s) (hb : |b| ≤ Y / s)
    (hu : X ^ 2 + Y ^ 2 ≤ U ^ 2) (hU : 0 ≤ U) (hc0 : 0 ≤ chroma) (hc2 : chroma ^ 2 = a ^ 2 + b ^ 2) :
    chroma ≤ U / s := by
  have h1 := sq_bound a X s ha
  have h2 := sq_bound b Y s hb
  have hsq : chroma ^ 2 ≤ (U / s) ^ 2 := by
    rw [hc2, div_pow]
    calc a ^ 2 + b ^ 2 ≤ X ^ 2 / s ^ 2 + Y ^ 2 / s ^ 2 := add_le_add h1 h2
      _ = (X ^ 2 + Y ^ 2) / s ^ 2 := by ring
      _ ≤ U ^ 2 / s ^ 2 := div_le_div_of_nonneg_right hu (by positivity)
  exact (pow_le_pow_iff_left₀ hc0 (by positivity) (by norm_num)).mp hsq

/-- The last step: the check on whole numbers bounds the sum of the depth and the lift. -/
theorem final (fy lift yl yh U c : ℝ) (hyh : fy ≤ yh / S) (hlift : lift ≤ ((S - yl) / S) * (U / S))
    (hcheck : yh * 300 * S + (S - yl) * U ≤ c * 16 * 300 * S) : fy + lift / 300 ≤ c / 65536 := by
  have hS := S_pos
  have h1 : fy + lift / 300 ≤ yh / S + ((S - yl) / S) * (U / S) / 300 := by linarith
  have h2 : yh / S + ((S - yl) / S) * (U / S) / 300 = (yh * 300 * S + (S - yl) * U) / (300 * S * S) := by
    field_simp
  have h3 : (yh * 300 * S + (S - yl) * U) / (300 * S * S) ≤ (c * 16 * 300 * S) / (300 * S * S) :=
    div_le_div_of_nonneg_right hcheck (by positivity)
  have h4 : (c * 16 * 300 * S) / (300 * S * S) = c / 65536 := by
    rw [S_value]
    ring
  linarith

/-- Where the brackets are valid and the check passes, the effective luminance is at most the ceiling. -/
theorem check_sound (xlo xhi ylo yhi zlo zhi up c nx ny nz dx dy dz : ℕ) (hdx : 0 < dx) (hdy : 0 < dy)
    (hdz : 0 < dz) (hbx : Bracket xlo xhi nx dx) (hby : Bracket ylo yhi ny dy) (hbz : Bracket zlo zhi nz dz)
    (hny : ny ≤ dy)
    (hchroma : ((500 : ℝ) * spread xlo xhi ylo yhi) ^ 2 + ((200 : ℝ) * spread zlo zhi ylo yhi) ^ 2 ≤ (up : ℝ) ^ 2)
    (hcheck : check ylo yhi up c)
    (fx fy fz : ℝ) (hfx : 0 ≤ fx) (hfy : 0 ≤ fy) (hfz : 0 ≤ fz) (hcx : fx ^ 3 = (nx : ℝ) / dx)
    (hcy : fy ^ 3 = (ny : ℝ) / dy) (hcz : fz ^ 3 = (nz : ℝ) / dz) (chroma factor : ℝ) (hc0 : 0 ≤ chroma)
    (hc2 : chroma ^ 2 = (500 * (fx - fy)) ^ 2 + (200 * (fy - fz)) ^ 2) (hf1 : factor ≤ 1) :
    fy + (1 - fy) * chroma * factor / 300 ≤ (c : ℝ) / 65536 := by
  have hS := S_pos
  have hyl := bracket_low ylo yhi ny dy hdy hby fy hfy hcy
  have hyh := bracket_high ylo yhi ny dy hdy hby fy hcy
  have hfy1 : fy ≤ 1 := by
    have h3 : fy ^ 3 ≤ 1 := by
      rw [hcy, div_le_one (by exact_mod_cast hdy)]
      exact_mod_cast hny
    exact (pow_le_one_iff_of_nonneg hfy (by norm_num)).mp h3
  have hsx := spread_bound xlo xhi ylo yhi fx fy (bracket_low xlo xhi nx dx hdx hbx fx hfx hcx)
    (bracket_high xlo xhi nx dx hdx hbx fx hcx) hyl hyh
  have hsz := spread_bound zlo zhi ylo yhi fz fy (bracket_low zlo zhi nz dz hdz hbz fz hfz hcz)
    (bracket_high zlo zhi nz dz hdz hbz fz hcz) hyl hyh
  rw [abs_sub_comm] at hsz
  have hchroma_le : chroma ≤ (up : ℝ) / S :=
    chroma_le _ _ _ _ _ _ chroma hS (scaled 500 _ _ _ (by norm_num) hsx) (scaled 200 _ _ _ (by norm_num) hsz)
      hchroma (Nat.cast_nonneg up) hc0 hc2
  have hylo : ylo ≤ S := by
    have h := le_trans hyl hfy1
    rw [div_le_one hS] at h
    exact_mod_cast h
  have hcheck' : (yhi : ℝ) * 300 * S + ((S : ℝ) - ylo) * up ≤ (c : ℝ) * 16 * 300 * S := by
    have hcast : ((yhi * 300 * S + (S - ylo) * up : ℕ) : ℝ) ≤ ((c * 16 * 300 * S : ℕ) : ℝ) := by
      exact_mod_cast hcheck
    push_cast [Nat.cast_sub hylo] at hcast
    exact hcast
  have hone : 1 - fy ≤ ((S : ℝ) - ylo) / S := by rw [sub_div, div_self hS.ne']; linarith
  have hgap : (0 : ℝ) ≤ ((S : ℝ) - ylo) / S := by
    have : (ylo : ℝ) ≤ S := by exact_mod_cast hylo
    exact div_nonneg (by linarith) hS.le
  have hlift : (1 - fy) * chroma * factor ≤ (((S : ℝ) - ylo) / S) * ((up : ℝ) / S) := by
    have h1 : 0 ≤ (1 - fy) * chroma := mul_nonneg (by linarith) hc0
    calc (1 - fy) * chroma * factor ≤ (1 - fy) * chroma * 1 := mul_le_mul_of_nonneg_left hf1 h1
      _ = (1 - fy) * chroma := by ring
      _ ≤ (((S : ℝ) - ylo) / S) * ((up : ℝ) / S) := mul_le_mul hone hchroma_le hc0 hgap
  exact final fy _ ylo yhi up c hyh hlift hcheck'

/-- Black passes under each ceiling. Its three ratios are 0, and thus each bracket and the chroma bracket are 0. -/
theorem black_passes (c : ℕ) : check 0 0 0 c := by
  unfold check
  simp

/-- The binary search of `palette_shell_checked`. Each step tries the middle of `least` and `most`. A color that
passes moves `least` up and becomes the best. A color that fails moves `most` down. The search ends where the two
are one apart, or at the end of its fuel. -/
def search {C : Type} (attempt : ℕ → C) (passes : C → Bool) : ℕ → ℕ → ℕ → C → C
  | 0, _, _, best => best
  | fuel + 1, least, most, best =>
    if most - least ≤ 1 then best
    else if passes (attempt ((least + most) / 2)) then
      search attempt passes fuel ((least + most) / 2) most (attempt ((least + most) / 2))
    else search attempt passes fuel least ((least + most) / 2) best

/-- The search keeps a best color that passes. -/
theorem search_passes {C : Type} (attempt : ℕ → C) (passes : C → Bool) :
    ∀ (fuel least most : ℕ) (best : C), passes best = true →
      passes (search attempt passes fuel least most best) = true := by
  intro fuel
  induction fuel with
  | zero => intro least most best h; simpa [search] using h
  | succ fuel ih =>
    intro least most best h
    simp only [search]
    by_cases hgap : most - least ≤ 1
    · simp only [hgap, ite_true]
      exact h
    · simp only [hgap, ite_false]
      by_cases hmid : passes (attempt ((least + most) / 2)) = true
      · simp only [hmid, ite_true]
        exact ih _ _ _ hmid
      · simp only [hmid]
        exact ih _ _ _ h

/-- The model of `palette_shell_checked`. `place depth room` is the color of the shell, and `passes` is the check under
the ceiling. The color of the full room is the answer where it passes. Else the search of the room starts from the
gray at room 0, where the gray passes. Else the search of the depth starts from black at depth 0. -/
def checked {C : Type} (place : ℕ → ℕ → C) (passes : C → Bool) (depth room : ℕ) : C :=
  if passes (place depth room) then place depth room
  else if passes (place depth 0) then search (place depth) passes room 0 room (place depth 0)
  else search (fun d => place d 0) passes depth 0 depth (place 0 0)

/-- Where black at depth 0 passes, the answer of `palette_shell_checked` passes. With `black_passes` and
`check_sound`, each placed color has an effective luminance at the ceiling or under it. -/
theorem checked_passes {C : Type} (place : ℕ → ℕ → C) (passes : C → Bool) (depth room : ℕ)
    (hblack : passes (place 0 0) = true) : passes (checked place passes depth room) = true := by
  unfold checked
  split_ifs with hfull hgray
  · exact hfull
  · exact search_passes _ _ _ _ _ _ hgray
  · exact search_passes _ _ _ _ _ _ hblack

/-- A dark gray passes under a ceiling of a half: depth 0.25 and chroma 0. -/
example : check 262144 262144 0 32768 := by decide

/-- A light color with a large chroma fails under the same ceiling. -/
example : ¬ check 786432 786432 300000 32768 := by decide

end LuminanceCeiling.ColorCheck
