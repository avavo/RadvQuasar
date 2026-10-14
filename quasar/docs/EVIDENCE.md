# Hardware evidence

Em 14/10, o bloco externo BC4 com endpoints `80/80` e seletores zero foi invalidado como prova de decodificação nativa. O silício permanece inconclusivo para BC4–BC7. [Provas e limites da entrega](../radv-integration/magellan-quasar4-parity/README.md); exportação Vulkan usa computação na GPU para esses formatos.

O alvo atual é SM-S926B (`e2s`), firmware `S926BXXSHDZH3`, Xclipse 940 /
Exynos 2400. A consulta SGPU registra `device=0x73a0`,
`chip_rev=0x02600200`, família 147 e `/dev/dri/renderD128`.

## Provas fortes no aparelho

- BO, mmap, VA, BO-list, teardown, contexto compute, IB/CS, seqno e WAIT_CS.
- Efeito de memória GPU com readback, guardas e controles negativos.
- Relocation de programa/descriptor, pipeline persistente e rebind pós-fence.
- Mesa SPIR-V/NIR restrito → XIR → emitter → GPU pelo cliente direto.
- Aplicação Vulkan → RADV → NIR explicit-IO → Quasar → binary/config RADV →
  `COMPUTE_PGM_*` → queue submit/wait → Xclipse 940.
- Dois SSBOs, 64 lanes, resultado exato `B[id] = A[id] + 1` e guardas intactas.
- Instalação explicitamente marcada como `compiler=quasar`, com
  `program_installed=1` e `aco_compiled=0`; shader negativo recusado sem ACO.

O relatório e os logs vigentes estão em
[`2026-09-19-radv-quasar-install-01`](../../data/devices/SM-S926B/2026-09-19-radv-quasar-install-01/RESULTS.md).

O build limpo do overlay passou 845/845. O ICD AArch64 testado no aparelho tem
SHA-256
`4B85E807987F965548518B30DCE7EF9D782B1DEEE445A07FF21203F12A17884E`;
o hash do arquivo remoto foi conferido antes das execuções.

## Limites da prova

- Apenas o shader, layout e ABI compute descritos no relatório estão aceitos.
- Outros tamanhos de workgroup, operações, tipos, layouts e combinações de
  recursos ainda precisam de gates e provas independentes.
- A configuração de shader ainda é fixa para esse contrato; precisa ser
  derivada do programa emitido antes da generalização.
- Imagens, formatos, graphics, WSI, apresentação e conformidade CTS não estão
  demonstrados.
- `dmesg` não é acessível ao usuário ADB; a ausência de fault/reset em `logcat`
  tem visibilidade de kernel limitada.
- Não há alegação de equivalência integral entre Xclipse 920 e 940.

GPUInfo Windows e forks externos são fontes de hipóteses. Somente execução
controlada no S926B promove comportamento específico do 940.
