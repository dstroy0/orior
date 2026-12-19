/-!
# The tower's 5/3 step along one line, and the plan of its floors

`tower_lifting.h` lifts each line of a floor along one axis. Its lows come first and its highs after them. The host's
lift (`tower_host.c`) and the device's kernels read that one text. This file models it on exact integers.

A line here holds its values at the places below its length `n`. Past `n` the C reads whatever memory follows the
line, and `lineOf x n g` models that memory as any function `g`. Each theorem below holds for every `g`. So the step
reads its own line alone.

- `floorShift_one` and `floorShift_two`: `tower_floor_shift` at shifts 1 and 2 is the floor of the quotient.
- `forward_in_line` and `inverse_in_line`: for `n ≥ 2` the forward and the inverse read only the line.
- `inverse_forward`: for `n ≥ 2` the inverse of the forward gives each value of the line back, for every `g`.
- `forward_reads_past_one`: at `n = 1` the forward reads the place past the line, and some memory there moves the
  result. Every caller of the step skips an axis of extent below 2: `tower_host.c`, `tower_run.cu`, `tower_job.cu`,
  `tower_record.cu` and `arto_device.cu`. The theorem shows that the skip guards the step.
- `step_bound`: a line of values within `M` lifts to coefficients within `2 M`.
- `floors_le`: the plan of the floors halves each extent, the odd one up. An extent of at most `2^k` reaches 1 within
  `k` floors. 64 floors thus serve each extent below 2^64 - 1, where the C's half in a word never wraps.
  `TOWER_FLOORS_MAX` is 65.
-/

namespace NoiseCatalog.Tower

/-! ## The floor of a quotient -/

/-- `tower_floor_shift`: an arithmetic shift for a value at or above 0, and the negated shift of the negated value,
rounded up, below 0. -/
def floorShift (v : Int) (s : Nat) : Int :=
  if v ≥ 0 then v / (2 ^ s : Int) else -((-v + (2 ^ s : Int) - 1) / (2 ^ s : Int))

theorem floorShift_one (v : Int) : floorShift v 1 = v / 2 := by
  unfold floorShift
  split <;> omega

theorem floorShift_two (v : Int) : floorShift v 2 = v / 4 := by
  unfold floorShift
  split <;> omega

/-! ## The line -/

/-- The lows of a line of `n` values: half, the odd one up. -/
def lows (n : Nat) : Nat := (n + 1) / 2

/-- The highs of a line of `n` values: half, the odd one down. -/
def highs (n : Nat) : Nat := n / 2

theorem lows_highs (n : Nat) : lows n + highs n = n ∧ highs n ≤ lows n ∧ lows n ≤ highs n + 1 := by
  unfold lows highs
  omega

/-- The line as the C reads it: its own values below `n`, and the memory `g` past it. -/
def lineOf (x : Nat → Int) (n : Nat) (g : Nat → Int) : Nat → Int := fun a => if a < n then x a else g a

/-- `tower_high`: the odd value less the floor of the mean of its two even neighbors. The last odd value of an odd
line has one neighbor, and it counts twice. -/
def high (x : Nat → Int) (n j : Nat) : Int :=
  x (2 * j + 1) - floorShift (x (2 * j) + (if 2 * j + 2 < n then x (2 * j + 2) else x (2 * j))) 1

/-- `tower_forward_at`: the lows first, each the even value plus the rounded quarter of its two highs, and the highs
after them. -/
def forwardAt (x : Nat → Int) (n a : Nat) : Int :=
  if a ≥ lows n then high x n (a - lows n)
  else
    let before := if a > 0 then high x n (a - 1) else high x n 0
    let after := if a < highs n then high x n a else before
    x (2 * a) + floorShift (before + after + 2) 2

/-- `tower_even`: the even value back from the low at `i` and the highs beside it. -/
def even (c : Nat → Int) (n i : Nat) : Int :=
  let before := c (lows n + (if i > 0 then i - 1 else 0))
  let after := if i < highs n then c (lows n + i) else before
  c i - floorShift (before + after + 2) 2

/-- `tower_inverse_at`: an even place from its low, and an odd place from its high and the even values beside it. -/
def inverseAt (c : Nat → Int) (n a : Nat) : Int :=
  let j := a / 2
  if a % 2 = 0 then even c n j
  else
    let left := even c n j
    let right := if 2 * j + 2 < n then even c n (j + 1) else left
    c (lows n + j) + floorShift (left + right) 1

/-! ## The step reads its own line -/

theorem high_in_line (x g : Nat → Int) (n j : Nat) (hj : j < highs n) : high (lineOf x n g) n j = high x n j := by
  unfold highs at hj
  unfold high lineOf
  have h1 : 2 * j + 1 < n := by omega
  have h0 : 2 * j < n := by omega
  simp only [h1, h0, ↓reduceIte]
  split <;> simp_all

theorem forward_in_line (x g : Nat → Int) (n a : Nat) (hn : 2 ≤ n) (ha : a < n) :
    forwardAt (lineOf x n g) n a = forwardAt x n a := by
  have hh : 0 < highs n := by unfold highs; omega
  unfold forwardAt
  split
  · rename_i hge
    exact high_in_line x g n _ (by unfold lows highs at *; omega)
  · rename_i hlt
    have hlo : a < lows n := by omega
    have hb : a > 0 → a - 1 < highs n := by intro _; unfold lows highs at *; omega
    have h2a : 2 * a < n := by unfold lows at hlo; omega
    simp only [lineOf, h2a, ↓reduceIte]
    by_cases hp : a > 0
    · simp only [hp, ↓reduceIte, high_in_line x g n _ (hb hp)]
      split <;> rename_i hah
      · rw [high_in_line x g n _ hah]
      · rfl
    · simp only [hp, ↓reduceIte, high_in_line x g n 0 hh]
      split <;> rename_i hah
      · rw [high_in_line x g n _ hah]
      · rfl

theorem even_in_line (c g : Nat → Int) (n i : Nat) (hn : 2 ≤ n) (hi : i < lows n) :
    even (lineOf c n g) n i = even c n i := by
  have hl := lows_highs n
  have hb : lows n + (if i > 0 then i - 1 else 0) < n := by
    by_cases hp : i > 0 <;> simp only [hp, ↓reduceIte] <;> omega
  have ha : i < highs n → lows n + i < n := by intro _; omega
  have h0 : i < n := by omega
  unfold even lineOf
  simp only [h0, hb, ↓reduceIte]
  by_cases hih : i < highs n
  · simp only [hih, ha hih, ↓reduceIte]
  · simp only [hih, ↓reduceIte]

theorem inverse_in_line (c g : Nat → Int) (n a : Nat) (hn : 2 ≤ n) (ha : a < n) :
    inverseAt (lineOf c n g) n a = inverseAt c n a := by
  have hl := lows_highs n
  unfold inverseAt
  simp only
  split
  · rename_i h2
    exact even_in_line c g n _ hn (by unfold lows; omega)
  · rename_i h2
    have hj : a / 2 < lows n := by unfold lows; omega
    have hc : lows n + a / 2 < n := by unfold lows highs at *; omega
    rw [even_in_line c g n _ hn hj]
    simp only [lineOf, hc, ↓reduceIte]
    split
    · rename_i hn2
      rw [even_in_line c g n _ hn (by unfold lows; omega)]
    · rfl

/-! ## The inverse of the forward -/

theorem forward_high (x : Nat → Int) (n j : Nat) : forwardAt x n (lows n + j) = high x n j := by
  unfold forwardAt
  simp only [Nat.le_add_right, ↓reduceIte, ge_iff_le, Nat.add_sub_cancel_left]

theorem even_forward (x : Nat → Int) (n i : Nat) (hn : 2 ≤ n) (hi : i < lows n) :
    even (forwardAt x n) n i = x (2 * i) := by
  have hh : 0 < highs n := by unfold highs; omega
  unfold even
  simp only [forward_high]
  have hlow : ¬ (i ≥ lows n) := by omega
  unfold forwardAt
  simp only [hlow, ↓reduceIte]
  by_cases hp : i > 0
  · simp only [hp, ↓reduceIte]
    split <;> omega
  · simp only [hp, ↓reduceIte]
    split <;> omega

theorem inverse_forward_at (x : Nat → Int) (n a : Nat) (hn : 2 ≤ n) (ha : a < n) :
    inverseAt (forwardAt x n) n a = x a := by
  have hl := lows_highs n
  unfold inverseAt
  simp only
  split
  · rename_i h2
    rw [even_forward x n _ hn (by unfold lows; omega)]
    congr 1
    omega
  · rename_i h2
    have hj : a / 2 < lows n := by unfold lows; omega
    rw [even_forward x n _ hn hj, forward_high]
    unfold high
    have hodd : 2 * (a / 2) + 1 = a := by omega
    rw [hodd]
    split
    · rename_i hn2
      rw [even_forward x n _ hn (by unfold lows; omega)]
      have : 2 * (a / 2 + 1) = 2 * (a / 2) + 2 := by omega
      rw [this]
      omega
    · omega

/-- Two lines that agree below `n` give the same inverse there. -/
theorem inverse_congr (c c' : Nat → Int) (n a : Nat) (hn : 2 ≤ n) (ha : a < n) (h : ∀ b, b < n → c b = c' b) :
    inverseAt c n a = inverseAt c' n a := by
  have hc : c = lineOf c' n c := by
    funext b
    unfold lineOf
    split
    · exact h b (by assumption)
    · rfl
  rw [hc, inverse_in_line c' c n a hn ha]

/-- The inverse of the forward gives each value of a line of at least two values back, whatever memory lies past the
line. -/
theorem inverse_forward (x g g' : Nat → Int) (n a : Nat) (hn : 2 ≤ n) (ha : a < n) :
    inverseAt (lineOf (forwardAt (lineOf x n g) n) n g') n a = x a := by
  rw [inverse_in_line _ g' n a hn ha,
    inverse_congr _ (forwardAt x n) n a hn ha (fun b hb => forward_in_line x g n b hn hb)]
  exact inverse_forward_at x n a hn ha

/-! ## The line of one value -/

/-- At `n = 1` the forward reads the place past the line. With the line 0 and the memory 100 past it, the forward
gives 50, and with the memory 0 it gives 0. -/
theorem forward_reads_past_one :
    forwardAt (lineOf (fun _ => 0) 1 (fun _ => 100)) 1 0 = 50 ∧ forwardAt (lineOf (fun _ => 0) 1 (fun _ => 0)) 1 0 = 0 := by
  decide

/-! ## The bound of one step -/

theorem high_bound (x : Nat → Int) (n j : Nat) (M : Int) (hx : ∀ a, -M ≤ x a ∧ x a ≤ M) :
    -(2 * M) ≤ high x n j ∧ high x n j ≤ 2 * M := by
  unfold high
  rw [floorShift_one]
  have h1 := hx (2 * j + 1)
  have h0 := hx (2 * j)
  have h2 := hx (2 * j + 2)
  split <;> omega

/-- A line of values within `M` lifts to coefficients within `2 M`. Each high lies within `2 M`, and the rounded
quarter of two highs lies within `M`. -/
theorem step_bound (x : Nat → Int) (n a : Nat) (M : Int) (hx : ∀ a, -M ≤ x a ∧ x a ≤ M) :
    -(2 * M) ≤ forwardAt x n a ∧ forwardAt x n a ≤ 2 * M := by
  have hb0 := high_bound x n 0 M hx
  have hba := high_bound x n (a - 1) M hx
  have haa := high_bound x n a M hx
  have hal := high_bound x n (a - lows n) M hx
  have hxa := hx (2 * a)
  unfold forwardAt
  simp only [floorShift_two]
  repeat' split
  all_goals omega

/-! ## The plan of the floors -/

/-- One floor up: each extent halves, the odd one up. -/
def halve (e : Nat) : Nat := (e + 1) / 2

/-- The extent after `k` floors. -/
def halved : Nat → Nat → Nat
  | e, 0 => e
  | e, k + 1 => halved (halve e) k

theorem halve_le (e k : Nat) (h : e ≤ 2 ^ (k + 1)) : halve e ≤ 2 ^ k := by
  unfold halve
  rw [Nat.pow_succ] at h
  omega

/-- An extent of at most `2^k` reaches 1 within `k` floors. -/
theorem floors_le (k e : Nat) (h : e ≤ 2 ^ k) : halved e k ≤ 1 := by
  induction k generalizing e with
  | zero => simpa [halved] using h
  | succ k ih => exact ih (halve e) (halve_le e k h)

/-- The C halves in `unsigned long long`: `(extent + 1ULL) / 2ULL`. Below 2^64 - 1 the sum never wraps, and the
word's half equals the model's. -/
theorem halve_word (e : Nat) (h : e < 2 ^ 64 - 1) : ((e + 1) % 2 ^ 64) / 2 = halve e := by
  unfold halve
  rw [Nat.mod_eq_of_lt (by omega)]

/-- At 2^64 - 1 the sum wraps to 0, and the floor's extent falls to 0. The loop then stops, since no extent lies above
1. An extent of 2^64 - 1 would need a buffer of 2^64 - 1 coefficients, and `step.count` would wrap first. -/
theorem halve_word_wraps : ((2 ^ 64 - 1 + 1) % 2 ^ 64) / 2 = 0 := by decide

/-- An extent below 2^64 - 1 reaches 1 within 64 floors, inside `TOWER_FLOORS_MAX` of 65. -/
theorem floors_of_word (e : Nat) (h : e < 2 ^ 64 - 1) : halved e 64 ≤ 1 ∧ 64 < 65 :=
  ⟨floors_le 64 e (by omega), by decide⟩

/-! ## Rows -/

/-- The line 3, 7, 4, 9, 5 lifts to the lows 5, 6, 8 and the highs 4, 5, and the inverse gives it back. The high
at 1 is 7 less the floor of 7 / 2, and the low at 0 is 3 plus the floor of 10 / 4. -/
example :
    let x : Nat → Int := fun a => [3, 7, 4, 9, 5].getD a 0
    (List.range 5).map (forwardAt x 5) = [5, 6, 8, 4, 5] ∧
      (List.range 5).map (inverseAt (forwardAt x 5) 5) = [3, 7, 4, 9, 5] := by
  decide

end NoiseCatalog.Tower
