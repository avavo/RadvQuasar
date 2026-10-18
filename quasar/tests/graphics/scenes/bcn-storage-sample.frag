#version 450
layout(constant_id=0) const int mode = 0;
layout(set=0,binding=0) uniform sampler2D first_texture;
layout(set=0,binding=1) uniform sampler2D second_texture;
layout(push_constant) uniform Params { vec4 first; vec4 second; vec4 third; vec4 fourth; } p;
layout(location=0) out vec4 color;
void main()
{
    vec2 uv = (gl_FragCoord.xy+p.second.xy)*p.first.zw;
    color = textureLod(first_texture,uv,0.0);
    if (mode == 1) color = vec4(color.rg,textureLod(second_texture,uv,0.0).r,1.0);
    if (mode == 2) color = vec4(color.r,color.a,0.0,1.0);
}
