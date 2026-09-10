# Controlled input[2]+1 reference

Samsung reference on S926B passed VkWaitForFences result0 and readback13579be0
for input13579bdf, mismatches0. Complete ioctl raw returns/errno retained in
reference.log. This is vendor execution, not yet independent index2 execution.

Compared all 65536 program bytes with three-steps-01 index1: only offset0x1c
changes e0500004 -> e0500008. SHA256 of new program:
4B4B750F990FCBA698EB9FC94DAA8A57A0E1A30A59F54292C462D6A55DE0201D.
The descriptor convention remains SH[2e13]=6, SH[2e42]=00050000.
Observed indices0/1/2 thus have low values0/4/8 in the same word. Linear byte
offset encoding beyond those points remains a hypothesis, not general ISA proof.

Build: scripts/build-reference.ps1 -SsboRead -AddOne -InputIndex 2
-OutputDirectory radv-xclipse940/build-index2-reference-20260908-01 (script is
under radv-xclipse940). Exact capture command and log hash are in reference.json;
capture/ retains all 14 BO snapshots. Build script changed only allowed input
index set; shader, push complement and validation paths were reused unchanged.
Next: admit index2+1 only in encoder/NIR, run independent fence/readback/controls.
