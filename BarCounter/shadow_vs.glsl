#version 330 core
in vec3 vertex_position;

uniform mat4 M;
uniform mat4 lightSpace;

void main()
{
    gl_Position = lightSpace * M * vec4(vertex_position, 1.0);
}
