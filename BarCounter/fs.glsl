#version 330 core

in vec3 vColor;
in vec3 vNormal;
in vec3 vFragPos;
in vec2 vUV;
in vec4 vLightSpacePos;

uniform vec3 lightPos;
uniform vec3 lightColor;
uniform vec3 viewPos;

uniform float ambientStrength;
uniform float specStrength;
uniform float shininess;

uniform sampler2D texA;
uniform sampler2D texB;
uniform sampler2D texC;

uniform int useTexture;

uniform float uvY_top;
uniform float uvY_bottom;
uniform float blendWidth;

uniform sampler2D shadowMap;

out vec4 frag_color;

struct SpotLight
{
    vec3 position;
    vec3 direction;     // куда светит (лучше нормализованный)
    vec3 color;
    float intensity;    // мощность

    float cutOff;       // cos(innerAngle)
    float outerCutOff;  // cos(outerAngle)
};

uniform SpotLight canopyLight;

float ShadowFactor(vec3 N, vec3 L)
{
    vec3 proj = vLightSpacePos.xyz / vLightSpacePos.w;
    proj = proj * 0.5 + 0.5;

    // вне карты — без тени
    if (proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0) return 0.0;
    if (proj.z > 1.0) return 0.0;

    float bias = max(0.0025 * (1.0 - dot(N, L)), 0.0008);

    float shadow = 0.0;
    vec2 texel = 1.0 / vec2(textureSize(shadowMap, 0));

    for(int x=-1; x<=1; x++)
    for(int y=-1; y<=1; y++)
    {
        float depth = texture(shadowMap, proj.xy + vec2(x,y)*texel).r;
        shadow += (proj.z - bias > depth) ? 1.0 : 0.0;
    }
    shadow /= 9.0;
    return shadow;
}

vec3 ApplyCanopySpot(vec3 N, vec3 fragPos, vec3 V, vec3 baseColor)
{
    // Если intensity == 0, быстро выходим (и если uniform не выставлен — тоже безопасно)
    if (canopyLight.intensity <= 0.0) return vec3(0.0);

    vec3 Lc = canopyLight.position - fragPos;
    float dist = length(Lc);
    vec3 Ldir = Lc / max(dist, 1e-6);

    // spot cone
    vec3 spotDir = normalize(canopyLight.direction);
    float theta = dot(Ldir, normalize(-spotDir));
    float eps = max(canopyLight.cutOff - canopyLight.outerCutOff, 1e-6);
    float cone = clamp((theta - canopyLight.outerCutOff) / eps, 0.0, 1.0);

    // затухание
    float atten = 1.0 / (1.0 + 0.22 * dist + 0.20 * dist * dist);

    // diffuse
    float diff = max(dot(N, Ldir), 0.0);

    // spec (слабее основного)
    vec3 R = reflect(-Ldir, N);
    float spec = pow(max(dot(V, R), 0.0), shininess);

    vec3 light = canopyLight.color * (diff + (specStrength * 0.5) * spec);
    light *= canopyLight.intensity * cone * atten;

    // albedo — как у тебя: умножаем в конце
    return light * baseColor;
}

void main()
{
    // ---------- ALBEDO ----------
    vec3 base = vColor;

    if (useTexture != 0)
    {
        vec3 a = texture(texA, vUV).rgb;
        vec3 b = texture(texB, vUV).rgb;
        vec3 c = texture(texC, vUV).rgb;

        float w = max(blendWidth, 0.0001);

        float topMask = smoothstep(uvY_top - w, uvY_top + w, vUV.y);
        float bottomMask = 1.0 - smoothstep(uvY_bottom - w, uvY_bottom + w, vUV.y);

        vec3 midTop = mix(a, b, topMask);
        vec3 tex = mix(midTop, c, bottomMask);

        base *= tex;
    }

    // ---------- MAIN LIGHT (WITH SHADOW) ----------
    vec3 N = normalize(vNormal);
    vec3 L = normalize(lightPos - vFragPos);
    vec3 V = normalize(viewPos - vFragPos);
    vec3 R = reflect(-L, N);

    vec3 ambient = ambientStrength * lightColor;

    float diff = max(dot(N, L), 0.0);
    vec3 diffuse = diff * lightColor;

    float spec = pow(max(dot(V, R), 0.0), shininess);
    vec3 specular = specStrength * spec * lightColor;

    float sh = ShadowFactor(N, L);

    vec3 lighting = ambient + (1.0 - sh) * (diffuse + specular);

    // albedo в конце
    vec3 result = lighting * base;

    // ---------- CANOPY LIGHT (NO SHADOW) ----------
    result += ApplyCanopySpot(N, vFragPos, V, base);

    frag_color = vec4(result, 1.0);
}
