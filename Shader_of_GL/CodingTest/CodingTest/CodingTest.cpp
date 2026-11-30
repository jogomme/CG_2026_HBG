// OpenGL 3.3 코딩테스트 시작 코드 / C++20, x64
// 링크: opengl32.lib, glew32.lib, glfw3dll.lib (아래 pragma 사용)
// F5: 작업 디렉터리를 $(ProjectDir)로 지정. obj/model.obj는 선택 사항.
// 기본 main은 시험용 빈 상태. 예제 실행 방법은 파일 끝 main의 주석 참고.
// 예제 모드의 인수 없음: 장애물 달리기. --demo: 기존 그래픽스 예제. --runner-test: 자동 검사.
// 달리기 수정 순서: 11번 상수/장애물 → 입력/충돌 → DrawRunner.
// --hierarchy: 로봇 관절 예제. --hierarchy-test: 계층 변환과 렌더링 자동 검사.
// --exam-tools: 상자 부착, 3분할 화면, ㄱ자 경로, 발판 착지. --exam-tools-test: 자동 검사.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <GL/glew.h>
#define GLFW_INCLUDE_NONE
#if __has_include(<GLFW/glfw3.h>)
#include <GLFW/glfw3.h>
#else
#include <GL/glfw3.h>
#endif
#if __has_include(<glm/glm.hpp>)
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#else
#include <GL/glm/glm.hpp>
#include <GL/glm/gtc/matrix_transform.hpp>
#endif
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <climits>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "glew32.lib")
#pragma comment(lib, "glfw3dll.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")

// 1. 경로와 장면 상태 --------------------------------------------------------
const std::filesystem::path objPath = L"obj/model.obj";
const std::filesystem::path imagePath; // 선택 사항. 예: L"image.png". 비우면 체크무늬 사용.

struct Vertex { glm::vec3 position, normal; glm::vec2 uv; };
struct MeshData { std::vector<Vertex> vertices; std::vector<GLuint> indices; };
struct Mesh { GLuint vao = 0, vbo = 0, ebo = 0; GLsizei count = 0; };
struct Scene
{
    GLFWwindow* window = nullptr;
    GLuint program = 0, texture = 0;
    Mesh cube, sphere, plane, obj;
    float runnerObjScale = 1.0f, runnerObjMinY = 0.0f;
    glm::vec3 position{0, 0.55f, 0};
    glm::vec3 eye{5, 3.4f, 7};
    glm::vec2 cursor{0};
    float angle = 0, scale = 1, yaw = 35, pitch = 22, distance = 8.5f, orbit = 0;
    bool dragging = false, perspective = true, spinning = true;
    bool textured = true, transparent = true, culling = true, normals = false;
    std::array<bool, GLFW_KEY_LAST + 1> last{};
};

// GUI 프로젝트에서도 Output 창에 보이도록 콘솔과 디버거로 같은 메시지를 보낸다.
void Log(const std::string& message)
{
    std::cerr << message << '\n';
    OutputDebugStringA((message + "\n").c_str());
}

// 2. 내장 셰이더 -------------------------------------------------------------
const char* vertexSource = R"glsl(
#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
uniform mat4 model, view, projection;
uniform mat3 normalMatrix;
out vec3 worldNormal;
out vec2 texCoord;
void main()
{
    gl_Position = projection * view * model * vec4(position, 1);
    worldNormal = normalMatrix * normal;
    texCoord = uv;
}
)glsl";
const char* fragmentSource = R"glsl(
#version 330 core
in vec3 worldNormal;
in vec2 texCoord;
uniform sampler2D image;
uniform vec4 color;
uniform bool useTexture, showNormals;
out vec4 pixel;
void main()
{
    vec4 surface = useTexture ? color * texture(image, texCoord) : color;
    if (showNormals) surface.rgb = normalize(worldNormal) * 0.5 + 0.5;
    pixel = surface;
}
)glsl";

// 3. 초기화와 셰이더 오류 -----------------------------------------------------
// visible=false는 검사 전용. 실패하면 nullptr. GL 함수는 컨텍스트가 생긴 뒤 호출한다.
GLFWwindow* InitOpenGL(bool visible)
{
    glfwSetErrorCallback([](int code, const char* description)
    {
        Log("GLFW " + std::to_string(code) + ": " + description);
    });
    if (!glfwInit()) return nullptr;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, visible);
    GLFWwindow* window = glfwCreateWindow(1000, 720, "OpenGL CodingTest", nullptr, nullptr);
    if (!window) { glfwTerminate(); return nullptr; }
    glfwMakeContextCurrent(window);
    glewExperimental = GL_TRUE;
    GLenum result = glewInit();
    if (result != GLEW_OK)
    {
        Log(reinterpret_cast<const char*>(glewGetErrorString(result)));
        glfwDestroyWindow(window);
        glfwTerminate();
        return nullptr;
    }
    while (glGetError() != GL_NO_ERROR) {} // 일부 GLEW 버전의 Core 초기화 오류 상태 정리
    glfwSwapInterval(visible ? 1 : 0);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    return window;
}

// 종류와 GLSL 원문을 받아 컴파일한다. 실패하면 로그와 0을 반환한다.
GLuint CompileShader(GLenum type, const char* source)
{
    GLuint shader = glCreateShader(type);
    if (!shader) return 0;
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (success) return shader;
    GLint length = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
    std::vector<char> message(std::max(1, length));
    glGetShaderInfoLog(shader, length, nullptr, message.data());
    Log(std::string(type == GL_VERTEX_SHADER ? "Vertex: " : "Fragment: ") + message.data());
    glDeleteShader(shader);
    return 0;
}

// 두 셰이더를 연결한다. 반환된 프로그램 번호는 Cleanup에서 삭제한다.
GLuint CreateShaderProgram(const char* vs, const char* fs)
{
    GLuint vertex = CompileShader(GL_VERTEX_SHADER, vs);
    GLuint fragment = CompileShader(GL_FRAGMENT_SHADER, fs);
    GLuint program = 0;
    if (vertex && fragment)
    {
        program = glCreateProgram();
        if (program)
        {
            glAttachShader(program, vertex);
            glAttachShader(program, fragment);
            glLinkProgram(program);
            GLint success = 0;
            glGetProgramiv(program, GL_LINK_STATUS, &success);
            if (!success)
            {
                GLint length = 0;
                glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
                std::vector<char> message(std::max(1, length));
                glGetProgramInfoLog(program, length, nullptr, message.data());
                Log(std::string("Link: ") + message.data());
                glDeleteProgram(program);
                program = 0;
            }
        }
    }
    if (vertex) glDeleteShader(vertex);
    if (fragment) glDeleteShader(fragment);
    return program;
}

// 4. VAO/VBO/EBO 및 도형 ------------------------------------------------------
// CPU 정점과 인덱스를 GPU로 복사한다. 같은 Mesh의 번호를 복제해서 두 번 삭제하지 않는다.
Mesh UploadMesh(const MeshData& data)
{
    if (data.vertices.empty() || data.indices.empty() ||
        data.indices.size() > static_cast<size_t>((std::numeric_limits<GLsizei>::max)())) return {};
    Mesh mesh;
    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);
    glGenBuffers(1, &mesh.ebo);
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, data.vertices.size() * sizeof(Vertex), data.vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, data.indices.size() * sizeof(GLuint), data.indices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, position)));
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, normal)));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, uv)));
    for (GLuint i = 0; i < 3; ++i) glEnableVertexAttribArray(i);
    glBindVertexArray(0);
    mesh.count = static_cast<GLsizei>(data.indices.size());
    return mesh;
}

// 한 변이 1인 상자. 면마다 바깥쪽 법선과 독립 UV를 반환한다.
MeshData CreateCube()
{
    MeshData data;
    const glm::vec3 normals[] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
    for (glm::vec3 n : normals)
    {
        glm::vec3 u = std::abs(n.y) > 0.5f ? glm::vec3(1,0,0) : glm::cross(glm::vec3(0,1,0), n);
        glm::vec3 v = glm::cross(n,u);
        GLuint start = static_cast<GLuint>(data.vertices.size());
        for (glm::vec2 uv : {glm::vec2(0,0), glm::vec2(1,0), glm::vec2(1,1), glm::vec2(0,1)})
            data.vertices.push_back({0.5f*n + (uv.x-0.5f)*u + (uv.y-0.5f)*v, n, uv});
        for (GLuint index : {0u,1u,2u,0u,2u,3u}) data.indices.push_back(start + index);
    }
    return data;
}

// 반지름 1인 구. slices는 경도 수, stacks는 위도 수. 끝의 UV를 분리한다.
MeshData CreateSphere(int slices = 32, int stacks = 16)
{
    MeshData data;
    if (slices < 3 || stacks < 2) return data;
    for (int y = 0; y <= stacks; ++y)
    {
        float v = static_cast<float>(y)/stacks;
        float latitude = glm::radians(-90.0f + 180.0f*v);
        for (int x = 0; x <= slices; ++x)
        {
            float u = static_cast<float>(x)/slices;
            float longitude = glm::radians(360.0f*u);
            glm::vec3 n(std::cos(latitude)*std::cos(longitude), std::sin(latitude),
                        std::cos(latitude)*std::sin(longitude));
            data.vertices.push_back({n,n,{u,v}});
        }
    }
    for (int y = 0; y < stacks; ++y)
        for (int x = 0; x < slices; ++x)
        {
            GLuint a = y*(slices+1)+x, b = a+1, c = a+slices+1, d = c+1;
            if (y != 0) data.indices.insert(data.indices.end(), {a,c,b});
            if (y != stacks-1) data.indices.insert(data.indices.end(), {b,c,d});
        }
    // 아래쪽 첫 줄과 위쪽 끝 줄은 두 점이 극점에 모이는 삼각형을 제외한다.
    return data;
}

// 위를 향하는 xz 평면. 바닥으로 사용하고 크기는 모델 행렬에서 바꾼다.
MeshData CreatePlane()
{
    return {{{{-0.5f,0,0.5f},{0,1,0},{0,0}}, {{0.5f,0,0.5f},{0,1,0},{4,0}},
             {{0.5f,0,-0.5f},{0,1,0},{4,4}}, {{-0.5f,0,-0.5f},{0,1,0},{0,4}}},
            {0,1,2,0,2,3}};
}

// 5. OBJ 읽기 ----------------------------------------------------------------
// OBJ의 1부터 시작하는 번호와 뒤에서 세는 음수 번호를 배열 번호로 바꾼다.
bool ReadIndex(std::string_view field, size_t size, int& index)
{
    if (field.empty()) return false;
    int value = 0;
    auto result = std::from_chars(field.data(), field.data()+field.size(), value);
    if (result.ec != std::errc{} || result.ptr != field.data()+field.size() || value == 0) return false;
    long long resolved = value > 0 ? value-1LL : static_cast<long long>(size)+value;
    if (resolved < 0 || resolved >= static_cast<long long>(size) || resolved > INT_MAX) return false;
    index = static_cast<int>(resolved);
    return true;
}

// 한 파일의 v/vt/vn/f를 읽는다. 면은 삼각형 또는 볼록 다각형을 지원한다.
// 없는 법선은 면에서 계산한다. MTL은 읽지 않으며 실패 시 빈 메시와 원인을 반환한다.
MeshData LoadOBJ(const std::filesystem::path& path, std::string& error)
{
    error.clear();
    std::ifstream file(path);
    if (!file) { error = "OBJ: cannot open model file."; return {}; }
    std::vector<glm::vec3> positions, normals;
    std::vector<glm::vec2> uvs;
    MeshData data;
    std::string line;
    int lineNumber = 0;
    while (std::getline(file,line))
    {
        ++lineNumber;
        auto comment = line.find('#');
        if (comment != std::string::npos) line.resize(comment);
        std::istringstream input(line);
        std::string type;
        input >> type;
        bool valid = true;
        if (type == "v" || type == "vn")
        {
            glm::vec3 value(0);
            valid = bool(input >> value.x >> value.y >> value.z) &&
                std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
            if (valid) (type == "v" ? positions : normals).push_back(value);
        }
        else if (type == "vt")
        {
            glm::vec2 uv(0);
            valid = bool(input >> uv.x >> uv.y) && std::isfinite(uv.x) && std::isfinite(uv.y);
            if (valid) uvs.push_back(uv);
        }
        else if (type == "f")
        {
            std::vector<Vertex> face;
            std::vector<bool> hasNormal;
            std::string corner;
            while (input >> corner)
            {
                std::string_view token(corner);
                auto slash = token.find('/');
                auto second = slash == token.npos ? token.npos : token.find('/',slash+1);
                int p = -1, t = -1, n = -1;
                valid = ReadIndex(token.substr(0,slash),positions.size(),p);
                if (valid && slash != token.npos)
                {
                    auto uv = token.substr(slash+1,second == token.npos ? token.npos : second-slash-1);
                    if (!uv.empty()) valid = ReadIndex(uv,uvs.size(),t);
                }
                if (valid && second != token.npos)
                    valid = ReadIndex(token.substr(second+1),normals.size(),n);
                if (!valid) break;
                bool useNormal = n >= 0 && glm::dot(normals[n],normals[n]) > 1e-12f;
                face.push_back({positions[p], useNormal ? glm::normalize(normals[n]) : glm::vec3(0),
                    t >= 0 ? uvs[t] : glm::vec2(0)});
                hasNormal.push_back(useNormal);
            }
            valid = valid && face.size() >= 3;
            if (valid)
            {
                glm::vec3 normal(0);
                for (size_t i = 1; i+1 < face.size(); ++i)
                    normal += glm::cross(face[i].position-face[0].position, face[i+1].position-face[0].position);
                if (glm::dot(normal,normal) <= 1e-12f) continue;
                normal = glm::normalize(normal);
                GLuint base = static_cast<GLuint>(data.vertices.size());
                for (size_t i = 0; i < face.size(); ++i)
                {
                    if (!hasNormal[i]) face[i].normal = normal;
                    data.vertices.push_back(face[i]);
                }
                for (GLuint i = 1; i+1 < face.size(); ++i)
                    data.indices.insert(data.indices.end(), {base,base+i,base+i+1});
            }
        }
        if (!valid) { error = "OBJ: invalid data at line " + std::to_string(lineNumber); return {}; }
    }
    if (data.indices.empty()) { error = "OBJ: no usable faces."; return {}; }
    // 중심을 원점에 맞추고 가장 긴 변을 1.6으로 맞춘다. 원래 크기를 원하면 이 블록을 빼면 된다.
    glm::vec3 minimum = data.vertices.front().position, maximum = minimum;
    for (const Vertex& v : data.vertices)
    {
        minimum = glm::min(minimum, v.position);
        maximum = glm::max(maximum, v.position);
    }
    glm::vec3 span = maximum-minimum;
    float size = std::max({span.x,span.y,span.z});
    if (!std::isfinite(size) || size <= 0) { error = "OBJ: invalid size."; return {}; }
    glm::vec3 center = minimum+span*0.5f;
    for (Vertex& v : data.vertices) v.position = ((v.position-center)/size)*1.6f;
    return data;
}

// 6. 텍스처 ------------------------------------------------------------------
// RGBA8 픽셀로 GPU 텍스처를 만든다. pixels 첫 줄은 UV의 아래쪽이다.
GLuint CreateTexture(int width, int height, const unsigned char* pixels)
{
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glGenerateMipmap(GL_TEXTURE_2D);
    return texture;
}

// 64x64 체크무늬를 생성한다. 시험에서 외부 이미지 없이 UV를 확인할 때 쓴다.
GLuint CreateCheckerTexture()
{
    constexpr int size = 64;
    std::array<unsigned char,size*size*4> pixels{};
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x)
        {
            unsigned char value = (x/8+y/8)%2 ? 218 : 133;
            size_t i = (y*size+x)*4;
            pixels[i] = value;
            pixels[i+1] = value;
            pixels[i+2] = value;
            pixels[i+3] = 255;
        }
    return CreateTexture(size,size,pixels.data());
}

// Windows 기본 이미지 코덱(WIC)으로 PNG/JPEG 등을 읽는다. 실패하면 0을 반환한다.
GLuint LoadImageTexture(const std::filesystem::path& path)
{
    using Microsoft::WRL::ComPtr;
    HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(com) && com != RPC_E_CHANGED_MODE) return 0;
    struct ComScope
    {
        bool initialized;
        ~ComScope() { if (initialized) CoUninitialize(); }
    } scope{SUCCEEDED(com)};
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> rgba;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder)) ||
        FAILED(decoder->GetFrame(0,&frame)) ||
        FAILED(factory->CreateFormatConverter(&rgba)) ||
        FAILED(rgba->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,
                                nullptr,0,WICBitmapPaletteTypeCustom))) return 0;

    UINT width = 0, height = 0;
    GLint maxSize = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxSize);
    if (FAILED(rgba->GetSize(&width,&height)) || !width || !height ||
        width > static_cast<UINT>(maxSize) || height > static_cast<UINT>(maxSize) ||
        static_cast<unsigned long long>(width)*height*4 > 256ull*1024*1024) return 0;
    UINT rowSize = width*4;
    std::vector<unsigned char> pixels(static_cast<size_t>(rowSize)*height);
    if (FAILED(rgba->CopyPixels(nullptr,rowSize,static_cast<UINT>(pixels.size()),pixels.data()))) return 0;
    // 이미지 파일 첫 줄은 위쪽이므로 OpenGL UV 기준에 맞춰 상하를 뒤집는다.
    for (UINT y = 0; y < height/2; ++y)
        std::swap_ranges(pixels.begin()+y*rowSize,pixels.begin()+(y+1)*rowSize,
                         pixels.begin()+(height-1-y)*rowSize);
    return CreateTexture(width,height,pixels.data());
}

// 7. 모델링 변환 -------------------------------------------------------------
// 이동 위치, 각도(도), 축, 각 축 배율로 T*R*S를 만든다. 실제 적용은 S→R→T다.
glm::mat4 MakeModelMatrix(glm::vec3 position, float degrees = 0,
    glm::vec3 axis = {0,1,0}, glm::vec3 scale = glm::vec3(1))
{
    glm::mat4 model = glm::translate(glm::mat4(1),position);
    if (glm::dot(axis,axis) > 1e-12f)
        model = glm::rotate(model,glm::radians(degrees),axis);
    return glm::scale(model,scale);
}

// 지정한 위치 pivot을 중심으로 회전하는 T(pivot)*R*T(-pivot) 행렬을 반환한다.
glm::mat4 RotateAround(glm::vec3 pivot, float degrees, glm::vec3 axis)
{
    return glm::translate(MakeModelMatrix(pivot,degrees,axis),-pivot);
}

// 8. 카메라와 투영 -----------------------------------------------------------
// 현재 프로그램에 뷰 행렬을 보낸다. eye/target은 월드 좌표, up은 위 방향이다.
void SetCamera(GLuint program, glm::vec3 eye, glm::vec3 target, glm::vec3 up = {0,1,0})
{
    auto view = glm::lookAt(eye,target,up);
    glUniformMatrix4fv(glGetUniformLocation(program,"view"),1,GL_FALSE,&view[0][0]);
}

// 픽셀 비율에 맞춘 원근/직교 행렬. extent는 직교 세로의 반 길이(장면 단위).
void SetProjection(GLuint program, int width, int height, bool perspective, float extent = 3.7f)
{
    if (width <= 0 || height <= 0) return;
    float aspect = static_cast<float>(width)/height;
    auto projection = perspective ? glm::perspective(glm::radians(45.0f),aspect,0.1f,100.0f)
        : glm::ortho(-extent*aspect,extent*aspect,-extent,extent,0.1f,100.0f);
    glUniformMatrix4fv(glGetUniformLocation(program,"projection"),1,GL_FALSE,&projection[0][0]);
}

// 9. 입력과 장면 갱신 ---------------------------------------------------------
// dt는 초. 이동은 키를 누르는 동안, 모드 변경은 처음 눌렀을 때 한 번 처리한다.
void ProcessInput(Scene& s, float dt)
{
    auto held = [&](int key) { return glfwGetKey(s.window,key) == GLFW_PRESS; };
    auto toggle = [&](int key, bool& setting)
    {
        bool down = held(key);
        if (down && !s.last[key]) setting = !setting;
        s.last[key] = down;
    };
    toggle(GLFW_KEY_P,s.perspective);
    toggle(GLFW_KEY_SPACE,s.spinning);
    toggle(GLFW_KEY_T,s.textured);
    toggle(GLFW_KEY_B,s.transparent);
    toggle(GLFW_KEY_C,s.culling);
    toggle(GLFW_KEY_N,s.normals);

    s.position.x += 2.2f*dt*(int(held(GLFW_KEY_RIGHT))-int(held(GLFW_KEY_LEFT)));
    s.position.z += 2.2f*dt*(int(held(GLFW_KEY_DOWN))-int(held(GLFW_KEY_UP)));
    s.scale = std::clamp(s.scale+dt*(int(held(GLFW_KEY_EQUAL)||held(GLFW_KEY_KP_ADD))
                                   -int(held(GLFW_KEY_MINUS)||held(GLFW_KEY_KP_SUBTRACT))),0.25f,3.0f);
    double x = 0, y = 0;
    glfwGetCursorPos(s.window,&x,&y);
    glm::vec2 next(x,y);
    bool down = glfwGetMouseButton(s.window,GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
    if (down && s.dragging)
    {
        glm::vec2 movement = next-s.cursor;
        s.yaw = std::remainder(s.yaw-movement.x*0.28f,360.0f);
        s.pitch = std::clamp(s.pitch+movement.y*0.28f,-80.0f,80.0f);
    }
    s.cursor = next;
    s.dragging = down;
    if (held(GLFW_KEY_Q) || held(GLFW_KEY_ESCAPE)) glfwSetWindowShouldClose(s.window,GLFW_TRUE);
}

// 각도와 카메라 위치를 갱신한다. 렌더링 횟수와 관계없이 한 프레임에 한 번 실행한다.
void UpdateScene(Scene& s, float dt)
{
    if (s.spinning) s.angle = std::fmod(s.angle+70.0f*dt,360.0f);
    s.orbit = std::fmod(s.orbit+45.0f*dt,360.0f);
    float yaw = glm::radians(s.yaw), pitch = glm::radians(s.pitch);
    s.eye = glm::vec3(0,0.55f,0)+s.distance*glm::vec3(
        std::sin(yaw)*std::cos(pitch),std::sin(pitch),std::cos(yaw)*std::cos(pitch));
}

// 10. 그리기 -----------------------------------------------------------------
// 색(RGBA)과 모델 행렬을 적용해 인덱스 삼각형을 그린다. 0 배율을 전달하지 않는다.
void DrawMesh(GLuint program, const Mesh& mesh, const glm::mat4& model, glm::vec4 color, bool textured = false)
{
    if (!mesh.count) return;
    glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(model)));
    glUniformMatrix4fv(glGetUniformLocation(program,"model"),1,GL_FALSE,&model[0][0]);
    glUniformMatrix3fv(glGetUniformLocation(program,"normalMatrix"),1,GL_FALSE,&normalMatrix[0][0]);
    glUniform4fv(glGetUniformLocation(program,"color"),1,&color[0]);
    glUniform1i(glGetUniformLocation(program,"useTexture"),textured);
    glBindVertexArray(mesh.vao);
    glDrawElements(GL_TRIANGLES,mesh.count,GL_UNSIGNED_INT,nullptr);
}

// 불투명 물체를 먼저 그린다. 투명 구는 깊이 읽기를 유지하고 깊이 쓰기만 끈다.
void RenderScene(const Scene& s, int width, int height)
{
    glViewport(0,0,width,height);
    glClearColor(0.09f,0.12f,0.18f,1);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    if (s.culling) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
    glUseProgram(s.program);
    SetCamera(s.program,s.eye,{0,0.55f,0});
    SetProjection(s.program,width,height,s.perspective);
    glUniform1i(glGetUniformLocation(s.program,"showNormals"),s.normals);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,s.texture);
    glUniform1i(glGetUniformLocation(s.program,"image"),0);

    DrawMesh(s.program,s.plane,MakeModelMatrix({0,0,0},0,{0,1,0},{9,1,8}),
             {0.62f,0.72f,0.8f,1},s.textured);
    auto parent = MakeModelMatrix(s.position,s.angle,{0,1,0},glm::vec3(s.scale));
    DrawMesh(s.program,s.cube,parent,{0.22f,0.7f,0.96f,1},s.textured);
    auto child = parent*MakeModelMatrix({0.72f,0.35f,0},30,{1,0,0},glm::vec3(0.4f));
    DrawMesh(s.program,s.cube,child,{1,0.65f,0.23f,1});
    auto orbit = RotateAround({0,0.85f,0},s.orbit,{0,1,0});
    DrawMesh(s.program,s.sphere,orbit*MakeModelMatrix({2,0.85f,0},0,{0,1,0},glm::vec3(0.24f)),
             {1,0.76f,0.25f,1});
    DrawMesh(s.program,s.obj.count ? s.obj : s.cube,MakeModelMatrix({-2.2f,0.85f,0}),
             {0.96f,0.55f,0.32f,1}); // OBJ가 없어도 주황색 기본 도형을 그린다.

    if (s.transparent)
    {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        // 닫힌 구는 뒤쪽 면을 먼저 그린 다음 앞쪽 면을 그린다.
        glEnable(GL_CULL_FACE);
        glCullFace(GL_FRONT);
    }
    auto ball = MakeModelMatrix({1.4f,0.8f,1.15f},0,{0,1,0},glm::vec3(0.66f));
    glm::vec4 color(0.55f,0.9f,0.6f,s.transparent ? 0.37f : 1.0f);
    DrawMesh(s.program,s.sphere,ball,color);
    if (s.transparent)
    {
        glCullFace(GL_BACK);
        DrawMesh(s.program,s.sphere,ball,color);
        if (!s.culling) glDisable(GL_CULL_FACE);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
    glBindVertexArray(0);
}

// 11. 장애물 달리기 ----------------------------------------------------------
// x는 좌우, y는 높이, 거리가 늘어날수록 월드 z는 작아진다. 시간 단위는 초다.
constexpr float runSpeed = 6.0f;
constexpr float sideSpeed = 4.0f;
constexpr float jumpSpeed = 6.8f;
constexpr float gravity = 17.0f;
constexpr float trackHalfWidth = 2.8f;
constexpr float playerHalfWidth = 0.29f;
constexpr float playerHalfDepth = 0.28f;
constexpr float playerHeight = 0.90f;
constexpr float finishDistance = 54.0f;
constexpr double fixedStep = 1.0 / 120.0;

struct Obstacle { float distance, x, width, height, depth; };
constexpr Obstacle course[] = {
    {  8,  0.0f, 5.6f, 0.62f, 0.62f }, // 낮은 장애물은 점프로 넘는다.
    { 15, -1.4f, 2.8f, 1.36f, 0.90f }, // 높은 장애물은 빈 쪽으로 피한다.
    { 22,  1.4f, 2.8f, 1.48f, 1.00f },
    { 29,  0.0f, 5.6f, 0.72f, 0.62f },
    { 36,  0.0f, 2.2f, 1.40f, 1.10f },
    { 43,  0.0f, 5.6f, 0.60f, 0.66f },
    { 49, -1.1f, 3.4f, 1.48f, 0.95f }
};

enum class Race { Ready, Running, Hit, Finished };
struct Runner
{
    Race race = Race::Ready;
    float x = 0, feet = 0, verticalSpeed = 0, distance = 0, seconds = 0;
    double accumulated = 0;
    bool grounded = true, jumpQueued = false;
};

// 시작할 때와 재시작할 때 같은 위치·속도·시간으로 되돌린다.
void StartRace(Runner& player)
{
    player = Runner{};
    player.race = Race::Running;
}

// 플레이어와 장애물을 축에 평행한 상자로 보고 세 방향 모두 겹치면 충돌이다.
bool HitsObstacle(const Runner& player, const Obstacle& wall)
{
    return std::abs(player.distance - wall.distance) < playerHalfDepth + wall.depth / 2 &&
           std::abs(player.x - wall.x) < playerHalfWidth + wall.width / 2 &&
           player.feet < wall.height && player.feet + playerHeight > 0.0f;
}

// 매번 1/120초만 움직인다. 긴 프레임에서도 장애물을 통과하기 전에 충돌을 검사한다.
void StepRunner(Runner& player, int sideways, float dt)
{
    player.x = std::clamp(player.x + sideways * sideSpeed * dt,
        -trackHalfWidth + playerHalfWidth, trackHalfWidth - playerHalfWidth);
    if (player.jumpQueued && player.grounded)
    {
        player.verticalSpeed = jumpSpeed;
        player.grounded = false;
    }
    player.jumpQueued = false;
    if (!player.grounded)
    {
        player.verticalSpeed -= gravity * dt;
        player.feet += player.verticalSpeed * dt;
        if (player.feet <= 0)
        {
            player.feet = player.verticalSpeed = 0;
            player.grounded = true;
        }
    }
    player.distance = std::min(finishDistance, player.distance + runSpeed * dt);
    player.seconds += dt;
    for (const Obstacle& wall : course)
    {
        if (HitsObstacle(player, wall))
        {
            player.race = Race::Hit;
            return;
        }
    }
    if (player.distance >= finishDistance) player.race = Race::Finished;
}

// 남은 시간을 다음 프레임으로 넘긴다. 짧은 프레임에서 눌린 점프도 다음 갱신까지 보관한다.
void AdvanceRunner(Runner& player, int sideways, bool jumpPressed, double dt)
{
    if (player.race != Race::Running) return;
    if (jumpPressed && player.grounded) player.jumpQueued = true;
    player.accumulated += std::clamp(dt, 0.0, 0.25);
    while (player.accumulated >= fixedStep - 1e-10 && player.race == Race::Running)
    {
        player.accumulated = std::max(0.0, player.accumulated - fixedStep);
        StepRunner(player, sideways, static_cast<float>(fixedStep));
    }
}

// 키를 누르는 동안 좌우 이동하고, Space를 처음 누른 프레임에만 점프한다.
void ProcessRunnerInput(Scene& scene, Runner& player, double dt)
{
    auto held = [&](int key) { return glfwGetKey(scene.window, key) == GLFW_PRESS; };
    auto pressed = [&](int key)
    {
        bool down = held(key);
        bool edge = down && !scene.last[key];
        scene.last[key] = down;
        return edge;
    };
    bool start = pressed(GLFW_KEY_ENTER);
    bool restart = pressed(GLFW_KEY_R);
    bool jump = pressed(GLFW_KEY_SPACE);
    if (pressed(GLFW_KEY_P)) scene.perspective = !scene.perspective;
    if (held(GLFW_KEY_Q) || held(GLFW_KEY_ESCAPE))
        glfwSetWindowShouldClose(scene.window, GLFW_TRUE);
    if (restart || (start && player.race != Race::Running))
    {
        StartRace(player);
        Log("달리기 시작");
        return;
    }
    int sideways = int(held(GLFW_KEY_RIGHT) || held(GLFW_KEY_D))
                 - int(held(GLFW_KEY_LEFT) || held(GLFW_KEY_A));
    Race before = player.race;
    AdvanceRunner(player, sideways, jump, dt);
    if (before != player.race)
    {
        auto result = player.race == Race::Finished ? "완주" : "장애물 충돌";
        std::ostringstream line;
        line << result << " | 거리 " << player.distance << " / " << finishDistance
             << " | " << player.seconds << "초 | Enter 또는 R로 다시 시작";
        Log(line.str());
    }
}

// 화면 제목에 상태·거리·시간을 표시한다. 글꼴 라이브러리나 이미지가 필요 없다.
void UpdateRunnerTitle(GLFWwindow* window, const Runner& player)
{
    const char* label = "Enter: Start";
    if (player.race == Race::Running) label = "Running";
    if (player.race == Race::Hit) label = "Hit - Enter / R: Retry";
    if (player.race == Race::Finished) label = "Finished - Enter / R: Retry";
    std::ostringstream title;
    title.setf(std::ios::fixed);
    title.precision(1);
    title << "Obstacle Runner | " << label << " | " << player.distance << " / " << finishDistance
          << " | " << player.seconds << " s";
    glfwSetWindowTitle(window, title.str().c_str());
}

// 게임은 월드 좌표로 그린다. 카메라는 선수 뒤쪽에서 진행 방향을 바라본다.
void DrawRunner(const Scene& scene, const Runner& player, int width, int height)
{
    // HUD는 클립 좌표로 그리므로 화면 크기 변경 후에도 같은 위치에 남는다.
    glViewport(0, 0, width, height);
    glClearColor(0.105f, 0.155f, 0.24f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glUseProgram(scene.program);
    const float z = -player.distance;
    SetCamera(scene.program, {player.x * 0.30f, 4.3f, z + 7.5f},
        {player.x * 0.30f, 0.8f, z - 6.0f});
    SetProjection(scene.program, width, height, scene.perspective, 7.0f);
    glUniform1i(glGetUniformLocation(scene.program, "showNormals"), GL_FALSE);

    auto box = [&](glm::vec3 center, glm::vec3 size, glm::vec4 color)
    {
        DrawMesh(scene.program, scene.cube, MakeModelMatrix(center, 0, {0,1,0}, size), color);
    };
    box({0,-0.11f,-finishDistance / 2}, {2*trackHalfWidth,0.22f,finishDistance + 12},
        {0.24f,0.35f,0.47f,1});
    for (float side : {-1.0f, 1.0f})
        box({side * trackHalfWidth,0.05f,-finishDistance / 2}, {0.08f,0.10f,finishDistance + 12},
            {0.35f,0.71f,0.80f,1});
    for (int stripe = 0; stripe < 19; ++stripe)
        for (float lane : {-0.93f, 0.93f})
            box({lane,0.008f,-3.0f * stripe}, {0.025f,0.015f,0.9f}, {0.5f,0.63f,0.73f,1});

    for (const Obstacle& wall : course)
    {
        auto color = wall.height < 1.0f ? glm::vec4(1.0f,0.72f,0.25f,1) : glm::vec4(0.98f,0.35f,0.35f,1);
        box({wall.x,wall.height / 2,-wall.distance}, {wall.width,wall.height,wall.depth}, color);
    }
    for (int tile = 0; tile < 10; ++tile)
        box({-2.52f + tile * 0.56f,0.025f,-finishDistance}, {0.54f,0.05f,0.55f},
            tile % 2 == 0 ? glm::vec4(0.95f,0.98f,1,1) : glm::vec4(0.11f,0.19f,0.27f,1));
    for (float side : {-1.0f, 1.0f})
        box({side * trackHalfWidth,1.0f,-finishDistance}, {0.14f,2.0f,0.14f}, {0.37f,0.94f,0.67f,1});
    box({0,2.0f,-finishDistance}, {2*trackHalfWidth,0.17f,0.14f}, {0.37f,0.94f,0.67f,1});

    auto playerColor = player.race == Race::Hit ? glm::vec4(1.0f,0.34f,0.4f,1) : glm::vec4(0.33f,0.90f,0.96f,1);
    glm::vec3 center(player.x, player.feet + playerHeight / 2, z);
    if (scene.obj.count)
    {
        // 모델의 최저 y가 발 위치와 일치하도록 보정한다.
        glm::vec3 origin(player.x, player.feet - scene.runnerObjMinY * scene.runnerObjScale, z);
        DrawMesh(scene.program, scene.obj,
            MakeModelMatrix(origin, 0, {0,1,0}, glm::vec3(scene.runnerObjScale)), playerColor);
    }
    else
        box(center, {2*playerHalfWidth,playerHeight,2*playerHalfDepth}, playerColor);

    auto identity = glm::mat4(1.0f);
    glUniformMatrix4fv(glGetUniformLocation(scene.program,"view"),1,GL_FALSE,&identity[0][0]);
    glUniformMatrix4fv(glGetUniformLocation(scene.program,"projection"),1,GL_FALSE,&identity[0][0]);
    glDisable(GL_DEPTH_TEST);
    box({0,0.89f,0}, {1.6f,0.06f,0.08f}, {0.16f,0.22f,0.31f,1});
    float progressWidth = 1.6f * player.distance / finishDistance;
    if (progressWidth > 0)
        box({-0.8f + progressWidth / 2,0.89f,0}, {progressWidth,0.044f,0.06f}, playerColor);
    glEnable(GL_DEPTH_TEST);
    glBindVertexArray(0);
}

// 12. 계층 모델링 · 부모-자식-손자 · 관절 pivot -------------------------------
// position은 부모 관절 기준 위치, pivot은 현재 관절 원점 기준 회전 중심이다.
// position, pivot, shapeCenter, shapeSize는 장면 단위, degrees는 도 단위다.
// shapeSize는 원본 메시의 축별 배율이다. 한 변이 1인 큐브에서는 도형 길이와 같다.
// mesh는 Scene의 GPU 메시를 빌려 쓴다. 그리는 동안 원본 Mesh가 살아 있어야 한다.
struct MeshNode
{
    const Mesh* mesh = nullptr; // nullptr이면 그리지 않고 자식에게 관절만 전달한다.
    glm::vec3 position{0}, axis{0,0,1}, pivot{0};
    float degrees = 0;
    glm::vec3 shapeCenter{0}, shapeSize{1};
    glm::vec4 color{1};
    std::vector<MeshNode> children;
};

/*
 * [기능] 점의 좌표를 다른 좌표계로 옮긴다. 위치 이동도 적용한다.
 * [사용 상황] 손의 월드 위치, 충돌 검사점, 총구가 있는 위치를 찾을 때 사용한다.
 * [매개변수] matrix는 affine 변환 행렬, point는 변환 전 좌표(장면 단위)다.
 * [반환값] 변환된 점의 xyz 좌표다.
 * [사용 예시] glm::vec3 hand = TransformPoint(handWorld, {0,0,0});
 * [주의사항] vec4의 w가 1이다. 원근 투영의 w 나눗셈은 이 함수에서 처리하지 않는다.
 * [관련 실습] 18번 달의 중심, 19번 포신 끝, 24번 상자 시점, 계층 로봇 손끝
 */
glm::vec3 TransformPoint(const glm::mat4& matrix, glm::vec3 point)
{
    return glm::vec3(matrix * glm::vec4(point,1));
}

/*
 * [기능] 방향이나 이동량을 다른 좌표계로 옮긴다. 회전과 배율이 적용된다.
 * [사용 상황] 캐릭터가 바라보는 축이나 움직일 방향을 월드 좌표계로 바꿀 때 사용한다.
 * [매개변수] matrix는 affine 변환 행렬, direction은 방향 또는 이동량(장면 단위)이다.
 * [반환값] 변환된 방향이나 이동량이다. 입력과 길이가 다를 수 있다.
 * [사용 예시] glm::vec3 up = TransformDirection(bodyWorld, {0,1,0});
 * [주의사항] vec4의 w가 0이라 위치 이동이 빠진다. 표면 법선은 역전치 행렬을 사용한다.
 * [관련 실습] 19번 포신 방향, 24번 상자 시점의 위쪽 방향, 계층 로봇의 관절 표시
 */
glm::vec3 TransformDirection(const glm::mat4& matrix, glm::vec3 direction)
{
    return glm::vec3(matrix * glm::vec4(direction,0));
}

/*
 * [기능] 현재 관절의 좌표를 월드로 옮기는 행렬을 만든다.
 * [사용 상황] 몸통이 돌아갈 때 팔꿈치와 손도 같이 돌아가게 할 때 사용한다.
 * [매개변수] node는 현재 관절, parentWorld는 바로 위 관절의 월드 행렬이다.
 *             node.position과 node.pivot은 장면 단위, node.degrees는 도 단위다.
 * [반환값] 자식 관절에 그대로 넘길 4×4 월드 행렬이다.
 * [사용 예시] glm::mat4 elbowWorld = NodeWorld(elbow, NodeWorld(shoulder, bodyWorld));
 * [주의사항] parentWorld * T(position) * T(pivot) * R * T(-pivot) 순으로 곱한다.
 *            가장 오른쪽부터 점에 적용된다. 루트는 parentWorld를 생략한다.
 *            현재 도형의 중심과 크기는 NodeMeshWorld에서 적용한다.
 * [관련 실습] 18번 행성→달, 19번 탱크→포탑→포신, 23번 로봇, 24번 트럭·상자
 */
glm::mat4 NodeWorld(const MeshNode& node, const glm::mat4& parentWorld = glm::mat4(1))
{
    return parentWorld * MakeModelMatrix(node.position) * RotateAround(node.pivot,node.degrees,node.axis);
}

/*
 * [기능] 현재 노드의 도형을 관절에서 얼마나 옮기고 크게 그릴지 반영한다.
 * [사용 상황] 어깨를 회전 중심으로 두고 긴 팔 모양을 어깨 아래에 그릴 때 사용한다.
 * [매개변수] node는 형상 중심(장면 단위)과 축별 배율을 가진 관절, world는 NodeWorld 결과다.
 * [반환값] 현재 도형 하나를 DrawMesh에 넘길 4×4 모델 행렬이다.
 * [사용 예시] glm::mat4 model = NodeMeshWorld(shoulder, shoulderWorld);
 * [주의사항] world * T(shapeCenter) * S(shapeSize)다. 자식에는 world를 넘긴다.
 *            DrawMesh에서 역행렬을 계산하므로 shapeSize의 각 축은 0이 아니어야 한다.
 * [관련 실습] 19번 포탑과 포신, 23번 로봇의 팔 길이와 관절 간격 분리
 */
glm::mat4 NodeMeshWorld(const MeshNode& node, const glm::mat4& world)
{
    return world * MakeModelMatrix(node.shapeCenter,0,{0,1,0},node.shapeSize);
}

/*
 * [기능] 부모에서 시작해 모든 자식의 메시를 차례로 그린다.
 * [사용 상황] 로봇, 굴착기, 캐릭터처럼 연결된 여러 부품을 한 번에 그릴 때 사용한다.
 * [매개변수] program은 현재 활성화된 셰이더, node는 시작 관절, parentWorld는 상위 관절 행렬이다.
 * [반환값] 없음. 각 노드의 메시를 현재 프레임에 그린다.
 * [사용 예시] glUseProgram(program); DrawMeshTree(program, body);
 * [주의사항] 호출 전에 뷰와 투영을 설정한다. children에는 루트부터 보이는 가지를 넣는다.
 *            메시가 없는 노드도 자식에게 관절 위치와 회전을 넘긴다. Mesh는 Scene에서 한 번 정리한다.
 * [관련 실습] 18번 행성→달, 19번 탱크→포탑→포신, 23번 로봇, 24번 트럭·상자
 */
void DrawMeshTree(GLuint program, const MeshNode& node, const glm::mat4& parentWorld = glm::mat4(1))
{
    glm::mat4 world = NodeWorld(node,parentWorld);
    if (node.mesh) DrawMesh(program,*node.mesh,NodeMeshWorld(node,world),node.color);
    for (const MeshNode& child : node.children) DrawMeshTree(program,child,world);
}

/*
 * [기능] 카메라와 카메라가 보는 점을 같은 방향으로 옮긴다.
 * [사용 상황] 장면을 좌우로 훑거나 부품을 따라가는 카메라 위치를 조금 옮길 때 사용한다.
 * [매개변수] eye는 카메라 위치, target은 바라볼 점, offset은 월드 이동량이다. 모두 장면 단위다.
 * [반환값] 없음. 참조로 받은 eye와 target을 바꾼다.
 * [사용 예시] MoveCamera(eye, target, {1,0,0}); SetCamera(program, eye, target);
 * [주의사항] 바라보는 방향은 유지된다. 카메라 기준 이동량이 있다면 월드 방향으로 변환해서 넘긴다.
 * [관련 실습] 24번 상자 시점 응용, 계층 로봇의 카메라 이동
 */
void MoveCamera(glm::vec3& eye, glm::vec3& target, glm::vec3 offset)
{
    eye += offset;
    target += offset;
}

/*
 * [기능] 노드의 색을 바꾼다. includeChildren이 true이면 자식과 손자도 바꾼다.
 * [사용 상황] 선택한 부품이나 연결된 부품 가지 전체를 눈에 띄게 표시할 때 사용한다.
 * [매개변수] node는 바꿀 노드, color는 0~1 범위의 RGBA, includeChildren은 하위 적용 여부다.
 * [반환값] 없음. node.color와 선택한 하위 노드들의 color가 바뀐다.
 * [사용 예시] SetNodeColor(shoulder, {1,0.5f,0.2f,1}, true);
 * [주의사항] 같은 Mesh를 공유하는 다른 노드는 각자의 색을 유지한다. 반투명에는 블렌딩 설정이 필요하다.
 * [관련 실습] 19번 탱크 부품, 23번 로봇 부품 색상 응용
 */
void SetNodeColor(MeshNode& node, glm::vec4 color, bool includeChildren = false)
{
    node.color = color;
    if (includeChildren)
        for (MeshNode& child : node.children) SetNodeColor(child,color,true);
}

/*
 * [기능] 지정한 배경색으로 화면을 지우고, 이전 깊이 정보도 지운다.
 * [사용 상황] 장면이나 모드마다 다른 배경색으로 새 프레임을 시작할 때 사용한다.
 * [매개변수] color는 0~1 범위의 RGBA다.
 * [반환값] 없음. 현재 프레임 버퍼의 색과 깊이 버퍼를 지운다.
 * [사용 예시] ClearBackground({0.07f,0.10f,0.15f,1});
 * [주의사항] OpenGL 컨텍스트가 필요하다. 매 프레임 물체를 그리기 전에 호출한다.
 *            전체 화면을 지우려면 색/깊이 쓰기를 허용하고 scissor를 끈 상태로 호출한다.
 * [관련 실습] 21~24번 OpenGL 장면 및 계층 로봇의 배경 변경
 */
void ClearBackground(glm::vec4 color)
{
    glClearColor(color.r,color.g,color.b,color.a);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
}

constexpr float upperArmLength = 0.76f, forearmLength = 0.67f;
constexpr std::array<float,5> robotRestAngles{0,-28,54,28,-54};
constexpr const char* robotJoints[] = {"Body","Left shoulder","Left elbow","Right shoulder","Right elbow"};
const glm::vec4 robotLeftHandColor{1,0.82f,0.23f,1};
const glm::vec4 robotBackgrounds[] = {{0.07f,0.10f,0.15f,1},{0.25f,0.10f,0.18f,1},{0.10f,0.25f,0.23f,1}};
const glm::vec4 robotPaints[] = {{0.84f,0.42f,0.89f,1},{0.39f,0.90f,0.62f,1},{0.93f,0.58f,0.29f,1}};

// 기준 큐브의 중심은 0이다. 팔은 관절 기준 아래쪽에 배치해서 윗끝이 관절에 붙는다.
MeshNode MakeRobot(const Mesh& cube)
{
    auto part = [&](glm::vec3 position, glm::vec3 center, glm::vec3 size, glm::vec4 color)
    {
        MeshNode node;
        node.mesh = &cube;
        node.position = position;
        node.shapeCenter = center;
        node.shapeSize = size;
        node.color = color;
        return node;
    };
    MeshNode body = part({0,1.45f,0},{0,0.51f,0},{1.02f,1.10f,0.57f},{0.56f,0.66f,0.82f,1});
    body.axis = {0,1,0};
    for (float side : {-1.0f,1.0f})
    {
        glm::vec4 color = side < 0 ? glm::vec4(0.21f,0.70f,0.97f,1) : glm::vec4(0.98f,0.47f,0.36f,1);
        MeshNode shoulder = part({side*0.68f,0.89f,0},{0,-upperArmLength/2,0},
            {0.29f,upperArmLength,0.32f},color);
        MeshNode elbow = part({0,-upperArmLength,0},{0,-forearmLength/2,0},
            {0.24f,forearmLength,0.28f},color);
        elbow.children.push_back(part({0,-forearmLength,0},{0,-0.12f,0},{0.27f,0.24f,0.29f},
            side < 0 ? robotLeftHandColor : glm::vec4(0.98f,0.66f,0.47f,1)));
        shoulder.children.push_back(elbow);
        body.children.push_back(shoulder);
    }
    body.children.push_back(part({0,1.16f,0},{0,0.27f,0},{0.66f,0.53f,0.54f},{0.71f,0.80f,0.92f,1}));
    for (float side : {-1.0f,1.0f})
    {
        MeshNode leg = part({side*0.30f,0,0},{0,-0.61f,0},{0.33f,1.22f,0.39f},{0.32f,0.40f,0.55f,1});
        leg.children.push_back(part({0,-1.22f,0},{0,-0.11f,0.08f},{0.41f,0.22f,0.58f},{0.41f,0.50f,0.65f,1}));
        body.children.push_back(leg);
    }
    return body;
}

// 이 예제의 키 선택 순서에 맞춘다. 트리가 완성된 다음 참조를 얻는다.
std::array<MeshNode*,5> RobotJointNodes(MeshNode& body)
{
    MeshNode& left = body.children[0];
    MeshNode& right = body.children[1];
    return {&body,&left,&left.children[0],&right,&right.children[0]};
}

/*
 * [기능] 시간이 흐르면 시작값에서 끝값까지 갔다가 같은 속도로 돌아온다.
 * [사용 상황] 로봇 팔 흔들기, 왕복 발판, 순찰하는 물체를 만들 때 사용한다.
 * [매개변수] seconds는 누적 시간(초), oneWay는 편도 시간(초)이다.
 *             start와 end는 양끝 값이다. 각도라면 둘 다 도, 위치라면 둘 다 장면 단위다.
 * [반환값] 현재 값이다. oneWay가 0 이하라면 시작값을 반환한다.
 * [사용 예시] shoulder.degrees = PingPong(glfwGetTime(), 0.9, 15, 55);
 * [주의사항] 한 바퀴의 시간은 2 * oneWay다. 양끝에서 방향을 즉시 뒤집는다.
 * [관련 실습] 23번 로봇 팔 움직임 응용, 왕복 발판
 */
float PingPong(double seconds, double oneWay, float start, float end)
{
    if (oneWay <= 0) return start;
    double cycle = std::fmod(seconds, 2 * oneWay);
    if (cycle < 0) cycle += 2 * oneWay;
    double ratio = 1 - std::abs(1 - cycle/oneWay);
    return std::lerp(start,end,static_cast<float>(ratio));
}

// 순서는 몸통, 왼쪽 어깨/팔꿈치, 오른쪽 어깨/팔꿈치다. 아래를 향하는 팔의 각도는 도 단위다.
void PoseRobot(const std::array<MeshNode*,5>& joints, const std::array<float,5>& angles)
{
    for (size_t i = 0; i < joints.size(); ++i) joints[i]->degrees = angles[i];
}

// 선택한 관절을 루트부터 찾아 부모의 관절 월드 행렬만 넘긴다.
glm::mat4 SelectedJointWorld(const std::array<MeshNode*,5>& joints, size_t selected)
{
    glm::mat4 body = NodeWorld(*joints[0]);
    if (selected == 0) return body;
    size_t shoulder = selected < 3 ? 1 : 3;
    glm::mat4 shoulderWorld = NodeWorld(*joints[shoulder],body);
    return selected == shoulder ? shoulderWorld : NodeWorld(*joints[selected],shoulderWorld);
}

// 부품의 위치와 회전을 카메라에 적용한다. 형상 크기가 바뀌어도 카메라 오프셋은 같다.
void DrawRobot(const Scene& scene, const MeshNode& body, const glm::mat4& jointWorld,
    const MeshNode& selected, bool attachedCamera, glm::vec3 cameraOffset, glm::vec4 background, int width, int height)
{
    glViewport(0,0,width,height);
    ClearBackground(background);
    glUseProgram(scene.program);
    glm::vec3 eye{3.2f,2.8f,6.7f}, target{0,1.45f,0}, up{0,1,0};
    if (attachedCamera)
    {
        eye = TransformPoint(jointWorld,{0,1.6f,4.9f});
        target = TransformPoint(jointWorld,{0,-0.35f,0});
        up = TransformDirection(jointWorld,{0,1,0});
        cameraOffset = TransformDirection(jointWorld,cameraOffset);
    }
    MoveCamera(eye,target,cameraOffset);
    SetCamera(scene.program,eye,target,up);
    SetProjection(scene.program,width,height,scene.perspective,2.05f);
    DrawMesh(scene.program,scene.cube,MakeModelMatrix({0,-0.09f,0},0,{0,1,0},{5.1f,0.18f,4}),
        {0.17f,0.23f,0.32f,1});
    DrawMeshTree(scene.program,body);
    glm::vec3 joint = TransformPoint(jointWorld,selected.pivot);
    glm::vec3 front = TransformDirection(jointWorld,{0,0,0.33f});
    DrawMesh(scene.program,scene.sphere,MakeModelMatrix(joint+front,0,{0,1,0},glm::vec3(0.13f)),
        {0.85f,1,0.38f,1});
    glBindVertexArray(0);
}

// 13. 정리 및 실행 -----------------------------------------------------------
// 컨텍스트가 살아 있을 때 GL 번호를 먼저 삭제하고 마지막에 창을 제거한다.
void Cleanup(Scene& s)
{
    for (Mesh* mesh : {&s.cube,&s.sphere,&s.plane,&s.obj})
    {
        glDeleteBuffers(1,&mesh->ebo);
        glDeleteBuffers(1,&mesh->vbo);
        glDeleteVertexArrays(1,&mesh->vao);
        *mesh = {};
    }
    glDeleteTextures(1,&s.texture);
    glUseProgram(0);
    glDeleteProgram(s.program);
    glfwDestroyWindow(s.window);
    glfwTerminate();
}

// 손으로 계산한 좌표와 비교해서 행렬 곱셈 순서가 의도대로인지 확인한다.
bool CheckHierarchyLogic()
{
    MeshNode parent, child, grandchild;
    parent.position = {2,0,0};
    parent.degrees = 90;
    child.position = {1,0,0};
    child.degrees = 90;
    grandchild.position = {1,0,0};
    auto samePoint = [](glm::vec3 actual, glm::vec3 expected) { return glm::length(actual-expected) < 1e-4f; };
    auto tip = [&] { return TransformPoint(NodeWorld(grandchild,NodeWorld(child,NodeWorld(parent))),{0,0,0}); };
    if (!samePoint(tip(),{1,1,0})) return false;
    parent.shapeSize = {4,2,3};
    parent.shapeCenter = {5,0,0};
    glm::mat4 world = NodeWorld(parent);
    if (!samePoint(tip(),{1,1,0}) || !samePoint(TransformPoint(NodeMeshWorld(parent,world),{1,0,0}),{2,9,0})) return false;
    child.pivot = {0.5f,0,0};
    glm::mat4 childWorld = NodeWorld(child,world);
    if (!samePoint(TransformPoint(childWorld,child.pivot),{2,1.5f,0}) || !samePoint(tip(),{1.5f,1.5f,0})) return false;
    if (!samePoint(TransformDirection(NodeWorld(grandchild,childWorld),{1,0,0}),{-1,0,0})) return false;
    if (!samePoint(TransformPoint(childWorld,{0,0,4.9f})-TransformPoint(childWorld,{0,0,0}),{0,0,4.9f})) return false;
    glm::vec3 eye{0,2,5}, target{0,1,0};
    MoveCamera(eye,target,{2,0,-1});
    if (!samePoint(eye,{2,2,4}) || !samePoint(target,{2,1,-1})) return false;
    parent.children = {child};
    parent.children[0].children = {grandchild};
    SetNodeColor(parent,robotPaints[0]);
    if (parent.color != robotPaints[0] || parent.children[0].color != child.color) return false;
    SetNodeColor(parent,robotPaints[1],true);
    if (parent.children[0].color != robotPaints[1] || parent.children[0].children[0].color != robotPaints[1]) return false;
    return PingPong(0,1,0,10) == 0 && PingPong(1,1,0,10) == 10 &&
        PingPong(1.5,1,0,10) == 5 && PingPong(2,1,0,10) == 0;
}

// 지정한 색이 찍힌 픽셀들의 화면 중심이다. 해당 색을 찾지 못하면 (-1,-1)이다.
glm::vec2 RobotColorCenter(int width, int height, glm::vec4 color)
{
    std::vector<unsigned char> pixels(static_cast<size_t>(width)*height*4);
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    glm::ivec3 expected = glm::ivec3(glm::round(glm::vec3(color)*255.0f));
    glm::vec2 sum(0);
    int count = 0;
    for (size_t i = 0; i < pixels.size(); i += 4)
    {
        if (std::abs(int(pixels[i])-expected.r) > 2 || std::abs(int(pixels[i+1])-expected.g) > 2 ||
            std::abs(int(pixels[i+2])-expected.b) > 2) continue;
        sum += glm::vec2((i/4)%width,(i/4)/width);
        ++count;
    }
    return count ? sum/static_cast<float>(count) : glm::vec2(-1);
}

int RunHierarchy(bool test)
{
    if (!test)
    {
        SetConsoleOutputCP(CP_UTF8);
        Log("계층 로봇 | 1 몸통 / 2 왼쪽 어깨 / 3 왼쪽 팔꿈치 / 4 오른쪽 어깨 / 5 오른쪽 팔꿈치");
        Log("좌우 방향키 각도 조절 / Space 자동 왕복 / R 자세 초기화 / C 관절 카메라 / P 투영 전환 / Q·Esc 종료");
        Log("W·A·S·D 카메라 이동 / F 카메라 위치 초기화 / X 부품색 / Shift+X 하위 부품도 같은 색 / B 배경색");
    }
    if (test && !CheckHierarchyLogic()) { Log("FAIL hierarchy transforms"); return 6; }
    Scene scene;
    scene.window = InitOpenGL(!test);
    if (!scene.window) return 1;
    scene.program = CreateShaderProgram(vertexSource,fragmentSource);
    if (!scene.program) { Cleanup(scene); return 2; }
    scene.cube = UploadMesh(CreateCube());
    scene.sphere = UploadMesh(CreateSphere());
    MeshNode robot = MakeRobot(scene.cube);
    auto joints = RobotJointNodes(robot);
    auto angles = robotRestAngles;
    size_t selected = 0, backgroundIndex = 0, paintIndex = 0;
    glm::vec3 cameraOffset(0);
    bool attachedCamera = false, animate = false;
    double previous = glfwGetTime(), animationTime = 0;
    int result = 0;

    auto held = [&](int key) { return glfwGetKey(scene.window,key) == GLFW_PRESS; };
    auto pressed = [&](int key)
    {
        bool down = held(key), first = down && !scene.last[key];
        scene.last[key] = down;
        return first;
    };
    while (!glfwWindowShouldClose(scene.window))
    {
        glfwPollEvents();
        int width = 0, height = 0;
        glfwGetFramebufferSize(scene.window,&width,&height);
        if (width <= 0 || height <= 0) { glfwWaitEventsTimeout(0.016); previous = glfwGetTime(); continue; }
        double now = glfwGetTime();
        float dt = static_cast<float>(std::clamp(now-previous,0.0,0.05));
        previous = now;

        for (size_t i = 0; i < joints.size(); ++i)
            if (pressed(GLFW_KEY_1+static_cast<int>(i))) selected = i;
        if (pressed(GLFW_KEY_C)) attachedCamera = !attachedCamera;
        if (pressed(GLFW_KEY_P)) scene.perspective = !scene.perspective;
        if (pressed(GLFW_KEY_B)) backgroundIndex = (backgroundIndex+1)%std::size(robotBackgrounds);
        if (pressed(GLFW_KEY_X))
        {
            SetNodeColor(*joints[selected],robotPaints[paintIndex],held(GLFW_KEY_LEFT_SHIFT)||held(GLFW_KEY_RIGHT_SHIFT));
            paintIndex = (paintIndex+1)%std::size(robotPaints);
        }
        if (pressed(GLFW_KEY_F)) cameraOffset = glm::vec3(0);
        glm::vec3 cameraMove(int(held(GLFW_KEY_D))-int(held(GLFW_KEY_A)),
            int(held(GLFW_KEY_W))-int(held(GLFW_KEY_S)),0);
        cameraOffset += cameraMove*(1.7f*dt);
        if (pressed(GLFW_KEY_SPACE)) { animate = !animate; animationTime = 0; }
        if (pressed(GLFW_KEY_R)) { angles = robotRestAngles; animate = false; }
        if (held(GLFW_KEY_Q) || held(GLFW_KEY_ESCAPE)) break;
        int turn = int(held(GLFW_KEY_RIGHT))-int(held(GLFW_KEY_LEFT));
        if (turn)
        {
            animate = false;
            angles[selected] = std::remainder(angles[selected]+turn*95.0f*dt,360.0f);
        }
        if (animate)
        {
            animationTime += dt;
            float swing = PingPong(animationTime,0.85,0,30);
            angles[1] = robotRestAngles[1]-swing;
            angles[2] = robotRestAngles[2]+swing/2;
            angles[3] = robotRestAngles[3]+swing;
            angles[4] = robotRestAngles[4]-swing/2;
        }
        PoseRobot(joints,angles);
        DrawRobot(scene,robot,SelectedJointWorld(joints,selected),*joints[selected],
            attachedCamera,cameraOffset,robotBackgrounds[backgroundIndex],width,height);
        if (test)
        {
            glm::vec2 before = RobotColorCenter(width,height,robotLeftHandColor);
            angles[1] = -60;
            angles[2] = 20;
            PoseRobot(joints,angles);
            glm::mat4 elbowWorld = SelectedJointWorld(joints,2);
            DrawRobot(scene,robot,elbowWorld,*joints[2],false,{0,0,0},robotBackgrounds[0],width,height);
            glm::vec2 after = RobotColorCenter(width,height,robotLeftHandColor);
            SetNodeColor(robot,robotPaints[0]);
            DrawRobot(scene,robot,elbowWorld,*joints[2],false,{0.6f,0,0},robotBackgrounds[1],width,height);
            glm::vec2 moved = RobotColorCenter(width,height,robotLeftHandColor);
            bool colorsDrawn = RobotColorCenter(width,height,robotPaints[0]).x >= 0 &&
                RobotColorCenter(width,height,robotBackgrounds[1]).x >= 0;
            scene.perspective = false;
            DrawRobot(scene,robot,elbowWorld,*joints[2],true,{0,0,0},robotBackgrounds[0],width,height);
            glm::vec2 attached = RobotColorCenter(width,height,robotLeftHandColor);
            bool pass = before.x >= 0 && after.x >= 0 && moved.x >= 0 && attached.x >= 0 && colorsDrawn &&
                glm::length(after-before) > 20 && glm::length(moved-after) > 20 && glGetError() == GL_NO_ERROR;
            Log(pass ? "PASS hierarchy: two poses, joint camera, camera move, part color, background" : "FAIL hierarchy rendering");
            result = pass ? 0 : 7;
            break;
        }
        std::string title = "Hierarchy | " + std::string(robotJoints[selected]) + " " +
            std::to_string(static_cast<int>(angles[selected])) + " deg | " +
            (attachedCamera ? "Joint camera" : "World camera");
        glfwSetWindowTitle(scene.window,title.c_str());
        glfwSwapBuffers(scene.window);
    }
    Cleanup(scene);
    return result;
}

// 장애물을 피하는 전체 경로와 충돌·재시작을 실제 게임 갱신 함수로 확인한다.
bool CheckRunnerLogic()
{
    Runner player;
    AdvanceRunner(player, 0, true, 1.0);
    if (player.distance != 0 || player.race != Race::Ready) return false;
    StartRace(player);
    for (int i = 0; i < 200 && player.race == Race::Running; ++i)
        AdvanceRunner(player, 0, false, 1.0 / 60.0);
    if (player.race != Race::Hit || player.distance >= 8.0f) return false;
    StartRace(player);
    if (!player.grounded || player.x != 0 || player.distance != 0) return false;
    bool airborne = false, landed = false;
    size_t jumpIndex = 0;
    constexpr float jumps[] = {5.6f, 26.6f, 40.6f};
    for (int frame = 0; frame < 1200 && player.race == Race::Running; ++frame)
    {
        float at = player.distance;
        bool jump = jumpIndex < std::size(jumps) && at >= jumps[jumpIndex];
        if (jump) ++jumpIndex;
        float targetX = 0;
        if (at >= 11 && at < 17) targetX = 1.65f;
        if (at >= 17 && at < 24) targetX = -1.65f;
        if (at >= 32 && at < 38) targetX = 1.85f;
        if (at >= 46) targetX = 1.65f;
        int move = targetX - player.x > 0.08f ? 1 : player.x - targetX > 0.08f ? -1 : 0;
        AdvanceRunner(player, move, jump, 1.0 / 60.0);
        airborne |= !player.grounded;
        landed |= airborne && player.grounded;
    }
    if (!airborne || !landed || player.race != Race::Finished ||
        std::abs(player.seconds - finishDistance / runSpeed) > 0.02f) return false;

    Runner fast, slow;
    StartRace(fast);
    StartRace(slow);
    for (int i = 0; i < 30; ++i) AdvanceRunner(slow, 1, i == 0, 1.0 / 30.0);
    for (int i = 0; i < 144; ++i) AdvanceRunner(fast, 1, i == 0, 1.0 / 144.0);
    return slow.distance == fast.distance && slow.x == fast.x &&
        slow.feet == fast.feet && slow.grounded && fast.grounded;
}

// 시험용 검사에서 선수 색을 찾는다. 화면 중앙이 트랙과 겹친다고 가정하지 않는다.
bool RunnerFrameVisible(int width, int height)
{
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 4);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    for (size_t i = 0; i < pixels.size(); i += 4)
        if (std::abs(int(pixels[i]) - 84) <= 2 && std::abs(int(pixels[i+1]) - 230) <= 2 &&
            std::abs(int(pixels[i+2]) - 245) <= 2) return true;
    return false;
}

// 자동 검사는 창을 숨기고 같은 렌더링 경로를 두 투영 방식에서 실행한다.
int Run(bool test, const std::filesystem::path& modelPath,
        const std::filesystem::path& texturePath, bool runnerMode)
{
    if (!test)
    {
        SetConsoleOutputCP(CP_UTF8);
        if (runnerMode)
        {
            Log("장애물 달리기 연습 | Enter 시작 / R 재시작 / A·D 또는 좌우 방향키 이동 / Space 점프");
            Log("낮은 노란 장애물은 점프, 높은 빨간 장애물은 빈 쪽으로 피하세요. P 투영 / Q 또는 Esc 종료");
        }
        else
        {
            Log("조작 키 | 방향키 이동 / +/- 크기 / 왼쪽 마우스 드래그 시점 / Space 자전");
            Log("P 투영 / T 텍스처 / B 반투명 / C 컬링 / N 법선 / Q 또는 Esc 종료");
        }
    }
    Scene s;
    s.window = InitOpenGL(!test);
    if (!s.window) return 1;
    s.program = CreateShaderProgram(vertexSource,fragmentSource);
    if (!s.program) { Cleanup(s); return 2; }
    s.cube = UploadMesh(CreateCube());
    s.sphere = UploadMesh(CreateSphere());
    s.plane = UploadMesh(CreatePlane());
    if (!modelPath.empty())
    {
        std::error_code pathError;
        const auto absolutePath = std::filesystem::absolute(modelPath, pathError);
        const auto utf8 = (pathError ? modelPath : absolutePath).u8string();
        Log("OBJ 경로: " + std::string(reinterpret_cast<const char*>(utf8.data()), utf8.size()));
        std::string error;
        // 파일이 없거나 열 수 없어도 로더의 오류를 콘솔에 표시한다.
        auto data = LoadOBJ(modelPath, error);
        if (error.empty())
        {
            s.obj = UploadMesh(data);
            if (runnerMode && s.obj.count)
            {
                // 모델링한 비율은 유지하면서 충돌 상자 안에 맞춘다.
                glm::vec3 low = data.vertices.front().position, high = low;
                for (const Vertex& vertex : data.vertices)
                {
                    low = glm::min(low, vertex.position);
                    high = glm::max(high, vertex.position);
                }
                glm::vec3 size = glm::max(high - low, glm::vec3(0.0001f));
                s.runnerObjScale = std::min({2 * playerHalfWidth / size.x,
                    playerHeight / size.y, 2 * playerHalfDepth / size.z});
                s.runnerObjMinY = low.y;
            }
        }
        else Log("OBJ 읽기 실패 (" + error + "). 기본 도형을 표시합니다.");
    }
    s.texture = texturePath.empty() ? 0 : LoadImageTexture(texturePath);
    bool imageLoaded = s.texture != 0;
    if (!imageLoaded)
    {
        if (!texturePath.empty()) Log("Texture: using the generated checker.");
        s.texture = CreateCheckerTexture();
    }
    Log(std::string("OpenGL ") + reinterpret_cast<const char*>(glGetString(GL_VERSION)) +
        (s.obj.count ? " / OBJ loaded" : " / built-in OBJ fallback") +
        (imageLoaded ? " / image loaded" : " / checker"));
    if (test && ((!modelPath.empty() && !s.obj.count) ||
                 (!texturePath.empty() && !imageLoaded) || glGetError() != GL_NO_ERROR))
    {
        Cleanup(s);
        return 3;
    }

    double previous = glfwGetTime();
    int rendered = 0;
    int result = 0;
    Runner player;
    if (runnerMode && test)
    {
        if (!CheckRunnerLogic())
        {
            Cleanup(s);
            return 6;
        }
        Log("Runner logic: restart, hit, jump, landing, finish, 30/144 FPS passed.");
        StartRace(player);
    }
    if (runnerMode) UpdateRunnerTitle(s.window, player);
    double titleTime = previous;
    while (!glfwWindowShouldClose(s.window))
    {
        glfwPollEvents();
        double now = glfwGetTime();
        float dt = test ? 1.0f/60 : static_cast<float>(std::clamp(now-previous,0.0,0.05));
        previous = now;
        int width = 0, height = 0;
        glfwGetFramebufferSize(s.window,&width,&height);
        if (!width || !height) { glfwWaitEventsTimeout(0.05); continue; }
        if (runnerMode)
        {
            Race before = player.race;
            if (test)
            {
                s.perspective = rendered == 0;
                AdvanceRunner(player, 0, rendered == 1, 1.0 / 60.0);
            }
            else ProcessRunnerInput(s, player, dt);
            if (!test && (player.race != before || now - titleTime >= 0.1))
            {
                UpdateRunnerTitle(s.window, player);
                titleTime = now;
            }
            DrawRunner(s, player, width, height);
        }
        else
        {
            ProcessInput(s,dt);
            UpdateScene(s,dt);
            if (test && rendered == 1)
            {
                s.perspective = s.textured = s.transparent = s.culling = false;
                s.normals = true;
                s.position.x += 0.3f;
                s.scale = 0.8f;
            }
            RenderScene(s,width,height);
        }
        if (test)
        {
            std::array<unsigned char,4> center{};
            glReadPixels(width/2,height/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,center.data());
            bool visible = runnerMode ? RunnerFrameVisible(width, height) && player.distance > 0
                                      : center[2] > 55 && s.angle > 0;
            if (glGetError() != GL_NO_ERROR || !visible) { result = 4; break; }
            if (++rendered == 2) break;
        }
        glfwSwapBuffers(s.window);
    }
    if (test && rendered != 2 && !result) result = 4;
    Cleanup(s);
    return result;
}

// 14. 시험 도구 · 상자 부착 · 경로 · 발판 착지 · 다중 뷰포트 ----------------------
// 번호는 추가된 순서대로 정해진다. 노드는 추가만 하므로 부모가 바뀌어도 번호가 그대로다.
// 각 노드는 기존 MeshNode를 사용한다. 움직여 연결할 부품은 Add로 각각 등록한다.
class MeshHierarchy
{
    struct Entry
    {
        std::string name;
        MeshNode part;
        int parent;
        glm::mat4 attachment{1};
    };
    std::vector<Entry> entries;

    bool Contains(int index) const { return index >= 0 && static_cast<size_t>(index) < entries.size(); }

public:
    static constexpr int world = -1; // 루트의 부모 또는 Find에서 찾지 못했다는 표시

    /*
     * [기능] 이름과 부품을 등록해 변하지 않는 번호를 만든다.
     * [사용 상황] 트럭·상자처럼 실행 중 연결이 바뀌는 부품을 만들 때 사용한다.
     * [매개변수] name은 고유한 이름, part는 메시와 모델 변환, parent는 부모 번호(world=-1)다.
     * [반환값] 새 노드 번호다. 빈 이름, 중복 이름, 잘못된 부모는 -1이다.
     * [사용 예시] int truck = graph.Add("truck", truckPart); int box = graph.Add("box", boxPart, truck);
     * [주의사항] Mesh의 GPU 자원은 Scene에서 정리한다. 이름으로 찾을 부품은 개별 등록한다.
     * [관련 실습] 19번 탱크, 24번 트럭·상자
     */
    int Add(std::string_view name, const MeshNode& part, int parent = world)
    {
        if (name.empty() || Find(name) != world || (parent != world && !Contains(parent)) ||
            entries.size() >= static_cast<size_t>(INT_MAX)) return world;
        entries.push_back({std::string(name),part,parent});
        return static_cast<int>(entries.size()-1);
    }

    /*
     * [기능] 이름이 같은 노드 번호를 찾는다.
     * [사용 상황] 상자나 포신의 월드 행렬을 구하기 전에 부품을 찾을 때 사용한다.
     * [매개변수] name은 Add에서 사용한 고유한 이름이다.
     * [반환값] 노드 번호 또는 -1이다.
     * [사용 예시] int box = graph.Find("box");
     * [주의사항] 결과가 -1인지 확인한 후 부모 번호로 사용한다. -1을 부모로 주면 월드에 놓인다.
     * [관련 실습] 19번 포신, 24번 상자 찾기
     */
    int Find(std::string_view name) const
    {
        for (size_t i = 0; i < entries.size(); ++i)
            if (entries[i].name == name) return static_cast<int>(i);
        return world;
    }

    /*
     * [기능] 특정 관절의 월드 행렬을 구한다.
     * [사용 상황] 집은 상자의 위치나 포신 끝을 월드에서 찾을 때 사용한다.
     * [매개변수] index는 등록된 번호다. world(-1)는 장면 좌표계를 뜻한다.
     * [반환값] 관절 월드 행렬이다. world는 단위 행렬, 틀린 번호는 std::nullopt다.
     * [사용 예시] if (auto m = graph.WorldMatrix(box)) { glm::vec3 center = TransformPoint(*m, {0,0,0}); }
     * [주의사항] 가장 가까운 부모부터 왼쪽에 곱한다. 형상의 shapeSize는 전달되지 않는다.
     * [관련 실습] 18번 달, 19번 포신, 24번 상자 시점
     */
    std::optional<glm::mat4> WorldMatrix(int index) const
    {
        if (index != world && !Contains(index)) return std::nullopt;
        glm::mat4 result(1);
        for (; index != world; index = entries[index].parent)
        {
            const Entry& entry = entries[index];
            result = (entry.attachment * NodeWorld(entry.part)) * result;
        }
        return result;
    }

    /*
     * [기능] 부품의 로컬 위치나 각도를 편집할 수 있게 부품을 가져온다.
     * [사용 상황] 트럭을 옮기거나 포신 각도를 바꿀 때 사용한다.
     * [매개변수] index는 Add에서 받은 번호다.
     * [반환값] MeshNode의 주소다. 틀린 번호면 nullptr이다.
     * [사용 예시] if (auto* truck = graph.Part(truckId)) truck->position.x += 1;
     * [주의사항] 다음 Add가 저장 공간을 옮길 수 있다. 나중에 쓸 때는 번호로 다시 찾는다.
     * [관련 실습] 19번 포신 회전, 24번 트럭 이동
     */
    MeshNode* Part(int index) { return Contains(index) ? &entries[index].part : nullptr; }

    /*
     * [기능] 부품의 월드 자세를 유지한 채 부모를 바꾼다. 자식들도 함께 따라간다.
     * [사용 상황] 트럭이 상자를 들어 함께 움직이고, 놓으면 그 자리에 남게 할 때 사용한다.
     * [매개변수] index는 옮길 노드, newParent는 새 부모 번호다. 놓으려면 world(-1)를 준다.
     * [반환값] 성공하면 true, 잘못된 번호나 순환 연결이면 false다.
     * [사용 예시] graph.ReparentKeepWorld(box, truck); graph.ReparentKeepWorld(box, MeshHierarchy::world);
     * [주의사항] 새 연결 보정 = inverse(새 부모 월드) * 이전 부모 월드 * 이전 연결 보정이다.
     *            자신이나 자기 자손을 새 부모로 삼을 수 없다. 노드 번호는 유지된다.
     * [관련 실습] 24번 트럭·상자 연결과 분리
     */
    bool ReparentKeepWorld(int index, int newParent)
    {
        if (!Contains(index) || (newParent != world && !Contains(newParent))) return false;
        for (int ancestor = newParent; ancestor != world; ancestor = entries[ancestor].parent)
            if (ancestor == index) return false;
        Entry& entry = entries[index];
        if (entry.parent == newParent) return true;
        entry.attachment = glm::inverse(*WorldMatrix(newParent)) * *WorldMatrix(entry.parent) * entry.attachment;
        entry.parent = newParent;
        return true;
    }

    /*
     * [기능] 등록된 모든 부품을 현재 뷰에 그린다.
     * [사용 상황] 여러 뷰포트에 같은 트럭·상자를 그릴 때 반복 호출한다.
     * [매개변수] program은 활성화한 셰이더 번호다.
     * [반환값] 없음. 현재 프레임 버퍼에 부품을 그린다.
     * [사용 예시] glUseProgram(program); graph.Draw(program);
     * [주의사항] 뷰와 투영을 먼저 설정한다. Part의 children도 그려지므로 같은 부품을 중복 등록하지 않는다.
     * [관련 실습] 19번 탱크, 24번 트럭·상자, 다중 뷰포트 예제
     */
    void Draw(GLuint program) const
    {
        for (const Entry& entry : entries)
            DrawMeshTree(program,entry.part,*WorldMatrix(entry.parent)*entry.attachment);
    }
};

struct PathSample { glm::vec3 position, direction; };

/*
 * [기능] 경로의 모든 직선 구간 길이를 더한다.
 * [사용 상황] 이동 종료 거리나 반복 주기를 구할 때 사용한다.
 * [매개변수] points는 이동 순서대로 놓인 점들이다. 각 좌표는 장면 단위다.
 * [반환값] 전체 길이(장면 단위)다. 점이 0~1개면 0이다.
 * [사용 예시] float length = PathLength(route);
 * [주의사항] 닫힌 경로가 필요하면 마지막에 첫 점을 한 번 더 넣는다.
 * [관련 실습] 20번 ㄱ자 컨베이어 응용, 차량 경로 예제
 */
float PathLength(std::span<const glm::vec3> points)
{
    float length = 0;
    for (size_t i = 1; i < points.size(); ++i) length += glm::length(points[i]-points[i-1]);
    return length;
}

/*
 * [기능] 시작부터 지정한 거리만큼 이동한 위치와 진행 방향을 찾는다.
 * [사용 상황] 길이가 다른 직선 구간에서도 트럭이나 컨베이어 물체가 일정한 속도로 이동하게 한다.
 * [매개변수] points는 순서대로 놓인 경로 점, distance는 시작부터의 거리(장면 단위)다.
 * [반환값] 위치와 길이 1인 방향 벡터다. 이동 구간이 없으면 방향은 (0,0,0), 빈 경로면 nullopt다.
 * [사용 예시] if (auto sample = SamplePath(route, speed * elapsed)) truck.position = sample->position;
 * [주의사항] 범위를 벗어난 거리는 양 끝에서 멈춘다. 모퉁이에서는 다음 구간을 바라본다.
 *            연속으로 같은 점은 건너뛴다. direction은 속도가 아니라 물체가 향할 방향이다.
 * [관련 실습] 20번 ㄱ자 컨베이어 응용, 24번 트럭 이동 응용
 */
std::optional<PathSample> SamplePath(std::span<const glm::vec3> points, float distance)
{
    if (points.empty()) return std::nullopt;
    PathSample sample{points.front(),glm::vec3(0)};
    distance = std::max(distance,0.0f);
    for (size_t i = 1; i < points.size(); ++i)
    {
        glm::vec3 segment = points[i]-points[i-1];
        float length = glm::length(segment);
        if (length == 0) continue;
        sample.direction = segment/length;
        if (distance < length)
        {
            sample.position = points[i-1]+sample.direction*distance;
            return sample;
        }
        distance -= length;
        sample.position = points[i];
    }
    return sample;
}

struct PlatformTop { float minX, maxX, minZ, maxZ, y; };

/*
 * [기능] 내려가는 발이 처음 만나는 발판 윗면의 위치를 찾는다.
 * [사용 상황] 점프한 캐릭터가 발판이나 바닥 위에 착지하게 할 때 사용한다.
 * [매개변수] from과 to는 이전 발 위치와 이번 이동 후보, tops는 발판 윗면의 XZ 범위와 Y 높이다.
 *             좌표와 크기는 모두 장면 단위다.
 * [반환값] 이동 중 가장 먼저 닿은 발 위치다. 위로 가거나 윗면을 가로지르지 않으면 nullopt다.
 * [사용 예시] if (auto hit = FindLanding(oldFeet, nextFeet, platforms)) { feet = *hit; velocityY = 0; }
 * [주의사항] 윗면을 통과하는 순간의 XZ 좌표를 검사한다. 발 중심 한 점을 사용한다.
 *            착지하면 호출한 곳에서 수직 속도를 0으로 만들고 바닥에 닿았다고 기록한다.
 * [관련 실습] 23번 로봇과 장애물 위 착지
 */
std::optional<glm::vec3> FindLanding(glm::vec3 from, glm::vec3 to, std::span<const PlatformTop> tops)
{
    if (to.y >= from.y) return std::nullopt;
    std::optional<glm::vec3> first;
    for (const PlatformTop& top : tops)
    {
        if (top.y > from.y || top.y < to.y || (first && top.y <= first->y)) continue;
        float fraction = (from.y-top.y)/(from.y-to.y);
        glm::vec3 hit = glm::mix(from,to,fraction);
        if (hit.x >= top.minX && hit.x <= top.maxX && hit.z >= top.minZ && hit.z <= top.maxZ)
            first = glm::vec3(hit.x,top.y,hit.z);
    }
    return first;
}

struct ViewRect { int x, y, width, height; };

/*
 * [기능] 화면을 왼쪽 큰 칸, 오른쪽 위 칸, 오른쪽 아래 칸으로 나눈다.
 * [사용 상황] 같은 장면을 원근·정면·평면(위에서 보기)으로 동시에 볼 때 사용한다.
 * [매개변수] width와 height는 GLFW 프레임 버퍼의 가로·세로 픽셀 수다.
 * [반환값] 왼쪽, 오른쪽 위, 오른쪽 아래 순서의 사각형 세 개다.
 * [사용 예시] auto views = SplitThreeViews(width, height);
 * [주의사항] 좌표 원점은 왼쪽 아래다. 크기가 아주 작으면 너비나 높이가 0인 칸이 생길 수 있다.
 * [관련 실습] 24번 카메라 응용, 시험 도구 다중 뷰포트
 */
std::array<ViewRect,3> SplitThreeViews(int width, int height)
{
    int left = width * 3 / 5, bottom = height / 2;
    return {ViewRect{0,0,left,height}, ViewRect{left,bottom,width-left,height-bottom},
        ViewRect{left,0,width-left,bottom}};
}

/*
 * [기능] 한 화면 칸의 배경과 깊이를 지우고 그 칸의 카메라와 투영을 설정한다.
 * [사용 상황] 같은 모델을 여러 각도에서 그리기 직전에 한 칸마다 호출한다.
 * [매개변수] program은 셰이더 번호, area는 픽셀 사각형, background는 RGBA(0~1)다.
 *             eye와 target은 월드 좌표(장면 단위), up은 위쪽 방향이다.
 *             perspective는 원근 여부, extent는 직교 투영에서 세로의 반 길이(장면 단위)다.
 * [반환값] 설정 성공이면 true, 비어 있는 칸이면 false다.
 * [사용 예시] if (BeginView(program, views[0], sky, eye, target, {0,1,0}, true)) graph.Draw(program);
 * [주의사항] 칸을 지울 때만 scissor를 사용하고 끝날 때 끈다. 그리기 전에 깊이 쓰기가 켜져 있어야 한다.
 *            위에서 바로 내려다볼 때는 up에 {0,0,-1}처럼 시선과 평행하지 않은 축을 준다.
 * [관련 실습] 24번 카메라 응용, 시험 도구 다중 뷰포트
 */
bool BeginView(GLuint program, const ViewRect& area, glm::vec4 background,
    glm::vec3 eye, glm::vec3 target, glm::vec3 up, bool perspective, float extent = 3.7f)
{
    if (area.width <= 0 || area.height <= 0) return false;
    glViewport(area.x,area.y,area.width,area.height);
    glEnable(GL_SCISSOR_TEST);
    glScissor(area.x,area.y,area.width,area.height);
    ClearBackground(background);
    glDisable(GL_SCISSOR_TEST);
    glUseProgram(program);
    SetCamera(program,eye,target,up);
    SetProjection(program,area.width,area.height,perspective,extent);
    return true;
}

const std::array<glm::vec3,3> examRoute{{{-3.5f,0.24f,-1.8f},{1.8f,0.24f,-1.8f},{1.8f,0.24f,2.8f}}};
constexpr std::array<PlatformTop,3> examPlatforms{{
    {-6,6,-6,6,0}, {0.12f,1.60f,0.65f,1.95f,0.70f}, {-1.25f,0.12f,0.55f,1.95f,1.18f}}};
const glm::vec4 examCargoColor{1,0.74f,0.19f,1};
const glm::vec4 examBackgrounds[] = {{0.08f,0.12f,0.17f,1},{0.14f,0.09f,0.18f,1},{0.07f,0.17f,0.16f,1}};

struct ExamScene
{
    MeshHierarchy graph;
    glm::vec3 feet{0.86f,0,3.15f};
    float velocityY = 0, distance = 0;
    bool grounded = true, attached = false, moving = false, split = true;
    int cart, cargo;
};

ExamScene MakeExamScene(const Mesh& cube)
{
    ExamScene exam;
    MeshNode cart;
    cart.mesh = &cube;
    cart.position = examRoute.front();
    cart.axis = {0,1,0};
    cart.shapeSize = {1.28f,0.42f,0.78f};
    cart.color = {0.24f,0.65f,0.98f,1};
    exam.cart = exam.graph.Add("cart",cart);
    MeshNode cargo = cart;
    cargo.position.y += 0.43f;
    cargo.shapeSize = {0.49f,0.44f,0.49f};
    cargo.color = examCargoColor;
    exam.cargo = exam.graph.Add("cargo",cargo);
    return exam;
}

void UpdateExamScene(ExamScene& exam, glm::vec3 move, bool jump, float dt)
{
    if (dt <= 0) return;
    if (exam.moving)
    {
        float length = PathLength(examRoute);
        exam.distance = std::min(exam.distance+2.0f*dt,length);
        if (auto sample = SamplePath(examRoute,exam.distance))
        {
            MeshNode& cart = *exam.graph.Part(exam.cart);
            cart.position = sample->position;
            cart.degrees = glm::degrees(std::atan2(-sample->direction.z,sample->direction.x));
        }
        if (exam.distance >= length) exam.moving = false;
    }
    if (jump && exam.grounded) exam.velocityY = 5.65f;
    exam.velocityY -= 10.0f*dt;
    if (glm::dot(move,move) > 1) move = glm::normalize(move);
    glm::vec3 candidate = exam.feet+move*(2.7f*dt)+glm::vec3(0,exam.velocityY*dt,0);
    candidate.x = std::clamp(candidate.x,-5.9f,5.9f);
    candidate.z = std::clamp(candidate.z,-5.9f,5.9f);

    // 발판에서 걸어 나갈 때는 이동이 끝난 위치 아래에 받침이 있는지 확인한다.
    glm::vec3 beforeFall = exam.feet;
    if (exam.grounded && exam.velocityY <= 0)
        beforeFall = {candidate.x,exam.feet.y,candidate.z};
    auto hit = FindLanding(beforeFall,candidate,examPlatforms);
    exam.feet = hit.value_or(candidate);
    exam.grounded = hit.has_value();
    if (hit) exam.velocityY = 0;
}

void DrawExamWorld(const Scene& scene, const ExamScene& exam)
{
    auto box = [&](glm::vec3 center, glm::vec3 size, glm::vec4 color)
    {
        DrawMesh(scene.program,scene.cube,MakeModelMatrix(center,0,{0,1,0},size),color);
    };
    for (const PlatformTop& platform : examPlatforms)
    {
        float bottom = platform.y == 0 ? -0.12f : 0;
        box({(platform.minX+platform.maxX)/2,(platform.y+bottom)/2,(platform.minZ+platform.maxZ)/2},
            {platform.maxX-platform.minX,platform.y-bottom,platform.maxZ-platform.minZ},
            platform.y == 0 ? glm::vec4(0.15f,0.21f,0.24f,1) : glm::vec4(0.35f,0.57f,0.42f,1));
    }
    for (size_t i = 1; i < examRoute.size(); ++i)
    {
        glm::vec3 a = examRoute[i-1], b = examRoute[i], center = (a+b)*0.5f;
        center.y = 0.012f;
        box(center,{std::abs(b.x-a.x)+0.12f,0.022f,std::abs(b.z-a.z)+0.12f},{0.49f,0.56f,0.67f,1});
    }
    exam.graph.Draw(scene.program);
    box(exam.feet+glm::vec3(0,0.36f,0),{0.42f,0.72f,0.42f},{0.38f,0.91f,0.84f,1});
    glBindVertexArray(0);
}

void DrawExamViews(const Scene& scene, const ExamScene& exam, int width, int height)
{
    auto areas = SplitThreeViews(width,height);
    if (!exam.split) areas[0] = {0,0,width,height};
    if (BeginView(scene.program,areas[0],examBackgrounds[0],{7,6,10},{0,0.35f,0},{0,1,0},true))
        DrawExamWorld(scene,exam);
    if (!exam.split) return;
    if (BeginView(scene.program,areas[1],examBackgrounds[1],{0,2.0f,12},{0,2.0f,0},{0,1,0},false,3.6f))
        DrawExamWorld(scene,exam);
    if (BeginView(scene.program,areas[2],examBackgrounds[2],{0,12,0},{0,0,0},{0,0,-1},false,6.5f))
        DrawExamWorld(scene,exam);
}

bool ToggleExamCargo(ExamScene& exam)
{
    int nextParent = exam.attached ? MeshHierarchy::world : exam.cart;
    if (!exam.graph.ReparentKeepWorld(exam.cargo,nextParent)) return false;
    exam.attached = !exam.attached;
    return true;
}

bool CheckExamTools(const Mesh& cube)
{
    auto close = [](glm::vec3 a, glm::vec3 b) { return glm::length(a-b) < 1e-4f; };
    auto same = [](const glm::mat4& a, const glm::mat4& b)
    {
        for (int col = 0; col < 4; ++col)
            if (glm::length(a[col]-b[col]) >= 1e-4f) return false;
        return true;
    };
    MeshHierarchy graph;
    MeshNode part;
    part.position = {2,0,0};
    part.degrees = 27;
    int first = graph.Add("first",part);
    part.position = {1,3,0};
    part.degrees = -43;
    int second = graph.Add("second",part);
    int joint = graph.Add("joint",part,first);
    int tip = graph.Add("tip",part,joint);
    glm::mat4 oldJoint = *graph.WorldMatrix(joint), oldTip = *graph.WorldMatrix(tip);
    if (!graph.ReparentKeepWorld(joint,second) || graph.Find("tip") != tip ||
        !same(oldJoint,*graph.WorldMatrix(joint)) || !same(oldTip,*graph.WorldMatrix(tip))) return false;
    if (graph.ReparentKeepWorld(second,tip) || graph.ReparentKeepWorld(joint,joint) ||
        graph.ReparentKeepWorld(joint,999) || graph.WorldMatrix(999) || graph.Add("first",part) != MeshHierarchy::world ||
        graph.Find("missing") != MeshHierarchy::world || !same(oldTip,*graph.WorldMatrix(tip))) return false;
    graph.Part(second)->position.x += 3;
    glm::mat4 movedTip = *graph.WorldMatrix(tip);
    if (!close(glm::vec3(movedTip[3]-oldTip[3]),{3,0,0}) ||
        !graph.ReparentKeepWorld(joint,MeshHierarchy::world) || !same(movedTip,*graph.WorldMatrix(tip))) return false;
    graph.Part(second)->position.y += 1;
    if (!same(movedTip,*graph.WorldMatrix(tip))) return false;

    const glm::vec3 route[] = {{0,0,0},{3,0,0},{3,0,0},{3,0,4},{3,0,4}};
    auto middle = SamplePath(route,5), corner = SamplePath(route,3), end = SamplePath(route,99), start = SamplePath(route,-2);
    if (PathLength(route) != 7 || SamplePath({},0) || !middle || !corner || !end || !start ||
        !close(middle->position,{3,0,2}) || !close(corner->direction,{0,0,1}) ||
        !close(end->position,{3,0,4}) || !close(end->direction,{0,0,1}) || !close(start->position,{0,0,0}) ||
        !close(SamplePath(std::span(route,1),3)->direction,{0,0,0})) return false;

    const PlatformTop tops[] = {{-3,3,-3,3,0},{0.9f,1.1f,-1,1,2}};
    auto hit = FindLanding({0,3,0},{4,-1,0},tops);
    if (!hit || !close(*hit,{1,2,0}) || FindLanding({1,1,0},{1,3,0},tops) ||
        FindLanding({4,3,4},{5,-2,4},tops) || FindLanding({1,3,0},{1,3,0},tops)) return false;
    auto atTop = FindLanding({1,2,0},{1,1.99f,0},tops);
    if (!atTop || !close(*atTop,{1,2,0})) return false;

    auto panes = SplitThreeViews(1001,721);
    if (panes[0].width+panes[1].width != 1001 || panes[2].height+panes[1].height != 721 ||
        panes[1].y != panes[2].height || panes[1].x != panes[0].width) return false;

    ExamScene exam = MakeExamScene(cube);
    if (!ToggleExamCargo(exam)) return false;
    exam.moving = true;
    constexpr float dt = 1.0f/120;
    for (int frame = 0; frame < 450; ++frame)
    {
        glm::vec3 move = frame < 70 ? glm::vec3(0,0,-1) : glm::vec3(0);
        UpdateExamScene(exam,move,frame == 0,dt);
    }
    glm::mat4 cargo = *exam.graph.WorldMatrix(exam.cargo);
    if (!exam.grounded || exam.feet.y != examPlatforms[1].y || !close(glm::vec3(cargo[3]),{1.8f,0.67f,0.4f}) ||
        !ToggleExamCargo(exam)) return false;
    for (int frame = 0; frame < 190; ++frame) UpdateExamScene(exam,{0,0,1},false,dt);
    return !exam.moving && exam.grounded && exam.feet.y == 0 && same(cargo,*exam.graph.WorldMatrix(exam.cargo));
}

// 각 칸에서 상자와 그 칸 전용 배경의 픽셀을 실제로 찾는다.
bool CheckExamPixels(const ViewRect& area, glm::vec4 background)
{
    std::vector<unsigned char> pixels(static_cast<size_t>(area.width)*area.height*4);
    glReadPixels(area.x,area.y,area.width,area.height,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    auto contains = [&](glm::vec4 color)
    {
        glm::ivec3 rgb(glm::round(glm::vec3(color)*255.0f));
        for (size_t i = 0; i < pixels.size(); i += 4)
            if (std::abs(int(pixels[i])-rgb.r) <= 2 && std::abs(int(pixels[i+1])-rgb.g) <= 2 &&
                std::abs(int(pixels[i+2])-rgb.b) <= 2) return true;
        return false;
    };
    return contains(examCargoColor) && contains(background);
}

int RunExamTools(bool test)
{
    if (!test)
    {
        SetConsoleOutputCP(CP_UTF8);
        Log("시험 도구 | G 상자 붙이기·놓기 / M 수레 시작·정지 / V 3분할·원근 한 화면");
        Log("W·A·S·D 이동 / Space 점프 / R 전체 초기화 / Q·Esc 종료");
        Log("첫 발판 연습: 출발점에서 Space와 W를 누르고 발판 위에 들어가면 W를 뗀다.");
    }
    Scene scene;
    scene.window = InitOpenGL(!test);
    if (!scene.window) return 1;
    scene.program = CreateShaderProgram(vertexSource,fragmentSource);
    if (!scene.program) { Cleanup(scene); return 2; }
    scene.cube = UploadMesh(CreateCube());
    ExamScene exam = MakeExamScene(scene.cube);
    int result = 0;
    auto held = [&](int key) { return glfwGetKey(scene.window,key) == GLFW_PRESS; };
    auto pressed = [&](int key)
    {
        bool down = held(key), first = down && !scene.last[key];
        scene.last[key] = down;
        return first;
    };
    double previous = glfwGetTime();
    while (!glfwWindowShouldClose(scene.window))
    {
        glfwPollEvents();
        int width = 0, height = 0;
        glfwGetFramebufferSize(scene.window,&width,&height);
        if (width <= 0 || height <= 0) { glfwWaitEventsTimeout(0.016); previous = glfwGetTime(); continue; }
        if (test)
        {
            if (!CheckExamTools(scene.cube)) { Log("FAIL exam tools logic"); result = 8; break; }
            DrawExamViews(scene,exam,width,height);
            auto areas = SplitThreeViews(width,height);
            for (size_t i = 0; i < areas.size(); ++i)
            {
                if (CheckExamPixels(areas[i],examBackgrounds[i])) continue;
                Log("FAIL exam viewport " + std::to_string(i));
                result = 9;
            }
            exam.split = false;
            DrawExamViews(scene,exam,width,height);
            if (!CheckExamPixels({0,0,width,height},examBackgrounds[0]) || glGetError() != GL_NO_ERROR) result = 9;
            if (!result) Log("PASS exam tools: attach/detach, path, platform landing, three views and single view");
            break;
        }

        if (held(GLFW_KEY_Q) || held(GLFW_KEY_ESCAPE)) break;
        if (pressed(GLFW_KEY_R)) exam = MakeExamScene(scene.cube);
        if (pressed(GLFW_KEY_G)) ToggleExamCargo(exam);
        if (pressed(GLFW_KEY_M)) exam.moving = !exam.moving;
        if (pressed(GLFW_KEY_V)) exam.split = !exam.split;
        bool jump = pressed(GLFW_KEY_SPACE);
        glm::vec3 move(int(held(GLFW_KEY_D))-int(held(GLFW_KEY_A)),0,int(held(GLFW_KEY_S))-int(held(GLFW_KEY_W)));
        double now = glfwGetTime();
        UpdateExamScene(exam,move,jump,static_cast<float>(std::clamp(now-previous,0.0,0.04)));
        previous = now;
        DrawExamViews(scene,exam,width,height);
        std::string title = std::string("Exam tools | ") + (exam.split ? "3 views" : "1 view") + " | Cargo " +
            (exam.attached ? "on cart" : "free") + " | Cart " + (exam.moving ? "moving" : "stopped") +
            " | Feet Y " + std::to_string(exam.feet.y).substr(0,4);
        glfwSetWindowTitle(scene.window,title.c_str());
        glfwSwapBuffers(scene.window);
    }
    Cleanup(scene);
    return result;
}

// 콘솔 프로젝트와 기존 Windows 하위 시스템 프로젝트 양쪽에서 같은 코드를 시작한다.
#ifdef CODING_TEST_ENABLE_EXAMPLES
int main(int argc, char* argv[])
{
    if (argc == 2 && std::string_view(argv[1]) == "--exam-tools") return RunExamTools(false);
    if (argc == 2 && std::string_view(argv[1]) == "--exam-tools-test") return RunExamTools(true);
    if (argc == 2 && std::string_view(argv[1]) == "--hierarchy") return RunHierarchy(false);
    if (argc == 2 && std::string_view(argv[1]) == "--hierarchy-test") return RunHierarchy(true);
    if (argc > 1 && std::string_view(argv[1]) == "--self-test")
    {
        if (argc == 2) return Run(true,{},{},false);
        if (argc == 4) return Run(true,argv[2],argv[3],false);
        return 5;
    }
    if (argc > 1 && std::string_view(argv[1]) == "--runner-test")
    {
        if (argc == 2) return Run(true,{},{},true);
        if (argc == 3) return Run(true,argv[2],{},true);
        return 5;
    }
    if (argc > 1 && std::string_view(argv[1]) == "--demo") return Run(false,objPath,imagePath,false);
    return Run(false,objPath,imagePath,true);
}
#else
int main(int argc, char* argv[])
{
    // 시험 시작 순서
    // 1. InitOpenGL, CreateShaderProgram으로 창과 셰이더를 준비한다.
    // 2. UploadMesh로 자원을 준비하고, 물체의 시작 위치와 색을 정한다.
    // 3. 창이 열려 있는 동안 glfwPollEvents로 입력을 받고, 눌린 키를 확인한다.
    // 4. glfwGetTime으로 이전 프레임과의 차이 dt(초)를 구해 위치와 각도를 갱신한다.
    // 5. ClearBackground, SetCamera와 SetProjection 뒤에 물체를 그리고 glfwSwapBuffers를 부른다.
    // 6. 게임이 끝나면 Cleanup으로 메시·셰이더·창을 정리한다.
    // 아래에서 예제 한 줄을 골라 return 0 대신 실행해 본다. 함수로 이동해 입력·갱신·그리기를 바꾼다.
    // return Run(false,objPath,imagePath,true);  // 달리기. AdvanceRunner와 DrawRunner 수정
    // return Run(false,objPath,imagePath,false); // 기본 그래픽스. UpdateScene과 RenderScene 수정
    // return RunHierarchy(false);              // 로봇. MakeRobot과 RunHierarchy의 입력 수정
    // return RunExamTools(false);              // 상자·경로·착지. MakeExamScene, UpdateExamScene, DrawExamViews 수정
    // 예제와 자동 검사를 인수로 선택하려면 프로젝트 전처리기 정의에 CODING_TEST_ENABLE_EXAMPLES 추가.
    return 0;
}
#endif

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    // Windows 하위 시스템에서 실행해도 검사 인자를 동일하게 처리한다.
    int result = main(__argc,__argv);
    if (result && __argc == 1)
        MessageBoxW(nullptr,L"OpenGL 초기화 또는 셰이더 생성에 실패했습니다. Visual Studio 출력 창을 확인하세요.",
                    L"OpenGL CodingTest",MB_OK|MB_ICONERROR);
    return result;
}
