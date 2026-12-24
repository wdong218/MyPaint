# MyPaint Vision Inspector (2단계 상세 기술 설계서)

본 문서는 `MyPaint` 프로젝트의 2단계 확장 기능인 **MyPaint Vision Inspector(순수 C++ 영상처리 검사 파이프라인)**의 기능 명세, 아키텍처, 시퀀스 흐름, 데이터 모델 및 제약 사항을 정의합니다. 모든 설계는 저장소 루트의 `AGENTS.md` 규칙(단방향 5계층 의존성, `.rc` 무수정, 외부 라이브러리 금지, `/W4` 무경고)을 준수합니다.

---

# 0. 기능 명세 및 파이프라인 단계 정의

**MyPaint Vision Inspector**는 1단계 기본 그림판 위에 비파괴 방식으로 결합되는 **순수 C++ 영상처리 검사 파이프라인**입니다. 사용자가 직접 그린 도형·노이즈나 불러온 이미지에 대해 `전처리 → 분할/윤곽 → 형태 정제 → 객체 특징 추출` 과정을 실시간으로 시뮬레이션하고, 결과를 원본 캔버스에 커밋(Undo/Redo 연동)할 수 있습니다.

## 단계별 기능 및 그림판 연계 명세

| 단계 | 처리 알고리즘 | 입력 | 출력 | 사용자 파라미터 (범위 / 기본값) | 그림판 연계 시나리오 |
|---|---|---|---|---|---|
| **Stage 1. 전처리** (`Preprocess`) | BT.601 정수 Grayscale 변환 + 노이즈 제거 (`None`, `Gaussian 3x3`, `Median 3x3`) | `ImageView` (32bpp BGRA) | `GrayImage` (8bpp, `0~255`) | `denoiseMode`: `None` / `Gaussian3x3` / `Median3x3` (기본: `None`) | 펜으로 찍은 점(Salt-and-Pepper 노이즈)을 `Median 3x3`으로 제거하거나, 불러온 사진의 고주파 잡음을 `Gaussian 3x3`으로 완화 |
| **Stage 2. 분할 / 윤곽** (`Segment`) | **모드 A (이진화)**: Otsu 자동 임계값 또는 수동 임계값<br>**모드 B (윤곽)**: Sobel 3×3 (`Gx`, `Gy`) 그래디언트 크기 + 임계값 이진화 | `GrayImage` (8bpp) | `GrayImage` (이진 마스크 `0` 또는 `255` / Sobel 엣지 맵 `0~255`) | `segmentMode`: `Binarize` / `SobelEdge` (기본: `Binarize`)<br>`useOtsu`: `bool` (기본: `true`)<br>`threshold`: `0~255` (기본: `128`, Otsu ON 시 자동 계산값 표시)<br>`invertForeground`: `bool` (기본: `true`, 흰 배경 위 검은 선/도형 전경 인식) | 그림판 기본 배경(흰색 255) 위의 검은 도형·글씨를 `Invert=ON` + `Otsu`로 즉시 전경 분리하거나, 사진을 `SobelEdge` 모드로 윤곽선 스케치화 |
| **Stage 3. 형태 정제** (`Morphology`) | 사각 구조 요소 기반 `Erode`(침식), `Dilate`(팽창), `Opening`(침식→팽창), `Closing`(팽창→침식) | `GrayImage` (이진/엣지 마스크) | `GrayImage` (정제된 마스크) | `morphOp`: `None` / `Erode` / `Dilate` / `Open` / `Close` (기본: `None`)<br>`kernelSize`: `3` 또는 `5` (기본: `3`)<br>`iterations`: `1~3` (기본: `1`) | `Opening`으로 배경의 잔여 잡점 제거, `Closing`으로 지우개/펜으로 끊긴 도형 외곽선과 내부 구멍 메우기 |
| **Stage 4. 특징 추출** (`Feature Extraction`) | 비재귀 **2-Pass Connected Component Labeling** (8-연결, Union-Find) + `minArea` 필터링 | `GrayImage` (정제된 이진 마스크, `>0` 전경) | `std::vector<BlobFeature>` (ID, 면적, 무게중심, 바운딩박스) | `enableCcl`: `bool` (기본: `true`)<br>`minBlobArea`: `1~50000` px (기본: `30` px)<br>`showOverlay`: `bool` (기본: `true`) | 그림판에 그린 여러 도형·결함의 개수, 각 객체의 면적(px), 중심 좌표(`+`), 바운딩박스를 실시간 오버레이 및 요약 패널로 확인 |

## 처리 시간(`ms`) 측정 범위 정의

- **타이머**: `std::chrono::steady_clock` (단조 증가 고해상도 시계)
- **측정 범위**: 순수 C++ 알고리즘 엔진인 `Processing::VisionPipeline::Run()` 내부만 측정하며, MFC UI 메시지 처리·GDI 화면 `BitBlt`·오버레이 텍스트 렌더링 시간은 제외합니다.
- **세부 측정 항목 (`StageTimings`)**:
  - `preprocessMs`: `ImageView` → `GrayImage` 변환 + 선택된 노이즈 제거 필터 소요 시간
  - `segmentMs`: Otsu 히스토그램 계산 및 이진화, 또는 Sobel 엣지 검출 소요 시간
  - `morphologyMs`: 선택된 모폴로지 연산(`iterations` 전체) 소요 시간
  - `cclMs`: 2-Pass CCL 레이블링 및 `BlobFeature` 통계 산출 소요 시간
  - `totalMs`: `Run()` 진입부터 결과 반환까지의 총 파이프라인 연산 시간 (우측 패널 하단에 `처리 시간: 4.82 ms` 형태로 표시)

## 단계별 뷰 전환 모드 (`PipelineViewMode`)

| 뷰 모드 | 캔버스에 표시되는 영상 | Blob 오버레이 표시 여부 | 주요 용도 |
|---|---|---|---|
| `OriginalWithOverlay` *(기본)* | 원본 캔버스 (컬러 유지) | `showOverlay` 설정에 따라 표시 | 최종 검사 결과 확인 (원본 위 바운딩박스·중심점·ID) |
| `Preprocess` | Stage 1 출력 (`GrayImage`) | 미표시 | Grayscale 및 Gaussian/Median 블러 강도 확인 |
| `Segment` | Stage 2 출력 (이진 마스크 또는 Sobel 엣지 맵) | 미표시 | Otsu/수동 임계값 및 Invert 설정 적절성 검증 |
| `Morphology` | Stage 3 출력 (모폴로지 정제 마스크) | `showOverlay` 설정에 따라 표시 | 침식/팽창/열기/닫기 전후 형태 변화 및 객체 분리 상태 확인 |

---

# 1. 패키지 및 계층 설계

기존 `AGENTS.md`의 **단방향 5계층 의존성(Layer 4 → 3 → 2 → 1 → 0)**을 엄격히 유지합니다. `Processing/` 계층은 `Core/ImageView.h`와 C++14 STL만 참조하며 MFC/Win32 헤더를 절대 포함하지 않습니다.

## 디렉터리 및 파일 구조

```text
MyPaint/
├── MyPaint.h / .cpp                 # [무수정] CWinApp 진입점
├── MyPaint.rc / Resource.h          # [무수정] .rc 인코딩 보호 원칙 유지
├── MyPaint.vcxproj / .filters       # [수정] 신규 Processing/* 파일 등록
│
├── Core/                            # [Layer 0 & 2] 데이터 뷰 · 버퍼 · 히스토리
│   ├── ImageView.h                  # [무수정][Layer 0] 순수 C++ 32bpp 원시 픽셀 뷰
│   ├── PaintTypes.h                 # [수정][Layer 2] 우측 Vision 패널용 동적 CtrlId 상수 추가
│   ├── CanvasBuffer.h / .cpp        # [무수정][Layer 2] 32bpp BGRA CImage 래퍼 (GetConstImageView 재사용)
│   └── HistoryManager.h / .cpp      # [무수정][Layer 2] 스냅샷 Undo/Redo (Commit 시 그대로 호출)
│
├── Processing/                      # [Layer 1] 순수 C++ 영상처리 (MFC/Win32 의존 0%)
│   ├── IImageFilter.h               # [무수정] 단일 필터 확장 인터페이스 유지
│   ├── FloodFill.h / .cpp           # [무수정] 1단계 비재귀 스캔라인 Flood Fill
│   ├── GrayImage.h                  # [신규] 8bpp 1채널 연속 메모리 버퍼 (std::vector<uint8_t>)
│   ├── VisionTypes.h                # [신규] PipelineConfig, BlobFeature, StageTimings, PipelineResult
│   ├── VisionFilters.h / .cpp       # [신규] ToGrayscale, GrayToBgra, GaussianBlur3x3, MedianBlur3x3, SobelEdge
│   ├── Threshold.h / .cpp           # [신규] ComputeOtsuThreshold, ApplyThreshold
│   ├── Morphology.h / .cpp          # [신규] Erode, Dilate, Opening, Closing (3x3 / 5x5)
│   ├── BlobAnalyzer.h / .cpp        # [신규] 비재귀 2-Pass CCL (Union-Find) 및 BlobFeature 추출
│   └── VisionPipeline.h / .cpp      # [신규] Stage 1~4 오케스트레이터 및 단계별 시간 측정
│
├── Tools/                           # [무수정][Layer 3] 1단계 그리기 도구 (ITool, Freehand, Shape, Fill)
│
└── UI/                              # [Layer 4] 캔버스 뷰 및 메인 대화상자
    ├── CanvasWnd.h / .cpp           # [수정] 비파괴 Vision 프리뷰 버퍼, Blob 오버레이 렌더, Commit/Cancel API
    └── (루트) MyPaintDlg.h / .cpp   # [수정] 우측 토글형 Vision 패널 동적 생성, 슬라이더 디바운스 타이머 연결
```

## 클래스 / 모듈별 단일 책임 (SRP)

| 계층 | 모듈 / 클래스 | 단일 책임 (SRP) |
|---|---|---|
| **Layer 1** | `Processing::GrayImage` | 8bpp 단일 채널 영상의 연속 메모리(`std::vector<uint8_t>`) 소유 및 경계 안전 픽셀 접근 제공 |
| **Layer 1** | `Processing::VisionFilters` | `ImageView ↔ GrayImage` 포맷 변환, 3×3 Gaussian/Median 노이즈 제거, Sobel 엣지 그래디언트 연산 |
| **Layer 1** | `Processing::Threshold` | 256-bin 히스토그램 기반 Otsu 최적 임계값 산출 및 수동/자동 이진화(Invert 포함) 수행 |
| **Layer 1** | `Processing::Morphology` | 3×3 / 5×5 구조 요소 기반 침식·팽창 및 합성 연산(Opening/Closing) 수행 |
| **Layer 1** | `Processing::BlobAnalyzer` | 비재귀 2-Pass CCL(Union-Find)로 8-연결 객체 라벨링 및 면적·무게중심·바운딩박스 추출 |
| **Layer 1** | `Processing::VisionPipeline` | `PipelineConfig`에 따라 Stage 1~4를 순차 실행하고 단계별 뷰 이미지·Blob 목록·소요 시간(`StageTimings`) 반환 |
| **Layer 4** | `CanvasWnd` *(확장)* | 원본 `m_buffer`를 보호한 채 `m_visionPreviewBuffer` + `m_detectedBlobs` 오버레이를 더블 버퍼링으로 렌더링하고, Commit 시 `HistoryManager`에 스냅샷 기록 후 확정 |
| **Layer 4** | `CMyPaintDlg` *(확장)* | 우측 접이식 Vision 패널 컨트롤 동적 생성, `WM_TIMER` 디바운스로 파라미터 변경 전달, 검출 요약(객체 수·자동 임계값·처리 ms) 표시 |

---

# 2. 시퀀스 다이어그램 (Mermaid)

## 1) 비파괴 실시간 미리보기 흐름

```mermaid
sequenceDiagram
    actor User
    participant Dlg as CMyPaintDlg (Vision Panel)
    participant Timer as WM_TIMER (Debounce 40ms)
    participant Canvas as CanvasWnd
    participant Pipe as Processing::VisionPipeline
    participant Buf as m_visionPreviewBuffer

    User->>Dlg: 파라미터 변경 (슬라이더 / 체크박스 / 뷰 모드)
    Dlg->>Timer: SetTimer(kVisionDebounceTimer, 40ms)
    Note over Dlg,Timer: 연속 드래그 중 이전 타이머 덮어쓰기

    Timer-->>Dlg: OnTimer() 만료
    Dlg->>Timer: KillTimer(kVisionDebounceTimer)
    Dlg->>Canvas: UpdateVisionPreview(config)

    Canvas->>Pipe: Run(m_buffer.GetConstImageView(), config)
    Note right of Canvas: 원본 m_buffer는 읽기 전용 (비파괴)
    activate Pipe
    Pipe->>Pipe: Stage 1~4 GrayImage 순수 C++ 연산 + steady_clock 측정
    Pipe-->>Canvas: PipelineResult (previewGray, blobs, timings, appliedThreshold)
    deactivate Pipe

    alt 뷰 모드가 OriginalWithOverlay인 경우
        Canvas->>Canvas: m_visionPreviewActive = true (원본 출력 + Blob 오버레이)
    else 중간 단계 뷰 (Preprocess / Segment / Morphology)
        Canvas->>Buf: RenderGrayToBgra(result.previewGray, previewView)
    end

    Canvas->>Canvas: m_detectedBlobs 갱신 및 Invalidate(FALSE)
    Canvas->>Canvas: OnPaint() 더블 버퍼링 출력 (영상 + Blob 박스/중심점/ID)
    Canvas-->>Dlg: 콜백으로 요약 결과 통지 (객체 수, Otsu 값, ms)
    Dlg->>Dlg: 패널 요약 텍스트 갱신
```

## 2) 결과 적용(Commit) 및 Undo/Redo 연동 흐름

```mermaid
sequenceDiagram
    actor User
    participant Dlg as CMyPaintDlg
    participant Canvas as CanvasWnd
    participant Hist as HistoryManager
    participant Orig as m_buffer (CanvasBuffer)

    User->>Dlg: [캔버스에 적용] 버튼 클릭
    Dlg->>Canvas: CommitVisionPreview(includeOverlay)

    Canvas->>Hist: PushSnapshot(m_buffer)
    Note right of Hist: 적용 직전 원본 스냅샷 저장 (Redo 스택 초기화)

    alt 중간 단계 뷰 적용
        Canvas->>Orig: m_visionPreviewBuffer 내용을 m_buffer로 복사
    else 원본 + 오버레이 적용
        Canvas->>Orig: 원본 m_buffer 유지
    end

    opt includeOverlay == true AND showOverlay == true
        Canvas->>Orig: ScopedDC로 Blob 바운딩박스·중심점·ID 확정 렌더링
        Canvas->>Orig: EnsureOpaqueAlpha()
    end

    Canvas->>Canvas: Vision 프리뷰 모드 종료 및 Invalidate(FALSE)
    Canvas-->>Dlg: OnStateChanged() 통지 (Undo 버튼 활성화)

    User->>Dlg: Ctrl+Z (실행 취소)
    Dlg->>Canvas: Undo()
    Canvas->>Hist: Undo(m_buffer)
    Hist-->>Orig: 적용 직전 원본 버퍼로 즉시 복구
    Canvas->>Canvas: Invalidate(FALSE)
```

## 3) 파이프라인 내부 데이터 변환 흐름

```mermaid
flowchart LR
    Src["원본 ImageView (32bpp BGRA)"] --> Gray["ToGrayscale (BT.601)"]
    Gray --> G1["GrayImage (8bpp 연속 버퍼)"]

    G1 --> S1["Stage 1: Denoise (None / Gaussian3x3 / Median3x3)"]
    S1 --> G2["GrayImage (전처리 결과)"]

    G2 --> S2{"Stage 2: SegmentMode"}
    S2 -- "Binarize" --> Otsu["Otsu 또는 수동 Threshold (+ Invert)"]
    S2 -- "SobelEdge" --> Sobel["Sobel Gx/Gy 크기 + Threshold"]
    Otsu --> G3["GrayImage (이진 마스크 0/255)"]
    Sobel --> G3

    G3 --> S3["Stage 3: Morphology (Erode / Dilate / Open / Close)"]
    S3 --> G4["GrayImage (정제 마스크)"]

    G4 --> S4["Stage 4: 2-Pass CCL (8-연결 Union-Find)"]
    S4 --> Blobs["BlobFeature 목록 (ID, Area, Centroid, BBox)"]

    G2 -. "Preprocess 뷰" .-> Select["PipelineViewMode 선택"]
    G3 -. "Segment 뷰" .-> Select
    G4 -. "Morphology 뷰" .-> Select
    Select --> OutConv["GrayToBgra (Alpha = 0xFF)"]
    OutConv --> Dst["출력 ImageView (32bpp BGRA 프리뷰)"]
```

---

# 3. 데이터 모델 (C++ 핵심 구조체/인터페이스 명세)

모든 구조체는 **C++14 표준 라이브러리만 사용**하며(`Processing/GrayImage.h`, `Processing/VisionTypes.h`, `Processing/VisionPipeline.h`), MFC/Win32 타입을 일절 포함하지 않습니다.

## C++ 핵심 타입 및 인터페이스 정의

```cpp
// Processing/GrayImage.h
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace Processing
{
    struct GrayImage
    {
        int width = 0;
        int height = 0;
        std::vector<std::uint8_t> pixels;

        bool IsValid() const noexcept
        {
            return width > 0 && height > 0 &&
                   pixels.size() == static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
        }

        void Resize(int w, int h, std::uint8_t fillValue = 0u)
        {
            if (w <= 0 || h <= 0)
            {
                width = 0;
                height = 0;
                pixels.clear();
                return;
            }
            width = w;
            height = h;
            pixels.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), fillValue);
        }

        std::uint8_t* RowPtr(int y) noexcept
        {
            return pixels.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(width);
        }

        const std::uint8_t* RowPtr(int y) const noexcept
        {
            return pixels.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(width);
        }

        std::uint8_t& At(int x, int y) noexcept { return RowPtr(y)[x]; }
        std::uint8_t At(int x, int y) const noexcept { return RowPtr(y)[x]; }
    };
}
```

```cpp
// Processing/VisionTypes.h
#pragma once

#include "GrayImage.h"
#include <cstdint>
#include <vector>

namespace Processing
{
    enum class DenoiseMode
    {
        None = 0,
        Gaussian3x3,
        Median3x3
    };

    enum class SegmentMode
    {
        Binarize = 0,
        SobelEdge
    };

    enum class MorphOp
    {
        None = 0,
        Erode,
        Dilate,
        Open,
        Close
    };

    enum class PipelineViewMode
    {
        OriginalWithOverlay = 0,
        Preprocess,
        Segment,
        Morphology
    };

    struct PipelineConfig
    {
        DenoiseMode denoiseMode = DenoiseMode::None;

        SegmentMode segmentMode = SegmentMode::Binarize;
        bool useOtsu = true;
        int threshold = 128;          // [0, 255]
        bool invertForeground = true; // 흰 배경 위 어두운 객체 전경화

        MorphOp morphOp = MorphOp::None;
        int morphKernelSize = 3;      // 3 또는 5
        int morphIterations = 1;      // [1, 3]

        bool enableCcl = true;
        int minBlobArea = 30;         // [1, 50000] px
        int maxBlobCount = 2000;      // 과다 검출 방어 상한

        PipelineViewMode viewMode = PipelineViewMode::OriginalWithOverlay;
        bool showOverlay = true;
    };

    struct BlobFeature
    {
        int id = 0;             // 1-based 순번 (면적 내림차순 정렬)
        int x = 0;              // 바운딩박스 좌상단 X (px)
        int y = 0;              // 바운딩박스 좌상단 Y (px)
        int width = 0;          // 바운딩박스 너비 (px, >= 1)
        int height = 0;         // 바운딩박스 높이 (px, >= 1)
        int area = 0;           // 전경 픽셀 수 (px^2, >= minBlobArea)
        double centroidX = 0.0; // 무게중심 X (px, [x, x + width - 1])
        double centroidY = 0.0; // 무게중심 Y (px, [y, y + height - 1])
    };

    struct StageTimings
    {
        double preprocessMs = 0.0;
        double segmentMs = 0.0;
        double morphologyMs = 0.0;
        double cclMs = 0.0;
        double totalMs = 0.0;
    };

    struct PipelineResult
    {
        bool success = false;
        int appliedThreshold = 0;          // 실제 적용된 임계값 (Otsu 계산 결과 포함)
        bool blobLimitReached = false;     // maxBlobCount 상한 도달 여부
        GrayImage previewGray;             // viewMode != OriginalWithOverlay 일 때 유효
        std::vector<BlobFeature> blobs;    // 면적 내림차순 정렬된 검출 객체 목록
        StageTimings timings;
    };
}
```

```cpp
// Processing/VisionPipeline.h
#pragma once

#include "../Core/ImageView.h"
#include "VisionTypes.h"

namespace Processing
{
    class VisionPipeline
    {
    public:
        static PipelineResult Run(const ImageView& src, const PipelineConfig& config);
        static bool RenderGrayToBgra(const GrayImage& gray, ImageView& dst);
    };
}
```

## 필드 타입 · 단위 · 유효 범위 / 불변 조건

| 구조체 | 필드 | 타입 | 단위 | 유효 범위 / 불변 조건 |
|---|---|---|---|---|
| `GrayImage` | `width`, `height` | `int` | px | `> 0` 일 때만 유효; `pixels.size() == width * height` 항상 보장 |
| `GrayImage` | `pixels` | `std::vector<uint8_t>` | 밝기값 | `[0, 255]`, 행 우선(Row-Major) 연속 배치, 패딩 없음 (`stride == width`) |
| `PipelineConfig` | `threshold` | `int` | 밝기값 | `[0, 255]` 범위로 내부 클램핑 (`useOtsu == true`이고 `Binarize` 모드면 무시) |
| `PipelineConfig` | `morphKernelSize` | `int` | px | `{3, 5}`만 허용 (그 외 입력은 가장 가까운 유효 홀수 `3` 또는 `5`로 정규화) |
| `PipelineConfig` | `morphIterations` | `int` | 회 | `[1, 3]` 클램핑 |
| `PipelineConfig` | `minBlobArea` | `int` | px² | `>= 1` (상한 `50000`) |
| `PipelineConfig` | `maxBlobCount` | `int` | 개 | `>= 1` (기본 `2000`, 초과 시 `blobLimitReached = true` 설정 후 안전 종료) |
| `BlobFeature` | `id` | `int` | 순번 | `1 ~ blobs.size()`, 면적(`area`) 내림차순 정렬 후 부여 |
| `BlobFeature` | `x`, `y`, `width`, `height` | `int` | px | `0 <= x`, `0 <= y`, `x + width <= imgW`, `y + height <= imgH`, `width >= 1`, `height >= 1` |
| `BlobFeature` | `area` | `int` | px² | `minBlobArea <= area <= width * height` |
| `BlobFeature` | `centroidX`, `centroidY` | `double` | px | `x <= centroidX < x + width`, `y <= centroidY < y + height` |
| `StageTimings` | `*Ms` | `double` | ms | `>= 0.0`, `totalMs >= preprocessMs + segmentMs + morphologyMs + cclMs` |
| `PipelineResult` | `appliedThreshold` | `int` | 밝기값 | `[0, 255]` (Otsu 사용 시 산출된 최적 임계값을 UI 슬라이더/라벨 피드백용으로 반환) |

---

# 4. 성능 · 안정성 · 아키텍처 제약 고려사항

| 구분 | 항목 | 설계 및 구현 전략 |
|---|---|---|
| **AGENTS.md 제약** | `.rc` 인코딩 보호 | `MyPaint.rc`는 무수정 유지. 우측 Vision 패널의 체크박스·콤보박스·슬라이더·적용/닫기 버튼은 전부 `CMyPaintDlg::OnInitDialog()`에서 동적 `Create()`하고 ID는 `Core/PaintTypes.h`에 정의 |
| **AGENTS.md 제약** | 레이어 단방향 의존 | `Processing/*` 헤더는 `Core/ImageView.h`와 STL만 포함(MFC/Win32 타입 0%). `.cpp`는 MSVC PCH 규칙상 `#include "pch.h"` 선행하되 구현부는 표준 C++ 타입만 사용 |
| **AGENTS.md 제약** | 빌드 및 경고 수준 | `Debug|x64` / `Release|x64` 양쪽 정적 MFC/CRT 링크 유지, `C++14` + `/W4` + `ConformanceMode=true` 기준 경고 0개 (`static_cast` 명시, 미사용 매개변수 처리) |
| **AGENTS.md 제약** | Enter / ESC 및 GDI 안전 | 패널 컨트롤에 포커스가 있어도 `Enter`/`ESC`로 창이 닫히지 않도록 `PreTranslateMessage` 유지(`ESC`는 Vision 프리뷰 취소로 활용). Commit 시 오버레이 렌더링은 `CanvasBuffer::ScopedDC` + `SelectObject` 원복 + `EnsureOpaqueAlpha()` 보장 |
| **성능 최적화** | 8bpp 연속 메모리 연산 | 입구에서 `ImageView(32bpp)` → `GrayImage(8bpp)` 1회 변환 후 전 단계를 1채널 연속 배열에서 처리하여 메모리 대역폭 75% 절감 및 CPU 캐시 적중률 극대화 |
| **성능 최적화** | 정수 기반 연산 및 핑퐁 버퍼 | Grayscale 변환은 부동소수점 대신 `(77*R + 150*G + 29*B) >> 8` 정수 연산 사용. 모폴로지 반복 시 매회 재할당하지 않고 2개의 `GrayImage` 핑퐁(swap) 버퍼 재사용. Otsu는 256-bin 히스토그램 $O(W \cdot H + 256)$ 단일 패스로 계산 |
| **성능 최적화** | 슬라이더 디바운스 | 임계값·최소 면적 슬라이더 드래그 시 `WM_HSCROLL`마다 즉시 재계산하지 않고 `WM_TIMER`(40ms) 디바운스를 적용해 UI 프레임 드랍 방지 |
| **메모리 / 포맷 안전** | Bottom-Up DIB 음수 `pitch` | `ImageView` 읽기/쓰기 시 반드시 `RowPtr(y)` (`bits + static_cast<ptrdiff_t>(y) * pitch`) 사용. `pitch > 0` 또는 `pitch == width * 4` 가정을 절대 하지 않음 |
| **경계 및 예외 방어** | 이미지 경계 클램핑 | Gaussian/Median/Sobel/Morphology의 3×3·5×5 커널이 이미지 외곽을 참조할 때 좌표 클램핑(`clamp(x, 0, width - 1)`) 적용(Replicate Padding)하여 메모리 침범 원천 차단 및 경계 흑선 아티팩트 최소화 |
| **경계 및 예외 방어** | 빈 이미지 / `0x0` 방어 | `Run()` 진입 직후 `!src.IsValid()` 검사하여 `PipelineResult{ success = false }` 조기 반환. 모든 루프 및 `Otsu`(전경/배경 픽셀 합 0인 단색 이미지)에서 0 나누기(Zero-Division) 방어 |
| **경계 및 예외 방어** | 비재귀 CCL 및 과다 Blob 방어 | 재귀 DFS/BFS 대신 **2-Pass Union-Find(Path Compression + Union by Rank)**를 `std::vector<int>` 힙 메모리로 구현해 대용량 이미지에서도 Stack Overflow 불가능. 노이즈가 극심한 이미지에서 수만 개 Blob이 생성될 경우 `maxBlobCount`(2000개)에서 안전하게 절단하고 `blobLimitReached` 플래그를 UI에 경고 표시 |
| **경계 및 예외 방어** | Sobel 포화 클램핑 | `|Gx| + |Gy|` 결과가 `255`를 초과할 수 있으므로 `std::min(255, mag)` 포화(Saturation) 클램핑 후 `uint8_t` 저장 |

---

# 5. 단계별 구현 로드맵 (Step 1 ~ 5)

모든 단계는 **`MyPaint.vcxproj` / `MyPaint.vcxproj.filters` 등록**, **`AGENTS.md` 레이어 의존성 및 `.rc` 무수정 검증**, **`Debug|x64` 및 `Release|x64` MSBuild 무오류·무경고(`/W4`) 통과**를 공통 완료 기준으로 삼습니다.

## 로드맵 요약

| 단계 | 목표 | 핵심 산출물 |
|---|---|---|
| **Step 1** | 기반 데이터 구조 및 전처리/분할 | `GrayImage`, `VisionTypes`, `VisionFilters`(Grayscale/Gaussian/Median/Sobel), `Threshold`(Otsu/Manual) |
| **Step 2** | 모폴로지 및 특징 추출 | `Morphology`(Erode/Dilate/Open/Close), `BlobAnalyzer`(비재귀 2-Pass CCL Union-Find) |
| **Step 3** | 파이프라인 통합 및 성능 측정 | `VisionPipeline`(Stage 1~4 연결, `steady_clock` 단계별/전체 ms 측정, `RenderGrayToBgra`) |
| **Step 4** | 비파괴 프리뷰 & 오버레이 렌더링 | `CanvasWnd` 프리뷰 버퍼, Blob 박스/중심점/ID 오버레이, `HistoryManager` 연동 Commit/Cancel |
| **Step 5** | 동적 Vision UI 패널 연동 | `PaintTypes` 동적 ID, `MyPaintDlg` 우측 토글형 Vision 패널, `WM_TIMER` 디바운스, 뷰 전환·요약/ms 표시 |

---

## Step 1: 기반 데이터 구조 및 전처리 / 분할

- **추가/수정 파일**
  - `[신규]` `MyPaint/Processing/GrayImage.h`
  - `[신규]` `MyPaint/Processing/VisionTypes.h`
  - `[신규]` `MyPaint/Processing/VisionFilters.h`, `MyPaint/Processing/VisionFilters.cpp`
  - `[신규]` `MyPaint/Processing/Threshold.h`, `MyPaint/Processing/Threshold.cpp`
  - `[수정]` `MyPaint/MyPaint.vcxproj`, `MyPaint/MyPaint.vcxproj.filters`
- **완료 기준**
  - `ImageView`(음수 `pitch` 포함) ↔ `GrayImage`(8bpp 연속 메모리) 변환 및 `RenderGrayToBgra` 구현 완료
  - BT.601 정수 Grayscale, 경계 클램핑 적용 `Gaussian 3x3` / `Median 3x3`, 포화 클램핑 적용 `Sobel 3x3` 구현 완료
  - 256-bin 히스토그램 기반 `ComputeOtsuThreshold`(단색 0-나누기 방어 포함) 및 `ApplyThreshold`(`invertForeground` 지원) 구현 완료
  - `MyPaint.vcxproj` 등록 및 `Debug|x64` / `Release|x64` 경고 0개 빌드 통과
- **검증 방법**
  - `#include` 정적 검사로 `Processing/*` 헤더 내 MFC/Win32 의존 0% 확인
  - MSBuild `Debug|x64` 및 `Release|x64` `/W4` 빌드 무경고 통과 확인

---

## Step 2: 모폴로지 및 특징 추출 (2-Pass CCL)

- **추가/수정 파일**
  - `[신규]` `MyPaint/Processing/Morphology.h`, `MyPaint/Processing/Morphology.cpp`
  - `[신규]` `MyPaint/Processing/BlobAnalyzer.h`, `MyPaint/Processing/BlobAnalyzer.cpp`
  - `[수정]` `MyPaint/MyPaint.vcxproj`, `MyPaint/MyPaint.vcxproj.filters`
- **완료 기준**
  - `Erode`, `Dilate`, `Opening`, `Closing` 구현 완료 (`3x3` / `5x5` 커널, `1~3`회 반복, 핑퐁 버퍼 재사용, 경계 클램핑)
  - 비재귀 **2-Pass Connected Component Labeling (8-연결, Union-Find Path Compression + Union by Rank)** 구현 완료
  - `minBlobArea` 필터링, `maxBlobCount`(2000개) 상한 절단 및 `blobLimitReached` 플래그 설정, 면적 내림차순 정렬 후 1-based `id`·`centroid`·바운딩박스 산출 완료
  - `MyPaint.vcxproj` 등록 및 `Debug|x64` / `Release|x64` 경고 0개 빌드 통과
- **검증 방법**
  - 재귀 호출 미사용 및 `Processing/*` MFC/Win32 의존 0% 확인
  - 경계/빈 이미지(`0x0`)/단색 이미지 방어 코드 점검 + `Debug|x64` / `Release|x64` MSBuild 무경고 통과 확인

---

## Step 3: 파이프라인 통합 및 성능 측정

- **추가/수정 파일**
  - `[신규]` `MyPaint/Processing/VisionPipeline.h`, `MyPaint/Processing/VisionPipeline.cpp`
  - `[수정]` `MyPaint/MyPaint.vcxproj`, `MyPaint/MyPaint.vcxproj.filters`
- **완료 기준**
  - `VisionPipeline::Run(const ImageView& src, const PipelineConfig& config)`에서 Stage 1 → 2 → 3 → 4 순차 실행 및 `PipelineViewMode`에 따른 `previewGray` 반환 완료
  - `std::chrono::steady_clock`으로 `preprocessMs`, `segmentMs`, `morphologyMs`, `cclMs`, `totalMs` 정밀 측정 완료
  - 잘못된 입력(`!src.IsValid()`) 조기 반환 및 설정값 클램핑(`threshold`, `morphKernelSize`, `morphIterations`, `minBlobArea`, `maxBlobCount`) 완료
  - `MyPaint.vcxproj` 등록 및 `Debug|x64` / `Release|x64` 경고 0개 빌드 통과
- **검증 방법**
  - `VisionPipeline`이 `Core/ImageView.h`와 `Processing/*` 외 어떤 상위 계층도 참조하지 않음을 확인
  - `Debug|x64` / `Release|x64` MSBuild 무경고 통과 확인

---

## Step 4: 비파괴 프리뷰 & 오버레이 렌더링 (`CanvasWnd`)

- **추가/수정 파일**
  - `[수정]` `MyPaint/UI/CanvasWnd.h`, `MyPaint/UI/CanvasWnd.cpp`
- **완료 기준**
  - `UpdateVisionPreview(const Processing::PipelineConfig&)`, `ClearVisionPreview()`, `CommitVisionPreview(bool includeOverlay)`, `IsVisionPreviewActive()` 구현 완료
  - 프리뷰 활성화 중 원본 `m_buffer`는 절대 수정하지 않고, `OnPaint()` 더블 버퍼링 내에서 `[원본 또는 m_visionPreviewBuffer] → [Blob 바운딩박스·중심점 십자·ID 라벨 오버레이]` 렌더링 완료
  - `CommitVisionPreview()` 호출 시 `m_history.PushSnapshot(m_buffer)` 후 확정(`ScopedDC` + GDI 객체 복원 + `EnsureOpaqueAlpha()`)하여 `Ctrl+Z` / `Ctrl+Y` 완벽 연동
  - 프리뷰 중 마우스 그리기를 시작하거나 `ESC` 입력 시 프리뷰가 안전하게 해제되도록 일관성 보장
  - `Debug|x64` / `Release|x64` 경고 0개 빌드 통과
- **검증 방법**
  - `CanvasWnd`가 `MyPaintDlg`를 직접 `#include`하지 않고 콜백으로 결과를 통지하는지 확인
  - `Debug|x64` / `Release|x64` MSBuild 무경고 통과 확인

---

## Step 5: 동적 Vision UI 패널 연동 (`MyPaintDlg`)

- **추가/수정 파일**
  - `[수정]` `MyPaint/Core/PaintTypes.h` (Vision 패널 컨트롤 ID 상수 및 디바운스 타이머 ID 추가)
  - `[수정]` `MyPaint/MyPaintDlg.h`, `MyPaint/MyPaintDlg.cpp`
- **완료 기준**
  - `MyPaint.rc` 무수정 유지, 상단 도구바에 `[비전 검사]` 토글 버튼 및 우측 접이식 Vision 패널 동적 `Create()` 완료 (DPI 스케일링 및 `OnSize` 반응형 레이아웃 반영)
  - 패널 구성:
    - Stage 1: 노이즈 제거 콤보(`없음` / `Gaussian 3x3` / `Median 3x3`)
    - Stage 2: 분할 모드(`이진화` / `Sobel 엣지`), `Otsu 자동` 체크박스, 임계값 슬라이더(`0~255`), `어두운 객체(반전)` 체크박스(기본 ON)
    - Stage 3: 모폴로지 연산(`없음` / `침식` / `팽창` / `열기` / `닫기`), 커널(`3x3` / `5x5`), 반복(`1~3`)
    - Stage 4: `Blob 검출` / `오버레이 표시` 체크박스, 최소 면적 슬라이더
    - 뷰 전환 콤보(`원본+오버레이` / `전처리` / `분할·엣지` / `모폴로지`)
    - 결과 요약 라벨(검출 객체 수, 적용 임계값, 단계별/총 처리 시간 `ms`, 상한 도달 경고) 및 `[캔버스에 적용]` / `[닫기(취소)]` 버튼
  - 슬라이더 드래그 시 `WM_TIMER`(40ms) 디바운스 적용, `Enter`/`ESC` 창 닫힘 차단 유지(`ESC` 시 프리뷰 취소)
  - `Debug|x64` / `Release|x64` 경고 0개 빌드 통과 및 `x64\Release\MyPaint.exe` 최종 실행 검증
- **검증 방법**
  - `MyPaint/MyPaint.rc` 무변경 확인 및 전 계층 `#include` 의존성 점검
  - 시나리오 통합 테스트: ① 도형+잡점 그리기 → Median/Opening으로 잡점 제거 확인 ② 끊긴 사각형 → Closing으로 연결 확인 ③ Sobel 엣지 추출 확인 ④ `[캔버스에 적용]` → `Ctrl+Z` / `Ctrl+Y` 원복 확인 ⑤ `Enter`/`ESC` 창 유지 확인
