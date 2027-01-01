# SimReady 0.1.5 공용 설치와 연속 스크롤 검증

2026-12-31 · Unreal Engine 5.9.0 정식 Win64 · BuildId `61469031`

[설치 방법](../INSTALL.md) · [실행 로그 발췌](Evidence/v015-validation.txt) · [화면과 테스트에 등장한 미리보기 귀속](Evidence/v015-credits.txt)

## 화면에서 바뀐 점

![전체 미리 읽기와 크기 슬라이더가 있는 한국어 브라우저](Evidence/v015-ko-grid.png)

한 번에 8개씩 표시하던 페이지 버튼을 없앴다. 이름과 버전이 담긴 인덱스로 스크롤 범위를 먼저 만들고, 실제 Slate 탭 크기와 스크롤 위치를 기준으로 필요한 정보만 읽는다. 머무는 위치가 바뀌면 새 범위를 우선한다. 선택한 카드의 상세 정보와 모델 가져오기가 백그라운드 작업보다 우선한다.

- **기본 동작**은 보이는 행부터 채우고 다음 한 화면과 한 줄 정도를 미리 읽는다. 미리 읽기는 최대 40건이다. 휠이나 스크롤바로 이동하면 이 범위도 따라 이동한다.
- **전체 미리 읽기**를 선택하면 현재 검색 결과의 남은 미리보기를 끝까지 준비한다. 이미 지나친 구간도 확인한다. 남은 항목이 128건보다 많으면 데이터와 저장 공간 사용을 알리고 먼저 확인한다. 일시정지, 재개, 주변만 읽기가 가능하다. 검색이나 필터를 바꾸면 전체 읽기는 해제된다.
- **라이선스 필터**는 항목을 확인하면서 통과한 결과만 원래 순서로 추가한다. 기본 탐색에서 64개가 연속으로 일치하지 않으면 **더 확인**을 통해 이어간다. 전체 읽기 도중 한 묶음에서 오류가 6건 이상 발생하면 사용자에게 알리고 멈춘다.
- 서버 요청은 인덱스에 있는 버전으로 한정한다. 한 번에 최대 16건을 6개 이하의 작업으로 나눠 처리하고, 빠른 결과부터 표시한다. 화면에 필요한 PNG 해독과 크기 변환은 동시 3개 이하, 긴 변 320px 이하로 제한한다. 최근 텍스처 캐시는 80개이며 화면과 상세 패널에서 사용 중인 텍스처는 별도로 유지될 수 있다. 수치는 코드상 상한이다.

## 설치본 확인

`SimReadyBrowser-0.1.5-UE5.9.0-Win64-Prebuilt.zip`은 `RunUAT BuildPlugin`으로 만든 에디터 전용 모듈이다. 검증한 설치 ZIP과 공개용 ZIP의 내용은 이름을 바꿔도 바이트 단위로 같아야 한다.

| 대상 | SHA-256 |
| --- | --- |
| 설치 ZIP | `8f734222b9257a263866d9b8f7112d1a77349ce01b6ede6c6722dff139aab1f0` |
| 에디터에서 로드한 DLL | `9bfb8f8fe66bb46690282e934d315ce9861f8ffe78f192535ce7ae47996f2de6` |

작업 중인 에디터의 공용 플러그인을 보존하기 위해 정식 엔진의 구성 요소를 참조하는 임시 엔진 경로를 만들고 `Engine/Plugins/Marketplace`만 독립적으로 두었다. 실제 `UnrealEditor.exe`의 기준 경로를 이 테스트 엔진으로 지정했다. ZIP의 18개 항목을 풀어 파일별 해시를 대조하고, 실행 중인 프로세스에서 DLL 경로와 해시, 에디터에서 엔진 플러그인 여부와 버전을 확인했다. 테스트 프로젝트에는 SimReady 사본을 두지 않았다.

**블루프린트 전용 프로젝트에서도 통과했다.** 이 실행에는 프로젝트 C++ 소스, 검증용 C++ 플러그인, `-NoCompile`과 `-NoCompileEditor` 옵션이 없었다. `NullRHI`로 새 프로젝트를 열고 공용 DLL의 실제 경로와 해시를 확인했다. 에디터가 `SimReadyBakingLibrary`와 함수 2개를 인식했고 로그에 UnrealBuildTool 실행이나 모듈 불일치 기록이 없었다. 충돌이나 오류 없이 정상 종료했다.

시험 PC에는 Visual Studio가 설치되어 있다. 별도의 Visual Studio 미설치 PC와 다른 엔진 패치, C++ 프로젝트 자체의 컴파일은 검증하지 않았다. 도구가 필요한 소스 빌드 절차와 실제 사용자의 바이너리 설치 절차는 [설치 안내](../INSTALL.md)에 구분했다.

## 에디터 실측

UE의 `RenderOffscreen` 모드에서 실제 Slate 그리드, 휠 이벤트, 스크롤바 위치, 슬라이더와 버튼을 시험했다. 이 버전의 마우스 동작은 에디터 내부 입력으로 재현했다. 운영체제의 마우스를 조작한 이전 버전 기록은 [별도 보고서](Validation.ko.md)에 있다.

| 시험 | 한국어 | 영어 |
| --- | --- | --- |
| 공개 인덱스의 검색 결과 | 2,748건 | 2,748건 |
| 첫 위치 · 1,172 × 819 탭 | 7열 28장 | 7열 28장 |
| 휠로 중간 행까지 스크롤 | 35장 | 35장 |
| 끝으로 바로 이동 | 마지막 25장 | 마지막 25장 |
| 작은 카드 / 큰 카드 | 45장 / 24장 | 45장 / 24장 |
| 455 × 651 좁은 탭 | 2열 6장 | 2열 6장 |
| 일시정지와 재개, 검색 교체, 빈 결과, 상세와 목록 전환 | 통과 | 통과 |
| 목록 테스트 중 모델 다운로드 / 임포트 | 0건 / 0건 | 0건 / 0건 |

카드 수는 부분적으로 보이는 행을 포함한 Slate 생성 위젯과 미리보기 수다. 창 크기와 DPI에 따라 달라진다. 중간 위치에서는 위와 아래에 걸친 행이 있어 첫 위치보다 많다. 첫 화면은 `16 + 12`건, 이어서 `16 + 16 + 3`건을 준비했다. 목록 끝으로 점프하자 0부터 시작하는 인덱스 `2723`에서 16건과 9건을 요청했다. 이 시험에서는 중간의 수천 건을 미리 읽을 필요가 없었다.

[작은 카드 45장](Evidence/v015-ko-dense.png) · [영어 목록 끝](Evidence/v015-en-end.png) · [좁은 탭](Evidence/v015-ko-narrow.png) · [전체 미리 읽기 완료](Evidence/v015-ko-complete.png)

`tape_` 검색에서는 화면에 6장이 보였고 그 다음 8장을 미리 읽었다. 두 언어 모두 스크롤 위치 0에서 **전체 미리 읽기**를 선택해 나머지 10건까지 준비했다. 완료 후 마지막 행으로 이동해 그림 6장을 확인했다. 전체 카탈로그 2,748건을 한꺼번에 받는 실험은 하지 않았다. 128건 초과 확인 창과 연속 오류 중단 조건은 코드로 확인했다.

최초 후보 빌드에서는 비어 있는 별도 캐시에서 공식 인덱스와 미리보기를 받았다. 최종본의 한·영 시험에는 같은 출처의 검증된 메타데이터와 미리보기를 복사한 별도 캐시를 사용했고 부족한 파일을 추가로 받았다. 로그의 초 단위 값에는 테스트 입력 사이의 대기와 일시정지가 포함되어 있다. 첫 실행 성능이나 실제 네트워크 대역폭을 나타내는 수치로 사용하지 않았다.

## 드래그와 가져오기

별도 프로젝트에서 Fab과 MCP 관련 선택 플러그인을 끄고 `tape_clear_a01` 한 개를 사용했다. 첫 원격 드래그를 취소한 직후 액터와 임포트는 모두 0이었다. 다시 드롭해 원본 19개와 로컬 복사본 5개를 처리하고 USD를 임포트했다. 정적 메시 1개, 1,024 × 1,024의 Albedo·Normal·ORM 연결과 단일 액터 배치를 확인했다.

게임용 복사본 7개와 귀속 JSON을 생성한 뒤 원래 정적 에셋의 SHA-256이 유지됐다. 물리 블루프린트에서 `Movable`, `Simulate Physics`, `Query and Physics`와 질량 약 0.024323kg을 확인했다. 정적·물리 모두 액터 수가 `0 → 1 → 0 → 1 → 0`으로 변했다. 이 버전의 검증 범위는 에디터까지다. 게임 쿠킹 및 실행 수치는 [0.1.4 결과](PhysicsAndCooking.ko.md)를 참고한다.

## 시험 재현

설치 ZIP을 위와 같은 공용 경로에 설치한 뒤 **전체 소스**에서 실행한다. 임시 프로젝트만 만들며 현재 프로젝트의 맵이나 설정을 사용하지 않는다.

```powershell
$engine = 'C:\Program Files\Epic Games\UE_5.9\Engine'
$python = "$engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe"
$zip = (Resolve-Path '.\SimReadyBrowser-0.1.5-UE5.9.0-Win64-Prebuilt.zip').Path
$sha = '8f734222b9257a263866d9b8f7112d1a77349ce01b6ede6c6722dff139aab1f0'
& $python -I -B -X utf8 -m unittest discover -s Tests -v
& $python -I -B -X utf8 Tests/check_prebuilt.py $zip
.\Tests\RunBlueprintCheck.ps1 -InstallZip $zip -ExpectedSHA256 $sha
```

전체 소스의 자동 테스트 37건이 통과했다. 검증기가 다른 엔진 BuildId, DLL 형식 오류, 소스 불일치, 불필요한 디버그 파일, 경로 탈출, 기본 활성화, 미검증 해시를 모두 거부했다. 시험 ZIP의 SHA-256은 [공개 릴리즈](https://github.com/fairypark/simready-asset-browser/releases/tag/v0.1.5)의 `SHA256SUMS.txt`와 비교해야 한다.

다음은 **개발용** 입력 시험이다. 별도 검증 플러그인 빌드에 MSVC와 Windows SDK가 필요하다. 목록 검사는 미리보기를, 마지막 드래그 검사는 실제 소형 테이프 한 개를 받는다.

```powershell
$fixture = Join-Path $env:TEMP ("SRCheck-" + [guid]::NewGuid())
& "$engine\Build\BatchFiles\RunUAT.bat" BuildPlugin "-Plugin=$pwd\Tests\SRBrowserCheck\SRBrowserCheck.uplugin" "-Package=$fixture" -TargetPlatforms=Win64 -NoTargetPlatforms -NoP4 -UTF8Output
if ($LASTEXITCODE) { throw 'Check fixture build.' }
# 한국어와 영어의 목록 UI를 비교할 때만 두 언어를 지정한다.
.\Tests\RunGridCheck.ps1 -UseEnginePlugin -InstallZip $zip -FixturePackage $fixture -Language ko
.\Tests\RunGridCheck.ps1 -UseEnginePlugin -InstallZip $zip -FixturePackage $fixture -Language en
.\Tests\RunEditorCheck.ps1 -UseEnginePlugin -InstallZip $zip -FixturePackage $fixture -WithoutFabAndMcp -RemoteDrag -GamePhysics
```

공개 카탈로그가 갱신되면 개수나 시험용 이름이 달라질 수 있다. 빌드에서 기본 Fab 모듈의 ToolsetRegistry 의존성 경고가 있었다. 한국어 에디터를 무인 실행할 때 시험 전에 `LogAutomationTest: Error: Condition failed`가 매번 14건 기록됐다. 영어 목록 검사에서는 0건이었다. 이전 [SimReady 미설치 대조군](PhysicsAndCooking.ko.md)에서도 같은 현상을 관찰했다. 당시 기능 검사와 종료 코드를 별도로 확인했고, [후속 조사](EngineInstall.ko.md#자동-검증-언어)에서 UE Core의 문자열 비교 차이를 확인했다.
