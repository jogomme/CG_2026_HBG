# 코딩 테스트용 OpenGL 템플릿

`New-Homework.cmd homework25`로 새 과제를 만든 뒤 생성된 cpp 파일을 엽니다. Visual Studio용 템플릿 원본도 동일한 예제를 생성합니다. 저장소 README의 OpenGL 개발 환경 설정은 한 번 필요합니다.

1. **상태 변수**에 위치·각도·속도를 저장합니다.
2. **Update**에서 입력과 시간으로 상태를 바꿉니다.
3. **Draw**에서 그 상태를 화면에 그립니다. 기본 카메라는 자동으로 설정됩니다.

기본 예제는 방향키로 육면체를 옮기고, Space로 회전을 켜거나 끕니다. Q/Esc로 종료합니다.

| 하고 싶은 일 | 복사해서 쓸 코드 |
|---|---|
| 한 번만 실행 | `if (framework::Pressed(frame.input, GLFW_KEY_SPACE)) paused = !paused;` |
| 누르는 동안 이동 | `if (framework::Held(frame.input, GLFW_KEY_RIGHT)) x += 2.0f * seconds;` |
| 육면체 추가 | `framework::DrawBox(frame, {0,0,0}, {1,1,1}, {1,0,0});` |
| 공 추가 | `framework::DrawSphere(frame, {0,1,0}, 0.4f, {0,0,1});` |
| 카메라 변경 | `framework::SetCamera(frame, {0,3,8}, {0,0,0});` |
| 직각 평면도 | `framework::SetCamera(frame, {0,8,0}, {0,0,0}, false, 4.0f, {0,0,-1});` |
| 마우스 드래그 | `if (frame.input.mouseHeld[GLFW_MOUSE_BUTTON_LEFT]) angle += float(frame.input.mouseDelta.x);` |

`seconds`는 초, 회전 각도는 도, 색은 RGB 0~1입니다. 육면체의 크기는 전체 길이이고 구는 반지름을 받습니다. 부모 행렬이나 다른 축의 회전이 필요하면 기존 GLM과 `framework::DrawMesh`를 사용합니다. 직접 만든 GPU 자원은 `Run(title, {Init, Update, Draw, Shutdown})`으로 준비하고 정리할 수 있습니다.

설치된 Visual Studio 템플릿 ZIP은 새 원본으로 교체해야 변경이 적용됩니다.
