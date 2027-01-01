# SimReady Asset Browser 0.1.4 Beta 물리와 게임 쿠킹 검증

2026-12-31 · Windows Win64 · Unreal Engine 5.9.0 · 별도 테스트 프로젝트

**검증한 상자와 테이프는 에디터에서 만든 물리 블루프린트를 그대로 쿠킹해 Shipping 게임에서 움직였다.** 게임 프로젝트에는 `GameReady` 파일만 복사했다. SimReady Browser, USD, Python 플러그인을 설치하거나 실행 중에 원본 USD를 읽을 필요가 없었다. 기존 레벨과 정적 에셋은 자동으로 바뀌지 않는다.

![쿠킹한 게임의 상자와 테이프](Evidence/v014-shipping.png)

[한국어 생성 버튼](Evidence/v014-create.png) · [한국어 테이프 배치](Evidence/v014-ko-drag.png) · [영어 상자 배치](Evidence/v014-en-drag.png) · [D3D12 상자](Evidence/v014-box.png) · [D3D12 테이프](Evidence/v014-tape.png)

## 적용 방법

1. [설치](../INSTALL.md) 후 검색 결과에서 원하는 버전을 정적 메시로 가져온다. 이전 버전으로 임포트한 경우에도 원본과 귀속 기록이 온전하면 생성을 시도할 수 있다.
2. 상세 패널의 **게임용 물리 에셋 생성 / Build game physics assets**를 누른다. 브라우저가 원본 버전과 라이선스를 재확인하고 USD 물리 속성을 읽는다. 이 단계에서는 활성 레벨에 액터가 생기지 않는다.
3. **물리 블루프린트 드래그 / Drag physics Blueprint**의 `BP_` 항목을 뷰포트에 끌어 놓는다. 단위 배율로 배치하고 플레이 또는 시뮬레이션으로 확인한다. 원격 카드와 정적 메시 핸들은 정적 액터를 만든다. `SM_`만 배치하면 블루프린트에 설정한 질량 보정 등이 빠진다.
4. 레벨을 저장하고 `Content/SimReady/<버전 키>/GameReady/`의 UAsset 7개 및 `Attribution.json`을 같이 보관한다. 블루프린트, 메시, 물리 재질, PBR 재질, BaseColor·Normal·ORM 텍스처다. 다른 프로젝트에 이관하면 패키지 경로를 유지한다. JSON은 제품 크레딧으로 자동 복사되지 않는다.

설치 ZIP의 파일 15개를 세 에디터 테스트 프로젝트와 바이트 단위로 비교했다. 한국어 테이프와 영어 상자 모두 실제 탭의 생성 버튼과 네이티브 `FAssetDragDropOp`을 사용했다. 이번 0.1.4의 입력은 창 없는 에디터의 Slate 자동 입력이다. [0.1.3에서 마우스로 직접 확인한 범위](Validation.ko.md)와 구분한다. 배치 전, 드롭, 실행 취소, 다시 실행, 마지막 취소 순으로 액터 수는 `0 → 1 → 0 → 1 → 0`이었다.

## 출처와 실측값

자료는 [NVIDIA SimReady 고정 커밋](https://huggingface.co/datasets/nvidia/simready-assets/tree/653d91e182011f357cf1644013cc94ddf194d349)의 `box_cardboard_a01`과 `tape_clear_a01`이다. 라이선스는 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)이며 개별 저작자는 미제공이다. 화면에는 USD를 UE 메시와 재질로 바꾸고 근사 충돌과 조명을 적용한 결과가 나온다. [원본 단위와 물리 속성](Evidence/v014-source.json)에 각 pin과 BOM 해시를 수록했다.

| 항목 | 상자 | 테이프 |
| --- | ---: | ---: |
| USD 외곽 크기 XYZ, cm | 69.9435 × 52.1152 × 50.9927 | 9.9872 × 9.9872 × 5.0241 |
| 질량 속성의 위치 | 단일 콜라이더 | 상위 강체 |
| 게임에서 읽은 질량, kg | 0.999966323 | 0.024322700 |
| 로컬 무게중심 XYZ, cm | −0.127253, 0.130298, 27.527601 | −0.002868, 0.007374, 2.512132 |
| 대각 관성 XYZ, kg·cm² | 619.760803, 707.678223, 603.648010 | 0.258186, 0.258184, 0.424673 |
| 정지 / 동적 마찰 | 0.700 / 0.700 | 0.700 / 0.700 |
| 반발계수 / 물리 재질 밀도, g/cm³ | 0.400 / 0.689 | 0.400 / 0.689 |
| 단순 충돌 | 상자 1개 | 볼록체 24개 |
| 수직 레이 판정 | 중앙·가장자리 적중 | 중앙 통과·가장자리 적중 |
| 재질 슬롯 / 각 슬롯 텍스처 수 | 1 / 3 | 2 / 3 |

- [OpenUSD MassAPI](https://openusd.org/release/api/class_usd_physics_mass_a_p_i.html)에 따라 상위의 명시적 질량을 우선하고, 없을 때 단일 콜라이더의 값을 사용했다. 두 샘플은 Z-up이고 원본 길이 단위가 1m, 질량 단위가 1kg이다. UE 좌표로 바꿀 때 Y 부호를 반전하고 위치에는 100, 관성에는 10,000을 곱했다. 재질 밀도로 명시 질량을 다시 덮어쓰지 않는다.
- [UE의 단순 충돌과 복잡 충돌](https://dev.epicgames.com/documentation/unreal-engine/simple-versus-complex-collision-in-unreal-engine) 제약에 맞춰 `GameReady`에는 독립 단순 충돌을 생성했다. 원본 `sdf`의 정밀 거리장은 복제하지 않는다. 링 안쪽 반경은 3.70607cm로 측정했고 구멍을 남겼다. 물리 재질은 콜라이더의 `physics` 바인딩을 따랐다. 테이프의 두 렌더링 슬롯에 각각 별도 물리 재질을 적용하지 않았다.
- `FPreviewScene`에서 Chaos가 계산한 질량 특성을 측정해 `COMNudge`와 `InertiaTensorScale`을 보정했다. 질량 상대 오차 0.1%, 무게중심 축별 0.002cm, 관성 축별 1%를 허용했다. 생성 시와 쿠킹한 게임에서 모두 검사했다. 원본에서 읽은 값과 별개로 테스트가 알고 있는 두 모델의 수치와 BOM도 대조했다.
- 두 액터에 중력, 시뮬레이션, CCD와 충돌 쿼리를 적용했다. 링의 접촉이 많아 기본 설정으로 시험했을 때 60Hz에서 수평으로 약 59cm 이동했다. 위치 16회·속도 8회 설정에서도 서브스텝을 끈 30Hz에서 약 2.06cm 이동했다. 링에만 위치 16회·속도 12회·투영 1회를 적용했다. 상자와 프로젝트 기본 물리 설정은 유지했다. [수정 전후 주요 로그](Evidence/v014-cook.txt)에 측정 프레임을 남겼다.

## Shipping 게임에서의 동작

`RunUAT BuildCookRun`으로 Win64 게임을 쿠킹하고 Pak·IoStore 스테이징과 아카이브를 마쳤다. 저장한 `SRProbeMap`을 별도 프로세스의 패키지 게임으로 불러왔다. 아래 주파수는 시뮬레이션 고정 시간 간격이며 GPU 성능 측정값으로 해석할 수 없다. 서브스텝을 켠 시험 프로젝트만 최대 간격 1/120초, 최대 8회를 사용했다.

| 고정 시간 간격 | 서브스텝 끔, 테이프 수평 이동 | 서브스텝 켬, 테이프 수평 이동 |
| --- | ---: | ---: |
| D3D11 30Hz | 0.097mm | 0.277mm |
| D3D11 60Hz | 0.096mm | 1.837mm |
| D3D11 120Hz | 0.339mm | 2.016mm |
| D3D12 60Hz | 0.096mm | 1.837mm |

- **낙하** — 바닥 높이 0cm, 시작 피벗 90cm다. 상자의 최대 수평 이동은 0.00234mm였다. 두 모델의 자유낙하 가속도는 −978.20~−978.35cm/s², 반발 후 피벗 최고 높이는 8.87~10.70cm였다. 충돌 전후 속도 표본의 비율은 0.344~0.379였다. 재질 속성 0.400과 차이가 있다. 접촉 상대, 감쇠, 충돌 시점과 표본 간격이 반영된 관찰값이다. 5.4초 시점에 모두 수직 방향을 유지하고 정지했다.
- **미끄러짐** — 정지 후 X 속도를 100cm/s 더했다. 서브스텝을 끈 경우 상자 6.584cm, 테이프 7.035cm 이동 후 멈췄다. 감속은 각각 0.6980g와 0.7008g였다. 켠 경우 각각 7.003cm와 7.419cm, 감속은 둘 다 약 0.7005g였다. 정지 마찰은 속성값을 확인했으며 미끄러지기 시작하는 임계각을 별도로 측정하지 않았다.
- **충격** — 공중에서 X 방향 0.2kg·cm/s와 Z축 1kg·cm²/s의 충격량을 주었다. 서브스텝을 끄고 첫 낙하 프레임에서 읽은 X 속도는 상자 0.199973cm/s, 테이프 8.221401cm/s였다. Z 각속도는 각각 0.001657rad/s와 2.354751rad/s였다. 원시값에서 `J/m`, `L/I`와의 상대 차이는 0.02% 이내였다.
- **독립성** — 물리 프로젝트의 [패키지 참조](Evidence/v014-dependencies.json)에는 같은 `GameReady` 폴더와 엔진·스크립트 참조만 있었다. 런타임 플러그인 빌드 목록에는 `ACLPlugin`만 남았다. `SimReadyBrowser`, 테스트 플러그인, USD 모듈, Python, UnrealEd는 게임에 로드되지 않았다. Shipping은 엔진 로그가 제한되므로 별도 테스트 모듈이 `metrics.txt`에 시뮬레이션과 렌더링 값을 썼다. 엔진 로그의 오류가 0이라는 주장과 구분한다.

| 시험 | 결과와 원자료 |
| --- | --- |
| 물리, 서브스텝 끔 | [6회 통과](Evidence/v014-runtime.json) |
| 물리, 서브스텝 켬 | [6회 통과](Evidence/v014-substeps.json) |
| 물리, Advisor 없이 상자를 새로 다운로드 | [6회 통과](Evidence/v014-independent.json), 같은 설정의 위 6회와 두 모델의 측정값 일치 |
| 정적 임포트, D3D11·12 | [2회 통과](Evidence/v014-static.json), 낙하 없이 기존 위치 유지 |
| Development 빌드와 쿠킹 | [캐시 재사용](Evidence/v014-development.json) 및 [독립 임포트](Evidence/v014-independent-dev.json) 통과, 수정 후 게임 실행 생략 |

물리 전용 맵은 215개, 정적 임포트 맵은 429개 패키지를 쿠킹했다. 각 쿠커 요약은 오류 0건, 경고 0건이었다. 파일 수는 이 격리 프로젝트와 해당 설정에만 해당한다. [Epic의 쿠킹·패키징 절차](https://dev.epicgames.com/documentation/en-us/unreal-engine/build-operations-cooking-packaging-deploying-and-running-projects-in-unreal-engine)를 참조했다.

## Windows 보안 팝업

사용자가 확인한 Development `SRProbe.exe`의 동일 실행 경로에 방화벽 이벤트 8건이 남았고 게임 로그에는 `Control listening on port 1985`가 있었다. 정적 비교 경로도 같은 양상이었다. 이벤트 건수와 팝업 횟수는 별개다. UE 5.9 설치본의 `TraceLog/Private/Trace/Control.cpp`와 Windows 소켓 구현에서 Trace TCP 제어 수신 동작을 확인했다. `-NoTraceServer`만으로 게임 프로세스의 해당 수신을 막을 수 없었다. TCP·UDP Messaging이 팝업의 유일한 원인인지는 판단할 수 없다.

- 자동 실행은 **Shipping만 허용**한다. Trace 또는 Trace TCP 제어가 켜진 Shipping 대상은 컴파일 시 차단한다. `-DevelopmentCookOnly`는 빌드와 쿠킹까지만 수행한다. 이전 테스트의 Development 실행 파일을 수동 실행하지 않는다.
- 일회용 프로젝트는 기본 플러그인을 끄고 필요한 항목만 명시한다. TcpMessaging과 UdpMessaging은 플러그인과 전송 설정 양쪽에서 껐다. 다른 엔진 플러그인 경유로 활성화되지 않도록 빌드 결과와 실제 로드 상태도 확인한다. 제품 플러그인과 다른 프로젝트에는 이 설정을 적용하지 않는다.
- [테스트 실행기](../Tests/watch_probe.py)는 실행 대상과 빌드 구성을 검사한 뒤 시작한 프로세스의 IPv4·IPv6 TCP 리스너 및 UDP 엔드포인트를 약 20ms 간격으로 확인한다. Microsoft [GetExtendedTcpTable](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getextendedtcptable)과 [GetExtendedUdpTable](https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getextendedudptable)을 사용한다. 비루프백 바인딩을 발견하면 후속 케이스를 실행하지 않는다.
- [결과](Evidence/v014-network.json)는 수정 후 **20회 실행, 표본 4,983건, TCP 수신 0개, UDP 엔드포인트 0개, 해당 경로의 방화벽 이벤트 0건**이다. 그중 연속 6회 실행 전후에 창 목록을 119회 확인해 Windows 보안 창을 관측하지 못했다. 다른 14회는 소켓과 이벤트 기록으로 확인했다. 표본 사이의 짧은 동작이나 다른 OS·엔진 빌드의 동작까지 보장하지 않는다.
- Windows 방화벽 설정과 네트워크 허용 규칙을 변경하지 않았다. 고정 경로를 재사용하면 이전 실행 파일이나 경로별 규칙에 영향을 받을 수 있다. 새 `%TEMP%\SRPlay…` 경로마다 동일 검사가 통과하도록 격리를 유지했다.

## 정적 에셋 호환성과 제한

- 기존 0.1.3 정적 에셋으로 빌드한 게임에서 `UsdAssetUserData`, `UsdMeshAssetUserData`, `UsdMaterialAssetUserData` 클래스를 찾지 못한 오류가 10건이었다. 첫 수정에서 재질 관련 2건이 남았다. 0.1.4는 새 임포트의 최초 저장 전 USD 전용 사용자 데이터를 클래스 기준으로 찾아 두 샘플에서 각각 6개씩 제거한다. 네트워크 대책 전 마지막 Development 정적 게임의 D3D11·12 로그에서는 해당 오류가 사라졌다.
- 기존 파일에는 이 처리가 소급되지 않는다. 0.1.3의 사본으로 물리 에셋을 두 번 요청해 모델별 원본 7개 파일의 해시가 유지되고 새 UAsset 7개가 중복 생성되지 않음을 확인했다. 물리 액터를 사용해도 같은 맵에 옛 정적 에셋이 남아 있으면 관련 오류가 계속될 수 있다.
- 정적 임포트는 부모 재질 `/USDCore/Materials`가 필요하다. 별도 에디터 프로젝트에서 USD Core만 남긴 재로드도 통과했다. `GameReady`의 불투명 PBR 변환은 BaseColor·Normal과 ORM의 G·B 채널로 Roughness와 Metallic을 연결한다. 원본 MDL의 투명도와 임의 셰이더 동작은 보장하지 않는다.
- 지원 범위는 변환이 없는 Z-up 단일 강체와 단일 메시 콜라이더, 축에 정렬된 명시적 질량 특성, 명시적 물리 재질 바인딩이 있는 닫힌 상자 또는 Z축 링에 한정한다. 관절, 애니메이션, 복수 물리 재질, 다른 관성축, 임의 형상은 지원하지 않는다. 실패해 남은 폴더와 기존 파일을 자동 삭제하거나 덮어쓰지 않는다. 고밀도 적층, 비균일 배율, 다른 물리 엔진과의 동등성, 다른 플랫폼은 미검증이다.
- [에디터 원자료](Evidence/v014-editor.txt)에서 한국어 실행 두 번 모두 브라우저 시험 시작 전에 `LogAutomationTest: Error: Condition failed`가 14건씩 있었다. SimReady와 시험 플러그인을 뺀 대조 프로젝트에서도 한국어 14건, 영어 0건이었다. 당시에는 원인을 확정하지 못했고, [후속 조사](EngineInstall.ko.md#자동-검증-언어)에서 UE Core의 문자열 비교 차이를 확인했다. 각 실행은 종료 코드 0이며 이후 배치·저장 검사에 실패하지 않았다.

## 다시 검증하기

[소스](../README.md) 루트에서 `Build.cmd`로 먼저 설치 ZIP을 만든 뒤 PowerShell을 사용한다. 이 과정은 UE 5.9, C++ 빌드 도구 및 Windows SDK가 필요하다. 두 종의 작은 공개 모델만 새 캐시에서 받는다. 아래 명령은 새 프로젝트마다 빌드와 패키징 공간을 사용한다.

```powershell
$engine = 'C:\Program Files\Epic Games\UE_5.9\Engine'
$python = "$engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe"
& $python -I -B -X utf8 -m unittest discover -s Tests -v
$shared = Test-Path "$engine\Plugins\Marketplace\SimReadyBrowser\SimReadyBrowser.uplugin"
& .\Tests\RunEditorCheck.ps1 -UseEnginePlugin:$shared -WithoutFabAndMcp -GamePhysics -RemoteDrag
& .\Tests\RunEditorCheck.ps1 -UseEnginePlugin:$shared -WithoutFabAndMcp -GamePhysics -BoxSample
```

공용 설치가 있으면 해당 설치에 사용한 로컬 ZIP이 필요하다. 기존 파일과 내용이 다르면 검사를 중단한다. 두 명령의 `Lab` 출력에서 마지막 폴더 이름만 아래 배열에 차례로 넣는다. 예시의 `xxxxxxxx`와 `yyyyyyyy`는 각각 출력된 8자리 값으로 바꾼다.

```powershell
$labs = @('SR59UIxxxxxxxx', 'SR59UIyyyyyyyy')
$zip = '.\dist\SimReadyBrowser-0.1.4-UE5.9-Win64.zip'
& .\Tests\VerifySaved.ps1 -Lab $labs -UsdCoreOnly
& .\Tests\RunCookCheck.ps1 -Lab $labs -D3D12
& .\Tests\RunCookCheck.ps1 -Lab $labs -NoSubsteps -D3D12
& .\Tests\RunCookCheck.ps1 -Lab $labs -Static -InstallZip $zip -D3D12
& .\Tests\RunCookCheck.ps1 -Lab $labs -DevelopmentCookOnly
```

각 `Cook lab`의 `Reports`에 `Map.json`, `Results.json`, 빌드·쿠킹 로그와 실행별 `metrics.txt`, `network.json`을 쓴다. 낙하와 정적 시험은 게임 스크린샷도 남긴다. 명령행 스크립트는 Windows 이벤트 로그나 사용자의 열린 창을 읽지 않는다. 앞의 이벤트·창 검사는 이번 검증에서만 별도 수행했다.

원격 테이프 시험은 드롭 취소와 재시도를 포함한다. 두 모델을 독립적으로 임포트할 때 각각 원본 19개를 받고 중복 5개를 로컬에서 복사했다. [분리된 Advisor 캐시 시험](CacheContract.ko.md)에서는 상자 원본 24개를 복사했고 모델 재전송은 0건이었다. 원래 캐시의 파일 44개는 SHA-256과 수정 시각이 유지됐다. 메타데이터 확인은 온라인으로 한다. 테스트는 고정한 두 버전과 BOM을 기준으로 하므로 공개 카탈로그의 버전이 바뀌면 먼저 새 원본과 예상값을 검토한다.
