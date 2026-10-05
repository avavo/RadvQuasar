#version 450
// copy_barrier (vk-geom-probe): red = depth of the copied triangle, so stale vertex data shows up.
layout(location = 0) out vec4 color;
void main() { color = vec4(gl_FragCoord.z, 0.5, 0.75, 1.0); }
