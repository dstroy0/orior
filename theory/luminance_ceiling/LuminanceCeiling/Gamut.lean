/-!
# The sRGB gamut and the reach

`palette.c` maps an OKLab color to the linear channels of sRGB by the matrices of Ottosson. Each coefficient has ten
places, and thus `k` = 10^10 times it is a whole number. A color here is three whole numbers `L`, `a` and `b` at one
scale `q`: the color is `(L / q, a / q, b / q)`. The roots of the cones are at the scale `q k`, the cones at `(q k)³`,
and the channels at `q³ k⁴`. The arithmetic is exact, and `inGamut` is the test of sRGB with no margin.

`search` is the binary search of `palette_reach`. It takes `n` halvings of a width of `2^n` steps from `low`. The C
code halves the chroma from 0 to 0.5 twenty times. Each middle is a multiple of 2^-21 below 0.5, and a float holds each
such number with no error. Thus the steps of the float search are those of `search` with `n = 20`, at a step of 2^-21.

The theorems:

- `gray_inGamut`. A gray with a lightness from 0 to 1 is in sRGB. Each row of the inverse matrix adds to one.
- `search_within`, `search_held` and `search_edge`. Where `held low` is true, the search ends at a step that `held`
  accepts. The step after it is the top of the width, or `held` rejects it.
- `reach_valid`. Thus on each ray from a gray, the reach is in sRGB. One step of 2^-21 past it is out of sRGB, or it is
  the cap of 0.5.

The model does not state the error of a float. The C test accepts a channel past the edge by 10^-5 of the largest
channel. A check in the test suite measures the float reach against a reference in doubles. The search finds a
step where the ray leaves sRGB, but the proof does not make it the first. The check finds no ray that leaves twice.
-/

namespace LuminanceCeiling.Gamut

/-- The scale of the coefficients: 10^10. -/
def k : Int := 10000000000

/-- The root of the long cone, at the scale `q k`. -/
def longRoot (L a b : Int) : Int := L * k + 3963377774 * a + 2158037573 * b

/-- The root of the middle cone, at the scale `q k`. -/
def middleRoot (L a b : Int) : Int := L * k - 1055613458 * a - 638541728 * b

/-- The root of the short cone, at the scale `q k`. -/
def shortRoot (L a b : Int) : Int := L * k - 894841775 * a - 12914855480 * b

/-- The cube of a root. -/
def cube (x : Int) : Int := x * x * x

/-- The red channel, at the scale `q³ k⁴`. -/
def red (L a b : Int) : Int :=
  40767416621 * cube (longRoot L a b) - 33077115913 * cube (middleRoot L a b) + 2309699292 * cube (shortRoot L a b)

/-- The green channel, at the scale `q³ k⁴`. -/
def green (L a b : Int) : Int :=
  -12684380046 * cube (longRoot L a b) + 26097574011 * cube (middleRoot L a b) - 3413193965 * cube (shortRoot L a b)

/-- The blue channel, at the scale `q³ k⁴`. -/
def blue (L a b : Int) : Int :=
  -41960863 * cube (longRoot L a b) - 7034186147 * cube (middleRoot L a b) + 17076147010 * cube (shortRoot L a b)

/-- A channel is from 0 to 1. -/
def within (q x : Int) : Bool := 0 ≤ x && x ≤ q * q * q * (k * k * k * k)

/-- The color `(L / q, a / q, b / q)` is in sRGB. -/
def inGamut (q L a b : Int) : Bool := within q (red L a b) && within q (green L a b) && within q (blue L a b)

/-- A cube keeps the order of numbers from 0. -/
theorem cube_le (x y : Int) (hx : 0 ≤ x) (hxy : x ≤ y) : cube x ≤ cube y := by
  unfold cube
  have hy : 0 ≤ y := Int.le_trans hx hxy
  have h2 : x * x ≤ y * y := Int.mul_le_mul hxy hxy hx hy
  exact Int.mul_le_mul h2 hxy hx (Int.mul_nonneg hy hy)

/-- A gray with a lightness from 0 to 1 is in sRGB. -/
theorem gray_inGamut (q L : Int) (hL : 0 ≤ L) (hq : L ≤ q) : inGamut q L 0 0 = true := by
  have hroot : longRoot L 0 0 = L * k ∧ middleRoot L 0 0 = L * k ∧ shortRoot L 0 0 = L * k := by
    unfold longRoot middleRoot shortRoot
    omega
  have hk : (0 : Int) ≤ k := by decide
  have hlk : 0 ≤ L * k := Int.mul_nonneg hL hk
  have hcube : 0 ≤ cube (L * k) := by
    unfold cube
    exact Int.mul_nonneg (Int.mul_nonneg hlk hlk) hlk
  have htop : cube (L * k) ≤ cube (q * k) := cube_le _ _ hlk (Int.mul_le_mul_of_nonneg_right hq hk)
  have hscale : q * q * q * (k * k * k * k) = k * cube (q * k) := by
    unfold cube
    simp only [Int.mul_comm, Int.mul_left_comm]
  have hmul : k * cube (L * k) ≤ k * cube (q * k) := Int.mul_le_mul_of_nonneg_left htop hk
  have hlow : 0 ≤ k * cube (L * k) := Int.mul_nonneg hk hcube
  unfold inGamut within red green blue
  rw [hroot.1, hroot.2.1, hroot.2.2, hscale]
  generalize hx : cube (L * k) = x at hmul hlow
  generalize hy : cube (q * k) = y at hmul
  unfold k at *
  simp only [Bool.and_eq_true, decide_eq_true_eq]
  omega

/-- The binary search: `n` halvings of a width of `2^n` steps from `low`. -/
def search (held : Int → Bool) (low : Int) : Nat → Int
  | 0 => low
  | n + 1 => if held (low + 2 ^ n) then search held (low + 2 ^ n) n else search held low n

/-- The search ends from `low` up to the last step of the width. -/
theorem search_within (held : Int → Bool) (n : Nat) (low : Int) :
    low ≤ search held low n ∧ search held low n < low + 2 ^ n := by
  induction n generalizing low with
  | zero =>
    simp only [search, Int.pow_zero]
    omega
  | succ n ih =>
    have hp : (2 : Int) ^ (n + 1) = 2 ^ n + 2 ^ n := by rw [Int.pow_succ]; omega
    have hpos : (0 : Int) < 2 ^ n := Int.pow_pos (by decide)
    unfold search
    split
    · have := ih (low + 2 ^ n)
      omega
    · have := ih low
      omega

/-- Where `held low` is true, the search ends at a step that `held` accepts. -/
theorem search_held (held : Int → Bool) (n : Nat) (low : Int) (hl : held low = true) :
    held (search held low n) = true := by
  induction n generalizing low with
  | zero =>
    simpa [search] using hl
  | succ n ih =>
    unfold search
    split
    · next hm => exact ih (low + 2 ^ n) hm
    · exact ih low hl

/-- The step after the end is the top of the width, or `held` rejects it. -/
theorem search_edge (held : Int → Bool) (n : Nat) (low : Int) :
    search held low n + 1 = low + 2 ^ n ∨ held (search held low n + 1) = false := by
  induction n generalizing low with
  | zero =>
    left
    simp [search]
  | succ n ih =>
    have hp : (2 : Int) ^ (n + 1) = 2 ^ n + 2 ^ n := by rw [Int.pow_succ]; omega
    unfold search
    split
    · rcases ih (low + 2 ^ n) with h | h
      · left
        omega
      · right
        exact h
    · next hm =>
      rcases ih low with h | h
      · right
        rw [h]
        simpa using hm
      · right
        exact h

/-- The steps of the reach: 20 halvings of the chroma from 0 to 0.5, a step of 2^-21. -/
def halvings : Nat := 20

/-- On the ray from the gray `L` in the direction `(dx, dy)`, the color at step `c` is in sRGB. The chroma of a step is
`c / q` along that direction, with `L`, `dx` and `dy` at the scale `q`. -/
def held (q L dx dy : Int) (c : Int) : Bool := inGamut q L (c * dx) (c * dy)

/-- On each ray from a gray, the reach is in sRGB. One step past it is out of sRGB, or it is the cap. -/
theorem reach_valid (q L dx dy : Int) (hL : 0 ≤ L) (hq : L ≤ q) :
    held q L dx dy (search (held q L dx dy) 0 halvings) = true ∧
      (search (held q L dx dy) 0 halvings + 1 = 2 ^ halvings ∨
        held q L dx dy (search (held q L dx dy) 0 halvings + 1) = false) := by
  have h0 : held q L dx dy 0 = true := by
    unfold held
    simpa using gray_inGamut q L hL hq
  refine ⟨search_held _ halvings 0 h0, ?_⟩
  have := search_edge (held q L dx dy) halvings 0
  simpa using this

/-- The gray of a half, at the scale 2: its channels are within sRGB. -/
example : inGamut 2 1 0 0 = true := by decide

/-- The hypotheses of `reach_valid` hold, and the search meets a crossing. Along the red axis of OKLab at a lightness
of a half, at a scale of 64, step 8 is in sRGB and step 40 is not. -/
example : held 64 32 1 0 8 = true ∧ held 64 32 1 0 40 = false := by decide

end LuminanceCeiling.Gamut
