# Wine 10: sem varredura de diretório no armazenamento FUSE do Android (2026-10-18)

**Status: patch e build prontos, teste host PASS. Não testado no aparelho e não
instalado no Winlator.**

Continuação de [RE4: gargalo real](re4-startup-performance-20261018.md#gargalo-real-verificações-de-arquivos-soltos-pelo-fuse-tentativas-2931).
Lá, a correção foi por jogo (`natives/STM/.ciopfs` e espelho local). Este patch faz o
mesmo para qualquer jogo em `/storage/emulated`, sem mexer na pasta do jogo.

## O que muda

Patch: [`0001-ntdll-skip-case-scans-on-android-fuse.patch`](../../quasar/wine-integration/patches/0001-ntdll-skip-case-scans-on-android-fuse.patch)
(Wine 10.0, `dlls/ntdll/unix/file.c`, +176 linhas, tudo dentro de `#ifdef __ANDROID__`).

1. **Cache por dispositivo.** `get_dir_case_sensitivity_stat()` primeiro chama
   `is_case_insensitive_fuse_dir()`: um `stat(dir)` e uma busca numa tabela por `st_dev`.
   Na primeira vez para um dispositivo, `statfs` diz se é FUSE e uma sonda decide se ele
   ignora maiúsculas. A sonda busca de novo um componente do caminho com as letras
   trocadas (`RE4` → `re4`, com o diretório pai no mesmo dispositivo), sem listar nada.
   Se nenhum componente servir (ex.: `.`), ela lê até 64 entradas do diretório.
   Mesmo inode = case-insensitive. Se a sonda não decide, tenta de novo em outro
   diretório, até 16 vezes, e depois marca o dispositivo como "não FUSE CI" (o
   comportamento antigo).
2. **Nomes 8.3 sem varredura.** Em `find_file_in_dir()`, se o `stat` falhou num
   diretório FUSE case-insensitive, um nome 8.3 (`natives`, `STM`) vai direto para "não
   encontrado". A exceção são os nomes com o formato dos nomes curtos que o Wine gera
   (`XXXX~YYY`, `hash_short_file_name()`). Esses continuam varrendo, porque só podem ser
   achados assim. Nomes curtos VFAT reais não existem pelo FUSE (o ioctl VFAT falha lá).

Fora do Android nada muda: o build sem `__ANDROID__` deu contagens idênticas ao
original em todos os casos do teste. No Android, outros sistemas de arquivos (o
prefixo em `/data`, FUSE que diferencia maiúsculas) pagam só um `stat(dir)` a mais e
seguem a lógica antiga, inclusive `.ciopfs` e casefold ext4.

## Teste host

[`test-wine-fuse-case-host.py`](../../quasar/scripts/test-wine-fuse-case-host.py)
extrai as funções reais do `file.c` original e do corrigido e compila cada um com
[`wine_fuse_case_lookup_host.c`](../../quasar/tests/wine_fuse_case_lookup_host.c)
(sistema de arquivos simulado que conta syscalls: ext4, ext4 casefold, VFAT, sshfs e o
FUSE do Android com `dosdevices/d:` → `/storage/emulated/0/Download`). São 3 variantes:
original, corrigido sem Android e corrigido com Android. Resultado: **PASS**, 40 buscas
([`summary.md`](../../artifacts/wine-fuse-case-20261018/host-test/summary.md),
[`summary.json`](../../artifacts/wine-fuse-case-20261018/host-test/summary.json)).
Controle negativo: com o `file.c` original no lugar do corrigido o teste falha.

Por busca (getdents64 / opendir / pedidos ao FUSE):

| Busca | Original | Corrigido (Android) |
| --- | ---: | ---: |
| `RE4\natives` (8.3, não existe), 1ª vez com sonda | 2 / 1 / 8 | 0 / 0 / 2 |
| `RE4\natives`, `STM` depois do cache | 2 / 1 / 8 | 0 / 0 / 1 |
| `RE4\_Authoring` (nome longo, não existe) | 2 / 1 / 10 | 0 / 0 / 1 |
| `.` relativo, pasta vazia | 2 / 1 / 8 | 0 / 0 / 1 |
| `RE4.EXE` (existe com outra grafia) | 0 / 0 / 0 | 0 / 0 / 0 |
| nome curto do Wine de `Re_Chunk_000.pak` | 1 / 1 / 7 | 1 / 1 / 7 (acha) |
| ext4, VFAT `PROGRA~1`, sshfs (todos os casos) | iguais | iguais |

"Pedidos ao FUSE" é uma estimativa do modelo: conta open/close, ioctl, statfs,
getdents64 e buscas que falham. Considera que `stat` de algo que existe sai do cache
do kernel. O único pedido que sobra é o `stat` do arquivo que não existe, e esse é
inevitável. Depois do cache, a busca não faz open, ioctl, fstatfs nem getdents64,
que eram as syscalls vistas bloqueadas no aparelho (tentativa 29).

## Build

[`build-quasar-wine-ntdll.py`](../../quasar/scripts/build-quasar-wine-ntdll.py) faz um
configure pequeno (108 testes de header, função e membro contra o sysroot do NDK),
compila os 18 `dlls/ntdll/unix/*.c` e liga `ntdll.so` como o Wine faz para
linux-android (`-shared -Wl,-Bsymbolic -Wl,-z,defs`, BIND_NOW). NDK r29,
`aarch64-linux-android28` (a API que o `ntdll.so` do Winlator declara). Ligou sem
símbolos faltando e sem avisos (`-Wall`). Saída e manifesto em
[`artifacts/wine-fuse-case-20261018/build`](../../artifacts/wine-fuse-case-20261018/build/build-info.json).

**Este `ntdll.so` não serve para instalar.** O `ntdll.so` do Winlator no aparelho é um
fork baseado no Proton (`wine-arm64ec-10`, com `esync.c`/`fsync.c`,
`replace_steam_input_path`, `async_file_read_thread`, estatísticas do FEX e dados de PEB
do Android). Ele exporta `__wine_dbg_ftrace`, `__wine_set_unix_env` e
`NtConvertBetweenAuxiliaryCounterAndPerformanceCounter`, que o Wine 10.0 puro não tem, e
fala com um wineserver do mesmo fork. O build daqui só prova que o patch compila e liga
num `ntdll.so` completo.

O patch deve aplicar no fork: pelo DWARF do `ntdll.so` instalado,
`get_dir_case_sensitivity_stat` e o que vem antes estão nas mesmas linhas do 10.0, e
`find_file_in_dir` está 103 linhas abaixo com a mesma tabela de linhas (35 de 36; a
diferença é do compilador). Detalhe em
[`fork-line-table-comparison.txt`](../../artifacts/wine-fuse-case-20261018/build/fork-line-table-comparison.txt).

## Pendências

- Fonte do fork instalado (quem publica o pacote `wine-arm64ec-10` usado no Winlator):
  aplicar o patch e gerar um `ntdll.so` instalável.
- Teste no aparelho (só com autorização): RE4 sem `.ciopfs` e sem espelho, amostrando
  com `winlator-path-probe` / `winlator-thread-state-sampler`. Esperado: nenhum
  `getdents64` na raiz do jogo e MediaProvider perto de 0%.
- Fora do escopo: `NtQueryDirectoryFile` com máscara sem curinga (FindFirstFile de um
  nome exato) ainda lista o diretório inteiro em diretórios case-insensitive quando o
  arquivo não existe (`read_directory_data_stat`). Dá para tratar com o mesmo cache.

## Reproduzir

```bash
python -I quasar/scripts/test-wine-fuse-case-host.py <wine-10.0>/dlls/ntdll/unix/file.c <corrigido>/dlls/ntdll/unix/file.c
```

```bash
python -I quasar/scripts/build-quasar-wine-ntdll.py <corrigido> <build> --ndk C:/Users/usuario/android-ndk-r29 --build-id wine-10.0-quasar-fusecase
```

Use o Python do codex (`python` no PATH é o alias da Store). Árvores usadas:
`%TEMP%/quasar-external-refs/wine10-quasar4-20261012-src` (original) e
`wine10-fuse-case-20261018-src` (git, commit `455231f` = o patch).
