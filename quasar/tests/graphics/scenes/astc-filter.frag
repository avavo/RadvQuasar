#version 450
layout(set=0,binding=0) uniform sampler2D tex;
layout(push_constant) uniform Params { vec4 params; } p;
layout(location=0) out vec4 color;
void main() {
    vec2 uv=vec2(-0.37,0.19)+gl_FragCoord.xy/64.0*vec2(1.63,1.21);
    if(p.params.w==0.0)
        color=texelFetch(tex,ivec2(gl_FragCoord.xy),int(p.params.z));
    else
        color=p.params.w==1.0?texture(tex,uv):textureLod(tex,uv,p.params.z);
}
