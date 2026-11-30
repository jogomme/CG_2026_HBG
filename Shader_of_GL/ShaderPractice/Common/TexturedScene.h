#pragma once
#include "Framework.h"
#include <cstdint>

namespace textured {

inline constexpr const char* vertexSource = R"glsl(
#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec2 uv;
uniform mat4 model, view, projection;
out vec2 texCoord;
void main()
{
    texCoord = uv;
    gl_Position = projection * view * model * vec4(position, 1);
}
)glsl";

inline constexpr const char* fragmentSource = R"glsl(
#version 330 core
in vec2 texCoord;
uniform sampler2D image;
uniform float opacity;
out vec4 FragColor;
void main() { FragColor = vec4(texture(image, texCoord).rgb, opacity); }
)glsl";

struct Vertex { float x,y,z,u,v; };
struct Face { GLint first; GLsizei count; };
struct Shape
{
    GLuint vao = 0, vbo = 0;
    std::vector<Face> faces;
};

inline Shape cube, pyramid, backdrop;
inline std::array<GLuint,6> faceImages{};
inline GLuint skyImage = 0;
inline bool showBackdrop = false, usePyramid = false, translucent = false;
inline float angleX = 0, angleY = 0, opacity = 0.58f;

// 삼각형 하나의 3D 좌표와 이미지 좌표(0~1)를 함께 기록한다.
inline void AddTriangle(std::vector<Vertex>& vertices,
    const std::array<glm::vec3,3>& points, const std::array<glm::vec2,3>& coords)
{
    for (size_t i = 0; i < points.size(); ++i)
        vertices.push_back({points[i].x,points[i].y,points[i].z,coords[i].x,coords[i].y});
}

// 면마다 GL_TRIANGLES 시작 번호와 개수를 저장해 그 면의 이미지로 따로 그린다.
inline void AddQuad(Shape& shape, std::vector<Vertex>& vertices,
    const std::array<glm::vec3,4>& points)
{
    shape.faces.push_back({static_cast<GLint>(vertices.size()),6});
    AddTriangle(vertices,{points[0],points[1],points[2]},{{{0,0},{1,0},{0,1}}});
    AddTriangle(vertices,{points[2],points[1],points[3]},{{{0,1},{1,0},{1,1}}});
}

// VBO의 정점마다 xyz가 먼저, uv가 뒤에 있다. 셰이더 입력 0, 1에 연결한다.
inline void UploadShape(Shape& shape, const std::vector<Vertex>& vertices)
{
    glGenVertexArrays(1,&shape.vao);
    glBindVertexArray(shape.vao);
    glGenBuffers(1,&shape.vbo);
    glBindBuffer(GL_ARRAY_BUFFER,shape.vbo);
    glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_STATIC_DRAW);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);
    glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(3*sizeof(float)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

inline void MakeShapes()
{
    const glm::vec3 corners[] = {
        {-0.76f,-0.76f,0.76f}, {0.76f,-0.76f,0.76f}, {-0.76f,0.76f,0.76f}, {0.76f,0.76f,0.76f},
        {-0.76f,-0.76f,-0.76f}, {0.76f,-0.76f,-0.76f}, {-0.76f,0.76f,-0.76f}, {0.76f,0.76f,-0.76f}
    };
    const int cubeFaces[][4] = {{0,1,2,3},{5,4,7,6},{1,5,3,7},{4,0,6,2},{2,3,6,7},{4,5,0,1}};
    std::vector<Vertex> vertices;
    for (const auto& face : cubeFaces)
        AddQuad(cube,vertices,{corners[face[0]],corners[face[1]],corners[face[2]],corners[face[3]]});
    UploadShape(cube,vertices);

    vertices.clear();
    const int base[] = {0,1,5,4};
    for (size_t i = 0; i < std::size(base); ++i)
    {
        pyramid.faces.push_back({static_cast<GLint>(vertices.size()),3});
        AddTriangle(vertices,{corners[base[i]],corners[base[(i+1)%std::size(base)]],{0,0.95f,0}},
            {{{0,0},{1,0},{0.5f,1}}});
    }
    AddQuad(pyramid,vertices,{corners[4],corners[5],corners[0],corners[1]});
    UploadShape(pyramid,vertices);

    if (showBackdrop)
    {
        vertices.clear();
        AddQuad(backdrop,vertices,{{{-1,-1,0},{1,-1,0},{-1,1,0},{1,1,0}}});
        UploadShape(backdrop,vertices);
    }
}

// RGB 픽셀 배열로 GL_TEXTURE_2D를 만들고 번호를 돌려준다. 픽셀은 아래쪽 줄부터 넣는다.
inline GLuint UploadImage(int width, int height, const std::vector<unsigned char>& pixels)
{
    GLuint texture = 0;
    glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D,texture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,width,height,0,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT,4);
    glGenerateMipmap(GL_TEXTURE_2D);
    return texture;
}

inline void AddPixel(std::vector<unsigned char>& pixels, glm::vec3 color)
{
    color = glm::clamp(color,0.0f,1.0f)*255.0f;
    for (int i = 0; i < 3; ++i) pixels.push_back(static_cast<unsigned char>(color[i]+0.5f));
}

// 서로 다른 바탕색과 A~F 글자를 이미지 픽셀에 찍어서 텍스처 여섯 장을 만든다.
inline GLuint MakeFaceImage(size_t face)
{
    constexpr int side = 128;
    const glm::vec3 colors[] = {{0.95f,0.78f,0.19f},{0.24f,0.74f,0.37f},{0.89f,0.51f,0.29f},
        {0.26f,0.63f,0.90f},{0.77f,0.43f,0.83f},{0.96f,0.59f,0.73f}};
    const unsigned int glyph[][7] = {
        {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
        {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16}
    };
    std::vector<unsigned char> pixels;
    pixels.reserve(side*side*3);
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x)
        {
            glm::vec3 color = colors[face]*(0.84f+0.16f*(static_cast<float>(y)/side));
            if (x < 4 || y < 4 || x >= side-4 || y >= side-4) color *= 0.66f;
            if (x >= 44 && x < 84 && y >= 25 && y < 81 &&
                (glyph[face][6-(y-25)/8] & (1u << (4-(x-44)/8)))) color *= 0.30f;
            AddPixel(pixels,color);
        }
    return UploadImage(side,side,pixels);
}

inline float SkySample(int x, int y)
{
    std::uint32_t hash = std::uint32_t(x)*374761393u + std::uint32_t(y)*668265263u;
    hash = (hash^(hash>>13))*1274126177u;
    return static_cast<float>((hash^(hash>>16)) & 0xffffu)/65535.0f;
}

inline float SmoothSky(glm::vec2 sample)
{
    glm::ivec2 cell(glm::floor(sample));
    glm::vec2 weight = glm::smoothstep(glm::vec2(0),glm::vec2(1),glm::fract(sample));
    float lower = glm::mix(SkySample(cell.x,cell.y),SkySample(cell.x+1,cell.y),weight.x);
    float upper = glm::mix(SkySample(cell.x,cell.y+1),SkySample(cell.x+1,cell.y+1),weight.x);
    return glm::mix(lower,upper,weight.y);
}

// 하늘색 위에 여러 크기의 구름 무늬와 햇빛을 겹쳐 배경 이미지 한 장을 만든다.
inline GLuint MakeSkyImage()
{
    constexpr int width = 640, height = 480;
    std::vector<unsigned char> pixels;
    pixels.reserve(width*height*3);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
        {
            glm::vec2 uv(static_cast<float>(x)/width,static_cast<float>(y)/height);
            glm::vec3 sky = glm::mix(glm::vec3(0.52f,0.77f,0.94f),glm::vec3(0.10f,0.33f,0.64f),uv.y);
            glm::vec2 p = uv*glm::vec2(4.3f,6.2f)+glm::vec2(2.1f,3.7f);
            float cloud = SmoothSky(p)*0.56f + SmoothSky(p*2.03f)*0.25f + SmoothSky(p*4.14f)*0.12f + SmoothSky(p*8.29f)*0.07f;
            float coverage = glm::smoothstep(0.46f,0.69f,cloud-0.08f*uv.y);
            sky = glm::mix(sky,glm::vec3(0.95f,0.97f,1),coverage);
            float sun = glm::length((uv-glm::vec2(0.22f,0.76f))*glm::vec2(4.0f/3.0f,1));
            sky += glm::vec3(1.0f,0.89f,0.64f)*(0.32f*std::exp(-13*sun)+0.83f*std::exp(-118*sun));
            AddPixel(pixels,sky);
        }
    return UploadImage(width,height,pixels);
}

inline bool Init(const framework::Frame& frame)
{
    glClearColor(0.97f,0.98f,1,1);
    glActiveTexture(GL_TEXTURE0);
    glUniform1i(frame.shader.uniformLocation("image"),0);
    MakeShapes();
    for (size_t i = 0; i < faceImages.size(); ++i) faceImages[i] = MakeFaceImage(i);
    if (showBackdrop) skyImage = MakeSkyImage();
    return glGetError() == GL_NO_ERROR;
}

inline void Update(const framework::Frame& frame, float dt)
{
    const auto& input = frame.input;
    if (framework::Pressed(input,GLFW_KEY_C)) usePyramid = false;
    if (framework::Pressed(input,GLFW_KEY_P)) usePyramid = true;
    if (framework::Pressed(input,GLFW_KEY_S))
    {
        usePyramid = translucent = false;
        angleX = angleY = 0;
        opacity = 0.58f;
    }
    if (showBackdrop && framework::Pressed(input,GLFW_KEY_B)) translucent = !translucent;
    int sign = framework::Held(input,GLFW_KEY_LEFT_SHIFT) || framework::Held(input,GLFW_KEY_RIGHT_SHIFT) ? -1 : 1;
    // GL은 도 단위 입력을 직접 읽지 않는다. 각도는 도로 저장하고 Draw에서 라디안으로 바꾼다.
    angleX = std::remainder(angleX + sign*85.0f*dt*int(framework::Held(input,GLFW_KEY_X)),360.0f);
    angleY = std::remainder(angleY + sign*85.0f*dt*int(framework::Held(input,GLFW_KEY_Y)),360.0f);
    if (showBackdrop)
    {
        bool plus = framework::Held(input,GLFW_KEY_EQUAL) || framework::Held(input,GLFW_KEY_KP_ADD);
        bool minus = framework::Held(input,GLFW_KEY_MINUS) || framework::Held(input,GLFW_KEY_KP_SUBTRACT);
        opacity = std::clamp(opacity + 0.62f*dt*(int(plus)-int(minus)),0.3f,1.0f);
    }
}

inline void DrawFaces(const Shape& shape)
{
    glBindVertexArray(shape.vao);
    for (size_t i = 0; i < shape.faces.size(); ++i)
    {
        glBindTexture(GL_TEXTURE_2D,faceImages[i]);
        glDrawArrays(GL_TRIANGLES,shape.faces[i].first,shape.faces[i].count);
    }
}

inline void Draw(const framework::Frame& frame)
{
    auto& shader = frame.shader;
    auto matrix = [&](const char* name, const glm::mat4& value) { shader.setMatrix(shader.uniformLocation(name),value); };
    GLint alpha = shader.uniformLocation("opacity");
    if (showBackdrop)
    {
        // 배경은 화면에 고정된 직교 사각형이다. 깊이를 끄고 먼저 그려서 앞 물체를 가리지 않는다.
        glDisable(GL_DEPTH_TEST);
        for (const char* name : {"model","view","projection"}) matrix(name,glm::mat4(1));
        glUniform1f(alpha,1);
        glBindVertexArray(backdrop.vao);
        glBindTexture(GL_TEXTURE_2D,skyImage);
        glDrawArrays(GL_TRIANGLES,0,backdrop.faces[0].count);
        glEnable(GL_DEPTH_TEST);
    }

    framework::SetCamera(frame,{3.1f,2.35f,4.65f}, {0,0,0},false,2.45f);
    auto model = glm::rotate(glm::mat4(1),glm::radians(angleY),glm::vec3(0,1,0));
    matrix("model",glm::rotate(model,glm::radians(angleX),glm::vec3(1,0,0)));
    const Shape& shape = usePyramid ? pyramid : cube;
    glUniform1f(alpha,translucent ? opacity : 1.0f);
    glEnable(GL_CULL_FACE);
    const bool blend = translucent && opacity < 1.0f;
    if (blend)
    {
        // 볼록한 물체는 뒤쪽 면을 먼저 섞는다. 깊이 쓰기는 잠시 꺼서 앞면까지 보이게 한다.
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glCullFace(GL_FRONT);
        DrawFaces(shape);
    }
    glCullFace(GL_BACK);
    DrawFaces(shape);
    if (blend)
    {
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
    glDisable(GL_CULL_FACE);
    glBindVertexArray(0);
}

inline void Shutdown(const framework::Frame&)
{
    glDeleteTextures(static_cast<GLsizei>(faceImages.size()),faceImages.data());
    glDeleteTextures(1,&skyImage);
    for (Shape* shape : {&cube,&pyramid,&backdrop})
    {
        glDeleteBuffers(1,&shape->vbo);
        glDeleteVertexArrays(1,&shape->vao);
        *shape = {};
    }
}

/*
 * [기능] 면마다 다른 문자 이미지를 입힌 육면체·사각뿔 예제를 실행한다.
 * [사용 상황] 30번은 평범한 배경, 31번은 하늘과 반투명 기능까지 사용한다.
 * [매개변수] title은 창 제목, withBackdrop은 배경 이미지·반투명 사용 여부다.
 * [반환값] 정상 종료 0, 초기화 실패 -1.
 * [사용 예시] return textured::Run("실습 31", true);
 * [주의사항] GLFW/OpenGL 자원은 Init에서 만들고 Shutdown에서 지운다. X/Y를 누른 채 Shift로 반대로 돌린다.
 * [관련 실습] 30번 면별 텍스처, 31번 2D 배경 이미지와 반투명.
 */
inline int Run(const char* title, bool withBackdrop)
{
    showBackdrop = withBackdrop;
    return framework::Run(title,{Init,Update,Draw,Shutdown,vertexSource,fragmentSource});
}

}
