/-!
# The shapes of the terms, and the 1:1 rebuild of the pixels

A set is a field of exact integers over the frame `t`, the row `y` and the column `x`. Each deterministic category of
the catalog states its term in one of four shapes:

- a page: one value at each pixel, the same in each frame (the fixed pattern, PRNU, a constant region);
- a depth: one value at each index of one axis, in each frame (row and column bands, a drift);
- a coordinate: a list of points, each a place and a value (hot pixels, impulses, clipped samples, a telegraph pixel);
- a scalar: one value in each frame (the plane's term, a scale, a phase).

The term of each shape renders to a field. The strip takes the sum of the rendered terms out of the set, and the
restore adds it back.

- `rebuild`: for each list of terms, the restore of the strip gives each pixel back, 1:1.
- `deterministic_leaves_zero`: where the terms are the whole set, the strip leaves 0 at each pixel.
- `strip_leaves_drawn`: where the set is the terms plus a drawn field, the strip leaves the drawn field
  alone. The readings of the floor then read the drawn field alone, and shot is what they read there.
- `coordinate_off`: a coordinate term is 0 at each place off its points.
-/

namespace NoiseCatalog

/-- A set: the value at frame `t`, row `y` and column `x`. -/
abbrev Field := Nat → Nat → Nat → Int

/-- The axis of a depth term. -/
inductive Axis where
  | frame
  | row
  | column
  deriving DecidableEq, Repr

/-- A page: one value at each pixel, the same in each frame. -/
def page (p : Nat → Nat → Int) : Field := fun _ y x => p y x

/-- The index of a place along an axis. -/
def along (a : Axis) (t y x : Nat) : Nat :=
  match a with
  | .frame => t
  | .row => y
  | .column => x

/-- A depth: one value at each index of the axis `a`, in each frame. -/
def depth (a : Axis) (v : Nat → Nat → Int) : Field := fun t y x => v t (along a t y x)

/-- A scalar: one value in each frame. -/
def scalar (s : Nat → Int) : Field := fun t _ _ => s t

/-- A point of a coordinate term: its frame, row, column and value. -/
structure Point where
  t : Nat
  y : Nat
  x : Nat
  value : Int
  deriving DecidableEq, Repr

/-- A coordinate term: the sum of the values of its points at each place. -/
def coordinate (points : List Point) : Field := fun t y x =>
  ((points.filter (fun p => p.t == t && p.y == y && p.x == x)).map (·.value)).sum

/-- The sum of the rendered terms at each place. -/
def sumTerms (terms : List Field) : Field := fun t y x => (terms.map (fun f => f t y x)).sum

/-- The strip of a list of terms from a set. -/
def stripAll (set : Field) (terms : List Field) : Field := fun t y x => set t y x - sumTerms terms t y x

/-- The restore of a list of terms to the rest. -/
def restoreAll (rest : Field) (terms : List Field) : Field := fun t y x => rest t y x + sumTerms terms t y x

theorem rebuild (set : Field) (terms : List Field) : restoreAll (stripAll set terms) terms = set := by
  funext t y x
  simp only [restoreAll, stripAll]
  omega

theorem deterministic_leaves_zero (terms : List Field) : stripAll (sumTerms terms) terms = fun _ _ _ => 0 := by
  funext t y x
  simp only [stripAll]
  omega

theorem strip_leaves_drawn (terms : List Field) (drawn : Field) :
    stripAll (fun t y x => sumTerms terms t y x + drawn t y x) terms = drawn := by
  funext t y x
  simp only [stripAll]
  omega

theorem coordinate_off (points : List Point) (t y x : Nat) (h : ∀ p ∈ points, ¬(p.t = t ∧ p.y = y ∧ p.x = x)) :
    coordinate points t y x = 0 := by
  simp only [coordinate]
  have : points.filter (fun p => p.t == t && p.y == y && p.x == x) = [] := by
    rw [List.filter_eq_nil_iff]
    intro p hp
    have := h p hp
    simp only [Bool.and_eq_true, beq_iff_eq, Bool.not_eq_true]
    by_cases ht : p.t = t <;> by_cases hy : p.y = y <;> by_cases hx : p.x = x <;> simp_all
  simp [this]

/-- A page of 2 rows and 2 columns, a row depth and one hot pixel, stripped and restored. -/
example :
    let set : Field := fun t y x => (t + 3 * y + 5 * x : Nat)
    let terms := [page (fun y x => (y * x : Nat)), depth .row (fun _ y => (y : Int)), coordinate [⟨1, 1, 1, 9⟩]]
    restoreAll (stripAll set terms) terms 1 1 1 = set 1 1 1 := by
  decide

end NoiseCatalog
