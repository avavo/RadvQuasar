# Primeiro shader compute independente — 2026-09-07

## Marco confirmado

**Programa compilado pela Samsung executado por submit próprio, sem carregar
Vulkan/libdrm Samsung no probe, com fence e readback. Quatro execuções positivas,
três valores diferentes; controle negativo sem dispatch também passou.**

Isto vai além do WRITE_DATA do [marco anterior](../2026-09-07-cs-01/RESULTS.md):
o IB independente contém somente SET_SH_REG, DISPATCH_DIRECT e ACQUIRE_MEM
(mais padding NOP). Não há comando CP de escrita capaz de simular a saída.
Ainda **não** é shader compilado pelo ACO, ISA decodificada ou RADV/Vulkan funcional.

## Sequência de evidência

1. `tests/reference.comp`: GLSL controlado, local_size=1x1x1, SSBO words[16]
   recebe um push constant uint. NDK glslc gera SPIR-V Vulkan1.0, validado por spirv-val.
2. `sgpu-vulkan-reference`: compila/dispatch pelo ICD Samsung, espera VkFence
   por 2 s e verifica toda a saída de 64 KiB. Baseline passou sem instrumentação.
3. `libsgpu-capture.so`: interposição de ioctls apenas no processo de referência;
   registra CS/chunks/VA e salva BOs mapeados antes do CS. Não altera os comandos.
   Limites: 16 MiB por mapeamento, 64 MiB por CS; arquivos exclusivos, sem overwrite.
4. Captura 01 encontrou chunks, mas zero BOs: VA ioctl do vendor é `0xC0286448`,
   enquanto o header usa `0x40286448`. Reconhecer número/tamanho independente do
   bit READ corrigiu a instrumentação. Captura 02 salvou 24 BO snapshots/2.760.704 bytes.
5. Alterar somente a seleção para queue family1 (compute sem graphics) produziu
   captura 03: um CS no IP1/instance0/ring1, dois IBs (192 e 224 bytes), 14 snapshots/
   1.576.960 bytes. Fence/readback passaram em todas as referências instrumentadas.
6. `sgpu-shader-probe` reutiliza lifecycle/VA/BO list/cache/fence do probe anterior,
   mas constrói seu próprio IB compute e carrega programa/descritor da captura03.
   Preserva os VAs dos dados referenciados pelo programa, sem relocação presumida.

Logs de referência: [baseline](vendor-reference-baseline.log),
[captura01](vendor-capture-01.log), [captura02](vendor-capture-02.log),
[captura03 compute](vendor-capture-03-compute.log), [IB decodificado](decoded-compute.txt).
O decodificador é framing de packets, não disassembler de shader nem replayer.

## Prova independente

| Log | Resultado |
| --- | --- |
| [independent-prepare-01](independent-prepare-01.log) | Quatro BOs/VA/cache/lista passaram, sem CS |
| [independent-submit-01](independent-submit-01.log) | Fence + 0x13579BDF, uma palavra alterada, zero guardas inválidas |
| [independent-submit-02](independent-submit-02.log) | Fence + 0x2468ACE0, mesma verificação |
| [independent-submit-03](independent-submit-03.log) | Fence + 0xDEADBEEF, mesma verificação |
| [independent-no-dispatch](independent-no-dispatch.log) | Mesmo estado, DISPATCH substituído por NOPs: fence conclui, zero palavras mudam |
| [independent-submit-04-final](independent-submit-04-final.log) | Dispatch reativado no build final: fence + 0x13579BDF |

Todos os submits independentes: CS raw=0/errno=0/seqno1, WAIT_CS raw=0/errno=0/
status0; timeout absoluto MONOTONIC+2s, externo15s; contexto1 normal por FD novo;
hangs/reset/state2_flags/fault_count zero antes/depois. CPU preenche saída somente
com 0xCAFEDEAD, compara controle inicial e depois todas as 16.384 palavras.
Os valores esperados aparecem no IB como USER_DATA_2, não são escritos na saída
pela CPU. O controle sem dispatch isola o efeito. Não se mediu latência nem leaks.

Sem falha GPU/reset nesta sessão. Dmesg negado, logcat kernel vazio e logcat filtrado
sem diagnóstico GPU útil; a afirmação de contexto limpo vem das consultas UAPI,
não de acesso completo a logs de kernel. Capturas JSON preservam raw exit status,
comandos, timestamps UTC e hashes. Não houve reboot nem mudança de SELinux.

## Programa e ABI realmente usados

| Recurso | Handle / VA / tamanho |
| --- | --- |
| IB próprio | 1 / 0x08000000 / BO64KiB, IB1024B, R/W/X |
| Saída | 2 / 0x300080000 / 64KiB, R/W; destino palavra16 = 0x300080040 |
| Programa + dados internos | 3 / 0x100040000 / 64KiB, R/W/X |
| Descritor | 4 / 0x100050000 / 64KiB, R/W; primeiros64KiB do snapshot262144B |
| Lista | handle1, quatro entradas prioridade0 |
| Submit | IP1, instance0, ring1; um chunk IB id1/length_dw8; flags CS/IB=0 |
| Fence | seqno1 + contexto/IP/ring em WAIT_CS; sem syncobj |

Programa observado em PGM_LO=0x01000400 (VA >> 8), PGM_HI=0. Threads X/Y/Z=1;
RSRC1=0x002C0000, RSRC2=8, RSRC3=0x80000030; USER_DATA0=0x10000,
USER_DATA1=0x40140, USER_DATA2=valor, USER_DATA3=0x50000.
DISPATCH_DIRECT header0xC0031502, dimensões1/1/1, initiator0xA045;
ACQUIRE_MEM observado com GCR0xC3A0. Correspondência dos nomes/offsets em
`vendor/SM-S926B-opensource/SM-S926B_16_Opensource/Kernel/kernel/drivers/gpu/drm/samsung/gpu/include/asic_reg/gc/gc_10_4_0_offset_m2.h`
e masks do mesmo diretório. O nome do header não é prova de ISA AMD genérica.

O construtor independente usa SH registers nomeados/comentados em
`tools/sgpu-shader-ib.h`. Não reproduz a inicialização gráfica, WRITE_DATA de
telemetria, eventos ou UCONFIG do vendor. Usa SET_SH_REG simples para as máscaras
compute, em vez do pacote indexado capturado. A suficiência deste conjunto está
confirmada **neste aparelho já inicializado**, não em cold boot/estado global isolado.
O shader nativo ainda é opaco; não foram atribuídos nomes de instrução aos bytes.

Programa começa com DWORDs `B080400A BF840003 BE804780 BE800003 7E000202
F4080000 F8000000 BF89FC07 E0684040 80000000 BFB00000`; o tamanho exato da função
não foi afirmado. Carregamos o BO inteiro, incluindo dados internos e padding.
Descritor começa `00080000 00000003 00010000 30014FAC`, correlacionado à saída
0x300080000/tamanho64KiB. Semântica completa dos bits e convenção USER_DATA ainda
precisam ser decodificadas antes de generalizar/alocar VAs arbitrários.

Hashes SHA256 da captura03:

- Programa `cs-001-map-009-h10-va100040000.bin`: `8D8B8AF7C575A21887D9B3D84131C1375560C9EA566165515EE4C42269C409F4`
- Descritor `cs-001-map-010-h11-va100050000.bin`: `97B62AE3249C6DCACDCEF1FACAD6FDD78353CCDFD9F6559489930B7A7901E11D`
- Probe independente01: `71815CC7052458FBB476B96E1F717C43A5952EF27852361260702A927CFBC000`
- Probe independente02 final: `09E88D8D548FC141CA7AA45B2324168073CDDD3A6D8004B8A7A284C4F1BF7B65`

Builds `build-reference-20260907-01/02/03` e `build-shader-20260907-01/02`
preservam fontes e manifests. O primeiro build shader teve dois avisos de dead
store do analisador (cursor); removidos no segundo, sem alteração do IB positivo.
O segundo acrescentou o controle opcional `SGPU_SKIP_DISPATCH`.
ELF independente depende somente de libc/libdl; não chama dlopen nem Vulkan.
Programa compilado pela Samsung permanece uma dependência offline: independência
da submissão **não** significa independência do compilador.

## Reproduzir / continuar (supersedido pela relocação)

Build novo, a partir de `radv-xclipse940`:

```powershell
.\scripts\build-reference.ps1 -OutputDirectory .\build-reference-NOVO
.\scripts\build-shader.ps1 -OutputDirectory .\build-shader-NOVO
```

No Android, com binário e os dois snapshots já presentes, definir
`SGPU_SHADER_BO` e `SGPU_DESCRIPTOR_BO` para esses arquivos de captura03.
Executar `timeout 15 sgpu-shader-probe --prepare 0x13579bdf`, depois `--submit`.
Somente para controle negativo: acrescentar `SGPU_SKIP_DISPATCH=1`.
Use `capture-adb.ps1`, labels e diretórios novos; nunca sobrescrever evidências.
Os JSON de cada experimento contêm o comando ADB completo com caminhos exatos.

**Ponto de parada desta etapa:** primeiro shader conhecido já executa por ioctl
próprio. A relocação de saída/descritor foi concluída em [relocation-01](../2026-09-07-relocation-01/RESULTS.md),
incluindo descritor sintetizado e controle sem dispatch. O bloqueio atual é
separar metadata/code do BO de programa e testar sua relocação, depois variar
uma operação GLSL e comparar bytes. Não iniciar ACO baseada apenas em strings/IDs;
RADV winsys, filas Vulkan independentes, compilador e WSI continuam pendentes.
