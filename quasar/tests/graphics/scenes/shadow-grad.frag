#version 450
layout(set=0,binding=0) uniform sampler2DShadow t;
layout(location=0) out vec4 o;
void main() { float x=textureGrad(t, vec3(0.5,0.5,0.5),vec2(0),vec2(0)); o=vec4(x); }
