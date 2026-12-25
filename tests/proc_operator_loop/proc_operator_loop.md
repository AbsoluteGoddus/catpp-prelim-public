# proc_operator_loop

Human view: an `operator->` chain returns its own type forever and never reaches
a pointer. The compiler reports E4007 about the loop and exits 1.
