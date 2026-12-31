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
#include "Misc/PackageName.h"
#include "BrowserText.h"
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
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Framework/Docking/TabManager.h"
#include "Styling/AppStyle.h"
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
    FSlateBrush Brush;
    TStrongObjectPtr<UTexture2D> Texture;
    FString Get(const TCHAR* Key) const { return Field(Info, Key); }
    FString Pin() const { return Get(TEXT("pin")); }
    bool Allowed() const { return Info->GetBoolField(TEXT("allowed")); }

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

    TSharedRef<SWidget> Image(float Size)
    {
        const FString File = Get(TEXT("preview"));
        if (!Texture && !File.IsEmpty())
        {
            Texture.Reset(FImageUtils::ImportFileAsTexture2D(File));
            if (Texture)
            {
                Brush.SetResourceObject(Texture.Get());
                Brush.ImageSize = FVector2D(Size, Size);
                Brush.DrawAs = ESlateBrushDrawType::Image;
            }
        }
        TSharedRef<SBox> Box = SNew(SBox).WidthOverride(Size).HeightOverride(Size);
        if (Texture) Box->SetContent(SNew(SImage).Image(&Brush));
        else Box->SetContent(Label(TEXT("Preview unavailable"),9,Quiet));
        return Box;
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
    TSharedPtr<SWrapBox> Grid;
    TSharedPtr<SVerticalBox> Details;
    TSharedPtr<SScrollBox> DetailScroll, GridScroll;
    TSharedPtr<STextBlock> Status;
    TArray<FOption> Categories, Licenses;
    FString Category, License;
    TArray<FString> Stars;
    TArray<FItem> Cards;
    FItem Selection;
    bool bBusy=false, bFetch=false, bFavorites=false, bMore=false, bGameAssets=false;
    int32 Page=0, Total=0;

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
        if (bBusy) return;
        Folder.Empty();
        Usage->SetText(UI(TEXT("Measuring…")));
        Launch(MakeShared<FJsonObject>(),false,true);
    }

    bool bDetails=false, bCache=false;
    bool Compact() const { return GetCachedGeometry().GetLocalSize().X<525; }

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

    void Stop()
    {
        ++Job;
        if (bUsage && Folder.IsEmpty() && Usage) Usage->SetText(FText::GetEmpty());
        Pending.Reset();
        Provider->Close();
        bBusy=false;
    }

    void Launch(TSharedRef<FJsonObject> Request, bool Fetch, bool MeasureSize=false, bool GameAssets=false)
    {
        Provider->Close();
        bUsage=MeasureSize;
        bFetch=Fetch;
        bGameAssets=GameAssets;
        if (!bUsage && !Folder.IsEmpty()) Usage->SetText(UI(TEXT("Measure to refresh")));
        Request->SetStringField(TEXT("cache"), Cache->GetText().ToString().TrimStartAndEnd());
        Request->SetStringField(TEXT("action"), MeasureSize ? TEXT("usage") : Fetch ? TEXT("fetch") : TEXT("search"));
        bBusy=Provider->Start(Request);
        if (!bBusy) { Stop(); Say(TEXT("Could not start UE Python. Check installation and Saved folder.")); return; }
        Say(MeasureSize ? TEXT("Measuring…") : Fetch ? TEXT("Verifying package and downloading selected files...") : TEXT("Loading catalog and page previews..."));
        RegisterActiveTimer(0.25f,FWidgetActiveTimerDelegate::CreateSP(this,&SBrowser::Poll,++Job));
    }

    void Search(int32 NewPage=0, bool Refresh=false)
    {
        if (bBusy) return;
        Page=NewPage;
        auto Req = MakeShared<FJsonObject>();
        Req->SetStringField(TEXT("query"), Query->GetText().ToString());
        Req->SetNumberField(TEXT("page"),Page);
        Req->SetBoolField(TEXT("refresh"),Refresh);
        Req->SetStringField(TEXT("category"),Category==*Categories[0] ? FString() : Category);
        if (bFavorites)
        {
            TArray<TSharedPtr<FJsonValue>> Values;
            for (auto& Star:Stars) Values.Add(MakeShared<FJsonValueString>(Star));
            Req->SetArrayField(TEXT("favorites"),Values);
        }
        Launch(Req,false);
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
        }
        else if (bFetch) Import(Result);
        else
        {
            Grid->ClearChildren();
            GridScroll->ScrollToStart();
            Details->ClearChildren();
            Selection.Reset();
            Cards.Reset();
            Total=int32(Result->GetNumberField(TEXT("total")));
            bMore=Result->GetBoolField(TEXT("more"));
            int32 Errors=0;
            for (auto& Value:Result->GetArrayField(TEXT("items")))
            {
                auto Card=MakeShared<FCard>();
                Card->Info=Value->AsObject();
                if (FPaths::FileExists(Card->Receipt())) Card->Info->SetBoolField(TEXT("imported"),true);
                if (Card->Info->HasField(TEXT("error"))) ++Errors;
                if (License==*Licenses[1] && !Card->Allowed()) continue;
                if (License==*Licenses[2] && Card->Allowed()) continue;
                if (License==*Licenses[3] && Card->Get(TEXT("license"))!=License) continue;
                if (License==*Licenses[4] && Card->Get(TEXT("license"))!=License) continue;
                Cards.Add(Card);
                Tile(Card);
            }
            if (Cards.Num()) Show(Cards[0]);
            bDetails=Cards.Num()==1;
            if (Total==1) Say(FText::Format(UI(TEXT("1 match  ·  Page {0}  ·  {1} shown after filter  ·  {2} errors")),Page+1,Cards.Num(),Errors));
            else Say(FText::Format(UI(TEXT("{0} matches  ·  Page {1}  ·  {2} shown after filter  ·  {3} errors")),Total,Page+1,Cards.Num(),Errors));
        }
        Stop();
        return EActiveTimerReturnType::Stop;
    }

    void Tile(FItem Card)
    {
        Grid->AddSlot().Padding(4)[
            SNew(SBox).WidthOverride(168)[
                SNew(SButton).ContentPadding(9).AllowDragDrop(Card->Allowed())
                .OnSlateButtonDragDetected_Lambda([this,Card](const FGeometry&,const FPointerEvent&){return StartDrag(Card);})
                .OnClicked_Lambda([this,Card](){
                    Show(Card); return FReply::Handled();
                }).ButtonColorAndOpacity_Lambda([this,Card](){
                    return Card==Selection ? FLinearColor(0.24f,0.47f,0.28f) : FLinearColor(0.34f,0.37f,0.41f);
                })[
                    SNew(SVerticalBox)
                    +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Card->Image(142)]
                    +SVerticalBox::Slot().AutoHeight().Padding(0,6,0,3)[Label(Card->Get(TEXT("name")))]
                    +SVerticalBox::Slot().AutoHeight()[
                        SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular",9))
                        .ColorAndOpacity(Card->Allowed()?Accent:Quiet).Text_Lambda([Card](){
                            return FText::Format(INVTEXT("{0}   /   {1}"),UI(Card->Get(TEXT("license"))),Card->State());
                        })]
                ]
            ]
        ];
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
        Details->ClearChildren();
        DetailScroll->ScrollToStart();
        auto Add=[this](TSharedRef<SWidget> Widget){Details->AddSlot().AutoHeight().Padding(4,3)[Widget];};
        if (!Compact()) Add(Label(TEXT("ASSET DETAILS"),9,Accent));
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
        Add(SNew(SBox).HAlign(HAlign_Center)[Item->Image(164)]);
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
        auto Bar=SNew(SHorizontalBox);
        Bar->AddSlot().FillWidth(1).Padding(3)[SAssignNew(Query,SSearchBox)
            .HintText(UI(TEXT("Search NVIDIA assets...")))
            .OnTextCommitted_Lambda([this](const FText&,ETextCommit::Type How){if (How==ETextCommit::OnEnter) Search();})];
        Bar->AddSlot().AutoWidth().Padding(3)[Button(TEXT("Search"),[this](){Search();})];
        Bar->AddSlot().AutoWidth().Padding(3)[Button(TEXT("Refresh"),[this](){Search(0,true);})];
        auto Filters=SNew(SHorizontalBox);
        Filters->AddSlot().FillWidth(1).Padding(2)[Filter(Categories,Category)];
        Filters->AddSlot().FillWidth(1).Padding(2)[Filter(Licenses,License)];
        Filters->AddSlot().AutoWidth().Padding(2)[Button(TEXT("SSD cache"),[this](){bCache=!bCache; if (bCache) Measure();})];
        auto Nav=SNew(SHorizontalBox);
        auto Results=Button(TEXT("Results"),[this](){bDetails=false;});
        Results->SetVisibility(TAttribute<EVisibility>::CreateLambda([this](){
            return Compact() && bDetails ? EVisibility::Visible : EVisibility::Collapsed;
        }));
        Nav->AddSlot().AutoWidth().Padding(2)[Results];
        Nav->AddSlot().AutoWidth().Padding(3)[SNew(SButton).ContentPadding(FMargin(6,5))
            .Text_Lambda([this](){return UI(bFavorites?TEXT("Show all"):TEXT("Favorites"));})
            .OnClicked_Lambda([this](){bFavorites=!bFavorites; Search(); return FReply::Handled();})];
        auto Back=Button(TEXT("Previous"),[this](){Search(Page-1);});
        Back->SetEnabled(TAttribute<bool>::CreateLambda([this](){return Page>0;}));
        auto Next=Button(TEXT("Next"),[this](){Search(Page+1);});
        Next->SetEnabled(TAttribute<bool>::CreateLambda([this](){return bMore;}));
        auto PageVisibility=TAttribute<EVisibility>::CreateLambda([this](){
            return Compact() && bDetails ? EVisibility::Collapsed : EVisibility::Visible;
        });
        Back->SetVisibility(PageVisibility);
        Next->SetVisibility(PageVisibility);
        Nav->AddSlot().AutoWidth().Padding(2)[Back];
        Nav->AddSlot().AutoWidth().Padding(2)[Next];
        SAssignNew(Cache,SEditableTextBox)
            .Visibility_Lambda([this](){return bCache ? EVisibility::Visible : EVisibility::Collapsed;})
            .HintText(UI(TEXT("SIMREADY_CACHE or %LOCALAPPDATA%/SimReadyAdvisor")))
            .Text(FText::FromString(CachePath))
            .OnTextChanged_Lambda([this](const FText&){Folder.Empty(); if (Usage) { Usage->SetText(FText::GetEmpty()); Usage->SetToolTipText(FText::GetEmpty()); }})
            .OnTextCommitted_Lambda([](const FText& Text,ETextCommit::Type){
                GConfig->SetString(Section,TEXT("Cache"),*Text.ToString(),GEditorPerProjectIni);
                GConfig->Flush(false,GEditorPerProjectIni);
            });
        auto CacheTools=SNew(SHorizontalBox).Visibility_Lambda([this](){return bCache ? EVisibility::Visible : EVisibility::Collapsed;});
        CacheTools->AddSlot().FillWidth(1).VAlign(VAlign_Center)[SAssignNew(Usage,STextBlock).AutoWrapText(true)];
        CacheTools->AddSlot().AutoWidth()[Button(TEXT("Measure"),[this](){Measure();})];
        auto OpenFolder=Button(TEXT("Open folder"),[this](){
            if (Folder.EndsWith(TEXT("unreal-v1")) && !FPaths::IsRelative(Folder) && !Folder.StartsWith(TEXT("\\\\")) &&
                FPaths::DirectoryExists(Folder)) FPlatformProcess::ExploreFolder(*Folder);
            else { Folder.Empty(); Say(TEXT("Cache folder not found.")); }
        });
        OpenFolder->SetToolTipText(TAttribute<FText>::CreateLambda([this](){return FText::AsCultureInvariant(Folder);}));
        OpenFolder->SetEnabled(TAttribute<bool>::CreateLambda([this](){return !Folder.IsEmpty();}));
        CacheTools->AddSlot().AutoWidth()[OpenFolder];
        auto Cancel=Button(TEXT("Cancel"),[this](){Stop(); Say(TEXT("Canceled. Verified files retained for retry."));});
        Cancel->SetEnabled(TAttribute<bool>::CreateLambda([this](){return bBusy;}));
        ChildSlot[
            SNew(SBorder).Padding(7)[
                SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight().Padding(5,4)[SNew(SBox).Visibility_Lambda([this](){return Compact()?EVisibility::Collapsed:EVisibility::Visible;})[Label(TEXT("SIMREADY     /     NVIDIA ASSETS"),12,Accent)]]
                +SVerticalBox::Slot().AutoHeight()[SNew(SBox).IsEnabled_Lambda([this](){return !bBusy;})[Bar]]
                +SVerticalBox::Slot().AutoHeight()[SNew(SBox).IsEnabled_Lambda([this](){return !bBusy;})[Filters]]
                +SVerticalBox::Slot().AutoHeight()[SNew(SBox).IsEnabled_Lambda([this](){return !bBusy;})[Cache.ToSharedRef()]]
                +SVerticalBox::Slot().AutoHeight()[SNew(SBox).IsEnabled_Lambda([this](){return !bBusy;})[CacheTools]]
                +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,2)[SNew(SBox).IsEnabled_Lambda([this](){return !bBusy;})[Nav]]
                +SVerticalBox::Slot().FillHeight(1)[
                    SNew(SHorizontalBox).IsEnabled_Lambda([this](){return !bBusy;})
                    +SHorizontalBox::Slot().FillWidth(1)[
                        SAssignNew(GridScroll,SScrollBox).Visibility_Lambda([this](){return Compact() && bDetails ? EVisibility::Collapsed : EVisibility::Visible;})+SScrollBox::Slot()[SAssignNew(Grid,SWrapBox).UseAllottedSize(true)]]
                    +SHorizontalBox::Slot().AutoWidth().Padding(8,0,0,0)[
                        SNew(SBox).Visibility_Lambda([this](){return Compact() && !bDetails ? EVisibility::Collapsed : EVisibility::Visible;}).WidthOverride_Lambda([this](){return FOptionalSize(Compact()?FMath::Max(245.f,float(GetCachedGeometry().GetLocalSize().X)-22.f):265.f);})[SNew(SBorder).Padding(10)[
                            SAssignNew(DetailScroll,SScrollBox)+SScrollBox::Slot()[SAssignNew(Details,SVerticalBox)]]]]
                ]
                +SVerticalBox::Slot().AutoHeight().Padding(4,8,4,0)[
                    SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[SAssignNew(Status,STextBlock).AutoWrapText(true)]
                    +SHorizontalBox::Slot().AutoWidth()[Cancel]]
            ]
        ];
        Search();
    }
};

class FBrowserModule : public IModuleInterface
{
    void Open() { FGlobalTabmanager::Get()->TryInvokeTab(TabId); }
    void Menus()
    {
        FToolMenuOwnerScoped Owner(this);
        const FUIAction Action(FExecuteAction::CreateRaw(this,&FBrowserModule::Open));
        const FSlateIcon Icon(FAppStyle::GetAppStyleSetName(),"Icons.Search");
        const FText Title=UI(TEXT("SimReady Asset Browser"));
        auto* Menus=UToolMenus::Get();
        Menus->ExtendMenu("ContentBrowser.AssetContextMenu")->FindOrAddSection("CommonAssetActions")
            .AddDynamicEntry("SimReadyCreditActions",FNewToolMenuSectionDelegate::CreateStatic(&AddCreditActions));
        Menus->ExtendMenu("MainFrame.MainMenu.Window")->FindOrAddSection("GetContent")
            .AddMenuEntry(TabId,Title,Title,Icon,Action);
        Menus->ExtendMenu("ContentBrowser.AddNewContextMenu")->FindOrAddSection("ContentBrowserGetContent")
            .AddMenuEntry(TabId,Title,Title,Icon,Action);
        auto& Entry=Menus->ExtendMenu("ContentBrowser.Toolbar")->FindOrAddSection("Save").AddEntry(
            FToolMenuEntry::InitToolBarButton(TabId,Action,INVTEXT("SimReady"),Title,Icon));
        Entry.StyleNameOverride="ContentBrowser.ToolBar.Buttons";
        auto* Toolbar=UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.AssetsToolBar");
        Toolbar->FindOrAddSection("SimReady").AddEntry(FToolMenuEntry::InitToolBarButton(
            TabId,Action,FText::FromString(TEXT("SimReady")),Title,Icon));
    }
public:
    virtual void StartupModule() override
    {
        if (IsRunningCommandlet()) return;
        FTabManager::RegisterDefaultTabWindowSize(FTabId(TabId),FVector2D(1100,810));
        FGlobalTabmanager::Get()->RegisterNomadTabSpawner(TabId,FOnSpawnTab::CreateLambda(
            [](const FSpawnTabArgs&){
                return SNew(SDockTab).TabRole(ETabRole::NomadTab)[SNew(SBrowser)];
            })).SetDisplayName(UI(TEXT("SimReady Asset Browser")))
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
    }
};
}
IMPLEMENT_MODULE(SimReady::FBrowserModule, SimReadyBrowser)
