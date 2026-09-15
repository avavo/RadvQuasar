# Preparado, NÃO executado — offset0x3fffc

O usuário pediu mudança para outro ponto do port antes do envio à GPU.
Build experimental build-ab256-lastword-20260914-01 e testes host preservados.
Não houve ADB push, captura, CS, fence ou readback deste experimento.

A admissão de0x3fffc foi retirada do código ativo; novamente rejeitado pela
API/CLI. O binário arquivado ainda contém a hipótese e não representa uma
liberação validada. Seus testes offline não provam execução GPU.

Último estado hardware permanece ../2026-09-14-ab-resource256-01/RESULTS.md:
256KiB e20000/20004/20008,40 submits próprios,76 host,155 auditorias.
Nova direção: representação explícita de byte offset/recurso na IR, sem ampliar
o domínio NIR nem inventar encodings.
