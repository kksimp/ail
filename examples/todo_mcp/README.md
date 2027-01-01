# An agent tool: find TODOs

An MCP server with one tool, `find_todos`, which lists the TODO and FIXME comments under a
directory. MCP is the protocol coding agents use to call tools.

```sh
./ail run examples/todo_mcp          # a session on the files in sample/
./ail run examples/todo_mcp serve    # speak MCP on standard input and output
```

Output of the first:

```text
> {"jsonrpc":"2.0","id":1,"method":"tools/list"}
< {"jsonrpc":"2.0","id":1,"result":{"tools":[{"name":"find_todos","description":"List TODO and FIXME comments under a directory.","inputSchema":{"type":"object","properties":{"dir":{"type":"string"}},"required":["dir"]}}]}}
> {"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"find_todos","arguments":{"dir":"sample"}}}
< {"jsonrpc":"2.0","id":2,"result":{"content":[{"type":"text","text":"billing.ail:5: # TODO: skip items that were refunded\nnotes.md:3: FIXME: the upgrade steps are out of date."}],"isError":false}}
```

To give it to Claude Code, build it once and register the program:

```sh
./ail build examples/todo_mcp/main.ail -o todos
claude mcp add todos -- "$PWD/todos" serve
```
