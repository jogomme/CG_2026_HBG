#include "Common/Lighting.h"

using framework::Frame;
practice::Mesh pyramid;
bool showPyramid = false;
bool lightOn = true;
bool spinning = false;
float objectAngle = 0.0f;
float lightAngle = 0.0f;
float radius = 2.6f;

bool Init(const Frame&)
{
    const glm::vec3 points[] = {{-0.7f,-0.62f,-0.7f},{0.7f,-0.62f,-0.7f},
        {0.7f,-0.62f,0.7f},{-0.7f,-0.62f,0.7f},{0,0.85f,0}};
    const int indices[] = {0,1,4, 1,2,4, 2,3,4, 3,0,4, 0,2,1, 0,3,2};
    std::vector<float> vertices;
    for (int index : indices) practice::MakeVertices(vertices, points[index]);
    practice::MakeMesh(pyramid, vertices);
    return true;
}

void Shutdown(const Frame&)
{
    glDeleteBuffers(1, &pyramid.VBO);
    glDeleteVertexArrays(1, &pyramid.VAO);
}

void Update(const Frame& frame, float dt)
{
    const auto& in = frame.input;
    if (framework::Pressed(in, GLFW_KEY_N)) showPyramid = !showPyramid;
    if (framework::Pressed(in, GLFW_KEY_M)) lightOn = !lightOn;
    if (framework::Pressed(in, GLFW_KEY_Y)) spinning = !spinning;
    float sign = framework::Held(in, GLFW_KEY_LEFT_SHIFT) || framework::Held(in, GLFW_KEY_RIGHT_SHIFT) ? -1.0f : 1.0f;
    if (spinning) objectAngle = std::fmod(objectAngle + 80.0f * dt, 360.0f);
    if (framework::Held(in, GLFW_KEY_R)) lightAngle = std::fmod(lightAngle + sign * 85.0f * dt, 360.0f);
    if (framework::Held(in, GLFW_KEY_Z)) radius = std::clamp(radius - sign * 1.8f * dt, 1.1f, 4.0f);
}

glm::vec3 LightPosition()
{
    float a = glm::radians(lightAngle);
    return {radius * std::sin(a), 0.42f, radius * std::cos(a)};
}

void Draw(const Frame& frame)
{
    const float black[] = {0,0,0,1};
    glClearBufferfv(GL_COLOR, 0, black);
    const glm::vec3 eye(3.4f, 3.0f, 7.6f);
    framework::SetCamera(frame, eye);
    glm::vec3 light = LightPosition();
    lighting::SetLight(frame, light, lighting::colors[0], eye, lightOn);
    auto model = glm::rotate(glm::mat4(1), glm::radians(objectAngle), glm::vec3(0,1,0));
    if (!showPyramid) model = glm::scale(model, glm::vec3(1.3f));
    framework::DrawMesh(frame, showPyramid ? pyramid : practice::cube, model, {0.14f,0.88f,0.17f});

    // 원과 광원이 같은 높이와 반지름을 사용하므로 z/Z를 눌러도 표시가 일치한다.
    lighting::SetSurface(frame, 2);
    framework::DrawMesh(frame, practice::circle,
        practice::MakeModelMatrix({0,light.y,0}, glm::vec3(radius)), {0.17f,0.25f,0.19f});
    framework::DrawBox(frame, light, glm::vec3(0.25f), lightOn ? glm::vec3(0.94f) : glm::vec3(0.40f));
}

int main()
{
    return framework::Run("실습 26 - 점광원과 도형", {Init, Update, Draw, Shutdown, lighting::vertex, lighting::fragment});
}
