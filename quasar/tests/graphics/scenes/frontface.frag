#version 450
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(location = 0) out vec4 o;
/* Double-sided material: flip the normal on back faces (NIR may turn this into fsign(face) * n).
 * R = facing (1 front, 0 back), G = |flipped n.x| * 2 (must be 1), B = 1 if the flipped normal is
 * finite and has the expected sign. */
void main() {
    vec3 n = vec3(0.5, pc.a.y + 0.25, 1.0);
    vec3 nn = gl_FrontFacing ? n : -n;
    bool finite = !(isnan(nn.x) || isinf(nn.x) || isnan(nn.z));
    bool sign_ok = gl_FrontFacing ? nn.z > 0.0 : nn.z < 0.0;
    o = vec4(gl_FrontFacing ? 1.0 : 0.0, clamp(abs(nn.x) * 2.0, 0.0, 1.0), finite && sign_ok ? 1.0 : 0.0, 1.0);
}
