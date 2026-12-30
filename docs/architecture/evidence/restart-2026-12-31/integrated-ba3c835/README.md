# Exact ba3c835 integration failed at optional garment fixture compilation

Exact source ba3c835df37c36e1d8165eae819f2858150da803,
tree d87641a8883be9d182ef92bf288e873cbf613f55. Actual CMake
configure exit0, 227 registered / 60 selected / 45 target names,
43 declared inputs incl25 whole Project directories. Actual native
build exit1: `native_original_garment_draft_fixture.cpp:6:10:
fatal error: json.hpp: No such file or directory`. No CTest, direct
native tests or Rust execution occurred. Actual failed log SHA-256
`cebb2f5be1a22f994a1803fe882ce3ac85079ec498b36ab05d170e9ae926f56b`;
raw failed runner receipt
`076c87d94f472d47e548404acee090a0733106078125908e2023232ab1debd0e`.

The one missing target-private system include is the already pinned
Ozz vendor JSON header directory. Exact isolated fixed source CMake
configure, both architecture guards and fixture C++ syntax-only test
all exit0; generated Ninja command now contains the exact same vendor
include. Reviewer/shared physical gate do not include JSON directly,
so no unnecessary changes. Existing optional CTest registration
retained. This is focused actual correction proof, not an integrated
pass; the corrected exact source must actually build and execute.

Exact isolated fixed configure log SHA-256
`5ee09ce5c1af3efe2631b8f6cd8f012a0c765a4af60b83658456728e54ec5436`,
generated fixture command list
`4a34b85563185494e9eca7041f57a87e75d0b5a41ca40767b60ba803001c6a85`,
status file
`44ab7d5b4dbf3ea8f998904c81e4d0656b65a5a1867a611ae88097c165d36676`.
Public compiler excerpt redacts workspace paths and normalizes trailing whitespace; raw log SHA above is retained unchanged.
