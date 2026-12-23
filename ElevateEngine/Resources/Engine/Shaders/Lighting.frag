precision highp float;
precision highp int;
precision highp sampler2DShadow;

#define EE_PI 3.14159265359

in vec2 v_TexCoord;
out vec4 FragColor;

uniform sampler2D g_Color;
uniform sampler2D g_Normal;
uniform sampler2D g_Material;
uniform sampler2D g_Depth;
uniform sampler2D g_SSAO;
uniform samplerCube environmentMap;
uniform int hasEnvironmentMap;

uniform vec3 camPos;
uniform mat4 inverseProjection;
uniform mat4 inverseView;
uniform mat4 view;

#define NUM_CASCADES 4
uniform sampler2DShadow shadowMapArray[NUM_CASCADES];
uniform mat4 lightSpaceMatrices[NUM_CASCADES];
uniform float cascadeSplitDepths[NUM_CASCADES];

struct DirLight {
    vec3 direction;
    vec3 color;
    float intensity;
};
uniform DirLight dirLight;

#define NR_POINT_LIGHTS 32
struct PointLight {
    vec3 position;
    float intensity;
    float constant;
    float linear;
    float quadratic;  
    vec3 color;
};
uniform PointLight pointLights[NR_POINT_LIGHTS];
uniform int u_NumPointLights;

#define NR_SPOT_LIGHTS 32
struct SpotLight {
    vec3 position;
    vec3 direction;
    vec3 color;
    float intensity;
    float constant;
    float linear;
    float quadratic;
    float innerCutoff;
    float outerCutoff;
};
uniform SpotLight spotLights[NR_SPOT_LIGHTS];
uniform int u_NumSpotLights;

vec3 ReconstructWorldPos(vec2 uv, float depth) {
    float z = depth * 2.0 - 1.0;
    vec4 clipSpacePos = vec4(uv * 2.0 - 1.0, z, 1.0);
    vec4 viewSpacePos = inverseProjection * clipSpacePos;
    viewSpacePos /= viewSpacePos.w;
    vec4 worldSpacePos = inverseView * viewSpacePos;
    return worldSpacePos.xyz;
}

float DistributionGGX(float NdotH, float roughness)
{
    float a = roughness * roughness;
    float a2 = a * a;
    float denom = NdotH * NdotH * (a2 - 1.0) + 1.0;
    return a2 / max(EE_PI * denom * denom, 0.0001);
}

float GeometrySchlickGGX(float NdotX, float roughness)
{
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return NdotX / max(NdotX * (1.0 - k) + k, 0.0001);
}

float GeometrySmith(float NdotV, float NdotL, float roughness)
{
    return GeometrySchlickGGX(NdotV, roughness) * GeometrySchlickGGX(NdotL, roughness);
}

vec3 FresnelSchlick(float cosTheta, vec3 F0)
{
    return F0 + (vec3(1.0) - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 ComputeAmbient(vec3 albedo, vec3 F0, float metallic, float ao, vec3 ambientColor)
{
    vec3 kD = (vec3(1.0) - F0) * (1.0 - metallic);
    return (kD * albedo + F0 * 0.04) * ao * ambientColor;
}

vec3 ComputeDirectLight(vec3 radiance, vec3 lightDir, vec3 albedo, float roughness, float metallic, vec3 normal, vec3 viewDir)
{
    vec3 halfDir = normalize(lightDir + viewDir);
    float NdotL = max(dot(normal, lightDir), 0.0);
    float NdotV = max(dot(normal, viewDir), 0.0001);
    float NdotH = max(dot(normal, halfDir), 0.0);
    float HdotV = max(dot(halfDir, viewDir), 0.0);

    vec3 F0 = mix(vec3(0.04), albedo, metallic);
    vec3 F = FresnelSchlick(HdotV, F0);
    vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);

    float D = DistributionGGX(NdotH, roughness);
    float G = GeometrySmith(NdotV, NdotL, roughness);
    vec3 specular = (D * G * F) / max(4.0 * NdotV * NdotL, 0.0001);
    vec3 diffuse = kD * albedo / EE_PI;

    return (diffuse + specular) * radiance * NdotL;
}

// Contournement WebGL pour les tableaux de samplers dynamiques via un switch statique
float SampleShadowMapCascade(int layer, vec3 sampleCoord)
{
    if (layer == 0) return texture(shadowMapArray[0], sampleCoord);
    if (layer == 1) return texture(shadowMapArray[1], sampleCoord);
    if (layer == 2) return texture(shadowMapArray[2], sampleCoord);
    return texture(shadowMapArray[3], sampleCoord);
}

vec2 GetShadowMapSize(int layer)
{
    if (layer == 0) return vec2(textureSize(shadowMapArray[0], 0));
    if (layer == 1) return vec2(textureSize(shadowMapArray[1], 0));
    if (layer == 2) return vec2(textureSize(shadowMapArray[2], 0));
    return vec2(textureSize(shadowMapArray[3], 0));
}

float CalcShadowCascade(int layer, vec3 fragPos, vec3 localNormal, vec3 lightDir)
{
    float cosTheta = max(dot(normalize(localNormal), lightDir), 0.0);

    // Keep the normal offset tiny. The shadow pass uses front faces plus
    // polygon offset, so large offsets are no longer needed to hide acne.
    float normalOffsetScale = 0.005;
    vec3 biasedFragPos = fragPos + normalize(localNormal) * (normalOffsetScale * (1.0 - cosTheta));

    vec4 fragPosLightSpace = lightSpaceMatrices[layer] * vec4(biasedFragPos, 1.0);
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    projCoords = projCoords * 0.5 + 0.5;

    vec2 texelSize = vec2(1.0) / GetShadowMapSize(layer);

    // Only a small residual bias is needed now that the shadow pass uses
    // front faces and polygon offset. Keeping this low prevents the shadow
    // from separating from its caster. Derivatives are taken before the
    // early-out to stay uniform.
    vec2 dUVdx = dFdx(projCoords.xy);
    vec2 dUVdy = dFdy(projCoords.xy);
    float dU = max(length(dUVdx), 0.00001);
    float dV = max(length(dUVdy), 0.00001);
    float slope = max(abs(dFdx(projCoords.z)) / dU, abs(dFdy(projCoords.z)) / dV);
    float depthBias = clamp(slope, 0.0, 0.0005) + 0.00001;

    if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 || projCoords.y < 0.0 || projCoords.y > 1.0)
    {
        return 1.0; 
    }

    float compareDepth = projCoords.z - depthBias;

    float shadowVisibility = 0.0;
    float totalWeight = 0.0;
    const int radius = 2;

    for (int ix = -radius; ix <= radius; ++ix)
    {
        for (int iy = -radius; iy <= radius; ++iy)
        {
            vec2 offset = vec2(float(ix), float(iy)) * texelSize;
            float sampleVis = SampleShadowMapCascade(layer, vec3(projCoords.xy + offset, compareDepth));
            float dist = length(vec2(float(ix), float(iy)));
            float weight = exp(-(dist * dist) / 4.0);

            shadowVisibility += sampleVis * weight;
            totalWeight += weight;
        }
    }

    return shadowVisibility / totalWeight;
}

float CalcShadow(vec3 fragPos, vec3 localNormal)
{
    vec4 fragPosViewSpace = view * vec4(fragPos, 1.0);
    float depthValue = abs(fragPosViewSpace.z);

    int layer = NUM_CASCADES - 1;
    for (int i = 0; i < NUM_CASCADES; ++i)
    {
        if (depthValue < cascadeSplitDepths[i])
        {
            layer = i;
            break;
        }
    }

    vec3 lightDir = normalize(-dirLight.direction);
    float visibility = CalcShadowCascade(layer, fragPos, localNormal, lightDir);

    // Blend near the cascade boundary. A hard switch between differently
    // sized shadow maps is visible as a snap when the camera moves.
    if (layer < NUM_CASCADES - 1)
    {
        float previousSplit = 0.0;
        if (layer > 0)
        {
            previousSplit = cascadeSplitDepths[layer - 1];
        }

        float nextSplit = cascadeSplitDepths[layer];
        float blendStart = mix(previousSplit, nextSplit, 0.85);
        float blend = smoothstep(blendStart, nextSplit, depthValue);

        if (blend > 0.0)
        {
            float nextVisibility = CalcShadowCascade(layer + 1, fragPos, localNormal, lightDir);
            visibility = mix(visibility, nextVisibility, blend);
        }
    }

    return visibility;
}

void main()
{
    float depth = texture(g_Depth, v_TexCoord).r;
    if (depth >= 1.0)
    {
        // Sample the environment directly for background pixels. The cube
        // skybox draw does not reliably cover the full viewport on all camera
        // projections, so use the view ray instead of the G-buffer clear color.
        if (hasEnvironmentMap == 1)
        {
            vec4 viewRay = inverseProjection * vec4(v_TexCoord * 2.0 - 1.0, 1.0, 1.0);
            vec3 worldRay = normalize(mat3(inverseView) * normalize(viewRay.xyz));
            FragColor = vec4(textureLod(environmentMap, worldRay, 0.0).rgb, 1.0);
        }
        else
        {
            FragColor = vec4(texture(g_Color, v_TexCoord).rgb, 1.0);
        }
        return;
    }

    vec3 rawAlbedo   = texture(g_Color, v_TexCoord).rgb;
    vec3 normal      = normalize(texture(g_Normal, v_TexCoord).rgb);
    vec4 material    = texture(g_Material, v_TexCoord);
    float roughness  = material.r;
    float metallic   = material.g;
    float materialAO = material.b;

    float ssaoFactor = texture(g_SSAO, v_TexCoord).r;
    float totalAO    = materialAO * ssaoFactor;

    vec3 fragPos = ReconstructWorldPos(v_TexCoord, depth);
    vec3 viewDir = normalize(camPos - fragPos);

    vec3 clampedAlbedo = min(rawAlbedo, vec3(1.0));
    vec3 F0 = mix(vec3(0.04), clampedAlbedo, metallic);

    float shadowFactor = CalcShadow(fragPos, normal);

    vec3 ambientColor = dirLight.color * (0.04 * EE_PI);
    vec3 result = ComputeAmbient(clampedAlbedo, F0, metallic, totalAO, ambientColor);

    if (hasEnvironmentMap == 1)
    {
        vec3 reflectionDirection = reflect(-viewDir, normal);
        float maxEnvironmentLod = log2(max(float(textureSize(environmentMap, 0).x), 1.0));
        vec3 environmentRadiance = textureLod(
            environmentMap,
            reflectionDirection,
            roughness * maxEnvironmentLod
        ).rgb;
        result += environmentRadiance * FresnelSchlick(max(dot(normal, viewDir), 0.0), F0) * totalAO;
    }

    vec3 dirRadiance = dirLight.color * dirLight.intensity * EE_PI * shadowFactor;
    result += ComputeDirectLight(dirRadiance, normalize(-dirLight.direction), clampedAlbedo, roughness, metallic, normal, viewDir);

    for (int i = 0; i < u_NumPointLights && i < NR_POINT_LIGHTS; i++)
    {
        vec3 lightVec = pointLights[i].position - fragPos;
        float distance = length(lightVec);
        vec3 lightDir = lightVec / max(distance, 0.0001);
        float attenuation = 1.0 / (pointLights[i].constant + pointLights[i].linear * distance + pointLights[i].quadratic * distance * distance);
        vec3 radiance = pointLights[i].color * pointLights[i].intensity * EE_PI * attenuation;

        result += ComputeDirectLight(radiance, lightDir, clampedAlbedo, roughness, metallic, normal, viewDir);
    }

    for (int i = 0; i < u_NumSpotLights && i < NR_SPOT_LIGHTS; i++)
    {
        vec3 lightVec = spotLights[i].position - fragPos;
        float distance = length(lightVec);
        vec3 lightDir = lightVec / max(distance, 0.0001);
        float attenuation = 1.0 / (spotLights[i].constant + spotLights[i].linear * distance + spotLights[i].quadratic * distance * distance);

        float theta = dot(lightDir, normalize(-spotLights[i].direction));
        float coneDelta = max(spotLights[i].innerCutoff - spotLights[i].outerCutoff, 0.0001);
        float spotFactor = clamp((theta - spotLights[i].outerCutoff) / coneDelta, 0.0, 1.0);

        vec3 radiance = spotLights[i].color * spotLights[i].intensity * EE_PI * attenuation * spotFactor;
        result += ComputeDirectLight(radiance, lightDir, clampedAlbedo, roughness, metallic, normal, viewDir);
    }

    if (max(rawAlbedo.r, max(rawAlbedo.g, rawAlbedo.b)) > 1.0)
    {
        result += rawAlbedo;
    }

    FragColor = vec4(result, 1.0);
}
