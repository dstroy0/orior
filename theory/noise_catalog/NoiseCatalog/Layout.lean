import NoiseCatalog.Tower
import NoiseCatalog.Values

/-!
# The bands of a plane, and the plane whole

`tower_subband` and `kcr_context.c` cut a lifted plane into bands: a root, then the subbands of each floor, the coarse
floor first. This file proves what the coder asks of that layout.

1. `bands_cover` and `bands_apart`: each value of the plane lies in one band, and in one alone.
2. `parent_coded`: the parent of a value lies in a band of the floor above, inside its extents.
3. `plane_ordered`: each place that a context reads comes before its reader. The head codes its bands in raster
   order, and the strips code the large floors.

`plane_restores` joins them with Values.lean. A plane of any extents comes back, for any count of floors and any cut
between the head and the strips. Nothing about the parents stays open.
-/

namespace NoiseCatalog.Layout

open NoiseCatalog.Range NoiseCatalog.Program NoiseCatalog.Values
open NoiseCatalog.Tower (halve halved)

/-! ## The extents of the floors -/

/-- Four numbers on the axes t, z, y and x. -/
structure Axes where
  t : Nat
  z : Nat
  y : Nat
  x : Nat
  deriving DecidableEq, Repr

/-- The extents after `k` floors. -/
def floorOf (e : Axes) (k : Nat) : Axes := ⟨halved e.t k, halved e.z k, halved e.y k, halved e.x k⟩

/-- Each axis of `p` lies below the same axis of `e`. -/
def Axes.In (p e : Axes) : Prop := p.t < e.t ∧ p.z < e.z ∧ p.y < e.y ∧ p.x < e.x

/-- Each axis holds a value. -/
def Axes.Full (e : Axes) : Prop := 1 ≤ e.t ∧ 1 ≤ e.z ∧ 1 ≤ e.y ∧ 1 ≤ e.x

theorem halved_next (e k : Nat) : halved e (k + 1) = halve (halved e k) := by
  induction k generalizing e with
  | zero => rfl
  | succ k ih => exact ih (halve e)

theorem halved_full (e k : Nat) (h : 1 ≤ e) : 1 ≤ halved e k := by
  induction k with
  | zero => exact h
  | succ k ih => rw [halved_next]; unfold halve; omega

theorem floor_full (e : Axes) (k : Nat) (h : e.Full) : (floorOf e k).Full :=
  ⟨halved_full _ _ h.1, halved_full _ _ h.2.1, halved_full _ _ h.2.2.1, halved_full _ _ h.2.2.2⟩

theorem halved_falls (e j k : Nat) (h : j ≤ k) : halved e k ≤ halved e j := by
  induction k with
  | zero => rw [show j = 0 by omega]; exact Nat.le_refl _
  | succ k ih =>
    by_cases hj : j = k + 1
    · rw [hj]; exact Nat.le_refl _
    · have h1 := ih (by omega)
      rw [halved_next]
      rcases Nat.eq_zero_or_pos (halved e k) with h0 | h0
      · rw [h0]; exact Nat.zero_le _
      · unfold halve; omega

/-! ## A subband -/

/-- The first place of a subband on an axis of `n` values: the high half lies after the low half. -/
def origin (n : Nat) (high : Bool) : Nat := if high then halve n else 0

/-- The values of a subband on an axis. The low half is the longer one. An axis of one value holds it in its low. -/
def size (n : Nat) (high : Bool) : Nat := if high then n / 2 else halve n

/-- The bits of a subband's mask: t 1, z 2, y 4 and x 8. -/
def onT (m : Nat) : Bool := m % 2 == 1
def onZ (m : Nat) : Bool := m / 2 % 2 == 1
def onY (m : Nat) : Bool := m / 4 % 2 == 1
def onX (m : Nat) : Bool := m / 8 % 2 == 1

/-- `tower_split` allows the mask: it names an axis, and each axis that it names has two values or more. -/
def Split (n : Axes) (m : Nat) : Prop :=
  1 ≤ m ∧ m < 16 ∧ (onT m = true → 2 ≤ n.t) ∧ (onZ m = true → 2 ≤ n.z) ∧ (onY m = true → 2 ≤ n.y) ∧
    (onX m = true → 2 ≤ n.x)

instance (n : Axes) (m : Nat) : Decidable (Split n m) := by unfold Split; infer_instance

/-- `kcr_orient`. -/
def orient (m : Nat) : Nat := (if onT m || onZ m then 4 else 0) + (if onY m then 2 else 0) + (if onX m then 1 else 0)

/-- The subband `m` of a floor of extents `n`, with no parent. -/
def subband (n : Axes) (m cls : Nat) : Band :=
  ⟨origin n.t (onT m), origin n.z (onZ m), origin n.y (onY m), origin n.x (onX m),
    size n.t (onT m), size n.z (onZ m), size n.y (onY m), size n.x (onX m), cls, none⟩

/-- The strides of the plane `e`. -/
def strides (e : Axes) : Strides := ⟨e.z * e.y * e.x, e.y * e.x, e.x⟩

/-- `kcr_parent_row` and `kcr_parent_column`: half of each place in the band, inside the parent `p`. -/
def parentPlace (g : Strides) (b p : Band) (r x : Nat) : Nat :=
  (p.ot + min (r / (b.ny * b.nz) / 2) (p.nt - 1)) * g.t + (p.oz + min (r / b.ny % b.nz / 2) (p.nz - 1)) * g.z +
    (p.oy + min (r % b.ny / 2) (p.ny - 1)) * g.y + p.ox + min (x / 2) (p.nx - 1)

/-- A band with no value. -/
def noBand : Band := ⟨0, 0, 0, 0, 0, 0, 0, 0, 0, none⟩

/-- The band `m` of floor `l` of the plane `e` over `n` floors: `kcr_tower_walk`. The floor `n + 1` holds the root, its
band 0. The floor 1 is the finest. A mask that the floor does not split names a band with no value. -/
def bandAt (e : Axes) (n l m : Nat) : Band :=
  if l = n + 1 then
    if m = 0 then ⟨0, 0, 0, 0, halved e.t n, halved e.z n, halved e.y n, halved e.x n, 32, none⟩ else noBand
  else if 1 ≤ l ∧ l ≤ n ∧ Split (floorOf e (l - 1)) m then
    { subband (floorOf e (l - 1)) m (min (l - 1) 4 * 8 + orient m) with
      parent := if l < n ∧ Split (floorOf e l) m then
        some (parentPlace (strides e) (subband (floorOf e (l - 1)) m 0) (subband (floorOf e l) m 0)) else none }
  else noBand

/-! ## A place by its axes -/

/-- The place in the lattice of `p`. -/
def spot (g : Strides) (p : Axes) : Nat := p.t * g.t + p.z * g.z + p.y * g.y + p.x

/-- `p` lies in the band. -/
def Holds (b : Band) (p : Axes) : Prop :=
  b.ot ≤ p.t ∧ p.t < b.ot + b.nt ∧ b.oz ≤ p.z ∧ p.z < b.oz + b.nz ∧ b.oy ≤ p.y ∧ p.y < b.oy + b.ny ∧ b.ox ≤ p.x ∧
    p.x < b.ox + b.nx

theorem row_axes (ny nz t z y : Nat) (hz : z < nz) (hy : y < ny) :
    ((t * nz + z) * ny + y) / (ny * nz) = t ∧ ((t * nz + z) * ny + y) / ny % nz = z ∧
      ((t * nz + z) * ny + y) % ny = y := by
  have h1 : ((t * nz + z) * ny + y) / ny = t * nz + z := by
    rw [Nat.add_comm, Nat.add_mul_div_right _ _ (by omega), Nat.div_eq_of_lt hy, Nat.zero_add]
  have h2 : (t * nz + z) / nz = t := by
    rw [Nat.add_comm, Nat.add_mul_div_right _ _ (by omega), Nat.div_eq_of_lt hz, Nat.zero_add]
  refine ⟨?_, ?_, ?_⟩
  · rw [← Nat.div_div_eq_div_mul, h1, h2]
  · rw [h1, Nat.add_comm, Nat.add_mul_mod_self_right, Nat.mod_eq_of_lt hz]
  · rw [Nat.add_comm, Nat.add_mul_mod_self_right, Nat.mod_eq_of_lt hy]

theorem row_lt (nt nz ny t z y : Nat) (ht : t < nt) (hz : z < nz) (hy : y < ny) :
    (t * nz + z) * ny + y < nt * nz * ny := by
  have h1 : (t + 1) * nz ≤ nt * nz := Nat.mul_le_mul_right _ ht
  have h2 : (t * nz + z + 1) * ny ≤ nt * nz * ny := Nat.mul_le_mul_right _ (by rw [Nat.add_mul] at h1; omega)
  rw [Nat.add_mul _ 1] at h2
  omega

/-- Each place of a band has a row and a column, and they give the place back. -/
theorem holds_at (g : Strides) (b : Band) (p : Axes) (h : Holds b p) :
    ∃ r x, r < b.rows ∧ x < b.nx ∧ b.at g r x = spot g p := by
  obtain ⟨h1, h2, h3, h4, h5, h6, h7, h8⟩ := h
  refine ⟨((p.t - b.ot) * b.nz + (p.z - b.oz)) * b.ny + (p.y - b.oy), p.x - b.ox, ?_, by omega, ?_⟩
  · exact row_lt _ _ _ _ _ _ (by omega) (by omega) (by omega)
  · obtain ⟨e1, e2, e3⟩ := row_axes b.ny b.nz (p.t - b.ot) (p.z - b.oz) (p.y - b.oy) (by omega) (by omega)
    unfold Band.at spot
    rw [e1, e2, e3, show b.ot + (p.t - b.ot) = p.t by omega, show b.oz + (p.z - b.oz) = p.z by omega,
      show b.oy + (p.y - b.oy) = p.y by omega]
    omega

/-! ## The bands cover the plane, each value one time -/

theorem side_holds (n p : Nat) (hp : p < n) :
    origin n (decide (halve n ≤ p)) ≤ p ∧ p < origin n (decide (halve n ≤ p)) + size n (decide (halve n ≤ p)) := by
  unfold origin size
  cases hd : decide (halve n ≤ p)
  · have h := of_decide_eq_false hd
    simp only [Bool.false_eq_true, ↓reduceIte]; omega
  · have h := of_decide_eq_true hd
    unfold halve at *
    simp only [↓reduceIte]; omega

theorem side_only (n p : Nat) (high : Bool) (h1 : origin n high ≤ p) (h2 : p < origin n high + size n high) :
    p < n ∧ high = decide (halve n ≤ p) := by
  unfold origin size halve at *
  cases high
  · simp only [Bool.false_eq_true, ↓reduceIte] at h1 h2
    exact ⟨by omega, by simp; omega⟩
  · simp only [↓reduceIte] at h1 h2
    exact ⟨by omega, by simp; omega⟩

/-- The mask of four sides. -/
def maskOf (t z y x : Bool) : Nat := t.toNat + 2 * z.toNat + 4 * y.toNat + 8 * x.toNat

theorem maskOf_on (t z y x : Bool) :
    onT (maskOf t z y x) = t ∧ onZ (maskOf t z y x) = z ∧ onY (maskOf t z y x) = y ∧ onX (maskOf t z y x) = x ∧
      maskOf t z y x < 16 ∧ (maskOf t z y x = 0 ↔ (t = false ∧ z = false ∧ y = false ∧ x = false)) := by
  revert t z y x; decide

theorem mask_on (m : Nat) (h : m < 16) : maskOf (onT m) (onZ m) (onY m) (onX m) = m := by
  revert m; decide

/-- The mask of `p` on a floor of extents `n`: the axes on which it lies in the high half. -/
def maskAt (n p : Axes) : Nat :=
  maskOf (decide (halve n.t ≤ p.t)) (decide (halve n.z ≤ p.z)) (decide (halve n.y ≤ p.y)) (decide (halve n.x ≤ p.x))

theorem mask_split (n p : Axes) (h : p.In n) (h0 : maskAt n p ≠ 0) : Split n (maskAt n p) := by
  obtain ⟨h1, h2, h3, h4⟩ := h
  obtain ⟨e1, e2, e3, e4, e5, _⟩ := maskOf_on (decide (halve n.t ≤ p.t)) (decide (halve n.z ≤ p.z))
    (decide (halve n.y ≤ p.y)) (decide (halve n.x ≤ p.x))
  unfold maskAt at *
  unfold Split
  rw [e1, e2, e3, e4]
  have key : ∀ a b : Nat, b < a → decide (halve a ≤ b) = true → 2 ≤ a := by
    intro a b hb hd
    have := of_decide_eq_true hd
    unfold halve at this
    omega
  exact ⟨Nat.pos_of_ne_zero h0, e5, key _ _ h1, key _ _ h2, key _ _ h3, key _ _ h4⟩

/-- A mask of 0 leaves `p` in the next floor's extents. -/
theorem mask_zero (n p : Axes) :
    maskAt n p = 0 ↔ p.t < halve n.t ∧ p.z < halve n.z ∧ p.y < halve n.y ∧ p.x < halve n.x := by
  unfold maskAt
  rw [(maskOf_on _ _ _ _).2.2.2.2.2]
  simp

theorem subband_holds (n p : Axes) (cls : Nat) (h : p.In n) : Holds (subband n (maskAt n p) cls) p := by
  obtain ⟨h1, h2, h3, h4⟩ := h
  obtain ⟨e1, e2, e3, e4, _, _⟩ := maskOf_on (decide (halve n.t ≤ p.t)) (decide (halve n.z ≤ p.z))
    (decide (halve n.y ≤ p.y)) (decide (halve n.x ≤ p.x))
  have a1 := side_holds n.t p.t h1
  have a2 := side_holds n.z p.z h2
  have a3 := side_holds n.y p.y h3
  have a4 := side_holds n.x p.x h4
  unfold Holds subband maskAt
  simp only [e1, e2, e3, e4]
  exact ⟨a1.1, a1.2, a2.1, a2.2, a3.1, a3.2, a4.1, a4.2⟩

theorem subband_only (n p : Axes) (m cls : Nat) (hm : m < 16) (h : Holds (subband n m cls) p) :
    p.In n ∧ m = maskAt n p := by
  obtain ⟨h1, h2, h3, h4, h5, h6, h7, h8⟩ := h
  obtain ⟨a1, b1⟩ := side_only _ _ _ h1 h2
  obtain ⟨a2, b2⟩ := side_only _ _ _ h3 h4
  obtain ⟨a3, b3⟩ := side_only _ _ _ h5 h6
  obtain ⟨a4, b4⟩ := side_only _ _ _ h7 h8
  refine ⟨⟨a1, a2, a3, a4⟩, ?_⟩
  unfold maskAt
  rw [← b1, ← b2, ← b3, ← b4, mask_on m hm]

theorem bandAt_root (e : Axes) (n : Nat) (p : Axes) : Holds (bandAt e n (n + 1) 0) p ↔ p.In (floorOf e n) := by
  simp only [bandAt, ↓reduceIte, Holds, Axes.In, floorOf]
  omega

theorem bandAt_floor (e : Axes) (n l m : Nat) (h1 : 1 ≤ l) (h2 : l ≤ n) (hs : Split (floorOf e (l - 1)) m)
    (p : Axes) : Holds (bandAt e n l m) p ↔ Holds (subband (floorOf e (l - 1)) m 0) p := by
  have h0 : ¬ l = n + 1 := by omega
  simp only [bandAt, h0, h1, h2, hs, and_self, ↓reduceIte, Holds, subband]

theorem noBand_holds (p : Axes) : ¬ Holds noBand p := by
  unfold Holds noBand
  simp only
  omega

/-- A band that holds a value is the root or a subband of a floor. -/
theorem holds_kind (e : Axes) (n l m : Nat) (p : Axes) (h : Holds (bandAt e n l m) p) :
    (l = n + 1 ∧ m = 0) ∨ (1 ≤ l ∧ l ≤ n ∧ Split (floorOf e (l - 1)) m) := by
  by_cases h1 : l = n + 1
  · by_cases h2 : m = 0
    · exact Or.inl ⟨h1, h2⟩
    · simp only [bandAt, h1, h2, ↓reduceIte] at h
      exact absurd h (noBand_holds p)
  · by_cases h2 : 1 ≤ l ∧ l ≤ n ∧ Split (floorOf e (l - 1)) m
    · exact Or.inr h2
    · simp only [bandAt, h1, h2, ↓reduceIte] at h
      exact absurd h (noBand_holds p)

/-- Each value of the plane lies in a band. -/
theorem bands_cover (e : Axes) (n : Nat) (p : Axes) (h : p.In e) :
    ∃ l m, 1 ≤ l ∧ l ≤ n + 1 ∧ m < 16 ∧ Holds (bandAt e n l m) p := by
  have key : ∀ k, k ≤ n → p.In (floorOf e k) ∨ ∃ l m, 1 ≤ l ∧ l ≤ n + 1 ∧ m < 16 ∧ Holds (bandAt e n l m) p := by
    intro k
    induction k with
    | zero => intro _; exact Or.inl h
    | succ k ih =>
      intro hk
      rcases ih (by omega) with hp | hp
      · by_cases h0 : maskAt (floorOf e k) p = 0
        · left
          have := (mask_zero _ _).mp h0
          simpa only [Axes.In, floorOf, halved_next] using this
        · right
          have hs := mask_split _ _ hp h0
          exact ⟨k + 1, _, by omega, by omega, hs.2.1,
            (bandAt_floor e n (k + 1) _ (by omega) hk hs p).mpr (subband_holds _ _ 0 hp)⟩
      · exact Or.inr hp
  rcases key n (Nat.le_refl _) with hp | hp
  · exact ⟨n + 1, 0, by omega, by omega, by omega, (bandAt_root e n p).mpr hp⟩
  · exact hp

theorem in_falls (e p : Axes) (j k : Nat) (h : j ≤ k) (hp : p.In (floorOf e k)) : p.In (floorOf e j) := by
  obtain ⟨h1, h2, h3, h4⟩ := hp
  exact ⟨Nat.lt_of_lt_of_le h1 (halved_falls _ _ _ h), Nat.lt_of_lt_of_le h2 (halved_falls _ _ _ h),
    Nat.lt_of_lt_of_le h3 (halved_falls _ _ _ h), Nat.lt_of_lt_of_le h4 (halved_falls _ _ _ h)⟩

/-- What a band says of its values: they lie in its floor's extents, and a subband's lie past the next floor's. -/
theorem holds_floor (e : Axes) (n l m : Nat) (p : Axes) (h : Holds (bandAt e n l m) p) :
    1 ≤ l ∧ l ≤ n + 1 ∧ p.In (floorOf e (l - 1)) ∧ (l ≤ n → ¬ p.In (floorOf e l) ∧ m = maskAt (floorOf e (l - 1)) p) ∧
      (l = n + 1 → m = 0) := by
  rcases holds_kind e n l m p h with ⟨h1, h2⟩ | ⟨h1, h2, hs⟩
  · subst h1 h2
    exact ⟨by omega, by omega, (bandAt_root e n p).mp h, by omega, fun _ => rfl⟩
  · obtain ⟨h3, h4⟩ := subband_only _ _ _ _ hs.2.1 ((bandAt_floor e n l m h1 h2 hs p).mp h)
    refine ⟨h1, by omega, h3, fun _ => ⟨?_, h4⟩, by omega⟩
    intro hp
    have h5 : maskAt (floorOf e (l - 1)) p = 0 := by
      rw [mask_zero]
      have h6 : l = l - 1 + 1 := by omega
      rw [h6] at hp
      simpa only [Axes.In, floorOf, halved_next] using hp
    have := hs.1
    omega

/-- No value lies in two bands. -/
theorem bands_apart (e : Axes) (n l m l' m' : Nat) (p : Axes) (h : Holds (bandAt e n l m) p)
    (h' : Holds (bandAt e n l' m') p) : l = l' ∧ m = m' := by
  obtain ⟨a1, a2, a3, a4, a5⟩ := holds_floor e n l m p h
  obtain ⟨b1, b2, b3, b4, b5⟩ := holds_floor e n l' m' p h'
  have hl : l = l' := by
    rcases Nat.lt_trichotomy l l' with hl | hl | hl
    · exact absurd (in_falls e p l (l' - 1) (by omega) b3) (a4 (by omega)).1
    · exact hl
    · exact absurd (in_falls e p l' (l - 1) (by omega) a3) (b4 (by omega)).1
  subst hl
  refine ⟨rfl, ?_⟩
  by_cases hn : l = n + 1
  · rw [a5 hn, b5 hn]
  · rw [(a4 (by omega)).2, (b4 (by omega)).2]

/-! ## The parent of a value -/

theorem size_full (n : Nat) (high : Bool) (h0 : 1 ≤ n) (h : high = true → 2 ≤ n) : 1 ≤ size n high := by
  unfold size halve
  cases high
  · simp only [Bool.false_eq_true, ↓reduceIte]; omega
  · have := h rfl
    simp only [↓reduceIte]; omega

/-- The parent of a value lies in the band of its mask on the floor above, inside that band's extents. -/
theorem parent_coded (e : Axes) (he : e.Full) (n l m : Nat) (p : Nat → Nat → Nat)
    (h : (bandAt e n l m).parent = some p) (r x : Nat) :
    l < n ∧ ∃ r' x', r' < (bandAt e n (l + 1) m).rows ∧ x' < (bandAt e n (l + 1) m).nx ∧
      p r x = (bandAt e n (l + 1) m).at (strides e) r' x' := by
  unfold bandAt at h
  split at h
  · split at h <;> simp [noBand] at h
  · split at h
    · rename_i h1 h2
      simp only [Option.ite_none_right_eq_some, Option.some.injEq] at h
      obtain ⟨⟨hl, hs⟩, rfl⟩ := h
      refine ⟨hl, ?_⟩
      have hf := floor_full e l he
      obtain ⟨_, _, s1, s2, s3, s4⟩ := id hs
      have a1 := size_full _ _ hf.1 s1
      have a2 := size_full _ _ hf.2.1 s2
      have a3 := size_full _ _ hf.2.2.1 s3
      have a4 := size_full _ _ hf.2.2.2 s4
      let b := subband (floorOf e (l - 1)) m 0
      let q := subband (floorOf e l) m 0
      have hh : Holds (bandAt e n (l + 1) m)
          ⟨q.ot + min (r / (b.ny * b.nz) / 2) (q.nt - 1), q.oz + min (r / b.ny % b.nz / 2) (q.nz - 1),
            q.oy + min (r % b.ny / 2) (q.ny - 1), q.ox + min (x / 2) (q.nx - 1)⟩ := by
        rw [bandAt_floor e n (l + 1) m (by omega) hl hs]
        have b1 : 1 ≤ q.nt := a1
        have b2 : 1 ≤ q.nz := a2
        have b3 : 1 ≤ q.ny := a3
        have b4 : 1 ≤ q.nx := a4
        have clamp : ∀ o v s : Nat, 1 ≤ s → o ≤ o + min v (s - 1) ∧ o + min v (s - 1) < o + s := by
          intro o v s hs1; omega
        exact ⟨(clamp _ _ _ b1).1, (clamp _ _ _ b1).2, (clamp _ _ _ b2).1, (clamp _ _ _ b2).2, (clamp _ _ _ b3).1,
          (clamp _ _ _ b3).2, (clamp _ _ _ b4).1, (clamp _ _ _ b4).2⟩
      obtain ⟨r', x', h3, h4, h5⟩ := holds_at (strides e) _ _ hh
      refine ⟨r', x', h3, h4, ?_⟩
      rw [h5]
      unfold parentPlace spot
      simp only [q, b, Nat.add_assoc]
    · simp [noBand] at h

/-! ## The raster order of the head -/

/-- The bands of a floor in raster order, as `kcr_band_walk` runs them. -/
def raster (bands : Nat → Band) (count : Nat) : List Site :=
  (List.range count).flatMap (fun b => (List.range (bands b).rows).flatMap (fun r =>
    (List.range (bands b).nx).map (fun x => ⟨b, r, x⟩)))

def Before (a s : Site) : Prop := a.b < s.b ∨ (a.b = s.b ∧ (a.r < s.r ∨ (a.r = s.r ∧ a.x < s.x)))

theorem mem_raster (bands : Nat → Band) (count : Nat) (s : Site) :
    s ∈ raster bands count ↔ s.b < count ∧ s.r < (bands s.b).rows ∧ s.x < (bands s.b).nx := by
  obtain ⟨b, r, x⟩ := s
  simp only [raster, List.mem_flatMap, List.mem_range, List.mem_map, Site.mk.injEq]
  constructor
  · rintro ⟨b', hb, r', hr, x', hx, rfl, rfl, rfl⟩; exact ⟨hb, hr, hx⟩
  · rintro ⟨hb, hr, hx⟩; exact ⟨b, hb, r, hr, x, hx, rfl, rfl, rfl⟩

theorem raster_rise (bands : Nat → Band) (count : Nat) : (raster bands count).Pairwise Before := by
  unfold raster
  rw [List.pairwise_flatMap]
  refine ⟨?_, List.pairwise_lt_range.imp ?_⟩
  · intro b _
    rw [List.pairwise_flatMap]
    refine ⟨?_, List.pairwise_lt_range.imp ?_⟩
    · intro r _
      rw [List.pairwise_map]
      exact List.pairwise_lt_range.imp (fun h => Or.inr ⟨rfl, Or.inr ⟨rfl, h⟩⟩)
    · intro r r' h p hp s hs
      simp only [List.mem_map] at hp hs
      obtain ⟨_, _, rfl⟩ := hp
      obtain ⟨_, _, rfl⟩ := hs
      exact Or.inr ⟨rfl, Or.inl h⟩
  · intro b b' h p hp s hs
    simp only [List.mem_flatMap, List.mem_map] at hp hs
    obtain ⟨_, _, _, _, rfl⟩ := hp
    obtain ⟨_, _, _, _, rfl⟩ := hs
    exact Or.inl h

theorem raster_ordered (g : Strides) (bands : Nat → Band) (count : Nat) (P : Nat → Prop)
    (hp : ∀ b, b < count → ∀ p, (bands b).parent = some p → ∀ r x, r < (bands b).rows → x < (bands b).nx → P (p r x)) :
    Ordered (place g bands) (siteReads g bands) P (raster bands count) := by
  refine ordered_of_lt _ _ Before (by unfold Before; omega) _ P (raster_rise bands count) ?_
  intro s hs i hi
  rw [mem_raster] at hs
  obtain ⟨hb, hr, hx⟩ := hs
  have key : ∀ r x, r ≤ s.r → x < (bands s.b).nx → (r < s.r ∨ (r = s.r ∧ x < s.x)) → i = (bands s.b).at g r x →
      ∃ t ∈ raster bands count, Before t s ∧ i = place g bands t := by
    intro r x h1 h2 h3 h4
    exact ⟨⟨s.b, r, x⟩, (mem_raster bands count _).mpr ⟨hb, by simp only; omega, h2⟩, Or.inr ⟨rfl, h3⟩, h4⟩
  have hm : ∀ k, 0 < s.r % k → 0 < s.r := by
    intro k h
    rcases Nat.eq_zero_or_pos s.r with h0 | h0
    · rw [h0] at h; simp at h
    · exact h0
  rcases hi with ⟨h, he⟩ | ⟨h, he⟩ | ⟨h, he⟩ | ⟨h, h', he⟩ | ⟨h, h', he⟩ | ⟨h, he⟩ | ⟨h, he⟩ | ⟨p, h, he⟩
  · exact Or.inr (key s.r (s.x - 1) (by omega) (by omega) (by omega) he)
  · exact Or.inr (key s.r (s.x - 2) (by omega) (by omega) (by omega) he)
  · have := hm _ h
    exact Or.inr (key (s.r - 1) s.x (by omega) hx (by omega) he)
  · have := hm _ h
    exact Or.inr (key (s.r - 1) (s.x - 1) (by omega) (by omega) (by omega) he)
  · have := hm _ h
    exact Or.inr (key (s.r - 1) (s.x + 1) (by omega) h' (by omega) he)
  · have := hm (bands s.b).ny (by omega)
    exact Or.inr (key (s.r - 2) s.x (by omega) hx (by omega) he)
  · have h1 : 0 < s.r := by
      rcases Nat.eq_zero_or_pos s.r with h0 | h0
      · rw [h0] at h; simp at h
      · exact h0
    have h2 : 0 < (bands s.b).ny * (bands s.b).nz := by
      rcases Nat.eq_zero_or_pos ((bands s.b).ny * (bands s.b).nz) with h0 | h0
      · rw [h0] at h; simp at h
      · exact h0
    exact Or.inr (key (s.r - (bands s.b).ny * (bands s.b).nz) s.x (by omega) hx (by omega) he)
  · rw [he]; exact Or.inl (hp s.b hb p h s.r s.x hr hx)

/-! ## The order of a plane -/

theorem ordered_append {S : Type} (idx : S → Nat) (reads : S → Nat → Prop) (a b : List S) : ∀ (P : Nat → Prop),
    Ordered idx reads P a →
      (∀ K : Nat → Prop, (∀ i, P i → K i) → (∀ s ∈ a, K (idx s)) → Ordered idx reads K b) →
      Ordered idx reads P (a ++ b) := by
  induction a with
  | nil => intro P _ h; exact h P (fun _ h => h) (by simp)
  | cons s a ih =>
    intro P ha h
    refine ⟨ha.1, ih _ ha.2 ?_⟩
    intro K h1 h2
    refine h K (fun i hi => h1 i (Or.inl hi)) ?_
    intro r hr
    rcases List.mem_cons.mp hr with hr | hr
    · rw [hr]; exact h1 _ (Or.inr rfl)
    · exact h2 r hr

theorem ordered_map {S T : Type} (idx : S → Nat) (reads : S → Nat → Prop) (idx' : T → Nat) (reads' : T → Nat → Prop)
    (f : S → T) (h1 : ∀ s, idx' (f s) = idx s) (h2 : ∀ s, reads' (f s) = reads s) (l : List S) :
    ∀ (P : Nat → Prop), Ordered idx reads P l → Ordered idx' reads' P (l.map f) := by
  induction l with
  | nil => intros; trivial
  | cons s l ih =>
    intro P h
    simp only [List.map_cons, Ordered, h1, h2]
    exact ⟨h.1, ih _ h.2⟩

/-- `kcr_strips_of_level` counts the rounds: a band of `k` strips takes `k - 1` rounds past its rows. -/
def rounds (bands : Nat → Band) : Nat → Nat
  | 0 => 0
  | b + 1 => max (rounds bands b) (if (bands b).nx = 0 then 0 else (bands b).rows + ((bands b).nx - 1) / 64)

theorem rounds_reach (bands : Nat → Band) (count b r x : Nat) (hb : b < count) (hr : r < (bands b).rows)
    (hx : x < (bands b).nx) : r + x / 64 < rounds bands count := by
  induction count with
  | zero => omega
  | succ c ih =>
    unfold rounds
    by_cases h : b = c
    · subst h
      have h0 : ¬ (bands b).nx = 0 := by omega
      simp only [h0, ↓reduceIte]
      omega
    · have := ih (by omega)
      omega

/-- The sites of floor `l`: in raster order above the cut, and in strips from the cut down. -/
def floorSites (e : Axes) (n cut l : Nat) : List Site :=
  if cut < l then raster (bandAt e n l) 16 else floorOrder (bandAt e n l) 16 (rounds (bandAt e n l) 16)

theorem mem_floorSites (e : Axes) (n cut l : Nat) (s : Site) : s ∈ floorSites e n cut l ↔
    s.b < 16 ∧ s.r < (bandAt e n l s.b).rows ∧ s.x < (bandAt e n l s.b).nx := by
  unfold floorSites
  split
  · exact mem_raster _ _ _
  · rw [mem_floor]
    constructor
    · rintro ⟨h1, h2, h3, _⟩; exact ⟨h1, h3, h2⟩
    · rintro ⟨h1, h2, h3⟩; exact ⟨h1, h3, h2, rounds_reach _ _ _ _ _ h1 h2 h3⟩

/-- The floors from `l` down to 1, each site with its floor. -/
def from_ (e : Axes) (n cut : Nat) : Nat → List (Nat × Site)
  | 0 => []
  | l + 1 => (floorSites e n cut (l + 1)).map (fun s => (l + 1, s)) ++ from_ e n cut l

/-- The order of a plane: the root, then each floor, the coarse one first. -/
def planeOrder (e : Axes) (n cut : Nat) : List (Nat × Site) := from_ e n cut (n + 1)

def planePlace (e : Axes) (n : Nat) (s : Nat × Site) : Nat := place (strides e) (bandAt e n s.1) s.2

def planeReads (e : Axes) (n : Nat) (s : Nat × Site) (i : Nat) : Prop :=
  siteReads (strides e) (bandAt e n s.1) s.2 i

def planeQuestion (e : Axes) (n : Nat) (previous : Nat → Int) (s : Nat × Site) (y : Nat → Int) (p : Part) :
    Nat × Ask := (s.1, question (strides e) (bandAt e n s.1) previous s.2 y p)

theorem mem_from (e : Axes) (n cut k : Nat) (s : Nat × Site) :
    s ∈ from_ e n cut k ↔ 1 ≤ s.1 ∧ s.1 ≤ k ∧ s.2 ∈ floorSites e n cut s.1 := by
  induction k with
  | zero => simp only [from_, List.not_mem_nil, false_iff]; omega
  | succ k ih =>
    obtain ⟨l, t⟩ := s
    simp only [from_, List.mem_append, List.mem_map, Prod.mk.injEq, ih]
    constructor
    · rintro (⟨t', h, rfl, rfl⟩ | ⟨h1, h2, h3⟩)
      · exact ⟨by omega, by omega, h⟩
      · exact ⟨h1, by omega, h3⟩
    · rintro ⟨h1, h2, h3⟩
      by_cases h : l = k + 1
      · subst h; exact Or.inl ⟨t, h3, rfl, rfl⟩
      · exact Or.inr ⟨h1, by omega, h3⟩

/-- One floor of a plane is in order, where `P` holds the floor above it. -/
theorem floorSites_ordered (g : Strides) (e : Axes) (n cut l : Nat) (P : Nat → Prop)
    (hp : ∀ b, b < 16 → ∀ p, (bandAt e n l b).parent = some p → ∀ r x, r < (bandAt e n l b).rows →
      x < (bandAt e n l b).nx → P (p r x)) :
    Ordered (place g (bandAt e n l)) (siteReads g (bandAt e n l)) P (floorSites e n cut l) := by
  unfold floorSites
  generalize rounds (bandAt e n l) 16 = k
  generalize bandAt e n l = bands at hp ⊢
  split
  · exact raster_ordered g bands 16 P hp
  · exact floor_ordered g bands 16 k P hp

seal bandAt floorSites in
theorem from_ordered (e : Axes) (he : e.Full) (n cut k : Nat) : ∀ (P : Nat → Prop),
    (∀ s ∈ floorSites e n cut (k + 1), k + 1 ≤ n → P (place (strides e) (bandAt e n (k + 1)) s)) →
      Ordered (planePlace e n) (planeReads e n) P (from_ e n cut k) := by
  induction k with
  | zero => intros; trivial
  | succ k ih =>
    intro P hP
    unfold from_
    refine ordered_append _ _ _ _ P ?_ ?_
    · refine ordered_map (place (strides e) (bandAt e n (k + 1))) (siteReads (strides e) (bandAt e n (k + 1)))
        (planePlace e n) (planeReads e n) (fun s => (k + 1, s)) (fun _ => rfl) (fun _ => rfl) _ P ?_
      have hp : ∀ b, b < 16 → ∀ p, (bandAt e n (k + 1) b).parent = some p → ∀ r x, r < (bandAt e n (k + 1) b).rows →
          x < (bandAt e n (k + 1) b).nx → P (p r x) := by
        intro b hb p h r x _ _
        obtain ⟨hl, r', x', h1, h2, h3⟩ := parent_coded e he n (k + 1) b p h r x
        rw [h3]
        exact hP ⟨b, r', x'⟩ ((mem_floorSites e n cut _ _).mpr ⟨hb, h1, h2⟩) hl
      exact floorSites_ordered (strides e) e n cut (k + 1) P hp
    · intro K _ h2
      refine ih K ?_
      intro s hs _
      exact h2 (k + 1, s) (List.mem_map.mpr ⟨s, hs, rfl⟩)

/-- Each place that a context of the plane reads comes before its reader, with nothing known at the start. -/
theorem plane_ordered (e : Axes) (he : e.Full) (n cut : Nat) :
    Ordered (planePlace e n) (planeReads e n) (fun _ => False) (planeOrder e n cut) :=
  from_ordered e he n cut (n + 1) _ (by intro s _ h; omega)

/-! ## The plane comes back -/

/-- Each place of a plane has four axes. -/
theorem spot_of (e : Axes) (i : Nat) (h : i < e.t * (e.z * e.y * e.x)) : ∃ p : Axes, p.In e ∧ spot (strides e) p = i := by
  have h1 : 0 < e.z * e.y * e.x := by
    rcases Nat.eq_zero_or_pos (e.z * e.y * e.x) with h0 | h0
    · rw [h0] at h; simp at h
    · exact h0
  have h2 : 0 < e.z * e.y := Nat.pos_of_mul_pos_right h1
  have h3 : 0 < e.x := Nat.pos_of_mul_pos_left h1
  have h4 : 0 < e.y := Nat.pos_of_mul_pos_left h2
  have h5 : 0 < e.y * e.x := Nat.mul_pos h4 h3
  have d1 := Nat.div_add_mod i (e.z * e.y * e.x)
  have d2 := Nat.div_add_mod (i % (e.z * e.y * e.x)) (e.y * e.x)
  have d3 := Nat.div_add_mod (i % (e.z * e.y * e.x) % (e.y * e.x)) e.x
  have l1 := Nat.mod_lt i h1
  have l2 := Nat.mod_lt (i % (e.z * e.y * e.x)) h5
  refine ⟨⟨i / (e.z * e.y * e.x), i % (e.z * e.y * e.x) / (e.y * e.x),
    i % (e.z * e.y * e.x) % (e.y * e.x) / e.x, i % (e.z * e.y * e.x) % (e.y * e.x) % e.x⟩, ⟨?_, ?_, ?_, ?_⟩, ?_⟩
  · exact Nat.div_lt_of_lt_mul (by rwa [Nat.mul_comm])
  · exact Nat.div_lt_of_lt_mul (by rwa [Nat.mul_comm (e.y * e.x), ← Nat.mul_assoc])
  · exact Nat.div_lt_of_lt_mul (by rwa [Nat.mul_comm e.x])
  · exact Nat.mod_lt _ h3
  · simp only [spot, strides]
    have c1 := Nat.mul_comm (i / (e.z * e.y * e.x)) (e.z * e.y * e.x)
    have c2 := Nat.mul_comm (i % (e.z * e.y * e.x) / (e.y * e.x)) (e.y * e.x)
    have c3 := Nat.mul_comm (i % (e.z * e.y * e.x) % (e.y * e.x) / e.x) e.x
    rw [c1, c2, c3, Nat.add_assoc, d3, Nat.add_assoc, d2, d1]

theorem plane_question_reads (e : Axes) (n : Nat) (previous : Nat → Int) :
    ReadsOnly (planeReads e n) (planeQuestion e n previous) := by
  intro s y x h
  funext p
  unfold planeQuestion
  rw [question_reads (strides e) (bandAt e n s.1) previous s.2 y x h]

/-- A plane comes back whole from its coded streams, from a lattice of any values. `n` is the count of floors, and
`cut` parts the head from the strips. `w` gives each question its stream, and `L` is any model that learns in the
order. The values lie below 2^32 in magnitude. -/
theorem plane_restores {M : Type} (L : Learner (Nat × Ask) M) (w : Nat × Ask → Nat) (m : M) (e : Axes) (he : e.Full)
    (n cut : Nat) (previous x y : Nat → Int) (hx : ∀ i, (x i).natAbs < 2 ^ 32) :
    ∃ z, drive L w
        (coded L w m (walkT (planePlace e n) (planeQuestion e n previous) x (planeOrder e n cut))) m
        (walk (planePlace e n) (planeQuestion e n previous) (planeOrder e n cut) y)
        (opened (coded L w m (walkT (planePlace e n) (planeQuestion e n previous) x (planeOrder e n cut)))) = z ∧
      ∀ i, i < e.t * (e.z * e.y * e.x) → z i = x i := by
  obtain ⟨z, h1, h2, _⟩ := walk_restores L w m (planePlace e n) (planeQuestion e n previous) (planeReads e n)
    (plane_question_reads e n previous) x y hx (planeOrder e n cut) (fun _ => False) (plane_ordered e he n cut)
    (fun _ h => h.elim)
  refine ⟨z, h1, ?_⟩
  intro i hi
  obtain ⟨p, hp, rfl⟩ := spot_of e i hi
  obtain ⟨l, b, h3, h4, h5, h6⟩ := bands_cover e n p hp
  obtain ⟨r, c, h7, h8, h9⟩ := holds_at (strides e) _ _ h6
  have := h2 (l, ⟨b, r, c⟩)
    ((mem_from e n cut (n + 1) _).mpr ⟨h3, h4, (mem_floorSites e n cut l _).mpr ⟨h5, h7, h8⟩⟩)
  simpa only [planePlace, place, h9] using this

/-- Over any bytes, each question of the plane's decode lies inside the model's tables. -/
theorem plane_damaged_inside {M : Type} (L : Learner (Nat × Ask) M) (w : Nat × Ask → Nat) (m : M) (s : Nat → List Nat)
    (e : Axes) (n cut : Nat) (previous y : Nat → Int) :
    ∀ a ∈ asked L w s m (walk (planePlace e n) (planeQuestion e n previous) (planeOrder e n cut) y) (opened s),
      a.2.Inside := by
  refine asked_inside L w s _ (fun a => a.2.Inside) _ m _ (walk_every _ _ _ _ ?_ y)
  intro t _ y' p hp
  obtain ⟨h1, h2, h3, h4⟩ := formed_inside ((bandAt e n t.1 t.2.b).near (strides e) previous y' t.2.r t.2.x)
  refine ⟨?_, h1, h2, h3, h4, hp⟩
  have ho : orient t.2.b < 8 := by unfold orient; split <;> split <;> split <;> omega
  change (bandAt e n t.1 t.2.b).cls < 40
  unfold bandAt
  split
  · split <;> simp [noBand]
  · split
    · simp only [subband]; omega
    · simp [noBand]

/-! ## Rows that the C repeats (utils/test/includes/codecs/kcr/kcr_layout_check.c) -/

/-- The place, the extents and the class of a band of a plane of 5 by 3 over two floors, and whether it has a parent. -/
def rowOf (l m : Nat) : List Nat :=
  let a := bandAt ⟨1, 1, 5, 3⟩ 2 l m
  [a.oy, a.ox, a.ny, a.nx, a.cls, a.parent.isSome.toNat]

/-- The root of 2 by 1, then the bands of the floor of 3 by 2, then those of the floor of 5 by 3. -/
theorem layout_rows : rowOf 3 0 = [0, 0, 2, 1, 32, 0] ∧ rowOf 2 4 = [2, 0, 1, 1, 10, 0] ∧
    rowOf 2 8 = [0, 1, 2, 1, 9, 0] ∧ rowOf 2 12 = [2, 1, 1, 1, 11, 0] ∧ rowOf 1 4 = [3, 0, 2, 2, 2, 1] ∧
      rowOf 1 8 = [0, 2, 3, 1, 1, 1] ∧ rowOf 1 12 = [3, 2, 2, 1, 3, 1] := by decide

end NoiseCatalog.Layout
