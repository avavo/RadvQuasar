#version 450
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(set = 0, binding = 0) uniform sampler2D t;
layout(location = 0) out vec4 o;
void main() {
    vec2 uv = (gl_FragCoord.xy - pc.a.xy) * pc.a.zw + pc.b.xy;
    int mode = int(pc.b.w);
    if (mode == 1) o = textureGather(t, uv, 0);
    else if (mode == 2) o = textureGather(t, uv, 1);
    else if (mode == 3) o = textureGather(t, uv, 2);
    else if (mode == 4) o = textureGather(t, uv, 3);
    else if (mode == 5) o = textureGather(t, uv, 0);
    else if (mode == 9) o = textureGrad(t, uv, vec2(pc.a.z, 0), vec2(0, pc.a.w));
    else if (mode == 10) o = texture(t, uv, -0.375);
    else {
        vec4 color = textureLod(t, uv, 0);
        if (mode == 6 || mode == 8) {
            if (color.a < 0.5) discard;
            if (mode == 8) color = texture(t, uv + vec2(pc.a.z * 0.375, pc.a.w * 0.25));
        }
        o = color;
    }
}
