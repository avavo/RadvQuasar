// SPDX-License-Identifier: MIT
#version 450
layout(location = 0) out vec4 color;
layout(location = 1) out vec4 bright;
void main() {
    uvec2 p = uvec2(gl_FragCoord.xy);
    uint k = ((p.x / 17u) ^ (p.y / 13u)) & 15u;
    vec3 v = vec3(float((k & 3u) + 1u), float(((k >> 2u) & 3u) + 1u), float(((k * 3u) & 7u) + 1u));
    color = vec4(v, 1.0);
    bright = vec4(v * 0.25, 1.0);
}
