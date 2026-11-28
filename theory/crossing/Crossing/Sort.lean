/-!
# The radix sort of the device

The platform sorts `n` keys by their digits of 8 bits, the lowest digit first. One pass places each key by its digit
`d`. Its place is the count of keys with a lower digit, plus the count of keys before it with the same digit. The
threads of a pass each take one run of the keys, in order. Each thread counts each digit in its run. The prefix sum
(`Crossing.Scan`) of the counts, in the order of the digit and then the run, gives each run its first place for each
digit.

A thread then places the keys of its run in order. Each key thus takes the place above.

The theorems:

- `place_below`. Each place is below `n`.
- `place_digit`. A key of a lower digit takes a lower place.
- `place_stable`. Of two keys of one digit, the earlier one takes the lower place. The pass is stable.
- `place_injective`. No two keys share a place. With `place_below`, the pass is a permutation of the `n` places.
-/

namespace Crossing.Sort

/-- The sum of `f` over the values below `n`. -/
def sumTo (f : Nat → Nat) : Nat → Nat
  | 0 => 0
  | n + 1 => sumTo f n + f n

theorem sumTo_le (f g : Nat → Nat) (n : Nat) (h : ∀ k, k < n → f k ≤ g k) : sumTo f n ≤ sumTo g n := by
  induction n with
  | zero => exact Nat.le_refl _
  | succ n ih =>
    simp only [sumTo]
    have := ih (fun k hk => h k (by omega))
    have := h n (by omega)
    omega

theorem sumTo_congr (f g : Nat → Nat) (n : Nat) (h : ∀ k, k < n → f k = g k) : sumTo f n = sumTo g n := by
  have h1 := sumTo_le f g n (fun k hk => Nat.le_of_eq (h k hk))
  have h2 := sumTo_le g f n (fun k hk => Nat.le_of_eq (h k hk).symm)
  omega

theorem sumTo_add (f g : Nat → Nat) (n : Nat) : sumTo (fun k => f k + g k) n = sumTo f n + sumTo g n := by
  induction n with
  | zero => rfl
  | succ n ih => simp only [sumTo, ih]; omega

theorem sumTo_one (n : Nat) : sumTo (fun _ => 1) n = n := by
  induction n with
  | zero => rfl
  | succ n ih => simp only [sumTo, ih]

/-- 1 where the test holds, else 0. -/
def ind (p : Prop) [Decidable p] : Nat := if p then 1 else 0

/-- The keys below `n` of a lower digit than the key at `i`. -/
def lower (d : Nat → Nat) (n i : Nat) : Nat := sumTo (fun k => ind (d k < d i)) n

/-- The keys before `i` of the digit of the key at `i`. -/
def before (d : Nat → Nat) (i : Nat) : Nat := sumTo (fun k => ind (d k = d i)) i

/-- The place of the key at `i` in the output of the pass. -/
def place (d : Nat → Nat) (n i : Nat) : Nat := lower d n i + before d i

/-- The keys below `n` that come before the key at `i` in the order of the pass. -/
def ahead (d : Nat → Nat) (n i : Nat) : Nat :=
  sumTo (fun k => ind (d k < d i) + ind (k < i ∧ d k = d i)) n

theorem before_within (d : Nat → Nat) (i m : Nat) (him : i ≤ m) :
    before d i = sumTo (fun k => ind (k < i ∧ d k = d i)) m := by
  induction m with
  | zero =>
    have : i = 0 := by omega
    subst this; rfl
  | succ m ih =>
    by_cases h : i = m + 1
    · subst h
      unfold before
      apply sumTo_congr
      intro k hk
      simp [ind, hk]
    · rw [ih (by omega), sumTo]
      have : ¬(m < i) := by omega
      simp [ind, this]

theorem place_ahead (d : Nat → Nat) (n i : Nat) (hi : i < n) : place d n i = ahead d n i := by
  unfold place ahead lower
  rw [before_within d i n (by omega), sumTo_add]

/-- The keys ahead of `i`, with the key at `i` itself left out of the count. -/
def skip (d : Nat → Nat) (i k : Nat) : Nat := if k = i then 0 else ind (d k < d i) + ind (k < i ∧ d k = d i)

theorem ahead_skip (d : Nat → Nat) (n i : Nat) : ahead d n i = sumTo (skip d i) n := by
  unfold ahead
  apply sumTo_congr
  intro k _
  unfold skip
  by_cases hk : k = i
  · subst hk; simp [ind]
  · simp [hk]

theorem skip_le (d : Nat → Nat) (i k : Nat) : skip d i k ≤ 1 := by
  unfold skip ind
  split
  · omega
  · split <;> split <;> omega

theorem skip_sum (d : Nat → Nat) (i m : Nat) (him : i < m) : sumTo (skip d i) m ≤ m - 1 := by
  induction m with
  | zero => omega
  | succ m ih =>
    simp only [sumTo]
    by_cases hm : m = i
    · subst hm
      have hzero : skip d m m = 0 := by simp [skip]
      have := sumTo_le (skip d m) (fun _ => 1) m (fun k _ => skip_le d m k)
      rw [sumTo_one] at this
      omega
    · have := ih (by omega)
      have := skip_le d i m
      omega

theorem place_below (d : Nat → Nat) (n i : Nat) (hi : i < n) : place d n i < n := by
  rw [place_ahead d n i hi, ahead_skip]
  have := skip_sum d i n hi
  omega

theorem place_digit (d : Nat → Nat) (n i j : Nat) (hi : i < n) (hj : j < n) (h : d i < d j) :
    place d n i < place d n j := by
  rw [place_ahead d n i hi, place_ahead d n j hj]
  unfold ahead
  -- each key ahead of `i` is ahead of `j`, and so is `i` itself
  have hpoint : ∀ k, k < n →
      ind (d k < d i) + ind (k < i ∧ d k = d i) + ind (k = i) ≤ ind (d k < d j) + ind (k < j ∧ d k = d j) := by
    intro k _
    by_cases hk : k = i
    · subst hk
      simp only [ind]
      split <;> (try split) <;> (try split) <;> (try split) <;> (try split) <;> omega
    · simp only [ind]
      split <;> (try split) <;> (try split) <;> (try split) <;> (try split) <;> omega
  have hsum := sumTo_le _ _ n hpoint
  rw [sumTo_add, sumTo_add] at hsum
  have hself : 1 ≤ sumTo (fun k => ind (k = i)) n := by
    have : ∀ m, i < m → 1 ≤ sumTo (fun k => ind (k = i)) m := by
      intro m him
      induction m with
      | zero => omega
      | succ m ih =>
        simp only [sumTo]
        by_cases hm : m = i
        · subst hm; simp [ind]
        · have := ih (by omega); omega
    exact this n hi
  rw [sumTo_add]
  omega

theorem place_stable (d : Nat → Nat) (n i j : Nat) (hd : d i = d j) (hij : i < j) :
    place d n i < place d n j := by
  unfold place
  have hlower : lower d n i = lower d n j := by unfold lower; rw [hd]
  rw [hlower]
  unfold before
  -- the keys before `j` of its digit are those before `i`, then `i`, then those between
  have : ∀ m, i < m → m ≤ j →
      sumTo (fun k => ind (d k = d i)) i + 1 ≤ sumTo (fun k => ind (d k = d j)) m := by
    intro m him hmj
    induction m with
    | zero => omega
    | succ m ih =>
      simp only [sumTo]
      by_cases hm : m = i
      · subst hm
        have hsame : sumTo (fun k => ind (d k = d m)) m = sumTo (fun k => ind (d k = d j)) m := by
          rw [hd]
        rw [hsame]
        simp [ind, hd]
      · have := ih (by omega) (by omega)
        omega
  have := this j hij (Nat.le_refl _)
  omega

theorem place_injective (d : Nat → Nat) (n i j : Nat) (hi : i < n) (hj : j < n) (h : place d n i = place d n j) :
    i = j := by
  rcases Nat.lt_trichotomy i j with hij | hij | hij
  · rcases Nat.lt_trichotomy (d i) (d j) with hd | hd | hd
    · have := place_digit d n i j hi hj hd; omega
    · have := place_stable d n i j hd hij; omega
    · have := place_digit d n j i hj hi hd; omega
  · exact hij
  · rcases Nat.lt_trichotomy (d i) (d j) with hd | hd | hd
    · have := place_digit d n i j hi hj hd; omega
    · have := place_stable d n j i hd.symm hij; omega
    · have := place_digit d n j i hj hi hd; omega

/-! ## A pass over the order of the pass before it -/

/-- The place of key `e` in the output of a pass by digit `d`. The keys stand at the places `r` before the pass. The
    place is the count of the keys of a lower digit, plus the keys of its digit that stand before it. -/
def placeAt (d r : Nat → Nat) (n e : Nat) : Nat := sumTo (fun f => ind (d f < d e) + ind (r f < r e ∧ d f = d e)) n

theorem placeAt_digit (d r : Nat → Nat) (n a b : Nat) (ha : a < n) (h : d a < d b) :
    placeAt d r n a < placeAt d r n b := by
  unfold placeAt
  have hpoint : ∀ f, f < n →
      ind (d f < d a) + ind (r f < r a ∧ d f = d a) + ind (f = a) ≤ ind (d f < d b) + ind (r f < r b ∧ d f = d b) := by
    intro f _
    by_cases hf : f = a
    · subst hf
      simp only [ind]
      split <;> (try split) <;> (try split) <;> (try split) <;> (try split) <;> omega
    · simp only [ind]
      split <;> (try split) <;> (try split) <;> (try split) <;> (try split) <;> omega
  have hsum := sumTo_le _ _ n hpoint
  rw [sumTo_add] at hsum
  have hself : 1 ≤ sumTo (fun f => ind (f = a)) n := by
    have : ∀ m, a < m → 1 ≤ sumTo (fun f => ind (f = a)) m := by
      intro m ham
      induction m with
      | zero => omega
      | succ m ih =>
        simp only [sumTo]
        by_cases hm : m = a
        · subst hm; simp [ind]
        · have := ih (by omega); omega
    exact this n ha
  omega

theorem placeAt_stable (d r : Nat → Nat) (n a b : Nat) (ha : a < n) (hd : d a = d b) (h : r a < r b) :
    placeAt d r n a < placeAt d r n b := by
  unfold placeAt
  have hpoint : ∀ f, f < n →
      ind (d f < d a) + ind (r f < r a ∧ d f = d a) + ind (f = a) ≤ ind (d f < d b) + ind (r f < r b ∧ d f = d b) := by
    intro f _
    by_cases hf : f = a
    · subst hf
      simp only [ind]
      split <;> (try split) <;> (try split) <;> (try split) <;> (try split) <;> omega
    · simp only [ind]
      split <;> (try split) <;> (try split) <;> (try split) <;> (try split) <;> omega
  have hsum := sumTo_le _ _ n hpoint
  rw [sumTo_add] at hsum
  have hself : 1 ≤ sumTo (fun f => ind (f = a)) n := by
    have : ∀ m, a < m → 1 ≤ sumTo (fun f => ind (f = a)) m := by
      intro m ham
      induction m with
      | zero => omega
      | succ m ih =>
        simp only [sumTo]
        by_cases hm : m = a
        · subst hm; simp [ind]
        · have := ih (by omega); omega
    exact this n ha
  omega

/-- The order of a pass: a lower digit first, then the order of the places before the pass. -/
def passBefore (d r : Nat → Nat) (a b : Nat) : Prop := d a < d b ∨ (d a = d b ∧ r a < r b)

theorem placeAt_order (d r : Nat → Nat) (n a b : Nat) (ha : a < n) (hb : b < n) (hne : r a ≠ r b) :
    placeAt d r n a < placeAt d r n b ↔ passBefore d r a b := by
  constructor
  · intro h
    unfold passBefore
    rcases Nat.lt_trichotomy (d a) (d b) with hd | hd | hd
    · exact Or.inl hd
    · rcases Nat.lt_or_gt_of_ne hne with hr | hr
      · exact Or.inr ⟨hd, hr⟩
      · have := placeAt_stable d r n b a hb hd.symm hr; omega
    · have := placeAt_digit d r n b a hb hd; omega
  · intro h
    rcases h with hd | ⟨hd, hr⟩
    · exact placeAt_digit d r n a b ha hd
    · exact placeAt_stable d r n a b ha hd hr

/-! ## The passes from the lowest digit up -/

/-- The digit of the key `key e` at pass `p`, in the base `base`. -/
def digit (base : Nat) (key : Nat → Nat) (p e : Nat) : Nat := key e / base ^ p % base

/-- The place of key `e` after `p` passes: the place of the input, then each pass over the places before it. -/
def placed (base : Nat) (key : Nat → Nat) (n : Nat) : Nat → Nat → Nat
  | 0 => fun e => e
  | p + 1 => fun e => placeAt (digit base key p) (placed base key n p) n e

/-- The order of the keys after `p` passes: a lower value of the low `p` digits first, then the order of the input. -/
def keyBefore (base : Nat) (key : Nat → Nat) (p a b : Nat) : Prop :=
  key a % base ^ p < key b % base ^ p ∨ (key a % base ^ p = key b % base ^ p ∧ a < b)

theorem low_split (base x p : Nat) :
    x % base ^ (p + 1) = x / base ^ p % base * base ^ p + x % base ^ p := by
  rw [Nat.pow_succ, Nat.mod_mul, Nat.add_comm, Nat.mul_comm]

theorem lex_lt (hi hi' lo lo' m : Nat) (hlo : lo < m) (hlo' : lo' < m) :
    hi * m + lo < hi' * m + lo' ↔ hi < hi' ∨ (hi = hi' ∧ lo < lo') := by
  constructor
  · intro h
    rcases Nat.lt_trichotomy hi hi' with hh | hh | hh
    · exact Or.inl hh
    · subst hh; exact Or.inr ⟨rfl, by omega⟩
    · have : hi' * m + m ≤ hi * m := by
        have := Nat.mul_le_mul_right m (show hi' + 1 ≤ hi from hh)
        rw [Nat.succ_mul] at this; exact this
      omega
  · intro h
    rcases h with hh | ⟨hh, hl⟩
    · have : hi * m + m ≤ hi' * m := by
        have := Nat.mul_le_mul_right m (show hi + 1 ≤ hi' from hh)
        rw [Nat.succ_mul] at this; exact this
      omega
    · subst hh; omega

theorem lex_eq (hi hi' lo lo' m : Nat) (hlo : lo < m) (hlo' : lo' < m) :
    hi * m + lo = hi' * m + lo' ↔ hi = hi' ∧ lo = lo' := by
  constructor
  · intro h
    rcases Nat.lt_trichotomy hi hi' with hh | hh | hh
    · have := (lex_lt hi hi' lo lo' m hlo hlo').mpr (Or.inl hh); omega
    · subst hh; exact ⟨rfl, by omega⟩
    · have := (lex_lt hi' hi lo' lo m hlo' hlo).mpr (Or.inl hh); omega
  · rintro ⟨rfl, rfl⟩; rfl

/-- After `p` passes, each key stands before another exactly as `keyBefore` orders them. The radix sort thus orders the
    keys by their low digits, and keys of equal low digits in the order of the input. -/
theorem placed_order (base : Nat) (hbase : 0 < base) (key : Nat → Nat) (n : Nat) (p : Nat) :
    ∀ a b, a < n → b < n → a ≠ b →
      (placed base key n p a < placed base key n p b ↔ keyBefore base key p a b) := by
  induction p with
  | zero =>
    intro a b _ _ _
    simp [placed, keyBefore, Nat.pow_zero, Nat.mod_one]
  | succ p ih =>
    intro a b ha hb hab
    -- the places before the pass are distinct, as the order of distinct keys is total
    have hne : placed base key n p a ≠ placed base key n p b := by
      intro heq
      have h1 : ¬keyBefore base key p a b := fun hk => by have := (ih a b ha hb hab).mpr hk; omega
      have h2 : ¬keyBefore base key p b a := fun hk => by have := (ih b a hb ha (Ne.symm hab)).mpr hk; omega
      unfold keyBefore at h1 h2
      rcases Nat.lt_trichotomy a b with h | h | h <;> omega
    show placeAt (digit base key p) (placed base key n p) n a < placeAt (digit base key p) (placed base key n p) n b ↔ _
    rw [placeAt_order _ _ n a b ha hb hne]
    unfold passBefore digit keyBefore
    rw [ih a b ha hb hab]
    unfold keyBefore
    have hm : 0 < base ^ p := Nat.pow_pos hbase
    have hla := Nat.mod_lt (key a) hm
    have hlb := Nat.mod_lt (key b) hm
    rw [low_split base (key a) p, low_split base (key b) p, lex_lt _ _ _ _ _ hla hlb,
      lex_eq _ _ _ _ _ hla hlb]
    constructor
    · rintro (h | ⟨h1, h2 | ⟨h3, h4⟩⟩)
      · exact Or.inl (Or.inl h)
      · exact Or.inl (Or.inr ⟨h1, h2⟩)
      · exact Or.inr ⟨⟨h1, h3⟩, h4⟩
    · rintro ((h | ⟨h1, h2⟩) | ⟨⟨h1, h3⟩, h4⟩)
      · exact Or.inl h
      · exact Or.inr ⟨h1, Or.inl h2⟩
      · exact Or.inr ⟨h1, Or.inr ⟨h3, h4⟩⟩

end Crossing.Sort
