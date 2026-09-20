# Matriz de compute do Quasar — Xclipse 940 / SM-S926B

Atualizada em 2026-09-20. Base Mesa `26.3.0-devel`, commit
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.

Esta é a matriz consolidada única. Os quatro estados têm significados
distintos e não são intercambiáveis:

| Estado | Significado |
| --- | --- |
| **PROVEN** | Executou no SM-S926B e o readback foi conferido. Toda linha PROVEN tem log e hash em `data/devices/SM-S926B/`. |
| **IMPLEMENTED / NOT PROVEN** | Código existe e passa no host, mas não executou no aparelho. |
| **NOT TESTED** | Não implementado e não medido. **Não** é uma afirmação de que o hardware não suporta. |
| **UNSUPPORTED** | Recusado com motivo técnico concreto e registrado. Falha fechado. |

Toda linha PROVEN foi validada com **controle ACO**: o mesmo SPIR-V compilado
pelo ACO no mesmo ICD, com saída conferida palavra por palavra. A matriz falha
o caso se as duas divergirem. O ACO é controle, nunca substituto — nenhum
resultado conta como PASS se o Quasar não instalou (`program_installed=1`,
`aco_compiled=0`).

---

## Matriz

| Área | Estado | Detalhe / motivo |
| --- | --- | --- |
| **ALU inteira** | PROVEN | `sub`, `and`, `or`, `xor`, `not`, `shl`, `lshr`, `ashr`, `min`, `max`, `compare`, `select`. Todos os opcodes lidos de binários ACO **deste aparelho** |
| ALU: `mul` | NOT TESTED | encoding decodificado (VOP3 `v_mul_lo_u32` `0x32c`), não implementado |
| ALU: immediates | PROVEN (parcial) | add com `{1, 2}` provado. Demais constantes são materializadas em registrador com `v_mov_b32`; o campo inline 0..64 **não** foi varrido |
| ALU: operações encadeadas | PROVEN | `live4` (4 adds), `live8` (22 instr XIR, 7 adds) |
| **Register allocation** | PROVEN | linear-scan virtual→VGPR com lifetimes e reuso; **10 VGPRs** derivados em `live8`, e o campo `RSRC1.VGPRS` mudou de 0 para 2 acompanhando |
| Pressão de VGPR: 4 / 8 / 10 | PROVEN | `live3`=3, `live4`=4, `live8`=10 |
| Pressão de VGPR: 16 / 32+ | NOT TESTED | teto do allocator é 16; nada acima de 10 foi executado |
| Register spill | UNSUPPORTED | recusado explicitamente (`-ENOTSUP`), nunca aproximado |
| **SSBO** | PROVEN | load e store escalares 32-bit, offsets constantes e endereços por registrador |
| SSBO: múltiplos | PROVEN | 3 recursos simultâneos (slots 0/1/2, `s[0:11]`) |
| SSBO: 4º slot | IMPLEMENTED / NOT PROVEN | `MAX_RESOURCES=4`, slot 3 (`s[12:15]`) encodável, não executado |
| **UBO** | NOT TESTED | nenhum caminho implementado; descriptor type recusado no lowering |
| **Descriptors** | PROVEN | resolução `(set, binding)` → slot; binding esparso corrigido e validado |
| Dynamic offsets | NOT TESTED | não implementado |
| Descriptor indexing | NOT TESTED | índice de array de recurso diferente de zero é recusado |
| **Control flow (CFG)** | UNSUPPORTED | o XIR não tem branch nem phi, e o allocator calcula live range sobre um índice linear de instrução, válido só dentro de um bloco. Mais de um `nir_cf_node_block` é recusado |
| Phi | UNSUPPORTED | consequência direta do acima |
| Loops | UNSUPPORTED | idem |
| **Workgroup local X** | PROVEN | `N × 1 × 1` para N = 1, 32, 64, 128, 256, 512, 1024 |
| Workgroup local Y | PROVEN (só `8×8×1`) | IDs X/Y empacotados em `v0` com `TIDIG_COMP_CNT=1`; extração lida do ACO desta peça |
| Workgroup local Y (outras formas) | UNSUPPORTED | só a compactação `8×8` foi medida |
| Workgroup local Z | UNSUPPORTED | exige `TIDIG_COMP_CNT=2`; a entrega nunca foi medida nesta peça |
| **Workgroup ID X (TGID.x)** | PROVEN | `RSRC2=0x00000086`, grid de 8 workgroups, saídas 1..8 conferidas |
| Workgroup ID Y / Z | NOT TESTED | `TGID_Y_EN`/`TGID_Z_EN` não medidos |
| **Multi-workgroup grid** | PROVEN | 8 workgroups em X |
| Multi-workgroup em Y / Z | NOT TESTED | depende de TGID.y/z |
| **LDS / shared memory** | NOT TESTED | nada emitido, nada medido |
| **Barriers** | NOT TESTED | nem `barrier()` nem memory barrier implementados |
| **Atomics** | NOT TESTED | nenhuma operação atômica implementada |
| **Images** | NOT TESTED | descriptor type de imagem recusado no lowering |
| **Samplers** | NOT TESTED | idem |
| **64-bit** | NOT TESTED | o lowering recusa `bit_size != 32` na entrada |
| **Vectors** | NOT TESTED | recusa `num_components != 1`, exceto o `vec2` que nomeia recurso |
| **Conversions** | NOT TESTED | nenhum `i2f`/`f2i`/extensão/truncamento implementado |
| **Wave size 64** | PROVEN | único tamanho executado |
| Wave size 32 | UNSUPPORTED | o emissor assume 64 lanes; recusado com motivo nomeado |
| **Waits / sincronização de memória** | PROVEN | `s_waitcnt lgkmcnt(0)` e `vmcnt(0)` **derivados** da estrutura do programa, não de posição fixa de instrução |
| **Cache** | PROVEN | identidade do backend na chave; contaminação ACO↔Quasar medida nas duas direções |
| **Fail-closed** | PROVEN | toda recusa nomeia o motivo; ACO nunca é usado silenciosamente no caminho Quasar |

---

## Contagens de regressão vigentes

```
p6_device_matrix   pass=16 unsupported=0 fail=0
abi_device_matrix  pass=9  unsupported=3 fail=0
host:  xir_prog 26/16 · isa 32/13 · xirp_multi 25/55 · config 79/26
       xirp_ra 8/2 · xirp_formats 3/3
```

As três recusas de `abi_device_matrix` são wave32 deliberadas.

---

## O que bloqueia o quê

Vale registrar a dependência, porque ela determina a ordem do trabalho
restante e não é óbvia pela lista:

1. **CFG é o maior item isolado e bloqueia mais do que parece.** Não é só
   `if`/`loop`: o allocator precisa deixar de calcular live range sobre um
   índice linear e passar a calcular sobre um grafo. Enquanto isso não existir,
   qualquer shader com desvio é recusado — o que inclui a maior parte de código
   real.
2. **LDS depende de barriers**, e barriers dependem de entender a semântica de
   sincronização medida nesta peça, não presumida de outra AMD.
3. **Images/samplers dependem do ABI de descriptor de imagem**, que é um
   formato de descriptor diferente do de buffer e ainda não foi lido.
4. **64-bit e vectors são independentes** dos anteriores e provavelmente o
   caminho mais curto para ampliar cobertura de shaders reais.

O compute deixou de ser o bloqueador para operações escalares lineares. Ele
**continua** sendo o bloqueador para qualquer shader com controle de fluxo.
