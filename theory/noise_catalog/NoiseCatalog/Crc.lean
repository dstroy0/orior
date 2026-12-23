/-
orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
-/
/-!
# The CRC-32 of zip and its fold

A bridge checks each file that it writes against the CRC-32 of the original. A FITS grid gives its rows out of the
file's order. The writer then folds the CRC of each piece into the CRC of the whole. This file models `zip_crc.c`.

- `fast_is`: the loop of `zip_crc32_continue`, eight bytes a step through the tables, gives the CRC of its bytes.
- `continue_is`: a file read in parts takes the CRC of the whole.
- `product_slide`: `zip_crc_product` by a power of x moves a CRC past as many zero bits.
- `shift_is`: the squares of `zip_crc_shift` give that power for any count of bytes.
- `combined_is`: `zip_crc32_combined` gives the CRC of two runs of bytes from the CRC of each.
- `folded`: the same over any count of runs.
- `gapped`: the same where a gap of the file goes before each run, as in a TIFF file.

The kernel evaluates each sum on the 32 words of one bit, and `basis` takes it to every word.
-/

namespace NoiseCatalog.Crc

abbrev Word := BitVec 32
abbrev Byte := BitVec 8

/-- `ZIP_CRC_POLY`, the polynomial with the term x^0 at bit 31. -/
def poly : Word := 0xEDB88320#32

/-- The term x^0. -/
def one : Word := 0x80000000#32

/-- A word times x: one term up, with x^32 back by the polynomial. -/
def times (v : Word) : Word := if v.getLsbD 0 then (v >>> 1) ^^^ poly else v >>> 1

/-- A word times x to the power `n`. -/
def slide : Nat → Word → Word
  | 0, v => v
  | n + 1, v => slide n (times v)

/-! ## Sums of words -/

/-- A map that takes a sum of words to the sum of their values. -/
def Additive (f : Word → Word) : Prop := ∀ a b, f (a ^^^ b) = f a ^^^ f b

theorem swap4 (a b c d : Word) : (a ^^^ b) ^^^ (c ^^^ d) = (a ^^^ c) ^^^ (b ^^^ d) := by
  simp only [BitVec.xor_assoc]
  congr 1
  simp only [← BitVec.xor_assoc]
  rw [BitVec.xor_comm b c]

theorem additive_zero (f : Word → Word) (h : Additive f) : f 0#32 = 0#32 := by
  have := h 0#32 0#32
  simpa using this

/-- Two such maps that agree on each word of one bit agree on every word. -/
theorem basis (f g : Word → Word) (hf : Additive f) (hg : Additive g)
    (h : ∀ i : Fin 32, f (BitVec.twoPow 32 i) = g (BitVec.twoPow 32 i)) (v : Word) : f v = g v := by
  have key : ∀ k, k ≤ 32 → ∀ v : Word, (∀ i, k ≤ i → v.getLsbD i = false) → f v = g v := by
    intro k
    induction k with
    | zero =>
      intro _ v hv
      have h0 : v = 0#32 := by
        apply BitVec.eq_of_getLsbD_eq
        intro i _
        simpa using hv i (Nat.zero_le i)
      rw [h0, additive_zero f hf, additive_zero g hg]
    | succ k ih =>
      intro hk v hv
      by_cases hb : v.getLsbD k = true
      · have e : v = (v ^^^ BitVec.twoPow 32 k) ^^^ BitVec.twoPow 32 k := by
          rw [BitVec.xor_assoc, BitVec.xor_self, BitVec.xor_zero]
        rw [e, hf, hg, h ⟨k, by omega⟩]
        congr 1
        apply ih (by omega)
        intro i hi
        rw [BitVec.getLsbD_xor, BitVec.getLsbD_twoPow]
        by_cases hik : k = i
        · subst hik
          simp [hb, show k < 32 by omega]
        · simp [hik, hv i (by omega)]
      · apply ih (by omega)
        intro i hi
        by_cases hik : k = i
        · subst hik
          simpa using hb
        · exact hv i (by omega)
  exact key 32 (Nat.le_refl _) v (fun i hi => BitVec.getLsbD_of_ge v i hi)

theorem additive_comp (f g : Word → Word) (hf : Additive f) (hg : Additive g) : Additive fun v => f (g v) := by
  intro a b
  simp only [hg a b, hf (g a) (g b)]

theorem additive_sum (f g : Word → Word) (hf : Additive f) (hg : Additive g) : Additive fun v => f v ^^^ g v := by
  intro a b
  simp only [hf a b, hg a b, swap4]

theorem additive_and (m : Word) : Additive fun v => v &&& m := by
  intro a b
  apply BitVec.eq_of_getLsbD_eq
  intro i _
  simp only [BitVec.getLsbD_and, BitVec.getLsbD_xor]
  cases a.getLsbD i <;> cases b.getLsbD i <;> cases m.getLsbD i <;> rfl

theorem additive_right (n : Nat) : Additive fun v => v >>> n := by
  intro a b
  apply BitVec.eq_of_getLsbD_eq
  intro i _
  simp only [BitVec.getLsbD_ushiftRight, BitVec.getLsbD_xor]

theorem additive_left (n : Nat) : Additive fun v => v <<< n := by
  intro a b
  apply BitVec.eq_of_getLsbD_eq
  intro i _
  simp only [BitVec.getLsbD_shiftLeft, BitVec.getLsbD_xor]
  cases a.getLsbD (i - n) <;> cases b.getLsbD (i - n) <;> cases decide (i < 32) <;> cases decide (i < n) <;> rfl

theorem times_sum (v : Word) : times v = (v >>> 1) ^^^ (if v.getLsbD 0 then poly else 0#32) := by
  unfold times
  split <;> simp

theorem additive_times : Additive times := by
  intro a b
  simp only [times_sum]
  rw [show (a ^^^ b) >>> 1 = a >>> 1 ^^^ b >>> 1 from additive_right 1 a b, BitVec.getLsbD_xor, swap4]
  congr 1
  cases a.getLsbD 0 <;> cases b.getLsbD 0 <;> simp

theorem additive_slide (n : Nat) : Additive (slide n) := by
  induction n with
  | zero => exact fun _ _ => rfl
  | succ n ih => exact additive_comp (slide n) times ih additive_times

theorem slide_add (m n : Nat) (v : Word) : slide (m + n) v = slide n (slide m v) := by
  induction m generalizing v with
  | zero => rw [Nat.zero_add, slide]
  | succ m ih => rw [Nat.succ_add, slide, slide, ih]

theorem times_slide (n : Nat) (v : Word) : times (slide n v) = slide n (times v) := by
  have h1 := slide_add n 1 v
  have h2 := slide_add 1 n v
  rw [Nat.add_comm] at h1
  rw [h1] at h2
  exact h2

/-! ## The CRC of some bytes -/

/-- The CRC's word after some bytes, each byte into the low end and then eight terms up. -/
def raw : Word → List Byte → Word
  | s, [] => s
  | s, b :: bs => raw (slide 8 (s ^^^ b.setWidth 32)) bs

/-- The CRC-32 of `bs` after bytes whose CRC-32 is `before`, 0 for none. -/
def crc (before : Word) (bs : List Byte) : Word := raw (before ^^^ BitVec.allOnes 32) bs ^^^ BitVec.allOnes 32

theorem raw_append (s : Word) (as bs : List Byte) : raw s (as ++ bs) = raw (raw s as) bs := by
  induction as generalizing s with
  | nil => rfl
  | cons a as ih => simp only [List.cons_append, raw, ih]

/-- The word before some bytes moves past them, and the bytes add their own. -/
theorem raw_split (s : Word) (bs : List Byte) : raw s bs = slide (8 * bs.length) s ^^^ raw 0#32 bs := by
  induction bs generalizing s with
  | nil => simp [raw, slide]
  | cons b bs ih =>
    rw [raw, raw, ih, ih (slide 8 (0#32 ^^^ b.setWidth 32)), additive_slide 8 s, additive_slide 8 0#32,
      additive_zero _ (additive_slide 8), additive_slide _ (slide 8 s), BitVec.zero_xor, List.length_cons,
      show 8 * (bs.length + 1) = 8 + 8 * bs.length by omega, slide_add, BitVec.xor_assoc]

/-- A file read in parts takes the CRC of the whole. -/
theorem continue_is (before : Word) (as bs : List Byte) : crc (crc before as) bs = crc before (as ++ bs) := by
  unfold crc
  rw [raw_append, BitVec.xor_assoc, BitVec.xor_self, BitVec.xor_zero]

/-! ## The loop through the tables -/

/-- `zip_crc_slices[row][v]`: a byte past itself and the `row` bytes after it. -/
def table (row : Nat) (v : Word) : Word := slide (8 * (row + 1)) v

/-- Four bytes as one word, the first at the low end. -/
def word (b0 b1 b2 b3 : Byte) : Word :=
  b0.setWidth 32 ^^^ (b1.setWidth 32 <<< 8) ^^^ (b2.setWidth 32 <<< 16) ^^^ (b3.setWidth 32 <<< 24)

/-- One step of eight bytes in `zip_crc32_continue`. -/
def eight (s : Word) (b0 b1 b2 b3 b4 b5 b6 b7 : Byte) : Word :=
  let low := s ^^^ word b0 b1 b2 b3
  let high := word b4 b5 b6 b7
  table 7 (low &&& 0xFF#32) ^^^ table 6 ((low >>> 8) &&& 0xFF#32) ^^^ table 5 ((low >>> 16) &&& 0xFF#32) ^^^
    table 4 (low >>> 24) ^^^ table 3 (high &&& 0xFF#32) ^^^ table 2 ((high >>> 8) &&& 0xFF#32) ^^^
    table 1 ((high >>> 16) &&& 0xFF#32) ^^^ table 0 (high >>> 24)

/-- The loops of `zip_crc32_continue`: eight bytes a step, then each byte short of eight. -/
def fast : Word → List Byte → Word
  | s, b0 :: b1 :: b2 :: b3 :: b4 :: b5 :: b6 :: b7 :: bs => fast (eight s b0 b1 b2 b3 b4 b5 b6 b7) bs
  | s, b :: bs => fast (table 0 ((s ^^^ b.setWidth 32) &&& 0xFF#32) ^^^ (s >>> 8)) bs
  | s, [] => s

/-- A word past four bytes, by its own four bytes. -/
theorem four_rows (v : Word) : slide 32 v = slide 32 (v &&& 0xFF#32) ^^^ slide 24 ((v >>> 8) &&& 0xFF#32) ^^^
    slide 16 ((v >>> 16) &&& 0xFF#32) ^^^ slide 8 (v >>> 24) := by
  apply basis (slide 32) (fun v => slide 32 (v &&& 0xFF#32) ^^^ slide 24 ((v >>> 8) &&& 0xFF#32) ^^^
    slide 16 ((v >>> 16) &&& 0xFF#32) ^^^ slide 8 (v >>> 24)) (additive_slide 32)
  · have a := fun n k => additive_comp _ _ (additive_slide n) (additive_comp _ _ (additive_and 0xFF#32) (additive_right k))
    exact additive_sum _ _ (additive_sum _ _ (additive_sum _ _ (additive_comp _ _ (additive_slide 32)
      (additive_and 0xFF#32)) (a 24 8)) (a 16 16)) (additive_comp _ _ (additive_slide 8) (additive_right 24))
  · decide +kernel

theorem one_row (v : Word) : slide 8 v = slide 8 (v &&& 0xFF#32) ^^^ (v >>> 8) := by
  apply basis (slide 8) (fun v => slide 8 (v &&& 0xFF#32) ^^^ (v >>> 8)) (additive_slide 8)
  · exact additive_sum _ _ (additive_comp _ _ (additive_slide 8) (additive_and 0xFF#32)) (additive_right 8)
  · decide +kernel

theorem byte_low (b : Byte) : b.setWidth 32 &&& 0xFF#32 = b.setWidth 32 := by
  apply BitVec.eq_of_toNat_eq
  have := b.isLt
  simp only [BitVec.toNat_and, BitVec.toNat_setWidth, BitVec.toNat_ofNat]
  rw [Nat.mod_eq_of_lt (show b.toNat < 2 ^ 32 by omega), show 255 % 2 ^ 32 = 2 ^ 8 - 1 by decide,
    Nat.and_two_pow_sub_one_eq_mod, Nat.mod_eq_of_lt this]

theorem byte_out (b : Byte) : b.setWidth 32 >>> 8 = 0#32 := by
  apply BitVec.eq_of_toNat_eq
  have := b.isLt
  simp only [BitVec.toNat_ushiftRight, BitVec.toNat_setWidth, BitVec.toNat_ofNat, Nat.shiftRight_eq_div_pow]
  omega

/-- A byte `up` bits up a word has as many fewer terms to go. -/
theorem byte_up (b : Byte) : slide 32 (b.setWidth 32 <<< 8) = slide 24 (b.setWidth 32) ∧
    slide 32 (b.setWidth 32 <<< 16) = slide 16 (b.setWidth 32) ∧
      slide 32 (b.setWidth 32 <<< 24) = slide 8 (b.setWidth 32) := by
  have h : ∀ n k : Nat, (∀ i : Fin 32, slide 32 ((BitVec.twoPow 32 i &&& 0xFF#32) <<< k) =
      slide n (BitVec.twoPow 32 i &&& 0xFF#32)) →
        slide 32 (b.setWidth 32 <<< k) = slide n (b.setWidth 32) := by
    intro n k hi
    have := basis (fun v => slide 32 ((v &&& 0xFF#32) <<< k)) (fun v => slide n (v &&& 0xFF#32))
      (additive_comp _ _ (additive_slide 32) (additive_comp _ _ (additive_left k) (additive_and 0xFF#32)))
      (additive_comp _ _ (additive_slide n) (additive_and 0xFF#32)) hi (b.setWidth 32)
    simpa only [byte_low] using this
  exact ⟨h 24 8 (by decide +kernel), h 16 16 (by decide +kernel), h 8 24 (by decide +kernel)⟩

theorem raw_four (s : Word) (b0 b1 b2 b3 : Byte) : raw s [b0, b1, b2, b3] = slide 32 (s ^^^ word b0 b1 b2 b3) := by
  obtain ⟨h1, _, _⟩ := byte_up b1
  obtain ⟨_, h2, _⟩ := byte_up b2
  obtain ⟨_, _, h3⟩ := byte_up b3
  have a8 := additive_slide 8
  have a32 := additive_slide 32
  simp only [raw, word]
  simp only [a8 _ _, a32 _ _, h1, h2, h3, ← slide_add, BitVec.xor_assoc]

theorem eight_is (s : Word) (b0 b1 b2 b3 b4 b5 b6 b7 : Byte) :
    eight s b0 b1 b2 b3 b4 b5 b6 b7 = raw s [b0, b1, b2, b3, b4, b5, b6, b7] := by
  rw [show [b0, b1, b2, b3, b4, b5, b6, b7] = [b0, b1, b2, b3] ++ [b4, b5, b6, b7] from rfl, raw_append, raw_four,
    raw_four, additive_slide 32]
  unfold eight table
  generalize s ^^^ word b0 b1 b2 b3 = low
  generalize word b4 b5 b6 b7 = high
  have a32 := additive_slide 32
  conv => rhs; rw [four_rows low, four_rows high]
  simp only [a32 _ _, ← slide_add, BitVec.xor_assoc]

/-- The loops give the CRC's word after the bytes. -/
theorem fast_is (s : Word) (bs : List Byte) : fast s bs = raw s bs := by
  induction s, bs using fast.induct with
  | case1 s b0 b1 b2 b3 b4 b5 b6 b7 bs ih =>
    rw [fast, ih, eight_is, ← raw_append]
    rfl
  | case2 s b bs h ih =>
    have e : table 0 ((s ^^^ b.setWidth 32) &&& 0xFF#32) ^^^ (s >>> 8) = slide 8 (s ^^^ b.setWidth 32) := by
      rw [one_row (s ^^^ b.setWidth 32), show (s ^^^ b.setWidth 32) >>> 8 = s >>> 8 ^^^ b.setWidth 32 >>> 8 from
        additive_right 8 _ _, byte_out, BitVec.xor_zero]
      rfl
    rw [fast, ih, e, raw]
    exact h
  | case3 s => rfl

/-! ## The product and the shift -/

/-- The loop of `zip_crc_product`, from the bit `n - 1` of `left` down. -/
def product : Nat → Word → Word → Word → Word
  | 0, _, _, sum => sum
  | n + 1, left, multiplier, sum =>
    product n left (times multiplier) (sum ^^^ if left.getLsbD n then multiplier else 0#32)

theorem product_left (n : Nat) (a b m s t : Word) :
    product n (a ^^^ b) m (s ^^^ t) = product n a m s ^^^ product n b m t := by
  induction n generalizing m s t with
  | zero => rfl
  | succ n ih =>
    simp only [product]
    rw [← ih, swap4, BitVec.getLsbD_xor]
    congr 2
    cases a.getLsbD n <;> cases b.getLsbD n <;> simp

theorem product_right (n : Nat) (l a b s t : Word) :
    product n l (a ^^^ b) (s ^^^ t) = product n l a s ^^^ product n l b t := by
  induction n generalizing a b s t with
  | zero => rfl
  | succ n ih =>
    simp only [product]
    rw [← ih, swap4, additive_times a b]
    congr 2
    cases l.getLsbD n <;> simp

theorem additive_product_left (r : Word) : Additive fun l => product 32 l r 0#32 := by
  intro a b
  simpa using product_left 32 a b r 0#32 0#32

theorem additive_product_right (l : Word) : Additive fun r => product 32 l r 0#32 := by
  intro a b
  simpa using product_right 32 l a b 0#32 0#32

theorem product_one (r : Word) : product 32 one r 0#32 = r :=
  basis (fun r => product 32 one r 0#32) (fun r => r) (additive_product_right one) (fun _ _ => rfl)
    (by decide +kernel) r

theorem product_times (l r : Word) : product 32 (times l) r 0#32 = times (product 32 l r 0#32) := by
  apply basis (fun l => product 32 (times l) r 0#32) (fun l => times (product 32 l r 0#32))
    (additive_comp (fun l => product 32 l r 0#32) times (additive_product_left r) additive_times)
    (additive_comp times (fun l => product 32 l r 0#32) additive_times (additive_product_left r))
  intro i
  apply basis (fun r => product 32 (times (BitVec.twoPow 32 i)) r 0#32)
    (fun r => times (product 32 (BitVec.twoPow 32 i) r 0#32)) (additive_product_right _)
    (additive_comp times (fun r => product 32 (BitVec.twoPow 32 i) r 0#32) additive_times (additive_product_right _))
  revert i
  decide +kernel

/-- The product by x to the power `n` moves a word `n` terms up. -/
theorem product_slide (n : Nat) (r : Word) : product 32 (slide n one) r 0#32 = slide n r := by
  induction n with
  | zero => exact product_one r
  | succ n ih => rw [slide, ← times_slide, product_times, ih, times_slide, slide]

/-- The loop of `zip_crc_shift`. -/
def shift (count : Nat) (square power : Word) : Word :=
  if h : count = 0 then power
  else shift (count / 2) (product 32 square square 0#32)
    (if count % 2 = 1 then product 32 square power 0#32 else power)
termination_by count
decreasing_by omega

theorem shift_from (count n : Nat) (power : Word) :
    shift count (slide n one) power = slide (n * count) power := by
  induction count using Nat.strongRecOn generalizing n power with
  | ind count ih =>
    rw [shift]
    split
    · rename_i h
      rw [h, Nat.mul_zero, slide]
    · rename_i h
      rw [product_slide, ← slide_add, ih (count / 2) (by omega)]
      have hd := Nat.div_add_mod count 2
      have e : (n + n) * (count / 2) = n * (2 * (count / 2)) := by
        rw [← Nat.mul_assoc, Nat.mul_two]
      split
      · rename_i h1
        rw [product_slide, ← slide_add, e]
        congr 1
        rw [h1] at hd
        conv => rhs; rw [← hd, Nat.mul_add, Nat.mul_one]
        exact Nat.add_comm _ _
      · rename_i h1
        rw [e]
        congr 1
        congr 1
        omega

/-- `zip_crc_shift` starts at x^8 and at x^0, and gives x to the power of eight times the count. -/
theorem shift_is (count : Nat) : shift count 0x00800000#32 one = slide (8 * count) one := by
  rw [show 0x00800000#32 = slide 8 one by decide +kernel, shift_from]

/-- `zip_crc32_combined`. -/
def combined (before after : Word) (count : Nat) : Word :=
  product 32 (shift count 0x00800000#32 one) before 0#32 ^^^ after

/-- The CRC of two runs of bytes, from the CRC of each and the length of the second. -/
theorem combined_is (as bs : List Byte) : combined (crc 0#32 as) (crc 0#32 bs) bs.length = crc 0#32 (as ++ bs) := by
  unfold combined
  rw [shift_is, product_slide]
  unfold crc
  rw [BitVec.zero_xor, raw_append, raw_split (BitVec.allOnes 32) bs, raw_split (raw (BitVec.allOnes 32) as) bs,
    additive_slide _ (raw (BitVec.allOnes 32) as)]
  generalize slide (8 * bs.length) (raw (BitVec.allOnes 32) as) = a
  generalize slide (8 * bs.length) (BitVec.allOnes 32) = b
  rw [BitVec.xor_assoc, ← BitVec.xor_assoc b, ← BitVec.xor_assoc b, BitVec.xor_self, BitVec.zero_xor,
    BitVec.xor_assoc]

/-- The fold over any count of runs. -/
theorem folded (before : List Byte) (runs : List (List Byte)) :
    runs.foldl (fun c r => combined c (crc 0#32 r) r.length) (crc 0#32 before) = crc 0#32 (before ++ runs.flatten) := by
  induction runs generalizing before with
  | nil => simp
  | cons r runs ih => rw [List.foldl_cons, combined_is, ih, List.flatten_cons, List.append_assoc]

/-- The loop of `tiff_shard_ended`: each gap goes on from the CRC before it, and each chunk folds in from a CRC of its
own. `runs` holds a gap and the chunk after it, in the file's order, and the last gap ends the file. -/
theorem gapped (before : List Byte) (runs : List (List Byte × List Byte)) (last : List Byte) :
    crc (runs.foldl (fun c r => combined (crc c r.1) (crc 0#32 r.2) r.2.length) (crc 0#32 before)) last =
      crc 0#32 (before ++ (runs.flatMap fun r => r.1 ++ r.2) ++ last) := by
  induction runs generalizing before with
  | nil => simp [continue_is]
  | cons r runs ih => rw [List.foldl_cons, continue_is, combined_is, ih, List.flatMap_cons]; simp

/-- The CRC-32 of the nine digits, the check value of the standard. -/
theorem check_value : crc 0#32 [0x31#8, 0x32#8, 0x33#8, 0x34#8, 0x35#8, 0x36#8, 0x37#8, 0x38#8, 0x39#8] =
    0xCBF43926#32 := by decide +kernel

end NoiseCatalog.Crc
