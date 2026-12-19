# ADR 0012: settings are saved without risking the file

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md). It is an approved exception to
  parity with v1.3.0 and resolves PD-10.

## Context

v1.3.0 empties `config.json` before writing it, so an interruption can lose it. A
file with a syntax error or a byte order mark (BOM) is ignored, and the next save
overwrites it.

## Decision

1. Settings are written to `config.json.tmp`, flushed to disk and then put in place
   of `config.json`. If anything fails, the old file stays.
2. A file that cannot be read or understood still means default settings. Before the
   first save after that, it is copied to `config.json.damaged`, which replaces an
   earlier copy. If it cannot be copied, the save fails and the file is not touched.
3. A BOM at the start is skipped on load. Files are still written without it.
4. An empty file is not damaged: there is nothing to keep.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Keep several copies | They pile up in the folder of the program |
| `ReplaceFile` | Needs the old file to exist, so there would be two ways to save |
| Tell the user that the file is damaged | New texts in 8 languages for a rare case; the copy already avoids the loss |

## Consequences

- The format and place of `config.json` do not change.
- The folder must allow creating files, not only changing `config.json`.
- The uninstaller must consider the new files (PD-18, open).
- The Go implementation is not modified.

## Affected components

`core/settings_store`, `core/config` and `platform/config_file`.
