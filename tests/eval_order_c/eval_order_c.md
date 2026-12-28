# eval_order_c

Left-to-right evaluation order of calls, binary operators, assignments,
index and member expressions, and initializers. Each operand logs its value
through `mark`; both backends must print the same log.
