#include "Common/Framework.h"

using framework::Frame;
using Pair = std::array<glm::vec3, 2>;

constexpr float trackX[] = {-2.60f, -0.78f};
constexpr float trackWidth = 0.98f, trackHeight = 3.60f, bandHeight = 0.68f;
constexpr float blockWidth = 0.57f, blockHeight = 0.31f;
constexpr float pileX = 2.35f, pileBottom = -1.72f;
constexpr float flightSeconds = 0.72f;
const glm::vec3 palette[] = {{0.29f,0.58f,0.82f}, {1,0.83f,0.23f}, {0.56f,0.75f,0.31f}, {0.99f,0.52f,0.27f}};

std::vector<glm::vec3> pile;
Pair colors{palette[0], palette[1]};
std::array<float,2> height{};
float timeOnTrack = 0, flight = 0;
bool stacking = false;

// 가운데 점선 구역 안에 두 사각형이 모두 들어왔을 때만 성공한다.
bool CanStack()
{
    float limit = (bandHeight - blockHeight) * 0.5f;
    return std::abs(height[0]) <= limit && std::abs(height[1]) <= limit;
}

void PlaceMovingBlocks()
{
    // 서로 반대 방향에서 출발한다. 같은 주기를 써서 가운데에서 반복해서 만난다.
    float phase = glm::radians(88.0f + 112.0f * timeOnTrack);
    height = {1.40f * std::sin(phase), -1.40f * std::sin(phase)};
}

void Reset()
{
    pile.clear();
    colors = {palette[0], palette[1]};
    timeOnTrack = flight = 0;
    stacking = false;
    PlaceMovingBlocks();
}

void Update(const Frame& frame, float dt)
{
    if (framework::Pressed(frame.input, GLFW_KEY_R)) { Reset(); return; }
    if (!stacking)
    {
        if (framework::Pressed(frame.input, GLFW_KEY_ENTER) && CanStack())
        {
            stacking = true;
            flight = 0;
        }
        else
        {
            timeOnTrack = std::fmod(timeOnTrack + dt, 360.0f / 112.0f);
            PlaceMovingBlocks();
        }
    }
    else if ((flight += dt) >= flightSeconds)
    {
        pile.insert(pile.end(), colors.begin(), colors.end());
        size_t index = pile.size() % std::size(palette);
        colors = {palette[index], palette[(index+1) % std::size(palette)]};
        timeOnTrack = 0;
        stacking = false;
        PlaceMovingBlocks();
    }
}

void Draw(const Frame& frame)
{
    float extent = std::max(2.2f, 3.5f * frame.height / frame.width);
    framework::SetCamera(frame, {0,0,6}, {0,0,0}, false, extent);
    // 같은 2D 좌표를 쓰고, z만 다르게 놓아 선보다 사각형이 앞에 보이게 한다.
    auto rectangle = [&](float x, float y, float width, float h, glm::vec3 color, float z)
    {
        framework::DrawBox(frame, {x,y,z}, {width,h,0.02f}, color);
    };
    const glm::vec3 outline(0.25f,0.40f,0.59f);
    for (float x : trackX)
    {
        for (float side : {-1.0f, 1.0f})
        {
            rectangle(x + side*trackWidth/2, 0, 0.018f, trackHeight, outline, 0);
            rectangle(x, side*trackHeight/2, trackWidth, 0.018f, outline, 0);
        }
    }
    glm::vec3 bandColor = !stacking && CanStack() ? glm::vec3(0.23f,0.65f,0.35f) : outline;
    for (float side : {-1.0f, 1.0f})
    {
        for (int i = 0; i < 25; ++i)
            rectangle(-3.28f + 0.135f*i, side*bandHeight/2, 0.081f, 0.018f, bandColor, 0.04f);
        for (int i = -2; i <= 2; ++i)
            rectangle(-1.66f + side*1.68f, i*0.135f, 0.018f, 0.081f, bandColor, 0.04f);
    }
    const size_t visibleCount = pile.size() + (stacking ? 2 : 0);
    const float step = std::min(0.35f, 3.43f / static_cast<float>(std::max(visibleCount, size_t(1))));
    auto pileY = [&](size_t i) { return pileBottom + (static_cast<float>(i)+0.5f)*step; };
    for (size_t i = 0; i < pile.size(); ++i)
        rectangle(pileX, pileY(i), blockWidth, 0.89f*step, pile[i], 0.1f);
    for (size_t i = 0; i < colors.size(); ++i)
    {
        float progress = stacking ? glm::smoothstep(0.0f, flightSeconds, flight) : 0;
        rectangle(glm::mix(trackX[i], pileX, progress), glm::mix(height[i], pileY(pile.size()+i), progress),
            blockWidth, glm::mix(blockHeight, 0.89f*step, progress), colors[i], 0.15f);
    }
}

int main()
{
    Reset();
    return framework::Run("Practice 12 | Enter: match  R: reset  Q: quit", Update, Draw);
}
