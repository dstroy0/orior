/-!
# The span copy of a grid

A crossing kernel copies `n` bytes as a grid of `threads` threads. Thread `k` copies the span that starts at
`k * chunk` and holds `min chunk (n - k * chunk)` bytes, with `memor.cpy` of MMgr, and `memor.set` where the crossing
fills. `cpy` is the contract of `memor.cpy`: the bytes of the source span land in the destination span, and every
other byte stays.

The theorems:

- `cpy_zero`. A copy of no bytes changes nothing.
- `cover_value`. The copies of a list of spans run in any order. After them, a byte that some span covers holds its
  source byte, and every other byte stays as it was. The threads of a grid run in no fixed order, and the order thus
  does not matter.
- `cover_whole`. Where `threads * chunk` reaches `n`, the spans of the threads below `threads` cover each byte of the
  copy, and no byte past it.
- `grid_exact`. The copies of the spans of every thread, in any order, equal the copy of the `n` bytes.
- `two_hop`. A copy into a middle memory and then out of it equals the copy from the first source to the last
  destination. A crossing of a movable cell and the growth of a movable cell each go through a temporary cell this
  way (`Crossing.Carry`).
-/

namespace Crossing.Span

/-- The bytes of a memory, by address. -/
abbrev Memory := Nat → Nat

/-- The contract of `memor.cpy`: `count` bytes of `src` at `from_` copied into `dst` at `into`. -/
def cpy (dst src : Memory) (into from_ count : Nat) : Memory :=
  fun a => if into ≤ a ∧ a < into + count then src (from_ + (a - into)) else dst a

theorem cpy_zero (dst src : Memory) (into from_ : Nat) : cpy dst src into from_ 0 = dst := by
  funext a
  simp only [cpy]
  split <;> first | omega | rfl

/-- The bytes of the span of thread `k`. -/
def spanCount (n chunk k : Nat) : Nat := min chunk (n - k * chunk)

/-- 1 where the span of thread `k` covers the byte at `a` of the destination. -/
abbrev covers (into n chunk k a : Nat) : Prop := into + k * chunk ≤ a ∧ a < into + k * chunk + spanCount n chunk k

/-- The copy of the span of thread `k`. -/
def spanCopy (dst src : Memory) (into from_ n chunk k : Nat) : Memory :=
  cpy dst src (into + k * chunk) (from_ + k * chunk) (spanCount n chunk k)

/-- The copies of the spans of a list of threads, in the order of the list. -/
def spansCopied (dst src : Memory) (into from_ n chunk : Nat) : List Nat → Memory
  | [] => dst
  | k :: rest => spanCopy (spansCopied dst src into from_ n chunk rest) src into from_ n chunk k

theorem cover_value (dst src : Memory) (into from_ n chunk a : Nat) (l : List Nat) :
    spansCopied dst src into from_ n chunk l a =
      if ∃ k ∈ l, covers into n chunk k a then src (from_ + (a - into)) else dst a := by
  induction l with
  | nil => simp [spansCopied]
  | cons k rest ih =>
    simp only [spansCopied, spanCopy, cpy]
    rw [ih]
    by_cases hk : covers into n chunk k a
    · have hk' : into + k * chunk ≤ a ∧ a < into + k * chunk + spanCount n chunk k := hk
      have hsum : from_ + k * chunk + (a - (into + k * chunk)) = from_ + (a - into) := by omega
      have hex : ∃ j ∈ k :: rest, covers into n chunk j a := ⟨k, List.mem_cons_self, hk⟩
      simp only [hk', hex, hsum, and_self, ↓reduceIte]
    · have hk' : ¬(into + k * chunk ≤ a ∧ a < into + k * chunk + spanCount n chunk k) := hk
      by_cases hr : ∃ j ∈ rest, covers into n chunk j a
      · have hex : ∃ j ∈ k :: rest, covers into n chunk j a := by
          obtain ⟨j, hj, hc⟩ := hr
          exact ⟨j, List.mem_cons_of_mem _ hj, hc⟩
        simp only [hk', hr, hex, ↓reduceIte]
      · have hnot : ¬∃ j ∈ k :: rest, covers into n chunk j a := by
          intro ⟨j, hj, hc⟩
          rcases List.mem_cons.mp hj with h | h
          · exact hk (h ▸ hc)
          · exact hr ⟨j, h, hc⟩
        simp only [hk', hr, hnot, ↓reduceIte]

theorem cover_whole (into n chunk threads a : Nat) (hchunk : 0 < chunk) (hreach : n ≤ threads * chunk)
    (l : List Nat) (hall : ∀ k, k < threads → k ∈ l) :
    (∃ k ∈ l, covers into n chunk k a) ↔ (into ≤ a ∧ a < into + n) := by
  constructor
  · intro ⟨k, _, hc⟩
    simp only [covers, spanCount] at hc
    omega
  · intro ⟨hlow, hhigh⟩
    have hdiv := Nat.div_add_mod (a - into) chunk
    have hmod := Nat.mod_lt (a - into) hchunk
    have hle : (a - into) / chunk * chunk ≤ a - into := Nat.div_mul_le_self (a - into) chunk
    have hbelow : (a - into) / chunk < threads := by
      apply Nat.lt_of_mul_lt_mul_right (a := chunk)
      omega
    refine ⟨(a - into) / chunk, hall _ hbelow, ?_⟩
    simp only [covers, spanCount]
    have hcomm : chunk * ((a - into) / chunk) = (a - into) / chunk * chunk := Nat.mul_comm _ _
    omega

theorem grid_exact (dst src : Memory) (into from_ n chunk threads : Nat) (hchunk : 0 < chunk)
    (hreach : n ≤ threads * chunk) (l : List Nat) (hall : ∀ k, k < threads → k ∈ l) :
    spansCopied dst src into from_ n chunk l = cpy dst src into from_ n := by
  funext a
  rw [cover_value]
  simp only [cpy]
  have hiff := cover_whole into n chunk threads a hchunk hreach l hall
  by_cases h : into ≤ a ∧ a < into + n
  · have hex := hiff.mpr h
    simp only [h, hex, and_self, ↓reduceIte]
  · have hnot : ¬∃ k ∈ l, covers into n chunk k a := fun hc => h (hiff.mp hc)
    simp only [h, hnot, ↓reduceIte]

theorem two_hop (dst middle src : Memory) (into from_ count : Nat) :
    cpy dst (cpy middle src 0 from_ count) into 0 count = cpy dst src into from_ count := by
  funext a
  simp only [cpy]
  by_cases h : into ≤ a ∧ a < into + count
  · have hin : 0 ≤ 0 + (a - into) ∧ 0 + (a - into) < 0 + count := by omega
    have hsum : from_ + (0 + (a - into) - 0) = from_ + (a - into) := by omega
    simp only [h, hin, hsum, and_self, ↓reduceIte]
  · simp only [h, ↓reduceIte]

end Crossing.Span
