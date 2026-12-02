layout(location = 0) out vec4 FragColor;
layout(location = 1) out vec4 FragNormal;
layout(location = 2) out vec4 FragMaterial;

in vec2 textCord;
in vec3 fragPos;
in mat3 TBN;

uniform vec3 u_Color;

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

void main()
{
    FragColor    = vec4(u_Color, 1.0);
    FragNormal   = vec4(normalize(TBN[2]), 1.0);
    FragMaterial = vec4(0.5, 0.0, 1.0, PackFlatNormal(normalize(TBN[2])));
}
