#version 450
layout(set = 0, binding = 0) uniform sampler2D tex;
layout(push_constant) uniform Params { vec4 coord; } p;
layout(location = 0) out vec4 color;
void main() {
    color = textureLod(tex, (gl_FragCoord.xy + p.coord.zw) / p.coord.xy, 0.0);
}
