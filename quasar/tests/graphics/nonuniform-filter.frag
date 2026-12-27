#version 450
#extension GL_EXT_nonuniform_qualifier : require
layout(set = 0, binding = 0) uniform sampler2D images[2];
layout(location = 0) out vec4 color;
void main()
{
    uint index = (uint(gl_FragCoord.x) ^ uint(gl_FragCoord.y)) & 1u;
    vec4 filtered = textureLod(images[nonuniformEXT(index)], vec2(0.5), 0.0);
    vec4 gathered = textureGatherOffset(images[nonuniformEXT(index)], vec2(0.5), ivec2(1, 0), 0);
    color = vec4(filtered.r, gathered.x, gathered.y, gathered.z);
}
