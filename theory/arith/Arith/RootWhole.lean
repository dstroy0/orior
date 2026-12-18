import Arith.Functions

/-!
# arith, the whole root

`arith_root_whole` takes the root of the double nearest its square as a guess, limited to `2 ^ 32 - 1`. One loop steps
the guess down while its square is past the square. The other steps it up while the square of the next is at most
the square. The theorems here hold for every guess. The guess sets the count of steps, and the loops give the exact
root whatever it is.

- `rootDown_square`. The loop down ends at a root whose square is at most the square.
- `rootUp_square`. The loop up keeps that, and ends at the largest root a word squares or at a root whose next square
  is past the square.
- `rootWhole_exact`. For each square of 64 bits, `r * r ≤ s < (r + 1) * (r + 1)`.
- `rootWhole_unique`. That bound holds for one root alone. That root is the whole part of the square root.
-/

namespace Arith.RootWhole

open Arith.Functions

/-- The loop down ends at a root at or below where it starts. -/
theorem rootDown_le_start (s : Nat) : ∀ (fuel r : Nat), rootDown s fuel r ≤ r
  | 0, r => by simp [rootDown]
  | fuel + 1, r => by
    unfold rootDown
    split
    · exact Nat.le_trans (rootDown_le_start s fuel (r - 1)) (Nat.sub_le r 1)
    · exact Nat.le_refl r

/-- With more fuel than the root it starts at, the loop down ends at a root whose square is at most `s`. -/
theorem rootDown_square (s : Nat) : ∀ (fuel r : Nat), r < fuel →
    rootDown s fuel r * rootDown s fuel r ≤ s
  | 0, r, h => absurd h (Nat.not_lt_zero r)
  | fuel + 1, r, h => by
    unfold rootDown
    split
    · rename_i past
      cases r with
      | zero => simp at past
      | succ r' => exact rootDown_square s fuel r' (by omega)
    · rename_i within
      exact Nat.le_of_not_lt within

/-- With more fuel than the steps left to `rootWholeMax`, the loop up keeps the square at most `s`. It ends at
`rootWholeMax`, or at a root whose next square is past `s`. -/
theorem rootUp_square (s : Nat) : ∀ (fuel r : Nat), r * r ≤ s → r ≤ rootWholeMax → rootWholeMax - r < fuel →
    rootUp s fuel r * rootUp s fuel r ≤ s ∧
      (rootUp s fuel r = rootWholeMax ∨ s < (rootUp s fuel r + 1) * (rootUp s fuel r + 1))
  | 0, r, _, _, h => absurd h (Nat.not_lt_zero _)
  | fuel + 1, r, hr, hmax, h => by
    unfold rootUp
    split
    · rename_i step
      exact rootUp_square s fuel (r + 1) step.2 (by omega) (by omega)
    · rename_i stop
      refine ⟨hr, ?_⟩
      by_cases at_max : r < rootWholeMax
      · exact Or.inr (Nat.lt_of_not_le (fun h' => stop ⟨at_max, h'⟩))
      · exact Or.inl (by omega)

/-- The largest root a word squares, squared and stepped once, is past each value of 64 bits. -/
theorem max_next_square : (rootWholeMax + 1) * (rootWholeMax + 1) = 2 ^ 64 := by decide

/-- The two loops from any guess at or below `rootWholeMax` end at the whole root of each value of 64 bits. -/
theorem loops_exact (s guess : Nat) (hs : s < 2 ^ 64) (guess_max : guess ≤ rootWholeMax) :
    rootUp s (rootWholeMax + 1) (rootDown s (guess + 1) guess) *
        rootUp s (rootWholeMax + 1) (rootDown s (guess + 1) guess) ≤ s ∧
      s < (rootUp s (rootWholeMax + 1) (rootDown s (guess + 1) guess) + 1) *
        (rootUp s (rootWholeMax + 1) (rootDown s (guess + 1) guess) + 1) := by
  have down_square := rootDown_square s (guess + 1) guess (Nat.lt_succ_self guess)
  have down_max : rootDown s (guess + 1) guess ≤ rootWholeMax :=
    Nat.le_trans (rootDown_le_start s (guess + 1) guess) guess_max
  have up := rootUp_square s (rootWholeMax + 1) (rootDown s (guess + 1) guess) down_square down_max (by omega)
  refine ⟨up.1, ?_⟩
  rcases up.2 with at_max | past
  · rw [at_max, max_next_square]
    exact hs
  · exact past

/-- The guess, limited to `rootWholeMax`, is at or below it. -/
theorem held_guess (g : Nat) : (if rootWholeMax < g then rootWholeMax else g) ≤ rootWholeMax := by
  split
  · exact Nat.le_refl _
  · rename_i h
    exact Nat.le_of_not_lt h

/-- `arith_root_whole` gives the whole root of each value of 64 bits. -/
theorem rootWhole_exact (s : Nat) (hs : s < 2 ^ 64) :
    rootWhole s * rootWhole s ≤ s ∧ s < (rootWhole s + 1) * (rootWhole s + 1) :=
  loops_exact s _ hs (held_guess (toUnsigned (root (ofInt s))))

/-- A root `r` with `r * r ≤ s < (r + 1) * (r + 1)` is the only such root. -/
theorem rootWhole_unique (s r t : Nat) (hr : r * r ≤ s ∧ s < (r + 1) * (r + 1))
    (ht : t * t ≤ s ∧ s < (t + 1) * (t + 1)) : r = t := by
  rcases Nat.lt_trichotomy r t with less | same | more
  · have : (r + 1) * (r + 1) ≤ t * t := Nat.mul_le_mul less less
    omega
  · exact same
  · have : (t + 1) * (t + 1) ≤ r * r := Nat.mul_le_mul more more
    omega

end Arith.RootWhole
