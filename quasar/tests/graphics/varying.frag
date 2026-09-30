#version 450
layout(location = 0) in vec2 v_pos;
layout(location = 0) out vec4 color;
void main()
{
    color = vec4(v_pos * 0.5 + 0.5, 0.75, 1.0);
}
