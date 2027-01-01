# 0.1.4 엔진 공용 설치와 실제 프로젝트 검증

2026-12-31 · Unreal Engine 5.9.0 정식 Win64 · CL 61469031

같은 엔진 설치를 쓰는 프로젝트에서는 `Engine/Plugins/Marketplace/SimReadyBrowser` 한 사본을 공유할 수 있다. 플러그인을 쓰려는 프로젝트에서만 활성화한다. 프로젝트별 도입과 업데이트 절차는 [설치 안내](../INSTALL.md), 메뉴·임포트·드래그 기록은 [검증 로그 발췌](Evidence/v014-engine.txt)에 있다.

## 검증 범위

| 항목 | 확인 결과 |
| --- | --- |
| 로컬 설치 ZIP | 엔진 공용 위치에 15개 파일의 SHA-256 일치. 프로젝트 아래 중복 플러그인 없음 |
| 기존 C++ 프로젝트 | `.uproject`에 SimReadyBrowser를 Editor 대상으로 활성화. 기존 항목 모두 유지 |
| 공용 모듈 로드 | `Mounting Engine plugin SimReadyBrowser` 확인. USDStageImporter와 PythonScriptPlugin 로드 확인 |
| 에디터 진입 | 창 메뉴와 두 툴바의 항목 등록 확인. 복원된 탭을 닫고 실제 Slate 툴바 버튼을 눌러 새 탭을 연 뒤 두 번 검색 |
| 공개 카탈로그 | 2,748건에서 `tape_clear_a01`과 `box_cardboard_a01` 각 1건. 두 항목 모두 CC BY 4.0. 미리보기 PNG 10개. USD·MDL·아카이브 전송 없음 |
| 프로젝트 보호 | 별도 사용자 폴더와 엔진의 Entry 맵에서 실행. 카탈로그 시험에 임포트·배치 단계 없음. 프로젝트에 `Content/SimReady`가 생기지 않음 |
| 별도 일회용 프로젝트 | 같은 엔진 플러그인으로 상자 USD 임포트 및 물리 블루프린트 생성. 정적 메시와 물리 액터 모두 드래그 후 `0 → 1 → 0 → 1 → 0` 확인 |
| 기존 SSD 캐시 보호 | 시험용 사본에서 모델 원본 24개 재사용, 모델 재전송 0건. 원본 44개 파일의 해시와 파일 수정 시각 유지 |
| 공용 설치 후 추가 쿠킹 | 일회용 프로젝트에서 정적 429개, 물리 215개 패키지를 각각 오류·경고 없이 쿠킹. Win64 Shipping D3D11로 정적 1회, 물리 5회 통과 |

추가 실행 6회 모두 게임에서 SimReadyBrowser, USD, Python 등 검사한 12개 모듈이 로드되지 않았다. 물리 액터의 런타임 질량은 상자 0.999966323 kg, 테이프 0.024322700 kg이었다. 테이프의 중심을 통과한 선은 충돌하지 않았고 테두리에서는 충돌했다. TCP 수신 포트와 UDP 엔드포인트는 638개 표본에서 발견되지 않았다. 두 실행 경로에 해당하는 Windows 방화벽 이벤트도 0건이었다. 화면에서 팝업을 직접 관찰한 시험은 아니다. 이 6회는 [기존 물리·쿠킹 시험](PhysicsAndCooking.ko.md)의 20회와 별도다.

에디터 화면 조작은 `RenderOffscreen`에서 Slate 입력으로 실행했다. 기존 작업 프로젝트의 레벨을 열어 저장하거나 기존 액터를 바꾸지 않았다. 한국어 실행의 초기화 오류 14건은 [플러그인 제외 대조군](PhysicsAndCooking.ko.md)에서도 동일했다. 첫 번째 격리 실행에서는 기존 프로세스의 MCP 포트와 충돌했다. 최종 시험에서 해당 프로세스에만 자동 서버 시작을 끄고 포트 충돌 없이 통과했다. 사용자의 기존 설정과 방화벽은 변경하지 않았다.

## 배포판에서의 사용

- GitHub의 빌드 키트에는 플러그인 소스, 빌드·설치 도구와 설명서가 있다. 미리 빌드한 DLL과 NVIDIA 원본은 포함하지 않는다.
- `.\Build.cmd`는 로컬 설치 ZIP을 만든다. `.\Build.cmd -InstallEngine`은 같은 빌드 과정에서 검증한 파일을 해당 엔진의 공용 폴더에 추가한다. 두 방식 모두 개별 프로젝트의 활성화 정책은 건드리지 않는다.
- 로컬 테스트에 사용한 최초 0.1.4 설치본과 새로 빌드한 0.1.4 패키지를 비교했다. 재빌드 결과 중 DLL의 바이트가 달라서 기존 설치 덮어쓰기가 차단됐다. 새 설치본을 빈 테스트 엔진 폴더에 설치해 ZIP과 15개 파일을 대조했고, 실제 엔진에서는 처음 설치한 파일과 동일한 빌드를 다시 확인해 변경 없이 통과했다. 새 키트의 엔진 설치 도구를 추가하면서 플러그인 동작 코드는 변경하지 않았다.
- `BuildId`나 엔진 버전이 다르거나 같은 이름의 다른 엔진 플러그인이 있으면 공용 설치를 중단한다. 프로젝트별 중복 설치는 별도로 확인해야 한다. 설치가 거절됐더라도 정상 생성된 로컬 ZIP을 지우지 않는다.
- 기존 에디터 세션의 플러그인을 동적으로 교체하지 않는다. 설치 전에 이미 프로젝트를 열어 둔 경우에는 작업을 저장하고 해당 프로젝트를 다시 열어야 한다.

## 자동 검증 언어

UE 5.9.0 Win64 빌드 `61469031`에서 화면 언어를 한국어로 설정하면 시작 검사 세 개가 번역된 문구를 고정된 영어와 비교한다. `FUnifiedErrorTest_CreateErrorMessage`에서 7건, `FUnifiedErrorTest_CreateErrorMessageWithContext`에서 4건, `FStructuredLogFormatTest`에서 3건이 실패했다. 플러그인을 모두 뺀 빈 프로젝트에서도 동일했다. `-LogCmds="LogAutomationTest Log"`로 실행하면 각 오류 묶음 앞에 검사명이 나온다. 다른 검사도 같은 실패 문구를 쓰므로 로그를 일괄 제외하지 않는다.

소스판의 무인 실행은 기본으로 해당 에디터 프로세스에만 `-language=en`을 전달한다. `-locale`은 지정하지 않는다. 한국어 UI를 검사할 때는 `RunCatalogCheck.ps1`, `RunGridCheck.ps1`, `RunEditorCheck.ps1`에 `-Language ko`를 명시한다. 수동 조작 창은 언어를 명시하지 않으면 사용자의 에디터 설정을 따른다. 별도 Advisor 캐시 재사용 검사는 기존과 같이 영어 결과 문구를 확인한다.

## 소스판에서 재현

[에디터 시험 스크립트](../Tests/RunEditorCheck.ps1)에 `-UseEnginePlugin`을 추가하면 설치 ZIP과 엔진 폴더를 대조하고 일회용 프로젝트에는 제품 플러그인을 복사하지 않는다. 아래 첫 명령은 시험용 캐시로 상자 한 종을 가져와 배치까지 확인한다. 두 번째 명령은 기존 프로젝트에서 카탈로그와 툴바만 검사한다. 기존 프로젝트에는 검증 모듈을 설치하지 않는다.

```powershell
$engine = 'C:\Program Files\Epic Games\UE_5.9\Engine'
$fixture = Join-Path $env:TEMP ('SRCheck-' + [guid]::NewGuid())
& "$engine\Build\BatchFiles\RunUAT.bat" BuildPlugin "-Plugin=$pwd\Tests\SRBrowserCheck\SRBrowserCheck.uplugin" "-Package=$fixture" -TargetPlatforms=Win64 -NoTargetPlatforms -NoP4 -UTF8Output
if ($LASTEXITCODE) { throw 'BuildPlugin failed' }
& .\Tests\RunEditorCheck.ps1 -FixturePackage $fixture -UseEnginePlugin -WithoutFabAndMcp -BoxSample -GamePhysics
& .\Tests\RunCatalogCheck.ps1 -Project 'D:\Projects\MyProject\MyProject.uproject' -FixturePackage $fixture
```

마지막 줄은 프로젝트 경로를 실제 값으로 바꿔 실행한다. 시험할 프로젝트는 공용 설치본을 이미 활성화한 상태여야 한다. 프로젝트가 별도의 시작 스크립트를 실행하도록 설정돼 있다면 먼저 해당 동작을 검토한다. 검증 모듈은 별도 `UserDir`, 설정 저장 금지, 창 없는 무인 실행을 확인해야만 카탈로그 조작을 시작한다. 로그와 캡처는 출력된 `Catalog lab` 아래에 남는다.
