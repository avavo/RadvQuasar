#version 450
layout(set=0,binding=0) uniform sampler2D t;
layout(location=0) out vec4 o;
void main() { o=textureLod(t, vec2(0.2505,0.25),0.0); }
