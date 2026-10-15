// SPDX-License-Identifier: MIT
#version 450
layout(binding = 0) uniform sampler2D source;
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(location = 0) out vec4 color;
void main() {
    vec2 uv = gl_FragCoord.xy * pc.a.xy;
    vec2 stepUV = pc.a.zw;
    vec4 v = vec4(0.0);
    for (int i = -12; i <= 12; ++i)
        v += texture(source, uv + float(i) * stepUV) * (i == 0 ? 0.25 : 0.03125);
    color = v * pc.b.x;
}
