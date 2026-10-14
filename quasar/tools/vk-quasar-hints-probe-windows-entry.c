/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT */
/* Tiny PE entry point; mode comes from the isolated Android runner. */
#include <windows.h>
#include <stdio.h>
extern int main(int, char **);
void WINAPI quasar_probe_entry(void)
{
    char mode[16] = {0};
    char output[512] = {0};
    if(!GetEnvironmentVariableA("QUASAR_PROBE_MODE", mode, sizeof(mode))) ExitProcess(2);
    if(GetEnvironmentVariableA("QUASAR_PROBE_LOG", output, sizeof(output)))
    {
        if(!freopen(output,"w",stdout)) ExitProcess(3);
        if(!freopen(output,"a",stderr)) ExitProcess(3);
    }
    char *args[] = {"vk-quasar-hints-probe.exe", "loader:vulkan-1.dll", mode, 0};
    ExitProcess(main(3, args));
}
