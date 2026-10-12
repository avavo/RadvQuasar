# Configuração do RE2 DX12 que abriu no S24+ Exynos

Validada em 09/10/2026 no SM-S926B/Xclipse 940, Winlator vanilla,
Wine 10 arm64ec, FEX 2609 e vkd3d-proton 2.8. O usuário confirmou
o funcionamento após o jogo chegar ao menu. Não foi necessário trocar
`libbcn_layer.so` ou outra biblioteca do Winlator.

1. Importar `AMD_RADV_Quasar_v0.2.5_extensions250-r2.zip` e selecionar
   **Quasar 940 v0.2.5 extensions250-r2** no Wrapper.
2. Ativar a opção de **desabilitar present wait** do Wrapper.
   O valor salvo é `disablePresentWait=1`.
3. Adicionar estas variáveis de ambiente ao contêiner do RE2:

   ```text
   FEX_TSOENABLED=1
   FEX_VECTORTSOENABLED=1
   FEX_MEMCPYSETTSOENABLED=1
   ```

4. Fechar a execução anterior e abrir o RE2 pelo mesmo atalho.
   As variáveis passam a valer no novo processo.

O perfil PERFORMANCE permaneceu selecionado durante o teste; essas
variáveis sobrescreveram suas opções TSO. O jogo usou DX12, vkd3d 2.8,
feature level 12_1 e `RADV_XCLIPSE_DRIVER_ID=samsung`.

O pacote contém apenas o driver e os metadados. A correção de tamanho
de memória das texturas está no driver; os ajustes de FEX e present wait
precisam ser reproduzidos na configuração de execução.

Desligar present wait sozinho ainda congelou no aviso de saúde.
Acrescentar TSO permitiu abrir. Não foi testado TSO com present wait ativo,
nem uma sequência de aberturas repetidas. As texturas e o tamanho da imagem
ficam para a investigação visual seguinte.
