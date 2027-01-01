# SimReady 0.1.7 하단 탭과 카드 표시 수

2027-01-01 KST · UE 5.9.0 Win64 · BuildId `61469031` · [실행 기록](Evidence/v017-layout.txt) · [미리보기 귀속](Evidence/v017-credits.txt)

## 사용 방법

1. **SimReady** 탭을 에디터 하단의 **콘텐츠 브라우저** 탭 옆에 놓는다. 공간이 넓으면 왼쪽에 검색, 분류, 라이선스, 즐겨찾기, 새로고침, 카드 크기와 미리 읽기 설정이 모인다. 오른쪽에는 카드 목록이 탭 높이를 모두 쓴다.
2. **가운데 세로선**을 좌우로 끌어 폭을 조절한다. 카드 영역을 더 넓히려면 왼쪽으로 끈다. **카드 크기**를 왼쪽 끝으로 옮기면 한 화면에 가장 많이 표시된다.
3. 왼쪽 상단 **설정 / Settings**에서 [SSD 캐시 경로와 사용량](Evidence/v017-ko-settings.png)을 확인한다. 낮은 탭에서 [왼쪽 도구만 스크롤](Evidence/v017-ko-scrolled.png)할 수 있다. 진행 상태와 일시정지 버튼은 그 아래에 고정된다.
4. 탭이 좁아지면 기존 가로 검색줄로 돌아간다. [좁은 탭의 상세 보기](Evidence/v017-ko-vertical.png)에서 **목록 / Results**를 누르면 카드를 다시 탐색할 수 있다.

![콘텐츠 브라우저와 같은 하단 탭 그룹에 도킹한 SimReady](Evidence/v017-ko-dock.png)

[구분선을 오른쪽으로 끈 뒤](Evidence/v017-ko-drag.png) · [가져오기 가능 필터](Evidence/v017-ko-filtered.png) · [영어 화면](Evidence/v017-en-wide.png)

## 같은 크기에서의 변화

탭 본문 **1,980 × 408.2 Slate 단위**, 배율 1.00, 목록 맨 위, 모든 분류·라이선스, 상세 보기 닫힘, 왼쪽 기본 폭 276으로 비교했다. 높이는 탭 제목 아래부터 잰 값이다. 두 버전 모두 같은 2,748개 항목의 카탈로그를 사용했다. 스크롤 영역 안에 카드 버튼 전체가 들어온 경우만 셌다.

| 카드 크기 | 0.1.6 | 0.1.7 | 온전히 보이는 카드 수 |
| --- | ---: | ---: | ---: |
| 기본 | [13열 × 1행](Evidence/v017-before-default.png) | [11열 × 2행](Evidence/v017-ko-default.png) | 13 → 22개 (+9) |
| 최소 | [16열 × 1행](Evidence/v017-before.png) | [14열 × 3행](Evidence/v017-ko-wide.png) | 16 → 42개 (+26) |

**0.1.6 · 최소 크기**

![같은 탭 크기에서 한 줄이 온전히 보이는 0.1.6](Evidence/v017-before.png)

**0.1.7 · 최소 크기**

![같은 탭 크기에서 세 줄이 온전히 보이는 0.1.7](Evidence/v017-ko-wide.png)

그리드 높이가 229.2에서 394.2로 늘었다. 같은 카드 크기에서 이미지 영역과 글꼴 크기를 유지하고, 넓은 배치의 카드 아래 여백을 16단위 줄였다. 예를 들어 0.1.7 최소 크기에서는 화면 경계에 걸린 행까지 위젯 56개가 생성되지만 실제로 온전히 보이는 카드는 42개다. 카드 수는 창 크기, 화면 배율, 구분선 위치와 상세 보기 상태에 따라 달라진다.

## 전환 기준과 검증 결과

- UE가 화면 배율을 반영한 **탭 본문** 너비를 사용한다. 너비가 1,280 이상이거나, 880 이상이면서 가로가 세로의 1.6배 이상이면 좌우로 나눈다. 그 외에는 위쪽에 검색줄을 둔다. 하단에서 분리해도 같은 기준이 적용된다.
- 왼쪽 기본 폭은 276, 최소 232, 최대 520이다. 카드와 상세 보기에 최소 540을 남기도록 현재 창에서 최대 폭을 제한한다. 가로 980일 때 왼쪽 폭은 423까지 줄고 오른쪽 폭은 540이 유지됐다. 왼쪽에 휠을 보내도 오른쪽 목록 위치는 0으로 유지됐다.
- 별도 에디터에서 콘텐츠 브라우저와 SimReady가 같은 하단 탭 그룹에 있는지 확인했다. 본문 2,186.4 × 524.3에서 구분선을 276 → 372로 조절한 뒤 프로젝트의 `EditorPerProjectUserSettings.ini`에서 `[SimReadyBrowser] SidebarWidth` 값을 읽었다. **프로세스 종료 후 같은 임시 프로젝트를 재실행했을 때 첫 폭이 372**였다. 다시 468로 옮기자 온전히 보이는 카드가 45개에서 42개로 바뀌었다.
- 한·영 모두 폭 276 → 432 → 232 → 432, 설정 열기·닫기, `tape_clear_a01` 상세 확인, 470 × 710.2로 축소 후 복귀를 통과했다. 검색창과 그리드 인스턴스, 검색어, 상세 보기, 카드 크기와 폭이 유지됐다. `tape_` 24건에서 라이선스 메뉴로 **가져오기 가능**을 선택하면 20건이 됐다. 폭을 470으로 줄여도 검색어와 필터가 남았다.
- 두 언어에서 일시정지·계속, 휠, 끝으로 이동, 카드 크기 변경, 검색어 교체, 빈 결과, 좁은 상세 보기, 24건 전체 미리 읽기를 확인했다. 전체 카탈로그 2,748건을 모두 미리 읽은 실험은 아니다.
- 임시 캐시의 중복을 제외한 미리보기 PNG 149개에 대해 버전, 패키지의 파일 목록 해시, 미리보기 크기와 SHA-256, CC BY 4.0을 확인했다. 재사용한 파일과 미리 읽은 항목도 포함한다. 모델 원본 다운로드와 프로젝트 임포트는 없었다. 플러그인 ZIP에 모델이나 미리보기 파일을 넣지 않았다.
- `BuildPlugin` 빌드와 오프라인 테스트 37개를 통과했다. `check_prebuilt.py`에서 잘못된 패키지와 해시 등 9개 사례를 거부했다. 최종 설치 ZIP의 SHA-256은 `c50cbea9908379f514c5a50d29beb40180d167a7710355ed197dd8273fa2db4e`다. 0.1.7 검증 스크립트를 7번 실행했고, 재시작을 포함해 에디터를 8번 열 때마다 같은 ZIP과 실제 로드한 DLL을 대조했다.

## 확인 범위와 남은 진단

테스트는 `-RenderOffscreen`으로 실행한 UE 에디터에서 했다. 별도 테스트 모듈이 콘텐츠 브라우저 옆에 탭을 열고 Slate에 포인터 누름·이동·놓기 이벤트를 전달했다. 스크린샷은 이 위젯에서 직접 얻었다. Windows에서 사람이 탭을 끌어 도킹하는 동작, 사용 중인 프로젝트, 실제 모니터별 배율, 모델 임포트와 레벨 배치는 이번 검증 범위 밖이다.

이전판을 처음 시험했을 때 기존 도킹 배치를 읽어 크기 검사가 시간 초과됐고, 종료 처리 중 에디터가 코드 3으로 종료됐다. 시험마다 별도 `-EditorLayoutIni`를 지정하고 테스트의 레이아웃 저장을 끈 뒤 같은 이전판으로 다시 측정했다. 최종 측정 전후 사용자 레이아웃 파일 해시는 같았다. 초기 빌드 중 MSVC C1001은 재시도에서 재현되지 않았다. 최종 빌드에 엔진 내장 Fab의 `ToolsetRegistry` 의존성 경고가 있었다.

한국어 실행에는 브라우저 검사 시작 전 `LogAutomationTest: Error: Condition failed`가 매번 14줄 기록됐다. [이전 무플러그인 대조 검사](PhysicsAndCooking.ko.md)에도 있던 현상이다. [후속 조사](EngineInstall.ko.md#자동-검증-언어)에서 UE Core의 문자열 비교 차이를 확인했다. 영어 첫 넓은 탭 실행에는 엔진 Concert의 `FConcertSessionChallengeData::CreationTimeInTicks` 초기화 진단이 두 줄 기록됐고 동일 조건 재실행에서는 0줄이었다. 최종 비교 및 기능 검사는 모두 종료 코드 0이었고 `SR_GRID version` 이후 오류는 없었다.

## 재현 방법

저장소 루트에서 실행한다. 설치 ZIP을 사용하는 데는 Visual Studio가 필요하지 않다. 아래 테스트 모듈을 빌드하는 개발 환경에는 UE 5.9.0용 C++ 도구가 필요하다. `$zip`은 검증하려는 로컬 파일 경로로 맞춘다.

```powershell
$engine = 'C:\Program Files\Epic Games\UE_5.9\Engine'
$python = "$engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe"
$zip = "$pwd\dist\v0.1.7\SimReadyBrowser-0.1.7-UE5.9.0-Win64-Prebuilt.zip"
$fixture = Join-Path $env:TEMP ("SRCheck-" + [guid]::NewGuid())
& $python -I -B -X utf8 -m unittest discover -s Tests -v
if ($LASTEXITCODE) { throw 'Offline checks failed.' }
& $python -I -B -X utf8 Tests/check_prebuilt.py $zip
if ($LASTEXITCODE) { throw 'Package check failed.' }
& "$engine\Build\BatchFiles\RunUAT.bat" BuildPlugin "-Plugin=$pwd\Tests\SRBrowserCheck\SRBrowserCheck.uplugin" "-Package=$fixture" -TargetPlatforms=Win64 -NoTargetPlatforms -NoP4 -UTF8Output
if ($LASTEXITCODE) { throw 'Check fixture build.' }
.\Tests\RunGridCheck.ps1 -InstallZip $zip -FixturePackage $fixture -BottomDock -ReopenDock
# 한국어와 영어의 레이아웃을 비교하는 경우에만 언어를 지정한다.
foreach ($language in 'ko','en') {
    .\Tests\RunGridCheck.ps1 -InstallZip $zip -FixturePackage $fixture -Language $language -WideLayout
    .\Tests\RunGridCheck.ps1 -InstallZip $zip -FixturePackage $fixture -Language $language
}
```

이전판과 비교하려면 `-InstallZip`에 [0.1.6 공개 설치 ZIP](https://github.com/fairypark/simready-asset-browser/releases/tag/v0.1.6)을 지정하고 `-Language ko -WideLayout -Baseline016`으로 실행한다. 이 옵션은 지정된 이전판의 SHA-256을 확인한다. 각 실행은 별도 임시 프로젝트와 캐시를 만든다. `-PreviousGrid`에는 이전 검사가 출력한 임시 `Grid lab` 폴더만 지정할 수 있다. 이번 검증에서는 분리된 테스트 캐시의 목록·미리보기를 복사해 활용했다. 공개 카탈로그가 갱신되면 검색 결과 수와 순서는 달라질 수 있다.
