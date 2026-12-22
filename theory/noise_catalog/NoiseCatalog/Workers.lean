import EmbeddedTypes.Integrated
import EmbeddedTypes.TicketRing
import EmbeddedTypes.RC11
import NoiseCatalog.Layout

/-!
# The workers of the coder

`compression_floor_ran` gives the jobs of a round to a ring, and the workers pop them in an order that no run repeats.
This file proves that the order changes no value and no byte. It stands on the concurrency model of embedded_types.
`EmbeddedTypes.Integrated` gives each ticket one grant, and `EmbeddedTypes.RC11` decides the memory order.

1. `crew_order`: jobs that share no cell give one memory in any interleaving of their steps. Such a job writes its own
   cells alone, and it reads no cell of another job.
2. `go_inv` and `done_read`: the ring runs each job one time. Where the grantor reads a place as done, the job of that
   ticket ran to its end.
3. `phases_alike`: a list of runs, with the grantor's own code between them, ends as one thread would end it.
4. `row_own`: the jobs of a round are such jobs. In its own round a row reads one value of another strip, the first
   column of the next strip. The grantor codes it before the run.
5. `floor_alike`: a floor has one code for any count of workers and of merge parts, in any order of the steps.
6. `hand_forbidden` and `chain_forbidden`: under RC11 a job sees each write of the runs before it.
-/

namespace NoiseCatalog.Workers

open EmbeddedTypes.Integrated
open NoiseCatalog.Values NoiseCatalog.Layout

/-! ## Jobs that share no cell -/

/-- A step of job `i` over the cells. It writes the cells of `i` alone. It reads those and the cells of no job. -/
structure Own {C V : Type} (owner : C → Option Nat) (i : Nat) (f : (C → V) → C → V) : Prop where
  keeps : ∀ m c, owner c ≠ some i → f m c = m c
  sees : ∀ m m', (∀ c, owner c = some i ∨ owner c = none → m c = m' c) → ∀ c, owner c = some i → f m c = f m' c

/-- The steps of a schedule: a list of jobs, each entry one step of its job. -/
def run {C V : Type} (f : Nat → (C → V) → C → V) : List Nat → (C → V) → C → V
  | [], m => m
  | i :: l, m => run f l (f i m)

/-- `n` steps of one job. -/
def alone {C V : Type} (f : (C → V) → C → V) : Nat → (C → V) → C → V
  | 0, m => m
  | n + 1, m => alone f n (f m)

theorem run_append {C V : Type} (f : Nat → (C → V) → C → V) (l k : List Nat) :
    ∀ m, run f (l ++ k) m = run f k (run f l m) := by
  induction l with
  | nil => intro m; rfl
  | cons i l ih => intro m; exact ih _

/-- A job in a schedule sees what it sees alone. -/
theorem run_sees {C V : Type} (f : Nat → (C → V) → C → V) (owner : C → Option Nat) (h : ∀ i, Own owner i (f i))
    (i : Nat) (l : List Nat) : ∀ m m', (∀ c, owner c = some i ∨ owner c = none → m c = m' c) →
      ∀ c, owner c = some i ∨ owner c = none → run f l m c = alone (f i) (l.count i) m' c := by
  induction l with
  | nil => intro m m' hm c hc; exact hm c hc
  | cons j l ih =>
    intro m m' hm c hc
    by_cases hj : j = i
    · subst hj
      rw [List.count_cons_self]
      refine ih _ _ ?_ c hc
      intro d hd
      rcases hd with hd | hd
      · exact (h j).sees m m' hm d hd
      · rw [(h j).keeps m d (by rw [hd]; simp), (h j).keeps m' d (by rw [hd]; simp)]
        exact hm d (Or.inr hd)
    · rw [List.count_cons_of_ne hj]
      refine ih _ _ ?_ c hc
      intro d hd
      rw [(h j).keeps m d (by rcases hd with hd | hd <;> rw [hd] <;> simp; exact fun e => hj e.symm)]
      exact hm d hd

/-- **The order changes nothing.** Two schedules that give each job the same count of steps end in one memory. -/
theorem crew_order {C V : Type} (f : Nat → (C → V) → C → V) (owner : C → Option Nat) (h : ∀ i, Own owner i (f i))
    (l k : List Nat) (hc : ∀ i, l.count i = k.count i) (m : C → V) : run f l m = run f k m := by
  funext c
  cases ho : owner c with
  | none =>
    rw [run_sees f owner h 0 l m m (fun _ _ => rfl) c (Or.inr ho),
      run_sees f owner h 0 k m m (fun _ _ => rfl) c (Or.inr ho), hc]
  | some i =>
    rw [run_sees f owner h i l m m (fun _ _ => rfl) c (Or.inl ho),
      run_sees f owner h i k m m (fun _ _ => rfl) c (Or.inl ho), hc]

/-! ## The ring and its jobs -/

/-- The ring of embedded_types with the memory of the coder. `left` holds the steps that a popped job still has.
`ended` marks a ticket at its release, and `refused` is the count of the C, zero or not. `trace` lists the steps. -/
structure Sys (C V : Type) where
  ring : State
  mem : C → V
  left : Nat → Nat
  ended : Nat → Bool
  refused : Bool
  trace : List Nat

def set {A : Type} (f : Nat → A) (k : Nat) (v : A) : Nat → A := fun i => if i = k then v else f i

/-- The steps of the coder's ring over jobs `f` of `len` steps, by ticket. Each step of the ring is a step of
`EmbeddedTypes.Integrated`. A pop starts its job from its first step. Thus a ticket popped two times would run two
times. -/
inductive Go {C V : Type} (n shift : Nat) (f : Nat → (C → V) → C → V) (len : Nat → Nat) : Sys C V → Sys C V → Prop
  /-- An entry, a leave, a kill or a free: no slot changes. -/
  | quiet {s : Sys C V} {r : State} (st : Step n s.ring r) (hs : r.slot = s.ring.slot) (hn : r.next = s.ring.next) :
      Go n shift f len s { s with ring := r }
  /-- `ticket_order_room` and the grant: the next ticket goes to its own place. -/
  | grant {s : Sys C V} (w l : Nat) (hw : s.ring.worker w = .inPass l)
      (hs : s.ring.slot (EmbeddedTypes.TicketRing.place shift s.ring.next) = .empty ∨
        ∃ g l' r, s.ring.slot (EmbeddedTypes.TicketRing.place shift s.ring.next) = .released g l' r) :
      Go n shift f len s { s with ring := { s.ring.setSlot (EmbeddedTypes.TicketRing.place shift s.ring.next)
        (.granted s.ring.next) with next := s.ring.next + 1 } }
  | push {s : Sys C V} (w l a g : Nat) (intact : Bool) (hw : s.ring.worker w = .inPass l)
      (hs : s.ring.slot a = .granted g) : Go n shift f len s { s with ring := s.ring.setSlot a (.pushed g intact) }
  /-- The pop of `compression_ring_one`. A job whose pointer fails its check never runs. -/
  | pop {s : Sys C V} (w l a g : Nat) (intact : Bool) (hw : s.ring.worker w = .inPass l)
      (hs : s.ring.slot a = .pushed g intact) :
      Go n shift f len s { s with ring := s.ring.setSlot a (.popped g l intact),
                                  left := set s.left g (if intact then len g else 0) }
  /-- One step of a popped job, at any time between its pop and its release. -/
  | work {s : Sys C V} (a g l k : Nat) (hs : s.ring.slot a = .popped g l true) (hl : s.left g = k + 1) :
      Go n shift f len s { s with mem := f g s.mem, left := set s.left g k, trace := s.trace ++ [g] }
  /-- The release, after the call of the job came back. -/
  | release {s : Sys C V} (a g l : Nat) (ran : Bool) (hs : s.ring.slot a = .popped g l ran) (hl : s.left g = 0) :
      Go n shift f len s { s with ring := s.ring.setSlot a (.released g l ran), ended := set s.ended g true,
                                  refused := s.refused || !ran }

/-- Each step of the coder's ring is steps of the ring of embedded_types. -/
theorem go_reach {C V : Type} {n shift : Nat} {f : Nat → (C → V) → C → V} {len : Nat → Nat} {s t : Sys C V}
    (st : Go n shift f len s t) (r : Reach n s.ring) : Reach n t.ring := by
  cases st with
  | quiet st _ _ => exact .step r st
  | grant w l hw hs => exact .step r (.grant w l _ hw hs)
  | push w l a g i hw hs => exact .step r (.push w l a g i hw hs)
  | pop w l a g i hw hs => exact .step r (.pop w l a g i hw hs)
  | work _ _ _ _ _ _ => exact r
  | release a g l ran hs _ => exact .step r (.release a g l ran (Or.inl hs))

/-- What holds in a run whose first ticket is `first`, from the memory `m`. -/
structure Good {C V : Type} (n shift : Nat) (f : Nat → (C → V) → C → V) (len : Nat → Nat) (first : Nat) (m : C → V)
    (s : Sys C V) : Prop where
  reach : Reach n s.ring
  mem : s.mem = run f s.trace m
  base : first ≤ s.ring.next
  before : ∀ g, g < first → s.trace.count g = 0 ∧ s.ended g = true
  after : ∀ g, s.ring.next ≤ g → s.trace.count g = 0 ∧ s.ended g = false
  wait : ∀ a g, (s.ring.slot a = .granted g ∨ ∃ i, s.ring.slot a = .pushed g i) →
    s.trace.count g = 0 ∧ s.ended g = false
  busy : ∀ a g l r, s.ring.slot a = .popped g l r →
    s.trace.count g + s.left g = (if r then len g else 0) ∧ s.ended g = false
  never : ∀ a g l r, s.ring.slot a ≠ .replayed g l r
  over : ∀ g, first ≤ g → s.ended g = true → s.trace.count g = len g ∨ s.refused = true
  home : ∀ a g, (s.ring.slot a).stampOf = some g → a = EmbeddedTypes.TicketRing.place shift g
  live : ∀ g, g < s.ring.next → s.ended g = true ∨
    ∃ a, s.ring.slot a = .granted g ∨ (∃ i, s.ring.slot a = .pushed g i) ∨ ∃ l r, s.ring.slot a = .popped g l r

theorem go_inv {C V : Type} {n shift : Nat} {f : Nat → (C → V) → C → V} {len : Nat → Nat} {first : Nat} {m : C → V}
    {s t : Sys C V} (st : Go n shift f len s t) (i : Good n shift f len first m s) :
    Good n shift f len first m t := by
  have hr := go_reach st i.reach
  have hi := grant_once i.reach
  cases st with
  | quiet st hs hn =>
    exact ⟨hr, i.mem, by simpa only [hn] using i.base, i.before, by simpa only [hn] using i.after,
      by simpa only [hs] using i.wait, by simpa only [hs] using i.busy, by simpa only [hs] using i.never, i.over,
      by simpa only [hs] using i.home, by simpa only [hs, hn] using i.live⟩
  | grant w l hw hs =>
    refine ⟨hr, i.mem, Nat.le_succ_of_le i.base, i.before, fun g hg => i.after g (Nat.le_of_succ_le hg), ?_, ?_, ?_,
      i.over, ?_, ?_⟩
    · intro b g h
      simp only [State.setSlot] at h
      split at h
      · simp only [SlotState.granted.injEq, reduceCtorEq, exists_false, or_false] at h
        exact i.after g (by omega)
      · exact i.wait b g h
    · intro b g l r h
      simp only [State.setSlot] at h
      split at h
      · cases h
      · exact i.busy b g l r h
    · intro b g l r h
      simp only [State.setSlot] at h
      split at h
      · cases h
      · exact i.never b g l r h
    · intro b g h
      simp only [State.setSlot] at h
      split at h
      · rename_i hb
        simp only [SlotState.stampOf, Option.some.injEq] at h
        rw [hb, h]
      · exact i.home b g h
    · intro g hg
      simp only [State.setSlot]
      by_cases hn : g = s.ring.next
      · exact Or.inr ⟨EmbeddedTypes.TicketRing.place shift s.ring.next, Or.inl (by rw [hn]; simp)⟩
      · rcases i.live g (by simp only at hg; omega) with h | ⟨b, h⟩
        · exact Or.inl h
        · refine Or.inr ⟨b, ?_⟩
          have hb : ¬ b = EmbeddedTypes.TicketRing.place shift s.ring.next := by
            intro hb
            rw [hb] at h
            rcases hs with hs | ⟨_, _, _, hs⟩ <;> rw [hs] at h <;> simp at h
          simpa only [hb, ↓reduceIte] using h
  | push w l a g intact hw hs =>
    refine ⟨hr, i.mem, i.base, i.before, i.after, ?_, ?_, ?_, i.over, ?_, ?_⟩
    · intro b g' h
      simp only [State.setSlot] at h
      split at h
      · simp only [reduceCtorEq, SlotState.pushed.injEq, false_or] at h
        obtain ⟨_, rfl, _⟩ := h
        exact i.wait a _ (Or.inl hs)
      · exact i.wait b g' h
    · intro b g' l r h
      simp only [State.setSlot] at h
      split at h
      · cases h
      · exact i.busy b g' l r h
    · intro b g' l r h
      simp only [State.setSlot] at h
      split at h
      · cases h
      · exact i.never b g' l r h
    · intro b g' h
      simp only [State.setSlot] at h
      split at h
      · rename_i hb
        rw [hb]
        exact i.home a g' (by rw [hs]; exact h)
      · exact i.home b g' h
    · intro g' hg
      simp only [State.setSlot]
      rcases i.live g' hg with h | ⟨b, h⟩
      · exact Or.inl h
      · by_cases hb : b = a
        · subst hb
          rw [hs] at h
          simp only [SlotState.granted.injEq, reduceCtorEq, exists_false, or_false] at h
          exact Or.inr ⟨b, Or.inr (Or.inl ⟨intact, by simp [h]⟩)⟩
        · exact Or.inr ⟨b, by simpa only [hb, ↓reduceIte] using h⟩
  | pop w l a g intact hw hs =>
    have h0 := i.wait a g (Or.inr ⟨intact, hs⟩)
    refine ⟨hr, i.mem, i.base, i.before, i.after, ?_, ?_, ?_, i.over, ?_, ?_⟩
    · intro b g' h
      simp only [State.setSlot] at h
      split at h
      · simp at h
      · exact i.wait b g' h
    · intro b g' l' r h
      simp only [State.setSlot] at h
      simp only [set]
      split at h
      · cases h
        simp only [↓reduceIte, h0.1, Nat.zero_add, h0.2, and_self]
      · rename_i hb
        have hg : ¬ g' = g := by
          intro hg
          exact hb (hi.apart b a g' (by rw [h]; rfl) (by rw [hs, hg]; rfl))
        simp only [hg, ↓reduceIte]
        exact i.busy b g' l' r h
    · intro b g' l' r h
      simp only [State.setSlot] at h
      split at h
      · cases h
      · exact i.never b g' l' r h
    · intro b g' h
      simp only [State.setSlot] at h
      split at h
      · rename_i hb
        rw [hb]
        exact i.home a g' (by rw [hs]; exact h)
      · exact i.home b g' h
    · intro g' hg
      simp only [State.setSlot]
      rcases i.live g' hg with h | ⟨b, h⟩
      · exact Or.inl h
      · by_cases hb : b = a
        · subst hb
          rw [hs] at h
          simp only [reduceCtorEq, SlotState.pushed.injEq, exists_and_left, exists_eq', and_true, exists_false,
            or_false, false_or] at h
          exact Or.inr ⟨b, Or.inr (Or.inr ⟨l, intact, by simp [h]⟩)⟩
        · exact Or.inr ⟨b, by simpa only [hb, ↓reduceIte] using h⟩
  | work a g l k hs hl =>
    have h0 := i.busy a g l true hs
    have hlt : g < s.ring.next := hi.below a g (by rw [hs]; rfl)
    have count : ∀ g', (s.trace ++ [g]).count g' = s.trace.count g' + (if g = g' then 1 else 0) := by
      intro g'
      rw [List.count_append, List.count_singleton]
      simp only [beq_iff_eq]
    have other : ∀ g', s.ended g' = true → ¬ g = g' := by
      intro g' h e
      rw [← e, h0.2] at h
      cases h
    refine ⟨hr, ?_, i.base, ?_, ?_, ?_, ?_, i.never, ?_, i.home, i.live⟩
    · show f g s.mem = run f (s.trace ++ [g]) m
      rw [run_append, ← i.mem]
      rfl
    · intro g' hg
      have h1 := i.before g' hg
      simp only [count, other g' h1.2, ↓reduceIte]
      exact h1
    · intro g' hg
      have hn : ¬ g = g' := by simp only at hg; omega
      simp only [count, hn, ↓reduceIte]
      exact i.after g' hg
    · intro b g' h
      have hn : ¬ g = g' := by
        intro e
        subst e
        have hb : b = a := hi.apart b a g (by rcases h with h | ⟨_, h⟩ <;> rw [h] <;> rfl) (by rw [hs]; rfl)
        rw [hb, hs] at h
        simp at h
      simp only [count, hn, ↓reduceIte]
      exact i.wait b g' h
    · intro b g' l' r h
      have h1 := i.busy b g' l' r h
      simp only [count, set]
      by_cases e : g' = g
      · subst e
        simp only [↓reduceIte]
        exact ⟨by omega, h1.2⟩
      · have e' : ¬ g = g' := fun x => e x.symm
        simp only [e, e', ↓reduceIte]
        exact h1
    · intro g' hf he
      simp only [count, other g' he, ↓reduceIte]
      exact i.over g' hf he
  | release a g l ran hs hl =>
    have h0 := i.busy a g l ran hs
    have hlt : g < s.ring.next := hi.below a g (by rw [hs]; rfl)
    have apart : ∀ b g', ¬ b = a → (s.ring.slot b).stampOf = some g' → ¬ g' = g := by
      intro b g' hb h e
      exact hb (hi.apart b a g' h (by rw [hs, e]; rfl))
    refine ⟨hr, i.mem, i.base, ?_, ?_, ?_, ?_, ?_, ?_, ?_, ?_⟩
    · intro g' hg
      have h1 := i.before g' hg
      simp only [set]
      split
      · exact ⟨h1.1, rfl⟩
      · exact h1
    · intro g' hg
      have hn : ¬ g' = g := by simp only [State.setSlot] at hg; omega
      simp only [set, hn, ↓reduceIte]
      exact i.after g' hg
    · intro b g' h
      simp only [State.setSlot] at h
      split at h
      · simp at h
      · rename_i hb
        have hn := apart b g' hb (by rcases h with h | ⟨_, h⟩ <;> rw [h] <;> rfl)
        simp only [set, hn, ↓reduceIte]
        exact i.wait b g' h
    · intro b g' l' r h
      simp only [State.setSlot] at h
      split at h
      · cases h
      · rename_i hb
        have hn := apart b g' hb (by rw [h]; rfl)
        simp only [set, hn, ↓reduceIte]
        exact i.busy b g' l' r h
    · intro b g' l' r h
      simp only [State.setSlot] at h
      split at h
      · cases h
      · exact i.never b g' l' r h
    · intro g' hf he
      simp only [set] at he
      split at he
      · rename_i e
        subst e
        cases ran
        · exact Or.inr (by simp)
        · have h1 := h0.1
          simp only [↓reduceIte] at h1
          exact Or.inl (by simp only; omega)
      · rcases i.over g' hf he with h | h
        · exact Or.inl h
        · exact Or.inr (by simp [h])
    · intro b g' h
      simp only [State.setSlot] at h
      split at h
      · rename_i hb
        rw [hb]
        exact i.home a g' (by rw [hs]; exact h)
      · exact i.home b g' h
    · intro g' hg
      simp only [State.setSlot, set]
      by_cases e : g' = g
      · simp [e]
      · simp only [e, ↓reduceIte]
        rcases i.live g' hg with h | ⟨b, h⟩
        · exact Or.inl h
        · by_cases hb : b = a
          · subst hb
            rw [hs] at h
            simp only [reduceCtorEq, SlotState.popped.injEq, exists_false, false_or] at h
            obtain ⟨_, _, h, _⟩ := h
            exact absurd h.symm e
          · exact Or.inr ⟨b, by simpa only [hb, ↓reduceIte] using h⟩

/-- `ticket_order_done`: the place of the ticket holds another ticket, or the released word of this one. -/
def DoneRead {C V : Type} (shift : Nat) (s : Sys C V) (g : Nat) : Prop :=
  (s.ring.slot (EmbeddedTypes.TicketRing.place shift g)).stampOf ≠ some g ∨
    ∃ l r, s.ring.slot (EmbeddedTypes.TicketRing.place shift g) = .released g l r

/-- The read of the grantor is sound: a ticket that it granted and reads as done has its release. -/
theorem done_read {C V : Type} {n shift : Nat} {f : Nat → (C → V) → C → V} {len : Nat → Nat} {first : Nat}
    {m : C → V} {s : Sys C V} (i : Good n shift f len first m s) (g : Nat) (hg : g < s.ring.next)
    (h : DoneRead shift s g) : s.ended g = true := by
  rcases i.live g hg with h1 | ⟨a, h1⟩
  · exact h1
  · have hst : (s.ring.slot a).stampOf = some g := by
      rcases h1 with h1 | ⟨_, h1⟩ | ⟨_, _, h1⟩ <;> rw [h1] <;> rfl
    have ha := i.home a g hst
    unfold DoneRead at h
    rw [← ha] at h
    rcases h with h | ⟨_, _, h⟩
    · exact absurd hst h
    · rw [h] at h1; simp at h1

/-! ## One run, then a list of runs -/

/-- Zero or more steps of the ring. -/
inductive Goes {C V : Type} (n shift : Nat) (f : Nat → (C → V) → C → V) (len : Nat → Nat) : Sys C V → Sys C V → Prop
  | refl (s : Sys C V) : Goes n shift f len s s
  | step {s t u : Sys C V} : Goes n shift f len s t → Go n shift f len t u → Goes n shift f len s u

theorem goes_inv {C V : Type} {n shift : Nat} {f : Nat → (C → V) → C → V} {len : Nat → Nat} {first : Nat} {m : C → V}
    {s t : Sys C V} (st : Goes n shift f len s t) (i : Good n shift f len first m s) :
    Good n shift f len first m t := by
  induction st with
  | refl => exact i
  | step _ h ih => exact go_inv h ih

theorem goes_refused {C V : Type} {n shift : Nat} {f : Nat → (C → V) → C → V} {len : Nat → Nat} {s t : Sys C V}
    (st : Goes n shift f len s t) (h : t.refused = false) : s.refused = false := by
  induction st with
  | refl => exact h
  | step _ g ih =>
    refine ih ?_
    cases g <;> simp_all

/-- The jobs of a run, item after item, each to its end. -/
def inOrder (len : Nat → Nat) : Nat → List Nat
  | 0 => []
  | k + 1 => inOrder len k ++ List.replicate (len k) k

theorem inOrder_count (len : Nat → Nat) (k i : Nat) : (inOrder len k).count i = if i < k then len i else 0 := by
  induction k with
  | zero => simp [inOrder]
  | succ k ih =>
    rw [inOrder, List.count_append, ih, List.count_replicate]
    by_cases h : i = k
    · subst h; simp
    · have h' : ¬ k = i := fun e => h e.symm
      simp only [beq_iff_eq, h', ↓reduceIte, Nat.add_zero]
      by_cases h1 : i < k
      · simp [h1, show i < k + 1 by omega]
      · simp [h1, show ¬ i < k + 1 by omega]

/-- One run: `count` jobs, or a piece of the grantor's own code between two runs. -/
inductive Phase (C V : Type) where
  | jobs (count : Nat) (f : Nat → (C → V) → C → V) (len : Nat → Nat)
  | serial (h : (C → V) → C → V)

/-- One thread over the phases: the jobs of a run item after item. -/
def oneThread {C V : Type} : List (Phase C V) → (C → V) → C → V
  | [], m => m
  | .jobs count f len :: ps, m => oneThread ps (run f (inOrder len count) m)
  | .serial h :: ps, m => oneThread ps (h m)

/-- The jobs of each run share no cell. -/
def Crews {C V : Type} : List (Phase C V) → Prop
  | [] => True
  | .jobs _ f _ :: ps => (∃ owner : C → Option Nat, ∀ i, Own owner i (f i)) ∧ Crews ps
  | .serial _ :: ps => Crews ps

/-- The coder with its workers. The grantor grants the jobs of a run from its next ticket, and any steps of the ring
follow. The run ends where the grantor reads each of its tickets as done: `compression_ring_drained`. -/
inductive Ran {C V : Type} (n shift : Nat) : List (Phase C V) → Sys C V → Sys C V → Prop
  | nil (s : Sys C V) : Ran n shift [] s s
  | jobs {ps : List (Phase C V)} {s t u : Sys C V} (count : Nat) (f : Nat → (C → V) → C → V) (len : Nat → Nat)
      (go : Goes n shift (fun g => f (g - s.ring.next)) (fun g => len (g - s.ring.next)) { s with trace := [] } t)
      (all : t.ring.next = s.ring.next + count)
      (done : ∀ g, s.ring.next ≤ g → g < t.ring.next → DoneRead shift t g) (rest : Ran n shift ps t u) :
      Ran n shift (.jobs count f len :: ps) s u
  | serial {ps : List (Phase C V)} {s u : Sys C V} (h : (C → V) → C → V)
      (rest : Ran n shift ps { s with mem := h s.mem } u) : Ran n shift (.serial h :: ps) s u

/-- Between two runs each ticket has its release. -/
structure Quiet {C V : Type} (n shift : Nat) (s : Sys C V) : Prop where
  reach : Reach n s.ring
  ended : ∀ g, s.ended g = true ↔ g < s.ring.next
  slots : ∀ a, s.ring.slot a = .empty ∨ ∃ g l r, s.ring.slot a = .released g l r
  home : ∀ a g, (s.ring.slot a).stampOf = some g → a = EmbeddedTypes.TicketRing.place shift g

/-- `compression_ring_begun`: the ring at rest. -/
def begun {C V : Type} (bits : Nat) (m : C → V) : Sys C V := ⟨rest bits, m, fun _ => 0, fun _ => false, false, []⟩

theorem begun_quiet {C V : Type} (n shift bits : Nat) (m : C → V) : Quiet n shift (begun bits m) :=
  ⟨.rest bits, by intro g; simp [begun, rest], fun _ => Or.inl rfl, by intro a g h; simp [begun, rest, SlotState.stampOf] at h⟩

theorem quiet_good {C V : Type} {n shift : Nat} (f : Nat → (C → V) → C → V) (len : Nat → Nat) {s : Sys C V}
    (q : Quiet n shift s) : Good n shift f len s.ring.next s.mem { s with trace := [] } := by
  refine ⟨q.reach, rfl, Nat.le_refl _, fun g hg => ⟨rfl, (q.ended g).mpr hg⟩, ?_, ?_, ?_, ?_, ?_, q.home,
    fun g hg => Or.inl ((q.ended g).mpr hg)⟩
  · intro g hg
    refine ⟨rfl, ?_⟩
    have := q.ended g
    cases h : s.ended g with
    | false => rfl
    | true => have := this.mp h; simp only at hg; omega
  · intro a g h
    rcases q.slots a with h1 | ⟨_, _, _, h1⟩ <;> simp [h1] at h
  · intro a g l r h
    rcases q.slots a with h1 | ⟨_, _, _, h1⟩ <;> simp [h1] at h
  · intro a g l r h
    rcases q.slots a with h1 | ⟨_, _, _, h1⟩ <;> simp [h1] at h
  · intro g hf he
    have := (q.ended g).mp he
    omega

theorem good_quiet {C V : Type} {n shift : Nat} {f : Nat → (C → V) → C → V} {len : Nat → Nat} {first : Nat}
    {m : C → V} {s : Sys C V} (i : Good n shift f len first m s) (h : ∀ g, g < s.ring.next → s.ended g = true) :
    Quiet n shift s := by
  have hi := grant_once i.reach
  refine ⟨i.reach, ?_, ?_, i.home⟩
  · intro g
    refine ⟨fun he => ?_, h g⟩
    rcases Nat.lt_or_ge g s.ring.next with hl | hl
    · exact hl
    · rw [(i.after g hl).2] at he; cases he
  · intro a
    cases hs : s.ring.slot a with
    | empty => exact Or.inl rfl
    | released g l r => exact Or.inr ⟨g, l, r, rfl⟩
    | replayed g l r => exact absurd hs (i.never a g l r)
    | granted g =>
      have h1 := h g (hi.below a g (by rw [hs]; rfl))
      rw [(i.wait a g (Or.inl hs)).2] at h1; cases h1
    | pushed g b =>
      have h1 := h g (hi.below a g (by rw [hs]; rfl))
      rw [(i.wait a g (Or.inr ⟨b, hs⟩)).2] at h1; cases h1
    | popped g l r =>
      have h1 := h g (hi.below a g (by rw [hs]; rfl))
      rw [(i.busy a g l r hs).2] at h1; cases h1

theorem count_shift (first : Nat) (l : List Nat) (h : ∀ g, g < first → l.count g = 0) (j : Nat) :
    (l.map (fun g => g - first)).count j = l.count (first + j) := by
  induction l with
  | nil => rfl
  | cons g l ih =>
    have hg : first ≤ g := by
      rcases Nat.lt_or_ge g first with hl | hl
      · have := h g hl; simp at this
      · exact hl
    have hl : ∀ k, k < first → l.count k = 0 := by
      intro k hk
      have := h k hk
      rw [List.count_cons] at this
      omega
    rw [List.map_cons, List.count_cons, List.count_cons, ih hl]
    congr 1
    by_cases he : g = first + j
    · simp [he]
    · have : ¬ g - first = j := by omega
      simp [he, this]

theorem run_map {C V : Type} (f : Nat → (C → V) → C → V) (first : Nat) (l : List Nat) :
    ∀ m, run (fun g => f (g - first)) l m = run f (l.map (fun g => g - first)) m := by
  induction l with
  | nil => intro m; rfl
  | cons g l ih => intro m; exact ih _

/-- One run of jobs ends in the memory of one thread, or the ring refused a pop. -/
theorem run_alike {C V : Type} {n shift : Nat} {s t : Sys C V} (count : Nat) (f : Nat → (C → V) → C → V)
    (len : Nat → Nat) (owner : C → Option Nat) (ho : ∀ i, Own owner i (f i)) (q : Quiet n shift s)
    (go : Goes n shift (fun g => f (g - s.ring.next)) (fun g => len (g - s.ring.next)) { s with trace := [] } t)
    (all : t.ring.next = s.ring.next + count) (done : ∀ g, s.ring.next ≤ g → g < t.ring.next → DoneRead shift t g) :
    Quiet n shift t ∧ (t.refused = false → t.mem = run f (inOrder len count) s.mem) := by
  have i := goes_inv go (quiet_good _ _ q)
  have he : ∀ g, g < t.ring.next → t.ended g = true := by
    intro g hg
    rcases Nat.lt_or_ge g s.ring.next with hl | hl
    · exact (i.before g hl).2
    · exact done_read i g hg (done g hl hg)
  refine ⟨good_quiet i he, fun hr => ?_⟩
  rw [i.mem, run_map]
  refine crew_order f owner ho _ _ ?_ _
  intro j
  rw [count_shift _ _ (fun g hg => (i.before g hg).1), inOrder_count]
  split
  · rename_i hj
    rcases i.over (s.ring.next + j) (by omega) (he _ (by omega)) with h | h
    · rw [h, Nat.add_sub_cancel_left]
    · rw [hr] at h; cases h
  · exact (i.after _ (by omega)).1

/-- The refusals stay over the phases. -/
theorem ran_refused {C V : Type} {n shift : Nat} {ps : List (Phase C V)} {s t : Sys C V} (h : Ran n shift ps s t) :
    t.refused = false → s.refused = false := by
  induction h with
  | nil => exact id
  | jobs _ _ _ go _ _ _ ih => intro h; have := goes_refused go (ih h); exact this
  | serial _ _ ih => exact ih

/-- **The workers change nothing.** For any count of workers and any order of their steps, the coder ends in the memory
of one thread. The memory holds the values, the models and the bytes of each strip. A run with a refused pop is the
exception, and `compression_ring_ended` reports it. -/
theorem phases_alike {C V : Type} {n shift : Nat} {ps : List (Phase C V)} {s t : Sys C V} (h : Ran n shift ps s t) :
    Crews ps → Quiet n shift s → t.refused = false → t.mem = oneThread ps s.mem := by
  induction h with
  | nil => intro _ _ _; rfl
  | jobs count f len go all done rest ih =>
    intro hc q hr
    obtain ⟨⟨owner, ho⟩, hc⟩ := hc
    obtain ⟨q', hm⟩ := run_alike count f len owner ho q go all done
    rw [ih hc q' hr, hm (ran_refused rest hr)]
    rfl
  | serial h rest ih =>
    intro hc q hr
    exact ih hc ⟨q.reach, q.ended, q.slots, q.home⟩ hr

/-- Two codes of one input agree, whatever the workers of each. -/
theorem codes_alike {C V : Type} {n n' shift shift' bits bits' : Nat} {ps : List (Phase C V)} (hc : Crews ps)
    (m : C → V) {t u : Sys C V} (h : Ran n shift ps (begun bits m) t) (h' : Ran n' shift' ps (begun bits' m) u)
    (ht : t.refused = false) (hu : u.refused = false) : t.mem = u.mem := by
  rw [phases_alike h hc (begun_quiet ..) ht, phases_alike h' hc (begun_quiet ..) hu]
  rfl

/-! ## The rows of a round -/

/-- The axes of a site of a band. -/
def axesOf (b : Band) (r x : Nat) : Axes := ⟨b.ot + r / (b.ny * b.nz), b.oz + r / b.ny % b.nz, b.oy + r % b.ny, b.ox + x⟩

theorem at_spot (g : Strides) (b : Band) (r x : Nat) : b.at g r x = spot g (axesOf b r x) := by
  unfold Band.at spot axesOf
  simp only
  omega

theorem axes_holds (b : Band) (r x : Nat) (hr : r < b.rows) (hx : x < b.nx) : Holds b (axesOf b r x) := by
  have h0 : 0 < b.nt * b.nz * b.ny := by unfold Band.rows at hr; omega
  have hy : 0 < b.ny := Nat.pos_of_mul_pos_left h0
  have hz : 0 < b.nz := Nat.pos_of_mul_pos_left (Nat.pos_of_mul_pos_right h0)
  have h1 : r / (b.ny * b.nz) < b.nt :=
    Nat.div_lt_of_lt_mul (by unfold Band.rows at hr; rwa [Nat.mul_comm b.ny, Nat.mul_comm _ b.nt, ← Nat.mul_assoc])
  have h2 := Nat.mod_lt (r / b.ny) hz
  have h3 := Nat.mod_lt r hy
  exact ⟨Nat.le_add_right _ _, Nat.add_lt_add_left h1 _, Nat.le_add_right _ _, Nat.add_lt_add_left h2 _,
    Nat.le_add_right _ _, Nat.add_lt_add_left h3 _, Nat.le_add_right _ _, Nat.add_lt_add_left hx _⟩

/-- Two rows with the same axes are one row. -/
theorem axes_row (b : Band) (r r' x x' : Nat) (h : axesOf b r x = axesOf b r' x') : r = r' ∧ x = x' := by
  simp only [axesOf, Axes.mk.injEq] at h
  obtain ⟨h1, h2, h3, h4⟩ := h
  have a := Nat.div_add_mod r b.ny
  have a' := Nat.div_add_mod r' b.ny
  have c := Nat.div_add_mod (r / b.ny) b.nz
  have c' := Nat.div_add_mod (r' / b.ny) b.nz
  rw [Nat.div_div_eq_div_mul] at c c'
  have e1 : r / (b.ny * b.nz) = r' / (b.ny * b.nz) := by omega
  have e2 : r / b.ny % b.nz = r' / b.ny % b.nz := by omega
  have e3 : r % b.ny = r' % b.ny := by omega
  rw [e1, e2] at c
  have e4 : r / b.ny = r' / b.ny := c.symm.trans c'
  rw [e3, e4] at a
  exact ⟨a.symm.trans a', by omega⟩

/-- A digit and a rest below the base come back from their sum. -/
theorem digit (n a b c d : Nat) (hb : b < n) (hd : d < n) (h : a * n + b = c * n + d) : a = c ∧ b = d := by
  have h1 : (a * n + b) / n = a := by
    rw [Nat.add_comm, Nat.add_mul_div_right _ _ (by omega), Nat.div_eq_of_lt hb, Nat.zero_add]
  have h2 : (c * n + d) / n = c := by
    rw [Nat.add_comm, Nat.add_mul_div_right _ _ (by omega), Nat.div_eq_of_lt hd, Nat.zero_add]
  have h3 : a = c := by rw [← h1, ← h2, h]
  subst h3
  exact ⟨rfl, by omega⟩

/-- Two places of a plane with one index are one place. -/
theorem spot_apart (e p q : Axes) (hp : p.In e) (hq : q.In e) (h : spot (strides e) p = spot (strides e) q) :
    p = q := by
  obtain ⟨_, p2, p3, p4⟩ := hp
  obtain ⟨_, q2, q3, q4⟩ := hq
  have form : ∀ a : Axes, spot (strides e) a = ((a.t * e.z + a.z) * e.y + a.y) * e.x + a.x := by
    intro a
    simp only [spot, strides, Nat.add_mul, Nat.mul_assoc]
  rw [form, form] at h
  obtain ⟨h, hx⟩ := digit _ _ _ _ _ p4 q4 h
  obtain ⟨h, hy⟩ := digit _ _ _ _ _ p3 q3 h
  obtain ⟨ht, hz⟩ := digit _ _ _ _ _ p2 q2 h
  cases p; cases q
  simp only at ht hz hy hx
  subst ht hz hy hx
  rfl

/-- A site of the floor `bands`. -/
def Here (bands : Nat → Band) (s : Site) : Prop := s.r < (bands s.b).rows ∧ s.x < (bands s.b).nx

/-- Two sites of a floor lie at two places. -/
def Apart (g : Strides) (bands : Nat → Band) : Prop :=
  ∀ s u, Here bands s → Here bands u → place g bands s = place g bands u → s = u

/-- Each floor of a plane holds its sites apart. -/
theorem floor_apart (e : Axes) (n l : Nat) : Apart (strides e) (bandAt e n l) := by
  intro s u hs hu h
  have h1 := axes_holds _ _ _ hs.1 hs.2
  have h2 := axes_holds _ _ _ hu.1 hu.2
  have i1 := in_falls e _ 0 _ (Nat.zero_le _) (holds_floor e n l s.b _ h1).2.2.1
  have i2 := in_falls e _ 0 _ (Nat.zero_le _) (holds_floor e n l u.b _ h2).2.2.1
  unfold place at h
  rw [at_spot, at_spot] at h
  have ha := spot_apart e _ _ i1 i2 h
  rw [ha] at h1
  have hb := (bands_apart e n l s.b l u.b _ h1 h2).2
  rw [hb] at ha
  obtain ⟨hr, hx⟩ := axes_row _ _ _ _ _ ha
  cases s; cases u
  simp only at hb hr hx
  subst hb hr hx
  rfl

/-- The values that the ring codes in round `n`: each column of a strip's row after the first. -/
def Later (bands : Nat → Band) (n : Nat) (s : Site) : Prop := Here bands s ∧ s.r + s.x / 64 = n ∧ s.x % 64 ≠ 0

/-- **A row reads no value of another job.** A value that a later column reads is of its own strip, or the ring does
not code it in this round. `hp` places each parent off the floor. -/
theorem row_reads (g : Strides) (bands : Nat → Band) (ha : Apart g bands)
    (hp : ∀ b p, (bands b).parent = some p → ∀ r x, r < (bands b).rows → x < (bands b).nx →
      ∀ u, Here bands u → p r x ≠ place g bands u)
    (n : Nat) (s u : Site) (hs : Later bands n s) (hu : Later bands n u) (i : Nat) (h : siteReads g bands s i)
    (hi : i = place g bands u) : u.b = s.b ∧ u.x / 64 = s.x / 64 := by
  obtain ⟨⟨hr, hx⟩, hn, hc⟩ := hs
  obtain ⟨hu0, hun, huc⟩ := hu
  have key : ∀ r x, r ≤ s.r → x < (bands s.b).nx → i = (bands s.b).at g r x → u = ⟨s.b, r, x⟩ := by
    intro r x h1 h2 h3
    exact ha u ⟨s.b, r, x⟩ hu0 ⟨by simp only; omega, h2⟩ (by rw [← hi, h3]; rfl)
  have hm : ∀ k, 0 < s.r % k → 0 < s.r := by
    intro k h
    rcases Nat.eq_zero_or_pos s.r with h0 | h0
    · rw [h0] at h; simp at h
    · exact h0
  have fin : ∀ r x, u = ⟨s.b, r, x⟩ → (r + x / 64 = n → x % 64 ≠ 0 → x / 64 = s.x / 64) →
      u.b = s.b ∧ u.x / 64 = s.x / 64 := by
    intro r x e h
    subst e
    exact ⟨rfl, h hun huc⟩
  rcases h with ⟨h, he⟩ | ⟨h, he⟩ | ⟨h, he⟩ | ⟨h, h', he⟩ | ⟨h, h', he⟩ | ⟨h, he⟩ | ⟨h, he⟩ | ⟨p, h, he⟩
  · have e := key s.r (s.x - 1) (by omega) (by omega) he
    exact fin _ _ e (by intros; omega)
  · have e := key s.r (s.x - 2) (by omega) (by omega) he
    exact fin _ _ e (by intros; omega)
  · have := hm _ h
    have e := key (s.r - 1) s.x (by omega) hx he
    exact fin _ _ e (by intros; omega)
  · have := hm _ h
    have e := key (s.r - 1) (s.x - 1) (by omega) (by omega) he
    exact fin _ _ e (by intros; omega)
  · have := hm _ h
    have e := key (s.r - 1) (s.x + 1) (by omega) h' he
    exact fin _ _ e (by intros; omega)
  · have := hm (bands s.b).ny (by omega)
    have e := key (s.r - 2) s.x (by omega) hx he
    exact fin _ _ e (by intros; omega)
  · have h1 : 0 < s.r := by
      rcases Nat.eq_zero_or_pos s.r with h0 | h0
      · rw [h0] at h; simp at h
      · exact h0
    have h2 : 0 < (bands s.b).ny * (bands s.b).nz := by
      rcases Nat.eq_zero_or_pos ((bands s.b).ny * (bands s.b).nz) with h0 | h0
      · rw [h0] at h; simp at h
      · exact h0
    have e := key (s.r - (bands s.b).ny * (bands s.b).nz) s.x (by omega) hx he
    exact fin _ _ e (by intros; omega)
  · exact absurd (he.symm.trans hi) (hp s.b p h s.r s.x hr hx u hu0)

/-- The cells of a floor. They hold the values of the lattice and all that a strip owns. They also hold the cells of the
shared model, and the place of each merge part in its walk. A strip owns its range, its bytes, its model and its list of decisions. -/
inductive Cell where
  | value (i : Nat)
  | strip (j : Nat)
  | model (c : Nat)
  | part (p : Nat)
  deriving DecidableEq

/-- What a cell holds: a value, or a state with the column that comes next. -/
structure Held (T : Type) where
  value : Int
  column : Nat
  state : T

/-- One step of the job of strip `(b, k)` in round `n`: its next value. `code` is any coder of one value. It takes the
shared model, the strip's state, the contexts and the value, in either role. -/
def rowStep {T : Type} (g : Strides) (bands : Nat → Band) (previous : Nat → Int) (n : Nat)
    (code : (Nat → T) → T → Contexts → Int → T × Int) (at_ : Nat → Nat × Nat) (j : Nat) (m : Cell → Held T) : Cell → Held T :=
  let b := (at_ j).1
  let k := (at_ j).2
  let c := (m (.strip j)).column
  let s : Site := ⟨b, n - k, 64 * k + (c + 1)⟩
  if k ≤ n ∧ n - k < (bands b).rows ∧ s.x < (bands b).nx ∧ c + 1 < 64 then
    let y := fun i => (m (.value i)).value
    let answer := code (fun c => (m (.model c)).state) (m (.strip j)).state (formed ((bands b).near g previous y s.r s.x))
      (y (place g bands s))
    fun cell => if cell = .value (place g bands s) then { m cell with value := answer.2 }
      else if cell = .strip j then ⟨(m cell).value, c + 1, answer.1⟩ else m cell
  else m

/-- The job that owns a cell in round `n`. -/
noncomputable def rowOwner (g : Strides) (bands : Nat → Band) (n : Nat) (at_ : Nat → Nat × Nat) : Cell → Option Nat
  | .value i => by
    classical
    exact if h : ∃ j u, Later bands n u ∧ (u.b, u.x / 64) = at_ j ∧ i = place g bands u then some h.choose else none
  | .strip j => some j
  | .model _ => none
  | .part _ => none

/-- **The jobs of a round share no cell.** `hat` gives each job a strip of its own. -/
theorem row_own {T : Type} (g : Strides) (bands : Nat → Band) (previous : Nat → Int) (n : Nat)
    (code : (Nat → T) → T → Contexts → Int → T × Int) (at_ : Nat → Nat × Nat) (ha : Apart g bands)
    (hat : ∀ i j, at_ i = at_ j → i = j)
    (hp : ∀ b p, (bands b).parent = some p → ∀ r x, r < (bands b).rows → x < (bands b).nx →
      ∀ u, Here bands u → p r x ≠ place g bands u) (j : Nat) :
    Own (rowOwner g bands n at_) j (rowStep g bands previous n code at_ j) := by
  have owned : ∀ i u, Later bands n u → (u.b, u.x / 64) = at_ i → rowOwner g bands n at_ (.value (place g bands u)) = some i := by
    intro i u hu hi
    have h : ∃ j v, Later bands n v ∧ (v.b, v.x / 64) = at_ j ∧ place g bands u = place g bands v := ⟨i, u, hu, hi, rfl⟩
    simp only [rowOwner, h, ↓reduceDIte, Option.some.injEq]
    obtain ⟨v, h1, h2, h3⟩ := h.choose_spec
    have e := ha u v hu.1 h1.1 h3
    subst e
    exact hat _ _ (h2.symm.trans hi)
  have later : ∀ c, (at_ j).2 ≤ n → n - (at_ j).2 < (bands (at_ j).1).rows →
      64 * (at_ j).2 + (c + 1) < (bands (at_ j).1).nx → c + 1 < 64 →
        Later bands n ⟨(at_ j).1, n - (at_ j).2, 64 * (at_ j).2 + (c + 1)⟩ ∧
          ((at_ j).1, (64 * (at_ j).2 + (c + 1)) / 64) = at_ j := by
    intro c h1 h2 h3 h4
    have h5 : (64 * (at_ j).2 + (c + 1)) / 64 = (at_ j).2 := by omega
    refine ⟨⟨⟨h2, h3⟩, by simp only; omega, by simp only; omega⟩, by rw [h5]⟩
  constructor
  · intro m cell hne
    unfold rowStep
    simp only
    split
    · rename_i hc
      obtain ⟨hl, he⟩ := later _ hc.1 hc.2.1 hc.2.2.1 hc.2.2.2
      have h1 : ¬ cell = .value (place g bands ⟨(at_ j).1, n - (at_ j).2, 64 * (at_ j).2 + ((m (.strip j)).column + 1)⟩) := by
        intro h; rw [h] at hne; exact hne (owned j _ hl he)
      have h2 : ¬ cell = .strip j := by intro h; rw [h] at hne; exact hne rfl
      simp only [h1, h2, ↓reduceIte]
    · rfl
  · intro m m' hm cell hcell
    have hs : m (.strip j) = m' (.strip j) := hm _ (Or.inl rfl)
    have hsh : (fun c => (m (.model c)).state) = fun c => (m' (.model c)).state :=
      funext fun c => congrArg Held.state (hm (.model c) (Or.inr rfl))
    unfold rowStep
    simp only [hs]
    split
    · rename_i hc
      obtain ⟨hl, he⟩ := later _ hc.1 hc.2.1 hc.2.2.1 hc.2.2.2
      have hv : m (.value (place g bands ⟨(at_ j).1, n - (at_ j).2, 64 * (at_ j).2 + ((m' (.strip j)).column + 1)⟩)) =
          m' (.value (place g bands ⟨(at_ j).1, n - (at_ j).2, 64 * (at_ j).2 + ((m' (.strip j)).column + 1)⟩)) :=
        hm _ (Or.inl (owned j _ hl he))
      have hnear : (bands (at_ j).1).near g previous (fun i => (m (.value i)).value) (n - (at_ j).2)
            (64 * (at_ j).2 + ((m' (.strip j)).column + 1)) =
          (bands (at_ j).1).near g previous (fun i => (m' (.value i)).value) (n - (at_ j).2)
            (64 * (at_ j).2 + ((m' (.strip j)).column + 1)) := by
        refine near_reads g _ previous _ _ _ _ ?_
        intro i hi
        refine congrArg Held.value (hm (.value i) ?_)
        by_cases h : ∃ i' u, Later bands n u ∧ (u.b, u.x / 64) = at_ i' ∧ i = place g bands u
        · obtain ⟨i', u, hu, hiu, rfl⟩ := h
          obtain ⟨e1, e2⟩ := row_reads g bands ha hp n _ u hl hu _ hi rfl
          simp only at e1 e2
          left
          refine owned j u hu ?_
          rw [e1, e2]
          exact he
        · right
          simp only [rowOwner, h, ↓reduceDIte]
      simp only [hnear, hsh, hv, hm cell (Or.inl hcell)]
    · exact hm cell (Or.inl hcell)

/-- On a plane the parents lie off the floor, and thus the jobs of each round of each floor share no cell. -/
theorem plane_rows_own {T : Type} (e : Axes) (he : e.Full) (fs l n : Nat) (previous : Nat → Int)
    (code : (Nat → T) → T → Contexts → Int → T × Int) (at_ : Nat → Nat × Nat) (hat : ∀ i j, at_ i = at_ j → i = j) (j : Nat) :
    Own (rowOwner (strides e) (bandAt e fs l) n at_) j
      (rowStep (strides e) (bandAt e fs l) previous n code at_ j) := by
  refine row_own _ _ previous n code at_ (floor_apart e fs l) hat ?_ j
  intro b p h r x _ _ u hu heq
  obtain ⟨_, r', x', h1, h2, h3⟩ := parent_coded e he fs l b p h r x
  rw [h3] at heq
  have a1 := axes_holds _ _ _ h1 h2
  have a2 := axes_holds _ _ _ hu.1 hu.2
  have i1 := in_falls e _ 0 _ (Nat.zero_le _) (holds_floor e fs (l + 1) b _ a1).2.2.1
  have i2 := in_falls e _ 0 _ (Nat.zero_le _) (holds_floor e fs l u.b _ a2).2.2.1
  unfold place at heq
  rw [at_spot, at_spot] at heq
  have ha := spot_apart e _ _ i1 i2 heq
  rw [ha] at a1
  have := (bands_apart e fs (l + 1) b l u.b _ a1 a2).1
  omega

/-! ## The merge of a round -/

/-- One step of `compression_merge_job` for part `p` of `parts`: the next cell of the model learns where the part owns
it. `learn` is the step of a cell by the lists of the strips, which no part writes. -/
def mergeStep {T : Type} (parts : Nat) (learn : Nat → (Nat → T) → T → T) (p : Nat) (m : Cell → Held T) :
    Cell → Held T :=
  let c := (m (.part p)).column
  fun k => if k = .part p then { m k with column := c + 1 }
    else if k = .model c ∧ c / 64 % parts = p then
      { m k with state := learn c (fun j => (m (.strip j)).state) (m k).state } else m k

/-- The part that owns a cell in the merge. -/
def mergeOwner (parts : Nat) : Cell → Option Nat
  | .model c => some (c / 64 % parts)
  | .part p => some p
  | .value _ => none
  | .strip _ => none

theorem merge_own {T : Type} (parts : Nat) (learn : Nat → (Nat → T) → T → T) (p : Nat) :
    Own (mergeOwner parts) p (mergeStep parts learn p) := by
  constructor
  · intro m k h
    have h1 : ¬ k = .part p := by intro e; rw [e] at h; exact h rfl
    have h2 : ¬ (k = .model (m (.part p)).column ∧ (m (.part p)).column / 64 % parts = p) := by
      rintro ⟨e, e'⟩; rw [e] at h; exact h (congrArg some e')
    simp only [mergeStep, h1, h2, ↓reduceIte]
  · intro m m' hm k h
    have h1 : m (.part p) = m' (.part p) := hm _ (Or.inl rfl)
    have h2 : (fun j => (m (.strip j)).state) = fun j => (m' (.strip j)).state :=
      funext fun j => congrArg Held.state (hm (.strip j) (Or.inr rfl))
    simp only [mergeStep, h1, h2, hm k (Or.inl h)]

/-- After `n` steps a part taught each of its cells from its place on, `n` of them, and no other cell. -/
theorem merge_alone {T : Type} (parts : Nat) (learn : Nat → (Nat → T) → T → T) (p n : Nat) :
    ∀ m : Cell → Held T, ∀ c, c / 64 % parts = p → alone (mergeStep parts learn p) n m (.model c) =
      if (m (.part p)).column ≤ c ∧ c < (m (.part p)).column + n then
        { m (.model c) with state := learn c (fun j => (m (.strip j)).state) (m (.model c)).state }
      else m (.model c) := by
  induction n with
  | zero =>
    intro m c _
    have h : ¬ ((m (.part p)).column ≤ c ∧ c < (m (.part p)).column + 0) := by omega
    simp only [alone, h, ↓reduceIte]
  | succ n ih =>
    intro m c hc
    rw [alone, ih _ c hc]
    have h1 : (mergeStep parts learn p m (.part p)).column = (m (.part p)).column + 1 := by simp [mergeStep]
    have h5 : ∀ j, mergeStep parts learn p m (.strip j) = m (.strip j) := by intro j; simp [mergeStep]
    simp only [h1, h5]
    by_cases he : c = (m (.part p)).column
    · have h2 : mergeStep parts learn p m (.model c) =
          { m (.model c) with state := learn c (fun j => (m (.strip j)).state) (m (.model c)).state } := by
        simp [mergeStep, ← he, hc]
      have h3 : ¬ ((m (.part p)).column + 1 ≤ c ∧ c < (m (.part p)).column + 1 + n) := by omega
      have h4 : (m (.part p)).column ≤ c ∧ c < (m (.part p)).column + (n + 1) := by omega
      simp only [h2, h3, h4, and_self, ↓reduceIte]
    · have h2 : mergeStep parts learn p m (.model c) = m (.model c) := by
        simp [mergeStep, he]
      rw [h2]
      by_cases h3 : (m (.part p)).column + 1 ≤ c ∧ c < (m (.part p)).column + 1 + n
      · have h4 : (m (.part p)).column ≤ c ∧ c < (m (.part p)).column + (n + 1) := by omega
        simp only [h3, h4, and_self, ↓reduceIte]
      · have h4 : ¬ ((m (.part p)).column ≤ c ∧ c < (m (.part p)).column + (n + 1)) := by omega
        simp only [h3, h4, ↓reduceIte]

/-- The model after a merge: each of its cells learned one time. No part is in this answer. -/
def merged {T : Type} (cells : Nat) (learn : Nat → (Nat → T) → T → T) (m : Cell → Held T) : Cell → Held T
  | .model c => if c < cells then
      { m (.model c) with state := learn c (fun j => (m (.strip j)).state) (m (.model c)).state } else m (.model c)
  | k => m k

/-- Two memories agree but for the places of the parts. -/
def Alike {T : Type} (m m' : Cell → Held T) : Prop := ∀ k, (∀ p, k ≠ .part p) → m k = m' k

/-- The merge by any count of parts gives that one model. -/
theorem merge_alike {T : Type} (parts cells : Nat) (hparts : 0 < parts) (learn : Nat → (Nat → T) → T → T)
    (m : Cell → Held T) (h0 : ∀ p, (m (.part p)).column = 0) :
    Alike (run (mergeStep parts learn) (inOrder (fun _ => cells) parts) m) (merged cells learn m) := by
  intro k hk
  have own := merge_own (T := T) parts learn
  cases k with
  | part p => exact absurd rfl (hk p)
  | model c =>
    have hp := Nat.mod_lt (c / 64) hparts
    rw [run_sees _ (mergeOwner parts) own (c / 64 % parts) _ m m (fun _ _ => rfl) (.model c) (Or.inl rfl),
      inOrder_count, merge_alone parts learn _ _ m c rfl, h0]
    simp only [hp, ↓reduceIte, Nat.zero_le, true_and, Nat.zero_add, merged]
  | value i =>
    have keep : ∀ (l : List Nat) (m : Cell → Held T), run (mergeStep parts learn) l m (.value i) = m (.value i) := by
      intro l
      induction l with
      | nil => intro m; rfl
      | cons p l ih => intro m; rw [run, ih, (own p).keeps m (.value i) (by simp [mergeOwner])]
    exact keep _ _
  | strip j =>
    have keep : ∀ (l : List Nat) (m : Cell → Held T), run (mergeStep parts learn) l m (.strip j) = m (.strip j) := by
      intro l
      induction l with
      | nil => intro m; rfl
      | cons p l ih => intro m; rw [run, ih, (own p).keeps m (.strip j) (by simp [mergeOwner])]
    exact keep _ _

/-! ## A floor, for any workers and any parts -/

/-- What the grantor sets before a merge: each part at the first cell. -/
def partsBegun {T : Type} (m : Cell → Held T) : Cell → Held T
  | .part p => { m (.part p) with column := 0 }
  | k => m k

/-- The phases of `compression_floor_ran` from round `n`, for `k` rounds. `first n` is the grantor's code before the rows
of round `n`, the first columns among it. `next n` is its code after the merge, which starts the strips of round
`n + 1`. -/
def floorPhases {T : Type} (g : Strides) (bands : Nat → Band) (previous : Nat → Int)
    (code : (Nat → T) → T → Contexts → Int → T × Int) (at_ : Nat → Nat × Nat) (strips parts cells : Nat)
    (learn : Nat → (Nat → T) → T → T) (first next : Nat → (Cell → Held T) → Cell → Held T) :
    Nat → Nat → List (Phase Cell (Held T))
  | _, 0 => []
  | n, k + 1 => .serial (first n) :: .jobs strips (rowStep g bands previous n code at_) (fun _ => 63) ::
      .serial partsBegun :: .jobs parts (mergeStep parts learn) (fun _ => cells) :: .serial (next n) ::
        floorPhases g bands previous code at_ strips parts cells learn first next (n + 1) k

theorem floor_crews {T : Type} (e : Axes) (he : e.Full) (fs l : Nat) (previous : Nat → Int)
    (code : (Nat → T) → T → Contexts → Int → T × Int) (at_ : Nat → Nat × Nat) (hat : ∀ i j, at_ i = at_ j → i = j)
    (strips parts cells : Nat) (learn : Nat → (Nat → T) → T → T) (first next : Nat → (Cell → Held T) → Cell → Held T)
    (k : Nat) : ∀ n, Crews (floorPhases (strides e) (bandAt e fs l) previous code at_ strips parts cells learn first
      next n k) := by
  induction k with
  | zero => intro n; trivial
  | succ k ih =>
    intro n
    exact ⟨⟨_, plane_rows_own e he fs l n previous code at_ hat⟩, ⟨_, merge_own parts learn⟩, ih (n + 1)⟩

/-- The grantor's code reads no place of a part. -/
def Blind {T : Type} (h : (Cell → Held T) → Cell → Held T) : Prop := ∀ m m', Alike m m' → Alike (h m) (h m')

theorem row_blind {T : Type} (g : Strides) (bands : Nat → Band) (previous : Nat → Int) (n : Nat)
    (code : (Nat → T) → T → Contexts → Int → T × Int) (at_ : Nat → Nat × Nat) (j : Nat) :
    Blind (rowStep g bands previous n code at_ j) := by
  intro m m' h k hk
  have h1 : m (.strip j) = m' (.strip j) := h _ (by simp)
  have h2 : (fun i => (m (.value i)).value) = fun i => (m' (.value i)).value :=
    funext fun i => congrArg Held.value (h _ (by simp))
  have h3 : (fun c => (m (.model c)).state) = fun c => (m' (.model c)).state :=
    funext fun c => congrArg Held.state (h _ (by simp))
  have h4 : ∀ i, (m (.value i)).value = (m' (.value i)).value := fun i => congrFun h2 i
  unfold rowStep
  simp only [h1, h3, h4]
  split
  · simp only [h k hk]
  · exact h k hk

theorem run_blind {T : Type} (f : Nat → (Cell → Held T) → Cell → Held T) (hf : ∀ i, Blind (f i)) (l : List Nat) :
    Blind (run f l) := by
  induction l with
  | nil => intro m m' h; exact h
  | cons i l ih => intro m m' h; exact ih _ _ (hf i _ _ h)

theorem floor_parts {T : Type} (g : Strides) (bands : Nat → Band) (previous : Nat → Int)
    (code : (Nat → T) → T → Contexts → Int → T × Int) (at_ : Nat → Nat × Nat) (strips cells : Nat)
    (learn : Nat → (Nat → T) → T → T) (first next : Nat → (Cell → Held T) → Cell → Held T)
    (hfirst : ∀ n, Blind (first n)) (hnext : ∀ n, Blind (next n)) (parts parts' : Nat) (hp : 0 < parts)
    (hp' : 0 < parts') (k : Nat) : ∀ n m m', Alike m m' →
      Alike (oneThread (floorPhases g bands previous code at_ strips parts cells learn first next n k) m)
        (oneThread (floorPhases g bands previous code at_ strips parts' cells learn first next n k) m') := by
  induction k with
  | zero => intro n m m' h; exact h
  | succ k ih =>
    intro n m m' h
    simp only [floorPhases, oneThread]
    refine ih _ _ _ (hnext n _ _ ?_)
    have h1 := run_blind _ (row_blind g bands previous n code at_) (inOrder (fun _ => 63) strips) _ _ (hfirst n _ _ h)
    generalize run (rowStep g bands previous n code at_) (inOrder (fun _ => 63) strips) (first n m) = a at h1 ⊢
    generalize run (rowStep g bands previous n code at_) (inOrder (fun _ => 63) strips) (first n m') = b at h1 ⊢
    have h2 : Alike (partsBegun a) (partsBegun b) := by
      intro k hk
      cases k with
      | part p => exact absurd rfl (hk p)
      | _ => exact h1 _ (by simp)
    intro k hk
    rw [merge_alike parts cells hp learn (partsBegun a) (fun _ => rfl) k hk,
      merge_alike parts' cells hp' learn (partsBegun b) (fun _ => rfl) k hk]
    have h3 : (fun j => (partsBegun a (.strip j)).state) = fun j => (partsBegun b (.strip j)).state :=
      funext fun j => congrArg Held.state (h2 _ (by simp))
    cases k with
    | part p => exact absurd rfl (hk p)
    | model c => simp only [merged, h2 (.model c) (by simp), h3]
    | value i => exact h2 _ hk
    | strip j => exact h2 _ hk

/-- **A floor has one code.** Two runs of a floor take any two counts of workers, of parts and of places in the ring,
and any order of the steps. Each value, each strip with its bytes, and each cell of the model come out alike. -/
theorem floor_alike {T : Type} (e : Axes) (he : e.Full) (fs l : Nat) (previous : Nat → Int)
    (code : (Nat → T) → T → Contexts → Int → T × Int) (at_ : Nat → Nat × Nat) (hat : ∀ i j, at_ i = at_ j → i = j)
    (strips cells rounds : Nat) (learn : Nat → (Nat → T) → T → T)
    (first next : Nat → (Cell → Held T) → Cell → Held T) (hfirst : ∀ n, Blind (first n)) (hnext : ∀ n, Blind (next n))
    (lanes lanes' shift shift' parts parts' : Nat) (hp : 0 < parts) (hp' : 0 < parts') (s s' t t' : Sys Cell (Held T))
    (hs : Quiet lanes shift s) (hs' : Quiet lanes' shift' s') (hm : Alike s.mem s'.mem)
    (h : Ran lanes shift (floorPhases (strides e) (bandAt e fs l) previous code at_ strips parts cells learn first next
      0 rounds) s t)
    (h' : Ran lanes' shift' (floorPhases (strides e) (bandAt e fs l) previous code at_ strips parts' cells learn first
      next 0 rounds) s' t')
    (ht : t.refused = false) (ht' : t'.refused = false) : Alike t.mem t'.mem := by
  rw [phases_alike h (floor_crews e he fs l previous code at_ hat strips parts cells learn first next rounds 0) hs ht,
    phases_alike h' (floor_crews e he fs l previous code at_ hat strips parts' cells learn first next rounds 0) hs' ht']
  exact floor_parts _ _ previous code at_ strips cells learn first next hfirst hnext parts parts' hp hp' rounds 0 _ _ hm

/-! ## The memory order -/

open EmbeddedTypes.RC11

/-- The hand from the grantor to a worker, and from a worker to the grantor. Thread 1 writes the data, then moves the
stamp by the compare-and-swap of `embed_ticket_ring_push` or `embed_ticket_ring_release`. Thread 2 reads the stamp, as
`ticket_order_stamp` does, then the data. Location 0 is the stamp, and location 1 is the data. -/
def hand (swap look : Mode) : List Event :=
  [init 0, init 1, wr 1 1 1 .rlx, upd 1 0 1 swap (.swapIf 0 1), rd 2 0 look, rd 2 1 .rlx]

/-- The bad outcome: the new stamp and the old data. -/
def handBad : List (Nat × Nat) := [(4, 1), (5, 0)]

/-- A worker writes a value, and releases its place. The grantor reads the release, and pushes a job of the next run
at another place, location 2. A second worker reads that push, then the value. -/
def chain (swap look : Mode) : List Event :=
  [init 0, init 1, init 2, wr 1 1 1 .rlx, upd 1 0 1 swap (.swapIf 0 1), rd 2 0 look, upd 2 2 1 swap (.swapIf 0 1),
    rd 3 2 look, rd 3 1 .rlx]

def chainBad : List (Nat × Nat) := [(5, 1), (7, 1), (8, 0)]

theorem hand_forbidden : forbidden (hand .acqRel .acq) handBad = true ∧ runs (hand .acqRel .acq) = true ∧
    valuesExact (hand .acqRel .acq) = true := by decide +kernel

/-- With relaxed order the bad outcome is an execution. The coder thus needs the order of embedded_types. -/
theorem hand_relaxed_allowed : allowed (hand .rlx .acq) handBad = true ∧ allowed (hand .acqRel .rlx) handBad = true := by
  decide +kernel

theorem chain_forbidden : forbidden (chain .acqRel .acq) chainBad = true ∧ runs (chain .acqRel .acq) = true ∧
    valuesExact (chain .acqRel .acq) = true := by decide +kernel

theorem chain_relaxed_allowed : allowed (chain .rlx .acq) chainBad = true := by decide +kernel

end NoiseCatalog.Workers
