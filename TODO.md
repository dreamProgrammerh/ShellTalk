# TODO & Ideas

## Invalid Protocol lines

Wrapper scans stderr line by line: logs non-`NN|` lines until the first `NN|`
match (start of protocol), reads protocol lines until a line breaks the pattern
(end of protocol), then logs the rest as normal stderr.

This solves a real problem: currently using shelltalk means you can't use stderr
for normal program output, everything is flushed as protocol and exit must be
non-zero. With the scanner, stderr stays usable alongside shelltalk. The scan is
cheap since the wrapper already reads stderr line by line.

**Rating**:
  genuinely useful, biggest user-facing improvement of the remaining items.

## Protocol End

Add stop opcode `000|N` where N is an exit code. When a wrapper encounters this
line it stops processing and returns N (or 0 if N is empty). Everything after
this line is logged to stderr as regular output.

**Rating**:
  agree, niche and isn't harmful, clear semantics, low risk. Hold until there's a
  real use case.
