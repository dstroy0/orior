/-!
# The head of a crystal

A crystal opens with 15 words. `krep_io.c` writes a mask first, and then the words that differ from a base. Each number
takes 7 bits a byte. This file models the writer, the reader, and the checks of the head.

- `read_put`: a number reads back from its bytes, whatever follows them.
- `put_length`: `krep_length_bytes` counts the bytes that `krep_length_put` writes.
- `parsed_put`: the head reads back against its base, whatever follows it.
- `head_most`: a head takes `KREP_CRYSTAL_HEAD_BYTES_MAX` bytes at most.
- `lanes_spec`: `krep_lanes` gives the product of the extent where it lies from 1 to 2^40, and 0 elsewhere.
- `ceil_no_wrap` and `table_starts`: in a head that the checks take, no sum passes 64 bits. The table of the ranks
  starts inside the stream.
- `basis_word`: the checks leave the basis word no bit without a name.

A number has one byte form alone. `read_only` proves that the reader takes no bytes but those that the writer writes.
`padded_refused` and `high_bits_refused` give a witness of each refusal. They are a number with a byte of 0 after it,
and a number past 64 bits.

A head keeps one choice, its mask. `parsed_form` proves that the mask and the words fix each byte of a head that
reads. The mask can name a word equal to its base's (`idle_word_reads`). The loads need that. A shard's first crystal
goes against a base of all 0, and the loads read it against its own head. `own_base` proves that this read is right.
-/

namespace NoiseCatalog.Head

/-! ## A number of 7 bits a byte -/

/-- The words of 64 bits. -/
def word : Nat := 18446744073709551616

/-- `krep_length_put`: the low 7 bits first, and 128 on each byte but the last. -/
def put : Nat → Nat → List Nat
  | 0, _ => []
  | n + 1, v => if v < 128 then [v] else (v % 128 + 128) :: put n (v / 128)

/-- The sum of the bytes' digits, and the bytes after them. `first` marks the first byte, the only one that ends a
number at 0. The last place takes 1 at most. None where the bytes or the places end first. -/
def digits : Bool → Nat → List Nat → Option (Nat × List Nat)
  | _, 0, _ => none
  | _, _ + 1, [] => none
  | first, n + 1, b :: bs =>
    if b < 128 then (if (first = true ∨ b ≠ 0) ∧ (n ≠ 0 ∨ b ≤ 1) then some (b, bs) else none)
    else (digits false n bs).map (fun r => (b % 128 + 128 * r.1, r.2))

/-- `krep_number_read`: 10 bytes at most, in a word that keeps its low 64 bits. -/
def read (bs : List Nat) : Option (Nat × List Nat) := (digits true 10 bs).map (fun r => (r.1 % word, r.2))

theorem digits_put (n v : Nat) (first : Bool) (rest : List Nat) (h : v < 2 * 128 ^ n) (hf : first = true ∨ v ≠ 0) :
    digits first (n + 1) (put (n + 1) v ++ rest) = some (v, rest) := by
  induction n generalizing v first with
  | zero =>
    rw [Nat.pow_zero] at h
    have hv : v < 128 := by omega
    have h1 : v ≤ 1 := by omega
    simp [put, digits, hv, hf, h1]
  | succ n ih =>
    rw [put]
    split
    · rename_i hv
      simp [digits, hv, hf]
    · rename_i hv
      have hdiv : v / 128 < 2 * 128 ^ n := by
        rw [Nat.pow_succ] at h
        omega
      have hb : ¬ (v % 128 + 128 < 128) := by omega
      have hr := ih (v / 128) false hdiv (Or.inr (by omega))
      rw [List.cons_append, digits, ite_eq_right hb, hr]
      simp only [Option.map_some, Option.some.injEq, Prod.mk.injEq, and_true]
      omega

/-- The digits take no bytes but those of `put`, and their sum fits. -/
theorem digits_only (n v : Nat) (first : Bool) (bs rest : List Nat) (hbs : ∀ b ∈ bs, b < 256)
    (h : digits first (n + 1) bs = some (v, rest)) :
    bs = put (n + 1) v ++ rest ∧ (first = true ∨ v ≠ 0) ∧ v < 2 * 128 ^ n := by
  induction n generalizing v first bs with
  | zero =>
    cases bs with
    | nil => simp [digits] at h
    | cons b bs =>
      rw [digits] at h
      split at h
      · rename_i hb
        split at h
        · rename_i hc
          simp only [Option.some.injEq, Prod.mk.injEq] at h
          obtain ⟨rfl, rfl⟩ := h
          have h1 : b ≤ 1 := by omega
          refine ⟨by simp [put, hb], hc.1, by rw [Nat.pow_zero]; omega⟩
        · simp at h
      · simp [digits] at h
  | succ n ih =>
    cases bs with
    | nil => simp [digits] at h
    | cons b bs =>
      rw [digits] at h
      have hp : 0 < 128 ^ n := Nat.pow_pos (by omega)
      split at h
      · rename_i hb
        split at h
        · rename_i hc
          simp only [Option.some.injEq, Prod.mk.injEq] at h
          obtain ⟨rfl, rfl⟩ := h
          refine ⟨by simp [put, hb], hc.1, by rw [Nat.pow_succ]; omega⟩
        · simp at h
      · rename_i hb
        have h256 := hbs b (by simp)
        cases hd : digits false (n + 1) bs with
        | none => simp [hd] at h
        | some r =>
          obtain ⟨q, tail⟩ := r
          simp only [hd, Option.map_some, Option.some.injEq, Prod.mk.injEq] at h
          obtain ⟨hv, rfl⟩ := h
          obtain ⟨h1, h2, h3⟩ := ih q false bs (fun x hx => hbs x (by simp [hx])) hd
          have hq : q ≠ 0 := by simpa using h2
          have hv128 : ¬ (v < 128) := by omega
          have hdiv : v / 128 = q := by omega
          have hmod : v % 128 + 128 = b := by omega
          refine ⟨?_, Or.inr (by omega), by rw [Nat.pow_succ]; omega⟩
          rw [put, ite_eq_right hv128, hdiv, hmod, List.cons_append, ← h1]

theorem word_places : word = 2 * 128 ^ 9 := by decide

/-- A number reads back from its bytes. -/
theorem read_put (v : Nat) (rest : List Nat) (h : v < word) : read (put 10 v ++ rest) = some (v, rest) := by
  unfold read
  rw [digits_put 9 v true rest (word_places ▸ h) (Or.inl rfl), Option.map_some, Nat.mod_eq_of_lt h]

/-- The bytes of a number that the reader takes are the bytes that the writer writes. -/
theorem read_only (bs : List Nat) (v : Nat) (rest : List Nat) (hbs : ∀ b ∈ bs, b < 256)
    (h : read bs = some (v, rest)) : bs = put 10 v ++ rest ∧ v < word := by
  unfold read at h
  cases hd : digits true 10 bs with
  | none => simp [hd] at h
  | some r =>
    obtain ⟨q, tail⟩ := r
    simp only [hd, Option.map_some, Option.some.injEq, Prod.mk.injEq] at h
    obtain ⟨hv, rfl⟩ := h
    obtain ⟨h1, _, h3⟩ := digits_only 9 q true bs tail hbs hd
    rw [← word_places] at h3
    rw [Nat.mod_eq_of_lt h3] at hv
    subst hv
    exact ⟨h1, h3⟩

/-- The loop of `krep_length_bytes`. -/
def lengthOf : Nat → Nat → Nat
  | 0, _ => 0
  | n + 1, v => if v / 128 = 0 then 1 else 1 + lengthOf n (v / 128)

theorem put_length (n v : Nat) : (put n v).length = lengthOf n v := by
  induction n generalizing v with
  | zero => rfl
  | succ n ih =>
    unfold put lengthOf
    by_cases hv : v < 128
    · have : v / 128 = 0 := by omega
      simp [hv, this]
    · have : ¬ (v / 128 = 0) := by omega
      simp only [hv, this, ↓reduceIte, List.length_cons, ih]
      omega

theorem put_most (n v : Nat) : (put n v).length ≤ n := by
  induction n generalizing v with
  | zero => simp [put]
  | succ n ih =>
    unfold put
    split
    · simp
    · have := ih (v / 128)
      simp only [List.length_cons]
      omega

/-! ## The mask -/

/-- The mask of a list of flags, the first in the lowest bit. -/
def maskOf : List Bool → Nat
  | [] => 0
  | b :: bs => (if b then 1 else 0) + 2 * maskOf bs

/-- The first `n` bits of a mask. -/
def flagsOf : Nat → Nat → List Bool
  | 0, _ => []
  | n + 1, m => (m % 2 == 1) :: flagsOf n (m / 2)

theorem flags_mask (bs : List Bool) : flagsOf bs.length (maskOf bs) = bs := by
  induction bs with
  | nil => rfl
  | cons b bs ih =>
    have h1 : ((if b then 1 else 0) + 2 * maskOf bs) / 2 = maskOf bs := by split <;> omega
    have h2 : (((if b then 1 else 0) + 2 * maskOf bs) % 2 == 1) = b := by
      cases b
      · simp only [Bool.false_eq_true, ↓reduceIte, beq_eq_false_iff_ne]
        omega
      · simp only [↓reduceIte, beq_iff_eq]
        omega
    simp only [List.length_cons, maskOf, flagsOf, h1, h2, ih]

theorem mask_lt (bs : List Bool) : maskOf bs < 2 ^ bs.length := by
  induction bs with
  | nil => simp [maskOf]
  | cons b bs ih =>
    simp only [maskOf, List.length_cons, Nat.pow_succ]
    split <;> omega

/-! ## The head -/

/-- `krep_head_mask` from word `i` on: a word that differs from the base's, and the bits word (word 4) in each case. -/
def flags : Nat → List Nat → List Nat → List Bool
  | i, h :: hs, b :: bs => (h != b || i == 4) :: flags (i + 1) hs bs
  | _, _, _ => []

/-- The words that the flags name. -/
def putWords : List Bool → List Nat → List Nat
  | f :: fs, h :: hs => (if f then put 10 h else []) ++ putWords fs hs
  | _, _ => []

/-- The words from their bytes, and the base's word where the flags name none. -/
def readWords : List Bool → List Nat → List Nat → Option (List Nat × List Nat)
  | f :: fs, b :: bs, bytes =>
    match (if f then read bytes else some (b, bytes)) with
    | none => none
    | some (w, rest) => (readWords fs bs rest).map (fun r => (w :: r.1, r.2))
  | _, _, bytes => some ([], bytes)

/-- `krep_head_put`. -/
def putHead (head base : List Nat) : List Nat :=
  put 10 (maskOf (flags 0 head base)) ++ putWords (flags 0 head base) head

/-- `krep_head_parsed`: none where the mask names a word past the head, or leaves out the bits. -/
def parsed (base bytes : List Nat) : Option (List Nat × List Nat) :=
  match read bytes with
  | none => none
  | some (mask, rest) =>
    if mask / 2 ^ 15 = 0 ∧ mask / 2 ^ 4 % 2 = 1 then readWords (flagsOf 15 mask) base rest else none

theorem flags_length (i : Nat) (head base : List Nat) (h : head.length = base.length) :
    (flags i head base).length = head.length := by
  induction head generalizing i base with
  | nil => simp [flags]
  | cons w ws ih =>
    cases base with
    | nil => simp at h
    | cons b bs => simp only [flags, List.length_cons, ih (i + 1) bs (by simpa using h)]

theorem readWords_put (i : Nat) (head base rest : List Nat) (h : head.length = base.length)
    (hw : ∀ w ∈ head, w < word) :
    readWords (flags i head base) base (putWords (flags i head base) head ++ rest) = some (head, rest) := by
  induction head generalizing i base with
  | nil =>
    cases base with
    | nil => rfl
    | cons b bs => simp at h
  | cons w ws ih =>
    cases base with
    | nil => simp at h
    | cons b bs =>
      have hi := ih (i + 1) bs (by simpa using h) (fun x hx => hw x (by simp [hx]))
      simp only [flags, putWords, readWords, List.append_assoc]
      cases hf : (w != b || i == 4) with
      | true => simp only [↓reduceIte, read_put w _ (hw w (by simp)), hi, Option.map_some]
      | false =>
        have hwb : w = b := by
          simp only [Bool.or_eq_false_iff, bne_eq_false_iff_eq] at hf
          exact hf.1
        simp only [Bool.false_eq_true, ↓reduceIte, List.nil_append, hi, Option.map_some, hwb]

/-- The mask of a whole head names the bits. -/
theorem mask_bits (head base : List Nat) (hh : head.length = 15) (hb : base.length = 15) :
    maskOf (flags 0 head base) / 2 ^ 4 % 2 = 1 := by
  match head, base, hh, hb with
  | _ :: _ :: _ :: _ :: _ :: hs, _ :: _ :: _ :: _ :: _ :: bs, _, _ =>
    simp only [flags, maskOf, Nat.reduceAdd, beq_self_eq_true, Bool.or_true, ↓reduceIte]
    generalize maskOf (flags 5 hs bs) = m
    repeat' split
    all_goals omega

/-- The head reads back against its base, whatever follows it. -/
theorem parsed_put (head base rest : List Nat) (hh : head.length = 15) (hb : base.length = 15)
    (hw : ∀ w ∈ head, w < word) : parsed base (putHead head base ++ rest) = some (head, rest) := by
  have hl : (flags 0 head base).length = 15 := by rw [flags_length 0 head base (by omega), hh]
  have hm := mask_lt (flags 0 head base)
  have hf := flags_mask (flags 0 head base)
  rw [hl] at hm hf
  have hmw : maskOf (flags 0 head base) < word := Nat.lt_trans hm (by decide)
  unfold parsed putHead
  rw [List.append_assoc, read_put _ _ hmw]
  simp only [Nat.div_eq_of_lt hm, mask_bits head base hh hb, and_self, ↓reduceIte, hf,
    readWords_put 0 head base rest (by omega) hw]

/-- The words that the reader takes under some flags are the bytes that the writer puts under them. -/
theorem readWords_only (fs : List Bool) (base bytes hs rest : List Nat) (hl : fs.length = base.length)
    (hbs : ∀ b ∈ bytes, b < 256) (h : readWords fs base bytes = some (hs, rest)) :
    bytes = putWords fs hs ++ rest ∧ hs.length = base.length := by
  induction fs generalizing base bytes hs with
  | nil =>
    cases base with
    | nil =>
      simp only [readWords, Option.some.injEq, Prod.mk.injEq] at h
      obtain ⟨rfl, rfl⟩ := h
      simp [putWords]
    | cons b bs => simp at hl
  | cons f fs ih =>
    cases base with
    | nil => simp at hl
    | cons b bs =>
      have hl' : fs.length = bs.length := by simpa using hl
      rw [readWords] at h
      cases f with
      | true =>
        simp only [↓reduceIte] at h
        cases hr : read bytes with
        | none => simp [hr] at h
        | some r =>
          obtain ⟨w, tail⟩ := r
          have h1 := (read_only bytes w tail hbs hr).1
          have htail : ∀ x ∈ tail, x < 256 := fun x hx => hbs x (by rw [h1]; simp [hx])
          simp only [hr] at h
          cases hw : readWords fs bs tail with
          | none => simp [hw] at h
          | some q =>
            obtain ⟨ws, last⟩ := q
            simp only [hw, Option.map_some, Option.some.injEq, Prod.mk.injEq] at h
            obtain ⟨rfl, rfl⟩ := h
            obtain ⟨h2, h3⟩ := ih bs tail ws hl' htail hw
            refine ⟨?_, by simp [h3]⟩
            simp only [putWords, ↓reduceIte, List.append_assoc]
            rw [← h2]
            exact h1
      | false =>
        simp only [Bool.false_eq_true, ↓reduceIte] at h
        cases hw : readWords fs bs bytes with
        | none => simp [hw] at h
        | some q =>
          obtain ⟨ws, last⟩ := q
          simp only [hw, Option.map_some, Option.some.injEq, Prod.mk.injEq] at h
          obtain ⟨rfl, rfl⟩ := h
          obtain ⟨h2, h3⟩ := ih bs bytes ws hl' hbs hw
          refine ⟨?_, by simp [h3]⟩
          simpa [putWords] using h2

theorem flagsOf_length (n m : Nat) : (flagsOf n m).length = n := by
  induction n generalizing m with
  | zero => rfl
  | succ n ih => simp [flagsOf, ih]

/-- The mask and the words fix each byte of a head that the reader takes. -/
theorem parsed_form (base bytes head rest : List Nat) (hb : base.length = 15) (hbs : ∀ b ∈ bytes, b < 256)
    (h : parsed base bytes = some (head, rest)) :
    ∃ mask, mask < 2 ^ 15 ∧ bytes = put 10 mask ++ (putWords (flagsOf 15 mask) head ++ rest) ∧ head.length = 15 := by
  unfold parsed at h
  cases hr : read bytes with
  | none => simp [hr] at h
  | some r =>
    obtain ⟨mask, tail⟩ := r
    have h1 := (read_only bytes mask tail hbs hr).1
    have htail : ∀ x ∈ tail, x < 256 := fun x hx => hbs x (by rw [h1]; simp [hx])
    simp only [hr] at h
    split at h
    · rename_i hc
      obtain ⟨h2, h3⟩ := readWords_only _ base tail head rest (by rw [flagsOf_length, hb]) htail h
      refine ⟨mask, by omega, ?_, by rw [h3, hb]⟩
      rw [← h2]
      exact h1
    · simp at h

theorem readWords_own (fs : List Bool) (head rest : List Nat) (hl : fs.length = head.length)
    (hw : ∀ w ∈ head, w < word) : readWords fs head (putWords fs head ++ rest) = some (head, rest) := by
  induction fs generalizing head with
  | nil =>
    cases head with
    | nil => rfl
    | cons h hs => simp at hl
  | cons f fs ih =>
    cases head with
    | nil => simp at hl
    | cons h hs =>
      have hi := ih hs (by simpa using hl) (fun x hx => hw x (by simp [hx]))
      cases f with
      | true =>
        simp only [putWords, readWords, ↓reduceIte, List.append_assoc, read_put h _ (hw h (by simp)), hi,
          Option.map_some]
      | false =>
        simp only [putWords, readWords, Bool.false_eq_true, ↓reduceIte, List.nil_append, hi, Option.map_some]

/-- A head that went against any base reads back against its own words. A shard's first crystal reads so. -/
theorem own_base (head base rest : List Nat) (hh : head.length = 15) (hb : base.length = 15)
    (hw : ∀ w ∈ head, w < word) : parsed head (putHead head base ++ rest) = some (head, rest) := by
  have hl : (flags 0 head base).length = 15 := by rw [flags_length 0 head base (by omega), hh]
  have hm := mask_lt (flags 0 head base)
  have hf := flags_mask (flags 0 head base)
  rw [hl] at hm hf
  have hmw : maskOf (flags 0 head base) < word := Nat.lt_trans hm (by decide)
  unfold parsed putHead
  rw [List.append_assoc, read_put _ _ hmw]
  simp only [Nat.div_eq_of_lt hm, mask_bits head base hh hb, and_self, ↓reduceIte, hf]
  exact readWords_own _ head rest (by omega) hw

theorem putWords_most (fs : List Bool) (hs : List Nat) : (putWords fs hs).length ≤ 10 * hs.length := by
  induction hs generalizing fs with
  | nil => cases fs <;> simp [putWords]
  | cons h hs ih =>
    cases fs with
    | nil => simp [putWords]
    | cons f fs =>
      have h1 := ih fs
      have h2 := put_most 10 h
      simp only [putWords, List.length_append, List.length_cons]
      split
      · omega
      · simp only [List.length_nil]
        omega

/-- `KREP_CRYSTAL_HEAD_BYTES_MAX`: the mask and 15 words, 10 bytes each. -/
theorem head_most (head base : List Nat) (hh : head.length = 15) : (putHead head base).length ≤ 160 := by
  have h1 := put_most 10 (maskOf (flags 0 head base))
  have h2 := putWords_most (flags 0 head base) head
  unfold putHead
  rw [List.length_append]
  omega

/-! ## The checks -/

/-- The loop of `krep_lanes` under a cap, 2^40 in the C. The test divides, and so no product passes the cap. -/
def lanesFrom (cap : Nat) : Nat → List Nat → Nat
  | lanes, [] => lanes
  | lanes, e :: es => if e = 0 ∨ cap < e ∨ cap / e < lanes then 0 else lanesFrom cap (lanes * e) es

/-- The product of an extent. -/
def product : List Nat → Nat
  | [] => 1
  | e :: es => e * product es

theorem lanes_most (cap lanes : Nat) (es : List Nat) (h : lanes ≤ cap) : lanesFrom cap lanes es ≤ cap := by
  induction es generalizing lanes with
  | nil => exact h
  | cons e es ih =>
    unfold lanesFrom
    split
    · omega
    · rename_i hno
      have he : 0 < e := by omega
      exact ih _ ((Nat.le_div_iff_mul_le he).mp (by omega))

/-- The loop gives the product where that lies from 1 to the cap, and 0 elsewhere. -/
theorem lanes_spec (cap lanes : Nat) (es : List Nat) (h0 : 0 < lanes) :
    lanesFrom cap lanes es = if es = [] ∨ (0 < product es ∧ lanes * product es ≤ cap) then lanes * product es else 0 := by
  induction es generalizing lanes with
  | nil => simp [lanesFrom, product]
  | cons e es ih =>
    have hassoc : lanes * (e * product es) = lanes * e * product es := (Nat.mul_assoc _ _ _).symm
    simp only [lanesFrom, product, reduceCtorEq, false_or]
    rcases Nat.eq_zero_or_pos e with he | he
    · subst he
      simp
    · by_cases hfit : lanes * e ≤ cap
      · have hdiv : lanes ≤ cap / e := (Nat.le_div_iff_mul_le he).mpr hfit
        have hecap : e ≤ cap := Nat.le_trans (Nat.le_mul_of_pos_left e h0) hfit
        have hno : ¬ (e = 0 ∨ cap < e ∨ cap / e < lanes) := by omega
        rw [ite_eq_right hno, ih (lanes * e) (Nat.mul_pos h0 he), hassoc]
        have hiff : (es = [] ∨ (0 < product es ∧ lanes * e * product es ≤ cap)) ↔
            (0 < e * product es ∧ lanes * e * product es ≤ cap) := by
          constructor
          · rintro (rfl | ⟨hp, hc⟩)
            · simp only [product, Nat.mul_one]
              exact ⟨he, hfit⟩
            · exact ⟨Nat.mul_pos he hp, hc⟩
          · rintro ⟨hp, hc⟩
            exact Or.inr ⟨Nat.pos_of_mul_pos_left hp, hc⟩
        simp only [hiff]
      · have hyes : e = 0 ∨ cap < e ∨ cap / e < lanes := by
          rcases Nat.lt_or_ge (cap / e) lanes with h | h
          · exact Or.inr (Or.inr h)
          · exact absurd ((Nat.le_div_iff_mul_le he).mp h) hfit
        rw [ite_eq_left hyes, ite_eq_right]
        rintro ⟨hp, hc⟩
        have hpp : 0 < product es := Nat.pos_of_mul_pos_left hp
        rw [hassoc] at hc
        exact hfit (Nat.le_trans (Nat.le_mul_of_pos_right _ hpp) hc)

/-- The checks of `krep_crystal_head_from` on the bits and the ranks. The sums wrap at 64 bits, as the C's do. -/
def Ranked (lanes bits ranks rankBits element basis : Nat) : Prop :=
  0 < lanes ∧ lanes ≤ 2 ^ 40 ∧ bits ≤ 64 * lanes ∧
    if ranks = 0 then rankBits = 0
    else ranks ≤ 65536 ∧ 4 ≤ element ∧ basis = 0 ∧ rankBits ≠ 0 ∧ rankBits ≤ bits ∧
      32 * ((rankBits + 31) % word / 32) < bits

/-- In a head that the checks take, the counts of chunks and limbs come from sums that stay in a word. -/
theorem ceil_no_wrap (lanes bits ranks rankBits element basis : Nat)
    (h : Ranked lanes bits ranks rankBits element basis) :
    bits ≤ 2 ^ 46 ∧ (bits + 32767) % word = bits + 32767 ∧ (rankBits + 31) % word = rankBits + 31 := by
  obtain ⟨_, h2, h3, h4⟩ := h
  have hb : bits ≤ 2 ^ 46 := by omega
  have hr : rankBits ≤ bits := by
    split at h4
    · omega
    · exact h4.2.2.2.2.1
  refine ⟨hb, Nat.mod_eq_of_lt ?_, Nat.mod_eq_of_lt ?_⟩
  · unfold word
    omega
  · unfold word
    omega

/-- The table starts at the limb after the ranks: past their last bit, and before the end of the stream. -/
theorem table_starts (lanes bits ranks rankBits element basis : Nat)
    (h : Ranked lanes bits ranks rankBits element basis) (hr : ranks ≠ 0) :
    rankBits ≤ 32 * ((rankBits + 31) / 32) ∧ 32 * ((rankBits + 31) / 32) < rankBits + 32 ∧
      32 * ((rankBits + 31) / 32) < bits := by
  have hw := (ceil_no_wrap lanes bits ranks rankBits element basis h).2.2
  obtain ⟨_, _, _, h4⟩ := h
  rw [ite_eq_right hr, hw] at h4
  exact ⟨by omega, by omega, h4.2.2.2.2.2⟩

/-- The checks on the basis word: its rule, its form, the bits that name nothing, and its crystal. -/
def Based (last basis : Nat) : Prop :=
  basis % 256 ≤ last ∧ basis / 65536 % 65536 = 0 ∧ basis / 256 % 256 ≤ 3 ∧
    if basis % 256 ≠ 0 then basis / 256 % 256 = 0 else basis / 4294967296 = 0

/-- The basis word is its rule, its form and its crystal, with no other bit. One of the form and the rule is 0, and a
word of no rule names no crystal. -/
theorem basis_word (last basis : Nat) (h : Based last basis) :
    basis = basis % 256 + 256 * (basis / 256 % 256) + 4294967296 * (basis / 4294967296) ∧
      (basis % 256 = 0 ∨ basis / 256 % 256 = 0) ∧ (basis % 256 = 0 → basis < 1024) := by
  obtain ⟨_, h2, h3, h4⟩ := h
  split at h4 <;> refine ⟨by omega, by omega, by omega⟩

/-! ## Rows that the C repeats (utils/test/includes/file_defs/krep/krep_head_check.c) -/

/-- A base of a crystal file. -/
def none15 : List Nat := List.replicate 15 0

/-- A head of 512 rows and 640 columns: 4 bytes for the extent, and 1 for a small word. -/
def headRow : List Nat := [1, 1, 512, 640, 300, 0, 0, 2, 2, 31097, 1, 0, 0, 0, 0]

theorem head_row : putHead headRow none15 =
    [159, 15, 1, 1, 128, 4, 128, 5, 172, 2, 2, 2, 249, 242, 1, 1] ∧
      parsed none15 (putHead headRow none15) = some (headRow, []) := by decide

/-- Against itself as the base, a head takes its mask and its bits alone. -/
theorem same_row : putHead headRow headRow = [16, 172, 2] := by decide

/-- The reader refuses a byte of 0 after a number's bytes, and takes a number of one byte of 0. -/
theorem padded_refused : read [5] = some (5, []) ∧ read [133, 0] = none ∧ read [0] = some (0, []) := by decide

/-- The tenth byte holds one bit of a 64-bit word, and the reader refuses the others. -/
theorem high_bits_refused :
    read [128, 128, 128, 128, 128, 128, 128, 128, 128, 2] = none ∧
      read [128, 128, 128, 128, 128, 128, 128, 128, 128, 1] = some (9223372036854775808, []) := by decide

/-- A mask that names a word equal to its base's reads as the same head. -/
theorem idle_word_reads : parsed headRow [17, 1, 172, 2] = parsed headRow (putHead headRow headRow) := by decide

/-- The reader refuses a mask that leaves out the bits, one that names word 15, and bytes that end inside a word. -/
theorem refused_rows : parsed none15 [1, 1] = none ∧ parsed none15 [144, 128, 2, 1] = none ∧
    parsed none15 [16, 172] = none := by decide

/-- The extents at the cap of 2^40, one past it, and one with a side of 0. -/
theorem lanes_rows : lanesFrom (2 ^ 40) 1 [2 ^ 10, 2 ^ 10, 2 ^ 10, 2 ^ 10] = 2 ^ 40 ∧
    lanesFrom (2 ^ 40) 1 [2, 2 ^ 10, 2 ^ 20, 2 ^ 10] = 0 ∧ lanesFrom (2 ^ 40) 1 [1, 0, 5, 5] = 0 := by decide

end NoiseCatalog.Head
