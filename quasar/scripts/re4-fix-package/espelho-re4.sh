#!/system/bin/sh
# Cria C:\QuasarGames\<NOME> no armazenamento do Winlator (sem FUSE) com um link para cada
# entrada da pasta real do jogo, exceto natives, e aponta o atalho do jogo para o espelho.
# As verificacoes de arquivos soltos do RE Engine passam a falhar localmente; os .pak
# continuam sendo lidos da pasta original (nada e copiado).
# Uso (dentro do app): sh espelho-re4.sh "/storage/emulated/0/.../RESIDENT EVIL 4" [re4.exe] [RE4]
set -eu
game=${1:?pasta do jogo}
exe=${2:-re4.exe}
name=${3:-RE4}
base=/data/user/0/com.winlator.vanilla/files
prefix="$base/imagefs/home/xuser-1/.wine"
mirror="$prefix/drive_c/QuasarGames/$name"
case "$name" in *[!A-Za-z0-9_-]*|'') echo 'Nome invalido.' >&2; exit 2;; esac
[ -f "$game/$exe" ] || { echo "Nao achei $game/$exe" >&2; exit 2; }
if ps -A -o NAME | grep -Eiq '(^|[\\/])(wineserver|[^ ]+[.]exe)$'; then
    echo 'Feche os jogos e o conteiner antes de criar o espelho.' >&2
    exit 2
fi

mkdir -p "$mirror"
ls -A "$game" | while IFS= read -r entry; do
    [ -n "$entry" ] || continue
    case "$entry" in [Nn][Aa][Tt][Ii][Vv][Ee][Ss]) continue;; esac
    link="$mirror/$entry"
    if [ -L "$link" ] && [ "$(readlink "$link")" = "$game/$entry" ]; then continue; fi
    if [ -e "$link" ] || [ -L "$link" ]; then echo "Conflito, nao alterado: $link" >&2; exit 3; fi
    ln -s "$game/$entry" "$link"
done
[ -f "$mirror/$exe" ] || { echo 'Espelho incompleto.' >&2; exit 2; }
echo "Espelho pronto: $mirror"

# Atalhos do Winlator que executam o jogo pela pasta original.
old="$game/$exe"
new_path="/data/user/0/com.winlator.vanilla/files/imagefs/home/xuser-1/.wine/drive_c/QuasarGames/$name/$exe"
changed=0
for desktop in "$prefix"/drive_c/users/*/Desktop/*.desktop; do
    [ -f "$desktop" ] || continue
    grep -qF "\"$old\"" "$desktop" || continue
    backup="$base/quasar-backups/atalho-espelho-$name-$(date +%Y%m%d-%H%M%S)"
    mkdir -p "$backup"
    cp -p "$desktop" "$backup/$(basename "$desktop")"
    printf '#!/system/bin/sh\nset -eu\ncd "$(dirname "$0")"\ncp -p %s %s\necho Atalho restaurado.\n' \
        "'$(basename "$desktop")'" "'$desktop'" > "$backup/restaurar.sh"
    chmod 700 "$backup/restaurar.sh"
    # Troca literal do caminho entre aspas (sem regex: o caminho tem espacos).
    awk -v old="\"$old\"" -v new="\"$new_path\"" '{
        out = ""; s = $0
        while ((i = index(s, old)) > 0) { out = out substr(s, 1, i - 1) new; s = substr(s, i + length(old)) }
        print out s
    }' "$desktop" > "$desktop.quasar-new"
    chmod 600 "$desktop.quasar-new"
    mv "$desktop.quasar-new" "$desktop"
    echo "Atalho apontado para o espelho: $desktop (backup: $backup)"
    changed=1
done
[ "$changed" = 1 ] || echo 'Nenhum atalho com o caminho original encontrado (talvez ja aponte para o espelho).'
