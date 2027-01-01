# gen_u_shared_mod_c

Checks that a generic function and a generic struct in an included file work
through `helper::` paths with an unqualified local type argument, using AetherC.

Command: `run --backend c`. Expected exit code 7.
