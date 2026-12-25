# static_root_wrong_path

Checks that the old file-stem path for a `@static_root: true` module is not
accepted: `stack::libAether::TL::...` must fail with an unknown-name error
(exit code 1).
