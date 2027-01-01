# compiler: scaffold

## scaffold
```
fn scaffold.valid(name str) bool
fn scaffold.lessons() List[str]  ## The lessons every agent session starts with (tool.new.3, ADR 1137). `ail mcp` sends the same lines as its
fn scaffold.agents_md() str  ## The agent kit (tool.new.3): at most 475 tokens, each tool with the situation it pays for.
fn scaffold.mcp_json() str  ## The MCP registration (tool.new.3): `ail mcp` on stdio.
fn scaffold.is_project() bool [fs io]  ## Whether the current directory holds an AIL project: a `.ail` file or `ail.pkg` (tool.new.5).
fn scaffold.here(agent bool) int [fs io]  ## `ail new .` (tool.new.5): writes `AGENTS.md` and `.mcp.json` into the current directory unless they exist.
scaffold.NEW_CAPS := "fs=.,fs=@tmp,env,clock,random"  ## The capabilities a new project starts with (tool.new.6): files under the project and the system temporary directories, the environment,
scaffold.USAGE := "usage: ail new [--tool|--web|--app] [--no-agent] NAME"
fn scaffold.extra_caps(kind str) str  ## The entries a starter adds to `NEW_CAPS` (tool.new.7).
fn scaffold.reach(name str, kind str) str  ## The line about what a new project may reach.
fn scaffold.package_name(name str) str  ## A package name holds no `-` (mod.pkg.2), so the directory `my-app` is the package `my_app`.
fn scaffold.app_line(name str, kind str) str  ## A windowed app also names what `ail package` builds (mod.pkg.14).
fn scaffold.manifest_text(name str, kind str) str  ## The `ail.pkg` of a new project (tool.new.1, tool.new.6).
fn scaffold.starter(kind str) (str, str)  ## The `main.ail` and `README.md` of a kind of project; the first program has no README.
pub fn scaffold.command(args List[str]) int [fs io proc]  ## The exit status of `ail new ARGS`.
scaffold.FIRST_MAIN := ...  ## Without a kind: a greeting and its test (tool.new.1).
scaffold.TOOL_MAIN := ...  ## `--tool`: a command-line tool that reads arguments and files.
scaffold.TOOL_README := ...
scaffold.WEB_MAIN := ...  ## `--web`: an HTTP service with routes.
scaffold.WEB_README := ...
scaffold.APP_MAIN := ...  ## `--app`: a window with controls (std.app).
scaffold.APP_README := ...
```
