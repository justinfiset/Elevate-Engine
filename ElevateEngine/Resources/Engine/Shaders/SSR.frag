in vec2 v_TexCoord;
out vec4 FragColor;

uniform sampler2D sceneTexture;
uniform sampler2D gDepth;
uniform sampler2D gMaterial;
uniform sampler2D gAlbedo;

uniform mat4 projection;
uniform mat4 inverseProjection;
uniform mat4 view;
uniform vec2 sceneTexelSize;
uniform float maxRayDistance;
uniform float rayThickness;

#ifndef SSR_MAX_STEPS
#define SSR_MAX_STEPS 32
#endif

const int SSR_BINARY_STEPS = 7;
const float SSR_MIN_RAY_DISTANCE = 0.12;

vec3 UnpackFlatNormal(float packedValue)
{
    float ex = mod(packedValue, 32.0);
    float ey = floor(packedValue / 32.0);
    vec2 n = vec2(ex, ey) / 31.0 * 2.0 - 1.0;
    vec3 result = vec3(n.x, n.y, 1.0 - abs(n.x) - abs(n.y));
    float t = clamp(-result.z, 0.0, 1.0);
    result.x += t * (result.x >= 0.0 ? -1.0 : 1.0);
    result.y += t * (result.y >= 0.0 ? -1.0 : 1.0);
    return normalize(result);
}

vec4 FetchMaterial(vec2 uv)
{
    ivec2 size = textureSize(gMaterial, 0);
    ivec2 pixel = clamp(ivec2(uv * vec2(size)), ivec2(0), size - 1);
    return texelFetch(gMaterial, pixel, 0);
}

float FetchDepth(vec2 uv, out vec2 pixelUV)
{
    ivec2 size = textureSize(gDepth, 0);
    ivec2 pixel = clamp(ivec2(uv * vec2(size)), ivec2(0), size - 1);
    pixelUV = (vec2(pixel) + 0.5) / vec2(size);
    return texelFetch(gDepth, pixel, 0).r;
}

vec3 ReconstructViewPosition(vec2 uv, float depth)
{
    vec4 clipPosition = vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    vec4 viewPosition = inverseProjection * clipPosition;
    return viewPosition.xyz / max(abs(viewPosition.w), 0.000001) * sign(viewPosition.w);
}

bool ProjectViewPosition(vec3 position, out vec2 uv)
{
    vec4 clipPosition = projection * vec4(position, 1.0);
    if (clipPosition.w <= 0.0001)
    {
        uv = vec2(-1.0);
        return false;
    }

    vec3 ndc = clipPosition.xyz / clipPosition.w;
    uv = ndc.xy * 0.5 + 0.5;
    return ndc.z >= -1.0 && ndc.z <= 1.0 &&
        uv.x > 0.001 && uv.y > 0.001 && uv.x < 0.999 && uv.y < 0.999;
}

vec3 SampleScene(vec2 uv, float roughness)
{
    float spread = roughness * 2.5;
    vec2 offsetX = vec2(sceneTexelSize.x * spread, 0.0);
    vec2 offsetY = vec2(0.0, sceneTexelSize.y * spread);
    return texture(sceneTexture, uv).rgb * 0.4 +
        (texture(sceneTexture, uv + offsetX).rgb + texture(sceneTexture, uv - offsetX).rgb +
         texture(sceneTexture, uv + offsetY).rgb + texture(sceneTexture, uv - offsetY).rgb) * 0.15;
}

float RelativeDepthDiscontinuity(vec2 uv, float centerViewDepth)
{
    if (uv.x <= 0.0 || uv.y <= 0.0 || uv.x >= 1.0 || uv.y >= 1.0)
        return 1.0;

    vec2 neighborDepthUV;
    float neighborDepth = FetchDepth(uv, neighborDepthUV);
    if (neighborDepth >= 0.999999)
        return 1.0;

    float neighborViewDepth = -ReconstructViewPosition(neighborDepthUV, neighborDepth).z;
    return abs(neighborViewDepth - centerViewDepth) / max(centerViewDepth, 0.1);
}

float ReflectionEdgeConfidence(vec2 hitUV, float centerViewDepth)
{
    float discontinuity = max(
        max(RelativeDepthDiscontinuity(hitUV + vec2(sceneTexelSize.x, 0.0), centerViewDepth),
            RelativeDepthDiscontinuity(hitUV - vec2(sceneTexelSize.x, 0.0), centerViewDepth)),
        max(RelativeDepthDiscontinuity(hitUV + vec2(0.0, sceneTexelSize.y), centerViewDepth),
            RelativeDepthDiscontinuity(hitUV - vec2(0.0, sceneTexelSize.y), centerViewDepth))
    );
    return 1.0 - smoothstep(0.02, 0.16, discontinuity);
}

void main()
{
    vec2 uv = v_TexCoord;
    vec3 litColor = texture(sceneTexture, uv).rgb;
    vec2 depthUV;
    float depth = FetchDepth(uv, depthUV);
    vec4 material = FetchMaterial(uv);
    vec3 albedo = texture(gAlbedo, uv).rgb;
    float roughness = clamp(material.r, 0.0, 1.0);

    if (depth >= 0.999999 || roughness >= 0.92)
    {
        FragColor = vec4(litColor, 1.0);
        return;
    }

    // Use the unperturbed surface normal. High-frequency grid bevel normals
    // make screen-space rays jump from line to line and produce streaks.
    vec3 worldNormal = UnpackFlatNormal(material.a);
    vec3 normalView = normalize(mat3(view) * worldNormal);
    vec3 viewPosition = ReconstructViewPosition(depthUV, depth);
    vec3 viewDirection = normalize(-viewPosition);
    vec3 rayDirection = normalize(reflect(-viewDirection, normalView));
    vec3 rayOrigin = viewPosition + normalView * 0.035;
    float stepLength = maxRayDistance / float(SSR_MAX_STEPS);
    float rayDistance = SSR_MIN_RAY_DISTANCE - stepLength;
    float previousDepthDelta = 0.0;
    float previousRayDistance = SSR_MIN_RAY_DISTANCE;
    bool previousSampleValid = false;
    vec2 hitUV = vec2(0.0);
    float hitLinearDepth = 0.0;
    bool hit = false;

    for (int i = 0; i < SSR_MAX_STEPS; ++i)
    {
        rayDistance += stepLength;
        vec3 rayPosition = rayOrigin + rayDirection * rayDistance;
        if (rayPosition.z >= -0.01)
            break;

        vec2 sampleUV;
        if (!ProjectViewPosition(rayPosition, sampleUV))
            break;

        vec2 sceneDepthUV;
        float sceneDepth = FetchDepth(sampleUV, sceneDepthUV);
        if (sceneDepth >= 0.999999)
        {
            previousSampleValid = false;
            continue;
        }

        vec3 scenePosition = ReconstructViewPosition(sceneDepthUV, sceneDepth);
        float rayZ = -rayPosition.z;
        float sceneZ = -scenePosition.z;
        float depthDelta = rayZ - sceneZ;

        bool crossedSurface = previousSampleValid &&
            previousDepthDelta < 0.0 && depthDelta >= 0.0;
        bool nearSurface = depthDelta >= 0.0 &&
            depthDelta <= rayThickness + rayDistance * 0.003;

        if (crossedSurface || nearSurface)
        {
            float low = crossedSurface
                ? previousRayDistance
                : max(rayDistance - stepLength, SSR_MIN_RAY_DISTANCE);
            float high = rayDistance;
            for (int j = 0; j < SSR_BINARY_STEPS; ++j)
            {
                float middle = (low + high) * 0.5;
                vec3 middlePosition = rayOrigin + rayDirection * middle;
                vec2 middleUV;
                if (!ProjectViewPosition(middlePosition, middleUV))
                {
                    high = middle;
                    continue;
                }

                vec2 middleDepthUV;
                float middleDepth = FetchDepth(middleUV, middleDepthUV);
                if (middleDepth >= 0.999999)
                {
                    low = middle;
                    continue;
                }

                float surfaceZ = -ReconstructViewPosition(middleDepthUV, middleDepth).z;
                if (-middlePosition.z >= surfaceZ)
                    high = middle;
                else
                    low = middle;
            }

            vec3 refinedPosition = rayOrigin + rayDirection * high;
            vec2 refinedUV;
            if (ProjectViewPosition(refinedPosition, refinedUV))
            {
                vec2 refinedDepthUV;
                float refinedDepth = FetchDepth(refinedUV, refinedDepthUV);
                if (refinedDepth < 0.999999)
                {
                    float refinedSceneZ = -ReconstructViewPosition(refinedDepthUV, refinedDepth).z;
                    vec4 hitMaterial = FetchMaterial(refinedDepthUV);
                    vec3 hitNormalWorld = UnpackFlatNormal(hitMaterial.a);
                    vec3 hitNormalView = normalize(mat3(view) * hitNormalWorld);
                    float depthError = abs(-refinedPosition.z - refinedSceneZ);
                    // A valid surface must face back toward the ray origin. This
                    // rejects backside/self hits that create bright streaks.
                    hit = depthError <= rayThickness + rayDistance * 0.006 &&
                        dot(hitNormalView, rayDirection) < -0.05;
                    hitUV = refinedDepthUV;
                    hitLinearDepth = refinedSceneZ;
                }
            }
            break;
        }

        previousDepthDelta = depthDelta;
        previousRayDistance = rayDistance;
        previousSampleValid = true;
    }

    if (!hit)
    {
        FragColor = vec4(litColor, 1.0);
        return;
    }

    float noV = max(dot(normalView, viewDirection), 0.0);
    float metallic = clamp(material.g, 0.0, 1.0);
    vec3 f0 = mix(vec3(0.04), albedo, metallic);
    vec3 fresnel = f0 + (1.0 - f0) * pow(1.0 - noV, 5.0);
    float edgeDistance = min(min(hitUV.x, 1.0 - hitUV.x), min(hitUV.y, 1.0 - hitUV.y));
    float edgeFade = smoothstep(0.0, 0.08, edgeDistance);
    float distanceFade = 1.0 - smoothstep(maxRayDistance * 0.55, maxRayDistance, rayDistance);
    float roughnessFade = 1.0 - smoothstep(0.15, 0.45, roughness);
    float silhouetteFade = ReflectionEdgeConfidence(hitUV, hitLinearDepth);
    float confidence = edgeFade * distanceFade * roughnessFade * silhouetteFade;

    vec3 reflectedColor = SampleScene(hitUV, roughness);
    FragColor = vec4(litColor + reflectedColor * fresnel * confidence, 1.0);
}
