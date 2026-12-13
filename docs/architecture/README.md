# Fate Engine Architecture Workbench

This folder contains the current migration and Native Runtime planning records.

## Repository migration

- [Master file migration audit](./master-file-migration-map.md)
- [Master file-by-file inventory (CSV)](./master-file-migration-map.csv)
- [NPR PR #94 file migration decisions](./pr94-npr-file-migration-map.md)
- [NPR PR #94 file-by-file inventory (CSV)](./pr94-npr-file-migration-map.csv)

## Native Runtime

- [Native Runtime Demo vertical slice](./native-runtime-demo.md)
- [Native RHI selection record](./native-rhi-selection.md)

## Working rules

- No direct changes to `master` during the audit and Native Room spike.
- Preserve original source and commit history.
- Treat path-based file classifications as provisional until content, references, tests and runtime evidence are reviewed.
- Keep Unity as a compatibility/reference adapter until the Native Runtime independently passes the same required acceptance cases.
- Do not mark a component complete without build, runtime, functional and visual evidence.
