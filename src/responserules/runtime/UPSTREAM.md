# Response Rules runtime

Contains the seven translation units, private header, and VPC project for the
response-rules runtime, retaining original Valve notices. The runtime builds
against the existing Portal 2 headers without replacing them.

The three public response-rule headers match after newline normalization, and
the internal types header also matches. Differences in the response-system
header are forward declarations, the character-classification helper, and
printf annotations.

Local changes:

- The VPC project references `common/responserules/response_system.h` instead
  of the absent managed-editor copy.
- `CResponseSystem::ParseResponse` stops at EOF. Previously an included file
  ending in a response group looped indefinitely while reporting empty entries.
