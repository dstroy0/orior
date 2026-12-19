/-!
# kcr's range coder: the decoder gives back each decision of the encoder

`kcr_core.h` holds the range coder that the host and the device both compile. This file models it on exact integers,
field by field: `kcr_code`, `kcr_range_shift`, `kcr_range_put` with its lead byte, `kcr_range_opened`,
`kcr_range_close`, and `kcr_range_finish`'s drop of the zero bytes at the end.

The encoder keeps a 33-bit window `low`, a 32-bit `range`, a cached byte, and a run of 0xFF bytes after it. A carry
out of the window adds 1 to the cached byte and turns the run to 0x00. The proof follows three layers.

1. The bytes: `shift_core`. Each shift emits the digits of one number. That number joins the bytes, the cache,
   its run and the window. A carry never meets a cache of 0xFF. The bound `under` keeps the interval below the next
   carry into a byte already written.
2. The numbers: `contain`. The final number lies in every interval that the encoder passed through, one shift at a
   time. Each decision narrows the interval, and each shift scales it by 256.
3. The decoder: `run_match`. The decoder's code is the final number's prefix less the encoder's `low`, at each step.
   So each decision reads back as the encoder took it.

The chance of a 0 at each decision comes from `zs`, any function of the decisions before it within 32 to 65,504.
kcr's models are such functions. `kcr_prob_zero` and `kcr_zero_of` clamp to that span, and `kcr_bit_even` takes
32,768. The models start from fixed values and learn from the decisions alone, and so the decoder's models follow the
encoder's.

`decode_encode` is the theorem: the decoder gives back every list of decisions. The words of the C never wrap on
the way: `bound_fits`, `window`, and the code below the range.
-/

namespace NoiseCatalog.Range

/-! ## Numbers of byte lists -/

/-- A list of bytes read as one number, the first byte the most significant. -/
def num (l : List Nat) : Nat := l.foldl (fun a d => a * 256 + d) 0

theorem num_snoc (l : List Nat) (d : Nat) : num (l ++ [d]) = num l * 256 + d := by
  unfold num
  rw [List.foldl_append]
  rfl

/-- `x` with `n` bytes of `d` after it. -/
def ext (x : Nat) : Nat → Nat → Nat
  | 0, _ => x
  | n + 1, d => ext x n d * 256 + d

theorem ext_zero (x d : Nat) : ext x 0 d = x := rfl

theorem ext_succ (x n d : Nat) : ext x (n + 1) d = ext x n d * 256 + d := rfl

theorem num_rep (l : List Nat) (n d : Nat) : num (l ++ List.replicate n d) = ext (num l) n d := by
  induction n with
  | zero => simp [ext]
  | succ n ih =>
    rw [List.replicate_succ', ← List.append_assoc, num_snoc, ih]
    rfl

theorem num_cons_rep (l : List Nat) (a n d : Nat) :
    num (l ++ a :: List.replicate n d) = ext (num l * 256 + a) n d := by
  rw [show l ++ a :: List.replicate n d = (l ++ [a]) ++ List.replicate n d by simp, num_rep, num_snoc]

theorem ext_front (x n d : Nat) : ext x (n + 1) d = ext (x * 256 + d) n d := by
  induction n with
  | zero => rfl
  | succ n ih =>
    show ext x (n + 1) d * 256 + d = ext (x * 256 + d) n d * 256 + d
    rw [ih]

theorem ext_inc (x n : Nat) : ext (x + 1) n 0 = ext x n 255 + 1 := by
  induction n with
  | zero => rfl
  | succ n ih =>
    show ext (x + 1) n 0 * 256 + 0 = (ext x n 255 * 256 + 255) + 1
    rw [ih]
    omega

theorem ext_mono (x y n d : Nat) (h : x ≤ y) : ext x n d ≤ ext y n d := by
  induction n with
  | zero => exact h
  | succ n ih =>
    show ext x n d * 256 + d ≤ ext y n d * 256 + d
    omega

/-- The byte at `i`, or 0 past the end: `kcr_range_take` past the capacity. -/
def dig : List Nat → Nat → Nat
  | [], _ => 0
  | a :: _, 0 => a
  | _ :: t, i + 1 => dig t i

theorem dig_lt (l : List Nat) (i : Nat) (h : ∀ d ∈ l, d < 256) : dig l i < 256 := by
  induction l generalizing i with
  | nil => simp [dig]
  | cons a t ih =>
    cases i with
    | zero => exact h a (by simp)
    | succ i => exact ih i (fun d hd => h d (by simp [hd]))

theorem take_dig (l : List Nat) (m : Nat) (h : m < l.length) : l.take (m + 1) = l.take m ++ [dig l m] := by
  induction l generalizing m with
  | nil => simp at h
  | cons a t ih =>
    cases m with
    | zero => rfl
    | succ k =>
      simp only [List.take_succ_cons, dig, List.cons_append]
      rw [ih k (by simp at h; omega)]

/-- The first `m` bytes of `F` as one number, with 0 past the end. -/
def numPre (F : List Nat) : Nat → Nat
  | 0 => 0
  | m + 1 => numPre F m * 256 + dig F m

theorem numPre_take (F : List Nat) (m : Nat) (h : m ≤ F.length) : numPre F m = num (F.take m) := by
  induction m with
  | zero => rfl
  | succ m ih =>
    rw [take_dig F m (by omega), num_snoc, ← ih (by omega)]
    rfl

theorem numPre_length (F : List Nat) : numPre F F.length = num F := by
  rw [numPre_take F _ (Nat.le_refl _), List.take_length]

/-! ## The encoder -/

/-- `KcrRange` in the encode role. `out` holds every byte that `kcr_range_put` received, the lead byte first. -/
structure Enc where
  low : Nat
  range : Nat
  cache : Nat
  size : Nat
  out : List Nat

/-- `kcr_range_opened` in the encode role. -/
def start : Enc := ⟨0, 0xFFFFFFFF, 0, 1, []⟩

/-- `kcr_range_shift`. Where the window lies below 0xFF000000 or carries, the cache and its run go out. Each takes
the carry and a cast to a byte, and the window's top byte becomes the cache. Otherwise the run grows by one 0xFF. The
window then moves up a byte, in 32 bits. -/
def shift (e : Enc) : Enc :=
  if e.low % 2 ^ 32 < 0xFF000000 ∨ e.low / 2 ^ 32 ≠ 0 then
    { e with
      out := e.out ++ ((e.cache + e.low / 2 ^ 32 % 256) % 256 ::
        List.replicate (e.size - 1) ((255 + e.low / 2 ^ 32 % 256) % 256))
      cache := e.low % 2 ^ 32 / 2 ^ 24 % 256
      size := 1
      low := e.low % 2 ^ 32 * 256 % 2 ^ 32 }
  else { e with size := e.size + 1, low := e.low % 2 ^ 32 * 256 % 2 ^ 32 }

theorem shift_range (e : Enc) : (shift e).range = e.range := by
  unfold shift
  split <;> rfl

/-- The number that the encoder holds: its bytes, the cache, the run of 0xFF, and the window. -/
def val (e : Enc) : Nat := ext (num e.out * 256 + e.cache) (e.size - 1) 255 * 2 ^ 32 + e.low

/-- The first number where a carry would reach the bytes already written. -/
def roof (e : Enc) : Nat := (ext (num e.out) e.size 255 + 1) * 2 ^ 32

/-- The shifts so far: one byte each, the lead byte's included. -/
def scale (e : Enc) : Nat := e.out.length + e.size - 1

/-- The invariant of the encoder over an interval of width `r` from `val e`. -/
structure Inv (e : Enc) (r : Nat) : Prop where
  size_pos : 1 ≤ e.size
  cache_lt : e.cache < 256
  digits : ∀ d ∈ e.out, d < 256
  window : e.low + r ≤ 2 ^ 33
  under : val e + r ≤ roof e
  width : 1 ≤ r

/-- A shift that grows the run of 0xFF keeps the bound below the next carry. The window is in its top 2^24, and the
bound scales by 256. Each `omega` below sees a sum where the large terms cancel. -/
theorem shift_run_bound (A X low r : Nat) (hlo : 0xFF000000 ≤ low) (hhi : low < 2 ^ 32)
    (hu : A * 2 ^ 32 + low + r ≤ (X * 256 + 255 + 1) * 2 ^ 32) :
    (A * 256 + 255) * 2 ^ 32 + low % 2 ^ 32 * 256 % 2 ^ 32 + 256 * r ≤ ((X * 256 + 255) * 256 + 255 + 1) * 2 ^ 32 := by
  have hscaled := Nat.mul_le_mul_left 256 hu
  have hleft : (A * 256 + 255) * 2 ^ 32 + low % 2 ^ 32 * 256 % 2 ^ 32 + 256 * r = 256 * (A * 2 ^ 32 + low + r) := by
    clear hu hscaled; omega
  have hright : 256 * ((X * 256 + 255 + 1) * 2 ^ 32) = ((X * 256 + 255) * 256 + 255 + 1) * 2 ^ 32 := by
    clear hu hscaled hleft; omega
  rw [hleft, ← hright]
  exact hscaled

/-- One shift keeps the bytes and the number. A carry never meets a cache of 0xFF, the number scales by 256, and
the bound below the next carry scales with it. -/
theorem shift_core (e : Enc) (r : Nat) (h : Inv e r)
    (hfit : e.low < 2 ^ 32 → e.low % 2 ^ 32 < 0xFF000000 → e.low + r ≤ 2 ^ 32) :
    1 ≤ (shift e).size ∧ (shift e).cache < 256 ∧ (∀ d ∈ (shift e).out, d < 256) ∧
      val (shift e) = 256 * val e ∧ val (shift e) + 256 * r ≤ roof (shift e) ∧
      scale (shift e) = scale e + 1 ∧ (shift e).low = e.low % 2 ^ 24 * 256 := by
  obtain ⟨low, range, cache, size, out⟩ := e
  obtain ⟨hs, hc, hd, hw, hu, hr⟩ := h
  simp only at hs hc hd hw hu hr hfit
  obtain ⟨n, rfl⟩ : ∃ n, size = n + 1 := ⟨size - 1, by omega⟩
  have hfront := ext_front (num out) n 255
  simp only [val, roof, Nat.add_sub_cancel] at hu
  unfold shift
  split
  · rename_i hcond
    simp only at hcond
    have hcarry : low / 2 ^ 32 = 1 → cache < 255 := by
      intro h1
      apply Classical.byContradiction
      intro hn
      have hle := ext_mono (num out * 256 + 255) (num out * 256 + cache) n 255 (by clear hu; omega)
      omega
    rcases (by omega : low / 2 ^ 32 = 0 ∨ low / 2 ^ 32 = 1) with h0 | h1
    · have e1 : (cache + low / 2 ^ 32 % 256) % 256 = cache := by rw [h0]; omega
      have e2 : (255 + low / 2 ^ 32 % 256) % 256 = 255 := by rw [h0]
      simp only [e1, e2, val, roof, scale, num_cons_rep, Nat.sub_self, ext_zero, ext_succ, List.length_append,
        List.length_cons, List.length_replicate]
      refine ⟨Nat.le_refl _, by omega, ?_, by omega, ?_, by omega, by omega⟩
      · intro d hd'
        simp only [List.mem_append, List.mem_cons, List.mem_replicate] at hd'
        rcases hd' with hd' | hd' | ⟨_, hd'⟩
        · exact hd d hd'
        · omega
        · omega
      · have := hfit (by omega) (by omega)
        clear hu hfront hcarry hfit hcond; omega
    · have e1 : (cache + low / 2 ^ 32 % 256) % 256 = cache + 1 := by rw [h1]; have := hcarry h1; omega
      have e2 : (255 + low / 2 ^ 32 % 256) % 256 = 0 := by rw [h1]
      have hinc := ext_inc (num out * 256 + cache) n
      simp only [e1, e2, val, roof, scale, num_cons_rep, Nat.sub_self, ext_zero, ext_succ, List.length_append,
        List.length_cons, List.length_replicate, ← Nat.add_assoc, Nat.add_sub_cancel, hinc]
      refine ⟨Nat.le_refl _, by omega, ?_, by omega,
        by clear hu hfront hcarry hfit hcond hinc e1 e2; omega, trivial, by omega⟩
      intro d hd'
      simp only [List.mem_append, List.mem_cons, List.mem_replicate] at hd'
      rcases hd' with hd' | hd' | ⟨_, hd'⟩
      · exact hd d hd'
      · have := hcarry h1
        omega
      · omega
  · rename_i hcond
    simp only [not_or] at hcond
    simp only [val, roof, scale, Nat.add_sub_cancel, ext_succ]
    refine ⟨by omega, hc, hd, by clear hu hfront hfit; omega,
      shift_run_bound _ _ _ _ (by omega) (by omega) hu, by omega, by clear hu hfront hfit; omega⟩

/-- A shift over an interval no wider than 2^24 keeps the invariant at 256 times the width. -/
theorem shift_step (e : Enc) (r : Nat) (h : Inv e r) (hr : r ≤ 2 ^ 24) :
    Inv (shift e) (256 * r) ∧ val (shift e) = 256 * val e ∧ scale (shift e) = scale e + 1 ∧
      (shift e).low = e.low % 2 ^ 24 * 256 := by
  have hc := shift_core e r h (fun _ h2 => by omega)
  obtain ⟨h1, h2, h3, h4, h5, h6, h7⟩ := hc
  exact ⟨⟨h1, h2, h3, by omega, h5, by have := h.width; omega⟩, h4, h6, h7⟩

/-! ## One decision -/

/-- `kcr_code`'s split: `(range >> 16) * zero`. -/
def bound (range z : Nat) : Nat := range / 65536 * z

/-- At a range from 2^24 up to 2^32 and a chance from 32 to 65,504, both parts of the split hold 2^13 at least. The
product fits in 32 bits, as the C computes it. -/
theorem bound_fits (range z : Nat) (hr : 2 ^ 24 ≤ range) (hz : 32 ≤ z ∧ z ≤ 65504) :
    2 ^ 13 ≤ bound range z ∧ bound range z + 2 ^ 13 ≤ range := by
  unfold bound
  have hq : 256 ≤ range / 65536 := by omega
  have h1 : range / 65536 * 32 ≤ range / 65536 * z := Nat.mul_le_mul_left _ hz.1
  have h2 : range / 65536 * z ≤ range / 65536 * 65504 := Nat.mul_le_mul_left _ hz.2
  have h3 : 65536 * (range / 65536) ≤ range := Nat.mul_div_le range 65536
  omega

/-- `kcr_code` in the encode role, before the normalization: a 0 keeps the lower part, a 1 the upper. -/
def codeE (e : Enc) (z : Nat) (bit : Bool) : Enc :=
  if bit then { e with low := e.low + bound e.range z, range := e.range - bound e.range z }
  else { e with range := bound e.range z }

/-- One turn of the normalization: `range <<= 8` in 32 bits, then `kcr_range_shift`. -/
def grow (e : Enc) : Enc := shift { e with range := e.range * 256 % 2 ^ 32 }

/-- `while (range < KCR_TOP)`, with fuel. `normE_top` shows two turns end it. -/
def normE : Nat → Enc → Enc
  | 0, e => e
  | f + 1, e => if e.range < 2 ^ 24 then normE f (grow e) else e

/-- One decision of the encoder. -/
def bitE (e : Enc) (z : Nat) (bit : Bool) : Enc := normE 2 (codeE e z bit)

/-- The encoder between decisions: the invariant at its own range, and a range from 2^24 up to 2^32. -/
def Live (e : Enc) : Prop := Inv e e.range ∧ 2 ^ 24 ≤ e.range ∧ e.range < 2 ^ 32

theorem codeE_val (e : Enc) (z : Nat) (bit : Bool) :
    val (codeE e z bit) = val e + (if bit then bound e.range z else 0) ∧
      (codeE e z bit).range = (if bit then e.range - bound e.range z else bound e.range z) ∧
      roof (codeE e z bit) = roof e ∧ scale (codeE e z bit) = scale e ∧
      (codeE e z bit).low = e.low + (if bit then bound e.range z else 0) := by
  unfold codeE
  cases bit <;> simp [val, roof, scale] <;> omega

theorem codeE_inv (e : Enc) (z : Nat) (bit : Bool) (h : Live e) (hz : 32 ≤ z ∧ z ≤ 65504) :
    Inv (codeE e z bit) (codeE e z bit).range ∧ 2 ^ 13 ≤ (codeE e z bit).range ∧
      (codeE e z bit).range < 2 ^ 32 := by
  obtain ⟨hi, hr1, hr2⟩ := h
  obtain ⟨hv, hrng, hu, hs, hl⟩ := codeE_val e z bit
  have hb := bound_fits e.range z hr1 hz
  have hfields : (codeE e z bit).size = e.size ∧ (codeE e z bit).cache = e.cache ∧
      (codeE e z bit).out = e.out := by
    unfold codeE
    cases bit <;> simp
  obtain ⟨hsz, hca, hout⟩ := hfields
  have hw := hi.window
  have hun := hi.under
  refine ⟨⟨by rw [hsz]; exact hi.size_pos, by rw [hca]; exact hi.cache_lt, by rw [hout]; exact hi.digits, ?_, ?_,
    ?_⟩, ?_, ?_⟩ <;> cases bit <;> simp only [Bool.false_eq_true, ↓reduceIte] at hv hrng hl ⊢ <;> omega

theorem grow_inv (e : Enc) (h : Inv e e.range) (hr : e.range < 2 ^ 24) :
    Inv (grow e) (grow e).range ∧ (grow e).range = 256 * e.range ∧ val (grow e) = 256 * val e ∧
      scale (grow e) = scale e + 1 := by
  have h' : Inv { e with range := e.range * 256 % 2 ^ 32 } e.range := ⟨h.1, h.2, h.3, h.4, h.5, h.6⟩
  obtain ⟨hi, hv, hs, _⟩ := shift_step _ _ h' (by omega)
  have hrange : (grow e).range = 256 * e.range := by
    unfold grow
    rw [shift_range]
    simp only
    omega
  refine ⟨?_, hrange, hv, hs⟩
  rw [hrange]
  exact hi

theorem normE_inv (f : Nat) (e : Enc) (h : Inv e e.range) (hr : 1 ≤ e.range ∧ e.range < 2 ^ 32) :
    Inv (normE f e) (normE f e).range ∧ 1 ≤ (normE f e).range ∧ (normE f e).range < 2 ^ 32 := by
  induction f generalizing e with
  | zero => exact ⟨h, hr⟩
  | succ f ih =>
    unfold normE
    split
    · rename_i hlt
      obtain ⟨hi, hrange, _, _⟩ := grow_inv e h hlt
      exact ih (grow e) hi (by omega)
    · exact ⟨h, hr⟩

/-- From a range of 2^13 or more, two turns of the normalization reach 2^24. The C's loop stops there too. -/
theorem normE_top (e : Enc) (hr : 2 ^ 13 ≤ e.range) (hr' : e.range < 2 ^ 32) : 2 ^ 24 ≤ (normE 2 e).range := by
  have hg : ∀ x : Enc, (grow x).range = x.range * 256 % 2 ^ 32 := by
    intro x
    unfold grow
    rw [shift_range]
  unfold normE
  split
  · unfold normE
    split
    · unfold normE
      rename_i h1 h2
      rw [hg] at h2
      rw [hg, hg]
      omega
    · omega
  · omega

theorem bitE_live (e : Enc) (z : Nat) (bit : Bool) (h : Live e) (hz : 32 ≤ z ∧ z ≤ 65504) :
    Live (bitE e z bit) := by
  obtain ⟨hi, hr1, hr2⟩ := codeE_inv e z bit h hz
  obtain ⟨hn, _, hn2⟩ := normE_inv 2 _ hi ⟨by omega, hr2⟩
  exact ⟨hn, normE_top _ hr1 hr2, hn2⟩

/-! ## The end of the encode -/

/-- `(x + mask) & ~mask` in 64 bits: `x` rounded up to a multiple of `2^z`. -/
def roundUp (x z : Nat) : Nat := (x + (2 ^ z - 1)) / 2 ^ z * 2 ^ z

theorem roundUp_ge (x z : Nat) : x ≤ roundUp x z := by
  unfold roundUp
  have hp : 0 < 2 ^ z := Nat.two_pow_pos z
  have hdm := Nat.div_add_mod (x + (2 ^ z - 1)) (2 ^ z)
  have hm := Nat.mod_lt (x + (2 ^ z - 1)) hp
  rw [Nat.mul_comm] at hdm
  omega

/-- `kcr_range_close`'s choice: from 32 zero bits down, the first value rounded up that stays at or below `last`. -/
def closeLow (low last : Nat) : Nat → Nat
  | 0 => low
  | z + 1 => if roundUp low (z + 1) ≤ last then roundUp low (z + 1) else closeLow low last z

theorem closeLow_in (low last n : Nat) (h : low ≤ last) : low ≤ closeLow low last n ∧ closeLow low last n ≤ last := by
  induction n with
  | zero => exact ⟨Nat.le_refl _, h⟩
  | succ n ih =>
    unfold closeLow
    split
    · exact ⟨roundUp_ge _ _, by assumption⟩
    · exact ih

/-- `kcr_range_close`: the chosen value in the window, then five shifts. -/
def finish (e : Enc) : Enc :=
  shift (shift (shift (shift (shift { e with low := closeLow e.low (e.low + e.range - 1) 32 }))))

theorem shift_zero (e : Enc) (h : e.low = 0) : (shift e).size = 1 ∧ (shift e).cache = 0 ∧ (shift e).low = 0 := by
  unfold shift
  simp [h]

/-- The end of the encode writes the bytes of one number in the encoder's last interval. Its bytes count the shifts
and five more. -/
theorem finish_num (e : Enc) (h : Live e) :
    (∀ d ∈ (finish e).out, d < 256) ∧ (finish e).out.length = scale e + 5 ∧
      val e ≤ num (finish e).out ∧ num (finish e).out < val e + e.range := by
  obtain ⟨hi, hr1, hr2⟩ := h
  have hv := closeLow_in e.low (e.low + e.range - 1) 32 (by omega)
  generalize hchosen : closeLow e.low (e.low + e.range - 1) 32 = chosen at hv
  have hfin : finish e = shift (shift (shift (shift (shift { e with low := chosen })))) := by
    unfold finish
    rw [hchosen]
  rw [hfin]
  have hw := hi.window
  have hu := hi.under
  have hlow : e.low ≤ val e := by
    simp only [val]
    omega
  have hval1 : val { e with low := chosen } = val e - e.low + chosen := by
    simp only [val]
    omega
  have hroof1 : roof { e with low := chosen } = roof e := by simp only [roof]
  have hscale1 : scale { e with low := chosen } = scale e := by simp only [scale]
  have hi1 : Inv { e with low := chosen } 1 :=
    ⟨hi.1, hi.2, hi.3, by simp only; omega, by rw [hroof1, hval1]; omega, Nat.le_refl _⟩
  generalize ({ e with low := chosen } : Enc) = e1 at hval1 hroof1 hscale1 hi1 ⊢
  obtain ⟨hi2, hv2, hs2, hl2⟩ := shift_step e1 1 hi1 (by omega)
  generalize shift e1 = e2 at hi2 hv2 hs2 hl2 ⊢
  obtain ⟨hi3, hv3, hs3, hl3⟩ := shift_step e2 _ hi2 (by omega)
  generalize shift e2 = e3 at hi3 hv3 hs3 hl3 ⊢
  obtain ⟨hi4, hv4, hs4, hl4⟩ := shift_step e3 _ hi3 (by omega)
  generalize shift e3 = e4 at hi4 hv4 hs4 hl4 ⊢
  obtain ⟨hi5, hv5, hs5, hl5⟩ := shift_step e4 _ hi4 (by omega)
  generalize shift e4 = e5 at hi5 hv5 hs5 hl5 ⊢
  have hz5 : e5.low = 0 := by
    rw [hl5, hl4, hl3, hl2]
    omega
  obtain ⟨_, _, hd6, hv6, _, hs6, _⟩ := shift_core e5 _ hi5 (fun _ _ => by omega)
  obtain ⟨hsz6, hc6, hl6⟩ := shift_zero e5 hz5
  generalize shift e5 = e6 at hd6 hv6 hs6 hsz6 hc6 hl6 ⊢
  have hv6' : val e6 = num e6.out * 256 * 2 ^ 32 := by
    simp only [val, hsz6, hc6, hl6, Nat.sub_self, ext_zero]
    omega
  have hs6' : scale e6 = e6.out.length := by
    simp only [scale, hsz6]
    omega
  clear hi hi1 hi2 hi3 hi4 hi5 hu hw hroof1 hl2 hl3 hl4 hl5 hl6 hfin hchosen
  refine ⟨hd6, by omega, by omega, by omega⟩

/-! ## The runs -/

/-- The encoder over a list of decisions. The chance of each is `zs` of the decisions before it. -/
def encodeRun (zs : List Bool → Nat) : List Bool → List Bool → Enc → Enc
  | _, [], e => e
  | past, bit :: rest, e => encodeRun zs (past ++ [bit]) rest (bitE e (zs past) bit)

theorem run_live (zs : List Bool → Nat) (hz : ∀ p, 32 ≤ zs p ∧ zs p ≤ 65504) :
    ∀ (bits past : List Bool) (e : Enc), Live e → Live (encodeRun zs past bits e) := by
  intro bits
  induction bits with
  | nil => intro _ _ h; exact h
  | cons bit rest ih => intro past e h; exact ih _ _ (bitE_live e _ bit h (hz past))

/-! ## The final number lies in each interval -/

/-- The prefix of the final bytes at the encoder's scale lies in its interval. -/
def Within (F : List Nat) (e : Enc) (r : Nat) : Prop :=
  val e ≤ numPre F (scale e + 5) ∧ numPre F (scale e + 5) < val e + r

theorem numPre_next (F : List Nat) (k : Nat) : numPre F (k + 1 + 5) = numPre F (k + 5) * 256 + dig F (k + 5) := by
  rw [show k + 1 + 5 = (k + 5) + 1 by omega]
  rfl

theorem pull_grow (F : List Nat) (hF : ∀ d ∈ F, d < 256) (e : Enc) (h : Inv e e.range) (hr : e.range < 2 ^ 24)
    (hw : Within F (grow e) (grow e).range) : Within F e e.range := by
  obtain ⟨_, hrange, hv, hs⟩ := grow_inv e h hr
  unfold Within at hw ⊢
  rw [hrange, hv, hs, numPre_next] at hw
  have := dig_lt F (scale e + 5) hF
  omega

theorem pull_norm (F : List Nat) (hF : ∀ d ∈ F, d < 256) (f : Nat) (e : Enc) (h : Inv e e.range)
    (hr : 1 ≤ e.range ∧ e.range < 2 ^ 32) (hw : Within F (normE f e) (normE f e).range) : Within F e e.range := by
  induction f generalizing e with
  | zero => exact hw
  | succ f ih =>
    unfold normE at hw
    split at hw
    · rename_i hlt
      obtain ⟨hi, hrange, _, _⟩ := grow_inv e h hlt
      exact pull_grow F hF e h hlt (ih (grow e) hi (by omega) hw)
    · exact hw

theorem pull_code (F : List Nat) (e : Enc) (z : Nat) (bit : Bool) (h : Live e) (hz : 32 ≤ z ∧ z ≤ 65504)
    (hw : Within F (codeE e z bit) (codeE e z bit).range) : Within F e e.range := by
  obtain ⟨hv, hrng, _, hs, _⟩ := codeE_val e z bit
  have hb := bound_fits e.range z h.2.1 hz
  unfold Within at hw ⊢
  rw [hs] at hw
  cases bit <;> simp only [Bool.false_eq_true, ↓reduceIte] at hv hrng <;> omega

/-- The final number lies in each interval of the run. `finish_num` gives the last one. Each one before it follows
from one decision and its shifts. -/
theorem contain (zs : List Bool → Nat) (hz : ∀ p, 32 ≤ zs p ∧ zs p ≤ 65504) :
    ∀ (bits past : List Bool) (e : Enc), Live e →
      Within (finish (encodeRun zs past bits e)).out e e.range := by
  intro bits
  induction bits with
  | nil =>
    intro past e h
    obtain ⟨_, hlen, h1, h2⟩ := finish_num e h
    show Within (finish e).out e e.range
    unfold Within
    rw [← hlen, numPre_length]
    exact ⟨h1, h2⟩
  | cons bit rest ih =>
    intro past e h
    have hF : ∀ d ∈ (finish (encodeRun zs past (bit :: rest) e)).out, d < 256 :=
      (finish_num _ (run_live zs hz _ _ _ h)).1
    have hnext := ih (past ++ [bit]) (bitE e (zs past) bit) (bitE_live e _ bit h (hz past))
    show Within (finish (encodeRun zs (past ++ [bit]) rest (bitE e (zs past) bit))).out e e.range
    obtain ⟨hi1, hr1, hr2⟩ := codeE_inv e (zs past) bit h (hz past)
    have h1 := pull_norm _ hF 2 _ hi1 ⟨by omega, hr2⟩ hnext
    exact pull_code _ e (zs past) bit h (hz past) h1

/-! ## The decoder -/

/-- `KcrRange` in the decode role: the code, the range, and the place of the next byte. -/
structure Dec where
  code : Nat
  range : Nat
  pos : Nat

/-- `(code << 8) | byte` in 32 bits. The byte lies below 256, and the shift leaves the low 8 bits 0. Thus `|` adds. -/
def pull (code byte : Nat) : Nat := code * 256 % 2 ^ 32 + byte

/-- `kcr_range_opened` in the decode role: the first four bytes. -/
def decOpen (s : List Nat) : Dec :=
  ⟨pull (pull (pull (pull 0 (dig s 0)) (dig s 1)) (dig s 2)) (dig s 3), 0xFFFFFFFF, 4⟩

/-- `kcr_code` in the decode role, before the normalization. -/
def codeD (d : Dec) (z : Nat) : Dec × Bool :=
  if d.code < bound d.range z then ({ d with range := bound d.range z }, false)
  else ({ d with code := d.code - bound d.range z, range := d.range - bound d.range z }, true)

/-- One turn of the decoder's normalization. -/
def growD (s : List Nat) (d : Dec) : Dec := ⟨pull d.code (dig s d.pos), d.range * 256 % 2 ^ 32, d.pos + 1⟩

def normD (s : List Nat) : Nat → Dec → Dec
  | 0, d => d
  | f + 1, d => if d.range < 2 ^ 24 then normD s f (growD s d) else d

/-- One decision of the decoder. -/
def bitD (s : List Nat) (d : Dec) (z : Nat) : Dec × Bool := ((normD s 2 (codeD d z).1), (codeD d z).2)

/-- The decoder over `n` decisions. -/
def decodeRun (zs : List Bool → Nat) (s : List Nat) : List Bool → Nat → Dec → List Bool
  | _, 0, _ => []
  | past, n + 1, d => (bitD s d (zs past)).2 :: decodeRun zs s (past ++ [(bitD s d (zs past)).2]) n (bitD s d (zs past)).1

/-- The decoder at the encoder's step holds the same range and reads the next byte at the scale. Its code is the
prefix of the final number less the encoder's number. -/
def Match (F : List Nat) (d : Dec) (e : Enc) : Prop :=
  d.range = e.range ∧ d.pos = scale e + 4 ∧ d.code + val e = numPre F (scale e + 5)

theorem code_match (F : List Nat) (d : Dec) (e : Enc) (z : Nat) (bit : Bool) (_h : Live e)
    (_hz : 32 ≤ z ∧ z ≤ 65504) (hm : Match F d e) (hw : Within F (codeE e z bit) (codeE e z bit).range) :
    (codeD d z).2 = bit ∧ Match F (codeD d z).1 (codeE e z bit) := by
  obtain ⟨hv, hrng, _, hs, _⟩ := codeE_val e z bit
  obtain ⟨hmr, hmp, hmc⟩ := hm
  unfold Within at hw
  rw [hs] at hw
  unfold Match codeD
  rw [hs, hmr]
  cases bit <;> simp only [Bool.false_eq_true, ↓reduceIte] at hv hrng
  · rw [hv] at hw
    rw [hrng] at hw
    have hlt : d.code < bound e.range z := by omega
    simp only [hlt, ↓reduceIte]
    exact ⟨trivial, hrng.symm, hmp, by rw [hv, Nat.add_zero]; exact hmc⟩
  · rw [hv] at hw
    rw [hrng] at hw
    have hge : ¬ d.code < bound e.range z := by omega
    simp only [hge, ↓reduceIte]
    refine ⟨trivial, hrng.symm, hmp, ?_⟩
    rw [hv]
    omega

theorem norm_match (F : List Nat) (hF : ∀ d ∈ F, d < 256) (s : List Nat) (hs : ∀ i, dig s i = dig F (i + 1))
    (f : Nat) (d : Dec) (e : Enc) (h : Inv e e.range) (hr : 1 ≤ e.range ∧ e.range < 2 ^ 32) (hm : Match F d e)
    (hw : Within F (normE f e) (normE f e).range) : Match F (normD s f d) (normE f e) := by
  induction f generalizing d e with
  | zero => exact hm
  | succ f ih =>
    obtain ⟨hmr, hmp, hmc⟩ := hm
    unfold normE at hw ⊢
    unfold normD
    rw [hmr]
    split
    · rename_i hlt
      simp only [hlt, ↓reduceIte] at hw
      obtain ⟨hi, hrange, hv, hsc⟩ := grow_inv e h hlt
      have hr' : 1 ≤ (grow e).range ∧ (grow e).range < 2 ^ 32 := by
        rw [hrange]
        clear hv hmc hw hs ih hmp hmr
        omega
      have hwe := pull_grow F hF e h hlt (pull_norm F hF f (grow e) hi hr' hw)
      unfold Within at hwe
      apply ih (growD s d) (grow e) hi hr' _ hw
      refine ⟨?_, ?_, ?_⟩
      · show d.range * 256 % 2 ^ 32 = (grow e).range
        rw [hmr, hrange]
        omega
      · show d.pos + 1 = scale (grow e) + 4
        rw [hsc, hmp]
      · show pull d.code (dig s d.pos) + val (grow e) = numPre F (scale (grow e) + 5)
        rw [hv, hsc, numPre_next, hmp, hs, pull, show scale e + 4 + 1 = scale e + 5 by omega]
        have := dig_lt F (scale e + 5) hF
        omega
    · exact ⟨hmr, hmp, hmc⟩

/-- The decoder follows the encoder through every decision and gives each back. -/
theorem run_match (zs : List Bool → Nat) (hz : ∀ p, 32 ≤ zs p ∧ zs p ≤ 65504) (s : List Nat) :
    ∀ (bits past : List Bool) (e : Enc) (d : Dec), Live e →
      (∀ i, dig s i = dig (finish (encodeRun zs past bits e)).out (i + 1)) →
      Match (finish (encodeRun zs past bits e)).out d e → decodeRun zs s past bits.length d = bits := by
  intro bits
  induction bits with
  | nil => intro _ _ _ _ _ _; rfl
  | cons bit rest ih =>
    intro past e d h hs hm
    have hF : ∀ x ∈ (finish (encodeRun zs past (bit :: rest) e)).out, x < 256 :=
      (finish_num _ (run_live zs hz _ _ _ h)).1
    have hnext := contain zs hz rest (past ++ [bit]) (bitE e (zs past) bit) (bitE_live e _ bit h (hz past))
    change Within (finish (encodeRun zs past (bit :: rest) e)).out (normE 2 (codeE e (zs past) bit)) _ at hnext
    obtain ⟨hi1, hr1, hr2⟩ := codeE_inv e (zs past) bit h (hz past)
    have hw1 := pull_norm _ hF 2 _ hi1 ⟨by omega, hr2⟩ hnext
    obtain ⟨hbit, hm1⟩ := code_match _ d e (zs past) bit h (hz past) hm hw1
    have hm2 := norm_match _ hF s hs 2 _ _ hi1 ⟨by omega, hr2⟩ hm1 hnext
    show (bitD s d (zs past)).2 :: decodeRun zs s (past ++ [(bitD s d (zs past)).2]) rest.length
        (bitD s d (zs past)).1 = bit :: rest
    have hb : (bitD s d (zs past)).2 = bit := hbit
    rw [hb]
    congr 1
    exact ih (past ++ [bit]) (bitE e (zs past) bit) _ (bitE_live e _ bit h (hz past)) hs hm2

/-! ## The bytes that the coder stores -/

/-- `kcr_range_finish`: the bytes less the zero bytes at the end, which a decode reads as 0 past the end. -/
def dropZeros : List Nat → List Nat
  | [] => []
  | a :: t => if a = 0 ∧ dropZeros t = [] then [] else a :: dropZeros t

theorem dig_dropZeros (l : List Nat) (i : Nat) : dig (dropZeros l) i = dig l i := by
  induction l generalizing i with
  | nil => rfl
  | cons a t ih =>
    unfold dropZeros
    split
    · rename_i hc
      cases i with
      | zero => simp [dig, hc.1]
      | succ i => simp only [dig]; rw [← ih i, hc.2]; rfl
    · cases i with
      | zero => rfl
      | succ i => exact ih i

/-- What `dropZeros` drops is zero bytes alone. -/
theorem dropZeros_split (l : List Nat) : ∃ k, l = dropZeros l ++ List.replicate k 0 := by
  induction l with
  | nil => exact ⟨0, rfl⟩
  | cons a t ih =>
    obtain ⟨k, hk⟩ := ih
    unfold dropZeros
    split
    · rename_i hc
      refine ⟨k + 1, ?_⟩
      rw [hc.1, List.nil_append, List.replicate_succ, List.cons.injEq]
      refine ⟨rfl, ?_⟩
      rw [hk, hc.2, List.nil_append]
    · exact ⟨k, by rw [List.cons_append, ← hk]⟩

/-- The stored bytes: the lead byte that `kcr_range_put` drops, then the zero bytes at the end. -/
def encode (zs : List Bool → Nat) (bits : List Bool) : List Nat :=
  dropZeros (finish (encodeRun zs [] bits start)).out.tail

def decode (zs : List Bool → Nat) (s : List Nat) (n : Nat) : List Bool := decodeRun zs s [] n (decOpen s)

theorem start_live : Live start := by
  refine ⟨⟨by decide, by decide, by simp [start], by decide, ?_, by decide⟩, by decide, by decide⟩
  simp [val, roof, start, ext, num]

theorem dig_tail (l : List Nat) (i : Nat) : dig l.tail i = dig l (i + 1) := by
  cases l <;> rfl

/-- The lead byte is 0: the final number lies below 2^32 at the start's scale. -/
theorem lead_zero (zs : List Bool → Nat) (hz : ∀ p, 32 ≤ zs p ∧ zs p ≤ 65504) (bits : List Bool) :
    dig (finish (encodeRun zs [] bits start)).out 0 = 0 := by
  have hw := contain zs hz bits [] start start_live
  unfold Within at hw
  simp [val, scale, start, numPre, ext, num] at hw ⊢
  omega

/-- **The theorem.** A model gives the chance of a 0 at each decision from the decisions before it, within 32 to
65,504. For every such model, the decoder gives back every list of decisions from the stored bytes. -/
theorem decode_encode (zs : List Bool → Nat) (hz : ∀ p, 32 ≤ zs p ∧ zs p ≤ 65504) (bits : List Bool) :
    decode zs (encode zs bits) bits.length = bits := by
  let F := (finish (encodeRun zs [] bits start)).out
  have hF : ∀ d ∈ F, d < 256 := (finish_num _ (run_live zs hz _ _ _ start_live)).1
  have hs : ∀ i, dig (encode zs bits) i = dig F (i + 1) := by
    intro i
    unfold encode
    rw [dig_dropZeros, dig_tail]
  have hlead : dig F 0 = 0 := lead_zero zs hz bits
  have hm : Match F (decOpen (encode zs bits)) start := by
    refine ⟨rfl, rfl, ?_⟩
    have hval : val start = 0 := by simp [val, start, num, ext]
    have hscale : scale start = 0 := by simp [scale, start]
    have hpre : numPre F 5 = (((dig F 0 * 256 + dig F 1) * 256 + dig F 2) * 256 + dig F 3) * 256 + dig F 4 := by
      simp only [numPre]
      omega
    rw [hval, hscale, Nat.add_zero, Nat.zero_add, hpre]
    show pull (pull (pull (pull 0 (dig (encode zs bits) 0)) (dig (encode zs bits) 1)) (dig (encode zs bits) 2))
      (dig (encode zs bits) 3) = _
    have hs0 : dig (encode zs bits) 0 = dig F 1 := hs 0
    have hs1 : dig (encode zs bits) 1 = dig F 2 := hs 1
    have hs2 : dig (encode zs bits) 2 = dig F 3 := hs 2
    have hs3 : dig (encode zs bits) 3 = dig F 4 := hs 3
    rw [hs0, hs1, hs2, hs3]
    simp only [pull]
    have h1 := dig_lt F 1 hF
    have h2 := dig_lt F 2 hF
    have h3 := dig_lt F 3 hF
    have h4 := dig_lt F 4 hF
    omega
  exact run_match zs hz _ bits [] start _ start_live hs hm

/-! ## The chances of kcr's models -/

/-- `kcr_prob_zero`: the mean of the two estimates, clamped to 32 through 65,504. -/
def probZero (fast slow : Nat) : Nat :=
  let mean := (fast + slow) / 2
  if mean < 32 then 32 else if mean > 65504 then 65504 else mean

theorem probZero_range (fast slow : Nat) : 32 ≤ probZero fast slow ∧ probZero fast slow ≤ 65504 := by
  unfold probZero
  simp only
  split
  · omega
  · split <;> omega

/-- `kcr_zero_of`: the chance of a 0 from the mixer's chance of a 1, in 32 bits, clamped to 32 through 65,504. -/
def zeroOf (one : Int) : Nat :=
  let chance := ((4096 - one).toNat * 16) % 2 ^ 32
  if chance < 32 then 32 else if chance > 65504 then 65504 else chance

theorem zeroOf_range (one : Int) : 32 ≤ zeroOf one ∧ zeroOf one ≤ 65504 := by
  unfold zeroOf
  simp only
  split
  · omega
  · split <;> omega

/-- `kcr_bit_even`: the chance 32,768. -/
theorem even_range : 32 ≤ 32768 ∧ 32768 ≤ 65504 := by decide

end NoiseCatalog.Range
