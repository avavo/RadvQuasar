#version 450
// copy_barrier (vk-geom-probe): vertices come from a buffer written by vkCmdCopyBuffer right before.
layout(location = 0) in vec4 pos;
void main() { gl_Position = pos; }
