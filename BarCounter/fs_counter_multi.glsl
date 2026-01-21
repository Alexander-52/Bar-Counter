#version 330 core

in vec3 vNormal;
in vec3 vFragPos;
in vec2 vUV;
in vec4 vLightSpacePos;

out vec4 frag_color;

uniform sampler2D texA; // unit0
uniform sampler2D texB; // unit1
uniform sampler2D texC; // unit2

uniform float y_top;
uniform float y_bottom;
uniform float blendWidth;

uniform vec3 lightPos;
uniform vec3 lightColor;
uniform vec3 viewPos;
uniform float ambientStrength;
uniform float specStrength;
uniform float shininess;

uniform vec2 uvScaleA;
uniform vec2 uvScaleB;
uniform vec2 uvScaleC;

uniform sampler2D shadowMap;

float ShadowFactor(vec3 N, vec3 L)
{
    vec3 proj = vLightSpacePos.xyz / vLightSpacePos.w;
    proj = proj * 0.5 + 0.5;

    // если вне shadowmap Ч без тени
    if (proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0) return 0.0;
    if (proj.z > 1.0) return 0.0;

    float bias = max(0.0020 * (1.0 - dot(N, L)), 0.0005);

    float shadow = 0.0;
    vec2 texel = 1.0 / vec2(textureSize(shadowMap, 0));

    for (int x = -1; x <= 1; x++)
    for (int y = -1; y <= 1; y++)
    {
        float depth = texture(shadowMap, proj.xy + vec2(x,y) * texel).r;
        shadow += (proj.z - bias > depth) ? 1.0 : 0.0;
    }
    shadow /= 9.0;
    return shadow;
}

vec3 SampleMaterial()
{
    float bw = max(blendWidth, 0.0001);

    float t = 0.0;
    if (y_top != y_bottom)
        t = clamp((vFragPos.y - y_bottom) / (y_top - y_bottom), 0.0, 1.0);

    float woodToPlastic  = smoothstep(0.0, bw, t);
    float plasticToMetal = smoothstep(1.0 - bw, 1.0, t);

    vec3 A = texture(texA, vUV * uvScaleA).rgb;
    vec3 B = texture(texB, vUV * uvScaleB).rgb;
    vec3 C = texture(texC, vUV * uvScaleC).rgb;

    vec3 base = mix(B, A, woodToPlastic);
    base = mix(base, C, plasticToMetal);
    return base;
}

void main()
{
    vec3 baseColor = SampleMaterial();

    vec3 N = normalize(vNormal);
    vec3 L = normalize(lightPos - vFragPos);
    vec3 V = normalize(viewPos - vFragPos);
    vec3 R = reflect(-L, N);

    vec3 ambient  = ambientStrength * lightColor;
    float diff    = max(dot(N, L), 0.0);
    vec3 diffuse  = diff * lightColor;

    float spec    = pow(max(dot(V, R), 0.0), shininess);
    vec3 specular = specStrength * spec * lightColor;

    float sh = ShadowFactor(N, L);

    vec3 lighting = ambient + (1.0 - sh) * (diffuse + specular);

    vec3 result = lighting * baseColor;
    frag_color = vec4(result, 1.0);
}
