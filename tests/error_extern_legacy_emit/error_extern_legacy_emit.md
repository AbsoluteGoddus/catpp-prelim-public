# error_extern_legacy_emit

Checks that the old form `extern "C"` (without parentheses) is rejected with
E2010 when emitted by a comptime macro or a block trait.
