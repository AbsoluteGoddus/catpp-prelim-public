# run_pointers_refs

Checks reference parameters (`i32&` swap) and a plain pointer (`&x`, `*p`
read and write): after the swap x is 4 and y is 3, then `*p = *p + y` makes
x 7, so the program exits with code 7.
