# Quasar 4 Paridade — entrega 14/10/2026

`Quasar-v0.2.7-parity-AdrenoTools.zip` (arquivo local)
foi copiado para `Download` do SM-S926B e para `C:/Users/usuario/Downloads`.
As duas cópias tiveram SHA-256 conferido. O ZIP contém apenas `meta.json` e
`vulkan.quasar.so` na raiz. A seleção/instalação do driver não foi alterada.

- Tipo Vulkan integrado (`1`). Uma família de quatro filas, `flags=31`.
- `protectedMemory=1` e `pipelineProtectedAccess=1` pelo heap seguro Samsung.
- As 13 extensões ausentes na união dos relatórios RADV/stock estão presentes,
  com os comandos e features implementados descritos no perfil.
- Os 16 formatos BC1–BC7 são exportados. BC4–BC7 usam decodificação por computação.

Os 64 MiB são o heap para memória protegida, com tipos `DEVICE_LOCAL|PROTECTED`.
Não são RAM extra nem evidência de ganho de FPS. Min/max em BC4–BC7 permanece
desabilitado. O teste externo BC4 com endpoints iguais foi invalidado como
prova de decodificação nativa; a capacidade do silício segue em investigação.

[Implementação, reprodução e limites](../../../quasar/radv-integration/magellan-quasar4-parity/README.md)
· [Validação](validation.json) · `Quasar-v0.2.7-parity-source-evidence.zip` (arquivo local)
· [Comprovante de cópia](public-delivery.json).

Validação do binário entregue: 33 registros PASS e oito pares BC1–BC3 exatos
contra Samsung, com contadores GPU estáveis. Dois controles de min/max deram
SKIP por ausência de capacidade anunciada; não contam como PASS.
Testes de apresentação verificam pixels via AImageReader; não são medições
de scanout. Jogos e CTS não foram executados nesta bateria.

SHA-256 do driver:
`9ee251468de4fceda84a086a39ef7c2ec4afda0f8d57bce310132bcc3e7d44c5`.

SHA-256 do ZIP AdrenoTools:
`274c71b1296dba9335e6bb557b7ba8cd475d76ee2f55c0b35f86b7a4b408f2bc`.

O arquivo de fonte contém o perfil e a série completa, snapshots dos inputs,
sondas, logs e readbacks. A base Mesa é obtida pelo commit fixado no perfil;
não aplicar somente os patches experimentais intermediários.

Metadados e derivados públicos estão no Git. Os ZIPs e a biblioteca de build permanecem locais; o arquivo de fonte/evidências contém material do laboratório e não foi publicado neste push.
