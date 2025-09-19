#version 460

in vec2 vTexCoord;
in vec3 vFragPos;
in vec3 vNormal;
in vec4 vFragPosLightSpace;
in vec4 vFragPosSpotLightSpace;

// === Uniform principali ===
uniform sampler2D uShadowMap;          // Shadow map SOLE
uniform mat4 uLightSpaceMatrix;

uniform sampler2D uTex;
uniform vec3 uColor;
uniform int uShading;

// --- SOLE ---
uniform vec3 uSunColor;
uniform vec3 uLDir;

// --- Lampioni (MULTI-LIGHT) ---
uniform int uNumLamps;
uniform vec3 uLampPositions[32];
uniform float uLampRadius;
uniform vec3 uLampColor;

// --- Fari Auto (spotlight) ---
uniform int uNumCarSpots;
uniform vec3 uCarSpotPositions[32];
uniform vec3 uCarSpotDirections[16];
uniform float uCarSpotCutoff;
uniform vec3 uCarSpotColor;
uniform float uCarSpotRadius;

// === SHADOW MAP LAMPIONE ===
uniform mat4 uLightSpaceMatrixLamp;
uniform sampler2D uLampShadowMap; // shadow map generata dal lampione
uniform int uEnableLampShadowMap; 

// === SHADOW MAP SPOTLIGHT (faro auto) ===
uniform mat4 uLightSpaceMatrixSpot;
uniform sampler2D uSpotShadowMap;

// === SHADOW MAP SPOTLIGHT SINGOLA ===
float calculate_shadow_spot(vec4 fragPosLS, vec3 lightDir, vec3 normal, sampler2D shadowMap) {
    vec3 projCoords = fragPosLS.xyz / fragPosLS.w;
    projCoords = projCoords * 0.5 + 0.5;
    if (projCoords.z > 1.0 || projCoords.z < 0.0 ||
        projCoords.x < 0.0 || projCoords.x > 1.0 ||
        projCoords.y < 0.0 || projCoords.y > 1.0)
        return 0.0;

    float currentDepth = projCoords.z;
    float bias = max(0.002 * (1.0 - dot(normal, lightDir)), 0.0005);
    float shadow = 0.0;
    vec2 texelSize = 1.0 / textureSize(shadowMap, 0);
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            vec2 offset = vec2(x, y) * texelSize;
            float closestDepth = texture(shadowMap, projCoords.xy + offset).r;
            shadow += (closestDepth + bias < currentDepth) ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

// === SHADOW MAP LAMPIONE (identica a spot) ===
float calculate_shadow_lamp(vec4 fragPosLS, vec3 lightDir, vec3 normal, sampler2D shadowMap) {
    vec3 projCoords = fragPosLS.xyz / fragPosLS.w;
    projCoords = projCoords * 0.5 + 0.5;
    if (projCoords.z > 1.0 || projCoords.z < 0.0 ||
        projCoords.x < 0.0 || projCoords.x > 1.0 ||
        projCoords.y < 0.0 || projCoords.y > 1.0)
        return 0.0;

    float currentDepth = projCoords.z;
    float bias = max(0.002 * (1.0 - dot(normal, lightDir)), 0.0005);
    float shadow = 0.0;
    vec2 texelSize = 1.0 / textureSize(shadowMap, 0);
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            vec2 offset = vec2(x, y) * texelSize;
            float closestDepth = texture(shadowMap, projCoords.xy + offset).r;
            shadow += (closestDepth + bias < currentDepth) ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

// === SHADOW MAP SOLE (standard) ===
float calculate_shadow(vec4 fragPosLightSpace, vec3 lightDir, vec3 normal) {
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    projCoords = projCoords * 0.5 + 0.5;
    if (projCoords.z > 1.0 || projCoords.z < 0.0)
        return 0.0;

    float currentDepth = projCoords.z;
    float bias = max(0.005 * (1.0 - dot(normal, lightDir)), 0.00005);
    float shadow = 0.0;
    vec2 texelSize = 1.0 / textureSize(uShadowMap, 0);
    for (int x = -2; x <= 2; ++x) {
        for (int y = -2; y <= 2; ++y) {
            vec2 offset = vec2(x, y) * texelSize;
            float closestDepth = texture(uShadowMap, projCoords.xy + offset).r;
            shadow += (closestDepth + bias < currentDepth) ? 1.0 : 0.0;
        }
    }
    return shadow / 25.0;
}

out vec4 fragColor;

void main() {
    // Normale interpolata o flat
    vec3 normal = (uShading == 0)
        ? normalize(cross(dFdx(vFragPos), dFdy(vFragPos)))
        : normalize(vNormal);

    // Texture o colore uniforme
    vec3 texColor = (uColor.x < 0.0) ? texture(uTex, vTexCoord).rgb : uColor;

    // === LAMPIONI (MULTI-LAMP) — per-lamp shadow solo per il lampione 0 ===
    float lightingLamp = 0.0;
    bool insideLamp = false;

    for (int i = 0; i < uNumLamps; ++i) {
        vec3 L = uLampPositions[i] - vFragPos;
        float dist = length(L);
        if (dist < uLampRadius) {
            insideLamp = true;
            float att = 1.0 - dist / uLampRadius;
            float ndotl = max(dot(normal, normalize(L)), 0.0);
            float contrib = att * ndotl;

            // Shadow solo sul contributo del lampione 0 (quando abilitata)
            if (i == 0 && uEnableLampShadowMap == 1) {
                float sh = calculate_shadow_lamp(
                    uLightSpaceMatrixLamp * vec4(vFragPos, 1.0),
                    normalize(L), normal, uLampShadowMap);
                contrib *= (1.0 - sh);
            }
            lightingLamp += contrib;
        }
    }
    vec3 lampLight = clamp(lightingLamp, 0.0, 1.0) * uLampColor;

    // === SOLE === (dopo: così possiamo annullare l’ombra se insideLamp==true)
    vec3 lightDir = normalize(uLDir);
    float shadowSun = calculate_shadow(vFragPosLightSpace, lightDir, normal);
    if (insideLamp) shadowSun = 0.0; // riempi l’ombra del sole se c’è luce da un lampione
    float diffSun = max(dot(normal, lightDir), 0.0);
    vec3 sunLight = (1.0 - shadowSun) * diffSun * uSunColor;

    // === FARI AUTO (ombra SOLO per il PRIMO FARO SINISTRO della PRIMA AUTO)
    vec3 lightingSpot = vec3(0.0);
    for (int i = 0; i < uNumCarSpots; ++i) {
        for (int k = 0; k < 2; ++k) { // k=0: left, k=1: right
            vec3 spotPos = uCarSpotPositions[2 * i + k];
            vec3 spotDir = normalize(uCarSpotDirections[i]);
            vec3 delta = vFragPos - spotPos;
            float dist = length(delta);
            if (dist <= uCarSpotRadius) {
                vec3 fragToL = normalize(delta);
                float angle = dot(-fragToL, spotDir);
                if (angle > uCarSpotCutoff) {
                    float intensity = (angle - uCarSpotCutoff) / (1.0 - uCarSpotCutoff);
                    float attenuation = 1.0 - (dist / uCarSpotRadius);
                    float ndotl = max(dot(normal, -fragToL), 0.0);

                    float shadowSpot = 0.0;
                    if (i == 0 && k == 0) {
                        shadowSpot = calculate_shadow_spot(
                            vFragPosSpotLightSpace, -fragToL, normal, uSpotShadowMap);
                    }
                    lightingSpot += (1.0 - shadowSpot) * intensity * attenuation * ndotl * uCarSpotColor;
                }
            }
        }
    }

    // === Composizione finale ===
    vec3 totalLight = clamp(sunLight + lampLight + lightingSpot, 0.0, 1.0);
    vec3 finalColor = totalLight * texColor;
    fragColor = vec4(finalColor, 1.0);
}


