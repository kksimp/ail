# compiler: (root)
entry: main in main.ail

## (root)
```
fn main() ! [clock env fail fs io net proc random]
    fails with JsonError | fs.IoError
STANDALONE_HELP := ...
fn standalone_root() str [env fs io]
fn standalone(List[str]) [env fs io proc]
fn lanes_command(List[str]) int [clock env fs io proc random]
fn prove_lanes_command(List[str]) int [clock env fs io proc random]
PERF_USAGE := "usage: ail perf FILE [ARGS...] | ail perf --explain FN FILE"
struct PerfLine
    path str
    line int
    kind str
    text str
fn perf_command(List[str]) int [clock env fs io proc random]
fn perf_par(check.ParRow) str
BUILD_USAGE := ...
fn positive(str) bool
fn fwd(str) str [env]
fn host_target() str [env io proc]
fn build_cli(List[str]) [clock env fs io proc random]
fn copies_command(str, bool, bool) int [clock env fs io proc random]
fn compiler_dir() str [env io]
fn compile_to(str, str, str, str, str, bool, str) [clock env fs io proc random]
fn cache_store(str, str, str, str, str, bool, str) [clock env fs io proc random]
fn cached_copy(str, str, str) bool [fs io]
fn compile_fresh(str, str, str, str, str, bool, str) [clock env fs io proc random]
fn lower_fresh(str, str, str, bool, str, str) mir.Module [clock env fs io proc random]
fn lower_given(str, str, str, str, str) !mir.Module [clock env fail fs io proc random]
    fails with fs.IoError
fn build_hex(str, ast.Program?, str, str) !str [clock env fail fs io proc random]
    fails with fs.IoError
IMAGE_NOTE := "image\tdump"
fn image_on(str) bool [env io proc]
fn image_link(mut mir.Module, str, str) List[u8] [clock env fs io mutates proc random]
fn image_exe(codegen.Image, str, str, List[u8]) List[u8]
fn image_make(codegen.Image, str, str) List[u8] [clock env fs io proc random]
fn image_none(str) List[u8] [env io]
fn image_list(bytes) List[u8] [env io]
fn finish_build(mut mir.Module, str, str, str) [clock env fs io mutates]
fn write_exe(bytes, str, str) [fs io]
fn check_dump(str, bool) ! [env fail fs io]
    fails with JsonError | fs.IoError
fn runtime(str, str) !ast.Program [clock env fail fs io proc]
    fails with fs.IoError
fn runtime_with(str, str, str, str) !ast.Program [clock env fail fs io proc]
    fails with fs.IoError
fn runtime_gc(str, str, str, str, str) !ast.Program [clock env fail fs io proc]
    fails with fs.IoError
fn source_text(str) !str [fail fs io]
    fails with fs.IoError
fn imported_text(str, str, str) str [env fs io]
fn executable_hex(mut mir.Module, str, str) str [clock env io mutates]
fn executable_bytes(mut mir.Module, str, str) bytes [clock env io mutates]
fn executable_list(mut mir.Module, str, str) List[u8] [clock env io mutates]
fn runtime_syntax(str, str) [io]
fn lower_file(str, ast.Program?, str) !mir.Module [clock env fail fs io proc random]
    fails with fs.IoError
fn lower_file_with(str, ast.Program?, str, str) !mir.Module [clock env fail fs io proc random]
    fails with fs.IoError
fn lower_file_mode(str, ast.Program?, str, str, str) !mir.Module [clock env fail fs io proc random]
    fails with fs.IoError
fn finish_lowering(mut mir.Module, bool) [clock env io mutates]
fn lower_file_sources(str, ast.Program?, str, str, str) !mir.Module [clock env fail fs io proc random]
    fails with fs.IoError
PROOF_MAX_BYTES := 1500000
fn par_keys(str, str, int) Set[str] [clock env fs io proc]
fn parallel_on() bool [env]
fn proven_loop_keys(str, str) Set[str] [clock env fs io proc]
fn mentions_prelude(List[mir.Source]) bool
fn std_file(str, str) str
fn derive_builtin(List[mir.Source]) List[mir.Source] [io]
fn derive_user(List[mir.Source], ast.Program?, str) List[mir.Source] [clock env fs io proc random]
fn run_generators(List[mir.Source], List[derive.Job], ast.Program?, bool) List[str] [clock env fs io proc random]
fn documented(List[mir.Source]) List[ast.Program]
fn derive_failure(str) str
fn remove_quietly(str) [fs io]
fn user_main_renamed(mir.Source) mir.Source
fn user_derive_texts(load.Loaded, str) Map[str, str] [clock env fs io proc random]
fn derived_source(str, str, List[str]) mir.Source [io]
fn uses_regex(ast.Program) bool
fn uses_ui(ast.Program) bool
fn mentions_ui(str) bool
fn parse_source(str, str) !mir.Source [fail fs io]
    fails with fs.IoError
fn parse_module(str, List[str]) !List[mir.Source] [fail fs io]
    fails with fs.IoError
fn prelude_generic_names() Set[str]
fn parse_text(str, str, str) mir.Source [io]
PRELUDE_GENERIC := ...
fn parse_with(str, str, str, Set[str]) mir.Source [io]
fn parse_aliased(str, str, str, Set[str], Set[str]) mir.Source [io]
CACHE_KEEP := 64
fn cache_dir() str [env]
STAMP_FILES := 4000
STAMP_BYTES := 33554432
struct Stamp
    lines List[str]
    files int
    bytes int
    capped bool
    over bool
fn tree_stamp(str, str, bool) str? [fs io]
fn stamp_tree(mut Stamp, str, str, int) [fs io mutates]
fn sched_points() bool [env]
fn exe_ext(str) str
fn build_knobs() str [env]
fn dep_stamp(str) str? [fs io]
fn cache_key(str, str, str, str, bool, str) str? [env fs io]
fn own_build() str [env fs io]
fn cache_touch(str) bool [clock fs io]
fn cache_trim(str, str) [clock fs io]
fn cli_prepare(str) str [clock env fs io proc random]
fn cli_prepare_with(str, str, str, bool) str [clock env fs io proc random]
fn cli_prepare_cmd(List[str]) [clock env fs io proc random]
fn cli_run(List[str]) [clock env fs io proc random]
fn chop(str) str
fn load_dump(List[str]) [clock env fs io proc]
fn check_cmd(List[str]) [clock env fs io proc random]
fn api_syntax(List[str]) [clock env fs io proc]
fn api_cmd(List[str]) [clock env fs io proc random]
```

trimmed to fit 2000 tokens (~1970); dropped: private items, doc comments, parameter names
