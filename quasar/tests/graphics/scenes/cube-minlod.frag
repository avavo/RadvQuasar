#version 450
layout(set=0,binding=0) uniform samplerCube t;
layout(location=0) out vec4 o;
void main(){ o=textureLod(t,vec3(1,0,1),0.0); }
