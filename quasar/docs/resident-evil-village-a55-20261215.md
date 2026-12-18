# Resident Evil Village no A55 — comparação de sessões

O usuário confirmou que `machlator_20261215_130240.log` funcionou sem erros
visuais e que `machlator_20261215_130911.log` corresponde ao crash com AJ.
Ambos identificam SM-A556E, Xclipse 530 e Machlator 0.4.12.

| Sinal | Referência 130240 | Quasar AJ 130911 |
| --- | --- | --- |
| Driver | RADV TITAN, `1fb017bd6f` | Quasar Xclipse 530, caminho AJ |
| Aviso de EOR3 | Presente | Presente |
| Fallbacks AIR | Dois | Dois |
| Última memória de imagens reportada | 1.242 MiB | 2.917 MiB |
| Memória do runtime reportada | 2.185 MiB | 3.820 MiB |
| Último frame reportado | 2.520 | 1.800 |

As sessões chegaram a cerca de 30 FPS. Os avisos EOR3 e os fallbacks AIR
também aparecem na referência funcional. O log do crash termina após uma
compilação lenta de pipeline, sem sinal fatal, perda de dispositivo ou motivo
de encerramento registrado. As cenas e os momentos de coleta diferem, então
os valores de memória não demonstram a causa do crash.

## Candidata AK

A AJ desativava DCC para imagens comuns da Xclipse 530. A AK restaura a
política anterior de DCC e altera a identidade do cache de pipelines da 530.
As demais alterações da AJ permanecem. A compilação Android ARM64 e a
integridade do ZIP foram verificadas no host. A candidata aguarda teste no
aparelho. A restauração é uma comparação para investigar a regressão.

O registro de encerramento do Android ou um tombstone permitiria distinguir
uma exceção nativa de encerramento por pressão de memória, caso o problema
se repita.
