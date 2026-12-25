# ast_agent

Checks that `catpp --dAST --dFormat=agent` writes the agent AST view (JSON
Lines, one node per line with id, kind, span, parent and children) to
`<stem>.ast.txt` with exit code 0.
