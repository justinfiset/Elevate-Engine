precision highp float;

layout(location = 0) out vec4 FragColor;

uniform vec4 outlineColor;

void main()
{
    FragColor = outlineColor;
}
