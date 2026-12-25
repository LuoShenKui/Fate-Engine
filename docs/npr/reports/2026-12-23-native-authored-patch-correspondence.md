# V08-N11 native DCC patch correspondence

The failed automatic triangle mapping at V08-N10 was a real topology
correspondence issue: the physical authored cage was already exact and
contacts were zero, but high-resolution source edges compressed by more
than the .5 render-strain gate. Rather than keep tuning distance
heuristics, a new opt-in signed authored mapping lets a DCC provide
explicit source vertex correspondences against shared triangle or
quadrilateral patches. Each patch carries its corner indices and
topology-adjacent signed tangent/vertical point pairs. The local-frame
residual preserves the original fine geometry. Source IDs must exactly
cover the garment, seam duplicates retain the same coordinates, patch
triangles must exist in the physical mesh, derivative pairs must be
adjacent, and degenerate or out-of-range mapping fails transactionally.
The existing automatic and periodic-grid modes remain unchanged.

Actual synthetic CPU checks: 432 source vertices, 144 shared explicit
quad patches, exact byte-for-byte automatic grid mapping at bind and
controlled deformation; an independent arbitrary triangle mesh proves
authored barycentrics, rigid transformation and duplicate UV-seam
consistency. Invalid duplicate/coordinate/topology/derivative values
and collapsed runtime frames fail without changing the submitted
output. Actual real CC0 Shino asset, using original native project
loader: 742 render vertices, 144 explicit patches, original automatic
grid bind and independently deformed cage mapped bytes EXACT. The
DCC author input file is compact 138793 bytes. The actual direct
material profile SHA256:
c618b76efcc18fe5cd88333689e2f97dc84fd9fd573e91ce1c7f4a202df58a9a.
Actual original Native Runtime 360 jump / 168 ordinary / 168 sprint
each exactly reproduce all original selected periodic/automatic
dynamic traces and all 12 actual raw captured frame SHA. Character
skin, motion, physics, camera, cloth cage and final submitted high
resolution mesh remain identical; zero final body/hand contacts, no
artificial hem, max mapped strain .456450/.457690/.469761 below .5.

Actual source-bound authoring API integration confirms signed DCC cage
import, two modes mutually exclusive, real Jolt initialization, rejected
bad/escaping/stale/no-op and rejected preview, cold reopen, restore
automatic material profile. No other signed project attributes or
dependencies are modified. Actual GUI and independent package evidence
are recorded separately from the source and CPU evidence. Physical
device, real audio, arbitrary layered cloth and final artistic acceptance
remain separate.

Actual original SDL/ImGui editor: imported the signed author cage,
saved only the one material revision, cold reopened with visible
"DCC correspondence: 144 patches, 742 source coordinates", actual
Play/Stop, restored automatic profile. All 117 original Project
and dependency files restored byte-exact. Saved material:
ce880fcfaf174718d36b062f8c2b121599bd1fd7f42e842556b9a73d686bcf4a,
saved GUI descriptor:
7726f355714cc69ebe25041c80730c65c2d53e2cd55e94c59b427d4b425da38a.
Linux Release full CTest: 152/152, 76 graphics and 6 review, 0 failure,
disabled or skipped, 388.25 seconds.

Independent 49-file package from the actual GUI save, with source directory hidden and external author JSON omitted, exactly reproduces all three full traces and 12 actual raw SHA per mode; strict body/hand contact zero.
