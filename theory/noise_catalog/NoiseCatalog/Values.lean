import NoiseCatalog.Program

/-!
# The values of a plane: their bits, their contexts and the order of the strips

`kcr_strip.h` codes a value as its bit length in unary, the bits below its top bit, and its sign. The contexts of a
value come from values that the coder coded before it. This file proves three things.

1. `value_follow`: each value comes back from its own decisions.
2. `walk_restores`: a walk over a lattice gives each value back. It asks one thing of the order: each value that a
   context reads comes before it (`Ordered`).
3. `floor_ordered`: the strips of a floor have such an order. `compression_floor_ran` runs that order on the
   host. Each round codes the first column of each strip, and then the rest of each row.

`floor_restores` joins them. Each strip has a range of its own, and one model learns from all of them.
-/

namespace NoiseCatalog.Values

open NoiseCatalog.Range NoiseCatalog.Program

/-! ## One value -/

/-- The parts of a value: a step of its length, a bit that a model prices, a bit at even odds, and its sign. -/
inductive Part where
  | more (n : Nat)
  | mantissa (length slot : Nat)
  | even
  | sign
  deriving DecidableEq, Repr

/-- `kcr_strip_value` and `kcr_head_value` in the decode role. -/
def value {Q : Type} (q : Part → Q) : Prog Q Int :=
  (unary (fun n => q (.more n)) 32 0).bind (fun l => if l = 0 then .done 0 else
    (low (fun n node => q (.mantissa n (node - 1))) (q .even) l (l - 1) 1 1).bind (fun d =>
      .ask (q .sign) (fun n => .done (if n then -(d : Int) else (d : Int)))))

/-- The decisions of a value in the encode role. -/
def valueT {Q : Type} (q : Part → Q) (v : Int) : List (Q × Bool) :=
  unaryT (fun n => q (.more n)) (bitLength 64 v.natAbs) 32 0 ++ (if v = 0 then [] else
    lowT (fun n node => q (.mantissa n (node - 1))) (q .even) (bitLength 64 v.natAbs) v.natAbs
      (bitLength 64 v.natAbs - 1) 1 ++ [(q .sign, decide (v < 0))])

/-- Each value of a magnitude below 2^32 comes back. The coder's values lie inside 2^30. -/
theorem value_follow {Q : Type} [DecidableEq Q] (q : Part → Q) (v : Int) (h : v.natAbs < 2 ^ 32) :
    follow (value q) (valueT q v) = some v := by
  have h64 : v.natAbs < 2 ^ 64 := Nat.lt_trans h (by decide)
  have hl := bitLength_le 64 v.natAbs 32 h64 h
  refine follow_bind _ _ _ _ _ _ (unary_follow _ _ 32 0 (by omega) (by omega)) ?_
  by_cases hv : v = 0
  · subst hv
    simp [bitLength, follow]
  · obtain ⟨h1, h2, h3⟩ := bitLength_spec 64 v.natAbs h64 (by omega)
    have h0 : ¬ bitLength 64 v.natAbs = 0 := by omega
    simp only [h0, hv, ↓reduceIte]
    refine follow_bind _ _ _ _ _ _ (low_value _ _ _ _ h2 h3) ?_
    simp only [follow, ↓reduceIte, decide_eq_true_eq, Option.some.injEq]
    split <;> omega

/-- The parts that a decode may ask for, whatever the bytes. -/
def Part.Inside : Part → Prop
  | .more n => n < 32
  | .mantissa length slot => length < 34 ∧ slot < 3
  | .even => True
  | .sign => True

/-- Over any bytes, each part of a value lies inside the model's tables. -/
theorem value_every {Q : Type} (I : Q → Prop) (q : Part → Q) (h : ∀ p : Part, p.Inside → I (q p)) :
    Every (fun _ => True) I (value q) := by
  refine every_bind _ _ _ _ _ (unary_every I _ 0 32 (fun n hn => h (.more n) hn) 32 0 (by omega) (by omega)) ?_
  intro l hl
  by_cases h0 : l = 0
  · simp only [h0, ↓reduceIte]
    trivial
  · simp only [h0, ↓reduceIte]
    refine every_bind _ _ _ _ _ (low_every I _ _ (h .even trivial) 34
      (fun n node hn h1 h4 => h (.mantissa n (node - 1)) ⟨hn, by omega⟩) l (l - 1) 1 1 (by omega) (by omega) (by omega) (by omega)
      (by omega)) ?_
    intro d _
    exact ⟨h .sign trivial, fun _ => trivial⟩

/-! ## The contexts of a value -/

/-- `KcrNeighbors`. The parent and the value before are magnitudes. -/
structure Near where
  west : Int
  west2 : Int
  north : Int
  northWest : Int
  northEast : Int
  north2 : Int
  before : Int
  parent : Option Nat
  previous : Nat

/-- The contexts that price a value. -/
structure Contexts where
  bucket : Nat
  second : Nat
  third : Nat
  sign : Nat
  deriving DecidableEq, Repr

/-- `kcr_bucket`: two buckets an octave. -/
def bucket (sum : Nat) : Nat :=
  if sum = 0 then 0 else
    min (2 * bitLength 64 sum - 1 + (if 2 ≤ bitLength 64 sum then sum / 2 ^ (bitLength 64 sum - 2) % 2 else 0)) 31

/-- `kcr_sign_of`. -/
def signOf (v : Int) : Nat := if v = 0 then 0 else if 0 < v then 1 else 2

/-- `kcr_lengths_context`. -/
def lengths (west north : Int) : Nat := min (bitLength 64 west.natAbs) 11 * 12 + min (bitLength 64 north.natAbs) 11

/-- `kcr_contexts_formed`. -/
def formed (n : Near) : Contexts :=
  let near := 4 * (n.west.natAbs + n.north.natAbs) + 2 * (n.northWest.natAbs + n.northEast.natAbs)
  let sum := near + n.west2.natAbs + n.north2.natAbs + 3 * n.before.natAbs + 3 * n.previous + 2 * n.parent.getD 0
  ⟨bucket sum, 3 * bucket near + signOf n.west, lengths n.west n.north, 3 * signOf n.west + signOf n.north⟩

theorem bucket_lt (sum : Nat) : bucket sum < 32 := by
  unfold bucket
  split <;> omega

theorem signOf_lt (v : Int) : signOf v < 3 := by
  unfold signOf
  split
  · omega
  · split <;> omega

/-- Each context lies inside its table, whatever the neighbors. -/
theorem formed_inside (n : Near) :
    (formed n).bucket < 32 ∧ (formed n).second < 96 ∧ (formed n).third < 144 ∧ (formed n).sign < 9 := by
  have h1 := bucket_lt (4 * (n.west.natAbs + n.north.natAbs) + 2 * (n.northWest.natAbs + n.northEast.natAbs))
  have h2 := signOf_lt n.west
  have h3 := signOf_lt n.north
  refine ⟨bucket_lt _, ?_, ?_, ?_⟩
  · simp only [formed]; omega
  · simp only [formed, lengths]; omega
  · simp only [formed]; omega

/-! ## A walk over a lattice -/

/-- The walk of a decode: the contexts of each site come from the lattice as it stands. -/
def walk {S Q : Type} (idx : S → Nat) (q : S → (Nat → Int) → Part → Q) : List S → (Nat → Int) → Prog Q (Nat → Int)
  | [], y => .done y
  | s :: rest, y => (value (q s y)).bind (fun v => walk idx q rest (put y (idx s) v))

/-- The trace of an encode: the contexts of each site come from the whole lattice. -/
def walkT {S Q : Type} (idx : S → Nat) (q : S → (Nat → Int) → Part → Q) (x : Nat → Int) : List S → List (Q × Bool)
  | [] => []
  | s :: rest => valueT (q s x) (x (idx s)) ++ walkT idx q x rest

/-- Each place that a site reads holds its value before the site. `P` holds the places known at the start. -/
def Ordered {S : Type} (idx : S → Nat) (reads : S → Nat → Prop) : (Nat → Prop) → List S → Prop
  | _, [] => True
  | P, s :: rest => (∀ i, reads s i → P i) ∧ Ordered idx reads (fun i => P i ∨ i = idx s) rest

/-- The contexts of a site follow from the places that it reads. -/
def ReadsOnly {S Q : Type} (reads : S → Nat → Prop) (q : S → (Nat → Int) → Part → Q) : Prop :=
  ∀ s y x, (∀ i, reads s i → y i = x i) → q s y = q s x

theorem walk_follow {S Q : Type} [DecidableEq Q] (idx : S → Nat) (q : S → (Nat → Int) → Part → Q)
    (reads : S → Nat → Prop) (hq : ReadsOnly reads q) (x : Nat → Int) (hx : ∀ i, (x i).natAbs < 2 ^ 32)
    (order : List S) : ∀ (P : Nat → Prop) (y : Nat → Int), Ordered idx reads P order → (∀ i, P i → y i = x i) →
      ∃ z, follow (walk idx q order y) (walkT idx q x order) = some z ∧ (∀ i, P i → z i = x i) ∧
        (∀ s ∈ order, z (idx s) = x (idx s)) ∧ (∀ i, (∀ s ∈ order, i ≠ idx s) → z i = y i) := by
  induction order with
  | nil => intro P y _ hy; exact ⟨y, rfl, hy, by simp, by simp⟩
  | cons s rest ih =>
    intro P y ho hy
    obtain ⟨hr, hrest⟩ := ho
    have hs : q s y = q s x := hq s y x (fun i hi => hy i (hr i hi))
    obtain ⟨z, h1, h2, h3, h4⟩ := ih _ (put y (idx s) (x (idx s))) hrest (by
      intro i hi
      unfold put
      split
      · rename_i he; rw [he]
      · rename_i he
        rcases hi with hi | hi
        · exact hy i hi
        · exact absurd hi he)
    refine ⟨z, ?_, fun i hi => h2 i (Or.inl hi), ?_, ?_⟩
    · simp only [walk, walkT, hs]
      exact follow_bind _ _ _ _ _ _ (value_follow _ _ (hx _)) h1
    · intro r hm
      rcases List.mem_cons.mp hm with hm | hm
      · rw [hm]; exact h2 _ (Or.inr rfl)
      · exact h3 r hm
    · intro i hi
      rw [h4 i (fun r hr' => hi r (List.mem_cons_of_mem _ hr'))]
      simp [put, hi s (List.mem_cons_self ..)]

/-- A walk in order gives each of its values back from the coded streams, and it leaves each other place alone. -/
theorem walk_restores {S Q M : Type} [DecidableEq Q] (L : Learner Q M) (w : Q → Nat) (m : M) (idx : S → Nat)
    (q : S → (Nat → Int) → Part → Q) (reads : S → Nat → Prop) (hq : ReadsOnly reads q) (x y : Nat → Int)
    (hx : ∀ i, (x i).natAbs < 2 ^ 32) (order : List S) (P : Nat → Prop) (ho : Ordered idx reads P order)
    (hy : ∀ i, P i → y i = x i) :
    ∃ z, drive L w (coded L w m (walkT idx q x order)) m (walk idx q order y)
        (opened (coded L w m (walkT idx q x order))) = z ∧
      (∀ s ∈ order, z (idx s) = x (idx s)) ∧ (∀ i, (∀ s ∈ order, i ≠ idx s) → z i = y i) := by
  obtain ⟨z, h1, _, h3, h4⟩ := walk_follow idx q reads hq x hx order P y ho hy
  exact ⟨z, streams_restore L w m _ _ z h1, h3, h4⟩

/-- An order whose sites rise in `lt` is in order, where `P` holds each read or a site below gives it. -/
theorem ordered_of_lt {S : Type} (idx : S → Nat) (reads : S → Nat → Prop) (lt : S → S → Prop)
    (ha : ∀ a b, lt a b → ¬ lt b a) (order : List S) : ∀ (P : Nat → Prop), order.Pairwise lt →
      (∀ s ∈ order, ∀ i, reads s i → P i ∨ ∃ r ∈ order, lt r s ∧ i = idx r) → Ordered idx reads P order := by
  induction order with
  | nil => intros; trivial
  | cons s rest ih =>
    intro P hp hr
    rw [List.pairwise_cons] at hp
    refine ⟨?_, ih _ hp.2 ?_⟩
    · intro i hi
      rcases hr s (List.mem_cons_self ..) i hi with h | ⟨r, hm, hl, _⟩
      · exact h
      · rcases List.mem_cons.mp hm with hm | hm
        · rw [hm] at hl; exact absurd hl (ha _ _ hl)
        · exact absurd hl (ha _ _ (hp.1 r hm))
    · intro t ht i hi
      rcases hr t (List.mem_cons_of_mem _ ht) i hi with h | ⟨r, hm, hl, he⟩
      · exact Or.inl (Or.inl h)
      · rcases List.mem_cons.mp hm with hm | hm
        · rw [hm] at he; exact Or.inl (Or.inr he)
        · exact Or.inr ⟨r, hm, hl, he⟩

/-! ## The sites of a band and their neighbors -/

/-- `KcrBand`: where the band lies on the axes t, z, y and x, its extents, and its parent's place and extents. -/
structure Band where
  ot : Nat
  oz : Nat
  oy : Nat
  ox : Nat
  nt : Nat
  nz : Nat
  ny : Nat
  nx : Nat
  cls : Nat
  parent : Option (Nat → Nat → Nat)

/-- The strides of the lattice on t, z and y. A step on x is 1. -/
structure Strides where
  t : Nat
  z : Nat
  y : Nat

/-- The rows of a band, over t, z and y. -/
def Band.rows (b : Band) : Nat := b.nt * b.nz * b.ny

/-- The place in the lattice of column `x` of row `r`: `kcr_strip_row_found` and `found->start + x`. -/
def Band.at (g : Strides) (b : Band) (r x : Nat) : Nat :=
  (b.ot + r / (b.ny * b.nz)) * g.t + (b.oz + r / b.ny % b.nz) * g.z + (b.oy + r % b.ny) * g.y + b.ox + x

/-- `kcr_strip_contexts`: the neighbors as the C indexes them, `previous` the lattice before. -/
def Band.near (g : Strides) (b : Band) (previous : Nat → Int) (y : Nat → Int) (r x : Nat) : Near where
  west := if 0 < x then y (b.at g r x - 1) else 0
  west2 := if 1 < x then y (b.at g r x - 2) else 0
  north := if 0 < r % b.ny then y (b.at g r x - g.y) else 0
  northWest := if 0 < r % b.ny ∧ 0 < x then y (b.at g r x - g.y - 1) else 0
  northEast := if 0 < r % b.ny ∧ x + 1 < b.nx then y (b.at g r x - g.y + 1) else 0
  north2 := if 1 < r % b.ny then y (b.at g r x - 2 * g.y) else 0
  before := if 0 < r / (b.ny * b.nz) then y (b.at g r x - g.t) else 0
  parent := b.parent.map (fun p => (y (p r x)).natAbs)
  previous := (previous (b.at g r x)).natAbs

/-- The places that the contexts of a site read in its own lattice. -/
def Band.Reads (g : Strides) (b : Band) (r x i : Nat) : Prop :=
  (0 < x ∧ i = b.at g r (x - 1)) ∨ (1 < x ∧ i = b.at g r (x - 2)) ∨ (0 < r % b.ny ∧ i = b.at g (r - 1) x) ∨
    (0 < r % b.ny ∧ 0 < x ∧ i = b.at g (r - 1) (x - 1)) ∨ (0 < r % b.ny ∧ x + 1 < b.nx ∧ i = b.at g (r - 1) (x + 1)) ∨
    (1 < r % b.ny ∧ i = b.at g (r - 2) x) ∨ (0 < r / (b.ny * b.nz) ∧ i = b.at g (r - b.ny * b.nz) x) ∨
    (∃ p, b.parent = some p ∧ i = p r x)

theorem row_back (r n k : Nat) (h : k ≤ r % n) : (r - k) / n = r / n ∧ (r - k) % n = r % n - k := by
  rcases Nat.eq_zero_or_pos n with hn | hn
  · subst hn; simp
  · have h1 := Nat.div_add_mod r n
    have h2 := Nat.mod_lt r hn
    have h3 : r - k = (r % n - k) + n * (r / n) := by omega
    rw [h3, Nat.add_mul_div_left _ _ hn, Nat.add_mul_mod_self_left, Nat.div_eq_of_lt (by omega),
      Nat.mod_eq_of_lt (by omega)]
    omega

/-- `k` rows up is `k` strides back, where the band has them on y. -/
theorem at_north (g : Strides) (b : Band) (r x k : Nat) (h : k ≤ r % b.ny) :
    b.at g r x = b.at g (r - k) x + k * g.y := by
  obtain ⟨h1, h2⟩ := row_back r b.ny k h
  unfold Band.at
  rw [← Nat.div_div_eq_div_mul, ← Nat.div_div_eq_div_mul, h1, h2,
    show b.oy + r % b.ny = b.oy + (r % b.ny - k) + k by omega, Nat.add_mul _ k]
  omega

/-- One step back on t is one stride of t back. -/
theorem at_before (g : Strides) (b : Band) (r x : Nat) (h : 0 < r / (b.ny * b.nz)) :
    b.at g r x = b.at g (r - b.ny * b.nz) x + g.t := by
  have hp : 0 < b.ny * b.nz := by
    rcases Nat.eq_zero_or_pos (b.ny * b.nz) with h0 | h0
    · rw [h0] at h; simp at h
    · exact h0
  have hle : b.ny * b.nz ≤ r := by
    rcases Nat.lt_or_ge r (b.ny * b.nz) with hl | hl
    · rw [Nat.div_eq_of_lt hl] at h; omega
    · exact hl
  have hy : 0 < b.ny := Nat.pos_of_mul_pos_right hp
  have hr : r = (r - b.ny * b.nz) + b.ny * b.nz := by omega
  generalize r - b.ny * b.nz = u at hr
  subst hr
  unfold Band.at
  rw [Nat.add_div_right _ hp, Nat.add_mul_div_left _ _ hy, Nat.add_mod_right, Nat.add_mul_mod_self_left,
    show b.ot + (u / (b.ny * b.nz)).succ = b.ot + u / (b.ny * b.nz) + 1 by omega, Nat.add_mul _ 1]
  omega

/-- The neighbors follow from the places read. -/
theorem near_reads (g : Strides) (b : Band) (previous y y' : Nat → Int) (r x : Nat)
    (h : ∀ i, b.Reads g r x i → y i = y' i) : b.near g previous y r x = b.near g previous y' r x := by
  have hw : ∀ k, k ≤ x → b.at g r x - k = b.at g r (x - k) := by
    intro k hk; unfold Band.at; omega
  have hn1 : ∀ c, 0 < r % b.ny → b.at g r c = b.at g (r - 1) c + 1 * g.y := fun c hr => at_north g b r c 1 hr
  have hc : ∀ c d, b.at g (r - 1) (c + d) = b.at g (r - 1) c + d := by
    intro c d; unfold Band.at; omega
  unfold Band.near
  congr 1
  · split
    · rename_i hx
      rw [hw 1 hx]; exact h _ (Or.inl ⟨hx, rfl⟩)
    · rfl
  · split
    · rename_i hx
      rw [hw 2 hx]; exact h _ (Or.inr (Or.inl ⟨hx, rfl⟩))
    · rfl
  · split
    · rename_i hr
      rw [hn1 x hr, Nat.one_mul, Nat.add_sub_cancel]; exact h _ (Or.inr (Or.inr (Or.inl ⟨hr, rfl⟩)))
    · rfl
  · split
    · rename_i hr
      have he : b.at g r x - g.y - 1 = b.at g (r - 1) (x - 1) := by
        have := hc (x - 1) 1
        rw [show x - 1 + 1 = x by omega] at this
        rw [hn1 x hr.1, Nat.one_mul, Nat.add_sub_cancel]
        omega
      rw [he]; exact h _ (Or.inr (Or.inr (Or.inr (Or.inl ⟨hr.1, hr.2, rfl⟩))))
    · rfl
  · split
    · rename_i hr
      have he : b.at g r x - g.y + 1 = b.at g (r - 1) (x + 1) := by
        rw [hn1 x hr.1, Nat.one_mul, Nat.add_sub_cancel, hc]
      rw [he]; exact h _ (Or.inr (Or.inr (Or.inr (Or.inr (Or.inl ⟨hr.1, hr.2, rfl⟩)))))
    · rfl
  · split
    · rename_i hr
      rw [at_north g b r x 2 hr, Nat.add_sub_cancel]
      exact h _ (Or.inr (Or.inr (Or.inr (Or.inr (Or.inr (Or.inl ⟨hr, rfl⟩))))))
    · rfl
  · split
    · rename_i hr
      rw [at_before g b r x hr, Nat.add_sub_cancel]
      exact h _ (Or.inr (Or.inr (Or.inr (Or.inr (Or.inr (Or.inr (Or.inl ⟨hr, rfl⟩)))))))
    · rfl
  · cases hp : b.parent with
    | none => rfl
    | some p =>
      simp only [Option.map_some]
      rw [h _ (Or.inr (Or.inr (Or.inr (Or.inr (Or.inr (Or.inr (Or.inr ⟨p, hp, rfl⟩)))))))]

/-! ## The strips of a floor -/

/-- A value of a floor: its band, its row and its column in the band. -/
structure Site where
  b : Nat
  r : Nat
  x : Nat
  deriving DecidableEq, Repr

/-- A question of a floor: the strip that answers it, the class, the contexts and the part. -/
structure Ask where
  band : Nat
  strip : Nat
  cls : Nat
  contexts : Contexts
  part : Part
  deriving DecidableEq

/-- The question of a site over a lattice. -/
def question (g : Strides) (bands : Nat → Band) (previous : Nat → Int) (s : Site) (y : Nat → Int) (p : Part) : Ask :=
  ⟨s.b, s.x / 64, (bands s.b).cls, formed ((bands s.b).near g previous y s.r s.x), p⟩

/-- The strips of a floor in the order of `kcr_strips_of_level`: each band's strips from its first column. -/
def strips (bands : Nat → Band) (count : Nat) : List (Nat × Nat) :=
  (List.range count).flatMap (fun b => (List.range (((bands b).nx + 63) / 64)).map (fun k => (b, k)))

/-- `compression_strip_active`: strip `k` codes its row `n - k` in round `n`. -/
def active (bands : Nat → Band) (n : Nat) (s : Nat × Nat) : Bool := decide (s.2 ≤ n ∧ n - s.2 < (bands s.1).rows)

/-- One round: the first column of each strip, then the rest of the row of each strip. -/
def round (bands : Nat → Band) (count n : Nat) : List Site :=
  ((strips bands count).filter (active bands n)).map (fun s => ⟨s.1, n - s.2, 64 * s.2⟩) ++
    ((strips bands count).filter (active bands n)).flatMap (fun s =>
      (List.range (min 64 ((bands s.1).nx - 64 * s.2) - 1)).map (fun c => ⟨s.1, n - s.2, 64 * s.2 + (c + 1)⟩))

/-- The order of a floor over its rounds. -/
def floorOrder (bands : Nat → Band) (count rounds : Nat) : List Site := (List.range rounds).flatMap (round bands count)

/-- The rise of the order: the round, the first column or a later one, the band, the strip, the column. -/
def Below (a s : Site) : Prop :=
  a.r + a.x / 64 < s.r + s.x / 64 ∨ (a.r + a.x / 64 = s.r + s.x / 64 ∧
    (min 1 (a.x % 64) < min 1 (s.x % 64) ∨ (min 1 (a.x % 64) = min 1 (s.x % 64) ∧
      (a.b < s.b ∨ (a.b = s.b ∧ (a.x / 64 < s.x / 64 ∨ (a.x / 64 = s.x / 64 ∧ a.x % 64 < s.x % 64)))))))

theorem below_asymm (a s : Site) (h : Below a s) : ¬ Below s a := by
  unfold Below at *
  omega

/-- A column to the left in a row is below. In the same strip its column is less, and in a strip to the left its
round is. -/
theorem below_west (b r x d : Nat) (h0 : 0 < d) (h : d ≤ x) : Below ⟨b, r, x - d⟩ ⟨b, r, x⟩ := by
  unfold Below
  simp only
  rcases Nat.lt_or_ge ((x - d) / 64) (x / 64) with h1 | h1
  · omega
  · have h2 : (x - d) / 64 = x / 64 := by omega
    have h3 : (x - d) % 64 < x % 64 := by omega
    refine Or.inr ⟨by omega, ?_⟩
    by_cases h4 : (x - d) % 64 = 0
    · exact Or.inl (by omega)
    · exact Or.inr ⟨by omega, Or.inr ⟨trivial, Or.inr ⟨h2, h3⟩⟩⟩

theorem mem_strips (bands : Nat → Band) (count b k : Nat) :
    (b, k) ∈ strips bands count ↔ b < count ∧ 64 * k < (bands b).nx := by
  simp only [strips, List.mem_flatMap, List.mem_range, List.mem_map, Prod.mk.injEq]
  constructor
  · rintro ⟨b', hb, k', hk, rfl, rfl⟩
    exact ⟨hb, by omega⟩
  · rintro ⟨hb, hk⟩
    exact ⟨b, hb, k, by omega, rfl, rfl⟩

theorem strips_rise (bands : Nat → Band) (count : Nat) :
    (strips bands count).Pairwise (fun a s => a.1 < s.1 ∨ (a.1 = s.1 ∧ a.2 < s.2)) := by
  unfold strips
  rw [List.pairwise_flatMap]
  refine ⟨?_, ?_⟩
  · intro b _
    rw [List.pairwise_map]
    exact List.pairwise_lt_range.imp (fun h => Or.inr ⟨rfl, h⟩)
  · refine List.pairwise_lt_range.imp ?_
    intro a b h p hp s hs
    simp only [List.mem_map] at hp hs
    obtain ⟨_, _, rfl⟩ := hp
    obtain ⟨_, _, rfl⟩ := hs
    exact Or.inl h

/-- A site of a round, by its strip. -/
theorem mem_round (bands : Nat → Band) (count n : Nat) (s : Site) :
    s ∈ round bands count n ↔ s.b < count ∧ s.x < (bands s.b).nx ∧ s.r < (bands s.b).rows ∧ s.r + s.x / 64 = n := by
  obtain ⟨b, r, x⟩ := s
  simp only [round, List.mem_append, List.mem_map, List.mem_flatMap, List.mem_filter, active, decide_eq_true_eq,
    Site.mk.injEq, List.mem_range, Prod.exists, mem_strips]
  constructor
  · rintro (⟨b', k, ⟨⟨hb, hk⟩, h1, h2⟩, rfl, rfl, rfl⟩ | ⟨b', k, ⟨⟨hb, hk⟩, h1, h2⟩, c, hc, rfl, rfl, rfl⟩)
    · exact ⟨hb, hk, h2, by omega⟩
    · exact ⟨hb, by omega, h2, by omega⟩
  · rintro ⟨hb, hx, hr, hn⟩
    by_cases h0 : x % 64 = 0
    · refine Or.inl ⟨b, x / 64, ⟨⟨hb, by omega⟩, by omega, ?_⟩, rfl, by omega, by omega⟩
      rwa [show n - x / 64 = r by omega]
    · refine Or.inr ⟨b, x / 64, ⟨⟨hb, by omega⟩, by omega, ?_⟩, x % 64 - 1, by omega, rfl, by omega, by omega⟩
      rwa [show n - x / 64 = r by omega]

/-- The order holds each site of the floor whose round it runs. -/
theorem mem_floor (bands : Nat → Band) (count rounds : Nat) (s : Site) :
    s ∈ floorOrder bands count rounds ↔
      s.b < count ∧ s.x < (bands s.b).nx ∧ s.r < (bands s.b).rows ∧ s.r + s.x / 64 < rounds := by
  simp only [floorOrder, List.mem_flatMap, List.mem_range, mem_round]
  constructor
  · rintro ⟨n, hn, h1, h2, h3, h4⟩; exact ⟨h1, h2, h3, by omega⟩
  · rintro ⟨h1, h2, h3, h4⟩; exact ⟨_, h4, h1, h2, h3, rfl⟩

theorem round_rise (bands : Nat → Band) (count n : Nat) : (round bands count n).Pairwise Below := by
  have hs := (strips_rise bands count).filter (active bands n)
  have hact : ∀ s ∈ (strips bands count).filter (active bands n), s.2 ≤ n := by
    intro s h
    simp only [List.mem_filter, active, decide_eq_true_eq] at h
    exact h.2.1
  unfold round
  rw [List.pairwise_append, List.pairwise_map, List.pairwise_flatMap]
  refine ⟨?_, ⟨?_, ?_⟩, ?_⟩
  · refine hs.imp_of_mem ?_
    intro a s ha hs' h
    have := hact a ha
    have := hact s hs'
    unfold Below
    simp only
    omega
  · intro s _
    rw [List.pairwise_map]
    refine List.pairwise_lt_range.imp_of_mem ?_
    intro c d hc hd h
    rw [List.mem_range] at hc hd
    have h1 : (64 * s.2 + (c + 1)) / 64 = s.2 ∧ (64 * s.2 + (c + 1)) % 64 = c + 1 := by omega
    have h2 : (64 * s.2 + (d + 1)) / 64 = s.2 ∧ (64 * s.2 + (d + 1)) % 64 = d + 1 := by omega
    unfold Below
    simp only [h1, h2]
    exact Or.inr ⟨trivial, Or.inr ⟨by omega, Or.inr ⟨trivial, Or.inr ⟨trivial, by omega⟩⟩⟩⟩
  · refine hs.imp_of_mem ?_
    intro a s ha hs' h p hp t ht
    have := hact a ha
    have := hact s hs'
    simp only [List.mem_map, List.mem_range] at hp ht
    obtain ⟨c, hc, rfl⟩ := hp
    obtain ⟨d, hd, rfl⟩ := ht
    unfold Below
    simp only
    omega
  · intro p hp t ht
    simp only [List.mem_map, List.mem_flatMap, List.mem_range] at hp ht
    obtain ⟨a, ha, rfl⟩ := hp
    obtain ⟨s, hs', c, hc, rfl⟩ := ht
    have := hact a ha
    have := hact s hs'
    unfold Below
    simp only
    omega

theorem floor_rise (bands : Nat → Band) (count rounds : Nat) : (floorOrder bands count rounds).Pairwise Below := by
  unfold floorOrder
  rw [List.pairwise_flatMap]
  refine ⟨fun n _ => round_rise bands count n, List.pairwise_lt_range.imp ?_⟩
  intro a b h p hp t ht
  rw [mem_round] at hp ht
  unfold Below
  omega

/-- The place of a site, and the places that it reads. -/
def place (g : Strides) (bands : Nat → Band) (s : Site) : Nat := (bands s.b).at g s.r s.x

def siteReads (g : Strides) (bands : Nat → Band) (s : Site) (i : Nat) : Prop := (bands s.b).Reads g s.r s.x i

theorem question_reads (g : Strides) (bands : Nat → Band) (previous : Nat → Int) :
    ReadsOnly (siteReads g bands) (question g bands previous) := by
  intro s y x h
  funext p
  unfold question
  rw [near_reads g (bands s.b) previous y x s.r s.x h]

/-- The strips' order codes each neighbor first. `P` holds the floors above, and with them each parent. -/
theorem floor_ordered (g : Strides) (bands : Nat → Band) (count rounds : Nat) (P : Nat → Prop)
    (hp : ∀ b, b < count → ∀ p, (bands b).parent = some p → ∀ r x, r < (bands b).rows → x < (bands b).nx → P (p r x)) :
    Ordered (place g bands) (siteReads g bands) P (floorOrder bands count rounds) := by
  refine ordered_of_lt _ _ Below below_asymm _ P (floor_rise bands count rounds) ?_
  intro s hs i hi
  rw [mem_floor] at hs
  obtain ⟨hb, hx, hr, hn⟩ := hs
  have key : ∀ r x, r ≤ s.r → x < (bands s.b).nx → Below ⟨s.b, r, x⟩ s → i = (bands s.b).at g r x →
      ∃ t ∈ floorOrder bands count rounds, Below t s ∧ i = place g bands t := by
    intro r x h1 h2 h3 h4
    refine ⟨⟨s.b, r, x⟩, ?_, h3, h4⟩
    rw [mem_floor]
    refine ⟨hb, h2, by simp only; omega, ?_⟩
    unfold Below at h3
    simp only at *
    omega
  have hm : 0 < s.r % (bands s.b).ny → 0 < s.r := by
    intro h
    rcases Nat.eq_zero_or_pos s.r with h0 | h0
    · rw [h0] at h; simp at h
    · exact h0
  rcases hi with ⟨h, he⟩ | ⟨h, he⟩ | ⟨h, he⟩ | ⟨h, h', he⟩ | ⟨h, h', he⟩ | ⟨h, he⟩ | ⟨h, he⟩ | ⟨p, h, he⟩
  · exact Or.inr (key s.r (s.x - 1) (by omega) (by omega) (below_west s.b s.r s.x 1 (by omega) h) he)
  · exact Or.inr (key s.r (s.x - 2) (by omega) (by omega) (below_west s.b s.r s.x 2 (by omega) h) he)
  · have := hm h
    exact Or.inr (key (s.r - 1) s.x (by omega) hx (by unfold Below; simp only; omega) he)
  · have := hm h
    exact Or.inr (key (s.r - 1) (s.x - 1) (by omega) (by omega) (by unfold Below; simp only; omega) he)
  · have := hm h
    exact Or.inr (key (s.r - 1) (s.x + 1) (by omega) h' (by unfold Below; simp only; omega) he)
  · have := hm (by omega)
    exact Or.inr (key (s.r - 2) s.x (by omega) hx (by unfold Below; simp only; omega) he)
  · have h1 : 0 < s.r := by
      rcases Nat.eq_zero_or_pos s.r with h0 | h0
      · rw [h0] at h; simp at h
      · exact h0
    have h2 : 0 < (bands s.b).ny * (bands s.b).nz := by
      rcases Nat.eq_zero_or_pos ((bands s.b).ny * (bands s.b).nz) with h0 | h0
      · rw [h0] at h; simp at h
      · exact h0
    exact Or.inr (key (s.r - (bands s.b).ny * (bands s.b).nz) s.x (by omega) hx (by unfold Below; simp only; omega) he)
  · rw [he]; exact Or.inl (hp s.b hb p h s.r s.x hr hx)

/-- A floor comes back from its strips. Each strip is a stream of its own (`w`), and the one model `L` learns from all
of them in any way that follows the order. The lattice `y` needs the floors above, and the floor's values come back. -/
theorem floor_restores {M : Type} (L : Learner Ask M) (w : Ask → Nat) (m : M) (g : Strides) (bands : Nat → Band)
    (count rounds : Nat) (previous x y : Nat → Int) (hx : ∀ i, (x i).natAbs < 2 ^ 32) (P : Nat → Prop)
    (hp : ∀ b, b < count → ∀ p, (bands b).parent = some p → ∀ r c, r < (bands b).rows → c < (bands b).nx → P (p r c))
    (hy : ∀ i, P i → y i = x i) (hr : ∀ b, b < count → (bands b).rows + ((bands b).nx + 63) / 64 ≤ rounds + 1) :
    ∃ z, drive L w (coded L w m (walkT (place g bands) (question g bands previous) x (floorOrder bands count rounds))) m
        (walk (place g bands) (question g bands previous) (floorOrder bands count rounds) y)
        (opened (coded L w m
          (walkT (place g bands) (question g bands previous) x (floorOrder bands count rounds)))) = z ∧
      (∀ b r c, b < count → r < (bands b).rows → c < (bands b).nx →
        z ((bands b).at g r c) = x ((bands b).at g r c)) ∧
      (∀ i, (∀ s ∈ floorOrder bands count rounds, i ≠ place g bands s) → z i = y i) := by
  obtain ⟨z, h1, h2, h3⟩ := walk_restores L w m (place g bands) (question g bands previous) (siteReads g bands)
    (question_reads g bands previous) x y hx (floorOrder bands count rounds) P
    (floor_ordered g bands count rounds P hp) hy
  refine ⟨z, h1, ?_, h3⟩
  intro b r c hb hr' hc
  have := hr b hb
  exact h2 ⟨b, r, c⟩ ((mem_floor bands count rounds _).mpr ⟨hb, hc, hr', by simp only; omega⟩)

/-! ## Any bytes at all -/

/-- A question of a site lies inside the model's tables, where the class of its band does. -/
def Ask.Inside (a : Ask) : Prop :=
  a.cls < 40 ∧ a.contexts.bucket < 32 ∧ a.contexts.second < 96 ∧ a.contexts.third < 144 ∧ a.contexts.sign < 9 ∧
    a.part.Inside

theorem walk_every {S Q : Type} (I : Q → Prop) (idx : S → Nat) (q : S → (Nat → Int) → Part → Q) (order : List S)
    (h : ∀ s ∈ order, ∀ y p, p.Inside → I (q s y p)) : ∀ y, Every (fun _ => True) I (walk idx q order y) := by
  induction order with
  | nil => intro y; trivial
  | cons s rest ih =>
    intro y
    refine every_bind _ _ _ _ _ (value_every I _ (h s (List.mem_cons_self ..) y)) ?_
    intro v _
    exact ih (fun r hr => h r (List.mem_cons_of_mem _ hr)) _

/-- Over any bytes in any strip, each question of a floor's decode lies inside the model's tables. -/
theorem floor_damaged_inside {M : Type} (L : Learner Ask M) (w : Ask → Nat) (m : M) (s : Nat → List Nat) (g : Strides)
    (bands : Nat → Band) (count rounds : Nat) (previous y : Nat → Int) (hc : ∀ b, b < count → (bands b).cls < 40) :
    ∀ a ∈ asked L w s m (walk (place g bands) (question g bands previous) (floorOrder bands count rounds) y) (opened s),
      a.Inside := by
  refine asked_inside L w s _ _ _ m _ (walk_every Ask.Inside _ _ _ ?_ y)
  intro t ht y' p hp
  rw [mem_floor] at ht
  obtain ⟨h1, h2, h3, h4⟩ := formed_inside ((bands t.b).near g previous y' t.r t.x)
  exact ⟨hc t.b ht.1, h1, h2, h3, h4, hp⟩

end NoiseCatalog.Values
