# SimReady Asset Browser 0.1.4 Beta 설치

UE 5.9.0 정식판과 Win64용 독립 에디터 플러그인입니다. 이 저장소는 NVIDIA 및 Epic Games와 제휴하지 않습니다. 소스 빌드 키트는 자체 모듈과 스크립트를 담고 있으며, 사용자 PC의 Unreal Engine으로 설치 ZIP을 만듭니다. 엔진, SDK, NVIDIA 모델, 캐시, 미리 빌드한 DLL은 공개 키트에 들어 있지 않습니다.

## 1. 설치 방식 선택

| 사용 목적 | 키트 폴더에서 실행할 명령 | 설치 위치 |
| --- | --- | --- |
| 같은 엔진의 여러 프로젝트에서 사용 | `.\Build.cmd -InstallEngine` | `Engine\Plugins\Marketplace\SimReadyBrowser` |
| 한 프로젝트에서 버전을 따로 관리 | `.\Build.cmd` | 생성된 ZIP을 프로젝트의 `Plugins`에 직접 풀기 |

**같은 엔진과 프로젝트에 중복 설치하지 마세요.** GitHub에서 파일을 받는 것만으로 PC 설정이 바뀌지 않습니다. 두 명령 중 한 가지를 선택합니다. 어떤 방식도 프로젝트를 자동으로 수정하거나 에디터를 재시작하지 않습니다.

### 준비 사항

1. `SimReadyBrowser-0.1.4-UE5.9-Win64-BuildKit.zip`과 해당 버전의 `SHA256SUMS.txt`를 준비합니다. PowerShell의 `Get-FileHash .\SimReadyBrowser-0.1.4-UE5.9-Win64-BuildKit.zip -Algorithm SHA256` 결과를 대조합니다. 전체 소스 ZIP에도 동일한 빌드 도구가 있습니다.
2. Windows에 UE 5.9.0, Visual Studio의 **Game development with C++**, MSVC x64 빌드 도구와 Windows SDK가 필요합니다. 확인한 조합은 MSVC 14.44, SDK 10.0.26100.0입니다. UE 설치에 포함된 **USD Importer**, **Python Editor Script Plugin** 및 내장 Python 3.13을 사용합니다.
3. 대상 엔진에서 열어 둔 작업을 저장하고 에디터를 닫습니다. 키트를 프로젝트와 엔진 밖의 쓰기 가능한 짧은 경로에 풀고 PowerShell에서 위 표의 한 가지 명령을 실행합니다. 빌드 도구는 프로젝트를 열거나 에셋을 다운로드하지 않습니다. 엔진 위치가 다르면 아래처럼 첫 옵션으로 `-Engine`을 지정합니다. 빌드에는 UE 내장 Python을 사용합니다.

```powershell
.\Build.cmd -Engine "D:\Epic\UE_5.9\Engine" -InstallEngine
```

빌드 결과는 `dist\SimReadyBrowser-0.1.4-UE5.9-Win64.zip`입니다. 빌드가 성공하면 파일의 SHA-256과 임시 빌드 경로도 표시됩니다. 같은 ZIP이 있으면 덮어쓰지 않습니다. 다시 만들 때는 `-OutputDirectory .\dist-new`를 지정하세요. DLL과 ZIP에는 컴파일 정보와 시각 등이 들어가므로 로컬 빌드의 해시는 각기 다를 수 있습니다. 체크섬은 파일 이름이 일치하는 배포물에만 적용합니다.

## 2. 설치 및 활성화

### 공용 설치

`-InstallEngine`을 선택하면 빌드한 플러그인과 에디터의 `BuildId`를 대조하고 15개 파일을 임시 위치에서 검사합니다. 성공하면 `Engine\Plugins\Marketplace\SimReadyBrowser\SimReadyBrowser.uplugin`이 생기고 `Shared engine plugin`이 출력됩니다. 3번 활성화 단계로 이동하세요.

- 기본 엔진 경로는 `C:\Program Files\Epic Games\UE_5.9\Engine`입니다. 다른 UE 설치와 다른 PC에는 각각 설치해야 합니다. 패치나 엔진 빌드가 바뀌면 호환성을 다시 확인하세요.
- 직접 만든 설치 ZIP만 있다면 `Engine\Plugins\Marketplace`에 풀어도 됩니다. 키트와 저장소 전체를 엔진에 넣지 마세요.
- 기존 플러그인의 내용이 다르거나 다른 엔진 플러그인 폴더에 같은 이름이 있으면 설치를 중단합니다. 도구는 사용자 권한을 변경하지 않습니다. 권한 오류가 나면 이미 생성한 ZIP을 쓰기 권한이 있는 프로젝트에 설치할 수 있습니다.
- 공용 설치를 업데이트할 때는 작업을 저장하고 해당 엔진의 에디터를 모두 닫은 뒤 기존 `SimReadyBrowser` 폴더를 플러그인 검색 경로 밖으로 백업하세요. 공용 버전을 쓰기 전에 각 프로젝트의 `Plugins` 아래 같은 이름의 복사본도 확인합니다. 제거하기 전에 사용 중인 프로젝트에서 먼저 비활성화하세요.

### 프로젝트별 설치

`Build.cmd`만 사용했거나 이미 로컬 설치 ZIP이 있는 경우 아래 1~2번을 진행하세요.

1. 대상 에디터를 닫고, 프로젝트를 먼저 백업하세요. 업데이트 시 기존 `Plugins\SimReadyBrowser`를 프로젝트 밖에 따로 보관해 구버전 모듈과 섞이지 않게 합니다.
2. 설치 ZIP을 프로젝트의 `Plugins` 안에 풉니다. 올바른 구조는 `Plugins\SimReadyBrowser\SimReadyBrowser.uplugin`과 같은 위치의 `Binaries`, `Resources`, `Source`입니다. 빌드 키트 또는 저장소 전체를 Plugins에 복사하면 안 됩니다.

### 설치 후 프로젝트별 활성화

3. 사용할 프로젝트를 열어 **편집 → 플러그인 / Edit → Plugins**에서 **SimReady Asset Browser for Unreal**을 활성화합니다. 필요하면 의존 플러그인 안내를 확인하고 재시작합니다.
4. **창 → SimReady 에셋 브라우저 / Window → SimReady Asset Browser** 또는 콘텐츠 브라우저의 **SimReady**를 선택합니다. UI 언어는 UE 에디터의 언어를 따릅니다. 원본 이름은 영어로 검색합니다.
5. 프로젝트에 저장한 테스트 맵의 원근 뷰포트를 활성화합니다. `tape_clear_a01`을 검색해 출처와 이용 조건을 확인하고 카드를 바닥으로 드래그합니다. 검증과 변환이 끝날 때까지 카메라와 맵을 유지하세요. 단일 메시만 자동 배치합니다. 배치는 Ctrl+Z로 취소할 수 있습니다.

첫 검색과 임포트 확인에는 인터넷이 필요합니다. 임포트한 데이터는 프로젝트의 `Content/SimReady` 아래에, 원본은 SSD 캐시의 `unreal-v1`에 둡니다. 코드 제거는 에디터에서 플러그인을 비활성화하고 닫은 뒤 플러그인 폴더만 분리합니다. 레벨이 참조하는 UAsset과 출처 기록, 다른 도구의 캐시는 그대로 두세요.

## 3. 물리 액터 만들기와 게임 쿠킹

1. 임포트한 `tape_clear_a01` 또는 `box_cardboard_a01`을 선택하고 **게임용 물리 에셋 생성 / Build game physics assets**을 누릅니다. 온라인으로 버전과 라이선스를 다시 검증하며 캐시 파일을 재사용합니다. 원본을 덮어쓰거나 레벨 액터를 바꾸지 않습니다.
2. **물리 블루프린트 드래그 / Drag physics Blueprint**에서 `BP_` 항목을 프로젝트의 원근 뷰포트로 끌어 놓습니다. 바닥 위에서 높이를 주고 시뮬레이션을 실행합니다. 기본 카드와 **정적 메시 / Static mesh**로 만든 액터에는 자동으로 물리가 켜지지 않습니다. 수치는 기본 크기, 1배 스케일 기준입니다.
3. `Content/SimReady/<이름>_<버전 키>/GameReady/`의 에셋 7개는 블루프린트, 메시, 재질, 물리 재질과 텍스처 3개입니다. 메시의 단순 충돌은 근사치입니다. 새 레벨에서 원본과 별도로 검증하고, 배포할 맵을 저장해 패키징 대상에 포함하세요. **게임용 귀속 문구 복사**로 변경 내역과 출처를 크레딧에 반영하세요.
4. 독립 프로젝트로 이관하려면 `GameReady` 에셋 전체를 같은 패키지 경로에 가져가고 해당 `Attribution.json`도 별도로 보존합니다. 블루프린트만 참조한 테스트 맵은 SimReady Browser, USD Core, USD Importer 없이 Win64 Development와 Shipping에서 쿠킹·실행했습니다. 에디터에서 다시 목록과 원본을 관리할 때는 원본 폴더와 플러그인도 필요합니다.
5. **기존 정적 메시를 쓰는 프로젝트에서는 USD Core를 유지하세요.** 두 원본의 머티리얼 인스턴스가 `/USDCore/Materials`를 참조합니다. 0.1.3에서 이미 임포트한 정적 에셋에는 패키징 후 USD 클래스 로드 오류가 남을 수 있습니다. 플러그인을 업데이트해도 기존 파일은 바뀌지 않습니다. 물리 복사본을 새 레벨에서 검증하고 기존 참조는 직접 확인하세요. 기존 맵과 이전 파일을 자동으로 교체하지 않습니다.

## 문제가 생기면

- 모듈 호환 메시지가 표시되면 프로젝트와 같은 UE 5.9.0 설치를 `-Engine`으로 지정해 새로 빌드합니다. 컴파일러와 Windows SDK 누락 여부를 확인하세요.
- 배치 파일 실행이 제한되면 UE 5.9.0 내장 Python으로 `Tools/build.py -Engine "<UE_5.9>\Engine"`을 실행할 수 있습니다.
- 모델이 배치되지 않으면 PIE 종료, 프로젝트 맵 저장, 현재 레벨 잠금 해제, 단일 메시 여부, 출력 로그의 `LogSimReady`와 `LogPython`을 확인하세요. USD 임포트 실패로 남은 폴더를 자동으로 지우지 않습니다.
- 물리 변환은 현재 Z-up 단일 강체, 단일 콜라이더, 대각 관성, 명시적 물리 재질, 상자 또는 세로축이 Z인 원형 링, 지원되는 불투명 PBR 재질에 한정합니다. 관절, 움직이는 부품, 원본 SDF나 MDL의 완전한 복제는 지원하지 않습니다. 필요한 값이 없거나 기존 `GameReady` 폴더에 문제가 있으면 Output Log를 확인하세요.

전체 소스의 `Docs/PhysicsAndCooking.ko.md`에 수치와 재현 절차가 있습니다.

[Unreal Engine 이용 조건](https://www.unrealengine.com/eula/unreal) · [코드 라이선스](LICENSE)
