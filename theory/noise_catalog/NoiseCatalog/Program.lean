import NoiseCatalog.Range

/-!
# A decoder as a program of questions, over one range or many

A decoder asks for one decision at a time. Each question names what prices it and the stream that answers it. `follow`
runs a decoder over a list of answers, its trace. `streams_restore` joins it to the range coder: a decoder that follows
a trace reads it back from the coded bytes of the streams.

The model of the chances is one state that learns from each decision of each stream (`Learner`). A stream's chances may
thus follow from what other streams hold, as the strips of a floor of kcr do. The join needs one thing of the chances:
they come from the decisions before them, in the order of the decoder.
-/

namespace NoiseCatalog.Program

open NoiseCatalog.Range

/-! ## The program and its trace -/

inductive Prog (Q α : Type) where
  | done (a : α)
  | ask (c : Q) (k : Bool → Prog Q α)

def Prog.bind {Q α β : Type} : Prog Q α → (α → Prog Q β) → Prog Q β
  | .done a, f => f a
  | .ask c k, f => .ask c (fun b => (k b).bind f)

/-- The program over a trace: each question must meet its own, and the trace must end with the program. -/
def follow {Q α : Type} [DecidableEq Q] : Prog Q α → List (Q × Bool) → Option α
  | .done a, [] => some a
  | .done _, _ :: _ => none
  | .ask _ _, [] => none
  | .ask c k, (c', b) :: t => if c = c' then follow (k b) t else none

theorem follow_bind {Q α β : Type} [DecidableEq Q] (p : Prog Q α) (f : α → Prog Q β) (t u : List (Q × Bool)) (a : α)
    (r : Option β) (h : follow p t = some a) (hu : follow (f a) u = r) : follow (p.bind f) (t ++ u) = r := by
  induction p generalizing t with
  | done x =>
    cases t with
    | nil =>
      simp only [follow, Option.some.injEq] at h
      subst h
      simpa [Prog.bind] using hu
    | cons _ _ => simp [follow] at h
  | ask c k ih =>
    cases t with
    | nil => simp [follow] at h
    | cons q t =>
      obtain ⟨c', b⟩ := q
      simp only [follow] at h
      split at h
      · rename_i hc
        simp only [Prog.bind, List.cons_append, follow, hc, ↓reduceIte]
        exact ih b t h
      · simp at h

/-- Each end of the program meets `P`, and each question meets `I`, whatever the answers. -/
def Every {Q α : Type} (P : α → Prop) (I : Q → Prop) : Prog Q α → Prop
  | .done a => P a
  | .ask c k => I c ∧ ∀ b, Every P I (k b)

theorem every_bind {Q α β : Type} (P : α → Prop) (R : β → Prop) (I : Q → Prop) (p : Prog Q α) (f : α → Prog Q β)
    (h : Every P I p) (hf : ∀ a, P a → Every R I (f a)) : Every R I (p.bind f) := by
  induction p with
  | done a => exact hf a h
  | ask c k ih => exact ⟨h.1, fun b => ih b (h.2 b)⟩

/-! ## The program over the streams -/

/-- A model of the chances: any state that learns from the decisions, with each chance in the coder's span. -/
structure Learner (Q M : Type) where
  chance : M → Q → Nat
  learn : M → Q → Bool → M
  span : ∀ m c, 32 ≤ chance m c ∧ chance m c ≤ 65504

/-- One place of a family of streams set. -/
def put {A : Type} (f : Nat → A) (k : Nat) (v : A) : Nat → A := fun i => if i = k then v else f i

/-- The encoders over a trace. The stream of a question codes its decision. -/
def codeTrace {Q M : Type} (L : Learner Q M) (w : Q → Nat) : M → List (Q × Bool) → (Nat → Enc) → Nat → Enc
  | _, [], es => es
  | m, (c, b) :: t, es => codeTrace L w (L.learn m c b) t (put es (w c) (bitE (es (w c)) (L.chance m c) b))

/-- The decoder: the stream of each question answers it. -/
def drive {Q M α : Type} (L : Learner Q M) (w : Q → Nat) (s : Nat → List Nat) : M → Prog Q α → (Nat → Dec) → α
  | _, .done a, _ => a
  | m, .ask c k, ds =>
    drive L w s (L.learn m c (bitD (s (w c)) (ds (w c)) (L.chance m c)).2)
      (k (bitD (s (w c)) (ds (w c)) (L.chance m c)).2)
      (put ds (w c) (bitD (s (w c)) (ds (w c)) (L.chance m c)).1)

/-- The bytes of each stream of a trace, with the zero bytes at the end dropped. -/
def coded {Q M : Type} (L : Learner Q M) (w : Q → Nat) (m : M) (t : List (Q × Bool)) (k : Nat) : List Nat :=
  dropZeros (finish (codeTrace L w m t (fun _ => start) k)).out.tail

/-- Each decoder at its start. -/
def opened (s : Nat → List Nat) (k : Nat) : Dec := decOpen (s k)

/-- The chances and the decisions of one stream. -/
def lane {Q M : Type} (L : Learner Q M) (w : Q → Nat) (k : Nat) : M → List (Q × Bool) → List (Nat × Bool)
  | _, [] => []
  | m, (c, b) :: t =>
    if w c = k then (L.chance m c, b) :: lane L w k (L.learn m c b) t else lane L w k (L.learn m c b) t

/-- One encoder over chances and decisions. -/
def encodeOf : List (Nat × Bool) → Enc → Enc
  | [], e => e
  | (z, b) :: l, e => encodeOf l (bitE e z b)

/-- The encoder of a stream sees its own lane alone, however the streams interleave. -/
theorem code_lane {Q M : Type} (L : Learner Q M) (w : Q → Nat) (k : Nat) (t : List (Q × Bool)) :
    ∀ (m : M) (es : Nat → Enc), codeTrace L w m t es k = encodeOf (lane L w k m t) (es k) := by
  induction t with
  | nil => intros; rfl
  | cons q t ih =>
    obtain ⟨c, b⟩ := q
    intro m es
    simp only [codeTrace, lane, ih]
    by_cases h : w c = k
    · subst h
      simp [put, encodeOf]
    · have h' : ¬ k = w c := fun e => h e.symm
      simp [put, h, h']

/-- The decoder of one stream answers a lane. -/
def Reads (s : List Nat) : List (Nat × Bool) → Dec → Prop
  | [], _ => True
  | (z, b) :: l, d => (bitD s d z).2 = b ∧ Reads s l (bitD s d z).1

/-- The chance at a place of a lane, as Range.lean asks for it: it reads how many decisions went before. -/
def chanceIn (l : List (Nat × Bool)) (p : List Bool) : Nat := (l.map Prod.fst).getD p.length 32768

theorem chanceIn_at (pre : List (Nat × Bool)) (z : Nat) (b : Bool) (l : List (Nat × Bool)) :
    chanceIn (pre ++ (z, b) :: l) (pre.map Prod.snd) = z := by
  simp [chanceIn, List.getD]

theorem chanceIn_span (l : List (Nat × Bool)) (h : ∀ q ∈ l, 32 ≤ q.1 ∧ q.1 ≤ 65504) (p : List Bool) :
    32 ≤ chanceIn l p ∧ chanceIn l p ≤ 65504 := by
  unfold chanceIn
  rcases Nat.lt_or_ge p.length (l.map Prod.fst).length with hi | hi
  · simp only [List.getD, List.getElem?_eq_getElem hi, Option.getD_some, List.getElem_map]
    exact h _ (List.getElem_mem _)
  · simp [List.getD, List.getElem?_eq_none hi]

theorem encode_lane (l pre : List (Nat × Bool)) (e : Enc) :
    encodeRun (chanceIn (pre ++ l)) (pre.map Prod.snd) (l.map Prod.snd) e = encodeOf l e := by
  induction l generalizing pre e with
  | nil => rfl
  | cons q l ih =>
    obtain ⟨z, b⟩ := q
    simp only [List.map_cons, encodeRun, encodeOf, chanceIn_at]
    have := ih (pre ++ [(z, b)]) (bitE e z b)
    simpa using this

theorem decode_lane (s : List Nat) (l pre : List (Nat × Bool)) (d : Dec)
    (h : decodeRun (chanceIn (pre ++ l)) s (pre.map Prod.snd) l.length d = l.map Prod.snd) : Reads s l d := by
  induction l generalizing pre d with
  | nil => trivial
  | cons q l ih =>
    obtain ⟨z, b⟩ := q
    simp only [List.length_cons, decodeRun, List.map_cons, List.cons.injEq, chanceIn_at] at h
    obtain ⟨hb, hrest⟩ := h
    rw [hb] at hrest
    exact ⟨hb, ih (pre ++ [(z, b)]) _ (by simpa using hrest)⟩

/-- One stream reads its lane back from its bytes. -/
theorem lane_reads (l : List (Nat × Bool)) (h : ∀ q ∈ l, 32 ≤ q.1 ∧ q.1 ≤ 65504) :
    Reads (dropZeros (finish (encodeOf l start)).out.tail) l
      (decOpen (dropZeros (finish (encodeOf l start)).out.tail)) := by
  have hd := Range.decode_encode (chanceIn l) (chanceIn_span l h) (l.map Prod.snd)
  have he := encode_lane l [] start
  simp only [List.nil_append, List.map_nil] at he
  simp only [encode, decode, he, List.length_map] at hd
  exact decode_lane _ l [] _ (by simpa using hd)

theorem lane_span {Q M : Type} (L : Learner Q M) (w : Q → Nat) (k : Nat) (t : List (Q × Bool)) :
    ∀ (m : M), ∀ q ∈ lane L w k m t, 32 ≤ q.1 ∧ q.1 ≤ 65504 := by
  induction t with
  | nil => intro m q h; simp [lane] at h
  | cons x t ih =>
    obtain ⟨c, b⟩ := x
    intro m q h
    simp only [lane] at h
    split at h
    · rcases List.mem_cons.mp h with h | h
      · rw [h]; exact L.span m c
      · exact ih _ q h
    · exact ih _ q h

theorem trace_drives {Q M α : Type} [DecidableEq Q] (L : Learner Q M) (w : Q → Nat) (s : Nat → List Nat)
    (t : List (Q × Bool)) : ∀ (p : Prog Q α) (a : α) (m : M) (ds : Nat → Dec), follow p t = some a →
      (∀ k, Reads (s k) (lane L w k m t) (ds k)) → drive L w s m p ds = a := by
  induction t with
  | nil =>
    intro p a m ds h _
    cases p with
    | done x => simpa [follow, drive] using h
    | ask c k => simp [follow] at h
  | cons q t ih =>
    obtain ⟨c', b⟩ := q
    intro p a m ds h hr
    cases p with
    | done x => simp [follow] at h
    | ask c next =>
      simp only [follow] at h
      split at h
      · rename_i hc
        subst hc
        have h0 := hr (w c)
        simp only [lane, ↓reduceIte, Reads] at h0
        obtain ⟨hb, hrest⟩ := h0
        simp only [drive, hb]
        refine ih (next b) a _ _ h ?_
        intro k
        by_cases hk : k = w c
        · subst hk
          simpa [put] using hrest
        · have h1 := hr k
          have hk' : ¬ w c = k := fun e => hk e.symm
          simp only [lane, hk', ↓reduceIte] at h1
          simpa [put, hk] using h1
      · simp at h

/-- A decoder that follows a trace gives its answer from the coded bytes of the streams. -/
theorem streams_restore {Q M α : Type} [DecidableEq Q] (L : Learner Q M) (w : Q → Nat) (m : M) (p : Prog Q α)
    (t : List (Q × Bool)) (a : α) (h : follow p t = some a) :
    drive L w (coded L w m t) m p (opened (coded L w m t)) = a := by
  refine trace_drives L w _ t p a m _ h ?_
  intro k
  have := lane_reads (lane L w k m t) (lane_span L w k t m)
  simpa [opened, coded, code_lane] using this

/-- Whatever the bytes, the decoder ends at one of the program's ends. -/
theorem drive_every {Q M α : Type} (L : Learner Q M) (w : Q → Nat) (s : Nat → List Nat) (P : α → Prop) (I : Q → Prop)
    (p : Prog Q α) : ∀ (m : M) (ds : Nat → Dec), Every P I p → P (drive L w s m p ds) := by
  induction p with
  | done a => intro m ds h; exact h
  | ask c k ih => intro m ds h; exact ih _ _ _ (h.2 _)

/-- The questions that a decode asks over some bytes. -/
def asked {Q M α : Type} (L : Learner Q M) (w : Q → Nat) (s : Nat → List Nat) : M → Prog Q α → (Nat → Dec) → List Q
  | _, .done _, _ => []
  | m, .ask c k, ds => c ::
    asked L w s (L.learn m c (bitD (s (w c)) (ds (w c)) (L.chance m c)).2)
      (k (bitD (s (w c)) (ds (w c)) (L.chance m c)).2)
      (put ds (w c) (bitD (s (w c)) (ds (w c)) (L.chance m c)).1)

theorem asked_inside {Q M α : Type} (L : Learner Q M) (w : Q → Nat) (s : Nat → List Nat) (P : α → Prop) (I : Q → Prop)
    (p : Prog Q α) : ∀ (m : M) (ds : Nat → Dec), Every P I p → ∀ c ∈ asked L w s m p ds, I c := by
  induction p with
  | done a => intro m ds _ c hc; simp [asked] at hc
  | ask c k ih =>
    intro m ds h x hx
    simp only [asked, List.mem_cons] at hx
    rcases hx with hx | hx
    · rw [hx]; exact h.1
    · exact ih _ _ _ (h.2 _) x hx

/-! ## A length in unary, and the bits below a top bit -/

/-- `f` questions at most, from the length `l`. -/
def unary {Q : Type} (u : Nat → Q) : Nat → Nat → Prog Q Nat
  | 0, l => .done l
  | f + 1, l => .ask (u l) (fun b => if b then unary u f (l + 1) else .done l)

def unaryT {Q : Type} (u : Nat → Q) (size : Nat) : Nat → Nat → List (Q × Bool)
  | 0, _ => []
  | f + 1, l => (u l, decide (l < size)) :: (if l < size then unaryT u size f (l + 1) else [])

theorem unary_follow {Q : Type} [DecidableEq Q] (u : Nat → Q) (size f l : Nat) (h : l ≤ size) (hf : size ≤ l + f) :
    follow (unary u f l) (unaryT u size f l) = some size := by
  induction f generalizing l with
  | zero =>
    have : l = size := by omega
    simp [unary, unaryT, follow, this]
  | succ f ih =>
    by_cases hl : l < size
    · simp only [unary, unaryT, follow, hl, decide_true, ↓reduceIte]
      exact ih (l + 1) (by omega) (by omega)
    · have : l = size := by omega
      simp [unary, unaryT, follow, this]

theorem unary_every {Q : Type} (I : Q → Prop) (u : Nat → Q) (lo top : Nat) (hu : ∀ n, n < top → I (u n)) (f l : Nat)
    (h0 : lo ≤ l) (h : l + f ≤ top) : Every (fun r => lo ≤ r ∧ r ≤ top) I (unary u f l) := by
  induction f generalizing l with
  | zero => exact ⟨h0, by omega⟩
  | succ f ih =>
    refine ⟨hu l (by omega), fun b => ?_⟩
    cases b
    · exact ⟨h0, by omega⟩
    · exact ih (l + 1) (by omega) (by omega)

/-- The bits below the top one: two that a model prices, and the rest at even odds. `n` counts the bits left. -/
def low {Q : Type} (w : Nat → Nat → Q) (even : Q) (size : Nat) : Nat → Nat → Nat → Prog Q Nat
  | 0, _, d => .done d
  | n + 1, node, d =>
    if size - 2 - n < 2 then
      .ask (w size node) (fun b => low w even size n (2 * node + b.toNat) (2 * d + b.toNat))
    else .ask even (fun b => low w even size n node (2 * d + b.toNat))

def bitOf (v n : Nat) : Bool := v / 2 ^ n % 2 == 1

theorem bitOf_toNat (v n : Nat) : (bitOf v n).toNat = v / 2 ^ n % 2 := by
  unfold bitOf
  rcases Nat.mod_two_eq_zero_or_one (v / 2 ^ n) with h | h <;> simp [h]

def lowT {Q : Type} (w : Nat → Nat → Q) (even : Q) (size v : Nat) : Nat → Nat → List (Q × Bool)
  | 0, _ => []
  | n + 1, node =>
    if size - 2 - n < 2 then
      (w size node, bitOf v n) :: lowT w even size v n (2 * node + (bitOf v n).toNat)
    else (even, bitOf v n) :: lowT w even size v n node

theorem bits_join (d v n : Nat) : (2 * d + v / 2 ^ n % 2) * 2 ^ n + v % 2 ^ n = d * 2 ^ (n + 1) + v % 2 ^ (n + 1) := by
  rw [Nat.pow_succ, Nat.mod_mul, Nat.add_mul, Nat.mul_comm (v / 2 ^ n % 2) (2 ^ n),
    show 2 * d * 2 ^ n = d * (2 ^ n * 2) by rw [Nat.mul_comm 2 d, Nat.mul_assoc, Nat.mul_comm 2]]
  omega

theorem low_follow {Q : Type} [DecidableEq Q] (w : Nat → Nat → Q) (even : Q) (size v n node d : Nat) :
    follow (low w even size n node d) (lowT w even size v n node) = some (d * 2 ^ n + v % 2 ^ n) := by
  induction n generalizing node d with
  | zero => simp [low, lowT, follow, Nat.mod_one]
  | succ n ih =>
    unfold low lowT
    split <;> simp only [follow, ↓reduceIte, ih, bitOf_toNat, bits_join]

/-- The bits below the top bit give the value back. -/
theorem low_value {Q : Type} [DecidableEq Q] (w : Nat → Nat → Q) (even : Q) (size v : Nat) (h : 2 ^ (size - 1) ≤ v)
    (h' : v < 2 * 2 ^ (size - 1)) :
    follow (low w even size (size - 1) 1 1) (lowT w even size v (size - 1) 1) = some v := by
  rw [low_follow, Nat.one_mul, Nat.mod_eq_sub_mod h, Nat.mod_eq_of_lt (by omega)]
  congr 1
  omega

theorem toNat_le (b : Bool) : b.toNat ≤ 1 := by cases b <;> decide

theorem low_every {Q : Type} (I : Q → Prop) (w : Nat → Nat → Q) (even : Q) (he : I even) (top : Nat)
    (hw : ∀ n node, n < top → 1 ≤ node → node < 4 → I (w n node)) (size n node d : Nat) (hs : size < top)
    (hn : n + 1 ≤ size) (hp : 1 ≤ node) (h0 : size - 1 - n = 0 → node < 2) (h1 : size - 1 - n = 1 → node < 4) :
    Every (fun _ => True) I (low w even size n node d) := by
  induction n generalizing node d with
  | zero => trivial
  | succ n ih =>
    unfold low
    split
    · refine ⟨hw size node hs hp (by omega), fun b => ih _ _ (by omega) (by omega) ?_ ?_⟩
      · intro h; omega
      · intro h
        have := toNat_le b
        have := h0 (by omega)
        omega
    · exact ⟨he, fun b => ih _ _ (by omega) hp (by intro h; omega) (by intro h; omega)⟩

/-- The count of the bits of a value: `kcr_bit_length` and `kcr_bytes_bit_length`. -/
def bitLength : Nat → Nat → Nat
  | 0, _ => 0
  | n + 1, v => if v = 0 then 0 else 1 + bitLength n (v / 2)

theorem bitLength_spec (n v : Nat) (h : v < 2 ^ n) (hv : v ≠ 0) :
    1 ≤ bitLength n v ∧ 2 ^ (bitLength n v - 1) ≤ v ∧ v < 2 * 2 ^ (bitLength n v - 1) := by
  induction n generalizing v with
  | zero => simp at h; omega
  | succ n ih =>
    simp only [bitLength, hv, ↓reduceIte, Nat.add_sub_cancel_left]
    refine ⟨by omega, ?_⟩
    by_cases h2 : v / 2 = 0
    · have : bitLength n (v / 2) = 0 := by rw [h2]; cases n <;> simp [bitLength]
      rw [this, Nat.pow_zero]
      omega
    · obtain ⟨h3, h4, h5⟩ := ih (v / 2) (by rw [Nat.pow_succ] at h; omega) h2
      have hp : 2 ^ bitLength n (v / 2) = 2 ^ (bitLength n (v / 2) - 1) * 2 := by
        rw [← Nat.pow_succ]
        congr 1
        omega
      rw [hp]
      omega

theorem bitLength_le (n v b : Nat) (h : v < 2 ^ n) (hb : v < 2 ^ b) : bitLength n v ≤ b := by
  by_cases hv : v = 0
  · subst hv; cases n <;> simp [bitLength]
  · obtain ⟨_, h2, _⟩ := bitLength_spec n v h hv
    rcases Nat.lt_or_ge b (bitLength n v) with hl | hl
    · have := Nat.pow_le_pow_right (n := 2) (by omega) (show b ≤ bitLength n v - 1 by omega)
      omega
    · exact hl

end NoiseCatalog.Program
