import Mathlib

/-!
# The exact CORDIC

`palette.c` turns a hue into a direction by CORDIC. Step `i` of this form does not shift right. It takes `(x, y)` to
`(2^i x - σ y, 2^i y + σ x)`, with the sign `σ` from the angle that remains. The numbers are whole numbers, and no step
cuts a bit.

The theorems:

- `step_norm`. A step multiplies the square of the magnitude by `4^i + 1`, for each sign.
- `run_norm`. Thus `n` steps multiply it by `gain n`, the product of `4^i + 1` for `i < n`. The signs do not change
  the magnitude. Only the direction depends on them.
- `step_is_product` and `lift_norm`. A step is the product with the Gaussian integer `2^i ± i`. Its phase is the turn,
  and its norm `4^i + 1` is the lift. The two signs are conjugates with one norm.
- `quarter_is_product`. A quarter turn is the product with `i`, a phase with no lift.
- `step_quarter` and `run_quarter`. A quarter turn commutes with each step. Thus a hue in any quadrant runs as a hue in
  the first quadrant, and a quarter turn of the result gives the same vector.
- `gain_two` and `gain_not_square`. The step `i = 0` gives the factor 2, and each other factor is odd. Thus `gain n` has
  exactly one factor of 2 for `n` from 1, and it is not a square. The exact closure is on the square of the magnitude.
- `coord_bound`. The square of each coordinate is at most `gain n` times the square of the start. Thus a signed
  register of `w` bits holds each coordinate where `gain n` times that square is less than `4^(w - 1)`.

The proofs do not bound the error of the angle. The angle table holds `atan 2^-i` to the nearest 2^-32 of a turn, and a
check measures the error of the direction.
-/

namespace LuminanceCeiling.Cordic

/-- The square of the magnitude of a vector. -/
def norm (v : ℤ × ℤ) : ℤ := v.1 ^ 2 + v.2 ^ 2

/-- Step `i` with the sign `σ`: a turn of `atan 2^-i` up where `σ` is true, and down where it is false. -/
def step (i : ℕ) (σ : Bool) (v : ℤ × ℤ) : ℤ × ℤ :=
  if σ then (2 ^ i * v.1 - v.2, 2 ^ i * v.2 + v.1) else (2 ^ i * v.1 + v.2, 2 ^ i * v.2 - v.1)

/-- The first `n` steps, with the sign of step `i` at `signs i`. -/
def run (signs : ℕ → Bool) : ℕ → ℤ × ℤ → ℤ × ℤ
  | 0, v => v
  | n + 1, v => step n (signs n) (run signs n v)

/-- The gain of `n` steps on the square of the magnitude. -/
def gain (n : ℕ) : ℤ := ∏ i ∈ Finset.range n, (4 ^ i + 1)

/-- A quarter turn. -/
def quarter (v : ℤ × ℤ) : ℤ × ℤ := (-v.2, v.1)

theorem four_pow (i : ℕ) : (4 : ℤ) ^ i = 2 ^ i * 2 ^ i := by
  rw [← mul_pow]
  norm_num

/-- A step multiplies the square of the magnitude by `4^i + 1`, for each sign. -/
theorem step_norm (i : ℕ) (σ : Bool) (v : ℤ × ℤ) : norm (step i σ v) = (4 ^ i + 1) * norm v := by
  rw [four_pow]
  cases σ <;> simp only [step, norm, Bool.false_eq_true, ↓reduceIte] <;> ring

/-- `n` steps multiply the square of the magnitude by `gain n`, for all signs. -/
theorem run_norm (signs : ℕ → Bool) (n : ℕ) (v : ℤ × ℤ) : norm (run signs n v) = gain n * norm v := by
  induction n with
  | zero => simp [run, gain]
  | succ n ih =>
    rw [run, step_norm, ih, gain, gain, Finset.prod_range_succ]
    ring

/-- A quarter turn commutes with a step. -/
theorem step_quarter (i : ℕ) (σ : Bool) (v : ℤ × ℤ) : step i σ (quarter v) = quarter (step i σ v) := by
  cases σ <;> simp only [step, quarter, Bool.false_eq_true, ↓reduceIte, Prod.mk.injEq] <;> constructor <;> ring

/-- A quarter turn commutes with a run. -/
theorem run_quarter (signs : ℕ → Bool) (n : ℕ) (v : ℤ × ℤ) : run signs n (quarter v) = quarter (run signs n v) := by
  induction n with
  | zero => rfl
  | succ n ih => rw [run, run, ih, step_quarter]

/-- A quarter turn keeps the square of the magnitude. -/
theorem quarter_norm (v : ℤ × ℤ) : norm (quarter v) = norm v := by
  simp only [norm, quarter]
  ring

/-- A step is a product of Gaussian integers: `x + y i` times `2^i + i` where `σ` is true, and `2^i - i` where it is
false. The phase of the factor is the turn of the step. -/
theorem step_is_product (i : ℕ) (σ : Bool) (v : ℤ × ℤ) :
    (⟨(step i σ v).1, (step i σ v).2⟩ : GaussianInt) =
      ⟨v.1, v.2⟩ * ⟨2 ^ i, if σ then 1 else -1⟩ := by
  cases σ <;> ext <;> simp [step, Zsqrtd.re_mul, Zsqrtd.im_mul] <;> ring

/-- The norm of the factor of a step is `4^i + 1` for each sign. This norm is the lift of the step. -/
theorem lift_norm (i : ℕ) (σ : Bool) :
    Zsqrtd.norm (⟨2 ^ i, if σ then 1 else -1⟩ : GaussianInt) = 4 ^ i + 1 := by
  rw [four_pow]
  cases σ <;> simp [Zsqrtd.norm]

/-- A quarter turn is the product with `i`, a phase with a norm of 1 and no lift. -/
theorem quarter_is_product (v : ℤ × ℤ) :
    (⟨(quarter v).1, (quarter v).2⟩ : GaussianInt) = ⟨v.1, v.2⟩ * ⟨0, 1⟩ ∧
      Zsqrtd.norm (⟨0, 1⟩ : GaussianInt) = 1 := by
  refine ⟨?_, by simp [Zsqrtd.norm]⟩
  ext <;> simp [quarter, Zsqrtd.re_mul, Zsqrtd.im_mul]

/-- The gain of `n + 1` steps is 2 times an odd number. -/
theorem gain_two (n : ℕ) : ∃ m : ℤ, gain (n + 1) = 2 * (2 * m + 1) := by
  induction n with
  | zero => exact ⟨0, by simp [gain]⟩
  | succ n ih =>
    obtain ⟨m, hm⟩ := ih
    have h4 : ∃ t : ℤ, (4 : ℤ) ^ (n + 1) = 2 * t := ⟨2 * 4 ^ n, by rw [pow_succ]; ring⟩
    obtain ⟨t, ht⟩ := h4
    refine ⟨2 * m * t + m + t, ?_⟩
    rw [gain, Finset.prod_range_succ, ← gain, hm, ht]
    ring

/-- The gain of `n + 1` steps is not a square. Thus the magnitude is the start times an irrational number. -/
theorem gain_not_square (n : ℕ) (r : ℤ) : gain (n + 1) ≠ r ^ 2 := by
  obtain ⟨m, hm⟩ := gain_two n
  intro h
  rw [hm] at h
  have h2 : (2 : ℤ) ∣ r := by
    have : (2 : ℤ) ∣ r ^ 2 := ⟨2 * m + 1, h.symm⟩
    exact Int.Prime.dvd_pow' (by norm_num) this
  obtain ⟨s, hs⟩ := h2
  have h4 : 2 * (2 * m + 1) = 4 * s ^ 2 := by rw [h, hs]; ring
  generalize s ^ 2 = u at h4
  omega

/-- The square of each coordinate is at most the gain times the square of the start. -/
theorem coord_bound (signs : ℕ → Bool) (n : ℕ) (v : ℤ × ℤ) :
    (run signs n v).1 ^ 2 ≤ gain n * norm v ∧ (run signs n v).2 ^ 2 ≤ gain n * norm v := by
  rw [← run_norm]
  unfold norm
  constructor <;> nlinarith [sq_nonneg (run signs n v).1, sq_nonneg (run signs n v).2]

/-- The gain of 3 steps: 2, 5 and 17. -/
example : gain 3 = 2 * 5 * 17 := by decide

/-- One step up from `(1, 0)` gives `(1, 1)`, at 45 degrees and a magnitude of √2. -/
example : step 0 true (1, 0) = (1, 1) ∧ norm (step 0 true (1, 0)) = 2 := by decide

end LuminanceCeiling.Cordic
