# 04. Types

Chapter key: `type`

> **Status:** Drafted (partial). Specified: numeric types (integers and
> floats), structs, distinct types, enums, optional types, strings, characters, the standard
> collections, maps and sets, and grids. Not yet designed: fixed-size arrays, SIMD
> vector types, and const generics.

## Numeric types

**type.num.1** — The signed integer types are `i8`, `i16`, `i32` and `i64`.
The unsigned integer types are `u8`, `u16`, `u32` and `u64`. The
floating-point types are `f32` and `f64`. *(ADR 0055)*

**type.num.2** — `int` is an alias for `i64`, and `float` is an alias for
`f64`. *(ADR 0055)*

**type.num.3** — An integer literal with no other type constraint has type
`int`. A floating-point literal with no other type constraint has type
`float`. *(ADR 0055)*

**type.num.4** — `int` and `i64` are both canonical spellings, as are `float`
and `f64`. The formatter MUST NOT rewrite one into the other. *(ADR 0059)*

**type.num.5** — Integer types support `+ - * / %`, unary `-` and the
comparisons `== != < <= > >=`. Sizes, lengths and indexes have type `int`
(this is the size and index type of `plat.ptr.2`). *(ADR 0116)*

**type.num.6** — `float` (`f64`) supports `+ - * /`, unary `-`, `+= -= *= /=`
and `== != < <= > >=`, all as IEEE 754 binary64 (round to nearest, ties to
even). It has no `%` or `%=`. Nothing traps: overflow gives `inf` or `-inf`,
and `x / 0.0` gives `inf`, `-inf` or `nan`. `nan` is unequal to everything,
itself included. Every `<`, `<=`, `>` and `>=` with a `nan` operand is false,
and `-0.0 == 0.0`. These operators are IEEE wherever they are written,
including in generic code through an `Eq` or `Ord` bound (an amendment of
`trait.std.1–2` for `float` only). There is no implicit conversion between
`int` and `float` (`trait.op.3`): write `n.to_float()` or `x.to_int()`
(`type.num.9`). `float` implements `Eq`, `Ord` and `ToStr`. It isn't `Hash`
(`trait.auto.5`). *(ADR 0130)*

```ail fragment
a := 0.1 + 0.2          # 0.30000000000000004
b := 1.0 / 0.0          # inf: no trap
c := 0.0 / 0.0          # nan; c == c is false
```

**type.num.7** — The text form of a `float` (`ToStr`, interpolation, and
inside other values) is Python's `repr`. The digits are the shortest decimal
that reads back as the same value; if several are equally short, the one
closest to the exact value, and of two equally close the one with the even last digit. Write the value as d.ddd × 10^e. If
`-4 <= e < 16`, use fixed notation with at least one digit after the `.`.
Otherwise use `d[.ddd]e±XX`: the sign is always written, the exponent has at
least two digits, and the mantissa has no `.0`. The special forms are `inf`,
`-inf`, `nan` (never `-nan`) and `-0.0`. *(ADR 0130)*

```ail fragment
"{1000.0}"              # 1000.0
"{0.0001}"              # 0.0001
"{-0.0}"                # -0.0
"{1e16}"                # 1e+16
"{0.00001}"             # 1e-05
"{1.5e300}"             # 1.5e+300
"{5e-324}"              # 5e-324
"{123456789012345678.0}"  # 1.2345678901234568e+17
```

**type.num.8** — `s.to_float()` returns a `float?`. `s` MUST be an optional
`-` or `+`, then digits, then an optional `.` and digits, then an optional
exponent (`e` or `E`, an optional sign, digits); or exactly `inf`, `-inf` or
`nan`, so every text form of `type.num.7` reads back. The digits before the
`.` or those after it may be missing, not both, so `.5`, `-.5`, `+1` and `1.`
read as 0.5, -0.5, 1.0 and 1.0 (the forms of CSS, SVG and JSON-adjacent
formats), while `.`, `+`, `-` and `.e1` make the result `none`. A `_`, spaces,
a second sign and a `+` before `inf` or `nan` make the result `none`. The result is correctly rounded
(nearest, ties to even). Overflow gives `inf` or `-inf` (as Python does), and
underflow gives a subnormal or `±0.0`; `"-0"` gives `-0.0`. Float literals
are correctly rounded too; a literal that overflows is a `lex.num.3` error.
*(ADR 0130, 1443)*

```ail fragment
print("2.5E-3".to_float())    # 0.0025
print("1e999".to_float())     # inf
print("-0".to_float())        # -0.0
print("+1".to_float())        # 1.0
print(".5".to_float())        # 0.5
print("1.".to_float())        # 1.0
print(".".to_float())         # none
```

**type.num.9** — `x.abs()`, `x.floor()`, `x.ceil()`, `x.round()` and
`x.sqrt()` return a `float`. `round` rounds halves away from zero (Rust, Go
and Swift; Python's `round(2.5)` is 2). `floor`, `ceil`, `round` and `sqrt`
keep the sign of zero, so `(-0.4).round()` is `-0.0`. `sqrt` of a negative
number is `nan`. `x.to_int()` returns an `int`: it truncates toward zero, and
traps on `nan` or when the truncated value is outside `int`. `n.to_float()`
rounds to nearest, ties to even, and never traps. *(ADR 0130)*

**type.num.16** — `x.sin()`, `x.cos()`, `x.tan()`, `x.atan()`, `x.exp()`,
`x.ln()` (the natural logarithm), `x.log10()` and `x.cbrt()` return a
`float`; so do `x.atan2(y)`, `x.pow(y)` and `x.hypot(y)` for a `float` `y`
(`x` is the first argument: `atan2(x, y)` is the angle of `(y, x)`, as in
Rust, and `pow` is `x` raised to `y`). Special arguments give the IEEE 754
and C99 Annex F results: `nan` for `sin` of an infinity and for `ln` of a
negative number; `pow(1, y)` and `pow(x, 0)` are `1` even for `nan`; `atan2`
keeps the sign of zero; `hypot` of an infinity is infinite even beside a
`nan`. For finite arguments the result is within one unit in the last place
of the platform's libm, except that `log10` may differ by two units; the
platforms' libms may differ from each other by the same bound, so the last
bit of these results isn't fixed across operating systems (as for
std.tensor.13). The native backend meets the same bound. *(ADR 0592)*

**type.num.10** — An integer literal whose expected type is `float` is a
float literal. Only literals (and `-` applied to a literal) convert: an
expression of type `int` never does. *(ADR 0130)*

```ail skip=context
struct Stats
    total float

s := Stats(total: 0)    # 0 is the float 0.0
mut t := 0.0
t += 1                  # 1 is the float 1.0
y := t * 2              # 2 is the float 2.0
z := t * n              # compile-time error if n is an int: write n.to_float()
```

**type.num.11** — `cmp` on `float` is a total order: numbers compare in
numeric order, `-0.0` is `Equal` to `0.0`, and `nan` is `Equal` to `nan` and
`Greater` than every number (`nan` sorts last). `sort`, `sorted`, `min`, `max`
(`type.coll.11`), and the ordering of composite types (`List[float]`, and
derived `Ord` on a struct with a `float` field) use this `cmp`, so their
results are deterministic. For `float` alone, `a.cmp(b) == Equal` doesn't
imply `a == b`. *(ADR 0130)*

```ail fragment
n := 0.0 / 0.0
print([2.0, n, 1.0].sorted())  # [1.0, 2.0, nan]
print(n < 1.0)                 # false: the operator is IEEE
```

> **Note:** float literal patterns are an error (`expr.match.7`). The same
> holds for `f32`.

**type.num.12** — `int` has these methods. *(ADR 0137)*
- `checked_rem(-1)` is `some(0)`, never `none`, because `MIN % -1` is `0`
  (`expr.arith.5`); to report overflow for the smallest value `%` -1, test for
  that case yourself.
- `checked_add`, `checked_sub`, `checked_mul`, `checked_div`, `checked_rem`
  and `checked_neg` return an `int?`: `none` on overflow or a zero divisor.
  `checked_div(-1)` of the smallest value is `none`.
- `wrapping_add`, `wrapping_sub`, `wrapping_mul` and `wrapping_neg` wrap in
  two's complement and return an `int`.
- `saturating_add`, `saturating_sub` and `saturating_mul` clamp to the
  minimum or maximum `int` and return an `int`.
- `abs()` traps on the minimum `int`.
- `b.pow(e)` is `b` multiplied by itself `e` times, an `int` (`b.pow(0)` is 1).
  It traps (`expr.arith.1`) when `e` is negative or the result does not fit;
  a `float` power is `x.pow(y)` (`type.num.16`). *(ADR 1178)*
- `to_float()` (`type.num.9`) and `to_hex()` (`type.str.8`).

These satisfy `expr.arith.2` for addition, subtraction, multiplication and
negation. Division and remainder have the checked forms only; wrapping and
saturating division are deferred. `a.min(b)` and `a.max(b)` of two `int`
values are the default methods of `Ord` (ADR 0137).

```ail fragment
x := 9223372036854775807
print(x.checked_add(1))        # none
print(x.wrapping_add(1))       # -9223372036854775808
print(x.saturating_add(1))     # 9223372036854775807
```

**type.num.13** — A sized number is a value of one of the types of
`type.num.1` other than `int` and `float`. Its literals are typed by context: an
integer literal whose expected type is a sized integer type (a parameter, a
field, a return value, or the other operand of an operator, written on either
side) has that type; it MUST fit, or the program is rejected. A `-` applied to
a literal belongs to the literal, so `-128` is an `i8`. An integer or float
literal whose expected type is `f32` is an `f32`. With no expected type a
literal is an `int` or a `float` (`type.num.3`). *(ADR 0194)*

**type.num.14** — Arithmetic, unary `-` and comparison on sized numbers are
defined only between two values of the same type; there is no implicit
widening or conversion (`trait.op.3`). The sized integers support what `int`
does (`type.num.5`), and a result outside the type traps (`expr.arith.1`,
`expr.arith.3`); unary `-` isn't defined for the unsigned types. `f32` follows
`type.num.6` in single precision and has no `%`. Every sized number is `Eq` and
`Ord`; every one but `f32` is `Hash`. A sized integer has the methods of
`type.num.12` (`checked_*`, `wrapping_*`, `saturating_*`, `abs`, `to_hex`,
computed in the type; `checked_neg`, `wrapping_neg` and `abs` for the signed
types only), and `f32` has `abs`, `floor`, `ceil`, `round`, `sqrt` and `exp` (`type.num.20`) in
single precision. Text forms follow `type.num.7` (an `f32` uses the shortest
digits that read back as an `f32`). *(ADR 0194)*

**type.num.15** — Conversions are explicit methods named for the target:
`to_i8`, `to_i16`, `to_i32`, `to_u8`, `to_u16`, `to_u32`, `to_u64` and `to_f32`
on any integer type (including `int`), `to_f32` on `float`, and `to_int` and
`to_float` back to `int` and `float` from any sized number. An integer
conversion is exact and traps (`type.num.15`) when the value doesn't fit; a
float conversion rounds to nearest, ties to even, and never traps, except
`to_int` of an `f32`, which is `type.num.9`'s. *(ADR 0195)*

```ail fragment
a := 300.to_u16()       # a u16
b := a.to_u32() * 2     # a u32: 600
c := 0.5.to_f32() + 1   # an f32: 1 is a float literal
```

**type.num.20** — `x.exp()` of an `f32` is an `f32`: `exp32` of `std.gpu.26`, 0 below -87, infinity from 88 on, a
NaN as it is, otherwise Cephes' `expf` with each operation rounded to `f32` (within about 2 units of the last place of
the true value; `x.to_float().exp().to_f32()` is the correctly rounded one more often, at about twice the cost).
*(ADR 1599, provisional)*

```ail rules=type.num.20
fn main()
    print(1.0.to_f32().exp())
    print((-100.0).to_f32().exp())
```

## Structs

**type.struct.1** — A struct type is declared with the keyword `struct`, its
name, and an indented block containing one field declaration per line.
*(ADR 0052)*

**type.struct.2** — A field declaration is written `name Type`. *(ADR 0052,
ADR 0037)*

```ail fragment
struct User
    id int
    name str
    email str?
```

**type.struct.3** — A struct value is constructed by the type name followed
by a parenthesised, comma-separated list of arguments. An argument is named
(`field: value`), shorthand (a bare local name equal to a field's name, which
sets that field), or positional (any other expression). *(ADR 0058,
ADR 0142)*

```ail skip=context
u := User(id: 7, name: "Ada", email: none)
```

**type.struct.4** — A struct literal MUST set every field of the struct
that has no default (`type.struct.8`) exactly once, and no field twice. Named and shorthand arguments may come in any order. Missing,
unknown and repeated fields are compile-time errors. *(ADR 0113, ADR 0142)*

**type.struct.5** — A struct's field names MUST be distinct. Each value in a
struct literal MUST have its field's type. *(ADR 0117)*

**type.struct.6** — `e.f` reads field `f` of `e`. The type of `e` MUST be a
struct that declares `f`. *(ADR 0117)*

**type.struct.7** — Positional arguments fill the fields not set by named or
shorthand arguments, in declaration order. They are allowed only when the
fields they fill have pairwise different declared types, so that a swap is
always a type error; two fields whose types are type parameters count as the
same type. Otherwise it's a compile-time error whose help names the fields.
*(ADR 0142)*

```ail error=type.struct.7
struct Pos
    row int
    col int

Pos(row, col)          # shorthand: locals named row and col
Pos(row: r, col: c)    # named
Pos(r, c)              # error: row and col are both int
```

**type.struct.8** — A struct field may declare a default, written
`name Type = value`. A struct literal that leaves the field out gets that
value; naming the field sets it as usual. The value MUST be a plain constant
of the field's type: literals, `none`, `[]`, `{}`, `List[T]()`, `Map[K, V]()`,
`Set[T]()`, and lists, sets, maps, tuples and a leading `-` of them, or a
variant without fields written `Enum.Variant` (`mode Mode = Mode.Fast`), named
as it is in the struct's own module. It names no constant or function, so it
reads the same wherever the literal is written and has no effect; anything
else is a compile-time error. Each
literal gets its own fresh value. A generic struct's default is typed with
its type parameters, so `items List[T] = []` is fine and `x T = 0` is not. A
variant's field has no default. A missing field's error says which fields
may be left out. An empty `impl Default` (`trait.assoc.1`) keeps a field's declared
default and uses the field type's default for the others. *(ADR 1076, 1420)*

```ail skip=context
struct Config
    name str
    retries int = 3
    tags List[str] = []

c := Config(name: "a")          # retries 3, no tags
d := Config(name: "b", retries: 9)
```

```ail
enum Mode
    Fast
    Slow

struct Job
    mode Mode = Mode.Fast

fn main()
    print(Job().mode == Mode.Fast)
```

```ail error=type.struct.8
struct Bad
    a int = len("abc")          # error: a default has no calls or names
```

## Distinct types

**type.distinct.1** — `type Name = Base` at the top level declares a
distinct type: a new type with the values of `Base`, which MUST be a
built-in scalar: `int`, a sized number (`type.num.1`), `float`, `str`,
`bool`, `char` or `bytes`. It takes no type parameters, and `pub type`
exports it (`mod.vis.1`). A distinct type is never the same type as its
base, nor as another distinct type over the same base. *(ADR 1103)*

```ail rules=type.distinct.1,type.distinct.2,type.distinct.3
type UserId = int
type OrderId = int

fn owner(order OrderId) UserId
    UserId(int(order) / 100)

fn main()
    o := OrderId(4207)
    u := owner(o)
    print(int(u))           # 42
```

```ail error=type.distinct.1
type Ids = List[int]        # error: a distinct type wraps a built-in scalar; declare a struct

fn main()
    print(1)
```

**type.distinct.2** — `Name(x)` makes a value of the distinct type from one
positional argument of its base type; a literal is written there
(`UserId(3)`). It is the only conversion into a distinct type: a value of
the base or of another type where the distinct type is expected is a type
error, as is a distinct value where its base is expected. *(ADR 1103)*

```ail error=type.distinct.2
type UserId = int

fn main()
    id := UserId("42")      # error: `UserId(...)` takes `int`
    print(int(id))
```

**type.distinct.3** — `Base(x)`, the name of a distinct type's base called on
one of its values, gives the value as the base: `int(id)`, `str(name)`. The
name MUST be the base (`i64` is `int` and `f64` is `float`); another is an
error. A distinct type has no fields and no methods of its own (except the
standard traits of `type.distinct.5`): convert it first, `str(name).len()`.
*(ADR 1103)*

```ail error=type.distinct.3
type Name = str

fn main()
    n := Name("Ada")
    print(n.len())          # error: no method `len`; write `str(n).len()`
```

**type.distinct.4** — The base's operators work on two operands of the same
distinct type: `+ - * / %` give the distinct type, unary `-` and `not` keep
it, and `== != < <= > >=` give `bool`. Mixing a distinct type with its base
or with another type in an operator is an error whose help shows both
conversions. *(ADR 1103)*

```ail rules=type.distinct.4
type Meters = float

fn main()
    a := Meters(1.5)
    b := Meters(2.0)
    total := a + b
    print(float(total))     # 3.5
    print(a < b)            # true
    print(float(-a))        # -1.5
```

```ail error=type.distinct.4
type Meters = float

fn main()
    a := Meters(1.5)
    print(float(a + 2.0))   # error: write `a + Meters(2.0)` or `float(a) + 2.0`
```

**type.distinct.5** — A distinct type has the standard traits of its base, with
the base's behaviour: `Eq`, `Ord`, `Hash`, `ToStr`, `ToJson`, `FromJson` and
`Default` (`trait.std.1`). It prints and interpolates as its base, is a map
key, a set element and sortable when the base is, and a derived `ToJson` or
`FromJson` writes and reads it as the bare base value. A program's own traits
don't pass through. *(ADR 1103)*

```ail rules=type.distinct.5
type UserId = int

struct User
    id UserId
    name str

impl ToJson for User
impl FromJson for User

fn main()
    mut names := Map[UserId, str]()
    names[UserId(7)] = "Ada"
    print(names[UserId(7)])               # Ada
    ids := [UserId(3), UserId(1), UserId(2)].sorted()
    print("{ids[0]} {ids.len()}")         # 1 3
    u := User(id: UserId(7), name: "Ada")
    text := u.to_json().to_text()
    print(text)                           # {"id":7,"name":"Ada"}
    doc := parse_json(text) else return
    back := User.from_json(doc) else return
    print(back == u)                      # true
```

**type.distinct.6** — A distinct type declares no methods and no `impl`;
behaviour goes in functions that take it. *(ADR 1103)*

```ail error=type.distinct.6
type UserId = int

fn UserId.next(self) UserId     # error: write `fn next_id(id UserId) UserId`
    UserId(int(self) + 1)

fn main()
    print(int(UserId(1).next()))
```

**type.distinct.7** — In native code a distinct type has its base's
representation: a `Cents` is an `int` in a register, a `List[Cents]` is a
list of ints, and `Cents(x)` and `int(x)` cost nothing. *(ADR 1103)*

```ail rules=type.distinct.7
type Cents = int

fn total(prices List[Cents]) Cents
    mut acc := Cents(0)
    for p in prices
        acc = acc + p
    acc

fn main()
    print(int(total([Cents(250), Cents(199)])))    # 449
```

## Enums

**type.enum.1** — An enum (sum) type is declared with the keyword `enum`, its
name, and an indented block containing one variant per line. *(ADR 0053)*

**type.enum.2** — A variant either carries no data or carries a parenthesised
list of fields, each written `name Type`. *(ADR 0053)*

```ail fragment
enum Shape
    Circle(r float)
    Rect(w float, h float)
    Empty
```

**type.enum.3** — Where the expected type of an expression or pattern is a
known enum type, its variants MAY be written without qualification
(`Circle(r)`). Elsewhere they MUST be qualified with the enum name
(`Shape.Circle(r)`). *(ADR 0057)*

```ail error=type.enum.3
enum Shape
    Circle(r int)
    Rect(w int, h int)

fn area(s Shape) int
    match s
        Circle(r) => 3 * r * r
        Rect(w, _) => w * w

fn main()
    c := Circle(2)
    print(area(c))
```

```ail
enum Shape
    Circle(r int)
    Rect(w int, h int)

fn area(s Shape) int
    match s
        Circle(r) => 3 * r * r
        Rect(w, _) => w * w

fn main()
    print(area(Circle(2)))
```

**type.enum.4** — The canonical form omits the qualification wherever
`type.enum.3` permits it. *(ADR 0057)*

```ail rules=type.enum.4
enum Shape
    Circle(r int)
    Rect(w int, h int)

fn area(s Shape) int
    match s
        Circle(r) => 3 * r * r
        Rect(w, _) => w * w

fn main()
    print(area(Shape.Circle(2)))
```

**type.enum.5** — An enum's variant names MUST be distinct. *(ADR 0117)*

**type.enum.6** — A variant with data is constructed like a struct literal
(`type.struct.3–4`, `type.struct.7`): `Circle(r: 1.0)`, or `Circle(1.0)`.
*(ADR 0123, ADR 0142)*

```ail rules=type.enum.6
enum Shape
    Circle(r int)
    Rect(w int, h int)

fn area(s Shape) int
    match s
        Circle(r) => 3 * r * r
        Rect(w, _) => w * w

fn main()
    print(area(Rect(w: 2, h: 3)))
```

**type.enum.7** — A string literal compared with `==` or `!=` to an enum value,
or written as a pattern of a `match` on one, is a compile-time error: an enum
is never equal to a string. When the string is a variant's name in snake case
(`"not_found"` for `NotFound`), the diagnostic carries a machine-applicable
fix that writes the variant (`fix.edit.1`). The kinds of the standard
library's errors are enums (`std.err.1`), so a misspelt kind is a
compile-time error, not a test that is never true. *(ADR 1068)*

```ail error=type.enum.7
fn main()
    text := fs.read_text("notes.txt") else err
        if err.kind == "not_found"
            print("missing")
        ""
    print(text)
```

**type.enum.20** — An enum whose variants have no fields, and that declares no
function of the same name, has three functions without being written.
`Color.variants()` returns a `List[Color]` of every variant in declaration
order. `Color.from_str(s)` returns the `Color?` whose variant name is exactly
`s`, and `none` for any other text. `c.name()` returns the variant's name as a
`str`, without the enum's name (`Red`, where `print(c)` shows `Color.Red`). A call with the wrong number of arguments, or
a `from_str` argument that isn't a `str`, is a compile-time error. *(ADR 1087)*

```ail rules=type.enum.20
enum Color
    Red
    Green

fn main()
    for c in Color.variants()
        print(c.name())              # Red, then Green
    print(Color.from_str("Green"))   # Color.Green
    print(Color.from_str("green"))   # none
```

```ail rules=type.enum.7
fn main()
    text := fs.read_text("notes.txt") else err
        if err.kind == NotFound
            print("missing")
        ""
    print(text)
```

## Optional types

**type.opt.1** — [definitional] AIL has no null value. *(ADR 0048)*

**type.opt.2** — `T?` denotes an optional value of type `T`. It is exactly
equivalent to `Option[T]`. *(ADR 0048)*

**type.opt.3** — The canonical form of an optional type is `T?`.
*(ADR 0048)*

```ail skip=context
fn find(id i64) User?
    ...
```

> **Note:** see also `plat.ptr.2` (the 64-bit size and index type) and
> `expr.arith.*` (integer arithmetic).

**type.opt.4** — `none` is the absent value of every optional type.
*(ADR 0093)*

**type.opt.5** — Where a value of type `T?` is expected, a value of type `T`
converts implicitly to a present optional. A `T?` where a `T` is wanted is an error; for `s.to_int()` on text, whose
result is `int?`, the help names the call and the fix wraps it, `(s.to_int() else 0)` (a guess: the default is the
author's choice). *(ADR 0093, ADR 1211)*

**type.opt.6** — `T??` is an optional whose content is an optional `T?`; it
is a different type from `T?`. Any number of `?` may follow a type. A value
of type `T??` arises from collection methods on optional elements, for
example `m.get(k)` on a `Map[K, V?]` and `xs.last()` on a `List[T?]`.
*(ADR 0209)*

**type.opt.7** — `none` is the absent value of the outermost level. `e else
d`, `e?` and `if v := e` act on that level only and give an optional of the
inner type: `m.get(k) else none` flattens a `V??` to a `V?`. A present value
whose content is `none` is not `none`: `==` compares every level, and the
text form of the present-but-empty value of a `T??` is `some(none)`. A `T`
converts to a `T??` (`type.opt.5`, twice). *(ADR 0209)*

**type.opt.8** — A `T?` does not convert to a `T??`, because its `none` would
be ambiguous between the two levels. The error is the ordinary mismatch with
a help that says so. *(ADR 0209)*

```ail fragment
fn lookup(m Map[str, int?], k str) int??
    m.get(k)

fn flat(m Map[str, int?], k str) int?
    lookup(m, k) else none
```

```ail error=expr.block.2
fn lift(v int?) int??
    v

fn main()
    print(lift(none))
```

## Function types

**type.fn.1** — `fn(A, B) R` is the type of a function value that takes
arguments of types `A` and `B` and returns `R`; with no result it is
`fn(A, B)`. A function type is a type like any other: it can be a parameter,
a result, a local, a struct field or a list element. It has no equality, hash
or text form. *(ADR 0455)*

**type.fn.2** — The name of a declared function, used where a value is
expected and not called, is a function value of its type: `f := double`. The
function MUST be a top-level function that is not generic, not a test, and has
no `mut` or `move` parameter; anything else is an error. A function that fails
is a value of a failing function type (`type.fn.6`). A local of the same name
hides the function. Naming a function as a value counts as calling it for
effect inference (`eff.infer.3`, `eff.pure.1`). *(ADR 0455, ADR 1067)*

**type.fn.3** — A value of function type is called like a function:
`f(x)`, or `(s.run)(x)` for a field and `pick(name)(x)` for a result. The
arguments are passed by position, `mut` is not allowed, and each must fit the
parameter type (`expr.call.1`, `expr.call.2`). Calling a function value adds no
effect of its own. A function literal (`type.fn.4`) makes a function value
without declaring a function. *(ADR 0456, ADR 1067)*

```ail rules=type.fn.1,type.fn.2,type.fn.3
fn double(n int) int
    n * 2

fn apply(f fn(int) int, x int) int
    f(x)

fn main()
    print("{apply(double, 4)}")
```

**type.fn.4** — A function literal `|a, b| e` is a function value whose
parameters are `a` and `b` and whose result is the value of the expression
`e`; `|| e` takes no parameters. The body is one expression and MUST start on
the line of the parameters. Each parameter's type is the matching parameter
type of the function type the context expects (an annotation, a parameter, a
field, a result); where none is expected it MUST be written after the name,
`|x int| x + 1`, and a written type MUST equal an expected one. Where the
context's type is unknown because an earlier error was reported (a method
called on a value whose type failed), a parameter without a written type is
not a further error. The number of
parameters MUST equal the expected type's. The result type is the expected
one, or else the body's. `return`, `break` and `continue` can't leave a
literal. A `|` where an operand is expected opens a literal: when no parameter
name or `|` follows it, the error names both readings (a literal, or bit-or
`a | b`, which goes between operands, ADR 1070). *(ADR 1067, ADR 1122)*

```ail rules=type.fn.4
fn apply(f fn(int) int, x int) int
    f(x)

fn main()
    print("{apply(|x| x * 3, 4)}")        # 12
    sq := |n int| n * n
    print("{sq(5)}")                      # 25
    hello := || "hi"
    print(hello())                        # hi
```

**type.fn.5** — A function literal copies each local of the enclosing
function that its body names, when the literal is evaluated: later changes to
the local don't reach the copy. Inside the body the copies are read-only:
assigning one, calling a `mut` method on it, passing it `mut` or moving it is
an error. A value of a `unique` type can't be copied in (`own.uniq.1`). To
share state the literal can change, capture a `ref` cell (`own.ref.1`): the
copy is the same cell. *(ADR 1067)*

Note: where no program can tell, there is no copy: a literal passed to a function that only calls it reads
the locals in place, when the call has no `mut` or moved argument or receiver and no later argument makes a call.
A literal bound to a name (or a local function) that the rest of its block only calls reads parameters without `mut`,
`self`, and locals that never change in place too, when nothing the calls reach writes such a value. A copy takes only
the fields the body reads: `|h| self.lo + h` copies one number, not `self`.

```ail rules=type.fn.5
struct Counter
    n int

fn Counter.bump(mut self)
    n += 1

fn adder(n int) fn(int) int
    |x| x + n                             # copies `n`

fn main()
    mut base := 10
    add := |x int| x + base
    base = 100
    print("{add(1)} {adder(2)(3)}")       # 11 5
    c := ref Counter(n: 0)
    tick := || c.bump()                   # the copy is the same cell
    tick()
    print("{c.n}")                        # 1
```

**type.fn.6** — `fn(A) R ! E` is the type of a function value that can fail
with the errors `E` (`err.type.1`); the `!` after the result belongs to the
function type. A call of such a value can fail and must be handled like any
failing call (`err.use.1`). `?` in a literal's body leaves the literal, not
the enclosing function: the literal then fails with the errors `?` passes on,
as do the errors of a failing body. A function value fits a function type with
the same parameter types when its result fits that type's result: one that
can't fail, or fails with fewer errors, fits where a failing one is expected.
*(ADR 1067)*

```ail rules=type.fn.6
error struct BadPort
    text str

fn port(text str) int ! BadPort
    n := text.to_int() else return BadPort(text: text)
    n

fn sum(texts List[str], parse fn(str) int ! BadPort) int ! BadPort
    mut total := 0
    for t in texts
        total += parse(t)?
    total

fn main()
    print("{sum(["1", "2"], port) else -1}")          # 3
    print("{sum(["ab"], |t| t.len()) else -1}")       # 2
    next := |t str| port(t)? + 1
    print("{next("x") else -1}")                      # -1
```

**type.fn.7** — A function literal's body is checked for effects as part of
the function that contains the literal (`eff.infer.3`): writing a literal that
prints makes the enclosing function do output, whether or not the literal is
called. *(ADR 1067)*

```ail rules=type.fn.7
fn main()
    say := |s str| print(s)
    say("hi")                             # hi
```

**type.fn.8** — A generic function can take function values: in
`fn map_all[T, U](xs List[T], f fn(T) U) List[U]` the arguments are checked in
order, so a literal's parameter types come from the type arguments the
arguments before it settle, and its result settles the rest. *(ADR 1067)*

```ail rules=type.fn.8
fn map_all[T, U](xs List[T], f fn(T) U) List[U]
    mut out := List[U]()
    for x in xs
        out.push(f(x))
    out

fn main()
    print(map_all([1, 2], |x| "n{x}"))    # ["n1", "n2"]
```

**type.fn.9** — A statement `fn name(params) R` followed by a block, inside a
function body, declares a local function: a local `name` of the function type
`fn(A, B) R`, visible from its declaration to the end of the enclosing block,
including inside its own body, so it can call itself. Its body is a function
body: `return` leaves it, its result is its last expression, and `R` may fail
(`T ! E`, `!T`). It MUST NOT be generic, a method, or have contracts, and its
parameters MUST NOT be `mut` or `move`: it is called as a function value
(`type.fn.3`), by position. `break` and `continue` can't leave it. The name
follows `expr.bind.4`. *(ADR 1094)*

```ail rules=type.fn.9
fn main()
    fn fact(n int) int
        if n <= 1
            return 1
        n * fact(n - 1)
    print("{fact(5)}")                    # 120
    print([1, 2, 3].map(fact))            # [1, 2, 6]
```

**type.fn.10** — A local function copies each outer local its body names
when the declaration is reached, under `type.fn.5`: the copies are read-only,
a `unique` value can't be copied, and a captured `ref` cell is shared. Its
body's effects count for the enclosing function (`type.fn.7`). In traces and
trap stacks it is named `outer.name`. *(ADR 1094)*

```ail rules=type.fn.10
fn main()
    base := 10
    fn add(x int) int
        x + base                          # copies `base`
    print("{add(5)}")                     # 15
```

## Functions that never return

**type.never.1** — `never` is a built-in type name written only as the result
type of a declared function or method: `fn usage(why str) never` declares a
function whose calls never return, because each one ends the program or traps.
`never` has no values. Writing it anywhere else (a parameter, a local, a field,
a type argument, a function type `fn() never`, or `never ! E`) is an error.
*(ADR 1119)*

**type.never.2** — A call of a function whose result type is `never`
diverges (`expr.block.3`), as a call of `io.exit` (`std.io.4`) or
`unreachable` (`err.model.2`) does: it is accepted wherever a value of any type
is expected, so `n := s.to_int() else usage("...")` binds an `int`. *(ADR 1119)*

**type.never.3** — The body of a function declared `never` MUST NOT complete
normally: its last statement diverges (`expr.block.3`), for example a call of
`io.exit`, of `unreachable` or of another `never` function. `return`, with or
without a value, is an error in it. *(ADR 1119)*

```ail rules=type.never.1,type.never.2
use std.io

fn usage(why str) never
    io.eprint("usage: count N ({why})")
    io.exit(2)

fn main()
    n := "41".to_int() else usage("N must be a whole number")
    print(n + 1)                          # 42
```

```ail error=type.never.3 rules=type.never.3
use std.io

fn fail(why str) never
    io.eprint(why)                        # reaches its end: add `io.exit(1)`
```

## Tuples

**type.tuple.1** — `(A, B, ...)` is the type of a tuple: an anonymous value
of two or more elements, each with its own type. A tuple is a value like a
struct: assignment copies it, it is `mut` where its holder is, and it is never
shared. A one-element or empty tuple type is an error; a value of a unique
type can't be an element (`own.uniq.5`). *(ADR 0791, ADR 0792)*

**type.tuple.2** — `(a, b, ...)` is a tuple whose elements are the values of
`a`, `b`, .... Each element is checked against the matching element of the
expected type, so `(1, none)` can be an `(int, str?)`. A parenthesised single
expression is not a tuple, and `(a,)` is an error. *(ADR 0791, ADR 0792)*

**type.tuple.3** — `t.0`, `t.1`, ... read element 0, 1, ... of the tuple `t`,
and assign it when `t` is a `mut` place. The index is a decimal literal
smaller than the number of elements; anything else is a compile-time error.
`t.0.1` is element 1 of element 0. *(ADR 0791, ADR 0792)*

**type.tuple.4** — `a, b := e` declares one local per element of the tuple
`e`, in order. The number of names MUST equal the number of elements. `_`
skips an element, and `mut` before a name makes that local mutable:
`a, mut b := e`. *(ADR 0791, ADR 0792)*

**type.tuple.5** — `for a, b in xs` takes each element of `xs`, which must be
a tuple of as many elements, apart as `type.tuple.4` does; so does a
comprehension clause `for a, b in xs`. `for k, v in m` iterates the entries of
a map `m` as `(key, value)` pairs, in insertion order (`type.map.5`). `for
mut` takes one name. *(ADR 0791, ADR 0792)*

**type.tuple.6** — A `match` on a tuple takes tuple patterns `(p, q, ...)`
with one pattern per element. An element pattern is `_`, a name, which binds
the element, a literal, a range, a variant, or a nested tuple pattern. A name
that is a variant of the element's enum is an error: write `Enum.Name` to
match the variant. A `match` on a tuple MUST have a `_` arm or an arm that
matches every tuple, such as `(a, _)` (`expr.match.2`). *(ADR 0791, ADR 0793)*

**type.tuple.7** — A tuple is `Eq`, `Ord` and `Hash` when every element is.
`==` compares elementwise, `<` and `sorted` compare lexicographically, element
0 first, and a tuple can be a map key or set element. *(ADR 0791)*

**type.tuple.8** — The text form of a tuple is its elements' text forms,
strings quoted, in parentheses: `(1, "a")`. A derived `ToJson` writes a
tuple-typed field as a JSON array of its elements, and a derived `FromJson`
reads one back, failing with `expected N elements` when the length differs
(`json.derive.1-2`). *(ADR 0791, ADR 0795)*

**type.tuple.9** — `xs.enumerate()` returns a `List[(int, T)]` of each element
of the list `xs` with its index. `zip(a, b)` returns a `List[(A, B)]` pairing
the elements of the lists `a` and `b` in order, as long as the shorter. A
program's own function named `zip` replaces it. *(ADR 0791, ADR 0794)*

```ail rules=type.tuple.1,type.tuple.2,type.tuple.3,type.tuple.4
fn divmod(a int, b int) (int, int)
    (a / b, a % b)

fn main()
    q, r := divmod(17, 5)
    print("{q} {r}")                              # 3 2
    mut p := (1, "a")
    p.0 = 10
    print(p.0)                                    # 10
    mut n, _ := p
    n += 1
    print(n)                                      # 11
```

```ail rules=type.tuple.5,type.tuple.9
fn main()
    ages := {"ann": 31, "bob": 25}
    for name, age in ages
        print("{name} is {age}")
    for i, x in ["a", "b"].enumerate()
        print("{i}: {x}")
    print([n * 2 for n, _ in zip([1, 2, 3], ["x", "y"])])   # [2, 4]
```

```ail rules=type.tuple.6
fn describe(t (int, str)) str
    match t
        (0, _) => "zero"
        (n, "") => "{n} and nothing"
        (n, s) => "{n} {s}"

fn main()
    print(describe((0, "x")))                     # zero
    print(describe((2, "y")))                     # 2 y
```

```ail rules=type.tuple.7,type.tuple.8
struct Edge
    ends (str, str)

impl ToJson for Edge

fn main()
    pairs := [(2, "b"), (1, "z"), (1, "a")]
    print(pairs.sorted())                         # [(1, "a"), (1, "z"), (2, "b")]
    seen := {(0, 0): "origin"}
    print(seen[(0, 0)])                           # origin
    print(Edge(ends: ("a", "b")).to_json().to_text())   # {"ends":["a","b"]}
```

```ail error=type.tuple.3
fn main()
    t := (1, "a")
    print(t.2)                                    # error: no element 2
```

```ail error=type.tuple.4
fn main()
    a, b, c := (1, 2)                             # error: 3 names, 2 elements
    print(a)
```

```ail error=expr.match.2
fn main()
    match (1, "a")
        (0, _) => print("zero")                   # error: no arm covers (1, "a")
```

## Booleans

**type.opt.9** — A `mut` local declared with `:=` from `none` has no type
until its first assignment `x = e`: it takes the type `T?`, where `T` is the
type of `e` (`type.opt.5`). A comparison `x == none` or `x != none` before
then does not count as a use: the local stays untyped and the comparison is a
`bool`. As one operand of another binary operator (not `and` / `or`) whose
other operand has a type `T` and does not read the local, it takes the type
`T?` there, as an assignment of that operand would give. Read as `x else d`
with a fallback `d` that is a literal (with an optional `-`) or another local
of a known type `T`, it takes the type `T?` there too. Any other use before
then, or none at all, is a compile-time error whose help names these forms.
The local is not a `none`-typed value in between.
*(ADR 0468, ADR 1198, ADR 1355)*

```ail fragment
fn first_word(s str) str?
    mut owner := none
    for w in s.split(" ")
        owner = w
        break
    owner
```

```ail rules=type.opt.9
fn largest(xs List[int]) int?
    mut best := none
    for v in xs
        if best == none or v > best       # `v` is an int, so `best` is int?
            best = v
    best

fn main()
    print(largest([3, 9, 4]))             # 9
    print(largest([]))                    # none
```

**type.opt.10** — An `if` with no expected type, whose branch is a bare `none`
and whose other branches have a type `T`, has the type `T?`: each `none`
branch is `none` of that type, and each other branch converts by
`type.opt.5`. When every branch is `none`, the `if` has no type and the
error is `type.opt.4`. *(ADR 0468)*

```ail fragment
fn half(n int) int?
    x := if n % 2 == 0 then n / 2 else none
    x
```

**type.opt.11** — An `if` or `match` with no expected type, whose branches or
arms have the types `T` and `T?` and no other, has the type `T?`: each `T`
branch converts by `type.opt.5`, in whichever order the branches come. Any
other difference between branches stays an error (`expr.if.4`). *(ADR 1179)*

```ail rules=type.opt.11
fn main()
    xs := [4, 7]
    a := if xs.len() > 5 then xs[5] else xs.first()   # int and int?: a is int?
    b := match xs.len()
        0 => xs.first()
        _ => xs[0]
    print("{a else -1} {b else -1}")                  # 4 4
```

**type.opt.12** — A local of type `T?` that was tested against `none` reads
as its content, of type `T`, where only a present value can be meant. The
local MUST be bound once and not `mut` (a parameter, a `:=` binding, a loop
or pattern name); a `mut` local and a field can change between the test and
the use, so they keep `else` and `if v := x`. The local is known to be present:

- in the block of `if x != none`, and in the later branches and the `else`
  of `if x == none`;
- to the right of `x != none and`, and of `x == none or`; `not` swaps the two;
  there a `mut` local counts too, when the right side holds no block, function
  literal, `mut` or `move` argument (`best == none or v > best`);
- in a comprehension, after `if x != none`;
- after an `if` statement with no `else` whose tests include `x == none` and
  whose every block ends in `return`, `break` or `continue`, to the end of
  the enclosing block.

There, `x` written as an operand of arithmetic, of an ordering or of unary
`-`, as a range bound or an index, or as the receiver of a field, a method or
an index is the content. Written as a call argument, a `return` value or the
value assigned with `=`, it is the content when `T` is the type expected.
Anywhere else `x` is still the `T?`, so `x else d`, `if v := x`, `y := x` and
`x == none` mean what they meant; every program valid without this rule keeps
its meaning. Where the rule applies is decided by the syntax alone
(`compiler/ast/narrow.ail`). *(ADR 1182)*

```ail rules=type.opt.12
fn half(n int) int
    n / 2

fn score(xs List[int], bonus int?) int
    a := xs.first()
    if a == none
        return 0
    total := a + half(a)              # past the `if`, `a` is an `int`
    if bonus != none and bonus > 0
        return total + bonus
    total

fn main()
    print(score([10, 3], 5))          # 20
    print(score([10, 3], none))       # 15
    print(score(List[int](), 5))      # 0
```

**type.bool.1** — `bool` is the type of the literals `true` and `false`.
Logical operators take and produce `bool` (`expr.op.1`). *(ADR 0110)*

```ail rules=type.bool.1
fn main()
    print(true and not false)
```

## Strings and characters

**type.str.1** — `str` is the type of immutable UTF-8 text. `char` is the type
of a single Unicode scalar value. *(ADR 0089)*

**type.str.2** — `str` doesn't support the indexing operator or `for`
iteration. Character access goes through the explicit view `s.chars()`
(`type.str.7`); the UTF-8 bytes are `s.to_bytes()` (`type.bytes.10`). The diagnostic for `s[i]`
or `for c in s` suggests `s.chars()`. Length is `s.len()` (`type.str.12`).
*(ADR 0089, ADR 0135, ADR 0208)*

**type.str.3** — The text form of an `int` is its decimal representation,
with a leading `-` when negative. The text form of a `bool` is `true` or
`false`, and of a `str` is the string itself; those of a `float` and a `char`
are given by `type.num.7` and `type.char.1`. `bool` and `str` support `==`
and `!=`; `str` equality compares UTF-8 bytes. `str` also supports `<`, `<=`,
`>` and `>=` (`trait.std.4`). *(ADR 0116, ADR 0127, ADR 0130, ADR 0134)*

**type.str.4** — `s.split(sep)` returns a `List[str]` of the pieces of `s`
between occurrences of `sep`, keeping empty pieces, so `n` occurrences give
`n + 1` pieces. An empty `sep` traps. `sep` is a `str` or a `char`
(`type.str.6`). `s.split(sep, limit)` makes at most `limit` pieces and the
last keeps the rest of `s`, so `"a=b=c".split("=", 2)` is `["a", "b=c"]`;
`limit` is an `int` of at least 1, otherwise it traps. *(ADR 0124, ADR 0135,
ADR 0758)*

**type.str.5** — `s.to_int()` returns an `int?`. It holds the value of `s`
when `s` is an optional `-` followed by one or more decimal digits and the
value fits in `int`; otherwise it is `none`. *(ADR 0124)*

**type.str.6** — The `str` methods that search for text (`contains`,
`starts_with`, `ends_with`, `split`, `find`, `rfind` and `count`) accept a
`char` as well as a `str`, and `replace` accepts one for each of its two
arguments; a `char` means the one-character string. `strip_prefix` and
`strip_suffix` take a `str` only. *(ADR 0135, ADR 1087)*

**type.str.7** — A `str` has these methods. *(ADR 0135)*
- `s.chars()` returns a new `List[char]`. Strings stay unindexable
  (`type.str.2`).
- `s.lines()` returns a `List[str]`: `s` split on `\n`, with one trailing
  empty piece dropped and a `\r` before each `\n` removed (Python's
  `splitlines` for `\n` and `\r\n`).
- `s.trim()` removes the leading and trailing characters for which
  `is_space()` is true (`type.char.2`).
- `s.contains(sub)`, `s.starts_with(p)` and `s.ends_with(p)` return a `bool`.
- `s.strip_prefix(p)` and `s.strip_suffix(p)` return the rest of `s` as a
  `str?`, or `none` when `s` doesn't start (end) with `p`.

```ail fragment
print("a\r\nb\n".lines())      # ["a", "b"]
print("a\n\n".lines())         # ["a", ""]
print("  hi ".trim())         # hi
print("key=v".strip_prefix("key=")) # v
print("h\u{e9}".chars())       # ['h', 'é']
```

**type.str.8** — `s.to_float()` returns a `float?` (`type.num.8`).
`n.to_hex()` on an `int` returns its hexadecimal digits, lowercase and without
a prefix, with a `-` before the magnitude of a negative value, so the minimum
`int` is `-8000000000000000`. *(ADR 0135, ADR 0137)*

**type.str.9** — `s.pad_left(width, fill)` and `s.pad_right(width, fill)`
add copies of the `char` `fill` on the left (right) until `s` has `width`
characters (scalar values). A string already that wide, or any string when
`width <= 0`, is returned unchanged. The fill is required. Padding is a `str` operation: `int` has no `pad_left`, and
`n.pad_left(2, '0')` on an `int` has the certain fix `"{n}".pad_left(2, '0')`
(`fix.auto.1`) for a receiver that is one postfix expression (a name, a field
chain, a call, an index or a parenthesised expression). An `int` method named
like a pad (`pad`, `zfill`, `rjust`, `ljust`) gets help that names `"{x:02}"`
and `"{x}".pad_left(2, '0')`, and no fix, since the width and fill are not
known. *(ADR 0135, ADR 1169)*

```ail fragment
print("7".pad_left(3, '0')) # 007
print("ab".pad_right(4, ' ')) # "ab  "
```

**type.str.16** — `s.center(width, fill)` pads with copies of the `char` `fill`
on both sides until `s` has `width` characters; when the padding is odd, the
extra copy goes on the right. A string already that wide is returned
unchanged. *(ADR 0629)*

```ail rules=type.str.16
fn main()
    print("[{"ab".center(7, '*')}]")         # [**ab***]
```

**type.str.17** — `s.words()` returns the pieces of `s` between runs of
whitespace, with no empty pieces (an empty list for blank text).
`s.trim_start()` and `s.trim_end()` remove whitespace from one end only.
*(ADR 0629)*

**type.str.18** — `s.count(sub)` returns the number of non-overlapping
occurrences of `sub`; it traps when `sub` is empty. `s.rfind(sub)` is the
character index of the last occurrence, or `none` (compare `type.str.14`).
*(ADR 0629)*

```ail rules=type.str.17,type.str.18
fn main()
    print("  a  b ".words())                # ["a", "b"]
    print("[{"  x ".trim_end()}]")          # [  x]
    print("abababa".count("aba"))           # 2
    print("a/b/c".rfind("/"))               # 3
```

**type.str.19** — `s.is_empty()` is `s.len() == 0`. *(ADR 0630)*

**type.str.20** — `s.to_int(radix)` returns an `int?` like `to_int()` (`type.str.5`),
reading an optional `-` and then digits `0-9`, `a-z` or `A-Z` whose values are below
`radix`; anything else, or a value that doesn't fit, is `none`. `n.to_str(radix)` on an
integer is its digits in `radix`, lowercase, with a `-` before the magnitude of a negative
value (as `n.to_hex()` for 16); `n.to_str()` is the decimal text. A `radix` outside 2 to 36
is a compile-time error for a literal and otherwise traps with this rule. *(ADR 1087)*

```ail rules=type.str.20
fn main()
    print("ff".to_int(16))        # 255
    print("102".to_int(2))        # none
    print(255.to_str(2))          # 11111111
    print((0 - 255).to_str(16))      # -ff
```

**type.str.21** — `s.find(sub, from)` is the character index of the first
occurrence of `sub` that starts at character `from` or later, as an `int?`
counted from the start of `s`, or `none`. It is `none` too when `from` is
outside `0..=s.len()`, and never traps, so a loop finds every occurrence with
`pos = i + 1`. `sub` is a `str` or a `char` (`type.str.6`). *(ADR 1178)*

```ail rules=type.str.21
fn main()
    s := "a-b-c"
    print(s.find("-", 0))         # 1
    print(s.find("-", 2))         # 3
    print(s.find("-", 4))         # none
    print(s.find("-", 9))         # none
    print("été".find('é', 1))     # 2
```

**type.str.22** — *(experimental)* `s.starts_with_at(i, p)` is whether the characters of `s` from character index `i`
begin with the `str` `p`. It compares where the text lies and makes no string, so a lexer asks it at every position
where `s.slice(i, i + p.len()) == p` would allocate one. An `i` outside `0..=s.len()` gives `false` and never traps; an empty
`p` gives `true` inside that range. On a string of one byte per character the offset is a lookup; elsewhere the call
walks `i` characters, as `slice` does. `for c in s.chars()` already walks the text in place, with no list (`expr.loop.3`).
*(ADR 1374)*

```ail rules=type.str.22
fn main()
    src := "let x = 1; let y"
    print(src.starts_with_at(0, "let"))     # true
    print(src.starts_with_at(4, "let"))     # false
    print(src.starts_with_at(11, "let"))    # true
    print(src.starts_with_at(14, "let"))    # false: the text ends
    print(src.starts_with_at(99, ""))       # false
    print("été".starts_with_at(1, "té"))    # true
```

**type.coll.20** — `xs.is_empty()` on a list, map or set is `xs.len() == 0`.
*(ADR 0630)*

```ail rules=type.str.19,type.coll.20
fn main()
    print("".is_empty())                    # true
    print([1].is_empty())                   # false
    print({"a": 1}.is_empty())              # false
```

**type.coll.21** — A list has methods that take a function of its element
(`type.fn.1`), a function literal (`type.fn.4`) or any other function value:
`any`, `all`, `find`, `filter`, `map` and `group_by` (`type.coll.22`-`26`).
Each takes exactly one, which MUST take one parameter of the element type and
MUST NOT fail (`type.fn.6`): to handle errors per element, use a `for` loop.
The function is called on the elements in order, at most once each.
*(ADR 1067)*

**type.coll.22** — `xs.any(f)` is `true` when `f` returns `true` for some
element, and `xs.all(f)` when it does for every element (`true` for an empty
list). Both stop at the first element that settles the answer. `f` returns
`bool`. `any` is a keyword (`lex.kw.1`); after `.` it names this method
(`lex.kw.3`). *(ADR 1067, ADR 1085)*

**type.coll.23** — `xs.find(f)` returns the first element for which `f`
returns `true`, or `none` (`T?`). *(ADR 1067)*

**type.coll.24** — `xs.filter(f)` returns a new list of the elements for
which `f` returns `true`, in order. *(ADR 1067)*

**type.coll.25** — `xs.map(f)` returns a new list of `f`'s results, one per
element, in order: a `List[U]` for `f` of type `fn(T) U`. `f` MUST return a
value. *(ADR 1067)*

**type.coll.26** — `xs.group_by(f)` returns a `Map[K, List[T]]` from each
key `f` returns to the elements that gave it, keys in order of first
appearance and elements in order. `K` MUST be hashable (`gen.bound.3`).
*(ADR 1067)*

```ail rules=type.coll.21,type.coll.22,type.coll.23,type.coll.24,type.coll.25,type.coll.26
fn is_even(n int) bool
    n % 2 == 0

fn main()
    xs := [3, 8, 5, 12]
    print("{xs.any(|x| x > 10)} {xs.all(is_even)}")   # true false
    print(xs.find(|x| x > 4) else 0)                  # 8
    print(xs.filter(is_even))                         # [8, 12]
    print(xs.map(|x| x * 2))                          # [6, 16, 10, 24]
    print(xs.group_by(|x| x % 2))                     # {1: [3, 5], 0: [8, 12]}
```

**type.str.13** — `s.slice(a, b)` returns the characters of `s` from index
`a` up to but excluding `b` (indexes count characters, as `len()` does:
`type.str.12`), and `s.slice(a)` those from `a` to the end. It traps unless
`0 <= a <= b <= s.len()`; bounds are never clamped. `s.char_at(i)` returns the character at `i` as a `char?`, `none` if
`i` is out of range or negative. *(ADR 0215, ADR 1125)*

**type.str.14** — `s.find(sub)` returns the character index of the first
occurrence of `sub` as an `int?`, or `none`. `s.replace(from, to)` returns a
copy with every non-overlapping occurrence of `from` replaced by `to`, left
to right; it traps if `from` is empty. `s.to_lower()` and `s.to_upper()`
return the Unicode lower- and upper-case forms. `sub`, `from` and `to` are
`str`s. *(ADR 0215)*

```ail fragment
s := "Héllo"
a := s.slice(1, 3)       # "él"
i := s.find("llo")       # 2
t := s.replace("l", "L") # "HéLLo"
```

**type.str.10** — `s.repeat(n)` returns `n` copies of `s` joined together.
It traps if `n < 0`; AIL doesn't clamp. *(ADR 0135)*

**type.str.15** — `repeat` and `pad_left`/`pad_right` MUST trap, rather than
exhaust memory, when the text they would build is over 2^30 bytes. *(ADR 0271)*

**type.str.12** — `s.len()` returns the number of characters (Unicode scalar
values) of `s`, the same as `s.chars().len()` without building the list; it
takes time proportional to the length. `s.byte_len()` returns the number of
UTF-8 bytes. Grapheme clusters are not counted: `"e\u{301}".len()` is 2.
*(ADR 0208)*

```ail fragment
n := "héllo".len()        # 5
b := "héllo".byte_len()   # 6
```

**type.str.11** — In `{x:spec}` (`lex.str.7`), `.N` formats a `float` with
exactly `N` decimal places, rounding the exact value half to even (`{2.5:.0}`
is `2`); `nan` and `inf` print as `{x}` does. `x` formats an `int` in lowercase
hex without `0x`, with a leading `-` for a negative number (as `n.to_hex()`);
`b` does the same in binary and `{n:08b}` pads it. `e` formats a `float` as
`d.ddde` and a decimal exponent, from the shortest digits that read back as `x`
(`{1234.5:e}` is `1.2345e3`, `{0.00123:e}` is `1.23e-3`); `{x:.2e}` keeps two
decimals of the mantissa, rounding those digits half up. `g` formats a `float`
as C's `%g` does: `.N` is the number of significant digits (default 6, and `.0`
is 1), rounded half to even on the exact value; the result is in fixed notation
when the decimal exponent of the rounded value is from -4 to `N - 1` and in the
exponent form of `e` otherwise, with the zeros at the end of the fraction (and a
bare `.`) removed (`{0.066667:.5g}` is `0.066667`, `{1234567.0:g}` is `1.23457e6`,
`{100.0:g}` is `100`, `{0.00001234:g}` is `1.234e-5`). Like `e`, `g` writes the
exponent without `+` or padding (`e6`, not C's `e+06`). `+` forces a sign on
an `int` or `float`, `,` groups the digits of its integer part
(`{1234567:,}` is `1,234,567`), and `0` with a width pads with zeros after the
sign (`{-5:04}` is `-005`). Using `.N`, `e` or `g` on a non-float, `x` or `b` on a
non-int, or `+`, `,` or `0` on a non-number is a compile-time error. Width,
fill and alignment apply to the text form of any value. *(ADR 0173, ADR 1087, ADR 1565)*

```ail error=type.str.11
n := 1
print("{n:.2}")      # compile-time error: write {n.to_float():.2}
```

> **Note:** joining is `xs.join(sep)` on any list (`type.coll.9`). There is
> no `str.from_chars`. `s.len()` counts characters (`type.str.12`).

## Bytes

**type.bytes.1** — `bytes` is the type of an immutable sequence of `u8`. Its
literal is `b"..."` (`lex.bytes.1`). It holds any bytes, valid UTF-8 or not;
`str` stays text (`type.str.1`). Copies share storage. *(ADR 0412)*

**type.bytes.2** — `bytes` values never change in place: `b[i] = x` is an
error, and no method changes its receiver. To change one, build a new value
(`b[..i] + bytes.from_list([x]) + b[i + 1..]`) or edit a `List[u8]` and
convert it with `bytes.from_list`. `==` and `!=` compare the bytes; `<`, `<=`,
`>` and `>=` order them lexicographically by byte value, a shorter prefix
first; `bytes` is `Hash` and so can be a map key or set element (`trait.std.2`,
`trait.auto.5`). The text form of `bytes`, in `print` and in interpolation, is
its literal form `b"..."`: printable ASCII as itself, `\" \\ \n \t \r` as
escapes, and every other byte as `\xHH`. *(ADR 0412)*

**type.bytes.3** — `b[i]` is the `u8` at index `i`. `i` is an `int`; it traps
if `i` is negative or not less than `b.len()`. *(ADR 0412)*

**type.bytes.4** — `b[lo..hi]` and `b[lo..=hi]` are the `bytes` between the
bounds, as for lists (`type.coll.4`); a missing bound is the start or the end.
It traps if `lo > hi` or a bound is outside `0..=b.len()`. A slice that is only
read in place (written in the call of a kernel that takes one, or bound to a local
whose every use is such an argument or a `len`) makes no copy; the bounds are
checked where the slice is written or bound. *(ADR 0412, ADR 1360)*

**type.bytes.5** — `for x in b` and comprehensions over `b` give each byte as
a `u8`, in order. *(ADR 0412)*

**type.bytes.6** — `a + b`, for two `bytes`, and `a.concat(b)` are a new
`bytes`: the bytes of `a` then those of `b`. *(ADR 0412)*

**type.bytes.7** — `b.len()` is the number of bytes, an `int`. `b.to_list()`
is a new `List[u8]` of them. *(ADR 0412)*

**type.bytes.8** — `b.to_str()` is a `str?`: the bytes as UTF-8 text, or `none`
if they aren't valid UTF-8. `b.text()` is a `str`: the same, with each invalid
sequence as U+FFFD. `to_str` on `bytes` is this fallible conversion, not the
text form of `trait.std.3`; the text form is reached by interpolation
(`"{b}"`) or `ToStr.to_str(b)`. *(ADR 0414)*

**type.bytes.9** — `b.find(sub)` is the index of the first occurrence of
`sub` in `b` as an `int?` (`0` for an empty `sub`). `b.contains(sub)`,
`b.starts_with(p)` and `b.ends_with(p)` return a `bool`. Each argument is a
`bytes`. *(ADR 0414)*

**type.bytes.10** — `s.to_bytes()` is the UTF-8 bytes of the `str` `s`, a
`bytes` of length `s.byte_len()`. *(ADR 0414)*

**type.bytes.11** — `b.hex()` is a `str` of two lowercase hexadecimal digits
for each byte. *(ADR 0414)*

**type.bytes.12** — `b.base64()` is a `str`: the bytes in standard base64
(RFC 4648, the `+` and `/` alphabet), padded with `=`. *(ADR 0414)*

**type.bytes.13** — `bytes` has these associated functions. *(ADR 0414)*
- `bytes.from_list(xs)` is the `bytes` of a `List[u8]`.
- `bytes.from_hex(s)` is a `bytes?`: `none` unless `s` is an even number of
  hexadecimal digits, either case.
- `bytes.from_base64(s)` is a `bytes?`: `none` unless `s` is standard base64
  with its padding and no other character.
- `bytes.zeros(n)` is `n` zero bytes; it traps if `n` is negative or above 2^32.
- `bytes.concat(parts)` is the `bytes` of a `List[bytes]` joined in order, built
  with one copy of each part; an empty list gives empty bytes. *(ADR 1679)*

**type.bytes.14** — `b.hex(sep)` is `b.hex()` with the `str` `sep` between the byte
pairs: `b"\x00\x0f".hex(" ")` is `"00 0f"`. An empty `sep` gives `b.hex()`, and
empty bytes give `""`. *(ADR 0775)*

```ail fragment rules=type.bytes.1,type.bytes.2,type.bytes.3,type.bytes.4,type.bytes.5,type.bytes.6,type.bytes.7,type.bytes.8,type.bytes.9,type.bytes.10,type.bytes.11,type.bytes.12,type.bytes.13,type.bytes.14
b := b"hello\x00\n"
print(b.len())                       # 7
print(b[1])                          # 101
print(b[1..3])                       # b"el"
print(b[..2] + b[3..])               # b"helo\x00\n"
print(b.hex())                       # 68656c6c6f000a
print(b[..3].hex(" "))               # 68 65 6c
print("hi".to_bytes().to_list())     # [104, 105]
print(bytes.from_base64("aGk=") else b"")
for x in b"abc"
    print(x)                         # 97 98 99
print(b.to_str() else "bad")         # bad: the NUL byte is valid UTF-8, so this prints the text
print(b"\xff".text().len())          # 1: one U+FFFD
print(b.find(b"ll") else -1)         # 2
print(b.contains(b"lo"))             # true
print(b.starts_with(b"he"))          # true
print(b.ends_with(b"\n"))            # true
print("é".to_bytes().len())          # 2
print(bytes.zeros(3).hex())          # 000000
print(bytes.from_list([104, 105]))   # b"hi"
print(bytes.from_hex("ff") else b"") # b"\xff"
```

```ail error=type.bytes.2 rules=type.bytes.2
fn main()
    b := b"ab"
    b[0] = 0x63                          # bytes are immutable: no element assignment
```

```ail norun rules=type.bytes.3,type.bytes.4
fn main()
    b := b"abc"
    print(b[3])                          # traps: index 3 is not below b.len()
```

**type.bytes.15** — `b.u16_le(at)` is the number stored in the 2 bytes of `b`
from index `at`, least significant byte first; `b.u16_be(at)` reads them most
significant first. The kinds are `u8` and `i8` (one byte, so no order suffix:
`b.u8(at)`, `b.i8(at)`) and `u16`, `i16`, `u32`, `i32`, `u64`, `i64`, `f32` and
`f64`, each with `_le` and `_be`. A signed kind is two's complement. The result
is an `int`, except that `u64_le` and `u64_be` give a `u64` and `f32` and `f64`
a `float` (an `f32` widened exactly). `at` is an `int`; the read traps unless
`0 <= at` and `at + w <= b.len()` for its width `w`, like the slice
`b[at..at + w]`. A `List[u8]` has the same reads, with the same names, results and
bounds rule, on its current bytes (`xs.u32_le(at)`), so a buffer being built or
decoded is read in place; these and the reads of `type.bytes.20` are the ones a
`List[u8]` has (not `uvarint` or the bulk reads). *(ADR 1215, ADR 1382)*

**type.bytes.16** — `b.uvarint(at)` is an `(int, int)?`: the unsigned LEB128
number that starts at index `at` (seven bits a byte, low bits first, the top
bit set on every byte but the last) and the number of bytes it takes. It is
`none` when the bytes end before the number does or the number needs more than
63 bits. It traps unless `0 <= at <= b.len()`. *(ADR 1215)*

**type.bytes.17** — A `List[u8]` has a push for each read of `type.bytes.15`:
`xs.push_u16_le(x)` appends the 2 bytes of `x` least significant first, and so
on for `push_u8`, `push_i8` and the `_le` and `_be` forms of `u16`, `i16`, `u32`,
`i32`, `u64`, `i64`, `f32` and `f64`. Each takes the type the matching read
gives (`push_u64_le` a `u64`, `push_f32_le` a `float`, rounded to `f32` as
`to_f32` does) and needs a `mut` list. A push of an `int` traps unless the
value is in the range of its kind, as `x.to_u16()` would (`type.num.15`). The
list is the builder: `bytes.from_list(xs)` makes the `bytes`. *(ADR 1215)*

**type.bytes.18** — `xs.push_bytes(b)` appends every byte of `b` to a
`List[u8]`, and `xs.push_uvarint(x)` appends `x` in the form `type.bytes.16`
reads; it traps when `x` is negative. *(ADR 1215)*

**type.bytes.20** — `b.f16_le(at)` and `b.f16_be(at)` read the 2 bytes at `at` as an
IEEE 754 half-precision number, `b.bf16_le(at)` and `b.bf16_be(at)` as a bfloat16 (the
high half of an `f32`). The result is a `float`, the half value widened exactly:
subnormals, signed zeros, infinities and NaN keep their meaning. The bounds rule is that
of `type.bytes.15`. A NaN reads as a NaN; its payload bits are not defined (a signaling NaN may come out
quiet). There is a push for `f16` (`type.bytes.21`) and none for `bf16`, a bulk read of a run of numbers
(`type.bytes.28`), and no `f16` or `bf16` type. *(ADR 1325, ADR 1331)*

```ail rules=type.bytes.20
fn main()
    b := b"\x00\x3c\x00\xc0"
    print(b.f16_le(0))                   # 1.0
    print(b.f16_le(2))                   # -2.0
    print(b.bf16_le(0))                  # 0.0078125
```

**type.bytes.21** — `xs.push_f16_le(x)` and `xs.push_f16_be(x)` append to a `List[u8]` the 2 bytes of the
IEEE 754 half-precision number nearest to the `float` `x`, least or most significant byte first, so that
`b.f16_le(at)` reads back the rounded value. The rounding is to nearest, ties to even, done once from the
`float` itself (not through `f32`): a value past 65519.99... gives an infinity, a value under half the smallest
subnormal gives a zero with its sign, an infinity stays one and NaN stays a NaN of the same sign. It needs a `mut`
list, as the pushes of `type.bytes.17` do. There is no `push_bf16_le`. Experimental in 0.3, as the other std
additions after 0.2.0 are ([ADR 1305](../decisions/1305-experimental-std-modules.md)). *(ADR 1331)*

**type.bytes.22** — `xs.dot_f16_le(b)` on a `List[float]` or `List[f32]` and a `bytes` of little-endian
half-precision numbers (`type.bytes.20`) is `xs.dot(ys)` (`type.coll.36`) where `ys` holds the numbers of `b`
widened exactly: the same order, the same rounding, so the same bits on every target and every vector unit. `b` must
hold `2 * xs.len()` bytes, or the call traps. An operand written as a slice of a variable or of a field is read in
place, as `dot`'s are (the bytes slice counts bytes): `q[a..b].dot_f16_le(kc[c..d])` checks both slices' bounds and
makes no list or `bytes`. It lets a half-precision cache be read without widening it into a list first.
Experimental in 0.3, as `type.bytes.21` is. *(ADR 1331)*

```ail rules=type.bytes.21,type.bytes.22
fn main()
    mut b := List[u8]()
    for x in [1.0, -2.0, 0.1, 65520.0]
        b.push_f16_le(x)
    h := bytes.from_list(b)
    print(h.hex())                       # 003c00c0662e007c: 1.0, -2.0, 0.1, then an infinity
    print(h.f16_le(4))                   # 0.0999755859375
    q := [1.0, 2.0, 3.0, 4.0]
    print(q.dot_f16_le(h))               # 1.0 - 4.0 + 0.2999267578125 + inf
    print(q[..2].dot_f16_le(h[..4]))     # 1.0 - 4.0 = -3.0
```

**type.bytes.63** — *(experimental)* `xs.dot_f32_le(b)` on a `List[float]` or `List[f32]` and a `bytes` of little-endian
single-precision numbers (`type.bytes.15`) is `xs.dot(ys)` (`type.coll.36`) where `ys` holds the numbers of `b` widened
exactly to doubles: the same order, the same rounding, so the same bits on every target and every vector unit. `b` must
hold `4 * xs.len()` bytes, or the call traps. Slices of a variable or a field are read in place as in `type.bytes.22`
(the bytes slice counts bytes). It lets a row of `f32` weights in a mapped file be multiplied without widening it into a
list first. *(ADR 1556)*

**type.bytes.64** — *(experimental)* `xs.dot_bf16_le(b)` is the same with `b` holding little-endian bfloat16 numbers
(`type.bytes.20`), 2 bytes each, so `b` must hold `2 * xs.len()` bytes: `xs.dot(b.bf16s_le(0, xs.len()))`, bit for bit,
with no list made. *(ADR 1556)*

```ail rules=type.bytes.63,type.bytes.64
fn main()
    mut b := List[u8]()
    for x in [1.0, -2.0, 0.5]
        b.push_f32_le(x)
    q := [1.0, 2.0, 3.0]
    print(q.dot_f32_le(bytes.from_list(b)))      # 1.0 - 4.0 + 1.5 = -1.5
    h := b"\x80\x3f\x00\xc0\x00\x3f"             # bfloat16 1.0, -2.0, 0.5
    print(q.dot_bf16_le(h))                      # -1.5
    print(q[1..].dot_bf16_le(h[2..]))            # -4.0 + 1.5 = -2.5
```

**type.bytes.28** — `b.f16s_le(at, n)` and `b.bf16s_le(at, n)` are a `List[float]` of the `n` half-precision
(or bfloat16) numbers of 2 bytes each from index `at`, every one widened as `b.f16_le(at + 2 * i)` (or
`b.bf16_le`) widens it. The range `at..at + 2 * n` is tested once, as the slice `b[at..at + 2 * n]` is
(`type.bytes.4`): `0 <= at`, `0 <= n` and `at + 2 * n <= b.len()`, or it traps. It is one call and a vector loop
(`vcvtph2ps` on x86-64, `fcvtl` on ARM64), so a row of a model's weights is widened at the speed of a list copy.
Experimental in 0.3 ([ADR 1305](../decisions/1305-experimental-std-modules.md)). *(ADR 1331)*

```ail rules=type.bytes.28
fn main()
    b := b"\x00\x3c\x00\xc0\x55\x35\x80\x3f"
    print(b.f16s_le(0, 3))               # [1.0, -2.0, 0.333251953125]
    print(b.bf16s_le(6, 1))              # [1.0]
```

```ail rules=type.bytes.15,type.bytes.16,type.bytes.17,type.bytes.18
fn main()
    mut xs := List[u8]()
    xs.push_u16_be(513)
    xs.push_i32_le(-2)
    xs.push_f64_le(0.5)
    xs.push_bytes(b"ok")
    xs.push_uvarint(300)
    b := bytes.from_list(xs)
    print(b.len())                       # 18
    print(b.u16_be(0))                   # 513
    print(b.u16_le(0))                   # 258
    print(b.i32_le(2))                   # -2
    print(b.u32_le(2))                   # 4294967294
    print(b.f64_le(6))                   # 0.5
    print(b[14..16].text())              # ok
    n := b.uvarint(16) else (0, 0)
    print(n.0)                           # 300
    print(n.1)                           # 2
    print(b.uvarint(18) == none)         # true
```

```ail norun rules=type.bytes.15
fn main()
    b := b"\x01\x02\x03"
    print(b.u32_le(0))                   # traps: 4 bytes from 0 run past b.len()
```

**type.bytes.19** — `a.dot_i8(b)` on two `bytes` is the sum of the products
`a.i8(i) * b.i8(i)`, an `int`, and `a.dot_u8i8(b)` the sum of `a.u8(i) * b.i8(i)`:
the bytes are read as 8-bit numbers, `a` as unsigned in the second form. The
sum is exact (an `int` holds it for any `bytes` that fits in memory), so every
target and every vector unit gives the same result, with no order to know. `a` and `b` of
different lengths trap; two empty `bytes` give `0`. An operand written as a
slice of a variable or of a field, `w[a..b].dot_i8(x[c..d])`, is read in place:
its bounds are checked (`type.bytes.4`) and no `bytes` is made. *(ADR 1324)*

```ail rules=type.bytes.19
fn main()
    w := b"\x01\x02\xff\x80\x07"
    x := b"\x03\x04\x05\x02\x01"
    print(w.dot_i8(x))                   # 3 + 8 - 5 - 256 + 7 = -243
    print(w.dot_u8i8(x))                 # 3 + 8 + 1275 + 256 + 7 = 1549
    print(w[1..3].dot_i8(x[3..]))        # 2 * 2 - 1 * 1 = 3
    print(w[..0].dot_i8(x[..0]))         # 0
```

**type.bytes.23** — *(experimental)* `w.dot_u4i8(x)` on two `bytes` is the dot product of 4-bit
weights packed two to a byte in `w` (`n` bytes) with the `2 * n` bytes of `x` read as `i8`: the sum over
`k < n` of `lo(w[k]) * x.i8(k) + hi(w[k]) * x.i8(n + k)`, where `lo` and `hi` are the low and the high
nibble as unsigned numbers (0 to 15). The sum is an exact `int`, as for `type.bytes.19`. `x` of another
length than `2 * w.len()` traps. Slices of variables and of fields are read in place. Both usual
layouts are one call: a GGUF Q4_0 or Q4_K block (weight `j` the low nibble of byte `j`, weight `j + 16` the
high nibble) is `w[a..a + 16].dot_u4i8(x[c..c + 32])`, and an MLX row (weight `2k` the low nibble of byte
`k`) takes its activations as the even ones followed by the odd ones, arranged once for all rows. *(ADR 1326)*

```ail rules=type.bytes.23
fn main()
    w := b"\x21\x43"
    x := b"\x01\x02\x03\x04"
    print(w.dot_u4i8(x))                 # 1*1 + 3*2 + 2*3 + 4*4 = 29
    print(w[1..].dot_u4i8(x[2..]))       # 3*3 + 4*4 = 25
```

**type.bytes.24** — *(experimental)* A block of up to 16 tokens meets packed 4-bit weights in one pass, the
tokens in the lanes. `acts.block_i8(k)` on a `bytes` of `t` tokens' `k` `i8` activations one after the other
(`t` from 1 to 16, `k` a multiple of 4; another shape traps) is the layout of the product: `tw` lanes, 1 for one token (the layout is the activations themselves), 4 for up to 4 tokens, 8 for up to 8
and 16 for more, a column group of 4 columns at a time: byte `c % 4` of lane `l` of column group `c / 4` is column
`c` of token `l` (0 for a lane past the last token), at `(c / 4 * tw + l) * 4 + c % 4`, so the result has `tw * k` bytes.
`out.block_u4i8(w, xt, rb, g, r0, r1)` on a `List[int]` is then, for the rows `r0` to `r1 - 1` of `w` (rows of `rb`
bytes of packed weights, `rb` a multiple of `g`) and `xt` made by `block_i8(2 * rb)`: `out` made `(r1 - r0) * (rb / g)
* tw` long and its element `((row - r0) * (rb / g) + group) * tw + token` the sum of `type.bytes.23` for group `group`
(`g` bytes, a multiple of 4 up to 65536, against `2 * g` columns) of row `row` and token `token`, exact, equal to
`w[a..a + g].dot_u4i8(x[c..c + 2 * g])` for that token's `x`, and 0 for a lane past the last token. `out` is
cleared and filled, and keeps its room for the next call; it must be mutable. `w` written as a slice of a variable or
of a field is read in place, as for `type.bytes.19`, with no copy. A `g`, a row range, an `xt` or an output
(more than 2^27 sums) that does not fit traps. *(ADR 1333)* An `xt` of `6 * rb` bytes is also taken (and by
`type.bytes.32` with `cx` empty): the three digit planes of one token, each made by `block_i8(2 * rb)` of one token, one
after the other. The sums are those of the four lane form, plane `p` in lane `p` and lane 3 0, so `out` is `(r1 - r0) *
(rb / g) * 4` long; the planes are read in one pass over the weights. *(ADR 1410)*

```ail rules=type.bytes.24
fn main()
    w := b"\x21\x43\x21\x43"
    acts := b"\x01\x02\x03\x04\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01"
    mut out := List[int]()
    out.block_u4i8(w, acts.block_i8(8), 4, 4, 0, 1)
    print(out[0])                        # token 0: 1*1 + 3*2 + 1*3 + 3*4 + 2*1 + 4*1 + 2*1 + 4*1 = 34
    print(out[1])                        # token 1: 8 nibbles 1 + 3 + 1 + 3 + 2 + 4 + 2 + 4 = 20
    print(out.len())                     # 1 row * 1 group * 4 lanes
```

**type.bytes.47** — *(experimental)* `out.block_u8i8(w, xt, rb, g, r0, r1)` on a `List[int]` is `type.bytes.24` for weights of
one unsigned byte each (the 8-bit rows of an MLX model): the rows `r0` to `r1 - 1` of `w` have `rb` bytes, `rb` a multiple of
`g`, and `xt` is made by `block_i8(rb)`, one column to a byte. Element `((row - r0) * (rb / g) + group) * tw + token` of `out`
is the sum of `type.bytes.19` for group `group` (`g` bytes, a multiple of 4 up to 65536, against `g` columns) of row `row` and
token `token`, exact, equal to `w[a..a + g].dot_u8i8(x[c..c + g])` for that token's `x`, and 0 for a lane past the last token.
`out`, `w` read in place and the traps are those of `type.bytes.24`; an `xt` not made over `rb` columns also traps. *(ADR 1394)*

```ail rules=type.bytes.47
fn main()
    w := b"\x01\x02\xff\x80"
    acts := b"\x03\x04\x05\x02\x01\x01\x01\x01"
    mut out := List[int]()
    out.block_u8i8(w, acts.block_i8(4), 4, 4, 0, 1)
    print(out[0])                        # token 0: 1*3 + 2*4 + 255*5 + 128*2 = 1542
    print(out[1])                        # token 1: 1 + 2 + 255 + 128 = 386
    print(out.len())                     # 1 row * 1 group * 4 lanes
```

**type.bytes.25** — *(experimental)* `w.dot_q4_0(x)`, `w.dot_q8_0(x)` and `w.dot_q4_k(x)` on two `bytes` are the
exact integer sums of a row of GGUF blocks of that format (`w`) against the `i8` activations `x`, one `int` a block in a
`List[int]`; the scales are not read, the caller multiplies them in. A Q4_0 block is 18 bytes (a 2-byte scale, then 16
bytes: weight `j` the low nibble of byte `j`, weight `j + 16` the high nibble) against 32 bytes of `x`, and its sum is
`(nib - 8) * x` over its 32 weights. A Q8_0 block is 34 bytes (a scale, then 32 `i8` weights) against 32 bytes, and its
sum is `w * x`. A Q4_K super-block is 144 bytes (`d` and `dmin`, 12 bytes of packed 6-bit scales `sc[j]` and mins `m[j]`
for the 8 sub-blocks as `ggml` packs them, then 128 bytes where chunk `c` of 32 bytes holds sub-block `2c` in its low
nibbles and `2c + 1` in its high nibbles) against 256 bytes of `x` (sub-block `j` meets `x[32j..32j + 32]`); it gives
two numbers, `sum_j sc[j] * dot_j` and `sum_j m[j] * xsum_j`, where `dot_j` is the sum of nibble times `x` and `xsum_j` the
sum of `x` of sub-block `j`. `w` must be a whole number of blocks and `x` 32 bytes (256 for Q4_K) a block, else a trap.
Sums are exact on every target. Slices of variables and of fields are read in place. `out.sums_q4_0(w, x)`, `out.sums_q8_0(w, x)`
and `out.sums_q4_k(w, x)` on a `List[int]` store the same sums into `out` (its old elements dropped, its room reused when it is large
enough, and the same trap), so a loop over the rows of a matrix makes no list a row. *(ADR 1336)*

```ail rules=type.bytes.25
fn main()
    q4 := bytes.from_list([(if k < 2 then 0 else 0x99).to_u8() for k in 0..18])
    q8 := bytes.from_list([(if k < 2 then 0 else 2).to_u8() for k in 0..34])
    x := bytes.from_list([(3).to_u8() for _k in 0..32])
    print(q4.dot_q4_0(x))                # 32 weights of (9 - 8) * 3 = [96]
    print(q8.dot_q8_0(x))                # 32 weights of 2 * 3 = [192]
    both := q4.concat(q4)
    print(both[18..].dot_q4_0(x))        # the second block: [96]
```

**type.bytes.26** — *(experimental)* `b.f64s_le(at, n)`, `b.f32s_le(at, n)`, `b.i64s_le(at, n)` and
`b.i32s_le(at, n)` read `n` numbers of 8, 4, 8 and 4 bytes from `at`, each as the scalar read of the same
kind (`type.bytes.15`) would, and give them as a list: `List[float]`, `List[f32]` (each single widened
exactly), `List[int]` and `List[int]` (each sign-extended). `at` and `n` are `int`; the read traps, as the
slice `at..at + n * w` would (`type.bytes.4`), unless `0 <= at`, `0 <= n` and `at + n * w <= b.len()`. `n == 0`
gives an empty list. On every target (all are little-endian) `f64s_le` and `i64s_le` are one block copy.
*(ADR 1337)*

```ail rules=type.bytes.26
fn main()
    b := b"\x00\x00\x00\x00\x00\x00\xf0\x3f\x00\x00\x00\x00\x00\x00\x00\x40"
    print(b.f64s_le(0, 2))               # [1.0, 2.0]
    print(b.f64s_le(8, 1))               # [2.0]
    print(b.i32s_le(12, 1))              # [1073741824]
    print(b.f64s_le(16, 0).len())        # 0
```

**type.bytes.27** — *(experimental)* `out.push_f64s_le(xs)`, `out.push_f32s_le(xs)` and `out.push_i64s_le(xs)`
on a `List[u8]` add the little-endian bytes of every element of a `List[float]`, a `List[f32]` and a `List[int]`:
8, 4 and 8 bytes each, so `xs.len() * 8` (or `* 4`) bytes in all, the same as `push_f64_le` (`push_f32_le`,
`push_i64_le`) of each element in order. `xs` is not changed. `out.push_f16s_le(xs)` adds the 2 bytes of each
number of a `List[float]` as `push_f16_le` (`type.bytes.21`) would, in order: each rounded once to the nearest
half-precision number, ties to even. *(ADR 1337)*

```ail rules=type.bytes.27
fn main()
    mut out := List[u8]()
    out.push_f64s_le([1.0, 2.0])
    out.push_i64s_le([1])
    print(out.len())                     # 24
    print(bytes.from_list(out).f64s_le(0, 2))   # [1.0, 2.0]
```

**type.bytes.29** — *(experimental)* `fs.fold_planes(src, tw, k, planes)` on a `List[float]`, with `src` a
`List[int]`, folds digit planes to one number a token. `src` is read as blocks of `tw` elements (the lanes of `type.bytes.24`), and `tw >= planes * k`, `planes` from 1 to 4, `k >= 1`. `fs` is
cleared and made `src.len() / tw * k` long (its room is kept); element `b * k + j` is the `float` of the
wrapping sum over `p < planes` of `src[b * tw + planes * j + p]` shifted left by `8 * p` bits. So with tokens
split into three base-256 digit planes (token `j` in lanes `3 * j` to `3 * j + 2`), the three sums of
`block_u4i8` become the token's sum in one pass, with no checked arithmetic and no range scan on the caller's
side. A `src.len()` that is not a multiple of `tw`, a `planes`, `k` or `tw` outside those ranges, or more than
2^27 results traps. *(ADR 1343)*

```ail rules=type.bytes.29
fn main()
    src := [1, 2, 3, 0, 0, 0, 4, 5, 6, 0, 0, 0]
    mut fs := List[float]()
    fs.fold_planes(src, 6, 1, 3)
    print(fs)                            # [197121.0, 394500.0]
    fs.fold_planes(src, 6, 2, 3)
    print(fs.len())                      # 4: 2 blocks of 2 tokens
```

**type.bytes.30** — *(experimental)* `out.block_q4_0(w, xt, nb, r0, r1)`, `out.block_q8_0(w, xt, nb, r0, r1)` and
`out.block_q4_k(w, xt, nb, r0, r1)` on a `List[int]` store, for rows `r0` to `r1 - 1` of a GGUF matrix `w` whose rows are
`nb` blocks (`nb` super-blocks for Q4_K) of the format of `type.bytes.25`, the exact block sums of that rule for every
token of a block of up to 16 tokens, for prefill. `xt` is `acts.block_i8(k)` (`type.bytes.24`) with `k` the columns of a
row, 32 a block (256 a Q4_K super-block). `out` is made as long as the sums: for Q4_0 and Q8_0
`out[((row - r0) * nb + block) * tw + token]` is the block's sum for that token, and for Q4_K
`out[(((row - r0) * nb + block) * 2 + h) * tw + token]` with `h` 0 for `sumi` and 1 for `summs`, `tw` being the lanes of
`xt` (1, 4, 8 or 16) and a lane past the last token 0. Each sum equals the one `dot_q4_0`, `dot_q8_0` and `dot_q4_k` give for
that row and that token alone, so a token in a block equals the token alone, bit for bit. `w` written as a slice of a
variable or of a field is read in place. *(ADR 1344)*

**type.bytes.31** — A call of `type.bytes.30` traps unless `nb` is from 1 to 1048576, `0 <= r0 <= r1 <= 2147483647`
and the rows lie inside `w` (`r1 * nb` blocks), `xt` holds 1, 4, 8 or 16 lanes of `nb` blocks of columns, and the sums are
at most 134217728. *(ADR 1344)*

```ail rules=type.bytes.30,type.bytes.31
fn main()
    w := bytes.from_list([(if k % 18 < 2 then 0 else 0x99).to_u8() for k in 0..36])
    a := bytes.from_list([(3).to_u8() for _k in 0..32])
    b := bytes.from_list([(2).to_u8() for _k in 0..32])
    xt := a.concat(b).block_i8(32)
    mut out := List[int]()
    out.block_q4_0(w, xt, 1, 0, 2)       # two rows, one block, two tokens in 4 lanes
    print(out)                           # [96, 64, 0, 0, 96, 64, 0, 0]
```

**type.bytes.32** — *(experimental)* `ys.rows_u4i8(w, sc, bi, xt, sx, cx, xs, rb, g, r0, r1)` on a `List[float]` runs the
block product of `type.bytes.24` for rows `r0` to `r1 - 1` (`w`, `rb`, `g`, `xt` as there) and folds its sums with the
scales, pushing the finished `float` of every row and token after the elements `ys` already has, `(r1 - r0) * k` of them,
the token the faster index (`k = sx.len() / (rb / g)`, 1 to 16). `sc` and `bi` are `bytes` of 2-byte half-precision numbers
(`type.bytes.20`), one a group of a row from the first row of `w`: `sc[2 * (row * (rb / g) + group)]` and the same in `bi`.
`sx`, `cx` and `xs` hold a number for a group and a token at `group * k + token`. For each row and token the groups are
added in order, as `acc = acc + term`, every product and sum rounded on its own (never fused), so the bits are the same on
every target. With `cx` empty the token's sum is three digit planes in lanes `3 * token` to `3 * token + 2` of `xt` (the
planes of `type.bytes.29`), `v = s0 + 256 * s1 + 65536 * s2` read as `fold_planes` reads it, and `term = s * sx * v + b * xs`;
with `cx` as long as `sx`, one lane a token holds `v` and `term = s * (sx * v + cx) + b * xs`. `s` and `b` are the group's
scale and bias. `w`, `sc` and `bi` written as slices of a variable or of a field are read in place. A shape that does not
fit (the cases of `type.bytes.24`, scales or biases short of `r1` rows, a `sx`, `cx` or `xs` of another length, more than 16
tokens or more lanes than `xt` has, more than 2^27 results) traps. `ys.rows_u4i8_bf16(w, sc, bi, xt, sx, cx, xs, rb, g, r0, r1)` takes the same arguments and
reads `sc` and `bi` as bfloat16 numbers (`b.bf16_le`) in place of half-precision ones; everything else, bit for bit, is as above. *(ADR 1346, ADR 1409)*

**type.bytes.50** — *(experimental)* `ys.rows_u4i8_f32(w, sc, bi, xt, sx, cx, xs, rb, g, r0, r1)` and `ys.rows_u4i8_f32_bf16(w, sc, bi, xt, sx, cx, xs, rb, g, r0, r1)` on a
`List[f32]` are `type.bytes.32` in the `f32` profile (`std.gpu.25`): the arguments, shapes, traps and lanes are those of
`rows_u4i8` and `rows_u4i8_bf16`, with `sx`, `cx` and `xs` `List[f32]`s, and one finished `f32` is pushed for each row and token,
the token the faster index. The integer sums are those of `type.bytes.24`; a group's term is `fold32_term` of `tools/gpu/msl/fold32.h`
for modes 0 (`cx` empty: `s * sx * v + b * xs`, `v` the three digit planes of `type.bytes.29`) and 1 (`s * (sx * v + cx) + b * xs`), `v`
rounded to `f32` and every multiplication and addition one correctly rounded `f32` operation, never fused; `s` and `b` are the
group's scale and bias (half precision or bfloat16, both exactly `f32`). A row's value is not the terms added in order but their
tree sum (`std.gpu.42`). The bits are the same on every target. *(ADR 1417)*

```ail rules=type.bytes.50,std.gpu.42
fn main()
    w := b"\x21\x43\x21\x43\x21\x43\x21\x43"
    sc := b"\x00\x3c\x00\x3c"                    # two scales of 1.0 (half precision)
    bi := b"\x00\x00\x00\x00"
    acts := b"\x01\x02\x03\x04\x01\x01\x01\x01\x01\x02\x03\x04\x01\x01\x01\x01"
    sx := [0.5.to_f32(), 0.25.to_f32()]
    cx := [0.0.to_f32(), 0.0.to_f32()]
    xs := [0.0.to_f32(), 0.0.to_f32()]
    mut ys := List[f32]()
    ys.rows_u4i8_f32(w, sc, bi, acts.block_i8(16), sx, cx, xs, 8, 4, 0, 1)
    print(ys[0])                                 # 25.5: the sums 34 and 34, the terms 17.0 and 8.5, added as a tree
```

**type.bytes.51** — *(experimental)* `rows_u4i8` and `rows_u4i8_bf16` (`type.bytes.32`) also take two more forms of `xt`, and
give for each row and token the same bits as the forms of `type.bytes.32` do. (1) The three digit planes of one token as they
are, `pa ++ pb ++ pc` (`2 * rb` bytes each plane's worth of columns, `6 * rb` bytes in all: the bytes of `pack_planes`,
`type.bytes.49`), with `cx` empty and one token; it is the same as `xt.block_i8(2 * rb)` of that. (2) `acts.block_i8_lanes(k, g, planes)`
on `bytes`: `acts` is `t` tokens one after the other, each `planes` planes of `k` columns as they are (`planes` 1: 8-bit
activations, with `cx` set; 3: the digit planes, `cx` empty); `k` is `2 * rb`, at least 64 and a multiple of `2 * g`, `g` 16 or a multiple of 32 up to
65536 (the bytes of a group), `t` 1 to 16 (1 to 8 with three planes). The result is the lanes of the `t` tokens laid out for one
pass over the weights: its first 32 bytes are four words (a mark, `t`, `planes`, `k * 2^17 + g`); after them, for each 32 bytes
of a row's weights and each of the 16 steps over them (four weight bytes of the chunk, the low nibbles for the first eight
steps, the high ones after), `8 * ceil(t * planes / 8)` lanes of four bytes, the lane `l` holding the four columns those weights
multiply in one plane of one token, or zeros (with `g` 16, for each 16 bytes and 8 steps, four of each kind). With one plane, lane `l` is token `l`; with three, the tokens go in blocks of four,
block `b` from lane `12 * b`, its plane `p` in the run from `12 * b + n * p` for the `n` tokens of the block (4, or those left),
so that each plane of a block is a run of lanes. Such an `xt` goes to `rows_u4i8` with `sx`, `cx`, `xs` of `t * (rb / g)` numbers
(`group * t + token`), and `cx` empty exactly when `planes` is 3; the weights are read once for all `t` tokens and a token's
floats are the ones it gets alone (its groups added in order, every product and sum rounded on its own, never fused). A
`block_i8_lanes` call whose `k`, `g` or `planes` do not fit, or whose `acts` does not hold the bytes of 1 to 16 tokens (1 to 8
with three planes), traps; so does a `rows_u4i8` whose `xt` from `block_i8_lanes` does not match `rb` and `g`, or whose `cx`,
`sx` or `xs` do not fit the token count (the shape traps of `type.bytes.32`). *(ADR 1437)*

```ail rules=type.bytes.51
fn main()
    w := bytes.from_list([17.to_u8() for _ in 0..32])  # 64 weights, each 1
    sc := b"\x00\x3c"                                    # one scale of 1.0 (half precision)
    bi := b"\x00\x00"
    acts := bytes.from_list([(if i < 64 then 1 else 2).to_u8() for i in 0..128])  # two tokens of 64 columns
    xt := acts.block_i8_lanes(64, 32, 1)
    mut ys := List[float]()
    ys.rows_u4i8(w, sc, bi, xt, [1.0, 1.0], [0.0, 0.0], [0.0, 0.0], 32, 32, 0, 1)
    print(ys)                                          # [64.0, 128.0]: token 0 sums to 64, token 1 to 128
```

**type.bytes.52** — *(experimental)* `bytes.rows_fused()` is `true` when, on this target and CPU, `rows_u4i8` and
`rows_u4i8_bf16` run four rows at a time in one assembled kernel (the sums and the fold together, one token with `cx` set or with
the raw three planes of `type.bytes.51`) and the lanes of `block_i8_lanes` run in assembled kernels (several tokens): x86-64
(with AVX-VNNI, or without it in AVX2 forms of the same kernels, kksimp/ail#2370), and ARM64 with the dot product instructions
(`sdot`); it is `false` elsewhere, and where the environment variable `AIL_ROWS4` is `0` (for timing the two paths against each
other). `AIL_VNNI=0` makes an x86-64 CPU with AVX-VNNI run the AVX2 forms, for tests and timing, `AIL_ZMM=0` keeps a CPU with AVX-512 on the 256-bit kernels, and `AIL_AMX=0` one with Intel AMX on the 512-bit ones. On AMD x86-64 CPUs the one-token Q4_K and
Q6_K kernels prefetch weights non-temporally (`prefetchnta`; elsewhere `prefetcht0`); `AIL_PF_NTA=0` or `1` sets it, for timing. It says only which kernels run: every result of
`type.bytes.32` and `type.bytes.51` has the same bits either way, and a program that ignores it gets the same floats. Where it is
`false`, `block_i8_lanes` runs in AIL and is much slower than the same tokens as separate one-token calls (about 100 times on
x86-64, measured with `AIL_ROWS4=0`), so a program that can take either route asks it first. The packing
of `type.bytes.49` is assembled on the same targets and has no switch. *(ADR 1437)*

```ail rules=type.bytes.52
fn main()
    w := bytes.from_list([17.to_u8() for _ in 0..32])
    sc := b"\x00\x3c"
    bi := b"\x00\x00"
    xt := bytes.from_list([1.to_u8() for _ in 0..64]).block_i8(64)
    mut ys := List[float]()
    ys.rows_u4i8(w, sc, bi, xt, [1.0], [0.0], [0.0], 32, 32, 0, 1)
    print(ys)                                          # [64.0], whether or not bytes.rows_fused() is true
    print(bytes.rows_fused() or not bytes.rows_fused())  # true: the answer only says which kernels ran
```

**type.bytes.53** — *(experimental)* A `mut` `List[u8]` has an in-place store for each read of `type.bytes.15`:
`xs.set_u16_le(at, v)` writes the 2 bytes of `v` at index `at`, least significant first, and so on for `set_u8`, `set_i8` and the
`_le` and `_be` forms of `u16`, `i16`, `u32`, `i32`, `u64`, `i64`, `f32`, `f64` and `f16`. `v` has the type of the matching push
(`type.bytes.17`: a `u64` for `set_u64_le`, a `float` for the float kinds, rounded as the push rounds), and an `int` outside the
range of its kind traps as `x.to_u16()` would (`type.num.15`). The store traps unless `0 <= at` and `at + w <= xs.len()` for its
width `w`, as the read does: the list never grows, and a store past its end is a trap and not a push. It is one store
instruction when the index is in range. There is no `set_bf16_le`, as there is no push. *(ADR 1442)*

```ail rules=type.bytes.53
fn main()
    mut xs := [(0).to_u8() for _ in 0..8]
    xs.set_u16_le(0, 0xBEEF)
    xs.set_i16_be(2, -2)
    xs.set_u32_le(4, 1)
    print(bytes.from_list(xs).hex())                    # efbefffe01000000
    print(xs.i16_be(2))                                 # -2
```

**type.bytes.33** — *(experimental)* `ys.rows_q4_0(w, xt, sx, cx, nb, r0, r1)`, `ys.rows_q8_0(w, xt, sx, cx, nb, r0, r1)` and `ys.rows_q4_k(w, xt, sx, cx, nb, r0, r1)` on a
`List[float]` are the same for the GGUF rows of `type.bytes.30`: `(r1 - r0) * k` floats pushed, `k = sx.len() / nb`, element
`row * k + token`, `sx` and `cx` at `block * k + token`. The scale `d` is the half-precision number at the start of the block.
Q4_0 and Q8_0 with `cx` empty (three lanes a token): `term = d * sx * v`; with `cx` as long as `sx` (one lane a token):
`term = d * (sx * v + cx)`. Q4_K, one lane a token and `cx` empty (else a trap): `term = sx * (d * sumi - dmin * summs)`, `d`
and `dmin` the first two half-precision numbers of the super-block and `sumi`, `summs` the two sums of `type.bytes.30`.
Every row and token adds its blocks in order as `acc = acc + term`, unfused. For one token `rows_q4_k`, `rows_q8_0` and
`rows_q4_0` also take the three digit planes as they are (`xt` of `3 * 256 * nb` bytes for Q4_K and `3 * 32 * nb` for Q8_0
and Q4_0, `sx` one number a block or super-block, `cx` empty), `v = s0 + 256 * s1 + 65536 * s2`. `rows_q4_k` also takes more
than 16 tokens (up to 2^20, `cx` empty) in runs of 16, one after the other, each run `block_i8(256 * nb)` of its own tokens
(the last run's lanes those of its count: 1, 4, 8 or 16), each float the one its token gives alone. Traps as for
`type.bytes.32`. *(ADR 1346, ADR 1452, ADR 1586, ADR 1680)*

```ail rules=type.bytes.32,type.bytes.33
fn main()
    w := b"\x21\x43\x21\x43"
    acts := b"\x01\x02\x03\x04\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01\x01"
    mut one := List[u8]()
    one.push_f16_le(1.0)
    mut zero := List[u8]()
    zero.push_f16_le(0.0)
    sc := bytes.from_list(one)
    bi := bytes.from_list(zero)
    mut ys := List[float]()
    # Two tokens (sums 34 and 20 as in type.bytes.24): 1 * (0.5 * 34 + 0), 1 * (1.0 * 20 + 0).
    ys.rows_u4i8(w, sc, bi, acts.block_i8(8), [0.5, 1.0], [0.0, 0.0], [0.0, 0.0], 4, 4, 0, 1)
    print(ys)                            # [17.0, 20.0]
    q := bytes.from_list([(if k % 18 == 1 then 0x3c else if k % 18 < 2 then 0 else 0x99).to_u8() for k in 0..36])
    xt := bytes.from_list([(3).to_u8() for _k in 0..32]).concat(bytes.from_list([(2).to_u8() for _k in 0..32])).block_i8(32)
    ys.rows_q4_0(q, xt, [1.0, 0.5], [0.0, 0.0], 1, 0, 2)
    print(ys[2..])                       # sums 96 and 64: [96.0, 32.0, 96.0, 32.0]
```

**type.bytes.54** — *(experimental)* `ys.rows_q6_k(w, xt, sx, cx, nb, r0, r1)` on a `List[float]` pushes one float for each
GGUF Q6_K row `r0..r1` of `w` (`nb` super-blocks of 210 bytes a row) against one token: `xt` one plane (`block_i8(256 * nb)`)
with `cx` set, or the three digit planes as they are (`3 * 256 * nb` bytes) with `cx` empty. `sx` and `cx` hold one number a
group of 16 inputs (`16 * nb`). `v` is the group's sum of `type.bytes.34` (three planes: `s0 + 256 * s1 + 65536 * s2`) and
`s = d * scale`, `d` the half-precision number at the end of the super-block and `scale` the group's `i8`. One plane adds the
groups in order as `acc = acc + s * (sx * v + cx)`; three planes add them in pairs as
`acc = acc + (sa * sx_a * va + sb * sx_b * vb)`; every multiply and add is rounded on its own, so the bits are the same on
every target. Several tokens (prefill) come in the lanes of `block_i8` (`type.bytes.24`) as for `type.bytes.33`: `k =
sx.len() / (16 * nb)` tokens (at most 16), one lane a token with `cx` as long as `sx`, or three lanes a token (`3j..3j + 2`
the digit planes of token `j`) with `cx` empty; `sx` and `cx` at `group * k + token`, `(r1 - r0) * k` floats pushed, element
`row * k + token`, each the float that token alone gives. A trap unless `xt` is one token's one or three planes or the
lanes of `k` tokens (`planes * k` lanes at most), `sx` is `16 * nb * k` long and `cx` as long as `sx` (one plane) or empty
(three). *(ADR 1453)*

```ail rules=type.bytes.54
fn main()
    # One Q6_K super-block: weights 33 (`q - 32` = 1), scales 1..16, `d` = 0.5.
    mut blk := List[u8]()
    for _i in 0..128
        blk.push_u8(0x11)
    for _i in 0..64
        blk.push_u8(0xaa)
    for g in 0..16
        blk.push_u8(g + 1)
    blk.push_f16_le(0.5)
    w := bytes.from_list(blk)
    xt := bytes.from_list([(2).to_u8() for _k in 0..256]).block_i8(256)
    sx := [1.0 for _g in 0..16]
    cx := [0.0 for _g in 0..16]
    mut ys := List[float]()
    # Each group's sum is 16 * 1 * 2 = 32; the terms are 0.5 * g * 32 for g = 1..16.
    ys.rows_q6_k(w, xt, sx, cx, 1, 0, 1)
    print(ys)                            # [2176.0]
```

**type.bytes.55** — *(experimental)* `ys.rows_q6_k_fast(w, xt, sx, nb, r0, r1)` on a `List[float]` is the opt-in fast form of
`type.bytes.54` for one token with one activation scale a super-block: `xt` is the token's `256 * nb` `i8` activations
(`block_i8(256 * nb)`), `sx` holds `nb` numbers, one a super-block. It pushes one float for each Q6_K row `r0..r1` of `w`
(`nb` super-blocks of 210 bytes a row), the sum over the row's super-blocks of `(d * sx) * isum`, where `d` is the
super-block's half-precision number and `isum = sum(scale * v)` over its 16 groups, `v` the group's exact sum of
`type.bytes.34` and `scale` the group's `i8`; `isum` is exact. The order of the sum and its precision (single precision at
least) are the implementation's, so the results may differ between targets and from `rows_q6_k`; the exact form stays
`rows_q6_k`. A trap unless `nb` is 1 to 1048576, the rows lie inside `w`, `xt` is `256 * nb` bytes and `sx` is `nb` long.
*(ADR 1463)*

```ail rules=type.bytes.55
fn main()
    # One Q6_K super-block: weights 33 (`q - 32` = 1), scales 1..16, `d` = 0.5.
    mut blk := List[u8]()
    for _i in 0..128
        blk.push_u8(0x11)
    for _i in 0..64
        blk.push_u8(0xaa)
    for g in 0..16
        blk.push_u8(g + 1)
    blk.push_f16_le(0.5)
    w := bytes.from_list(blk)
    xt := bytes.from_list([(2).to_u8() for _k in 0..256]).block_i8(256)
    mut ys := List[float]()
    # Each group's sum is 16 * 1 * 2 = 32; isum = 32 * (1 + ... + 16) = 4352, times 0.5 * 1.0.
    ys.rows_q6_k_fast(w, xt, [1.0], 1, 0, 1)
    print(ys)                            # [2176.0]
```

**type.bytes.80** — *(experimental)* `ys.rows_q6_k_sb(w, xt, sx, nb, r0, r1)` on a `List[float]` is `rows_q6_k_fast`
(`type.bytes.55`) with its order and precision fixed, for one token or a prompt block: `xt` is one token's `256 * nb` `i8`
activations, or 4, 8 or 16 lanes of `block_i8(256 * nb)` (`type.bytes.24`) holding `k = sx.len() / nb` tokens, and `sx` holds
one number a super-block and token, at `block * k + token`. For each row `r0..r1` and token it starts from 0.0 and adds its
super-blocks in order as `acc = acc + (d * sx) * isum`, every multiply and add rounded on its own in double, `isum` the exact
`sum(scale * v)` of `type.bytes.55`. It pushes `(r1 - r0) * k` floats, element `row * k + token`. The results are the same
bits on every target, and a token gives the same float alone or in lanes. A trap unless `nb` is 1 to 1048576, the rows lie
inside `w`, `sx` is a non-empty multiple of `nb` long, and `xt` is one token's bytes with `k` 1 or lanes holding `k` tokens at
least. More than 16 tokens (up to 2^20) come in runs of 16 as `rows_q4_k` takes them (`type.bytes.33`), each float the one
its token gives alone. *(ADR 1582, ADR 1680)*

```ail rules=type.bytes.80
fn main()
    # One Q6_K super-block: weights 33 (`q - 32` = 1), scales 1..16, `d` = 0.5.
    mut blk := List[u8]()
    for _i in 0..128
        blk.push_u8(0x11)
    for _i in 0..64
        blk.push_u8(0xaa)
    for g in 0..16
        blk.push_u8(g + 1)
    blk.push_f16_le(0.5)
    w := bytes.from_list(blk)
    xt := bytes.from_list([(2).to_u8() for _k in 0..256]).block_i8(256)
    mut ys := List[float]()
    # isum = 32 * (1 + ... + 16) = 4352, times 0.5 * 1.0.
    ys.rows_q6_k_sb(w, xt, [1.0], 1, 0, 1)
    print(ys)                            # [2176.0]
```

**type.bytes.81** — *(experimental)* `ys.rows_q3_k_sb(w, xt, sx, nb, r0, r1)` on a `List[float]` is `rows_q6_k_sb`
(`type.bytes.80`) for GGUF Q3_K rows (110-byte super-blocks): the same arguments, order and precision, with `v` the exact group
sums `sum((q - 4) * x)` of `sums_q3_k` (`type.bytes.34`), `scale` each group's six bits minus 32 as `rows_q3_k` unpacks them
(`type.bytes.67`), and `d` the half at byte 108. For each row and token it starts from 0.0 and adds its super-blocks in order as
`acc = acc + (d * sx) * isum`, `isum = sum(scale * v)` exact. The results are the same bits on every target, and a token gives
the same float alone or in lanes. The traps are those of `rows_q6_k_sb`. *(ADR 1591)*

```ail rules=type.bytes.81
fn main()
    # One Q3_K super-block: every weight 5 (`q - 4` = 1), the sixteen scales 1, 2, ..., 16, `d` = 0.5.
    mut blk := List[u8]()
    for _i in 0..32
        blk.push_u8(0xff)
    for _i in 0..64
        blk.push_u8(0x55)
    for b in [0x91, 0xa2, 0xb3, 0xc4, 0xd5, 0xe6, 0xf7, 0x08, 0xaa, 0xaa, 0xaa, 0xea]
        blk.push_u8(b)
    blk.push_f16_le(0.5)
    w := bytes.from_list(blk)
    xt := bytes.from_list([(2).to_u8() for _k in 0..256]).block_i8(256)
    mut ys := List[float]()
    # isum = 32 * (1 + ... + 16) = 4352, times 0.5 * 1.0.
    ys.rows_q3_k_sb(w, xt, [1.0], 1, 0, 1)
    print(ys)                            # [2176.0]
```

**type.bytes.104** — *(experimental)* `ys.rows_q4_k_odd(w, xt, sx, nb, r0, r1)` on a `List[float]` is `rows_q6_k_sb`
(`type.bytes.80`) for GGUF Q4_K rows (144-byte super-blocks) whose minimum is exactly 7.5 times the scale: the same arguments,
order and precision. `sumi = sum(scale * dot)` and `summs = sum(min * xsum)` are the exact integers of `rows_q4_k`
(`type.bytes.33`), and `d` is the half at byte 0. The half at byte 2 (`dmin`) is not read. For each row and token it starts
from 0.0 and adds its super-blocks in order as `acc = acc + (d * sx) * (sumi - 7.5 * summs)`, the difference exact. With equal
scale and minimum fields a weight is `d / 2 * scale * (2 * q - 15)`, an odd number from -15 to 15 times a scale (what GGUF
IQ3_S stores), and the results are those of `rows_q6_k_sb` for the same weights. They are the same bits on every target, and a
token gives the same float alone or in lanes. The traps are those of `rows_q6_k_sb`. *(ADR 1701)*

```ail rules=type.bytes.104
fn main()
    # One Q4_K super-block: every nibble 8 (`2 * q - 15` = 1), every scale and minimum 1, `d` = 2.0, `dmin` not read.
    mut blk := List[u8]()
    blk.push_f16_le(2.0)
    blk.push_f16_le(0.0)
    for b in [1, 1, 1, 1, 1, 1, 1, 1, 0x11, 0x11, 0x11, 0x11]
        blk.push_u8(b)
    for _i in 0..128
        blk.push_u8(0x88)
    w := bytes.from_list(blk)
    xt := bytes.from_list([(2).to_u8() for _k in 0..256]).block_i8(256)
    mut ys := List[float]()
    # sumi = 256 * 8 * 2 = 4096 and summs = 512: 2.0 * 1.0 * (4096 - 3840).
    ys.rows_q4_k_odd(w, xt, [1.0], 1, 0, 1)
    print(ys)                            # [512.0]
```

**type.bytes.98** — *(experimental)* `ys.rows_q8_0_s(w, xt, sx, cx, nb, r0, r1)`, `ys.rows_q4_0_s`, `ys.rows_q5_0_s`,
`ys.rows_mxfp4_s` and `ys.rows_iq4_nl_s` (the same arguments) on a `List[float]` are `rows_q8_0`, `rows_q4_0` (`type.bytes.33`),
`rows_q5_0`, `rows_mxfp4` (`type.bytes.61`) and `rows_iq4_nl` (`type.bytes.69`) for one plane, with the fold in singles: `xt`
is one token's plane (`block_i8(32 * nb)`) or 2 to 16 tokens in the lanes of `block_i8` (`type.bytes.24`), and `sx` and `cx`
hold `k = sx.len() / nb` numbers a block at `block * k + token`. `v` is the same exact block sum. For each row `r0..r1` and token
it starts from 0.0 and adds its blocks in order as `acc = fma(d, fma(sx, v, cx), acc)`, each `fma` rounded once to a single
(`f32`), `sx` and `cx` the given floats rounded to singles, and `d` the block's scale as a single (the half, or MXFP4's
`2^(e - 128)`: exact). It pushes `(r1 - r0) * k` floats (the singles, exactly), element `row * k + token`. The results are the
same bits on every target, and a token gives the same float alone or in lanes. A trap unless `cx` is as long as `sx`, and as
the method without `_s` traps. `ys.rows_q4_k_s`, `ys.rows_q5_k_s` and `ys.rows_q6_k_s` are `rows_q4_k`, `rows_q5_k`
(`type.bytes.62`) and `rows_q6_k` (`type.bytes.54`) the same way, for one plane: Q4_K and Q5_K (`cx` empty) add each
super-block as `acc = fma(sx, fma(d, f32(sumi), -f32(dmin * summs)), acc)`, `d` and `dmin` the super-block's halves (singles
exactly) and `f32(x)` `x` rounded once to a single; Q6_K (`sx` and `cx` one number a group of 16, `cx` as long as `sx`) adds
each group as `acc = fma(s, fma(sx, v, cx), acc)`, `s = d * scale` the half times the group's `i8` (a single exactly).
`rows_q4_k_s` and `rows_q5_k_s` also take more than 16 tokens (up to 2^20) in runs of 16 as `rows_q4_k` takes them
(`type.bytes.33`), each float the one its token gives alone. `rows_q8_0_s`, `rows_q4_0_s`, `rows_q5_0_s`, `rows_mxfp4_s` and
`rows_iq4_nl_s` take more than 16 tokens (up to 2^20) too, but each run of 16 keeps its own lists, run after run: `xt` is the
runs' `block_i8`, `sx` and `cx` the lists each run alone would have, and the call pushes what those calls would push, in
order (token `t` of run `g` of `c` tokens at row `r`: `16 * g * (r1 - r0) + r * c + t`). *(ADR 1636, ADR 1680)*

```ail rules=type.bytes.98
fn main()
    # One Q8_0 block: `d` = 0.5, every weight 3; every activation 2, so `v` = 192.
    mut blk := List[u8]()
    blk.push_f16_le(0.5)
    for _i in 0..32
        blk.push_u8(3)
    w := bytes.from_list(blk)
    xt := bytes.from_list([(2).to_u8() for _k in 0..32]).block_i8(32)
    mut ys := List[float]()
    # fma(0.5, fma(0.1 as a single, 192.0, 0.25), 0.0)
    ys.rows_q8_0_s(w, xt, [0.1], [0.25], 1, 0, 1)
    print(ys)                            # [9.725000381469727]
```

**type.bytes.56** — *(experimental)* `ys.rows_q4_k_planes(w, xt, sx, nb, r0, r1)` on a `List[float]` is `rows_q4_k`
(`type.bytes.33`) for `k = sx.len() / nb` tokens (1 to 5) of three `i8` digit planes each, the exact form of a prompt block:
`xt` holds them in the lanes of `block_i8(256 * nb)` (`type.bytes.24`), lanes `3j..3j + 2` the planes of token `j`, or one
token's planes as they are (`3 * 256 * nb` bytes). A token's `sumi` and `summs` are `s0 + 256 * s1 + 65536 * s2` of its
planes' sums (wrapping), and each row and token adds its super-blocks in order as `acc = acc + sx * (d * sumi - dmin *
summs)`, every multiply and add rounded on its own. It pushes `(r1 - r0) * k` floats, element `row * k + token`, `sx` at
`block * k + token`; each is the float that token alone gives in `rows_q4_k`. A trap unless `nb` is 1 to 1048576, the rows
lie inside `w`, `sx` is a non-empty multiple of `nb` long and `xt` is one token's three planes or `block_i8` lanes holding
`3 * k` of them at least. *(ADR 1469)*

```ail rules=type.bytes.56
fn main()
    # One Q4_K super-block: `d` 1.0, `dmin` 0, every group's scale 1 and min 0, every 4-bit weight 1.
    mut blk := List[u8]()
    blk.push_f16_le(1.0)
    blk.push_f16_le(0.0)
    for i in 0..12
        blk.push_u8(if i < 4 or i >= 8 then 1 else 0)
    for _i in 0..128
        blk.push_u8(0x11)
    w := bytes.from_list(blk)
    # Two tokens, every activation of a plane the same: planes (1, 0, 0) and (2, 1, 0).
    mut acts := List[u8]()
    for v in [1, 0, 0, 2, 1, 0]
        for _i in 0..256
            acts.push_u8(v)
    xt := bytes.from_list(acts).block_i8(256)
    mut ys := List[float]()
    # sumi: 256 * 1 = 256 and 256 * 2 + 256 * 256 * 1 = 66048, times `sx` 1.0 and 0.5.
    ys.rows_q4_k_planes(w, xt, [1.0, 0.5], 1, 0, 1)
    print(ys)                            # [256.0, 33024.0]
```

**type.bytes.62** — *(experimental)* `ys.rows_q5_k(w, xt, sx, cx, nb, r0, r1)` on a `List[float]` is `rows_q4_k`
(`type.bytes.33`) for GGUF Q5_K rows (176-byte super-blocks), with the `sumi` and `summs` of `sums_q5_k` (`type.bytes.34`) in
place of Q4_K's. It takes what `rows_q4_k` takes: one token as one plane (`block_i8(256 * nb)`) or its three digit planes as
they are (`3 * 256 * nb` bytes, the sums joined as `s0 + 256 * s1 + 65536 * s2`), or 2 to 16 tokens of one plane in the
lanes of `block_i8`; `cx` is empty. Each row and token adds its super-blocks in order as `acc = acc + sx * (d * sumi - dmin *
summs)`, every multiply and add rounded on its own, so the result is that of `sums_q5_k` and that fold written out, on every
target. It pushes `(r1 - r0) * k` floats, element `row * k + token`, `sx` at `block * k + token`, and traps as `rows_q4_k`
does. More than 16 tokens (up to 2^20) come in runs of 16 as `rows_q4_k` takes them (`type.bytes.33`), each float the one its
token gives alone. *(ADR 1514, ADR 1680)*

```ail rules=type.bytes.62
fn main()
    # One Q5_K super-block: `d` 1.0, `dmin` 0, every group's scale 1 and min 0, every 4-bit weight 1 and every fifth bit set.
    mut blk := List[u8]()
    blk.push_f16_le(1.0)
    blk.push_f16_le(0.0)
    for i in 0..12
        blk.push_u8(if i < 4 or i >= 8 then 1 else 0)
    for _i in 0..32
        blk.push_u8(0xff)
    for _i in 0..128
        blk.push_u8(0x11)
    w := bytes.from_list(blk)
    xt := bytes.from_list([1.to_u8() for _i in 0..256]).block_i8(256)
    mut ys := List[float]()
    # Every weight is 1 + 16: sumi is 256 * 17.
    ys.rows_q5_k(w, xt, [1.0], [], 1, 0, 1)
    print(ys)                            # [4352.0]
```

**type.bytes.67** — *(experimental)* `ys.rows_q3_k(w, xt, sx, cx, nb, r0, r1)` and `ys.rows_q2_k(w, xt, sx, cx, nb, r0, r1)`
on a `List[float]` push one float for each GGUF Q3_K row (110-byte super-blocks) or Q2_K row (84-byte super-blocks)
`r0..r1` of `w` against one token: `xt` one plane (`block_i8(256 * nb)`) or its three digit planes as they are
(`3 * 256 * nb` bytes). `rows_q3_k` is `rows_q6_k` (`type.bytes.54`) with the group sums of `sums_q3_k` (`type.bytes.34`)
and `scale` the group's signed 6-bit scale: `sx` holds one number a group of 16 inputs (`16 * nb`), `cx` as long as `sx`
with one plane and empty with three, and the same fold. `rows_q2_k` is `rows_q5_k` (`type.bytes.62`) with the `sumi` and
`summs` of `sums_q2_k`: `sx` holds one number a super-block, `cx` is empty, and each super-block adds
`acc = acc + sx * (d * sumi - dmin * summs)`. Every multiply and add is rounded on its own, so the bits are those of the
block sums and the fold written out, on every target. A trap unless `xt` is one token's one or three planes and `sx` and
`cx` are as long as said. Several tokens (a draft, a prompt block) come as 2 to 16 tokens of one plane in the lanes of
`block_i8` (`type.bytes.24`): `k = sx.len()` over one token's length, `sx` and `cx` at `group * k + token` (Q2_K: `block *
k + token`), `(r1 - r0) * k` floats pushed, element `row * k + token`, each the float that token alone gives. *(ADR 1567)*

```ail rules=type.bytes.67
fn main()
    # One Q3_K super-block: every high bit set, every 2-bit weight 1 (so 1 + 4 - 4 = 1), every scale 1, `d` 1.0.
    mut q3 := List[u8]()
    for i in 0..108
        q3.push_u8(if i < 32 then 0xff elif i < 96 then 0x55 elif i < 104 then 0x11 else 0xaa)
    q3.push_f16_le(1.0)
    # One Q2_K super-block: every scale 1 and min 1, every 2-bit weight 1, `d` 1.0 and `dmin` 0.5.
    mut q2 := List[u8]()
    for i in 0..80
        q2.push_u8(if i < 16 then 0x11 else 0x55)
    q2.push_f16_le(1.0)
    q2.push_f16_le(0.5)
    xt := bytes.from_list([1.to_u8() for _i in 0..256]).block_i8(256)
    mut ys := List[float]()
    ys.rows_q3_k(bytes.from_list(q3), xt, [1.0 for _i in 0..16], [0.0 for _i in 0..16], 1, 0, 1)
    # Q2_K: d * sumi - dmin * summs = 256 - 0.5 * 256.
    ys.rows_q2_k(bytes.from_list(q2), xt, [1.0], [], 1, 0, 1)
    print(ys)                            # [256.0, 128.0]
```

**type.bytes.34** — *(experimental)* `out.sums_q6_k(w, x)`, `out.sums_q5_k(w, x)`, `out.sums_q3_k(w, x)` and
`out.sums_q2_k(w, x)` on a `List[int]` store the exact integer sums of a row of GGUF K-quant super-blocks `w` (256 weights
each) against the `i8` activations `x` (256 bytes a block, `x[256b..256b + 256]` meets block `b`), as `type.bytes.25` does for
the formats it names, into `out` (its old elements dropped, its room reused, the same trap unless `w` is a whole number of
blocks and `x` 256 bytes a block). The weights are read where they lie, no unpacked copy is made; scales are not applied. A
**Q6_K** block is 210 bytes (`ql` 128, `qh` 64, 16 `i8` scales, `d`) and a **Q3_K** block 110 bytes (`hmask` 32, `qs` 64, 12
bytes of packed scales, `d`), each giving 16 numbers, one for every group of 16 weights, `sum(weight * x)` with the weight as
`ggml`'s `dequantize_row_q6_K` (`q - 32`, 6 bits) and `dequantize_row_q3_K` (2 bits of `qs` minus 4 where the bit of `hmask` is
clear) decode it, before the scale (group `g` meets `x[16g..16g + 16]`; the caller multiplies by the group's scale and `d`). A
**Q5_K** block is 176 bytes (`d`, `dmin`, 12 bytes of scales and mins, `qh` 32, `qs` 128) and a **Q2_K** block 84 bytes (16
scale bytes, each a 4-bit scale and a 4-bit min, `qs` 64, `d`, `dmin`), each giving two numbers as Q4_K does, `sumi = sum
scale * sum(q * x)` and `summs = sum min * sum(x)`, over the 8 sub-blocks of 32 weights (Q5_K; the weight is the Q4_K nibble plus
16 where bit `j` of `qh` is set; scales as `type.bytes.25`) or the 16 groups of 16 (Q2_K). Sums are exact on every target.
*(ADR 1350)*

**type.bytes.35** — *(experimental)* `out.block_q6_k(w, xt, nb, r0, r1)`, `out.block_q5_k`, `out.block_q3_k` and
`out.block_q2_k` store, for rows `r0` to `r1 - 1` of a matrix `w` whose rows are `nb` super-blocks, the sums of
`type.bytes.34` for every token of a block `xt` from `acts.block_i8(256 * nb)`, as `type.bytes.30` does: with `per` 16 for Q6_K
and Q3_K and 2 for Q5_K and Q2_K, `out[(((row - r0) * nb + block) * per + h) * tw + token]` is number `h` of the block for that
token, a lane past the last token 0, and each sum equals the one `sums_*` gives for that row and token alone. The conditions and
the trap are those of `type.bytes.31`. *(ADR 1350)*

```ail rules=type.bytes.34,type.bytes.35
fn main()
    w := bytes.from_list([(if k < 128 then 0x11 else 0).to_u8() for k in 0..210])
    x := bytes.from_list([(2).to_u8() for _k in 0..256])
    mut out := List[int]()
    out.sums_q6_k(w, x)
    print(out[0])                        # 16 weights of (1 - 32) * 2 = -992
    print(out.len())                     # 16 groups
    out.block_q6_k(w, x.block_i8(256), 1, 0, 1)
    print(out[0])                        # one token, one lane: -992
```

**type.bytes.38** — *(experimental)* The attention of a decode step over a half-precision cache, as three methods on
a `List[float]`. `sc.scores_f16(q, qb, rep, kc, kb, step, hd, n, scale)` pushes `rep * n` numbers after the elements `sc`
has: those of query head `j` (`q[qb + j * hd..][..hd]`, `j < rep`) come before those of head `j + 1`, and number `t` of
head `j` is `q[qb + j * hd..][..hd].dot_f16_le(kc[kb + t * step..][..2 * hd]) * scale` (`type.bytes.22`), so the same bits
as that expression, each key widened once for two heads. `sc.scores_bf16(q, qb, rep, kc, kb, step, hd, n, scale)` takes the same arguments with the keys
bfloat16 numbers: number `t` of head `j` is `q[qb + j * hd..][..hd].dot_bf16_le(kc[kb + t * step..][..2 * hd]) * scale`
(`type.bytes.64`), the same bits as that expression. `ys.softmax_rows(w)` replaces each row of `w` elements by
`exp(x - top) / total`, `top` the largest element of the row (a NaN skipped) and `total` the sum of the `exp` terms in
element order: the softmax of `std.tensor.24` on each row. `out.mix_f16(wt, t0, wstride, rep, vc, vb, vrow)` with
`out` of `rep` heads of `m / rep` numbers adds to `out[j * (m / rep) + i]` the number
`wt[t0 + j * wstride..][..vrow].dot_f16_le(vc[vb + 2 * i * vrow..][..2 * vrow])`: the value rows are `vrow` half-precision
numbers each (the positions of one dimension, a transposed value cache), `i` below `m / rep`. A key, weight or value row that
is not inside its list or bytes, `hd`, `vrow` or `rep` out of range (`rep` is 1 to 1024), a list that is not whole rows of
`w`, or more than 2^27 numbers traps. No product is fused with a sum, so the results are the same on every target.
The cache `kc` or `vc` of `scores_f16`, `scores_bf16`, `mix_f16`, `scores_q8_0` (`type.bytes.60`) and `mix_q8_0` (`type.bytes.57`) is a
`bytes` or a `List[u8]`; a list is read in place, with the same results, so a cache that grows by `push_f16_le` or
`push_q8_0` is passed as it is. *(ADR 1361)*

**type.bytes.39** — *(experimental)* `x.rms_norm(w, eps)` on a `List[float]` is a new list of `x[i] * k * w[i]` (`x[i] * k`
rounded first), `k = 1.0 / (x.dot(x) / n + eps).sqrt()` with `n = x.len()`, the sum of squares in the order of `dot`
(`type.coll.36`); the lists must have one length, and an empty `x` gives an empty list. `v.rope(nh, hd, cs, sn)` turns each
of the `nh` heads of `hd` numbers (even, from 2) at the start of `v`, with `a = v[b + i]` and `c = v[b + i + hd / 2]` for `i`
below `hd / 2`: `v[b + i] = a * cs[i] - c * sn[i]` and `v[b + i + hd / 2] = c * cs[i] + a * sn[i]`, each product rounded
before the sum; `cs` and `sn` need `hd / 2` numbers. `g.silu_mul(u, a, b)` is a new list with, for `i` in `a..b`,
`g[i] / (1.0 + (-g[i]).exp()) * u[i]`, the division rounded before the product (`0 <= a <= b`, both lists at least `b` long).
Out-of-range arguments trap. *(ADR 1361)*

```ail rules=type.bytes.38,type.bytes.39
fn main()
    q := [1.0, 2.0, 3.0, 4.0]
    mut kb := List[u8]()
    for x in [1.0, 0.5, 0.25, 0.0, 2.0, 1.0, 0.0, 0.5]
        kb.push_f16_le(x)
    kc := bytes.from_list(kb)
    mut sc := List[float]()
    # One head of 4 numbers against two keys: 1 + 1 + 0.75 + 0 = 2.75 and 2 + 2 + 0 + 2 = 6.
    sc.scores_f16(q, 0, 1, kc, 0, 8, 4, 2, 1.0)
    print(sc)                            # [2.75, 6.0]
    sc.softmax_rows(2)
    print(sc[0] < sc[1])                 # true
    mut out := [0.0, 0.0]
    vc := b"\x00\x3c\x00\x40\x00\x40\x00\x44"
    # Weights 0.5 and 0.25 against the value rows [1, 2] and [2, 4]: 1.0 and 2.0.
    out.mix_f16([0.5, 0.25], 0, 2, 1, vc, 0, 2)
    print(out)                           # [1.0, 2.0]
    print([3.0, 4.0].rms_norm([1.0, 1.0], 0.0)[0] > 0.84)   # true
    mut v := [1.0, 0.0, 0.0, 1.0]
    v.rope(1, 4, [0.0, 1.0], [1.0, 0.0])
    print(v)                             # [0.0, 0.0, 1.0, 1.0]
    print([0.0, 1.0].silu_mul([2.0, 2.0], 0, 2)[0])   # 0.0
```

**type.bytes.65** — *(experimental)* `out.attend_f16(q, qb, rows, hd, n0, grp, win, ks, kb, step, vs, vb, scale, cap, alibi)` on
a `List[float]`
pushes the attention outputs of `rows` query rows of `hd` numbers (row `r` is `q[qb + r * hd..][..hd]`) over a
half-precision cache in blocks of 16 positions, computed in `f32`: `rows * hd` numbers, row `r`'s before row `r + 1`'s, each an
`f32` widened exactly. Row `r` attends to positions `lo..n0 + r / grp`, `lo` being `n0 + r / grp - win` (at least 0) for a
window `win` above 0, else 0; the blocks no row reaches are not read. Position `16 * j + t` of block `j` has its key at
`ks[j][kb + t * step..][..2 * hd]` and its value number `i` at `vs[j][vb + 32 * i + 2 * t..][..2]` (a value cache by feature,
16 positions a row); `ks` and `vs` are `List[bytes]`. Every operation is one correctly rounded `f32` operation, the query
numbers, `scale` and `cap` first rounded to `f32`; `fma(a, b, c)` is `a * b + c` rounded once. `dot` fuses the `hd` products in
order from 0.0 (`d = fma(q[i], k[i], d)`). With `cap` 0.0 a score is `dot * scale`; otherwise it is `cap * tanh32(dot * k)`
with `k = scale / cap` (a soft cap), `tanh32(y) = (1 - t) / (1 + t)` with the sign of `y`, `t = exp32(-(|y| + |y|))`. With `alibi` not 0.0 (an ALiBi slope, rounded to `f32`) the score of position `p` then becomes `fma(alibi, p, score)`, `p` rounded to `f32`. Each row keeps `m` (from minus infinity), `l` (from 0.0) and its
outputs `o` (from 0.0), block by block: when the block's largest score `m'` (of the positions the row reaches) is above `m`, `l`
and each `o` are multiplied by `exp32(m - m')` and `m` becomes `m'`; the weights are `e[t] = exp32(s[t] - m)` (`std.gpu.26`;
0.0 for a position the row does not reach), `l` adds their sum by that tree, and `o[i] = fma(e[t], v[t][i], o[i])` for the
positions the row reaches in order. The outputs are `o / l`. With finite numbers the results are the same bits on every
target, and a row does not depend on the other rows of the call. Out-of-range arguments, a missing block, or a key or value
row outside its bytes trap. `out.attend_q8_0(q, qb, rows, hd, n0, grp, win, ks, kb, step, vs, vb, vstep, scale, cap, alibi)` is
the same over a cache in Q8_0 blocks (`type.bytes.57`), keys and values alike position by position: position `16 * j + t`
has its key at `ks[j][kb + t * step..]` and its value at `vs[j][vb + t * vstep..]`, each `hd / 32` blocks of 34 bytes,
and number `i` of either is `d * w`, `d` the half-precision scale of its block and `w` its `i8` weight (exact in an
`f32`); the rest is `attend_f16`'s, the same bits on every target. `hd` must be a multiple of 32 and `vstep` not
negative, else it traps. `out.attend_f16_ml(..)` and `out.attend_q8_0_ml(..)` take the same arguments as `attend_f16` and
`attend_q8_0` (the ALiBi slope included) and push the same `rows * hd` outputs, then `m` and `l` of each row in turn
(`2 * rows` numbers, each an `f32` widened exactly), so a caller can merge rows computed over disjoint position ranges.

`out.attend_q8_0_at(.., at)` and `out.attend_q8_0_ml_at(.., at)` take the arguments of `attend_q8_0` and one more, a
`List[int]`: block `j` starts `at[j]` bytes into `ks[j]` and into `vs[j]`, so its key at position `16 * j + t` is at
`ks[j][at[j] + kb + t * step..]` and its value at `vs[j][at[j] + vb + t * vstep..]`. Entries of `ks` (and of `vs`) may
then be the same `bytes`, many blocks in one piece of memory. The numbers are `attend_q8_0`'s, bit for bit. Fewer
offsets than blocks the last row reaches, or a negative one, traps. *(ADR 1754)*

`out.attend_f32(q, qb, rows, hd, n0, grp, win, ks, kb, step, vs, vb, vstep, scale, cap, alibi)` is the same as `attend_q8_0` over a cache of little-endian `f32` numbers, keys and values position by position: position `16 * j + t` has its key at `ks[j][kb + t * step..][..4 * hd]` and its value at `vs[j][vb + t * vstep..][..4 * hd]`; the rest is `attend_f16`'s, the same bits on every target. `vstep` must not be negative, else it traps. *(ADR 1564, ADR 1583, ADR 1598)*

```ail rules=type.bytes.65
fn main()
    mut kb := List[u8]()
    for x in [1.0, 0.0, 0.0, 1.0]
        kb.push_f16_le(x)
    mut vb := List[u8]()
    for i in 0..2
        for t in 0..16
            vb.push_f16_le(if t == 0 then 2.0 else if t == 1 then 4.0 else 0.0)
    mut out := List[float]()
    # One row against two positions with equal scores: the mean of the two values, 3.0, for both numbers.
    out.attend_f16([1.0, 1.0], 0, 1, 2, 2, 1, 0, [bytes.from_list(kb)], 0, 4, [bytes.from_list(vb)], 0, 1.0, 0.0, 0.0)
    print(out)                           # [3.0, 3.0]
```

**type.bytes.99** — *(experimental)* `out.attend_f16_t(q, qb, rows, hd, n0, grp, win, ks, kb, step, vs, vb, vstep, scale, cap,
alibi)` on a `List[float]` is `attend_f16` (`type.bytes.65`) over a half-precision cache laid out the other way: in block `j`
number `i` of the key of position `16 * j + t` is the half at `ks[j][kb + i * step + 2 * t..]` (each feature's 16 keys
together, `step` bytes from one feature to the next) and number `i` of its value the half at `vs[j][vb + t * vstep + 2 * i..]`
(each position's value together). Each number is widened exactly, so the results are the bits `attend_f16` gives over the
same numbers in its layout, on every target. Every key block a row reaches must hold all 16 positions of every feature
(`kb + (hd - 1) * step + 32` bytes), and the keys of positions no row reaches are not used, whatever they hold; the value
rows the rows reach must be inside their blocks; `vstep` must not be negative. Otherwise the traps are `attend_f16`'s.
*(ADR 1652)*

```ail rules=type.bytes.99
fn main()
    # Two positions, `hd` 2: feature 0's keys then feature 1's (16 halves each), values position by position.
    mut kb := List[u8]()
    for i in 0..2
        for t in 0..16
            kb.push_f16_le(if t == i then 1.0 else 0.0)
    mut vb := List[u8]()
    for x in [2.0, 2.0, 4.0, 4.0]
        vb.push_f16_le(x)
    mut out := List[float]()
    # One row against two positions with equal scores: the mean of the two values, 3.0, for both numbers.
    out.attend_f16_t([1.0, 1.0], 0, 1, 2, 2, 1, 0, [bytes.from_list(kb)], 0, 32, [bytes.from_list(vb)], 0, 4, 1.0, 0.0, 0.0)
    print(out)                           # [3.0, 3.0]
```

**type.bytes.77** — *(experimental)* `sc.scores32_f16(q, qb, rep, kc, kb, step, hd, n, scale)` and
`sc.scores32_bf16(q, qb, rep, kc, kb, step, hd, n, scale)` on a `List[float]` take the arguments of `scores_f16` and `scores_bf16` (`type.bytes.38`) and push
the same `rep * n` numbers in the same order, computed in `f32`: the query
numbers and `scale` rounded to `f32`, each key number widened exactly, `dot` with 16 partial sums (number `i` of the first
`16 * (hd / 16)` fused into partial `i % 16`, the partials halved as `dot32`'s, `std.gpu.26`, the other numbers fused in
order), and the number `dot * scale` rounded to `f32`, pushed as a `float`. With finite numbers the results are the same
bits on every target, and a number does not depend on the other heads or keys of the call. The traps are those of
`scores_f16`. `sc.scores32_f32(q, qb, rep, kc, kb, step, hd, n, scale)` is the same with keys of little-endian `f32`
numbers (4 bytes each, so the last key ends at `kb + (n - 1) * step + 4 * hd`). `sc.scores32_f16_lists(qs, qb, rep, kc, kb,
step, hd, n, scale)`, `scores32_bf16_lists` and `scores32_f32_lists` take the heads as a `List[List[float]]`: head `j` is
`qs[qb + j][..hd]`, read where it is (no list of all the heads is made), and the numbers are those of the form above with
the heads end to end; they trap as it does when a head is missing or has fewer than `hd` numbers.
`sc.scores32_f16_singles(q, qb, rep, kc, kb, step, hd, n, scale)`, `scores32_bf16_singles` and `scores32_f32_singles` take
the heads as a `List[f32]` (already singles, read where they are) and push the numbers of the form above. *(ADR 1584,
ADR 1655)*

```ail rules=type.bytes.77
fn main()
    mut kc := List[u8]()
    for x in [1.0, 2.0, 0.5, 0.5]
        kc.push_f16_le(x)
    mut sc := List[float]()
    # One head against two keys of two numbers: 1 * 1 + 1 * 2 and 1 * 0.5 + 1 * 0.5, times 0.5.
    sc.scores32_f16([1.0, 1.0], 0, 1, kc, 0, 4, 2, 2, 0.5)
    print(sc)                            # [1.5, 0.5]
```

**type.bytes.100** — *(experimental)* `out.mm32_panels(q, qb, rep, k, w, wb, n)` on a `mut` `List[float]` pushes `rep * n`
numbers, `[j][r]`: head `j` (number `p` of it at `q[qb + j * k + p]`, rounded to `f32`) times weight row `r`, for `j`
below `rep` and `r` below `n`. The `bytes` (or `List[u8]`) `w` holds the `n` rows of `k` little-endian `f32` numbers
from byte `wb` packed in panels of sixteen rows: number `p` of row `r` is at `wb + 4 * (16 * k * (r / 16) + 16 * p + r %
16)`. Each number is one chain of fused multiply-adds in `f32` in order, `d = fma(h[p], w[r][p], d)` for `p` from 0
up from `d = 0.0`, widened exactly; the results are the same bits on every target, and a number does not depend on the
other heads or rows of the call. `n` need not be a multiple of 16: `w` then holds whole panels (the last panel's rows
past `n` are read, and their numbers are not pushed). `k` outside 1 to 1048576, `n` above 2^27, `rep` below 1,
`rep * n` above 2^27, a negative `qb` or `wb`, a head past the end of `q` or a panel past the end of `w` traps. `pk.mm32_pack(q, qb, rep, k)` on a `mut` `List[f32]` pushes the `rep` heads of `k` numbers from `q[qb]`, rounded to
`f32`, as `rep * k + 8` singles in an order of its own, and `out.mm32_panels_packed(pk, pb, rep, k, w, wb, n)` pushes
the numbers `mm32_panels(q, qb, rep, k, w, wb, n)` would, from the pack that starts at `pk[pb]`: a caller that runs the
same heads against several ranges of rows packs them once. A pack is read only with the `rep` and `k` it was made with
(another pairing gives unspecified numbers, not a trap); the traps are `mm32_panels`', with a pack past the end of `pk`
in place of a head past the end of `q`. *(ADR 1660, ADR 1656)*

```ail rules=type.bytes.100
fn main()
    mut w := List[u8]()
    # Sixteen rows of two numbers, packed: number 0 of every row, then number 1 of every row. Row r is (r, 1).
    for p in 0..2
        for r in 0..16
            w.push_f32_le(if p == 0 then r.to_float() else 1.0)
    mut out := List[float]()
    # One head (2, 0.5) against the sixteen rows: 2 r + 0.5.
    out.mm32_panels([2.0, 0.5], 0, 1, 2, bytes.from_list(w), 0, 16)
    print(out[0..3])                     # [0.5, 2.5, 4.5]
```

**type.bytes.101** — *(experimental)* `out.mm32_panels_at(q, qb, rep, qs, k, w, wb, n)` is `mm32_panels`
(`type.bytes.100`) with head `j` at `q[qb + j * qs]` (number `p` at `q[qb + j * qs + p]`): with `qs` below `k` the heads
overlap, so a 1-D convolution over time-major rows of `c` channels reads each output's `taps * c` inputs in place with
`qs = c`, and a dilated one from one copy of the rows in phase order. The numbers, their order and the traps are those
of `mm32_panels`; `qs` outside 1 to `k`, or a last head `q[qb + (rep - 1) * qs + k - 1]` past the end of `q`, traps.
With `qs == k` it is `mm32_panels`. *(ADR 1660)*

```ail rules=type.bytes.101
fn main()
    mut w := List[u8]()
    # Sixteen rows of two numbers, packed: row 0 is (1, 10), every other row (0, 0).
    for p in 0..2
        for r in 0..16
            w.push_f32_le(if r > 0 then 0.0 else if p == 0 then 1.0 else 10.0)
    mut out := List[float]()
    # Three heads one number apart over 1, 2, 3, 4: (1, 2), (2, 3), (3, 4); one row asked for.
    out.mm32_panels_at([1.0, 2.0, 3.0, 4.0], 0, 3, 1, 2, bytes.from_list(w), 0, 1)
    print(out)                           # [21.0, 32.0, 43.0]
```

**type.bytes.103** — *(experimental)* `out.mm32_conv(q, at, rep, step, k, w, wb, n)` on a `mut` `List[f32]` is
`mm32_panels` (`type.bytes.100`) for heads that stay where they are in the `List[f32]` `q`: head `j` is the numbers
`q[t + j * step..][..k]` for each start `t` of the `List[int]` `at`, one start after another, so a weight row has
`at.len() * k` numbers (`w` and `wb` as there, any `n`). It pushes `rep * n` singles, head by head: the in-order chains of
`type.bytes.100`, bit for bit. An image's 3x3 windows are three starts, one an image row, with `step` the channels and
`k` three pixels; a dilated filter has one start a tap. A `step` below 0 or above 2^27, `at` empty or longer than 2^20, or a
head outside `q` traps, and `k`, `n`, `rep` and the weights trap as in `mm32_panels`. *(ADR 1660)*

```ail rules=type.bytes.103
fn main()
    q := [1.0.to_f32(), 2.0.to_f32(), 3.0.to_f32(), 10.0.to_f32(), 20.0.to_f32(), 30.0.to_f32()]
    # One panel of one row: 1.0 for the number at the first start, 0.5 for the one at the second.
    mut wb := List[u8]()
    for v in [1.0, 0.5]
        for l in 0..16
            wb.push_f32_le(if l == 0 then v else 0.0)
    mut out := List[f32]()
    # Three heads one number apart, each a number of the first row and the one below it.
    out.mm32_conv(q, [0, 3], 3, 1, 1, bytes.from_list(wb), 0, 1)
    print(out)                           # [6.0, 12.0, 18.0]
```

**type.bytes.102** — *(experimental)* `out.attend_full_f32(q, qb, rows, hd, n, ks, kb, step, vs, vb, vstep, scale)` on a
`mut` `List[float]` pushes the attention outputs of `rows` query rows of `hd` numbers (row `r` is
`q[qb + r * hd..][..hd]`, rounded to `f32`) over all of positions `0..n`: `rows * hd` numbers, row `r`'s before row
`r + 1`'s, each an `f32` widened exactly. The cache is `attend_f32`'s (`type.bytes.65`): `ks` and `vs` are `List[bytes]` in
blocks of 16 positions of little-endian `f32` numbers, position `16 * j + t` with its key at
`ks[j][kb + t * step..][..4 * hd]` and its value at `vs[j][vb + t * vstep..][..4 * hd]`. There is no causal limit, window,
soft cap or ALiBi slope. Every operation is one correctly rounded `f32` operation, `scale` first rounded to `f32`;
`fma(a, b, c)` is `a * b + c` rounded once. For each row: the score of position `t` is `s[t] = d * scale`, `d` fused in order
from 0.0 (`d = fma(q[i], k[t][i], d)`); `m` is the largest score; the weights are `e[t] = exp32(s[t] - m)` (`std.gpu.26`);
`l` adds them in order of `t` from 0.0; `o[i]` starts from 0.0 and takes `o[i] = fma(e[t], v[t][i], o[i])` in order of `t`; the
outputs are `o[i] / l`. The order differs from `attend_f32`'s, which rescales block by block, so the last bits can differ
from its results. When every number and score is finite the results are the same bits on every target, however many threads
the caller uses: a row does not depend on the other rows of the call. The kernel computes sixteen rows at a time and lays
out the keys and values once a call, so it is meant for many rows a call. `rows` outside 1 to 2^20, `hd` outside 1 to 65536,
`n` outside 1 to 2^24, a negative offset or stride, a query row past the end of `q`, a missing block, or a key or value row
outside its bytes traps. *(ADR 1683)*

```ail rules=type.bytes.102
fn main()
    mut kb := List[u8]()
    for x in [1.0, 0.0, 0.0, 1.0]
        kb.push_f32_le(x)
    mut vb := List[u8]()
    for x in [2.0, 20.0, 4.0, 40.0]
        vb.push_f32_le(x)
    mut out := List[float]()
    # One row against two positions with equal scores: the mean of the two values.
    out.attend_full_f32([1.0, 1.0], 0, 1, 2, 2, [bytes.from_list(kb)], 0, 8, [bytes.from_list(vb)], 0, 8, 1.0)
    print(out)                           # [3.0, 30.0]
```

**type.bytes.57** — *(experimental)* An 8-bit key and value cache in Q8_0 blocks (34 bytes: a little-endian half-precision
scale `d`, then 32 `i8` weights, the block of `type.bytes.25`). `out.push_q8_0(xs)` on a `mut` `List[u8]` appends one block
for each 32 numbers of the `List[float]` `xs`, in order. For a block, `h` is each number rounded to half precision
(`type.bytes.21`), `a` the largest `|h|`, `d` the half-precision number nearest `a / 127.0` (ties to even), and each weight
`round(h / d)`, halves away from zero, at most 127 in magnitude; a `d` of zero gives weights of 0. These are exact functions
of the halves, so every target, and a GPU writer given the same halves, writes the same bytes. A length that is not a
multiple of 32 (or above 2^27), or a number that is NaN or an infinity in half precision, traps. The scores of a query
against such keys are `scores_q8_0` (`type.bytes.60`). `out.mix_q8_0(wt, t0, wstride, rep, vc, vb, step, n)` on a
`List[float]` of `rep` heads of `hd = out.len() / rep` numbers (a multiple of 32) adds the value rows: row `t` (below `n`)
is `hd / 32` blocks from byte `vb + t * step` of `vc`; for head `j`, feature `i` and `t` from 0 to `n - 1` in order, with
`w = wt[t0 + j * wstride + t]` and `d`, `q` the scale and weight of feature `i` in row `t`,
`out[j * hd + i] = out[j * hd + i] + (w * d) * q`, every product and sum rounded on its own, so the results are the same on
every target and a query's results do not depend on the other queries of a call. `rep` outside 1 to 1024, `n` outside 0 to
2^27, a negative offset or stride, or a weight or value row outside its list or bytes traps. *(ADR 1470)*

```ail rules=type.bytes.57
fn main()
    mut vs := List[u8]()
    mut v := [0.0 for _i in 0..32]
    v[0] = 127.0
    v[1] = -1.0
    v[2] = 0.5                           # 0.5 / 1.0 is a tie: away from zero, 1
    vs.push_q8_0(v)
    vc := bytes.from_list(vs)
    print(vc.len())                      # 34
    print([vc.f16_le(0), vc.i8(2).to_float(), vc.i8(3).to_float(), vc.i8(4).to_float()])   # [1.0, 127.0, -1.0, 1.0]
    mut out := [0.0 for _i in 0..32]
    out.mix_q8_0([0.5], 0, 0, 1, vc, 0, 34, 1)
    print(out[0..3])                     # [63.5, -0.5, 0.5]
```

**type.bytes.45** — `xs.copy_forward(from, to, n)` on a `mut` `List[u8]` copies `n` bytes inside the list, one at a
time from the first: for `i` from 0 to `n - 1`, `xs[to + i] = xs[from + i]`. When the source starts below the destination
and the ranges overlap, the copy repeats the first `to - from` bytes of the source (the match copy of an LZ decoder:
distance 1 repeats one byte). It traps, before any byte changes, when `from`, `to` or `n` is negative or either range
ends past `xs.len()`. *(ADR 1381)*

```ail rules=type.bytes.45
fn main()
    mut xs := [97.to_u8(), 98.to_u8(), 0.to_u8(), 0.to_u8(), 0.to_u8(), 0.to_u8()]
    xs.copy_forward(0, 2, 4)
    print(bytes.from_list(xs).text())    # ababab
```

**type.bytes.46** — `xs.common_prefix(a, b, limit)` on a `List[u8]` is the number of bytes from `a` and from `b` that are
equal before the first pair that differs, at most `limit`: the largest `n <= limit` with `xs[a + i] == xs[b + i]` for every
`i` below `n` (the match length of an LZ match finder). The ranges may overlap. It traps when `a`, `b` or `limit` is negative
or either `limit`-byte range ends past `xs.len()`. *(ADR 1382)*

```ail rules=type.bytes.46,type.bytes.15
fn main()
    xs := [1.to_u8(), 2.to_u8(), 3.to_u8(), 9.to_u8(), 1.to_u8(), 2.to_u8(), 3.to_u8(), 4.to_u8()]
    print(xs.common_prefix(0, 4, 4))    # 3
    print(xs.u32_le(0))                 # 151190017
```

**type.bytes.49** — *(experimental)* `sx.pack_planes(x, group)` and `sx.pack_i8(x, group)` on a `List[float]` pack the activations
`x` for the block product and return the digits as `bytes`; `group` is an even number from 2 to 65536 that divides `x.len()`
(at most 2^27 numbers; otherwise it traps). `sx` is cleared and filled, and keeps its room. For each group, in order, the sum
`sa` of the magnitudes (added in order) and the scale `s`. `pack_planes`: `s = sa / lim` with `lim = 33554431 / 15 - group / 2`
(1.0 when `sa` is 0); `xi = (x * (1.0 / s)).round()` (`type.num.9`) is written as the digits `d0 + 256 * d1 + 65536 * d2`, each
from -128 to 127, as in `std.gpu.17`; the result is the three planes of `d0`, `d1` and `d2` bytes, `x.len()` each, one after
the other, a group's even inputs before its odd ones, so `result.block_i8(x.len())` is the `xt` of
`type.bytes.24` for three tokens; `sx` holds the `x.len() / group` scales. `pack_i8`: `s` is the largest magnitude over 127.0
(1.0 when it is 0), `xi` is as above (from -127 to 127), the result is the `xi` as `i8` bytes in the same order, and `sx` holds
the scales followed by the `x.len() / group` corrections `7.5 * (sum - s * k)`, `sum` the group's inputs added in order and
`k` the group's `xi` added. A NaN or an `xi` out of range traps as `to_int` does. The results are those of the loops the
rule describes written out, on every target. *(ADR 1411)*

```ail rules=type.bytes.49
fn main()
    mut sx := List[float]()
    xs := [1.0, -2.0, 4.0, 0.0]
    d := sx.pack_i8(xs, 4)
    print(d.len())
    print(sx.len())
    print(d.i8(0))                      # 32: x[0] over the scale 4 / 127
```

**type.bytes.58** — *(experimental)* `sx.pack_i8_rows(x, group, mid)` on a `List[float]` is `pack_i8` (`type.bytes.49`) for
the GGUF rows calls (`type.bytes.33`, `type.bytes.54`). It has the same scales, digits and traps, but the digits in the inputs' own
order (as `rows_q4_0`, `rows_q8_0`, `rows_q4_k` and `rows_q6_k` read a plane) and the corrections `mid * (sum - s * k)`
(`mid` the middle of the weights' range: -0.5 for Q4_0, Q4_K and Q6_K, 0.0 for Q8_0). `sx` holds the `x.len() / group`
scales followed by as many corrections: for one token and `group` the inputs of one `sx` number of those calls, the two halves
are its `sx` and `cx`, and `result.block_i8(x.len())` its `xt`. The results are those of the loops written out, on
every target. *(ADR 1484)*

```ail rules=type.bytes.58
fn main()
    mut sx := List[float]()
    d := sx.pack_i8_rows([1.0, -2.0, 4.0, 0.0], 4, -0.5)
    print(d.i8(1))                      # -64: x[1], in its own place
    print(sx.len())                     # 2: one scale, one correction
```

**type.bytes.59** — *(experimental)* `sx.pack_i8_rows_block(x, group, mid, tokens)` on a `List[float]` packs a prefill block:
`x` is `tokens` tokens (1 to 16) one after the other, `x.len() / tokens` inputs each (a multiple of 4 and of `group`), each
packed as `type.bytes.58` packs one. The result is their planes in the lanes of `block_i8` (`type.bytes.24`), the `xt` of
`type.bytes.33` and `type.bytes.54` for `tokens` tokens; `sx` holds the scales at `group_index * tokens + token`, then the
corrections at the same places, the `sx` and `cx` of those rules. Other shapes trap.
`sx.pack_i8_rows_block_of(xs, t0, group, mid, tokens)` on a `List[List[float]]` `xs` is `pack_i8_rows_block` of the rows
`xs[t0..t0 + tokens]` joined, read where they are; rows outside `xs` or of different lengths trap. *(ADR 1484)*

```ail rules=type.bytes.59
fn main()
    mut sx := List[float]()
    d := sx.pack_i8_rows_block([1.0, 2.0, 3.0, 4.0, -4.0, 0.0, 2.0, 1.0], 4, -0.5, 2)
    print(d.len())                      # 16: four lanes of 4 columns
    print(d.i8(4))                      # -127: token 1's first input, in lane 1
    print(sx.len())                     # 4: two scales, two corrections
    xs := [[1.0, 2.0, 3.0, 4.0], [-4.0, 0.0, 2.0, 1.0]]
    print(sx.pack_i8_rows_block_of(xs, 0, 4, -0.5, 2).i8(4))  # -127: the same block
```

**type.bytes.60** — *(experimental)* `sc.scores_q8_0(q, qb, rep, kc, kb, step, hd, n, scale)` on a `List[float]` is
`scores_f16` (`type.bytes.38`) for keys in Q8_0 blocks (`type.bytes.57`). It pushes `rep * n` numbers, the `n` of query
head `j` (`q[qb + j * hd..][..hd]`) before those of head `j + 1`, key `t` being the `hd / 32` blocks from byte
`kb + t * step` of `kc`; each block of 32 query numbers is rounded to `i8`: `s` is 1 when its largest magnitude `a` is 0,
else `a / 127.0`, and each byte `round(x / s)`, halves away from zero, at most 127 in magnitude. Number `t` of head `j` is
`acc * scale`, where `acc` starts at 0.0 and adds `d * (s * v)` for each block in order, `d` the key block's
half-precision scale and `v` the exact sum of the 32 products of query and key bytes; every product and sum is rounded on its
own, so the results are the same on every target. `hd` that is not a multiple of 32 from 32 to 4096, `rep` outside 1 to
1024, more than 2^27 numbers, a negative offset or stride, a query or key outside its list or bytes, or a query number
that is not finite traps. *(ADR 1470)*

```ail rules=type.bytes.60
fn main()
    mut kc := List[u8]()
    mut k := [0.0 for _i in 0..32]
    k[0] = 127.0                         # d = 1.0, weight 127
    kc.push_q8_0(k)
    mut q := [0.0 for _i in 0..64]
    q[0] = 127.0                         # head 0: s = 1.0, byte 127
    q[32] = -127.0                       # head 1: byte -127
    mut sc := List[float]()
    sc.scores_q8_0(q, 0, 2, bytes.from_list(kc), 0, 34, 32, 1, 0.5)
    print(sc)                            # [8064.5, -8064.5]: 127 * 127 * 0.5
```

**type.bytes.61** — *(experimental)* `ys.rows_q5_0(w, xt, sx, cx, nb, r0, r1)`, `ys.rows_mxfp4`, `out.sums_q5_0(w, x)` and
`out.sums_mxfp4` are `rows_q4_0` (`type.bytes.33`) and `sums_q4_0` (`type.bytes.25`) for the Q5_0 and MXFP4 blocks of
mixture-of-experts GGUF files. Both have 32 weights a block against 32 bytes of `x`. A **Q5_0** block is 22 bytes: a half-precision `d`, the 32 fifth bits `qh` (a little-endian `u32`), then
16 bytes of nibbles laid out as Q4_0's; weight `j` is `q - 16`, `q` its nibble plus 16 where bit `j` of `qh` is set. An
**MXFP4** block (GGUF type 39) is 17 bytes: an exponent byte `e`, then 16 bytes of nibbles laid out as Q4_0's; weight `j` is
`kvalues[nibble]` with `kvalues = [0, 1, 2, 3, 4, 6, 8, 12, 0, -1, -2, -3, -4, -6, -8, -12]`, and the block's scale is
`2^(e - 128)` in place of `d`. A block's sum is `sum(weight * x)`, exact on every target, and the rows add their terms
in order as `type.bytes.33` does, unfused. The lanes, `sx`, `cx`, the
shapes and the traps are those of `type.bytes.33` and `type.bytes.25`.
`ys.rows_q4_1(w, xt, sx, cx, nb, r0, r1)` and `ys.rows_q5_1` take the offset blocks: a **Q4_1** block is 20 bytes, a
half-precision `d`, a half-precision `m`, then 16 bytes of nibbles laid out as Q4_0's, and weight `j` is `d * q + m` with
`q` its nibble; a **Q5_1** block is 24 bytes, `d`, `m`, `qh` (a little-endian `u32`), then the nibbles, and `q` is the
nibble plus 16 where bit `j` of `qh` is set. `xt` holds `k` tokens of one plane of `block_i8(32 * nb)` in 1, 4, 8 or 16
lanes (`k` at most the lanes and 16), and `sx` and `cx` are `nb * k` numbers each, token `j` of block `b` at `b * k + j`:
`sx` the activation scale and `cx` the block's sum of the token's inputs before rounding. With `h = 0.5 * d`, `c = 7.5 * d + m`
(Q5_1: `15.5 * d + m`) and `v` the exact `sum((2 * q - 15) * x)` (Q5_1: `2 * q - 31`), each row and token adds
`acc = acc + (h * (sx * v) + c * cx)` over the blocks in order from 0.0, every multiply and add rounded on its own; the
rows land as `type.bytes.33`'s. Anything else traps with `type.bytes.61`. *(ADR 1500)*

```ail rules=type.bytes.61
fn main()
    mut q5 := List[u8]()
    q5.push_f16_le(0.5)
    for k in 0..20
        q5.push_u8(if k < 4 then 0xff else 0x11)
    mut mx := List[u8]()
    mx.push_u8(129)
    for _k in 0..16
        mx.push_u8(0x22)
    x := bytes.from_list([(3).to_u8() for _k in 0..32])
    mut sums := List[int]()
    sums.sums_q5_0(bytes.from_list(q5), x)
    print(sums)                          # every q is 17: 32 * (17 - 16) * 3 = [96]
    sums.sums_mxfp4(bytes.from_list(mx), x)
    print(sums)                          # every nibble 2: 32 * 2 * 3 = [192]
    mut ys := List[float]()
    ys.rows_q5_0(bytes.from_list(q5), x.block_i8(32), [1.0], [0.0], 1, 0, 1)
    ys.rows_mxfp4(bytes.from_list(mx), x.block_i8(32), [1.0], [0.0], 1, 0, 1)
    print(ys)                            # 0.5 * 96 and 2^(129 - 128) * 192: [48.0, 384.0]
    mut q4 := List[u8]()
    q4.push_f16_le(2.0)
    q4.push_f16_le(-1.0)
    for _k in 0..16
        q4.push_u8(0x88)
    mut ys1 := List[float]()
    ys1.rows_q4_1(bytes.from_list(q4), x.block_i8(32), [1.0], [96.0], 1, 0, 1)
    print(ys1)                           # every weight 2 * 8 - 1 = 15: v = 32 * 1 * 3, 1.0 * 96 + 14.0 * 96 = [1440.0]
```

**type.bytes.69** — *(experimental)* `ys.rows_iq4_nl(w, xt, sx, cx, nb, r0, r1)`, `ys.rows_iq4_xs`, `out.sums_iq4_nl(w, x)`
and `out.sums_iq4_xs` are `rows_q4_0` (`type.bytes.33`) and `sums_q4_0` (`type.bytes.25`) for the IQ4_NL and IQ4_XS blocks
of GGUF files. Both have 32 weights a block against 32 bytes of `x`; weight `j` of a block is `kvalues[nibble]` with
`kvalues = [-127, -104, -83, -65, -49, -35, -22, -10, 1, 13, 25, 38, 53, 69, 89, 113]`, its nibbles 16 bytes laid out as
Q4_0's. An **IQ4_NL** block is 18 bytes: a half-precision `d`, then the nibbles; its scale is `d`. An **IQ4_XS**
super-block is 136 bytes holding eight blocks: a half-precision `d`, `scales_h` (a little-endian `u16`), `scales_l` (4
bytes), then the nibbles of its eight blocks in order. Block `i`'s 6-bit scale `ls` has nibble `i % 2` of byte `i / 2` of
`scales_l` as its low four bits and bits `2i` and `2i + 1` of `scales_h` as its high two; its scale is `d * (ls - 32)`.
A row of `nb` IQ4_XS blocks is `17 * nb` bytes and `nb` is a multiple of 8, else the call traps. A block's sum is
`sum(weight * x)`, exact on every target, and the rows add their terms in order as `type.bytes.33` does, unfused. The
lanes, `sx`, `cx`, the shapes and the traps are those of `type.bytes.33` and `type.bytes.25`.
`ys.rows_iq4_xs_k(w, xt, sx, cx, nb, r0, r1)` takes rows of `nb` IQ4_XS super-blocks (`136 * nb` bytes a row) against
activations with one scale a super-block, as `rows_q4_k` takes them: one lane a token (1, 4, 8 or 16 lanes of `256 * nb`
bytes), `sx` one number a super-block and token, `cx` empty. Each row and token adds `acc = acc + sx * (d * sumi)` over
the super-blocks in order from 0.0, `d` the super-block's half and `sumi` the exact integer sum over its eight blocks of
`(ls - 32) * sum(weight * x)`; the shapes and traps are those of `rows_q4_k`. More than 16 tokens (up to 2^20) come in
runs of 16 as `rows_q4_k` takes them (`type.bytes.33`), each float the one its token gives alone. *(ADR 1569, ADR 1680)*

```ail rules=type.bytes.69
fn main()
    mut nl := List[u8]()
    nl.push_f16_le(0.5)
    for _k in 0..16
        nl.push_u8(0x98)
    mut xs := List[u8]()
    xs.push_f16_le(0.25)
    for k in 0..134
        xs.push_u8(if k < 2 then 0xaa elif k < 6 then 0x11 else 0x98)
    x := bytes.from_list([(3).to_u8() for _k in 0..256])
    mut sums := List[int]()
    sums.sums_iq4_nl(bytes.from_list(nl), x[..32])
    print(sums)                          # weights 1 and 13: 16 * 1 * 3 + 16 * 13 * 3 = [672]
    sums.sums_iq4_xs(bytes.from_list(xs), x)
    print(sums.len())                    # eight blocks of 672
    mut ys := List[float]()
    ys.rows_iq4_nl(bytes.from_list(nl), x[..32].block_i8(32), [1.0], [0.0], 1, 0, 1)
    ys.rows_iq4_xs(bytes.from_list(xs), x.block_i8(256), [1.0 for _h in 0..8], [0.0 for _h in 0..8], 8, 0, 1)
    ys.rows_iq4_xs_k(bytes.from_list(xs), x.block_i8(256), [1.0], [], 1, 0, 1)
    print(ys)                            # 0.5 * 672, then 8 * 0.25 * (33 - 32) * 672 twice: [336.0, 1344.0, 1344.0]
```

**type.bytes.75** — *(experimental)* `ys.rows_tq2_0(w, xt, sx, cx, nb, r0, r1)` and `out.sums_tq2_0(w, x)` are
`rows_q4_0` (`type.bytes.33`) and `sums_q4_0` (`type.bytes.25`) for the TQ2_0 blocks of GGUF files, with blocks of 256
weights against 256 bytes of `x`. A block is 66 bytes: 64 bytes of 2-bit codes `q`, then a half-precision `d`, its scale.
Weight `128 h + 32 l + k` (`h` 0 or 1, `l` 0 to 3, `k` 0 to 31) is `q - 1`, `q` bits `2 l` and `2 l + 1` of byte
`32 h + k`. A block's sum is `sum(weight * x)`, exact on every target, and the rows add their terms in order as
`type.bytes.33` does, unfused. The lanes, `sx`, `cx`, the shapes and the traps are those of `type.bytes.33` and
`type.bytes.25`, with 256 columns a block. *(ADR 1575)*

```ail rules=type.bytes.75
fn main()
    mut w := List[u8]()
    for _k in 0..64
        w.push_u8(0x96)                  # codes 2, 1, 1, 2 (bits 0, 2, 4, 6): weights 1, 0, 0, 1
    w.push_f16_le(0.5)
    x := bytes.from_list([(3).to_u8() for _k in 0..256])
    mut sums := List[int]()
    sums.sums_tq2_0(bytes.from_list(w), x)
    print(sums)                          # 128 weights of 1: [384]
    mut ys := List[float]()
    ys.rows_tq2_0(bytes.from_list(w), x.block_i8(256), [1.0], [0.0], 1, 0, 1)
    print(ys)                            # 0.5 * 384: [192.0]
```

**type.bytes.73** — *(experimental)*
`ys.rows_iq2_xxs`, `rows_iq2_xs` and `rows_iq2_s` push
GGUF IQ2 rows' products, read in place. `ys.rows_iq2_xxs(w, xt, sx, cx, nb, r0, r1)`, `ys.rows_iq2_xs` and
`ys.rows_iq2_s` on a `List[float]` push one float for each GGUF IQ2_XXS, IQ2_XS or IQ2_S row `r0..r1` of `w` (`nb` super-blocks of 256
weights a row: 66, 74 and 82 bytes, ggml's `block_iq2_xxs`, `block_iq2_xs` and `block_iq2_s`) against 8-bit activations.
Each super-block is a half-precision `d`, then for each block of 32 weights four groups of 8, each an index into the
format's codebook (llama.cpp's `iq2xxs_grid`, `iq2xs_grid`, `iq2s_grid`: entries of eight sizes 8, 25 or 43) with eight
sign bits (IQ2_XXS and IQ2_XS: seven, the eighth their parity), and a 4-bit scale `s` a block (IQ2_XXS) or a half block.
Weight `j` is `d / 8 * (2s + 1) * size * sign`, as ggml's `dequantize_row_iq2_*`. `v` is the exact integer
`sum((2s + 1) * size * sign * x)` of a super-block (three planes: `s0 + 256 * s1 + 65536 * s2`), and each row adds its
super-blocks in order as `acc = acc + sx * (d * 0.125 * v)`, every multiply and add rounded on its own, so the bits are
the same on every target. `xt` is one token's plane (`block_i8(256 * nb)`) or its three digit planes as they are
(`3 * 256 * nb` bytes), or 2 to 16 tokens of one plane in the lanes of `block_i8` (`type.bytes.24`), or more tokens
in runs of 16, one after the other, each run `block_i8(256 * nb)` of its own tokens (the last run's lanes those of its
count: 1, 4, 8 or 16); `sx` holds one number
a super-block and token at `block * k + token` (`k = sx.len() / nb`), and `(r1 - r0) * k` floats are pushed, element
`row * k + token`, each the float that token alone gives. `cx` must be empty. Another shape, more than 2^20 tokens, rows
outside `w` or more than 2^27 floats trap. *(ADR 1573, ADR 1680)*

```ail rules=type.bytes.73
fn main()
    mut blk := List[u8]()
    blk.push_f16_le(1.0)
    for ib in 0..8
        blk.push_u32_le(0)
        blk.push_u32_le(ib << 28)
    xt := bytes.from_list([(2).to_u8() for _k in 0..256]).block_i8(256)
    mut ys := List[float]()
    # d = 1.0, indices 0 (entry 0: eight 8s), no signs, block `ib`'s scale `ib`: weights 2 * ib + 1.
    ys.rows_iq2_xxs(bytes.from_list(blk), xt, [0.5], [], 1, 0, 1)
    print(ys)                            # 0.5 * (1 + 3 + ... + 15) * 32 * 2: [2048.0]
```

**type.bytes.74** — *(experimental)*
`ys.rows_iq3_xxs`, `rows_iq3_s`, `rows_iq1_s` and
`rows_iq1_m` are `rows_iq2_*` (`type.bytes.73`)
for IQ3 and IQ1 rows. They take GGUF IQ3_XXS, IQ3_S, IQ1_S and IQ1_M rows (98, 110, 50, 56 bytes a super-block of 256,
ggml's `block_iq3_xxs`, `block_iq3_s`, `block_iq1_s`, `block_iq1_m`) with the arguments `(w, xt, sx, cx, nb, r0, r1)`.
Weight `j` is
`d * f * (2s + 1) * q`, as ggml's `dequantize_row_*`: for IQ3, `q` a size from the format's codebook (llama.cpp's
`iq3xxs_grid`, `iq3s_grid`) with its sign bit (IQ3_XXS: seven a group of 8, the eighth their parity) and `f` 1/4 (IQ3_XXS)
or 1 (IQ3_S); for IQ1, `q = 8 * g + delta` with `g` -1, 0 or 1 from `iq1s_grid`, `delta` ±1 for each block of 32 (IQ1_S)
or group of 8 (IQ1_M), and `f` 1/8. `s` is a 3- or 4-bit scale a block of 32, or a half block (IQ1_M); IQ1_M's `d` is
the half made of the top 4 bits of its four scale words. `v` is the exact integer `sum((2s + 1) * q * x)` of a
super-block, and each row adds its super-blocks in order as `acc = acc + sx * (d * f * v)`, every multiply and add
rounded on its own, so the bits are the same on every target. Shapes and traps are `type.bytes.73`'s. *(ADR 1574)*

```ail rules=type.bytes.74
fn main()
    mut blk := List[u8]()
    blk.push_f16_le(1.0)
    for _k in 0..32
        blk.push_u8(0)
    for _ib in 0..8
        blk.push_u16_le(1 << 12)
    xt := bytes.from_list([(2).to_u8() for _k in 0..256]).block_i8(256)
    mut ys := List[float]()
    # IQ1_S, d = 1: entry 0 (eight -1s), s = 1, delta +1 in every block, so every `q` is -7.
    ys.rows_iq1_s(bytes.from_list(blk), xt, [0.5], [], 1, 0, 1)
    print(ys)                            # 0.5 * (1.0 / 8 * 3 * -7 * 2 * 256): [-672.0]
```

## Characters

**type.char.1** — `char` is a Unicode scalar value (`type.str.1`). It
implements `Eq`, `Ord` (by code point), `Hash` and `ToStr`. Its text form at
the top level is the character itself. Inside another value it is a character
literal in single quotes, escaped as in `trait.auto.2`. *(ADR 0134)*

**type.char.2** — A `char` has these predicates and mappings. *(ADR 0134)*
- `is_digit()` is true for ASCII `0` to `9` only, so it implies that
  `to_digit(10)` is some value.
- `is_alpha()` is true for the Unicode `Alphabetic` property, and `is_alnum()`
  for `is_alpha()` or `is_digit()`.
- `is_space()` is true for the Unicode `White_Space` property.
- `is_upper()` and `is_lower()` test the Unicode `Uppercase` and `Lowercase`
  properties.
- `to_upper()` and `to_lower()` apply the single-character mapping. A
  character whose mapping is several characters (such as `ß`) is unchanged.

The Unicode version is the implementation's (the native runtime's tables are
generated by `tools/native/gen_unicode.ail`).

**type.char.3** — `c.to_digit(radix)` returns an `int?`. The characters `0`
to `9`, `a` to `z` and `A` to `Z` are worth 0 to 35. The result is `none` if
`c` isn't one of those or its value is `>= radix`. A `radix` outside `2..36`
traps. *(ADR 0134)*

**type.char.4** — `c.code()` returns the scalar value of `c` as an `int`.
`char.from_code(n)` returns a `char?`: `none` for surrogates and values
outside the scalar range. The diagnostics for `ord(c)`, `chr(n)` and
`c.to_int()` suggest `c.code()`, `char.from_code(n)` and "`c.code()` or
`c.to_digit(10)`". *(ADR 0134)*

```ail fragment
c := 'f'
print(c.is_alpha())     # true
print(c.to_digit(16))   # 15
print(c.to_digit(10))   # none
print(c.code())         # 102
print(char.from_code(0x41)) # 'A'
```

## Collections

**type.coll.1** — The standard library provides `List[T]`, `Map[K, V]` and
`Set[T]`, all with value semantics (`own.val.1`). *(ADR 0090)*

**type.coll.2** — `[a, b, ...]` is a list literal. `{k: v, ...}` is a map
literal. `{a, b, ...}` is a set literal. *(ADR 0090)*

```ail fragment
ports := {"http": 80, "https": 443}
primes := [2, 3, 5, 7]
```

**type.coll.3** — The empty literals `[]` and `{}` require a known expected
type, except when they declare a local (`type.coll.13`). Otherwise they are a
compile-time error, whose help suggests the constructors of `type.coll.8`.
*(ADR 0090, ADR 0131, ADR 0143)*

**type.coll.4** — `xs[i]` traps if `i` is out of bounds. `xs[a..b]` yields
the sub-list from `a` up to but excluding `b`, as a value; `xs[a..=b]` also
includes element `b` (it is `xs[a..b + 1]`). A slice traps unless
`0 <= a <= b <= xs.len()`: bounds are never clamped, unlike Python. A negative
integer literal as an index or a bound is a compile-time error, whose help
suggests `xs[xs.len() - 1]` or `xs.last()`. *(ADR 0090, ADR 0136)*

**type.coll.5** — `xs.len()` returns the number of elements of a list as an
`int`. *(ADR 0116)*

**type.coll.6** — `xs.push(v)` appends `v` to a list. Its receiver is
`mut self` (`trait.method.3`). *(ADR 0116)*

**type.coll.7** — `xs.swap(i, j)` exchanges the elements at indexes `i` and
`j`, and does nothing when `i == j`. It traps if either index is out of
bounds. Its receiver is `mut self`. *(ADR 0119)*

**type.coll.8** — `List[T]()`, `Map[K, V]()` and `Set[T]()` give an empty
collection anywhere, with no expected type needed. `{}` where the expected
type is a `Map` or `Set` is the empty map or set; with no expected type it is
the error of `type.coll.3`. *(ADR 0131)*

```ail fragment
seen := Set[int]()
counts := Map[str, int]()
names := List[str]()
```

**type.coll.9** — A list has these methods. *(ADR 0136)*
- `xs.pop()` returns a `T?`: it removes and returns the last element, or is
  `none` if the list is empty. Its receiver is `mut self`.
- `xs.last()` returns the last element as a `T?`, or `none` if empty.
- `xs.contains(x)` returns a `bool`. `T` MUST be `Eq`.
- `xs.index_of(x)` returns the index of the first element equal to `x` as an
  `int?`, or `none` if absent. `T` MUST be `Eq`. (`xs.index_of(x) == -1` is an
  error: `expr.cmp.3`.)
- `xs.join(sep)` returns a `str`. `T` may be any type: each element
  contributes its text form, with `str` and `char` elements unquoted at the
  top level and nested values in their quoted forms (`trait.auto.2`).

```ail fragment
xs := ["a", "b"]
print(xs.join(", "))    # a, b
print([1, 2, 3].join("")) # 123
print(xs.index_of("b")) # 1
```

**type.coll.14** — A list has these further methods. *(ADR 0214)*
- `xs.insert(i, x)` puts `x` at index `i`, moving later elements up. `i` MAY
  equal `xs.len()` (append). Receiver `mut self`.
- `xs.remove_at(i)` removes and returns the element at `i` as a `T`.
  Receiver `mut self`.
- `xs.extend(ys)` appends the elements of the `List[T]` `ys`. Receiver
  `mut self`.
- `xs.clear()` removes every element and `xs.reverse()` reverses in place.
  Receivers are `mut self`. `clear` keeps the list's storage, so a list
  emptied and filled again does not allocate while it stays within its
  capacity.
- `xs.reserve(n)` makes room for `n` more elements, so the next `n` pushes do
  not grow the list. It changes neither the elements nor the length; an `n`
  of 0 or less does nothing, and the room made for one call is limited (an
  implementation MAY make less than `n` for a very large `n`; a push still
  grows the list). Receiver `mut self`.
- `xs.first()` returns the first element as a `T?`, or `none` if empty.

`insert` traps unless `0 <= i <= xs.len()` and `remove_at` traps unless
`0 <= i < xs.len()`, both under rule `type.coll.4`. Slicing is `xs[a..b]`
(`type.coll.4`) or the method `xs.slice(a, b)` (`type.coll.33`).

```ail fragment
mut xs := [1, 2, 3]
xs.insert(1, 9)       # [1, 9, 2, 3]
n := xs.remove_at(0)  # 1
xs.extend([4, 5])     # [9, 2, 3, 4, 5]
```

**type.coll.10** — Open-ended slices `xs[a..]`, `xs[..b]` and `xs[..=b]` follow
the bounds rule of `type.coll.4`. Open ranges exist only inside `[]`;
`xs[..]` is a compile-time error (write `xs`). *(ADR 0136)*

**type.coll.11** — `xs.sorted()` returns a new `List[T]` and `xs.sort()`
(`mut self`) sorts in place. `T` MUST be `Ord`, both are stable, and both use
`cmp` (so `float` follows `type.num.11`). `xs.min()` and `xs.max()` return a
`T?`: the first least (greatest) element, or `none` if the list is empty. An
inherent method takes precedence over a method of the same name from `Ord`
(`trait.res.2`), so `xs.min()` isn't `Ord`'s `min(other)`. A binding of
`xs.sort()`'s result gets a help suggesting `sorted()`. Each also takes a key
function, `by: |x| key` (`expr.key.1`); `s.sorted(by: ...)` works on a set.
*(ADR 0136, ADR 0137, ADR 0250)*

**type.coll.15** — `xs.take(n)` returns a new list of the first `n`
elements, or all of them when the list is shorter. A negative `n` traps.
*(ADR 0250)*

**type.coll.17** — `xs.chunks(n)` returns the list's elements as lists of `n`
(the last may be shorter); `xs.windows(n)` returns every run of `n`
neighbouring elements (none when the list is shorter than `n`). Both give a
`List[List[T]]`, and trap when `n < 1`. *(ADR 0629)*

**type.coll.18** — `xs.counts()` returns a `Map[T, int]` of how many times each
element occurs, keys in order of first appearance. `T` must be hashable.
*(ADR 0629)*

```ail rules=type.coll.17,type.coll.18
fn main()
    xs := [1, 2, 3, 4, 5]
    print(xs.chunks(2))                      # [[1, 2], [3, 4], [5]]
    print(xs.windows(3))                     # [[1, 2, 3], [2, 3, 4], [3, 4, 5]]
    print("a b a".split(" ").counts())       # {"a": 2, "b": 1}
```

**type.coll.19** — `xs.flatten()` on a `List[List[T]]` returns one `List[T]`
with the inner lists' elements in order. *(ADR 0629)*

```ail rules=type.coll.19
fn main()
    print([[1, 2], [], [3]].flatten())      # [1, 2, 3]
```

**type.coll.12** — `xs.sum()` exists only for `List[int]`, returning an `int`,
and `List[float]`, returning a `float`. It is a built-in special case that user
code can't declare (ADR 0128 is unchanged for user code). An empty list
gives `0` or `0.0`. For `int` it adds left to right from `0`, and an overflow
of any partial sum traps. For `float` the sum `S(xs)` is a fixed tree that
depends only on the length: if it has at most 32 elements, four partial sums
`p0`–`p3`, where `pk` adds the elements whose index is `k` modulo 4 left to
right from `0.0`, and `S = (p0 + p1) + (p2 + p3)`; otherwise
`S(xs[..m]) + S(xs[m..])` with `m = 32 × ⌈len / 64⌉`. Vector and parallel
implementations compute the same tree (`conc.par.1`). *(ADR 0136,
ADR 0239)*

**type.coll.13** — A local declared with `:=` from `[]` or `{}` with no
expected type takes its type from the first statement that determines it:
`x.push(e)` (a `List`), `x.add(e)` (a `Set`), `x[k] = v` or `x[k] op= v`
with a number `v` (a `Map`, ADR 0251, ADR 0280), `x.push(k, e)` (a
`Map[K, List[E]]`, ADR 0341), `x.get_or(k, d)` (a `Map[K, D]`, ADR 1133),
`x = e`,
passing `x` where a parameter's type is known, returning `x`, or using it as
a field's value. A store `x[k] = v` whose value reads `x` itself
(`(x.get(k) else d) + n`, `x.get_or(k, d) + n`, `if x.contains(k) then x[k] + n else n`)
types `x` as `Map[K, V]`, with `V` the value's type once it is known; a
value whose type stays unknown leaves `x` untyped, and the store is this
error. `x.contains(k)` before the first store
is only a test and does not decide the type; the store does. Any other use
before then, or none at all, is a compile-time error whose help suggests
`List[T]()`, `Map[K, V]()` or `Set[T]()`; for a `{}` whose first store has a
known key and value type, the fix declares it `Map[K, V]()`. The same fix applies
when the first use only reads the local (`x.len()`, `x.is_empty()`, `x.contains(e)`,
`m.get(k) else d`) and a later `x.push(e)`, `x.add(e)`, `m.push(k, e)` or the
key and default of that `get` give every type: the literal becomes `List[T]()`,
`Set[T]()` or `Map[K, V]()`. If a type stays unknown, only the error remains.
A first use `x.extend(ys)` or `x.insert(i, e)` on a `[]` is this error too, and
its fix declares the local `List[T]()` from the argument's type.
*(ADR 0143, ADR 0280, ADR 1133, ADR 1135, ADR 1168, ADR 1179)*

```ail fragment
mut out := []
out.push("a")          # out is List[str]
```

```ail rules=type.coll.13
fn main()
    mut tot := {}
    for key in ["a", "b", "a"]
        tot[key] = (tot.get(key) else 0) + 5      # tot is Map[str, int]
    print(tot)                                     # {"a": 10, "b": 5}
```

## Maps and sets

**type.map.1** — Iteration, `keys()`, `values()` and the text form of a map or
set follow insertion order, and `s.sorted()` is a stable sort of a set's
elements in that order. Assigning to an existing key keeps its
position. `remove` keeps the order of the other entries, and a key added again
later goes last. In a literal, a later duplicate replaces the value and keeps
the first position; duplicate keys or elements that are equal constant values
are a compile-time error. *(ADR 0131)*

**type.map.2** — Map keys and set elements MUST be `Hash` (`trait.auto.5`).
This is checked where the type is written or inferred: `Map[float, int]` is a
compile-time error that names the cause. *(ADR 0131, ADR 0133)*

**type.map.3** — `m[k]` reads the value for `k` and traps if `k` is missing;
the message shows the key's text form. An entry `m[k]` of a map place is a
place (`own.place.1` amended), but only when `m[k]` is the whole target of `=`
does it insert or replace, and when it is the whole target of `op=` a missing
`k` starts from zero (`type.map.7`). Every other use traps if `k` is missing:
- a step before the last one in a longer place (`m[k].f = v`, `m[k][j] = v`);
  `m[a][b] = v` needs `m[a]` to exist and inserts `b`;
- the receiver of a `mut self` method (`m[k].push(x)`);
- a `mut` argument, and `for mut x in m[k]`.

`k` is evaluated once, before the right-hand side. *(ADR 0131, ADR 0251)*

```ail fragment norun
mut m := Map[str, int]()
m["a"] = 1              # inserts
m["a"] = 2              # replaces; "a" keeps its position
m["a"] += 1             # 3
x := m["z"]             # traps: key "z" is missing
mut g := Map[int, Map[int, str]]()
g[1] = Map[int, str]()
g[1][2] = "x"           # inserts key 2 into g[1]
g[3][4] = "y"           # traps: g has no key 3
```

**type.map.7** — When `m[k]` is the whole target of an arithmetic `op=`
(`expr.op.2`) and `k` is missing, the operation starts from zero (`0`, `0.0`,
the sized type's zero, or a zero `BigInt`) and inserts `k` at the end. Only the last step
defaults: `m[a][b] += 1` still needs `m[a]`. `V` is numeric, since `op=` needs
an arithmetic type. *(ADR 0251)*

```ail fragment
mut counts := Map[str, int]()
for w in ["a", "b", "a"]
    counts[w] += 1      # {"a": 2, "b": 1}
```

**type.map.4** — Two maps are `==` when they have the same keys with equal
values (`V` MUST be `Eq`), and two sets when they have the same elements. Order
is ignored, so equal maps can print differently. Maps and sets aren't `Ord` or
`Hash`. The text form is `{"a": 1, "b": 2}` for a map, `{1, 2}` for a set, and
`{}` for an empty map or set. *(ADR 0131)*

**type.map.5** — `for x in s` iterates a set in insertion order, over the
value `s` had when the loop started (`expr.loop.4`, amended to allow a
`Set`). `for k, v in m` iterates a map's entries as pairs
(`type.tuple.5`); `for k in m`, with one name, is a compile-time error whose
help says to write `for k, v in m` or iterate `m.keys()`. `for mut` over a set, or over `m.keys()` or
`m.values()`, is a compile-time error. *(ADR 0131, ADR 0792)*

**type.map.6** — Maps and sets have these methods. *(ADR 0131)*
- Map: `m.len()` returns an `int`; `m.get(k)` returns a `V?`;
  `m.contains(k)` returns a `bool`; `m.remove(k)` (`mut self`) removes the
  entry and returns its value as a `V?`; `m.keys()` returns a `List[K]` and
  `m.values()` a `List[V]`, both new lists in insertion order.
- Set: `s.len()` returns an `int`; `s.add(x)` (`mut self`) returns whether `x`
  was added; `s.remove(x)` (`mut self`) returns whether `x` was there;
  `s.contains(x)` returns a `bool`; `s.sorted()` returns a `List[T]` (`T` MUST
  be `Ord`); `s.is_subset(t)` returns a `bool`.

**type.coll.16** — `s.union(t)`, `s.intersect(t)` and `s.difference(t)`
return a new `Set[T]` (`T` MUST be `Hash`): the elements in either set, in
both, or in `s` but not `t`. The result keeps `s`'s order, then (for `union`)
the new elements of `t` in order. A `List[T]` has the same three methods
taking a `List[T]`, so `m.keys().union(n.keys())` works; the result is still a
set. *(ADR 0340)*

**type.map.8** — On a `Map[K, List[T]]`, `m.push(k, x)` (`mut self`) appends
`x` to the list at `k`, and starts an empty list first when `k` is missing. On
a map with any other value type it is a compile-time error. *(ADR 0341)*

**type.map.12** — `m.get_or(k, d)` returns the value stored under `k`, or `d` when
`k` is missing; `d` has the value type and is always evaluated. It is the same
as `m.get(k) else d`. *(ADR 1087)*

**type.coll.27** — `xs.reversed()` returns a new list with the elements of `xs`
in reverse order and leaves `xs` as it is; `xs.reverse()` (`mut self`) reverses
in place. A list in descending order is `xs.sorted().reversed()`; `sorted` and
`sort` take no `desc:` argument, and the diagnostic says so (`expr.key.1`).
*(ADR 1087)*

```ail rules=type.map.12,type.coll.27
fn main()
    m := {"a": 1}
    print(m.get_or("a", 0))                 # 1
    print(m.get_or("b", 0))                 # 0
    xs := [3, 1, 2]
    print(xs.reversed())                    # [2, 1, 3]
    print(xs.sorted().reversed())           # [3, 2, 1]
```

**type.map.13** — *(experimental)* `m.clear()` (`mut self`) removes every entry of a map and leaves a map that behaves as a
new empty one: later inserts, lookups and iteration cost what a fresh map's do, whatever the map held before. A map
emptied by `remove` is made the same way once its last key goes and it has grown past a small size. *(ADR 1374)*

**type.coll.39** — *(experimental)* `s.clear()` (`mut self`) removes every element of a set, as `m.clear()` does a map
(`type.map.13`). A `List` already has `clear`. *(ADR 1374)*

```ail rules=type.map.13,type.coll.39
fn main()
    mut m := {"a": 1, "b": 2}
    m.clear()
    print(m.len())                          # 0
    m["c"] = 3
    print(m.keys())                         # ["c"]
    mut s := Set[int]()
    s.add(1)
    s.clear()
    print(s.len())                          # 0
```

**type.coll.28** — One vocabulary serves every collection: a method has the
same name, argument order and meaning on a `List`, a `Set`, a `Map`, a `Deque`
and a `Seq` wherever it has a meaning there (`type.coll.32`; `tools/collection-vocab-audit.py`
checks it, ADR 1099). A function argument is as in `type.coll.21`; on a map it
takes the key and the value, `|k, v| e`. `xs.count(f)` is the number of
elements for which `f` returns `true`; it takes only a function, so counting a
value is `xs.count(|x| x == v)` and the number of elements is `xs.len()`. A
list has no `dedup` or `unique`: the distinct elements are `xs.counts().keys()`
or `xs.group_by(|x| x).keys()`. *(ADR 1099)*

**type.coll.29** — `xs.fold(init, f)` calls `f(acc, x)` on each element in
order and returns the last `acc`; `acc` starts as `init`, and `f` has type
`fn(A, T) A` for the type `A` of `init`. On a map `f` is `|acc, k, v| e`. An
empty collection gives `init`. *(ADR 1099)*

**type.coll.30** — `xs.flat_map(f)` takes `f` of type `fn(T) List[U]` and
returns the elements of the lists it gives, in order, as a `List[U]` (a
`Seq[U]` for a `Seq`). *(ADR 1099)*

**type.coll.31** — `xs.take_while(f)` returns the elements before the first one
`f` returns `false` for, and `xs.skip_while(f)` the elements from that one on.
`xs.skip(n)` returns the elements after the first `n`, none when `n` is at
least `xs.len()`; a negative `n` traps, as `take` does (`type.coll.15`).
`xs.zip(ys)` takes a `List[U]` and returns a `List[(T, U)]` of pairs, as long
as the shorter. *(ADR 1099)*

**type.coll.32** — A set and a map take the vocabulary in insertion order
(`type.map.5`). On `Set[T]`: `any`, `all`, `find`, `count`, `fold`, `map` (a
`List`), `flat_map` (a `List`), `group_by`, `take_while`, `skip_while`, `take`,
`skip`, `zip`, `enumerate`, `sum`, `min` and `max` read the elements as a list
and give what the list method gives; `s.filter(f)` returns a `Set[T]`. On
`Map[K, V]`: `any`, `all`, `count`, `fold`, `map` (a `List`) and `flat_map`
(a `List`) take a function of the key and value; `m.filter(f)` returns a
`Map[K, V]` of the entries `f` keeps, and `m.map_values(f)` a `Map[K, U]`
with each value replaced by `f(k, v)`'s `U`. A `Deque[T]` takes `filter`,
`take`, `skip`, `take_while` and `skip_while` (each a `Deque[T]`), and `map`,
`flat_map`, `enumerate` and `zip` (each a `List`), `any`, `all`, `find`, `count`
and `fold`. A `Seq[T]` takes `map`, `filter`, `flat_map`, `take_while`,
`skip_while`, `take`, `skip`, `enumerate`, `zip`, `any`, `all`, `find`, `count`
and `fold`, using it up. What a collection lacks is listed, with the reason, in
`tools/collection-vocab-exceptions.txt`. *(ADR 1099)*

```ail rules=type.coll.28,type.coll.29,type.coll.30,type.coll.31,type.coll.32
fn main()
    xs := [3, 8, 5, 12]
    print(xs.count(|x| x > 4))                    # 3
    print(xs.fold(0, |acc, x| acc + x))           # 28
    print(xs.flat_map(|x| [x, x]))                # [3, 3, 8, 8, 5, 5, 12, 12]
    print(xs.take_while(|x| x < 10))              # [3, 8, 5]
    print(xs.skip_while(|x| x < 10))              # [12]
    print(xs.skip(2))                             # [5, 12]
    print(xs.zip([10, 20]).len())                 # 2
    s := {3, 8, 5}
    print(s.count(|x| x > 4))                     # 2
    print(s.filter(|x| x > 4).len())              # 2
    print(s.fold(0, |acc, x| acc + x))            # 16
    m := {"a": 1, "b": 2, "c": 3}
    print(m.any(|k, v| v > 2))                    # true
    print(m.count(|k, v| v > 1))                  # 2
    print(m.fold(0, |acc, k, v| acc + v))         # 6
    print(m.filter(|k, v| v != 2).len())          # 2
    print(m.map_values(|k, v| v * 10).get("c") else 0)   # 30
    print(m.map(|k, v| v * 2))                    # [2, 4, 6]
    d := Deque.from([1, 2, 3, 4])
    print(d.filter(|x| x % 2 == 0).to_list())     # [2, 4]
    print(d.fold(0, |acc, x| acc + x))            # 10
    print(Seq.of([1, 2, 3]).fold(0, |acc, x| acc + x))   # 6
```

**type.coll.33** — `xs.slice(a, b)` on a list is `xs[a..b]` and `xs.slice(a)` is
`xs[a..]`, with the same bounds and trap (`type.coll.4`), so a list slices as a
`str` does (`type.str.13`). `s.to_list()` on a set returns its elements as a new
`List[T]` in insertion order. A set has no `keys()` or `values()`: the
diagnostic (`expr.name.1`) says a set is its elements and its fix writes
`to_list`. Another language's `unwrap_or`, `unwrap` and `expect` on an
optional get the fixes `(x else d)` and `(x else unreachable(...))`
(`type.opt.7`), and `set` or `insert` on a map gets help that writes
`m[k] = v` (`type.map.3`). `xs.to_list()` on a list has the certain fix that
drops the call. *(ADR 1099, ADR 1125, ADR 1169)*

```ail rules=type.coll.33,type.str.13
fn main()
    xs := [10, 20, 30, 40]
    print(xs.slice(1, 3))       # [20, 30]
    print(xs.slice(2))          # [30, 40]
    print("Héllo".slice(1))     # éllo
    s := {3, 1, 2}
    print(s.to_list())          # [3, 1, 2]
```

**type.coll.34** — `xs.get(i)` returns a `T?`: a copy of the element at index
`i` when `0 <= i < xs.len()`, and `none` for any other `i`, a negative one
included. It never traps, where `xs[i]` does (`type.coll.4`), so it is the read
for an index that may be outside the list: `argv.get(1) else ""`.
*(ADR 1178)*

**type.coll.35** — `xs.concat(ys)` returns a new `List[T]` holding the elements
of `xs`, then those of `ys`, and leaves both as they are; `ys` is a `List[T]`.
`xs.extend(ys)` (`mut self`) adds them to `xs` in place. `xs + ys` on two
lists stays an error (`trait.op.1`), with the certain fix that writes
`xs.concat(ys)`. *(ADR 1178)*

```ail rules=type.coll.34,type.coll.35
fn main()
    xs := [10, 20, 30]
    print(xs.get(1))                # 20
    print(xs.get(3))                # none
    print(xs.get(-1) else 0)        # 0
    ys := xs.concat([40])
    print(ys)                       # [10, 20, 30, 40]
    print(xs)                       # [10, 20, 30]
```

**type.coll.36** — `xs.dot(ys)` on two `List[float]` is the sum of the
products `xs[i] * ys[i]`, a `float`, added in `std.tensor.5`'s order: product
`i` goes to partial sum `i % 16` for the first `16 * (n / 16)` products, the
partial sums halve (`s[i] += s[i + h]` for `h` = 8, 4, 2, 1), and the other
products are added to the result in order. Each product is rounded before it
is added (no fused multiply-add), so the result is the same on every target
and vector unit, though its last bits can differ from a loop that adds left
to right; such a loop keeps its own order (`native.vec.4`). Lists of
different lengths trap; two empty lists give `0.0`. On two `List[f32]` the
products and sums are computed as `float`s and the result is rounded to
`f32` once. An operand written as a slice of a variable or of a field,
`q[a..b].dot(k[c..d])`, is read in place: its bounds are checked
(`type.coll.4`) and no list is made. `dot` on any other element type is a
compile-time error. *(ADR 1316)*

```ail rules=type.coll.36
fn main()
    xs := [1.5, 2.0, -4.0, 8.0]
    ys := [2.0, 0.25, 0.5, 1.0]
    print(xs.dot(ys))               # 9.5
    print(xs[1..3].dot(ys[2..]))    # -3.0
    print(xs[..0].dot(ys[..0]))     # 0.0
```

**type.coll.38** — `v.dot_rows(m, stride, n)` on `List[float]` and `List[f32]` is the list of the `n` dots of `v`
with the rows of `m` that start `stride` elements apart: element `j` is `v.dot(m[j * stride..j * stride +
v.len()])` (type.coll.36), with the same bits. The rows may overlap (`stride` below `v.len()`), and `stride` may
be 0. `n` and `stride` below 0, or a last row that ends past the end of `m` (computed without overflow), trap;
`n` 0 gives an empty list whatever `m` is. `v` and `m` written as slices of a variable or of a field are read in
place, as for `dot`: `q[a..b].dot_rows(k[c..], stride, n)` makes no list but the result. The method does one
call for all rows and works two rows at a time, so a short row costs less than a call of `dot`. *(ADR 1329)*

```ail rules=type.coll.38
fn main()
    q := [1.0, 2.0]
    m := [1.0, 1.0, 1.0, 2.0, 5.0, 5.0]
    print(q.dot_rows(m, 2, 3))      # [3.0, 5.0, 15.0]
    print(q.dot_rows(m[1..], 3, 1)) # [5.0]
    print(q.dot_rows(m, 2, 0))      # []
```

**type.coll.40** — *(experimental)* `s.delta_rule(at, n, d, k, q, g, k2, ou)` on a `List[f32]`, with `d`, `k`, `q`,
`g` and `k2` `List[f32]`s, is one sweep of a gated delta rule over the `m = k.len()` rows of `n` elements from `s[at]`,
in place. For each row `i` in order and each column `j`: `f = x + d[j] * k[i]` (`x`, the element, when `d` is empty);
when `q` is not empty, `o[j] = o[j] + f * q[i]`; `e = f * g[i]` (`f` when `g` is empty); when `g` is not empty,
`u[j] = u[j] + e * k2[i]`; the element becomes `e`. `o` is `s[ou..ou + n]` and `u` is `s[ou + n..ou + 2 * n]`. Every
operation is an `f32` one, rounded on its own (no fused multiply-add), so the results are those of the loop written
out, on every target. `d` neither empty nor `n` long, `q` or `g` neither empty nor `m` long, `k2` not as long as `g`,
`n` or `m` past 65536, rows or outputs outside `s`, or outputs that overlap the rows trap. *(ADR 1602)*

```ail rules=type.coll.40
fn main()
    mut s := [x.to_f32() for x in [1.0, 2.0, 0.0, 0.0, 0.0, 0.0]]
    one := [1.0.to_f32()]
    d := [x.to_f32() for x in [0.5, 1.0]]
    s.delta_rule(0, 2, d, one, [2.0.to_f32()], [0.5.to_f32()], [4.0.to_f32()], 2)
    print(s)                        # [0.75, 1.5, 3.0, 6.0, 3.0, 6.0]
```

**type.coll.41** — *(experimental)* `s.selective_scan(at, n, stride, a, x, b, c, ou)` on a `List[f32]`, with `a`,
`x`, `b` and `c` `List[f32]`s, is one step of a selective scan over the `m = b.len()` rows of `n` elements, row `i`
from `s[at + i * stride]`, in place. For each row `i` in order and each column `j`: `e = s * a[j] + b[i] * x[j]` (`s` the
element; the two products, then their sum), `o[j] = o[j] + e * c[i]`, and the element becomes `e`; `o` is
`s[ou..ou + n]`. Every operation is an `f32` one, rounded on its own (no fused multiply-add), so the results are those
of the loop written out, on every target. `a` or `x` not `n` long, `c` not as long as `b`, `n` or `m` past 65536, a
`stride` below `n` or past 2^24, rows or outputs outside `s`, or outputs inside the rows' span trap. *(ADR 1602)*

```ail rules=type.coll.41
fn main()
    mut s := [x.to_f32() for x in [1.0, 2.0, 0.5, 0.5]]
    two := [x.to_f32() for x in [2.0, 0.5]]
    s.selective_scan(0, 2, 2, two, two, [1.0.to_f32()], [3.0.to_f32()], 2)
    print(s)                        # [4.0, 1.5, 12.5, 5.0]
```

**type.coll.42** — *(experimental)* `s.wkv7(at, n, w, k, b, r, nk, v, ou)` on a `List[f32]`, with `w`, `k`, `b`,
`r`, `nk` and `v` `List[f32]`s, is one token of RWKV-7's state update over the `m = w.len()` rows of `n` elements, row
`j` from `s[at + j * n]`, in place. `sa` is `s[ou..ou + n]` and `y` is `s[ou + n..ou + 2 * n]`, both overwritten. For
each column `i`: `sa[i]` is the sum from 0, over the rows in order, of `nk[j] * x` (`x` the element); then for each row
`j` in order, `e = x * w[j] + v[i] * k[j] + sa[i] * b[j]` (the three products, then their sums left to right), `y[i]`
(from 0) `= y[i] + e * r[j]`, and the element becomes `e`. Every operation is an `f32` one, rounded on its own (no
fused multiply-add), so the results are those of the loop written out, on every target. `k`, `b`, `r` or `nk` not as
long as `w`, `v` not `n` long, `n` or `m` past 65536, rows or outputs outside `s`, or outputs inside the rows' span
trap. *(ADR 1602)*

```ail rules=type.coll.42
fn main()
    mut s := [x.to_f32() for x in [1.0, 2.0, 9.0, 9.0, 9.0, 9.0]]
    one := [1.0.to_f32()]
    two := [2.0.to_f32()]
    s.wkv7(0, 2, two, one, one, two, two, [x.to_f32() for x in [0.5, 0.25]], 2)
    print(s)                        # [4.5, 8.25, 2.0, 4.0, 9.0, 16.5]
```

The diagnostics for `m.get(k, d)`, `contains_key` and `items()` suggest
`m.get_or(k, d)`, `contains`, and iterating `keys()` and indexing.

```ail fragment
mut seen := Set[str]()
first := seen.add("a")  # true
again := seen.add("a")  # false: already there
mut ages := {"ann": 31, "bob": 27}
print(ages.get("cy"))   # none
for k in ages.keys()
    print("{k}: {ages[k]}")
```

## Grids

**type.grid.1** — `Grid[T]` is a 2-D list held in one flat block, row by
row. `Grid.fill(rows, cols, v)` gives a `rows` by `cols` grid of `v`, and
`Grid.from(xs)` the grid of the lists `xs`; a negative size, or rows of
different lengths, trap. The type is the prelude's, read when a program names
`Grid` and doesn't declare it. *(ADR 0937)*

**type.grid.2** — `g.rows`, `g.cols` and `g.cells` (the elements, row by row,
as a `List[T]`) are read like fields. Assigning any of them is a
compile-time error. *(ADR 0937)*

**type.grid.3** — `g[i, j]` is the element at row `i`, column `j`; both are
`int`. It is a place: `g[i, j] = v` and `g[i, j] += v` change it when `g` is
`mut`. An index outside `0..g.rows` or `0..g.cols` traps (type.coll.4). Any
other index form on a grid is a compile-time error. *(ADR 0937)*

**type.grid.4** — `g.row(i)` is row `i` as a list, and `g.to_list()` the
rows as a list of lists. *(ADR 0937)*

**type.grid.5** — A grid is a value (own.val.1): `h := g` copies it. `==`
compares sizes and elements; printing shows its fields. *(ADR 0937)*

**type.grid.6** — On any other value, `x[a, b]` is `x[(a, b)]`: a map with
tuple keys reads `m[1, 2]`. *(ADR 0937)*

```ail rules=type.grid.1,type.grid.3,type.grid.4
fn main()
    mut dp := Grid.fill(3, 3, 1)
    for i in 1..3
        for j in 1..3
            dp[i, j] = dp[i - 1, j] + dp[i, j - 1]
    print(dp[2, 2])         # 6
    print(dp.row(2))        # [1, 3, 6]
```

```ail error=type.grid.2
fn main()
    mut g := Grid.fill(2, 2, 0)
    g.rows = 3                  # error: a grid's size fields are never assigned
```

```ail rules=type.grid.5,type.grid.6
fn main()
    g := Grid.fill(2, 2, 0)
    mut h := g
    h[0, 0] = 9
    print(g[0, 0])          # 0: `h := g` copied the grid
    print(g == Grid.fill(2, 2, 0))   # true
    mut m := Map[(int, int), str]()
    m[1, 2] = "x"
    print(m[1, 2])          # x: the same as m[(1, 2)]
```

**type.heap.1** — `Heap[T]` is a priority queue of elements of an `Ord` type
`T`. `Heap[int]()` is empty and gives the smallest element first;
`Heap[int](max_first: true)` gives the largest first. The type is the
prelude's, read when a program names `Heap` and doesn't declare it. *(ADR 1086)*

**type.heap.2** — `Heap.from(xs)` is the min-first heap of the list `xs`, and
`Heap.from_max(xs)` the max-first one, built in linear time. *(ADR 1086)*

**type.heap.3** — `h.push(x)` adds `x`. `h.pop()` removes and returns the
element that comes first, and `h.peek()` returns it without removing; both
are `T?` and `none` when the heap is empty. Both ends of an unordered pair of
equal elements may come out in either order. *(ADR 1086)*

**type.heap.4** — `h.len()` and `h.is_empty()` count the elements.
`h.to_sorted()` is the list of all elements in the order `pop` returns them,
and leaves `h` unchanged. *(ADR 1086)*

**type.heap.5** — A heap is a value (own.val.1): `g := h` copies it. Its
`items` field holds the elements in heap order, which is no particular
order; use `to_sorted()` to read them in order. *(ADR 1086)*

```ail rules=type.heap.1,type.heap.2,type.heap.3,type.heap.4,type.heap.5
fn main()
    mut h := Heap[int]()
    h.push(5)
    h.push(1)
    h.push(3)
    print(h.peek())              # 1
    print(h.pop())               # 1
    print(h.to_sorted())         # [3, 5]
    mut m := Heap[int](max_first: true)
    m.push(2)
    m.push(9)
    print(m.pop())               # 9
    print(Heap.from([4, 2, 8]).to_sorted())      # [2, 4, 8]
    print(Heap.from_max([4, 2, 8]).to_sorted())  # [8, 4, 2]
    g := h
    h.push(0)
    print(g.len())               # 2: `g := h` copied the heap
```

**type.deque.1** — `Deque[T]` is a double-ended queue. `Deque[int]()` is
empty and `Deque.from(xs)` holds the elements of `xs` in order. The type is
the prelude's, read when a program names `Deque` and doesn't declare it.
*(ADR 1086)*

**type.deque.2** — `d.push_back(x)` and `d.push_front(x)` add an element at
an end. `d.pop_back()` and `d.pop_front()` remove and return the element at
that end as a `T?`, `none` when empty. Each is O(1) amortised. *(ADR 1086)*

**type.deque.3** — `d.first()` and `d.last()` return the end elements as a
`T?` without removing them. `d.len()` and `d.is_empty()` count the elements.
*(ADR 1086)*

**type.deque.4** — `d.at(i)` is the element at position `i` counted from the
front, in O(1); a position outside `0..d.len()` traps. `d.to_list()` is the
elements, first to last, as a list. *(ADR 1086)*

**type.deque.6** — `d[i]` is the element at position `i` from the front, as
`d.at(i)`; a position outside `0..d.len()` traps (`type.coll.4`). `d.set(i, v)`
replaces it, with the same trap. `d[i] = v` is a compile-time error whose help
says `d.set(i, v)`. A range index is an error: `d.to_list()[a..b]`. *(ADR 1086)*

**type.deque.7** — `for x in d` visits the elements first to last. It is the
iteration protocol of `expr.iter.1`: `d.next()` is `d.pop_front()`, and the loop
works on a copy, so `d` itself is unchanged. A `Heap` has no `next`: `for x in
h.to_sorted()` reads it in order. *(ADR 1086, ADR 1073)*

```ail rules=type.deque.6,type.deque.7
fn main()
    mut d := Deque.from([10, 20, 30])
    d.push_front(5)
    print(d[0] + d[3])           # 35
    d.set(1, 11)
    mut total := 0
    for x in d
        total += x
    print(total)                 # 5 + 11 + 20 + 30 = 66
    print(d.len())               # 4: the loop worked on a copy
```

```ail error=type.deque.6
fn main()
    mut d := Deque.from([1, 2])
    d[0] = 9                     # error: write `d.set(0, 9)`
```

**type.deque.5** — A deque is a value (own.val.1): `e := d` copies it. Its
`front` and `back` fields are the representation and aren't read. *(ADR 1086)*

**type.deque.6** — A deque takes the shared vocabulary (`type.coll.32`) by way
of `d.to_list()`: `filter`, `take`, `skip`, `take_while` and `skip_while` give a
`Deque[T]`; `map`, `flat_map`, `enumerate` and `zip` a `List`; `any`, `all`,
`find`, `count` and `fold` as for a list. *(ADR 1099)*

```ail rules=type.deque.1,type.deque.2,type.deque.3,type.deque.4,type.deque.5,type.deque.6
fn main()
    mut d := Deque[int]()
    d.push_back(2)
    d.push_back(3)
    d.push_front(1)
    print(d.to_list())           # [1, 2, 3]
    print(d.first())             # 1
    print(d.last())              # 3
    print(d.at(1))               # 2
    print(d.pop_front())         # 1
    print(d.pop_back())          # 3
    e := d
    d.push_back(9)
    print(e.len())               # 1: `e := d` copied the deque
    print(Deque.from([7, 8]).len())  # 2
    print(Deque.from([1, 2, 3]).map(|x| x * 2))  # [2, 4, 6]
```

```ail norun rules=type.deque.4
fn main()
    d := Deque.from([1])
    print(d.at(5))               # traps: position 5 is outside 0..1
```

## Examples

Each block below is a conformance example (ADR 0002). Its `rules=` list names
the rules it demonstrates; `norun` and `error=` blocks are checked, not run.

```ail rules=type.num.1,type.num.2,type.num.3,type.num.4
fn signed() i8
    -128

fn unsigned() u64
    4000000000

fn main()
    print(signed())          # -128
    print(unsigned())        # 4000000000
    print(7)                 # an int literal
    print(1.5)               # a float literal
```

```ail rules=type.num.5
fn main()
    print(7 / 2)             # 3
    print(7 % 3)             # 1
    print(-(2 * 3))          # -6
    print(2 < 3)             # true
```

```ail rules=type.num.6,type.num.7
fn main()
    print(0.1 + 0.2)         # 0.30000000000000004
    print(1.0 / 0.0)         # inf: no trap
    print(0.0 / 0.0 == 0.0 / 0.0)   # false: nan is unequal to itself
    print("{1000.0} {0.0001} {-0.0} {1e16} {1e-5}")  # 1000.0 0.0001 -0.0 1e+16 1e-05
```

```ail rules=type.num.8
fn main()
    print("2.5E-3".to_float())   # 0.0025
    print("1e999".to_float())    # inf
    print("+1".to_float())       # 1.0
    print(".5".to_float())       # 0.5
    print("1.".to_float())       # 1.0
    print(".".to_float())        # none
```

```ail rules=type.num.9
fn main()
    x := -0.4
    print(x.round())             # -0.0: floor, ceil, round, sqrt keep the sign of zero
    print(2.5.round())           # 3.0: halves round away from zero
    print(9.0.sqrt())            # 3.0
    print(3.9.to_int())          # 3: truncates toward zero
    print(7.to_float())          # 7.0
```

```ail rules=type.num.10
fn one() float
    1                            # an int literal in a float position is a float literal

fn main()
    print(one())                 # 1.0
```

```ail rules=type.num.11
fn main()
    n := 0.0 / 0.0
    print([2.0, n, 1.0].sorted())  # [1.0, 2.0, nan]: nan sorts last
    print(n < 1.0)                 # false: the operator is IEEE
```

```ail rules=type.num.12
fn main()
    x := 9223372036854775807
    print(x.checked_add(1))        # none
    print(x.wrapping_add(1))       # -9223372036854775808
    print(x.saturating_add(1))     # 9223372036854775807
    print((-5).checked_div(0))     # none: a zero divisor
    print(255.to_hex())            # ff
```

```ail rules=type.num.13
fn low() i8
    -128                           # the literal is an i8 because the return type is i8

fn byte(n u8) u8
    n

fn main()
    print(low())                   # -128
    print(byte(255))               # 255
```

```ail error=type.num.13
fn too_big() u8
    256                            # error: 256 doesn't fit in u8
```

```ail rules=type.num.14
fn add8(a i8, b i8) i8
    a + b

fn main()
    print(add8(100, 27))           # 127
    print(-(5.to_i8()))            # -5: unary minus on a signed size
    print(f32_half(3.0))           # 1.5
    print(200.to_hex())            # c8: same methods as int, in the type

fn f32_half(x f32) f32
    x.sqrt() * x.sqrt() / 2
```

```ail error=trait.op.3
fn mixed(a i8, b i64) i64
    a + b                          # error: no implicit widening between i8 and i64
```

```ail rules=type.num.15
fn main()
    a := 300.to_u16()
    b := a.to_u32() * 2
    print(b)                       # 600
    c := 0.5.to_f32() + 1
    print(c)                       # 1.5
    print(3.to_float())            # 3.0
```

```ail rules=type.num.16
fn main()
    print(0.0.sin())                # 0.0
    print(1.0.exp())                # 2.718281828459045
    print(100.0.log10())            # 2.0
    print(2.0.pow(10.0))            # 1024.0
    print(3.0.hypot(4.0))           # 5.0
    print(27.0.cbrt())              # 3.0
    print(1.0.atan2(1.0) * 4.0)     # 3.141592653589793
    print((0.0 / 0.0).pow(0.0))     # 1.0: pow(x, 0) is 1 even for nan
```

**type.num.21** — *(experimental)* `x.tanh()`, `x.sinh()`, `x.cosh()`, `x.asinh()`, `x.acosh()`, `x.atanh()`,
`x.log1p()`, `x.expm1()` and `x.erf()` return a `float`: the hyperbolic tangent, sine and cosine, their inverses,
`ln(1 + x)`, `exp(x) - 1` and the error function (`erf(x)` is 2 / sqrt(pi) times the integral of `exp(-t * t)` from 0
to `x`). `log1p` and `expm1` keep the low bits of a small `x` that `(1.0 + x).ln()` and `x.exp() - 1.0` lose. A `nan`
gives `nan`. Outside its domain a function gives `nan`: `acosh` below 1, `atanh` beyond -1 and 1, `log1p` below -1.
At the edges: `atanh` of 1 or -1 is an infinity of that sign, `log1p(-1)` is negative infinity, `expm1` of negative
infinity is -1; `tanh` and `erf` of an infinity are 1 or -1, `sinh` and `asinh` of one are that infinity, `cosh` and
`acosh` of positive infinity (and `cosh` of anything past about 710.48, where `exp` overflows) are positive infinity.
`tanh`, `sinh`, `asinh`, `atanh`, `log1p`, `expm1` and `erf` keep the sign of a zero. The algorithms are fdlibm's
(`s_tanh.c`, `e_sinh.c`, `e_cosh.c` and `s_expm1.c` over `expm1` and `exp`; `s_log1p.c`; `s_asinh.c`, `e_acosh.c` and
`e_atanh.c` over `log1p` and `ln`; `s_erf.c` over `exp`), so a result is within about one unit in the last place of the
exact value and is the same on every target. *(ADR 1431)*

```ail rules=type.num.21
fn main()
    print(0.5.tanh())               # 0.46211715726000974
    print(1.0.erf())                # 0.8427007929497149
    print((-30.0).tanh())           # -1.0
    print((1.0 / 0.0).erf())        # 1.0
    print(0.0.sinh())               # 0.0
    print(0.0.cosh())               # 1.0
    print(800.0.cosh())             # inf
    print(1.0e-20.log1p())          # 1e-20
    print(1.0e-10.expm1())          # 1.00000000005e-10
    print(1.0.asinh())              # 0.881373587019543
    print(2.0.acosh())              # 1.3169578969248166
    print(0.5.atanh())              # 0.5493061443340548
    print((-1.0).log1p())           # -inf
```

**type.num.22** — `a.mul_hi(b)` on `u64` values is the high 64 bits of the 128-bit product of `a` and `b`, read as unsigned
numbers; the low 64 bits are `a.wrapping_mul(b)`. It never traps. It is one instruction on x86-64 (`mul`) and ARM64
(`umulh`), so a multi-word product (64-bit limbs, Montgomery and Barrett reduction) needs no 32-bit splitting. It is
defined on `u64` only: a signed high product would need its own name. *(ADR 1447)*

```ail rules=type.num.22
fn main()
    big := 0.to_u64().wrapping_sub(1.to_u64())     # 2^64 - 1
    print(big.mul_hi(big))                         # 18446744073709551614
    print(big.wrapping_mul(big))                   # 1
    print(4294967296.to_u64().mul_hi(4294967296.to_u64()))  # 1
```

**type.num.23** — Every sized integer has `a.bit_and(b)`, `a.bit_or(b)`, `a.bit_xor(b)` (`b` of the same type),
`a.bit_not()`, `a.shl(n)` and `a.shr(n)` (`n` an `int`), and so the operators of `expr.bit.3`, computed in the type's
width: the result is the type's own, and never traps except for the count. `shl` drops the bits that leave the width;
`shr` is logical on an unsigned type (zeros come in) and arithmetic on a signed one (copies of the sign bit come in).
A count outside `0..width` (`0..=63` for `u64`, `0..=7` for `u8`) traps (`expr.bit.2`). *(ADR 1475)*

```ail rules=type.num.23
fn main()
    a := 0.to_u64().wrapping_sub(1.to_u64())      # 2^64 - 1
    print(a.shr(60))                              # 15
    print((200).to_u8().shl(1))                   # 144
    print((-100).to_i8().shr(2))                  # -25
    x := 12345.to_u64().bit_xor(12409.to_u64())
    print(x.trailing_zeros().shr(3))              # 0
```

**type.num.17** — `int` integer math. `a.gcd(b)` is the greatest common
divisor and `a.lcm(b)` the least common multiple, both never negative; the
sign of the operands is ignored, `gcd(0, 0)` is 0 and `lcm` with a 0 is 0.
`n.isqrt()` is the largest `r` with `r * r <= n`, exact for every `int`.
`n.log2()` is the floor of the base-2 logarithm. `n.is_pow2()` is true for 1,
2, 4, 8 and so on and false for 0 and negative values. These trap
(`expr.arith.1`) when the result is not an `int` (`gcd` of the smallest `int`
and 0, `lcm` that overflows), for `isqrt` of a negative value, and for `log2`
of a value of 0 or less. `x.leading_zeros()`, `x.trailing_zeros()` and
`x.count_ones()`, on `int` and on every sized integer, count the zero bits above
the highest set bit, the zero bits below the lowest set bit, and the set bits,
in the width of the type (64 for `int` and `u64`, 8 for `u8` and `i8`); a
negative value counts its two's complement bits. All three return an `int`,
never trap, and give the width for 0. *(ADR 1227, ADR 1380)*

```ail rules=type.num.17
fn main()
    print(12.gcd(18))               # 6
    print(4.lcm(6))                 # 12
    print(99.isqrt())               # 9
    print(1024.log2())              # 10
    print(96.is_pow2())             # false
    print(1.leading_zeros())        # 63
    print(40.trailing_zeros())      # 3
    print(255.to_u8().count_ones()) # 8
    print(0.to_u16().trailing_zeros())  # 16: the width for 0
```

**type.num.18** — `float` classification and constants. `x.is_nan()`,
`x.is_finite()` (neither `nan` nor an infinity) and `x.is_infinite()` return a
`bool`. `x.log2()` is the base-2 logarithm, a `float`, exact for a power of two
and otherwise within the bound of `type.num.16`. `float.PI`, `float.E`,
`float.TAU` (2 PI), `float.INF` and `float.NAN` are `float` constants. *(ADR 1227)*

```ail rules=type.num.18
fn main()
    print(float.PI)                 # 3.141592653589793
    print(float.NAN.is_nan())       # true
    print(float.INF.is_finite())    # false
    print(8.0.log2())               # 3.0
```

**type.num.19** — `a.mul_add(b, c)` on `float`s is `a * b + c` computed
exactly and rounded once (a fused multiply-add), the same bits on every
target. `a * b + c` written with the operators rounds the product and then
the sum, and is never fused. `f32` has no `mul_add`. *(ADR 1316)*

```ail rules=type.num.19
fn main()
    a := 0.1
    print(a * 10.0 - 1.0)           # 0.0
    print(a.mul_add(10.0, -1.0))    # 5.551115123125783e-17
```

```ail rules=type.struct.1,type.struct.2,type.struct.3,type.struct.4,type.struct.6
struct User
    id int
    name str
    email str?

fn main()
    u := User(id: 7, name: "Ada", email: none)
    v := User(name: "Lin", email: "l@x", id: 8)   # named arguments in any order
    id := 9
    name := "Kim"
    w := User(id, name, email: none)              # shorthand and named together
    print(u.name)                                 # Ada
    print(v.id + w.id)                            # 17
```

```ail error=type.struct.4
struct User
    id int
    name str

fn main()
    u := User(id: 1)                              # error: `name` is not set
    print(u.id)
```

```ail error=type.struct.5
struct Pair
    a int
    a str                                         # error: duplicate field name
```

```ail rules=type.struct.5,type.struct.7
struct Pos
    row int
    col int

fn main()
    row := 2
    col := 5
    p := Pos(row, col)                            # positional: both fields are int
    print(p.col)                                  # 5
```

```ail rules=type.enum.1,type.enum.2,type.enum.3,type.enum.4,type.enum.6
enum Shape
    Circle(r float)
    Rect(w float, h float)
    Empty

fn area(s Shape) float
    match s
        Circle(r) => 3.0 * r * r                  # unqualified: the type is known
        Rect(w, h) => w * h
        Empty => 0.0

fn main()
    c := Shape.Circle(r: 1.0)                     # qualified: no context yet
    r := Shape.Rect(w: 2.0, h: 3.0)               # named: both fields are float
    print(area(c))                                # 3.0
    print(area(r))                                # 6.0
    print(area(Empty))                            # 0.0
```

```ail error=type.enum.5
enum Dir
    Up
    Down
    Up                                            # error: duplicate variant name
```

```ail rules=type.opt.1,type.opt.2,type.opt.3,type.opt.4,type.opt.5
fn find(id int) int?
    if id > 0
        return id * 10
    none

fn main()
    print(find(2))                                # 20
    print(find(-1))                               # none: none is the absent value
    x := find(1) else 0                           # else gives a plain int
    print(x)                                      # 10
```

```ail rules=type.opt.6,type.opt.7
fn lookup(m Map[str, int?], k str) int??
    m.get(k)

fn flat(m Map[str, int?], k str) int?
    lookup(m, k) else none

fn find(id int) int?
    if id > 0
        return id
    none

fn main()
    mut m := Map[str, int?]()
    m["a"] = 1
    m["b"] = none
    print(flat(m, "a"))                           # 1
    print(flat(m, "b"))                           # none: a present but empty value
    print(flat(m, "c"))                           # none: missing key
    print(lookup(m, "b") == none)                 # false: the present-but-empty value is not none
```

```ail error=expr.call.2 rules=type.opt.8
fn show(x int??)
    print(x)

fn find(id int) int?
    if id > 0
        return id
    none

fn main()
    v := find(1)                                  # an int?
    show(v)                                       # error: int? does not convert to int??
```

```ail rules=type.bool.1
fn main()
    t := true
    f := false
    print(t and f)                                # false
    print(t or f)                                 # true
```

```ail rules=type.str.1,type.str.2,type.str.3
fn main()
    s := "héllo"
    n := 42
    ok := true
    print(s.len())                                # 5 characters
    print(s.chars().len())                        # 5
    print("{n} {ok} {s}")                         # 42 true héllo
    print(s == "héllo")                           # true: equality compares UTF-8 bytes
    print("abc" < "abd")                          # true
    c := 'é'
    print(c)                                      # é
```

```ail error=type.str.2
fn main()
    s := "abc"
    print(s[0])                                   # error: str has no indexing
```

```ail rules=type.str.4,type.str.5,type.str.6
fn main()
    parts := "a,,b".split(",")
    print(parts.len())                            # 3: empty pieces are kept
    print("a/b/c".split('/').len())               # 3: a char separator
    print("k=v=w".split("=", 2))                  # ["k", "v=w"]: at most 2 pieces
    print("-42".to_int())                         # -42
    print("4x".to_int())                          # none
    print("x".to_int() else 0)                    # 0
    print("path/to".contains('/'))                # true
    print("pre-body".starts_with("pre-"))         # true
```

```ail rules=type.str.7,type.str.8,type.str.9,type.str.10
fn main()
    print("a\r\nb\n".lines().len())               # 2
    print("  hi ".trim())                         # hi
    print("key=v".strip_prefix("key=") else "")   # v
    print("file.txt".strip_suffix(".md") else "") # none: the empty string here
    print("h\u{e9}".chars().len())                # 2
    print("3.5".to_float() else 0.0)              # 3.5
    print(255.to_hex())                           # ff
    print("7".pad_left(3, '0'))                   # 007
    p := "ab".pad_right(4, ' ')
    print("{p}|")                                 # ab  |
    print("ab".repeat(3))                         # ababab
```

```ail rules=type.str.11
fn main()
    x := 2.5
    print("{x:.0} {x:.2}")                        # 2 2.50: half to even
    n := 255
    print("{n:x}")                                # ff
```

```ail rules=type.str.12,type.str.13,type.str.14
fn main()
    s := "Héllo"
    print(s.len())                                # 5
    print("héllo".byte_len())                     # 6
    print("e\u{301}".len())                       # 2: grapheme clusters are not counted
    print(s.slice(1, 3))                          # él
    print(s.char_at(1) else '?')                  # é
    print(s.find("llo") else -1)                  # 2
    print(s.replace("l", "L"))                    # HéLLo
    print("Ünï".to_lower())                       # ünï
    print("straße".to_upper())                    # STRASSE is not produced: ß is unchanged
```

```ail norun rules=type.str.15
fn main()
    # A trap on purpose: building a 2 GiB string exceeds the 2^30-byte limit.
    s := "x".repeat(2147483648)
    print(s.len())
```

```ail rules=type.char.1,type.char.2
fn main()
    c := 'f'
    print(c.is_alpha())                           # true
    print('7'.is_digit())                         # true
    print(' '.is_space())                         # true
    print('A'.is_upper())                         # true
    print('a'.to_upper())                         # A
    print('ß'.to_upper())                         # ß: a multi-character mapping is unchanged
    print(c == 'f')                               # true
```

```ail rules=type.char.3,type.char.4
fn main()
    c := 'f'
    print(c.to_digit(16) else 0)                  # 15
    print(c.to_digit(10))                         # none
    print(c.code())                               # 102
    print(char.from_code(0x41))                   # A
    print(char.from_code(0xD800))                 # none: a surrogate
```

```ail rules=type.coll.1,type.coll.2,type.coll.3,type.coll.8
fn main()
    ports := {"http": 80, "https": 443}
    primes := [2, 3, 5, 7]
    seen := Set[int]()
    counts := Map[str, int]()
    names := List[str]()
    empty := Map[str, int]()
    print(primes.len())                           # 4
    print(ports["https"])                         # 443
    print(seen.len() + counts.len() + names.len() + empty.len())   # 0
```

```ail rules=type.coll.4,type.coll.5,type.coll.10
fn main()
    xs := [10, 20, 30, 40]
    print(xs[1])                                  # 20
    print(xs[1..3])                               # [20, 30]
    print(xs[1..=2])                              # [20, 30]
    print(xs[2..])                                # [30, 40]
    print(xs[..2])                                # [10, 20]
    print(xs.len())                               # 4
```

```ail error=type.coll.4
fn main()
    xs := [1, 2, 3]
    print(xs[-1])                                 # error: a negative index literal
```

```ail rules=type.coll.6,type.coll.7,type.coll.13
fn main()
    mut out := []
    out.push("a")                                 # out is List[str] from this use
    out.push("b")
    mut ids := [3, 1, 2]
    ids.swap(0, 2)                                # [2, 1, 3]
    ids.swap(1, 1)                                # does nothing
    print(out.join(","))                          # a,b
    print(ids)                                    # [2, 1, 3]
```

```ail error=type.coll.13
fn main()
    xs := []
    print(xs.len())                               # error: the element type is never determined
```

```ail rules=type.coll.9
fn main()
    mut xs := ["a", "b"]
    print(xs.join(", "))                          # a, b
    print([1, 2, 3].join(""))                     # 123
    print(xs.index_of("b") else -1)               # 1
    print(xs.contains("z"))                       # false
    print(xs.pop() else "")                       # b
    print(xs.last() else "")                      # a
```

```ail rules=type.coll.11,type.coll.12,type.coll.15
fn main()
    xs := [3, 1, 2]
    print(xs.sorted())                            # [1, 2, 3]
    print(xs.min() else 0)                        # 1
    print(xs.max() else 0)                        # 3
    print(xs.sum())                               # 6
    print([0.5, 0.25].sum())                      # 0.75
    print(xs.take(2))                             # [3, 1]
    mut ys := [2.0, 1.0]
    ys.sort()
    print(ys)                                     # [1.0, 2.0]
```

```ail rules=type.coll.14
fn main()
    mut xs := [1, 2, 3]
    xs.insert(1, 9)                               # [1, 9, 2, 3]
    xs.insert(xs.len(), 4)                        # append
    n := xs.remove_at(0)                          # 1
    xs.extend([5, 6])
    print(n)                                      # 1
    print(xs.first() else 0)                      # 9
    xs.reverse()
    print(xs)
    xs.clear()
    print(xs.len())                               # 0
```

```ail rules=type.coll.16
fn main()
    a := {1, 2, 3}
    b := {3, 4}
    print(a.union(b))                             # {1, 2, 3, 4}
    print(a.intersect(b))                         # {3}
    print(a.difference(b))                        # {1, 2}
    m := {"x": 1, "y": 2}
    print(m.keys().union(["z"]))                  # {"x", "y", "z"}: the result is a set
```

```ail rules=type.map.1,type.map.2,type.map.3,type.map.7
fn main()
    mut m := Map[str, int]()
    m["a"] = 1
    m["b"] = 2
    m["a"] = 5                                    # keeps the first position
    m["a"] += 1                                   # 6
    m["c"] += 1                                   # a missing key starts from zero
    print(m.keys())                               # [a, b, c]
    mut g := Map[int, Map[int, str]]()
    g[1] = Map[int, str]()
    g[1][2] = "x"                                 # inserts key 2 into g[1]
    print(g[1][2])                                # x
    mut counts := Map[str, int]()
    for w in ["a", "b", "a"]
        counts[w] += 1
    print(counts["a"])                            # 2
```

```ail error=type.map.2
fn main()
    m := Map[float, int]()                        # error: float is not Hash
    print(m.len())
```

```ail norun rules=type.map.3
fn main()
    m := {"a": 3}
    print(m["z"])                                 # traps: the key "z" is missing
```

```ail rules=type.map.4,type.map.5,type.map.6
fn main()
    a := {"a": 1, "b": 2}
    b := {"b": 2, "a": 1}
    print(a == b)                                 # true: order is ignored
    print({1, 2} == {2, 1})                       # true
    e := Map[str, int]()
    print(e)                                      # {}
    print(a.get("cy") else 0)                     # 0
    print(a.contains("a"))                        # true
    print(a.len())                                # 2
    for k in a.keys()
        print("{k}: {a[k]}")
    s := {3, 1, 2}
    for x in s
        print(x)                                  # 3, 1, 2: insertion order
    print(s.is_subset({1, 2, 3, 4}))              # true
    print(s.sorted())                             # [1, 2, 3]
```

```ail error=type.map.5
fn main()
    m := {"a": 1}
    for k in m                                    # error: write `for k, v in m` or m.keys()
        print(k)
```

```ail rules=type.map.8
fn main()
    mut groups := Map[str, List[int]]()
    groups.push("odd", 1)
    groups.push("odd", 3)
    groups.push("even", 2)
    print(groups["odd"])                          # [1, 3]
    mut seen := Set[str]()
    print(seen.add("a"))                          # true
    print(seen.add("a"))                          # false: already there
    print(seen.remove("a"))                       # true
```
