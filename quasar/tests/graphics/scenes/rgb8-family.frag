#version 450
#if defined(UNSIGNED_RGB8)
layout(set = 0, binding = 0) uniform usampler2D tex;
#elif defined(SIGNED_RGB8)
layout(set = 0, binding = 0) uniform isampler2D tex;
#else
layout(set = 0, binding = 0) uniform sampler2D tex;
#endif
layout(location = 0) out vec4 color;
void main() { color = vec4(texelFetch(tex, ivec2(gl_FragCoord.xy), 0)); }
