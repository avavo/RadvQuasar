#version 450
layout(set=0,binding=0) uniform sampler2D tex;
layout(push_constant) uniform Params { vec4 p; } pc;
layout(location=0) out vec4 color;
void main() {
    color = pc.p.w == 0.0
        ? texelFetch(tex, ivec2(gl_FragCoord.xy), int(pc.p.z))
        : textureLod(tex, (gl_FragCoord.xy + vec2(0.25)) / pc.p.xy, pc.p.z);
}
