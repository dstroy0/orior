/-!
# exact_types, the record programs

`exact_record.c` writes record programs: lists of `EngineRecordStep` that the engine runs on each lane. A step
reads earlier registers and gives one register. The program keeps the value of each step where it knows it. It
folds a step whose operands it knows into the constant that the step gives. A pool that does not meet the room of a
step, a field or a table fails the program. The model takes the pool as an oracle over the count.

Where the program has not failed, each call gives a register that holds the value of its contract on each lane. Each
value that the program knows is below `2^62` in size and is the value of its register.

- `Op`, `Step`, `Table`, `andInt`, `xorInt`, `Lane`, `opResult`, `stepValue`, `run`, `regAt`. The engine runs the
  steps in order. Each step reads registers below its own, its fields, the lane number or the ladder.
- `Prog`, `opened`, `small`, `knownAt`, `append`, `fold`, `wrapFold`, `foldValue`, `rest`, `step`.
  `exact_record_step` folds known operands, drops the identities and appends the step.
- `Good`, `Gives`, `refused`, `refused_gives`, `append_gives`, `fold_gives`, `wrapFold_eq`, `fold_sound`,
  `rest_gives`, `step_gives`. Each step keeps the earlier steps, and its register holds the value of its operation.
- `Holds`, `constant_gives`, `negate_gives`, `signed_gives`, `powerTwo_gives`, `mask_gives`, `narrow_gives`,
  `laneBelow_gives`, `read_gives`, `readUnsigned_gives`, `bitOf_gives`, `above_gives`, `equal_gives`,
  `select_gives`, `minOf_gives`, `maxOf_gives`, `down_gives`, `up_gives`, `wrap_gives`, `wrap_keeps`,
  `absolute_gives`, `lookup_gives`. The calls of `exact_record.h` give their values.
- `power_gives`, `twoTo_gives`. `exact_record_power` gives `B^E` by squares, and `exact_record_two_to` gives `2^E`.
- `field_spec`, `table_spec`, `bitsOf_spec`, `roomOf_spec`. Fields and tables keep the steps, and the widths and
  rooms meet their values.
- `limbsTimes_spec`, `rowAt_spec`, `scanTop_spec`, `hostTable_spec`. The rows of the host hold `base^v` for `v`
  below 16, and the width keeps each row whole.
- `nibbleLoop_gives`, `powerOf_gives`. `exact_record_power_of` gives `base^E` from the nibbles of the exponent.
- `fold_fits`, `wrap_fits`, `xor_edge`. Each fold stays inside a long long. An and or a xor can give `-2^62`, and
  the fold does not keep it.

Where a C call takes two calls as arguments, C does not set their order. The model takes them from left to right.
`exact_record_step` fails the program on a wrap narrower than 4 bits, as the engine refuses it. `exact_record_two_to`
fails the program on more than 32 bits, where the shift of `1u` has no value. `refused_gives` gives each value
there.
-/

namespace ExactTypes.Record

/-! ## The machine -/

/-- `EngineRecordOperation`: the operations of a step. -/
inductive Op where
  | field | constant | product | sum | difference | ladder | absolute | compare | fieldSigned | table | quotient
  | remainder | gcd | exactQuotient | xor | and | wrap | lane
  deriving DecidableEq

/-- `EngineRecordStep`: an operation, its left and right, and the member that a field reads. -/
structure Step where
  op : Op
  left : Nat
  right : Nat
  member : Nat
  deriving DecidableEq

/-- `EngineRecordTable`: the low `indexBits` of a register select a row. -/
structure Table where
  indexBits : Nat
  row : Nat → Nat

/-- `ENGINE_RECORD_AND`: the and of the two's complements, each with a sign extension with no end. -/
def andInt : Int → Int → Int
  | .ofNat m, .ofNat n => .ofNat (m &&& n)
  | .ofNat m, .negSucc n => .ofNat (m - (m &&& n))
  | .negSucc m, .ofNat n => .ofNat (n - (n &&& m))
  | .negSucc m, .negSucc n => .negSucc (m ||| n)

/-- `ENGINE_RECORD_XOR`: the xor of the two's complements, each with a sign extension with no end. -/
def xorInt : Int → Int → Int
  | .ofNat m, .ofNat n => .ofNat (m ^^^ n)
  | .ofNat m, .negSucc n => .negSucc (m ^^^ n)
  | .negSucc m, .ofNat n => .negSucc (m ^^^ n)
  | .negSucc m, .negSucc n => .ofNat (m ^^^ n)

/-- What a lane reads that is not a register: its fields, its own number and the ladder. -/
structure Lane where
  read : Nat → Nat → Int
  readSigned : Nat → Nat → Int
  number : Nat
  ladder : Int → Int → Option Int

/-- The operations that read a right register. -/
def usesRight : Op → Bool
  | .sum | .difference | .product | .quotient | .remainder | .exactQuotient | .gcd | .compare | .and | .xor
  | .ladder => true
  | _ => false

/-- The operations that read a left register. -/
def readsRegister : Op → Bool
  | .field | .constant | .fieldSigned | .lane => false
  | _ => true

/-- An operation over the values of its registers, as `record.h` gives it. A quotient rounds toward zero, and the
remainder has the sign of the numerator. A zero divisor, or a remainder in an exact quotient, is an error on the
lane. The wrap is the value modulo `2^right`, read back signed. -/
def opResult (lane : Lane) (ts : List Table) (op : Op) (right : Nat) (a b : Int) : Option Int :=
  match op with
  | .sum => some (a + b)
  | .difference => some (a - b)
  | .product => some (a * b)
  | .quotient => if b = 0 then none else some (a.tdiv b)
  | .remainder => if b = 0 then none else some (a.tmod b)
  | .exactQuotient => if b = 0 ∨ a.tmod b ≠ 0 then none else some (a.tdiv b)
  | .gcd => some (Int.gcd a b : Nat)
  | .compare => some (a - b).sign
  | .absolute => some (a.natAbs : Nat)
  | .and => some (andInt a b)
  | .xor => some (xorInt a b)
  | .wrap => some (a.bmod (2 ^ right))
  | .table => ts[right]?.map fun t => ((t.row (a.natAbs % 2 ^ 32 % 2 ^ t.indexBits) : Nat) : Int)
  | .ladder => lane.ladder a b
  | _ => none

/-- The value of a step on a lane, over the registers before it. `none` is an error on the lane. -/
def stepValue (lane : Lane) (ts : List Table) (regs : List (Option Int)) (s : Step) : Option Int :=
  match s.op with
  | .constant => some ((s.left + 2 ^ 32 * s.right : Nat) : Int)
  | .field => some (lane.read s.left s.member)
  | .fieldSigned => some (lane.readSigned s.left s.member)
  | .lane => some (lane.number : Int)
  | op => (regs.getD s.left none).bind fun a =>
      (if usesRight op then regs.getD s.right none else some 0).bind fun b => opResult lane ts op s.right a b

/-- The registers of a lane: each step in turn, over the registers before it. -/
def run (lane : Lane) (ts : List Table) (steps : List Step) : List (Option Int) :=
  steps.foldl (fun regs s => regs ++ [stepValue lane ts regs s]) []

/-- The register of step `i`. -/
def regAt (lane : Lane) (ts : List Table) (steps : List Step) (i : Nat) : Option Int :=
  (run lane ts steps).getD i none

theorem run_snoc (lane : Lane) (ts : List Table) (steps : List Step) (s : Step) :
    run lane ts (steps ++ [s]) = run lane ts steps ++ [stepValue lane ts (run lane ts steps) s] := by
  simp [run, List.foldl_append]

/-- The run from any registers keeps them, and adds one register for each step. -/
theorem run_from (lane : Lane) (ts : List Table) : ∀ (steps : List Step) (acc : List (Option Int)),
    acc <+: steps.foldl (fun regs s => regs ++ [stepValue lane ts regs s]) acc ∧
      (steps.foldl (fun regs s => regs ++ [stepValue lane ts regs s]) acc).length = acc.length + steps.length
  | [], acc => by simp
  | s :: rest, acc => by
    obtain ⟨h1, h2⟩ := run_from lane ts rest (acc ++ [stepValue lane ts acc s])
    simp only [List.foldl_cons]
    refine ⟨(List.prefix_append _ _).trans h1, ?_⟩
    rw [h2]
    simp
    omega

theorem run_length (lane : Lane) (ts : List Table) (steps : List Step) : (run lane ts steps).length = steps.length := by
  have := (run_from lane ts steps []).2
  simpa [run] using this

/-- A step after the others leaves their registers as they were. -/
theorem run_prefix (lane : Lane) (ts : List Table) {xs ys : List Step} (h : xs <+: ys) :
    run lane ts xs <+: run lane ts ys := by
  obtain ⟨zs, rfl⟩ := h
  unfold run
  rw [List.foldl_append]
  exact (run_from lane ts zs _).1

theorem regAt_prefix (lane : Lane) (ts : List Table) {xs ys : List Step} (h : xs <+: ys) {i : Nat}
    (hi : i < xs.length) : regAt lane ts ys i = regAt lane ts xs i := by
  unfold regAt
  obtain ⟨t, e⟩ := run_prefix lane ts h
  rw [← e, List.getD_eq_getElem?_getD, List.getD_eq_getElem?_getD,
    List.getElem?_append_left (by rw [run_length]; exact hi)]

theorem regAt_last (lane : Lane) (ts : List Table) (steps : List Step) (s : Step) :
    regAt lane ts (steps ++ [s]) steps.length = stepValue lane ts (run lane ts steps) s := by
  unfold regAt
  rw [run_snoc, List.getD_eq_getElem?_getD, List.getElem?_append_right (by simp [run_length])]
  simp [run_length]

/-- A step that reads registers reads its left, and its right where it has one. -/
theorem stepValue_reads (lane : Lane) (ts : List Table) (regs : List (Option Int)) (op : Op) (l r m : Nat)
    (hop : readsRegister op = true) :
    stepValue lane ts regs ⟨op, l, r, m⟩ = (regs.getD l none).bind fun a =>
      (if usesRight op then regs.getD r none else some 0).bind fun b => opResult lane ts op r a b := by
  cases op <;> simp_all [readsRegister, stepValue]

/-! ## The program -/

/-- `ExactRecordProgram`: its steps and the value of each that the program knows, its fields and its tables. Each
pool answers whether it meets the grown room of its array at a count. -/
structure Prog where
  steps : List Step
  known : List (Option Int)
  fieldBits : List Nat
  fieldOffset : List Nat
  shared : Nat
  tables : List Table
  failed : Bool
  pool : Nat → Bool
  fieldPool : Nat → Bool
  tablePool : Nat → Bool

/-- `exact_record_open`. -/
def opened (pool fieldPool tablePool : Nat → Bool) : Prog :=
  ⟨[], [], [], [], 0, [], false, pool, fieldPool, tablePool⟩

/-- `exact_record_small`: below `2^62` in size. -/
def small (v : Int) : Bool := decide (-2 ^ 62 < v ∧ v < 2 ^ 62)

/-- `exact_record_known`. -/
def knownAt (p : Prog) (i : Nat) : Option Int := if p.failed then none else p.known.getD i none

/-- `exact_record_append`: the step, and its value where the program knows it. A pool that does not meet the room
fails the program. -/
def append (p : Prog) (s : Step) (v : Option Int) : Prog × Nat :=
  if p.failed = false ∧ p.pool p.steps.length = true then
    ({p with steps := p.steps ++ [s], known := p.known ++ [v]}, p.steps.length)
  else ({p with failed := true}, 0)

/-- `exact_record_fold`: a known value as its constant, or as 0 less its magnitude below zero. -/
def fold (p : Prog) (v : Int) : Prog × Nat :=
  if 0 ≤ v then append p ⟨.constant, v.toNat % 2 ^ 32, v.toNat / 2 ^ 32, 0⟩ (some v)
  else
    let z := append p ⟨.constant, 0, 0, 0⟩ (some 0)
    let c := append z.1 ⟨.constant, (-v).toNat % 2 ^ 32, (-v).toNat / 2 ^ 32, 0⟩ (some (-v))
    append c.1 ⟨.difference, z.2, c.2, 0⟩ (some v)

/-- The wrap of `exact_record_value`: the remainder toward zero, moved to 0 or above, then down by the whole where
it reaches half of it. -/
def wrapFold (a : Int) (right : Nat) : Int :=
  let whole : Int := 2 ^ right
  let residue := a.tmod whole + (if a.tmod whole < 0 then whole else 0)
  if whole / 2 ≤ residue then residue - whole else residue

/-- `exact_record_value`: the value of a step over known operands, where the program knows it too. -/
def foldValue (op : Op) (a b : Int) (right : Nat) : Option Int :=
  match op with
  | .sum => if small (a + b) then some (a + b) else none
  | .difference => if small (a - b) then some (a - b) else none
  | .product => if a.natAbs ≠ 0 ∧ 2 ^ 62 / a.natAbs ≤ b.natAbs then none else some (a * b)
  | .quotient => if b = 0 then none else some (a.tdiv b)
  | .remainder => if b = 0 then none else some (a.tmod b)
  | .exactQuotient => if b ≠ 0 ∧ a.tmod b = 0 then some (a.tdiv b) else none
  | .compare => some ((if b < a then 1 else 0) - (if a < b then 1 else 0))
  | .absolute => some (if a < 0 then -a else a)
  | .and => some (andInt a b)
  | .xor => some (xorInt a b)
  | .wrap => if 63 ≤ right then some a else some (wrapFold a right)
  | _ => none

/-- The operations of two operands that `exact_record_step` folds. -/
def twoOp : Op → Bool
  | .sum | .difference | .product | .quotient | .remainder | .exactQuotient | .compare | .and | .xor => true
  | _ => false

/-- The operations of one operand that `exact_record_step` folds. -/
def oneOp : Op → Bool
  | .absolute | .wrap => true
  | _ => false

/-- The identities of `exact_record_step`: a sum with 0, a product with 1 or 0, a quotient by 1. Else the step. -/
def rest (p : Prog) (op : Op) (l r m : Nat) (ka kb : Option Int) : Prog × Nat :=
  if (op = .sum ∨ op = .difference) ∧ kb = some 0 then (p, l)
  else if op = .sum ∧ ka = some 0 then (p, r)
  else if op = .product ∧ (ka = some 0 ∨ kb = some 0) then fold p 0
  else if op = .product ∧ ka = some 1 then (p, r)
  else if (op = .product ∨ op = .quotient ∨ op = .exactQuotient) ∧ kb = some 1 then (p, l)
  else append p ⟨op, l, r, m⟩ none

/-- A call that fails the program and gives register 0. -/
def refused (p : Prog) : Prog × Nat := ({p with failed := true}, 0)

/-- `exact_record_step`. A wrap narrower than 4 bits fails the program. A step over known operands whose value is
below `2^62` in size is that constant. -/
def step (p : Prog) (op : Op) (l r m : Nat) : Prog × Nat :=
  if op = .wrap ∧ r < 4 then refused p else
  let ka := if twoOp op || oneOp op then knownAt p l else none
  let kb := if twoOp op then knownAt p r else none
  match ka.bind fun a => (if oneOp op then some 0 else kb).bind fun b => foldValue op a b r with
  | some v => if small v then fold p v else rest p op l r m ka kb
  | none => rest p op l r m ka kb

/-! ## The invariant -/

/-- Each value that the program knows is the value of its register on every lane, and is below `2^62` in size. -/
def Good (lane : Lane) (ts : List Table) (p : Prog) : Prop :=
  p.failed = false → p.known.length = p.steps.length ∧
    ∀ i v, p.known.getD i none = some v → regAt lane ts p.steps i = some v ∧ small v = true

/-- A call from `p` to `q` that returns `x`: `q` keeps the invariant and the steps of `p`. Where `q` has not failed,
`p` had not, and the register `x` holds each value that `value` has. -/
def Gives (lane : Lane) (ts : List Table) (p q : Prog) (x : Nat) (value : Option Int) : Prop :=
  Good lane ts q ∧ p.steps <+: q.steps ∧
    (q.failed = false → p.failed = false ∧ x < q.steps.length ∧ ∀ w, value = some w → regAt lane ts q.steps x = some w)

theorem opened_good (lane : Lane) (ts : List Table) (pool fieldPool tablePool : Nat → Bool) :
    Good lane ts (opened pool fieldPool tablePool) := fun _ => ⟨rfl, fun i v h => by simp [opened] at h⟩

theorem known_spec (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (i : Nat) (v : Int)
    (h : knownAt p i = some v) : p.failed = false ∧ regAt lane ts p.steps i = some v ∧ small v = true := by
  unfold knownAt at h
  by_cases f : p.failed = true
  · simp [f] at h
  · have f' : p.failed = false := by simpa using f
    rw [f'] at h
    exact ⟨f', (hg f').2 i v (by simpa using h)⟩

theorem gives_value (lane : Lane) (ts : List Table) {p q : Prog} {x : Nat} {v v' : Option Int}
    (h : Gives lane ts p q x v) (e : q.failed = false → v' = v) : Gives lane ts p q x v' :=
  ⟨h.1, h.2.1, fun f => by rw [e f]; exact h.2.2 f⟩

theorem gives_trans (lane : Lane) (ts : List Table) {p q r : Prog} {x y : Nat} {v w : Option Int}
    (h1 : Gives lane ts p q x v) (h2 : Gives lane ts q r y w) : Gives lane ts p r y w :=
  ⟨h2.1, h1.2.1.trans h2.2.1, fun f => ⟨(h1.2.2 (h2.2.2 f).1).1, (h2.2.2 f).2⟩⟩

/-- A call that gives a value gives each value that agrees with it. -/
theorem gives_sub (lane : Lane) (ts : List Table) {p q : Prog} {x : Nat} {v v' : Option Int}
    (h : Gives lane ts p q x v) (e : q.failed = false → ∀ w, v' = some w → v = some w) : Gives lane ts p q x v' :=
  ⟨h.1, h.2.1, fun f => ⟨(h.2.2 f).1, (h.2.2 f).2.1, fun w hw => (h.2.2 f).2.2 w (e f w hw)⟩⟩

/-- A register that a call gives keeps its value through each later call. -/
theorem gives_keep (lane : Lane) (ts : List Table) {p q r : Prog} {x y : Nat} {a : Int} {w : Option Int}
    (h1 : Gives lane ts p q x (some a)) (h2 : Gives lane ts q r y w) (f : r.failed = false) :
    x < r.steps.length ∧ regAt lane ts r.steps x = some a := by
  obtain ⟨_, xl, xv⟩ := h1.2.2 (h2.2.2 f).1
  obtain ⟨t, e⟩ := h2.2.1
  refine ⟨by rw [← e]; simp; omega, ?_⟩
  rw [regAt_prefix lane ts h2.2.1 xl]
  exact xv a rfl

/-- A call that returns a register of the program and writes nothing. -/
theorem keep_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (x : Nat) (v : Option Int)
    (h : p.failed = false → x < p.steps.length ∧ ∀ w, v = some w → regAt lane ts p.steps x = some w) :
    Gives lane ts p p x v :=
  ⟨hg, List.prefix_refl _, fun f => ⟨f, h f⟩⟩

/-- A call that fails the program gives each value, as no later call reads a register of it. -/
theorem refused_gives (lane : Lane) (ts : List Table) (p : Prog) (v : Option Int) :
    Gives lane ts p (refused p).1 (refused p).2 v :=
  ⟨fun f => by simp [refused] at f, List.prefix_refl _, fun f => by simp [refused] at f⟩

theorem append_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (s : Step) (v : Option Int)
    (hv : p.failed = false → ∀ w, v = some w → stepValue lane ts (run lane ts p.steps) s = some w ∧ small w = true) :
    Gives lane ts p (append p s v).1 (append p s v).2 (stepValue lane ts (run lane ts p.steps) s) := by
  unfold append
  by_cases c : p.failed = false ∧ p.pool p.steps.length = true
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
    obtain ⟨hl, hk⟩ := hg c.1
    refine ⟨fun _ => ⟨by simp [hl], fun i w h => ?_⟩, List.prefix_append _ _,
      fun _ => ⟨c.1, by simp, fun w e => by rw [regAt_last, e]⟩⟩
    dsimp only at h ⊢
    rw [List.getD_eq_getElem?_getD] at h
    rcases Nat.lt_trichotomy i p.known.length with lt | eq | gt
    · rw [List.getElem?_append_left lt, ← List.getD_eq_getElem?_getD] at h
      obtain ⟨r1, r2⟩ := hk i w h
      exact ⟨by rw [regAt_prefix lane ts (List.prefix_append _ _) (by omega)]; exact r1, r2⟩
    · rw [List.getElem?_append_right (by omega), eq] at h
      simp at h
      obtain ⟨r1, r2⟩ := hv c.1 w h
      exact ⟨by rw [eq, hl, regAt_last]; exact r1, r2⟩
    · rw [List.getElem?_append_right (by omega)] at h
      rw [List.getElem?_eq_none (by simp; omega)] at h
      simp at h
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
    exact ⟨fun f => by simp at f, List.prefix_refl _, fun f => by simp at f⟩

/-- `exact_record_fold` writes a known value below `2^62` in size. -/
theorem fold_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (v : Int) (hs : small v = true) :
    Gives lane ts p (fold p v).1 (fold p v).2 (some v) := by
  have sv : -2 ^ 62 < v ∧ v < 2 ^ 62 := by simpa [small] using hs
  unfold fold
  by_cases n : 0 ≤ v
  · rw [ite_eq_left_of_eq_true _ _ (eq_true n)]
    have e : stepValue lane ts (run lane ts p.steps) ⟨.constant, v.toNat % 2 ^ 32, v.toNat / 2 ^ 32, 0⟩ = some v := by
      simp only [stepValue]
      congr 1
      omega
    refine gives_value lane ts (append_gives lane ts p hg _ _ fun _ w h => ?_) (fun _ => e.symm)
    cases h
    exact ⟨e, hs⟩
  rw [ite_eq_right_of_eq_false _ _ (eq_false n)]
  dsimp only
  have h1 := append_gives lane ts p hg ⟨.constant, 0, 0, 0⟩ (some 0) fun _ w h => by
    cases h
    exact ⟨by simp [stepValue], by decide⟩
  have h1' := gives_value lane ts h1 (v' := some 0) fun _ => by simp [stepValue]
  generalize append p ⟨.constant, 0, 0, 0⟩ (some 0) = z at h1'
  have e2 : stepValue lane ts (run lane ts z.1.steps) ⟨.constant, (-v).toNat % 2 ^ 32, (-v).toNat / 2 ^ 32, 0⟩ =
      some (-v) := by
    simp only [stepValue]
    congr 1
    omega
  have h2 := append_gives lane ts z.1 h1'.1 ⟨.constant, (-v).toNat % 2 ^ 32, (-v).toNat / 2 ^ 32, 0⟩ (some (-v))
    fun _ w h => by
      cases h
      exact ⟨e2, by simp [small]; omega⟩
  have h2' := gives_value lane ts h2 (v' := some (-v)) fun _ => e2.symm
  generalize append z.1 ⟨.constant, (-v).toNat % 2 ^ 32, (-v).toNat / 2 ^ 32, 0⟩ (some (-v)) = c at h2'
  have ev : c.1.failed = false →
      stepValue lane ts (run lane ts c.1.steps) ⟨.difference, z.2, c.2, 0⟩ = some v := fun f => by
    have zr := (gives_keep lane ts h1' h2' f).2
    have cv := (h2'.2.2 f).2.2 (-v) rfl
    unfold regAt at zr cv
    rw [stepValue_reads _ _ _ _ _ _ _ rfl]
    simp only [usesRight, ↓reduceIte, zr, cv, Option.bind_some, opResult]
    simp
  have h3 := append_gives lane ts c.1 h2'.1 ⟨.difference, z.2, c.2, 0⟩ (some v) fun f w h => by
    cases h
    exact ⟨ev f, hs⟩
  exact gives_trans lane ts (gives_trans lane ts h1' h2')
    (gives_value lane ts h3 fun f => (ev (h3.2.2 f).1).symm)

/-! ## The fold -/

/-- The wrap that the fold computes is the wrap of the device, for a width of 1 bit or more. -/
theorem wrapFold_eq (a : Int) (r : Nat) (hr : 1 ≤ r) : wrapFold a r = a.bmod (2 ^ r) := by
  obtain ⟨k, rfl⟩ : ∃ k, r = k + 1 := ⟨r - 1, by omega⟩
  have pk : 0 < (2 : Int) ^ k := Int.pow_pos (by decide)
  have mc : ((2 ^ (k + 1) : Nat) : Int) = 2 * 2 ^ k := by
    push_cast
    rw [Int.pow_succ, Int.mul_comm]
  have wc : (2 : Int) ^ (k + 1) = 2 * 2 ^ k := by rw [Int.pow_succ, Int.mul_comm]
  unfold wrapFold Int.bmod
  dsimp only
  rw [mc, wc]
  generalize (2 : Int) ^ k = K at pk ⊢
  have t1 := Int.tmod_lt_of_pos a (show 0 < 2 * K by omega)
  have t2 := Int.lt_tmod_of_pos a (show 0 < 2 * K by omega)
  have e := Int.tdiv_mul_add_tmod a (2 * K)
  generalize a.tmod (2 * K) = t at t1 t2 e ⊢
  generalize a.tdiv (2 * K) = q at e
  have em : a % (2 * K) = t + (if t < 0 then 2 * K else 0) := by
    by_cases neg : t < 0
    · have h : a = (t + 2 * K) + (q - 1) * (2 * K) := by
        rw [Int.sub_mul, Int.one_mul]
        generalize q * (2 * K) = Q at e ⊢
        omega
      rw [h, Int.add_mul_emod_self_right, Int.emod_eq_of_lt (by omega) (by omega)]
      simp [neg]
    · have h : a = t + q * (2 * K) := by
        generalize q * (2 * K) = Q at e ⊢
        omega
      rw [h, Int.add_mul_emod_self_right, Int.emod_eq_of_lt (by omega) (by omega)]
      simp [neg]
  rw [em]
  by_cases neg : t < 0 <;> simp only [neg, ↓reduceIte] <;> split <;> split <;> omega

/-- Over operands below `2^62` in size, a value that the fold knows is the value of the device. -/
theorem fold_sound (lane : Lane) (ts : List Table) (op : Op) (a b : Int) (r : Nat) (v : Int)
    (ha : small a = true) (hw : op = .wrap → 1 ≤ r) (h : foldValue op a b r = some v) :
    opResult lane ts op r a b = some v := by
  have sa : -2 ^ 62 < a ∧ a < 2 ^ 62 := by simpa [small] using ha
  cases op with
  | sum | difference | product | quotient | remainder | exactQuotient =>
    simp only [foldValue] at h
    split at h <;> simp_all [opResult]
  | compare =>
    simp only [foldValue, Option.some.injEq] at h
    rw [← h]
    simp only [opResult, Option.some.injEq]
    rcases Int.lt_trichotomy a b with c | c | c
    · rw [Int.sign_eq_neg_one_of_neg (by omega)]
      simp [c, Int.not_lt.mpr (Int.le_of_lt c)]
    · subst c
      simp
    · rw [Int.sign_eq_one_of_pos (by omega)]
      simp [c, Int.not_lt.mpr (Int.le_of_lt c)]
  | absolute =>
    simp only [foldValue, Option.some.injEq] at h
    rw [← h]
    simp only [opResult, Option.some.injEq]
    by_cases c : a < 0
    · simp [c, Int.ofNat_natAbs_of_nonpos (Int.le_of_lt c)]
    · simp [c, Int.natAbs_of_nonneg (Int.not_lt.mp c)]
  | and | xor =>
    simp only [foldValue] at h
    simp_all [opResult]
  | wrap =>
    simp only [foldValue] at h
    simp only [opResult]
    by_cases c : 63 ≤ r
    · rw [ite_eq_left_of_eq_true _ _ (eq_true c)] at h
      cases h
      have p : 2 ^ 63 ≤ 2 ^ r := Nat.pow_le_pow_right (by decide) c
      have p' : (2 : Int) ^ 63 ≤ ((2 ^ r : Nat) : Int) := by exact_mod_cast p
      rw [Int.bmod_eq_of_le_mul_two (by omega) (by omega)]
    · rw [ite_eq_right_of_eq_false _ _ (eq_false c)] at h
      cases h
      rw [wrapFold_eq a r (hw rfl)]
  | field | constant | ladder | fieldSigned | table | gcd | lane => simp [foldValue] at h

/-! ## The step -/

theorem twoOp_uses (op : Op) (h : twoOp op = true) : usesRight op = true := by
  cases op <;> simp_all [twoOp, usesRight]

theorem oneOp_not (op : Op) (h : oneOp op = true) : usesRight op = false ∧ twoOp op = false := by
  cases op <;> simp_all [oneOp, usesRight, twoOp]

/-- The identities of `exact_record_step` give the value of the step, and else the step itself. -/
theorem rest_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (op : Op) (l r m : Nat)
    (ka kb : Option Int) (hop : readsRegister op = true) (hl : p.failed = false → l < p.steps.length)
    (hr : p.failed = false → usesRight op = true → r < p.steps.length)
    (hka : ∀ a, ka = some a → p.failed = false ∧ regAt lane ts p.steps l = some a)
    (hkb : ∀ b, kb = some b → p.failed = false ∧ usesRight op = true ∧ regAt lane ts p.steps r = some b) :
    Gives lane ts p (rest p op l r m ka kb).1 (rest p op l r m ka kb).2
      (stepValue lane ts (run lane ts p.steps) ⟨op, l, r, m⟩) := by
  rw [stepValue_reads _ _ _ _ _ _ _ hop]
  unfold rest
  by_cases c1 : (op = .sum ∨ op = .difference) ∧ kb = some 0
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c1)]
    obtain ⟨f, _, rb⟩ := hkb 0 c1.2
    refine keep_gives lane ts p hg l _ fun _ => ⟨hl f, fun w h => ?_⟩
    unfold regAt at rb ⊢
    rcases c1.1 with e | e <;> subst e <;>
      simp only [usesRight, ↓reduceIte, rb, Option.bind_some, opResult] at h <;>
      cases e : (run lane ts p.steps).getD l none <;> simp_all
  rw [ite_eq_right_of_eq_false _ _ (eq_false c1)]
  by_cases c2 : op = .sum ∧ ka = some 0
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c2)]
    obtain ⟨f, ra⟩ := hka 0 c2.2
    obtain ⟨e, _⟩ := c2
    subst e
    refine keep_gives lane ts p hg r _ fun _ => ⟨hr f rfl, fun w h => ?_⟩
    unfold regAt at ra ⊢
    simp only [usesRight, ↓reduceIte, ra, Option.bind_some, opResult] at h
    cases e : (run lane ts p.steps).getD r none <;> simp_all
  rw [ite_eq_right_of_eq_false _ _ (eq_false c2)]
  by_cases c3 : op = .product ∧ (ka = some 0 ∨ kb = some 0)
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c3)]
    obtain ⟨e, z⟩ := c3
    subst e
    refine gives_sub lane ts (fold_gives lane ts p hg 0 (by decide)) fun _ w h => ?_
    rcases z with z | z
    · obtain ⟨_, ra⟩ := hka 0 z
      unfold regAt at ra
      simp only [usesRight, ↓reduceIte, ra, Option.bind_some, opResult] at h
      cases e : (run lane ts p.steps).getD r none <;> simp_all
    · obtain ⟨_, _, rb⟩ := hkb 0 z
      unfold regAt at rb
      simp only [usesRight, ↓reduceIte, rb, Option.bind_some, opResult] at h
      cases e : (run lane ts p.steps).getD l none <;> simp_all
  rw [ite_eq_right_of_eq_false _ _ (eq_false c3)]
  by_cases c4 : op = .product ∧ ka = some 1
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c4)]
    obtain ⟨f, ra⟩ := hka 1 c4.2
    obtain ⟨e, _⟩ := c4
    subst e
    refine keep_gives lane ts p hg r _ fun _ => ⟨hr f rfl, fun w h => ?_⟩
    unfold regAt at ra ⊢
    simp only [usesRight, ↓reduceIte, ra, Option.bind_some, opResult] at h
    cases e : (run lane ts p.steps).getD r none <;> simp_all
  rw [ite_eq_right_of_eq_false _ _ (eq_false c4)]
  by_cases c5 : (op = .product ∨ op = .quotient ∨ op = .exactQuotient) ∧ kb = some 1
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c5)]
    obtain ⟨f, _, rb⟩ := hkb 1 c5.2
    refine keep_gives lane ts p hg l _ fun _ => ⟨hl f, fun w h => ?_⟩
    unfold regAt at rb ⊢
    rcases c5.1 with e | e | e <;> subst e <;>
      simp only [usesRight, ↓reduceIte, rb, Option.bind_some, opResult] at h <;>
      cases e : (run lane ts p.steps).getD l none <;> simp_all
  rw [ite_eq_right_of_eq_false _ _ (eq_false c5)]
  have ag := append_gives lane ts p hg ⟨op, l, r, m⟩ none fun _ w h => by cases h
  rw [stepValue_reads _ _ _ _ _ _ _ hop] at ag
  exact ag

/-- `exact_record_step`: its register holds each value of the step on the device. -/
theorem step_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (op : Op) (l r m : Nat)
    (hop : readsRegister op = true) (hl : p.failed = false → l < p.steps.length)
    (hr : p.failed = false → usesRight op = true → r < p.steps.length) :
    Gives lane ts p (step p op l r m).1 (step p op l r m).2
      (stepValue lane ts (run lane ts p.steps) ⟨op, l, r, m⟩) := by
  unfold step
  by_cases narrow : op = .wrap ∧ r < 4
  · rw [ite_eq_left_of_eq_true _ _ (eq_true narrow)]
    exact refused_gives lane ts p _
  rw [ite_eq_right_of_eq_false _ _ (eq_false narrow)]
  have hw : op = .wrap → 1 ≤ r := fun e => by
    have : ¬ r < 4 := fun h => narrow ⟨e, h⟩
    omega
  dsimp only
  generalize hka : (if (twoOp op || oneOp op) = true then knownAt p l else none) = ka
  generalize hkb : (if twoOp op = true then knownAt p r else none) = kb
  have kaS : ∀ a, ka = some a → (twoOp op || oneOp op) = true ∧ p.failed = false ∧
      regAt lane ts p.steps l = some a ∧ small a = true := by
    intro a h
    rw [← hka] at h
    by_cases c : (twoOp op || oneOp op) = true
    · rw [ite_eq_left_of_eq_true _ _ (eq_true c)] at h
      exact ⟨c, known_spec lane ts p hg l a h⟩
    · rw [ite_eq_right_of_eq_false _ _ (eq_false c)] at h
      cases h
  have kbS : ∀ b, kb = some b → twoOp op = true ∧ p.failed = false ∧
      regAt lane ts p.steps r = some b ∧ small b = true := by
    intro b h
    rw [← hkb] at h
    by_cases c : twoOp op = true
    · rw [ite_eq_left_of_eq_true _ _ (eq_true c)] at h
      exact ⟨c, known_spec lane ts p hg r b h⟩
    · rw [ite_eq_right_of_eq_false _ _ (eq_false c)] at h
      cases h
  have restG := rest_gives lane ts p hg op l r m ka kb hop hl hr
    (fun a h => ⟨(kaS a h).2.1, (kaS a h).2.2.1⟩)
    (fun b h => ⟨(kbS b h).2.1, twoOp_uses op (kbS b h).1, (kbS b h).2.2.1⟩)
  split
  · next v hv =>
    by_cases s : small v = true
    · rw [ite_eq_left_of_eq_true _ _ (eq_true s)]
      refine gives_sub lane ts (fold_gives lane ts p hg v s) fun _ w h => ?_
      obtain ⟨a, ea, hb⟩ := Option.bind_eq_some_iff.mp hv
      obtain ⟨b, eb, hf⟩ := Option.bind_eq_some_iff.mp hb
      obtain ⟨_, _, ra, sa⟩ := kaS a ea
      have so := fold_sound lane ts op a b r v sa hw hf
      rw [stepValue_reads _ _ _ _ _ _ _ hop] at h
      unfold regAt at ra
      by_cases o : oneOp op = true
      · rw [ite_eq_left_of_eq_true _ _ (eq_true o)] at eb
        cases eb
        simp only [ra, Option.bind_some, (oneOp_not op o).1, Bool.false_eq_true, ↓reduceIte, so] at h
        exact h
      · rw [ite_eq_right_of_eq_false _ _ (eq_false o)] at eb
        obtain ⟨t, _, rb, _⟩ := kbS b eb
        unfold regAt at rb
        simp only [ra, Option.bind_some, twoOp_uses op t, ↓reduceIte, rb, so] at h
        exact h
    · rw [ite_eq_right_of_eq_false _ _ (eq_false s)]
      exact restG
  · exact restG

/-! ## The calls -/

/-- Register `x` holds `a` on every lane, where the program has not failed. -/
def Holds (lane : Lane) (ts : List Table) (p : Prog) (x : Nat) (a : Int) : Prop :=
  p.failed = false → x < p.steps.length ∧ regAt lane ts p.steps x = some a

theorem gives_holds (lane : Lane) (ts : List Table) {p q : Prog} {x : Nat} {a : Int}
    (h : Gives lane ts p q x (some a)) : Holds lane ts q x a :=
  fun f => ⟨(h.2.2 f).2.1, (h.2.2 f).2.2 a rfl⟩

theorem holds_after (lane : Lane) (ts : List Table) {q r : Prog} {x y : Nat} {a : Int} {w : Option Int}
    (h : Holds lane ts q x a) (g : Gives lane ts q r y w) : Holds lane ts r x a := fun f => by
  obtain ⟨xl, xv⟩ := h (g.2.2 f).1
  obtain ⟨t, e⟩ := g.2.1
  refine ⟨by rw [← e]; simp; omega, ?_⟩
  rw [regAt_prefix lane ts g.2.1 xl]
  exact xv

theorem holds_value (lane : Lane) (ts : List Table) {p : Prog} {x : Nat} {a b : Int} (h : Holds lane ts p x a)
    (e : a = b) : Holds lane ts p x b := by
  rw [← e]
  exact h

theorem holds_gives (lane : Lane) (ts : List Table) {p : Prog} {x : Nat} {a : Int} (hg : Good lane ts p)
    (h : Holds lane ts p x a) : Gives lane ts p p x (some a) :=
  keep_gives lane ts p hg x _ fun f => ⟨(h f).1, fun w e => by cases e; exact (h f).2⟩

/-- A step of two registers, as `exact_record_sum`, `exact_record_difference`, `exact_record_product`,
`exact_record_quotient`, `exact_record_remainder` and `exact_record_exact_quotient` write it. -/
theorem bin_gives (lane : Lane) (ts : List Table) (q : Prog) (hg : Good lane ts q) (op : Op) (x y : Nat)
    (a b v : Int) (hx : Holds lane ts q x a) (hy : Holds lane ts q y b) (hop : readsRegister op = true)
    (hu : usesRight op = true) (hv : opResult lane ts op y a b = some v) :
    Gives lane ts q (step q op x y 0).1 (step q op x y 0).2 (some v) := by
  have s := step_gives lane ts q hg op x y 0 hop (fun f => (hx f).1) (fun f _ => (hy f).1)
  refine gives_sub lane ts s fun f w h => ?_
  cases h
  have f' := (s.2.2 f).1
  rw [stepValue_reads _ _ _ _ _ _ _ hop]
  have ra := (hx f').2
  have rb := (hy f').2
  unfold regAt at ra rb
  simp only [ra, rb, hu, ↓reduceIte, Option.bind_some, hv]

/-- A step of one register, as `exact_record_absolute`, `exact_record_wrap` and `exact_record_lookup` write it. -/
theorem un_gives (lane : Lane) (ts : List Table) (q : Prog) (hg : Good lane ts q) (op : Op) (x r : Nat)
    (a v : Int) (hx : Holds lane ts q x a) (hop : readsRegister op = true) (hu : usesRight op = false)
    (hv : opResult lane ts op r a 0 = some v) :
    Gives lane ts q (step q op x r 0).1 (step q op x r 0).2 (some v) := by
  have s := step_gives lane ts q hg op x r 0 hop (fun f => (hx f).1) (fun _ e => by simp [hu] at e)
  refine gives_sub lane ts s fun f w h => ?_
  cases h
  have ra := (hx (s.2.2 f).1).2
  rw [stepValue_reads _ _ _ _ _ _ _ hop]
  unfold regAt at ra
  simp only [ra, hu, Bool.false_eq_true, ↓reduceIte, Option.bind_some, hv]

/-- A step that reads no register: a field, a signed field or the lane's own number. -/
theorem other_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (op : Op) (l r m : Nat)
    (hop : op = .field ∨ op = .fieldSigned ∨ op = .lane) :
    Gives lane ts p (step p op l r m).1 (step p op l r m).2
      (stepValue lane ts (run lane ts p.steps) ⟨op, l, r, m⟩) := by
  have e : step p op l r m = append p ⟨op, l, r, m⟩ none := by
    rcases hop with h | h | h <;> subst h <;> simp [step, twoOp, oneOp, rest]
  rw [e]
  exact append_gives lane ts p hg _ none fun _ w h => by cases h

/-- `exact_record_constant`. The program knows a constant below `2^62`. -/
def constant (p : Prog) (v : Nat) : Prog × Nat :=
  append p ⟨.constant, v % 2 ^ 32, v / 2 ^ 32 % 2 ^ 32, 0⟩ (if v < 2 ^ 62 then some (v : Int) else none)

theorem constant_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (v : Nat) (hv : v < 2 ^ 64) :
    Gives lane ts p (constant p v).1 (constant p v).2 (some (v : Int)) := by
  have e : stepValue lane ts (run lane ts p.steps) ⟨.constant, v % 2 ^ 32, v / 2 ^ 32 % 2 ^ 32, 0⟩ =
      some (v : Int) := by
    simp only [stepValue]
    congr 2
    omega
  refine gives_value lane ts (append_gives lane ts p hg _ _ fun _ w h => ?_) fun _ => e.symm
  by_cases c : v < 2 ^ 62
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c)] at h
    cases h
    exact ⟨e, by simp [small]; omega⟩
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c)] at h
    cases h

/-- `exact_record_negate`: 0 less the value. -/
def negate (p : Prog) (x : Nat) : Prog × Nat :=
  let z := constant p 0
  step z.1 .difference z.2 x 0

theorem negate_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (x : Nat) (a : Int)
    (hx : Holds lane ts p x a) : Gives lane ts p (negate p x).1 (negate p x).2 (some (-a)) := by
  have c := constant_gives lane ts p hg 0 (by decide)
  exact gives_trans lane ts c (bin_gives lane ts _ c.1 .difference _ x 0 a (-a) (gives_holds lane ts c)
    (holds_after lane ts hx c) rfl rfl (by simp [opResult]))

/-- The magnitude of an integer, as an integer. -/
theorem natAbs_cast (v : Int) : (v.natAbs : Int) = if v < 0 then -v else v := by
  by_cases c : v < 0
  · simp [c, Int.ofNat_natAbs_of_nonpos (Int.le_of_lt c)]
  · simp [c, Int.natAbs_of_nonneg (Int.not_lt.mp c)]

/-- `exact_record_signed`: a value below `2^62` in size as its fold, else its magnitude, negated below zero. -/
def signed (p : Prog) (v : Int) : Prog × Nat :=
  if small v then fold p v
  else
    let c := constant p v.natAbs
    if v < 0 then negate c.1 c.2 else c

theorem signed_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (v : Int)
    (hv : -2 ^ 63 ≤ v ∧ v < 2 ^ 63) : Gives lane ts p (signed p v).1 (signed p v).2 (some v) := by
  unfold signed
  by_cases s : small v = true
  · rw [ite_eq_left_of_eq_true _ _ (eq_true s)]
    exact fold_gives lane ts p hg v s
  rw [ite_eq_right_of_eq_false _ _ (eq_false s)]
  have na := natAbs_cast v
  have c := constant_gives lane ts p hg v.natAbs (by split at na <;> omega)
  dsimp only
  by_cases n : v < 0
  · rw [ite_eq_left_of_eq_true _ _ (eq_true n)]
    have g := gives_trans lane ts c (negate_gives lane ts _ c.1 _ _ (gives_holds lane ts c))
    refine gives_value lane ts g fun _ => ?_
    rw [na, ite_eq_left_of_eq_true _ _ (eq_true n), Int.neg_neg]
  · rw [ite_eq_right_of_eq_false _ _ (eq_false n)]
    refine gives_value lane ts c fun _ => ?_
    rw [na, ite_eq_right_of_eq_false _ _ (eq_false n)]

/-- The loop of `exact_record_power_two`: a product with `2^63` for each turn. -/
def powerTwoLoop (p : Prog) (out : Nat) : Nat → Prog × Nat
  | 0 => (p, out)
  | k + 1 =>
    let c := constant p (2 ^ 63)
    let s := step c.1 .product out c.2 0
    powerTwoLoop s.1 s.2 k

/-- `exact_record_power_two`: `2^(bits mod 63)`, then a product with `2^63` for each 63 bits. -/
def powerTwo (p : Prog) (bits : Nat) : Prog × Nat :=
  let c := constant p (2 ^ (bits % 63))
  powerTwoLoop c.1 c.2 (bits / 63)

theorem powerTwoLoop_gives (lane : Lane) (ts : List Table) :
    ∀ (k : Nat) (p : Prog) (out : Nat) (a : Int), Good lane ts p → Holds lane ts p out a →
      Gives lane ts p (powerTwoLoop p out k).1 (powerTwoLoop p out k).2 (some (a * 2 ^ (63 * k)))
  | 0, p, out, a, hg, h => by
    simp only [powerTwoLoop, Nat.mul_zero, Int.pow_zero, Int.mul_one]
    exact holds_gives lane ts hg h
  | k + 1, p, out, a, hg, h => by
    have c := constant_gives lane ts p hg (2 ^ 63) (by decide)
    have s := bin_gives lane ts _ c.1 .product out _ a _ (a * 2 ^ 63) (holds_after lane ts h c)
      (gives_holds lane ts c) rfl rfl (by simp [opResult])
    have l := powerTwoLoop_gives lane ts k _ _ _ s.1 (gives_holds lane ts s)
    refine gives_value lane ts (gives_trans lane ts c (gives_trans lane ts s l)) fun _ => ?_
    rw [Nat.mul_succ, Int.pow_add, Int.mul_assoc, Int.mul_comm ((2 : Int) ^ 63)]

theorem powerTwo_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (bits : Nat) :
    Gives lane ts p (powerTwo p bits).1 (powerTwo p bits).2 (some (2 ^ bits)) := by
  have c := constant_gives lane ts p hg (2 ^ (bits % 63)) (Nat.pow_lt_pow_right (by decide) (by omega))
  have l := powerTwoLoop_gives lane ts (bits / 63) _ _ _ c.1 (gives_holds lane ts c)
  refine gives_value lane ts (gives_trans lane ts c l) fun _ => ?_
  push_cast
  rw [← Int.pow_add, Nat.mod_add_div]

/-- `~0 >> (64 - bits)` is `2^bits - 1`. -/
theorem shifted_ones (b : Nat) (h0 : 0 < b) (h : b < 64) : (2 ^ 64 - 1) / 2 ^ (64 - b) = 2 ^ b - 1 := by
  have hM : 2 ^ 64 = 2 ^ b * 2 ^ (64 - b) := by rw [← Nat.pow_add]; congr 1; omega
  have M1 : 1 ≤ 2 ^ (64 - b) := Nat.one_le_two_pow
  have B1 : 1 ≤ 2 ^ b := Nat.one_le_two_pow
  rw [hM]
  generalize 2 ^ b = B at *
  generalize 2 ^ (64 - b) = M at *
  have P1 : 1 ≤ B * M := by simpa using Nat.mul_le_mul B1 M1
  apply Nat.div_eq_of_lt_le
  · rw [Nat.sub_mul, Nat.one_mul]
    generalize B * M = P at P1 ⊢
    omega
  · rw [Nat.sub_add_cancel B1]
    generalize B * M = P at P1 ⊢
    omega

/-- `exact_record_mask`: `2^bits - 1`. -/
def mask (p : Prog) (bits : Nat) : Prog × Nat :=
  if bits < 64 then constant p (if bits = 0 then 0 else (2 ^ 64 - 1) / 2 ^ (64 - bits))
  else
    let t := powerTwo p bits
    let o := constant t.1 1
    step o.1 .difference t.2 o.2 0

theorem mask_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (bits : Nat) :
    Gives lane ts p (mask p bits).1 (mask p bits).2 (some (2 ^ bits - 1)) := by
  unfold mask
  by_cases b : bits < 64
  · rw [ite_eq_left_of_eq_true _ _ (eq_true b)]
    have e : (if bits = 0 then 0 else (2 ^ 64 - 1) / 2 ^ (64 - bits)) = 2 ^ bits - 1 := by
      by_cases z : bits = 0
      · subst z
        rfl
      · rw [ite_eq_right_of_eq_false _ _ (eq_false z), shifted_ones bits (by omega) b]
    rw [e]
    have lt : 2 ^ bits - 1 < 2 ^ 64 := by
      have := Nat.pow_lt_pow_right (a := 2) (by decide) b
      omega
    refine gives_value lane ts (constant_gives lane ts p hg _ lt) fun _ => ?_
    have one := Nat.one_le_two_pow (n := bits)
    have h2 : ((2 ^ bits : Nat) : Int) = (2 : Int) ^ bits := by simp
    rw [← h2]
    generalize 2 ^ bits = B at one ⊢
    congr 1
    omega
  · rw [ite_eq_right_of_eq_false _ _ (eq_false b)]
    have t := powerTwo_gives lane ts p hg bits
    have o := constant_gives lane ts _ t.1 1 (by decide)
    exact gives_trans lane ts t (gives_trans lane ts o (bin_gives lane ts _ o.1 .difference _ _ _ _ _
      (holds_after lane ts (gives_holds lane ts t) o) (gives_holds lane ts o) rfl rfl (by simp [opResult])))

theorem pow_sub_one_cast (bits : Nat) : (2 : Int) ^ bits - 1 = ((2 ^ bits - 1 : Nat) : Int) := by
  have one := Nat.one_le_two_pow (n := bits)
  have h2 : ((2 ^ bits : Nat) : Int) = (2 : Int) ^ bits := by simp
  rw [← h2]
  generalize 2 ^ bits = B at one ⊢
  omega

theorem andInt_nat (m n : Nat) : andInt (m : Int) (n : Int) = ((m &&& n : Nat) : Int) := rfl

theorem andInt_neg (m n : Nat) : andInt (Int.negSucc m) (n : Int) = ((n - (n &&& m) : Nat) : Int) := rfl

/-- `exact_record_narrow`: the and with `2^bits - 1`. -/
def narrow (p : Prog) (x bits : Nat) : Prog × Nat :=
  let mk := mask p bits
  step mk.1 .and x mk.2 0

/-- A value in `[0, 2^bits)` keeps its value through the narrow. -/
theorem narrow_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (x bits n : Nat)
    (hx : Holds lane ts p x n) (hn : n < 2 ^ bits) :
    Gives lane ts p (narrow p x bits).1 (narrow p x bits).2 (some (n : Int)) := by
  have mk := mask_gives lane ts p hg bits
  refine gives_trans lane ts mk (bin_gives lane ts _ mk.1 .and x _ n _ n (holds_after lane ts hx mk)
    (gives_holds lane ts mk) rfl rfl ?_)
  simp only [opResult]
  rw [pow_sub_one_cast, andInt_nat, Nat.and_two_pow_sub_one_of_lt_two_pow hn]

/-- `exact_record_lane_below`: the lane's own number, narrowed. -/
def laneBelow (p : Prog) (bits : Nat) : Prog × Nat :=
  let s := step p .lane 0 0 0
  narrow s.1 s.2 bits

theorem laneBelow_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (bits : Nat)
    (hn : lane.number < 2 ^ bits) :
    Gives lane ts p (laneBelow p bits).1 (laneBelow p bits).2 (some (lane.number : Int)) := by
  have s := gives_value lane ts (other_gives lane ts p hg .lane 0 0 0 (Or.inr (Or.inr rfl)))
    (v' := some (lane.number : Int)) fun _ => by simp [stepValue]
  exact gives_trans lane ts s (narrow_gives lane ts _ s.1 _ bits _ (gives_holds lane ts s) hn)

/-- `exact_record_read`: a field of a member, read as two's complement. -/
def read (p : Prog) (field member : Nat) : Prog × Nat := step p .fieldSigned field 0 member

/-- `exact_record_read_unsigned`: a field of a member, read as a magnitude. -/
def readUnsigned (p : Prog) (field member : Nat) : Prog × Nat := step p .field field 0 member

theorem read_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (field member : Nat) :
    Gives lane ts p (read p field member).1 (read p field member).2 (some (lane.readSigned field member)) :=
  gives_value lane ts (other_gives lane ts p hg .fieldSigned field 0 member (Or.inr (Or.inl rfl)))
    fun _ => by simp [stepValue]

theorem readUnsigned_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (field member : Nat) :
    Gives lane ts p (readUnsigned p field member).1 (readUnsigned p field member).2 (some (lane.read field member)) :=
  gives_value lane ts (other_gives lane ts p hg .field field 0 member (Or.inl rfl)) fun _ => by simp [stepValue]

/-- `exact_record_bit`: the and with `2^bit`, then its quotient by `2^bit`. -/
def bitOf (p : Prog) (x k : Nat) : Prog × Nat :=
  let pl := powerTwo p k
  let a := step pl.1 .and x pl.2 0
  step a.1 .quotient a.2 pl.2 0

theorem bitOf_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (x k : Nat) (v : Int)
    (hx : Holds lane ts p x v) :
    Gives lane ts p (bitOf p x k).1 (bitOf p x k).2 (some ((andInt v (2 ^ k)).tdiv (2 ^ k))) := by
  have pl := powerTwo_gives lane ts p hg k
  have a := bin_gives lane ts _ pl.1 .and x _ v _ (andInt v (2 ^ k)) (holds_after lane ts hx pl)
    (gives_holds lane ts pl) rfl rfl rfl
  have ne : (2 : Int) ^ k ≠ 0 := Int.ne_of_gt (Int.pow_pos (by decide))
  exact gives_trans lane ts pl (gives_trans lane ts a (bin_gives lane ts _ a.1 .quotient _ _ _ _ _
    (gives_holds lane ts a) (holds_after lane ts (gives_holds lane ts pl) a) rfl rfl (by simp [opResult, ne])))

/-- The and with a power of two keeps the one bit. -/
theorem and_two_pow (n k : Nat) : n &&& 2 ^ k = n / 2 ^ k % 2 * 2 ^ k := by
  apply Nat.eq_of_testBit_eq
  intro i
  rw [Nat.testBit_and, Nat.testBit_two_pow, Nat.testBit_mul_two_pow]
  by_cases e : k = i
  · subst e
    rcases Nat.mod_two_eq_zero_or_one (n / 2 ^ k) with h | h <;>
      simp [h, Nat.testBit_eq_decide_div_mod_eq]
  · by_cases le : k ≤ i
    · have t2 : n / 2 ^ k % 2 < 2 ^ (i - k) :=
        Nat.lt_of_lt_of_le (Nat.mod_lt _ (by decide))
          (Nat.pow_le_pow_right (n := 2) (by decide) (show 1 ≤ i - k by omega))
      simp [e, Nat.testBit_lt_two_pow t2]
    · simp [e, le]

/-- The bit of a value 0 or above. -/
theorem bit_nat (n k : Nat) : (andInt (n : Int) (2 ^ k)).tdiv (2 ^ k) = ((n / 2 ^ k % 2 : Nat) : Int) := by
  have h2 : (2 : Int) ^ k = ((2 ^ k : Nat) : Int) := by simp
  have ne : (2 : Int) ^ k ≠ 0 := Int.ne_of_gt (Int.pow_pos (by decide))
  rw [h2, andInt_nat, and_two_pow, ← h2]
  rcases Nat.mod_two_eq_zero_or_one (n / 2 ^ k) with h | h <;> simp [h, ne]

/-- The bit of a value below 0, `-(n + 1)`: the bit of `n`, flipped. -/
theorem bit_neg (n k : Nat) : (andInt (Int.negSucc n) (2 ^ k)).tdiv (2 ^ k) = 1 - ((n / 2 ^ k % 2 : Nat) : Int) := by
  have h2 : (2 : Int) ^ k = ((2 ^ k : Nat) : Int) := by simp
  have ne : (2 : Int) ^ k ≠ 0 := Int.ne_of_gt (Int.pow_pos (by decide))
  rw [h2, andInt_neg, Nat.and_comm, and_two_pow, ← h2]
  rcases Nat.mod_two_eq_zero_or_one (n / 2 ^ k) with h | h <;> simp [h, ne]

/-- `exact_record_above`: `(c + |c|) / 2` with `c` the compare. -/
def above (p : Prog) (l r : Nat) : Prog × Nat :=
  let c := step p .compare l r 0
  let ab := step c.1 .absolute c.2 0 0
  let s := step ab.1 .sum c.2 ab.2 0
  let two := constant s.1 2
  step two.1 .quotient s.2 two.2 0

theorem above_value (a b : Int) :
    ((a - b).sign + (((a - b).sign.natAbs : Nat) : Int)).tdiv 2 = if b < a then 1 else 0 := by
  rcases Int.lt_trichotomy a b with c | c | c
  · rw [Int.sign_eq_neg_one_of_neg (by omega)]
    simp [Int.not_lt.mpr (Int.le_of_lt c)]
  · subst c
    simp
  · rw [Int.sign_eq_one_of_pos (by omega)]
    simp [c]

theorem above_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (l r : Nat) (a b : Int)
    (hl : Holds lane ts p l a) (hr : Holds lane ts p r b) :
    Gives lane ts p (above p l r).1 (above p l r).2 (some (if b < a then 1 else 0)) := by
  have c := bin_gives lane ts p hg .compare l r a b _ hl hr rfl rfl rfl
  have ab := un_gives lane ts _ c.1 .absolute _ 0 _ _ (gives_holds lane ts c) rfl rfl rfl
  have s := bin_gives lane ts _ ab.1 .sum _ _ _ _ _ (holds_after lane ts (gives_holds lane ts c) ab)
    (gives_holds lane ts ab) rfl rfl rfl
  have two := constant_gives lane ts _ s.1 2 (by decide)
  have q := bin_gives lane ts _ two.1 .quotient _ _ _ _ (((a - b).sign + ((a - b).sign.natAbs : Int)).tdiv 2)
    (holds_after lane ts (gives_holds lane ts s) two)
    (gives_holds lane ts two) rfl rfl (by simp [opResult])
  refine gives_value lane ts (gives_trans lane ts c (gives_trans lane ts ab (gives_trans lane ts s
    (gives_trans lane ts two q)))) fun _ => ?_
  rw [← above_value a b]

/-- `exact_record_equal`: `1 - [left > right] - [right > left]`. -/
def equal (p : Prog) (l r : Nat) : Prog × Nat :=
  let o := constant p 1
  let a1 := above o.1 l r
  let once := step a1.1 .difference o.2 a1.2 0
  let a2 := above once.1 r l
  step a2.1 .difference once.2 a2.2 0

theorem equal_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (l r : Nat) (a b : Int)
    (hl : Holds lane ts p l a) (hr : Holds lane ts p r b) :
    Gives lane ts p (equal p l r).1 (equal p l r).2 (some (if a = b then 1 else 0)) := by
  have o := constant_gives lane ts p hg 1 (by decide)
  have a1 := above_gives lane ts _ o.1 l r a b (holds_after lane ts hl o) (holds_after lane ts hr o)
  have once := bin_gives lane ts _ a1.1 .difference _ _ _ _ _ (holds_after lane ts (gives_holds lane ts o) a1)
    (gives_holds lane ts a1) rfl rfl rfl
  have a2 := above_gives lane ts _ once.1 r l b a (holds_after lane ts (holds_after lane ts
    (holds_after lane ts hr o) a1) once) (holds_after lane ts (holds_after lane ts (holds_after lane ts hl o) a1) once)
  have fin := bin_gives lane ts _ a2.1 .difference _ _ _ _ _ (holds_after lane ts (gives_holds lane ts once) a2)
    (gives_holds lane ts a2) rfl rfl rfl
  refine gives_value lane ts (gives_trans lane ts o (gives_trans lane ts a1 (gives_trans lane ts once
    (gives_trans lane ts a2 fin)))) fun _ => ?_
  rcases Int.lt_trichotomy a b with c | c | c
  · simp [c, Int.ne_of_lt c, Int.not_lt.mpr (Int.le_of_lt c)]
  · simp [c]
  · simp [c, Int.ne_of_gt c, Int.not_lt.mpr (Int.le_of_lt c)]

/-- `exact_record_select`: where the program knows the flag, the register that it picks. Else
`if_zero + flag (if_one - if_zero)`. -/
def select (p : Prog) (flag x y : Nat) : Prog × Nat :=
  match knownAt p flag with
  | some f => (p, if f ≠ 0 then x else y)
  | none =>
    let d := step p .difference x y 0
    let pr := step d.1 .product flag d.2 0
    step pr.1 .sum y pr.2 0

theorem select_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (flag x y : Nat)
    (f a b : Int) (hf : Holds lane ts p flag f) (h01 : f = 0 ∨ f = 1) (hx : Holds lane ts p x a)
    (hy : Holds lane ts p y b) :
    Gives lane ts p (select p flag x y).1 (select p flag x y).2 (some (if f = 1 then a else b)) := by
  unfold select
  split
  · next f' hk =>
    obtain ⟨nf, rf, _⟩ := known_spec lane ts p hg flag f' hk
    have e : f' = f := by
      have := (hf nf).2
      rw [rf] at this
      exact Option.some.inj this
    subst e
    rcases h01 with h | h <;> subst h
    · exact holds_gives lane ts hg hy
    · exact holds_gives lane ts hg hx
  · have d := bin_gives lane ts p hg .difference x y a b _ hx hy rfl rfl rfl
    have pr := bin_gives lane ts _ d.1 .product flag _ f _ _ (holds_after lane ts hf d) (gives_holds lane ts d) rfl rfl
      rfl
    have s := bin_gives lane ts _ pr.1 .sum y _ b _ _ (holds_after lane ts (holds_after lane ts hy d) pr)
      (gives_holds lane ts pr) rfl rfl rfl
    refine gives_value lane ts (gives_trans lane ts d (gives_trans lane ts pr s)) fun _ => ?_
    rcases h01 with h | h <;> subst h <;> simp <;> omega

/-- `exact_record_min`. -/
def minOf (p : Prog) (l r : Nat) : Prog × Nat :=
  let ab := above p l r
  select ab.1 ab.2 r l

/-- `exact_record_max`. -/
def maxOf (p : Prog) (l r : Nat) : Prog × Nat :=
  let ab := above p l r
  select ab.1 ab.2 l r

theorem minOf_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (l r : Nat) (a b : Int)
    (hl : Holds lane ts p l a) (hr : Holds lane ts p r b) :
    Gives lane ts p (minOf p l r).1 (minOf p l r).2 (some (min a b)) := by
  have ab := above_gives lane ts p hg l r a b hl hr
  have s := select_gives lane ts _ ab.1 _ r l _ b a (gives_holds lane ts ab) (by split <;> simp)
    (holds_after lane ts hr ab) (holds_after lane ts hl ab)
  refine gives_value lane ts (gives_trans lane ts ab s) fun _ => ?_
  rw [Int.min_def]
  by_cases c : b < a
  · simp [c, Int.not_le.mpr c]
  · simp [c, Int.not_lt.mp c]

theorem maxOf_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (l r : Nat) (a b : Int)
    (hl : Holds lane ts p l a) (hr : Holds lane ts p r b) :
    Gives lane ts p (maxOf p l r).1 (maxOf p l r).2 (some (max a b)) := by
  have ab := above_gives lane ts p hg l r a b hl hr
  have s := select_gives lane ts _ ab.1 _ l r _ a b (gives_holds lane ts ab) (by split <;> simp)
    (holds_after lane ts hl ab) (holds_after lane ts hr ab)
  refine gives_value lane ts (gives_trans lane ts ab s) fun _ => ?_
  rw [Int.max_def]
  by_cases c : b < a
  · simp [c, Int.not_le.mpr c]
  · simp [c, Int.not_lt.mp c]

/-- `exact_record_down`: the quotient less 1. -/
def down (p : Prog) (l r : Nat) : Prog × Nat :=
  let q := step p .quotient l r 0
  let o := constant q.1 1
  step o.1 .difference q.2 o.2 0

/-- `exact_record_up`: the quotient more 1. -/
def up (p : Prog) (l r : Nat) : Prog × Nat :=
  let q := step p .quotient l r 0
  let o := constant q.1 1
  step o.1 .sum q.2 o.2 0

theorem down_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (l r : Nat) (a b : Int)
    (hl : Holds lane ts p l a) (hr : Holds lane ts p r b) (hb : b ≠ 0) :
    Gives lane ts p (down p l r).1 (down p l r).2 (some (a.tdiv b - 1)) := by
  have q := bin_gives lane ts p hg .quotient l r a b (a.tdiv b) hl hr rfl rfl (by simp [opResult, hb])
  have o := constant_gives lane ts _ q.1 1 (by decide)
  exact gives_trans lane ts q (gives_trans lane ts o (bin_gives lane ts _ o.1 .difference _ _ _ _ _
    (holds_after lane ts (gives_holds lane ts q) o) (gives_holds lane ts o) rfl rfl (by simp [opResult])))

theorem up_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (l r : Nat) (a b : Int)
    (hl : Holds lane ts p l a) (hr : Holds lane ts p r b) (hb : b ≠ 0) :
    Gives lane ts p (up p l r).1 (up p l r).2 (some (a.tdiv b + 1)) := by
  have q := bin_gives lane ts p hg .quotient l r a b (a.tdiv b) hl hr rfl rfl (by simp [opResult, hb])
  have o := constant_gives lane ts _ q.1 1 (by decide)
  exact gives_trans lane ts q (gives_trans lane ts o (bin_gives lane ts _ o.1 .sum _ _ _ _ _
    (holds_after lane ts (gives_holds lane ts q) o) (gives_holds lane ts o) rfl rfl (by simp [opResult])))

/-- The outward pair holds the quotient between it: `down < a / b < up`, whatever the signs. -/
theorem outward (a b : Int) (hb : b ≠ 0) :
    (a.tdiv b - 1) * b * b < a * b ∧ a * b < (a.tdiv b + 1) * b * b := by
  have e := Int.tdiv_mul_add_tmod a b
  have lt : (a.tmod b).natAbs < b.natAbs := by
    rw [Int.natAbs_tmod]
    exact Nat.mod_lt _ (Int.natAbs_pos.mpr hb)
  have lt' : ((a.tmod b).natAbs : Int) < (b.natAbs : Int) := Int.ofNat_lt.mpr lt
  rw [natAbs_cast, natAbs_cast] at lt'
  generalize a.tmod b = t at e lt'
  generalize a.tdiv b = q at e
  have ab : a * b = q * b * b + t * b := by rw [← e]; grind
  have tb : -(b * b) < t * b ∧ t * b < b * b := by
    by_cases bp : 0 < b
    · have h1 : -b < t ∧ t < b := by split at lt' <;> (try split at lt') <;> omega
      exact ⟨by have := Int.mul_lt_mul_of_pos_right h1.1 bp; grind,
        Int.mul_lt_mul_of_pos_right h1.2 bp⟩
    · have bn : b < 0 := by omega
      have h1 : b < t ∧ t < -b := by split at lt' <;> (try split at lt') <;> omega
      exact ⟨by have := Int.mul_lt_mul_of_neg_right h1.2 bn; grind,
        by have := Int.mul_lt_mul_of_neg_right h1.1 bn; grind⟩
  constructor <;> grind

/-- `exact_record_wrap`: the value modulo `2^bits`, read back signed. -/
def wrap (p : Prog) (x bits : Nat) : Prog × Nat := step p .wrap x bits 0

theorem wrap_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (x bits : Nat) (a : Int)
    (hx : Holds lane ts p x a) :
    Gives lane ts p (wrap p x bits).1 (wrap p x bits).2 (some (a.bmod (2 ^ bits))) :=
  un_gives lane ts p hg .wrap x bits a _ hx rfl rfl rfl

/-- A value in `[-2^(bits - 1), 2^(bits - 1))` keeps its value through the wrap. -/
theorem wrap_keeps (a : Int) (bits : Nat) (hb : 1 ≤ bits)
    (h : -(2 : Int) ^ (bits - 1) ≤ a ∧ a < (2 : Int) ^ (bits - 1)) : a.bmod (2 ^ bits) = a := by
  obtain ⟨k, rfl⟩ : ∃ k, bits = k + 1 := ⟨bits - 1, by omega⟩
  have mc : ((2 ^ (k + 1) : Nat) : Int) = 2 * 2 ^ k := by
    push_cast
    rw [Int.pow_succ, Int.mul_comm]
  simp only [Nat.add_sub_cancel] at h
  apply Int.bmod_eq_of_le_mul_two <;> rw [mc] <;> omega

/-- `exact_record_absolute`. -/
def absolute (p : Prog) (x : Nat) : Prog × Nat := step p .absolute x 0 0

theorem absolute_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (x : Nat) (a : Int)
    (hx : Holds lane ts p x a) :
    Gives lane ts p (absolute p x).1 (absolute p x).2 (some (a.natAbs : Int)) :=
  un_gives lane ts p hg .absolute x 0 a _ hx rfl rfl rfl

/-- `exact_record_lookup`: the row that the low bits of the index select. -/
def lookup (p : Prog) (index table : Nat) : Prog × Nat := step p .table index table 0

theorem lookup_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (index table : Nat) (a : Int)
    (t : Table) (hx : Holds lane ts p index a) (ht : p.failed = false → ts[table]? = some t) :
    Gives lane ts p (lookup p index table).1 (lookup p index table).2
      (some ((t.row (a.natAbs % 2 ^ 32 % 2 ^ t.indexBits) : Nat) : Int)) := by
  have s := step_gives lane ts p hg .table index table 0 rfl (fun f => (hx f).1) (fun _ e => by simp [usesRight] at e)
  refine gives_sub lane ts s fun f w h => ?_
  cases h
  have f' := (s.2.2 f).1
  have ra := (hx f').2
  rw [stepValue_reads _ _ _ _ _ _ _ rfl]
  unfold regAt at ra
  rw [List.getD_eq_getElem?_getD] at ra
  simp [ra, usesRight, opResult, ht f']

/-! ## Powers -/

/-- The value of a nonnegative register at a bit: 0 or 1. -/
theorem bit01 (E bit : Nat) : ((E / 2 ^ bit % 2 : Nat) : Int) = 0 ∨ ((E / 2 ^ bit % 2 : Nat) : Int) = 1 := by
  rcases Nat.mod_two_eq_zero_or_one (E / 2 ^ bit) with h | h <;> simp [h]

/-- The bits of a value from `bit` up: twice those from `bit + 1` up, and the bit at `bit`. -/
theorem div_split (E bit : Nat) : E / 2 ^ bit = 2 * (E / 2 ^ (bit + 1)) + E / 2 ^ bit % 2 := by
  rw [Nat.pow_succ, ← Nat.div_div_eq_div_mul]
  exact (Nat.div_add_mod _ 2).symm

/-- The loop of `exact_record_power`, from the bit `bit` down. -/
def powerFrom (p : Prog) (base e one top power : Nat) : Nat → Prog × Nat
  | 0 => (p, power)
  | bit + 1 =>
    let sq := if bit + 1 < top then step p .product power power 0 else (p, power)
    let st := bitOf sq.1 e bit
    let se := select st.1 st.2 base one
    let pr := step se.1 .product sq.2 se.2 0
    powerFrom pr.1 base e one top pr.2 bit

/-- `exact_record_power`: square and multiply over the bits of the exponent from the top. -/
def power (p : Prog) (base e bits : Nat) : Prog × Nat :=
  let o := constant p 1
  powerFrom o.1 base e o.2 bits o.2 bits

theorem powerFrom_gives (lane : Lane) (ts : List Table) (base e one top : Nat) (B : Int) (E : Nat)
    (hE : E < 2 ^ top) :
    ∀ (bit : Nat) (p : Prog) (pw : Nat), Good lane ts p → bit ≤ top → Holds lane ts p base B →
      Holds lane ts p e E → Holds lane ts p one 1 → Holds lane ts p pw (B ^ (E / 2 ^ bit)) →
      Gives lane ts p (powerFrom p base e one top pw bit).1 (powerFrom p base e one top pw bit).2 (some (B ^ E))
  | 0, p, pw, hg, _, _, _, _, hp => by
    simp only [powerFrom]
    have : E / 2 ^ 0 = E := by simp
    rw [this] at hp
    exact holds_gives lane ts hg hp
  | bit + 1, p, pw, hg, hb, hB, hE', h1, hp => by
    simp only [powerFrom]
    have ds := div_split E bit
    have t01 := bit01 E bit
    generalize hq : E / 2 ^ (bit + 1) = q at ds hp
    have sqG : ∃ P2 : Int, P2 = B ^ q * B ^ q ∧
        Gives lane ts p (if bit + 1 < top then step p .product pw pw 0 else (p, pw)).1
          (if bit + 1 < top then step p .product pw pw 0 else (p, pw)).2 (some P2) := by
      by_cases c : bit + 1 < top
      · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
        exact ⟨_, rfl, bin_gives lane ts p hg .product pw pw _ _ _ hp hp rfl rfl rfl⟩
      · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
        have q0 : q = 0 := by
          rw [← hq]
          exact Nat.div_eq_of_lt (Nat.lt_of_lt_of_le hE (Nat.pow_le_pow_right (by decide) (by omega)))
        subst q0
        exact ⟨1, by simp, holds_gives lane ts hg (by simpa using hp)⟩
    obtain ⟨P2, eP, sq⟩ := sqG
    generalize (if bit + 1 < top then step p .product pw pw 0 else (p, pw)) = s at sq ⊢
    have st := bitOf_gives lane ts _ sq.1 e bit E (holds_after lane ts hE' sq)
    rw [bit_nat] at st
    generalize E / 2 ^ bit % 2 = t at ds t01 st
    have se := select_gives lane ts _ st.1 _ base one _ B 1 (gives_holds lane ts st) (by omega)
      (holds_after lane ts (holds_after lane ts hB sq) st) (holds_after lane ts (holds_after lane ts h1 sq) st)
    have pr := bin_gives lane ts _ se.1 .product _ _ _ _ (P2 * (if (t : Int) = 1 then B else 1))
      (holds_after lane ts (holds_after lane ts (gives_holds lane ts sq) st) se) (gives_holds lane ts se) rfl rfl rfl
    have rest := powerFrom_gives lane ts base e one top B E hE bit _ _ pr.1 (by omega)
      (holds_after lane ts (holds_after lane ts (holds_after lane ts (holds_after lane ts hB sq) st) se) pr)
      (holds_after lane ts (holds_after lane ts (holds_after lane ts (holds_after lane ts hE' sq) st) se) pr)
      (holds_after lane ts (holds_after lane ts (holds_after lane ts (holds_after lane ts h1 sq) st) se) pr)
      (holds_value lane ts (gives_holds lane ts pr) (by
        rw [ds, eP]
        have t' : t = 0 ∨ t = 1 := by omega
        rcases t' with h | h <;> subst h
        · simp [Nat.two_mul, Int.pow_add]
        · simp [Nat.two_mul, Int.pow_add, Int.pow_succ]))
    exact gives_trans lane ts sq (gives_trans lane ts st (gives_trans lane ts se (gives_trans lane ts pr rest)))

theorem power_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (base e bits : Nat)
    (B : Int) (E : Nat) (hB : Holds lane ts p base B) (hE : Holds lane ts p e E) (hlt : E < 2 ^ bits) :
    Gives lane ts p (power p base e bits).1 (power p base e bits).2 (some (B ^ E)) := by
  have o := constant_gives lane ts p hg 1 (by decide)
  have one := gives_holds lane ts o
  exact gives_trans lane ts o (powerFrom_gives lane ts base e (constant p 1).2 bits B E hlt bits _ _ o.1
    (Nat.le_refl _) (holds_after lane ts hB o) (holds_after lane ts hE o) one
    (holds_value lane ts one (by rw [Nat.div_eq_of_lt hlt, Int.pow_zero]; rfl)))

/-- The loop of `exact_record_two_to`, from the bit `j` up: a product with `2^(2^j)` where the bit is 1. -/
def twoFrom (p : Prog) (e one power j : Nat) : Nat → Prog × Nat
  | 0 => (p, power)
  | k + 1 =>
    let st := bitOf p e j
    let pt := powerTwo st.1 (2 ^ j % 2 ^ 32)
    let se := select pt.1 st.2 pt.2 one
    let pr := if j = 0 then se else step se.1 .product power se.2 0
    twoFrom pr.1 e one pr.2 (j + 1) k

/-- `exact_record_two_to`: `2^exponent` as the product over its bits. More than 32 bits fails the program. -/
def twoTo (p : Prog) (e bits : Nat) : Prog × Nat :=
  if 32 < bits then refused p else
  let o := constant p 1
  twoFrom o.1 e o.2 o.2 0 bits

theorem twoFrom_gives (lane : Lane) (ts : List Table) (e one : Nat) (E : Nat) :
    ∀ (k j : Nat) (p : Prog) (pw : Nat), Good lane ts p → j + k ≤ 32 → Holds lane ts p e E →
      Holds lane ts p one 1 → Holds lane ts p pw (2 ^ (E % 2 ^ j)) →
      Gives lane ts p (twoFrom p e one pw j k).1 (twoFrom p e one pw j k).2 (some (2 ^ (E % 2 ^ (j + k))))
  | 0, j, p, pw, hg, _, _, _, hp => by
    simp only [twoFrom, Nat.add_zero]
    exact holds_gives lane ts hg hp
  | k + 1, j, p, pw, hg, hk, hE, h1, hp => by
    simp only [twoFrom]
    have st := bitOf_gives lane ts p hg e j E hE
    rw [bit_nat] at st
    have t01 := bit01 E j
    have m : 2 ^ j % 2 ^ 32 = 2 ^ j := Nat.mod_eq_of_lt (Nat.pow_lt_pow_right (by decide) (by omega))
    rw [m]
    have pt := powerTwo_gives lane ts _ st.1 (2 ^ j)
    have se := select_gives lane ts _ pt.1 _ _ one _ (2 ^ 2 ^ j) 1 (holds_after lane ts (gives_holds lane ts st) pt)
      t01 (gives_holds lane ts pt) (holds_after lane ts (holds_after lane ts h1 st) pt)
    have ms := Nat.mod_pow_succ (x := E) (b := 2) (k := j)
    generalize E / 2 ^ j % 2 = t at t01 se ms
    generalize select (powerTwo (bitOf p e j).1 (2 ^ j)).1 (bitOf p e j).2 (powerTwo (bitOf p e j).1 (2 ^ j)).2 one = S
      at se ⊢
    have pr : Gives lane ts S.1 (if j = 0 then S else step S.1 .product pw S.2 0).1
        (if j = 0 then S else step S.1 .product pw S.2 0).2 (some (2 ^ (E % 2 ^ (j + 1)))) := by
      by_cases j0 : j = 0
      · subst j0
        rw [ite_eq_left_of_eq_true _ _ (eq_true rfl)]
        refine holds_gives lane ts se.1 (holds_value lane ts (gives_holds lane ts se) ?_)
        have em : E % 2 ^ (0 + 1) = t := by simp at ms; omega
        rw [em]
        have t' : t = 0 ∨ t = 1 := by omega
        rcases t' with h | h <;> subst h <;> simp
      · rw [ite_eq_right_of_eq_false _ _ (eq_false j0)]
        refine gives_value lane ts (bin_gives lane ts _ se.1 .product pw _ _ _ _
          (holds_after lane ts (holds_after lane ts (holds_after lane ts hp st) pt) se) (gives_holds lane ts se)
          rfl rfl rfl) fun _ => ?_
        rw [ms, Int.pow_add]
        have t' : t = 0 ∨ t = 1 := by omega
        rcases t' with h | h <;> subst h <;> simp
    have rest := twoFrom_gives lane ts e one E k (j + 1) _ _ pr.1 (by omega)
      (holds_after lane ts (holds_after lane ts (holds_after lane ts (holds_after lane ts hE st) pt) se) pr)
      (holds_after lane ts (holds_after lane ts (holds_after lane ts (holds_after lane ts h1 st) pt) se) pr)
      (gives_holds lane ts pr)
    rw [show j + (k + 1) = j + 1 + k by omega]
    exact gives_trans lane ts st (gives_trans lane ts pt (gives_trans lane ts se (gives_trans lane ts pr rest)))

theorem twoTo_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (e bits : Nat) (E : Nat)
    (hE : Holds lane ts p e E) (hlt : E < 2 ^ bits) :
    Gives lane ts p (twoTo p e bits).1 (twoTo p e bits).2 (some (2 ^ E)) := by
  unfold twoTo
  by_cases wide : 32 < bits
  · rw [ite_eq_left_of_eq_true _ _ (eq_true wide)]
    exact refused_gives lane ts p _
  rw [ite_eq_right_of_eq_false _ _ (eq_false wide)]
  have hb : bits ≤ 32 := by omega
  dsimp only
  have o := constant_gives lane ts p hg 1 (by decide)
  have one := gives_holds lane ts o
  have g := twoFrom_gives lane ts e (constant p 1).2 E bits 0 _ _ o.1 (by omega) (holds_after lane ts hE o) one
    (holds_value lane ts one (by rw [Nat.mod_one]; rfl))
  rw [Nat.zero_add, Nat.mod_eq_of_lt hlt] at g
  exact gives_trans lane ts o g

/-! ## Fields and tables -/

/-- `exact_record_field_at`: a field of `bits` at `offset`. A pool that does not meet the room fails the
program. -/
def fieldAt (p : Prog) (bits offset : Nat) : Prog × Nat :=
  if p.failed = false ∧ p.fieldPool p.fieldBits.length = true then
    ({p with fieldBits := p.fieldBits ++ [bits], fieldOffset := p.fieldOffset ++ [offset]}, p.fieldBits.length)
  else ({p with failed := true}, 0)

/-- `exact_record_field`: a field at the shared record's next bit, which moves past it. -/
def field (p : Prog) (bits : Nat) : Prog × Nat :=
  let f := fieldAt p bits p.shared
  ({f.1 with shared := f.1.shared + (if f.1.failed = false then bits else 0)}, f.2)

/-- `exact_record_member_field`. -/
def memberField (p : Prog) (bits offset : Nat) : Prog × Nat := fieldAt p bits offset

/-- `exact_record_table`: a table, whose number is its place. -/
def table (p : Prog) (t : Table) : Prog × Nat :=
  if p.failed = false ∧ p.tablePool p.tables.length = true then
    ({p with tables := p.tables ++ [t]}, p.tables.length)
  else ({p with failed := true}, 0)

/-- A call that keeps the steps and the known values keeps the invariant and each register. -/
def Keeps (p q : Prog) : Prop :=
  q.steps = p.steps ∧ q.known = p.known ∧ (q.failed = false → p.failed = false)

theorem keeps_good (lane : Lane) (ts : List Table) {p q : Prog} (h : Keeps p q) (hg : Good lane ts p) :
    Good lane ts q := fun f => by
  rw [h.1, h.2.1]
  exact hg (h.2.2 f)

theorem keeps_holds (lane : Lane) (ts : List Table) {p q : Prog} {x : Nat} {a : Int} (h : Keeps p q)
    (hx : Holds lane ts p x a) : Holds lane ts q x a := fun f => by
  rw [h.1]
  exact hx (h.2.2 f)

theorem fieldAt_spec (p : Prog) (bits offset : Nat) :
    Keeps p (fieldAt p bits offset).1 ∧ ((fieldAt p bits offset).1.failed = false →
      (fieldAt p bits offset).2 = p.fieldBits.length ∧ (fieldAt p bits offset).1.fieldBits = p.fieldBits ++ [bits] ∧
      (fieldAt p bits offset).1.fieldOffset = p.fieldOffset ++ [offset] ∧
      (fieldAt p bits offset).1.shared = p.shared) := by
  unfold fieldAt
  by_cases c : p.failed = false ∧ p.fieldPool p.fieldBits.length = true
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
    exact ⟨⟨rfl, rfl, fun _ => c.1⟩, fun _ => ⟨rfl, rfl, rfl, rfl⟩⟩
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
    exact ⟨⟨rfl, rfl, fun f => by simp at f⟩, fun f => by simp at f⟩

theorem field_spec (p : Prog) (bits : Nat) :
    Keeps p (field p bits).1 ∧ ((field p bits).1.failed = false →
      (field p bits).2 = p.fieldBits.length ∧ (field p bits).1.fieldBits = p.fieldBits ++ [bits] ∧
      (field p bits).1.fieldOffset = p.fieldOffset ++ [p.shared] ∧ (field p bits).1.shared = p.shared + bits) := by
  obtain ⟨⟨k1, k2, k3⟩, h⟩ := fieldAt_spec p bits p.shared
  refine ⟨⟨k1, k2, k3⟩, fun f => ?_⟩
  simp only [field] at f ⊢
  obtain ⟨e1, e2, e3, e4⟩ := h f
  exact ⟨e1, e2, e3, by rw [e4, ite_eq_left_of_eq_true _ _ (eq_true f)]⟩

theorem table_spec (p : Prog) (t : Table) :
    Keeps p (table p t).1 ∧ ((table p t).1.failed = false →
      (table p t).2 = p.tables.length ∧ (table p t).1.tables = p.tables ++ [t]) := by
  unfold table
  by_cases c : p.failed = false ∧ p.tablePool p.tables.length = true
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
    exact ⟨⟨rfl, rfl, fun _ => c.1⟩, fun _ => ⟨rfl, rfl⟩⟩
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
    exact ⟨⟨rfl, rfl, fun f => by simp at f⟩, fun f => by simp at f⟩

/-! ## Widths and room -/

/-- The loop of `exact_record_bits_of`. -/
def bitsFrom (v : Nat) : Nat → Nat → Nat
  | b, 0 => b
  | b, f + 1 => if b < 64 ∧ v >>> b ≠ 0 then bitsFrom v (b + 1) f else b

/-- `exact_record_bits_of`: the bits of a value, 0 for 0. -/
def bitsOf (v : Nat) : Nat := bitsFrom v 0 64

theorem bitsFrom_spec (v : Nat) (hv : v < 2 ^ 64) :
    ∀ f b, b + f = 64 → (0 < b → 2 ^ (b - 1) ≤ v) →
      v < 2 ^ bitsFrom v b f ∧ (0 < bitsFrom v b f → 2 ^ (bitsFrom v b f - 1) ≤ v) ∧ bitsFrom v b f ≤ 64
  | 0, b, hf, hb => by
    simp only [bitsFrom]
    have b64 : b = 64 := by omega
    subst b64
    exact ⟨hv, hb, Nat.le_refl _⟩
  | f + 1, b, hf, hb => by
    simp only [bitsFrom]
    rw [Nat.shiftRight_eq_div_pow]
    by_cases c : b < 64 ∧ v / 2 ^ b ≠ 0
    · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
      refine bitsFrom_spec v hv f (b + 1) (by omega) fun _ => ?_
      have := (Nat.le_div_iff_mul_le (Nat.pow_pos (by decide))).mp (Nat.pos_of_ne_zero c.2)
      simpa using this
    · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
      refine ⟨?_, hb, by omega⟩
      by_cases b64 : b < 64
      · have z : v / 2 ^ b = 0 := by omega
        have := (Nat.div_lt_iff_lt_mul (Nat.pow_pos (by decide))).mp (show v / 2 ^ b < 1 by omega)
        simpa using this
      · exact Nat.lt_of_lt_of_le hv (Nat.pow_le_pow_right (by decide) (by omega))

theorem bitsOf_spec (v : Nat) (hv : v < 2 ^ 64) :
    v < 2 ^ bitsOf v ∧ (0 < bitsOf v → 2 ^ (bitsOf v - 1) ≤ v) ∧ bitsOf v ≤ 64 :=
  bitsFrom_spec v hv 64 0 rfl (fun h => absurd h (Nat.lt_irrefl 0))

/-- The loop of `exact_record_room`: twice the room each time, until it holds `needed`. -/
def roomFrom (needed : Nat) : Nat → Nat → Nat
  | g, 0 => g
  | g, f + 1 => if g < needed then roomFrom needed (g * 2) f else g

/-- `exact_record_room`: from 16, or from the room so far. -/
def roomOf (room needed : Nat) : Nat := roomFrom needed (if room = 0 then 16 else room) needed

theorem roomFrom_spec (needed : Nat) :
    ∀ f g, 1 ≤ g → needed ≤ g * 2 ^ f →
      needed ≤ roomFrom needed g f ∧ ∃ k, roomFrom needed g f = g * 2 ^ k
  | 0, g, _, h => by simp only [roomFrom]; exact ⟨by simpa using h, 0, by simp⟩
  | f + 1, g, g1, h => by
    simp only [roomFrom]
    by_cases c : g < needed
    · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
      obtain ⟨r1, k, r2⟩ := roomFrom_spec needed f (g * 2) (by omega) (by rw [Nat.pow_succ] at h; grind)
      exact ⟨r1, k + 1, by rw [r2, Nat.pow_succ]; grind⟩
    · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
      exact ⟨by omega, 0, by simp⟩

/-- `exact_record_room` gives room for `needed`, at the start room times a power of two. -/
theorem roomOf_spec (room needed : Nat) :
    needed ≤ roomOf room needed ∧ ∃ k, roomOf room needed = (if room = 0 then 16 else room) * 2 ^ k := by
  have g1 : 1 ≤ (if room = 0 then 16 else room) := by split <;> omega
  have lt := Nat.lt_two_pow_self (n := needed)
  have : needed ≤ (if room = 0 then 16 else room) * 2 ^ needed :=
    Nat.le_trans (Nat.le_of_lt lt) (by simpa using Nat.mul_le_mul_right (2 ^ needed) g1)
  exact roomFrom_spec needed needed _ g1 this

/-! ## The rows of the nibble table -/

/-- The value of little-endian limbs of 32 bits. -/
def limbValue : List Nat → Nat
  | [] => 0
  | l :: rest => l + 2 ^ 32 * limbValue rest

/-- Each limb is below `2^32`. -/
def AllSmall (limbs : List Nat) : Prop := ∀ x ∈ limbs, x < 2 ^ 32

theorem limbValue_append : ∀ (xs ys : List Nat),
    limbValue (xs ++ ys) = limbValue xs + 2 ^ (32 * xs.length) * limbValue ys
  | [], ys => by simp [limbValue]
  | x :: xs, ys => by
    rw [List.cons_append, limbValue, limbValue, limbValue_append xs ys, List.length_cons,
      show 32 * (xs.length + 1) = 32 * xs.length + 32 by omega, Nat.pow_add, Nat.mul_add, Nat.add_assoc,
      Nat.mul_comm (2 ^ (32 * xs.length)) (2 ^ 32), Nat.mul_assoc]

theorem limbValue_lt : ∀ (xs : List Nat), AllSmall xs → limbValue xs < 2 ^ (32 * xs.length)
  | [], _ => by simp [limbValue]
  | x :: xs, h => by
    have hx := h x List.mem_cons_self
    have r := limbValue_lt xs fun y m => h y (List.mem_cons_of_mem x m)
    rw [limbValue, List.length_cons, show 32 * (xs.length + 1) = 32 * xs.length + 32 by omega, Nat.pow_add,
      Nat.mul_comm]
    have key : 2 ^ 32 * limbValue xs + 2 ^ 32 ≤ 2 ^ 32 * 2 ^ (32 * xs.length) := by
      rw [← Nat.mul_succ]
      exact Nat.mul_le_mul_left _ r
    generalize 2 ^ 32 * limbValue xs = M at key ⊢
    generalize 2 ^ 32 * 2 ^ (32 * xs.length) = Q at key ⊢
    omega

theorem limbValue_zeros : ∀ k, limbValue (List.replicate k 0) = 0
  | 0 => rfl
  | k + 1 => by simp [List.replicate_succ, limbValue, limbValue_zeros k]

/-- One row of `exact_record_limbs_times`: each limb of the value times the part, added into the product with a
carry. The carry goes into the limb past the value. -/
def rowAdd : List Nat → Nat → List Nat → Nat → List Nat
  | [], _, acc, carry =>
    match acc with
    | [] => []
    | _ :: rest => carry :: rest
  | v :: vs, d, acc, carry =>
    (v * d + acc.headD 0 + carry) % 2 ^ 32 :: rowAdd vs d acc.tail ((v * d + acc.headD 0 + carry) / 2 ^ 32)

theorem rowAdd_spec : ∀ (V : List Nat) (d : Nat) (acc : List Nat) (c : Nat), V.length < acc.length →
    acc.getD V.length 0 = 0 →
    limbValue (rowAdd V d acc c) = limbValue acc + limbValue V * d + c ∧ (rowAdd V d acc c).length = acc.length ∧
      (rowAdd V d acc c).drop (V.length + 1) = acc.drop (V.length + 1)
  | [], d, acc, c, hl, hz => by
    match acc, hl, hz with
    | a :: rest, _, hz =>
      simp at hz
      subst hz
      simp [rowAdd, limbValue]
      omega
  | v :: vs, d, acc, c, hl, hz => by
    match acc, hl, hz with
    | a :: rest, hl, hz =>
      simp only [List.length_cons] at hl
      simp only [List.length_cons, List.getD_cons_succ] at hz
      obtain ⟨r1, r2, r3⟩ := rowAdd_spec vs d rest ((v * d + a + c) / 2 ^ 32) (by omega) hz
      refine ⟨?_, by simp [rowAdd, r2], by simp [rowAdd, r3]⟩
      simp only [rowAdd, List.headD_cons, List.tail_cons, limbValue, r1]
      have := Nat.mod_add_div (v * d + a + c) (2 ^ 32)
      generalize ht : v * d + a + c = t at this ⊢
      generalize (2 : Nat) ^ 32 = B at this ⊢
      grind

theorem rowAdd_small : ∀ (V : List Nat) (d : Nat) (acc : List Nat) (c : Nat), AllSmall V → AllSmall acc →
    d < 2 ^ 32 → c < 2 ^ 32 → AllSmall (rowAdd V d acc c)
  | [], d, acc, c, _, ha, _, hc => by
    match acc, ha with
    | [], _ => simp [rowAdd, AllSmall]
    | a :: rest, ha =>
      simp only [rowAdd]
      intro x m
      rcases List.mem_cons.mp m with e | e
      · omega
      · exact ha x (List.mem_cons_of_mem a e)
  | v :: vs, d, acc, c, hv, ha, hd, hc => by
    simp only [rowAdd]
    have v1 := hv v List.mem_cons_self
    have a1 : acc.headD 0 < 2 ^ 32 := by
      cases acc with
      | nil => simp
      | cons a rest => exact ha a List.mem_cons_self
    have tot : (v * d + acc.headD 0 + c) / 2 ^ 32 < 2 ^ 32 := by
      have : v * d ≤ (2 ^ 32 - 1) * (2 ^ 32 - 1) := Nat.mul_le_mul (by omega) (by omega)
      omega
    intro x m
    rcases List.mem_cons.mp m with e | e
    · rw [e]
      exact Nat.mod_lt _ (by decide)
    · refine rowAdd_small vs d acc.tail _ (fun y my => hv y (List.mem_cons_of_mem v my)) (fun y my => ?_) hd tot x e
      cases acc with
      | nil => simp at my
      | cons a rest => exact ha y (List.mem_cons_of_mem a my)

/-- `exact_record_limbs_times`: the value times a factor below `2^64` over its limbs, by one row for each limb of
the factor. The flag is 1 where the product passes the limbs. -/
def limbsTimes (value : List Nat) (factor : Nat) : List Nat × Bool :=
  let n := value.length
  let p1 := rowAdd value (factor % 2 ^ 32) (List.replicate (n + 2) 0) 0
  let p2 := p1.take 1 ++ rowAdd value (factor / 2 ^ 32) (p1.drop 1) 0
  (p2.take n, p2.getD n 0 != 0 || p2.getD (n + 1) 0 != 0)

theorem limbsTimes_spec (V : List Nat) (factor : Nat) (hv : AllSmall V) (hf : factor < 2 ^ 64) :
    (limbsTimes V factor).1.length = V.length ∧ AllSmall (limbsTimes V factor).1 ∧
      limbValue (limbsTimes V factor).1 = limbValue V * factor % 2 ^ (32 * V.length) ∧
      ((limbsTimes V factor).2 = true ↔ 2 ^ (32 * V.length) ≤ limbValue V * factor) := by
  dsimp only [limbsTimes]
  have z0 : AllSmall (List.replicate (V.length + 2) 0) := fun x m => by
    rw [(List.mem_replicate.mp m).2]
    decide
  obtain ⟨a1, a2, a3⟩ := rowAdd_spec V (factor % 2 ^ 32) (List.replicate (V.length + 2) 0) 0 (by simp)
    (by simp)
  have s1 := rowAdd_small V (factor % 2 ^ 32) _ 0 hv z0 (Nat.mod_lt _ (by decide)) (by decide)
  generalize rowAdd V (factor % 2 ^ 32) (List.replicate (V.length + 2) 0) 0 = p1 at a1 a2 a3 s1
  rw [limbValue_zeros, Nat.zero_add, Nat.add_zero] at a1
  have d1 : factor / 2 ^ 32 < 2 ^ 32 := by omega
  have top : (p1.drop 1).getD V.length 0 = 0 := by
    have e : (p1.drop 1).getD V.length 0 = (p1.drop (V.length + 1)).getD 0 0 := by
      simp [List.getD_eq_getElem?_getD, List.getElem?_drop, Nat.add_comm]
    rw [e, a3]
    simp
  have dl : V.length < (p1.drop 1).length := by simp [a2]
  obtain ⟨b1, b2, _⟩ := rowAdd_spec V (factor / 2 ^ 32) (p1.drop 1) 0 dl top
  have sd : AllSmall (p1.drop 1) := fun x m => s1 x (List.mem_of_mem_drop m)
  have s2 := rowAdd_small V (factor / 2 ^ 32) _ 0 hv sd d1 (by decide)
  have st : AllSmall (p1.take 1) := fun x m => s1 x (List.mem_of_mem_take m)
  have tl : (p1.take 1).length = 1 := by simp [a2]
  have whole : limbValue (p1.take 1 ++ rowAdd V (factor / 2 ^ 32) (p1.drop 1) 0) = limbValue V * factor := by
    rw [limbValue_append, b1, tl]
    have sp := limbValue_append (p1.take 1) (p1.drop 1)
    rw [List.take_append_drop, tl] at sp
    have fs := Nat.mod_add_div factor (2 ^ 32)
    rw [Nat.add_zero, Nat.mul_add, ← Nat.add_assoc, ← sp, a1]
    calc limbValue V * (factor % 2 ^ 32) + 0 + 2 ^ (32 * 1) * (limbValue V * (factor / 2 ^ 32))
        = limbValue V * (factor % 2 ^ 32 + 2 ^ 32 * (factor / 2 ^ 32)) := by grind
      _ = limbValue V * factor := by rw [fs]
  have small2 : AllSmall (p1.take 1 ++ rowAdd V (factor / 2 ^ 32) (p1.drop 1) 0) := fun x m => by
    rcases List.mem_append.mp m with e | e
    · exact st x e
    · exact s2 x e
  have len2 : (p1.take 1 ++ rowAdd V (factor / 2 ^ 32) (p1.drop 1) 0).length = V.length + 2 := by
    rw [List.length_append, b2, List.length_take, List.length_drop, a2, List.length_replicate]
    omega
  generalize p1.take 1 ++ rowAdd V (factor / 2 ^ 32) (p1.drop 1) 0 = p2 at whole small2 len2
  have split := limbValue_append (p2.take V.length) (p2.drop V.length)
  rw [List.take_append_drop] at split
  have tlen : (p2.take V.length).length = V.length := by simp [len2]
  rw [tlen] at split
  have tsm : AllSmall (p2.take V.length) := fun x m => small2 x (List.mem_of_mem_take m)
  have tlt := limbValue_lt _ tsm
  rw [tlen] at tlt
  have dr : p2.drop V.length = [p2.getD V.length 0, p2.getD (V.length + 1) 0] := by
    apply List.ext_getElem (by simp [len2])
    intro i h1 h2
    simp only [List.length_cons, List.length_nil] at h2
    rw [List.getElem_drop]
    rcases (by omega : i = 0 ∨ i = 1) with e | e <;> subst e
    · simp [List.getD_eq_getElem?_getD, List.getElem?_eq_getElem (show V.length < p2.length by omega)]
    · simp [List.getD_eq_getElem?_getD, List.getElem?_eq_getElem (show V.length + 1 < p2.length by omega)]
  rw [dr] at split
  simp only [limbValue] at split
  refine ⟨tlen, tsm, ?_, ?_⟩
  · rw [← whole, split]
    rw [Nat.add_mul_mod_self_left, Nat.mod_eq_of_lt tlt]
  · rw [← whole, split]
    constructor
    · intro h
      have : p2.getD V.length 0 ≠ 0 ∨ p2.getD (V.length + 1) 0 ≠ 0 := by simpa using h
      have : 1 ≤ p2.getD V.length 0 + 2 ^ 32 * (p2.getD (V.length + 1) 0 + 2 ^ 32 * 0) := by omega
      have := Nat.mul_le_mul_left (2 ^ (32 * V.length)) this
      omega
    · intro h
      apply Classical.byContradiction
      intro c
      have : p2.getD V.length 0 = 0 ∧ p2.getD (V.length + 1) 0 = 0 := by simpa using c
      rw [this.1, this.2] at h
      omega

/-- `(bits_of(base) 15) / 32 + 1`: the limbs of a row, enough for `base^15`. -/
def boundLimbs (base : Nat) : Nat := bitsOf base * 15 / 32 + 1

theorem boundLimbs_fit (base : Nat) (hb : base < 2 ^ 64) : ∀ v, v ≤ 15 → base ^ v < 2 ^ (32 * boundLimbs base) := by
  intro v hv
  obtain ⟨lt, _, _⟩ := bitsOf_spec base hb
  have e15 : (2 ^ bitsOf base) ^ 15 ≤ 2 ^ (32 * boundLimbs base) := by
    rw [← Nat.pow_mul]
    exact Nat.pow_le_pow_right (by decide) (by unfold boundLimbs; omega)
  by_cases z : base = 0
  · subst z
    have : 0 ^ v ≤ 1 := by cases v <;> simp
    have : 1 ≤ 2 ^ (32 * boundLimbs 0) := Nat.one_le_two_pow
    have : 2 ^ (32 * boundLimbs 0) ≠ 1 := by
      have := Nat.pow_le_pow_right (n := 2) (by decide) (show 1 ≤ 32 * boundLimbs 0 by unfold boundLimbs; omega)
      omega
    omega
  · calc base ^ v ≤ base ^ 15 := Nat.pow_le_pow_right (by omega) hv
      _ < (2 ^ bitsOf base) ^ 15 := Nat.pow_lt_pow_left lt (by decide)
      _ ≤ _ := e15

/-- The rows of `exact_record_power_of`: row 0 is 1, and each later row is the row before it times the base. The
flag is 1 where a row passed its limbs. -/
def rowAt (base n : Nat) : Nat → List Nat × Bool
  | 0 => (1 :: List.replicate (n - 1) 0, false)
  | v + 1 =>
    let r := rowAt base n v
    let t := limbsTimes r.1 base
    (t.1, r.2 || t.2)

theorem rowAt_spec (base n : Nat) (hn : 1 ≤ n) (hb : base < 2 ^ 64) (hfit : ∀ v, v ≤ 15 → base ^ v < 2 ^ (32 * n)) :
    ∀ v, v ≤ 15 → (rowAt base n v).1.length = n ∧ AllSmall (rowAt base n v).1 ∧
      limbValue (rowAt base n v).1 = base ^ v ∧ (rowAt base n v).2 = false
  | 0, _ => by
    refine ⟨by simp [rowAt]; omega, fun x m => ?_, by simp [rowAt, limbValue, limbValue_zeros], rfl⟩
    simp only [rowAt, List.mem_cons, List.mem_replicate] at m
    omega
  | v + 1, hv => by
    obtain ⟨l1, s1, v1, f1⟩ := rowAt_spec base n hn hb hfit v (by omega)
    obtain ⟨t1, t2, t3, t4⟩ := limbsTimes_spec (rowAt base n v).1 base s1 hb
    rw [l1, v1, ← Nat.pow_succ, Nat.mod_eq_of_lt (hfit (v + 1) hv)] at t3
    rw [l1] at t1 t4
    refine ⟨t1, t2, t3, ?_⟩
    simp only [rowAt, f1, Bool.false_or]
    cases h : (limbsTimes (rowAt base n v).1 base).2
    · rfl
    · have h1 := t4.mp h
      simp only [v1] at h1
      have h2 := hfit (v + 1) hv
      rw [Nat.pow_succ] at h2
      omega

/-- The scan of a row from its top limb: the bits up to its first limb that is not 0. -/
def scanTop (row : List Nat) : Nat → Option Nat
  | 0 => none
  | k + 1 => if row.getD k 0 ≠ 0 then some (k * 32 + bitsOf (row.getD k 0)) else scanTop row k

theorem take_succ_value (row : List Nat) (k : Nat) (hk : k < row.length) :
    limbValue (row.take (k + 1)) = limbValue (row.take k) + 2 ^ (32 * k) * row.getD k 0 := by
  rw [List.take_add_one, List.getElem?_eq_getElem hk, limbValue_append]
  simp [List.length_take, Nat.min_eq_left (Nat.le_of_lt hk), limbValue, List.getD_eq_getElem?_getD,
    List.getElem?_eq_getElem hk]

theorem scanTop_spec (row : List Nat) (hs : AllSmall row) :
    ∀ k, k ≤ row.length → match scanTop row k with
      | none => limbValue (row.take k) = 0
      | some w => limbValue (row.take k) < 2 ^ w
  | 0, _ => by simp [scanTop, limbValue]
  | k + 1, hk => by
    have ts := take_succ_value row k (by omega)
    simp only [scanTop]
    by_cases c : row.getD k 0 ≠ 0
    · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
      simp only
      have small : row.getD k 0 < 2 ^ 32 := by
        rw [List.getD_eq_getElem?_getD, List.getElem?_eq_getElem (by omega)]
        exact hs _ (List.getElem_mem _)
      obtain ⟨lt, _, _⟩ := bitsOf_spec (row.getD k 0) (by omega)
      have below := limbValue_lt (row.take k) fun x m => hs x (List.mem_of_mem_take m)
      rw [List.length_take, Nat.min_eq_left (by omega)] at below
      rw [ts, Nat.pow_add, Nat.mul_comm k 32]
      have : 2 ^ (32 * k) * row.getD k 0 + 2 ^ (32 * k) ≤ 2 ^ (32 * k) * 2 ^ bitsOf (row.getD k 0) := by
        rw [← Nat.mul_succ]
        exact Nat.mul_le_mul_left _ lt
      generalize 2 ^ (32 * k) * row.getD k 0 = M at this ⊢
      generalize 2 ^ (32 * k) * 2 ^ bitsOf (row.getD k 0) = Q at this ⊢
      omega
    · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
      have z : row.getD k 0 = 0 := by omega
      have r := scanTop_spec row hs k (by omega)
      rw [ts, z, Nat.mul_zero, Nat.add_zero]
      exact r

/-- The width of the rows: 1 at least, and the widest scan. -/
def outBits (rows : List (List Nat)) (n : Nat) : Nat :=
  rows.foldl (fun acc r => match scanTop r n with
    | some w => if w > acc then w else acc
    | none => acc) 1

theorem outBits_from (n : Nat) : ∀ (rows : List (List Nat)) (acc : Nat),
    (∀ r ∈ rows, r.length = n ∧ AllSmall r) →
    acc ≤ rows.foldl (fun acc r => match scanTop r n with
      | some w => if w > acc then w else acc
      | none => acc) acc ∧
    ∀ r ∈ rows, limbValue r < 2 ^ rows.foldl (fun acc r => match scanTop r n with
      | some w => if w > acc then w else acc
      | none => acc) acc
  | [], acc, _ => by simp
  | r :: rest, acc, h => by
    obtain ⟨rl, rs⟩ := h r List.mem_cons_self
    have sc := scanTop_spec r rs n (by omega)
    rw [← rl, List.take_length] at sc
    have nx : acc ≤ (match scanTop r n with | some w => if w > acc then w else acc | none => acc) := by
      split <;> (try split) <;> omega
    obtain ⟨i1, i2⟩ := outBits_from n rest _ fun x m => h x (List.mem_cons_of_mem r m)
    simp only [List.foldl_cons]
    refine ⟨Nat.le_trans nx i1, fun x m => ?_⟩
    rcases List.mem_cons.mp m with e | e
    · subst e
      rw [rl] at sc
      have : limbValue x < 2 ^ (match scanTop x n with | some w => if w > acc then w else acc | none => acc) := by
        split
        · next w hw =>
          rw [hw] at sc
          simp only at sc
          split
          · exact sc
          · exact Nat.lt_of_lt_of_le sc (Nat.pow_le_pow_right (by decide) (by omega))
        · next hw =>
          rw [hw] at sc
          simp only at sc
          rw [sc]
          exact Nat.pow_pos (by decide)
      exact Nat.lt_of_lt_of_le this (Nat.pow_le_pow_right (by decide) i1)
    · exact i2 x e

/-- A row below `2^(32 m)` keeps its value in its first `m` limbs. -/
theorem take_keeps (r : List Nat) (m : Nat) (h : limbValue r < 2 ^ (32 * m)) :
    limbValue (r.take m) = limbValue r := by
  by_cases c : r.length ≤ m
  · rw [List.take_of_length_le c]
  · have sp := limbValue_append (r.take m) (r.drop m)
    rw [List.take_append_drop, List.length_take, Nat.min_eq_left (by omega)] at sp
    have : limbValue (r.drop m) = 0 := by
      apply Classical.byContradiction
      intro nz
      have : 2 ^ (32 * m) ≤ 2 ^ (32 * m) * limbValue (r.drop m) := Nat.le_mul_of_pos_right _ (by omega)
      omega
    rw [sp, this]
    simp

/-- The 16 rows that the host arranges. -/
def hostRows (base : Nat) : List (List Nat) := (List.range 16).map fun v => (rowAt base (boundLimbs base) v).1

/-- The width of the table of `exact_record_power_of`. -/
def hostWidth (base : Nat) : Nat := outBits (hostRows base) (boundLimbs base)

/-- The table of `exact_record_power_of`: each row cut to `(out_bits + 31) / 32` limbs. -/
def hostTable (base : Nat) : Table :=
  ⟨4, fun i => limbValue (((hostRows base).getD i []).take ((hostWidth base + 31) / 32))⟩

/-- Row `v` of the table is `base^v`, and no row passes its limbs. -/
theorem hostTable_spec (base : Nat) (hb : base < 2 ^ 64) :
    (rowAt base (boundLimbs base) 15).2 = false ∧ ∀ i, i < 16 → (hostTable base).row i = base ^ i := by
  have fit := boundLimbs_fit base hb
  have rs := rowAt_spec base (boundLimbs base) (by unfold boundLimbs; omega) hb fit
  refine ⟨(rs 15 (by decide)).2.2.2, fun i hi => ?_⟩
  have all : ∀ r ∈ hostRows base, r.length = boundLimbs base ∧ AllSmall r := by
    intro r m
    simp only [hostRows, List.mem_map, List.mem_range] at m
    obtain ⟨v, hv, e⟩ := m
    rw [← e]
    exact ⟨(rs v (by omega)).1, (rs v (by omega)).2.1⟩
  have w := (outBits_from (boundLimbs base) (hostRows base) 1 all).2
  have ri : (hostRows base).getD i [] = (rowAt base (boundLimbs base) i).1 := by
    simp [hostRows, List.getD_eq_getElem?_getD, hi]
  have mem : (rowAt base (boundLimbs base) i).1 ∈ hostRows base := by
    simp only [hostRows, List.mem_map, List.mem_range]
    exact ⟨i, hi, rfl⟩
  have lt := w _ mem
  simp only [hostTable, ri]
  rw [take_keeps _ _ (Nat.lt_of_lt_of_le lt (Nat.pow_le_pow_right (by decide) (by
    unfold hostWidth outBits; omega)))]
  exact (rs i (by omega)).2.2.1

/-! ## The power of a constant base -/

/-- A call that keeps the steps, then a call that gives a register. -/
theorem keeps_gives (lane : Lane) (ts : List Table) {p q r : Prog} {x : Nat} {v : Option Int} (k : Keeps p q)
    (g : Gives lane ts q r x v) : Gives lane ts p r x v :=
  ⟨g.1, by rw [← k.1]; exact g.2.1, fun f => ⟨k.2.2 (g.2.2 f).1, (g.2.2 f).2⟩⟩

/-- `exact_record_power_of`'s squares: four of them raise a power to the 16th. -/
def squares (p : Prog) (power : Nat) : Nat → Prog × Nat
  | 0 => (p, power)
  | k + 1 =>
    let s := step p .product power power 0
    squares s.1 s.2 k

theorem squares_gives (lane : Lane) (ts : List Table) :
    ∀ (k : Nat) (p : Prog) (power : Nat) (P : Int), Good lane ts p → Holds lane ts p power P →
      Gives lane ts p (squares p power k).1 (squares p power k).2 (some (P ^ (2 ^ k)))
  | 0, p, power, P, hg, h => by
    simp only [squares, Nat.pow_zero, Int.pow_one]
    exact holds_gives lane ts hg h
  | k + 1, p, power, P, hg, h => by
    have s := bin_gives lane ts p hg .product power power P P (P * P) h h rfl rfl rfl
    have r := squares_gives lane ts k _ _ _ s.1 (gives_holds lane ts s)
    refine gives_value lane ts (gives_trans lane ts s r) fun _ => ?_
    rw [Nat.pow_succ, Nat.mul_comm, Int.pow_mul, show P ^ 2 = P * P by rw [Int.pow_succ, Int.pow_one]]

/-- The loop of `exact_record_power_of` over the nibbles of the exponent, from the top. -/
def nibbleLoop (p : Prog) (guarded tbl top power : Nat) : Nat → Prog × Nat
  | 0 => (p, power)
  | k + 1 =>
    let pl := powerTwo p (4 * k)
    let q := step pl.1 .quotient guarded pl.2 0
    let row := lookup q.1 q.2 tbl
    if k + 1 = top then nibbleLoop row.1 guarded tbl top row.2 k
    else
      let s := squares row.1 power 4
      let pr := step s.1 .product s.2 row.2 0
      nibbleLoop pr.1 guarded tbl top pr.2 k

/-- Below the top, the added power of 16 leaves each nibble of the exponent as it was. -/
theorem nibble_kept (E top k : Nat) (hk : k < top) : (E + 16 ^ top) / 16 ^ k % 16 = E / 16 ^ k % 16 := by
  have e : 16 ^ top = 16 ^ k * (16 * 16 ^ (top - k - 1)) := by
    rw [← Nat.pow_succ', ← Nat.pow_add]
    congr 1
    omega
  rw [e, Nat.add_mul_div_left _ _ (Nat.pow_pos (by decide)), Nat.add_mul_mod_self_left]

/-- The nibbles of the exponent from `k` up: sixteen times those from `k + 1` up, and the nibble at `k`. -/
theorem nibble_split (E k : Nat) : E / 16 ^ k = 16 * (E / 16 ^ (k + 1)) + E / 16 ^ k % 16 := by
  rw [Nat.pow_succ, ← Nat.div_div_eq_div_mul]
  exact (Nat.div_add_mod _ 16).symm

theorem nibbleLoop_gives (lane : Lane) (ts : List Table) (base : Nat) (E guarded tbl top : Nat) (T : Table)
    (hT : T.indexBits = 4) (hrow : ∀ i, i < 16 → T.row i = base ^ i) (hE : E < 16 ^ top) (htop : 0 < top) :
    ∀ (k : Nat) (p : Prog) (pw : Nat), Good lane ts p → k ≤ top → (p.failed = false → ts[tbl]? = some T) →
      Holds lane ts p guarded ((E + 16 ^ top : Nat) : Int) →
      (k < top → Holds lane ts p pw ((base : Int) ^ (E / 16 ^ k))) →
      Gives lane ts p (nibbleLoop p guarded tbl top pw k).1 (nibbleLoop p guarded tbl top pw k).2
        (some ((base : Int) ^ E))
  | 0, p, pw, hg, _, _, _, hp => by
    simp only [nibbleLoop]
    exact holds_gives lane ts hg (holds_value lane ts (hp htop) (by simp))
  | k + 1, p, pw, hg, hk, ht, hgd, hp => by
    simp only [nibbleLoop]
    have pl := powerTwo_gives lane ts p hg (4 * k)
    have hpl : (2 : Int) ^ (4 * k) = ((16 ^ k : Nat) : Int) := by
      rw [Int.pow_mul]
      push_cast
      rfl
    rw [hpl] at pl
    have ne : ((16 ^ k : Nat) : Int) ≠ 0 := by
      have := Nat.pow_pos (n := k) (show 0 < 16 by decide)
      omega
    have q := bin_gives lane ts _ pl.1 .quotient guarded _ _ _ (((E + 16 ^ top) / 16 ^ k : Nat) : Int)
      (holds_after lane ts hgd pl) (gives_holds lane ts pl) rfl rfl (by
        rw [opResult, ite_eq_right_of_eq_false _ _ (eq_false ne), Int.natCast_tdiv_eq_ediv]
        push_cast
        rfl)
    have row := lookup_gives lane ts _ q.1 _ tbl _ T (gives_holds lane ts q)
      (fun f => ht ((pl.2.2 (q.2.2 f).1).1))
    have digit : T.row ((((E + 16 ^ top) / 16 ^ k : Nat) : Int).natAbs % 2 ^ 32 % 2 ^ T.indexBits) =
        base ^ (E / 16 ^ k % 16) := by
      rw [Int.natAbs_natCast, hT, Nat.mod_mod_of_dvd _ (by decide : 2 ^ 4 ∣ 2 ^ 32), show (2 : Nat) ^ 4 = 16 from rfl,
        nibble_kept E top k (by omega)]
      exact hrow _ (Nat.mod_lt _ (by decide))
    rw [digit] at row
    by_cases c : k + 1 = top
    · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
      have small : E / 16 ^ k < 16 := by
        rw [Nat.div_lt_iff_lt_mul (Nat.pow_pos (by decide)), ← Nat.pow_succ', Nat.succ_eq_add_one, c]
        exact hE
      have rest := nibbleLoop_gives lane ts base E guarded tbl top T hT hrow hE htop k _ _ row.1 (by omega)
        (fun f => ht ((pl.2.2 ((q.2.2 (row.2.2 f).1).1)).1)) (holds_after lane ts (holds_after lane ts
          (holds_after lane ts hgd pl) q) row)
        (fun _ => holds_value lane ts (gives_holds lane ts row) (by rw [Nat.mod_eq_of_lt small]; simp))
      exact gives_trans lane ts pl (gives_trans lane ts q (gives_trans lane ts row rest))
    · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
      have hp' := holds_after lane ts (holds_after lane ts (holds_after lane ts (hp (by omega)) pl) q) row
      have s := squares_gives lane ts 4 _ _ _ row.1 hp'
      have pr := bin_gives lane ts _ s.1 .product _ _ _ _ ((base : Int) ^ (E / 16 ^ k))
        (gives_holds lane ts s) (holds_after lane ts (gives_holds lane ts row) s) rfl rfl (by
          simp only [opResult, Option.some.injEq]
          have ns := nibble_split E k
          generalize E / 16 ^ k % 16 = d at ns ⊢
          rw [ns, Int.pow_add, Nat.mul_comm 16, Int.pow_mul, show (2 : Nat) ^ 4 = 16 from rfl]
          push_cast
          rfl)
      have rest := nibbleLoop_gives lane ts base E guarded tbl top T hT hrow hE htop k _ _ pr.1 (by omega)
        (fun f => ht ((pl.2.2 ((q.2.2 ((row.2.2 ((s.2.2 (pr.2.2 f).1).1)).1)).1)).1))
        (holds_after lane ts (holds_after lane ts (holds_after lane ts (holds_after lane ts
          (holds_after lane ts hgd pl) q) row) s) pr)
        (fun _ => gives_holds lane ts pr)
      exact gives_trans lane ts pl (gives_trans lane ts q (gives_trans lane ts row (gives_trans lane ts s
        (gives_trans lane ts pr rest))))

/-- `exact_record_power_of`: `base^exponent` for a constant base. Where the program knows the exponent, it
squares. Else it writes a table of `base^v` for `v` below 16. Then it reads the nibbles of the exponent from the
top. The top nibble gives its row, and each later nibble gives four squares, then a product with its row. The flag
`met` holds where the pool meets the cells of the host. -/
def powerOf (p : Prog) (met : Bool) (base e bits : Nat) : Prog × Nat :=
  match knownAt p e with
  | some _ =>
    let c := constant p base
    power c.1 c.2 e bits
  | none =>
    if met = false then ({p with failed := true}, 0)
    else
      let p0 := if (rowAt base (boundLimbs base) 15).2 then {p with failed := true} else p
      let tb := table p0 (hostTable base)
      let pt := powerTwo tb.1 (4 * ((bits + 3) / 4))
      let g := step pt.1 .sum e pt.2 0
      let pw := nibbleLoop g.1 g.2 tb.2 ((bits + 3) / 4) 0 ((bits + 3) / 4)
      if (bits + 3) / 4 = 0 then constant pw.1 1 else pw

/-- `exact_record_power_of` gives `base^exponent`, where the lanes read the table at its number. -/
theorem powerOf_gives (lane : Lane) (ts : List Table) (p : Prog) (hg : Good lane ts p) (met : Bool)
    (base e bits E : Nat) (hb : base < 2 ^ 64) (he : Holds lane ts p e E) (hlt : E < 2 ^ bits)
    (ht : ts[p.tables.length]? = some (hostTable base)) :
    Gives lane ts p (powerOf p met base e bits).1 (powerOf p met base e bits).2 (some ((base : Int) ^ E)) := by
  unfold powerOf
  split
  · have c := constant_gives lane ts p hg base hb
    exact gives_trans lane ts c (power_gives lane ts _ c.1 _ e bits _ E (gives_holds lane ts c)
      (holds_after lane ts he c) hlt)
  · by_cases m : met = false
    · rw [ite_eq_left_of_eq_true _ _ (eq_true m)]
      exact ⟨fun f => by simp at f, List.prefix_refl _, fun f => by simp at f⟩
    rw [ite_eq_right_of_eq_false _ _ (eq_false m)]
    have hs := hostTable_spec base hb
    simp only [hs.1, Bool.false_eq_true, ↓reduceIte]
    obtain ⟨tk, tf⟩ := table_spec p (hostTable base)
    have tg := keeps_good lane ts tk hg
    have hE : E < 16 ^ ((bits + 3) / 4) := by
      have : 2 ^ bits ≤ 16 ^ ((bits + 3) / 4) := by
        rw [show (16 : Nat) = 2 ^ 4 from rfl, ← Nat.pow_mul]
        exact Nat.pow_le_pow_right (by decide) (by omega)
      omega
    generalize (bits + 3) / 4 = N at hE ⊢
    have pt := powerTwo_gives lane ts _ tg (4 * N)
    have g := bin_gives lane ts _ pt.1 .sum e _ E _ _ (holds_after lane ts (keeps_holds lane ts tk he) pt)
      (gives_holds lane ts pt) rfl rfl rfl
    cases N with
    | zero =>
      simp only [↓reduceIte]
      have E0 : E = 0 := by simpa using hE
      subst E0
      simp only [nibbleLoop]
      have c := constant_gives lane ts _ g.1 1 (by decide)
      exact keeps_gives lane ts tk (gives_trans lane ts pt (gives_trans lane ts g
        (gives_value lane ts c fun _ => by simp)))
    | succ M =>
    simp only [Nat.add_one_ne_zero, ↓reduceIte]
    have hgd := holds_value lane ts (gives_holds lane ts g)
      (show (E : Int) + 2 ^ (4 * (M + 1)) = ((E + 16 ^ (M + 1) : Nat) : Int) by
        rw [Int.pow_mul]
        push_cast
        rfl)
    have n := nibbleLoop_gives lane ts base E _ (table p (hostTable base)).2 (M + 1) (hostTable base) rfl hs.2 hE
      (by omega) (M + 1) _ 0 g.1 (Nat.le_refl _) (fun f => by rw [(tf ((pt.2.2 (g.2.2 f).1).1)).1]; exact ht) hgd
      (fun h => absurd h (by omega))
    exact keeps_gives lane ts tk (gives_trans lane ts pt (gives_trans lane ts g n))

/-! ## The fold stays inside a long long -/

theorem small_size (a : Int) (h : small a = true) : a.natAbs < 2 ^ 62 := by
  have b := of_decide_eq_true h
  rcases Int.le_total 0 a with n | n
  · have := Int.natAbs_of_nonneg n
    omega
  · have := Int.ofNat_natAbs_of_nonpos n
    omega

/-- Each value that `exact_record_value` computes from two operands below `2^62` in size lies inside a long long.
The sum and the difference lie below `2^63` in size. The product forms only past its test, and then lies below
`2^62` in size. The quotient and the remainder lie below `2^62` in size, and so does the negation. -/
theorem fold_fits (a b : Int) (ha : small a = true) (hb : small b = true) :
    -2 ^ 63 < a + b ∧ a + b < 2 ^ 63 ∧ -2 ^ 63 < a - b ∧ a - b < 2 ^ 63 ∧
      (¬(a.natAbs ≠ 0 ∧ 2 ^ 62 / a.natAbs ≤ b.natAbs) → (a * b).natAbs < 2 ^ 62) ∧
      (b ≠ 0 → (a.tdiv b).natAbs < 2 ^ 62 ∧ (a.tmod b).natAbs < 2 ^ 62) ∧ (-a).natAbs < 2 ^ 62 := by
  have sa := of_decide_eq_true ha
  have sb := of_decide_eq_true hb
  have na := small_size a ha
  have nb := small_size b hb
  refine ⟨by omega, by omega, by omega, by omega, fun t => ?_, fun z => ⟨?_, ?_⟩, by rw [Int.natAbs_neg]; exact na⟩
  · rw [Int.natAbs_mul]
    by_cases a0 : a.natAbs = 0
    · rw [a0, Nat.zero_mul]
      decide
    · have lt : b.natAbs < 2 ^ 62 / a.natAbs := by
        apply Classical.byContradiction
        intro c
        exact t ⟨a0, by omega⟩
      have := (Nat.le_div_iff_mul_le (by omega : 0 < a.natAbs)).mp (show b.natAbs + 1 ≤ 2 ^ 62 / a.natAbs by omega)
      rw [Nat.succ_mul] at this
      rw [Nat.mul_comm]
      omega
  · rw [Int.natAbs_tdiv]
    exact Nat.lt_of_le_of_lt (Nat.div_le_self _ _) na
  · rw [Int.natAbs_tmod]
    exact Nat.lt_of_lt_of_le (Nat.mod_lt _ (by omega)) (by omega)

/-- The wrap of `exact_record_value` below 63 bits: the residue lies in `[0, 2^63)`. -/
theorem wrap_fits (a : Int) (right : Nat) (hr : right < 63) :
    0 ≤ a.tmod (2 ^ right) + (if a.tmod (2 ^ right) < 0 then 2 ^ right else 0) ∧
      a.tmod (2 ^ right) + (if a.tmod (2 ^ right) < 0 then 2 ^ right else 0) < 2 ^ 63 := by
  have pos : (0 : Int) < 2 ^ right := Int.pow_pos (by decide)
  have up : (2 : Int) ^ right ≤ 2 ^ 62 := by
    have := Nat.pow_le_pow_right (n := 2) (by decide) (show right ≤ 62 by omega)
    have c : ((2 ^ right : Nat) : Int) ≤ ((2 ^ 62 : Nat) : Int) := by omega
    simpa using c
  have lo := Int.lt_tmod_of_pos a pos
  have hi := Int.tmod_lt_of_pos a pos
  split <;> omega

/-- An and or a xor of two values below `2^62` in size can give `-2^62`, a value that the fold does not know. -/
theorem xor_edge : foldValue .xor (-1) (2 ^ 62 - 1) 0 = some (-2 ^ 62) ∧ small (-1) = true ∧
    small (2 ^ 62 - 1) = true ∧ small (-2 ^ 62) = false := by
  refine ⟨rfl, by decide, by decide, by decide⟩

end ExactTypes.Record
