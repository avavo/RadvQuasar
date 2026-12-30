#version 450
#extension GL_EXT_nonuniform_qualifier : require
layout(set = 0, binding = 0) uniform sampler2D images[2];
layout(location = 0) out vec4 color;
void main()
{
    uint index = (uint(gl_FragCoord.x) ^ uint(gl_FragCoord.y)) & 1u;
    vec2 uv = gl_FragCoord.xy / 32.0;
    vec4 filtered = textureLod(images[nonuniformEXT(index)], uv, 0.0);
    vec4 gathered = textureGather(images[nonuniformEXT(index)], uv, 2);
    color = vec4(filtered.rgb, gathered.x);
}
