# Actual read-only selective append diagnostic — first reporting error

Separate fresh Blender 4.3.2 no-autoexec/background one-thread process,
no source geometry output, no linked temporary source scene, no save or
render. Both exact official and Base input SHA-256 reverified unchanged.
Diagnostic script SHA
`20027461d0aacc3151c714d87eedf65a49f60e568cca58a87736f13d888c110b`;
raw diagnostic log SHA
`ccf22772f7b73cf4c022a6d9871a9a644abc6914bf143abed90922c49ebc3a6a`.

**Actual diagnostic EXIT2** at reporting line:
`TypeError: '<' not supported between instances of 'Object' and 'Object'`
from sorting `set(chosen)-actual_names`. The Blender library append
context mutates the exact list assigned to `dst.objects` from requested
strings to actual Object references. Original screen had compared
returned object name strings against that same mutated list, causing
false name-inventory mismatch before measurement.

This demonstrates the concrete list alias/type bug, but does not yet
establish any actual requested-name-to-returned-object mapping count
or parent closure because reporting stopped. Do not treat it as a
successful inventory or geometry screen. No guessed rename/alias.
Narrow source fix: preserve separate immutable tuple of original
requested strings, assign a separate destination list, check equal
length and exact each requested name/returned Object identity in
independent ordered mapping, distinct objects and unchanged parent
closure. No coordinate/rig/weight/fit or source mutation. Actual
corrected metadata mapping check and geometry retry remain separately
authorized; first screen/diagnostic failures retained.
