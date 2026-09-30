#version 450
layout(location = 0) out vec4 color;
/* P6.9e: four distinct constant channels, no inputs. Expected RGBA8 40 80 bf ff. */
void main()
{
    color = vec4(0.25, 0.5, 0.75, 1.0);
}
