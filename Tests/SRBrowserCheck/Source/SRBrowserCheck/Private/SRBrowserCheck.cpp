#include "CoreMinimal.h"
#include "Editor.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/Culture.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Notifications/NotificationManager.h"
#include "Framework/Docking/TabManager.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Views/STableViewBase.h"
#include "Widgets/Images/SImage.h"
#include "Engine/Texture2D.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/SWindow.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Containers/Ticker.h"
#include "EngineUtils.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "LevelEditorViewport.h"
#include "SEditorViewport.h"
#include "LevelEditor.h"
#include "Framework/Docking/LayoutExtender.h"
#include "DragAndDrop/AssetDragDropOp.h"
#include "Interfaces/IPluginManager.h"
#include "ToolMenus.h"

// External test module. Imports and map actions only run in disposable projects.
class FSRCheck : public IModuleInterface
{
    TSharedPtr<SDockTab> Tab;
    int32 Step=0;
    double Start=0, Ready=0;
    FTSTicker::FDelegateHandle Handle;
    TSharedPtr<SSearchBox> Search;
    TMap<FString,TSharedPtr<SButton>> Buttons;
    FString Text;
    bool bRemote=false, bSawRemote=false, bCaptured=false, bWatchDrag=false, bDropped=false, bKorean=false;
    bool bBox=false, bGamePhysics=false, bPrepared=false;

    FString Local(const FString& Key) const
    {
        static const TMap<FString,FString> Terms={
            {TEXT("Drag to viewport"),TEXT("뷰포트로 드래그")},{TEXT("Search"),TEXT("검색")},
            {TEXT("Pause"),TEXT("일시정지")},{TEXT("Resume"),TEXT("계속")},
            {TEXT("Settings"),TEXT("설정")},{TEXT("Open folder"),TEXT("폴더 열기")},
            {TEXT("Measure"),TEXT("용량 확인")},{TEXT("SSD cache"),TEXT("SSD 캐시")},
            {TEXT("Eligible"),TEXT("가져오기 가능")},{TEXT("Allowed"),TEXT("허용")},
            {TEXT("Load all previews"),TEXT("전체 미리 읽기")},{TEXT("Nearby only"),TEXT("주변만 읽기")},
            {TEXT("Preview scan complete"),TEXT("미리보기 확인 완료")},
            {TEXT("Loading visible previews"),TEXT("화면에 보이는 미리보기")},
            {TEXT("No matches."),TEXT("검색 결과가 없습니다.")},
            {TEXT("Results"),TEXT("목록")},{TEXT("Source"),TEXT("원본")},
            {TEXT("Loading upcoming previews"),TEXT("다음 미리보기를 준비")},
            {TEXT("Loading…"),TEXT("로딩 중…")},
            {TEXT("Drag to import and place"),TEXT("드래그로 임포트 및 배치")},
            {TEXT("Build game physics assets"),TEXT("게임용 물리 에셋 생성")},
            {TEXT("Drag physics Blueprint"),TEXT("물리 블루프린트 드래그")},
            {TEXT("Favorite"),TEXT("즐겨찾기 추가")},{TEXT("Favorites"),TEXT("즐겨찾기")},
            {TEXT("Download & import USD"),TEXT("USD 다운로드 및 임포트")},
            {TEXT("Place in front of camera"),TEXT("카메라 앞에 배치")},
            {TEXT("Loading catalog"),TEXT("목록을 불러오는")},{TEXT("Verifying package"),TEXT("패키지를 확인")},
            {TEXT("matches"),TEXT("검색 ")},{TEXT("1 matches"),TEXT("검색 1건")}
        };
        if (!bKorean && Key==TEXT("1 matches")) return TEXT("1 match");
        if (bKorean) if (const FString* Out=Terms.Find(Key)) return *Out;
        return Key;
    }

    void Dropped(const TArray<UObject*>& Objects,const TArray<AActor*>& Actors)
    {
        if (Step!=2 || Objects.Num()!=1 || Actors.Num()!=1 || !Objects[0] || !Actors[0]) return;
        const FString Path=Objects[0]->GetPathName();
        if (!Path.StartsWith(bBox ? TEXT("/Game/SimReady/box_cardboard_a01_") : TEXT("/Game/SimReady/tape_clear_a01_"))
            || (!Dragged.IsEmpty() && Path!=Dragged)) return;
        if (bSlateDrag && Dragged.IsEmpty() && !bSawRemote) return;
        Dragged=Path;
        bDropped=true;
        bDragging=true;
        UE_LOG(LogTemp,Display,TEXT("SR_DRAG OnNewActorsDropped asset=%s actor=%s"),*Path,*Actors[0]->GetName());
    }
    bool bSlateDrag=false, bTried=false, bCheckCancel=false, bCanceled=false;
    bool bRevealRequested=false;
    TSharedPtr<SWidget> DragHandle;
    FVector2D DropPoint=FVector2D::ZeroVector;
    FString Dragged;
    bool bDragging=false;
    double Released=0;
    bool bReimportPrompt=false;
    int32 NotificationSamples=0;
    double NextSample=0;

    static bool IsReimportQuestion(const TSharedRef<SWidget>& W)
    {
        if (!W->GetVisibility().IsVisible()) return false;
        if (W->GetType()=="STextBlock")
        {
            const FText Value=StaticCastSharedRef<STextBlock>(W)->GetText();
            const auto NS=FTextInspector::GetNamespace(Value);
            const auto Key=FTextInspector::GetKey(Value);
            if (NS.IsSet() && *NS==TEXT("AutoReimportManager") && Key.IsSet() &&
                Key->StartsWith(TEXT("UserConfirmation"))) return true;
            if (Value.ToString().Contains(TEXT("source content file"))) return true;
        }
        auto* Kids=W->GetChildren();
        for (int32 I=0; I<Kids->Num(); ++I)
            if (IsReimportQuestion(Kids->GetChildAt(I))) return true;
        return false;
    }

    void ObserveNotifications(double Now)
    {
        if (!bRemote || !bDropped || bReimportPrompt || Now<NextSample) return;
        NextSample=Now+0.25;
        TArray<TSharedRef<SWindow>> Windows;
        FSlateNotificationManager::Get().GetWindows(Windows);
        ++NotificationSamples;
        for (auto& Window:Windows)
        {
            if (IsReimportQuestion(Window))
            {
                bReimportPrompt=true;
                UE_LOG(LogTemp,Warning,TEXT("SR_DRAG unexpected source import prompt"));
                return;
            }
        }
    }

    void Visit(TSharedRef<SWidget> Widget,TSharedPtr<SButton> Button=nullptr)
    {
        FName Type=Widget->GetType();
        if (bIconsOnly && (Type=="SLayeredImage" || Type=="SImage"))
        {
            const FSlateBrush* Brush=StaticCastSharedRef<SImage>(Widget)->GetImage();
            if (IsIcon(Brush,20)) LevelIcon=Widget;
            if (Brush && Brush->GetResourceName().ToString().EndsWith(TEXT("/SimReadyBrowser/Resources/Icon128.png")))
                PluginIcon=Widget;
        }
        if (bScroll && Type=="SSlider") Zoom=StaticCastSharedRef<SSlider>(Widget);
        if (bLayout && Type=="SSplitter") Divider=StaticCastSharedRef<SSplitter>(Widget);
        if (bLayout && Type.ToString().StartsWith(TEXT("SComboBox"))) FilterMenus.Add(Widget);
        if (bScroll && Type.ToString().StartsWith(TEXT("SResultTiles"))) Tiles=StaticCastSharedRef<STableViewBase>(Widget);
        if (Type=="SDragMesh" && !bGamePhysics) DragHandle=Widget;
        if (Type=="SSearchBox") Search=StaticCastSharedRef<SSearchBox>(Widget);
        if (Type=="SButton") Button=StaticCastSharedRef<SButton>(Widget);
        if (Type=="STextBlock")
        {
            FString T=StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString();
            Text+=T+TEXT("\n");
            if (Button) Buttons.Add(T,Button);
            if (bRemote && T==Local(TEXT("Drag to import and place"))) DragHandle=Button;
            if (bGamePhysics && T.StartsWith(Local(TEXT("Drag physics Blueprint")))) DragHandle=Button;
        }
        auto* Children=Widget->GetChildren();
        for (int32 i=0;i<Children->Num();++i) Visit(Children->GetChildAt(i),Button);
    }

    void Snap(const TCHAR* File, bool Root=false)
    {
        TSharedRef<SWidget> Target=Tab->GetContent();
        if (Root) Target=FGlobalTabmanager::Get()->GetRootWindow().ToSharedRef();
        Capture(Target,File);
    }

    bool Capture(TSharedRef<SWidget> Target,const TCHAR* File,bool bExpectIcon=false)
    {
        TArray<FColor> Pixels;
        FIntVector Size;
        if (FSlateApplication::Get().TakeScreenshot(Target,Pixels,Size))
        {
            int32 Mint=0, Lime=0;
            for (auto& P:Pixels)
            {
                P.A=255;
                // Both facets must survive Slate rasterization and foreground tint.
                if (!bExpectIcon || P.G<115) continue;
                if (P.G>P.B+18 && P.B>P.R+30) ++Mint;
                if (P.G>P.R+28 && P.R>P.B+20) ++Lime;
            }
            TArray64<uint8> Bytes;
            FImageUtils::PNGCompressImageArray(Size.X,Size.Y,Pixels,Bytes);
            if (bExpectIcon)
                UE_LOG(LogTemp,Display,TEXT("SR_ICONS %s %dx%d mint=%d lime=%d"),File,Size.X,Size.Y,Mint,Lime);
            return FFileHelper::SaveArrayToFile(Bytes,*(FPaths::ProjectSavedDir()/File)) &&
                (!bExpectIcon || (Mint>=5 && Lime>=5));
        }
        return false;
    }

    int32 Count()
    {
        int32 N=0;
        for (TActorIterator<AStaticMeshActor> It(GEditor->GetEditorWorldContext().World()); It; ++It)
        {
            UStaticMesh* Mesh=It->GetStaticMeshComponent()->GetStaticMesh();
            if (Mesh && Mesh->GetPathName().StartsWith(TEXT("/Game/SimReady/")) &&
                !It->HasAnyFlags(RF_Transient) && !It->bIsEditorPreviewActor) ++N;
        }
        return N;
    }

    // Offscreen integration run only. Hit-test both ends and route through Slate,
    // leaving drag detection, payload construction and actor creation to the editor.
    void ExercisePointer(double Now)
    {
        auto& Slate=FSlateApplication::Get();
        auto View=GCurrentLevelEditingViewportClient->GetEditorViewportWidget();
        FWidgetPath Source,Target;
        if (!DragHandle || !View ||
            !Slate.GeneratePathToWidgetUnchecked(DragHandle.ToSharedRef(),Source) ||
            !Slate.GeneratePathToWidgetUnchecked(View.ToSharedRef(),Target)) return;
        const auto& H=Source.Widgets.Last().Geometry;
        const auto& V=Target.Widgets.Last().Geometry;
        FVector2D Pos=H.LocalToAbsolute(H.GetLocalSize()*0.5f);
        DropPoint=V.LocalToAbsolute(V.GetLocalSize()*0.5f);
        auto Hit=[&Slate](FVector2D P){
            return Slate.LocateWindowUnderMouse(P,Slate.GetInteractiveTopLevelWindows());
        };
        auto From=Hit(Pos);
        auto To=Hit(DropPoint);
        // Wrapped detail text can push a drag handle below the visible area of a narrow dock.
        // Scroll once, then recompute both paths and hit-test again after Slate has laid them out.
        if (!From.ContainsWidget(DragHandle.Get()) && !bRevealRequested)
        {
            auto Parent=DragHandle->GetParentWidget();
            while (Parent && Parent->GetType()!="SScrollBox") Parent=Parent->GetParentWidget();
            if (Parent)
            {
                StaticCastSharedPtr<SScrollBox>(Parent)->ScrollDescendantIntoView(
                    DragHandle,false,EDescendantScrollDestination::Center);
                bRevealRequested=true;
                Ready=Now+.25;
                UE_LOG(LogTemp,Display,TEXT("SR_DRAG scrolling to the drag handle"));
                return;
            }
        }
        if (!From.ContainsWidget(DragHandle.Get()) || !To.ContainsWidget(View.Get()))
        {
            UE_LOG(LogTemp,Warning,TEXT("SR_DRAG hit test failed %s -> %s"),*Pos.ToString(),*DropPoint.ToString());
            Ready=Now+2;
            return;
        }
        if (bRevealRequested)
        {
            Snap(bGamePhysics ? TEXT("physics-visible.png") : TEXT("drag-visible.png"),true);
            bRevealRequested=false;
        }
        bTried=true;
        TSet<FKey> Held{EKeys::LeftMouseButton};
        const uint32 Index=FSlateApplication::CursorPointerIndex;
        const FModifierKeysState Mods;
        const auto Down=Slate.RoutePointerDownEvent(From,FPointerEvent(Index,Pos,Pos,Held,EKeys::LeftMouseButton,0.f,Mods));
        UE_LOG(LogTemp,Display,TEXT("SR_DRAG Slate down %s %s handled=%d"),*DragHandle->GetTypeAsString(),*Pos.ToString(),Down.IsEventHandled());
        auto Move=[&](FVector2D Next){
            Slate.RoutePointerMoveEvent(Hit(Next),FPointerEvent(Index,Next,Pos,Held,EKeys::Invalid,0.f,Mods),false);
            Pos=Next;
            Watch(Now);
        };
        Move(Pos-FVector2D(24,0));
        Move(DropPoint+FVector2D(40,12));
        Move(DropPoint);
        Held.Reset();
        const auto Up=Slate.RoutePointerUpEvent(Hit(Pos),FPointerEvent(Index,Pos,Pos,Held,EKeys::LeftMouseButton,0.f,Mods));
        UE_LOG(LogTemp,Display,TEXT("SR_DRAG Slate up LevelViewport %s handled=%d"),*Pos.ToString(),Up.IsEventHandled());
    }

    // Observe Slate's active payload and verify the persistent result after release.
    bool Watch(double Now)
    {
        auto& Slate=FSlateApplication::Get();
        if (Step==2)
        {
            auto Op=Slate.GetDragDroppingContent();
            if (bRemote && Op && Op->GetTypeIdString()==TEXT("FRemoteDrag"))
            {
                if (!bSawRemote) UE_LOG(LogTemp,Display,TEXT("SR_DRAG FRemoteDrag"));
                bSawRemote=true;
                return true;
            }
            if (bRemote && bCanceled && !bTried)
            {
                if (Count()!=0 || FPaths::DirectoryExists(FPaths::ProjectContentDir()/TEXT("SimReady")))
                {
                    UE_LOG(LogTemp,Error,TEXT("SR_DRAG cancel left project content"));
                    FPlatformMisc::RequestExit(false);
                    return false;
                }
                UE_LOG(LogTemp,Display,TEXT("SR_DRAG cancel verified actor_count=0 imported=0"));
                Snap(TEXT("canceled.png"),true);
                ExercisePointer(Now);
                return true;
            }
            if (bRemote && !bDropped && !bCaptured && !Op)
            {
                Text.Empty();
                Visit(Tab->GetContent());
                if (Text.Contains(Local(TEXT("Verifying package"))) || Text.Contains(TEXT("SHA-256")))
                {
                    Snap(TEXT("drag-progress.png"),true);
                    bCaptured=true;
                    if (bCheckCancel && !bCanceled)
                    {
                        auto Cancel=Buttons.FindRef(bKorean ? TEXT("취소") : TEXT("Cancel"));
                        if (Cancel && Cancel->IsEnabled())
                        {
                            Cancel->SimulateClick();
                            bTried=false;
                            bCanceled=true;
                            bSawRemote=false;
                            Ready=Now+1.5;
                        }
                    }
                }
            }
            if (Op && Op->IsOfType<FAssetDragDropOp>())
            {
                const auto& Assets=StaticCastSharedPtr<FAssetDragDropOp>(Op)->GetAssets();
                if (!bDragging && Assets.Num()==1 &&
                    Assets[0].GetObjectPathString().StartsWith(TEXT("/Game/SimReady/")))
                {
                    Dragged=Assets[0].GetObjectPathString();
                    bDragging=true;
                    Released=0;
                    UE_LOG(LogTemp,Display,TEXT("SR_DRAG FAssetDragDropOp %s"),*Dragged);
                }
                return true;
            }
            if (bDragging)
            {
                bDragging=false;
                Released=Now;
                UE_LOG(LogTemp,Display,TEXT("SR_DRAG release pointer=%s"),bSlateDrag ? *DropPoint.ToString() : *Slate.GetCursorPos().ToString());
            }
            if (!bDropped || !Released || Now-Released<1 || Count()!=1) return true;
            UWorld* World=GEditor->GetEditorWorldContext().World();
            for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
            {
                UStaticMesh* Mesh=It->GetStaticMeshComponent()->GetStaticMesh();
                const bool bMatch=Mesh && (bGamePhysics?
                    (It->GetClass()->GetPathName()==Dragged+TEXT("_C") && Mesh->GetPathName().Contains(TEXT("/GameReady/SM_"))
                    && It->GetStaticMeshComponent()->BodyInstance.bSimulatePhysics &&
                    It->GetStaticMeshComponent()->Mobility==EComponentMobility::Movable):Mesh->GetPathName()==Dragged);
                if (bMatch && !It->HasAnyFlags(RF_Transient) &&
                    !It->bIsEditorPreviewActor && It->GetLevel()==World->GetCurrentLevel())
                {
                    if (bGamePhysics) UE_LOG(LogTemp,Display,TEXT("SR_PHYSICS blueprint=%s mesh=%s movable=1 simulate=1"),
                        *Dragged,*Mesh->GetPathName());
                    UE_LOG(LogTemp,Display,TEXT("SR_DRAG drop matched=1 persistent_actor_count=1 location=%s"),
                        *It->GetActorLocation().ToString());
                    Snap(TEXT("drag-after.png"),true);
                    Ready=Now+12;
                    Step=3;
                    return true;
                }
            }
            return true;
        }
        if (Step==3 && Count()==1 && GEditor->UndoTransaction())
        {
            ++Step;
        }
        else if (Step==4 && Count()==0)
        {
            UE_LOG(LogTemp,Display,TEXT("SR_DRAG undo=0"));
            Snap(TEXT("drag-undo.png"),true);
            if (GEditor->RedoTransaction()) ++Step;
        }
        else if (Step==5 && Count()==1)
        {
            UE_LOG(LogTemp,Display,TEXT("SR_DRAG redo=1"));
            Snap(TEXT("drag-redo.png"),true);
            if (GEditor->UndoTransaction()) ++Step;
        }
        else if (Step==6 && Count()==0)
        {
            if (bRemote)
            {
                UE_LOG(LogTemp,Display,TEXT("SR_DRAG notification_samples=%d import_prompt=%d"),NotificationSamples,bReimportPrompt);
            }
            if (!bRemote || (NotificationSamples>=5 && !bReimportPrompt))
            {
                UE_LOG(LogTemp,Display,TEXT("SR_DRAG PASS 0->1->0->1->0"));
            }
            else
            {
                UE_LOG(LogTemp,Error,TEXT("SR_DRAG notification check failed"));
            }
            Tab->RequestCloseTab();
            FPlatformMisc::RequestExit(false);
            return false;
        }
        Ready=Now+1.5;
        return true;
    }

    // Interactive, disposable editor only. The tester pastes into a Slate
    // control via Ctrl+V. Never poll the system clipboard or record a mismatch.
    bool bActions=false, bMenuSeen=false, bCacheSeen=false, bFinish=false;
    FString Expected;
    TSharedPtr<SMultiLineEditableTextBox> Paste;
    TSharedPtr<STextBlock> Verdict;
    int32 Passes=0;
    bool bArmed=true;

    static FString Normalize(FString Value)
    {
        return Value.Replace(TEXT("\r\n"),TEXT("\n")).Replace(TEXT("\r"),TEXT("\n"));
    }

    bool InstallVerifier()
    {
        auto View=GCurrentLevelEditingViewportClient->GetEditorViewportWidget();
        if (!View || !FFileHelper::LoadFileToString(Expected,*(FPaths::ProjectSavedDir()/TEXT("SRExpected.txt")))) return false;
        Expected=Normalize(Expected);
        if (!Expected.StartsWith(TEXT("tape_clear_a01")) || !Expected.Contains(TEXT("CC-BY-4.0"))) return false;
        View->AddOverlayWidget(SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(18,56)
            .Visibility(EVisibility::SelfHitTestInvisible)
            [SNew(SBox).WidthOverride(760)[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                .BorderBackgroundColor(FLinearColor(0.025f,0.03f,0.04f,1.f)).Padding(12)[SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight().Padding(3)[SAssignNew(Verdict,STextBlock)
                    .Text(INVTEXT("TEST ONLY   /   Paste the Content Browser credit here (Ctrl+A, Ctrl+V)"))]
                +SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(150)[
                    SAssignNew(Paste,SMultiLineEditableTextBox).Text(INVTEXT("SR-FIRST-CONTROL"))
                        .SelectAllTextWhenFocused(true).AutoWrapText(true)
                        .OnVerifyTextChanged_Lambda([this](const FText& Input,FText& Error){
                            const FString S=Normalize(Input.ToString());
                            return S.IsEmpty() || S==Expected || S==TEXT("SR-FIRST-CONTROL") || S==TEXT("SR-SECOND-CONTROL");
                        })]]
                +SVerticalBox::Slot().AutoHeight().Padding(3)[SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1)[SNew(SButton).Text(INVTEXT("Prepare second copy"))
                        .OnClicked_Lambda([this](){
                            Paste->SetText(INVTEXT("SR-SECOND-CONTROL"));
                            bArmed=true;
                            Verdict->SetText(INVTEXT("TEST ONLY   /   Paste the browser detail credit here (Ctrl+A, Ctrl+V)"));
                            return FReply::Handled();
                        })]
                    +SHorizontalBox::Slot().FillWidth(1)[SNew(SButton).Text(INVTEXT("Finish and close test editor"))
                        .OnClicked_Lambda([this](){ bFinish=true; return FReply::Handled(); })]]
            ]]]);
        return true;
    }

    bool ContainsSource(const TSharedRef<SWidget>& W)
    {
        if (!W->GetVisibility().IsVisible()) return false;
        if (W->GetType()=="STextBlock" &&
            StaticCastSharedRef<STextBlock>(W)->GetText().ToString().Contains(TEXT("653d91e18201")))
        {
            return StaticCastSharedRef<STextBlock>(W)->GetText().ToString().Contains(TEXT("SimReady"));
        }
        auto* Children=W->GetChildren();
        for (int32 I=0; I<Children->Num(); ++I)
            if (ContainsSource(Children->GetChildAt(I))) return true;
        return false;
    }

    bool ObserveActions(double Now)
    {
        Ready=Now+0.25;
        if (bFinish)
        {
            UE_LOG(LogTemp,Display,TEXT("SR_ACTION end verified_pastes=%d actors=%d"),Passes,Count());
            Tab->RequestCloseTab();
            FPlatformMisc::RequestExit(false);
            return false;
        }
        const FString Input=Normalize(Paste->GetText().ToString());
        if (bArmed && Input==Expected)
        {
            bArmed=false;
            ++Passes;
            Verdict->SetText(FText::FromString(FString::Printf(TEXT("PASS   /   Paste %d matches all 5 lines of Attribution.json"),Passes)));
            UE_LOG(LogTemp,Display,TEXT("SR_ACTION paste=%d exact_match=1 length=%d"),Passes,Input.Len());
            Ready=Now+0.5;
        }
        if (!Input.IsEmpty() && Input!=Expected && !Input.StartsWith(TEXT("SR-"))) return true;
        if (Input==Expected && Passes>0 && Passes<=2)
        {
            const FString File=FString::Printf(TEXT("paste-%d.png"),Passes);
            if (!FPaths::FileExists(FPaths::ProjectSavedDir()/File) && Ready<Now+0.4) Snap(*File,true);
        }
        if (!bCacheSeen)
        {
            Text.Empty();
            Buttons.Reset();
            Visit(Tab->GetContent());
            if (Text.Contains(TEXT(" MiB · ")))
            {
                bCacheSeen=true;
                Snap(TEXT("cache-panel.png"));
                UE_LOG(LogTemp,Display,TEXT("SR_ACTION cache metrics visible"));
            }
        }
        auto& Slate=FSlateApplication::Get();
        if (!bMenuSeen && Slate.AnyMenusVisible())
        {
            TArray<TSharedRef<SWindow>> Windows;
            Slate.GetAllVisibleWindowsOrdered(Windows);
            for (auto& W:Windows)
            {
                if (!ContainsSource(W)) continue;
                bMenuSeen=true;
                UE_LOG(LogTemp,Display,TEXT("SR_ACTION context source contains expected revision"));
                Capture(W,TEXT("context-menu.png"));
                break;
            }
        }
        return true;
    }

    // Exercise the installed editor's actual toolbar action. Keep this path
    // separate from the disposable tests that import and place assets.
    bool bScroll=false;
    bool bLayout=false, bBaseline=false, bDocked=false;
    TWeakPtr<SDockTab> Neighbor;
    TSharedPtr<SSplitter> Divider;
    TArray<TSharedRef<SWidget>> FilterMenus;
    TWeakPtr<STableViewBase> InitialTiles;
    TWeakPtr<SSearchBox> InitialQuery;
    float StartWidth=0, DragWidth=0;
    int32 InitialFull=0, AfterDragFull=0;
    TSharedPtr<STableViewBase> Tiles;
    TSharedPtr<SSlider> Zoom;
    TSet<FString> TopNames;
    int32 TopCount=0;
    TSharedPtr<SWindow> GridWindow;
    int32 NarrowCount=0;
    int32 SubsetSize=0;
    double Opened=0;
    bool bFirstImage=false;
    int32 Pictures=0;

    void FindPictures(TSharedRef<SWidget> W)
    {
        if (W->GetType()=="SImage")
        {
            const auto* B=StaticCastSharedRef<SImage>(W)->GetImage();
            if (B && Cast<UTexture2D>(B->GetResourceObject())) ++Pictures;
        }
        auto* C=W->GetChildren();
        for (int32 I=0;I<C->Num();++I) FindPictures(C->GetChildAt(I));
    }

    // Resize the tab body in logical units. Window trim and monitor DPI are not part of the comparison.
    void SizeTab(float Width,float Height)
    {
        const auto& G=Tab->GetContent()->GetCachedGeometry();
        const float Scale=G.GetAccumulatedLayoutTransform().GetScale();
        const FVector2f Delta=FVector2f(Width,Height)-FVector2f(G.GetLocalSize());
        GridWindow->ReshapeWindow(GridWindow->GetPositionInScreen(),FVector2f(GridWindow->GetSizeInScreen())+Delta*Scale);
    }

    float SideWidth() const
    {
        if (!Divider || Divider->GetChildren()->Num()!=2) return 0;
        const auto W=Divider->GetChildren()->GetChildAt(0);
        return W->GetVisibility().IsVisible() ? W->GetCachedGeometry().GetLocalSize().X : 0;
    }

    bool DragBar(float Delta)
    {
        if (!SideWidth()) return false;
        const auto& G=Divider->GetCachedGeometry();
        const auto Left=Divider->GetChildren()->GetChildAt(0)->GetCachedGeometry().GetLayoutBoundingRect();
        const auto Right=Divider->GetChildren()->GetChildAt(1)->GetCachedGeometry().GetLayoutBoundingRect();
        FVector2D P((Left.Right+Right.Left)*.5,(Left.Top+Left.Bottom)*.5);
        auto& Slate=FSlateApplication::Get();
        auto Hit=[&Slate](FVector2D At){return Slate.LocateWindowUnderMouse(At,Slate.GetInteractiveTopLevelWindows());};
        auto Path=Hit(P);
        if (!Path.ContainsWidget(Divider.Get())) return false;
        const uint32 Index=FSlateApplication::CursorPointerIndex;
        const FModifierKeysState Mods;
        TSet<FKey> Held;
        Slate.RoutePointerMoveEvent(Path,FPointerEvent(Index,P,P-FVector2D(4,0),Held,EKeys::Invalid,0.f,Mods),false);
        Held.Add(EKeys::LeftMouseButton);
        auto Down=Slate.RoutePointerDownEvent(Path,FPointerEvent(Index,P,P,Held,EKeys::LeftMouseButton,0.f,Mods));
        const FVector2D Q=P+FVector2D(Delta*G.GetAccumulatedLayoutTransform().GetScale(),0);
        Slate.RoutePointerMoveEvent(Hit(Q),FPointerEvent(Index,Q,P,Held,EKeys::Invalid,0.f,Mods),false);
        Held.Reset();
        auto Up=Slate.RoutePointerUpEvent(Hit(Q),FPointerEvent(Index,Q,Q,Held,EKeys::LeftMouseButton,0.f,Mods));
        UE_LOG(LogTemp,Display,TEXT("SR_LAYOUT pointer delta=%.0f down=%d up=%d"),Delta,Down.IsEventHandled(),Up.IsEventHandled());
        return Down.IsEventHandled() && Up.IsEventHandled();
    }

    // Generated children include clipped rows. Count only entire on-screen card buttons.
    int32 FullCards(const TSharedRef<SWidget>& W,const FSlateRect& Clip) const
    {
        if (!W->GetVisibility().IsVisible()) return 0;
        if (W->GetType()=="SButton")
        {
            const auto& G=W->GetCachedGeometry();
            auto R=G.GetLayoutBoundingRect();
            return G.GetLocalSize().X>80 && G.GetLocalSize().Y>100 && R.Left>=Clip.Left && R.Top>=Clip.Top &&
                R.Right<=Clip.Right && R.Bottom<=Clip.Bottom;
        }
        int32 CountFull=0;
        auto* C=W->GetChildren();
        for (int32 I=0;I<C->Num();++I) CountFull+=FullCards(C->GetChildAt(I),Clip);
        return CountFull;
    }

    bool LayoutTick(double Now,TFunctionRef<bool(const TCHAR*)> Click,TFunctionRef<bool(float)> ZoomTo)
    {
        const auto Body=Tab->GetContent()->GetCachedGeometry().GetLocalSize();
        const auto& G=Tiles->GetCachedGeometry();
        const auto Clip=G.GetLayoutBoundingRect();
        const float Side=SideWidth();
        const auto SearchRect=Search->GetCachedGeometry().GetLayoutBoundingRect();
        const int32 Full=FullCards(Tiles.ToSharedRef(),Clip);
        const bool bSide=Side>0 && SearchRect.Right<Clip.Left && G.GetLocalSize().Y>Body.Y-25;
        const int32 Generated=Tiles->GetNumGeneratedChildren();
        const auto Shot=[&](const TCHAR* Tag)
        {
            UE_LOG(LogTemp,Display,TEXT("SR_LAYOUT %s tab=%.1fx%.1f dpi=%.2f side=%.1f grid=%.1fx%.1f zoom=%.2f full=%d generated=%d pictures=%d"),
                Tag,Body.X,Body.Y,G.GetAccumulatedLayoutTransform().GetScale(),Side,G.GetLocalSize().X,
                G.GetLocalSize().Y,Zoom->GetValue(),Full,Generated,Pictures);
            Snap(*FString::Printf(TEXT("grid-%s.png"),Tag));
        };
        auto Fail=[&](const TCHAR* Reason)
        {
            UE_LOG(LogTemp,Error,TEXT("SR_LAYOUT failed step=%d reason=%s"),Step,Reason);
            Shot(TEXT("failed"));
            Tab->RequestCloseTab();
            GridWindow.Reset();
            FPlatformMisc::RequestExit(false);
            return false;
        };
        auto Finish=[&]()
        {
            if (Count()!=0 || FPaths::DirectoryExists(FPaths::ProjectContentDir()/TEXT("SimReady"))) return Fail(TEXT("unexpected import"));
            if (bBaseline) { UE_LOG(LogTemp,Display,TEXT("SR_LAYOUT BASELINE")); }
            else { UE_LOG(LogTemp,Display,TEXT("SR_LAYOUT PASS horizontal=1 pointer=1 clamp=1 settings=1 details=1 vertical=1 restore=1 shallow=1 wheel=1 filter=1 imports=0")); }
            Tab->RequestCloseTab();
            FPlatformMisc::RequestExit(false);
            return false;
        };
        if (InitialTiles.Pin()!=Tiles || InitialQuery.Pin()!=Search) return Fail(TEXT("widgets replaced"));
        if (bDocked)
        {
            auto Other=Neighbor.Pin();
            const auto Root=FGlobalTabmanager::Get()->GetRootWindow();
            if (!Root || !Other) return Fail(TEXT("missing Content Browser"));
            if (!Tab->GetParentDockTabStack() || Tab->GetParentDockTabStack()!=Other->GetParentDockTabStack())
                return Fail(TEXT("Content Browser stack"));
            if (FSlateApplication::Get().FindWidgetWindow(Tab.ToSharedRef())!=Root)
                return Fail(TEXT("main editor window"));
            const auto Window=Root->GetCachedGeometry().GetLayoutBoundingRect();
            if (!bSide || Clip.Top<(Window.Top+Window.Bottom)*.5f) return Fail(TEXT("bottom placement"));
            if (Pictures<3 || !Full || Text.Contains(Local(TEXT("Loading…")))) return true;
            if (!Step)
            {
                UE_LOG(LogTemp,Display,TEXT("SR_LAYOUT initial dock tab=%.1fx%.1f full=%d"),Body.X,Body.Y,Full);
                // Set the isolated offscreen editor itself, not just the game viewport.
                Root->ReshapeWindow(FVector2D(0,0),FVector2D(2752,1728));
            }
            else if (Step==1)
            {
                if (Zoom->GetCachedGeometry().GetLocalSize().X<10) return Fail(TEXT("docked controls"));
                if (!ZoomTo(.01f)) return Fail(TEXT("docked zoom"));
            }
            else
            {
                auto Stack=Tab->GetContent()->GetParentWidget();
                while (Stack && Stack->GetType()!="SDockingTabStack") Stack=Stack->GetParentWidget();
                if (Zoom->GetValue()>.01f || !Stack ||
                    !Capture(Stack.ToSharedRef(),Step==2?TEXT("grid-dock.png"):TEXT("grid-dock-drag.png")))
                    return Fail(TEXT("stack capture"));
                UE_LOG(LogTemp,Display,TEXT("SR_LAYOUT dock tab=%.1fx%.1f side=%.1f full=%d pictures=%d"),
                    Body.X,Body.Y,Side,Full,Pictures);
                if (Step==2)
                {
                    StartWidth=Side;
                    if (!DragBar(96)) return Fail(TEXT("docked drag"));
                }
                else
                {
                    float Saved=0;
                    if (Side<StartWidth+80 || !GConfig->GetFloat(TEXT("SimReadyBrowser"),TEXT("SidebarWidth"),Saved,GEditorPerProjectIni)
                        || FMath::Abs(Saved-Side)>1 || Count()!=0) return Fail(TEXT("saved width"));
                    UE_LOG(LogTemp,Display,TEXT("SR_LAYOUT DOCK PASS same_stack=1 below_midline=1 drag=1 saved=%.1f"),Saved);
                    Tab->RequestCloseTab();
                    FPlatformMisc::RequestExit(false);
                    return false;
                }
            }
            ++Step;
            Ready=Now+.7;
            return true;
        }
        if (Step<=1 && (FMath::Abs(Body.X-1980)>1 || FMath::Abs(Body.Y-408)>1)) return Fail(TEXT("tab size"));
        if (Step<=1 && (Pictures<8 || Full<8 || Text.Contains(Local(TEXT("Loading…"))) ||
            Text.Contains(Local(TEXT("Loading visible previews"))) || Text.Contains(Local(TEXT("Loading upcoming previews"))))) return true;
        switch (Step)
        {
        case 0:
            Shot(TEXT("default"));
            if (!FMath::IsNearlyEqual(Zoom->GetValue(),.5f) || !ZoomTo(.01f)) return Fail(TEXT("initial zoom"));
            break;
        case 1:
            Shot(TEXT("wide"));
            if (Zoom->GetValue()>.01f) return Fail(TEXT("small zoom"));
            if (bBaseline) return !Side && SearchRect.Bottom<Clip.Top ? Finish() : Fail(TEXT("baseline"));
            if (!bSide || Full<24 || Pictures<Full) return Fail(TEXT("wide grid"));
            StartWidth=Side;
            InitialFull=Full;
            if (!DragBar(156)) return Fail(TEXT("drag right"));
            break;
        case 2:
            Shot(TEXT("drag"));
            DragWidth=Side;
            AfterDragFull=Full;
            if (!bSide || Side<StartWidth+130 || Full>=InitialFull || !DragBar(-280)) return Fail(TEXT("drag left"));
            break;
        case 3:
            Shot(TEXT("minimum"));
            if (Side<210 || Side>=StartWidth || Full<=AfterDragFull || !Click(TEXT("Settings"))) return Fail(TEXT("minimum or settings"));
            break;
        case 4:
        {
            const auto B=Buttons.FindRef(Local(TEXT("Open folder")));
            if (!B || !B->IsEnabled() || !Buttons.Contains(Local(TEXT("Measure")))) return true;
            Shot(TEXT("settings"));
            if (!Click(TEXT("Settings")) || !DragBar(DragWidth-Side)) return Fail(TEXT("return width"));
            break;
        }
        case 5:
            if (FMath::Abs(Side-DragWidth)>2) return Fail(TEXT("width"));
            Search->SetText(INVTEXT("tape_clear_a01"));
            if (!Click(TEXT("Search"))) return Fail(TEXT("search"));
            break;
        case 6:
            if (Generated!=1 || Pictures!=1 || !Buttons.Contains(Local(TEXT("Source")))) return true;
            Shot(TEXT("details"));
            SizeTab(470,710);
            break;
        case 7:
            Shot(TEXT("vertical"));
            if (Side || Body.X>=525 || !Buttons.Contains(Local(TEXT("Source"))) ||
                Search->GetText().ToString()!=TEXT("tape_clear_a01")) return Fail(TEXT("compact details"));
            SizeTab(1980,408);
            break;
        case 8:
            Shot(TEXT("restored"));
            if (!bSide || FMath::Abs(Side-DragWidth)>2 || !Buttons.Contains(Local(TEXT("Source"))) ||
                Search->GetText().ToString()!=TEXT("tape_clear_a01") || Zoom->GetValue()>.01f ||
                !Click(TEXT("Results"))) return Fail(TEXT("restored state"));
            Search->SetText(FText::GetEmpty());
            if (!Click(TEXT("Search"))) return Fail(TEXT("clear query"));
            SizeTab(980,238);
            break;
        case 9:
        {
            if (Pictures<3 || Text.Contains(Local(TEXT("Loading…")))) return true;
            Shot(TEXT("shallow"));
            if (!bSide || Side>440 || Full<3 || Buttons.Contains(Local(TEXT("Source")))) return Fail(TEXT("shallow"));
            auto Parent=Zoom->GetParentWidget();
            while (Parent && Parent->GetType()!="SScrollBox") Parent=Parent->GetParentWidget();
            if (!Parent) return Fail(TEXT("left scroller"));
            auto Scroll=StaticCastSharedPtr<SScrollBox>(Parent);
            const auto& Bounds=Scroll->GetCachedGeometry();
            const FVector2D P=Bounds.LocalToAbsolute(Bounds.GetLocalSize()*.5f);
            FPointerEvent Wheel(FSlateApplication::CursorPointerIndex,P,P,TSet<FKey>{},EKeys::Invalid,-8.f,FModifierKeysState());
            if (!Scroll->OnMouseWheel(Bounds,Wheel).IsEventHandled()) return Fail(TEXT("sidebar wheel"));
            break;
        }
        case 10:
        {
            const auto Slider=Zoom->GetCachedGeometry().GetLayoutBoundingRect();
            if (Slider.Right>=Clip.Left || Slider.Top<Clip.Top || Slider.Bottom>=Clip.Bottom || Slider.Right-Slider.Left<20 ||
                Tiles->GetScrollOffset()>.01f) return Fail(TEXT("scroll isolation"));
            Shot(TEXT("scrolled"));
            SizeTab(1980,408);
            Search->SetText(INVTEXT("tape_"));
            if (!Click(TEXT("Search"))) return Fail(TEXT("filter query"));
            break;
        }
        case 11:
        {
            if (Generated<16 || Generated>40 || Generated!=Pictures || Generated!=Full) return true;
            SubsetSize=Generated;
            if (FilterMenus.Num()!=2) return Fail(TEXT("filter controls"));
            const auto& License=FilterMenus.Last();
            if (License->GetCachedGeometry().GetLayoutBoundingRect().Right>=Clip.Left ||
                !License->OnKeyDown(License->GetCachedGeometry(),FKeyEvent(EKeys::Down,FModifierKeysState(),0u,false,0u,0u)).IsEventHandled())
                return Fail(TEXT("license filter key"));
            break;
        }
        case 12:
            if (!Text.Contains(Local(TEXT("Eligible"))) || !Full || Generated>=SubsetSize || Generated!=Pictures ||
                Text.Contains(bKorean?TEXT("확인 중"):TEXT("checked")) || Text.Contains(Local(TEXT("Loading…")))) return true;
            if (!Text.Contains(bKorean?FString::Printf(TEXT("검색 %d건"),Generated):FString::Printf(TEXT("%d matches"),Generated))) return true;
            UE_LOG(LogTemp,Display,TEXT("SR_LAYOUT filter before=%d eligible=%d"),SubsetSize,Generated);
            Shot(TEXT("filtered"));
            SizeTab(470,710);
            break;
        case 13:
            if (Side || !Text.Contains(Local(TEXT("Allowed"))) || Search->GetText().ToString()!=TEXT("tape_"))
                return Fail(TEXT("filter state after resize"));
            return Finish();
        }
        ++Step;
        Ready=Now+.65;
        return true;
    }

    bool ScrollTick(float)
    {
        const double Now=FPlatformTime::Seconds();
        if (Now-Start>(bLayout ? 120 : 240))
        {
            UE_LOG(LogTemp,Error,TEXT("SR_GRID timeout step=%d pictures=%d"),Step,Pictures);
            if (Tab) { Snap(TEXT("grid-timeout.png")); Tab->RequestCloseTab(); }
            GridWindow.Reset();
            FPlatformMisc::RequestExit(false);
            return false;
        }
        if (Now<Ready || !GEditor || !GCurrentLevelEditingViewportClient) return true;
        if (!Tab)
        {
            auto Plugin=IPluginManager::Get().FindPlugin(TEXT("SimReadyBrowser"));
            if (!Plugin || !FModuleManager::Get().IsModuleLoaded(TEXT("SimReadyBrowser"))) return true;
            UE_LOG(LogTemp,Display,TEXT("SR_GRID version=%s engine=%d ko=%d"),
                *Plugin->GetDescriptor().VersionName,int(Plugin->GetLoadedFrom()==EPluginLoadedFrom::Engine),int(bKorean));
            if (bDocked)
            {
                auto Manager=FModuleManager::GetModuleChecked<FLevelEditorModule>("LevelEditor").GetLevelEditorTabManager();
                if (!Manager) return true;
                Neighbor=Manager->TryInvokeTab(FName("ContentBrowserTab1"));
                Tab=Manager->TryInvokeTab(FName("SimReadyBrowser"));
            }
            else Tab=FGlobalTabmanager::Get()->TryInvokeTab(FName("SimReadyBrowser"));
            Opened=Now;
            return true;
        }
        Text.Empty();
        Buttons.Reset();
        if (bLayout) { Divider.Reset(); FilterMenus.Reset(); Tiles.Reset(); Search.Reset(); Zoom.Reset(); }
        Visit(Tab->GetContent());
        if (!Tiles || !Search || !Zoom) return true;
        if (!bPrepared)
        {
            // A previously restored tab may have started browsing before the fixture.
            // Start the measured query here so both timestamps use the same clock.
            auto B=Buttons.FindRef(Local(TEXT("Search")));
            if (!B) return true;
            if (bLayout)
            {
                if (!bDocked)
                {
                    auto W=FSlateApplication::Get().FindWidgetWindow(Tab.ToSharedRef());
                    if (!W || W==FGlobalTabmanager::Get()->GetRootWindow()) return true;
                    GridWindow=W;
                    GridWindow->MoveWindowTo(FVector2D(28,28));
                    SizeTab(1980,408);
                }
                InitialTiles=Tiles;
                InitialQuery=Search;
            }
            Search->SetText(FText::GetEmpty());
            Opened=Now;
            bPrepared=true;
            B->SimulateClick();
            if (bLayout) Ready=Now+.7;
            return true;
        }
        const int32 Generated=Tiles->GetNumGeneratedChildren();
        Pictures=0;
        FindPictures(Tiles.ToSharedRef());
        const auto Click=[this](const TCHAR* Name)
        {
            const auto B=Buttons.FindRef(Local(Name));
            if (!B || !B->IsEnabled() || !B->GetVisibility().IsVisible()) return false;
            B->SimulateClick();
            return true;
        };
        const auto Query=[this,Click](const TCHAR* Name)
        {
            Search->SetText(FText::AsCultureInvariant(Name));
            return Click(TEXT("Search"));
        };
        const float Offset=Tiles->GetScrollOffset();
        const auto Shot=[&](const TCHAR* Tag)
        {
            Snap(*FString::Printf(TEXT("grid-%s.png"),Tag));
            UE_LOG(LogTemp,Display,TEXT("SR_GRID %s seconds=%.2f offset=%.2f widgets=%d pictures=%d"),Tag,Now-Opened,Offset,Generated,Pictures);
        };
        if (Pictures>0 && !bFirstImage)
        {
            bFirstImage=true;
            UE_LOG(LogTemp,Display,TEXT("SR_GRID first_picture seconds=%.2f widgets=%d pictures=%d"),Now-Opened,Generated,Pictures);
        }
        const auto ZoomTo=[this](float Frac)
        {
            const FGeometry& G=Zoom->GetCachedGeometry();
            const FVector2D P=G.LocalToAbsolute(G.GetLocalSize()*FVector2D(Frac,.5));
            const uint32 Pointer=FSlateApplication::CursorPointerIndex;
            const FModifierKeysState Mods;
            auto Down=Zoom->OnMouseButtonDown(G,FPointerEvent(Pointer,P,P,TSet<FKey>{EKeys::LeftMouseButton},EKeys::LeftMouseButton,0.f,Mods));
            Zoom->OnMouseButtonUp(G,FPointerEvent(Pointer,P,P,TSet<FKey>{},EKeys::LeftMouseButton,0.f,Mods));
            return Down.IsEventHandled();
        };
        if (bLayout) return LayoutTick(Now,Click,ZoomTo);
        switch (Step)
        {
        case 0:
            if (Generated<=8 || Generated>140 || !Text.Contains(Local(TEXT("matches")))) return true;
            TopCount=Generated;
            for (const auto& Pair:Buttons)
                if (Pair.Key.Contains(TEXT("_"))) TopNames.Add(Pair.Key);
            UE_LOG(LogTemp,Display,TEXT("SR_GRID index seconds=%.2f widgets=%d names=%d"),Now-Opened,Generated,TopNames.Num());
            if (!Click(TEXT("Pause"))) return true;
            break;
        case 1:
            if (!Click(TEXT("Resume"))) return true;
            UE_LOG(LogTemp,Display,TEXT("SR_GRID resumed"));
            break;
        case 2:
            if (Pictures<9 || Text.Contains(Local(TEXT("Loading visible previews"))) ||
                Text.Contains(Local(TEXT("Loading…"))) || Text.Contains(Local(TEXT("Loading upcoming previews")))) return true;
            Shot(TEXT("top"));
            {
                const auto& G=Tiles->GetCachedGeometry();
                const auto P=G.LocalToAbsolute(G.GetLocalSize()*.5f);
                FPointerEvent Wheel(FSlateApplication::CursorPointerIndex,P,P,TSet<FKey>{},EKeys::Invalid,-8.f,FModifierKeysState());
                if (!Tiles->OnMouseWheel(G,Wheel).IsEventHandled()) return true;
            }
            break;
        case 3:
            if (Offset<1 || Pictures<8) return true;
            Shot(TEXT("wheel"));
            Tiles->ScrollBar_OnUserScrolled(1.f);
            break;
        case 4:
            if (Offset<1000 || Pictures<8 || Text.Contains(Local(TEXT("Loading visible previews"))) ||
                Text.Contains(Local(TEXT("Loading…")))) return true;
            // The last snapshot can reach the grid before the final texture uploads.
            if (Pictures!=Generated && !Text.Contains(TEXT("errors")) && !Text.Contains(TEXT("오류"))) return true;
            for (const auto& Name:TopNames) if (Buttons.Contains(Name)) return true;
            Shot(TEXT("end"));
            Tiles->ScrollToTop();
            break;
        case 5:
            if (Offset>.1f || Pictures<9 || !ZoomTo(.01f)) return true;
            break;
        case 6:
            if (Generated<=TopCount || Pictures<8 || Text.Contains(Local(TEXT("Loading…")))) return true;
            Shot(TEXT("dense"));
            if (!ZoomTo(.99f)) return true;
            break;
        case 7:
            if (Generated>=TopCount || Pictures<6 || Text.Contains(Local(TEXT("Loading…")))) return true;
            Shot(TEXT("large"));
            if (!Query(TEXT("box_cardboard_a01"))) return true;
            break;
        case 8:
            if (!Query(TEXT("tape_clear_a01"))) return true;
            break;
        case 9:
            if (Generated!=1 || !Text.Contains(TEXT("tape_clear_a01")) || Text.Contains(TEXT("box_cardboard_a01")) ||
                !Text.Contains(TEXT("CC-BY-4.0")) || Pictures!=1 || !Text.Contains(Local(TEXT("Download & import USD")))) return true;
            Shot(TEXT("exact"));
            if (!Query(TEXT("simready-no-such-name-88f573"))) return true;
            break;
        case 10:
            if (Generated!=0 || !Text.Contains(Local(TEXT("No matches.")))) return true;
            GridWindow=FSlateApplication::Get().FindWidgetWindow(Tab.ToSharedRef());
            if (!GridWindow || GridWindow==FGlobalTabmanager::Get()->GetRootWindow()) return true;
            GridWindow->Resize(FVector2D(455,725));
            break;
        case 11:
            if (Tab->GetContent()->GetCachedGeometry().GetLocalSize().X>=525 || !Query(TEXT(""))) return true;
            break;
        case 12:
            if (Generated<2 || Generated>=TopCount || Pictures<2 || Text.Contains(Local(TEXT("Loading…")))) return true;
            NarrowCount=Generated;
            Shot(TEXT("narrow"));
            for (const auto& Name:TopNames)
            {
                if (auto B=Buttons.FindRef(Name))
                {
                    B->SimulateClick();
                    Step=13;
                    Ready=Now+.45;
                    return true;
                }
            }
            return true;
        case 13:
            if (!Buttons.Contains(Local(TEXT("Source"))) || !Click(TEXT("Results"))) return true;
            break;
        case 14:
            if (Generated!=NarrowCount || Pictures<2 || Buttons.Contains(Local(TEXT("Source")))) return true;
            if (!Query(TEXT("tape_"))) return true;
            break;
        case 15:
            // Exercise an explicit background scan only for a bounded, live test subset.
            if (Generated!=NarrowCount || Pictures<2 || Text.Contains(Local(TEXT("Loading visible previews"))) ||
                Text.Contains(Local(TEXT("Loading upcoming previews"))) || Text.Contains(Local(TEXT("Loading…")))) return true;
            for (int32 N=16;N<=40;++N)
            {
                if (Text.Contains(bKorean ? FString::Printf(TEXT("\n검색 %d건\n"),N) : FString::Printf(TEXT("\n%d matches\n"),N)))
                    SubsetSize=N;
            }
            if (!SubsetSize) return true;
            if (!Click(TEXT("Load all previews"))) return true;
            UE_LOG(LogTemp,Display,TEXT("SR_GRID fill start visible=%d matches=%d"),Generated,SubsetSize);
            break;
        case 16:
            if (!Text.Contains(Local(TEXT("Preview scan complete"))) || Generated!=NarrowCount ||
                !Text.Contains(FString::FromInt(SubsetSize)) || Offset>.1f || Pictures!=Generated) return true;
            Shot(TEXT("complete"));
            Tiles->ScrollBar_OnUserScrolled(1.f);
            break;
        case 17:
            if (Offset<10 || Generated<2 || Pictures!=Generated) return true;
            UE_LOG(LogTemp,Display,TEXT("SR_GRID fill complete jump=%.2f pictures=%d"),Offset,Pictures);
            if (Count()!=0 || FPaths::DirectoryExists(FPaths::ProjectContentDir()/TEXT("SimReady"))) return true;
            UE_LOG(LogTemp,Display,TEXT("SR_GRID PASS pause=1 wheel=1 jump=1 zoom=1 replace=1 empty=1 narrow=1 details=1 fill=1 imports=0"));
            Tab->RequestCloseTab();
            FPlatformMisc::RequestExit(false);
            return false;
        }
        Ready=Now+(Step==7 ? .02 : .7);
        ++Step;
        return true;
    }

    bool bIconsOnly=false;
    TSharedPtr<SWidget> LevelIcon, PluginIcon;

    static bool IsIcon(const FSlateBrush* Brush,int32 Size)
    {
        return Brush && Brush->GetImageType()==ESlateBrushImageType::Vector &&
            Brush->GetImageSize().X==Size && Brush->GetImageSize().Y==Size &&
            Brush->GetResourceName().ToString().EndsWith(TEXT("/Resources/SimReady.svg"));
    }

    static bool HasIcons(const FToolMenuEntry* Entry,int32 Size)
    {
        if (!Entry || !Entry->Icon.IsSet()) return false;
        const FSlateIcon Icon=Entry->Icon.Get();
        return Icon.GetStyleSetName()=="SimReadyBrowser.Style" &&
            IsIcon(Icon.GetOptionalIcon(),Size) && IsIcon(Icon.GetOptionalSmallIcon(),16);
    }

    // Exercise the actual Plugins browser search without changing any plugin settings.
    bool IconTick(double Now)
    {
        if (Step==1)
        {
            if (!IsIcon(Tab->GetTabIcon(),16) || !Capture(Tab.ToSharedRef(),TEXT("icon-tab.png"),true)) return true;
            Tab=FGlobalTabmanager::Get()->TryInvokeTab(FName("PluginsEditor"));
            Search.Reset();
            ++Step;
            Ready=Now+1;
            return true;
        }
        if (!Tab) return true;
        if (Step==2)
        {
            Visit(Tab->GetContent());
            if (!Search) return true;
            Search->SetText(INVTEXT("SimReady Asset Browser"));
            ++Step;
            Ready=Now+1;
            return true;
        }
        Text.Empty();
        Visit(Tab->GetContent());
        if (!Text.Contains(TEXT("SimReady Asset Browser")) || !PluginIcon ||
            !Capture(PluginIcon.ToSharedRef(),TEXT("icon-badge.png"),true)) return true;
        Snap(TEXT("icon-plugins.png"));
        UE_LOG(LogTemp,Display,TEXT("SR_ICONS PASS entries=4 toolbar_click=1 tab=16 plugins=1"));
        FPlatformMisc::RequestExit(false);
        return false;
    }

    bool CatalogTick(float)
    {
        const double Now=FPlatformTime::Seconds();
        if (Now-Start>(bIconsOnly?40:110))
        {
            UE_LOG(LogTemp,Error,TEXT("SR_CATALOG timeout step=%d"),Step);
            if (Tab) Snap(TEXT("catalog-timeout.png"));
            FPlatformMisc::RequestExit(false);
            return false;
        }
        if (Now<Ready || !GEditor || !GCurrentLevelEditingViewportClient) return true;
        if (!Step)
        {
            const auto Browser=IPluginManager::Get().FindPlugin(TEXT("SimReadyBrowser"));
            if (!Browser || !Browser->IsEnabled() || (!bIconsOnly && Browser->GetLoadedFrom()!=EPluginLoadedFrom::Engine) ||
                !FModuleManager::Get().IsModuleLoaded("SimReadyBrowser")) return true;
            const auto Entry=[](const FName Menu,const FName Section)->const FToolMenuEntry*
            {
                auto* M=UToolMenus::Get()->FindMenu(Menu);
                auto* S=M ? M->FindSection(Section) : nullptr;
                return S ? S->FindEntry("SimReadyBrowser") : nullptr;
            };
            if (!Entry("ContentBrowser.Toolbar","Save") || !Entry("MainFrame.MainMenu.Window","GetContent") ||
                !Entry("LevelEditor.LevelEditorToolBar.AssetsToolBar","SimReady"))
                return true;
            if (bIconsOnly && (!HasIcons(Entry("ContentBrowser.Toolbar","Save"),16) ||
                !HasIcons(Entry("MainFrame.MainMenu.Window","GetContent"),16) ||
                !HasIcons(Entry("ContentBrowser.AddNewContextMenu","ContentBrowserGetContent"),16) ||
                !HasIcons(Entry("LevelEditor.LevelEditorToolBar.AssetsToolBar","SimReady"),20)))
            {
                UE_LOG(LogTemp,Error,TEXT("SR_ICONS could not resolve the four toolbar and menu icons"));
                FPlatformMisc::RequestExit(false);
                return false;
            }
            auto Root=FGlobalTabmanager::Get()->GetRootWindow();
            if (!Root) return true;
            // A restored tab can belong to the nested level editor manager.
            // Close it first so a successful open actually tests the button.
            const auto FindTab=[]() -> TSharedPtr<SDockTab>
            {
                const FTabId Id("SimReadyBrowser");
                auto Level=FModuleManager::GetModuleChecked<FLevelEditorModule>("LevelEditor").GetLevelEditorTabManager();
                if (Level)
                    if (auto Existing=Level->FindExistingLiveTab(Id)) return Existing;
                return FGlobalTabmanager::Get()->FindExistingLiveTab(Id);
            };
            if (!bPrepared)
            {
                bPrepared=true;
                if (auto Existing=FindTab())
                {
                    UE_LOG(LogTemp,Display,TEXT("SR_CATALOG restored=1 close=%d"),int(Existing->RequestCloseTab()));
                    Ready=Now+2;
                    return true;
                }
            }
            if (FindTab()) return true;
            Text.Empty();
            Buttons.Reset();
            Visit(Root->GetContent());
            const auto Button=Buttons.FindRef(TEXT("SimReady"));
            if (!Button || !Button->IsEnabled()) return true;
            if (bIconsOnly)
            {
                UE_LOG(LogTemp,Display,TEXT("SR_GRID version=%s engine=%d ko=%d"),
                    *Browser->GetDescriptor().VersionName,int(Browser->GetLoadedFrom()==EPluginLoadedFrom::Engine),int(bKorean));
                if (!LevelIcon || !Capture(LevelIcon.ToSharedRef(),TEXT("icon-level.png"),true) ||
                    !Capture(Button.ToSharedRef(),TEXT("icon-toolbar.png"),true)) return true;
                Capture(Root.ToSharedRef(),TEXT("icon-editor.png"));
            }
            Button->SimulateClick();
            Tab=FindTab();
            UE_LOG(LogTemp,Display,TEXT("SR_CATALOG slate_button=1 opened=%d"),int(Tab.IsValid()));
            if (!Tab) return true;
            Search.Reset();
            if (!bIconsOnly)
                UE_LOG(LogTemp,Display,TEXT("SR_CATALOG version=%s engine=1 toolbar=1 menu=1 tab=1 usd=%d python=%d"),
                       *Browser->GetDescriptor().VersionName,FModuleManager::Get().IsModuleLoaded("USDStageImporter"),
                       FModuleManager::Get().IsModuleLoaded("PythonScriptPlugin"));
            ++Step;
            Ready=Now+1;
            return true;
        }
        if (bIconsOnly) return IconTick(Now);
        Text.Empty();
        Buttons.Reset();
        Visit(Tab->GetContent());
        if (!Search || (!Text.Contains(Local(TEXT("matches"))) && !Text.Contains(Local(TEXT("1 matches")))) ||
            Text.Contains(Local(TEXT("Loading catalog"))))
            return true;
        if (Step>=2)
        {
            const FString Item=Step==2 ? TEXT("tape_clear_a01") : TEXT("box_cardboard_a01");
            if (!Text.Contains(Item) || !Text.Contains(TEXT("CC-BY-4.0"))) return true;
            Snap(Step==2 ? TEXT("catalog-tape.png") : TEXT("catalog-box.png"));
            if (Step==3) Snap(TEXT("catalog-window.png"),true);
            UE_LOG(LogTemp,Display,TEXT("SR_CATALOG result=%s license=CC-BY-4.0"),*Item);
        }
        if (Step==3)
        {
            Tab->RequestCloseTab();
            UE_LOG(LogTemp,Display,TEXT("SR_CATALOG PASS searches=2"));
            FPlatformMisc::RequestExit(false);
            return false;
        }
        if (Step==1) Snap(TEXT("catalog-initial.png"));
        const auto SearchButton=Buttons.FindRef(Local(TEXT("Search")));
        if (!SearchButton || !SearchButton->IsEnabled()) return true;
        Search->SetText(FText::FromString(Step==1 ? TEXT("tape_clear_a01") : TEXT("box_cardboard_a01")));
        SearchButton->SimulateClick();
        ++Step;
        Ready=Now+2;
        return true;
    }

    bool Tick(float)
    {
        double Now=FPlatformTime::Seconds();
        ObserveNotifications(Now);
        if (Now<Ready) return true;
        if (Now-Start>(bActions ? 900 : bSlateDrag ? 85 : bWatchDrag ? 420 : 210))
        {
            UE_LOG(LogTemp,Error,TEXT("SR_CHECK timeout step=%d"),Step);
            if (Tab) Snap(TEXT("failure.png"));
            FPlatformMisc::RequestExit(false);
            return false;
        }
        if (bWatchDrag && Step==-1)
        {
            Text.Empty();
            Buttons.Reset();
            Visit(Tab->GetContent());
            if (bGamePhysics)
            {
                if (!bPrepared)
                {
                    if (auto Build=Buttons.FindRef(Local(TEXT("Build game physics assets"))))
                    {
                        Snap(TEXT("physics-before.png"));
                        Build->SimulateClick();
                        bPrepared=true;
                        Ready=Now+1;
                        UE_LOG(LogTemp,Display,TEXT("SR_PHYSICS build requested"));
                    }
                    return true;
                }
                if (!Text.Contains(Local(TEXT("Drag physics Blueprint"))) || !DragHandle) { Ready=Now+0.3; return true; }
                if (Count()!=0) return true;
                Snap(TEXT("physics-ready.png"));
                UE_LOG(LogTemp,Display,TEXT("SR_PHYSICS ready actor_count=0"));
                Ready=Now+1;
                Step=2;
                return true;
            }
            if (!Text.Contains(Local(bRemote ? TEXT("Drag to import and place") : TEXT("Drag to viewport"))) || Count()!=0) { Ready=Now+0.3; return true; }
            if (bActions)
            {
                if (!InstallVerifier()) return true;
                UE_LOG(LogTemp,Display,TEXT("SR_ACTION interactive check ready"));
                Step=2;
                return true;
            }
            Snap(TEXT("drag-before.png"),true);
            Snap(TEXT("drag-tab.png"));
            UE_LOG(LogTemp,Display,TEXT("SR_DRAG ready actor_count=0"));
            Step=2;
            return true;
        }
        if (bActions && Step==2) return ObserveActions(Now);
        if (bSlateDrag && Step==2 && !bTried && !bCanceled) ExercisePointer(Now);
        if (bWatchDrag && Step>=2) return Watch(Now);
        if (Step==0)
        {
            if (!GCurrentLevelEditingViewportClient) return true;
            if (bWatchDrag)
            {
                auto Manager=FModuleManager::GetModuleChecked<FLevelEditorModule>("LevelEditor").GetLevelEditorTabManager();
                Tab=Manager->TryInvokeTab(FName("SimReadyBrowser"));
            }
            else Tab=FGlobalTabmanager::Get()->TryInvokeTab(FName("SimReadyBrowser"));
            if (!Tab) return true;
        }
        else
        {
            Text.Empty();
            Buttons.Reset();
            Visit(Tab->GetContent());
            if (Text.Contains(Local(TEXT("Loading catalog"))) || Text.Contains(Local(TEXT("Verifying package"))) ||
                Text.Contains(Local(TEXT("SHA-256")))) return true;
            auto Click=[this](const TCHAR* Key){
                auto B=Buttons.FindRef(Local(Key));
                if (!B) return false;
                B->SimulateClick();
                return true;
            };
            switch (Step)
            {
            case 1:
                if (!Search || !Text.Contains(Local(TEXT("matches")))) return true;
                Snap(TEXT("catalog.png"));
                Search->SetText(FText::FromString(bBox ? TEXT("box_cardboard_a01") :
                    bWatchDrag ? TEXT("tape_clear_a01") : TEXT("tape_clear")));
                if (!Click(TEXT("Search"))) return true;
                if (bWatchDrag)
                {
                    Step=-1;
                    Ready=Now+1.0;
                    return true;
                }
                break;
            case 2:
                if (!Text.Contains(Local(TEXT("tape_clear_a01"))) || !Text.Contains(Local(TEXT("CC-BY-4.0")))) return true;
                Snap(TEXT("selection.png"));
                if (!Click(TEXT("Favorite"))) return true;
                break;
            case 3:
                if (!Click(TEXT("Favorites"))) return true;
                break;
            case 4:
                if (!Text.Contains(Local(TEXT("1 matches"))) || !Text.Contains(Local(TEXT("tape_clear_a01")))) return true;
                if (!Click(TEXT("Download & import USD"))) return true;
                break;
            case 5:
                if (!Text.Contains(Local(TEXT("Drag to viewport")))) return true;
                Snap(TEXT("import.png"));
                if (Count()!=0 || !Click(TEXT("Search"))) return true;
                break;
            case 6:
                if (!Text.Contains(Local(TEXT("Drag to viewport"))) || Text.Contains(Local(TEXT("Download & import USD")))) return true;
                if (!Click(TEXT("Place in front of camera"))) return true;
                break;
            case 7:
                if (Count()!=1) return true;
                Snap(TEXT("placed.png"));
                Tab->RequestCloseTab();
                break;
            case 8:
                if (!GEditor->UndoTransaction()) return true;
                break;
            case 9:
                if (Count()!=0 || !GEditor->RedoTransaction()) return true;
                break;
            case 10:
                if (Count()!=1) return true;
                UE_LOG(LogTemp,Display,TEXT("SR_CHECK PASS imported=0 placed=1 undo=0 redo=1"));
                GEditor->UndoTransaction();
                break;
            default:
                FPlatformMisc::RequestExit(false);
                return false;
            }
        }
        UE_LOG(LogTemp,Display,TEXT("SR_CHECK completed step=%d actor_count=%d"),Step,Count());
        Ready=Now+(Step==7?12:1.5);
        ++Step;
        return true;
    }

public:
    void StartupModule() override
    {
        bScroll=FParse::Param(FCommandLine::Get(),TEXT("SRScrollCheck"));
        if (bScroll)
        {
            if (!FString(FApp::GetProjectName()).StartsWith(TEXT("SRGrid")) || IsRunningCommandlet() ||
                !FParse::Param(FCommandLine::Get(),TEXT("unattended")) ||
                !FParse::Param(FCommandLine::Get(),TEXT("NoSaveConfig")) ||
                !FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))) return;
            bKorean=FInternationalization::Get().GetCurrentLanguage()->GetName().StartsWith(TEXT("ko"));
            Start=FPlatformTime::Seconds();
            Ready=Start+5;
            bIconsOnly=FParse::Param(FCommandLine::Get(),TEXT("SRIconsOnly"));
            FGlobalTabmanager::Get()->SetCanSavePersistentLayouts(false);
            bDocked=FParse::Param(FCommandLine::Get(),TEXT("SRBottomDock"));
            bLayout=bDocked || FParse::Param(FCommandLine::Get(),TEXT("SRWideLayout"));
            if (bDocked)
            {
                auto& Editor=FModuleManager::LoadModuleChecked<FLevelEditorModule>("LevelEditor");
                Editor.OnRegisterLayoutExtensions().AddLambda([](FLayoutExtender& Layout){
                    Layout.ExtendLayout(FTabId("ContentBrowserTab1"),ELayoutExtensionPosition::After,
                        FTabManager::FTab(FTabId("SimReadyBrowser"),ETabState::ClosedTab));
                });
            }
            bBaseline=FParse::Param(FCommandLine::Get(),TEXT("SRBaseline016"));
            Handle=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this,
                bIconsOnly ? &FSRCheck::CatalogTick : &FSRCheck::ScrollTick),.12f);
            return;
        }
        if (FParse::Param(FCommandLine::Get(),TEXT("SRCatalogOnly")))
        {
            // Never drive or close a user's interactive editor. Require a
            // separate user directory, unattended rendering and no config writes.
            FString UserDir;
            if (IsRunningCommandlet() || !FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")) ||
                !FParse::Param(FCommandLine::Get(),TEXT("unattended")) ||
                !FParse::Param(FCommandLine::Get(),TEXT("NoSaveConfig")) ||
                !FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir) ||
                !FPaths::GetCleanFilename(UserDir).StartsWith(TEXT("SRCatalog")) ||
                !FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),UserDir))
                return;
            bKorean=FInternationalization::Get().GetCurrentLanguage()->GetName().StartsWith(TEXT("ko"));
            Start=FPlatformTime::Seconds();
            Ready=Start+6;
            UE_LOG(LogTemp,Display,TEXT("SR_CATALOG isolated=1 ko=%d"),int(bKorean));
            Handle=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this,&FSRCheck::CatalogTick),0.5f);
            return;
        }
        bActions=FParse::Param(FCommandLine::Get(),TEXT("SRActions"));
        bWatchDrag=bActions || FParse::Param(FCommandLine::Get(),TEXT("SRWatchDrag"));
        bRemote=bWatchDrag && FParse::Param(FCommandLine::Get(),TEXT("SRRemote"));
        bGamePhysics=bWatchDrag && !bRemote && FParse::Param(FCommandLine::Get(),TEXT("SRGamePhysics"));
        bBox=(bGamePhysics || bRemote) && !bActions && FParse::Param(FCommandLine::Get(),TEXT("SRBox"));
        bSlateDrag=bWatchDrag && FParse::Param(FCommandLine::Get(),TEXT("SRSlateDrag")) &&
            FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"));
        bCheckCancel=bSlateDrag && bRemote && FParse::Param(FCommandLine::Get(),TEXT("SRCancelAndRetry"));
        if ((!bWatchDrag && !FParse::Param(FCommandLine::Get(),TEXT("SRBrowserCheck"))) ||
            !FString(FApp::GetProjectName()).StartsWith(TEXT("SR59UI")) || IsRunningCommandlet()) return;
        if (bWatchDrag)
        {
            FEditorDelegates::OnNewActorsDropped.AddRaw(this,&FSRCheck::Dropped);
            auto& Editor=FModuleManager::LoadModuleChecked<FLevelEditorModule>("LevelEditor");
            Editor.OnRegisterLayoutExtensions().AddLambda([](FLayoutExtender& Layout){
                Layout.ExtendLayout(FTabId("LevelEditorSelectionDetails"),ELayoutExtensionPosition::After,
                    FTabManager::FTab(FTabId("SimReadyBrowser"),ETabState::ClosedTab));
            });
        }
        const FString Lang=FInternationalization::Get().GetCurrentLanguage()->GetName();
        bKorean=Lang.StartsWith(TEXT("ko"));
        UE_LOG(LogTemp,Display,TEXT("SR_CHECK language=%s"),*Lang);
        Start=FPlatformTime::Seconds();
        Ready=Start+8;
        Handle=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this,&FSRCheck::Tick),bWatchDrag ? 0.f : 0.75f);
    }
    void ShutdownModule() override { FEditorDelegates::OnNewActorsDropped.RemoveAll(this); FTSTicker::GetCoreTicker().RemoveTicker(Handle); }
};
IMPLEMENT_MODULE(FSRCheck,SRBrowserCheck)
