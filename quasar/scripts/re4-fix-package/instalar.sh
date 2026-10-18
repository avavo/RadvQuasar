#!/system/bin/sh
# Instala o Wrapper corrigido (subgrupos reais do Quasar + ADPF) no Winlator vanilla.
# Roda dentro do app (adb shell run-as com.winlator.vanilla sh instalar.sh).
# Confere hashes antes de alterar qualquer arquivo e cria backup com restaurar.sh.
set -eu
cd "$(dirname "$0")"
base=/data/user/0/com.winlator.vanilla
target="$base/files/imagefs/usr/lib/libvulkan_wrapper.so"
new=winlator/libvulkan_wrapper.so
new_sha=4a8d3f760d29dbe41504c5675be4e7281c3b095e0bc79778f0c928475477dcfd
# Wrappers conhecidos que podem ser substituidos: original do Winlator 7.1.4x-cmod e
# a versao intermediaria so com a correcao de subgrupos.
known="fd7e6efc219b63017dab830ccfb58f36d141faaa45b81bf128c7a2e85d0de7dd 2d4bced05beae3a36d123635951590a0ec71e469afac396d31d18eae67fed0d2"

if ps -A -o NAME | grep -Eiq '(^|[\\/])(wineserver|[^ ]+[.]exe)$'; then
    echo 'Feche os jogos e o conteiner antes de instalar.' >&2
    exit 2
fi
sha256sum -c winlator/SHA256SUMS >/dev/null || { echo 'Arquivo do pacote corrompido.' >&2; exit 2; }
[ -f "$target" ] || { echo "Wrapper nao encontrado: $target" >&2; exit 2; }
current=$(sha256sum "$target" | cut -d' ' -f1)
if [ "$current" = "$new_sha" ]; then
    echo 'Wrapper corrigido ja instalado; nada a fazer.'
    exit 0
fi
match=0
for k in $known; do [ "$current" = "$k" ] && match=1; done
if [ "$match" != 1 ]; then
    echo "Wrapper instalado diferente ($current). Nenhum arquivo foi alterado." >&2
    exit 2
fi
backup="$base/files/quasar-backups/wrapper-re4-fix-$(date +%Y%m%d-%H%M%S)"
[ ! -e "$backup" ] || exit 2
mkdir -p "$backup"
cp -p "$target" "$backup/libvulkan_wrapper.so.original"
printf '#!/system/bin/sh\nset -eu\ncd "$(dirname "$0")"\ncp -p libvulkan_wrapper.so.original %s.quasar-restore\nmv %s.quasar-restore %s\necho Wrapper restaurado.\n' \
    "'$target'" "'$target'" "'$target'" > "$backup/restaurar.sh"
chmod 700 "$backup/restaurar.sh"
cp "$new" "$target.quasar-new"
chmod 755 "$target.quasar-new"
mv "$target.quasar-new" "$target"
[ "$(sha256sum "$target" | cut -d' ' -f1)" = "$new_sha" ] || { echo 'Falha ao conferir o Wrapper instalado.' >&2; exit 2; }
echo "Wrapper instalado. Backup: $backup"
