layout(location = 0) out vec4 o_Occlusion;

uniform sampler2D gDepth;
uniform sampler2D gNormal;
uniform sampler2D gMaterial;

uniform sampler2D noiseTexture;
uniform vec2 noiseScale;

uniform mat4 inverseProjection;
uniform mat4 projection;
uniform mat4 view;

in vec2 v_TexCoord;

const float RADIUS = 0.5;
const float BIAS = 0.025;
#ifndef KERNEL_SIZE
const int KERNEL_SIZE = 64;
#endif
uniform vec3 samples[KERNEL_SIZE];

vec3 ReconstructViewPosition(vec2 uv, float depth)
{
    vec4 clipPos = vec4(
        uv * 2.0 - 1.0,
        depth * 2.0 - 1.0,
        1.0
    );

    vec4 viewPos = inverseProjection * clipPos;
    return viewPos.xyz / viewPos.w;
}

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

void main()
{
    float depth = texture(gDepth, v_TexCoord).r;
    
    if (depth >= 1.0) {
        o_Occlusion = vec4(1.0);
        return;
    }

    vec3 fragPos = ReconstructViewPosition(v_TexCoord, depth);

    vec3 worldNormal = UnpackFlatNormal(texture(gMaterial, v_TexCoord).a);
    vec3 normal = normalize(mat3(view) * worldNormal);

    vec3 randomVec = texture(noiseTexture, v_TexCoord * noiseScale).xyz;
    randomVec = normalize(randomVec * 2.0 - 1.0);

    vec3 tangent = normalize(randomVec - normal * dot(randomVec, normal));
    vec3 bitangent = cross(normal, tangent);
    mat3 TBN = mat3(tangent, bitangent, normal);
    
    float occlusion = 0.0;
    for (int i = 0; i < KERNEL_SIZE; i++)
    {
        vec3 sampleVec = TBN * samples[i];
        vec3 samplePos = fragPos + sampleVec * RADIUS;

        vec4 offset = projection * vec4(samplePos, 1.0);
        offset.xyz /= offset.w;
        vec2 sampleUV = offset.xy * 0.5 + 0.5;

        if (sampleUV.x < 0.0 || sampleUV.x > 1.0 || sampleUV.y < 0.0 || sampleUV.y > 1.0)
        {
            continue;
        }

        float sampleDepth = texture(gDepth, sampleUV).r;
        vec3 sampledPos = ReconstructViewPosition(sampleUV, sampleDepth);

        float dist = abs(fragPos.z - sampledPos.z);
        float rangeCheck = smoothstep(0.0, 1.0, RADIUS / dist);

        if (sampledPos.z >= samplePos.z + BIAS)
        {
            occlusion += rangeCheck;
        }
    }

    occlusion = 1.0 - (occlusion / float(KERNEL_SIZE));
    o_Occlusion = vec4(vec3(occlusion), 1.0);
}