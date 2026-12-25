# static_root_ok

Checks that `@static_root: true` in a top-level module replaces the file's
implicit root module: `rootmod::answer` resolves, and items outside the module
stay under the file stem (`static_root_ok::other::bump`). Exits 0.
