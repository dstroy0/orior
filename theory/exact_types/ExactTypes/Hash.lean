import ExactTypes.Karatsuba

/-!
# exact_types, the hash and the agreement

`orior_exact_hash` is FNV-1a over the limbs and the sign. `orior_exact_agreement_using` counts the positions whose
position one lag away carries the same value. A repeated position keeps its last entry. The scan
`agreement_without_order` gives that count with no memory. The order sorts the places by their hash once, then a
binary search finds each moved position. Each path gives the count of the scan.

- `fnvBasis`, `fnvPrime`, `fnvStep`, `hash`, `valid_eq`, `hash_eq`. A `valid` integer is unique at its width.
  Thus two equal integers take one hash.
- `posAt`, `valAt`, `moveBy`, `repeatedLater`, `foundOf`, `scanHit`, `scan`, `fold_count`,
  `repeatedLater_iff`, `foundOf_go`, `foundOf_spec`, `Fits`, `Agrees`, `moveBy_spec`, `EqualOn`, `scanHit_iff`,
  `scan_count`. The scan counts the entries that `Agrees`, where `equal` agrees with the integers.
- `Place`, `places`, `Sorted`, `mem_places`, `take_all`, `drop_head`. `Sorted` is the contract of `memor.sort`,
  a stable sort by the hash.
- `markRun`, `markGroups`, `markAll`, `markRun_append`, `markGroups_eq`, `markOf`, `markAll_eq`. The marks run
  by run take each place that a later entry with an equal position repeats.
- `placeAt`, `placeAt_eq`, `sorted_at`, `placeFirst`, `placeFirst_spec`. `exact_place_first` gives the first
  index whose hash is not below the hash that it finds.
- `Target`, `placeWalk`, `placeWalk_sound`, `placeWalk_finds`. The walk over the run of a hash finds a place
  with no mark and an equal position, where one exists.
- `secondHit`, `secondPass`, `secondHit_eq`. At the moved position, only the last entry has no mark. Thus the
  second pass takes an entry exactly where the scan takes it.
- `agreementUsing`, `agreementUsing_spec`, `agreement`, `equal_on`, `agreement_spec`. Each path of
  `orior_exact_agreement_using` gives the count of the scan. Where the pool does not meet `moved`, the count is 0.
-/

namespace ExactTypes.Hash

open ExactTypes.Limbs ExactTypes.Integer ExactTypes.Karatsuba

/-! ## The hash -/

/-- The FNV-1a offset basis. -/
def fnvBasis : BitVec 64 := 0xCBF29CE484222325#64

/-- The FNV-1a prime. -/
def fnvPrime : BitVec 64 := 0x100000001B3#64

/-- One step of FNV-1a: the word into the hash with an exclusive or, then a multiply by the prime. -/
def fnvStep (h word : BitVec 64) : BitVec 64 := (h ^^^ word) * fnvPrime

/-- `orior_exact_hash`: FNV-1a over the limbs, then over the sign as an `embed_u32`. -/
def hash (x : Exact) : BitVec 64 :=
  fnvStep (x.limb.foldl (fun h limb => fnvStep h (limb.setWidth 64)) fnvBasis) ((BitVec.ofInt 32 x.sign).setWidth 64)

/-- Two `valid` integers at one width that denote one integer have the same limbs and the same sign. -/
theorem valid_eq (width : Nat) (x y : Exact) (hx : x.valid width) (hy : y.valid width) (h : x.int = y.int) :
    x = y := by
  have xc := valid_cases width x hx
  have yc := valid_cases width y hy
  unfold Exact.int at h
  have same : x.sign = y.sign ∧ value x.limb = value y.limb := by
    rcases xc with ⟨xs, xp⟩ | ⟨xs, xp⟩ | ⟨xs, xp⟩ <;> rcases yc with ⟨ys, yp⟩ | ⟨ys, yp⟩ | ⟨ys, yp⟩ <;>
      rw [xs, ys] at h <;> refine ⟨by omega, ?_⟩ <;> omega
  have limbs := value_inj x.limb y.limb (by rw [hx.1, hy.1]) same.2
  cases x
  cases y
  simp only at limbs same
  rw [limbs, same.1]

/-- Two `valid` integers at one width that denote one integer take one hash. -/
theorem hash_eq (width : Nat) (x y : Exact) (hx : x.valid width) (hy : y.valid width) (h : x.int = y.int) :
    hash x = hash y := by
  rw [valid_eq width x y hx hy h]

/-! ## The scan -/

/-- The position at an entry. -/
def posAt (positions : List Exact) (entry : Nat) : Exact := positions.getD entry ⟨[], 0⟩

/-- The value at an entry. -/
def valAt (values : List (BitVec 64)) (entry : Nat) : BitVec 64 := values.getD entry 0#64

/-- `orior_exact_add` of the lag into `moved`. Each loop reads `moved` only where the add gives `ORIOR_EXACT_OK`.
Thus the model starts each add from the zero. -/
def moveBy (width : Nat) (lag x : Exact) : Status × Exact := addSigned width x lag lag.sign (zero width)

/-- The first loop of `agreement_without_order`: a later entry has a position equal to the one at the entry. -/
def repeatedLater (equal : Exact → Exact → Bool) (positions : List Exact) (entry : Nat) : Bool :=
  (List.range positions.length).any
    (fun later => decide (entry < later) && equal (posAt positions later) (posAt positions entry))

/-- The last loop of `agreement_without_order`: the last entry whose position is equal to `moved`, or the count. -/
def foundOf (equal : Exact → Exact → Bool) (positions : List Exact) (moved : Exact) : Nat :=
  (List.range positions.length).foldl
    (fun found other => if equal (posAt positions other) moved then other else found) positions.length

/-- An entry that `agreement_without_order` counts. No later entry repeats its position, its position moves one lag,
and the last entry at the moved position carries the same value. -/
def scanHit (width : Nat) (equal : Exact → Exact → Bool) (positions : List Exact) (values : List (BitVec 64))
    (lag : Exact) (entry : Nat) : Bool :=
  !repeatedLater equal positions entry && decide ((moveBy width lag (posAt positions entry)).1 = .ok) &&
    (decide (foundOf equal positions (moveBy width lag (posAt positions entry)).2 < positions.length) &&
      decide (valAt values (foundOf equal positions (moveBy width lag (posAt positions entry)).2) =
        valAt values entry))

/-- `agreement_without_order`: the count of the entries that it takes. A pool that does not meet the scratch of
`moved` gives 0. -/
def scan (width : Nat) (equal : Exact → Exact → Bool) (scratchMet : Bool) (positions : List Exact)
    (values : List (BitVec 64)) (lag : Exact) : Nat :=
  if scratchMet = false then 0
  else
    (List.range positions.length).foldl
      (fun agreed entry => if scanHit width equal positions values lag entry then agreed + 1 else agreed) 0

/-- A fold that adds 1 at each element of a test gives the count of those elements. -/
theorem fold_count {α : Type} (test : α → Bool) :
    ∀ (l : List α) (start : Nat),
      l.foldl (fun acc x => if test x then acc + 1 else acc) start = start + l.countP test := by
  intro l
  induction l with
  | nil => intro start; simp
  | cons x rest ih =>
    intro start
    simp only [List.foldl_cons, List.countP_cons]
    rw [ih]
    by_cases t : test x = true
    · simp only [t, ↓reduceIte]
      omega
    · simp only [t, Bool.false_eq_true, ↓reduceIte]
      omega

/-- A later entry repeats the position exactly where some later entry has a position equal to it. -/
theorem repeatedLater_iff (equal : Exact → Exact → Bool) (positions : List Exact) (entry : Nat) :
    repeatedLater equal positions entry = true ↔
      ∃ later, entry < later ∧ later < positions.length ∧
        equal (posAt positions later) (posAt positions entry) = true := by
  unfold repeatedLater
  simp only [List.any_eq_true, List.mem_range, Bool.and_eq_true, decide_eq_true_eq]
  constructor
  · intro ⟨later, h1, h2, h3⟩
    exact ⟨later, h2, h1, h3⟩
  · intro ⟨later, h1, h2, h3⟩
    exact ⟨later, h2, h1, h3⟩

/-- The last loop gives the count where no entry below `k` is equal to `moved`. Otherwise it gives the last such
entry. -/
theorem foundOf_go (equal : Exact → Exact → Bool) (positions : List Exact) (moved : Exact) :
    ∀ k, k ≤ positions.length →
      let found := (List.range k).foldl
        (fun found other => if equal (posAt positions other) moved then other else found) positions.length
      (found = positions.length ∧ ∀ j, j < k → equal (posAt positions j) moved = false) ∨
        (found < k ∧ equal (posAt positions found) moved = true ∧
          ∀ j, found < j → j < k → equal (posAt positions j) moved = false) := by
  intro k
  induction k with
  | zero => intro _; exact Or.inl ⟨rfl, fun j h => absurd h (Nat.not_lt_zero j)⟩
  | succ k ih =>
    intro hk
    have r := ih (by omega)
    simp only at r ⊢
    rw [List.range_succ, List.foldl_append, List.foldl_cons, List.foldl_nil]
    generalize (List.range k).foldl
      (fun found other => if equal (posAt positions other) moved then other else found) positions.length = f at r ⊢
    by_cases e : equal (posAt positions k) moved = true
    · rw [ite_eq_left_of_eq_true _ _ (eq_true e)]
      exact Or.inr ⟨by omega, e, fun j h1 h2 => by omega⟩
    · have e' : equal (posAt positions k) moved = false := by simpa using e
      rw [ite_eq_right_of_eq_false _ _ (eq_false e)]
      rcases r with ⟨r1, r2⟩ | ⟨r1, r2, r3⟩
      · refine Or.inl ⟨r1, fun j h => ?_⟩
        by_cases jk : j = k
        · rw [jk]
          exact e'
        · exact r2 j (by omega)
      · refine Or.inr ⟨by omega, r2, fun j h1 h2 => ?_⟩
        by_cases jk : j = k
        · rw [jk]
          exact e'
        · exact r3 j h1 (by omega)

/-- `foundOf` gives the count where no entry is equal to `moved`, and otherwise the last entry that is. -/
theorem foundOf_spec (equal : Exact → Exact → Bool) (positions : List Exact) (moved : Exact) :
    (foundOf equal positions moved = positions.length ∧
        ∀ j, j < positions.length → equal (posAt positions j) moved = false) ∨
      (foundOf equal positions moved < positions.length ∧
        equal (posAt positions (foundOf equal positions moved)) moved = true ∧
        ∀ j, foundOf equal positions moved < j → j < positions.length →
          equal (posAt positions j) moved = false) :=
  foundOf_go equal positions moved positions.length (Nat.le_refl _)

/-- The sum fits the width: `orior_exact_add` gives `ORIOR_EXACT_OK` on it. -/
def Fits (width : Nat) (sum : Int) : Prop :=
  -((2 ^ (32 * width) : Nat) : Int) < sum ∧ sum < ((2 ^ (32 * width) : Nat) : Int)

/-- What the agreement counts at an entry, in integers. No later entry repeats its position, and the position moved
one lag fits the width. Some entry sits at the moved position, and the last such entry carries the same value. -/
def Agrees (width : Nat) (positions : List Exact) (values : List (BitVec 64)) (lag : Exact) (entry : Nat) : Prop :=
  (∀ j, entry < j → j < positions.length → (posAt positions j).int ≠ (posAt positions entry).int) ∧
    Fits width ((posAt positions entry).int + lag.int) ∧
    ∃ j, j < positions.length ∧ (posAt positions j).int = (posAt positions entry).int + lag.int ∧
      (∀ k, j < k → k < positions.length → (posAt positions k).int ≠ (posAt positions entry).int + lag.int) ∧
      valAt values j = valAt values entry

/-- The move of a `valid` integer by a `valid` lag gives `ORIOR_EXACT_OK` exactly where the sum fits. Then the moved
integer is `valid` and denotes the sum. -/
theorem moveBy_spec (width : Nat) (lag x : Exact) (hl : lag.valid width) (hx : x.valid width) :
    ((moveBy width lag x).1 = .ok ↔ Fits width (x.int + lag.int)) ∧
      ((moveBy width lag x).1 = .ok → (moveBy width lag x).2.valid width ∧
        (moveBy width lag x).2.int = x.int + lag.int) := by
  have m := add_spec width x lag (zero width) hx hl
  unfold moveBy
  refine ⟨m.2, fun ok => ?_⟩
  rcases m.1 with ⟨_, v, i⟩ | ⟨w, _⟩
  · exact ⟨v, i⟩
  · rw [ok] at w
    cases w

/-- An `equal` that agrees with the integers on `valid` arguments. -/
def EqualOn (width : Nat) (equal : Exact → Exact → Bool) : Prop :=
  ∀ x y, x.valid width → y.valid width → (equal x y = true ↔ x.int = y.int)

/-- Where `equal` agrees with the integers, `agreement_without_order` takes an entry exactly where the entry
`Agrees`. -/
theorem scanHit_iff (width : Nat) (equal : Exact → Exact → Bool) (positions : List Exact) (values : List (BitVec 64))
    (lag : Exact) (entry : Nat) (heq : EqualOn width equal)
    (hp : ∀ i, i < positions.length → (posAt positions i).valid width) (hl : lag.valid width)
    (he : entry < positions.length) :
    scanHit width equal positions values lag entry = true ↔ Agrees width positions values lag entry := by
  obtain ⟨m1, m2⟩ := moveBy_spec width lag (posAt positions entry) hl (hp entry he)
  have rl := repeatedLater_iff equal positions entry
  have fs := foundOf_spec equal positions (moveBy width lag (posAt positions entry)).2
  unfold scanHit Agrees
  generalize moveBy width lag (posAt positions entry) = mv at m1 m2 fs
  simp only [Bool.and_eq_true, Bool.not_eq_eq_eq_not, Bool.not_true, decide_eq_true_eq]
  have rl' : repeatedLater equal positions entry = false ↔
      ∀ j, entry < j → j < positions.length → (posAt positions j).int ≠ (posAt positions entry).int := by
    constructor
    · intro h j h1 h2 e
      have := rl.mpr ⟨j, h1, h2, (heq _ _ (hp j h2) (hp entry he)).mpr e⟩
      rw [h] at this
      cases this
    · intro h
      cases c : repeatedLater equal positions entry
      · rfl
      · obtain ⟨j, h1, h2, h3⟩ := rl.mp c
        exact absurd ((heq _ _ (hp j h2) (hp entry he)).mp h3) (h j h1 h2)
  rw [rl', m1]
  constructor
  · intro ⟨⟨r, f⟩, lt, v⟩
    obtain ⟨mv1, mv2⟩ := m2 (m1.mpr f)
    refine ⟨r, f, foundOf equal positions mv.2, lt, ?_, ?_, v⟩
    · rcases fs with ⟨a, _⟩ | ⟨_, b, _⟩
      · omega
      · rw [← mv2]
        exact (heq _ _ (hp _ lt) mv1).mp b
    · intro k h1 h2 e
      rcases fs with ⟨a, _⟩ | ⟨_, _, c⟩
      · omega
      · have := c k h1 h2
        rw [← mv2] at e
        rw [(heq _ _ (hp k h2) mv1).mpr e] at this
        cases this
  · intro ⟨r, f, j, jl, je, jlast, jv⟩
    obtain ⟨mv1, mv2⟩ := m2 (m1.mpr f)
    have jeq : equal (posAt positions j) mv.2 = true := (heq _ _ (hp j jl) mv1).mpr (by rw [mv2]; exact je)
    rcases fs with ⟨_, b⟩ | ⟨a, b, c⟩
    · rw [b j jl] at jeq
      cases jeq
    · have fj : foundOf equal positions mv.2 = j := by
        by_cases lt1 : foundOf equal positions mv.2 < j
        · rw [c j lt1 jl] at jeq
          cases jeq
        · by_cases lt2 : j < foundOf equal positions mv.2
          · exact absurd (by rw [← mv2]; exact (heq _ _ (hp _ a) mv1).mp b) (jlast _ lt2 a)
          · omega
      rw [fj]
      exact ⟨⟨r, f⟩, jl, jv⟩

/-- Where the pool meets the scratch, `agreement_without_order` gives the count of the entries that it takes. -/
theorem scan_count (width : Nat) (equal : Exact → Exact → Bool) (positions : List Exact) (values : List (BitVec 64))
    (lag : Exact) :
    scan width equal true positions values lag =
      (List.range positions.length).countP (scanHit width equal positions values lag) := by
  unfold scan
  rw [fold_count]
  simp

/-! ## The order -/

/-- `ExactPlace`: the hash of a position and its entry. The entry is the count where a later entry repeats it. -/
structure Place where
  hash : BitVec 64
  entry : Nat
  deriving DecidableEq

/-- The first loop of `orior_exact_agreement_using`: each entry's place, in the order of the entries. -/
def places (positions : List Exact) : List Place :=
  (List.range positions.length).map (fun i => ⟨hash (posAt positions i), i⟩)

/-- The contract of `memor.sort` with `exact_place_order`. The output holds the places of the input, in the order
of their hashes. Places of one hash keep the order of their entries, as the sort is stable. -/
def Sorted (input output : List Place) : Prop :=
  output.Perm input ∧ output.Pairwise (fun a b => a.hash.toNat ≤ b.hash.toNat) ∧
    output.Pairwise (fun a b => a.hash = b.hash → a.entry < b.entry)

/-- A place of the entries is an entry below the count with the hash of its position. -/
theorem mem_places (positions : List Exact) (q : Place) :
    q ∈ places positions ↔ q.entry < positions.length ∧ q.hash = hash (posAt positions q.entry) := by
  unfold places
  simp only [List.mem_map, List.mem_range]
  constructor
  · intro ⟨i, hi, e⟩
    rw [← e]
    exact ⟨hi, rfl⟩
  · intro ⟨h1, h2⟩
    refine ⟨q.entry, h1, ?_⟩
    cases q
    simp only at h2 ⊢
    rw [h2]

/-- Each element of a run holds the test of the run. -/
theorem take_all {α : Type} (p : α → Bool) : ∀ (l : List α), ∀ a ∈ l.takeWhile p, p a = true := by
  intro l
  induction l with
  | nil => simp
  | cons c rest ih =>
    intro a h
    by_cases pc : p c = true
    · rw [List.takeWhile_cons_of_pos pc] at h
      rcases List.mem_cons.mp h with e | e
      · rw [e]
        exact pc
      · exact ih a e
    · rw [List.takeWhile_cons_of_neg pc] at h
      simp at h

/-- The first element past a run fails the test of the run. -/
theorem drop_head {α : Type} (p : α → Bool) :
    ∀ (l : List α) (b : α) (r : List α), l.dropWhile p = b :: r → p b = false := by
  intro l
  induction l with
  | nil => intro b r h; simp at h
  | cons c rest ih =>
    intro b r h
    by_cases pc : p c = true
    · rw [List.dropWhile_cons_of_pos pc] at h
      exact ih b r h
    · rw [List.dropWhile_cons_of_neg pc] at h
      simp only [List.cons.injEq] at h
      rw [← h.1]
      simpa using pc

/-- The inner loops of the marks over one run of a hash. An earlier place takes the mark `count` where a later
place of the run has a position equal to its own. -/
def markRun (equal : Exact → Exact → Bool) (positions : List Exact) (count : Nat) : List Place → List Place
  | [] => []
  | p :: rest =>
    (if rest.any (fun q => equal (posAt positions q.entry) (posAt positions p.entry)) then ⟨p.hash, count⟩ else p) ::
      markRun equal positions count rest

/-- The marks of `orior_exact_agreement_using`: the places cut into runs of one hash, and the marks of each run. -/
def markGroups (equal : Exact → Exact → Bool) (positions : List Exact) (count : Nat) :
    Nat → List Place → List Place
  | 0, l => l
  | _ + 1, [] => []
  | fuel + 1, p :: rest =>
    markRun equal positions count (p :: rest.takeWhile (fun q => q.hash == p.hash)) ++
      markGroups equal positions count fuel (rest.dropWhile (fun q => q.hash == p.hash))

/-- The marks over the whole order: a place takes the mark where a later place of its hash has an equal position. -/
def markAll (equal : Exact → Exact → Bool) (positions : List Exact) (count : Nat) : List Place → List Place
  | [] => []
  | p :: rest =>
    (if rest.any (fun q => q.hash == p.hash && equal (posAt positions q.entry) (posAt positions p.entry)) then
        ⟨p.hash, count⟩
      else p) :: markAll equal positions count rest

/-- A run of one hash and then places of other hashes take the marks of the run, then the marks of the rest. -/
theorem markRun_append (equal : Exact → Exact → Bool) (positions : List Exact) (count : Nat) (h : BitVec 64) :
    ∀ (run tail : List Place), (∀ q ∈ run, q.hash = h) → (∀ q ∈ tail, q.hash ≠ h) →
      markAll equal positions count (run ++ tail) =
        markRun equal positions count run ++ markAll equal positions count tail := by
  intro run
  induction run with
  | nil => intro tail _ _; simp [markRun]
  | cons p rest ih =>
    intro tail hr ht
    have hp := hr p List.mem_cons_self
    have hrest : ∀ q ∈ rest, q.hash = h := fun q m => hr q (List.mem_cons_of_mem p m)
    simp only [List.cons_append, markAll, markRun, List.cons.injEq]
    refine ⟨?_, ih tail hrest ht⟩
    have e : (rest ++ tail).any
        (fun q => q.hash == p.hash && equal (posAt positions q.entry) (posAt positions p.entry)) =
        rest.any (fun q => equal (posAt positions q.entry) (posAt positions p.entry)) := by
      apply Bool.eq_iff_iff.mpr
      simp only [List.any_append, Bool.or_eq_true, List.any_eq_true, Bool.and_eq_true, beq_iff_eq]
      constructor
      · intro c
        rcases c with ⟨q, m, _, e⟩ | ⟨q, m, e, _⟩
        · exact ⟨q, m, e⟩
        · exact absurd (by rw [e, hp]) (ht q m)
      · intro ⟨q, m, e⟩
        exact Or.inl ⟨q, m, by rw [hrest q m, hp], e⟩
    rw [e]

/-- Over places in the order of their hashes, the marks run by run are the marks over the whole order. -/
theorem markGroups_eq (equal : Exact → Exact → Bool) (positions : List Exact) (count : Nat) :
    ∀ (fuel : Nat) (order : List Place), order.Pairwise (fun a b => a.hash.toNat ≤ b.hash.toNat) →
      order.length ≤ fuel → markGroups equal positions count fuel order = markAll equal positions count order := by
  intro fuel
  induction fuel with
  | zero =>
    intro order _ hl
    have : order = [] := List.eq_nil_of_length_eq_zero (by omega)
    subst this
    rfl
  | succ fuel ih =>
    intro order hs hl
    cases order with
    | nil => rfl
    | cons p rest =>
      have hp := List.pairwise_cons.mp hs
      have whole := List.takeWhile_append_dropWhile (p := fun q : Place => q.hash == p.hash) (l := rest)
      have dsub : (rest.dropWhile (fun q => q.hash == p.hash)).Sublist rest := List.dropWhile_sublist _
      have ds : (rest.dropWhile (fun q => q.hash == p.hash)).Pairwise (fun a b => a.hash.toNat ≤ b.hash.toNat) :=
        hp.2.sublist dsub
      have dl := dsub.length_le
      simp only [markGroups]
      rw [ih _ ds (by simp at hl; omega)]
      conv => rhs; rw [← whole, ← List.cons_append]
      refine (markRun_append equal positions count p.hash _ _ ?_ ?_).symm
      · intro q m
        rcases List.mem_cons.mp m with e | e
        · rw [e]
        · have := take_all _ rest q e
          simpa using this
      · intro q m
        generalize hd : rest.dropWhile (fun q => q.hash == p.hash) = d at m ds dsub
        cases d with
        | nil => cases m
        | cons d0 drest =>
          have stop : (d0.hash == p.hash) = false := by
            exact drop_head _ rest d0 drest hd
          have d0ne : d0.hash ≠ p.hash := by simpa using stop
          have d0ge : p.hash.toNat ≤ d0.hash.toNat := hp.1 d0 (dsub.subset List.mem_cons_self)
          have d0gt : p.hash.toNat < d0.hash.toNat := by
            have : d0.hash.toNat ≠ p.hash.toNat := fun e => d0ne (BitVec.eq_of_toNat_eq e)
            omega
          rcases List.mem_cons.mp m with e | e
          · rw [e]
            exact d0ne
          · have qge : d0.hash.toNat ≤ q.hash.toNat := (List.pairwise_cons.mp ds).1 q e
            intro c
            rw [c] at qge
            omega

/-- The mark that `orior_exact_agreement_using` gives a place: the count where a later entry repeats its position. -/
def markOf (equal : Exact → Exact → Bool) (positions : List Exact) (p : Place) : Place :=
  if repeatedLater equal positions p.entry then ⟨p.hash, positions.length⟩ else p

/-- Where `equal` agrees with the integers, the marks over the sorted places are the marks of `markOf`. A later
place of one hash with an equal position is exactly a later entry with an equal position. -/
theorem markAll_eq (width : Nat) (equal : Exact → Exact → Bool) (positions : List Exact) (order : List Place)
    (heq : EqualOn width equal) (hp : ∀ i, i < positions.length → (posAt positions i).valid width)
    (hs : Sorted (places positions) order) :
    ∀ (front l : List Place), order = front ++ l →
      markAll equal positions positions.length l = l.map (markOf equal positions) := by
  intro front l
  induction l generalizing front with
  | nil => intro _; rfl
  | cons p rest ih =>
    intro e
    have inOrder : ∀ q, q ∈ order → q.entry < positions.length ∧ q.hash = hash (posAt positions q.entry) :=
      fun q m => (mem_places positions q).mp (hs.1.mem_iff.mp m)
    have pIn := inOrder p (by rw [e]; exact List.mem_append_right _ List.mem_cons_self)
    have stable := hs.2.2
    rw [e, List.pairwise_append, List.pairwise_cons] at stable
    obtain ⟨_, ⟨pRest, _⟩, frontAll⟩ := stable
    simp only [markAll, List.map_cons, List.cons.injEq]
    refine ⟨?_, ih (front ++ [p]) (by rw [e, List.append_assoc]; rfl)⟩
    unfold markOf
    have same : rest.any
        (fun q => q.hash == p.hash && equal (posAt positions q.entry) (posAt positions p.entry)) =
        repeatedLater equal positions p.entry := by
      apply Bool.eq_iff_iff.mpr
      rw [repeatedLater_iff]
      simp only [List.any_eq_true, Bool.and_eq_true, beq_iff_eq]
      constructor
      · intro ⟨q, m, hh, eqq⟩
        have qIn := inOrder q (by rw [e]; exact List.mem_append_right _ (List.mem_cons_of_mem p m))
        exact ⟨q.entry, pRest q m hh.symm, qIn.1, eqq⟩
      · intro ⟨later, h1, h2, h3⟩
        let q : Place := ⟨hash (posAt positions later), later⟩
        have qm : q ∈ order := hs.1.mem_iff.mpr ((mem_places positions q).mpr ⟨h2, rfl⟩)
        have qh : q.hash = p.hash := by
          rw [pIn.2]
          exact hash_eq width _ _ (hp later h2) (hp p.entry pIn.1) ((heq _ _ (hp later h2) (hp p.entry pIn.1)).mp h3)
        rw [e] at qm
        rcases List.mem_append.mp qm with f | f
        · have := frontAll q f p List.mem_cons_self qh
          exact absurd this (by show ¬later < p.entry; omega)
        · rcases List.mem_cons.mp f with g | g
          · have : later = p.entry := congrArg Place.entry g
            omega
          · exact ⟨q, g, qh, h3⟩
    rw [same]

/-! ## The search -/

/-- The place at an index of the order. -/
def placeAt (order : List Place) (k : Nat) : Place := order.getD k ⟨0#64, 0⟩

/-- Below the count, the place at an index is the element there. -/
theorem placeAt_eq (order : List Place) (k : Nat) (h : k < order.length) : placeAt order k = order[k] := by
  unfold placeAt
  rw [List.getD_eq_getElem?_getD, List.getElem?_eq_getElem h]
  rfl

/-- In an order of the hashes, a later index has a hash at least the hash of an earlier one. -/
theorem sorted_at (order : List Place) (hs : order.Pairwise (fun a b => a.hash.toNat ≤ b.hash.toNat)) (i j : Nat)
    (hij : i ≤ j) (hj : j < order.length) : (placeAt order i).hash.toNat ≤ (placeAt order j).hash.toNat := by
  by_cases e : i = j
  · rw [e]
    exact Nat.le_refl _
  · rw [placeAt_eq order i (by omega), placeAt_eq order j hj]
    exact List.pairwise_iff_getElem.mp hs i j (by omega) hj (by omega)

/-- `exact_place_first`: the loop of the binary search over `[low, high)`. -/
def placeFirst (order : List Place) (h : BitVec 64) : Nat → Nat → Nat → Nat
  | 0, low, _ => low
  | fuel + 1, low, high =>
    if low < high then
      if (placeAt order (low + (high - low) / 2)).hash.toNat < h.toNat then
        placeFirst order h fuel (low + (high - low) / 2 + 1) high
      else placeFirst order h fuel low (low + (high - low) / 2)
    else low

/-- In an order of the hashes, the binary search gives the first index whose hash is not below `h`. Each index
below it has a hash below `h`, and each index from it up has a hash at least `h`. -/
theorem placeFirst_spec (order : List Place) (h : BitVec 64)
    (hs : order.Pairwise (fun a b => a.hash.toNat ≤ b.hash.toNat)) :
    ∀ (fuel low high : Nat), low ≤ high → high ≤ order.length → high - low ≤ fuel →
      (∀ i, i < low → (placeAt order i).hash.toNat < h.toNat) →
      (∀ i, high ≤ i → i < order.length → h.toNat ≤ (placeAt order i).hash.toNat) →
        placeFirst order h fuel low high ≤ order.length ∧
          (∀ i, i < placeFirst order h fuel low high → (placeAt order i).hash.toNat < h.toNat) ∧
          (∀ i, placeFirst order h fuel low high ≤ i → i < order.length →
            h.toNat ≤ (placeAt order i).hash.toNat) := by
  intro fuel
  induction fuel with
  | zero =>
    intro low high h1 h2 h3 h4 h5
    have e : low = high := by omega
    subst e
    exact ⟨h2, h4, h5⟩
  | succ fuel ih =>
    intro low high h1 h2 h3 h4 h5
    unfold placeFirst
    by_cases lh : low < high
    · rw [ite_eq_left_of_eq_true _ _ (eq_true lh)]
      have m1 : low ≤ low + (high - low) / 2 := Nat.le_add_right _ _
      have m2 : low + (high - low) / 2 < high := by omega
      by_cases c : (placeAt order (low + (high - low) / 2)).hash.toNat < h.toNat
      · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
        apply ih _ _ (by omega) h2 (by omega) _ h5
        intro i hi
        exact Nat.lt_of_le_of_lt (sorted_at order hs i _ (by omega) (by omega)) c
      · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
        apply ih _ _ m1 (by omega) (by omega) h4
        intro i hi1 hi2
        exact Nat.le_trans (by omega) (sorted_at order hs _ i hi1 hi2)
    · rw [ite_eq_right_of_eq_false _ _ (eq_false lh)]
      have e : low = high := by omega
      subst e
      exact ⟨h2, h4, h5⟩

/-- A place that the search takes at an index: a place with no mark whose position is equal to `moved`. -/
def Target (equal : Exact → Exact → Bool) (positions : List Exact) (order : List Place) (moved : Exact) (k : Nat) :
    Prop :=
  k < order.length ∧ (placeAt order k).entry ≠ positions.length ∧
    equal (posAt positions (placeAt order k).entry) moved = true

/-- The walk of `orior_exact_agreement_using` over the run of a hash. It stops at the first place with no mark whose
position is equal to `moved`, and gives its entry. -/
def placeWalk (equal : Exact → Exact → Bool) (positions : List Exact) (order : List Place) (h : BitVec 64)
    (moved : Exact) : Nat → Nat → Option Nat
  | 0, _ => none
  | fuel + 1, k =>
    if k < order.length ∧ (placeAt order k).hash = h then
      if (placeAt order k).entry ≠ positions.length ∧ equal (posAt positions (placeAt order k).entry) moved = true then
        some (placeAt order k).entry
      else placeWalk equal positions order h moved fuel (k + 1)
    else none

/-- An entry that the walk gives is the entry of a place that it takes. -/
theorem placeWalk_sound (equal : Exact → Exact → Bool) (positions : List Exact) (order : List Place) (h : BitVec 64)
    (moved : Exact) : ∀ (fuel k e : Nat), placeWalk equal positions order h moved fuel k = some e →
      ∃ t, Target equal positions order moved t ∧ (placeAt order t).entry = e := by
  intro fuel
  induction fuel with
  | zero => intro k e w; cases w
  | succ fuel ih =>
    intro k e w
    unfold placeWalk at w
    by_cases c1 : k < order.length ∧ (placeAt order k).hash = h
    · rw [ite_eq_left_of_eq_true _ _ (eq_true c1)] at w
      by_cases c2 : (placeAt order k).entry ≠ positions.length ∧
          equal (posAt positions (placeAt order k).entry) moved = true
      · rw [ite_eq_left_of_eq_true _ _ (eq_true c2), Option.some.injEq] at w
        exact ⟨k, ⟨c1.1, c2.1, c2.2⟩, w⟩
      · rw [ite_eq_right_of_eq_false _ _ (eq_false c2)] at w
        exact ih (k + 1) e w
    · rw [ite_eq_right_of_eq_false _ _ (eq_false c1)] at w
      cases w

/-- The walk from `k` gives an entry where a place that it takes lies at `t`, and each index from `k` to `t` has the
hash `h`. -/
theorem placeWalk_finds (equal : Exact → Exact → Bool) (positions : List Exact) (order : List Place) (h : BitVec 64)
    (moved : Exact) : ∀ (fuel k t : Nat), k ≤ t → t + 1 ≤ k + fuel → Target equal positions order moved t →
      (∀ i, k ≤ i → i ≤ t → (placeAt order i).hash = h) →
        ∃ e, placeWalk equal positions order h moved fuel k = some e := by
  intro fuel
  induction fuel with
  | zero => intro k t h1 h2; omega
  | succ fuel ih =>
    intro k t h1 h2 ht hh
    unfold placeWalk
    have c1 : k < order.length ∧ (placeAt order k).hash = h := ⟨by have := ht.1; omega, hh k (Nat.le_refl _) h1⟩
    rw [ite_eq_left_of_eq_true _ _ (eq_true c1)]
    by_cases c2 : (placeAt order k).entry ≠ positions.length ∧
        equal (posAt positions (placeAt order k).entry) moved = true
    · rw [ite_eq_left_of_eq_true _ _ (eq_true c2)]
      exact ⟨_, rfl⟩
    · rw [ite_eq_right_of_eq_false _ _ (eq_false c2)]
      have kt : k ≠ t := by
        intro e
        rw [e] at c2
        exact c2 ⟨ht.2.1, ht.2.2⟩
      exact ih (k + 1) t (by omega) (by omega) ht (fun i a b => hh i (by omega) b)

/-! ## The count -/

/-- An entry that the second pass of `orior_exact_agreement_using` counts. The place has no mark, and its position
moves one lag. The walk over the run of the hash then finds a place with the same value. -/
def secondHit (width : Nat) (equal : Exact → Exact → Bool) (positions : List Exact) (values : List (BitVec 64))
    (lag : Exact) (order : List Place) (p : Place) : Bool :=
  decide (p.entry ≠ positions.length) && decide ((moveBy width lag (posAt positions p.entry)).1 = .ok) &&
    match placeWalk equal positions order (hash (moveBy width lag (posAt positions p.entry)).2)
        (moveBy width lag (posAt positions p.entry)).2 order.length
        (placeFirst order (hash (moveBy width lag (posAt positions p.entry)).2) order.length 0 order.length) with
    | some j => decide (valAt values j = valAt values p.entry)
    | none => false

/-- The second pass of `orior_exact_agreement_using`: the count of the places that it takes, in the order. -/
def secondPass (width : Nat) (equal : Exact → Exact → Bool) (positions : List Exact) (values : List (BitVec 64))
    (lag : Exact) (order : List Place) : Nat :=
  order.foldl (fun agreed p => if secondHit width equal positions values lag order p then agreed + 1 else agreed) 0

/-- Over the marked order, the second pass takes a place exactly where the scan takes its entry. -/
theorem secondHit_eq (width : Nat) (equal : Exact → Exact → Bool) (positions : List Exact)
    (values : List (BitVec 64)) (lag : Exact) (order : List Place) (heq : EqualOn width equal)
    (hp : ∀ i, i < positions.length → (posAt positions i).valid width) (hl : lag.valid width)
    (hs : Sorted (places positions) order) (p : Place) (pm : p ∈ order) :
    secondHit width equal positions values lag (order.map (markOf equal positions)) (markOf equal positions p) =
      scanHit width equal positions values lag p.entry := by
  have inOrder : ∀ q, q ∈ order → q.entry < positions.length ∧ q.hash = hash (posAt positions q.entry) :=
    fun q m => (mem_places positions q).mp (hs.1.mem_iff.mp m)
  have pIn := inOrder p pm
  generalize hM : order.map (markOf equal positions) = M
  have ml : M.length = order.length := by rw [← hM, List.length_map]
  have msorted : M.Pairwise (fun a b => a.hash.toNat ≤ b.hash.toNat) := by
    rw [← hM, List.pairwise_map]
    refine hs.2.1.imp ?_
    intro a b r
    unfold markOf
    split <;> split <;> exact r
  have inM : ∀ q, q ∈ M → q.entry = positions.length ∨
      (q.entry < positions.length ∧ repeatedLater equal positions q.entry = false ∧
        q.hash = hash (posAt positions q.entry) ∧ q ∈ order) := by
    intro q m
    rw [← hM, List.mem_map] at m
    obtain ⟨r, rm, re⟩ := m
    have rIn := inOrder r rm
    unfold markOf at re
    by_cases c : repeatedLater equal positions r.entry = true
    · rw [ite_eq_left_of_eq_true _ _ (eq_true c)] at re
      rw [← re]
      exact Or.inl rfl
    · rw [ite_eq_right_of_eq_false _ _ (eq_false c)] at re
      rw [← re]
      exact Or.inr ⟨rIn.1, by simpa using c, rIn.2, rm⟩
  unfold markOf
  by_cases rep : repeatedLater equal positions p.entry = true
  · rw [ite_eq_left_of_eq_true _ _ (eq_true rep)]
    unfold secondHit scanHit
    simp [rep]
  · rw [ite_eq_right_of_eq_false _ _ (eq_false rep)]
    have rep' : repeatedLater equal positions p.entry = false := by simpa using rep
    obtain ⟨m1, m2⟩ := moveBy_spec width lag (posAt positions p.entry) hl (hp p.entry pIn.1)
    unfold secondHit scanHit
    rw [rep']
    simp only [ne_eq, Bool.not_false, Bool.true_and]
    have pe : p.entry ≠ positions.length := by omega
    simp only [pe, not_false_eq_true, decide_true, Bool.true_and]
    by_cases ok : (moveBy width lag (posAt positions p.entry)).1 = .ok
    · simp only [ok, decide_true, Bool.true_and]
      obtain ⟨mv1, mv2⟩ := m2 ok
      generalize moveBy width lag (posAt positions p.entry) = mv at mv1 mv2
      have fs := foundOf_spec equal positions mv.2
      -- Each entry whose position is equal to the moved one has the hash of the moved one.
      have hashOf : ∀ e, e < positions.length → equal (posAt positions e) mv.2 = true →
          hash (posAt positions e) = hash mv.2 := fun e el ee =>
        hash_eq width _ _ (hp e el) mv1 ((heq _ _ (hp e el) mv1).mp ee)
      -- A place that the walk takes is the place of the entry that `foundOf` gives.
      have only : ∀ t, Target equal positions M mv.2 t →
          foundOf equal positions mv.2 < positions.length ∧
            (placeAt M t).entry = foundOf equal positions mv.2 := by
        intro t ht
        have tm : placeAt M t ∈ M := by
          rw [placeAt_eq M t ht.1]
          exact List.getElem_mem ht.1
        obtain ⟨_, hne, heqt⟩ := ht
        rcases inM _ tm with c | ⟨tl, trep, -, -⟩
        · exact absurd c hne
        · generalize placeAt M t = q at hne heqt tl trep
          rcases fs with ⟨_, none⟩ | ⟨fl, fe, flast⟩
          · rw [none q.entry tl] at heqt
            cases heqt
          · refine ⟨fl, ?_⟩
            by_cases lt1 : foundOf equal positions mv.2 < q.entry
            · rw [flast q.entry lt1 tl] at heqt
              cases heqt
            · by_cases lt2 : q.entry < foundOf equal positions mv.2
              · have same : (posAt positions (foundOf equal positions mv.2)).int = (posAt positions q.entry).int := by
                  rw [(heq _ _ (hp _ fl) mv1).mp fe, (heq _ _ (hp _ tl) mv1).mp heqt]
                have := (repeatedLater_iff equal positions q.entry).mpr
                  ⟨_, lt2, fl, (heq _ _ (hp _ fl) (hp _ tl)).mpr same⟩
                rw [trep] at this
                cases this
              · omega
      have first := placeFirst_spec M (hash mv.2) msorted M.length 0 M.length (Nat.zero_le _) (Nat.le_refl _)
        (by omega) (fun i h => absurd h (Nat.not_lt_zero i)) (fun i h1 h2 => absurd h2 (by omega))
      generalize placeFirst M (hash mv.2) M.length 0 M.length = r at first
      rcases fs with ⟨fn, none⟩ | ⟨fl, fe, flast⟩
      · cases w : placeWalk equal positions M (hash mv.2) mv.2 M.length r with
        | none => simp [fn]
        | some e =>
          obtain ⟨t, ht, -⟩ := placeWalk_sound equal positions M (hash mv.2) mv.2 M.length r e w
          have := (only t ht).1
          omega
      · -- The place of the found entry has no mark, and the walk reaches it.
        have frep : repeatedLater equal positions (foundOf equal positions mv.2) = false := by
          cases c : repeatedLater equal positions (foundOf equal positions mv.2)
          · rfl
          · obtain ⟨j, j1, j2, j3⟩ := (repeatedLater_iff equal positions _).mp c
            have := flast j j1 j2
            have je : (posAt positions j).int = mv.2.int := by
              rw [(heq _ _ (hp _ j2) (hp _ fl)).mp j3, (heq _ _ (hp _ fl) mv1).mp fe]
            rw [(heq _ _ (hp _ j2) mv1).mpr je] at this
            cases this
        let q : Place := ⟨hash (posAt positions (foundOf equal positions mv.2)), foundOf equal positions mv.2⟩
        have qo : q ∈ order := hs.1.mem_iff.mpr ((mem_places positions q).mpr ⟨fl, rfl⟩)
        have qM : q ∈ M := by
          rw [← hM, List.mem_map]
          refine ⟨q, qo, ?_⟩
          unfold markOf
          rw [ite_eq_right_of_eq_false _ _ (eq_false (by simp [q, frep]))]
        obtain ⟨t, tl, tq⟩ := List.mem_iff_getElem.mp qM
        rw [← placeAt_eq M t tl] at tq
        have qh : q.hash = hash mv.2 := hashOf _ fl fe
        have tt : Target equal positions M mv.2 t := by
          refine ⟨tl, ?_, ?_⟩
          · rw [tq]
            show foundOf equal positions mv.2 ≠ positions.length
            omega
          · rw [tq]
            exact fe
        have rt : r ≤ t := by
          apply Classical.byContradiction
          intro c
          have := first.2.1 t (by omega)
          rw [tq, qh] at this
          omega
        have run : ∀ i, r ≤ i → i ≤ t → (placeAt M i).hash = hash mv.2 := by
          intro i i1 i2
          have lo := first.2.2 i i1 (by omega)
          have hi := sorted_at M msorted i t i2 tl
          rw [tq, qh] at hi
          exact BitVec.eq_of_toNat_eq (by omega)
        obtain ⟨e, w⟩ := placeWalk_finds equal positions M (hash mv.2) mv.2 M.length r t rt (by omega) tt run
        obtain ⟨t', ht', te⟩ := placeWalk_sound equal positions M (hash mv.2) mv.2 M.length r e w
        rw [w]
        have := (only t' ht').2
        rw [te] at this
        rw [this]
        simp [fl]
    · simp [ok]

/-- `orior_exact_agreement_using`. No entry gives 0. Past the widest order, where the order does not fit the pool,
or where the pool does not meet `moved`, the scan answers. Otherwise the sorted places, their marks and the second
pass answer. `sorted` is the output of `memor.sort`. -/
def agreementUsing (width : Nat) (equal : Exact → Exact → Bool) (widest : Nat) (orderMet scratchMet : Bool)
    (positions : List Exact) (values : List (BitVec 64)) (lag : Exact) (sorted : List Place) : Nat :=
  if positions.length = 0 then 0
  else if widest < positions.length then scan width equal scratchMet positions values lag
  else if orderMet = false then scan width equal scratchMet positions values lag
  else if scratchMet = false then scan width equal scratchMet positions values lag
  else
    secondPass width equal positions values lag
      (markGroups equal positions positions.length positions.length sorted)

/-- `orior_exact_agreement_using` gives the count of the scan on each path, where `equal` agrees with the integers
and `memor.sort` meets its contract. -/
theorem agreementUsing_spec (width : Nat) (equal : Exact → Exact → Bool) (widest : Nat) (orderMet scratchMet : Bool)
    (positions : List Exact) (values : List (BitVec 64)) (lag : Exact) (sorted : List Place)
    (heq : EqualOn width equal) (hp : ∀ i, i < positions.length → (posAt positions i).valid width)
    (hl : lag.valid width) (hs : Sorted (places positions) sorted) :
    agreementUsing width equal widest orderMet scratchMet positions values lag sorted =
      scan width equal scratchMet positions values lag := by
  unfold agreementUsing
  by_cases z : positions.length = 0
  · rw [ite_eq_left_of_eq_true _ _ (eq_true z)]
    unfold scan
    rw [z]
    split <;> rfl
  rw [ite_eq_right_of_eq_false _ _ (eq_false z)]
  by_cases w : widest < positions.length
  · rw [ite_eq_left_of_eq_true _ _ (eq_true w)]
  rw [ite_eq_right_of_eq_false _ _ (eq_false w)]
  by_cases o : orderMet = false
  · rw [ite_eq_left_of_eq_true _ _ (eq_true o)]
  rw [ite_eq_right_of_eq_false _ _ (eq_false o)]
  by_cases s : scratchMet = false
  · rw [ite_eq_left_of_eq_true _ _ (eq_true s)]
  rw [ite_eq_right_of_eq_false _ _ (eq_false s)]
  have st : scratchMet = true := by simpa using s
  subst st
  have sl : sorted.length = positions.length := by rw [hs.1.length_eq, places, List.length_map, List.length_range]
  rw [markGroups_eq equal positions positions.length positions.length sorted hs.2.1 (by omega),
    markAll_eq width equal positions sorted heq hp hs [] sorted rfl, scan_count]
  unfold secondPass
  rw [fold_count, Nat.zero_add, List.countP_map]
  have pe : sorted.countP (fun p => secondHit width equal positions values lag (sorted.map (markOf equal positions))
      (markOf equal positions p)) = sorted.countP (fun p => scanHit width equal positions values lag p.entry) :=
    List.countP_congr (fun p pm => by
      rw [secondHit_eq width equal positions values lag sorted heq hp hl hs p pm])
  simp only [Function.comp_def] at pe ⊢
  rw [pe, hs.1.countP_eq, places, List.countP_map]
  rfl

/-- `orior_exact_agreement`: the agreement with `orior_exact_equal`. -/
def agreement (width widest : Nat) (orderMet scratchMet : Bool) (positions : List Exact)
    (values : List (BitVec 64)) (lag : Exact) (sorted : List Place) : Nat :=
  agreementUsing width (equal width) widest orderMet scratchMet positions values lag sorted

/-- `orior_exact_equal` agrees with the integers. -/
theorem equal_on (width : Nat) : EqualOn width (equal width) := fun x y hx hy => equal_spec width x y hx hy

/-- Where the pool meets `moved`, `orior_exact_agreement` gives the count of the entries that `Agrees`, on each path.
Otherwise it gives 0. -/
theorem agreement_spec (width widest : Nat) (orderMet scratchMet : Bool) (positions : List Exact)
    (values : List (BitVec 64)) (lag : Exact) (sorted : List Place)
    (hp : ∀ i, i < positions.length → (posAt positions i).valid width) (hl : lag.valid width)
    (hs : Sorted (places positions) sorted) :
    (scratchMet = false → agreement width widest orderMet scratchMet positions values lag sorted = 0) ∧
      (scratchMet = true → agreement width widest orderMet scratchMet positions values lag sorted =
        (List.range positions.length).countP (scanHit width (equal width) positions values lag) ∧
        ∀ entry, entry < positions.length →
          (scanHit width (equal width) positions values lag entry = true ↔
            Agrees width positions values lag entry)) := by
  unfold agreement
  rw [agreementUsing_spec width (equal width) widest orderMet scratchMet positions values lag sorted (equal_on width)
    hp hl hs]
  refine ⟨fun s => by unfold scan; rw [ite_eq_left_of_eq_true _ _ (eq_true s)], fun s => ?_⟩
  subst s
  exact ⟨scan_count width (equal width) positions values lag,
    fun entry he => scanHit_iff width (equal width) positions values lag entry (equal_on width) hp hl he⟩

end ExactTypes.Hash
