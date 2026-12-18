/-!
# The floor: the draws that no code shortens

A category of strip `drawn` stays in the floor. C10 of the compression table says why. N frames of independent k-bit
draws have 2^(N k) values, and a lossless code keeps each of them apart. A lossless code is an injective map, and an
injective map from 2^n values into 2^m values needs n ≤ m. The draws thus take their full count of bits in each code.

- `pigeon`: an injective map from `Fin a` into `Fin b` needs `a ≤ b`.
- `floor_bits`: a lossless code of n-bit values into m-bit values needs `n ≤ m`.
- `floor_frames`: N frames of k-bit draws need N k bits in each lossless code of them.
-/

namespace NoiseCatalog

theorem pigeon {a b : Nat} (f : Fin a → Fin b) (hf : ∀ x y, f x = f y → x = y) : a ≤ b := by
  have nodup : ((List.finRange a).map f).Nodup := by
    exact List.Pairwise.map f (fun x y hne heq => hne (hf x y heq)) (List.nodup_finRange a)
  have sub : (List.finRange a).map f ⊆ List.finRange b := by
    intro y _
    exact List.mem_finRange y
  have := nodup.length_le_of_subset sub
  simpa using this

theorem floor_bits {n m : Nat} (code : Fin (2 ^ n) → Fin (2 ^ m)) (lossless : ∀ x y, code x = code y → x = y) :
    n ≤ m := by
  have := pigeon code lossless
  exact (Nat.pow_le_pow_iff_right (by decide)).mp this

theorem floor_frames {frames bits m : Nat} (code : Fin (2 ^ (frames * bits)) → Fin (2 ^ m))
    (lossless : ∀ x y, code x = code y → x = y) : frames * bits ≤ m :=
  floor_bits code lossless

end NoiseCatalog
