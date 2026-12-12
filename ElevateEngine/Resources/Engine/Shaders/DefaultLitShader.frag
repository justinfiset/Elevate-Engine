layout(location = 0) out vec4 o_Color;
layout(location = 1) out vec4 o_Normal;
layout(location = 2) out vec4 o_Material; // r : Roughness, g : Metallic, b : AO, a : packed flat normal

in vec2 textCord;
in vec3 fragPos;
in mat3 TBN;
in vec3 gridPos;
in vec3 gridNormal;

vec3 defaultColor       = vec3(1.0, 1.0, 1.0);
// Keep materials without a roughness map slightly matte by default.
float defaultRoughness  = 0.65;
float defaultMetallic   = 0.0;
float defaultAO         = 1.0;

// Imported materials provide scalar fallbacks in addition to their textures.
// The flag keeps primitives and materials without import data on the shader's
// built-in defaults (including the checkerboard debug grid).
uniform int useMaterialValues;
uniform vec3 materialBaseColor;
uniform float materialRoughness;
uniform float materialMetallic;
uniform float materialAO;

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

float PackFlatNormal(vec3 worldNormal)
{
    vec3 n = normalize(worldNormal);
    float denom = abs(n.x) + abs(n.y) + abs(n.z);
    vec2 p = denom > 0.0001 ? n.xy / denom : vec2(0.0);

    if (n.z < 0.0)
    {
        vec2 signP = vec2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
        p = (vec2(1.0) - abs(p.yx)) * signP;
    }

    vec2 quantized = floor(clamp(p * 0.5 + 0.5, 0.0, 1.0) * 31.0 + 0.5);
    return quantized.x + quantized.y * 32.0;
}

void SampleDebugGrid(vec3 localPos, vec3 localNormal,
    out vec3 gridColor, out float gridRoughness, out float lineMask, out vec2 gridTilt)
{
    vec3 absNormal = abs(normalize(localNormal));
    vec2 uv;

    if (absNormal.y >= absNormal.x && absNormal.y >= absNormal.z)
    {
        uv = localPos.xz;
    }
    else if (absNormal.x >= absNormal.z)
    {
        uv = localPos.zy;
    }
    else
    {
        uv = localPos.xy;
    }

    vec2 pixelWidth = max(fwidth(uv), vec2(0.0001));
    vec2 minorSigned = fract(uv + 0.5) - 0.5;
    vec2 minorLineWidth = max(pixelWidth, min(pixelWidth * 2.0, vec2(0.025)));
    vec2 minorCell = abs(minorSigned) / minorLineWidth;
    float minorLine = 1.0 - min(min(minorCell.x, minorCell.y), 1.0);

    vec2 majorUv = uv * 0.1;
    vec2 majorWidth = max(fwidth(majorUv), vec2(0.0001));
    vec2 majorSigned = fract(majorUv + 0.5) - 0.5;
    vec2 majorLineWidth = max(majorWidth, min(majorWidth * 2.0, vec2(0.02)));
    vec2 majorCell = abs(majorSigned) / majorLineWidth;
    float majorLine = 1.0 - min(min(majorCell.x, majorCell.y), 1.0);

    float checker = mod(floor(uv.x) + floor(uv.y), 2.0);
    vec3 color = mix(vec3(0.20, 0.21, 0.24), vec3(0.30, 0.31, 0.35), checker);
    color = mix(color, vec3(0.52, 0.54, 0.58), minorLine * 0.60);
    color = mix(color, vec3(0.92, 0.94, 1.00), majorLine * 0.72);

    vec2 minorEdgeWidth = min(pixelWidth * 5.0, vec2(0.07));
    vec2 majorEdgeWidth = min(majorWidth * 5.0, vec2(0.05));
    vec2 minorBevel = sign(minorSigned)
        * (1.0 - smoothstep(vec2(0.0), minorEdgeWidth, abs(minorSigned)));
    vec2 majorBevel = sign(majorSigned)
        * (1.0 - smoothstep(vec2(0.0), majorEdgeWidth, abs(majorSigned)));

    gridTilt = -(minorBevel * 0.18 + majorBevel * 0.32);
    lineMask = max(minorLine, majorLine);
    gridColor = color;
    gridRoughness = mix(0.68, 0.34, lineMask);
}

void main()
{
    vec3 fallbackColor = useMaterialValues == 1 ? materialBaseColor : defaultColor;
    float fallbackRoughness = useMaterialValues == 1 ? materialRoughness : defaultRoughness;
    float fallbackMetallic = useMaterialValues == 1 ? materialMetallic : defaultMetallic;
    float fallbackAO = useMaterialValues == 1 ? materialAO : defaultAO;

    // o_Color
    vec3 albedo = GetTextureColor(diffuseTex, textCord, fallbackColor, has_diffuseTex);

    // o_Normal
    vec3 unitNormal = GetNormal();

    // o_Material
    float roughness = GetTextureScalar(roughnessTex, textCord, fallbackRoughness, has_roughnessTex);
    float metallic  = GetTextureScalar(metallicTex, textCord, fallbackMetallic, has_metallicTex);
    float ao        = GetTextureScalar(aoTex, textCord, fallbackAO, has_aoTex);

    if (has_diffuseTex != 1 && useMaterialValues != 1)
    {
        vec3 gridColor;
        float gridRoughness;
        float lineMask;
        vec2 gridTilt;
        SampleDebugGrid(gridPos, gridNormal, gridColor, gridRoughness, lineMask, gridTilt);

        albedo = gridColor;
        unitNormal = normalize(TBN * normalize(vec3(gridTilt, 1.0)));
        roughness = mix(roughness, gridRoughness, lineMask * 0.85);
    }

    o_Color = vec4(albedo, 1.0);
    o_Normal = vec4(unitNormal, 1.0);
    o_Material = vec4(roughness, metallic, ao, PackFlatNormal(normalize(TBN[2])));
}
