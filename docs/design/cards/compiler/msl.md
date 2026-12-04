# compiler: msl

## msl
```
pub struct msl.KParam  ## One kernel argument, in buffer order: `kind` is `in` or `out` (a list; `ty` its element type),
    pub name str
    pub kind str
    pub ty str
pub struct msl.Kernel  ## A kernel, or why there is none.
    pub ok bool
    pub why str
    pub source str
    pub params List[msl.KParam]
pub fn msl.type_name(t ast.TypeRef) str  ## The AIL type as written, `float`, `List[float]`.
pub fn msl.kernel(name str, var str, body List[ast.Stmt], env Map[str, str]) msl.Kernel  ## Builds kernel `name` for `par for var in 0..n` with `body`. `env` maps each name the body may use
pub fn msl.kernel_fn(name str, f ast.FnDecl, var str, structs List[ast.StructDecl], fns Map[str, ast.FnDecl]) msl.Kernel [env]  ## Kernel `name` of function `f` run for each value of its parameter `var` (the `r` of
pub fn msl.kernel_decls(name str, f ast.FnDecl, var str, decls Map[str, Map[str, str]], fns Map[str, ast.FnDecl], prefix str) msl.Kernel [env]  ## `kernel_fn` with the structs given as struct name to field name to AIL type, and the functions the kernel
pub fn msl.command(args List[str]) int [env fs io]  ## `ail gpu-msl FILE`: the kernel of each top-level `par for` in FILE, or why not (a development
```

trimmed to fit 2000 tokens (~440); dropped: private items
