#version 450
// host_stream (vk-geom-probe): vertices written by the CPU into host-coherent memory every frame.
layout(location = 0) in vec4 pos;
void main() { gl_Position = pos; }
