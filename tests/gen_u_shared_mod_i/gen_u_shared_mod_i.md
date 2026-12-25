# gen_u_shared_mod_i

Checks that a generic function and a generic struct in an included file work
through `helper::` paths with an unqualified local type argument, using the interpreter.

Command: `-g the interpreter --run`. Expected exit code 7.
