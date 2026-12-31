# SimReady 로컬 캐시 상호 운용 v1

2026-12-31 기준으로 이웃 프로젝트 SimReady Library Advisor의 공개 CLI 구현과 README에서 확인한 규약이다. 별도 프로세스를 호출하거나 상대 플러그인의 설치를 검사하지 않는다.

| 항목 | 브라우저의 처리 |
|---|---|
| 공용 루트 | 탭의 SSD cache → SIMREADY_CACHE → %LOCALAPPDATA%\SimReadyAdvisor 순서. 짧고 신뢰할 수 있는 로컬 SSD 절대경로 권장 |
| pin | `nvidia/simready-assets/<name>@<40자리 소문자 commit>`. 전체 pin을 비교하고 SHA-256 앞 24자를 로컬 폴더 키로 사용 |
| 공식 등록 | NVIDIA-Omniverse/simready-central의 submissions/nvidia/simready-assets와 namespaces/nvidia.categories.json. 현재 NVIDIA 데이터셋 한정 |
| Advisor 소유 | `assets/nvidia/simready-assets/<commit>/<name>/<relative_path>`만 읽음. catalog, meta, receipt는 쓰거나 신뢰하지 않음 |
| Browser 소유 | `unreal-v1/` 아래에만 기록. info/<key>는 package·BOM·라이선스·썸네일, usd/<key>는 상대 경로 원본과 receipt.json |
| 프로젝트 | `Content/SimReady/<정리한 이름>_<key>/Attribution.json`에 원본 출처, 게시자, 저작자 제공 여부, 라이선스 본문·URL, 변환 명세, BOM 해시, 파일별 크기·해시, OpenUSD 검사값, assets, meshes 보존 |

브라우저가 Advisor의 검증된 원본을 자신의 작업 트리로 복사하는 단방향 호환이다. 하드링크를 만들지 않는다. 다른 에디터 프로젝트도 같은 브라우저 캐시를 사용할 수 있다. 다른 도구가 동시에 원본을 바꾸면 복사 전후 해시가 다를 때 중단한다. writer.lock은 Browser 작업끼리만 직렬화한다. 다른 도구의 잠금을 해제하지 않는다. 브라우저는 부가 검증 보고서 CSV와 JSON을 생략하므로 Advisor의 payload_bytes와 다를 수 있다.

## 로컬 프로세스 계약

`IProvider` 구현은 Start, Running, Result, ResponsePath, Close를 제공한다. UE 내장 Python 3.13을 -I -B -X utf8로 실행한다. 프로젝트 Saved/SimReadyBrowser의 일회용 JSON 파일을 교환하고 종료 시 지운다. 검색어는 로컬에서만 비교한다.

- 공통 요청은 schema 1, action, cache를 포함한다. 0.1.5의 `index`는 query, category, refresh, favorites(pin 배열, 생략 가능)를 받아 indexed, total, items를 반환한다. 이때 items에는 pin과 name만 들어가며 개별 패키지나 미리보기를 요청하지 않는다.
- `previews`는 공식 인덱스에 존재하는 중복 없는 pins 1~16개와 선택적 license_filter를 받는다. items는 완료 순서대로 누적되며 최종 응답만 `complete=true`다. UI는 pin으로 결과를 연결해 순서를 유지한다. 각 항목은 pin, key, name, commit, source, category, license, allowed와 가능한 경우 preview, publisher, author, size, package_id, bom_sha256, cached를 제공한다. 개별 오류는 미확인으로 차단한다.
- 기존 schema 1 `search`도 유지한다. index와 같은 검색 조건과 page(0부터)를 받아 indexed, total, more, items를 제공한다. 연속 스크롤 UI는 index와 previews를 사용한다.
- usage는 `unreal-v1`에서 파일 수와 크기를 계산하고 folder, count, bytes를 반환한다. 심볼릭 링크, 정션과 루트의 writer.lock을 제외한다. Advisor 경로와 프로젝트 콘텐츠는 집계하지 않는다.
- fetch는 pin 하나만 받는다. progress 응답 이후 최종 usd, receipt, pin, reused, copies, fetched, bytes를 반환한다. bytes는 성공한 원본 전송 크기 합계이며 HTTP 오버헤드와 재시도는 포함하지 않는다. error 응답은 임포트하지 않는다.
- 패키지, BOM, 루트는 1.0만 지원한다. 프로토콜 major가 달라지면 실패 처리한다. 향후 새 캐시는 unreal-v2와 같이 별도 디렉터리를 쓴다. 임의 파일이나 새 형식의 영수증을 자동 승격하지 않는다.
- 전체 URL을 입력으로 받지 않는다. 고정 호스트와 등록 형식, 버전, 파일 경로, 크기와 SHA-256을 대조한다. 라이선스 본문과 루트 목록은 같은 commit의 HTTPS 파일로 받으며 별도 서명은 없다. 로컬 관리자 변조나 외부 USD 파서 취약점까지 방어하는 샌드박스는 제공하지 않는다.

## 재현

UE 5.9 Python으로 `Tests/check_shared.py "<브라우저 receipt.json>"`을 실행하면 새 임시 디렉터리에 Advisor 형식의 원본을 만들고 네트워크에서 공식 메타데이터만 재확인한다. 읽기 전후 해시와 수정 시각, 브라우저 쪽 손상 복구를 검사한다. 실제 도구 간 검증은 새 루트를 지정한 Advisor fetch가 성공한 pin을 같은 SSD cache에 지정하고 브라우저 fetch 응답의 fetched=0 및 원본 불변을 대조한다. 기존 사용자 캐시에 실험 파일을 만들지 않는다.

## 실제 상호 운용 검사

Advisor 0.2.0이 빈 임시 캐시에 내려받은 `box_cardboard_a01`을 별도 Browser 프로젝트에서 검증했다. [Advisor 결과](Evidence/v013-advisor.json)에서 고유 파일 19개, 로컬 복사 5개, 본문 9,123,421 B를 확인했다. [브라우저 로그](Evidence/v013-box.txt)에는 원본 전송 0개와 로컬 복사 24개가 남았다. 등록·패키지 정보와 라이선스는 온라인으로 확인했다. 전후 `assets`, `catalog`, `meta`의 파일 44개는 SHA-256과 수정 시각이 일치했다. 같은 모델의 브라우저 전용 사본은 별도 공간을 쓴다.

`tape_clear_a01`은 해당 버전의 Advisor에서 부가 검증 CSV를 지원하지 않아 fetch가 중단됐다. Browser는 해당 문서를 제외하고 가져왔다. [별도 캐시 복구 검사](Evidence/v013-shared.txt)에서도 Advisor 형식 원본은 그대로 두고 브라우저 사본 1개만 복구했으며 23개는 재사용했다. 두 공급자의 모든 패키지에 대해 호환을 보장하지 않는다.

아래 예시는 별도로 받은 Advisor의 CLI를 사용하는 선택 검사다. 저장소 루트에서 `$advisor`를 실제 위치로 바꾸고 Browser 설치 ZIP을 먼저 빌드한다. Advisor를 설치한 적이 없어도 브라우저를 사용할 수 있다. 샘플 커밋 또는 레지스트리가 바뀌면 고정 버전을 사용할 수 있는지 먼저 확인한다.

```powershell
$advisor = 'D:\Tools\simready-library-advisor'
$cli = Join-Path $advisor 'plugins\simready-library-advisor\skills\simready-library-advisor\scripts\simready.py'
$cache = Join-Path $env:TEMP ('SRInterop' + [guid]::NewGuid().ToString('N'))
$pin = 'nvidia/simready-assets/box_cardboard_a01@653d91e182011f357cf1644013cc94ddf194d349'
python -B $cli --cache $cache fetch $pin --max-mib 20
if ($LASTEXITCODE -eq 0) { & .\Tests\RunEditorCheck.ps1 -AdvisorBoxCache $cache }
```
