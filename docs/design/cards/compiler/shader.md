# compiler: shader

## shader
```
pub shader.OP_CONST := 0  ## The operations. `OP_CONST` holds a 32-bit float's bits and `OP_INPUT` an input's number.
pub shader.OP_INPUT := 1
pub shader.INPUTS := 16  ## The inputs, in order: u, v, the place in the world, the normal, the surface's color, the time and p0 to p3.
shader.LIMIT := 4096
shader.TRIPS := 64
shader.BINARY := ...  ## The two-operand and one-operand operations of `float`.
shader.UNARY := ...
pub shader.OP_LT := 21
pub shader.OP_LE := 22
pub shader.OP_EQ := 23
pub shader.OP_NE := 24
pub shader.OP_AND := 25
pub shader.OP_OR := 26
pub shader.OP_NOT := 27
pub shader.OP_SELECT := 28
pub shader.OP_BOOL := 30  ## A constant `bool`: its operand is 0 or 1.
pub shader.OP_PICK := 31  ## `OP_SELECT` of two `bool`s.
pub struct shader.Why  ## Why a function has no shader code, and where.
    pub pos ast.Pos
    pub text str
enum shader.V  ## A value while translating: a float or bool operation, a constant `int`, or a struct of them.
    Num(id int)
    Flag(id int)
    Count(n int)
    Rec(ty str, fields Map[str, shader.V])
    Nothing
struct shader.Sh
    fns Map[str, ast.FnDecl]
    structs Map[str, Map[str, str]]
    consts Map[str, ast.Expr]
    ops List[int]
    env Map[str, shader.V]
    prefix str  ## The module prefix of the function being inlined, and the keys of the calls in progress.
    stack Set[str]
    at ast.Pos
    why shader.Why?
    fn shader.Sh.fail(mut self, pos ast.Pos, text str) shader.V [mutates]
    fn shader.Sh.emit(mut self, op int, a int, b int, c int) int [mutates]
    fn shader.Sh.constant(mut self, v float) shader.V [mutates]
    fn shader.Sh.input(mut self, n int) shader.V [mutates]
    fn shader.Sh.surface(mut self) shader.V [mutates]  ## The surface's inputs as the fields of `gfx3d.Surface`.
    fn shader.Sh.find(self, alias str, name str) str?  ## The key of the function `name` that a call in this module means: `alias.name` when qualified.
    fn shader.Sh.find_method(self, ty str, name str) str?
    fn shader.Sh.fields_of(self, name str) Map[str, str]?  ## The fields of the struct `name`, if there is one.
    fn shader.Sh.num(mut self, v shader.V, pos ast.Pos) int [mutates]
    fn shader.Sh.flag(mut self, v shader.V, pos ast.Pos) int [mutates]
    fn shader.Sh.pick(mut self, cond int, a shader.V, b shader.V, pos ast.Pos) shader.V [mutates]  ## `a` where `cond` holds, else `b`.
    fn shader.Sh.run(mut self, stmts List[ast.Stmt]) shader.V [mutates]  ## Runs `stmts` and gives the value of the function they end: what they return, or their last expression.
    fn shader.Sh.unroll(mut self, var str, iter ast.Expr, body List[ast.Stmt], pos ast.Pos) List[ast.Stmt] [mutates]  ## The statements of `for var in a..b` written out, one copy of the body a turn.
    fn shader.Sh.count(mut self, v shader.V, pos ast.Pos) int [mutates]
    fn shader.Sh.cond_of(mut self, c ast.Cond, pos ast.Pos) int [mutates]
    fn shader.Sh.if_stmt(mut self, branches List[ast.Branch], k int, els List[ast.Stmt]?, pos ast.Pos) [mutates]  ## An `if` whose branches change locals: run each on a copy, then pick.
    fn shader.Sh.if_return(mut self, branches List[ast.Branch], k int, els List[ast.Stmt]?, rest List[ast.Stmt], pos ast.Pos) shader.V [mutates]  ## An `if` some branch of which returns: each branch carries the statements after it.
    fn shader.Sh.if_value(mut self, branches List[ast.Branch], els List[ast.Stmt]?, pos ast.Pos) shader.V [mutates]  ## An `if` that is the function's value, or a value itself.
    fn shader.Sh.assign(mut self, target ast.Expr, op ast.BinOp?, value ast.Expr, pos ast.Pos) [mutates]
    fn shader.Sh.expr(mut self, e ast.Expr) shader.V [mutates]
    fn shader.Sh.binary(mut self, op ast.BinOp, a shader.V, b shader.V, pos ast.Pos) shader.V [mutates]
    fn shader.Sh.compare(mut self, code int, a shader.V, b shader.V, swapped bool, pos ast.Pos) shader.V [mutates]
    fn shader.Sh.arith(mut self, op ast.BinOp, a shader.V, b shader.V, pos ast.Pos) shader.V [mutates]
    fn shader.Sh.method(mut self, recv ast.Expr, name str, args List[ast.Arg], pos ast.Pos) shader.V [mutates]
    fn shader.Sh.named(mut self, alias str, name str, args List[ast.Arg], pos ast.Pos) shader.V [mutates]  ## A call of `alias.name(..)` or `name(..)`: a struct literal or a function of the program.
    fn shader.Sh.inline(mut self, key str, values List[shader.V], pos ast.Pos) shader.V [mutates]  ## The body of the function at `key` with `values` as its parameters, the receiver first.
fn shader.vec(ty str, names List[str], values List[shader.V]) shader.V
fn shader.last_part(name str) str
fn shader.prefix_of(key str, f ast.FnDecl) str  ## The module prefix of the function at `key`: without its name, and its type's for a method.
fn shader.returns(stmts List[ast.Stmt]) bool  ## Whether any statement of `stmts`, at any depth, returns.
pub fn shader.translate(key str, fns Map[str, ast.FnDecl], structs Map[str, Map[str, str]], consts Map[str, ast.Expr]) (List[int], shader.Why?)  ## The code of the shader `key` among `fns`, or why it has none. `structs` maps a struct's name to its fields and
```
