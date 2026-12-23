layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
layout(location = 2) in vec2 a_TexCord;
layout(location = 3) in vec3 a_Tangent;
layout(location = 4) in vec3 a_Bitangent;

uniform mat4 model;
uniform mat4 viewProj;

out vec2 textCord;
out vec3 fragPos;
out mat3 TBN;
out vec3 gridPos;
out vec3 gridNormal;

void main()
{
    vec4 worldPosition = model * vec4(a_Position, 1.0);
    fragPos = vec3(worldPosition);

    vec3 objectScale = vec3(length(model[0].xyz), length(model[1].xyz), length(model[2].xyz));
    gridPos = a_Position * objectScale;
    gridNormal = a_Normal;

    mat3 normalMatrix = mat3(transpose(inverse(model)));
    textCord = a_TexCord;

    vec3 N = normalize(normalMatrix * a_Normal);
    vec3 localN = normalize(a_Normal);
    vec3 absLocalN = abs(localN);

    vec3 localT = vec3(1.0, 0.0, 0.0);
    vec3 localB = vec3(0.0, 0.0, 1.0);

    if (absLocalN.x >= absLocalN.y && absLocalN.x >= absLocalN.z)
    {
        localT = vec3(0.0, 0.0, 1.0);
        localB = vec3(0.0, 1.0, 0.0);
    }
    else if (absLocalN.z >= absLocalN.y && absLocalN.z >= absLocalN.x)
    {
        localT = vec3(1.0, 0.0, 0.0);
        localB = vec3(0.0, 1.0, 0.0);
    }

    vec3 T;
    vec3 B;

    if (length(a_Tangent) > 0.0001)
    {
        T = normalize(normalMatrix * a_Tangent);
    }
    else
    {
        T = normalize(normalMatrix * localT);
    }

    if (length(a_Bitangent) > 0.0001)
    {
        B = normalize(normalMatrix * a_Bitangent);
    }
    else
    {
        B = normalize(normalMatrix * localB);
    }

    TBN = mat3(T, B, N);

    gl_Position = viewProj * worldPosition;
}
