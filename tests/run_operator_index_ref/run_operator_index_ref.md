# run_operator_index_ref

AetherC end-to-end test for `operator[]` that returns a reference. It reads and
writes elements through `p[i]`, compound assignment, a pointer to `p[0]`, and a
local reference `i32& q = p[1]`. It prints `index ref ok` and exits 0.
