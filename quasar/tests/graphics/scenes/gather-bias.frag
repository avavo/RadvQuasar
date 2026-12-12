#version 450
#extension GL_AMD_texture_gather_bias_lod : require
layout(set=0,binding=0) uniform sampler2D t;
layout(location=0) out vec4 o;
void main() { o=textureGatherOffset(t, gl_FragCoord.xy/8.0, ivec2(1,0), 2, 2.0); }
