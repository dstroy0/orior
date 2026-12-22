/-
orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
-/
import NoiseCatalog.Head

/-!
# The index of a shard

A shard holds the crystals of a parent's images, and then the parent's construction set. Each part has a tag before
it: its kind and its count of bytes. An end tag stops the shard. `krep_shard_indexed` finds the parts from the head and
the tags alone. This file models that walk with its window of 20 bytes for a tag, and the reads that follow it.

- `indexed_put`: the index of a shard gives each part its kind, its count and its place.
- `part_back`: the read of a part gives the bytes that the writer put.
- `indexed_only`: the reader takes no file but those that the writer writes. A shard thus has one byte form alone.
- `stopped_refused`: a shard that lost any of its last bytes has no index.
- `longer_refused`: a shard with bytes after its end tag has no index.
- `places_apart`: the parts lie one after another in the file, and no two share a byte.
- `walk_enough`: the walk ends. Its steps are fewer than the bytes of the file.
- `heads_back`: the head of each crystal reads back from its first 160 bytes, against the base of the shard.

The file is a list of bytes. The model leaves out the reads of the disk that fail, and the room for the entries.
-/

namespace NoiseCatalog.Shard

open NoiseCatalog.Head

/-! ## The shard's bytes -/

/-- A part of a shard: 1 for a crystal, 2 for a construction set, and its bytes. -/
structure Part where
  kind : Nat
  bytes : List Nat
deriving DecidableEq, Repr

/-- What `krep_shard_appended` takes, in a word of 64 bits. -/
def Good (p : Part) : Prop := (p.kind = 1 ∨ p.kind = 2) ∧ 0 < p.bytes.length ∧ p.bytes.length < word

/-- `krep_shard_tagged`. -/
def putTag (kind count : Nat) : List Nat := put 10 kind ++ put 10 count

/-- `krep_shard_appended`. -/
def putPart (p : Part) : List Nat := putTag p.kind p.bytes.length ++ p.bytes

/-- The parts in turn, then the end tag of `krep_shard_ended`. -/
def putParts : List Part → List Nat
  | [] => putTag 0 0
  | p :: ps => putPart p ++ putParts ps

/-- A limb of 4 bytes, the low byte first. -/
def limb (v : Nat) : List Nat := [v % 256, v / 256 % 256, v / 65536 % 256, v / 16777216 % 256]

/-- The number of some bytes, the low byte first. -/
def value : List Nat → Nat
  | [] => 0
  | b :: bs => b + 256 * value bs

/-- `krep_shard_begun`: the opening of 16 bytes, the format word 6 and the parent's format. -/
def putOpen (opening : List Nat) (parent : Nat) : List Nat := opening ++ (limb 6 ++ limb parent)

/-- A whole shard. -/
def putShard (opening : List Nat) (parent : Nat) (ps : List Part) : List Nat := putOpen opening parent ++ putParts ps

/-! ## The reader -/

/-- Two numbers, and the bytes after them. -/
def readTag (bs : List Nat) : Option (Nat × Nat × List Nat) :=
  match read bs with
  | none => none
  | some (k, r) => (read r).map (fun q => (k, q.1, q.2))

/-- A part as the index gives it. -/
structure Entry where
  kind : Nat
  count : Nat
  place : Nat
deriving DecidableEq, Repr

/-- `krep_shard_tag_read` reads 20 bytes at most from the place of a tag. -/
def window (file : List Nat) (at_ : Nat) : List Nat := (file.drop at_).take 20

/-- The loop of `krep_shard_indexed`: the entries, and the place after the end tag. The first number bounds its
steps. -/
def walk (file : List Nat) : Nat → Nat → Option (List Entry × Nat)
  | 0, _ => none
  | n + 1, at_ =>
    match readTag (window file at_) with
    | none => none
    | some (k, c, rest) =>
      let next := at_ + ((window file at_).length - rest.length)
      if k = 0 then (if c = 0 then some ([], next) else none)
      else if (k = 1 ∨ k = 2) ∧ c ≠ 0 ∧ c ≤ file.length - next then
        (walk file n (next + c)).map (fun r => (⟨k, c, next⟩ :: r.1, r.2))
      else none

/-- The checks of the head: the opening, the format word, and a parent from 1 to 10. -/
def opened (opening file : List Nat) : Option Nat :=
  if file.take 16 = opening ∧ 24 ≤ file.length ∧ value ((file.drop 16).take 4) = 6 ∧
      1 ≤ value ((file.drop 20).take 4) ∧ value ((file.drop 20).take 4) ≤ 10 then
    some (value ((file.drop 20).take 4))
  else none

/-- `krep_shard_indexed`: the parent's format and the entries. A shard has one part at least, and its end tag stops at
the end of the file. -/
def indexed (opening file : List Nat) : Option (Nat × List Entry) :=
  match opened opening file with
  | none => none
  | some parent =>
    match walk file file.length 24 with
    | none => none
    | some r => if r.1 ≠ [] ∧ r.2 = file.length then some (parent, r.1) else none

/-- `krep_shard_part_read`. -/
def slice (file : List Nat) (e : Entry) : Part := ⟨e.kind, (file.drop e.place).take e.count⟩

/-- The entries of some parts from a place on. -/
def entries : Nat → List Part → List Entry
  | _, [] => []
  | at_, p :: ps =>
    ⟨p.kind, p.bytes.length, at_ + (putTag p.kind p.bytes.length).length⟩ :: entries (at_ + (putPart p).length) ps

/-! ## A tag -/

theorem tag_most (k c : Nat) : (putTag k c).length ≤ 20 := by
  have h1 := put_most 10 k
  have h2 := put_most 10 c
  unfold putTag
  rw [List.length_append]
  omega

theorem put_some (v : Nat) : 0 < (put 10 v).length := by
  rw [put]
  split <;> simp

theorem tag_some (k c : Nat) : 2 ≤ (putTag k c).length := by
  have h1 := put_some k
  have h2 := put_some c
  unfold putTag
  rw [List.length_append]
  omega

theorem readTag_put (k c : Nat) (rest : List Nat) (hk : k < word) (hc : c < word) :
    readTag (putTag k c ++ rest) = some (k, c, rest) := by
  unfold readTag putTag
  rw [List.append_assoc, read_put k _ hk]
  simp only [read_put c rest hc, Option.map_some]

theorem readTag_only (bs : List Nat) (k c : Nat) (rest : List Nat) (hbs : ∀ b ∈ bs, b < 256)
    (h : readTag bs = some (k, c, rest)) : bs = putTag k c ++ rest ∧ k < word ∧ c < word := by
  unfold readTag at h
  cases hr : read bs with
  | none => simp [hr] at h
  | some r =>
    obtain ⟨k', tail⟩ := r
    obtain ⟨h1, h2⟩ := read_only bs k' tail hbs hr
    have htail : ∀ x ∈ tail, x < 256 := fun x hx => hbs x (by rw [h1]; simp [hx])
    simp only [hr] at h
    cases hq : read tail with
    | none => simp [hq] at h
    | some q =>
      obtain ⟨c', last⟩ := q
      obtain ⟨h3, h4⟩ := read_only tail c' last htail hq
      simp only [hq, Option.map_some, Option.some.injEq, Prod.mk.injEq] at h
      obtain ⟨rfl, rfl, rfl⟩ := h
      refine ⟨?_, h2, h4⟩
      unfold putTag
      rw [List.append_assoc, ← h3]
      exact h1

/-- The window holds a tag whole, whatever follows the tag. -/
theorem window_put (file : List Nat) (at_ k c : Nat) (rest : List Nat) (hk : k < word) (hc : c < word)
    (h : file.drop at_ = putTag k c ++ rest) :
    ∃ r, readTag (window file at_) = some (k, c, r) ∧
      (window file at_).length - r.length = (putTag k c).length := by
  have hm := tag_most k c
  refine ⟨rest.take (20 - (putTag k c).length), ?_, ?_⟩
  · unfold window
    rw [h, List.take_append, List.take_of_length_le hm]
    exact readTag_put k c _ hk hc
  · unfold window
    rw [h, List.take_append, List.take_of_length_le hm, List.length_append]
    omega

/-- A tag that the window gives is the tag at that place of the file. -/
theorem window_only (file : List Nat) (at_ k c : Nat) (r : List Nat) (hf : ∀ b ∈ file, b < 256)
    (h : readTag (window file at_) = some (k, c, r)) :
    file.drop at_ = putTag k c ++ file.drop (at_ + (putTag k c).length) ∧ k < word ∧ c < word ∧
      (window file at_).length - r.length = (putTag k c).length := by
  have hw : ∀ b ∈ window file at_, b < 256 := fun b hb => hf b (List.mem_of_mem_drop (List.mem_of_mem_take hb))
  obtain ⟨h1, h2, h3⟩ := readTag_only _ k c r hw h
  have h4 : file.drop at_ = putTag k c ++ (r ++ (file.drop at_).drop 20) := by
    rw [← List.append_assoc, ← h1]
    exact (List.take_append_drop 20 _).symm
  refine ⟨?_, h2, h3, ?_⟩
  · have h5 : file.drop (at_ + (putTag k c).length) = r ++ (file.drop at_).drop 20 := by
      rw [← List.drop_drop, h4, List.drop_left]
      rw [← h4]
    rw [h5]
    exact h4
  · rw [h1, List.length_append]
    omega

/-! ## The walk -/

theorem putPart_length (p : Part) :
    (putPart p).length = (putTag p.kind p.bytes.length).length + p.bytes.length := by
  unfold putPart
  rw [List.length_append]

/-- The walk over the bytes of some parts gives their entries, whatever follows the end tag. -/
theorem walk_put (file : List Nat) (ps : List Part) (rest : List Nat) (n at_ : Nat) (hg : ∀ p ∈ ps, Good p)
    (hn : ps.length < n) (h : file.drop at_ = putParts ps ++ rest) :
    walk file n at_ = some (entries at_ ps, at_ + (putParts ps).length) := by
  induction ps generalizing n at_ with
  | nil =>
    cases n with
    | zero => simp at hn
    | succ n =>
      obtain ⟨r, h1, h2⟩ := window_put file at_ 0 0 rest (by decide) (by decide) h
      simp only [walk, h1, h2, ↓reduceIte, entries, putParts]
  | cons p ps ih =>
    cases n with
    | zero => simp at hn
    | succ n =>
      obtain ⟨hk, h0, hw⟩ := hg p (by simp)
      have hkw : p.kind < word := by
        have : word = 18446744073709551616 := rfl
        omega
      have hd : file.drop at_ = putTag p.kind p.bytes.length ++ (p.bytes ++ (putParts ps ++ rest)) := by
        rw [h]
        simp only [putParts, putPart, List.append_assoc]
      obtain ⟨r, h1, h2⟩ := window_put file at_ _ _ _ hkw hw hd
      have hlen := congrArg List.length hd
      simp only [List.length_drop, List.length_append] at hlen
      have hnext : file.drop (at_ + (putPart p).length) = putParts ps ++ rest := by
        rw [← List.drop_drop, h]
        simp only [putParts, List.append_assoc, List.drop_left]
      have hr := ih n (at_ + (putPart p).length) (fun q hq => hg q (by simp [hq])) (by simpa using hn) hnext
      have hk0 : ¬ p.kind = 0 := by omega
      have hfit : (p.kind = 1 ∨ p.kind = 2) ∧ p.bytes.length ≠ 0 ∧
          p.bytes.length ≤ file.length - (at_ + (putTag p.kind p.bytes.length).length) := ⟨hk, by omega, by omega⟩
      have hstep : at_ + (putTag p.kind p.bytes.length).length + p.bytes.length = at_ + (putPart p).length := by
        rw [putPart_length]
        omega
      simp only [walk, h1, h2, ite_eq_right hk0, ite_eq_left hfit, hstep, hr, Option.map_some, entries, putParts,
        List.length_append, Nat.add_assoc]

/-- A walk that ends well went over the bytes of the writer, and it stops inside the file. -/
theorem walk_only (file : List Nat) (n at_ : Nat) (es : List Entry) (e : Nat) (hf : ∀ b ∈ file, b < 256)
    (h : walk file n at_ = some (es, e)) :
    file.drop at_ = putParts (es.map (slice file)) ++ file.drop e ∧
      e = at_ + (putParts (es.map (slice file))).length ∧ e ≤ file.length ∧
      es = entries at_ (es.map (slice file)) ∧ (∀ p ∈ es.map (slice file), Good p) ∧ es.length < n := by
  induction n generalizing at_ es e with
  | zero => simp [walk] at h
  | succ n ih =>
    rw [walk] at h
    cases hr : readTag (window file at_) with
    | none => simp [hr] at h
    | some t =>
      obtain ⟨k, c, r⟩ := t
      obtain ⟨h1, _, h3, h4⟩ := window_only file at_ k c r hf hr
      have hs := tag_some k c
      have hlen := congrArg List.length h1
      simp only [List.length_drop, List.length_append] at hlen
      simp only [hr, h4] at h
      split at h
      · rename_i hk
        split at h
        · rename_i hc
          simp only [Option.some.injEq, Prod.mk.injEq] at h
          obtain ⟨rfl, rfl⟩ := h
          subst hk hc
          refine ⟨h1, rfl, by omega, rfl, by simp, by simp⟩
        · simp at h
      · split at h
        · rename_i hc
          obtain ⟨hk, hc0, hcf⟩ := hc
          cases hw : walk file n (at_ + (putTag k c).length + c) with
          | none => simp [hw] at h
          | some q =>
            obtain ⟨es', e'⟩ := q
            simp only [hw, Option.map_some, Option.some.injEq, Prod.mk.injEq] at h
            obtain ⟨rfl, rfl⟩ := h
            obtain ⟨g1, g2, g3, g4, g5, g6⟩ := ih _ es' e' hw
            have hcount : ((file.drop (at_ + (putTag k c).length)).take c).length = c := by
              rw [List.length_take, List.length_drop]
              omega
            have hpart : putPart (slice file ⟨k, c, at_ + (putTag k c).length⟩) =
                putTag k c ++ (file.drop (at_ + (putTag k c).length)).take c := by
              simp only [putPart, slice, hcount]
            have hplen : (putPart (slice file ⟨k, c, at_ + (putTag k c).length⟩)).length =
                (putTag k c).length + c := by
              rw [hpart, List.length_append, hcount]
            refine ⟨?_, ?_, g3, ?_, ?_, by simpa using g6⟩
            · simp only [List.map_cons, putParts]
              have hj : (file.drop (at_ + (putTag k c).length)).take c ++
                  file.drop (at_ + (putTag k c).length + c) = file.drop (at_ + (putTag k c).length) := by
                rw [← List.drop_drop (i := c), List.take_append_drop]
              rw [hpart, List.append_assoc, List.append_assoc, ← g1, hj]
              exact h1
            · simp only [List.map_cons, putParts, List.length_append, hplen]
              omega
            · simp only [List.map_cons, entries, hplen]
              rw [← Nat.add_assoc, ← g4]
              simp only [slice, hcount]
            · intro p hp
              simp only [List.map_cons, List.mem_cons] at hp
              cases hp with
              | inl hp =>
                subst hp
                refine ⟨hk, ?_, ?_⟩
                · simp only [slice, hcount]
                  omega
                · simp only [slice, hcount]
                  exact h3
              | inr hp => exact g5 p hp
        · simp at h

/-- The walk ends. Each step moves 2 bytes at least, and past the last byte no tag reads. More steps than the bytes
that remain thus change nothing. -/
theorem walk_enough (file : List Nat) (n m at_ : Nat) (hf : ∀ b ∈ file, b < 256) (hn : file.length - at_ ≤ n)
    (hm : file.length - at_ ≤ m) : walk file n at_ = walk file m at_ := by
  have past : ∀ j a, file.length ≤ a → walk file j a = none := by
    intro j a ha
    cases j with
    | zero => rfl
    | succ j =>
      have hw : window file a = [] := by
        unfold window
        rw [List.drop_eq_nil_of_le ha]
        rfl
      rw [walk, hw]
      rfl
  induction n generalizing m at_ with
  | zero => rw [past 0 at_ (by omega), past m at_ (by omega)]
  | succ n ih =>
    cases m with
    | zero => rw [past (n + 1) at_ (by omega), past 0 at_ (by omega)]
    | succ m =>
      rw [walk, walk]
      cases hr : readTag (window file at_) with
      | none => rfl
      | some t =>
        obtain ⟨k, c, r⟩ := t
        obtain ⟨_, _, _, h4⟩ := window_only file at_ k c r hf hr
        have hs := tag_some k c
        simp only [h4]
        rw [ih m (at_ + (putTag k c).length + c) (by omega) (by omega)]

/-! ## The head of a shard -/

theorem value_limb (v : Nat) (h : v < 4294967296) : value (limb v) = v := by
  simp only [limb, value]
  omega

theorem limb_value (bs : List Nat) (hl : bs.length = 4) (hb : ∀ b ∈ bs, b < 256) : limb (value bs) = bs := by
  match bs, hl with
  | [a, b, c, d], _ =>
    have ha := hb a (by simp)
    have hb' := hb b (by simp)
    have hc := hb c (by simp)
    have hd := hb d (by simp)
    simp only [limb, value, List.cons.injEq, and_true]
    refine ⟨?_, ?_, ?_, ?_⟩ <;> omega

theorem open_length (opening : List Nat) (parent : Nat) (ho : opening.length = 16) :
    (putOpen opening parent).length = 24 := by
  simp [putOpen, limb, ho]

theorem opened_put (opening rest : List Nat) (parent : Nat) (ho : opening.length = 16) (h1 : 1 ≤ parent)
    (h2 : parent ≤ 10) : opened opening (putOpen opening parent ++ rest) = some parent := by
  have e1 : (putOpen opening parent ++ rest).take 16 = opening := by
    rw [putOpen, List.append_assoc, ← ho, List.take_left]
  have e2 : (putOpen opening parent ++ rest).drop 16 = limb 6 ++ (limb parent ++ rest) := by
    rw [putOpen, List.append_assoc, ← ho, List.drop_left, List.append_assoc]
  have e3 : (putOpen opening parent ++ rest).drop 20 = limb parent ++ rest := by
    rw [show (20 : Nat) = 16 + 4 from rfl, ← List.drop_drop, e2]
    rfl
  have e4 : ((putOpen opening parent ++ rest).drop 16).take 4 = limb 6 := by rw [e2]; rfl
  have e5 : ((putOpen opening parent ++ rest).drop 20).take 4 = limb parent := by rw [e3]; rfl
  have e6 : 24 ≤ (putOpen opening parent ++ rest).length := by
    rw [List.length_append, open_length opening parent ho]
    omega
  unfold opened
  rw [e1, e4, e5, value_limb 6 (by omega), value_limb parent (by omega)]
  exact ite_eq_left ⟨rfl, e6, rfl, h1, h2⟩

theorem opened_only (opening file : List Nat) (parent : Nat) (hf : ∀ b ∈ file, b < 256)
    (h : opened opening file = some parent) :
    file = putOpen opening parent ++ file.drop 24 ∧ opening.length = 16 ∧ 1 ≤ parent ∧ parent ≤ 10 := by
  unfold opened at h
  split at h
  · rename_i hc
    obtain ⟨h1, h2, h3, h4, h5⟩ := hc
    simp only [Option.some.injEq] at h
    have hb : ∀ a, ∀ b ∈ (file.drop a).take 4, b < 256 :=
      fun a b hb => hf b (List.mem_of_mem_drop (List.mem_of_mem_take hb))
    have l1 : ((file.drop 16).take 4).length = 4 := by rw [List.length_take, List.length_drop]; omega
    have l2 : ((file.drop 20).take 4).length = 4 := by rw [List.length_take, List.length_drop]; omega
    have v1 := limb_value _ l1 (hb 16)
    have v2 := limb_value _ l2 (hb 20)
    rw [h3] at v1
    rw [h] at v2 h4 h5
    refine ⟨?_, ?_, h4, h5⟩
    · unfold putOpen
      rw [v1, v2, ← h1, List.append_assoc, List.append_assoc]
      have s1 : (file.drop 20).take 4 ++ file.drop 24 = file.drop 20 := by
        rw [show (24 : Nat) = 20 + 4 from rfl, ← List.drop_drop, List.take_append_drop]
      have s2 : (file.drop 16).take 4 ++ file.drop 20 = file.drop 16 := by
        rw [show (20 : Nat) = 16 + 4 from rfl, ← List.drop_drop, List.take_append_drop]
      rw [s1, s2, List.take_append_drop]
    · rw [← h1, List.length_take]
      omega
  · simp at h

/-! ## The whole shard -/

theorem drop_open (opening rest : List Nat) (parent : Nat) (ho : opening.length = 16) :
    (putOpen opening parent ++ rest).drop 24 = rest := by
  rw [← open_length opening parent ho, List.drop_left]

theorem parts_length (ps : List Part) : ps.length < (putParts ps).length := by
  induction ps with
  | nil =>
    have := tag_some 0 0
    simp only [putParts, List.length_nil]
    omega
  | cons p ps ih =>
    have h1 := tag_some p.kind p.bytes.length
    have h2 := putPart_length p
    simp only [putParts, List.length_append, List.length_cons]
    omega

theorem entries_nil (at_ : Nat) (ps : List Part) : entries at_ ps = [] ↔ ps = [] := by
  cases ps <;> simp [entries]

/-- The index over a shard with some bytes after it. -/
theorem indexed_more (opening rest : List Nat) (parent : Nat) (ps : List Part) (ho : opening.length = 16)
    (h1 : 1 ≤ parent) (h2 : parent ≤ 10) (hg : ∀ p ∈ ps, Good p) (h0 : ps ≠ []) :
    indexed opening (putShard opening parent ps ++ rest) =
      if rest = [] then some (parent, entries 24 ps) else none := by
  have hs : putShard opening parent ps ++ rest = putOpen opening parent ++ (putParts ps ++ rest) := by
    rw [putShard, List.append_assoc]
  have hl : (putShard opening parent ps ++ rest).length = 24 + (putParts ps).length + rest.length := by
    rw [hs, List.length_append, List.length_append, open_length opening parent ho]
    omega
  have hw := walk_put (putShard opening parent ps ++ rest) ps rest (putShard opening parent ps ++ rest).length 24 hg
    (by have := parts_length ps; omega) (by rw [hs]; exact drop_open opening _ parent ho)
  have hop : opened opening (putShard opening parent ps ++ rest) = some parent := by
    rw [hs]
    exact opened_put opening _ parent ho h1 h2
  have he : entries 24 ps ≠ [] := fun h => h0 ((entries_nil 24 ps).mp h)
  unfold indexed
  simp only [hop, hw]
  by_cases hr : rest = []
  · subst hr
    rw [ite_eq_left ⟨he, by rw [hl]; simp⟩, ite_eq_left rfl]
  · have hpos : 0 < rest.length := List.length_pos_iff.mpr hr
    rw [ite_eq_right (fun h => by have := h.2; omega), ite_eq_right hr]

/-- The index of a shard gives its parent and an entry for each part. -/
theorem indexed_put (opening : List Nat) (parent : Nat) (ps : List Part) (ho : opening.length = 16)
    (h1 : 1 ≤ parent) (h2 : parent ≤ 10) (hg : ∀ p ∈ ps, Good p) (h0 : ps ≠ []) :
    indexed opening (putShard opening parent ps) = some (parent, entries 24 ps) := by
  have h := indexed_more opening [] parent ps ho h1 h2 hg h0
  rw [List.append_nil] at h
  rw [h]
  exact ite_eq_left rfl

/-- A file with an index is the shard of the parts that its entries read. -/
theorem indexed_only (opening file : List Nat) (parent : Nat) (es : List Entry) (hf : ∀ b ∈ file, b < 256)
    (h : indexed opening file = some (parent, es)) :
    file = putShard opening parent (es.map (slice file)) ∧ opening.length = 16 ∧ 1 ≤ parent ∧ parent ≤ 10 ∧
      (∀ p ∈ es.map (slice file), Good p) ∧ es ≠ [] ∧ es = entries 24 (es.map (slice file)) := by
  unfold indexed at h
  cases ho : opened opening file with
  | none => simp [ho] at h
  | some q =>
    simp only [ho] at h
    cases hw : walk file file.length 24 with
    | none => simp [hw] at h
    | some r =>
      obtain ⟨es', e⟩ := r
      simp only [hw] at h
      split at h
      · rename_i hc
        obtain ⟨hne, he⟩ := hc
        simp only [Option.some.injEq, Prod.mk.injEq] at h
        obtain ⟨rfl, rfl⟩ := h
        obtain ⟨o1, o2, o3, o4⟩ := opened_only opening file q hf ho
        obtain ⟨g1, _, _, g4, g5, _⟩ := walk_only file _ _ _ _ hf hw
        rw [he, List.drop_length, List.append_nil] at g1
        refine ⟨?_, o2, o3, o4, g5, hne, g4⟩
        unfold putShard
        rw [← g1]
        exact o1
      · simp at h

/-- A write that stopped leaves a file with no index: a shard that lost any of its last bytes. -/
theorem stopped_refused (opening file : List Nat) (n : Nat) (hf : ∀ b ∈ file, b < 256)
    (h : (indexed opening file).isSome) (hn : n < file.length) : indexed opening (file.take n) = none := by
  cases hi : indexed opening (file.take n) with
  | none => rfl
  | some r =>
    obtain ⟨parent, es⟩ := r
    obtain ⟨h1, h2, h3, h4, h5, h6, _⟩ :=
      indexed_only opening _ parent es (fun b hb => hf b (List.mem_of_mem_take hb)) hi
    have hm := indexed_more opening (file.drop n) parent (es.map (slice (file.take n))) h2 h3 h4 h5
      (fun h => h6 (List.map_eq_nil_iff.mp h))
    rw [← h1, List.take_append_drop] at hm
    have hd : file.drop n ≠ [] := by
      intro h0
      have := congrArg List.length h0
      rw [List.length_drop, List.length_nil] at this
      omega
    rw [hm, ite_eq_right hd] at h
    simp at h

/-- Bytes after the end tag take the index away. -/
theorem longer_refused (opening file more : List Nat) (hf : ∀ b ∈ file, b < 256) (hm : ∀ b ∈ more, b < 256)
    (h : (indexed opening file).isSome) (h0 : more ≠ []) : indexed opening (file ++ more) = none := by
  cases hi : indexed opening (file ++ more) with
  | none => rfl
  | some r =>
    have hb : ∀ b ∈ file ++ more, b < 256 := by
      intro b hb
      cases List.mem_append.mp hb with
      | inl hb => exact hf b hb
      | inr hb => exact hm b hb
    have hpos : 0 < more.length := List.length_pos_iff.mpr h0
    have hs := stopped_refused opening (file ++ more) file.length hb (by rw [hi]; rfl)
      (by rw [List.length_append]; omega)
    rw [List.take_left] at hs
    rw [hs] at h
    simp at h

/-! ## The reads of the parts -/

/-- Each part comes back from its entry. -/
theorem slices_back (file : List Nat) (ps : List Part) (rest : List Nat) (at_ : Nat)
    (h : file.drop at_ = putParts ps ++ rest) : (entries at_ ps).map (slice file) = ps := by
  induction ps generalizing at_ with
  | nil => rfl
  | cons p ps ih =>
    have hnext : file.drop (at_ + (putPart p).length) = putParts ps ++ rest := by
      rw [← List.drop_drop, h]
      simp only [putParts, List.append_assoc, List.drop_left]
    have hbytes : file.drop (at_ + (putTag p.kind p.bytes.length).length) = p.bytes ++ (putParts ps ++ rest) := by
      rw [← List.drop_drop, h]
      simp only [putParts, putPart, List.append_assoc, List.drop_left]
    simp only [entries, List.map_cons, ih _ hnext, slice, hbytes, List.take_left]

/-- The reads of a shard's entries give the parts that the writer put. -/
theorem part_back (opening : List Nat) (parent : Nat) (ps : List Part) (ho : opening.length = 16) :
    (entries 24 ps).map (slice (putShard opening parent ps)) = ps := by
  refine slices_back _ ps [] 24 ?_
  rw [List.append_nil]
  exact drop_open opening _ parent ho

/-- Entries one after another from a place on, with 2 bytes at least before each, and all of them before an end. -/
def Apart : Nat → Nat → List Entry → Prop
  | at_, e, [] => at_ + 2 ≤ e
  | at_, e, x :: xs => at_ + 2 ≤ x.place ∧ Apart (x.place + x.count) e xs

theorem entries_apart (ps : List Part) (at_ : Nat) : Apart at_ (at_ + (putParts ps).length) (entries at_ ps) := by
  induction ps generalizing at_ with
  | nil =>
    have := tag_some 0 0
    simp only [entries, Apart, putParts]
    omega
  | cons p ps ih =>
    have h1 := tag_some p.kind p.bytes.length
    have h2 := ih (at_ + (putPart p).length)
    simp only [entries, Apart, putParts, List.length_append]
    refine ⟨by omega, ?_⟩
    rw [putPart_length] at h2 ⊢
    simpa only [Nat.add_assoc] using h2

/-- The parts of a file with an index lie apart, past the head and before the end tag. No sum of a place and a count
passes the size of the file, and so none passes 64 bits. -/
theorem places_apart (opening file : List Nat) (parent : Nat) (es : List Entry) (hf : ∀ b ∈ file, b < 256)
    (h : indexed opening file = some (parent, es)) : Apart 24 file.length es := by
  obtain ⟨h1, h2, _, _, _, _, h7⟩ := indexed_only opening file parent es hf h
  have hl := congrArg List.length h1
  rw [putShard, List.length_append, open_length opening parent h2] at hl
  have ha := entries_apart (es.map (slice file)) 24
  rw [← h7, ← hl] at ha
  exact ha

/-! ## The heads of the crystals -/

/-- `krep_shard_part_head` and `krep_shard_base` read 160 bytes at most of a crystal. -/
def headOf (base crystal : List Nat) : Option (List Nat) := (parsed base (crystal.take 160)).map Prod.fst

theorem head_window (head base body : List Nat) (hh : head.length = 15) (hb : base.length = 15)
    (hw : ∀ w ∈ head, w < word) : headOf base (putHead head base ++ body) = some head := by
  unfold headOf
  rw [List.take_append, List.take_of_length_le (head_most head base hh), parsed_put head base _ hh hb hw]
  rfl

/-- `krep_shard_base`: the head of the first crystal against all 0, and all 0 where the shard has no crystal. -/
def baseOf (file : List Nat) (es : List Entry) : Option (List Nat) :=
  match es.find? (fun e => e.kind == 1) with
  | none => some none15
  | some e => headOf none15 (slice file e).bytes

/-- A crystal of a shard: its head against a base, then its body. -/
def crystal (base : List Nat) (c : List Nat × List Nat) : Part := ⟨1, putHead c.1 base ++ c.2⟩

/-- The parts of a shard of crystals. The first goes against all 0, and each other one against the first's head. -/
def crystals (c : List Nat × List Nat) (cs : List (List Nat × List Nat)) (set : Part) : List Part :=
  crystal none15 c :: (cs.map (crystal c.1) ++ [set])

/-- The base of a shard is its first crystal's head. The head of each crystal then reads back from its entry. -/
theorem heads_back (opening : List Nat) (parent : Nat) (c : List Nat × List Nat) (cs : List (List Nat × List Nat))
    (set : Part) (ho : opening.length = 16) (hh : ∀ x ∈ c :: cs, x.1.length = 15 ∧ ∀ w ∈ x.1, w < word) :
    baseOf (putShard opening parent (crystals c cs set)) (entries 24 (crystals c cs set)) = some c.1 ∧
      ∀ i (hi : i < cs.length), ∃ e, (entries 24 (crystals c cs set))[i + 1]? = some e ∧
        headOf c.1 (slice (putShard opening parent (crystals c cs set)) e).bytes = some cs[i].1 := by
  have hb := part_back opening parent (crystals c cs set) ho
  have h0 := hh c (by simp)
  generalize hfile : putShard opening parent (crystals c cs set) = file at hb ⊢
  constructor
  · have h1 := congrArg List.head? hb
    simp only [crystals, entries, List.map_cons, List.head?_cons, Option.some.injEq] at h1
    unfold baseOf
    simp only [crystals, entries, List.find?_cons, crystal, beq_self_eq_true]
    exact (congrArg (fun p => headOf none15 p.bytes) h1).trans (head_window c.1 none15 c.2 h0.1 (by decide) h0.2)
  · intro i hi
    have hx := hh cs[i] (by simp)
    have h1 := congrArg (fun l => l[i + 1]?) hb
    simp only [List.getElem?_map] at h1
    have h2 : (crystals c cs set)[i + 1]? = some (crystal c.1 cs[i]) := by
      simp [crystals, List.getElem?_append_left, hi]
    rw [h2] at h1
    cases he : (entries 24 (crystals c cs set))[i + 1]? with
    | none => simp [he] at h1
    | some e =>
      simp only [he, Option.map_some, Option.some.injEq] at h1
      refine ⟨e, rfl, ?_⟩
      rw [h1]
      exact head_window cs[i].1 c.1 cs[i].2 hx.1 h0.1 hx.2

/-! ## Rows for the check on the C -/

/-- An opening of 16 bytes for the rows. -/
def zeros : List Nat := List.replicate 16 0

/-- A shard of two parts, of 3 bytes and of 1. -/
def two : List Nat := putShard zeros 10 [⟨1, [7, 8, 9]⟩, ⟨2, [5]⟩]

theorem two_row : two = zeros ++ [6, 0, 0, 0, 10, 0, 0, 0, 1, 3, 7, 8, 9, 2, 1, 5, 0, 0] := by decide

theorem two_index : indexed zeros two = some (10, [⟨1, 3, 26⟩, ⟨2, 1, 31⟩]) := by decide

/-- Each refusal has a witness. The first four are a shard of no part, an end tag with a count, a kind of 3, and a part
of 0 bytes. The next two are a count past the file and a parent of 11. The last two are a format of 5, and a count in
2 bytes where 1 is enough. -/
theorem refused_rows :
    indexed zeros (putShard zeros 10 []) = none ∧
    indexed zeros (putOpen zeros 10 ++ [1, 1, 7, 0, 1]) = none ∧
    indexed zeros (putOpen zeros 10 ++ [3, 1, 7, 0, 0]) = none ∧
    indexed zeros (putOpen zeros 10 ++ [1, 0, 0, 0]) = none ∧
    indexed zeros (putOpen zeros 10 ++ [1, 4, 7, 0, 0]) = none ∧
    indexed zeros (putShard zeros 11 [⟨1, [7]⟩]) = none ∧
    indexed zeros (zeros ++ (limb 5 ++ limb 10) ++ putParts [⟨1, [7]⟩]) = none ∧
    indexed zeros (putOpen zeros 10 ++ [1, 129, 0, 7, 0, 0]) = none := by decide

end NoiseCatalog.Shard
