import Arith.Functions

/-!
# The lines of match_values.c, from the Lean model

Each line has the name of the function, the round and the value, in the order and the form of
`utils/test/includes/base/arith/prove/match_values.c`. The inputs come from the same splitmix64 state.
`harness.py arith match` compares the two outputs line by line.
-/

open Arith Arith.Functions

/-- The rounds, each a set of inputs. -/
def rounds : Nat := 600

/-- splitmix64: the next state, and the word. -/
def nextWord (state : UInt64) : UInt64 × Nat :=
  let s := state + 0x9E3779B97F4A7C15
  let a := (s ^^^ (s >>> 30)) * 0xBF58476D1CE4E5B9
  let b := (a ^^^ (a >>> 27)) * 0x94D049BB133111EB
  (s, (b ^^^ (b >>> 31)).toNat)

/-- A double with the sign and the fraction of `word`, and an exponent field from `low` up, `span` fields wide. -/
def ranged (word low span : Nat) : Nat :=
  (word &&& 0x800FFFFFFFFFFFFF) ||| ((low + ((word >>> 52) &&& 0x7FF) % span) * 2 ^ 52)

/-- `n` in lowercase hex, `width` digits wide. -/
def hex (width n : Nat) : String :=
  let digits := String.ofList (Nat.toDigits 16 n)
  String.ofList (List.replicate (width - digits.length) '0') ++ digits

def doubleLine (name : String) (round x : Nat) : String :=
  if isNaN x then s!"{name} {round} nan" else s!"{name} {round} {hex 16 x}"

def floatLine (name : String) (round x : Nat) : String :=
  if binary32.isNaN x then s!"{name} {round} nan" else s!"{name} {round} {hex 8 x}"

def wholeLine (name : String) (round : Nat) (i : Int) : String := s!"{name} {round} {i}"

def boolWhole (b : Bool) : Int := if b then 1 else 0

/-- The lines of the double entries on one round, and the state after its inputs. -/
def doubleLines (round : Nat) (state : UInt64) : Array String × UInt64 := Id.run do
  let (s, raw) := nextWord state
  let (s, w) := nextWord s
  let moderate := ranged w 993 64
  let (s, w) := nextWord s
  let other := ranged w 993 64
  let (s, w) := nextWord s
  let small := ranged w 1013 20
  let (s, w) := nextWord s
  let unit := ranged w 990 34
  let (s, w) := nextWord s
  let power : Int := (w % 4400 : Nat) - 2200
  let (s, square) := nextWord s
  let (s, w) := nextWord s
  let tiny := w % 2 ^ 52
  let mut out : Array String := #[]
  out := out.push (wholeLine "exponent" round (exponent raw))
  out := out.push (wholeLine "finite" round (boolWhole (finite raw)))
  out := out.push (doubleLine "abs" round (abs raw))
  out := out.push (wholeLine "sign_bit" round (boolWhole (signBit raw)))
  out := out.push (doubleLine "copysign" round (copysign raw moderate))
  out := out.push (wholeLine "is_nan" round (boolWhole (isNaN raw)))
  out := out.push (wholeLine "is_infinite" round (boolWhole (isInfinite raw)))
  out := out.push (doubleLine "whole" round (whole raw))
  out := out.push (doubleLine "floor" round (floor raw))
  out := out.push (doubleLine "ceil" round (ceil raw))
  out := out.push (doubleLine "round" round (Functions.round raw))
  out := out.push (doubleLine "round_even" round (roundEven raw))
  out := out.push (doubleLine "floor_moderate" round (floor moderate))
  out := out.push (doubleLine "ceil_moderate" round (ceil moderate))
  out := out.push (doubleLine "round_moderate" round (Functions.round moderate))
  out := out.push (doubleLine "round_even_moderate" round (roundEven moderate))
  out := out.push (wholeLine "round_whole" round (roundWhole moderate))
  out := out.push (wholeLine "floor_whole" round (floorWhole moderate))
  out := out.push (wholeLine "ceil_whole" round (ceilWhole moderate))
  out := out.push (doubleLine "product_error" round (productError moderate other))
  out := out.push (doubleLine "min" round (minimum raw moderate))
  out := out.push (doubleLine "max" round (maximum raw moderate))
  out := out.push (doubleLine "clamp" round (clamp raw (lit (-1)) one))
  out := out.push (doubleLine "clamp_moderate" round (clamp moderate (neg (abs other)) (abs other)))
  out := out.push (doubleLine "remainder" round (remainder moderate (abs other)))
  out := out.push (doubleLine "root" round (root raw))
  out := out.push (doubleLine "root_moderate" round (root moderate))
  out := out.push (doubleLine "cbrt" round (cbrt raw))
  out := out.push (doubleLine "cbrt_moderate" round (cbrt moderate))
  out := out.push (wholeLine "root_whole" round (rootWhole square))
  out := out.push (doubleLine "sin" round (sin moderate))
  out := out.push (doubleLine "cos" round (cos moderate))
  out := out.push (doubleLine "tan" round (tan moderate))
  if !isNaN raw then
    out := out.push (doubleLine "sin_raw" round (sin raw))
    out := out.push (doubleLine "exp_raw" round (exp raw))
  out := out.push (doubleLine "exp" round (exp small))
  out := out.push (doubleLine "exp2" round (exp2 small))
  out := out.push (doubleLine "exp2_raw" round (exp2 raw))
  out := out.push (doubleLine "log" round (log raw))
  out := out.push (doubleLine "log_moderate" round (log moderate))
  out := out.push (doubleLine "log10" round (log10 moderate))
  out := out.push (doubleLine "log2" round (log2 raw))
  out := out.push (doubleLine "log2_moderate" round (log2 moderate))
  out := out.push (doubleLine "pow" round (pow (abs moderate) unit))
  out := out.push (doubleLine "hypot" round (hypot moderate other))
  out := out.push (doubleLine "atan" round (atan moderate))
  out := out.push (doubleLine "atan_raw" round (atan raw))
  out := out.push (doubleLine "atan2" round (atan2 moderate other))
  out := out.push (doubleLine "log1p" round (log1p unit))
  out := out.push (doubleLine "expm1" round (expm1 unit))
  out := out.push (doubleLine "acos" round (acos unit))
  out := out.push (doubleLine "asin" round (asin unit))
  out := out.push (doubleLine "ldexp" round (ldexp moderate power))
  out := out.push (doubleLine "ldexp_raw" round (ldexp raw power))
  let (m, p) := frexp raw
  out := out.push (doubleLine "frexp" round m)
  out := out.push (wholeLine "frexp_power" round p)
  out := out.push (doubleLine "log_tiny" round (log tiny))
  out := out.push (doubleLine "log2_tiny" round (log2 tiny))
  out := out.push (doubleLine "root_tiny" round (root tiny))
  out := out.push (doubleLine "cbrt_tiny" round (cbrt tiny))
  let (m, p) := frexp tiny
  out := out.push (doubleLine "frexp_tiny" round m)
  out := out.push (wholeLine "frexp_tiny_power" round p)
  return (out, s)

/-- The lines of the float entries on one round, and the state after its inputs. -/
def floatLines (round : Nat) (state : UInt64) : Array String × UInt64 := Id.run do
  let (s, w) := nextWord state
  let raw := w % 2 ^ 32
  let (s, w) := nextWord s
  let moderate := narrow (ranged w 1003 40)
  let (s, w) := nextWord s
  let other := narrow (ranged w 1003 40)
  let (s, w) := nextWord s
  let small := narrow (ranged w 1013 15)
  let (s, w) := nextWord s
  let unit := narrow (ranged w 990 34)
  let mut out : Array String := #[]
  out := out.push (floatLine "floor_f32" round (floorF32 raw))
  out := out.push (floatLine "ceil_f32" round (ceilF32 raw))
  out := out.push (floatLine "round_f32" round (roundF32 raw))
  out := out.push (floatLine "abs_f32" round (absF32 raw))
  out := out.push (floatLine "min_f32" round (minF32 raw moderate))
  out := out.push (floatLine "max_f32" round (maxF32 raw moderate))
  out := out.push (floatLine "root_f32" round (rootF32 raw))
  out := out.push (floatLine "sin_f32" round (sinF32 moderate))
  out := out.push (floatLine "cos_f32" round (cosF32 moderate))
  out := out.push (floatLine "pow_f32" round (powF32 (absF32 moderate) unit))
  out := out.push (floatLine "hypot_f32" round (hypotF32 moderate other))
  out := out.push (floatLine "acos_f32" round (acosF32 unit))
  out := out.push (floatLine "atan2_f32" round (atan2F32 moderate other))
  out := out.push (floatLine "exp_f32" round (expF32 small))
  out := out.push (floatLine "remainder_f32" round (remainderF32 moderate (absF32 other)))
  out := out.push (wholeLine "round_whole_f32" round (roundWholeF32 moderate))
  out := out.push (wholeLine "floor_whole_f32" round (floorWholeF32 moderate))
  out := out.push (wholeLine "ceil_whole_f32" round (ceilWholeF32 moderate))
  out := out.push (floatLine "clamp_f32" round (clampF32 raw (binary32.round (-1)) (binary32.round 1)))
  out := out.push (floatLine "cbrt_f32" round (cbrtF32 raw))
  out := out.push (floatLine "tan_f32" round (tanF32 moderate))
  out := out.push (floatLine "asin_f32" round (asinF32 unit))
  out := out.push (floatLine "atan_f32" round (atanF32 raw))
  out := out.push (floatLine "log_f32" round (logF32 raw))
  out := out.push (floatLine "log2_f32" round (log2F32 raw))
  return (out, s)

def main : IO Unit := do
  let stdout ← IO.getStdout
  let mut state : UInt64 := 0x0123456789ABCDEF
  for round in [0:rounds] do
    let (lines, s) := doubleLines round state
    for line in lines do
      stdout.putStrLn line
    let (lines, s) := floatLines round s
    for line in lines do
      stdout.putStrLn line
    state := s
