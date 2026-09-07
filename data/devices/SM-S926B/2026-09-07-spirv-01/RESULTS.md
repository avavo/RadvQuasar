# Frontend SPIR-V restrito → emissor C → GPU — 2026-09-07

## Avanço confirmado

O executável recebeu SPIR-V, reconheceu seus tipos/recursos/fluxo de dados,
produziu uma IR restrita e emitiu código nativo em C, executado pelo submit próprio
no S926B. Nenhum arquivo de programa capturado nem ICD Samsung foi necessário
para compilar/submeter durante essas execuções. O backend nativo utiliza as
sequências que foram determinadas e verificadas nas capturas anteriores.

Módulos novos `include/sgpu_shader.h` e `src/sgpu_shader.c`, integrados ao Meson
e ao script de build NDK. API `sgpu_shader_parse_spirv(words, bytes, &ir)`;
IR contém constante da soma, índice de saída e local size. O probe entrega a
constante extraída da IR a `sgpu_program_emit_add`.

O frontend verifica ligações entre IDs, em vez de números fixos ou nomes de
variáveis. A versão sem nomes/com IDs compactados também passou: o OpLoad muda
de IDs `[6,19,18]` para `[10,24,23]`; ambos produzem o mesmo programa nativo.

## Contrato aceito

- SPIR-V1.0, capability Shader, Logical/GLSL450, entrada compute `main`;
- local size1/1/1, uma função sem parâmetros e um bloco linear;
- um push constant uint32 no offset0;
- SSBO set0/binding0, runtime array uint32 stride4, estrutura offset0,
  representação Uniform+BufferBlock (Vulkan1.0);
- acesso ao push, load, IAdd por constante1/2/64/65/66, acesso ao índice16,
  store, return;
- nenhuma operação, recurso, decoração sem suporte ou fluxo extra.

Limites defensivos: módulo até64KiB, bound até512, verificação de framing,
tipos/pointers/IDs únicos, referências, decorações e uso dos nós aceitos.
Retornos -EINVAL para framing/IDs inválidos, -ENOTSUP para contrato sem suporte.
A IR de saída só é escrita no sucesso. Reconhecedor de subconjunto; não substitui
um validador completo de SPIR-V. Módulos válidos mas fora do padrão são rejeitados.

## Hardware e controles

| Log | Entrada SPIR-V / valor CPU | Readback / resultado |
| --- | --- | --- |
| prepare66 / final-prepare | add66 | preparação sem CS |
| compact-prepare | add66 sem debug, IDs novos | mesmo BO nativo antes de relocação |
| submit66 | add66, 13579BDF | 13579C21, fence e memória PASS |
| compact-submit | compacto66, 2468ACE0 | 2468AD22, fence e memória PASS |
| wrap66 | compacto66, FFFFFFBE | 00000000, fence e memória PASS |
| submit1 | add1, 13579BDF | 13579BE0, fence e memória PASS |
| no-dispatch | compacto66 | fence, CAFEDEAD, zero mudanças |
| parse1/2/64/65 | quatro módulos distintos | contrato reconhecido, preparação PASS |

Quatro submits positivos: exatamente uma palavra escrita,16383 guardas intactas.
Nos submits, arquivos de programa/descritor apontam para /does-not-exist.
Logs mostram `program_source=spirv`, constante derivada da IR, nenhuma linha
reference=SGPU_*. Expectativa de resultado CPU permanece separada e deve coincidir
com o contrato declarado; essa opção não seleciona o código quando SGPU_SPIRV
está ativo. USER_DATA2 contém a entrada original; IB sem WRITE_DATA.

Dez fixtures foram rejeitadas antes de abrir o render node: subtração, binding1,
local size2, índice17, constante67, magic errado, word count excessivo, store
ausente, store duplicado e arquivo truncado. Logs final-reject-* preservam
exit1, parse_rc=-22/-95, gpu_opened=0 e ausência de INFO/CTX/CS.
Subtração/binding1/local2/índice17/constante67 passaram no spirv-val Vulkan1.0:
são exemplos de SPIR-V válido mas fora do contrato. Fixtures malformadas são
identificadas separadamente. Compacto passou no spirv-val.

## ABI / retornos / contexto

Cada submit: context1; BO list1, handles1/2/3/4 prioridade0, BOs64KiB/alinhamento4096.
IB h1 VA0x08000000 RWX,1024 bytes/256 DWORDs; saída h2 VA0x300080000 RW,
alvo0x300080040; programa h3 VA0x100240000 RWX; descritor h4 VA0x100050000 RW.
Metadata em0x100050140, origem zerada. COMPUTE IP1 instance0 ring1, rings0x7,
alinhamentos IB32/32. CS flags0, um chunk IB id1 length_dw8 flags0, pointers uint64.
Syncobj nenhum; seqno1/WAIT_CS, prazo absoluto monotônico2s e timeout externo15s.
CACHESYNC GPU antes, CPU depois do fence. CS/WAIT_CS raw0 errno0, wait status0.
Todos os contextos submetidos: hangs/reset/state2_flags/fault_count zero antes/depois.
Logs incluem endereço/chunks/IB inteiro, raw returns/errno, estados e teardown.

Dmesg antes dos submits/depois negado(exit1); logcat kernel vazio, filtrado salvo.
As consultas UAPI não fornecem diagnóstico global kernel. Sem reboot/root/limpeza
de logs ou sobrescrita das evidências anteriores.

## Artefatos / builds / reprodução

Build01 fez reconhecimento/preparação e primeira bateria de rejeições.
Build02 acrescentou verificação explícita do tipo dos componentes de
gl_WorkGroupSize; todas as rejeições foram repetidas e todos os submits desta
série usam build02. Ambos compilados com -Wall/-Wextra/-Werror e análise estática.
Fontes/header do frontend e emissor incluídos nos snapshots/manifests.

- `radv-xclipse940/build-shader-spirv-20260907-01` e `...-02`;
- fixtures/manifest.json e fixtures/*.spv, produzidos por make_spirv_fixtures.py;
- fixtures/compact66.spv: spirv-opt --strip-debug --compact-ids sobre SPIR-V66;
- program66.bin e compact66.bin: saídas Android idênticas à captura nativa66;
- JSONs junto aos logs: comandos exatos, horários, exitCode e SHA256.

SHA256 build02: 8FB3AD415448E4A6E3912401E0EA352CEC6004E7EEDBDBA30EEEF8472F0F5D68.
SPIR-V66: 5F7F9828EBB4960EBF3DCC42A2BDFA57106D9FCD7DB265046DED554AA7EF98B9.
Compacto66: 19998A27C1787A88C888C74D2088B3B9ED8CCF15817A506A14C7E2C97654DF72.
Programa nativo66: 832D8FD3B91F5AD04EAF8E33C325019EE099D3373A08F17083EB6819B46DF4F3.
identity.log registra firmware S926BXXSHDZH3 e hashes remotos.

Reprodução com os arquivos desta sessão:

```sh
SGPU_SPIRV=/data/local/tmp/radv-spirv-20260907-01/add66.spv \
SGPU_EXPECT_ADD_CONSTANT=66 SGPU_SYNTH_DESCRIPTOR=1 \
SGPU_PROGRAM_VA=0x100240000 SGPU_METADATA_MODE=split-zero-original \
SGPU_SHADER_BO=/does-not-exist SGPU_DESCRIPTOR_BO=/does-not-exist \
timeout 15 /data/local/tmp/radv-spirv-20260907-02/sgpu-shader-probe --submit 0x13579bdf
```

SGPU_SPIRV e seleção manual SGPU_EMIT_PROGRAM são mutuamente exclusivos.
Frontend aceita apenas o contrato acima. Não há Vulkan ICD, pipeline geral,
entrada NIR, register allocator ou suporte a shaders arbitrários neste marco.
Cinco auditorias novas verificam renumeração/native bytes, execução GPU,
rejeições antes da GPU, constantes/controles e proveniência. Total64 passaram.

## Parada / próximo bloqueio

Agora o caminho parte de SPIR-V e termina em efeito GPU, para um subconjunto
explícito. Refutada: necessidade de nomes/IDs fixos ou de escolher manualmente
o programa nativo para executar esse subconjunto. Ainda não é suporte geral a
SPIR-V ou RADV funcional.

Próximo trabalho de integração: extrair o ciclo de criação de recursos e submit
do probe para uma API do backend que aceite a IR/programa e retorne fence/erro,
mantendo a instrumentação e testes existentes. Depois introduzir objetos de
pipeline/descriptor e expandir a IR conforme evidências. ISA/ABI geral,
rendering/WSI e cold boot seguem pendentes.
