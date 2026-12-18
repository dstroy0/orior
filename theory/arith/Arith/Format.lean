/-!
# arith, the binary formats of IEEE 754

A double of `arith.c` is its 64 bits, and a float is its 32 bits. Here a value of a format is the natural number of
its bits. `Format` holds the widths of the two fields. `value` reads the bits of a finite value as the rational it is.

`round` gives the bits of the value of the format nearest a rational, with a tie to the even significand. A rational
past the largest finite value gives an infinity. A double operation of the C gives the bits of `round` on the exact
result. The rules of IEEE 754 for a zero, an infinity and a NaN go with it. `add`, `mul`, `div`, `neg` and the
comparisons follow those rules.

A NaN that an operation makes is `nan`, the quiet NaN of a clear sign. A processor can give another NaN, and the C
reads no NaN by its bits. The match arm writes each NaN as the word `nan`.
-/

namespace Arith

/-- The widths of the fraction field and of the exponent field of a binary format. -/
structure Format where
  fractionBits : Nat
  exponentBits : Nat

/-- A double: a fraction of 52 bits and an exponent of 11 bits. -/
def binary64 : Format := ⟨52, 11⟩

/-- A float: a fraction of 23 bits and an exponent of 8 bits. -/
def binary32 : Format := ⟨23, 8⟩

/-- Two to the power `k`, for a power below 0 too. -/
def pow2 (k : Int) : Rat := (2 : Rat) ^ k

/-- The largest whole power of two at or below a rational above 0. -/
def floorLog2 (q : Rat) : Int :=
  let k : Int := (Nat.log2 q.num.toNat : Int) - (Nat.log2 q.den : Int)
  if q < pow2 k then k - 1 else k

namespace Format

variable (f : Format)

/-- The bias of the exponent field: 1023 for a double. -/
def bias : Nat := 2 ^ (f.exponentBits - 1) - 1

/-- The exponent field with each bit set: the field of an infinity and of a NaN. -/
def fieldMax : Nat := 2 ^ f.exponentBits - 1

/-- The place of the sign bit. -/
def signPlace : Nat := f.exponentBits + f.fractionBits

/-- The power of two of the last bit of a subnormal value: -1074 for a double. -/
def minScale : Int := 1 - (f.bias : Int) - (f.fractionBits : Int)

/-- The power of two of the last bit of the largest finite value: 971 for a double. -/
def maxScale : Int := (f.fieldMax : Int) - 1 - (f.bias : Int) - (f.fractionBits : Int)

/-- The sign bit of the bits `x`. -/
def sign (x : Nat) : Bool := x / 2 ^ f.signPlace % 2 = 1

/-- The exponent field of the bits `x`. -/
def field (x : Nat) : Nat := x / 2 ^ f.fractionBits % 2 ^ f.exponentBits

/-- The fraction field of the bits `x`. -/
def fraction (x : Nat) : Nat := x % 2 ^ f.fractionBits

/-- The bits of a finite value: an exponent field below `fieldMax`. -/
def finite (x : Nat) : Bool := f.field x ≠ f.fieldMax

/-- The bits of a NaN: the exponent field all ones, and a fraction other than 0. -/
def isNaN (x : Nat) : Bool := f.field x = f.fieldMax ∧ f.fraction x ≠ 0

/-- The bits of an infinity: the exponent field all ones, and a fraction of 0. -/
def isInf (x : Nat) : Bool := f.field x = f.fieldMax ∧ f.fraction x = 0

/-- The bits of a zero: the two fields 0. -/
def isZero (x : Nat) : Bool := f.field x = 0 ∧ f.fraction x = 0

/-- The whole significand of a finite value. It has the bit above the fraction where the exponent field is not 0. -/
def significand (x : Nat) : Nat := if f.field x = 0 then f.fraction x else 2 ^ f.fractionBits + f.fraction x

/-- The power of two of the last bit of the significand of a finite value. -/
def scale (x : Nat) : Int := if f.field x = 0 then f.minScale else (f.field x : Int) + f.minScale - 1

/-- The rational that the bits of a finite value hold. -/
def value (x : Nat) : Rat := (if f.sign x then -1 else 1) * (f.significand x : Rat) * pow2 (f.scale x)

/-- The sign bit alone, set where `negative` holds. -/
def signBits (negative : Bool) : Nat := if negative then 2 ^ f.signPlace else 0

/-- The bits of a zero of a sign. -/
def zero (negative : Bool) : Nat := f.signBits negative

/-- The bits of an infinity of a sign. -/
def infinity (negative : Bool) : Nat := f.signBits negative + f.fieldMax * 2 ^ f.fractionBits

/-- The quiet NaN of a clear sign: the exponent field all ones, and the top bit of the fraction. -/
def nan : Nat := f.fieldMax * 2 ^ f.fractionBits + 2 ^ (f.fractionBits - 1)

/-- The bits of a sign, a whole significand `m` and the power of two `e` of its last bit. A power past `maxScale` gives
an infinity. A significand below the hidden bit is subnormal, at the power `minScale`. -/
def encode (negative : Bool) (m : Nat) (e : Int) : Nat :=
  if f.maxScale < e then f.infinity negative
  else if m < 2 ^ f.fractionBits then f.signBits negative + m
  else f.signBits negative + (e - f.minScale + 1).toNat * 2 ^ f.fractionBits + (m - 2 ^ f.fractionBits)

/-- The significand and the power of two of a rational `a` above 0, rounded to the nearest, a tie to the even one. The
power is at least `minScale`. A carry into the next power gives the hidden bit alone at that power. -/
def roundMagnitude (a : Rat) : Nat × Int :=
  let e := max (floorLog2 a - (f.fractionBits : Int)) f.minScale
  let scaled := a * pow2 (-e)
  let n := scaled.floor.toNat
  let rest := scaled - (n : Rat)
  let m := if 1 / 2 < rest ∨ (rest = 1 / 2 ∧ n % 2 = 1) then n + 1 else n
  if m = 2 ^ (f.fractionBits + 1) then (2 ^ f.fractionBits, e + 1) else (m, e)

/-- The bits of the value of the format nearest a rational other than 0, with the sign of the rational. The rational 0
gives the zero of a clear sign. -/
def round (q : Rat) : Nat :=
  if q = 0 then f.zero false
  else
    let a := if q < 0 then -q else q
    let r := f.roundMagnitude a
    f.encode (q < 0) r.1 r.2

/-- The sum of two values. The sum of two zeros of a set sign is the zero of a set sign. Each other sum of 0 is the
zero of a clear sign. -/
def add (x y : Nat) : Nat :=
  if f.isNaN x ∨ f.isNaN y then f.nan
  else if f.isInf x ∧ f.isInf y then (if f.sign x = f.sign y then x else f.nan)
  else if f.isInf x then x
  else if f.isInf y then y
  else
    let q := f.value x + f.value y
    if q = 0 then f.zero (f.sign x && f.sign y) else f.round q

/-- The value with its sign bit turned over, as the C's unary minus gives it. -/
def neg (x : Nat) : Nat := if f.sign x then x - 2 ^ f.signPlace else x + 2 ^ f.signPlace

/-- The difference of two values: the sum of the first and the second with its sign turned over. -/
def sub (x y : Nat) : Nat := f.add x (f.neg y)

/-- The product of two values. Its sign is the exclusive or of the two signs. -/
def mul (x y : Nat) : Nat :=
  let negative := f.sign x ^^ f.sign y
  if f.isNaN x ∨ f.isNaN y then f.nan
  else if (f.isInf x ∧ f.isZero y) ∨ (f.isZero x ∧ f.isInf y) then f.nan
  else if f.isInf x ∨ f.isInf y then f.infinity negative
  else
    let q := f.value x * f.value y
    if q = 0 then f.zero negative else f.round q

/-- The quotient of two values. Its sign is the exclusive or of the two signs. -/
def div (x y : Nat) : Nat :=
  let negative := f.sign x ^^ f.sign y
  if f.isNaN x ∨ f.isNaN y then f.nan
  else if (f.isZero x ∧ f.isZero y) ∨ (f.isInf x ∧ f.isInf y) then f.nan
  else if f.isInf x then f.infinity negative
  else if f.isInf y then f.zero negative
  else if f.isZero y then f.infinity negative
  else
    let q := f.value x / f.value y
    if q = 0 then f.zero negative else f.round q

/-- `x < y`: false where either is a NaN. An infinity of a set sign is below each other value, and one of a clear
sign above. -/
def lt (x y : Nat) : Bool :=
  if f.isNaN x ∨ f.isNaN y then false
  else if f.isInf x then f.sign x && !(f.isInf y && f.sign y)
  else if f.isInf y then !f.sign y
  else decide (f.value x < f.value y)

/-- `x == y`: false where either is a NaN. Two zeros are equal whatever their signs. -/
def eq (x y : Nat) : Bool :=
  if f.isNaN x ∨ f.isNaN y then false
  else if f.isInf x ∨ f.isInf y then x = y
  else decide (f.value x = f.value y)

/-- `x <= y`. -/
def le (x y : Nat) : Bool := f.lt x y || f.eq x y

/-- `x > y`. -/
def gt (x y : Nat) : Bool := f.lt y x

/-- `x >= y`. -/
def ge (x y : Nat) : Bool := f.le y x

/-- The value of an integer, rounded to the format, as a C conversion gives it. -/
def ofInt (i : Int) : Nat := f.round (i : Rat)

/-- The whole part of a finite value toward 0, as the C's conversion to an integer gives it. -/
def truncate (x : Nat) : Int :=
  let q := f.value x
  if q < 0 then -((-q).floor) else q.floor

/-- The fraction of a NaN of the format `f` in the format `g`. The top bits keep their places, and the fraction takes a
1 at its top bit, as the conversions of x86 and of Arm do. -/
def nanFraction (g : Format) (x : Nat) : Nat :=
  let moved := if f.fractionBits ≤ g.fractionBits then f.fraction x * 2 ^ (g.fractionBits - f.fractionBits)
    else f.fraction x / 2 ^ (f.fractionBits - g.fractionBits)
  moved ||| 2 ^ (g.fractionBits - 1)

/-- The bits of the format `g` nearest the value of the bits `x` of the format `f`, as the C's conversion gives it. -/
def convert (g : Format) (x : Nat) : Nat :=
  if f.isNaN x then g.signBits (f.sign x) + g.fieldMax * 2 ^ g.fractionBits + f.nanFraction g x
  else if f.isInf x then g.infinity (f.sign x)
  else if f.isZero x then g.zero (f.sign x)
  else g.round (f.value x)

end Format

end Arith
