#version 330 core

layout(location=0) in vec3 vertex_position;
layout(location=1) in vec3 vertex_color;
layout(location=2) in vec3 vertex_normal;
layout(location=3) in vec2 vertex_uv;

uniform mat4 M;
uniform mat4 V;
uniform mat4 P;

out vec3 vColor;
out vec3 vNormal;
out vec3 vFragPos;
out vec2 vUV;
out vec4 vLightSpacePos;
uniform mat4 lightSpace;

void main()
{
    vec4 worldPos = M * vec4(vertex_position, 1.0);
    vFragPos = worldPos.xyz;

    mat3 normalMat = transpose(inverse(mat3(M)));
    vNormal = normalize(normalMat * vertex_normal);

    vColor = vertex_color;
    vUV = vertex_uv;

    gl_Position = P * V * worldPos;

    vLightSpacePos = lightSpace * worldPos;
}
