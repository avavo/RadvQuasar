# Xclipse 530 no Galaxy A55 — teste de vídeo v0.4.9AE

O relato do teste anterior foi tela preta com áudio. O log de 09:41:50 registra
quadros processados e não demonstra que os pixels apresentados estejam corretos.
O pacote AE é uma candidata para teste no aparelho.

## Revisão

- Os caminhos de consulta da 530 usam as barreiras de sincronização legadas.
- A alocação de CMASK de amostra única foi desativada na 530 na candidata
  anterior. O relato de tela preta permaneceu.
- A configuração dos shaders da 530 mantém `MEM_ORDERED` ativo nas etapas que
  emitem esse bit. A referência JimVulkan registra travamentos no A55 com o bit
  desativado pelo compilador.
- O identificador de ABI da 530 participa das chaves de cache de dispositivo e
  de pipelines para evitar reutilizar resultados anteriores à mudança.
- A emissão dos registradores de profundidade com endereços deslocados foi
  conferida no caminho de remapeamento. Os casos revisados usam emissões
  individuais para os registradores deslocados.

Referência consultada: [JimVulkan/radv-xclipse](https://github.com/JimVulkan/radv-xclipse/tree/1fb017bd6fd0509b82f08463b89b53d05409b35f).

## Validação

O build Android ARM64 terminou e os arquivos do ZIP foram verificados por CRC
e comparação com a biblioteca gerada. O aparelho estava ausente da lista ADB
durante esta revisão. A renderização e a apresentação no A55 permanecem sem
validação física nesta versão.

O pacote de diagnóstico separado contém a mesma biblioteca e um teste de dois
triângulos fora da tela com leitura de pixels. Ele requer root e não testa a
apresentação na tela do emulador. O script deixa seus arquivos temporários em
`/data/local/tmp` e não altera controles térmicos.

SHA-256 do ZIP do driver:
`ddc35463a784cd6dec4a53647f80a289c0a98f72d68663cc5f5b9f33e646ae21`

SHA-256 da biblioteca:
`42296321b00b7d355227ffa83c530e11766d348255467c7306281e5a429817a5`
