# compiler: fmt
tests: fmt.fmt.fills_a_list_of_numbers_to_the_line_width, fmt.fmt.fills_only_lists_of_numbers, fmt.fmt.keeps_the_space_before_a_variadic_dots, fmt.fmt.no_trailing_comma_after_a_last_argument_ending_in_return

## fmt
```
pub fn fmt.command(args List[str]) int [fs io]
pub fn fmt.diff(path str, old str, new str) str  ## A unified diff of `old` against `new`, labelled with `path`; empty when equal.
pub struct fmt.Formatted  ## The result of `format`: `status` 0 is done and `text` is the canonical
    pub status int
    pub text str
    pub diags List[syntax.Diag]
    pub why str
pub fn fmt.format(original str) fmt.Formatted  ## The canonical form of `original`. Inside a method or an invariant a bare member
```

trimmed to fit 2000 tokens (~237); dropped: private items
