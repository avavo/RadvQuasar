#version 450
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(set = 0, binding = 0) uniform sampler1D t;
layout(location = 0) out vec4 o;
void main() { float x=(gl_FragCoord.x-pc.a.x)*pc.a.z+pc.b.x; o=texture(t,x); }
