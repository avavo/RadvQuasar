# Validação do decoder próprio BCn — 15/10/2026

Driver testado: `2140c7fb7eb51d68cff055fc6a97fb690a433227658156b7c1500586f1d1af87`.

Os registros públicos são derivados dos originais locais. Guardam hashes dos executáveis, dos logs e dos registros, sem publicar identificadores do aparelho nem texturas de jogos.

## Resultados

- 120 casos BCn: PASS. Incluem BC6H HDR/sinal, sRGB, mips, cópias entre imagens, preservação de estado, uploads desalinhados, arrays e volumes.
- 18 cópias por Wrapper instalado, APIs core/KHR: PASS.
- 13 controles gerais nativos: PASS, incluindo cache ABI, permutações de wave, limites de arrays, draws, HDR, OIT, subpasses e N-body. Os testes verificam correção; não constituem uma comparação geral de desempenho com clocks controlados.
- 40 pares de materiais: PASS contra RGBA8 gerado pelo decoder CPU do Mesa, com o mesmo shader de amostragem e tolerância de 1 nível. Abrangem gather, swizzle, alpha test/blend, derivadas, gradientes e bias.
- 300 mil blocos aleatórios BC6H/BC7 no PC: PASS, incluindo os oito modos BC7, os 14 modos BC6H para cada sinal e modos reservados. Todos os pares de endpoints RGTC também foram verificados.
- Build limpa: PASS. Código e dados do ELF coincidem com o binário testado; a nota GNU de build ID difere. Não se afirma reprodução bit a bit de todo o ELF.

Os testes de materiais antigos comparam texels crus com saídas já transformadas pelo shader e, portanto, não servem de oráculo para gather/transparência. Os pares publicados usam uma imagem descomprimida produzida independentemente na CPU. Não se afrouxou a tolerância. Quatro tentativas de `mipfilter` foram encerradas pelo probe por falta de oráculo trilinear; ficam fora dos resultados PASS.

## Upload sintético

Três pares por formato, com a ordem invertida no segundo par. Texturas 512×512, 64 uploads por intervalo de timestamp. DVFS automático, sem alterar clocks ou controles térmicos.

| Formato | v0.4.0, mediana | Decoder próprio, mediana | Redução do tempo |
| --- | ---: | ---: | ---: |
| BC4 | 0,111093 ms | 0,118320 ms | −6,5% |
| BC5 | 0,218573 ms | 0,197224 ms | 9,8% |
| BC7 | 0,526854 ms | 0,467620 ms | 11,2% |

As amostras variam com DVFS e aquecimento. O BC4 variou para pior; o ensaio não demonstra ganho geral de FPS. A versão inicial própria BC7 era mais lenta e foi substituída antes do pacote final por uma representação compacta de endpoints.

## Limites e referências restantes

Os seis ensaios de carriers comprimidos BC3/EAC conservam os erros de qualidade da referência Jim e continuam opt-in. Não integram os PASS do caminho exato. O driver ainda contém contribuições JimVulkan em carriers, controlador de referência e compatibilidade Xclipse.

Jogos, CTS completo e scanout físico não foram validados por esta bateria. A cadeia Wine/Proton é documentada separadamente. A pausa térmica desta sessão usa somente bateria ≥42 °C; a temperatura interna da GPU é registrada, sem servir de gatilho de pausa.
