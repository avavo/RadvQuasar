# Relocação de saída e descritor — 2026-09-07

## Confirmado no S926B

O shader conhecido executou por submit próprio com o BO de saída em duas VAs
novas e com o BO do descritor em outra VA. Depois, um descritor de 16 bytes
construído pelo probe substituiu o snapshot Samsung. Seis submits positivos
(incluindo baseline) passaram com fence e readback; controle combinado sem
dispatch passou com fence, mas zero palavras alteradas.

O programa nativo e seus dados internos não foram modificados. Esta sessão
continua [o primeiro shader independente](../2026-09-07-shader-01/RESULTS.md),
sem reabrir a análise geral nem repetir a captura vendor. A única entrada offline
necessária no modo construído é o BO do programa capturado anteriormente.

## Experimentos sequenciais

| Log | Hipótese / mudança | Resultado |
| --- | --- | --- |
| [baseline](baseline.log) | Novo build, endereços antigos | Fence + 0x13579BDF |
| [prepare-low](prepare-low.log), [submit-low](submit-low.log) | Saída 0x300080000 → 0x300180000; descritor DWORD0 0x80000 → 0x180000 | Preparação e execução passaram |
| [prepare-high](prepare-high.log), [submit-high](submit-high.log) | Saída 0x300180000 → 0x400180000; DWORD1 3 → 4 | Preparação e execução passaram |
| [descriptor-prepare](descriptor-prepare.log), [descriptor-submit](descriptor-submit.log) | Saída baseline; descritor 0x100050000 → 0x100150000; USER_DATA3 0x50000 → 0x150000 | Preparação e execução passaram |
| [constructed-prepare](constructed-prepare.log), [constructed-submit](constructed-submit.log) | VAs baseline; construir quatro DWORDs, zerar todo restante do BO; não abrir snapshot do descritor | Preparação e execução passaram |
| [combined-submit](combined-submit.log) | Combinar mudanças já validadas; saída 0x400180000, descritor 0x100150000 construído; valor 0x2468ACE0 | Fence + readback correto |
| [combined-no-dispatch](combined-no-dispatch.log) | Apenas substituir dispatch por NOPs | Fence conclui; saída inteira 0xCAFEDEAD |

Não houve falha de submit/timeout/reset observado nas consultas dos contextos.
Todos os positivos alteraram exatamente uma das 16.384 palavras, mantendo 16.383
guardas. Contexto1 por FD/processo novo, hangs=0/reset=0/state2=0/fault_count=0
antes/depois. CS raw=0 errno=0 seqno1; WAIT_CS raw=0 errno=0 status0. Tempo limite
MONOTONIC+2s, timeout externo15s. Cleanup explícito passou, sem medição de leaks.

## ABI delimitado pela evidência

- Para este descritor raw-buffer, DWORD0 e os valores testados em DWORD1
  transportam as partes baixa/alta da VA de saída. Confirmados DWORD1=3 e 4;
  não extrapolar isso para todos os bits de DWORD1, stride, outros formatos ou
  todo o espaço virtual de 48 bits.
- DWORD2=65536 e DWORD3=0x30014FAC foram mantidos. A semântica completa de seus
  bits ainda não foi decodificada. Foi refutada a necessidade de importar o
  pool inteiro do vendor para esta escrita: 16 bytes + resto zero bastaram.
- USER_DATA3 pode apontar para outro offset dentro da mesma região alta
  0x1_00000000. USER_DATA0=0x10000 foi mantido; sua convenção completa e a
  relocação do descritor para outra região alta ainda não foram testadas.
- Programa continua em VA0x100040000; PGM_LO=0x01000400, USER_DATA1=0x40140.
  Não há relocação de código/metadata demonstrada, nem compilação ACO.

Parâmetros restantes preservados: BOs64KiB handles1/2/3/4 (IB/saída/programa/
descritor), IB VA0x08000000, 1024 bytes, alinhamento4096 (mínimo consultado32/32),
IP1/instance0/ring1, lista1/quatro prioridades0, um chunk IB id1/length_dw8,
flags CS/IB0, fence seqno via WAIT_CS, sem syncobj. Logs contêm VAs, descritor,
todos os DWORDs do IB, cache ops, ioctl raw/errno e estados de contexto.
O IB positivo só contém SET_SH_REG, DISPATCH_DIRECT, ACQUIRE_MEM e NOP;
não há WRITE_DATA para simular a saída do shader.

## Alterações e artefatos preservados

`sgpu-shader-probe.c` ganhou opções de ambiente limitadas a VAs testadas:

```text
SGPU_OUTPUT_VA=0x300180000 ou 0x400180000
SGPU_DESCRIPTOR_VA=0x100150000
SGPU_SYNTH_DESCRIPTOR=1
```

Defaults mantêm o experimento anterior. `shader_ib` agora recebe a VA do
descritor e escreve sua parte baixa em USER_DATA3. `SGPU_SKIP_DISPATCH=1`
continua sendo o controle negativo. Não é uma API geral de relocação.

Builds com snapshots/manifests e análise estática sem diagnóstico:

- `build-shader-reloc-20260907-01`: `C785E0B6BD6F09AAD197529FDBC9E2AC78FD1CE3475D81EAB8A5EC6FE578363A`
- `build-shader-reloc-20260907-02`: `C3BF552F84560CEAB5E590E1868E84BD6DCC0DB856E9F4263B2110734F417556`
- `build-shader-reloc-20260907-03`: `648F7908527F0084E59A57182B3593BFFD7FDFFB508ED65BEEF1D1F207313011`

Diretórios remotos correspondentes `/data/local/tmp/radv-reloc-20260907-01/02/03`
(sufixos distintos, não diretórios aninhados). Fonte do programa permanece a
captura03 anterior, SHA256 `8D8B8AF7C575A21887D9B3D84131C1375560C9EA566165515EE4C42269C409F4`.
Cada JSON adjacente ao log registra o comando exato, horário, exitCode e hash.
O novo teste `test_relocation_evidence.py` verifica seis grupos de invariantes;
é auditoria de evidência salva, não execução GPU no host.
`artifacts.json` lista também os snapshots e relatórios deste diretório com
tamanho e SHA256; sua própria entrada não é usada para validar o hash do conjunto.

Dmesg após testes negado; buffer kernel do logcat vazio; logcat filtrado não
expôs diagnóstico GPU útil. Não houve captura dmesg imediatamente antes desta
série; a observabilidade de faults/resets é a consulta UAPI antes/depois de cada
submit. ADB shell sem root, build S926BXXSHDZH3. Nenhuma mudança em SELinux,
reboot, exclusão ou sobrescrita de evidência anterior.

## Ponto exato de parada

Saída relocável nos endereços testados e descritor próprio relocável dentro da
região alta1 estão comprovados. O port ainda usa o BO de programa Samsung de
64KiB com dados internos opacos e VA fixa.

Próximo experimento: separar/identificar programa e metadata apontada por
USER_DATA1, depois testar relocação do BO de programa com os ponteiros derivados
ajustados, sem alterar instruções. Alternativamente, variar um único índice no
GLSL de referência para localizar a mudança de offset no código nativo. Não
submeter instruções presumidas GFX10 nem iniciar ACO antes dessa correlação.
