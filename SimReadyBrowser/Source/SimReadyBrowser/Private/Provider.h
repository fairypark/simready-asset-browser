#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Interfaces/IPluginManager.h"

namespace SimReady
{
using FDoc = TSharedPtr<FJsonObject>;

inline FString Field(FDoc Doc, const TCHAR* Name)
{
    FString Out;
    if (Doc) Doc->TryGetStringField(Name, Out);
    return Out;
}

inline FDoc Read(const FString& Path)
{
    FString Text;
    FDoc Doc;
    if (FFileHelper::LoadFileToString(Text, *Path))
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Doc);
    return Doc;
}

inline FString Script(const FString& File)
{
    return FPaths::ConvertRelativePathToFull(
        IPluginManager::Get().FindPlugin(TEXT("SimReadyBrowser"))->GetBaseDir() / TEXT("Resources") / File);
}

// One cancellable operation per tab. The process owns all network I/O.
class IProvider
{
public:
    virtual ~IProvider() = default;
    virtual bool Start(TSharedRef<FJsonObject> Request) = 0;
    virtual bool Running() = 0;
    virtual FDoc Result() = 0;
    virtual FString ResponsePath() const = 0;
    virtual void Close() = 0;
};

class FPublicCatalog final : public IProvider
{
    FProcHandle Handle;
    FString In, Out;

public:
    ~FPublicCatalog() override { Close(); }

    bool Start(TSharedRef<FJsonObject> Request) override
    {
        Close();
        const FString Job = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() /
            TEXT("SimReadyBrowser") / FGuid::NewGuid().ToString());
        In = Job + TEXT(".request.json");
        Out = Job + TEXT(".response.json");
        Request->SetNumberField(TEXT("schema"), 1);
        FString Json;
        FJsonSerializer::Serialize(Request, TJsonWriterFactory<>::Create(&Json));
        if (!FFileHelper::SaveStringToFile(Json, *In, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
            return false;
        const FString Exe = FPaths::ConvertRelativePathToFull(FPaths::EngineDir() /
            TEXT("Binaries/ThirdParty/Python3/3.13/Win64/python.exe"));
        FString Args = FString::Printf(TEXT("-I -B -X utf8 \"%s\" \"%s\" \"%s\""),
            *Script(TEXT("provider.py")), *In, *Out);
        Handle = FPlatformProcess::CreateProc(*Exe, *Args, false, true, true, nullptr, -1, nullptr, nullptr);
        return Handle.IsValid();
    }

    bool Running() override { return Handle.IsValid() && FPlatformProcess::IsProcRunning(Handle); }
    FString ResponsePath() const override { return Out; }
    FDoc Result() override { return FPaths::FileExists(Out) ? Read(Out) : nullptr; }

    void Close() override
    {
        if (Running()) FPlatformProcess::TerminateProc(Handle, false);
        if (Handle.IsValid()) FPlatformProcess::CloseProc(Handle);
        if (!In.IsEmpty()) IFileManager::Get().Delete(*In);
        if (!Out.IsEmpty()) IFileManager::Get().Delete(*Out);
        In.Empty();
        Out.Empty();
    }
};
}
