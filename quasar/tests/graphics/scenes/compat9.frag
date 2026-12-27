#version 460
layout(location=0) flat in uint color_id;
layout(location=0) out vec4 color;
void main()
{
   color = vec4(color_id == 0u, color_id == 1u, color_id == 2u, 1);
}
