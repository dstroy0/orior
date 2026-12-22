/-
orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
-/
import NoiseCatalog.Bytes
import NoiseCatalog.Shard

/-!
# The construction set of a parent

A construction set holds what writes a parent's file around its samples: six tables, the names of the members and
their side bytes. `krep_io.c` lays them in one run of bytes, and the byte form of kcr codes that run. This file models
the writer and the reader.

- `set_back`: a set reads back as the tables, names and side bytes that the writer took.
- `set_only`: each file that the reader takes is the writer's own head, before a code of the writer's own run.
- `coded_back`: the same over the coder of Bytes.lean, for any parse and any model.
- `stopped_refused` and `longer_refused`: a set that lost its last bytes, or that has more, does not read.
- `fit_holds`: the check of the room holds in each case, once the code gives its count of bytes.
- `raw_fits`: no sum of the counts passes 64 bits.
- `members_back`: where the starts are the sums of the lengths, each member's bytes come back.
- `starts_rise`: the starts that the writers make rise, and so the reader takes them.
- `inside` and `named_inside`: in each set that reads, each member and each name lies inside its bytes.
- `crooked_refused`: a witness of a set whose starts fall. The reader once took it, and arto then read outside the bytes.
-/

namespace NoiseCatalog.Construction

open NoiseCatalog.Head NoiseCatalog.Shard

/-! ## Words of 8 bytes -/

/-- A number in some bytes, the low byte first. -/
def bytesOf : Nat → Nat → List Nat
  | 0, _ => []
  | n + 1, v => v % 256 :: bytesOf n (v / 256)

theorem bytesOf_length (n v : Nat) : (bytesOf n v).length = n := by
  induction n generalizing v with
  | zero => rfl
  | succ n ih => simp [bytesOf, ih]

theorem value_bytesOf (n v : Nat) (h : v < 256 ^ n) : value (bytesOf n v) = v := by
  induction n generalizing v with
  | zero =>
    simp only [Nat.pow_zero] at h
    simp only [bytesOf, value]
    omega
  | succ n ih =>
    have h1 : v / 256 < 256 ^ n := by
      rw [Nat.pow_succ] at h
      omega
    simp only [bytesOf, value, ih _ h1]
    omega

theorem bytesOf_value (bs : List Nat) (h : ∀ b ∈ bs, b < 256) : bytesOf bs.length (value bs) = bs := by
  induction bs with
  | nil => rfl
  | cons b bs ih =>
    have hb := h b (by simp)
    have hi := ih (fun x hx => h x (by simp [hx]))
    have h1 : (b + 256 * value bs) % 256 = b := by omega
    have h2 : (b + 256 * value bs) / 256 = value bs := by omega
    simp only [List.length_cons, value, bytesOf, h1, h2, hi]

theorem value_lt (bs : List Nat) (h : ∀ b ∈ bs, b < 256) : value bs < 256 ^ bs.length := by
  induction bs with
  | nil => simp [value]
  | cons b bs ih =>
    have hb := h b (by simp)
    have hi := ih (fun x hx => h x (by simp [hx]))
    simp only [value, List.length_cons, Nat.pow_succ]
    omega

theorem word_bytes : (256 : Nat) ^ 8 = word := by decide

/-- `krep_words_write`. -/
def putTable : List Nat → List Nat
  | [] => []
  | w :: ws => bytesOf 8 w ++ putTable ws

theorem putTable_length (ws : List Nat) : (putTable ws).length = 8 * ws.length := by
  induction ws with
  | nil => rfl
  | cons w ws ih =>
    simp only [putTable, List.length_append, bytesOf_length, ih, List.length_cons]
    omega

/-- `krep_words_read`: some words, and the bytes after them. None where the bytes end first. -/
def readTable : Nat → List Nat → Option (List Nat × List Nat)
  | 0, bs => some ([], bs)
  | n + 1, bs =>
    if 8 ≤ bs.length then (readTable n (bs.drop 8)).map (fun r => (value (bs.take 8) :: r.1, r.2)) else none

theorem readTable_put (ws rest : List Nat) (h : ∀ w ∈ ws, w < word) :
    readTable ws.length (putTable ws ++ rest) = some (ws, rest) := by
  induction ws with
  | nil => rfl
  | cons w ws ih =>
    have hw := value_bytesOf 8 w (by rw [word_bytes]; exact h w (by simp))
    have hl := bytesOf_length 8 w
    have h8 : 8 ≤ (bytesOf 8 w ++ (putTable ws ++ rest)).length := by
      rw [List.length_append, hl]
      omega
    have ht : (bytesOf 8 w ++ (putTable ws ++ rest)).take 8 = bytesOf 8 w :=
      List.take_left' hl
    have hd : (bytesOf 8 w ++ (putTable ws ++ rest)).drop 8 = putTable ws ++ rest :=
      List.drop_left' hl
    simp only [List.length_cons, putTable, readTable, List.append_assoc]
    rw [ite_eq_left h8, ht, hd, hw, ih (fun x hx => h x (by simp [hx]))]
    rfl

theorem readTable_only (n : Nat) (bs ws rest : List Nat) (hb : ∀ b ∈ bs, b < 256)
    (h : readTable n bs = some (ws, rest)) :
    bs = putTable ws ++ rest ∧ ws.length = n ∧ ∀ w ∈ ws, w < word := by
  induction n generalizing bs ws with
  | zero =>
    simp only [readTable, Option.some.injEq, Prod.mk.injEq] at h
    obtain ⟨rfl, rfl⟩ := h
    simp [putTable]
  | succ n ih =>
    rw [readTable] at h
    split at h
    · rename_i h8
      cases hr : readTable n (bs.drop 8) with
      | none => simp [hr] at h
      | some r =>
        obtain ⟨ws', last⟩ := r
        simp only [hr, Option.map_some, Option.some.injEq, Prod.mk.injEq] at h
        obtain ⟨rfl, rfl⟩ := h
        obtain ⟨h1, h2, h3⟩ := ih (bs.drop 8) ws' (fun b hb' => hb b (List.mem_of_mem_drop hb')) hr
        have ht : ∀ b ∈ bs.take 8, b < 256 := fun b hb' => hb b (List.mem_of_mem_take hb')
        have hl : (bs.take 8).length = 8 := by rw [List.length_take]; omega
        have hv := bytesOf_value _ ht
        have hlt := value_lt _ ht
        rw [hl] at hv hlt
        refine ⟨?_, by simp [h2], ?_⟩
        · simp only [putTable, List.append_assoc]
          rw [hv, ← h1, List.take_append_drop]
        · intro w hw
          cases List.mem_cons.mp hw with
          | inl hw => rw [hw, ← word_bytes]; exact hlt
          | inr hw => exact h3 w hw
    · simp at h

/-! ## Starts that rise -/

/-- `krep_starts_rise`: no start passes the one after it. -/
def rises : List Nat → Bool
  | a :: b :: starts => decide (a ≤ b) && rises (b :: starts)
  | _ => true

theorem rises_next (starts : List Nat) (h : rises starts = true) (i : Nat) (hi : i + 1 < starts.length) :
    starts.getD i 0 ≤ starts.getD (i + 1) 0 := by
  induction starts generalizing i with
  | nil => simp at hi
  | cons a starts ih =>
    cases starts with
    | nil => simp at hi
    | cons b starts =>
      simp only [rises, Bool.and_eq_true, decide_eq_true_eq] at h
      cases i with
      | zero => exact h.1
      | succ i =>
        have hn := ih h.2 i (by simpa using hi)
        simpa only [List.getD_cons_succ] using hn

theorem rises_last (starts : List Nat) (n : Nat) (hl : starts.length = n + 1) (h : rises starts = true) (i : Nat)
    (hi : i ≤ n) : starts.getD i 0 ≤ starts.getD n 0 := by
  have step : ∀ k, i + k ≤ n → starts.getD i 0 ≤ starts.getD (i + k) 0 := by
    intro k
    induction k with
    | zero => intro _; exact Nat.le_refl _
    | succ k ih =>
      intro hk
      exact Nat.le_trans (ih (by omega)) (rises_next starts h (i + k) (by omega))
  have := step (n - i) (by omega)
  rwa [show i + (n - i) = n by omega] at this

/-! ## The set -/

/-- `EngineSideBytes`: a word of each table for a member, one start more in each table of starts, the names and the
side bytes. -/
structure Side where
  pixelAt : List Nat
  pixelStored : List Nat
  byteStart : List Nat
  nameStart : List Nat
  crcs : List Nat
  sizes : List Nat
  names : List Nat
  bytes : List Nat
deriving DecidableEq, Repr

/-- The members of a set. -/
def Side.leaves (s : Side) : Nat := s.pixelAt.length

/-- What the reader makes sure of, and what the writer needs. These are the counts, the last start of each table, starts
that rise, and words of 64 bits. -/
structure Shape (s : Side) : Prop where
  some : 0 < s.leaves
  few : s.leaves < 2 ^ 40
  namesFew : s.names.length < 2 ^ 48
  bytesFew : s.bytes.length < 2 ^ 48
  stored : s.pixelStored.length = s.leaves
  starts : s.byteStart.length = s.leaves + 1
  named : s.nameStart.length = s.leaves + 1
  checked : s.crcs.length = s.leaves
  sized : s.sizes.length = s.leaves
  bytesEnd : s.byteStart.getD s.leaves 0 = s.bytes.length
  namesEnd : s.nameStart.getD s.leaves 0 = s.names.length
  bytesRise : rises s.byteStart = true
  namesRise : rises s.nameStart = true
  words : ∀ w ∈ s.pixelAt ++ s.pixelStored ++ s.byteStart ++ s.nameStart ++ s.crcs ++ s.sizes, w < word

/-- `krep_members_put`: the run of bytes that the coder takes. -/
def laid (s : Side) : List Nat :=
  putTable s.pixelAt ++ (putTable s.pixelStored ++ (putTable s.byteStart ++ (putTable s.nameStart ++
    (putTable s.crcs ++ (putTable s.sizes ++ (s.names ++ s.bytes))))))

/-- `krep_members_raw`: 8 bytes for each of 6 words a member and 2 more, then the names and the side bytes. -/
def raw (leaves names bytes : Nat) : Nat := 8 * (6 * leaves + 2) + names + bytes

theorem laid_length (s : Side) (h : Shape s) : (laid s).length = raw s.leaves s.names.length s.bytes.length := by
  have h1 := h.stored
  have h2 := h.starts
  have h3 := h.named
  have h4 := h.checked
  have h5 := h.sized
  have h6 : s.pixelAt.length = s.leaves := rfl
  simp only [laid, List.length_append, putTable_length, raw]
  omega

/-- No sum of the counts passes 64 bits. -/
theorem raw_fits (leaves names bytes : Nat) (h1 : leaves < 2 ^ 40) (h2 : names < 2 ^ 48) (h3 : bytes < 2 ^ 48) :
    raw leaves names bytes < word := by
  unfold raw word
  omega

/-- `krep_members_read` over a run of the head's count of bytes. -/
def readMembers (leaves names bytes : Nat) (run : List Nat) : Option Side :=
  match readTable leaves run with
  | none => none
  | some (pixelAt, r1) =>
    match readTable leaves r1 with
    | none => none
    | some (pixelStored, r2) =>
      match readTable (leaves + 1) r2 with
      | none => none
      | some (byteStart, r3) =>
        match readTable (leaves + 1) r3 with
        | none => none
        | some (nameStart, r4) =>
          if byteStart.getD leaves 0 = bytes ∧ nameStart.getD leaves 0 = names ∧ rises byteStart = true ∧
              rises nameStart = true then
            match readTable leaves r4 with
            | none => none
            | some (crcs, r5) =>
              match readTable leaves r5 with
              | none => none
              | some (sizes, r6) =>
                if r6.length = names + bytes then
                  some ⟨pixelAt, pixelStored, byteStart, nameStart, crcs, sizes, r6.take names, r6.drop names⟩
                else none
          else none

theorem readMembers_put (s : Side) (h : Shape s) :
    readMembers s.leaves s.names.length s.bytes.length (laid s) = some s := by
  have hw := h.words
  simp only [List.mem_append] at hw
  have t1 := readTable_put s.pixelAt (putTable s.pixelStored ++ (putTable s.byteStart ++ (putTable s.nameStart ++
    (putTable s.crcs ++ (putTable s.sizes ++ (s.names ++ s.bytes)))))) (fun w hx => hw w (by simp [hx]))
  have t2 := readTable_put s.pixelStored (putTable s.byteStart ++ (putTable s.nameStart ++
    (putTable s.crcs ++ (putTable s.sizes ++ (s.names ++ s.bytes))))) (fun w hx => hw w (by simp [hx]))
  have t3 := readTable_put s.byteStart (putTable s.nameStart ++
    (putTable s.crcs ++ (putTable s.sizes ++ (s.names ++ s.bytes)))) (fun w hx => hw w (by simp [hx]))
  have t4 := readTable_put s.nameStart (putTable s.crcs ++ (putTable s.sizes ++ (s.names ++ s.bytes)))
    (fun w hx => hw w (by simp [hx]))
  have t5 := readTable_put s.crcs (putTable s.sizes ++ (s.names ++ s.bytes)) (fun w hx => hw w (by simp [hx]))
  have t6 := readTable_put s.sizes (s.names ++ s.bytes) (fun w hx => hw w (by simp [hx]))
  rw [show s.pixelAt.length = s.leaves from rfl] at t1
  rw [h.stored] at t2
  rw [h.starts] at t3
  rw [h.named] at t4
  rw [h.checked] at t5
  rw [h.sized] at t6
  unfold readMembers laid
  simp only [t1, t2, t3, t4, t5, t6]
  rw [ite_eq_left ⟨h.bytesEnd, h.namesEnd, h.bytesRise, h.namesRise⟩, ite_eq_left (List.length_append), List.take_left, List.drop_left]

theorem readMembers_only (leaves names bytes : Nat) (run : List Nat) (s : Side) (hb : ∀ b ∈ run, b < 256)
    (h1 : 0 < leaves) (h2 : leaves < 2 ^ 40) (h3 : names < 2 ^ 48) (h4 : bytes < 2 ^ 48)
    (h : readMembers leaves names bytes run = some s) :
    run = laid s ∧ Shape s ∧ s.leaves = leaves ∧ s.names.length = names ∧ s.bytes.length = bytes := by
  unfold readMembers at h
  split at h
  · simp at h
  rename_i pixelAt r1 e1
  split at h
  · simp at h
  rename_i pixelStored r2 e2
  split at h
  · simp at h
  rename_i byteStart r3 e3
  split at h
  · simp at h
  rename_i nameStart r4 e4
  split at h
  · rename_i hends
    split at h
    · simp at h
    rename_i crcs r5 e5
    split at h
    · simp at h
    rename_i sizes r6 e6
    split at h
    · rename_i hlen
      simp only [Option.some.injEq] at h
      subst h
      have tail : ∀ {l a r : List Nat}, (∀ b ∈ l, b < 256) → l = a ++ r → ∀ b ∈ r, b < 256 :=
        fun hl he b hx => hl b (by rw [he]; simp [hx])
      obtain ⟨a1, l1, w1⟩ := readTable_only _ _ _ _ hb e1
      have b1 := tail hb a1
      obtain ⟨a2, l2, w2⟩ := readTable_only _ _ _ _ b1 e2
      have b2 := tail b1 a2
      obtain ⟨a3, l3, w3⟩ := readTable_only _ _ _ _ b2 e3
      have b3 := tail b2 a3
      obtain ⟨a4, l4, w4⟩ := readTable_only _ _ _ _ b3 e4
      have b4 := tail b3 a4
      obtain ⟨a5, l5, w5⟩ := readTable_only _ _ _ _ b4 e5
      have b5 := tail b4 a5
      obtain ⟨a6, l6, w6⟩ := readTable_only _ _ _ _ b5 e6
      have n1 : (r6.take names).length = names := by rw [List.length_take]; omega
      have n2 : (r6.drop names).length = bytes := by rw [List.length_drop]; omega
      refine ⟨?_, ⟨?_, ?_, ?_, ?_, ?_, ?_, ?_, ?_, ?_, ?_, ?_, hends.2.2.1, hends.2.2.2,
        ?_⟩, l1, n1, n2⟩
      · simp only [laid]
        rw [List.take_append_drop, ← a6, ← a5, ← a4, ← a3, ← a2, ← a1]
      · simp only [Side.leaves]; omega
      · simp only [Side.leaves]; omega
      · simp only; omega
      · simp only; omega
      · simp only [Side.leaves]; omega
      · simp only [Side.leaves]; omega
      · simp only [Side.leaves]; omega
      · simp only [Side.leaves]; omega
      · simp only [Side.leaves]; omega
      · simp only [Side.leaves, l1, n2]; exact hends.1
      · simp only [Side.leaves, l1, n1]; exact hends.2.1
      · intro w hw
        simp only [List.mem_append] at hw
        rcases hw with ((((hw | hw) | hw) | hw) | hw) | hw
        · exact w1 w hw
        · exact w2 w hw
        · exact w3 w hw
        · exact w4 w hw
        · exact w5 w hw
        · exact w6 w hw
    · simp at h
  · simp at h

/-- `krep_construction_fit` over a run of the head's count of bytes. The code gives that count or fails. The check of
the room thus holds in each case that reaches it. -/
theorem fit_holds (leaves names bytes left : Nat) (h0 : 0 < leaves) (h : left = raw leaves names bytes) :
    leaves ≠ 0 ∧ leaves ≤ left / 8 / 6 ∧ 8 * (6 * leaves + 2) ≤ left ∧ names ≤ left - 8 * (6 * leaves + 2) ∧
      bytes = left - 8 * (6 * leaves + 2) - names := by
  unfold raw at h
  omega

/-! ## The file -/

/-- `krep_construction_put`: the opening of 16 bytes, the kind 2, the counts of members, of side bytes and of names'
bytes, then the code behind its length. -/
def putFile (opening : List Nat) (s : Side) (code : List Nat) : List Nat :=
  opening ++ (putTag 2 s.leaves ++ (putTag s.bytes.length s.names.length ++ (put 10 code.length ++ code)))

/-- `krep_construction_parse` for a count of members that its caller names. `dec` is the decoder of the byte form: a
code and a count of bytes. -/
def parse (dec : List Nat → Nat → Option (List Nat)) (opening : List Nat) (leaves : Nat) (file : List Nat) :
    Option Side :=
  if file.take 16 = opening ∧ 16 ≤ file.length then
    match readTag (file.drop 16) with
    | none => none
    | some (kind, count, r1) =>
      match readTag r1 with
      | none => none
      | some (bytes, names, r2) =>
        if kind = 2 ∧ count = leaves ∧ leaves ≠ 0 ∧ leaves < 2 ^ 40 ∧ names < 2 ^ 48 ∧ bytes < 2 ^ 48 then
          match read r2 with
          | none => none
          | some (length, code) =>
            if code.length = length then
              match dec code (raw leaves names bytes) with
              | none => none
              | some run => readMembers leaves names bytes run
            else none
        else none
  else none

/-- The reader over the writer's bytes and some more after them. -/
theorem parse_more (dec : List Nat → Nat → Option (List Nat)) (opening code more : List Nat) (s : Side)
    (ho : opening.length = 16) (h : Shape s) (hc : code.length < word)
    (hd : dec code (raw s.leaves s.names.length s.bytes.length) = some (laid s)) :
    parse dec opening s.leaves (putFile opening s code ++ more) = if more = [] then some s else none := by
  have hw : word = 18446744073709551616 := rfl
  have f1 := h.few
  have f2 := h.namesFew
  have f3 := h.bytesFew
  have f0 := h.some
  have e0 : putFile opening s code ++ more = opening ++ (putTag 2 s.leaves ++
      (putTag s.bytes.length s.names.length ++ (put 10 code.length ++ (code ++ more)))) := by
    simp only [putFile, List.append_assoc]
  have e1 : (putFile opening s code ++ more).take 16 = opening := by
    rw [e0, ← ho, List.take_left]
  have e2 : (putFile opening s code ++ more).drop 16 = putTag 2 s.leaves ++
      (putTag s.bytes.length s.names.length ++ (put 10 code.length ++ (code ++ more))) := by
    rw [e0, ← ho, List.drop_left]
  have e3 : 16 ≤ (putFile opening s code ++ more).length := by
    rw [e0, List.length_append, ho]
    omega
  have k1 := readTag_put 2 s.leaves (putTag s.bytes.length s.names.length ++ (put 10 code.length ++ (code ++ more)))
    (by omega) (by omega)
  have k2 := readTag_put s.bytes.length s.names.length (put 10 code.length ++ (code ++ more)) (by omega) (by omega)
  have k3 := read_put code.length (code ++ more) hc
  unfold parse
  rw [ite_eq_left ⟨e1, e3⟩, e2]
  simp only [k1, k2, k3]
  rw [ite_eq_left ⟨trivial, trivial, by omega, f1, f2, f3⟩]
  by_cases hm : more = []
  · subst hm
    rw [List.append_nil, ite_eq_left rfl, ite_eq_left rfl]
    simp only [hd, readMembers_put s h]
  · have hpos : 0 < more.length := List.length_pos_iff.mpr hm
    rw [ite_eq_right hm, ite_eq_right (by rw [List.length_append]; omega)]

/-- A set reads back, for each code that decodes to its run of bytes. -/
theorem set_back (dec : List Nat → Nat → Option (List Nat)) (opening code : List Nat) (s : Side)
    (ho : opening.length = 16) (h : Shape s) (hc : code.length < word)
    (hd : dec code (raw s.leaves s.names.length s.bytes.length) = some (laid s)) :
    parse dec opening s.leaves (putFile opening s code) = some s := by
  have hp := parse_more dec opening code [] s ho h hc hd
  rw [List.append_nil, ite_eq_left rfl] at hp
  exact hp

/-- A file that reads is the writer's head before a code, and that code decodes to the writer's run. -/
theorem set_only (dec : List Nat → Nat → Option (List Nat)) (opening file : List Nat) (leaves : Nat) (s : Side)
    (hf : ∀ b ∈ file, b < 256) (hdb : ∀ c n run, dec c n = some run → ∀ b ∈ run, b < 256)
    (h : parse dec opening leaves file = some s) :
    ∃ code, file = putFile opening s code ∧ opening.length = 16 ∧ Shape s ∧ s.leaves = leaves ∧ code.length < word ∧
      dec code (raw s.leaves s.names.length s.bytes.length) = some (laid s) := by
  unfold parse at h
  split at h
  · rename_i hopen
    split at h
    · simp at h
    rename_i kind count r1 e1
    split at h
    · simp at h
    rename_i bytes names r2 e2
    split at h
    · rename_i hc
      obtain ⟨rfl, rfl, h0, h40, hn, hb⟩ := hc
      split at h
      · simp at h
      rename_i length code e3
      split at h
      · rename_i hl
        split at h
        · simp at h
        rename_i run hd
        have hf16 : ∀ b ∈ file.drop 16, b < 256 := fun b hx => hf b (List.mem_of_mem_drop hx)
        obtain ⟨a1, _, _⟩ := readTag_only _ _ _ _ hf16 e1
        have hr1 : ∀ b ∈ r1, b < 256 := fun b hx => hf16 b (by rw [a1]; simp [hx])
        obtain ⟨a2, _, _⟩ := readTag_only _ _ _ _ hr1 e2
        have hr2 : ∀ b ∈ r2, b < 256 := fun b hx => hr1 b (by rw [a2]; simp [hx])
        obtain ⟨a3, hlw⟩ := read_only _ _ _ hr2 e3
        obtain ⟨m1, m2, m3, m4, m5⟩ :=
          readMembers_only count names bytes run s (hdb _ _ _ hd) (by omega) h40 hn hb h
        refine ⟨code, ?_, ?_, m2, m3, by omega, ?_⟩
        · unfold putFile
          rw [m3, m4, m5, hl, ← a3, ← a2, ← a1, ← hopen.1, List.take_append_drop]
        · rw [← hopen.1, List.length_take]
          omega
        · rw [m3, m4, m5, ← m1]
          exact hd
      · simp at h
    · simp at h
  · simp at h

/-- A set that lost any of its last bytes does not read, whatever count of members the caller names. -/
theorem stopped_refused (dec : List Nat → Nat → Option (List Nat)) (opening file : List Nat) (leaves n : Nat)
    (hf : ∀ b ∈ file, b < 256) (hdb : ∀ c n run, dec c n = some run → ∀ b ∈ run, b < 256)
    (h : (parse dec opening leaves file).isSome) (hn : n < file.length) :
    parse dec opening leaves (file.take n) = none := by
  cases hp : parse dec opening leaves (file.take n) with
  | none => rfl
  | some s =>
    obtain ⟨code, h1, h2, h3, h4, h5, h6⟩ :=
      set_only dec opening _ leaves s (fun b hb => hf b (List.mem_of_mem_take hb)) hdb hp
    have hm := parse_more dec opening code (file.drop n) s h2 h3 h5 h6
    rw [← h1, List.take_append_drop, h4] at hm
    have hd : file.drop n ≠ [] := by
      intro h0
      have := congrArg List.length h0
      rw [List.length_drop, List.length_nil] at this
      omega
    rw [hm, ite_eq_right hd] at h
    simp at h

/-- Bytes after a set's code stop the read. -/
theorem longer_refused (dec : List Nat → Nat → Option (List Nat)) (opening file more : List Nat) (leaves : Nat)
    (hf : ∀ b ∈ file, b < 256) (hdb : ∀ c n run, dec c n = some run → ∀ b ∈ run, b < 256)
    (h : (parse dec opening leaves file).isSome) (h0 : more ≠ []) :
    parse dec opening leaves (file ++ more) = none := by
  cases hp : parse dec opening leaves file with
  | none => simp [hp] at h
  | some s =>
    obtain ⟨code, h1, h2, h3, h4, h5, h6⟩ := set_only dec opening file leaves s hf hdb hp
    have hm := parse_more dec opening code more s h2 h3 h5 h6
    rw [← h1, h4, ite_eq_right h0] at hm
    exact hm

/-! ## The coder of Bytes.lean -/

/-- `kcr_bytes_decode` over the streams of the model. The C writes its one stream. Range.lean joins the two. -/
def answer : Bytes.Result → Option (List Nat)
  | .bytes out => some out
  | _ => none

/-- The run of a set comes back from its code, for any parse of the run that fits. The model may be any that learns from
the decisions alone. The members then read as the writer took them. -/
theorem coded_back {M : Type} (L : Program.Learner Bytes.Ctx M) (m : M) (s : Side) (h : Shape s)
    (hb : ∀ x ∈ laid s, x < 256) (ts : List Bytes.Token) (hc : Bytes.Chain (laid s) Bytes.opening 0 ts) :
    (answer (Program.drive L Bytes.one (Program.coded L Bytes.one m (Bytes.chainT (laid s) Bytes.opening 0 ts)) m
      (Bytes.decoder (raw s.leaves s.names.length s.bytes.length))
      (Program.opened (Program.coded L Bytes.one m (Bytes.chainT (laid s) Bytes.opening 0 ts))))).bind
      (readMembers s.leaves s.names.length s.bytes.length) = some s := by
  rw [← laid_length s h, Bytes.bytes_restore L m (laid s) hb ts hc]
  exact readMembers_put s h

/-- Over any bytes at all, the decode of a set's run gives the head's count of bytes, or it refuses. -/
theorem damaged_run {M : Type} (L : Program.Learner Bytes.Ctx M) (m : M) (streams : Nat → List Nat) (count : Nat)
    (run : List Nat)
    (h : answer (Program.drive L Bytes.one streams m (Bytes.decoder count) (Program.opened streams)) = some run) :
    run.length = count ∧ ∀ x ∈ run, x < 256 := by
  cases Bytes.damaged_stops L m streams count with
  | inl hr => simp [hr, answer] at h
  | inr hr =>
    obtain ⟨out, h1, h2, h3⟩ := hr
    simp only [h1, answer, Option.some.injEq] at h
    subst h
    exact ⟨h2, h3⟩

/-! ## The members -/

/-- The bytes of member `i` between two starts, as each bridge takes them. -/
def member (starts bytes : List Nat) (i : Nat) : List Nat :=
  (bytes.drop (starts.getD i 0)).take (starts.getD (i + 1) 0 - starts.getD i 0)

/-- The starts that the writers make: the sum of the lengths before each member, and the whole sum at the end. -/
def startsOf : Nat → List (List Nat) → List Nat
  | at_, [] => [at_]
  | at_, m :: ms => at_ :: startsOf (at_ + m.length) ms

theorem startsOf_head (at_ : Nat) (ms : List (List Nat)) : (startsOf at_ ms).getD 0 0 = at_ := by
  cases ms <;> rfl

theorem startsOf_last (at_ : Nat) (ms : List (List Nat)) :
    (startsOf at_ ms).getD ms.length 0 = at_ + ms.flatten.length := by
  induction ms generalizing at_ with
  | nil => simp [startsOf]
  | cons m ms ih =>
    simp only [startsOf, List.length_cons, List.getD_cons_succ, ih, List.flatten_cons, List.length_append]
    omega

theorem members_from (ms : List (List Nat)) (before : List Nat) (i : Nat) (hi : i < ms.length) :
    member (startsOf before.length ms) (before ++ ms.flatten) i = ms[i] := by
  induction ms generalizing before i with
  | nil => simp at hi
  | cons m ms ih =>
    cases i with
    | zero =>
      simp only [member, startsOf, List.getD_cons_zero, List.getD_cons_succ, Nat.zero_add, startsOf_head,
        List.drop_left, List.flatten_cons, List.getElem_cons_zero, Nat.add_sub_cancel_left, List.take_left]
    | succ i =>
      have h := ih (before ++ m) i (by simpa using hi)
      rw [List.length_append, List.append_assoc] at h
      simpa only [member, startsOf, List.getD_cons_succ, List.flatten_cons, List.getElem_cons_succ] using h

/-- Each member's bytes come back from the starts that the writers make. -/
theorem members_back (ms : List (List Nat)) (i : Nat) (hi : i < ms.length) :
    member (startsOf 0 ms) ms.flatten i = ms[i] := by
  simpa using members_from ms [] i hi

/-- The starts that the writers make rise. -/
theorem starts_rise (at_ : Nat) (ms : List (List Nat)) : rises (startsOf at_ ms) = true := by
  induction ms generalizing at_ with
  | nil => rfl
  | cons m ms ih =>
    have h := ih (at_ + m.length)
    cases ms with
    | nil => simp [startsOf, rises]
    | cons m' ms =>
      simp only [startsOf] at h ⊢
      rw [rises, h, Bool.and_true, decide_eq_true_eq]
      omega

/-- In a set that reads, each member lies inside the side bytes, and its count does not wrap. -/
theorem inside (s : Side) (h : Shape s) (i : Nat) (hi : i < s.leaves) :
    s.byteStart.getD i 0 ≤ s.byteStart.getD (i + 1) 0 ∧ s.byteStart.getD (i + 1) 0 ≤ s.bytes.length := by
  refine ⟨rises_next _ h.bytesRise i (by rw [h.starts]; omega), ?_⟩
  rw [← h.bytesEnd]
  exact rises_last _ _ h.starts h.bytesRise _ (by omega)

/-- The same of the names. -/
theorem named_inside (s : Side) (h : Shape s) (i : Nat) (hi : i < s.leaves) :
    s.nameStart.getD i 0 ≤ s.nameStart.getD (i + 1) 0 ∧ s.nameStart.getD (i + 1) 0 ≤ s.names.length := by
  refine ⟨rises_next _ h.namesRise i (by rw [h.named]; omega), ?_⟩
  rw [← h.namesEnd]
  exact rises_last _ _ h.named h.namesRise _ (by omega)

/-! ## Rows for the check on the C -/

/-- A set of two members. The second start of each table is the sum of the lengths. -/
def fair : Side := ⟨[0, 1], [4, 5], [0, 2, 3], [0, 1, 3], [6, 7], [8, 9], [97, 98, 99], [10, 11, 12]⟩

/-- The same set with the second start of the side bytes at 1,000. -/
def crooked : Side := { fair with byteStart := [0, 1000, 3] }

theorem fair_row : readMembers 2 3 3 (laid fair) = some fair ∧ (laid fair).length = 118 ∧
    member fair.byteStart fair.bytes 0 = [10, 11] ∧ member fair.byteStart fair.bytes 1 = [12] := by decide

/-- The reader refuses a start past the side bytes or past the names. It takes two equal starts, a member of no bytes. -/
theorem crooked_refused : readMembers 2 3 3 (laid crooked) = none ∧
    readMembers 2 3 3 (laid { fair with nameStart := [0, 1000, 3] }) = none ∧
    (readMembers 2 3 3 (laid { fair with byteStart := [0, 3, 3] })).isSome := by decide

end NoiseCatalog.Construction
