#include "Common/Lighting.h"

using framework::Frame;
int colorIndex = 0;
float lightAngle = 0.0f;

void Update(const Frame& frame, float dt)
{
    const auto& in = frame.input;
    if (framework::Pressed(in, GLFW_KEY_C)) colorIndex = (colorIndex + 1) % 3;
    float sign = framework::Held(in, GLFW_KEY_LEFT_SHIFT) || framework::Held(in, GLFW_KEY_RIGHT_SHIFT) ? -1.0f : 1.0f;
    if (framework::Held(in, GLFW_KEY_R)) lightAngle = std::fmod(lightAngle + sign * 85.0f * dt, 360.0f);
}

void Draw(const Frame& frame)
{
    const float black[] = {0,0,0,1};
    glClearBufferfv(GL_COLOR, 0, black);
    const glm::vec3 eye(0, 0.9f, 8.6f);
    framework::SetCamera(frame, eye);
    float a = glm::radians(lightAngle);
    glm::vec3 light(3.2f * std::sin(a), 1.35f, 3.2f * std::cos(a));
    lighting::SetLight(frame, light, lighting::colors[colorIndex], eye, true);
    lighting::SetSurface(frame, 1);
    framework::DrawSphere(frame, {0,0,0}, 0.68f, {0.24f,0.88f,0.28f});
    framework::DrawSphere(frame, {-1.75f,0,-0.15f}, 0.48f, {0.16f,0.31f,0.97f});
    framework::DrawSphere(frame, {2.0f,0,-0.25f}, 0.89f, {0.96f,0.24f,0.19f});
    lighting::SetSurface(frame, 2);
    framework::DrawBox(frame, light, glm::vec3(0.18f), lighting::colors[colorIndex]);
}

int main()
{
    return framework::Run("실습 27 - 세 구의 조명", {nullptr, Update, Draw, nullptr, lighting::vertex, lighting::fragment});
}
