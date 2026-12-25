import Arith.Format

/-!
# arith, the functions of arith.c in the model

Each definition here has the steps of the function of `includes/base/arith/arith.c` of the same name. Each double operation
is the operation of `binary64` on the bits, and each literal is the double nearest the decimal that the C writes. A
constant expression of the C, as `1.0 / 6.0`, is the operation on the two literals, as the compiler folds it.

The C reads a double as a whole number with a conversion. `toLong` gives the value of that conversion where the C
defines it: a finite value whose whole part fits 64 bits. Elsewhere the C leaves the value undefined, and `toLong`
gives the value of the x86 conversion, the least value of 64 bits. No theorem reads that value.
-/

namespace Arith.Functions

/-- The double operations of the C. -/
def add (x y : Nat) : Nat := binary64.add x y
def sub (x y : Nat) : Nat := binary64.sub x y
def mul (x y : Nat) : Nat := binary64.mul x y
def div (x y : Nat) : Nat := binary64.div x y
def neg (x : Nat) : Nat := binary64.neg x
def lt (x y : Nat) : Bool := binary64.lt x y
def gt (x y : Nat) : Bool := binary64.gt x y
def le (x y : Nat) : Bool := binary64.le x y
def ge (x y : Nat) : Bool := binary64.ge x y
def eq (x y : Nat) : Bool := binary64.eq x y

/-- The double nearest a decimal of the C. -/
def lit (q : Rat) : Nat := binary64.round q

/-- The double of an integer, as the C converts it. -/
def ofInt (i : Int) : Nat := binary64.ofInt i

/-- The conversion of the C from a double to an integer of `width` bits with a sign. -/
def toSigned (width : Nat) (x : Nat) : Int :=
  if binary64.finite x then
    let t := binary64.truncate x
    if -(2 ^ (width - 1) : Int) ≤ t ∧ t < 2 ^ (width - 1) then t else -(2 ^ (width - 1))
  else -(2 ^ (width - 1))

/-- The conversion to `long long`. -/
def toLong (x : Nat) : Int := toSigned 64 x

/-- The conversion to `int`. -/
def toInt32 (x : Nat) : Int := toSigned 32 x

/-- The conversion of the C from a double to an integer of 64 bits with no sign: the whole part of a value from 0
to below `2 ^ 64`. -/
def toUnsigned (x : Nat) : Nat := (binary64.truncate x).toNat

/-- The constants of a double's bits: the sign bit, each bit but the sign, and the fraction field. -/
def signMask : Nat := 2 ^ 63
def notSign : Nat := 2 ^ 63 - 1
def fractionMask : Nat := 2 ^ 52 - 1
def wordMask : Nat := 2 ^ 64 - 1

def zero : Nat := 0
def one : Nat := lit 1
def two : Nat := lit 2
def three : Nat := lit 3
def half : Nat := lit (1 / 2)
def f64Max : Nat := lit 1.7976931348623157e308
def pi : Nat := lit 3.141592653589793

def bits (x : Nat) : Nat := x
def value (b : Nat) : Nat := b

def exponent (x : Nat) : Int := (((x >>> 52) &&& 0x7FF : Nat) : Int) - 1023

def finite (x : Nat) : Bool := ((x >>> 52) &&& 0x7FF) ≠ 0x7FF

def abs (x : Nat) : Nat := x &&& notSign

def signBit (x : Nat) : Bool := (x &&& signMask) ≠ 0

def copysign (magnitude sign : Nat) : Nat := (magnitude &&& notSign) ||| (sign &&& signMask)

def infinity : Nat := 0x7FF0000000000000

def nan : Nat := 0x7FF8000000000000

def whole (x : Nat) : Nat :=
  let e := exponent x
  if 52 ≤ e then x
  else if e < 0 then x &&& signMask
  else x &&& (wordMask - (2 ^ (52 - e.toNat) - 1))

def floor (x : Nat) : Nat :=
  let w := whole x
  if gt w x then sub w one else w

def ceil (x : Nat) : Nat :=
  let w := whole x
  if lt w x then add w one else w

def round (x : Nat) : Nat :=
  let w := whole x
  let left := sub x w
  if ge left half then add w one
  else if le left (lit (-1 / 2)) then sub w one
  else w

def roundEven (x : Nat) : Nat :=
  let w := whole x
  let left := abs (sub x w)
  if lt left half then w
  else
    let away := add w (copysign one x)
    if gt left half then away
    else
      let h := mul w half
      if eq (whole h) h then w else away

/-- The split of Veltkamp: the high part and the low part. -/
def split (v : Nat) : Nat × Nat :=
  let scaled := mul v (lit 134217729)
  let high := sub scaled (sub scaled v)
  (high, sub v high)

def productError (a b : Nat) : Nat :=
  let product := mul a b
  let (ah, al) := split a
  let (bh, bl) := split b
  add (add (add (sub (mul ah bh) product) (mul ah bl)) (mul al bh)) (mul al bl)

def roundWhole (x : Nat) : Int := toLong (round x)

def minimum (a b : Nat) : Nat := if lt b a then b else a

def maximum (a b : Nat) : Nat := if gt b a then b else a

def remainder (v by_ : Nat) : Nat := sub v (mul (floor (div v by_)) by_)

/-- One Newton step of the root. -/
def rootStep (v r : Nat) : Nat := mul half (add r (div v r))

/-- Two to a whole power from -1022 to 1023, by its exponent field. -/
def twoTo (power : Int) : Nat := ((power + 1023).toNat * 2 ^ 52) % 2 ^ 64

/-- The guess from the bits halved, refined by four steps of Newton. -/
def rootNormal (v : Nat) : Nat :=
  let r := (v >>> 1) + 0x1FF7A3BEA91D9B1B
  rootStep v (rootStep v (rootStep v (rootStep v r)))

def root (v : Nat) : Nat :=
  if le v zero then zero
  else if !finite v then v
  else if exponent v = -1023 then mul (rootNormal (mul v (twoTo 54))) (twoTo (-27))
  else rootNormal v

def halfPiHigh : Nat := lit 1.5707963267948966
def halfPiLow : Nat := lit 6.123233995736766e-17
def twoOverPi : Nat := lit 0.6366197723675814
def angleMax : Nat := lit 1.0e15

/-- A step of Horner's rule: the sum times `x`, plus `c`. -/
def horner (x sum c : Nat) : Nat := add (mul sum x) c

def sinSmall (s : Nat) : Nat :=
  let square := mul s s
  let sum := div one (lit 6227020800)
  let sum := horner square sum (neg (div one (lit 39916800)))
  let sum := horner square sum (div one (lit 362880))
  let sum := horner square sum (neg (div one (lit 5040)))
  let sum := horner square sum (div one (lit 120))
  let sum := horner square sum (neg (div one (lit 6)))
  add s (mul (mul s square) sum)

def cosSmall (s : Nat) : Nat :=
  let square := mul s s
  let sum := div (lit (-1)) (lit 87178291200)
  let sum := horner square sum (div one (lit 479001600))
  let sum := horner square sum (neg (div one (lit 3628800)))
  let sum := horner square sum (div one (lit 40320))
  let sum := horner square sum (neg (div one (lit 720)))
  let sum := horner square sum (div one (lit 24))
  let sum := horner square sum (neg half)
  add one (mul square sum)

/-- The quadrant count's two low bits and the rest of the angle. -/
def quadrant (a : Nat) : Nat × Nat :=
  let quarters := round (mul a twoOverPi)
  let left := sub (sub a (mul quarters halfPiHigh)) (mul quarters halfPiLow)
  (left, (toLong quarters % 4).toNat)

def sin (a : Nat) : Nat :=
  if gt (abs a) angleMax then zero
  else
    let (left, q) := quadrant a
    let s := sinSmall left
    let c := cosSmall left
    if q = 0 then s else if q = 1 then c else if q = 2 then neg s else neg c

def cos (a : Nat) : Nat :=
  if gt (abs a) angleMax then zero
  else
    let (left, q) := quadrant a
    let s := sinSmall left
    let c := cosSmall left
    if q = 0 then c else if q = 1 then neg s else if q = 2 then neg c else s

def tan (a : Nat) : Nat :=
  if gt (abs a) angleMax then zero
  else
    let (left, q) := quadrant a
    let s := sinSmall left
    let c := cosSmall left
    if q % 2 = 1 then neg (div c s) else div s c

def ln2High : Nat := lit 0.6931471803691238
def ln2Low : Nat := lit 1.9082149292705877e-10
def log2E : Nat := lit 1.4426950408889634
def expMax : Nat := lit 709
def expMin : Nat := lit (-745)


def exp (p : Nat) : Nat :=
  if gt p expMax then f64Max
  else if lt p expMin then zero
  else
    let count := round (mul p log2E)
    let left := sub (sub p (mul count ln2High)) (mul count ln2Low)
    let sum := div one (lit 479001600)
    let sum := horner left sum (div one (lit 39916800))
    let sum := horner left sum (div one (lit 3628800))
    let sum := horner left sum (div one (lit 362880))
    let sum := horner left sum (div one (lit 40320))
    let sum := horner left sum (div one (lit 5040))
    let sum := horner left sum (div one (lit 720))
    let sum := horner left sum (div one (lit 120))
    let sum := horner left sum (div one (lit 24))
    let sum := horner left sum (div one (lit 6))
    let sum := horner left sum half
    let sum := horner left sum one
    let sum := horner left sum one
    let w := toLong count
    let first := w.tdiv 2
    mul (mul sum (twoTo first)) (twoTo (w - first))

def rootTwo : Nat := lit 1.4142135623730951

/-- The odd series of the logarithm in the square of the ratio, to the term of 1/17. -/
def logSeries (square : Nat) : Nat :=
  let sum := div one (lit 17)
  let sum := horner square sum (div one (lit 15))
  let sum := horner square sum (div one (lit 13))
  let sum := horner square sum (div one (lit 11))
  let sum := horner square sum (div one (lit 9))
  let sum := horner square sum (div one (lit 7))
  let sum := horner square sum (div one (lit 5))
  let sum := horner square sum (div one (lit 3))
  horner square sum one

def log (v : Nat) : Nat :=
  if le v zero then neg f64Max
  else if !finite v then v
  else
    let (normal, below) := if exponent v = -1023 then (mul v (twoTo 54), (54 : Int)) else (v, 0)
    let e := exponent normal - below
    let m := (normal &&& fractionMask) ||| (1023 * 2 ^ 52)
    let (m, e) := if gt m rootTwo then (mul m half, e + 1) else (m, e)
    let ratio := div (sub m one) (add m one)
    let square := mul ratio ratio
    let sum := logSeries square
    add (mul (ofInt e) (add ln2High ln2Low)) (mul (mul two ratio) sum)

def pow (base power : Nat) : Nat :=
  if le base zero then zero else exp (mul power (log base))

def hypot (across down : Nat) : Nat := root (add (mul across across) (mul down down))

def tanEighth : Nat := lit 0.41421356237309503

def atanUnit (r : Nat) : Nat :=
  let folded := gt r tanEighth
  let small := if folded then div (sub r one) (add r one) else r
  let square := mul small small
  let sum := div (lit (-1)) (lit 27)
  let sum := horner square sum (div one (lit 25))
  let sum := horner square sum (neg (div one (lit 23)))
  let sum := horner square sum (div one (lit 21))
  let sum := horner square sum (neg (div one (lit 19)))
  let sum := horner square sum (div one (lit 17))
  let sum := horner square sum (neg (div one (lit 15)))
  let sum := horner square sum (div one (lit 13))
  let sum := horner square sum (neg (div one (lit 11)))
  let sum := horner square sum (div one (lit 9))
  let sum := horner square sum (neg (div one (lit 7)))
  let sum := horner square sum (div one (lit 5))
  let sum := horner square sum (neg (div one (lit 3)))
  let sum := horner square sum one
  let arc := mul small sum
  if folded then add (div pi (lit 4)) arc else arc

def atan (r : Nat) : Nat :=
  let size := abs r
  let arc := if gt size one then sub (div pi two) (atanUnit (div one size)) else atanUnit size
  if lt r zero then neg arc else arc

def log1p (v : Nat) : Nat :=
  if lt v (lit (-1 / 4)) || gt v (lit (1 / 4)) then log (add one v)
  else
    let ratio := div v (add two v)
    let square := mul ratio ratio
    mul (mul two ratio) (logSeries square)

/-- The steps of the loop of `arith_expm1`, from the term `term` down to 2. -/
def expm1Steps (p : Nat) : Nat → Nat → Nat
  | 0, sum => sum
  | term + 1, sum => if term + 1 ≤ 1 then sum else expm1Steps p term (add one (mul (div p (ofInt (term + 1))) sum))

def expm1 (p : Nat) : Nat :=
  if lt p (lit (-1 / 2)) || gt p half then sub (exp p) one
  else mul p (expm1Steps p 18 one)

def atan2 (down across : Nat) : Nat :=
  if gt across zero then atan (div down across)
  else if lt across zero then add (atan (div down across)) (if ge down zero then pi else neg pi)
  else if gt down zero then div pi two
  else if lt down zero then neg (div pi two)
  else zero

def acos (c : Nat) : Nat :=
  let bounded := minimum (maximum c (lit (-1))) one
  if le bounded (lit (-1)) then pi
  else mul two (atan (root (div (sub one bounded) (add one bounded))))

def frexp (v : Nat) : Nat × Int :=
  if eq v zero || !finite v then (v, 0)
  else
    let (normal, below) := if exponent v = -1023 then (mul v (twoTo 54), (54 : Int)) else (v, 0)
    let power := exponent normal + 1 - below
    let retained := normal &&& (signMask ||| fractionMask)
    (retained ||| (1022 * 2 ^ 52), power)

def log2 (v : Nat) : Nat :=
  if le v zero then neg f64Max
  else
    let (m, power) := frexp v
    add (ofInt (power - 1)) (mul (log (mul m two)) log2E)

/-- The loop of `arith_ldexp` that scales up by `2 ^ 1023` while the power left is past 1023, then down by
`2 ^ -969` while it is below -1022. The fuel bounds the steps. -/
def ldexpUp : Nat → Nat → Int → Nat × Int
  | 0, scaled, left => (scaled, left)
  | fuel + 1, scaled, left =>
    if 1023 < left then ldexpUp fuel (mul scaled (twoTo 1023)) (left - 1023) else (scaled, left)

def ldexpDown : Nat → Nat → Int → Nat × Int
  | 0, scaled, left => (scaled, left)
  | fuel + 1, scaled, left =>
    if left < -1022 then ldexpDown fuel (mul scaled (twoTo (-969))) (left + 969) else (scaled, left)

def ldexp (v : Nat) (power : Int) : Nat :=
  let fuel := power.natAbs / 969 + 1
  let (up, left) := ldexpUp fuel v power
  let (down, left) := ldexpDown fuel up left
  mul down (twoTo left)

def isNaN (x : Nat) : Bool := !finite x && (x &&& fractionMask) ≠ 0

def isInfinite (x : Nat) : Bool := !finite x && (x &&& fractionMask) = 0

def floorWhole (x : Nat) : Int := toLong (floor x)

def ceilWhole (x : Nat) : Int := toLong (ceil x)

def rootWholeMax : Nat := 0xFFFFFFFF

/-- The step down of `arith_root_whole`: one less while the square is past `square`. -/
def rootDown (square : Nat) : Nat → Nat → Nat
  | 0, r => r
  | fuel + 1, r => if square < r * r then rootDown square fuel (r - 1) else r

/-- The step up of `arith_root_whole`: one more while the square of the next is at most `square`. -/
def rootUp (square : Nat) : Nat → Nat → Nat
  | 0, r => r
  | fuel + 1, r => if r < rootWholeMax ∧ (r + 1) * (r + 1) ≤ square then rootUp square fuel (r + 1) else r

def rootWhole (square : Nat) : Nat :=
  let guess := toUnsigned (root (ofInt square))
  let guess := if rootWholeMax < guess then rootWholeMax else guess
  let down := rootDown square (guess + 1) guess
  rootUp square (rootWholeMax + 1) down

def clamp (v least most : Nat) : Nat := minimum (maximum v least) most

def cbrtUp : Nat := lit 18014398509481984
def cbrtDown : Nat := lit 3.814697265625e-06

/-- One Newton step of the cube root. -/
def cbrtStep (size r : Nat) : Nat := div (add (mul two r) (div size (mul r r))) three

def cbrt (v : Nat) : Nat :=
  if eq v zero || !finite v then v
  else
    let size := abs v
    let (size, after) := if exponent size = -1023 then (mul size cbrtUp, cbrtDown) else (size, one)
    let r := size / 3 + 0x2A9F7893782DA1CE
    let r := cbrtStep size (cbrtStep size (cbrtStep size (cbrtStep size (cbrtStep size r))))
    copysign (mul r after) v

def exp2 (p : Nat) : Nat :=
  if isNaN p then p
  else if ge p (lit 1024) then f64Max
  else if lt p (lit (-1075)) then zero
  else
    let w := floor p
    let fraction := sub p w
    let scale := if eq fraction zero then one else exp (mul fraction (add ln2High ln2Low))
    ldexp scale (toInt32 w)

def log10E : Nat := lit 0.4342944819032518

def log10 (v : Nat) : Nat := if le v zero then neg f64Max else mul (log v) log10E

def asin (s : Nat) : Nat :=
  let bounded := clamp s (lit (-1)) one
  if ge bounded one then div pi two
  else if le bounded (lit (-1)) then neg (div pi two)
  else atan (div bounded (root (mul (sub one bounded) (add one bounded))))

/-! ## The float entries -/

/-- A float widened to a double, and a double narrowed to a float, as the C converts them. -/
def widen (x : Nat) : Nat := binary32.convert binary64 x
def narrow (x : Nat) : Nat := binary64.convert binary32 x

def floorF32 (v : Nat) : Nat := narrow (floor (widen v))
def ceilF32 (v : Nat) : Nat := narrow (ceil (widen v))
def roundF32 (v : Nat) : Nat := narrow (round (widen v))
def absF32 (v : Nat) : Nat := narrow (abs (widen v))
def minF32 (a b : Nat) : Nat := if binary32.lt b a then b else a
def maxF32 (a b : Nat) : Nat := if binary32.gt b a then b else a
def rootF32 (v : Nat) : Nat := narrow (root (widen v))
def sinF32 (a : Nat) : Nat := narrow (sin (widen a))
def cosF32 (a : Nat) : Nat := narrow (cos (widen a))
def powF32 (b p : Nat) : Nat := narrow (pow (widen b) (widen p))
def hypotF32 (a d : Nat) : Nat := narrow (hypot (widen a) (widen d))
def acosF32 (c : Nat) : Nat := narrow (acos (widen c))
def atan2F32 (d a : Nat) : Nat := narrow (atan2 (widen d) (widen a))
def expF32 (p : Nat) : Nat := narrow (exp (widen p))
def remainderF32 (v b : Nat) : Nat := narrow (remainder (widen v) (widen b))
def roundWholeF32 (v : Nat) : Int := roundWhole (widen v)
def floorWholeF32 (v : Nat) : Int := floorWhole (widen v)
def ceilWholeF32 (v : Nat) : Int := ceilWhole (widen v)
def clampF32 (v least most : Nat) : Nat := minF32 (maxF32 v least) most
def cbrtF32 (v : Nat) : Nat := narrow (cbrt (widen v))
def tanF32 (a : Nat) : Nat := narrow (tan (widen a))
def asinF32 (s : Nat) : Nat := narrow (asin (widen s))
def atanF32 (r : Nat) : Nat := narrow (atan (widen r))
def logF32 (v : Nat) : Nat := narrow (log (widen v))
def log2F32 (v : Nat) : Nat := narrow (log2 (widen v))

end Arith.Functions
