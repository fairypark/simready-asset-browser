# SimReady Asset Browser 0.1.3 Beta 검증 보고서

> 이 문서는 0.1.3의 정적 메시 검증 기록이다. 이후 별도 물리 액터와 게임 실행 검사는 [0.1.4 물리 및 게임 쿠킹](PhysicsAndCooking.ko.md)을 참조한다.

2026-12-31 · UE 5.9.0 Win64 · NVIDIA 공개 소품 2종

**에디터에서 정적 메시를 검색하고 선택해 배치하는 경로를 확인했다.** 테이프는 한국어와 영어 에디터에서 Windows 마우스로, 상자는 별도 에디터에서 Slate 자동 입력으로 배치했다. 같은 메시를 기준으로 배치 전, 드롭, 실행 취소, 다시 실행, 최종 실행 취소 순서의 액터 수는 0 → 1 → 0 → 1 → 0이었다. 물리 시뮬레이션 동등성은 충족하지 못했다.

[원격 카드 드래그](Evidence/v013-en-remote.png) · [기존 메시 드래그](Evidence/v013-ko-handle.png) · [우클릭 메뉴](Evidence/v013-context-menu.png) · [캐시 관리](Evidence/v013-cache-panel.png) · [상자 배치](Evidence/v013-box.png)

## 설치본과 빌드

- UE 5.9.0 정식판 CL 61469031, MSVC 14.44.35228, Windows SDK 10.0.26100.0, UE 내장 Python 3.13.17. Win64 Development Editor에서 [BuildPlugin](Evidence/v013-build.txt)으로 빌드했다. 제품은 Editor 모듈 하나이며 USDImporter와 PythonScriptPlugin의 대상은 Editor로 제한했다. 테스트 모듈 `SRBrowserCheck`는 제품에 포함하지 않았다.
- 마우스 검증에 사용한 로컬 설치 ZIP의 SHA-256은 `18a59f0ce0d995fd7562812cbbe0ff32970aa594abc2e24076258463b6d298ee`다. 6개 일회용 프로젝트의 설치 파일 12개씩을 ZIP 원본과 바이트 단위로 대조했다.
- GitHub용 빌드 키트의 SHA-256은 `fdbe07a4b1f7cbba898f495661d0e4bb3a9c53e75e7b7776e7f60e51f5c0c17e`다. 공백이 있는 새 경로에 풀고 `Build.cmd -Engine`으로 [다시 빌드](Evidence/v013-kit-build.txt)했다. UAT 50초는 이 PC에서 한 번 측정한 값이다. 빌드마다 ZIP과 DLL 전체 해시는 달라질 수 있다. DLL을 제외한 11개 파일과 DLL의 `.text` 영역 505,856 B는 마우스 검증 빌드와 일치했다.
- 재빌드한 ZIP으로 [독립 실행 검사](Evidence/v013-kit-standalone.txt)를 했다. 프로젝트에서 Fab, AIAssistant, AllToolsets, ModelContextProtocol, MCPClientToolset을 끈 상태로 마운트 목록을 대조했다. 영어 원격 드롭, 취소, 재시도, 임포트, 배치, Undo·Redo가 통과했고 해당 에디터 로그에는 `Error:`가 없었다.
- 개별 프로젝트, 사용자용 엔진 설정, 다른 도구의 저장소를 시험 대상으로 쓰지 않았다. 프로젝트와 캐시를 임시 경로에 분리했다. 로그에는 해당 검사에 필요한 줄만 발췌했으며 로컬 경로와 메모리 주소를 제외했다.

## 사용자 동작

기본 테스트 맵을 복제해 `/Game/DragLab`을 만들었다. 테스트 모듈이 플러그인의 등록된 탭을 열고 검색을 준비했다. 마우스 시험은 Windows에서 Computer Use로 버튼을 누르고 끌어 놓았다. 이때 Slate 자동 드래그와 카메라 앞 배치 함수는 호출하지 않았다. `OnNewActorsDropped`의 메시와 월드에 1초 뒤에도 남은 액터를 대조했다. Undo·Redo와 최종 Undo는 테스트 모듈이 에디터 트랜잭션 API로 실행했다.

| 검사 | 판정과 관측 결과 |
|---|---|
| [공개 목록](Evidence/v013-catalog.png)과 [한국어 검색](Evidence/v013-ko-import.txt) | 통과. 실시간 등록 인덱스 2,748건, 첫 페이지 8건, `tape_clear` 2건, 즐겨찾기 필터 1건. 같은 버전을 다시 찾았을 때 UAsset 6개를 유지했다. |
| [한국어 탭](Evidence/v013-ko-tab.png)에서 기존 메시 | 통과. 0.1.2의 첫 시도에서 드롭되지 않았던 **뷰포트로 드래그** 상세 영역을 고친 후 실제 마우스로 (-200, -160, 0) cm에 [배치](Evidence/v013-ko-handle.png)했다. [로그](Evidence/v013-ko-handle.txt) |
| [영어 탭](Evidence/v013-en-tab.png)에서 원격 카드 | 통과. **Remote** 카드에서 시작해 [진행 표시](Evidence/v013-en-progress.png)를 거쳐 (-190, -160, 0) cm에 [배치](Evidence/v013-en-remote.png)했다. 예약에서 드롭 이벤트까지 4.094초가 걸렸다. 새 캐시 1회 실측이다. [로그](Evidence/v013-en-remote.txt) |
| 콘텐츠 브라우저와 [우클릭 메뉴](Evidence/v013-context-menu.png) | 통과. 가져온 메시로 이동한 뒤 마우스 우클릭으로 버전을 확인했다. 원본 메뉴를 누르자 웹 브라우저에서 [해당 버전의 패키지](https://huggingface.co/datasets/nvidia/simready-assets/blob/653d91e182011f357cf1644013cc94ddf194d349/tape_clear_a01/com.nvidia.simready.packaging.json)가 열렸다. |
| 귀속 문구 복사 | 통과. [우클릭 메뉴](Evidence/v013-paste-1.png)와 [상세 패널](Evidence/v013-paste-2.png) 각각 다른 초기 문구를 먼저 클립보드에 복사한 다음 제품의 버튼을 사용했다. 검사용 입력란에 Ctrl+V한 결과가 두 번 모두 `Attribution.json`에서 따로 구성한 5줄과 일치했다. 줄바꿈 정규화 후 391자였다. [로그](Evidence/v013-ko-actions.txt) |
| [SSD 캐시](Evidence/v013-cache-panel.png) | 통과. 한국어 **폴더 열기**가 격리한 `unreal-v1`을 탐색기에 열었다. 잠금 파일 제외 59개, 9,450,010 B로 표시된 9.01 MiB와 일치했다. 영어에서는 다운로드 전 29개 5.46 MiB, 다운로드 후 다시 Measure를 눌러 56개 8.44 MiB를 확인했다. 외부 브라우저와 탐색기 화면은 공개 자료에서 제외했다. |
| [취소](Evidence/v013-cancel.png) 및 재시도 | 통과. 별도 한국어 에디터에서 Slate 입력으로 원격 드롭 후 취소했다. 최초 드롭 약 1.5초 뒤 액터 0개, 가져온 파일 0개였다. 다시 드롭하자 배치와 Undo·Redo가 통과했다. [로그](Evidence/v013-cancel-retry.txt) |
| [버튼과 네이티브 드래그](Evidence/v013-en-button.txt) | 통과. 카메라 앞 배치와 기존 메시의 `FAssetDragDropOp`를 별도 영어 환경에서 확인했다. `SR_CHECK PASS imported=0`의 0은 임포트 직후 배치된 액터 수다. |
| [자동 재임포트 안내 대조](Evidence/v013-reimport-ab.txt) | 수정 전 UE가 새 JSON의 임포트를 제안했다. 수정 후 방금 쓴 출처 기록만 재임포트 관리자에 알렸다. 약 17.5초간 68회 관찰해 알림이 없었고 키트 재빌드에서도 69회 관찰해 재발하지 않았다. |

## 원본과 임포트 결과

두 모델 모두 원본 단위 1 m, Z up, 검사된 USD 레이어 15개, 가져온 Static Mesh 1개와 머티리얼 인스턴스 2개, 텍스처 3개다. 아래 치수는 에디터에서 다시 읽은 메시의 전체 크기이며 단위 스케일에서 원본의 축별 크기와 0.001 cm 이내로 일치했다. 피벗은 둘 다 바닥 중앙이었다. [저장 에셋 검사 JSON](Evidence/v013-saved.json)

| 항목 | [tape_clear_a01](Evidence/v013-tape.png) | [box_cardboard_a01](Evidence/v013-box.png) |
|---|---|---|
| 액터 실측 로그 | [마우스 드롭](Evidence/v013-en-remote.txt) | [Slate 드롭](Evidence/v013-box.txt) |
| 크기 cm | 9.987179 × 9.987181 × 5.024123 | 69.943512 × 52.115177 × 50.992710 |
| 중심 Z cm | 2.512061 | 25.496355 |
| 원본 24경로 합계 | 3,080,562 B | 18,048,644 B |
| 다운로드와 재사용 | 브라우저 19개 다운로드, 중복 5개 복사. BOM에서 고유 본문 1,728,280 B 계산 | Advisor 본문 9,123,421 B 수신, 브라우저는 기존 24개 복사. 모델 원본 추가 전송 0개 |
| 재질과 텍스처 | 슬롯 2개가 동일한 TwoSided를 참조. 1024 × 1024 세 장 | 슬롯 1개가 TwoSided를 참조. 2048 × 2048 세 장 |
| 원본 physics:mass | 0.0243227 | 0.9999663 |
| UE 액터 상태 | QueryAndPhysics, 0 kg, 시뮬레이션 꺼짐 | QueryAndPhysics, 0 kg, 시뮬레이션 꺼짐 |

- **재질은 부분 통과**. 두 원본 모두 `UsdPreviewSurface`와 `mdl:OmniPBR`를 포함한다. Preview Surface로 변환했고 BaseColor와 Normal, Metallic·Roughness에 연결한 ORM을 최종 에셋에서 확인했다. MDL을 실행하지 않았으며 투명도, 색, 원본 렌더 일치는 검증하지 않았다.
- **물리 동등성은 실패**. 두 메시 모두 LOD 1개, 단순·볼록 충돌 형상 0개, `Use Complex Collision As Simple`이다. 액터의 질량 조회값은 시뮬레이션이 꺼진 상태의 관측값이다. 움직이는 물체로 쓰려면 별도 충돌과 질량 설정 후 플레이 검사가 필요하다.
- **최소 의존성**. 원본 USD와 브라우저가 없는 새 프로젝트에 두 모델의 생성 파일만 옮겼다. USD Importer를 켜거나 USD Core만 켰을 때 결과가 일치했다. 둘 다 끈 대조군은 첫 상자부터 `/USDCore/Materials/UsdPreviewSurface`의 부모가 없어 실패했다. [세 조건의 로그](Evidence/v013-dependencies.txt)
- **캐시**. [Advisor 0.2.0 기록](Evidence/v013-advisor.json)과 대조해 원본 44개 파일의 해시 및 수정 시각이 유지된 것을 확인했다. 이 수에는 인덱스와 메타데이터도 포함한다. 테이프는 Advisor의 검증 CSV 제한이 있어 브라우저에서 직접 받았다. 별도 테스트에서 [손상된 전용 사본 1개를 복구](Evidence/v013-shared.txt)했다. HTTPS 메타데이터 재검증에 사용한 통신과 전체 HTTP 전송량은 원본 수치에 포함하지 않았다.
- **공급자 테스트 12/12 통과**. [결과](Evidence/v013-provider-tests.txt)에 경로·호스트 제한, 형식과 라이선스, 잘린 응답, 페이지 조회 시 모델 미수신, 캐시 집계, 중단 후 재개와 잘못된 Range 거절이 포함된다. 실제 회선 단절과 서버의 모든 응답을 실험하지는 않았다.

## 재현과 한계

[설치 안내](../INSTALL.md)대로 전체 소스에서 빌드한 뒤 PowerShell에서 아래 명령 중 필요한 것을 선택한다. 검증용 모듈을 따로 빌드하고 각 실행마다 새 임시 프로젝트를 만든다. 동일한 샘플과 커밋이 공식 카탈로그에 있어야 한다.

```powershell
& .\Tests\RunEditorCheck.ps1 -Language en -RemoteDrag -WithoutFabAndMcp
& .\Tests\RunEditorCheck.ps1 -Language ko -VerifyDrag -ManualDrag -InteractiveActions
& .\Tests\RunEditorCheck.ps1 -Language en -RemoteDrag -ManualDrag
```

- `-ManualDrag`는 테스트 창에서 직접 드래그할 때 사용한다. `-InteractiveActions`에서는 표시된 검사용 초기 문구를 먼저 복사한다. 콘텐츠 브라우저의 원본 메뉴와 귀속 복사를 확인하고 검사용 입력란에 Ctrl+A, Ctrl+V한다. **Prepare second copy**로 새 초기 문구를 설정해 먼저 복사하고 상세 패널의 귀속 복사와 붙여넣기를 반복한다. 캐시 용량과 폴더를 확인한 뒤 **Finish and close test editor**를 누른다.
- 터미널에 출력된 Lab 경로의 `Saved`, `ui.log`, `drag.log`, `actions.log`에 해당 결과가 남는다. 새 셸에서 `& .\Tests\VerifySaved.ps1 -Lab $labName -UsdCoreOnly`로 재검사할 수 있다. `$labName`은 출력된 `SR59UI`로 시작하는 폴더 이름이다. `-WithoutUsdImporter`는 USD Core도 비활성화하는 실패 대조군이다. 두 번째 모델은 [캐시 규약과 재현 절차](CacheContract.ko.md)를 참고한다.
- 처음 잘못된 테스트 모듈 경로를 지정했을 때 에디터가 시작 단계에서 종료됐다. 이후 `-FixturePackage`의 테스트 모듈 존재를 실행 전에 검사하게 했다. 정상 경로에서 위 키트 테스트가 통과했다. 일부 초기 실행에 엔진 Fab의 ToolsetRegistry 빌드 경고, 한국어 무인 실행의 `LogAutomationTest` 초기화 오류 및 기본 MCP 포트 충돌이 있었다. 최종 독립 실행에서는 해당 에디터 오류가 없었다.
- 다중 메시 조립, 카메라 변경과 임포트 오류가 동시에 일어난 경우, 실행 중 언어 전환, 다른 PC·엔진·플랫폼, 동시 캐시 쓰기 경쟁, 게임 쿠킹과 실행은 미검증이다. 한국어와 영어는 각각 해당 언어로 시작해 확인했다. 외부 자료의 개별 이용 적합성을 보증하지 않는다.

## 이미지와 원본 표시

[테이프](https://huggingface.co/datasets/nvidia/simready-assets/tree/653d91e182011f357cf1644013cc94ddf194d349/tape_clear_a01), [상자](https://huggingface.co/datasets/nvidia/simready-assets/tree/653d91e182011f357cf1644013cc94ddf194d349/box_cardboard_a01) 및 [같은 버전의 카탈로그 미리보기](https://huggingface.co/datasets/nvidia/simready-assets/tree/653d91e182011f357cf1644013cc94ddf194d349)는 NVIDIA 게시 자료로 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)이 적용된다. 개별 저작자는 제공되지 않았다. 미리보기 크기를 조정하고 두 USD 모델의 메시와 재질을 UE로 변환해 테스트 맵에 배치했다. 모델 원본은 GitHub에 포함하지 않았다.
