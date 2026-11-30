#include "Common/Lighting.h"
#include <random>

using framework::Frame;

struct Planet { float orbit, height, size, degreesPerSecond, startAngle; glm::vec3 color; };
const Planet planets[] = {
    {1.32f,1.24f,0.17f,107,105,{0.63f,0.28f,0.24f}},
    {1.93f,1.52f,0.26f, 70,152,{0.99f,0.66f,0.22f}},
    {2.57f,1.84f,0.36f, 46, 21,{0.18f,0.49f,1.0f}}
};
struct Flake { glm::vec3 position; float speed, size; };
std::array<Flake, 220> flakes{};
std::mt19937 randomEngine(std::random_device{}());
practice::Mesh pyramid;
const glm::vec3 eye{4.9f,4.0f,8.0f};
float sceneTime = 0, lightAngle = 63.0f, lightRadius = 3.3f, intensity = 1.0f;
bool snowing = false, snowStarted = false, orbitLight = false;

float Random(float low, float high)
{
    return std::uniform_real_distribution<float>(low,high)(randomEngine);
}

void PlaceFlake(Flake& flake, float y)
{
    flake = {{Random(-4.25f,4.25f),y,Random(-4.25f,4.25f)}, Random(0.48f,1.85f), Random(0.024f,0.061f)};
}

bool Init(const Frame&)
{
    glClearColor(0.025f,0.034f,0.061f,1);
    const glm::vec3 base[] = {{-0.83f,0,0.83f},{0.83f,0,0.83f},{0.83f,0,-0.83f},{-0.83f,0,-0.83f}};
    std::vector<float> vertices;
    for (size_t i = 0; i < std::size(base); ++i)
    {
        practice::MakeVertices(vertices,base[i]);
        practice::MakeVertices(vertices,base[(i+1)%std::size(base)]);
        practice::MakeVertices(vertices,{0,1.57f,0});
    }
    // 밑면은 두 삼각형이다. 바닥에 닿는 면도 메시의 일부로 넣는다.
    for (int i : {0,2,1,0,3,2}) practice::MakeVertices(vertices,base[i]);
    practice::MakeMesh(pyramid,vertices);
    for (Flake& flake : flakes) PlaceFlake(flake,Random(0.08f,5.6f));
    return true;
}

void Update(const Frame& frame, float dt)
{
    const auto& input = frame.input;
    if (framework::Pressed(input,GLFW_KEY_S)) { snowing = !snowing; snowStarted = true; }
    if (framework::Pressed(input,GLFW_KEY_R)) orbitLight = !orbitLight;
    int move = int(framework::Held(input,GLFW_KEY_F)) - int(framework::Held(input,GLFW_KEY_N));
    bool brighter = framework::Held(input,GLFW_KEY_EQUAL) || framework::Held(input,GLFW_KEY_KP_ADD);
    bool dimmer = framework::Held(input,GLFW_KEY_MINUS) || framework::Held(input,GLFW_KEY_KP_SUBTRACT);
    lightRadius = std::clamp(lightRadius + 2.35f*move*dt,0.0f,5.8f);
    intensity = std::clamp(intensity + 1.45f*(int(brighter)-int(dimmer))*dt,0.0f,3.0f);
    if (orbitLight) lightAngle = std::fmod(lightAngle+62.0f*dt,360.0f);
    sceneTime = std::fmod(sceneTime+dt,360.0f); // 시간 360초에서 각 궤도의 각도도 한 바퀴 단위로 돌아온다.

    // S를 다시 누르면 눈 위치를 그대로 둔다. 켜면 각 눈송이가 자기 속도로 다시 떨어진다.
    if (snowing)
        for (Flake& flake : flakes)
        {
            flake.position.y -= flake.speed * dt;
            if (flake.position.y <= flake.size/2) PlaceFlake(flake,5.6f + Random(0,0.8f));
        }
}

void Draw(const Frame& frame)
{
    framework::SetCamera(frame,eye,{0,1.25f,0});
    float a = glm::radians(lightAngle);
    glm::vec3 light(lightRadius*std::sin(a),3.0f + 0.34f*lightRadius,lightRadius*std::cos(a));
    // 밝기 배수를 광원 색에 곱한다. 0이면 셰이더의 기본 주변광만 남는다.
    lighting::SetLight(frame,light,glm::vec3(intensity),eye,true);
    framework::DrawMesh(frame,practice::plane,practice::MakeModelMatrix({0,-0.011f,0},{8.8f,1,8.8f}),{0.28f,0.34f,0.42f});
    framework::DrawMesh(frame,pyramid,glm::mat4(1),{0.12f,0.77f,0.84f});
    for (const Planet& planet : planets)
    {
        lighting::SetSurface(frame,2);
        framework::DrawMesh(frame,practice::circle,
            practice::MakeModelMatrix({0,planet.height,0},{planet.orbit,1,planet.orbit}),planet.color*0.25f);
        float angle = glm::radians(planet.startAngle + planet.degreesPerSecond*sceneTime);
        lighting::SetSurface(frame,1);
        framework::DrawSphere(frame,{planet.orbit*std::sin(angle),planet.height,planet.orbit*std::cos(angle)},planet.size,planet.color);
    }
    lighting::SetSurface(frame,2);
    framework::DrawBox(frame,light,glm::vec3(0.23f),glm::mix(glm::vec3(0.25f),glm::vec3(1,0.90f,0.69f),std::min(1.0f,intensity)));
    if (snowStarted)
        for (const Flake& flake : flakes)
            framework::DrawBox(frame,flake.position,glm::vec3(flake.size),{0.90f,0.95f,1.0f});
}

void Shutdown(const Frame&)
{
    glDeleteBuffers(1,&pyramid.VBO);
    glDeleteVertexArrays(1,&pyramid.VAO);
}

int main()
{
    return framework::Run("Practice 29 | S: snow  R: orbit light  N/F: distance  +/-: strength", {Init, Update, Draw, Shutdown, lighting::vertex, lighting::fragment});
}
