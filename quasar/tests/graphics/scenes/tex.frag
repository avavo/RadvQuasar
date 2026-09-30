#version 450
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(set = 0, binding = 0) uniform sampler2D t;
layout(location = 0) out vec4 o;
void main() {
    vec2 l = (gl_FragCoord.xy - pc.a.xy) * pc.a.zw + pc.b.xy;
    int mode = int(pc.b.w);
    if (mode == 1)
        o = textureLod(t, l, pc.b.z);
    else if (mode == 2)
        o = texture(t, vec2(l.x * (1.0 + l.y * 4.0), l.y * 8.0));
    else
        o = texture(t, l);
}
