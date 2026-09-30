#version 450
layout(location = 0) in vec2 pos;
layout(location = 0) out vec2 v_pos;
/* P6.9d: first shader pair with a VS -> FS varying (parameter export + interpolation). */
void main()
{
    v_pos = pos;
    gl_Position = vec4(pos, 0.0, 1.0);
}
