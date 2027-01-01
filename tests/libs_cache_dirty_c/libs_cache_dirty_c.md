# libs_cache_dirty_c

The module dirty set follows resolved library includes. A changed file
returned by a route marks that file and its includer dirty, but not the other
route files, another library or a plain include. A changed default library
file marks that file and its includer dirty, but not unrelated includes.
