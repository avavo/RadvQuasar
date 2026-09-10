# Revisão técnica de addressing SSBO — sem generalização

## Veredito

**Não existe evidência suficiente para aceitar offsets arbitrários.** Existe
evidência forte para uma contribuição ao endereço efetivo codificada no byte
0x1c deste programa, nos três pontos observados. `base | (index << 2)`, restrito
a índices0/1/2 e +1, reproduziria exatamente a tabela atual; isso seria somente
uma refatoração offline, não descoberta de regra geral. Não alterei o emitter.

Classificação usada: **A** observado em execução no hardware, **B** comprovado
offline nos artefatos/código, **C** correlação forte, **D** hipótese não provada.
As categorias de reutilização Mesa abaixo usam outra coluna, explicitamente.

## 1. Comparação integral, não apenas do shader

Ferramenta nova: radv-xclipse940/tools/review-ssbo-addressing.py. Lê as três
capturas históricas e gera manifestos SHA256, bytes dos IBs e todos os offsets
alterados, sem modificar fontes. Fontes: ssboread-reference-01, three-steps-01,
index2-reference-01, todas em data/devices/SM-S926B/2026-09-08-*.

Cada captura contém os mesmos **14 BOs, 1.576.960 bytes**. Nas três comparações
pareadas, somente dois BOs diferem. Nenhum arquivo está ausente. **B**

| Componente | Resultado integral | Classe |
| --- | --- | --- |
| Programa h10 VA100040000, 65536 bytes | Um byte em0x1c; DWORD0x1c: e0500000 / e0500004 / e0500008 | B |
| Metadata programa0x140..0x14f | Idêntico, assim como TODO o restante do programa | B |
| Dados h9 VA300080000, 65536 bytes | Duas palavras por par mudam: local antigo volta a cafedead, novo recebe13579bdf | B |
| Descritor h11 VA100050000, 262144 bytes | Inteiramente idêntico, não só os16 primeiros bytes | B |
| Outros11 BOs | Inteiramente idênticos | B |
| IB30002a000,192 bytes; IB300090000,224 bytes | Mesmos endereços, tamanhos e conteúdo integral | B |
| USER_DATA/SH escritos pelos IBs | Idênticos entre os três índices | B |
| Mapas/handles/VA/tamanhos | Correspondência exata dos14 snapshots | B |

O byte de código muda00→04→08. Em dados, pares0/1 alteram offsets0/4;
0/2 alteram0/8;1/2 alteram4/8. Cada par tem **9 bytes alterados no conjunto**:
um no programa, oito nos dois DWORDs de dados. JSONs diff-*.json contêm cada
offset e valores little-endian antes/depois. Essa é uma precisão importante:
“só um DWORD muda” vale para o programa, não para todo o experimento.

O valor de entrada foi movido junto com a variante de código, deliberadamente.
Isso é uma variável correlacionada, não uma alteração desconhecida de descritor.
A comparação não mede isoladamente todos os efeitos possíveis de um patch com
dados fixos. Guards e testes independentes enfraquecem explicações alternativas,
mas um BO com sentinelas distintas por posição tornaria a seleção ainda mais
diagnóstica em testes futuros. **C**

Capturas são pré-CS: sgpu-capture-ioctl.c faz mmap/dump antes do syscall real.
Não são snapshots pós-completion nem dump completo de registradores/firmware.
IBs idênticos não provam identidade de todo estado implícito da GPU. **B/D**

## 2. O que o hardware realmente prova

Os relatórios SSBO encoding, three-steps-02/03 e index2-gpu-01/03 registram
programas gerados em C, sem leitura de captura, com input0/1/2 e output16.
Há resultados normais distintos, wrap, fence/WAIT, guards e no-dispatch; as
126 auditorias foram reexecutadas nesta revisão e passaram. **A** para os
casos históricos executados; **B** para a reauditoria de logs, não nova execução.

Com as demais condições fixas, cada forma seleciona a palavra esperada e soma1.
Atribuir a diferença a uma contribuição de endereço de leitura é **C**.
Chamar o DWORD de uma instrução AMD específica ou afirmar uma máscara é **D**.
Os dados não provam execução genérica de load_ssbo, nem robust buffer access.

## 3. Hipóteses que os três pontos não separam

| Modelo | Compatibilidade e teste discriminante |
| --- | --- |
| Byte displacement contíguo | Compatível com0/4/8; testar carry além do byte |
| Índice de DWORD armazenado em bits[...:2] | Exatamente indistinguível do anterior para uint stride4; mudar layout/stride mantendo acesso escalar |
| Índice sem shift nos bits baixos | Contradiz00/04/08 como descrição literal; ainda possível se outro campo/controlador multiplica/interpreta os bits |
| Campo mascarado ou com bits reservados | Compatível; bits não exercitados podem ser truncados, reservados ou mudar formato |
| Campo combinado com flags | Compatível; e0500000 pode conter campos fixos que não identificamos |
| Campo dividido entre DWORDs | Não observado nestes pontos; não excluído para offsets maiores |
| Formato compacto por intervalo | Compatível; carries podem mudar tamanho/programa/registradores em vez de somente um campo |
| Endereço absoluto/código-PC relativo | Muito menos plausível: endereços elevados e programa relocado; contribuição relativa ao recurso é mais consistente. Não atribuir unidade exata sem prova |

Nenhum conjunto finito de exemplos elimina regras arbitrárias/tabelas ad hoc.
O objetivo experimental é separar modelos úteis de engenharia, não provar uma
ISA inteira por interpolação. No momento, não há base para privilegiar12 bits.

## 4. Largura, unidade e tamanho de elemento

União dos bits variáveis observados no DWORD: **0x0000000c**. Só bits2 e3 foram
exercitados; bits0/1 ficaram0 e todos os demais ficaram constantes. **B**
Isso prova duas posições variáveis, não um campo contíguo de largura determinada.
Se escolhermos a hipótese de byte offset contíguo, são necessários ao menos4
bits para representar8; ela ainda pode ter8/12/16/32 bits, formato descontínuo ou
compacto. Nem sinal, máscara, carry nem valor máximo são conhecidos. **D**

SPIR-V/GLSL e NIR demonstram uint32, ArrayStride4, membrooffset0 e set0.binding0.
O lowering exige explicitamente esses valores. Logo os endereços SEMÂNTICOS
0/4/8 bytes estão determinados. **B** Isso NÃO identifica a unidade física do
campo nativo: byte displacement e índice de DWORD deslocado em2 bits têm a
mesma codificação neste domínio. Precisamos variar stride/membrooffset sem
trocar o tamanho do load, antes de atribuir semântica geral ao campo. **D**

## 5. Descritor, VA, metadata e mudança push/SSBO

SH2e40=10000,2e41=40140,2e42=50000,2e13=6 são constantes nos três IBs SSBO.
O programa está em100040000 na referência e100240000 no submit próprio, com
fixup metadata já estabelecido. Portanto o índice não exige mudar USER_DATA
ou metadata nos pontos testados. **A/B**

Historicamente, relocation-01 demonstra saída300080000→300180000→400180000,
descritor100050000→100150000 e construção de16 bytes. program-01/metadata-01
demonstram relocação do programa e separação do bloco0x140. Contudo esses
experimentos eram do caminho push/store: não são automaticamente prova de
qualquer relocação, descriptor stride ou metadata split para SSBO loads. A API
SSBO inclusive rejeita caller descriptor e split_metadata. **A/B**

Descritor DWORD0/1 tem relação observada com base VA nos testes antigos;
DWORD2=65536 e DWORD3=30014fac permanecem fixos. Não está provado que DWORD2
sozinho significa limite em bytes, nem que conhecemos stride/format bits. **C/D**
Base, binding0, layout, buffer64KiB, alignment e estado implícito não foram
variados ortogonalmente na série load0/1/2. Logo são condições do resultado.

Push usa descriptorSH2e43 e SH2e13=8; SSBO usaSH2e42 e6. Essa diferença já
aparece em SSBO[0], não depende de trocar0→1→2. **B** É mais consistente com
mudança de convenção/recursos do shader do que com codificação do índice. **C**
Não prova o significado exato de2e13 nem autoriza usar a convenção push em loads.

## 6. Padrões históricos relevantes, sem mistura de famílias

- Store output16/17/32: E0684040/44/80, byte0x20 no programa antigo. Fence,
  guards e IB fixo demonstrados em index17-01/index32-01. **A/B** Corrobora um
  padrão de deslocamento em memória, mas é outro DWORD/operação; não transfere
  largura/máscara para o load em0x1c. **C**
- SSBO[0]+1/+2: somente DWORD0x28 altera4a000081→4a000082. **B** Não demonstra
  que variar simultaneamente offset e addend é sempre independente;1/2+2 não
  foram executados. **D**
- Push+64/+65/+66/literal32 mostra mudança entre forma compacta e literal.
  **A/B** Serve como alerta real contra interpolar formatos, não como limite
  de64 para offset SSBO, nem evidência de compartilhamento de campo.
- Cópias/índice calculado/passes Mesa geram programas equivalentes e executados.
  Isso prova normalização semântica para casos testados, não nova capacidade ISA.
- No-dispatch com fence e memória intacta separa conclusão de fila de efeito GPU;
  ausência de fault nas consultas/logcat é limitada por dmesg negado.

## 7. Kernel, ICD e material de análise/decompilação

Kernel revisado: vendor/SM-S926B-opensource/SM-S926B_16_Opensource/Kernel/kernel/
drivers/gpu/drm/samsung/gpu/sgpu/amdgpu_cs.c, especialmente815..849 e1070..1105.
Valida mapeamento/range do IB, seleciona entidade/ring e atribui gpu_addr,
length_dw=ib_bytes/4. Essa divisão por4 é tamanho de IB, NÃO unidade do offset
do shader. A UAPI amdgpu_drm.h descreve transporte de chunks, não estes bits ISA.
Não encontrei nesses trechos uma regra que delimite o load observado. **B**

ICD local vendor/vulkan.samsung.so: SHA256
34F419064DBBB635FB67F8926A8A3360CA96EB7BC38F862AE5CE832986F0089B,
AArch64, BuildID7b6134ba45f561f28b006e07ef075b4d4c429bcd, confirmado com
llvm-readelf. llvm-strings confirma SCAsmEncoder.cpp, EncodeImmediateBuffer,
SCEmitterGFX103.cpp e múltiplas classes Gfx40*. **B** Esses nomes não vinculam
uma máscara ao kernel testado nem provam arquitetura AMD. **D**

Revisei docs/14-shader-isa.md, reports/new-results-analysis.md e material indexado
em source-analysis/new-results-paths.md; eles registram disassembly CPU e xrefs
com possíveis caminhos de logging. Não localizei uma função decompilada com
dataflow demonstrado SPIR-V index→palavrae0500000 para estes captures. Não afirmo
que tal função inexista no binário; a lacuna é a ausência de ligação comprovada.
Uma análise estática futura precisa dessa ligação, não só de strings de encoder.

Git: HEAD86684a9d4 cobre index1; commits e26d014db/993885b98 mostram introdução
SSBO e emitter/literais. Index2 e passes atuais também dependem de alterações
do workspace, não apenas do HEAD. git-history.txt registra os commits. Nenhum
reset, checkout ou alteração de históricos foi feito.

## 8. O que delegar ao Mesa/NIR

| Reutilização | Componente local | Limite/adaptação |
| --- | --- | --- |
| A direta, já usada | spirv_to_nir; lower_vars_to_ssa; folding/algebraic/copy/DCE; validação/dump | Semântica e normalização, não encoding |
| A direta, helper disponível | nir_deref_instr_array_stride em nir_deref.c:259 | Consulta stride explícito; não prova unidade ISA |
| B adaptável, opção preferida | nir_lower_explicit_io em nir_lower_io.c:2468; 32bit_index_offset em nir.h:5766 | Normaliza derefs para recurso+offset/load_ssbo, mas exige endereço raiz coerente e novo consumidor no backend |
| B, cuidado especial | nir_deref_instr_get_const_offset em nir_deref.c:311 | Recalcula stride/offset usando callback size_align; não substitui cegamente offsets explícitos de qualquer layout |
| B adaptável | cálculo de align_mul/align_offset e memória explícita em nir_lower_io.c | Metadados de alinhamento/bounds dependem de informações válidas do driver; não adivinhar descriptor |
| C referência | RADV resource/descriptor lowering e sequência em radv_shader.c | Política/layout RADV não corresponde automaticamente ao SGPU |
| D incompatível como implementação | seleção/encoding ACO ou IR3 | ISA/classes/hazards não demonstrados para este caminho |

Índice entra como constante deref_array após spirv_to_nir, ou torna-se constante
após folding. sgpu_nir_lower reconhece índice0/1/2; sgpu_shader_ir conserva o
índice lógico. Não há conversão genérica para byte offset: o emitter escolhe
palavras capturadas. Esse é o ponto de separação real hoje. O parser SPIR-V antigo
é oráculo de regressão push; não participa do lowering NIR.

Pode-se reduzir futuramente os testes resource(...,0/1/2) a uma extração de
índice e validação de domínio, mantendo os mesmos limites. Seria limpeza de
código, não progresso de addressing. Não vale misturar essa refatoração nem
troca de IR com a próxima medição de campo. Nenhuma integração foi aplicada.

## 9. Experimento mínimo informativo, sem inventar bytes

**Primeira rodada: duas variantes vendor, índices63 e64, +1, mesmo layout.**
São não adjacentes aos conhecidos;63 exercita vários bits baixos,64 cruza byte
(deslocamentos semânticos0xfc/0x100). Permanecem no BO64KiB e longe do output16.
Uma única captura64 pode revelar transição, mas o par adjacente separa carry
de mudança ampla entre0 e64 com maior controle. Não precisa repetir os três
baselines históricos, mas um baseline novo é útil para detectar ambiente alterado.

Previsões, todas **D**: forma byte-linear daria e05000fc/e0500100; máscara8bits
poderia truncar, trocar formato ou materializar endereço; índice deslocado e
byte-offset seguem indistinguíveis nessa rodada. Nunca submeter essas palavras
calculadas antes de obtê-las do compilador vendor e comparar TODO o contexto.

**Segunda rodada: duas capturas de layout, não mudança de tipo de load.**
Comparar uint words[4] com Slot{uint value; uint pad[3];} slots[1].value (stride16).
Manter byte físico de leitura16 e saída64; no segundo shader escrever slots[4].value.
Isso requer adaptar conscientemente o harness para semear byte16, não usar
INPUT_INDEX=1 como endereço CPU. Mesma largura32 do load evita confundir unidade
com opcode16/64-bit. Se palavra/programa coincidem, evidência favorece offset
normalizado por layout; diferença pode ser estratégia do compilador, não refuta
sozinha uma hipótese de ISA. Preservar e explicar os ajustes lógicos da saída.

**Terceira rodada: uma captura SSBO[1]+2**, comparada ao[1]+1 existente, isola
composição com o campo aritmético. Portanto **2 capturas para o primeiro gate;
5 novas variantes para esses três eixos**, não um número mágico que prove toda
a regra. Para largura adicional, decidir adaptativamente1023/1024 (0xffc/0x1000)
após o carry8bits. Não declarar “limite provável4095” sem evidência.

Testar16bits completos com uint stride4 exigiria índice16384/offset65536, fora
do BO atual. Isso introduz mudança de tamanho/descritor e deve ser outra etapa,
nunca teste OOB disfarçado de limite de encoding. Mesmo índice16383 é uma nova
região de acesso; não extrapolar sua segurança de validação do ioctl.

Cada variante: vendor compile/capture/fence/readback primeiro; comparação integral;
depois menor alteração independente autorizada, dados distinguíveis em candidatos,
dois valores, wrap, guards, no-dispatch, WAIT e estados/logs. Não mudar offset,
addend, base VA e descriptor de uma vez. Se houver falha, parar naquela camada.

## 10. Entrega e validação desta revisão

Nenhum submit novo, nenhuma mudança de encoder/lowering/ABI; não foi necessário
hardware adicional para concluir que as hipóteses continuam abertas. Criados
somente comparador offline, este relatório e artefatos novos. Reexecutados61
checks host (addressing-review-host-01) e126 auditorias, todos passam. O binário
host usado é o build estrito anterior; não houve alteração C exigindo rebuild.
git diff --check passou. Manifestos guardam SHA256 das fontes de captura.

Reproduzir, da raiz, com caminho de saída novo:

```powershell
& C:/Users/alvaro/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe radv-xclipse940/tools/review-ssbo-addressing.py --output data/devices/SM-S926B/NOVA-REVISAO
```

Limitação: escopo do comparador são os14 snapshots do CS1 e os dois IBs registrados
em cada captura; não descobre memória/estado que o capturador não registrou.
Próximo experimento recomendado: **63/64**, não generalização automática de0/1/2.
