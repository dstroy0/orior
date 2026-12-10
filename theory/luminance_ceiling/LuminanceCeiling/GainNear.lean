import Mathlib

/-!
# The gain bound near gray

The lift of CIECAM97C in units of depth is `(1 - fy) C* / 300` at a hue factor of 1 (`ColorCheck`). The transform
counts one unit of depth for each unit of OKLab chroma. This module proves that count in closed form near gray:
where each cube root is within `fy / 64` of `fy` and the depth is 0.384 or more,
`(1 - fy) C* / 300 ≤ C_ok + 2^-20`.

The proof takes four steps.

- A difference of two cube roots is the difference of the two values over `Q = u² + u w + w²` (`cube_diff`). Near
  gray, each `Q` is within `β = 129/4096` of `3 fy²` (`q_near`).
- The differences `X - Y`, `Y - Z`, `L - M` and `S - M` are linear in `p = r - g` and `q = b - g`. Thus `C*` is at
  most `|H u| / (3 fy² (1 - β))`, with `u = (p, q)`.
- Two exact quadratic forms in `p` and `q` give `(77/37500) |H u| ≤ (4/5) |K J u|` and `(89/250) |u| ≤ |K J u|`.
- The OKLab chroma is at least `(|K J u| - |K| γ |J| |u|) / (3 fy²)`, less a term under `2^-20`. That term holds
  the parts of `L - M`, `S - M` and `b` that do not vanish at gray. The sum `4/5 / (1 - β) + |K| γ |J| / (89/250)`
  is under 1.

A vector of the plane is a complex number, and its norm is the root of the sum of its squares.
-/

namespace LuminanceCeiling.GainNear

noncomputable section

/-- The CIELAB ratios of the linear color `(r, g, b)`: each row of the sRGB matrix to four decimals over its sum. -/
def X (r g b : ℝ) : ℝ := (4124 * r + 3576 * g + 1805 * b) / 9505
def Y (r g b : ℝ) : ℝ := (2126 * r + 7152 * g + 722 * b) / 10000
def Z (r g b : ℝ) : ℝ := (193 * r + 1192 * g + 9505 * b) / 10890

/-- The cones of OKLab: the rows of Ottosson's first matrix to ten decimals. -/
def L (r g b : ℝ) : ℝ := (4122214708 * r + 5363325363 * g + 514459929 * b) / 10 ^ 10
def M (r g b : ℝ) : ℝ := (2119034982 * r + 6806995451 * g + 1073969566 * b) / 10 ^ 10
def S (r g b : ℝ) : ℝ := (883024619 * r + 2817188376 * g + 6299787005 * b) / 10 ^ 10

/-- The two axes of OKLab from the roots of the cones: the rows of Ottosson's second matrix to ten decimals. -/
def axisA (fl fm fs : ℝ) : ℝ := (19779984951 * fl - 24285922050 * fm + 4505937099 * fs) / 10 ^ 10
def axisB (fl fm fs : ℝ) : ℝ := (259040371 * fl + 7827717662 * fm - 8086757660 * fs) / 10 ^ 10

/-- The CIELAB chroma of the roots, and the OKLab chroma of the roots. -/
def cstar (fx fy fz : ℝ) : ℝ := √((500 * (fx - fy)) ^ 2 + (200 * (fy - fz)) ^ 2)
def cok (fl fm fs : ℝ) : ℝ := √(axisA fl fm fs ^ 2 + axisB fl fm fs ^ 2)

/-- A linear map of the plane by its four entries. -/
def lin (a b c d : ℝ) (u : ℂ) : ℂ := ⟨a * u.re + b * u.im, c * u.re + d * u.im⟩

/-- The map `K`: the axes from the differences `fl - fm` and `fs - fm`. -/
def kmap : ℂ → ℂ := lin (19779984951 / 10 ^ 10) (4505937099 / 10 ^ 10) (259040371 / 10 ^ 10) (-8086757660 / 10 ^ 10)

/-- The map `J`: the differences `L - M` and `S - M` from `(p, q)`, with no term in `g`. -/
def jmap : ℂ → ℂ := lin (2003179726 / 10 ^ 10) (-559509637 / 10 ^ 10) (-1236010363 / 10 ^ 10) (5225817439 / 10 ^ 10)

/-- The map `H`: 500 `(X - Y)` and 200 `(Y - Z)` from `(p, q)`. -/
def hmap : ℂ → ℂ :=
  lin (500 * (4124 / 9505 - 2126 / 10000)) (500 * (1805 / 9505 - 722 / 10000))
    (200 * (2126 / 10000 - 193 / 10890)) (200 * (722 / 10000 - 9505 / 10890))

theorem norm_sq_mk (x y : ℝ) : ‖(⟨x, y⟩ : ℂ)‖ ^ 2 = x ^ 2 + y ^ 2 := by
  rw [Complex.sq_norm, Complex.normSq_apply]
  ring

theorem norm_sq (z : ℂ) : ‖z‖ ^ 2 = z.re ^ 2 + z.im ^ 2 := by
  rw [Complex.sq_norm, Complex.normSq_apply]
  ring

/-- A quadratic form with a positive first term and a determinant of 0 or more is 0 or more. -/
theorem quad_nonneg (A B C x y : ℝ) (hA : 0 < A) (hD : B ^ 2 ≤ A * C) :
    0 ≤ A * x ^ 2 + 2 * B * x * y + C * y ^ 2 := by
  have h : A * (A * x ^ 2 + 2 * B * x * y + C * y ^ 2) = (A * x + B * y) ^ 2 + (A * C - B ^ 2) * y ^ 2 := by ring
  have h2 : 0 ≤ A * (A * x ^ 2 + 2 * B * x * y + C * y ^ 2) := by
    rw [h]
    have : 0 ≤ A * C - B ^ 2 := by linarith
    positivity
  by_contra hneg
  have := mul_neg_of_pos_of_neg hA (not_le.mp hneg)
  linarith

/-- From a bound on the squares of two norms, the bound on the norms. -/
theorem norm_le_of_sq (a c : ℝ) (z w : ℂ) (ha : 0 ≤ a) (hc : 0 ≤ c) (h : a ^ 2 * ‖z‖ ^ 2 ≤ c ^ 2 * ‖w‖ ^ 2) :
    a * ‖z‖ ≤ c * ‖w‖ := by
  have h1 : (a * ‖z‖) ^ 2 ≤ (c * ‖w‖) ^ 2 := by rw [mul_pow, mul_pow]; exact h
  exact (pow_le_pow_iff_left₀ (by positivity) (by positivity) (by norm_num)).mp h1

theorem norm_sq_lin (a b c d : ℝ) (u : ℂ) :
    ‖lin a b c d u‖ ^ 2 = (a ^ 2 + c ^ 2) * u.re ^ 2 + 2 * (a * b + c * d) * u.re * u.im + (b ^ 2 + d ^ 2) * u.im ^ 2 := by
  rw [norm_sq]
  simp only [lin]
  ring

/-- Two maps in turn are the map of the product of their entries. -/
theorem lin_lin (a b c d e f g h : ℝ) (u : ℂ) :
    lin a b c d (lin e f g h u) = lin (a * e + b * g) (a * f + b * h) (c * e + d * g) (c * f + d * h) u := by
  apply Complex.ext <;> simp only [lin] <;> ring

theorem lin_add (a b c d : ℝ) (u v : ℂ) : lin a b c d (u + v) = lin a b c d u + lin a b c d v := by
  apply Complex.ext <;> simp only [lin, Complex.add_re, Complex.add_im] <;> ring

theorem lin_smul (a b c d t : ℝ) (u : ℂ) : lin a b c d ((t : ℂ) * u) = (t : ℂ) * lin a b c d u := by
  apply Complex.ext <;> simp only [lin, Complex.mul_re, Complex.mul_im, Complex.ofReal_re, Complex.ofReal_im] <;> ring

/-- A map scales a norm by the root of the sum of the squares of its entries at the most. -/
theorem lin_frobenius (a b c d n : ℝ) (u : ℂ) (hn : 0 ≤ n) (hF : a ^ 2 + b ^ 2 + c ^ 2 + d ^ 2 ≤ n ^ 2) :
    ‖lin a b c d u‖ ≤ n * ‖u‖ := by
  have h : ‖lin a b c d u‖ ^ 2 ≤ (n * ‖u‖) ^ 2 := by
    rw [norm_sq_lin, mul_pow, norm_sq]
    nlinarith [sq_nonneg (a * u.im - b * u.re), sq_nonneg (c * u.im - d * u.re), sq_nonneg u.re, sq_nonneg u.im]
  exact (pow_le_pow_iff_left₀ (norm_nonneg _) (by positivity) (by norm_num)).mp h

/-- Two maps whose quadratic forms differ by a form with a positive first term and a determinant of 0 or more. -/
theorem lin_psd (a b c d e f g h s t : ℝ) (u : ℂ) (hs : 0 ≤ s) (ht : 0 ≤ t)
    (hA : 0 < t ^ 2 * (a ^ 2 + c ^ 2) - s ^ 2 * (e ^ 2 + g ^ 2))
    (hD : (t ^ 2 * (a * b + c * d) - s ^ 2 * (e * f + g * h)) ^ 2 ≤
      (t ^ 2 * (a ^ 2 + c ^ 2) - s ^ 2 * (e ^ 2 + g ^ 2)) * (t ^ 2 * (b ^ 2 + d ^ 2) - s ^ 2 * (f ^ 2 + h ^ 2))) :
    s * ‖lin e f g h u‖ ≤ t * ‖lin a b c d u‖ := by
  apply norm_le_of_sq _ _ _ _ hs ht
  rw [norm_sq_lin, norm_sq_lin]
  have q := quad_nonneg _ _ _ u.re u.im hA hD
  nlinarith [q]

/-- `K J` as one map. -/
theorem kj_eq (u : ℂ) : kmap (jmap u) =
    lin ((19779984951 / 10 ^ 10) * (2003179726 / 10 ^ 10) + (4505937099 / 10 ^ 10) * (-1236010363 / 10 ^ 10))
      ((19779984951 / 10 ^ 10) * (-559509637 / 10 ^ 10) + (4505937099 / 10 ^ 10) * (5225817439 / 10 ^ 10))
      ((259040371 / 10 ^ 10) * (2003179726 / 10 ^ 10) + (-8086757660 / 10 ^ 10) * (-1236010363 / 10 ^ 10))
      ((259040371 / 10 ^ 10) * (-559509637 / 10 ^ 10) + (-8086757660 / 10 ^ 10) * (5225817439 / 10 ^ 10)) u := by
  unfold kmap jmap
  rw [lin_lin]

/-- The lift of `H` at the least depth is at most 4/5 of `K J`, in each direction. -/
theorem lift_le_kj (u : ℂ) : 77 / 37500 * ‖hmap u‖ ≤ 4 / 5 * ‖kmap (jmap u)‖ := by
  rw [kj_eq]
  unfold hmap
  apply lin_psd <;> norm_num

/-- `K J` keeps 89/250 of each norm at the least. -/
theorem kj_keeps (u : ℂ) : 89 / 250 * ‖u‖ ≤ ‖kmap (jmap u)‖ := by
  have hu : lin 1 0 0 1 u = u := by apply Complex.ext <;> simp [lin]
  rw [kj_eq]
  have h : 89 / 250 * ‖lin 1 0 0 1 u‖ ≤ 1 * ‖lin
      ((19779984951 / 10 ^ 10) * (2003179726 / 10 ^ 10) + (4505937099 / 10 ^ 10) * (-1236010363 / 10 ^ 10))
      ((19779984951 / 10 ^ 10) * (-559509637 / 10 ^ 10) + (4505937099 / 10 ^ 10) * (5225817439 / 10 ^ 10))
      ((259040371 / 10 ^ 10) * (2003179726 / 10 ^ 10) + (-8086757660 / 10 ^ 10) * (-1236010363 / 10 ^ 10))
      ((259040371 / 10 ^ 10) * (-559509637 / 10 ^ 10) + (-8086757660 / 10 ^ 10) * (5225817439 / 10 ^ 10)) u‖ := by
    apply lin_psd <;> norm_num
  rw [hu, one_mul] at h
  exact h

theorem k_norm (v : ℂ) : ‖kmap v‖ ≤ 22 / 10 * ‖v‖ := by
  unfold kmap
  exact lin_frobenius _ _ _ _ _ _ (by norm_num) (by norm_num)

theorem j_norm (u : ℂ) : ‖jmap u‖ ≤ 58 / 100 * ‖u‖ := by
  unfold jmap
  exact lin_frobenius _ _ _ _ _ _ (by norm_num) (by norm_num)

/-- A difference of two cube roots is the difference of the cubes over `Q`. -/
theorem cube_diff (u w : ℝ) (hQ : 0 < u ^ 2 + u * w + w ^ 2) : u - w = (u ^ 3 - w ^ 3) / (u ^ 2 + u * w + w ^ 2) := by
  rw [eq_div_iff hQ.ne']
  ring

/-- `H` of `(r - g, b - g)` is 500 `(X - Y)` and 200 `(Y - Z)`. -/
theorem hmap_eq (r g b : ℝ) : hmap ⟨r - g, b - g⟩ = ⟨500 * (X r g b - Y r g b), 200 * (Y r g b - Z r g b)⟩ := by
  apply Complex.ext <;> simp only [hmap, lin, X, Y, Z] <;> ring

/-- `J` of `(r - g, b - g)` is `L - M` and `S - M`, less the term in `g` of each. -/
theorem jmap_eq (r g b : ℝ) :
    jmap ⟨r - g, b - g⟩ = ⟨L r g b - M r g b - g / 10 ^ 10, S r g b - M r g b - g / 10 ^ 10⟩ := by
  apply Complex.ext <;> simp only [jmap, lin, L, M, S] <;> ring

/-- The two axes are `K` of the differences of the roots, and the sum of the second row times `fm`. -/
theorem axes_eq (fl fm fs : ℝ) :
    (⟨axisA fl fm fs, axisB fl fm fs⟩ : ℂ) = kmap ⟨fl - fm, fs - fm⟩ + ⟨0, 373 / 10 ^ 10 * fm⟩ := by
  apply Complex.ext <;> simp only [kmap, lin, axisA, axisB, Complex.add_re, Complex.add_im] <;> ring

theorem norm_add_ge (a b : ℂ) : ‖a‖ - ‖b‖ ≤ ‖a + b‖ := by
  have h := norm_sub_norm_le a (-b)
  rwa [norm_neg, sub_neg_eq_add] at h

theorem norm_im (t : ℝ) : ‖(⟨0, t⟩ : ℂ)‖ = |t| := by
  rw [Complex.norm_eq_sqrt_sq_add_sq]
  simp [Real.sqrt_sq_eq_abs]

theorem norm_diag (t : ℝ) (ht : 0 ≤ t) : ‖(⟨t, t⟩ : ℂ)‖ ≤ 2 * t := by
  have h : ‖(⟨t, t⟩ : ℂ)‖ ^ 2 ≤ (2 * t) ^ 2 := by rw [norm_sq_mk]; nlinarith
  exact (pow_le_pow_iff_left₀ (norm_nonneg _) (by positivity) (by norm_num)).mp h

/-- A quotient with a larger denominator has a smaller square. -/
theorem sq_div_le (n Q Qm : ℝ) (hQm : 0 < Qm) (h : Qm ≤ Q) : (n / Q) ^ 2 ≤ n ^ 2 / Qm ^ 2 := by
  rw [div_pow]
  exact div_le_div_of_nonneg_left (sq_nonneg n) (by positivity) (pow_le_pow_left₀ hQm.le h 2)

/-- `C*` is at most `|H u|` over the least `Q`. -/
theorem cstar_le (r g b fx fy fz Qm : ℝ) (hQm : 0 < Qm) (hx : Qm ≤ fx ^ 2 + fx * fy + fy ^ 2)
    (hz : Qm ≤ fy ^ 2 + fy * fz + fz ^ 2) (hcx : fx ^ 3 = X r g b) (hcy : fy ^ 3 = Y r g b)
    (hcz : fz ^ 3 = Z r g b) : cstar fx fy fz ≤ ‖hmap ⟨r - g, b - g⟩‖ / Qm := by
  have dx := cube_diff fx fy (by linarith)
  have dz := cube_diff fy fz (by linarith)
  rw [hcx, hcy] at dx
  rw [hcy, hcz] at dz
  have hsq : cstar fx fy fz ^ 2 ≤ (‖hmap ⟨r - g, b - g⟩‖ / Qm) ^ 2 := by
    unfold cstar
    rw [Real.sq_sqrt (by positivity), div_pow, hmap_eq, norm_sq_mk, dx, dz]
    have h1 := sq_div_le (500 * (X r g b - Y r g b)) _ _ hQm hx
    have h2 := sq_div_le (200 * (Y r g b - Z r g b)) _ _ hQm hz
    rw [mul_div_assoc', mul_div_assoc'] at *
    calc (500 * (X r g b - Y r g b) / (fx ^ 2 + fx * fy + fy ^ 2)) ^ 2 +
          (200 * (Y r g b - Z r g b) / (fy ^ 2 + fy * fz + fz ^ 2)) ^ 2
        ≤ (500 * (X r g b - Y r g b)) ^ 2 / Qm ^ 2 + (200 * (Y r g b - Z r g b)) ^ 2 / Qm ^ 2 := add_le_add h1 h2
      _ = ((500 * (X r g b - Y r g b)) ^ 2 + (200 * (Y r g b - Z r g b)) ^ 2) / Qm ^ 2 := by ring
  exact (pow_le_pow_iff_left₀ (Real.sqrt_nonneg _) (by positivity) (by norm_num)).mp hsq

/-- The margin of `Q` near gray: `β = 2/64 + 1/64²`. -/
def β : ℝ := 129 / 4096

/-- Where two roots are within `y / 64` of `y`, their `Q` is within `β` of `3 y²`. -/
theorem q_near (u w y : ℝ) (hy : 0 ≤ y) (hu : |u - y| ≤ y / 64) (hw : |w - y| ≤ y / 64) :
    3 * y ^ 2 * (1 - β) ≤ u ^ 2 + u * w + w ^ 2 ∧ u ^ 2 + u * w + w ^ 2 ≤ 3 * y ^ 2 * (1 + β) := by
  unfold β
  obtain ⟨hu1, hu2⟩ := abs_le.mp hu
  obtain ⟨hw1, hw2⟩ := abs_le.mp hw
  set d := u - y with hd
  set e := w - y with he
  have hu' : u = y + d := by rw [hd]; ring
  have hw' : w = y + e := by rw [he]; ring
  rw [hu', hw']
  constructor
  · nlinarith [sq_nonneg (d + e / 2), sq_nonneg e, mul_nonneg hy hy]
  · nlinarith [mul_le_mul_of_nonneg_left hu2 hy, mul_le_mul_of_nonneg_left hw2 hy, abs_le.mp hu, abs_le.mp hw,
      mul_self_le_mul_self_iff (abs_nonneg d) (by positivity : (0 : ℝ) ≤ y / 64), sq_abs d, sq_abs e,
      abs_mul_abs_self d, abs_mul_abs_self e, abs_mul d e, mul_le_mul hu hw (abs_nonneg _) (by positivity)]

/-- The bound of `|Q0 / Q - 1|` near gray: `γ = β / (1 - β)`. -/
def γ : ℝ := 129 / 3967

/-- Where `Q` is within `β` of `Q0`, the ratio `Q0 / Q` is within `γ` of 1. -/
theorem ratio_near (Q Q0 : ℝ) (hQ0 : 0 < Q0) (h1 : Q0 * (1 - β) ≤ Q) (h2 : Q ≤ Q0 * (1 + β)) :
    |Q0 / Q - 1| ≤ γ := by
  unfold β at h1 h2
  unfold γ
  have hQ : 0 < Q := by nlinarith
  rw [abs_le]
  constructor
  · rw [le_sub_iff_add_le, le_div_iff₀ hQ]
    nlinarith
  · rw [sub_le_iff_le_add, div_le_iff₀ hQ]
    nlinarith

/-- A perturbation of each coordinate by a ratio within `γ` of 1 moves the vector by `γ` of its norm at the most. -/
theorem perturb_le (x y δ ε : ℝ) (hδ : |δ| ≤ γ) (hε : |ε| ≤ γ) :
    ‖(⟨x * δ, y * ε⟩ : ℂ)‖ ≤ γ * ‖(⟨x, y⟩ : ℂ)‖ := by
  have hγ : (0 : ℝ) ≤ γ := by unfold γ; norm_num
  have hδ2 : δ ^ 2 ≤ γ ^ 2 := by rw [← sq_abs δ]; exact pow_le_pow_left₀ (abs_nonneg _) hδ 2
  have hε2 : ε ^ 2 ≤ γ ^ 2 := by rw [← sq_abs ε]; exact pow_le_pow_left₀ (abs_nonneg _) hε 2
  have h : ‖(⟨x * δ, y * ε⟩ : ℂ)‖ ^ 2 ≤ (γ * ‖(⟨x, y⟩ : ℂ)‖) ^ 2 := by
    rw [norm_sq_mk, mul_pow γ, norm_sq_mk]
    nlinarith [mul_le_mul_of_nonneg_left hδ2 (sq_nonneg x), mul_le_mul_of_nonneg_left hε2 (sq_nonneg y)]
  exact (pow_le_pow_iff_left₀ (norm_nonneg _) (by positivity) (by norm_num)).mp h

/-- The OKLab chroma near gray is at least `|K J u|` over `3 fy²`, less the perturbation of each `Q` and the terms
that do not vanish at gray. -/
theorem cok_ge (r g b fl fm fs fy : ℝ) (hg : 0 ≤ g) (hfm : 0 ≤ fm) (hfy : 0 < fy)
    (hl1 : 3 * fy ^ 2 * (1 - β) ≤ fl ^ 2 + fl * fm + fm ^ 2) (hl2 : fl ^ 2 + fl * fm + fm ^ 2 ≤ 3 * fy ^ 2 * (1 + β))
    (hs1 : 3 * fy ^ 2 * (1 - β) ≤ fs ^ 2 + fs * fm + fm ^ 2) (hs2 : fs ^ 2 + fs * fm + fm ^ 2 ≤ 3 * fy ^ 2 * (1 + β))
    (hcl : fl ^ 3 = L r g b) (hcm : fm ^ 3 = M r g b) (hcs : fs ^ 3 = S r g b) :
    ‖kmap (jmap ⟨r - g, b - g⟩)‖ - 22 / 10 * (2 * (g / 10 ^ 10)) -
        22 / 10 * γ * (58 / 100 * ‖(⟨r - g, b - g⟩ : ℂ)‖ + 2 * (g / 10 ^ 10)) ≤
      3 * fy ^ 2 * (cok fl fm fs + 373 / 10 ^ 10 * fm) := by
  set Q0 := 3 * fy ^ 2 with hQ0
  have hQ0pos : 0 < Q0 := by positivity
  have hβ : (0 : ℝ) < 1 - β := by unfold β; norm_num
  have hQl : 0 < fl ^ 2 + fl * fm + fm ^ 2 := lt_of_lt_of_le (by positivity) hl1
  have hQs : 0 < fs ^ 2 + fs * fm + fm ^ 2 := lt_of_lt_of_le (by positivity) hs1
  have dl := cube_diff fl fm hQl
  have ds := cube_diff fs fm hQs
  rw [hcl, hcm] at dl
  rw [hcs, hcm] at ds
  set u : ℂ := ⟨r - g, b - g⟩ with hu
  set t := g / 10 ^ 10 with ht
  have htpos : 0 ≤ t := by positivity
  set w : ℂ := ⟨L r g b - M r g b, S r g b - M r g b⟩ with hw
  set e : ℂ := ⟨(L r g b - M r g b) * (Q0 / (fl ^ 2 + fl * fm + fm ^ 2) - 1),
    (S r g b - M r g b) * (Q0 / (fs ^ 2 + fs * fm + fm ^ 2) - 1)⟩ with he
  have hscale : (Q0 : ℂ) * ⟨fl - fm, fs - fm⟩ = w + e := by
    apply Complex.ext
    · simp only [Complex.mul_re, Complex.ofReal_re, Complex.ofReal_im, Complex.add_re, hw, he, dl]
      field_simp
      ring
    · simp only [Complex.mul_im, Complex.ofReal_re, Complex.ofReal_im, Complex.add_im, hw, he, ds]
      field_simp
      ring
  have hwj : w = jmap u + ⟨t, t⟩ := by
    rw [hu, jmap_eq]
    apply Complex.ext <;> simp [hw, ht]
  have he_le : ‖e‖ ≤ γ * ‖w‖ :=
    perturb_le _ _ _ _ (ratio_near _ _ hQ0pos (by linarith) (by linarith))
      (ratio_near _ _ hQ0pos (by linarith) (by linarith))
  have hw_le : ‖w‖ ≤ 58 / 100 * ‖u‖ + 2 * t := by
    rw [hwj]
    calc ‖jmap u + ⟨t, t⟩‖ ≤ ‖jmap u‖ + ‖(⟨t, t⟩ : ℂ)‖ := norm_add_le _ _
      _ ≤ 58 / 100 * ‖u‖ + 2 * t := add_le_add (j_norm u) (norm_diag t htpos)
  have hkw : ‖kmap (jmap u)‖ - 22 / 10 * (2 * t) ≤ ‖kmap w‖ := by
    rw [hwj]
    unfold kmap
    rw [lin_add]
    have h1 := norm_add_ge (lin (19779984951 / 10 ^ 10) (4505937099 / 10 ^ 10) (259040371 / 10 ^ 10)
      (-8086757660 / 10 ^ 10) (jmap u)) (lin (19779984951 / 10 ^ 10) (4505937099 / 10 ^ 10) (259040371 / 10 ^ 10)
      (-8086757660 / 10 ^ 10) ⟨t, t⟩)
    have h2 := k_norm ⟨t, t⟩
    have h3 := norm_diag t htpos
    unfold kmap at h2
    nlinarith
  have hkv : ‖kmap w‖ - 22 / 10 * ‖e‖ ≤ Q0 * ‖kmap ⟨fl - fm, fs - fm⟩‖ := by
    have hsm : Q0 * ‖kmap ⟨fl - fm, fs - fm⟩‖ = ‖kmap (w + e)‖ := by
      rw [← hscale]
      unfold kmap
      rw [lin_smul, norm_mul, Complex.norm_real, Real.norm_of_nonneg hQ0pos.le]
    rw [hsm]
    unfold kmap
    rw [lin_add]
    have h1 := norm_add_ge (lin (19779984951 / 10 ^ 10) (4505937099 / 10 ^ 10) (259040371 / 10 ^ 10)
      (-8086757660 / 10 ^ 10) w) (lin (19779984951 / 10 ^ 10) (4505937099 / 10 ^ 10) (259040371 / 10 ^ 10)
      (-8086757660 / 10 ^ 10) e)
    have h2 := k_norm e
    unfold kmap at h2
    linarith
  have hcok : ‖kmap ⟨fl - fm, fs - fm⟩‖ - 373 / 10 ^ 10 * fm ≤ cok fl fm fs := by
    have h1 := norm_add_ge (kmap ⟨fl - fm, fs - fm⟩) ⟨0, 373 / 10 ^ 10 * fm⟩
    have hn : ‖(⟨axisA fl fm fs, axisB fl fm fs⟩ : ℂ)‖ = cok fl fm fs := by
      rw [Complex.norm_eq_sqrt_sq_add_sq]
      rfl
    rw [← axes_eq, norm_im, abs_of_nonneg (by positivity), hn] at h1
    linarith
  have hγ : (0 : ℝ) ≤ γ := by unfold γ; norm_num
  have hge : γ * ‖w‖ ≤ γ * (58 / 100 * ‖u‖ + 2 * t) := mul_le_mul_of_nonneg_left hw_le hγ
  nlinarith [mul_le_mul_of_nonneg_left hcok hQ0pos.le]

/-- **The gain bound near gray.** Let the depth be 0.384 or more, and each cube root within `fy / 64` of `fy`. Then
the lift of CIECAM97C in units of depth is at most the OKLab chroma and `2^-20`. -/
theorem near_gray (r g b fx fy fz fl fm fs : ℝ) (hr1 : r ≤ 1) (hg0 : 0 ≤ g) (hg1 : g ≤ 1)
    (hb1 : b ≤ 1) (hfy : 0 ≤ fy) (hfm : 0 ≤ fm)
    (hcx : fx ^ 3 = X r g b) (hcy : fy ^ 3 = Y r g b) (hcz : fz ^ 3 = Z r g b)
    (hcl : fl ^ 3 = L r g b) (hcm : fm ^ 3 = M r g b) (hcs : fs ^ 3 = S r g b)
    (hdepth : 384 / 1000 ≤ fy) (hnx : |fx - fy| ≤ fy / 64) (hnz : |fz - fy| ≤ fy / 64)
    (hnl : |fl - fy| ≤ fy / 64) (hnm : |fm - fy| ≤ fy / 64) (hns : |fs - fy| ≤ fy / 64) :
    (1 - fy) * cstar fx fy fz / 300 ≤ cok fl fm fs + 1 / 2 ^ 20 := by
  have hfy1 : fy ≤ 1 := by
    have h3 : fy ^ 3 ≤ 1 := by rw [hcy]; unfold Y; linarith
    exact (pow_le_one_iff_of_nonneg hfy (by norm_num)).mp h3
  have hself : |fy - fy| ≤ fy / 64 := by rw [sub_self, abs_zero]; positivity
  obtain ⟨qx1, -⟩ := q_near fx fy fy hfy hnx hself
  obtain ⟨qz1, -⟩ := q_near fy fz fy hfy hself hnz
  obtain ⟨ql1, ql2⟩ := q_near fl fm fy hfy hnl hnm
  obtain ⟨qs1, qs2⟩ := q_near fs fm fy hfy hns hnm
  have hβ : (0 : ℝ) < 1 - β := by unfold β; norm_num
  have hfypos : 0 < fy := by linarith
  have hβv : β = 129 / 4096 := rfl
  have hγv : γ = 129 / 3967 := rfl
  have hQmpos : 0 < 3 * fy ^ 2 * (1 - β) := by positivity
  have hC := cstar_le r g b fx fy fz _ hQmpos qx1 qz1 hcx hcy hcz
  have hlift := lift_le_kj ⟨r - g, b - g⟩
  have hkeep := kj_keeps ⟨r - g, b - g⟩
  have hok := cok_ge r g b fl fm fs fy hg0 hfm hfypos ql1 ql2 qs1 qs2 hcl hcm hcs
  have hC0 : 0 ≤ cstar fx fy fz := Real.sqrt_nonneg _
  have hfm1 : fm ≤ 65 / 64 := by
    have := (abs_le.mp hnm).2
    linarith
  have hP0 : (384 / 1000) ^ 2 ≤ fy ^ 2 := by nlinarith
  have hprod : fy ^ 2 * fm ≤ fy ^ 2 * (65 / 64) := mul_le_mul_of_nonneg_left hfm1 (by positivity)
  have e1 : 3 * fy ^ 2 * (cok fl fm fs + 373 / 10 ^ 10 * fm) =
      3 * (fy ^ 2 * cok fl fm fs) + 3 * (373 / 10 ^ 10) * (fy ^ 2 * fm) := by ring
  rw [e1, hγv] at hok
  have hlhs : (1 - fy) * cstar fx fy fz / 300 ≤ 77 / 37500 * (‖hmap ⟨r - g, b - g⟩‖ / (3 * fy ^ 2 * (1 - β))) := by
    have h1 : (1 - fy) / 300 ≤ 77 / 37500 := by linarith
    have h2 : 0 ≤ (1 - fy) / 300 := by linarith
    calc (1 - fy) * cstar fx fy fz / 300 = (1 - fy) / 300 * cstar fx fy fz := by ring
      _ ≤ 77 / 37500 * (‖hmap ⟨r - g, b - g⟩‖ / (3 * fy ^ 2 * (1 - β))) := mul_le_mul h1 hC hC0 (by norm_num)
  have hmid : 77 / 37500 * (‖hmap ⟨r - g, b - g⟩‖ / (3 * fy ^ 2 * (1 - β))) ≤
      4 / 5 * ‖kmap (jmap ⟨r - g, b - g⟩)‖ / (3 * fy ^ 2 * (1 - β)) := by
    rw [← mul_div_assoc]
    exact div_le_div_of_nonneg_right hlift hQmpos.le
  have hend : 4 / 5 * ‖kmap (jmap ⟨r - g, b - g⟩)‖ / (3 * fy ^ 2 * (1 - β)) ≤ cok fl fm fs + 1 / 2 ^ 20 := by
    rw [div_le_iff₀ hQmpos]
    have e2 : (cok fl fm fs + 1 / 2 ^ 20) * (3 * fy ^ 2 * (1 - β)) =
        3 * (1 - β) * (fy ^ 2 * cok fl fm fs) + 3 * (1 - β) / 2 ^ 20 * fy ^ 2 := by ring
    rw [e2, hβv]
    have hK0 := norm_nonneg (kmap (jmap ⟨r - g, b - g⟩))
    generalize ‖kmap (jmap ⟨r - g, b - g⟩)‖ = K at hK0 hkeep hok ⊢
    generalize ‖(⟨r - g, b - g⟩ : ℂ)‖ = U at hkeep hok
    generalize fy ^ 2 * cok fl fm fs = A at hok ⊢
    generalize fy ^ 2 * fm = Bm at hok hprod
    generalize fy ^ 2 = P at hP0 hprod ⊢
    have ht : g / 10 ^ 10 ≤ 1 / 10 ^ 10 := by gcongr
    have ht0 : 0 ≤ g / 10 ^ 10 := by positivity
    linarith
  linarith

end

end LuminanceCeiling.GainNear
