# Quasar 0.4.5 — Xclipse 940

Inclui a correção VM, a correção de frente/verso dos materiais do Soula,
POPS desligado por padrão, loops de compute compartilhado em blocos de 8,
ASTC nativo completo opcional e as melhorias de memória/upload do 0.4.4.
A identidade do cache foi atualizada; a primeira abertura recompila shaders.

Importe Quasar-v0.4.5.zip pelo seletor de drivers do aplicativo.

Validação neste binário: 27 casos NIR, frente/verso comparado ao stock,
80 casos de arrays compartilhados, 2304 casos de export de pixels,
1344 regiões ASTC, política de GPU host e identidade de 13012 fontes.
Os contadores de falha da GPU não aumentaram nesses controles.
Jogos, CTS e a matriz completa de regressão do 0.4.4 não foram reexecutados.

ASTC mantém modo 1 por padrão; RADV_XCLIPSE_NATIVE_ASTC=2 ou
debug.radv_xclipse_native_astc=2 ativa todos os formatos LDR nativos.
QUASAR_PARTIAL_UNROLL=0 desliga o novo unroll parcial de compute.
FRONT_FACE_ALL_BITS e POPS mantêm os padrões da correção do Soula.

O arquivo source-evidence contém a fonte correspondente, perfil e resultados
específicos desta compilação. Licenças e atribuições anteriores foram preservadas.
