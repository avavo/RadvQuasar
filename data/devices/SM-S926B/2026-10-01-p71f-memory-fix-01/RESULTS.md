# P71f / patch 0017 — política de memória p71e integrada (2026-10-01)

**IMPLEMENTED e PROVEN nos casos de API/GPU abaixo, no SM-S926B.**
Reconstrução funcional do fix de Soula, não cópia de seu ICD nem reprodução
binária: Mesa `26.3.0-devel`, commit
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35` + patches **0001–0017**.
Preservado o nosso 0016: `rmi_vendor_layout=1`, contra 0 no ZIP p71e.
**FPS/jogos Wine/WoW64 de 32 bits com 0017 no S926B continuam NOT TESTED.**

> Atualização posterior no mesmo dia (PR #4): o colaborador registrou
> TestD3D x86/DX9 55–60 fps em auto com **p71e original no S721B**, Proton 10
> ARM64EC e DXVK 2.7.1. Ganho atribuído ao fix de memória portado no 0017;
> não é medição de FPS deste binário/aparelho. A fonte original foi publicada
> como referência; [comparação e escopo](../../../../quasar/docs/p71e-source-review-20261001.md).
> Os resultados de API/GPU abaixo não mudaram e não foram repetidos nesta revisão.

## Implementação

O [0017](../../../../quasar/radv-integration/mesa-26.3-devel/p71f-memory-policy-20261001/0017-p71f-foreign-dmabuf-policy.patch)
altera cinco arquivos RADV, sem alterar ACO, encoders Quasar, winsys ou PM4:

- Só `AC_XCLIPSE_940`, por padrão: `memory_types_import` exclui HOST_VISIBLE.
- `vkGetMemoryFdPropertiesKHR(DMA_BUF)` lê `exp_name:` de
  `/proc/self/fdinfo/<fd>` **antes** de consultar/importar pelo winsys.
  `drm*`, `amdgpu*`, `sgpu*` são nativos; estrangeiro ou identidade não
  verificável retorna `VK_ERROR_INVALID_EXTERNAL_HANDLE`, bits=0.
- Para FD nativo, filtra os bits; se a interseção ficar vazia, usa a máscara
  permitida, reproduzindo o p71e recebido (`0x148` neste aparelho).
- Import DMA_BUF/AHB em tipo bloqueado retorna INVALID_EXTERNAL_HANDLE;
  export AHB nesse tipo retorna OUT_OF_DEVICE_MEMORY. OPAQUE_FD e alocações
  nativas comuns continuam permitidos. Não é bloqueio global de AHB/dma-buf.
- Propriedades AHB seguem a mesma máscara. WSI pode selecionar tipo
  DEVICE_LOCAL não host-visible; o import de imagens foi executado abaixo.
- Override `RADV_XCLIPSE_IMPORT_HOST_VISIBLE=1`, ou propriedade Android
  `debug.radv_xclipse_import_host_visible=1` se a variável estiver ausente.
  Variável explícita tem prioridade, inclusive `=0`.

Isso fornece ao Wrapper a cadeia esperada **dmaheap recusado → AHB
host-visible recusado → opaque disponível**. A decisão real do Wrapper e
seu ganho de FPS não foram executados nesta sessão. A classificação de
exporter é uma política de compatibilidade, não uma fronteira de segurança.

## Identidade e build

SM-S926B / Xclipse 940, serial `RQCWC05E23D`, Android 16; ADB shell uid 2000,
sem root nos testes. Mesmo aparelho, harnesses e SPIR-V da confirmação 0016.
NDK r29 / API34. Build incremental: 92 ações; um aviso Wshadow inicial foi
corrigido antes do artefato entregue, recompilação final sem warnings.
[Log final](raw/build-final.log), [manifesto](build-manifest.json).

[Replay da série](series-replay.json): todos os **17 patches** aplicados em
ordem sobre blobs pristine da base, 0014 com `--recount`, ctx-init copiado
após 0002. **98 arquivos** iguais à árvore compilada após normalizar LF/CRLF;
links Git materializados como blobs no Windows. Sem alterações silenciosas
à série histórica. `make-patch.py` agora emite LF e tem teste de regressão.

| Artefato | SHA-256 |
| --- | --- |
| ICD debugoptimized | `8bb870c88bdd2a234ac473705ec5cb7fcf6b15bd351bc235a49e8818e21fffc7` |
| ICD stripped do ZIP | `2bd05c94345446378f144d68e8823413e77ccb402704b58c1e43e8279cd687be` |
| ZIP `quasar940-p71f-0017.zip` | `3a1c16cd3b9b43d00a7253d50593d63acff804ff5ebed2d6229f10e00a59fa02` |
| Patch 0017 | `cd7fdf195f91d3c8db13dbdeb2a19af690c5a013402e844ddf7e20367e7bb144` |

Binários/ZIP são outputs locais ignorados, não entram no Git. ZIP entregue
em `C:/Users/usuario/Downloads/quasar940-p71f-0017.zip`. O ZIP p71e original
não foi sobrescrito; nenhum driver de GameNative/Winlator/sistema foi instalado.

As pastas `Documents/Quasar` e `Documents/ChatGPT/quasar` acessam os mesmos
arquivos: a segunda, ausente no início, foi restaurada como junction para a
primeira. Código, documentos e Git permanecem alinhados automaticamente.

## Resultados

| Caso | 0016 | p71e externo | Novo 0017 |
| --- | --- | --- | --- |
| FD system / system-uncached | SUCCESS, bits=0x22 | INVALID_EXTERNAL_HANDLE, bits=0 | **igual ao p71e** |
| FD nativo drm | SUCCESS, bits=0x22 | SUCCESS, bits=0x148, HV=0 | **igual ao p71e** |
| Export AHB host-visible | SUCCESS | OUT_OF_DEVICE_MEMORY (-2) | **igual ao p71e** |
| Export OPAQUE_FD host-visible | SUCCESS | SUCCESS | **SUCCESS** |
| RMILAYOUT padrão | 1 | 0 | **1 preservado** |

[Logs finais](raw/final/). Overrides ambiente e propriedade Android retornam
ao comportamento 0016; `env=0` vence `property=1`. Propriedade restaurada ao
valor anterior ao final, sem alteração persistente da configuração.

| Regressão / execução real | Resultado |
| --- | --- |
| OPAQUE_FD, mmap MAP_FIXED + vkMapMemory, GPU→CPU e CPU→GPU | **PASS**, wrong=0, guard_violations=0; 0016, p71e, 0017 e override |
| DMA_BUF nativo export→import em tipo 3, GPU→CPU e CPU→GPU | **PASS**, wrong=0, guard_violations=0; p71e e 0017 |
| AHB props + imagem direct BGRA + imagem blit RGBA, 64×64, 3 frames/caminho, leitor em processo separado | **14 PASS / 0 FAIL** no 0016 e 0017 |
| ZIP stripped, carregamento pela HAL + mesmas imagens AHB | **14 PASS / 0 FAIL**, RMILAYOUT=1 |
| ZIP stripped, opaque GPU/placed | **PASS**, wrong=0, guard_violations=0 |
| Triângulo, cache desligado | **10/10 0016 e 10/10 0017**, wrong_pixels=0, guard_violations=0 |
| 57 cenas: 52 executadas, 5 SKIP explícitos | **220/220 readbacks iguais ao 0016** |
| Contra Samsung stock | **210/220**, mesmas dez diferenças históricas |
| Compute Quasar ABI | **pass=9 unsupported=3 fail=0** |
| Compute Quasar P6 / controles ACO | **pass=35 unsupported=2 fail=0** |
| Probes P7.2 padrão / wave64 | **3/9 e 7/9 PASS**, iguais à auditoria anterior; stock 9/9 nos dois |

[Comparação 0016](previous-icd-comparison.md), [stock](stock-comparison.md),
[inventário verificável](verification.json). TF e image-compute padrão
continuam falhas conhecidas, não corrigidas pelo patch de memória.

## Reprodução

Aplicar a série do [índice](../../../../quasar/radv-integration/mesa-26.3-devel/README.md),
build Meson com as opções já registradas no P71b, depois:

```powershell
./quasar/scripts/build-p71f-probes.ps1 -MesaSource <mesa-source> -MesaBuild <mesa-build>
python quasar/scripts/verify-mesa-series.py <mesa-source> <series-replay.json>
```

Preparar diretório **novo** no aparelho com ICD, probes, `gfx/`, `l1/`,
`compute/`, SPIR-V e `run-scenes.sh`. Os scripts
`run-p71f-regression-device.sh` e `run-p71f-final-device.sh` recusam sobrescrever
evidência; nesta rodada controles 0016 e ZIP p71e usam os caminhos registrados
nesses scripts. Rodar também `test-abi-device.sh` e `test-p6-device.sh`, um
processo GPU por vez. Coletar e validar com `summarize-p71f-regression.py`.

## Limites

Não medidos: Wine/FEX/WoW64, mapa abaixo de 4 GiB, FPS, auto real do Wrapper,
Winlator/GameNative nesta rodada, múltiplos processos de jogos e outros SoCs.
S721B não conectado. API32 não foi adicionada ao ICD: ele segue ELF64
AArch64, como o p71e; o caso x86/WoW64 é responsabilidade do Wrapper.
