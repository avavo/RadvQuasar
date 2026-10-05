#version 450
// host_stream (vk-geom-probe): red = depth from the CPU-written vertices, green = CPU-written uniform.
layout(set = 0, binding = 0) uniform U { vec4 v; } u;
layout(location = 0) out vec4 color;
void main() { color = vec4(gl_FragCoord.z, u.v.x, 0.75, 1.0); }
