# 0026 — base de scratch do 940

Aplicar sobre a série 0001–0025, Mesa `e1f3f372`; entra no geom4.
Programa registradores de scratch GFX11 no modelo 940 sem reclassificar
todo o dispositivo. Shaders com spill/índice dinâmico tinham fault/hang;
controles compute e fragment passaram com bytes iguais ao Samsung.
[Causa, arquivos e testes](../../../../data/devices/SM-S926B/2026-10-05-scratch-0026-23/RESULTS.md).

Geometria 10/10, P7.2 9/9, regressão 220/220 preservados naquela execução.
**Não resolveu sozinho o hang do RDR2.** A tentativa `grow` que reiniciou o
aparelho permanece suspensa; não usar como rotina de validação.
`recorder-identity.patch` é addon diagnóstico separado, não produção.
