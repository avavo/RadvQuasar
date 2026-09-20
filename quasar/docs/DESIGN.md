# Design

## Caminho comprovado

```text
Vulkan app → RADV → canonical NIR/explicit IO → Quasar lowering → XIR
           → Xclipse emitter → radv_shader_binary/config → RADV upload
           → command buffer/queue → SGPU KMD → Xclipse 940
```

`sgpu_nir_compile_program()` recebe o `nir_shader` pertencente ao RADV, clona
e valida o subconjunto, e devolve o programa emitido. No modo
`RADV_QUASAR_INSTALL=1`, o overlay constrói um `radv_shader_binary_legacy`,
instala código e configuração Quasar e pula ACO para o shader alvo. No modo
shadow, compila e descarta a saída sem alterar o caminho ACO.

O cliente Quasar direto continua sendo o oráculo de baixo nível:

```text
SPIR-V → Mesa NIR → Quasar lowering → XIR → emitter
       → pipeline/session Quasar → SGPU KMD → S926B
```

Os dois caminhos produziram o mesmo programa no contrato comprovado. O RADV
existente executa upload, BO/VA, residency, command buffer, queue e sync; não é
necessário adaptar ou duplicar o winsys para esta integração.

## Separação de responsabilidades

- Mesa/RADV: API Vulkan, objetos, pipeline cache, NIR canônico, filas, command
  buffers e lifecycle do shader.
- Quasar compiler: subconjunto fail-closed, XIR, emissão Xclipse 940 e, no
  futuro, configuração derivada do programa.
- Overlay: gate de ABI, conversão para o binário interno RADV e seleção
  explícita shadow/install.
- Cliente direto: oráculo de UAPI/ISA para novos experimentos isolados.

O modo install ignora o cache de shader enquanto está ativo, evitando que um
binário ACO previamente armazenado mascare a prova. A próxima evolução deve
incluir a identidade do backend na chave de cache antes de reativá-lo.

## Gates atuais

Somente wave64, bloco 64×1×1, dois storage buffers em set 0 e a forma
`B[id] = A[id] + 1` reconhecida pelo lowering. A configuração RSRC é fixa e
protegida por esse gate. Recursos, dimensões, instruções e descriptors novos
entram apenas após prova no S926B. Graphics e WSI permanecem fora do escopo.

Veja o [relatório Vulkan/RADV/Quasar](../../data/devices/SM-S926B/2026-09-19-radv-quasar-install-01/RESULTS.md).
