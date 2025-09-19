#version 460

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec2 aTexCoord;
layout(location = 2) in vec3 aNormal;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;
uniform mat4 uLightSpaceMatrix;
uniform mat4 uLightSpaceMatrixSpot;   // AGGIUNGI

out vec2 vTexCoord;
out vec3 vFragPos;
out vec3 vNormal;
out vec4 vFragPosLightSpace;
out vec4 vFragPosSpotLightSpace;      // AGGIUNGI

void main() {
    vec4 worldPos = uModel * vec4(aPosition, 1.0);
    vFragPos = worldPos.xyz;
    vTexCoord = aTexCoord;
    vNormal = normalize(mat3(transpose(inverse(uModel))) * aNormal);
    vFragPosLightSpace = uLightSpaceMatrix * worldPos;
    vFragPosSpotLightSpace = uLightSpaceMatrixSpot * worldPos;   // AGGIUNGI

    gl_Position = uProj * uView * worldPos;
}
