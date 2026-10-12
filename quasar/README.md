# Quasar — módulo ativo

Graphics usa [MAGELLAN 940](radv-integration/magellan-940/README.md), aplicado à base Mesa oficial fixada em `profile.json`, com RADV/NIR/ACO. O backend próprio NIR → XIR → Quasar permanece compute restrito, opt-in e fail-closed.

[Build](BUILDING.md) · [Estado](../docs/current-status.md) · [Validação](../docs/investigations/magellan-review-20261011.md) · [Scripts](scripts/README.md) · [Série histórica](radv-integration/mesa-26.3-devel/README.md)

Mapas MGFX2 e preâmbulo 940 continuam necessários à GPU. ABI Samsung, nomes de registradores e licenças foram preservados.
