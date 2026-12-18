layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;

uniform mat4 model;
uniform mat4 viewProj;
uniform vec3 camPos;

uniform float outlineThickness;
uniform float outlineMinThickness;

void main()
{
    vec4 worldPosition = model * vec4(a_Position, 1.0);

    // Inverse transpose keeps the extrusion straight under non-uniform scale.
    mat3 normalMatrix = mat3(transpose(inverse(model)));
    vec3 worldNormal = normalize(normalMatrix * a_Normal);

    // Keep a roughly constant on-screen width.
    float distanceToCamera = length(camPos - worldPosition.xyz);
    float thickness = max(outlineMinThickness, distanceToCamera * outlineThickness);

    worldPosition.xyz += worldNormal * thickness;

    gl_Position = viewProj * worldPosition;
}
