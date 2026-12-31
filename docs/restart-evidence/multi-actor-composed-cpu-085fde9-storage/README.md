# Exact 085fde9 composed CPU output preservation

Actual 085fde9 three selected CPU tests passed; final source phase SHA-256 `9b34ceb2ae095a6a8a207e75fde70106e2e5262a845d565377a653d12248c269`. One unique native executable (38,719,224 bytes, mode 0755, SHA-256 `727a032ad11b674b127302a6f9bfde00917e752ab6a9d5f7966238fa6e71d777`) was verified against older archive metadata (no exact same-name duplicate). It was compressed losslessly and fully decoded, with exact fresh restoration both temporary and independently durable. No live artifact was retired.

- Archive SHA-256: `f1552d90d20c4a5f1ef2f4ed59721b842639ca5d3b010dce652e10267727c6e2` (13,676,313 bytes).
- Embedded manifest SHA-256: `ee12683f32f1b60338d5169f943cb5d21a379858825414a691406364cca66060`.
- Temporary full/fresh proof SHA-256: `414bfd1bc887597c868e758a2d1731e1cd22bfde1365a3b09ec2cd3ab3e9f777`.
- Durable full/fresh receipt SHA-256: `66eff079f22f30c577fa5caf16da54ce410a6dd0e58715c727ecda6b554d9809`.
- Actual workspace before/after: 2,416,824,320/2,403,135,488 free bytes; tmp low-water 396,460,032 bytes; only exact redundant tmp compressed allocation removed after durable full/fresh re-verification: 13,676,544 bytes. Both guards respected.

Independent QA re-streamed the durable archive, checked embedded manifest and exact live hash and reported PASS. Preserve source, actual original phase receipt, archive and manifest. Restore only into a new explicit fresh location with exact stream path/mode/size/SHA verification. This preserves the actual CPU evidence, not a new renderer, final cloth surface residual, multi-Project, art or product acceptance.
