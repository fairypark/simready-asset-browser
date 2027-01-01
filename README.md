# <img src="SimReadyBrowser/Resources/Icon128.png" alt="" width="40" height="40"> SimReady Asset Browser for Unreal

**UE 5.9.0 · Win64 · 0.1.7 Beta**

언리얼 에디터 안에서 NVIDIA SimReady 소품을 검색하고, 카드를 뷰포트에 놓으면 선택한 버전만 가져와 정적 메시로 배치합니다. 한국어·영어 UI를 지원하며 출처와 라이선스를 프로젝트에 남깁니다. 지원하는 상자와 링은 **게임용 물리 에셋 생성**으로 별도 Chaos 블루프린트를 만들 수 있습니다. 현재 공개 `nvidia/simready-assets` 데이터셋을 지원합니다.

**[v0.1.7 설치 ZIP 받기 · Visual Studio 없이 설치](https://github.com/fairypark/simready-asset-browser/releases/download/v0.1.7/SimReadyBrowser-0.1.7-UE5.9.0-Win64-Prebuilt.zip)** · [설치 안내](INSTALL.md) · [전체 다운로드와 체크섬](https://github.com/fairypark/simready-asset-browser/releases/tag/v0.1.7) · [바이너리 이용 조건](BINARY-TERMS.md)

[![실제 UE 레벨 툴바 아이콘](Docs/Evidence/v016-level.png)　![콘텐츠 브라우저 버튼](Docs/Evidence/v016-toolbar.png)　![한국어 탭](Docs/Evidence/v016-ko-tab.png)　![영어 탭](Docs/Evidence/v016-en-tab.png)](Docs/Icons.ko.md)

![하단에 도킹한 SimReady와 콘텐츠 브라우저](Docs/Evidence/v017-ko-dock.png)

**v0.1.7부터 넓은 하단 탭**에서는 왼쪽에 검색·필터·설정이 모이고 오른쪽 전체 높이를 카드로 사용합니다. 가운데 세로선을 끌어서 폭을 바꿀 수 있습니다. [같은 크기에서 이전 버전과 비교](Docs/Layout.ko.md) · [영어 화면](Docs/Evidence/v017-en-wide.png)

[작은 카드로 보기](Docs/Evidence/v017-ko-wide.png) · [구분선 드래그 후](Docs/Evidence/v017-ko-drag.png) · [영문 목록 끝](Docs/Evidence/v015-en-end.png) · [스크롤 및 설치 검증](Docs/Scrolling.ko.md) · [이전 버전의 마우스 드롭](Docs/Evidence/v013-en-remote.png) · [물리와 게임 쿠킹 실측](Docs/PhysicsAndCooking.ko.md)

## 설치

1. **Epic Games Launcher UE 5.9.0 Win64, BuildId 61469031**용 `Prebuilt.zip`을 받고 `SHA256SUMS.txt`와 대조합니다. [설치 안내](INSTALL.md)에 버전 확인 명령이 있습니다. 이 플러그인을 사용하기 위해 Visual Studio를 설치할 필요는 없습니다. C++ 프로젝트나 다른 플러그인을 컴파일할 때는 별도 빌드 도구가 필요할 수 있습니다.
2. 작업을 저장하고 해당 에디터를 모두 닫습니다. 이전 설치가 있다면 플러그인 검색 경로 밖에 백업합니다. ZIP 안의 **`SimReadyBrowser` 폴더**를 아래 한 곳에 풉니다.
   - **엔진 공용** · `UE_5.9\Engine\Plugins\Marketplace\SimReadyBrowser\SimReadyBrowser.uplugin`
   - **프로젝트별** · `<프로젝트>\Plugins\SimReadyBrowser\SimReadyBrowser.uplugin`
3. 사용할 프로젝트마다 **편집 → 플러그인 / Edit → Plugins**에서 **SimReady Asset Browser for Unreal**을 활성화하고 필요하면 재시작합니다. UE 내장 USD Importer와 Python Editor Script Plugin을 사용합니다. 별도 Python, 계정, 개인 토큰, Advisor, Codex, Fab, MCP가 필요 없습니다.
4. **창 → SimReady 에셋 브라우저 / Window → SimReady Asset Browser** 또는 콘텐츠 브라우저 툴바의 **SimReady**를 누릅니다. 0.1.6부터 큐브와 체크 표시가 있는 버튼으로 열 수 있습니다. 첫 검색과 임포트 검증에는 인터넷이 필요합니다.

독립적으로 유지보수하는 커뮤니티 플러그인입니다. Epic Games 및 NVIDIA와 제휴하지 않습니다. [UE 5.9 이용 조건](https://www.unrealengine.com/eula/unrealengine)과 [바이너리 이용 조건](BINARY-TERMS.md)을 확인하세요. 엔진 실행 파일과 에셋 원본은 포함하지 않습니다. 다른 엔진 버전 및 플랫폼은 검증하지 않았습니다. 직접 빌드하려면 `BuildKit.zip`을 받아 `.\Build.cmd` 또는 `.\Build.cmd -InstallEngine`을 실행하세요.

## 첫 사용

UE 에디터의 언어 설정이 한국어면 한국어, 영어면 영어로 표시됩니다. 설정을 바꾼 뒤 UE가 재시작을 안내하면 재시작하세요. 원본 에셋 이름, 분류 경로, 라이선스와 커밋은 원문을 유지합니다. 좁은 탭에서 상세 보기를 열면 **목록 / Results**로 돌아갈 수 있습니다.

- 하단 콘텐츠 브라우저 옆으로 **SimReady** 탭을 끌어 놓으세요. 넓으면 왼쪽 **설정 / Settings**에서 SSD 캐시를 관리합니다. 왼쪽 도구와 오른쪽 카드 목록은 따로 스크롤됩니다. 세로로 긴 중간 폭 탭이나 좁은 탭은 위쪽 검색줄로 전환됩니다. 구분선의 마지막 너비는 프로젝트별 사용자 설정으로 기억합니다.
- 검색창에 `tape_clear`를 입력하고 Enter 또는 Search를 누릅니다. 영문 이름과 카테고리를 공백 단위로 대조합니다. 검색어는 로컬에서 처리합니다. 인덱스는 1시간 캐시하며 Refresh로 갱신합니다.
- **휠 또는 스크롤바**로 탐색하고 슬라이더로 카드 크기를 바꿉니다. 화면에 들어온 카드의 정보와 미리보기를 먼저 표시합니다. 그다음 한 화면과 한 줄 정도를 미리 읽고, 스크롤하면 새 위치를 우선합니다. 기본 미리 읽기는 최대 40건입니다.
- **전체 미리 읽기 / Load all previews**는 화면 주변에 다 들어오지 않는 검색 결과가 있을 때 나타납니다. 누르면 스크롤을 멈춰도 화면 밖의 나머지를 계속 준비합니다. 모델은 받지 않지만 미리보기가 많으면 트래픽과 디스크 사용량이 커질 수 있습니다. 남은 결과가 128건을 넘으면 먼저 확인합니다. **주변만 읽기 / Nearby only**로 돌아가거나 **일시정지 / Pause**와 **계속 / Resume**으로 제어할 수 있습니다. 검색어나 필터를 바꾸면 기본값으로 돌아갑니다.
- 카테고리와 즐겨찾기는 인덱스에서 바로 걸러냅니다. 라이선스는 상세 정보를 읽으면서 확인한 일치 항목을 순서대로 추가합니다. 연속해서 일치하지 않는 결과가 많으면 **더 확인 / Check more**를 누르거나 검색어를 좁혀 주세요. 준비된 카드는 백그라운드 로딩 중에도 선택하거나 드래그할 수 있습니다.
- 항목을 눌러 Source, 고정 커밋, 라이선스와 용량을 확인합니다. 크기는 지원하는 원본 파일의 경로별 합계입니다. 네트워크 실제 전송량과 다를 수 있습니다. Author Unspecified는 개별 저작자 미제공을 뜻합니다.
- **SSD 캐시 / SSD cache**를 펼치면 브라우저 전용 `unreal-v1` 폴더의 용량과 파일 수를 확인하고 폴더를 열 수 있습니다. 다운로드 후 **용량 확인 / Measure**로 갱신하세요. 경로 입력란을 비우면 `SIMREADY_CACHE`, 이후 `%LOCALAPPDATA%\SimReadyAdvisor`를 사용합니다. 여유 있는 로컬 드라이브로 바꾸려면 `D:\SimReadyCache` 같은 절대 경로를 입력하고 다시 검색합니다. 프로젝트와 Git 폴더 밖에 두세요. 설정과 즐겨찾기는 사용자별 프로젝트 설정에 남습니다.
- **Download & import USD**를 누르면 라이선스와 BOM을 확인하고 선택 패키지의 USD, 레이어, MDL 원본, 텍스처를 받습니다. 모델 합계 64 MiB 이하, 단일 root USD, BOM 1.0과 지원 확장자만 허용합니다. ZIP, USDZ와 임의 URL을 처리하지 않습니다. 별도 ZIP 해제 과정이 없습니다. 변형 레이어도 포함하며 원격에서 임의로 의존성을 추가 탐색하지 않습니다.
- Cancel은 네트워크 작업을 중단합니다. 재시도하면 검증된 파일을 재사용하고, 서버가 Range를 지원하면 미완료 파일에서 이어받습니다. 원격 메타데이터는 다시 확인합니다. 에디터 안에서 USD 변환이 시작된 뒤에는 취소할 수 없고 잠시 UI가 멈출 수 있습니다.
- 원본은 SSD 캐시에 남습니다. UAsset과 `Attribution.json`은 `Content/SimReady/<이름>_<버전 키>/`에 저장됩니다. 같은 버전은 이 기록을 읽어 기존 메시를 표시합니다. 임포트 도중 실패하거나 메시를 수동 이동한 경우 기록과 폴더가 남을 수 있습니다. Output Log와 프로젝트 파일을 확인하고 백업 후 충돌을 정리하세요. 자동 덮어쓰기나 삭제는 하지 않습니다.
- 상세 패널의 **뷰포트로 드래그 / Drag to viewport** 영역에서 메시를 레벨로 끌거나 **Place in front of camera**를 누릅니다. 후자는 시점 앞에 메시 중심을 놓으므로 공중에 뜰 수 있습니다. 표면에 맞추려면 드래그를 사용합니다. 여러 메시를 가져오면 각각 선택합니다. **Show in Content Browser**로 프로젝트 에셋을 찾을 수 있습니다.
- 배치만 현재 레벨을 변경합니다. Ctrl+Z / Ctrl+Y로 배치를 되돌리거나 복원할 수 있습니다. 디스크에 저장한 UAsset과 캐시는 이 트랜잭션에서 제외됩니다. 콘텐츠 브라우저에서 임포트한 메시 하나를 [우클릭](Docs/Evidence/v013-context-menu.png)하면 고정 버전의 원본 열기와 **귀속 문구 복사**가 표시됩니다. 브라우저의 상세 패널에서도 복사할 수 있습니다. 파일을 수동 이동하거나 출처 기록이 유효하지 않으면 메뉴가 나타나지 않을 수 있습니다.

## 마우스로 직접 배치하기

1. 프로젝트에 저장한 맵에서 원근 뷰포트를 활성화합니다. 엔진 템플릿 자체를 연 경우 먼저 프로젝트의 Content 아래로 복사하거나 다른 이름으로 저장하세요.
2. **프로젝트에 있음 / In project** 상태에서는 단일 메시의 썸네일 또는 **뷰포트로 드래그** 영역을 끌어 놓습니다. 여러 메시가 있으면 원하는 메시를 개별적으로 끕니다.
3. **온라인 / Remote** 상태에서는 허용된 에셋 카드 또는 **드래그로 임포트 및 배치** 영역을 활성 원근 뷰포트에 놓습니다. 드롭 지점에 진행 상태가 뜹니다. 검증과 임포트가 끝나고 메시가 하나면 UE의 기본 배치 처리를 사용합니다. 그동안 뷰포트 크기와 카메라를 유지하세요.
4. 다운로드 중 **취소**하면 배치를 중단합니다. 맵·카메라가 바뀌거나 Undo·Redo가 발생해도 대기 중인 배치를 취소합니다. USD 임포트가 시작된 뒤에는 이미 저장한 파일이 남을 수 있습니다. 여러 메시를 자동으로 조립하지 않습니다.

## 게임에서 물리 시뮬레이션 사용하기

1. 임포트 후 상세 패널에서 **게임용 물리 에셋 생성 / Build game physics assets**을 누릅니다. 원본과 라이선스를 다시 확인합니다. 탭에서 보는 기존 정적 메시와 레벨은 그대로 유지됩니다.
2. 표시된 질량·마찰·반발계수와 충돌 형상 수를 확인합니다. **물리 블루프린트 드래그 / Drag physics Blueprint**의 `BP_` 항목을 뷰포트로 끕니다. 해당 버튼 아래로 스크롤하면 콘텐츠 브라우저에서 찾기와 게임용 귀속 문구 복사가 보입니다.
3. 단위 배율에서 바닥 위에 놓고 **시뮬레이션** 또는 **플레이**로 확인합니다. 카드와 정적 메시 핸들은 기존 방식으로 정적 액터를 배치합니다. `GameReady/SM_…` 메시만 드래그하면 블루프린트의 질량과 무게중심 등 컴포넌트 설정이 적용되지 않습니다.
4. 쿠킹할 레벨을 저장합니다. `Content/SimReady/<이름>_<버전 키>/GameReady/`의 UAsset 7개와 `Attribution.json`을 보관합니다. 새 프로젝트로 옮길 때는 패키지 경로를 유지하고 JSON을 따로 챙기세요. 기존 파일이 있거나 일부가 빠진 폴더는 자동으로 재생성하지 않습니다.

![UE 5.9 Shipping 게임에서 낙하 후 멈춘 상자와 테이프](Docs/Evidence/v014-shipping.png)

물리 지원 대상은 단일 강체·콜라이더, Z-up, 명시적 질량·무게중심·대각 관성과 물리 재질이 있으며 지원하는 불투명 PBR 구조인 상자 또는 Z축 링입니다. 원본 SDF 충돌을 상자 1개 또는 볼록체 24개로 근사합니다. 관절, 회전된 관성축, 여러 물리 재질, 애니메이션, 투명·임의 MDL 재질 등은 지원하지 않습니다. 자세한 범위와 로그는 [물리 및 게임 쿠킹 보고서](Docs/PhysicsAndCooking.ko.md)에 있습니다.

## 라이선스와 변환 범위

CC BY 4.0 또는 CC0 1.0으로 표시되고 일치하는 고지를 받은 항목만 허용합니다. 미확인, 비상업용, 기타 라이선스는 가져오기를 차단합니다. Eligible은 1차 후보입니다. 모형의 상표, 초상권, 별도 권리와 개별 이용 조건을 확인하세요. CC BY는 저작자, 출처, 라이선스 링크, 변경 내용을 표시해야 합니다. 귀속 원문은 프로젝트의 Attribution.json과 함께 보관하고 제품 크레딧에도 반영하세요. JSON이 게임 패키지에 자동 포함되지는 않습니다.

UE USD Importer의 Preview Surface 경로로 변환합니다. MDL 실행, PhysX·MuJoCo·Newton 동작 복제, 모델 조립, 애니메이션과 원본 색상 일치는 지원 범위 밖입니다. Static Mesh Editor에서 크기, 피벗, 재질 슬롯, 텍스처 연결, 충돌과 질량을 확인한 뒤 사용하세요. 게임 모듈은 없으며 의존 플러그인은 Editor 타깃으로 제한합니다.

**정적 임포트의 재질을 쓰는 프로젝트는 USD Core를 유지하세요.** 두 테스트 모델의 머티리얼 인스턴스는 `/USDCore/Materials`를 참조합니다. 새 프로젝트에 UAsset과 귀속 기록을 옮겨 USD Core만 켜고 재질 연결을 확인했습니다. USD Core까지 끄면 부모 재질이 누락됩니다. 0.1.3 에셋은 기존 파일을 그대로 쿠킹할 때 USD 클래스 오류가 남을 수 있습니다. 0.1.4는 새 정적 임포트의 첫 저장 전 USD 전용 사용자 데이터를 제거하며 기존 원본을 수정하지 않습니다. `GameReady`만 이관한 경우 두 시험 모델은 USD 플러그인 없이 쿠킹·실행했습니다.

## 개발과 검증

```powershell
$engine = 'C:\Program Files\Epic Games\UE_5.9\Engine'
$python = "$engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe"
$package = Join-Path $env:TEMP ("SRBuild-" + [guid]::NewGuid())
& $python -I -B -m unittest discover -s Tests -v
& "$engine\Build\BatchFiles\RunUAT.bat" BuildPlugin "-Plugin=$pwd\SimReadyBrowser\SimReadyBrowser.uplugin" "-Package=$package" -TargetPlatforms=Win64 -NoTargetPlatforms -NoP4 -UTF8Output
if ($LASTEXITCODE -eq 0) { & $python -I -B Tools/package.py $package }
```

동일 버전의 공용 설치본을 시험하려면 에디터 시험 명령에 `-UseEnginePlugin`을 추가하세요. 설치한 20개 파일과 지정한 ZIP을 비교한 뒤 프로젝트에 플러그인을 중복 설치하지 않습니다. `-InstallZip`으로 다운로드한 설치 ZIP을 지정할 수 있습니다. [0.1.6 아이콘과 한·영 화면](Docs/Icons.ko.md) · [0.1.5 스크롤·로드 검증](Docs/Scrolling.ko.md) · [0.1.4 기존 프로젝트 검증](Docs/EngineInstall.ko.md)

**자동 검증 언어** · `RunEditorCheck.ps1`, `RunCatalogCheck.ps1`, `RunGridCheck.ps1`은 무인 에디터에 기본으로 `-language=en`을 전달합니다. 평소 에디터의 언어와 지역 설정은 유지합니다. `-ManualDrag`와 `-InteractiveActions`로 직접 조작하는 창은 별도 언어를 지정하지 않으면 사용자 설정을 따릅니다. 한국어 UI 자체를 확인할 때만 `-Language ko`를 추가하세요. UE 5.9.0의 한국어 시작 검사에서는 번역된 문구와 영어 기대값 차이로 3개 검사에서 `Condition failed` 14건이 관찰됐습니다.

선택적 검증은 `& .\Tests\RunEditorCheck.ps1 -RemoteDrag`로 원격 취소·재시도와 배치를, `& .\Tests\RunEditorCheck.ps1 -VerifyDrag`로 버튼과 기존 메시 드래그를 검사합니다. 각 명령은 공개 테이프 하나를 임시 캐시로 다운로드하고 창 없는 에디터에서 Slate 입력을 사용합니다.

두 샘플로 게임까지 검사하려면 [전체 재현 절차](Docs/PhysicsAndCooking.ko.md)를 따르세요. 테스트 프로젝트에서만 실행하며 기본 동작은 Shipping 빌드입니다. UE 5.9 Development 실행 파일은 Trace 제어 포트를 열 수 있어 `-DevelopmentCookOnly`로 쿠킹까지만 진행합니다. 스크립트는 Windows 방화벽 규칙을 바꾸지 않습니다.

BuildPlugin 출력은 새 빈 경로를 사용하세요. 소스판에서 `SimReadyBrowser`만 제품 플러그인입니다. `Tests/SRBrowserCheck`는 격리 에디터 테스트 전용이며 설치 패키지에 포함되지 않습니다.

[검증 결과와 한계](Docs/Validation.ko.md) · [Fab 비교](Docs/FabReview.ko.md) · [공유 캐시 규약](Docs/CacheContract.ko.md) · [버전 기록](CHANGELOG.md) · [코드 라이선스](LICENSE)

## 코드와 예시의 출처

화면에 표시한 개별 에셋의 버전과 출처는 [0.1.7 하단 탭](Docs/Evidence/v017-credits.txt)과 [0.1.5 목록](Docs/Evidence/v015-credits.txt)의 귀속 목록에 있습니다.

독립 개발한 플러그인입니다. NVIDIA 또는 Epic Games와 제휴하지 않습니다. [MIT 라이선스](LICENSE)는 직접 작성한 코드에 적용합니다. 이전 버전의 스크린샷에 사용한 `tape_clear_a01`, `box_cardboard_a01`은 [NVIDIA SimReady, 고정 버전 653d91e18201](https://huggingface.co/datasets/nvidia/simready-assets/tree/653d91e182011f357cf1644013cc94ddf194d349)의 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) 자료입니다. 패키지에 개별 저작자 이름은 없었습니다. 에디터에 맞게 미리보기를 축소하고 두 모델의 USD를 UE 메시와 재질로 변환해 조명 아래 배치했습니다. 0.1.4에서는 PBR 재질과 근사 충돌을 구성해 게임에서도 촬영했습니다. Unreal 및 Unreal Engine은 Epic Games, Inc.의 상표입니다.

## 공식 참고 자료

- [NVIDIA SimReady Central Library](https://docs.omniverse.nvidia.com/simready/latest/simready-central.html), [등록 인덱스](https://github.com/NVIDIA-Omniverse/simready-central), [검색 Space](https://huggingface.co/spaces/nvidia/simready-central)
- [UE 5.9 USD](https://dev.epicgames.com/documentation/unreal-engine/universal-scene-description-in-unreal-engine?application_version=5.9), [Isaac Sim Search](https://docs.isaacsim.omniverse.nvidia.com/latest/utilities/tutorial_search_extension.html)
- [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/)
