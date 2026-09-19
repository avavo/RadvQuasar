# Quasar: auditoria externa e rebind de programa — 2026-09-19

## Resultado

Foi implementado o menor próximo passo declarado no topo de `PORT_STATUS.md`:
trocar um programa compatível dentro de uma sessão SGPU persistente sem recriar
contexto, BO list, mapeamentos, descritor ou BO de dados.

O perfil aceito é propositalmente estreito: recurso SSBO de 64 KiB,
`set0/binding0`, leitura em `u32[0]`, escrita em `u32[16]`, e programa completo
exatamente igual aos emissores já existentes `+1` ou `+2`. O rebind somente é
permitido depois de uma fence concluída, com a sessão sem submit pendente e sem
falha. Input/seed, VAs, log e contrato de recurso precisam ser idênticos.

Falha de validação ocorre antes de ioctl/cache sync e não modifica o programa.
No caminho aceito, o BO de programa recebe `CACHE_CPU`, a cópia integral, o
único fixup já conhecido em `+0x140`, verificação integral e `CACHE_GPU`.
Falha de cache envenena a sessão e exige `close`. O BO de dados não é escrito
pela CPU durante o rebind.

Depois da validação host, o NDK r29 e o ADB foram localizados na pasta do
usuário. O cliente Android foi compilado e a série de dispositivo passou sem
retry. Evidência e análise estão no relatório irmão
`2026-09-19-session-rebind-gpu-01/RESULTS.md`.

## Mudanças

- `sgpu_submit_session_rebind_program`: contrato e implementação de baixo nível.
- `sgpu_pipeline_session_rebind_program`: ponte pipeline/XIR para a sessão viva.
- `sgpu-session-rebind-client`: experimento de dispositivo `+1`, rebind `+2`,
  novo dispatch e controle sem dispatch, verificando identidade dos recursos.
- `build-session-rebind-host.ps1`: teste autocontido da ponte e dos programas.
- `build-submit-client.ps1 -SessionRebind`: seleção do novo cliente Android.
- `test-session-rebind-device.ps1`: captura ADB fail-closed, sem retry.
- Meson inclui o novo cliente quando os headers SGPU estão configurados.

## Validação feita

Com Zig 0.15.2/Clang 20.1.2, `-Wall -Wextra -Werror`:

```text
pipeline_session_rebind=PASS open=1 rebind=1 rejected_before_submit=5
pipeline_session_rebind_program=PASS ssbo0_add1_to_add2=exact validation_rejects=7 gpu_tested=0
xir_unit=PASS positives=18 negatives=31 exact_programs=1 trailing_guards=1 rejected_unchanged=1 gpu_tested=0
pipeline_xir=PASS constructor=validated_resource_contract
pipeline_xir_ownership=PASS source_overwritten=1 exact_program=1 rejected_before_submit=3
ssbo_encoder_boundaries=PASS rejected_unchanged=7 accepted=2 trailing_guard=PASS
ssbo_index1_boundaries=PASS exact_one_word_delta=PASS
ssbo_index2_boundaries=PASS exact_one_word_delta=PASS
ssbo_carry_cases=PASS unsupported_neighbors_unchanged=PASS
ssbo_index4_boundaries=PASS
ssbo_boundary12_exact_forms=PASS unsupported_neighbors_unchanged=PASS
ssbo_index1025_exact_delta=PASS
rule_named_boundaries=PASS count=10 offline_only=1
rule_host_profile=PASS accepted=16383 rejected_unchanged=PASS gpu_tested=0
resource_host=PASS positive=18 negative=15 preserved_64k=1 gpu_tested=0
bit17_host=PASS positive=3 negative=9 literal_only=1 rejected_unchanged=1 gpu_tested=0
```

O backend e o cliente compilaram para `aarch64-linux-android34` com o NDK em
`C:\Users\usuario\android-ndk-r29`, contra `sgpu_drm.h`/`soc15d.h` do kernel
Samsung, incluindo os `_Static_assert` de ABI. O build executou análise estática
Clang em cada fonte. Binário SHA-256:
`C07CED1293A4B1DAC0AFF70D6297ECFC4EA16A807E9C05036903F210D07FB685`.

Reprodução host:

```powershell
./quasar/scripts/build-session-rebind-host.ps1 -Zig C:/caminho/zig.exe `
  -OutputDirectory ./quasar/build-session-rebind-host-fresh
```

Próxima execução com NDK/ADB:

```powershell
./quasar/scripts/build-submit-client.ps1 -SessionRebind `
  -Ndk C:/Users/usuario/android-ndk-r29 `
  -OutputDirectory ./quasar/build-session-rebind-android-fresh
./quasar/scripts/test-session-rebind-device.ps1 `
  -Binary ./quasar/build-session-rebind-android-fresh/sgpu-session-rebind-client `
  -ReportDirectory ./data/devices/SM-S926B/2026-09-19-session-rebind-gpu-01 `
  -RemoteDirectory /data/local/tmp/quasar_rebind_01
```

## Auditoria do resumo anterior

O checkout remoto termina no commit
`6d56d1fb9ed79ce65508818ee0d6f751b1e3de6f` (15 de setembro). Os arquivos
citados no resumo anterior (`sgpu_xirp.c`, `sgpu_isa.c`, `xclipse-isa.xml`,
`test_isa.c` e o relatório de 19 de setembro) não estão no GitHub e não
puderam ser auditados. A camada ISA descrita ali não foi recriada: nomear
palavras opacas como ISA antes de obter semântica adicional criaria uma
abstração sem nova prova de hardware.

A suíte histórica `*evidence.py` também não é reproduzível a partir do clone:
174 testes resultam em 59 falhas e 26 erros. Há duas causas verificadas:

1. Vários `.bin`/artefatos esperados pelos testes foram ignorados por
   `.gitignore` e nunca estão em `HEAD`.
2. Para, por exemplo, `2026-09-15-nir-persistent-normal-01/run.log`, o blob em
   `HEAD` e o working tree são LF e têm SHA-256
   `32A1DA1A269759253BF9A55AF49FE4B9E49830ED2AE2DB3550F6222FE9F23AD9`.
   O JSON registra
   `AF40925D2362935851D16055CE91040031F7B73A75BF366A96B3035F5A33A84D`,
   que é exatamente o hash obtido ao reconstruir CRLF. Portanto não é verdade
   que o blob de `HEAD` já corresponda ao hash registrado.

Os resultados GPU históricos continuam úteis como evidência registrada, mas a
contagem de auditorias não deve ser apresentada como reproduzível em clone
limpo até que os artefatos e a política de bytes/line endings sejam corrigidos.

## Referências externas auditadas

O fork `mxxme-dev/radv-xclipse-patches`, commit
`d1b295e8c61c013c454e8015983a1d6b6df82bf2` (16 commits), foi comparado com
Mesa 24.3.4: 38 arquivos, 386 inserções e 568 remoções.

Ele serve como pista de UAPI/BO/VA/CS, mas não como base segura para transplantar:

- `radv_amdgpu_winsys.c` força `GFX10_3`/`CHIP_VANGOGH` sempre que o nível
  reportado difere, sem guarda `pci_id == 0x73a0` nesse bloco.
- `radv_amdgpu_cs.c` desativa waits, omite o chunk `BO_HANDLES`, força
  `expired = 1` depois da consulta de fence e sinaliza syncobjs manualmente.
  Assim, sucesso aparente de submit/present não prova conclusão da GPU.
- `wsi_common_drm.c` retorna sempre “sem blit”; X11 força DRI3/modifiers/sync
  explícito para falso. O WSI quebrado não é apenas uma limitação externa.

Logo, a afirmação anterior de que todo branch Xclipse está protegido por
`pci_id == 0x73a0` é falsa. Também não há base estática suficiente para declarar
ISA 920 e 940 iguais.

No kernel Samsung do S5E9945/Xclipse 940, estão comprovados `device_id 0x73A0`,
família `AMDGPU_FAMILY_MGFX` 147 e `chip_revision 0x02600200`
(`0x02600100` no EVT0). O valor `0x04600200` citado para outro wrapper não foi
encontrado no repositório e não foi usado.

Fontes externas:

- https://github.com/mxxme-dev/radv-xclipse-patches
- https://docs.mesa3d.org/drivers/radv.html
- https://docs.mesa3d.org/nir/index.html
- https://docs.mesa3d.org/isaspec.html
- https://docs.mesa3d.org/android.html

## Próximo gate

O gate SM-S926B passou: WAIT_CS concluiu, `+1`/`+2` produziram os readbacks
esperados, o controle não modificou memória, guards ficaram intactos e os IDs
dos recursos foram preservados. O gate seguinte, com dois módulos SPIR-V/NIR,
também passou e está em `2026-09-19-nir-rebind-gpu-01`. Próximo: troca isolada
de descriptor/BO de dados; dispatch dimensions, gráficos/WSI e ACO continuam
fora do escopo comprovado.
