#version 450
#if DEMOTE
#extension GL_EXT_demote_to_helper_invocation : require
#endif
#if KIND == 3
layout(set=0,binding=0) uniform usampler2D tex;
#elif KIND == 4
layout(set=0,binding=0) uniform sampler2DShadow tex;
#else
layout(set=0,binding=0) uniform sampler2D tex;
#endif
layout(location=0) out vec4 color;
void main() {
    ivec2 pixel = ivec2(gl_FragCoord.xy);
#if DEMOTE
    if (((pixel.x ^ pixel.y) & 1) == 0) demote;
#endif
    vec2 uv = (vec2(pixel) * 0.5 + vec2(-1.25, 0.25)) / vec2(13.0, 9.0);
#if KIND == 4
#if OFFSET
    color = textureGatherOffset(tex, uv, 0.4375, ivec2(1, -1));
#else
    color = textureGather(tex, uv, 0.4375);
#endif
#else
#if OFFSET
    color = vec4(textureGatherOffset(tex, uv, ivec2(1, -1), COMPONENT));
#else
    color = vec4(textureGather(tex, uv, COMPONENT));
#endif
#endif
}
