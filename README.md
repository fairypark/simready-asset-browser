# SimReady Asset Browser for Unreal

**UE 5.9.0 · Win64 · 0.1.3 Beta**

언리얼 에디터에서 NVIDIA SimReady 소품을 검색한 뒤 원하는 카드를 뷰포트에 놓으면, 선택한 버전을 가져와 정적 메시로 배치합니다. 한국어와 영어 UI를 지원하며 원본 출처와 라이선스를 프로젝트에 남깁니다. 현재 공개 `nvidia/simready-assets` 데이터셋 한 곳을 지원합니다.

[빌드 키트 ZIP](https://github.com/fairypark/simready-asset-browser/releases/download/v0.1.3/SimReadyBrowser-0.1.3-UE5.9-Win64-BuildKit.zip) · [전체 소스와 검증 자료](https://github.com/fairypark/simready-asset-browser/releases/download/v0.1.3/SimReadyBrowser-0.1.3-Source.zip) · [SHA-256](https://github.com/fairypark/simready-asset-browser/releases/download/v0.1.3/SHA256SUMS.txt) · [설치 안내](INSTALL.md) · [검증 보고서](Docs/Validation.ko.md)

![영어 에디터에서 원격 카드를 마우스로 드래그해 배치한 테이프](Docs/Evidence/v013-en-remote.png)

[한국어 탭](Docs/Evidence/v013-ko-tab.png) · [영어 탭](Docs/Evidence/v013-en-tab.png) · [드롭 후 진행 표시](Docs/Evidence/v013-en-progress.png) · [한국어 상세에서 직접 배치](Docs/Evidence/v013-ko-handle.png)

## 설치

1. **빌드 키트**를 프로젝트 밖에 풀고 `Build.cmd`를 실행합니다. UE 5.9.0, Visual Studio의 C++ 게임 개발 도구와 Windows SDK가 필요합니다. 설치 ZIP을 갖고 있다면 2단계에서 시작하세요.
2. 대상 에디터를 닫고 `dist/SimReadyBrowser-0.1.3-UE5.9-Win64.zip`을 프로젝트의 `Plugins`에 풉니다. `Plugins/SimReadyBrowser/SimReadyBrowser.uplugin`을 확인합니다.
3. 에디터의 **편집 → 플러그인 / Edit → Plugins**에서 **SimReady Asset Browser for Unreal**을 활성화하고 재시작합니다. UE 내장 USD Importer와 Python Editor Script Plugin을 사용합니다. 별도 Python 설치, pip, 계정, 개인 토큰, Advisor, Codex, Fab, MCP가 필요 없습니다.
4. **창 → SimReady 에셋 브라우저 / Window → SimReady Asset Browser** 또는 콘텐츠 브라우저 툴바의 **SimReady**를 누릅니다. 툴바가 좁으면 오버플로 메뉴를 확인합니다. 첫 검색과 임포트 검증에는 인터넷이 필요합니다.

[Unreal Engine 이용 조건](https://www.unrealengine.com/eula/unreal)의 엔진 도구 배포 조항을 고려해 GitHub에는 직접 작성한 소스와 로컬 빌드 도구를 제공합니다. 공개 ZIP에 미리 컴파일한 DLL, 엔진, 에셋 원본과 캐시는 없습니다. 다른 엔진 버전과 플랫폼은 검증하지 않았습니다.

## 첫 사용

UE 에디터의 언어 설정이 한국어면 한국어, 영어면 영어로 표시됩니다. 설정을 바꾼 뒤 UE가 재시작을 안내하면 재시작하세요. 원본 에셋 이름, 분류 경로, 라이선스와 커밋은 원문을 유지합니다. 좁은 탭에서 상세 보기를 열면 **목록 / Results**로 돌아갈 수 있습니다.

- 검색창에 `tape_clear`를 입력하고 Enter 또는 Search를 누릅니다. 영문 이름과 카테고리를 공백 단위로 대조합니다. 검색어는 로컬에서 처리합니다. 인덱스는 1시간 캐시하며 Refresh로 갱신합니다.
- 카테고리를 선택하고 Previous / Next로 이동합니다. 페이지마다 최대 8건의 메타데이터와 썸네일 하나씩만 읽습니다. 라이선스 필터는 **현재 페이지**에 적용됩니다. 상단 검색 건수는 필터 적용 전입니다. 빈 페이지라면 다음 페이지도 확인합니다. Favorite으로 등록하고 Favorites로 모아 볼 수 있습니다.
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

## 라이선스와 변환 범위

CC BY 4.0 또는 CC0 1.0으로 표시되고 일치하는 고지를 받은 항목만 허용합니다. 미확인, 비상업용, 기타 라이선스는 가져오기를 차단합니다. Eligible은 1차 후보입니다. 모형의 상표, 초상권, 별도 권리와 개별 이용 조건을 확인하세요. CC BY는 저작자, 출처, 라이선스 링크, 변경 내용을 표시해야 합니다. 귀속 원문은 프로젝트의 Attribution.json과 함께 보관하고 제품 크레딧에도 반영하세요. JSON이 게임 패키지에 자동 포함되지는 않습니다.

UE USD Importer의 Preview Surface 경로로 변환합니다. MDL 실행, PhysX·MuJoCo·Newton 동작 복제, 모델 조립, 애니메이션과 원본 색상 일치는 지원 범위 밖입니다. Static Mesh Editor에서 크기, 피벗, 재질 슬롯, 텍스처 연결, 충돌과 질량을 확인한 뒤 사용하세요. 게임 모듈은 없으며 의존 플러그인은 Editor 타깃으로 제한합니다.

**플러그인을 제거하거나 프로젝트를 옮길 때는 USD Core를 유지하세요.** 두 테스트 모델의 머티리얼 인스턴스는 `/USDCore/Materials`를 참조합니다. 새 프로젝트에 UAsset과 귀속 기록을 옮겨 USD Core만 켜고 재질 연결을 확인했습니다. USD Core까지 끄면 부모 재질이 누락됩니다. 게임 쿠킹과 런타임은 프로젝트별 검증이 필요합니다.

## 개발과 검증

```powershell
$engine = 'C:\Program Files\Epic Games\UE_5.9\Engine'
$python = "$engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe"
$package = Join-Path $env:TEMP ("SRBuild-" + [guid]::NewGuid())
& $python -I -B Tests/test_provider.py -v
& "$engine\Build\BatchFiles\RunUAT.bat" BuildPlugin "-Plugin=$pwd\SimReadyBrowser\SimReadyBrowser.uplugin" "-Package=$package" -TargetPlatforms=Win64 -NoTargetPlatforms -NoP4 -UTF8Output
if ($LASTEXITCODE -eq 0) { & $python -I -B Tools/package.py $package }
```

선택적 검증은 `& .\Tests\RunEditorCheck.ps1 -Language ko -RemoteDrag`로 원격 취소·재시도와 배치를, `& .\Tests\RunEditorCheck.ps1 -Language en -VerifyDrag`로 버튼 및 기존 메시 드래그를 검사합니다. 이 명령은 공개 테이프 하나를 각 임시 캐시로 다운로드하며 창 없는 에디터에서 Slate 입력을 사용합니다.

BuildPlugin 출력은 새 빈 경로를 사용하세요. 소스판에서 `SimReadyBrowser`만 제품 플러그인입니다. `Tests/SRBrowserCheck`는 격리 에디터 테스트 전용이며 설치 패키지에 포함되지 않습니다.

[검증 결과와 한계](Docs/Validation.ko.md) · [Fab 비교](Docs/FabReview.ko.md) · [공유 캐시 규약](Docs/CacheContract.ko.md) · [버전 기록](CHANGELOG.md) · [코드 라이선스](LICENSE)

## 코드와 예시의 출처

독립 개발한 플러그인입니다. NVIDIA 또는 Epic Games와 제휴하지 않습니다. [MIT 라이선스](LICENSE)는 직접 작성한 코드에 적용합니다. 스크린샷의 미리보기와 `tape_clear_a01`, `box_cardboard_a01`은 [NVIDIA SimReady, 고정 버전 653d91e18201](https://huggingface.co/datasets/nvidia/simready-assets/tree/653d91e182011f357cf1644013cc94ddf194d349)의 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) 자료입니다. 패키지에 개별 저작자 이름은 없었습니다. 에디터에 맞게 미리보기를 축소하고 두 모델의 USD를 UE 메시와 재질로 변환해 조명 아래 배치했습니다. Unreal 및 Unreal Engine은 Epic Games, Inc.의 상표입니다.

## 공식 참고 자료

- [NVIDIA SimReady Central Library](https://docs.omniverse.nvidia.com/simready/latest/simready-central.html), [등록 인덱스](https://github.com/NVIDIA-Omniverse/simready-central), [검색 Space](https://huggingface.co/spaces/nvidia/simready-central)
- [UE 5.9 USD](https://dev.epicgames.com/documentation/unreal-engine/universal-scene-description-in-unreal-engine?application_version=5.9), [Isaac Sim Search](https://docs.isaacsim.omniverse.nvidia.com/latest/utilities/tutorial_search_extension.html)
- [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/)
