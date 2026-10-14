#version 450
layout(set = 0, binding = 0) uniform sampler2D tex;
layout(push_constant) uniform Params { vec4 coord; } p;
layout(location = 0) out vec4 color;
void main() {
    if (p.coord.w == 0.0)
        color = texelFetch(tex, ivec2(gl_FragCoord.xy), 0);
    else
        color = textureLod(tex, p.coord.xy, p.coord.z);
}
