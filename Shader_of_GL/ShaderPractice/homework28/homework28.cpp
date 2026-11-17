#include "Common/Lighting.h"
#include "../homework19/TankScene.h"

using framework::Frame;
glm::vec3 eye(4.6f, 4.5f, 8.0f);
int colorIndex = 0;
int lightDirection = 0;
int cameraDirection = 0;
float lightAngle = 43.0f;
bool lightOn = true;

// 같은 방향 명령은 정지하고, 반대 방향 명령은 바로 방향을 바꾼다.
void ToggleOrbit(int& current, int requested)
{
    current = current == requested ? 0 : requested;
}

void Update(const Frame& frame, float dt)
{
    const auto& in = frame.input;
    if (framework::Pressed(in, GLFW_KEY_M)) lightOn = !lightOn;
    if (framework::Pressed(in, GLFW_KEY_C)) colorIndex = (colorIndex + 1) % 3;
    int sign = framework::Held(in, GLFW_KEY_LEFT_SHIFT) || framework::Held(in, GLFW_KEY_RIGHT_SHIFT) ? -1 : 1;
    if (framework::Pressed(in, GLFW_KEY_Y)) ToggleOrbit(lightDirection, sign);
    if (framework::Pressed(in, GLFW_KEY_R)) ToggleOrbit(cameraDirection, sign);
    lightAngle = std::fmod(lightAngle + lightDirection * 75.0f * dt, 360.0f);

    // 카메라는 WASD, 탱크는 방향키. 같은 y축을 쓰지만 서로 다른 상태를 갱신한다.
    if (framework::Held(in, GLFW_KEY_A)) eye.x -= 3.0f * dt;
    if (framework::Held(in, GLFW_KEY_D)) eye.x += 3.0f * dt;
    if (framework::Held(in, GLFW_KEY_W)) eye.z -= 3.0f * dt;
    if (framework::Held(in, GLFW_KEY_S)) eye.z += 3.0f * dt;
    eye.x = std::clamp(eye.x, -18.0f, 18.0f);
    eye.z = std::clamp(eye.z, -18.0f, 18.0f);
    auto orbit = glm::rotate(glm::mat4(1), glm::radians(cameraDirection * 55.0f * dt), glm::vec3(0,1,0));
    glm::vec3 next = glm::vec3(orbit * glm::vec4(eye, 1.0f));
    eye = next;

    for (int key : {GLFW_KEY_LEFT, GLFW_KEY_RIGHT, GLFW_KEY_UP, GLFW_KEY_DOWN})
        tank::keyDown[key] = framework::Held(in, key);
    for (int key : {GLFW_KEY_T, GLFW_KEY_L, GLFW_KEY_G, GLFW_KEY_P})
        if (framework::Pressed(in, key)) tank::KeyCallback(frame.window, key, 0, GLFW_PRESS, 0);
    tank::UpdateScene(dt);
}

void Draw(const Frame& frame)
{
    glm::vec3 target(0,0.45f,0);
    glm::vec3 horizontal(eye.x,0,eye.z);
    const glm::vec3 up = glm::dot(horizontal,horizontal) < 0.01f ? glm::vec3(0,0,-1) : glm::vec3(0,1,0);
    framework::SetCamera(frame, eye, target, true, 4.0f, up);
    float a = glm::radians(lightAngle);
    glm::vec3 light(3.5f * std::sin(a), 2.8f, 3.5f * std::cos(a));
    lighting::SetLight(frame, light, lighting::colors[colorIndex], eye, lightOn);
    tank::DrawWorld(frame.shader);
    lighting::SetSurface(frame, 2);
    framework::DrawBox(frame, light, glm::vec3(0.23f),
        lightOn ? glm::vec3(1,0.4f,0.24f) * lighting::colors[colorIndex] : glm::vec3(0.38f));
}

int main()
{
    return framework::Run("실습 28 - 탱크와 조명", {nullptr, Update, Draw, nullptr, lighting::vertex, lighting::fragment});
}
