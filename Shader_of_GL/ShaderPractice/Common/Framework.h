#pragma once
#include "PracticeScene.h"
#include <array>

namespace framework {

// 과제는 이 상태를 읽는다. GLFW 이벤트는 App이 한 번만 받는다.
struct Input
{
    std::array<bool, GLFW_KEY_LAST + 1> held{};
    std::array<bool, GLFW_KEY_LAST + 1> pressed{};
    std::array<bool, GLFW_KEY_LAST + 1> released{};
    std::array<bool, GLFW_MOUSE_BUTTON_LAST + 1> mouseHeld{};
    glm::dvec2 mouseDelta{0.0};
    glm::dvec2 cursor{0.0};
    double scroll = 0.0;
};

/*
 * [기능] 키가 이번 프레임에 눌렸는지 또는 계속 눌려 있는지 확인한다.
 * [사용 상황] 토글/생성에는 Pressed, 이동에는 Held를 사용한다.
 * [매개변수] input: 현재 프레임의 입력. key: GLFW_KEY_* 번호(단위 없음).
 * [반환값] 해당 상태면 true. 범위 밖 키는 false.
 * [사용 예시] if (framework::Pressed(frame.input, GLFW_KEY_SPACE)) paused = !paused;
 * [주의사항] Update에서 읽는다. Pressed는 키보드 자동 반복을 포함하지 않는다.
 * [관련 실습] 21번 공 추가, 22번 탱크 이동.
 */
inline bool Pressed(const Input& input, int key)
{
    return key >= 0 && key <= GLFW_KEY_LAST && input.pressed[key];
}

inline bool Held(const Input& input, int key)
{
    return key >= 0 && key <= GLFW_KEY_LAST && input.held[key];
}

// [기능] 현재 창, 입력, 셰이더와 화면 크기를 장면에 전달한다.
// [사용 상황] Update에서 입력을 읽고 Draw에서 화면 행렬을 설정한다.
// [주의사항] 창과 셰이더는 Run 내부에서만 살아 있다. 크기는 framebuffer 픽셀 단위다.
struct Frame
{
    GLFWwindow* window;
    const Input& input;
    common::Shader& shader;
    int width;
    int height;
};

// Init/Shutdown은 선택 사항. 사용자 GPU 자원은 컨텍스트가 살아 있는 이 두 곳에서 관리한다.
struct Scene
{
    bool (*init)(const Frame&) = nullptr;
    void (*update)(const Frame&, float seconds) = nullptr;
    void (*draw)(const Frame&) = nullptr;
    void (*shutdown)(const Frame&) = nullptr;
    // 생략하면 기존 위치/색 셰이더를 쓴다. 사용자 셰이더도 기본 uniform 이름을 유지한다.
    const char* vertexSource = nullptr;
    const char* fragmentSource = nullptr;
};

/*
 * [기능] 기본 도형 하나를 색과 모델 행렬에 맞춰 그린다.
 * [사용 상황] Draw 안에서 구, 육면체, 축, 평면 등을 배치할 때 사용한다.
 * [매개변수] frame: 현재 화면 정보. mesh: 준비된 도형. model: 모델 행렬. color: RGB 0~1.
 * [반환값] 없음.
 * [사용 예시] framework::DrawMesh(frame, practice::cube, glm::mat4(1.0f), {1,0,0});
 * [주의사항] 먼저 view와 projection을 설정한다. 행렬의 실제 적용 순서는 model → view → projection.
 * [관련 실습] 17~24번의 기본 도형 그리기.
 */
inline void DrawMesh(const Frame& frame, const practice::Mesh& mesh,
                     const glm::mat4& model, const glm::vec3& color)
{
    practice::DrawObj(mesh, model, color, frame.shader.uniformLocation("model"), frame.shader);
}

/*
 * [기능] 카메라의 보기·투영 행렬을 설정한다.
 * [사용 상황] 기본 카메라를 바꾸거나 직각 투영을 사용할 때 Draw 첫 부분에 호출한다.
 * [매개변수] eye/target: 월드 위치. perspective: 원근 여부. extent: 직각 투영의 세로 반폭.
 * up: 카메라의 위 방향(단위 없음). frame: 현재 화면 정보.
 * [반환값] 없음. [사용 예시] SetCamera(frame, {0, 7, 0}, {0,0,0}, false, 4, {0,0,-1});
 * [주의사항] eye와 target을 같게 두지 않는다. up은 보는 방향과 평행하면 안 된다.
 * [관련 실습] 18번 투영, 22번 평면도.
 */
inline void SetCamera(const Frame& frame, glm::vec3 eye, glm::vec3 target = glm::vec3(0),
                      bool perspective = true, float extent = 4.0f, glm::vec3 up = {0, 1, 0})
{
    if (frame.width <= 0 || frame.height <= 0) return;
    frame.shader.setMatrix(frame.shader.uniformLocation("view"), glm::lookAt(eye, target, up));
    frame.shader.setMatrix(frame.shader.uniformLocation("projection"),
        practice::MakeProjection(frame.width, frame.height, perspective, extent));
}

/*
 * [기능] 색을 입힌 육면체를 그린다. [사용 상황] 몸체·벽·바닥을 배치할 때.
 * [매개변수] center: 중심. size: xyz 전체 길이(장면 단위). color: RGB 0~1.
 * yawDegrees: y축 회전 각도(도). frame: 현재 화면 정보.
 * [반환값] 없음. [사용 예시] DrawBox(frame, {0,0,0}, {1,1,1}, {1,0,0}, 45);
 * [주의사항] 크기 변경 → 제자리 회전 → 중심 위치 이동 순서로 정점에 적용된다.
 * [관련 실습] 17번 변환, 19번 탱크, 24번 트럭.
 */
inline void DrawBox(const Frame& frame, glm::vec3 center, glm::vec3 size,
                    glm::vec3 color, float yawDegrees = 0.0f)
{
    glm::mat4 model = glm::translate(glm::mat4(1), center);
    model = glm::rotate(model, glm::radians(yawDegrees), glm::vec3(0, 1, 0));
    DrawMesh(frame, practice::cube, glm::scale(model, size), color);
}

/*
 * [기능] 색을 입힌 구를 그린다. [사용 상황] 공이나 행성을 배치할 때.
 * [매개변수] center: 중심. radius: 양수인 반지름(장면 단위). color: RGB 0~1. frame: 현재 화면 정보.
 * [반환값] 없음. [사용 예시] DrawSphere(frame, {0,1,0}, 0.5f, {0,0,1});
 * [주의사항] 지름을 넣지 않는다. 충돌과 움직임은 Update에서 따로 계산한다.
 * [관련 실습] 18번 행성, 21번 공.
 */
inline void DrawSphere(const Frame& frame, glm::vec3 center, float radius, glm::vec3 color)
{
    DrawMesh(frame, practice::sphere,
        practice::MakeModelMatrix(center, glm::vec3(radius)), color);
}

/*
 * [기능] 창과 공통 도형을 준비하고 장면의 Init → Update/Draw → Shutdown을 실행한다.
 * [사용 상황] 새 실습 프로젝트의 main에서 호출한다.
 * [매개변수] title: 창 제목. scene: 장면 함수 모음.
 * [반환값] 정상 종료 0, 초기화 실패 -1.
 * [사용 예시] return framework::Run("실습", {nullptr, Update, Draw, nullptr});
 * [주의사항] Update의 시간 단위는 초(최대 0.05초). Draw에서 장면 상태를 갱신하지 않는다.
 * Init이 실패해도 Shutdown에서 일부 준비된 사용자 자원을 정리할 수 있다.
 * [관련 실습] 21번 입력, 22번 뷰포트, 24번 시점 구조에 응용.
 */
inline int Run(const char* title, Scene scene)
{
    GLFWwindow* window = CreateGLWindow(1200, 900, title);
    if (!window) return -1;
    Input input;
    glfwGetCursorPos(window, &input.cursor.x, &input.cursor.y);
    glfwSetWindowUserPointer(window, &input);
    glfwSetKeyCallback(window, [](GLFWwindow* w, int key, int, int action, int)
    {
        if (key < 0 || key > GLFW_KEY_LAST || action == GLFW_REPEAT) return;
        auto& state = *static_cast<Input*>(glfwGetWindowUserPointer(w));
        state.held[key] = action == GLFW_PRESS;
        if (action == GLFW_PRESS) state.pressed[key] = true;
        if (action == GLFW_RELEASE) state.released[key] = true;
    });
    glfwSetMouseButtonCallback(window, [](GLFWwindow* w, int button, int action, int)
    {
        auto& state = *static_cast<Input*>(glfwGetWindowUserPointer(w));
        if (button >= 0 && button <= GLFW_MOUSE_BUTTON_LAST)
            state.mouseHeld[button] = action == GLFW_PRESS;
    });
    glfwSetCursorPosCallback(window, [](GLFWwindow* w, double x, double y)
    {
        auto& state = *static_cast<Input*>(glfwGetWindowUserPointer(w));
        glm::dvec2 next(x, y);
        state.mouseDelta += next - state.cursor;
        state.cursor = next;
    });
    glfwSetScrollCallback(window, [](GLFWwindow* w, double, double y)
    {
        static_cast<Input*>(glfwGetWindowUserPointer(w))->scroll += y;
    });
    glfwSwapInterval(1);

    int result = -1;
    {
        const char* fragment = R"glsl(
            #version 330 core
            in vec3 ourColor;
            uniform vec3 objectColor;
            out vec4 FragColor;
            void main() { FragColor = vec4(ourColor * objectColor, 1.0); }
        )glsl";
        common::Shader shader(
            scene.vertexSource ? scene.vertexSource : common::shader_sources::positionColorVertex,
            scene.fragmentSource ? scene.fragmentSource : fragment);
        if (shader.valid())
        {
            shader.use();
            practice::colorLocation = shader.uniformLocation("objectColor");
            practice::MakeObjects();
            glEnable(GL_DEPTH_TEST);
            glClearColor(0.95f, 0.96f, 0.98f, 1.0f);
            Frame frame{window, input, shader, 0, 0};
            glfwGetFramebufferSize(window, &frame.width, &frame.height);
            if (!scene.init || scene.init(frame))
            {
                result = 0;
                double previous = glfwGetTime();
                while (!glfwWindowShouldClose(window))
                {
                    input.pressed.fill(false);
                    input.released.fill(false);
                    input.mouseDelta = glm::dvec2(0.0);
                    input.scroll = 0.0;
                    glfwPollEvents();
                    if (glfwWindowShouldClose(window) || input.pressed[GLFW_KEY_ESCAPE] ||
                        input.pressed[GLFW_KEY_Q]) break;
                    double now = glfwGetTime();
                    float seconds = static_cast<float>(std::clamp(now - previous, 0.0, 0.05));
                    previous = now;
                    glfwGetFramebufferSize(window, &frame.width, &frame.height);
                    if (frame.width <= 0 || frame.height <= 0)
                    {
                        glfwWaitEventsTimeout(0.05);
                        continue;
                    }

                    if (scene.update) scene.update(frame, seconds);
                    glViewport(0, 0, frame.width, frame.height);
                    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                    shader.use();
                    SetCamera(frame, {2.8f, 2.0f, 4.5f});
                    if (scene.draw) scene.draw(frame);
                    glfwSwapBuffers(window);
                }
            }
            if (scene.shutdown) scene.shutdown(frame);
            for (practice::Mesh* mesh : {&practice::cube, &practice::sphere, &practice::cone,
                                        &practice::circle, &practice::axis, &practice::plane})
            {
                glDeleteBuffers(1, &mesh->VBO);
                glDeleteVertexArrays(1, &mesh->VAO);
                *mesh = practice::Mesh{};
            }
        }
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    return result;
}

// [기능] 초기화·정리 없이 시작한다. [사용 상황] 기본 도형으로 푸는 실습.
// [매개변수] title: 제목, update: 상태 갱신 함수(초), draw: 그리기 함수.
// [반환값] 정상 0, 실패 -1. [사용 예시] return framework::Run("실습", Update, Draw);
// [주의사항] 직접 만든 GPU 자원이 있으면 Scene의 init/shutdown을 사용한다. [관련 실습] 17~24번 응용.
inline int Run(const char* title, void (*update)(const Frame&, float), void (*draw)(const Frame&))
{
    return Run(title, {nullptr, update, draw, nullptr});
}
}
