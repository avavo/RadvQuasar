# Cuphead diag3-avail: timeouts reais; A/B GFX user fence preparado

Data: 2026-10-02, horários UTC-03 (São Paulo). SM-S926B / Xclipse 940 / Android 16,
ADB uid 2000, sem root. Mesa `26.3.0-devel` `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`
+ produção **0001–0019**. Experimentos separados da série.

## Resultado

**MEASURED:** `diag3-avail` elimina a espera CPU até o sinal no controle de present, mas
**não resolve os stalls do Cuphead**. O contador global `GTO_S` chegou a 108, com `GPF_S=0`,
nas três sessões observadas. Não há marcador `FAULT` do diag3 nessas sessões; isso não
significa ausência de hang/reset do kernel. A causa física e o contexto culpado seguem **OPEN**.

**MEASURED:** muitas janelas de stall não têm criação/destruição de BOs. No PID 25166 há
31 registros `STALL` com `waits=0 qwait=0`, entre os 35 registros de stall/dependência/status
retidos pela captura. O problema não é explicado somente por uma dependência syncobj externa
ou por churn contínuo de alocação. Existem dependências implícitas do kernel não cobertas por
esses dois campos.

**IMPLEMENTED / PROVEN em controles nativos:** duas variantes
`diag4-uf1` / `diag4-uf0`. Ambas usam diag3-avail e consultam o reset do contexto em cada stall.
Só a UF0 retira o chunk user fence de submits GFX no **940**. Compute e outros chips não mudam.
Não é um fix confirmado, não aumenta timeout e não muda produção. **Atualização de gameplay:**
UF0 foi testado em seguida e **FAIL**; detalhes no §7. UF1 e GTA permanecem NOT TESTED.

## 1. Sessões capturadas

O sampler de 1 Hz foi iniciado às 09:43 com label `ab-20261002`. Os arquivos privados do app
podem ser removidos pelo launcher no relançamento; para os PIDs antigos, os registros do driver
vêm dos dois logcat writers persistentes. Arquivo privado ausente não significa logger ausente.

| Cuphead PID | Janela amostrada | GTO global observado na janela | Pico GPU por PID, kernel | Último valor BO do driver |
| --- | --- | --- | --- | --- |
| 18465 | 10:17:16–10:26:01 | +43; primeiro 10:18:25, último 10:23:06 | 6 153 478 144 B às 10:18:09 | 2 604 972 080 B, 122 BOs |
| 11024 | 10:26:12–11:12:19 | +1 às 10:44:20 | 2 865 143 808 B às 10:26:39 | 2 873 112 624 B, 120 BOs |
| 25166 | 11:17:21–11:31:41 | +64; primeiro 11:18:59, último 11:31:40 | 6 220 587 008 B às 11:22:52 | 2 604 972 080 B, 122 BOs |

Esses são **deltas globais simultâneos ao processo**, não contadores de culpa por PID.
O usuário informou que a sessão atual estava no menu e depois avançou ao ponto de travamento.
Não chamar a janela de menu de controle estável de gameplay. A sessão 11024 também não foi
livre de timeout, nem há evidência de que reproduziu a mesma carga durante todos os 46 min.

Nos PIDs 18465/25166, os contadores finais coincidem: 225 allocs / 107 destroys, 8 imports /
4 frees; `destroy_ref_pending=0`, `va_reuse_pending=0`. O pico temporário depois cai para
~2,6 GB; não há crescimento monotônico demonstrado. As taxas próximas aos TDRs aparecem no
[resumo temporal](evidence/session-summary.json). No snapshot durante a falha do PID 25166,
o kernel contabiliza 118 buffers / 2 597 003 264 B, todos *populated*.

Depois de encerrar o jogo, não apareceu mais processo Cuphead/GTA na lista. No snapshot
11:38:36: GTO=108, GPU busy=0, MemAvailable=6 348 708 kB, GPU total=152 449 024 B.
GTO permaneceu 108 durante os controles nativos seguintes. Isso associa o problema à carga
anterior, mas não identifica qual job/contexto causou cada timeout.

## 2. Correções do diagnóstico anterior

- `waits=0` **não** é ausência de dependências se `qwait` é diferente de zero. É necessário
  ler os dois campos e o `STALL_WAIT` correspondente.
- `winsys.import_sync_file` pode importar o merge do fence da **própria fila** com waits do
  present. Não prova que o fence pertence a outro processo; não prova que nunca sinalizou.
- `CP_STAT`/`CP_CPF_*` representam estado global da GPU. Não identificam o dono do job nem
  provam que GMR causou uma leitura que nunca voltou.
- Ausência de submit rejeitado/device loss não inocenta o contexto. Recuperação do kernel
  pode completar/cancelar fences e permitir continuação; o diag3-avail não consultava reset
  durante `STALL`, somente em fault/post-mortem.
- Bytes todos populated no instante observado enfraquecem swap GMR ativo naquele instante;
  não excluem eventos anteriores de eviction/rebind. O contador global GPF=0 não equivale a
  prova de que todo acesso/endereço é correto.
- Os detectores de lifetime são limitados à tabela local e à BO-list explícita dos CS;
  recursos BDA da lista global não ficam atribuídos individualmente. Zero alertas não fecha
  todos os riscos de lifetime.

Portanto, retirar as afirmações anteriores de "causa encontrada", "outro processo culpado"
e "memória/GMR confirmado". São hipóteses, não resultados reproduzíveis.

## 3. Experimento de uma variável: user fence gráfico

**SOURCE:** JimVulkan `a541db3351a497635f417734bd8af70cf1ce0f54` omite user fence por padrão
no Xclipse e oferece `RADV_XCLIPSE_UF=1` para restaurar. Quasar 0019 envia FENCE no GFX;
o controle nativo mostra o kernel escrevendo esse fence. Referência:
[JimVulkan/radv-xclipse](https://github.com/JimVulkan/radv-xclipse/tree/a541db3351a497635f417734bd8af70cf1ce0f54).

**SOURCE:** `amdgpu_cs.c` inclui o BO do user fence na validação e chama
`amdgpu_ttm_alloc_gart`. O bind/flush não acontece obrigatoriamente em todo submit:
`amdgpu_ttm_alloc_gart` retorna cedo se o recurso já tem GART alocado. Isso motiva um A/B,
mas não demonstra que esse caminho causa o hang.

| Variante | Base comum | Delta de submit |
| --- | --- | --- |
| diag4-uf1 | 0019 + diag3 + WAIT_AVAILABLE + STALL_CTX | user fence GFX mantido |
| diag4-uf0 | igual | sem chunk FENCE somente em GFX + PCI 0x73a0 + AC_XCLIPSE_940 |

`STALL_CTX` registra handle do contexto, sequência, retorno/errno da consulta e flags de reset.
Só interpretar flags se `reset_query=0`; reset não identifica por si só o primeiro job culpado.
UF0 usa `WAIT_CS` para observar conclusão GFX; compute continua `user_fence`. O custo de
observação pode diferir entre as variantes. Nenhum PM4/shader, feature ou timeout foi alterado.

[Addon e reprodução](../../../../quasar/radv-integration/mesa-26.3-devel/memsync-diag4-20261002/README.md).

## 4. Validação real antes da entrega

`run-diag4-controls-device.sh`, uid 2000, sem jogo aberto. Resultados das duas variantes:

| Controle | UF1 | UF0 |
| --- | --- | --- |
| 57 cenas × referência 0019 | 220/220 idênticas, missing=0 | 220/220 idênticas, missing=0 |
| Triângulo | 3/3 | 3/3 |
| opaque / native-dma | PASS | PASS |
| AHB | 14 PASS / 0 FAIL | 14 PASS / 0 FAIL |
| image-memory, 4 rodadas, 256 MiB extras | wrong=0 / guards=0 | wrong=0 / guards=0 |
| compute ~1,2 s → semáforo → GFX | PASS, wrong=0, 1182 ms | PASS, wrong=0, 1190 ms |
| chamada de zero-submit após ~800 ms (3 runs) | 0,09–0,14 ms | 0,15–0,20 ms |
| Consulta STALL_CTX nos dois rings | ret=0, flags=0 | ret=0, flags=0 |
| Marcador FAULT em todos os arquivos do recorder | 0 | 0 |
| GTO global antes/depois da rodada | 108 | 108 |
| Cuphead | NOT TESTED | **TESTED / FAIL depois da entrega (§7)** |
| GTA | NOT TESTED | NOT TESTED |

O runner legado escreve `diag3` no nome da comparação; aqui o ICD é o UF1/UF0, identificado
pelos hashes e `READY version=diag4-*`. O recorder usa o diretório comum `controls/diag`;
a checagem de fault considera **todos** esses arquivos, não só o `diag/` legado vazio.
[Logs nativos](native/) · [Manifestos/replay](manifest/).

Host: **19 testes PASS** (8 summary/timeline, 7 parser diag anterior, 4 verifier do logger);
missing counters são UNKNOWN, não zero. O coletor
agora preserva bytes UTF-8, recusa destinos existentes, faz snapshot sem parar writers e não
salva erro de `cat` como se fosse log válido. READY é buscado também no logcat persistente.

## 5. Pacotes e próximo passo

ZIPs ARM64/API34 têm apenas `meta.json` e `vulkan.quasar.so` na raiz; hashes remoto/local
conferidos. Download do PC e `/sdcard/Download/`, sem importar/selecionar automaticamente.

| Artefato | Bytes | SHA-256 |
| --- | --- | --- |
| ZIP diag4-uf1 | 4 409 622 | `90209cffdc6575e3070269482171f4ded244fe33b48a7cfcd4d56357328b2d1c` |
| SO UF1 | 18 301 472 | `d82042d9324234d692ec74e1b7c34dd966a38a7d6ec621b0a93fd7ab6a632dbc` |
| ZIP diag4-uf0 | 4 409 675 | `bd42a8f06cd12ab30d1b13f6ec7a6f55562a18b30713d2dc0a64dba0e9808cd9` |
| SO UF0 | 18 301 504 | `b95cf37d9c1ab10a79f3f1e85a33de17302fb72dd428c2276ec00fa58989cabd` |

No Ludashi, manter runtime, BCn/auto, DXVK e variáveis existentes; trocar **somente ICD**.
UF0 já reproduziu o stall (§7): não repetir como experimento pendente. Se começar a travar o
aparelho, coletar snapshot e fechar para evitar TDRs contínuos. UF1 como controle equivalente e Samsung
com a mesma carga, se disponível. Medir deltas GTO/GPF, STALL_CTX, BO/VA/imports e proveniência.
Corrupção visual constante continua **OPEN**, separada da sobrevivência/fluidez.

## 6. Preservação e limites

Capturas locais ignoradas `quasar/build-memsync-capture-review-20261002-01..07`; 02 é parcial
por erro antigo de decode, mantida. 03..06 preservam all-logcat, amostras, metadata e arquivos
privados que ainda existiam. A captura 03 também contém candidatos inválidos gerados pelo
coletor antigo (saída de cat com erro); eles foram preservados como bruto, **não são evidência
de driver/GPU**. Os resumos usam somente linhas QUASAR_DIAG válidas. Snapshot 06 encerra a
janela diag3-avail; 07 captura gameplay UF0.
`session-timeline.json` integral está no capture 06; `session-timeline-final.json` no 07.
Hash dos arquivos privados no [manifesto](manifest/capture-sha256.json).
Só markers diagnósticos e contadores de kernel selecionados são publicáveis; ENV/logcat de
outros apps não foram incluídos.

Sem root não há dmesg/ftrace para atribuir o primeiro timeout a um job. Snapshots não são
atômicos: sampler, logcat e arquivo privado têm instantes de corte diferentes. O início/fim
amostrado não é duração de gameplay. Série de produção permanece 19 patches; workspace e
mirror são a mesma junction. Controle UF1/Samsung equivalente e causa física ainda não concluídos.

## 7. Gameplay UF0 — stall reproduzido pelo usuário

**MEASURED + relato do usuário:** PID 23037, `READY version=diag4-uf0 baseline=0019`.
Janela sampler 11:44:09–11:48:21: **GTO 108→133 (+25)**, GPF=0. O arquivo privado puxado
depois registra **GTO=134** às 11:48:27; cortes diferentes, não um erro de contagem.
O usuário confirmou a travada novamente no Cuphead.

Primeiro stall salvo: **seq 34879**, `waits=0 qwait=0`, `wait_cs=busy`, idade 2018 ms,
`STALL_CTX reset_query=0 flags=0x0`. No stall seguinte, seq 35295: `qwait=10`, fence
materializado pendente importado pelo merge da fila, e `flags=0x1`. Consultas posteriores
continuam `flags=0x1`, sem marcador FAULT do addon.

**SOURCE + MEASURED:** UAPI define RESET=1, GUILTY=4. `amdgpu_ctx_query2` da fonte S926B
define RESET quando o contador global de reset mudou desde a criação do contexto; GUILTY
é uma verificação distinta de `ctx->guilty`. Portanto flags=1 **confirma reset durante a
vida do contexto**, mas **não acusa esse contexto nem prova que outro seja culpado**.
Nenhuma consulta capturada marca GUILTY. Não inverter isso em prova de inocência.

Na falha: kernel 124 buffers / **2 597 298 176 B, todos populated**; driver 128 BOs /
2 605 266 992 B, alloc=231/create, 107/destroy, imports=8/4. MemAvailable ~4,42 GB,
PSI avg10=0; esses contadores permanecem iguais em vários ciclos de timeout. Pico de loading:
kernel 6 153 478 144 B às 11:45:05; pico driver/VA 6 228 555 824 B.

**Conclusão limitada:** sem user fence GFX no 940, o stall/TDR ainda ocorre.
**REJECTED como correção suficiente**, não exclusão universal da participação desse caminho.
O ganho desta build é evidência de reset durante STALL; não uma melhora de estabilidade.
UF1 no mesmo gameplay ainda é controle pendente; não criar outro ZIP especulativo nem
alterar uma segunda variável sem uma pergunta concreta.

[Resumo UF0](evidence/uf0-gameplay-summary.json) ·
[markers filtrados](evidence/cuphead-uf0-diagnostic-markers.log).
Próxima análise: atribuir o primeiro CS sem waits e a carga de rendering/imagens anterior
ao primeiro TDR; reset/fence posterior não basta para localizar a causa inicial.
