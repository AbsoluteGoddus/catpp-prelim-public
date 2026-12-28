# apex_a14_slice2_c

APEX slice 2 (AetherC): negation keeps the operand's consumed span for fixed and
numeric operands; integer types accept their full signed minimum and `umax`
range, and `int` uses `umax` for non-negative and `imax` for negative tokens.
