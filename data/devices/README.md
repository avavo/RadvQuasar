# Device test index

The public distribution retains curated results and reviewed derivatives. Raw device captures remain private. See [public distribution](../../PUBLIC_DISTRIBUTION.md).


Latest device evidence: [DXVK 3.2.1 / VKD3D-Proton 3.2 capability probes](SM-S926B/2026-12-13-dxvk-vkd3d-compatibility/README.md)
on the Galaxy S24+ (SM-S926B), using the exact Quasar v0.4.9M library. The
minimum capability gates pass on Quasar RADV with `QUASAR_BCN=1` and
`QUASAR_RAM=1`. These probes do not execute DXVK, VKD3D, CTS or a game.

There is no v0.4.9M or v0.4.9N RDR2 gameplay result in the device records. The
latest RDR2 reset evidence is for v0.4.9h/i and the v0.4.9k BO-lifetime
candidate was not tested in RDR2. See the [current comparison](../../docs/investigations/rdr2-reinicio-jim-20261212.md)
and [FauxVkTest results](../../docs/investigations/faux-comparacao-20261212.md).

Older device sessions are version-bound historical evidence. For example,
the 14 October [final parity session](SM-S926B/2026-10-14-parity-final/README.md)
has 33 PASS records, eight exact native pairs and two SKIP results. The earlier
[232 BC1–BC3 pairs](../../docs/investigations/bc123-review-20261014.md) came
from a different binary.

| Device | Historical evidence |
| --- | --- |
| SM-S926B | [BCn geom8: 540/540](SM-S926B/2026-10-05-bcn-0030-28/RESULTS.md), [performance/perf1](SM-S926B/2026-10-05-performance-0031-29/RESULTS.md), [RDR2/0029](SM-S926B/2026-10-05-rdr2-dispatch-26/RESULTS.md) |
| SM-S721B | [0023 received](SM-S721B/2026-10-03-gtasa-hang/RESULTS.md) |

Earlier snapshot: [geom3 experimental](SM-S926B/2026-10-04-geom3-bcn-19/RESULTS.md)
reached 1260/1260 compute cases; the final matrix was incomplete after ADB
disconnected. Final BC4–BC7 and game results were not proven. The preserved
[native BC1–BC3 control](SM-S926B/2026-10-04-bcn-native-closure-18/RESULTS.md)
contains 120 exact pairs with the original Ludashi layer.

Preserved history: [0022/Cuphead FAIL](SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md),
[diag6](SM-S926B/2026-10-02-gpu-report-12/RESULTS.md) and the
[visual investigation](../../docs/investigations/cuphead-0.2.3/README.md).
Reports distinguish versioned evidence from private captures. Results are
bound to the recorded binary; a PASS is not transferred to another build.

Directory names identify dated experiments and are sorted chronologically.
Negative results are retained as evidence.
