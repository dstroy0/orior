import NoiseCatalog.Program

/-!
# The range decoder over any bytes

`Range.lean` proves that a decoder gives back what an encoder wrote. This file takes the decoder over bytes that no
encoder wrote: a damaged stream, a short one, or random bytes.

1. `bitD_steady`: the code and the range stay inside 32 bits, and the range stays at 2^24 or more. No subtraction goes
   below 0.
2. `norm_ends`: two turns end each normalization. Thus the loop of the C stops.
3. `bitD_place` and `ends_place`: each decision takes two bytes at most. Thus `n` decisions reach byte
   `2 * n + 4` at most. A byte past the end reads as 0.
4. `drive_before`: the bytes past the last place that a decode takes change nothing. A decode that stops before the
   damaged bytes thus gives its whole answer.
5. `opens_below` and `encode_below`: the code lies below the range, unless a stream opens with four bytes of 255. No
   encoder writes that opening.
-/

namespace NoiseCatalog.Damage

open NoiseCatalog.Range NoiseCatalog.Program

/-! ## The words of the decoder -/

/-- The decoder between decisions. The C holds the code and the range in 32 bits. -/
def Steady (d : Dec) : Prop := 2 ^ 24 ≤ d.range ∧ d.range < 2 ^ 32 ∧ d.code < 2 ^ 32

theorem pull_lt (code byte : Nat) (h : byte < 256) : pull code byte < 2 ^ 32 := by
  unfold pull; omega

theorem open_steady (s : List Nat) (h : ∀ b ∈ s, b < 256) : Steady (decOpen s) :=
  ⟨by show 2 ^ 24 ≤ 0xFFFFFFFF; decide, by show 0xFFFFFFFF < 2 ^ 32; decide, pull_lt _ _ (dig_lt s 3 h)⟩

/-- The split leaves 2^13 at least, and it takes no more from the code than the code holds. -/
theorem codeD_words (d : Dec) (z : Nat) (h : Steady d) (hz : 32 ≤ z ∧ z ≤ 65504) :
    2 ^ 13 ≤ (codeD d z).1.range ∧ (codeD d z).1.range < 2 ^ 32 ∧ (codeD d z).1.code < 2 ^ 32 ∧
      ((codeD d z).2 = true → bound d.range z ≤ d.code ∧ bound d.range z ≤ d.range) := by
  obtain ⟨h1, h2, h3⟩ := h
  have hb := bound_fits d.range z h1 hz
  unfold codeD
  split
  · simp only [Bool.false_eq_true, false_implies, and_true]; omega
  · simp only [forall_const]; omega

/-- Two turns end the normalization: more fuel gives the same decoder. -/
theorem norm_ends (s : List Nat) (d : Dec) (h : 2 ^ 13 ≤ d.range) (h' : d.range < 2 ^ 32) :
    2 ^ 24 ≤ (normD s 2 d).range ∧ ∀ f, normD s (f + 2) d = normD s 2 d := by
  have stop : ∀ (f : Nat) (d : Dec), 2 ^ 24 ≤ d.range → normD s f d = d := by
    intro f d h
    have h0 : ¬ d.range < 2 ^ 24 := by omega
    cases f <;> simp only [normD, h0, ↓reduceIte]
  by_cases h1 : d.range < 2 ^ 24
  · have r1 : (growD s d).range = d.range * 256 := by
      show d.range * 256 % 2 ^ 32 = _
      exact Nat.mod_eq_of_lt (by omega)
    by_cases h2 : (growD s d).range < 2 ^ 24
    · have r2 : (growD s (growD s d)).range = d.range * 256 * 256 := by
        have r3 : (growD s (growD s d)).range = (growD s d).range * 256 % 2 ^ 32 := rfl
        rw [r3, r1, Nat.mod_eq_of_lt (by omega)]
      have h3 : 2 ^ 24 ≤ (growD s (growD s d)).range := by rw [r2]; omega
      refine ⟨by simp only [normD, h1, h2, ↓reduceIte]; exact h3, ?_⟩
      intro f
      simp only [normD, h1, h2, ↓reduceIte]
      exact stop f _ h3
    · refine ⟨by simp only [normD, h1, h2, ↓reduceIte]; omega, ?_⟩
      intro f
      simp only [normD, h1, h2, ↓reduceIte]
  · refine ⟨by simp only [normD, h1, ↓reduceIte]; omega, ?_⟩
    intro f
    simp only [normD, h1, ↓reduceIte]

theorem normD_words (s : List Nat) (hs : ∀ b ∈ s, b < 256) (f : Nat) : ∀ d : Dec, d.range < 2 ^ 32 → d.code < 2 ^ 32 →
    (normD s f d).range < 2 ^ 32 ∧ (normD s f d).code < 2 ^ 32 := by
  induction f with
  | zero => intro d h1 h2; exact ⟨h1, h2⟩
  | succ f ih =>
    intro d h1 h2
    unfold normD
    split
    · exact ih _ (Nat.mod_lt _ (by decide)) (pull_lt _ _ (dig_lt s _ hs))
    · exact ⟨h1, h2⟩

/-- Over any bytes, a decision leaves the decoder steady. -/
theorem bitD_steady (s : List Nat) (hs : ∀ b ∈ s, b < 256) (d : Dec) (z : Nat) (h : Steady d)
    (hz : 32 ≤ z ∧ z ≤ 65504) : Steady (bitD s d z).1 := by
  obtain ⟨h1, h2, h3, _⟩ := codeD_words d z h hz
  obtain ⟨h4, h5⟩ := normD_words s hs 2 _ h2 h3
  exact ⟨(norm_ends s _ h1 h2).1, h4, h5⟩

/-! ## The bytes that a decision takes -/

theorem normD_place (s : List Nat) (f : Nat) : ∀ d : Dec, d.pos ≤ (normD s f d).pos ∧ (normD s f d).pos ≤ d.pos + f := by
  induction f with
  | zero => intro d; exact ⟨Nat.le_refl _, Nat.le_refl _⟩
  | succ f ih =>
    intro d
    unfold normD
    split
    · have h := ih (growD s d)
      have hp : (growD s d).pos = d.pos + 1 := rfl
      omega
    · omega

theorem codeD_place (d : Dec) (z : Nat) : (codeD d z).1.pos = d.pos := by
  unfold codeD; split <;> rfl

/-- A decision takes two bytes at most. -/
theorem bitD_place (s : List Nat) (d : Dec) (z : Nat) :
    d.pos ≤ (bitD s d z).1.pos ∧ (bitD s d z).1.pos ≤ d.pos + 2 := by
  have h := normD_place s 2 (codeD d z).1
  rw [codeD_place] at h
  exact h

/-- Two streams hold the same bytes below `n`, a byte past an end as 0. -/
def Same (s s' : List Nat) (n : Nat) : Prop := ∀ i, i < n → dig s i = dig s' i

theorem Same.less {s s' : List Nat} {n m : Nat} (h : Same s s' n) (hm : m ≤ n) : Same s s' m :=
  fun i hi => h i (by omega)

theorem normD_same (s s' : List Nat) (f : Nat) : ∀ d : Dec, Same s s' (normD s f d).pos →
    normD s f d = normD s' f d := by
  induction f with
  | zero => intro d _; rfl
  | succ f ih =>
    intro d h
    unfold normD at h ⊢
    split
    · rename_i hr
      simp only [hr, ↓reduceIte] at h
      have hp := (normD_place s f (growD s d)).1
      have hd : dig s d.pos = dig s' d.pos := h d.pos (by have : (growD s d).pos = d.pos + 1 := rfl; omega)
      have hg : growD s d = growD s' d := by unfold growD; rw [hd]
      rw [ih _ h, hg]
    · rfl

theorem bitD_same (s s' : List Nat) (d : Dec) (z : Nat) (h : Same s s' (bitD s d z).1.pos) :
    bitD s d z = bitD s' d z := by
  unfold bitD at h ⊢
  rw [normD_same s s' 2 _ h]

theorem open_same (s s' : List Nat) (h : Same s s' 4) : decOpen s = decOpen s' := by
  unfold decOpen
  rw [h 0 (by omega), h 1 (by omega), h 2 (by omega), h 3 (by omega)]

/-- A byte past the end of the stream reads as 0. -/
theorem past_end (s : List Nat) : ∀ i, s.length ≤ i → dig s i = 0 := by
  induction s with
  | nil => intro i _; rfl
  | cons a t ih =>
    intro i h
    cases i with
    | zero => simp at h
    | succ i => exact ih i (by simpa using h)

/-! ## A whole program over many streams -/

/-- The decoders where a decode ends: `drive`, with the decoders as its answer. -/
def ends {Q M α : Type} (L : Learner Q M) (w : Q → Nat) (s : Nat → List Nat) :
    M → Prog Q α → (Nat → Dec) → (Nat → Dec)
  | _, .done _, ds => ds
  | m, .ask c k, ds =>
    ends L w s (L.learn m c (bitD (s (w c)) (ds (w c)) (L.chance m c)).2)
      (k (bitD (s (w c)) (ds (w c)) (L.chance m c)).2)
      (put ds (w c) (bitD (s (w c)) (ds (w c)) (L.chance m c)).1)

/-- The questions of a decode that go to the stream `j`. -/
def countAt {Q : Type} (w : Q → Nat) (j : Nat) : List Q → Nat
  | [] => 0
  | c :: l => (if w c = j then 1 else 0) + countAt w j l

/-- Each stream moves forward, by two bytes at most for each question that it answers. -/
theorem ends_place {Q M α : Type} (L : Learner Q M) (w : Q → Nat) (s : Nat → List Nat) (p : Prog Q α) (j : Nat) :
    ∀ (m : M) (ds : Nat → Dec), (ds j).pos ≤ (ends L w s m p ds j).pos ∧
      (ends L w s m p ds j).pos ≤ (ds j).pos + 2 * countAt w j (asked L w s m p ds) := by
  induction p with
  | done a => intro m ds; exact ⟨Nat.le_refl _, Nat.le_add_right _ _⟩
  | ask c k ih =>
    intro m ds
    have h1 := ih (bitD (s (w c)) (ds (w c)) (L.chance m c)).2
      (L.learn m c (bitD (s (w c)) (ds (w c)) (L.chance m c)).2)
      (put ds (w c) (bitD (s (w c)) (ds (w c)) (L.chance m c)).1)
    have h2 := bitD_place (s (w c)) (ds (w c)) (L.chance m c)
    simp only [ends, asked, countAt]
    by_cases h : w c = j
    · subst h
      simp only [put, ↓reduceIte] at h1 ⊢
      omega
    · have h' : ¬ j = w c := fun e => h e.symm
      simp only [put, h, h', ↓reduceIte] at h1 ⊢
      omega

/-- Over any bytes, each decoder ends steady. -/
theorem ends_steady {Q M α : Type} (L : Learner Q M) (w : Q → Nat) (s : Nat → List Nat)
    (hs : ∀ k, ∀ b ∈ s k, b < 256) (p : Prog Q α) :
    ∀ (m : M) (ds : Nat → Dec), (∀ k, Steady (ds k)) → ∀ k, Steady (ends L w s m p ds k) := by
  induction p with
  | done a => intro m ds h; exact h
  | ask c k ih =>
    intro m ds h
    refine ih _ _ _ ?_
    intro j
    unfold put
    split
    · exact bitD_steady _ (hs _) _ _ (h _) (L.span m c)
    · exact h j

/-- Streams that agree up to the last place that a decode takes give the same answer, and end alike. -/
theorem drive_same {Q M α : Type} (L : Learner Q M) (w : Q → Nat) (s s' : Nat → List Nat) (p : Prog Q α) :
    ∀ (m : M) (ds : Nat → Dec), (∀ k, Same (s k) (s' k) (ends L w s m p ds k).pos) →
      drive L w s m p ds = drive L w s' m p ds ∧ ends L w s m p ds = ends L w s' m p ds := by
  induction p with
  | done a => intro m ds _; exact ⟨rfl, rfl⟩
  | ask c k ih =>
    intro m ds h
    simp only [ends] at h
    have hp := (ends_place L w s (k (bitD (s (w c)) (ds (w c)) (L.chance m c)).2) (w c)
      (L.learn m c (bitD (s (w c)) (ds (w c)) (L.chance m c)).2)
      (put ds (w c) (bitD (s (w c)) (ds (w c)) (L.chance m c)).1)).1
    have hb := bitD_same (s (w c)) (s' (w c)) (ds (w c)) (L.chance m c)
      ((h (w c)).less (by simpa only [put, ↓reduceIte] using hp))
    have hi := ih _ _ _ h
    simp only [drive, ends]
    rw [← hb]
    exact hi

/-- **Damage reaches no decode that stops before it.** Two families of streams agree up to the last place that the first decode
takes. Both decodes then give the same answer. -/
theorem drive_before {Q M α : Type} (L : Learner Q M) (w : Q → Nat) (s s' : Nat → List Nat) (p : Prog Q α) (m : M)
    (h : ∀ k, Same (s k) (s' k) (ends L w s m p (opened s) k).pos) :
    drive L w s m p (opened s) = drive L w s' m p (opened s') := by
  have ho : opened s = opened s' := by
    funext k
    refine open_same _ _ ((h k).less ?_)
    have := (ends_place L w s p k m (opened s)).1
    exact this
  rw [(drive_same L w s s' p m (opened s) h).1, ho]

/-- From the start, a decode takes four bytes of a stream and two at most for each question to it. -/
theorem drive_takes {Q M α : Type} (L : Learner Q M) (w : Q → Nat) (s : Nat → List Nat) (p : Prog Q α) (m : M)
    (j : Nat) : (ends L w s m p (opened s) j).pos ≤ 4 + 2 * countAt w j (asked L w s m p (opened s)) :=
  (ends_place L w s p j m (opened s)).2

/-! ## The code below the range -/

/-- A decision keeps the code below the range, over any bytes. -/
theorem bitD_below (s : List Nat) (hs : ∀ b ∈ s, b < 256) (d : Dec) (z : Nat) (hb : d.code < d.range) :
    (bitD s d z).1.code < (bitD s d z).1.range := by
  have norm : ∀ (f : Nat) (d : Dec), d.code < d.range → (normD s f d).code < (normD s f d).range := by
    intro f
    induction f with
    | zero => intro d h; exact h
    | succ f ih =>
      intro d h
      unfold normD
      split
      · refine ih _ ?_
        have := dig_lt s d.pos hs
        show d.code * 256 % 2 ^ 32 + dig s d.pos < d.range * 256 % 2 ^ 32
        omega
      · exact h
  refine norm 2 _ ?_
  unfold codeD
  split
  · assumption
  · simp only; omega

/-- The code opens below the range, but for four bytes of 255. -/
theorem opens_below (s : List Nat) (hs : ∀ b ∈ s, b < 256) :
    (decOpen s).code < (decOpen s).range ↔ ¬ (dig s 0 = 255 ∧ dig s 1 = 255 ∧ dig s 2 = 255 ∧ dig s 3 = 255) := by
  have h0 := dig_lt s 0 hs
  have h1 := dig_lt s 1 hs
  have h2 := dig_lt s 2 hs
  have h3 := dig_lt s 3 hs
  show pull (pull (pull (pull 0 (dig s 0)) (dig s 1)) (dig s 2)) (dig s 3) < 0xFFFFFFFF ↔ _
  simp only [pull]
  omega

/-- No encoder writes four bytes of 255 first. -/
theorem encode_below (zs : List Bool → Nat) (hz : ∀ p, 32 ≤ zs p ∧ zs p ≤ 65504) (bits : List Bool) :
    let s := encode zs bits
    ¬ (dig s 0 = 255 ∧ dig s 1 = 255 ∧ dig s 2 = 255 ∧ dig s 3 = 255) := by
  have hs : ∀ i, dig (encode zs bits) i = dig (finish (encodeRun zs [] bits start)).out (i + 1) := by
    intro i
    unfold encode
    rw [dig_dropZeros, dig_tail]
  have hw := contain zs hz bits [] start start_live
  unfold Within at hw
  simp only [hs]
  simp [val, scale, start, numPre, ext, num] at hw ⊢
  omega

/-! ## Rows that the C repeats (utils/test/includes/codecs/kcr/kcr_damage_check.c) -/

/-- The decoder after `n` decisions at the chance `z`. -/
def after (s : List Nat) (z : Nat) : Nat → Dec → Dec
  | 0, d => d
  | n + 1, d => after s z n (bitD s d z).1

/-- Four bytes of 255 put the code at the range. The shifts of the fourth decision then drop high bits of the code. -/
theorem full_row :
    let s := [255, 255, 255, 255, 255, 255, 255, 255]
    let d := fun n => let a := after s 65504 n (decOpen s); (a.code, a.range, a.pos)
    d 0 = (4294967295, 4294967295, 4) ∧ d 1 = (553639935, 553639680, 5) ∧ d 2 = (83877887, 83812352, 6) ∧
      d 3 = (41926655, 25149440, 7) ∧ d 4 = (4024434432, 4024434688, 9) := by
  decide

/-- An empty stream reads as 0, and each answer is then a 0. -/
theorem empty_row : decode (fun _ => 32) [] 6 = [false, false, false, false, false, false] := by decide

end NoiseCatalog.Damage
