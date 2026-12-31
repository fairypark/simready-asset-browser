#pragma once

#include "Async/Async.h"
#include "BrowserText.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Engine/Texture2D.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Views/STileView.h"
#include "Widgets/Views/STableRow.h"

#line 15 "BrowserGrid.h"
namespace SimReady
{
// Use Slate's actual arranged columns, including its scrollbar and DPI scaling.
template<class ItemType>
class SResultTiles final : public STileView<ItemType>
{
public:
    int32 Columns() const { return FMath::Max(1,this->GetNumItemsPerLine()); }
    int32 First() const
    {
        const int32 N=Columns();
        return FMath::Max(0,FMath::FloorToInt(this->GetScrollOffset()/N)*N);
    }
    int32 Capacity() const
    {
        const int32 N=Columns();
        const float Rows=float(this->GetCachedGeometry().GetLocalSize().Y)/FMath::Max(this->GetItemHeight(),1.f);
        const float Fraction=(this->GetScrollOffset()-First())/N;
        return FMath::Max(1,FMath::CeilToInt(Rows+Fraction))*N;
    }
};

// Only a live tile, the detail view or this small LRU can keep a texture alive.
// Disk I/O, PNG decoding and resizing run off the Slate thread. Never create a
// UObject on the worker, never capture an editor widget in a worker closure.
class FGridPictures
{
    struct FPicture
    {
        FSlateBrush Brush;
        TStrongObjectPtr<UTexture2D> Texture;
        TArray<TWeakPtr<SBox>> Views;
        bool bFinished=false;
    };
    using FPicturePtr=TSharedPtr<FPicture>;
    struct FWork
    {
        FString File;
        TWeakPtr<FPicture> Target;
    };
    struct FDecode
    {
        TWeakPtr<FPicture> Target;
        TFuture<TUniquePtr<FImage>> Future;
    };
    TMap<FString,FPicturePtr> Recent;
    TArray<FString> Order;
    TArray<FWork> Queue;
    TArray<FDecode> Active;

    static void Bind(const TSharedRef<SBox>& Box,const FPicturePtr& Picture)
    {
        if (Picture->Texture)
        {
            Box->SetContent(SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                [SNew(SImage).Image_Lambda([Picture](){return &Picture->Brush;})]);
        }
        else Box->SetContent(SNew(STextBlock).Text(UI(TEXT("Preview unavailable"))).AutoWrapText(true));
    }

    static TUniquePtr<FImage> Decode(const FString& File)
    {
        FImage Raw;
        auto Result=MakeUnique<FImage>();
        if (!FImageUtils::LoadImage(*File,Raw) || Raw.NumSlices!=1 ||
            Raw.SizeX<=0 || Raw.SizeY<=0 || Raw.SizeX>2048 || Raw.SizeY>2048) return nullptr;
        const float Scale=FMath::Min(1.f,320.f/FMath::Max(Raw.SizeX,Raw.SizeY));
        FImageCore::ResizeImageAllocDest(Raw,*Result,
            FMath::Max(1,FMath::RoundToInt(Raw.SizeX*Scale)),
            FMath::Max(1,FMath::RoundToInt(Raw.SizeY*Scale)),
            ERawImageFormat::BGRA8,EGammaSpace::sRGB);
        return Result;
    }

public:
    ~FGridPictures()
    {
        // No outstanding code in this module after the tab is destroyed.
        for (auto& Task:Active) Task.Future.Wait();
    }

    void Reset() { Queue.Reset(); Order.Reset(); Recent.Reset(); }
    bool Busy() const { return !Queue.IsEmpty() || !Active.IsEmpty(); }
    int32 Count() const { return Recent.Num(); }

    TSharedRef<SWidget> View(const FString& File,float Width,float Height)
    {
        auto Box=SNew(SBox).WidthOverride(Width).HeightOverride(Height);
        if (File.IsEmpty())
        {
            Box->SetContent(SNew(STextBlock).Text(UI(TEXT("Preview unavailable"))).AutoWrapText(true));
            return Box;
        }
        auto Pic=Recent.FindRef(File);
        if (!Pic)
        {
            Pic=MakeShared<FPicture>();
            Recent.Add(File,Pic);
            Queue.Add({File,Pic});
        }
        Order.RemoveSingle(File);
        Order.Add(File);
        if (Order.Num()>80)
        {
            Recent.Remove(Order[0]);
            Order.RemoveAt(0);
        }
        if (Pic->bFinished) Bind(Box,Pic);
        else
        {
            Pic->Views.Add(Box);
            // Hold this entry until the visible view receives its image.
            Box->SetContent(SNew(STextBlock).Justification(ETextJustify::Center)
                .ColorAndOpacity(FSlateColor::UseSubduedForeground()).Text_Lambda([Pic](){return UI(TEXT("Loading…"));}));
        }
        return Box;
    }

    void Pump()
    {
        for (int32 I=Active.Num()-1;I>=0;--I)
        {
            if (!Active[I].Future.IsReady()) continue;
            auto Image=Active[I].Future.Consume();
            if (auto Pic=Active[I].Target.Pin())
            {
                Pic->bFinished=true;
                if (Image)
                {
                    Pic->Texture.Reset(FImageUtils::CreateTexture2DFromImage(*Image));
                    Pic->Brush.SetResourceObject(Pic->Texture.Get());
                    Pic->Brush.ImageSize=FVector2D(Image->SizeX,Image->SizeY);
                    Pic->Brush.DrawAs=ESlateBrushDrawType::Image;
                }
                for (const auto& Entry:Pic->Views)
                    if (auto View=Entry.Pin()) Bind(View.ToSharedRef(),Pic);
                Pic->Views.Reset();
            }
            Active.RemoveAtSwap(I);
        }
        while (Active.Num()<3 && !Queue.IsEmpty())
        {
            auto Work=MoveTemp(Queue[0]);
            Queue.RemoveAt(0);
            auto Target=Work.Target.Pin();
            if (!Target) continue;
            Target->Views.RemoveAll([](const TWeakPtr<SBox>& V){return !V.IsValid();});
            if (Target->Views.IsEmpty())
            {
                if (Recent.FindRef(Work.File)==Target)
                {
                    Order.RemoveSingle(Work.File);
                    Recent.Remove(Work.File);
                }
                continue;
            }
            Active.Add(FDecode{Target,Async(EAsyncExecution::ThreadPool,[File=MoveTemp(Work.File)]()
                { return Decode(File); })});
        }
    }
};
}
