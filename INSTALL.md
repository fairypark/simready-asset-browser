# SimReady Asset Browser 0.1.7 Beta 설치

독립적으로 유지보수하는 UE 5.9 에디터 플러그인입니다. Epic Games 및 NVIDIA의 공식 제품이 아닙니다. 설치 전에 [바이너리 이용 조건](BINARY-TERMS.md)과 [코드 라이선스](LICENSE)를 확인하세요. Unreal Engine은 별도로 설치해야 하며 NVIDIA 모델은 포함하지 않습니다.

## 1. 엔진 공용 설치 · Visual Studio 없이

대상은 **Epic Games Launcher UE 5.9.0 정식 Win64, BuildId 61469031**입니다. 플러그인은 미리 컴파일되어 있습니다. 프로젝트 자체의 C++ 코드나 다른 플러그인이 요구하는 빌드 도구는 별개입니다.

1. **`SimReadyBrowser-0.1.7-UE5.9.0-Win64-Prebuilt.zip`**과 같은 버전의 `SHA256SUMS.txt`를 준비합니다. [공개 릴리즈](https://github.com/fairypark/simready-asset-browser/releases)에서 설치할 때는 선택한 버전의 두 파일을 사용하세요. `BuildKit`과 `Source code`는 직접 빌드하는 용도입니다.
2. PowerShell에서 아래 명령으로 ZIP의 SHA-256을 같은 이름의 체크섬과 대조하고 에디터의 `BuildId`를 확인하세요. 엔진 경로가 다르면 실제 경로로 바꿉니다. 버전이나 ID가 다르면 일치하는 설치본을 사용하거나 아래의 소스 빌드 절차를 따르세요.

```powershell
Get-FileHash .\SimReadyBrowser-0.1.7-UE5.9.0-Win64-Prebuilt.zip -Algorithm SHA256
(Get-Content -Raw 'C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.modules' | ConvertFrom-Json).BuildId
```

3. 작업을 저장하고 해당 엔진의 에디터를 모두 닫습니다. 업데이트할 때는 기존 `SimReadyBrowser` 폴더를 엔진과 프로젝트의 플러그인 검색 경로 밖에 백업하세요. 구버전과 새 버전을 섞거나 같은 플러그인을 엔진과 프로젝트에 중복 설치하지 마세요.
4. ZIP 안의 **`SimReadyBrowser` 폴더 하나**를 `C:\Program Files\Epic Games\UE_5.9\Engine\Plugins\Marketplace\`에 복사합니다. `Marketplace`가 없으면 만드세요. 이 위치는 Windows 쓰기 권한이 필요할 수 있습니다. 올바른 구조는 아래와 같습니다.

```text
UE_5.9\Engine\Plugins\Marketplace\SimReadyBrowser\
    SimReadyBrowser.uplugin
    Binaries\Win64\UnrealEditor-SimReadyBrowser.dll
    Binaries\Win64\UnrealEditor.modules
    Resources\SimReady.svg
    Resources\Icon128.png
    Resources\provider.py
    Resources\import_asset.py
    Resources\game_assets.py
    Source\
```

한 프로젝트에만 설치하려면 같은 폴더를 `<프로젝트>\Plugins\SimReadyBrowser\`에 둡니다. ZIP 이름의 상위 폴더가 한 단계 더 생기지 않게 하세요. 설치는 한 엔진에 한 번, 활성화는 사용할 프로젝트마다 합니다.

## 2. 프로젝트에서 사용하기

1. UE에 **USD Importer**, **Python Editor Script Plugin** 및 내장 Python 3.13이 있는지 확인하세요. **편집 → 플러그인 / Edit → Plugins**에서 **SimReady Asset Browser for Unreal**을 활성화하고 의존 플러그인 안내를 확인한 뒤 필요하면 재시작합니다.
2. **창 → SimReady 에셋 브라우저 / Window → SimReady Asset Browser** 또는 툴바의 초록색 큐브와 체크 표시가 있는 **SimReady** 버튼을 선택합니다. UI는 에디터 언어를 따릅니다. 에셋 이름은 영어로 검색합니다.
3. 목록은 화면에 들어오는 카드부터 채우고 아래쪽 일부를 미리 읽습니다. 휠이나 스크롤바로 탐색하고 슬라이더로 크기를 조절하세요. **전체 미리 읽기 / Load all previews**를 누르면 현재 검색 결과의 나머지도 백그라운드에서 준비합니다. **주변만 읽기 / Nearby only**로 돌아가거나 일시정지할 수 있습니다. 좁은 탭에서는 상세 화면을 닫으면 목록으로 돌아갑니다. 목록 탐색만으로 모델을 받지 않습니다.
4. 가져오기를 시험할 때는 저장한 테스트 맵의 원근 뷰포트를 활성화하세요. `tape_clear_a01`을 검색해 출처와 이용 조건을 확인하고 카드를 바닥으로 드래그합니다. 검증과 변환이 끝날 때까지 카메라와 맵을 유지하세요. 단일 메시만 자동 배치합니다. 배치는 Ctrl+Z로 취소할 수 있습니다.

**하단에 도킹할 때** 가로로 충분히 넓으면 왼쪽에 검색과 필터, 오른쪽에 카드가 표시됩니다. 가운데 세로선을 끌어 너비를 조절하세요. 왼쪽 위 **설정 / Settings**에서 SSD 캐시를 관리합니다. 낮은 창에서는 왼쪽에 마우스를 놓고 휠을 굴리면 도구만 스크롤됩니다. 창이 좁아지면 검색과 **SSD 캐시** 버튼이 카드 위로 이동합니다.

첫 검색과 임포트 확인에는 인터넷이 필요합니다. 임포트한 데이터는 프로젝트의 `Content/SimReady` 아래에, 원본은 SSD 캐시의 `unreal-v1`에 둡니다. 제거할 때는 사용 중인 모든 프로젝트에서 비활성화하고 에디터를 닫은 뒤 플러그인 폴더만 분리합니다. 레벨이 참조하는 UAsset과 출처 기록, 다른 도구의 캐시는 그대로 두세요.

### 선택 사항 · 소스에서 직접 빌드하기

`SimReadyBrowser-0.1.7-UE5.9-Win64-BuildKit.zip` 또는 전체 소스 ZIP을 프로젝트와 엔진 밖의 쓰기 가능한 짧은 경로에 풉니다. 이 방식에는 UE 5.9.0, Visual Studio의 **Game development with C++**, MSVC x64와 Windows SDK가 필요합니다. 확인한 조합은 MSVC 14.44, SDK 10.0.26100.0입니다.

- `.\Build.cmd`는 `dist\SimReadyBrowser-0.1.7-UE5.9-Win64.zip`을 만듭니다. 위와 같은 위치에 직접 풀 수 있습니다.
- `.\Build.cmd -InstallEngine`은 빌드 후 `BuildId`와 파일을 검사하고 해당 엔진의 `Plugins\Marketplace`에 설치합니다. 다른 엔진 경로는 `.\Build.cmd -Engine "D:\Epic\UE_5.9\Engine" -InstallEngine`처럼 지정합니다.
- 기존 결과를 덮어쓰지 않습니다. 다른 출력 경로는 `-OutputDirectory .\dist-new`로 지정하세요. 로컬 빌드는 컴파일 시각 등에 따라 해시가 달라질 수 있습니다. 설치 도구는 프로젝트 설정이나 사용자 권한을 변경하지 않습니다.

## 3. 물리 액터 만들기와 게임 쿠킹

1. 임포트한 `tape_clear_a01` 또는 `box_cardboard_a01`을 선택하고 **게임용 물리 에셋 생성 / Build game physics assets**을 누릅니다. 온라인으로 버전과 라이선스를 다시 검증하며 캐시 파일을 재사용합니다. 원본을 덮어쓰거나 레벨 액터를 바꾸지 않습니다.
2. **물리 블루프린트 드래그 / Drag physics Blueprint**에서 `BP_` 항목을 프로젝트의 원근 뷰포트로 끌어 놓습니다. 바닥 위에서 높이를 주고 시뮬레이션을 실행합니다. 기본 카드와 **정적 메시 / Static mesh**로 만든 액터에는 자동으로 물리가 켜지지 않습니다. 수치는 기본 크기, 1배 스케일 기준입니다.
3. `Content/SimReady/<이름>_<버전 키>/GameReady/`의 에셋 7개는 블루프린트, 메시, 재질, 물리 재질과 텍스처 3개입니다. 메시의 단순 충돌은 근사치입니다. 새 레벨에서 원본과 별도로 검증하고, 배포할 맵을 저장해 패키징 대상에 포함하세요. **게임용 귀속 문구 복사**로 변경 내역과 출처를 크레딧에 반영하세요.
4. 독립 프로젝트로 이관하려면 `GameReady` 에셋 전체를 같은 패키지 경로에 가져가고 해당 `Attribution.json`도 별도로 보존합니다. 블루프린트만 참조한 테스트 맵은 SimReady Browser, USD Core, USD Importer 없이 Win64 Development와 Shipping에서 쿠킹·실행했습니다. 에디터에서 다시 목록과 원본을 관리할 때는 원본 폴더와 플러그인도 필요합니다.
5. **기존 정적 메시를 쓰는 프로젝트에서는 USD Core를 유지하세요.** 두 원본의 머티리얼 인스턴스가 `/USDCore/Materials`를 참조합니다. 0.1.3에서 이미 임포트한 정적 에셋에는 패키징 후 USD 클래스 로드 오류가 남을 수 있습니다. 플러그인을 업데이트해도 기존 파일은 바뀌지 않습니다. 물리 복사본을 새 레벨에서 검증하고 기존 참조는 직접 확인하세요. 기존 맵과 이전 파일을 자동으로 교체하지 않습니다.

## 문제가 생기면

- 모듈 호환 메시지가 표시되면 재빌드 전에 버전과 `BuildId`, 중복 설치, DLL과 `UnrealEditor.modules` 위치를 확인하세요. 호환 정보 파일을 직접 고치지 마세요. 다른 빌드의 엔진을 쓴다면 그 엔진에서 소스 빌드가 필요할 수 있습니다.
- 배치 파일 실행이 제한되면 UE 5.9.0 내장 Python으로 `Tools/build.py -Engine "<UE_5.9>\Engine"`을 실행할 수 있습니다.
- 모델이 배치되지 않으면 PIE 종료, 프로젝트 맵 저장, 현재 레벨 잠금 해제, 단일 메시 여부, 출력 로그의 `LogSimReady`와 `LogPython`을 확인하세요. USD 임포트 실패로 남은 폴더를 자동으로 지우지 않습니다.
- 물리 변환은 현재 Z-up 단일 강체, 단일 콜라이더, 대각 관성, 명시적 물리 재질, 상자 또는 세로축이 Z인 원형 링, 지원되는 불투명 PBR 재질에 한정합니다. 관절, 움직이는 부품, 원본 SDF나 MDL의 완전한 복제는 지원하지 않습니다. 필요한 값이 없거나 기존 `GameReady` 폴더에 문제가 있으면 Output Log를 확인하세요.

전체 소스의 `Docs/PhysicsAndCooking.ko.md`에 수치와 재현 절차가 있습니다.

[Unreal Engine 이용 조건](https://www.unrealengine.com/eula/unrealengine) · [바이너리 이용 조건](BINARY-TERMS.md) · [코드 라이선스](LICENSE)
