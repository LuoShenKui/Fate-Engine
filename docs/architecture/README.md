# Fate Engine Architecture Workbench

This folder contains the current migration and Native Runtime planning records.

## Repository migration

- [Master file migration audit](./master-file-migration-map.md)
- [Master file-by-file inventory (CSV)](./master-file-migration-map.csv)
- [NPR PR #94 file migration decisions](./pr94-npr-file-migration-map.md)
- [NPR PR #94 file-by-file inventory (CSV)](./pr94-npr-file-migration-map.csv)

## Native Runtime

- [2026-12-31 restart: current architecture and technical-art contract](./restart-native-architecture-contract.md)

- [Native 技术栈与模块边界](./native-tech-stack.md)
- [独立房间验收记录](./native-room-acceptance.md)
- [Native Runtime Demo vertical slice](./native-runtime-demo.md)
- [Native RHI selection record](./native-rhi-selection.md)
- [Native authored facial expression and blink](./npr-facial-presentation.md)
- [Native artist-directed hair light and silhouette](./npr-hair-art.md)

## Working rules

- No direct changes to `master` during the audit and Native Room spike.
- Preserve original source and commit history.
- Treat path-based file classifications as provisional until content, references, tests and runtime evidence are reviewed.
- Keep Unity as a compatibility/reference adapter until the Native Runtime independently passes the same required acceptance cases.
- Do not mark a component complete without build, runtime, functional and visual evidence.


[引擎实际完成度审计](engine-readiness-audit.md) 是 2026-12-14 历史基线；2026-12-31 重启后的当前边界和验收条件见 [架构与技术美术契约](restart-native-architecture-contract.md)。
