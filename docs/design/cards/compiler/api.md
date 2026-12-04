# compiler: api

## api
```
pub fn api.ask_command(List[str], str) int [clock env fs io proc random]  ## `ail ask PROGRAM QUESTION...`; the exit status: 0 answered, 1 nothing
pub fn api.estimate_tokens(str) int  ## A cheap token estimate (api.card.3): a run of letters or digits costs one
pub fn api.card_command(List[str], str) int [clock env fs io proc]  ## `ail api --card ...`; the exit status.
pub fn api.card_topic_command(List[str]) int [env fs io]  ## `ail card ...`: 0 printed, 1 nothing known by that topic, 2 an error.
pub fn api.context_command(List[str], str) int [clock env fs io proc]  ## `ail context PROGRAM SYMBOL [--budget N] [--json]`; the exit status: 0 the
pub fn api.public_decls(ast.Program, api.Facts, bool) List[api.Decl]  ## The public declarations of `prog` (api.diff.2).
pub fn api.render_diff(str, str, List[api.Decl], List[api.Decl], bool, int) (str, int)  ## The report of `a` (OLD) against `b` (NEW), and how many declarations
pub fn api.diff_command(List[str], str) int [clock env fs io proc random]  ## `ail api --diff ...` with its arguments after `--diff`; the exit status:
pub fn api.errors_command(List[str], str) int [clock env fs io proc]
pub fn api.find_command(List[str]) int [env fs io]  ## `ail ask std ...` (api.find.1-5).
pub fn api.lookup_command(List[str]) int [env fs io]  ## `ail ask WORDS...` with no program (api.ask.9): one name is `ail ask std NAME`; several words are the how-to
pub fn api.how_command(List[str]) int [env fs io]  ## `ail ask how WORDS...` (api.find.6): the best-matching entry of `docs/how-to.md`
pub struct api.Impact  ## What an edit touches.
pub struct api.EffectChange
pub fn api.impact_between(load.Loaded, check.Analysis, load.Loaded, check.Analysis) api.Impact  ## What changed between `old` and `new` can reach (api.impact.1-3).
pub fn api.impact_text(api.Impact) str  ## The impact as text lines (api.impact.4).
pub fn api.impact_json(api.Impact) str  ## The impact as a JSON object (api.impact.4).
pub api.API_VERSION := 1  ## The version of the output shape (api.out.1).
pub enum api.Form  ## How the outline is written.
pub struct api.Facts  ## What the checker knows about the program, besides its declarations.
pub fn api.outline(ast.Program, api.Facts, str, api.Form, bool) str  ## The outline of `prog` for the file `path`, in `form`; `symbols` and
pub fn api.outline_expanded(ast.Program, api.Facts, List[str], str, api.Form, bool) str  ## `outline` with `--expanded` (ct.gen.4); `texts` are the program's file sources.
pub fn api.package_outline(ast.Program, api.Facts, str, api.Form, bool) str  ## The outline of the package `dir` in `form`.
pub fn api.package_command(str, api.Form, str, bool) int [clock env fs io proc]  ## `ail api DIR`; the exit status.
pub fn api.visible_locals(List[check.LocalFact], List[str], int, int) List[check.LocalFact]
pub fn api.query_command(List[str], str) int [clock env fs io proc]  ## `ail api --locals|--type|--refs [DIR] FILE LINE COL [--pretty]`; the exit
pub struct api.Ref  ## One use: the id of the declaration and where the name is written.
pub fn api.references(ast.Program, Map[int, str], Map[int, str], bool) List[api.Ref]  ## Every reference in `prog`, by position then id, without the prelude and
pub struct api.Found  ## Every reference of `prog` unsorted, without the prelude, and the value
pub fn api.pos_key_of(ast.Pos) int  ## The key `Found.literal_uses` and `Found.literal_names` hold for `p`.
pub fn api.collect_refs(ast.Program, Map[int, str], Map[int, str]) api.Found
pub fn api.review_command(List[str], str) int [clock env fs io proc random]  ## `ail review ARGS`; the exit status: 0 the report was printed, 1 with `--deny-new`
pub fn api.semantic_diff_command(List[str], str) int [clock env fs io proc random]  ## `ail diff ARGS`; the exit status: 0 when nothing changed, 1 when something did, 2 for an error.
```

trimmed to fit 2000 tokens (~1405); dropped: private items, doc comments, parameter names, members, contracts and examples (docs past their first sentence)
