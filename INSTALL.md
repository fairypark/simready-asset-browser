# SimReady Asset Browser 0.1.3 Beta 설치

UE 5.9.0 정식판과 Win64용 독립 에디터 플러그인입니다. 이 저장소는 NVIDIA 및 Epic Games와 제휴하지 않습니다. 공개 빌드 키트는 자체 모듈과 스크립트를 담고 있으며, 사용자 PC의 Unreal Engine으로 설치 ZIP을 만듭니다. 엔진, SDK, NVIDIA 모델, 캐시, 미리 빌드한 DLL은 공개 키트에 들어 있지 않습니다.

## 1. 빌드 키트로 설치 ZIP 만들기

1. [릴리즈](https://github.com/fairypark/simready-asset-browser/releases/tag/v0.1.3)에서 `SimReadyBrowser-0.1.3-UE5.9-Win64-BuildKit.zip`과 `SHA256SUMS.txt`를 받습니다. PowerShell에서 `Get-FileHash .\SimReadyBrowser-0.1.3-UE5.9-Win64-BuildKit.zip -Algorithm SHA256` 결과를 대조합니다.
2. Windows에 UE 5.9.0, Visual Studio의 **Game development with C++**, MSVC x64 빌드 도구와 Windows SDK가 필요합니다. 확인한 조합은 MSVC 14.44, SDK 10.0.26100.0입니다. UE 설치에 포함된 **USD Importer**, **Python Editor Script Plugin** 및 내장 Python 3.13을 사용합니다.
3. 키트를 프로젝트 밖의 짧은 쓰기 가능한 경로에 풀고 `Build.cmd`를 실행합니다. 빌드 도구는 프로젝트를 열거나 에셋을 다운로드하지 않습니다. 엔진 위치가 다르면 아래처럼 첫 옵션으로 `-Engine`을 지정합니다. 빌드에는 UE 내장 Python을 사용합니다.

```powershell
.\Build.cmd -Engine "D:\Epic\UE_5.9\Engine"
```

빌드 결과는 `dist\SimReadyBrowser-0.1.3-UE5.9-Win64.zip`입니다. 빌드가 성공하면 파일의 SHA-256과 임시 빌드 경로도 표시됩니다. 같은 ZIP이 있으면 덮어쓰지 않습니다. 다시 만들 때는 `-OutputDirectory .\dist-new`를 지정하세요. DLL과 ZIP에는 컴파일 정보와 시각 등이 들어가므로 로컬 빌드의 해시는 각기 다를 수 있습니다. 공개 체크섬은 다운로드한 키트와 소스에 적용합니다.

## 2. 프로젝트에 설치

이미 빌드된 설치 ZIP이 있다면 여기서 시작하세요.

1. 대상 에디터를 닫고, 프로젝트를 먼저 백업하세요. 업데이트 시 기존 `Plugins\SimReadyBrowser`를 프로젝트 밖에 따로 보관해 구버전 모듈과 섞이지 않게 합니다.
2. 설치 ZIP을 프로젝트의 `Plugins` 안에 풉니다. 올바른 구조는 `Plugins\SimReadyBrowser\SimReadyBrowser.uplugin`과 같은 위치의 `Binaries`, `Resources`, `Source`입니다. 빌드 키트 또는 저장소 전체를 Plugins에 복사하면 안 됩니다.
3. 프로젝트를 열어 **편집 → 플러그인 / Edit → Plugins**에서 **SimReady Asset Browser for Unreal**을 활성화합니다. 필요하면 의존 플러그인 안내를 확인하고 재시작합니다.
4. **창 → SimReady 에셋 브라우저 / Window → SimReady Asset Browser** 또는 콘텐츠 브라우저의 **SimReady**를 선택합니다. UI 언어는 UE 에디터의 언어를 따릅니다. 원본 이름은 영어로 검색합니다.
5. 프로젝트에 저장한 테스트 맵의 원근 뷰포트를 활성화합니다. `tape_clear_a01`을 검색해 출처와 이용 조건을 확인하고 카드를 바닥으로 드래그합니다. 검증과 변환이 끝날 때까지 카메라와 맵을 유지하세요. 단일 메시만 자동 배치합니다. 배치는 Ctrl+Z로 취소할 수 있습니다.

첫 검색과 임포트 확인에는 인터넷이 필요합니다. 임포트한 데이터는 프로젝트의 `Content/SimReady` 아래에, 원본은 SSD 캐시의 `unreal-v1`에 둡니다. 코드 제거는 에디터에서 플러그인을 비활성화하고 닫은 뒤 플러그인 폴더만 분리합니다. 레벨이 참조하는 UAsset과 출처 기록, 다른 도구의 캐시는 그대로 두세요.

**이관 및 제거 시 USD Core를 유지하세요.** 이 버전에서 검증한 테이프와 상자의 재질은 `/USDCore/Materials` 아래의 부모 재질을 참조합니다. 새 프로젝트로 옮길 때는 해당 폴더 구조로 저장한 UAsset과 `Attribution.json`을 함께 보관하고 대상 프로젝트에서 USD Core를 활성화하세요. SimReady Browser와 USD Importer를 뺀 별도 에디터에서 USD Core만 유지해 두 모델을 다시 읽었습니다. USD Core까지 끄면 부모 재질이 누락됩니다. 게임 쿠킹은 별도 확인이 필요합니다.

## 문제가 생기면

- 모듈 호환 메시지가 표시되면 프로젝트와 같은 UE 5.9.0 설치를 `-Engine`으로 지정해 새로 빌드합니다. 컴파일러와 Windows SDK 누락 여부를 확인하세요.
- 배치 파일을 실행할 수 없는 환경에서는 승인된 개발 환경에서 [소스 빌드 안내](https://github.com/fairypark/simready-asset-browser/blob/v0.1.3/README.md)로 직접 빌드할 수 있습니다.
- 모델이 배치되지 않으면 PIE 종료, 프로젝트 맵 저장, 현재 레벨 잠금 해제, 단일 메시 여부, 출력 로그의 `LogSimReady`와 `LogPython`을 확인하세요. USD 임포트 실패로 남은 폴더를 자동으로 지우지 않습니다.
- 베타는 정적 메시와 Preview Surface 변환을 지원합니다. 모델의 라이선스와 귀속 문구를 확인하고, 물리 시뮬레이션 전에 단순 충돌과 질량을 직접 설정하세요.

[전체 사용법](https://github.com/fairypark/simready-asset-browser/blob/v0.1.3/README.md) · [검증과 한계](https://github.com/fairypark/simready-asset-browser/blob/v0.1.3/Docs/Validation.ko.md) · [Unreal Engine 이용 조건](https://www.unrealengine.com/eula/unreal) · [코드 라이선스](LICENSE)
