# Decoder próprio e limite da validação Windows — 15/10/2026

A v0.4.1 substitui os kernels e o controlador do caminho exato BC4/BC5/BC6H/BC7 pela implementação Quasar. BC1–BC3 continuam nativos. A base Mesa permanece `3c51dc0c`, já incorporada ao repositório na v0.4.0. Tabelas Mesa/Intel, carriers experimentais e contribuições JimVulkan de compatibilidade conservam seus créditos. Não se afirma “zero Jim”.

BC6H prepara o estado do bloco uma vez; BC7 guarda seis endpoints RGBA compactados e reutiliza esse estado para os 16 texels. A primeira tentativa própria BC7 ficou mais lenta e foi descartada. O controlador exato não inicializa histograma nem LUT de transcode EAC. As barreiras e a resolução do decode pendente antes dos consumidores foram preservadas. O cache usa `quasar-mesa-bcn-wave64-abi-v9`.

O [registro de validação](../../data/devices/SM-S926B/2026-10-15-own-bcn/README.md) distingue 151 controles nativos, 40 comparações de materiais com referência CPU e os ensaios de desempenho. O BC4 variou para pior no ensaio sintético; não há ganho geral de FPS demonstrado. Trilinear e os defeitos específicos de materiais/sombras dos jogos continuam sem validação conclusiva.

## Runtimes

O laboratório usou executáveis próprios de CPU, DX11 e DX12, sem operar nem alterar o Faux. O modo CPU verifica quatro threads, 262.144 incrementos atômicos e um cálculo determinístico. Passaram x64 via FEX e x86 via WOW64 FEX e Box64. Isso comprova apenas esse trabalho de CPU, sem certificar os tradutores em jogos.

Executar Wine pelo contexto Android `run-as` não reproduzia o launcher: `mprotect` de memória executável falhava antes do programa. O comando de laboratório iniciado pelo próprio Winlator eliminou esse bloqueio e permitiu os PASS de CPU. Não foram alterados SELinux, mitigadores do sistema nem políticas de memória.

Os ensaios DX11/DX12 não produziram PASS. Há registro de `vkCreateInstance` retornando `-7` e, em outro controle, falha da criação da janela com `explorer` não inicializado. Os logs também contêm exceções em serviços Wine. Esses sintomas não estabelecem que o ICD Quasar seja a causa. Um controle Vulkan nativo conseguiu criar instâncias com as extensões de superfície solicitadas; ele não substitui o caminho Wine/DXVK.

O contêiner Proton 9 criado pelo usuário foi iniciado e retornou `wine-9.0`. O script de laboratório parou antes dos probes: sua leitura de bateria pelo serviço Android não estava disponível nesse contexto. O marcador local `battery-limit` foi produzido pelo valor de segurança do script, não por evidência de bateria a 42 °C. Não se contabiliza essa tentativa como reprovação do Proton nem aprovação de D3D. O método foi encerrado por orientação do usuário após a tentativa sem resultado. Não serão criados outros prefixes para insistir nessa abordagem.

O arquivo do contêiner principal e os módulos Unix FEX compartilhados ficaram idênticos antes/depois dessa tentativa. A sessão de laboratório foi encerrada. Um candidato Proton 11 foi apenas baixado, sem instalação/ativação; não integra esta entrega. O VKD3D 3.0.1 segue candidato separado, sem substituir silenciosamente o 2.8 do contêiner principal. O executável ARM64 nativo foi compilado, mas não validado no aparelho.

Portanto, seguem pendentes jogos DX11/DX12, Proton ARM64/x86-64 completo, apresentação pelo Wine e os problemas visuais de RE2/RDR2. Os resultados Vulkan nativos não preenchem essas lacunas. A [auditoria anterior](runtime-audit-20261015.md) preserva o inventário e as fontes consultadas.
