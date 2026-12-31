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
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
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

// Standalone test module for a fresh disposable project. No shipping plugin hooks.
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
    bool bBox=false;

    FString Local(const FString& Key) const
    {
        static const TMap<FString,FString> Terms={
            {TEXT("Drag to viewport"),TEXT("뷰포트로 드래그")},{TEXT("Search"),TEXT("검색")},
            {TEXT("Drag to import and place"),TEXT("드래그로 임포트 및 배치")},
            {TEXT("Favorite"),TEXT("즐겨찾기 추가")},{TEXT("Favorites"),TEXT("즐겨찾기")},
            {TEXT("Download & import USD"),TEXT("USD 다운로드 및 임포트")},
            {TEXT("Place in front of camera"),TEXT("카메라 앞에 배치")},
            {TEXT("Loading catalog"),TEXT("목록과 미리보기")},{TEXT("Verifying package"),TEXT("패키지를 확인")},
            {TEXT("matches"),TEXT("필터 적용 후")},{TEXT("1 matches"),TEXT("검색 1건")}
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
        if (Type=="SDragMesh") DragHandle=Widget;
        if (Type=="SSearchBox") Search=StaticCastSharedRef<SSearchBox>(Widget);
        if (Type=="SButton") Button=StaticCastSharedRef<SButton>(Widget);
        if (Type=="STextBlock")
        {
            FString T=StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString();
            Text+=T+TEXT("\n");
            if (Button) Buttons.Add(T,Button);
            if (bRemote && T==Local(TEXT("Drag to import and place"))) DragHandle=Button;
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

    void Capture(TSharedRef<SWidget> Target,const TCHAR* File)
    {
        TArray<FColor> Pixels;
        FIntVector Size;
        if (FSlateApplication::Get().TakeScreenshot(Target,Pixels,Size))
        {
            for (auto& P:Pixels) P.A=255;
            TArray64<uint8> Bytes;
            FImageUtils::PNGCompressImageArray(Size.X,Size.Y,Pixels,Bytes);
            FFileHelper::SaveArrayToFile(Bytes,*(FPaths::ProjectSavedDir()/File));
        }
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
        if (!From.ContainsWidget(DragHandle.Get()) || !To.ContainsWidget(View.Get()))
        {
            UE_LOG(LogTemp,Warning,TEXT("SR_DRAG hit test failed %s -> %s"),*Pos.ToString(),*DropPoint.ToString());
            Ready=Now+2;
            return;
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
                if (Mesh && Mesh->GetPathName()==Dragged && !It->HasAnyFlags(RF_Transient) &&
                    !It->bIsEditorPreviewActor && It->GetLevel()==World->GetCurrentLevel())
                {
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
        bActions=FParse::Param(FCommandLine::Get(),TEXT("SRActions"));
        bWatchDrag=bActions || FParse::Param(FCommandLine::Get(),TEXT("SRWatchDrag"));
        bRemote=bWatchDrag && FParse::Param(FCommandLine::Get(),TEXT("SRRemote"));
        bBox=bRemote && !bActions && FParse::Param(FCommandLine::Get(),TEXT("SRBox"));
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
