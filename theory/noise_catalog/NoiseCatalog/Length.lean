/-
orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
-/
import NoiseCatalog.Range

/-!
# The length of kcr's code against the ideal length of its model

A model gives each list of decisions a weight: the product of the chances that it gave to the decisions. The ideal code
of the list is as long as the logarithm of the weight. This file sets the length of kcr's code against that ideal, on
exact integers. A code of `k` bytes counts as 256^k, and so no logarithm appears.

- `weights_whole`: the weights of all lists of `n` decisions sum to 65,536^n. The model shares out one whole.
- `put_length`: the same bound for the bytes before the drop of the zero bytes at the end.
- `encode_length`: the code takes 4 bytes at most over the ideal, and each 0 adds a factor of 257 / 256 at most.
- `better_model`: a model that gives a list a larger weight lowers that bound by the same factor.
- `few_short`: of all lists of `n` decisions, few have a short code, under any model.

The split of the range takes the floor of `range / 65536`. A 0 pays for the floor, and a 1 gains it. The last theorem
is the limit that true noise sets: a formula cannot shorten each list, whatever its terms.
-/

namespace NoiseCatalog.Length

open NoiseCatalog.Range

/-! ## The weight of a list -/

/-- The chance that the model gave the decision, in 1/65536. -/
def chance (z : Nat) (bit : Bool) : Nat := if bit then 65536 - z else z

/-- The product of the chances of the decisions after `past`. -/
def weight (zs : List Bool → Nat) : List Bool → List Bool → Nat
  | _, [] => 1
  | past, bit :: rest => chance (zs past) bit * weight zs (past ++ [bit]) rest

/-- The count of 0 decisions. -/
def zeros : List Bool → Nat
  | [] => 0
  | bit :: rest => (if bit then 0 else 1) + zeros rest

/-- Each list of `n` decisions, one time. -/
def lists : Nat → List (List Bool)
  | 0 => [[]]
  | n + 1 => (lists n).map (false :: ·) ++ (lists n).map (true :: ·)

theorem sum_scaled {A : Type} (l : List A) (c : Nat) (f : A → Nat) :
    (l.map fun a => c * f a).sum = c * (l.map f).sum := by
  induction l with
  | nil => rfl
  | cons a l ih => simp only [List.map_cons, List.sum_cons, ih, Nat.mul_add]

theorem weights_whole (zs : List Bool → Nat) (hz : ∀ p, zs p ≤ 65536) (n : Nat) (past : List Bool) :
    ((lists n).map (weight zs past)).sum = 65536 ^ n := by
  induction n generalizing past with
  | zero => rfl
  | succ n ih =>
    have h : ∀ bit, ((lists n).map (weight zs past ∘ (bit :: ·))).sum = chance (zs past) bit * 65536 ^ n := by
      intro bit
      rw [← ih (past ++ [bit]), ← sum_scaled]
      rfl
    rw [lists, List.map_append, List.sum_append, List.map_map, List.map_map, h, h, ← Nat.add_mul, Nat.pow_succ,
      Nat.mul_comm]
    have := hz past
    simp only [chance, Bool.false_eq_true, ↓reduceIte]
    congr 1
    omega

/-! ## One decision -/

/-- The part of the range that a decision keeps, against the part that its chance asks for. -/
theorem code_kept (e : Enc) (z : Nat) (bit : Bool) (hr : 2 ^ 24 ≤ e.range) :
    e.range * (chance z bit * if bit then 1 else 256) ≤ (codeE e z bit).range * (65536 * if bit then 1 else 257) := by
  have hq : 256 ≤ e.range / 65536 := by omega
  have hd := Nat.div_add_mod e.range 65536
  have hm := Nat.mod_lt e.range (show 0 < 65536 by decide)
  cases bit
  · simp only [codeE, chance, bound, Bool.false_eq_true, ↓reduceIte]
    have h1 : e.range * 256 ≤ e.range / 65536 * (65536 * 257) := by omega
    calc e.range * (z * 256) = e.range * 256 * z := by ac_rfl
      _ ≤ e.range / 65536 * (65536 * 257) * z := Nat.mul_le_mul_right _ h1
      _ = e.range / 65536 * z * (65536 * 257) := by ac_rfl
  · simp only [codeE, chance, bound, ↓reduceIte, Nat.mul_one]
    rw [Nat.mul_sub, Nat.sub_mul]
    apply Nat.sub_le_sub_left
    calc e.range / 65536 * z * 65536 = 65536 * (e.range / 65536) * z := by ac_rfl
      _ ≤ e.range * z := Nat.mul_le_mul_right _ (by omega)

/-- A shift multiplies the range by 256 and writes one byte. -/
theorem norm_scale (f : Nat) (e : Enc) (h : Inv e e.range) (hr : 1 ≤ e.range ∧ e.range < 2 ^ 32) :
    (normE f e).range * 256 ^ scale e = e.range * 256 ^ scale (normE f e) := by
  induction f generalizing e with
  | zero => rfl
  | succ f ih =>
    unfold normE
    split
    · rename_i hlt
      obtain ⟨hi, hrange, _, hs⟩ := grow_inv e h hlt
      have h1 := ih (grow e) hi (by omega)
      rw [hs, hrange, Nat.pow_succ] at h1
      apply Nat.eq_of_mul_eq_mul_right (show 0 < 256 by decide)
      calc (normE f (grow e)).range * 256 ^ scale e * 256 = (normE f (grow e)).range * (256 ^ scale e * 256) := by
            ac_rfl
        _ = 256 * e.range * 256 ^ scale (normE f (grow e)) := h1
        _ = e.range * 256 ^ scale (normE f (grow e)) * 256 := by ac_rfl
    · rfl

/-! ## A whole code -/

/-- The range and the shifts after a list of decisions, against the weight of the list. -/
theorem run_kept (zs : List Bool → Nat) (hz : ∀ p, 32 ≤ zs p ∧ zs p ≤ 65504) (bits past : List Bool) (e : Enc)
    (h : Live e) :
    e.range * 256 ^ scale (encodeRun zs past bits e) * (weight zs past bits * 256 ^ zeros bits) ≤
      (encodeRun zs past bits e).range * 256 ^ scale e * (65536 ^ bits.length * 257 ^ zeros bits) := by
  induction bits generalizing past e with
  | nil => simp [encodeRun, weight, zeros]
  | cons bit rest ih =>
    have hl := bitE_live e (zs past) bit h (hz past)
    obtain ⟨hi, hr1, hr2⟩ := codeE_inv e (zs past) bit h (hz past)
    have h1 := code_kept e (zs past) bit h.2.1
    have h2 := norm_scale 2 _ hi ⟨by omega, hr2⟩
    rw [(codeE_val e (zs past) bit).2.2.2.1] at h2
    have h3 := ih (past ++ [bit]) (bitE e (zs past) bit) hl
    show e.range * 256 ^ scale (encodeRun zs (past ++ [bit]) rest (bitE e (zs past) bit)) *
        (chance (zs past) bit * weight zs (past ++ [bit]) rest * 256 ^ ((if bit then 0 else 1) + zeros rest)) ≤
      (encodeRun zs (past ++ [bit]) rest (bitE e (zs past) bit)).range * 256 ^ scale e *
        (65536 ^ (rest.length + 1) * 257 ^ ((if bit then 0 else 1) + zeros rest))
    change (bitE e (zs past) bit).range * _ = _ * 256 ^ scale (bitE e (zs past) bit) at h2
    have u : ∀ b, b ^ (if bit then 0 else 1) = if bit then 1 else b := by
      intro b
      cases bit <;> simp
    rw [Nat.pow_add 256, Nat.pow_add 257, u 256, u 257, Nat.pow_succ]
    generalize weight zs (past ++ [bit]) rest = w at h3 ⊢
    generalize encodeRun zs (past ++ [bit]) rest (bitE e (zs past) bit) = last at h3 ⊢
    generalize bitE e (zs past) bit = next at h2 h3 hl
    generalize codeE e (zs past) bit = coded at h1 h2
    generalize chance (zs past) bit = c at h1 ⊢
    generalize (if bit then 1 else 256) = x at h1 ⊢
    generalize (if bit then 1 else 257) = y at h1 ⊢
    have hp : 0 < next.range * 256 ^ scale next := Nat.mul_pos (by have := hl.2.1; omega) (Nat.pow_pos (by decide))
    apply Nat.le_of_mul_le_mul_left _ hp
    calc next.range * 256 ^ scale next * (e.range * 256 ^ scale last * (c * w * (x * 256 ^ zeros rest)))
        = e.range * (c * x) * 256 ^ scale next * (next.range * 256 ^ scale last * (w * 256 ^ zeros rest)) := by ac_rfl
      _ ≤ coded.range * (65536 * y) * 256 ^ scale next *
          (last.range * 256 ^ scale next * (65536 ^ rest.length * 257 ^ zeros rest)) :=
        Nat.mul_le_mul (Nat.mul_le_mul_right _ h1) h3
      _ = coded.range * 256 ^ scale next * (65536 * y) *
          (last.range * 256 ^ scale next * (65536 ^ rest.length * 257 ^ zeros rest)) := by ac_rfl
      _ = next.range * 256 ^ scale e * (65536 * y) *
          (last.range * 256 ^ scale next * (65536 ^ rest.length * 257 ^ zeros rest)) := by rw [h2]
      _ = next.range * 256 ^ scale next *
          (last.range * 256 ^ scale e * (65536 ^ rest.length * 65536 * (y * 257 ^ zeros rest))) := by ac_rfl

theorem dropZeros_length (l : List Nat) : (dropZeros l).length ≤ l.length := by
  obtain ⟨k, hk⟩ := dropZeros_split l
  have := congrArg List.length hk
  rw [List.length_append] at this
  omega

/-- The bytes that the coder puts, before it drops the zero bytes at the end. -/
def put (zs : List Bool → Nat) (bits : List Bool) : List Nat := (finish (encodeRun zs [] bits start)).out.tail

/-- The bound on those bytes. A run of 0 decisions writes zero bytes alone, and so the stored code can hide its loss. -/
theorem put_length (zs : List Bool → Nat) (hz : ∀ p, 32 ≤ zs p ∧ zs p ≤ 65504) (bits : List Bool) :
    256 ^ (put zs bits).length * (weight zs [] bits * 256 ^ zeros bits) ≤
      256 ^ 4 * (65536 ^ bits.length * 257 ^ zeros bits) := by
  have h1 := run_kept zs hz bits [] start start_live
  have hl := run_live zs hz bits [] start start_live
  have h2 := (finish_num _ hl).2.1
  have h3 : (put zs bits).length = scale (encodeRun zs [] bits start) + 4 := by
    rw [put, List.length_tail, h2]
    rfl
  have h4 : (encodeRun zs [] bits start).range ≤ 0xFFFFFFFF := by have := hl.2.2; omega
  have h5 : 256 ^ scale (encodeRun zs [] bits start) * (weight zs [] bits * 256 ^ zeros bits) ≤
      65536 ^ bits.length * 257 ^ zeros bits := by
    apply Nat.le_of_mul_le_mul_left _ (show 0 < 0xFFFFFFFF by decide)
    rw [← Nat.mul_assoc]
    refine Nat.le_trans h1 ?_
    have : 256 ^ scale start = 1 := by decide
    rw [this, Nat.mul_one]
    exact Nat.mul_le_mul_right _ h4
  calc 256 ^ (put zs bits).length * (weight zs [] bits * 256 ^ zeros bits)
      = 256 ^ 4 * (256 ^ scale (encodeRun zs [] bits start) * (weight zs [] bits * 256 ^ zeros bits)) := by
        rw [h3, Nat.pow_add]; ac_rfl
    _ ≤ _ := Nat.mul_le_mul_left _ h5

/-- **The bound.** A list of weight `w` over `n` decisions has the ideal length log256 (65,536^n / w). The stored code
takes 4 bytes more at most, and each 0 of the list adds log256 (257 / 256) at most. -/
theorem encode_length (zs : List Bool → Nat) (hz : ∀ p, 32 ≤ zs p ∧ zs p ≤ 65504) (bits : List Bool) :
    256 ^ (encode zs bits).length * (weight zs [] bits * 256 ^ zeros bits) ≤
      256 ^ 4 * (65536 ^ bits.length * 257 ^ zeros bits) := by
  refine Nat.le_trans ?_ (put_length zs hz bits)
  exact Nat.mul_le_mul_right _ (Nat.pow_le_pow_right (by decide) (dropZeros_length _))

/-- What a formula must show for its efficacy. Its model gives the list a weight of 256^m times the other's or more, and
the bound on its code then falls by `m` bytes. -/
theorem better_model (zs old : List Bool → Nat) (hz : ∀ p, 32 ≤ zs p ∧ zs p ≤ 65504) (bits : List Bool) (m : Nat)
    (hw : 256 ^ m * weight old [] bits ≤ weight zs [] bits) :
    256 ^ ((encode zs bits).length + m) * (weight old [] bits * 256 ^ zeros bits) ≤
      256 ^ 4 * (65536 ^ bits.length * 257 ^ zeros bits) := by
  refine Nat.le_trans ?_ (encode_length zs hz bits)
  calc 256 ^ ((encode zs bits).length + m) * (weight old [] bits * 256 ^ zeros bits)
      = 256 ^ (encode zs bits).length * (256 ^ m * weight old [] bits * 256 ^ zeros bits) := by
        rw [Nat.pow_add]; ac_rfl
    _ ≤ _ := Nat.mul_le_mul_left _ (Nat.mul_le_mul_right _ hw)

/-! ## The limit of any code -/

/-- A list of bytes as one number, where each length has its own span. -/
def number : List Nat → Nat
  | [] => 0
  | b :: l => number l * 256 + b + 1

theorem number_back (a b : List Nat) (ha : ∀ x ∈ a, x < 256) (hb : ∀ x ∈ b, x < 256) (h : number a = number b) :
    a = b := by
  induction a generalizing b with
  | nil => cases b with
    | nil => rfl
    | cons y b => simp only [number] at h; omega
  | cons x a ih => cases b with
    | nil => simp only [number] at h; omega
    | cons y b =>
      simp only [number] at h
      have h1 := ha x (by simp)
      have h2 := hb y (by simp)
      have h3 : number a = number b := by omega
      rw [ih b (fun z hz => ha z (by simp [hz])) (fun z hz => hb z (by simp [hz])) h3, show x = y by omega]

theorem number_lt (l : List Nat) (k : Nat) (hl : ∀ x ∈ l, x < 256) (hk : l.length ≤ k) :
    255 * number l + 255 < 256 ^ (k + 1) := by
  induction l generalizing k with
  | nil =>
    have := Nat.pow_le_pow_right (show 0 < 256 by decide) (show 1 ≤ k + 1 by omega)
    simp only [number]
    omega
  | cons x l ih =>
    obtain ⟨k, rfl⟩ : ∃ j, k = j + 1 := ⟨k - 1, by simp only [List.length_cons] at hk; omega⟩
    have h1 := ih k (fun z hz => hl z (by simp [hz])) (by simp only [List.length_cons] at hk; omega)
    have h2 := hl x (by simp)
    rw [Nat.pow_succ]
    simp only [number]
    generalize 256 ^ (k + 1) = p at h1
    omega

/-- Different numbers below `n` are `n` at most. -/
theorem pigeons (n : Nat) (l : List Nat) (hd : l.Nodup) (hl : ∀ x ∈ l, x < n) : l.length ≤ n := by
  induction n generalizing l with
  | zero => cases l with
    | nil => exact Nat.le_refl _
    | cons x l => exact absurd (hl x (by simp)) (by omega)
  | succ n ih =>
    have h1 := ih (l.erase n) (hd.erase n) (by
      intro x hx
      have h2 := hl x (List.mem_of_mem_erase hx)
      have h3 : x ≠ n := fun h => by
        subst h
        exact (List.Nodup.not_mem_erase hd) hx
      omega)
    have h4 : l.length ≤ (l.erase n).length + 1 := by
      rw [List.length_erase]
      split <;> omega
    omega

/-- **The limit.** Take any code that gives each list back, kcr's or another's, and any lists that it stores in `k` bytes
or less. They are fewer than 256^(k + 1) / 255. -/
theorem few_short {A : Type} (code : A → List Nat) (byte : ∀ a, ∀ x ∈ code a, x < 256) (l : List A) (hd : l.Nodup)
    (back : ∀ a ∈ l, ∀ b ∈ l, code a = code b → a = b) (k : Nat) (hk : ∀ a ∈ l, (code a).length ≤ k) :
    255 * l.length < 256 ^ (k + 1) := by
  have h1 : (l.map fun a => number (code a)).Nodup := by
    rw [List.nodup_iff_pairwise_ne, List.pairwise_map]
    refine List.Pairwise.imp_of_mem ?_ hd
    intro a b ha hb hne h
    exact hne (back a ha b hb (number_back _ _ (byte a) (byte b) h))
  have h2 := pigeons ((256 ^ (k + 1) - 1) / 255) _ h1 (by
    intro x hx
    obtain ⟨a, ha, rfl⟩ := List.mem_map.mp hx
    have := number_lt (code a) k (byte a) (hk a ha)
    omega)
  rw [List.length_map] at h2
  have := Nat.pow_pos (n := k + 1) (show 0 < 256 by decide)
  omega

theorem lists_length (n : Nat) : (lists n).length = 2 ^ n := by
  induction n with
  | zero => rfl
  | succ n ih => rw [lists, List.length_append, List.length_map, List.length_map, ih, Nat.pow_succ]; omega

theorem lists_once (n : Nat) : (lists n).Nodup := by
  induction n with
  | zero => simp [lists]
  | succ n ih =>
    rw [lists, List.nodup_append]
    refine ⟨?_, ?_, ?_⟩
    · rw [List.nodup_iff_pairwise_ne, List.pairwise_map]
      exact List.Pairwise.imp (fun h he => h (List.cons.inj he).2) ih
    · rw [List.nodup_iff_pairwise_ne, List.pairwise_map]
      exact List.Pairwise.imp (fun h he => h (List.cons.inj he).2) ih
    · intro a ha b hb he
      obtain ⟨x, _, rfl⟩ := List.mem_map.mp ha
      obtain ⟨y, _, rfl⟩ := List.mem_map.mp hb
      exact absurd (List.cons.inj he).1 (by decide)

/-- Of the 2^n lists of `n` decisions, those that a code stores in `k` bytes or less are fewer than 256^(k + 1) / 255. At
one byte under n / 8, that is fewer than one list in 255. -/
theorem lists_short (code : List Bool → List Nat) (byte : ∀ a, ∀ x ∈ code a, x < 256) (n k : Nat)
    (back : ∀ a ∈ lists n, ∀ b ∈ lists n, code a = code b → a = b) :
    255 * ((lists n).filter fun a => (code a).length ≤ k).length < 256 ^ (k + 1) := by
  apply few_short code byte _ ((lists_once n).filter _)
  · intro a ha b hb
    exact back a (List.mem_filter.mp ha).1 b (List.mem_filter.mp hb).1
  · intro a ha
    exact of_decide_eq_true (List.mem_filter.mp ha).2

end NoiseCatalog.Length
