# Amendment 002: Command line help and git setup

**Amends:** section 20 (Command line and tooling). Where the two disagree on these points, this amendment applies.

## Help
`catpp help <command>` shows help for that command: what it does, its arguments and options, and an example. An unknown command name is an error that lists the commands. `catpp help` alone shows the short overview.

## Git
`catpp` has no git commands of its own. Daily version control stays with git.

- `catpp new` and `catpp init` create a git repository and a `.gitignore` for build output. No repository is created inside an existing one, and `--no-git` skips both.
- `catpp add` and `catpp update` use git to fetch libraries.
- A `catpp publish` that checks for committed work and tags the version, without pushing on its own, is **(speculative)**.
