# compiler: pkg

## pkg
```
pub struct pkg.AppLine
pub fn pkg.command(List[str]) int [clock env fs io proc]  ## Run `ail pkg ARGS`; the exit status: `update`, or `app` (mod.pkg.14).
pub pkg.GC_VALUES := ...  ## The two values of the key and of `ail build --gc` (mem.gc.11).
pub fn pkg.gc_choice(str, str) str [fs io]  ## The collector a build of `file` (a `.ail` file or a package directory) uses when `flag`
pub pkg.LOCK := "ail.lock"  ## The lockfile's name (mod.pkg.8).
pub struct pkg.Options  ## How the command that loads the program treats fetching and the lock.
pub fn pkg.options() pkg.Options [env]
pub struct pkg.Entry  ## One `ail.lock` line: `dep NAME git URL rev|tag PIN commit SHA`.
pub struct pkg.Lock  ## The lock as read, and the entries this load used.
pub fn pkg.read_lock(str) pkg.Lock [fs io]  ## Read `ail.lock` in `root`.
pub pkg.LANG_MAJOR := 0  ## The language version this compiler implements: `ail MAJOR.MINOR` in a manifest names one (mod.pkg.10).
pub pkg.LANG_MINOR := 2
pub fn pkg.lang_version() str  ## `0.2`, the version text of this compiler's language.
pub pkg.CAPABILITIES := ...  ## The capabilities `caps` can grant (eff.cap.1).
pub struct pkg.Source  ## A `git` dependency's source: `git URL` and its `rev` or `tag` pin (mod.pkg.6).
pub struct pkg.Dep
pub struct pkg.Manifest
pub struct pkg.Parsed
pub fn pkg.newer_than_compiler((int, int)) bool  ## Is version `parts` newer than this compiler's language (mod.pkg.11)?
pub fn pkg.parse(str) pkg.Parsed  ## Parse a manifest (mod.pkg.2-3, mod.pkg.6).
pub fn pkg.tree_version(str) str [fs io]  ## The language version a tree declares: its `ail.pkg`'s `ail` line, or this compiler's own when there
pub fn pkg.migrate_command(str) int [fs io]  ## The exit status of `ail fix --migrate [DIR]`: 2 for a version newer than this compiler, else 0 with
pub pkg.MANIFEST := "ail.pkg"  ## The manifest's file name (mod.pkg.1).
pub struct pkg.Packages  ## Every package of a program: the root package (named `""`) and its
pub struct pkg.Target  ## What an import path written in some module names.
pub fn pkg.read(str) pkg.Packages [clock env fs io proc]  ## Read the manifest at `root`, if any, and every path dependency's.
pub fn pkg.read_with(str, pkg.Options) pkg.Packages [clock env fs io proc]  ## `read` with explicit fetch and lock options (`ail pkg update`).
pub fn pkg.update(pkg.Packages, List[str]) (List[str], List[syntax.Diag])  ## The lines `locked NAME COMMIT` of the dependencies resolved, or the
```

trimmed to fit 2000 tokens (~900); dropped: private items, doc comments, parameter names, members, contracts and examples (docs past their first sentence)
