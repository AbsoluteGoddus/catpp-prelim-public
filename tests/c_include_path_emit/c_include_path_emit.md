# c_include_path_emit

Checks that a quoted `@c_include` emits the real header relative to the
generated C directory (`tests/c_include_path_emit`), not relative to the
including source file (`tests/c_include_path_emit/sub`) and not an absolute
build-machine path.
