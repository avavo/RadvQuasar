# Mesa NIR -> Xclipse -> GPU: milestone mínimo

## Resultado e fronteira da evidência

Confirmado no SM-S926B / Xclipse 940 / Exynos 2400, serial RQCWC05E23D,
firmware S926BXXSHDZH3, em 2026-09-08:

`SPIR-V -> Mesa spirv_to_nir -> NIR -> lowering Xclipse -> sgpu_shader_ir ->
sgpu_program_emit_add -> sgpu_submit_run -> CS -> WAIT_CS/fence -> CPU readback`.

Quatro shaders (`+1`, `+2`, `+66`, `+0x12345678`) passaram, cada um com quatro casos no caminho
NIR e os mesmos quatro no legado: 32 submits, 24 com efeito de memória e oito
controles sem dispatch. Nenhum programa/biblioteca de captura Samsung foi
aberto pelo cliente; ele recebe apenas o SPIR-V. O Mesa e o lowering executam
no próprio dispositivo, não apenas no host.

Este é o milestone de integração NIR restrita, NÃO um compilador Xclipse
genérico. A estrutura nativa fixa do emitter continua derivada de padrões
observados em capturas anteriores. Gerar bytes em C sem carregar captura não
equivale a ter descoberto a ISA independentemente.

## Implementação

Na inspeção inicial, `sgpu_shader_parse_spirv()` era a entrada do frontend,
usada pelo probe e `sgpu_pipeline_create()`. Ela permanece inalterada.
Não foi encontrada árvore Mesa nas pastas locais pesquisadas; foi obtida a
release fixa [Mesa 24.3.4](https://archive.mesa3d.org/mesa-24.3.4.tar.xz).
SHA256 do arquivo usado:
`E641AE27191D387599219694560D221B7FEAA91C900BCEC46BF444218ED66025`.

Arquivos novos em `radv-xclipse940/`:

- `include/sgpu_nir.h`: API do frontend/lowering, ownership do NIR.
- `src/sgpu_nir_frontend.c`: chama `spirv_to_nir` para compute/main, valida e
  imprime NIR bruto/canônico; usa passes universais de returns, inline,
  remoção de entrypoints extras, vars-to-SSA, copy propagation e DCE.
- `src/sgpu_nir_lower.c`: reconhece semântica NIR e recursos estritamente
  suportados, produz a representação Xclipse existente `sgpu_shader_ir`.
  Não chama o parser SPIR-V antigo e não contém encoding nativo.
- `tools/sgpu-nir-client.c`: frontend -> lowering -> emitter; compara IR e
  os 65536 bytes do programa com o legado; opcionalmente testa ambos na GPU.
- `compat/android/`: dois headers mínimos para logging/propriedades do Mesa
  usando APIs NDK públicas. Não simulam execução GPU nem alteram ABI SGPU.
- `scripts/build-mesa-nir.ps1`, `build-nir-client.ps1`, machine files `.ini`,
  `test-nir-device.ps1`: builds isolados e experimento com artefatos novos.
- `tests/run_nir_host.py`, `test_nir_evidence.py`, `test_nir_gpu_evidence.py`:
  execução offline real do frontend e auditorias das evidências preservadas.

Reutilizados sem alteração neste milestone: `sgpu_shader.c` (comparação),
`sgpu_program.c` (encoder/emitter), `sgpu_submit.c` (API SGPU), layout e IB.
O pipeline público antigo não foi trocado silenciosamente para NIR; o cliente
novo é um caminho experimental separado usando a mesma API de submit.

Mesa reutilizado: `libvtn`, `libnir`, `libcompiler` (tipos GLSL/shader enums),
`libmesa_util`, util c11, blake3 e biblioteca util auxiliar exigida pelo Meson.
Compilados sem Gallium, drivers Vulkan, OpenGL, EGL, LLVM ou ACO. Nenhuma IR3,
ISA Adreno ou backend Turnip foi copiado. NIR/SPIR-V são universais;
restrições de recursos, IR reduzida, emitter e SGPU submit são específicos
deste experimento Xclipse. A própria Mesa trata NIR como sua IR compartilhada:
[documentação NIR](https://docs.mesa3d.org/nir/index.html).

## Subconjunto aceito e rejeitado

Semântica aceita: `output_data.words[16] = parameters.value + C`, uint32,
workgroup 1x1x1, push offset 0, SSBO set 0/binding 0, struct de um membro,
runtime array com stride 4 e offset 0. Não é `out[0] = in[0] + 1`: leitura
genérica de SSBO ainda não está implementada no emitter.

NIR aceito:

- `load_const` escalar 32 bits; literais aritméticos 1, 2, 64, 65, 66,
  0x12345678, somente valores individualmente observados anteriormente.
- `mov`/copy escalar e cópias locais normalizadas pelo Mesa.
- Exatamente um `iadd` de push uint32 e literal conhecido, operandos comutáveis.
- Exatamente um `load_deref` do push e um `store_deref` do output fixo.
- Derefs struct/array e a cadeia universal
  `vulkan_resource_index(set=0,binding=0,index=0,SSBO) ->
  load_vulkan_descriptor -> deref_cast` ligada ao descriptor existente.

Rejeitados explicitamente: outros opcodes/intrinsics vivos, multiplicação,
barreiras, fluxo de controle, múltiplos loads/stores/adds, leitura de SSBO,
índice dinâmico, outros offsets/bindings/sets, tipos não uint32 nos recursos,
workgroups diferentes, volatile/coherent e literais ainda não individualmente
admitidos (por exemplo 3 e 67). Operações mortas podem ser removidas pelo DCE
universal antes da verificação. Não há encoding inventado para elas.

A API experimental limita SPIR-V a 1.0, 64 KiB, bound <=512, main compute;
verifica framing, mas NÃO é um validador de entrada hostil completo. Todos os
fixtures semânticos foram compilados por glslc e passaram no spirv-val NDK.

## Observações, refutações e hipóteses

- Observado em NIR real: SSBO não chega como deref de variável direto. A
  primeira hipótese do lowering foi refutada e a primeira tentativa retornou
  erro, preservada em `../2026-09-07-nir-01/host-first-add1.log`.
- Observado: seis literais geraram exatamente o mesmo IR/programa do legado
  no Windows. A variante com cópias locais é aceita pelo NIR, rejeitada pelo
  parser antigo e gera o mesmo checksum nativo da expressão direta.
- Observado no S926B: NIR para +1/+2/+66/+0x12345678 teve fence e efeito de memória;
  código emitido equivale byte a byte ao legado antes das mesmas relocações.
- Não observado nesta sessão: execução NIR na GPU de 64/65 ou da
  variante com cópias. Seus testes novos foram offline, apesar de existirem
  evidências anteriores desses literais no emitter/legado.
- Nenhuma nova hipótese de ISA foi adicionada. A forma literal >=65 no emitter
  antigo é mais ampla que a evidência individual; o lowering NIR é mais restrito.
- Não há ABI SGPU nova. Novidade é o frontend Mesa e o mapeamento semântico
  dos intrinsics NIR de recurso para a representação Xclipse já existente.

## Resultados GPU

Ambos os frontends deram os valores abaixo, com CS/WAIT raw=0, errno=0 e fence=1:

| Shader | Input 13579bdf | Input 2468ace0 | Input ffffffff | Sem dispatch |
| --- | --- | --- | --- | --- |
| +1 | 13579be0 | 2468ace1 | 00000000 | cafedead |
| +2 | 13579be1 | 2468ace2 | 00000001 | cafedead |
| +66 | 13579c21 | 2468ad22 | 00000041 | cafedead |
| +0x12345678 | 258bf257 | 369d0358 | 12345677 | cafedead |

Positivos: uma palavra modificada, `bad_guards=0` em todo o BO, incluindo
regiões antes/depois. Controles: zero palavras modificadas; fence não foi
interpretada como prova de shader no controle. QUERY_STATE/STATE2/FAULTS antes
e depois de todos os submits: hangs/reset/flags/fault_count zerados.

Parâmetros efetivos registrados integralmente em cada `run.log`:

- Context 1, BO list 1, handles IB/output/program/descriptor 1/2/3/4;
  fresh fd/context/BOs em cada chamada, portanto IDs reaparecem por namespace.
- BOs de 65536 bytes, alinhamento 4096; IB VA 0x08000000 (RWX),
  output VA 0x300080000 (RW), program VA 0x100240000 (RWX),
  descriptor VA 0x100050000 (RW); destino 0x300080040.
- IB 1024 bytes, alinhamento início/tamanho reportado 32/32;
  IP compute=1, instance=0, ring=1, available_rings=0x7.
- Um chunk IB id=1, length_dw=8, CS flags=0, BO list com os quatro handles.
- Fence CS seqno=1 + WAIT_CS, syncobj=none; deadline monotônico de 2 s na
  API, timeout externo do cliente 40 s. Nenhum timeout ocorreu.
- Todos os DWORDs IB, pointers/chunks, BOs, relocações, cache syncs,
  raw returns/errno e teardown constam dos logs. Nenhum submit falhou.

Não houve indicação de fault/reset nas consultas de contexto nem matches de
falhas GPU nos logcats coletados. Isso NÃO prova ausência global absoluta:
`dmesg` retornou `klogctl: Permission denied` (exit 1), preservado.
No +2, o usuário desconectou o cabo acidentalmente após a conclusão do cliente;
`logcat-after` saiu 255 e coletas seguintes falharam por transporte. Elas NÃO
foram sobrescritas. `recovery-*` coleta a reconexão: uptime continuou crescente,
sem reboot observado, logcat coletado com sucesso e sem matches de falha GPU.
O usuário confirmou a desconexão. Nenhum submit foi repetido para encobri-la.
O runner foi corrigido para reportar coleta pós-teste incompleta como erro,
mesmo quando o cliente passa.

## Build, artefatos e reprodução

Workspace: `C:\Users\alvaro\Documents\radv` (não a pasta ChatGPT homônima).
Dependencies cache: `radv-xclipse940/deps-nir-20260907/`, ignorado pelo Git;
não foi removido. Mesa fonte sem patches. A extração inicial do tar no Windows
falhou em nove symlinks de CI/docs/android sync/clang-format; esses caminhos
não entram nas bibliotecas utilizadas. Nenhum desses headers stub é usado
como runtime de GPU. Rebuild Android limpo foi confirmado em `build-android-repro`.

Ferramentas: NDK 27.0.12077973 clang18.0.1, target aarch64-linux-android34;
Meson1.7.0; Ninja1.13.2; Python3.12 para Meson/runner (Meson selecionou Python3.14
local para alguns geradores); Mako1.4.1/MarkupSafe3.0.3/PyYAML6.0.3/packaging26.3.
Host: Zig0.13.0 cc/c++ target x86_64-windows-gnu. Paths de máquina estão nos
dois `.ini`; ajuste-os se usar outra máquina. Bibliotecas de sistema Zig/Mesa
host emitiram avisos upstream de macro Windows/libunwind; o código novo do
projeto compilou em ambos os targets com `-Wall -Wextra -Werror`, sem relaxar
esses flags. Headers Mesa entram como system headers; isso não afirma build
de toda a Mesa com Wextra/Werror.

Binário Android final: `radv-xclipse940/build-nir-android-20260908-01/sgpu-nir-client`
(11903240 bytes), SHA256
`3DBDB56FB0F5C5432AB5F08ADF8F1C858973309B4C535B51A4A8E4E91FF3CCEF`.
Build manifest, snapshots de sources/headers e compile database Mesa estão ao lado.
Ele foi linkado às bibliotecas do rebuild `build-android-repro`.

Comandos a partir do workspace; sempre escolha nomes novos se já existirem:

```powershell
$py='C:/Users/alvaro/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
# Dependencies já presentes. Para reinstalá-las, use um destino vazio:
# & $py -m pip install --target <deps>/python meson==1.7.0 mako==1.4.1 MarkupSafe==3.0.3 pyyaml==6.0.3 packaging==26.3
# & $py -m pip install --target <deps>/zig-python ziglang==0.13.0
# curl.exe -L --fail https://archive.mesa3d.org/mesa-24.3.4.tar.xz -o <deps>/mesa-24.3.4.tar.xz
# tar -xf <deps>/mesa-24.3.4.tar.xz -C <deps>
# Verifique o SHA256 acima e os erros de symlink; não reextraia por cima de evidências.

./radv-xclipse940/scripts/build-mesa-nir.ps1 -OutputDirectory radv-xclipse940/deps-nir-20260907/build-android-next
./radv-xclipse940/scripts/build-nir-client.ps1 -MesaBuild radv-xclipse940/deps-nir-20260907/build-android-next -OutputDirectory radv-xclipse940/build-nir-android-next

# Reusar bibliotecas Windows já construídas:
./radv-xclipse940/scripts/build-nir-client.ps1 -HostOnly -OutputDirectory radv-xclipse940/build-nir-host-next
# Ou construir Mesa host em diretório novo: build-mesa-nir.ps1 -HostOnly -OutputDirectory <novo>
& $py radv-xclipse940/tests/run_nir_host.py --client radv-xclipse940/build-nir-host-next/sgpu-nir-client.exe --shader-tools C:/Users/alvaro/AppData/Local/Android/Sdk/ndk/27.0.12077973/shader-tools/windows-x86_64 --output data/devices/SM-S926B/nir-host-next

./radv-xclipse940/scripts/test-nir-device.ps1 -Serial RQCWC05E23D -Binary radv-xclipse940/build-nir-android-20260908-01/sgpu-nir-client -Spirv data/devices/SM-S926B/2026-09-07-nir-01/host-tests-02/add-1.spv -ReportDirectory data/devices/SM-S926B/nir-gpu-next -RemoteDirectory /data/local/tmp/radv_nir_next
# Para reproduzir +2/+66, troque só o .spv e use novos diretórios local/remoto.

& $py -m unittest discover -s radv-xclipse940/tests -p '*evidence.py'
git diff --check
```

Sem `--submit`, o cliente só compila/dumpa/compara e não abre GPU.
`--nir-only` é estritamente compile-only para fixtures que o legado rejeita;
não autoriza submit sem comparação. O script de dispositivo usa exclusivamente
`--submit`, aplica um timeout, para na primeira falha do cliente e não faz retries.

Evidências: esta pasta (+1), `../2026-09-08-nir-gpu-02/` (+2 e recuperação),
`../2026-09-08-nir-gpu-03/` (+66), e `../2026-09-07-nir-01/` (offline/build).
O teste adicional `../2026-09-08-nir-gpu-04/` validou +0x12345678 na GPU.
Cada captura ADB tem `.json` com comando exato, UTC, exit code e hash do log.
Auditorias: 98 testes de evidência passaram (88 preservados + 10 novos), além
de 23 verificações runtime host. Consulte o log final de testes/whitespace.

`evidence-tests-final.log`: 98/98. `git-diff-check.log`: vazio, exit 0.
`audit-final.json`: checks extras dos arquivos novos (no-index contra arquivo
vazio, raw 1 esperado pela adição, sem mensagens de whitespace) e scans dos
três logcats com zero matches. Scripts PowerShell novos passaram no parser.

## Ponto de parada e próximo bloqueio

Concluída a primeira integração NIR com execução verificável no subconjunto.
O próximo bloqueio técnico não é CS: é separar a representação de shader da
única forma nativa fixa. Ainda não temos lowering/encoding comprovado para
ler `in[0]` de SSBO e compor programas arbitrários. Um próximo passo pequeno
é levar a variante NIR com cópias à GPU usando referência equivalente direta;
depois, investigar uma única operação de memória por vez com evidência real.
Não expandir para graphics/WSI/ACO nem inferir ISA AMD/Adreno por semelhança.
