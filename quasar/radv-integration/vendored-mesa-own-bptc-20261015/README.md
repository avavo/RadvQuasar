# Mesa vendorizado com decoder exato Quasar

Base Mesa `3c51dc0c602d6370e18ac1bfe7e6f6c68416fbbf`, versão 26.3.0-devel, mesma base da v0.4.0. Esta revisão altera os kernels e o controlador dos uploads BC4/BC5/BC6H/BC7 exatos, com cache ABI `quasar-mesa-bcn-wave64-abi-v9`.

`quasar/src/quasar_meta_bc.c` constrói e reutiliza os pipelines de decode exato. `quasar_rgtc_decode.comp` cobre BC4/BC5, e `quasar_bptc_decode.comp` cobre BC6H/BC7, com variantes separadas para arrays e imagens 3D. O decoder BPTC usa `quasar_bc_decode.h`; as tabelas de partição e de formato conservam a atribuição ao Mesa/Intel. Não se reivindica implementação em sala limpa nem autoria exclusiva das tabelas.

A rota exata evita a inicialização dos buffers de histograma e da tabela de transcode EAC do controlador de referência. As barreiras após o decode e sua resolução antes do próximo consumidor permanecem ativas.

Os carriers experimentais BC3/EAC ainda usam a referência JimVulkan e continuam desativados por padrão. Outros componentes de compatibilidade Xclipse do driver também continuam contendo contribuições dele. Esta revisão não representa uma remoção completa de JimVulkan.

Verificação da identidade:

```powershell
python quasar/scripts/mesa-source.py
```

Build com NDK r29 e glslang 16.6.0:

```powershell
./quasar/scripts/build-vendored-mesa.ps1 -OutputDirectory <diretorio-novo> -GlslangDirectory <glslang> -PythonPackages <meson-python> -Ninja <ninja.exe>
```

Os perfis anteriores permanecem como registros históricos. Para reconstruir uma revisão histórica, é necessário também restaurar seus arquivos de fonte correspondentes; apenas apontar o verificador para um manifesto antigo não restaura a árvore.
