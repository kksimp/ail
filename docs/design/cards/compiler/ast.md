# compiler: ast

## ast
```
pub struct ast.Pos
pub ast.PRELUDE_LINE := 68719476736
pub fn ast.pos_key(ast.Pos) int
pub struct ast.Ident
pub struct ast.Program
pub struct ast.SourceFile
pub struct ast.Grant
pub struct ast.Generated
pub struct ast.Use
pub struct ast.ConstDecl
pub struct ast.GenericParam
pub struct ast.TraitDecl
pub struct ast.ImplDecl
pub struct ast.StructDecl
pub struct ast.Field
pub struct ast.EnumDecl
pub struct ast.Variant
pub struct ast.FnDecl
pub struct ast.Extern
pub struct ast.Contract
pub struct ast.Old
pub struct ast.Attr
pub enum ast.Within
pub struct ast.Owner
pub struct ast.Receiver
pub struct ast.Param
pub struct ast.TypeRef
pub enum ast.TypeShape
pub enum ast.Stmt
pub struct ast.SelectArm
pub enum ast.SelectOp
pub struct ast.Binder
pub enum ast.Else
pub enum ast.BinOp
pub enum ast.UnOp
pub enum ast.Expr
pub struct ast.ClosureParam
pub struct ast.MapEntry
pub struct ast.Branch
pub enum ast.CompKind
pub struct ast.CompFor
pub enum ast.Cond
pub enum ast.InterpPart
pub struct ast.FormatSpec
pub struct ast.Arg
pub struct ast.Arm
pub enum ast.Pattern
pub enum ast.Literal
pub fn ast.tail_else(ast.Expr, ast.Else) ast.Expr?
pub fn ast.expr_start(ast.Expr) ast.Pos
pub fn ast.key_body(ast.Arg) ast.Expr
pub struct ast.MethodCall
pub fn ast.method_calls(ast.FnDecl) List[ast.MethodCall]
pub fn ast.expr_names(ast.Expr, mut Set[str]) [mutates]
pub fn ast.stmt_names(ast.Stmt, mut Set[str]) [mutates]
pub ast.NARROW_VALUE := 1
pub ast.NARROW_WANTED := 2
pub fn ast.narrow_key(ast.Pos) int
pub ast.NARROW_FILE := 70368744177664
pub fn ast.narrow_program(ast.Program, int, mut Map[int, int]) [mutates]
pub fn ast.narrow_fn(ast.FnDecl, int, mut Map[int, int]) [mutates]
pub struct ast.ParScan
pub fn ast.new_scan() ast.ParScan
pub fn ast.lanes_target(List[ast.Stmt], str) str
pub fn ast.par_iter_ok(ast.Expr) bool
pub fn ast.pattern_binds(ast.Pattern, mut Set[str]) [mutates]
pub fn ast.scan_block(mut ast.ParScan, List[ast.Stmt], int) [mutates]
pub fn ast.select_heads(List[ast.SelectArm]) List[ast.Expr]
pub fn ast.select_bodies(List[ast.SelectArm]) List[List[ast.Stmt]]
pub fn ast.select_var(ast.SelectOp) ast.Binder?
pub fn ast.select_always_runs(List[ast.SelectArm]) bool
pub ast.YIELD := "yield"
pub fn ast.yield_stmt(ast.Expr, ast.Pos) ast.Stmt
pub fn ast.is_yield_callee(ast.Expr) bool
pub fn ast.yield_value(ast.Stmt) ast.Expr?
pub fn ast.has_yield(List[ast.Stmt]) bool
```

trimmed to fit 2000 tokens (~874); dropped: private items, doc comments, parameter names, members, contracts and examples (docs past their first sentence), fields, variants and test names
