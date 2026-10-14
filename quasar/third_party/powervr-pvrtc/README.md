# Decoder de referência PVRTC1

`PVRTDecompress.cpp`, `PVRTDecompress.h` e `LICENSE.md` são cópias sem alteração do [PowerVR Native SDK](https://github.com/powervr-graphics/Native_SDK/tree/63f0098acdc11ec9a072c30000d2fa670a955bee/framework/PVRCore/texture). Commit e SHA256 em `source.json`. Licença MIT e copyright Imagination preservados.

Usados pelo conversor separado `quasar/tools/pvrtc-decode.cpp`, não pelo ICD. `do2bitMode` significa PVRTC1 de 2 bits por pixel; não significa a família PVRTC2. Os testes usam a parte PVRTC; ETC não foi validado por esta rodada.
