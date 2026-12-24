# MyPaint — MFC 기본 그림판 & 순수 C++ Vision Inspector

Visual Studio 2022(x64, C++14, MFC 정적 링크) 환경에서 외부 라이브러리 없이 **C++ STL, MFC, Windows SDK, `<atlimage.h>`(`ATL::CImage`)만 사용**해 구현한 MFC 대화 상자 기반 그림판 애플리케이션입니다.

기본 Windows 그림판 기능(1단계) 위에, OpenCV 없이 원시 픽셀 포인터 연산만으로 4단계 영상처리 검사 과정을 실시간 시뮬레이션할 수 있는 **MyPaint Vision Inspector**(2단계 — 나만의 아이디어)를 결합했습니다.

- 아키텍처 규칙 및 제약 기준: [AGENTS.md](AGENTS.md)
- 2단계 상세 기술 설계서: [docs/VISION_DESIGN.md](docs/VISION_DESIGN.md)

---

## 1. 나만의 아이디어: MyPaint Vision Inspector

### 기획 의도
단일 필터 버튼을 나열하는 대신, 산업용 머신비전 검사 소프트웨어의 기본 흐름(**전처리 → 분할/윤곽 → 형태 정제 → 객체 특징 추출 및 오버레이**)을 그림판 내부에 비파괴 방식으로 통합했습니다.

- **그림판과의 연계성**: 사용자가 캔버스에 직접 도형·잡점(노이즈)·끊긴 선을 그리거나 이미지(`docs/images/coins.png` 등)를 불러온 뒤, 각 단계 파라미터를 조절하며 **노이즈 제거·윤곽 연결·객체(Blob) 계수 및 면적/중심점 검출** 결과를 단계별 뷰로 즉시 검증할 수 있습니다.
- **순수 C++ 구현**: `ATL::CImage`의 `GetBits()` / `GetPitch()`를 MFC와 무관한 경량 뷰(`Core/ImageView.h`)로 노출하고, `Processing/` 계층을 MFC/Win32 의존성 0%의 순수 C++14 코드로 분리했습니다.

### 파이프라인 4단계 구성

| 단계 | 구현 알고리즘 | 주요 파라미터 및 세부 사항 |
|---|---|---|
| **Stage 1. 전처리** | BT.601 정수 Grayscale `(77R + 150G + 29B) >> 8`, `Gaussian 3×3`, `Median 3×3` | Paeth 19-스왑 정렬 네트워크 기반 무분기 3×3 메디안, 외곽 Replicate 클램핑 |
| **Stage 2. 분할 / 윤곽** | `Otsu` 자동 임계값 / 수동 임계값(`0~255`), `Sobel 3×3` (`\|Gx\|+\|Gy\|` 포화 클램핑) | 256-bin 히스토그램 확률 정규화 + 최대 분산 평탄 구간 중앙값 선택, 흰 배경 위 어두운 선 검출용 `Invert` 옵션 (`Sobel` 모드에서는 배경 반전 방지 위해 `false` 고정) |
| **Stage 3. 형태 정제** | `Erode`, `Dilate`, `Opening`($E^k \to D^k$), `Closing`($D^k \to E^k$) | 사각 커널(`3×3` / `5×5`)의 분리(Separable) 1D 수평→수직 Min/Max 연산, 반복 `1~3회`, 핑퐁 버퍼 재사용 |
| **Stage 4. 특징 추출** | 비재귀 **2-Pass Connected Component Labeling** (8-연결, 반복형 Union-Find) | 경로 압축 + Union by Rank, `int64_t` 모멘트 누적(4K 오버플로 방지), `minBlobArea`(`[1, 50000]` 슬라이더+숫자 입력칸 양방향 동기화), `maxBlobCount(2000)` 상한 방어, 면적 내림차순 정렬 |

### 비파괴 미리보기 및 Undo/Redo 통합
- 우측 접이식 **Vision Inspector 패널**에서 파라미터를 변경하면 원본 `CanvasBuffer`를 수정하지 않고 프리뷰 버퍼와 Blob 오버레이(바운딩박스·무게중심 십자·상위 50개 `#ID` 라벨)만 더블 버퍼링으로 출력합니다.
- 4종 단계별 뷰 전환(`원본 + 오버레이` / `Stage 1: 전처리` / `Stage 2: 분할·엣지` / `Stage 3: 모폴로지`)을 지원하며, `std::chrono::steady_clock`으로 순수 알고리즘 처리 시간(전체 및 단계별 `ms`)을 실시간 표시합니다.
- 슬라이더/숫자 입력 시 `WM_TIMER` 40ms 디바운스를 적용하고, `[캔버스에 적용]` 클릭 시 `HistoryManager::PushSnapshot()` 후 확정하여 `Ctrl+Z` / `Ctrl+Y`로 적용 전·후를 복원할 수 있습니다.

---

## 2. 기본 그림판 기능 (1단계)

- **더블 버퍼링 캔버스 (`UI/CanvasWnd`)**: `OnEraseBkgnd()` 차단 및 호환 메모리 DC 단일 `BitBlt`로 깜빡임 제거, 기본 `960×600` 캔버스 및 대용량 이미지 열기 시 스크롤바 자동 갱신
- **그리기 도구 6종 (`Tools/ITool` Strategy 패턴)**:
  - 자유 곡선: 펜, 지우개 (`PS_GEOMETRIC | PS_ENDCAP_ROUND | PS_JOIN_ROUND`)
  - 도형: 직선, 사각형, 타원 (드래그 중 백버퍼 실시간 미리보기, `Shift` 정직선/정사각형/정원 보정, `OnLButtonUp` 시 확정)
  - 채우기: `std::vector` 스택 기반 비재귀 스캔라인 Flood Fill (`Processing/FloodFill`)
- **속성 및 편집/파일**:
  - 12색 기본 팔레트(Owner-Draw) + `CColorDialog` 사용자 색상 선택, 선 굵기 조절(`1~30 px`)
  - `CanvasBuffer::Clone()` 스냅샷 기반 Undo/Redo (`Ctrl+Z` / `Ctrl+Y`, 최대 40단계), 전체 지우기
  - `BMP` / `PNG` / `JPG` 열기(32bpp BGRA 정규화) 및 저장(24bpp 내보내기로 GDI 알파 0 투명화 방지)
- **대화 상자 제어**: `Enter` / `ESC` 입력으로 창이 닫히지 않도록 `OnOK()` / `OnCancel()` / `PreTranslateMessage()` 제어 (`ESC`는 드래그·프리뷰 취소, 실제 종료는 `WM_CLOSE`에서만 수행)

---

## 3. 아키텍처 및 엔지니어링 설계

### 5계층 단방향 의존성 구조
`AGENTS.md`에 정의된 단방향 의존성 규칙을 전 파일에 적용했습니다.

```text
[Layer 4: UI]           MyPaintDlg, UI/CanvasWnd
       │  (uses; CanvasWnd는 MyPaintDlg를 직접 참조하지 않고 콜백 통지)
       ▼
[Layer 3: Tools]        Tools/ITool, FreehandTool, ShapeTool, FillTool
       │                        │
       ▼                        ▼
[Layer 2: Core]         Core/CanvasBuffer, HistoryManager, PaintTypes
       │                        │
       ▼                        ▼
[Layer 1: Processing]   Processing/FloodFill, GrayImage, VisionTypes,
       │                VisionFilters, Threshold, Morphology, BlobAnalyzer, VisionPipeline
       ▼
[Layer 0: Pure View]    Core/ImageView.h  (C++ STL만 사용, MFC/Win32 의존 0%)
```

### 주요 설계 결정
- **32bpp BGRA 정규화 & 음수 `pitch` 대응**: `CImage`가 로드하는 다양한 비트 깊이를 내부 32bpp BGRA로 통일하고, Bottom-Up DIB의 음수 `GetPitch()`에 안전하도록 모든 행 접근을 `bits + static_cast<std::ptrdiff_t>(y) * pitch`로 통일했습니다.
- **8bpp 연속 버퍼 분리**: 파이프라인 진입 시 1회만 `GrayImage`(`std::vector<uint8_t>`)로 변환해 전 단계를 1채널 연속 메모리에서 처리하여 메모리 대역폭을 줄였습니다.
- **`.rc` 무수정 원칙**: `MyPaint/MyPaint.rc` 인코딩 훼손을 원천 차단하기 위해 초기 템플릿 컨트롤만 `OnInitDialog()`에서 숨기고 모든 툴바·팔레트·캔버스·Vision 패널 컨트롤을 동적 `Create()` 및 DPI 스케일링으로 배치했습니다.
- **GDI 리소스 안전성**: `CanvasBuffer::ScopedDC` RAII 래퍼로 `GetDC()`/`ReleaseDC()` 누수를 방지하고, GDI 드로잉 후 `EnsureOpaqueAlpha()` 및 `GdiFlush()`를 보장하며 모든 `SelectObject`/텍스트·배경색 상태를 스코프 종료 전 원복합니다.

---

## 4. 디렉터리 구조

```text
MyPaint.sln
AGENTS.md                            # 계층 의존성·제약·컨벤션 규칙
docs/
├── VISION_DESIGN.md                 # 2단계 상세 기술 설계서 및 로드맵
└── images/                          # 테스트용 샘플 이미지 (coins.png, colorwheel.png)
MyPaint/
├── MyPaint.h / .cpp                 # CWinApp 진입점
├── MyPaintDlg.h / .cpp              # 동적 UI 생성, 레이아웃, 단축키, Vision 패널 제어
├── MyPaint.rc / Resource.h          # 원본 리소스 무수정 유지
├── Core/
│   ├── ImageView.h                  # Layer 0: 순수 C++ 원시 픽셀 뷰 & BGRA 헬퍼
│   ├── PaintTypes.h                 # 도구/설정 타입, COLORREF↔BGRA 변환, 동적 컨트롤 ID
│   ├── CanvasBuffer.h / .cpp        # ATL::CImage 32bpp 래퍼, ScopedDC, Clone, BMP/PNG/JPG IO
│   └── HistoryManager.h / .cpp      # 스냅샷 기반 Undo/Redo 스택 (최대 40단계)
├── Processing/                      # Layer 1: MFC/Win32 비의존 순수 C++ 영상처리
│   ├── IImageFilter.h               # 단일 필터 확장 인터페이스
│   ├── FloodFill.h / .cpp           # 비재귀 스캔라인 Flood Fill
│   ├── GrayImage.h                  # 8bpp 연속 메모리 버퍼
│   ├── VisionTypes.h                # PipelineConfig, BlobFeature, StageTimings, PipelineResult
│   ├── VisionFilters.h / .cpp       # Grayscale, GrayToBgra, Gaussian3x3, Median3x3, SobelEdge
│   ├── Threshold.h / .cpp           # Otsu 자동 임계값, 이진화
│   ├── Morphology.h / .cpp          # 분리형 Erode, Dilate, Opening, Closing
│   ├── BlobAnalyzer.h / .cpp        # 비재귀 2-Pass CCL (Union-Find)
│   └── VisionPipeline.h / .cpp      # Stage 1~4 실행기 및 steady_clock 시간 측정
├── Tools/                           # Layer 3: ITool Strategy 구현체
│   ├── ITool.h
│   ├── FreehandTool.h / .cpp        # 펜, 지우개
│   ├── ShapeTool.h / .cpp           # 직선, 사각형, 타원 (백버퍼 미리보기)
│   └── FillTool.h / .cpp            # Flood Fill 도구
└── UI/
    └── CanvasWnd.h / .cpp           # 더블 버퍼링 캔버스, 스크롤, 비파괴 Vision 프리뷰·오버레이
```

---

## 5. 빌드 및 검증 결과 (실측 데이터)

### 개발 및 빌드 환경
- **도구 집합**: Visual Studio 2022 (`v143`), `x64`, `C++14`, `/utf-8`, `/W4`, `ConformanceMode=true`, `PerMonitorHighDPIAware`
- **링크 설정**: MFC 정적 링크(`UseOfMfc=Static`), 정적 CRT(`MultiThreaded` / `MultiThreadedDebug`)

### 빌드 방법
Visual Studio 2022에서 `MyPaint.sln`을 열어 `Release | x64`로 빌드하거나, 명령줄에서 아래 명령을 실행합니다.

```powershell
& "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" MyPaint.sln /p:Configuration=Release /p:Platform=x64 /m /v:minimal
```

출력 경로: `x64\Release\MyPaint.exe`

### 검증 수치
- **컴파일/링크**: `Debug|x64` 및 `Release|x64` 모두 **오류 0개, 경고 0개** (`/W4`)
- **단독 실행 바이너리 검증**:
  - `x64\Release\MyPaint.exe` 크기: `2,629,120 bytes` (약 `2.51 MB`)
  - `dumpbin /dependents` 확인 결과 외부 런타임(`VCRUNTIME140.dll`, `MSVCP140.dll`, `MFC140u.dll`) 및 서드파티 DLL 의존성 **0개** (Windows 기본 시스템 DLL 16종만 참조)
- **단계별 커밋 이력 (`git log`)**:
  1. `1c62caf` — 1단계 기본 그림판 및 5계층 아키텍처 구현
  2. `1f4013f` — 2단계 설계서(`docs/VISION_DESIGN.md`) 및 Step 1 전처리/이진화 구현
  3. `9aaa63d` — Step 2 모폴로지 및 2-Pass CCL Blob 분석기 구현
  4. `242c617` — Step 3 `VisionPipeline` 통합 및 단계별 `ms` 측정 구현
  5. `8091965` — Step 4 `CanvasWnd` 비파괴 프리뷰 및 오버레이 렌더링 구현
  6. `71448d9` — Step 5 동적 Vision Inspector 패널, 최소 면적 숫자 입력칸 연동 및 리뷰 패치 완료

---

## 6. 사용 방법 및 테스트 시나리오

### 주요 단축키
| 키 | 동작 |
|---|---|
| `Ctrl + Z` / `Ctrl + Y` (또는 `Ctrl + Shift + Z`) | 실행 취소 / 다시 실행 |
| `Ctrl + O` / `Ctrl + S` | 이미지 열기 / 저장 |
| `Shift` + 드래그 | 정직선(0°/45°/90°), 정사각형, 정원 그리기 |
| `ESC` | 진행 중인 도형 미리보기 또는 Vision 프리뷰 취소 (창 닫히지 않음) |
| `Enter` | 최소 면적 입력칸에서 즉시 적용 (창 닫히지 않음) |

### 추천 검증 시나리오
1. **동전 객체 계수**: `열기`로 `docs/images/coins.png` 로드 → `[비전 검사]` → `어두운 객체(반전)` 해제 → `Otsu 자동` + `닫기 (Closing)` 적용 시 개별 동전 객체 검출 및 면적·무게중심 오버레이 확인
2. **잡점 제거 & 윤곽 복구**: 캔버스에 사각형·타원을 그리고 주변에 작은 점을 찍거나 선을 지우개로 끊은 뒤, `Median 3×3` / `열기 (Opening)`으로 잡점을 제거하고 `닫기 (Closing)`으로 끊긴 선이 하나의 Blob으로 복구되는 과정 확인
3. **Sobel 엣지 추출**: `docs/images/colorwheel.png` 또는 임의 사진 로드 → `Sobel 엣지 검출` → `Stage 2: 분할 / 엣지` 뷰 확인 후 `[캔버스에 적용]` → `Ctrl+Z`로 원본 복원 확인

---

## 7. 테스트 결과 (`x64\Release` 실측)

- **테스트 환경**: `x64\Release\MyPaint.exe` (`C++14`, `/W4`, `ConformanceMode=true`)
- **테스트 이미지**: `docs/images/coins.png` (`384 × 303 px`, 원본 동전 24개, 불균일 조명)
- **공통 조건**: `Otsu 자동` ON / `Blob 검출` ON / `오버레이 표시` ON / `미리보기 단계: 원본 + 오버레이`

### 시각적 비교 (전역 Otsu 이진화 vs Sobel 엣지 검출)

| Case 2: 전역 Otsu + `Closing` (`Median 3×3`, 반전 OFF) | Case 3: Sobel 엣지 + `Closing` (`Gaussian 3×3`) |
| :---: | :---: |
| (여기에 Case 2 캡처 드래그) | (여기에 Case 3 캡처 드래그) |
| `#1` 대형 병합 (`11,526 px`) / 검출 23개 / `5.72 ms` | 개별 분리 (`#1 = 1,830 px`) / 검출 26개 / `2.57 ms` |

### 케이스별 실측 요약

| 케이스 | 전처리 / 분할 | 모폴로지 | 최소 면적 / 임계값 | 검출 수 / 최대 #1 | 총 시간 |
| :--- | :--- | :--- | :--- | :--- | :---: |
| **Case 1** | Gaussian 3x3<br>이진화 (반전 OFF) | 없음 | 100 px<br>Otsu 105 | 24개<br>9,706 px (98, 23) | 0.99 ms |
| **Case 2** | Median 3x3<br>이진화 (반전 OFF) | 닫기 (3x3, 1회) | 100 px<br>Otsu (확인) | 23개<br>11,526 px (107, 27) | 5.72 ms |
| **Case 3** | Gaussian 3x3<br>Sobel 엣지 (반전 비활성) | 닫기 (3x3, 1회) | 100 px<br>Otsu (확인) | 26개<br>1,830 px (333, 43) | 2.57 ms |
| **Case 4** | Gaussian 3x3<br>Sobel 엣지 (반전 비활성) | 닫기 (3x3, 1회) | 10 px (직접 입력)<br>Otsu 116 | 38개<br>1,830 px (333, 43) | 2.44 ms |
| **Case 5** | Gaussian 3x3<br>이진화 (반전 ON) | 없음 | 100 px<br>Otsu 105 | 1개<br>68,669 px (195, 161) | 1.31 ms |

---

### 핵심 비교 캡처 (전역 Otsu vs Sobel 엣지)

**Case 2 — 전역 Otsu + 닫기** (`23개`, `#1: 11,526 px`, `5.72 ms`)  
<img src="https://github.com/user-attachments/assets/038071a5-248f-4b10-b0ca-52f016df6efb" width="760" alt="Case 2 전역 Otsu + 닫기" />

**Case 3 — Sobel 엣지 + 닫기** (`26개`, `#1: 1,830 px`, `2.57 ms`)  
<img src="https://github.com/user-attachments/assets/9e2bbb84-09a6-4300-9c4f-34836e6d5965" width="760" alt="Case 3 Sobel 엣지 + 닫기" />

---

### 추가 케이스 캡처

<details>
<summary><b>Case 1 — 기준선 (Gaussian 3x3 + 이진화, 모폴로지 없음)</b></summary>

- 임계값: `105` / 검출: `24개` / 최대 `#1`: `9,706 px (98, 23)` / 총 `0.99 ms` (전처리 `0.37` · 분할 `0.04` · 모폴 `0.00` · CCL `0.57 ms`)

<img src="https://github.com/user-attachments/assets/7f185a41-5840-47da-9fff-a8cbc43df119" width="760" alt="Case 1 기준선" />

</details>

<details>
<summary><b>Case 4 — 정밀 입력 검증 (Sobel + 최소 면적 10 px 직접 입력)</b></summary>

- 임계값: `116` / 검출: `38개` / 최대 `#1`: `1,830 px (333, 43)` / 총 `2.44 ms`

<img src="https://github.com/user-attachments/assets/21a15faa-7da1-4680-b49c-1d18c794e3aa" width="760" alt="Case 4 최소 면적 10px" />

</details>

<details>
<summary><b>Case 5 — 대조군 (어두운 객체 반전 ON)</b></summary>

- 임계값: `105` / 검출: `1개` / 최대 `#1`: `68,669 px (195, 161)` / 총 `1.31 ms`

<img src="https://github.com/user-attachments/assets/5cd2c16e-1c1e-42c4-9a1d-3427b347f012" width="760" alt="Case 5 반전 ON" />

</details>

---

### 핵심 검증 결과
- **불균일 조명 대응 (`Case 2` vs `Case 3`)**: 전역 Otsu 이진화는 좌상단 밝은 배경과 인접 동전이 하나로 묶이는 한계(`#1 = 11,526 px`)가 있었으나, `Sobel 엣지 + 닫기` 적용 시 밝기 변화율 기준으로 분리되어 배경 병합 없이 개별 동전 단위(`#1 = 1,830 px`, 26개)로 검출됨.
- **정밀 파라미터 입력 및 정렬 불변성 (`Case 3` vs `Case 4`)**: `CEdit`에 `10 px`를 직접 입력해 `Enter`를 눌렀을 때 창 종료 없이 즉시 반영되었으며, 미세 조각 12건이 추가 검출(`26개 → 38개`)되는 동안 최대 객체 `#1`의 면적·중심 좌표(`1,830 px`, `333, 43`)는 동일하게 유지됨.
- **실시간 처리 성능**: `x64\Release` 기준 전 케이스가 `0.99 ~ 5.72 ms` 내에 완료되어 40ms 디바운스 환경에서 지연 없는 프리뷰 응답성 확인.
---

## 8. AI 사용 기록

본 과제 개발 과정에서 사용한 AI 대화 기록은 과제 안내서에 따라 [`ai_sessions/`](./ai_sessions/) 폴더에 원본 형태로 포함했습니다.
