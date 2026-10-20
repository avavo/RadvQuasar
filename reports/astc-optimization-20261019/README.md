# Evidência da otimização ASTC — 19/10/2026

[Análise, implementação e tabela de tempos](../../docs/investigations/astc-optimization-20261019.md).
Comparação com o commit `f980d65bc3edb298ea19977b7da27bc22c250550`.
**Sem ADB e sem execução na GPU**, por solicitação do usuário.

O comparador aprova 1.310.720 blocos BC5 e 65.792 BC7 com saída comprimida
idêntica. Arm astcenc 5.7.0 confirma os atlas antes/depois, e um controle
anterior de 512 blocos passa novamente. As oito compilações SPIR-V 2D/3D
antes/depois passam na validação estática.

O tempo de conversão no host cai 36–69% no BC5 e 3–9% na maioria dos casos
BC7. Quase uniformes e cores com distâncias empatadas ficam praticamente
empatados. São medianas de sete rodadas com ordem alternada, aquecimento,
mesmo executável, unidades de compilação separadas, sem LTO e afinidade no
processador lógico 2. As rodadas individuais e o ambiente estão no JSON.
Essas medições não demonstram ganho na GPU, em upload ou FPS.

| Registro | Conteúdo |
| --- | --- |
| [host.json](host.json), [host.log](host.log) | Paridade, tempos por rodada, qualidade, fontes/ferramentas e oito shaders validados |
| [oracle-control.json](oracle-control.json) | Controle Arm de 512 blocos, incluindo 256 constantes RGBA exatas |
| [embedded-shaders.json](embedded-shaders.json) | 34 shaders Quasar da build: somente quatro ASTC mudam; os outros 30 coincidem com r9 |
| [build.json](build.json), [build.log](build.log), [ELF](elf-header.txt) | Build Android fresca, 877 etapas, 13.041 entradas, arquitetura e exportações |
| [attempts.json](attempts.json) | Variantes descartadas e hashes; usar os pares da execução final para comparar tempos |
| [publication.json](publication.json) | Hashes dos arquivos publicados e verificação de links/privacidade |

O [perfil de fonte](../../quasar/radv-integration/vendored-mesa-astc-opt-20261019/source.json)
deriva da r9. A biblioteca stripped tem **18.160.904 bytes**, SHA-256:
`be9474f98cf080e0bfdc4b9dc2e134dfbf9e9df5d18168c304b9960869a1de7a`.
As quatro exportações públicas coincidem com r9. O SPIR-V extraído dos quatro
headers gerados coincide exatamente com o validado pelo teste host.

Artefato local: `quasar/build-astc-opt-20261019/vulkan.quasar.so`. O binário
não é publicado no Git, e esta rodada não entrega um novo ZIP. Bibliotecas,
ZIPs e resultados de aparelho anteriores conservam suas identidades.

Os JSONs públicos são derivados com caminhos locais removidos; registram o
SHA-256 do JSON bruto local. O log da build é sanitizado e tem os hashes bruto
e público separados. Os logs host preservam seus bytes. Os registros de
tentativas anteriores não são utilizados como validação do binário final.

Defaults, formatos e quantidade de memória das imagens permanecem iguais.
BC7 8×8 continua opt-in e lossy; a igualdade de saída conserva as perdas já
medidas. O SPIR-V BC5 encolhe 35,3%, enquanto BC7 cresce 10,7% com menos loops.
Tamanho e contagem estática não medem código AMD, VGPRs ou desempenho físico.
Não há teste de jogo, RAM de processo, tempo de GPU ou cache no aparelho.
