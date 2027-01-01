# combined_dump

Checks that `catpp check --emit ast --emit tokens -o <file>` writes both dumps into the one
given file, tokens first and then the AST, with section headers between them.
