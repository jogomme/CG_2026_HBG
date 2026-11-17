#pragma once
#include "Framework.h"

namespace lighting {

// 위치를 월드 좌표로도 넘겨서 물체와 광원의 거리를 같은 좌표계에서 계산한다.
inline constexpr const char* vertex = R"glsl(
#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 color;
uniform mat4 model, view, projection;
out vec3 worldPosition, localPosition, vertexColor;
void main()
{
    vec4 world = model * vec4(position, 1.0);
    worldPosition = world.xyz;
    localPosition = position;
    vertexColor = color;
    gl_Position = projection * view * world;
}
)glsl";

inline constexpr const char* fragment = R"glsl(
#version 330 core
in vec3 worldPosition, localPosition, vertexColor;
uniform mat4 model;
uniform vec3 objectColor, lightPosition, lightColor, eyePosition;
uniform int lightEnabled, surface;
out vec4 FragColor;
void main()
{
    vec3 base = objectColor * vertexColor;
    if (surface == 2) { FragColor = vec4(objectColor, 1); return; }
    if (lightEnabled == 0) { FragColor = vec4(base * 0.18, 1); return; }

    // 구는 중심에서 표면으로 나가는 방향, 평평한 면은 화면상 이웃 두 방향의 외적으로 법선을 구한다.
    vec3 normal = surface == 1
        ? normalize(transpose(inverse(mat3(model))) * localPosition)
        : normalize(cross(dFdx(worldPosition), dFdy(worldPosition)));
    vec3 toLight = lightPosition - worldPosition;
    float distanceSquared = dot(toLight, toLight);
    vec3 L = toLight * inversesqrt(max(distanceSquared, 0.0001));
    float diffuse = max(dot(normal, L), 0.0);
    vec3 V = normalize(eyePosition - worldPosition);
    float specular = diffuse > 0.0 ? pow(max(dot(reflect(-L, normal), V), 0.0), 32.0) : 0.0;
    float attenuation = 1.0 / (1.0 + 0.045 * distanceSquared);
    FragColor = vec4(base * 0.18 + attenuation * lightColor * (1.15 * base * diffuse + 0.28 * specular), 1);
}
)glsl";

inline constexpr glm::vec3 colors[] = {{1,1,1}, {1,0.52f,0.30f}, {0.34f,0.62f,1}};

/*
 * [기능] 광원과 카메라의 월드 좌표 및 광원 RGB를 셰이더에 보낸다.
 * [사용 상황] Draw에서 물체를 그리기 전에 호출한다.
 * [매개변수] frame: 현재 화면 정보. position/eye: 월드 위치. color: RGB 0~1. enabled: 점등 상태.
 * [반환값] 없음. [사용 예시] lighting::SetLight(frame, {3,4,5}, {1,1,1}, eye, true);
 * [주의사항] Run에 이 파일의 vertex/fragment 셰이더를 전달한다. 기본 표면은 평면 법선이다.
 * [관련 실습] 26~28번.
 */
inline void SetLight(const framework::Frame& frame, glm::vec3 position, glm::vec3 color,
                     glm::vec3 eye, bool enabled)
{
    auto& shader = frame.shader;
    glUniform3fv(shader.uniformLocation("lightPosition"), 1, &position.x);
    glUniform3fv(shader.uniformLocation("lightColor"), 1, &color.x);
    glUniform3fv(shader.uniformLocation("eyePosition"), 1, &eye.x);
    glUniform1i(shader.uniformLocation("lightEnabled"), enabled);
    glUniform1i(shader.uniformLocation("surface"), 0);
}

/*
 * [기능] 셰이더의 표면 모드를 바꾼다. [사용 상황] 구의 부드러운 조명과 광원 표시.
 * [매개변수] frame: 현재 화면. mode: 0=면 법선, 1=구 법선, 2=조명 영향 없음.
 * [반환값] 없음. [사용 예시] lighting::SetSurface(frame, 1);
 * [주의사항] 이 설정은 다음 그리기에도 남으므로 필요한 곳에서 다시 설정한다.
 * [관련 실습] 26~28번.
 */
inline void SetSurface(const framework::Frame& frame, int mode)
{
    glUniform1i(frame.shader.uniformLocation("surface"), mode);
}
}
