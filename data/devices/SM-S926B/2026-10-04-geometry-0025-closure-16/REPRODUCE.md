# Reprodução do fechamento 0025

Base e ordem dos patches no [guia de build](../../../../quasar/BUILDING.md).
Aplicar 0025 revisado em fonte limpa depois de 0001–0024; não aplicar inteiro
sobre geom1. Comparar a fonte compilada usando `verify-mesa-series.py --through 25`.

## Testes nativos

Compilar `vk-geom-probe.c` e os shaders de `quasar/tests/graphics/geom/` conforme
o guia. Copiar probe, SPIR-V, runner e ICDs para um diretório de trabalho em
`/data/local/tmp`. Fechar jogos; não executar concorrente com gameplay.
O [runner](../../../../quasar/scripts/run-geometry-device.sh) usa `icd_<label>.so`
ou `system` para `stock`. Executar no aparelho:

```sh
sh ./run-geometry-device.sh closure geom2 stock
```

Para repetir os casos corrigidos, como nesta rodada, usar o runner abaixo
com `vk-geom-probe` e `icd_0025f.so` no mesmo diretório. `0025f` é o label
interno do build final geom2. Ele para no primeiro erro ou incremento GPU:

```sh
set -eu
OUT=raw/closure-repeat
mkdir -p "$OUT"
if ps -A | grep -Eiq 'Cuphead|gta_sa|GTAIV|GTA5|RDR2'; then exit 2; fi
cat /sys/kernel/gpu/gpu_info > "$OUT/before.json"
for i in $(seq 1 20); do
    for t in gs_streams tess_gs_amp gs_render; do
        timeout -s KILL 20 ./vk-geom-probe ./icd_0025f.so . "$t" > "$OUT/$i-$t.log" 2>&1
        cat /sys/kernel/gpu/gpu_info > "$OUT/after.json"
        cmp -s "$OUT/before.json" "$OUT/after.json" || exit 2
        printf '%s %s %s\n' "$i" "$t" "$(grep '^RESULT' "$OUT/$i-$t.log")"
    done
done
```

Não repetir deliberadamente os oito hangs do visual5. Os controles iniciais
e seus incrementos já estão na [rodada anterior](../2026-10-04-geometry-0025-15/RESULTS.md).

## Instrumentação de causa, fora do pacote

[Patch mínimo preservado](raw/diagnostics/repack-instrumentation.patch):
aplicar **somente em um build descartável de diagnóstico**, nunca no pacote
de jogo. Grava quatro floats por thread em vez dos outputs GS normais:

- `QUASAR_DIAG_GS_REPACK=1`: export_seq, emit_prim, gen_prim, primflag.
- Também `QUASAR_DIAG_GS_IDS=1`: subgroup_id, num_subgroups, tid, max_vtxcnt.

As variáveis são lidas durante a compilação do shader. Um cache hit impede
a recompilação; usar um pipeline/cache diagnóstico novo, sem apagar caches
de jogos do usuário. O oracle do probe normal **deve falhar** nesse modo;
interpretar os registros brutos, não chamá-los de PASS de XFB.

O A/B de produção acrescenta somente o alinhamento de `esgs_ring_size` a
8 B em `radv_shader_info.c`; nenhuma instrumentação common/NIR permanece.
Os labels `0025diag`, `0025ids` são diagnósticos e `0025f` o build corrigido.

## API / extensões

Compilar [vk-capabilities-probe.c](../../../../quasar/tools/vk-capabilities-probe.c)
com os headers Vulkan do Mesa e NDK (`-ldl`). Chamada direta:

```sh
./vk-capabilities-probe ./icd_0025f.so
```

`system` usa `libvulkan.so`; `loader:<caminho>` usa um loader específico.
No caso Wrapper, executar sob `run-as` do aplicativo debuggable com os
mesmos `VK_ICD_FILENAMES`, caminhos adrenotools e bibliotecas do launcher.
Apontar para uma cópia privada do ICD, sem mudar o driver selecionado no
launcher; repetir com/sem `VK_LAYER_BCN_BCnLayer`. Caminhos de instalação
do APK variam: não fixar o token de uma instalação antiga.

O probe não submete trabalho GPU. Exit 1 em nossas três medições é o
resultado **esperado do contrato 227 não satisfeito**, não falha de criação
de pipeline. Inspecionar `vulkan14=PASS`, listas e UUID do cache para
identificar exatamente o build usado. Comparação nominal em
[wrapper-diff.json](raw/capabilities/wrapper-diff.json).
