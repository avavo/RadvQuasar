# Constantes 64/65 e construção restrita de programa — 2026-09-07

## Último estágio comprovado

No S926B, somas +64/+65 executaram por submit próprio com fence, efeito de
memória e guardas intactas. Depois, o programa +65 construído localmente a
partir do template +2 também executou. A construção produz bytes idênticos à
captura +65; ainda depende do programa-base Samsung, sem compilador independente.

O estado anterior era +1/+2, com diferença isolada de um byte. Foram concluídas
três etapas nesta sessão: captura/validação +65, captura/validação +64 e
construção offline restrita com execução do resultado +65.

## Representação observada

| Constante | DWORD em +0x0c | DWORD extra em +0x10 | Evidência |
| --- | --- | --- | --- |
| 1 | 80008102 | não | série add1 |
| 2 | 80008202 | não | série add2 e baseline desta sessão |
| 64 | 8000C002 | não | capture64 e submit64/wrap64 |
| 65 | 8000FF02 | 00000041 | capture65 e submit65/wrap65/constructed65 |

O BO64 difere do BO2 apenas no byte +0x0d, 82→C0. O BO65 tem a forma FF e
quatro bytes adicionais contendo 65; o trecho que estava em [0x10,0x134) passa
para [0x14,0x138). A metadata continua em +0x140. Todo o estado de registradores
do dispatch foi conferido com `decode-reference.py` antes dos submits. O IB
independente de +2/+64/+65 permanece idêntico para mesma entrada.

Refutado pelo compilador e pela execução: extrapolar `0x80+n` para representar
65 neste template. A descrição “forma compacta para64 / literal adicional para65”
é sustentada pelas capturas e readbacks. Não foi demonstrado que FF tenha o
mesmo significado em todas as instruções, nem que todo o intervalo1..64 tenha
sido testado. Não se conclui compatibilidade ISA AMD/GFX10 ou ACO.

## Execuções e controles

| Log | Entrada | Operação / saída | Fence e memória |
| --- | --- | --- | --- |
| vendor65 | 13579BDF | +65 → 13579C20 | Vulkan Samsung PASS |
| baseline2 | 13579BDF | +2 → 13579BE1 | submit próprio PASS |
| submit65 | 13579BDF | +65 → 13579C20 | submit próprio PASS |
| wrap65 | FFFFFFBF | +65 → 00000000 | submit próprio PASS |
| no-dispatch65 | 13579BDF | CAFEDEAD | fence concluído; zero mudanças |
| vendor64 | 13579BDF | +64 → 13579C1F | Vulkan Samsung PASS |
| submit64 | 13579BDF | +64 → 13579C1F | submit próprio PASS |
| wrap64 | FFFFFFC0 | +64 → 00000000 | submit próprio PASS |
| no-dispatch64 | 13579BDF | CAFEDEAD | fence concluído; zero mudanças |
| constructed65 | 2468ACE0 | +65 → 2468AD21 | arquivo construído, submit próprio PASS |

Prepare64/65 passaram sem CS. Cada positivo independente alterou uma palavra
e preservou 16383 guardas. A entrada original está em USER_DATA2; o resultado
esperado é calculado somente para comparação CPU. IB sem WRITE_DATA. Controles
sem dispatch preservaram a saída inteira. Não houve falha de submit nesta série.

## Parâmetros / observabilidade

Context1 novo por processo; BO list1, quatro handles1/2/3/4 com prioridade0.
BOs65536 bytes/alinhamento4096: IB h1 VA0x08000000 RWX; saída h2 VA0x300080000 RW,
alvo0x300080040; programa h3 VA0x100240000 RWX; descritor h4 VA0x100050000 RW.
Metadata separada em0x100050140, bloco original zerado. Instruções capturadas
ou construídas preservadas durante essa relocação de metadata.

IB1024 bytes/256 DWORDs, alinhamento início/tamanho32/32. COMPUTE IP1 instance0
ring1, rings0x7. CS flags0, um chunk IB id1 length_dw8 flags0, pointers uint64.
Syncobj nenhum; fence CS seqno1/WAIT_CS. Timeout absoluto monotônico2s; externo15s.
CACHESYNC GPU antes e CPU após fence. CS/WAIT_CS raw0 errno0, wait status0.
Estados antes/depois de cada submit independente: hangs/reset/state2_flags/
fault_count zero. Logs preservam todos os DWORDs, chunks/endereços CPU, raw
returns/errno, handles/VAs, estados e teardown.

Referências Vulkan usam VkFence2s/timeout externo20s e o capturador anterior;
registram ioctls/chunks/BOs sem as consultas extras de estado/fault do probe.
Dmesg antes/depois/final negado (exit1 preservado), logcat kernel vazio; logcat
filtrado preservado. Não há diagnóstico kernel global completo. Sem reboot,
root, limpeza de logs ou sobrescrita de evidências anteriores.

## Construção offline restrita

`radv-xclipse940/tools/sgpu-constant-template.py` aceita somente o snapshot add2
com tamanho/SHA256 conhecidos. Para constantes1/2/64 usa os DWORDs observados;
para65 insere o DWORD literal e desloca o trecho observado, consumindo quatro
bytes do espaço zerado antes da metadata. Verifica o hash integral de cada
saída contra a captura correspondente antes de criar arquivos.

Aceita exatamente1,2,64,65; rejeita outras constantes e fontes alteradas.
O diretório de saída deve ser novo; arquivos abertos em modo exclusivo.
`constructed/` contém quatro BOs e manifest com SHA256, fonte e hash do gerador.
Todos os BOs produzidos coincidem integralmente com suas capturas. O arquivo
constructed/add65.bin foi enviado à GPU e validado; o gerador em si é offline.

Reprodução offline, a partir da raiz (usar diretório de saída ainda inexistente):

```powershell
python radv-xclipse940/tools/sgpu-constant-template.py `
  data/devices/SM-S926B/2026-09-07-add2-01/capture-add2/cs-001-map-009-h10-va100040000.bin `
  data/devices/SM-S926B/novo-experimento/constructed
```

Isso estabelece uma transformação verificável entre quatro programas conhecidos.
Não aceita GLSL/SPIR-V/NIR, não escolhe registradores e não gera programas gerais.

## Artefatos / hashes / testes

Builds novos: `build-reference-add65-20260907-01`,
`build-reference-add64-20260907-01`, `build-shader-constants-20260907-01`, todos
sob radv-xclipse940. Referências incluem fontes/GLSL/SPIR-V/assembly/manifest;
probe inclui snapshots e análise estática sem diagnóstico.
Build permite AddConstant64/65, exclusivo de AddOne/AddTwo. Expectativa CPU
SGPU_EXPECT_ADD_CONSTANT64/65 igualmente exclusiva; defaults preservados.

SHA256:

- probe: D74B5A4C65C05B906C5E9F6312A56755B0AAFE09B69FD2CD7492BB0E8E22D3E1;
- programa64: 3E80C8C9280EA0B78478789CFC84A916F3ADAC0EF33DA9764D4F5A473A1506B7;
- programa65: 309ECC2BAC68833990DE60D6B25EF9308BEDB00F711E0E4EA04DB6CE89B7B0DF.

Diretório remoto `/data/local/tmp/radv-constants-20260907-01`; referência64 no
subdiretório ref64. Capture64/capture65 locais têm14 dumps/1576960 bytes cada.
identity64/identity65/constructed-identity registram hashes remotos; firmware
S926BXXSHDZH3. JSON adjacente a cada log registra comando, horário, exitCode/hash.

Seis testes novos em test_constants_evidence.py auditam fronteira observada,
efeitos/inputs/contextos, IB/controles, proveniência, construção byte a byte e
rejeição de entradas fora do domínio. Total51 auditorias direcionadas passaram.

## Ponto de parada / próximo bloqueio

O fluxo BO→VA_MAP→BO_LIST→IB→CS→fence→readback está comprovado também para o
programa produzido pelo gerador restrito. O bloqueio deixou de ser reproduzir
essas constantes e passou a ampliar o domínio sem depender de suposições.

Próxima sequência: capturar +66 para verificar se somente o literal de65 muda;
comparar com o template existente e conferir recursos. Depois testar uma
transformação restrita65→66 com comparação integral ao compilador e readback.
Só após ampliar essas evidências considerar geração sem captura por constante.
Compilador independente, ISA/ABI geral, papel de USER_DATA1, cold boot, RADV e WSI
continuam pendentes.
