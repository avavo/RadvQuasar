#version 450
layout(constant_id=0) const int split = 0;
layout(constant_id=1) const int operation = 0;
layout(constant_id=2) const int component = 0;
layout(set=0,binding=0) uniform sampler2DArray first_texture;
layout(set=0,binding=1) uniform sampler2DArray second_texture;
layout(push_constant) uniform Params { vec4 first; vec4 second; vec4 third; vec4 fourth; } p;
layout(location=0) out vec4 color;
vec4 fetch_value(sampler2DArray source)
{
    vec3 uv = vec3((gl_FragCoord.xy+p.second.xy)*p.first.zw,p.second.w);
    if (operation == 0) return textureLod(source,uv,p.second.z);
    if (operation == 1) return texture(source,uv);
    if (operation == 2) return textureGrad(source,uv,p.third.xy,p.third.zw);
    if (operation == 3) {
        ivec3 size = textureSize(source,int(p.second.z));
        return texelFetch(source,ivec3(ivec2(gl_FragCoord.xy)%size.xy,int(p.second.w)),int(p.second.z));
    }
    if (split != 0 && component == 2) return textureGather(second_texture,uv,0);
    if (split != 0 && component == 3) return vec4(1.0);
    if (component == 0) return textureGather(source,uv,0);
    if (component == 1) return textureGather(source,uv,1);
    if (component == 2) return textureGather(source,uv,2);
    return textureGather(source,uv,3);
}
void main()
{
    color=fetch_value(first_texture);
    if (split != 0 && operation != 4) color=vec4(color.rg,fetch_value(second_texture).r,1.0);
}
