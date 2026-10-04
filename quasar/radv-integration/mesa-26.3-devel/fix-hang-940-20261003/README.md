# 0023 (PROPOSTO) — workaround do hang de GPU do Xclipse 940 em jogos

**PROVEN nas janelas registradas: GTA San Andreas/SM-S721B e Cuphead/SM-S926B.**
Proposta do colaborador (Soula), para o mantenedor revisar e numerar.

Aplicar depois de 0001–0022, sobre Mesa `e1f3f372`:

```sh
git apply $D/fix-hang-940-20261003/0023-xclipse940-hang-wa.patch
```

São três arquivos RADV (`radv_cmd_buffer.c/.h`, `radv_cs.c`). A mudança só atua com
`xclipse_model == AC_XCLIPSE_940` e não altera compilador nem PM4 fora desse caso.

## O que corrige

Em jogos reais (GTA SA x86/DX9, Cuphead x64/DX11) a GPU travava entre 30 e 110 s e o DXVK dava
`VK_ERROR_DEVICE_LOST`. Captura do diag8 (ver [`memsync-diag8-20261003`](../memsync-diag8-20261003/README.md)):

- o ME fica parado num `WAIT_REG_MEM` sobre o fence do command buffer (`gfx9_fence_va`);
- esse fence devia ser escrito por um `RELEASE_MEM CACHE_FLUSH_AND_INV_TS`, emitido pelo cache
  flush de um barrier ou do fim do command buffer, mas o valor esperado **nunca** chega à memória;
- o pipe 3D está ocioso: não há DMA, page fault nem stall de UTCL2;
- só o timeout de 5 s do kernel + reset libera a GPU.

Com `RADV_DEBUG=syncshaders` (partial flush VS+PS depois de cada draw, CS depois de cada
dispatch) o hang desaparece. O patch aplica exatamente isso, só no 940.

| `RADV_XCLIPSE_HANG_WA` | Efeito | Resultado em GTA SA (S721B) |
| --- | --- | --- |
| não definido ou `1` (padrão no 940) | Comportamento do `syncshaders`, só no 940 | **PASS: 9 min, 26 fps (limite do jogo), sem DEVICE_LOST** |
| `0` | Desligado (controle) | **FAIL: DEVICE_LOST aos 34 s** |
| `2` | Só drena VS/PS/CS antes de cada flush CB/DB com TS | **FAIL: tela preta e DEVICE_LOST** |
| `3` | `1` + `2` | não testado |

Também é lida a propriedade Android `debug.radv_xclipse_hang_wa` quando a variável não existe.
O driver imprime `radv: Xclipse 940 hang workaround mode=N` uma vez por processo.

## Regressão (SM-S721B, ICD `0001–0022 + 0023`)

- Nível 1: 220/220 contra 0022; 210/220 contra stock, as mesmas 10 diferenças.
- Compute ABI `9/3/0`, P6 `35/2/0`.
- `vk_ahb_probe` pela HAL: 22/3, o mesmo perfil do stock.

[Evidência](../../../../data/devices/SM-S721B/2026-10-03-gtasa-hang/RESULTS.md) ·
[Análise completa](../../../docs/gpu-hang-hipotesis-20261003.md)

Validação posterior no SM-S926B: cerca de seis minutos de Cuphead com o
visual5 (0022 + 0023 + 0024), sem DEVICE_LOST e sem diag6.
[Resultado de 2026-10-03](../../../../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md).
Não comprova estabilidade ilimitada nem valida o geom2/RDR2.

## Limites

- **Custo:** o modo 1 serializa cada draw e cada dispatch. Em GTA SA não se nota, porque o jogo é
  limitado a 26 fps, mas em jogos pesados e limitados por GPU pode custar vários ms por frame.
  Não foi medido.
- **Validação:** janelas de GTA SA/S721B e Cuphead/S926B; outros cenários,
  jogos e estabilidade prolongada continuam abertos.
- **Natureza do fix:** é um workaround. Ainda não está isolado *qual* draw ou estado anterior faz o
  `RELEASE_MEM` se perder. O modo 2, mais barato, não basta: os command buffers sem draw que
  travaram no teste C (só a sequência de fim de CB) indicam que o problema depende de trabalho
  anterior ainda em voo.
