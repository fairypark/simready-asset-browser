#pragma once

#include "Internationalization/PolyglotTextData.h"

namespace SimReady
{
// Editor language follows Unreal. The English source also serves as a stable
// lookup key. Never translate identifiers sent to the provider or written to disk.
inline FText UI(const FString& Source)
{
    static const TMap<FString,FText> Messages=[](){
        TMap<FString,FText> Result;
        const struct { const TCHAR* En; const TCHAR* Ko; } Rows[] = {
            {TEXT("SimReady source · {0}"),TEXT("SimReady 원본 · {0}")},
            {TEXT("Copy attribution"),TEXT("귀속 문구 복사")},
            {TEXT("Attribution copied."),TEXT("귀속 문구를 복사했습니다.")},
            {TEXT("Measure to refresh"),TEXT("용량을 다시 확인하세요")},
            {TEXT("Cache folder not found."),TEXT("캐시 폴더가 없습니다. 용량을 다시 확인하세요.")},
            {TEXT("Check project files"),TEXT("프로젝트 파일 확인")},
            {TEXT("1 match  ·  Page {0}  ·  {1} shown after filter  ·  {2} errors"),TEXT("검색 1건  ·  {0}페이지  ·  필터 적용 후 {1}건  ·  오류 {2}건")},
            {TEXT("Placement canceled. Drag again in the active level."),TEXT("배치를 취소했습니다. 활성 레벨로 다시 드래그하세요.")},
            {TEXT("Check the receipt and choose a single mesh."),TEXT("출처 기록을 확인하고 메시를 하나 선택하세요.")},
            {TEXT("Drop in the active perspective viewport."),TEXT("활성 원근 뷰포트에 놓으세요.")},
            {TEXT("Measuring…"),TEXT("용량 확인 중…")},
            {TEXT("Browser only · {0} MiB · {1} files"),TEXT("브라우저 전용 · {0} MiB · {1}개")},
            {TEXT("Imported and placed · Ctrl+Z to undo placement"),TEXT("임포트 및 배치 완료 · Ctrl+Z로 배치 취소")},
            {TEXT("Imported. Drag a mesh into an unlocked project level."),TEXT("임포트 완료. 잠금이 해제된 프로젝트 레벨에 메시를 드래그하세요.")},
            {TEXT("Drag to import and place"),TEXT("드래그로 임포트 및 배치")},
            {TEXT("Measure"),TEXT("용량 확인")},
            {TEXT("Open folder"),TEXT("폴더 열기")},
            {TEXT("SimReady Asset Browser"),TEXT("SimReady 에셋 브라우저")},
            {TEXT("SIMREADY     /     NVIDIA ASSETS"),TEXT("SIMREADY     /     NVIDIA 에셋")},
            {TEXT("In project"),TEXT("프로젝트에 있음")},
            {TEXT("On SSD"),TEXT("SSD에 저장됨")},
            {TEXT("Remote"),TEXT("온라인")},
            {TEXT("Preview unavailable"),TEXT("미리보기 없음")},
            {TEXT("Drag to viewport\n{0}"),TEXT("뷰포트로 드래그\n{0}")},
            {TEXT("Could not start UE Python. Check installation and Saved folder."),TEXT("UE Python을 시작할 수 없습니다. 설치 상태와 Saved 폴더를 확인하세요.")},
            {TEXT("Verifying package and downloading selected files..."),TEXT("패키지를 확인하고 선택한 파일을 받는 중…")},
            {TEXT("Loading catalog and page previews..."),TEXT("목록과 미리보기를 불러오는 중…")},
            {TEXT("Selection changed or PIE active. Retry in editor mode."),TEXT("선택이 바뀌었거나 플레이 중입니다. 에디터 모드에서 다시 시도하세요.")},
            {TEXT("Enable Python Editor Script Plugin, then retry."),TEXT("Python Editor Script Plugin을 활성화하고 다시 시도하세요.")},
            {TEXT("Checking USD layers and importing static assets..."),TEXT("USD 레이어 확인 및 정적 에셋 임포트 중…")},
            {TEXT("Imported  ·  {0} files fetched  ·  {1} reused  ·  {2} local copies"),TEXT("임포트 완료  ·  다운로드 {0}개  ·  재사용 {1}개  ·  로컬 복사 {2}개")},
            {TEXT("Import failed. Check Output Log and the destination folder before retrying."),TEXT("임포트 실패. 출력 로그와 대상 폴더를 확인한 뒤 다시 시도하세요.")},
            {TEXT("Provider stopped or incompatible. Retry."),TEXT("데이터 공급자가 중지되었거나 호환되지 않습니다. 다시 시도하세요.")},
            {TEXT("{0} matches  ·  Page {1}  ·  {2} shown after filter  ·  {3} errors"),TEXT("검색 {0}건  ·  {1}페이지  ·  필터 적용 후 {2}건  ·  오류 {3}건")},
            {TEXT("Activate a level viewport outside PIE."),TEXT("플레이를 종료하고 레벨 뷰포트를 활성화하세요.")},
            {TEXT("Check the mesh and active unlocked level."),TEXT("메시와 현재 레벨의 잠금 상태를 확인하세요.")},
            {TEXT("Place SimReady mesh"),TEXT("SimReady 메시 배치")},
            {TEXT("Placement failed."),TEXT("배치에 실패했습니다.")},
            {TEXT("Placed in front of camera  ·  Ctrl+Z to undo"),TEXT("카메라 앞에 배치했습니다  ·  Ctrl+Z로 실행 취소")},
            {TEXT("ASSET DETAILS"),TEXT("에셋 정보")},
            {TEXT("Favorite"),TEXT("즐겨찾기 추가")},
            {TEXT("Unfavorite"),TEXT("즐겨찾기 해제")},
            {TEXT("Source"),TEXT("원본")},
            {TEXT("Blocked: unverified / restricted license or over 64 MiB."),TEXT("가져오기 제한. 라이선스가 미확인 또는 제한 상태이거나 64 MiB를 초과합니다.")},
            {TEXT("Invalid attribution record. Check project files."),TEXT("출처 기록이 올바르지 않습니다. 프로젝트 파일을 확인하세요.")},
            {TEXT("Place in front of camera"),TEXT("카메라 앞에 배치")},
            {TEXT("Static placement. Check simple collision and mass before simulation."),TEXT("정적 배치입니다. 시뮬레이션 전에 단순 콜리전과 질량을 확인하세요.")},
            {TEXT("Show in Content Browser"),TEXT("콘텐츠 브라우저에서 보기")},
            {TEXT("Download & import USD"),TEXT("USD 다운로드 및 임포트")},
            {TEXT("Author   {0}"),TEXT("제작자   {0}")},
            {TEXT("Revision  {0}"),TEXT("버전  {0}")},
            {TEXT("Unspecified"),TEXT("미제공")},
            {TEXT("Unknown"),TEXT("미확인")},
            {TEXT("Static mesh  /  Preview Surface\nKeep source, license and change notice with your credits."),TEXT("스태틱 메시  /  Preview Surface\n크레딧에 출처, 라이선스, 변경 사항을 함께 표시하세요.")},
            {TEXT("All categories"),TEXT("전체 분류")},
            {TEXT("Category"),TEXT("분류")},
            {TEXT("License"),TEXT("라이선스")},
            {TEXT("Allowed"),TEXT("허용")},
            {TEXT("Restricted"),TEXT("제한")},
            {TEXT("Hospital"),TEXT("병원")},
            {TEXT("Industrial"),TEXT("산업")},
            {TEXT("Lighting"),TEXT("조명")},
            {TEXT("Residential"),TEXT("주거")},
            {TEXT("Misc"),TEXT("기타")},
            {TEXT("Unclassified"),TEXT("미분류")},
            {TEXT("All licenses"),TEXT("전체 라이선스")},
            {TEXT("Eligible"),TEXT("가져오기 가능")},
            {TEXT("Blocked"),TEXT("가져오기 제한")},
            {TEXT("Search NVIDIA assets..."),TEXT("NVIDIA 에셋 검색…")},
            {TEXT("Search"),TEXT("검색")},
            {TEXT("Refresh"),TEXT("새로고침")},
            {TEXT("Show all"),TEXT("전체 보기")},
            {TEXT("Favorites"),TEXT("즐겨찾기")},
            {TEXT("Previous"),TEXT("이전")},
            {TEXT("Next"),TEXT("다음")},
            {TEXT("SSD cache"),TEXT("SSD 캐시")},
            {TEXT("SIMREADY_CACHE or %LOCALAPPDATA%/SimReadyAdvisor"),TEXT("SIMREADY_CACHE 또는 %LOCALAPPDATA%/SimReadyAdvisor")},
            {TEXT("Cancel"),TEXT("취소")},
            {TEXT("Canceled. Verified files retained for retry."),TEXT("취소했습니다. 검증된 파일은 다시 사용할 수 있습니다.")},
            {TEXT("Results"),TEXT("목록")},
            {TEXT("Invalid path length"),TEXT("파일 경로 길이가 올바르지 않습니다.")},
            {TEXT("Unsafe package path"),TEXT("안전하지 않은 패키지 경로입니다.")},
            {TEXT("Cache links not supported"),TEXT("캐시 경로에 링크를 사용할 수 없습니다.")},
            {TEXT("Choose a shorter local SSD cache path"),TEXT("더 짧은 로컬 SSD 캐시 경로를 선택하세요.")},
            {TEXT("Unexpected redirect"),TEXT("허용되지 않은 리디렉션입니다.")},
            {TEXT("Invalid origin"),TEXT("허용되지 않은 원본 주소입니다.")},
            {TEXT("Unsafe partial download"),TEXT("이어받을 파일이 안전하지 않습니다.")},
            {TEXT("Invalid range"),TEXT("이어받기 범위가 올바르지 않습니다.")},
            {TEXT("Response exceeds size limit"),TEXT("응답 크기가 제한을 초과합니다.")},
            {TEXT("Unsupported BOM"),TEXT("지원하지 않는 파일 명세입니다.")},
            {TEXT("Invalid BOM entry"),TEXT("파일 명세 항목이 올바르지 않습니다.")},
            {TEXT("Unsupported package file"),TEXT("지원하지 않는 패키지 파일입니다.")},
            {TEXT("Index format changed"),TEXT("인덱스 형식이 변경되었습니다.")},
            {TEXT("Unsupported package version"),TEXT("지원하지 않는 패키지 버전입니다.")},
            {TEXT("Invalid author metadata"),TEXT("저작자 정보 형식이 올바르지 않습니다.")},
            {TEXT("BOM digest mismatch"),TEXT("파일 명세의 해시가 다릅니다.")},
            {TEXT("License excluded or package exceeds 64 MiB"),TEXT("허용되지 않은 라이선스이거나 64 MiB를 초과합니다.")},
            {TEXT("Expected one root USD"),TEXT("루트 USD 파일이 하나여야 합니다.")},
            {TEXT("Invalid root USD"),TEXT("루트 USD 파일이 올바르지 않습니다.")},
            {TEXT("License text not recognized"),TEXT("라이선스 원문을 확인할 수 없습니다.")},
            {TEXT("Insufficient free space"),TEXT("디스크 공간이 부족합니다.")},
            {TEXT("Cache changed during copy"),TEXT("복사 중 캐시 내용이 변경되었습니다.")},
            {TEXT("Final check failed"),TEXT("최종 검증에 실패했습니다.")},
            {TEXT("Incompatible provider version"),TEXT("호환되지 않는 데이터 공급자 버전입니다.")},
            {TEXT("Choose an absolute local cache"),TEXT("로컬 캐시의 절대 경로를 지정하세요.")},
            {TEXT("Cache must be outside projects"),TEXT("캐시 경로는 프로젝트 외부여야 합니다.")},
            {TEXT("No longer listed. Refresh search."),TEXT("목록에서 사라진 항목입니다. 새로고침하세요.")},
            {TEXT("Unsupported request"),TEXT("지원하지 않는 요청입니다.")},
            {TEXT("Network, disk or SHA-256 error. Retry to resume."),TEXT("네트워크, 디스크 또는 SHA-256 오류입니다. 다시 시도하면 이어받습니다.")},
            {TEXT("Another browser is using this cache. Retry later."),TEXT("다른 브라우저가 캐시를 사용 중입니다. 잠시 후 다시 시도하세요.")},
            {TEXT("Metadata unavailable"),TEXT("메타데이터를 불러올 수 없습니다.")},
            {TEXT("Public server HTTP {0}"),TEXT("공개 서버 HTTP 오류 {0}")},
            {TEXT("Provider error: {0}"),TEXT("데이터 공급자 오류 {0}")},
        };
        for (const auto& Row:Rows)
        {
            FPolyglotTextData Entry(ELocalizedTextSourceCategory::Editor,TEXT("SimReadyBrowser"),
                Row.En,Row.En,TEXT("en"));
            Entry.AddLocalizedString(TEXT("ko"),Row.Ko);
            Result.Add(Row.En,Entry.GetText());
        }
        return Result;
    }();
    if (const FText* Value=Messages.Find(Source)) return *Value;
    for (const FString& Prefix : {FString(TEXT("Public server HTTP ")),FString(TEXT("Provider error: "))})
        if (Source.StartsWith(Prefix))
            return FText::Format(Messages.FindChecked(Prefix+TEXT("{0}")),FText::AsCultureInvariant(Source.Mid(Prefix.Len())));
    return FText::AsCultureInvariant(Source);
}
}
