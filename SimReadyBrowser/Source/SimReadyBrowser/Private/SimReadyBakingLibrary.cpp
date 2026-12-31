#include "SimReadyBakingLibrary.h"

#include "Components/StaticMeshComponent.h"
#include "EditorFramework/AssetImportData.h"
#include "Engine/AssetUserData.h"
#include "Engine/Blueprint.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Interfaces/Interface_AssetUserData.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/PackageName.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/BoxElem.h"
#include "PhysicsEngine/ConvexElem.h"
#include "PreviewScene.h"

#line 1 "SimReadyBakingLibrary.cpp"

namespace
{
bool Fresh(const UObject* Obj)
{
    if (!IsValid(Obj) || Obj->HasAnyFlags(RF_ClassDefaultObject)) return false;
    // Duplicates can inherit RF_WasLoaded from their source. The destination
    // must be a new project package with no previous file on disk.
    const FString Package=Obj->GetOutermost()->GetName();
    return Package.StartsWith(TEXT("/Game/SimReady/"),ESearchCase::CaseSensitive) &&
        !FPackageName::DoesPackageExist(Package);
}

// For a diagonal inertia I, the axis-wise second moments are sum(I)/2 - I.
// Chaos applies the squares of the body instance scale factors to these moments.
FVector SecondMoments(const FVector& I)
{
    return FVector((I.X+I.Y+I.Z)*0.5)-I;
}

FVector LocalInertia(const FBodyInstance& Body)
{
    const FQuat Rotation=Body.GetMassSpaceToWorldSpace().GetRotation();
    const FVector Values=Body.GetBodyInertiaTensor();
    const auto Moment=[&](const FVector& Unit)
    {
        const FVector V=Rotation.UnrotateVector(Unit);
        return FVector::DotProduct(V*V,Values);
    };
    return FVector(Moment(FVector::ForwardVector),Moment(FVector::RightVector),Moment(FVector::UpVector));
}

void InitializeBody(UStaticMeshComponent* Component,UStaticMesh* Mesh,UPhysicalMaterial* Surface,float MassKg)
{
    Component->SetMobility(EComponentMobility::Movable);
    Component->SetStaticMesh(Mesh);
    Component->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
    Component->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Component->SetPhysMaterialOverride(Surface);
    auto& Body=Component->BodyInstance;
    Body.SetMassOverride(MassKg,true);
    Body.bSimulatePhysics=true;
    Body.bEnableGravity=true;
    Body.bUseCCD=true;
    // The annulus can have 24 contacts at once. Converge their impulses
    // locally without changing project-wide solver settings.
    if (Mesh->GetBodySetup() && Mesh->GetBodySetup()->AggGeom.ConvexElems.Num()>1)
    {
        Body.SetOverrideIterationCounts(true);
        Body.SetPositionSolverIterationCount(16);
        Body.SetVelocitySolverIterationCount(12);
        Body.SetProjectionSolverIterationCount(1);
    }
    Body.COMNudge=FVector::ZeroVector;
    Body.InertiaTensorScale=FVector::OneVector;
}

bool BuildProxy(UStaticMesh* Mesh,UPhysicalMaterial* Surface,double Inner)
{
    UBodySetup* Setup=Mesh->GetBodySetup();
    if (!Setup) return false;
    const auto Bounds=Mesh->GetBounds();
    const FVector C=Bounds.Origin;
    const FVector Half=Bounds.BoxExtent;
    if (C.ContainsNaN() || Half.ContainsNaN() || Half.GetMin()<0.15 || Half.GetMax()>10000 ||
        Inner<0 || (Inner>0 && (Inner>=Half.X-0.15 || FMath::Abs(Half.X-Half.Y)>0.01*Half.X))) return false;
    Setup->Modify();
    Setup->RemoveSimpleCollision();
    Setup->CollisionTraceFlag=CTF_UseSimpleAndComplex;
    Setup->PhysMaterial=Surface;
    if (Inner>0)
    {
        // A single convex hull would close the hole. Tile the annulus with
        // touching, non-overlapping convex prisms using the measured radii.
        constexpr int32 Sectors=24;
        for (int32 I=0;I<Sectors;++I)
        {
            auto& Wedge=Setup->AggGeom.ConvexElems.AddDefaulted_GetRef();
            for (int32 Corner=I;Corner<=I+1;++Corner)
            {
                const double Angle=UE_DOUBLE_TWO_PI*(Corner%Sectors)/Sectors;
                const FVector Axis(FMath::Cos(Angle),FMath::Sin(Angle),0);
                for (double R:{Inner,static_cast<double>(Half.X)})
                    for (double H:{-Half.Z,Half.Z})
                        Wedge.VertexData.Add(C+Axis*R+FVector(0,0,H));
            }
            Wedge.UpdateElemBox();
        }
    }
    else
    {
        auto& Box=Setup->AggGeom.BoxElems.AddDefaulted_GetRef();
        Box.Center=C;
        Box.Rotation=FRotator::ZeroRotator;
        Box.X=2*Half.X;
        Box.Y=2*Half.Y;
        Box.Z=2*Half.Z;
    }
    Setup->InvalidatePhysicsData();
    Setup->CreatePhysicsMeshes();
    Mesh->MarkPackageDirty();
    return Setup->AggGeom.GetElementCount()==(Inner>0?24:1);
}
}

int32 USimReadyBakingLibrary::StripUsdUserData(UObject* NewAsset)
{
    if (!Fresh(NewAsset) || !(NewAsset->IsA<UStaticMesh>() || NewAsset->IsA<UTexture2D>() ||
        NewAsset->IsA<UMaterialInstanceConstant>()))
    {
        UE_LOG(LogTemp,Warning,TEXT("SimReady: not a new static import %s"),*GetPathNameSafe(NewAsset));
        return -1;
    }
    auto* User=Cast<IInterface_AssetUserData>(NewAsset);
    if (!User) return -1;
    // UMaterialInterface implements class lookup and removal, but in 5.9
    // it does not override the array method. Query the imported base class
    // directly. No dependency on USD headers or a runtime import module.
    UClass* UsdData=FindObject<UClass>(nullptr,TEXT("/Script/USDClasses.UsdAssetUserData"));
    if (!UsdData || !UsdData->IsChildOf(UAssetUserData::StaticClass())) return -1;
    int32 Removed=0;
    while (auto* Entry=User->GetAssetUserDataOfClass(UsdData))
    {
        if (Entry->GetClass()->GetOutermost()->GetName()!=TEXT("/Script/USDClasses") || Removed>=32)
            return -1;
        User->RemoveUserDataOfClass(Entry->GetClass());
        if (Entry==User->GetAssetUserDataOfClass(UsdData)) return -1;
        ++Removed;
    }
    // UUsdAssetImportData is editor-only, but the asset would still warn when
    // opened in a second project without USD Core. Only detach it from native
    // copies. The original retains the import source and USD reimport link.
    if (FPackageName::GetLongPackagePath(NewAsset->GetOutermost()->GetName()).EndsWith(TEXT("/GameReady")))
    {
        if (auto* Mesh=Cast<UStaticMesh>(NewAsset))
            Mesh->SetAssetImportData(NewObject<UAssetImportData>(Mesh,NAME_None,RF_Transactional));
        else if (auto* Texture=Cast<UTexture2D>(NewAsset))
            Texture->AssetImportData=NewObject<UAssetImportData>(Texture,NAME_None,RF_Transactional);
    }
    if (Removed) NewAsset->MarkPackageDirty();
    return Removed;
}

bool USimReadyBakingLibrary::ConfigureBody(UStaticMesh* Mesh,UPhysicalMaterial* Surface,UBlueprint* ActorAsset,
    float MassKg,FVector CenterCm,FVector MomentsKgCm2,float InnerRadiusCm)
{
    if (!Fresh(Mesh) || !Fresh(Surface) || !Fresh(ActorAsset) || !ActorAsset->GeneratedClass ||
        ActorAsset->ParentClass!=AStaticMeshActor::StaticClass() || !FMath::IsFinite(MassKg) ||
        !FMath::IsFinite(InnerRadiusCm) || MassKg<0.001f || MassKg>1000000.f || CenterCm.ContainsNaN() ||
        MomentsKgCm2.ContainsNaN() || SecondMoments(MomentsKgCm2).GetMin()<=0 ||
        !Mesh->GetBoundingBox().ExpandBy(0.01).IsInsideOrOn(CenterCm)) return false;
    const FString Folder=FPackageName::GetLongPackagePath(Mesh->GetOutermost()->GetName());
    if (!Folder.EndsWith(TEXT("/GameReady")) ||
        FPackageName::GetLongPackagePath(Surface->GetOutermost()->GetName())!=Folder ||
        FPackageName::GetLongPackagePath(ActorAsset->GetOutermost()->GetName())!=Folder) return false;
    auto* Defaults=Cast<AStaticMeshActor>(ActorAsset->GeneratedClass->GetDefaultObject());
    if (!Defaults || !BuildProxy(Mesh,Surface,InnerRadiusCm)) return false;

    // Measure the actual Chaos body in an isolated preview scene. Never add a
    // calibration actor to an open level or depend on a runtime initializer.
    FPreviewScene Scene(FPreviewScene::ConstructionValues().SetCreateDefaultLighting(false)
        .SetForceMipsResident(false).SetTransactional(false).SetCreatePhysicsScene(true)
        .ShouldSimulatePhysics(true));
    auto* Test=NewObject<UStaticMeshComponent>(GetTransientPackage(),NAME_None,RF_Transient);
    InitializeBody(Test,Mesh,Surface,MassKg);
    Scene.AddComponent(Test,FTransform::Identity);
    auto& Body=Test->BodyInstance;
    if (!Body.IsValidBodyInstance() || !Body.IsInstanceSimulatingPhysics())
    {
        UE_LOG(LogTemp,Warning,TEXT("SimReady: no Chaos body available for calibration."));
        return false;
    }
    const FVector Measured=LocalInertia(Body);
    const FVector Offset=CenterCm-Body.GetCOMPosition();
    Body.COMNudge=Offset;
    Body.UpdateMassProperties();
    // Query the offset correction instead of assuming a particular Chaos CVar.
    const FVector Corrected=MomentsKgCm2-(LocalInertia(Body)-Measured);
    const FVector A=SecondMoments(Measured),B=SecondMoments(Corrected);
    if (A.GetMin()<=0 || B.GetMin()<=0) return false;
    const FVector Scale(FMath::Sqrt(B.X/A.X),FMath::Sqrt(B.Y/A.Y),FMath::Sqrt(B.Z/A.Z));
    if (Scale.ContainsNaN() || Scale.GetMin()<0.05 || Scale.GetMax()>20) return false;
    Body.InertiaTensorScale=Scale;
    Body.UpdateMassProperties();
    const FVector Residual=(LocalInertia(Body)-MomentsKgCm2)/MomentsKgCm2;
    if (!FMath::IsNearlyEqual(Test->GetMass(),MassKg,MassKg*0.001f) ||
        !Body.GetCOMPosition().Equals(CenterCm,0.002) || Residual.ContainsNaN() || Residual.GetAbsMax()>0.01)
    {
        UE_LOG(LogTemp,Warning,TEXT("SimReady: calibration rejected. Mass=%.8f COM=%s inertia=%s"),
            Test->GetMass(),*Body.GetCOMPosition().ToString(),*LocalInertia(Body).ToString());
        return false;
    }
    UE_LOG(LogTemp,Display,TEXT("SR_CALIBRATED mass=%.9f center=%s inertia=%s offset=%s scale=%s"),
        Test->GetMass(),*Body.GetCOMPosition().ToString(),*LocalInertia(Body).ToString(),
        *Offset.ToString(),*Scale.ToString());
    Scene.RemoveComponent(Test);
    auto* C=Defaults->GetStaticMeshComponent();
    C->Modify();
    InitializeBody(C,Mesh,Surface,MassKg);
    C->BodyInstance.COMNudge=Offset;
    C->BodyInstance.InertiaTensorScale=Scale;
    ActorAsset->MarkPackageDirty();
    return true;
}
