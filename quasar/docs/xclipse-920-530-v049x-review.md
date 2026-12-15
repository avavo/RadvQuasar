# Revisão dos ajustes da 540 na versão X

A revisão comparou os caminhos do Quasar com as evidências do A56 e com
[JimVulkan/radv-xclipse, revisão 1fb017bd6fd0509b82f08463b89b53d05409b35f](https://github.com/JimVulkan/radv-xclipse/tree/1fb017bd6fd0509b82f08463b89b53d05409b35f).

## Revisado e ajustado

- BCn fica habilitado por padrão na 920 e 530. BC4 UNORM usa R8 no modo
  correspondente e BC7 usa o carrier RGBA exato por padrão. A chave do cache
  inclui o estado da emulação e a escolha do carrier.
- Eventos GTT usam a mesma política de residência aplicada aos perfis Xclipse
  existentes. A espera do evento permanece ativa.
- A 530 usa os registradores de streamout GFX11 e os ponteiros de tabela dos
  estágios HS/GS indicados pelo Jim. As demais operações de geometria mantêm o
  caminho de comandos GFX10.3. A 920 mantém o streamout legado.
- A 920 usa inicialização explícita de scratch no ACO e desliga `s_delay_alu`
  por padrão. A emulação de FP64 fica habilitada nos dois perfis novos.
- Os dois chips usam o layout de atributos MSAA indicado pelo Jim. A 530 recebe
  o ajuste de flush de profundidade e preferência de alinhamento 4 KiB para
  texturas comuns. A 920 conserva o modificador de amostragem padrão.
- As prévias RAM Adaptive e RAM Recycling continuam revertidas conforme W.
  O perfil opcional QUASAR_RAM permanece desligado por padrão.

## Limites

Os resultados de BCn, eventos, triângulo e transform feedback medidos no A56
pertencem aos builds anteriores da 540. Nenhum desses testes foi executado na
920 ou 530 nesta revisão estática. O comportamento do bit de exportação de
máscara validado na 540 permanece específico da 540/940 até haver evidência
nos novos chips. A restauração de contexto da 530 ainda reutiliza a tabela da
540 provisoriamente. Uma validação em aparelhos reais continua necessária.
