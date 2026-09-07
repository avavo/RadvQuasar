# Descritor do chamador — repetição instrumentada — 2026-09-07

Esta é uma repetição do experimento `descriptor-api-01`, em diretório e build
novos, após adicionar ao backend a linha explícita
`descriptor_source=caller bytes=65536 native_file_opened=0`. Nenhum programa,
IB, VA ou hipótese de dispatch foi alterado.

No mesmo processo, `prepare`, dois submits add66, controle sem dispatch e
`caller_descriptor` foram concluídos. A chamada do descritor fornecido pelo
cliente registra:

- array de 64 KiB com DWORDs iniciais `0x80000,3,65536,0x30014fac`;
- `CS_SUBMIT raw=0 errno=0`, `WAIT_CS raw=0 errno=0`, `seqno=1`;
- fence concluída, `readback=0x11223386` para entrada `0x11223344`;
- `changed_words=1`, `bad_guards=0`, `memory_effect_verified=1`;
- `fd_closed=1`, contexto sem hangs/reset e `fault_count=0`.

O log completo está em [client.log](logs/client.log), com a proveniência do
descritor e todos os IBs/retornos. O binário é o build NDK
`30958296B0E2DD6F52149E6D6464D7DBFB0B7DFB5766BA3D5CA009C7B7BB77E1`; comandos,
fingerprint e hashes dos logs estão em `EXPERIMENT.json`.

Confirmado: o backend aceita o descritor por memória do chamador e mantém o
efeito GPU observável. Ainda é um formato fixo do template Samsung; binding,
stride, arrays e pipeline Vulkan não foram generalizados. Próximo bloqueio:
objetos de recurso/descritor validados e variações de layout obtidas uma por
vez de capturas controladas.
