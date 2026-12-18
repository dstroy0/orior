/-!
# The sums that the functionals read

Each functional of the catalog reads a set through sums of integer products. These theorems give the identities that
the compression table states for them. Each holds over the integers with no float and no root.

- `sq_sum` (C18): the square of a sum is the sum of the squares plus twice the sum over its pairs. A line's squared
  sum less its own squares is thus twice its pairs, for any count of samples on the line.
- `diff_sq` (C17): the sum of squared differences of two frames is the sum of their squares less twice their
  products. The structure function is then twice the autocovariance at lag 0 less that at lag k.
- `frame_diff` (C3): a fixed term that two frames share leaves their difference.
- `transfer_line` (C14): charge that enters as whole electrons before the gain puts the variance on the line
  g (L - O) plus the level-free sum.
- `fano_thinned` (C16): a thinning with chance a / b moves the Fano factor f to 1 + q (f - 1), cross-multiplied.
- `crosstalk_*` (C20): the kernel of electrical crosstalk, its variance and covariances, and the neighbor route.
-/

namespace NoiseCatalog

/-- The sum over the unordered pairs of a list: each sample times each sample after it. -/
def pairs : List Int → Int
  | [] => 0
  | a :: l => a * l.sum + pairs l

/-- The sum of the squares of a list. -/
def squares (l : List Int) : Int := (l.map (fun d => d * d)).sum

theorem sq_sum (l : List Int) : l.sum * l.sum = squares l + 2 * pairs l := by
  induction l with
  | nil => simp [squares, pairs]
  | cons a l ih =>
    simp only [List.sum_cons, squares, List.map_cons, pairs] at *
    grind

/-- A line's squared sum less its squares: twice the sum over its pairs (C18, A_row for one row). -/
theorem line_pairs (l : List Int) : l.sum * l.sum - squares l = 2 * pairs l := by
  have := sq_sum l
  omega

/-- The products of two frames, sample by sample. -/
def products (x y : List Int) : Int := (List.zipWith (· * ·) x y).sum

theorem diff_sq (x y : List Int) (h : x.length = y.length) :
    squares (List.zipWith (· - ·) x y) = squares x + squares y - 2 * products x y := by
  induction x generalizing y with
  | nil => cases y <;> simp_all [squares, products]
  | cons a xs ih =>
    cases y with
    | nil => simp at h
    | cons b ys =>
      simp only [List.length_cons, Nat.add_right_cancel_iff] at h
      have := ih ys h
      simp only [squares, products, List.zipWith_cons_cons, List.map_cons, List.sum_cons] at *
      grind

theorem frame_diff (p s₀ s₁ n₀ n₁ : Int) : (p + s₁ + n₁) - (p + s₀ + n₀) = (s₁ - s₀) + (n₁ - n₀) := by
  omega

/-- C14. A voxel's mean level is `o + g * e`, with `e` the electrons before the gain. Its variance is `g * g * e`
plus the level-free sum `r`. The variance is then on the line `g * (level - o) + r`. -/
theorem transfer_line (g o e r : Int) : g * g * e + r = g * ((o + g * e) - o) + r := by
  grind

/-- C16, cross-multiplied. A count has mean `m` and second factorial moment `v`, its variance `v + m - m * m`. A
thinning with chance `a / b` maps the factorial moments to `a * m / b` and `a * a * v / (b * b)`. The thinned
variance, times `b * b`, is `a * a * v + a * b * m - a * a * m * m`. The theorem states f' = 1 + q (f - 1) with each
quotient cleared. -/
theorem fano_thinned (a b m v : Int) :
    (a * a * v + a * b * m - a * a * m * m) * (b * m) =
      (a * m) * b * (b * m + a * ((v + m - m * m) - m)) := by
  grind

/-- The kernel of electrical crosstalk with share `a / s`, cleared of `s`: the voxel's own draw at weight `s` and
each neighbor's at `a`. -/
def crosstalkKernel (a s : Int) : List Int := [a, s, a]

/-- C20: the variance of a crosstalk draw, times `s * s`, is `s * s + 2 * a * a` times the draw's own. -/
theorem crosstalk_variance (a s : Int) : squares (crosstalkKernel a s) = s * s + 2 * (a * a) := by
  simp [squares, crosstalkKernel]
  grind

/-- C20: the covariance at one step is `2 * a * s`, and at two steps `a * a`, each times the draw's own. -/
theorem crosstalk_covariance (a s : Int) :
    products [a, s] [s, a] = 2 * (a * s) ∧ products [a] [a] = a * a := by
  simp [products]
  grind

/-- C20, the neighbor route. The difference of a voxel and its x neighbor after the crosstalk has the kernel
`[a, s - a, a - s, -a]`. Its squares sum to twice `s * s - 2 * a * s + 2 * a * a`. Over `4 * s * s`, with a draw of
variance `2 σ²`, that is σ² (1 - 2α + 2α²). -/
theorem crosstalk_neighbor (a s : Int) :
    squares [a, s - a, a - s, -a] = 2 * (s * s - 2 * (a * s) + 2 * (a * a)) := by
  simp [squares]
  grind

end NoiseCatalog
