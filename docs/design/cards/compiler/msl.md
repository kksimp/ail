# compiler: msl

## msl
```
pub struct msl.KParam  ## One kernel argument, in buffer order: `kind` is `in` or `out` (a list; `ty` its element type),
    pub name str
    pub kind str
    pub ty str
    pub of str  ## For a field of a struct argument: the parameter and the field. `name` is then the constant's own name.
    pub field str
pub struct msl.Kernel  ## A kernel, or why there is none.
    pub ok bool
    pub why str
    pub source str
    pub params List[msl.KParam]
pub fn msl.type_name(t ast.TypeRef) str  ## The AIL type as written, `float`, `List[float]`.
pub fn msl.constants(f ast.FnDecl, decls Map[str, Map[str, str]]) Map[str, str]  ## The names of the constants a kernel of `f` takes for the fields of its struct parameters (key `p.field`) and the
pub fn msl.kernel(name str, var str, body List[ast.Stmt], env Map[str, str]) msl.Kernel  ## Builds kernel `name` for `par for var in 0..n` with `body`. `env` maps each name the body may use
pub fn msl.kernel_fn(name str, f ast.FnDecl, var str, structs List[ast.StructDecl], fns Map[str, ast.FnDecl], into str) msl.Kernel [env]  ## Kernel `name` of function `f` run for each value of its parameter `var` (the `r` of
pub fn msl.kernel_decls(name str, f ast.FnDecl, var str, decls Map[str, Map[str, str]], fns Map[str, ast.FnDecl], prefix str, into str) msl.Kernel [env]  ## `kernel_fn` with the structs given as struct name to field name to AIL type, and the functions the kernel
pub fn msl.command(args List[str]) int [env fs io]  ## `ail gpu-msl FILE`: the kernel of each top-level `par for` in FILE, or why not (a development
pub fn msl.cost_of(f ast.FnDecl, var str, fns Map[str, ast.FnDecl], prefix str) ast.Expr  ## The cost of one thread of `f` (its parameter `var` is the thread number), as an expression over `f`'s parameters.
pub fn msl.cost_text(e ast.Expr) str  ## The cost expression as AIL text (`ail gpu-msl` prints it after a kernel).
```

trimmed to fit 2000 tokens (~669); dropped: private items
