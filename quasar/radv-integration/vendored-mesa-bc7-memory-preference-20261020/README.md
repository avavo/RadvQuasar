# BC7 memory preference — 20 October 2026

This profile pins 13,045 inputs and changes two production files relative to
the ASTC optimized profile. It resolves only the explicit BC7 ASTC8, mode 2
and BC7 alias conflict in favor of the requested BC3 alias path. Other target
selections and all 34 embedded texture shaders remain unchanged.

The conflict has a new cache tag. Global format defaults are unchanged.
The rejected POPS experiment and the BC6H ASTC HDR prototype are excluded.

See [investigation and limits](../../../docs/investigations/bc7-memory-preference-20261020.md)
and [structured evidence](../../../docs/reports/bc7-memory-preference-20261020/README.md).
Historical source profiles require their matching revisions.
