// 시험에서는 아래 상태와 Update, Draw부터 수정합니다.
#include "Common/Framework.h"

float x = 0.0f;
float angle = 0.0f;
bool spinning = true;

void Update(const framework::Frame& frame, float seconds)
{
    if (framework::Pressed(frame.input, GLFW_KEY_SPACE)) spinning = !spinning;
    if (framework::Held(frame.input, GLFW_KEY_LEFT)) x -= 2.0f * seconds;
    if (framework::Held(frame.input, GLFW_KEY_RIGHT)) x += 2.0f * seconds;
    if (spinning) angle = std::fmod(angle + 90.0f * seconds, 360.0f);
}

void Draw(const framework::Frame& frame)
{
    // 중심 위치, 각 축 길이, RGB, y축 회전 각도(도).
    framework::DrawBox(frame, {x, 0, 0}, {1, 1, 1}, {0.3f, 0.65f, 0.9f}, angle);
}

int main()
{
    return framework::Run("__WINDOWTITLE__", Update, Draw);
}
