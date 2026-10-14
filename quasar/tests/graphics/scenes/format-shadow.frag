#version 450
layout(set = 0, binding = 0) uniform sampler2DShadow image;
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(location = 0) out vec4 color;
void main() {
    float value = texture(image, vec3(gl_FragCoord.xy / vec2(textureSize(image, 0)), pc.a.x));
    color = vec4(value, value, value, 1.0);
}
