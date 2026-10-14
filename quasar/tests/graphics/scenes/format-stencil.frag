#version 450
layout(set = 0, binding = 0) uniform usampler2D image;
layout(location = 0) out vec4 color;
void main() { color = vec4(float(texelFetch(image, ivec2(gl_FragCoord.xy), 0).r) / 255.0, 0.0, 0.0, 1.0); }
