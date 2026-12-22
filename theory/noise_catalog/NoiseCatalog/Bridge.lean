/-
orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
-/
import NoiseCatalog.Head

/-!
# The bridges back to a parent's file

A bridge keeps a file less its holes, and the crystal gives the bytes of the holes. The writer lays the two together
again. This file models the layout loops of the FITS, TIFF and DICOM writers. The words of a set come from a file, and
each difference here thus wraps at 64 bits as the C does.

- `laid_cut`: a file less its holes, with the holes' bytes put back, is the file.
- `play_moves`: the copies of a layout loop leave the laid file in the cell, for any bytes that the cell had.
- `tiff_inside`, `fits_inside` and `dicom_inside`: for any words, each copy stays inside its source and its cell. That
  covers the copies before a refusal.
- `tiff_back`, `fits_back` and `dicom_back`: the writer takes the set that the reader makes, and the file comes back.
- `turn_back`: the byte order and the sign bit of a FITS word come back from its element.
- `outside_same`: before the chunks are back, each byte outside the holes is the file's own.
- `tiff_unchecked`, `fits_unchecked` and `dicom_unchecked`: witnesses of the three faults. Each loop without its new
  test makes a copy past its bytes.

The model takes three things as given. A walk of the FITS headers answers yes or no. The DICOM frame coder stays in the
room that it gets. The TIFF chunks go back into the holes that the table names.
-/

namespace NoiseCatalog.Bridge

open NoiseCatalog.Head

/-! ## Words -/

/-- The difference of two words in C. -/
def less (a b : Nat) : Nat := (a + word - b) % word

theorem less_sub (a b : Nat) (ha : a < word) (h : b ≤ a) : less a b = a - b := by
  unfold less
  have h1 : a + word - b = (a - b) + word := by omega
  rw [h1, Nat.add_mod_right, Nat.mod_eq_of_lt (by omega)]

/-! ## A file and its holes -/

/-- Each hole's gap from the hole before it, and its count of bytes. -/
abbrev Holes := List (Nat × Nat)

/-- The same with the bytes of each hole. -/
abbrev Pieces := List (Nat × List Nat)

def span : Holes → Nat
  | [] => 0
  | h :: hs => h.1 + h.2 + span hs

/-- The bytes of a file outside its holes. -/
def cut : Holes → List Nat → List Nat
  | [], f => f
  | h :: hs, f => f.take h.1 ++ cut hs (f.drop (h.1 + h.2))

/-- The bytes of a file in its holes. -/
def pieces : Holes → List Nat → Pieces
  | [], _ => []
  | h :: hs, f => (h.1, (f.drop h.1).take h.2) :: pieces hs (f.drop (h.1 + h.2))

/-- The kept bytes with each piece in its hole. -/
def laid : Pieces → List Nat → List Nat
  | [], k => k
  | p :: ps, k => k.take p.1 ++ (p.2 ++ laid ps (k.drop p.1))

def gaps : Pieces → Nat
  | [] => 0
  | p :: ps => p.1 + gaps ps

def filled : Pieces → Nat
  | [] => 0
  | p :: ps => p.2.length + filled ps

theorem laid_cut (hs : Holes) (f : List Nat) (h : span hs ≤ f.length) : laid (pieces hs f) (cut hs f) = f := by
  induction hs generalizing f with
  | nil => rfl
  | cons a hs ih =>
    simp only [span] at h
    have hl : (f.take a.1).length = a.1 := by rw [List.length_take]; omega
    have hr := ih (f.drop (a.1 + a.2)) (by rw [List.length_drop]; omega)
    simp only [pieces, cut, laid, List.take_left' hl, List.drop_left' hl, hr]
    rw [← List.drop_drop, List.take_append_drop, List.take_append_drop]

theorem pieces_sum (hs : Holes) (f : List Nat) (h : span hs ≤ f.length) :
    gaps (pieces hs f) ≤ (cut hs f).length ∧ (cut hs f).length + filled (pieces hs f) = f.length := by
  induction hs generalizing f with
  | nil => simp [pieces, cut, gaps, filled]
  | cons a hs ih =>
    simp only [span] at h
    obtain ⟨h1, h2⟩ := ih (f.drop (a.1 + a.2)) (by rw [List.length_drop]; omega)
    rw [List.length_drop] at h2
    simp only [pieces, cut, gaps, filled, List.length_append, List.length_take, List.length_drop]
    omega

/-! ## The copies of a layout loop -/

/-- A copy of kept bytes, or of bytes from elsewhere: a slice, a frame or zeros. -/
inductive Move where
  | kept (source place count : Nat)
  | own (place : Nat) (bytes : List Nat)

/-- A copy inside `room` kept bytes and a cell of `whole`. -/
def Move.Inside (room whole : Nat) : Move → Prop
  | .kept source place count => source + count ≤ room ∧ place + count ≤ whole
  | .own place bytes => place + bytes.length ≤ whole

/-- A cell after `bytes` went in at `place`. -/
def splice (cell : List Nat) (place : Nat) (bytes : List Nat) : List Nat :=
  cell.take place ++ (bytes ++ cell.drop (place + bytes.length))

def Move.apply (k cell : List Nat) : Move → List Nat
  | .kept source place count => splice cell place ((k.drop source).take count)
  | .own place bytes => splice cell place bytes

def play (k : List Nat) : List Move → List Nat → List Nat
  | [], cell => cell
  | m :: ms, cell => play k ms (m.apply k cell)

theorem splice_length (cell : List Nat) (place : Nat) (bytes : List Nat) (h : place + bytes.length ≤ cell.length) :
    (splice cell place bytes).length = cell.length := by
  simp only [splice, List.length_append, List.length_take, List.length_drop]
  omega

theorem splice_take (cell : List Nat) (place : Nat) (bytes : List Nat) (h : place ≤ cell.length) :
    (splice cell place bytes).take (place + bytes.length) = cell.take place ++ bytes := by
  unfold splice
  rw [← List.append_assoc]
  apply List.take_left'
  rw [List.length_append, List.length_take]
  omega

/-- The copies of a loop with no fault: each gap and its piece in turn, then the rest of the file. -/
def moves (whole : Nat) : Pieces → Nat → Nat → List Move
  | [], taken, out => [.kept taken out (whole - out)]
  | p :: ps, taken, out =>
    .kept taken out p.1 :: .own (out + p.1) p.2 :: moves whole ps (taken + p.1) (out + p.1 + p.2.length)

theorem chunk_kept (k parts : List Nat) (source count : Nat) (h : source + count ≤ k.length) :
    ((k ++ parts).drop source).take count = (k.drop source).take count := by
  rw [List.drop_append_of_le_length (by omega), List.take_append_of_le_length (by rw [List.length_drop]; omega)]

theorem play_moves (k parts : List Nat) (whole : Nat) (ps : Pieces) (taken out : Nat) (cell : List Nat)
    (hc : cell.length = whole) (ho : out ≤ whole) (hg : taken + gaps ps ≤ k.length)
    (hs : out + filled ps + k.length = whole + taken) :
    play (k ++ parts) (moves whole ps taken out) cell = cell.take out ++ laid ps (k.drop taken) := by
  induction ps generalizing taken out cell with
  | nil =>
    simp only [gaps, filled] at hg hs
    have hl : (k.drop taken).length = whole - out := by rw [List.length_drop]; omega
    have hd : cell.drop (out + (whole - out)) = [] := List.drop_eq_nil_of_le (by omega)
    simp only [moves, play, Move.apply, laid]
    rw [chunk_kept k parts taken (whole - out) (by omega), List.take_of_length_le (by omega)]
    simp only [splice, hl, hd, List.append_nil]
  | cons p ps ih =>
    simp only [gaps, filled] at hg hs
    have hl : ((k.drop taken).take p.1).length = p.1 := by rw [List.length_take, List.length_drop]; omega
    have h1 : (splice cell out ((k.drop taken).take p.1)).length = whole := by
      rw [splice_length _ _ _ (by omega), hc]
    have t1 := splice_take cell out ((k.drop taken).take p.1) (by omega)
    rw [hl] at t1
    have h2 : (splice (splice cell out ((k.drop taken).take p.1)) (out + p.1) p.2).length = whole := by
      rw [splice_length _ _ _ (by omega), h1]
    have t2 := splice_take (splice cell out ((k.drop taken).take p.1)) (out + p.1) p.2 (by omega)
    simp only [moves, play, Move.apply]
    rw [chunk_kept k parts taken p.1 (by omega), ih _ _ _ h2 (by omega) (by omega) (by omega), t2, t1]
    simp only [laid, List.drop_drop, List.append_assoc]

/-! ## TIFF: the table of holes -/

/-- `tiff_number_get`: 10 bytes at most. It takes a number with idle bytes too. -/
def loose : Nat → List Nat → Option (Nat × List Nat)
  | 0, _ => none
  | _ + 1, [] => none
  | n + 1, b :: bs => if b < 128 then some (b, bs) else (loose n bs).map (fun r => (b % 128 + 128 * r.1, r.2))

def number (bs : List Nat) : Option (Nat × List Nat) := (loose 10 bs).map (fun r => (r.1 % word, r.2))

theorem loose_put (n v : Nat) (rest : List Nat) (h : v < 128 ^ (n + 1)) :
    loose (n + 1) (put (n + 1) v ++ rest) = some (v, rest) := by
  induction n generalizing v with
  | zero =>
    have hv : v < 128 := by simpa using h
    simp [put, loose, hv]
  | succ n ih =>
    rw [put]
    split
    · rename_i hv
      simp [loose, hv]
    · have hd : v / 128 < 128 ^ (n + 1) := by
        rw [Nat.pow_succ] at h
        omega
      have hb : ¬ (v % 128 + 128 < 128) := by omega
      rw [List.cons_append, loose, ite_eq_right hb, ih _ hd]
      simp only [Option.map_some, Option.some.injEq, Prod.mk.injEq, and_true]
      omega

theorem number_put (v : Nat) (rest : List Nat) (h : v < word) : number (put 10 v ++ rest) = some (v, rest) := by
  have h1 : word ≤ 128 ^ 10 := by decide
  unfold number
  rw [loose_put 9 v rest (Nat.lt_of_lt_of_le h h1), Option.map_some, Nat.mod_eq_of_lt h]

theorem loose_rest (n v : Nat) (bs rest : List Nat) (h : loose n bs = some (v, rest)) : rest.length ≤ bs.length := by
  induction n generalizing v bs with
  | zero => simp [loose] at h
  | succ n ih =>
    cases bs with
    | nil => simp [loose] at h
    | cons b bs =>
      rw [loose] at h
      split at h
      · simp only [Option.some.injEq, Prod.mk.injEq] at h
        rw [← h.2, List.length_cons]
        omega
      · cases hr : loose n bs with
        | none => simp [hr] at h
        | some r =>
          simp only [hr, Option.map_some, Option.some.injEq, Prod.mk.injEq] at h
          have := ih r.1 bs (by rw [hr, ← h.2])
          rw [List.length_cons]
          omega

/-- `tiff_hole_table`, after its count. -/
def putHoles : Holes → List Nat
  | [] => []
  | h :: hs => put 10 h.1 ++ (put 10 h.2 ++ putHoles hs)

def readHoles : Nat → List Nat → Option (Holes × List Nat)
  | 0, bs => some ([], bs)
  | n + 1, bs =>
    (number bs).bind fun g => (number g.2).bind fun b => (readHoles n b.2).map fun r => ((g.1, b.1) :: r.1, r.2)

theorem readHoles_put (hs : Holes) (rest : List Nat) (h : ∀ a ∈ hs, a.1 < word ∧ a.2 < word) :
    readHoles hs.length (putHoles hs ++ rest) = some (hs, rest) := by
  induction hs with
  | nil => rfl
  | cons a hs ih =>
    have ha := h a (by simp)
    simp only [List.length_cons, putHoles, readHoles, List.append_assoc, number_put _ _ ha.1, number_put _ _ ha.2,
      Option.bind_some, ih (fun x hx => h x (by simp [hx])), Option.map_some]

theorem put_some (n v : Nat) : 1 ≤ (put (n + 1) v).length := by
  rw [put]
  split <;> simp

theorem putHoles_length (hs : Holes) : hs.length ≤ (putHoles hs).length := by
  induction hs with
  | nil => simp
  | cons a hs ih =>
    have h1 : 1 ≤ (put 10 a.1).length := put_some 9 a.1
    simp only [putHoles, List.length_cons, List.length_append]
    omega

/-- The table of a member's side bytes, and the bytes after it. -/
def table (bytes : List Nat) : Option (Holes × List Nat) :=
  (number bytes).bind fun c => if c.1 ≤ bytes.length then readHoles c.1 c.2 else none

theorem table_put (hs : Holes) (rest : List Nat) (hn : hs.length < word) (h : ∀ a ∈ hs, a.1 < word ∧ a.2 < word) :
    table (put 10 hs.length ++ (putHoles hs ++ rest)) = some (hs, rest) := by
  have hl := putHoles_length hs
  unfold table
  rw [number_put _ _ hn, Option.bind_some, ite_eq_left (by simp only [List.length_append]; omega), readHoles_put _ _ h]

/-! ## TIFF: the layout loop -/

/-- The first pass: the sum of the holes, or none where it passes the file. -/
def total (whole : Nat) : Holes → Nat → Option Nat
  | [], sum => some sum
  | h :: hs, sum => if h.2 ≤ whole ∧ sum ≤ less whole h.2 then total whole hs (sum + h.2) else none

/-- The bytes of the holes. -/
def holed : Holes → Nat
  | [] => 0
  | h :: hs => h.2 + holed hs

theorem total_sum (whole : Nat) (hw : whole < word) (hs : Holes) (sum all : Nat) (h0 : sum ≤ whole)
    (h : total whole hs sum = some all) : all = sum + holed hs ∧ all ≤ whole := by
  induction hs generalizing sum with
  | nil =>
    simp only [total, Option.some.injEq] at h
    simp only [holed]
    omega
  | cons a hs ih =>
    rw [total] at h
    split at h
    · rename_i hc
      rw [less_sub _ _ hw hc.1] at hc
      have := ih (sum + a.2) (by omega) h
      simp only [holed]
      omega
    · simp at h

theorem total_takes (whole : Nat) (hw : whole < word) (hs : Holes) (sum : Nat) (h : sum + holed hs ≤ whole) :
    total whole hs sum = some (sum + holed hs) := by
  induction hs generalizing sum with
  | nil => rfl
  | cons a hs ih =>
    simp only [holed] at h
    have h1 : a.2 ≤ whole := by omega
    rw [total, less_sub _ _ hw h1, ite_eq_left ⟨h1, by omega⟩, ih _ (by omega)]
    simp only [holed, Option.some.injEq]
    omega

/-- The second pass of `tiff_member_laid`: its copies, and whether it ends. `guard` is the test of a gap against the
kept bytes, which the loop once lacked. -/
def tiffLoop (guard : Bool) (kept whole : Nat) : Holes → Nat → Nat → List Move × Bool
  | [], taken, out => ([.kept taken out (less whole out)], true)
  | h :: hs, taken, out =>
    if (guard = true → h.1 ≤ less kept taken) ∧ h.1 ≤ less whole out ∧ h.2 ≤ less (less whole out) h.1 then
      let r := tiffLoop guard kept whole hs (taken + h.1) (out + h.1 + h.2)
      (.kept taken out h.1 :: .own (out + h.1) (List.replicate h.2 0) :: r.1, r.2)
    else ([], false)

/-- `tiff_member_laid` after its table, for `room` bytes behind the table. -/
def tiffLaid (guard : Bool) (whole room : Nat) (hs : Holes) : List Move × Bool :=
  match total whole hs 0 with
  | none => ([], false)
  | some all => if less whole all ≤ room then tiffLoop guard (less whole all) whole hs 0 0 else ([], false)

theorem tiffLoop_inside (kept whole : Nat) (hw : whole < word) (hk : kept ≤ whole) (hs : Holes) (taken out : Nat)
    (h1 : taken ≤ kept) (h2 : out ≤ whole) (h3 : out + holed hs + kept = whole + taken) :
    ∀ m ∈ (tiffLoop true kept whole hs taken out).1, m.Inside kept whole := by
  induction hs generalizing taken out with
  | nil =>
    simp only [holed] at h3
    intro m hm
    simp only [tiffLoop, List.mem_singleton] at hm
    subst hm
    simp only [Move.Inside, less_sub _ _ hw h2]
    omega
  | cons a hs ih =>
    simp only [holed] at h3
    intro m hm
    rw [tiffLoop] at hm
    split at hm
    · rename_i hc
      obtain ⟨c1, c2, c3⟩ := hc
      have c1 := c1 rfl
      rw [less_sub kept taken (by omega) h1] at c1
      rw [less_sub whole out hw h2] at c2 c3
      rw [less_sub (whole - out) a.1 (by omega) c2] at c3
      simp only [List.mem_cons] at hm
      rcases hm with rfl | rfl | hm
      · simp only [Move.Inside]
        omega
      · simp only [Move.Inside, List.length_replicate]
        omega
      · exact ih (taken + a.1) (out + a.1 + a.2) (by omega) (by omega) (by omega) m hm
    · simp at hm

/-- For any table and any size, each copy of the TIFF layout stays inside the side bytes and the file's cell. -/
theorem tiff_inside (whole room : Nat) (hw : whole < word) (hs : Holes) :
    ∀ m ∈ (tiffLaid true whole room hs).1, m.Inside room whole := by
  intro m hm
  unfold tiffLaid at hm
  split at hm
  · simp at hm
  · rename_i all ht
    obtain ⟨h1, h2⟩ := total_sum whole hw hs 0 all (by omega) ht
    rw [less_sub whole all hw h2] at hm
    split at hm
    · have := tiffLoop_inside (whole - all) whole hw (by omega) hs 0 0 (by omega) (by omega) (by omega) m hm
      cases m <;> simp only [Move.Inside] at this ⊢ <;> omega
    · simp at hm

/-- The bytes behind the table are no more than the member's own. -/
theorem readHoles_rest (n : Nat) (bs rest : List Nat) (hs : Holes) (h : readHoles n bs = some (hs, rest)) :
    rest.length ≤ bs.length := by
  have step : ∀ (bs : List Nat) (r : Nat × List Nat), number bs = some r → r.2.length ≤ bs.length := by
    intro bs r hr
    unfold number at hr
    cases hl : loose 10 bs with
    | none => simp [hl] at hr
    | some q =>
      simp only [hl, Option.map_some, Option.some.injEq] at hr
      rw [← hr]
      exact loose_rest 10 q.1 bs q.2 hl
  induction n generalizing bs hs with
  | zero =>
    simp only [readHoles, Option.some.injEq, Prod.mk.injEq] at h
    rw [h.2]
    exact Nat.le_refl _
  | succ n ih =>
    rw [readHoles] at h
    cases hg : number bs with
    | none => simp [hg] at h
    | some g =>
      cases hb : number g.2 with
      | none => simp [hg, hb] at h
      | some b =>
        cases hr : readHoles n b.2 with
        | none => simp [hg, hb, hr] at h
        | some r =>
          simp only [hg, hb, hr, Option.bind_some, Option.map_some, Option.some.injEq, Prod.mk.injEq] at h
          have h1 := step bs g hg
          have h2 := step g.2 b hb
          have h3 := ih b.2 r.1 (by rw [hr, ← h.2])
          omega

/-! ## TIFF: the file comes back -/

/-- The holes with zeros in them, as the layout leaves them. -/
def blank (hs : Holes) : Pieces := hs.map fun h => (h.1, List.replicate h.2 0)

theorem blank_sum (hs : Holes) : filled (blank hs) = holed hs ∧ gaps (blank hs) + holed hs = span hs := by
  induction hs with
  | nil => exact ⟨rfl, rfl⟩
  | cons a hs ih =>
    simp only [blank, List.map_cons, filled, gaps, holed, span, List.length_replicate] at ih ⊢
    omega

theorem cut_length (hs : Holes) (f : List Nat) (h : span hs ≤ f.length) :
    (cut hs f).length + holed hs = f.length := by
  induction hs generalizing f with
  | nil => rfl
  | cons a hs ih =>
    simp only [span] at h
    have := ih (f.drop (a.1 + a.2)) (by rw [List.length_drop]; omega)
    rw [List.length_drop] at this
    simp only [cut, holed, List.length_append, List.length_take]
    omega

theorem tiffLoop_takes (kept whole : Nat) (hw : whole < word) (hk : kept ≤ whole) (hs : Holes) (taken out : Nat)
    (h1 : taken + gaps (blank hs) ≤ kept) (h2 : out + span hs ≤ whole) :
    tiffLoop true kept whole hs taken out = (moves whole (blank hs) taken out, true) := by
  induction hs generalizing taken out with
  | nil =>
    simp only [span] at h2
    simp only [tiffLoop, blank, List.map_nil, moves, less_sub _ _ hw (show out ≤ whole by omega)]
  | cons a hs ih =>
    simp only [span] at h2
    simp only [blank, List.map_cons, gaps] at h1
    have hr := ih (taken + a.1) (out + a.1 + a.2) (by simp only [blank]; omega) (by omega)
    have c : (true = true → a.1 ≤ less kept taken) ∧ a.1 ≤ less whole out ∧ a.2 ≤ less (less whole out) a.1 := by
      rw [less_sub kept taken (by omega) (by omega), less_sub whole out hw (by omega),
        less_sub (whole - out) a.1 (by omega) (by omega)]
      omega
    rw [tiffLoop, ite_eq_left c, hr]
    simp only [blank, List.map_cons, moves, List.length_replicate]

/-- The writer takes the table of a file's own holes. The cell then has the file with zeros in the holes. -/
theorem tiff_laid_back (hs : Holes) (f parts cell : List Nat) (hf : f.length < word) (h : span hs ≤ f.length)
    (hc : cell.length = f.length) :
    (tiffLaid true f.length (cut hs f ++ parts).length hs).2 = true ∧
      play (cut hs f ++ parts) (tiffLaid true f.length (cut hs f ++ parts).length hs).1 cell =
        laid (blank hs) (cut hs f) := by
  have hl := cut_length hs f h
  obtain ⟨b1, b2⟩ := blank_sum hs
  have hk : less f.length (0 + holed hs) = (cut hs f).length := by
    rw [less_sub _ _ hf (by omega)]
    omega
  unfold tiffLaid
  rw [total_takes _ hf hs 0 (by omega)]
  simp only [hk]
  rw [ite_eq_left (by rw [List.length_append]; omega),
    tiffLoop_takes _ _ hf (by omega) hs 0 0 (by omega) (by omega)]
  refine ⟨rfl, ?_⟩
  simp only []
  rw [play_moves _ parts _ _ _ _ _ hc (by omega) (by omega) (by omega)]
  simp

/-- The chunks go back, each into its hole. -/
def fill : Pieces → Nat → List Nat → List Nat
  | [], _, cell => cell
  | p :: ps, place, cell => fill ps (place + p.1 + p.2.length) (splice cell (place + p.1) p.2)

theorem fill_laid (hs : Holes) (f front : List Nat) (h : span hs ≤ f.length) :
    fill (pieces hs f) front.length (front ++ laid (blank hs) (cut hs f)) = front ++ f := by
  induction hs generalizing f front with
  | nil => rfl
  | cons a hs ih =>
    simp only [span] at h
    have hl : (f.take a.1).length = a.1 := by rw [List.length_take]; omega
    have hr : ((f.drop a.1).take a.2).length = a.2 := by rw [List.length_take, List.length_drop]; omega
    have hi := ih (f.drop (a.1 + a.2)) (front ++ f.take a.1 ++ (f.drop a.1).take a.2)
      (by rw [List.length_drop]; omega)
    have hp : (front ++ f.take a.1).length = front.length + a.1 := by rw [List.length_append, hl]
    simp only [blank, List.map_cons, cut, pieces, laid, fill, List.take_left' hl, List.drop_left' hl]
    have hs1 : splice (front ++ (f.take a.1 ++ (List.replicate a.2 0 ++
        laid (List.map (fun h => (h.1, List.replicate h.2 0)) hs) (cut hs (f.drop (a.1 + a.2))))))
        (front.length + a.1) ((f.drop a.1).take a.2) =
        front ++ f.take a.1 ++ (f.drop a.1).take a.2 ++ laid (blank hs) (cut hs (f.drop (a.1 + a.2))) := by
      unfold splice
      rw [hr, ← List.append_assoc front, List.take_left' hp, ← List.drop_drop, List.drop_left' hp,
        List.drop_left' List.length_replicate, ← List.append_assoc (front ++ f.take a.1)]
      rfl
    rw [hs1]
    simp only [List.length_append, hl, hr] at hi ⊢
    rw [hi, ← List.drop_drop]
    simp only [List.append_assoc, List.take_append_drop]

/-- A TIFF file comes back from its side bytes and its chunks, whatever the cell had before. -/
theorem tiff_back (hs : Holes) (f parts cell : List Nat) (hf : f.length < word) (hn : hs.length < word)
    (h : span hs ≤ f.length) (hc : cell.length = f.length) :
    table (put 10 hs.length ++ (putHoles hs ++ (cut hs f ++ parts))) = some (hs, cut hs f ++ parts) ∧
      (tiffLaid true f.length (cut hs f ++ parts).length hs).2 = true ∧
      fill (pieces hs f) 0
        (play (cut hs f ++ parts) (tiffLaid true f.length (cut hs f ++ parts).length hs).1 cell) = f := by
  have small : ∀ (hs : Holes), ∀ a ∈ hs, a.1 + a.2 ≤ span hs := by
    intro hs
    induction hs with
    | nil => simp
    | cons b hs ih =>
      intro a ha
      simp only [span]
      rcases List.mem_cons.mp ha with rfl | ha
      · omega
      · have := ih a ha
        omega
  obtain ⟨h1, h2⟩ := tiff_laid_back hs f parts cell hf h hc
  refine ⟨table_put hs _ hn (fun a ha => ?_), h1, ?_⟩
  · have := small hs a ha
    omega
  · rw [h2]
    simpa using fill_laid hs f [] h

/-- Whether a place lies in a hole. -/
def InHole : Holes → Nat → Prop
  | [], _ => False
  | h :: hs, i => (h.1 ≤ i ∧ i < h.1 + h.2) ∨ (h.1 + h.2 ≤ i ∧ InHole hs (i - (h.1 + h.2)))

/-- Each byte outside the holes is the file's own before its chunks are back. The writer parses the IFDs from there. -/
theorem outside_same (hs : Holes) (f : List Nat) (h : span hs ≤ f.length) (i : Nat) (hi : ¬ InHole hs i) :
    (laid (blank hs) (cut hs f))[i]? = f[i]? := by
  induction hs generalizing f i with
  | nil => rfl
  | cons a hs ih =>
    simp only [span] at h
    simp only [InHole, not_or, not_and] at hi
    have hl : (f.take a.1).length = a.1 := by rw [List.length_take]; omega
    simp only [blank, List.map_cons, cut, laid, List.take_left' hl, List.drop_left' hl]
    by_cases h1 : i < a.1
    · rw [List.getElem?_append_left (by omega), List.getElem?_take_of_lt h1]
    · have h2 : a.1 + a.2 ≤ i := by
        have := hi.1
        omega
      have hr := ih (f.drop (a.1 + a.2)) (by rw [List.length_drop]; omega) (i - (a.1 + a.2)) (hi.2 h2)
      rw [List.getElem?_append_right (by omega), List.getElem?_append_right (by rw [List.length_replicate]; omega),
        List.length_replicate, hl, Nat.sub_sub]
      simp only [blank] at hr
      rw [hr, List.getElem?_drop, Nat.add_sub_cancel' h2]

/-! ## FITS -/

/-- A leaf's place, the bytes of its slice in the file's order, and the answer of the walk of the headers. -/
structure Leaf where
  target : Nat
  slice : List Nat
  walked : Bool

/-- `fits_shard_leaf` over plain leaves, then `fits_shard_ended`. `guard` is the test of a place against the file's
size, which the loop once lacked. -/
def fitsLoop (guard : Bool) (whole literal : Nat) : List Leaf → Nat → Nat → List Move × Bool
  | [], taken, out =>
    if (taken + less whole out) % word = literal then ([.kept taken out (less whole out)], true) else ([], false)
  | l :: ls, taken, out =>
    if out ≤ l.target ∧ (guard = true → l.target ≤ whole) ∧ less l.target out ≤ less literal taken ∧
        l.slice.length ≤ less whole l.target then
      let r := if l.walked then
          fitsLoop guard whole literal ls (taken + less l.target out) (l.target + l.slice.length)
        else ([], false)
      (.kept taken out (less l.target out) :: .own (out + less l.target out) l.slice :: r.1, r.2)
    else ([], false)

/-- For any places, sizes and answers, each copy of the FITS writer stays inside the side bytes and the file's cell. -/
theorem fits_inside (whole literal : Nat) (hw : whole < word) (hl : literal < word) (ls : List Leaf) (taken out : Nat)
    (h1 : taken ≤ literal) (h2 : out ≤ whole) :
    ∀ m ∈ (fitsLoop true whole literal ls taken out).1, m.Inside literal whole := by
  induction ls generalizing taken out with
  | nil =>
    intro m hm
    rw [fitsLoop, less_sub _ _ hw h2] at hm
    split at hm
    · rename_i hc
      simp only [List.mem_singleton] at hm
      subst hm
      have hs : taken + (whole - out) < word + literal := by omega
      have : taken + (whole - out) = literal := by
        by_cases hx : taken + (whole - out) < word
        · rwa [Nat.mod_eq_of_lt hx] at hc
        · have hy : taken + (whole - out) = (taken + (whole - out) - word) + word := by omega
          rw [hy, Nat.add_mod_right, Nat.mod_eq_of_lt (by omega)] at hc
          omega
      simp only [Move.Inside]
      omega
    · simp at hm
  | cons l ls ih =>
    intro m hm
    rw [fitsLoop] at hm
    split at hm
    · rename_i hc
      obtain ⟨c1, c2, c3, c4⟩ := hc
      have c2 := c2 rfl
      rw [less_sub l.target out (by omega) c1] at hm c3
      rw [less_sub literal taken hl h1] at c3
      rw [less_sub whole l.target hw c2] at c4
      simp only [List.mem_cons] at hm
      rcases hm with rfl | rfl | hm
      · simp only [Move.Inside]
        omega
      · simp only [Move.Inside]
        omega
      · split at hm
        · exact ih _ _ (by omega) (by omega) m hm
        · simp at hm
    · simp at hm

/-- The leaves that a read of the file records, from the place `out`. -/
def leaves : Pieces → Nat → List Leaf
  | [], _ => []
  | p :: ps, out => ⟨out + p.1, p.2, true⟩ :: leaves ps (out + p.1 + p.2.length)

theorem fitsLoop_takes (whole literal : Nat) (hw : whole < word) (hl : literal < word) (ps : Pieces) (taken out : Nat)
    (hg : taken + gaps ps ≤ literal) (hs : out + filled ps + literal = whole + taken) :
    fitsLoop true whole literal (leaves ps out) taken out = (moves whole ps taken out, true) := by
  induction ps generalizing taken out with
  | nil =>
    simp only [gaps, filled] at hg hs
    have h1 : less whole out = whole - out := less_sub _ _ hw (by omega)
    have h2 : (taken + (whole - out)) % word = literal := by
      rw [show taken + (whole - out) = literal by omega, Nat.mod_eq_of_lt hl]
    simp only [leaves, fitsLoop, moves, h1, h2, ↓reduceIte]
  | cons p ps ih =>
    simp only [gaps, filled] at hg hs
    have e1 : less (out + p.1) out = p.1 := by
      rw [less_sub _ _ (by omega) (by omega)]
      omega
    have hr := ih (taken + p.1) (out + p.1 + p.2.length) (by omega) (by omega)
    have c : out ≤ out + p.1 ∧ (true = true → out + p.1 ≤ whole) ∧ less (out + p.1) out ≤ less literal taken ∧
        p.2.length ≤ less whole (out + p.1) := by
      rw [e1, less_sub literal taken hl (by omega), less_sub whole (out + p.1) hw (by omega)]
      omega
    rw [leaves, fitsLoop, ite_eq_left c, e1]
    simp only [↓reduceIte, hr, moves]

/-- A FITS file of plain images comes back from its side bytes and its slices, whatever the cell had before. -/
theorem fits_back (hs : Holes) (f cell : List Nat) (hf : f.length < word) (h : span hs ≤ f.length)
    (hc : cell.length = f.length) :
    (fitsLoop true f.length (cut hs f).length (leaves (pieces hs f) 0) 0 0).2 = true ∧
      play (cut hs f) (fitsLoop true f.length (cut hs f).length (leaves (pieces hs f) 0) 0 0).1 cell = f := by
  obtain ⟨h1, h2⟩ := pieces_sum hs f h
  rw [fitsLoop_takes _ _ hf (by omega) _ 0 0 (by omega) (by omega)]
  refine ⟨rfl, ?_⟩
  have hp := play_moves (cut hs f) [] f.length (pieces hs f) 0 0 cell hc (by omega) (by omega) (by omega)
  simpa [laid_cut hs f h] using hp

/-- An element's first byte with the bits of `flip` turned over. -/
def flipped (flip : Nat) : List Nat → List Nat
  | [] => []
  | b :: bs => (b ^^^ flip) :: bs

/-- `fits_turn` into elements: the flip on the first byte, then the bytes the other way around. -/
def toElement (flip : Nat) (bytes : List Nat) : List Nat := (flipped flip bytes).reverse

/-- `fits_turn` into the file's words: the flip on the last byte, then the bytes the other way around. -/
def toFile (flip : Nat) (bytes : List Nat) : List Nat := flipped flip bytes.reverse

theorem flipped_twice (flip : Nat) (bytes : List Nat) : flipped flip (flipped flip bytes) = bytes := by
  cases bytes with
  | nil => rfl
  | cons b bs => simp only [flipped, Nat.xor_assoc, Nat.xor_self, Nat.xor_zero]

/-- Each word of the file comes back from its element. -/
theorem turn_back (flip : Nat) (bytes : List Nat) : toFile flip (toElement flip bytes) = bytes := by
  rw [toFile, toElement, List.reverse_reverse, flipped_twice]

/-! ## DICOM -/

/-- `dicom_member_framed`: the bytes before the frame, the frame, and the bytes from `later` to the end. `frame` gives
the coded frame for a room, or none. The two tests under `guard` are new. -/
def dicomLoop (guard : Bool) (whole kept before later : Nat) (frame : Nat → Option (List Nat)) : List Move × Bool :=
  if before ≤ kept ∧ (guard = true → before ≤ whole) ∧ later ≤ kept then
    let after := kept - later
    let r : List Move × Bool :=
      if after ≤ (if guard then less whole before else whole) then
        match frame (less (less whole before) after) with
        | none => ([], false)
        | some bytes =>
          if (before + bytes.length + after) % word = whole then
            ([.own before bytes, .kept later (before + bytes.length) after], true)
          else ([.own before bytes], false)
      else ([], false)
    (.kept 0 0 before :: r.1, r.2)
  else ([], false)

/-- For any sizes, each copy of the DICOM writer stays inside the side bytes and the member's cell. `hf` says that the
coder stays in the room that it gets. -/
theorem dicom_inside (whole kept before later : Nat) (hw : whole < word) (frame : Nat → Option (List Nat))
    (hf : ∀ room bytes, frame room = some bytes → bytes.length ≤ room) :
    ∀ m ∈ (dicomLoop true whole kept before later frame).1, m.Inside kept whole := by
  intro m hm
  unfold dicomLoop at hm
  split at hm
  · rename_i hc
    obtain ⟨c1, c2, c3⟩ := hc
    have c2 := c2 rfl
    simp only [↓reduceIte, less_sub whole before hw c2] at hm
    rcases List.mem_cons.mp hm with rfl | hm
    · simp only [Move.Inside]
      omega
    · split at hm
      · rename_i ha
        rw [less_sub (whole - before) _ (by omega) ha] at hm
        split at hm
        · simp at hm
        · rename_i bytes hb
          have hr := hf _ _ hb
          split at hm
          · simp only [List.mem_cons, List.not_mem_nil, or_false] at hm
            rcases hm with rfl | rfl
            · simp only [Move.Inside]
              omega
            · simp only [Move.Inside]
              omega
          · simp only [List.mem_singleton] at hm
            subst hm
            simp only [Move.Inside]
            omega
      · simp at hm
  · simp at hm

/-- A DICOM member of a coded frame comes back. `recipe` is what the side bytes keep between its two parts. -/
theorem dicom_back (a bytes b recipe cell : List Nat) (frame : Nat → Option (List Nat))
    (hw : (a ++ (bytes ++ b)).length < word) (hf : frame bytes.length = some bytes)
    (hc : cell.length = (a ++ (bytes ++ b)).length) :
    (dicomLoop true (a ++ (bytes ++ b)).length (a ++ (recipe ++ b)).length a.length (a.length + recipe.length)
        frame).2 = true ∧
      play (a ++ (recipe ++ b)) (dicomLoop true (a ++ (bytes ++ b)).length (a ++ (recipe ++ b)).length a.length
        (a.length + recipe.length) frame).1 cell = a ++ (bytes ++ b) := by
  simp only [List.length_append] at hw hc
  have e1 : a.length + (recipe.length + b.length) - (a.length + recipe.length) = b.length := by omega
  have e2 : less (a.length + (bytes.length + b.length)) a.length = bytes.length + b.length := by
    rw [less_sub _ _ hw (by omega)]
    omega
  have e3 : less (bytes.length + b.length) b.length = bytes.length := by
    rw [less_sub _ _ (by omega) (by omega)]
    omega
  have e4 : (a.length + bytes.length + b.length) % word = a.length + (bytes.length + b.length) := by
    rw [Nat.mod_eq_of_lt (by omega)]
    omega
  have c1 : a.length ≤ a.length + (recipe.length + b.length) ∧
      (true = true → a.length ≤ a.length + (bytes.length + b.length)) ∧
      a.length + recipe.length ≤ a.length + (recipe.length + b.length) := by omega
  have c2 : b.length ≤ bytes.length + b.length := by omega
  have key : dicomLoop true (a ++ (bytes ++ b)).length (a ++ (recipe ++ b)).length a.length
      (a.length + recipe.length) frame = ([.kept 0 0 a.length, .own a.length bytes,
        .kept (a.length + recipe.length) (a.length + bytes.length) b.length], true) := by
    simp only [List.length_append]
    unfold dicomLoop
    rw [ite_eq_left c1]
    simp only [e1, e2, ↓reduceIte, c2, e3, hf, e4]
  rw [key]
  refine ⟨rfl, ?_⟩
  have s1 : ((a ++ (recipe ++ b)).drop 0).take a.length = a := by simp
  have s2 : ((a ++ (recipe ++ b)).drop (a.length + recipe.length)).take b.length = b := by
    rw [← List.append_assoc, List.drop_left' (by rw [List.length_append]), List.take_length]
  have t1 := splice_take cell 0 a (by omega)
  have l1 := splice_length cell 0 a (by omega)
  have t2 := splice_take (splice cell 0 a) a.length bytes (by omega)
  have l2 := splice_length (splice cell 0 a) a.length bytes (by omega)
  have t3 := splice_take (splice (splice cell 0 a) a.length bytes) (a.length + bytes.length) b (by omega)
  have l3 := splice_length (splice (splice cell 0 a) a.length bytes) (a.length + bytes.length) b (by omega)
  simp only [play, Move.apply, s1, s2]
  rw [Nat.zero_add] at t1
  rw [List.take_of_length_le (by omega), t2, t1] at t3
  rw [t3]
  simp

/-! ## The three faults -/

/-- Whether each copy stays inside, as a test. -/
def sound (room whole : Nat) (ms : List Move) : Bool :=
  ms.all fun
    | .kept source place count => decide (source + count ≤ room ∧ place + count ≤ whole)
    | .own place bytes => decide (place + bytes.length ≤ whole)

/-- A file of 20 bytes with holes of 0 and 15 keeps 5. A first gap of 15 fits the file and passes the kept bytes. -/
theorem tiff_unchecked : sound 5 20 (tiffLaid false 20 5 [(15, 0), (0, 15)]).1 = false ∧
    (tiffLaid true 20 5 [(15, 0), (0, 15)]).1.length = 0 := by decide

/-- A file that claims 1 byte, with its image at 8. -/
theorem fits_unchecked : sound 8 1 (fitsLoop false 1 8 [⟨8, [1, 2], true⟩] 0 0).1 = false ∧
    (fitsLoop true 1 8 [⟨8, [1, 2], true⟩] 0 0).1.length = 0 := by decide

/-- A member that claims 1 byte, with its frame at 8. -/
theorem dicom_unchecked : sound 9 1 (dicomLoop false 1 9 8 9 (fun _ => none)).1 = false ∧
    (dicomLoop true 1 9 8 9 (fun _ => none)).1.length = 0 := by decide

/-- The row of the check on the C (`tiff_bridge_check.c`): a file of 10 bytes with holes at 2 and 7. -/
theorem layout_row : cut [(2, 3), (2, 1)] [0, 1, 2, 3, 4, 5, 6, 7, 8, 9] = [0, 1, 5, 6, 8, 9] ∧
    put 10 2 ++ putHoles [(2, 3), (2, 1)] = [2, 2, 3, 2, 1] ∧
    laid (blank [(2, 3), (2, 1)]) [0, 1, 5, 6, 8, 9] = [0, 1, 0, 0, 0, 5, 6, 0, 8, 9] := by decide

end NoiseCatalog.Bridge
