# Quasar v0.3.5 — limpeza linear e consultas de opções

A versão adapta o experimento de preenchimento de memória do Jim para limpezas completas de attachments lineares com pelo menos 1 MiB. A escolha usa o layout real da superfície, incluindo imagens Android importadas como `DRM_FORMAT_MOD_LINEAR`. Aplica-se somente ao `loadOp=CLEAR`: limpezas parciais, multiview, imagens protegidas/esparsas, MSAA, múltiplos níveis/camadas e superfícies com DCC/CMASK/FMASK seguem os caminhos existentes. Valores de 64 bits precisam repetir o mesmo padrão de 32 bits; formatos de 128 bits seguem o caminho existente.

O ponto de partida foi [`radv_try_fill_clear_color` do Jim](https://github.com/JimVulkan/radv-xclipse/blob/e4b202ed06e1cf0170d436e01b0ff633036de7d6/src/amd/vulkan/meta/radv_meta_clear.c), MIT. A adaptação restringe o escopo a Xclipse 940, preserva a suspensão de renderização condicional dos loadOps e exclui imagens pequenas após regressão medida no experimento inicial. O switch `QUASAR_LINEAR_FILL_CLEAR=0` permite comparação em processos de teste; nenhuma propriedade Android foi alterada.

| Limpeza linear | Caminho anterior | Preenchimento | Redução do tempo de GPU |
| --- | ---: | ---: | ---: |
| 512×512, 32 passagens | 6,129 ms | 3,706 ms | 39,5% |
| 1920×1080, 4 passagens | 4,448 ms | 3,287 ms | 26,1% |
| 3840×2160, 2 passagens | 8,424 ms | 6,505 ms | 22,8% |

São medianas de três execuções alternadas de cada política, sete amostras por execução, no mesmo binário. Os números incluem a quantidade de passagens indicada; não são o tempo de um frame de jogo nem ganho de FPS. O governador de frequência do sistema permaneceu ativo. O caso de 128×128 usa o caminho anterior; sua variação de aproximadamente 2,5% é controle, não ganho atribuído ao preenchimento.

O cache de opções passou de listas protegidas por uma trava global em todas as leituras para 64 buckets com entradas imutáveis, publicação release/acquire e trava apenas na criação. Comparações completas preservam nomes, função de consulta, propriedade, base e fallback, incluindo colisões e valores ausentes. A medição isolada com 32 entradas mostrou 3,12× em uma thread e 10,59× com quatro threads. Com quatro entradas, foram 4,78× em quatro threads; em uma thread o candidato levou 48,55 ms contra 47,05 ms. Portanto não há alegação de aceleração universal. A afinidade usada nessas medições pertence somente aos workers do teste, sem fazer parte do driver.

## Validação e fontes

- 11 casos de limpeza em formatos UNORM, sRGB, inteiros e FP16/FP32: 23.068.672 pixels conferidos, limpezas completas/parciais e sentinelas antes/depois da memória da imagem, sem erros.
- Oito famílias de renderização com desenho completo e com scissor interno, de 128×128 a 3840×2160, com readback e sentinelas. A preservação da cor de limpeza fora do scissor foi conferida.
- HDR: três casos, MRT, blur separável com 25 amostras, conferência de 1.024 pixels por repetição contra CPU, tolerância de um nível e hash estável. O probe não reproduz toda a cena do Faux.
- Compute N-body: três configurações, posições preservadas, sentinelas e 16 partículas contra referência CPU por repetição. O SPIR-V de teste foi lido de uma cópia local do APK instalado; APK e shader extraído não são redistribuídos.
- BufferQueue GPU-only: oito frames em 1440×3120 e oito em 64×64, conferidos antes do present e adquiridos pelo consumidor. Bits CPU em AHB protegido permaneceram zero. O probe foi corrigido para liberar cada command buffer uma única vez; somente as novas execuções são evidência desta versão.
- Cache no host: oito leitores concorrentes, 1.003 consultas distintas, cache negativo, colisões, identidade da função/chave e limites numéricos. Contadores de falha de GPU permaneceram em zero durante cada execução nativa.

Também foram consultados o [guia RDNA da AMD](https://gpuopen.com/learn/rdna-performance-guide/), a [documentação de opções RADV do Mesa](https://docs.mesa3d.org/envvars.html) e o [exemplo HDR de Sascha Willems](https://github.com/SaschaWillems/Vulkan/blob/master/examples/hdr/hdr.cpp). Wave32 forçado no compute, desativação de DCC e mudanças de cache/flush foram experimentados e descartados por regressão ou falta de ganho consistente. Essas opções não estão habilitadas no pacote.

## Reprodução e limites

O [perfil](profile.json) acrescenta o patch 0039 aos 38 anteriores e modifica `quasar/src/quasar_options.c`. São 156 entradas de fonte e 65 inputs externos conferidos. Base Mesa `e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`, 26.3.0-devel. A migração de Mesa/BCn permanece separada e em andamento.

Prepare a fonte conforme o perfil e use `build-radv-android.ps1 -SourceProfile profile.json`. Preserve o ID RADV `4db399c90940ffef1f5b2f51acdbdf97a210d715`: os shaders, ISA e serialização do cache de pipelines não mudaram. A nova escolha de limpeza é estado de gravação de comandos e usa os pipelines meta existentes. A biblioteca sem strip foi preservada e conferida contra a biblioteca testada durante o empacotamento.

[Resultados e hashes](../../../data/devices/SM-S926B/2026-10-15-performance/README.md). Driver: `61093c84743a15ea0e2bd98e99230718226f048156708ad3c6092123bd61a7c1`. Faux v0.3.5, jogos, CTS, desempenho total e scanout físico continuam sem validação. Não houve operação do Faux, mudança de rotação, clocks ou política térmica.
