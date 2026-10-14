# Matriz de compute do Quasar — Xclipse 940 / SM-S926B

A feature Vulkan de matriz cooperativa da [Paridade](../radv-integration/magellan-quasar4-parity/README.md) usa NIR/ACO e ALU de subgrupo FP16/FP32, validada em 32/64 lanes. Isso não amplia o subconjunto do backend próprio Quasar documentado abaixo, nem comprova WMMA nativa.

Atualizada em 2026-10-01 (regressão; subconjunto do backend mantido desde P5.2).
Base Mesa `26.3.0-devel`, commit
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`.

> **P71f / 0017, SM-S926B, 2026-10-01:** política de memória p71e integrada;
> scripts originais novamente ABI `9/3/0`, P6 `35/2/0`. Sem mudança no
> compilador ou promoção do subconjunto abaixo. Probes ACO P7.2 mantêm
> 3/9 padrão e 7/9 wave64, com as mesmas falhas conhecidas.
> [Evidência](../../data/devices/SM-S926B/2026-10-01-p71f-memory-fix-01/RESULTS.md).

> **P7.2, SM-S926B, 2026-10-01:** ICD 0001–0016 (`aa5c4c96…`) reexecutou os
> scripts originais: ABI `9/3/0`, P6 `35/2/0`, sem regressão. Probes novos de
> UBO/dynamic descriptors/arrays/images usam **ACO** e não promovem nenhuma
> linha do backend Quasar abaixo. Em compute image ACO local_size=1, default
> FAIL/wave64 PASS é um defeito separado, não uma regressão do install path.
> [Evidência](../../data/devices/SM-S926B/2026-10-01-p72-dxvk-audit-01/RESULTS.md).

> **Regressão no SM-S721B (2026-09-27..30):** os scripts originais desta
> matriz foram reexecutados com cada ICD gráfico (`icd_p69f`, `icd_p70n`,
> `icd_p71a`, `icd_p71b`): ABI `pass=9 unsupported=3 fail=0` e P6
> `pass=35 unsupported=2 fail=0`, idênticos ao S926B. Antes do patch 0011 havia
> falhas intermitentes por corrupção de heap (overflow do preâmbulo gráfico),
> não por compute. As linhas PROVEN abaixo continuam sendo do S926B. Ver
> [P6.9f](../../data/devices/SM-S721B/2026-09-27-p69f-01/RESULTS.md).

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
| ALU: constantes no add | PROVEN | varredura ACO neste aparelho (k = 0..100) e 16 valores executados: `1..64` no campo inline `0x80+k`, `≥65` na forma de duas palavras (`src0=255` + literal), `0` dobrado como identidade. O acoplamento antigo "+2 só sobre load no byte 0" caiu — o campo inline não depende do offset do acesso |
| ALU: constantes no add **escalar** (PUSH) | NOT TESTED | aquele caminho usa `s_add_u32` (SOP2), não `v_add_nc_u32` (VOP2). A varredura mediu a forma vetorial; o resultado não se estende |
| ALU: constantes nas outras operações | NOT TESTED | o grupo VOP2 não teve forma com constante inline dumpada; um literal é materializado em registrador antes da operação |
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
| **`if`/`else` produzindo um valor** | PROVEN | o NIR achata em `ult` + `bcsel` antes do Quasar: chega como um bloco só. 11 instr, 5 VGPRs |
| **`if` aninhado produzindo um valor** | PROVEN | dois `bcsel`, ainda um bloco. 15 instr, 6 VGPRs. Exigiu emitir o compare preguiçosamente, porque VCC é único (ver §"predicados") |
| **`for` com trip count constante** | PROVEN | o NIR desenrola; chega como um bloco. 10 instr, 3 VGPRs |
| `if`/`else` com **store** em cada ramo | UNSUPPORTED | efeito colateral condicional precisa de máscara de execução: `v_cmp`, `s_and_saveexec_b64`, corpo, restauração de `exec`. Esses encodings escalares não foram dumpados deste aparelho ainda. **O allocator não muda** — a execução continua linear — então é encoding a medir, não análise a reescrever |
| `for` com trip count **variável** | UNSUPPORTED | precisa de branch para trás e de live range sobre grafo: dentro de um laço um valor definido depois de um uso ainda está vivo na iteração seguinte, o que um índice linear de instrução não expressa |
| Phi explícito no XIR | NOT TESTED | não foi necessário até agora, porque o NIR converte os casos achatáveis em `bcsel` |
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
p6_device_matrix   pass=35 unsupported=2 fail=0
abi_device_matrix  pass=9  unsupported=3 fail=0
host:  xir_prog 27/15 · isa 32/13 · xirp_multi 28/54 · config 79/26
       xirp_ra 8/2 · xirp_formats 3/3
```

As três recusas de `abi_device_matrix` são wave32 deliberadas. As duas de
`p6_device_matrix` são o store condicional e o laço de contagem variável, cada
uma com o motivo nomeado no log.

---

## Predicados e VCC

`v_cmp_lt_u32` escreve **VCC**, um único registrador de wave: dois predicados
não podem estar vivos ao mesmo tempo. O NIR é livre para agendar os dois
compares de um select aninhado antes de qualquer um dos usos, e o segundo
sobrescreveria o primeiro.

O backend resolve isso emitindo o compare **preguiçosamente**, no ponto do
consumidor, de modo que cada live range de VCC tem uma instrução de
comprimento. Um predicado usado duas vezes emite o compare duas vezes, o que é
correto e mais barato que salvar VCC num par de SGPRs. Antes dessa correção o
caso aninhado falhava fechado (`-ENOTSUP`), nunca com resultado errado.

A consequência a ter em vista: **um predicado ainda não pode atravessar uma
instrução que escreva VCC**. Enquanto os consumidores são selects imediatos
isso não aparece; qualquer construção futura que precise de dois predicados
simultâneos vai precisar de salvamento em SGPR.

---

## O que bloqueia o quê

Vale registrar a dependência, porque ela determina a ordem do trabalho
restante e não é óbvia pela lista:

1. **"CFG" não é um item único, e a parte que o NIR resolve já funciona.** Esta
   distinção foi medida, não presumida: o RADV achata `if`/`else` em `bcsel` e
   desenrola loops de contagem constante antes do Quasar ver o shader, então
   essas formas chegam como um bloco só e passam. O que sobra são duas coisas
   bem menores e de custos muito diferentes:
   - **store condicional** precisa de máscara de execução. É *encoding a
     medir*: `v_cmp`, `s_and_saveexec_b64`, restaurar `exec`. O allocator não
     muda, porque a execução continua linear. É o item mais barato da lista.
   - **laço de contagem variável** precisa de branch para trás e de live range
     sobre grafo. Esse sim exige reescrever a análise de tempo de vida.
2. **LDS depende de barriers**, e barriers dependem de entender a semântica de
   sincronização medida nesta peça, não presumida de outra AMD.
3. **Images/samplers dependem do ABI de descriptor de imagem**, que é um
   formato de descriptor diferente do de buffer e ainda não foi lido.
4. **64-bit e vectors são independentes** dos anteriores e provavelmente o
   caminho mais curto para ampliar cobertura de shaders reais.

Avaliação honesta, revisada depois da medição: o compute deixou de ser o
bloqueador para operações escalares **e** para o controle de fluxo que o NIR
achata, que é a maior parte do `if`/`else` e dos laços de contagem conhecida.
Ele **continua** sendo o bloqueador para efeito colateral condicional, laço de
contagem variável, e tudo que está como NOT TESTED acima.

Uma avaliação anterior afirmou que controle de fluxo bloqueava "a maior parte
de código real". Isso estava errado e ficou registrado: a medição mostrou que
o NIR resolve a maior parte antes do backend. A lição é a de sempre neste
projeto — medir a fronteira em vez de inferi-la.
