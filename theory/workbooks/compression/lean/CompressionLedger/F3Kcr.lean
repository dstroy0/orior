-- The ledger's claim on the RSNA knee's 15 test series, exact_counts dicom of commit c1c766c74.
-- Lean checks the logic. The two byte counts are the run's measurements, taken as hypotheses.

def f3Bytes : Nat := 160153314
def kcrBytes : Nat := 152320620

-- kcr took 7,832,694 bytes fewer than the code of F3 on the measured set
theorem kcr_under_f3 : kcrBytes + 7832694 = f3Bytes := by decide

-- If F3 were a lower bound, F3 x ≤ kcr x on every input x. The measured set is an input where it is not.
-- So F3 bounds no coder of kcr's kind: kcr itself is such a coder, and it comes in under F3
theorem f3_not_a_lower_bound {Input : Type} (f3 kcr : Input → Nat) (set : Input)
    (measured_f3 : f3 set = f3Bytes) (measured_kcr : kcr set = kcrBytes) :
    ¬ (∀ x, f3 x ≤ kcr x) := by
  intro bound
  have h := bound set
  rw [measured_f3, measured_kcr] at h
  simp only [f3Bytes, kcrBytes] at h
  omega
