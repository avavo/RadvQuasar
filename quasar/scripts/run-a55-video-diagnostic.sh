#!/system/bin/sh
# Run from Termux after extracting the diagnostic bundle to Downloads.
set -u
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd) || exit 1
case "$here" in *\'*) echo 'Path containing a single quote is unsupported.'; exit 1;; esac
if ! command -v su >/dev/null 2>&1 || ! su -c 'id' >/dev/null 2>&1; then
    echo 'Root access is required for this direct GPU test.'
    exit 1
fi
for file in vktri icd.so triangle.vert.spv triangle.frag.spv; do
    [ -r "$here/$file" ] || { echo "Missing $file"; exit 1; }
done
out="$HOME"
[ ! -d "$HOME/storage/downloads" ] || out="$HOME/storage/downloads"
log="$out/quasar-a55-triangle-$(date +%Y%m%d-%H%M%S).log"
work=$(su -c 'mktemp -d /data/local/tmp/quasar-a55-XXXXXX') || exit 1
case "$work" in /data/local/tmp/quasar-a55-*) ;; *) echo 'Unexpected temporary path'; exit 1;; esac
su -c "cp '$here/vktri' '$here/icd.so' '$here/triangle.vert.spv' '$here/triangle.frag.spv' '$work/' && chmod 755 '$work' '$work/vktri' && chmod 644 '$work/icd.so' '$work/triangle.vert.spv' '$work/triangle.frag.spv'" || exit 1
echo "Running the offscreen test. Log: $log"
su -c "cd '$work' && QUASAR_REPEAT_COUNT=2 ./vktri '$work/icd.so' '$work/triangle.vert.spv' '$work/triangle.frag.spv'" > "$log" 2>&1
status=$?
printf '\nprobe_exit=%s\n' "$status" >> "$log"
echo "Exit: $status. Send the log at $log"
echo "Temporary test files remain at $work"
exit "$status"
