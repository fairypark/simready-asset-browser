// Instrument only the disposable game. No reference to the editor plugin or USD.
#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Materials/MaterialInterface.h"
#include "Materials/Material.h"
#include "Interfaces/IPluginManager.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"
#include "Misc/App.h"
#include "DynamicRHI.h"
#include "Trace/Config.h"

#if UE_BUILD_SHIPPING && (UE_TRACE_ENABLED || (defined(UE_TRACE_ALLOW_TCP_CONTROL) && UE_TRACE_ALLOW_TCP_CONTROL))
#error This isolated test requires a target without a Trace TCP control socket.
#endif

// Shipping strips UE_LOG. Record only the fixture's own numeric observations,
// without re-enabling any engine logging in the game.
#if UE_BUILD_SHIPPING
#define SR_OBSERVE(...) Observations += FString::Printf(__VA_ARGS__) + LINE_TERMINATOR
#else
#define SR_OBSERVE(...) UE_LOG(LogTemp,Display,__VA_ARGS__)
#endif

class FSRProbe : public FDefaultGameModuleImpl
{
    FDelegateHandle Hook;
    TWeakObjectPtr<ACameraActor> Camera;
    TArray<TWeakObjectPtr<AStaticMeshActor>> Specimens;
    int32 Frame = 0;
    FString Output;
#if UE_BUILD_SHIPPING
    FString Observations;
#endif
    bool bPush = false;
    bool bSlide = false;
    TSet<FName> Measured;
    int32 Rate = 60;

    static bool Ray(UStaticMeshComponent* C, double X)
    {
        const FTransform Pose=C->GetComponentTransform();
        FHitResult Hit;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(SRProbe), false);
        return C->LineTraceComponent(Hit,Pose.TransformPosition(FVector(X,0,100)),
            Pose.TransformPosition(FVector(X,0,-10)), Params);
    }

    void Inspect(AStaticMeshActor* A, const TCHAR* Kind)
    {
        UStaticMeshComponent* C=A->GetStaticMeshComponent();
        UStaticMesh* Mesh=C->GetStaticMesh();
        FBodyInstance* B=C->GetBodyInstance();
        if (!Mesh || !B || !Mesh->GetBodySetup())
        {
            UE_LOG(LogTemp, Error, TEXT("SR_PROBE missing mesh/body %s"),Kind);
            return;
        }
        const FTransform T=C->GetComponentTransform();
        const FVector Center=T.InverseTransformPosition(C->GetCenterOfMass());
        const FVector Principal=B->GetBodyInertiaTensor();
        const FQuat Q=T.GetRotation().Inverse()*B->GetMassSpaceToWorldSpace().GetRotation();
        const auto Inertia=[&](const FVector& Axis) {
            const FVector P=Q.UnrotateVector(Axis);
            return FVector::DotProduct(P*P,Principal);
        };
        const auto* Setup=Mesh->GetBodySetup();
        UPhysicalMaterial* PM=B->GetSimplePhysicalMaterial();
        SR_OBSERVE(TEXT("SR_INFO %s mesh=%s sim=%d gravity=%d movable=%d mass=%.9f com=%.6f,%.6f,%.6f inertia=%.6f,%.6f,%.6f shapes=%d complexAsSimple=%d centerHit=%d edgeHit=%d pm=%s friction=%.6f static=%.6f restitution=%.6f density=%.6f"),
            Kind,*Mesh->GetPathName(),C->IsSimulatingPhysics(),C->IsGravityEnabled(),
            C->Mobility==EComponentMobility::Movable,C->GetMass(),Center.X,Center.Y,Center.Z,
            Inertia(FVector::ForwardVector),Inertia(FVector::RightVector),Inertia(FVector::UpVector),
            Setup->AggGeom.GetElementCount(),Setup->GetCollisionTraceFlag()==CTF_UseComplexAsSimple,
            Ray(C,0),Ray(C,Mesh->GetBounds().BoxExtent.X*0.9),*GetNameSafe(PM),
            PM?PM->Friction:-1,PM?PM->StaticFriction:-1,PM?PM->Restitution:-1,PM?PM->Density:-1);
        SR_OBSERVE(TEXT("SR_SOLVER %s position=%d velocity=%d projection=%d ccd=%d"),
            Kind,B->GetPositionSolverIterationCount(),B->GetVelocitySolverIterationCount(),
            B->GetProjectionSolverIterationCount(),int(B->bUseCCD));
        for(int32 i=0;i<C->GetNumMaterials();++i)
        {
            UMaterialInterface* Mat=C->GetMaterial(i);
            TArray<UTexture*> Textures;
            if (Mat) Mat->GetUsedTextures(Textures);
            TArray<FString> Used;
            for(UTexture* Tex:Textures)
            {
                if(Tex && Tex->GetPathName().StartsWith(TEXT("/Game/SimReady/")))
                    Used.AddUnique(Tex->GetName());
            }
            Used.Sort();
            UMaterial* Base=Mat?Mat->GetBaseMaterial():nullptr;
            SR_OBSERVE(TEXT("SR_MATERIAL %s slot=%d material=%s parent=%s textures=%d maps=%s"),
                Kind,i,*GetNameSafe(Mat),*GetPathNameSafe(Base),Used.Num(),*FString::Join(Used,TEXT(",")));
        }
    }

    void Tick(UWorld* World,ELevelTick Mode,float Dt)
    {
        if (!World || !World->IsGameWorld() || !World->HasBegunPlay() || Mode==LEVELTICK_PauseTick) return;
        const auto At=[this](int32 N) {return FMath::RoundToInt(N*Rate/60.0);};
        if (++Frame==1)
        {
            SR_OBSERVE(TEXT("SR_GAME map=%s cooked=%d gravity=%.5f shipping=%d rhi=%s trace=%d"),*World->GetMapName(),
                FPlatformProperties::RequiresCookedData(),World->GetGravityZ(),int(UE_BUILD_SHIPPING),
                GDynamicRHI?GDynamicRHI->GetName():TEXT("None"),int(UE_TRACE_ENABLED));
            for (const TCHAR* Name:{TEXT("SimReadyBrowser"),TEXT("SRBrowserCheck"),TEXT("USDImporter"),
                TEXT("USDCore"),TEXT("USDClasses"),TEXT("USDUtilities"),TEXT("UnrealUSDWrapper"),
                TEXT("USDStage"),TEXT("PythonScriptPlugin"),TEXT("UnrealEd"),
                TEXT("TcpMessaging"),TEXT("UdpMessaging")})
            {
                auto Plugin=IPluginManager::Get().FindPlugin(Name);
                SR_OBSERVE(TEXT("SR_PLUGIN %s enabled=%d module=%d"),Name,
                    Plugin.IsValid()&&Plugin->IsEnabled(),FModuleManager::Get().IsModuleLoaded(FName(Name)));
            }
            for (TActorIterator<AStaticMeshActor> It(World);It;++It)
                if(It->ActorHasTag(TEXT("SR_Tape")) || It->ActorHasTag(TEXT("SR_Box")))
                    Specimens.Add(*It);
            Camera=World->SpawnActor<ACameraActor>();
            if (auto* PC=World->GetFirstPlayerController())
            {
                if (APawn* Pawn=PC->GetPawn()) Pawn->SetActorEnableCollision(false);
                PC->SetViewTarget(Camera.Get());
            }
        }
        for(const auto& Weak:Specimens)
        {
            AStaticMeshActor* A=Weak.Get();
            if(!A) continue;
            const bool bTape=A->ActorHasTag(TEXT("SR_Tape"));
            const TCHAR* Kind=bTape?TEXT("tape"):TEXT("box");
            auto* C=A->GetStaticMeshComponent();
            if(Frame==1)
            {
                Inspect(A,Kind);
                // Separate calibration run only. Same impulses for both free bodies.
                if(bPush)
                {
                    C->AddImpulse(FVector(0.2,0,0));
                    C->AddAngularImpulseInRadians(FVector(0,0,1));
                }
            }
            const FVector Pos=A->GetActorLocation();
            const FVector V=A->GetVelocity();
            const FVector Omega=C->GetPhysicsAngularVelocityInRadians();
            // At startup an editor-independent world may tick before the first
            // integration. Read the first falling frame, not a fixed frame number.
            if(bPush && V.Z < -0.5 && !Measured.Contains(A->GetFName()))
            {
                Measured.Add(A->GetFName());
                SR_OBSERVE(TEXT("SR_IMPULSE %s Jx=0.200000 Lz=1.000000 vx=%.9f wz=%.9f frame=%d"),Kind,V.X,Omega.Z,Frame);
            }
            if(bSlide && Frame==181)
            {
                SR_OBSERVE(TEXT("SR_SLIDE %s dv=100.0 startX=%.7f"),Kind,Pos.X);
                C->AddImpulse(FVector(100,0,0),NAME_None,true);
            }
            if(Frame<=At(125) || Frame%At(12)==0 || (bSlide && Frame>=181 && Frame<=215))
            {
                SR_OBSERVE(TEXT("SR_MOTION %s frame=%d dt=%.7f x=%.5f y=%.5f z=%.5f vx=%.5f vy=%.5f vz=%.5f up=%.6f spin=%.7f minZ=%.5f"),
                    Kind,Frame,Dt,Pos.X,Pos.Y,Pos.Z,V.X,V.Y,V.Z,A->GetActorUpVector().Z,Omega.Size(),
                    C->Bounds.Origin.Z-C->Bounds.BoxExtent.Z);
            }
            if(Camera.IsValid() && ((Frame==1 && !bTape) || (Frame==At(178) && !bTape) || (Frame==At(246) && bTape)))
            {
                const FVector Target=Frame==1 ? FVector(0,-12,27) : FVector(Pos.X,Pos.Y,bTape?2.5:25.5);
                const FVector Offset=Frame==1 ? FVector(-185,-140,105) :
                    (bTape ? FVector(-12,-16,15) : FVector(-88,-110,68));
                Camera->SetActorLocationAndRotation(Target+Offset,(-Offset).Rotation());
                Camera->GetCameraComponent()->SetFieldOfView(52.f);
            }
        }
        if (!bPush && !bSlide && (Frame==At(151) || Frame==At(227) || Frame==At(304)))
        {
            const FString Name=Frame==At(151) ? TEXT("overview") : Frame==At(227)?TEXT("box"):TEXT("tape");
            FScreenshotRequest::RequestScreenshot(Output/(Name+TEXT(".png")),false,false);
        }
        if(Frame==(bPush?6:At(335)))
        {
            SR_OBSERVE(TEXT("SR_END frames=%d specimens=%d"),Frame,Specimens.Num());
#if UE_BUILD_SHIPPING
            FFileHelper::SaveStringToFile(Observations,*(Output/TEXT("metrics.txt")),
                FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),FILEWRITE_NoReplaceExisting);
#endif
            FPlatformMisc::RequestExit(false);
        }
    }
public:
    void StartupModule() override
    {
#if UE_BUILD_SHIPPING
        // The shipping fixture always terminates. Limit its output to its own
        // disposable project's existing Reports directory.
        const FString Root=FPaths::ConvertRelativePathToFull(FPlatformProcess::BaseDir(),TEXT("../../../../../"));
        FString Lab=Root;
        FPaths::NormalizeDirectoryName(Lab);
        FString Scenario;
        const bool bCase=FParse::Value(FCommandLine::Get(),TEXT("SRCase="),Scenario);
        const bool bValid=Scenario==TEXT("d3d11-60") || Scenario==TEXT("d3d11-30") ||
            Scenario==TEXT("d3d11-120") || Scenario==TEXT("d3d12-60") ||
            Scenario==TEXT("impulse") || Scenario==TEXT("slide");
        if (!bCase || !bValid || !FPaths::GetCleanFilename(Lab).StartsWith(TEXT("SRPlay")))
        {
            FPlatformMisc::RequestExit(false);
            return;
        }
        Output=Lab/TEXT("Reports")/Scenario;
        if (!FPaths::DirectoryExists(Output) || FPaths::FileExists(Output/TEXT("metrics.txt")))
        {
            FPlatformMisc::RequestExit(false);
            return;
        }
        bPush=Scenario==TEXT("impulse");
        bSlide=Scenario==TEXT("slide");
        Rate=Scenario==TEXT("d3d11-30") ? 30 : Scenario==TEXT("d3d11-120") ? 120 : 60;
        FApp::SetUseFixedTimeStep(true);
        FApp::SetFixedDeltaTime(1.0/Rate);
        Hook=FWorldDelegates::OnWorldPreActorTick.AddRaw(this,&FSRProbe::Tick);
#else
        // The installed Development engine opens the Trace control listener
        // even without a recording. Only build/cook this configuration.
        FPlatformMisc::RequestExit(false);
#endif
    }
    void ShutdownModule() override { FWorldDelegates::OnWorldPreActorTick.Remove(Hook); }
};
IMPLEMENT_PRIMARY_GAME_MODULE(FSRProbe, SRProbe, "SRProbe");
