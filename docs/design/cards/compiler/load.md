# compiler: load
tests: 1 (`ail test` lists them)

## load
```
pub load.AUTO_ROUNDS := 5  ## Rounds of fix-and-check before the check reports what is left (fix.apply.2).
pub fn load.auto_fix_on(bool) bool [env]  ## Whether certain fixes are applied: not with `--no-fix`, nor when `AIL_FIX` is `0`
pub fn load.has_sure_fix(List[load.Shown]) bool  ## Whether an error in `found` has a certain first fix.
pub fn load.auto_fix(List[ast.SourceFile], List[load.Shown], str, bool) int [fs io]  ## Apply the certain first fix of each error in `found` (a check's diagnostics, at
pub fn load.certain_rounds(str, str) int [clock env fs io proc]  ## The certain fixes in the module files of the program rooted at `file`, round after round (at
pub struct load.LoadCache
pub fn load.new_cache() load.LoadCache
pub fn load.load_cached(str, str, Map[str, str], mut load.LoadCache) load.Loaded ! load.LoadError [clock env fail fs io mutates proc]  ## `load_with`, keeping what may be kept in `cache`.
pub fn load.effects_command(List[str], str) int [clock env fs io proc]
pub fn load.fix_command(List[str], str) int [clock env fs io proc]
pub struct load.Repair  ## What `check --fix` did (fix.check.1): the rules of the fixes applied, in order, and
pub fn load.fixed_line(List[str]) str  ## `fixed 3: expr.if.1, expr.name.1 x2` (fix.check.1): the rules in first-seen order with a count when more than one.
pub fn load.repair(str, str) load.Repair [clock env fs io proc]  ## Fixes `path` to a fixed point as `ail fix` does, writing it and printing nothing (fix.check.1).
pub fn load.header_command(List[str], str) int [clock env fs io proc]
pub fn load.c_header(ast.Program, str) str  ## The header text for the exported functions of `prog`, in source order.
pub load.FILE_LINES := 1048576  ## Each file's lines are numbered from a multiple of this (modules.rs).
pub load.PRELUDE_LINE := ...  ## Lines from here on belong to the prelude and the standard types.
pub error struct load.LoadError  ## Why a program can't be loaded: a file that can't be read, or no files.
pub struct load.Loaded  ## A loaded program with the diagnostics its loading found.
pub fn load.load(str, str) load.Loaded ! load.LoadError [clock env fail fs io proc]  ## Read the program at `arg`, a file or a package directory, with every module
pub fn load.load_derived(str, str, Map[str, str]) load.Loaded ! load.LoadError [clock env fail fs io proc]  ## `load`, with the texts the program's own derive generators wrote, by
pub fn load.load_with(str, str, Map[str, str]) load.Loaded ! load.LoadError [clock env fail fs io proc]  ## `load` with the text of some files given instead of read from disk, by
pub fn load.module_file(str) bool  ## Whether the file `name` of a directory is part of its module (mod.unit.1): a hidden one, as an editor or `ail test`
pub fn load.one_pass(load.Loaded, List[load.Shown], List[load.Shown]) List[load.Shown]  ## The checker's errors in `semantic` that survive the errors in `broken` (both
pub fn load.prove_command(List[str], str) int [clock env fs io proc]
pub struct load.Shown  ## One diagnostic ready to print, from the loader's or the checker's.
pub fn load.shown_syntax(syntax.Diag) load.Shown  ## A syntax or loading diagnostic.
pub fn load.shown_check(check.Diag) load.Shown  ## A checker diagnostic.
pub fn load.locate(List[ast.SourceFile], ast.Pos) (str, ast.Pos)  ## The file path and in-file position of `at`.
pub fn load.std_warning(List[ast.SourceFile], load.Shown) bool  ## A warning in a standard module's file (`<std>/...`): the program's author cannot act on it, so
pub fn load.report(List[ast.SourceFile], List[str], List[load.Shown], bool) str  ## Report `diags` for the program `files` (sources `texts`, one per file):
pub fn load.report_next(List[ast.SourceFile], List[str], List[load.Shown], bool) str  ## `report` for `ail check` (check.out.2): each error also says what to run next.
pub fn load.std_module_names() List[str]  ## The standard modules written in AIL, by import path (`std.fs`), for tools that list
pub load.IMPLICIT_STD := ...  ## The modules of std.use.1's index that are written in AIL: the name a file
pub fn load.is_implicit_use(ast.Use) bool  ## Whether `u` is an import the loader added (std.use.4), not a written one.
pub fn load.may_name_std(str) bool  ## Whether `text` may name one of the implicit modules, `NAME.`: the cheap
pub fn load.std_mentions(List[syntax.Token], str) List[int] [fs io]  ## The rows of `IMPLICIT_STD` that one file's tokens name as `NAME.MEMBER`
pub fn load.implicit_uses(List[int], int) List[ast.Use]  ## One implicit import per row of `rows`, at column 0 of `line`, the first
pub fn load.keep_implicit(List[ast.Use], List[ast.Use], int) List[ast.Use]  ## The implicit imports of `wanted` that no written import of their file
pub fn load.module_dir_name(str) bool  ## Whether a directory named `name` can hold a module: `use a.b` names directories by identifiers (mod.use.1), so
pub fn load.unimported(load.Loaded, str) List[str] [clock env fs io proc]  ## The modules of the package at `dir` that `loaded` left out, as import paths (`a.b`) in path order.
pub fn load.load_whole(str, str, Map[str, str], List[str]) load.Loaded ! load.LoadError [clock env fail fs io proc]  ## `load_derived` of the package at `arg` with the modules `extra` (`unimported`) and what they import.
```

trimmed to fit 2000 tokens (~1826); dropped: private items, doc comments, parameter names, members, contracts and examples (docs past their first sentence)
