import ExactTypes.Fermat

/-!
# exact_types, the Fourier transform of the Fermat ring

`fermat_fourier` transforms `2 ^ depth` elements of the ring in place. It puts them in the order of the reversed
index bits, then runs `depth` stages of butterflies. The root is `2 ^ root_bits`, and each product by a power of the
root is a `fermat_shift`.

- `total`, `total_add`, `total_mul`, `total_neg`, `total_congr`, `total_zero`, `total_const`, `total_append`,
  `total_swap`, `total_split`, `total_single`, `total_one`, `same_total`. The sum of the integers of a function below
  a bound.
- `pw`, `pw_add`, `same_mul_right`, `same_neg`, `same_of_eq'`, `same_pw_cycle`, `same_pw_mod`, `same_pw_half`,
  `same_shift`. The powers of 2 in the ring.
- `odd_part`, `total_pairs`, `orthogonal`. The sum of the powers of a root of the ring is `2 ^ depth` or 0.
- `rev`, `rev_lt`, `rev_mod`, `rev_top`, `rev_rev`, `rev_shift`, `rev_block`, `rev_zero`. The reversal of the low
  bits of an index.
- `reverseLoop`, `reverseLoop_eq`, `put`, `put_same`, `put_other`, `reorder`, `reorder_spec`, `reorder_all`,
  `reorder_keeps`. The bit reversal loop of `fermat_fourier`.
- `num`, `butterfly`, `butterfly_spec`, `steps`, `steps_spec`, `blocks`, `blocks_spec`. One butterfly, and the loops
  over the steps of a block and over the blocks of a stage.
- `stages`, `fourier`, `Spectrum`, `stage_step`, `stages_spec`, `fourier_spec`. After stage `t`, each block of
  `2 ^ t` elements holds the transform of every `2 ^ (depth - t)`-th input. After all the stages, element `k` is the
  sum over `m` of element `m` times `2 ^ (root_bits * m * k)`.
-/

namespace ExactTypes.Fourier

open ExactTypes.Limbs ExactTypes.Integer ExactTypes.Shift ExactTypes.Product ExactTypes.Karatsuba ExactTypes.Fermat

/-! ## Sums of integers -/

/-- The sum of `f k` for `k` below `n`. -/
def total (f : Nat → Int) : Nat → Int
  | 0 => 0
  | n + 1 => total f n + f n

/-- The sum of two terms is the sum of the two sums. -/
theorem total_add (f g : Nat → Int) : ∀ n, total (fun k => f k + g k) n = total f n + total g n
  | 0 => by simp [total]
  | n + 1 => by
    simp only [total]
    rw [total_add f g n]
    omega

/-- A factor of each term comes out of the sum. -/
theorem total_mul (c : Int) (f : Nat → Int) : ∀ n, total (fun k => c * f k) n = c * total f n
  | 0 => by simp [total]
  | n + 1 => by
    simp only [total]
    rw [total_mul c f n, Int.mul_add]

/-- The sum of the negatives is the negative of the sum. -/
theorem total_neg (f : Nat → Int) (n : Nat) : total (fun k => -f k) n = -total f n := by
  have e := total_mul (-1) f n
  simp only [Int.neg_one_mul] at e
  exact e

/-- Sums of terms that agree below the bound are equal. -/
theorem total_congr (f g : Nat → Int) : ∀ n, (∀ k, k < n → f k = g k) → total f n = total g n
  | 0, _ => rfl
  | n + 1, h => by
    simp only [total]
    rw [total_congr f g n (fun k hk => h k (by omega)), h n (by omega)]

/-- A sum of zeros is 0. -/
theorem total_zero (f : Nat → Int) : ∀ n, (∀ k, k < n → f k = 0) → total f n = 0
  | 0, _ => rfl
  | n + 1, h => by
    simp only [total]
    rw [total_zero f n (fun k hk => h k (by omega)), h n (by omega)]
    rfl

/-- The sum of `n` terms of `c` is `n * c`. -/
theorem total_const (c : Int) : ∀ n, total (fun _ => c) n = (n : Int) * c
  | 0 => by simp [total]
  | n + 1 => by
    simp only [total]
    rw [total_const c n]
    push_cast
    rw [Int.add_mul, Int.one_mul]

/-- A sum of `n + m` terms is the sum of the first `n` and the sum of the `m` after them. -/
theorem total_append (f : Nat → Int) (n : Nat) : ∀ m, total f (n + m) = total f n + total (fun k => f (n + k)) m
  | 0 => by simp [total]
  | m + 1 => by
    rw [← Nat.add_assoc]
    simp only [total]
    rw [total_append f n m]
    omega

/-- The order of two sums does not change their value. -/
theorem total_swap (f : Nat → Nat → Int) (n : Nat) :
    ∀ m, total (fun i => total (fun j => f i j) m) n = total (fun j => total (fun i => f i j) n) m
  | 0 => by
    simp only [total]
    exact total_zero _ n (fun _ _ => rfl)
  | m + 1 => by
    simp only [total]
    rw [total_add, total_swap f n m]

/-- A sum of `2 * s` terms is the sum of the even terms and the sum of the odd terms. -/
theorem total_split (f : Nat → Int) :
    ∀ s, total f (2 * s) = total (fun m => f (2 * m)) s + total (fun m => f (2 * m + 1)) s
  | 0 => by simp [total]
  | s + 1 => by
    rw [show 2 * (s + 1) = 2 * s + 1 + 1 by omega]
    simp only [total]
    rw [total_split f s]
    omega

/-- A sum with one term that is not 0 is that term. -/
theorem total_single (f : Nat → Int) (p : Nat) : ∀ n, p < n → (∀ k, k < n → k ≠ p → f k = 0) → total f n = f p
  | 0, hp, _ => absurd hp (Nat.not_lt_zero p)
  | n + 1, hp, h => by
    simp only [total]
    by_cases e : p = n
    · subst e
      rw [total_zero f p (fun k hk => h k (by omega) (by omega))]
      omega
    · rw [total_single f p n (by omega) (fun k hk hne => h k (by omega) hne), h n (by omega) (fun x => e x.symm)]
      omega

/-! ## Powers of 2 in the ring -/

/-- `2 ^ e` as an integer. -/
def pw (e : Nat) : Int := ((2 ^ e : Nat) : Int)

/-- The power of a sum is the product of the powers. -/
theorem pw_add (a b : Nat) : pw (a + b) = pw a * pw b := by
  unfold pw
  rw [Nat.pow_add, Int.natCast_mul]

/-- Terms that sum to the same terms sum to the same element. -/
theorem same_total (limbs : Nat) (f g : Nat → Int) :
    ∀ n, (∀ k, k < n → Same limbs (f k) (g k)) → Same limbs (total f n) (total g n)
  | 0, _ => same_refl _ _
  | n + 1, h => by
    simp only [total]
    exact same_add _ _ _ _ _ (same_total limbs f g n (fun k hk => h k (by omega))) (h n (by omega))

/-- A factor on the right keeps two elements the same. -/
theorem same_mul_right (limbs : Nat) (a b c : Int) (h : Same limbs a b) : Same limbs (a * c) (b * c) := by
  rw [Int.mul_comm a, Int.mul_comm b]
  exact same_mul limbs a b c h

/-- The negatives of two elements that are the same are the same. -/
theorem same_neg (limbs : Nat) (a b : Int) (h : Same limbs a b) : Same limbs (-a) (-b) := by
  have s := same_sub limbs 0 0 a b (same_refl limbs 0) h
  simp only [Int.zero_sub] at s
  exact s

/-- A power of 2 repeats with the period `2 * n`. -/
theorem same_pw_cycle (limbs e q : Nat) : Same limbs (pw (2 * (32 * limbs) * q + e)) (pw e) := by
  have c := same_cycle limbs 1 e q
  simp only [Nat.one_mul] at c
  exact c

/-- A power of 2 is the same as the power of its exponent modulo `2 * n`. -/
theorem same_pw_mod (limbs e : Nat) : Same limbs (pw e) (pw (e % (2 * (32 * limbs)))) := by
  have c := same_pw_cycle limbs (e % (2 * (32 * limbs))) (e / (2 * (32 * limbs)))
  rw [Nat.div_add_mod] at c
  exact c

/-- `2 ^ (n + e)` is the negative of `2 ^ e`. -/
theorem same_pw_half (limbs e : Nat) : Same limbs (pw (32 * limbs + e)) (-pw e) := by
  rw [pw_add]
  have m := same_mul limbs _ _ (pw e) (same_pow_n limbs)
  rw [Int.mul_neg, Int.mul_one, Int.mul_comm] at m
  exact m

/-! ## The sum of the powers of a root -/

/-- Each number above 0 is a power of 2 times an odd number. -/
theorem odd_part : ∀ bound M, 0 < M → M ≤ bound → ∃ v u, M = 2 ^ v * (2 * u + 1)
  | 0, _, h0, hb => absurd h0 (by omega)
  | bound + 1, M, h0, hb => by
    by_cases hm : M % 2 = 1
    · exact ⟨0, M / 2, by simp only [Nat.pow_zero, Nat.one_mul]; omega⟩
    · obtain ⟨v, u, e⟩ := odd_part bound (M / 2) (by omega) (by omega)
      refine ⟨v + 1, u, ?_⟩
      have h2 : M = 2 * (M / 2) := by omega
      rw [h2, e, Nat.pow_succ]
      grind

/-- Where `2 ^ (e * h)` is -1, the sum of `2 ^ (e * k)` over `2 * h * q` terms is 0 in the ring. -/
theorem total_pairs (limbs e h : Nat) (hh : Same limbs (pw (e * h)) (-1)) :
    ∀ q, Same limbs (total (fun k => pw (e * k)) (2 * h * q)) 0
  | 0 => by simp only [Nat.mul_zero, total]; exact same_refl _ _
  | q + 1 => by
    rw [show 2 * h * (q + 1) = 2 * h * q + (h + h) by grind, total_append, total_append]
    have rest := total_pairs limbs e h hh q
    have upper : Same limbs (total (fun k => pw (e * (2 * h * q + (h + k)))) h)
        (total (fun k => -pw (e * (2 * h * q + k))) h) := by
      apply same_total
      intro k _
      rw [show e * (2 * h * q + (h + k)) = e * (2 * h * q + k) + e * h by grind, pw_add]
      have m := same_mul limbs _ _ (pw (e * (2 * h * q + k))) hh
      rw [Int.mul_neg, Int.mul_one] at m
      exact m
    rw [total_neg] at upper
    have sum := same_add limbs _ _ _ _ rest (same_add limbs _ _ _ _ (same_refl limbs
      (total (fun k => pw (e * (2 * h * q + k))) h)) upper)
    have z : ∀ a : Int, (0 : Int) + (a + -a) = 0 := fun a => by omega
    rw [z] at sum
    exact sum

/-- The sum of `2 ^ (r * M * k)` for `k` below `2 ^ depth`, with `r * 2 ^ depth = 2 * n`. It is `2 ^ depth` in the
ring where `2 ^ depth` divides `M`, and 0 else. -/
theorem orthogonal (limbs d r M : Nat) (hd : 1 ≤ d) (hr : r * 2 ^ d = 2 * (32 * limbs)) :
    Same limbs (total (fun k => pw (r * M * k)) (2 ^ d)) (if M % 2 ^ d = 0 then ((2 ^ d : Nat) : Int) else 0) := by
  by_cases hm : M % 2 ^ d = 0
  · simp only [hm, ↓reduceIte]
    have one : Same limbs (total (fun k => pw (r * M * k)) (2 ^ d)) (total (fun _ => 1) (2 ^ d)) := by
      apply same_total
      intro k _
      have e : r * M * k = 2 * (32 * limbs) * (M / 2 ^ d * k) + 0 := by
        rw [← hr]
        have d2 : M = 2 ^ d * (M / 2 ^ d) := by
          have := Nat.mod_add_div M (2 ^ d)
          rw [hm, Nat.zero_add] at this
          exact this.symm
        rw [Nat.add_zero]
        conv => lhs; rw [d2]
        grind
      rw [e]
      exact same_pw_cycle limbs 0 _
    rw [total_const, Int.mul_one] at one
    exact one
  · simp only [hm, ↓reduceIte]
    obtain ⟨v, u, e⟩ := odd_part M M (Nat.pos_of_ne_zero (fun h0 => hm (by rw [h0, Nat.zero_mod]))) (Nat.le_refl M)
    have hv : v < d := by
      by_cases c : v < d
      · exact c
      · exfalso
        apply hm
        rw [e]
        apply Nat.mod_eq_zero_of_dvd
        exact Nat.dvd_trans (Nat.pow_dvd_pow 2 (by omega)) (Nat.dvd_mul_right _ _)
    have pd : 2 ^ d = 2 * 2 ^ (d - 1 - v) * 2 ^ v := by
      rw [Nat.mul_assoc, ← Nat.pow_add, ← Nat.pow_succ']
      congr 1
      omega
    have hh : Same limbs (pw (r * M * 2 ^ (d - 1 - v))) (-1) := by
      have half : r * 2 ^ (d - 1) = 32 * limbs := by
        have p : 2 ^ d = 2 * 2 ^ (d - 1) := by rw [← Nat.pow_succ']; congr 1; omega
        rw [p] at hr
        grind
      have ex : r * M * 2 ^ (d - 1 - v) = 2 * (32 * limbs) * u + 32 * limbs := by
        rw [e, ← half]
        have p : 2 ^ (d - 1) = 2 ^ v * 2 ^ (d - 1 - v) := by rw [← Nat.pow_add]; congr 1; omega
        rw [p]
        grind
      rw [ex]
      have c := same_pw_cycle limbs (32 * limbs) u
      have n := same_pw_half limbs 0
      rw [Nat.add_zero] at n
      have one : pw 0 = 1 := rfl
      rw [one] at n
      exact same_trans _ _ _ _ c n
    rw [pd]
    exact total_pairs limbs (r * M) (2 ^ (d - 1 - v)) hh (2 ^ v)

/-! ## The reversal of the index bits -/

/-- The reversal of the low `d` bits of `i`: bit 0 goes to bit `d - 1`. -/
def rev : Nat → Nat → Nat
  | 0, _ => 0
  | d + 1, i => (i % 2) * 2 ^ d + rev d (i / 2)

/-- A reversal of `d` bits is below `2 ^ d`. -/
theorem rev_lt : ∀ d i, rev d i < 2 ^ d
  | 0, _ => by simp [rev]
  | d + 1, i => by
    simp only [rev]
    have := rev_lt d (i / 2)
    rw [Nat.pow_succ]
    have : i % 2 ≤ 1 := by omega
    have : i % 2 * 2 ^ d ≤ 1 * 2 ^ d := Nat.mul_le_mul_right _ this
    omega

/-- The reversal of `d` bits reads the low `d` bits alone. -/
theorem rev_mod : ∀ d i, rev d (i % 2 ^ d) = rev d i
  | 0, _ => rfl
  | d + 1, i => by
    simp only [rev]
    rw [Nat.pow_succ', Nat.mod_mul_right_div_self, rev_mod d (i / 2)]
    congr 2
    rw [Nat.mod_mul_right_mod]

/-- The reversal of `d + 1` bits: the low `d` bits reversed go up one bit, and the top bit goes to bit 0. -/
theorem rev_top : ∀ d i, i < 2 ^ (d + 1) → rev (d + 1) i = rev d (i % 2 ^ d) * 2 + i / 2 ^ d
  | 0, i, h => by
    simp only [rev, Nat.pow_zero, Nat.mul_one, Nat.div_one, Nat.zero_mul, Nat.zero_add, Nat.add_zero]
    simp at h
    omega
  | d + 1, i, h => by
    rw [rev, rev_top d (i / 2) (by rw [Nat.pow_succ] at h; omega), rev_mod, rev_mod, rev]
    rw [Nat.div_div_eq_div_mul, ← Nat.pow_succ']
    have m2 : i % 2 ^ (d + 1) % 2 = i % 2 := by
      rw [Nat.pow_succ', Nat.mod_mul_right_mod]
    have d2 : i % 2 ^ (d + 1) / 2 = i / 2 % 2 ^ d := by
      rw [Nat.pow_succ', Nat.mod_mul_right_div_self]
    simp only [Nat.succ_eq_add_one, Nat.pow_succ]
    grind

/-- The reversal of `d` bits undoes itself below `2 ^ d`. -/
theorem rev_rev : ∀ d i, i < 2 ^ d → rev d (rev d i) = i
  | 0, i, h => by simp at h; simp [rev, h]
  | d + 1, i, h => by
    rw [rev_top d i h]
    have lt := rev_lt d (i % 2 ^ d)
    have top : i / 2 ^ d ≤ 1 := by
      rw [Nat.pow_succ] at h
      exact Nat.le_of_lt_succ (Nat.div_lt_of_lt_mul h)
    simp only [rev]
    have m : (rev d (i % 2 ^ d) * 2 + i / 2 ^ d) % 2 = i / 2 ^ d := by
      generalize rev d (i % 2 ^ d) = R
      generalize i / 2 ^ d = t at top
      omega
    have q : (rev d (i % 2 ^ d) * 2 + i / 2 ^ d) / 2 = rev d (i % 2 ^ d) := by
      generalize rev d (i % 2 ^ d) = R
      generalize i / 2 ^ d = t at top
      omega
    rw [m, q, rev_rev d (i % 2 ^ d) (Nat.mod_lt _ (Nat.two_pow_pos d))]
    have := Nat.div_add_mod i (2 ^ d)
    grind

/-- Bits of 0 below bit `t` drop out of the reversal. -/
theorem rev_shift : ∀ t d m, t ≤ d → rev d (2 ^ t * m) = rev (d - t) m
  | 0, d, m, _ => by simp
  | t + 1, d, m, h => by
    obtain ⟨d', rfl⟩ : ∃ d', d = d' + 1 := ⟨d - 1, by omega⟩
    simp only [rev]
    have e0 : 2 ^ (t + 1) * m % 2 = 0 := by rw [Nat.pow_succ]; grind
    have e1 : 2 ^ (t + 1) * m / 2 = 2 ^ t * m := by rw [Nat.pow_succ]; grind
    rw [e0, e1, rev_shift t d' m (by omega), Nat.zero_mul, Nat.zero_add]
    rw [show d' + 1 - (t + 1) = d' - t by omega]

/-- In a block of `2 ^ (t + 1)` indices, the index `2 ^ t` up has the reversal `2 ^ (d - 1 - t)` up. -/
theorem rev_block (d t b : Nat) (ht : t < d) :
    rev d (b * 2 ^ (t + 1) + 2 ^ t) = rev d (b * 2 ^ (t + 1)) + 2 ^ (d - 1 - t) := by
  have e1 : b * 2 ^ (t + 1) + 2 ^ t = 2 ^ t * (2 * b + 1) := by rw [Nat.pow_succ]; grind
  have e2 : b * 2 ^ (t + 1) = 2 ^ t * (2 * b) := by rw [Nat.pow_succ]; grind
  rw [e1, e2, rev_shift t d _ (by omega), rev_shift t d _ (by omega)]
  obtain ⟨k, hk⟩ : ∃ k, d - t = k + 1 := ⟨d - t - 1, by omega⟩
  rw [hk, show d - 1 - t = k by omega]
  simp only [rev]
  have a : (2 * b + 1) % 2 = 1 := by omega
  have b1 : (2 * b + 1) / 2 = b := by omega
  have c : 2 * b % 2 = 0 := by omega
  have d1 : 2 * b / 2 = b := by omega
  rw [a, b1, c, d1]
  omega

/-- The reversal of 0 is 0. -/
theorem rev_zero : ∀ d, rev d 0 = 0
  | 0 => rfl
  | d + 1 => by simp [rev, rev_zero d]

/-! ## The bit reversal loop -/

/-- The inner loop of the bit reversal in `fermat_fourier`, after `bit` steps. Each step puts bit `bit` of `index` at
bit `depth - 1 - bit`. -/
def reverseLoop (depth index : Nat) : Nat → Nat
  | 0 => 0
  | bit + 1 => reverseLoop depth index bit ||| ((index >>> bit) &&& 1) <<< (depth - 1 - bit)

/-- After `bit` steps the loop holds the reversal of the low `bit` bits, at the top of `depth` bits. -/
theorem reverseLoop_eq (depth index : Nat) :
    ∀ bit, bit ≤ depth → reverseLoop depth index bit = rev bit (index % 2 ^ bit) * 2 ^ (depth - bit)
  | 0, _ => by simp [reverseLoop, rev]
  | bit + 1, h => by
    simp only [reverseLoop]
    rw [reverseLoop_eq depth index bit (by omega), Nat.shiftRight_eq_div_pow, Nat.and_one_is_mod, Nat.shiftLeft_eq]
    rw [rev_top bit _ (Nat.mod_lt _ (Nat.two_pow_pos _))]
    have m1 : index % 2 ^ (bit + 1) % 2 ^ bit = index % 2 ^ bit :=
      Nat.mod_mod_of_dvd _ (Nat.pow_dvd_pow 2 (by omega))
    have m2 : index % 2 ^ (bit + 1) / 2 ^ bit = index / 2 ^ bit % 2 := by
      rw [Nat.pow_succ, Nat.mod_mul_right_div_self]
    rw [m1, m2]
    have p : 2 ^ (depth - bit) = 2 ^ (depth - 1 - bit + 1) := by congr 1; omega
    rw [p, Nat.mul_comm (rev bit (index % 2 ^ bit)), Nat.mul_comm (rev bit (index % 2 ^ bit) * 2 + index / 2 ^ bit % 2)]
    have lt : index / 2 ^ bit % 2 * 2 ^ (depth - 1 - bit) < 2 ^ (depth - 1 - bit + 1) := by
      rw [Nat.pow_succ]
      have : index / 2 ^ bit % 2 ≤ 1 := by omega
      have := Nat.mul_le_mul_right (2 ^ (depth - 1 - bit)) this
      have := Nat.two_pow_pos (depth - 1 - bit)
      omega
    rw [← Nat.two_pow_add_eq_or_of_lt lt, Nat.pow_succ]
    grind

/-- The value of a function with one place set. -/
def put {α : Type} (f : Nat → α) (p : Nat) (v : α) : Nat → α := fun i => if i = p then v else f i

/-- A set place reads back its value. -/
theorem put_same {α : Type} (f : Nat → α) (p : Nat) (v : α) : put f p v p = v := by simp [put]

/-- The other places keep their values. -/
theorem put_other {α : Type} (f : Nat → α) (p : Nat) (v : α) (i : Nat) (h : i ≠ p) : put f p v i = f i := by
  simp [put, h]

/-- The outer loop of the bit reversal in `fermat_fourier`, after `index` steps. Step `index` swaps the elements
`index` and its reversal where the reversal is above `index`. -/
def reorder {α : Type} (depth : Nat) (xs : Nat → α) : Nat → Nat → α
  | 0 => xs
  | index + 1 =>
    let ys := reorder depth xs index
    let r := reverseLoop depth index depth
    if index < r then put (put ys index (ys r)) r (ys index) else ys

/-- After `a` steps, an element below `2 ^ depth` holds the element at its reversal where it or its reversal is
below `a`. -/
theorem reorder_spec {α : Type} (depth : Nat) (xs : Nat → α) :
    ∀ a, a ≤ 2 ^ depth → ∀ i, i < 2 ^ depth →
      reorder depth xs a i = if i < a ∨ rev depth i < a then xs (rev depth i) else xs i
  | 0, _, i, _ => by simp [reorder]
  | a + 1, ha, i, hi => by
    have ih := reorder_spec depth xs a (by omega)
    have hr : reverseLoop depth a depth = rev depth a := by
      rw [reverseLoop_eq depth a depth (Nat.le_refl _), Nat.mod_eq_of_lt (by omega), Nat.sub_self, Nat.pow_zero,
        Nat.mul_one]
    have rlt := rev_lt depth a
    have rr := rev_rev depth a (by omega)
    simp only [reorder, hr]
    by_cases c : a < rev depth a
    · simp only [c, ↓reduceIte]
      by_cases i1 : i = rev depth a
      · subst i1
        rw [put_same, ih a (by omega)]
        have n1 : ¬ (a < a ∨ rev depth a < a) := by omega
        have t : rev depth a < a + 1 ∨ a < a + 1 := by omega
        simp only [n1, ↓reduceIte, rr, t]
      · rw [put_other _ _ _ _ i1]
        by_cases i2 : i = a
        · subst i2
          rw [put_same, ih (rev depth i) rlt, rr]
          have n1 : ¬ (rev depth i < i ∨ i < i) := by omega
          have t : i < i + 1 ∨ rev depth i < i + 1 := by omega
          simp only [n1, t, ↓reduceIte]
        · rw [put_other _ _ _ _ i2, ih i hi]
          have ri : rev depth i ≠ a := fun e => i1 (by rw [← e, rev_rev depth i hi])
          have : (i < a ∨ rev depth i < a) ↔ (i < a + 1 ∨ rev depth i < a + 1) := by omega
          simp only [this]
    · simp only [c, ↓reduceIte]
      rw [ih i hi]
      by_cases i2 : i = a
      · subst i2
        have t : i < i + 1 ∨ rev depth i < i + 1 := by omega
        simp only [t, ↓reduceIte]
        by_cases e : rev depth i = i
        · rw [e]
          simp
        · have t1 : rev depth i < i := by omega
          simp only [t1, or_true, ↓reduceIte]
      · by_cases i1 : i = rev depth a
        · subst i1
          rw [rr]
          have t1 : rev depth a < a := by
            have : rev depth a ≠ a := i2
            omega
          have t2 : rev depth a < a + 1 := by omega
          simp only [t1, t2, true_or, ↓reduceIte]
        · have ri : rev depth i ≠ a := fun e => i1 (by rw [← e, rev_rev depth i hi])
          have : (i < a ∨ rev depth i < a) ↔ (i < a + 1 ∨ rev depth i < a + 1) := by omega
          simp only [this]

/-- After all `2 ^ depth` steps, each element below `2 ^ depth` holds the element at its reversal. -/
theorem reorder_all {α : Type} (depth : Nat) (xs : Nat → α) (i : Nat) (hi : i < 2 ^ depth) :
    reorder depth xs (2 ^ depth) i = xs (rev depth i) := by
  rw [reorder_spec depth xs (2 ^ depth) (Nat.le_refl _) i hi, ]
  simp only [hi, true_or, ↓reduceIte]


/-- Each element after the bit reversal is an element of the input. -/
theorem reorder_keeps {α : Type} (P : α → Prop) (depth : Nat) (xs : Nat → α) (h : ∀ i, P (xs i)) :
    ∀ a i, P (reorder depth xs a i)
  | 0, i => h i
  | a + 1, i => by
    have ih := reorder_keeps P depth xs h a
    simp only [reorder]
    split
    · unfold put
      split
      · exact ih _
      · split
        · exact ih _
        · exact ih _
    · exact ih i

/-! ## The butterflies -/

/-- The integer of element `i`. -/
def num (xs : Nat → List (BitVec 32)) (i : Nat) : Int := (value (xs i) : Int)

/-- One butterfly of `fermat_fourier` on the elements `upper` and `lower`. The lower element times `2 ^ shift` is
`turned`. The lower element becomes the upper less `turned`, and then the upper becomes the upper plus `turned`. -/
def butterfly (limbs shift : Nat) (xs : Nat → List (BitVec 32)) (upper lower : Nat) : Nat → List (BitVec 32) :=
  put (put xs lower (ringSubtract limbs (xs upper) (ringShift limbs (xs lower) shift))) upper
    (ringAdd limbs (xs upper) (ringShift limbs (xs lower) shift))

/-- A butterfly keeps each element in the ring. It gives `u + v * 2 ^ shift` and `u - v * 2 ^ shift`, and it changes
no other element. -/
theorem butterfly_spec (limbs shift : Nat) (hl : 1 ≤ limbs) (xs : Nat → List (BitVec 32))
    (hx : ∀ i, InRing limbs (xs i)) (upper lower : Nat) (hne : upper ≠ lower) :
    (∀ i, InRing limbs (butterfly limbs shift xs upper lower i)) ∧
      (∀ i, i ≠ upper → i ≠ lower → butterfly limbs shift xs upper lower i = xs i) ∧
      Same limbs (num (butterfly limbs shift xs upper lower) upper) (num xs upper + num xs lower * pw shift) ∧
      Same limbs (num (butterfly limbs shift xs upper lower) lower) (num xs upper - num xs lower * pw shift) := by
  obtain ⟨t1, t2⟩ := ringShift_spec limbs hl (xs lower) (hx lower) shift
  rw [Int.natCast_mul] at t2
  obtain ⟨a1, a2⟩ := ringAdd_spec limbs hl (xs upper) _ (hx upper) t1
  obtain ⟨s1, s2⟩ := ringSubtract_spec limbs (xs upper) _ (hx upper) t1
  refine ⟨fun i => ?_, fun i h1 h2 => ?_, ?_, ?_⟩
  · unfold butterfly put
    split
    · exact a1
    · split
      · exact s1
      · exact hx i
  · unfold butterfly
    rw [put_other _ _ _ _ h1, put_other _ _ _ _ h2]
  · unfold butterfly num
    rw [put_same]
    exact same_trans _ _ _ _ a2 (same_add _ _ _ _ _ (same_refl _ _) t2)
  · unfold butterfly num
    rw [put_other _ _ _ _ (Ne.symm hne), put_same]
    exact same_trans _ _ _ _ s2 (same_sub _ _ _ _ _ (same_refl _ _) t2)

/-- The loop over `step` in one block of a stage of `fermat_fourier`, after `k` steps. The block starts at `start`.
Step `j` runs the butterfly on the elements `start + j` and `start + j + half`, with the shift `j * stageBits`
modulo `cycle`. -/
def steps (limbs stageBits cycle start half : Nat) (xs : Nat → List (BitVec 32)) : Nat → Nat → List (BitVec 32)
  | 0 => xs
  | k + 1 => butterfly limbs ((k * stageBits) % cycle) (steps limbs stageBits cycle start half xs k) (start + k)
      (start + k + half)

/-- After `k` steps of a block, the pairs below `k` hold their butterflies, and the other elements keep their
values. -/
theorem steps_spec (limbs stageBits cycle start half : Nat) (hl : 1 ≤ limbs) (xs : Nat → List (BitVec 32))
    (hx : ∀ i, InRing limbs (xs i)) :
    ∀ k, k ≤ half →
      (∀ i, InRing limbs (steps limbs stageBits cycle start half xs k i)) ∧
      (∀ i, (i < start ∨ start + k ≤ i) → (i < start + half ∨ start + half + k ≤ i) →
        steps limbs stageBits cycle start half xs k i = xs i) ∧
      ∀ j, j < k →
        Same limbs (num (steps limbs stageBits cycle start half xs k) (start + j))
          (num xs (start + j) + num xs (start + j + half) * pw ((j * stageBits) % cycle)) ∧
        Same limbs (num (steps limbs stageBits cycle start half xs k) (start + j + half))
          (num xs (start + j) - num xs (start + j + half) * pw ((j * stageBits) % cycle))
  | 0, _ => ⟨hx, fun _ _ _ => rfl, fun _ h => absurd h (Nat.not_lt_zero _)⟩
  | k + 1, hk => by
    obtain ⟨i1, i2, i3⟩ := steps_spec limbs stageBits cycle start half hl xs hx k (by omega)
    obtain ⟨b1, b2, b3, b4⟩ := butterfly_spec limbs ((k * stageBits) % cycle) hl
      (steps limbs stageBits cycle start half xs k) i1 (start + k) (start + k + half) (by omega)
    have up : steps limbs stageBits cycle start half xs k (start + k) = xs (start + k) :=
      i2 _ (by omega) (by omega)
    have low : steps limbs stageBits cycle start half xs k (start + k + half) = xs (start + k + half) :=
      i2 _ (by omega) (by omega)
    simp only [steps]
    refine ⟨b1, fun i h1 h2 => ?_, fun j hj => ?_⟩
    · rw [b2 i (by omega) (by omega)]
      exact i2 i (by omega) (by omega)
    · by_cases e : j = k
      · subst e
        unfold num at b3 b4 ⊢
        rw [up, low] at b3 b4
        exact ⟨b3, b4⟩
      · have n1 : butterfly limbs ((k * stageBits) % cycle) (steps limbs stageBits cycle start half xs k) (start + k)
            (start + k + half) (start + j) = steps limbs stageBits cycle start half xs k (start + j) :=
          b2 _ (by omega) (by omega)
        have n2 : butterfly limbs ((k * stageBits) % cycle) (steps limbs stageBits cycle start half xs k) (start + k)
            (start + k + half) (start + j + half) = steps limbs stageBits cycle start half xs k (start + j + half) :=
          b2 _ (by omega) (by omega)
        obtain ⟨c1, c2⟩ := i3 j (by omega)
        unfold num at c1 c2 ⊢
        rw [n1, n2]
        exact ⟨c1, c2⟩

/-- The loop over `start` in one stage of `fermat_fourier`, after `b` blocks of `span` elements. -/
def blocks (limbs stageBits cycle span : Nat) (xs : Nat → List (BitVec 32)) : Nat → Nat → List (BitVec 32)
  | 0 => xs
  | b + 1 => steps limbs stageBits cycle (b * span) (span / 2) (blocks limbs stageBits cycle span xs b) (span / 2)

/-- After `b` blocks, each pair of each block below `b` holds its butterfly, and the elements from block `b` up keep
their values. -/
theorem blocks_spec (limbs stageBits cycle half : Nat) (hl : 1 ≤ limbs) (xs : Nat → List (BitVec 32))
    (hx : ∀ i, InRing limbs (xs i)) :
    ∀ b,
      (∀ i, InRing limbs (blocks limbs stageBits cycle (2 * half) xs b i)) ∧
      (∀ i, b * (2 * half) ≤ i → blocks limbs stageBits cycle (2 * half) xs b i = xs i) ∧
      ∀ b', b' < b → ∀ j, j < half →
        Same limbs (num (blocks limbs stageBits cycle (2 * half) xs b) (b' * (2 * half) + j))
          (num xs (b' * (2 * half) + j) + num xs (b' * (2 * half) + j + half) * pw ((j * stageBits) % cycle)) ∧
        Same limbs (num (blocks limbs stageBits cycle (2 * half) xs b) (b' * (2 * half) + j + half))
          (num xs (b' * (2 * half) + j) - num xs (b' * (2 * half) + j + half) * pw ((j * stageBits) % cycle))
  | 0 => ⟨hx, fun _ _ => rfl, fun _ h => absurd h (Nat.not_lt_zero _)⟩
  | b + 1 => by
    obtain ⟨i1, i2, i3⟩ := blocks_spec limbs stageBits cycle half hl xs hx b
    have hh : 2 * half / 2 = half := by omega
    simp only [blocks, hh]
    obtain ⟨s1, s2, s3⟩ := steps_spec limbs stageBits cycle (b * (2 * half)) half hl
      (blocks limbs stageBits cycle (2 * half) xs b) i1 half (Nat.le_refl _)
    have far : ∀ i, (i < b * (2 * half) ∨ (b + 1) * (2 * half) ≤ i) →
        steps limbs stageBits cycle (b * (2 * half)) half (blocks limbs stageBits cycle (2 * half) xs b) half i =
          blocks limbs stageBits cycle (2 * half) xs b i := by
      intro i h
      rw [Nat.add_mul, Nat.one_mul] at h
      exact s2 i (by omega) (by omega)
    refine ⟨s1, fun i h => ?_, fun b' hb j hj => ?_⟩
    · rw [far i (Or.inr h)]
      exact i2 i (Nat.le_trans (Nat.mul_le_mul_right _ (Nat.le_succ b)) h)
    · by_cases e : b' = b
      · subst e
        have u : blocks limbs stageBits cycle (2 * half) xs b' (b' * (2 * half) + j) = xs (b' * (2 * half) + j) :=
          i2 _ (by omega)
        have v : blocks limbs stageBits cycle (2 * half) xs b' (b' * (2 * half) + j + half) =
            xs (b' * (2 * half) + j + half) := i2 _ (by omega)
        obtain ⟨c1, c2⟩ := s3 j hj
        unfold num at c1 c2 ⊢
        rw [u, v] at c1 c2
        exact ⟨c1, c2⟩
      · have lt : (b' + 1) * (2 * half) ≤ b * (2 * half) := Nat.mul_le_mul_right _ (by omega)
        rw [Nat.add_mul, Nat.one_mul] at lt
        obtain ⟨c1, c2⟩ := i3 b' (by omega) j hj
        unfold num at c1 c2 ⊢
        rw [far _ (Or.inl (by omega)), far _ (Or.inl (by omega))]
        exact ⟨c1, c2⟩

/-- The loop over `span` of `fermat_fourier`, after `t` stages on `count` elements with the root `2 ^ rootBits`. The
stage with the span `2 ^ (t + 1)` runs `count / 2 ^ (t + 1)` blocks. Its shift step is `rootBits * (count / span)`
modulo the cycle `2 * n`. -/
def stages (limbs rootBits count : Nat) (xs : Nat → List (BitVec 32)) : Nat → Nat → List (BitVec 32)
  | 0 => xs
  | t + 1 => blocks limbs ((rootBits * (count / 2 ^ (t + 1))) % (2 * (32 * limbs))) (2 * (32 * limbs)) (2 ^ (t + 1))
      (stages limbs rootBits count xs t) (count / 2 ^ (t + 1))

/-- `fermat_fourier` on `2 ^ depth` elements with the root `2 ^ rootBits`: the bit reversal, then the stages. -/
def fourier (limbs rootBits depth : Nat) (xs : Nat → List (BitVec 32)) : Nat → List (BitVec 32) :=
  stages limbs rootBits (2 ^ depth) (reorder depth xs (2 ^ depth)) depth

/-- A shift by a shift modulo the cycle is the same as a shift by the whole product. -/
theorem same_shift (limbs j s : Nat) :
    Same limbs (pw ((j * (s % (2 * (32 * limbs)))) % (2 * (32 * limbs)))) (pw (j * s)) := by
  have a := same_pw_mod limbs (j * (s % (2 * (32 * limbs))))
  have b := same_pw_cycle limbs (j * (s % (2 * (32 * limbs)))) (j * (s / (2 * (32 * limbs))))
  have e : 2 * (32 * limbs) * (j * (s / (2 * (32 * limbs)))) + j * (s % (2 * (32 * limbs))) = j * s := by
    have := Nat.div_add_mod s (2 * (32 * limbs))
    conv => rhs; rw [← this]
    grind
  rw [e] at b
  exact same_trans _ _ _ _ (same_symm _ _ _ a) (same_symm _ _ _ b)

/-- The transform of the elements of block `c` after `t` stages. Element `c + k` is the sum over `m` of the input at
`rev c + m * 2 ^ (depth - t)`, times `2 ^ (rootBits * 2 ^ (depth - t) * m * k)`. -/
def Spectrum (limbs rootBits depth : Nat) (x : Nat → Int) (ys : Nat → List (BitVec 32)) (t : Nat) : Prop :=
  ∀ c k, c % 2 ^ t = 0 → c < 2 ^ depth → k < 2 ^ t →
    Same limbs (num ys (c + k))
      (total (fun m => x (rev depth c + m * 2 ^ (depth - t)) * pw (rootBits * 2 ^ (depth - t) * m * k)) (2 ^ t))


/-- A sum of one term is the term. -/
theorem total_one (f : Nat → Int) : total f 1 = f 0 := by
  show total f 0 + f 0 = f 0
  simp [total]

/-- Equal integers are the same element. -/
theorem same_of_eq' (limbs : Nat) (a b : Int) (h : a = b) : Same limbs a b := h ▸ same_refl limbs a

/-- One stage takes the transforms of blocks of `2 ^ t` to the transforms of blocks of `2 ^ (t + 1)`. The two halves
of a block hold the transforms of the even and the odd terms. The upper butterfly adds them. The lower one takes them
apart, since `2 ^ (rootBits * 2 ^ (depth - 1))` is -1. -/
theorem stage_step (limbs rootBits depth t q : Nat) (hl : 1 ≤ limbs) (ht : t < depth)
    (hq : rootBits * 2 ^ (depth - 1) = 2 * (32 * limbs) * q + 32 * limbs) (x : Nat → Int)
    (ys : Nat → List (BitVec 32)) (hy : ∀ i, InRing limbs (ys i)) (hs : Spectrum limbs rootBits depth x ys t) :
    (∀ i, InRing limbs (blocks limbs ((rootBits * (2 ^ depth / 2 ^ (t + 1))) % (2 * (32 * limbs)))
      (2 * (32 * limbs)) (2 ^ (t + 1)) ys (2 ^ depth / 2 ^ (t + 1)) i)) ∧
    Spectrum limbs rootBits depth x (blocks limbs ((rootBits * (2 ^ depth / 2 ^ (t + 1))) % (2 * (32 * limbs)))
      (2 * (32 * limbs)) (2 ^ (t + 1)) ys (2 ^ depth / 2 ^ (t + 1))) (t + 1) := by
  have hspan : 2 ^ (t + 1) = 2 * 2 ^ t := by rw [Nat.pow_succ, Nat.mul_comm]
  have hcount : 2 ^ depth / 2 ^ (t + 1) = 2 ^ (depth - t - 1) := by
    rw [Nat.pow_div (by omega) (by decide)]
    congr 1
  have hP2 : 2 ^ (depth - t) = 2 * 2 ^ (depth - t - 1) := by
    rw [← Nat.pow_succ']
    congr 1
    omega
  have hPh : 2 ^ (depth - t - 1) * 2 ^ t = 2 ^ (depth - 1) := by
    rw [← Nat.pow_add]
    congr 1
    omega
  have hD : 2 ^ depth = 2 * 2 ^ t * 2 ^ (depth - t - 1) := by
    rw [← hspan, ← Nat.pow_add]
    congr 1
    omega
  have rb : ∀ b, rev depth (b * (2 * 2 ^ t) + 2 ^ t) = rev depth (b * (2 * 2 ^ t)) + 2 ^ (depth - t - 1) := by
    intro b
    rw [← hspan, rev_block depth t b ht, show depth - 1 - t = depth - t - 1 by omega]
  have hpos : 0 < 2 ^ t := Nat.two_pow_pos t
  have hT1 : depth - (t + 1) = depth - t - 1 := by omega
  unfold Spectrum at hs ⊢
  rw [hP2] at hs
  rw [← hPh] at hq
  rw [hcount, hspan, hT1]
  generalize 2 ^ depth = D at *
  generalize 2 ^ (depth - t - 1) = P at *
  generalize 2 ^ t = h at *
  obtain ⟨B1, B2, B3⟩ := blocks_spec limbs ((rootBits * P) % (2 * (32 * limbs))) (2 * (32 * limbs)) h hl ys hy P
  refine ⟨B1, ?_⟩
  intro c k hc hcl hk
  obtain ⟨b, rfl⟩ : ∃ b, c = b * (2 * h) :=
    ⟨c / (2 * h), (Nat.div_mul_cancel (Nat.dvd_of_mod_eq_zero hc)).symm⟩
  have hb : b < P := by
    rw [hD, Nat.mul_comm (2 * h) P] at hcl
    exact Nat.lt_of_mul_lt_mul_right hcl
  have room : b * (2 * h) + 2 * h ≤ D := by
    have := Nat.mul_le_mul_right (2 * h) (show b + 1 ≤ P by omega)
    rw [Nat.add_mul, Nat.one_mul, Nat.mul_comm P] at this
    rw [hD]
    exact this
  have m0 : b * (2 * h) % h = 0 := by
    rw [show b * (2 * h) = b * 2 * h by rw [Nat.mul_assoc]]
    exact Nat.mul_mod_left _ _
  have m1 : (b * (2 * h) + h) % h = 0 := by
    rw [show b * (2 * h) + h = (b * 2 + 1) * h by rw [Nat.add_mul, Nat.one_mul, Nat.mul_assoc]]
    exact Nat.mul_mod_left _ _
  have hE := fun k (hk : k < h) => hs (b * (2 * h)) k m0 (by omega) hk
  have hO := fun k (hk : k < h) => hs (b * (2 * h) + h) k m1 (by omega) hk
  simp only [rb b] at hO
  generalize rev depth (b * (2 * h)) = s at hE hO ⊢
  have hq' := hq
  by_cases hkh : k < h
  · obtain ⟨u1, _⟩ := B3 b hb k hkh
    have sp := total_split (fun m => x (s + m * P) * pw (rootBits * P * m * k)) h
    have eA : total (fun m => x (s + 2 * m * P) * pw (rootBits * P * (2 * m) * k)) h =
        total (fun m => x (s + m * (2 * P)) * pw (rootBits * (2 * P) * m * k)) h :=
      total_congr _ _ h (fun m _ => by
        rw [show 2 * m * P = m * (2 * P) by grind,
          show rootBits * P * (2 * m) * k = rootBits * (2 * P) * m * k by grind])
    have eB : total (fun m => x (s + (2 * m + 1) * P) * pw (rootBits * P * (2 * m + 1) * k)) h =
        pw (rootBits * P * k) * total (fun m => x (s + P + m * (2 * P)) * pw (rootBits * (2 * P) * m * k)) h := by
      rw [← total_mul]
      apply total_congr
      intro m _
      rw [show s + (2 * m + 1) * P = s + P + m * (2 * P) by grind,
        show rootBits * P * (2 * m + 1) * k = rootBits * (2 * P) * m * k + rootBits * P * k by grind, pw_add]
      grind
    have o := hO k hkh
    rw [show b * (2 * h) + h + k = b * (2 * h) + k + h by omega] at o
    have s1 := same_add limbs _ _ _ _ (hE k hkh)
      (same_trans _ _ _ _ (same_mul_right limbs _ _ _ o) (same_mul limbs _ _ _ (same_shift limbs k (rootBits * P))))
    refine same_trans _ _ _ _ u1 (same_trans _ _ _ _ s1 (same_of_eq' limbs _ _ ?_))
    rw [sp, eA, eB, show k * (rootBits * P) = rootBits * P * k by grind, Int.mul_comm]
  · obtain ⟨k', rfl⟩ : ∃ k', k = h + k' := ⟨k - h, by omega⟩
    obtain ⟨_, u2⟩ := B3 b hb k' (by omega)
    rw [show b * (2 * h) + (h + k') = b * (2 * h) + k' + h by omega]
    have sp := total_split (fun m => x (s + m * P) * pw (rootBits * P * m * (h + k'))) h
    have eA : Same limbs (total (fun m => x (s + 2 * m * P) * pw (rootBits * P * (2 * m) * (h + k'))) h)
        (total (fun m => x (s + m * (2 * P)) * pw (rootBits * (2 * P) * m * k')) h) := by
      apply same_total
      intro m _
      have ex : rootBits * P * (2 * m) * (h + k') =
          2 * (32 * limbs) * (m * (2 * q + 1)) + rootBits * (2 * P) * m * k' := by
        calc rootBits * P * (2 * m) * (h + k') = 2 * m * (rootBits * (P * h)) + rootBits * (2 * P) * m * k' := by
              grind
          _ = 2 * m * (2 * (32 * limbs) * q + 32 * limbs) + rootBits * (2 * P) * m * k' := by rw [hq']
          _ = 2 * (32 * limbs) * (m * (2 * q + 1)) + rootBits * (2 * P) * m * k' := by grind
      rw [ex, show 2 * m * P = m * (2 * P) by grind]
      exact same_mul limbs _ _ _ (same_pw_cycle limbs _ _)
    have eB : Same limbs (total (fun m => x (s + (2 * m + 1) * P) * pw (rootBits * P * (2 * m + 1) * (h + k'))) h)
        (-pw (rootBits * P * k') * total (fun m => x (s + P + m * (2 * P)) * pw (rootBits * (2 * P) * m * k')) h) := by
      rw [← total_mul]
      apply same_total
      intro m _
      have ex : rootBits * P * (2 * m + 1) * (h + k') =
          2 * (32 * limbs) * (q * (2 * m + 1) + m) +
            (32 * limbs + (rootBits * (2 * P) * m * k' + rootBits * P * k')) := by
        calc rootBits * P * (2 * m + 1) * (h + k') =
              (2 * m + 1) * (rootBits * (P * h)) + (rootBits * (2 * P) * m * k' + rootBits * P * k') := by grind
          _ = (2 * m + 1) * (2 * (32 * limbs) * q + 32 * limbs) +
              (rootBits * (2 * P) * m * k' + rootBits * P * k') := by rw [hq']
          _ = 2 * (32 * limbs) * (q * (2 * m + 1) + m) +
              (32 * limbs + (rootBits * (2 * P) * m * k' + rootBits * P * k')) := by grind
      rw [ex, show s + (2 * m + 1) * P = s + P + m * (2 * P) by grind]
      have c := same_trans _ _ _ _
        (same_pw_cycle limbs (32 * limbs + (rootBits * (2 * P) * m * k' + rootBits * P * k')) (q * (2 * m + 1) + m))
        (same_pw_half limbs (rootBits * (2 * P) * m * k' + rootBits * P * k'))
      refine same_trans _ _ _ _ (same_mul limbs _ _ _ c) (same_of_eq' limbs _ _ ?_)
      rw [pw_add]
      grind
    have o := hO k' (by omega)
    rw [show b * (2 * h) + h + k' = b * (2 * h) + k' + h by omega] at o
    have s1 := same_sub limbs _ _ _ _ (hE k' (by omega))
      (same_trans _ _ _ _ (same_mul_right limbs _ _ _ o) (same_mul limbs _ _ _ (same_shift limbs k' (rootBits * P))))
    refine same_trans _ _ _ _ u2 (same_trans _ _ _ _ s1 ?_)
    rw [sp]
    apply same_symm
    refine same_trans _ _ _ _ (same_add limbs _ _ _ _ eA eB) (same_of_eq' limbs _ _ ?_)
    rw [show k' * (rootBits * P) = rootBits * P * k' by grind]
    grind

/-- Each stage up to `depth` keeps the elements in the ring and gives the transforms of its blocks. -/
theorem stages_spec (limbs rootBits depth q : Nat) (hl : 1 ≤ limbs)
    (hq : rootBits * 2 ^ (depth - 1) = 2 * (32 * limbs) * q + 32 * limbs) (xs : Nat → List (BitVec 32))
    (hx : ∀ i, InRing limbs (xs i)) :
    ∀ t, t ≤ depth →
      (∀ i, InRing limbs (stages limbs rootBits (2 ^ depth) (reorder depth xs (2 ^ depth)) t i)) ∧
      Spectrum limbs rootBits depth (num xs) (stages limbs rootBits (2 ^ depth) (reorder depth xs (2 ^ depth)) t) t
  | 0, _ => ⟨reorder_keeps _ depth xs hx _, fun c k _ hcl hk => by
      have k0 : k = 0 := by simp at hk; omega
      subst k0
      simp only [stages, Nat.pow_zero, Nat.sub_zero, Nat.mul_zero, Nat.add_zero, total_one, Nat.zero_mul]
      unfold num
      rw [reorder_all depth xs c hcl]
      have : pw 0 = 1 := rfl
      rw [this, Int.mul_one]
      exact same_refl _ _⟩
  | t + 1, ht => by
    obtain ⟨a, b⟩ := stages_spec limbs rootBits depth q hl hq xs hx t (by omega)
    simp only [stages]
    exact stage_step limbs rootBits depth t q hl (by omega) hq (num xs) _ a b

/-- `fermat_fourier` keeps the elements in the ring. Element `k` is the sum over `m` of element `m` times
`2 ^ (rootBits * m * k)`, where `2 ^ (rootBits * 2 ^ (depth - 1))` is -1. -/
theorem fourier_spec (limbs rootBits depth q : Nat) (hl : 1 ≤ limbs)
    (hq : rootBits * 2 ^ (depth - 1) = 2 * (32 * limbs) * q + 32 * limbs) (xs : Nat → List (BitVec 32))
    (hx : ∀ i, InRing limbs (xs i)) :
    (∀ i, InRing limbs (fourier limbs rootBits depth xs i)) ∧
      ∀ k, k < 2 ^ depth → Same limbs (num (fourier limbs rootBits depth xs) k)
        (total (fun m => num xs m * pw (rootBits * m * k)) (2 ^ depth)) := by
  obtain ⟨a, b⟩ := stages_spec limbs rootBits depth q hl hq xs hx depth (Nat.le_refl _)
  refine ⟨a, fun k hk => ?_⟩
  have s := b 0 k (Nat.zero_mod _) (Nat.two_pow_pos _) hk
  simp only [Nat.sub_self, Nat.pow_zero, Nat.mul_one, rev_zero, Nat.zero_add] at s
  exact s

end ExactTypes.Fourier
