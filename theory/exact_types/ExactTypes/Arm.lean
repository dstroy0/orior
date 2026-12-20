import ExactTypes.Hash

/-!
# exact_types, the arms of the exact measure

Each arm of `arm.h` gives `equal`, `compare` and `agreement`. The arms of AVX2, AVX-512, NEON and SVE test the
limbs in blocks of lanes, then walk the limbs of a block that differs. The CUDA arm keeps the portable `equal` and
`compare`, and gives the agreement with one thread for each position. Each arm gives the result of the portable arm.

- `limb`, `Same`, `same_split`, `same_succ`, `compareAt_zero_iff`, `walkBack`, `compareAt_add`, `walkBack_same`.
  The loop of `magnitude_compare` gives 0 exactly where the limbs match. Over a block, it is the walk back over the
  block, then the loop below the block.
- `scalarEqual`, `vectorEqual`, `vectorCompare`, `sveEqual`, `sveCompare` and their specs. A loop of blocks from
  the top down, or from the bottom up in SVE, gives the result of the scalar loop. The block test of the equality
  must find each block that differs. The block test of the order must find a block that differs only where one does.
- `load`, `eqs`, `eqs_load`, `digits`, `digits_le`, `digits_full`, `digits_mod`. The flags of the lanes of a
  compare, and a mask of them in base `B`. The mask is full exactly where each flag is true.
- `cmpeq`, `byteSigns`, `movemask`, `movemask_cmpeq`, `avx2Same`, `avx2Equal`, `avx2Compare`. AVX2: the byte mask
  of eight lanes is -1 exactly where the eight limbs match.
- `cmpeqMask`, `avx512Same`, `loadBelow`, `eqs_loadBelow`, `avx512Rest`, `avx512Equal`, `avx512Compare`. AVX-512:
  the mask of sixteen lanes, and the masked load of the limbs below sixteen.
- `minv`, `minv_cmpeq`, `neonSame`, `neonEqual`, `neonCompare`. NEON: the least lane of four is 0 exactly where a
  limb differs.
- `whilelt`, `loadLive`, `cmpne`, `ptestAny`, `sveAny`, `sveAny_spec`, `sveEq`, `sveCmp`. SVE at each vector
  length of 1 lane or more.
- `armEqual`, `armCompare`, `armEqual_eq`, `armCompare_eq`, `armAgreement_eq`, `avx2_arm`, `avx512_arm`, `neon_arm`,
  `sve_arm`. Each CPU arm is `orior_exact_equal` and `orior_exact_compare`. Its agreement is `orior_exact_agreement`.
- `deviceAdd`, `carry_overflows`, `deviceAdd_eq`. `device_add` gives the sum of `orior_exact_add` exactly where the
  host gives `ORIOR_EXACT_OK`.
- `upperBound`, `Ascending`, `upperBound_spec`, `threadHit`, `threadHit_iff`. Over ascending positions, a thread
  of `agreement_kernel` adds 1 exactly where its entry `Agrees`.
- `ascends`, `ascends_spec`. The check of each adjacent pair on the host. Where it passes, the positions ascend.
- `gridBound`, `kernelCount`, `cudaAgreement`, `cudaArmAgreement`, `kernelCount_spec`, `cudaArmAgreement_spec`. The
  count is an `unsigned long long`. The arm sends only ascending positions to the device, and the device takes at most
  `gridBound` of them. Over `valid` positions in any order, the CUDA arm gives the count of the host on each path. The
  adds of the threads commute. Their order has no effect on the count.
-/

namespace ExactTypes.Arm

open ExactTypes.Limbs (compareAt)
open ExactTypes.Integer (Exact)

/-! ## The blocks of two magnitudes -/

/-- Limb `i` of a magnitude, 0 past its end. -/
def limb (x : List (BitVec 32)) (i : Nat) : BitVec 32 := x.getD i 0

/-- The limbs of the block `[a, a + n)` of two magnitudes match. -/
def Same (l r : List (BitVec 32)) (a n : Nat) : Prop := ∀ j, j < n → limb l (a + j) = limb r (a + j)

theorem same_split (l r : List (BitVec 32)) (a m n : Nat) :
    Same l r a (m + n) ↔ Same l r a m ∧ Same l r (a + m) n := by
  constructor
  · intro h
    refine ⟨fun j hj => h j (by omega), fun j hj => ?_⟩
    rw [Nat.add_assoc]
    exact h (m + j) (by omega)
  · intro h j hj
    by_cases c : j < m
    · exact h.1 j c
    · have e := h.2 (j - m) (by omega)
      rw [show a + m + (j - m) = a + j by omega] at e
      exact e

theorem same_succ (l r : List (BitVec 32)) (a n : Nat) :
    Same l r a (n + 1) ↔ limb l a = limb r a ∧ Same l r (a + 1) n := by
  rw [show n + 1 = 1 + n by omega, same_split]
  constructor
  · intro h
    exact ⟨by simpa using h.1 0 (by omega), h.2⟩
  · intro h
    refine ⟨fun j hj => ?_, h.2⟩
    obtain rfl : j = 0 := by omega
    simpa using h.1

/-- The loop of `magnitude_compare` gives 0 exactly where the limbs below `n` match. -/
theorem compareAt_zero_iff (l r : List (BitVec 32)) : ∀ n, compareAt l r n = 0 ↔ Same l r 0 n
  | 0 => by simp [compareAt, Same]
  | n + 1 => by
    rw [same_split l r 0 n 1]
    simp only [compareAt]
    by_cases c : l.getD n 0 = r.getD n 0
    · have s1 : Same l r (0 + n) 1 := fun j hj => by
        obtain rfl : j = 0 := by omega
        simpa [limb] using c
      simp only [c, ne_eq, not_true_eq_false, ↓reduceIte]
      rw [compareAt_zero_iff l r n]
      exact ⟨fun h => ⟨h, s1⟩, fun h => h.1⟩
    · have s1 : ¬ Same l r (0 + n) 1 := fun h => c (by simpa [limb] using h 0 (by omega))
      simp only [ne_eq, c, not_false_eq_true, ↓reduceIte]
      constructor
      · intro h
        split at h <;> simp at h
      · intro h
        exact absurd h.2 s1

/-- The walk back over the limbs from `a + n - 1` down to `a`: the order of the first two limbs that differ, or 0. -/
def walkBack (l r : List (BitVec 32)) (a : Nat) : Nat → Int
  | 0 => 0
  | n + 1 =>
    if limb l (a + n) ≠ limb r (a + n) then (if limb l (a + n) < limb r (a + n) then -1 else 1)
    else walkBack l r a n

theorem compareAt_add (l r : List (BitVec 32)) (a : Nat) : ∀ n,
    compareAt l r (a + n) = if walkBack l r a n = 0 then compareAt l r a else walkBack l r a n
  | 0 => by simp [walkBack]
  | n + 1 => by
    rw [show a + (n + 1) = a + n + 1 by omega]
    simp only [compareAt, walkBack, limb, List.getD_eq_getElem?_getD]
    by_cases c : l[a + n]?.getD 0 = r[a + n]?.getD 0
    · simp only [c, ne_eq, not_true_eq_false, ↓reduceIte]
      exact compareAt_add l r a n
    · simp only [c, ne_eq, not_false_eq_true, ↓reduceIte]
      split <;> simp

theorem walkBack_same (l r : List (BitVec 32)) (a : Nat) : ∀ n, Same l r a n → walkBack l r a n = 0
  | 0, _ => rfl
  | n + 1, h => by
    have e := h n (by omega)
    simp only [walkBack, e, ne_eq, not_true_eq_false, ↓reduceIte]
    exact walkBack_same l r a n fun j hj => h j (by omega)

/-! ## The loops from the top down -/

/-- The scalar loop of the equality over the limbs below `a`, from the top down. -/
def scalarEqual (l r : List (BitVec 32)) : Nat → Bool
  | 0 => true
  | a + 1 => if limb l a ≠ limb r a then false else scalarEqual l r a

theorem scalarEqual_spec (l r : List (BitVec 32)) : ∀ a, scalarEqual l r a = true ↔ Same l r 0 a
  | 0 => by simp [scalarEqual, Same]
  | a + 1 => by
    rw [same_split l r 0 a 1]
    simp only [scalarEqual]
    by_cases c : limb l a = limb r a
    · have s1 : Same l r (0 + a) 1 := fun j hj => by
        obtain rfl : j = 0 := by omega
        simpa using c
      simp only [c, ne_eq, not_true_eq_false, ↓reduceIte]
      rw [scalarEqual_spec l r a]
      exact ⟨fun h => ⟨h, s1⟩, fun h => h.1⟩
    · simp only [ne_eq, c, not_false_eq_true, ↓reduceIte, Bool.false_eq_true, false_iff]
      exact fun h => c (by simpa using h.2 0 (by omega))

/-- The vector loop of the equality: a block of `L` lanes from the top down while `L` limbs remain, then the test of
the rest. -/
def vectorEqual (same rest : Nat → Bool) (L a : Nat) : Bool :=
  if _h : 0 < L ∧ L ≤ a then (if same (a - L) = false then false else vectorEqual same rest L (a - L)) else rest a
termination_by a
decreasing_by omega

theorem vectorEqual_spec (l r : List (BitVec 32)) (same rest : Nat → Bool) (L : Nat) (hL : 0 < L)
    (hs : ∀ a, same a = true ↔ Same l r a L) (hr : ∀ a, a < L → (rest a = true ↔ Same l r 0 a)) :
    ∀ a, vectorEqual same rest L a = true ↔ Same l r 0 a := by
  have main : ∀ N a, a ≤ N → (vectorEqual same rest L a = true ↔ Same l r 0 a) := by
    intro N
    induction N with
    | zero =>
      intro a ha
      rw [vectorEqual, dite_eq_right (by omega)]
      exact hr a (by omega)
    | succ N ih =>
      intro a ha
      rw [vectorEqual]
      by_cases c : 0 < L ∧ L ≤ a
      · rw [dite_eq_left c]
        have sp := same_split l r 0 (a - L) L
        rw [show a - L + L = a by omega, show 0 + (a - L) = a - L by omega] at sp
        rw [sp]
        cases hsa : same (a - L)
        · simp only [↓reduceIte, Bool.false_eq_true, false_iff]
          exact fun h => absurd ((hs (a - L)).mpr h.2) (by simp [hsa])
        · simp only [Bool.true_eq_false, ↓reduceIte]
          rw [ih (a - L) (by omega)]
          exact ⟨fun h => ⟨h, (hs (a - L)).mp hsa⟩, fun h => h.1⟩
      · rw [dite_eq_right c]
        exact hr a (by omega)
  exact fun a => main a a (Nat.le_refl a)

/-- The vector loop of the order: a block of `L` lanes from the top down while `L` limbs remain. Where a block
differs, the walk back over it, one limb at a time. Then the scalar loop of the rest. -/
def vectorCompare (same : Nat → Bool) (l r : List (BitVec 32)) (L a : Nat) : Int :=
  if _h : 0 < L ∧ L ≤ a then
    if same (a - L) = false then
      (if walkBack l r (a - L) L ≠ 0 then walkBack l r (a - L) L else vectorCompare same l r L (a - L))
    else vectorCompare same l r L (a - L)
  else compareAt l r a
termination_by a
decreasing_by all_goals omega

/-- A block test that gives 1 only where the block matches makes the vector loop the loop of `magnitude_compare`. -/
theorem vectorCompare_spec (l r : List (BitVec 32)) (same : Nat → Bool) (L : Nat)
    (hs : ∀ a, same a = true → Same l r a L) : ∀ a, vectorCompare same l r L a = compareAt l r a := by
  have main : ∀ N a, a ≤ N → vectorCompare same l r L a = compareAt l r a := by
    intro N
    induction N with
    | zero =>
      intro a ha
      rw [vectorCompare, dite_eq_right (by omega)]
    | succ N ih =>
      intro a ha
      rw [vectorCompare]
      by_cases c : 0 < L ∧ L ≤ a
      · rw [dite_eq_left c]
        have ca := compareAt_add l r (a - L) L
        rw [show a - L + L = a by omega] at ca
        rw [ca, ih (a - L) (by omega)]
        cases hsa : same (a - L)
        · simp only [↓reduceIte]
          by_cases w : walkBack l r (a - L) L = 0
          · simp [w]
          · simp [w]
        · simp only [Bool.true_eq_false, ↓reduceIte]
          rw [walkBack_same l r (a - L) L (hs (a - L) hsa)]
          simp
      · rw [dite_eq_right c]
  exact fun a => main a a (Nat.le_refl a)

/-! ## The loops of SVE -/

/-- The SVE loop of the equality: blocks of `V` lanes from the bottom up while `a < n`. -/
def sveEqual (anyNe : Nat → Bool) (V n a : Nat) : Bool :=
  if _h : 0 < V ∧ a < n then (if anyNe a = true then false else sveEqual anyNe V n (a + V)) else true
termination_by n - a
decreasing_by omega

theorem sveEqual_spec (l r : List (BitVec 32)) (anyNe : Nat → Bool) (V n : Nat) (hV : 0 < V)
    (hs : ∀ a, anyNe a = true ↔ ∃ j, j < V ∧ a + j < n ∧ limb l (a + j) ≠ limb r (a + j)) :
    ∀ a, sveEqual anyNe V n a = true ↔ ∀ i, a ≤ i → i < n → limb l i = limb r i := by
  have main : ∀ N a, n - a ≤ N → (sveEqual anyNe V n a = true ↔ ∀ i, a ≤ i → i < n → limb l i = limb r i) := by
    intro N
    induction N with
    | zero =>
      intro a ha
      rw [sveEqual, dite_eq_right (by omega)]
      simp only [true_iff]
      intro i h1 h2
      omega
    | succ N ih =>
      intro a ha
      rw [sveEqual]
      by_cases c : 0 < V ∧ a < n
      · rw [dite_eq_left c]
        cases hsa : anyNe a
        · simp only [Bool.false_eq_true, ↓reduceIte]
          rw [ih (a + V) (by omega)]
          have none : ∀ j, j < V → a + j < n → limb l (a + j) = limb r (a + j) := by
            intro j hj hn
            have := (not_congr (hs a)).mp (by simp [hsa])
            exact Classical.byContradiction fun ne => this ⟨j, hj, hn, ne⟩
          constructor
          · intro h i h1 h2
            by_cases d : i < a + V
            · have e := none (i - a) (by omega) (by omega)
              rw [show a + (i - a) = i by omega] at e
              exact e
            · exact h i (by omega) h2
          · intro h i h1 h2
            exact h i (by omega) h2
        · simp only [↓reduceIte, Bool.false_eq_true, false_iff]
          intro h
          obtain ⟨j, _, hn, ne⟩ := (hs a).mp hsa
          exact ne (h (a + j) (by omega) hn)
      · rw [dite_eq_right c]
        simp only [true_iff]
        intro i h1 h2
        omega
  exact fun a => main (n - a) a (Nat.le_refl _)

/-- The SVE loop of the order: blocks of `min V a` lanes from the top down. Where a block differs, the walk back over
it. -/
def sveCompare (anyNe : Nat → Nat → Bool) (l r : List (BitVec 32)) (V a : Nat) : Int :=
  if _h : 0 < V ∧ 0 < a then
    if anyNe (a - min V a) (min V a) = true then
      (if walkBack l r (a - min V a) (min V a) ≠ 0 then walkBack l r (a - min V a) (min V a)
        else sveCompare anyNe l r V (a - min V a))
    else sveCompare anyNe l r V (a - min V a)
  else 0
termination_by a
decreasing_by all_goals omega

theorem sveCompare_spec (l r : List (BitVec 32)) (anyNe : Nat → Nat → Bool) (V : Nat) (hV : 0 < V)
    (hs : ∀ b s, s ≤ V → anyNe b s = false → Same l r b s) : ∀ a, sveCompare anyNe l r V a = compareAt l r a := by
  have main : ∀ N a, a ≤ N → sveCompare anyNe l r V a = compareAt l r a := by
    intro N
    induction N with
    | zero =>
      intro a ha
      obtain rfl : a = 0 := by omega
      rw [sveCompare, dite_eq_right (by omega)]
      rfl
    | succ N ih =>
      intro a ha
      rw [sveCompare]
      by_cases c : 0 < V ∧ 0 < a
      · rw [dite_eq_left c]
        have ca := compareAt_add l r (a - min V a) (min V a)
        rw [show a - min V a + min V a = a by omega] at ca
        rw [ca, ih (a - min V a) (by omega)]
        cases hsa : anyNe (a - min V a) (min V a)
        · simp only [Bool.false_eq_true, ↓reduceIte]
          rw [walkBack_same l r _ _ (hs _ _ (Nat.min_le_left V a) hsa)]
          simp
        · simp only [↓reduceIte]
          by_cases w : walkBack l r (a - min V a) (min V a) = 0
          · simp [w]
          · simp [w]
      · rw [dite_eq_right c]
        obtain rfl : a = 0 := by omega
        rfl
  exact fun a => main a a (Nat.le_refl a)

/-! ## The lanes of the vector units -/

/-- A load of `L` lanes of a magnitude from the limb `a` up. -/
def load (x : List (BitVec 32)) (a : Nat) : Nat → List (BitVec 32)
  | 0 => []
  | L + 1 => limb x a :: load x (a + 1) L

/-- The flags of the lanes of two vectors that match. -/
def eqs (u v : List (BitVec 32)) : List Bool := List.zipWith (fun x y => decide (x = y)) u v

theorem eqs_load (x y : List (BitVec 32)) : ∀ (L a : Nat),
    (∀ c ∈ eqs (load x a L) (load y a L), c = true) ↔ Same x y a L
  | 0, a => by simp [eqs, load, Same]
  | L + 1, a => by
    rw [same_succ, ← eqs_load x y L (a + 1)]
    simp [eqs, load]

/-- The digits in base `B` of a list of flags, the low digit first: `B - 1` where the flag is true, else 0. -/
def digits (B : Nat) : List Bool → Nat
  | [] => 0
  | c :: cs => (if c then B - 1 else 0) + B * digits B cs

theorem digits_le (B : Nat) (hB : 1 ≤ B) : ∀ cs, digits B cs ≤ B ^ cs.length - 1
  | [] => by simp [digits]
  | c :: cs => by
    have ih := digits_le B hB cs
    have m := Nat.mul_le_mul_left B ih
    have p : 1 ≤ B ^ cs.length := Nat.pow_pos (by omega)
    rw [Nat.mul_sub_one] at m
    simp only [digits, List.length_cons, Nat.pow_succ]
    rw [Nat.mul_comm (B ^ cs.length) B]
    have q : B ≤ B * B ^ cs.length := Nat.le_mul_of_pos_right B p
    split <;> omega

/-- The digits are all `B - 1` exactly where each flag is true. -/
theorem digits_full (B : Nat) (hB : 2 ≤ B) : ∀ cs, digits B cs = B ^ cs.length - 1 ↔ ∀ c ∈ cs, c = true
  | [] => by simp [digits]
  | c :: cs => by
    have ih := digits_full B hB cs
    have le := digits_le B (by omega) cs
    have p : 1 ≤ B ^ cs.length := Nat.pow_pos (by omega)
    simp only [digits, List.length_cons, Nat.pow_succ, List.mem_cons, forall_eq_or_imp]
    rw [Nat.mul_comm (B ^ cs.length) B, ← ih]
    have m := Nat.mul_le_mul_left B le
    rw [Nat.mul_sub_one] at m
    have q : B ≤ B * B ^ cs.length := Nat.le_mul_of_pos_right B p
    cases c
    · simp only [Bool.false_eq_true, ↓reduceIte, Nat.zero_add, false_and, iff_false]
      omega
    · simp only [↓reduceIte, true_and]
      constructor
      · intro h
        have e : B * digits B cs = B * (B ^ cs.length - 1) := by rw [Nat.mul_sub_one]; omega
        exact Nat.eq_of_mul_eq_mul_left (by omega) e
      · intro h
        rw [h, Nat.mul_sub_one]
        omega

/-- The low `k` digits are the digits of the first `k` flags. -/
theorem digits_mod (B : Nat) (hB : 1 ≤ B) : ∀ (k : Nat) (cs : List Bool), digits B cs % B ^ k = digits B (cs.take k)
  | 0, cs => by rw [Nat.pow_zero, Nat.mod_one, List.take_zero]; rfl
  | _ + 1, [] => by simp [digits]
  | k + 1, c :: cs => by
    have d : (if c then B - 1 else 0) < B := by split <;> omega
    simp only [digits, List.take_succ_cons]
    rw [Nat.pow_succ', Nat.mod_mul, Nat.add_mul_mod_self_left, Nat.mod_eq_of_lt d,
      Nat.add_mul_div_left _ _ (by omega), Nat.div_eq_of_lt d, Nat.zero_add, digits_mod B hB k cs]

/-! ## AVX2 -/

/-- `_mm256_cmpeq_epi32` and `vceqq_u32`: all ones in a lane where the two lanes match, else 0. -/
def cmpeq (u v : List (BitVec 32)) : List (BitVec 32) :=
  List.zipWith (fun x y => if x = y then BitVec.allOnes 32 else 0) u v

/-- The sign bits of the four bytes of a lane, the low byte first. -/
def byteSigns (v : BitVec 32) : Nat :=
  (v.getLsbD 7).toNat + 2 * (v.getLsbD 15).toNat + 4 * (v.getLsbD 23).toNat + 8 * (v.getLsbD 31).toNat

/-- `_mm256_movemask_epi8`: the sign bit of each byte, the low byte of the low lane first. -/
def movemask : List (BitVec 32) → Nat
  | [] => 0
  | v :: vs => byteSigns v + 16 * movemask vs

theorem movemask_cmpeq : ∀ u v : List (BitVec 32), u.length = v.length → movemask (cmpeq u v) = digits 16 (eqs u v)
  | [], [], _ => rfl
  | x :: u, y :: v, h => by
    have ih := movemask_cmpeq u v (by simpa using h)
    simp only [cmpeq, eqs, List.zipWith_cons_cons, movemask, digits] at ih ⊢
    rw [ih]
    by_cases e : x = y
    · simp only [e, ↓reduceIte, decide_true]
      rfl
    · simp only [e, ↓reduceIte, decide_false]
      rfl
  | [], _ :: _, h => by simp at h
  | _ :: _, [], h => by simp at h

theorem load_length (x : List (BitVec 32)) : ∀ L a, (load x a L).length = L
  | 0, _ => rfl
  | L + 1, a => by simp [load, load_length x L (a + 1)]

theorem eqs_length (x y : List (BitVec 32)) (a L : Nat) : (eqs (load x a L) (load y a L)).length = L := by
  simp [eqs, load_length]

/-- The block test of AVX2: the byte mask of the lane compare of eight limbs is -1, all 32 bits set. -/
def avx2Same (l r : List (BitVec 32)) (a : Nat) : Bool :=
  decide (movemask (cmpeq (load l a 8) (load r a 8)) = 2 ^ 32 - 1)

theorem avx2Same_spec (l r : List (BitVec 32)) (a : Nat) : avx2Same l r a = true ↔ Same l r a 8 := by
  unfold avx2Same
  have f := digits_full 16 (by decide) (eqs (load l a 8) (load r a 8))
  rw [eqs_length] at f
  rw [decide_eq_true_eq, movemask_cmpeq _ _ (by simp [load_length]), show (2 : Nat) ^ 32 - 1 = 16 ^ 8 - 1 by rfl, f,
    eqs_load]

/-- `avx2_magnitude_equal` over `n` limbs. -/
def avx2Equal (n : Nat) (l r : List (BitVec 32)) : Bool := vectorEqual (avx2Same l r) (scalarEqual l r) 8 n

/-- `avx2_magnitude_compare` over `n` limbs. -/
def avx2Compare (n : Nat) (l r : List (BitVec 32)) : Int := vectorCompare (avx2Same l r) l r 8 n

/-! ## AVX-512 -/

/-- `_mm512_cmpeq_epi32_mask`: bit `j` is 1 where lane `j` matches. -/
def cmpeqMask (u v : List (BitVec 32)) : Nat := digits 2 (eqs u v)

/-- The block test of AVX-512: the mask of the lane compare of sixteen limbs is `0xFFFF`. -/
def avx512Same (l r : List (BitVec 32)) (a : Nat) : Bool := decide (cmpeqMask (load l a 16) (load r a 16) = 2 ^ 16 - 1)

theorem avx512Same_spec (l r : List (BitVec 32)) (a : Nat) : avx512Same l r a = true ↔ Same l r a 16 := by
  unfold avx512Same cmpeqMask
  have f := digits_full 2 (by decide) (eqs (load l a 16) (load r a 16))
  rw [eqs_length] at f
  rw [decide_eq_true_eq, f, eqs_load]

/-- `_mm512_maskz_loadu_epi32` with the mask `2^k - 1`: lane `j` holds the limb `j` where `j < k`, else 0. -/
def loadBelow (x : List (BitVec 32)) (k a : Nat) : Nat → List (BitVec 32)
  | 0 => []
  | L + 1 => (if a < k then limb x a else 0) :: loadBelow x k (a + 1) L

theorem eqs_loadBelow (x y : List (BitVec 32)) (k : Nat) : ∀ (L a : Nat), k ≤ a + L →
    ((∀ c ∈ (eqs (loadBelow x k a L) (loadBelow y k a L)).take (k - a), c = true) ↔ Same x y a (k - a))
  | 0, a, h => by
    rw [show k - a = 0 by omega]
    simp [Same]
  | L + 1, a, h => by
    by_cases c : a < k
    · rw [show k - a = (k - (a + 1)) + 1 by omega, same_succ, ← eqs_loadBelow x y k L (a + 1) (by omega)]
      simp [eqs, loadBelow, c]
    · rw [show k - a = 0 by omega]
      simp [Same]

theorem loadBelow_length (x : List (BitVec 32)) (k : Nat) : ∀ L a, (loadBelow x k a L).length = L
  | 0, _ => rfl
  | L + 1, a => by simp [loadBelow, loadBelow_length x k L (a + 1)]

/-- The test of the rest in AVX-512: where `k` limbs remain, the masked compare of the low `k` lanes. -/
def avx512Rest (l r : List (BitVec 32)) (k : Nat) : Bool :=
  if 0 < k then
    decide (cmpeqMask (loadBelow l k 0 16) (loadBelow r k 0 16) &&& (2 ^ k - 1) = 2 ^ k - 1)
  else true

theorem avx512Rest_spec (l r : List (BitVec 32)) (k : Nat) (hk : k < 16) : avx512Rest l r k = true ↔ Same l r 0 k := by
  unfold avx512Rest cmpeqMask
  by_cases c : 0 < k
  · rw [ite_eq_left_of_eq_true _ _ (eq_true c), decide_eq_true_eq, Nat.and_two_pow_sub_one_eq_mod,
      digits_mod 2 (by decide)]
    have len : ((eqs (loadBelow l k 0 16) (loadBelow r k 0 16)).take k).length = k := by
      simp [eqs, loadBelow_length]
      omega
    conv => lhs; rw [show (2 : Nat) ^ k = 2 ^ ((eqs (loadBelow l k 0 16) (loadBelow r k 0 16)).take k).length by
      rw [len]]
    rw [digits_full 2 (by decide)]
    have e := eqs_loadBelow l r k 16 0 (by omega)
    simpa using e
  · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
    obtain rfl : k = 0 := by omega
    simp [Same]

/-- `avx512_magnitude_equal` over `n` limbs. -/
def avx512Equal (n : Nat) (l r : List (BitVec 32)) : Bool := vectorEqual (avx512Same l r) (avx512Rest l r) 16 n

/-- `avx512_magnitude_compare` over `n` limbs. -/
def avx512Compare (n : Nat) (l r : List (BitVec 32)) : Int := vectorCompare (avx512Same l r) l r 16 n

/-! ## NEON -/

/-- `vminvq_u32`: the least lane. -/
def minv : List (BitVec 32) → Nat
  | [] => 2 ^ 32 - 1
  | v :: vs => min v.toNat (minv vs)

theorem minv_cmpeq : ∀ u v : List (BitVec 32), u.length = v.length →
    (minv (cmpeq u v) = 0 ↔ ∃ c ∈ eqs u v, c = false)
  | [], [], _ => by simp [minv, cmpeq, eqs]
  | x :: u, y :: v, h => by
    have ih := minv_cmpeq u v (by simpa using h)
    simp only [cmpeq, eqs, List.zipWith_cons_cons, minv, List.mem_cons, exists_eq_or_imp] at ih ⊢
    by_cases e : x = y
    · simp only [e, ↓reduceIte, decide_true, Bool.true_eq_false, false_or]
      rw [← ih]
      have : (BitVec.allOnes 32).toNat = 2 ^ 32 - 1 := by decide
      rw [this]
      omega
    · simp only [e, ↓reduceIte, decide_false, true_or, iff_true]
      simp
  | [], _ :: _, h => by simp at h
  | _ :: _, [], h => by simp at h

/-- The block test of NEON: the least lane of the lane compare of four limbs is not 0. -/
def neonSame (l r : List (BitVec 32)) (a : Nat) : Bool := !decide (minv (cmpeq (load l a 4) (load r a 4)) = 0)

theorem neonSame_spec (l r : List (BitVec 32)) (a : Nat) : neonSame l r a = true ↔ Same l r a 4 := by
  unfold neonSame
  rw [Bool.not_eq_true', decide_eq_false_iff_not, minv_cmpeq _ _ (by simp [load_length]), ← eqs_load]
  constructor
  · intro h c hc
    cases c
    · exact absurd ⟨false, hc, rfl⟩ h
    · rfl
  · intro h ⟨c, hc, e⟩
    rw [h c hc] at e
    exact Bool.noConfusion e

/-- `neon_magnitude_equal` over `n` limbs. -/
def neonEqual (n : Nat) (l r : List (BitVec 32)) : Bool := vectorEqual (neonSame l r) (scalarEqual l r) 4 n

/-- `neon_magnitude_compare` over `n` limbs. -/
def neonCompare (n : Nat) (l r : List (BitVec 32)) : Int := vectorCompare (neonSame l r) l r 4 n

/-! ## SVE -/

/-- `svwhilelt_b32(a, n)` over `V` lanes: lane `j` is live where `a + j < n`. -/
def whilelt (a n : Nat) : Nat → List Bool
  | 0 => []
  | V + 1 => decide (a < n) :: whilelt (a + 1) n V

/-- `svld1_u32` under `svwhilelt_b32(a, n)`: a live lane holds its limb, and a lane that is not live holds 0. -/
def loadLive (x : List (BitVec 32)) (a n : Nat) : Nat → List (BitVec 32)
  | 0 => []
  | V + 1 => (if a < n then limb x a else 0) :: loadLive x (a + 1) n V

/-- `svcmpne_u32` under a predicate: a live lane where the two lanes differ. -/
def cmpne : List Bool → List (BitVec 32) → List (BitVec 32) → List Bool
  | p :: g, x :: u, y :: v => (p && !decide (x = y)) :: cmpne g u v
  | _, _, _ => []

/-- `svptest_any`: a lane live in both predicates. -/
def ptestAny (g p : List Bool) : Bool := (List.zipWith (fun x y => x && y) g p).any id

/-- The block test of SVE: a live lane below `n` where the two limbs differ. -/
def sveAny (l r : List (BitVec 32)) (a n V : Nat) : Bool :=
  ptestAny (whilelt a n V) (cmpne (whilelt a n V) (loadLive l a n V) (loadLive r a n V))

theorem sveAny_spec (l r : List (BitVec 32)) (n : Nat) : ∀ (V a : Nat),
    sveAny l r a n V = true ↔ ∃ j, j < V ∧ a + j < n ∧ limb l (a + j) ≠ limb r (a + j)
  | 0, a => by simp [sveAny, ptestAny, whilelt, loadLive, cmpne]
  | V + 1, a => by
    have ih := sveAny_spec l r n V (a + 1)
    simp only [sveAny, ptestAny, whilelt, loadLive, cmpne, List.zipWith_cons_cons, List.any_cons, id,
      Bool.or_eq_true] at ih ⊢
    rw [ih]
    constructor
    · rintro (h | ⟨j, hj, hn, ne⟩)
      · refine ⟨0, by omega, ?_⟩
        by_cases c : a < n
        · simp only [c, decide_true, ↓reduceIte, Bool.true_and, Bool.not_eq_true', decide_eq_false_iff_not] at h
          exact ⟨by omega, by simpa using h⟩
        · simp [c] at h
      · exact ⟨j + 1, by omega, by omega, by rw [show a + (j + 1) = a + 1 + j by omega]; exact ne⟩
    · rintro ⟨j, hj, hn, ne⟩
      cases j with
      | zero =>
        left
        have c : a < n := by omega
        simp only [Nat.add_zero] at ne
        simp [c, ne]
      | succ j =>
        right
        exact ⟨j, by omega, by omega, by rw [show a + 1 + j = a + (j + 1) by omega]; exact ne⟩

/-- `sve_magnitude_equal` over `n` limbs at `V` lanes. -/
def sveEq (V n : Nat) (l r : List (BitVec 32)) : Bool := sveEqual (fun a => sveAny l r a n V) V n 0

/-- `sve_magnitude_compare` over `n` limbs at `V` lanes. -/
def sveCmp (V n : Nat) (l r : List (BitVec 32)) : Int := sveCompare (fun b s => sveAny l r b (b + s) V) l r V n

/-! ## Each arm is the portable arm -/

theorem bool_of_iff {b : Bool} {p : Prop} [Decidable p] (h : b = true ↔ p) : b = decide p := by
  cases b <;> simp_all

theorem avx2Equal_spec (n : Nat) (l r : List (BitVec 32)) : avx2Equal n l r = decide (compareAt l r n = 0) := by
  refine bool_of_iff ?_
  rw [compareAt_zero_iff, avx2Equal]
  exact vectorEqual_spec l r _ _ 8 (by decide) (avx2Same_spec l r) (fun a _ => scalarEqual_spec l r a) n

theorem avx2Compare_spec (n : Nat) (l r : List (BitVec 32)) : avx2Compare n l r = compareAt l r n :=
  vectorCompare_spec l r _ 8 (fun a h => (avx2Same_spec l r a).mp h) n

theorem avx512Equal_spec (n : Nat) (l r : List (BitVec 32)) : avx512Equal n l r = decide (compareAt l r n = 0) := by
  refine bool_of_iff ?_
  rw [compareAt_zero_iff, avx512Equal]
  exact vectorEqual_spec l r _ _ 16 (by decide) (avx512Same_spec l r) (fun a h => avx512Rest_spec l r a h) n

theorem avx512Compare_spec (n : Nat) (l r : List (BitVec 32)) : avx512Compare n l r = compareAt l r n :=
  vectorCompare_spec l r _ 16 (fun a h => (avx512Same_spec l r a).mp h) n

theorem neonEqual_spec (n : Nat) (l r : List (BitVec 32)) : neonEqual n l r = decide (compareAt l r n = 0) := by
  refine bool_of_iff ?_
  rw [compareAt_zero_iff, neonEqual]
  exact vectorEqual_spec l r _ _ 4 (by decide) (neonSame_spec l r) (fun a _ => scalarEqual_spec l r a) n

theorem neonCompare_spec (n : Nat) (l r : List (BitVec 32)) : neonCompare n l r = compareAt l r n :=
  vectorCompare_spec l r _ 4 (fun a h => (neonSame_spec l r a).mp h) n

theorem sveEq_spec (V n : Nat) (hV : 0 < V) (l r : List (BitVec 32)) :
    sveEq V n l r = decide (compareAt l r n = 0) := by
  refine bool_of_iff ?_
  rw [compareAt_zero_iff, sveEq, sveEqual_spec l r _ V n hV (fun a => sveAny_spec l r n V a) 0]
  constructor
  · intro h j hj
    simpa using h j (by omega) hj
  · intro h i _ hi
    simpa using h i hi

theorem sveCmp_spec (V n : Nat) (hV : 0 < V) (l r : List (BitVec 32)) : sveCmp V n l r = compareAt l r n := by
  refine sveCompare_spec l r _ V hV (fun b s hs h j hj => ?_) n
  have e := (not_congr (sveAny_spec l r (b + s) V b)).mp (by simp [h])
  exact Classical.byContradiction fun ne => e ⟨j, by omega, by omega, ne⟩

/-- `arm_equal`: the signs, then the magnitudes. -/
def armEqual (mag : List (BitVec 32) → List (BitVec 32) → Bool) (left right : Exact) : Bool :=
  if left.sign ≠ right.sign then false else mag left.limb right.limb

/-- `arm_compare`: the signs, then the magnitudes, the order turned over where both are negative. -/
def armCompare (mag : List (BitVec 32) → List (BitVec 32) → Int) (left right : Exact) : Int :=
  if left.sign ≠ right.sign then (if left.sign < right.sign then -1 else 1)
  else if left.sign < 0 then -mag left.limb right.limb else mag left.limb right.limb

theorem armEqual_eq (width : Nat) (mag : List (BitVec 32) → List (BitVec 32) → Bool)
    (h : ∀ l r, mag l r = decide (compareAt l r width = 0)) : armEqual mag = Integer.equal width := by
  funext left right
  simp only [armEqual, Integer.equal, h]

theorem armCompare_eq (width : Nat) (mag : List (BitVec 32) → List (BitVec 32) → Int)
    (h : ∀ l r, mag l r = compareAt l r width) : armCompare mag = Integer.compare width := by
  funext left right
  simp only [armCompare, Integer.compare, h]

/-- `arm_agreement`: the shared search with the equality of the arm. Where the equality is the portable one, the
count is the count of `orior_exact_agreement`. -/
theorem armAgreement_eq (width : Nat) (mag : List (BitVec 32) → List (BitVec 32) → Bool)
    (h : ∀ l r, mag l r = decide (compareAt l r width = 0)) (widest : Nat) (orderMet scratchMet : Bool)
    (positions : List Exact) (values : List (BitVec 64)) (lag : Exact) (sorted : List Hash.Place) :
    Hash.agreementUsing width (armEqual mag) widest orderMet scratchMet positions values lag sorted =
      Hash.agreement width widest orderMet scratchMet positions values lag sorted := by
  rw [armEqual_eq width mag h]
  rfl

theorem avx2_arm (width : Nat) :
    armEqual (avx2Equal width) = Integer.equal width ∧ armCompare (avx2Compare width) = Integer.compare width :=
  ⟨armEqual_eq width _ (avx2Equal_spec width), armCompare_eq width _ (avx2Compare_spec width)⟩

theorem avx512_arm (width : Nat) :
    armEqual (avx512Equal width) = Integer.equal width ∧ armCompare (avx512Compare width) = Integer.compare width :=
  ⟨armEqual_eq width _ (avx512Equal_spec width), armCompare_eq width _ (avx512Compare_spec width)⟩

theorem neon_arm (width : Nat) :
    armEqual (neonEqual width) = Integer.equal width ∧ armCompare (neonCompare width) = Integer.compare width :=
  ⟨armEqual_eq width _ (neonEqual_spec width), armCompare_eq width _ (neonCompare_spec width)⟩

/-- SVE at each vector length of 1 lane or more. -/
theorem sve_arm (V width : Nat) (hV : 0 < V) :
    armEqual (sveEq V width) = Integer.equal width ∧ armCompare (sveCmp V width) = Integer.compare width :=
  ⟨armEqual_eq width _ (sveEq_spec V width hV), armCompare_eq width _ (sveCmp_spec V width hV)⟩

/-! ## CUDA -/

/-- `device_add`: the sum, or none where the carry runs off the top limb. -/
def deviceAdd (width : Nat) (left right : Exact) : Option Exact :=
  if left.sign = 0 then some right
  else if right.sign = 0 then some left
  else if left.sign = right.sign then
    if (Limbs.addChain left.limb right.limb 0#64).2 ≠ 0 then none
    else some (Integer.settle (Limbs.addChain left.limb right.limb 0#64).1 left.sign)
  else
    let order := compareAt left.limb right.limb width
    if order = 0 then some (Integer.zero width)
    else if order > 0 then some (Integer.settle (Limbs.subChain left.limb right.limb 0#64).1 left.sign)
    else some (Integer.settle (Limbs.subChain right.limb left.limb 0#64).1 right.sign)

/-- The carry of the add loop is not 0 exactly where the overflow test of the host finds an overflow. -/
theorem carry_overflows (width : Nat) (l r : List (BitVec 32)) (hl : l.length = width) (hr : r.length = width) :
    ((Limbs.addChain l r 0#64).2 ≠ 0) = (Limbs.overflowsAt l r width = true) := by
  have a := Limbs.addChain_value l r 0#64 (by rw [hl, hr]) (by decide)
  have o := Limbs.overflowsAt_value l r width hl hr width (Nat.le_refl _)
  have vl := Limbs.value_lt (Limbs.addChain l r 0#64).1
  rw [List.take_of_length_le (by omega), List.take_of_length_le (by omega)] at o
  rw [a.2.1, hl] at vl
  rw [hl] at a
  apply propext
  rw [o, BitVec.toNat_ne]
  show (Limbs.addChain l r 0#64).2.toNat ≠ 0 ↔ _
  have z : (0#64).toNat = 0 := rfl
  rw [z] at a
  obtain ⟨c1, -, c3⟩ := a
  have p : 0 < 2 ^ (32 * width) := Nat.pow_pos (by decide)
  constructor
  · intro h
    have : 2 ^ (32 * width) * 1 ≤ 2 ^ (32 * width) * (Limbs.addChain l r 0#64).2.toNat :=
      Nat.mul_le_mul_left _ (by omega)
    omega
  · intro h e
    rw [e, Nat.mul_zero] at c3
    omega

/-- On `valid` integers, `device_add` gives the sum exactly where the add of the host gives `ORIOR_EXACT_OK`, and
then it gives the same integer. -/
theorem deviceAdd_eq (width : Nat) (x lag : Exact) (hx : x.valid width) (hl : lag.valid width) :
    deviceAdd width x lag =
      if (Hash.moveBy width lag x).1 = .ok then some (Hash.moveBy width lag x).2 else none := by
  have co := Iff.of_eq (carry_overflows width x.limb lag.limb hx.1 hl.1)
  obtain ⟨xl, xs⟩ := x
  obtain ⟨ll, ls⟩ := lag
  simp only at co
  unfold deviceAdd Hash.moveBy Integer.addSigned
  simp only
  by_cases s1 : xs = 0
  · simp [s1]
  · by_cases s2 : ls = 0
    · simp [s1, s2]
    · by_cases s3 : xs = ls
      · by_cases o : Limbs.overflowsAt xl ll width = true
        · have c := co.mpr o
          simp only [s2, s3, o, ↓reduceIte]
          simp only [ne_eq] at c
          simp
          exact c
        · have c : (Limbs.addChain xl ll 0#64).2 = 0 := Classical.byContradiction fun h => o (co.mp h)
          simp [s2, s3, o, c]
      · by_cases o1 : compareAt xl ll width = 0 <;> by_cases o2 : 0 < compareAt xl ll width <;>
          simp [s1, s2, s3, o1, o2]

/-- `agreement_kernel`, the upper bound: the first entry in `[low, high)` above `moved`, by the device order. -/
def upperBound (width : Nat) (positions : List Exact) (moved : Exact) : Nat → Nat → Nat → Nat
  | 0, low, _ => low
  | fuel + 1, low, high =>
    if low < high then
      if Integer.compare width (Hash.posAt positions (low + (high - low) / 2)) moved ≤ 0 then
        upperBound width positions moved fuel (low + (high - low) / 2 + 1) high
      else upperBound width positions moved fuel low (low + (high - low) / 2)
    else low

/-- The positions ascend. -/
def Ascending (positions : List Exact) : Prop :=
  ∀ i j, i ≤ j → j < positions.length → (Hash.posAt positions i).int ≤ (Hash.posAt positions j).int

/-- Over ascending `valid` positions, the search gives the first entry above `moved`. Each entry below it is at most
`moved`, and each entry from it up is above `moved`. -/
theorem upperBound_spec (width : Nat) (positions : List Exact) (moved : Exact) (hm : moved.valid width)
    (hp : ∀ i, i < positions.length → (Hash.posAt positions i).valid width) (ha : Ascending positions) :
    ∀ (fuel low high : Nat), low ≤ high → high ≤ positions.length → high - low ≤ fuel →
      (∀ i, i < low → (Hash.posAt positions i).int ≤ moved.int) →
      (∀ i, high ≤ i → i < positions.length → moved.int < (Hash.posAt positions i).int) →
        upperBound width positions moved fuel low high ≤ positions.length ∧
          (∀ i, i < upperBound width positions moved fuel low high → (Hash.posAt positions i).int ≤ moved.int) ∧
          (∀ i, upperBound width positions moved fuel low high ≤ i → i < positions.length →
            moved.int < (Hash.posAt positions i).int) := by
  intro fuel
  induction fuel with
  | zero =>
    intro low high h1 h2 h3 h4 h5
    have e : low = high := by omega
    subst e
    exact ⟨h2, h4, h5⟩
  | succ fuel ih =>
    intro low high h1 h2 h3 h4 h5
    unfold upperBound
    by_cases lh : low < high
    · rw [ite_eq_left_of_eq_true _ _ (eq_true lh)]
      have m2 : low + (high - low) / 2 < high := by omega
      have cs := Integer.compare_spec width _ moved (hp (low + (high - low) / 2) (by omega)) hm
      by_cases c : Integer.compare width (Hash.posAt positions (low + (high - low) / 2)) moved ≤ 0
      · rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
        have le : (Hash.posAt positions (low + (high - low) / 2)).int ≤ moved.int := by
          rw [cs] at c
          split at c
          · omega
          · split at c <;> omega
        apply ih (low + (high - low) / 2 + 1) high (by omega) h2 (by omega) _ h5
        intro i hi
        exact Int.le_trans (ha i _ (by omega) (by omega)) le
      · rw [ite_eq_right_of_eq_false _ _ (eq_false c)]
        have lt : moved.int < (Hash.posAt positions (low + (high - low) / 2)).int := by
          rw [cs] at c
          split at c
          · omega
          · split at c <;> omega
        apply ih low (low + (high - low) / 2) (Nat.le_add_right _ _) (by omega) (by omega) h4
        intro i hi1 hi2
        exact Int.lt_of_lt_of_le lt (ha _ i hi1 hi2)
    · rw [ite_eq_right_of_eq_false _ _ (eq_false lh)]
      have e : low = high := by omega
      subst e
      exact ⟨h2, h4, h5⟩

/-- One thread of `agreement_kernel`: 1 where it adds to the count, else 0. -/
def threadHit (width : Nat) (positions : List Exact) (values : List (BitVec 64)) (lag : Exact) (entry : Nat) : Bool :=
  if entry + 1 < positions.length ∧
      Integer.compare width (Hash.posAt positions (entry + 1)) (Hash.posAt positions entry) = 0 then false
  else
    match deviceAdd width (Hash.posAt positions entry) lag with
    | none => false
    | some moved =>
      let low := upperBound width positions moved positions.length 0 positions.length
      let found := if 0 < low ∧ Integer.compare width (Hash.posAt positions (low - 1)) moved = 0 then low - 1
        else positions.length
      decide (found < positions.length) && decide (Hash.valAt values found = Hash.valAt values entry)

/-- Over ascending `valid` positions, a thread adds 1 exactly where its entry `Agrees`. -/
theorem threadHit_iff (width : Nat) (positions : List Exact) (values : List (BitVec 64)) (lag : Exact) (entry : Nat)
    (hp : ∀ i, i < positions.length → (Hash.posAt positions i).valid width) (hl : lag.valid width)
    (ha : Ascending positions) (he : entry < positions.length) :
    threadHit width positions values lag entry = true ↔ Hash.Agrees width positions values lag entry := by
  obtain ⟨m1, m2⟩ := Hash.moveBy_spec width lag (Hash.posAt positions entry) hl (hp entry he)
  have da := deviceAdd_eq width (Hash.posAt positions entry) lag (hp entry he) hl
  have rep : (entry + 1 < positions.length ∧
      Integer.compare width (Hash.posAt positions (entry + 1)) (Hash.posAt positions entry) = 0) ↔
      ∃ j, entry < j ∧ j < positions.length ∧ (Hash.posAt positions j).int = (Hash.posAt positions entry).int := by
    constructor
    · intro ⟨h1, h2⟩
      refine ⟨entry + 1, by omega, h1, ?_⟩
      rw [Integer.compare_spec width _ _ (hp _ h1) (hp entry he)] at h2
      split at h2
      · omega
      · split at h2 <;> omega
    · intro ⟨j, h1, h2, h3⟩
      have a1 := ha entry (entry + 1) (by omega) (by omega)
      have a2 := ha (entry + 1) j (by omega) h2
      refine ⟨by omega, ?_⟩
      rw [Integer.compare_spec width _ _ (hp _ (by omega)) (hp entry he)]
      have e : (Hash.posAt positions (entry + 1)).int = (Hash.posAt positions entry).int := by omega
      simp [e]
  unfold threadHit Hash.Agrees
  by_cases r : entry + 1 < positions.length ∧
      Integer.compare width (Hash.posAt positions (entry + 1)) (Hash.posAt positions entry) = 0
  · rw [ite_eq_left_of_eq_true _ _ (eq_true r)]
    obtain ⟨j, h1, h2, h3⟩ := rep.mp r
    simp only [Bool.false_eq_true, false_iff]
    exact fun h => h.1 j h1 h2 h3
  · rw [ite_eq_right_of_eq_false _ _ (eq_false r)]
    have nr : ∀ j, entry < j → j < positions.length → (Hash.posAt positions j).int ≠ (Hash.posAt positions entry).int :=
      fun j h1 h2 e => r (rep.mpr ⟨j, h1, h2, e⟩)
    rw [da]
    by_cases ok : (Hash.moveBy width lag (Hash.posAt positions entry)).1 = .ok
    · rw [ite_eq_left_of_eq_true _ _ (eq_true ok)]
      obtain ⟨mv, mi⟩ := m2 ok
      generalize Hash.moveBy width lag (Hash.posAt positions entry) = m at mv mi ok m1
      have ub := upperBound_spec width positions m.2 mv hp ha positions.length 0 positions.length (Nat.zero_le _)
        (Nat.le_refl _) (by omega) (fun i h => absurd h (Nat.not_lt_zero i)) (fun i h1 h2 => by omega)
      rw [← mi]
      simp only [Bool.and_eq_true, decide_eq_true_eq]
      generalize upperBound width positions m.2 positions.length 0 positions.length = low at ub ⊢
      obtain ⟨u1, u2, u3⟩ := ub
      have cz : ∀ k, k < positions.length →
          (Integer.compare width (Hash.posAt positions k) m.2 = 0 ↔ (Hash.posAt positions k).int = m.2.int) := by
        intro k hk
        rw [Integer.compare_spec width _ _ (hp k hk) mv]
        constructor
        · intro h
          split at h
          · omega
          · split at h <;> omega
        · intro h
          simp [h]
      constructor
      · intro ⟨f1, f2⟩
        by_cases c : 0 < low ∧ Integer.compare width (Hash.posAt positions (low - 1)) m.2 = 0
        · rw [ite_eq_left_of_eq_true _ _ (eq_true c)] at f1 f2
          refine ⟨nr, by rw [mi]; exact m1.mp ok, low - 1, f1, (cz _ f1).mp c.2, fun k h1 h2 => ?_, f2⟩
          have := u3 k (by omega) h2
          omega
        · rw [ite_eq_right_of_eq_false _ _ (eq_false c)] at f1
          omega
      · intro ⟨_, _, j, jl, je, jlast, jv⟩
        have jlow : j < low := by
          by_cases d : j < low
          · exact d
          · have := u3 j (by omega) jl
            omega
        have jl1 : j = low - 1 := by
          by_cases d : j < low - 1
          · have p1 := u2 (low - 1) (by omega)
            have p2 := ha j (low - 1) (by omega) (by omega)
            exact absurd (by omega) (jlast (low - 1) d (by omega))
          · omega
        have c : 0 < low ∧ Integer.compare width (Hash.posAt positions (low - 1)) m.2 = 0 :=
          ⟨by omega, (cz _ (by omega)).mpr (by rw [← jl1]; exact je)⟩
        rw [ite_eq_left_of_eq_true _ _ (eq_true c)]
        exact ⟨by omega, by rw [← jl1]; exact jv⟩
    · rw [ite_eq_right_of_eq_false _ _ (eq_false ok)]
      simp only [Bool.false_eq_true, false_iff]
      exact fun h => ok (m1.mpr h.2.1)

/-- The check of `arm_agreement`: each position is at most the next, by the order of `orior_exact_compare`. -/
def ascends (width : Nat) (positions : List Exact) : Bool :=
  (List.range (positions.length - 1)).all fun i =>
    decide (Integer.compare width (Hash.posAt positions i) (Hash.posAt positions (i + 1)) ≤ 0)

/-- Where the check of each adjacent pair passes, `valid` positions ascend. -/
theorem ascends_spec (width : Nat) (positions : List Exact)
    (hp : ∀ i, i < positions.length → (Hash.posAt positions i).valid width) (h : ascends width positions = true) :
    Ascending positions := by
  have next : ∀ i, i + 1 < positions.length →
      (Hash.posAt positions i).int ≤ (Hash.posAt positions (i + 1)).int := by
    intro i hi
    have c := of_decide_eq_true (List.all_eq_true.mp h i (List.mem_range.mpr (by omega)))
    rw [Integer.compare_spec width _ _ (hp i (by omega)) (hp (i + 1) hi)] at c
    split at c
    · omega
    · split at c <;> omega
  unfold Ascending
  intro i j
  induction j with
  | zero =>
    intro hij _
    rw [show i = 0 by omega]
    exact Int.le_refl _
  | succ k ih =>
    intro hij hj
    by_cases e : i = k + 1
    · rw [e]
      exact Int.le_refl _
    · exact Int.le_trans (ih (by omega) (by omega)) (next k hj)

/-- The most positions that `orior_exact_agreement_cuda` sends: 256 threads in each of `2^31 - 1` blocks. -/
def gridBound : Nat := 0x7FFFFFFF * 256

/-- The count of `agreement_kernel`: each thread adds 1 where it hits, in some order, to an `unsigned long long`. -/
def kernelCount (width : Nat) (positions : List Exact) (values : List (BitVec 64)) (lag : Exact) : Nat :=
  (List.range positions.length).countP (threadHit width positions values lag) % 2 ^ 64

/-- `orior_exact_agreement_cuda`: 0 where the count is 0, none above `gridBound` positions, the count of the kernel
where the device meets each take and each copy, else none. None is the sentinel `(size_t)-1`. -/
def cudaAgreement (deviceMet : Bool) (width : Nat) (positions : List Exact) (values : List (BitVec 64))
    (lag : Exact) : Option Nat :=
  if positions.length = 0 then some 0
  else if gridBound < positions.length then none
  else if deviceMet then some (kernelCount width positions values lag) else none

/-- `arm_agreement` of the CUDA arm: the count of the host where the positions do not ascend. Else the count of the
device, or the count of the host where the device fails. -/
def cudaArmAgreement (deviceMet : Bool) (width widest : Nat) (orderMet scratchMet : Bool) (positions : List Exact)
    (values : List (BitVec 64)) (lag : Exact) (sorted : List Hash.Place) : Nat :=
  if ascends width positions then
    match cudaAgreement deviceMet width positions values lag with
    | some count => count
    | none => Hash.agreement width widest orderMet scratchMet positions values lag sorted
  else Hash.agreement width widest orderMet scratchMet positions values lag sorted

/-- Over fewer than `2^64` ascending `valid` positions, the count of the kernel is the count of the entries that
`Agrees`. -/
theorem kernelCount_spec (width : Nat) (positions : List Exact) (values : List (BitVec 64)) (lag : Exact)
    (hp : ∀ i, i < positions.length → (Hash.posAt positions i).valid width) (hl : lag.valid width)
    (ha : Ascending positions) (hc : positions.length < 2 ^ 64) :
    kernelCount width positions values lag =
      (List.range positions.length).countP (Hash.scanHit width (Integer.equal width) positions values lag) := by
  unfold kernelCount
  have e : (List.range positions.length).countP (threadHit width positions values lag) =
      (List.range positions.length).countP (Hash.scanHit width (Integer.equal width) positions values lag) := by
    apply List.countP_congr
    intro entry hm
    have he := List.mem_range.mp hm
    rw [threadHit_iff width positions values lag entry hp hl ha he,
      Hash.scanHit_iff width (Integer.equal width) positions values lag entry (Hash.equal_on width) hp hl he]
  rw [e]
  apply Nat.mod_eq_of_lt
  exact Nat.lt_of_le_of_lt (List.countP_le_length) (by simpa using hc)

/-- Over `valid` positions in any order, where the pool meets `moved`, the CUDA arm gives the count of
`orior_exact_agreement` on each path. -/
theorem cudaArmAgreement_spec (deviceMet : Bool) (width widest : Nat) (orderMet : Bool) (positions : List Exact)
    (values : List (BitVec 64)) (lag : Exact) (sorted : List Hash.Place)
    (hp : ∀ i, i < positions.length → (Hash.posAt positions i).valid width) (hl : lag.valid width)
    (hs : Hash.Sorted (Hash.places positions) sorted) :
    cudaArmAgreement deviceMet width widest orderMet true positions values lag sorted =
      Hash.agreement width widest orderMet true positions values lag sorted := by
  have host := (Hash.agreement_spec width widest orderMet true positions values lag sorted hp hl hs).2 rfl
  unfold cudaArmAgreement
  by_cases asc : ascends width positions = true
  · rw [ite_eq_left_of_eq_true _ _ (eq_true asc)]
    have ha := ascends_spec width positions hp asc
    unfold cudaAgreement
    by_cases z : positions.length = 0
    · rw [ite_eq_left_of_eq_true _ _ (eq_true z), host.1, z]
      rfl
    · rw [ite_eq_right_of_eq_false _ _ (eq_false z)]
      by_cases g : gridBound < positions.length
      · rw [ite_eq_left_of_eq_true _ _ (eq_true g)]
      · rw [ite_eq_right_of_eq_false _ _ (eq_false g)]
        have hc : positions.length < 2 ^ 64 := by
          unfold gridBound at g
          omega
        cases deviceMet
        · rfl
        · simp only [↓reduceIte]
          rw [host.1, kernelCount_spec width positions values lag hp hl ha hc]
  · rw [ite_eq_right_of_eq_false _ _ (eq_false asc)]

end ExactTypes.Arm
