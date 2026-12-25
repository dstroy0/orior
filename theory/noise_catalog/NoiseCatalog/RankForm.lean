/-!
# The rank form of a wide element

A crystal of a wide element can hold each sample as its rank among the distinct values, beside a table of those
values. The element takes 32 bits or 64. This file models that form as `entry_listing.c` writes and reads it.

1. `joined` and `split`: an element's word is its lanes joined, the high plane first (`entry_rank_lanes_key`).
2. `keyOf` and `wordOf`: a float's word turns to a key that sorts as the float does (`entry_rank_key`).
3. `sorted`: a pass for each 16-bit digit, the least first (`entry_rank_sorted`). `dedupe` then keeps each key once.
4. `search`: the rank of a key among the sorted keys (`entry_rank_of`).
5. `tableWords` and `readTable`: the table as steps over a square, and the checks of the read (`entry_rank_keys`).

`half` is the sign bit, and a word lies below `2 * half`. It stays a variable, and each theorem holds at any width.
kcr codes the ranks and the table. That code is a bijection of its own, and it lies outside this model.

- `split_joined`: the lanes come back from the word.
- `wordOf_keyOf` and `keyOf_wordOf`: the turn of a float is a bijection on the words.
- `key_negative`, `key_positive` and `key_signs`: the keys order as the floats do.
- `sorted_ascending` and `mem_sorted`: the passes sort the keys, and they lose none.
- `search_finds`: the search ends at the one index that holds the key.
- `side_holds` and `side_least`: the side is the least whose square holds the table.
- `readTable_tableWords`: the read takes every table that the writer writes.
- `readTable_only`: a table has one form alone. Any words that the read takes are the words that the writer writes.
- `decode_encode`: the whole form restores each lane of each sample.
-/

namespace NoiseCatalog.RankForm

/-! ## The lanes of a word -/

/-- The words of a lane, 2^16 in the C. -/
def base : Nat := 65536

theorem base_pos : 0 < base := by decide

/-- `entry_rank_lanes_key`: the lanes joined, the high plane first. -/
def joined (lanes : List Nat) : Nat := lanes.foldl (fun w lane => w * base + lane) 0

/-- The lanes of a word, the high plane first: the shift and the mask of `entry_ranks_decode`. -/
def split : Nat → Nat → List Nat
  | 0, _ => []
  | p + 1, w => split p (w / base) ++ [w % base]

/-- An induction that adds each lane at the end, as the C joins them. -/
theorem snoc_induction {P : List Nat → Prop} (nil : P []) (snoc : ∀ xs x, P xs → P (xs ++ [x])) (l : List Nat) :
    P l := by
  have key : ∀ r : List Nat, P r.reverse := by
    intro r
    induction r with
    | nil => exact nil
    | cons x xs ih =>
      rw [List.reverse_cons]
      exact snoc _ x ih
  have := key l.reverse
  rwa [List.reverse_reverse] at this

theorem split_foldl (lanes : List Nat) (h : ∀ x ∈ lanes, x < base) : split lanes.length (joined lanes) = lanes := by
  induction lanes using snoc_induction with
  | nil => rfl
  | snoc xs x ih =>
    have hx : x < base := h x (by simp)
    have hj : joined (xs ++ [x]) = joined xs * base + x := by simp [joined, List.foldl_append]
    have hd : (joined xs * base + x) / base = joined xs := by
      rw [Nat.mul_comm, Nat.mul_add_div base_pos, Nat.div_eq_of_lt hx, Nat.add_zero]
    have hm : (joined xs * base + x) % base = x := by
      rw [Nat.mul_comm, Nat.mul_add_mod, Nat.mod_eq_of_lt hx]
    rw [List.length_append, List.length_singleton, hj]
    simp only [split, hd, hm]
    rw [ih (fun y hy => h y (by simp [hy]))]

/-- The lanes come back from the word. -/
theorem split_joined (p : Nat) (lanes : List Nat) (hp : lanes.length = p) (h : ∀ x ∈ lanes, x < base) :
    split p (joined lanes) = lanes := by
  subst hp
  exact split_foldl lanes h

theorem joined_lt (lanes : List Nat) (h : ∀ x ∈ lanes, x < base) : joined lanes < base ^ lanes.length := by
  induction lanes using snoc_induction with
  | nil => simp [joined]
  | snoc xs x ih =>
    have hx : x < base := h x (by simp)
    have hi := ih (fun y hy => h y (by simp [hy]))
    have hj : joined (xs ++ [x]) = joined xs * base + x := by simp [joined, List.foldl_append]
    rw [hj, List.length_append, List.length_singleton, Nat.pow_succ]
    have : (joined xs + 1) * base ≤ base ^ xs.length * base := Nat.mul_le_mul_right _ hi
    rw [Nat.succ_mul] at this
    omega

/-! ## The key of a word -/

/-- `entry_rank_key`: a float below 0 flips each bit, and a float above 0 sets the sign. -/
def keyOf (half : Nat) (floats : Bool) (w : Nat) : Nat :=
  if floats then (if half ≤ w then 2 * half - 1 - w else w + half) else w

/-- `entry_rank_word`: the word of a key. -/
def wordOf (half : Nat) (floats : Bool) (k : Nat) : Nat :=
  if floats then (if half ≤ k then k - half else 2 * half - 1 - k) else k

theorem keyOf_lt (half : Nat) (floats : Bool) (w : Nat) (h : w < 2 * half) : keyOf half floats w < 2 * half := by
  unfold keyOf
  repeat' split
  all_goals omega

theorem wordOf_keyOf (half : Nat) (floats : Bool) (w : Nat) (h : w < 2 * half) :
    wordOf half floats (keyOf half floats w) = w := by
  unfold wordOf keyOf
  repeat' split
  all_goals omega

theorem keyOf_wordOf (half : Nat) (floats : Bool) (k : Nat) (h : k < 2 * half) :
    keyOf half floats (wordOf half floats k) = k := by
  unfold wordOf keyOf
  repeat' split
  all_goals omega

/-- Of two floats below 0, the greater word is the lesser float, and its key is the lesser. -/
theorem key_negative (half v w : Nat) (hv : half ≤ v) (hvw : v < w) (hw : w < 2 * half) :
    keyOf half true w < keyOf half true v := by
  simp only [keyOf, ↓reduceIte]
  repeat' split
  all_goals omega

/-- Of two floats above 0, the greater word has the greater key. -/
theorem key_positive (half v w : Nat) (hvw : v < w) (hw : w < half) : keyOf half true v < keyOf half true w := by
  simp only [keyOf, ↓reduceIte]
  repeat' split
  all_goals omega

/-- The key of a float below 0 lies under the key of each float above 0. -/
theorem key_signs (half v w : Nat) (hv : half ≤ v) (hv2 : v < 2 * half) (hw : w < half) :
    keyOf half true v < keyOf half true w := by
  simp only [keyOf, ↓reduceIte]
  repeat' split
  all_goals omega

/-! ## The sort -/

/-- One pass: the keys of each digit in turn, each digit's keys in the order that they came. -/
def pass (j : Nat) (ks : List Nat) : List Nat :=
  (List.range base).flatMap (fun d => ks.filter (fun k => k / base ^ j % base == d))

/-- `entry_rank_sorted`: a pass for each digit, the least first. -/
def sorted : Nat → List Nat → List Nat
  | 0, ks => ks
  | p + 1, ks => pass p (sorted p ks)

theorem mem_pass (j : Nat) (ks : List Nat) (x : Nat) : x ∈ pass j ks ↔ x ∈ ks := by
  unfold pass
  simp only [List.mem_flatMap, List.mem_range, List.mem_filter, beq_iff_eq]
  constructor
  · rintro ⟨_, _, h, _⟩
    exact h
  · intro h
    exact ⟨_, Nat.mod_lt _ base_pos, h, rfl⟩

theorem mem_sorted (p : Nat) (ks : List Nat) (x : Nat) : x ∈ sorted p ks ↔ x ∈ ks := by
  induction p with
  | zero => rfl
  | succ p ih => rw [sorted, mem_pass, ih]

/-- A pass keeps the order of the lower digits where its own digits tie. -/
theorem pass_ascending (j : Nat) (ks : List Nat) (h : ks.Pairwise (fun a b => a % base ^ j ≤ b % base ^ j)) :
    (pass j ks).Pairwise (fun a b => a % base ^ (j + 1) ≤ b % base ^ (j + 1)) := by
  unfold pass
  rw [List.pairwise_flatMap]
  constructor
  · intro d _
    have hf := h.filter (fun k => k / base ^ j % base == d)
    refine hf.imp_of_mem ?_
    intro a b ha hb hab
    have ha2 := (List.mem_filter.mp ha).2
    have hb2 := (List.mem_filter.mp hb).2
    simp only [beq_iff_eq] at ha2 hb2
    rw [Nat.mod_pow_succ, Nat.mod_pow_succ, ha2, hb2]
    exact Nat.add_le_add_right hab _
  · refine List.pairwise_lt_range.imp ?_
    intro d e hde a ha b hb
    have ha2 := (List.mem_filter.mp ha).2
    have hb2 := (List.mem_filter.mp hb).2
    simp only [beq_iff_eq] at ha2 hb2
    rw [Nat.mod_pow_succ, Nat.mod_pow_succ, ha2, hb2]
    have hlow : a % base ^ j < base ^ j := Nat.mod_lt _ (Nat.pow_pos base_pos)
    have hmul : base ^ j * (d + 1) ≤ base ^ j * e := Nat.mul_le_mul_left _ hde
    rw [Nat.mul_succ] at hmul
    generalize a % base ^ j = x at hlow ⊢
    generalize b % base ^ j = y
    omega

theorem sorted_digits (p : Nat) (ks : List Nat) :
    (sorted p ks).Pairwise (fun a b => a % base ^ p ≤ b % base ^ p) := by
  induction p with
  | zero =>
    simp only [Nat.pow_zero, Nat.mod_one, Nat.le_refl]
    exact List.pairwise_of_forall (fun _ _ => trivial)
  | succ p ih => exact pass_ascending p _ ih

/-- The passes sort keys of `p` digits. -/
theorem sorted_ascending (p : Nat) (ks : List Nat) (h : ∀ k ∈ ks, k < base ^ p) :
    (sorted p ks).Pairwise (· ≤ ·) := by
  refine (sorted_digits p ks).imp_of_mem ?_
  intro a b ha hb hab
  rwa [Nat.mod_eq_of_lt (h a ((mem_sorted p ks a).mp ha)), Nat.mod_eq_of_lt (h b ((mem_sorted p ks b).mp hb))] at hab

/-- The keys once each, from `last` on: the loop of `entry_ranks_keyed`. -/
def dedupeFrom (last : Nat) : List Nat → List Nat
  | [] => []
  | k :: ks => if k = last then dedupeFrom last ks else k :: dedupeFrom k ks

/-- The keys once each. The first key always stays. -/
def dedupe : List Nat → List Nat
  | [] => []
  | k :: ks => k :: dedupeFrom k ks

theorem dedupeFrom_spec (ks : List Nat) (last : Nat) (h : (last :: ks).Pairwise (· ≤ ·)) :
    (last :: dedupeFrom last ks).Pairwise (· < ·) ∧ ∀ x, x ∈ last :: dedupeFrom last ks ↔ x ∈ last :: ks := by
  induction ks generalizing last with
  | nil => simp [dedupeFrom]
  | cons k ks ih =>
    obtain ⟨hl, hks⟩ := List.pairwise_cons.mp h
    have hlk : last ≤ k := hl k (by simp)
    obtain ⟨i1, i2⟩ := ih k hks
    unfold dedupeFrom
    split
    · rename_i heq
      subst heq
      refine ⟨i1, fun x => ?_⟩
      rw [i2 x]
      simp
    · rename_i hne
      refine ⟨List.pairwise_cons.mpr ⟨?_, i1⟩, fun x => ?_⟩
      · intro x hx
        rcases List.mem_cons.mp hx with rfl | hx
        · omega
        · have := (List.pairwise_cons.mp i1).1 x hx
          omega
      · rw [List.mem_cons, i2 x, ← List.mem_cons]

theorem dedupe_spec (ks : List Nat) (h : ks.Pairwise (· ≤ ·)) :
    (dedupe ks).Pairwise (· < ·) ∧ ∀ x, x ∈ dedupe ks ↔ x ∈ ks := by
  cases ks with
  | nil => simp [dedupe]
  | cons k ks => exact dedupeFrom_spec ks k h

/-! ## The search -/

/-- `entry_rank_of`: the search by halves over `keys`, from `low` to `high`. -/
def search (keys : List Nat) (key : Nat) : Nat → Nat → Nat → Nat
  | 0, low, _ => low
  | fuel + 1, low, high =>
    if low < high then
      if keys.getD (low + (high - low) / 2) 0 < key then search keys key fuel (low + (high - low) / 2 + 1) high
      else search keys key fuel low (low + (high - low) / 2)
    else low

/-- The search ends at the index that holds the key. -/
theorem search_finds (keys : List Nat) (hk : keys.Pairwise (· < ·)) (r : Nat) (hr : r < keys.length)
    (fuel low high : Nat) (hl : low ≤ r) (hh : r ≤ high) (hb : high ≤ keys.length) (hf : high - low ≤ fuel) :
    search keys keys[r] fuel low high = r := by
  induction fuel generalizing low high with
  | zero =>
    unfold search
    omega
  | succ fuel ih =>
    unfold search
    split
    · rename_i hlt
      have hm : low + (high - low) / 2 < keys.length := by omega
      rw [List.getD_eq_getElem?_getD, List.getElem?_eq_getElem hm, Option.getD_some]
      split
      · rename_i hless
        have : low + (high - low) / 2 < r := by
          rcases Nat.lt_or_ge (low + (high - low) / 2) r with h | h
          · exact h
          · rcases Nat.lt_or_eq_of_le h with h | h
            · have := List.pairwise_iff_getElem.mp hk r _ hr hm h
              omega
            · simp only [← h] at hless
              omega
        exact ih _ _ (by omega) hh hb (by omega)
      · rename_i hnot
        have : r ≤ low + (high - low) / 2 := by
          rcases Nat.lt_or_ge (low + (high - low) / 2) r with h | h
          · exact absurd (List.pairwise_iff_getElem.mp hk _ r hm hr h) hnot
          · exact h
        exact ih _ _ hl this (by omega) (by omega)
    · omega

/-- The rank of a key among the sorted keys. -/
def rankOf (keys : List Nat) (key : Nat) : Nat := search keys key keys.length 0 keys.length

theorem rankOf_spec (keys : List Nat) (hk : keys.Pairwise (· < ·)) (key : Nat) (h : key ∈ keys) :
    rankOf keys key < keys.length ∧ keys.getD (rankOf keys key) 0 = key := by
  obtain ⟨r, hr, rfl⟩ := List.getElem_of_mem h
  have hs : rankOf keys keys[r] = r :=
    search_finds keys hk r hr _ _ _ (Nat.zero_le _) (Nat.le_of_lt hr) (Nat.le_refl _) (by omega)
  rw [hs]
  exact ⟨hr, by rw [List.getD_eq_getElem?_getD, List.getElem?_eq_getElem hr, Option.getD_some]⟩

/-! ## The square of the table -/

/-- The loop of `entry_rank_side`. -/
def sideFrom (ranks : Nat) : Nat → Nat → Nat
  | 0, side => side
  | fuel + 1, side => if side * side < ranks then sideFrom ranks fuel (side + 1) else side

/-- `entry_rank_side`: the least side, from 1, whose square holds `ranks`. -/
def sideOf (ranks : Nat) : Nat := sideFrom ranks ranks 1

theorem sideFrom_spec (ranks fuel side : Nat) (hf : ranks ≤ side + fuel) (hs : 0 < side)
    (hb : ∀ s, 0 < s → s < side → s * s < ranks) :
    ranks ≤ sideFrom ranks fuel side * sideFrom ranks fuel side ∧
      ∀ s, 0 < s → s < sideFrom ranks fuel side → s * s < ranks := by
  induction fuel generalizing side with
  | zero =>
    refine ⟨?_, hb⟩
    have : side * 1 ≤ side * side := Nat.mul_le_mul_left _ hs
    simp only [sideFrom]
    omega
  | succ fuel ih =>
    unfold sideFrom
    split
    · rename_i hlt
      refine ih (side + 1) (by omega) (by omega) ?_
      intro s h0 h1
      rcases Nat.lt_or_eq_of_le (Nat.le_of_lt_succ h1) with h | h
      · exact hb s h0 h
      · subst h
        exact hlt
    · exact ⟨by omega, hb⟩

theorem side_holds (ranks : Nat) : ranks ≤ sideOf ranks * sideOf ranks :=
  (sideFrom_spec ranks ranks 1 (by omega) (by omega) (by omega)).1

theorem side_least (ranks s : Nat) (h0 : 0 < s) (h : ranks ≤ s * s) : sideOf ranks ≤ s := by
  rcases Nat.lt_or_ge s (sideOf ranks) with hlt | hge
  · have := (sideFrom_spec ranks ranks 1 (by omega) (by omega) (by omega)).2 s h0 hlt
    omega
  · exact hge

/-- A table of `KREP_RANKS_MOST` values at most takes a side of 256 at most. -/
theorem side_most (ranks : Nat) (h : ranks ≤ base) : sideOf ranks ≤ 256 :=
  side_least ranks 256 (by omega) h

/-! ## The steps of the table -/

/-- Each key less the one before it. -/
def stepsFrom (last : Nat) : List Nat → List Nat
  | [] => []
  | k :: ks => (k - last) :: stepsFrom k ks

/-- The words of the square: the first key, the steps, and 0 past the table. -/
def tableWords (keys : List Nat) : List Nat :=
  stepsFrom 0 keys ++ List.replicate (sideOf keys.length * sideOf keys.length - keys.length) 0

/-- The keys after `key` from their steps. A step of 0, or one past `width`, breaks the table. -/
def readSteps (width key : Nat) : List Nat → Option (List Nat)
  | [] => some []
  | s :: ss => if s = 0 ∨ width - key < s then none else (readSteps width (key + s) ss).map ((key + s) :: ·)

/-- `entry_rank_keys`: the keys from the words of the square, or none where a check breaks. -/
def readTable (width ranks : Nat) (words : List Nat) : Option (List Nat) :=
  if words.length = sideOf ranks * sideOf ranks ∧ (words.drop ranks).all (· == 0) then
    match words.take ranks with
    | [] => some []
    | first :: ss => (readSteps width first ss).map (first :: ·)
  else none

theorem stepsFrom_length (last : Nat) (ks : List Nat) : (stepsFrom last ks).length = ks.length := by
  induction ks generalizing last with
  | nil => rfl
  | cons k ks ih => simp [stepsFrom, ih]

theorem readSteps_stepsFrom (width : Nat) (ks : List Nat) (key : Nat) (h : (key :: ks).Pairwise (· < ·))
    (hw : ∀ k ∈ ks, k ≤ width) : readSteps width key (stepsFrom key ks) = some ks := by
  induction ks generalizing key with
  | nil => rfl
  | cons k ks ih =>
    obtain ⟨hl, hks⟩ := List.pairwise_cons.mp h
    have hk : key < k := hl k (by simp)
    have hkw : k ≤ width := hw k (by simp)
    have hno : ¬ (k - key = 0 ∨ width - key < k - key) := by omega
    have hsum : key + (k - key) = k := by omega
    simp only [stepsFrom, readSteps, hno, ↓reduceIte, hsum]
    rw [ih k hks (fun x hx => hw x (by simp [hx]))]
    rfl

/-- The read takes every table that the writer writes, and gives its keys. -/
theorem readTable_tableWords (width : Nat) (keys : List Nat) (h : keys.Pairwise (· < ·))
    (hw : ∀ k ∈ keys, k ≤ width) : readTable width keys.length (tableWords keys) = some keys := by
  have hside := side_holds keys.length
  have hlen := stepsFrom_length 0 keys
  have hl : (tableWords keys).length = sideOf keys.length * sideOf keys.length := by
    unfold tableWords
    rw [List.length_append, List.length_replicate, hlen]
    omega
  have hd : (tableWords keys).drop keys.length =
      List.replicate (sideOf keys.length * sideOf keys.length - keys.length) 0 := by
    unfold tableWords
    exact List.drop_left' hlen
  have ht : (tableWords keys).take keys.length = stepsFrom 0 keys := by
    unfold tableWords
    exact List.take_left' hlen
  unfold readTable
  rw [hl, hd, ht]
  have hz : (List.replicate (sideOf keys.length * sideOf keys.length - keys.length) 0).all (· == 0) = true := by
    rw [List.all_eq_true]
    intro x hx
    rw [(List.mem_replicate.mp hx).2]
    rfl
  simp only [hz, and_self, ↓reduceIte]
  cases keys with
  | nil => rfl
  | cons k ks =>
    simp only [stepsFrom, Nat.sub_zero]
    rw [readSteps_stepsFrom width ks k h (fun x hx => hw x (by simp [hx]))]
    rfl

theorem readSteps_only (width : Nat) (ss : List Nat) (key : Nat) (ks : List Nat) (hkey : key ≤ width)
    (h : readSteps width key ss = some ks) :
    (key :: ks).Pairwise (· < ·) ∧ (∀ k ∈ ks, k ≤ width) ∧ stepsFrom key ks = ss := by
  induction ss generalizing key ks with
  | nil =>
    cases h
    simp [stepsFrom]
  | cons s ss ih =>
    unfold readSteps at h
    split at h
    · cases h
    · rename_i hno
      cases hr : readSteps width (key + s) ss with
      | none => rw [hr] at h; cases h
      | some rest =>
        rw [hr] at h
        cases h
        obtain ⟨i1, i2, i3⟩ := ih (key + s) rest (by omega) hr
        refine ⟨List.pairwise_cons.mpr ⟨?_, i1⟩, ?_, ?_⟩
        · intro x hx
          rcases List.mem_cons.mp hx with rfl | hx
          · omega
          · have := (List.pairwise_cons.mp i1).1 x hx
            omega
        · intro x hx
          rcases List.mem_cons.mp hx with rfl | hx
          · omega
          · exact i2 x hx
        · have hsub : key + s - key = s := by omega
          simp only [stepsFrom, hsub, i3]

/-- A table has one form alone. Words that the read takes give keys that rise, and the writer writes those words. -/
theorem readTable_only (width ranks : Nat) (words keys : List Nat) (hw : ∀ w ∈ words, w ≤ width)
    (h : readTable width ranks words = some keys) :
    keys.Pairwise (· < ·) ∧ keys.length = ranks ∧ tableWords keys = words := by
  unfold readTable at h
  split at h
  · rename_i hc
    obtain ⟨hlen, hz⟩ := hc
    have hside := side_holds ranks
    have htl : (words.take ranks).length = ranks := by rw [List.length_take]; omega
    have hdrop : words.drop ranks = List.replicate (sideOf ranks * sideOf ranks - ranks) 0 := by
      rw [List.eq_replicate_iff]
      refine ⟨by rw [List.length_drop, hlen], ?_⟩
      intro x hx
      simpa using List.all_eq_true.mp hz x hx
    have key : keys.Pairwise (· < ·) ∧ stepsFrom 0 keys = words.take ranks := by
      cases ht : words.take ranks with
      | nil =>
        rw [ht] at h
        cases h
        exact ⟨List.Pairwise.nil, rfl⟩
      | cons first ss =>
        rw [ht] at h
        have hfirst : first ≤ width := hw first (List.mem_of_mem_take (i := ranks) (by rw [ht]; simp))
        cases hr : readSteps width first ss with
        | none => simp [hr] at h
        | some rest =>
          simp only [hr, Option.map_some, Option.some.injEq] at h
          subst h
          obtain ⟨i1, _, i3⟩ := readSteps_only width ss first rest hfirst hr
          exact ⟨i1, by simp only [stepsFrom, Nat.sub_zero, i3]⟩
    have hcount : keys.length = ranks := by rw [← stepsFrom_length 0 keys, key.2, htl]
    refine ⟨key.1, hcount, ?_⟩
    unfold tableWords
    rw [key.2, hcount, ← hdrop, List.take_append_drop]
  · cases h

/-! ## The whole form -/

/-- What a crystal of ranks holds, before kcr codes it. -/
structure Coded where
  count : Nat
  ranks : List Nat
  table : List Nat

/-- The sorted distinct keys of the samples: `entry_ranks_keyed`. A sample is the list of its lanes. -/
def keysOf (p half : Nat) (floats : Bool) (samples : List (List Nat)) : List Nat :=
  dedupe (sorted p (samples.map (fun s => keyOf half floats (joined s))))

/-- `entry_ranks_encode`: none where the distinct values pass `KREP_RANKS_MOST`. -/
def encode (p half : Nat) (floats : Bool) (samples : List (List Nat)) : Option Coded :=
  let keys := keysOf p half floats samples
  if keys.length ≤ base then
    some ⟨keys.length, samples.map (fun s => rankOf keys (keyOf half floats (joined s))), tableWords keys⟩
  else none

/-- `entry_ranks_decode`: none where the table breaks a check or a rank lies outside it. -/
def decode (p half : Nat) (floats : Bool) (c : Coded) : Option (List (List Nat)) :=
  match readTable (2 * half - 1) c.count c.table with
  | none => none
  | some keys =>
    if c.ranks.all (· < c.count) then some (c.ranks.map (fun r => split p (wordOf half floats (keys.getD r 0))))
    else none

/-- The samples that the form takes: `p` lanes each, and each lane a 16-bit word. -/
def Fits (p : Nat) (samples : List (List Nat)) : Prop := ∀ s ∈ samples, s.length = p ∧ ∀ x ∈ s, x < base

theorem keysOf_spec (p half : Nat) (floats : Bool) (samples : List (List Nat)) (hp : base ^ p = 2 * half)
    (hs : Fits p samples) :
    (keysOf p half floats samples).Pairwise (· < ·) ∧ (∀ k ∈ keysOf p half floats samples, k < 2 * half) ∧
      ∀ s ∈ samples, keyOf half floats (joined s) ∈ keysOf p half floats samples := by
  have hlt : ∀ k ∈ samples.map (fun s => keyOf half floats (joined s)), k < base ^ p := by
    intro k hk
    obtain ⟨s, hsm, rfl⟩ := List.mem_map.mp hk
    obtain ⟨hl, hx⟩ := hs s hsm
    have := joined_lt s hx
    rw [hl, hp] at this
    rw [hp]
    exact keyOf_lt half floats _ this
  obtain ⟨d1, d2⟩ := dedupe_spec _ (sorted_ascending p _ hlt)
  refine ⟨d1, ?_, ?_⟩
  · intro k hk
    rw [← hp]
    exact hlt k ((mem_sorted p _ k).mp ((d2 k).mp hk))
  · intro s hsm
    exact (d2 _).mpr ((mem_sorted p _ _).mpr (List.mem_map.mpr ⟨s, hsm, rfl⟩))

/-- Each rank fits the 16-bit lane that kcr codes. -/
theorem ranks_lane (p half : Nat) (floats : Bool) (samples : List (List Nat)) (c : Coded)
    (hp : base ^ p = 2 * half) (hs : Fits p samples) (h : encode p half floats samples = some c) :
    ∀ r ∈ c.ranks, r < c.count ∧ r < base := by
  obtain ⟨k1, _, k3⟩ := keysOf_spec p half floats samples hp hs
  unfold encode at h
  simp only at h
  split at h
  · rename_i hmost
    cases h
    intro r hr
    obtain ⟨s, hsm, rfl⟩ := List.mem_map.mp hr
    have := (rankOf_spec _ k1 _ (k3 s hsm)).1
    exact ⟨this, Nat.lt_of_lt_of_le this hmost⟩
  · cases h

/-- The form restores each lane of each sample. -/
theorem decode_encode (p half : Nat) (floats : Bool) (samples : List (List Nat)) (c : Coded)
    (hp : base ^ p = 2 * half) (hs : Fits p samples) (h : encode p half floats samples = some c) :
    decode p half floats c = some samples := by
  have hr := ranks_lane p half floats samples c hp hs h
  obtain ⟨k1, k2, k3⟩ := keysOf_spec p half floats samples hp hs
  unfold encode at h
  simp only at h
  split at h
  · cases h
    have hall : (samples.map (fun s => rankOf (keysOf p half floats samples) (keyOf half floats (joined s)))).all
        (· < (keysOf p half floats samples).length) = true := by
      rw [List.all_eq_true]
      intro r hrm
      simpa using (hr r hrm).1
    unfold decode
    simp only [readTable_tableWords (2 * half - 1) _ k1 (fun k hk => by have := k2 k hk; omega), hall, ↓reduceIte,
      List.map_map, Option.some.injEq]
    conv => rhs; rw [← List.map_id samples]
    refine List.map_congr_left ?_
    intro s hsm
    obtain ⟨hl, hx⟩ := hs s hsm
    have hj := joined_lt s hx
    rw [hl, hp] at hj
    simp only [Function.comp_apply, (rankOf_spec _ k1 _ (k3 s hsm)).2, wordOf_keyOf half floats _ hj, id_eq]
    exact split_joined p s hl hx
  · cases h

/-! ## Rows that the C repeats (utils/test/includes/compute/entry/rank_form_check.c) -/

/-- The keys of 32-bit floats: -1, -0, 0 and 1 rise in that order. -/
theorem float_rows : [0xBF800000, 0x80000000, 0, 0x3F800000].map (keyOf 0x80000000 true) =
    [0x407FFFFF, 0x7FFFFFFF, 0x80000000, 0xBF800000] := by decide

/-- Five keys take a square of 9 words: the first key, four steps, and four words of 0. -/
theorem table_row : tableWords [7, 9, 100, 65536, 70000] = [7, 2, 91, 65436, 4464, 0, 0, 0, 0] := by decide

/-- The read refuses a step of 0, a step past the width, and a word past the table. -/
theorem table_refused :
    readTable 0xFFFFFFFF 2 [7, 0, 0, 0] = none ∧ readTable 0xFFFFFFFF 2 [7, 0xFFFFFFF9, 0, 0] = none ∧
      readTable 0xFFFFFFFF 2 [7, 2, 0, 1] = none ∧ readTable 0xFFFFFFFF 2 [7, 0xFFFFFFF8, 0, 0] =
        some [7, 0xFFFFFFFF] := by decide

/-- The sides at the edges of a square. -/
theorem side_rows : [1, 2, 4, 5, 9, 10].map sideOf = [1, 2, 2, 3, 3, 4] := by decide

end NoiseCatalog.RankForm
