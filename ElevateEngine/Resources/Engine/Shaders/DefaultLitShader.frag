layout(location = 0) out vec4 o_Color;
layout(location = 1) out vec4 o_Normal;
layout(location = 2) out vec4 o_Material; // r : Roughness, g : Metallic, b : AO, a : unused

in vec2 textCord;
in vec3 fragPos;
in mat3 TBN;

vec3 defaultColor       = vec3(1.0, 1.0, 1.0);
float defaultRoughness  = 0.5;
float defaultMetallic   = 0.0;
float defaultAO         = 1.0;

uniform sampler2D diffuseTex;
uniform int has_diffuseTex;

uniform sampler2D normalTex;
uniform int has_normalTex;

uniform sampler2D aoTex;
uniform int has_aoTex;

uniform sampler2D roughnessTex;
uniform int has_roughnessTex;

uniform sampler2D metallicTex;
uniform int has_metallicTex;

vec3 GetTextureColor(sampler2D tex, vec2 uv, vec3 fallbackColor, int hasTexture) {
    if (hasTexture == 1) {
        return texture(tex, uv).rgb;
    }
    return fallbackColor;
}

float GetTextureScalar(sampler2D tex, vec2 uv, float fallbackValue, int hasTexture) {
    if (hasTexture == 1) {
        return texture(tex, uv).r;
    }
    return fallbackValue;
}

vec3 GetNormal()
{
    if (has_normalTex == 1)
    {
        vec3 localNormal = texture(normalTex, textCord).rgb;
        localNormal = localNormal * 2.0 - 1.0; // Convert [0, 1] -> [-1, 1]
        return normalize(TBN * localNormal);
    }
    else
    {
        return normalize(TBN[2]);
    }
}

// Procedural stand-in for Unreal's default checker/grid debug texture.
// Uses world space so grid size stays constant across scaled objects, and
// picks a projection from the geometric normal to avoid stretching on walls.
vec3 GetDebugGridColor(vec3 worldPos, vec3 worldNormal)
{
    vec3 absNormal = abs(normalize(worldNormal));
    vec2 uv;

    if (absNormal.y >= absNormal.x && absNormal.y >= absNormal.z)
    {
        uv = worldPos.xz;
    }
    else if (absNormal.x >= absNormal.z)
    {
        uv = worldPos.zy;
    }
    else
    {
        uv = worldPos.xy;
    }

    vec2 pixelWidth = max(fwidth(uv), vec2(0.0001));
    vec2 minorCell = abs(fract(uv - 0.5) - 0.5) / pixelWidth;
    float minorLine = 1.0 - min(min(minorCell.x, minorCell.y), 1.0);

    vec2 majorUv = uv * 0.1;
    vec2 majorWidth = max(fwidth(majorUv), vec2(0.0001));
    vec2 majorCell = abs(fract(majorUv - 0.5) - 0.5) / majorWidth;
    float majorLine = 1.0 - min(min(majorCell.x, majorCell.y), 1.0);

    float checker = mod(floor(uv.x) + floor(uv.y), 2.0);
    vec3 color = mix(vec3(0.16, 0.17, 0.19), vec3(0.25, 0.26, 0.29), checker);
    color = mix(color, vec3(0.45, 0.47, 0.50), minorLine * 0.65);
    color = mix(color, vec3(0.88, 0.90, 0.95), majorLine * 0.80);

    return color;
}

void main()
{
    // o_Color
    vec3 albedo = GetTextureColor(diffuseTex, textCord, defaultColor, has_diffuseTex);
    if (has_diffuseTex != 1)
    {
        albedo = GetDebugGridColor(fragPos, TBN[2]);
    }
    // o_Normal
    vec3 unitNormal = GetNormal();
    // o_Material
    float roughness = GetTextureScalar(roughnessTex, textCord, defaultRoughness, has_roughnessTex);
    float metallic  = GetTextureScalar(metallicTex, textCord, defaultMetallic, has_metallicTex);
    float ao        = GetTextureScalar(aoTex, textCord, defaultAO, has_aoTex);

    o_Color = vec4(albedo, 1.0);
    o_Normal = vec4(unitNormal, 1.0);
    o_Material = vec4(roughness, metallic, ao, 1.0);
}