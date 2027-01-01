# SimReady 0.1.6 에디터 아이콘 검증

2027-01-01 KST · UE 5.9.0 Win64 · BuildId `61469031` · [실행 로그](Evidence/v016-icons.txt)

[SimReady Central](https://nvidia-simready-central.hf.space/)의 [브라우저 탭 아이콘](https://nvidia-simready-central.hf.space/ds.png)은 연두색 돋보기다. 플러그인에서는 에셋을 여는 진입점과 목록 검색을 쉽게 구분할 수 있도록 입체 큐브와 체크 표시를 조합해 직접 그렸다. 체크는 제품명의 ‘Ready’를 뜻한다. 개별 에셋의 라이선스, 물리 호환성, 다운로드 상태는 상세 화면에서 확인한다. 돋보기는 검색창에 남겼다.

## 실제 Slate 위젯

| 레벨 에디터 | 콘텐츠 브라우저 | 한국어 탭 | 영어 탭 | [플러그인 목록](Evidence/v016-ko-plugins.png) |
| --- | --- | --- | --- | --- |
| ![레벨 버튼](Evidence/v016-level.png) | ![SimReady 버튼](Evidence/v016-toolbar.png) | ![한글 탭](Evidence/v016-ko-tab.png) | ![영문 탭](Evidence/v016-en-tab.png) | ![목록 아이콘](Evidence/v016-badge.png) |

- 툴바, 메뉴, 탭은 [SimReady.svg](../SimReadyBrowser/Resources/SimReady.svg) 한 파일을 20 또는 16 Slate 단위로 표시한다. 네 개의 경로로 구성된 329바이트 SVG다. 16, 20, 24, 32, 64, 128px 렌더링을 확인했다. 같은 마크의 투명 PNG는 각각 448, 588, 673, 741, 1,198, 1,822바이트였다.
- 관리 창에는 어두운 배경을 포함한 [Icon128.png](../SimReadyBrowser/Resources/Icon128.png)를 사용한다. 128×128 원본이 시험 환경에서 65×65로 표시됐다. 한·영 실행에서 레벨 아이콘, 콘텐츠 브라우저 버튼, 관리 창 아이콘의 캡처 파일이 각각 바이트 단위로 일치했다.
- 설치 ZIP의 파일 20개를 임시 프로젝트에 풀어 해시와 실행 중인 모듈 경로를 대조했다. 레벨과 콘텐츠 브라우저의 두 툴바, 창 메뉴와 콘텐츠 추가 메뉴까지 네 곳의 브러시와 크기를 조회했다. 메뉴 두 개는 등록값만 확인했다. 버튼과 탭, 관리 창은 실제 픽셀의 두 가지 색상도 검사했다.
- 한·영 에디터에서 콘텐츠 브라우저의 **SimReady** 버튼을 Slate 자동 입력으로 눌러 탭을 열었다. 플러그인 관리 창 검색도 실행했다. 영문 목록 시험에서 첫 화면 28개, 작은 카드 45개, 좁은 창 6개가 표시됐다. 검색 24건 전체 미리 읽기와 끝으로 이동을 확인했다. 이전 임시 캐시 일부를 재사용했다. 세 실행 모두 모델 다운로드와 임포트가 없었으며 종료 코드는 0이었다.
- 단위 테스트 37개와 설치 ZIP 검사에 통과했다. 다른 아이콘으로 바꿔 넣은 ZIP 두 종류를 포함해 잘못된 입력 9개를 거부했다. 제품 ZIP은 별도 테스트 모듈을 포함하지 않는다.

빌드 중 UE 내장 Fab의 ToolsetRegistry 의존성 경고가 있었다. 한국어 무인 에디터가 SimReady 모듈을 불러오기 전 `LogAutomationTest: Error: Condition failed` 14건을 기록했다. [이전 대조 시험](PhysicsAndCooking.ko.md)에서도 관찰됐고 [후속 조사](EngineInstall.ko.md#자동-검증-언어)에서 UE Core의 문자열 비교 차이를 확인했다. 영어 실행 두 번의 오류는 0건이었다. 이번 시험 범위는 에디터 아이콘과 목록이다. 실제 마우스 드래그, USD 변환 및 게임 쿠킹에 관한 이전 측정은 [스크롤 검증](Scrolling.ko.md)과 [물리·쿠킹 검증](PhysicsAndCooking.ko.md)을 참조한다.

## 개발자용 재현

전체 소스에서 테스트 모듈을 별도 빌드한다. 빌드에는 C++ 도구가 필요하다. 아래 명령은 기존 프로젝트를 열지 않고 임시 프로젝트에서 공개 목록과 미리보기만 사용한다. 설치 ZIP 위치를 실제 파일에 맞춘다.

```powershell
$engine = 'C:\Program Files\Epic Games\UE_5.9\Engine'
$zip = (Resolve-Path '.\SimReadyBrowser-0.1.6-UE5.9.0-Win64-Prebuilt.zip').Path
$fixture = Join-Path $env:TEMP ('SRIconFixture' + [guid]::NewGuid().ToString('N').Substring(0,8))
& "$engine\Build\BatchFiles\RunUAT.bat" BuildPlugin "-Plugin=$pwd\Tests\SRBrowserCheck\SRBrowserCheck.uplugin" "-Package=$fixture" -TargetPlatforms=Win64 -NoTargetPlatforms -NoP4 -UTF8Output
if ($LASTEXITCODE) { throw 'Fixture build failed' }
foreach ($lang in 'ko','en') {
    .\Tests\RunGridCheck.ps1 -InstallZip $zip -FixturePackage $fixture -Language $lang -IconsOnly
}
.\Tests\RunGridCheck.ps1 -InstallZip $zip -FixturePackage $fixture -Language en
```
