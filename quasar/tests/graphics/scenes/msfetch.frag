#version 450
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(set = 0, binding = 0) uniform sampler2DMS t;
layout(location = 0) out vec4 o;
void main() {
    int w = int(pc.a.x);
    ivec2 p = ivec2(gl_FragCoord.xy);
    int s = p.x / w;
    o = texelFetch(t, ivec2(p.x - s * w, p.y), s);
}
