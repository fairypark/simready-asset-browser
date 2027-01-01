#include "CoreMinimal.h"
#include "Provider.h"
#include "ContentBrowserMenuContexts.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Framework/Notifications/NotificationManager.h"
#include "Widgets/Notifications/SNotificationList.h"
#include "HAL/PlatformApplicationMisc.h"
#include "EditorUndoClient.h"
#include "SEditorViewport.h"
#include "Slate/SceneViewport.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/Level.h"
#include "Misc/MessageDialog.h"
#include "Misc/PackageName.h"
#include "BrowserText.h"
#include "BrowserGrid.h"
#include "IPythonScriptPlugin.h"
#include "ToolMenus.h"
#include "Editor.h"
#include "Editor/UnrealEdEngine.h"
#include "UnrealEdGlobals.h"
#include "AutoReimport/AutoReimportManager.h"
#include "LevelUtils.h"
#include "LevelEditorViewport.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Blueprint.h"
#include "Components/StaticMeshComponent.h"
#include "PhysicsEngine/BodySetup.h"
#include "ScopedTransaction.h"
#include "ImageUtils.h"
#include "Engine/Texture2D.h"
#include "DragAndDrop/AssetDragDropOp.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/Layout/SSplitter.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Framework/Docking/TabManager.h"
#include "Brushes/SlateImageBrush.h"
#include "Brushes/SlateColorBrush.h"
#include "Styling/StyleColors.h"
#include "Styling/SlateStyle.h"
#include "Styling/SlateStyleRegistry.h"
#include "Windows/WindowsHWrapper.h"
THIRD_PARTY_INCLUDES_START
#include <bcrypt.h>
THIRD_PARTY_INCLUDES_END

// Keep Slate's source-location strings independent of the local UAT host path.
#line 31 "SimReadyBrowser.cpp"
DEFINE_LOG_CATEGORY_STATIC(LogSimReady, Log, All);

namespace SimReady
{
const FName TabId(TEXT("SimReadyBrowser"));
const FLinearColor Accent(0.39f,0.82f,0.35f);
const FLinearColor Quiet(0.52f,0.58f,0.65f);
const TCHAR* Section = TEXT("SimReadyBrowser");
using FOption = TSharedPtr<FString>;

static TSharedRef<STextBlock> Label(const FText& Value, int32 Size=10, FLinearColor Color=FLinearColor::White)
{
    return SNew(STextBlock).Text(Value).AutoWrapText(true).ColorAndOpacity(Color)
        .WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping).ToolTipText(Value)
        .Font(FCoreStyle::GetDefaultFontStyle(Size>=12 ? "Bold" : "Regular", Size));
}

static TSharedRef<STextBlock> Label(const FString& Value, int32 Size=10, FLinearColor Color=FLinearColor::White)
{
    return Label(UI(Value),Size,Color);
}

static TSharedRef<SButton> Button(const FString& Title, TFunction<void()> Fn)
{
    return SNew(SButton).Text(UI(Title)).ContentPadding(FMargin(6,5))
        .HAlign(HAlign_Center).OnClicked_Lambda([Fn](){ Fn(); return FReply::Handled(); });
}

// Validate the disk receipt against the selected package, including moves and
// stale entries. Build external URLs from the validated pin, never from a free-form field.
struct FCredit
{
    FString Pin,Name,Revision,Url,License,Text,Blueprint;
    double MassKg=0, ShapeCount=0, DynamicFriction=0, StaticFriction=0, Restitution=0;
    TArray<FString> Meshes;

    bool Load(const FString& Base, const FString& Object=FString())
    {
        constexpr const TCHAR* Prefix=TEXT("/Game/SimReady/");
        const bool bGame=Base.EndsWith(TEXT("/GameReady"),ESearchCase::CaseSensitive);
        const FString Root=bGame?Base.LeftChop(10):Base;
        if (!Root.StartsWith(Prefix,ESearchCase::CaseSensitive) || Root.Mid(15).Contains(TEXT("/")) ||
            !FPackageName::IsValidLongPackageName(Base)) return false;
        const FString Receipt=FPaths::ProjectContentDir()/Base.Mid(6)/TEXT("Attribution.json");
        const int64 Bytes=IFileManager::Get().FileSize(*Receipt);
        if (Bytes<=0 || Bytes>8*1024*1024) return false;
        auto Doc=Read(Receipt);
        double Schema=0;
        if (!Doc || !Doc->TryGetNumberField(TEXT("schema"),Schema) || Schema!=1) return false;
        Pin=Field(Doc,TEXT("pin"));
        const FString Dataset=TEXT("nvidia/simready-assets/");
        if (!Pin.StartsWith(Dataset,ESearchCase::CaseSensitive) || !Pin.Mid(Dataset.Len()).Split(TEXT("@"),&Name,&Revision)
            || Revision.Len()!=40 || Name.IsEmpty() || Name.Len()>110 || Name==TEXT("..") || Name==TEXT(".")) return false;
        for (TCHAR C:Revision) if (!FChar::IsHexDigit(C) || FChar::IsUpper(C)) return false;
        for (TCHAR C:Name) if (C>127 || (!FChar::IsAlnum(C) && C!='_' && C!='-' && C!='.')) return false;
        FString Stem=Name.Left(30);
        for (TCHAR& C:Stem) if (!FChar::IsAlnum(C)) C='_';
        if (!Root.StartsWith(FString(Prefix)+Stem+TEXT("_"),ESearchCase::CaseSensitive) ||
            Root.Len()!=15+Stem.Len()+1+24 || Field(Doc,TEXT("publisher"))!=TEXT("NVIDIA")) return false;
        // Recompute the key from the complete ASCII pin, even for context menu
        // requests that have no catalog entry to compare with.
        TArray<uint8,TInlineAllocator<192>> Input;
        for (TCHAR C:Pin) Input.Add(static_cast<uint8>(C));
        uint8 Hash[32];
        if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,Input.GetData(),Input.Num(),Hash,sizeof(Hash))!=0 ||
            !Root.EndsWith(BytesToHex(Hash,12).ToLower(),ESearchCase::CaseSensitive)) return false;
        const FString Expected=TEXT("https://huggingface.co/datasets/")+Dataset+TEXT("resolve/")+Revision+
            TEXT("/")+Name+TEXT("/com.nvidia.simready.packaging.json");
        if (!Field(Doc,TEXT("source")).Equals(Expected,ESearchCase::CaseSensitive)) return false;
        Url=Expected.Replace(TEXT("/resolve/"),TEXT("/blob/"));
        License=Field(Doc,TEXT("license"));
        const FString Legal=License==TEXT("CC-BY-4.0") ? TEXT("https://creativecommons.org/licenses/by/4.0/") :
            License==TEXT("CC0-1.0") ? TEXT("https://creativecommons.org/publicdomain/zero/1.0/") : TEXT("");
        if (Legal.IsEmpty() || Legal!=Field(Doc,TEXT("license_url"))) return false;
        const TArray<TSharedPtr<FJsonValue>>* Items=nullptr;
        if (!Doc->TryGetArrayField(TEXT("meshes"),Items) || Items->IsEmpty() || Items->Num()>4096) return false;
        IAssetRegistry* Registry=IAssetRegistry::Get();
        if (!Registry) return false;
        for (const auto& Entry:*Items)
        {
            FString Path;
            if (!Entry || !Entry->TryGetString(Path) || !Path.StartsWith(Base+TEXT("/"),ESearchCase::CaseSensitive) ||
                !FPackageName::IsValidObjectPath(Path) ||
                !FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Path))) return false;
            const FAssetData Data=Registry->GetAssetByObjectPath(FSoftObjectPath(Path));
            if (!Data.IsValid() || Data.AssetClassPath!=UStaticMesh::StaticClass()->GetClassPathName() ||
                Data.GetObjectPathString()!=Path) return false;
            Meshes.Add(Path);
        }
        if (bGame)
        {
            Blueprint=Field(Doc,TEXT("blueprint"));
            const FDoc *Physics=nullptr,*Proxy=nullptr,*Surface=nullptr;
            double Version=0;
            if (Meshes.Num()!=1 || Meshes[0]!=Base+TEXT("/SM_")+Stem+TEXT(".SM_")+Stem ||
                Blueprint!=Base+TEXT("/BP_")+Stem+TEXT(".BP_")+Stem ||
                !Doc->TryGetObjectField(TEXT("physics"),Physics) || !Physics || !Physics->IsValid() ||
                !(*Physics)->TryGetNumberField(TEXT("schema"),Version) || Version!=1 ||
                !(*Physics)->TryGetNumberField(TEXT("mass_kg"),MassKg) || !FMath::IsFinite(MassKg) ||
                MassKg<0.001 || MassKg>1000000 ||
                !(*Physics)->TryGetObjectField(TEXT("surface"),Surface) || !Surface || !Surface->IsValid() ||
                !(*Surface)->TryGetNumberField(TEXT("friction"),DynamicFriction) ||
                !(*Surface)->TryGetNumberField(TEXT("static_friction"),StaticFriction) ||
                !(*Surface)->TryGetNumberField(TEXT("restitution"),Restitution) ||
                !FMath::IsFinite(DynamicFriction) || DynamicFriction<0 || DynamicFriction>10 ||
                !FMath::IsFinite(StaticFriction) || StaticFriction<0 || StaticFriction>10 ||
                !FMath::IsFinite(Restitution) || Restitution<0 || Restitution>1 ||
                !(*Physics)->TryGetObjectField(TEXT("proxy"),Proxy) || !Proxy || !Proxy->IsValid() ||
                !(*Proxy)->TryGetNumberField(TEXT("shapes"),ShapeCount) || (ShapeCount!=1 && ShapeCount!=24))
                return false;
            const auto Data=Registry->GetAssetByObjectPath(FSoftObjectPath(Blueprint));
            if (!Data.IsValid() || Data.AssetClassPath!=UBlueprint::StaticClass()->GetClassPathName() ||
                Data.GetObjectPathString()!=Blueprint ||
                !FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Blueprint))) return false;
            // Moving or deleting a dependency must not leave a valid-looking
            // drag handle for a broken Blueprint.
            if (!Doc->TryGetArrayField(TEXT("assets"),Items) || Items->Num()!=7) return false;
            TSet<FString> ExpectedAssets{Blueprint,Meshes[0]};
            const auto Exists=[&](const FString& Leaf,const TCHAR* Class)
            {
                const FString File=Base/Leaf;
                const FString Path=File+TEXT(".")+Leaf;
                if (!FPackageName::DoesPackageExist(File)) return false;
                const FAssetData Found=Registry->GetAssetByObjectPath(FSoftObjectPath(Path));
                ExpectedAssets.Add(Path);
                return Found.IsValid() && Found.GetObjectPathString()==Path &&
                    Found.AssetClassPath.ToString()==Class;
            };
            if (!Exists(TEXT("M_")+Stem,TEXT("/Script/Engine.Material")) ||
                !Exists(TEXT("PM_")+Stem,TEXT("/Script/PhysicsCore.PhysicalMaterial"))) return false;
            for (const TCHAR* Suffix:{TEXT("_BaseColor"),TEXT("_Normal"),TEXT("_ORM")})
                if (!Exists(TEXT("T_")+Stem+Suffix,TEXT("/Script/Engine.Texture2D"))) return false;
            for (const auto& Entry:*Items)
            {
                FString Path;
                if (!Entry || !Entry->TryGetString(Path) || !ExpectedAssets.Remove(Path)) return false;
            }
        }
        if (!Object.IsEmpty() && !Meshes.Contains(Object) && Object!=Blueprint) return false;
        const auto SingleLine=[](const FString& S){
            if (S.IsEmpty() || S.Len()>2048) return false;
            for (TCHAR C:S) if (C<' ' || C==127 || C==0x2028 || C==0x2029) return false;
            return true;
        };
        const FString Author=Field(Doc,TEXT("author")), Changes=Field(Doc,TEXT("changes"));
        if (!SingleLine(Author) || !SingleLine(Changes)) return false;
        Text=Name+TEXT(" — NVIDIA / ")+Author+TEXT("\n")+Pin+TEXT("\n")+Url+
            TEXT("\n")+License+TEXT(" ")+Legal+TEXT("\n")+Changes;
        return true;
    }

    void Open() const { FPlatformProcess::LaunchURL(*Url,nullptr,nullptr); }
    void Copy() const { FPlatformApplicationMisc::ClipboardCopy(*Text); }
};

static void CreditAction(const FString& Base, const FString& Object, bool bCopy)
{
    FCredit C;
    const bool Valid=C.Load(Base,Object);
    if (Valid && !bCopy) { C.Open(); return; }
    if (Valid) C.Copy();
    FNotificationInfo Info(UI(Valid ? TEXT("Attribution copied.") : TEXT("Invalid attribution record. Check project files.")));
    Info.ExpireDuration=3.f;
    FSlateNotificationManager::Get().AddNotification(Info);
}

static void AddCreditActions(FToolMenuSection& Menu)
{
    const auto* Context=Menu.FindContext<UContentBrowserAssetContextMenuContext>();
    if (!Context || Context->SelectedAssets.Num()!=1) return;
    const auto& Asset=Context->SelectedAssets[0];
    const FString Object=Asset.GetObjectPathString();
    if (!Object.StartsWith(TEXT("/Game/SimReady/")) ||
        (Asset.AssetClassPath!=UStaticMesh::StaticClass()->GetClassPathName() &&
         Asset.AssetClassPath!=UBlueprint::StaticClass()->GetClassPathName())) return;
    FString Folder,Rest;
    if (!Object.Mid(15).Split(TEXT("/"),&Folder,&Rest)) return;
    FString Base=TEXT("/Game/SimReady/")+Folder;
    if (Rest.StartsWith(TEXT("GameReady/"))) Base+=TEXT("/GameReady");
    FCredit Credit;
    if (!Credit.Load(Base,Object)) return;
    const auto Tooltip=FText::AsCultureInvariant(Credit.Text);
    Menu.AddMenuEntry("SimReadyOriginal",FText::Format(UI(TEXT("SimReady source · {0}")),
        FText::AsCultureInvariant(Credit.Revision.Left(12))),Tooltip,FSlateIcon(),
        FUIAction(FExecuteAction::CreateLambda([Base,Object](){ CreditAction(Base,Object,false); })));
    Menu.AddMenuEntry("SimReadyCredit",UI(TEXT("Copy attribution")),Tooltip,FSlateIcon(),
        FUIAction(FExecuteAction::CreateLambda([Base,Object](){ CreditAction(Base,Object,true); })));
}

// The operation only produces intent. A cancelled drag has no effecting
// button and a drop over another widget never starts a transfer.
class FRemoteDrag final : public FDragDropOperation
{
public:
    DRAG_DROP_OPERATOR_TYPE(FRemoteDrag,FDragDropOperation)
    FString Name;
    TFunction<void(FVector2D)> Commit;
    void Init() { Construct(); }
    TSharedPtr<SWidget> GetDefaultDecorator() const override
    {
        return SNew(SBorder).Padding(10)[Label(Name,11,Accent)];
    }
    void OnDrop(bool bHandled,const FPointerEvent& Event) override
    {
        FDragDropOperation::OnDrop(bHandled,Event);
        if (!bHandled && Event.GetEffectingButton()==EKeys::LeftMouseButton && Commit)
            Commit(Event.GetScreenSpacePosition());
    }
};

// The pending marker is Slate-only. There is no actor to delete on cancellation.
struct FPendingDrop
{
    TWeakPtr<SEditorViewport> View;
    TWeakObjectPtr<ULevel> Level;
    FVector Origin;
    FRotator Rotation;
    float Fov=0;
    FIntPoint Point,Size;
    TSharedPtr<SWidget> Marker;
    TSharedPtr<STextBlock> Progress;

    ~FPendingDrop()
    {
        if (auto Target=View.Pin(); Target && Marker) Target->RemoveOverlayWidget(Marker.ToSharedRef());
    }
    bool Begin(FVector2D Position)
    {
        auto* Client=GCurrentLevelEditingViewportClient;
        if (!GEditor || GEditor->PlayWorld || !Client || !Client->IsPerspective() || !Client->Viewport) return false;
        auto Target=Client->GetEditorViewportWidget();
        auto* World=GEditor->GetEditorWorldContext().World();
        if (!World || Client->GetWorld()!=World || !Target || !Target->GetSceneViewport() ||
            !World->GetCurrentLevel() || FLevelUtils::IsLevelLocked(World->GetCurrentLevel())) return false;
        auto Surface=Target->GetSceneViewport()->GetViewportWidget().Pin();
        auto& Slate=FSlateApplication::Get();
        auto Path=Slate.LocateWindowUnderMouse(Position,Slate.GetInteractiveTopLevelWindows());
        if (!Surface || !Path.ContainsWidget(Surface.Get())) return false;
        const FGeometry& Geo=Surface->GetTickSpaceGeometry();
        const FVector2D Local=Geo.AbsoluteToLocal(Position);
        Size=Client->Viewport->GetSizeXY();
        Point=FVector2f(Local*UE::Slate::Viewport::GetViewportLocalToPixelScale(Geo,FVector2D(Size))).IntPoint();
        if (Point.X<0 || Point.Y<0 || Point.X>=Size.X || Point.Y>=Size.Y) return false;
        View=Target;
        Level=World->GetCurrentLevel();
        Origin=Client->GetViewLocation();
        Rotation=Client->GetViewRotation();
        Fov=Client->ViewFOV;
        Marker=SNew(SBox).Visibility(EVisibility::HitTestInvisible)
            .Padding(FMargin(float(Local.X),float(Local.Y),0,0)).HAlign(HAlign_Left).VAlign(VAlign_Top)
            [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                .BorderBackgroundColor(FLinearColor(0.018f,0.025f,0.027f,0.94f)).Padding(8)
                [SAssignNew(Progress,STextBlock).ColorAndOpacity(Accent).AutoWrapText(true)]];
        Target->AddOverlayWidget(Marker.ToSharedRef());
        UE_LOG(LogSimReady,Display,TEXT("Remote drop queued pixel=%s"),*Point.ToString());
        return true;
    }
    bool Valid() const
    {
        auto* C=GCurrentLevelEditingViewportClient;
        return GEditor && !GEditor->PlayWorld && C && C->IsPerspective() && C->Viewport && View.IsValid() &&
            View.Pin()==C->GetEditorViewportWidget() && Level.IsValid() && C->GetWorld() &&
            GEditor->GetEditorWorldContext().World()==C->GetWorld() && C->GetWorld()->GetCurrentLevel()==Level.Get() &&
            !FLevelUtils::IsLevelLocked(Level.Get()) && Origin.Equals(C->GetViewLocation()) &&
            Rotation.Equals(C->GetViewRotation()) && FMath::IsNearlyEqual(Fov,C->ViewFOV) && Size==C->Viewport->GetSizeXY();
    }
    bool Place(const FString& Object)
    {
        if (!Valid()) return false;
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Object);
        if (!Mesh || !Valid()) return false;
        auto* Client=GCurrentLevelEditingViewportClient;
        if (!Client->CanDropObjectsAtCoordinates(Point.X,Point.Y,FAssetData(Mesh)).bCanDrop) return false;
        TArray<UObject*> Objects{Mesh};
        TArray<FTypedElementHandle> Created;
        return Client->DropObjectsAtCoordinates(Point.X,Point.Y,Objects,Created) && Created.Num()==1;
    }
};

struct FCard
{
    FDoc Info;
    TWeakPtr<SBox> Slot;
    bool Resolved() const { return Info.IsValid() && Info->HasField(TEXT("allowed")); }
    FString Get(const TCHAR* Key) const { return Field(Info, Key); }
    FString Pin() const { return Get(TEXT("pin")); }
    bool Allowed() const { bool V=false; return Resolved() && Info->TryGetBoolField(TEXT("allowed"),V) && V; }

    FString Path() const
    {
        FString Name = Get(TEXT("name")).Left(30);
        for (TCHAR& C : Name) if (!FChar::IsAlnum(C)) C = '_';
        return TEXT("/Game/SimReady/") + Name + TEXT("_") + Get(TEXT("key"));
    }

    FString Receipt() const
    {
        return FPaths::ProjectContentDir() / Path().Mid(6) / TEXT("Attribution.json");
    }

    FText State() const
    {
        if (Info->HasField(TEXT("invalid_receipt"))) return UI(TEXT("Check project files"));
        if (Info->HasField(TEXT("imported"))) return UI(TEXT("In project"));
        bool Cached = false;
        Info->TryGetBoolField(TEXT("cached"), Cached);
        return UI(Cached ? TEXT("On SSD") : TEXT("Remote"));
    }

};
using FItem = TSharedPtr<FCard>;


class SDragMesh final : public SCompoundWidget
{
    FString MeshPath,Base;
public:
    SLATE_BEGIN_ARGS(SDragMesh){}
    SLATE_ARGUMENT(FString,Object)
    SLATE_ARGUMENT(FString,PackageBase)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args)
    {
        MeshPath=Args._Object;
        Base=Args._PackageBase;
        ChildSlot[SNew(SButton).ContentPadding(10).AllowDragDrop(true)
            .OnSlateButtonDragDetected(this,&SDragMesh::OnDragDetected)
            [Label(FText::Format(UI(Base.EndsWith(TEXT("/GameReady"))?TEXT("Drag physics Blueprint\n{0}"):
                TEXT("Drag to viewport\n{0}")),FText::AsCultureInvariant(FPaths::GetBaseFilename(MeshPath))),10,Accent)]];
    }
    FReply OnDragDetected(const FGeometry&, const FPointerEvent&) override
    {
        FCredit Current;
        if (GEditor && !GEditor->PlayWorld && Current.Load(Base,MeshPath))
        {
            UObject* Asset=Current.Blueprint==MeshPath ? static_cast<UObject*>(LoadObject<UBlueprint>(nullptr,*MeshPath))
                : static_cast<UObject*>(LoadObject<UStaticMesh>(nullptr,*MeshPath));
            if (Asset) return FReply::Handled().BeginDragDrop(FAssetDragDropOp::New(FAssetData(Asset)));
        }
        return FReply::Unhandled();
    }
};

class SBrowser final : public SCompoundWidget, public FSelfRegisteringEditorUndoClient
{
    TUniquePtr<IProvider> Provider = MakeUnique<FPublicCatalog>();
    TSharedPtr<SSearchBox> Query;
    TSharedPtr<SEditableTextBox> Cache;
    TSharedPtr<SResultTiles<FItem>> Grid;
    TSharedPtr<SVerticalBox> Details;
    TSharedPtr<SScrollBox> DetailScroll;
    FGridPictures Pictures;
    TUniquePtr<IProvider> BrowserIO = MakeUnique<FPublicCatalog>();
    TSharedPtr<STextBlock> Status;
    TArray<FOption> Categories, Licenses;
    FString Category, License;
    TArray<FString> Stars;
    TArray<FItem> Index, Cards;
    TMap<FString,FItem> InFlight;
    FItem Selection;
    bool bBusy=false, bFetch=false, bFavorites=false, bGameAssets=false;
    bool bIndexing=false, bPaused=false, bPumping=false, bPrefetch=false;
    bool bShowStatus=true, bHolding=false, bReadAll=false;
    int32 BatchErrors=0;
    int32 Resolved=0, Errors=0, Advances=0, MaxChecked=0, Zoom=1;
    int32 LastFirst=0, LastVisible=0, LastBatch=0;
    double ChangedAt=0, NextPoll=0;
    FString ActiveCache;

    TUniquePtr<FPendingDrop> Pending;
    bool bUsage=false;
    uint64 Job=0;
    FString Folder;
    TSharedPtr<STextBlock> Usage;

    void CancelDrop()
    {
        if (!Pending) return;
        Stop();
        Say(TEXT("Placement canceled. Drag again in the active level."));
    }
    void PostUndo(bool) override { CancelDrop(); }
    void PostRedo(bool) override { CancelDrop(); }

    FReply StartDrag(FItem Item)
    {
        if (bBusy || !GEditor || GEditor->PlayWorld || !Item->Allowed()) return FReply::Unhandled();
        if (FPaths::FileExists(Item->Receipt()))
        {
            FCredit C;
            if (C.Load(Item->Path()) && C.Pin==Item->Pin() && C.Meshes.Num()==1)
                if (auto* Mesh=LoadObject<UStaticMesh>(nullptr,*C.Meshes[0]))
                    return FReply::Handled().BeginDragDrop(FAssetDragDropOp::New(FAssetData(Mesh)));
            Show(Item);
            Say(TEXT("Check the receipt and choose a single mesh."));
            return FReply::Handled();
        }
        auto Op=MakeShared<FRemoteDrag>();
        Op->Name=Item->Get(TEXT("name"))+TEXT("  /  ")+Item->Get(TEXT("license"));
        TWeakPtr<SBrowser> Owner=SharedThis(this);
        Op->Commit=[Owner,Item](FVector2D P){
            auto Self=Owner.Pin();
            if (!Self || Self->bBusy || !Self->Cards.Contains(Item) || FPaths::FileExists(Item->Receipt())) return;
            auto Request=MakeUnique<FPendingDrop>();
            if (!Request->Begin(P)) { Self->Say(TEXT("Drop in the active perspective viewport.")); return; }
            Self->Show(Item);
            Self->Pending=MoveTemp(Request);
            Self->Fetch();
        };
        Op->Init();
        return FReply::Handled().BeginDragDrop(Op);
    }

    void Measure()
    {
        if (bBusy || bIndexing) return;
        Folder.Empty();
        Usage->SetText(UI(TEXT("Measuring…")));
        Launch(MakeShared<FJsonObject>(),false,true);
    }

    bool bDetails=false, bCache=false;
    bool Compact() const { return GetCachedGeometry().GetLocalSize().X<525; }

    // Each editor control has a single owner at a time. Reflow only on a layout
    // transition. The result view, selection, preview jobs and scroll stay live.
    struct FControl
    {
        TSharedRef<SWidget> Widget;
        TSharedRef<SBox> Top, Side;
    };
    TArray<FControl> Controls;
    FControl Control(TSharedRef<SWidget> Widget)
    {
        FControl Pair{Widget,SNew(SBox)[Widget],SNew(SBox)};
        Controls.Add(Pair);
        return Pair;
    }

    static constexpr float MinSide=232.f, DefaultSide=276.f, MaxSide=520.f, MinResults=540.f;
    static constexpr float Padding=7.f, Handle=3.f;
    FSplitterStyle DividerStyle;
    float SideWidth=DefaultSide;
    bool bSide=false;
    float AvailableSide() const
    {
        const float Space=GetCachedGeometry().GetLocalSize().X-2*Padding-Handle-MinResults;
        return FMath::Clamp(Space,MinSide,MaxSide);
    }

    virtual void Tick(const FGeometry& Geometry,const double Now,const float Delta) override
    {
        SCompoundWidget::Tick(Geometry,Now,Delta);
        const auto Size=Geometry.GetLocalSize();
        // Slate units are already DPI-adjusted. Leave tall, medium-width tabs
        // their full row width and prefer the sidebar in shallow bottom docks.
        const bool Wide=Size.X>=1280.f || (Size.X>=880.f && Size.X>=1.6f*Size.Y);
        if (Wide==bSide || Size.X<=0 || Size.Y<=0) return;
        bSide=Wide;
        for (const FControl& C:Controls)
        {
            (Wide ? C.Top : C.Side)->SetContent(SNullWidget::NullWidget);
            (Wide ? C.Side : C.Top)->SetContent(C.Widget);
        }
        Grid->SetItemHeight(CardHeight());
        Grid->RequestListRefresh();
        Invalidate(EInvalidateWidgetReason::Layout);
        Wake();
    }

    void Say(const FString& Message) { Say(UI(Message)); }
    void Say(const FText& Message)
    {
        Status->SetText(Message);
        if (Pending) Pending->Progress->SetText(Message);
        UE_LOG(LogSimReady, Display, TEXT("%s"), *Message.ToString());
    }

    TSharedRef<SWidget> Filter(TArray<FOption>& Options, FString& Which)
    {
        Which = *Options[0];
        return SNew(SComboBox<FOption>).OptionsSource(&Options).InitiallySelectedItem(Options[0])
            .OnGenerateWidget_Lambda([](FOption Row){ return SNew(STextBlock).Text(UI(*Row)); })
            .OnSelectionChanged_Lambda([this,&Which](FOption Row,ESelectInfo::Type){
                if (Row) { Which=*Row; Search(); }
            })[ SNew(STextBlock).ToolTipText_Lambda([&Which](){return UI(Which);})
                .Text_Lambda([this,&Which](){
                    if (Compact())
                    {
                        if (Which==TEXT("All categories")) return UI(TEXT("Category"));
                        if (Which==TEXT("All licenses")) return UI(TEXT("License"));
                        if (Which==TEXT("Eligible")) return UI(TEXT("Allowed"));
                        if (Which==TEXT("Blocked")) return UI(TEXT("Restricted"));
                    }
                    return UI(Which);
                }) ];
    }

    void Wake()
    {
        if (bPumping) return;
        bPumping=true;
        RegisterActiveTimer(.035f,FWidgetActiveTimerDelegate::CreateSP(this,&SBrowser::Pump));
    }

    void EndWindow()
    {
        BrowserIO->Close();
        bIndexing=false;
        InFlight.Reset();
        LastBatch=BatchErrors=0;
    }

    void Stop()
    {
        ++Job;
        if (bUsage && Folder.IsEmpty() && Usage) Usage->SetText(FText::GetEmpty());
        Pending.Reset();
        Provider->Close();
        bBusy=false;
        Wake();
    }

    void Launch(TSharedRef<FJsonObject> Request, bool Fetch, bool MeasureSize=false, bool GameAssets=false)
    {
        if (bIndexing) return;
        EndWindow(); // Foreground operations always have priority over look-ahead.
        Provider->Close();
        bShowStatus=false;
        bUsage=MeasureSize;
        bFetch=Fetch;
        bGameAssets=GameAssets;
        if (!bUsage && !Folder.IsEmpty()) Usage->SetText(UI(TEXT("Measure to refresh")));
        Request->SetStringField(TEXT("cache"), Cache->GetText().ToString().TrimStartAndEnd());
        Request->SetStringField(TEXT("action"), MeasureSize ? TEXT("usage") : TEXT("fetch"));
        bBusy=Provider->Start(Request);
        if (!bBusy) { Stop(); Say(TEXT("Could not start UE Python. Check installation and Saved folder.")); return; }
        Say(MeasureSize ? TEXT("Measuring…") : TEXT("Verifying package and downloading selected files..."));
        RegisterActiveTimer(0.25f,FWidgetActiveTimerDelegate::CreateSP(this,&SBrowser::Poll,++Job));
    }

    float CardWidth() const { return Zoom==0 ? 118.f : Zoom==1 ? 148.f : 190.f; }
    // Keep the preview, name and license at their original sizes. In a bottom
    // dock, reclaim unused space below the license instead of shrinking the art.
    float CardHeight() const { return CardWidth()*.75f+(bSide?42.f:58.f); }
    bool Filtering() const { return License!=*Licenses[0]; }
    bool Passes(const FItem& Item) const
    {
        if (License==*Licenses[1]) return Item->Allowed();
        if (License==*Licenses[2]) return !Item->Allowed();
        return !Filtering() || Item->Get(TEXT("license"))==License;
    }
    void ResizeCards(int32 NewZoom)
    {
        if (Zoom==NewZoom) return;
        Zoom=NewZoom;
        GConfig->SetInt(Section,TEXT("GridZoom"),Zoom,GEditorPerProjectIni);
        Grid->SetItemWidth(CardWidth());
        Grid->SetItemHeight(CardHeight());
        Grid->RebuildList();
        ChangedAt=FPlatformTime::Seconds();
        Wake();
    }

    void Search(bool Refresh=false)
    {
        if (bBusy) return;
        EndWindow();
        Pictures.Reset();
        Index.Reset();
        Cards.Reset();
        Selection.Reset();
        Details->ClearChildren();
        Grid->ScrollToTop();
        Grid->RequestListRefresh();
        bDetails=bPaused=bHolding=bReadAll=false;
        bShowStatus=true;
        Errors=Resolved=Advances=LastFirst=LastVisible=0;
        MaxChecked=64;
        ActiveCache=Cache->GetText().ToString().TrimStartAndEnd();
        auto Req=MakeShared<FJsonObject>();
        Req->SetStringField(TEXT("cache"),ActiveCache);
        Req->SetStringField(TEXT("action"),TEXT("index"));
        Req->SetStringField(TEXT("query"), Query->GetText().ToString());
        Req->SetBoolField(TEXT("refresh"),Refresh);
        Req->SetStringField(TEXT("category"),Category==*Categories[0] ? FString() : Category);
        if (bFavorites)
        {
            TArray<TSharedPtr<FJsonValue>> Values;
            for (auto& Star:Stars) Values.Add(MakeShared<FJsonValueString>(Star));
            Req->SetArrayField(TEXT("favorites"),Values);
        }
        bIndexing=BrowserIO->Start(Req);
        if (!bIndexing)
        {
            bPaused=true;
            Say(TEXT("Could not start UE Python. Check installation and Saved folder."));
            return;
        }
        Say(TEXT("Loading catalog…"));
        NextPoll=0;
        Wake();
    }

    void StreamError(const FString& Error)
    {
        EndWindow();
        bPaused=true;
        Say(Error.IsEmpty()?TEXT("Provider stopped or incompatible. Retry."):Error);
    }

    FText Counter() const
    {
        if (bIndexing || (Index.IsEmpty() && bPaused)) return FText::GetEmpty();
        const int32 N=Cards.Num();
        if (Filtering() && Advances<Index.Num())
            return FText::Format(UI(TEXT("{0} shown  ·  {1} / {2} checked")),N,Advances,Index.Num());
        return N==1 ? UI(TEXT("1 match")) : FText::Format(UI(TEXT("{0} matches")),N);
    }

    void UpdateStatus()
    {
        if (bBusy || bPaused || !bShowStatus || bIndexing) return;
        FText Message;
        if (bHolding) Message=UI(TEXT("Scan paused. Check more results or narrow your search."));
        else if (Index.IsEmpty() || (Cards.IsEmpty() && Advances==Index.Num()))
            Message=UI(TEXT("No matches. Change your search or filters."));
        else if (bReadAll && Resolved==Index.Num())
            Message=FText::Format(UI(TEXT("Preview scan complete · {0} checked")),Resolved);
        else if (bReadAll && bPrefetch && !InFlight.IsEmpty())
            Message=FText::Format(UI(TEXT("Preparing previews · {0} / {1}")),Resolved,Index.Num());
        else if (!InFlight.IsEmpty() && Filtering())
            Message=UI(TEXT("Checking licenses…"));
        else if (!InFlight.IsEmpty())
            Message=UI(bPrefetch?TEXT("Loading upcoming previews…"):TEXT("Loading visible previews…"));
        else Message=UI(TEXT("Scroll to browse · Select for details"));
        if (Errors) Message=FText::Format(UI(TEXT("{0}  ·  {1} errors")),Message,Errors);
        Status->SetText(Message);
    }

    void Reveal(const FItem& Item)
    {
        if (auto Box=Item->Slot.Pin()) Box->SetContent(TileContent(Item));
        if (Selection==Item && bDetails) Show(Item);
    }

    void AcceptIndex(const TArray<TSharedPtr<FJsonValue>>& Values)
    {
        Index.Reserve(Values.Num());
        for (const auto& Value:Values)
        {
            FItem Item=MakeShared<FCard>();
            Item->Info=Value->AsObject();
            if (Item->Pin().IsEmpty() || Item->Get(TEXT("name")).IsEmpty())
            { Index.Reset(); StreamError(TEXT("Index format changed")); return; }
            Index.Add(Item);
        }
        if (!Filtering()) Cards=Index;
        EndWindow();
        Grid->RequestListRefresh();
        if (!Cards.IsEmpty() && (Cards.Num()==1 || (Cards.Num()==2 && !Compact()))) Show(Cards[0]);
        UE_LOG(LogSimReady,Display,TEXT("Grid index=%d filtered=%d"),Index.Num(),int(Filtering()));
        UpdateStatus();
    }

    void AcceptWindow(const TArray<TSharedPtr<FJsonValue>>& Values)
    {
        if (Values.Num()<=LastBatch) return;
        for (int32 I=LastBatch; I<Values.Num(); ++I)
        {
            auto Info=Values[I]->AsObject();
            FItem Item=InFlight.FindRef(Field(Info,TEXT("pin")));
            bool Allowed=false;
            if (!Item || Item->Resolved() || !Info->TryGetBoolField(TEXT("allowed"),Allowed))
            { StreamError(TEXT("Provider stopped or incompatible. Retry.")); return; }
            Item->Info=Info;
            if (FPaths::FileExists(Item->Receipt())) Info->SetBoolField(TEXT("imported"),true);
            if (Info->HasField(TEXT("error")) || Info->HasField(TEXT("preview_error")))
            {
                ++Errors;
                ++BatchErrors;
            }
            ++Resolved;
            Reveal(Item);
        }
        LastBatch=Values.Num();
        if (Filtering())
        {
            // Use a contiguous verified prefix to keep the ordering stable as parallel requests finish.
            const int32 Previous=Cards.Num();
            while (Advances<Index.Num() && Index[Advances]->Resolved())
            {
                const auto& Item=Index[Advances++];
                if (Passes(Item))
                {
                    Cards.Add(Item);
                    MaxChecked=Advances+64;
                }
            }
            if (Previous!=Cards.Num())
            {
                Grid->RequestListRefresh();
                if (!Previous && Index.Num()==1) Show(Cards[0]);
            }
        }
        UpdateStatus();
    }

    void CheckWorker()
    {
        const bool Running=BrowserIO->Running();
        if (bIndexing && Running) return;
        const FDoc Result=BrowserIO->Result();
        if (!Result && Running) return;
        const TArray<TSharedPtr<FJsonValue>>* Items=nullptr;
        int32 Schema=0;
        if (!Result || !Result->TryGetNumberField(TEXT("schema"),Schema) || Schema!=1 ||
            !Result->TryGetArrayField(TEXT("items"),Items))
        { StreamError(Field(Result,TEXT("error"))); return; }
        if (bIndexing) { AcceptIndex(*Items); return; }
        AcceptWindow(*Items);
        if (Running || bPaused) return;
        bool Complete=false;
        if (LastBatch!=InFlight.Num() || !Result->TryGetBoolField(TEXT("complete"),Complete) || !Complete)
        { StreamError(TEXT("Provider stopped or incompatible. Retry.")); return; }
        if (bReadAll && BatchErrors>=6)
        {
            bReadAll=false;
            StreamError(TEXT("Too many preview errors. Resume to load nearby cards."));
            return;
        }
        EndWindow();
        UpdateStatus();
    }

    FReply ToggleReadAll()
    {
        // Only applies to the current result set. Never persist a bulk network choice.
        if (bBusy || bIndexing || Resolved>=Index.Num()) return FReply::Handled();
        const int32 Remaining=Index.Num()-Resolved;
        if (!bReadAll && Remaining>128)
        {
            const FText Warning=FText::Format(UI(TEXT("Load previews for up to {0} more results? This may use substantial data and disk space. No models will be downloaded.")),Remaining);
            if (FMessageDialog::Open(EAppMsgType::YesNo,EAppReturnType::No,Warning,UI(TEXT("Load all previews")))!=EAppReturnType::Yes)
                return FReply::Handled();
        }
        bReadAll=!bReadAll;
        if (!bReadAll && bPrefetch) EndWindow();
        if (bReadAll) bHolding=bPaused=false;
        else MaxChecked=Advances+64;
        bShowStatus=true;
        UpdateStatus();
        Wake();
        UE_LOG(LogSimReady,Display,TEXT("Grid fill=%d resolved=%d total=%d"),int(bReadAll),Resolved,Index.Num());
        return FReply::Handled();
    }

    bool PlanWindow(double Now)
    {
        if (Index.IsEmpty() || bBusy || bPaused || bHolding) return false;
        if (Resolved==Index.Num() && InFlight.IsEmpty()) return false;
        if (Grid->GetCachedGeometry().GetLocalSize().Y<1 && !(Compact() && bDetails)) return true;
        const bool Hidden=Compact() && bDetails;
        const int32 First=Grid->First(), Count=FMath::Max(1,Grid->Capacity());
        const int32 End=First+Count;
        const int32 Ahead=FMath::Clamp(Count+Grid->Columns(),4,40);
        if (LastFirst!=First || LastVisible!=Count)
        {
            ChangedAt=Now;
            LastFirst=First;
            LastVisible=Count;
            bShowStatus=true;
        }
        TArray<FItem> Want;
        const auto Add=[&Want](const FItem& Item)
        {
            if (Want.Num()<16 && Item && !Item->Resolved()) Want.AddUnique(Item);
        };
        if (bDetails) Add(Selection);
        if (!Hidden)
            for (int32 I=First; I<FMath::Min(End,Cards.Num()) && Want.Num()<16; ++I) Add(Cards[I]);
        const bool Foreground=!Want.IsEmpty();
        if (!InFlight.IsEmpty())
        {
            const bool Focus=bDetails && Selection && !Selection->Resolved() && !InFlight.Contains(Selection->Pin());
            const bool Stale=Foreground && !Want.ContainsByPredicate([this](const FItem& I){return InFlight.Contains(I->Pin());});
            if (!Focus && (!Stale || Now-ChangedAt<.10))
            {
                if (bPrefetch && Foreground) { bPrefetch=false; UpdateStatus(); }
                return true;
            }
            // Scrollbar jumps must not queue behind off-screen downloads.
            EndWindow();
        }
        if (Now-ChangedAt<.10 && First>0) return true;
        if (!Foreground && (!Hidden || bReadAll))
        {
            if (Filtering())
            {
                if ((!bReadAll && Cards.Num()>=End+Ahead) || Advances>=Index.Num()) return false;
                if (!bReadAll && Advances>=MaxChecked)
                {
                    bHolding=true;
                    UpdateStatus();
                    return false;
                }
                // Even a narrow, filtered view should fill its visible rows before reading ahead.
                const int32 Target=Cards.Num()<End ? End : (bReadAll ? Cards.Num()+16 : End+Ahead);
                const int32 Available=FMath::Min(Target-Cards.Num(),16);
                const int32 Limit=bReadAll ? Index.Num() : FMath::Min(Index.Num(),MaxChecked);
                for (int32 I=Advances; I<Limit && Want.Num()<Available; ++I) Add(Index[I]);
            }
            else
            {
                const int32 Limit=bReadAll ? Cards.Num() : FMath::Min(End+Ahead,Cards.Num());
                for (int32 I=End; I<Limit && Want.Num()<16; ++I) Add(Cards[I]);
                // A jump can leave gaps above the viewport. Finish those last.
                if (bReadAll)
                    for (int32 I=0; I<FMath::Min(End,Cards.Num()) && Want.Num()<16; ++I) Add(Cards[I]);
            }
        }
        if (Want.IsEmpty()) return false;
        bPrefetch=!Foreground && (!Filtering() || Cards.Num()>=End);
        auto Request=MakeShared<FJsonObject>();
        TArray<TSharedPtr<FJsonValue>> Pins;
        for (const auto& Item:Want)
        {
            InFlight.Add(Item->Pin(),Item);
            Pins.Add(MakeShared<FJsonValueString>(Item->Pin()));
        }
        Request->SetStringField(TEXT("action"),TEXT("previews"));
        Request->SetStringField(TEXT("cache"),ActiveCache);
        Request->SetStringField(TEXT("license_filter"),Filtering()?License:FString());
        Request->SetArrayField(TEXT("pins"),Pins);
        if (!BrowserIO->Start(Request))
        {
            StreamError(TEXT("Could not start UE Python. Check installation and Saved folder."));
            return false;
        }
        UE_LOG(LogSimReady,Verbose,TEXT("Grid first=%d visible=%d cols=%d ahead=%d request=%d resolved=%d pictures=%d"),
            First,Count,Grid->Columns(),int(bPrefetch),Want.Num(),Resolved,Pictures.Count());
        UpdateStatus();
        return true;
    }

    EActiveTimerReturnType Pump(double, float)
    {
        Pictures.Pump();
        const double Now=FPlatformTime::Seconds();
        if (!bBusy && !bPaused && Now>=NextPoll)
        {
            NextPoll=Now+.07;
            if (bIndexing || !InFlight.IsEmpty()) CheckWorker();
        }
        const bool More=bIndexing || PlanWindow(Now);
        if (More || Pictures.Busy()) return EActiveTimerReturnType::Continue;
        bPumping=false;
        return EActiveTimerReturnType::Stop;
    }

    void PauseOrResume()
    {
        if (bBusy) { Stop(); Say(TEXT("Canceled. Verified files retained for retry.")); return; }
        if (bPaused || bHolding)
        {
            if (Index.IsEmpty()) { Search(); return; }
            if (bHolding) MaxChecked=Advances+64;
            bHolding=bPaused=false;
            bShowStatus=true;
            UpdateStatus();
            Wake();
            return;
        }
        EndWindow();
        bPaused=true;
        Say(TEXT("Previews paused. Already loaded items are available."));
    }

    void Fetch(bool bPrepareGame=false)
    {
        if (bBusy || !Selection || !Selection->Allowed() ||
            FPaths::FileExists(Selection->Receipt())!=bPrepareGame) return;
        FCredit Credit;
        if (bPrepareGame && (Pending || !Credit.Load(Selection->Path()) ||
            Credit.Pin!=Selection->Pin() || Credit.Meshes.Num()!=1)) return;
        auto Req=MakeShared<FJsonObject>();
        Req->SetStringField(TEXT("pin"),Selection->Pin());
        Launch(Req,true,false,bPrepareGame);
    }

    void Import(FDoc Result)
    {
        if (!Selection || Field(Result,TEXT("pin"))!=Selection->Pin() || !GEditor || GEditor->PlayWorld)
        { Say(TEXT("Selection changed or PIE active. Retry in editor mode.")); return; }
        if (FPaths::FileExists(Selection->Receipt())!=bGameAssets) { Show(Selection); return; }
        FCredit Existing;
        if (bGameAssets && (!Existing.Load(Selection->Path()) || Existing.Pin!=Selection->Pin() ||
            FPaths::DirectoryExists(FPaths::GetPath(Selection->Receipt())/TEXT("GameReady"))))
        { Say(TEXT("Check project files")); return; }
        IPythonScriptPlugin* Python = IPythonScriptPlugin::Get();
        if (!Python || !Python->IsPythonInitialized())
        { Say(TEXT("Enable Python Editor Script Plugin, then retry.")); return; }
        const auto Literal=[](FString Value) {
            return TEXT("'") + Value.Replace(TEXT("\\"),TEXT("/")).Replace(TEXT("'"),TEXT("\\'")) + TEXT("'");
        };
        const FString Command = FString::Printf(
            TEXT("__import__('runpy').run_path(%s)['execute'](%s,%s)"),
            *Literal(Script(bGameAssets?TEXT("game_assets.py"):TEXT("import_asset.py"))),
            *Literal(Provider->ResponsePath()), *Literal(Selection->Path()));
        Say(bGameAssets?TEXT("Checking USD physics and preparing game assets..."):TEXT("Checking USD layers and importing static assets..."));
        const FString Receipt=FPaths::ConvertRelativePathToFull(bGameAssets?
            FPaths::GetPath(Selection->Receipt())/TEXT("GameReady/Attribution.json"):Selection->Receipt());
        const bool Ok = Python->ExecPythonCommand(*Command);
        if (Ok && GUnrealEd && GUnrealEd->AutoReimportManager && FPaths::FileExists(Receipt))
        {
            // This exact, newly written JSON is provenance, not a data table.
            // Acknowledge this write only. Keep the user's import watchers enabled.
            GUnrealEd->AutoReimportManager->IgnoreNewFile(Receipt);
            UE_LOG(LogSimReady,Display,TEXT("Registered Attribution.json with the auto-reimport manager"));
        }
        Show(Selection);
        if (bGameAssets)
        {
            FCredit Baked;
            Say(Ok && Baked.Load(Selection->Path()/TEXT("GameReady")) && Baked.Pin==Selection->Pin() ?
                TEXT("Game assets saved. Drag the physics Blueprint into a level.") :
                TEXT("Game assets unavailable. Check source physics, materials and Output Log."));
            return;
        }
        if (Ok && FPaths::FileExists(Selection->Receipt()))
        {
            Say(FText::Format(UI(TEXT("Imported  ·  {0} files fetched  ·  {1} reused  ·  {2} local copies")),
                int32(Result->GetNumberField(TEXT("fetched"))),int32(Result->GetNumberField(TEXT("reused"))),
                int32(Result->GetNumberField(TEXT("copies")))));
            if (Pending)
            {
                FCredit C;
                if (!C.Load(Selection->Path()) || C.Pin!=Selection->Pin() || C.Meshes.Num()!=1)
                    Say(TEXT("Check the receipt and choose a single mesh."));
                else if (Pending->Place(C.Meshes[0])) Say(TEXT("Imported and placed · Ctrl+Z to undo placement"));
                else Say(TEXT("Imported. Drag a mesh into an unlocked project level."));
            }
        }
        else Say(TEXT("Import failed. Check Output Log and the destination folder before retrying."));
    }

    EActiveTimerReturnType Poll(double, float, uint64 Ticket)
    {
        if (!bBusy || Ticket!=Job) return EActiveTimerReturnType::Stop;
        if (Pending && !Pending->Valid()) { CancelDrop(); return EActiveTimerReturnType::Stop; }
        const bool Active = Provider->Running();
        FDoc Result=Provider->Result();
        FString Progress=Field(Result,TEXT("progress"));
        if (Active)
        {
            if (!Progress.IsEmpty() && Status->GetText().ToString()!=Progress) Say(Progress);
            return EActiveTimerReturnType::Continue;
        }
        const FString Error=Field(Result,TEXT("error"));
        if (!Result || Result->GetNumberField(TEXT("schema"))!=1 || !Progress.IsEmpty())
            Say(TEXT("Provider stopped or incompatible. Retry."));
        else if (!Error.IsEmpty()) Say(Error);
        else if (bUsage)
        {
            Folder=Field(Result,TEXT("folder"));
            Usage->SetText(FText::Format(UI(TEXT("Browser only · {0} MiB · {1} files")),
                FText::AsCultureInvariant(FString::Printf(TEXT("%.2f"),Result->GetNumberField(TEXT("bytes"))/1048576.)),
                int32(Result->GetNumberField(TEXT("count")))));
            Usage->SetToolTipText(FText::AsCultureInvariant(Folder));
            Say(Usage->GetText());
            // The usage row already shows the measurement. Restore the browsing
            // status after the foreground job releases the preview queue.
            bShowStatus=bCache;
        }
        else if (bFetch) Import(Result);
        Stop();
        if (bUsage) UpdateStatus();
        return EActiveTimerReturnType::Stop;
    }

    TSharedRef<SWidget> TileContent(FItem Card)
    {
        const auto Name=FText::AsCultureInvariant(Card->Get(TEXT("name")));
        const float Width=CardWidth()-20.f;
        const float Height=Width*.75f;
        auto Box=SNew(SBox).HeightOverride(Height).HAlign(HAlign_Center).VAlign(VAlign_Center);
        if (!Card->Resolved()) Box->SetContent(Label(TEXT("Loading…"),9,Quiet));
        else
        {
            Box->SetContent(Pictures.View(Card->Get(TEXT("preview")),Width,Height));
            Wake();
        }
        return SNew(SButton).ContentPadding(FMargin(6,5)).AllowDragDrop(Card->Allowed())
            .ToolTipText(Name)
            .OnSlateButtonDragDetected_Lambda([this,Card](const FGeometry&,const FPointerEvent&){return StartDrag(Card);})
            .OnClicked_Lambda([this,Card](){ Show(Card); return FReply::Handled(); })
            .ButtonColorAndOpacity_Lambda([this,Card](){
                return Card==Selection && bDetails ? FLinearColor(0.24f,0.47f,0.28f) : FLinearColor(0.34f,0.37f,0.41f);
            })[
                SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Box]
                +SVerticalBox::Slot().AutoHeight().Padding(0,6,0,3)[
                    SNew(STextBlock).Text(Name).ToolTipText(Name).OverflowPolicy(ETextOverflowPolicy::MiddleEllipsis)
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular",10))]
                +SVerticalBox::Slot().AutoHeight()[
                    SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular",9))
                    .OverflowPolicy(ETextOverflowPolicy::Ellipsis)
                    .ColorAndOpacity(Card->Allowed()?Accent:Quiet).Text_Lambda([this,Card](){
                        if (!Card->Resolved()) return UI(bPaused?TEXT("Paused"):TEXT("Checking…"));
                        if (Card->Info->HasField(TEXT("error"))) return UI(TEXT("Metadata unavailable"));
                        const FText LicenseTag=UI(Card->Get(TEXT("license")));
                        return Zoom==0 ? LicenseTag : FText::Format(INVTEXT("{0}  ·  {1}"),LicenseTag,Card->State());
                    })]
            ];
    }

    TSharedRef<ITableRow> Tile(FItem Card,const TSharedRef<STableViewBase>& Owner)
    {
        auto Box=SNew(SBox)[TileContent(Card)];
        Card->Slot=Box;
        return SNew(STableRow<FItem>,Owner).Padding(3).ShowSelection(false)[Box];
    }

    void Place(const FString& Object)
    {
        if (!GEditor || GEditor->PlayWorld || !GCurrentLevelEditingViewportClient)
        { Say(TEXT("Activate a level viewport outside PIE.")); return; }
        FCredit Current;
        if (!Selection || !Current.Load(Selection->Path(),Object) || Current.Pin!=Selection->Pin())
        { Say(TEXT("Invalid attribution record. Check project files.")); return; }
        UWorld* World=GEditor->GetEditorWorldContext().World();
        UStaticMesh* Mesh=LoadObject<UStaticMesh>(nullptr,*Object);
        if (!Mesh || !World || World!=GCurrentLevelEditingViewportClient->GetWorld() ||
            !World->GetCurrentLevel() || FLevelUtils::IsLevelLocked(World->GetCurrentLevel()))
        { Say(TEXT("Check the mesh and active unlocked level.")); return; }
        const auto Bounds=Mesh->GetBounds();
        const auto* View=GCurrentLevelEditingViewportClient;
        const FVector Location=View->GetViewLocation()+View->GetViewRotation().Vector()*
            FMath::Max(40.0,Bounds.SphereRadius*4.0)-Bounds.Origin;
        const FScopedTransaction Tx(UI(TEXT("Place SimReady mesh")));
        World->GetCurrentLevel()->Modify();
        auto* Actor=Cast<AStaticMeshActor>(GEditor->AddActor(World->GetCurrentLevel(),
            AStaticMeshActor::StaticClass(),FTransform(Location),false,RF_Transactional));
        if (!Actor) { Say(TEXT("Placement failed.")); return; }
        Actor->Modify();
        Actor->GetStaticMeshComponent()->Modify();
        Actor->GetStaticMeshComponent()->SetStaticMesh(Mesh);
        Actor->SetActorLabel(Mesh->GetName());
        Actor->PostEditMove(true);
        GEditor->RedrawLevelEditingViewports();
        Say(TEXT("Placed in front of camera  ·  Ctrl+Z to undo"));
        UE_LOG(LogSimReady,Display,TEXT("Placed %s size_cm=%s center_cm=%s slots=%d shapes=%d simulate=%d"),
            *Mesh->GetName(),*(Bounds.BoxExtent*2).ToString(),*Bounds.Origin.ToString(),
            Mesh->GetStaticMaterials().Num(),Mesh->GetBodySetup()?Mesh->GetBodySetup()->AggGeom.GetElementCount():-1,
            Actor->GetStaticMeshComponent()->IsSimulatingPhysics());
    }

    void Show(FItem Item)
    {
        Selection=Item;
        bDetails=true;
        Wake();
        Details->ClearChildren();
        DetailScroll->ScrollToStart();
        auto Add=[this](TSharedRef<SWidget> Widget){Details->AddSlot().AutoHeight().Padding(4,3)[Widget];};
        if (!Compact()) Add(Label(TEXT("ASSET DETAILS"),9,Accent));
        if (!Item->Resolved())
        {
            Add(Label(Item->Get(TEXT("name")),13));
            Add(Label(TEXT("Checking license and preview…"),10,Quiet));
            return;
        }
        FCredit Credit;
        const bool HasReceipt=FPaths::FileExists(Item->Receipt());
        const bool Valid=HasReceipt && Credit.Load(Item->Path()) && Credit.Pin==Item->Pin();
        Item->Info->RemoveField(TEXT("invalid_receipt"));
        Item->Info->RemoveField(TEXT("imported"));
        if (HasReceipt) Item->Info->SetBoolField(Valid ? TEXT("imported") : TEXT("invalid_receipt"),true);
        Add(Label(Item->Get(TEXT("name")),13));
        Add(Label(Item->Get(TEXT("category")),9,Quiet));
        Add(Label(FText::Format(INVTEXT("{0}   /   {1}"),Item->State(),UI(Item->Get(TEXT("license")))),11,Item->Allowed()?Accent:Quiet));
        double Size=0;
        if (Item->Info->TryGetNumberField(TEXT("size"),Size))
            Add(Label(FString::Printf(TEXT("%.2f MiB   /   NVIDIA"),Size/1048576.)));
        auto Row=SNew(SHorizontalBox);
        Row->AddSlot().Padding(1)[Button(Stars.Contains(Item->Pin())?TEXT("Unfavorite"):TEXT("Favorite"),[this,Item](){
            if (!Stars.Remove(Item->Pin())) Stars.AddUnique(Item->Pin());
            GConfig->SetArray(Section,TEXT("Favorites"),Stars,GEditorPerProjectIni);
            GConfig->Flush(false,GEditorPerProjectIni);
            Show(Item);
        })];
        Row->AddSlot().Padding(1)[Button(TEXT("Source"),[Item](){
            FString Url=Item->Get(TEXT("source")).Replace(TEXT("/resolve/"),TEXT("/blob/"));
            if (Url.StartsWith(TEXT("https://huggingface.co/datasets/nvidia/simready-assets/")))
                FPlatformProcess::LaunchURL(*Url,nullptr,nullptr);
        })];
        Add(Row);
        if (!Item->Allowed())
        {
            const FString Problem=Item->Get(TEXT("error"));
            Add(Label(Problem.IsEmpty()?TEXT("Blocked: unverified / restricted license or over 64 MiB."):Problem));
        }
        else if (HasReceipt)
        {
            if (!Valid)
            { Add(Label(TEXT("Invalid attribution record. Check project files."))); return; }
            const FString GameBase=Item->Path()/TEXT("GameReady");
            FCredit Game;
            if (Game.Load(GameBase) && Game.Pin==Credit.Pin)
            {
                Add(Label(TEXT("GAME PHYSICS"),9,Accent));
                Add(Label(FText::Format(UI(TEXT("{0} kg  ·  {1} simple shapes  ·  approximate collision")),
                    FText::AsCultureInvariant(FString::Printf(TEXT("%.6f"),Game.MassKg)),
                    FText::AsNumber(int32(Game.ShapeCount))),9));
                Add(SNew(SDragMesh).Object(Game.Blueprint).PackageBase(GameBase));
                const auto Number=[](double V){return FText::AsCultureInvariant(FString::Printf(TEXT("%.3f"),V));};
                Add(Label(FText::Format(UI(TEXT("Friction (static / dynamic)  {0} / {1}\nRestitution  {2}")),
                    Number(Game.StaticFriction),Number(Game.DynamicFriction),Number(Game.Restitution)),9,Quiet));
                Add(Button(TEXT("Show physics Blueprint"),[this,GameBase](){
                    FCredit Live;
                    if (Live.Load(GameBase))
                        if (auto* BP=LoadObject<UBlueprint>(nullptr,*Live.Blueprint))
                        {
                            TArray<UObject*> Objects{BP};
                            GEditor->SyncBrowserToObjects(Objects);
                            return;
                        }
                    Say(TEXT("Check project files"));
                }));
                Add(Button(TEXT("Copy game attribution"),[this,GameBase](){
                    FCredit Live;
                    if (Live.Load(GameBase)) { Live.Copy(); Say(TEXT("Attribution copied.")); }
                    else Say(TEXT("Invalid attribution record. Check project files."));
                }));
            }
            else if (FPaths::DirectoryExists(FPaths::GetPath(Item->Receipt())/TEXT("GameReady")))
                Add(Label(TEXT("Check GameReady files. Existing assets will not be overwritten."),9));
            else if (Credit.Meshes.Num()==1)
            {
                Add(Button(TEXT("Build game physics assets"),[this](){Fetch(true);}));
                Add(Label(TEXT("Checks the source online and creates a separate Chaos Blueprint for supported shapes."),9,Quiet));
            }
            Add(Label(TEXT("STATIC MESH"),9,Quiet));
            for (const FString& Object:Credit.Meshes)
            {
                Add(SNew(SDragMesh).Object(Object).PackageBase(Item->Path()));
                Add(Button(TEXT("Place in front of camera"),[this,Object](){Place(Object);}));
                Add(Button(TEXT("Show in Content Browser"),[Object](){
                    if (auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Object)) {
                        TArray<UObject*> Objects{Mesh};
                        GEditor->SyncBrowserToObjects(Objects);
                    }
                }));
            }
        }
        else
        {
            Add(SNew(SButton).AllowDragDrop(true).ContentPadding(FMargin(7,8))
                .OnSlateButtonDragDetected_Lambda([this,Item](const FGeometry&,const FPointerEvent&){return StartDrag(Item);})
                [Label(TEXT("Drag to import and place"),10,Accent)]);
            Add(Button(TEXT("Download & import USD"),[this](){Fetch();}));
        }
        if (Valid)
            Add(Button(TEXT("Copy attribution"),[this,Item](){
                FCredit Current;
                if (Current.Load(Item->Path()) && Current.Pin==Item->Pin())
                { Current.Copy(); Say(TEXT("Attribution copied.")); }
                else Say(TEXT("Invalid attribution record. Check project files."));
            }));
        Add(Label(FText::Format(UI(TEXT("Author   {0}")),UI(Item->Get(TEXT("author")))),9,Quiet));
        auto Rev=Label(FText::Format(UI(TEXT("Revision  {0}")),FText::AsCultureInvariant(Item->Get(TEXT("commit")).Left(12))),9,Quiet);
        Rev->SetToolTipText(FText::FromString(Item->Pin()));
        Add(Rev);
        Add(SNew(SBox).HAlign(HAlign_Center)[Pictures.View(Item->Get(TEXT("preview")),206,155)]);
        Add(Label(TEXT("Static mesh  /  Preview Surface\nKeep source, license and change notice with your credits."),9,Quiet));
    }

public:
    SLATE_BEGIN_ARGS(SBrowser) {}
    SLATE_END_ARGS()

    void Construct(const FArguments&)
    {
        for (auto* S:{TEXT("All categories"),TEXT("Hospital"),TEXT("Industrial"),TEXT("Lighting"),TEXT("Residential"),TEXT("Misc"),TEXT("Unclassified")})
            Categories.Add(MakeShared<FString>(S));
        for (auto* S:{TEXT("All licenses"),TEXT("Eligible"),TEXT("Blocked"),TEXT("CC-BY-4.0"),TEXT("CC0-1.0")})
            Licenses.Add(MakeShared<FString>(S));
        FString CachePath;
        GConfig->GetString(Section,TEXT("Cache"),CachePath,GEditorPerProjectIni);
        GConfig->GetArray(Section,TEXT("Favorites"),Stars,GEditorPerProjectIni);
        GConfig->GetInt(Section,TEXT("GridZoom"),Zoom,GEditorPerProjectIni);
        Zoom=FMath::Clamp(Zoom,0,2);
        GConfig->GetFloat(Section,TEXT("SidebarWidth"),SideWidth,GEditorPerProjectIni);
        SideWidth=FMath::IsFinite(SideWidth) ? FMath::Clamp(SideWidth,MinSide,MaxSide) : DefaultSide;
        DividerStyle.SetHandleNormalBrush(FSlateColorBrush(FStyleColors::DropdownOutline))
            .SetHandleHighlightBrush(FSlateColorBrush(FStyleColors::PrimaryHover));

        const auto SearchTools=Control(SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[SAssignNew(Query,SSearchBox)
                .HintText_Lambda([this](){return UI(bSide && SideWidth<268.f ?
                    TEXT("Search assets...") : TEXT("Search NVIDIA assets..."));})
                .OnTextCommitted_Lambda([this](const FText&,ETextCommit::Type How){if (How==ETextCommit::OnEnter) Search();})]
            +SHorizontalBox::Slot().AutoWidth().Padding(6,0,0,0)[Button(TEXT("Search"),[this](){Search();})]);
        const auto Refresh=Control(Button(TEXT("Refresh"),[this](){Search(true);}));
        const auto CategoryMenu=Control(Filter(Categories,Category));
        const auto LicenseMenu=Control(Filter(Licenses,License));
        auto ToggleCache=[this](){bCache=!bCache; if (bCache) Measure();};
        auto Back=Button(TEXT("Results"),[this](){bDetails=false; Selection.Reset(); Details->ClearChildren(); Wake();});
        Back->SetVisibility(TAttribute<EVisibility>::CreateLambda([this](){
            return bDetails ? EVisibility::Visible : EVisibility::Collapsed;
        }));
        const auto Results=Control(Back);
        const auto Favorites=Control(SNew(SButton).ContentPadding(FMargin(6,5)).HAlign(HAlign_Center)
            .Text_Lambda([this](){return UI(bFavorites?TEXT("Show all"):TEXT("Favorites"));})
            .OnClicked_Lambda([this](){bFavorites=!bFavorites; Search(); return FReply::Handled();}));
        const auto Total=Control(SNew(STextBlock).Text_Lambda([this](){return Counter();})
            .ToolTipText_Lambda([this](){return Counter();}).ColorAndOpacity(Quiet)
            .AutoWrapText_Lambda([this](){return bSide;})
            .OverflowPolicy(ETextOverflowPolicy::Ellipsis));
        const auto Previews=Control(SNew(SButton).ContentPadding(FMargin(6,5)).HAlign(HAlign_Center)
            .Visibility_Lambda([this](){
                if (bIndexing || Index.IsEmpty() || Resolved>=Index.Num() || (Compact() && bDetails))
                    return EVisibility::Collapsed;
                return bReadAll || Index.Num()>LastVisible+FMath::Clamp(LastVisible+Grid->Columns(),4,40)
                    ? EVisibility::Visible : EVisibility::Collapsed;
            })
            .ToolTipText_Lambda([this](){return UI(bReadAll ?
                TEXT("Stop the full scan and load only nearby previews.") :
                TEXT("Load remaining previews for this search in the background. Uses data and disk space. No models."));})
            .Text_Lambda([this](){return UI(bReadAll?TEXT("Nearby only"):TEXT("Load all previews"));})
            .OnClicked(this,&SBrowser::ToggleReadAll));
        const auto Scale=Control(SNew(SSlider).ToolTipText(UI(TEXT("Card size"))).StepSize(.5f).MouseUsesStep(true)
            .Value_Lambda([this](){return Zoom*.5f;})
            .OnValueChanged_Lambda([this](float V){ResizeCards(FMath::Clamp(FMath::RoundToInt(V*2),0,2));}));
        SAssignNew(Cache,SEditableTextBox)
            .Visibility_Lambda([this](){return bCache ? EVisibility::Visible : EVisibility::Collapsed;})
            .HintText_Lambda([this](){return UI(bSide ? TEXT("Use default cache folder") :
                TEXT("SIMREADY_CACHE or %LOCALAPPDATA%/SimReadyAdvisor"));})
            .ToolTipText(UI(TEXT("SIMREADY_CACHE or %LOCALAPPDATA%/SimReadyAdvisor")))
            .Text(FText::FromString(CachePath))
            .OnTextChanged_Lambda([this](const FText&){Folder.Empty(); if (Usage) { Usage->SetText(FText::GetEmpty()); Usage->SetToolTipText(FText::GetEmpty()); }})
            .OnTextCommitted_Lambda([this](const FText& Text,ETextCommit::Type){
                GConfig->SetString(Section,TEXT("Cache"),*Text.ToString(),GEditorPerProjectIni);
                GConfig->Flush(false,GEditorPerProjectIni);
                if (Text.ToString().TrimStartAndEnd()!=ActiveCache) Search();
            });
        auto OpenFolder=Button(TEXT("Open folder"),[this](){
            if (Folder.EndsWith(TEXT("unreal-v1")) && !FPaths::IsRelative(Folder) && !Folder.StartsWith(TEXT("\\\\")) &&
                FPaths::DirectoryExists(Folder)) FPlatformProcess::ExploreFolder(*Folder);
            else { Folder.Empty(); Say(TEXT("Cache folder not found.")); }
        });
        OpenFolder->SetToolTipText(TAttribute<FText>::CreateLambda([this](){return FText::AsCultureInvariant(Folder);}));
        OpenFolder->SetEnabled(TAttribute<bool>::CreateLambda([this](){return !Folder.IsEmpty();}));
        auto Cancel=SNew(SButton).ContentPadding(FMargin(6,5))
            .Text_Lambda([this](){return UI(bBusy?TEXT("Cancel"):bHolding?TEXT("Check more"):bPaused?TEXT("Resume"):TEXT("Pause"));})
            .Visibility_Lambda([this](){return bBusy || bHolding || bPaused || bIndexing || !InFlight.IsEmpty()?
                EVisibility::Visible:EVisibility::Collapsed;})
            .OnClicked_Lambda([this](){PauseOrResume();return FReply::Handled();});
        const auto Path=Control(Cache.ToSharedRef());
        const auto CacheUsage=Control(SAssignNew(Usage,STextBlock).AutoWrapText(true));
        const auto MeasureCache=Control(Button(TEXT("Measure"),[this](){Measure();}));
        const auto Explore=Control(OpenFolder);
        const auto Action=Control(Cancel);
        const auto Message=Control(SAssignNew(Status,STextBlock).AutoWrapText(true)
            .WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping));
        auto CanEdit=[this](){return !bBusy;};
        auto CacheVisible=[this](){return bCache ? EVisibility::Visible : EVisibility::Collapsed;};

        auto Top=SNew(SVerticalBox).IsEnabled_Lambda(CanEdit)
            .Visibility_Lambda([this](){return bSide?EVisibility::Collapsed:EVisibility::Visible;})
            +SVerticalBox::Slot().AutoHeight().Padding(5,4)[
                SNew(SBox).Visibility_Lambda([this](){return Compact()?EVisibility::Collapsed:EVisibility::Visible;})
                [Label(TEXT("SIMREADY     /     NVIDIA ASSETS"),12,Accent)]]
            +SVerticalBox::Slot().AutoHeight().Padding(3)[
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1)[SearchTools.Top]
                +SHorizontalBox::Slot().AutoWidth().Padding(6,0,0,0)[Refresh.Top]]
            +SVerticalBox::Slot().AutoHeight()[
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).Padding(2)[CategoryMenu.Top]
                +SHorizontalBox::Slot().FillWidth(1).Padding(2)[LicenseMenu.Top]
                +SHorizontalBox::Slot().AutoWidth().Padding(2)[Button(TEXT("SSD cache"),ToggleCache)]]
            +SVerticalBox::Slot().AutoHeight()[Path.Top]
            +SVerticalBox::Slot().AutoHeight()[
                SNew(SHorizontalBox).Visibility_Lambda(CacheVisible)
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[CacheUsage.Top]
                +SHorizontalBox::Slot().AutoWidth()[MeasureCache.Top]
                +SHorizontalBox::Slot().AutoWidth()[Explore.Top]]
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,2)[
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().Padding(2)[Results.Top]
                +SHorizontalBox::Slot().AutoWidth().Padding(3)[Favorites.Top]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(6,0)[Total.Top]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(3,0)[Previews.Top]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4,0)[
                    SNew(SBox).Visibility_Lambda([this](){return Compact()?EVisibility::Collapsed:EVisibility::Visible;})
                    [Label(TEXT("Card size"),9,Quiet)]]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4,0)[
                    SNew(SBox).WidthOverride_Lambda([this](){return FOptionalSize(Compact()?60.f:104.f);})[Scale.Top]]];

        auto Settings=SNew(SButton).ButtonStyle(FAppStyle::Get(),"SimpleButton")
            .ContentPadding(FMargin(5,4)).ToolTipText(UI(TEXT("SSD cache")))
            .OnClicked_Lambda([ToggleCache](){ToggleCache();return FReply::Handled();})
            [
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[
                    SNew(SImage).Image(FAppStyle::GetBrush("Icons.Settings"))
                        .ColorAndOpacity_Lambda([this](){return bCache?FSlateColor(Accent):FSlateColor::UseForeground();})]
                +SHorizontalBox::Slot().AutoWidth().Padding(5,0,0,0).VAlign(VAlign_Center)[
                    SNew(STextBlock).Text(UI(TEXT("Settings")))]
            ];

        auto SideTools=SNew(SVerticalBox).IsEnabled_Lambda(CanEdit)
            +SVerticalBox::Slot().AutoHeight()[
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Label(TEXT("SIMREADY"),12,Accent)]
                +SHorizontalBox::Slot().AutoWidth()[Settings]]
            +SVerticalBox::Slot().AutoHeight()[
                SNew(SVerticalBox).Visibility_Lambda(CacheVisible)
                +SVerticalBox::Slot().AutoHeight().Padding(0,6,0,2)[Label(TEXT("SSD cache"),9,Quiet)]
                +SVerticalBox::Slot().AutoHeight()[Path.Side]
                +SVerticalBox::Slot().AutoHeight().Padding(0,3)[CacheUsage.Side]
                +SVerticalBox::Slot().AutoHeight()[
                    SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,2,0)[MeasureCache.Side]
                    +SHorizontalBox::Slot().FillWidth(1).Padding(2,0,0,0)[Explore.Side]]
                +SVerticalBox::Slot().AutoHeight().Padding(0,7,0,2)[SNew(SSeparator)]]
            +SVerticalBox::Slot().AutoHeight().Padding(0,6,0,3)[SearchTools.Side]
            +SVerticalBox::Slot().AutoHeight().Padding(0,3)[CategoryMenu.Side]
            +SVerticalBox::Slot().AutoHeight().Padding(0,3)[LicenseMenu.Side]
            +SVerticalBox::Slot().AutoHeight().Padding(0,3)[
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,3,0)[Favorites.Side]
                +SHorizontalBox::Slot().FillWidth(1).Padding(3,0,0,0)[Refresh.Side]]
            +SVerticalBox::Slot().AutoHeight().Padding(0,7)[SNew(SSeparator)]
            +SVerticalBox::Slot().AutoHeight().Padding(0,2,0,9)[
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)[Label(TEXT("Card size"),9,Quiet)]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Scale.Side]]
            +SVerticalBox::Slot().AutoHeight()[Previews.Side];

        // Pin cancellation and progress outside the settings scroller. The results
        // pane never pays for a toolbar or footer in a wide bottom dock.
        auto Sidebar=SNew(SBox).Padding(FMargin(3,0,7,0))
            .Visibility_Lambda([this](){return bSide?EVisibility::Visible:EVisibility::Collapsed;})
            .WidthOverride_Lambda([this](){return FOptionalSize(FMath::Min(SideWidth,AvailableSide()));})
            [
                SNew(SVerticalBox)
                +SVerticalBox::Slot().FillHeight(1)[
                    SNew(SScrollBox).AllowOverscroll(EAllowOverscroll::No)
                    +SScrollBox::Slot()[SideTools]]
                +SVerticalBox::Slot().AutoHeight().Padding(0,5)[SNew(SSeparator)]
                +SVerticalBox::Slot().AutoHeight()[
                    SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(0,0,4,0)[Total.Side]
                    +SHorizontalBox::Slot().AutoWidth()[Action.Side]]
                +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,2)[Message.Side]
            ];

        auto Content=SNew(SHorizontalBox).IsEnabled_Lambda(CanEdit)
            +SHorizontalBox::Slot().FillWidth(1)[
                SAssignNew(Grid,SResultTiles<FItem>)
                    .Visibility_Lambda([this](){return Compact() && bDetails ? EVisibility::Collapsed : EVisibility::Visible;})
                    .ListItemsSource(&Cards).OnGenerateTile(this,&SBrowser::Tile)
                    .ItemWidth(CardWidth()).ItemHeight(CardHeight()).ItemAlignment(EListItemAlignment::EvenlyWide)
                    .AllowOverscroll(EAllowOverscroll::No).SelectionMode(ESelectionMode::None)
                    .OnItemsRebuilt_Lambda([this](){Wake();})
                    .OnTileViewScrolled_Lambda([this](double){Wake();})]
            +SHorizontalBox::Slot().AutoWidth()[
                SNew(SBox).Visibility_Lambda([this](){return bDetails ? EVisibility::Visible : EVisibility::Collapsed;})
                .WidthOverride_Lambda([this](){return FOptionalSize(Compact()?FMath::Max(245.f,float(GetCachedGeometry().GetLocalSize().X)-14.f):273.f);})
                .Padding_Lambda([this](){return FMargin(Compact()?0.f:8.f,0,0,0);})
                [
                    SNew(SBorder).Padding(10)[
                        SNew(SVerticalBox)
                        +SVerticalBox::Slot().AutoHeight()[Results.Side]
                        +SVerticalBox::Slot().FillHeight(1)[
                            SAssignNew(DetailScroll,SScrollBox)+SScrollBox::Slot()[SAssignNew(Details,SVerticalBox)]]]
                ]];

        ChildSlot[
            SNew(SBorder).Padding(Padding)[
                SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight()[Top]
                +SVerticalBox::Slot().FillHeight(1)[
                    SNew(SSplitter).Style(&DividerStyle).Orientation(Orient_Horizontal)
                    .PhysicalSplitterHandleSize(Handle).HitDetectionSplitterHandleSize(9.f)
                    .OnSplitterFinishedResizing_Lambda([this](){
                        GConfig->SetFloat(Section,TEXT("SidebarWidth"),SideWidth,GEditorPerProjectIni);
                    })
                    +SSplitter::Slot().SizeRule(SSplitter::SizeToContent).Resizable(true).MinSize(MinSide)
                        .OnSlotResized_Lambda([this](float Width){SideWidth=FMath::Clamp(Width,MinSide,AvailableSide());})
                        [Sidebar]
                    +SSplitter::Slot().MinSize_Lambda([this](){return bSide?MinResults:0.f;})[Content]]
                +SVerticalBox::Slot().AutoHeight()[
                    SNew(SHorizontalBox).Visibility_Lambda([this](){return bSide?EVisibility::Collapsed:EVisibility::Visible;})
                    +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(4,8,4,0)[Message.Top]
                    +SHorizontalBox::Slot().AutoWidth().Padding(0,8,4,0)[Action.Top]]
            ]
        ];
        Search();
    }
};

class FBrowserModule : public IModuleInterface
{
    TUniquePtr<FSlateStyleSet> Style;
    FSlateIcon MenuIcon, ToolbarIcon;

    void RegisterIcons()
    {
        Style=MakeUnique<FSlateStyleSet>(TEXT("SimReadyBrowser.Style"));
        Style->SetContentRoot(IPluginManager::Get().FindPlugin(TEXT("SimReadyBrowser"))->GetBaseDir() / TEXT("Resources"));
        const FString Path=Style->RootToContentDir(TEXT("SimReady.svg"));
        const FName Normal(TEXT("SimReady.Open")), Small(TEXT("SimReady.Open.Small"));
        Style->Set(Normal,new FSlateVectorImageBrush(Path,FVector2D(20,20)));
        Style->Set(Small,new FSlateVectorImageBrush(Path,FVector2D(16,16)));
        FSlateStyleRegistry::RegisterSlateStyle(*Style);
        MenuIcon=FSlateIcon(Style->GetStyleSetName(),Small,Small);
        ToolbarIcon=FSlateIcon(Style->GetStyleSetName(),Normal,Small);
    }

    void Open() { FGlobalTabmanager::Get()->TryInvokeTab(TabId); }
    void Menus()
    {
        FToolMenuOwnerScoped Owner(this);
        const FUIAction Action(FExecuteAction::CreateRaw(this,&FBrowserModule::Open));
        const FText Title=UI(TEXT("SimReady Asset Browser"));
        auto* Menus=UToolMenus::Get();
        Menus->ExtendMenu("ContentBrowser.AssetContextMenu")->FindOrAddSection("CommonAssetActions")
            .AddDynamicEntry("SimReadyCreditActions",FNewToolMenuSectionDelegate::CreateStatic(&AddCreditActions));
        Menus->ExtendMenu("MainFrame.MainMenu.Window")->FindOrAddSection("GetContent")
            .AddMenuEntry(TabId,Title,Title,MenuIcon,Action);
        Menus->ExtendMenu("ContentBrowser.AddNewContextMenu")->FindOrAddSection("ContentBrowserGetContent")
            .AddMenuEntry(TabId,Title,Title,MenuIcon,Action);
        auto& Entry=Menus->ExtendMenu("ContentBrowser.Toolbar")->FindOrAddSection("Save").AddEntry(
            FToolMenuEntry::InitToolBarButton(TabId,Action,INVTEXT("SimReady"),Title,MenuIcon));
        Entry.StyleNameOverride="ContentBrowser.ToolBar.Buttons";
        auto* Toolbar=UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.AssetsToolBar");
        Toolbar->FindOrAddSection("SimReady").AddEntry(FToolMenuEntry::InitToolBarButton(
            TabId,Action,FText::FromString(TEXT("SimReady")),Title,ToolbarIcon));
    }
public:
    virtual void StartupModule() override
    {
        if (IsRunningCommandlet()) return;
        RegisterIcons();
        FTabManager::RegisterDefaultTabWindowSize(FTabId(TabId),FVector2D(1100,810));
        FGlobalTabmanager::Get()->RegisterNomadTabSpawner(TabId,FOnSpawnTab::CreateLambda(
            [](const FSpawnTabArgs&){
                return SNew(SDockTab).TabRole(ETabRole::NomadTab)[SNew(SBrowser)];
            })).SetDisplayName(UI(TEXT("SimReady Asset Browser")))
            .SetIcon(MenuIcon)
            .SetMenuType(ETabSpawnerMenuType::Hidden);
        UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this,&FBrowserModule::Menus));
    }
    virtual void ShutdownModule() override
    {
        if (IsRunningCommandlet()) return;
        UToolMenus::UnRegisterStartupCallback(this);
        UToolMenus::UnregisterOwner(this);
        FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(TabId);
        FTabManager::UnregisterDefaultTabWindowSize(FTabId(TabId));
        FSlateStyleRegistry::UnRegisterSlateStyle(*Style);
        Style.Reset();
    }
};
}
IMPLEMENT_MODULE(SimReady::FBrowserModule, SimReadyBrowser)
