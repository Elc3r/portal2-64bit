# Response Rules runtime

Imported from the local `cstrike15_src/responserules/runtime` checkout. It has
no Git metadata; `upstream.json` records SHA-256 hashes of the original files.
Only the seven translation units and private header selected by its VPC project
were imported, together with that project. Original Valve notices are retained.

The three public response-rule headers match this repository after newline
normalization. The internal types header also matches; differences in the
response-system header are forward declarations, the character-classification
helper and printf annotations. The runtime builds against the existing Portal 2
headers, without replacing them.

Local changes:

- The VPC project lists the existing `common/responserules/response_system.h`
  instead of the absent managed-editor copy.
- `CResponseSystem::ParseResponse` stops at EOF. Previously an included file
  ending in a response group looped indefinitely while reporting empty entries.
  The standalone fixture ends its responses include in exactly this way.

Build and test commands, configuration staging and the limits of server startup
validation are documented in `external/vpc/README.md` at the repository root.
