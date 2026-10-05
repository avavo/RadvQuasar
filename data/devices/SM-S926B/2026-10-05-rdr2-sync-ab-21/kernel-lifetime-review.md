# RDR2 — lifetime SGPU e inspeção de scratch sem execução

2026-10-05, S926B/Xclipse 940, ADB sem root. Continuação do
[A/B diag2 negativo no jogo](RESULTS.md). **Timeout e 1–0 FPS: OPEN.**
Nenhum patch de lifetime/scratch implementado; produção geom2 preservada.

## Contrato de unmap na fonte disponível

Revisão estática da árvore SGPU previamente extraída em
`Temp/quasar-gta-fix-kernel-20261001/kernel/drivers/gpu/drm/samsung/gpu/sgpu`.
É fonte da família 940 disponível localmente, não prova de identidade
byte a byte com o kernel atualmente instalado. Hashes no
[manifest](private-inspection-manifest.json), sem publicar a árvore externa.

- `amdgpu_cs.c:amdgpu_cs_submit` cria o fence `s_fence->finished` e publica
  dependências/syncobjs, mas termina chamando `amdgpu_backoff_reservation`.
- `amdgpu_gem.c:amdgpu_backoff_reservation` apenas libera locks de reservas;
  não anexa esse fence aos BOs nem à reserva do page directory.
- `amdgpu_gem_va_ioctl` chama `amdgpu_vm_bo_unmap`, seguido de
  `amdgpu_gem_va_update_vm` quando não há DELAY_UPDATE.
- `amdgpu_vm_clear_freed` passa a reserva do root BO à atualização das PTEs.
  `amdgpu_vm_bo_update_mapping` seleciona `AMDGPU_SYNC_EQ_OWNER` no unmap;
  `amdgpu_vm_cpu_prepare` espera os fences presentes nessa reserva.
- Esperar a reserva não substitui anexar nela os fences dos submits.
  Logo, não presumir que o kernel disponível preserva a garantia de lifetime
  herdada do AMDGPU desktop. Há fence de conclusão do CS, mas não retenção
  automática dos BOs por ele nesse caminho revisado.

**SUPPORTED:** risco de unmap/destruição prematura de preâmbulos/rings pelo
userspace. O recorder mostra BO 1221 destruído com CS 9167 pendente e fault
posterior no mesmo VA baixo de 48 bits. **OPEN:** relação causal com esse
fault; identidade exata da fonte/kernel; causa do primeiro hang, que ocorreu
antes da destruição capturada. Não declarar todos os destroy_pending como
use-after-free. Retenção eterna de BOs ou wait-idle global não seriam fixes.

## Reboot e suspensão do reproducer

Tentativa `grow` anterior: shell/ADB exit=255, nenhum resultado recuperado.
O usuário relatou reboot/travamento. Uptime de 170,54 s às 12:16:18 confirma
reboot; contadores GPU passaram a zero, bootreason genérico `reboot`.
O diretório específico da tentativa não foi encontrado depois da reconexão.
Não afirmar que todo `/data/local/tmp` foi apagado.

Pstore e last_kmsg negaram leitura ao shell; crash log pós-boot vazio.
**PROVEN:** houve reboot. **INCOMPLETE:** resultado da sonda. **OPEN:** causa
do reboot e se o dispatch `grow` chegou a executar. Sem inferir causa da
proximidade temporal. O modo `grow` agora retorna SKIP antes de carregar o
ICD; não foi repetido após a reconexão.

Arquivos privados: `quasar/build-rdr2-lifetime-20261005-01/`.

## Compilação sem dispatch

`vk-stall-probe` ganhou `compile`, que retorna após criar/inspecionar a
pipeline, antes de gravar/submeter command buffers ou calibrar cargas.
Se disponível, habilita pipelineExecutableInfo e captura representações e
estatísticas via `VK_KHR_pipeline_executable_properties`. Não é teste GPU.

NDK r29/aarch64/API34, `-O2 -Wall -Wextra -Werror`. Shader próprio
`quasar/tests/diag3/scratch-growth.comp`, mesma SPIR-V em ambos os drivers.
Diretório novo: `/data/local/tmp/quasar-rdr2-compileonly-20261005-01`.

```sh
./vk-stall-probe-inspect system scratch-growth.comp.spv 200 compile
RADV_DEBUG=nocache QUASAR_DIAG=1 ./vk-stall-probe-inspect ./vulkan.quasar.so scratch-growth.comp.spv 200 compile
```

Ambos retornaram `compiler_probe=PASS gpu_submitted=0 execution_test=0`.
Recorder Quasar registra `cs=0`; GHG/GPF/GTO/GCF/GRH/GRF permanecem zero.
Foi uma inspeção do compilador, não uma validação de scratch no hardware.

| Observação | Samsung | Quasar diag2 |
| --- | --- | --- |
| Subgroup | 64 | 64 |
| Scratch compilado | 2048 B/thread | 131072 B/wave |
| Acesso | scratch_store_b32 / scratch_load_b32 | scratch_store_dword / scratch_load_dword |
| Inicialização manual da base no shader | Não observada no ISA retornado | Ausente no ACO pós-lowering |

**As unidades diferem:** 2048 × 64 = 131072. Não há evidência de alocação
64 vezes maior por comparar esses dois números sem unidades.
Diferenças de SGPRs, tamanho de código e unroll também não provam um bug.

## Captura de PM4 sem enviar CS ao kernel

O interposer `sgpu-capture-ioctl.c` ganhou `SGPU_CAPTURE_BLOCK_CS=1`:
captura o CS/BOs do próprio probe e retorna ECANCELED antes do ioctl CS.
Sem a variável, mantém syscall/errno originais. Não injetar no jogo.
`capture`/`capture-compute` recusam executar se o helper de bloqueio não
estiver carregado e ativo. A recusa gera erro Vulkan intencional, não hang.

`test_capture_block.c`: três controles, fd=-1, **PASS**, sem acesso à GPU:
passthrough padrão→EBADF, CS bloqueado→ECANCELED, não-CS→EBADF.
Sem helper, o probe retorna usage=2 antes de carregar o ICD.

```sh
SGPU_CAPTURE_BLOCK_CS=1 SGPU_CAPTURE_DIR="$PWD/dry-diag2-va" LD_PRELOAD="$PWD/libsgpu-capture-block-va.so" QUASAR_DIAG=1 ./vk-stall-probe-drycapture ./vulkan.quasar.so scratch-growth.comp.spv 200 capture
```

No Quasar, um CS foi bloqueado: `dry_capture=CAPTURED result=-4
blocked_submits=1 execution_test=0`. A primeira versão do interposer perdeu
os VA ioctls estendidos de 64 B; passou a ler o prefixo compatível de 40 B.
Captura corrigida contém os BOs dos dois IBs (128 B de preâmbulo, 224 B de
mainIB). Conversão binário→hex e decoder PM4 existentes foram usados offline.

**PROVEN na captura do probe Quasar:**

- Preâmbulo escreve COMPUTE_USER_DATA_0/1 em `0x00b900/0x00b904` e
  COMPUTE_TMPRING_SIZE em `0x00b860`.
- Não escreve COMPUTE_DISPATCH_SCRATCH_BASE_LO/HI em `0x00b840/0x00b844`.
- MainIB habilita SCRATCH_EN, mas o shader GFX11 não inicializa a base
  manualmente. A sequência é uma fronteira concreta de ABI/configuração
  a conferir no hardware híbrido; não assumir que todo registro é GFX11.

**Limite Samsung:** seu primeiro CS é inicialização gráfica interna, sem
dispatch do shader observado. Foi bloqueado, e o processo termina com
exit=139 depois da recusa. A tentativa compute também bloqueou essa mesma
inicialização. Isso não é um crash espontâneo do stock nem evidência de bug
do RDR2. Não alcançamos seu preâmbulo de scratch; comparação de bases
Samsung × Quasar **INCOMPLETE**. Os contadores GPU continuaram zero em
todas essas capturas. Nenhum dispatch do shader foi enviado ao kernel.

Raw privado: `quasar/build-rdr2-compileonly-20261005-01/`, incluindo BOs e
logs. Não publicar dumps de memória. O manifest preserva hashes dos inputs,
outputs e fontes sem publicar conteúdo privado.

## Próxima decisão

Separar duas questões: (1) configuração de scratch antes do primeiro hang;
(2) lifetime e erros de conclusão após reset. Falta uma comparação válida
do preâmbulo Samsung e evidência da carga que causa o primeiro timeout no
RDR2. Não testar novamente o crescimento conhecido por perder conexão,
não alterar globalmente gfx_level, não aumentar timeout e não promover uma
alteração de registros/retirement como fix sem validação isolada.
