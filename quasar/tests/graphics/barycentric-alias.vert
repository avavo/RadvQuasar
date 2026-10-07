#version 450
layout(location = 0) out vec3 value;
void main() {
    const vec2 pos[3] = vec2[3](vec2(-1,-1), vec2(3,-1), vec2(-1,3));
    const float weights[3] = float[3](1, 2, 4);
    const vec3 data[3] = vec3[3](vec3(.125,.25,.5), vec3(.875,.125,.25), vec3(.25,.75,.125));
    float w = weights[gl_VertexIndex];
    gl_Position = vec4(pos[gl_VertexIndex] * w, 0, w);
    value = data[gl_VertexIndex];
}
