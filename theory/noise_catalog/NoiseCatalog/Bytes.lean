import NoiseCatalog.Program

/-!
# The byte form of kcr: literals, matches and repeat distances

`kcr_bytes.c` codes a run of bytes as tokens. This file models its decoder as a program that asks for one decision at
a time. Each question names the context that prices it. The range coder of Range.lean answers the questions.

The model has three layers.

1. Program.lean holds a decoder of any kind and its join to the range coder. The chances may adapt in any way, as long
   as they learn from the decisions alone.
2. The parts of a token: `number_follow`, `tree_follow`, `index_follow` and `copy_take`.
3. The whole run: `bytes_restore`. A parse is any chain of tokens that fits the input (`Chain`). Each such parse
   comes back as the input. The search and the prices thus choose a size, and no choice of theirs can lose a byte.

The damaged input has theorems of its own, over every string of bytes.

- `damaged_stops`: the decode ends within `count` tokens. It gives `count` bytes, or it refuses.
- `damaged_inside`: each context that it asks for lies inside the model's tables.
- `copyOr_inside`: a copy that the checks take reads only bytes that the decode wrote.
-/

namespace NoiseCatalog.Bytes

open NoiseCatalog.Range NoiseCatalog.Program

/-! ## The questions -/

/-- The contexts of a decision, one for each table of `KcrBytesModel`, and the even odds. -/
inductive Ctx where
  | kind (k : Nat)
  | again (k : Nat)
  | first (k : Nat)
  | second (k : Nat)
  | third (k : Nat)
  | literal (before node : Nat)
  | lengthMore (n : Nat)
  | lengthLow (n node : Nat)
  | distanceMore (c n : Nat)
  | distanceLow (n node : Nat)
  | even
  deriving DecidableEq, Repr

/-- The place of a context lies inside its table. -/
def Ctx.Inside : Ctx → Prop
  | .kind k => k < 4
  | .again k => k < 4
  | .first k => k < 4
  | .second k => k < 4
  | .third k => k < 4
  | .literal before node => before < 256 ∧ node < 256
  | .lengthMore n => n < 18
  | .lengthLow n node => n < 18 ∧ node < 4
  | .distanceMore c n => c < 4 ∧ n < 18
  | .distanceLow n node => n < 18 ∧ node < 4
  | .even => True

/-! ## A number -/

/-- `kcr_bytes_number`. -/
def number (u : Nat → Ctx) (w : Nat → Nat → Ctx) : Prog Ctx Nat :=
  (unary u 16 1).bind (fun l => low w .even l (l - 1) 1 1)

def numberT (u : Nat → Ctx) (w : Nat → Nat → Ctx) (v : Nat) : List (Ctx × Bool) :=
  unaryT u (bitLength 64 v) 16 1 ++ lowT w .even (bitLength 64 v) v (bitLength 64 v - 1) 1

/-- Each number from 1 up to 2^17 comes back. -/
theorem number_follow (u : Nat → Ctx) (w : Nat → Nat → Ctx) (v : Nat) (h0 : v ≠ 0) (h : v < 2 ^ 17) :
    follow (number u w) (numberT u w v) = some v := by
  have h64 : v < 2 ^ 64 := Nat.lt_trans h (by decide)
  obtain ⟨h1, h2, h3⟩ := bitLength_spec 64 v h64 h0
  have h17 := bitLength_le 64 v 17 h64 h
  exact follow_bind _ _ _ _ _ _ (unary_follow u _ 16 1 h1 (by omega)) (low_value w .even _ v h2 h3)

/-! ## A literal and the index of a repeat -/

/-- `kcr_bytes_literal`: the tree of the byte before it. -/
def tree (before : Nat) : Nat → Nat → Prog Ctx Nat
  | 0, node => .done (node % 256)
  | n + 1, node => .ask (.literal before node) (fun b => tree before n (2 * node + b.toNat))

def treeT (before v : Nat) : Nat → Nat → List (Ctx × Bool)
  | 0, _ => []
  | n + 1, node => (.literal before node, bitOf v n) :: treeT before v n (2 * node + (bitOf v n).toNat)

theorem tree_node (before v n node : Nat) :
    follow (tree before n node) (treeT before v n node) = some ((node * 2 ^ n + v % 2 ^ n) % 256) := by
  induction n generalizing node with
  | zero => simp [tree, treeT, follow, Nat.mod_one]
  | succ n ih => simp only [tree, treeT, follow, ↓reduceIte, ih, bitOf_toNat, bits_join]

theorem tree_follow (before v : Nat) (h : v < 256) : follow (tree before 8 1) (treeT before v 8 1) = some v := by
  rw [tree_node]
  congr 1
  omega

/-- `kcr_bytes_repeat_index`. -/
def index (k : Nat) : Prog Ctx Nat :=
  .ask (.first k) (fun a => if a then
    .ask (.second k) (fun b => if b then .ask (.third k) (fun c => .done (2 + c.toNat)) else .done 1) else .done 0)

def indexT (k i : Nat) : List (Ctx × Bool) :=
  (.first k, decide (i ≠ 0)) :: (if i ≠ 0 then
    (.second k, decide (1 < i)) :: (if 1 < i then [(.third k, decide (2 < i))] else []) else [])

theorem index_follow (k i : Nat) (h : i < 4) : follow (index k) (indexT k i) = some i := by
  match i, h with
  | 0, _ => simp [index, indexT, follow]
  | 1, _ => simp [index, indexT, follow]
  | 2, _ => simp [index, indexT, follow]
  | 3, _ => simp [index, indexT, follow]

/-! ## The copy of a match -/

/-- The copy a byte at a time, from `distance` back. `x` stands for a read past the bytes written. -/
def copyOr (x distance : Nat) : Nat → List Nat → List Nat
  | 0, out => out
  | n + 1, out => copyOr x distance n (out ++ [out.getD (out.length - distance) x])

def copy (distance n : Nat) (out : List Nat) : List Nat := copyOr 0 distance n out

/-- A copy whose distance the checks take never reads past the bytes written: the stand-in never shows. -/
theorem copyOr_inside (x y distance n : Nat) (out : List Nat) (h0 : 1 ≤ distance) (h : distance ≤ out.length) :
    copyOr x distance n out = copyOr y distance n out := by
  induction n generalizing out with
  | zero => rfl
  | succ n ih =>
    have hi : out.length - distance < out.length := by omega
    have hx : out.getD (out.length - distance) x = out.getD (out.length - distance) y := by
      simp [List.getD, List.getElem?_eq_getElem hi]
    simp only [copyOr, hx]
    exact ih _ (by simp; omega)

theorem copy_length (distance n : Nat) (out : List Nat) : (copy distance n out).length = out.length + n := by
  unfold copy
  induction n generalizing out with
  | zero => rfl
  | succ n ih =>
    simp only [copyOr, ih, List.length_append, List.length_cons, List.length_nil]
    omega

theorem getD_mem_lt (l : List Nat) (i B : Nat) (hB : 0 < B) (h : ∀ x ∈ l, x < B) : l.getD i 0 < B := by
  rcases Nat.lt_or_ge i l.length with hi | hi
  · simp only [List.getD, List.getElem?_eq_getElem hi, Option.getD_some]
    exact h _ (List.getElem_mem hi)
  · simp [List.getD, List.getElem?_eq_none hi, hB]

theorem copy_bytes (distance n : Nat) (out : List Nat) (h : ∀ x ∈ out, x < 256) :
    ∀ x ∈ copy distance n out, x < 256 := by
  unfold copy
  induction n generalizing out with
  | zero => exact h
  | succ n ih =>
    refine ih _ ?_
    intro x hx
    simp only [List.mem_append, List.mem_singleton] at hx
    rcases hx with hx | hx
    · exact h x hx
    · rw [hx]
      exact getD_mem_lt out _ 256 (by omega) h

theorem take_snoc (l : List Nat) (n : Nat) (h : n < l.length) : l.take (n + 1) = l.take n ++ [l.getD n 0] := by
  rw [List.take_add_one]
  simp [List.getD, List.getElem?_eq_getElem h]

theorem getD_take (l : List Nat) (n i : Nat) (h : i < n) : (l.take n).getD i 0 = l.getD i 0 := by
  simp [List.getD, h]

/-- A copy of a true match extends the bytes written by the bytes of the input. A distance below the length overlaps
itself, and holds too. -/
theorem copy_take (input : List Nat) (distance n at_ : Nat) (h0 : 1 ≤ distance) (h1 : distance ≤ at_)
    (hn : at_ + n ≤ input.length) (hm : ∀ i, i < n → input.getD (at_ + i) 0 = input.getD (at_ + i - distance) 0) :
    copy distance n (input.take at_) = input.take (at_ + n) := by
  unfold copy
  induction n generalizing at_ with
  | zero => rfl
  | succ n ih =>
    have hl : (input.take at_).length = at_ := by simp; omega
    have h2 : (input.take at_).getD (at_ - distance) 0 = input.getD at_ 0 := by
      rw [getD_take _ _ _ (by omega)]
      exact (hm 0 (by omega)).symm
    simp only [copyOr, hl, h2]
    rw [← take_snoc input at_ (by omega), show at_ + (n + 1) = at_ + 1 + n by omega]
    refine ih (at_ + 1) (by omega) (by omega) ?_
    intro i hi
    have := hm (i + 1) (by omega)
    rwa [show at_ + (i + 1) = at_ + 1 + i by omega] at this

/-- Where the distance reaches the length, the copy is one move of whole bytes, as the C's `memor.cpy` takes it. -/
theorem copy_whole (distance n : Nat) (out : List Nat) (h0 : 1 ≤ distance) (h : distance ≤ out.length)
    (hn : n ≤ distance) : copy distance n out = out ++ (out.drop (out.length - distance)).take n := by
  have hd : ((out.drop (out.length - distance)).take n).length = n := by simp; omega
  have hc := copy_take (out ++ (out.drop (out.length - distance)).take n) distance n out.length h0 h
    (by rw [List.length_append, hd]; omega) (by
      intro i hi
      have h1 : out.length + i - distance < out.length := by omega
      simp only [List.getD]
      rw [List.getElem?_append_right (by omega), List.getElem?_append_left h1, List.getElem?_take,
        List.getElem?_drop]
      simp only [show out.length + i - out.length = i by omega, hi, ↓reduceIte]
      congr 2
      omega)
  rw [List.take_left' rfl, List.take_of_length_le (by rw [List.length_append, hd]; omega)] at hc
  exact hc

/-! ## A token -/

/-- `KcrBytesState`: the kinds of the last two tokens, and the four distances. -/
structure State where
  kinds : Nat
  r0 : Nat
  r1 : Nat
  r2 : Nat
  r3 : Nat
  deriving DecidableEq, Repr

def State.rep (s : State) : Nat → Nat
  | 0 => s.r0
  | 1 => s.r1
  | 2 => s.r2
  | _ => s.r3

/-- `KcrBytesToken`. The kinds 0 to 3 name a repeat, 4 a new distance, and 5 a literal. -/
structure Token where
  length : Nat
  kind : Nat
  distance : Nat
  deriving DecidableEq, Repr

/-- `kcr_bytes_moved`. -/
def State.moved (s : State) (kind distance : Nat) : State :=
  let kinds := (2 * s.kinds + (if kind ≠ 5 then 1 else 0)) % 4
  match kind with
  | 5 => ⟨kinds, s.r0, s.r1, s.r2, s.r3⟩
  | 0 => ⟨kinds, distance, s.r1, s.r2, s.r3⟩
  | 1 => ⟨kinds, distance, s.r0, s.r2, s.r3⟩
  | 2 => ⟨kinds, distance, s.r0, s.r1, s.r3⟩
  | _ => ⟨kinds, distance, s.r0, s.r1, s.r2⟩

theorem moved_kinds (s : State) (kind distance : Nat) : (s.moved kind distance).kinds < 4 := by
  unfold State.moved
  simp only
  split <;> exact Nat.mod_lt _ (by omega)

/-- `kcr_bytes_distance_context`. -/
def distanceContext (length : Nat) : Nat := if length < 6 then length - 3 else 3

def lengthNumber : Prog Ctx Nat := number .lengthMore .lengthLow

def distanceNumber (length : Nat) : Prog Ctx Nat := number (.distanceMore (distanceContext length)) .distanceLow

/-- The checks of a match, then its copy. None where a check refuses it. -/
def settled (count : Nat) (s : State) (out : List Nat) (kind distance reach : Nat) :
    Prog Ctx (Option (State × List Nat)) :=
  if distance ≠ 0 ∧ distance ≤ out.length ∧ distance ≤ 65536 ∧ reach ≤ count - out.length then
    .done (some (s.moved kind distance, copy distance reach out))
  else .done none

/-- One turn of the loop of `kcr_bytes_decode_in`. -/
def step (count : Nat) (s : State) (out : List Nat) : Prog Ctx (Option (State × List Nat)) :=
  .ask (.kind s.kinds) (fun m => if m then
    .ask (.again s.kinds) (fun r => if r then
      (index s.kinds).bind (fun i => lengthNumber.bind (fun n => settled count s out i (s.rep i) (n + 1)))
    else
      lengthNumber.bind (fun n => if n + 1 < 3 then .done none else
        (distanceNumber (n + 1)).bind (fun d => settled count s out 4 d (n + 1))))
  else
    (tree (out.getD (out.length - 1) 0) 8 1).bind (fun b => .done (some (s.moved 5 0, out ++ [b]))))

/-- `kcr_bytes_token_coded`. -/
def tokenT (s : State) (before byte : Nat) (t : Token) : List (Ctx × Bool) :=
  if t.kind = 5 then (.kind s.kinds, false) :: (treeT before byte 8 1 ++ [])
  else if t.kind = 4 then
    (.kind s.kinds, true) :: (.again s.kinds, false) :: (numberT .lengthMore .lengthLow (t.length - 1) ++
      (numberT (.distanceMore (distanceContext t.length)) .distanceLow t.distance ++ []))
  else (.kind s.kinds, true) :: (.again s.kinds, true) :: (indexT s.kinds t.kind ++
      (numberT .lengthMore .lengthLow (t.length - 1) ++ []))

/-- A token that the encoder may take at the place `at_` of the input in the state `s`. -/
def Fits (input : List Nat) (s : State) (at_ : Nat) (t : Token) : Prop :=
  at_ + t.length ≤ input.length ∧
    ((t.kind = 5 ∧ t.length = 1 ∧ t.distance = 0) ∨
      (((t.kind < 4 ∧ 2 ≤ t.length ∧ t.distance = s.rep t.kind) ∨ (t.kind = 4 ∧ 3 ≤ t.length)) ∧ t.length ≤ 65535 ∧
        1 ≤ t.distance ∧ t.distance ≤ at_ ∧ t.distance ≤ 65536 ∧
        ∀ i, i < t.length → input.getD (at_ + i) 0 = input.getD (at_ + i - t.distance) 0))

/-- The byte before a place, 0 at the first. -/
def beforeAt (input : List Nat) (at_ : Nat) : Nat := if at_ = 0 then 0 else input.getD (at_ - 1) 0

theorem before_take (input : List Nat) (at_ : Nat) (h : at_ ≤ input.length) :
    (input.take at_).getD ((input.take at_).length - 1) 0 = beforeAt input at_ := by
  have hl : (input.take at_).length = at_ := by simp; omega
  rw [hl]
  unfold beforeAt
  split
  · rename_i h0
    simp [h0]
  · exact getD_take _ _ _ (by omega)

/-- The decoder's turn over the trace of a token that fits gives the bytes and the state after it. -/
theorem step_follow (input : List Nat) (s : State) (at_ : Nat) (t : Token) (hb : ∀ x ∈ input, x < 256)
    (h : Fits input s at_ t) :
    follow (step input.length s (input.take at_)) (tokenT s (beforeAt input at_) (input.getD at_ 0) t) =
      some (some (s.moved t.kind t.distance, input.take (at_ + t.length))) := by
  obtain ⟨hend, hcase⟩ := h
  have hl : (input.take at_).length = at_ := by simp; omega
  rcases hcase with ⟨hk, h1, hd⟩ | ⟨hkind, hmost, hd1, hd2, hd3, hm⟩
  · have hbyte : input.getD at_ 0 < 256 := getD_mem_lt input at_ 256 (by omega) hb
    simp only [step, tokenT, hk, ↓reduceIte, follow, Bool.false_eq_true]
    refine follow_bind _ _ _ _ _ _ (by rw [before_take input at_ (by omega)]; exact tree_follow _ _ hbyte) ?_
    simp only [follow, hd, h1]
    rw [take_snoc input at_ (by omega)]
  · have hset : ∀ kind, settled input.length s (input.take at_) kind t.distance t.length =
        .done (some (s.moved kind t.distance, input.take (at_ + t.length))) := by
      intro kind
      unfold settled
      rw [hl, copy_take input t.distance t.length at_ hd1 hd2 hend hm]
      simp only [show t.distance ≠ 0 ∧ t.distance ≤ at_ ∧ t.distance ≤ 65536 ∧ t.length ≤ input.length - at_ from
        ⟨by omega, hd2, hd3, by omega⟩, ne_eq, not_false_eq_true, and_self, ↓reduceIte]
    rcases hkind with ⟨hk, h2, hrep⟩ | ⟨hk, h3⟩
    · have hne5 : ¬ t.kind = 5 := by omega
      have hne4 : ¬ t.kind = 4 := by omega
      have hn := number_follow .lengthMore .lengthLow (t.length - 1) (by omega) (by omega)
      simp only [step, tokenT, hne5, hne4, ↓reduceIte, follow]
      refine follow_bind _ _ _ _ _ _ (index_follow s.kinds t.kind hk) ?_
      refine follow_bind _ _ _ _ _ _ hn ?_
      rw [show t.length - 1 + 1 = t.length by omega, ← hrep, hset]
      rfl
    · have hn := number_follow .lengthMore .lengthLow (t.length - 1) (by omega) (by omega)
      have hdn := number_follow (.distanceMore (distanceContext t.length)) .distanceLow t.distance (by omega)
        (by omega)
      simp only [step, tokenT, hk, show ¬ (4 = 5) by decide, ↓reduceIte, follow, Bool.false_eq_true]
      refine follow_bind _ _ _ _ _ _ hn ?_
      rw [show t.length - 1 + 1 = t.length by omega]
      simp only [show ¬ t.length < 3 by omega, ↓reduceIte]
      refine follow_bind _ _ _ _ _ _ hdn ?_
      rw [hset]
      rfl

/-! ## The whole run -/

/-- The end of a decode. `starved` marks a model that ran out of turns, which `damaged_stops` rules out. -/
inductive Result where
  | bytes (out : List Nat)
  | refused
  | starved
  deriving DecidableEq, Repr

/-- The byte form takes one stream. -/
def one (_ : Ctx) : Nat := 0

/-- The loop of `kcr_bytes_decode_in`, a turn for each token. -/
def decodeAll (count : Nat) : Nat → State → List Nat → Prog Ctx Result
  | 0, _, out => if out.length < count then .done .starved else .done (.bytes out)
  | f + 1, s, out =>
    if out.length < count then
      (step count s out).bind (fun r => match r with
        | none => .done .refused
        | some (s', out') => decodeAll count f s' out')
    else .done (.bytes out)

def opening : State := ⟨0, 0, 0, 0, 0⟩

/-- `kcr_bytes_decode_in`. -/
def decoder (count : Nat) : Prog Ctx Result := decodeAll count count opening []

/-- A chain of tokens that fits the input from a place to its end. -/
def Chain (input : List Nat) : State → Nat → List Token → Prop
  | _, at_, [] => at_ = input.length
  | s, at_, t :: ts => Fits input s at_ t ∧ Chain input (s.moved t.kind t.distance) (at_ + t.length) ts

/-- The trace of a chain. -/
def chainT (input : List Nat) : State → Nat → List Token → List (Ctx × Bool)
  | _, _, [] => []
  | s, at_, t :: ts => tokenT s (beforeAt input at_) (input.getD at_ 0) t ++
      chainT input (s.moved t.kind t.distance) (at_ + t.length) ts

theorem fits_moves (input : List Nat) (s : State) (at_ : Nat) (t : Token) (h : Fits input s at_ t) :
    1 ≤ t.length ∧ at_ + t.length ≤ input.length := by
  obtain ⟨h1, h2⟩ := h
  refine ⟨?_, h1⟩
  rcases h2 with h2 | ⟨h2 | h2, _⟩ <;> omega

theorem chain_follow (input : List Nat) (hb : ∀ x ∈ input, x < 256) (ts : List Token) :
    ∀ (f : Nat) (s : State) (at_ : Nat), Chain input s at_ ts → input.length ≤ at_ + f →
      follow (decodeAll input.length f s (input.take at_)) (chainT input s at_ ts) = some (.bytes input) := by
  induction ts with
  | nil =>
    intro f s at_ h _
    have h : at_ = input.length := h
    subst h
    cases f <;> simp [decodeAll, chainT, follow]
  | cons t ts ih =>
    intro f s at_ h hf
    obtain ⟨hfit, hrest⟩ := h
    obtain ⟨h1, h2⟩ := fits_moves input s at_ t hfit
    cases f with
    | zero => omega
    | succ f =>
      have hl : (input.take at_).length < input.length := by simp; omega
      simp only [decodeAll, hl, ↓reduceIte, chainT]
      refine follow_bind _ _ _ _ _ _ (step_follow input s at_ t hb hfit) ?_
      exact ih f _ _ hrest (by omega)

/-- Each parse of the input into tokens that fit comes back from its coded bytes as the input. -/
theorem bytes_restore {M : Type} (L : Learner Ctx M) (m : M) (input : List Nat) (hb : ∀ x ∈ input, x < 256)
    (ts : List Token) (h : Chain input opening 0 ts) :
    drive L one (coded L one m (chainT input opening 0 ts)) m (decoder input.length)
      (opened (coded L one m (chainT input opening 0 ts))) = .bytes input := by
  refine streams_restore L one m _ _ _ ?_
  have := chain_follow input hb ts input.length opening 0 h (by omega)
  simpa [decoder] using this

/-- Every input has a parse: a literal for each byte. -/
theorem literals_chain (input : List Nat) (n : Nat) :
    ∀ (s : State) (at_ : Nat), at_ + n = input.length → Chain input s at_ (List.replicate n ⟨1, 5, 0⟩) := by
  induction n with
  | zero => intro s at_ h; exact h
  | succ n ih =>
    intro s at_ h
    exact ⟨⟨by simp only; omega, Or.inl ⟨rfl, rfl, rfl⟩⟩, ih _ _ (by simp only; omega)⟩

/-! ## Any bytes at all -/

theorem number_every (u : Nat → Ctx) (w : Nat → Nat → Ctx) (hu : ∀ n, n < 18 → (u n).Inside)
    (hw : ∀ n node, n < 18 → node < 4 → (w n node).Inside) :
    Every (fun _ => True) Ctx.Inside (number u w) := by
  refine every_bind _ _ _ _ _ (unary_every Ctx.Inside u 1 17 (fun n h => hu n (by omega)) 16 1 (by omega) (by omega)) ?_
  intro l hl
  exact low_every Ctx.Inside w .even trivial 18 (fun n node h _ h' => hw n node h h') l (l - 1) 1 1 (by omega)
    (by omega) (by omega) (by omega) (by omega)

theorem tree_every (before n node : Nat) (hb : before < 256) (h : (node + 1) * 2 ^ n ≤ 512) :
    Every (fun r => r < 256) Ctx.Inside (tree before n node) := by
  induction n generalizing node with
  | zero => exact Nat.mod_lt _ (by omega)
  | succ n ih =>
    have hp : 0 < 2 ^ n := Nat.two_pow_pos n
    have hq : (node + 1) * 2 ^ (n + 1) = (2 * node + 2) * 2 ^ n := by
      rw [Nat.pow_succ, Nat.mul_comm (2 ^ n) 2, ← Nat.mul_assoc]
      congr 1
      omega
    rw [hq] at h
    refine ⟨⟨hb, ?_⟩, fun b => ih _ ?_⟩
    · have := Nat.le_trans (Nat.le_mul_of_pos_right (2 * node + 2) hp) h
      omega
    · have := toNat_le b
      exact Nat.le_trans (Nat.mul_le_mul_right _ (by omega)) h

theorem index_every (k : Nat) (h : k < 4) : Every (fun r => r < 4) Ctx.Inside (index k) := by
  refine ⟨h, fun a => ?_⟩
  cases a
  · exact (by omega : 0 < 4)
  · refine ⟨h, fun b => ?_⟩
    cases b
    · exact (by omega : 1 < 4)
    · refine ⟨h, fun c => ?_⟩
      have := toNat_le c
      exact (by omega : 2 + c.toNat < 4)

/-- What a turn leaves: more bytes, `count` at most, each a byte, and a state inside the tables. -/
def Kept (count : Nat) (out : List Nat) (r : Option (State × List Nat)) : Prop :=
  ∀ s' out', r = some (s', out') →
    out.length < out'.length ∧ out'.length ≤ count ∧ s'.kinds < 4 ∧ ∀ x ∈ out', x < 256

theorem settled_every (count : Nat) (s : State) (out : List Nat) (kind distance n : Nat)
    (hlen : out.length < count) (hb : ∀ x ∈ out, x < 256) :
    Every (Kept count out) Ctx.Inside (settled count s out kind distance (n + 1)) := by
  unfold settled
  split
  · intro s' out' h
    simp only [Option.some.injEq, Prod.mk.injEq] at h
    obtain ⟨rfl, rfl⟩ := h
    rw [copy_length]
    exact ⟨by omega, by omega, moved_kinds _ _ _, copy_bytes _ _ _ hb⟩
  · intro s' out' h
    simp at h

theorem step_every (count : Nat) (s : State) (out : List Nat) (hk : s.kinds < 4) (hlen : out.length < count)
    (hb : ∀ x ∈ out, x < 256) : Every (Kept count out) Ctx.Inside (step count s out) := by
  have hlow := number_every .lengthMore .lengthLow (fun n h => h) (fun n node h h' => ⟨h, h'⟩)
  refine ⟨hk, fun m => ?_⟩
  cases m
  · refine every_bind _ _ _ _ _ (tree_every _ 8 1 (getD_mem_lt out _ 256 (by omega) hb) (by decide)) ?_
    intro b hbyte s' out' h
    simp only [Option.some.injEq, Prod.mk.injEq] at h
    obtain ⟨rfl, rfl⟩ := h
    refine ⟨by simp, by simp; omega, moved_kinds _ _ _, ?_⟩
    intro x hx
    simp only [List.mem_append, List.mem_singleton] at hx
    rcases hx with hx | hx
    · exact hb x hx
    · rw [hx]; exact hbyte
  · refine ⟨hk, fun r => ?_⟩
    cases r
    · refine every_bind _ _ _ _ _ hlow ?_
      intro n _
      by_cases hn : n + 1 < 3
      · simp only [hn, ↓reduceIte]
        intro s' out' h
        simp at h
      · simp only [hn, ↓reduceIte]
        have hc : distanceContext (n + 1) < 4 := by
          unfold distanceContext
          split <;> omega
        refine every_bind _ _ _ _ _
          (number_every _ _ (fun n h => ⟨hc, h⟩) (fun n node h h' => ⟨h, h'⟩)) ?_
        intro d _
        exact settled_every count s out 4 d n hlen hb
    · refine every_bind _ _ _ _ _ (index_every s.kinds hk) ?_
      intro i _
      refine every_bind _ _ _ _ _ hlow ?_
      intro n _
      exact settled_every count s out i (s.rep i) n hlen hb

/-- An end of the decode that the C may take: `count` bytes, or a refusal. -/
def Sound (count : Nat) (r : Result) : Prop :=
  r = .refused ∨ ∃ out, r = .bytes out ∧ out.length = count ∧ ∀ x ∈ out, x < 256

theorem decodeAll_every (count f : Nat) :
    ∀ (s : State) (out : List Nat), s.kinds < 4 → out.length ≤ count → count ≤ out.length + f →
      (∀ x ∈ out, x < 256) → Every (Sound count) Ctx.Inside (decodeAll count f s out) := by
  induction f with
  | zero =>
    intro s out _ h1 h2 hb
    simp only [decodeAll, show ¬ out.length < count by omega, ↓reduceIte]
    exact Or.inr ⟨out, rfl, by omega, hb⟩
  | succ f ih =>
    intro s out hk h1 h2 hb
    unfold decodeAll
    split
    · rename_i hlen
      refine every_bind _ _ _ _ _ (step_every count s out hk hlen hb) ?_
      intro r hr
      cases r with
      | none => exact Or.inl rfl
      | some q =>
        obtain ⟨s', out'⟩ := q
        obtain ⟨h3, h4, h5, h6⟩ := hr s' out' rfl
        exact ih s' out' h5 h4 (by omega) h6
    · exact Or.inr ⟨out, rfl, by omega, hb⟩

theorem decoder_every (count : Nat) : Every (Sound count) Ctx.Inside (decoder count) :=
  decodeAll_every count count opening [] (by decide) (by simp) (by simp) (by simp)

/-- Over any bytes at all, the decode stops within `count` turns. It gives `count` bytes, or it refuses. -/
theorem damaged_stops {M : Type} (L : Learner Ctx M) (m : M) (s : Nat → List Nat) (count : Nat) :
    Sound count (drive L one s m (decoder count) (opened s)) :=
  drive_every L one s _ _ _ m _ (decoder_every count)

/-- Over any bytes at all, each context lies inside its table of the model. -/
theorem damaged_inside {M : Type} (L : Learner Ctx M) (m : M) (s : Nat → List Nat) (count : Nat) :
    ∀ c ∈ asked L one s m (decoder count) (opened s), c.Inside :=
  asked_inside L one s _ _ _ m _ (decoder_every count)

/-! ## kcr's own chances -/

/-- kcr's model: two estimates and a count for each context, any update, and the clamp of `kcr_prob_zero`. The even
odds take 32,768. -/
def kcrLearner (update : Nat × Nat × Nat → Bool → Nat × Nat × Nat) : Learner Ctx (Ctx → Nat × Nat × Nat) where
  chance m c := if c = .even then 32768 else probZero (m c).1 (m c).2.1
  learn m c b := fun x => if x = c then update (m c) b else m x
  span m c := by
    split
    · exact even_range
    · exact probZero_range _ _

/-! ## Rows that the C repeats (utils/test/includes/codecs/kcr/kcr_tokens_check.c) -/

/-- A run of one byte: a literal, then a match at the distance 1 that overlaps itself. -/
theorem run_row : Chain [7, 7, 7, 7, 7] opening 0 [⟨1, 5, 0⟩, ⟨4, 4, 1⟩] ∧
    follow (decoder 5) (chainT [7, 7, 7, 7, 7] opening 0 [⟨1, 5, 0⟩, ⟨4, 4, 1⟩]) = some (.bytes [7, 7, 7, 7, 7]) := by
  refine ⟨⟨⟨by decide, Or.inl (by decide)⟩, ⟨by decide, Or.inr ?_⟩, rfl⟩, by decide⟩
  refine ⟨Or.inr (by decide), by decide, by decide, by decide, by decide, ?_⟩
  decide

/-- The state after a new distance, and after each repeat: the distance goes to the front. -/
theorem moved_rows : (State.mk 0 1 2 3 4).moved 4 9 = ⟨1, 9, 1, 2, 3⟩ ∧ (State.mk 1 1 2 3 4).moved 0 1 = ⟨3, 1, 2, 3, 4⟩ ∧
    (State.mk 3 1 2 3 4).moved 1 2 = ⟨3, 2, 1, 3, 4⟩ ∧ (State.mk 3 1 2 3 4).moved 2 3 = ⟨3, 3, 1, 2, 4⟩ ∧
    (State.mk 3 1 2 3 4).moved 3 4 = ⟨3, 4, 1, 2, 3⟩ ∧ (State.mk 3 1 2 3 4).moved 5 0 = ⟨2, 1, 2, 3, 4⟩ := by decide

/-- A decode refuses a repeat before any match, since each distance is 0. -/
theorem refused_row : follow (decoder 4)
    ((.kind 0, true) :: (.again 0, true) :: (indexT 0 0 ++ numberT .lengthMore .lengthLow 1)) = some .refused := by
  decide

end NoiseCatalog.Bytes
