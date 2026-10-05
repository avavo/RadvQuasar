#version 450
layout(location=0) out vec4 o;
void main() {
    uint x = uint(gl_FragCoord.x);
    uint y = uint(gl_FragCoord.y);
    uint values[512];
    for (uint i = 0u; i < 512u; i++)
        values[i] = i * 1664525u + 1013904223u + y;
    uint selected = (x * 13u + y * 7u) & 511u;
    uint value = values[selected] ^ (values[(selected + 257u) & 511u] * 2654435761u);
    o = vec4(float(value & 255u), float((value >> 8u) & 255u), 128.0, 255.0) / 255.0;
}
