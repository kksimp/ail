# compiler: shader

## shader
```
pub shader.OP_CONST := 0  ## The operations. `OP_CONST` holds a 32-bit float's bits and `OP_INPUT` an input's number.
pub shader.OP_INPUT := 1
pub shader.INPUTS := 16  ## The inputs, in order: u, v, the place in the world, the normal, the surface's color, the time and p0 to p3.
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
pub struct shader.World  ## The program's functions, structs (a struct's fields and their types) and constants by their full names, the
    pub fns Map[str, ast.FnDecl]
    pub structs Map[str, Map[str, str]]
    pub consts Map[str, ast.Expr]
    pub fn_file Map[str, int]
    pub const_file Map[str, int]
    pub prefixes List[str]
    pub aliases List[Map[str, str]]
pub fn shader.translate(key str, world shader.World, home str) (List[int], shader.Why?)  ## The code of the shader `key` of `world`, or why it has none. `home` is the module prefix of `Surface`.
```

trimmed to fit 2000 tokens (~468); dropped: private items
