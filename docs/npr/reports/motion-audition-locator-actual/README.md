# Actual SDL/Vulkan unsigned audition locator correction — 2026-12-31

Exact diagnostic: e7ec88771c609fa7afbbc27c12981d31f5136305 production objects, linked to a separately compiled corrected UI test driver. Driver now excludes the debug mouse indicator from the ImGui locate rectangle and independently asserts exact widget focus and exact typed bytes; it does not directly mutate the editor. Two inline read-only state accessors support this check. No acceptance threshold changed.

- Executable SHA-256: 0236ec906e4f822ea16d6adc2b33d2f019bc2a3d3d138ee699eda886a8d728, diagnostic compile/link EXIT 0.
- Diff SHA-256: 862fe007526014766a045053ec3fccf423de123b083fab9d724c5913245631b9.
- Held actual EXIT 0: f966d3cce0accfe06fdd9b5e759cb6ca22c51f6ca9f80c02ba2faa40bc58b961. Exact focus, typed path, digest, audition state, previous pose/matrices/pixels and 16 unchanged files while the newer solver differs.
- Original actual EXIT 3 REMAINS FAILED: bcaa0022433db4d9853dbdaee4181a63229d815cc3c0fb71860f76adc673c196. Focus and input load now pass, same-phase A/B, repeated B, static insertion/undo/redo/final undo, close pose/matrices/time pass. Last restoration of signed viewport pixel equality fails. Root cause under investigation; no relaxation.
- This is an isolated actual diagnostic, not a full build or replacement of the preserved mixed 276 receipt. No visual/art acceptance.
