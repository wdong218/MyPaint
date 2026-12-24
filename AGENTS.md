# MyPaint 개발 규칙 및 아키텍처 가이드 (AGENTS.md)

이 문서는 `MyPaint` 프로젝트 구현 시 **반드시 준수해야 하는 과제 제약, 아키텍처 의존성 규칙, 금지 사항, 코딩 컨벤션**을 정의합니다. 모든 코드 생성·수정 작업 전 본 문서를 기준으로 설계와 구현을 검증합니다.

---

## 1. 과제 필수 제약 사항 (절대 위반 금지)

1. **개발 환경 및 프로젝트 형태**
   - Visual Studio 2022 (`v143`), x64, **C++14 이상**, **MFC 대화 상자 기반 애플리케이션** (`CMyPaintDlg`).
   - 솔루션 이름(`MyPaint.sln`), 프로젝트 이름(`MyPaint.vcxproj`), 출력 경로(`x64\Release\MyPaint.exe`)를 **절대 변경하지 않습니다**.
2. **단독 실행 및 링크 설정**
   - `UseOfMfc=Static`, `RuntimeLibrary=MultiThreaded`(Release) / `MultiThreadedDebug`(Debug) 설정을 유지합니다. 별도 런타임 설치 없이 단독 실행 가능해야 합니다.
3. **허용 라이브러리 제한**
   - **허용**: C++ 표준 라이브러리(STL), MFC, Windows SDK, `<atlimage.h>` (`ATL::CImage`).
   - **금지**: OpenCV, Boost, stb_image 등 **모든 외부 서드파티 라이브러리 및 외부 헤더/DLL 절대 금지**.
4. **리소스 파일(`.rc`) 인코딩 보호**
   - 기존 `MyPaint/MyPaint.rc` 파일은 인코딩 훼손 방지를 위해 **수정하지 않는 것을 원칙**으로 합니다.
   - 초기 템플릿 컨트롤(`IDC_STATIC`, `IDOK`, `IDCANCEL`)은 `CMyPaintDlg::OnInitDialog()`에서 숨김(`ShowWindow(SW_HIDE)`) 또는 제거 처리합니다.
   - 모든 신규 UI 컨트롤(버튼, 팔레트, 슬라이더, 캔버스 등)은 `OnInitDialog()`에서 **동적 `Create()`**로 생성하며, 컨트롤 ID는 `Core/PaintTypes.h`에 상수로 정의합니다.
5. **대화 상자 키보드 종료 차단**
   - `Enter` / `ESC` 키 입력으로 대화 상자가 닫히지 않아야 합니다.
   - `OnOK()`, `OnCancel()`을 오버라이드하여 기본 종료를 차단하고, `PreTranslateMessage()`에서 `VK_RETURN` / `VK_ESCAPE`를 제어합니다.
   - 실제 프로그램 종료는 `WM_CLOSE` (`OnClose()`)에서만 수행합니다.
6. **제출물 관리**
   - `ai_sessions/` 폴더의 대화 기록을 임의로 삭제하거나 수정하지 않습니다.

---

## 2. 아키텍처 핵심 특징

1. **UI와 픽셀 데이터의 분리 (`CanvasBuffer` ↔ `ImageView`)**
   - `CanvasBuffer`는 `ATL::CImage`를 캡슐화하며, 생성·로드되는 모든 이미지를 **32bpp BGRA 단일 포맷으로 정규화**합니다.
   - 픽셀 연산 계층에는 `CImage`를 직접 넘기지 않고, 원시 메모리 포인터(`GetBits()`, `GetPitch()`, `width`, `height`)만 담은 순수 C++ 뷰 구조체 **`ImageView`**를 전달합니다.
   - 이를 통해 1단계(Flood Fill)는 물론 2단계(Sobel 엣지 검출, 모폴로지 침식/팽창 등) 순수 C++ 영상처리 알고리즘을 MFC/UI와 완전히 독립적으로 개발·확장할 수 있습니다.
2. **도구 로직의 다형성 분리 (`ITool` Strategy 패턴)**
   - 각 도구(펜, 지우개, 직선, 사각형, 타원, 채우기)는 `ITool` 인터페이스로 캡슐화하여 `CanvasWnd`나 `CMyPaintDlg`에 거대한 `switch` 분기가 쌓이지 않게 합니다.
   - 도형 도구는 드래그 중 원본 버퍼를 훼손하지 않고 `RenderPreview(CDC&)`로 백버퍼 위에만 미리보기를 그린 뒤 `OnLButtonUp` 시 원본 버퍼에 확정합니다.
3. **스냅샷 기반 상태 복원 (`HistoryManager`)**
   - `CanvasBuffer::Clone()` 기반 스냅샷 스택으로 Undo/Redo를 일관되게 처리합니다. 도구 편집뿐 아니라 추후 영상처리 필터 적용 시에도 동일한 `PushSnapshot()` 경로로 Undo/Redo가 동작합니다.
4. **더블 버퍼링 렌더링 (`CanvasWnd`)**
   - `OnEraseBkgnd()`에서 `TRUE`를 반환하고 `OnPaint()`에서 호환 메모리 DC에 `[배경 → CanvasBuffer → 도구 미리보기]`를 모두 그린 뒤 화면 DC로 단일 `BitBlt`하여 깜빡임을 방지합니다.

---

## 3. 레이어 구조 및 필수 의존성 방향

의존성은 반드시 **단방향(위 → 아래)**으로만 흘러야 하며, 역방향 참조 및 순환 참조를 엄격히 금지합니다.

```text
[Layer 4: UI]           MyPaintDlg, CanvasWnd
       │  (uses)
       ▼
[Layer 3: Tools]        ITool, FreehandTool, ShapeTool, FillTool
       │  (uses)                │ (uses)
       ▼                        ▼
[Layer 2: Core]         CanvasBuffer, HistoryManager, PaintTypes
       │  (exposes)             │
       ▼                        ▼
[Layer 1: Processing]   FloodFill, IImageFilter (향후 Sobel, Morphology 등)
       │  (depends ONLY on)
       ▼
[Layer 0: Pure View]    Core/ImageView.h  (C++ STL만 사용, MFC/Win32 의존 0%)
```

### 레이어별 허용/금지 의존성 표

| 레이어 | 포함 파일 | 허용되는 `#include` 대상 | 금지되는 `#include` 대상 |
|---|---|---|---|
| **Layer 0: Pure View** | `Core/ImageView.h` | C++ STL (`<cstdint>`, `<cstddef>`) | MFC, Win32, `atlimage.h`, 기타 모든 프로젝트 헤더 |
| **Layer 1: Processing** | `Processing/*` | `Core/ImageView.h`, C++ STL | `afxwin.h`, `atlimage.h`, `CanvasBuffer`, `Tools/*`, `UI/*`, `MyPaintDlg` |
| **Layer 2: Core** | `Core/PaintTypes.h`, `CanvasBuffer`, `HistoryManager` | `Core/ImageView.h`, `atlimage.h`, MFC/Win32 기본, STL | `Processing/*`, `Tools/*`, `UI/*`, `MyPaintDlg` |
| **Layer 3: Tools** | `Tools/*` | `Core/*`, `Processing/*`, MFC `CDC`/`CPoint`, STL | `UI/CanvasWnd`, `MyPaintDlg` |
| **Layer 4: UI** | `UI/CanvasWnd`, `MyPaintDlg` | `Core/*`, `Tools/*`, `Processing/*` (필터 호출 시), MFC | *(단, `CanvasWnd`는 `MyPaintDlg`를 직접 `#include`하지 않고 콜백/메시지로 통지)* |

> **참고 (PCH 예외)**: 프로젝트의 모든 `.cpp` 파일은 MSVC 미리 컴파일된 헤더 설정 때문에 첫 줄에 `#include "pch.h"`를 포함해야 합니다. 단, **Layer 0/1의 헤더(`.h`) 파일**과 **알고리즘 구현부**는 MFC/Win32 타입(`COLORREF`, `CPoint`, `CImage`, `CDC`)을 사용하지 않고 표준 C++ 타입(`uint8_t`, `uint32_t`, `int`, `std::vector`)만 사용합니다.

---

## 4. 아키텍처 위반 사항 (절대 금지 패턴)

아래 패턴은 발견 즉시 거부·리팩터링해야 하는 **아키텍처 위반**입니다.

1. **God Dialog / UI 계층 오염**
   - `CMyPaintDlg`나 `CanvasWnd` 내부에 Flood Fill 루프, 픽셀 단위 필터 연산, 도형별 그리기 `switch` 분기를 직접 작성하는 행위.
2. **Processing 계층의 MFC/UI 오염**
   - `Processing/` 하위 함수가 `CImage&`, `CDC&`, `CWnd*`, `COLORREF`, `CPoint` 등 MFC/Win32 타입을 인자로 받거나 UI 갱신(`Invalidate`)을 호출하는 행위.
3. **도구 계층의 역방향 의존**
   - `Tools/` 클래스가 `CMyPaintDlg*` 또는 `CanvasWnd*`를 직접 참조하여 버튼 상태나 창 타이틀을 조작하는 행위.
4. **미리보기 중 원본 버퍼 훼손**
   - `ShapeTool`(직선/사각형/타원)이 드래그 중(`OnMouseMove`) `CanvasBuffer`에 직접 그리고 매 프레임 되돌리는 행위. 반드시 `RenderPreview(CDC&)`로 화면 백버퍼에만 표시하고 `OnLButtonUp` 시 확정해야 합니다.
5. **위험한 픽셀 접근 및 재귀 알고리즘**
   - `pitch`가 양수이거나 `width * 4`와 같다고 가정하는 행위 (`CImage::GetPitch()`는 Bottom-Up DIB에서 **음수**일 수 있으므로 반드시 `bits + static_cast<ptrdiff_t>(y) * pitch` 사용).
   - `GetPixel()` / `SetPixel()` 루프로 대량 픽셀 연산(Flood Fill, 필터)을 구현하는 행위.
   - 재귀 호출 기반 Flood Fill 구현 (큰 캔버스에서 스택 오버플로 발생 → 반드시 `std::vector` 기반 비재귀 스캔라인 구현).
6. **GDI / DC 리소스 누수**
   - `CImage::GetDC()` 호출 후 `ReleaseDC()`를 누락하거나, DC가 열려 있는 상태에서 `GetBits()` / `Save()` / `Destroy()`를 호출하는 행위 (반드시 RAII `ScopedDC` 사용 및 `GetBits()` 전 `GdiFlush()` 보장).
   - `SelectObject()`로 선택한 `CPen`/`CBrush`/`CBitmap`을 스코프 종료 전 이전 객체로 복원하지 않는 행위.
7. **`.rc` 파일 임의 편집 및 외부 라이브러리 도입**
   - `MyPaint.rc`를 수정하여 UTF-8/CP949 인코딩 충돌을 유발하거나, 외부 라이브러리를 추가하는 행위.

---

## 5. 코딩 및 빌드 컨벤션

### C++ / MFC 작성 규칙
- **PCH 규칙**: 모든 `.cpp` 파일의 첫 번째 include는 `#include "pch.h"`로 통일합니다.
- **인코딩**: 모든 소스/헤더 파일은 **UTF-8**로 저장합니다 (`/utf-8` 컴파일 옵션 사용).
- **경고 수준**: 컴파일 경고 수준 `/W4` + `ConformanceMode=true`에서 **경고 0개(Warning-free)**를 목표로 합니다.
  - 부호 변환(`size_t` ↔ `int`), 축소 변환(`double` → `int`)은 명시적 `static_cast` 사용.
  - 미사용 매개변수는 이름 생략 또는 `UNREFERENCED_PARAMETER` 사용.
  - 가상 함수 재정의에는 반드시 `override` 명시, 널 포인터는 `nullptr` 사용.
- **메모리 관리**: 소유권이 있는 동적 객체는 `std::unique_ptr` / `std::vector` / `std::deque` 등 RAII 컨테이너를 사용하며, raw `new`/`delete`를 직접 사용하지 않습니다 (단, MFC 동적 컨트롤이 멤버 변수로 선언되어 `Create()` 되는 경우는 값 멤버로 소유).
- **네이밍 규칙**:
  - 클래스: `PascalCase` (MFC `CWnd`/`CDialog` 파생 클래스는 관례에 따라 `C` 접두어 허용, 순수 C++ 클래스는 접두어 생략 예: `CanvasBuffer`, `HistoryManager`, `ImageView`)
  - 멤버 변수: `m_camelCase`
  - 함수/메서드: `PascalCase`
  - 상수 / 열거형: `enum class` 사용, 컨트롤 ID 상수는 `kCtrl...` 또는 `IDC_DYN_...`
- **포맷 정규화 규칙 (`CanvasBuffer`)**:
  - 내부 픽셀 포맷은 항상 **32bpp BGRA (`[B, G, R, A]`)**로 고정합니다.
  - `COLORREF(0x00BBGGRR)` ↔ BGRA `uint32_t(0xAARRGGBB, 리틀엔디안 메모리상 B,G,R,A)` 변환 헬퍼를 한 곳(`Core/ImageView.h` 또는 `Core/PaintTypes.h`)에 두어 색상 채널(R/B) 뒤바뀜 버그를 원천 차단합니다.

### 프로젝트 반영 및 검증 체크리스트
새 파일을 추가하거나 기능을 수정한 뒤에는 아래 항목을 모두 확인합니다.
1. 추가한 모든 `.h` / `.cpp` 파일이 `MyPaint/MyPaint.vcxproj`에 등록되어 있는지 확인.
2. `Debug|x64` 및 `Release|x64` 양쪽 빌드 성공 여부 확인 (`x64\Release\MyPaint.exe` 생성 확인).
3. 레이어 의존성 위반(`Processing`의 MFC 의존 등) 및 `.rc` 파일 변경 여부(`git diff MyPaint/MyPaint.rc`) 확인.
4. `Enter` / `ESC` 입력 시 창이 닫히지 않는지, Undo/Redo 및 BMP/PNG/JPG 열기·저장, 비재귀 Flood Fill이 정상 동작하는지 확인.
