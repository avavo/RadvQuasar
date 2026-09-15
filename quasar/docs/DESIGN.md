# Design

The intended architecture is:

```text
Vulkan application
      |
      v
     RADV
      |
  NIR / ACO
      |
Xclipse hardware profile
      |
   SGPU winsys
      |
 libdrm_sgpu / DRM
      |
 /dev/dri/renderD128
      |
    SGPU KMD
      |
   Xclipse GPU
```

The backend is deliberately isolated from the proprietary Samsung Vulkan UMD. The first engineering milestone is to prove the SGPU memory, VM, submission and synchronization contract independently; only then should the code be wired into RADV's production winsys/device paths.
