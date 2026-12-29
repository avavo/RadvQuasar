#version 450
layout(push_constant) uniform Operands { vec4 value; } pc;
layout(location = 0) out vec4 color;
void main()
{
#ifdef STRICT
    precise float product = pc.value.x * pc.value.y;
    precise float result = product + pc.value.z;
#else
    float result = pc.value.x * pc.value.y + pc.value.z;
#endif
    uint bits = floatBitsToUint(result);
    color = vec4(float(bits & 255u), float((bits >> 8) & 255u),
                 float((bits >> 16) & 255u), float(bits >> 24)) / 255.0;
}
