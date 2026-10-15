# Quasar v0.4.0 — Mesa no repositório

Build experimental para Xclipse 940, baseada no Mesa `3c51dc0c602d6370e18ac1bfe7e6f6c68416fbbf`, 26.3.0-devel. A fonte principal está em [`mesa/`](../../../mesa/); os patches anteriores ficam como histórico. [Reprodução e política BCn](../../../quasar/radv-integration/vendored-mesa-20261015/README.md).

Integra o BCn do Jim como referência inicial, com BC4/BC5 exatos já substituídos por shader Quasar. BC6H/BC7 e os carriers experimentais ainda contêm código dele. Os modos BC3/EAC ficam opt-in por apresentarem perdas nos padrões testados; o padrão preserva qualidade e os blocos BC originais. As adaptações de barriers preservam o protocolo PWS da 940 no Mesa novo.

Passaram 158 registros nativos do binário final, incluindo 120 casos BCn e 18 casos de cópia pelo Wrapper do Winlator, com contadores estáveis. O upload BC7 sintético teve mediana de 0,467 contra 1,231 ms/operação na v0.3.7, em três pares; DVFS automático e nenhum resultado de FPS em jogos atribuído. [Resultados completos e limites](../../../data/devices/SM-S926B/2026-10-15-mesa-runtime/README.md).

- `Quasar-v0.4.0-mesa.zip`: pacote AdrenoTools, gerado localmente e entregue ao Download com hash conferido.
- `Quasar-v0.4.0-mesa-source-evidence.zip`: fonte Mesa completa, inputs Quasar, avisos/licenças e evidências públicas.
- [`package-validation.json`](package-validation.json): hashes, número de verificações e dependências ELF.
- [`source-profile.json`](source-profile.json): identidade completa da fonte, sem depender de checkout temporário externo.

O driver é instalado em diretório separado no Winlator e selecionado no contêiner com backup da configuração anterior. Atalhos que tenham override próprio precisam de conferência por execução. A v0.3.7 permanece disponível para retorno. O cache em disco do FEX é ativado; o WCP VKD3D 3.0.1 ARM64EC é preparado separadamente, sem trocar o conjunto Wine/DLLs ainda não validado.

Não há certificação de jogos, CTS ou scanout físico nesta entrega. O problema de materiais/sombras do RE2 permanece sem correção demonstrada. [Auditoria dos runtimes](../../../docs/investigations/runtime-audit-20261015.md).
