# proc_operator_suffix_nofallback

Human view: `ms` is declared, but suffix matching is case sensitive and uses
the whole identifier run. `10MS` (wrong case) and `10msx` (longer run) do not
fall back to `ms`; each reports E4015. Exit code 1.
